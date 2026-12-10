---
license: other
license_name: qwen-community-1.0
license_link: LICENSE
base_model: Qwen/Qwen3.8-Flash-Next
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

# Qwen3.8-Flash-Next-Aether-LoRA

> **Repositories:** adapter (this one) [emkey1/Qwen3.8-Flash-Next-Aether-LoRA](https://huggingface.co/emkey1/Qwen3.8-Flash-Next-Aether-LoRA) · GGUF, 4-bit [emkey1/Qwen3.8-Flash-Next-Aether-GGUF](https://huggingface.co/emkey1/Qwen3.8-Flash-Next-Aether-GGUF) · earlier fine-tunes [emkey1/Qwen3.8-27B-Aether](https://huggingface.co/emkey1/Qwen3.8-27B-Aether), [emkey1/Qwen3.6-35B-A3B-Aether](https://huggingface.co/emkey1/Qwen3.6-35B-A3B-Aether)

This repository: the **LoRA adapter** (5.7 GB), the form the model was trained and scored in. To run the model
locally, the 4-bit GGUF is the simpler path.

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

| suite | tasks | untrained base, no guide | **this adapter, no guide** | the 4-bit GGUF, no guide | untrained base + guide | the adapter + guide | untrained base writing Python |
|---|---:|---:|---:|---:|---:|---:|---:|
| core | 35 | 0 (6) | **33 (35)** | 33 (35) | 34 (35) | 33 (35) | 31 (33) |
| hard: TOON data processing | 14 | 0 (0) | **14 (14)** | 14 (14) | 13 (14) | 14 (14) | 12 (13) |
| hard: other | 5 | 0 (1) | **4 (5)** | 4 (4) | 5 (5) | 4 (5) | 5 (5) |
| algorithms | 19 | 0 (5) | **19 (19)** | 18 (19) | 18 (19) | 18 (19) | 19 (19) |
| **main total** | **73** | **0 (12)** | **70 (73)** | 69 (72) | **70 (73)** | **69 (73)** | **67 (70)** |
| held-out: surface | 15 | 0 (0) | **13 (14)** | 10 (13) | 15 (15) | 15 (15) | 14 (15) |
| held-out: algorithmic | 14 | 0 (0) | **9 (13)** | 9 (13) | 12 (13) | 14 (14) | 13 (14) |
| held-out: specification | 12 | 0 (1) | **8 (11)** | 8 (12) | 11 (11) | 10 (12) | 10 (12) |
| held-out: TOON / memory streams | 12 | 0 (0) | **7 (12)** | 6 (12) | 11 (12) | 8 (11) | 11 (12) |
| **held-out total** | **53** | **0 (1)** | **37 (50)** | 33 (50) | **49 (51)** | **47 (52)** | **48 (53)** |
| **all** | **126** | **0 (13)** | **107 (123)** | 102 (122) | **119 (124)** | **116 (125)** | **115 (123)** |

- **After repair, with no guide, it solves 123 of 126.** The base writing Python also solves 123, and the base
  writing Aether with the guide in every prompt 124. On the first attempt it is behind both: 107 against 115 and 119.
- **Its weak spot is the first attempt on the held-out suites:** 37 of 53, where the guided base has 49. Repair closes
  most of the gap, so keep the compiler in the loop.
- **With the guide in the prompt as well**, the adapter scores 116 (125), level with the guided base's 119 (124).
  The guide lifts its held-out first attempts from 37 to 47 of 53 and changes nothing on the main suites, so on
  unfamiliar kinds of task the guide still helps.
- **Held-out suites:** these were never used to write training data or to mine failures, and they played no part in
  choosing the checkpoint.
- **How it was scored:** the base's FP8 release loaded at 4 bits by Unsloth with this adapter attached, which is
  also how it was trained. The adapter was not scored over a 16-bit load of the base.
- **The 4-bit GGUF** is the adapter merged into the base and quantized for llama.cpp. It is five first attempts and
  one repaired task below the adapter. On the main suites the paired difference is -1.4 points with a 95% interval
  of [-6.9, +2.7], and on the fresh tasks below -2.6 points [-6.1, +1.0]: a small cost is likely, and neither test
  can pin it down.
- **Against the earlier fine-tunes**, scored again on the same compiler the same day with no guide:
  [Qwen3.8-27B-Aether](https://huggingface.co/emkey1/Qwen3.8-27B-Aether) 106 (123), and
  [Qwen3.6-35B-A3B-Aether](https://huggingface.co/emkey1/Qwen3.6-35B-A3B-Aether) at int8 102 (111). This adapter
  is level with the 27B, not ahead of it.
- **One training run with one seed** stands behind these figures. In this series a second seed has moved held-out
  results by several tasks, so small differences describe this set of weights and not the recipe.

### Fresh tasks

On 196 fresh tasks that no run trained on, first attempt only, no guide: this adapter solved 188, and the untrained
base writing Python solved 189 (paired: 7 against 8, sign test p = 1.0). The 4-bit GGUF solved 183 (paired with the
adapter: 4 against 9, sign test p = 0.27).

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

### Loading the adapter

The adapter targets the routed experts' fused weights through PEFT's parameter targeting, so it needs the library
versions it was made with or later: PEFT 0.19.1, Transformers 5.24 and Unsloth 2026.12.5. It was trained and scored
through Unsloth over the base's FP8 release
([Qwen/Qwen3.8-Flash-Next-FP8](https://huggingface.co/Qwen/Qwen3.8-Flash-Next-FP8)) loaded at 4 bits:

```python
from unsloth import FastLanguageModel

model, tokenizer = FastLanguageModel.from_pretrained(
    "emkey1/Qwen3.8-Flash-Next-Aether-LoRA", max_seq_length=32768, load_in_4bit=True)
FastLanguageModel.for_inference(model)

messages = [{"role": "user", "content": "Write an Aether program that prints the squares of 1 to 5."}]
prompt = tokenizer.apply_chat_template(messages, tokenize=False, add_generation_prompt=True, enable_thinking=False)
```

- **Memory.** The base at 4 bits holds 76 GB of GPU memory before any prompt, and the adapter and the context add to
  that. The scoring runs kept 100 GB free for it.
- **Speed.** About 6 tokens a second on the GPU host used for this card. The 4-bit GGUF runs at 40 on the same host.
- The scores come from this load, made from a local copy of the same files. A plain PEFT load over a 16-bit base
  was not tried. The base is large: its merged 16-bit weights are 336 GB.
- The file `frozen_tables.json` is written by Unsloth and belongs to the adapter.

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
- **4 bits.** Every score is for the base loaded at 4 bits. The adapter over a 16-bit base, and the merged 16-bit
  model, have not been scored.

## Licence

The base model is released under the Qwen Community License 1.0, and this fine-tune is a derivative of it under the
same terms; the licence text is in `LICENSE`. It allows use, modification and redistribution with the notice kept, and
it asks businesses that offer models as a service or AI work assistants to obtain a separate licence from Qwen for
commercial use. Read it before using the model commercially.
