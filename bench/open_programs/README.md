# Open-ended programs (I9)

What does a model write when it chooses the program? Every board and pool hands
the model a task. This one asks the model to design a program of its own in a
named category, then write it. Roadmap item I9; decisions D98 (the design) and
D125 (started on 2026-12-11, ahead of B5's ledger and I1's pool).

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

**Rule:** the results are reported, never deciding. Two models are compared only
on the same categories and seeds.

## Policy and ledger

- The programs and specifications are model outputs. They do not become training
  data without the owner's decision (D98).
- This directory is the specifications' use ledger until B5's exists. They are a
  new pool, used only by I9. List each use here:

| Date | Use | Models | Files |
|---|---|---|---|
| 2026-12-11 | trials of the tool, one program per category, not results: `qwen3.5-9b-mlx` returned no program (its budget went on thinking), `prism-coder-7b` wrote no parseable specification (3 of 3), Devstral wrote 7 and the oracle step ran on them (2 confirmed, 1 specification wrong, 4 unresolved) | `qwen3.5-9b-mlx`, `prism-coder-7b`, `mistralai/devstral-small-2-2512`, medium guide | not kept |
| 2026-12-12 | first measured run, 140 specifications per model, judged under `oracle-20261212.json`: of 273 parsed specifications, 76 confirmed, 76 specification wrong, 121 unresolved (the result is below) | the Qwen4-35B-A3B fine-tune with no guide; its untrained base with the medium guide | `runs-20261212/` (gzipped runs, oracle file and report) |
| 2026-12-12 | the v3f data plan's Step 0, generate step: the same fine-tune with the medium guide (generated); Gemma 4 12B seed 42 with no guide and with the small guide, and v4 with no guide (queued) | as listed | generated 2026-12-12 and 13; judged under `oracle-20261213.json` (`runs-20261213/`) |
| 2026-12-13 | the oracle step moved to OpenRouter under `oracle-20261213.json` (owner: "OpenRouter, new judges"): Mistral Large 3 and Qwen3.8-Flash, each pinned to one endpoint; every arm judged again under it, the first run's two included | Gemma 4 12B seed 42 and v4 with no guide; Gemma v5 (trained on v3f) with no guide; the first run's two | `runs-20261213/` (the first run's runs stay in `runs-20261212/`) |
| 2026-12-14 | three more arms judged under `oracle-20261213.json`, 904 specifications in that oracle file in all | the Qwen4 fine-tune with the medium guide; Gemma seed 42 with the small guide | `runs-20261213/` |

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
That is why I9-F (below) decides.
