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
- The two guide columns use the medium guide of the 1.2 release (about 14,600 tokens for this model) and the serving
  software the adapter was trained and scored with.
- Columns: first attempt (after repair).

| suite | tasks | untrained base, no guide | **this file (4-bit GGUF), no guide** | the adapter as trained, no guide | untrained base + guide | the adapter + guide | untrained base writing Python |
|---|---:|---:|---:|---:|---:|---:|---:|
| core | 35 | 0 (6) | **33 (35)** | 33 (35) | 34 (35) | 33 (35) | 31 (33) |
| hard: TOON data processing | 14 | 0 (0) | **14 (14)** | 14 (14) | 13 (14) | 14 (14) | 12 (13) |
| hard: other | 5 | 0 (1) | **4 (4)** | 4 (5) | 5 (5) | 4 (5) | 5 (5) |
| algorithms | 19 | 0 (5) | **18 (19)** | 19 (19) | 18 (19) | 18 (19) | 19 (19) |
| **main total** | **73** | **0 (12)** | **69 (72)** | **70 (73)** | **70 (73)** | **69 (73)** | **67 (70)** |
| held-out: surface | 15 | 0 (0) | **10 (13)** | 13 (14) | 15 (15) | 15 (15) | 14 (15) |
| held-out: algorithmic | 14 | 0 (0) | **9 (13)** | 9 (13) | 12 (13) | 14 (14) | 13 (14) |
| held-out: specification | 12 | 0 (1) | **8 (12)** | 8 (11) | 11 (11) | 10 (12) | 10 (12) |
| held-out: TOON / memory streams | 12 | 0 (0) | **6 (12)** | 7 (12) | 11 (12) | 8 (11) | 11 (12) |
| **held-out total** | **53** | **0 (1)** | **33 (50)** | **37 (50)** | **49 (51)** | **47 (52)** | **48 (53)** |
| **all** | **126** | **0 (13)** | **102 (122)** | **107 (123)** | **119 (124)** | **116 (125)** | **115 (123)** |

- **After repair, with no guide, it solves 122 of 126.** The base writing Python solves 123, and the base writing
  Aether with the guide in every prompt 124. On the first attempt it is behind both: 102 against 115 and 119.
- **Its weak spot is the first attempt on the held-out suites:** 33 of 53, where the guided base has 49. Repair closes
  most of the gap, so keep the compiler in the loop.
- **With the guide in the prompt as well**, the adapter scores 116 (125), level with the guided base's 119 (124).
  The guide lifts its held-out first attempts from 37 to 47 of 53 and changes nothing on the main suites, so on
  unfamiliar kinds of task the guide still helps. These guided figures are for the adapter as
  trained, not for this file.
- **Held-out suites:** these were never used to write training data or to mine failures, and they played no part in
  choosing the checkpoint.
- **"The adapter as trained"** is the form the model was trained and first scored in: the base loaded at 4 bits by
  Unsloth with the LoRA attached. This file is five first attempts and one repaired task below it. On the main suites
  the paired difference is -1.4 points with a 95% interval of [-6.9, +2.7], and on the fresh tasks below -2.6 points
  [-6.1, +1.0]: a small cost is likely, and neither test can pin it down. The two forms differ in the quantization
  and in the software that runs them, and the 16-bit merged model was not scored.
