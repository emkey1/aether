# Dory2.0 for transformers (fine-tuning port)

A PyTorch / transformers implementation of NVIDIA's
`nvidia/NVIDIA-Nemotron-Labs-Dory2.0-4B-BF16`, a looped 4B hybrid model (licence
OpenMDW-1.1, derivatives allowed). NVIDIA ships the checkpoint without modelling
code, and transformers has only Dory **1.0**, a different architecture. This port
makes the checkpoint trainable with PEFT LoRA, for Aether fine-tuning.

The authority for the computation is vLLM's implementation in the fork the model
card names (`fladhak/vllm`, branch `dory2-rebase-20261103`):
`vllm/model_executor/models/dory2.py`,
`vllm/model_executor/layers/mamba/gdn/gated_delta_product.py` and
`vllm/model_executor/layers/mamba/ops/gated_delta_product.py`. The docstrings in
`modeling_dory2.py` name the vLLM piece each part mirrors.

## Use

```python
import sys; sys.path.insert(0, "training/models")
import dory2                      # registers model_type "dory2" with the Auto* classes
from transformers import AutoModelForCausalLM
model = AutoModelForCausalLM.from_pretrained(MODEL_DIR, dtype=torch.bfloat16)
out = model(input_ids, labels=labels, num_loops=2)      # loop count per call
model.generate(input_ids, max_new_tokens=100, do_sample=False, num_loops=2)
```

`num_loops` defaults to the checkpoint's `n_recurrent_loops` (4). The card
recommends 2 as the starting point. Requirements: transformers (tested 5.24), torch,
and flash-linear-attention (`fla`, tested 0.5.2) for the trainable GDP kernel.
`config.gdp_backend = "naive"` switches to a token-by-token fp32 recurrence, slow
and meant for checking only.

## What it is

* 52 pre-norm residual sublayers (`config.layer_types`): 23 gated delta product
  (GDP), 6 grouped-query attention without positional embedding, 23 squared-ReLU
  MLP. They are split 14 input / 24 recurrent / 14 output.
* The recurrent block runs `num_loops` times on a state that starts as the input
  block's output `h`. Each loop runs it on `state + h`; loops after the first enter
  through a conditioned RMSNorm plus a conditioned mix of `h`. Then comes a
  state update (`sigmoid(Wx+b) * softplus(alpha)` blend) and a conditioned exit
  gate, which starts open on loop 0 and closed on later loops.
* Each recurrent- and output-block sublayer is loop-conditioned: FiLM scale and
  shift of its normed input, a gated rank-256 adapter and a branch gate. All
  of them come from a 256-d vector of (progress `t/K`, budget `min(K,4)/4`).
* GDP: `z`, `m=3` value copies, `m` key copies, query, `m` write strengths, decay
  input. Values, keys and query share one depthwise causal conv (SiLU); keys and
  query are L2-normalized. `beta = sigmoid(b)`, `g = -exp(A_log)*softplus(a+dt_bias)`.
  Each token runs `m` delta-rule steps, with the decay on the first and the query
  read after the last. That is a gated delta rule over a virtual sequence of `m`
  steps per token, which is how vLLM runs it too. Value head `hv` uses key group
  `hv // 12`. The output goes through a gated RMSNorm (`norm(x*silu(z))`) grouped
  per key group (384 channels), then `out_proj`.

The GDP layer calls `fla.ops.gated_delta_rule.chunk_gated_delta_rule` on that
virtual sequence, so backward works. It does not use fla's packaged
`GatedDeltaProduct` layer, which differs from NVIDIA's in two places: its output
norm is per head rather than per key group, and by default it scales beta to
`[0, 2)` (`allow_neg_eigval`).

Not implemented: KV / recurrent-state caching (each forward runs the whole
sequence, so `generate()` works but is quadratic), left padding (pad on the right:
both mixers are causal), per-token loop counts and last-loop KV caching (serving
features).

## LoRA targets, and why the loop machinery stays frozen

`tools/peft_smoke.py` targets the mixer projections only, anchored on `.mixer.`:
attention `q/k/v/o_proj`, GDP `z/q/k/v/out_proj` and MLP `up/down_proj`. That is
185 modules and 25.3M trainable parameters at rank 16. The pattern has to be
anchored because the loop-conditioning modules also have `up_proj`/`down_proj`.

Frozen on purpose:

* **Loop conditioning** (per-sublayer FiLM heads and rank-256 adapters, the
  conditioner MLP, the seam and the state update). These calibrate one shared
  block to every loop count from 1 to 4 (the card's "elastic" loops). An Aether run
  at one loop count would push them toward that count alone and could quietly
  break the others. A LoRA on the rank-256 adapters would also only be a low-rank
  update of a low-rank map. If a run should specialise one loop count on purpose,
  unfreeze them then and evaluate the other counts.
* **GDP gates `a_proj` / `b_proj`.** Their outputs are 96 and 288 wide (decay and
  write strength per head), so a rank-16 LoRA there is nearly full rank. They set
  the recurrent memory's time scales, which code-domain data has no reason to move.

## Results so far (BF16 checkpoint, one GPU)

`results/load_check.json` (`tools/load_check.py`):

* 774 of 774 checkpoint tensors loaded through `AutoModelForCausalLM`; no missing,
  unexpected or mis-shaped keys; 4.116B parameters; `A_log` kept in fp32, as vLLM
  does.
* The chunked fla path and the naive fp32 recurrence (written step for step after
  vLLM's decode kernel) agree on top-1 at every position, at loops 1, 2 and 4. The
  largest logit gap is 0.43 / 0.38 / 0.31 and the mean about 0.04, which is bf16
  rounding between the two kernels.
* `generate()` gives the same sensible greedy continuation at loops 1, 2 and 4.

`results/peft_smoke_report.json` (`tools/peft_smoke.py`), LoRA r=16 on bf16 weights,
loops=2, gradient checkpointing on, 4 chat-formatted Aether seed pairs (loss on
the answers only), AdamW 2e-4:

* loss 0.918 → 0.187 (step 5) → 0.0079 (step 10) → 0.0002 (step 19), finite
  throughout;
* peak 9.9 GiB allocated (10.6 GiB reserved) at batch 4 × ~210 tokens;
* the merged model (`merge_and_unload`) matches the adapter model on top-1 at
  every position of an unrelated prompt, with a largest logit gap of 0.375 (bf16
  rounding of the merged weights). The merged weights save under the checkpoint's
  own tensor names, so a reference engine can load them.

**Reference parity: not measured yet.** `tools/parity_check.py` compares the port
against NVIDIA's vLLM fork or the Dory2.0 llama.cpp fork. Both run the same weights,
and the tool reports prompt and generated positions, top-1 agreement, the largest
log-prob gap over the reference's top-k, and a 100-token greedy match. The prompts
are three short ones and one of about 2k tokens. Neither reference server has been
built yet.
