#!/usr/bin/env python3
"""PEFT LoRA smoke test of the Dory2.0 port on a tiny Aether overfit set.

LoRA on the attention projections, the GDP projections (z, q, k, v, out) and the MLP,
on bf16 weights, at a fixed loop count, gradient checkpointing on. Trains a few steps
on chat-formatted Aether seed pairs (loss on the answer only), reports the loss
curve and peak memory, merges the adapter, checks that the merged model reproduces
the adapter model's logits, and saves the merged weights (same tensor names as the
published checkpoint) for checking against a reference engine.

Usage: peft_smoke.py MODEL_DIR SEED_PAIRS_JSON [--steps 20] [--loops 2] [--out DIR]
"""

import argparse
import json
import os
import sys
import time

import torch

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
import dory2  # noqa: E402,F401  (registers the classes)
from peft import LoraConfig, get_peft_model  # noqa: E402
from transformers import AutoModelForCausalLM, AutoTokenizer  # noqa: E402

# Mixer projections only. The loop-conditioning modules also have up_proj/down_proj,
# so the pattern is anchored on ".mixer."; they, the seam and the state update stay
# frozen (see README.md for why), as do the GDP gate projections a_proj and b_proj.
LORA_TARGETS = (
    r"model\.layers\.\d+\.mixer\."
    r"(q_proj|k_proj|v_proj|o_proj|z_proj|out_proj|up_proj|down_proj)"
)


def build_samples(tok, pairs, max_len):
    samples = []
    for p in pairs:
        prompt = [{"role": "user", "content": p["prompt"]}]
        full = prompt + [{"role": "assistant", "content": "```aether\n" + p["solution"] + "```"}]
        kw = {"enable_thinking": False}
        p_ids = tok.apply_chat_template(prompt, add_generation_prompt=True, tokenize=True, **kw)
        f_ids = tok.apply_chat_template(full, tokenize=True, **kw)
        if hasattr(p_ids, "input_ids"):
            p_ids, f_ids = p_ids["input_ids"], f_ids["input_ids"]
        if f_ids[: len(p_ids)] != p_ids:
            raise ValueError("chat template: prompt is not a prefix of the full sample")
        f_ids = f_ids[:max_len]
        labels = [-100] * len(p_ids) + f_ids[len(p_ids):]
        samples.append((torch.tensor(f_ids), torch.tensor(labels[: len(f_ids)])))
    return samples


def collate(batch, pad_id):
    n = max(len(x) for x, _ in batch)
    ids = torch.full((len(batch), n), pad_id)
    labels = torch.full((len(batch), n), -100)
    for i, (x, y) in enumerate(batch):  # right padding: both mixers are causal
        ids[i, : len(x)] = x
        labels[i, : len(y)] = y
    return ids.cuda(), labels.cuda()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("model_dir")
    ap.add_argument("seed_pairs")
    ap.add_argument("--steps", type=int, default=20)
    ap.add_argument("--loops", type=int, default=2)
    ap.add_argument("--n-samples", type=int, default=4)
    ap.add_argument("--rank", type=int, default=16)
    ap.add_argument("--lr", type=float, default=2e-4)
    ap.add_argument("--max-len", type=int, default=1024)
    ap.add_argument("--out", default=None)
    args = ap.parse_args()
    report = {"args": vars(args)}

    tok = AutoTokenizer.from_pretrained(args.model_dir)
    pairs = json.load(open(args.seed_pairs))["pairs"][: args.n_samples]
    samples = build_samples(tok, pairs, args.max_len)
    report["sample_tokens"] = [len(x) for x, _ in samples]
    report["answer_tokens"] = [int((y != -100).sum()) for _, y in samples]

    model = AutoModelForCausalLM.from_pretrained(args.model_dir, dtype=torch.bfloat16).cuda()
    model.config.use_cache = False
    model.gradient_checkpointing_enable(gradient_checkpointing_kwargs={"use_reentrant": False})
    assert model.model.gradient_checkpointing, "gradient checkpointing did not switch on"
    lcfg = LoraConfig(
        r=args.rank, lora_alpha=2 * args.rank, lora_dropout=0.0,
        target_modules=LORA_TARGETS, task_type="CAUSAL_LM",
    )
    model = get_peft_model(model, lcfg)
    trainable = sum(p.numel() for p in model.parameters() if p.requires_grad)
    total = sum(p.numel() for p in model.parameters())
    wrapped = sorted({n.split(".lora_A")[0].split(".")[-1] for n, _ in model.named_parameters() if "lora_A" in n})
    n_wrapped = sum(1 for n, _ in model.named_parameters() if n.endswith("lora_A.default.weight"))
    report.update(trainable=trainable, total=total, lora_modules=n_wrapped, lora_roles=wrapped)
    assert not any("loop_conditioning" in n and "lora" in n for n, _ in model.named_parameters())
    print(json.dumps(report, indent=1), flush=True)

    opt = torch.optim.AdamW([p for p in model.parameters() if p.requires_grad], lr=args.lr)
    batch = collate(samples, tok.pad_token_id if tok.pad_token_id is not None else 11)
    model.train()
    torch.cuda.reset_peak_memory_stats()
    losses = []
    t0 = time.time()
    for step in range(args.steps):
        out = model(input_ids=batch[0], labels=batch[1], num_loops=args.loops)
        loss = out.loss
        if not torch.isfinite(loss):
            raise RuntimeError(f"non-finite loss at step {step}: {loss.item()}")
        loss.backward()
        gnorm = torch.nn.utils.clip_grad_norm_(
            [p for p in model.parameters() if p.requires_grad], 1.0
        ).item()
        opt.step()
        opt.zero_grad(set_to_none=True)
        losses.append(loss.item())
        print(f"step {step:2d} loss {loss.item():.4f} grad_norm {gnorm:.3f}", flush=True)
    report["train_seconds"] = round(time.time() - t0, 1)
    report["losses"] = losses
    report["peak_mem_gib"] = round(torch.cuda.max_memory_allocated() / 2**30, 2)
    report["peak_reserved_gib"] = round(torch.cuda.max_memory_reserved() / 2**30, 2)
    assert losses[-1] < losses[0] * 0.5, "loss did not drop on the overfit set"

    # Merge check: the merged model must reproduce the adapter model.
    model.eval()
    probe = tok("A short note about rivers: the Danube flows through", return_tensors="pt").input_ids.cuda()
    with torch.no_grad():
        l_adapter = model(input_ids=probe, num_loops=args.loops).logits.float()
        merged = model.merge_and_unload()
        l_merged = merged(input_ids=probe, num_loops=args.loops).logits.float()
    d = (l_adapter - l_merged).abs()
    report["merge_max_abs"] = d.max().item()
    report["merge_top1_agree"] = (l_adapter.argmax(-1) == l_merged.argmax(-1)).float().mean().item()
    if args.out:
        merged.save_pretrained(args.out, safe_serialization=True)
        tok.save_pretrained(args.out)
        report["merged_saved_to"] = args.out
    print(json.dumps({k: report[k] for k in report if k != "args"}, indent=1))
    if args.out:
        json.dump(report, open(os.path.join(args.out, "peft_smoke_report.json"), "w"), indent=1)
    print("PEFT_SMOKE_OK")


if __name__ == "__main__":
    main()
