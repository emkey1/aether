# fl12b-20261212: fl12 at full size (started 2026-12-12)

**Why.** Step 1 of `../../PLAN-v3f-coverage.md`, which the owner approved on 2026-12-12 ("Yes, go ahead"). The pilot
(`../fl12-20261212/`) made 62 pairs from 99 usable tasks. This batch aims at about 300 pairs with them: about 25 per
feature.

## What changes from the pilot

- **Categories:** as 273e188 and e126701 reworded them.
  - Every category whose data is fixed writes that data out.
  - `int_map_join` asks for a join.
  - `mstream_bytes` asks for the bytes of texts.
- **Weighting:** five passes of `tasks --features` to cumulative counts 120, 208, 253, 337 and 389.
  - The first pass covers all twelve features.
  - Each later pass drops the features whose pairs the earlier passes should already cover, judged by the pilot's
    yield per task.
  - The last pass is `int_map_join`, `mstream_bytes`, `sorted_by` and `toon_keys` only: the pilot made no pairs for
    those four.
- **Solving:** the same card, the 1.2 medium guide with fl12's `forms_1_2.md` (`run.sh`, with the pilot's
  `merge_solvers.py`).

Everything else, harvest's form check included, is as in the pilot.

## Known defects

`known_defects.json` (added 2026-12-27) lists 1 of this batch's frozen tasks whose expected output is wrong for its statement, whose statement leaves out its data, or whose statement contradicts its output. They were found by reading the tasks the Dory2 self-distillation runs got wrong the same way with and without the guide (`../sd1b-20261227/README.md`, "Task defects"). Harvest makes no pair of them; each is repaired in `../sd1r-20261227/`. The tasks and reports here are unchanged.
