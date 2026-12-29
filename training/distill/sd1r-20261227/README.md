# sd1r-20261227: 23 defective pool tasks, repaired (2026-12-27)

**Why.** `fl12-20261212/known_defects.json` lists twelve tasks whose statements describe their data ("a fixed list
of 12 items", "a fixed array of records") without writing it out, so no program can earn the frozen output from the
wording. They fell in the pool of the Dory self-distillation batches (`sd1-20261226`, 5 of them; `sd1b-20261227`,
7), which leave them out. The owner asked to fix them where they can be fixed (2026-12-27).

**The fix.** fl12's packed Python report keeps the program whose stdout was frozen for each task, and every one of
those programs still prints its task's frozen output exactly. Its data literal is written into the statement as
records, one per line, in the field names the statement already uses (`{sku: "A001", binId: 100, weight: 10.5}`),
after the sentence that describes the records. Nothing else in the statement and nothing in the expected output
changes. Where the statement gives a count ("12 items"), it matches the records. Four outputs (`0003`, `0066`,
`0067`, `0070`, the rounding and tie cases) were checked against the data by hand.

**Eleven more** came from reading the 34 `sd1b-20261227` tasks that the model got wrong the same way unguided and
guided (`../sd1b-20261227/README.md`, "Task defects"). Five frozen outputs were wrong for their own statement and are
recomputed from it (`f3` 1448, 1476, 1328, 0081 and `cv1b` 0060). One statement left out its data, taken as above
from the freezing program (`fl12b` 0206). Two statements contradicted their own output and are reworded to match it
(`f3` 0039, 0127). Those eight are now listed in their batches' `known_defects.json`. Three statements allowed another
reading and are reworded to say what the frozen output does (`f2` 0141, `f3` 0542, `f1` 0083); their originals are
sound, so they are not listed. Each repaired task's `fix` field says what changed. Every new expected output was
computed from the statement's data, not copied.

**Ids.** Each repaired task is its fl12 id plus `_fix`, with `fixed_from` naming the original. The source batches'
tasks and reports are unchanged.

**Pipeline.** As `sd1-20261226`: the tuned Dory filter with no guide, then the medium-guide solve of the failures,
harvest, and the pair check. `provenance.json` is `sd1-20261226`'s, which covers fl12.

## Results

`run.sh filter` then `run.sh solve` (with `D` set to this batch's directory), as in `sd1b-20261227`.

**Filter** (no guide, no repair): dory2-4b-v1 passes 17 of the 23 repaired tasks. Unrepaired, each of the 23 was either skipped as a known defect or failed by the model, in sd1-20261226 or sd1b-20261227.
It fails three `sorted_by` tasks (`fl12` 0063, 0065, 0066), `fl12b` 0206
(also `sorted_by`), `f3` 0039 and `f3` 0542.

**Solve** (the medium guide, two repairs): 2 of the 6 exact. Both are `sorted_by` tasks whose programs do not use
`sorted_by`, so harvest drops them: **no pairs**. The repairs matter for measurement more than for this
batch's yield: 23 tasks that scored every model as wrong now score fairly.
