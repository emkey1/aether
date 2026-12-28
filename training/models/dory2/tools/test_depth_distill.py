#!/usr/bin/env python3
"""Checks of depth_distill.py and depth_sample.py on a tiny random Dory2.0 (CPU, naive GDP kernel).

Run where torch, transformers and peft are installed (the training image):
    python3 training/models/dory2/tools/test_depth_distill.py
"""

import os
import sys

import torch
import torch.nn.functional as F

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
import dory2  # noqa: E402,F401
from dory2.configuration_dory2 import Dory2Config  # noqa: E402
from dory2.modeling_dory2 import Dory2ForCausalLM  # noqa: E402
from dory2.tools import depth_distill as dd  # noqa: E402
from dory2.tools import depth_sample as ds  # noqa: E402
from peft import LoraConfig, get_peft_model  # noqa: E402


def test_losses():
    torch.manual_seed(0)
    x = torch.randn(3, 7, dtype=torch.float64, requires_grad=True)
    t = F.log_softmax(torch.randn(3, 7, dtype=torch.float64), -1)
    lp = F.log_softmax(x, -1)
    want = torch.autograd.grad(dd.exact_loss(lp, t), x, retain_graph=True)[0]
    got = torch.zeros_like(x)
    for pos in range(3):
        for y in range(7):  # the exact expectation over y drawn from the student
            one = dd.sampled_loss(lp[pos:pos + 1], t[pos:pos + 1], torch.tensor([y]))
            got += lp[pos, y].exp().detach() * torch.autograd.grad(one, x, retain_graph=True)[0]
    assert torch.allclose(got, want, atol=1e-12), (got - want).abs().max()
    assert dd.exact_loss(t, t).abs() < 1e-12


def tiny():
    torch.manual_seed(1)
    cfg = Dory2Config(
        vocab_size=50, hidden_size=48, num_hidden_layers=6, n_input_layers=2, n_recurrent_layers=2, n_output_layers=2,
        layer_types=["linear_attention", "mlp", "full_attention", "mlp", "linear_attention", "mlp"],
        num_attention_heads=6, num_key_value_heads=2, head_dim=8, intermediate_size=64,
        linear_num_value_heads=12, linear_value_head_dim=4, linear_num_key_heads=2, linear_key_head_dim=8,
        loop_conditioning_hidden_size=16, loop_adapter_rank=4, gdp_backend="naive",
        bos_token_id=1, eos_token_id=2, pad_token_id=2)
    m = Dory2ForCausalLM(cfg).float()
    with torch.no_grad():
        for n, p in m.named_parameters():
            if not torch.isfinite(p).all() or "A_log" in n or "dt_bias" in n:
                p.fill_(0.1)
            elif p.dim() == 2:  # large enough that the loop counts give clearly different outputs
                p.normal_(0.0, 1.0 if "lm_head" in n else 0.2)
    return get_peft_model(m, LoraConfig(r=32, lora_alpha=64, target_modules=dd.TARGETS, task_type="CAUSAL_LM"))


def test_model():
    m = tiny()
    names = [n for n, p in m.named_parameters() if p.requires_grad]
    for part in (".mixer.", ".gamma_head.", ".adapter_gate.", ".loop_seam.exit_gate.", ".loop_seam.input_mix."):
        assert any(part in n for n in names), part
    assert not any(x in n for n in names for x in ("state_update", "loop_conditioner", "loop_conditioning.up_proj"))
    ids, n = torch.arange(3, 23), 8
    full = m(input_ids=ids[None], num_loops=2).logits[0, n - 1:-1].float()
    part = dd.answer_logits(m, ids, n, 2)
    assert part.shape == (12, 50) and torch.allclose(full, part)
    lp = {k: F.log_softmax(part if k == 2 else dd.answer_logits(m, ids, n, k), -1) for k in (1, 2, 3, 4)}
    assert dd.exact_loss(lp[2], lp[3]).item() > 1e-2, "loop counts give the same output"

    m.train()
    opt = torch.optim.AdamW([p for p in m.parameters() if p.requires_grad], lr=1e-3)
    start4 = dd.teacher_logprobs(m, ids, n, 4, True)

    def gaps():
        """Per k: KL to its own teacher, and KL to the starting model's loops 4 (12 tokens summed)."""
        with torch.no_grad():
            s = {k: F.log_softmax(dd.answer_logits(m, ids, n, k), -1) for k in (1, 2, 3)}
            own = {k: dd.exact_loss(s[k], start4 if k == 3 else s[k + 1]).item() for k in s}
            return own, {k: dd.exact_loss(s[k], start4).item() for k in s}

    own0, top0 = gaps()
    for _ in range(240):
        for k in (1, 2, 3):
            t = dd.teacher_logprobs(m, ids, n, k + 1, frozen=k + 1 == 4)
            assert not t.requires_grad
            dd.exact_loss(F.log_softmax(dd.answer_logits(m, ids, n, k), -1), t).backward()
        opt.step()
        opt.zero_grad(set_to_none=True)
    own1, top1 = gaps()
    print("KL to its own teacher", own0, "->", own1)
    print("KL to the starting loops 4", top0, "->", top1)
    assert all(own1[k] < own0[k] / 2 for k in own0)
    assert all(top1[k] < top0[k] for k in top0) and sum(top1.values()) < sum(top0.values()) / 2
    assert torch.equal(dd.teacher_logprobs(m, ids, n, 4, True), start4), "the frozen teacher moved"
    assert not torch.equal(dd.teacher_logprobs(m, ids, n, 4, False), start4), "the adapter does nothing at loops 4"


def test_pick():
    rows = [{"id": i, "split": "held" if i < 4 else "train"} for i in range(24)]
    assert [r["id"] for r in ds.pick(rows, -1, 6, 2)] == [0, 1, 2, 3]
    seen = {}
    for rnd in range(10):
        got = [r["id"] for k in (1, 2, 3) for r in ds.pick(rows, rnd, 6, k)]
        assert len(got) == 6 == len(set(got)) and min(got) >= 4
        for k in (1, 2, 3):
            for r in ds.pick(rows, rnd, 6, k):
                seen.setdefault(r["id"], []).append(k)
    assert all(sorted(v) == [1, 2, 3] for v in seen.values()), seen  # 60 draws of 20 prompts: each at each k


if __name__ == "__main__":
    for f in (test_losses, test_pick, test_model):
        f()
        print("ok", f.__name__)
