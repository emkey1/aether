# Proposal: checking pieces of a program, after Blood (draft, 2026-12-28)

Status: a design note for the owner. Steps 1 and 2 of the recommendation are built (owner,
2026-12-28: "Yes, build both please."): the tool lap with arms a0, a1 and a2 in
`tools/aether_open_programs.py`, and `check_piece` in `tools/aether_runner.py`, with offline tests
(section 7). Nothing is decided: the lap is reported until a decision row adopts it. No program
or guide changes. Section 8 covers the rest of Blood: what else it does, and what Aether could use.

The question: Blood, a language released on 2026-12-22, lets a coding agent check a small piece
of code while it builds a larger program. Should Aether offer something like it, and how would
we know it helps?

**Short answer.** Blood's piece is one definition inside a project. Its compiler keeps a verdict
per definition in a store and checks only what an edit can affect. Aether programs are small and
compile whole in about 0.1 s, so Blood's speed reason does not carry over. Two other things do:

- **Checking a piece before the rest exists.** Today that fails: a file with no `fn main` is
  ENTRY-001, and a call to a helper not yet written is SCOPE-001, which hides every type error.
- **Running one function on its own.** `@pre` and `@post` only fire when `main` reaches the code.

Recommendation, in order:

1. Build the instrument first: an I9-F lap where the model can call tools before it answers.
2. Prototype a `check_piece` tool in the runner, with no compiler change, and measure it against a
   whole-program check tool in that lap.
3. Only if pieces beat whole programs, move the stubbing into the front end as `aether --check`,
   then add `run_function`.

Every option ranked here is tooling, except typed holes, which come last: none of the others
changes which programs compile or what they print.

## 1. What Blood does

### Which Blood

Other projects have used the name. The older one, `jkindrix/blood` (created 2026-01-09), is a
systems language with algebraic effects and generational references. The new one is
`anomalyco/blood`, from Anomaly, the team behind the OpenCode coding agent. I know it is the
agent-oriented one because:

- the repository was created on 2026-12-12, and its first public release, `v0.0.19`, came on
  2026-12-22 (GitHub API; `releases/v0.0.19.md` calls it the first public pre-alpha);
- the README tells the user to paste a set-up prompt into a coding agent;
- it ships `skills/blood/SKILL.md` and `AGENTS.md`, and `AGENTS.md` states the goal as "seconds
  from edit to complete verdict (types, ownership, reaching tests)".

Read for this note: branch `dev` as of 2026-12-28 (commit `8d65bb0`), release `v0.0.25`. The
coverage I read is all secondary (Flavio Copes, 2026-12-24; Linuxiac, 2026-12-25; an essamamdani.com
audit of `v0.0.19`). It adds nothing the repository does not say. The Register's piece redirected
to another host and was not read.

### The mechanism

**How the model calls it.** Through the CLI, as the skill teaches:

- `blood check [PATH|SYM...]` checks files or named definitions.
- `blood test [TARGET...]` type-checks only the selected tests and what they reach. The skill makes
  it the inner loop and keeps `check` and `lint` for a final gate.
- `blood show --sig`, `blood map --sig` and `blood guide std` print signatures, so the model sees
  the context it is checking against.
- `blood lsp` is a language server.
- There is no MCP check tool. `pkg/mcp` is a library for writing MCP servers.

**What a piece is.** A definition: a `fn`, type, const, layer or test. Definitions live in a
content-addressed store (`blood load DIR`, cached under `~/.cache/blood`). Per the README and the
site, a change to a function body reuses the callers' type checks, a change to a signature
rechecks the direct callers, and only tests whose result could change run again.

**The context.** The whole workspace loaded into the store, plus a sealed standard-library store.
A piece is never checked on its own: outside a project, store-opening verbs refuse with
`{"ok":false,"error":"no_project",...}` (`skills/blood/references/errors.md`).

**Missing pieces.** Blood has typed holes, written `?N: Type` or `$name`. Reaching one is the
`typed_hole` diagnostic, whose message gives the hole's expected type and the locals in scope
(`errors.md`; `compiler/check/stage_hole_tests.blood`). Undefined names are not stubbed: the
model writes the hole itself.

**What it checks:**

- syntax, names and types;
- ownership and borrowing (`use_after_move`, aliasing, region escapes);
- effects: a function lists the services it `needs` and the errors it `fails` with;
- totality of contract clauses, and trivially false `requires`. `requires` and `ensures` are
  otherwise runtime contracts that trap with `RequiresViolation` or `EnsuresViolation`;
