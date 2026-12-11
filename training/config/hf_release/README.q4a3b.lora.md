---
license: apache-2.0
base_model: Qwen/Qwen4-35B-A3B
base_model_relation: adapter
language:
  - en
tags:
  - code
  - aether
  - lora
  - moe
  - fine-tuned
library_name: peft
pipeline_tag: text-generation
---

# Qwen4-35B-A3B-Aether-LoRA

> **Repositories:** adapter (this one) [emkey1/Qwen4-35B-A3B-Aether-LoRA](https://huggingface.co/emkey1/Qwen4-35B-A3B-Aether-LoRA) · GGUF, 4-bit [emkey1/Qwen4-35B-A3B-Aether-GGUF](https://huggingface.co/emkey1/Qwen4-35B-A3B-Aether-GGUF) · other fine-tunes [emkey1/Qwen3.8-Flash-Next-Aether-GGUF](https://huggingface.co/emkey1/Qwen3.8-Flash-Next-Aether-GGUF), [emkey1/Qwen3.8-27B-Aether](https://huggingface.co/emkey1/Qwen3.8-27B-Aether), [emkey1/Qwen3.6-35B-A3B-Aether](https://huggingface.co/emkey1/Qwen3.6-35B-A3B-Aether)

This repository: the **LoRA adapter** (7.8 GB) as trained. To run the model locally, the 4-bit GGUF is the simpler
path. It is made for 24 GB graphics cards, and it is the form every score below was measured in.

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
- Every figure is for the 4-bit GGUF made from this adapter, served by llama.cpp. The adapter served by itself was
  not scored.
- Column: first attempt (after repair).

| suite | tasks | **the 4-bit GGUF made from this adapter, no guide** |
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

- **After repair, with no guide, the GGUF solves 120 of 126**, and 105 on the first attempt.
- **Its weak spot is the first attempt on the held-out suites:** 35 of 53, and 5 of 12 on the TOON and memory-stream
  tasks. Repair lifts the held-out total to 49, so keep the compiler in the loop.
- **Reference columns are still being measured** (2026-12-11): the untrained base with and without the guide, the
  GGUF with the guide, and the untrained base writing Python. They will be added to this table. Until then this card
  holds no measured comparison with the base model.
- **How it was scored:** the adapter was merged into the base's 16-bit weights, and the merged model was quantized to
  a `Q4_K_M` GGUF and run by llama.cpp. Neither the adapter over a 4-bit or 16-bit load of the base nor the 16-bit
  merged model was scored.
- **Held-out suites:** these were never used to write training data or to mine failures.
- **Against the other fine-tunes of this series**, scored with the same compiler and no guide:
  [Qwen3.8-Flash-Next-Aether](https://huggingface.co/emkey1/Qwen3.8-Flash-Next-Aether-GGUF) 102 (122) as its 4-bit
  GGUF of 101.7 GB and 107 (123) as its adapter,
  [Qwen3.8-27B-Aether](https://huggingface.co/emkey1/Qwen3.8-27B-Aether) 106 (123), and
  [Qwen3.6-35B-A3B-Aether](https://huggingface.co/emkey1/Qwen3.6-35B-A3B-Aether) at int8 102 (111). The GGUF made
  from this adapter is level with them at about a third of the Flash-Next file's size. A few tasks either way on 126
  do not separate two models.
- **One training run with one seed** stands behind these figures. In this series a second seed has moved held-out
  results by several tasks, so small differences describe this set of weights and not the recipe.

### Fresh tasks

On 196 fresh tasks that no run trained on, first attempt only, no guide, the GGUF made from this adapter solved 183.
For scale, the Flash-Next 4-bit GGUF also solved 183, and its adapter 188.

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
training text had that line, so use the template in this repository.

### Loading the adapter

The adapter targets the routed experts' fused weights through PEFT's parameter targeting, so it needs the library
versions it was made with or later: PEFT 0.19.1, Transformers 5.27.0 and Unsloth 2026.12.5. It was trained through
Unsloth over the base's 16-bit release loaded at 4 bits, and the merge for the GGUF loaded it the same way:

```python
from unsloth import FastModel

model, processor = FastModel.from_pretrained(
    "emkey1/Qwen4-35B-A3B-Aether-LoRA", max_seq_length=32768, load_in_4bit=True)
tokenizer = processor.tokenizer

messages = [{"role": "user", "content": "Write an Aether program that prints the squares of 1 to 5."}]
prompt = tokenizer.apply_chat_template(messages, tokenize=False, add_generation_prompt=True, enable_thinking=False)
```

- **What was run.** The training and the merge made this load from a local folder with the base model on disk, with
  `UNSLOTH_FROZEN_TABLE=disk` (the n-gram table stays on disk) and `USE_HUB_KERNELS=NO` in the environment. Loading
  by repository name, as written above, was not tried, and no text was generated or scored through this load.
- **Memory.** The base at 4 bits with the adapter attached held 26 GiB of GPU memory before any prompt, and the
  training peaked at 46 GiB.
- **Tokenizer.** `tokenizer.json`, `tokenizer_config.json` and `chat_template.jinja` are the files of the base
  repository's `tokenizer-compat` folder: a conventional tokenizer and Jinja template that need no repository code.
  They render and tokenize every training record exactly as the training did.
- The file `frozen_tables.json` is written by Unsloth and belongs to the adapter.
- `adapter_config.json` names the base by its repository id; the training's local path was replaced.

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

## Training

- **Method**: LoRA r=32, alpha=64, dropout 0, on the attention, MLP, shared-expert and routed-expert weights of the
  language layers: 1.95B trainable parameters. The vision layers are not trained, and the n-gram table is frozen.
- **Loading.** The base model's 16-bit release was loaded in Unsloth's 4-bit mode.
- **Optimisation.**
  - lr 1e-4, linear decay over 3 epochs (975 steps); batch 1 × 8 gradient accumulation; seed 3407.
  - Loss on responses only (prompt tokens masked). No system message on any record.
  - **No early stopping**: the last step of epoch 3 is released (see "Choosing the checkpoint").
  - Unsloth 2026.12.5, Transformers 5.27.0, TRL and PEFT 0.19.1 on one GPU host, about 5.2 hours.
- **Merge and quantization** (for the GGUF repository): the adapter was merged into the base's 16-bit weights by
  Unsloth, converted to a 16-bit GGUF by llama.cpp's converter and quantized by stock `llama-quantize` `Q4_K_M`.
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
- **No comparison with its base yet.** The untrained base, and the GGUF with a guide in the prompt, are still being
  measured (see Results).
- **Language version.** The model knows Aether 1.2 (2026-12-08). Aether 1.0 froze the language: valid programs keep
  compiling with the same output, so later releases add to what it knows.
- **Program size.** It writes small, self-contained programs well. It has not been evaluated on multi-file projects
  or long programs.
- **Scored as a GGUF only.** Every score is for the 4-bit GGUF. The adapter served by itself and the 16-bit merged
  model were not scored, so the cost of the quantization is not known.

## Licence

The base model is released under the Apache License 2.0, and this fine-tune is released under the same licence; the
licence text is in `LICENSE`.
