#!/usr/bin/env python3
"""Depth distillation for the Dory2.0 port: loop k+1 teaches loop k, token by token.

After NVIDIA's post-training stage of that name (their Dory2.0 blog post). The model answers a
prompt at k loops (depth_sample.py); on those same tokens the k+1-loop pass is the teacher:

    2 teaches 1, 3 teaches 2, and 4 teaches 3.

The 4-loop teacher is frozen at the starting weights and anchors the ladder. The teachers at 2
and 3 are the weights being trained, without gradient. No reference answer or grader is used.

Loss. NVIDIA takes a policy-gradient step with the per-token advantage
log p_{k+1}(y) - log p_k(y) on the sampled token y (--loss sampled). Averaged over y drawn from
p_k, that step is exactly the gradient of KL(p_k || p_{k+1}) at each position, so the default,
--loss exact, computes that KL over the whole vocabulary: the same expected update without the
noise of one sampled token, which matters in a run this small. test_depth_distill.py checks it.

What trains. A new LoRA over the starting model: the mixer projections train_dory2.py uses, plus
the loop-conditioning heads (FiLM, gates, seam). train_dory2.py freezes those because one loop
count would pull them away from the others; here every loop count below 4 has its own target.
Loops 4 has none, so the evaluation reports its drift from the starting model.

One call trains one round (one pass over that round's samples) and writes OUT/round-R (adapter,
optimizer, metrics) and OUT/merged, the model the next round samples from. depth_distill.sh runs
the rounds. The evaluation uses fixed held-out answers sampled from the starting model: at each k,
KL to the starting model's loops 4 ("to4") and loops k+1 ("to_next").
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
import torch.nn.functional as F

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
import dory2  # noqa: E402,F401
from dory2.tools.train_dory2 import LORA_TARGETS, atomic_json, log, lr_at, mem_available_gb  # noqa: E402

TARGETS = (
    LORA_TARGETS
    + r"|model\.layers\.\d+\.loop_conditioning\.(gamma_head|beta_head|gate_head|adapter_gate)"
    + r"|model\.loop_seam\.(entry_gamma|entry_beta|exit_gate|input_mix)"
)
TOP = 4  # the frozen teacher's loop count


def answer_logits(peft_model, ids: torch.Tensor, n_prompt: int, loops: int) -> torch.Tensor:
    """Logits (fp32) that predict each answer token: positions n_prompt-1 .. end-1."""
    lm = peft_model.get_base_model()
    h = lm.model(input_ids=ids[None], num_loops=loops).last_hidden_state[0, n_prompt - 1:-1]
    return lm.lm_head(h).float()


@torch.no_grad()
def teacher_logprobs(peft_model, ids, n_prompt, loops: int, frozen: bool) -> torch.Tensor:
    if frozen:
        with peft_model.disable_adapter():
            return F.log_softmax(answer_logits(peft_model, ids, n_prompt, loops), -1)
    return F.log_softmax(answer_logits(peft_model, ids, n_prompt, loops), -1)


def exact_loss(student_lp, teacher_lp):
    """Summed over positions: KL(student || teacher)."""
    return (student_lp.exp() * (student_lp - teacher_lp)).sum()


def sampled_loss(student_lp, teacher_lp, y):
    """Summed policy-gradient surrogate with advantage log p_teacher(y) - log p_student(y)."""
    s = student_lp.gather(-1, y[:, None])[:, 0]
    adv = (teacher_lp.gather(-1, y[:, None])[:, 0] - s).detach()
    return -(adv * s).sum()


def load_samples(paths, max_len):
    out = []
    for p in paths:
        for line in open(p, encoding="utf-8"):
            r = json.loads(line)
            if r["ids"] and len(r["prompt_ids"]) + len(r["ids"]) <= max_len:
                out.append({"loops": r["loops"], "n": len(r["prompt_ids"]), "len": len(r["ids"]),
                            "ids": torch.tensor(r["prompt_ids"] + r["ids"])})
    return out


@torch.no_grad()
def evaluate(model, held):
    """Per k: mean KL per token to the starting model at loops 4 and at loops k+1. Loops 4 is
    measured on loops 3's answers."""
    model.eval()
    tot = {k: [0.0, 0.0, 0] for k in range(1, TOP + 1)}
    for s in held:
        ids = s["ids"].cuda()
        t4 = teacher_logprobs(model, ids, s["n"], TOP, True)
        for k in ([3, TOP] if s["loops"] == 3 else [s["loops"]]):
            lp = F.log_softmax(answer_logits(model, ids, s["n"], k), -1)
            tn = t4 if k >= TOP - 1 else teacher_logprobs(model, ids, s["n"], k + 1, True)
            tot[k][0] += exact_loss(lp, t4).item()
            tot[k][1] += exact_loss(lp, tn).item()
            tot[k][2] += s["len"]
    model.train()
    return {f"loops{k}": {"to4": round(a / max(1, n), 5), "to_next": round(b / max(1, n), 5)}
            for k, (a, b, n) in tot.items()}


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("model_dir", help="the starting model (merged bf16)")
    ap.add_argument("--samples", nargs="+", required=True)
    ap.add_argument("--held", nargs="+", required=True)
    ap.add_argument("--output-dir", required=True)
    ap.add_argument("--round", type=int, required=True)
    ap.add_argument("--total-steps", type=int, required=True, help="optimizer steps over all rounds (lr schedule)")
    ap.add_argument("--loss", choices=("exact", "sampled"), default="exact")
    ap.add_argument("--learning-rate", type=float, default=5e-5)
    ap.add_argument("--warmup-ratio", type=float, default=0.03)
    ap.add_argument("--grad-accum", type=int, default=8)
    ap.add_argument("--max-grad-norm", type=float, default=1.0)
    ap.add_argument("--lora-r", type=int, default=32)
    ap.add_argument("--lora-alpha", type=int, default=64)
    ap.add_argument("--max-seq-length", type=int, default=6144)
    ap.add_argument("--seed", type=int, default=3407)
    ap.add_argument("--min-available-gb", type=float, default=6.0)
    ap.add_argument("--no-merge", action="store_true")
    a = ap.parse_args()

    from peft import LoraConfig, get_peft_model, set_peft_model_state_dict
    from safetensors.torch import load_file
    from transformers import AutoModelForCausalLM, AutoTokenizer

    done = os.path.join(a.output_dir, f"round-{a.round}")
    prev = os.path.join(a.output_dir, f"round-{a.round - 1}")
    if os.path.exists(os.path.join(done, "state.json")):
        log(f"round {a.round} is already done")
        return 0
    os.makedirs(a.output_dir, exist_ok=True)
    torch.manual_seed(a.seed + a.round)
    samples, held = load_samples(a.samples, a.max_seq_length), load_samples(a.held, a.max_seq_length)
    random.Random(a.seed * 1000 + a.round).shuffle(samples)

    model = AutoModelForCausalLM.from_pretrained(a.model_dir, dtype=torch.bfloat16).cuda()
    model.config.use_cache = False
    model.gradient_checkpointing_enable(gradient_checkpointing_kwargs={"use_reentrant": False})
    model = get_peft_model(model, LoraConfig(r=a.lora_r, lora_alpha=a.lora_alpha, lora_dropout=0.0,
                                             target_modules=TARGETS, task_type="CAUSAL_LM"))
    params = [p for p in model.parameters() if p.requires_grad]
    opt = torch.optim.AdamW(params, lr=a.learning_rate, weight_decay=0.0, betas=(0.9, 0.999))
    step, history = 0, []
    if a.round > 0:
        st = json.load(open(os.path.join(prev, "state.json")))
        step, history = st["step"], st["eval"]
        set_peft_model_state_dict(model, load_file(os.path.join(prev, "adapter_model.safetensors")))
        opt.load_state_dict(torch.load(os.path.join(prev, "optimizer.pt"), map_location="cuda"))
    names = [n for n, _ in model.named_parameters() if n.endswith("lora_A.default.weight")]
    log(f"round {a.round}: {len(samples)} answers, {sum(s['len'] for s in samples)} answer tokens; "
        f"{len(held)} held; step {step}/{a.total_steps}; LoRA {len(names)} modules "
        f"({sum('.mixer.' not in n for n in names)} loop conditioning), {sum(p.numel() for p in params)} parameters")
    model.train()
    if a.round == 0:
        history.append({"step": 0, **evaluate(model, held)})
        log(f"eval at the start {json.dumps(history[-1])}")

    warmup, rows = max(1, int(a.total_steps * a.warmup_ratio)), []
    for lo in range(0, len(samples), a.grad_accum):
        t0, micro = time.time(), samples[lo:lo + a.grad_accum]
        n_tok, per_k = sum(s["len"] for s in micro), {}
        for s in micro:
            ids, k = s["ids"].cuda(), s["loops"]
            t_lp = teacher_logprobs(model, ids, s["n"], k + 1, frozen=k + 1 == TOP)
            s_lp = F.log_softmax(answer_logits(model, ids, s["n"], k), -1)
            kl = exact_loss(s_lp, t_lp)
            loss = kl if a.loss == "exact" else sampled_loss(s_lp, t_lp, ids[s["n"]:])
            if not torch.isfinite(loss):
                raise RuntimeError(f"non-finite loss at step {step}")
            (loss / n_tok).backward()
            q = per_k.setdefault(k, [0.0, 0])
            q[0] += kl.item()
            q[1] += s["len"]
        for g in opt.param_groups:
            g["lr"] = lr_at(step, a.total_steps, warmup, a.learning_rate)
        gnorm = torch.nn.utils.clip_grad_norm_(params, a.max_grad_norm).item()
        opt.step()
        opt.zero_grad(set_to_none=True)
        step += 1
        rows.append({"step": step, "kl": {k: round(v[0] / v[1], 5) for k, v in sorted(per_k.items())},
                     "grad_norm": round(gnorm, 4), "lr": opt.param_groups[0]["lr"], "tokens": n_tok})
        avail = mem_available_gb()
        log(f"step {step}/{a.total_steps} kl {rows[-1]['kl']} gnorm {gnorm:.3f} {time.time() - t0:.1f}s "
            f"peak {torch.cuda.max_memory_allocated() / 2**30:.1f}G" + (f" avail {avail:.0f}G" if avail else ""))
        if not math.isfinite(gnorm):
            raise RuntimeError(f"non-finite gradient at step {step}")
        if avail is not None and avail < a.min_available_gb:
            log("host memory under the floor; stopping, this round will run again")
            return 7

    history.append({"step": step, **evaluate(model, held)})
    log(f"eval after round {a.round} {json.dumps(history[-1])}")
    tmp = done + ".tmp"
    shutil.rmtree(tmp, ignore_errors=True)
    model.save_pretrained(tmp)
    torch.save(opt.state_dict(), os.path.join(tmp, "optimizer.pt"))
    with open(os.path.join(tmp, "metrics.jsonl"), "w") as fh:
        fh.writelines(json.dumps(r) + "\n" for r in rows)
    if not a.no_merge:
        merged, new = os.path.join(a.output_dir, "merged"), os.path.join(a.output_dir, "merged.tmp")
        shutil.rmtree(new, ignore_errors=True)
        m = model.merge_and_unload()
        m.save_pretrained(new, safe_serialization=True)
        AutoTokenizer.from_pretrained(a.model_dir).save_pretrained(new)
        shutil.rmtree(merged, ignore_errors=True)
        os.replace(new, merged)
    atomic_json(os.path.join(tmp, "state.json"), {"step": step, "eval": history, "args": vars(a)})
    os.replace(tmp, done)
    if a.round > 0:  # the optimizer state is only needed by the next round
        os.remove(os.path.join(prev, "optimizer.pt"))
    log(f"ROUND_DONE {a.round}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
