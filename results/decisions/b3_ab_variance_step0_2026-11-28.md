# B3 step 0: task-by-arm variance in the archived A/Bs (2026-11-28)

**Item:** roadmap B3, *The local panel and its noise floor*: does a local A/A show discordance low enough that fewer than fifteen repeats resolve 3 points, and how long is one repeat? Step 0 (roadmap step 4) tabulates task-by-arm variance in the archived A/Bs.

**Reported, not deciding (roadmap step 4, class C).** Nothing here changes a repeat count, a margin or a reading rule; Q15's fifteen repeats stand until B3 itself reports.

Produced by (from the repo root):

```sh
python3 results/decisions/b3_ab_variance_step0.py > results/decisions/b3_ab_variance_step0_2026-11-28.md
```

The script opens the packed reports, classifies each case's first attempt with the harness's own `first_attempt_of` and `classify_attempt` (`tools/aether_doc_bench.py`) and counts. It compiles, runs and fetches nothing and resamples nothing, so it is deterministic. Only counts and rates are printed: no task id, program source, stderr or prompt. Held-out suites (`SEALED_MANIFESTS` in `tools/aether_specialization_corpus_policy.py`, by `tasks_file` basename; a report naming no tasks file counts as held out) contribute per-suite pass and fail totals only.

## Inputs

| directory (unit reports read, not recursive) | reports |
|---|---:|
| `bench/results/b0_20261007/B0/` | 44 |
| `bench/results/b0_20261007/B1/` | 1 |
| `bench/results/b0_20261007/B1/infra_pending/` | 1 |
| `bench/results/b0_devstral_mlx4bit_20261011/B0/` | 12 |
| `bench/results/b0_devstral_mlx4bit_20261011/B1/` | 3 |
| `bench/results/b0_devstral_mlx4bit_20261011/P0/` | 6 |
| `bench/results/b0_openrouter_20261010/B0/` | 48 |
| `bench/results/b0_openrouter_20261010/B0-small/` | 12 |
| `bench/results/b0_openrouter_20261010/B1/` | 9 |
| `bench/results/b0_openrouter_20261010/P0/` | 18 |
| `bench/results/card_ab_20261119/` | 3 |
| `bench/results/g1_ab_20261013/` | 10 |
| `bench/results/local_tiers_20260811/` | 1 |
| `bench/results/small_ab_20261026/` | 12 |
| `bench/results/small_ab_hostcut_20261026/` | 12 |

What was used and what was not:

| source | use | why |
|---|---|---|
| `bench/results/g1_ab_20261013` | used | interleaved A/B, 2 hosted models, 1 repeat: between-arm only |
| `bench/results/small_ab_20261026` | used | interleaved A/B, 1 hosted model, 3 repeats |
| `bench/results/small_ab_hostcut_20261026` | used | interleaved A/B, 3 repeats; its current arm repeats board 1's on the same seeds: the one same-seed A/A |
| `bench/results/card_ab_20261119` | used | the only local guide A/B with one guide per arm; 1 repeat |
| `bench/results/b0_openrouter_20261010` | used, in part | B1 (medium and card interleaved, 3 models x 3 repeats); B0 against B0-small and B0 against P0 as cross-board pairs (same frozen tasks, seeds 42 + r, compiler); every 3-repeat arm for its floor, S0 included. BP (Python lane) left to I1's step 0. Hosted Bonsai's B0 read for its floor only |
| `bench/results/b0_20261007` | used, in part | local 3-repeat B0 arms (Bonsai, prism-coder-7b, devstral Q8_0 with one unit missing) for their floor; local B1 (2 models, 1 repeat) as an A/B; one-repeat B0 rows (two qwen models, one qwen3.5-9b unit), B0-full (cloud, 1 repeat, unseeded) and P0 (1 repeat, one arm) give no pair and were not used |
| `bench/results/b0_devstral_mlx4bit_20261011` | used | the companion local set b0_20261007's README points to: B1 interleaved at 3 repeats, B0 against P0, and the Q8_0 against 4-bit weights contrast with b0_20261007 |
| `bench/results/local_tiers_20260811` | totals only | its one archived report is a held-out frontier suite (SEALED_MANIFESTS): per-suite totals, no discordance; the repeated spec pass its README mentions is not archived |
| `bench/results/replays_20261012` | not used | replays recompile stored programs under a new compiler: no new samples, so no sampling noise to read |
| on-device boards (`bench/results/afm3_20261008` and its follow-up of 2026-10-11) | not read | outside this brief; an on-device model, not a candidate panel model |
| local repeat figures under training/ (roadmap item 2) | not read | fine-tune scoring repeats belong to R3's and I8's step 0 |

Definitions. A *case* is one task answered once by one destination under one arm at one repeat; only its first attempt is read. *Unmeasured*: the first attempt is `infra_failed` or `not_sent`; such a case leaves every pair it is in. *No program*: a measured first attempt whose source is empty (the model used its budget without returning a program); it counts as a failure. *Pass among programs* is the pass share of first attempts that held a program: descriptive only, as B3 says. Repeat r runs at seed 42 + r, so two repeats of one arm differ in seed (the sampling-noise A/A); the same-seed rerun is the only pair with equal seeds (the server-nondeterminism A/A). Destination ids are the archived aliases; `or-` ones are hosted.

## 1. Arms: first-attempt pass and no-program shares

Over the tasks every arm of the comparison answered (a cross-board pair keeps only the shared suites).

