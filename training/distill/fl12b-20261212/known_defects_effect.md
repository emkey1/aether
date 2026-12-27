# One defective task: what leaving it out changes (2026-12-27)

`known_defects.json` lists one of this batch's frozen tasks, found by reading the tasks the Dory2 self-distillation
runs got wrong the same way with and without the guide (`../sd1b-20261227/README.md`, "Task defects"). It is
repaired in `../sd1r-20261227/`. **Nothing recorded changes:** the task file and the reports are unchanged, the task
was never a pair in a batch, in `training/distilled/` or in a dataset, and no study's script scores this batch's
tasks through `scored_keys`.
