---
license: apache-2.0
base_model: emkey1/Gemma-4-12B-Aether
base_model_relation: quantized
language:
  - en
tags:
  - code
  - aether
  - gemma4
  - fine-tuned
  - mlx
  - ollama
  - int8
pipeline_tag: text-generation
---

# Gemma-4-12B-Aether-int8

> **Repositories:** 8-bit for Ollama (this one) [emkey1/Gemma-4-12B-Aether-int8](https://huggingface.co/emkey1/Gemma-4-12B-Aether-int8) · GGUF, 6-bit [emkey1/Gemma-4-12B-Aether-GGUF](https://huggingface.co/emkey1/Gemma-4-12B-Aether-GGUF) · adapter [emkey1/Gemma-4-12B-Aether-LoRA](https://huggingface.co/emkey1/Gemma-4-12B-Aether-LoRA) · merged [emkey1/Gemma-4-12B-Aether](https://huggingface.co/emkey1/Gemma-4-12B-Aether) · larger siblings [emkey1/Qwen4-35B-A3B-Aether-GGUF](https://huggingface.co/emkey1/Qwen4-35B-A3B-Aether-GGUF), [emkey1/Qwen3.8-Flash-Next-Aether-GGUF](https://huggingface.co/emkey1/Qwen3.8-Flash-Next-Aether-GGUF)

This repository: the **int8** model for Ollama on an Apple Silicon Mac, a 12.8 GB download. These are the tensors
scored on this card, unchanged, in the standard MLX layout. On other hardware, use the
[6-bit GGUF](https://huggingface.co/emkey1/Gemma-4-12B-Aether-GGUF) with llama.cpp.

**This is v5 (2026-12-15),** trained on Aether 1.2. It replaces v3 of 2026-11-07, which was trained on Aether 1.0 and
stays in this repository at the tag `v3`. Against v3 it solves 21 more of 280 open-ended program specifications and
more benchmark tasks (see Results).

A LoRA fine-tune of [google/gemma-4-12B-it](https://huggingface.co/google/gemma-4-12B-it) that writes **Aether**
programs with no language guide in the prompt. It is the smallest model of this family.

[Aether](https://github.com/emkey1/aether) is a small, statically typed language with explicit effects
(`fx { }` blocks), contracts (`@pre` / `@post`), records with methods, arrays and 2-D arrays, maps
(`Map[Text, T]`), and a built-in JSON/TOON API. It is new, so general models do not know it. With a ~14K-token guide
in every prompt, a strong base model does well; this fine-tune puts that knowledge into the weights.

**Pick this model when the larger ones do not fit.** The Qwen3.8-Flash-Next fine-tune (about 100 GB) scores higher on
every test below. The Qwen4-35B-A3B fine-tune (a 24 GB card) is ahead on the benchmark and the fresh tasks, level on
I9-F (242 of 280) and behind on the 1.1/1.2 forms (76 of 124). Qwen3.8-Flash judges I9-F, which may favour the Qwen
models there.

**This is an Aether specialist.** Its Python was not measured for this version; v3's fell from 109 (125) to 68 (94)
of 126 against the untrained base. For anything other than Aether, use the base model.

## Results

All scores use no guide in the prompt, temperature 0, seed 42, one sample per task, and up to two repair rounds in
which the model sees the compiler's diagnostic and the observed output.
- "First attempt" counts tasks solved by the first program; "after repair" counts tasks solved within the repairs.
- Graded with the Aether 1.2 compiler (language 2026-12-08-11).
- Columns: first attempt (after repair). This file was served by Ollama; the two 6-bit columns are GGUFs served by
  llama.cpp. v3's int8 scores on its own card were graded with the 1.0 compiler, so they are not repeated here.

| suite | tasks | **this model, int8** | v5, 6-bit GGUF | v3, 6-bit GGUF |
|---|---:|---:|---:|---:|
| core | 35 | **34 (35)** | 33 (35) | 33 (34) |
| hard: TOON data processing | 14 | **14 (14)** | 13 (14) | 11 (13) |
| hard: other | 5 | **4 (4)** | 4 (5) | 2 (2) |
| algorithms | 19 | **19 (19)** | 19 (19) | 19 (19) |
| **main total** | **73** | **71 (72)** | 69 (73) | 65 (68) |
| held-out: surface | 15 | **11 (15)** | 10 (13) | 10 (14) |
| held-out: algorithmic | 14 | **13 (14)** | 13 (14) | 12 (13) |
| held-out: specification | 12 | **6 (10)** | 6 (9) | 6 (8) |
| held-out: TOON / memory streams | 12 | **3 (4)** | 5 (6) | 3 (5) |
| **held-out total** | **53** | **33 (43)** | 34 (42) | 31 (40) |
| **all** | **126** | **104 (115)** | 103 (115) | 96 (108) |

- **8 bits and 6 bits are level.** Against the 6-bit GGUF of the same weights, 9 first attempts differ (5 to 4) and 6
  repaired tasks (3 each). The two also differ in serving stack, so this cannot split the two effects.
- **Against v3** (6-bit, same compiler): first attempts 11 tasks to 3, after repair 9 to 2.
- **Its weak spot is the held-out suites:** 33 first attempts of 53, and TOON with memory streams 3 of 12 (4 after
  repair). Keep the compiler in the loop.
- **Held-out suites:** these were never used to write training data or to mine failures, and they played no part in
  choosing the release.
- **One training run with one seed** stands behind these figures. In this series two seeds of one recipe have written
  different first programs on 21 of 126 tasks, so small differences describe this set of weights and not the recipe.

### The other tests, on the 6-bit GGUF

These were run on the 6-bit GGUF made from the same merged weights, not on this file. The tables are in
[that repository](https://huggingface.co/emkey1/Gemma-4-12B-Aether-GGUF).
- **Open-ended programs (I9-F), the test that decided this release:** a program from a plain specification, first
  attempt only, 280 specifications frozen before any model under test saw them. v5 solved 240 and v3 219, +7.5 points
  with a 95% interval of [+2.5, +12.5]. The gain is in file effects (27 of 40 against 12), contracts and `par`.
- **Aether 1.1 and 1.2 forms:** 87 of 124 tasks against v3's 79 (+6.5 points, [-1.6, +14.5]).
- **Fresh tasks:** 737 of 826 against v3's 714 (+2.8 points, [+0.5, +5.1]).
- **How it was chosen:** two rules, each fixed before the score it reads existed, compared v5 with an unpublished
  seed-42 run of this recipe on the previous data; v5 passed both. The last training step is released, as fixed
  before training.

## How to use

Install it with Ollama. The weights are already quantized, so there is no `-q`:

```
hf download emkey1/Gemma-4-12B-Aether-int8 --local-dir Gemma-4-12B-Aether-int8
cd Gemma-4-12B-Aether-int8
ollama create gemma-4-12b-aether -f Modelfile
```

The included `Modelfile` sets `PARAMETER num_ctx 32768`, because `/v1` ignores per-request context options.

The model was trained with thinking **off** and with **no system message**. Serve it the same way:
- **`/v1`** (OpenAI-compatible): send `"reasoning_effort": "none"`.
- **Native `/api/chat`:** send `"think": false`. With neither field, thinking turns on and the model has not been
  trained for that.
- **Prompt:** with thinking off, the template ends the prompt in an empty thought channel,
  `<|turn>model\n<|channel>thought\n<channel|>`. The model trained on exactly that. Before scoring, Ollama's rendering
  of a `/v1` message with `"reasoning_effort": "none"` was checked: one `<bos>` and that ending.

```
curl http://localhost:11434/v1/chat/completions -d '{
  "model": "gemma-4-12b-aether",
  "temperature": 0,
  "reasoning_effort": "none",
  "messages": [{"role": "user", "content": "Write an Aether program that prints the squares of 1 to 5, one per line."}]
}'
```

- **These are the scored tensors.** The scored model is the merged 16-bit model imported with
  `ollama create -q int8` (Ollama's MLX quantization, group size 64). Importing this folder gives a model whose 677
  tensors match the scored one's by name, type, shape and bytes, with the same Ollama config. The only addition to the
  merged model's `config.json` is its `quantization` block.
- **Tested with Ollama only:** version 0.40.22 on an Apple Silicon Mac. The layout is standard MLX, but mlx-lm and
  mlx-vlm have not been tried.
- **Speed.** About 22 tokens a second on the Mac used for this card (three fresh loads, 21 to 24); v3's int8,
  measured alongside, ran at the same speed.
- **Memory.** Ollama reported 12 GB on a fresh load at a 32K context, and 77 GB by the end of a full scoring pass:
  the runner's cache grows over a long session, and unloading the model frees it. With v3 at int8 on a 32 GB Mac, a
  first scoring pass stayed within memory; by the end of a second in the same session the runner had grown to 59 GB
  and the Mac was swapping heavily.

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
that form, and I9-F uses specifications without an expected output. Keep the Aether compiler in the loop.

## Training

- **Method**: LoRA r=32, alpha=64, dropout 0, on the text layers only: the seven attention and MLP projection names,
  131M trainable parameters, about 1% of the model. Vision and audio are untouched.
- **Loading.** The base model was loaded in Unsloth's 4-bit mode with `FastModel`. Training text is rendered exactly
  as served, keeping the template's one BOS and the empty thought channel.
- **Optimisation.**
  - lr 1e-4, linear decay over 3 epochs (1,212 steps); batch 1 × 8 gradient accumulation; seed 42.
  - Loss on responses only (prompt tokens masked). No system message on any record.
  - **No early stopping**: the last step of epoch 3 is released (see "How the release was chosen").
  - Unsloth + TRL + PEFT on one GPU host, 4 h 37 min.
- **Data**: 3,210 instruction records (220 of them Python) and 82 repair records on Aether 1.2; 60 records were held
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
  - Python pairs (MiMo's programs for the same tasks) to limit the drift away from Python;
  - **new in v5, 634 pairs in four batches**: 222 for the forms Aether 1.1 and 1.2 added, and 412 covering `par`,
    file round trips, record methods, contracts and JSON/TOON navigation. Their tasks were written by the untrained
    Qwen3.8-Flash-Next. Their Aether solutions were written with the 1.2 medium guide by the untrained Qwen3.8-27B
    (593) or by other open-weight models (41), and kept only where the program compiles, prints the expected output
    and uses the form the task asks for.
- **Decontamination**:
  - Every training example is checked against every benchmark task: an identical expected output is dropped, and
    5-gram similarity to any reference solution must stay below 0.5.
  - The held-out suites are excluded from data authoring and from failure mining.
  - The I9-F specifications and the 1.1/1.2 form tasks are never used to write training data.

The language, its compiler, the guides, the benchmark tasks, the training data and every scoring report are at
[emkey1/aether](https://github.com/emkey1/aether) (`bench/`, `training/`; this model is run `gemma4-12b-v5`).

## Limitations

- **Aether only.** v3's Python was badly degraded, and this version was not measured.
- **Language version.** The model knows Aether 1.2 (2026-12-08). Aether 1.0 froze the language: valid programs keep
  compiling with the same output, so later releases add to what it knows.
- **Program size.** It writes small, self-contained programs well. It has not been evaluated on multi-file projects
  or long programs.
- **Wrong output.** More of its failures compile and print the wrong thing than the larger siblings', so a clean
  compile is not proof the program is right.
- **Speed.** It is a dense 12B model, so it is slower per token than its size suggests: about 22 tokens a second
  here.
- **One stack tested.** This file was scored and checked with Ollama only.

## License and attribution

Apache-2.0, as the base model. Distilled training data was generated with MiMo-V2.6-Flash-RL (MIT, Xiaomi),
Qwen3.8-Flash-Next and Qwen3.8-27B.
