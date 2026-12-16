# fl12-20261212: pairs that teach the forms Aether 1.1 and 1.2 added (drafted 2026-12-12)

**Why.** Every 1.2-era fine-tune (Gemma 4 12B v4 and its seed 42, Qwen4-35B-A3B, Qwen3.8-Flash-Next, MiMo 9B) trained
on `v3e-20261208`, which is v3's data re-verified on 1.2: 2,655 of its 2,658 records answer exactly as v3's do, and
none uses a form 1.1 or 1.2 added (`../../training_data_recheck_2026-12-08.md`, "What the data does not hold"). On the
124-task feature suite (`bench/tasks_lang_1_2.json`, `docs/benchmarks/lang-1-2-features.md`) the published v3 and
seed 42 score 79 and 74, and no model solves the MStream byte, `sorted_by` or checked-write tasks. On 2026-12-12 the
owner asked for a batch that teaches the forms ("Yes, draft the batch").

## The pipeline

`tools/aether_distill.py` as for `f3-20261103` and `c1-20261118`, with one change: `tasks --features`.

- **Tasks:** the open lane (T'Ra `large-open`, members marked `training_use: allowed`) writes language-neutral
  statements in the eleven feature categories of `FEATURE_CATEGORIES`, each a data shape whose most direct Aether 1.2
  program uses the form: Int-keyed maps (counting, and joins), an array changed in place by a function, slice
  writes, `xs += [x]`, `binary_search`/`lower_bound`/`unique`, `toon_encode`, `json_escape`, `toon_keys` with
  `toon_key_or(..., [])`, MStream bytes, `sorted_by` on a type with methods, and the checked writes. Each task records
  its feature. The usual duplicate and board checks apply; the board check now also covers the feature suite
  (`FUTURE_BOARD_MANIFESTS`), so no statement near one of its tasks is kept.
- **Which models write.** On 2026-12-12 the open lane's live members are Qwen3.8-Flash-Next and Bonsai 2 27B, both
  marked `training_use: allowed`; MiMo is parked while the training host runs other jobs. The owner agreed the same
  day that Flash-Next's output may train ("Yes"), so `provenance` runs with `--allow qwen38-flash-next` beside the
  defaults (MiMo-V2.6-Flash, Bonsai 2 27B), and every pair names the models that served its requests.
- **Python:** the open lane, output hidden; its stdout becomes the expected output (`freeze`).
- **Solve with the guide:** the guided untrained Qwen3.8-27B, then the open lane with the guide on what it misses, two repairs
  each, graded by the 1.2 release binary. The guide is the 1.2 medium guide with `forms_1_2.md` appended: the medium
  guide still writes an Int key as `m[int_to_text(k)]` and lists neither the MStream byte calls nor the checked
  writes, so without the note a solver would answer the 1.0 way. Every example in the note was run on the 1.2 build.
- **Harvest:** a pair is kept only if its program prints the frozen output **and uses its task's form**
  (`uses_form`; a right answer written the 1.0 way is dropped and counted). Against the suite's references the checks
  pass every reference that uses the form; against v3e's 2,356 Aether programs they find one in-place array write and
  nothing else. Then `aether_specialization_check_pairs.py` and the dataset gates, as for every batch.
- **Pairs are rendered with no guide**, in the board's prompt format, as before: the fine-tune learns to write the
  forms without being told about them.

## Pilot first

About 110 tasks (ten per category), through every stage to harvested pairs, stopping before any dataset or training.
It reports, per feature: tasks kept, Python frozen, solved by each solver, dropped by the form check, pairs kept; and
the time each stage took. Those numbers size the batch.

The pilot runs the two solvers in the other order (owner, 2026-12-12): the scoring Mac was busy for a day, so the open
lane solved every frozen task first (`ONLY=open bash run.sh`, from the proxy host), and the 27B then solves every task
on the scoring Mac. `merge_solvers.py merge` keeps the 27B's program wherever harvest would keep it and the open
lane's only where the 27B's would be dropped, as the usual order does, and the pilot gets each solver's yield on every
task. The first pass of task writing gave all five `int_map` tasks without their records (Python and the solvers
would each invent data, so none can agree); f216413 fixed the category, and those five are dropped.

## Pilot result (2026-12-12)

All stages ran; nothing went into a dataset. **62 pairs** from 99 usable tasks. All 62 pass `check_pairs` on the
1.2 grader, and `provenance` passed: every one of the 351 requests in the batch's windows went to Qwen3.8-Flash-Next,
`training_use: allowed`.

| feature | written | frozen | listed defective | 27B kept | open lane kept | pairs |
|---|---|---|---|---|---|---|
| `list_builtins` | 15 | 15 | 0 | 15 | 15 | 15 |
| `array_param_inplace` | 15 | 15 | 0 | 9 | 8 | 9 |
| `int_map` | 13 | 13 | 5 | 7 | 7 | 7 |
| `slice_write` | 15 | 14 | 0 | 7 | 7 | 7 |
| `list_append_store` | 7 | 7 | 0 | 7 | 7 | 7 |
| `try_write` | 7 | 7 | 0 | 7 | 7 | 7 |
| `json_escape` | 7 | 7 | 0 | 0 | 6 | 6 |
| `toon_encode` | 7 | 7 | 0 | 4 | 3 | 4 |
| `int_map_join` | 11 | 11 | 0 | 0 | 0 | 0 |
| `mstream_bytes` | 8 | 8 | 0 | 0 | 0 | 0 |
| `sorted_by` | 8 | 7 | 7 | - | - | 0 |
| `toon_keys` | 0 | - | - | - | - | - |
| **all** | **113** | **111** | **12** | **56** | **60** | **62** |

"Kept" means the program printed the frozen output and used its task's form. The 27B's program is the pair wherever
it was kept: 56 pairs, 54 of them first attempts. The open lane's program fills six more (`merge_solvers.py`).

- **The answers are right; the form is what fails.** Both solvers printed the frozen output on 97 or 98 of the 99
  tasks. Every task lost was lost to the form check. In `int_map_join` and `mstream_bytes` the statements did not need
  the form: they asked for set differences, not joins, and for byte lists, not text. e126701 (joins) and 273e188
  (bytes of a text) reword both categories for the next batch. In `slice_write` and `array_param_inplace` about half the right answers did without the form,
  even after the note's rules (ba7fe78) asked for it.
- **Defects.** `known_defects.json` lists twelve tasks whose statements describe their data without writing it out.
  The same model wrote the Python and the solver's answers, so a pair could agree with nothing to check against.
  Five are `int_map` tasks from before f216413, and seven are `sorted_by` tasks, which leaves that category with no
  usable task. e126701 asks every "fixed" category to write its data out. Harvest and the merge leave the twelve out
  (`known_defects_effect.md`).
- **`toon_keys`** got no tasks: its one request returned nothing (171 s), and the batch reached its count before the
  rotation came back to it.
- **Rounds.** Open-lane round 1 used the first note. Rounds 2 and 3 used the note with the "Write the 1.2 way" rules
  (273e188) and then the in-place and slice rules (ba7fe78), on the tasks still missing. The 27B used the final note.
  Round 2 added 19 kept answers and round 3 added 2.
- **Time:** task writing 22 min (17 requests), Python 33 min, open lane 63 + 37 + 8 min, 27B 40 min (all 111 tasks,
  two repairs each).
- **Records:** `tasks.json` and `tasks.log`, `tasks_frozen.json`, `known_defects.json`, `provenance.json`,
  `pairs.json`, and the six reports packed as `report__*.json.gz`. `pack_reports.py` replaced one hardware word in the
  reports, which also appears as a car part in task `dst_fl12_20261212_0036`. The plain files keep the task's
  wording, and `tools/public_hygiene_allowlist.txt` lists those lines.

## After the pilot (each step needs the owner's yes)

`../../PLAN-v3f-coverage.md` (a draft of 2026-12-12) proposes widening `v3f` with a second batch for `par`, files,
contracts, methods and JSON navigation. Until the owner decides, the steps below stand.

- **Scale** to about 300 pairs, the size of `f3-20261103`'s targeted batch, weighted toward the features the pilot
  shows the solvers can write.
- **Dataset** `v3f`: `v3e-20261208` plus the batch's Aether pairs, nothing else changed (one change per run). The
  batch's Python pairs stay out, as in v3.
- **Runs and the reading:** a Gemma 4 12B retrain on `v3f` at the v3 recipe and two seeds, scored on the feature
  suite and the board against seed 42 and v3, with the reading written before any model answers.

## What it does not do

No model's output becomes training data before the owner's yes on the dataset. The feature suite's tasks are never
read for task writing; only the board check reads them, to keep the batch away from them.
