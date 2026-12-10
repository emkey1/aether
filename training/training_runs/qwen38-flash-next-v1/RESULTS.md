# qwen38-flash-next-v1: results (2026-12-09, guided passes 2026-12-10)

**With no guide, the first Aether fine-tune of Qwen3.8-Flash-Next solves as many benchmark tasks after repair as its
base does writing Python.** On the 126 tasks it solves 107 on the first try and 123 after repair, on the 1.2 grader.
The base writing Python solves 115 (123), and the base writing Aether with the medium guide 116 (124) on the
production build and 119 (124) on this run's serve. With no guide the base solves none on the first try. On 196 fresh tasks the fine-tune's Aether and the base's Python are level on
the first try, 188 against 189.

**It is level with the 27B fine-tune, not ahead of it.** Scored again on the same grader the same day, the 27B
fine-tune has 106 (123) and the MoE fine-tune at int8 102 (111) (`../regrade-1.2-20261209/`). One task of 126 is not a
difference.

**Its weak spot is the first try on held-out tasks:** 37 of 53, where the guided base has 49 and its Python 48. Repair
closes most of it (50, against 52 and 53). The 27B and MoE fine-tunes sit at 36 to 39 there too.

**With the medium guide the fine-tune is level with its guided base:** 116 (125) against 119 (124) on the same
serve. The guide lifts the fine-tune's held-out first tries from 37 to 47 of 53 and changes nothing on the main suites.
Without it, the fine-tune matches the guided base on the main suites, 70 (73) both, and trails it on held-out first
tries.

**The 4-bit GGUF, the form that runs locally, scores 102 (122).** That is five first tries and one repaired task
below the adapter serve, and 183 against 188 on the fresh tasks. None of these differences is distinguishable from
zero (paired over the main and fresh tasks: 5 against 11, sign test p = 0.21), and all of them lean the same way. It
decodes about 40 tokens a second, where the adapter serve decodes 5.8.

One run with one seed stands behind every figure on this page. A second seed of `gemma4-12b-v2` moved held-out
results by as much as a data change did (`../gemma4-12b-v3/RESULTS.md`), so differences of a few tasks here describe
this set of weights, not the recipe.

## Results: no guide, T=0, first try (after repair)

| | grader | main (73) | held-out (53) | all (126) |
|---|---|---|---|---|
| **`qwen38-flash-next-v1`, last step (975)** | 1.2 | **70 (73)** | **37 (50)** | **107 (123)** |
| the same step, merged and quantized to a 4-bit GGUF | 1.2 | 69 (72) | 33 (50) | 102 (122) |
| 27B fine-tune (`qwen38-27b-v1`, bf16), re-scored | 1.2 | 70 (73) | 36 (50) | 106 (123) |
| MoE fine-tune (`qwen36-35b-a3b-e3`, int8), re-scored | 1.2 | 65 (68) | 37 (43) | 102 (111) |
| base, no guide | 2026-12-07-13 | 0 (12) | 0 (1) | 0 (13) |
| base with the medium guide, production build | 2026-12-07-13 | 67 (72) | 49 (52) | 116 (124) |
| base writing Python, no guide | | 67 (70) | 48 (53) | 115 (123) |

| suite | tasks | last step | 4-bit GGUF |
|---|---:|---|---|
| v2_pos | 35 | 33 (35) | 33 (35) |
| hard_v2 | 14 | 14 (14) | 14 (14) |
| hard_nontoon | 5 | 4 (5) | 4 (4) |
| cs | 19 | 19 (19) | 18 (19) |
| frontier | 15 | 13 (14) | 10 (13) |
| frontier_algo | 14 | 9 (13) | 9 (13) |
| frontier_spec | 12 | 8 (11) | 8 (12) |
| sealed_toon | 12 | 7 (12) | 6 (12) |

- **Serving.** The fine-tune is scored as it was trained: the base loaded at 4 bits with the adapter attached
  (`tools/serve_adapter_openai.py`), thinking off, 32K context. The pass had no infra failures, empty generations or
  length caps.
- **The base rows** are the production build's passes of 2026-12-07 (`bench/results/q38_baseline_20261207/`), graded two
  days before 1.2 was tagged. The Python row is `../base-qwen38-flash-next-python-20261209/`.
