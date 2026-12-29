# Six defective tasks: what leaving them out changes (2026-12-27)

`known_defects.json` lists six of this batch's frozen tasks: four frozen outputs that are wrong for their own
statement (1448, 1476, 1328, 0081) and two statements that contradict their output (0039, 0127). They were found by
reading the tasks the Dory2 self-distillation runs got wrong the same way with and without the guide
(`../sd1b-20261227/README.md`, "Task defects"). **No study's verdict changes.**

## What stays as it was

- **The task file and the reports.** `tasks_frozen.json` and every archived report are unchanged.
- **Each study's recorded figures.** Result text stays as written on its date.
- **No pair.** None of the six was ever a pair in a batch, in `training/distilled/` or in a dataset.

## What changes when a script is re-run

Two studies score the f1 to f3 tasks through `scored_keys` and now leave the six out (`--with-defects` counts them).
Against their output with fv3's four already left out:

- `../../training_runs/qwen35-4b-la/compare.py`: 2,798 tasks become 2,792; the reading moves from +0.73 points
  [-0.32, +1.79] to +0.77 [-0.29, +1.81], still "no readable difference".
- `../fep-20261118/compare.py`: 2,798 become 2,792; the reading stays +0.25 points (its interval [-0.82, +1.32]
  becomes [-0.82, +1.36]), still "two epochs"; no other line moves by more than 0.05 points.

Each is repaired in `../sd1r-20261227/`.
