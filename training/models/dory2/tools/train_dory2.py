#!/usr/bin/env python3
"""LoRA fine-tuning of the Dory2.0 port on an Aether SFT dataset, resumable.

The Unsloth trainer the other families use (tools/unsloth_qwen_coder_30b_sft.py)
cannot load a custom architecture, so Dory2.0 trains with this plain PyTorch loop
over the port. It reads the same dataset files (aether_instruction_sft.jsonl and
aether_repair_sft.jsonl, one chat record per line), renders each record with the
model's chat template (thinking off), and puts the loss on the assistant answer only.

Recipe defaults follow the recent Aether runs: LoRA r=32, alpha=64 on the attention,
GDP and MLP projections of the mixers (same targets as tools/peft_smoke.py; the
loop-conditioning adapters, seam and state update stay frozen, see README.md),
bf16 weights, batch 1 x grad accumulation 8, AdamW lr 1e-4 with 3% warmup and a
linear decay, 3 epochs, gradient checkpointing, a fixed loop count (2 by default).

Resumable: every --save-steps it writes OUT/checkpoint-N (adapter, optimizer and
scheduler state, position in the epoch order) and keeps the last two, plus any
--keep-steps under OUT/keep/. A restart with the same arguments continues from the
newest checkpoint. Progress is in OUT/progress.json and OUT/metrics.jsonl. At the
end it writes OUT/final (adapter) and, unless --no-merge, OUT/merged (merged bf16
weights under the checkpoint's own tensor names, loadable by vLLM and the GGUF
converter).

Exit codes: 0 done, 6 diverged (an eval loss above --divergence-stop-ratio x the
best, or non-finite), 7 the host's available memory fell under --min-available-gb.
"""

from __future__ import annotations

import argparse
import json
import math
import os
import random
import shutil
import sys
import time

import torch

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
import dory2  # noqa: E402,F401  (registers the classes)
from peft import LoraConfig, get_peft_model, set_peft_model_state_dict  # noqa: E402
from safetensors.torch import load_file  # noqa: E402
from transformers import AutoModelForCausalLM, AutoTokenizer  # noqa: E402

LORA_TARGETS = (
    r"model\.layers\.\d+\.mixer\."
    r"(q_proj|k_proj|v_proj|o_proj|z_proj|out_proj|up_proj|down_proj)"
)
EXIT_DIVERGED, EXIT_MEMORY = 6, 7
CHAT_KW = {"enable_thinking": False}


def log(msg: str) -> None:
    print(f"[{time.strftime('%H:%M:%S')}] {msg}", flush=True)


def mem_available_gb() -> float | None:
    try:
        with open("/proc/meminfo") as fh:
            for line in fh:
                if line.startswith("MemAvailable:"):
                    return int(line.split()[1]) / 1048576
    except OSError:
        pass
    return None


def load_records(paths: list[str]) -> list[dict]:
    recs = []
    for p in paths:
        if not p or not os.path.exists(p):
            continue
        with open(p, encoding="utf-8") as fh:
            for line in fh:
                if line.strip():
                    recs.append(json.loads(line))
    return recs


def _ids(x):
    return x["input_ids"] if hasattr(x, "keys") and "input_ids" in x else x


def encode(tok, rec: dict, max_len: int):
    """(ids, labels): the full rendering, loss on everything after the served prompt."""
    msgs = rec["messages"]
    if msgs[-1]["role"] != "assistant":
        raise ValueError(f"{rec.get('id')}: last message is not the assistant's")
    p_ids = list(_ids(tok.apply_chat_template(msgs[:-1], add_generation_prompt=True, tokenize=True, **CHAT_KW)))
    f_ids = list(_ids(tok.apply_chat_template(msgs, tokenize=True, **CHAT_KW)))
    if f_ids[: len(p_ids)] != p_ids:
        raise ValueError(f"{rec.get('id')}: the served prompt is not a token prefix of the full rendering")
    if len(f_ids) > max_len:
        return None
    labels = [-100] * len(p_ids) + f_ids[len(p_ids):]
    return torch.tensor(f_ids), torch.tensor(labels)


def lr_at(step: int, total: int, warmup: int, base: float) -> float:
    if step < warmup:
        return base * (step + 1) / warmup
    return base * max(0.0, (total - step) / max(1, total - warmup))