- **Paired with the re-scored fine-tunes on the 73 main tasks** (`tools/aether_paired.py`; held-out tasks are not
  paired, so their failures stay unread):

  | this run minus | first try | after repair |
  |---|---|---|
  | the 27B fine-tune | +0.0 points [-6.9, +6.9], 3 gained and 3 lost | no task differs |
  | the MoE fine-tune at int8 | +6.8 points [-1.4, +15.1], 7 and 2, sign test p = 0.18 | +6.8 points [+1.4, +13.7], 5 and 0, sign test p = 0.06 |

  The lead over the MoE fine-tune after repair clears the bootstrap interval and not the sign test, and that model
  was served at int8 through another stack, not in its released bf16 form. It is a lead on these 73 tasks for these
  two sets of weights.

## With the medium guide (2026-12-10)

The run's last two passes: the base and the fine-tune on the same serve (the base at 4 bits, without and with the
adapter), the medium guide (`docs/aether_for_llms_medium_contexts.md`, version 2026-12-08-1, 14,597 tokens for this
model) in every prompt, T=0, first try plus two repairs, grader 1.2. No reading was fixed before
them: the owner had put them after the unguided passes, as the less important ones for a model trained to write
Aether without a guide. What follows are reported differences.

| first try (after repair) | main (73) | held-out (53) | all (126) |
|---|---|---|---|
| fine-tune, no guide | 70 (73) | 37 (50) | 107 (123) |
| base with the medium guide | 70 (73) | 49 (51) | 119 (124) |
| **fine-tune with the medium guide** | **69 (73)** | **47 (52)** | **116 (125)** |

| suite | tasks | base + guide | fine-tune + guide | fine-tune, no guide |
|---|---:|---|---|---|
| v2_pos | 35 | 34 (35) | 33 (35) | 33 (35) |
| hard_v2 | 14 | 13 (14) | 14 (14) | 14 (14) |
| hard_nontoon | 5 | 5 (5) | 4 (5) | 4 (5) |
| cs | 19 | 18 (19) | 18 (19) | 19 (19) |
| frontier | 15 | 15 (15) | 15 (15) | 13 (14) |
| frontier_algo | 14 | 12 (13) | 14 (14) | 9 (13) |
| frontier_spec | 12 | 11 (11) | 10 (12) | 8 (11) |
| sealed_toon | 12 | 11 (12) | 8 (11) | 7 (12) |

- **The fine-tune still uses the guide.** With it, it is level with its guided base: 116 first tries against 119
  (7 tasks against 10, sign test p = 0.63) and 125 against 124 after repair. On the main suites the paired difference
  is -1.4 points [-8.2, +5.5] on the first try and nothing after repair.
- **The guide adds held-out first tries to the fine-tune:** 47 against 37 of 53 (14 gained, 4 lost, sign test
  p = 0.03), most of them in the algorithmic and specification suites. It adds none on the main suites (69 against 70).
- **Without the guide the fine-tune matches the guided base on the main suites and trails it on held-out first
  tries.** Main: 70 (73) both. Held-out first tries: 37 against 49 (3 tasks against 15, sign test p = 0.008). After
  repair they are level, 50 against 51. The main suites shaped the training data and the held-out suites did not, so
  this is the distance between what the adapter was taught and what the guide covers.
- **The base's 119 (124) here sits beside the production build's 116 (124)** in the Results table. They are the same
  weights at different precision on different serving software, graded a day apart, and are not a paired comparison.
- **Health.** 135 and 140 requests, no infra failures, empty generations or length caps.
- **The guide prefix cache** (commit `e5261d7`) ran on the real model for the first time. The first guided request
  read its 14,833-token prompt in 51.7 s. The next took 14,597 of its 14,828 prompt tokens from the held state and
  read the rest in 5.9 s, and the serve's own check on it found the same 72 answer tokens with and without the held
  prefix. The base's pass took 93 minutes, about 43 seconds a request.

## The checkpoint: the last step

The rule was fixed before scoring: the latest of the three kept checkpoints that does not lose to an earlier one on
the main suites. The kept steps are the ends of the three epochs.

