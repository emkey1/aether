---
license: apache-2.0
base_model: Qwen/Qwen4-35B-A3B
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

# Qwen4-35B-A3B-Aether-GGUF

> **Repositories:** GGUF, 4-bit (this one) [emkey1/Qwen4-35B-A3B-Aether-GGUF](https://huggingface.co/emkey1/Qwen4-35B-A3B-Aether-GGUF) · adapter [emkey1/Qwen4-35B-A3B-Aether-LoRA](https://huggingface.co/emkey1/Qwen4-35B-A3B-Aether-LoRA) · other fine-tunes [emkey1/Qwen3.8-Flash-Next-Aether-GGUF](https://huggingface.co/emkey1/Qwen3.8-Flash-Next-Aether-GGUF), [emkey1/Qwen3.8-27B-Aether](https://huggingface.co/emkey1/Qwen3.8-27B-Aether), [emkey1/Qwen3.6-35B-A3B-Aether](https://huggingface.co/emkey1/Qwen3.6-35B-A3B-Aether)

This repository: the fine-tune merged into the base weights and quantized with the stock `Q4_K_M` recipe, as a
**GGUF for llama.cpp** in one file of 36.1 GB. It is the model of this series for **24 GB graphics cards**: with a 32K
context llama.cpp held 21,395 MiB of GPU memory, and the rest of the file, an n-gram table, stays in system memory.

A LoRA fine-tune of [Qwen/Qwen4-35B-A3B](https://huggingface.co/Qwen/Qwen4-35B-A3B) that writes **Aether**
programs with no language guide in the prompt. The base is a mixture-of-experts model with 256 routed experts, 8 of
them active per token. It stores about 57 billion parameters, about 20 billion of them one n-gram embedding table.

[Aether](https://github.com/emkey1/aether) is a small, statically typed language with explicit effects
(`fx { }` blocks), contracts (`@pre` / `@post`), records with methods, arrays and 2-D arrays, maps
(`Map[Text, T]`), and a built-in JSON/TOON API. It is new, so general models do not know it. With a ~14K-token guide
in every prompt, a strong base model does well; this fine-tune puts that knowledge into the weights.

It is trained on **Aether 1.2** (language 2026-12-08-11).

**This is an Aether specialist.** Its Python was not measured. The earlier fine-tunes of this series lost much of
theirs, so for anything other than Aether, use the base model.

## Results

Scores use no guide in the prompt, temperature 0, seed 42, one sample per task, and up to two repair rounds in which
the model sees the compiler's diagnostic and the observed output.
- "First attempt" counts tasks solved by the first program; "after repair" counts tasks solved within the repairs.
- Graded with the Aether 1.2 compiler (language 2026-12-08-11).
- Every figure is for this file, served by llama.cpp.
- Column: first attempt (after repair).

| suite | tasks | **this file (4-bit GGUF), no guide** |
|---|---:|---:|
| core | 35 | **35 (35)** |
| hard: TOON data processing | 14 | **12 (13)** |
| hard: other | 5 | **4 (4)** |
| algorithms | 19 | **19 (19)** |
| **main total** | **73** | **70 (71)** |
| held-out: surface | 15 | **12 (14)** |
| held-out: algorithmic | 14 | **9 (12)** |
| held-out: specification | 12 | **9 (12)** |
| held-out: TOON / memory streams | 12 | **5 (11)** |
| **held-out total** | **53** | **35 (49)** |
| **all** | **126** | **105 (120)** |

- **After repair, with no guide, it solves 120 of 126**, and 105 on the first attempt.
- **Its weak spot is the first attempt on the held-out suites:** 35 of 53, and 5 of 12 on the TOON and memory-stream
  tasks. Repair lifts the held-out total to 49, so keep the compiler in the loop.
- **Reference columns are still being measured** (2026-12-11): the untrained base with and without the guide, this
  file with the guide, and the untrained base writing Python. They will be added to this table. Until then this card
  holds no measured comparison with the base model.
- **Held-out suites:** these were never used to write training data or to mine failures.
- **Against the other fine-tunes of this series**, scored with the same compiler and no guide:
  [Qwen3.8-Flash-Next-Aether](https://huggingface.co/emkey1/Qwen3.8-Flash-Next-Aether-GGUF) 102 (122) as its 4-bit
  GGUF of 101.7 GB and 107 (123) as its adapter,
  [Qwen3.8-27B-Aether](https://huggingface.co/emkey1/Qwen3.8-27B-Aether) 106 (123), and
  [Qwen3.6-35B-A3B-Aether](https://huggingface.co/emkey1/Qwen3.6-35B-A3B-Aether) at int8 102 (111). This file is
  level with them at about a third of the Flash-Next file's size. A few tasks either way on 126 do not separate two
  models.
- **One training run with one seed** stands behind these figures. In this series a second seed has moved held-out
  results by several tasks, so small differences describe this set of weights and not the recipe.

### Fresh tasks

On 196 fresh tasks that no run trained on, first attempt only, no guide, this file solved 183. For scale, the
Flash-Next 4-bit GGUF also solved 183, and its adapter 188.

- These tasks are close to the training pairs: they share the task-category rotation of the distilled pairs, and each
  prompt shows the expected output. The benchmark above is the harder test.
- The pool's first 200 tasks were used. Four of them are defective (their expected output contradicts their wording)
  and are left out.

### Choosing the checkpoint

The ends of the three epochs were kept, with a rule fixed before scoring: the checkpoints are compared in the form
that ships, a 4-bit GGUF through llama.cpp with no guide, and the latest one that does not lose to an earlier one on
the main suites is released.

| checkpoint | main suites (73) | held-out suites (53) | all (126) |
|---|---:|---:|---:|
| end of epoch 1 (step 325) | 64 (69) | 28 (40) | 92 (109) |
| end of epoch 2 (step 650) | 68 (73) | 37 (44) | 105 (117) |
| **last step (975), released** | **70 (71)** | **35 (49)** | **105 (120)** |

On the main suites the last step has the most first attempts and is two repaired tasks behind the epoch-2 checkpoint.
Two tasks either way do not separate them, so the rule keeps the latest. As a check after the choice, the epoch-2
checkpoint was scored on the 196 fresh tasks too: it solved 180 against the last step's 183 (six tasks only the last
step solved, three only the epoch-2 checkpoint). The epoch-1 checkpoint was not scored on them.

Eval loss on a held-out slice of the training data rose after the first epoch (0.089, 0.092, 0.103) while the task
scores rose. It was not used.

## How to use

The model was trained with thinking **off** and with **no system message** in its records. Serve it the same way.
With thinking off, the chat template writes one short system line of its own (`Reasoning effort is set to off.`). The
training text had that line, so use the template stored in the file.

### llama.cpp

It needs a llama.cpp build that knows this architecture (`qwen4exp`); the file was made and tested with commit
`1352b6e` (2026-12-09):

```
llama-server -m qwen4-35b-a3b-aether-v1-Q4_K_M.gguf \
  -c 32768 -ngl all --jinja --chat-template-kwargs '{"enable_thinking":false}'
```

- **GPU memory.** With a 32K context and every layer on the GPU the server held 21,395 MiB (20.9 GiB), which leaves
  about 3 GiB free on a 24 GB card. This was measured on a larger GPU; the file has not been run on a 24 GB card.
- **System memory.** The n-gram table (13.1 GiB of the file) stays in system memory and is read by lookup, so the
  machine needs that much free memory beside the card.
- **Speed.** 69 tokens a second on the GPU host used for this card, and 46 seconds to load.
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

- **Recipe.** Stock `llama-quantize` type `Q4_K_M`, from a 16-bit GGUF of the merged model: 5.12 bits a weight over
  the whole file.
- **The n-gram table** has 128 columns, which the K quantizations cannot take (128 is not a multiple of 256), so
  `llama-quantize` stores it at 5 bits (`q5_0`). It is 13.1 GiB of the file, and the rest of the model is 20.5 GiB.
- The file holds the language model only. The fine-tune did not train the vision layers, and no vision projector is
  published.
- llama.cpp reports the tensors of the multi-token-prediction block (`blk.40.*`) as unused when it loads the file.
  That is expected.
- The file's name field (`general.name`) was set after scoring. Its tensors and tensor data are byte for byte those
  of the scored file.

## Training

- **Method**: LoRA r=32, alpha=64, dropout 0, on the attention, MLP, shared-expert and routed-expert weights of the
  language layers: 1.95B trainable parameters. The vision layers are not trained, and the n-gram table is frozen.
- **Loading.** The base model's 16-bit release was loaded in Unsloth's 4-bit mode.
- **Optimisation.**
  - lr 1e-4, linear decay over 3 epochs (975 steps); batch 1 × 8 gradient accumulation; seed 3407.
  - Loss on responses only (prompt tokens masked). No system message on any record.
  - **No early stopping**: the last step of epoch 3 is released (see "Choosing the checkpoint").
  - Unsloth 2026.12.5, Transformers 5.27.0, TRL and PEFT 0.19.1 on one GPU host, about 5.2 hours.
- **Merge.** The adapter was merged into the base's 16-bit weights by Unsloth, converted to a 16-bit GGUF by
  llama.cpp's converter and quantized by `llama-quantize`.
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

The language, its compiler, the guides, the benchmark tasks and the training data are at
[emkey1/aether](https://github.com/emkey1/aether) (`bench/`, `training/`). This model is run `qwen4-35b-a3b-v1`; its
run record and scoring reports are not in the repository yet.

## Limitations

- **Aether only.** Its Python and other languages were not measured, and the earlier fine-tunes lost much of theirs.
- **No comparison with its base yet.** The untrained base, and this file with a guide in the prompt, are still being
  measured (see Results).
- **Language version.** The model knows Aether 1.2 (2026-12-08). Aether 1.0 froze the language: valid programs keep
  compiling with the same output, so later releases add to what it knows.
- **Program size.** It writes small, self-contained programs well. It has not been evaluated on multi-file projects
  or long programs.
- **4 bits.** Only this file was scored. The adapter served by itself and the 16-bit merged model were not, so the
  cost of the quantization is not known.
- **24 GB cards.** The memory figures come from a larger GPU (see "How to use").

## Licence

The base model is released under the Apache License 2.0, and this fine-tune is released under the same licence; the
licence text is in `LICENSE`.
