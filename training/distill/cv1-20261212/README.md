# cv1-20261212: pairs for the 1.0 features v3e barely holds (started 2026-12-12)

**Why.** Step 2 of `../../PLAN-v3f-coverage.md`, which the owner approved on 2026-12-12 ("Yes, go ahead").
`v3e-20261208` is the data every 1.2-era fine-tune trained on. Of its 2,356 Aether programs:
- 14 have a `par` block;
- 10 write a file;
- 56 give a type a method;
- about 45 carry a contract.

On I9 the Qwen4 fine-tune compiles none of its 20 `par` programs and 5 of 20 file programs. The same model untrained,
with the guide, compiles 15 and 19. Its errors are names and rules it never saw: `rename` for `rename_file`, plain
statements inside `par`, annotations on the `fn` line.

## The pipeline

As `fl12-20261212`, with `tasks --coverage` in place of `--features`.

- **Tasks:** the open lane writes language-neutral statements in the five categories of `COVERAGE_CATEGORIES`:

  | category | what the statement describes |
  |---|---|
  | `par_split` | work split into independent parts, each into a result of its own, then combined |
  | `file_roundtrip` | the program keeps its own files: write, append, read back, rename or delete |
  | `record_methods` | records whose type carries the operations on them |
  | `contracts` | functions whose inputs and results meet stated conditions |
  | `toon_nav` | a nested JSON document read with stated defaults for missing values |

  The board check also covers the feature suite.
- **Python:** the open lane, with its output hidden. Its stdout becomes the expected output (`freeze`).
- **Solve with the guide:** the guided untrained Qwen3.8-27B first, then the open lane on what it misses. Each gets
  two repairs, graded by the 1.2 release binary.
  - The card is the 1.2 medium guide, fl12's `forms_1_2.md` (write the 1.2 way) and `coverage_note.md`.
  - The note gives the rules the fine-tune broke and one example for each category. Every example ran on the 1.2 build.
- **Harvest:** a pair is kept only if its program prints the frozen output and uses its category's feature
  (`uses_form`):

  | category | the program must have |
  |---|---|
  | `par_split` | a `par` block |
  | `file_roundtrip` | a file write and a file read |
  | `record_methods` | a method inside a type |
  | `contracts` | an `@pre` or `@post` line |
  | `toon_nav` | `toon_parse` and a defaulted getter |

  Then `aether_specialization_check_pairs.py`, as for every batch.
- **Pairs are rendered with no guide**, in the board's prompt format.

## Pilot first

About 75 tasks (15 per category), through every stage to harvested pairs. It reports per category: tasks kept,
Python frozen, solved by each solver, dropped by the feature check, and pairs kept. The plan then aims at about 60
pairs per category. Scaling needs the owner's yes, as do the dataset (`v3f`) and the training.

## After the pilot's first solve (2026-12-12)

- **Flash-Next as a writer.** The owner confirmed it may write this batch's tasks ("Flash-Next is fine to write
  tasks").
- **The 27B wrote the programs without the feature.** It printed the right output on 70 of 72 frozen tasks. Harvest
  would keep 26:

  | category | right output | uses the feature |
  |---|---|---|
  | `par_split` | 19 | 0 |
  | `record_methods` | 18 | 0 |
  | `contracts` | 15 | 8 |
  | `file_roundtrip` | 11 | 11 |
  | `toon_nav` | 7 | 7 |

  The open lane's pass was stopped, and both solvers now answer `tasks_asked.json` (`ask` stage, `COVERAGE_ASK`):
  one line asking for the feature, kept in the pair's prompt.
- **Fast path.** The owner chose to scale without a pilot review and to train on every pair that passes the checks
  ("Yes, fast path"). The scaled tasks are `../cv1b-20261212/`.

## What it does not do

- No model's output becomes training data before the owner's yes on the dataset.
- No Claude-written pairs.
- The feature suite, the board and I9's specifications are never read for task writing.
- The batch's Python pairs stay out of `v3f`.
