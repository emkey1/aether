# Plan: data that covers what v3e leaves out (drafted 2026-12-12)

**Status: running on the fast path (2026-12-12).** On 2026-12-12 the owner said "we need to figure out how to get
better results on the fine tunes", then "Yes, draft it" to a plan for the data and "Yes, go ahead" to the plan as
drafted. Later that day he said the published models "need to be replaced ASAP" and chose the fast path ("Yes, fast
path"). On 2026-12-14 I9-F became the deciding reading. The amendments below replace the plan where they differ,
and where the two differ, the later one wins.

## Amendment: the fast path (owner, 2026-12-12)

What the yes covers, as proposed to him:

- **Scaling without a pilot review.** The coverage batch scales to about 320 more tasks (`distill/cv1b-20261212/`).
  The pilot found the 27B wrote `par_split` and `record_methods` answers without the feature, so the solvers now
  answer the prompt with one line that asks for it (`COVERAGE_ASK`), kept in the pair.
- **The dataset yes, by rule.** `v3f` is `v3e-20261208` plus every pair of `fl12-20261212`, `fl12b-20261212`,
  `cv1-20261212` and `cv1b-20261212` that passes provenance, harvest's form check and `check_pairs`. Each batch is
  written to `training/distilled/` by the `approve` stage. Pairs are rendered with no guide, as in v3e.
- **One seed per model, back to back on the training host:** Gemma 4 12B (seed 42, the seed the owner chose for the
  1.2 release), then Qwen4-35B-A3B, then Qwen3.8-Flash-Next, each at its v3e recipe. This replaces Step 4's two
  Gemma seeds and the yes for each larger model after Gemma's reading. Each run's baseline is the v3e model of the
  same family: Gemma v4 and seed 42, the published Qwen4 and Flash-Next fine-tunes.
- **Scoring on the scoring Mac while the host trains the next model,** as a 4-bit or 6-bit GGUF through llama.cpp.
- **The guard margin is 3 points** for the board and the fresh tasks (decision 4).
- **Now, before any retrain:** the published Qwen4 cards recommend serving with the medium guide (done 2026-12-12,
  with the measured gains). Flash-Next gets the same note only once it is measured with the guide. The Gemma card
  already says to serve it without one: with either guide seed 42 lost 13 to 15 of 124 feature-suite tasks.

**The reading is Step 5's, per model, with one seed:** the feature suite's paired difference with a 95% bootstrap
interval above zero, and the board and the fresh tasks within 3 points of the baseline. With one seed per side a
difference is read against the earlier seed pairs' spread: two seeds of Gemma's recipe differed on 21 of 126 board
first attempts (v2) and on 125 of 1,026 fresh tasks (v3). A model that passes is a release candidate; publishing it still needs the owner's go.

## Amendment: I9-F decides (owner, 2026-12-14)

On 2026-12-14 the owner said I9 "is what we are building these fine tunes to do.  So it is really the most
important benchmark", and "Yes, build it please" to a fixed-spec I9 that decides (D126). This replaces the reading
above, for every v3f model not yet read and for those already read:

- **Primary:** I9-F's paired difference in passes against the same baseline as above (Gemma v5 against seed 42;
  Qwen4 v2 and Flash-Next v2 against the published v1), with a 95% bootstrap interval above zero. The frozen set is
  `bench/open_programs/fixed-20261214.json` (sha256 9960e97fa8339dc0): 40 specifications for each of I9's seven
  categories, written by DeepSeek V4.1 Flash with the medium guide and kept only when both judges print the expected
  stdout (`oracle-20261214.json`). It was frozen before any model under test answered it.
- **Guards, 3 points each:** the board, the fresh tasks, and the feature suite (the primary reading until now).
- **Reported:** the open I9, the published Gemma v3, and the untuned Qwen4 with the medium guide (does fine-tuning
  beat the guide on I9-F?).

Each model runs I9-F on the training host, one job at a time, from its shipped GGUF with no guide. Readings already
taken stay in the record and no longer decide.

## The question

Does data that covers the language v3e leaves out (the 1.1 and 1.2 forms, `par`, files, contracts and methods) make
a fine-tune write those programs, without losing what it does now? Every 1.2-era fine-tune trained on `v3e-20261208`:
Gemma 4 12B v4 and its seed 42, Qwen4-35B-A3B, Qwen3.8-Flash-Next and MiMo 9B.

## What the measurements show

**v3e barely holds these features.** It has 2,356 Aether programs, counted with I9's feature checks and fl12's form
checks on 2026-12-12:

| in v3e's Aether programs | programs | share |
|---|---|---|
| a `par` block | 14 | 0.6% |
| `write_file` or `append_file` | 10 | 0.4% |
| reading a file | 72 | 3.1% |
| a method inside a record type | 56 | 2.4% |
| `@pre` / `@post` | 46 / 42 | 2.0% / 1.8% |
| a `Map[` | 175 | 7.4% |
| any form 1.1 or 1.2 added (fl12's twelve checks) | 1 (an in-place write) | 0.0% |
| the 1.0 append `xs = xs + [v]` | 552 | 23.4% |
| the 1.2 append `xs += [v]` | 0 | 0.0% |

**The fine-tune fails where the data is thin.** The I9 runs (`bench/open_programs/`, 2026-12-12) asked each model to
write 20 original programs per category. "Tuned" is the Qwen4-35B-A3B fine-tune with no guide. "Base" is the same
model untrained, with the medium guide.

| category | tuned compiles | base compiles | the tuned model's first errors |
|---|---|---|---|
| records | 20 | 20 | none |
| numeric | 17 | 13 | |
| text | 16 | 10 | invented names (`indexOf`, `chrAt`) |
| contracts | 9 | 14 | SYN-001 4, SCOPE-001 3, ANN-001 3 (an annotation on the `fn` line) |
| toon | 8 of 15 specs | 18 | invented names (`json_parse`, `json_key`) |
| files | 5 | 19 | SCOPE-001 10: `rename` 7, `create_file` 2, `file_size` 1 |
| par | **0** | 15 | PAR-002 12 (a non-call statement inside `par`), PAR-001 3 |

The fine-tune does better than the guided base where v3e is dense (records, numeric, text). It does worse wherever
v3e is thin, and its errors are names and rules it never saw: `rename` for `rename_file`, statements inside `par`.
The same model, untrained, gets those rules from the guide.

**The feature suite says the same for the 1.1/1.2 forms** (`docs/benchmarks/lang-1-2-features.md`). The published v3
solves 79 of 124 tasks and seed 42 solves 74. No Gemma model solves an MStream byte task (0 of 6) or a `sorted_by`
task (0 of 4), and checked writes reach 1 of 4 at best.

**Why earlier data experiments looked flat.** d5 (286 ordinary pairs) and f3 (298 pairs from Gemma's own failures)
were read on the board, whose tasks look like v3e's. f3 showed no gain on the board's 53 held-out tasks (+5.7 points
[-5.7, +17.0]). It did show a gain on 1,026 fresh tasks (+3.70 [+1.90, +5.46], `distill/fv3-20261105/`). The board
is too small, and too close to the old data, to show a gain in coverage. The feature suite and I9 measure coverage
directly.

**The fl12 pilot shows the forms can be taught** (`distill/fl12-20261212/README.md`). From 99 usable tasks it made
62 checked pairs. Both solvers printed the right output on 97 or 98 of the 99. What failed was writing the form.

## The plan

### Step 0: the fine-tune with the guide (no training)

Run the Qwen4 fine-tune and seed 42 with the medium guide on I9 (the same category and oracle files) and on the
feature suite. This takes hours of scoring and no data.

- **If the guide closes most of the gap,** a short card shipped with the model is an improvement available now,
  while the data work runs.
- **If it does not,** the fine-tune has learned to ignore the guide, and only data will help.

Either answer sharpens the reading below.

### Step 1: fl12 at full size

The pilot's pipeline, with the categories as 273e188 and e126701 reworded them after the pilot's tasks were
written:
- every category whose data is fixed writes that data out;
- `int_map_join` asks for a join;
- `mstream_bytes` asks for text bytes.

`toon_keys` and `sorted_by` get their first usable tasks. The aim is about 300 pairs, weighted toward the features
that yielded few pairs per task. At the pilot's rate (62 pairs from 99 tasks) that means about 500 tasks.

### Step 2: a coverage batch for the 1.0 features v3e skips

There are five new categories in the same `tasks --features` mechanism. Each has a form check that reuses I9's
feature patterns, so a right answer without the feature is dropped, as in fl12:

| category | the statement asks for | form check |
|---|---|---|
| `par_split` | work split into independent parts, each computed into a result of its own, then combined | a `par` block |
| `file_roundtrip` | a program that writes, appends, reads back, renames or deletes its own files and reports | a write and a read (`write_file`/`append_file` and `read_file`/`read_lines`) |
| `record_methods` | record types that carry their own operations | a method inside a type |
| `contracts` | functions whose inputs and results meet stated conditions | `@pre` or `@post` on its own line |
| `toon_nav` | reading nested values from a JSON text with defaults for missing keys | `toon_key_or` or a typed getter |

- **The statements stay language-neutral.** Python answers them sequentially, and the I9 oracle runs showed that
  Python writes and reads files in the harness sandbox.
- **The solvers' note** (beside `forms_1_2.md`) gives the rules the fine-tune broke: only calls inside `par`, one
  record per branch, `rename_file` and the other real file names, an annotation on its own line, `&&` between
  clauses. Every example in it runs on the 1.2 build.
- **Pilot first:** about 15 tasks per category, as fl12's pilot, then about 60 pairs per category. That makes about
  300 pairs.

### Step 3: the dataset `v3f`

`v3e-20261208` plus the Aether pairs from Steps 1 and 2. Nothing else changes: the old records stay as they are, and
the batches' Python pairs stay out, as in v3.

This is one change, adding data that covers what v3e lacks, so its two parts cannot be told apart in the reading.
That is accepted on purpose: one run per part would double the training for a question that comes first. With about
600 new pairs, the feature data becomes about 20% of the Aether records. If the reading shows a loss on the board,
the next run caps it.

### Step 4: the runs

**Gemma 4 12B on `v3f`,** at the recipe of the 1.2 retrain (`gemma4-12b-v4`), two seeds, on the training host's job
queue. A Gemma run is the cheap one: about 3 hours of training by the v2 measurement, somewhat more with 23% more
records.

The baseline is the two v3e seeds already trained (v4 and seed 42). If Gemma gains, the same data then goes to
Qwen4-35B-A3B and Flash-Next, each under its own yes.

### Step 5: the reading, fixed before any v3f model answers

**Primary readings,** each for v3f's two seeds against v3e's two:
- **The feature suite:** 124 tasks, first try, no guide, the 1.2 grader. Report paired counts and the difference
  with a 95% bootstrap interval. v4 is scored on it first, to give the baseline its second seed.
- **I9:** each model's ladder (compiles, runs, prints its own spec, matches the oracle on confirmed specs), overall
  and for `par`, `files`, `contracts` and `toon`. The v3f files go to the report's `--corpus`, so a program close to
  a training pair is flagged.

**Guards:**
- **The board:** 126 unguided tasks, after repair.
- **Fresh tasks:** the 826 tasks of `fv3-20261105` that v3 and seed 42 were compared on (714 and 703). No model
  trained on them.

**The rule:** v3f is better if the feature suite's interval is above zero, and the board and the fresh tasks drop by
no more than a margin the owner fixes before the runs (proposed: 3 points). A gain on I9 alone is reported but does
not decide.

### Later, a separate run: modernize the old answers

552 of v3e's programs append the 1.0 way, and 33 key a map by an Int turned into text. A mechanical rewrite to `+=`
and to Int keys would keep a program only if the 1.2 grader gives it the identical output. That is `v3g`: a second
change, read against v3f in the same way. Rewriting training answers needs the owner's yes of its own, and it waits
for v3f's result. Until then the old append outnumbers the new one in the data. At the pilot's share (22 of 62
pairs use `+=`), 600 new pairs would bring about 210 uses of `+=`, against v3e's 552 old appends.

## Cost, measured on the fl12 pilot

| stage | per task | 500 tasks |
|---|---|---|
| task writing (open lane) | about 12 s | about 1.7 h |
| Python (open lane) | about 18 s | about 2.5 h |
| guided 27B solve, two repairs (the scoring Mac) | about 21 s | about 3 h |
| open lane on what the 27B misses | about 34 s | about 2 h at a 40% miss rate |

Each batch takes under a day of machine time, plus provenance, harvest and the pair checks (minutes). Training is
two Gemma runs. Scoring is the feature suite, the board, 826 fresh tasks and two I9 runs per model.

## Decisions for the owner

1. **This plan,** or a narrower one (fl12 alone as `v3f`, as fl12's README first proposed).
2. **Step 0** now, while the batches run.
3. **Flash-Next as a writer for the coverage batch.** The 2026-12-12 yes covered fl12. Bonsai 2 27B and MiMo are
   already allowed.
4. **The guard margin** for the board and fresh tasks (proposed: 3 points).
5. **Later:** scaling each batch, the dataset, the runs, and `v3g`, each when it comes up.

## What it does not do

- No model's output becomes training data before the owner's yes on the dataset.
- No Claude-written pairs.
- The feature suite, the board and I9's specifications are never read for task writing. The board check
  (`FUTURE_BOARD_MANIFESTS`) keeps statements away from the board and the feature suite.
- The batches' Python pairs stay out.
- No change to v3e's records in `v3f`.