| comparison | serving | destination | arm | tasks | repeats | measured | unmeasured | first-attempt pass | no program | pass among programs (descriptive) |
|---|---|---|---|---:|---:|---:|---:|---:|---:|---:|
| g1_ab | hosted | or-qwen36-27b | current | 97 | 1 | 97 | 0 | 86 (88.7%) | 0 (0.0%) | 86/97 (88.7%) |
| g1_ab | hosted | or-qwen36-27b | G1 draft | 97 | 1 | 97 | 0 | 92 (94.8%) | 0 (0.0%) | 92/97 (94.8%) |
| g1_ab | hosted | or-qwen36-35b-a3b | current | 97 | 1 | 97 | 0 | 85 (87.6%) | 0 (0.0%) | 85/97 (87.6%) |
| g1_ab | hosted | or-qwen36-35b-a3b | G1 draft | 97 | 1 | 97 | 0 | 88 (90.7%) | 1 (1.0%) | 88/96 (91.7%) |
| small_dense | hosted | or-qwen35-9b | current | 73 | 3 | 219 | 0 | 153 (69.9%) | 35 (16.0%) | 153/184 (83.2%) |
| small_dense | hosted | or-qwen35-9b | dense | 73 | 3 | 219 | 0 | 78 (35.6%) | 117 (53.4%) | 78/102 (76.5%) |
| small_hostcut | hosted | or-qwen35-9b | current | 73 | 3 | 219 | 0 | 151 (68.9%) | 44 (20.1%) | 151/175 (86.3%) |
| small_hostcut | hosted | or-qwen35-9b | cut | 73 | 3 | 219 | 0 | 146 (66.7%) | 43 (19.6%) | 146/176 (83.0%) |
| card_ab | local | local-qwen35-9b-mlx8 | old card | 78 | 1 | 78 | 0 | 35 (44.9%) | 31 (39.7%) | 35/47 (74.5%) |
| card_ab | local | local-qwen35-9b-mlx8 | new card | 78 | 1 | 78 | 0 | 33 (42.3%) | 29 (37.2%) | 33/49 (67.3%) |
| b1_hosted | hosted | or-qwen35-9b | medium | 24 | 3 | 72 | 0 | 31 (43.1%) | 14 (19.4%) | 31/58 (53.4%) |
| b1_hosted | hosted | or-qwen35-9b | card | 24 | 3 | 72 | 0 | 8 (11.1%) | 55 (76.4%) | 8/17 (47.1%) |
| b1_hosted | hosted | or-qwen36-27b | medium | 24 | 3 | 72 | 0 | 38 (52.8%) | 0 (0.0%) | 38/72 (52.8%) |
| b1_hosted | hosted | or-qwen36-27b | card | 24 | 3 | 72 | 0 | 31 (43.1%) | 0 (0.0%) | 31/72 (43.1%) |
| b1_hosted | hosted | or-qwen36-35b-a3b | medium | 24 | 3 | 72 | 0 | 38 (52.8%) | 0 (0.0%) | 38/72 (52.8%) |
| b1_hosted | hosted | or-qwen36-35b-a3b | card | 24 | 3 | 72 | 0 | 30 (41.7%) | 0 (0.0%) | 30/72 (41.7%) |
| b1_devstral4 | local | mid-devstral-small-2 | medium | 24 | 3 | 72 | 0 | 31 (43.1%) | 0 (0.0%) | 31/72 (43.1%) |
| b1_devstral4 | local | mid-devstral-small-2 | card | 24 | 3 | 72 | 0 | 9 (12.5%) | 0 (0.0%) | 9/72 (12.5%) |
| b1_local | local | low-prism-coder-7b | medium | 24 | 1 | 24 | 0 | 1 (4.2%) | 0 (0.0%) | 1/24 (4.2%) |
| b1_local | local | low-prism-coder-7b | card | 24 | 1 | 24 | 0 | 0 (0.0%) | 0 (0.0%) | 0/24 (0.0%) |
| b1_local | local | mid-bonsai2-27b-ternary | medium | 24 | 1 | 24 | 0 | 14 (58.3%) | 1 (4.2%) | 14/23 (60.9%) |
| b1_local | local | mid-bonsai2-27b-ternary | card | 24 | 1 | 24 | 0 | 11 (45.8%) | 0 (0.0%) | 11/24 (45.8%) |
| b0_small | hosted | or-qwen35-9b | medium | 73 | 3 | 219 | 0 | 136 (62.1%) | 33 (15.1%) | 136/186 (73.1%) |
| b0_small | hosted | or-qwen35-9b | small | 73 | 3 | 219 | 0 | 135 (61.6%) | 57 (26.0%) | 135/162 (83.3%) |
| b0_p0_hosted | hosted | or-qwen35-9b | medium | 54 | 3 | 162 | 0 | 118 (72.8%) | 19 (11.7%) | 118/143 (82.5%) |
| b0_p0_hosted | hosted | or-qwen35-9b | card | 54 | 3 | 162 | 0 | 37 (22.8%) | 109 (67.3%) | 37/53 (69.8%) |
| b0_p0_hosted | hosted | or-qwen36-27b | medium | 54 | 3 | 162 | 0 | 160 (98.8%) | 0 (0.0%) | 160/162 (98.8%) |
| b0_p0_hosted | hosted | or-qwen36-27b | card | 54 | 3 | 162 | 0 | 131 (80.9%) | 0 (0.0%) | 131/162 (80.9%) |
| b0_p0_hosted | hosted | or-qwen36-35b-a3b | medium | 54 | 3 | 162 | 0 | 157 (96.9%) | 0 (0.0%) | 157/162 (96.9%) |
| b0_p0_hosted | hosted | or-qwen36-35b-a3b | card | 54 | 3 | 162 | 0 | 121 (74.7%) | 3 (1.9%) | 121/159 (76.1%) |
| b0_p0_devstral4 | local | mid-devstral-small-2 | medium | 54 | 3 | 162 | 0 | 122 (75.3%) | 0 (0.0%) | 122/162 (75.3%) |
| b0_p0_devstral4 | local | mid-devstral-small-2 | card | 54 | 3 | 162 | 0 | 79 (48.8%) | 0 (0.0%) | 79/162 (48.8%) |
| devstral_weights | local | mid-devstral-small-2 | Q8_0 | 73 | 3 | 184 | 0 | 106 (57.6%) | 0 (0.0%) | 106/184 (57.6%) |
| devstral_weights | local | mid-devstral-small-2 | 4-bit | 73 | 3 | 219 | 0 | 138 (63.0%) | 0 (0.0%) | 138/219 (63.0%) |
| same_seed | hosted | or-qwen35-9b | board 1 | 73 | 3 | 219 | 0 | 153 (69.9%) | 35 (16.0%) | 153/184 (83.2%) |
| same_seed | hosted | or-qwen35-9b | board 2 | 73 | 3 | 219 | 0 | 151 (68.9%) | 44 (20.1%) | 151/175 (86.3%) |

Comparisons: `g1_ab` = interleaved A/B in `g1_ab_20261013`, medium guide 2026-09-05-1 against the G1 draft; `small_dense` = interleaved A/B in `small_ab_20261026`, small guide 2026-10-26-1 against the dense rewrite; `small_hostcut` = interleaved A/B in `small_ab_hostcut_20261026`, small guide 2026-10-26-1 against the host-section cut; `card_ab` = interleaved A/B in `card_ab_20261119`, card 2026-10-20-2 against 2026-11-19-1; `b1_hosted` = interleaved A/B in `b0_openrouter_20261010/B1`, traps, medium guide against the card; `b1_devstral4` = interleaved A/B in `b0_devstral_mlx4bit_20261011/B1`, traps, medium guide against the card; `b1_local` = interleaved A/B in `b0_20261007/B1`, traps, medium guide against the card; `b0_small` = cross-board A/B in `b0_openrouter_20261010 B0 / B0-small`, medium guide against the small guide, same frozen tasks and seeds; `b0_p0_hosted` = cross-board A/B in `b0_openrouter_20261010 B0 / P0`, medium guide against the card on v2_pos + cs; `b0_p0_devstral4` = cross-board A/B in `b0_devstral_mlx4bit_20261011 B0 / P0`, medium guide against the card on v2_pos + cs; `devstral_weights` = weights contrast in `b0_20261007 B0 / b0_devstral_mlx4bit_20261011 B0`, one model, Q8_0 against MLX 4-bit weights, medium guide, same seeds; `same_seed` = same-seed rerun (A/A) in `small_ab_20261026 / small_ab_hostcut_20261026`, small guide 2026-10-26-1 run twice, same seeds and provider.

## 2. Between-repeat discordance within an arm (different-seed A/A floor)

