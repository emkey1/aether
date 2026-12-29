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

## Load and PEFT results (BF16 checkpoint, one GPU)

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

## Reference parity

`tools/parity_check.py` checks the port against two references that run the same
weights:

* **vLLM**: NVIDIA's fork, branch `dory2-rebase-20261103` (commit `ff70447`),
  installed with the precompiled kernels of upstream `0b5a44fe` the card names, and
  served eager with `n_recurrent_loops` set per run;
* **llama.cpp**: the Dory2.0 fork at the card's pinned `c7a2009`, CUDA build,
  serving a BF16 GGUF made from the same safetensors by that fork's converter, with
  `dory2.num_loops` set per run.

Each prompt goes to the reference as token ids, decoded greedily for 100 tokens with
top-20 log-probs. The port then runs one teacher-forced forward over prompt plus
reference tokens and is compared position by position. Its own greedy `generate()`
is also compared token for token. vLLM also returns prompt log-probs, so with it
every prompt position is compared as well. The prompts are three short ones (prose,
code, arithmetic) and one of 2,264 tokens. Neither reference exposes raw logits,
so all gaps are in log-probabilities.

`tools/summarize_parity.py` also measures **the two references against each
other**, over the tokens both generated identically. They use different kernels,
so their disagreement is the noise floor any implementation can be held to.

Raw results are in `results/parity/*.json.gz` and the summaries in
`results/parity_{base,merged}_summary.json`. The table shows the worst value over
the 4 prompts. "≥1%" is the largest log-prob gap over tokens the reference gives at
least 1% probability.

| loops | vs | top-1 agree (gen.) | gap ≥1% | median top-1 gap | prompt positions: top-1, gap ≥1% |
|---|---|---|---|---|---|
| 1 | vLLM | 0.98 | 0.61 | 0.009 | 0.92, 0.34 |
| 1 | llama.cpp | 0.97 | 0.21 | 0.013 | |
| 1 | vLLM vs llama.cpp | | 0.17 | 0.011 | |
| 2 | vLLM | 0.99 | 0.58 | 0.002 | 1.00, 0.25 |
| 2 | llama.cpp | 0.98 | 0.28 | 0.004 | |
| 2 | vLLM vs llama.cpp | | 0.58 | 0.004 | |
| 4 | vLLM | 0.99 | 0.36 | 0.001 | 0.96, 1.10 |
| 4 | llama.cpp | 0.98 | 0.35 | 0.001 | |
| 4 | vLLM vs llama.cpp | | 0.37 | 0.001 | |

The largest gap over all top-20 tokens, tail included, is 0.30–0.75 at loops 1
and 2 and 1.5–1.8 at loops 4. The 1.5–1.8 is on tail tokens at log-prob −10. The
deep tail (−12 and below at confident positions) moves by whole nats under bf16
rounding in either engine, which is why the table gives the ≥1% measure.

* **Every top-1 disagreement is a near tie in the reference.** The reference's
  top-1/top-2 margin there is at most 0.125 nats (vLLM reports many of them as exact
  ties).
* **Greedy generation.** It matched the reference for all 100 tokens in 8 of 12
  vLLM runs. Against llama.cpp it matched up to the reference's own end of text, or
  all 100 tokens, in 7 of 12 runs; llama.cpp runs stop at end-of-generation, since
  its `ignore_eos` bans those tokens. Every divergence is at a near tie in both
  engines: the reference margin is ≤0.25 and the port margin ≤0.19. The references
  diverge from each other the same way: at loops 2 on the code prompt, vLLM and
  llama.cpp part after 3 tokens.
* **The largest gap.** The largest gap on a ≥1% token is 1.10 nats, at prompt
  position 1500 of the long prompt, loops 4, against vLLM
  (`results/parity/parity_long_vllm_4.json.gz` re-ran that case to locate it). Both
  engines put the top token (' water') at 99%. The gap is on the runner-up ' data':
  vLLM gives it 1.1%, just inside the band, and the port 3.3%. On that prompt, top-1
  agrees at 99.9% of the 2,263 prompt positions; the 3 misses are exact ties in
  vLLM. All 100 generated tokens match.

