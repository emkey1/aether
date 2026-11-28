# L2 step 0: first attempts carrying FX-001 on the latest archived medium-guide reads

**Reported, not deciding (roadmap step 4, class C).** Q12(b) (D97) owes the fx A/B only if the upper bound of the share of first attempts carrying FX-001 *on B6's panel* reaches 3 points. B6 has not run; this reads the archive so that B6's number has something to be compared with.

Produced by (from the repo root):

```sh
python3 results/decisions/l2_fx_carrying_step0.py > results/decisions/l2_fx_carrying_step0_2026-11-28.md
```

It runs `tools/aether_first_attempt_histogram.py <glob> --carrying FX-001 --json <tmp>` on each input (the stored reading: the returncode and stderr each report recorded, so each source is graded by the binary of its day) and tabulates the rows by model and guide. A first attempt *carries* FX-001 when the code appears anywhere in its stderr or structured diagnostics, not only first. Held-out suites (`SEALED_MANIFESTS`) never reach a row; the tool's totals for them are quoted below each table.

## Inputs

| source | glob | what it is |
|---|---|---|
| g1_ab_20261013 | `bench/results/g1_ab_20261013/*.json.gz` | board, 2 hosted models, current medium guide 2026-09-05-1 vs the G1 draft adopted after it, 1 repeat |
| guided-base-1.0 (27b) | `training/training_runs/guided-base-1.0-20261031/score/27b/*.json.gz` | untrained Qwen3.8-27B, 1.0 medium guide, eight suites, T=0, 1 repeat |
| guided-base-1.0 (moe) | `training/training_runs/guided-base-1.0-20261031/score/moe/*.json.gz` | untrained Qwen3.6-35B-A3B at int8, 1.0 medium guide, eight suites |
| guided-base-mxfp4-1.0 | `training/training_runs/guided-base-mxfp4-1.0-20261101/score/mxfp4/*.json.gz` | untrained Qwen3.6-35B-A3B at mxfp4, 1.0 medium guide, eight suites |
| guided-gemma4-12b-1.0 | `training/training_runs/guided-gemma4-12b-1.0-20261031/score/g4/*.json.gz` | untrained Gemma 4 12B, 1.0 medium guide, eight suites |

The scoring runs' reports name the 1.0 medium guide `card`: their scoring script passes the guide as a custom document (each run's README says so). g1_ab_20261013 is the latest board under `bench/results/` with a medium-guide arm; the later boards there ran the small guide or the card.

## Share of first attempts carrying FX-001

Wilson 95% interval per row (attempts treated as independent); the pooled row per source adds an upper bound from a task-cluster bootstrap (2000 resamples, seed 20261128). "First code" is the old D12 count: FX-001 as the first code printed.

| source | model | guide | first attempts | failing | carrying FX-001 | share | Wilson 95% | FX-001 first code | carrying among failing |
|---|---|---|---:|---:|---:|---:|---|---:|---:|
| g1_ab_20261013 | or-qwen36-27b | medium_current | 97 | 12 | 0 | 0.0% | [0.0%, 3.8%] | 0 | 0 / 12 |
| g1_ab_20261013 | or-qwen36-27b | medium_g1 | 97 | 6 | 0 | 0.0% | [0.0%, 3.8%] | 0 | 0 / 6 |
| g1_ab_20261013 | or-qwen36-35b-a3b | medium_current | 97 | 13 | 0 | 0.0% | [0.0%, 3.8%] | 0 | 0 / 13 |
| g1_ab_20261013 | or-qwen36-35b-a3b | medium_g1 | 97 | 10 | 0 | 0.0% | [0.0%, 3.8%] | 0 | 0 / 10 |
| **g1_ab_20261013, pooled** | | | 388 | | 0 | 0.0% | [0.0%, 1.0%]; cluster upper n/a (no carrier) | | |
| guided-base-1.0 (27b) | qwen38-27b-base-guided10-host-d-ollama | card | 73 | 5 | 0 | 0.0% | [0.0%, 5.0%] | 0 | 0 / 5 |
| **guided-base-1.0 (27b), pooled** | | | 73 | | 0 | 0.0% | [0.0%, 5.0%]; cluster upper n/a (no carrier) | | |
| guided-base-1.0 (moe) | qwen36-35b-a3b-base-q8-host-d-ollama | card | 73 | 13 | 3 | 4.1% | [1.4%, 11.4%] | 2 | 3 / 13 |
| **guided-base-1.0 (moe), pooled** | | | 73 | | 3 | 4.1% | [1.4%, 11.4%]; cluster upper 9.6% | | |
| guided-base-mxfp4-1.0 | qwen36-35b-a3b-base-mxfp4-host-d-ollama | card | 73 | 12 | 0 | 0.0% | [0.0%, 5.0%] | 0 | 0 / 12 |
| **guided-base-mxfp4-1.0, pooled** | | | 73 | | 0 | 0.0% | [0.0%, 5.0%]; cluster upper n/a (no carrier) | | |
| guided-gemma4-12b-1.0 | gemma4-12b-it-q8-guided10-ollama | card | 73 | 25 | 0 | 0.0% | [0.0%, 5.0%] | 0 | 0 / 25 |
| **guided-gemma4-12b-1.0, pooled** | | | 73 | | 0 | 0.0% | [0.0%, 5.0%]; cluster upper n/a (no carrier) | | |

