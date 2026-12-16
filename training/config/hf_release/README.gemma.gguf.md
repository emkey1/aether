---
license: apache-2.0
base_model: google/gemma-4-12B-it
base_model_relation: finetune
language:
  - en
tags:
  - code
  - aether
  - gemma4
  - fine-tuned
  - gguf
pipeline_tag: text-generation
---

# Gemma-4-12B-Aether-GGUF

> **Repositories:** GGUF, 6-bit (this one) [emkey1/Gemma-4-12B-Aether-GGUF](https://huggingface.co/emkey1/Gemma-4-12B-Aether-GGUF) · adapter [emkey1/Gemma-4-12B-Aether-LoRA](https://huggingface.co/emkey1/Gemma-4-12B-Aether-LoRA) · merged [emkey1/Gemma-4-12B-Aether](https://huggingface.co/emkey1/Gemma-4-12B-Aether) · 8-bit for Ollama [emkey1/Gemma-4-12B-Aether-int8](https://huggingface.co/emkey1/Gemma-4-12B-Aether-int8) · larger siblings [emkey1/Qwen4-35B-A3B-Aether-GGUF](https://huggingface.co/emkey1/Qwen4-35B-A3B-Aether-GGUF), [emkey1/Qwen3.8-Flash-Next-Aether-GGUF](https://huggingface.co/emkey1/Qwen3.8-Flash-Next-Aether-GGUF)

This repository: the fine-tune merged into the base weights and quantized to 6 bits (`Q6_K`), as a **GGUF for
llama.cpp**: one 9.8 GB file that fits a 12 GB graphics card. It is the form every score below was measured in.

**This is v5 (2026-12-15),** trained on Aether 1.2. It replaces v3 of 2026-11-08, which was trained on Aether 1.0 and
stays in the merged, adapter and int8 repositories at the tag `v3`. Against v3 in this same form it solves 7 more of the
126 benchmark tasks on the first attempt and 21 more of 280 open-ended program specifications (see Results).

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

All scores use no guide in the prompt, temperature 0, seed 42 and one sample per task. The benchmark allows up to two
repair rounds in which the model sees the compiler's diagnostic and the observed output; the other tests take the
first attempt only.
- "First attempt" counts tasks solved by the first program; "after repair" counts tasks solved within the repairs.
- Graded with the Aether 1.2 compiler (language 2026-12-08-11).
- Every column is a `Q6_K` GGUF served by llama.cpp the same way: this file; v3 converted the same way; and an
  unpublished seed-42 run of this recipe on the previous data (Aether 1.2, without the batches new in v5), which the
  release rule compared against.
- Columns: first attempt (after repair).

| suite | tasks | **this file (v5)** | v3, same form | previous data, seed 42 |
|---|---:|---:|---:|---:|
| core | 35 | **33 (35)** | 33 (34) | 33 (35) |
| hard: TOON data processing | 14 | **13 (14)** | 11 (13) | 12 (12) |
| hard: other | 5 | **4 (5)** | 2 (2) | 3 (5) |
| algorithms | 19 | **19 (19)** | 19 (19) | 19 (19) |
| **main total** | **73** | **69 (73)** | 65 (68) | 67 (71) |
| held-out: surface | 15 | **10 (13)** | 10 (14) | 11 (12) |
| held-out: algorithmic | 14 | **13 (14)** | 12 (13) | 10 (10) |
| held-out: specification | 12 | **6 (9)** | 6 (8) | 5 (8) |
| held-out: TOON / memory streams | 12 | **5 (6)** | 3 (5) | 5 (6) |
| **held-out total** | **53** | **34 (42)** | 31 (40) | 31 (36) |
| **all** | **126** | **103 (115)** | 96 (108) | 98 (107) |

- **Against v3**, paired over the same tasks: after repair +7 tasks, +5.6 points with a 95% interval of [0.0, +11.1];
  first attempts 103 against 96.
- **Its weak spot is the held-out suites:** 34 first attempts of 53, and TOON with memory streams 5 of 12 even after
  repair. Keep the compiler in the loop.
- **Held-out suites:** these were never used to write training data or to mine failures, and they played no part in
  choosing the release.
- **One training run with one seed** stands behind these figures. In this series two seeds of one recipe have written
  different first programs on 21 of 126 tasks, so small differences describe this set of weights and not the recipe.

### Open-ended programs (I9-F): the test that decided this release

The benchmark gives every task with its expected output. I9-F asks for a program from a plain specification, closer
to how the model is meant to be used.
- **The set.** 280 specifications, 40 in each of seven categories. They were written once by a third model family
  (DeepSeek V4.1 Flash, neither under test nor a judge), and kept only where two judge models (Mistral Large 3 and
  Qwen3.8-Flash) worked out the same expected output. The set was frozen before any model under test saw it.
- **The run.** One program per specification, first attempt only, no repairs, no guide. A program passes when it
  compiles, runs cleanly and prints the confirmed output, without holding most of the output's numeric lines as
  fixed strings.

| category | **v5** | v3 | previous data, seed 42 |
|---|---:|---:|---:|
| text processing | **34** | 35 | 37 |
| records with methods | **39** | 40 | 39 |
| JSON and TOON | **35** | 37 | 35 |
| file effects | **27** | 12 | 16 |
| contracts | **38** | 31 | 29 |
| concurrency with `par` | **37** | 32 | 32 |
| numeric work | **30** | 32 | 34 |
| **all (of 280)** | **240 (85.7%)** | 219 (78.2%) | 222 (79.3%) |

- Paired against v3: 36 specifications only v5 solves and 15 only v3 solves, +7.5 points with a 95% interval of
  [+2.5, +12.5] (McNemar's exact test p = 0.005). Against the seed-42 run: +6.4 points, [+1.1, +11.4] (p = 0.022).
- The gain is in the categories the new training data covers: file effects (27 against 12), contracts and `par`.
  It is slightly behind v3 on text processing, JSON/TOON and numeric work.
- Programs that ran cleanly but printed the wrong output: 11 for v5, 10 for each of the others. That is more than the
  larger siblings (3 to 6), so a clean run is not proof the program is right. None copied an expected output.

### Aether 1.1 and 1.2 forms

124 tasks that need a form Aether 1.1 or 1.2 added (first attempt): v5 solved 87, v3 79 (+6.5 points, 95% interval
[-1.6, +14.5]) and the seed-42 run 74 (+10.5 points, [+1.6, +19.4]).

### Fresh tasks

On 826 fresh tasks that no run trained on and that played no part in choosing a checkpoint, first attempt only:
v5 solved 737 (89.2%), v3 714 (+2.8 points, 95% interval [+0.5, +5.1]) and the seed-42 run 703 (+4.1 points,
[+1.6, +6.8]). These tasks are close to the training pairs (they share the task-category rotation of the distilled
pairs, and each prompt shows the expected output), so the benchmark and I9-F are the harder tests.

### How the release was chosen

Two rules, each fixed before the score it reads existed, compared v5 with the seed-42 run on the previous data. The
first, fixed before training, required a gain on the 1.1/1.2 forms with the benchmark and the fresh tasks as guards;
v5 passed it on 2026-12-13. The next day I9-F became the deciding test, fixed before any model answered it: a paired
difference with a 95% interval above zero, and none of the benchmark after repair, the 826 fresh tasks and the
1.1/1.2 forms falling by more than 3 points. v5 passed that too, and it is ahead of v3 on all four.

The last training step is released, as fixed before training. Eval loss on a held-out slice of the training data
was lowest near the end of epoch 2 (0.068 at step 800) and 0.073 at the end. It was not used.

## How to use

The model was trained with thinking **off** and with **no system message**. Serve it the same way.

### llama.cpp

```
llama-server -m gemma4-12b-aether-v5-Q6_K.gguf -c 32768 -ngl all --jinja \
  --chat-template-kwargs '{"enable_thinking":false}'
```

- **The prompt.** With thinking off, the template ends the prompt in an empty thought channel,
  `<|turn>model\n<|channel>thought\n<channel|>`, and the model trained on exactly that. llama.cpp's rendering of this
  file's template was checked against the training text: the same 54 tokens, with the one `<bos>` added by the
  server. A server that renders anything else will not get these results.
- **Memory.** v3 in this form held 10.7 GiB of GPU memory with a 32K context; this file has the same size and
  layout.
- **Speed.** 95 tokens a second on the GPU host used for this card. The file was made and tested with llama.cpp
  commit `1352b6e` (2026-12-09).
- Other GGUF runtimes (LM Studio, Ollama) should work; none was tried with this file.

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
that form, and I9-F above uses specifications without an expected output. Keep the Aether compiler in the loop.

## The quantization

- `llama-quantize` type `Q6_K` from a 16-bit GGUF of the merged model (the merged repository's weights).
- 6 bits was chosen to fit a 12 GB card with a 32K context. On the first release of this model, 4-bit forms lost
  much more than 8-bit (the int8 repository's card at the tag `v3` has the numbers).
- The published file was checked before upload: its tensor data is byte for byte the file that was scored, and
  served again it wrote the same programs on a smoke test.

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
- **Other forms.** Every v5 score above is for this file. The int8 model in the int8 repository, made from the same
  merged weights, scored 104 (115) on the benchmark under Ollama; the merged 16-bit model and the adapter were not
  scored.

## License and attribution

Apache-2.0, as the base model. Distilled training data was generated with MiMo-V2.6-Flash-RL (MIT, Xiaomi),
Qwen3.8-Flash-Next and Qwen3.8-27B.