**Merged LoRA model.** The adapter from the smoke test was merged and saved, then
converted to GGUF for llama.cpp; vLLM loads the saved directory as is. It was
checked the same way (vLLM at loops 2, llama.cpp at 1, 2 and 4). Top-1 agreement
is 0.96–1.00, the ≥1% gap 0.18–0.39 (references against each other: 0.30), and the
median top-1 gap at most 0.012. One disagreement has a reference margin of 0.40;
the rest are at most 0.13.

What I could not reproduce or check:

* vLLM's per-request loop counts (V2 model runner) and last-loop KV caching. They
  are serving features, untested here; each run restarts the server at one loop
  count.
* Sampling-time behaviour beyond greedy.

## Reproducing the parity runs

* **vLLM.** In a container with torch 2.14 and CUDA 13, inside a clone of the fork:
  `VLLM_USE_PRECOMPILED=1 VLLM_PRECOMPILED_WHEEL_COMMIT=0b5a44fe08c86883a71223ec2920865ca5c1a227 pip install .`.
  Then serve:
  `vllm serve MODEL --served-model-name dory --hf-overrides '{"n_recurrent_loops": N, "recurrent_kv_cache_mode": "per_loop"}' --enforce-eager --no-enable-prefix-caching --max-model-len 8192`.
* **llama.cpp.** Use the card's CUDA build at `c7a2009` (on a GPU the default
  architectures miss, add `-DCMAKE_CUDA_ARCHITECTURES=<cc>`). Convert with that
  fork's `convert_hf_to_gguf.py MODEL --outtype bf16`. Under transformers 5,
  `import dory2` first, because AutoTokenizer reads the config and the base class
  rejects the "mlp" layer type. Serve with
  `--override-kv "dory2.num_loops=int:N,dory2.recurrent_kv_cache_mode=str:per_loop"`.
* `tools/parity_check.py MODEL --reference vllm|llamacpp --url URL --loops N --json OUT`
  for each loop count, then `tools/summarize_parity.py DIR TAG`.

## Training on Aether

`tools/train_dory2.py` fine-tunes the port with LoRA on an Aether dataset built by
`tools/aether_train_run.py dataset` (the `aether_instruction_sft.jsonl` and
`aether_repair_sft.jsonl` files). It is a plain PyTorch loop, because the Unsloth
trainer of the other families cannot load this architecture. It is resumable from
its own checkpoints, keeps chosen steps' adapters, stops on divergence (exit 6) or on
low host memory (exit 7), and ends with the final adapter and a merged bf16 model.
Run records are in `runs/`; the first is `runs/dory2-4b-v1.json` (loops 2, dataset
v3f-20261213, the recent runs' recipe).

`tools/score_board.sh` scores models on the board the other runs report (eight suites, no
guide, two repairs, the 1.2 grader), each served by NVIDIA's vLLM fork at a fixed loop
count, with a three-task smoke check first; it resumes like the run driver's score stage.

## Depth distillation

NVIDIA's last post-training stage has each loop count learn from the next one up.
`tools/depth_distill.py` is that method for the port: the model samples answers at loops 1, 2
and 3, and on those tokens loops 2, 3 and a frozen loops 4 are the teachers, with no reference
answers. Its docstring says where it differs from NVIDIA's description.
`tools/depth_distill.sh` alternates sampling (`tools/depth_sample.py`, under the vLLM fork) with
training rounds, and resumes. `tools/depth_prompts.py` builds the prompt file, and
`tools/test_depth_distill.py` checks the method on a tiny random model in the training image.
The first run is `runs/dory2-4b-dd1.json`. On fv3's 1,022 held-out tasks it
solved 823 at loops 2 against 799 for the model it started from (+2.35 points [+0.10, +4.60])
and 590 against 498 at loops 1 (+9.00 [+6.16, +11.94]). A second training seed
(`runs/dory2-4b-dd2.json`) repeats both gains. On a second machine the two seeds together gained
+3.18 points [+1.32, +5.09] at loops 2 and +9.00 [+6.26, +11.79] at loops 1, with no readable
change at loops 3 (+1.22 [-0.49, +2.94]) or loops 4 (-0.15 [-1.81, +1.52]).
