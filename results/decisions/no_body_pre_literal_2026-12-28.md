# D152 and the CON-001 warning: census and check against real runs (2026-12-28)

- **Old:** the front end at `fbacd091` (language `2026-12-17-3`).
- **New:** the same with D152 (a function with no body is SYN-001) and the compile-time CON-001 warning for a
  call whose literal arguments make a `@pre` false (language `2026-12-28-1`). No pin moves.

Both were built from fresh clones on one machine.

## 1. Every distinct archived program

```bash
python3 results/decisions/no_body_pre_literal_census.py --old <old>/build/aether --new <new>/build/aether --workers 6
```

The programs are those of the D127 to D150 census: every attempt in `bench/results`, `tests/replay`, the examples and
the final answers of `training/datasets`, 26,095 distinct ones. Each is compiled (`--no-run`) by both. It takes about two
minutes.

| | old | new |
|---|---:|---:|
| programs that compile | 19,344 | 19,343 |

**Compiled before, refused now: 1.** Its whole text is `fn main() -> Void`. It ran, printed nothing and failed its task.
No program that was refused compiles now.

**Refused by both, with the new message: 21.** 20 were ENTRY-001 ("fn main will not run: ...", for the `;` after the
header) and one was NAME-001. They are C's forward declarations, most of them above a recursive-descent parser, up to
three in a row with the definitions further down. So the message names the definition's line
and every line to delete; 19 of the 21 get that form.

**Programs with the new warning: 0.** Nothing in the archive calls a function with a literal its `@pre` rejects. The
warning is right when it fires (section 2), and there is no evidence that models need it.

## 2. The warning against what the call does

```bash
python3 results/decisions/no_body_pre_literal_census.py --new <new>/build/aether --contracts 1500
```

1,500 random programs, each with one or two `@pre` lines over one to three parameters (Int, Real, Text, Bool; `<` to
`!=`, `&&`, `||`, `!`, parentheses, the largest Ints) and one call with literal arguments, compiled and run:

| the call | warned | silent |
|---|---:|---:|
| stopped with CON-001 | 840 | 59 |
| ran | 0 | 601 |

All 59 silent stops have `length(...)` in the `@pre`, which the warning does not evaluate.
