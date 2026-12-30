# A native back end: design note

**Built since, as route A.** `--native` and `--build` came with PSCAL V.1R35 (2026-12-18), for every front end: pscal-core
translates the bytecode to C, as section A below proposes. The [manual](aether_manual.md) has the two options, and
`Docs/c_backend_scope.md` in the PSCAL umbrella the record of the work. The rest of this page is the proposal as it was.

2026-12-11. Language `2026-12-11-27`, label `1.21-dev`. **A proposal, not adopted:** no decision row covers it, and every pick below is a recommendation until one does. Nothing here changes what programs compile or how they run.

## The question

Aether already compiles. The front end lowers a program to the shared PSCAL AST, and pscal-core's compiler turns that into bytecode for its stack VM; the bytecode is cached per source file, and `--dump-bytecode` shows it. The long-term question is a second back end that produces native machine code, for programs where the VM's speed matters.

This note compares the routes and their licenses, describes how a native path could be held to the VM's behaviour, and proposes a first step that changes nothing: measuring whether the VM is the bottleneck at all.

## What binds any route

- **The standing rule** in `docs/aether_decisions.md`: "No Aether VM, bytecode or runtime: Aether is a front end over the shared engine." A native back end fits it only if it lives in pscal-core, serves every front end, and runs on pscal-core's own runtime: its builtins, its value representation and its thread pool. An Aether-only code generator with a runtime of its own would break the rule.
- **The VM 2.0 plan's non-goals** (`Docs/pscal_vm2_plan.md` in the PBuild umbrella, §1): the stack ISA stays, there is no JIT, and the builtin signature `Value (*)(VM*, int, Value*)` does not break. Ahead-of-time translation is not a JIT, and it changes neither the ISA nor the signature. If a route is adopted, the plan should still say so in a dated line.
- **The iOS app keeps the VM.** An App Store app may not, in general, generate native code and run it, so programs on iOS run on the VM whatever is built here.
- **One behaviour per program.** A program must print the same stdout and stderr and exit with the same code on both paths, run-time errors and their line numbers included. D75 promises that a program valid under 1.0 keeps printing the same output; it allows performance work and additive features, which is what a native path is. The fixtures, the replay and the manual's checked output all assume a single behaviour.

## Routes

### A. Translate bytecode to C (recommended first)

A translator in pscal-core reads a compiled chunk, the same one the cache stores. It writes C that the system's compiler, gcc or clang, builds and links against pscal-core's static library (`pscal_core_static`).