Every pair of repeats of one arm on one task and destination, both measured. *Flip*: one passes and the other does not. *q* = flips / pairs, the share of task pairs whose outcome flips: what an A/A of two identical arms at different seeds would show on matched cases. *Mixed tasks*: tasks whose repeats do not all agree. The variance columns split this arm's 0/1 first-attempt outcomes into a task part (some tasks are hard) and a repeat part (the same task flips between runs); the repeat part is q / 2.

| source | arm | serving | destination | tasks | repeats | pairs | flips | q | arm pass | mixed tasks | flips with a no-program side | identical first programs | sigma2 task | sigma2 repeat | repeat share |
|---|---|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| small_ab_20261026 | small_current | hosted | or-qwen35-9b | 73 | 3 | 219 | 42 | 19.2% | 69.9% | 21 (28.8%) | 50% | 33/166 | 0.117 | 0.096 | 45% |
| small_ab_20261026 | small_dense | hosted | or-qwen35-9b | 73 | 3 | 219 | 58 | 26.5% | 35.6% | 29 (39.7%) | 81% | 13/68 | 0.099 | 0.132 | 57% |
| small_ab_hostcut_20261026 | small_current | hosted | or-qwen35-9b | 73 | 3 | 219 | 48 | 21.9% | 68.9% | 24 (32.9%) | 65% | 35/150 | 0.106 | 0.110 | 51% |
| small_ab_hostcut_20261026 | small_hostcut | hosted | or-qwen35-9b | 73 | 3 | 219 | 42 | 19.2% | 66.7% | 21 (28.8%) | 64% | 41/155 | 0.129 | 0.096 | 43% |
| b0_openrouter_20261010/B1 | medium | hosted | or-qwen35-9b | 24 | 3 | 72 | 12 | 16.7% | 43.1% | 6 (25.0%) | 58% | 13/50 | 0.170 | 0.083 | 33% |
| b0_openrouter_20261010/B1 | medium | hosted | or-qwen36-27b | 24 | 3 | 72 | 6 | 8.3% | 52.8% | 3 (12.5%) | 0% | 16/72 | 0.217 | 0.042 | 16% |
| b0_openrouter_20261010/B1 | medium | hosted | or-qwen36-35b-a3b | 24 | 3 | 72 | 6 | 8.3% | 52.8% | 3 (12.5%) | 0% | 13/72 | 0.217 | 0.042 | 16% |
| b0_openrouter_20261010/B1 | card | hosted | or-qwen35-9b | 24 | 3 | 72 | 12 | 16.7% | 11.1% | 6 (25.0%) | 92% | 1/7 | 0.017 | 0.083 | 83% |
| b0_openrouter_20261010/B1 | card | hosted | or-qwen36-27b | 24 | 3 | 72 | 4 | 5.6% | 43.1% | 2 (8.3%) | 0% | 19/72 | 0.227 | 0.028 | 11% |
| b0_openrouter_20261010/B1 | card | hosted | or-qwen36-35b-a3b | 24 | 3 | 72 | 10 | 13.9% | 41.7% | 5 (20.8%) | 0% | 11/72 | 0.182 | 0.069 | 28% |
| b0_devstral_mlx4bit_20261011/B1 | medium | local | mid-devstral-small-2 | 24 | 3 | 72 | 6 | 8.3% | 43.1% | 3 (12.5%) | 0% | 26/72 | 0.213 | 0.042 | 16% |
| b0_devstral_mlx4bit_20261011/B1 | card | local | mid-devstral-small-2 | 24 | 3 | 72 | 6 | 8.3% | 12.5% | 3 (12.5%) | 0% | 17/72 | 0.071 | 0.042 | 37% |
| b0_openrouter_20261010/B0 | medium | hosted | or-bonsai2-27b-ternary | 73 | 3 | 219 | 42 | 19.2% | 80.4% | 21 (28.8%) | 86% | 28/161 | 0.063 | 0.096 | 60% |
| b0_openrouter_20261010/B0 | medium | hosted | or-qwen35-9b | 73 | 3 | 219 | 58 | 26.5% | 62.1% | 29 (39.7%) | 48% | 42/162 | 0.105 | 0.132 | 56% |
| b0_openrouter_20261010/B0 | medium | hosted | or-qwen36-27b | 73 | 3 | 219 | 8 | 3.7% | 97.7% | 4 (5.5%) | 25% | 65/217 | 0.004 | 0.018 | 81% |
| b0_openrouter_20261010/B0 | medium | hosted | or-qwen36-35b-a3b | 73 | 3 | 219 | 12 | 5.5% | 95.4% | 6 (8.2%) | 0% | 54/219 | 0.017 | 0.027 | 62% |
| b0_openrouter_20261010/B0-small | small | hosted | or-qwen35-9b | 73 | 3 | 219 | 70 | 32.0% | 61.6% | 35 (47.9%) | 79% | 34/127 | 0.078 | 0.160 | 67% |
| b0_openrouter_20261010/P0 | card | hosted | or-qwen35-9b | 54 | 3 | 162 | 40 | 24.7% | 22.8% | 20 (37.0%) | 95% | 6/26 | 0.055 | 0.123 | 69% |
| b0_openrouter_20261010/P0 | card | hosted | or-qwen36-27b | 54 | 3 | 162 | 2 | 1.2% | 80.9% | 1 (1.9%) | 0% | 40/162 | 0.151 | 0.006 | 4% |
| b0_openrouter_20261010/P0 | card | hosted | or-qwen36-35b-a3b | 54 | 3 | 162 | 22 | 13.6% | 74.7% | 11 (20.4%) | 27% | 31/156 | 0.124 | 0.068 | 35% |
| b0_devstral_mlx4bit_20261011/B0 | medium | local | mid-devstral-small-2 | 73 | 3 | 219 | 18 | 8.2% | 63.0% | 9 (12.3%) | 0% | 101/219 | 0.195 | 0.041 | 17% |
| b0_devstral_mlx4bit_20261011/P0 | card | local | mid-devstral-small-2 | 54 | 3 | 162 | 18 | 11.1% | 48.8% | 9 (16.7%) | 0% | 53/162 | 0.198 | 0.056 | 22% |
| b0_20261007/B0 | medium | local | low-prism-coder-7b | 73 | 3 | 219 | 20 | 9.1% | 5.9% | 10 (13.7%) | 0% | 33/219 | 0.011 | 0.046 | 81% |
| b0_20261007/B0 | medium | local | mid-bonsai2-27b-ternary | 73 | 3 | 219 | 18 | 8.2% | 91.8% | 9 (12.3%) | 0% | 89/219 | 0.035 | 0.041 | 54% |
| b0_20261007/B0 | medium | local | mid-devstral-small-2 | 73 | 3 | 149 | 12 | 8.1% | 57.6% | 6 (8.2%) | 0% | 46/149 | 0.190 | 0.053 | 22% |
| b0_openrouter_20261010/S0 | medium | hosted | or-qwen36-35b-a3b | 8 | 3 | 24 | 8 | 33.3% | 50.0% | 4 (50.0%) | 25% | 0/22 | 0.103 | 0.167 | 62% |

