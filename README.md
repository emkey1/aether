# Aether

<img src="assets/aether-logo.svg" alt="Aether logo" width="88" align="right"/>

**Aether is a small, statically-typed programming language designed to be
written by language models.** It compiles and runs real programs — typed records
with methods, `@pure` contracts, effect-scoped I/O, integer and real arithmetic,
and first-class JSON/TOON parsing — through a small, regular grammar. What sets
it apart is the design goal: a model should write *valid, correct* Aether **from
as little in its prompt as possible**, and the language is shaped by what
capable models actually reach for, not by taste. The primary measure is how
often local open-weight models get a task right with the medium guide (under
15,000 tokens) in their prompt; writing Aether with no guide at all, on a
fine-tuned model, is the long-run test.

```aether
@pure
fn classify(score: Int) -> Text {
    if score >= 90 { ret "distinction"; }
    if score >= 70 { ret "merit"; }
    ret "pass";
}

fn main() -> Void {
    fx { println("Ava: ", classify(92)); }   // Ava: distinction
    ret;
}
```

When a capable model consistently reaches for a construct that does not exist —
or trips on one that does — that is treated as a language bug and fixed. The
benchmark, not opinion, is the instrument: see the
[findings](docs/aether_specialization_findings.md) and the
[design rationale](docs/aether_architecture_and_rationale.md).

## You don't have to fine-tune a model to use it

Fine-tuning is the research frontier, but it isn't the cost of entry. The
concise guide
([`aether_for_llms_with_small_contexts.md`](docs/aether_for_llms_with_small_contexts.md),
~815 lines) pasted into the prompt gets a frontier model that has *never seen
Aether* writing valid, correct programs a surprising fraction of the time — the
grammar is small and regular enough to pick up in-context.

And the loop closes. When a model slips, the compiler doesn't just reject the
code: it names the mistake and tags it with a stable error code — `FX-001` for an
effect used outside an `fx` block, `ANN-001` for a misplaced contract, `TOON-001`
for a malformed TOON handle, and so on. Those same codes are section headings in
the guide, so the diagnostic points straight back to the paragraph that explains
the fix. A model can read its own error and correct the program on a second pass.

Measured: in the [guided benchmark](docs/aether_guided_benchmark.md), a 120B
model writes the **full 30-task v2 benchmark correctly** from the guide alone —
no fine-tuning (and in the broader archived sweep, so does a 122B).

## How it runs

Aether is a contract- and effect-typed front end for the **PSCAL** VM. It lowers
to [Rea](https://github.com/emkey1/rea): it parses its own source, runs its own
semantic analysis (effects, purity, contracts), and emits the shared PSCAL AST,
which the shared bytecode compiler lowers and the PSCAL VM runs. It carries no VM
or front-end engine of its own — it reuses the shared Rea engine and installs its
overrides (parser, semantic analysis, diagnostics, source rewriting) through the
engine's hook seam (`rea`'s `src/rea/frontend_hooks.h`) via
`aetherInstallFrontendHooks()`. The dependency chain is **aether → rea →
pscal-core**. `rea` and `pscal-core` are vendored as git submodules under
`external/` and wired in through CMake `FetchContent` (`SOURCE_DIR`).

## Build

`rea` and `pscal-core` are vendored as git submodules under `external/`, so clone
recursively. A plain clone leaves `external/` empty and the build fails.

```sh
git clone --recurse-submodules https://github.com/emkey1/aether.git
cd aether
cmake -S . -B build      # builds aether against external/{rea,pscal-core}
cmake --build build -j
./build/aether --no-cache program.aether
```

Already cloned without `--recurse-submodules`? Run `git submodule update --init
--recursive` once, then build.

Networking (`http*`, `socket*`) is on by default and needs **libcurl** headers
present at configure time — `brew install curl` on macOS, `libcurl4-openssl-dev`
or equivalent on Linux. It is documented language surface and `tests/run.sh`
exercises it, so the default build is the one the docs describe. To build a
network-less binary instead, configure with `-DAETHER_ENABLE_CURL=OFF`.

