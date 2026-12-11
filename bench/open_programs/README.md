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
  cleanly, since the verdict is unresolved otherwise.
- **Near-duplicates:** the threshold for the check against the training corpus.

## The steps

```sh
# 1. The model under test: per program, a specification, then the program in a fresh call.
python3 tools/aether_open_programs.py generate --destinations-config DEST.json \
    --docs none --aether-bin build/aether --out run.json     # an untrained base: --docs medium
# 2. The oracle: two Python implementations of each specification, by models not under test.
python3 tools/aether_open_programs.py oracle --oracle-destinations bench/open_programs/destinations.oracles.json \
    --run run.json [--run other.json] --out oracle.json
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
| 2026-12-12 | first measured run (queued) | the Qwen4-35B-A3B fine-tune with no guide; its base with the medium guide | to come |
