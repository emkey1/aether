# Bug-hunting campaign

Programs that each carry their own oracle, run by `tools/aether_campaign.py`.
They are test material for finding toolchain bugs. They are **not training
data**: none of them may go into a corpus or dataset without the owner's
decision.

```sh
python3 tools/aether_campaign.py -j 4                 # every program in progs/
python3 tools/aether_campaign.py h031_tuples -v       # one program, every finding shown
python3 tools/aether_campaign.py --no-meta --no-diff  # base run only
python3 tools/aether_campaign.py --keep /tmp/keep     # save each failing variant
```

Exit status 0 means nothing new; 1 means a finding that `known.tsv` does not
list; 2 is a setup error.

## A program

`progs/NAME.aether` starts with `// campaign:` header lines (the runner's
docstring lists every key):

```aether
// campaign: area=ints oracle=twin
// campaign: expect=ok              ok | reject=CODE[|CODE] | trap=TAG | rc=N
// campaign: warn=NARROW-001        warnings the program may print
// campaign: meta=all               or none, or a list such as -par,-reorder
// campaign: doc=full:332           the guide, manual or spec line it pins
```

Sidecars beside it:

| File | Oracle |
|---|---|
| `NAME.py` | a Python twin; its stdout is the expected stdout (run with `python3 -I`) |
| `NAME.out` | the expected stdout, worked out by hand from the docs |
| `NAME.in` | stdin for the program and its twin |
| `NAME.files` | `SOURCE DEST` lines: files staged beside the program (a module, `NAME.mod` as `geo.aether`) |
| `NAME.args` | the program's arguments (and the twin's), split on whitespace |
| `NAME.flags` | compiler flags for every run, such as `--deny io` |

A program with neither `.py` nor `.out` checks itself: any stdout line that
contains `FAIL` fails it.

Every program also gets the oracles that need no expected output: crash
(signal, abort, internal error), hang, an uncoded error line or a JSON
`code: null`, stderr over 1,200 characters on a failure, a valid program
rejected, `-O0` against the default build, a cached run against a fresh one,
and every metamorphic variant (`tools/aether_campaign_meta.py`: rename,
synonyms, comments, reindent, reorder, glue, par, and the reformat-invariance
lap's transforms, plus wrap, flatten, parens, squeeze and crlf) against the
program itself.

An exit status of 128 or more counts as a crash unless the header asks for it
with `expect=rc=N`. A `trap=TAG` program must compile and then stop with
`[TAG]` on stderr: a compile error whose hint names the tag does not count. A
program that starts with a byte-order mark or a `#!` line has its header read
after them and no metamorphic lap.

## Generated programs

`gen_<kind>_<seed>` programs come from `tools/aether_campaign_gen.py KIND SEED`
(kinds `ints`, `reals`, `text`, `arrays`, `maps`, `records`, `tuples`); the generator computes each
`.out` in Python as it writes the program. Regenerate rather than edit them:

```sh
python3 tools/aether_campaign_gen.py ints 1001 --count 6 --out tests/campaign/progs
```

## known.tsv

One row per triaged finding: `program<TAB>kind<TAB>finding id`. A listed pair
is reported but does not fail the run. When a fix lands, its row goes and the
program's fixture moves to `tests/fx/` (or its probe to `tests/backlog/`).