## Install

```sh
cmake --install build --prefix /usr/local
```

This puts the `aether` binary in `<prefix>/bin`, the example programs in
`<prefix>/share/aether/examples`, the language docs in
`<prefix>/share/doc/aether`, and a skill for coding agents in
`<prefix>/share/aether/skills/aether`. The fetched dependencies (rea, pscal-core) guard
their install rules to standalone builds, so only Aether's own artifacts are
installed.

### With a coding agent

Paste this into the agent, with the prefix you installed under:

> Read /usr/local/share/aether/skills/aether/SKILL.md and follow it whenever you
> write or fix Aether (`.aether`) code.

The [skill](skills/aether/SKILL.md) says how to check, run and fix a program, and
has the language card and the guides of the installed version beside it. An agent
with a skills folder can keep a copy: for Claude Code,
`cp -R /usr/local/share/aether/skills/aether ~/.claude/skills/`. Copy it again
after an upgrade.

## Running programs

```sh
aether prog.aether                 # compile (cached) and run
aether --native prog.aether        # translate to C, compile, run that
aether --bundle prog.aether -o prog   # one executable, the bytecode inside
aether --build prog.aether -o prog    # one executable, the C translation inside
```

- `--no-cache` compiles fresh and neither reads nor writes the bytecode cache
  (`~/.pscal/bc_cache`); `--prune-cache` removes entries whose source is gone.
- `-O0` turns off the compiler's and the VM's optimizations (debugging, A/B
  timing) and implies `--no-cache`. They are on by default: the VM fuses
  common instruction runs into 43 superinstructions when a program loads,
  takes fast paths for loops and element access, and keeps small records on
  a per-thread free list.