Median q over arms: hosted 16.7% (19 arm rows), local 8.3% (7 arm rows). q is about the average of 2p(1 - p) over tasks, so it depends on how many tasks sit near a 50% pass rate: compare arms of similar pass rate, and the same model across serving where the archive has one (Bonsai, local ternary against hosted int4; different weights, so not a clean serving contrast).

## 3. Between-arm discordance on matched (task, destination, repeat)

Both arms measured on the same task, destination and repeat (same seed). *A only* / *B only*: passes under that arm alone. For comparisons with more than one repeat, the within-arm q of each arm on the same tasks is beside it: a between-arm share near the within-arm q is what no difference between the arms looks like. The `same_seed` row is the server-nondeterminism A/A: one guide, the same seeds, two runs.

| comparison | serving | destination | tasks | repeats | matched pairs | pass A / B | B - A (points) | A only | B only | discordant | within-arm q (A / B) | discordant with a no-program side | identical first programs |
|---|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| g1_ab | hosted | or-qwen36-27b | 97 | 1 | 97 | 86 / 92 | +6.2 | 0 | 6 | 6.2% | - | 0% | 22/97 |
| g1_ab | hosted | or-qwen36-35b-a3b | 97 | 1 | 97 | 85 / 88 | +3.1 | 3 | 6 | 9.3% | - | 0% | 17/96 |
| small_dense | hosted | or-qwen35-9b | 73 | 3 | 219 | 153 / 78 | -34.2 | 89 | 14 | 47.0% | 19.2% / 26.5% | 80% | 5/88 |
| small_hostcut | hosted | or-qwen35-9b | 73 | 3 | 219 | 151 / 146 | -2.3 | 28 | 23 | 23.3% | 21.9% / 19.2% | 51% | 30/153 |
| card_ab | local | local-qwen35-9b-mlx8 | 78 | 1 | 78 | 35 / 33 | -2.6 | 9 | 7 | 20.5% | - | 75% | 7/35 |
| b1_hosted | hosted | or-qwen35-9b | 24 | 3 | 72 | 31 / 8 | -31.9 | 25 | 2 | 37.5% | 16.7% / 16.7% | 100% | 2/14 |
| b1_hosted | hosted | or-qwen36-27b | 24 | 3 | 72 | 38 / 31 | -9.7 | 9 | 2 | 15.3% | 8.3% / 5.6% | 0% | 5/72 |
| b1_hosted | hosted | or-qwen36-35b-a3b | 24 | 3 | 72 | 38 / 30 | -11.1 | 16 | 8 | 33.3% | 8.3% / 13.9% | 0% | 3/72 |
| b1_devstral4 | local | mid-devstral-small-2 | 24 | 3 | 72 | 31 / 9 | -30.6 | 23 | 1 | 33.3% | 8.3% / 8.3% | 0% | 3/72 |
| b1_local | local | low-prism-coder-7b | 24 | 1 | 24 | 1 / 0 | -4.2 | 1 | 0 | 4.2% | - | 0% | 0/24 |
| b1_local | local | mid-bonsai2-27b-ternary | 24 | 1 | 24 | 14 / 11 | -12.5 | 4 | 1 | 20.8% | - | 20% | 1/23 |
| b0_small | hosted | or-qwen35-9b | 73 | 3 | 219 | 136 / 135 | -0.5 | 39 | 38 | 35.2% | 26.5% / 32.0% | 52% | 23/145 |
| b0_p0_hosted | hosted | or-qwen35-9b | 54 | 3 | 162 | 118 / 37 | -50.0 | 83 | 2 | 52.5% | 27.2% / 24.7% | 89% | 9/50 |
| b0_p0_hosted | hosted | or-qwen36-27b | 54 | 3 | 162 | 160 / 131 | -17.9 | 31 | 2 | 20.4% | 2.5% / 1.2% | 0% | 24/162 |
| b0_p0_hosted | hosted | or-qwen36-35b-a3b | 54 | 3 | 162 | 157 / 121 | -22.2 | 40 | 4 | 27.2% | 6.2% / 13.6% | 7% | 11/159 |
| b0_p0_devstral4 | local | mid-devstral-small-2 | 54 | 3 | 162 | 122 / 79 | -26.5 | 51 | 8 | 36.4% | 8.6% / 11.1% | 0% | 6/162 |
| devstral_weights | local | mid-devstral-small-2 | 73 | 3 | 184 | 106 / 111 | +2.7 | 12 | 17 | 15.8% | 8.1% / 8.2% | 0% | 37/184 |
| same_seed | hosted | or-qwen35-9b | 73 | 3 | 219 | 153 / 151 | -0.9 | 22 | 20 | 19.2% | 19.2% / 21.9% | 62% | 61/161 |

## 4. Variance components (task, task-by-arm, repeat)

A linear (0/1) components-of-variance split by expected mean squares on the balanced part of each comparison: tasks measured under both arms at every repeat. *Task*: how much pass rates differ between tasks, whatever the arm. *Task-by-arm*: how much the arm's effect differs from task to task (a guide that helps some tasks and hurts others). *Repeat*: the same task, arm and destination flipping between runs. With one repeat the last two are not separable. Negative estimates are set to 0. The paired columns are the same split read on the per-task difference B - A: sigma2_delta is the spread of the true per-task effect (about twice task-by-arm), sigma2_w the per-repeat noise of a difference (about twice repeat).