- tests, property tests with shrinking, and model checking (`pkg/verify`); `blood lint` on top.

**What it returns.** `blood --json check` gives `{ok, diagnostics}`. `diagnostics` is a list of
sorted, compact, rendered strings, each led by a stable snake_case code; there are no separate
code, span or fix fields (`errors.md`). Codes and fixes are tabulated for the model in the same
file.

**Evidence that it helps models.** None published. The figures are speed:

- 0.2 s to check a one-line change to a compiler function in Blood's own 3.6 million lines (README);
- the essamamdani.com audit relays provisional `v0.0.17` receipts against `cargo check`.

`AGENTS.md` asks for diagnostic and syntax changes to be tested on agent evals, but no eval result
is in the repository or the coverage.

### What carries over

Blood's piece-checking is a property of an incremental, whole-project compiler. Its value is speed
on millions of lines, plus a skill that tells the agent to check narrowly and often. Aether's
programs are tens to a few hundred lines, and a whole-program compile-only run takes about 0.1 s
(below). What could matter for Aether:

- checking a piece before its callees, or `main`, exist;
- a report for one piece that errors elsewhere cannot hide;
- running one piece, so its contracts are tried.

Typed holes come with Blood's richer types and matter less here.

## 2. What Aether has now

Verified on 2026-12-28 against `Aether Compiler Version: 2026-12-17-3+1385420` (1.22-dev), built
from `origin/main` at `1385420b`. The probes are small files compiled with
`aether --no-cache --no-run`.

| Probe | Result today |
|---|---|
| A file of functions with no `fn main` | ENTRY-001 "nothing to run", even with `--no-run` (`src/aether/ast_parser.c:29766-29846`) |
| The same functions inside `mod Frag { ... }` | compiles: a file that declares a `mod` is exempt from ENTRY-001 (`ast_parser.c:29825`) |
| Top-level statements, no `main` | compile and run (script mode) |
| A function calling an undefined helper | SCOPE-001 for the helper; with several, all of them are listed |
| Undefined helpers plus a type error in another function | only the SCOPE-001s; the type error appears once they are fixed |
| A purity or effect error plus a type error in another function | only the ANN-001 or FX-001; TYPE-001 needs a second round |
| Two syntax errors in two functions | only the first SYN-001 |
| Several type errors | all reported together |
| `@pure` calling a non-pure helper | ANN-001, with a hint naming the line to add `@pure` |
| A stub `@pure fn weight(x: Int) -> Int { halt(99); ret 0; }` | ANN-001: `halt` is effectful, so a trapping stub cannot be pure |
| `@post` violated at run time | CON-001 with the function and the clause, coded in JSON |
| `--diagnostics-json` | an array of `{severity, phase, kind, code, file, line, column, message, hint, raw}` |
| A function header with no body, `fn weight(x: Int) -> Int` | compiled then; calling it failed at run time with an uncoded backend error (section 6). SYN-001 since `2026-12-28-1` |

Other surface:

- `--diagnostics-toon`, `--explore=FILE` (every compile step as JSON), `--dump-ast-json`.
- `--deny` effect classes, `--fx-record` and `--fx-replay`.
- `--check-cost`: times `@cost` budgets; it is not a checker.

Contracts are `@pre`, `@post` and `@cost` above a function, plus `@pure`
(`docs/aether_for_llms_and_others.md`, "Purity and contracts"). `@pure` and the `fx` fence are
judged per function, but a callee's purity is deferred until every function and module is
registered (`src/aether/semantic.c:6168-6200`).

**Modules.** A `mod` file can be compiled alone, and `use "name";` loads a module file from
beside the program, so a context of real code can already be supplied as a module. Modules export
`const`, `fn` and record types; a tuple does not cross `use`.

**The MCP server.** The agent tester that reviewed the 1.0 betas uses an MCP runner that this
repo does not track (`docs/releases/1.0.md:33-35`; roadmap item T4, `docs/aether_roadmap.md:217`).
It has three tools:

- `get_aether_guide` (in parts);
- `get_aether_version`;
- `run_aether_code`: one complete program, up to a few extra module files beside it, the flags
  `--no-run` and `--diagnostics-json` only, by default under `--deny net,proc,ext,sys` and a file
  sandbox, with a time limit.

