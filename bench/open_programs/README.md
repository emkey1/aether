# Open-ended programs (I9)

What does a model write when it chooses the program? Every board and pool hands
the model a task. This one asks the model to design a program of its own in a
named category, then write it. Roadmap item I9; decisions D98 (the design),
D125 (started on 2026-12-11, ahead of B5's ledger and I1's pool) and D126 (I9-F,
programs for one frozen set of specifications, decides; 2026-12-14).

## Fixed before the first run

`categories-20261211.json` was written before any measured run. Before the
first one, trials of the tool (in the ledger below) changed its oracle settings
and nothing else: the models the queue serves, how Qwen is asked, the order of
the two oracles and the retries, and what an oracle is shown. The categories,
features, sizes and seeds are as first written. From the first measured run on,
a change makes a new dated file. The file fixes:

- **Categories:** seven of them, 20 programs each. Each names the features a
  program must use and a size range: text processing, records with methods, JSON
  and TOON, file effects, contracts, `par`, numeric work. None comes from a
  held-out suite.
- **Seeds:** the specification call runs at temperature 0.8 with seed
  `7100 + 1000 * category + index`. The program call runs at temperature 0 with
  seed 42.
- **Oracle:** the two models (`destinations.oracles.json`), the verdict rules and
  the output comparison. Each oracle sees the specification and its claimed
  output, for the layout only, and is told to compute every value; one that
  holds most of the claim's digit-bearing lines as fixed strings counts as
  unresolved. Devstral runs first; Qwen runs only where Devstral's program ran
  cleanly, since the verdict is unresolved otherwise. The first measured run is
  judged under the dated `oracle-20261212.json` (passed as `--oracle-config`):
  after its first oracle pass the owner replaced Qwen3.6 with Qwen3.8-Flash-Next,
  the large pool's model. Devstral's implementations were kept unchanged
  (`seeded_from` in the oracle file).
- **Near-duplicates:** the threshold for the check against the training corpus.

## The steps

```sh
# 1. The model under test: per program, a specification, then the program in a fresh call.
python3 tools/aether_open_programs.py generate --destinations-config DEST.json \
    --docs none --aether-bin build/aether --out run.json     # an untrained base: --docs medium
# 2. The oracle: two Python implementations of each specification, by models not under test.
python3 tools/aether_open_programs.py oracle --oracle-destinations bench/open_programs/destinations.oracles-20261212.json \
    --oracle-config bench/open_programs/oracle-20261212.json --run run.json [--run other.json] --out oracle.json
# 3. The report.
python3 tools/aether_open_programs.py report --run run.json --names NAME --oracle oracle.json \
    --corpus training/datasets/v3e-20261208/aether_instruction_sft.jsonl \
    --corpus training/datasets/v3e-20261208/aether_repair_sft.jsonl --out-md report.md --out-json report.json
```

Steps 1 and 2 resume where they stopped. A destination file for step 1 holds the
model under test alone. The program call uses the benchmark's own first-attempt
prompt, with the specification as the task. A model gets the same guide setting
for both of its calls. There are no repair rounds.

## What is measured

- **The ladder**, counted over parsed specifications:
  1. compiles (`aether --no-run`);
  2. runs cleanly (exit 0 within 20 s);
  3. prints its specification's output;
  4. matches the oracle: it prints that output, and the specification is
     confirmed.
- **Oracle verdicts:**
  - *confirmed*: both Python implementations print the specification's expected
    output;
  - *spec wrong*: both print the same output, and it differs from the
    specification's;
  - *unresolved*: anything else.

  Only confirmed specifications are graded on the last step and on the
  silent-wrong share. The rest are counted.
- **Silent wrong:** the program runs cleanly but prints the wrong output, on a
  confirmed specification.
- **Self-consistent but wrong:** the oracles show the specification is wrong,
  and the program prints it anyway. The model's belief and its code agree.
