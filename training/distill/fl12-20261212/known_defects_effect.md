# Twelve defective tasks: what leaving them out changes (2026-12-12)

`known_defects.json` lists twelve of this batch's 111 frozen tasks. Each statement describes its input ("a fixed
list of 12 items", "a fixed array of participant records") without writing it out, so its expected output does not
follow from its wording. The open lane wrote both the Python, whose output was frozen, and the solvers' answers. An
answer that agreed with that output may only share the same invented data.

## What it changes

- **Nothing recorded before.** The list was made on the pilot's day, before any reading of the batch. No study,
  model card or decision quotes a figure that counts these tasks.
- **The pilot's counts.** `harvest`, `harvest-python` and `filter` skip the listed tasks, so none becomes a pair.
  `merge_solvers.py` leaves them out of its counts. The pilot's figures are out of the 99 remaining tasks
  (`README.md`, "Pilot result").
- **The task file and the reports** are unchanged. `tasks_frozen.json` still holds the twelve, and the packed
  reports keep every answer given to them.

## Why these twelve

On 2026-12-12 every frozen task in the pilot was screened for literal data (numbers, comma-separated lines,
bracketed lists, quoted strings). The screen flagged twelve, and reading each statement confirmed it gave no data:
five `int_map` tasks written before f216413 asked that category for its records, and all seven frozen `sorted_by`
tasks. e126701 asks every category whose data is fixed to write it out in the statement.