So the agent can check a whole program or a module file, not a piece against a context.

**The benchmark's repair loop.** `tools/aether_doc_bench.py`:

- the model writes one whole program, the harness compiles and runs it, and on a failure
  `apply_repairs` (`:4735`) sends a repair prompt (`:1241`);
- the prompt holds the task, the expected stdout, a failure summary, up to 1,200 characters each
  of the observed stdout and stderr (`REPAIR_FEEDBACK_LIMIT_DEFAULT`, `:3615`) and the previous
  source;
- the model answers with a whole program again. It can call no tool while it writes, and
  `--diagnostics-json` is rerun only to classify a failure (`:3227`).

The board scores after one repair round. I9-F, the deciding instrument (D126,
`docs/aether_decisions.md:164`), scores first tries with no repairs.

**What fails today on I9-F.** First diagnostics of the failing programs, per arm, are in
`bench/open_programs/runs-fixed-20261214/report.md`. Compile-time codes lead for most arms:

| Arm | SCOPE-001 | SYN-001 | NAME-001 | FX-001 | PAR-002 | "ran, wrong output" |
|---|---|---|---|---|---|---|
| `i9f-s42-none` | 21 | 5 | 3 | 5 | 8 | 10 |
| `i9f-v5-none` | 12 | 6 | 5 | 1 | 2 | 11 |
| `i9f-flash2-none` | 3 | 8 | 6 | | 1 | 3 |

Two consequences:

- Any check before answering would catch most of these, a whole-program `--no-run` included. A
  piece check has to beat a whole-program check, not first tries.
- Wrong output is the class only a run can catch. It is 3 to 16 programs per arm.

### Where the front end assumes a whole program

- **The parser.** `parseAetherAstFile` (`ast_parser.c:29236`):
  - it stops at the first syntax error;
  - its entry-point rule (D16, `:29766`) rejects a file that would run nothing, except a module
    file (`:29825`);
  - a per-file list of function names, `g_aetherFileFns` (`:421`, saved and restored round each
    module parse at `:29876`), decides what a bare name refers to.
- **The pre-passes.** `src/aether/ast_prepasses.c`:
  - they are text transforms over the whole source, which keep its line numbers;
  - they scan the main source for `use` and load each module to learn exported types, record
    fields and function names (`ast_prepasses.h`).
- **Semantic analysis.** `aetherPerformSemanticAnalysis` (`semantic.c:8710`):
  - it runs source-text scans over the whole file first (`declareTopLevelNames`,
    `validateAetherSource`, `:8714-8749`), so any stubbing must happen in the text, not only in
    the AST;
  - next comes the effect and purity walk (`:8752`);
  - any error so far stops it there (`:8761`, `:8773`), before rea's name and type pass,
    `reaPerformSemanticAnalysis` (`:8777`). That is why an FX-001 hides a TYPE-001;
  - SCOPE-001 is raised in rea (`external/rea/src/rea/semantic.c:1406` at the pin `e7874d9`)
    against the whole program's symbol table;
  - the later coded passes (`aetherTypedRules`, ARR-001, PAR, loop exits) run only on a program
    with no errors.
- **Global state.** It is thread-local and reset between compiles (`aetherSemanticResetState`).
  Checking several pieces is safest as several compiles; each costs about 0.1 s.

## 3. Options, ranked

| Rank | Option | Value | Cost | Risk | Changes what programs compile or how they run? |
|---|---|---|---|---|---|
| 1 | Check one piece against declared signatures, others stubbed (`check_piece`, later `aether --check`) | high if it beats a whole-program check; unmeasured | S as a runner prototype; M in the front end | low: normal compiles untouched | no, tooling |
| 2 | Run one function on sample inputs, contracts live (`run_function`, `aether --call`) | medium to high: the only option that reaches wrong output | M | low to medium: trap stubs, printing any type | no, tooling |
| 3 | Expose them: MCP tools, a tracked runner (T4), CLI flags | enabler; no value alone | S | low | no, tooling |
| 4 | Keep going past a failing phase in normal compiles | medium | M | medium: cascades, longer stderr | no; diagnostics only, but every failing program's stderr changes |
| 5 | Statement fragments with declared locals | low | S on top of 1 | low | no, tooling |
| 6 | Typed holes, `?name` | low to medium | L | medium | yes: VERSION bump, decision row, guide text |

