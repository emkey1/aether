# I8 step 0: weight format on the archived MoE reports (2026-11-28)

Roadmap item **I8. Format cost**, step 0 (`docs/aether_roadmap.md`, "Inference"), listed in step 4 ("The first five things to do") as "the MoE reports sharing 1,776 tasks".

**Reported, not deciding (roadmap step 4, class C).** The 1,776 tasks are a drafting set and fine-tune outputs: counts and rates only, no task ids, prompts, programs or stderr. Held-out benchmark suites give per-suite pass and fail totals only.

Command, from the repo root (reads only; runs no program, model or network call):

```sh
python3 results/decisions/i8_format_step0.py > results/decisions/i8_format_step0_2026-11-28.md
```

Inputs:

- `training/distill/fep-20261118/report__filter_e3.json.gz`
- `training/distill/fe3-20261104/report__filter.json.gz`
- `training/distill/fep-20261118/report__filter_e2.json.gz`
- `training/distill/fep-20261118/report__filter_e3_ep2.json.gz`
- `training/training_runs/e3-int4-1.0-20261101/score/q8/tuned__<suite>.json.gz`, eight suites
- `training/training_runs/e3-int4-1.0-20261101/score/int4/tuned__<suite>.json.gz`, eight suites
- `training/training_runs/e3-int4-1.0-20261101/score/nvfp4/tuned__<suite>.json.gz`, eight suites
- `training/training_runs/e3-int4-1.0-20261101/score/mxfp4/tuned__<suite>.json.gz`, eight suites
- `training/training_runs/guided-base-1.0-20261031/score/moe/guided__<suite>.json.gz`, eight suites
- `training/training_runs/guided-base-mxfp4-1.0-20261101/score/mxfp4/guided__<suite>.json.gz`, eight suites
- `training/training_runs/qwen36-35b-a3b-e3-t02/score/tuned__<suite>.json.gz`, the four main suites
- the scan of section 1: every `*.json.gz` under `training/`, `bench/results/`, `results/`
- `tools/aether_doc_bench.py` (`classify_attempt`, `first_attempt_of`), `tools/aether_specialization_corpus_policy.py` (`SEALED_MANIFESTS`)
- read for the conditions: `training/distill/fe3-20261104/README.md`, `training/distill/fep-20261118/README.md`, `training/training_runs/e3-int4-1.0-20261101/README.md`, `training/training_runs/guided-base-1.0-20261031/README.md`, `training/training_runs/guided-base-mxfp4-1.0-20261101/README.md`

## 1. The reports, and which pair

Every MoE report in the repo holding any of the 1,776 tasks of `f1`, `f2` and `f3-20261103`: the script scans every packed report under `training/`, `bench/results/`, `results/` whose model name contains `35b-a3b` and stops unless these four are all it finds. Each holds all 1,776.

| report | weights | format | date | answered | model | guide | repair rounds | seed | output cap | context | grader | prompt template |
|---|---|---|---|---:|---|---|---:|---:|---:|---:|---|---|
| `training/distill/fep-20261118/report__filter_e3.json.gz` | e3 | int8 | 2026-11-18 | 2,802 | `aether-qwen36-35b-a3b-e3-q8-32k` | none | 0 | 42 | 8,192 | 32,768 | 2026-10-30-1 (b968240e) | 4941abd6 |
| `training/distill/fe3-20261104/report__filter.json.gz` | e3 | mxfp4 | 2026-11-04 | 1,776 | `aether-qwen36-35b-a3b-e3-mxfp4-32k` | none | 0 | 42 | 8,192 | 32,768 | 2026-10-30-1 (b968240e) | 4941abd6 |
| `training/distill/fep-20261118/report__filter_e2.json.gz` | e2 | int8 | 2026-11-18 | 2,802 | `aether-qwen36-35b-a3b-e2-q8-32k` | none | 0 | 42 | 8,192 | 32,768 | 2026-10-30-1 (b968240e) | 4941abd6 |
| `training/distill/fep-20261118/report__filter_e3_ep2.json.gz` | e3 at epoch 2 | int8 | 2026-11-18 | 2,802 | `aether-qwen36-35b-a3b-e3-ep2-q8-32k` | none | 0 | 42 | 8,192 | 32,768 | 2026-10-30-1 (b968240e) | 4941abd6 |

