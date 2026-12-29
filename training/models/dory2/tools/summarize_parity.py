#!/usr/bin/env python3
"""Summarize parity_check.py results, and measure the two references against each other.

The vLLM and llama.cpp references run the same weights with different kernels, so
their disagreement is the noise floor a port can be held to. For each prompt and
loop count this compares the two references' top-k log-probs over the tokens both
generated identically (up to their first greedy divergence), the same way the port
is compared.

Usage: summarize_parity.py DIR TAG [--loops 1 2 4] [--json OUT]
       (reads DIR/parity_TAG_{vllm,llamacpp}_N.json)
"""

import argparse
import json
import os


def ref_vs_ref(a, b):
    """a, b: results of the same prompt from two references."""
    n = 0
    for x, y in zip(a["ref_ids"], b["ref_ids"]):
        if x != y:
            break
        n += 1
    top1 = cnt = 0
    max_abs, max_head, gaps = 0.0, 0.0, []
    for i in range(n):
        da, db = a["ref_top"][i], b["ref_top"][i]
        if not da or not db:
            continue
        cnt += 1
        ba, bb = max(da, key=da.get), max(db, key=db.get)
        top1 += int(ba == bb)
        if ba in db:
            gaps.append(abs(da[ba] - db[ba]))
        for t in set(da) & set(db):
            max_abs = max(max_abs, abs(da[t] - db[t]))
            if da[t] >= -4.605170185988091:  # ln(0.01), as parity_check.HEAD_LP
                max_head = max(max_head, abs(da[t] - db[t]))
    gaps.sort()
    return {"shared_prefix": n, "positions": cnt, "top1_agree": top1 / max(1, cnt),
            "max_abs_logprob_diff": max_abs, "max_abs_logprob_diff_p1pct": max_head,
            "median_top1_logprob_diff": gaps[len(gaps) // 2] if gaps else None}


def row(r):
    g = r["generated_positions"]
    out = {
        "prompt_tokens": r["prompt_tokens"], "generated": r["generated"],
        "top1_agree": round(g["top1_agree"], 3),
        "max_abs_logprob_diff": round(g["max_abs_logprob_diff"], 3),
        "max_abs_logprob_diff_p1pct": round(g.get("max_abs_logprob_diff_p1pct", float("nan")), 3),
        "median_top1_logprob_diff": round(g["median_top1_logprob_diff"], 4),
        "max_ref_margin_at_disagreement": max(
            [d["ref_margin"] for d in g["disagreements"] if d["ref_margin"] is not None], default=None),
        "greedy_match": r["greedy_match"],
        "greedy_first_divergence": r["greedy_first_divergence"],
    }
    if r.get("greedy_divergence"):
        out["divergence_margins"] = {k: r["greedy_divergence"][k] for k in ("port_margin", "ref_margin")}
    if r.get("prompt_positions"):
        p = r["prompt_positions"]
        out["prompt_top1_agree"] = round(p["top1_agree"], 3)
        out["prompt_max_abs_logprob_diff"] = round(p["max_abs_logprob_diff"], 3)
        out["prompt_max_abs_logprob_diff_p1pct"] = round(p.get("max_abs_logprob_diff_p1pct", float("nan")), 3)
        out["prompt_median_top1_logprob_diff"] = round(p["median_top1_logprob_diff"], 4)
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("dir")
    ap.add_argument("tag")
    ap.add_argument("--loops", type=int, nargs="+", default=[1, 2, 4])
    ap.add_argument("--json")
    args = ap.parse_args()
    summary = {}
    for L in args.loops:
        per = {}
        loaded = {}
        for ref in ("vllm", "llamacpp"):
            path = os.path.join(args.dir, f"parity_{args.tag}_{ref}_{L}.json")
            if not os.path.exists(path):
                continue
            loaded[ref] = json.load(open(path))
            per[ref] = [row(r) for r in loaded[ref]["results"]]
        if len(loaded) == 2 and "ref_top" in loaded["vllm"]["results"][0] \
                and "ref_top" in loaded["llamacpp"]["results"][0]:
            per["vllm_vs_llamacpp"] = [
                ref_vs_ref(a, b) for a, b in zip(loaded["vllm"]["results"], loaded["llamacpp"]["results"])
            ]
        summary[L] = per
    print(json.dumps(summary, indent=1))
    if args.json:
        json.dump(summary, open(args.json, "w"), indent=1)


if __name__ == "__main__":
    main()
