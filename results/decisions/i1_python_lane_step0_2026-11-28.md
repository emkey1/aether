# I1 step 0: Aether against Python, same model, on the committed python-lane boards (2026-11-28)

**Reported, not deciding (roadmap step 4, class C).** Item I1, *Aether against Python, same model* (`docs/aether_roadmap.md`), starts from this step 0: every committed report in which a model answered tasks in Python through the harness's python lane, set beside an Aether arm of the same model on the same tasks. No reading here is made under Q29's margin or I1's rule.

Produced by (from the repo root):

```sh
python3 results/decisions/i1_python_lane_step0.py > results/decisions/i1_python_lane_step0_2026-11-28.md
```

The script reads the packed reports as recorded: each case keeps the grade its own run gave it, and nothing is recompiled, rerun or sent to a model. Attempts are classified with `classify_attempt` and `first_attempt_of` from `tools/aether_doc_bench.py`, the harness the python lane runs in. Held-out suites (`SEALED_MANIFESTS` in `tools/aether_specialization_corpus_policy.py`, matched on the report's `tasks_file` basename) give pass and fail totals per suite and arm only. The output carries counts and rates only: no task id, prompt, program or stderr.

## Inputs

Repo-relative globs; the `tuned__smoke` reports (the 3-task serving check) are skipped. Each pair's conditions are the ones the named README states; the last column of each conditions table is what the reports themselves record.

| pair | Aether arm | Python arm | conditions from |
|---|---|---|---|
| M1 | `training/training_runs/base-gemma4-12b-int8-20261103/score/aether__*.json.gz` | `training/training_runs/base-gemma4-12b-int8-20261103/score/python__*.json.gz` | `training/training_runs/base-gemma4-12b-int8-20261103/README.md` |
| M2 | `training/training_runs/base-qwen36-35b-a3b-int8-20261022/score/aether__*.json.gz` | `training/training_runs/base-qwen36-35b-a3b-int8-20261022/score/python__*.json.gz` | `training/training_runs/base-qwen36-35b-a3b-int8-20261022/README.md` |
| M3 | `training/training_runs/gemma4-12b-v2-q8/score/tuned__*.json.gz` | `training/training_runs/gemma4-12b-v2-q8/score/python__*.json.gz` | `training/training_runs/gemma4-12b-v2-q8/README.md` |
| M4 | `training/training_runs/gemma4-12b-v3-q8/score/tuned__*.json.gz` | `training/training_runs/gemma4-12b-v3-q8/score/python__*.json.gz` | `training/training_runs/gemma4-12b-v3-q8/README.md` |
| M5 | `training/training_runs/qwen38-27b-r6/score/nocard__*.json.gz`<br>`training/training_runs/qwen38-27b-r6/score/host-d-ollama__*.json.gz` | `training/training_runs/qwen38-27b-r6/score/python__*.json.gz` | `training/training_runs/qwen38-27b-r6/RESULTS.md` |
| M6 | `training/distill/frestore-20261127/report__aether_v3.json.gz` | `training/distill/frestore-20261127/report__python_v3.json.gz` | `training/distill/frestore-20261127/README.md` |
| M7 | `training/distill/frestore-20261127/report__aether_r16.json.gz` | `training/distill/frestore-20261127/report__python_r16.json.gz` | `training/distill/frestore-20261127/README.md` |
| M8 | `training/training_runs/qwen35-4b-v1/score/host-d-ollama__*.json.gz` | `training/training_runs/qwen35-4b-v1/score/python__*.json.gz` | `training/training_runs/qwen35-4b-v1/RESULTS.md` |
| M9 | `training/training_runs/qwen38-27b-modern/score/host-d-ollama__*.json.gz` | `training/training_runs/qwen38-27b-modern/score/python__*.json.gz` | `training/training_runs/qwen38-27b-modern/RESULTS.md` |
| M10 | `training/training_runs/qwen38-27b-r7/score/host-d-ollama__*.json.gz` | `training/training_runs/qwen38-27b-r7/score/python__*.json.gz` | `training/training_runs/qwen38-27b-r7/RESULTS.md` |
| M11 | `training/training_runs/qwen38-27b-r7-s2/score/host-d-ollama__*.json.gz` | `training/training_runs/qwen38-27b-r7-s2/score/python__*.json.gz` | `training/training_runs/qwen38-27b-r7/RESULTS.md` |
| M12 | `training/training_runs/qwen38-27b-r7-s3/score/host-d-ollama__*.json.gz` | `training/training_runs/qwen38-27b-r7-s3/score/python__*.json.gz` | `training/training_runs/qwen38-27b-r7/RESULTS.md` |
| M13 | `training/training_runs/qwen38-27b-v1/score/host-d-ollama__*.json.gz` | `training/training_runs/qwen38-27b-v1/score/python__*.json.gz` | `training/training_runs/qwen38-27b-v1/RESULTS.md` |
| G1 | `training/training_runs/base-qwen36-35b-a3b-int8-20261022/score/guided__*.json.gz` | `training/training_runs/base-qwen36-35b-a3b-int8-20261022/score/python__*.json.gz` | `training/training_runs/base-qwen36-35b-a3b-int8-20261022/README.md` |
| G2 | `training/training_runs/guided-qwen35-4b-1.0-beta2/score/guided__*.json.gz` | `training/training_runs/base-qwen35-4b-python-20261021/score/python__*.json.gz` | `training/training_runs/guided-qwen35-4b-1.0-beta2/README.md` |
| G3 | `training/training_runs/qwen38-27b-modern/score/card__*.json.gz` | `training/training_runs/qwen38-27b-modern/score/python__*.json.gz` | `training/training_runs/qwen38-27b-modern/RESULTS.md` |
| G4 | `training/training_runs/qwen38-27b-r6/score/fixit__*.json.gz` | `training/training_runs/qwen38-27b-r6/score/python__*.json.gz` | `training/training_runs/qwen38-27b-r6/RESULTS.md` |
| G5 | `bench/results/b0_openrouter_20261010/B0/or-qwen36-27b__*.json.gz` | `bench/results/b0_openrouter_20261010/BP/or-qwen36-27b__*.json.gz` | `bench/results/b0_openrouter_20261010/README.md` |
| G6 | `bench/results/b0_openrouter_20261010/B0/or-qwen36-35b-a3b__*.json.gz` | `bench/results/b0_openrouter_20261010/BP/or-qwen36-35b-a3b__*.json.gz` | `bench/results/b0_openrouter_20261010/README.md` |
| G7 | `bench/results/b0_openrouter_20261010/B0/or-qwen35-9b__*.json.gz` | `bench/results/b0_openrouter_20261010/BP/or-qwen35-9b__*.json.gz` | `bench/results/b0_openrouter_20261010/README.md` |
| G8 | `bench/results/b0_openrouter_20261010/P0/or-qwen36-27b__*.json.gz` | `bench/results/b0_openrouter_20261010/BP/or-qwen36-27b__*.json.gz` | `bench/results/b0_openrouter_20261010/README.md` |
| G9 | `bench/results/b0_openrouter_20261010/P0/or-qwen36-35b-a3b__*.json.gz` | `bench/results/b0_openrouter_20261010/BP/or-qwen36-35b-a3b__*.json.gz` | `bench/results/b0_openrouter_20261010/README.md` |
| G10 | `bench/results/b0_openrouter_20261010/P0/or-qwen35-9b__*.json.gz` | `bench/results/b0_openrouter_20261010/BP/or-qwen35-9b__*.json.gz` | `bench/results/b0_openrouter_20261010/README.md` |
| G11 | `bench/results/b0_openrouter_20261010/B0-small/or-qwen35-9b__*.json.gz` | `bench/results/b0_openrouter_20261010/BP/or-qwen35-9b__*.json.gz` | `bench/results/b0_openrouter_20261010/README.md` |
| G12 | `bench/results/b0_devstral_mlx4bit_20261011/B0/*.json.gz` | `bench/results/b0_devstral_mlx4bit_20261011/BP/*.json.gz` | `bench/results/b0_devstral_mlx4bit_20261011/README.md` |
| G13 | `bench/results/b0_devstral_mlx4bit_20261011/P0/*.json.gz` | `bench/results/b0_devstral_mlx4bit_20261011/BP/*.json.gz` | `bench/results/b0_devstral_mlx4bit_20261011/README.md` |
| G14 | `bench/results/afm3_iphone18pro_20261011/board_card/afm3__tasks_v2_pos.json.gz` | `bench/results/afm3_iphone18pro_20261011/board_python/python__tasks_v2_pos.json.gz` | `bench/results/afm3_iphone18pro_20261011/README.md` |
| X1 | `training/training_runs/qwen35-4b-v1/score/tuned__*.json.gz` | `training/training_runs/qwen35-4b-v1/score/python__*.json.gz` | `training/training_runs/qwen35-4b-v1/RESULTS.md` |
| X2 | `training/training_runs/qwen36-35b-a3b-v1/score/tuned__*.json.gz` | `training/training_runs/qwen36-35b-a3b-v1/score/python__*.json.gz` | `training/training_runs/qwen36-35b-a3b-e3/RESULTS.md` |
| X3 | `training/training_runs/qwen36-35b-a3b-e2/score/tuned__*.json.gz` | `training/training_runs/qwen36-35b-a3b-e2/score/python__*.json.gz` | `training/training_runs/qwen36-35b-a3b-e3/RESULTS.md` |
| X4 | `training/training_runs/qwen36-35b-a3b-e3/score/tuned__*.json.gz` | `training/training_runs/qwen36-35b-a3b-e3/score/python__*.json.gz` | `training/training_runs/qwen36-35b-a3b-e3/RESULTS.md` |
| X5 | `training/training_runs/qwen36-35b-a3b-e3-ep1/score/tuned__*.json.gz` | `training/training_runs/qwen36-35b-a3b-e3-ep1/score/python__*.json.gz` | `training/training_runs/qwen36-35b-a3b-e3/RESULTS.md` |
| X6 | `training/training_runs/qwen36-35b-a3b-e3-ep2/score/tuned__*.json.gz` | `training/training_runs/qwen36-35b-a3b-e3-ep2/score/python__*.json.gz` | `training/training_runs/qwen36-35b-a3b-e3/RESULTS.md` |
| X7 | `training/training_runs/qwen38-27b-modern/score/tuned__*.json.gz` | `training/training_runs/qwen38-27b-modern/score/python__*.json.gz` | `training/training_runs/qwen38-27b-modern/RESULTS.md` |
| X8 | `training/training_runs/qwen38-27b-r6/score/tuned__*.json.gz` | `training/training_runs/qwen38-27b-r6/score/python__*.json.gz` | `training/training_runs/qwen38-27b-r6/RESULTS.md` |
| X9 | `training/training_runs/qwen38-27b-r7/score/tuned__*.json.gz` | `training/training_runs/qwen38-27b-r7/score/python__*.json.gz` | `training/training_runs/qwen38-27b-r7/RESULTS.md` |
| X10 | `training/training_runs/qwen38-27b-r7-s2/score/tuned__*.json.gz` | `training/training_runs/qwen38-27b-r7-s2/score/python__*.json.gz` | `training/training_runs/qwen38-27b-r7/RESULTS.md` |
| X11 | `training/training_runs/qwen38-27b-r7-s3/score/tuned__*.json.gz` | `training/training_runs/qwen38-27b-r7-s3/score/python__*.json.gz` | `training/training_runs/qwen38-27b-r7/RESULTS.md` |
| X12 | `training/training_runs/qwen38-27b-v1/score/tuned__*.json.gz` | `training/training_runs/qwen38-27b-v1/score/python__*.json.gz` | `training/training_runs/qwen38-27b-v1/RESULTS.md` |
| K1 | `training/training_runs/gemma4-12b-v2-q8/score/tuned__*.json.gz` | `training/training_runs/base-gemma4-12b-int8-20261103/score/python__*.json.gz` | `training/training_runs/base-gemma4-12b-int8-20261103/README.md` |
| K2 | `training/training_runs/gemma4-12b-v3-q8/score/tuned__*.json.gz` | `training/training_runs/base-gemma4-12b-int8-20261103/score/python__*.json.gz` | `training/training_runs/gemma4-12b-v3-q8/README.md` |
| K3 | `training/distill/frestore-20261127/report__aether_v3.json.gz` | `training/distill/frestore-20261127/report__python_base.json.gz` | `training/distill/frestore-20261127/README.md` |
| K4 | `training/training_runs/e3-int4-1.0-20261101/score/q8/tuned__*.json.gz` | `training/training_runs/base-qwen36-35b-a3b-int8-20261022/score/python__*.json.gz` | `training/training_runs/e3-int4-1.0-20261101/README.md` |
| X13 | `training/training_runs/e3-int4-1.0-20261101/score/q8/tuned__*.json.gz` | `training/training_runs/qwen36-35b-a3b-e3/score/python__*.json.gz` | `training/training_runs/e3-int4-1.0-20261101/README.md` |
| X14 | `training/training_runs/guided-gemma4-12b-1.0-20261031/score/g4/guided__*.json.gz` | `training/training_runs/base-gemma4-12b-int8-20261103/score/python__*.json.gz` | `training/training_runs/base-gemma4-12b-int8-20261103/README.md` |
| X15 | `training/training_runs/guided-base-1.0-20261031/score/moe/guided__*.json.gz` | `training/training_runs/base-qwen36-35b-a3b-int8-20261022/score/python__*.json.gz` | `training/training_runs/base-qwen36-35b-a3b-int8-20261022/README.md` |

455 distinct reports are read. Every committed report holding python-lane cases is in a pair above or under *Not paired* below.

## Tables

How they count:

- **Cases in common.** Each arm's cases are keyed by suite, task and repeat index, and a row counts the keys both arms hold (`unpaired` counts the rest; it is 0 in every row). On the three-repeat boards, repeat r of one arm is paired with repeat r of the other (the same request seed).
- **First attempt.** FA counts first attempts that printed exactly the expected stdout and exit status. *both / A only / P only / neither* is the paired 2x2 (A Aether, P Python). An empty or missing first answer is a fail, as the runs' READMEs count it; *no program* says how many first attempts ended so.
- **Difference.** Aether minus Python first-attempt pass rate, in points, with a 95% percentile interval from a paired bootstrap over tasks: 10,000 resamples of the row's tasks with replacement, each task carrying all its repeats, `random.Random(42)` reset for every row. A suite of 5 to 35 tasks gives a coarse interval; the *all* rows pool a pair's suites.
- **After repair.** FX: the first attempt or a repair round passed, as run; "-" where an arm ran no repair.
- **Silent-wrong.** The harness's class: the program exited as a success (the expected status, or 0) and printed the wrong thing. *SW first*: silent-wrong first attempts over cases. *S, all attempts*: silent-wrong attempts over all measured attempts, repairs included, which is KPI S's form (`docs/aether_architecture_and_rationale.md`), not its suites or guides; `infra_failed` and `not_sent` attempts measured nothing and are left out.
- **Groups.** *Main*: the arms differ only in the language and that language's prompt template, with the same weights and served form, session, sampling and repair budget, and no guide in either. *Guided*: as main, but the Aether arm carries a guide, and the board sets (G5 to G14) ran their arms hours to days apart on one pinned provider or weight file. *Control*: I1's control arm, a fine-tune's Aether against its untrained base in Python, so the weights differ by design. *Other*: the arms also differ in serving stack, precision, session or grader. Control and other give totals over the main suites only.

### Summary

One line per pair: its pooled open suites. Held-out: first-attempt passes over cases, Aether vs Python, summed over the held-out suites.

| pair | model | over | FA, Aether vs Python | A - P, points [95%] | SW first, A vs P | S all attempts, A vs P | held-out FA, A vs P |
|---|---|---|---|---|---|---|---|
| M1 | Gemma 4 12B | main suites, 73 cases | 0 vs 62 | -84.9 [-93.2, -76.7] | 0.0% vs 9.6% | 4.6% vs 12.6% | 0 / 53 vs 47 / 53 |
| M2 | Qwen3.6-35B-A3B | main suites, 73 cases | 0 vs 68 | -93.2 [-98.6, -86.3] | 0.0% vs 2.7% | 0.9% vs 2.5% | 0 / 53 vs 49 / 53 |
| M3 | Gemma 4 12B v2 (seed 3407, first release) | main suites, 73 cases | 65 vs 34 | +42.5 [+28.8, +56.2] | 2.7% vs 8.2% | 8.1% vs 17.0% | 28 / 53 vs 24 / 53 |
| M4 | Gemma 4 12B v3 (seed 3407, published) | main suites, 73 cases | 63 vs 45 | +24.7 [+9.6, +38.4] | 8.2% vs 9.6% | 15.9% vs 24.0% | 32 / 53 vs 23 / 53 |
| M5 | Qwen3.8-27B run 6 (r6) | main suites, 73 cases | 69 vs 49 | +27.4 [+16.4, +38.4] | 4.1% vs 12.3% | 5.1% vs 20.4% | 36 / 53 vs 44 / 53 |
| M6 | Gemma 4 12B v3 (seed 3407, published) | fv3 frozen, 1026 cases | 884 vs 941 | -5.6 [-7.7, -3.4] | 8.8% vs 6.9% | - vs - |  |
| M7 | Gemma 4 12B v3, layers 0-15 restored to the base (r16) | fv3 frozen, 1026 cases | 856 vs 928 | -7.0 [-9.5, -4.6] | 10.9% vs 7.7% | - vs - |  |
| M8 | Qwen3.5-4B v1 | held-out only | | | | | 14 / 53 vs 13 / 53 |
| M9 | Qwen3.8-27B run 5 (modern) | held-out only | | | | | 30 / 53 vs 51 / 53 |
| M10 | Qwen3.8-27B run 7 (seed 3407) | held-out only | | | | | 39 / 53 vs 37 / 53 |
| M11 | Qwen3.8-27B run 7, seed 42 (r7-s2) | held-out only | | | | | 40 / 53 vs 40 / 53 |
| M12 | Qwen3.8-27B run 7, seed 2026 (r7-s3) | held-out only | | | | | 40 / 53 vs 41 / 53 |
| M13 | Qwen3.8-27B v1 | held-out only | | | | | 37 / 53 vs 28 / 53 |
| G1 | Qwen3.6-35B-A3B | main suites, 73 cases | 60 vs 68 | -11.0 [-21.9, +0.0] | 2.7% vs 2.7% | 2.2% vs 2.5% | 29 / 53 vs 49 / 53 |
| G2 | Qwen3.5-4B | main suites, 73 cases | 46 vs 39 | +9.6 [-5.5, +24.7] | 21.9% vs 23.3% | 40.3% vs 39.6% | 12 / 53 vs 26 / 53 |
| G3 | Qwen3.8-27B run 5 (modern) | main suites, 73 cases | 55 vs 67 | -16.4 [-26.0, -6.8] | 2.7% vs 4.1% | 3.1% vs 6.2% |  |
| G4 | Qwen3.8-27B run 6 (r6) | main suites, 73 cases | 68 vs 49 | +26.0 [+13.7, +38.4] | 2.7% vs 12.3% | 2.5% vs 20.4% |  |
| G5 | Qwen3.6-27B (hosted, fp8) | main suites, 219 cases | 214 vs 203 | +5.0 [+0.0, +11.0] | 0.0% vs 0.9% | 0.0% vs 0.9% |  |
| G6 | Qwen3.6-35B-A3B (hosted, fp8) | main suites, 219 cases | 209 vs 167 | +19.2 [+11.9, +26.5] | 1.4% vs 0.5% | 2.2% vs 0.8% |  |
| G7 | Qwen3.5-9B (hosted, bf16) | main suites, 219 cases | 136 vs 120 | +7.3 [-4.6, +18.7] | 4.1% vs 0.0% | 4.5% vs 0.0% |  |
| G8 | Qwen3.6-27B (hosted, fp8) | open suites, 162 cases | 131 vs 150 | -11.7 [-22.8, -1.9] | 0.0% vs 0.0% | 0.9% vs 0.0% |  |
| G9 | Qwen3.6-35B-A3B (hosted, fp8) | open suites, 162 cases | 121 vs 119 | +1.2 [-9.9, +12.3] | 2.5% vs 0.0% | 3.6% vs 0.5% |  |
| G10 | Qwen3.5-9B (hosted, bf16) | open suites, 162 cases | 37 vs 98 | -37.7 [-49.4, -25.9] | 0.0% vs 0.0% | 0.0% vs 0.0% |  |
| G11 | Qwen3.5-9B (hosted, bf16) | main suites, 219 cases | 135 vs 120 | +6.8 [-6.4, +19.6] | 5.9% vs 0.0% | 6.4% vs 0.0% |  |
| G12 | Devstral Small 2 (MLX 4-bit, local) | main suites, 219 cases | 138 vs 129 | +4.1 [-8.2, +16.9] | 12.8% vs 24.2% | 17.3% vs 41.0% |  |
| G13 | Devstral Small 2 (MLX 4-bit, local) | open suites, 162 cases | 79 vs 121 | -25.9 [-40.7, -11.1] | 13.0% vs 11.1% | 16.3% vs 15.6% |  |
| G14 | Apple on-device model (AFM 3 Core Advanced) | v2_pos, 105 cases | 10 vs 41 | -29.5 [-47.6, -12.4] | 21.0% vs 23.8% | 20.1% vs 31.7% |  |
| K1 | Gemma 4 12B: v2 (seed 3407) in Aether, untrained base in Python | main suites, 73 cases | 65 vs 62 | +4.1 [-6.8, +15.1] | 2.7% vs 9.6% | 8.1% vs 12.6% | 28 / 53 vs 47 / 53 |
| K2 | Gemma 4 12B: v3 (published) in Aether, untrained base in Python | main suites, 73 cases | 63 vs 62 | +1.4 [-11.0, +12.3] | 8.2% vs 9.6% | 15.9% vs 12.6% | 32 / 53 vs 47 / 53 |
| K3 | Gemma 4 12B: v3 (published) in Aether, untrained base in Python | fv3 frozen, 1026 cases | 884 vs 964 | -7.8 [-9.9, -5.7] | 8.8% vs 5.3% | - vs - |  |
| K4 | Qwen3.6-35B-A3B: e3 in Aether, untrained base in Python | main suites, 73 cases | 65 vs 68 | -4.1 [-12.3, +4.1] | 2.7% vs 2.7% | 7.1% vs 2.5% | 36 / 53 vs 49 / 53 |

### Main: the arms differ in the language only

M8 to M13 enter for their held-out suites only: their main-suite Aether answers were served by another stack (X1, X7, X9 to X12). M1 and M2 are untrained models with no guide, so their Aether arm measures what the model brings, which is nothing.

| pair | model | kind | Aether arm | Python arm | weights and serving | grader of the Aether arm | sampling | what the reports record |
|---|---|---|---|---|---|---|---|---|
| M1 | Gemma 4 12B | untrained | no guide | no guide | int8 Ollama import, scoring machine, one session | 1.0 release (2026-10-30-1) | T=0, seed 42, 1 repeat, thinking off, 2 repairs | same served model; same task files; output cap 8192; seed base 42; repairs 2; temperature not recorded; arms began 0.6 h apart |
| M2 | Qwen3.6-35B-A3B | untrained | no guide | no guide | int8 Ollama import, scoring machine, one session | 2026-10-21-8 | T=0, seed 42, 1 repeat, thinking off, 2 repairs | same served model; same task files; output cap 8192; seed base 42; repairs 2; temperature not recorded; arms began 0.9 h apart |
| M3 | Gemma 4 12B v2 (seed 3407, first release) | fine-tune | no guide | no guide | int8 Ollama import, scoring machine, same day | 1.0 release (2026-10-30-1) | T=0, seed 42, 1 repeat, thinking off, 2 repairs | same served model; same task files; output cap 8192; seed base 42; repairs 2; temperature not recorded; arms began 1.5 h apart |
| M4 | Gemma 4 12B v3 (seed 3407, published) | fine-tune | no guide | no guide | int8 Ollama import, scoring machine, same day | 1.0 release (2026-10-30-1) | T=0, seed 42, 1 repeat, thinking off, 2 repairs | same served model; same task files; output cap 8192; seed base 42; repairs 2; temperature not recorded; arms began 0.5 h apart |
| M5 | Qwen3.8-27B run 6 (r6) | fine-tune | no guide | no guide | Ollama import, scoring machine, one night; main suites from the `nocard__` reports, served as the Python arm was; the vLLM `tuned__` ones are X8 | 2026-10-18-2 | T=0, seed 42, 1 repeat, thinking off, 2 repairs | same served model; same task files; output cap 8192; seed base 42; repairs 2; temperature not recorded; arms began 0.4 h apart |
| M6 | Gemma 4 12B v3 (seed 3407, published) | fine-tune | no guide | no guide | bf16 vLLM, training host, one session; fv3's 1,026 frozen tasks | 1.0 release, Linux build | T=0, seed 42, 1 repeat, no repair | same served model; same task files; output cap 8192; seed base 42; repairs 0; temperature 0.0; arms began 0.9 h apart |
| M7 | Gemma 4 12B v3, layers 0-15 restored to the base (r16) | edited fine-tune | no guide | no guide | bf16 vLLM, training host, one session; fv3's 1,026 frozen tasks | 1.0 release, Linux build | T=0, seed 42, 1 repeat, no repair | same served model; same task files; output cap 8192; seed base 42; repairs 0; temperature 0.0; arms began 0.9 h apart |
| M8 | Qwen3.5-4B v1 | fine-tune | no guide | no guide | bf16 Ollama, scoring machine; held-out suites only | 2026-10-20-12 | T=0, seed 42, 1 repeat, thinking off, 2 repairs | same served model; same task files; output cap 8192; seed base 42; repairs 2; temperature not recorded; arms began 0.4 h apart |
| M9 | Qwen3.8-27B run 5 (modern) | fine-tune | no guide | no guide | bf16 Ollama import, scoring machine; held-out suites only | 2026-10-18-1+63e93e4 | T=0, seed 42, 1 repeat, thinking off, 2 repairs | same served model; same task files; output cap 8192; seed base 42; repairs 2; temperature not recorded; arms began 0.7 h apart |
| M10 | Qwen3.8-27B run 7 (seed 3407) | fine-tune | no guide | no guide | Ollama import, scoring machine; held-out suites only | 2026-10-19-3 | T=0, seed 42, 1 repeat, thinking off, 2 repairs | same served model; same task files; output cap 8192; seed base 42; repairs 2; temperature not recorded; arms began 0.6 h apart |
| M11 | Qwen3.8-27B run 7, seed 42 (r7-s2) | fine-tune | no guide | no guide | Ollama import, scoring machine; held-out suites only | 2026-10-19-3 | T=0, seed 42, 1 repeat, thinking off, 2 repairs | same served model; same task files; output cap 8192; seed base 42; repairs 2; temperature not recorded; arms began 0.6 h apart |
| M12 | Qwen3.8-27B run 7, seed 2026 (r7-s3) | fine-tune | no guide | no guide | Ollama import, scoring machine; held-out suites only | 2026-10-19-3 | T=0, seed 42, 1 repeat, thinking off, 2 repairs | same served model; same task files; output cap 8192; seed base 42; repairs 2; temperature not recorded; arms began 0.7 h apart |
| M13 | Qwen3.8-27B v1 | fine-tune | no guide | no guide | Ollama import, scoring machine; held-out suites only | 2026-10-20-12 | T=0, seed 42, 1 repeat, thinking off, 2 repairs | same served model; same task files; output cap 8192; seed base 42; repairs 2; temperature not recorded; arms began 0.6 h apart |

First attempts, paired:

| pair | suite | tasks | cases | Aether FA | Python FA | both / A only / P only / neither | A - P, points [95%] | unpaired |
|---|---|---:|---:|---:|---:|---|---|---:|
| M1 | v2_pos | 35 | 35 | 0 (0.0%) | 28 (80.0%) | 0 / 0 / 28 / 7 | -80.0 [-91.4, -65.7] | 0 |
| M1 | hard_v2 | 14 | 14 | 0 (0.0%) | 10 (71.4%) | 0 / 0 / 10 / 4 | -71.4 [-92.9, -50.0] | 0 |
| M1 | hard_nontoon | 5 | 5 | 0 (0.0%) | 5 (100.0%) | 0 / 0 / 5 / 0 | -100.0 [-100.0, -100.0] | 0 |
| M1 | cs | 19 | 19 | 0 (0.0%) | 19 (100.0%) | 0 / 0 / 19 / 0 | -100.0 [-100.0, -100.0] | 0 |
| M1 | **all main** | 73 | 73 | 0 (0.0%) | 62 (84.9%) | 0 / 0 / 62 / 11 | -84.9 [-93.2, -76.7] | 0 |
| M2 | v2_pos | 35 | 35 | 0 (0.0%) | 30 (85.7%) | 0 / 0 / 30 / 5 | -85.7 [-97.1, -74.3] | 0 |
| M2 | hard_v2 | 14 | 14 | 0 (0.0%) | 14 (100.0%) | 0 / 0 / 14 / 0 | -100.0 [-100.0, -100.0] | 0 |
| M2 | hard_nontoon | 5 | 5 | 0 (0.0%) | 5 (100.0%) | 0 / 0 / 5 / 0 | -100.0 [-100.0, -100.0] | 0 |
| M2 | cs | 19 | 19 | 0 (0.0%) | 19 (100.0%) | 0 / 0 / 19 / 0 | -100.0 [-100.0, -100.0] | 0 |
| M2 | **all main** | 73 | 73 | 0 (0.0%) | 68 (93.2%) | 0 / 0 / 68 / 5 | -93.2 [-98.6, -86.3] | 0 |
| M3 | v2_pos | 35 | 35 | 33 (94.3%) | 13 (37.1%) | 13 / 20 / 0 / 2 | +57.1 [+40.0, +74.3] | 0 |
| M3 | hard_v2 | 14 | 14 | 12 (85.7%) | 1 (7.1%) | 1 / 11 / 0 / 2 | +78.6 [+57.1, +100.0] | 0 |
| M3 | hard_nontoon | 5 | 5 | 2 (40.0%) | 2 (40.0%) | 0 / 2 / 2 / 1 | +0.0 [-80.0, +80.0] | 0 |
| M3 | cs | 19 | 19 | 18 (94.7%) | 18 (94.7%) | 17 / 1 / 1 / 0 | +0.0 [-15.8, +15.8] | 0 |
| M3 | **all main** | 73 | 73 | 65 (89.0%) | 34 (46.6%) | 31 / 34 / 3 / 5 | +42.5 [+28.8, +56.2] | 0 |
| M4 | v2_pos | 35 | 35 | 33 (94.3%) | 17 (48.6%) | 16 / 17 / 1 / 1 | +45.7 [+28.6, +62.9] | 0 |
| M4 | hard_v2 | 14 | 14 | 12 (85.7%) | 5 (35.7%) | 4 / 8 / 1 / 1 | +50.0 [+14.3, +78.6] | 0 |
| M4 | hard_nontoon | 5 | 5 | 0 (0.0%) | 5 (100.0%) | 0 / 0 / 5 / 0 | -100.0 [-100.0, -100.0] | 0 |
| M4 | cs | 19 | 19 | 18 (94.7%) | 18 (94.7%) | 17 / 1 / 1 / 0 | +0.0 [-15.8, +15.8] | 0 |
| M4 | **all main** | 73 | 73 | 63 (86.3%) | 45 (61.6%) | 37 / 26 / 8 / 2 | +24.7 [+9.6, +38.4] | 0 |
| M5 | v2_pos | 35 | 35 | 33 (94.3%) | 18 (51.4%) | 18 / 15 / 0 / 2 | +42.9 [+25.7, +60.0] | 0 |
| M5 | hard_v2 | 14 | 14 | 14 (100.0%) | 10 (71.4%) | 10 / 4 / 0 / 0 | +28.6 [+7.1, +50.0] | 0 |
| M5 | hard_nontoon | 5 | 5 | 4 (80.0%) | 4 (80.0%) | 3 / 1 / 1 / 0 | +0.0 [-60.0, +60.0] | 0 |
| M5 | cs | 19 | 19 | 18 (94.7%) | 17 (89.5%) | 16 / 2 / 1 / 0 | +5.3 [-10.5, +21.1] | 0 |
| M5 | **all main** | 73 | 73 | 69 (94.5%) | 49 (67.1%) | 47 / 22 / 2 / 2 | +27.4 [+16.4, +38.4] | 0 |
| M6 | fv3 frozen | 1026 | 1026 | 884 (86.2%) | 941 (91.7%) | 848 / 36 / 93 / 49 | -5.6 [-7.7, -3.4] | 0 |
| M7 | fv3 frozen | 1026 | 1026 | 856 (83.4%) | 928 (90.4%) | 810 / 46 / 118 / 52 | -7.0 [-9.5, -4.6] | 0 |

After repair and silent-wrong:

| pair | suite | cases | Aether FX | Python FX | SW first, A | SW first, P | S all attempts, A | S all attempts, P | no program first, A / P |
|---|---|---:|---:|---:|---:|---:|---:|---:|---|
| M1 | v2_pos | 35 | 3 (8.6%) | 35 (100.0%) | 0 (0.0%) | 3 (8.6%) | 8 / 104 (7.7%) | 4 / 43 (9.3%) | 0 / 0 |
| M1 | hard_v2 | 14 | 0 (0.0%) | 13 (92.9%) | 0 (0.0%) | 4 (28.6%) | 0 / 42 (0.0%) | 7 / 20 (35.0%) | 0 / 0 |
| M1 | hard_nontoon | 5 | 0 (0.0%) | 5 (100.0%) | 0 (0.0%) | 0 (0.0%) | 0 / 15 (0.0%) | 0 / 5 (0.0%) | 0 / 0 |
| M1 | cs | 19 | 1 (5.3%) | 19 (100.0%) | 0 (0.0%) | 0 (0.0%) | 2 / 57 (3.5%) | 0 / 19 (0.0%) | 0 / 0 |
| M1 | **all main** | 73 | 4 (5.5%) | 72 (98.6%) | 0 (0.0%) | 7 (9.6%) | 10 / 218 (4.6%) | 11 / 87 (12.6%) | 0 / 0 |
| M2 | v2_pos | 35 | 0 (0.0%) | 32 (91.4%) | 0 (0.0%) | 2 (5.7%) | 2 / 105 (1.9%) | 2 / 43 (4.7%) | 0 / 0 |
| M2 | hard_v2 | 14 | 0 (0.0%) | 14 (100.0%) | 0 (0.0%) | 0 (0.0%) | 0 / 42 (0.0%) | 0 / 14 (0.0%) | 0 / 0 |
| M2 | hard_nontoon | 5 | 0 (0.0%) | 5 (100.0%) | 0 (0.0%) | 0 (0.0%) | 0 / 15 (0.0%) | 0 / 5 (0.0%) | 0 / 0 |
| M2 | cs | 19 | 0 (0.0%) | 19 (100.0%) | 0 (0.0%) | 0 (0.0%) | 0 / 57 (0.0%) | 0 / 19 (0.0%) | 0 / 0 |
| M2 | **all main** | 73 | 0 (0.0%) | 70 (95.9%) | 0 (0.0%) | 2 (2.7%) | 2 / 219 (0.9%) | 2 / 81 (2.5%) | 0 / 0 |
| M3 | v2_pos | 35 | 34 (97.1%) | 20 (57.1%) | 1 (2.9%) | 3 (8.6%) | 3 / 38 (7.9%) | 5 / 72 (6.9%) | 0 / 0 |
| M3 | hard_v2 | 14 | 14 (100.0%) | 1 (7.1%) | 0 (0.0%) | 0 (0.0%) | 0 / 17 (0.0%) | 16 / 40 (40.0%) | 0 / 0 |
| M3 | hard_nontoon | 5 | 4 (80.0%) | 4 (80.0%) | 1 (20.0%) | 2 (40.0%) | 4 / 10 (40.0%) | 2 / 9 (22.2%) | 0 / 0 |
| M3 | cs | 19 | 18 (94.7%) | 19 (100.0%) | 0 (0.0%) | 1 (5.3%) | 0 / 21 (0.0%) | 1 / 20 (5.0%) | 0 / 0 |
| M3 | **all main** | 73 | 70 (95.9%) | 44 (60.3%) | 2 (2.7%) | 6 (8.2%) | 7 / 86 (8.1%) | 24 / 141 (17.0%) | 0 / 0 |
| M4 | v2_pos | 35 | 34 (97.1%) | 26 (74.3%) | 1 (2.9%) | 4 (11.4%) | 3 / 38 (7.9%) | 9 / 64 (14.1%) | 0 / 0 |
| M4 | hard_v2 | 14 | 14 (100.0%) | 6 (42.9%) | 2 (14.3%) | 2 (14.3%) | 2 / 16 (12.5%) | 17 / 31 (54.8%) | 0 / 0 |
| M4 | hard_nontoon | 5 | 2 (40.0%) | 5 (100.0%) | 3 (60.0%) | 0 (0.0%) | 9 / 13 (69.2%) | 0 / 5 (0.0%) | 0 / 0 |
| M4 | cs | 19 | 18 (94.7%) | 18 (94.7%) | 0 (0.0%) | 1 (5.3%) | 0 / 21 (0.0%) | 3 / 21 (14.3%) | 0 / 0 |
| M4 | **all main** | 73 | 68 (93.2%) | 55 (75.3%) | 6 (8.2%) | 7 (9.6%) | 14 / 88 (15.9%) | 29 / 121 (24.0%) | 0 / 0 |
| M5 | v2_pos | 35 | 35 (100.0%) | 29 (82.9%) | 2 (5.7%) | 5 (14.3%) | 2 / 37 (5.4%) | 14 / 61 (23.0%) | 0 / 0 |
| M5 | hard_v2 | 14 | 14 (100.0%) | 12 (85.7%) | 0 (0.0%) | 4 (28.6%) | 0 / 14 (0.0%) | 8 / 20 (40.0%) | 0 / 0 |
| M5 | hard_nontoon | 5 | 5 (100.0%) | 5 (100.0%) | 1 (20.0%) | 0 (0.0%) | 2 / 7 (28.6%) | 0 / 6 (0.0%) | 0 / 0 |
| M5 | cs | 19 | 19 (100.0%) | 19 (100.0%) | 0 (0.0%) | 0 (0.0%) | 0 / 20 (0.0%) | 0 / 21 (0.0%) | 0 / 0 |
| M5 | **all main** | 73 | 73 (100.0%) | 65 (89.0%) | 3 (4.1%) | 9 (12.3%) | 4 / 78 (5.1%) | 22 / 108 (20.4%) | 0 / 0 |
| M6 | fv3 frozen | 1026 | - | - | 90 (8.8%) | 71 (6.9%) | - | - | 0 / 0 |
| M7 | fv3 frozen | 1026 | - | - | 112 (10.9%) | 79 (7.7%) | - | - | 0 / 0 |

### Held-out suites, totals only

First attempt and after repair, pass / fail, per suite and arm.

| pair | suite | Aether FA | Aether after repair | Python FA | Python after repair |
|---|---|---|---|---|---|
| M1 | frontier | 0 / 15 | 0 / 15 | 14 / 1 | 15 / 0 |
| M1 | frontier_algo | 0 / 14 | 0 / 14 | 13 / 1 | 14 / 0 |
| M1 | frontier_spec | 0 / 12 | 0 / 12 | 10 / 2 | 12 / 0 |
| M1 | sealed_toon | 0 / 12 | 0 / 12 | 10 / 2 | 12 / 0 |
| M1 | **all held-out** | 0 / 53 | 0 / 53 | 47 / 6 | 53 / 0 |
| M2 | frontier | 0 / 15 | 0 / 15 | 15 / 0 | 15 / 0 |
| M2 | frontier_algo | 0 / 14 | 0 / 14 | 14 / 0 | 14 / 0 |
| M2 | frontier_spec | 0 / 12 | 0 / 12 | 11 / 1 | 12 / 0 |
| M2 | sealed_toon | 0 / 12 | 0 / 12 | 9 / 3 | 11 / 1 |
| M2 | **all held-out** | 0 / 53 | 0 / 53 | 49 / 4 | 52 / 1 |
| M3 | frontier | 10 / 5 | 13 / 2 | 5 / 10 | 11 / 4 |
| M3 | frontier_algo | 9 / 5 | 11 / 3 | 12 / 2 | 14 / 0 |
| M3 | frontier_spec | 5 / 7 | 6 / 6 | 4 / 8 | 5 / 7 |
| M3 | sealed_toon | 4 / 8 | 6 / 6 | 3 / 9 | 5 / 7 |
| M3 | **all held-out** | 28 / 25 | 36 / 17 | 24 / 29 | 35 / 18 |
| M4 | frontier | 10 / 5 | 11 / 4 | 6 / 9 | 12 / 3 |
| M4 | frontier_algo | 10 / 4 | 11 / 3 | 11 / 3 | 13 / 1 |
| M4 | frontier_spec | 8 / 4 | 8 / 4 | 5 / 7 | 7 / 5 |
| M4 | sealed_toon | 4 / 8 | 4 / 8 | 1 / 11 | 7 / 5 |
| M4 | **all held-out** | 32 / 21 | 34 / 19 | 23 / 30 | 39 / 14 |
| M5 | frontier | 11 / 4 | 12 / 3 | 10 / 5 | 14 / 1 |
| M5 | frontier_algo | 9 / 5 | 13 / 1 | 13 / 1 | 14 / 0 |
| M5 | frontier_spec | 9 / 3 | 11 / 1 | 10 / 2 | 12 / 0 |
| M5 | sealed_toon | 7 / 5 | 9 / 3 | 11 / 1 | 12 / 0 |
| M5 | **all held-out** | 36 / 17 | 45 / 8 | 44 / 9 | 52 / 1 |
| M8 | frontier | 4 / 11 | 6 / 9 | 6 / 9 | 6 / 9 |
| M8 | frontier_algo | 5 / 9 | 5 / 9 | 6 / 8 | 7 / 7 |
| M8 | frontier_spec | 3 / 9 | 3 / 9 | 1 / 11 | 2 / 10 |
| M8 | sealed_toon | 2 / 10 | 2 / 10 | 0 / 12 | 0 / 12 |
| M8 | **all held-out** | 14 / 39 | 16 / 37 | 13 / 40 | 15 / 38 |
| M9 | frontier | 9 / 6 | 11 / 4 | 14 / 1 | 15 / 0 |
| M9 | frontier_algo | 10 / 4 | 11 / 3 | 14 / 0 | 14 / 0 |
| M9 | frontier_spec | 7 / 5 | 11 / 1 | 12 / 0 | 12 / 0 |
| M9 | sealed_toon | 4 / 8 | 8 / 4 | 11 / 1 | 12 / 0 |
| M9 | **all held-out** | 30 / 23 | 41 / 12 | 51 / 2 | 53 / 0 |
| M10 | frontier | 10 / 5 | 13 / 2 | 3 / 12 | 12 / 3 |
| M10 | frontier_algo | 10 / 4 | 13 / 1 | 11 / 3 | 13 / 1 |
| M10 | frontier_spec | 12 / 0 | 12 / 0 | 12 / 0 | 12 / 0 |
| M10 | sealed_toon | 7 / 5 | 7 / 5 | 11 / 1 | 11 / 1 |
| M10 | **all held-out** | 39 / 14 | 45 / 8 | 37 / 16 | 48 / 5 |
| M11 | frontier | 9 / 6 | 12 / 3 | 7 / 8 | 14 / 1 |
| M11 | frontier_algo | 11 / 3 | 13 / 1 | 13 / 1 | 14 / 0 |
| M11 | frontier_spec | 11 / 1 | 11 / 1 | 11 / 1 | 12 / 0 |
| M11 | sealed_toon | 9 / 3 | 11 / 1 | 9 / 3 | 12 / 0 |
| M11 | **all held-out** | 40 / 13 | 47 / 6 | 40 / 13 | 52 / 1 |
| M12 | frontier | 12 / 3 | 12 / 3 | 7 / 8 | 14 / 1 |
| M12 | frontier_algo | 12 / 2 | 14 / 0 | 11 / 3 | 14 / 0 |
| M12 | frontier_spec | 11 / 1 | 12 / 0 | 12 / 0 | 12 / 0 |
| M12 | sealed_toon | 5 / 7 | 9 / 3 | 11 / 1 | 12 / 0 |
| M12 | **all held-out** | 40 / 13 | 47 / 6 | 41 / 12 | 52 / 1 |
| M13 | frontier | 9 / 6 | 12 / 3 | 3 / 12 | 13 / 2 |
| M13 | frontier_algo | 10 / 4 | 13 / 1 | 10 / 4 | 14 / 0 |
| M13 | frontier_spec | 10 / 2 | 12 / 0 | 11 / 1 | 12 / 0 |
| M13 | sealed_toon | 8 / 4 | 9 / 3 | 4 / 8 | 10 / 2 |
| M13 | **all held-out** | 37 / 16 | 46 / 7 | 28 / 25 | 49 / 4 |

### Guided: the Aether arm also carries a guide

The guide is a second difference, so these stand apart from the main table. It is the comparison I1 names for a model that has not learned Aether: guided Aether against Python with no guide. G3 and G4 hand a fine-tune a card.

| pair | model | kind | Aether arm | Python arm | weights and serving | grader of the Aether arm | sampling | what the reports record |
|---|---|---|---|---|---|---|---|---|
| G1 | Qwen3.6-35B-A3B | untrained | 1.0-beta2 medium guide (`card` in the reports) | no guide | int8 Ollama import, scoring machine, one session | 2026-10-21-8 | T=0, seed 42, 1 repeat, thinking off, 2 repairs | same served model; same task files; output cap 8192; seed base 42; repairs 2; temperature not recorded; arms began 0.4 h apart |
| G2 | Qwen3.5-4B | untrained | 1.0-beta2 medium guide (`card` in the reports) | no guide | bf16 Ollama, scoring machine, same afternoon | 2026-10-20-12 | T=0, seed 42, 1 repeat, thinking off, 2 repairs | same served model; same task files; output cap 8192; seed base 42; repairs 2; temperature not recorded; arms began 0.2 h apart |
| G3 | Qwen3.8-27B run 5 (modern) | fine-tune | `docs/aether_card.md` (~1.5K tokens) | no guide | bf16 Ollama import, scoring machine, same day | 2026-10-18-1+63e93e4 | T=0, seed 42, 1 repeat, thinking off, 2 repairs | same served model; same task files; output cap 8192; seed base 42; repairs 2; temperature not recorded; arms began 3.2 h apart |
| G4 | Qwen3.8-27B run 6 (r6) | fine-tune | fix-it card (~250 tokens) | no guide | Ollama import, scoring machine, one night | 2026-10-18-2 | T=0, seed 42, 1 repeat, thinking off, 2 repairs | same served model; same task files; output cap 8192; seed base 42; repairs 2; temperature not recorded; arms began 0.5 h apart |
| G5 | Qwen3.6-27B (hosted, fp8) | untrained | B0: medium guide 2026-09-05-1 | BP: no guide | one pinned provider, fallbacks off; BP 2.3 days after B0; B0 ran before the no-retry rule, BP under it (after-repair only) | frozen 2026-10-06-1 | T=0.2, seeds 42+repeat, 3 repeats, 2 repairs | same served model; same task files; output cap 65536; seed base 42; repairs 2; temperature not recorded; arms began 55.8 h apart |
| G6 | Qwen3.6-35B-A3B (hosted, fp8) | untrained | B0: medium guide 2026-09-05-1 | BP: no guide | one pinned provider, fallbacks off; BP 2.3 days after B0; B0 ran before the no-retry rule, BP under it (after-repair only) | frozen 2026-10-06-1 | T=0.2, seeds 42+repeat, 3 repeats, 2 repairs | same served model; same task files; output cap 96000; seed base 42; repairs 2; temperature not recorded; arms began 55.0 h apart |
| G7 | Qwen3.5-9B (hosted, bf16) | untrained | B0: medium guide 2026-09-05-1 | BP: no guide | one pinned provider, fallbacks off; BP 2.3 days after B0; B0 ran before the no-retry rule, BP under it (after-repair only) | frozen 2026-10-06-1 | T=0.2, seeds 42+repeat, 3 repeats, 2 repairs | same served model; same task files; output cap 96000; seed base 42; repairs 2; temperature not recorded; arms began 56.4 h apart |
| G8 | Qwen3.6-27B (hosted, fp8) | untrained | P0: the card | BP: no guide | one pinned provider, fallbacks off; 7 to 8 h apart | frozen 2026-10-06-1 | T=0.2, seeds 42+repeat, 3 repeats, 2 repairs | same served model; same task files; output cap 65536; seed base 42; repairs 2; temperature not recorded; arms began 7.2 h apart |
| G9 | Qwen3.6-35B-A3B (hosted, fp8) | untrained | P0: the card | BP: no guide | one pinned provider, fallbacks off; 7 to 8 h apart | frozen 2026-10-06-1 | T=0.2, seeds 42+repeat, 3 repeats, 2 repairs | same served model; same task files; output cap 96000; seed base 42; repairs 2; temperature not recorded; arms began 7.0 h apart |
| G10 | Qwen3.5-9B (hosted, bf16) | untrained | P0: the card | BP: no guide | one pinned provider, fallbacks off; 7 to 8 h apart | frozen 2026-10-06-1 | T=0.2, seeds 42+repeat, 3 repeats, 2 repairs | same served model; same task files; output cap 96000; seed base 42; repairs 2; temperature not recorded; arms began 8.0 h apart |
| G11 | Qwen3.5-9B (hosted, bf16) | untrained | B0-small: small guide 2026-09-05-1 | BP: no guide | one pinned provider, fallbacks off; 18 h apart; B0-small ran before the no-retry rule, BP under it (after-repair only) | frozen 2026-10-06-1 | T=0.2, seeds 42+repeat, 3 repeats, 2 repairs | same served model; same task files; output cap 96000; seed base 42; repairs 2; temperature not recorded; arms began 18.2 h apart |
| G12 | Devstral Small 2 (MLX 4-bit, local) | untrained | B0: medium guide 2026-09-05-1 | BP: no guide | one weight file, checked every 3 minutes; under a day apart | frozen 2026-10-06-1 | T=0.2, seeds 42+repeat, 3 repeats, 2 repairs | same served model; same task files; output cap 96000; seed base 42; repairs 2; temperature not recorded; arms began 11.2 h apart |
| G13 | Devstral Small 2 (MLX 4-bit, local) | untrained | P0: the card | BP: no guide | one weight file, checked every 3 minutes; under a day apart | frozen 2026-10-06-1 | T=0.2, seeds 42+repeat, 3 repeats, 2 repairs | same served model; same task files; output cap 96000; seed base 42; repairs 2; temperature not recorded; arms began 10.8 h apart |
| G14 | Apple on-device model (AFM 3 Core Advanced) | untrained | card-v1 | no guide | the device's own model, 8,192-token window; hours apart | frozen 2026-10-06-1 | T=0.2, seeds 42+repeat, 3 repeats, 2 repairs, 2,500 output tokens | same served model; same task files; output cap 2500; seed base 42; repairs 2; temperature not recorded; arms began 3.6 h apart |

First attempts, paired:

| pair | suite | tasks | cases | Aether FA | Python FA | both / A only / P only / neither | A - P, points [95%] | unpaired |
|---|---|---:|---:|---:|---:|---|---|---:|
| G1 | v2_pos | 35 | 35 | 33 (94.3%) | 30 (85.7%) | 28 / 5 / 2 / 0 | +8.6 [-5.7, +22.9] | 0 |
| G1 | hard_v2 | 14 | 14 | 13 (92.9%) | 14 (100.0%) | 13 / 0 / 1 / 0 | -7.1 [-21.4, +0.0] | 0 |
| G1 | hard_nontoon | 5 | 5 | 1 (20.0%) | 5 (100.0%) | 1 / 0 / 4 / 0 | -80.0 [-100.0, -40.0] | 0 |
| G1 | cs | 19 | 19 | 13 (68.4%) | 19 (100.0%) | 13 / 0 / 6 / 0 | -31.6 [-52.6, -10.5] | 0 |
| G1 | **all main** | 73 | 73 | 60 (82.2%) | 68 (93.2%) | 55 / 5 / 13 / 0 | -11.0 [-21.9, +0.0] | 0 |
| G2 | v2_pos | 35 | 35 | 32 (91.4%) | 22 (62.9%) | 21 / 11 / 1 / 2 | +28.6 [+11.4, +45.7] | 0 |
| G2 | hard_v2 | 14 | 14 | 7 (50.0%) | 3 (21.4%) | 1 / 6 / 2 / 5 | +28.6 [-7.1, +64.3] | 0 |
| G2 | hard_nontoon | 5 | 5 | 0 (0.0%) | 1 (20.0%) | 0 / 0 / 1 / 4 | -20.0 [-60.0, +0.0] | 0 |
| G2 | cs | 19 | 19 | 7 (36.8%) | 13 (68.4%) | 5 / 2 / 8 / 4 | -31.6 [-57.9, +0.0] | 0 |
| G2 | **all main** | 73 | 73 | 46 (63.0%) | 39 (53.4%) | 27 / 19 / 12 / 15 | +9.6 [-5.5, +24.7] | 0 |
| G3 | v2_pos | 35 | 35 | 28 (80.0%) | 29 (82.9%) | 27 / 1 / 2 / 5 | -2.9 [-14.3, +5.7] | 0 |
| G3 | hard_v2 | 14 | 14 | 5 (35.7%) | 14 (100.0%) | 5 / 0 / 9 / 0 | -64.3 [-85.7, -35.7] | 0 |
| G3 | hard_nontoon | 5 | 5 | 4 (80.0%) | 5 (100.0%) | 4 / 0 / 1 / 0 | -20.0 [-60.0, +0.0] | 0 |
| G3 | cs | 19 | 19 | 18 (94.7%) | 19 (100.0%) | 18 / 0 / 1 / 0 | -5.3 [-15.8, +0.0] | 0 |
| G3 | **all main** | 73 | 73 | 55 (75.3%) | 67 (91.8%) | 54 / 1 / 13 / 5 | -16.4 [-26.0, -6.8] | 0 |
| G4 | v2_pos | 35 | 35 | 32 (91.4%) | 18 (51.4%) | 17 / 15 / 1 / 2 | +40.0 [+22.9, +57.1] | 0 |
| G4 | hard_v2 | 14 | 14 | 14 (100.0%) | 10 (71.4%) | 10 / 4 / 0 / 0 | +28.6 [+7.1, +50.0] | 0 |
| G4 | hard_nontoon | 5 | 5 | 3 (60.0%) | 4 (80.0%) | 2 / 1 / 2 / 0 | -20.0 [-80.0, +40.0] | 0 |
| G4 | cs | 19 | 19 | 19 (100.0%) | 17 (89.5%) | 17 / 2 / 0 / 0 | +10.5 [+0.0, +26.3] | 0 |
| G4 | **all main** | 73 | 73 | 68 (93.2%) | 49 (67.1%) | 46 / 22 / 3 / 2 | +26.0 [+13.7, +38.4] | 0 |
| G5 | v2_pos | 35 | 105 | 105 (100.0%) | 96 (91.4%) | 96 / 9 / 0 / 0 | +8.6 [+1.9, +17.1] | 0 |
| G5 | hard_v2 | 14 | 42 | 41 (97.6%) | 38 (90.5%) | 37 / 4 / 1 / 0 | +7.1 [-2.4, +19.0] | 0 |
| G5 | hard_nontoon | 5 | 15 | 13 (86.7%) | 15 (100.0%) | 13 / 0 / 2 / 0 | -13.3 [-40.0, +0.0] | 0 |
| G5 | cs | 19 | 57 | 55 (96.5%) | 54 (94.7%) | 52 / 3 / 2 / 0 | +1.8 [-7.0, +12.3] | 0 |
| G5 | **all main** | 73 | 219 | 214 (97.7%) | 203 (92.7%) | 198 / 16 / 5 / 0 | +5.0 [+0.0, +11.0] | 0 |
| G6 | v2_pos | 35 | 105 | 102 (97.1%) | 72 (68.6%) | 69 / 33 / 3 / 0 | +28.6 [+17.1, +41.0] | 0 |
| G6 | hard_v2 | 14 | 42 | 42 (100.0%) | 36 (85.7%) | 36 / 6 / 0 / 0 | +14.3 [+4.8, +26.2] | 0 |
| G6 | hard_nontoon | 5 | 15 | 10 (66.7%) | 12 (80.0%) | 9 / 1 / 3 / 2 | -13.3 [-40.0, +13.3] | 0 |
| G6 | cs | 19 | 57 | 55 (96.5%) | 47 (82.5%) | 46 / 9 / 1 / 1 | +14.0 [+3.5, +26.3] | 0 |
| G6 | **all main** | 73 | 219 | 209 (95.4%) | 167 (76.3%) | 160 / 49 / 7 / 3 | +19.2 [+11.9, +26.5] | 0 |
| G7 | v2_pos | 35 | 105 | 85 (81.0%) | 51 (48.6%) | 42 / 43 / 9 / 11 | +32.4 [+18.1, +46.7] | 0 |
| G7 | hard_v2 | 14 | 42 | 13 (31.0%) | 11 (26.2%) | 5 / 8 / 6 / 23 | +4.8 [-16.7, +23.8] | 0 |
| G7 | hard_nontoon | 5 | 15 | 5 (33.3%) | 11 (73.3%) | 4 / 1 / 7 / 3 | -40.0 [-73.3, -6.7] | 0 |
| G7 | cs | 19 | 57 | 33 (57.9%) | 47 (82.5%) | 24 / 9 / 23 / 1 | -24.6 [-47.4, -1.8] | 0 |
| G7 | **all main** | 73 | 219 | 136 (62.1%) | 120 (54.8%) | 75 / 61 / 45 / 38 | +7.3 [-4.6, +18.7] | 0 |
| G8 | v2_pos | 35 | 105 | 74 (70.5%) | 96 (91.4%) | 71 / 3 / 25 / 6 | -21.0 [-36.2, -6.7] | 0 |
| G8 | cs | 19 | 57 | 57 (100.0%) | 54 (94.7%) | 54 / 3 / 0 / 0 | +5.3 [+0.0, +14.0] | 0 |
| G8 | **all open** | 54 | 162 | 131 (80.9%) | 150 (92.6%) | 125 / 6 / 25 / 6 | -11.7 [-22.8, -1.9] | 0 |
| G9 | v2_pos | 35 | 105 | 72 (68.6%) | 72 (68.6%) | 54 / 18 / 18 / 15 | +0.0 [-15.2, +15.2] | 0 |
| G9 | cs | 19 | 57 | 49 (86.0%) | 47 (82.5%) | 41 / 8 / 6 / 2 | +3.5 [-8.8, +15.8] | 0 |
| G9 | **all open** | 54 | 162 | 121 (74.7%) | 119 (73.5%) | 95 / 26 / 24 / 17 | +1.2 [-9.9, +12.3] | 0 |
| G10 | v2_pos | 35 | 105 | 29 (27.6%) | 51 (48.6%) | 16 / 13 / 35 / 41 | -21.0 [-35.2, -7.6] | 0 |
| G10 | cs | 19 | 57 | 8 (14.0%) | 47 (82.5%) | 6 / 2 / 41 / 8 | -68.4 [-82.5, -52.6] | 0 |
| G10 | **all open** | 54 | 162 | 37 (22.8%) | 98 (60.5%) | 22 / 15 / 76 / 49 | -37.7 [-49.4, -25.9] | 0 |
| G11 | v2_pos | 35 | 105 | 73 (69.5%) | 51 (48.6%) | 31 / 42 / 20 / 12 | +21.0 [+4.8, +37.1] | 0 |
| G11 | hard_v2 | 14 | 42 | 28 (66.7%) | 11 (26.2%) | 6 / 22 / 5 / 9 | +40.5 [+14.3, +64.3] | 0 |
| G11 | hard_nontoon | 5 | 15 | 3 (20.0%) | 11 (73.3%) | 3 / 0 / 8 / 4 | -53.3 [-80.0, -20.0] | 0 |
| G11 | cs | 19 | 57 | 31 (54.4%) | 47 (82.5%) | 24 / 7 / 23 / 3 | -28.1 [-50.9, -3.5] | 0 |
| G11 | **all main** | 73 | 219 | 135 (61.6%) | 120 (54.8%) | 64 / 71 / 56 / 28 | +6.8 [-6.4, +19.6] | 0 |
| G12 | v2_pos | 35 | 105 | 83 (79.0%) | 66 (62.9%) | 54 / 29 / 12 / 10 | +16.2 [-2.9, +35.2] | 0 |
| G12 | hard_v2 | 14 | 42 | 14 (33.3%) | 3 (7.1%) | 3 / 11 / 0 / 28 | +26.2 [+7.1, +50.0] | 0 |
| G12 | hard_nontoon | 5 | 15 | 2 (13.3%) | 5 (33.3%) | 0 / 2 / 5 / 8 | -20.0 [-66.7, +26.7] | 0 |
| G12 | cs | 19 | 57 | 39 (68.4%) | 55 (96.5%) | 37 / 2 / 18 / 0 | -28.1 [-49.1, -7.0] | 0 |
| G12 | **all main** | 73 | 219 | 138 (63.0%) | 129 (58.9%) | 94 / 44 / 35 / 46 | +4.1 [-8.2, +16.9] | 0 |
| G13 | v2_pos | 35 | 105 | 56 (53.3%) | 66 (62.9%) | 43 / 13 / 23 / 26 | -9.5 [-27.6, +7.6] | 0 |
| G13 | cs | 19 | 57 | 23 (40.4%) | 55 (96.5%) | 21 / 2 / 34 / 0 | -56.1 [-77.2, -33.3] | 0 |
| G13 | **all open** | 54 | 162 | 79 (48.8%) | 121 (74.7%) | 64 / 15 / 57 / 26 | -25.9 [-40.7, -11.1] | 0 |
| G14 | v2_pos | 35 | 105 | 10 (9.5%) | 41 (39.0%) | 5 / 5 / 36 / 59 | -29.5 [-47.6, -12.4] | 0 |

After repair and silent-wrong:

| pair | suite | cases | Aether FX | Python FX | SW first, A | SW first, P | S all attempts, A | S all attempts, P | no program first, A / P |
|---|---|---:|---:|---:|---:|---:|---:|---:|---|
| G1 | v2_pos | 35 | 35 (100.0%) | 32 (91.4%) | 1 (2.9%) | 2 (5.7%) | 1 / 37 (2.7%) | 2 / 43 (4.7%) | 0 / 0 |
| G1 | hard_v2 | 14 | 14 (100.0%) | 14 (100.0%) | 0 (0.0%) | 0 (0.0%) | 0 / 15 (0.0%) | 0 / 14 (0.0%) | 0 / 0 |
| G1 | hard_nontoon | 5 | 3 (60.0%) | 5 (100.0%) | 1 (20.0%) | 0 (0.0%) | 1 / 12 (8.3%) | 0 / 5 (0.0%) | 0 / 0 |
| G1 | cs | 19 | 17 (89.5%) | 19 (100.0%) | 0 (0.0%) | 0 (0.0%) | 0 / 29 (0.0%) | 0 / 19 (0.0%) | 0 / 0 |
| G1 | **all main** | 73 | 69 (94.5%) | 70 (95.9%) | 2 (2.7%) | 2 (2.7%) | 2 / 93 (2.2%) | 2 / 81 (2.5%) | 0 / 0 |
| G2 | v2_pos | 35 | 33 (94.3%) | 27 (77.1%) | 2 (5.7%) | 4 (11.4%) | 4 / 40 (10.0%) | 10 / 55 (18.2%) | 0 / 1 |
| G2 | hard_v2 | 14 | 8 (57.1%) | 4 (28.6%) | 4 (28.6%) | 6 (42.9%) | 13 / 28 (46.4%) | 22 / 35 (62.9%) | 0 / 0 |
| G2 | hard_nontoon | 5 | 0 (0.0%) | 1 (20.0%) | 3 (60.0%) | 1 (20.0%) | 10 / 15 (66.7%) | 3 / 13 (23.1%) | 0 / 0 |
| G2 | cs | 19 | 9 (47.4%) | 13 (68.4%) | 7 (36.8%) | 6 (31.6%) | 23 / 41 (56.1%) | 18 / 31 (58.1%) | 0 / 0 |
| G2 | **all main** | 73 | 50 (68.5%) | 45 (61.6%) | 16 (21.9%) | 17 (23.3%) | 50 / 124 (40.3%) | 53 / 134 (39.6%) | 0 / 1 |
| G3 | v2_pos | 35 | 32 (91.4%) | 33 (94.3%) | 1 (2.9%) | 3 (8.6%) | 1 / 46 (2.2%) | 5 / 43 (11.6%) | 0 / 0 |
| G3 | hard_v2 | 14 | 14 (100.0%) | 14 (100.0%) | 0 (0.0%) | 0 (0.0%) | 1 / 24 (4.2%) | 0 / 14 (0.0%) | 0 / 0 |
| G3 | hard_nontoon | 5 | 5 (100.0%) | 5 (100.0%) | 1 (20.0%) | 0 (0.0%) | 1 / 6 (16.7%) | 0 / 5 (0.0%) | 0 / 0 |
| G3 | cs | 19 | 19 (100.0%) | 19 (100.0%) | 0 (0.0%) | 0 (0.0%) | 0 / 20 (0.0%) | 0 / 19 (0.0%) | 0 / 0 |
| G3 | **all main** | 73 | 70 (95.9%) | 71 (97.3%) | 2 (2.7%) | 3 (4.1%) | 3 / 96 (3.1%) | 5 / 81 (6.2%) | 0 / 0 |
| G4 | v2_pos | 35 | 34 (97.1%) | 29 (82.9%) | 2 (5.7%) | 5 (14.3%) | 2 / 39 (5.1%) | 14 / 61 (23.0%) | 0 / 0 |
| G4 | hard_v2 | 14 | 14 (100.0%) | 12 (85.7%) | 0 (0.0%) | 4 (28.6%) | 0 / 14 (0.0%) | 8 / 20 (40.0%) | 0 / 0 |
| G4 | hard_nontoon | 5 | 4 (80.0%) | 5 (100.0%) | 0 (0.0%) | 0 (0.0%) | 0 / 8 (0.0%) | 0 / 6 (0.0%) | 0 / 0 |
| G4 | cs | 19 | 19 (100.0%) | 19 (100.0%) | 0 (0.0%) | 0 (0.0%) | 0 / 19 (0.0%) | 0 / 21 (0.0%) | 0 / 0 |
| G4 | **all main** | 73 | 71 (97.3%) | 65 (89.0%) | 2 (2.7%) | 9 (12.3%) | 2 / 80 (2.5%) | 22 / 108 (20.4%) | 0 / 0 |
| G5 | v2_pos | 105 | 105 (100.0%) | 101 (96.2%) | 0 (0.0%) | 0 (0.0%) | 0 / 105 (0.0%) | 0 / 112 (0.0%) | 0 / 3 |
| G5 | hard_v2 | 42 | 42 (100.0%) | 42 (100.0%) | 0 (0.0%) | 2 (4.8%) | 0 / 43 (0.0%) | 2 / 46 (4.3%) | 1 / 0 |
| G5 | hard_nontoon | 15 | 15 (100.0%) | 15 (100.0%) | 0 (0.0%) | 0 (0.0%) | 0 / 17 (0.0%) | 0 / 15 (0.0%) | 0 / 0 |
| G5 | cs | 57 | 57 (100.0%) | 54 (94.7%) | 0 (0.0%) | 0 (0.0%) | 0 / 61 (0.0%) | 0 / 57 (0.0%) | 0 / 3 |
| G5 | **all main** | 219 | 219 (100.0%) | 212 (96.8%) | 0 (0.0%) | 2 (0.9%) | 0 / 226 (0.0%) | 2 / 230 (0.9%) | 1 / 6 |
| G6 | v2_pos | 105 | 105 (100.0%) | 78 (74.3%) | 1 (1.0%) | 0 (0.0%) | 1 / 108 (0.9%) | 1 / 126 (0.8%) | 0 / 20 |
| G6 | hard_v2 | 42 | 42 (100.0%) | 39 (92.9%) | 0 (0.0%) | 1 (2.4%) | 0 / 42 (0.0%) | 1 / 47 (2.1%) | 0 / 3 |
| G6 | hard_nontoon | 15 | 14 (93.3%) | 14 (93.3%) | 2 (13.3%) | 0 (0.0%) | 4 / 22 (18.2%) | 0 / 17 (0.0%) | 0 / 1 |
| G6 | cs | 57 | 57 (100.0%) | 50 (87.7%) | 0 (0.0%) | 0 (0.0%) | 0 / 59 (0.0%) | 0 / 60 (0.0%) | 0 / 7 |
| G6 | **all main** | 219 | 218 (99.5%) | 181 (82.6%) | 3 (1.4%) | 1 (0.5%) | 5 / 231 (2.2%) | 2 / 250 (0.8%) | 0 / 31 |
| G7 | v2_pos | 105 | 102 (97.1%) | 51 (48.6%) | 2 (1.9%) | 0 (0.0%) | 2 / 133 (1.5%) | 0 / 115 (0.0%) | 8 / 49 |
| G7 | hard_v2 | 42 | 31 (73.8%) | 13 (31.0%) | 1 (2.4%) | 0 (0.0%) | 3 / 91 (3.3%) | 0 / 44 (0.0%) | 9 / 29 |
| G7 | hard_nontoon | 15 | 7 (46.7%) | 11 (73.3%) | 2 (13.3%) | 0 (0.0%) | 3 / 33 (9.1%) | 0 / 17 (0.0%) | 5 / 3 |
| G7 | cs | 57 | 46 (80.7%) | 47 (82.5%) | 4 (7.0%) | 0 (0.0%) | 8 / 97 (8.2%) | 0 / 57 (0.0%) | 11 / 10 |
| G7 | **all main** | 219 | 186 (84.9%) | 122 (55.7%) | 9 (4.1%) | 0 (0.0%) | 16 / 354 (4.5%) | 0 / 233 (0.0%) | 33 / 91 |
| G8 | v2_pos | 105 | 84 (80.0%) | 101 (96.2%) | 0 (0.0%) | 0 (0.0%) | 2 / 157 (1.3%) | 0 / 112 (0.0%) | 0 / 3 |
| G8 | cs | 57 | 57 (100.0%) | 54 (94.7%) | 0 (0.0%) | 0 (0.0%) | 0 / 57 (0.0%) | 0 / 57 (0.0%) | 0 / 3 |
| G8 | **all open** | 162 | 141 (87.0%) | 155 (95.7%) | 0 (0.0%) | 0 (0.0%) | 2 / 214 (0.9%) | 0 / 169 (0.0%) | 0 / 6 |
| G9 | v2_pos | 105 | 89 (84.8%) | 78 (74.3%) | 0 (0.0%) | 0 (0.0%) | 1 / 157 (0.6%) | 1 / 126 (0.8%) | 1 / 20 |
| G9 | cs | 57 | 53 (93.0%) | 50 (87.7%) | 4 (7.0%) | 0 (0.0%) | 7 / 67 (10.4%) | 0 / 60 (0.0%) | 2 / 7 |
| G9 | **all open** | 162 | 142 (87.7%) | 128 (79.0%) | 4 (2.5%) | 0 (0.0%) | 8 / 224 (3.6%) | 1 / 186 (0.5%) | 3 / 27 |
| G10 | v2_pos | 105 | 30 (28.6%) | 51 (48.6%) | 0 (0.0%) | 0 (0.0%) | 0 / 124 (0.0%) | 0 / 115 (0.0%) | 66 / 49 |
| G10 | cs | 57 | 8 (14.0%) | 47 (82.5%) | 0 (0.0%) | 0 (0.0%) | 0 / 69 (0.0%) | 0 / 57 (0.0%) | 43 / 10 |
| G10 | **all open** | 162 | 38 (23.5%) | 98 (60.5%) | 0 (0.0%) | 0 (0.0%) | 0 / 193 (0.0%) | 0 / 172 (0.0%) | 109 / 59 |
| G11 | v2_pos | 105 | 103 (98.1%) | 51 (48.6%) | 5 (4.8%) | 0 (0.0%) | 5 / 142 (3.5%) | 0 / 115 (0.0%) | 23 / 49 |
| G11 | hard_v2 | 42 | 40 (95.2%) | 13 (31.0%) | 1 (2.4%) | 0 (0.0%) | 2 / 64 (3.1%) | 0 / 44 (0.0%) | 12 / 29 |
| G11 | hard_nontoon | 15 | 5 (33.3%) | 11 (73.3%) | 3 (20.0%) | 0 (0.0%) | 6 / 37 (16.2%) | 0 / 17 (0.0%) | 5 / 3 |
| G11 | cs | 57 | 44 (77.2%) | 47 (82.5%) | 4 (7.0%) | 0 (0.0%) | 9 / 101 (8.9%) | 0 / 57 (0.0%) | 17 / 10 |
| G11 | **all main** | 219 | 192 (87.7%) | 122 (55.7%) | 13 (5.9%) | 0 (0.0%) | 22 / 344 (6.4%) | 0 / 233 (0.0%) | 57 / 91 |
| G12 | v2_pos | 105 | 101 (96.2%) | 84 (80.0%) | 10 (9.5%) | 18 (17.1%) | 10 / 131 (7.6%) | 35 / 166 (21.1%) | 0 / 0 |
| G12 | hard_v2 | 42 | 35 (83.3%) | 4 (9.5%) | 4 (9.5%) | 29 (69.0%) | 13 / 79 (16.5%) | 102 / 120 (85.0%) | 0 / 0 |
| G12 | hard_nontoon | 15 | 3 (20.0%) | 10 (66.7%) | 5 (33.3%) | 6 (40.0%) | 12 / 40 (30.0%) | 17 / 31 (54.8%) | 0 / 0 |
| G12 | cs | 57 | 41 (71.9%) | 57 (100.0%) | 9 (15.8%) | 0 (0.0%) | 24 / 92 (26.1%) | 0 / 59 (0.0%) | 0 / 0 |
| G12 | **all main** | 219 | 180 (82.2%) | 155 (70.8%) | 28 (12.8%) | 53 (24.2%) | 59 / 342 (17.3%) | 154 / 376 (41.0%) | 0 / 0 |
| G13 | v2_pos | 105 | 76 (72.4%) | 84 (80.0%) | 11 (10.5%) | 18 (17.1%) | 24 / 186 (12.9%) | 35 / 166 (21.1%) | 0 / 0 |
| G13 | cs | 57 | 28 (49.1%) | 57 (100.0%) | 10 (17.5%) | 0 (0.0%) | 26 / 121 (21.5%) | 0 / 59 (0.0%) | 0 / 0 |
| G13 | **all open** | 162 | 104 (64.2%) | 141 (87.0%) | 21 (13.0%) | 18 (11.1%) | 50 / 307 (16.3%) | 35 / 225 (15.6%) | 0 / 0 |
| G14 | v2_pos | 105 | 11 (10.5%) | 47 (44.8%) | 22 (21.0%) | 25 (23.8%) | 59 / 294 (20.1%) | 72 / 227 (31.7%) | 0 / 0 |

### Held-out suites, totals only

First attempt and after repair, pass / fail, per suite and arm.

| pair | suite | Aether FA | Aether after repair | Python FA | Python after repair |
|---|---|---|---|---|---|
| G1 | frontier | 12 / 3 | 14 / 1 | 15 / 0 | 15 / 0 |
| G1 | frontier_algo | 5 / 9 | 8 / 6 | 14 / 0 | 14 / 0 |
| G1 | frontier_spec | 5 / 7 | 7 / 5 | 11 / 1 | 12 / 0 |
| G1 | sealed_toon | 7 / 5 | 9 / 3 | 9 / 3 | 11 / 1 |
| G1 | **all held-out** | 29 / 24 | 38 / 15 | 49 / 4 | 52 / 1 |
| G2 | frontier | 5 / 10 | 6 / 9 | 11 / 4 | 12 / 3 |
| G2 | frontier_algo | 2 / 12 | 2 / 12 | 7 / 7 | 12 / 2 |
| G2 | frontier_spec | 4 / 8 | 4 / 8 | 4 / 8 | 5 / 7 |
| G2 | sealed_toon | 1 / 11 | 1 / 11 | 4 / 8 | 6 / 6 |
| G2 | **all held-out** | 12 / 41 | 13 / 40 | 26 / 27 | 35 / 18 |

### Control: the fine-tune's Aether against the untrained base's Python

I1's control arm. The weights differ by design; K1, K2 and K4 also span days on one stack. Main suites (fv3's tasks for K3) only.