| comparison | destination | balanced tasks | repeats | task | task-by-arm | repeat | task-by-arm + repeat (1 repeat) | B - A (points) | sigma2_delta | its approx. SE | sigma2_w | var of d (1 repeat) |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| g1_ab | or-qwen36-27b | 97 | 1 | 0.046 (61%) | - | - | 0.029 (39%) | +6.2 | - | - | - | 0.059 |
| g1_ab | or-qwen36-35b-a3b | 97 | 1 | 0.051 (52%) | - | - | 0.046 (48%) | +3.1 | - | - | - | 0.093 |
| small_dense | or-qwen35-9b | 73 | 3 | 0.044 (20%) | 0.064 (29%) | 0.114 (51%) | - | -34.2 | 0.128 | 0.035 | 0.228 | - |
| small_hostcut | or-qwen35-9b | 73 | 3 | 0.106 (48%) | 0.011 (5%) | 0.103 (47%) | - | -2.3 | 0.019 | 0.017 | 0.215 | - |
| card_ab | local-qwen35-9b-mlx8 | 78 | 1 | 0.145 (58%) | - | - | 0.104 (42%) | -2.6 | - | - | - | 0.207 |
| b1_hosted | or-qwen35-9b | 24 | 3 | 0.047 (26%) | 0.047 (27%) | 0.083 (47%) | - | -31.9 | 0.085 | 0.046 | 0.194 | - |
| b1_hosted | or-qwen36-27b | 24 | 3 | 0.188 (73%) | 0.034 (13%) | 0.035 (14%) | - | -9.7 | 0.064 | 0.028 | 0.083 | - |
| b1_hosted | or-qwen36-35b-a3b | 24 | 3 | 0.094 (37%) | 0.105 (41%) | 0.056 (22%) | - | -11.1 | 0.206 | 0.074 | 0.125 | - |
| b1_devstral4 | mid-devstral-small-2 | 24 | 3 | 0.060 (33%) | 0.082 (45%) | 0.042 (23%) | - | -30.6 | 0.165 | 0.057 | 0.083 | - |
| b1_local | low-prism-coder-7b | 24 | 1 | 0.000 (0%) | - | - | 0.021 (100%) | -4.2 | - | - | - | 0.042 |
| b1_local | mid-bonsai2-27b-ternary | 24 | 1 | 0.156 (61%) | - | - | 0.101 (39%) | -12.5 | - | - | - | 0.201 |
| b0_small | or-qwen35-9b | 73 | 3 | 0.046 (19%) | 0.046 (19%) | 0.146 (61%) | - | -0.5 | 0.108 | 0.033 | 0.247 | - |
| b0_p0_hosted | or-qwen35-9b | 54 | 3 | 0.038 (20%) | 0.021 (11%) | 0.130 (69%) | - | -50.0 | 0.055 | 0.027 | 0.222 | - |
| b0_p0_hosted | or-qwen36-27b | 54 | 3 | 0.000 (0%) | 0.078 (89%) | 0.009 (11%) | - | -17.9 | 0.156 | 0.032 | 0.019 | - |
| b0_p0_hosted | or-qwen36-35b-a3b | 54 | 3 | 0.000 (0%) | 0.065 (57%) | 0.049 (43%) | - | -22.2 | 0.133 | 0.032 | 0.093 | - |
| b0_p0_devstral4 | mid-devstral-small-2 | 54 | 3 | 0.072 (33%) | 0.100 (45%) | 0.049 (22%) | - | -26.5 | 0.199 | 0.045 | 0.099 | - |
| devstral_weights | mid-devstral-small-2 | 38 | 3 | 0.151 (61%) | 0.045 (18%) | 0.053 (21%) | - | +9.6 | 0.090 | 0.030 | 0.105 | - |
| same_seed | or-qwen35-9b | 73 | 3 | 0.113 (52%) | 0.000 (0%) | 0.103 (48%) | - | -0.9 | 0.001 | 0.013 | 0.192 | - |

The standard error of sigma2_delta is the normal-theory one (V on T - 1 degrees of freedom, sigma2_w on T (R - 1)); 0/1 outcomes are not normal, so read it as a rough guide. The `same_seed` row, which has no true task-by-arm effect, shows what a null reads.

## 5. Wall-clock per repeat, as the reports record it

The reports carry `created_at_unix` and `updated_at_unix` per unit (one suite, one repeat, every arm of the unit interleaved) and no per-request time. *Span* = updated - created. A unit that was resumed or had cases re-run into it later (`resumed`, `patched_no_generation_cases`) has a span that includes the gap, so only *clean* units give seconds per case. Concurrency (workers per unit, lanes running side by side) is not recorded in the reports, so seconds per case are throughput as run, not latency. *Envelope*: first created to last updated over the units of one repeat; its median over repeats is shown.

| directory | destination | units | clean units | cases (all arms) | median s per case (clean) | h per 73-task arm-repeat at that rate | median envelope per repeat (h, all arms) | repeats |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| b0_20261007/B0 | low-prism-coder-7b | 12 | 12 | 219 | 85 | 1.7 | 2.0 | 3 |
| b0_20261007/B0 | low-qwen35-9b | 1 | 0 | 35 | - | - | 12.2 | 1 |
| b0_20261007/B0 | mid-bonsai2-27b-ternary | 12 | 9 | 219 | 544 | 11.0 | 8.9 | 3 |
| b0_20261007/B0 | mid-devstral-small-2 | 11 | 11 | 184 | 87 | 1.8 | 0.9 | 3 |
| b0_20261007/B0 | mid-qwen36-27b | 4 | 2 | 73 | 351 | 7.1 | 11.2 | 1 |
| b0_20261007/B0 | mid-qwen36-35b-a3b | 4 | 4 | 73 | 131 | 2.7 | 2.5 | 1 |
| b0_20261007/B1 | low-prism-coder-7b | 1 | 1 | 48 | 343 | 7.0 | 4.6 | 1 |
| b0_20261007/B1/infra_pending | mid-bonsai2-27b-ternary | 1 | 1 | 48 | 1623 | 32.9 | 21.6 | 1 |
| b0_devstral_mlx4bit_20261011/B0 | mid-devstral-small-2 | 12 | 12 | 219 | 90 | 1.8 | 0.5 | 3 |
| b0_devstral_mlx4bit_20261011/B1 | mid-devstral-small-2 | 3 | 3 | 144 | 71 | 1.4 | 0.9 | 3 |
| b0_devstral_mlx4bit_20261011/P0 | mid-devstral-small-2 | 6 | 6 | 162 | 44 | 0.9 | 0.4 | 3 |
| b0_openrouter_20261010/B0 | or-bonsai2-27b-ternary | 12 | 10 | 219 | 455 | 9.2 | 4.0 | 3 |
| b0_openrouter_20261010/B0 | or-qwen35-9b | 12 | 7 | 219 | 288 | 5.8 | 2.9 | 3 |
| b0_openrouter_20261010/B0 | or-qwen36-27b | 12 | 11 | 219 | 73 | 1.5 | 0.5 | 3 |
| b0_openrouter_20261010/B0 | or-qwen36-35b-a3b | 12 | 12 | 219 | 22 | 0.4 | 0.1 | 3 |
| b0_openrouter_20261010/B0-small | or-qwen35-9b | 12 | 3 | 219 | 352 | 7.1 | 5.4 | 3 |
| b0_openrouter_20261010/B1 | or-qwen35-9b | 3 | 0 | 144 | - | - | 24.0 | 3 |
| b0_openrouter_20261010/B1 | or-qwen36-27b | 3 | 3 | 144 | 184 | 3.7 | 2.4 | 3 |
| b0_openrouter_20261010/B1 | or-qwen36-35b-a3b | 3 | 0 | 144 | - | - | 1.6 | 3 |
| b0_openrouter_20261010/P0 | or-qwen35-9b | 6 | 4 | 162 | 325 | 6.6 | 3.1 | 3 |
| b0_openrouter_20261010/P0 | or-qwen36-27b | 6 | 6 | 162 | 76 | 1.5 | 0.9 | 3 |
| b0_openrouter_20261010/P0 | or-qwen36-35b-a3b | 6 | 6 | 162 | 54 | 1.1 | 0.5 | 3 |
| b0_openrouter_20261010/S0 | or-qwen36-35b-a3b | 3 | 3 | 24 | 60 | 1.2 | 0.1 | 3 |
| card_ab_20261119 | local-qwen35-9b-mlx8 | 3 | 2 | 156 | 554 | 11.2 | 24.1 | 1 |
| g1_ab_20261013 | or-qwen36-27b | 5 | 5 | 194 | 72 | 1.5 | 3.6 | 1 |
| g1_ab_20261013 | or-qwen36-35b-a3b | 5 | 3 | 194 | 61 | 1.2 | 6.8 | 1 |
| small_ab_20261026 | or-qwen35-9b | 12 | 3 | 438 | 251 | 5.1 | 8.3 | 3 |
| small_ab_hostcut_20261026 | or-qwen35-9b | 12 | 4 | 438 | 241 | 4.9 | 7.5 | 3 |