- **The pair.** Only e3 answered the 1,776 at two formats: mxfp4 in fe3 and int8 as 1,776 of fep's 2,802. Both are Ollama imports of e3's merged bf16 export (`ollama create -q`), the same model names as the 2026-11-01 format session in section 4; nothing in the reports records a weights digest, so "same weights" rests on those READMEs. Same grader binary, prompt template, seed, output cap and context, no guide, no repair, T=0 and thinking off by the destinations: fe3 records the destinations hash of the 2026-11-01 mxfp4 session (`training/training_runs/e3-int4-1.0-20261101/destinations.mxfp4.json`, whose committed copy differs from it only by the destination-id rename of 98ea5b1), and fep's `run.sh` writes the int8 one with the same settings.
- **Prompts.** The first-attempt prompt hash matches the int8 arm's on 1,776 of 1,776 tasks for mxfp4, 1,776 for e2 and 1,776 for e3 at epoch 2; the server's prompt token count matches on 1,776 of 1,776 between the two formats.
- **What differs besides format.** The sessions are 14 days apart; the int8 pass ran on Ollama 0.40.15 (`training/distill/fep-20261118/README.md:50`), and the mxfp4 pass's server version is not recorded (a pass two days after it ran 0.40.13, `training/distill/fv3-20261105/README.md:41`). The int8 pass answered the 1,776 inside a 2,802-task file, so the case order and the server's prompt cache differ. These ride along with format in the pair below.
- **Kept out of the paired table:** e2 and e3's epoch-2 adapter (different weights, same format); they are section 3, a scale for how far nearby weights move these tasks, not an A/A.
- **Not on the 1,776, so not in the pair** (the other MoE report sets, all on the benchmark's suites): e3 at int8, int4, nvfp4 and mxfp4 (`training/training_runs/e3-int4-1.0-20261101/`) and the guided base at int8 and mxfp4 (`guided-base-1.0-20261031/`, `guided-base-mxfp4-1.0-20261101/`), tabulated apart in section 4; e3's published bf16 reports (`qwen36-35b-a3b-e3/score/tuned__*`: vLLM, grader 2026-10-21-8) and its int8 Python-lane reports (`python__*`: not Aether); the T=0.2 repeats of e3 and its epoch-2 adapter (`qwen36-35b-a3b-e3-t02/`, `qwen36-35b-a3b-e3-ep2-t02/`), used only in section 5; other adapters and runs (`qwen36-35b-a3b-v1`, `-v2`, `-v2-ep2`, `-e2`, `-e3-ep1`, `-e3-ep2`, `-smoke-a`), each at bf16 in Aether (their int8 reports are the Python lane); the untrained base at int8 with the 1.0-beta2 guide and with none (`base-qwen36-35b-a3b-int8-20261022/`, pre-1.0 grader), one format; and the untrained base's boards under `bench/results/` (format not recorded, T 0.2).

## 2. e3 at two formats on the 1,776 tasks

### Per format

No repair ran in either pass, so the final count is the first-attempt count.

| e3, first attempt | passed | rate | failed | coded | uncoded | silent wrong | crash or hang | contract | no answer | infra | length caps |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| int8 | 1,572 | 88.5% | 204 | 55 | 3 | 145 | 1 | 0 | 0 | 0 | 0 |
| mxfp4 | 1,546 | 87.0% | 230 | 55 | 7 | 168 | 0 | 0 | 0 | 0 | 0 |

Classes are `classify_attempt`'s, worst first: "silent wrong" exited as a success with the wrong output; "coded" and "uncoded" failed with and without a diagnostic code. The distill READMEs count coded / return code / wrong output instead, so their columns do not line up with these.

### Paired, mxfp4 minus int8

| tasks | both pass | int8 only | mxfp4 only | both fail | discordant | mxfp4 minus int8, points [95%] | sign test p |
|---:|---:|---:|---:|---:|---:|---|---:|
| 1,776 | 1,487 | 85 | 59 | 145 | 144 (8.1%) | -1.46 [-2.76, -0.17] | 0.04 |

- **Byte-identical first programs:** 365 of 1,776 (20.6%); 0 of those differ in outcome. Every discordant task is among the other 1,411, where the two formats wrote different programs: 10.2% of them are discordant.
- Interval: paired bootstrap over tasks, 10,000 resamples, `random.Random(42)`, percentile; sign test: exact two-sided binomial on the discordant tasks.

### By prompt length

Length is the first-attempt prompt's token count as the Ollama server reported it (`usage.prompt_tokens`: the model's tokenizer over the chat-templated prompt), from the int8 pass. The strata are cut at the quartiles of the 1,776 values (319 to 999 tokens, median 499); ties put uneven counts in a stratum. No prompt carries a guide, so this is the task statement's length.

