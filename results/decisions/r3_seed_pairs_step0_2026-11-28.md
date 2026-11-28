# R3 step 0: the committed training-seed pairs (2026-11-28)

**Item:** roadmap R3, step 0 (`docs/aether_roadmap.md`, step 4): tabulate the existing pairs of fine-tune runs that differ only in training seed, to say how large seed noise is before R3 trains any.

**Reported, not deciding (roadmap step 4, class C).** Nothing here changes a reading, a target or a margin; Q25's margin is not used.

**Command** (from the repo root):

```sh
python3 results/decisions/r3_seed_pairs_step0.py > results/decisions/r3_seed_pairs_step0_2026-11-28.md
```

**Inputs** (repo paths; packed reports are read, nothing is run):

- `training/distill/c1-20261118/report__filter_c1.json.gz`
- `training/distill/c1-20261118/report__filter_c1_s42.json.gz`
- `training/distill/c1-20261118/report__filter_v3_c1s.json.gz`
- `training/distill/c1-20261118/report__filter_v3_s42_c1s.json.gz`
- `training/distill/f1-20261103/report__filter.json.gz`
- `training/distill/f2-20261103/report__filter.json.gz`
- `training/distill/f3-20261103/report__filter.json.gz`
- `training/distill/fbranch-20261108/report__filter_s3407.json.gz`
- `training/distill/fbranch-20261108/report__filter_s42.json.gz`
- `training/distill/fs42-20261105/report__filter.json.gz`
- `training/distill/fv3-20261105/report__filter_v2.json.gz`
- `training/distill/fv3-20261105/report__filter_v2_s42.json.gz`
- `training/distill/fv3-20261105/report__filter_v3.json.gz`
- `training/distill/fv3-20261105/report__filter_v3_s42.json.gz`
- `training/training_runs/gemma4-12b-late/report__filter_v3.json.gz`
- `training/training_runs/gemma4-12b-late/report__filter_v3_late.json.gz`
- `training/training_runs/gemma4-12b-late/report__filter_v3_late_s42.json.gz`
- `training/training_runs/gemma4-12b-late/report__filter_v3_s42.json.gz`
- `training/training_runs/gemma4-12b-late/report__host_v3.json.gz`
- `training/training_runs/gemma4-12b-late/report__host_v3_late.json.gz`
- `training/training_runs/gemma4-12b-late/report__host_v3_late_s42.json.gz`
- `training/training_runs/gemma4-12b-late/report__host_v3_s42.json.gz`
- `training/training_runs/qwen35-4b-la/report__filter_qwen35-4b-la-base-s3407.json.gz`
- `training/training_runs/qwen35-4b-la/report__filter_qwen35-4b-la-base-s42.json.gz`
- `training/training_runs/qwen35-4b-la/report__filter_qwen35-4b-la-la-s3407.json.gz`
- `training/training_runs/qwen35-4b-la/report__filter_qwen35-4b-la-la-s42.json.gz`
- `training/training_runs/<run>/score/*__<suite>.json.gz`, the eight benchmark suites (not `python__*`, not the smoke suite), for each run of: `gemma4-12b-v2`, `gemma4-12b-v2-q8`, `gemma4-12b-v2-s42`, `gemma4-12b-v2-s42-q8`, `gemma4-12b-v3`, `gemma4-12b-v3-s42`, `qwen35-4b-la-base-s3407`, `qwen35-4b-la-base-s42`, `qwen35-4b-la-la-s3407`, `qwen35-4b-la-la-s42`, `qwen38-27b-r7`, `qwen38-27b-r7-s2`, `qwen38-27b-r7-s3`
- `training/distill/f1-20261103/tasks_frozen.json` (task order only, for the bootstrap)
- `training/distill/f2-20261103/tasks_frozen.json` (task order only, for the bootstrap)
- `training/distill/f3-20261103/tasks_frozen.json` (task order only, for the bootstrap)
- `training/distill/fv3-20261105/tasks_frozen.json` (task order only, for the bootstrap)
- `training/training_runs/gemma4-12b-c1/run.resolved.json`
- `training/training_runs/gemma4-12b-c1-r2/run.resolved.json`
- `training/training_runs/gemma4-12b-c1-s42/run.resolved.json`
- `training/training_runs/gemma4-12b-v2/run.resolved.json`
- `training/training_runs/gemma4-12b-v2-s42/run.resolved.json`
- `training/training_runs/gemma4-12b-v3/run.resolved.json`
- `training/training_runs/gemma4-12b-v3-branch-s3407/run.resolved.json`
- `training/training_runs/gemma4-12b-v3-branch-s42/run.resolved.json`
- `training/training_runs/gemma4-12b-v3-late/run.resolved.json`
- `training/training_runs/gemma4-12b-v3-late-s42/run.resolved.json`
- `training/training_runs/gemma4-12b-v3-s42/run.resolved.json`
- `training/training_runs/qwen35-4b-la-base-s3407/run.resolved.json`
- `training/training_runs/qwen35-4b-la-base-s42/run.resolved.json`
- `training/training_runs/qwen35-4b-la-la-s3407/run.resolved.json`
- `training/training_runs/qwen35-4b-la-la-s42/run.resolved.json`
- `training/training_runs/qwen38-27b-r7/run.resolved.json`
- `training/training_runs/qwen38-27b-r7-s2/run.resolved.json`
- `training/training_runs/qwen38-27b-r7-s3/run.resolved.json`
- `tools/aether_doc_bench.py` (`first_attempt_of`, `case_is_infra_failed`, `classify_attempt`) and `tools/aether_specialization_corpus_policy.py` (`SEALED_MANIFESTS`)
- the READMEs and RESULTS pages named in the tables, for each session's server, precision and order