- **Shape.** Each bytecode routine becomes one C function, and each jump a `goto`.
- **Stack slots.** They become C locals. This needs the stack depth at every instruction to be fixed at compile time, as a compiler's output normally is; N1 confirms it. The C compiler then keeps the values in registers. The dispatch loop and the stack round trips disappear, the same approach wasm2c takes with WebAssembly, another stack machine.
- **Opcode bodies are the VM's own.** The translator emits a call to the code the VM runs for each opcode, or an inlined copy of it. The arithmetic, type checks, copies and error messages are shared, not written twice. Today those bodies sit in the dispatch loop of pscal-core's `src/vm/vm.c` (16,082 lines). Factoring them out into callable functions is the largest piece of engine work in this route.
- **Builtins** are called through the VM's own table and signature (`getVmBuiltinHandlerById`), so none is rewritten. A builtin takes a `VM*`, so a native program still creates a VM struct to hold globals, error state and the thread pool. It never runs the VM's dispatch loop.
- **Threads and `par`.** `THREAD_CREATE` takes a bytecode entry address. The translator emits a table from entry addresses to native functions, and the thread pool starts native work through `vmTaskCreateNative`, which HTTP async jobs already use.
- **Run-time errors** keep their text and line numbers: each translated instruction passes its source line to the shared error path.
- **Mixed mode.** A routine that uses an opcode the translator does not handle yet can stay on the VM, which is in the same library. Coverage then grows opcode by opcode, in the order `--dump-bytecode` counts over the corpus give.
- **What it does not remove.** Values stay 16-byte tagged `Value`s (pscal-core's `src/core/types.h`), and every operation still checks types at run time. The gain is the share of run time spent on dispatch and stack traffic, which nobody has measured (N0).

### B. Typed code (later, for speed)

Aether is statically typed. A code generator that knew the types could keep `Int` and `Real` locals in plain C `int64_t` and `double` and call functions directly. That is where large gains on numeric loops would come from.

The PSCAL opcodes are generic (one `ADD` for every type), so the bytecode does not carry these facts today. A type pass over the bytecode could recover them, or the compiler could record them; route A would then pick unboxed fast paths where the types are proven. That is the ahead-of-time form of the quickening the VM 2.0 plan describes in §5.8. A separate typed code generator working from the AST would be faster to write, but it would be a second compiler whose semantics only testing keeps equal to the first. Design open.

### C. LLVM

Emitting LLVM IR instead of C gives direct control over optimisation and debug information, without a C compiler in between.

- **License:** Apache 2.0 with the LLVM exception, the same family as Aether, Rea and pscal-core, so there is no conflict.
- **Costs:** a very large dependency, and a C++ API that changes with every release; the textual IR changes less.
- **When:** only if C output proves limiting. QBE and MIR, both MIT-licensed, are small back ends between C and LLVM.

### D. A GCC front end (not recommended)

- **The compiler would be GPLv3.** GCC is GPLv3 or later, and a front end is built into the compiler binary itself, as the C, Go and Fortran front ends are. Apache 2.0 code may be included in a GPLv3 work, so the Aether, Rea and pscal-core sources could keep their license, but the combined compiler would be distributed under GPLv3. libgccjit is part of GCC and carries the same license.
- **Compiled programs would not be:** the GCC Runtime Library Exception lets them use any license.
- **Upstream,** a front end is contributed under GPLv3 (a DCO sign-off is accepted; no copyright assignment is needed), written in C++ against GCC's internal trees, and released on GCC's yearly cycle.
- **iOS.** The GPLv3 is widely held to conflict with App Store terms (the FSF's position), so this compiler could not ship in the iOS app. That app cannot run native code it generates anyway.
- **Against route A it gains little.** Under route A, GCC can still be the optimiser, and clang works too.

## Licenses a native program carries

The C that route A writes is the user's program, and neither gcc's nor clang's license reaches it; for gcc that is the Runtime Library Exception. The binary links pscal-core (Apache 2.0) and the vendored yyjson (MIT). It also links whatever the engine was built with: libcurl, SQLite and SDL where enabled. Shipping such a binary means shipping those notices, so `aether build` should write them beside the binary or say where they are. To confirm the exact set from the link line once a prototype exists.

## Holding the two paths to one behaviour

Most of the equivalence test exists already.

- **The harness.** `Tests/vm_diff_harness.py` in the umbrella runs a corpus through two VM builds and byte-compares stdout, stderr and exit codes. A native mode would compare the VM with the native binary instead.
- **The corpora.**
  - the 379 fixtures under `tests/fx/` that have an `.out` file (those with an `.unordered` file compare as multisets, for `par`);
  - the `tests/run.sh` corpus;
  - the 218 replay programs in `tests/replay/`;
  - the examples and the manual's programs.
- **The lap.** A CTest lap (label `native`) runs it on every commit that touches the translator, and a pin gate includes it.
- **Features of the VM only** need a stated answer before the first lap:
  - `--vm-trace-head` and `{trace on}` (VM only);
  - `--check-cost` (needs a native implementation or a stated exclusion);
  - the bytecode cache (native binaries are built on request, not cached by default).

## Proposed steps

Each step has a "done when". None starts without the owner's go-ahead, and N2 onwards needs a decision row.

- **N0. Measure first.** Find where run time goes today, before deciding anything.
  - Profile Release builds with a sampling profiler over the umbrella's `Tests/vm_bench/` set: arithmetic, calls, deep recursion, globals, records, strings, JSON and HTTP. These are Pascal programs today; add Aether twins.
  - Profile the replay programs and examples that run longer than a fixed floor.
  - Split their time into dispatch and stack traffic, opcode bodies (type checks, copies, frees), builtins, and compile.
  - *Done when:* a table under `results/decisions/` with the commands that reproduce it. The owner fixes a threshold before it is read; below it, the back end is parked.
  - *Cost:* CPU only.
- **N1. Check the stack-depth assumption.** A verifier pass over every chunk the corpora compile to reports any instruction reached with two different stack depths. *Done when:* none, or each exception is listed with its source shape. *Cost:* CPU only; no change to how anything runs.
- **N2. Prototype route A** behind a pscal-core build option, in mixed mode, for the opcodes Aether's output uses most. The opcode bodies are factored out of the dispatch loop as shared functions. *Done when:* the vm_diff harness shows zero differences for the interpreter after the refactor, and the native lap passes on the fixtures the prototype covers. *Cost:* the decision row; one pin gate.
- **N3. Full coverage and the lap.** Every opcode the Aether front end emits, with the native lap over all the corpora above in CTest. *Done when:* zero differences, `par` compared as multisets.
- **N4. Ship it opt-in.** `aether build prog.aether -o prog` builds a native binary. `aether prog.aether` stays on the VM: the default, and the only path on iOS. *Done when:* the manual documents it with a checked example, and `CHANGELOG.md` and a `VERSION` bump record it.
- **N5. Typed fast paths** (route B on top of A). Design open until N0 and N3 have numbers.

## Owner decisions

- **NQ1.** Whether to pursue a native back end at all, and the N0 threshold that would park it.
- **NQ2.** Where it lives: in pscal-core for every front end (recommended; it keeps the standing rule), or in Aether only (which breaks it).
- **NQ3.** The first route: A (recommended), B or C.
- **NQ4.** The command: `aether build` (recommended), or a flag on the run command.
- **NQ5.** A dated line in the VM 2.0 plan recording that ahead-of-time translation is not the JIT its non-goals exclude.
