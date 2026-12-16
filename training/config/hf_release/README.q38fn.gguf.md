---
license: other
license_name: qwen-community-1.0
license_link: LICENSE
base_model: Qwen/Qwen3.8-Flash-Next
base_model_relation: finetune
language:
  - en
tags:
  - code
  - aether
  - moe
  - fine-tuned
  - gguf
pipeline_tag: text-generation
---

# Qwen3.8-Flash-Next-Aether-GGUF

> **Repositories:** GGUF, 4-bit (this one) [emkey1/Qwen3.8-Flash-Next-Aether-GGUF](https://huggingface.co/emkey1/Qwen3.8-Flash-Next-Aether-GGUF) · adapter [emkey1/Qwen3.8-Flash-Next-Aether-LoRA](https://huggingface.co/emkey1/Qwen3.8-Flash-Next-Aether-LoRA) · earlier fine-tunes [emkey1/Qwen3.8-27B-Aether](https://huggingface.co/emkey1/Qwen3.8-27B-Aether), [emkey1/Qwen3.6-35B-A3B-Aether](https://huggingface.co/emkey1/Qwen3.6-35B-A3B-Aether)

This repository: the fine-tune merged into the base weights and quantized to about 4.5 bits a weight, as a **GGUF for
llama.cpp** in three files, 101.7 GB in all.

**This is v2 (2026-12-15).** It replaces v1 of 2026-12-10, which stays downloadable at the tag `v1`. v2 is the same
recipe trained on more data: the forms Aether 1.1 and 1.2 added, and more programs using `par`, file round trips,
record methods, contracts and JSON/TOON navigation. Against v1 it solves 12 more of the 126 benchmark tasks on the
first attempt and 12 more of 280 open-ended program specifications (see Results).

A LoRA fine-tune of [Qwen/Qwen3.8-Flash-Next](https://huggingface.co/Qwen/Qwen3.8-Flash-Next) that writes **Aether**
programs with no language guide in the prompt. The base is a mixture-of-experts model with 512 routed experts, 10 of
them active per token, and it is large on disk: about 180 billion stored parameters, 51 billion of them one n-gram
embedding table.

[Aether](https://github.com/emkey1/aether) is a small, statically typed language with explicit effects
(`fx { }` blocks), contracts (`@pre` / `@post`), records with methods, arrays and 2-D arrays, maps
(`Map[Text, T]`), and a built-in JSON/TOON API. It is new, so general models do not know it. With a ~14K-token guide
in every prompt, a strong base model does well; this fine-tune puts that knowledge into the weights.

It is trained on **Aether 1.2** (language 2026-12-08-11).

**This is an Aether specialist.** Its Python was not measured. The earlier fine-tunes of this series lost much of
theirs, so for anything other than Aether, use the base model.

## Results

Unless a column says otherwise, scores use no guide in the prompt. All use temperature 0, seed 42, one sample per
task, and up to two repair rounds in which the model sees the compiler's diagnostic and the observed output.
- "First attempt" counts tasks solved by the first program; "after repair" counts tasks solved within the repairs.
- Graded with the Aether 1.2 compiler (language 2026-12-08-11). The untrained base with no guide was graded two
  days earlier (2026-12-07-13).
- The guide column uses the medium guide of the 1.2 release (about 14,600 tokens for this model) and the serving
  software v1's adapter was trained and scored with.
- Both GGUF columns are the files as published, served by llama.cpp the same way.
- Columns: first attempt (after repair).

| suite | tasks | untrained base, no guide | **this file (v2), no guide** | v1's GGUF, no guide | untrained base + guide | untrained base writing Python |
|---|---:|---:|---:|---:|---:|---:|
| core | 35 | 0 (6) | **34 (35)** | 33 (35) | 34 (35) | 31 (33) |
| hard: TOON data processing | 14 | 0 (0) | **14 (14)** | 14 (14) | 13 (14) | 12 (13) |
| hard: other | 5 | 0 (1) | **5 (5)** | 4 (4) | 5 (5) | 5 (5) |
| algorithms | 19 | 0 (5) | **19 (19)** | 18 (19) | 18 (19) | 19 (19) |
| **main total** | **73** | **0 (12)** | **72 (73)** | 69 (72) | **70 (73)** | **67 (70)** |
| held-out: surface | 15 | 0 (0) | **12 (15)** | 10 (13) | 15 (15) | 14 (15) |
| held-out: algorithmic | 14 | 0 (0) | **12 (13)** | 9 (13) | 12 (13) | 13 (14) |
| held-out: specification | 12 | 0 (1) | **10 (11)** | 8 (12) | 11 (11) | 10 (12) |
| held-out: TOON / memory streams | 12 | 0 (0) | **8 (12)** | 6 (12) | 11 (12) | 11 (12) |
| **held-out total** | **53** | **0 (1)** | **42 (51)** | 33 (50) | **49 (51)** | **48 (53)** |
| **all** | **126** | **0 (13)** | **114 (124)** | 102 (122) | **119 (124)** | **115 (123)** |

- **After repair, with no guide, it solves 124 of 126**: level with the base writing Aether with the guide in every
  prompt (124), and one more than the base writing Python (123). On the first attempt it solves 114, against 119 and
  115.
- **Against v1**, paired over the same tasks: 12 more first attempts, +9.5 points with a 95% interval of
  [+3.2, +16.7]; after repair +2 tasks, [-2.4, +5.6]. Most of the gain is on the held-out suites (42 first attempts
  of 53 against 33).
- **Its weak spot is still the first attempt on the held-out suites:** 42 of 53, where the guided base has 49. Repair
  closes the gap, so keep the compiler in the loop.
- **Held-out suites:** these were never used to write training data or to mine failures, and they played no part in
  choosing the release.
- **One training run with one seed** stands behind these figures. In this series two seeds of one recipe have written
  different first programs on 21 of 126 tasks, so small differences describe this set of weights and not the recipe.

### Open-ended programs (I9-F): the test that decided this release

The benchmark above gives every task with its expected output. I9-F asks for a program from a plain specification,
closer to how the model is meant to be used.
- **The set.** 280 specifications, 40 in each of seven categories. They were written once by a third model family
  (DeepSeek V4.1 Flash, neither under test nor a judge), and kept only where two judge models (Mistral Large 3 and
  Qwen3.8-Flash) worked out the same expected output. The set was frozen before any model under test saw it.
- **The run.** One program per specification, first attempt only, no repairs, no guide. A program passes when it
  compiles, runs cleanly and prints the confirmed output, without holding most of the output's numeric lines as
  fixed strings.

| category | **v2** | v1 |
|---|---:|---:|
| text processing | **39** | 38 |
| records with methods | **40** | 39 |
| JSON and TOON | **39** | 36 |
| file effects | **30** | 31 |
| contracts | **36** | 28 |
| concurrency with `par` | **39** | 39 |
| numeric work | **36** | 36 |
| **all (of 280)** | **259 (92.5%)** | 247 (88.2%) |

- Paired: 21 specifications only v2 solves and 9 only v1 solves: +4.3 points, 95% interval [+0.7, +8.2] (McNemar's
  exact test p = 0.043).
- Programs that ran cleanly but printed the wrong output: 3 for v2, 4 for v1. Neither copied an expected output.
- v2's 21 misses by first diagnostic: syntax 8, an unknown name 6, scope 3, wrong output 3, a `par` rule 1. Among
  the names it reached for are `map_len`, `remove_file` and `try_delete_file`.
- **A caveat.** Qwen3.8-Flash is one of the two judges and this model is a fine-tune of a Qwen3.8-Flash model, so
  keeping only specifications that judge confirms may favour the family. v2 against v1 is within one family and not
  affected; comparisons with other families are less sure.

### Aether 1.1 and 1.2 forms

124 tasks that need a form Aether 1.1 or 1.2 added (first attempt, no guide): v2 solved 92 and v1 86, +4.8 points
with a 95% interval of [-2.4, +12.1]. The gain is likely but not proven. With the medium guide in the prompt, v1
solved 101, so for these forms the guide still helps; v2 with the guide was not scored.

### Fresh tasks

On 826 fresh tasks that no run trained on and that played no part in choosing a checkpoint, first attempt only, no
guide: v2 solved 767 (92.9%) and v1 765 (92.6%), +0.2 points with a 95% interval of [-1.5, +1.9]. These tasks are
close to the training pairs (they share the task-category rotation of the distilled pairs, and each prompt shows the
expected output), so the benchmark and I9-F are the harder tests.

### How the release was chosen

The rule was fixed before any score of v2 existed: v2 replaces v1 when its paired difference on I9-F has a 95%
interval above zero, and none of the benchmark after repair, the 826 fresh tasks and the 1.1/1.2 forms falls by more
than 3 points. It passed: +4.3 on I9-F; +1.6, +0.2 and +4.8 on the other three.

The last training step is released, as fixed before training. The adapters at the ends of epochs 1 and 2 were kept
for inspection only. Eval loss on a held-out slice of the training data was lowest at step 375 (0.062), 0.063 near
the end of epoch 2 and 0.074 at the end. It was not used.

## How to use

The model was trained with thinking **off** and with **no system message**. Serve it the same way.

### llama.cpp

It needs a llama.cpp build that knows this architecture (`qwen4_exp`); the files were made and tested with commit
`1352b6e` (2026-12-09). Point the server at the first file and it loads the other two:

```
llama-server -m qwen38-flash-next-aether-v2-Q4_K_M-q4_0-00001-of-00003.gguf \
  -c 32768 -ngl all --jinja --chat-template-kwargs '{"enable_thinking":false}'
```

- **Memory.** The files have the same size and layout as v1's, which held about 96 GB with a 32K context and every
  layer on the GPU. The n-gram table (29 GB at 4 bits) stays in host memory and is read by lookup.
- **Speed.** 43 tokens a second on the GPU host used for this card, and about 100 seconds to load.
- Other GGUF runtimes (LM Studio, Ollama) work once they ship a llama.cpp with this architecture. None was tried.

### Prompt format

The prompt used in training and evaluation is a single user message:

```
You are writing Aether code.

Do not assume you have an Aether reference guide for this task.
Use only what you already know about the language and infer cautiously.

Write exactly one complete Aether program that solves the task below.

Requirements:
- Return only raw Aether source code.
...
Task:
<task statement>

Expected stdout:
<exact expected output>

Aether source:
```

Shorter natural-language requests ("Write an Aether program that ...") also work; part of the training data is in
that form, and I9-F above uses specifications without an expected output. Keep the Aether compiler in the loop:
feeding its diagnostic back fixes most first-attempt misses.

## The quantization

- **Recipe.** `llama-quantize` type `Q4_K_M` with `--tensor-type ffn_down_exps=q4_0 --tensor-type
  per_layer_token_embd=q4_0`, from a 16-bit GGUF of the merged model: 4.53 bits a weight. The same recipe as v1.
- **Why not stock Q4_K_M.** Two things make the stock 4-bit recipes large for this model. The expert down
  projections have 640 columns, which the K quantizations cannot take (640 is not a multiple of 256), so they fall
  back to 5 or 8 bits. And the n-gram table is 102 GB at 16 bits. Stock Q4_K_M comes to 121 GB and Q4_K_S to 113 GB.
- The files hold the language model only. The fine-tune did not train the vision layers, and no vision projector is
  published.
- llama.cpp reports a few stored tensors (`blk.48.nextn.*`) as unused when it loads the file. That is expected.
- The published parts were checked before upload: their tensor data is byte for byte the file that was scored, and
  served again they wrote the same programs on a smoke test.

## Training

- **Method**: LoRA r=8, alpha=16, dropout 0, on the attention, MLP, shared-expert and routed-expert weights of the
  language layers: 1.43B trainable parameters. The vision layers are not trained.
- **Loading.** The base model's FP8 release was loaded in Unsloth's 4-bit mode.
- **Optimisation.**
  - lr 1e-4, linear decay over 3 epochs (1,212 steps); batch 1 × 8 gradient accumulation; seed 3407.
  - Loss on responses only (prompt tokens masked). No system message on any record.
  - **No early stopping**: the last step of epoch 3 is released (see "How the release was chosen").
  - Unsloth + TRL + PEFT on one GPU host, 11 h 44 min.
- **Data**: 3,210 instruction records (220 of them Python) and 82 repair records on Aether 1.2; 60 records were held
  out for the eval loss. Every Aether program compiles and prints its stated output with the 1.2 compiler. The
  records are v1's, which are:
  - a curated corpus of Aether programs and natural-language task/solution pairs;
  - repair drills: a broken program, the compiler's diagnostic, the fix;
  - targeted packs for the idioms earlier runs got wrong, written from failure classes on the main suites, never
    from task text;
  - a standard-library pack covering every builtin family in the official list;
  - **distilled pairs**: task statements and independent Python solutions written by
    [MiMo-V2.6-Flash-RL](https://huggingface.co/XiaomiMiMo/MiMo-V2.6-Flash-RL) (MIT), with Aether solutions written
    with the guide by an untrained base model or by MiMo, kept only where the Aether program prints exactly what the
    Python program prints;
  - Python pairs (MiMo's programs for the same tasks) to limit the drift away from Python;

  and, new in v2, **634 pairs in four batches**: 222 for the forms Aether 1.1 and 1.2 added, and 412 covering `par`,
  file round trips, record methods, contracts and JSON/TOON navigation. Their tasks were written by the untrained
  Qwen3.8-Flash-Next. Their Aether solutions were written with the 1.2 medium guide by the untrained Qwen3.8-27B (593)
  or by other open-weight models (41), and kept only where the program compiles, prints the expected output and uses
  the form the task asks for.
- **Decontamination**:
  - Every training example is checked against every benchmark task: an identical expected output is dropped, and
    5-gram similarity to any reference solution must stay below 0.5.
  - The held-out suites are excluded from data authoring and from failure mining.
  - The I9-F specifications and the 1.1/1.2 form tasks are never used to write training data.

The language, its compiler, the guides, the benchmark tasks, the training data and every scoring report are at
[emkey1/aether](https://github.com/emkey1/aether) (`bench/`, `training/`; this model is run `qwen38-flash-next-v2`).

## Limitations

- **Aether only.** Its Python and other languages were not measured, and the earlier fine-tunes lost much of theirs.
- **Language version.** The model knows Aether 1.2 (2026-12-08). Aether 1.0 froze the language: valid programs keep
  compiling with the same output, so later releases add to what it knows.
- **Program size.** It writes small, self-contained programs well. It has not been evaluated on multi-file projects
  or long programs.
- **File effects** are its weakest I9-F category (30 of 40).
- **With a guide in the prompt** v2 has not been scored.
- **4 bits.** Every v2 score is for this file. For v1 the adapter as trained scored five first attempts above its
  GGUF; v2's adapter and its 16-bit merged model were not scored, so the cost of the quantization alone is not known.

## Licence

The base model is released under the Qwen Community License 1.0, and this fine-tune is a derivative of it under the
same terms; the licence text is in `LICENSE`. It allows use, modification and redistribution with the notice kept, and
it asks businesses that offer models as a service or AI work assistants to obtain a separate licence from Qwen for
commercial use. Read it before using the model commercially.