| checkpoint | main (73) | fresh tasks, first try (196) | eval loss |
|---|---|---:|---:|
| step 325 | 68 (73) | 183 | 0.0867 |
| step 650 | 71 (73) | 186 | 0.0895 |
| **step 975, the last** | **70 (73)** | **188** | 0.1026 |

- **The main suites cannot separate them.** All three reach 73 after repair, and first tries differ by one to three
  tasks. By the letter of the rule step 650 is one first try ahead of the last step.
- **So the three were also scored on fresh tasks,** agreed with the owner before the scores were seen: the first 200
  tasks of `training/distill/fv3-20261105/tasks_frozen.json`, no guide, first try only. Four of the 200 are defective and
  are left out (`training/distill/fv3-20261105/known_defects.json`). The last step minus step 650 is +1.0 points
  [-2.0, +4.1], and minus step 325 +2.6 points [-0.5, +6.1]. Neither interval excludes zero.
- **The last step stands:** no earlier checkpoint beats it on the larger test, and it is the step the schedule was
  written to export. The held-out suites were scored for the last step only, so they played no part in the choice.
- **Eval loss rises after the first epoch while the task scores do not fall,** as in the earlier runs. It is not a
  guide to the checkpoint.

## Fresh tasks against the base's Python

| first try, no guide | of 200 | without the four defective tasks, of 196 |
|---|---:|---:|
| the fine-tune writing Aether, last step | 188 | 188 |
| the base writing Python | 189 | 189 |
| the base writing Aether | 0 | 0 |

- Paired by task: Aether alone 7, Python alone 8, sign test p = 1.0. The four tasks both failed are the defective ones.
- The fine-tune's eight failures are seven wrong outputs and one coded compile error.
- **These tasks are close to the training pairs.** They share the category rotation of the tasks behind the distilled
  pairs, and every prompt of the pool shows the expected output under the wording. The 126 benchmark tasks are the
  harder and cleaner test.
- On the same 200 tasks the Gemma 4 12B fine-tunes passed 155 to 169 (1.0 grader, counting the four). No 27B or MoE
  reading exists on these tasks.

## Training

- **Recipe.** LoRA rank 8 with alpha 16 on the attention, MLP, shared-expert and routed-expert weights of the language
  layers (1.43 billion trainable parameters; the vision layers are not trained), over the base loaded at 4 bits;
  learning rate 1e-4, 8 records a step, 3 epochs (975 steps), seed 3407, no early stopping. The schedule is the one
  `qwen36-35b-a3b-e3` and `gemma4-12b-v3` used. Rank 8 is what one GPU host holds for this model
  (`training/config/runs/qwen38-flash-next-fit.json`).
- **Data.** `v3e-20261208`: 2,598 training records and 60 for evaluation, re-checked against the 1.2 release
  (`training/training_data_recheck_2026-12-08.md`).
- **One stop.** At step 275 the trainer's memory guard ended the run (exit 7): the one 3,961-token record took the
  host under its memory floor during the checkpoint save. The run resumed from step 250 with a trainer that hands
  unused device memory back to the host, and its losses match the stopped run's step by step (eval loss at step 275:
  0.0871 against 0.0868). The run config's note has the measurements. A rerun on one such host should drop that record
  or cap the sequence length near 2,048 tokens.
- **Time.** Launched 2026-12-08 18:20Z, resumed 21:28Z, finished 2026-12-09 06:26Z: 8 h 53 min for the resumed 725
  steps.

## The merged model and the 4-bit GGUF

- **Merge.** The last step's adapter merged into the base at 16 bits: 76,821 tensors, 336 GB in 131 files, with the
  adapter applied to all 73,728 per-expert tensors. The trainer's export copied the FP8 base's `config.json` over the
  merged one, which then claimed FP8 weights; it now leaves `quantization_config` out (commit `729f063`).
- **GGUF.** llama.cpp at `1352b6e` converts the merged model (architecture `Qwen4ExpForConditionalGeneration`) to one
  16-bit file of 359.2 GB and 1,086 tensors.