| pair | model | kind | Aether arm | Python arm | weights and serving | grader of the Aether arm | sampling | what the reports record |
|---|---|---|---|---|---|---|---|---|
| K1 | Gemma 4 12B: v2 (seed 3407) in Aether, untrained base in Python | fine-tune / untrained | no guide | no guide | int8 Ollama imports, scoring machine, the same day | 1.0 release (2026-10-30-1) | T=0, seed 42, 1 repeat, thinking off, 2 repairs | served model names differ; same task files; output cap 8192; seed base 42; repairs 2; temperature not recorded; arms began 2.1 h apart |
| K2 | Gemma 4 12B: v3 (published) in Aether, untrained base in Python | fine-tune / untrained | no guide | no guide | int8 Ollama imports, scoring machine, 3.6 days apart | 1.0 release (2026-10-30-1) | T=0, seed 42, 1 repeat, thinking off, 2 repairs | served model names differ; same task files; output cap 8192; seed base 42; repairs 2; temperature not recorded; arms began 86.3 h apart |
| K3 | Gemma 4 12B: v3 (published) in Aether, untrained base in Python | fine-tune / untrained | no guide | no guide | bf16 vLLM, training host, one session; fv3's 1,026 frozen tasks | 1.0 release, Linux build | T=0, seed 42, 1 repeat, no repair | served model names differ; same task files; output cap 8192; seed base 42; repairs 0; temperature 0.0; arms began 1.5 h apart |
| K4 | Qwen3.6-35B-A3B: e3 in Aether, untrained base in Python | fine-tune / untrained | no guide | no guide | int8 Ollama imports, scoring machine, nine days apart | Aether 1.0 release; Python arm's run on 2026-10-21-8 | T=0, seed 42, 1 repeat, thinking off, 2 repairs | served model names differ; same task files; output cap 8192; seed base 42; repairs 2; temperature not recorded; other grader build in the Python report; arms began 225.2 h apart |

