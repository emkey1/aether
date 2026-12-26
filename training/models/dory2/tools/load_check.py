#!/usr/bin/env python3
"""Load the published Dory2.0 checkpoint through AutoModelForCausalLM and check it.

1. every checkpoint tensor is consumed, none missing or unexpected, shapes equal;
2. the FLA (chunked) and naive (token-by-token fp32) GDP backends agree;
3. a short greedy generate() runs at loops 1, 2 and 4.

Usage: load_check.py MODEL_DIR [--json OUT]
"""

import argparse
import json
import os
import sys
import time

import torch

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
import dory2  # noqa: E402  (registers the classes)
from safetensors import safe_open  # noqa: E402
from transformers import AutoModelForCausalLM, AutoTokenizer  # noqa: E402


def checkpoint_tensors(model_dir):
    index = json.load(open(os.path.join(model_dir, "model.safetensors.index.json")))
    shapes, dtypes = {}, {}
    for shard in sorted(set(index["weight_map"].values())):
        with safe_open(os.path.join(model_dir, shard), "pt") as f:
            for k in f.keys():
                sl = f.get_slice(k)
                shapes[k] = tuple(sl.get_shape())
                dtypes[k] = sl.get_dtype()
    return shapes, dtypes


def set_backend(model, backend):
    for layer in model.model.layers:
        if layer.layer_type == "linear_attention":
            layer.mixer.backend = backend


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("model_dir")
    ap.add_argument("--json")
    args = ap.parse_args()
    report = {}

    shapes, dtypes = checkpoint_tensors(args.model_dir)
    report["checkpoint_tensors"] = len(shapes)
    report["checkpoint_dtypes"] = sorted(set(dtypes.values()))

    t0 = time.time()
    model, info = AutoModelForCausalLM.from_pretrained(
        args.model_dir, dtype=torch.bfloat16, output_loading_info=True
    )
    report["load_seconds"] = round(time.time() - t0, 1)
    report["loading_info"] = {k: sorted(map(str, v)) for k, v in info.items()}
    sd = model.state_dict()
    missing = sorted(set(shapes) - set(sd))
    unexpected = sorted(set(sd) - set(shapes))
    mismatched = sorted(k for k in shapes if k in sd and tuple(sd[k].shape) != shapes[k])
    report["state_dict_tensors"] = len(sd)
    report["missing_from_model"] = missing
    report["not_in_checkpoint"] = unexpected
    report["shape_mismatch"] = mismatched
    report["params"] = sum(p.numel() for p in model.parameters())
    report["A_log_dtype"] = str(model.model.layers[0].mixer.A_log.dtype)
    print(json.dumps(report, indent=1), flush=True)
    assert not missing and not unexpected and not mismatched, "checkpoint/model mismatch"

    model = model.cuda().eval()
    tok = AutoTokenizer.from_pretrained(args.model_dir)
    text = "The capital of France is Paris. The capital of Germany is"
    ids = tok(text, return_tensors="pt").input_ids.cuda()
    report["backend_agreement"] = {}
    with torch.no_grad():
        for loops in (1, 2, 4):
            set_backend(model, "fla")
            lf = model(ids, num_loops=loops).logits.float()
            set_backend(model, "naive")
            ln = model(ids, num_loops=loops).logits.float()
            set_backend(model, "fla")
            d = (lf - ln).abs()
            agree = (lf.argmax(-1) == ln.argmax(-1)).float().mean().item()
            top = tok.decode(lf[0, -1].argmax())
            report["backend_agreement"][loops] = {
                "max_abs": d.max().item(),
                "mean_abs": d.mean().item(),
                "top1_agree": agree,
                "next_token": top,
            }
            print(loops, report["backend_agreement"][loops], flush=True)
        report["generate"] = {}
        for loops in (1, 2, 4):
            out = model.generate(ids, max_new_tokens=20, do_sample=False, num_loops=loops)
            report["generate"][loops] = tok.decode(out[0, ids.shape[1]:])
            print(loops, repr(report["generate"][loops]), flush=True)
    if args.json:
        json.dump(report, open(args.json, "w"), indent=1)
    print("LOAD_CHECK_OK")


if __name__ == "__main__":
    main()