The task's third example, checking effects and `@pure` per function, is not a separate option.
Both checks are already per function. What they lack is the callees, and option 1's stubs carry
each declaration's `@pure`. Option 1's report adds an effects summary.

### Option 1: one piece against declared signatures

**What the model gets.** It sends:

- the piece: one or more full declarations;
- a context: earlier code, or signature-only declarations for what it has not written yet.

It gets back, per declaration, a full report that errors elsewhere cannot hide. Undeclared names
are listed with the arity seen at each call, so the model can declare them.

**Front end, when it moves into the compiler (`aether --check[=NAME,...]`):**

- **A new text pre-pass in `ast_prepasses.c`.** It keeps line numbers, like the others. For each
  target, it writes a synthetic source:
  - the target's text unchanged;
  - every other `fn` body, and every signature-only declaration, replaced on the same lines by a
    default return: `0`, `0.0`, `""`, `false`, `[]` typed by the signature, `{}` for a map,
    `new T()` for a record (fields default to zero values; checked), a tuple of defaults, or
    `ret;` (each compiles as a `@pure` body today; checked);
  - annotations kept, so a stub of a `@pure` function stays `@pure` and still compiles (a
    default return is pure, where a `halt` is not);
  - handle returns (`ToonNode` and the like) keep their real body, or are refused with a coded
    message.

  The stubbing is textual because the semantic scans read the text (section 2).
- **ENTRY-001 is skipped under `--check`.** An empty `fn main() -> Void { ret; }` is added when
  there is none.
- **Each synthetic source compiles as `--no-run`, in its own compile.** Diagnostics cite the
  original lines, since the line structure is kept.
- **SCOPE-001 for an undeclared callee gets a check-mode hint.** The hint says to declare the
  signature, with the arity at the call. Types cannot be guessed, so nothing undeclared is
  invented.
- **`--diagnostics-json` gains a per-target wrapper:**
  `{"target":"score","ok":false,"stubbed":["weight"],"undeclared":["helper"],"effects":{"pure":true,"fx_builtins":[]},"diagnostics":[...]}`.
- **The signature-only form.** A header with no body still parses, so `--check` can adopt it. In a
  normal compile it is SYN-001 since `2026-12-28-1` (D152, section 6).
- **Tests.** Fixtures go in a new `tests/fx/check/`. New statics follow the `aether_ios_check`
  rule (`static const` or `PSCAL_THREAD_LOCAL`).

**Language or tooling.** Tooling. A normal compile is unchanged, so there is no VERSION bump.
A decision row is still worth having, since it adds a supported flag and tool. Replay, fixtures
and the manual's snippet gate show that normal compiles did not move.

**Before any C is written.** The runner can do the same stubbing in a few hundred lines of Python.
It needs a brace matcher that skips strings and comments; Aether's lexical rules are simple. It
compiles each synthetic file with today's `--no-run --diagnostics-json`. That is enough to measure
whether pieces help (section 4). If they do, the front end takes the transform over, so the tool
and the compiler cannot drift.

**Measurement.** Arm A2 against A1 in the tool-using I9-F lap (section 4).

### Option 2: run one function on sample inputs

**What the model gets.** It sends the piece, a context and calls such as `clamp(140, 0, 100)`,
optionally with expected values. It gets back each call's value, or the coded stop:

- CON-001 when a `@pre` or `@post` fails;
- a runtime trap;
- a hole stop when a stub was reached.

**Front end (`aether --call 'EXPR'`, repeatable):**

- **The same pre-pass, but callees keep their real bodies.** A callee that is only declared gets a
  compiler-owned trap body that reports a new runtime code, for example "`weight` was called, but
  only its signature is declared". It is registered as a synthesized subtree, so the fx fence and
  the purity walk pass it, as the contract guard's injected `halt` is
  (`ast_parser.c:29861`). A default return here would give a silently wrong value.
- **A synthetic `main` evaluates each call inside `fx` and prints its value.** Scalars print
  directly. Arrays, maps and records print through generated loops, since `println` does not
  print a whole array.

**Language or tooling.** Tooling. The new runtime code appears only in synthetic programs.

**Measurement.** Arm A3, which is A2 plus `run_function`, against A2. It is the arm that can move
"ran, wrong output". It works only if the model writes useful calls and expected values itself, so
log how often it calls and with what.

### Option 3: MCP tools, a tracked runner and CLI flags

