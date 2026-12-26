# sd1-20261226: Dory2.0-4B teaches itself (pilot, started 2026-12-26)

**Why.** The owner asked whether Dory can distill itself on Aether ("Yes, start the pilot", 2026-12-26). The first
Dory fine-tune (`../../models/dory2/runs/dory2-4b-v1.json`) passes 75 of 126 board tasks on first attempts with no
guide. The same model with the medium guide in its prompt writes correct Aether more often. This batch harvests that
gap: the guided model solves what the unguided model fails, and its exact programs become pairs the unguided model
trains on.

## The pipeline

`tools/aether_distill.py`, with no new task writing:

- **Tasks:** 600 frozen tasks (seed 42) from earlier batches whose prompts are not in `v3f-20261213`, the data
  dory2-4b-v1 trained on, de-duplicated by prompt. From `f1`, `f2`, `f3-20261103` (MiMo), and `fl12`, `fl12b`,
  `cv1b-20261212` (Flash-Next): 1,756 such tasks in all. Their statements and expected outputs come from those
  batches, and so does `provenance.json` (each source batch's check, copied with its date).
- **Not used:** `fv3-20261105`. Its 1,026 tasks were written for held-out measurement and nothing has trained on
  them, so they stay that way: they are the wider test of a fine-tune on this batch against dory2-4b-v1.
- **Filter:** dory2-4b-v1 (merged, bf16, loops 2, vLLM fork) answers each task as the board asks, no guide and no
  repair (`filter.json`, then `filter` writes `tasks_failed.json` and `tasks_passed.json`).
- **Solve:** guided Dory, the medium guide at 1.2 and two repairs, on the failures (`aether.json`). Base or tuned is
  chosen by which scores higher on the medium-guide board.
- **Harvest:** a pair is kept only where the program prints the frozen output exactly. Pairs are rendered with no
  guide in the board's prompt format, then `aether_specialization_check_pairs.py`, as for every batch.

The pilot stops at checked pairs. A dataset (`v3f` plus these pairs) and a second Dory run need the owner's yes.

## Results

To come.