- **Against the earlier fine-tunes**, scored again on the same compiler the same day with no guide:
  [Qwen3.8-27B-Aether](https://huggingface.co/emkey1/Qwen3.8-27B-Aether) 106 (123), and
  [Qwen3.6-35B-A3B-Aether](https://huggingface.co/emkey1/Qwen3.6-35B-A3B-Aether) at int8 102 (111). The adapter as
  trained is level with the 27B, not ahead of it, and this file is a few first attempts behind.
- **One training run with one seed** stands behind these figures. In this series a second seed has moved held-out
  results by several tasks, so small differences describe this set of weights and not the recipe.

### Fresh tasks

On 196 fresh tasks that no run trained on, first attempt only, no guide: the adapter as trained solved 188, and the
untrained base writing Python solved 189 (paired: 7 against 8, sign test p = 1.0). This file solved 183 (paired with
the adapter: 4 against 9, sign test p = 0.27).

- These tasks are close to the training pairs: they share the task-category rotation of the distilled pairs, and each
  prompt shows the expected output. The benchmark above is the harder test.
- The pool's first 200 tasks were used. Four of them are defective (their expected output contradicts their wording)
  and are left out.

### Choosing the checkpoint

The ends of the three epochs were kept, with a rule fixed before scoring: the latest checkpoint that does not lose to
an earlier one on the main suites. The main suites could not separate them (68, 71 and 70 first attempts of 73, and 73
after repair for all three), so they were also scored on the 196 fresh tasks: 183, 186 and 188. Neither difference to
the last step is distinguishable from zero. The last step is released.

Eval loss on a held-out slice of the training data rose after the first epoch (0.087, 0.089, 0.103) while the task
scores did not fall. It was not used.

## How to use

The model was trained with thinking **off** and with **no system message**. Serve it the same way.

### llama.cpp

It needs a llama.cpp build that knows this architecture (`qwen4_exp`); the files were made and tested with commit
`1352b6e` (2026-12-09). Point the server at the first file and it loads the other two:

```
llama-server -m qwen38-flash-next-aether-v1-Q4_K_M-q4_0-00001-of-00003.gguf \
  -c 32768 -ngl all --jinja --chat-template-kwargs '{"enable_thinking":false}'
```

- **Memory.** With a 32K context and every layer on the GPU the server held about 96 GB.
  The n-gram table (29 GB at 4 bits) stays in host memory and is read by lookup.
- **Speed.** 40 tokens a second on the GPU host used for this card, and 92 seconds to load.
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
that form. Keep the Aether compiler in the loop: feeding its diagnostic back fixes most first-attempt misses.

## The quantization

- **Recipe.** `llama-quantize` type `Q4_K_M` with `--tensor-type ffn_down_exps=q4_0 --tensor-type
  per_layer_token_embd=q4_0`, from a 16-bit GGUF of the merged model: 4.53 bits a weight.
- **Why not stock Q4_K_M.** Two things make the stock 4-bit recipes large for this model. The expert down
  projections have 640 columns, which the K quantizations cannot take (640 is not a multiple of 256), so they fall
  back to 5 or 8 bits. And the n-gram table is 102 GB at 16 bits. Stock Q4_K_M comes to 121 GB and Q4_K_S to 113 GB.
- The files hold the language model only. The fine-tune did not train the vision layers, and no vision projector is
  published.
- llama.cpp reports a few stored tensors (`blk.48.nextn.*`) as unused when it loads the file. That is expected.

## Training

- **Method**: LoRA r=8, alpha=16, dropout 0, on the attention, MLP, shared-expert and routed-expert weights of the
  language layers: 1.43B trainable parameters. The vision layers are not trained.
- **Loading.** The base model's FP8 release was loaded in Unsloth's 4-bit mode.
- **Optimisation.**
  - lr 1e-4, linear decay over 3 epochs (975 steps); batch 1 × 8 gradient accumulation; seed 3407.
  - Loss on responses only (prompt tokens masked). No system message on any record.
  - **No early stopping**: the last step of epoch 3 is released (see "Choosing the checkpoint").
  - Unsloth + TRL + PEFT on one GPU host, about 12 hours with one stop and resume.
- **Data**: 2,576 instruction records (220 of them Python) and 82 repair records on Aether 1.2; 60 records were held
  out for the eval loss. Every Aether program compiles and prints its stated output with the 1.2 compiler. The
  records are:
  - a curated corpus of Aether programs and natural-language task/solution pairs;
  - repair drills: a broken program, the compiler's diagnostic, the fix;
  - targeted packs for the idioms earlier runs got wrong, written from failure classes on the main suites, never
    from task text;
  - a standard-library pack covering every builtin family in the official list;
  - **distilled pairs**: task statements and independent Python solutions written by
    [MiMo-V2.6-Flash-RL](https://huggingface.co/XiaomiMiMo/MiMo-V2.6-Flash-RL) (MIT), with Aether solutions written
    with the guide by an untrained base model or by MiMo, kept only where the Aether program prints exactly what the
    Python program prints;
  - Python pairs (MiMo's programs for the same tasks) to limit the drift away from Python.
- **Decontamination**:
  - Every training example is checked against every benchmark task: an identical expected output is dropped, and
    5-gram similarity to any reference solution must stay below 0.5.
  - The held-out suites are excluded from data authoring and from failure mining.

The language, its compiler, the guides, the benchmark tasks, the training data and every scoring report are at
[emkey1/aether](https://github.com/emkey1/aether) (`bench/`, `training/`; this model is run `qwen38-flash-next-v1`).

## Limitations

- **Aether only.** Its Python and other languages were not measured, and the earlier fine-tunes lost much of theirs.
- **Language version.** The model knows Aether 1.2 (2026-12-08). Aether 1.0 froze the language: valid programs keep
  compiling with the same output, so later releases add to what it knows.
- **Program size.** It writes small, self-contained programs well. It has not been evaluated on multi-file projects
  or long programs.
- **With a guide in the prompt** this file has not been scored; the adapter has (see Results).
- **4 bits.** This file scores a few first attempts below the adapter it was made from (see Results). The 16-bit
  merged model has not been scored, so the cost of the quantization alone is not known.

## Licence

The base model is released under the Qwen Community License 1.0, and this fine-tune is a derivative of it under the
same terms; the licence text is in `LICENSE`. It allows use, modification and redistribution with the notice kept, and
it asks businesses that offer models as a service or AI work assistants to obtain a separate licence from Qwen for
commercial use. Read it before using the model commercially.
