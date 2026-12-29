# cv1b-20261212: the coverage batch at full size (started 2026-12-12)

**Why.** The owner chose the fast path to replacement models on 2026-12-12 ("Yes, fast path"). That meant scaling
the coverage batch without waiting for a review of its pilot, and building `v3f` from every pair that passes the
checks. This is the scaled part: about 320 new tasks in `cv1-20261212`'s five categories, with at least 64 per
category. The pilot's 72 frozen tasks stay in `cv1-20261212` and are solved again with the ask. Earlier batches'
tasks count as duplicates, so none is asked twice.

**What changed after the pilot.** The pilot's guided 27B answered every `par_split` task (19 of 19) and every
`record_methods` task (18 of 18) exactly, but not one used `par` or a method. The statements are language-neutral,
so a sequential program meets them. The solvers now answer `tasks_asked.json`, the frozen tasks with one line from
`COVERAGE_ASK` added to each `par_split`, `record_methods` and `contracts` task. The line asks for the feature and
stays in the pair's prompt (`harvest --from asked`), as I9's specifications name the features a program must use.
The expected output does not change.

Everything else is as in `../cv1-20261212/README.md`:
- the card is the 1.2 medium guide, fl12's `forms_1_2.md` and cv1's `coverage_note.md`;
- the 27B solves first, then the open lane on what it misses;
- harvest keeps a pair only if the program uses its category's feature;
- `aether_specialization_check_pairs.py` checks every pair.

## Known defects

`known_defects.json` (added 2026-12-27) lists 1 of this batch's frozen tasks whose expected output is wrong for its statement, whose statement leaves out its data, or whose statement contradicts its output. They were found by reading the tasks the Dory2 self-distillation runs got wrong the same way with and without the guide (`../sd1b-20261227/README.md`, "Task defects"). Harvest makes no pair of them; each is repaired in `../sd1r-20261227/`. The tasks and reports here are unchanged.