## 6. Held-out suites: totals only

| directory | suite | first attempts | pass | fail | unmeasured |
|---|---|---:|---:|---:|---:|
| `bench/results/local_tiers_20260811/` | tasks_frontier.json | 15 | 15 | 0 | 0 |

No discordance, variance or timing is computed for these.

## 7. Resolution: repeats for a 95% half-width of 3 points on a paired difference

Reported, not deciding. The estimate is the mean over T tasks and R repeats of d = pass(B) - pass(A) on matched cases, with tasks as the unit (as the task-clustered bootstrap of D37d reads it).

- **A/A null** (two arms that do not differ; the only noise is repeat noise). Each matched d is 0 or +-1, nonzero with probability q, so Var(mean d) = q / (T R) and the half-width is 1.96 sqrt(q / (T R)). Repeats needed: **R = 1.96^2 q / (h^2 T)**; task-repeats needed: N = T R = 1.96^2 q / h^2. q is the within-arm (or same-seed) discordance of tables 2 and 3.
- **A/B with a task-by-arm effect.** Var(mean d) = (sigma2_delta + sigma2_w / R) / T, so **R = sigma2_w / (h^2 T / 1.96^2 - sigma2_delta)**, and no number of repeats reaches h when sigma2_delta >= h^2 T / 1.96^2: past that point only more tasks narrow the interval.
- *Assumptions*: repeats are independent given the task (seed 42 + r on a hosted provider whose seeded sampling does not reproduce, or a local server; a server that returns the same program for different seeds breaks it, and the identical-program columns show where); a normal approximation to a sum of many small terms; the task pool is fixed and its per-task noise carries over to a pool of the same kind when T changes; arms' first attempts are scored the same way. A half-width of h gives only a 50% chance that the lower bound clears -h when the true difference is 0; the 80%-power column replaces 1.96 by 1.96 + 0.84, which multiplies R by 2.04.