**Reading.** 3 of 680 first attempts across the five sources carry FX-001 (0.4%, Wilson [0.2%, 1.3%] if they were independent). Every per-row upper bound is above 3 points, because each row holds 73 to 97 attempts; pooled, the bound falls below 3 points, but the pool mixes models, guide stamps and graders. Neither reading is B6's panel, which Q12(b) names, so this sets an expectation for B6 and decides nothing.

## Held-out suites (pass and fail totals only, as the tool prints them)

- g1_ab_20261013: none
- guided-base-1.0 (27b): `tasks_frontier.json card attempts 15 pass 15 fail 0 ungraded 0`; `tasks_frontier_algo.json card attempts 14 pass 10 fail 4 ungraded 0`; `tasks_frontier_spec.json card attempts 12 pass 12 fail 0 ungraded 0`; `tasks_sealed_toon.json card attempts 12 pass 11 fail 1 ungraded 0`
- guided-base-1.0 (moe): `tasks_frontier.json card attempts 15 pass 13 fail 2 ungraded 0`; `tasks_frontier_algo.json card attempts 14 pass 8 fail 6 ungraded 0`; `tasks_frontier_spec.json card attempts 12 pass 4 fail 8 ungraded 0`; `tasks_sealed_toon.json card attempts 12 pass 8 fail 4 ungraded 0`
- guided-base-mxfp4-1.0: `tasks_frontier.json card attempts 15 pass 9 fail 6 ungraded 0`; `tasks_frontier_algo.json card attempts 14 pass 5 fail 9 ungraded 0`; `tasks_frontier_spec.json card attempts 12 pass 7 fail 5 ungraded 0`; `tasks_sealed_toon.json card attempts 12 pass 5 fail 7 ungraded 0`
- guided-gemma4-12b-1.0: `tasks_frontier.json card attempts 15 pass 10 fail 5 ungraded 0`; `tasks_frontier_algo.json card attempts 14 pass 6 fail 8 ungraded 0`; `tasks_frontier_spec.json card attempts 12 pass 6 fail 6 ungraded 0`; `tasks_sealed_toon.json card attempts 12 pass 4 fail 8 ungraded 0`

## Limits

- Not B6's panel: the board is two hosted models at one repeat (2026-10-13); the scoring runs are untrained models at T=0 and one repeat, graded by the 1.0 release binary. Neither is the local panel Q12(b) names, so neither decides whether the fx A/B is owed.
- Stored reading only: no program was recompiled. A later compiler could carry FX-001 on a different set.
- "Carrying" counts every position and severity the stored stderr and diagnostics record; a compiler that stops at its first error records no later codes, so the count is a lower bound on what a multi-error compiler would show.
- The Wilson rows assume independent attempts; tasks repeat across models and guides, which the pooled cluster bound accounts for and the per-row intervals do not.