- **Beside the ladder:**
  - the share of each category's required features that the programs use;
  - contract stops (`CON-` codes);
  - the failing programs' first diagnostic, for the census;
  - names the compiler did not know (what the model reached for);
  - a near-duplicate check against the training corpus (Jaccard similarity of
    5-token shingles, flagged at 0.5), so a fine-tune's recall is not read as
    writing.

Output is compared after normalising: CRLF becomes LF, trailing spaces are
removed from each line, and trailing blank lines are dropped. The exact
comparison is recorded beside it.

**Rule:** the open form's results are reported, never deciding; I9-F decides
(D126, below). Two models are compared only on the same categories and seeds.

## I9-F: fixed specifications (D126, deciding)

The open I9 asks each model to invent a task and work out its output by hand.
That is not the use case, and more than half of every arm's 140 items were lost
there (see the oracle v3 results at the end). Each model was also graded only
on its own tasks. I9-F keeps the categories and takes that step away from the
models under test:

1. **Writing.** A third model family, neither under test nor a judge, writes
   specifications only (`destinations.writer-20261214.json`: DeepSeek V4.1 Flash
   on one OpenRouter endpoint, reasoning at medium effort, with the medium guide).
   It uses I9's specification prompt and the category file's temperature, with
   seeds from 20000.
2. **Judging.** The oracle step runs under `oracle-20261214.json`: the judges of
   `oracle-20261213.json`, each also told that Aether prints a Bool as `true` or
   `false` and that the sandbox runs Python 3.9. Without that paragraph, 44 of
   60 file-effect specifications were unresolved, 36 of them for those two
   reasons.
3. **Freezing.** For each category, the first 40 specifications in index order
   that both judges confirmed go to `fixed-20261214.json`. Its `counts` record
   how many were written, parsed, confirmed and kept. The file is frozen: a
   change makes a new dated file.
4. **Programs.** Every model under test writes one program per frozen
   specification, with the benchmark's first-attempt prompt and its usual guide
   setting: first try, no repairs, temperature 0, seed 42. No oracle is needed.
5. **The report.** A program passes when it compiles, runs cleanly and prints
   the confirmed output. It must not hold more than half of the output's
   digit-bearing lines as fixed strings: the prompt shows the expected output,
   and such a program prints it without computing it. `--pair NEW:OLD` gives the
   paired difference with a 95% bootstrap interval (seed 7, 20,000 resamples)
   and McNemar's exact test.

```sh
python3 tools/aether_open_programs.py generate --specs-only --per-category 60 --seed-base 20000 \
    --only CAT --docs medium --destinations-config bench/open_programs/destinations.writer-20261214.json \
    --aether-bin build/aether --out writer.CAT.json
python3 tools/aether_open_programs.py oracle --oracle-destinations bench/open_programs/destinations.oracles-20261213.json \
    --oracle-config bench/open_programs/oracle-20261214.json --run writer.CAT.json --out oracle2.CAT.json
python3 tools/aether_open_programs.py freeze --run writer.text.json --oracle oracle2.text.json ... \
    --per-category 40 --version open-programs-fixed-20261214 --out bench/open_programs/fixed-20261214.json
python3 tools/aether_open_programs.py generate --specs bench/open_programs/fixed-20261214.json \
    --destinations-config DEST.json --docs none --aether-bin build/aether --out MODEL.json
python3 tools/aether_open_programs.py report --specs bench/open_programs/fixed-20261214.json \
    --run new.json --run old.json --names new old --pair new:old --out-md report.md --out-json report.json
```

**The frozen set** (2026-12-14, sha256 9960e97fa8339dc0): 280 specifications.
The specifications have a median of 1,315 characters and 7 output lines.