**What it is.** Roadmap item T4 already asks for a tracked runner with check, run, diagnostics and
guide commands, and an install script that verifies checksums. Add to it:

- `check_piece(piece, context?, targets?)`;
- `run_function(piece, context?, calls[])`;
- the existing whole-program run.

The untracked server would then call the tracked runner. The agent tester, the benchmark's tool
arm and any outside agent then share one code path, and CI can drive a scripted transcript, as T4
asks.

**Front end.** None beyond options 1 and 2.

**Language or tooling.** Tooling.

**Measurement.** None of its own; it is the vehicle for the measurements in section 4.

### Option 4: keep going after a failing phase, in normal compiles

**What it is.** Let rea's name and type pass run after an FX-001 or ANN-001, and let the parser
recover to report more than one SYN-001.

**Front end.** The gates at `semantic.c:8761` and `:8773`; parser recovery.

**Language or tooling.** No VERSION bump. But every failing program's stderr changes, and
cascades are likely: a scope error makes type errors that are not real. It touches:

- the diagnostic census (stderr over 1,200 characters is one of its metrics);
- the repair prompt's 1,200-character cut;
- the manual's `@reject` blocks;
- replay.

**Measurement.** The board after repair, and the census before and after.

Option 1's isolation gives pieces most of this without touching normal compiles, so it comes after.

### Option 5: statement fragments

**What it is.** Check a block of statements against declared locals, by wrapping it in a synthetic
`fn` whose parameters are those locals.

**Front end.** None beyond option 1.

**Value.** Low: models write whole functions, and option 1 covers them.

**Language or tooling.** Tooling.

**Measurement.** Only if A2 shows models asking for it.

### Option 6: typed holes

**What it is.** `?name` stands for an unwritten expression, and the compiler reports its expected
type and the names in scope, as Blood's `typed_hole` does.

**Language or tooling.** A language change: syntax that is an error today. It is allowed under
D75 as an additive form, but needs a VERSION bump, a decision row, spec text and guide text, which
counts against the medium guide's 15,000-token ceiling. The value is smaller than in Blood: Aether's
types are scalars, arrays, maps, tuples and records, with no ownership modes to work out.

**Measurement.** A guide A/B under the maintenance rules, plus a tool-lap arm.

Not now.

## 4. How to measure it before calling it an improvement

Neither instrument can see this today. The board and I9-F both take one answer, plus at most one
whole-program repair, and the model calls no tool while it writes. So the first piece of work is
the instrument.

**An I9-F tool lap.** Reported, not deciding, until a decision row adopts it, as D126 did for
I9-F:

- **Specifications.** The same frozen 280, `bench/open_programs/fixed-20261214.json`, the same
  grader and the same pass rule: prints the confirmed output, and is not mostly copied
  digit-bearing lines.
- **Protocol.** The model gets the first-attempt prompt plus a tool protocol. A plain-text
  protocol, such as a fenced request the harness answers, needs no native tool calling, which the
  fine-tunes were never trained on. Every arm has the same budget: the same number of tool calls
  and the same output tokens. The final answer is one whole program.