| prompt tokens | tasks | int8 passed | mxfp4 passed | int8 only | mxfp4 only | mxfp4 minus int8, points [95%] | sign test p |
|---|---:|---:|---:|---:|---:|---|---:|
| up to 443 | 451 | 413 (91.6%) | 411 (91.1%) | 14 | 12 | -0.44 [-2.66, +1.77] | 0.85 |
| 444 to 499 | 445 | 405 (91.0%) | 396 (89.0%) | 25 | 16 | -2.02 [-4.72, +0.90] | 0.21 |
| 500 to 570 | 438 | 389 (88.8%) | 381 (87.0%) | 21 | 13 | -1.83 [-4.57, +0.91] | 0.23 |
| over 570 | 442 | 365 (82.6%) | 358 (81.0%) | 25 | 18 | -1.58 [-4.52, +1.13] | 0.36 |

## 3. Different weights, one format and one session (not a format comparison)

The three int8 passes of fep share a server version and a session but not weights. Their discordance with e3 is the churn between nearby fine-tunes on these tasks, a scale to read section 2's discordance against, not an A/A.

| int8, against e3 | tasks | e3 passed | other passed | e3 only | other only | discordant | other minus e3, points [95%] | sign test p | byte-identical programs |
|---|---:|---:|---:|---:|---:|---:|---|---:|---:|
| e2 (two-epoch schedule) | 1,776 | 1,572 | 1,566 | 77 | 71 | 148 (8.3%) | -0.34 [-1.69, +1.01] | 0.68 | 343 (19.3%) |
| e3's own epoch-2 adapter | 1,776 | 1,572 | 1,546 | 71 | 45 | 116 (6.5%) | -1.46 [-2.65, -0.34] | 0.02 | 463 (26.1%) |

## 4. Beside it: the benchmark's 126 tasks (not the 1,776)

The other MoE reports with one set of weights at more than one format are on the benchmark's eight suites, so they are listed here and kept apart from the pool: e3 at four formats in one session, and the untrained base with the guide at two, a day apart. Main suites (cs, hard_nontoon, hard_v2, v2_pos: 73 tasks) are paired task by task against int8; the held-out suites (`SEALED_MANIFESTS`) give pass and fail totals per suite only. Two repair rounds ran, so each cell gives first attempt and, in parentheses, after repair.

### e3, no guide

| format | date | model | guide | grader | main prompts equal to int8's | main first programs byte-identical to int8's |
|---|---|---|---|---|---:|---:|
| int8 | 2026-11-01 | `aether-qwen36-35b-a3b-e3-q8-32k` | none | 2026-10-30-1 (b968240e) | 73 of 73 | — |
| int4, 8-bit down projections | 2026-11-01 | `aether-qwen36-35b-a3b-e3-int4-32k` | none | 2026-10-30-1 (b968240e) | 73 of 73 | 29 of 73 |
| nvfp4 | 2026-11-01 | `aether-qwen36-35b-a3b-e3-nvfp4-32k` | none | 2026-10-30-1 (b968240e) | 73 of 73 | 25 of 73 |
| mxfp4 | 2026-11-01 | `aether-qwen36-35b-a3b-e3-mxfp4-32k` | none | 2026-10-30-1 (b968240e) | 73 of 73 | 23 of 73 |

