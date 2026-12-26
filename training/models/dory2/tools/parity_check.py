#!/usr/bin/env python3
"""Numerical parity of the Dory2.0 port against a reference server.

The reference runs the same weights at one loop count:

* vLLM (NVIDIA's fork): ``--reference vllm``, an OpenAI-compatible server; the loop
  count goes per request as ``vllm_xargs.num_loops``. Gives prompt log-probs, so
  every prompt position is compared too.
* llama.cpp (the Dory2.0 fork): ``--reference llamacpp``, ``llama-server`` started
  with ``--override-kv dory2.num_loops=int:N``; ``/completion`` with ``n_probs``.

Each prompt goes to the reference as token ids (the port's tokenizer, so both see
the same tokens), with greedy decoding of ``--new-tokens`` tokens and the top-k
log-probs of every generated position. The port then runs one teacher-forced
forward over prompt + reference tokens and is compared position by position: top-1
agreement, and the largest absolute difference over the reference's top-k
log-probs. Finally the port's own greedy generate() is compared token for token with
the reference's.

Usage: parity_check.py MODEL_DIR --reference vllm|llamacpp --url URL --loops N
       [--prompts FILE] [--new-tokens 100] [--top-k 20] [--json OUT]
"""

import argparse
import json
import os
import sys
import urllib.request

import torch

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
import dory2  # noqa: E402,F401
from transformers import AutoModelForCausalLM, AutoTokenizer  # noqa: E402


def post(url, payload):
    req = urllib.request.Request(
        url, data=json.dumps(payload).encode(), headers={"Content-Type": "application/json"}
    )
    with urllib.request.urlopen(req, timeout=3600) as r:
        return json.loads(r.read())


def ref_vllm(args, tok, ids):
    """-> (generated ids, [ {token_id: logprob} per generated position ],
    [ {token_id: logprob} per prompt position 1.. ] or None)."""
    payload = {
        "model": args.served_name,
        "prompt": ids,
        "max_tokens": args.new_tokens,
        "temperature": 0.0,
        "logprobs": args.top_k,
        "prompt_logprobs": args.top_k,
        "return_tokens_as_token_ids": True,
        "skip_special_tokens": False,
        "ignore_eos": True,
        "vllm_xargs": {"num_loops": args.loops},
    }
    r = post(args.url.rstrip("/") + "/v1/completions", payload)["choices"][0]

    def tid(s):  # "token_id:123"
        return int(s.split(":")[-1])

    lp = r["logprobs"]
    gen = [tid(t) for t in lp["tokens"]]
    gen_top = [{tid(k): v for k, v in d.items()} for d in lp["top_logprobs"]]
    prompt_top = None
    if r.get("prompt_logprobs"):
        prompt_top = []
        for d in r["prompt_logprobs"][1:]:
            prompt_top.append({int(k): v["logprob"] for k, v in d.items()})
    return gen, gen_top, prompt_top


def ref_llamacpp(args, tok, ids):
    payload = {
        "prompt": ids,
        "n_predict": args.new_tokens,
        "temperature": 0.0,
        "top_k": 1,
        "n_probs": args.top_k,
        "post_sampling_probs": False,
        "cache_prompt": False,
        "ignore_eos": True,
        "return_tokens": True,
    }
    r = post(args.url.rstrip("/") + "/completion", payload)
    gen, gen_top = [], []
    for step in r["completion_probabilities"]:
        gen.append(int(step["id"]))
        if "top_logprobs" in step:
            gen_top.append({int(t["id"]): float(t["logprob"]) for t in step["top_logprobs"]})
        else:  # older format: probabilities
            import math

            gen_top.append({int(t["id"]): math.log(max(t["prob"], 1e-30)) for t in step["probs"]})
    return gen, gen_top, None


