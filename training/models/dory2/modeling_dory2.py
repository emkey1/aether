# Copyright 2026 the Aether project. Licensed under the Apache License, Version 2.0.
"""PyTorch / transformers implementation of NVIDIA's Dory2.0 looped hybrid model.

Written for fine-tuning (PEFT LoRA) of the published BF16 checkpoint, whose tensors it
loads unchanged. The authority for the computation is vLLM's ``dory2.py`` and its
gated delta product layer (``vllm/model_executor/models/dory2.py`` and
``vllm/model_executor/layers/mamba/gdn/gated_delta_product.py`` in the
``dory2-rebase-20261103`` branch of the vLLM fork the model card names); the
comments below name the vLLM pieces each part mirrors.

The model, in brief:

* 52 pre-norm residual sublayers, each a gated delta product (GDP) mixer, a
  grouped-query attention without positional embedding, or a squared-ReLU MLP
  (``config.layer_types``), split into an input block (14), a recurrent block (24)
  and an output block (14).
* The recurrent block runs ``num_loops`` times on a latent state that starts as the
  input block's output ``h``. Each loop runs it on ``state + h`` (on loops after the
  first, through a conditioned RMSNorm entry plus a conditioned mix of ``h``); the
  state update is ``state + sigmoid(W x + b) * softplus(alpha) * (out - state)``,
  then a conditioned exit gate.
* Every recurrent- and output-block sublayer is loop-conditioned (AdaLN-style FiLM
  of its normed input, a gated low-rank adapter and a branch gate), from a
  conditioning vector of the loop's progress and the loop budget.

What this port does not do: KV / recurrent-state caching (every forward runs the
whole sequence, so ``generate()`` works but is quadratic), padding other than on the
right (both mixers are causal, so right padding never reaches real tokens; left
padding would), and per-token loop counts.
"""

from __future__ import annotations

import math
from typing import Optional

import torch
import torch.nn.functional as F
from torch import nn
from torch.utils.checkpoint import checkpoint as _checkpoint

from transformers import GenerationMixin, PreTrainedModel
from transformers.modeling_outputs import BaseModelOutputWithPast, CausalLMOutputWithPast

from .configuration_dory2 import Dory2Config

try:
    from fla.ops.gated_delta_rule import chunk_gated_delta_rule as _fla_chunk_gdr
except Exception:  # pragma: no cover - fla absent: only the naive backend works
    _fla_chunk_gdr = None


# --------------------------------------------------------------------------- norms


class Dory2RMSNorm(nn.Module):
    """vLLM ``RMSNorm``: fp32 statistics, cast back, then the weight."""

    def __init__(self, hidden_size: int, eps: float) -> None:
        super().__init__()
        self.weight = nn.Parameter(torch.ones(hidden_size))
        self.eps = eps

    def forward(self, x: torch.Tensor) -> torch.Tensor:
        dtype = x.dtype
        xf = x.float()
        xf = xf * torch.rsqrt(xf.pow(2).mean(-1, keepdim=True) + self.eps)
        return xf.to(dtype) * self.weight