| Category | Written | Confirmed | Spec wrong | Unresolved |
|---|---|---|---|---|
| Text processing | 60 | 55 | 0 | 5 |
| Records with methods | 60 | 49 | 1 | 10 |
| JSON and TOON | 60 | 54 | 3 | 3 |
| File effects | 80 | 46 | 0 | 34 |
| Contracts | 60 | 57 | 0 | 3 |
| Concurrency with `par` | 60 | 57 | 0 | 3 |
| Numeric work | 60 | 57 | 1 | 2 |

`fixed-20261214/` holds the provenance, gzipped: the writer's runs
(`writer.*.json`), the first judging under `oracle-20261213.json`
(`oracle.*.json`) and the judging the set was frozen from (`oracle2.*.json`,
whose sha256 the frozen file records). Writing and both judgings cost $1.66.

**Rule (D126):** a new fine-tune is better than the model it would replace
when the interval is above zero. The board, the 826 fresh tasks and the feature
suite are guards, 3 points each. Qwen3.8-Flash is a judge, and fine-tunes of
Qwen3.8-Flash-Next are under test. Keeping only the specifications it confirms
may favour that family: comparisons within the family are unaffected, and
comparisons across families are reported, not deciding.

**The I9-F specifications never become training data and are never read for
task writing.**

## The tool lap (built 2026-12-28; reported, not deciding)

The tool lap measures whether checking a piece of a program while writing it
helps (`docs/proposals/2026-12-28-piece-checking.md`). It is I9-F with tools:
before its final program the model may call tools through a plain-text
protocol, so it works with every destination kind. Each turn is one prompt: the
first-attempt prompt, the tool list, the earlier calls with their results, and
the calls left. A reply with a line `TOOL: <name>` asks for a tool; any other
reply is the final program, graded as in I9-F. A tool call on the last turn
counts as no program. Turn t uses the program call's seed plus t, at its
temperature.

| Arm | Tools |
|---|---|
| a0 | none: the I9-F first attempt, byte for byte, so an I9-F run with the same model, guide and grader is an a0 run |
| a1 | `check_program` (compile, no run), `run_program` (compile and run as the grader does) |
| a2 | a1's tools and `check_piece` (`tools/aether_runner.py`): declarations checked against the program so far or signatures, with the context's function bodies stubbed |
| a1-lookup | a1's tools and `lookup` (`tools/aether_runner.py`): a builtin's signature and what it does, the closest builtins to a name that is not one, or the guide's section on a topic |

a3 is kept for `run_function` (section 4 of the note). The arms' prompts differ
only in the tool list. a2 against a1 is the measure of `check_piece`, a1-lookup
against a1 is the measure of `lookup`, and a1 against a0 is the measure of tools
at all. The report adds a tool-use table (calls by tool, overruns, passes after
a tool call, tokens).

```sh
python3 tools/aether_open_programs.py generate --specs bench/open_programs/fixed-20261214.json \
    --destinations-config DEST.json --docs none --aether-bin build/aether --arm a2 --tool-calls 6 --out MODEL.a2.json
python3 tools/aether_open_programs.py report --specs bench/open_programs/fixed-20261214.json \
    --run MODEL.a0.json --run MODEL.a1.json --run MODEL.a2.json --names a0 a1 a2 --pair a2:a1 --pair a1:a0
```

**`lookup`** answers from this checkout's docs and holds no list of its own:

- names, signatures and effects come from the generated builtin appendix;
- what a builtin does, and what to write instead of a name that is not one, come
  from the full guide's tables and sentences;
- a topic gets the section whose heading fits it best, the medium guide's when
  both have one, cut at 2,400 characters;
- a diagnostic code gets its repair rule.

One call takes up to four names or topics. The input may stand on the `TOOL:`
line. The run records the sha256 of the two guides (`lookup_sha256`), and a
resume on other guides is refused. Use a checkout whose appendix matches the
grader (`tools/gen_builtin_appendix.py --check`). To try it by hand:

```sh
python3 tools/aether_runner.py lookup remove_file
```

Two things to know when reading a1-lookup against a1:

- a1 already gets the compiler's hints, which name the right builtin for
  `rename` and `remove_file`, and since 2026-12-28 for `PI`, `ignore` and `atan`
  too. An earlier compiler (1.22-dev, `1385420b`) has no hint for those three, so
  use one compiler for both arms and name it in the report.
- With `--docs medium` the model has most of what `lookup` returns in its prompt,
  so the arm says most with `--docs none`.

**Prompt tokens**, measured on the 280 specifications with o200k. Each case
fixes the calls every program makes, with programs from `v5-none` as the inputs.
No model was run:

| Case | `--docs none` | `--docs medium` |
|---|---|---|
| a0 | 0.2M | 4.0M |
| a1: check, run | 1.1M | 12.6M |
| a1-lookup: check, run | 1.2M | 12.7M |
| a1-lookup: look up a name, check, run | 1.5M | 16.8M |
| a1-lookup: look up a topic, check, run | 1.6M | 17.0M |
| a1: all 6 calls (check, check, run, twice) | 4.5M | 31.3M |
| a1-lookup: all 6 calls (a name, a topic, check, run, twice) | 3.7M | 30.5M |

The tool block is 238 tokens for a1-lookup and 173 for a1. An answer is about 70
tokens for a name and 440 for a topic. A lookup costs mostly the extra turn,
which sends the whole prompt again.

## Policy and ledger

- The programs and specifications are model outputs. They do not become training
  data without the owner's decision (D98). The I9-F specifications never do (D126).
- This directory is the specifications' use ledger until B5's exists. They are a
  new pool, used only by I9. List each use here:

| Date | Use | Models | Files |
|---|---|---|---|
| 2026-12-11 | trials of the tool, one program per category, not results: `qwen3.5-9b-mlx` returned no program (its budget went on thinking), `prism-coder-7b` wrote no parseable specification (3 of 3), Devstral wrote 7 and the oracle step ran on them (2 confirmed, 1 specification wrong, 4 unresolved) | `qwen3.5-9b-mlx`, `prism-coder-7b`, `mistralai/devstral-small-2-2512`, medium guide | not kept |
| 2026-12-12 | first measured run, 140 specifications per model, judged under `oracle-20261212.json`: of 273 parsed specifications, 76 confirmed, 76 specification wrong, 121 unresolved (the result is below) | the Qwen4-35B-A3B fine-tune with no guide; its untrained base with the medium guide | `runs-20261212/` (gzipped runs, oracle file and report) |
| 2026-12-12 | the v3f data plan's Step 0, generate step: the same fine-tune with the medium guide (generated); Gemma 4 12B seed 42 with no guide and with the small guide, and v4 with no guide (queued) | as listed | generated 2026-12-12 and 13; judged under `oracle-20261213.json` (`runs-20261213/`) |
| 2026-12-13 | the oracle step moved to OpenRouter under `oracle-20261213.json` (owner: "OpenRouter, new judges"): Mistral Large 3 and Qwen3.8-Flash, each pinned to one endpoint; every arm judged again under it, the first run's two included | Gemma 4 12B seed 42 and v4 with no guide; Gemma v5 (trained on v3f) with no guide; the first run's two | `runs-20261213/` (the first run's runs stay in `runs-20261212/`) |
| 2026-12-14 | three more arms judged under `oracle-20261213.json`, 904 specifications in that oracle file in all | the Qwen4 fine-tune with the medium guide; Gemma seed 42 with the small guide | `runs-20261213/` |
| 2026-12-14 | I9-F: 440 specifications written, judged under `oracle-20261213.json` and again under `oracle-20261214.json`; 280 frozen (above) | writer `deepseek/deepseek-v4.1-flash` with the medium guide; judges Mistral Large 3 and Qwen3.8-Flash | `fixed-20261214.json`, `fixed-20261214/` |
| 2026-12-14 | I9-F programs, queued on the training host: Gemma v5, seed 42, v4 and the published v3; Qwen4 v2, the published v1 with no guide and with the medium guide, and the untrained base with the medium guide; Flash-Next v2 and the published v1 | as listed | `runs-fixed-20261214/` (results at the end) |
| 2026-12-15 | I9-F programs for inspection and one more seed: Gemma v5 at step 800 and Qwen4 v2 at step 375 (the lowest eval loss), and Qwen4 v2 trained again at seed 42 (owner: "Yes, train one") | as listed | `runs-fixed-20261214/` |
| 2026-12-28 | smoke runs of the tool lap (arms a0, a1, a2), the first specification of each category (7), not results. `qwen3.5-9b-mlx` made no tool call in a1 (a2 was stopped). Dory 2.0 4B, thinking off, called tools on 13 of 14 tool-arm programs, often repeating one request until the budget ran out. Its first a2 run showed a parser bug (code on the `CONTEXT:` line), fixed and run again. Passes: a0 5, a1 6, a2 6 of 7 | `qwen3.5-9b-mlx` and Dory 2.0 4B (Q4_K_M), medium guide, 1.21 grader | not kept |
| 2026-12-28 | tool-lap trial 1 (arms a0, a1, a2, a1-lookup), the first specification of each category (7), not results. No tool call in 21 tool-arm programs; all 28 programs pass. The tool block did reach the model (174 to 282 more prompt tokens) | Gemma 4 12B v5 (Q6_K), no guide, `2686314d` grader | not kept |
| 2026-12-28 | tool-lap trial 2, the same 7 specifications and arms, not results. Passes: a0 5, a1 7, a2 6, a1-lookup 5 of 7. a1 and a2: 7 calls each, all check or run, on 3 programs; `check_piece` was never called. a1-lookup: 26 of 29 calls were `lookup`, and its two failures printed wrong output after 5 and 6 lookups and no check | `devstral-small-2-2512`, medium guide, `2686314d` grader | not kept |

## First measured run (2026-12-12)

`runs-20261212/report.md` holds the full tables. The parsed specifications were
133 for the fine-tune and 140 for its base.

| | fine-tune, no guide | untrained base, medium guide |
|---|---|---|
| compiles | 75 of 133 | 109 of 140 |
| prints its specification's output | 29 | 50 |
| matches the oracle (of confirmed specifications) | 25 of 39 | 28 of 37 |
| silent wrong (of confirmed specifications) | 0 | 1 |
| `par` programs that compile | 0 of 20 | 15 of 20 |
| file-effect programs that compile | 5 of 19 | 19 of 20 |

The fine-tune's failures are names and rules its training data lacks. It wrote
`rename` (7 times) and `create_file` for the file builtins, and `json_parse` and
`json_key`. Its `par` blocks hold statements other than direct calls (PAR-002,
12 times), and it put annotations on the `fn` line (ANN-001). Under half of all
specifications are confirmed, so the oracle step grades few programs; the last
rung's two counts are too small to tell the models apart.

## Seven arms under oracle v3 (2026-12-13 and 14)

`runs-20261213/report.md` holds the full tables; every arm is judged under
`oracle-20261213.json`.

| Arm | Specifications parsed | Compiles | Confirmed | Matches the oracle | Silent wrong |
|---|---|---|---|---|---|
| Gemma seed 42, no guide | 128 | 94 | 66 | 44 (67%) | 2 |
| Gemma v4, no guide | 127 | 80 | 66 | 39 (59%) | 3 |
| Gemma v5 (v3f), no guide | 109 | 85 | 55 | 37 (67%) | 6 |
| Gemma seed 42, small guide | 130 | 79 | 44 | 25 (57%) | 3 |
| Qwen4 fine-tune, no guide | 133 | 75 | 44 | 27 (61%) | 0 |
| Qwen4 fine-tune, medium guide | 137 | 118 | 36 | 31 (86%) | 0 |
| Qwen4 untrained, medium guide | 140 | 109 | 39 | 32 (82%) | 0 |

More than half of every arm's 140 items are lost before a program is graded: the
specification does not parse, or the judges show its output wrong, or they
disagree. Gemma v5 writes code where the prompt asks for a prose specification
(31 of 140 unparsed, 17 of 20 in contracts). Each arm is graded on its own
specifications, 36 to 66 of them, so these counts compare models only loosely.
That is why I9-F (above) decides.

## I9-F programs (2026-12-14 to 16)

`runs-fixed-20261214/report.md` holds the full tables, with passes by category
and the failing programs' first diagnostics. Every arm wrote one program for
each of the 280 frozen specifications: first attempt, temperature 0, graded by
the 1.2 compiler. No program held the expected output as fixed strings.

| Arm | Guide | Passes | Compiles | Silent wrong |
|---|---|---|---|---|
| Flash-Next v2 (v3f) | none | 259 (92%) | 262 | 3 |
| Flash-Next v1, published | none | 247 (88%) | 251 | 4 |
| Qwen4 v2 (v3f) | none | 259 (92%) | 262 | 3 |
| Qwen4 v2, seed 42 | none | 260 (93%) | 266 | 5 |
| Qwen4 v1, published | none | 242 (86%) | 249 | 6 |
| Qwen4 v1, published | medium | 264 (94%) | 270 | 5 |
| Qwen4 untrained | medium | 246 (88%) | 256 | 9 |
| Gemma v5 (v3f) | none | 240 (86%) | 252 | 11 |
| Gemma seed 42 (v3e) | none | 222 (79%) | 234 | 10 |
| Gemma v4 (v3e) | none | 223 (80%) | 235 | 11 |
| Gemma v3, published | none | 219 (78%) | 231 | 10 |
| Gemma v5 at step 800 | none | 232 (83%) | 249 | 16 |
| Qwen4 v2 at step 375 | none | 254 (91%) | 261 | 6 |

**The readings (D126).** Each new fine-tune against the model it would replace,
paired over the specifications, and the three guards (points; a guard fails
below −3):

| New against old | I9-F, 95% interval | Board after repair | 826 fresh | 1.1/1.2 forms | Reading |
|---|---|---|---|---|---|
| Flash-Next v2 − v1 | +4.3 [+0.7, +8.2] | +1.6 | +0.2 | +4.8 | passes; published 2026-12-16 |
| Gemma v5 − seed 42 | +6.4 [+1.1, +11.4] | +6.3 | +4.1 | +10.5 | passes; published 2026-12-15 (against v3: +7.5 [+2.5, +12.5]) |
| Qwen4 v2 − v1 | +6.1 [+2.1, +10.0] | 0.0 | −1.7 | −5.6 | a guard fails; v1 stays |
| Qwen4 v2 seed 42 − v1 | +6.4 [+2.9, +10.4] | −3.2 | −1.5 | −4.0 | two guards fail; v1 stays |

The seed-42 run of Qwen4 v2 was the one further try, its rule fixed in
`training/config/runs/qwen4-35b-a3b-v2-s42.json` before it trained. Both Qwen4
seeds beat v1 on I9-F and are level with each other (+0.4 [−2.9, +3.6]), and both
lose on the 1.1/1.2 forms, though the v3f data added pairs for them. The two checkpoints with the lowest eval loss are not separable from their
last steps on I9-F (Gemma −2.9 [−7.1, +1.1], Qwen4 −1.8 [−5.0, +1.1]) and are
behind them on the board, so the last step stays the one released.

The guide still matters: the published Qwen4 v1 gains 7.9 points with the medium
guide ([+4.3, +11.8]); with it, its 264 is above the v3f fine-tunes without one
(259 and 260), a pair not tested. The untrained Qwen4 with the guide is not separable from v1 without it
(+1.4 [−3.6, +6.4]). File effects separate the Gemma runs most: v5 passes 27 of 40
where the runs on the older data pass 12 to 16.
