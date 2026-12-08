# Training data re-check against 1.2 — 2026-12-08

Question, before a fine-tune is trained and scored on Aether 1.2: does every
program in the training data still compile, run and print what it printed, and
does the data say anything 1.2 made untrue? This follows
`training_data_recheck_2026-12-04.md`, which asked the first half for 1.0, 1.1
and main.

Builds: 1.1 (language 2026-12-04-6) and the 1.2 release (2026-12-08-11, tag
`1.2`, binary sha256 `3afbf498…`). Commands, from the repository root:

```sh
python3 tools/recheck_training_data.py --bin 1.1=<1.1 aether> --bin 1.2=<1.2 aether> --out recheck.json
python3 tools/aether_specialization_build_dataset.py --check-gates --aether-bin <1.2 aether>
```

## Answer

**No program changed.** Every Aether program in `v3d-20261204`, the seed pairs,
the distilled pairs and the corpus compiles, exits and prints on 1.2 exactly as
on 1.1, and none draws a new warning. Every build gate passes on 1.2 (records
built and run, drill polarity, golden backstop, oracle metadata, decontamination
against the 11 board manifests).

Three things had drifted, and `v3e-20261208` fixes them:

- **26 repair prompts quoted older diagnostics.** 1.2's hints give the line to
  write (`fx { println("hello"); }`, `let doc: ToonDoc; fx { doc =
  toon_parse_file("jobs.json"); }`, `loop i2 in 0..3 {`), where 1.1's gave a
  template. The codes are unchanged. Each stored fix was read against its new
  hint: 14 hold the hint's line as written, the other 12 are a second valid fix
  (another name, `1..4` for `1..3 + 1`, the loop inside the `fx` block, a record
  literal where the hint moves a constructor out), and none does what its hint
  warns against.
- **Five repair pairs were void.** Under D122 a function that writes an array
  parameter and never returns it changes the caller's array, so the broken half
  of five ARR-001 drills runs and prints the right answer. `98b47cc` retired
  them before the tag; v3d still held them.
- **Six seed instruction prompts said what 1.2 made untrue**, in passing: "a
  mutated array parameter is invisible to the caller", "a `Void` helper writing
  into an array parameter would change only its own copy", "Map keys are Text"
  (D121 gave maps Int keys). `89a1659` rewords them to what holds on 1.2 (a
  function that returns its array parameter works on a copy; this map's keys
  are Text). No solution or expected output changed. A scan of every prompt,
  note and repair text for the same claims finds no other.

## What was checked

| Pool | Programs | Same on 1.1 and 1.2 |
|---|---|---|
| v3d-20261204 | 2,356 instruction, 87 repair (fixed halves) | all |
| Seed instruction pairs | 392 | all |
| Seed repair pairs, fixed halves | 82 | all |
| Distilled Aether pairs (d1 to d5, f1 to f3) | 1,436 | all |
| Corpus candidates | 969 run, 14 compile-only | all; 17 `environment_dependent` ones differ from their goldens on both, as before |

One corpus program still warns (NARROW-001, the harvested prime sieve; it is
not canonical and no dataset selects it). The older datasets and the
`out_cs_aug*` exports are as the 2026-12-04 note left them, except that a few
of their failing programs now run: they wrote an array parameter in a `Void`
function, ARR-001 until D122.

## v3e-20261208

v3d's settings (`training/seed_repair_pairs.json`, at most 220 Python pairs, no
system message, the default instruction inputs), built by
`aether_train_run.py`'s dataset stage on the 1.2 release binary at `89a1659`.
Against v3d, record by record:

- Instruction: the same 2,576 records by id. Six prompts differ, the rewordings
  above; every answer is byte-identical.
- Repair: 82 records, v3d's 87 less the five retired drills. 26 prompts quote
  1.2's diagnostic; every fixed program is byte-identical.
- Stamps: every record says 2026-12-08-11; the mix names the medium guide
  2026-12-08-1 as its reference document.
- On 1.2 every program prints its stored output with nothing on stderr, and 81
  of the 82 broken halves print exactly the diagnostic their prompt shows;
  `repair_float_formatting` is advisory and runs, as before.

## What the data does not hold

- **Nothing 1.2 added.** No record uses `Map[Int, T]`, a slice write, a value
  read straight off a call, or one of the twelve new builtins (the corpus's
  `308_searching_*` define their own `binary_search`). No record has a `Void`
  function that writes its array parameter. A model trained on v3e writes the
  1.1 forms of these, which 1.2 still accepts; pairs that teach the new forms
  would be new data and are not part of this re-check.
- **Eight pinned drill lines are in older wording** (advisory; the builder puts
  the live diagnostic in the prompt, and `refresh_drills.py --write` updates the
  pins).

## Fresh tasks to score on

Checked by id, by expected output and by 5-gram overlap of the task text
against every v3e record:

- **fv3's 1,026 frozen tasks** (`training/distill/fv3-20261105/`): none appears
  in the data. They are a clean held-out set for a model trained on v3e.
- **The 1,776 frozen tasks of f1 to f3**: 298 of them are training records (the
  targeted pairs v3 added). Only the other 1,478 are held out.