def atomic_json(path: str, obj) -> None:
    tmp = path + ".tmp"
    with open(tmp, "w") as fh:
        json.dump(obj, fh, indent=1)
    os.replace(tmp, path)


def checkpoints(out: str) -> list[tuple[int, str]]:
    found = []
    for name in os.listdir(out):
        d = os.path.join(out, name)
        if name.startswith("checkpoint-") and os.path.exists(os.path.join(d, "state.json")):
            found.append((int(name.split("-")[1]), d))
    return sorted(found)


def save_checkpoint(model, opt, out: str, step: int, state: dict, keep: set[int]) -> None:
    final = os.path.join(out, f"checkpoint-{step}")
    tmp = final + ".tmp"
    shutil.rmtree(tmp, ignore_errors=True)
    model.save_pretrained(tmp)
    torch.save(opt.state_dict(), os.path.join(tmp, "optimizer.pt"))
    atomic_json(os.path.join(tmp, "state.json"), state)  # written last: marks the checkpoint complete
    shutil.rmtree(final, ignore_errors=True)
    os.replace(tmp, final)
    if step in keep:
        dst = os.path.join(out, "keep", f"step-{step}")
        shutil.rmtree(dst, ignore_errors=True)
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        shutil.copytree(final, dst, ignore=shutil.ignore_patterns("optimizer.pt"))
    for _, d in checkpoints(out)[:-2]:
        shutil.rmtree(d, ignore_errors=True)


