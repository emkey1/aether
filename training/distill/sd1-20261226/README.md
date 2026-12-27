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
  repair (`report__filter.json.gz`, then `filter` writes `tasks_failed.json` and `tasks_passed.json`).
- **Solve:** guided Dory, the medium guide at 1.2 and two repairs, on the failures (`report__aether.json.gz`). Base or tuned is
  chosen by which scores higher on the medium-guide board.
- **Harvest:** a pair is kept only where the program prints the frozen output exactly. Pairs are rendered with no
  guide in the board's prompt format, then `aether_specialization_check_pairs.py`, as for every batch.

The pilot stops at checked pairs. A dataset (`v3f` plus these pairs) and a second Dory run need the owner's yes.

## Results

All runs used aether 1.2 (`2026-12-08-11`) as the grader, temperature 0, seed 42, 8,192 output tokens, on the
training host. Scripts: `run_filter.sh` (the filter's first run; a later resume used the same destination on another
port) and `run_solve.sh`.

**Teacher choice.** Medium-guide boards (first attempt / final, of 126 cases): tuned 70/83 (no guide: 75/89), base
49/57 (no guide: 0/22). The guide lifts the base model from nothing, but it does not help the tuned one, and the
guided tuned model still beats the guided base model, so the tuned model is the teacher.

**Filter.** The tuned model passes 484 of the 595 measured tasks unguided (81%); 5 tasks with a known defective
output are left out of both splits. The 111 failures: 53 coded errors, 49 wrong outputs, 9 wrong exit codes.

**Solve.** With the medium guide and two repairs the tuned model solves 47 of the 111 exactly (37 on the first
attempt, 10 after a repair). The rest: 31 wrong outputs and coded runtime errors, mostly TOON (`TOON-GET-INDEX-ARRAY`,
`TOON-KEY-ARGS`).

**Harvest.** 33 pairs (26 first-attempt, 7 after a repair). 14 exact programs are dropped for not using their task's
feature form (`int_map_join` 5, `sorted_by` 3, `toon_encode` 2, `mstream_bytes` 2, `slice_write` 1, `json_escape` 1).

**Check.** 32 of 33 pass `aether_specialization_check_pairs.py`. The one failure (`dst_f3_20261103_0843`) prints a
`NARROW-001` warning. Two pairs at first failed for calling `toon_keys`: the check still listed it as an invented
name, but it is a builtin since language `2026-12-05-25`, so this batch's commit takes it off that list.

**Verdict.** Self-distillation works but yields little per task: 32 usable pairs from 600 tasks, about 5%. The tuned
model already passes 81% unguided, and the guide adds only 47 of the 111 it fails. Scaling to the 1,756-task pool
would give roughly 95 pairs. Not approved into `training/distilled/`: a dataset and a second Dory run wait for the
owner.