| format | main passed, of 73 | frontier passed / failed | frontier_algo passed / failed | frontier_spec passed / failed | sealed_toon passed / failed | held-out passed, of 53 |
|---|---:|---:|---:|---:|---:|---:|
| int8 | 65 (70) | 9 / 6 (14 / 1) | 10 / 4 (11 / 3) | 7 / 5 (8 / 4) | 10 / 2 (11 / 1) | 36 (44) |
| int4, 8-bit down projections | 67 (69) | 9 / 6 (13 / 2) | 10 / 4 (11 / 3) | 7 / 5 (11 / 1) | 7 / 5 (10 / 2) | 33 (45) |
| nvfp4 | 63 (68) | 10 / 5 (13 / 2) | 6 / 8 (9 / 5) | 8 / 4 (8 / 4) | 7 / 5 (9 / 3) | 31 (39) |
| mxfp4 | 64 (68) | 11 / 4 (13 / 2) | 11 / 3 (12 / 2) | 4 / 8 (6 / 6) | 7 / 5 (9 / 3) | 33 (40) |

| main suites, against int8 | int8 only | other only | discordant | other minus int8, points [95%] | sign test p |
|---|---:|---:|---:|---|---:|
| int4, 8-bit down projections, first attempt | 2 | 4 | 6 | +2.74 [-4.11, +9.59] | 0.69 |
| int4, 8-bit down projections, after repair | 2 | 1 | 3 | -1.37 [-5.48, +2.74] | 1.00 |
| nvfp4, first attempt | 4 | 2 | 6 | -2.74 [-9.59, +4.11] | 0.69 |
| nvfp4, after repair | 3 | 1 | 4 | -2.74 [-8.22, +2.74] | 0.62 |
| mxfp4, first attempt | 1 | 0 | 1 | -1.37 [-4.11, +0.00] | 1.00 |
| mxfp4, after repair | 2 | 0 | 2 | -2.74 [-6.85, +0.00] | 0.50 |

### untrained base, 1.0 medium guide

| format | date | model | guide | grader | main prompts equal to int8's | main first programs byte-identical to int8's |
|---|---|---|---|---|---:|---:|
| int8 | 2026-10-31 | `aether-qwen36-35b-a3b-base-q8-32k` | card (b693a67bc16c) | 2026-10-30-1 (b968240e) | 73 of 73 | — |
| mxfp4 | 2026-11-01 | `aether-qwen36-35b-a3b-base-mxfp4-32k` | card (b693a67bc16c) | 2026-10-30-1 (b968240e) | 73 of 73 | 19 of 73 |

| format | main passed, of 73 | frontier passed / failed | frontier_algo passed / failed | frontier_spec passed / failed | sealed_toon passed / failed | held-out passed, of 53 |
|---|---:|---:|---:|---:|---:|---:|
| int8 | 60 (71) | 13 / 2 (14 / 1) | 8 / 6 (11 / 3) | 4 / 8 (9 / 3) | 8 / 4 (9 / 3) | 33 (43) |
| mxfp4 | 61 (67) | 9 / 6 (13 / 2) | 5 / 9 (10 / 4) | 7 / 5 (10 / 2) | 5 / 7 (7 / 5) | 26 (40) |

| main suites, against int8 | int8 only | other only | discordant | other minus int8, points [95%] | sign test p |
|---|---:|---:|---:|---|---:|
| mxfp4, first attempt | 8 | 9 | 17 | +1.37 [-9.59, +12.33] | 1.00 |
| mxfp4, after repair | 5 | 1 | 6 | -5.48 [-12.33, +0.00] | 0.22 |

## 5. Is there an A/A?

I8's rule reads a format cost only against an A/A: the same weights at the same format answering the same tasks again. Section 1's scan groups MoE reports by model name, stack, guide hash, task file, runner and grader binary; these groups hold more than one draw of a task:

| directories | model | guide | draws per task | tasks |
|---|---|---|---:|---:|
| `bench/results/b0_openrouter_20261010/B0` | `qwen/qwen3.6-35b-a3b` | medium | 3 | 73 |
| `bench/results/b0_openrouter_20261010/B1` | `qwen/qwen3.6-35b-a3b` | card | 3 | 24 |
| `bench/results/b0_openrouter_20261010/B1` | `qwen/qwen3.6-35b-a3b` | medium | 3 | 24 |
| `bench/results/b0_openrouter_20261010/P0` | `qwen/qwen3.6-35b-a3b` | card | 3 | 54 |
| `bench/results/b0_openrouter_20261010/S0` | `qwen/qwen3.6-35b-a3b` | medium | 3 | 8 |
| `training/training_runs/qwen36-35b-a3b-e3-ep2-t02/score` | `qwen36-35b-a3b-e3-ep2-t02-tuned` | none | 5 | 126 |
| `training/training_runs/qwen36-35b-a3b-e3-t02/score` | `qwen36-35b-a3b-e3-t02-tuned` | none | 5 | 126 |

