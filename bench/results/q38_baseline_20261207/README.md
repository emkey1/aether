# Qwen3.8-Flash-Next before an Aether fine-tune (guided)

The baseline that a fine-tune of Qwen3.8-Flash-Next will be compared with: the production model as served,
on the dev 1.2 grader, with and without a guide. `python3 bench/results/q38_baseline_20261207/summarize.py`
prints every number below from the packed reports, and checks its counts against the harness's own.

| | |
|---|---|
| Model | Qwen3.8-Flash-Next, NVIDIA's FP4-Local build with MTP, as served in production (host-c, through T'Ra) |
| Grader and guides | main `0e6a7f2`, language `2026-12-07-13` (1.11-dev), binary sha256 `639b5c92…`; medium guide `2026-12-07-1` |
| Harness | `tools/aether_doc_bench.py` of `0e6a7f2`, two workers, seed base 42, up to two repair rounds (U3: none) |
| Thinking off | temperature 0, 8,192 output tokens |
| Thinking on | `reasoning_effort` medium, temperature 1.0, top-p 0.95, top-k 20, 32,768 output tokens |

`driver/` holds the scripts and destinations that ran it, with fleet names replaced.

## Result

| Unit | Tasks | First try | After repair | Wall time |
|---|---|---|---|---|
| U1: thinking off, no guide | 126 | **0** (0.0%) | 13 (10.3%) | 2 h 01 min |
| U2: thinking off, medium guide | 126 | **116** (92.1%) | 124 (98.4%) | 48 min |
| U3: thinking off, no guide, fresh tasks | 200 | **0** (0.0%) | (no repair) | 1 h 39 min (218 cases) |
| U4: thinking at medium effort, medium guide | 126 | **120** (95.2%) | 126 (100%) | 4 h 11 min |

| Suite | n | U1 first | U1 after | U2 first | U2 after | U4 first | U4 after |
|---|---|---|---|---|---|---|---|
| v2_pos | 35 | 0 | 6 | 33 | 35 | 35 | 35 |
| hard_v2 | 14 | 0 | 0 | 13 | 14 | 12 | 14 |
| hard_nontoon | 5 | 0 | 1 | 3 | 5 | 5 | 5 |
| cs | 19 | 0 | 5 | 18 | 18 | 18 | 19 |
| frontier | 15 | 0 | 0 | 15 | 15 | 15 | 15 |
| frontier_algo | 14 | 0 | 0 | 14 | 14 | 13 | 14 |
| frontier_spec | 12 | 0 | 1 | 11 | 12 | 10 | 12 |
| sealed_toon | 12 | 0 | 0 | 9 | 11 | 12 | 12 |

**Without a guide the model does not write Aether.** Every first try in U1 and U3 fails to compile:
of the 326, 231 stop at SYN-001 (most often `import`, `func` and `var`, then a function with no return
type, `struct`, `return`), 78 at TYPE-001 (a declaration whose type cannot be inferred from its initializer),
12 at FX-001. That is the gap a fine-tune has to close, and the
condition it will be scored in.

**With the medium guide the model is near the ceiling** (92% first try), so a fine-tune's gain cannot show
there. Thinking gains 7 first tries and loses 3 (net +4, sealed_toon +3), and repair reaches 126 of 126, at about
five times the wall time.

## Read these before quoting a number

- **U3 was capped at its first 200 tasks** (owner, 2026-12-07) of the 1,026 frozen fresh tasks in
  `training/distill/fv3-20261105/tasks_frozen.json`, in file order. The report holds 218 measured cases,
  since two workers finish out of order; the score is of the first 200 (`U3_capped200_summary.json`, the
  harness's own summary of them), and the 18 others are also 0.
- **Four of those 200 tasks are defective** (found 2026-12-09): their expected output contradicts their own
  wording, and the prompt showed both. `training/distill/fv3-20261105/known_defects.json` lists them and
  readings now leave them out, which makes U3 0 of 196. The report and its summary are unchanged.
- **The model scored here is not the one a fine-tune will be served as.** Production runs NVIDIA's FP4-Local
  build, which cannot be reproduced for a fine-tune; the fine-tune will be quantized from the FP8 base by
  other means. A paired comparison should score the base and the fine-tune in the same format, and treat this
  set as the production reference.
- **The binary is a standalone build** (`skew_guard.ok` false, run with `--allow-skew`): its version carries no
  commit, so the tie to `0e6a7f2` is the dev tree it was built in and its sha256.
- **Two U4 suites took a second try.** frontier and frontier_algo each had one case come back unmeasured
  (an infrastructure failure, not a model answer) on the first try; the harness resumed and measured it on the second.
  Each report holds only the measured case, and no report has an infrastructure failure.
- **No token counts.** The queue does not pass usage through, so the reports carry none; the cost of thinking
  is wall time on a shared queue, which other work also used.
- **A first pass on 1.1** (language `2026-12-04-6`) was stopped after part of U1 when the owner moved the
  baseline to dev 1.2; it is not archived.
- **The harness of `0e6a7f2` did not stop a parallel run on SIGTERM** (fixed in `b7979fc`), so the U3 cap
  ended the run with SIGKILL after the checkpoint held the first 200 tasks. The checkpoint is written
  atomically after every case, and no case was lost.
