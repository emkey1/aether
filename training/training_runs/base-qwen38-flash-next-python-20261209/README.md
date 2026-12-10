# The base Qwen3.8-Flash-Next writing Python (2026-12-09)

The untrained base model writes Python for the benchmark's tasks. The project keeps this reading for each base model
(`../base-qwen36-35b-a3b-int8-20261022/`, `../base-gemma4-12b-int8-20261103/`, `../base-qwen35-4b-python-20261021/`, the
fine-tunes' `RESULTS.md`): it says how hard the tasks are for the model in a language it already knows, and so what an
Aether score is worth.

## Setup

- **Model:** the production build through the scheduler, thinking off, temperature 0: the destination of the base
  model's Aether baseline (`bench/results/q38_baseline_20261207/`).
- **P1:** the 126 benchmark tasks, no guide, first try plus two repairs, seed base 42.
- **P2:** the first 200 tasks of `training/distill/fv3-20261105/tasks_frozen.json` (the file's sha256 starts
  `0f3a8a350e8bf428`), first try only: the tasks the fine-tune's three checkpoints were scored on.
- Python 3.15.0, run under the harness's sandbox. `pybase.sh` is the driver.

## Results: first try (after repair)

| | main (73) | held-out (53) | all (126) |
|---|---|---|---|
| **base, writing Python, no guide** | **67 (70)** | **48 (53)** | **115 (123)** |
| base, writing Aether with the medium guide (2026-12-07) | 67 (72) | 49 (52) | 116 (124) |
| base, writing Aether with no guide (2026-12-07) | | | 0 (13) |
| the fine-tune `qwen38-flash-next-v1`, Aether, no guide | 70 (73) | 37 (50) | 107 (123) |

Other base models writing Python on the same 126 tasks, from their own records (older harness and Python versions):
Qwen3.8-27B 114 (123) (`../qwen38-27b-v1/RESULTS.md`), Qwen3.6-35B-A3B at int8 117 (122), Gemma 4 12B at int8 109 (125),
Qwen3.5-4B 65 (80) (`../qwen35-4b-v1/RESULTS.md`).

## The fresh tasks

| first try, 200 tasks | passed | without the four defective tasks (196) |
|---|---:|---:|
| base, writing Python | 189 | 189 |
| the fine-tune, writing Aether with no guide | 188 | 188 |

- Paired by task: Aether alone 7, Python alone 8, sign test p = 1.0. On these tasks the fine-tune writes Aether with no
  guide as well as its base writes Python.
- **The four tasks both failed are defective**, not hard: their expected output contradicts their wording
  (`training/distill/fv3-20261105/known_defects.json`). They are left out of every reading since 2026-12-09, and without
  them no task is failed by both.
- Every prompt of this pool shows the expected output under the wording, so both models were scored with that help.