| kind | source | serving | destination | T | q | sigma2_delta | sigma2_w | N task-repeats | half-width as run (points) | half-width floor at any R (points) | R at its own T | R at T = 73 | R at T = 126 | R at T = 73, 80% power at 0 |
|---|---|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| different-seed A/A (within arm) | small_ab_20261026 small_current | hosted | or-qwen35-9b | 73 | 19.2% | - | - | 819 | 5.8 (R = 3) | 0 | 12 | 12 | 7 | 23 |
| different-seed A/A (within arm) | small_ab_20261026 small_dense | hosted | or-qwen35-9b | 73 | 26.5% | - | - | 1131 | 6.8 (R = 3) | 0 | 16 | 16 | 9 | 32 |
| different-seed A/A (within arm) | small_ab_hostcut_20261026 small_current | hosted | or-qwen35-9b | 73 | 21.9% | - | - | 936 | 6.2 (R = 3) | 0 | 13 | 13 | 8 | 27 |
| different-seed A/A (within arm) | small_ab_hostcut_20261026 small_hostcut | hosted | or-qwen35-9b | 73 | 19.2% | - | - | 819 | 5.8 (R = 3) | 0 | 12 | 12 | 7 | 23 |
| different-seed A/A (within arm) | b0_openrouter_20261010/B1 medium | hosted | or-qwen35-9b | 24 | 16.7% | - | - | 712 | 9.4 (R = 3) | 0 | 30 | 10 | 6 | 20 |
| different-seed A/A (within arm) | b0_openrouter_20261010/B1 medium | hosted | or-qwen36-27b | 24 | 8.3% | - | - | 356 | 6.7 (R = 3) | 0 | 15 | 5 | 3 | 10 |
| different-seed A/A (within arm) | b0_openrouter_20261010/B1 medium | hosted | or-qwen36-35b-a3b | 24 | 8.3% | - | - | 356 | 6.7 (R = 3) | 0 | 15 | 5 | 3 | 10 |
| different-seed A/A (within arm) | b0_openrouter_20261010/B1 card | hosted | or-qwen35-9b | 24 | 16.7% | - | - | 712 | 9.4 (R = 3) | 0 | 30 | 10 | 6 | 20 |
| different-seed A/A (within arm) | b0_openrouter_20261010/B1 card | hosted | or-qwen36-27b | 24 | 5.6% | - | - | 238 | 5.4 (R = 3) | 0 | 10 | 4 | 2 | 7 |
| different-seed A/A (within arm) | b0_openrouter_20261010/B1 card | hosted | or-qwen36-35b-a3b | 24 | 13.9% | - | - | 593 | 8.6 (R = 3) | 0 | 25 | 9 | 5 | 17 |
| different-seed A/A (within arm) | b0_devstral_mlx4bit_20261011/B1 medium | local | mid-devstral-small-2 | 24 | 8.3% | - | - | 356 | 6.7 (R = 3) | 0 | 15 | 5 | 3 | 10 |
| different-seed A/A (within arm) | b0_devstral_mlx4bit_20261011/B1 card | local | mid-devstral-small-2 | 24 | 8.3% | - | - | 356 | 6.7 (R = 3) | 0 | 15 | 5 | 3 | 10 |
| different-seed A/A (within arm) | b0_openrouter_20261010/B0 medium | hosted | or-bonsai2-27b-ternary | 73 | 19.2% | - | - | 819 | 5.8 (R = 3) | 0 | 12 | 12 | 7 | 23 |
| different-seed A/A (within arm) | b0_openrouter_20261010/B0 medium | hosted | or-qwen35-9b | 73 | 26.5% | - | - | 1131 | 6.8 (R = 3) | 0 | 16 | 16 | 9 | 32 |
| different-seed A/A (within arm) | b0_openrouter_20261010/B0 medium | hosted | or-qwen36-27b | 73 | 3.7% | - | - | 156 | 2.5 (R = 3) | 0 | 3 | 3 | 2 | 5 |
| different-seed A/A (within arm) | b0_openrouter_20261010/B0 medium | hosted | or-qwen36-35b-a3b | 73 | 5.5% | - | - | 234 | 3.1 (R = 3) | 0 | 4 | 4 | 2 | 7 |
| different-seed A/A (within arm) | b0_openrouter_20261010/B0-small small | hosted | or-qwen35-9b | 73 | 32.0% | - | - | 1365 | 7.5 (R = 3) | 0 | 19 | 19 | 11 | 39 |
| different-seed A/A (within arm) | b0_openrouter_20261010/P0 card | hosted | or-qwen35-9b | 54 | 24.7% | - | - | 1054 | 7.7 (R = 3) | 0 | 20 | 15 | 9 | 30 |
| different-seed A/A (within arm) | b0_openrouter_20261010/P0 card | hosted | or-qwen36-27b | 54 | 1.2% | - | - | 53 | 1.7 (R = 3) | 0 | 1 | 1 | 1 | 2 |
| different-seed A/A (within arm) | b0_openrouter_20261010/P0 card | hosted | or-qwen36-35b-a3b | 54 | 13.6% | - | - | 580 | 5.7 (R = 3) | 0 | 11 | 8 | 5 | 17 |
| different-seed A/A (within arm) | b0_devstral_mlx4bit_20261011/B0 medium | local | mid-devstral-small-2 | 73 | 8.2% | - | - | 351 | 3.8 (R = 3) | 0 | 5 | 5 | 3 | 10 |
| different-seed A/A (within arm) | b0_devstral_mlx4bit_20261011/P0 card | local | mid-devstral-small-2 | 54 | 11.1% | - | - | 475 | 5.1 (R = 3) | 0 | 9 | 7 | 4 | 14 |
| different-seed A/A (within arm) | b0_20261007/B0 medium | local | low-prism-coder-7b | 73 | 9.1% | - | - | 390 | 4.0 (R = 3) | 0 | 6 | 6 | 4 | 11 |
| different-seed A/A (within arm) | b0_20261007/B0 medium | local | mid-bonsai2-27b-ternary | 73 | 8.2% | - | - | 351 | 3.8 (R = 3) | 0 | 5 | 5 | 3 | 10 |
| different-seed A/A (within arm) | b0_20261007/B0 medium | local | mid-devstral-small-2 | 73 | 8.1% | - | - | 344 | 3.8 (R = 3) | 0 | 5 | 5 | 3 | 10 |
| different-seed A/A (within arm) | b0_openrouter_20261010/S0 medium | hosted | or-qwen36-35b-a3b | 8 | 33.3% | - | - | 1423 | 23.1 (R = 3) | 0 | 178 | 20 | 12 | 40 |
| same-seed A/A (rerun) | small_ab current, board 1 against board 2 | hosted | or-qwen35-9b | 73 | 19.2% | - | - | 819 | 5.8 (R = 3) | 0 | 12 | 12 | 7 | 23 |
| A/B, 1 repeat (lower bound) | g1_ab | hosted | or-qwen36-27b | 97 | - | - | 0.059 (both) | 251 | 4.8 (R = 1) | unknown | 3 | 4 | 2 | 8 |
| A/B, 1 repeat (lower bound) | g1_ab | hosted | or-qwen36-35b-a3b | 97 | - | - | 0.093 (both) | 397 | 6.1 (R = 1) | unknown | 5 | 6 | 4 | 12 |
| A/B, interleaved A/B | small_dense | hosted | or-qwen35-9b | 73 | - | 0.128 | 0.228 | - | 10.4 (R = 3) | 8.2 | not reachable | not reachable | not reachable | not reachable |
| A/B, interleaved A/B | small_hostcut | hosted | or-qwen35-9b | 73 | - | 0.019 | 0.215 | - | 6.9 (R = 3) | 3.2 | not reachable | not reachable | 21 | not reachable |
| A/B, 1 repeat (lower bound) | card_ab | local | local-qwen35-9b-mlx8 | 78 | - | - | 0.207 (both) | 885 | 10.1 (R = 1) | unknown | 12 | 13 | 8 | 25 |
| A/B, interleaved A/B | b1_hosted | hosted | or-qwen35-9b | 24 | - | 0.085 | 0.194 | - | 15.5 (R = 3) | 11.6 | not reachable | not reachable | not reachable | not reachable |
| A/B, interleaved A/B | b1_hosted | hosted | or-qwen36-27b | 24 | - | 0.064 | 0.083 | - | 12.1 (R = 3) | 10.1 | not reachable | not reachable | not reachable | not reachable |
| A/B, interleaved A/B | b1_hosted | hosted | or-qwen36-35b-a3b | 24 | - | 0.206 | 0.125 | - | 19.9 (R = 3) | 18.2 | not reachable | not reachable | not reachable | not reachable |
| A/B, interleaved A/B | b1_devstral4 | local | mid-devstral-small-2 | 24 | - | 0.165 | 0.083 | - | 17.6 (R = 3) | 16.2 | not reachable | not reachable | not reachable | not reachable |
| A/B, 1 repeat (lower bound) | b1_local | local | low-prism-coder-7b | 24 | - | - | 0.042 (both) | 178 | 8.2 (R = 1) | unknown | 8 | 3 | 2 | 5 |
| A/B, 1 repeat (lower bound) | b1_local | local | mid-bonsai2-27b-ternary | 24 | - | - | 0.201 (both) | 859 | 17.9 (R = 1) | unknown | 36 | 12 | 7 | 25 |
| A/B, cross-board A/B | b0_small | hosted | or-qwen35-9b | 73 | - | 0.108 | 0.247 | - | 10.0 (R = 3) | 7.5 | not reachable | not reachable | not reachable | not reachable |
| A/B, cross-board A/B | b0_p0_hosted | hosted | or-qwen35-9b | 54 | - | 0.055 | 0.222 | - | 9.6 (R = 3) | 6.2 | not reachable | not reachable | not reachable | not reachable |
| A/B, cross-board A/B | b0_p0_hosted | hosted | or-qwen36-27b | 54 | - | 0.156 | 0.019 | - | 10.7 (R = 3) | 10.5 | not reachable | not reachable | not reachable | not reachable |
| A/B, cross-board A/B | b0_p0_hosted | hosted | or-qwen36-35b-a3b | 54 | - | 0.133 | 0.093 | - | 10.8 (R = 3) | 9.7 | not reachable | not reachable | not reachable | not reachable |
| A/B, cross-board A/B | b0_p0_devstral4 | local | mid-devstral-small-2 | 54 | - | 0.199 | 0.099 | - | 12.9 (R = 3) | 11.9 | not reachable | not reachable | not reachable | not reachable |
| A/B, weights contrast | devstral_weights | local | mid-devstral-small-2 | 38 | - | 0.090 | 0.105 | - | 11.3 (R = 3) | 9.6 | not reachable | not reachable | not reachable | not reachable |

*Half-width as run*: the formula at the source's own T and repeats; for the two small-guide A/Bs it can be set beside the task-clustered bootstrap intervals in their READMEs. *Floor*: 1.96 sqrt(sigma2_delta / T), what infinitely many repeats would leave. For a one-repeat A/B (*lower bound*) the row treats all of Var(d) as repeat noise, which repeats would shrink; any task-by-arm part does not shrink, so the true R is at least the one shown, or not reachable. An A/B row with a large real effect (the dense rewrite, the card against the medium guide) has a large sigma2_delta because the effect itself varies by task; it says little about the noise of a near-null comparison, which is what a non-inferiority reading faces.

## 8. Resolution summary: repeats for +-3 points at T = 73

The rows of section 7 grouped; floors from sources with fewer than 20 tasks are left out. A/B rows are the comparisons whose mean difference B - A is within 6 points (twice the half-width): the near-null case a non-inferiority reading meets. Medians, with ranges in brackets.