def gated_group_rms_norm(
    x: torch.Tensor, z: torch.Tensor, weight: torch.Tensor, eps: float, group: int
) -> torch.Tensor:
    """``rms_norm(x * silu(z)) * weight`` over groups of ``group`` channels, all in
    fp32 (vLLM ``gated_group_rms_norm``; ``RMSNormGated`` with
    ``norm_before_gate=False``)."""
    shape, dtype = x.shape, x.dtype
    y = x.float() * F.silu(z.float())
    y = y.view(*shape[:-1], shape[-1] // group, group)
    y = y * torch.rsqrt(y.pow(2).mean(-1, keepdim=True) + eps)
    return (y.view(shape) * weight.float()).to(dtype)


def _l2norm(x: torch.Tensor, eps: float = 1e-6) -> torch.Tensor:
    """FLA ``l2norm``: ``x / sqrt(sum(x^2) + eps)`` in fp32, cast back."""
    xf = x.float()
    return (xf * torch.rsqrt(xf.pow(2).sum(-1, keepdim=True) + eps)).to(x.dtype)


# --------------------------------------------------------------------------- mixers


class Dory2GatedDeltaProduct(nn.Module):
    """Gated delta product linear attention (vLLM ``GatedDeltaProductAttention``).

    Per token: projections ``z`` (output gate), ``m`` value copies, ``m`` key copies, a
    query, ``m`` write strengths ``b`` and a decay input ``a``. Values, keys and query
    pass one depthwise causal convolution (SiLU); keys and query are L2-normalized;
    ``beta = sigmoid(b)``; ``g = -exp(A_log) * softplus(a + dt_bias)``. The token runs
    ``m`` delta-rule steps on the state (decay on the first step only, the query read
    after the last), which is a gated delta rule over a virtual sequence of ``m``
    steps per token. Value head ``hv`` uses key group ``hv // (HV // H)``. The output
    passes a gated RMSNorm grouped by key group, and the output projection.
    """

    def __init__(self, config: Dory2Config) -> None:
        super().__init__()
        self.m = m = config.linear_num_householder
        self.num_v_heads = config.linear_num_value_heads
        self.num_k_heads = config.linear_num_key_heads
        self.head_v_dim = config.linear_value_head_dim
        self.head_k_dim = config.linear_key_head_dim
        self.value_dim = self.num_v_heads * self.head_v_dim
        self.key_dim = self.num_k_heads * self.head_k_dim
        self.conv_dim = m * self.value_dim + (m + 1) * self.key_dim
        self.kernel = config.linear_conv_kernel_dim
        self.backend = config.gdp_backend
        h = config.hidden_size
        # Checkpoint names: one matrix per role, the m copies of v, k, b stacked.
        self.z_proj = nn.Linear(h, self.value_dim, bias=False)
        self.v_proj = nn.Linear(h, m * self.value_dim, bias=False)
        self.k_proj = nn.Linear(h, m * self.key_dim, bias=False)
        self.q_proj = nn.Linear(h, self.key_dim, bias=False)
        self.b_proj = nn.Linear(h, m * self.num_v_heads, bias=False)
        self.a_proj = nn.Linear(h, self.num_v_heads, bias=False)
        # Channels v_0..v_{m-1}, k_0..k_{m-1}, q.
        self.conv1d = nn.Conv1d(
            self.conv_dim, self.conv_dim, self.kernel, groups=self.conv_dim, bias=False
        )
        self.A_log = nn.Parameter(torch.zeros(self.num_v_heads, dtype=torch.float32))
        self.dt_bias = nn.Parameter(torch.ones(self.num_v_heads))
        self.norm = nn.Module()
        self.norm.weight = nn.Parameter(torch.ones(self.value_dim))
        self.norm_eps = config.rms_norm_eps
        self.norm_group = self.value_dim // self.num_k_heads
        self.out_proj = nn.Linear(self.value_dim, h, bias=False)

    def _conv(self, mixed: torch.Tensor) -> torch.Tensor:
        """Depthwise causal conv + SiLU in fp32 (vLLM ``causal_conv1d``), cast back."""
        T = mixed.shape[1]
        w = self.conv1d.weight.float()
        y = F.conv1d(
            mixed.transpose(1, 2).float(), w, padding=self.kernel - 1, groups=self.conv_dim
        )[..., :T]
        return F.silu(y).to(mixed.dtype).transpose(1, 2)

    def forward(self, x: torch.Tensor) -> torch.Tensor:
        B, T, _ = x.shape
        m, HV, H, Vd, Kd = self.m, self.num_v_heads, self.num_k_heads, self.head_v_dim, self.head_k_dim
        z = self.z_proj(x)
        mixed = torch.cat([self.v_proj(x), self.k_proj(x), self.q_proj(x)], dim=-1)
        b = self.b_proj(x)
        a = self.a_proj(x)
        conv = self._conv(mixed)
        v, k, q = conv.split([m * self.value_dim, m * self.key_dim, self.key_dim], dim=-1)
        v = v.reshape(B, T, m, HV, Vd)
        k = _l2norm(k.reshape(B, T, m, H, Kd))
        q = _l2norm(q.reshape(B, T, H, Kd))
        g = -self.A_log.float().exp() * F.softplus(a.float() + self.dt_bias.float())
        beta = torch.sigmoid(b.view(B, T, m, HV))
        if self.backend == "naive":
            o = self._naive(q, k, v, g, beta)
        else:
            o = self._chunked(q, k, v, g, beta)
        o = gated_group_rms_norm(
            o.reshape(B, T, self.value_dim), z, self.norm.weight, self.norm_eps, self.norm_group
        )
        return self.out_proj(o)

    def _chunked(self, q, k, v, g, beta):
        """FLA's chunked gated delta rule over the virtual sequence (vLLM
        ``_virtual_inputs`` + ``chunk_gated_delta_rule``); differentiable."""
        if _fla_chunk_gdr is None:
            raise RuntimeError("gdp_backend='fla' needs flash-linear-attention (fla)")
        B, T, m, H, Kd = k.shape
        HV, Vd = v.shape[-2:]
        vq = torch.cat([q.new_zeros(B, T, m - 1, H, Kd), q.unsqueeze(2)], dim=2)
        vg = torch.cat([g.unsqueeze(2), g.new_zeros(B, T, m - 1, HV)], dim=2)
        o, _ = _fla_chunk_gdr(
            vq.reshape(B, T * m, H, Kd),
            k.reshape(B, T * m, H, Kd).contiguous(),
            v.reshape(B, T * m, HV, Vd).contiguous(),
            vg.reshape(B, T * m, HV),
            beta.reshape(B, T * m, HV).contiguous(),
            scale=Kd ** -0.5,
            output_final_state=False,
        )
        return o.view(B, T, m, HV, Vd)[:, :, -1]

    def _naive(self, q, k, v, g, beta):
        """Token-by-token fp32 recurrence, step for step vLLM's decode kernel
        (``fused_recurrent_gated_delta_product_kernel``). Slow; for checking."""
        B, T, m, H, Kd = k.shape
        HV, Vd = v.shape[-2:]
        rep = HV // H
        kf = k.float().repeat_interleave(rep, dim=3)  # [B,T,m,HV,K]
        qf = q.float().repeat_interleave(rep, dim=2) * Kd ** -0.5  # [B,T,HV,K]
        vf, bf = v.float(), beta.float()
        S = torch.zeros(B, HV, Vd, Kd, device=v.device, dtype=torch.float32)
        out = []
        for t in range(T):
            S = S * g[:, t].exp()[..., None, None]
            for s in range(m):
                ks = kf[:, t, s]  # [B,HV,K]
                vs = vf[:, t, s] - torch.einsum("bhvk,bhk->bhv", S, ks)
                vs = vs * bf[:, t, s][..., None]
                S = S + vs[..., :, None] * ks[..., None, :]
            out.append(torch.einsum("bhvk,bhk->bhv", S, qf[:, t]))
        return torch.stack(out, dim=1).to(v.dtype)


class Dory2Attention(nn.Module):
    """Grouped-query causal attention without positional embedding (vLLM
    ``Dory2Attention``), scale ``1/sqrt(head_dim)``."""

    def __init__(self, config: Dory2Config) -> None:
        super().__init__()
        self.num_heads = config.num_attention_heads
        self.num_kv_heads = config.num_key_value_heads
        self.head_dim = config.head_dim
        h = config.hidden_size
        self.q_proj = nn.Linear(h, self.num_heads * self.head_dim, bias=False)
        self.k_proj = nn.Linear(h, self.num_kv_heads * self.head_dim, bias=False)
        self.v_proj = nn.Linear(h, self.num_kv_heads * self.head_dim, bias=False)
        self.o_proj = nn.Linear(self.num_heads * self.head_dim, h, bias=False)

    def forward(self, x: torch.Tensor) -> torch.Tensor:
        B, T, _ = x.shape
        q = self.q_proj(x).view(B, T, self.num_heads, self.head_dim).transpose(1, 2)
        k = self.k_proj(x).view(B, T, self.num_kv_heads, self.head_dim).transpose(1, 2)
        v = self.v_proj(x).view(B, T, self.num_kv_heads, self.head_dim).transpose(1, 2)
        rep = self.num_heads // self.num_kv_heads
        k = k.repeat_interleave(rep, dim=1)
        v = v.repeat_interleave(rep, dim=1)
        o = F.scaled_dot_product_attention(
            q, k, v, is_causal=True, scale=1.0 / math.sqrt(self.head_dim)
        )
        return self.o_proj(o.transpose(1, 2).reshape(B, T, -1))


class Dory2MLP(nn.Module):
    """Squared-ReLU MLP (vLLM ``Dory2MLP``)."""

    def __init__(self, config: Dory2Config) -> None:
        super().__init__()
        self.up_proj = nn.Linear(config.hidden_size, config.intermediate_size, bias=False)
        self.down_proj = nn.Linear(config.intermediate_size, config.hidden_size, bias=False)

    def forward(self, x: torch.Tensor) -> torch.Tensor:
        return self.down_proj(F.relu(self.up_proj(x)).square())


# --------------------------------------------------------------------------- loops


def _sinusoidal_embedding(value: float, dim: int, like: torch.Tensor) -> torch.Tensor:
    half = dim // 2
    freqs = torch.exp(
        -math.log(100.0) * torch.arange(half, device=like.device, dtype=torch.float32) / half
    )
    args = value * freqs * 100.0
    return torch.cat([torch.cos(args), torch.sin(args)]).to(like.dtype)


class Dory2LoopConditioner(nn.Module):
    """``(progress, budget) -> c``: sinusoidal embeddings, Linear, SiLU, Linear."""

    def __init__(self, cond_dim: int) -> None:
        super().__init__()
        self.cond_dim = cond_dim
        self.mlp = nn.Sequential(
            nn.Linear(2 * cond_dim, cond_dim), nn.SiLU(), nn.Linear(cond_dim, cond_dim)
        )

    def forward(self, progress: float, budget: float) -> torch.Tensor:
        like = self.mlp[0].bias
        return self.mlp(
            torch.cat(
                [
                    _sinusoidal_embedding(progress, self.cond_dim, like),
                    _sinusoidal_embedding(budget, self.cond_dim, like),
                ]
            )
        )


class Dory2LoopConditioning(nn.Module):
    """Heads and low-rank adapter of one conditioned sublayer (vLLM
    ``Dory2LoopConditioning``)."""

    def __init__(self, config: Dory2Config) -> None:
        super().__init__()
        hidden, cond, rank = (
            config.hidden_size,
            config.loop_conditioning_hidden_size,
            config.loop_adapter_rank,
        )
        self.gamma_head = nn.Linear(cond, hidden)
        self.beta_head = nn.Linear(cond, hidden)
        self.gate_head = nn.Linear(cond, hidden)
        self.up_proj = nn.Linear(rank, hidden, bias=False) if rank else None
        self.down_proj = nn.Linear(hidden, rank, bias=False) if rank else None
        self.adapter_gate = nn.Linear(cond, rank) if rank else None

    def vectors(self, c: torch.Tensor):
        return (
            1 + self.gamma_head(c),  # scale
            self.beta_head(c),  # shift
            self.adapter_gate(c) if self.adapter_gate is not None else None,
            1 + self.gate_head(c),  # branch gate
        )

    def modulate(self, normed: torch.Tensor, vec) -> torch.Tensor:
        scale, shift, adapter_gate, _ = vec
        y = scale * normed + shift
        if self.up_proj is not None:
            y = y + self.up_proj(adapter_gate * self.down_proj(y))
        return y


class Dory2LoopSeam(nn.Module):
    """Loop entry (re-entries: conditioned RMSNorm of the loop input plus a mix of the
    input block's output) and exit (gated blend from the pre-loop state)."""

    def __init__(self, config: Dory2Config) -> None:
        super().__init__()
        hidden, cond = config.hidden_size, config.loop_conditioning_hidden_size
        self.entry_norm = Dory2RMSNorm(hidden, config.rms_norm_eps)
        self.entry_gamma = nn.Linear(cond, hidden)
        self.entry_beta = nn.Linear(cond, hidden)
        self.exit_gate = nn.Linear(cond, hidden)
        self.input_mix = nn.Linear(cond, hidden) if config.loop_input_mixing else None

    def entry(self, loop_input, input_h, c):
        out = (1 + self.entry_gamma(c)) * self.entry_norm(loop_input) + self.entry_beta(c)
        if self.input_mix is not None:
            out = out + self.input_mix(c) * input_h
        return out

    def exit(self, state, new_state, c, loop: int):
        # The first loop's exit starts open, later loops' exits start closed.
        prior = 1.0 if loop == 0 else 0.0
        return state + (prior + self.exit_gate(c)) * (new_state - state)


class Dory2StateUpdate(nn.Module):
    """``state + sigmoid(W x + b) * softplus(base_alpha_raw) * (new - state)``."""

    def __init__(self, config: Dory2Config) -> None:
        super().__init__()
        self.proj = nn.Linear(config.hidden_size, config.hidden_size, bias=True)
        self.base_alpha_raw = nn.Parameter(torch.zeros(config.hidden_size))

    def forward(self, state, new_state, loop_input):
        beta = torch.sigmoid(self.proj(loop_input)) * F.softplus(self.base_alpha_raw)
        return state + beta * (new_state - state)


# --------------------------------------------------------------------------- layers


class Dory2DecoderLayer(nn.Module):
    """One pre-norm residual sublayer (vLLM ``Dory2DecoderLayer``)."""

    def __init__(self, config: Dory2Config, layer_idx: int) -> None:
        super().__init__()
        self.layer_idx = layer_idx
        self.layer_type = config.layer_types[layer_idx]
        self.norm = Dory2RMSNorm(config.hidden_size, config.rms_norm_eps)
        if self.layer_type == "linear_attention":
            self.mixer = Dory2GatedDeltaProduct(config)
        elif self.layer_type == "full_attention":
            self.mixer = Dory2Attention(config)
        else:
            self.mixer = Dory2MLP(config)
        self.loop_conditioning = (
            Dory2LoopConditioning(config) if layer_idx >= config.n_input_layers else None
        )

    def forward(self, hidden_states: torch.Tensor, c: Optional[torch.Tensor] = None):
        residual = hidden_states
        h = self.norm(hidden_states)
        vec = None
        if c is not None:
            vec = self.loop_conditioning.vectors(c)
            h = self.loop_conditioning.modulate(h, vec)
        h = self.mixer(h)
        if vec is not None:
            h = h * vec[3]
        return residual + h


class Dory2PreTrainedModel(PreTrainedModel):
    config_class = Dory2Config
    base_model_prefix = "model"
    supports_gradient_checkpointing = True
    _no_split_modules = ["Dory2DecoderLayer"]
    _keep_in_fp32_modules = ["A_log"]
    _supports_sdpa = True
    _is_stateful = True  # no KV cache: generate() re-runs the whole sequence

    def _init_weights(self, module):
        # The port is for loading the published checkpoint; plain init for the rest.
        std = 0.02
        if isinstance(module, nn.Linear):
            module.weight.data.normal_(0.0, std)
            if module.bias is not None:
                module.bias.data.zero_()
        elif isinstance(module, nn.Embedding):
            module.weight.data.normal_(0.0, std)


class Dory2Model(Dory2PreTrainedModel):
    def __init__(self, config: Dory2Config) -> None:
        super().__init__(config)
        self.embed_tokens = nn.Embedding(config.vocab_size, config.hidden_size)
        self.layers = nn.ModuleList(
            [Dory2DecoderLayer(config, i) for i in range(config.num_hidden_layers)]
        )
        self.norm_f = Dory2RMSNorm(config.hidden_size, config.rms_norm_eps)
        self.loop_conditioner = Dory2LoopConditioner(config.loop_conditioning_hidden_size)
        self.loop_seam = Dory2LoopSeam(config)
        self.state_update = Dory2StateUpdate(config)
        self.gradient_checkpointing = False
        self.post_init()

    def get_input_embeddings(self):
        return self.embed_tokens

    def set_input_embeddings(self, value):
        self.embed_tokens = value

    def loop_conditions(self, num_loops: int) -> list[torch.Tensor]:
        """Conditioning vectors of a ``num_loops``-loop forward: one per loop, then the
        output block's (vLLM ``build_loop_tables``, here with gradients)."""
        kmax = self.config.loop_conditioning_max_loops
        budget = min(num_loops, kmax) / kmax
        return [
            self.loop_conditioner((t + 1) / num_loops if t < num_loops else 1.0, budget)
            for t in range(num_loops + 1)
        ]

    def _layer(self, i: int, h: torch.Tensor, c: Optional[torch.Tensor] = None):
        layer = self.layers[i]
        if self.gradient_checkpointing and self.training and torch.is_grad_enabled():
            return _checkpoint(layer, h, c, use_reentrant=False)
        return layer(h, c)

    def forward(
        self,
        input_ids: Optional[torch.LongTensor] = None,
        inputs_embeds: Optional[torch.Tensor] = None,
        num_loops: Optional[int] = None,
        output_hidden_states: bool = False,
        **kwargs,
    ) -> BaseModelOutputWithPast:
        cfg = self.config
        num_loops = cfg.n_recurrent_loops if num_loops is None else int(num_loops)
        if num_loops < 1:
            raise ValueError("num_loops must be >= 1")
        h = inputs_embeds if inputs_embeds is not None else self.embed_tokens(input_ids)
        all_hidden = [] if output_hidden_states else None
        n_in, n_rec = cfg.n_input_layers, cfg.n_recurrent_layers
        for i in range(n_in):
            h = self._layer(i, h)
            if all_hidden is not None:
                all_hidden.append(h)
        conds = self.loop_conditions(num_loops)
        input_h, state = h, h
        for loop in range(num_loops):
            c = conds[loop]
            loop_input = state + input_h
            x = loop_input if loop == 0 else self.loop_seam.entry(loop_input, input_h, c)
            for i in range(n_in, n_in + n_rec):
                x = self._layer(i, x, c)
            new_state = self.state_update(state, x, loop_input)
            state = self.loop_seam.exit(state, new_state, c, loop)
            if all_hidden is not None:
                all_hidden.append(state)
        h = state
        c = conds[num_loops]
        for i in range(n_in + n_rec, cfg.num_hidden_layers):
            h = self._layer(i, h, c)
            if all_hidden is not None:
                all_hidden.append(h)
        h = self.norm_f(h)
        return BaseModelOutputWithPast(
            last_hidden_state=h,
            hidden_states=tuple(all_hidden) if all_hidden is not None else None,
        )


class Dory2ForCausalLM(Dory2PreTrainedModel, GenerationMixin):
    _tied_weights_keys = []

    def __init__(self, config: Dory2Config) -> None:
        super().__init__(config)
        self.model = Dory2Model(config)
        self.vocab_size = config.vocab_size
        self.lm_head = nn.Linear(config.hidden_size, config.vocab_size, bias=False)
        self.post_init()

    def get_input_embeddings(self):
        return self.model.embed_tokens

    def set_input_embeddings(self, value):
        self.model.embed_tokens = value

    def get_output_embeddings(self):
        return self.lm_head

    def set_output_embeddings(self, value):
        self.lm_head = value

    def forward(
        self,
        input_ids: Optional[torch.LongTensor] = None,
        attention_mask: Optional[torch.Tensor] = None,
        inputs_embeds: Optional[torch.Tensor] = None,
        labels: Optional[torch.LongTensor] = None,
        num_loops: Optional[int] = None,
        logits_to_keep: int = 0,
        output_hidden_states: bool = False,
        **kwargs,
    ) -> CausalLMOutputWithPast:
        """``attention_mask`` is accepted for API compatibility only: pad on the right.
        ``logits_to_keep``: compute logits for only the last N positions (0: all)."""
        out = self.model(
            input_ids=input_ids,
            inputs_embeds=inputs_embeds,
            num_loops=num_loops,
            output_hidden_states=output_hidden_states,
        )
        h = out.last_hidden_state
        if logits_to_keep:
            h = h[:, -logits_to_keep:]
        logits = self.lm_head(h)
        loss = None
        if labels is not None:
            shift_logits = logits[:, :-1].float()
            shift_labels = labels[:, 1:].to(shift_logits.device)
            loss = F.cross_entropy(
                shift_logits.reshape(-1, shift_logits.shape[-1]),
                shift_labels.reshape(-1),
                ignore_index=-100,
            )
        return CausalLMOutputWithPast(
            loss=loss, logits=logits, hidden_states=out.hidden_states
        )

    def prepare_inputs_for_generation(self, input_ids, **kwargs):
        # No cache: every step re-runs the whole sequence.
        model_inputs = {"input_ids": input_ids, "logits_to_keep": 1}
        if "num_loops" in kwargs and kwargs["num_loops"] is not None:
            model_inputs["num_loops"] = kwargs["num_loops"]
        return model_inputs


def register() -> None:
    """Register the classes with transformers' Auto* factories (idempotent)."""
    from transformers import AutoConfig, AutoModel, AutoModelForCausalLM

    try:
        AutoConfig.register("dory2", Dory2Config)
    except ValueError:
        pass
    for auto, cls in ((AutoModel, Dory2Model), (AutoModelForCausalLM, Dory2ForCausalLM)):
        try:
            auto.register(Dory2Config, cls)
        except ValueError:
            pass
