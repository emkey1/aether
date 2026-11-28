# I6a: the published Gemma 4 12B at int8 on a 32 GB consumer desktop (set up 2026-11-28)

Roadmap step 5 (I6a, Q28). Does the published 12B fine-tune at int8 fit a 32 GB consumer desktop at 32K context,
running the benchmark the way an owner would, with the model, the harness and the compiler on the one machine? The
test, its thresholds and its windows were fixed before either pass, in
[`results/decisions/q28_fit_test_2026-11-28.md`](../../../results/decisions/q28_fit_test_2026-11-28.md); this
directory only runs and applies it. Neither the 12B nor the MoE has run on such a machine before
(`../gemma4-12b-v2-q8/RESULTS.md`).

## What runs

- **Model:** `aether-gemma4-12b-v3-q8-32k`, the scoring Mac's build from `../gemma4-12b-v3-q8/`, copied file for
  file (its manifest blob `sha256-7d5fcd1f48e4…`; `score.sh` refuses any other build). The served Ollama is the
  scoring Mac's version, 0.40.19.
- **Recipe:** `../gemma4-12b-v3-q8/score.sh`'s: the eight suites, no guide, T=0, seed 42, two repair rounds, the
  Aether 1.0 release binary as grader. The recorded reading is 95 (102) of 126 (`../gemma4-12b-v3-q8/RESULTS.md`).
- **Passes:** a full pass (`r0`) and a repeat (`r1`) back to back; the repeat is the A/A for any score difference.
  Then `../gemma4-12b-v2-q8/measure_speed.py`, the method behind the recorded 39.4 tok/s.
- **Sampler:** `sampler.sh`, every 5 seconds from the baseline to the end: the runner's RSS, `ollama ps`, swap, the
  swap-out counter, the memory-pressure level and the active, wired and compressor pages.

## Files

| file | what |
|---|---|
| `score.sh` | the run: checks (grader, model build, wired limit), the sampler, a 60-second baseline, smoke, `r0`, `r1`, speed |
| `sampler.sh` | the 5-second sampler |
| `destinations.json` | `../gemma4-12b-v3-q8/destinations.q8.json` with a destination id that names no machine |
| `verdict.py` | applies the fit test to the run's output and prints the verdict and the reported numbers |

## How to run it

On the desktop, with its production services stopped and its pool members parked first (the fit test's "other
processes" rule), from a clone of aether at the commit that holds this directory:

```sh
nohup bash training/training_runs/i6a-desktop32-gemma4-12b-v3-q8/score.sh > /dev/null 2>&1 &
python3 training/training_runs/i6a-desktop32-gemma4-12b-v3-q8/verdict.py ~/i6a/out   # after "DONE" in score.log
```

The output stays in `~/i6a/out` on the desktop until the reports are packed and committed here with the verdict.

## Result

Not run yet.