## Method

- **Pass** is a first attempt with the exact stdout and the expected return code, as the studies' `compare.py` scripts count it (`aether_distill.filter_failure_class` is None). **After repair** is any attempt passing; only the benchmark suites have repair rounds (two). The fresh pools are first attempts only.
- A task enters a pair only when both runs measured it (`case_is_infra_failed` false); the checks section counts any dropped.
- **A minus B** is seed A's pass rate minus seed B's on the shared tasks, in points, with a paired percentile bootstrap over tasks (10,000 resamples, `random.Random(42)` afresh for each interval, the task order of the pool's frozen task files). The interval resamples tasks, not seeds: it says how well these tasks pin down the gap between these two sets of weights, not how a recipe's seeds spread.
- **A only / B only** are the discordant tasks of the paired 2x2 (pass/fail and fail/pass); p is the exact two-sided sign test on them, z = (A only - B only) / sqrt(A only + B only).
- **Same first program** counts tasks whose two first programs are byte-identical (compared by hash).
- Held-out suites (`SEALED_MANIFESTS`: tasks_frontier, tasks_frontier_algo, tasks_frontier_spec, tasks_sealed_toon) give pass and fail totals per suite and seed only.

## The pairs

Every pair below was checked from its two `run.resolved.json` files: apart from the tag, paths, container and tmux names, notes, resolve time, the repo commit at resolve time and the scoring memory wait, the configs differ only where this column says.

| pair | runs | seeds | configs differ in |
|---|---|---|---|
| 12B v2 | `gemma4-12b-v2`, `gemma4-12b-v2-s42` | 3407, 42 | `train.seed` |
| 12B v3 | `gemma4-12b-v3`, `gemma4-12b-v3-s42` | 3407, 42 | `train.seed` |
| 12B c1 | `gemma4-12b-c1-r2`, `gemma4-12b-c1-s42` | 3407, 42 | `train.seed` |
| 12B late | `gemma4-12b-v3-late`, `gemma4-12b-v3-late-s42` | 3407, 42 | `train.seed` |
| 12B branch | `gemma4-12b-v3-branch-s3407`, `gemma4-12b-v3-branch-s42` | 3407, 42 | `train.seed` |
| 4B base | `qwen35-4b-la-base-s3407`, `qwen35-4b-la-base-s42` | 3407, 42 | `train.seed` |
| 4B la | `qwen35-4b-la-la-s3407`, `qwen35-4b-la-la-s42` | 3407, 42 | `train.seed` |
| 27B r7 3407/42 | `qwen38-27b-r7`, `qwen38-27b-r7-s2` | 3407, 42 | `train.seed` |
| 27B r7 3407/2026 | `qwen38-27b-r7`, `qwen38-27b-r7-s3` | 3407, 2026 | `train.seed` |
| 27B r7 42/2026 | `qwen38-27b-r7-s2`, `qwen38-27b-r7-s3` | 42, 2026 | `train.seed` |
| 12B c1 retrain | `gemma4-12b-c1`, `gemma4-12b-c1-r2` | 3407, 3407 | nothing (same seed) |

Used: 12B v2, v3, c1 (with `c1-r2` as seed 3407), late; 4B base and la; the 27B's three seeds as three pairs. Rejected:

| candidate | why not a seed pair here |
|---|---|
| `gemma4-12b-c1` against `gemma4-12b-c1-r2` | Not a seed pair: the same config and seed 3407, retrained under a new tag after `gemma4-12b-c1` diverged at step 54 (`training/distill/c1-20261118/README.md`). The diverged run was never scored. `c1-r2` is used as the control arm's seed-3407 run, against `c1-s42`. |
| `gemma4-12b-v3-branch-s3407` against `-branch-s42` (fbranch-20261108) | The configs differ only in seed, but no committed report holds the seed-42 branch's answers: see "fbranch" below. The seed-42 report most likely answered with `gemma4-12b-v3-s42`, so it appears only in the same-weights table, marked inferred. |
| `gemma4-12b-v3-q8` (int8 benchmark pass of v3) | No partner: `gemma4-12b-v3-s42` has no int8 benchmark pass. |
| MoE (`qwen36-35b-a3b-*`) | Every run trained at seed 3407. `e3-t02` and `e3-ep2-t02` vary the sampling seed at T=0.2, not the training seed. The MoE has no training-seed pair. |
| `qwen38-27b-modern` against `-modern-p4` (run 5 and 5b) | Same seed (3407); early-stopping patience changed. |
| epoch twins (`gemma4-12b-v2-ep2`, `qwen36-35b-a3b-e3-ep1`/`-ep2`, `-v2-ep2`) | Checkpoints of one run, not seeds. |
| merges (`favg`, `fties`, `fpolish`, fbranch's average) and `frestore` | Weight surgery on existing runs, not seeds. |
| fv3's repair reports (`report__repair_v3`, `report__repair_v2_s42`) | One run of each of two arms, so not a seed pair; and the repair run re-asks each task from the start. |
| arm-against-arm pairs (v2/v3, v3/c1, late/all, base/la) | Data or targets differ, so they are the studies' contrasts, not seed pairs. |

**fbranch.** `training/distill/fbranch-20261108/report__filter_s42.json.gz` was served under the same model name as fv3's v3 seed-42 report. Its first programs match fv3's v3 seed-42 run on 1,008 of 1,026 tasks and v3 seed 3407, the branches' trunk, on 135. The seed-3407 branch matches its trunk on 250 and v3 seed 42 on 130; v3's own two seeds match on 134. A one-epoch branch of v3 cannot answer like v3's other seed on nearly every task, so that pass most likely answered with `gemma4-12b-v3-s42` (a name collision in the scoring Mac's model store), not with the seed-42 branch. fbranch's scoring script is not committed, so this is not confirmed. If it holds, the fbranch README's seed-42 branch row, and its "64 to 58 for seed 42" against v3, describe v3_s42; its deciding reading compared the average with the seed-3407 branch and does not use that row. Not checked further here.

## 1. Fresh pools, first attempt

A is seed 3407 and B seed 42 in every row. Rows marked "again" re-read weights that an earlier row already read; they are readings of one seed pair, not more pairs.

| model | recipe | pool | session | tasks | A passed | B passed | A only | B only | discordant | same first program | A minus B, points [95%] | sign p | z |
|---|---|---|---|---:|---:|---:|---:|---:|---:|---:|---|---:|---:|
| 12B | v2 baseline | fv3, 1,026 | fv3 session: scoring Mac, int8, Ollama 0.40.13 | 1,026 | 838 | 863 | 69 | 94 | 163 (15.9%) | 103 | -2.44 [-4.87, +0.00] | 0.060 | -1.96 |
| 12B | v3 targeted | fv3, 1,026 | fv3 session: scoring Mac, int8, Ollama 0.40.13; seed 42's pass ran beside the others | 1,026 | 892 | 885 | 65 | 58 | 123 (12.0%) | 134 | +0.68 [-1.46, +2.83] | 0.589 | +0.63 |
| 12B | v3 targeted (same weights, again) | fv3, 1,026 | c1 session: scoring Mac, int8, Ollama 0.40.17 | 1,026 | 886 | 879 | 66 | 59 | 125 (12.2%) | 127 | +0.68 [-1.46, +2.83] | 0.592 | +0.63 |
| 12B | v3 targeted (same weights, again) | fv3, 1,026 | late session: scoring Mac, int8, Ollama 0.40.17 | 1,026 | 890 | 879 | 67 | 56 | 123 (12.0%) | 129 | +1.07 [-1.07, +3.22] | 0.367 | +0.99 |
| 12B | v3 targeted (same weights, again) | fv3, 1,026 | late preliminary session: the training host, bf16 vLLM, 16 requests at a time | 1,026 | 872 | 887 | 61 | 76 | 137 (13.4%) | 134 | -1.46 [-3.70, +0.78] | 0.232 | -1.28 |
| 12B | c1 control (seed 3407 is the retrain c1-r2) | fv3, 1,026 | c1 session: scoring Mac, int8, Ollama 0.40.17 | 1,026 | 866 | 870 | 71 | 75 | 146 (14.2%) | 123 | -0.39 [-2.73, +1.95] | 0.804 | -0.33 |
| 12B | v3 late layers only | fv3, 1,026 | late session: scoring Mac, int8, Ollama 0.40.17 | 1,026 | 857 | 874 | 55 | 72 | 127 (12.4%) | 145 | -1.66 [-3.80, +0.49] | 0.155 | -1.51 |
| 12B | v3 late layers only (same weights, again) | fv3, 1,026 | late preliminary session: the training host, bf16 vLLM, 16 requests at a time | 1,026 | 857 | 874 | 62 | 79 | 141 (13.7%) | 144 | -1.66 [-3.90, +0.58] | 0.178 | -1.43 |
| 12B | v2 baseline (same weights as on the 1,026) | f1 to f3, 1,776 | scoring Mac, int8: seed 3407 in the f1, f2 and f3 passes, seed 42 in one fs42 pass two days later under unrelated load; server version not recorded | 1,776 | 1,454 | 1,504 | 100 | 150 | 250 (14.1%) | 213 | -2.82 [-4.50, -1.13] | 0.002 | -3.16 |
| 4B | base targets | f1 to f3 + fv3, 2,802 | la session: scoring Mac, bf16, Ollama 0.40.17 | 2,802 | 2,077 | 2,050 | 261 | 234 | 495 (17.7%) | 419 | +0.96 [-0.57, +2.53] | 0.243 | +1.21 |
| 4B | base plus the linear-attention names | f1 to f3 + fv3, 2,802 | la session: scoring Mac, bf16, Ollama 0.40.17 | 2,802 | 2,069 | 2,100 | 238 | 269 | 507 (18.1%) | 417 | -1.11 [-2.68, +0.50] | 0.183 | -1.38 |

Sources for the sessions: `training/distill/fv3-20261105/README.md`, `training/distill/c1-20261118/README.md`, `training/training_runs/gemma4-12b-late/README.md`, `training/distill/fs42-20261105/README.md`, `training/training_runs/qwen35-4b-la/README.md`.

## 2. Benchmark main suites (73 tasks), first attempt and after repair

Per suite and over the four main suites. A and B are the seeds named in the pair column, in that order. No guide, T=0, one repeat, two repair rounds. How each pair was scored:

- 12B v2 baseline (3407, 42): driver scoring on the training host, 16-bit vLLM, each run after its training; reports created 2026-11-02 and 2026-11-04.
- 12B v3 targeted (3407, 42): driver scoring on the training host, 16-bit vLLM, each run after its training; reports created 2026-11-04 and 2026-11-04 to 2026-11-05.
- 12B v2 baseline (same weights, int8) (3407, 42): scoring Mac, int8 Ollama, two days apart; reports created 2026-11-03 and 2026-11-05.
- 4B base targets (3407, 42): driver scoring on the training host, 16-bit vLLM, each run after its training; reports created 2026-11-25 and 2026-11-25.
- 4B base plus the linear-attention names (3407, 42): driver scoring on the training host, 16-bit vLLM, each run after its training; reports created 2026-11-25 and 2026-11-25.
- 27B r7 (3407, 42): main suites on the training host (vLLM), held-out on the scoring Mac (Ollama); grader 2026-10-19-3; reports created 2026-10-19 and 2026-10-19.
- 27B r7 (3407, 2026): main suites on the training host (vLLM), held-out on the scoring Mac (Ollama); grader 2026-10-19-3; reports created 2026-10-19 and 2026-10-19.
- 27B r7 (42, 2026): main suites on the training host (vLLM), held-out on the scoring Mac (Ollama); grader 2026-10-19-3; reports created 2026-10-19 and 2026-10-19.

| model | pair (A, B) | suite | tasks | first: A | B | A only | B only | A minus B [95%] | after repair: A | B | A only | B only | A minus B [95%] |
|---|---|---|---:|---:|---:|---:|---:|---|---:|---:|---:|---:|---|
| 12B | v2 baseline: 3407, 42 | v2_pos | 35 | 33 | 32 | 2 | 1 | +2.86 [-5.71, +11.43] | 34 | 35 | 0 | 1 | -2.86 [-8.57, +0.00] |
| 12B | v2 baseline: 3407, 42 | hard_v2 | 14 | 13 | 13 | 0 | 0 | +0.00 [+0.00, +0.00] | 13 | 13 | 0 | 0 | +0.00 [+0.00, +0.00] |
| 12B | v2 baseline: 3407, 42 | hard_nontoon | 5 | 3 | 3 | 1 | 1 | +0.00 [-60.00, +60.00] | 4 | 4 | 1 | 1 | +0.00 [-60.00, +60.00] |
| 12B | v2 baseline: 3407, 42 | cs | 19 | 18 | 17 | 1 | 0 | +5.26 [+0.00, +15.79] | 18 | 19 | 0 | 1 | -5.26 [-15.79, +0.00] |
| 12B | v2 baseline: 3407, 42 | **main** | **73** | **67** | **65** | **4** | **2** | **+2.74 [-4.11, +9.59]** | **69** | **71** | **1** | **3** | **-2.74 [-8.22, +2.74]** |
| 12B | v3 targeted: 3407, 42 | v2_pos | 35 | 33 | 32 | 2 | 1 | +2.86 [-5.71, +11.43] | 34 | 34 | 1 | 1 | +0.00 [-8.57, +8.57] |
| 12B | v3 targeted: 3407, 42 | hard_v2 | 14 | 13 | 13 | 0 | 0 | +0.00 [+0.00, +0.00] | 14 | 14 | 0 | 0 | +0.00 [+0.00, +0.00] |
| 12B | v3 targeted: 3407, 42 | hard_nontoon | 5 | 0 | 2 | 0 | 2 | -40.00 [-80.00, +0.00] | 3 | 3 | 1 | 1 | +0.00 [-60.00, +60.00] |
| 12B | v3 targeted: 3407, 42 | cs | 19 | 19 | 18 | 1 | 0 | +5.26 [+0.00, +15.79] | 19 | 18 | 1 | 0 | +5.26 [+0.00, +15.79] |
| 12B | v3 targeted: 3407, 42 | **main** | **73** | **65** | **65** | **3** | **3** | **+0.00 [-6.85, +6.85]** | **70** | **69** | **3** | **2** | **+1.37 [-4.11, +6.85]** |
| 12B | v2 baseline (same weights, int8): 3407, 42 | v2_pos | 35 | 33 | 32 | 2 | 1 | +2.86 [-5.71, +11.43] | 34 | 35 | 0 | 1 | -2.86 [-8.57, +0.00] |
| 12B | v2 baseline (same weights, int8): 3407, 42 | hard_v2 | 14 | 12 | 13 | 1 | 2 | -7.14 [-28.57, +14.29] | 14 | 14 | 0 | 0 | +0.00 [+0.00, +0.00] |
| 12B | v2 baseline (same weights, int8): 3407, 42 | hard_nontoon | 5 | 2 | 3 | 0 | 1 | -20.00 [-60.00, +0.00] | 4 | 4 | 1 | 1 | +0.00 [-60.00, +60.00] |
| 12B | v2 baseline (same weights, int8): 3407, 42 | cs | 19 | 18 | 17 | 1 | 0 | +5.26 [+0.00, +15.79] | 18 | 19 | 0 | 1 | -5.26 [-15.79, +0.00] |
| 12B | v2 baseline (same weights, int8): 3407, 42 | **main** | **73** | **65** | **65** | **4** | **4** | **+0.00 [-8.22, +8.22]** | **70** | **72** | **1** | **3** | **-2.74 [-8.22, +2.74]** |
| 4B | base targets: 3407, 42 | v2_pos | 35 | 33 | 34 | 0 | 1 | -2.86 [-8.57, +0.00] | 34 | 34 | 0 | 0 | +0.00 [+0.00, +0.00] |
| 4B | base targets: 3407, 42 | hard_v2 | 14 | 11 | 11 | 0 | 0 | +0.00 [+0.00, +0.00] | 11 | 12 | 0 | 1 | -7.14 [-21.43, +0.00] |
| 4B | base targets: 3407, 42 | hard_nontoon | 5 | 2 | 1 | 2 | 1 | +20.00 [-40.00, +80.00] | 2 | 1 | 2 | 1 | +20.00 [-40.00, +80.00] |
| 4B | base targets: 3407, 42 | cs | 19 | 15 | 15 | 0 | 0 | +0.00 [+0.00, +0.00] | 16 | 15 | 1 | 0 | +5.26 [+0.00, +15.79] |
| 4B | base targets: 3407, 42 | **main** | **73** | **61** | **61** | **2** | **2** | **+0.00 [-5.48, +5.48]** | **63** | **62** | **3** | **2** | **+1.37 [-4.11, +6.85]** |
| 4B | base plus the linear-attention names: 3407, 42 | v2_pos | 35 | 35 | 33 | 2 | 0 | +5.71 [+0.00, +14.29] | 35 | 34 | 1 | 0 | +2.86 [+0.00, +8.57] |
| 4B | base plus the linear-attention names: 3407, 42 | hard_v2 | 14 | 10 | 12 | 0 | 2 | -14.29 [-35.71, +0.00] | 11 | 13 | 0 | 2 | -14.29 [-35.71, +0.00] |
| 4B | base plus the linear-attention names: 3407, 42 | hard_nontoon | 5 | 2 | 2 | 1 | 1 | +0.00 [-60.00, +60.00] | 2 | 3 | 0 | 1 | -20.00 [-60.00, +0.00] |
| 4B | base plus the linear-attention names: 3407, 42 | cs | 19 | 17 | 16 | 1 | 0 | +5.26 [+0.00, +15.79] | 17 | 16 | 1 | 0 | +5.26 [+0.00, +15.79] |
| 4B | base plus the linear-attention names: 3407, 42 | **main** | **73** | **64** | **63** | **4** | **3** | **+1.37 [-5.48, +8.22]** | **65** | **66** | **2** | **3** | **-1.37 [-6.85, +4.11]** |
| 27B | r7: 3407, 42 | v2_pos | 35 | 33 | 33 | 0 | 0 | +0.00 [+0.00, +0.00] | 35 | 35 | 0 | 0 | +0.00 [+0.00, +0.00] |
| 27B | r7: 3407, 42 | hard_v2 | 14 | 13 | 14 | 0 | 1 | -7.14 [-21.43, +0.00] | 14 | 14 | 0 | 0 | +0.00 [+0.00, +0.00] |
| 27B | r7: 3407, 42 | hard_nontoon | 5 | 4 | 4 | 0 | 0 | +0.00 [+0.00, +0.00] | 5 | 5 | 0 | 0 | +0.00 [+0.00, +0.00] |
| 27B | r7: 3407, 42 | cs | 19 | 18 | 18 | 0 | 0 | +0.00 [+0.00, +0.00] | 19 | 18 | 1 | 0 | +5.26 [+0.00, +15.79] |
| 27B | r7: 3407, 42 | **main** | **73** | **68** | **69** | **0** | **1** | **-1.37 [-4.11, +0.00]** | **73** | **72** | **1** | **0** | **+1.37 [+0.00, +4.11]** |
| 27B | r7: 3407, 2026 | v2_pos | 35 | 33 | 32 | 1 | 0 | +2.86 [+0.00, +8.57] | 35 | 35 | 0 | 0 | +0.00 [+0.00, +0.00] |
| 27B | r7: 3407, 2026 | hard_v2 | 14 | 13 | 13 | 0 | 0 | +0.00 [+0.00, +0.00] | 14 | 14 | 0 | 0 | +0.00 [+0.00, +0.00] |
| 27B | r7: 3407, 2026 | hard_nontoon | 5 | 4 | 5 | 0 | 1 | -20.00 [-60.00, +0.00] | 5 | 5 | 0 | 0 | +0.00 [+0.00, +0.00] |
| 27B | r7: 3407, 2026 | cs | 19 | 18 | 18 | 1 | 1 | +0.00 [-15.79, +15.79] | 19 | 19 | 0 | 0 | +0.00 [+0.00, +0.00] |
| 27B | r7: 3407, 2026 | **main** | **73** | **68** | **68** | **2** | **2** | **+0.00 [-5.48, +5.48]** | **73** | **73** | **0** | **0** | **+0.00 [+0.00, +0.00]** |
| 27B | r7: 42, 2026 | v2_pos | 35 | 33 | 32 | 1 | 0 | +2.86 [+0.00, +8.57] | 35 | 35 | 0 | 0 | +0.00 [+0.00, +0.00] |
| 27B | r7: 42, 2026 | hard_v2 | 14 | 14 | 13 | 1 | 0 | +7.14 [+0.00, +21.43] | 14 | 14 | 0 | 0 | +0.00 [+0.00, +0.00] |
| 27B | r7: 42, 2026 | hard_nontoon | 5 | 4 | 5 | 0 | 1 | -20.00 [-60.00, +0.00] | 5 | 5 | 0 | 0 | +0.00 [+0.00, +0.00] |
| 27B | r7: 42, 2026 | cs | 19 | 18 | 18 | 1 | 1 | +0.00 [-15.79, +15.79] | 18 | 19 | 0 | 1 | -5.26 [-15.79, +0.00] |
| 27B | r7: 42, 2026 | **main** | **73** | **69** | **68** | **3** | **2** | **+1.37 [-4.11, +6.85]** | **72** | **73** | **0** | **1** | **-1.37 [-4.11, +0.00]** |

Sources: `training/training_runs/gemma4-12b-v3/RESULTS.md`, `training/training_runs/gemma4-12b-v2-s42-q8/RESULTS.md`, `training/training_runs/qwen35-4b-la/README.md`, `training/training_runs/qwen38-27b-r7/RESULTS.md`.

## 3. Benchmark held-out suites (53 tasks): totals only

Pass / fail per suite and seed, first attempt and after repair. No discordance, interval or program comparison is computed for these suites.

| model | pair (A, B) | suite | tasks | A first | A after repair | B first | B after repair |
|---|---|---|---:|---|---|---|---|
| 12B | v2 baseline: 3407, 42 | frontier | 15 | 10 / 5 | 13 / 2 | 10 / 5 | 14 / 1 |
| 12B | v2 baseline: 3407, 42 | frontier_algo | 14 | 8 / 6 | 10 / 4 | 10 / 4 | 14 / 0 |
| 12B | v2 baseline: 3407, 42 | frontier_spec | 12 | 6 / 6 | 6 / 6 | 7 / 5 | 9 / 3 |
| 12B | v2 baseline: 3407, 42 | sealed_toon | 12 | 6 / 6 | 7 / 5 | 4 / 8 | 8 / 4 |
| 12B | v2 baseline: 3407, 42 | **held-out** | **53** | **30 / 23** | **36 / 17** | **31 / 22** | **45 / 8** |
| 12B | v3 targeted: 3407, 42 | frontier | 15 | 10 / 5 | 12 / 3 | 11 / 4 | 13 / 2 |
| 12B | v3 targeted: 3407, 42 | frontier_algo | 14 | 11 / 3 | 11 / 3 | 12 / 2 | 14 / 0 |
| 12B | v3 targeted: 3407, 42 | frontier_spec | 12 | 8 / 4 | 9 / 3 | 7 / 5 | 9 / 3 |
| 12B | v3 targeted: 3407, 42 | sealed_toon | 12 | 4 / 8 | 5 / 7 | 4 / 8 | 4 / 8 |
| 12B | v3 targeted: 3407, 42 | **held-out** | **53** | **33 / 20** | **37 / 16** | **34 / 19** | **40 / 13** |
| 12B | v2 baseline (same weights, int8): 3407, 42 | frontier | 15 | 10 / 5 | 13 / 2 | 10 / 5 | 13 / 2 |
| 12B | v2 baseline (same weights, int8): 3407, 42 | frontier_algo | 14 | 9 / 5 | 11 / 3 | 11 / 3 | 14 / 0 |
| 12B | v2 baseline (same weights, int8): 3407, 42 | frontier_spec | 12 | 5 / 7 | 6 / 6 | 7 / 5 | 10 / 2 |
| 12B | v2 baseline (same weights, int8): 3407, 42 | sealed_toon | 12 | 4 / 8 | 6 / 6 | 3 / 9 | 5 / 7 |
| 12B | v2 baseline (same weights, int8): 3407, 42 | **held-out** | **53** | **28 / 25** | **36 / 17** | **31 / 22** | **42 / 11** |
| 4B | base targets: 3407, 42 | frontier | 15 | 10 / 5 | 10 / 5 | 11 / 4 | 12 / 3 |
| 4B | base targets: 3407, 42 | frontier_algo | 14 | 4 / 10 | 4 / 10 | 3 / 11 | 5 / 9 |
| 4B | base targets: 3407, 42 | frontier_spec | 12 | 5 / 7 | 5 / 7 | 3 / 9 | 3 / 9 |
| 4B | base targets: 3407, 42 | sealed_toon | 12 | 0 / 12 | 0 / 12 | 1 / 11 | 1 / 11 |
| 4B | base targets: 3407, 42 | **held-out** | **53** | **19 / 34** | **19 / 34** | **18 / 35** | **21 / 32** |
| 4B | base plus the linear-attention names: 3407, 42 | frontier | 15 | 10 / 5 | 13 / 2 | 9 / 6 | 11 / 4 |
| 4B | base plus the linear-attention names: 3407, 42 | frontier_algo | 14 | 4 / 10 | 5 / 9 | 3 / 11 | 5 / 9 |
| 4B | base plus the linear-attention names: 3407, 42 | frontier_spec | 12 | 3 / 9 | 5 / 7 | 3 / 9 | 3 / 9 |
| 4B | base plus the linear-attention names: 3407, 42 | sealed_toon | 12 | 2 / 10 | 2 / 10 | 1 / 11 | 1 / 11 |
| 4B | base plus the linear-attention names: 3407, 42 | **held-out** | **53** | **19 / 34** | **25 / 28** | **16 / 37** | **20 / 33** |
| 27B | r7: 3407, 42 | frontier | 15 | 10 / 5 | 13 / 2 | 9 / 6 | 12 / 3 |
| 27B | r7: 3407, 42 | frontier_algo | 14 | 10 / 4 | 13 / 1 | 11 / 3 | 13 / 1 |
| 27B | r7: 3407, 42 | frontier_spec | 12 | 12 / 0 | 12 / 0 | 11 / 1 | 11 / 1 |
| 27B | r7: 3407, 42 | sealed_toon | 12 | 7 / 5 | 7 / 5 | 9 / 3 | 11 / 1 |
| 27B | r7: 3407, 42 | **held-out** | **53** | **39 / 14** | **45 / 8** | **40 / 13** | **47 / 6** |
| 27B | r7: 3407, 2026 | frontier | 15 | 10 / 5 | 13 / 2 | 12 / 3 | 12 / 3 |
| 27B | r7: 3407, 2026 | frontier_algo | 14 | 10 / 4 | 13 / 1 | 12 / 2 | 14 / 0 |
| 27B | r7: 3407, 2026 | frontier_spec | 12 | 12 / 0 | 12 / 0 | 11 / 1 | 12 / 0 |
| 27B | r7: 3407, 2026 | sealed_toon | 12 | 7 / 5 | 7 / 5 | 5 / 7 | 9 / 3 |
| 27B | r7: 3407, 2026 | **held-out** | **53** | **39 / 14** | **45 / 8** | **40 / 13** | **47 / 6** |
| 27B | r7: 42, 2026 | frontier | 15 | 9 / 6 | 12 / 3 | 12 / 3 | 12 / 3 |
| 27B | r7: 42, 2026 | frontier_algo | 14 | 11 / 3 | 13 / 1 | 12 / 2 | 14 / 0 |
| 27B | r7: 42, 2026 | frontier_spec | 12 | 11 / 1 | 11 / 1 | 11 / 1 | 12 / 0 |
| 27B | r7: 42, 2026 | sealed_toon | 12 | 9 / 3 | 11 / 1 | 5 / 7 | 9 / 3 |
| 27B | r7: 42, 2026 | **held-out** | **53** | **40 / 13** | **47 / 6** | **40 / 13** | **47 / 6** |

## 4. For scale: one set of weights read twice (not seed pairs)

The 1,026 fv3 tasks, first attempt. This is what a second pass of the same weights moves, with the server, precision or batching that changed between the two passes; R3 asks for it beside the seed figures.

| weights | pass A | pass B | tasks | A passed | B passed | A only | B only | same pass or fail | same first program |
|---|---|---|---:|---:|---:|---:|---:|---:|---:|
| v3, seed 3407 | fv3 | c1 session | 1,026 | 892 | 886 | 9 | 3 | 1,014 | 904 |
| v3, seed 3407 | c1 session | late Mac | 1,026 | 886 | 890 | 4 | 8 | 1,014 | 940 |
| v3, seed 3407 | late Mac | late host | 1,026 | 890 | 872 | 31 | 13 | 982 | 645 |
| v3, seed 42 | fv3 | c1 session | 1,026 | 885 | 879 | 21 | 15 | 990 | 768 |
| v3, seed 42 | c1 session | late Mac | 1,026 | 879 | 879 | 0 | 0 | 1,026 | 1,026 |
| v3, seed 42 | late Mac | late host | 1,026 | 879 | 887 | 20 | 28 | 978 | 625 |
| v3, seed 42 (inferred) | fv3 | fbranch "s42" | 1,026 | 885 | 886 | 1 | 2 | 1,023 | 1,008 |
| late, seed 3407 | late Mac | late host | 1,026 | 857 | 857 | 35 | 35 | 956 | 580 |
| late, seed 42 | late Mac | late host | 1,026 | 874 | 874 | 28 | 28 | 970 | 577 |

"fv3" is Ollama 0.40.13 on the scoring Mac; "c1 session" and "late Mac" are 0.40.17 there; "late host" is bf16 under vLLM on the training host. The inferred row rests on the fbranch evidence above.

## 5. Pooled, per model size

One reading per distinct pair of weights (the rows not marked "again"; for v3 on the 1,026, the fv3 session's). For each pair: D = A minus B; the reshuffle SD sqrt(A only + B only) / n is the spread D would have if a seed only reshuffled which tasks pass, with no run-level shift. Mean z^2 near 1 fits that; well above 1 means the seed also moves a run's total. The run-level SD is a crude method-of-moments figure, sqrt(max(0, mean(D^2 - reshuffle^2) / 2)), the spread of one run's total about its recipe's beyond reshuffling, from k pairs and with no interval. p is P(chi-square with k degrees of freedom >= sum z^2), the chance of totals this far apart if seeds only reshuffled tasks; it assumes independent pairs, which the 27B's are not.

| model | measure | pairs (k) | tasks per pair | discordant, mean | mean abs(D), points | RMS D, points | RMS reshuffle SD, points | mean z^2 | p | run-level SD (crude), points |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 12B | fv3 1,026, first attempt | 4 | 1,026 | 13.6% | 1.29 | 1.52 | 1.15 | 1.65 | 0.158 | 0.71 |
| 12B | f1 to f3 1,776, first attempt | 1 | 1,776 | 14.1% | 2.82 | 2.82 | 0.89 | 10.00 | 0.002 | 1.89 |
| 4B | 2,802, first attempt | 2 | 2,802 | 17.9% | 1.03 | 1.04 | 0.80 | 1.68 | 0.186 | 0.47 |
| 12B | benchmark main 73, first attempt | 2 | 73 | 8.2% | 1.37 | 1.94 | 3.36 | 0.33 | 0.717 | 0.00 |
| 4B | benchmark main 73, first attempt | 2 | 73 | 7.5% | 0.68 | 0.97 | 3.21 | 0.07 | 0.931 | 0.00 |
| 27B | benchmark main 73, first attempt (three pairs from three runs, not independent) | 3 | 73 | 4.6% | 0.91 | 1.12 | 2.50 | 0.40 | 0.753 | 0.00 |

The 12B's v2 pair is in both the 1,026 and the 1,776 lines (one pair of weights on two pools).

## Checks

- 12B v2 baseline, fv3 session: 1,026 tasks shared, 0 dropped as unmeasured; prompts identical on 1,026; reports created 2026-11-06 (seed 3407) and 2026-11-06 (seed 42).
- 12B v3 targeted, fv3 session: 1,026 tasks shared, 0 dropped as unmeasured; prompts identical on 1,026; reports created 2026-11-06 (seed 3407) and 2026-11-06 (seed 42).
- 12B v3 targeted (same weights, again), c1 session: 1,026 tasks shared, 0 dropped as unmeasured; prompts identical on 1,026; reports created 2026-11-25 (seed 3407) and 2026-11-26 (seed 42).
- 12B v3 targeted (same weights, again), late session: 1,026 tasks shared, 0 dropped as unmeasured; prompts identical on 1,026; reports created 2026-11-27 (seed 3407) and 2026-11-27 (seed 42).
- 12B v3 targeted (same weights, again), late preliminary session: 1,026 tasks shared, 0 dropped as unmeasured; prompts identical on 1,026; reports created 2026-11-26 (seed 3407) and 2026-11-26 (seed 42).
- 12B c1 control (seed 3407 is the retrain c1-r2), c1 session: 1,026 tasks shared, 0 dropped as unmeasured; prompts identical on 1,026; reports created 2026-11-26 (seed 3407) and 2026-11-25 (seed 42).
- 12B v3 late layers only, late session: 1,026 tasks shared, 0 dropped as unmeasured; prompts identical on 1,026; reports created 2026-11-27 (seed 3407) and 2026-11-27 (seed 42).
- 12B v3 late layers only (same weights, again), late preliminary session: 1,026 tasks shared, 0 dropped as unmeasured; prompts identical on 1,026; reports created 2026-11-26 (seed 3407) and 2026-11-26 (seed 42).
- 12B v2 baseline (same weights as on the 1,026), scoring Mac, int8: 1,776 tasks shared, 0 dropped as unmeasured; prompts identical on 1,776; reports created 2026-11-03 (seed 3407) and 2026-11-05 (seed 42).
- 4B base targets, la session: 2,802 tasks shared, 0 dropped as unmeasured; prompts identical on 2,802; reports created 2026-11-26 (seed 3407) and 2026-11-27 (seed 42).
- 4B base plus the linear-attention names, la session: 2,802 tasks shared, 0 dropped as unmeasured; prompts identical on 2,802; reports created 2026-11-26 (seed 3407) and 2026-11-26 (seed 42).
- benchmark 12B v2 baseline (3407, 42): main suites' prompts identical on 73 of 73.
- benchmark 12B v3 targeted (3407, 42): main suites' prompts identical on 73 of 73.
- benchmark 12B v2 baseline (same weights, int8) (3407, 42): main suites' prompts identical on 73 of 73.
- benchmark 4B base targets (3407, 42): main suites' prompts identical on 73 of 73.
- benchmark 4B base plus the linear-attention names (3407, 42): main suites' prompts identical on 73 of 73.
- benchmark 27B r7 (3407, 42): main suites' prompts identical on 73 of 73.
- benchmark 27B r7 (3407, 2026): main suites' prompts identical on 73 of 73.
- benchmark 27B r7 (42, 2026): main suites' prompts identical on 73 of 73.
- Pass definition: over the 34,177 non-held-out first attempts read, this pass and `aether_doc_bench.classify_attempt(...) == "pass"` (exact stdout only) disagree on 0.
- 130 report files read; most attempts per task: 1 in the fresh-pool reports, 3 in the benchmark reports.

## What each pair can and cannot show

- **One run per seed, two seeds per recipe** (three for the 27B). Each row compares two sets of weights. The interval resamples tasks, so it does not bound the recipe's seed spread; the pooled run-level SD is the only between-seed figure here and rests on two to four pairs per size.
- **The same weights, read again, are not new pairs.** v3's seeds are read four times on the 1,026 (fv3, c1, late Mac, late host) and the late seeds twice; table 4 shows how far a re-read moves on its own, which is part of every seed row's discordance too.
- **12B, fv3 1,026:** v2 and v3 were read on Ollama 0.40.13 (fv3; seed 42's v3 pass ran beside the others), c1 and late on 0.40.17, all at int8 on the scoring Mac with the 1.0 grader. Seed 3407 of c1 is the retrain `c1-r2`. The pool is the one on which v3 was chosen for publishing and on which v3's recipe read its gain.
- **12B, 1,776:** one pair (v2), two passes two days apart with the server version unrecorded, the second under unrelated load. It is the only 12B pair on a second pool.
- **4B, 2,802:** both pairs in one session on one server version at bf16; the la arm adds LoRA targets, so the two pairs are two recipes. These are the only 4B seed pairs, and R2's base runs are R3's first two seeds.
- **Benchmark main suites:** 73 tasks, each run scored when its training finished (separate sessions on the training host for the 12B and 4B; the 27B's main suites on the training host and held-out on the scoring Mac, graded on 2026-10-19-3). The 12B benchmark rows are 16-bit apart from the int8 re-read of v2, while the 1,026-task rows are int8. With 5 to 35 tasks a suite, per-suite intervals span tens of points, and on 73 tasks the reshuffle spread (table 5) is larger than any total gap these pairs show, so the benchmark cannot see a run-level seed shift of the size the fresh pools suggest.
- **27B:** three seeds (3407, 42, 2026) make three pairs that share runs. The seed also draws the 60-record stopping split, so the three runs stopped at different epochs (`training/training_runs/qwen38-27b-r7/RESULTS.md`): part of that seed effect acts through early stopping, which later recipes do not use.
- **"Only the seed" may include data.** Every recipe here holds 60 records out of training for eval loss (`train.eval_cases`). The la README says the same seed holds out the same 60 records, and the v3 RESULTS page says whether they differ by seed was not checked; if the seed draws them, two seeds also train on slightly different data, and that is part of every seed gap here.
- **Held-out suites** give totals only, so their seed effect cannot be split into reshuffling and shift here.
- **Not covered:** the MoE (no seed pair), Python lanes (I1's tabulation), guided boards (B3), and any difference after repair on the fresh pools (none has repair rounds for both seeds).