None is a T=0 repeat and none is on the 1,776. The hosted rows are the untrained base with a guide, sampled at T 0.2 with seed 42 + repeat (`bench/results/b0_20261007/README.md:31`, whose settings `bench/results/b0_openrouter_20261010/README.md:3-5` repeats). The `-t02` rows are e3 and its epoch-2 adapter at bf16 on vLLM, T=0.2, seeds 42 to 46 (`training/training_runs/qwen36-35b-a3b-e3-t02/README.md`). The nearest thing to an A/A for e3 is therefore its own T=0.2 draws: same weights, format, server and session, different seeds. Sampling at T=0.2 moves more tasks than T=0 run-to-run drift should, so this is an upper reference for an A/A, and on the benchmark's main suites only (held-out suites are not read here).

| e3, bf16, T=0.2, main suites (73 tasks) | passed in each of the 5 draws | discordant tasks between two draws, over the 10 pairs: least / median / most |
|---|---|---|
| first attempt | 65, 66, 64, 65, 67 | 1 (1.4%) / 3 (4.1%) / 4 (5.5%) |
| after repair | 70, 70, 69, 70, 69 | 0 (0.0%) / 1 (1.4%) / 3 (4.1%) |

## 6. What step 0 can and cannot show

- **It can show** how far e3's first attempts on these 1,776 tasks moved between its int8 and mxfp4 imports, as archived: 144 of 1,776 tasks (8.1%) changed outcome, net -1.46 points [-2.76, -0.17] for mxfp4, and only 365 first programs (20.6%) came out byte-identical. In one int8 session, nearby weights moved 116 to 148 tasks and kept 343 to 463 programs identical (section 3): the two formats, across sessions, rewrote about as many programs as a change of weights does within one.
- **By prompt length** the mxfp4 difference is negative in 4 of the 4 quartiles and separable from zero in 0, with point estimates from -2.02 to -0.44 points; over this narrow range of lengths the strata do not show a trend.
- **It cannot attribute that to format.** The two passes differ also in session (14 days), server version (one unrecorded), case order and prompt cache, and nothing archived separates those from the 4-bit quantization. On the benchmark, where all four formats ran in one session, each other copy still wrote a different first program from int8 on most main tasks (section 4), so rewriting is not mainly a session effect there; whether it is the format or run-to-run drift at T=0 needs the A/A.
- **There is no A/A** (section 5): no same-weights, same-format repeat of the MoE at T=0, and none of any kind on the 1,776. The pair meets the first half of I8's rule (its interval excludes zero); the second, discordance beyond the A/A's, cannot be checked. e3's own T=0.2 draws on the main suites disagree on 1 to 4 of 73 tasks between two draws (median 3), at a pass rate near the pool's; the pair's 8.1% is above that range, but the task sets, server and format differ, and T=0.2 sampling is not T=0 drift. Outside the MoE, re-asking Gemma's failed fv3 tasks at T=0 on the same server reproduced only 79 of 134 and 85 of 163 first programs byte for byte (`training/distill/fv3-20261105/README.md:75`), so a T=0 repeat would not read zero either.
- **One set of weights, two formats on the pool.** No bf16, int4 or nvfp4 pass of e3 exists on the 1,776; those formats exist only on the benchmark's 126 tasks (section 4), where 73 main tasks resolve little and the held-out suites are totals only. The published bf16 scores were served by vLLM and graded by a pre-1.0 binary (2026-10-21-8), so they are not tabulated.
- **First attempts only** on the pool, with no guide: prompts are task statements of a few hundred tokens, so the length strata span a narrow range and say nothing about long-context cost. The task mix is the distillation writer's, not the benchmark's. With one or two discordant tasks (section 4's mxfp4 rows) the bootstrap interval collapses onto zero at one end and means little.
- **Same weights is by record, not checked:** the reports carry model names, not weight digests.
