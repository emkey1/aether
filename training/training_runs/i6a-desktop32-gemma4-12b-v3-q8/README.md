# I6a: the published Gemma 4 12B at int8 on a 32 GB consumer desktop (run 2026-11-28; does not fit)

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
| `out/` | the run's output, every file scrubbed by `bench/results/pack_reports.py`: `samples.csv`, `events.csv`, `processes.txt`, `ollama-serve.log`, `speed.txt`, the reports packed (`r0/`, `r1/`, `tuned__smoke.json.gz`), and `speed_fresh.txt` (measured after the run, outside the test). `score.log` stays out: its summaries name held-out tasks |
| `repro/` | the repro on the scoring Mac (below): `repro.sh`, `sampler2.sh` and `destinations.json` as they ran, `timeline.py` and `scores.py` (both read either run's `out/`), and `out/` (no driver log, for the same reason) |

## How to run it

On the desktop, with its production services stopped and its pool members parked first (the fit test's "other
processes" rule), from a clone of aether at the commit that holds this directory:

```sh
nohup bash training/training_runs/i6a-desktop32-gemma4-12b-v3-q8/score.sh > /dev/null 2>&1 &
python3 training/training_runs/i6a-desktop32-gemma4-12b-v3-q8/verdict.py ~/i6a/out   # after "DONE" in score.log
```

The output was copied to `out/` here after the run; `verdict.py training/training_runs/i6a-desktop32-gemma4-12b-v3-q8/out`
prints the verdict below from it.

## Result (2026-11-29): does not fit

The run went from 2026-11-28 20:38Z to 2026-11-29 00:29Z at 8d5326d. By the fit test (`verdict.py out`):

| pass | wall time | 1. GPU at 32K | 2. swap peak (baseline 148 MiB, allowed +1,024) | 3. never critical | 4. no infra failure or restart | peak in use |
|---|---|---|---|---|---|---|
| r0 | 1.81 h | yes, every loaded sample | yes, 606 MiB | yes (warning in 291 of 1,282 samples) | yes | 27.8 GiB |
| r1 | 1.96 h | yes, every loaded sample | **no, 35,645 MiB** | **no:** critical once, at 00:11:57Z (warning in 1,189 of 1,393) | yes | 28.0 GiB |

No process above 0.5 GiB ran outside the allowed set, and the server log has no load error. By the test's card rule, no
card may say this format runs on a 32 GB desktop.

Reported, not deciding:

- **Scores:** 65 (69) main, 31 (33) held-out, 96 (102) of 126 in both passes, beside the recorded 95 (102); none of the
  73 main first attempts differs between the passes (the A/A).
- **Speed:** 9.8 tok/s by `measure_speed.py` after the repeat, as the test fixed, with 33 GB in swap. On a fresh load
  after the model was unloaded, 11.3 tok/s (`out/speed_fresh.txt`, measured after the verdict). The scoring Mac's
  figure is 39.4.
- **Peak runner RSS:** 12.1 GiB in both passes. RSS does not see the growth below.

### What failed: the runner's memory

The model's own size was not the problem: through r0 the runner was 21 to 27 GiB by `ollama ps` SIZE (12.1 GiB
resident). In r1, from the frontier suites on, it rose to 56 GiB by the end of `sealed_toon`, and swap rose with it;
resident memory stayed at 12.1 GiB throughout. Unloading the model brought swap back to 158 MiB. From
`repro/timeline.py out --every 1800` (SIZE converted to GiB):

| UTC | pass | `ollama ps` SIZE, GiB | swap, MiB |
|---|---|---|---|
| 20:38 | baseline | – | 148 |
| 21:08 | r0 | 23.3 | 233 |
| 21:38 | r0 | 24.2 | 176 |
| 22:08 | r0 | 25.1 | 177 |
| 22:38 | r1 | 25.1 | 162 |
| 23:08 | r1 | 29.8 | 3,077 |
| 23:38 | r1 | 38.2 | 14,238 |
| 00:08 | r1 | 47.5 | 30,014 |
| 00:29 | speed check | 54.9 | 33,044 |

### The repro on the scoring Mac (2026-11-29)

At the owner's request the same workload ran again on the scoring Mac, where there is enough memory for the growth to
show without swap. `repro/repro.sh` ran from a scratch directory holding it, `sampler2.sh`, `destinations.json` and a
worktree of aether at 8d5326d. It used the same model build, Ollama 0.40.19, the 1.0 grader, the recipe and the eight
suites, with these differences:

- a private `ollama serve` on its own port, with `OLLAMA_NUM_PARALLEL=2` (the desktop's automatic choice; the
  server's log confirms 2) and no pruning;
- three passes back to back;
- `sampler2.sh` records the runner's footprint as footprint(1) gives it, Metal buffers included. `ollama ps` SIZE
  stays within 3 GB of it over all 1,946 loaded samples, which is why SIZE stands in for it on the desktop;
- a guard that stops the run if swap passes 1 GiB, pressure leaves normal, or the runner passes 64 GiB. It never
  tripped.

The repro ran from 06:27Z to 09:22Z. `repro/timeline.py repro/out` and `repro/scores.py repro/out` give:

- **Growth:** the footprint rose in a saw-tooth, reaching 49.4 GiB in r0, 59.3 in r1 and 60.9 in r2. From r2's `cs`
  suite through `frontier_algo` it held between 54 and 61 GiB. On both machines most of the climb comes in the
  held-out suites. Swap stayed at 13 MiB or less and pressure stayed normal.
- **Release without a restart:** one runner process ran from load to unload (one PID in every sample, one start and
  one stop in the server log). Even so, the footprint fell by 5 GiB or more within 30 seconds nine times, and in r2's
  last suite it fell from 42.7 to 12.7 GiB.
- **Scores:** 63 (68) main, 32 (35) held-out, 95 (103) of 126 in all three passes, with no main first attempt
  differing between them. The recorded reading on this Mac is 63 (68), 32 (34), 95 (102). The desktop's r0 differs
  from this Mac's r0 on 2 of 73 main first attempts, both passing only on the desktop.

**Reading:** the memory is not lost, since the runner gave it back without a restart, which a leak cannot do. It
behaves like a cache or allocator pool whose size is not bounded by the machine's memory. On this Mac it levelled
off near 61 GiB. On the desktop it had reached 56 GiB, well past the 32 it has, and was still rising when r1 ended.
Two things are not known, because neither run looked inside the runner:

- what sets that ceiling;
- why the desktop's r0 stayed near 27 GiB while this Mac's r0 passed 40.

Finding the bound in Ollama's MLX runner is the next question. Any rerun with the runner capped or restarted
between passes is a new test, in a new file, as the fit test says.