- **Arms, all in one session on one server version, paired by specification:**

  | Arm | Tools |
  |---|---|
  | A0 | none: today's first try |
  | A1 | a whole-program check and run (today's MCP tool) |
  | A2 | A1 plus `check_piece` |
  | A3 | A2 plus `run_function` |

- **Deciding contrast.** A2 against A1 answers "do pieces help beyond a whole-program check?". A1
  against A0 is reported: it measures a tool loop at all, which is likely large, since most I9-F
  failures are compile errors. A3 against A2 measures unit runs.
- **Rule.** D126's form: the paired difference in passes has a 95% bootstrap interval above zero,
  with McNemar's exact test reported. `tools/aether_open_programs.py report --specs --pair`
  already computes both.
- **Repeats.** Fix them before reading. With 280 items a 3-point effect may not resolve, as on
  the board.
- **Also reported per item:** tool calls, tokens and wall time.
- **Guards.** Options 1 to 3 change no normal compile, so the board, the fresh tasks and the
  feature suite cannot move. Replay and the fixtures show that. Keep the tools out of the guides
  and teach them in the tool descriptions and the lap's system prompt, so no guide A/B or token
  measurement is needed.
- **Models.** At least one hosted general model of the class the agent tester uses, and the live
  fine-tunes. If the fine-tunes ignore the tools, that is a finding about training data, not about
  the tools.

**Larger programs.** The claim is about larger programs, and I9-F's are short. If A2 against A1
reads "not separable" on I9-F, that does not settle it. The next instrument would be a frozen set of
multi-function specifications (for example five or more functions or records each), written and
judged by the I9-F pipeline into a new dated file, with its own decision row.

## 5. Recommendation

1. **The instrument (option 3, first part).** Add a tool protocol and arms A0 and A1 to
   `tools/aether_open_programs.py`, with the same scoring. Cost: a harness change, offline tests,
   and one lap of rig time per model. Decision row: a reported lap.
2. **`check_piece` as a runner prototype (option 1, first part).** Arm A2. No front-end change, so
   no VERSION bump and no row yet.
3. **Read A2 against A1 by D126's rule.**
   - If it gains: move the stubbing into the front end as `aether --check`, with fixtures, a
     decision row and a CHANGELOG entry; give the tracked runner and the MCP server
     `check_piece`; then build `run_function` (option 2) and measure A3.
   - If not separable: try the larger-program set before dropping it.
   - If it loses: stop at A1, the whole-program tool loop.
4. **Later or not now:** options 4, 5 and 6.

## 6. Side findings

- **A function header with no body compiles.** For example
  `fn weight(x: Int) -> Int` followed by `fn main() -> Void { let w: Int = weight(2); ... }`.
  `--no-run` succeeds, and the run fails with the uncoded backend line "Type mismatch: Cannot
  assign NIL to integer". A program that never calls it runs normally. It is undocumented and not
  in `tests/backlog/`. It is also the natural signature form for `--check`. Fixed in `2026-12-28-1`:
  SYN-001, under a D75-exception row (D152).
- **The ENTRY-001 hint for `fn weight(x: Int) -> Int;` was wrong.** It said the `;` comes "after a
  `}`" when there is no `}`. Fixed the same day: it names the function with no body.

## 7. As built (2026-12-28)

Steps 1 and 2 of section 5, with A3 left for later. How they differ from the plan above:

- **Protocol.** A reply with a line `TOOL: <name>` (Markdown around it tolerated) asks for a tool;
  the input follows, and `check_piece`'s input splits at a line `CONTEXT:`. Any other reply is the
  final program. The budget is `--tool-calls` (default 6); a tool call on the last turn counts as
  no program (an overrun). Turn t uses the program call's seed plus t at its temperature. Each
  turn is one flat prompt (the first-attempt prompt, the tool list, the earlier calls with their
  results, the calls left), so every destination kind works, the queue and command kinds
  included. Earlier turns past 24,000 characters are dropped, oldest first; a result is capped at
  1,200 characters per field, as in the repair prompt.
- **a0 is today's I9-F first attempt, byte for byte.** An existing I9-F run with the same model,
  guide and grader can stand as a0.
- **`check_piece` differs from option 1's front-end design** in three ways. There is no
  per-target JSON wrapper and no effect summary: the result is text, with the codes in the run
  record. Each piece function is compiled alone (the others stubbed) only when the piece fails
  and holds more than one function, at most eight. A signature-only declaration whose return
  type has no default value (`ToonDoc` and the like) gets a body that never returns,
  `{ while true { } }`, which is pure and is only compiled. Until D152 it was kept as a bare signature.
- **Wall time** is the sum of the model calls' times; compile and run time are not counted.
- **Smoke runs** (7 specifications, one per category; not results). Qwen3.5-9B with the medium
  guide never called a tool. Dory 2.0 4B with thinking off called tools on 13 of 14 tool-arm
  programs, often repeating one request until the budget ran out, and passed 5, 6 and 6 of 7 in
  a0, a1 and a2. Its replies put code on the `CONTEXT:` line, which the parser now accepts. A tool
  arm reads 5 to 7 times a0's prompt tokens: each turn sends the guide again.

- **Trials** (the same 7 specifications, arms a0, a1, a2 and a1-lookup; not results). They say a full
  lap on this set would not measure `check_piece`:
  - *A fine-tune calls no tool.* Gemma 4 12B v5 made none in 21 programs. Its training replies are all
    bare code, so the other fine-tunes probably do the same (not tried).
  - *Nobody checked a piece.* Devstral Small 2 with the medium guide checked and ran whole programs
    and never called `check_piece`. The programs are short: in Gemma v5's I9-F run the median is 46
    lines and nine in ten have at most 73. Measuring it needs longer programs.
  - *Check and run helped once.* On one JSON program a1's first draft did not compile; the
    diagnostic's hint fixed it, and the output was right where a0's was silently wrong. a1's other
    gain over a0 came without a tool call, so it is chance.
  - *`lookup` crowded out checking.* 26 of Devstral's 29 calls were lookups, mostly of names its
    guide already describes. Two programs spent 5 and 6 calls that way, were never checked, and
    printed wrong output.
  - *Devstral sometimes wrote its own result.* Four lookup replies went on with an invented
    `[Result N]`. The tool still answered the name asked for.

## 8. The rest of Blood

Sections 1 to 6 ask only about checking pieces. This section covers the rest of the language and
its tools, read later the same day. As in section 1, Blood publishes no evidence that any of it
helps a model: its separate benchmark repository measures speed and size, not agents. Each idea
below would have to be measured here.

"Today" was checked with small programs on `2026-12-17-3+1385420`.

### Worth trying, in order

1. **Looking up a signature or a topic.**
   - *Blood:* `blood map --sig 'std.text.*'`, `blood show --docs NAME` and `blood guide TOPIC`
     answer from the installed compiler, so they match its version and work offline.
   - *Aether, before this note:* nothing like it. A model had a whole guide in its prompt, or none.
     `--dump-ext-builtins` lists names without parameters.
   - *Built 2026-12-28* (`be57178c`): `lookup` in `tools/aether_runner.py` and the arm `a1-lookup` in
     the tool lap. One model has run it, in a trial of 7 specifications (section 7).
   - *Why it fits:* in the 13 I9-F runs of 2026-12-14 to 16, SCOPE-001 is the first diagnostic of
     102 failing programs. Over half of the 100 names recorded are near misses for a builtin that
     exists (`rename` 35, `remove_file` 10, `atan` 4); `PI` (14) and `ignore` (10) have no
     builtin.
   - *What may shrink the gain:* the hint already gives the right spelling for `rename`,
     `remove_file`, `file_delete`, `popcount` and `fileExists`, so a whole-program check (arm a1)
     fixes those too.
   - *Ceiling:* `PI`, `ignore` and `atan`, which had no hint, are 28 of the 3,640 programs in those
     runs. The most in one run is 9 of 280 (Gemma v5, no guide), about 3 points, which I9-F may not
     separate from noise. Hints for all three were added the same day, so a whole-program check
     reaches the same programs now.
   - *Measure:* `a1-lookup` against a1. The answers come from the generated appendix and the guide's
     sections, with no compiler change. It could also stand in for resending the guide each turn, which makes a tool arm read
     5 to 7 times a0's prompt tokens.
2. **An installable skill.**
   - *Blood:* the README gives one sentence to paste into a coding agent, and the skill ships
     inside each release. It is 18 KB, with 94 KB of reference files read on demand. One of its
     tables has the columns "Write" and "Not".
   - *Aether, before this note:* the card and the guides held the same kind of content, but nothing
     packaged them for an agent.
   - *Built 2026-12-28:* `skills/aether/SKILL.md`, about 120 lines, installed with the compiler. The card
     and the guides are copied beside it by `cmake --install`, so there is one source, and the text
     cannot be newer than the compiler; Blood has an open issue about exactly that. `aether_skill`
     checks the installed folder and runs its commands, and `aether_skill_snippets` runs its program.
   - *One pass with a model:* a small hosted model (Claude Haiku) got the folder and two tasks, and no other
     Aether text. It read the card, searched the full guide with `grep`, wrote a report over a
     CSV file that compiled at the first check and was right, and repaired a broken search in
     four checks (SYN-001, SYN-001, FX-001 twice, clean). It is one pass, not a measurement. It reported that the
     compiler's own FX-001 hint repeated a text with `{find(xs, 13)}` in it, and that nothing warned:
     FMT-001 saw `{n}` and `{xs[0]}`, and not a call or arithmetic in braces. Fixed the same day.
3. **Tests beside the code.**
   - *Blood:* `test "name" { assert ... }`. A test that takes a seed is a property test, and a
     failure is shrunk to a small input.
   - *Aether today:* `@pre` and `@post`, which fire only when `main` reaches them.
   - *Order:* `run_function` (option 2) is the tooling form and comes first. A `test` block would be
     an additive language form with a guide cost, so it waits for arm A3 to show a gain.
4. **A `@pre` broken by a literal, caught at compile time.**
   - *Blood:* `contract_violation_static` for the plain cases.
   - *Aether, before this note:* with `@pre n > 0`, the call `half(0)` compiled without a word and
     stopped at run time with CON-001.
   - *Built 2026-12-28* (language `2026-12-28-1`): a CON-001 warning when a call's literal arguments
     (numbers, Bools, texts) make a `@pre` of comparisons false. It changes no program. A `@pre` with a
     quantifier or a call in it, and a function of another file, are not checked.
5. **A step limit.**
   - *Blood:* `@budget(max_steps: ...)` stops a program after a fixed count, the same on every
     machine, and says why.
   - *Aether, before this note:* a program that never ends said nothing until the caller's time limit
     killed it.
   - *Built 2026-12-28* (language `2026-12-28-2`, D153): `--max-steps N` stops it with
     AETH-RUNTIME-STEP-LIMIT, the line and the calls that led there. It is a run option and not an
     annotation, so no program changes. The benchmark harness and `aether_runner.py` do not use it yet:
     it would change what a stopped program reports to a model, so it waits for the next paired run.
6. **A debug print allowed in `@pure` code.**
   - *Blood:* `dbg(expr)` prints to stderr and returns the value.
   - *Aether today:* any print in a `@pure` function is ANN-001, so a model has to remove `@pure` to
     look inside.
   - *When:* only if transcripts show models doing that. It is a new builtin.
   - *Looked for 2026-12-28, not found:* in 32,590 pairs of consecutive attempts at one task in
     `bench/results`, 103 functions lost their `@pure`. Two gained a print with it, and both prints are the
     program's own output; fifteen printed before and after, and all are a `main` marked `@pure` by
     mistake (`results/decisions/pure_dropped_census.py`). Those attempts were repairs from a
     diagnostic, where a model cannot run its own prints, so the tool trials are the better place to
     look; they have been too small to say. Not built.

### Aether already has it

- Stable codes with a fix for each, a JSON form, and docs tested against the compiler.
- Limits on what a program may do: `--deny`.
- Repeatable effects: `--fx-record` and `--fx-replay`. Blood replaces a service inside a test instead
  (files in memory, a fixed clock), which is finer. Revisit it with tests.
- "Eval-gated" changes to syntax and diagnostics. Blood states the rule; Aether publishes the runs.

### Not for Aether

- Ownership, `needs` and `fails` lists on every signature, and value types with a `where` rule. Each
  adds surface a model must learn, for problems Aether programs do not have.
- The incremental store, model checking and the bounds prover. They pay off on millions of lines.
- `blood rewrite`, which migrates code between versions. Aether's freeze (D75) removes the need.

## Sources

Blood, read 2026-12-28. Repository `github.com/anomalyco/blood`, branch `dev` at `8d65bb0`:

- `README.md`, `AGENTS.md`, `skills/blood/SKILL.md`;
- `skills/blood/references/{errors,language,traps}.md`;
- `docs/compiler-workflow.md`, `docs/guide/testing.md`, `docs/invariants.md`, `compiler/README.md`;
- `compiler/check/stage_hole_tests.blood`, `site/app/ex_incremental.blood`;
- `releases/v0.0.19.md`;
- the GitHub API for creation and release dates.

For section 8, branch `dev` later the same day (release `v0.0.25` still the latest):

- `docs/blood-defaults.md`, `docs/guide/{effects,language,testing,traps,upgrading}.md`,
  `compiler/prove/README.md`;
- the README and file list of `github.com/anomalyco/blood-benchmarks`;
- the open issues that mention agents or evals.

Site: `blood-lang.org`. Secondary: flaviocopes.com/blood (2026-12-24),
linuxiac.com (2026-12-25), essamamdani.com's audit of `v0.0.19`.

Aether:

- the build named in section 2, and probes in a scratch directory (not committed);
- `src/aether/ast_parser.c`, `ast_prepasses.{c,h}`, `semantic.c`;
- `external/rea` at `e7874d9`;
- `tools/aether_doc_bench.py`, `tools/aether_open_programs.py`;
- `bench/open_programs/runs-fixed-20261214/report.md` (section 8's counts are its "first diagnostic"
  and "Names not in scope" lines, summed over the 13 runs);
- `docs/aether_decisions.md` (D16, D75, D126), `docs/aether_roadmap.md` (T4), `docs/releases/1.0.md`.
