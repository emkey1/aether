# Training data re-check against 1.0, 1.1 and main — 2026-12-04

Question: v1.x is meant to stay backwards compatible, but bug fixes and closed
holes could still change what a training program does. Does every program in the
training data still compile, run and print what it printed when the data was
built?

Builds: 1.0 (language 2026-10-30-1), 1.1 (2026-12-04-6) and main (2026-12-04-40,
e55c65e). Command, from the repository root:

```sh
python3 tools/recheck_training_data.py --bin 1.0=<1.0 aether> --bin 1.1=<1.1 aether> \
    --bin main=build/aether --out recheck.json
```

The tool runs each program the way the dataset builder does
(`run_aether` in `tools/aether_specialization_build_dataset.py`) and lists every
item whose result on a later build differs from its result on the first. Python
solutions are not run.

## Answer

**No program changed between 1.0 and main.** Every Aether program in the built
datasets, the corpus, the seed pairs and the distilled pairs compiles, exits and
prints on 1.1 and on main exactly as it does on 1.0. Two things drifted:

- Two seed programs now draw a warning (NARROW-001, since 1.1), though their
  output is unchanged; see "Programs that warn".
- 1.01 and 1.1 improved 27 of the diagnostics that the 87 repair prompts in v2,
  v3 and v3c quote. Every fixed program in those pairs is still right.

Both are fixed in `v3d-20261204`: v3's inputs and settings, rebuilt on
2026-12-04-41 after the warned programs were written with `int(...)`.

## What was checked

| Pool | Programs | Same on 1.0, 1.1 and main | Different from the stored result, on every build |
|---|---|---|---|
| v2-20261101, v3-20261104, v3c-20261118 (built on 1.0) | 2,058 / 2,356 / 2,356 instruction, 87 repair each | all | none |
| v1-20261021 (built on 2026-10-20-12) | 1,761 instruction, 87 repair | all | 1 (TYPE-001, a pre-1.0 change) |
| Datasets built 2026-10-15 to 2026-10-19 (l1, toon, algo, distill, modern, r6, r7) | 7,011 instruction, 461 repair | all | 51 to 187 each, see below |
| `out_cs_aug*` exports (July and August) | 4,536 instruction, 283 repair | all but 3, see below | 25 to 96 each, see below |
| Seed instruction pairs | 392 | all | none |
| Seed repair pairs (default, qwen25, granite), fixed halves | 179 | all | none |
| Distilled Aether pairs (d1 to d5, f1 to f3) | 1,436 | all | none |
| Corpus candidates, union of the four manifests | 986 run, 14 compile-only | all | 16, all flagged `environment_dependent` |

"Same on every build" is the column that answers the question. The three
exceptions are one program, `18_markov_chain`, in three exports: it draws random
numbers, and main happened to print the stored line where 1.0 and 1.1 did not.
The corpus flags it `environment_dependent`.

## Programs that warn

A program that prints the right answer but also a warning is `ok_warns`. Across
every pool only NARROW-001 appears, in three programs that v3 trains on:

- `stdlib_clock_now_text_shape` and `stdlib_clock_log_prefix` (seed instruction
  pairs) assign `realtimeclock()` to an Int. Clean on 1.0; since 2026-12-03-1,
  when NARROW-001 began to see builtins, each such line warns that the fraction
  is dropped.
- `22_armstrong_number` (corpus) adds `pow(digit, power)` to an Int. It warned
  on 1.0 already.

All three are written with `int(...)` since 2c9395f, as the warning says, and
print the same. One more corpus program, a harvested prime sieve, warns the same
way; it is not canonical and no dataset selects it.

## Repair prompts quote older diagnostics

The broken half of each repair pair is run too, and its stderr compared with the
diagnostic the prompt shows. In v2, v3 and v3c (built on 1.0) 86 of 87 matched on
1.0; on 1.1 and main, 59 match, and 1.1 and main print the same thing for all 87:

- 26 have the same code and new text. Mostly a hint was added: FX-001's "put it in
  an `fx { ... }` block in this function's own body" (14 prompts), TOON-001's
  "take its root first, `toon_root(doc)`", SCOPE-001's "did you mean
  'length(s)'?" and the declared-in-an-ended-block hint. Four lost a repeated
  line. Two were rewritten: `..=` is now named ("`..=` is not Aether syntax: a
  range is `a..b`") and a contract placed after the signature now says to move
  it up.
- 1 changed code: the out-of-range text index, a bare `Runtime Error` on 1.0, is
  `[ARR-003]` with a hint since 1.01.
- 1 (`repair_float_formatting`) is advisory by design: its broken half runs, on
  every build.

So a model trained on these prompts learned each fix from a terser message than
the one it will now see. The fix itself is unchanged in every case. The seed
files pin five of these lines in older wording (`repair_toon_doc_vs_root`,
`repair_toon_root_before_get`, `repair_post_on_signature`,
`repair_inclusive_range`; `repair_real_modulo`'s pin matches no build). This is
not a defect: the builder puts the live diagnostic in the prompt and keeps the
pin as `stored_diagnostic`, so rebuilding the dataset on main gives current
messages without editing the seeds.

## v3d-20261204

The owner asked for v3 rebuilt on main (2026-12-04). `v3d-20261204` is v3's
settings (`training/seed_repair_pairs.json`, at most 220 Python pairs, no system
message, the default instruction inputs) built through `aether_train_run.py`'s
dataset stage on 2026-12-04-41 at 2c9395f. Against v3, record by record:

- The 2,576 instruction and 87 repair records are the same records (by id);
  nothing was added or dropped (the corpus selection, the
  benchmark-overlap drops and the Python cap pick the same records).
- Instruction records: three answers differ, the `int(...)` rewrites above
  (`stdlib_clock_now_text_shape`, `stdlib_clock_log_prefix`,
  `22_armstrong_number`). Every other prompt and answer is byte-identical.
- Repair records: the 27 prompts above quote today's diagnostic; every fixed
  program is byte-identical. `repair_string_one_based_index`'s
  `stored_diagnostic` is the ARR-003 pin of 02d1190.
- Stamps: every record says 2026-12-04-41; the mix names the medium guide
  2026-12-01-1 as its reference document, where v3 named 2026-10-28-1.
- On 2026-12-04-41 every v3d program prints its stored output with nothing on
  stderr, and every broken half but one prints exactly the diagnostic its prompt
  shows; `repair_float_formatting` is advisory and runs, as in v3.

v3d is a dataset, not a decision to train on it: a run that uses it names it in
its own config.

## Datasets built before 1.0

The datasets built from 2026-10-15 to 2026-10-21 and the `out_cs_aug*` exports
have programs that fail on 1.0 as they do on main. They broke before the 1.0
freeze, mostly by the D72 rename of builtins to snake_case (`formatfloat` 586
times, `copy`, the `mstream*` names, `fileexists`, `setlength`, `itoa`) and
zero-based text indexing (ARR-003). v2, v3 and v3c replaced them; rebuild them
before any reuse.

## The corpus programs that differ

The 16 corpus programs whose output differs do so identically on all three
builds, and every one is flagged `environment_dependent` in its manifest (random
walks, Monte Carlo, card shuffles, the clock, network calls, host paths, the AI
capability probe), which the dataset builder already excludes.