def compare(lp, ref_tops, chosen=None):
    """lp: [P, V] port log-probs; ref_tops: P dicts. -> stats."""
    max_abs, top1 = 0.0, 0
    worst = None
    for i, d in enumerate(ref_tops):
        ref_best = max(d, key=d.get)
        port_best = int(lp[i].argmax())
        top1 += int(ref_best == port_best)
        for t, v in d.items():
            diff = abs(float(lp[i, t]) - v)
            if diff > max_abs:
                max_abs, worst = diff, (i, t)
    return {"positions": len(ref_tops), "top1_agree": top1 / max(1, len(ref_tops)),
            "max_abs_logprob_diff": max_abs, "worst_at": worst}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("model_dir")
    ap.add_argument("--reference", choices=("vllm", "llamacpp"), required=True)
    ap.add_argument("--url", required=True)
    ap.add_argument("--served-name", default="dory")
    ap.add_argument("--loops", type=int, required=True)
    ap.add_argument("--prompts", default=None, help="JSON list of strings")
    ap.add_argument("--new-tokens", type=int, default=100)
    ap.add_argument("--top-k", type=int, default=20)
    ap.add_argument("--json", default=None)
    args = ap.parse_args()

    tok = AutoTokenizer.from_pretrained(args.model_dir)
    model = AutoModelForCausalLM.from_pretrained(args.model_dir, dtype=torch.bfloat16).cuda().eval()
    prompts = json.load(open(args.prompts)) if args.prompts else default_prompts()
    ref = ref_vllm if args.reference == "vllm" else ref_llamacpp
    results = []
    for p in prompts:
        ids = tok(p, add_special_tokens=False).input_ids
        gen, gen_top, prompt_top = ref(args, tok, ids)
        full = torch.tensor([ids + gen]).cuda()
        with torch.no_grad():
            logits = model(full, num_loops=args.loops).logits[0].float()
        lp = torch.log_softmax(logits, -1).cpu()
        P = len(ids)
        res = {"prompt_tokens": P, "generated": len(gen)}
        res["generated_positions"] = compare(lp[P - 1 : P - 1 + len(gen)], gen_top)
        if prompt_top:
            res["prompt_positions"] = compare(lp[: P - 1], prompt_top)
        with torch.no_grad():
            out = model.generate(
                torch.tensor([ids]).cuda(), max_new_tokens=len(gen), do_sample=False,
                num_loops=args.loops, eos_token_id=None,
            )[0, P:].tolist()
        first_diff = next((i for i, (a, b) in enumerate(zip(out, gen)) if a != b), None)
        res["greedy_match"] = out == gen
        res["greedy_first_divergence"] = first_diff
        res["port_text"] = tok.decode(out)
        res["ref_text"] = tok.decode(gen)
        print(json.dumps({k: v for k, v in res.items() if not k.endswith("_text")}), flush=True)
        results.append(res)
    summary = {
        "reference": args.reference, "loops": args.loops, "prompts": len(results),
        "max_abs_logprob_diff": max(r["generated_positions"]["max_abs_logprob_diff"] for r in results),
        "min_top1_agree": min(r["generated_positions"]["top1_agree"] for r in results),
        "greedy_all_match": all(r["greedy_match"] for r in results),
    }
    print(json.dumps(summary, indent=1))
    if args.json:
        json.dump({"summary": summary, "results": results}, open(args.json, "w"), indent=1)


def default_prompts():
    short = [
        "The three primary colours of light are",
        "def fibonacci(n):\n    \"\"\"Return the n-th Fibonacci number.\"\"\"\n",
        "Question: A train travels 120 km in 1.5 hours. What is its average speed?\nAnswer:",
    ]
    # ~2k tokens: a long, varied passage followed by a question about it.
    para = (
        "In the archive of the river town, the ledgers record each spring flood: the "
        "year, the height of the water at the old mill, the fields lost and the names "
        "of the families who rebuilt. "
    )
    facts = [f"In year {1800 + i}, the water reached {3 + (i * 7) % 11} feet at the mill. " for i in range(120)]
    long = para + "".join(facts) + "\nQuestion: In which year did the water first reach 13 feet?\nAnswer:"
    return short + [long]


if __name__ == "__main__":
    main()