@torch.no_grad()
def evaluate(model, samples, loops: int) -> float:
    model.eval()
    tot_loss, tot_tok = 0.0, 0
    for ids, labels in samples:
        n = int((labels[1:] != -100).sum())
        out = model(input_ids=ids[None].cuda(), labels=labels[None].cuda(), num_loops=loops)
        tot_loss += out.loss.float().item() * n
        tot_tok += n
    model.train()
    return tot_loss / max(1, tot_tok)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("model_dir")
    ap.add_argument("--instruction-jsonl", required=True)
    ap.add_argument("--repair-jsonl", default="")
    ap.add_argument("--output-dir", required=True)
    ap.add_argument("--loops", type=int, default=2)
    ap.add_argument("--epochs", type=float, default=3)
    ap.add_argument("--max-steps", type=int, default=0, help="stop after this many optimizer steps (a smoke test)")
    ap.add_argument("--learning-rate", type=float, default=1e-4)
    ap.add_argument("--warmup-ratio", type=float, default=0.03)
    ap.add_argument("--weight-decay", type=float, default=0.0)
    ap.add_argument("--grad-accum", type=int, default=8)
    ap.add_argument("--max-grad-norm", type=float, default=1.0)
    ap.add_argument("--lora-r", type=int, default=32)
    ap.add_argument("--lora-alpha", type=int, default=64)
    ap.add_argument("--lora-dropout", type=float, default=0.0)
    ap.add_argument("--max-seq-length", type=int, default=8192)
    ap.add_argument("--eval-cases", type=int, default=60)
    ap.add_argument("--eval-steps", type=int, default=25)
    ap.add_argument("--save-steps", type=int, default=25)
    ap.add_argument("--keep-steps", default="", help="comma-separated steps whose adapters are kept under keep/")
    ap.add_argument("--seed", type=int, default=3407)
    ap.add_argument("--divergence-stop-ratio", type=float, default=3.0)
    ap.add_argument("--min-available-gb", type=float, default=6.0)
    ap.add_argument("--no-merge", action="store_true")
    args = ap.parse_args()

    out = args.output_dir
    os.makedirs(out, exist_ok=True)
    meta_path = os.path.join(out, "run_metadata.json")
    if os.path.exists(meta_path) and json.load(open(meta_path)).get("diverged"):
        log("this run diverged earlier; not resuming (retrain under a new output dir)")
        return EXIT_DIVERGED
    random.seed(args.seed)
    torch.manual_seed(args.seed)

    tok = AutoTokenizer.from_pretrained(args.model_dir)
    pad_ok = tok.pad_token_id is not None
    recs = load_records([args.instruction_jsonl, args.repair_jsonl])
    order = list(range(len(recs)))
    random.Random(args.seed).shuffle(order)
    eval_idx = set(order[: args.eval_cases])
    train, held, skipped = [], [], []
    for i, rec in enumerate(recs):
        s = encode(tok, rec, args.max_seq_length)
        if s is None:
            skipped.append(rec.get("id"))
            continue
        (held if i in eval_idx else train).append(s)
    sup = sum(int((y != -100).sum()) for _, y in train)
    tokens = sum(len(x) for x, _ in train)
    steps_per_epoch = math.ceil(len(train) / args.grad_accum)
    total_steps = math.ceil(steps_per_epoch * args.epochs)
    if args.max_steps:
        total_steps = min(total_steps, args.max_steps)
    warmup = max(1, int(total_steps * args.warmup_ratio))
    keep = {int(x) for x in args.keep_steps.split(",") if x.strip()}
    log(f"{len(recs)} records: {len(train)} train, {len(held)} eval, {len(skipped)} over {args.max_seq_length} tokens; "
        f"{tokens} tokens ({sup} supervised); {steps_per_epoch} steps an epoch, {total_steps} in all")

    model = AutoModelForCausalLM.from_pretrained(args.model_dir, dtype=torch.bfloat16).cuda()
    model.config.use_cache = False
    model.config.n_recurrent_loops = args.loops
    model.gradient_checkpointing_enable(gradient_checkpointing_kwargs={"use_reentrant": False})
    lcfg = LoraConfig(r=args.lora_r, lora_alpha=args.lora_alpha, lora_dropout=args.lora_dropout,
                      target_modules=LORA_TARGETS, task_type="CAUSAL_LM")
    model = get_peft_model(model, lcfg)
    assert not any("loop_conditioning" in n and "lora" in n for n, _ in model.named_parameters())
    params = [p for p in model.parameters() if p.requires_grad]
    trainable = sum(p.numel() for p in params)
    n_mod = sum(1 for n, _ in model.named_parameters() if n.endswith("lora_A.default.weight"))
    log(f"LoRA: {n_mod} modules, {trainable} trainable parameters")
    opt = torch.optim.AdamW(params, lr=args.learning_rate, weight_decay=args.weight_decay, betas=(0.9, 0.999))

    meta = {"args": vars(args), "records": len(recs), "train_records": len(train), "eval_records": len(held),
            "skipped_over_length": skipped, "train_tokens": tokens, "supervised_tokens": sup,
            "steps_per_epoch": steps_per_epoch, "total_steps": total_steps, "warmup_steps": warmup,
            "lora_modules": n_mod, "trainable_params": trainable, "pad_token_defined": pad_ok,
            "libraries": {m: __import__(m).__version__ for m in ("torch", "transformers", "peft")}}

    step, best_eval, started = 0, None, time.time()
    ckpts = checkpoints(out)
    if ckpts:
        step, d = ckpts[-1]
        set_peft_model_state_dict(model, load_file(os.path.join(d, "adapter_model.safetensors")))
        opt.load_state_dict(torch.load(os.path.join(d, "optimizer.pt"), map_location="cuda"))
        st = json.load(open(os.path.join(d, "state.json")))
        best_eval = st.get("best_eval")
        meta["resumed_from"] = meta.get("resumed_from", []) + [step]
        log(f"resumed from {d} (step {step}, best eval {best_eval})")
    atomic_json(meta_path, meta)

    metrics = open(os.path.join(out, "metrics.jsonl"), "a")
    model.train()
    torch.cuda.reset_peak_memory_stats()
    t_last, done_at_start = time.time(), step
    if step == 0 and held:
        ev = evaluate(model, held, args.loops)
        best_eval = ev
        metrics.write(json.dumps({"step": 0, "eval_loss": ev}) + "\n"); metrics.flush()
        log(f"step 0 eval_loss {ev:.4f}")

    while step < total_steps:
        epoch, pos = divmod(step, steps_per_epoch)
        perm = list(range(len(train)))
        random.Random(args.seed * 1000 + epoch).shuffle(perm)
        micro = [train[i] for i in perm[pos * args.grad_accum:(pos + 1) * args.grad_accum]]
        n_sup = sum(int((y[1:] != -100).sum()) for _, y in micro)
        loss_sum = 0.0
        for ids, labels in micro:
            n = int((labels[1:] != -100).sum())
            o = model(input_ids=ids[None].cuda(), labels=labels[None].cuda(), num_loops=args.loops)
            if not torch.isfinite(o.loss):
                raise RuntimeError(f"non-finite loss at step {step}")
            (o.loss * (n / n_sup)).backward()
            loss_sum += o.loss.float().item() * n
        for g in opt.param_groups:
            g["lr"] = lr_at(step, total_steps, warmup, args.learning_rate)
        gnorm = torch.nn.utils.clip_grad_norm_(params, args.max_grad_norm).item()
        opt.step()
        opt.zero_grad(set_to_none=True)
        step += 1
        rec = {"step": step, "epoch": round(step / steps_per_epoch, 3), "loss": loss_sum / max(1, n_sup),
               "grad_norm": gnorm, "lr": opt.param_groups[0]["lr"], "tokens": sum(len(x) for x, _ in micro)}

        if held and (step % args.eval_steps == 0 or step == total_steps):
            ev = evaluate(model, held, args.loops)
            rec["eval_loss"] = ev
            if not math.isfinite(ev) or (best_eval is not None and ev > args.divergence_stop_ratio * best_eval):
                meta["diverged"] = {"step": step, "eval_loss": ev, "best_eval": best_eval}
                atomic_json(meta_path, meta)
                metrics.write(json.dumps(rec) + "\n"); metrics.flush()
                log(f"DIVERGED at step {step}: eval loss {ev} vs best {best_eval}; no export")
                return EXIT_DIVERGED
            best_eval = ev if best_eval is None else min(best_eval, ev)
        metrics.write(json.dumps(rec) + "\n"); metrics.flush()

        now = time.time()
        rate = (now - started) / max(1, step - done_at_start)
        avail = mem_available_gb()
        log(f"step {step}/{total_steps} loss {rec['loss']:.4f}" + (f" eval {rec['eval_loss']:.4f}" if "eval_loss" in rec else "")
            + f" gnorm {gnorm:.3f} lr {rec['lr']:.2e} {now - t_last:.1f}s peak {torch.cuda.max_memory_allocated() / 2**30:.1f}G"
            + (f" avail {avail:.0f}G" if avail is not None else ""))
        t_last = now
        atomic_json(os.path.join(out, "progress.json"),
                    {"step": step, "total_steps": total_steps, "epoch": rec["epoch"], "loss": rec["loss"],
                     "best_eval": best_eval, "eta_hours": round(rate * (total_steps - step) / 3600, 2),
                     "peak_gib": round(torch.cuda.max_memory_allocated() / 2**30, 2), "updated": time.ctime()})
        if step % args.save_steps == 0 or step == total_steps or step in keep:
            save_checkpoint(model, opt, out, step,
                            {"step": step, "best_eval": best_eval, "total_steps": total_steps}, keep)
        if avail is not None and avail < args.min_available_gb:
            save_checkpoint(model, opt, out, step,
                            {"step": step, "best_eval": best_eval, "total_steps": total_steps}, keep)
            log(f"host memory {avail:.1f} GiB under the floor {args.min_available_gb}; checkpointed, exiting")
            return EXIT_MEMORY

    final = os.path.join(out, "final")
    model.save_pretrained(final)
    tok.save_pretrained(final)
    meta["memory"] = {"cuda_peak_allocated_gib": round(torch.cuda.max_memory_allocated() / 2**30, 2),
                      "cuda_peak_reserved_gib": round(torch.cuda.max_memory_reserved() / 2**30, 2)}
    meta["best_eval"] = best_eval
    meta["finished"] = time.ctime()
    atomic_json(meta_path, meta)
    log(f"final adapter in {final}")
    if not args.no_merge:
        merged = model.merge_and_unload()
        md = os.path.join(out, "merged")
        merged.config.n_recurrent_loops = args.loops
        merged.save_pretrained(md, safe_serialization=True)
        tok.save_pretrained(md)
        log(f"merged bf16 model in {md}")
    log("TRAIN_DONE")
    return 0


if __name__ == "__main__":
    sys.exit(main())
