---
license: other
license_name: openmdw-1.1
license_link: https://openmdw.ai/license/1-1/
base_model: nvidia/NVIDIA-Nemotron-Labs-Dory2.0-4B-BF16
base_model_relation: finetune
language:
  - en
tags:
  - code
  - aether
  - dory2
  - looped
  - fine-tuned
pipeline_tag: text-generation
---

# Dory2.0-4B-Aether

> **Repositories:** merged, 16-bit (this one) [emkey1/Dory2.0-4B-Aether](https://huggingface.co/emkey1/Dory2.0-4B-Aether) · GGUF, 4-bit [emkey1/Dory2.0-4B-Aether-GGUF](https://huggingface.co/emkey1/Dory2.0-4B-Aether-GGUF) · larger fine-tunes [emkey1/Gemma-4-12B-Aether-GGUF](https://huggingface.co/emkey1/Gemma-4-12B-Aether-GGUF), [emkey1/Qwen4-35B-A3B-Aether-GGUF](https://huggingface.co/emkey1/Qwen4-35B-A3B-Aether-GGUF)

A fine-tune of NVIDIA's [Dory2.0-4B](https://huggingface.co/nvidia/NVIDIA-Nemotron-Labs-Dory2.0-4B-BF16) that writes **Aether** programs with no language guide
in the prompt. At 4B parameters it is the smallest model of this series. Dory2.0 is a *looped* model: it runs its middle
layers one to four times for each token, and you choose the number when you start the server. More loops give better
programs and slower answers.

[Aether](https://github.com/emkey1/aether) is a small, statically typed language with explicit effects
(`fx { }` blocks), contracts (`@pre` / `@post`), records with methods, arrays and 2-D arrays, maps
(`Map[Text, T]`), and a built-in JSON/TOON API. It is new, so general models do not know it. This fine-tune puts that
knowledge into the weights.

It is trained on **Aether 1.2** (language 2026-12-08-11).

This repository: the **merged** 16-bit model (8.2 GB) for vLLM. For llama.cpp, or a machine with less memory, use the
4-bit file in [emkey1/Dory2.0-4B-Aether-GGUF](https://huggingface.co/emkey1/Dory2.0-4B-Aether-GGUF).

**Use four loops, or three.** Four solved the most fresh tasks and three was close enough behind that our tests cannot separate
them, so take three if speed matters (see Results). NVIDIA suggests two for general use; here two is clearly weaker.

**It needs a special build of the server.** Neither vLLM nor llama.cpp had released support for Dory2.0 when this card
was written (2026-12-28). NVIDIA's model card points to a fork of each, and those are what we used (see "How to use").

**This is an Aether specialist.** Asked for Python in the layout of its training prompts, it usually answers in Aether (see Results). For anything other than Aether, use NVIDIA's model.

## Results

Scores use no guide in the prompt, thinking off, temperature 0, seed 42, one sample per task, and up to two repair
rounds in which the model sees the compiler's diagnostic and the observed output.
- "First attempt" counts tasks solved by the first program; "after repair" counts tasks solved within the repairs.
- Graded with the Aether 1.2 compiler (language 2026-12-08-11).
- Column: first attempt (after repair).
- Every figure in this table is for these weights, served by vLLM.

| suite | tasks | 1 loop | 2 loops | 3 loops | **4 loops** |
|---|---:|---:|---:|---:|---:|
| core | 35 | 33 (33) | 32 (34) | 33 (35) | 34 (35) |
| hard: TOON data processing | 14 | 7 (9) | 12 (14) | 12 (13) | 13 (13) |
| hard: other | 5 | 0 (0) | 1 (2) | 4 (4) | 3 (3) |
| algorithms | 19 | 11 (11) | 16 (16) | 17 (17) | 16 (17) |
| **main total** | **73** | **51 (53)** | **61 (66)** | **66 (69)** | **66 (68)** |
| held-out: surface | 15 | 6 (7) | 8 (11) | 13 (13) | 8 (11) |
| held-out: algorithmic | 14 | 3 (3) | 2 (2) | 5 (6) | 4 (6) |
| held-out: specification | 12 | 1 (1) | 3 (6) | 4 (5) | 4 (6) |
| held-out: TOON / memory streams | 12 | 1 (1) | 4 (5) | 6 (6) | 6 (8) |
| **held-out total** | **53** | **11 (12)** | **17 (24)** | **28 (30)** | **22 (31)** |
| **all** | **126** | **62 (65)** | **78 (90)** | **94 (99)** | **88 (99)** |

- **At three or four loops it solves 99 of 126 after repair**, with no guide. On the first attempt it solves 94 at three and
  88 at four, a gap within this benchmark's noise.
- **NVIDIA's untrained model** solves none on the first attempt without a guide, and 22 after repair (at two loops). With
  a ~14K-token guide in every prompt it reaches 51 (70) at four loops.
- **Held-out suites:** these were never used to write training data or to mine failures.

### Fresh tasks, by loop count

On 1,022 fresh tasks that no run trained on, first attempt only, no guide, for the 16-bit weights under vLLM:

| loops | solved of 1,022 |
|---:|---:|
| 1 | 590 (58%) |
| 2 | 823 (81%) |
| 3 | 852 (83%) |
| **4** | **866 (85%)** |

- Two loops are clearly better than one, and four than two. Four against three is +1.4 points with a 95% interval of
  [−0.5, +3.2], which does not separate them.
- These tasks are close to the training pairs in style, and each prompt shows the expected output. The benchmark
  above is the harder test.
- Four further tasks of the set are left out because their expected output contradicts their wording.
- **The second stage of training was repeated with another seed** to check that its gain at two loops is not luck. On a
  second machine the model before that stage solved 782 and 784 of these tasks, this model 826, and the repeat 805. Both
  seeds together gained 3.2 points (95% interval 1.3 to 5.1). This model is the first of the two, chosen before the
  second was scored.
- **Leave thinking off, unless you repair and can wait.** With thinking on, at four loops, first attempts solved 782 of
  these tasks against 858 with it off (both runs on a second machine), and took ten times as many tokens. It got fewer
  outputs wrong but made four times as many compile errors, most often a `println` outside an `fx` block. On the
  126-task benchmark, up to two repairs brought thinking to 113 solved against 103 without it. That gap is not large
  enough to be sure of (95% interval −0.8 to +16.7 points).

### Python, same tasks

**It has largely lost Python in this prompt format.** We gave both models the same tasks with a prompt that asks for
Python 3 and is otherwise laid out like the Aether one:

| suite | tasks | NVIDIA's model | this model |
|---|---:|---:|---:|
| core | 35 | 21 (26) | 4 (7) |
| hard: TOON data processing | 14 | 0 (0) | 0 (0) |
| hard: other | 5 | 2 (3) | 0 (1) |
| algorithms | 19 | 14 (17) | 6 (14) |
| **main total** | **73** | **37 (46)** | **10 (22)** |
| held-out: surface | 15 | 12 (13) | 0 (1) |
| held-out: algorithmic | 14 | 7 (12) | 0 (3) |
| held-out: specification | 12 | 4 (5) | 0 (1) |
| held-out: TOON / memory streams | 12 | 7 (8) | 0 (0) |
| **held-out total** | **53** | **30 (38)** | **0 (5)** |
| **all** | **126** | **67 (84)** | **10 (27)** |

- Of this model's 126 first answers, 116 were Aether programs, although the prompt asks for Python. The Python errors it
  then saw led it back to Python on some tasks.
- In six requests in ordinary words (three for Python, one for JavaScript, two general questions) it answered normally.
  That is a spot check, not a score.
- Both columns are 16-bit GGUF files at four loops under llama.cpp, on one machine. If you need Python, use NVIDIA's model.

## How to use

### vLLM

Install the fork NVIDIA's card names:

```
VLLM_USE_PRECOMPILED=1 \
VLLM_PRECOMPILED_WHEEL_COMMIT=0b5a44fe08c86883a71223ec2920865ca5c1a227 \
pip install "git+https://github.com/fladhak/vllm.git@dory2-rebase-20261103"
```

Then serve:

```
vllm serve emkey1/Dory2.0-4B-Aether --max-model-len 16384 \
  --hf-overrides '{"n_recurrent_loops": 4, "recurrent_kv_cache_mode": "per_loop"}' \
  --enforce-eager --no-enable-prefix-caching
```

and send `"chat_template_kwargs": {"enable_thinking": false}` with each request. These are the settings the scores were
made with, at commit `ff70447` of the fork. NVIDIA's faster options (self-speculative decoding, last-loop caching) should
work, but we did not test them. Change `n_recurrent_loops` for another loop count.

Stock Transformers cannot load this model.

### Prompt format

The model was trained with thinking **off** and with **no system message**. Serve it the same way. The prompt used in
training and evaluation is a single user message:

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

Keep the Aether compiler in the loop: feeding its diagnostic back fixes some of the first-attempt misses.

## Training

Two stages, both with LoRA (r=32, alpha=64) in 16-bit on one GPU host, each merged into the weights at its end.

1. **Learning Aether.** Three epochs (1,212 steps) at two loops; lr 1e-4, batch 1 × 8 gradient accumulation, seed
   3407, loss on responses only.
2. **Depth distillation**, the last stage NVIDIA describes for Dory2.0, repeated here on Aether. The model writes answers
   at one, two and three loops, and each loop count learns to predict what the next one up would have written: two
   teaches one, three teaches two, and four, frozen, teaches three. No reference answers and no grader are used. Six
   rounds, 2,880 answers, 360 steps, seed 3407. On the fresh tasks this took one loop from 498 to 590 solved, and two
   loops from 799 to 823. At three and four loops the change was too small to read (837 to 852, and 870 to 866).

**Data for stage 1**: 3,210 instruction records (220 of them Python) and 82 repair records on Aether 1.2; 60 records were
held out for the eval loss. Every Aether program compiles and prints its stated output with the 1.2 compiler. The records
are:
- a curated corpus of Aether programs and natural-language task/solution pairs;
- repair drills: a broken program, the compiler's diagnostic, the fix;
- targeted packs for the idioms earlier runs got wrong, written from failure classes on the main suites, never from task
  text;
- a standard-library pack covering every builtin family in the official list;
- **distilled pairs**: task statements and independent Python solutions written by
  [MiMo-V2.6-Flash-RL](https://huggingface.co/XiaomiMiMo/MiMo-V2.6-Flash-RL) (MIT), with Aether solutions written with
  the guide by an untrained base model or by MiMo, kept only where the Aether program prints exactly what the Python
  program prints;
- 634 pairs for newer and rarer forms (the ones Aether 1.1 and 1.2 added, `par`, file round trips, record methods,
  contracts, JSON/TOON navigation), with tasks written by Qwen3.8-Flash-Next and solutions by Qwen3.8-27B and other
  open-weight models, kept only where the program prints the expected output;
- Python pairs (MiMo's programs for the same tasks) meant to limit the drift away from Python. They did not prevent it in
  this prompt format (see Results).

**Prompts for stage 2**: 1,744 task statements from the same writers, none of them in the stage 1 data, the fresh tasks or
the benchmark. Only the statements were used.

**Decontamination**: every stage 1 example is checked against every benchmark task: an identical expected output is
dropped, and 5-gram similarity to any reference solution must stay below 0.5. The held-out suites are excluded from data
authoring and from failure mining.

The language, its compiler, the guides, the benchmark tasks and the training data are at
[emkey1/aether](https://github.com/emkey1/aether) (`bench/`, `training/`). This model is run `dory2-4b-dd1`.

## Limitations

- **Aether only.** With a Python task laid out like the Aether prompt above, 116 of its 126 first answers were Aether
  programs, and it solved 10 against 67 for NVIDIA's model. It does write Python when asked in ordinary words, but only
  three such requests were tried.
- **A small model.** The larger fine-tunes of this series solve more: the Gemma 4 12B one 103 (115) of 126, and the
  Qwen4-35B-A3B one 105 (120), as GGUF files on the same benchmark.
- **Weak on hard algorithms.** Of the 14 held-out algorithmic tasks it solves 4, and 6 after repair, at four loops.
- **One sample per task.** On 126 tasks, a difference of about seven does not separate two models.
- **Different hardware or servers change some answers.** The same weights scored a few tasks apart on two machines.
- **Program size.** It writes small, self-contained programs. It has not been evaluated on multi-file projects or long
  programs.
- **Safety.** The fine-tune was not tested for safety, bias or privacy. NVIDIA's
  [model card](https://huggingface.co/nvidia/NVIDIA-Nemotron-Labs-Dory2.0-4B-BF16) describes the original's testing and limits.

## Licence

NVIDIA released Dory2.0 under the [OpenMDW License Agreement, version 1.1](https://openmdw.ai/license/1-1/)
(OpenMDW-1.1), and this fine-tune is released under the same licence. The licence text is in `LICENSE`, and `NOTICE` says
where the model comes from and what was changed. NVIDIA had no part in this fine-tune and does not endorse it.