| pair | cases | Aether FA | Python FA | both / A only / P only / neither | A - P, points [95%] | Aether FX | Python FX | SW first, A / P | S all attempts, A / P |
|---|---:|---:|---:|---|---|---:|---:|---|---|
| K1 | 73 | 65 | 62 | 55 / 10 / 7 / 1 | +4.1 [-6.8, +15.1] | 70 | 72 | 2 / 7 | 8.1% / 12.6% |
| K2 | 73 | 63 | 62 | 53 / 10 / 9 / 1 | +1.4 [-11.0, +12.3] | 68 | 72 | 6 / 7 | 15.9% / 12.6% |
| K3 | 1026 | 884 | 964 | 859 / 25 / 105 / 37 | -7.8 [-9.9, -5.7] | - | - | 90 / 54 | - / - |
| K4 | 73 | 65 | 68 | 61 / 4 / 7 / 1 | -4.1 [-12.3, +4.1] | 70 | 70 | 2 / 2 | 7.1% / 2.5% |

### Other: the arms differ in more than the language

Listed for the record, not as readings of the language; main suites only (each run's RESULTS has its held-out totals). One model's serving stack alone moved it by three of 73 first attempts (run 6: 66 on vLLM, 69 on Ollama, `training/training_runs/qwen38-27b-r6/RESULTS.md`; here X8 against M5). X4 and X13 pair the same Python arm with the same fine-tune's Aether in two forms.

| pair | model | kind | Aether arm | Python arm | weights and serving | grader of the Aether arm | sampling | what the reports record |
|---|---|---|---|---|---|---|---|---|
| X1 | Qwen3.5-4B v1 | fine-tune | no guide | no guide | Aether bf16 vLLM on the training host; Python bf16 Ollama on the scoring machine; serving stack | 2026-10-20-12 (two builds) | T=0, seed 42, 1 repeat, thinking off, 2 repairs | served model names differ; same task files; output cap 8192; seed base 42; repairs 2; temperature not recorded; other grader build in the Python report; arms began 0.2 h apart |
| X2 | Qwen3.6-35B-A3B v1 | fine-tune | no guide | no guide | Aether bf16 vLLM on the training host; Python int8 Ollama on the scoring machine; serving stack and precision | 2026-10-21-8 (two builds) | T=0, seed 42, 1 repeat, thinking off, 2 repairs | served model names differ; same task files; output cap 8192; seed base 42; repairs 2; temperature not recorded; other grader build in the Python report; arms began 1.1 h apart |
| X3 | Qwen3.6-35B-A3B e2 | fine-tune | no guide | no guide | Aether bf16 vLLM on the training host; Python int8 Ollama on the scoring machine; serving stack and precision | 2026-10-21-8 (two builds) | T=0, seed 42, 1 repeat, thinking off, 2 repairs | served model names differ; same task files; output cap 8192; seed base 42; repairs 2; temperature not recorded; other grader build in the Python report; arms began 1.0 h apart |
| X4 | Qwen3.6-35B-A3B e3 | fine-tune | no guide | no guide | Aether bf16 vLLM on the training host; Python int8 Ollama on the scoring machine; serving stack and precision | 2026-10-21-8 (two builds) | T=0, seed 42, 1 repeat, thinking off, 2 repairs | served model names differ; same task files; output cap 8192; seed base 42; repairs 2; temperature not recorded; other grader build in the Python report; arms began 1.1 h apart |
| X5 | Qwen3.6-35B-A3B e3-ep1 | fine-tune | no guide | no guide | Aether bf16 vLLM on the training host; Python int8 Ollama on the scoring machine; serving stack and precision | 2026-10-21-8 (two builds) | T=0, seed 42, 1 repeat, thinking off, 2 repairs | served model names differ; same task files; output cap 8192; seed base 42; repairs 2; temperature not recorded; other grader build in the Python report; arms began 0.4 h apart |
| X6 | Qwen3.6-35B-A3B e3-ep2 | fine-tune | no guide | no guide | Aether bf16 vLLM on the training host; Python int8 Ollama on the scoring machine; serving stack and precision | 2026-10-21-8 (two builds) | T=0, seed 42, 1 repeat, thinking off, 2 repairs | served model names differ; same task files; output cap 8192; seed base 42; repairs 2; temperature not recorded; other grader build in the Python report; arms began 0.1 h apart |
| X7 | Qwen3.8-27B modern | fine-tune | no guide | no guide | Aether vLLM on the training host; Python Ollama on the scoring machine; serving stack | 2026-10-18-1 (two builds) | T=0, seed 42, 1 repeat, thinking off, 2 repairs | served model names differ; same task files; output cap 8192; seed base 42; repairs 2; temperature not recorded; other grader build in the Python report; arms began 0.7 h apart |
| X8 | Qwen3.8-27B r6 | fine-tune | no guide | no guide | Aether vLLM on the training host; Python Ollama on the scoring machine; serving stack | 2026-10-18-2 (two builds) | T=0, seed 42, 1 repeat, thinking off, 2 repairs | served model names differ; same task files; output cap 8192; seed base 42; repairs 2; temperature not recorded; other grader build in the Python report; arms began 2.5 h apart |
| X9 | Qwen3.8-27B r7 | fine-tune | no guide | no guide | Aether vLLM on the training host; Python Ollama on the scoring machine; serving stack | 2026-10-19-3 (two builds) | T=0, seed 42, 1 repeat, thinking off, 2 repairs | served model names differ; same task files; output cap 8192; seed base 42; repairs 2; temperature not recorded; other grader build in the Python report; arms began 0.2 h apart |
| X10 | Qwen3.8-27B r7-s2 | fine-tune | no guide | no guide | Aether vLLM on the training host; Python Ollama on the scoring machine; serving stack | 2026-10-19-3 (two builds) | T=0, seed 42, 1 repeat, thinking off, 2 repairs | served model names differ; same task files; output cap 8192; seed base 42; repairs 2; temperature not recorded; other grader build in the Python report; arms began 1.3 h apart |
| X11 | Qwen3.8-27B r7-s3 | fine-tune | no guide | no guide | Aether vLLM on the training host; Python Ollama on the scoring machine; serving stack | 2026-10-19-3 (two builds) | T=0, seed 42, 1 repeat, thinking off, 2 repairs | served model names differ; same task files; output cap 8192; seed base 42; repairs 2; temperature not recorded; other grader build in the Python report; arms began 0.7 h apart |
| X12 | Qwen3.8-27B v1 | fine-tune | no guide | no guide | Aether vLLM on the training host; Python Ollama on the scoring machine; serving stack | 2026-10-20-12 (two builds) | T=0, seed 42, 1 repeat, thinking off, 2 repairs | served model names differ; same task files; output cap 8192; seed base 42; repairs 2; temperature not recorded; other grader build in the Python report; arms began 9.1 h apart |
| X13 | Qwen3.6-35B-A3B e3 | fine-tune | no guide | no guide | the same int8 Ollama import, scoring machine, nine days apart; session and grader | Aether 1.0 release (2026-10-30-1); Python arm's run on 2026-10-21-8 | T=0, seed 42, 1 repeat, thinking off, 2 repairs | same served model; same task files; output cap 8192; seed base 42; repairs 2; temperature not recorded; other grader build in the Python report; arms began 213.4 h apart |
| X14 | Gemma 4 12B | untrained | 1.0 medium guide (`card` in the reports) | no guide | Aether on Ollama's own q8_0 build; Python on the int8 import; 2.4 days apart; guide, weight build and session | 1.0 release (2026-10-30-1) | T=0, seed 42, 1 repeat, thinking off, 2 repairs | served model names differ; same task files; output cap 8192; seed base 42; repairs 2; temperature not recorded; arms began 57.8 h apart |
| X15 | Qwen3.6-35B-A3B | untrained | 1.0 medium guide (`card` in the reports) | no guide | int8 Ollama import, scoring machine, nine days apart; guide, session and grader | Aether 1.0 release; Python arm's run on 2026-10-21-8 | T=0, seed 42, 1 repeat, thinking off, 2 repairs | same served model; same task files; output cap 8192; seed base 42; repairs 2; temperature not recorded; other grader build in the Python report; arms began 207.3 h apart |

| pair | cases | Aether FA | Python FA | both / A only / P only / neither | A - P, points [95%] | Aether FX | Python FX | SW first, A / P | S all attempts, A / P |
|---|---:|---:|---:|---|---|---:|---:|---|---|
| X1 | 73 | 57 | 28 | 26 / 31 / 2 / 14 | +39.7 [+27.4, +52.1] | 58 | 28 | 8 / 20 | 24.0% / 36.8% |
| X2 | 73 | 62 | 48 | 39 / 23 / 9 / 2 | +19.2 [+4.1, +32.9] | 68 | 62 | 3 / 6 | 7.7% / 11.5% |
| X3 | 73 | 67 | 23 | 20 / 47 / 3 / 3 | +60.3 [+46.6, +72.6] | 70 | 48 | 2 / 1 | 7.1% / 11.4% |
| X4 | 73 | 65 | 28 | 27 / 38 / 1 / 7 | +50.7 [+38.4, +63.0] | 70 | 50 | 2 / 2 | 6.0% / 18.4% |
| X5 | 73 | 54 | 31 | 26 / 28 / 5 / 14 | +31.5 [+17.8, +45.2] | 65 | 47 | 2 / 3 | 6.9% / 12.8% |
| X6 | 73 | 68 | 27 | 24 / 44 / 3 / 2 | +56.2 [+42.5, +68.5] | 70 | 52 | 1 / 1 | 2.5% / 9.3% |
| X7 | 73 | 59 | 67 | 57 / 2 / 10 / 4 | -11.0 [-20.5, -2.7] | 68 | 71 | 5 / 3 | 9.8% / 6.2% |
| X8 | 73 | 66 | 49 | 45 / 21 / 4 / 3 | +23.3 [+11.0, +35.6] | 73 | 65 | 3 / 9 | 4.9% / 20.4% |
| X9 | 73 | 68 | 48 | 46 / 22 / 2 / 3 | +27.4 [+16.4, +38.4] | 73 | 68 | 3 / 4 | 3.8% / 12.6% |
| X10 | 73 | 69 | 53 | 51 / 18 / 2 / 2 | +21.9 [+11.0, +32.9] | 72 | 68 | 2 / 6 | 3.8% / 13.7% |
| X11 | 73 | 68 | 52 | 48 / 20 / 4 / 1 | +21.9 [+9.6, +34.2] | 73 | 69 | 2 / 3 | 2.5% / 9.6% |
| X12 | 73 | 71 | 39 | 38 / 33 / 1 / 1 | +43.8 [+31.5, +56.2] | 72 | 67 | 1 / 3 | 3.9% / 10.7% |
| X13 | 73 | 65 | 28 | 27 / 38 / 1 / 7 | +50.7 [+38.4, +63.0] | 70 | 50 | 2 / 2 | 7.1% / 18.4% |
| X14 | 73 | 48 | 62 | 42 / 6 / 20 / 5 | -19.2 [-32.9, -6.8] | 67 | 72 | 6 / 7 | 6.7% / 12.6% |
| X15 | 73 | 60 | 68 | 55 / 5 / 13 / 0 | -11.0 [-21.9, +0.0] | 71 | 70 | 2 / 2 | 2.2% / 2.5% |

### Not paired

| reports | why there is no pair |
|---|---|
| `training/distill/{d1-20261016,d2-20261018,d2m-20261018,d3-20261018,d4-20261021,d5-20261031,f1-20261103,f2-20261103,f3-20261103,fv3-20261105}/report__python.json.gz` | They grade nothing: each ran on its directory's `tasks.json`, in which no task has an expected output yet (freezing takes it from these programs), so their exact-match flags are not passes (at most 4 in a report). The lane is a proxy pool (`provenance.json`), and its Aether reports there answered subsets picked after the fact (another solver's misses, keyed-data tasks, a revised remainder) with a guide and two repair rounds; every other Aether report in those directories is another model. fv3's frozen tasks reach this file through M6, M7 and K3. |
| `training/distill/frestore-20261127/report__python_{base,e16,v3_late}.json.gz` | No Aether arm in that session. v3_late's Aether answers are in `training/training_runs/gemma4-12b-late/`, another session. |
| `training/training_runs/base-qwen35-4b-python-20261021/`, as a no-guide pair | The untrained 4B's no-guide Aether reading (0 on every suite, on 2026-10-19-3, per `training/training_runs/qwen35-4b-v1/RESULTS.md`) is not committed; its guided pair is G2. |
| `bench/results/afm3_iphone18pro_20261011/guide_boards/*.json.gz` | Draft guides; three of the four were written after reading this suite's tasks and the model's failures on them (its README's caveat). The committed card is G14. |
| `bench/results/b0_20261007/` | No python lane there; its README says hosted boards pair with `b0_openrouter_20261010/`, never with the local one. |

## What step 0 can and cannot show

**What the archive holds.** Seven main pairs read the whole open part of their suites: two untrained models with no guide (M1, M2), three fine-tunes on the 73 main tasks (M3 to M5) and one fine-tune and its edit on fv3's 1,026 tasks (M6, M7). Six more give held-out totals only (M8 to M13). Fourteen pairs add a guide to the Aether arm (G1 to G14).

- **The fine-tunes, on the benchmark's main suites, lead in Aether:** M3 +42.5 [+28.8, +56.2], M4 +24.7 [+9.6, +38.4], M5 +27.4 [+16.4, +38.4] points. The lead sits in v2_pos and hard_v2; on cs it is +0.0 [-15.8, +15.8], +0.0 [-15.8, +15.8] and +5.3 [-10.5, +21.1], and on hard_nontoon (5 tasks) M4 passes none in Aether and all five in Python. Their Python is the fine-tuned model's Python, which is damaged: against the untrained base's Python (K1, K2) the lead is +4.1 [-6.8, +15.1] and +1.4 [-11.0, +12.3].
- **On fv3's 1,026 tasks the same published weights trail in Aether:** M6 -5.6 [-7.7, -3.4], and the edited weights M7 -7.0 [-9.5, -4.6]; against the base's Python (K3) -7.8 [-9.9, -5.7]. These are the only large paired pools, and they read the other way from the benchmark.
- **Silent-wrong.** Over all attempts the fine-tunes' Python is silent-wrong more often than their Aether on the main suites (M3 8.1% against 17.0%, M4 15.9% against 24.0%, M5 5.1% against 20.4%, Aether first); 69 of those 75 Python attempts are on v2_pos and hard_v2. Against the base's Python the gap narrows or turns (K1 8.1% against 12.6%, K2 15.9% against 12.6%). On fv3's tasks, first attempts only, Aether is the more often silent-wrong: M6 8.8% against 6.9%, M7 10.9% against 7.7%, K3 8.8% against 5.3%.
- **Guided, untrained.** With the medium guide the hosted MoE leads (G6 +19.2 [+11.9, +26.5]), though its Python ends 31 of 219 first attempts with no program; the hosted 27B's lead reaches zero (G5 +5.0 [+0.0, +11.0]). The hosted 9B and the local models do not separate with the medium or small guide (G2, G7, G11, G12), and the untrained MoE at int8 on the scoring machine trails to the edge of zero (G1 -11.0 [-21.9, +0.0]). The card trails in G8, G10, G13 and G14 and does not separate in G9. On cs, the suite the boards' READMEs call the clean comparison, the interval is below zero in 6 of 13 guided pairs and above it in 1.

**What it cannot show.**

- **No reading under I1's rule.** Q29's margin and oracle are not applied, there is no task-clustered non-inferiority bound across models, and these tasks were not drawn from B5's pool.
- **The tasks are not neutral.** The benchmark's tasks were written for Aether: by the boards' READMEs (`bench/results/b0_devstral_mlx4bit_20261011/README.md`, `bench/results/afm3_iphone18pro_20261011/README.md`), 11 of v2_pos's 35 tasks and the hard_v2 suite ask for Aether-only features (module files, the JSON and memory-stream calls, contracts), which tilts those suites toward Aether. No committed script marks those tasks, so this file does not split them out; cs is the suite the READMEs treat as neutral. fv3's tasks are also Aether-written, but their expected outputs come from Python programs (agreed when the tasks were frozen; `tasks_frozen.json` describes them as the independent Python program's stdout), which may tilt the other way.
- **Seeds and repeats.** Every fine-tune pair is one training seed (I1 asks for two) and one pass at T=0. Generation at T=0 is not fully reproducible across sessions: one set of weights changed pass or fail on 22 of 1,026 tasks between two sessions on one setup (`training/distill/frestore-20261127/README.md`). The three-repeat boards' repeats are not independent (on the phone board they are nearly the same program, its README says), so their effective sample is nearer the task count than the case count.
- **Forms and stacks.** The main pairs span int8 and bf16 Ollama imports and bf16 vLLM. The fine-tunes' published Aether scores mostly come from vLLM and their Python from Ollama (X1 to X12); those pairs differ in serving as well as language and are not read here.
- **Held-out suites** enter as totals only; no paired difference or silent-wrong split is drawn from them.
- **Classes as recorded.** Each case keeps its own run's grade, by the grader of its day; nothing is replayed on today's binary, so a later language fix does not reach these Aether arms.

**So** the archive shows a same-model, same-stack lead for no-guide Aether over the fine-tunes' own Python on the benchmark's main suites, with less silent-wrong, mostly on suites that favour Aether; against the untrained base's Python that lead is not resolved (K1, K2); and on the one large Aether-written pool, whose oracle is Python, the published fine-tune is behind in Aether against both its own Python and the base's (M6, K3). It does not settle I1: that waits on a neutral pool, Q29's oracle and margin, two training seeds and the base-in-Python control run in the same session.
