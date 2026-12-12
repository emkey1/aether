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

## After the pilot (each step needs the owner's yes)

- **Scale** to about 300 pairs, the size of `f3-20261103`'s targeted batch, weighted toward the features the pilot
  shows the solvers can write.
- **Dataset** `v3f`: `v3e-20261208` plus the batch's Aether pairs, nothing else changed (one change per run). The
  batch's Python pairs stay out, as in v3.
- **Runs and the reading:** a Gemma 4 12B retrain on `v3f` at the v3 recipe and two seeds, scored on the feature
  suite and the board against seed 42 and v3, with the reading written before any model answers.

## What it does not do

No model's output becomes training data before the owner's yes on the dataset. The feature suite's tasks are never
read for task writing; only the board check reads them, to keep the batch away from them.
