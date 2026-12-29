#!/usr/bin/env python3
"""Sample answers from Dory2.0 at one loop count, for depth_distill.py. Runs under the vLLM fork.

Temperature 1, no top-p: the training loss is an expectation under the model's own
distribution. Writes {"id", "loops", "prompt_ids", "ids", "finish"} a line; "ids" ends with
the end-of-text token when the model stopped by itself.

Round r takes --count prompts from the train split at offset r x count (wrapping), and gives
every third one to each of loops 1, 2 and 3, rotating so a prompt that comes round again moves
to another loop count. --round -1 takes the whole held split at each loop count.
"""

import argparse
import json
import os


def pick(rows, round_, count, loops):
    if round_ < 0:
        return [r for r in rows if r["split"] == "held"]
    train = [r for r in rows if r["split"] == "train"]
    out = []
    for j in range(round_ * count, (round_ + 1) * count):
        lap, i = divmod(j, len(train))
        if (i + lap) % 3 == loops - 1:
            out.append(train[i])
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("model_dir")
    ap.add_argument("--prompts", required=True)
    ap.add_argument("--round", type=int, required=True)
    ap.add_argument("--count", type=int, default=480)
    ap.add_argument("--loops", type=int, required=True)
    ap.add_argument("--max-tokens", type=int, default=2048)
    ap.add_argument("--seed", type=int, default=3407)
    ap.add_argument("--gpu-memory-utilization", type=float, default=0.4)
    ap.add_argument("--output", required=True)
    a = ap.parse_args()

    from vllm import LLM, SamplingParams

    rows = pick([json.loads(x) for x in open(a.prompts, encoding="utf-8")], a.round, a.count, a.loops)
    llm = LLM(a.model_dir, hf_overrides={"n_recurrent_loops": a.loops, "recurrent_kv_cache_mode": "per_loop"},
              gpu_memory_utilization=a.gpu_memory_utilization, max_model_len=8192, enforce_eager=True,
              enable_prefix_caching=False, max_num_seqs=64)
    tok = llm.get_tokenizer()  # AutoTokenizer alone rejects this config's layer types
    prompts = []
    for r in rows:
        x = tok.apply_chat_template([{"role": "user", "content": r["prompt"]}], add_generation_prompt=True,
                                    tokenize=True, enable_thinking=False)
        prompts.append(list(x["input_ids"] if hasattr(x, "keys") else x))
    sp = [SamplingParams(temperature=1.0, top_p=1.0, top_k=-1, max_tokens=a.max_tokens,
                         seed=a.seed + 1000 * (a.round + 1) + 100000 * a.loops + i) for i in range(len(rows))]
    outs = llm.generate([{"prompt_token_ids": p} for p in prompts], sp)
    with open(a.output + ".tmp", "w", encoding="utf-8") as fh:
        for r, p, o in zip(rows, prompts, outs):
            c = o.outputs[0]
            fh.write(json.dumps({"id": r["id"], "loops": a.loops, "prompt_ids": p, "ids": list(c.token_ids),
                                 "finish": c.finish_reason}) + "\n")
    os.replace(a.output + ".tmp", a.output)
    n = [len(o.outputs[0].token_ids) for o in outs]
    print(f"SAMPLED round {a.round} loops {a.loops}: {len(n)} answers, {sum(n)} tokens, longest {max(n)}, "
          f"{sum(o.outputs[0].finish_reason != 'stop' for o in outs)} cut at the limit", flush=True)


if __name__ == "__main__":
    main()
