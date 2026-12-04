# Aether showcase

This directory contains more substantial Aether examples than the small
one-file samples in `examples/base`.

Run them from the repository root with:

```sh
./build/aether examples/showcase/agent_report
./build/aether examples/showcase/gradebook
./build/aether examples/showcase/release_board
./build/aether examples/showcase/grade_report
./build/aether examples/showcase/aether_flow
./build/aether examples/showcase/aether_sat_judge
./build/aether examples/showcase/aether_arena
./build/aether examples/showcase/aether_vm
./build/aether examples/showcase/aether_sam_linalg
./build/aether examples/showcase/aether_ntt
```

`agent_report` exercises the current Aether surface in combination:

- relative `use` imports across sibling Aether modules
- imported `const` values used through inferred `let` bindings
- exported helper functions from another Aether module
- `@pure`, `@pre`, and `@post`
- `type` blocks with methods and `self`
- inferred local bindings
- compact `loop` control flow
- `ToonDoc` / `ToonNode` parsing from a file payload
- typed TOON traversal and defaulted reads
- explicit `fx` output boundaries

If yyjson/TOON support is unavailable in the current build, the program exits
cleanly after reporting that capability gap.

`gradebook` is a second, self-contained showcase (no TOON or imports, so it runs
anywhere): a `type` with methods (`average`, `passed`), a top-level helper that
takes the record, parallel `Text[]` / `Int[]` data, accumulation, a real class
average, and formatted output.

`release_board` parses an inline TOON payload of two release trains, analyzes
both concurrently, and prints a per-release, per-train, and whole-board rollup:

- nested `type` blocks (`Release` owns a `Severity`) with field defaults
- methods that mutate `self` as accumulators, plus `@pure` / `@post` helpers
- a `par` block where each branch writes only the record it was handed, with
  the read-only `ToonNode` handles shared across both
- defaulted TOON reads (`toon_get_int_or`, `toon_get_bool_or`) so a malformed
  row degrades instead of aborting the report
- `clamp` / `max` instead of hand-rolled if-chains, and free `Int`/`Real` mixing

It exists because this is the program shape LLMs reach for unprompted when
asked to show off the language, and it pins down the details they get wrong:
`toon_parse` (not `toon_parse_string`), two-argument `formatfloat`, and that
`clamp`/`min`/`max` already exist. It guards on `has_toon()` and exits cleanly
if the build lacks yyjson/TOON.

`grade_report` parses a TOON dataset of exam scores and prints a per-student
table plus a summary rollup, then runs the whole thing again over an **empty**
dataset:

- the one pattern no other example shows: TOON rows **retained** into a
  `Student[]` via `result = result + [s]`, then walked twice — once to
  accumulate, once to print. The other TOON showcases fold each row into an
  accumulator and never keep it.
- `@pure` on methods, and the fact that purity is transitive: a `@pure`
  top-level function calling an unmarked method is an `ANN-001`
- every derived statistic guarded against a zero divisor, and sentinel-seeded
  `min`/`max` suppressed rather than printed when there is no data. The original
  draft guarded two of three division sites and crashed on an empty list — that
  is the failure this example is built around.
- sentinels set at construction (`new Stats { min: MAX_SCORE + 1, max: -1 }`)
  because a field default must be a literal — a named `const` is rejected too
- grade bands as explicit constants rather than `PASS_MARK + 10` / `+ 5`
  arithmetic, which reads as principled but yields a 20-point B against a
  5-point C

`aether_flow` was written by a language model, Google's Carbon. It computes
maximum flows (Dinic) and cheapest flows (SPFA), checks each answer with a
separate test (the minimum cut, or the absence of a negative cycle), and uses
contracts, TOON, tuples, `all`, and two `par` branches with a record each. It
exits 1 when an answer is wrong. With `--stdin` it reads problems from standard
input; a problem with a negative-cost cycle does not end.

`aether_sat_judge`, by the same model, is a SAT solver that learns from its
conflicts (CDCL), with two `par` branches, TOON input and an SQLite scoreboard in
memory. A model it finds is checked against every clause; "unsatisfiable" is the
solver's word. It exits 1 when an answer is wrong. With `--dimacs` it reads a CNF
problem from standard input. It needs a build with SQLite.

`aether_arena`, by the same model, factors large numbers (Miller-Rabin and
Pollard's rho), finds convex hulls and their widest points, and then runs a judge
and a contestant that talk over a local TCP connection (127.0.0.1), each in its own
`par` branch. It needs a build with networking for the last part and exits 1 when
an answer is wrong.

`aether_vm`, by the same model, is a small compiler written in Aether: a lexer, a
Pratt parser for a little language with `let`, `if`, `while` and `return`, an
optimizer (constant folding, identities such as `x + 0`, dead branches), a
compiler to stack bytecode packed into a memory stream with a checksum, and a
virtual machine that runs it. Its `par` branches check 81 programs, 80 of them
made at random, three ways (the tree, the plain bytecode and the optimized
bytecode) and count the instructions the optimizer saved. It exits 1 when two of
the three disagree. Carbon wrote it in one go, and it ran on the first try.

`aether_sam_linalg`, by the same model, builds a suffix automaton (distinct
substrings, occurrence counts and the longest common substring, each checked
against a slower method) and does exact integer linear algebra (Bareiss
determinants and a solver with exact fractions); its `par` branches check
`det(A * B) == det(A) * det(B)` and `det(Aᵀ) == det(A)` on 50 random pairs. It exits
1 when a check fails. It took Carbon three tries with Aether's messages: the first
put a plain `"` inside a Text (SYN-001), the second read one character as
`text[i]` where an older Aether build stopped with an uncoded backend error, and
the third, kept here, runs.

`aether_ntt`, by the same model, comes with its own module, `ntt_algebra`, which
it loads with `use`. The module multiplies polynomials with the number-theoretic
transform (NTT) modulo 998,244,353, and multiplies big whole numbers written as
text, with contracts on its functions. The program multiplies two 60-digit
numbers and checks the 119-digit answer; its `par` branches check the fast
multiply against the slow one on 30 random pairs, and big-number products on 35
more. It also packs text with a Huffman code, writes it to a folder under `/tmp`,
reads it back, removes the folder, and runs two worker tasks (a short sleep and a
lookup of `localhost`). It exits 1 when a check fails, and it needs a build with
TOON (yyjson).

Every file by Carbon starts with two comment lines that say so; the rest is as
Carbon wrote it.