- `--native` translates the program to C, compiles it with the system C
  compiler (`$PSCAL_CC`, else `$CC`, else `cc`) and runs that, cached in
  `~/.pscal/native_cache`. If a step fails it runs in the VM, with a notice.
  It needs the VM's headers, which the umbrella build of
  [PSCAL](https://github.com/emkey1/pscal) provides and installs to
  `<prefix>/lib/pscal-native`; a build of this repository alone runs the
  program in the VM.
- `--bundle` writes a copy of the `aether` binary with the bytecode appended,
  instead of running it. The copy needs no compiler and no imports at run
  time, and takes the program's arguments. `--build` also puts in the
  program translated to C (a C compiler is needed to build it, not to run it;
  no `-O0` yet). This is for distribution, not source protection: strings in
  the program stay readable. On macOS the appended data leaves the code
  signature invalid under strict checks; the file runs, but it cannot be
  re-signed or notarized. Not available in the iOS app. See
  [bundled executables](https://github.com/emkey1/pscal/blob/main/Docs/bundled_executables.md).
- `--deny LIST` refuses builtins of these effect classes: `io`, `net`,
  `proc`, `clock`, `random`, `ext`, `sys`, `all`; a refused call stops the
  program with one line naming it. `--max-steps N` stops a program that has not
  finished after N VM steps and names the line it was at. `--fx-record FILE` and `--fx-replay FILE`
  record the results of effectful builtins and replay them.
- `--explore=FILE` writes every step of the compile (tokens, trees, bytecode)
  as JSON and exits; `--step=FILE` and `--step-from=FILE` run the program one
  stop at a time, writing the VM's state as JSON (see pscal-core's
  `src/vm/step.h`).
- `--dump-ast-json`, `--dump-bytecode`, `--dump-bytecode-only` and
  `--vm-trace-head=N` show the tree, the bytecode or the first N instructions.
- `--check-cost` times each call of a function with an `@cost` budget and
  warns at exit about each budget a call ran over.

`aether --help` prints every option.

## Test

The `.aether` conformance corpus lives in [`tests/`](tests/) and runs under CTest:

```sh
ctest --test-dir build --output-on-failure
```

You can also run it directly against any binary by pointing `AETHER_BIN` at it
(this is how the umbrella build exercises the same corpus):

```sh
AETHER_BIN="$PWD/build/aether" tests/run.sh
```

## Examples

Runnable programs live in [`examples/`](examples/), from `base/hello` through the
`showcase/` agent demo:

```sh
./build/aether --no-cache examples/base/hello
./build/aether --no-cache examples/showcase/agent_report
```

## SDL graphics (optional)

Aether can drive the PSCAL VM's SDL backend (windows, 2D drawing, input). It is
off by default; build with `-DAETHER_ENABLE_SDL=ON` and see
[`examples/sdl/`](examples/sdl/) for a runnable demo and the build details.

## Docs

**Learning Aether?** Read [`docs/aether_manual.md`](docs/aether_manual.md),
the manual for people: building and running, a tour, every part of the
language with runnable examples, how to read a diagnostic, and why the
language looks the way it does. CTest runs every program in it and checks the
output it shows.

New to the repo, or an agent working in it: start with [`CLAUDE.md`](CLAUDE.md).

The three LLM-facing guides are the product, written to be pasted into a
model's prompt (sizes in o200k tokens, measured 2026-11-24):

- [`aether_for_llms_and_others.md`](docs/aether_for_llms_and_others.md): the full guide (38,066 tokens; frontier contexts), ending in a generated builtin inventory
- [`aether_for_llms_medium_contexts.md`](docs/aether_for_llms_medium_contexts.md): the working guide (13,477 tokens, hard ceiling 15,000; ~32K contexts). The benchmark's main tier
- [`aether_for_llms_with_small_contexts.md`](docs/aether_for_llms_with_small_contexts.md): the concise guide (10,445 tokens; ~16K contexts, ceiling 8,000 to be reached by the next small-guide pass)

Maintainer docs in [`docs/`](docs/):

- [`aether_architecture_and_rationale.md`](docs/aether_architecture_and_rationale.md): how it is built and why (as-built)
- [`aether_doc_maintenance.md`](docs/aether_doc_maintenance.md): the rules for editing the guides (budgets, stamps, gates)
- [`aether_spec.md`](docs/aether_spec.md): the normative language spec (skeleton), whose examples run as a test
- [`aether_decisions.md`](docs/aether_decisions.md): the decision register
- [`CHANGELOG.md`](CHANGELOG.md), [`aether_guide_changelog.md`](docs/aether_guide_changelog.md), [`ideas_and_todo.md`](docs/ideas_and_todo.md): the language versions, the guide stamps, the backlog
- [`aether_guided_benchmark.md`](docs/aether_guided_benchmark.md), [`aether_specialization_findings.md`](docs/aether_specialization_findings.md): benchmark results with and without a guide

Historical, kept for the record and not a description of today's compiler:
[`src/aether/DESIGN.md`](src/aether/DESIGN.md) (the original design vision),
[`parser_roadmap.md`](docs/parser_roadmap.md) and [`docs/archive/`](docs/archive/).
The pipeline as built is §2 of the
[architecture and rationale](docs/aether_architecture_and_rationale.md#2-the-compile-pipeline-as-actually-built).

## Models and benchmarks

### Fine-tuned models on Hugging Face

These models write Aether with no guide in the prompt. Each is a LoRA fine-tune
of an open-weight model, published under
[huggingface.co/emkey1](https://huggingface.co/emkey1). The card of each
repository has its scores, its recipe and how to serve it.

| Model | Base model | Trained on | Repositories |
|---|---|---|---|
| Qwen3.8-Flash-Next-Aether | [Qwen3.8-Flash-Next](https://huggingface.co/Qwen/Qwen3.8-Flash-Next), a mixture of experts | Aether 1.2 | [4-bit GGUF for llama.cpp](https://huggingface.co/emkey1/Qwen3.8-Flash-Next-Aether-GGUF) (102 GB) · [adapter](https://huggingface.co/emkey1/Qwen3.8-Flash-Next-Aether-LoRA) |
| Qwen4-35B-A3B-Aether | [Qwen4-35B-A3B](https://huggingface.co/Qwen/Qwen4-35B-A3B), a mixture of experts | Aether 1.2 | [4-bit GGUF for llama.cpp](https://huggingface.co/emkey1/Qwen4-35B-A3B-Aether-GGUF) (36 GB) · [adapter](https://huggingface.co/emkey1/Qwen4-35B-A3B-Aether-LoRA) |
| Gemma-4-12B-Aether | [Gemma 4 12B](https://huggingface.co/google/gemma-4-12B-it) | Aether 1.2 | [6-bit GGUF for llama.cpp](https://huggingface.co/emkey1/Gemma-4-12B-Aether-GGUF) (9.8 GB) · [8-bit for Ollama](https://huggingface.co/emkey1/Gemma-4-12B-Aether-int8) (12.8 GB) · [merged](https://huggingface.co/emkey1/Gemma-4-12B-Aether) (24 GB) · [adapter](https://huggingface.co/emkey1/Gemma-4-12B-Aether-LoRA) |
| Qwen3.6-35B-A3B-Aether | [Qwen3.6-35B-A3B](https://huggingface.co/Qwen/Qwen3.6-35B-A3B), a mixture of experts | Aether 1.0-beta | [merged](https://huggingface.co/emkey1/Qwen3.6-35B-A3B-Aether) (72 GB) · [adapter](https://huggingface.co/emkey1/Qwen3.6-35B-A3B-Aether-LoRA) |
| Qwen3.8-27B-Aether | [Qwen3.8-27B](https://huggingface.co/Qwen/Qwen3.8-27B) | Aether 1.0-beta | [merged](https://huggingface.co/emkey1/Qwen3.8-27B-Aether) (56 GB) · [adapter](https://huggingface.co/emkey1/Qwen3.8-27B-Aether-LoRA) |

A model knows the language as of the version it was trained on, and nothing
added since. All five are Aether specialists. The two trained before Aether
1.2 write worse Python than their base models, and the Python of the three
trained on 1.2 was not measured, so use the base model for anything else.

The Flash-Next and Gemma models were trained again on 2026-12-15, on data that
adds the forms of Aether 1.1 and 1.2, `par`, file effects, methods and
contracts. Each replaced the previous version because it wrote more of 280
fixed program specifications correctly (Flash-Next 259 against 247, Gemma 240
against 219) without losing more than 3 points on the benchmark, the 1.1/1.2
forms or 826 fresh tasks. The previous versions stay in the same repositories
at the tags `v1` (Flash-Next) and `v3` (Gemma). The release notes are
`training/training_runs/qwen38-flash-next-v2/RESULTS.md` and
`training/training_runs/gemma4-12b-v5/RESULTS.md`.

The Qwen4 file is the one sized for a 24 GB graphics card. With a 32K context
llama.cpp held about 21 GiB of GPU memory and kept another 13 GiB, an n-gram
table, in system memory. That was measured on a larger GPU; the file has not
been run on a 24 GB card. The Flash-Next file needs far more: its server held
about 96 GB.

### Benchmark and training records

The benchmark harness, its task suites and archived reports are in
[`bench/`](bench/README.md), and the training corpus and run records in
[`training/`](training/README.md); both moved into this repository on
2026-10-17. Per-run reports are in [`docs/benchmarks/`](docs/benchmarks/).
Earlier training recipes and analyses are in the companion repo
[**aether-infrastructure**](https://github.com/emkey1/aether-infrastructure).

## License

Licensed under the [Apache License, Version 2.0](LICENSE); see [NOTICE](NOTICE)
for copyright and third-party notices. rea and pscal-core, vendored under
`external/`, carry the same license and their own NOTICE files.
