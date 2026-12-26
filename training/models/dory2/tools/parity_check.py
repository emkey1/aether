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
        # llama.cpp's ignore_eos bans the end-of-generation tokens (vLLM's does not),
        # which would make the reference skip its own top token: stop at them instead.
        "ignore_eos": False,
        "return_tokens": True,
    }
    r = post(args.url.rstrip("/") + "/completion", payload)
    steps = r["completion_probabilities"]
    # llama.cpp holds back an incomplete UTF-8 character and reports the tokens that
    # complete it in one probabilities entry, so take the token ids from "tokens" and
    # line the entries up by id; a token with no entry of its own is not compared.
    gen = [int(t) for t in r["tokens"]] if r.get("tokens") else [int(s["id"]) for s in steps]
    gen_top = [None] * len(gen)
    j = 0
    for step in steps:
        while j < len(gen) and gen[j] != int(step["id"]):
            j += 1
        if j == len(gen):
            break
        if "top_logprobs" in step:
            gen_top[j] = {int(t["id"]): float(t["logprob"]) for t in step["top_logprobs"]}
        else:  # older format: probabilities
            import math

            gen_top[j] = {int(t["id"]): math.log(max(t["prob"], 1e-30)) for t in step["probs"]}
        j += 1
    return gen, gen_top, None


# Tokens the reference gives at least 1% probability: the deep tail (log-prob -12 and
# below at a confident position) moves by whole nats under bf16 rounding in any engine.
HEAD_LP = -4.605170185988091  # ln(0.01)


def compare(lp, ref_tops, tok=None):
    """lp: [P, V] port log-probs; ref_tops: P dicts. -> stats, with every top-1
    disagreement and the worst log-prob gap in detail (the reference's top-1/top-2
    margin tells a near tie from a real difference)."""
    max_abs, max_head, top1, worst, disagreements = 0.0, 0.0, 0, None, []
    worst_head = None
    name = (lambda t: tok.decode([t])) if tok is not None else str
    for i, d in enumerate(ref_tops):
        if d is None:  # no reference entry for this position
            continue
        ranked = sorted(d, key=d.get, reverse=True)
        ref_best = ranked[0]
        port_best = int(lp[i].argmax())
        top1 += int(ref_best == port_best)
        if ref_best != port_best:
            disagreements.append({
                "pos": i,
                "ref_top1": name(ref_best), "ref_top1_lp": d[ref_best],
                "ref_margin": d[ref_best] - d[ranked[1]] if len(ranked) > 1 else None,
                "port_top1": name(port_best),
                "port_lp_of_ref_top1": float(lp[i, ref_best]),
                "port_lp_of_port_top1": float(lp[i, port_best]),
                "ref_lp_of_port_top1": d.get(port_best),
            })
        for t, v in d.items():
            diff = abs(float(lp[i, t]) - v)
            if v >= HEAD_LP and diff > max_head:
                max_head = diff
                worst_head = {"pos": i, "token": name(t), "token_id": t, "ref_lp": v,
                              "port_lp": float(lp[i, t]), "ref_top1": name(ref_best),
                              "ref_top1_lp": d[ref_best], "port_top1": name(port_best),
                              "port_top1_lp": float(lp[i, port_best])}
            if diff > max_abs:
                max_abs = diff
                worst = {"pos": i, "token": name(t), "token_id": t, "ref_lp": v,
                         "port_lp": float(lp[i, t]), "ref_top1": name(ref_best),
                         "ref_top1_lp": d[ref_best]}
    n = max(1, sum(d is not None for d in ref_tops))
    gaps = sorted(abs(float(lp[i, t]) - v) for i, d in enumerate(ref_tops) if d
                  for t, v in d.items() if t == max(d, key=d.get))
    return {"positions": n, "skipped": len(ref_tops) - n, "top1_agree": top1 / n,
            "max_abs_logprob_diff": max_abs,
            "max_abs_logprob_diff_p1pct": max_head, "worst_p1pct": worst_head,
            "median_top1_logprob_diff": gaps[len(gaps) // 2] if gaps else None,
            "worst": worst, "disagreements": disagreements}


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
        res = {"prompt_tokens": P, "generated": len(gen), "prompt_ids": ids, "ref_ids": gen,
               "ref_top": [None if d is None else {str(k): v for k, v in d.items()} for d in gen_top],
               "port_top1_lp": [float(lp[P - 1 + i].max()) for i in range(len(gen))]}
        res["generated_positions"] = compare(lp[P - 1 : P - 1 + len(gen)], gen_top, tok)
        if prompt_top:
            res["prompt_positions"] = compare(lp[: P - 1], prompt_top, tok)
        with torch.no_grad():
            out = model.generate(
                torch.tensor([ids]).cuda(), max_new_tokens=args.new_tokens, do_sample=False,
                num_loops=args.loops,
                eos_token_id=model.generation_config.eos_token_id if args.reference == "llamacpp" else None,
            )[0, P:].tolist()
        first_diff = next((i for i, (a, b) in enumerate(zip(out, gen)) if a != b), None)
        res["greedy_match"] = out == gen
        res["greedy_first_divergence"] = first_diff
        if first_diff is not None:
            # Same prefix up to here, so the teacher-forced log-probs apply: a divergence
            # at a near tie in both engines is rounding, not a modelling difference.
            i, a, b = first_diff, out[first_diff], gen[first_diff]
            d = gen_top[i] or {}
            res["greedy_divergence"] = {
                "port_token": tok.decode([a]), "ref_token": tok.decode([b]),
                "port_margin": float(lp[P - 1 + i, a] - lp[P - 1 + i, b]),
                "ref_margin": (d[b] - d[a]) if (b in d and a in d) else None,
            }
        res["port_text"] = tok.decode(out)
        res["ref_text"] = tok.decode(gen)
        print(json.dumps({k: v for k, v in res.items() if not k.endswith("_text")
                          and k not in ("prompt_ids", "ref_ids", "ref_top", "port_top1_lp")}), flush=True)
        print("REF :", repr(res["ref_text"][:300]), flush=True)
        print("PORT:", repr(res["port_text"][:300]), flush=True)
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