| source group | rows | q | half-width floor at T = 73 (points) | R at T = 73 | R at T = 73, 80% power at 0 | R at T = 126 |
|---|---:|---:|---:|---:|---:|---:|
| hosted qwen3.5-9b, different seeds | 9 | 21.9% [16.7%, 32.0%] | - | 13 [10, 19] | 27 [20, 39] | 8 [6, 11] |
| hosted qwen3.6-27b and -35b-a3b, different seeds | 8 | 6.9% [1.2%, 13.9%] | - | 4.5 [1, 9] | 8.5 [2, 17] | 2.5 [1, 5] |
| hosted Bonsai (int4), different seeds | 1 | 19.2% | - | 12 | 23 | 7 |
| local (Bonsai ternary, devstral-small-2, prism-coder-7b), different seeds | 7 | 8.3% [8.1%, 11.1%] | - | 5 [5, 7] | 10 [10, 14] | 3 [3, 4] |
| hosted qwen3.5-9b, same seeds (rerun) | 1 | 19.2% | - | 12 | 23 | 7 |
| A/B `g1_ab`, or-qwen36-35b-a3b (hosted), 1 repeat: lower bound | 1 | - | unknown | >= 6 | >= 12 | >= 4 |
| A/B `small_hostcut`, or-qwen35-9b (hosted), sigma2_delta 0.019 | 1 | - | 3.2 | not reachable | not reachable | 21 |
| A/B `card_ab`, local-qwen35-9b-mlx8 (local), 1 repeat: lower bound | 1 | - | unknown | >= 13 | >= 25 | >= 8 |
| A/B `b1_local`, low-prism-coder-7b (local), 1 repeat: lower bound | 1 | - | unknown | >= 3 | >= 5 | >= 2 |
| A/B `b0_small`, or-qwen35-9b (hosted), sigma2_delta 0.108 | 1 | - | 7.5 | not reachable | not reachable | not reachable |

## What step 0 can and cannot show

What the tables show (figures from the tables above, except where a README is cited):

- **Hosted, same seeds against different seeds.** Running the small guide twice on the same seeds flipped 19.2% of matched first attempts; between repeats (different seeds) the same arm flipped 19.2% and 21.9%. Same seeds made identical first programs more common (61 of 161, against 33 of 166 and 35 of 150) but did not lower the flip rate: on this provider the two A/A kinds read alike.
- **Local different-seed floors** (7 arm rows, 3 models, arm pass 5.9% to 91.8%): q 8.1% to 11.1%; 0 of their 98 flips involve an empty attempt. At T = 73 that is R = 5 to 7 for a 3-point half-width under the A/A null, 10 to 14 for 80% power at a true 0.
- **Hosted qwen3.5-9b floors** (9 arm rows): q 16.7% to 32.0%, with a pass and an empty attempt on the two sides of 48% to 95% of flips; R = 10 to 19 at T = 73 (20 to 39 for 80% power). The stronger hosted qwen models: q 1.2% to 13.9%.
- **Where fifteen sits.** The hostcut README's "about 15 repeats" came from this board's discordance (`bench/results/small_ab_hostcut_20261026/README.md:83-92`). From its current arm's different-seed q (21.9%) the A/A formula gives R = 13 for a 3-point half-width and 27 for 80% power at a true difference of 0. At fifteen repeats an A/A on that floor would clear -3 with probability about 56%: fifteen buys the half-width, not the power.
- **One model on both sides, medium guide, same tasks and seeds:** Bonsai local (ternary) q 8.2% at 91.8% pass; hosted (int4) q 19.2% at 80.4% pass, 86% of its flips against an empty attempt. Different weights, so this is not a clean serving contrast, but the hosted excess is mostly empty attempts.
- **Task-by-arm spread in comparisons with a small mean difference** (sigma2_delta +- approx. SE): `same_seed` 0.001 +- 0.013 (B - A -0.9, floor 0.7 points at T = 73); `small_hostcut` 0.019 +- 0.017 (B - A -2.3, floor 3.2 points at T = 73); `b0_small` 0.108 +- 0.033 (B - A -0.5, floor 7.5 points at T = 73). The same-seed A/A reads about zero and the host cut is within noise of zero, but the medium guide against the small guide, level on average, moves tasks both ways well beyond repeat noise (a cross-board pair whose boards ran about two days apart; the same-seed pair, hours apart, shows no such spread, so elapsed time alone is not the likely source). For a pair like that, repeats alone cannot bring a task-clustered interval on 73 tasks to +-3 points; only more tasks can.
- **Check against a recorded interval:** for `small_hostcut` as run the formula gives +-6.9 points; its README's task-clustered bootstrap reads -2.3 [-9.1, +4.6] (`bench/results/small_ab_hostcut_20261026/README.md:41`).
- **How long one repeat took** (as recorded, concurrency unknown): local devstral-small-2 (4-bit), medium guide: 0.5 h envelope per repeat, 90 s per case; local Bonsai: 8.9 h, 544 s per case; local qwen3.5-9b under the card: 554 s per case on its clean units, 11.2 h per 73-task arm-repeat at that rate; hosted qwen3.5-9b, small guide: 241 s per case. For the local 9B, fifteen repeats of two arms at that rate is on the order of 337 h of generation, run serially.

What it cannot show:

- **No local same-seed A/A exists in the archive.** The one same-seed pair is hosted (one provider, one model, two boards hours apart on two compilers of the same day that no first attempt is known to separate), so it measures that provider's nondeterminism, not a local server's. B3's two A/A kinds still have to be run.
- **The local different-seed floors are few and old.** They come from the B0 baseline week (compiler 2026-10-06-1, medium guide 2026-09-05-1, card 2026-10-07-1, frozen task copies that predate the snake_case surface) on three models (Bonsai ternary, devstral-small-2 in two weight formats, prism-coder-7b, which mostly answers with prose the compiler rejects). The local qwen3.5-9b, the 16K cohort's model, has only the one-repeat card A/B: no local within-arm floor for it.
- **Guides, compilers, harness and task manifests differ between comparisons**, so their q values are not one population: g1_ab and the small-guide boards ran current manifests, B0/B1/P0 the frozen copies; P0 ran a later harness than B0 (first attempts are scored the same way, the repair rule differs). Cross-board pairs were run days apart, not interleaved.
- **Hosted against local.** Hosted seeds do not reproduce case by case, so a hosted within-arm q and a hosted same-seed q measure much the same thing; a local server that honours seeds could make the same-seed q far smaller than the different-seed one. Only the different-seed kind is the null for a guide A/B (the roadmap's B3 wording); the identical-program columns show how deterministic each source was.
- **q depends on the model and the tasks.** A strong model near 95% pass has few tasks near 50% and a small q; a panel of weaker local models will sit higher. The resolution rows are per source, not a panel figure, and assume the planned board resembles the source's tasks.
- **No-program cases.** Where a model often returns no program (hosted qwen3.5-9b under every guide, most of all under the card), flips between a pass and an empty attempt carry much of q; the per-row share says how much. A larger output budget or a different server could move that share, so those floors are not portable.
- **Timing** is unit spans as recorded: no per-request time, concurrency not recorded, resumed and patched units excluded from the rate. It says roughly how long a repeat took on the day, not how long one will take on the planned panel.
- **Panels.** No archived A/B ran the 4 to 5 local destinations D37d's margin was set for; per-destination rows here would combine into a panel figure only under a reading rule B4 has not written.