- **Sizes.** The stock 4-bit recipes are large for this model. The expert tensors with 640 columns cannot take a K
  quantization (640 is not a multiple of 256) and fall back to a wider type, and one n-gram embedding table
  (`per_layer_token_embd`, 320 million rows of 160) is 102.4 GB at 16 bits.

  | form | size |
  |---|---:|
  | Q8_0 | 191.0 GB |
  | Q6_K | 170.0 GB |
  | Q5_K_M | 136.2 GB |
  | Q4_K_M | 121.1 GB |
  | Q4_K_S | 113.3 GB |
  | **Q4_K_M with the down experts and the n-gram table at q4_0** | **101.7 GB** |
  | Q3_K_M | 95.6 GB |

- **The form built** is the Q4_K_M mixture with `--tensor-type ffn_down_exps=q4_0 --tensor-type
  per_layer_token_embd=q4_0`: 101.7 GB, 4.53 bits a weight, quantized in 11 minutes.
- **Served and scored** with llama.cpp's server at a 32K context, one slot and thinking off, on the same prompts,
  seeds and grader as the adapter serve (`../qwen38-flash-next-v1-gguf-q4-20261209/`). It loads in 92 seconds, holds
  about 96 GB of memory and decodes 40.0 tokens a second over the whole pass. No infra failures, empty generations or
  length caps.

  | no guide, first try (after repair) | main (73) | held-out (53) | all (126) | fresh tasks, first try (196) |
  |---|---|---|---|---:|
  | the adapter on the 4-bit base, as trained | 70 (73) | 37 (50) | 107 (123) | 188 |
  | the merged model as the 4-bit GGUF | 69 (72) | 33 (50) | 102 (122) | 183 |

- **The reading.** On the 73 main tasks the GGUF minus the adapter serve is -1.4 points [-6.9, +2.7] on the first try
  (1 gained, 2 lost) and -1.4 points [-4.1, 0.0] after repair (1 lost). On the 196 fresh tasks it is -2.6 points
  [-6.1, +1.0] (4 gained, 9 lost, sign test p = 0.27). The held-out first tries are 33 against 37 and are not paired.
  Every interval includes zero and every difference is negative, so a small real cost is likely. The fresh tasks rule
  out a loss larger than about 6 points.
- **What the cost belongs to is not known.** The two forms differ in more than bits: the adapter serve is the base
  loaded at 4 bits by Unsloth with the LoRA attached, and the GGUF is the merged 16-bit model quantized by llama.cpp
  and run by its server. They wrote the same first program for 22 of the 73 main tasks and 34 of the 196 fresh ones.
  The 16-bit merged model does not fit the host and was not served.

## Released on Hugging Face (2026-12-10)

| repository | what | size | Hub revision |
|---|---|---:|---|
| `emkey1/Qwen3.8-Flash-Next-Aether-GGUF` | the 4-bit GGUF above, split into three parts of at most 45 GB | 101.7 GB | `aeb9315c` |
| `emkey1/Qwen3.8-Flash-Next-Aether-LoRA` | the last step's adapter, with the tokenizer and chat template it was trained under | 5.7 GB | `dae6425a` |

- **Checked after the upload.** For each repository the file list, the sizes and the SHA-256 of every weight file
  were read back from the Hub and match the local files, and the same list reads back with no token.
- **The cards** are `training/config/hf_release/README.q38fn.gguf.md` and `README.q38fn.lora.md`.
- **The 16-bit merged model (336 GB) is not published.** The adapter and the base rebuild it, and the GGUF is the
  form that was scored.
- **Both repositories were made public before the GGUF's files landed.** As private repositories the two would have
  held 107.4 GB against the 100 GB a free account may keep private, and the upload commits once, at its end. The GGUF
  repository was empty until that commit and was checked minutes after it.

## Not done, not known

- **The 4-bit GGUF with the guide** was not scored. The guided passes used the adapter serve.
- **One seed.** No second seed was trained.
- **The fresh pool beyond its first 200 tasks** was not scored, and its other 826 tasks have not been checked for
  defects of the kind found in four of the 200.
- **The 16-bit merged model has not been served.** Its only check is the 4-bit GGUF made from it, so the GGUF's
  deficit cannot be split between the quantization and the serving stack.
- **No other quantization was scored.** A recipe one step larger (the expert down projections at 5 bits, 106.9 GB)
  still fits the host.
