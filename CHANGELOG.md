# Aether language changelog

Aether language versions use the date-stamp scheme `YYYY-MM-DD-N` (the same scheme
as the guides): the date of the last language-affecting change, with `N`
distinguishing multiple such changes on a single day. The value lives in
[`VERSION`](VERSION), is reported by `aether --version`, and is stamped into every
benchmark result for traceability.

A release label (D75: `1.0-beta1`, `1.0`, `1.01-dev`, ...) lives in [`RELEASE`](RELEASE)
and follows the date in `aether --version`; a release gets its own line here.

Bump it with `tools/bump_version.py` **only** when a change alters what programs
compile or how they run — a syntax, semantic, or builtin change — and never on a
plain rebuild. Because the stamp is checked in, every node that builds a given
commit reports the same version, so a real mismatch between nodes means one is
genuinely behind. Each bump should add an entry below.

## 2026-12-31-1

The front end on `1.22-dev`, with the pscal-core and rea pins of the same day; not a release.

- **A function with more than about 128 variables** was refused with "Too many local variables in one function". It can
  have 32,768 (`many_variables_pass` in `tests/fx/diag`).
- **Large programs compile in a time that grows with their size.** Looking up a name went through all names, so a program
  twice as long took four times as long.

## 2026-12-30-1

The front end on `1.22-dev`, with the pscal-core and rea pins of the same day; not a release.

- **Hints for lists of lists and of maps**: for `List[List[Int]]`, `Vec<Vec<i32>>` and `List<Map<String, Integer>>` the
  hint wrote `List[]`, `Vec[]` and `Map[]`, which are no types either, and for Swift's `[[Int]]` it spoke of arrays of a
  fixed size. It writes the whole type in Aether's words now, `Int[][]` and `Map[Text, Int][]`
  (`list_of_*_type_fail`, `vec_of_vecs_param_fail` and `swift_nested_list_type_fail` in `tests/fx/diag`).
- **A name that a module looks for in itself**, as `Counter.first()` inside `mod Counter` without such a function, ended
  the program with exit status 1 and no message. It is SCOPE-001 with the module's file and line.
- **A record with more than 255 fields**: an array behind the 255th was set up in another field, so `length()`
  refused it and a write to it stopped the program.
- **`--help` and `--version`** work as in PSCAL's other programs, also as `-h` and `-v`, and an option that `aether`
  doesn't know gives two lines, not the whole help. A bytecode file saved by an older version (`.pbc`) must be
  compiled again.
- **A server on a Mac** was ended by a client that hung up before the first answer to it. `socketsend` gives -1 then,
  as on Linux.
- The manual says which memory a program gives back by itself, and what `dispose` is for.

## 2026-12-28-2

The front end on `1.22-dev`, with the pscal-core and rea pins that hold the step limit; not a release.

- **A step limit** (D153): `--max-steps N` stops a program that has not finished after N VM steps, with
  `AETH-RUNTIME-STEP-LIMIT` and exit status 1. The message names the line the program was at and up to three lines of
  the calls that led there, which for an endless loop in a helper is the call that never returned. The count is of the
  bytecode as compiled, so one binary stops one program at the same place on every machine. Each `par` branch
  counts its own steps. Time spent waiting (`read_line`, `sleep`, a request) is not counted. A program run
  with a limit takes about twice as long, and always runs in the VM, `--native` or not; without the option nothing
  changes. Rea has the option too, with an uncoded message (`max_steps_*` in `tests/fx/sandbox` and `tests/fx/par`).
- **More FMT-001 warnings**: a call, arithmetic or `:.2f` in the braces of a text, as `println("b {n + 1}")`,
  `println("a {find(xs, 12)}")` and `println("c {avg:.2f}")`, printed the braces without a word. They get the warning
  `{n}` has, and its hint passes the value as its own argument, `format_float(avg, 2)` for the last. The hint for `{n}`
  beside such braces left them in the text, and so did the FX-001 hint for a `println` outside `fx`; both write the
  whole call now. `${n + 1}` and `#{n + 1}` are seen too. Every name must be in scope and every call must be of a
  function of the file, a method or a builtin, so JSON, CSS, `{x, y}` and a rule in words such as `{lo <= hi}` stay quiet.
  It is a warning: over 26,095 distinct archived programs no verdict and no message changed
  (`results/decisions/brace_expr_census.py`; `text_template_expr_*` and `fx_text_template_expr_fail` in `tests/fx/diag`).
- **A skill for coding agents** is installed with the compiler, in `<prefix>/share/aether/skills/aether`: how to check
  and run a program, what compiles and still surprises, and the card and the guides of the same version beside it.

## 2026-12-28-1

The front end on `1.22-dev`; not a release, no pin moves.

- **Freeze break** (D152, an owner decision under D75): a function with no body is SYN-001. `fn weight(x: Int) -> Int`
  with nothing after it compiled, at the top level, in a `type`, in a `mod` and as a nested function; a call to it
  stopped the program with the uncoded "Type mismatch: Cannot assign NIL to integer". A program that held one and never
  called it ran, and no longer compiles: delete the header, or write its body. `fn weight(x: Int) -> Int;` was
  ENTRY-001 beside a `main` and is SYN-001 now. The message names the line of the
  definition when the file has one, and every such line to delete. A file that failed on anything else in its text keeps
  that message. Of 26,095 distinct archived programs one compiled and is refused now, and it is `fn main() -> Void` alone
  (`results/decisions/no_body_pre_literal_2026-12-28.md`).
- **New warning**, CON-001: a call whose literal arguments make the `@pre` of the function it calls false, as `half(0)`
  under `@pre n > 0`, which compiled without a word and stopped when it ran. It reads numbers, Bools and texts, and a
  condition of comparisons, `&&`, `||` and `!`. It changes no program's stdout or
  exit status. No archived program holds such a call; 1,500 random contracts agree with what their calls did when run.

## 2026-12-17-3

**Release `1.21`** (D75, D151): declared by the owner on 2026-12-17 and tagged `1.21`; `--version` prints
`Aether Compiler Version: 2026-12-17-3 (1.21)`. It carries the 113 languages `2026-12-08-12` to `2026-12-17-3`: all of
`main` on that date, the bug-hunting campaign's branch merged into it. Under D75 as amended on 2026-11-28, D127 to D150 are
the owner's decisions on what the campaign found: thirteen forms that compiled are refused with a coded error (D127 to D138,
D149), freeze breaks the owner accepted (D97, Q7); D139 to D141, D144, D145 and D147 change what a program prints or does,
and D142, D143 and D146 what a builtin returns. A census of 26,094 distinct programs finds 15 that compiled and are refused
now, all D128's `ret value;` in a `-> Void` function, none of which printed its task's output. KPI S reads by paired replay, as at 1.2: of 274 archived first attempts, 242 graded passes as archived and 217 on the release binary (217 on 1.2), all 43 moves waived and none unwaived; its
`bench/results/instrument_log.csv` row is logged right after the tag. Re-graded on 1.2 and on the release binary, 38 of 57,646 archived attempts (35,164 from the boards, 22,482 from the fine-tunes' scoring) change grade, none from a pass or into `silent_wrong`, and no unwaived regression is new (`results/decisions/campaign_d127_d150_2026-12-17.md`). Known at the tag: the 1.21 release notes' list.

This version and `2026-12-16-1` below were built on the campaign branch, whose commits print
`2026-12-17-1` (`2bf3ef5`) or `2026-12-17-2` (`3fef3b2` to `a730f95`) for this one; `main`'s `2026-12-17-1` and
`2026-12-17-2` (`system_info`) came between them, and `main` gains both with this version.

The front end on `1.21-dev`, with the next pscal-core and rea pins; not a release. The owner's decisions D127 to D150
of 2026-12-17 on what the bug-hunting campaign found. **Freeze breaks** (D97, Q7, as D96 was): the warnings of
`2026-12-16-1` below are errors now, so a program that held one of these forms and ran correctly no longer compiles,
and D140, D141, D144, D145 and D147 change what a program that compiled prints.

- Errors that were warnings: `0x` with no hex digit, SYN-001 (D127); a value after `ret` in a `-> Void` function,
  FLOW-002 (D128); a compound assignment that `x = x + v` would refuse, TYPE-001, now for a field target too
  (`p.n += "y"`) (D129); a Bool index, TYPE-001 (D130); a record compared with a scalar or ordered with `<`, TYPE-001
  (D131); one map key written in two forms, NAME-001 (D132); const Int arithmetic past the Int range, TYPE-001
  (D133); a `for` variable that reuses a name, NAME-001, as for `loop` (D134); `not` as a parameter or `let` name,
  SYN-001 (D135); a par loop whose body writes a global, PAR-001 (D136); a wrong argument count on `atan2`,
  `arctan`, `arcsin`, `arccos`, `cotan`, `sinh`, `cosh`, `tanh`, `odd`, `factorial` and `fibonacci`, BUILT-002
  (D137); a `ToonNode` or `ToonDoc` where an Int is expected (assigned, passed, in an Int array, compared with a
  number, printed) and `toon_encode` of a handle, TOON-001 with the getters as the hint (D138). The fixtures are
  renamed `_fail` (`hex_prefix_no_digits_fail`, `void_ret_value_fail`, `compound_assign_type_fail`,
  `index_bool_fail`, `record_compare_fail`, `map_key_same_value_fail`, `const_int_overflow_fail`,
  `for_loop_name_reuse_fail`, `not_as_name_fail`, `par_loop_global_write_fail`, `math_helper_arity_fail`,
  `toon_encode_handle_fail`, `toon_handle_as_int_fail`).
- A `Void` function's `@post` is checked at every `ret;`, as at its closing brace (D139): an early `ret;` skipped it
  (`void_post_early_ret_fail`, from the backlog).
- `/` between two Ints in a `const` folds to a Real, as `/` does everywhere (D4, D140): `const H: Real = 10 / 4;`
  is 2.5, where it was 2; a const typed `Int` keeps the Int part, as a `let` does (`const_int_slash_pass`).
- A map's element passed to a function that writes its array parameter is written back after the statement
  (D141, extending D122): `setFirst(m["k"], 3)` and `setFirst(r.m["k"], 3)` change the map, which kept its old
  array. An element of the map's array, `setFirst(m["k"][1], 3)`, keeps the ARR-001 warning; a record's field,
  `m["k"].xs`, was already written, a record being shared (`map_element_array_write_back_pass`,
  `map_element_array_param_warn_pass`).
- A map literal of 128 or more entries keeps every entry (D147): it kept only the last `n mod 128`, and an
  Int-keyed one of 200 stopped with the uncoded "makeValueForType called with unhandled type"; the SYN-001 warning
  is gone (`map_literal_128_pass`, `map_literal_200_int_pass`).
- A wrong argument count on an extension method (`fn f(self: C, by: Int)`) is TYPE-001 at compile time, too many or
  too few, whatever it returns (D149): `c.f(2, 3)` passed its values shifted, and `c.f()` stopped with the uncoded
  "Function 'c.t.f' expects 2 arguments, got 0." (`extension_method_arity_fail`).
- Engine (with the next pin): `mkdir` of a path that is a regular file returns its error number, where it returned 0
  (D142, `mkdir_on_file_pass`); `read_line()` and `read_all_stdin()` keep a lone `\r` and strip one only before a
  line's `\n`, where the rest of the line was lost (D143, `stdin_lone_cr_pass`, `stdin_all_lone_cr_pass`); a const
  `-0.0` keeps its sign, and `0.0` beside it stays `0.0` (D144, `const_negative_zero_pass`); `max`, `min` and `clamp`
  of Bools print `true` and `false`, where they printed 1 and 0 (D145, `minmax_bool_pass`); an empty segment in a
  TOON path names the empty key, so `"a..b"` no longer reads `"a.b"` (D146, `toon_empty_path_segment_pass`).
- Kept (D148): `[v; n]` makes at most 2,000,000 values and `read_lines` reads at most 2,000,000 lines.
- Engine (with the 1.21 pins), the campaign's fixes of `2026-12-16-1` that waited for the pin, now with their
  fixtures: `chr` of a surrogate is U+FFFD as a value, so `chr(55296) == "\uFFFD"` (`chr_surrogate_value_pass`);
  `int_to_hex` and `int_to_bin` pad past 64 digits (`int_to_radix_wide_pad_pass`); a cached run of a type with a
  method kept each field's own type, where an Int field read back as a Real (`cached_method_record_field_pass`);
  `const D: Real = RATE * 2;` with an Int beside a Real folds as a Real, where it was the uncoded "Mixing real and
  integer in constant expression." (`const_real_int_mixed_pass`); `1 << 3` and `6 & 3` fold in a const
  (`const_bitwise_pass`); "too many constants" is printed once per compile; and the `2026-12-16-1` engine lines
  below, with `extension_method_declared_late_pass`, `toon_encode_record_chain_pass`, `toon_parse_file_bad_fail`,
  `exit_text_arg_fail`, `read_lines_too_many_fail`, `text_slice_huge_start_pass`, `toon_len_scalar_fail` and
  `write_file_directory_hint_fail`.
- Spec: an if-expression may be the left operand of a binary operator, `if c { a } else { b } + 10` is
  `(if c { a } else { b }) + 10` (D150, `G.IfExpr.3`). Docs: the full guide's FLOW-002 line; the spec's `0x`,
  const `/`, `min`/`max` of Bools and map-element write-back; the manual's `mkdir`, `read_line`, TOON path,
  `@post` and D141 lines.
- Compile time, found by the paired replay against 1.2: a page of a model's prose, thousands of short lines, took
  minutes to refuse (44 KB, 41 s; 1.2 took under a second), and six archived attempts timed out. Since `2026-12-10-3`
  the Nim module's marks were searched to the end of the program from each line, and each error the muted forward
  pre-pass reports ran every other-language module over the whole program. The marks are searched on their line,
  and the muted pre-pass tells no other language's line, its text being thrown away. No diagnostic changes (all
  fixtures as before); the six attempts take under 0.4 s (`prose_page_quick_fail`, 28,000 lines: 0.6 s).

## 2026-12-17-2

`system_info` gets its own `--deny` class, `sys`. It was class `proc`, so
`--deny proc` refused it with a hint about `par`, and a runner that allows tasks
(`--deny net,ext`) let a program read the hardware it runs on. Now:

- `--deny sys` refuses `system_info` with `[AETH-RUNTIME-DENIED] system_info is
  denied by --deny sys in this run: reading the machine's hardware is not
  allowed.` and a hint to check `has_builtin("system", "system_info")`, which
  answers false in such a run;
- `--deny proc` no longer refuses it; `--deny all` still does;
- the benchmark harness, the idea miner and the oracle check deny
  `net,proc,sys` by default, as should any runner of code an agent or a web page
  sends. The harness drops `sys` for a binary older than this version, which
  would refuse the whole list.

Engine change: pscal-core `FX_SYS`. `examples/base/system_info` plans workers,
memory, the GPU and NUMA placement from it, and falls back when it is denied.

## 2026-12-17-1

One builtin, over pscal-core's new `SystemInfo`:

- `system_info() -> Text` and `system_info(key: Text) -> Text`: the machine's CPUs, memory, NUMA nodes and
  GPUs as `key=value` lines (`cpu.logical`, `cpu.physical`, `cpu.performance`, `cpu.efficiency`, each kind of
  core, `memory.mb`, `memory.available.mb`, each NUMA node's CPUs and memory, and each GPU's name, vendor,
  cores, memory and node), or with a key that value alone and `""` for an unknown key. For sizing work, such as one `par` worker per performance core. An effect (class `proc`; `sys` since 2026-12-17-2), so it
  belongs in `fx` (FX-001). The run-together `systeminfo` is refused with SCOPE-001 naming it (D72).
  pscal-core's `docs/pscal_vm_builtins.md` lists the keys.

## 2026-12-16-1

The front end on `1.21-dev`, over pscal-core `28b52143` and rea `d25acd75`; not a release. From the first round of the
bug-hunting campaign (`tests/campaign`, `tools/aether_campaign.py`): programs that were refused now compile, and two
silent readings now warn. No program that compiled before changes what it prints.

- A parenthesised expression takes postfixes as any primary does (spec 2.4): `("ab" + "cd")[1]`, `(xs)[0]`,
  `("abcd")[1..3]`, `(p).x`, `(mk()).x`, `(t).1` and `(if c { xs } else { ys })[0]` were SYN-001, "missing operator or
  `=` between `)` and `[`" (`paren_postfix_pass`).
- A tuple-returning method (D118) compiles in any layout: a type on one line, a body at the margin, `type V {` behind
  another declaration's `}` and a type declared in a function were TUP-001, "tuple return types are currently only
  supported on top-level functions". The pre-pass now finds a method by its braces, not its lines
  (`tuple_method_layouts_pass`).
- A tuple type annotation may wrap over lines and hold comments, `let t: (Text, // rate\n Real) = f();` (it was
  TUP-001, "not a list of types"), and the lines after it keep their numbers (`tuple_annotation_wrapped_pass`).
- A print width or precision held in a name, `println(x:w)`, is SYN-001 "a print width is a number written in the
  call" with a hint that builds the Text (it was "expected a number after ':'"); one over 65534 is SYN-001 (it was the
  uncoded `L1: Compiler error`, `code: null`) (`print_width_variable_fail`, `print_width_too_large_fail`). The
  spec's grammar said `Arg = Expr [ ":" Expr ... ]`; it says `Digits` now.
- A map literal's duplicate-key check compared the keys' text: `{10: "ten", 0x10: "sixteen"}` was NAME-001 "the key 10
  appears twice" and compiles now; one key written in two forms (`-1` twice, `0xff` and `255`) is a NAME-001
  warning (`map_key_hex_decimal_pass`, `map_key_same_value_warn_pass`).
- `[m; n]` with a map value was TYPE-001 "the same ... record in every slot"; a map is a value, so each slot is its
  own copy (`map_fill_copies_pass`).
- An array held in a map, passed to a function that writes its array parameter (D122), goes in as a copy and the
  write is lost: an ARR-001 warning with the take-out-and-put-back rewrite. `f(m["a"][1])` was the uncoded
  "Invalid expression cannot be used as a variable reference (L-Value)" (`map_element_array_param_warn_pass`).
- `/` between two Ints in a `const` keeps the Int part (`const H: Real = 10 / 4;` is 2): a TYPE-001 warning
  (`const_int_slash_warn_pass`).
- `put(a + b)` with two Text names, in a call statement or a par loop, was the uncoded "argument 1 to 'put' expects
  type UNICODESTRING but got INTEGER": the parser typed `+` of two names as an Int before the names had types
  (`text_join_argument_pass`).
- `par i in 0..3 { }` does nothing, as `par { }` does (it was the uncoded "a par loop needs at least one call");
  a nested fn called from a par loop is PAR-002 (it was `code: null`) (`par_loop_empty_pass`,
  `par_loop_nested_call_fail`).
- A compound assignment whose operands `x = x + v` would refuse (`n += "a"` on an Int, `b += 1` on a Bool) is a
  TYPE-001 warning; it ran and left a value of another type in the place (`compound_assign_type_warn_pass`).
- A const built from a const another file exports (`const Twice: Int = Side * 2;`) was SYN-001 "cannot read a
  variable"; it is folded once the module is loaded (`const_from_imported_const_pass`).
- A tuple method of an imported type was SCOPE-001 "method 'ends' is not defined on type 'Span'": TUP-001, a tuple
  does not cross `use` (`tuple_method_across_use_fail`).
- `items[i].name` in a par loop call was PAR-001 "cannot tell the type of 'name'"; `self.scale` named the internal
  `myself`; one map passed to two par branches was called an array, with a slice hint (`par_loop_element_field_pass`,
  `par_loop_self_field_fail`, `par_map_shared_fail`).
- A Text loop range bound was the uncoded "Type mismatch: Cannot assign UNICODESTRING to integer": TYPE-001
  (`range_bound_text_fail`). A Bool index, and records compared with a scalar or ordered with `<`, are TYPE-001
  warnings (`index_bool_warn_pass`, `record_compare_warn_pass`).
- A Real in an `Int[]` literal gives the binding's TYPE-001 alone, not a NARROW-001 for every element
  (`int_array_real_literal_fail`).
- Group 5 of the campaign: a const that divides by zero is SYN-001 naming the zero divisor (it was the
  engine's uncoded message beside a SYN-001 that said the const read a variable); const Int arithmetic
  past the Int range is a TYPE-001 warning (it wraps, where a `let` stops); a `for` variable that reuses a
  name is a NAME-001 warning (`loop` is an error); `not` as a parameter or `let` name is a SYN-001 warning;
  a type or field name of 255 characters or more is a SYN-001 warning; the bare `.length` on a record
  field (`b.items.length`) works, as `.len` did; a PREC-001 inside a `@pre` names its line (it named line
  1), and `println(not a == 1)` prints it once.
- Engine (with the next pin): `s[a..]` with a start near the Int maximum gives `""` (it stopped with a
  negative bound); `1 << 3`, `6 & 3` and the other bitwise operators fold in a const; `toon_len` of a
  single value is AETH-RUNTIME-LEN; `toon_at` and `toon_has_at` with a bad index name themselves; an unknown
  task target "cannot run as a task".
- Docs: the recursion limit counts `main` (full guide); stacked contract lines fail as one `&&` condition,
  a script that calls `main();` exits 0, and the run-time error codes (manual); identifiers are ASCII and a
  leading byte-order mark is skipped (spec).
- Group 6 of the campaign: `xs[1..2] = ys + [9]` and other slice writes whose value is a chain of array `+`
  compile (they were TYPE-001 "array `+` makes a new array only as the whole value ...")
  (`slice_assign_array_plus_pass`); `@pre k in m`, `@pre k not in m` and `@post result in m` are contracts (they
  were ANN-001 "unexpected 'in' after the @pre expression `k`"; `(k in m)` worked) (`contract_in_map_fail`);
  `let (p, q) = cs[1].pair();`, `m["a"].pair()`, `o.c.pair()` and `mk().pair()` destructure a tuple method (they
  were TUP-001 "not a known tuple-return function") (`tuple_method_receiver_destructure_pass`). A par loop whose
  body writes a global is a PAR-001 warning, as a `par { }` block's is an error: its workers lost updates
  (`par_loop_global_write_warn_pass`). `for x in [3, 4]` is told about `for x in [...]`, not `loop`
  (`for_array_literal_fail`).
- Engine (with the next pin): `read_lines` of a file over 2,000,000 lines stops with AETH-RUNTIME-TOO-LARGE (it had
  no code); an extension method (`fn f(self: T, ...)`) called above its definition compiles (it was the uncoded
  "Function 'c.t.f' expects 0 arguments, got 2.", rea).
- Docs: `[v; n]` makes at most 2,000,000 values and `read_lines` reads at most 2,000,000 lines, past which
  `try_read_lines` gives `([], false)`; `Type(x: 3, y: 4)` is read only as a typed `let`'s whole value (full
  guide).
- `toon_encode` of a TOON handle is a TOON-001 warning: it wrote the handle's number
  (`toon_encode_handle_warn_pass`). A wrong argument count on `atan2`, `arctan`, `arcsin`, `arccos`, `cotan`,
  `sinh`, `cosh`, `tanh`, `odd`, `factorial` and `fibonacci` is a BUILT-002 warning (`math_arity_warn_pass`).
- Engine (with the next pin): `exit("3")` and `halt(1.5)` printed the run-time error and exited 0; they end with
  status 1. `toon_parse_file` of a file that is not JSON stops with AETH-RUNTIME-TOON-PARSE (it had no code).
  `toon_encode` stopped on a chain of 22 records: its guard counts JSON levels now, up to 256. A failed
  `write_file` gets a hint that fits the cause (it always said to create the directory).
- Docs: `sqr` of an Int is an Int; `pow` of two Ints ignores a precision; `clamp` with `lo > hi`; an inferred
  `let` from `abs` and `clamp`; `a / 2 * 2` up to 2^53; `real_to_text` is the shortest form (spec); the exit
  status is kept modulo 256 (manual); `toon_encode`'s depth limit.
- `ret;` in a tuple function is FLOW-002, as in any non-Void function (it was TUP-001) (`tuple_ret_empty_fail`).
- With CRLF line endings, `@pure` was ANN-001 "does not take arguments" and `@cost 5` "invalid trailing syntax": the
  `\r` before the line's end read as an argument (`crlf_annotations_pass`).
- An element's character of a `String[]`, `names[0][0] = "A"`, is written as a `Text[]`'s is (it was ARR-002,
  "indexed twice"; `String` is `Text`'s alias) (`string_alias_index_write_pass`).
- Warnings (SYN-001, FLOW-002): `0x` with no hex digit reads as 0, and a value after `ret` in a `-> Void` function is
  dropped. Each still compiles and runs as before; refusing them would need a decision row under D75
  (`hex_prefix_no_digits_warn_pass`, `void_ret_value_warn_pass`).
- Docs: `\'` and octal escapes (`"\100"` is `@`, D92) are in the escape lists of the spec, the full guide and the
  manual, which said an unknown escape keeps its backslash; `format_float` stops at 18 decimals; `parse_bool`
  ignores case and leading spaces.
- `(e).round_to(2)` is now SCOPE-001 "Real has no method 'round_to'", the method error of any Real, with the hint
  `round_to(real(total) / 3.0, ...)` (it was SYN-001 at the `.`; `method_on_value_fail`).
- Diagnostics: a typed `let mut` (`let mut n: Int = 0;`, accepted Aether) no longer makes a program "Rust", so its own
  error keeps its own hint (an ARR-002 drew "this is Rust ... Aether has no `mut`"); `1__000` and `1000_` are told
  where a `_` goes, and `2.5e` that an exponent needs digits, where both were "a number has no letter at its end"
  (`rust_hint_not_on_typed_let_mut_fail`, `digit_separator_twice_fail`, `exponent_no_digits_fail`).
- Docs: the spec says how a Real literal out of range reads (`L.lit.14`) and that `println` of a map quotes an Int key
  too; the full guide says the same of maps, that a slice whose target or bounds hold a call writes a copy, and the
  FLOW-002 warning.


## 2026-12-12-1

The front end on `1.21-dev`, over pscal-core `49e5fbb` and rea `b28bf96`; the language for Aether 1.2.1, bundled with PSCAL build
35. Four builtins, from the Free Pascal parity work, under Aether's own names (the owner's decision of 2026-12-12; the
Pascal routines behind the same jobs stay Pascal's, and an Aether program's own function keeps any of their names):

- `monotonic_ms() -> Int`: milliseconds on a monotonic clock, for timing; `clock_ms()` is wall-clock time and can
  step. An effect of class `clock`, so it belongs in `fx` (FX-001) and `--deny clock` refuses it.
- `int_to_hex(n, digits) -> Text` and `int_to_bin(n, digits) -> Text`: `n` in base 16 (upper case) or 2, zero-padded
  to at least `digits` (which may be left out) and never cut short; a negative `n` shows its 64-bit two's complement.
- `bit_count(n) -> Int`: the 1 bits of `n`.

SCOPE-001 for `gettickcount64`, `gettickcount`, `hexstr`, `binstr`, `popcnt`, `popcount`, `hex`, `to_hex`, `to_bin`
and `monotonic` now hints at the new names. Fixtures: `int_to_hex_bin_bit_count_pass`, `monotonic_ms_pass`,
`monotonic_ms_outside_fx_fail`, `fpc_pascal_names_own_fn_pass`, `fpc_pascal_names_undeclared_fail`.

## 2026-12-11-34

The front end on `1.21-dev`, over pscal-core `15a8856` and rea `1732e67` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1484, the second task of the Python series:
a 40-line loan report whose hint told 9 items and left 19 lines as Python. Round 1484's first hint, applied line for
line, now makes a program that prints the task's output (`py_loans_whole_fail`; `py_init_class_fail`,
`py_most_common_join_fail`, `py_split_unpack_list_print_fail`).

- A class with `def __init__(self, name):` whose lines set fields, `self.name = name` and `self.loans = []` (or
  `self.loans: list[int] = []`), is a `type` with those fields, a list's with its default, `loans: Int[] = [];`; the
  `__init__` line is left out and each line under it is told as its field. A field's type comes from the parameter's
  hint, the literal or the calls, and `Member(name)` is `new Member { name: name }`, an argument for each field set from
  a parameter, by position or by keyword.
- `return sum(max(0, d - 14) * 0.25 for d in self.loans)` is the generator's loop before the `ret`.
- `name, book, days = parts[0], parts[1], int(parts[2])`, three names or more, declares each in turn;
  `name, book, days = row.split(",")` in a program sure to be Python names the list first,
  `let fields: Text[] = split(row, ",");`, then each name an item of it. In an Aether program the parser's own hint for
  such a line stays.
- `books.most_common(2)` of a `Counter` is a list of records sorted by count, most first and ties in the order the keys
  came: a loop that fills `pairs` from `keys(books)`, then `sorted_by_desc(pairs, "n")[0..min_of([2, length(pairs)])]`,
  with `type Pair { key: Text; n: Int; }` at the top level once. `for b, n in top:` and a generator over `b, n` read each
  record's two fields; a generator over `k, v in m.items()` reads each key and its value.
- `", ".join(f"{b}={n}" for b, n in top)` is the texts gathered in a loop before the line, then `join(parts, ", ")`; a
  `print` or an assignment may now have such a loop before it.
- A list of numbers in an f-string or a `print`, `f"errors on lines {errors}"`, is shown as Python shows it,
  `"[" + join(errorsTexts, ", ") + "]"`, its texts gathered first.
- `enumerate(ranked, 1)` and `enumerate(xs, start=1)` over a list of records, and `list(m.values())`, are told.
- A name that a line only writes in a text or as a keyword argument is still free for a told loop's variable:
  `f"{b}={n}"` and `enumerate(xs, start=1)` assign nothing.

## 2026-12-11-33

The front end on `1.21-dev`, over pscal-core `15a8856` and rea `1732e67` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1482, the first task of the Python series:
a 56-line grade report whose hint told 14 items, two of them wrongly, and left 14 lines as Python. Round 1482's first
hint, applied line for line, now makes a program that prints the task's output (`py_grades_whole_fail`;
`py_class_or_none_fail`, `py_dict_comp_keyed_loop_fail`).

- A function whose returns are `return None` and `return Result(...)` of one class gives the class's value and a
  `Bool`: `fn parse(line: Text) -> (Result, Bool) {`, its `return None` is `ret (new Result { }, false);` and its
  other returns are `ret (x, true);`; where it is called, `r = parse(line)` with `if r is None:` is
  `let (r, ok) = parse(line);` with `if !ok {`. Before, the function was told `-> Result` and the call
  `let r: Result = parse(line);`, which Aether refuses.
- `by_student[r.student].append(r)` on a `defaultdict(list)` whose items are a class's values is a map of lists of
  that class, `Map[Text, Result[]]`.
- A dict comprehension over a map of lists, `{name: sum(r.score for r in rs) / len(rs) for name, rs in m.items()}`,
  is a loop over the map's keys with the list named, its value's own loop, the `sum`, inside it. A dict
  comprehension's type is now learned, so the lines that read the map are told: rounds 1231 to 1241's hints each
  tell two more lines.
- `for name in sorted(averages, key=lambda n: (-averages[n], n)):` is the list sorted first, as
  `names = sorted(...)` is told (a keyed list sorted with `sorted_by`, with `type Keyed { ... }` at the top level),
  then `loop name in names {`; the keyed list's loop may take the loop's own name, `lambda n` under `for n`.
- `sorted({r.subject for rs in m.values() for r in rs})`, a comprehension with two `for`s, is a loop in a loop,
  `m.values()` of a map read as each key's value.
- A name that a block declared, `r = parse(line)` in a loop, may be a later loop's variable once the block has ended,
  as it may in Aether.

## 2026-12-11-32

The front end on `1.21-dev`, over pscal-core `15a8856` and rea `1732e67` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1480, the second task of the Go series: a
104-line parking report whose hint told 43 items and left 9 lines as Go. Round 1480's first hint, applied line for line,
now makes a program that prints the task's output (`go_parking_whole_fail`; `go_in_out_names_fail`).

- Go's `in` and `out` are names, and Aether's too: `stays = append(stays, Stay{Plate: strings.ToUpper(f[0]), Mins: out
  - in})` is `stays = stays + [new Stay { Plate: upper(f[0]), Mins: out - in }];`. Before, `in` in an expression left
  the line untold.
- `for _, t := range totals` over a map is a loop over its values, `loop t in values(totals) {`, not over keys named
  `_`.
- A hint tells up to 60 lines of a program, and 62 items with the deletions, where it told 44 and 46: a long Go program
  of round 1382, whose hint left 2 lines as Go, is now told whole. The told text stays within 8,000 characters.

## 2026-12-11-31

The front end on `1.21-dev`, over pscal-core `15a8856` and rea `1732e67` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1478, the first task of the Go series: an
82-line score report whose hint told 37 items and left 4 lines as Go. Round 1478's first hint, applied line for line,
now makes a program that prints the task's output (`go_scores_whole_fail`; `go_error_text_result_fail`,
`go_sort_slice_map_value_fail`).

- A Go function that gives `(T, error)`, where a line reads the error as text (`fmt.Sprintf("line %d: %v", n, err)`,
  `err.Error()`), is Rust's `Result<T, String>` and in Aether `-> (T, Text)`, the text `""` when there is no error:
  `return Score{}, errors.New("wrong field count")` is `ret (new Score { }, "wrong field count");`, `fmt.Errorf(...)` the
  text `Sprintf` would make, and `return s, nil` `ret (s, "");`. Its caller's `s, err := parseScore(line)` is `let (s,
  sErr) = parseScore(line);`, `err != nil` is `sErr != ""`, and `err` itself `sErr`. Where no line reads the text, the
  function still gives `(T, Bool)`.
- `sort.Slice(players, func(a, b int) bool { if totals[players[a]] != totals[players[b]] { return totals[players[a]] >
  totals[players[b]] }; return players[a] < players[b] })` sorts rows of a type that holds each item and the map's value
  for it, `type PlayerRow { player: Text; total: Int; }`, and then takes the items in their order. Rust's
  `players.sort_by(|a, b| totals[b].cmp(&totals[a]).then(a.cmp(b)))` is told the same way.
- `_, err2 := parseItem(...)` of such a function is `let (err2Value, err2) = parseItem(...);`: `_` is an ordinary name in
  Aether, so two of them in one scope would clash.
- A Go map literal with entries, `map[string]int{"kim": 3, "al": 5}`, is Aether's `{"kim": 3, "al": 5}`, and Rust's
  `HashMap::from([("kim", 3), ("al", 5)])` the same. Before, only an empty one was told, and the map's `range` loop was
  then read as a list's.

## 2026-12-11-30

The front end on `1.21-dev`, over pscal-core `15a8856`, to which `a3b2cd5` moved the pin for the Pascal front end, and
rea `1732e67` as before; not a release. No program changes what it compiles to or how it runs; hints only. From a model
tester's round 1476, the second task of the Rust series: a 77-line stock report whose hint told 15 items and left 15
lines as Rust. Round 1476's first hint, applied line for line, now makes a program that prints the task's output
(`rust_stock_whole_fail`; `rust_display_impl_fail`, `rust_entry_slot_values_fail`, `rust_option_split_next_fail`).

- `impl fmt::Display for Move` with `fn fmt(&self, f: &mut fmt::Formatter) -> fmt::Result` is a function that gives
  the value's text, `fn moveText(move: Move) -> Text`, and its `write!(f, "{}{} {}", ...)` is `ret` of the text
  `format!` would make. `m.to_string()`, and `{}` of such a value in `println!` or `format!`, is `moveText(m)`.
- `let (head, rest) = line.split_at(1);` is the text's two slices, `line[0..1]` and `line[1..length(line)]`.
- A `match` that sets a name may leave in an arm: `_ => return None,` is `else { ret (new Move { }, false); }`.
- `let mut parts = rest.split_whitespace();` read by `parts.next()?` in an `Option` function is a list of the words and
  an index, `partsAt`: each `parts.next()?` first gives the function's `None` when no word is left, then takes the
  next, `parts[partsAt - 1]`. A `u32` named by the turbofish, `.parse::<u32>().ok()?`, refuses a value below 0.
- `let line = line.trim();` on a parameter is Rust's shadowing: `line = trim(line);` when the type stays.
- `let entry = stock.entry(k).or_insert(0);` is `if !has(stock, k) { stock[k] = 0; }`, and `*entry += x`, `*entry -=
  x` and `*entry < x` then read and set `stock[k]`.
- A `BTreeMap`'s `values()` are its values in its keys' order, so `stock.values().sum()` and
  `stock.values().filter(|&&q| q > 0).count()` are told over `sorted(keys(stock))`; a closure's `|&&q|` is `q`.

## 2026-12-11-29

The front end on `1.21-dev`, over pscal-core `eb3f71b` and rea `1732e67` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1474, the first task of the Rust series: a
77-line parcels report whose hint told 15 items and left 22 lines as Rust. Round 1474's first hint, applied line for
line, now makes a program that prints the task's output (`rust_parcels_whole_fail`; `rust_result_parse_fail`,
`rust_sort_method_take_fail`).

- A function `-> Result<Parcel, String>` gives a pair, `-> (Parcel, Text)`: the value and the error's text, `""` when
  it is `Ok`. `return Err(format!("bad line: {}", line));` is `ret (new Parcel { }, "bad line: " + line);`, and
  `Ok(Parcel { ... })` as its value is `ret (new Parcel { ... }, "");`.
- `let w: f64 = s.parse().map_err(|_| format!(...))?;` in such a function is `let (w, wOk) = try_parse_real(s); if !wOk
  { ret (new Parcel { }, ...); }`. A `map_err` that reads Rust's own error (`|e| e.to_string()`) is not told.
- `match parse(line) { Ok(p) => ..., Err(e) => ... }` is `let (p, pErr) = parse(line); if pErr == "" { ... } else { ...
  }`, `e` being `pErr`.
- `let mut parcels = Vec::new();` with no type takes the type of what a later `parcels.push(x)` in the function adds: a
  struct literal's type, `Text` for `format!(...)` or `.to_string()`, the value an `Ok(p)` arm binds and the text an
  `Err(e)` arm binds, or a name already typed. Otherwise it is not told.
- `sort_by` on a method's value, `b.cost().partial_cmp(&a.cost()).unwrap().then(a.id.cmp(&b.id))`, sorts rows of a type
  that holds the item and its keys, `type ParcelRow { parcel: Parcel; cost: Real; id: Text; }`, and then takes the items
  in their order.
- `.iter().take(2)` and `.skip(n)` are slices of the list, as C#'s `Take` and Java's `limit` are.

## 2026-12-11-28

The front end on `1.21-dev`, over pscal-core `eb3f71b` and rea `1732e67` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1472, the second task of the Java series: a
58-line orders report whose hint told 22 items and left 4 lines as Java. Round 1472's first hint, applied line for line,
now makes a program that prints the task's output (`java_orders_whole_fail`; `java_enum_map_fail`,
`java_format_newline_builder_fail`).

- `new EnumMap<>(Size.class)` is an empty map whose keys are the enum's cases, texts: `let sizes: Map[Text, Int] = {};`.
  A loop over its entries, keys or values is not told, as Java walks an `EnumMap` in its enum's order and no told loop
  keeps it; nor is a `for (Map.Entry<K, V> e : m.entrySet())` whose key type is not `String`.
- A format that ends with `%n`, `String.format("%-4s%7.2f  %s%n", ...)` or `"...%n".formatted(...)`, is the text and a
  line break, `... + "\n"`, so `sb.append(String.format(...))` adds a line to the builder's text.

## 2026-12-11-27

The front end on `1.21-dev`, over pscal-core `eb3f71b` and rea `1732e67` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1470, the first task of the Java series: a
60-line bank transactions report whose hint told 23 items and left 8 lines as Java. Round 1470's first hint, applied
line for line, now makes a program that prints the task's output (`java_bank_whole_fail`;
`java_array_counts_repeat_fail`, `java_list_print_formatted_fail`, `java_stream_max_limit_fail`).

- `new int[2]` is a list of zeros, `[0, 0]`, and `new int[n]` the zeros a loop puts in the name the line declares:
  `let marks: Int[] = []; loop i in 0..n { marks = marks + [0]; }`.
- Java prints a list, and `Arrays.toString(xs)`, as `[b, a]`, which Aether's `println` does not do: `"xs: " + xs` is
  `"[" + join(xs, ", ") + "]"`, a list of numbers made texts first. Before, the told line printed the list itself,
  which Aether refuses (TYPE-001).
- `"-".repeat(14)` is `repeat("-", 14)`, and `"%.1f".formatted(x)` is `String.format("%.1f", x)`.
- A `TreeMap`'s `values()` are its values in its keys' order, each key's value over `sorted(keys(m))`, so
  `Collections.max(balance.values())` is `max_of` of that list.
- `stream().max(Comparator.comparingDouble(Tx::amount))` (or `min`) is the first item with the most, there when the
  list has items: `.ifPresent(t -> ...)` is `if length(done) > 0 { let t: Tx = sorted_by_desc(done, "amount")[0]; ...
  }`. `xs.forEach(x -> ...)` is a loop over the list.
- `.limit(n)` and `.skip(n)` are slices of the list, and a sorted list is named once before it is cut, not sorted
  twice: `let topAll: Tx[] = sorted_by_desc(done, "amount");` and `topAll[0..min_of([3, length(topAll)])]`. C#'s
  `.Take(n)` and `.Skip(n)` after an `OrderBy` are told the same way.

## 2026-12-11-26

The front end on `1.21-dev`, over pscal-core `eb3f71b` and rea `1732e67` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1468, the second task of the C# series: a
63-line sensor readings report whose hint told 12 items and left 16 lines as C#. Round 1468's first hint, applied line
for line, now makes a program that prints the task's output (`cs_readings_whole_fail`; `cs_tuple_method_round_fail`,
`cs_first_or_default_null_fail`, `cs_order_by_computed_fail`).

- A method that gives a tuple, `static (double Min, double Max) Range(List<double> xs)`, is `fn Range(xs: Real[]) ->
  (Real, Real) {`, the parts' names dropped; `return (xs.Min(), xs.Max());` is `ret (min_of(xs), max_of(xs));`, and
  `var (lo, hi) = Range(r.Values);` is `let (lo, hi) = Range(r.Values);`.
- `Math.Round(x)` rounds a half to even, as `format_float` does and `round` does not (`round(2.5)` is 3, C#'s 2): it is
  `parse_float(format_float(x, 0))`, and `(int)Math.Round(x)` is `parse_int(format_float(x, 0))`.
- `line.IndexOf(':')` is `index_of(line, ":")`, `-1` when it is not there; `s.PadRight(4)` is `s + repeat(" ", 4 -
  length(s))` and `s.PadLeft(3, '0')` `repeat("0", 3 - length(s)) + s`, none added to a longer text; and
  `Split(';', StringSplitOptions.RemoveEmptyEntries)` keeps only the parts that are not empty.
- `FirstOrDefault(pred)` of a list of records gives a value and a `Bool` that says it is there: `let hasHot: Bool =
  length(hotItems) > 0; let hot: Reading = new Reading { }; if hasHot { hot = hotItems[0]; }`. Its `hot != null ? a :
  b` is `if hasHot { a } else { b }`, and `if (huge == null) x; else y;` reads `huge` as there in the `else`. Of
  numbers, `FirstOrDefault` gives 0 when none passes.
- `OrderByDescending(r => r.Mean)` on a computed property sorts rows of a type that holds the item and its key, `type
  ReadingRow { reading: Reading; mean: Real; }`, and then takes the items in their order.

## 2026-12-11-25

The front end on `1.21-dev`, over pscal-core `eb3f71b` and rea `1732e67` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1466, the first task of the C# series: a
69-line library loans report whose hint told 12 items and left 13 lines as C#. Round 1466's first hint, applied line
for line, now makes a program that prints the task's output (`cs_loans_whole_fail`; `cs_class_const_fail`,
`cs_interp_width_fail`, `cs_distinct_try_get_list_fail`).

- A class's `public const int Limit = 14;` is the program's `let Limit: Int = 14;`, told before the class's `type`, and
  `Loan.Limit` (or `Limit` in a computed property) is `Limit`.
- An interpolation hole with a width, `{member,-5}` or `{fee,6:F2}`, is the text with spaces after it (a negative
  width) or before it, up to the width: `member + repeat(" ", 5 - length(member))`, `repeat(" ", 6 -
  length(format_float(fee, 2))) + format_float(fee, 2)`. A longer text is not cut, as in C#.
- `.Distinct()` is `unique(...)`, which keeps each item's first place: `loans.Where(...).Select(l => l.Book).Distinct()
  .OrderBy(b => b)` is the books' list and then `sorted(unique(...))`.
- A list C# shares with a map's entry, `if (!m.TryGetValue(k, out var list)) { list = new List<T>(); m[k] = list; }`
  then `list.Add(x);`, is written back after each change: `list = list + [x]; m[k] = list;`. Before, the told program
  added to its own copy and left the map's lists empty.

## 2026-12-11-24

The front end on `1.21-dev`, over pscal-core `eb3f71b` and rea `1732e67` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1464, the second task of the Swift series:
a 71-line grades report whose hint told 14 items and left 18 lines as Swift. Round 1464's first hint, applied line for
line, now makes a program that prints the task's output (`swift_grades_whole_fail`; `swift_extension_switch_fail`,
`swift_set_split_once_fail`, `swift_all_first_where_fail`).

- `extension Student {` over a computed property, `var letter: String {` and its block, is a function of the record:
  `fn letter(student: Student) -> Text {`, the record's fields and computed properties read through its parameter
  (`average` is `average(student)`); the `extension` line and its closing `}` are deleted. The struct read again later
  keeps the extension's properties, so `s.letter` is `letter(s)`.
- A `switch` whose subject is a call, `switch Int(average) {`, works it out once before the tests: `let value: Int =
  int(average(student)); if value >= 90 && value <= 100 { ... }`.
- `Set<String>()` (and a `Set<T>` type) is a list that holds each item once: `seen.contains(x)` is `contains(seen, x)`
  and `seen.insert(x)` adds it when it is not there.
- `line.split(separator: ":", maxSplits: 1, omittingEmptySubsequences: false)` is the line before the first `:` and
  after it, or the whole line: `let at: Int = index_of(line, ":"); let pieces: Text[] = if at < 0 { [line] } else {
  [line[0..at], line[at + 1..length(line)]] };`.
- `String(repeating: "*", count: n)` is `repeat("*", n)`.
- `xs.allSatisfy { ... }` is `(all x in xs: ...)` and `xs.contains { ... }` (or `contains(where:)`) is `(any x in xs:
  ...)`; `xs.first(where: { ... })` is the loop Swift runs, to the first item that passes, with a `Bool` that says one
  did: `if let low = students.first(where: { $0.average < 60 }) {` is `let low: Student = new Student { }; let lowFound:
  Bool = false; loop student in students { if average(student) < 60.0 { low = student; lowFound = true; break; } } if
  lowFound {`.
- `for x in xs where c {` is the loop with `if !c { continue; }` first in it, `c` negated as a `guard` is; a negated
  call is `!has(counts, letter)`, without parentheses around it.

## 2026-12-11-23

The front end on `1.21-dev`, over pscal-core `eb3f71b` (pinned in `e25b2cf`: a string literal holding NUL keeps its
length, for Pascal's `#0`) and rea `1732e67`; not a release. No program changes what it compiles to or how it runs;
hints only. From a model tester's round 1462, the first task of a new Swift series:
a 54-line print-jobs report whose hint told 7 items and left 17 lines as Swift. Round 1462's first hint, applied line
for line, now makes a program that prints the task's output (`swift_print_jobs_whole_fail`; `swift_fn_by_name_fail`,
`swift_raw_value_padding_fail`, `swift_enum_first_span_fail`).

- A function passed by name is the closure that calls it: `lines.compactMap(parseJob)` is `let jobs: Job[] = []; loop
  line in lines { let (job, jobOk) = parseJob(line); if jobOk { jobs = jobs + [job]; } }`, and `.map(String.init)` on
  texts is the texts (on whole numbers `int_to_text`). Only `map`, `filter` and `compactMap` take one.
- `Kind(rawValue: s)` of an `enum` with text cases is `s`, there when it is one of the cases' texts: `guard let kind =
  Kind(rawValue: parts[2]) else { return nil }` is `if !(parts[2] == "bw" || parts[2] == "color") { ret (...); } let
  kind: Text = parts[2];`.
- `s.padding(toLength: 5, withPad: " ", startingAt: 0)` is `s[0..5] + repeat(" ", 5 - length(s))`: cut to five, or
  spaces after it to five.
- `xs.reduce(0) { $0 + $1.pages }` (and `{ acc, x in acc + ... }`, `reduce(0.0)`) is a total kept by a loop before the
  line: `let total: Int = 0; loop job in xs { total += job.pages; }`.
- A hint that starts by deleting a statement over several lines, such as an `enum` first in the program, names them
  all (`delete lines 1 to 4`), where it named only the first.
- A later deletion over several lines says so: `Delete lines 4 to 7`, where it said `Delete line 4 to 7`.
- In a `guard let`, a test that is already in parentheses is negated once: `!(a || b)`, where it was `!((a || b))`.

## 2026-12-11-22

The front end on `1.21-dev`, over pscal-core `269c521` and rea `1732e67` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1460, the second task of the Ruby series:
a 41-line stock report whose hint told 12 items and left 23 lines as Ruby. Round 1460's first hint, applied line for
line, now makes a program that prints the task's output (`rb_stock_commands_whole_fail`; `rb_case_when_fail`,
`rb_case_value_untold_fail`).

- `case verb` over `when "add"` lines is an `if` chain: the `case` line is deleted, each `when` is `if verb == "add" {`
  or `} else if ... {` (`when 0, 1` is `n % 4 == 0 || n % 4 == 1`), `else` is `} else {` and `end` is `}`. A `when
  ... then` line, a subject that may do something each time it is worked out (`case gets.chomp`, `case xs.sample`),
  a `when` value of another type than the subject, and a `case` that is a def's value stay Ruby.
- `"-" * 16` is `repeat("-", 16)`.
- `n.zero?`, `n.positive?` and `n.negative?` are `n == 0`, `n > 0` and `n < 0`; of a whole number `n.even?` and
  `n.odd?` are `n % 2 == 0` and `n % 2 != 0`.
- `xs.each_with_index do |x, i|` (or `{ |x, i| ... }` on one line) is `loop i in 0..length(xs) { let x: T = xs[i];`.
- `top = stock.sort_by { |item, n| [-n, item] }.first(2)` at the top level is the hash's entries as rows of a record
  type of their own, sorted by the block's keys and cut to two: `type StockRow { item: Text; n: Int; } ... let top:
  StockRow[] = sorted_by_desc(sorted_by(stockRows, "item"), "n"); top = top[0..min_of([2, length(top)])];`, when
  `top` is then only looped over or counted. `top.each_with_index { |(item, n), i| ... }` is `loop i in
  0..length(top) { let item: Text = top[i].item; let n: Int = top[i].n;`, and `top.each do |item, n|` a loop over the
  rows.
- `rb_stock_partial_fail` now expects its `parse_move` told, whose parameter's type the reader learns from the call
  inside the `each_with_index` loop, and its `case ... when ... then` left as Ruby.

## 2026-12-11-21

The front end on `1.21-dev`, over pscal-core `269c521` and rea `1732e67` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1458, the first task of a Ruby series: a
50-line bookings report whose hint told 14 items and left 23 lines as Ruby. Round 1458's first hint, applied line for
line, now makes a program that prints the task's output (`rb_bookings_whole_fail`; `rb_split_nil_guard_fail`,
`rb_format_width_fail`, `rb_hash_max_by_key_fail`).

- `room, span = line.split(" ")` with `return nil if room.nil? || span.nil?` after it (or `next if ...`) is one line
  that checks the pieces' number: `if length(words) < 2 { ret (...); } let room: Text = words[0]; let span: Text =
  words[1];`, the check's own line deleted. `a, b = parts` with the same check after it is told the same way, over
  `parts` itself.
- `line.split(" ")` and `line.split` are the pieces between spaces that are not empty, kept before the line: `let
  words: Text[] = []; loop x in split(line, " ") { if x != "" { words = words + [x]; } }`, since Ruby splits at runs
  of spaces.
- `Integer(s, 10, exception: false)` is `let (n, nOk) = try_parse_int(s);`, as without the base.
- `format("%02d:%02d", h, m)`, `printf("%-8s %4d\n", ...)` and any format with a width or a flag are Aether's own
  `format(...)`, each value of its conversion's type (`%d` an Int, `%s` a Text or an Int as text, `%f` a number as a
  Real); Ruby's Int `/` in them is `div`.
- `name.ljust(6)` is `name + repeat(" ", 6 - length(name))`, and `rjust` the spaces first.
- `list.each_cons(2) do |x, y|` is `loop i in 1..length(list) { let x: Booking = list[i - 1]; let y: Booking =
  list[i];`.
- `busiest = by_room.max_by { |room, list| [list.size, room] }`, read only as `busiest[0]` and `busiest[1]`, and `a, b =
  h.min_by { ... }`, with any key worked out from the value that Aether orders, are a loop over the keys that keeps
  the best (`let busiest: Text = ""; let most: Int = 0; let first: Bool = true; loop room in sorted(keys(by_room)) {
  ... }`); `busiest[0]` is `busiest` and `busiest[1]` `by_room[busiest]`.
- `rb_left_ruby_fail` now expects the guarded destructuring and `printf("%5.1f\n", 2.5)` told.

## 2026-12-11-20

The front end on `1.21-dev`, over pscal-core `269c521` and rea `1732e67` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1456, the second task of the C++ series.

- `for (char c : w) {` is `loop c in w {`, each character a one-character Text, and on it
  `std::isalpha(static_cast<unsigned char>(c))` is `is_alpha(c)` (`isdigit`, `isspace`, `isalnum`, `isupper` and
  `islower` likewise), `std::tolower(...)` `lower(c)` and `std::toupper(...)` `upper(c)`, with or without the cast.
- `++freq[c];` makes the entry first, as `freq[c]++;` does: `freq[c] = get(freq, c, 0) + 1;`. It was told
  `freq[c] += 1;`, which stops the program at a word not yet counted.
- `std::min<size_t>(3, top.size())` is `min_of([3, length(top)])`, and `for (size_t i = 0; i < shown; ++i) {` is
  `loop i in 0..shown {`.
- `std::count_if(v.begin(), v.end(), [](const auto& p) { return p.second == 1; })` is the items it holds for,
  counted: `let onceItems: Row[] = []; loop row in top { if row.second == 1 { onceItems = onceItems + [row]; } } let
  once: Int = length(onceItems);`.

## 2026-12-11-19

The front end on `1.21-dev`, over pscal-core `269c521` and rea `1732e67` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1454, the first task of a C++ series.

- `std::istringstream in(line.substr(eq + 1));` with `std::string tok;` and `while (in >> tok) {` below is a loop over
  the text's words: `loop tok in split(line[eq + 1..length(line)], " ") { if tok == "" { continue; }`, the stream and
  the name deleted, since `>>` passes over spaces and the loop declares its own name. A `>>` into a number is not
  told.
- In a C++ or Java `try`, `vs.push_back(std::stod(tok));` (Java's `vs.add(Double.parseDouble(tok));`) is a checked
  parse whose number is added: `let (tokValue, tokOk) = try_parse_real(tok); if tokOk { vs = vs + [tokValue]; } else
  { ... }`.
- `*std::min_element(v.begin(), v.end())` of a list of numbers is `min_of(v)`, `*std::max_element` `max_of(v)`, and
  `std::accumulate(v.begin(), v.end(), 0.0)` `sum(v)`; with a start of `0` over Reals, which C++ sums as Ints, it is
  not told.
- `values[name].push_back(v);` makes the list first, as C++'s `[]` does: `if !has(values, name) { values[name] = []; }
  values[name] = values[name] + [v];`.
- `std::left << std::setw(4) << s.name` and `std::right << std::setw(2) << s.n` in a `cout` chain pad the value, after
  and before it, and a chain over two lines is told whole, on its first.

## 2026-12-11-18

The front end on `1.21-dev`, over pscal-core `269c521` and rea `1732e67` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1452, the second task of the C series.

- `int count[NLEVELS] = {0};` is every one 0, `let count: Int[] = [0; NLEVELS];`; it was told as `[0]`, a list of
  one. A shorter list than its size, `{7}` or `{1, 2}` of five, which C fills with zeros, is no longer told.
- `char last[NLEVELS][6];` is a list of texts, `let last: Text[] = [""; NLEVELS];`.
- `snprintf(last[k], sizeof(last[k]), "%02d:%02d", h, m);` is `last[k] = format("%02d:%02d", h, m);`, and `"%s"`
  of one text the text itself.
- `if (sscanf(log[i], "%d:%d %15s", &h, &m, lv) != 3 || ...) {` works out its count first, from the words of the
  text and each piece parsed in turn: `let scanWords: Text[] = []; loop scanWord in split(trim(log[i]), " ") { ... }
  let scanned: Int = 0; if length(scanWords) > 0 { let scanPart1: Text[] = split(scanWords[0], ":"); let (hRead,
  hOk) = try_parse_int(scanPart1[0]); if hOk { h = hRead; scanned = 1; ... } } if scanned != 3 || ... {`. A format
  is words apart by spaces, each one conversion, `%d`, `%lf` or `%s`, or several joined by one character.

## 2026-12-11-17

The front end on `1.21-dev`, over pscal-core `269c521` and rea `1732e67` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1450, the first task of a C series.

- A `qsort` comparator that works out its key, `const Runner *x = (const Runner *)a;` with `double ax = x->total /
  x->laps, ay = ...;`, `if (ax < ay) return -1;` and `if (ax > ay) return 1;`, then `return strcmp(x->name,
  y->name);`, is told as the records with their keys, sorted, then the records in that order: `type RunnerKey {
  average: Real; name: Text; runner: Runner; } let rsKeys: RunnerKey[] = []; loop x in rs { rsKeys = rsKeys + [new
  RunnerKey { average: x.total / real(x.laps), name: x.name, runner: x }]; } rs = []; loop rsKey in
  sorted_by(sorted_by(rsKeys, "name"), "average") { rs = rs + [rsKey.runner]; }`. The key is named for the
  comparator, `byAverage` an `average`. Before, only its last `strcmp` was read and the sort was told as
  `sorted_by(rs, "name")`, a wrong order.
- `if (x->wins > y->wins) return -1;` of the comparator's two sides is a key of a field, the largest first.
- A comparator with a `return` none of these reads is no longer told as a sort.
- `char *colon = strchr(buf, ':');` is a place in the text, `let colon: Int = index_of(buf, ":");`; `colon == NULL`
  is `colon < 0` and `colon[1] == '\0'` is `colon + 1 >= length(buf)`. `*colon = '\0';` cuts the text there: `let
  colonRest: Text = buf[colon + 1..]; buf = buf[0..colon];`, and `colon + 1` is then `colonRest`, so
  `strtok(colon + 1, ",")` is `split(colonRest, ",")`.
- `Runner r;` is `let r: Runner = new Runner { };`.
- A name the hint makes up no longer differs only by case from one of the program's: `tOk` beside a loop's `tok`,
  which Aether refuses, is `tOk2`.

## 2026-12-11-16

The front end on `1.21-dev`, over pscal-core `269c521` and rea `1732e67` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1448, the second task of the JavaScript
series.

- `const parseMove = (line) => {` over lines is a function, told as `function parseMove(...)` is: `type Move { sku:
  Text; n: Int; } fn parseMove(line: Text) -> (Move, Bool) {`; its `};` is `}`.
- In a function that gives `null` too, `return Number.isNaN(n) ? null : { sku: parts[0], n };` is `if !nOk { ret (new
  Move { }, false); } ret (new Move { sku: parts[0], n: n }, true);`, and the record its object makes is learned from
  it.
- A value named `move`, `const move = parseMove(line);`, is told: Rust's `move` is a word of its own only before a
  closure's `|`.
- `[...stock.values()].reduce((a, b) => a + b, 0)` is `sum(values(stock))`; the type of a `collect::<...>()` in the
  middle of a chain no longer goes on the `let`.
- A record a JavaScript function makes, `Reading` from `const reading = parseReading(text);`, was refused when the
  TypeScript reader's state, left from before the JavaScript layer ran, held a record of that name; that state is
  cleared first.

## 2026-12-11-15

The front end on `1.21-dev`, over pscal-core `269c521` and rea `1732e67` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1446, the first task of a JavaScript series.

- `const people = {};` whose values are object literals, `people[name] = { total: 0, over: 0 };`, holds a record
  declared with it: `type Person { total: Real; over: Real; } let people: Map[Text, Person] = {};`. A field another
  line adds a Real to, `people[name].total += hours;`, is Real.
- `rows.forEach((row) => {` over lines is a loop, `loop row in rows {`, line for line; a bare `return;` in it is
  `continue;` and its `});` is `}`.
- `Object.entries(people)` with `.sort((a, b) => b[1].total - a[1].total)` and `.forEach(([name, p]) => {` on the
  lines after it is the entries as records sorted by the field, then a loop that names the key and the value:
  `loop entry in sorted_by_desc(peopleEntries, "total") { let name: Text = entry.key; let p: Person = people[name];`.
- A text's `w[0]` is `w[0..1]` and `w.slice(1)` is `w[1..]`, so `w[0].toUpperCase() + w.slice(1).toLowerCase()` is
  `upper(w[0..1]) + lower(w[1..])`.
- `Math.max(0, hours - LIMIT)` is `max_of([0.0, hours - real(LIMIT)])`, a Real when either value is; it was
  `0.max(...)`, which the reader could not tell. Rust's `x.max(y)`, `x.min(y)`, `f64::max(a, b)` and
  `std::cmp::max(a, b)` are told as `max_of([...])` and `min_of([...])`.

## 2026-12-11-14

The front end on `1.21-dev`, over pscal-core `269c521` and rea `1732e67` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1444, the second task of the Kotlin series.

- `val label = when {` over arms `skipped == 0 -> "clean"` and `else -> "many skipped"`, one to a line, is a value:
  `let label: Text = (if skipped == 0 { "clean" } else { ... });`. With a subject, `when (n) {` and `1 -> "one"`, each
  arm tests `n == 1`. It was left as Kotlin before.
- `return if (stars in 1..5) Rating(...) else null` in a function that gives `Rating?` is `if stars >= 1 && stars <= 5 {
  ret (new Rating { ... }, true); } ret (new Rating { }, false);`.
- `"*".repeat(Math.round(avg).toInt())` is `repeat("*", round(avg))`; the `Int(` of `.toInt()` was lost on `Math.`
  before.
- `xs.groupingBy { it.user }.eachCount()` is a map of counts filled by a loop, `let perUser: Map[Text, Int] = {}; loop
  rating in ratings { perUser[rating.user] = get(perUser, rating.user, 0) + 1; }`, and `m.maxByOrNull { it.value }!!`
  on a map goes over its entries as records, keeping the first of the most.
- After `if (sc == null) { ...; continue }`, a template's `"${sc.name}"` reads `sc` as present, as the lines after it
  already did.

## 2026-12-11-13

The front end on `1.21-dev`, over pscal-core `269c521` and rea `1732e67` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1442, the first task of a Kotlin series.

- `line.substringBefore(":")` is `split(line, ":")[0]`, and `line.substringAfter(":")`, of one letter, is
  `line[index_of(line, ":") + 1..length(line)]`; both give the whole text when it has no `:`, as Kotlin's do.
- `val seen = mutableSetOf<Int>()` is a list, `let seen: Int[] = [];`, and its `seen.add(id)` puts only what is not
  there yet: `if !contains(seen, id) { seen = seen + [id]; }`. Swift's `seen.insert(id)` of one value is told the same.
- `if (id == null || id in seen)` after `val id = s.toIntOrNull()` is `if !idOk || contains(seen, id)`; it was read as
  `id !in seen` before.
- `xs.joinToString(",")` of Ints turns each into text first: `let parts: Text[] = []; loop n in xs { parts = parts +
  [int_to_text(n)]; }` before the line, then `join(parts, ",")`.

## 2026-12-11-12

The front end on `1.21-dev`, over pscal-core `269c521` and rea `1732e67` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1440, the second task of the TypeScript
series.

- `function readAll(lines: string[]): [Reading[], number]` is `fn readAll(lines: Text[]) -> (Reading[], Int) {`: a
  TypeScript tuple is Aether's pair, and a `number` the function returns from a `let bad = 0;` that it only counts up
  is `Int`. `return [out, bad];` is then `ret (out, bad);`, and `const [readings, bad] = readAll(raw);` is
  `let (readings, bad) = readAll(raw);`.
- `const avg = (xs: number[]): number => xs.reduce((a, b) => a + b, 0) / xs.length;` is a function of its own,
  `fn avg(xs: Real[]) -> Real { ret sum(xs) / real(length(xs)); }`.
- `Math.min(...temps)` and `Math.max(...temps)` are `min_of(temps)` and `max_of(temps)`.
- `let widestRange = -1;` that is later given a Real (`widestRange = hi - lo;`) is `let widestRange: Real = -1.0;`; it
  was told as `Int` before, in JavaScript too (`let bestAvg = 0;` given an average), which made the told program fail.
  A negative whole number compared with a Real is a Real literal: `temp < -60.0`, not `temp < real(-60)`.
- Rust's one-line `fn mean(xs: &[f64]) -> f64 { return xs.iter().sum::<f64>() / xs.len() as f64; }` is told whole, as
  the same line with an expression body already was.

## 2026-12-11-11

The front end on `1.21-dev`, over pscal-core `269c521` and rea `1732e67` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1438, the first task of a TypeScript series.

- `type Req = { method: string; ms: number };` on one line is `type Req { method: Text; ms: Int; }`.
- `new Map<string, { n: number; total: number }>()` is a map of a record of its own, named for the map (`Stat` for
  `stats`) and told with its line: `type Stat { n: Int; total: Int; } let stats: Map[Text, Stat] = {};`. A number field
  is `Int` where the program only counts it up or adds whole numbers to it. `m.get(k) ?? { n: 0, total: 0 }` is then
  `get(m, k, new Stat { n: 0, total: 0 })`.
- `[...m.keys()].sort((a, b) => m.get(b)!.n - m.get(a)!.n || a.localeCompare(b))` sorts the keys through a record of
  keys, `type Keyed { item: Text; k1: Int; }`, with `sorted_by_desc` and `sorted_by`.
- `new Set(xs.map((x) => x.kind))` is a `Map[Text, Bool]` filled in a loop, and `[...set].sort().join(", ")` is
  `join(sorted(keys(set)), ", ")`.
- Rust's `xs.iter().sorted()` (itertools) is `sorted(xs)`.

## 2026-12-11-10

The front end on `1.21-dev`, over pscal-core `269c521` and rea `1732e67` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1436, the second task of a Python series.

- `def f(xs):` that does `return lo, hi` (and never `return None`) is `fn f(xs: Int[]) -> (Int, Int) {` with
  `ret (lo, hi);`, and `lo, hi = f(xs)` is `let (lo, hi) = f(xs);`.
- `raw.split()` with no separator is a loop over `split(raw, " ")` that keeps the words that are not empty;
  `s.title()` and `s.capitalize()` are `upper(s[0..1]) + lower(s[1..])`.
- `m.setdefault(k, []).append(e)` of records is a `Map[Text, Entry[]]`, and `[Entry(...), Entry(...)]` a list of them.
- `mean(xs)` is `real(sum(xs)) / real(length(xs))`, and `mean(x.score for x in xs)` a total and a count in a loop.
- `sorted(m, key=lambda n: (-mean(...), n))` sorts a map's keys through a record of keys, with the key's own loop
  inside the loop that fills it; `max(m[k], key=lambda x: x.score)` is a loop that keeps the first largest, over any
  list of records.
- `{e.name for e in xs if ...}` and `sorted({...})` are lists filled in a loop with each item once, then `sorted`;
  `[x.score for x in m[k]]` over a list of records is told as well.
- The types a program's lines give each other are learned until no more change, so a chain of them (the list a
  function fills, the pair it gives, the map the pair's list goes in) is told whole.

## 2026-12-11-9

The front end on `1.21-dev`, over pscal-core `269c521` and rea `1732e67` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1434, the first task of a Python series.

- `sku, kind, qty = parts` of a list is three `let`s by position, also where a name is set again after it, so a
  function holding it is told again as one that gives a record and a `Bool`. On the error line the hint keeps the
  reason, "`parts` is a list, not a tuple", and tells the program's other lines after it.
- `enumerate(xs, 1)` is `loop i in 1..length(xs) + 1 { let x: T = xs[i - 1];`.
- `defaultdict(int)`, `defaultdict(float)` and `Counter()` are maps each of whose reads is `get(m, k, 0)`; `m[k] += x`
  on one is `m[k] = get(m, k, 0) + x;`.
- `[s for s, n in m.items() if n < 6]` is a loop over `keys(m)` with `let n: Int = m[s];`.
- A bare `main()` at the end is `main();`.
- A local that Aether refuses beside a top-level name, `low` beside `LOW` (NAME-001), is named apart in the told lines,
  with a sentence that says why.
- A `def` line with no hint of its own no longer ends the hint at "declare functions with ...": the program's other
  lines are told after a plain head.

## 2026-12-11-8

The front end on `1.21-dev`, over pscal-core `269c521` and rea `1732e67` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1432, the second task of a Go series.

- A Go function that gives two values, `func minMax(xs []int) (int, int)`, is told as one that gives Aether's pair,
  `-> (Int, Int)`: `return lo, hi` is `ret (lo, hi);` and `lo, hi := minMax(xs)` is `let (lo, hi) = minMax(xs);`.
  Rust's `-> (i64, i64)` the same, with `return (lo, hi);` or `(lo, hi)` as the function's value, `let (lo, hi) =
  min_max(&xs);`, and `let (mut lo, mut hi) = (a, b);` as two declarations. A Rust tuple of another kind is no longer
  told as the word `tuple`.
- `xs[1:]` is `xs[1..]`, and Rust's `&xs[1..]` and `&s[..n]` are `xs[1..]` and `s[..n]`.
- `strings.Fields(s)` and Rust's `s.split_whitespace()` are `split(s, " ")` without its empty pieces.
- A `strings.Builder`'s `WriteString(s)` is `sb = sb + s;`, its `Len()` `length(sb)` and its `String()` the text.
- In a Go map of lists, `m[k] = append(m[k], x)` is told (the reader had always given up on it), and a read `m[k]` is
  `get(m, k, [])`.

## 2026-12-11-7

The front end on `1.21-dev`, over pscal-core `269c521` and rea `1732e67` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1430, the first task of a Go series.

- The Go hint tells the whole program, as the Python, C#, Java and Rust hints do.
- A Go function that gives `(T, error)` is told as one that gives `(T, Bool)`, as one that gives `(T, bool)` is:
  `return x, nil` is `ret (x, true);` and `return T{}, err` (or `errors.New(...)`, `fmt.Errorf(...)`) is
  `ret (T zero, false);`. `b, err := f(x)` is `let (b, bOk) = f(x);`, and that function's `err != nil` is
  `!bOk`; an `err` of another function is no longer read as this one's. `if b, err := f(x); err == nil {` (and
  `if v, ok := f(x); ok {`) is `let (b, bOk) = f(x); if bOk {`.
- `printf`'s flags and widths are read: `%-6s` is the text and spaces after it, `%5d` and `%5s` spaces before (Go
  puts a text on the right too), `%03d` zeros before, and `%+.2f` and `%+d` a `+` before a number that is not below
  0; Rust's `{:+.2}` and `{:05}` the same.
- A slice literal's items may leave out their struct type, `[]Row{{"ann", 7}, {"bob", 3}}`, on one line or over
  several; `var m = map[string]int{}` is read as `m := map[string]int{}` is.

## 2026-12-11-6

The front end on `1.21-dev`, over pscal-core `269c521` and rea `1732e67` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1428, the Rust series' second task.

- A Rust `enum` is told as texts, as the C# and Java hints tell theirs: `Grade::A` is `"A"`, an enum's name as a type
  is `Text`, and an `impl` of an enum gives functions that take and give `Text`, so `Grade::from_avg(avg).letter()`
  is `gradeLetter(gradeFromAvg(avg))`. A `match` whose arms name every case of an enum is an `if` chain whose last
  arm is the `else`.
- The value of each branch of an `if` chain that is a function's last expression is a `ret`.
- `HashMap<String, Vec<(String, u32)>>` is a map of lists of a row type, and `.push((a, b))` into one of its lists
  through `entry(k).or_default()` is a new row.
- `m.iter().filter(|(_, v)| ...)`, and `map`, `any`, `all` and `count`, on a map go over its entries in key order,
  `Key` and `Value`; an entry type's name is in camel case, `ByStudentEntry`.
- A lifetime, `&'static str` or `<'a>`, is read as nothing, and `.parse::<u32>()` takes the unsigned bound that
  `let x: u32 = ...` does.

## 2026-12-11-5

The front end on `1.21-dev`, over pscal-core `269c521` and rea `1732e67` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1426, the first task of a Rust series.

- The Rust hint tells the whole program, as the Python, C# and Java hints do; Go's, which goes through the same
  reader, still stops at its cap.
- In a function that gives an `Option`, `let x: T = s.parse().ok()?;` is
  `let (x, xOk) = try_parse_T(s); if !xOk { ret (zero, false); }`, with `|| x < 0` for an unsigned `T`, and a
  `match` of a parse whose other arm is `_ => return None` gives that `ret` the same way.
- `xs.iter().max_by(|a, b| K(a).partial_cmp(&K(b)).unwrap())`, and `.cmp`, `min_by`, `max_by_key` and `min_by_key`,
  is a loop that keeps the best item: `>=` for a max, since Rust's `max_by` gives the last of equals, and `>` for a
  min, the first. Under `if let Some(f) = ...` the kept item is named `f` and the `if` tests the loop's `fOk`.

## 2026-12-11-4

The front end on `1.21-dev`, over pscal-core `269c521` (pinned in `fa04135`: `fcntl` goes by the task's descriptor
where the iOS shim covers it) and rea `1732e67`; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1424, the Java series' second task.

- A Java method whose body has `return null;` is told as a function that gives `(T, Bool)`, as one that gives
  `Optional<T>` is, so a `switch` of `case "x": return Y;` lines with `default: return null;` is an `if` chain of
  `ret (Y, true);` and `ret (zero, false);`.
- `printf` and `String.format` read a width and the `0` and `-` flags: `%02d` is `repeat("0", 2 - length(t)) + t`
  and `%-6s` is `s + repeat(" ", 6 - length(s))`.
- An enum's `values()` is its cases' texts in order and `d.name()` is `d`; `groupingBy(f, summingInt(g))` (and
  `summingDouble`) is a map of sums filled by a loop.
- A comparator written as a two-argument lambda (`Integer.compare(x, y)`, `x.compareTo(y)` or `x - y`, and a ternary
  on whether two keys are equal) is read as its keys, so a list's `.sort(...)` of it is a sort by rows;
  `new ArrayList<>(xs)` is a copy of `xs`; `Collections.max(xs, cmp)` and `Collections.min` are the first item of a
  sort by the comparator's keys, which keeps ties in the order read.
- `computeIfAbsent(k, x -> new HashSet<>()).add(v)` adds `v` only when the list does not hold it.
- A `StringBuilder` is a `Text`: `new StringBuilder()` is `""` and `sb.append(a).append(b);` is `sb = sb + a + b;`.

## 2026-12-11-3

The front end on `1.21-dev`, over pscal-core `ba23fa0` and rea `1732e67` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1422, the Java series' first task.

- The Java hint tells the whole program, as the C# one does, where it told the error line and up to nine more.
- A method that gives `Optional<T>` is told as a function that gives `(T, Bool)`: `Optional.empty()` and
  `Optional.of(x)` are its two returns, `Optional<T> l = f(x);` is `let (l, lOk) = f(x);`, and `l.isPresent()`,
  `l.isEmpty()` and `l.get()` are `lOk`, `!lOk` and `l`.
- `m.computeIfAbsent(k, x -> new ArrayList<>()).add(v);` is the list made first, then added to; `Main::fee` is a
  call of the program's own `fee`.
- `Map.Entry.comparingByValue()` and `Map.Entry.comparingByKey()` (with or without a type witness, whose comma no
  longer splits the argument) sort a map's entry rows, with `.reversed()` and `.thenComparing(...)`; a stream's
  `.sorted(cmp)`, `.findFirst()`, and `.map(Map.Entry::getKey)` on its result are told, so
  `...findFirst().map(Map.Entry::getKey).orElse("none")` is an `if` expression.
- An `enum` inside `class Main` is a line to delete, as one outside it is, and no longer keeps the class from being
  read as the program's wrapper.

## 2026-12-11-2

The front end on `1.21-dev`, over pscal-core `ba23fa0` and rea `1732e67` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1420, the C# series' second task.

- The C# hint reads an `enum`: `enum Kind { In, Out }` is a line to delete, a `Kind` is a `Text`, and `Kind.In` is
  `"In"` wherever it is read.
- A `bool` method whose last parameter is `out T x` is told as a function that gives `(T, Bool)`, `x` a variable set
  at its head; `x = null!;` is a line to delete and `return ok;` is `ret (x, ok);`. A call
  `TryParseMove(line, out var m)` is `let (m, mOk) = TryParseMove(line);` before the line, and `mOk` where it stood,
  as `int.TryParse(s, out var n)` already was.

## 2026-12-11-1

The front end on `1.21-dev`, over pscal-core `ba23fa0` and rea `1732e67` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1418, the C# series' first task.

- The C# hint tells the whole program, as the TypeScript, C++ and Ruby ones do, where it told the error line and up
  to nine more from the top.
- `var e = Parse(line);` of a function that gives `T?` is told `let (e, eOk) = Parse(line);` alone; it was followed
  by a second `let e`. After `if (e == null) { ...; continue; }` (or `break` or `return`) `e` is there for the rest
  of its block, so `xs.Add(e)` is told; after an `if` that does not leave, a line that reads `e` stays C#.
- `xs.GroupBy(...).Select(g => new { A = g.Key, B = g.Sum(...) })` gives a row type named for the name the line
  declares (`byProject` gives `type ByProjectRow { ... }`), declared before the line; the group map no longer takes
  that name (it was declared twice), and the numbers `g.Sum(x => x.Hours)` collects are `hoursList`, not `hourss`.

## 2026-12-10-35

The front end on `1.21-dev`, over pscal-core `ba23fa0` and rea `1732e67` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1416, the Swift series' second task.

- The Swift hint reads a range of reals as a test: `case 10.0..<25.0:` in a `switch` is `t >= 10.0 && t < 25.0`, and
  `(0.0...100.0).contains(x)` is `x >= 0.0 && x <= 100.0`; such a range is never told as a loop or an index.
- A function that gives a tuple with labels, `func stats(_ xs: [Double]) -> (lo: Double, hi: Double)`, is told as one
  that gives a record type named after it, `type Stats { lo: Real; hi: Real; } fn stats(xs: Real[]) -> Stats {`, with
  `return (lo, hi)` as `ret new Stats { lo: lo, hi: hi };`. A `return` of a tuple the hint cannot read is left as
  Swift; it was told `ret tuple;`, which is not Aether.
- The default of `xs.min() ?? 0` over reals is told `0.0`.

## 2026-12-10-34

The front end on `1.21-dev`, over pscal-core `ba23fa0` and rea `1732e67` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1414, the Swift series' first task.

- The Swift hint tells the whole program, as the Kotlin one has since round 1394: every line its reader can tell and
  the lines Aether does without, where it told the error line and up to nine more from the top. A line it cannot
  tell is still counted as Swift after the told ones.
- `m[k, default: []].append(x)` is told as the entry made first and then appended to (it was read as an assignment
  to an `if` expression), and `xs.max(by:)` and `xs.min(by:)` start from a zero value and take `xs[0]` only when the
  list has items (Swift's is `nil` for no items, where `xs[0]` would stop the program); Kotlin's `maxByOrNull` and
  `minByOrNull` read the same way.

## 2026-12-10-33

The front end on `1.21-dev`, over pscal-core `ba23fa0` and rea `1732e67`; not a release. No program changes what it
compiles to or how it runs; hints only. From a model tester's round 1412, the Ruby series' second task.

- The Ruby reader tells `%w[a b]` as a list of texts; `a, b, c = parts` after a guard of its size
  (`return nil unless parts.size == 3`) as a `let` per element; `printf` as `println` of its pieces, or `print`
  without a closing `\n`; `tally` and `each_with_object(Hash.new(d)) { |x, h| ... }` as a loop before the line;
  `parsed = xs.map { |x| f(x) }` of a def that gives `nil`, with `parsed.count(&:nil?)` and `parsed.compact` after
  it, as one loop that keeps what parsed and counts what did not (those two lines to delete), and `.compact` or
  `filter_map` as that loop alone; and `a, b = h.min_by { |k, v| [-v, k] }` or `max_by`, with a tie key or
  without one, as a loop that keeps the key.
- A destructuring without such a guard is left as Ruby (Ruby's missing elements are `nil`, where Aether's
  `parts[2]` stops the program), as are `%d` of a real number and a `map` whose list is read anywhere else. A line
  that reads a name Aether refuses where it is set (a def's local that reuses a name of the program's top) is now
  left as Ruby too: told, it would read the top's name.

## 2026-12-10-32

The front end on `1.21-dev`, over pscal-core `13be790` and rea `49cba0b`; not a release. No program changes what it
compiles to or how it runs; hints only. From a model tester's round 1410, the Ruby series' first task.

- A whole Ruby program is told, as C#, Java, Rust, Go, TypeScript, C and C++ programs are. A reader of its own learns
  the types the program's names hold (a `Struct`'s fields from its `new` calls, a def's parameters from its calls and
  its value from its `return`s and last line, a list's elements from `<<`, a hash's keys and values from
  `h[k] += v`) and tells each line: `Struct.new` as a record type; a def as an `fn`, one that returns `nil` on some
  paths as `-> (T, Bool)`, and its call as `let (r, rOk) = f(x);` with `r.nil?` as `!rOk`;
  `Integer(s, exception: false)` as `try_parse_int`; a modifier `if` or `unless`; `next`; `xs << x`; `map`,
  `select`, `reject`, `sum`, `count`, `max_by`, `min_by` and `group_by` with a block or `&:name` as a loop before
  the line; `sort_by` over records, and over a hash with `.each do |k, v|` as rows of a record type of its own, as
  `sorted_by` and `sorted_by_desc`; `Hash.new(d)` with `h[k] += v` as `get(h, k, d)`; `keys.sort.each`;
  `a, b = h.sort_by { |k, v| [-v, k] }.first` as a loop that keeps the key; `puts` with `#{...}`, and
  `format('%.2f', x)` and `'%.2f' % x` as `format_float(x, 2)`.
- A line it cannot tell is left as Ruby, and so is one that reads a nil-able name, a loop's name or a def's
  parameter whose own line is left; so is a line whose name Aether would refuse (a local or a loop's name that
  reuses a name of the program's top, or one in reach).

## 2026-12-10-31

The front end on `1.21-dev`, over pscal-core `6a4eeb1` and rea `49cba0b`; not a release. No program changes what it
compiles to or how it runs; hints only. From a model tester's round 1408, the C++ series' second task.

- The whole-program C++ hint tells more of C++: a `trim` or `split` lambda (`auto trim = [](const string &s) {`) as
  lines to delete; `istringstream ss(s);` with a `while (getline(ss, field, ';'))` loop as a loop over
  `split(s, ";")`, the stream's line and the loop variable's own declaration to delete; a `try` that sets fields to
  parsed numbers (`out.qty = stoi(f[2]);`) as `try_parse_int` and `try_parse_real`;
  `vector<pair<K, V>> rows(m.begin(), m.end());` as a record type of its own (`type Row { name: Text; total: Real; }`,
  its fields named by the `[name, total]` of the loop over it) filled from the map; `sort` with a comparator lambda of
  one key or two as `sorted_by` and `sorted_by_desc`, the minor key first, and `sort` without one as `sorted`;
  `max_element` and `min_element` over a map with such a lambda as a loop that keeps the key, with `top->first` and
  `top->second`; and a range `for` with its one statement on the same line.
- Java's reader: a parameter named `out` or `ref` (C#'s words, names in Java); a field as a `try`'s target
  (`try { o.qty = Integer.parseInt(s); }`); and `split`'s pattern told as the text it cuts at (`"\\|"` is `"|"`),
  or not told when it is no one text (`"\\s+"`), where it was told as is and cut at nothing.

## 2026-12-10-30

The front end on `1.21-dev`, over pscal-core `6a4eeb1` and rea `49cba0b`; not a release. No program changes what it
compiles to or how it runs; hints only. From a model tester's round 1406, the C++ series' first task.

- A whole C++ program (one with a C++ `#include`) is told at its first line, as C#, Java, Rust, Go, TypeScript and C
  are: the hint rewrites it into Java line for line and tells that. It reads `struct T {` with field defaults as a
  record type, a `trim` or a `getline` `split` helper as lines to delete, `main`'s frame and `return 0;` likewise;
  `vector`, `map`, `set` and `pair<int, int>` as Aether's types; a map entry that `[]` makes as an `if !has(...)`
  before the line, with the record's defaults; `stoi` in a `try` as `try_parse_int`; `cout` chains as `println`, and
  `fixed << setprecision(n)` as `format_float(x, n)` where the number prints; a range-for with `[k, v]` over a map as a
  loop over `sorted(keys(m))`; `find`, `substr`, `string::npos`, a set's `insert`, `max` and `abs`. A fragment with no
  `#include` keeps the line-by-line hints.
- The Java reader tells a text's `indexOf(s)` as `index_of`.

## 2026-12-10-29

The front end on `1.21-dev`, over pscal-core `e28954a` and rea `6925e7f`; not a release. No program changes what it
compiles to or how it runs; hints only. From a model tester's round 1404, the C series' second task.

- The C hint reads a record named by its typedef before a `*` (`Item *get_item(...)`, `Item *it = ...`) as the record,
  `enum { A, B = 4 }` as a `const` per name, and a record pointer the program indexes or `realloc`s as an array, with
  the `if` that grows it, a bare `realloc` and `free(x);` to delete.
- It tells a loop that cuts a text with `strchr` and `parts[np++] = p;` as `split`, a `switch` whose cases each end in
  `break`, `continue` or `return` as an if chain, a line that starts with `else` or `} else if`,
  `snprintf(d, n, "%s", s)`, `sprintf` and `strncpy` as a copy, a bare `char *p;` as a Text, and `*s` as a truth
  value, `s != ""`.

## 2026-12-10-28

The front end on `1.21-dev`, over pscal-core `3c2de60` and rea `6925e7f`; not a release. No program changes what it
compiles to or how it runs; hints only. From a model tester's round 1402, the C series' first task.

- A whole C program is told at its first `#include`: every line the C hint can tell, in one hint, with the lines to
  delete grouped by why (the `#include`s, a `trim` helper, a `qsort` comparator, `main`'s frame, `return 0;`) and any
  line it cannot tell named as still C.
- The C hint reads a record pointer as the record: a function returning one, `&a[i]`, `&a[n++]` (a new record
  appended) and a pointer set to `NULL` (a record and a Bool beside it).
- It also tells `for (char *t = strtok(s, ";"); t && ...; t = strtok(NULL, ";"))` as a loop over `split`,
  `a[n++] = x;`, a `tolower` loop as `lower`, `*s == '\0'` as `s == ""`, the other terms of a `strtod` check, and a
  comparator that casts inside its `strcmp` call.

## 2026-12-10-27

The front end on `1.21-dev`, over pscal-core `3c2de60` and rea `6925e7f`; not a release. No program changes what it
compiles to or how it runs; hints only. From a model tester's round 1400, the JavaScript series' second task.

- A JavaScript class is typed too: its constructor's parameters take the types `new C(...)` passes, a method's those
  of its calls on a value of the class, and a field set to `new Set()` or `new Map()` the types its methods put in it.
- The TypeScript hint also tells `let a = 0, b = 0;`, `const [a, b, c] = xs;`, `split(...).map((s) => s.trim())`,
  `s.add(x)`, `s.delete(x)` and `return s.delete(x);` of a set or map, `[...s]` of a set, a `sort` with a comparator as
  a value, `text || "none"`, and an empty Set or Map field with no start value.
- The Rust hint tells `m.remove(&k);` and a field's `self.s.insert(x);`, and gives `sorted(...)` once where it gave
  `sorted(sorted(...))`.

## 2026-12-10-26

The front end on `1.21-dev`, over pscal-core `3c2de60` and rea `6925e7f`; not a release. No program changes what it
compiles to or how it runs; hints only. From a model tester's round 1398, the JavaScript series' first task.

- A JavaScript program without types is read as TypeScript once its types are written in, and its hint says "this is
  JavaScript": a function's parameters take the types its calls pass, a `return { ... }` makes a record named for the
  name its result is given, told with the function's head, and an empty `{}`, `new Map()`, `new Set()` or `[]` takes
  the types of what is put in it.
- The TypeScript hint also tells `!m[k]` of a map, `m[k].push(x)`, `m.get(k).add(x)` into a map of sets, `m[k] = (m[k]
  || 0) + 1`, a block-bodied `map` over `Object.entries(m)`, `Object.keys(m).sort(...)[0]`, an entries `filter`, `map`
  and `sort`, a number as a `? :` condition, and a `reduce` sum in a declaration.

## 2026-12-10-25

The front end on `1.21-dev`, over pscal-core `8c3444e` and rea `6925e7f` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1396, the Kotlin series' second task.

- The Zig hint no longer takes a program that reads as Kotlin; it had counted Kotlin's `getOrPut(` as Zig's.
- The Kotlin hint tells a class with a body as an Aether `type` with its fields and methods inside: `class Stock(val sku:
  String) {` is `type Stock { sku: Text;`, `var qty = 0` is `qty: Int = 0;`, a field in a method is `self.qty`, and a
  method call keeps its form. The Swift hint does the same for a struct whose block holds a `func`.
- It also tells a `when` statement as one `if` chain, `getOrPut`, `x !in setOf(...)`, the smart cast after `|| n == null
  ||`, `padEnd` and `padStart`, an `if` inside a template, and `joinToString(sep) { ... }`.

## 2026-12-10-24

The front end on `1.21-dev`, over pscal-core `8c3444e` (moved from `64d6c23` by `53fd6e9`: out-of-memory checks and pty
waits, no program changes) and rea `6925e7f` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1394, the Kotlin series' first task.

- A Kotlin program gets a hint that tells it whole: it is rewritten line for line into Swift's words and read by the
  Swift reader, and the hint says "this is Kotlin". The rewrite takes `fun`, `val`, `null`, `?:`, `!!`, `it`, string
  templates, `data class` with its constructor calls, `if (c) stmt` and the loop heads, `val x = e ?: return null`,
  `listOf`, `mutableListOf<T>()`, `mutableMapOf<K, V>()`, `mapOf(a to b)`, the common members (`.size`, `.add`, `.trim()`,
  `.lowercase()`, `.split`, `.toIntOrNull()`, `.groupBy`, `.toSortedMap()`, `.sortedBy`, `.maxByOrNull`,
  `.sortedWith(compareBy(...))`, `.sumOf`, `"%.1f".format(x)`, `getOrDefault`) and the smart cast after `if (x == null)`.
- The Swift hint tells `mapValues` with a closure, a list's `.average()` and `x in 0..100` (Kotlin's), names a chain's
  step for what it holds when the chain goes on, and reads a chain over several lines whose lines begin with `.`.

## 2026-12-10-23

The front end on `1.21-dev`, over pscal-core `64d6c23` and rea `6925e7f` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1392, the TypeScript series' second task.

- The TypeScript hint tells a class as an Aether `type` with its methods inside: `class Account {` is `type Account {`,
  `balance = 0;` is `balance: Real = 0.0;` (a `number` field is `Real` when a `number` is added to it), `constructor(public
  name: string) {}` is `name: Text;` and a constructor that only sets fields is a line to delete, a method's head is `fn
  apply(kind: Text, amount: Real) -> Bool {`, `this.` is `self.`, calls keep their form, and `new Account(name)` is `new
  Account { name: name }`. A `switch` over several lines is told as one `if` chain.
- It also tells `Record<string, T> = {}`, `k in m` as `has(m, k)`, `!s` of a string, `Number.isNaN`, `Object.keys(m).sort()`
  and `Object.values(m)`, a `reduce` with no start value that keeps one item as a loop, `padEnd` and `padStart` with
  `repeat`, and a `let` that a `number` is added to as a `Real`.
- The Rust hint tells a width, `{:<6}` or `{:>9.2}`, with `repeat` beside the text; no longer takes `if c { return x; }` on
  one line for Aether; tells `a.log.push(x);` of a field's list; and no longer tells `for w in ["a", "b"]` as a loop over a
  list literal, which is TYPE-001.

## 2026-12-10-22

The front end on `1.21-dev`, over pscal-core `64d6c23` and rea `6925e7f` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1390, the TypeScript series' first task.

- A TypeScript program gets a hint that tells it whole, as Go's and Python's do: each statement is rewritten into
  Rust's words line for line, a statement over several lines whole on its first, and the Rust reader tells the
  Aether of each. `interface T {` is `type T {` (a `number` field `Int` when the program tests it with
  `Number.isInteger`); `function f(a: string): T | null {` is `fn f(a: Text) -> (T, Bool) {`; `parseFloat(s)` with
  `isNaN` is `try_parse_real` with its `Bool`, and a `T | null` value's `=== null` the same; a `Map`'s keys keep the
  order they came in; `has`, `set` and `get(k)!.push(x)` are told; `[...m.entries()].map(([k, v]) => ({ ... }))` is a
  loop that pushes a row, its `type` told with it; `reduce` is a sum, `/` of two Ints `real(a) / real(b)`, a
  comparator `sorted_by` from the last key, and a template literal with `toFixed` `println` with `format_float`. A
  draft with an Aether line in it keeps the JavaScript expression hints.
- The Rust hint no longer reads `if !c { ... }` on one line as a macro, accepts `m.insert(k, Vec::new());` for a map
  of lists, and tells `m.get_mut(&k).unwrap().push(x);` as `m[k] = m[k] + [x];`.

## 2026-12-10-21

The front end on `1.21-dev`, over pscal-core `64d6c23` and rea `6925e7f` as before; not a release. No program changes
what it compiles to or how it runs; hints and one diagnostic's wording only. From a model tester's round 1388, the
Python series' second task.

- The Python hint tells a class as an Aether `type`: `class Student:` as `type Student {` with its `}` after the class,
  an annotated field as `name: Text;` (a bare `list` takes its item from the `extend` or `append` that fills it), a
  method as `fn average() -> Real {` inside the type with no `self` parameter, `@dataclass` and `@property` as lines
  to leave out (a property is read as the call `s.grade()`), `Student(name)` as `new Student { name: name }`, and a
  map filled with records as `Map[Text, Student]`.
- It tells `name, sep, rest = line.partition(":")` with `index_of` and slices; a `try:` round
  `[int(x) for x in rest.split()]` as a loop of `try_parse_int` that skips empty words; `0 <= s <= 100` as two tests
  joined; `not all(... for s in xs)` in an `if` as a flag set in a loop before it; `n = sum(1 for ... if ...)` as a
  counting loop; `best, n = None, -1` with a start value of the type a later assignment gives it, when nothing
  compares it with `None`; `name, scores = parsed` of a record as its fields; `xs.extend(ys)` and a record field's
  `extend` or `append` as `xs = xs + ys;`; `sorted(xs, key=lambda s: (-s.average(), s.name))` over records as
  `sorted_by` from the last key, through a record that holds each key when one is a method's value; and an
  f-string's widths, `:<6` and `:>6.1f`, with `repeat(" ", 6 - length(...))`. The listing names the lines to leave
  out, and no longer counts an Aether `let` as Python.
- A function's return type is learned only from its whole `return` expression: `return name, scores` was read as a
  `Text`.
- ANN-001 names an annotation longer than seven letters whole (`@dataclass`, not `@datacla`), and gives the Python
  hint when the file is Python.

## 2026-12-10-20

The front end on `1.21-dev`, over pscal-core `64d6c23` and rea `6925e7f` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1386, the first of a Python series.

- The Python hint tells, after the error line's own hint, the program's other Python lines in Aether, and the forms
  for those it cannot tell. A `#` comment's line in a Python program gets the same listing after `// ...`.
- A Python function whose returns are `return None` and `return (user, action, ms)` is told as a record and a
  `Bool`: `type Row { user: Text; action: Text; ms: Int; }` before `fn parse(line: Text) -> (Row, Bool) {`, its
  returns as `ret (new Row { user: user, action: action, ms: ms }, true);` and `ret (new Row { }, false);`, its call
  `e = parse(line)` as `let (e, ok) = parse(line);`, `e is None` as `!ok`, and `e[0]` as `e.user`. A function that
  returns a value of a type the hint does not know is no longer told `-> Void`.
- `x not in ("a", "b")` is told as `x != "a" && x != "b"`; `defaultdict(list)` as a `Map[Text, Int[]]`, with
  `d[k].append(x)` as `d[k] = get(d, k, []) + [x];`; `max(xs, key=lambda e: e[2])` over records as a loop that keeps
  the first largest; `for x in ["a", "b"]:` with the list named first, as a loop over a list literal is TYPE-001; and
  a bare `main()` as `main();`.

## 2026-12-10-19

The front end on `1.21-dev`, over pscal-core `64d6c23` and rea `6925e7f` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1384, the Go series' second task.

- The Go hint tells a method, `func (s Stats) Band() string {`, as a function of the record, `fn statsBand(s:
  Stats) -> Text {`, named as the Rust hint names an `impl`'s, and its call `s.Band()` as `statsBand(s)`. A pointer
  receiver, `func (a *Acc) Add(x float64) {`, is told the same way, since Aether passes a record by reference.
- A positional literal, `Reading{city, t}`, is told with its fields' names, `new Reading { City: city, Temp: t }`,
  and `var best Reading` as `let best: Reading = new Reading { };`.
- A Go `return x, true` in a function a draft has already made Aether, `fn parse(line: Text) -> (Reading, Bool) {`,
  is told as `ret (x, true);`. The hint reads a draft's own Aether `type`, `let`, `fn` and `loop` lines for their
  names and types, so a Go line left among them is told, and never tells those lines.
- SCOPE-001's method error, `a.Label()` with no method `Label`, gives the Go hint's line first, `fx {
  println(accLabel(a), ...); }`, where it has one.
- A draft with a `fmt.Println` and two Aether lines reads as Go.

## 2026-12-10-18

The front end on `1.21-dev`, over pscal-core `64d6c23` and rea `6925e7f` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1382, the first of a Go series.

- The hint module reads Go. It rewrites each line into Rust's words, line for line and with the `;` Go leaves out,
  reads the result as it reads Rust, and tells each line's Aether against the Go line: `package` and the `import`
  lines are deleted, `x := e` is a `let` of its type, `type T struct {` a `type`, `for _, x := range xs {` a `loop`,
  `fmt.Printf` and `fmt.Println` println's pieces, `xs = append(xs, x)` `xs = xs + [x];`, `n, err :=
  strconv.Atoi(s)` `let (n, nOk) = try_parse_int(s);` with its `err != nil` as `!nOk`, and a map's read `m[k]`
  `get(m, k, 0)`, since Go gives a missing key's zero value where Aether stops. A `switch` is told whole as its `if`
  chain, a `sort.Slice` over lines as `sorted_by` or `sorted_by_desc`, a function of `(T, bool)` as one of `(T,
  Bool)`, and `for i, x := range xs {` as `loop i in 0..length(xs) { let x: T = xs[i];`. A draft's own Aether lines
  are left as they are, and Go forms of their own cover the lines it does not tell.
- Where a program reads as Go, that hint takes the place of the parser's line hints for `func`, `:=` and `range`,
  and names each line's Aether.
- A deleted span reads "Delete lines 3 to 8", not "Delete line 3 to 8".

## 2026-12-10-17

The front end on `1.21-dev`, over pscal-core `64d6c23` and rea `6925e7f` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1380, the Rust series' second task.

- When a line the Rust hint leaves untold parses into a `u32` or another unsigned type, the parse form it gives is
  `let (n, nOk) = try_parse_int(s); if !nOk || n < 0 { ...; continue; }`, since `try_parse_int` reads `-5` and a `u32`
  does not; the module already added `n >= 0` to the parse lines it tells.

## 2026-12-10-16

The front end on `1.21-dev`, over pscal-core `64d6c23` and rea `6925e7f` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1379, the Rust series' second task.

- The Rust hint tells a function or method whose body is on its head's line: `fn is_error(&self) -> bool { self.status
  >= 500 }` is `fn requestIsError(request: Request) -> Bool { ret request.status >= 500; }`.
- A function's `-> Option<T>` is `-> (T, Bool)`: `return None;` and a last `None` are `ret (zero, false);`, `Some(x)` is
  `ret (x, true);`, and a last `if c { Some(a) } else { Some(b) }` an `if` of `ret`s. `if let Some(m) = f(x) { ... }`
  is `let (m, mOk) = f(x); if mOk { ... }`, a second such call in the scope taking `m2`; the `Option` form names both.
- `(a..=b).contains(&s)` is `s >= a && s <= b` (`a..b` with `<`); a parse into a `u32` or another unsigned type adds
  `n >= 0` to its check, since `try_parse_int` reads `-5`, unless the guard gives its own lower bound; a bare
  `_ => continue` arm leaves as its block does; `map(str::trim)` and `map(String::from)` are the member they name.
- `Vec<(String, f64)>` is a list of a row type declared with it, `type AlertRow { a: Text; b: Real; }`: `push((x, y))`
  is `+ [new AlertRow { a: x, b: y }]`, `.0` and `.1` are `.a` and `.b` (in the drafts after it too), a `sort_by` on
  them is a stable sort by each field, and a closure's `|(n, _)|` reads `n` as `.a`.
- `(a + b) as f64` is `real(a + b)`, not `real((a + b))`; an assignment already in Aether
  (`reqs = reqs + [new Request { ... }];`) is no longer called "still Rust".

## 2026-12-10-15

The front end on `1.21-dev`, over pscal-core `64d6c23` and rea `6925e7f` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1377, the Rust series' first task.

- The C# module reads Rust ("this is Rust"), telling a whole program's lines as it does C#'s and Java's: the `use`
  lines and `#[derive(...)]` go; a `struct` over several lines is a `type`; `fn main() {` is `fn main() -> Void {`;
  `let mut xs: Vec<T> = Vec::new();`, `vec![...]` over several lines, `String::new()`, and `HashMap`, `BTreeMap` and
  `HashSet` `::new()` are Aether declarations (a set a `Map[Text, Bool]`, whose `insert` is `s[x] = true;`); a
  function's last expression, a `match` too, is its `ret`; `x as f64` is `real(x)`; a `const` is a `let`, and a
  parameter that differs from a top-level name only by case is renamed (`limitArg`).
- `for x in &xs`, `0..n` and `0..=n`, `.iter().enumerate()` and `for (k, v) in &m` are loops (a `BTreeMap`'s keys
  sorted, `m[k]` for `v`); `match s.parse::<f64>() { Ok(v) if g => v, _ => { ...; continue; } }` in a `let` is
  `try_parse_real` and its check; `s.parse().unwrap()` is `parse_int(s)`; a `match` on a text or number is an `if`
  chain, and on an `Option` (`Some(b) => ...`, `None => ...`) a test of its flag.
- `let mut best: Option<T> = None;` is the value and a `Bool` that says it is there, `best = Some(x);` sets both, and
  `if let Some(b) = &best {` is `if hasBest {` with `best` for `b`.
- `impl T { ... }` goes, and each method is a function of the `T`: `Order::new(...)` is `newOrder(...)`,
  `fn total(&self) -> f64` is `fn orderTotal(order: Order) -> Real` with `self.qty` as `order.qty`, and `o.total()` is
  `orderTotal(o)`, in the draft that tells them and in the drafts after it.
- `*m.entry(k).or_insert(d) += v;` is `m[k] = get(m, k, d) + v;`, `m.get(&k).copied().unwrap_or(d)` is
  `get(m, k, d)`, `m.keys()` is `sorted(keys(m))` and `.chain(...)` a `+`; `sort()` is `sorted`, a `dedup()` after it
  `unique`, and `sort_by(|a, b| b.x.cmp(&a.x).then(a.y.cmp(&b.y)))` stable sorts by each key, the last first;
  `m.iter().max_by(...).unwrap()` is a loop over the sorted keys that keeps the first highest, `top.0` the key and
  `top.1` its value; `filter`, `map`, `count`, `sum`, `any` and `all` chains are loops.
- `println!` and `format!` are `println`'s pieces or a `+` sum, `{name}` the variable and `{:.N}` `format_float(x, N)`.

## 2026-12-10-14

The front end on `1.21-dev`, over pscal-core `64d6c23` and rea `6925e7f` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1375, the Java series' second task.

- The Java hint reads a `record` inside `class Main` (a record's `r.city()` is its field), method references
  (`Reading::city`, `String::toLowerCase`, `Integer::parseInt`), `Set.of(...)` as a list, `return switch (x) { case
  "a", "b" -> v; default -> w; };` as an `if` chain, and `double t; try { t = Double.parseDouble(s); } catch ...` as
  `let (tValue, tOk) = try_parse_real(s); if tOk { t = tValue; } else { ... }`.
- `collect(Collectors.groupingBy(f))`, with `TreeMap::new` and `toList()` or `counting()`, is a map filled by a loop
  under the declared name; `for (Map.Entry<K, V> e : m.entrySet())` is a loop over the keys (sorted unless a
  `LinkedHashMap`) with `e.getKey()` and `e.getValue()`; `summaryStatistics()` is the list of numbers, its `getMin()`,
  `getMax()`, `getAverage()`, `getCount()` and `getSum()` the builtins over it; `average().orElse(d)` is the mean when
  the list has items, else `d`.
- `xs.sort(Comparator.comparing(f).thenComparing(g))`, `.reversed()`, `Comparator.reverseOrder()` and
  `Collections.sort(xs[, c])` are stable sorts by each key, the last first, through a row type when a key is not a
  field.
- A `Set<String>` that `new HashSet<>()`, `LinkedHashSet` or `TreeSet` makes is a `Map[Text, Bool]` (`s.add(x);` is
  `s[x] = true;`, `s.contains(x)` is `has(s, x)`), so a later draft still tells its `add` as a set's; a
  `LinkedHashMap` or `LinkedHashSet` declaration is told with a trailing `// a LinkedHashSet: keys(s) keeps the order
  they came in`, which a later draft reads back for its loops.
- Java's `%.Nf` in `printf` and `String.format` is `format_float(round_to(x, N), N)`: Java rounds a half up, and
  `format_float` alone rounds the stored value, a half to even (an average of 30.25 prints `30.3` in Java).
- `List.of(...)` takes up to 40 items (it took 8), and an Aether list literal in a mended line (`people = people +
  [new Person { ... }];`) is read, no longer called "still Java".

## 2026-12-10-13

The front end on `1.21-dev`, over pscal-core `64d6c23` and rea `6925e7f` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1373, the Java series.

- When a line that reads a Java `TreeMap`'s `keySet()` (or a C# `SortedDictionary`'s keys) is left untold, the forms
  say first that it is `sorted(keys(m))`, since Aether's `keys(m)` gives the keys in the order they came in (round 1373
  wrote such a loop as `keys(counts)`, which runs and prints the customers in the order they first appeared).

## 2026-12-10-12

The front end on `1.21-dev`, over pscal-core `64d6c23` and rea `6925e7f` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1372, the first task of a Java series.

- The C# module reads Java too, and says "this is Java": `import` lines and `public class Main {` / `public static void
  main(String[] args) {` go; a `static class` inside `Main` is a `type` (several fields to a line, a constructor of
  `this.x = x;`), and a method `double total() { return ...; }` a function of the record, `orderTotal(order: Order)`,
  so `o.total()` is `orderTotal(o)`.
- `for (T x : xs)` is a `loop`; a `try` whose block opens with `Integer.parseInt`/`Double.parseDouble` declarations is
  a `try_parse_int`/`try_parse_real` for each and an `if` of their `Bool`s whose `else` is the `catch`.
- Maps: `merge(k, v, Integer::sum)` is `m[k] = get(m, k, 0) + v;`, `put` an assignment, `getOrDefault` a `get`,
  `keySet()` `sorted(keys(m))` (a `LinkedHashMap`'s stays `keys(m)`); `String top = null;` is the value and its
  `hasTop`; `equals` is `==`, `a.compareTo(b) < 0` is `a < b`; a stream is its loop, `distinct()` is `unique` and
  `sorted()` `sorted`; `printf` and `String.format` are `println`'s pieces, `%.2f` `format_float(x, 2)`.
- A draft that is Aether but for a Java line or two is still read as Java, and a line already in Aether's words that
  calls `get(m, k, d)` is no longer counted among the lines still to mend.

## 2026-12-10-11

The front end on `1.21-dev`, over pscal-core `64d6c23` and rea `6925e7f` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1370, the C# series' second task.

- The C# module tells a switch expression, `avg switch { >= 90 => "A", >= 80 => "B", _ => "F" }`, as an `if` chain of
  its patterns (relational, constant, `and`, `or`), in an expression-bodied method (`static string Grade(double avg)
  => ...;`, also over several lines), a `return` or a declaration.
- `xs.GroupBy(x => x.K)` is a map of lists filled by a loop and a list of `type EntryGroup { Key: Text; Items: Entry[];
  }` built from it: a group's `Key` is the key, and its `Count()`, `Average(...)`, `OrderBy(...)` and `First()` run on
  its items; `Where` and `Select` over groups are loops over that list, and `OrderBy(g => g.Key)` sorts it by `"Key"`.
- A sort after a `Select` keeps the list it builds apart from the declared variable (`let honors: Text[] =
  sorted(honorsList);`, not `sorted(honors)`).

## 2026-12-10-10

The front end on `1.21-dev`, over pscal-core `64d6c23` and rea `6925e7f` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1368, the C# series.

- `sorted_by(keys(m), "f")`, when `f` is a field of the map's record values, is told as `sorted_by(values(m), "f")`,
  each item the record itself, and `sorted(keys(m))` for the keys, in place of a record of each key with an `Int` value
  (round 1368 wrote it for C#'s `accounts.Values.OrderBy(a => a.Name)`).

## 2026-12-10-9

The front end on `1.21-dev`, over pscal-core `64d6c23` and rea `6925e7f` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1367, the C# series' first task.

- A C# module (`cs_hints.c`), as the Swift one: when the program is plainly C#, the error line, up to eight more of
  its C# lines from the top and the lines Aether does without are told in Aether. `using` lines go, and so do `class
  Program`, `static void Main(...)` and a namespace with their `}` (also under Aether's `type`); a class of `{ get;
  set; }` properties, fields and a constructor that sets them, or a positional `record`, is a `type`; a static method
  is an `fn`, its parameters renamed when `Main` declares the same names (they become top-level).
- Statements: `var x = e;` and `int a = 0, b = 0;` as `let`s, `n++` as `n += 1;`, `xs.Add(x)` as `xs = xs + [x];`,
  `Console.WriteLine($"{a}: {b:F2}")` as `println`'s pieces with `format_float`, a `switch` of `case "a": ... break;`
  as an `if` chain (an `if (c) { ...; break; }` inside an arm keeps the rest in its `else`), a braceless `foreach`
  or `if` with the line under it, braces on lines of their own, and `for (int i = 0; i < n; i++)` as `loop i in 0..n`.
- `decimal.TryParse(s, out var x)` is `try_parse_real` and the `Bool` it gives (run only when the parts of the
  condition before it let C# reach it), `m.TryGetValue(k, out var v)` is `get` and `has`, a lambda is the loop it
  stands for (`Select`, `Where`, `Sum`, `Count`, `Max`), `OrderBy`/`OrderByDescending`/`ThenBy` on fields are nested
  `sorted_by` and `sorted_by_desc` with the last key innermost, and a map sorted or filtered is a list of its entries.
- The two C# fixtures that named only the `class Program` (or `type Program`) around the program now get the whole
  program told.

## 2026-12-10-8

The front end on `1.21-dev`, over pscal-core `64d6c23` and rea `6925e7f` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's rounds 1363 and 1365, the Swift series.

- The Swift module tells an `enum` with text cases (`enum Grade: String { case a = "A", ... }`): its `static func`s
  as functions named for it (`Grade.from(avg)` is `gradeFrom(avg)`, with its `switch` over ranges as an `if` chain),
  `.a` and `Grade.a` as `"A"` and `.rawValue` as the value itself, also after the enum's lines are mended away.
- It also tells `Dictionary(grouping: xs, by: { $0.k })` as a map of lists filled by a loop, `for (k, v) in
  m.sorted(by: { $0.key < $1.key })` as a loop over `sorted(keys(m))`, `xs.max { a, b in ... }` and `min` as the loop
  Swift runs, a map's `filter { ... }` and `.keys` after it, and a closure over a map's entries written `{ (k, v) in
  ... }`.
- A `guard a, b, let n = Int(parts[2]), ... else` keeps Swift's order: the parse runs only when the checks before it
  hold, so a short line no longer stops at an index past the end. A closure inside a closure keeps the outer `$0`.
- The form for a sort by computed keys quotes the program's own sort, with `sorted_by_desc` where the closure has
  `>` (round 1363 sorted its table by points lowest first from the generic example).

## 2026-12-10-7

The front end on `1.21-dev`, over pscal-core `64d6c23` and rea `6925e7f` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1362, the Swift series' first task.

- A Swift module (`swift_hints.c`), as the Zig, Nim and F# ones: when the program is plainly Swift, the error line,
  up to nine more of its Swift lines from the top and the lines Aether does without are told in Aether. Before it,
  round 1362's program got only the general `import` hint.
- It tells `struct` (fields with or without types, defaults, and a computed property as a function of the record),
  `T(name: x)` as `new T { ... }`, `let`/`var` with the type worked out, `[String: T]` and `[:]` (and
  `[String: T]()`), an optional (`var best: (a: T, b: U)? = nil`, `T?`) as a value with a `Bool` beside it (`best ==
  nil`, `best!.x`, `if let b = best`, `best = (a, b)`), `func` with `_` labels, a function that gives `T?` as one that
  gives `(T, Bool)`, `m[k] ?? d`, `m[k]!`, `m[k, default: 0] += 1`, `guard ... else { ... }` (with `guard let`),
  `switch` with `case _ where`, values, ranges and `default` as an `if` chain, `for` over lists, ranges, `enumerated()`
  and a map's entries, `split(separator:)` (with its empty pieces left out, as Swift does), `.map`, `.filter`,
  `.compactMap { Int($0) }` as loops, `xs.sorted { ... }` by fields, by computed keys (a row type and stable sorts) or
  with a ternary, a map sorted by value through an entry type, `prefix(n)`, `joined(separator:)`, `reduce(0, +)`,
  `Double(n)`, `Int(s)` as `try_parse_int`, `/` on two Ints as `div`, `String(format: "%.2f", x)`, and `print` with
  `\(...)` as `fx { println(...); }`, also when only the effect check (FX-001) sees the line.
- It learns from lines already mended: their types, functions (a function of one record as its computed property),
  variables and `has...` flags, so a program part way through keeps the same words.

## 2026-12-10-6

The front end on `1.21-dev`, over pscal-core `64d6c23` and rea `6925e7f` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1360, the F# series' second task.

- The F# module tells .NET's maps: `Dictionary<string, T>()` (and `ResizeArray<T>()`) as `{}` (and `[]`),
  `dict [ "a", 1.5; ... ]` and `Map.ofList` as a map literal, records with `mutable` fields, `match
  d.TryGetValue(k) with | true, v -> ... | _ -> ...` as `let vOk: Bool = has(d, k);` with its arms as `if vOk { let
  v: T = d[k];` and `} else {`, the same `match` in parentheses as a value (`if has(d, k) { d[k] } else { 0 }`),
  `for KeyValue(k, v) in d do` and `for kv in d do` with `kv.Key` and `kv.Value`, a map sorted by its keys
  (`Seq.sortBy (fun kv -> kv.Key)`) as `sorted(keys(d))`, and a map sorted by a value (`fun kv -> (-kv.Value.F,
  kv.Key)`) as a declared row type, a loop that fills it and the stable sorts.
- It also tells `List.iter (fun x -> ...)` as a loop, `sprintf`, and a pipeline that ends in `|> printfn "...%s"` as
  the print, and names a step's list from the map it came from (`totalsKeys`, not `namesNames`).
- A body indented under a deleted `let main argv =` no longer joins the `match` arm above it, and a mended
  `} else {` keeps its block: the hint closes it where its indentation ends.

## 2026-12-10-5

The front end on `1.21-dev`, over pscal-core `64d6c23` and rea `6925e7f` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1358, the F# series' first program.

- A new module tells F# in Aether's words (`fsharp_hints.c`), as the Nim and Zig ones tell theirs: `open System`
  (deleted), `type R = { A: string; B: float }`, lists with `;` between the items, `let mutable n = 0` and `n <- e`,
  `let f (x: string) : R option =` (a function that gives a pair, `(R, Bool)`, with `Some x` and `None` as its
  `ret`s), `match` as an `if` chain (on `s.Split(',')` with `[| a; b; c |]`, on `Double.TryParse(s)` with
  `true, v when ...`, on an option with `Some r`, and on texts), `if c then a else b` as a value, `printfn` with
  `%s`, `%d` and `%.1f`, .NET's `s.Trim()`, `s.ToLower()` and `xs.Length`, and pipelines: `List.map`,
  `List.filter`, `List.exists`, `List.choose` and `List.groupBy` become the loops that build the same list or map
  (under the declared name when the whole value is the pipeline), `List.min`, `List.max`, `List.sum` and
  `List.average` their builtins, `List.maxBy (fun r -> r.F)` `sorted_by_desc(xs, "F")[0]`, `List.sortBy fst` on a
  group map the walk of its sorted keys, and `List.sortBy (fun (k, rs) -> (-(mean of rs), k))` a list of records
  of key and value sorted by both. In a program mended part way it reads the Aether lines too (an `fn` head, the
  variables of `let` and `loop`, a `let (v, vOk) = try_parse_real(...)` before arms, and a last `| _ -> None` whose
  first arms are Aether already). The OCaml module now leaves an F# program to it: it told `open(System);`.

## 2026-12-10-4

The front end on `1.21-dev`, over pscal-core `64d6c23` and rea `6925e7f` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's rounds 1352 to 1356, the Nim series' two tasks.

- The Nim module tells more of Nim: `initCountTable[string]()` (a `Map[Text, Int]`), `t.inc(k)` and `inc(t, k)` (a
  count kept with `get`), a count table's `t.sort()` (records of key and count, sorted by count then key) and the
  `for k, n in t:` after it, `xs.mapIt(...)` (a list built in a loop before the line, under the declared name when
  the whole value is the `mapIt`), `let n = try: parseInt(s) except ValueError: -1` (`try_parse_int` with the
  fallback), an `if c: a else: b` used as a value, and `t.mgetOrPut(k, v)` alone on its line (only the put; it left a
  bare `t[k];` before). In a program mended part way it knows the element type of `loop x in sorted(keys(m))`,
  `sorted(...)`, `sorted_desc(...)`, `reversed(...)` and `values(m)`. Among the forms it names for the lines it
  does not tell, `echo` and the sorts now come first (round 1352's program printed with bare `println`).
- An anonymous record type, `let bookRows: {name: Text, n: Int}[] = [];`, was "missing operator or `=` between `{`
  and `name`?": it is now "Aether has no anonymous record type", with the type declared under a name from the
  list's (`type BookRow { name: Text; n: Int; }`), the line told with it, and up to three later lines'
  `{name: b, n: 1}` literals told as `new BookRow { ... }`.

## 2026-12-10-3

The front end on `1.21-dev`, over pscal-core `64d6c23` and rea `6925e7f` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1351, the first program of a Nim series:
its answer was SYN-001 at line 1's `import` with the general import hint, since no module knew Nim.

- A Nim module (`src/aether/nim_hints.c`), placed after Zig's: when a program is plainly Nim (`import std/[...]`,
  `proc f(...) =`, `initTable[`, `toLowerAscii`, `= object`, `echo` with blocks opened by `:`, and the like), the error
  line, up to eight more of its Nim lines from the top and the lines Aether does without are told in Aether, as the
  Zig module tells Zig. It reads `import` (deleted), `#` comments, `type Item = object` with its fields below it,
  `let`, `var` and `const` with Nim's types, `@[...]`, `initTable[K, V]()`, `Item(name: n)`, blocks by indentation
  (each block's `}` rides on its last line, and a short block is told whole on its first), `if`, `elif`, `else`,
  `for x in xs`, `for i, x in xs`, `for k, v in t.pairs`, `while`, `case` with `of` lines (one `if` when the `of`
  lines only `discard`), `try:` with `except ValueError:` around `parseInt` or `parseFloat` (with the `var n: int`
  before it deleted), `inc`, `notin`, `and`, `or`, `not`, `&`, `$`, `mod`, calls written as methods, `toSeq`,
  `getOrDefault`, `mgetOrPut`, `formatFloat(x, ffDecimal, n)`, `echo` with `&"..."` and `fmt"..."` (`{x:.1f}`
  included), `proc` with `result` or `return`, `proc main() =` with its call and `when isMainModule:` (deleted), and
  `xs.sort()` with a comparing `proc` whose `cmp` keys become `sorted_by` calls, the last key first. In a program
  mended part way it reads the Aether types, functions and blocks already there.
- Python's and Zig's modules leave a Nim program to it: its `for line in lines:` blocks are not Python's, and its
  `try:` and `var n = 0` are not Zig's.

## 2026-12-10-2

The front end on `1.21-dev`, over pscal-core `64d6c23` and rea `6925e7f` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1349, the Zig series' second task, whose
program the Zig module told only in part: it did not read `std.mem.tokenizeScalar`, so the split and its three
`it.next()` lines went untold.

- The Zig module reads `std.mem.tokenize*` as it reads `split*`, `std.ascii.allocLowerString` and `lowerString` (and
  their upper forms) as `lower` and `upper`, `{c}` in a format, `&x` and `|*x|` (records alias), a function's return
  type at its calls, a `u8` letter as a `Text`, and `let it: Text[] = split(...)` already in Aether with its
  `it.next()` lines still below it.
- A map's optional, `const t = m.get(k);`, is deleted and its uses told: `t == null` as `!has(m, k)` and `t.?` as
  `m[k]`; `if (m.get(k)) |v| {` is `if has(m, k) { let v: V = m[k];`.
- A comparing function that compares fields (`if (a.score != b.score) return a.score > b.score; return
  std.mem.lessThan(u8, a.name, b.name);`), named or written inline as `struct { fn lessThan ... }.lessThan`, is told
  as `sorted_by` calls, the last key first: `ps = sorted_by_desc(sorted_by(ps, "name"), "score");`. One that sorts by
  a value it computes, such as a mean, is named with its Aether form: a `mean` field set on each record, then
  `sorted_by_desc(sorted_by(rs, "name"), "mean")`. A multi-line `std.mem.sort(...)` call is one span.
- A deleted function is deleted whole ("delete lines 4 to 7"), and a hint with no line left to write out still names
  the Zig lines left and their forms.
- `) ||` is no longer taken for Zig's `) |` capture, so an Aether `||` after a call no longer marks a line as Zig.
- The repeat guard of `2026-12-10-1` no longer counts a hint made in the muted forward-declaration pass, which had
  replaced the first hint for a function header with "the hint above tells line N".

## 2026-12-10-1

The front end on `1.21-dev`, over pscal-core `64d6c23` and rea `6925e7f` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1344, the first of a Zig series, whose
program's one diagnostic was a bare SYN-001 on line 1's `@`, and round 1341 of the Bash series.

- A program that is plainly Zig (`@import("std")`, `pub fn main() !void`, `orelse`, `@floatFromInt`, `std.mem.`) is
  told in Aether's words, as the Bash module tells Bash: the error line, up to eight more of the program's Zig lines
  from its top, the lines Aether does without (the import, `main` and its `}`, the allocator, `defer x.deinit();`,
  `const stdout = ...`), and the Aether form of each Zig form the other lines use. It reads structs (`type S { ... }`,
  with `.{ .n = 0 }` as `new S { n: 0 }`), `[_]T{ ... }` and `** N` lists, `std.StringHashMap(V)` and
  `std.ArrayList(T)` with `append` and `put`, `getOrPut` entries (`e.value_ptr.*` is `m[k]`), `std.mem.splitScalar`
  read with `it.next() orelse { ... }`, `std.fmt.parseInt` and `parseFloat` with `catch` (an unsigned type adds
  `n < 0`), `@as`, `@floatFromInt`, `@min` and `@max`, `for (xs) |x|` and `for (0..n) |i|`,
  `while (c) : (i += 1)`, a map's `keyIterator`, `std.mem.sort` with a `lessThan` function, `std.mem.join`, and
  `stdout.print` with `{s}`, `{d}` and `{d:.1}`. Lines the tester has already written in Aether are read for their
  names and types and left alone.
- A deleted line whose name later lines use (`const entry = try m.getOrPut(k);`, `var kit = m.keyIterator();`, a
  `lessThan` function) is told only together with those lines, and a `while (c) : (i += 1) {` with its `}`, which
  takes the step: told apart, the tester's next draft would lose the entry or the step.
- A second error on a line already told says "the hint above tells line N" instead of the whole hint again.
- `AETHER_ZIG_DEBUG=1` prints the Zig module's reading of each line to stderr, for its tests.
- The Bash module lists the forms of the lines it leaves untold in the order of those lines, the forms the told lines
  do not already show first. Round 1341's decimal test, `[[ $p =~ ^[0-9]+(\.[0-9]+)?$ ]]`, fell past the five-form cap
  and the tester invented `is_number`; that test now has a form of its own.

## 2026-12-09-26

The front end on `1.21-dev`, over pscal-core `64d6c23` and rea `6925e7f` as before; not a release. No program changes
what it compiles to or how it runs; hints only. From a model tester's round 1339, the Bash series' second task, whose
first program the Bash module could not tell at all.

- A Bash program whose error line is one the module deletes (`set -euo pipefail`) is told: delete that line, then the
  lines after it in Aether. The module had given up, and the general SYN-001 hint was shown.
- The Bash module tells more of Bash: a here-document of lines (`data=$(cat <<'EOF' ... EOF)`, `mapfile -t rows
  <<'EOF'`) is a `Text[]`; `while IFS=, read -r a b c; do ... done <<< "$data"` is `loop line in data { ... }` with
  each field from `split(line, ",")` (the last name takes the rest, as in Bash); a one-line test function,
  `is_whole() { [[ "$1" =~ ^[0-9]+$ ]]; }`, is `fn is_whole(s: Text) -> Bool { ret is_digit(s); }`; `${s,,}` and
  `${s^^}` are `lower(s)` and `upper(s)`; `${s%%|*}`, `${s#*|}` and `${s##*|}` are `split` and a slice; `=~` with
  `^[0-9]+(\.[0-9]+)?$` or `^-?[0-9]+$` is told with `is_digit`; `$(echo "$a * $b" | bc)` is a `Real` (not a
  division without `-l`, which `bc` makes whole); `$(printf '%.2f' "$x")` is `format_float`; and the two report
  pipelines, `for k in "${!m[@]}"; do echo "$k ${m[$k]}"; done | sort -k2,2nr -k1,1` into `head -n1` or into
  `paste -sd, -`, are a loop over `keys(m)` for the largest and a `sorted_by` over records for all of them.
- Bash's `&&` and `||` in a condition bind alike, from the left: `if ! a || b` is `if !a || b`. The module had read
  `!` over the whole condition.
- `read` into four or more names now gives each its `Text`; the module had typed only the first three.
- `AETHER_SH_DEBUG=1` prints the Bash module's reading of each line to stderr, for its tests.

## 2026-12-09-25

The front end on `1.21-dev`, over pscal-core `64d6c23` and rea `6925e7f` as before; not a release. No program changes
what it compiles to or how it runs; hints only.

- Bash's `IFS` and `awk(...)` left in a program otherwise written in Aether are told: `IFS` is Bash's separator for
  `read`, not a name to declare (the scope hint had said `let IFS: Text = ...;`), and `awk("BEGIN { printf
  \"%.1f\", a / b }")` is `format_float(a / b, 1)` (it had no hint). A model tester's round 1333.
- The Bash module's readers stop at a nesting depth of 24, so a deeply parenthesized line cannot run them out of
  stack; such a line is told by the other hints.
- A map written by key and never declared, `counts[n] = 1` with `n` a loop's variable over a `Text[]`, is told
  `let counts: Map[Text, Int] = {};`; the hint had said `let counts: Int[] = [];`, taking any declared name for a
  list's index (a walk after a model tester's round 1335).
- Fixtures `diag/sh_awk_call_fail`, `diag/sh_deep_fail` and `diag/undeclared_map_loop_var_fail`.

## 2026-12-09-24

The front end on `1.21-dev`, over pscal-core `64d6c23` and rea `6925e7f` as before; not a release. No program changes
how it compiles or runs; hints only. From the Bash series on 2026-12-09-23 (rounds 1321 to 1330): a Bash script,
`lines=(...)`, `declare -A count sum max`, `for line in "${lines[@]}"; do`, `IFS=',' read -ra parts <<< "$line"`, a
`case` on a field, `(( count[$service]++ ))`, `${sum[$service]:-0}`, a function that `echo`es its value for `$(f)` and
`awk` for a mean, got one general hint a line: `#` was told "write `// ...`", `declare -A` the juxtaposition hint
twice, `count=()` no hint at all, and `IFS=',' read ...` four rounds of general hints whose "or a `;`" and "assign
it" split the command further.

- **A Bash program's lines are told in Aether** (`sh_hints.c`, the PowerShell module's counterpart): the line with the
  error, then up to seven more of the program's Bash lines from its top, then the forms the rest use. Names are typed
  from what the program puts in them: a field from `read` stays `Text` and is read with `parse_int` in arithmetic; a
  map counted with `++` holds `Int`s, read with `get(m, k, 0)` where Bash's unset entry is 0; a name first set inside
  a block and kept past it, or counted up from nothing, is declared on the line that opens the outermost block,
  `let count: Map[Text, Int] = {}; ...; loop line in lines {`. Told: `x=v`, `xs=(...)`, `declare -A`/`-a`/`-i`,
  `local`, `for x in "${xs[@]}"`, `for ((i = 0; i < n; i++))`, `{1..5}`, `while`, `if`/`elif`/`else`, `[ ]` and
  `[[ ]]` tests (`-eq` to `-ge`, `-z`, `-n`, `=~ ^[0-9]+$` as `is_digit`), `(( ))` and `$(( ))`, `${#xs[@]}`,
  `${!m[@]}`, `${m[$k]:-0}`, `c && cmd` and `c || { ...; }`, a `case` as one `if`, `f() {` with `local x=$1` as
  `fn f(x: T) -> R {` and its `echo` as `ret` when it is called as `$(f)`, `echo`, `printf` with `%d`, `%s` and
  `%.Nf`, `$(awk "BEGIN { printf \"%.1f\", a / b }")` (a value only printed is the `Text` of `format_float(x, 1)`)
  and `$(printf '%s\n' "${!m[@]}" | sort)` as `sorted(keys(m))` (`sh_script_fail`, `sh_case_fail`).
- **A program mended part way** is read too: its lines in Aether already declare their names, a half-mended `let level:
  Type = ${parts[0]}` or `let lines = ("a" "b")` is told whole, and `IFS=','; read -ra; parts = "$line"` and `IFS=',';
  parts = line` are still the one `split` (`sh_mended_fail`, `sh_read_split_fail`, `sh_ifs_assign_fail`,
  `sh_fn_mended_fail`). A program with PowerShell's `$x = 1` or
  `Write-Output` is not taken for Bash, and a Bash one no longer for PowerShell.

## 2026-12-09-23

The front end on `1.21-dev`, over pscal-core `64d6c23` and rea `6925e7f` as before; not a release. No program changes
how it compiles or runs; hints only. From the PowerShell series on 2026-12-09-22: in round 1314 the tester mended the
pipeline line `($exts.Keys | Sort-Object | ForEach-Object { "$_ $($exts[$_])" }) -join ", "` by itself and lost its
counts, the line not being among the eight told; the second task (round 1317) kept each student's scores as
`,@($subj, $score)` pairs in a hashtable, and its line 3, `$scores = @{}`, got the general "check this line" hint; in
round 1318 the tester wrote the program in Aether at once and stopped on `[score as Real]`, told "separate the values
with `,` and end them with `]`".

- **A pipeline's line is told past the cap of eight**, up to two of them, and the rest's forms are named rarer first,
  `ForEach-Object` among them (`ps_pipe_told_fail`).
- **A hashtable whose values are pairs** is told as a record: "the `@($subj, $score)` pairs line 11 adds to `$scores`
  are records, `type Entry { subj: Text; score: Int; }` before the code, so this line is `let scores: Map[Text,
  Entry[]] = {};`", with the line that adds them and `e.subj` and `e.score` for `$e[0]` and `$e[1]`, then the lines
  after it in Aether; an index into a value of no known type, `$e[1]`, is not told (`ps_pairs_fail`).
- **More PowerShell forms told**: `($xs | Measure-Object -Average).Average` is `sum(xs) / length(xs)` (`-Sum`,
  `-Maximum` and `-Minimum` too), `[ordered]@{ A = 0; B = 0 }` and `@{ A = 0 }` are `{"A": 0, "B": 0}`, `[int]$t` of a
  Text is `parse_int(t)`, and `$t -notmatch '^\d+$'` is `!is_digit(t)` (`ps_measure_fail`).
- **`round(x, 2)`** is told as `round_to(x, 2)`, in the PowerShell hint and in BUILT-002's for any program
  (`round_places_fail`, `ps_script_fail`).
- **`x as T` inside a list literal**, `[score as Real]`, gets the cast hint, "`as` is not Aether syntax", hint
  "convert with a call: `real(score)`", where it was "Expected ']' to close array literal"; the cast hint names the
  later lines with an `as` of their own, "Lines 11 and 13 have an `as` too." (`as_in_list_fail`).

## 2026-12-09-22

The front end on `1.21-dev`, over pscal-core `64d6c23` and rea `6925e7f` as before; not a release. No program changes
how it compiles or runs; hints only. From the PowerShell series on 2026-12-09-21: in round 1312 the tester took the
eight lines the hint told, and the program stopped on line 15, `[int]$size = 0`, the line the hint deletes, which got
the juxtaposition hint and no PowerShell hint; in round 1313 the tester took that hint's "or a `;`" and wrote `[int];
$size = 0`, "this expression has no effect". Earlier, round 1305 had mended `[math]::Round($bytes / 1024, 2)` to
`round(bytes / 1024, 2)`, which is BUILT-002 with no hint at all.

- **An error on the line the PowerShell hint deletes** is told as that: "delete this line, since `let (size, sizeOk)`
  on line 16 declares `size` in its place", with line 16 in Aether and the lines after it (`ps_deleted_line_fail`);
  also when line 16 is Aether's already, where the line was told as a second `let size: Int = 0;`
  (`ps_deleted_half_fail`), and when a bare `[int];` is left in front of it (`ps_bare_type_fail`).
- **A cmdlet that starts a statement or a pipeline stage** marks a program as PowerShell by itself, so the last line
  left, `Write-Output "skipped: $skipped"`, is told (`ps_last_line_fail`). An Aether line with a statement after a
  block's `}`, `loop x in xs { ... } fx { ... }`, reads as Aether's again, and the count of lines still PowerShell
  looks for `$` within each line only.
- **`round(x, 2)`** in any program is told in Aether's form: "`round(bytes / 1024, 2)` is `round(bytes / 1024 *
  100.0) / 100.0` in Aether: `round` takes one argument and rounds to a whole number, and `format_float(x, 2)` gives
  the text with 2 places." A sum is wrapped, `round((a + b / 2.0) * 10.0) / 10.0` (`round_places_fail`). Walks that
  take every hint word for word print the PowerShell task's output after three answers from the programs of rounds
  1312 and 1313.

## 2026-12-09-21

The front end on `1.21-dev`, over pscal-core `64d6c23` and rea `6925e7f` as before; not a release. No program changes
how it compiles or runs; hints only. From a model tester's PowerShell series: in round 1301 the tester wrote the task
as a 34-line PowerShell script, `function Get-Kb([int]$bytes) { return [math]::Round($bytes / 1024, 2) }`,
`$counts = @{}`, `foreach ($line in $data) {`, `$parts = $line -split ","`, `[int]::TryParse($parts[1], [ref]$size)`,
`$path.Split("/")[-1]`, `$counts[$top]++` and `Write-Output "$($k): ..."`. The build told line 1's `#`, line 2's
`function` with the general `fn` form and `Round` as an unknown name, one per answer, then each `$` line only as
"unexpected token '$'" with the general hint: rounds 1302 to 1308 mended one line each.

- **A PowerShell program** (its `$` names with two of: `-eq`-style operators, `@(...)` or `@{}`, a cmdlet such as
  `Write-Output` or `Sort-Object`, `function Verb-Noun`, `[int]::` or `[math]::`, `foreach ($`, `param(`; or three of
  them) has the line an error stops on told in Aether, with up to seven more lines that are still PowerShell (up to
  two of them from above it), then the Aether form of each PowerShell form the rest use (`ps_script_fail`,
  `ps_dollar_fail`). A name's first assignment is its `let`, typed from what the program puts in it (a hashtable's
  values from its `$m[k] =` and `$m[k]++` lines); one first set inside a branch is declared before the line's `if`.
- **`[int]::TryParse($t, [ref]$n)`** is told as `let (n, nOk) = try_parse_int(t);` before the line that tests it, and
  the `[int]$n = 0` line that declared it is named for deletion (`ps_tryparse_fail`). `$xs[-1]` is
  `xs[length(xs) - 1]`, through a `pathParts` list when `xs` is a call's result; `[math]::Round(x, 2)` (and a
  two-argument `round`) is `round(x * 100.0) / 100.0`; `"{0:F2}" -f $x` is `format_float(x, 2)`; a pipeline's
  `Sort-Object` is `sorted(...)` and its `ForEach-Object { ... }` a `loop` that adds to a list; `Write-Output
  "$($k): $n"` is `fx { println(k, ": ", n); }` (`ps_write_fail`).
- A program that stops on a `$` line after its first lines were mended in Aether's form is told the same way,
  `Get_Kb` and `Get-Kb` naming one function. Walks that take every hint word for word run and print the task's
  output after four answers from round 1301's program, and after four from round 1307's. No other archived round
  program (507 of them, from the earlier series) is told as PowerShell, and every fixture passes as before.

## 2026-12-09-20

The front end on `1.21-dev`, over pscal-core `64d6c23` and rea `6925e7f` as before; not a release. No program changes
how it compiles or runs; hints only. From the second Visual Basic task: in round 1296 the tester wrote all 72 lines in
Aether's form in one answer and kept Visual Basic in five of them, `loop i in 0 To length(data) - 1 {`, `Math.Min`,
`Math.Max` and `&` joining texts twice; the build told the loop line alone with the generic loop hint, the tester
wrote `0..length(data) - 1` from it (round 1297), which leaves out the last reading, and `&` between Texts compiles
and fails only at run time (round 1298).

- **`loop i in A To B {`** is told as `loop i in A..B + 1 {`, or `A..n` when `B` is `n - 1`, with the rest of the
  program's Visual Basic (`vb_loop_to_fail`); its `i` is an Int for the lines that use it. `for` or `loop` with `In`
  and `To` now marks a program as Visual Basic.
- **`&` joining texts outside `println`** is told with `+`, a number in it wrapped in `int_to_text` or `real_to_text`:
  `msg & "n=" & n` is `msg + "n=" + int_to_text(n)` (`vb_amp_fail`). `&` beside a text literal now marks a program
  as Visual Basic.
- **`0..length(xs) - 1`**, Visual Basic's bound carried into a `..` range, is named in the same message when the
  loop's body never reads `i + 1`: "Line 12's `0..length(data) - 1` leaves out the last item: `..` already stops
  before its end, so `0..length(data)` takes every one." (`vb_range_note_fail`; `vb_range_pairs_fail` reads `xs[i +
  1]` and gets no note). A walk from round 1296's program runs and prints that task's output after one answer, and
  from round 1297's after one, with `skipped: 6`.

## 2026-12-09-19

The front end on `1.21-dev`, over pscal-core `64d6c23` and rea `6925e7f` as before; not a release. No program changes
how it compiles or runs; hints only. From the Visual Basic series: in round 1290 the tester took `-18`'s hint for all
55 lines in one answer and kept Visual Basic inside seven of them (`parts.Length`, `OrElse` on two lines,
`Integer.TryParse(parts[2], d)` after `let d: Int = 0;`, `Contains(late, m)`, `for k As String In ...` twice,
`late.Count`); the build tells such lines one per answer, two of them only with the generic "missing operator or `=`
between `OrElse` and ...", and the program ran at round 1293. Round 1295's second task brought `Select Case` and
`Double.TryParse`.

- **Visual Basic left on lines that are Aether's in form, told together** (`vb_residue_fail`,
  `vb_residue_forms_fail`, `vb_residue_loop_fail`, `vb_residue_parse_fail`). An error on such a line, in a program
  with Visual Basic's marks, tells that line in Aether and up to seven more like it, then how many are left:
  `OrElse`, `AndAlso`, `Not`, `<>`, `Mod`, `=` in a test and a closing `Then`; `x.Length` and `x.Count` as
  `length(x)`, `m.ContainsKey(k)` as `has(m, k)`, `xs.Add(v)` and `m.Add(k, v)`, `Contains(...)` as `contains(...)`;
  `Integer.TryParse(t, d)` as `let (d, dOk) = try_parse_int(t);` before the line, a `let d: Int = 0;` that only the
  parse sets deleted with it; `Math.Max`, `String.Join`, `As` types in `fn` and `let` lines, `As New List(Of
  String)` as `: Text[] = []`, `for k As String In E {` and `for i = 0 To n - 1 {` as `loop`, and a `'` comment.
  `Integer.TryParse(` and `for k As String In` now mark a program as Visual Basic. A walk that takes every hint word
  for word from round 1290's program runs and prints the task's output after one answer.
- **`Select Case`** (`vb_select_fail`): `Select Case m` is deleted, its `Case Is < 0`, `Case 1, 2`, `Case 1 To 5`
  and `Case Else` lines are an `if` chain on `m`, told with it, and `End Select` is `}`.
- `Double.TryParse` is told with `try_parse_real` in its note as well as its line (`vb_tryparse_real_fail`); a
  function whose line is already Aether's keeps its parameters' and result's types, so `{Mean(sums(k),
  counts(k)):F2}` in a `$"..."` is told as `format_float(Mean(sums[k], counts[k]), 2)` (`vb_interp_call_fail`).
  A walk from round 1295's program runs and prints that task's output after eight answers.

## 2026-12-09-18

The front end on `1.21-dev`, over pscal-core `64d6c23` and rea `6925e7f` as before; not a release. No program changes
how it compiles or runs; hints only. From the first rounds of the Visual Basic series: in round 1286 the tester's
VB.NET program stopped at `Module Loans` with only the generic hint that two expressions on one line need an operator
between them, and in round 1287, with `Module` gone, at its `'` comment, "unterminated string literal".

- **Visual Basic told as Visual Basic, line by line** (`vb_program_fail`, `vb_function_fail`, `vb_tryparse_fail`,
  `vb_methods_fail`, `vb_loops_fail`, `vb_format_fail`, `vb_console_fail`). An error in a program with Visual
  Basic's marks (`Module`, `Sub Main()`, `Dim x As`, `End If`, `End Sub`, `OrElse`, `Continue For`, a
  `Console.WriteLine` line with no `;`, or `For` with `Next`) now tells its line in Aether, the next few lines that
  are still Visual Basic, and the forms of the rest, as the Fortran and MATLAB hints do. The program is read whole,
  so each name's type is known: `Dim loans As New Dictionary(Of String, Integer)` is
  `let loans: Map[Text, Int] = {};`, `Dim lines() As String = {...}` a `Text[]`, `parts(2)` is `parts[2]` and
  `loans(m) += 1` is `loans[m] += 1;`; `If Not loans.ContainsKey(m) Then loans.Add(m, 0)` is
  `if !has(loans, m) { loans[m] = 0; }`, `late.Add(m)` an append and `late.Sort()` is `late = sorted(late);`;
  `For Each k As String In loans.Keys.OrderBy(Function(x) x)` is `loop k in sorted(keys(loans)) {` and
  `For i = 0 To n - 1` is `loop i in 0..n {`, each `Next`, `End If` and `End Sub` a `}` told with its opener, and
  `Module`, `End Module` and `Imports` go; `If Not Integer.TryParse(parts(2), d) OrElse d < 1 Then` is
  `let (d, dOk) = try_parse_int(parts[2]); if !dOk || d < 1 {`, its bare `Dim d As Integer` deleted with it when
  every use of `d` comes after the parse; `Function Total(q As Integer, p As Double) As Double` is
  `fn Total(q: Int, p: Real) -> Real {` and `Return` is `ret`; and `Console.WriteLine(k & ": " & n)` is
  `fx { println(k, ": ", n); }`, with `$"{x:F2}"` and `"{0:F2}"` taken apart the same way and `&` elsewhere a `+`
  with `int_to_text`. SCOPE-001 on a name used on a line that is still Visual Basic (`Console`) tells that line. A
  walk that takes every hint word for word from the tester's program of round 1286 runs and prints the task's output
  after seven answers of the build; a second program written for the walk with the other forms (`Function`,
  `For ... To`, `ElseIf`, `Double.TryParse`, `$"..."`, `{0:F2}`, `&=`), after six.

## 2026-12-09-17

The front end on `1.21-dev`, over pscal-core `64d6c23` and rea `6925e7f` as before; not a release. No program changes
how it compiles or runs; hints only. From the Fortran series on `-16` (rounds 1280 to 1282), where the tester put
every line in Aether's form at once but kept Fortran's ways in it, and the Fortran hints, finding no Fortran mark,
said nothing.

- **Fortran's habits on lines that are Aether's in form** (`fortran_habit_index_fail`,
  `fortran_habit_undeclared_fail`). SCOPE-001 on `index` in `let p1 = index(lines[i], ',');`, or on a list the
  program sets by index and never declares (`counts[nc] = 0`, which was "did you mean 'count'?"), now tells the
  lines of the whole program that still follow Fortran: the positions and slices of a line as
  `let parts: Text[] = split(lines[i], ",");` with a field count and the fields `parts[0]`, `parts[1]`, ...; a
  search `loop j in 0..nc { if (names[j] == cust) { break; } }` whose `j` is read after the loop as
  `let j: Int = 0;`, `loop j < nc && names[j] != cust {`, `j = j + 1; }`, with the not-found test `j > nc` as
  `j >= nc`; `nc = nc + 1;` and then `names[nc] = cust;` as appends with the count after them; the declarations of
  the lists never declared, and before which line; and `lines[0] = "..."` on an empty list as an append. A second
  SCOPE-001 for a name the hint told points back to it. A `let` of an unknown function's call passed only the first
  256 bytes of such a hint on.
- **NAME-001 on a search loop under an outer `let j`** (`fortran_habit_search_loop_fail`): `loop j in 0..nc {`
  that searches, with `j` read after it, was told to rename its own variable `j2`, which would leave the outer `j`
  at 0. It is now told as the search on the outer `j`, `j = 0;`, `loop j < nc && names[j] != cust {`,
  `j = j + 1; }`, with the other lines above. Walks that take every hint word for word from the tester's programs of
  rounds 1280, 1281 and 1282 each run and print the task's output after two answers of the build.

## 2026-12-09-16

The front end on `1.21-dev`, over pscal-core `64d6c23` and rea `6925e7f` as before; not a release. No program changes
how it compiles or runs; hints only. From the start of the Fortran series on `-14` and `-15` (rounds 1276 to 1279),
where the build told a Fortran program's `program` line to go, and then only that two expressions on one line need an
operator or a `;`: the tester deleted `implicit none` unasked, then put a `;` after a `!` comment.

- **Fortran told as Fortran, line by line** (`fortran_program_fail`, `fortran_comment_semi_fail`,
  `fortran_split_fail`, `fortran_status_fail`, `fortran_search_fail`, `fortran_search_after_fail`,
  `fortran_write_fail`). A program with Fortran's marks (`implicit none`, a typed `::` declaration, `end do`,
  `print *,`, `write(*, ...)`, `iostat=`) now gets each parse error's line in Aether's words, the next few lines that
  are still Fortran with it, and the forms of the rest, as MATLAB does since `-13`. The whole program is planned at
  once: `program orders` is `fn main() -> Void {` and its `end program`, `}` (with no header, the first line opens
  `fn main()`); a declaration keeps, as `let`s with first values, only the names that need one at the top, with the
  arrays the program sets but never declares; `lines(1) = "..."` in turn, and `names(nc) = cust` just after
  `nc = nc + 1`, are appends; a `do` variable that indexes an array counts from 0 (`do i = 1, 14` over `lines` is
  `loop i in 0..length(lines) {`); `index` positions and substrings of one line are a `split` with a field count;
  `read(field, *, iostat=ios) qty` is `let (qty, qtyOk) = try_parse_int(parts[1]);`, and `ios /= 0` is `!qtyOk`, its
  read mended or not; a search loop that `exit`s, its variable used after it, is `let j: Int = 0;`,
  `loop j < nc && names[j] != cust {` and `j = j + 1; }`, and `j > nc` after it is `j >= nc`; `write(*, '(A, I0,
  F0.2)')` is `fx { println(...); }` with `format_float(x, 2)`. A walk that takes every hint word for word from the
  tester's program of round 1276, and from its round 1279 state, runs and prints the task's output.

## 2026-12-09-15

The front end on `1.21-dev`, over pscal-core `64d6c23` and rea `6925e7f` as before; not a release. No program changes
how it compiles or runs; hints only. From the last rounds of the MATLAB series on `-14` (1273 to 1275), whose
program ran right on round 1275.

- **The `[xs, v]` mismatch is told once** (`matlab_bracket_append_fail`). Its hint (from `-14`) was followed by a
  second TYPE-001 on the same line, "the array's elements are Real, but this value is Real[]", which told nothing the
  first had not (round 1273). It is left out.
- **A MATLAB name on a line already told points back** (`matlab_said_once_fail`). Seven SCOPE-001s on lines 10 to
  27 (round 1274) repeated two long hints six times, an answer of about 4,500 characters. Each hint still tells its
  lines; a later error on one of those lines now says "`strsplit` is not Aether's either: line 11 is told above, in
  the hint for `numel`.", and a name told before says "`numel` is not Aether's: the hint above, at its first use,
  tells its lines in Aether's words." The same answer is about 2,400 characters. Per compile, MATLAB programs only.

## 2026-12-09-14

The front end on `1.21-dev`, over pscal-core `64d6c23` and rea `6925e7f` as before; not a release. No program changes
how it compiles or runs; hints only. From the MATLAB series on `-13` (rounds 1267 and 1268), where a walk that takes
every hint word for word from the tester's program of round 1268 stopped at a TYPE-001 with no hint; it now runs and
prints what the MATLAB program prints.

- **A list whose first item is the list itself** (`matlab_bracket_append_fail`, `list_self_first_item_fail`).
  `vals[city] = [vals[city], temp];` (round 1267), MATLAB's way to add `temp` to a list, is in Aether a list of two
  items, the first of them the list, and drew "type mismatch: ... declared Real[], but this value is Real[][]" with
  no hint. It now says "`[vals[city], temp]` is a list of 2 items, the first of them the list itself: MATLAB's `[xs,
  v]` adds `v` to `xs`, and in Aether `+` does: line 30 is `vals[city] = vals[city] + [temp];`." In any program.

## 2026-12-09-13

The front end on `1.21-dev`, over pscal-core `64d6c23` and rea `6925e7f` as before; not a release. No program changes
how it compiles or runs; hints only. From the MATLAB series (rounds 1251 to 1264), whose program Lua's and Julia's
hints took for theirs: `for i = 1:numel(readings)` was told as Lua's `for i = 1:numel(readings);` (round 1254) and
then as Julia's `loop i in 1..numel(readings) + 1 {` (round 1255), both taken word for word. A walk that takes every
new hint word for word, from the tester's program of each round from 1251 on where it changed, now runs and prints
what the MATLAB program prints, in twelve to fourteen steps.

- **MATLAB told as MATLAB** (`matlab_hints.c`). A program with MATLAB's own marks (`numel(`, `containers.Map`,
  `fprintf('`, `end+1`, `cellfun(`, `isKey(`, `str2double(`, ...) is told line by line: "this is MATLAB: in Aether
  the line is `...`", with the still-MATLAB lines above the error line and up to four after it (six to reach it),
  each opener's `else` and `end` lines named, and a short note on the lines still to come. Each first assignment is
  a typed `let`, its type found from the program (`highs = containers.Map();` is `let highs: Map[Text, Real] = {};`,
  a map of lists `Map[Text, Real[]]`); `%` comments are `//` (`matlab_comment_fail`); `for i = 1:numel(xs)` is
  `loop i in 0..length(xs) {` with a note that Aether counts from 0 and `xs{i}` is `xs[i]`
  (`matlab_for_numel_fail`); `x = str2double(t)` is `let (x, xOk) = try_parse_real(t);`, with `isnan(x)` as `!xOk`
  and a whole-number test dropped where `try_parse_int` already says it; `m(k)` is `m[k]`, `isKey` is `has`,
  `~=` is `!=`, `xs(end+1) = v` is `xs = xs + [v];` (`matlab_if_else_fail`); `unique(xs)` is
  `sorted(unique(xs))`, with a note that MATLAB's sorts and Aether's keeps the first order; `strjoin(arrayfun(@num2str,
  xs, ...), sep)` is a loop that fills a Text list and a `join` (`matlab_strjoin_fail`); `fprintf` and `disp` are
  `fx { println(...); }`, `%.1f` as `format_float(x, 1)` (`matlab_fprintf_fail`). An `end` whose opener is still
  MATLAB tells the opener (`matlab_end_opener_fail`), and a braceless MATLAB `if` that parses gets the same line in
  its warning (`matlab_braceless_if_fail`). A line mended part way, such as `if numel(parts) ~= 3 {` (round 1258,
  which drew no hint at all) or `loop i in 1..numel(xs) + 1 {`, is told whole (`matlab_hybrid_lines_fail`,
  `matlab_lua_for_taken_fail`).
- **The last MATLAB line** (`matlab_no_let_fail`). In a program mended but for `highs = containers.Map();`,
  SCOPE-001 on `highs` said "declare it first with `let`: `let highs: Type = ...;`" and on `containers` "did you mean
  'contains'?"; they now give the typed line and say what `containers.Map()` is.
- **A program mended part way.** `city = parts[1];` (round 1260), MATLAB's `parts{1}` in brackets but still counted
  from 1, where the program still writes `parts{2}` and never `parts[0]`, is told `parts[0]`, with a note that the
  index still counts from 1; it read the day's field as the city before (`matlab_index_kept_fail`). A name set with no
  `let` is told at its first assignment in the function, not the nearest (`frost = [];` on line 9, not line 54's
  `frost = sorted(unique(frost));`), with its typed neighbours (`matlab_first_assign_fail`); SCOPE-001 on a MATLAB
  function such as `numel` tells the first line that calls it (`matlab_numel_scope_fail`); `let day: Real =
  str2double(parts[1]);` is `let (day, dayOk) = try_parse_int(parts[1]);` (`matlab_let_str2double_fail`); a told
  `!tempOk` also tells the line that makes it (`matlab_needs_ok_line_fail`); and `day != floor(day)` is a
  whole-number test like `day ~= floor(day)`, so `day` is still read with `try_parse_int`: read as Real, it printed
  `frost days: 2.0 3.0` (`matlab_not_eq_floor_fail`).
- **`isnan(x)` on a name from `try_parse_real`** (`isnan_parsed_name_fail`), in any program: SCOPE-001 on `isnan` or
  `isNaN` now says "Aether has no `isnan`: `temp` comes from `try_parse_real` on line 18, and `tempOk` says whether
  the text was a number, so `isnan(temp)` is `!tempOk`: in Aether line 23 is `if !tempOk {`." It had no hint, and by
  then nothing else marked the program as MATLAB (round 1263).
- **Lua and Julia bow out** when the program is MATLAB's; R's `strsplit` with `<-` stays R's
  (`matlab_r_strsplit_fail`).

## 2026-12-09-12

The front end on `1.21-dev`, over pscal-core `64d6c23` and rea `6925e7f` as before; not a release. No program changes
how it compiles or runs; hints only. From the Python series (rounds 1238 to 1241) and the end of the walk ahead of its
program, which, every hint taken word for word, now runs and prints what the Python program prints.

- **`sorted(...)` of a generator, with an `all(...)` or `any(...)` filter** (`py_sorted_all_fail`). `honors =
  sorted(n for n in scores if all(x >= 90 for x in scores[n]))` had no hint at all, only "expected ')' to close
  argument list". It is now an empty list filled by a loop in order, the filter a flag set by an inner loop: `let
  honors: Text[] = []; loop n in sorted(keys(scores)) { let every: Bool = true; loop x in scores[n] { if x < 90 {
  every = false; } } if every { honors = honors + [n]; } }`. A list comprehension inside `sorted([...])` is told the
  same way.
- **A list, text or map as an `if ... else` value's test** (`py_ternary_join_fail`). `" ".join(honors) if honors else
  "none"` is `if length(honors) > 0 { join(honors, " ") } else { "none" }`; the line was told "write `join(xs,
  sep)`" only.
- **`!` on a named Text or Real** (`not_text_name_fail`). `if not name {` (round 1238) drew TYPE-001 "`!` negates a
  Bool, but this value is Text: write `n == 0` for a number or `t == ""` for a Text"; when the value is a name, the
  message now says the test in its words: "`!` negates a Bool, but `name` is Text: write `name == ""` to test that it
  is empty."

## 2026-12-09-11

The front end on `1.21-dev`, over pscal-core `64d6c23` and rea `6925e7f` as before; not a release. No program changes
how it compiles or runs; hints only. From the start of the Python series (rounds 1231 to 1236) and a walk ahead of its
program.

- **A `split` list is not a tuple** (`py_list_unpack_fail`, `py_tuple_list_fail`). `name, subject, s = parts` was told
  "to take a tuple apart, write `let (name, subject, s) = ...;`", and that form drew TUP-001, whose hint was about
  tuple-return functions (rounds 1235 and 1236). When the value is a list (declared `Text[]`, or set from `split(...)`),
  both stops now read it by position: "`parts` is a list, not a tuple: read it by position, `let name: Text =
  parts[0]; let subject: Text = parts[1]; let s: Text = parts[2];`."
- **The other names set with no `let`, typed** (`bare_others_pytyped_fail`). The note of 2026-12-09-9 named four lines
  and gave a `{}` as `let totals: Type = ...;`: in round 1234 the model wrote `let totals = {}` and spent a run, and the
  fifth name, `skipped = 0`, was left out. The note now names up to six, and in a Python program gives each the type
  its uses show: `let scores: Map[Text, Int[]] = {};`, `let parts: Text[] = split(line, ",");`.
- **More of a Python program told in Aether** (`py_not_text_fail`, `py_untyped_let_block_fail`, `py_next_lines_fail`,
  `py_setdefault_fail`, `py_dict_comp_fail`, `py_sorted_lambda_fail`, `py_inline_head_fstring_fail`,
  `py_map_of_lists_fail`, `py_none_assigned_fstring_fail`). `if not name:` on a text or a list is `length(name) == 0`;
  a name from `let skipped = 0` or `name, subject, s = parts` keeps its type, so its block is told whole; after a
  one-line answer, the next Python lines of the block are told with it ("Lines 29, 30 and 31 are Python too: ...");
  `m.setdefault(k, []).append(v)` is `m[k] = get(m, k, []) + [v];`; a dict or list comprehension is an empty map or
  list filled by a loop; `for n in sorted(avg, key=lambda n: (-avg[n], n)):` is the records sort (as Ruby's `sort_by`
  is told) with the line its `}` goes after; a `Map[Text, Int[]]` value is an `Int[]`, so `sum(by_subject[subj])`
  is told; and a line already mended as `loop r in ... { let n: Text = r.item;` or `best = subj;` no longer hides the
  lines after it.

## 2026-12-09-10

The front end on `1.21-dev`, over pscal-core `64d6c23` and rea `6925e7f` as before; not a release. No program changes
how it compiles or runs; hints only. From the end of the Ruby series (rounds 1229 and 1230).

- **The block's other `m[k] += v` lines** (`map_key_next_lines_fail`). `qty[item] += q`, `revenue[item] += q * p`
  and `count[item] += 1` on three lines stop at run time one at a time, and AETH-RUNTIME-MAP-KEY told the first
  alone, so each line would cost a run (round 1229's program; in round 1230 the model mended the other two on its
  own reading). The hint now names the next lines of the block that read a map's key the same way, each with its
  `get(...)` form: "Lines 27 and 28 read the key first too: `revenue[item] = get(revenue, item, 0.0) + q * p;` and
  `count[item] = get(count, item, 0) + 1;`." A key the block set or tested with `has(...)` first is not named.

## 2026-12-09-9

The front end on `1.21-dev`, over pscal-core `64d6c23` and rea `6925e7f` as before; not a release. No program changes
how it compiles or runs; hints only. From the same Ruby series (rounds 1206 to 1228).

- **The other names set with no `let`** (`bare_others_literals_fail`, `bare_others_named_fail`). Where a name set
  with no `let` stops the parser, as `orders = [...]` does at `loop line in orders`, the SCOPE-001 hint named that
  line alone, and the program's `skipped = 0` and `total = 0.0` each cost a round of their own (rounds 1206 to
  1226). The hint now names the program's other lines that set a name with no `let` and declare it nowhere, with
  each one's `let` when its value is a literal: "Lines 4 and 8 set a name with no `let` too: `let skipped: Int =
  0;` and `let total: Real = 0.0;`." A parameter, a `let`, a tuple's `let (q, qOk)` or a loop's variable is not
  named, nor a word inside a string such as `"total: "`. The checks after parsing already list each such name
  with its own hint, and they are unchanged.

## 2026-12-09-8

The front end and pins pscal-core `64d6c23` and rea `6925e7f`, on `1.21-dev`; not a release. No program changes how
it compiles or runs; hints only. From the same Ruby series (rounds 1216 to 1219) and its program walked ahead on
`2026-12-09-7`.

- **`q = Integer(qs)` with `if q == nil`** (`rb_nil_value_fail`). The SCOPE-001 hint on `q` read `q` as Go's `err`:
  "so `if q == nil` is `if ok`", backwards for a value that is `nil` when the parse failed, and a program that
  followed it skipped every good line. It is told `let (q, qOk) = try_parse_int(qs);` (`try_parse_real` for
  `Float`), and `q == nil` as `!qOk`; Go's `err != nil` keeps its reading.
- **`sorted_by_desc(keys(revenue), "revenue")`** (`sort_keys_by_map_fail`). FIELD-002's record for the keys had
  `revenue: Int` whatever the map held (round 1218, then round 1219's program). A key that names a map of the
  program's takes the map's value type, `revenue: Real`, with the loop that fills the rows from it and the sort
  by `"item"` first for ties.
- **NARROW-001 on a record field** (`narrow_field_decl_warn_pass`). `new TextKey { item: i, revenue: revenue[i] }` with
  `revenue: Int` declared said only "Write int(...) if the truncation is intended.", and round 1219's program,
  walked on, printed `apple: 7 sold, 3.00` for 3.50, in the wrong order. The warning names the declaration to
  change, `revenue: Real;` in line 1's `type TextKey`.
- **A record field in a `puts` value** (`rb_puts_record_field_fail`). `#{format('%.2f', r.revenue)}` was copied as
  written, as the Ruby reading gave up on `r.revenue` (round 1219); a field of a declared `type` stays a field,
  and the value is `format_float(r.revenue, 2)`.
- **`line.split(":", 2)` at run time** (`split_limit_runtime_fail`, pscal-core). The method form passes BUILT-002
  and stopped with AETH-RUNTIME-ARG-COUNT and no hint; the hint shows the cut at the first separator.
- **The guide pointer in a JSON hint** (`json_hint_sentence_fail`, rea). `--diagnostics-json` joined it with "; "
  after the hint's own full stop, "...`!qOk`.; see SYN-001 in the Aether guide" (round 1204); after `.`, `!` or `?`
  it is a sentence of its own, "... See SYN-001 in the Aether guide.". `tests/run.sh` checks the new form.

## 2026-12-09-7

The front end, on `1.21-dev`; not a release. No program changes how it compiles or runs; hints only. From a model
tester's Ruby series (rounds 1204 to 1215), walked ahead from its program to a run whose output is the Ruby
program's own. `js_hints.c` gains a Ruby mode for the hints that copy an expression: `x.empty?` as `x == ""` or
`length(x) == 0`, `xs.include?(v)` as `contains(xs, v)`, `.sort`, `.keys`, `.size`, `.upcase` and `.strip` as calls,
`format('%.2f', x)` and `'%.2f' % x` as `format_float(x, 2)`, `c ? x : y` as an if-expression.

- **`nil?` and `empty?` in a condition** (`rb_pred_cond_fail`, `rb_nil_ok_fail`, `rb_nil_integer_fail`). `next if
  rest.nil? || item.nil? || item.empty?` was "expected an expression after '?', found '||'." with no hint (rounds
  1210 and 1211). A term on a Text that is never `nil` drops out, `q.nil?` after `let (q, qOk) =
  try_parse_int(qs);` is `!qOk` (a `q = Integer(qs)` still there is told as that `let`), and the line is told
  whole: `if item == "" { continue; }`, `if !qOk || !pOk || q < 1 || p < 0 {`.
- **`next if ps.nil?` alone** (`rb_next_eol_fail`). Taken for a sentence, "delete the line" (round 1212). The
  sentence check knows Ruby's `next`, and a `?` at the line's end says the test is never true.
- **`item, rest = line.split(":", 2)`** (`rb_split_limit_fail`). The parts hint kept the limit,
  `line.split(":", 2)`, which stops at run time with AETH-RUNTIME-ARG-COUNT. A split with a limit of 2 is told as a
  cut at the first separator, `index_of` and two slices, with the `continue` for a line that has none.
- **`q = Integer(qs, exception: false)`** (`rb_integer_exception_fail`). "Aether has no named values in a call: give
  them in order, without names." left out the Bool; it is `let (q, qOk) = try_parse_int(qs);`, and `Float(...)` is
  `try_parse_real`.
- **`sort_by` with a block over keys or a list** (`rb_sort_by_fail`). `revenue.keys.sort_by { |i| [-revenue[i], i]
  }.each do |i|` was told `keys(revenue)`, the block lost. It is told as records sorted on their fields, the minor
  key first, as round 1192's JavaScript sort was; a map's own `sort_by { |k, v| ... }` keeps its hint
  (`ruby_sort_by_fail`).
- **`select` and `reject` with a block** (`rb_select_fail`). `count.select { |_, c| c == 1 }.keys.sort` was "a map has
  no methods"; it is the loop that builds the list.
- **`puts` with `format(...)` or a ternary** (`rb_puts_format_fail`, `rb_puts_ternary_fail`). The `println` hint
  copied `format('%.2f', total)` and `single.empty? ? 'none' : single.join(' ')` as written; they are
  `format_float(total, 2)` and `if length(single) == 0 { "none" } else { join(single, " ") }`.
- **"and this is Python"** (`rb_bare_not_python_fail`). The SCOPE-001 hint for a bare `skipped = 0` named Python on
  lines with no `;` alone; it does so now only on a mark of Python's own (a `def` block, `elif`, an f-string,
  `.strip()`, `d.get(k, 0)`, a bare `print(...)`).

## 2026-12-09-6

The front end, on `1.21-dev`; not a release. No program changes how it compiles or runs; hints only. From a model
tester's JavaScript series (rounds 1184 to 1191), walked ahead from its first program to a run with the right
output. A new `js_hints.c` writes JavaScript's expressions the Aether way for the hints that copy them: `Object.keys(m)`
as `keys(m)`, `xs.sort()` as `sorted(xs)`, `.join(s)` as `join(xs, s)`, `.size` as `length(...)`, `[...set]` as
`keys(set)`, `c ? x : y` as an if-expression, `===` as `==`; what it does not know stays as written.

- **`new Set()`, `new Map()` and `new Array()`** (`js_new_set_fail`). The parser took `new Set()` for a record named
  `Set`, and the const hint wrote `let low: Set = new Set();` (round 1186). They are SYN-001 now, told their literal:
  a set is `Map[Text, Bool] = {}`, with how to add, test and list. A program's own `type Set` keeps its `new`.
- **A sort with a compare function** (`js_sort_compare_fail`). `Object.keys(totals).sort((a, b) => totals[b] -
  totals[a] || a.localeCompare(b))` was told `sorted(Object.keys(totals))`, which keeps `Object.keys` and orders by
  name (round 1190). It is told as records sorted on their fields, the minor key first.
- **`Object.keys(m)`** (`js_object_keys_fail`, `js_loop_object_keys_fail`). "identifier 'Object' not in scope." had no
  hint, and the loop header and the sort hint copied it; it is `keys(m)` in each.
- **A template literal's values** (`js_template_ternary_fail`). `${low.size == 0 ? "none" : [...low].sort().join(" ")}`
  was passed on as written; it is `if length(low) == 0 { "none" } else { join(sorted(keys(low)), " ") }`.
- **`(totals[name] || 0) + pts`** (`js_key_default_fail`). Two TYPE-001s a line, "to count a Bool" and "compare it
  first"; now one, naming `get(totals, name, 0)`.
- **NARROW-001 on `let bestAvg = 0;`** later given a Real. It said only "Write int(...)", and the program printed
  `chess 13.00` for 13.75; it names the line and its Real form, `let bestAvg: Real = 0.0;`.
- **`skipped++` inside a line** (`js_increment_lines_fail`). The `++` hint named the later lines that end in `++`, not
  `if (bad) { skipped++; continue; }`; it names those too.

## 2026-12-09-5

The front end, on `1.21-dev`, with pscal-core `cb8ab4e`; not a release. No program changes how it compiles or runs;
hints only. From a model tester's Julia series (rounds 1180 to 1182) and its Rust series (round 1160).

- **Julia's `strip(x)` once the blocks are mended** (`julia_strip_mended_fail`). With every `end`, print and
  `tryparse` mended, nothing the build counted as Julia was left, so `name = strip(parts[1])` was told only "declare
  it first with `let`", and `strip` had no hint. A free `strip`, `haskey`, `isempty`, `occursin` and the like now
  keep the Julia pass on, so the line is told `let name: Text = trim(parts[0]);` with the next line's index beside
  it; `strip`, `lstrip`, `rstrip`, `isempty` and `occursin` get hints of their own; and a line ending `;` that still
  calls one of them is not taken as mended.
- **An index one past the end** (pscal-core, `julia_index_one_past_fail`). `parts[3]` of three parts was told "the
  index is past the end of what has been appended so far", a hint about a row still being built, and the tester
  fixed that line and left two more indexes counted from 1, which ran to a wrong answer with no error (round 1182).
  ARR-003 now says the index is one past the last element, that an index counted from 1 is one too high, how a loop
  over the positions is bounded, and that a table built row by row has no row `i` until it is appended. An empty list
  and an index further out keep the old hint.
- **A slice bound of -1** (pscal-core, `slice_index_of_minus_one_fail`). `line[..i]` with `i` from `index_of` for
  text that is not there was told how to take the last n characters. ARR-003 now says -1 is `index_of`'s answer for
  text that is not there, and to test the index first.

## 2026-12-09-4

The front end, on `1.21-dev`; not a release. No program changes how it compiles or runs; hints only. From the start
of a model tester's Julia series (round 1162), walked ahead from its first program to a run with the right output.

- **`Set{String}()`.** `late = Set{String}()` was told only the general rules. It is now told
  `let late: Map[Text, Bool] = {};`, `push!(late, name)` on it `late[name] = true;`, and `collect(late)` its keys,
  `keys(late)`.
- **A list over several lines with no `let`.** `loans = ["ana;Dune;12", ...,` with its values running on was told
  a `let` line ending `,;`, which does not parse. Its line is now told as it starts, with the type its first value
  gives: "in Aether, line 3 is `let loans: Text[] = ["ana;Dune;12", ...,`".
- **`cond && (skipped += 1; continue)`.** Julia's short-circuit statement drew "expected ')' to close parenthesized
  expression" with no hint. It is now told as the `if` it stands for,
  `if length(parts) != 3 { skipped += 1; continue; }`, and `cond || (...)` with the test negated.
- **`@printf` in a body.** `@printf("%s: %d loans\n", m, counts[m])` drew ANN-001, "@printf must annotate the next
  function declaration", with "put it on the line directly above the `fn`". It is now SYN-001, "`@printf` is a Julia
  macro, and Aether has no macros", with the line in Aether.
- **`for t in sort(collect(keys(lent)), by = t -> (-lent[t], t))`.** A loop over a sort with a closure is now told
  as the record sort the build tells for an assignment, ending `loop r in ... { let t: Text = r.item;`, and its
  `end` as `}`.
- **`c ? a : b`** in a Julia line is now translated; it had sent the line to the general rules.
- **`split(line, ";")`.** The `;` in the text was read as Julia's keyword separator, and the line went to the general
  rules.
- **Indexes from 1 after a line is mended.** The test for a mended line (one ending `;`) never held, so once
  `name = strip(parts[1])` was mended to `let name: Text = trim(parts[0]);`, `parts` was taken to count from 0, and
  the next line would be told `trim(parts[2])` for Julia's `parts[2]`. It is now told `trim(parts[1])`.
- **The parse's flag.** Once `ok === nothing` was mended to `if !ok {`, that read of `ok` made the flag `dOk`, and
  `let (d, dOk) = try_parse_int(...)` would be told beside it; a name only read no longer counts as taken.
- **Julia's `strip(`, `haskey(`, `isempty(`** and the like now count as Julia once the blocks and prints are mended,
  and "line 16 sets `parts` with no `let`" names the line it tells, "in Aether line 16 is", where it said "the line
  is" on another line's error.

## 2026-12-09-3

The front end, on `1.21-dev`; not a release. No program changes how it compiles or runs; hints only. From a model
tester's Rust series (rounds 1133 to 1143).

- **A `vec![` list over several lines.** `let logs = vec!["ERROR disk full", "WARN low memory",` was told only "a
  list is written in brackets alone", as the hint read the values on the macro's line alone, and the next stop was
  the missing type. The `let` line is now told whole, with the type its first value gives: "in Aether, line 2 is
  `let logs: Text[] = ["ERROR disk full", "WARN low memory",`".
- **`for line in logs.iter() {`** over a list was told the generic loop, `loop x in logs { ... }`. It is now told
  the line in its own names: "leave out `.iter()`: in Aether, line 3 is `loop line in logs {`".
- **A `match` on literal arms.** `match parts[0] { "ERROR" | "WARN" | "INFO" => {}, _ => { skipped += 1; continue; }
  }` was told only "use an `if ... else if ... else` chain". A `match` whose arms are literals, joined by `|`, with
  block bodies and a last `_`, is now told the `if` it stands for, its lines as one: an empty first arm before `_`
  becomes the `!=` test (`if parts[0] != "ERROR" && parts[0] != "WARN" && parts[0] != "INFO" { ... }`), and other
  arms an `if ... else if ... else` chain with `==` and `||`.

## 2026-12-09-2

The front end, on `1.21-dev`; not a release. No program changes how it compiles or runs; hints only. From the start
of a model tester's Rust series (round 1130), walked ahead from its first program to a run with the right output.

- **Rust's `use std::...` lines.** `use std::collections::{HashMap, HashSet};` drew "unexpected token ':'" with the
  generic hint. A run of `use` lines of Rust's library is now told to go: "Aether's builtins need no import: leave
  out lines 1 to 2 (`std::collections::HashMap` is Rust's library)", or "leave out this line" for one.
- **Rust's constructors.** `String::new()`, `String::from("x")`, `Vec::new()`, `HashMap::new()` and `HashSet::new()`
  were told to call a module's export, `String.new(...)`, which is no Aether either. Each is now told its value:
  `""`, the text itself, `[]`, `{}`, or a `Map[Text, Bool]` for a set.
- **A `HashMap<K, V>` or `HashSet<T>` declaration.** The hint's example named `counts` with Int values whatever the
  line held. It now writes the line's own: "write the line as `let word_count: Map[Text, Int] = {};`", with Int keys
  kept, and the set's own name in `seen[k] = true;`.
- **`splitn` and `split_once`.** `line.splitn(2, ' ')` was "only a `type` declares methods". It is now told the
  `index_of` and slice form with the line's own text and separator; `split_whitespace` is told `split(s, " ")`.
- **`*counts.entry(level).or_insert(0) += 1;`** was "unexpected token in block" with no hint. It is now told
  `counts[level] = get(counts, level, 0) + 1;`, and any other statement that starts with `*` is told to leave out
  the dereference.
- **`if seen.insert(w)`.** Rust's `insert` is true when the key was new, and the hint `seen[w] = true;` lost the test.
  In an `if` it is now told `if !has(seen, w) {` with `seen[w] = true;` inside it.
- **`for lvl in ["ERROR", "WARN"].iter()`** was told the generic `let items: Int[] = ...;`. It is now told to leave
  out `.iter()`, with the list as written and its own element type.
- **`counts.get(lvl).unwrap_or(&0)`** is now told `get(counts, lvl, 0)`, the default it wrote, as Swift's `??` was.
- **A closure chain over a map**, `word_count.iter().filter(|(_, &c)| c > 1).map(|(w, _)| w.clone()).collect()`,
  was told to loop over the keys. It is now told the loop in the line's own names: `let rep: Text[] = []; loop w in
  word_count { if word_count[w] > 1 { rep = rep + [w]; } }`.
- **`println!` with `rep.join(" ")`.** The macro's hint copied the call, the next stop. Its values now write
  `.join(sep)`, `.to_uppercase()` and `.to_lowercase()` as `join(rep, " ")`, `upper(s)` and `lower(s)`.

## 2026-12-09-1

The front end, on `1.21-dev`; not a release. No program changes how it compiles or runs; hints only. From a model
tester's Pascal series.

- **An `end` that also closes loops the model wrote ahead.** The model turned `for i := 1 to n - 1 do`, `for j := 1
  to n - i do` and `if ... then begin` into three Aether lines, each ending in `{`, ahead of the build (round 1113).
  The Pascal loops had no `begin`, so the one `end;` below them closes all three blocks, but it was told as a single
  `}`, and the two loops' braces were left to fail at the program's end. An `end` now also closes the blocks the
  program's own Aether lines opened above it when the `end` sits deeper than they do and the next line is indented
  back out of them: "in Aether, line 45 is `} } }`. Its `end` also closes the blocks of lines 40 and 39, as line 47
  is indented back out of them."

## 2026-12-08-24

The front end, on `1.21-dev`; not a release. No program changes how it compiles or runs; hints only. From a model
tester's Pascal series.

- **A `begin` told to go and put back as `{`.** Told "line 8 goes: line 7's `{` opens the block, as this `begin`
  did.", the model wrote `{` in its place (round 1084). That parses as a second block, and the error moved on to
  line 9, with the extra brace left to break the function's end later. A lone `{` right below a line that ends in
  `{` is now told to go, ahead of the later error it does not cause: "in Aether, line 8 goes, with nothing in its
  place: line 7's `{` opens the block already, and a second `{` would need a second `}`." The hints for a stray
  `begin` or `end` say "with nothing in its place" too.

## 2026-12-08-23

The front end, on `1.21-dev`; not a release. No program changes how it compiles or runs; hints only. From a model
tester's Pascal series.

- **A function's `begin` left behind.** Told "lines 7 to 9 are `fn FindItem(name: Text) -> Int {`", the model
  replaced lines 7 and 8 and kept line 9's `begin` (round 1083), which was then told as `{`, a second brace. A lone
  `begin` right below an Aether line that ends in `{` is now told to go: "in Aether, line 8 goes: line 7's `{`
  opens the block, as this `begin` did."
- **A told range names its last line** when that line is a lone `begin` or `end`, the line a model left behind
  twice (rounds 1079 and 1083): "lines 7 to 9 are `fn FindItem(name: Text) -> Int {`. Line 9's `begin` is its
  `{`.", and "Line 6's `end` is its `}`." for a record.

## 2026-12-08-22

The front end, on `1.21-dev`; not a release. No program changes how it compiles or runs; hints only. From a model
tester's Pascal series.

- **A record's `end;` left behind.** Told "lines 1 to 6 are `type TItem { ... }`", the model replaced lines 1 to 5
  and kept the `end;` (round 1079), which drew only "a block ends with `}`". A top-level `end` just below a
  one-line Aether `type` is now told to go: "in Aether, line 2 goes: the record above it is Aether's `type` now,
  which its `}` closes, so this `end` has nothing to close."

## 2026-12-08-21

The front end, on `1.21-dev`; not a release. No program changes how it compiles or runs; hints only. From a model
tester's Pascal series.

- **A Pascal program is told line by line in Aether's words**, as Perl, Dart, Lua and the others already were.
  Its errors spoke of tokens, and the model mended by the token (round 1078 pasted the hint's template,
  `TItem { field: Type; }`, over its record). Now the line the parser stops at is told whole:
  - a `type` record, also one mended part way;
  - a `const` array, whose unused slot at 0 keeps its indexes as written;
  - the `var` section: names a function reads stay at the top, and the rest become `let` where they are first
    set. An array of records grows by one where `Inc(n)` counts one more.
  - a function's head, where `Result` becomes `result`, given back with `ret result;`;
  - the main `begin ... end.` as `fn main() -> Void {`;
  - the statements: `if`/`else` chains, `for ... to`, `while`, `repeat ... until`, `Val`, `Inc` and `Dec`,
    `writeln` and `write` in `fx`, `Pos`, `Copy`, `Length`, `High`, `div` and `mod`;
  - each `end` as the braces it closes.

  A note counts the lines still Pascal and the forms they need. Following the hints alone, four Pascal programs
  (three from the series, one written for the test) reach a program that compiles and prints what the Pascal
  would.

## 2026-12-08-20

The front end, on `1.21-dev`; not a release. No program changes how it compiles or runs; hints only. From a model
tester's Pascal series.

- **Pascal's `uses SysUtils;`** was "missing operator or `=` between `uses` and `SysUtils`?", with a hint on two
  expressions that the model took at its word (`uses; SysUtils;`, then "this expression has no effect."); both
  forms are now "Aether has no `uses`.", told to delete the line.
- **A Pascal record**, `TItem = record` under `type`, is no longer taken for Lua ("this is Lua: in Aether the line
  is `TItem = record;`"): Lua's line hints leave a program with Pascal's `begin`, `end.`, `uses`, `program` or
  `:=`.

## 2026-12-08-19

The front end, on `1.21-dev`; not a release. No program changes how it compiles or runs; hints only. From the
1.2 board's failing programs, walked along their hints.

- **A width outside a print**, Pascal's `ret int_to_text(c):2;`, was "missing operator or `=` between `)` and
  `:`?"; it is now "a width `:N` belongs in a print argument only.", and when the operand is a Text the hint
  tells the line with the padding built, `repeat(" ", 2 - length(int_to_text(c))) + int_to_text(c)`, with `"0"`
  for zeros.
- **Swift's array of tuples**, `let edges: [(Int, Int, Int)] = ...`, was "missing operator or `=` between `[`
  and `(`?"; it is TYPE-002, "`[(Int, Int, Int)]` is not an Aether type: an array is `T[]`, and an array element
  cannot be a tuple.", with the record, `Pair[]`, and how its tuples and reads are written.
- **A builtin's signature pasted as a line**, `get(m: Map[Text, T], k: Text, default: T) -> T`, was told "no
  named values in a call" when a parameter's type held a comma; it gets the signature hint, as the others do.
- **A bare `@post` or `@pre`**, with its condition on no line, had no hint; it is told to write the condition on
  the same line, `@post result >= 0` (`result.0 <= result.1` for a tuple) or `@pre n > 0`.

## 2026-12-08-18

The front end, on `1.21-dev`; not a release. No program changes how it compiles or runs; hints only. From a model
tester's round 1059, the OCaml program being mended along its hints.

- **`let () =`** had TUP-001's headline for a call that is not a tuple function; it is now "`let () =` binds no
  names, so it destructures nothing.", and outside an OCaml program the hint says that a call whose value goes
  unused is a statement on its own and that a program's entry is `fn main() -> Void { ... }` (an OCaml program
  keeps its own hint, the entry line and the `}` after the last).
- **The note on an OCaml program's other lines** asked for `type Pair { k: Text; v: Int; }` wherever `fst`,
  `snd` or a fold was left, even with a `Pair` declared; it now names the declared record's fields: "`fst p` is
  `p.a` and `snd p` is `p.b`".

## 2026-12-08-17

The front end, on `1.21-dev`; not a release. No program changes how it compiles or runs; hints only. From a model
tester's rounds 1056 and 1058, the OCaml program being mended along its hints.

- **A parameter of tuples**, `fn max_by(xs: (Text, Int)[], best: (Text, Int))`, was told the record and "`Pair`
  here", though the parameter is an array of them; it is told `Pair[]` there, and a parameter, field or array
  of tuples is told how its tuples and reads are written: `new Pair { a: x, b: y }`, `.0` and `.1` as `.a` and
  `.b`, and `let (x, y) = t;` as typed `let`s.
- **OCaml's fold into pairs**, told to declare `type Pair { k: Text; v: Int; }`, now takes the field names of a
  `Pair` the program declares already (round 1058's came from TUP-001's `a` and `b`), and says it is declared,
  so the program never holds two.
- **A `match` whose last arm is told `} else { ... }`** no longer adds "and a `}` closes the chain after its last
  arm": the arm closes it, and round 1056 rightly added none.

## 2026-12-08-16

The front end, on `1.21-dev`; not a release. No program changes how it compiles or runs; hints only. Each stop
below is from the 1.2 board's failing programs walked along their hints, where the hint told no line to write.

- **An array of tuples**, `let guests: (Int, Bool, Bool, Bool)[] = [(20, true, false, false), ...]`, was told
  the record type and `Pair[]` alone; six programs stopped there with their literals and `let (a, b) = xs[i];`
  lines still tuples. The hint now writes each part: a tuple it holds is `new Pair { a: x, b: y, ... }`, `.0`
  and `.1` are `.a` and `.b`, and `let (x, y) = t;` is `let x: Int = t.a; let y: Bool = t.b;`. Followed by
  hand, the first of them compiles and prints its answer.
- **`let (mut val, mut state) = term(state);`**, Rust's `mut` in a destructuring, was "expected ')' to close
  tuple destructuring pattern" with no hint (four stops); it is "a name in `let (a, b) = ...` takes no `mut`",
  with the line without them.
- **`let (v, ok) = get(memo, n, 0);`** was told only that `get` returns no tuple; the line is told as
  `let ok = has(memo, n); let v = get(memo, n, 0);`.
- **`fn line_value -> Real {`**, a method with no parameters written without `()`, was "expected '(' after
  function name" with no hint; the line is told with its `()`.
- **`toon_get_int_or(cap_node, 0)`**, the field's node and a fallback, was told to "drop the fallback and use
  the 2-argument form", which takes a key it does not have (three stops); the hint now names both readings:
  `toon_get_int_or(root, "cap", 0)`, or `toon_int_value(node)` for a node taken with `toon_key`.
- **`use` with no module name** (a sentence at the top of the file, four stops) and **`mod` with none** had no
  hint; each now says what the line takes and to delete it otherwise.

Walked again, 361 of the 542 programs compile after their hints (355 on `2026-12-08-15`).

## 2026-12-08-15

The front end, on `1.21-dev`; not a release. No program changes how it compiles or runs; hints only.

- **OCaml programs** are told line by line, as Perl's, Dart's, R's, Haskell's, C's, Python's, Lua's, Scala's,
  Julia's and Elixir's are. A model tester's round 1049 had mended `let counts = Hashtbl.create 16` into
  `Hashtbl.create; 16;` after the generic "missing operator ... or a `;`" hint, and round 1050 stopped there on
  "this expression has no effect". A program with three OCaml marks or more (or one `Printf.printf "fmt" a b`) now
  gets its line in Aether's words: `let () =` as `fn main() -> Void {`, `let [rec] f a b =` as an `fn` head with a
  note when a parameter is a function the body calls, `ref`, `incr`, `:=` and `!r`, `Hashtbl.create`,
  `replace`, `find_opt` with a default, and `fold` into a `Pair` record type, `match` on a split or a list as an
  `if` chain on its length, `int_of_string_opt` pairs as `try_parse_int`, `List.iter (fun x -> ...)` as `loop`,
  `List.sort` over pairs as `sorted_by_desc(sorted_by(...))`, a `(fun ...)` argument dropped from a call, and
  `Printf.printf` as `fx { printf(...); }`; the first hint also lists the program's other OCaml forms once.
  Walked from round 1050's program, with its two-function comparison mended by hand, every line is told and the
  program compiles and runs.
- **`let rec f a b =`**, OCaml's recursive function head, was "missing operator or `=` between `rec` and `f`?";
  it is now "a function is not a `let` in Aether", told as the `fn` line, as `let f a b =` already was.

## 2026-12-08-14

The front end, on `1.21-dev`; not a release. No program changes how it compiles or runs; hints only.

- **`index_of(s, x, start)`**, a start as Python's `find` and JavaScript's `indexOf` take one, was told only the two
  signatures: six programs of the 1.2 board's failures stopped there. A `let` or an assignment whose value is the
  call is told searching the rest and adding the start back, which keeps `-1` for none: `let end: Int =
  index_of(text[start..], "\""); if end >= 0 { end = end + start; }`. Walked, five of the six then compile.
- **OCaml's list, `[ "a"; "b"; "c" ]`**, was "Expected ']' to close `[v; n]`" with a hint that told no line (a model
  tester's round 1045). A literal with two `;`s or more between its own items is told with commas, its first line
  word for word, and a literal over several lines names the lines that take them.

## 2026-12-08-13

The front end, on `1.21-dev`; not a release. No program changes how it compiles or runs; hints only.

A model tester's round 1040, walked ahead on `2026-12-08-12`, took two runs where one would do, and the second
hint's line then stopped the program:

- **`ret float64(sorted[n/2])`** was told `ret real(sorted[n/2])`, and its next run named the `/`: the hints that tell
  a name's line in Aether's words (`float64`, `float32`, `int_to_string`, `Int.MAX`, ...) write an index's `/` as `div`
  on that line, `ret real(sorted[n div 2]);`.
- **`buckets[m/10*10] += 1;`** on a `Map[Int, Int]` was told `buckets[m div 10*10] += 1;`, which stops on a new key
  (AETH-RUNTIME-MAP-KEY). A `+=` or `-=` on a map of Int or Real values is told `buckets[m div 10*10] =
  get(buckets, m div 10*10, 0) + 1;`, "a new key starts at 0", as the `++` hint already was.
- **`buckets[m/10*10]++`** was told `get(buckets, m/10*10, 0)`, a Real key: an Int key's `/` is `div` there too.
- Fixtures `diag/go_float64_index_div_fail`, `diag/map_int_key_div_increment_fail` and
  `diag/map_int_key_div_minus_fail`; `diag/go_index_increment_div_fail` updated.

The walk over the benchmark's own failures is unchanged: 349 of the 542 walked programs compile.

## 2026-12-08-12

The front end, on `1.21-dev`; not a release. No program changes how it compiles or runs; hints only.

A model tester's second Go series (rounds 1008 to 1031), on D121's Int keys and D122's arrays, met lines told only a
general shape. Walked ahead of the tester's rounds to a run, each now gives the line.

- **Go's three-clause `for`** was "a loop is `loop x in xs { ... }` over a list or `loop i in 0..n { ... }`": `for i := 1;
  i < len(a); i++ {` is told `loop i in 1..length(a) {`, `i <= 10; i += 2` `loop i in 0..11 step 2 {`, a countdown `for
  i := n; i >= 1; i-- {` `loop i in n..0 step -1 {`, and a compound test, `for j := i; j > 0 && a[j] < a[j-1]; j-- {`, a
  condition loop with `let j = i;` above it and `j = j - 1;` as the body's last line.
- **A parallel assignment**, `a[j], a[j-1] = a[j-1], a[j]` and `a, b = b, a + b` (Go's and Python's), was "missing
  operator or `=` between `]` and `,`": a swap goes through `let tmp = ...;`, two new values through `next0` and
  `next1`.
- **Go's signature after `fn`**, `fn median(xs []int) float64 {` (the `func` hint's "take `fn` too" followed), stopped
  at "expected ':' after parameter name." with no hint: it is told `fn median(xs: Int[]) -> Real { ... }`.
- **Go's `copy(sorted, xs)`** got Pascal's slice hint: an array is a value, so `sorted = xs;` copies it.
- **`make(map[int]int)`**, Java's `Map<Integer, ...>` and Swift's `[Int: ...]` were left without a type (the foreign
  type reader knew Text keys only): `let buckets: Map[Int, Int] = {};` (D121).
- **`buckets[m/10*10]++`**: a `/` or `%` in the index stopped the increment's hint; it is `buckets[m/10*10] =
  get(buckets, m/10*10, 0) + 1;`.
- **`sort.Slice` on two keys** whose `return`s were already `ret` was told a `sort_key` field "set to `ret x.Minutes`":
  `entries = sorted_by_desc(sorted_by(entries, "Name"), "Minutes");`.
- **A `/` in an index or an Int map key**, Go's integer quotient, was "write `a div b` ... or trunc(x)" (and nothing for
  a key): the line with `div`, `ret real(sorted[n div 2-1] + sorted[n div 2]) / 2.0;`, once per line.
- A slice with neither bound, `sorted = xs[..];`, now quotes its own line without the `[..]`
  (`line 5 is \`sorted = xs;\``) where it gave a placeholder `let ys = xs;` (round 1017).
- `let m, err = strconv.Atoi(parts[1])`, Go's pair after the `:=` hint's "each is a `let`", is told
  `let (m, ok) = try_parse_int(parts[1]);` and `if !ok { ... }`; any `let a, b = f(x)` is told its own names
  and value, where the hint was `let (a, b) = f();` (a Go walk ahead of round 1019).
- Go's `var` and a statement's `++` or `--` name the function's later lines with the same form: "Line 4 is
  `let all: Int[] = [];` and line 6 `let keys: Int[] = [];`.", "Lines 10 and 12 use `++` or `--` too", as `:=`
  and `return` already did.
- Fixtures: `diag/go_let_pair_atoi_fail`, `diag/go_var_more_lines_fail`, `diag/go_increment_more_lines_fail`,
  `diag/slice_no_bounds_assign_fail`, `diag/go_for_three_clause_fail` (and `_down`, `_step`), `diag/go_for_condition_fail`,
  `diag/parallel_assign_swap_fail`, `diag/parallel_assign_two_fail`, `diag/go_fn_signature_after_fn_fail`,
  `diag/go_copy_fail`, `diag/go_make_map_int_fail`, `diag/go_index_increment_div_fail`, `diag/go_sort_slice_ret_fail`,
  `diag/index_real_div_line_fail`, `diag/map_int_key_div_fail`, and the walked program, `basic/go_minutes_buckets_pass`.

The walk over the benchmark's own failures is unchanged: 349 of the 542 walked programs compile, on 1.2 and here.

## 2026-12-08-11

**Release `1.2`** (D75, D120): declared by the owner on 2026-12-08 and tagged `1.2`; `--version` prints
`Aether Compiler Version: 2026-12-08-11 (1.2)`. It carries the 133 languages `2026-12-04-7` to `2026-12-08-11`: all of `main` on that date.
Under D75 as amended on 2026-11-28, D119 makes a record type declared below a top-level statement known above it, so a Real field read
through it prints as a Real; D121 adds Int map keys; D122 makes an array parameter that a function writes and never returns the caller's
array, reversing D8's value semantics for that case: for a nested function that appends to its host's parameter, which ran under 1.1,
that is a freeze break the owner accepted, the first to change a program's output (the caller's array grows; under 1.1 it did not); D123 makes a slice write go through; and D120 accepts as a set the changes of `2026-12-04-7` to `2026-12-08-11` with no row of
their own, among them four forms that compiled and always stopped at run time, now refused with a coded error. KPI S reads by paired replay, as at 1.1: of 274
archived first attempts, 242 graded passes as archived and 217 on the release binary (216 on 1.1), 9 moving to a pass and 34 from one, all 43 moves
waived and none unwaived; its `bench/results/instrument_log.csv` row is logged right after the tag. D124's board, 1.1 against this binary
(`bench/results/ver_ab_20261208`): 4,380 paired tasks over five hosted models, first try 84.4% to 85.3% (+0.94 points [-0.07, +1.96]) and after repair 93.8% to 94.6% (+0.80 [+0.16, +1.44]), most of it Gemma's; re-graded on the other build, no attempt that passed on 1.1 fails on the candidate and none that fails on it passes on 1.1. Known at the tag (`docs/releases/1.2.md`): the six items known at 1.1, unchanged.

The front end and the engine (pscal-core), on `1.11-dev`; not a release. Programs change how they compile and run,
by the owner's decisions D121, D122 and D123 of 2026-12-08, with the fixes their replay over the archived attempts
turned up (an array or a map with a single value, a dropped result, two uncoded stops).

- **A map may have Int keys: `Map[Int, T]` (D121).** `let counts: Map[Int, Int] = {};`, `{1: "one", 2: "two"}`,
  `m[k]`, `m[k] += 1`, `get`, `has`, `remove`, `length`, `loop k in m` and `keys(m)` (an `Int[]`, in insertion order)
  all take the Int itself; a missing key's error names it unquoted. Int and Text keys never mix: a Text key into an
  Int-keyed map, or a `Map[Int, T]` where a `Map[Text, T]` is declared, is TYPE-001, and `int_to_text(u)` as the key
  of an Int-keyed map is told "the key is the Int itself". Other key types (`Map[Real, T]`) stay TYPE-001. The engine
  keeps Int keys as their decimal text (pscal-core's map builtins) and gives `keys` back as Ints.
- **An array parameter that a function writes and never returns is the caller's array (D122; reverses D8's value semantics for that case).** `swap(xs, i, j)`,
  a quicksort through it, `push(stack, x)` in a `Void` helper, `fill(row, v)` and a nested function writing its
  host's array now change the caller's array, where they were ARR-001 errors ("the caller keeps its own copy"). It
  follows calls (a function that passes its parameter to one that writes it), methods (`Stack.pushAll(s, a)`) and
  recursion; an argument that is not a variable (`f([1, 2])`, `f(make())`) is written into a temporary. A function
  that returns the array (`xs = f(xs)`) still works on a copy, as before. ARR-001 stays for the cases the decision
  leaves alone: a write in a `@pure` function, a map parameter, and a module's function. A `par` loop that passes
  `xs[i]` to such a function is refused (PAR-001: each worker has its own copy, so the write would be lost), with the
  record route as its hint; a `par` loop passing a global array to one is the race error it already gave for a
  direct write. A `loop x in xs` whose body calls a function that writes `xs` is LOOP-001, as a direct write is.
- **A write to a slice goes through: `a[lo..hi] = ys;` replaces those elements (D123).** `xs[0..2] = [9, 8];` and
  `self.data[low..high] = left;` now change the array, where they ran and left it as it was behind an ARR-001 warning
  (`2026-12-05-26`); a Text's, `t[0..1] = "J";`, which was SYN-001, writes too. The value may be longer or shorter than the part it replaces; bounds outside the array
  are ARR-003 as a slice read's are. A slice whose bounds hold a call, and `+=`/`-=` on a slice, keep the warning.
- **A `let` bound to what a function returns from its changed array, and never read, is ARR-001.** A function that
  returns its array parameter keeps value semantics (D122), so its changes are in the array it returns. The
  benchmark's quicksorts that return `xs` bound their recursive calls to `let left: Int[] = quicksort(xs, lo, p - 1);`
  and never read `left`: before D122 they stopped on ARR-001 at `partition`'s write, and with it they printed a
  half-sorted list. Now: "`left` holds the array quicksort() returns, and nothing reads it ... Reassign instead:
  `xs = quicksort(xs, ...);`", as a call statement that drops the array already was.
- **An array compared with a single value is TYPE-001 at compile time.** `loop queue < 0 {` and `q == 0` with
  `q: Int[]` compiled and stopped at run time with the backend's uncoded "Operands not comparable for operator '<'.
  Left operand: ARRAY" (1.1 too); now "`<` compares an Int[] with an Int, and an array never compares with a single
  value. Compare its length (`length(queue) < ...`) or one of its elements (`queue[i] < ...`)."
- **`sorted(m)` of a map is TYPE-001 at compile time** (a model tester's round 1005, Python's `sorted(dict)`): it
  compiled and stopped at run time (AETH-RUNTIME-ARG-TYPE), and in a typed `let` the error said only that the value
  is a Map. Now "sorted() takes an array, and `totals` is a Map[Text, Real]. Its keys in order are
  `sorted(keys(totals))`; its values in order, `sorted(values(totals))`."
- **A missing Int key stops with AETH-RUNTIME-MAP-KEY**, as a Text key does; it was printed uncoded.
- **A `type` declared inside a function no longer hides the other types' method tables** (engine). It emitted every
  class's table into that function's code and marked them done, so a type with methods declared at the top was set
  up only when that function ran: `new UF { ... }` above the call stopped with the uncoded "Global 'uf_vtable' not
  found in symbol table" (1.1 too). It now emits its own table only.
- **The engine's method calls read their parameters from the right place.** A call through a method's vtable read
  each argument's by-value or by-reference mode one parameter off (it did not count `myself`), so a by-reference
  parameter of a method failed at run time; under D122 every method writing an array parameter would have.
- Fixtures: `basic/arr_param_*_pass` (the three ARR-001 error fixtures are now pass fixtures, with
  `arr_param_by_ref_pass` and the par-loop record route), `diag/arr_param_*_fail` (`@pure`, module, par loop,
  par global, foreach growth), `basic/slice_assign_writes_pass` (the old warning fixture),
  `diag/slice_assign_compound_warn_pass`, `diag/slice_assign_bounds_fail`, `map/map_int_keys_*`,
  `diag/map_field_empty_default_fail`, `diag/arr_param_dropped_result_fail`, `diag/compare_array_scalar_fail`,
  `diag/sorted_map_let_fail`, `builtins/sorted_map_fail`, `map/map_int_key_missing_fail`, `basic/nested_type_beside_methods_pass`. `lower/nested_fn_assign_param_pass` prints the grown array's length as 3 (2 before: the nested function's append reached the host's copy only).
  The experiment arms in `tests/experiments/arr_params.aether` print the caller's array as written.
- Training: the five repair drills of `2026-10-20-5` that taught returning a written array parameter
  (`repair_array_inplace_mutation`, `repair_sort_helper_mutates_param`, `repair_arrvalue_heap_sort_void`,
  `repair_arrvalue_reverse_void`, `repair_arrvalue_grid_mark_void`) now run as written and print their expected
  output, so the corpus gate failed them as obsolete; they are deleted from `training/seed_repair_pairs*.json`.
- The guides (stamps `2026-12-08-1`), the spec, the manual and the surface registry (`map_int_key` is now
  `map_real_key`) say so. The replay waiver for `cs_nqueens__36a6031b` is dropped: it passes now.

## 2026-12-08-10

The front end, on `1.11-dev`; not a release. No program changes how it compiles or runs; hints only.

A Python reader, for a model tester's Python series (rounds 977 to 987), where `def` was told
"this one is `fn main() -> Void { ... }`", a `for` line "a loop body is written in braces", and nothing said where a
block's `}` goes.

- **A Python program's line is told in Aether's words** (`src/aether/py_hints.c`), as the C, R, Haskell and other
  readers tell theirs: `def main():` is `fn main() -> Void {` with the line its `}` goes after; a short block is told
  whole on one line (a `for` with its body, an `if`/`elif`/`else` chain, a `while`); `x = e` is `let x: T = e;`, the
  type read from the program (`totals = {}` filled with `totals.get(region, 0.0) + qty * price` is
  `Map[Text, Real]`); a `try:`/`except ValueError:` around `int(...)` is `try_parse_int` with an `if !ok { ... }`;
  `print(f"{x:.2f}")` is `fx { println(..., format_float(x, 2)); }`, Python's spaces kept; `max(m, key=lambda r:
  (m[r], ...))` is a loop over the sorted keys; `if __name__ == "__main__": main()` is `main();`.
- **A program mended part way is still read as Python**: a head already in braces with no `}` is told where its `}`
  goes, the line where Python's indentation ends it; a `let` or a `loop` head with Python's words in it
  (`let region: Text = parts[0].strip()`, `loop region in sorted(totals) {`) is told whole; an `else:` after a mended
  `if c {` is `} else {`; at the end of the file every `}` still missing is named.
- **A block left open above a line is told where its `}` goes**, by Python's indentation, and only as many as the
  program's `{`s outnumber its `}`s: `def_inside_open_blocks_fail`'s "the blocks opened at lines 3, 5 and 8 are
  still open" is now "a `}` as a new line after line 9 closes line 8's block, ...".
- Fixtures `py_*_fail` (22 new). `loop_colon_body_fail`, `if_colon_fail`, `else_in_open_if_body_fail`,
  `elif_python_shape_fail`, `while_colon_body_fail`, `loop_range_call_colon_fail`, `def_inside_open_block_fail`,
  `def_inside_open_blocks_fail` and `nested_fn_margin_open_blocks_fail` now expect the reader's words, which tell
  their blocks whole or with their `}`.

Round 977's program, followed hint by hint from its own state and from the tester's states of rounds 981, 982, 985
and 986, compiles and prints the task's output; so does a second Python program with functions, a `while` and an
`elif` chain, but for its last bare assignment, told generically.

The walk over the benchmark's own failures is unchanged: 320 of the 542 walked programs compile.

## 2026-12-08-9

The front end, on `1.11-dev`; not a release. No program changes how it compiles or runs; hints only.

The benchmark's own failures, a ninth batch, over the same walk.

- **`fn new(...) -> T` inside its `type`**, called as `new T(3)` or `T.new(3)`, was told "Aether has no constructor
  methods"; it is now told the lines to move after the type's `}` as a top-level function, `fn make_t(...) -> T {`,
  and each call by that name (`fn_new_ctor_fail`). A `fn new` that returns anything else keeps the old hint.
- **A grid of rows written as Text declared `Text[][]`**, `let grid: Text[][] = ["..#", "#.."];`, was told once for
  the binding and once for each row; it is now told once, its line with `Text[]`, since `grid[r][c]` still reads one
  character (`text_rows_grid_fail`, `text_rows_one_line_fail`). The same grid passed to a parameter declared
  `Text[][]` is told the function's header with `Text[]` (`text_rows_param_fail`).

Following each hint as written, 320 of the 542 walked programs now compile, against 313 on `2026-12-08-8`.

## 2026-12-08-8

The front end, on `1.11-dev`; not a release. No program changes how it compiles or runs; hints only.

The benchmark's own failures, an eighth batch, over the same walk.

- **A value as a body's last line**, `real(self.qty)` before the `}`, was told to add a final `ret` above the `}`,
  or `ret <expr>;`; it is now told its line with `ret`, `ret real(self.qty);` (`tail_call_ret_fail`,
  `tail_expr_ret_fail`). A last line that assigns is not told so (`tail_assign_not_value_fail`).
- **A builtin's signature pasted as a line**, `index_of(xs: T[], v: T) -> Int` as the builtin list writes it, was
  told "no named values in a call"; it is now told what the line is, to delete it or call the builtin with values of
  the program's own for its parameters (`sig_index_of_fail`, `sig_read_lines_fail`).
- **A `loop` written as an argument**, `println("items:", loop item in chosen { print(" ", item); });`, is told its
  line as `print("items:"); loop item in chosen { print(" ", item); } println("");` (`loop_arg_fail`,
  `loop_arg_nl_fail`).

Following each hint as written, 313 of the 542 walked programs now compile, against 300 on `2026-12-08-7`.

## 2026-12-08-7

The front end, on `1.11-dev`; not a release. No program changes how it compiles or runs; hints only.

The benchmark's own failures, a seventh batch, over the same walk.

- **Hints that named one change now tell the line.** A field used bare inside a method, `ret qty * unitPrice;`, was
  told "write `self.qty`"; it is now told its line with every bare field written through `self`, `ret self.qty *
  self.unitPrice;` (`self_member_line_fail`; `method_bare_field_fail` follows). `string_bool(ok)` and its kin are told
  the line with the value joined as Text, `println("ok = " + ok);` (`bool_text_line_fail`); `int_to_string`,
  `real_to_string`, `float64` and `float32` are told the line with Aether's name; `Int.MAX` and `Int.MIN` are told
  the line with the limit written out (`int_max_line_fail`). Each fixes the line's other such names too.
- **A top-level `printf(...);`** alone on its line is told that line inside `fx { ... }` (`printf_top_line_fail`); a
  `printf` in a function gets the hint `println` already had, its own line in an `fx` block.
- **`fn main` beside top-level statements** is told the line to add, `main();` as the line after the file's last
  (the manual's example follows).
- **The C reader** no longer counts an Aether `fn` header's `->` as a sign of C (`fn_arrow_not_c_fail`), and counts
  a C cast, `(int)x`, instead.

Following each hint as written, 300 of the 542 walked programs now compile, against 286 on `2026-12-08-6`.

## 2026-12-08-6

The front end, on `1.11-dev`; not a release. No program changes how it compiles or runs; hints only.

The benchmark's own failures, a sixth batch, over the same walk, and a reader for C.

- **A program written as C.** A model tester's C series (rounds 952 and 953) wrote the R series' task the way a
  hurried model with C habits would: `struct Total { char name[16]; double sum; int count; };`, global arrays of it,
  a `find` helper over `struct Total *` that appends a missing name, a `qsort` comparator, `strtok`, `strtol` checked
  by `*end != '\0'`, `->` updates and `printf`. Past its `#include` lines, none of its lines was told its Aether. Each
  is now told in Aether's words: a `struct` as `type Total { name: Text; sum: Real; count: Int; }`
  (`c_struct_fail`); the `find` helper as a function that hands back the index, -1 when the name is missing
  (`c_find_helper_fail`), and its caller as the `find` and the append (`c_find_call_fail`); the comparator left out,
  with each `qsort` told `sorted_by_desc(sorted_by(xs, "name"), "sum")` (`c_qsort_cmp_fail`); `int main(void)` left
  out with its `return 0;` and its `}` (`c_main_fail`); a `const char *sales[] = {...}` over four lines as one
  `let sales: Text[] = [...]` (`c_array_init_fail`); the `strtok` run and its check as `split` and a length test
  (`c_strtok_fail`); `strtol` and its end check as `try_parse_int` and its flag (`c_strtol_fail`); `t->sum += q *
  pr;` as the array's element (`c_arrow_fail`); a `for` loop as `loop i in 0..n` (`c_for_printf_fail`); and a
  `printf` kept as written inside `fx { ... }`, since Aether's `printf` takes C's formats, with `(int)x` as `int(x)`
  (`c_cast_fail`). `const int limit = 5;` keeps its `const`. Following each hint as written, the round-953 program
  compiles and prints its regions, top region, most units and skipped lines.
- **A bare `ret;` in a function that returns a value.** After another `ret` it is told to delete the line, which is
  never reached (`ret_bare_after_ret_fail`); inside a loop it is told `continue;` for the loop's next turn, and
  `break;` to leave the loop (`ret_bare_loop_fail`).
- **A local or a parameter named like a top-level `const`.** It was told "pick a new name"; it is now told the
  declaration with a name the program does not use, `let limit2: Int = 5;` or `fn grow(size2: Int) -> Int {`, and the
  lines to rename it in (`const_rename_local_fail`, `const_rename_param_fail`).
- **A record literal written with `=`.** `name = "rex",` is told `name: "rex",`, and the literal's other lines that
  take `:` the same way (`record_eq_lines_fail`).
- **A hint given while the parser's first pass is muted.** The forward-declaration pass reads the top-level lines
  with stderr muted; a line reader's hint given there counted as already given, so the real pass's error on the same
  line printed none. It no longer counts (the C reader's four-line `const char *sales[]` was the case found).

Following each hint as written, 286 of the 542 walked programs now compile, against 271 on `2026-12-08-5`.

## 2026-12-08-5

The front end, on `1.11-dev`; not a release. No program changes how it compiles or runs; hints only.

The benchmark's own failures, a fifth batch, over the same walk.

- **The line as written, with its value.** `ms = mstream_from_text(t);` with no `let` was told `let ms: MStream =
  ...;`, which lost the value; it is now told `let ms: MStream = mstream_from_text(t);`, the value as written, unless
  that value is another language's `null` or `array(...)`, whose own hints follow (`bare_assign_value_fail`).
  `if region in regions {` on a list was told `contains(xs, v)`; it is now told its own line, `if contains(regions,
  region) {` (`in_contains_line_fail`). `let msg: Text = "event ", i, ": ", e;`, print's commas in a value, is told
  the parts joined with `+` (`comma_join_text_fail`), and `string_bool(ok)` and `bool_str(ok)` are told `"" + b`
  (`bool_text_alias_fail`).
- **Names declared twice.** A local declared again in the same scope had no hint; it is now told the line of the
  first and the assignment that changes it, `total = current;` (`local_redeclared_assign_fail`). `let i: Int = 0;`
  above `loop i in 0..n {` was told "pick a new loop variable name"; it is now told the loop's header with a name the
  program does not use, `loop i2 in 0..n {`, and the lines of its body to rename it in (`loop_var_rename_fail`; the
  manual's example follows).
- **`@pure` in the wrong place.** Above a `type` it had no hint and is now told to delete the line
  (`annot_above_type_fail`); as the first line of a body it is told that line to delete and the `fn` to put it above
  (`annot_in_body_fail`); `-> Int[] pure {` is told `@pure` on the line above and the header without the word
  (`fn_header_pure_fail`).
- **Prose above the program.** A sentence with Markdown emphasis, a heading alone on its line, a sentence with a `;`
  between its clauses, and a sentence that opens with `use "league"` are each told to delete the line (`prose_*`).

Following each hint as written, 271 of the 542 walked programs now compile, against 242 on `2026-12-08-4`.

## 2026-12-08-4

The front end, on `1.11-dev`; not a release. No program changes how it compiles or runs; hints only.

The benchmark's own failures, a fourth batch, over the same walk, which no longer pastes a hint's template (`x =
...;`, `if c { a } else { b }`) as if it were code.

- **A line the reply left out or added.** A lone name above the program (`program_text`,
  `mod_heap_sort_placeholder`) was told "assign it (`x = ...;`)"; it is now told to delete the line, or, when it is
  all the file holds, that it is not a program (`lone_name_top_fail`, `lone_name_file_fail`). `main`'s body whose
  `fn main() -> Void {` was lost, its closing `}` reported as closing nothing, is told the line to put it above
  (`main_header_lost_fail`).
- **Statements in an if-expression.** `let val: Int = if c { let dbl: Int = d * 2; ... } else { d };` was told
  "each branch is one value: `if c { a } else { b }`", or nothing at all in an `else`. It is now told the `if`
  statement that sets the value, built from its own branches, `let val: Int; if c { let dbl: Int = d * 2; val = ...;
  } else { val = d; }`, and `ret if ...` returns from each branch (`ifexpr_branch_let_fail`,
  `ifexpr_ret_branch_fail`).
- **Effects.** `let doc: ToonDoc = toon_parse_file(p); // a note` lost the declare-then-`fx` hint to its trailing
  comment, and `loop line in read_all_stdin() {` got the generic one; the second is now told to split the lines out
  in an `fx` block, under a name the program does not use yet (`fx_let_trailing_comment_fail`,
  `stdin_loop_header_fail`). `(value, valid) = try_parse_int(field);` with neither name declared is told the `let`
  that declares them (`tuple_undeclared_fail`).
- **`@pure` and field defaults with their lines.** A `@pure` function calling an unmarked helper was told "remove
  @pure from 'solve'": it is now told the line to add `@pure` above, or, when the helper has an `fx` block, the
  line of the caller's `@pure` to delete; `@pure fn main()` printing is told its `@pure` line, where it had no hint
  (`pure_helper_unmarked_fail`, `pure_helper_fx_fail`, `pure_main_fx_fail`; the manual's example follows). A field
  default that is not a literal is told its own line without it: `bands: Map[Text, Int];` starts empty, and `pos:
  Point = new Point();` gives its value where the record is made, `new Node { pos: new Point() }`
  (`field_default_empty_map_fail`, `field_default_new_fail`).

Following each hint as written, 242 of the 542 walked programs now compile, against 202 on `2026-12-08-3`.

## 2026-12-08-3

The front end, on `1.11-dev`; not a release. No program changes how it compiles or runs; hints only.

The benchmark's own failures, a third batch, over the same walk: hints that gave a template where the line itself
was known, and replies that hold more than one try.

- **The value in the line.** `let start = self.pos;` was told `let start: Int = ...;`, `const ROMAN: Int[] = [1000,
  900, 500];` `let ROMAN: Int[] = [...];` "the values as written", and `loop p in [0, 25, 50] {` `let items: Int[] =
  [...];`; a model that took the line as written lost the value, and 17 walks ended on a `...` copied from a hint.
  Each is now told the line with the value it had: `let start: Int = self.pos;`, `let ROMAN: Int[] = [1000, 900,
  500];`, `let items: Int[] = [0, 25, 50];` (`infer_fill_value_fail`, `const_array_fill_fail`,
  `loop_literal_fill_fail`, and seven fixtures whose hints now carry their values).
- **A list comprehension.** `let dp: Int[][] = [[0; m + 1] for i in 0..n + 1];` was told "start with an empty list
  and add to it in a loop, `ys = ys + [x];`", and a walk that took `ys` as written met `ys` not in scope. It is now
  told its own loop, `let dp: Int[][] = []; loop i in 0..n + 1 { dp = dp + [[0; m + 1]]; }`, with Python's
  `range(a, b)` as `a..b` and an `if` as a test in the loop (`comprehension_loop_fail`).
- **A function written twice.** Twelve walks stopped on "function 'main' is declared twice ...: rename one of
  them", most of them replies that hold the program more than once. A second `fn main` is now told that the source
  holds more than one try, with the lines of the earlier one to delete; the same function written again is told the
  same (`dup_main_fail`, `dup_fn_same_fail`).

Following each hint as written, 202 of the 542 walked programs now compile, against 163 on `2026-12-08-2`.

- **Haskell, two mended lines.** The model tester's round 939 took the earlier hint's `split(s, ",")` into the
  comprehension (`let [r, p, qs, ps] = split(s, ",")`), and the Haskell reader, not knowing Aether's call there,
  gave no hint; round 940 then dropped the tuple's parentheses (`[r, p, q, pr | ...]`). Both are now read as meant
  and told the comprehension's record and loop (`hs_split_call_fail`, `hs_comp_bare_tuple_fail`).

The diagnostic census (`tests/diag_census/2026-12-08-3`) moves no rate; one of its 1,853 sources, a `_fail` fixture
whose `let` had no type, is told its line with the value.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-08-2`.

## 2026-12-08-2

The front end, on `1.11-dev`; not a release. No program changes how it compiles or runs; hints only.

The benchmark's own failures, a second batch, over the same 567 failing first attempts. The first batch's walk (each
first error's hint followed as written, up to six times) still stopped most often on text that is not a program.

- **A sentence left in the source.** "Wait, that line is wrong. Here is the program:", `use "" is not needed here.`,
  "Aether source:" or the model's own reasoning on the first line was "missing operator or `=` between `Wait` and
  `,`?" with the generic hint (about 70 walks stopped there). A line with no code punctuation that opens with plain
  words and ends like a sentence is now "this line is a sentence, not Aether", told to delete it
  (`prose_line_fail`); `program main;` is "Aether has no `program` header" (`program_header_fail`), and `#Aether
  program` is told that `#` does not start a comment, as `# x` was (`hash_word_fail`).
- **A Markdown fence.** With the sentence gone, "```aether" on the next line was "unexpected token '`'" with the
  generic hint (36 walks). It is now "a Markdown fence is not Aether", told to delete it and the closing fence; a
  closing "```" after the program is told to delete that line (`md_fence_open_fail`, `md_fence_close_fail`).
- **`use "";`.** One model's opening line was "Error: unable to resolve module path ''." with no code and no hint
  (13 walks). It is now IMP-001, "`use \"\"` names no module", told to delete the line (`use_empty_fail`).

Following each hint as written, 163 of the 542 walked programs now compile, against 94 on `2026-12-08-1`; eight more
walks end in an empty file, replies that held no program at all.

- **Haskell's `let` block.** The model tester's Haskell series opened (round 935) with one `let` in `main`'s `do`
  block that binds six names, the later ones aligned under the first: `let sales = [...]` over four lines, then
  `parsed = [ ... ]`, `skipped = ...` and three maps. Only the first was read as a binding, and the sales list was
  told the generic `let sales: Text[] = [...];`; once it was Aether, `parsed = [...]` had no Haskell hint at all.
  Each aligned line is now a binding of its own with its `let` implied, and told its Aether line: the sales list
  whole, the comprehension as a record and a loop (`hs_let_group_fail`, `hs_let_group_next_fail`). A walk of the
  round's program, each hint followed as written, reaches a run that prints what was asked.

The diagnostic census (`tests/diag_census/2026-12-08-2`) moves no rate; one of its 1,853 sources, an archived
attempt that opens with a sentence, is told the new line.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-08-1`.

## 2026-12-08-1

The front end, on `1.11-dev`; not a release. No program changes how it compiles or runs; hints only.

The benchmark's own failures, a first batch: 567 distinct first attempts from the boards of 2026-12-02 and
2026-12-07 (`bench/results/ver_ab_20261202`, `q38_baseline_20261207`) fail with a coded compile error on today's
build, and these were the groups their repairs mended least.

- **A checked call's pair in one name.** `let doc: ToonDoc;` and then `fx { doc = try_toon_parse_file("fleet.json");
  }` was told "the assignment target is Int, but this value is a tuple. Take it apart first, `let (a, b) = f();`": a
  `ToonDoc` called Int, and no line that fits a name declared before the block (31 first attempts, 23 of them still
  failing after their repairs). It is now "`try_toon_parse_file` returns a pair, its value and a Bool, and `doc`
  holds one value", with the line `let (doc2, docOk) = try_toon_parse_file("fleet.json"); doc = doc2;` (in a `let`,
  `let (doc, docOk) = ...;`), and all 31 compile with it (`try_pair_assign_fail`, `try_pair_let_fail`). `(doc, ok) =
  f();` was told twice, once per parse of an `fx` block's body, and is now told once, with its own names: `let (doc2,
  ok2) = f(); doc = doc2; ok = ok2;` (`tuple_reassign_fail`).
- **An effect's value outside `fx`.** `let doc: ToonDoc = toon_parse_file(p);` got FX-001's generic hint, and 11 of
  its 34 first attempts kept the line through every repair. It is now told the guide's own line, `let doc: ToonDoc;
  fx { doc = toon_parse_file(p); }`; an assignment is told `fx { x = f(...); }`, and `if !file_exists(p) {` or `loop
  line in read_lines(p) {` the value taken in an `fx` block first and then the header with it (`fx_let_effect_fail`,
  `fx_header_effect_fail`). Of the 54 first attempts whose first error is FX-001, 46 compile after following their
  hints.
- **Three slips told as "missing operator".** `let lines: Text[] = fx { read_lines(f) };` (an `fx` block as a value;
  3 of 6 never mended), `(real(t) / 3.0).round_to(2)` (a method on a value) and `names: Text[] = [...]` (a
  declaration with no `let`) were "missing operator or `=` between ..." with the generic hint; each is now told its
  line: `let lines: Text[]; fx { lines = read_lines(f); }`, `round_to(real(t) / 3.0, 2)` and `let names: Text[] =
  [...];` (`fx_block_value_fail`, `method_on_value_fail`, `decl_no_let_fail`). Go's `x := 3` keeps its own message.
- **A local of another function.** `find(x)` reading `parent[x]`, where `parent` is a `let` in `main`, got SCOPE-001
  with no hint, or "declare it first with `let`: `let parent: Int = ...;`" (union-find, memo and grid programs, 7
  first attempts). It now says that `parent` is a local of `main` (line 32) and gives its `let` to move to the top
  level, above the functions that use it, where they share it and can change it (`scope_other_fn_local_fail`).

The diagnostic census (`tests/diag_census/2026-12-08-1`) moves no rate; 44 of its 1,853 sources are told the new
lines.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-07-29`.

## 2026-12-07-29

The front end, on `1.11-dev`; not a release. No program changes how it compiles or runs; hints only.

- **Haskell's lines told in Aether's words.** Ahead of the model tester's Haskell rounds, a program written in
  Haskell's form is now told, one line at a time, the Aether line it needs, as Perl, Dart and R lines are: imports and
  a `module` line are left out (maps, `split`, `try_parse_int` and `format_float` are built in); `main :: IO ()` and
  `main = do` go, and the lines of the `do` block are the program; a `splitOn` helper is left out and its calls told as
  `split(s, ",")`; a `--` comment becomes `//`; `let x = e` is told with its type. A comprehension with `let [a, b, c]
  = parts` and `Just q <- [readMaybe s :: Maybe Int]` becomes a record type and a loop with `try_parse_int`;
  `Map.fromListWith (+)`, `Map.fromList` and `foldl'` with `Map.insertWith` become loops over `get`; `mapM_` and
  `forM_` over `Map.toList m` loop over `sorted(keys(m))`, in Haskell's order; `maximumBy` and `minimumBy (comparing
  ...)` over a map or a list of records, `Down` and tuple keys included, keep the one GHC keeps (the last of the
  largest, the first of the smallest); `putStrLn $ a ++ show n`, `printf`, `when` and `unless` become `fx` prints; a
  top-level function of one equation, guards included, becomes an `fn`. Each hint ends with the count of lines still
  in Haskell and a note on the usual forms (16 `hs_*_fail` fixtures). Walk-aheads of three Haskell programs (loans by
  member, grades by student, sales by region) reach runs that print what the Haskell would, every step told the line
  it needs, and none of 2,014 programs in the fixtures, the replay set and the backlog gets a Haskell hint.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-07-28`.

## 2026-12-07-28

The front end, on `1.11-dev`; not a release. No program changes how it compiles or runs; hints only.

- **An R filter told as a loop.** Walked ahead of the model tester's R round 906, the line
  `ties <- names(totals)[unlist(totals) == best_total]` was told `let ties: Text = keys(totals)[values(totals) ==
  best_total - 1];`: the test taken for an index, shifted from R's 1, and the next line, `if (length(ties) > 1) best
  <- min(ties)`, went without a hint because `ties` had the wrong type. `names(m)[unlist(m) == e]` (and `m == e`, with
  any comparison) is now told as the keys whose value passes the test, `let ties: Text[] = []; loop k in keys(totals) {
  if totals[k] == best_total { ties = ties + [k]; } }`, and an index that is a test or a list is no longer told as an
  index (`r_filter_fail`). The walk-ahead of the tester's program reaches a run that prints what was asked, every step
  told the line it needs.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-07-27`.

## 2026-12-07-27

The front end, on `1.11-dev`; not a release. No program changes how it compiles or runs; hints only.

- **R's lines told in Aether's words.** Walked ahead of a model tester's R series, an R program was told "this
  expression has no effect" at `lines <- c(...)`, `totals <- list()` and every other `x <- e`, that a loop header
  has no parentheses at `for (line in lines) {`, and nothing at all at `cat("best:", best, "\n")`, one line at a
  time and in no R word. `r_hints.c` joins the Perl, Dart, Lua, Scala, Julia and Elixir files: when a program is
  plainly R (an `x <- e` line, `c(...)`, `m[[k]]`, `cat`, `strsplit`, `trimws`, `as.integer` or `is.na`,
  `which.max`, `TRUE` or `library`, and no Haskell `::` or `do`), an error on an R line is told that line as Aether
  writes it, and the first hint ends with the count of the other R lines and the Aether form of each R form they
  use. A name's first `<-` is a `let` with the type read from all its uses (`totals <- list()` is `let totals:
  Map[Text, Real] = {};` when a later line adds `qty * price` to it, `counts <- list()` grown by `c(counts[[r]],
  qty)` is `Map[Text, Int[]]`); a later one is `x = e;` or `x += e;`. It covers `c(...)` lists, a vector over
  several lines told whole, `for (x in xs)`, `seq_along` and `1:n`, `next`, one-line `if (c) s` and a short block
  told with its header, `strsplit(s, ",")[[1]]`, `trimws`, R's indexes from 1 (`parts[3]` is `parts[2]`),
  `suppressWarnings(as.integer(s))` tested with `is.na` as `try_parse_int` and `!qtyOk`, `is.null(m[[k]])` and
  `%in% names(m)` as `has`, `names`, `unlist`, `sort`, `max`, `mean`, `round(x, 2)`,
  `names(which.max(unlist(m)))` as a loop over `keys(m)`, `cat`, `print`, `sprintf`, `paste0` and `paste` as an
  `fx` block's `println` with `format_float` (cat's space before a closing `"\n"` dropped), `#` comments and
  `library(...)`. The engine's "identifier 'cat' not in scope." on an R line, and BUILT-002 on its `round(x, 2)`,
  are told the line too, and a second unknown name on a line already told says nothing more. Two walk-ahead programs
  reach a run that prints what was asked, 19 and 25 steps, every step told the line it needs (`r_vector_decl_fail`,
  `r_list_map_fail`, `r_try_parse_fail`, `r_block_fail`, `r_cat_fail`, `r_which_max_fail`, `r_for_sprintf_fail`,
  `r_comment_fail`, `r_round_fail`).
- **A Dart `print` line's FMT-001 warning** told `print(n, ": ", ..., ", avg ${avg.toStringAsFixed(1)}")`,
  the Dart call left inside the text and the line outside `fx` (the tester's round 897). It is now told the line as
  the line's own error tells it, `fx { println(..., format_float(avg, 1)); }` (`dart_print_warn_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-07-26`.

## 2026-12-07-26

The front end, on `1.11-dev`; not a release. No program changes how it compiles or runs; hints only.

- **Dart's lines told in Aether's words.** A model tester's Dart series (from round 877) mended one line a round, and
  some lines took three: `final lines = <String>[` over five lines was told `let lines = <String>[;`, cut short and
  still Dart, and once mended that way, "less or equal is written `<=`". `dart_hints.c` joins the Perl, Lua, Scala,
  Julia and Elixir files: when a program is plainly Dart (a `dart:` import, `for (final x in xs)`,
  `toStringAsFixed`, `double.tryParse`, `putIfAbsent(k, () => ...)`, a cascade `..sort()`, a typed literal
  `<String>[`, `Map<String, int>`, or `print('$x')`), an error on a Dart line is told that line as Aether writes it,
  and the first hint ends with the count of the other Dart lines and the Aether form of each Dart form they use. It
  covers `void main() {` and typed functions, `final`, `var` and typed declarations (a list over several lines told
  whole), `for (final x in xs)` and counted `for` loops, `double.tryParse(s)` with its `== null` test as
  `try_parse_real` and `!tOk`, `putIfAbsent(k, () => []).add(x)` as `get(m, k, []) + [x]`, `m[k] ?? 0` as `get`,
  `keys.toList()..sort()`, `m[k]!`, `reduce(min)`, `reduce(max)` and `reduce((a, b) => a + b)` as `min_of`, `max_of`
  and `sum`, `isEmpty`, `isNotEmpty` and `compareTo`, and `print` with `$x` and `${x.toStringAsFixed(1)}` as an `fx`
  block's `println` with `format_float`; a short block is told with its header, as for Perl. Walked ahead from the
  tester's program, every step is told the line it needs, 27 steps to a program that runs and prints what Dart's
  would, but for the round-half-even `8.2` (`dart_list_decl_fail`, `dart_typed_let_fail`, `dart_try_parse_fail`,
  `dart_null_test_fail`, `dart_put_if_absent_fail`, `dart_reduce_fail`, `dart_print_fail`, `dart_block_fail`).
- **Dart's imports** are told as Dart's: "this is Dart: Aether's builtins need no import, so leave out the line"
  (`dart_import_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-07-25`.

## 2026-12-07-25

The front end, on `1.11-dev`; not a release. No program changes how it compiles or runs; hints only.

- **A Perl block with a declaration in it.** `-23`'s whole-block hint stopped at a `my` in the body, so `if
  (scalar(@subs) > 0) {` over `my $best = $subs[0];` and a `print` was told its first line alone. A `my` with a plain
  type now joins: "in Aether lines 40 to 43 are `if length(subs) > 0 { let best: Text = subs[0]; fx {
  println("most scores: ", best, " ", subjMap[best]); } }`" (a model tester's round 869; `perl_if_my_block_fail`).
- **Dart's imports.** `import 'dart:io';` was told "imports are written `use "module_name";`", which leads to a module
  that is not there; `dart:` and `package:` imports are now another language's library, to leave out
  (`dart_import_fail`).
- **`final name = value;`** (Dart, Java) drew "missing operator or `=` between `final` and `name`?"; it is now told
  as a `let` with the value's type where it can be read, `let total: Int = 0;` (`final_decl_fail`). Java's typed
  `final int N = 3;` keeps its `const` message, and a variable named `final` still compiles (`final_name_pass`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-07-24`.

## 2026-12-07-24

The front end, on `1.11-dev`; not a release. No program changes how it compiles or runs; hints only.

- **A Perl loop told whole.** As `-23` did for `if` and `unless`, a `foreach` whose body is up to four plain
  statements, with its `}` on a line of its own, is now told whole: "in Aether lines 28 to 30 are `loop n in cnt {
  avg[n] = sum[n] / cnt[n]; }`". A loop over a hash's entries sorted as records gets its body too: "then lines 31 to 33
  are `loop e in sorted_by_desc(sorted_by(avgEntries, "key"), "value") { let n: Text = e.key; fx { println(n, ": ",
  format_float(avg[n], 1)); } }`" (a model tester's rounds 865 and 866, a round for the loop's line and one for each
  line in it; `perl_foreach_block_fail`, `perl_foreach_sort_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-07-23`.

## 2026-12-07-23

The front end, on `1.11-dev`; not a release. No program changes how it compiles or runs; hints only.

- **A Perl block told whole.** A model tester's Perl series mended the line it was told and no more, so a block such
  as `if ($score < 0 || $score > 100) { $skipped++; next; }` over four lines cost a round a line. When the line in
  error opens a block of up to four lines, each a plain statement, with its `}` on a line of its own, the hint now
  tells the block whole: "in Aether lines 19 to 22 are `if score < 0 || score > 100 { skipped += 1; continue; }`"
  (with a regex test, the `try_parse_int` line "on the line before them"). A hash subscript on the block's first line,
  `unless (exists $h{nothing}) {`, no longer ends the block before it opens (rounds 857 to 860; `perl_if_block_fail`,
  `perl_unless_hash_block_fail`).
- **Aether's own `split` is not Perl.** The note on the other Perl lines counted a mended `let f: Text[] = split(line,
  " ");` as Perl and told it the `split` form; a Perl `split` now needs a pattern or a quote after it
  (`perl_split_mended_fail`).
- **A map that nothing declares.** `if !(has(h, "nothing")) {`, on a name the program never declares, was a bare
  SCOPE-001 with no hint. A name used only as a map (`has`, `get`, `keys`, `values`, `h["..."]`) and declared nowhere
  is now told "nothing in this program declares `h`: a map is declared with its type before its first use, `let h:
  Map[Text, Int] = {};`" (a walk ahead of round 852; `scope_undeclared_map_fail`, and `scope_map_other_fn_fail` for a
  local of another function, which keeps the bare message).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-07-22`.

## 2026-12-07-22

The front end, on `1.11-dev`; not a release. No program changes how it compiles or runs; hints only.

- **Perl's lines in Aether's words.** A program with Perl habits stopped at `sub main {` with "missing operator or
  `=` between `sub` and `main`?", and its other lines were told in Perl's words or none: `my ($name, $subj, $score) =
  @f;` was told `my (name, subj, score) = @f;`, and `keys %sum` was read as a remainder. When a program is plainly
  Perl, an error on a Perl line is now told that line as Aether writes it, as for Lua, Scala, Julia and Elixir, and the
  first hint ends with the count of the other Perl lines and the Aether form of each Perl form they use: `my` as a
  typed `let` (a list over several lines told whole), `sub` as `fn`, `foreach my $x (@xs)` and `keys %h`, `unless` and
  `next unless c;`, `$h{$k}++` and `+=` through `get`, a regex test such as `$f[2] =~ /^\d+$/` as `try_parse_int` on
  the line before (the value read as its number after it), `sort { $h{$b} <=> $h{$a} || $a cmp $b } keys %h` as
  records sorted minor key first, `defined`, `exists`, `scalar(@xs)`, and `print`/`printf` as `fx { println(...); }`.
  A hash that shares its name with a scalar, `%subj` and `$subj`, becomes `subjMap` (a model tester's round 850; the
  `perl_*` fixtures).
- **`use strict;` and `use warnings;`.** IMP-001 named the paths it looked in for a module `strict`; Perl's pragmas
  and core modules (`List::Util`, `POSIX`, ...) are now told as another language's library, to leave out.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-07-21`.

## 2026-12-07-21

The front end, on `1.11-dev`; not a release. No program changes how it compiles or runs; hints only.

- **FX-001 on a print whose text holds a template.** A print on a line of its own in a function, with no `fx` block,
  was told the line as written: `fx { print("orders \(orders.count)"); }`, Swift's template kept, beside FMT-001's
  warning that tells the call. FX-001 now wraps the call FMT-001 wrote, `fx { println("orders ", length(orders)); }`,
  and writes no line when the warning wrote no whole call (a value to work out on a line above) (a model tester's
  round 848; `swift_fx_interp_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-07-20`.

## 2026-12-07-20

The front end, on `1.11-dev`; not a release. No program changes how it compiles or runs; hints only.

- **Swift's `line.split(separator: ",").map { String($0) }`.** The named-values hint said "write `split(line,
  \",\")`" and left the `.map` standing, which the next round was told as "Text[] has no field 'map'". The hint now
  says to leave out the `.map { String($0) }` as well: the parts are Text already (a model tester's round 836).
- **Swift's casts in a `default:` index's value.** `totals[o.customer, default: 0] += Double(o.qty) * o.price` was
  told `... = get(totals, o.customer, 0) + Double(o.qty) * o.price;`, and the next round `Double`. The value's casts
  are now Aether's: `real(o.qty)`, and `Int(...)` as `int(...)` (round 840; `swift_split_map_fail`,
  `swift_default_double_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-07-19`.

## 2026-12-07-19

The front end, on `1.11-dev`; not a release. No program changes how it compiles or runs; hints only.

- **A Swift `guard` with a test list, its body on the lines after it.** `guard parts.count == 4, let qty =
  Int(parts[2]), let price = Double(parts[3]) else {` with `skipped += 1` and `continue` on their own lines got the
  general "write the opposite test: `if !(c) { ... }`". Those lines are now told whole: `if length(parts) != 4 {
  skipped += 1; continue; }`, then a `try_parse_int` and a `try_parse_real` pair and `if !qtyOk || !priceOk { ...
  }`, the tests kept before the bindings that need them (a model tester's round 831, walked ahead).
- **`if let best = counts.sorted { ... }.first` over a map.** The value was cut at the closure's `{`, "write `let
  best = qtys.sorted;`, then `if best != nil`". It is now the map's entries as records, under a name the program
  has not used (`QtysEntry` where an `Entry` is declared), sorted as the closure asks, and `.first` as `if
  length(qtysSorted) > 0 { let best: QtysEntry = qtysSorted[0]; ... }`.
- **`!xs.isEmpty`.** "write `length(orders) == 0`" became `!length(orders) == 0` mended in place; with the `!`,
  the hint is now `length(orders) > 0` (`swift_guard_lines_fail`, `swift_if_let_sorted_first_fail`,
  `swift_not_isempty_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-07-18`.

## 2026-12-07-18

The front end, on `1.11-dev`; not a release. No program changes how it compiles or runs; hints only.

- **A hint naming the line that sets a loop's list is printed whole.** In the model tester's round 824,
  `loop line in lines {` after `lines = [...]` with no `let` got SCOPE-001 with that line in Aether's words and the
  note on the program's other Elixir lines, cut at "`xs" mid-sentence: three callers gave the hint 640 bytes, and
  the slice's 1,200. They give it 2,400 now, and a hint that still does not fit ends at its last whole sentence.
- **A `case` whose branches are a loop's statements.** Once the model mended `Enum.reduce` into a `loop`, its
  branches became `skipped += 1` and `Map.update(counts, level, 1, &(&1 + 1))`, and `case` got only the generic
  "no match or switch statement" hint. Those branches are now told too: `} else { skipped += 1;`, and
  `if level == "ERROR" || ... { counts[level] = get(counts, level, 0) + 1; } else { skipped += 1; }`.
- **The last `IO.puts` lines are still Elixir.** With every other line mended, two `IO.puts` lines no longer made
  the program Elixir and SCOPE-001 on `IO` had no hint; `IO.puts(` now does on its own. The scan for the line
  that holds `IO.` skips comments and strings. Walked from round 824's program to a run with the right output in 13
  steps (`elixir_loop_scope_fail`, `elixir_case_stmt_fail`, `elixir_case_stmt_chain_fail`,
  `elixir_puts_only_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-07-17`.

## 2026-12-07-17

The front end, on `1.11-dev`; not a release. No program changes how it compiles or runs; hints only.

- **Elixir lines told in Aether's words.** The model tester's Elixir series (round 822) began with
  `defmodule LogStats do`, which SYN-001 called a "missing operator or `=` between `defmodule` and `LogStats`".
  When a program is plainly Elixir (`defmodule`, `def f do`, `for x <- xs do`, `case x do`, `IO.puts`, `Enum.`,
  `%{`, `fn x ->`), an error on an Elixir line now gets that line in Aether: the module and its `end` left out,
  `def main do` as `fn main() -> Void {`, `M.main()` as `main();`, a first assignment as a typed `let`,
  `Enum.reduce(xs, {%{}, 0}, fn x, {m, n} -> ... end)` as a `let` per part and a `loop`, the tuple a branch gives
  back as the statements that change those parts (`skipped += 1;`), `case x do "A" -> ...` as one `if` chain,
  `String.split(s, " ", parts: 2)` as `index_of` and two slices, `Enum.flat_map` and `Enum.frequencies` as loops,
  `Enum.sort_by(m, fn {w, c} -> {-c, w} end) |> Enum.take(3)` as a record per pair sorted minor key first and a
  slice, `for x <- [...] do` through a typed list, `Enum.each` over those records, and `IO.puts("#{a}: #{b}")` as
  `fx { println(a, ": ", b); }`, `IO` and `Enum` at rea's scope check included. The first hint ends with the count
  of the other Elixir lines and the Aether form of each Elixir form they use. Walked from round 822's program to a
  run with the right output, one hint at a time (`elixir_*_fail`, `elixir_walk_pass`).
- **Scala's and Lua's hints step aside for Elixir.** Once `defmodule` was gone, `for x <- xs do` read as Scala
  ("in Aether the line is `fn main() -> Void { ret do; }`"), and `do` with `end` as Lua.
- **A slice of a name set with no `let` names that line.** `trimmed[0..sp]`, after `trimmed = String.trim(line)`,
  was told "declare it with its type before this line, for example `let trimmed: Int[] = ...;`"; it now gets the
  line that sets it, in Aether's words when the program is another language's.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-07-16`.

## 2026-12-07-16

The front end, on `1.11-dev`; not a release. No program changes how it compiles or runs; hints only.

- **A print on a line of its own inside a function is told as that line in an `fx` block.** The model tester's
  Julia program lost its last `$` in round 817, and with it the Julia hint. FX-001 on
  `println("longest trip: ", best[0], " ", best[1], " km")` then said only "put it in an `fx { ... }` block in this
  function's own body". The hint now ends with the line itself, `fx { println("longest trip: ", ...); }`. After the
  first FX-001 hint, the line is all it says (`fx_print_line_fail`; the manual's two FX-001 examples show it).
- **A number compared with a Text names both sides, and the list part that holds the number.** Round 819's
  `km > best[0]`, with `best = [city, int_to_text(km)]`, was told "Convert one side first: int_to_text(n) or
  parse_int(t)". `parse_int(best[0])` reads a city, gives 0 and runs, so the program would keep the last trip with
  no message. TYPE-001 now says "`best[0]` is set from `city` on line 38, and the number is `best[1]`: compare with
  `parse_int(best[1])`". Other compares of a plain name or list part with a number name both sides and add that
  `parse_int` gives 0 for a Text that does not start with a number (`compare_list_part_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-07-15`.

## 2026-12-07-15

The front end, on `1.11-dev`; not a release. No program changes how it compiles or runs; hints only.

- **A list of texts sorted by a field it lacks.** The model tester's Julia program, mended from the Julia pass's note,
  sorted its city names with `sorted_by_desc(cities, "sum")` (round 810): FIELD-002's hint was "write `sorted(xs)` or
  `sorted_desc(xs)`", which sorts the names themselves, a wrong order with no error. The hint now says so, and names
  the other way: keep each item with its value in a record (`type TextKey { item: Text; sum: Int; }`), sort those with
  `sorted_by_desc(rows, "sum")`, and read `.item` from each (`sorted_by_text_key_fail`).
- **The Julia pass, walked to a run on round 810's program.** Four lines lost their words partway through:
  - Once `best = (city, km)` was mended to `bestCity = city; bestKm = km; bestFound = true;` as the hint wrote it,
    `if best == nothing || km > best[2]` had no form, and its `end` got only "is `}`". It is now
    `if !bestFound || km > bestKm {` (`julia_tuple_mended_end_fail`).
  - With every `end` and `$(...)` mended, `println("skipped $skipped")` was no longer Julia to the build. A `"$x"` text
    beside one of Julia's own words, and a `= nothing` alone, now keep the program Julia (`julia_print_dollar_fail`).
  - SCOPE-001 for a name set with no `let` gave `let best: Type = ...;` for `best = nothing`. It now gives that line's
    Julia form: the parts and a Bool in place of `nothing`, and `let parts: Text[] = split(line, ",");` and the like for
    the rest. `nothing` itself has a hint (`julia_nothing_scope_fail`).
  - The parts that the mended tuple line sets (`bestFound`, `bestCity`) were each told "declare it first with `let`",
    which put inside the block would make new names that the block forgets. They are now named as the names that
    line 33 declares (`julia_nothing_scope_fail`). The walked program runs (`julia_walk2_pass`).
- **Rounds 813 to 815, and their programs walked ahead.**
  - `let best = nothing` got only the note's `tryparse` item. It is now told as the parts and a Bool, the way
    `best = nothing` is (`julia_let_nothing_fail`). So is `let best: (Text, Int) = ("", 0);`, where
    `best == ("", 0)` becomes `!bestFound` (`julia_tuple_let_fail`). That line's TUP-001 no longer suggests
    `let t = f();`, a call the line does not have.
  - `loop city in trips {`, mended from `for (city, kms) in trips` without its value line, sent the model to another
    block's `kms = trips[c]`. It is now told as that loop's missing first line, `let kms: Int[] = trips[city];`
    (`julia_loop_value_fail`). Once the program is no longer Julia, rea's hint for the same name was "declare it
    before that block", which would leave the list empty in this loop and print a wrong answer with no error. The
    front end now gives the value's line there too, through the hook rea asks only for a name that is out of scope
    (`scope_loop_map_value_fail`).
  - A `}` that closes nothing at the foot of the program, because an `if` took no `{` while its `end` became `}`, got
    "leave this `}` out", which would end `main` early. It now names the `if` and its Aether form
    (`julia_braceless_close_fail`).
  - A list or tuple that the program reads as `best[0]` counts from 0 already, so its other indexes are no longer
    shifted down (`julia_tuple_zero_fail`, `julia_list_zero_fail`). A second `let` on a line,
    `let bestFound: Bool = false; let bestCity: Text = "";`, is now seen as a declaration, so a later
    `bestCity = city` is not told as a first assignment.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-07-14`.

## 2026-12-07-14

The front end, on `1.11-dev`; not a release. No program changes how it compiles or runs; hints only.

- **Julia lines in Aether's words** (`src/aether/julia_hints.c`). A model tester's Julia series (rounds 795 to 807)
  mended a token a round under the generic hints: `Dict{String, Vector{Int}}()` took the two-expressions hint's `;`
  twice and lost its type (`trips = Dict;`), `global skipped += 1` got the same hint, and `km === nothing` became
  `km == nothing`, which parses. When the program is plainly Julia (`end` lines with `function`, `elseif`,
  `using Printf`, `push!(`, `Dict{`, `nothing`, `tryparse(`, `@sprintf`, `::Int` and the like, or a print's
  `"$(x)"`), an error on a Julia line is told the line as Aether writes it: `function main()` is `fn main() -> Void {`
  with its `end`'s line, `trips = Dict{String, Vector{Int}}()` is `let trips: Map[Text, Int[]] = {};`,
  `for line in lines` is `loop line in lines {`, `km = tryparse(Int, parts[2])` is
  `let (km, ok) = try_parse_int(parts[1]);` and `if km === nothing` is `if !ok {` (naming the other line while it is
  unmended), `push!(get!(trips, city, Int[]), km)` is `trips[city] = get(trips, city, []) + [km];`,
  `println("$c: $n trips, avg $(@sprintf("%.1f", avg))")` is `fx { println(c, ": ", n, " trips, avg ",
  format_float(avg, 1)); }`, `best = nothing` with a later `best = (city, km)` is a Bool and a variable per part,
  `sort(xs, by = c -> (-sum(d[c]), c))` is a record per item sorted with `sorted_by` and `sorted_by_desc`, and an
  `end` whose `if` has no `{` yet names that line's Aether form. Indexes count from 0 (`parts[1]` is `parts[0]`,
  `end` is `length(xs) - 1`); a hint that shifts one names the other unmended lines that index the same list from 1,
  each as a whole Aether line, so no index is shifted twice. The first such hint also names how many Julia lines are
  left and their forms, once per program. Walked ahead on the tester's round 795 program, a hint a step, it runs and
  prints the right answer (`julia_walk_pass` and twelve `julia_*_fail` fixtures).
- Julia's `using Printf` (and `Statistics`, `Dates`, `LinearAlgebra` and the rest of its standard modules) got "imports
  are written `use "module_name";`", and the model tester wrote `use "Printf";` (round 796): it is another language's
  library, "leave out this line".
- `push!(xs, v)` was "`push!` is a Rust macro"; Julia's mutating calls (`push!`, `append!`, `get!`, `sort!` and the
  rest) are now "not Aether syntax: Aether's names have no `!`".
- The warning for an `if` with no `{` whose next line runs every time gives a Julia line's Aether form as its hint
  (`if km == nothing` is `if !ok {`).
- **A long program's error no longer takes seconds.** The Lua and Scala passes (and Julia's) found a line by walking the
  source from its top each time, so a hint cost the square of the program's length: an archived 4,352-line attempt
  (a model repeating its repair prompt) took 11 s to fail on `2026-12-07-13`, and with Julia's pass it passed the
  replay's limit. Each pass now indexes the lines once per hint (`src/aether/hint_lines.h`): 0.8 s, with the same
  message.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-07-13`.

## 2026-12-07-13

The front end, on `1.11-dev`; not a release. No program changes how it compiles or runs; hints only.

- **A Scala line half mended is still told whole.** Given `readings[key] = get(readings, key, []) + [v.0];` for
  `readings(key) = readings.getOrElse(key, Nil) :+ v.0`, the model tester (round 785) took the left side the error had
  pointed at and kept the Scala right side; that line fell to the list of Scala forms. An index assignment whose right
  side is still Scala is now told as the whole Aether line again.
- **A Scala line after a line of two `let`s.** The hint's `let mostSorted: Stat[] = ...; let most: Stat =
  mostSorted[0];` declared `most` in a line's second statement, which the Scala pass did not read, so
  `println(s"most readings: ${most._1}")` got the list of forms, not the line. Every statement of a line is read now:
  `fx { println("most readings: ", most.k, ...); }`.
- **A list called like a function inside another call**, `try_parse_int(parts(1))`, compiles with a warning and stops
  when it runs (`let key = parts(0);` alone is an error). The FUNC-001 warning named `xs[0]`; it now names the call:
  "so `parts(1)` cannot call it. An index is in brackets: `parts[1]`." (`m("a")`: "A map's key is in brackets:
  `m["a"]`.")

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-07-12`.

## 2026-12-07-12

The front end, on `1.11-dev`; not a release. No program changes how it compiles or runs; hints only.

- **Scala lines in Aether's words** (`src/aether/scala_hints.c`). A model tester's Scala series (rounds 772 to 784) mended
  a token or a line a round: `object Main {` got "two expressions on one line need an operator", and took a `;`;
  `import scala.collection.mutable` got `use "module_name";`; and the `val` hint copied the Scala into a `let`
  (`let readings = mutable.Map[String, List[Int]]();`). When the program is plainly Scala (`def f(x: Int): Int =`,
  `object Main`, `case class`, `for (x <- xs)`, `import scala.`, `s"... $x"`, or two other Scala forms), an error on a
  Scala line is told the line as Aether writes it: `val readings = mutable.Map[String, List[Int]]()` is
  `let readings: Map[Text, Int[]] = {};`, `for (line <- lines) {` is `loop line in lines {`,
  `readings(key) = readings.getOrElse(key, Nil) :+ v` is `readings[key] = get(readings, key, []) + [v];`,
  `parts(1).toIntOption match {` is `let (v, ok) = try_parse_int(parts[1]);` with `if ok { ... } else { ... }` for its
  `case` lines, a `map { case (k, vs) => ... (k, vs.length, avg) }` is a record and a loop that builds the list,
  `sortBy(s => (-s._3, s._1))` is `sorted_by_desc(sorted_by(stats, "k"), "avg")`, `maxBy` is a loop that keeps the best,
  `foreach { case (name, n, avg) =>` is `loop s in sorted {` with the fields named, and `println(f"$name: $avg%.1f")` is
  `fx { println(name, ": ", format_float(avg, 1)); }`. As for Lua, the hint ends with the count of the other Scala
  lines and the Aether form of each Scala form they use. Walked ahead from the series' program to one that runs and
  prints the right answer, each step taking only what the hint said.
- `import scala...` is another language's library: "leave out this line", not `use "module_name";`.
- A list called like a function, `let key = parts(0);`, was "identifier 'parts' not in scope." with "check the
  spelling, or define it with `fn`", though `parts` is declared: it is now "'parts' is a Text[], not a function, so
  `parts(0)` cannot call it." with "an index is in brackets: `parts[0]`." (round 783).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-07-11`.

## 2026-12-07-11

The front end, on `1.11-dev`; not a release. No program changes how it compiles or runs; one new warning.

- **MAP-001** (warning; the owner, 2026-12-07): an `if` that tests `has(m, xs[a])` and whose branch writes
  `m[xs[b]]`, another literal index of the same list, with a value that does not read the tested key:
  `if !has(balances, parts[0]) { balances[parts[1]] = 0; }`. "line 25 tests `has(balances, parts[0])`, and this
  line writes `balances[parts[1]]`, another key, so the test does not guard it. Use one key in both: write
  `balances[parts[0]] = ...;`, or test `has(balances, parts[1])`." A model tester's Lua series (round 771) ended
  compiling and printing each amount as a name on exactly this. The program still runs. All three guides gain the
  repair line, and the full guide's list of emitted codes the code.
- The Lua note's clause on lines whose only Lua is a 1-based index is told as a thing to do: "change lines 26 and 28
  too, which compile as they are, so no error will stop on them" (round 771 left them, told only that they compile).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-07-10`.

## 2026-12-07-10

The front end, on `1.11-dev`; not a release. No program changes how it compiles or runs.

- The Lua hint's note on the other Lua lines (2026-12-07-9) counted a line already Aether's when it ended in `;`,
  and could take its example of a 1-based index from it: `let (amount, ok) = try_parse_int(parts[1]);`, counted from
  0 already, gave "Lua's `parts[1]` is `parts[0]`". A line ending in `;`, `{` or `}` is no longer counted, and the
  note leaves out its index clause when the line's own hint has told it.
- A line whose only Lua is a 1-based index, such as `balances[parts[1]] = 0`, compiles as it is, so no error stops on
  it, and mended around it the program runs and reads the wrong item. The note names those lines ("lines 26 and 28
  compile as they are, so no error stops on them"), and keeps naming them when fewer than three Lua lines are left.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-07-9`.

## 2026-12-07-9

The front end, on `1.11-dev`; not a release. No program changes how it compiles or runs.

- A program written with Lua's habits was told one line an error, and a model mending the line named needed a round
  for each (about 26 for a 50-line program). When three lines or more besides the one named are still Lua, its hint
  ends with their count and range and the Aether form of each Lua form they use, the 1-based index first: "29 more
  lines, 16 to 49, are still Lua, and the build tells them one at a time: in Aether, indexes count from 0, so Lua's
  `parts[2]` is `parts[1]`; `local x = v` is `let x = v;`; `then` and `do` are `{`, `else` is `} else {`, and `end`
  is `}`; ...", up to about 560 characters, then "the rest line by line."

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-07-8`.

## 2026-12-07-8

The front end, on `1.11-dev`; not a release. No program changes how it compiles or runs.

- A program written with Lua's habits stopped at each line with a message about one token ("missing operator or `=`
  between `local` and `function`?", "expected 'in' in loop range"). When the program is plainly Lua (a line that is
  only `end`, beside `local`, `then` or `do`), a parse error on a Lua line is told the line as Aether writes it:
  `for i, line in ipairs(lines) do` is `loop line in lines {`, `if #parts ~= 2 then` is `if length(parts) != 2 {`
  with its `else` and `end` lines named, `local amount = tonumber(parts[2])` is `let (amount, ok) =
  try_parse_int(parts[1]);`, and `if amount == nil then` is `if !ok {`. Lua's 1-based indexes are counted from 0,
  and the other lines that count the same list from 1 are named.
- A `local` set to `nil` gets a first value of the type it is later given, with a Bool `found` where the program
  tests it for `nil`; `local names = {}` is a list or a map by its use; a `split` helper built on `string.gmatch` is
  Aether's `split`, whose empty pieces are told.
- Lua's `print(string.format(...))` is told its `println` (FX-001), and `table.insert(xs, v)` and `table.sort(xs)`
  their Aether lines (SCOPE-001 for `table`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-07-7`.

## 2026-12-07-7

The front end, on `1.11-dev`; not a release. No program changes how it compiles or runs.

- `let counts: Map[Text, Int] = [];`, PHP's `array()` mended to a list, was told on line 1 with the value's type as
  `?[]`; it is told on its own line, "this value is an empty list. An empty map is `{}`; `[]` is an empty list." A
  `{}` given to a list, and a filled list given to a map, are told the same way.
- PHP's `array(...)` in typed `let`s names which declarations are lists and which are maps: "`lines` and `levels`
  are lists, written `[...]` in place of `array(...)`; `counts` and `errModules` are maps, written `{}` in place of
  `array()`." A filled `array("db" => 3)` stopped at its `=>` with no hint; it is told the map literal, `{"db": 3}`.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-07-6`.

## 2026-12-07-6

The front end, on `1.11-dev`; not a release. No program changes how it compiles or runs.

- A line with two or more `$` names, `if (count(parts) < 3 || !in_array($parts[0], $levels)) {`, was told one name a
  time, and a model tester mended one per round (rounds 735 to 737); the hint writes the line without them, with the
  PHP call's own hint after it (`in_array` is `contains(xs, v)`). A line with one `$` and PHP's `===` or `!==` is
  written with `==` and `!=` as well: `if (parts[0] == "ERROR") {`.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-07-5`.

## 2026-12-07-5

The front end, on `1.11-dev`; not a release. No program changes how it compiles or runs.

The model tester's PHP series, walked ahead of round 735 one line at a time: each PHP line is told whole, where the
hint named only the `$` or only the `.`.

- `$skipped++;` and `$counts[$parts[0]]++;` are told `skipped += 1;` and `counts[parts[0]] += 1;`;
  `$counts[$parts[0]] = 1;` and `$total += $n;` are told the line with its `$`s dropped.
- `$topModule = $mod;` after `let topModule: Text = "";` is told the assignment, `topModule = modName;` (the name the
  `foreach` hint gave the reserved `mod`), not a second `let`; `$topModule = null;` is told a first value of its type.
- `isset($counts[$parts[0]])` is told `has(counts, parts[0])`; `ksort($counts);` and the other PHP calls on a `$`
  name are told the `$` and the call's own hint together.
- `printf("skipped %d" . PHP_EOL, $skipped);` is told `fx { println("skipped ", skipped); }`, a `%.2f` as
  `format_float(x, 2)`.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-07-4`.

## 2026-12-07-4

The front end, on `1.11-dev`; not a release. No program changes how it compiles or runs.

More of a model tester's PHP series, walked ahead of rounds 730 to 733:

- `$parts = explode(" ", $line);` is told the whole line, `let parts: Text[] = split(line, " ");`, where the hint said
  `let parts = ...;`; `count($x)` becomes `length(x)`, and a plain value (`$skipped = 0;`) is written as it stands.
- A `$` name inside an expression, `if (count($parts) < 3)`, was "expected an expression, found '$'" with no hint; it
  gets the no-`$` hint.
- `let topModule = null;` (or the same with no `let`) is told a first value of its type, `let topModule: Text = "";`,
  from a written type or a later assignment of a text or a number, and a Bool beside it where the program tests for
  `null`; the generic no-null hint named tuples and records.
- `let lines: Text[] = [` closed with PHP's `);` was "expected an expression, found ')'" with no hint; the hint names
  the line of the `[` and its `]`.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-07-3`.

## 2026-12-07-3

The front end, on `1.11-dev`; not a release. No program changes how it compiles or runs.

PHP habits, told in Aether's words (a model tester's PHP series, round 727 on, walked ahead):

- `<?php` on the first line was "unexpected token '<'" with the generic hint; the hint now says to leave the line out
  (and any `?>`) and that `fn main() -> Void { ... }` runs.
- `$total = 0;` was "unexpected token in block" with no hint; the hint says names have no `$` and a variable is made
  once with `let`.
- `foreach ($xs as $x)` and `foreach ($m as $k => $v)` are told the `loop` that writes them, a map's value read by key
  inside, with `sorted(keys(m))` for `ksort`; a name that is an Aether word (`mod`) is renamed in the hint.
- `echo` is told the `print` or `println` call that prints the same parts, `.` joins and `PHP_EOL` included; and a
  spaced `.` beside a text (`"skipped %d" . PHP_EOL`, `top . "\n"`), which reached the backend as an uncoded
  "Invalid expression cannot be used as a variable reference (L-Value)" and "Unknown field 'PHP_EOL'", is SYN-001 with
  the `+` join.
- `count(xs)` (BUILT-002, two arguments) is told that the number of items is `length(xs)`.
- `array`, `explode`, `implode`, `in_array`, `isset`, `array_key_exists`, `ksort`, `krsort`, `arsort`, `asort`,
  `usort`, `array_keys`, `array_values`, `array_sum`, `array_push`, `strtolower`, `strtoupper`, `str_repeat`,
  `str_replace`, `intval`, `floatval`, `number_format`, `PHP_EOL`, `print_r`, `var_dump`, `strval`, `str_pad`, `strpos`
  and `substr_count` each name the Aether builtin or recipe, with its argument order where PHP's differs.
- `levels = array("INFO", ...);` with no `let`, and a loop's `level` further on, was "did you mean 'level'?"; a name
  assigned with no `let` and no local one or two edits from it now gets the declare-with-`let` hint first, with the
  type from `array(...)`'s first item, `explode` (`Text[]`) or a later assignment (`topModule = null;` then
  `topModule = name;` gives `Text`).
- `counts = array();` then `let n = counts[level];` was "cannot infer the type of 'n'"; it is SCOPE-001 for `counts`,
  with the `let counts: Map[Text, Int] = {};` declaration on its line.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-07-2`.

## 2026-12-07-2

The front end, on `1.11-dev`; not a release. No program changes how it compiles or runs.

- 2026-12-07-1's loop hint, which tells `name` and `rev` in `loop e in top { ... }` the element's fields, did not fire
  when the list had no written type: `let top = entries[0..min(3, length(entries))];` (a model tester's round 722). It
  reads the element type back through a slice, a sort (`sorted_by`, `sorted_by_desc`, ...) or a plain copy to the list
  that has one.
- `let lines: string[] = [...];` then `loop line in lines {` gave a second TYPE-002 for `string`, on the loop's line,
  which writes no type (round 721); a loop's element takes its collection's type and is reported only when nothing
  else was.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-07-1`.

## 2026-12-07-1

The front end, on `1.11-dev`; not a release. No program changes how it compiles or runs.

- `loop e in top { fx { println(name, ": ", format_float(rev, 2)); } }`, the header mended from `for (const [name,
  rev] of top)` and the body left, had SCOPE-001 for `name` and `rev` with no hint. A name declared nowhere, used in a
  loop over a record list, is told the loop names its element `e`, an `Entry`, and reads its fields through it: `e.key`
  and `e.value`; a bare field, `key`, is told `e.key` (a walk ahead of a model tester's round 716).
- `const top = entries[0..min(3, length(entries))];` inside a function is SYN-001 with its `let`, and the next line's
  `loop e in top {` drew a second, hintless "identifier 'top' not in scope."; the name now binds with the type the
  hint writes, and only the `const` is reported.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-06-24`.

## 2026-12-06-24

The front end, on `1.11-dev`; not a release. No program changes how it compiles or runs.

- `if (o === null) {` after `let (o, ok) = parseLine(line);` was told only "write `==` or `!=`: Aether has one kind of
  equality."; it is told `o === null` is `!ok` here, the Bool `let (o, ok)` took: write `if !ok {` (`!==` is `ok`), a
  model tester's round 710. Without such a `let`, `=== null` is told how a
  function with no result returns `(T, Bool)` and its caller tests `!ok`.
- `if (o == null) {` after the same `let` is told the same `if !ok {` with SCOPE-001 for `null` (and for `None`, `nil`,
  `NULL` or `undefined`), where it was told Aether has no `null`, in general.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-06-23`.

## 2026-12-06-23

The front end, on `1.11-dev`; not a release. No program changes how it compiles or runs.

- `const o = parseLine(line);` inside a function, where `parseLine` returns `(Order, Bool)`, was told `let o:
  __AetherTuple1 = parseLine(line);`, the name of the record the compiler makes for the tuple, which no program can
  write. It is told `let (o, ok) = parseLine(line);`, then `if !ok { ... }` where the program tested for none (a
  model tester's round 708). No hint names a `__Aether` type for a runtime `const` now.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-06-22`.

## 2026-12-06-22

The front end, on `1.11-dev`; not a release. The rest of a model tester's TypeScript program, from its round 700 on;
no program changes how it compiles or runs.

- `return { item: parts[0], qty, price };` in a function that returns `(Order, Bool)` was told `ret { item: parts[0],
  qty, price };`, the object as written; it is told `ret (new Order { item: parts[0], qty: qty, price: price },
  true);`, and in a function that returns a record, `ret new Player { ... };`. `ret { ... };` with shorthand fields is
  told the same whole `ret`, and with every field named, TUP-001 gives it and the bare-key TYPE-001 names the record.
- `isNaN(qty) || isNaN(price)` after `let qty = parse_int(parts[1]);` and `let price = parse_float(parts[2]);` is told
  each read with its `ok`, `let (qty, qtyOk) = try_parse_int(parts[1]);` and `let (price, priceOk) =
  try_parse_real(parts[2]);`, and the test `!qtyOk || !priceOk`. The `parseInt` and `parseFloat` hints name each other.
- `const lines: string[] = [...]` first in a function names the function's later runtime `const`s, as a scalar `const`
  has since 2026-12-06-21.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-06-21`.

## 2026-12-06-21

The front end, on `1.11-dev`; not a release. More of a TypeScript program's habits, walked ahead of a model tester's
series; no program changes how it compiles or runs.

- The first `const` inside a function worked out as the program runs now names the function's later ones: "Lines 12,
  13 and 36 are `const`s like it: each is a `let`." Each had cost a round of its own. `===` and `!==` name their other
  lines the same way.
- `parseInt(t)` and `parseFloat(t)` were told "did you mean 'parse_int(...)'?"; they are told `parse_int` (0 for text
  that is not a number) and, where the program tests the text as `isNaN` does, `let (n, ok) = try_parse_int(t);`. The
  `isNaN` and `NaN` hints of 2026-12-06-20 named `try_parse_float`, which does not exist; they name `try_parse_real`.
- `null`, `None`, `NULL` and `nullptr` were told "write `nil` for a record that is not set"; they are told the
  function's `(T, Bool)` and the caller's `let (x, ok) = f(...);` first, `nil` for a record variable after.
- `ret ({ item: parts[0], qty, price }, true);` was "expected `:` after a map key"; it is told the record written out,
  `new Order { item: parts[0], qty: qty, price: price }`.
- `revenue.get(o.item) ?? 0` is told `get(revenue, o.item, 0)`, and `revenue.set(k, v)` `revenue[k] = v;`, each as
  written. `entries.slice(0, 3)` is told `entries[0..min(3, length(entries))]`, since a slice past the end stops the
  program. `Array.from(...)` (a bare "'from' is not a builtin") is told how to rank a map's entries: a record list and
  `sorted_by_desc`.
- `for (const line of lines)` is told `loop line in lines {`, and `for (const [name, rev] of top)` that a loop names
  one element and reads its parts inside. A template literal on a `console.log(` line is told the whole call, `fx {
  println(name, ": ", format_float(rev, 2)); }`.
- TYPE-002 reports `number`, `boolean`, `i32`, `f64` and the like with `string` in one run; they waited for the
  first mends before.
- NARROW-001 on an assignment, `grand += e.n;` after `let grand = 0;`, adds "To keep it, declare it Real where it is
  made, `let grand: Real = 0.0;` for `let grand = 0;`."

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-06-20`.

## 2026-12-06-20

The front end, on `1.11-dev`; not a release. A TypeScript program's habits, walked ahead of a model tester's new
series.

- `const n = length(xs);` inside a function reached the back end, which printed an uncoded "L3: Constant 'n' must be
  compile-time evaluable.", and `const top = xs.slice(0, 3);` left `top` out of scope with no word on why. Both are
  SYN-001 at the `const`: "inside a function it is a literal, or reads only top-level consts.", with the hint `let n:
  Int = length(xs);`. A program that compiled before still compiles: the back end refused these already.
- `const lines: string[] = [...]` inside a function was told "declare it with a top-level `let`: `let TAGS: Text[] =
  ...`"; the hint names the program's own `let lines: Text[] = [...];`, a top-level `let` only at the top level.
- `interface Order { item: string; qty: number; }`, fields alone, was told "there are no interfaces or traits; use a
  `type` with methods."; it is told the record, `type Order { item: Text; qty: Real; }`. TypeScript's `number` reads
  as `Real` in hints, as TYPE-002 already said.
- `function parseLine(line: string): Order | null {` was told the general `fn name(arg: Type) -> ReturnType`; it is
  told `fn parseLine(line: Text) -> (Order, Bool) { ... }`, with Aether having no `null` and the caller's `let (x, ok)
  = parseLine(...);`. `fn parseLine(...) -> Order | null {` was "unexpected token '|'" with a general hint; it says a
  function returns one type and gives the same tuple.
- `return null;` was told `ret null;`; it is told the function's own empty tuple, `ret (new Order {}, false);`, and
  `ret null;` in a tuple function (TUP-001) the same.
- `new Map<string, number>()` and `new Set<string>()` stopped with "unexpected token in block" and no hint; they are
  told the literal, `let revenue: Map[Text, Real] = {};` (a set a map of `true`s).
- `x.toFixed(2)` is told `format_float(x, 2)`, `xs.slice(0, 2)` on a list `xs[a..b]`, and `isNaN(n)` (a bare
  SCOPE-001) `try_parse_int`'s `ok`.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-06-19`.

## 2026-12-06-19

The front end, on `1.11-dev`; not a release.

- A builtin called with the wrong number of arguments is BUILT-002 as before, and its hint now gives the builtin's
  documented signature: `sqlite_bind_null(ins, 3, 3)` says "its signature is `sqlite_bind_null(stmt: Int, index: Int)
  -> Int`.", and an overloaded builtin lists each form ("its signatures are `contains(s: Text, x: Text) -> Bool` and
  `contains(xs: T[], v: T) -> Bool`."). It had only the count. A call with its own hint (`max(1, 2, 3)`, a name that
  is a guess at the program's own function) keeps it; a builtin with no documented signature still has none.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-06-18`.

## 2026-12-06-18

The front end, on `1.11-dev`; not a release.

- The hint for Go's `func` names the function's own `return` lines ("Its `return` on line 55 takes `ret`."), before
  the file's other `func` lines. The last `func` of a file named no other line, and its `return` cost a model another
  round.
- The full guide (stamp `2026-12-06-4`) names a `fn` inside a `mod` block's function in its never-generate list and its
  FUNC-001 repair rule, as its Nested functions rule has since `2026-12-06-3`; the medium guide (`2026-12-06-3`) names
  it in its repair rule.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-06-17`.

## 2026-12-06-17

The front end, on `1.11-dev`; not a release.

- `let scores = {"ann": [12, 8], "bob": [7]};`, an inferred map literal whose values are lists, was TYPE-001 "`{}`
  needs a declared type", with the hint `let scores: Map[Text, Int] = {};`, which would throw the literal away and give
  the wrong value type. It says "cannot infer the type of 'scores' from its map literal: a list as a value needs the
  map's type written.", with the hint `let scores: Map[Text, Int[]] = {...};`, the element type read from the first
  value. A literal with Int, Real, Text, record or map values infers as before.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-06-16`.

## 2026-12-06-16

The front end and rea, on `1.11-dev`; not a release. rea is pinned at `1aae412`. A second wave of another model's 1.2
module probes.

- A type from another file whose methods all carry an annotation (`@pure`, `@pre ...` above the `fn`) was read as
  having no methods, so the importer counted its fields one slot off: `toon_encode` wrote each field's value under the
  next field's name (`{"owner":null,"vals":"team1",...}`), `sorted_by` sorted by the field before the one named, a
  loop over such a method's result (`loop v in bag.valsCopy()`) was TYPE-001, and a method on such a method's result
  (`makeSpan(10, 25).expand(3).width()`) compiled and stopped at run time. 1.1 does the same. The annotation is now
  passed over, and the method is seen.
- A module that exports `type Span` and `fn span` gave its importer `'span' is not callable.` for `span(1, 4)`: the
  export was looked up without regard to case, and the type came first. The exact-case export is found first.
- The full guide (stamp `2026-12-06-3`) says that a `fn` inside a `mod` block's function is FUNC-001, as one inside a
  method is.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-06-15`.

## 2026-12-06-15

The front end, on `1.11-dev`; not a release. Another model's 1.2 module probes.

- A field or a method read straight off another file's function, `makeSpan(9, 2).hi`,
  `Spans.makeSpan(3, 10).width()`, was FIELD-002, "bind it first", although `let s = makeSpan(9, 2);` was typed and the
  same read off the program's own function has worked since `2026-12-05-25`. It reads straight off the call, as a
  local one does.
- A tuple index read off another file's tuple function, `spanEnds(9, 2).0`, was told to bind the call first, which
  fails too; it is told that a tuple does not cross `use`, and to return a record there.
- The rule itself (D53: a tuple does not cross `use`; an exported function returns a record instead) is in the three
  guides (stamps `2026-12-06-2`), the spec and the manual's chapter 16. The guides told models never to export a
  `type`; they now export the record types their functions return.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-06-14`.

## 2026-12-06-14

The front end, on `1.11-dev`; not a release. A Go program's habits come one to a line, and each cost a round: the first
of them now names the rest.

- The hint for Go's `return a, b, c` names the function's other `return` lines ("The `return`s on lines 18 and 20 take
  `ret` too."), the hint for `x := ...` (or `a, b := ...`) its other `:=` lines, a `for ... := range` loop not among
  them ("Lines 25, 26 and 28 use `:=` too: each is a `let`."), the hint for a `range` loop the function's other `range`
  loops, and the hint for `func` the file's other `func` lines.
- `sort.Slice(xs, func(i, j int) bool { ... })` over several lines was told the sort, and the sort written in place of
  its first line alone left the closure's `if` and `return`s behind, each told something else; the hint names the lines
  the sort replaces ("The call runs to line 49: this goes in place of lines 44 to 49.").
- `if err != nil {` left behind after `n, err := strconv.Atoi(x)` became `let (n, ok) = try_parse_int(x);` was
  "identifier 'err' not in scope." with no hint; it is told `if !ok`, by the name the program's own `try_` call gives.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-06-13`.

## 2026-12-06-13

The front end and rea, on `1.11-dev`; not a release. rea is pinned at `d8659f7`.

- `use "strings";`, from a Go habit, loaded Rea's own `strings` module on a host where Rea is installed (from its
  `lib/rea`, the one beside the binary or the repository's) and reported Rea's syntax inside it as Aether errors; on
  other hosts it was the module-not-found warning. An Aether `use` now looks only beside the file, in the working
  directory and on the import path, as the warning says, so `use "strings"`, `"json"`, `"http"` and the rest of Rea's
  library names give the same IMP-001 warning on every host.
- `e.first.c_str()` on a record without `first` printed the same FIELD-002 and its hint three times for one line; it is
  printed once per type, field and line.
- A record whose fields are written Go's way, `type Entry {` with `name string` and `score int` a line, was told "a
  field is `name: Type`" for its first field only, one field a round; the hint writes the whole record, `type Entry {
  name: Text; score: Int; }`, a field already in Aether's form kept as written.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-06-12`.

## 2026-12-06-12

The front end, on `1.11-dev`; not a release. Messages from the walk of a Go program and the last of the C++ walks, and
a builtin that could never work.

- `swap(a, b)`, the builtin, compiled and always stopped at run time: an argument is a copy, so the caller's values
  cannot change. It is PARAM-001 at compile time, with the swap through a temporary written out, `let t = m[0][0];
  m[0][0] = m[1][2]; m[1][2] = t;`. A program's own `fn swap`, or a module's, is called as before.
- Go's `n, err := strconv.Atoi(x)` was told `let (n, err) = ...;`; with `try_parse_int`, `if err != nil` on that Bool
  is always true, and every line took the error path. It is told `let (n, ok) = try_parse_int(x);` and `if !ok`.
- Go's `import ( ... )` block was told `use "module_name";`, which led to `use "fmt";` and modules that are not there;
  it is told to leave out the block, by line numbers. `type Student struct {` with `Name string` fields, `func
  average(xs []int) float64 {` (grouped names and several results too), `var students []Student` and `x := ...` were
  told the general shapes, the value left as `...`; they are told the line in Aether's words: the record, the `fn`
  line, `let students: Student[] = [];`, a typed list for `[]string{...}`, and `let byName: Map[Text, Int[]] = {};` for
  `make(map[string][]int)`, which after `let` was "empty index `[]`".
- Go's `for _, x := range xs`, `for k, v := range m` and `for i := range xs` are told the loop with the program's
  names, over a map's keys when the map is known. `append(...)` is told the list with `+`, a map's element `get(m, k,
  []) + [n]` (the plain form stops on a missing key), and a record literal `new` with its fields named. `sort.Slice`
  with a closure, "expected ')'", is told the stable sorts by the fields it compares, the tie's first, or a key field
  for a computed key; `sort.Ints(xs)` is told `xs = sorted(xs);`.
- Go's `fmt.Printf` is told Aether's `printf` with its own arguments, and `fmt.Println("a:", b)` `println("a: ", b)`,
  the spaces Go puts between values written into the texts. `strings.Split(line, ":")`, `float64(x)` (told
  `float(...)`) and `return float64(total) / ...` are told `split(line, ":")` and `real(...)`.
- C++: a grid declared `std::vector<std::vector<int>>`, rows written `{1, 2, 3}` inside a list of lists, `cout` with
  `setw` (`x:4`; `left` padded on the right by hand) and `count` or `size()` in it, `std::stringstream`, `std::swap`,
  `std::replace` and `replace(s.begin(), ...)`, `count(s.begin(), s.end(), c)`, `std::accumulate`, `text.substr(start,
  i - start)`, a `for` with two tests and a pair's `.first` read on a record are told in Aether's words; a sort lambda
  over a pair names both keys as the record's fields, and `sorted_by` given a field the record lacks names the ones it
  has.
- `loop i in 0..3 && i < length(items)` is told `loop i in 0..min(3, length(items))`.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-06-11`.

## 2026-12-06-11

The front end, on `1.11-dev`; not a release. Messages from walks of two more C++ programs, a parser of `item:qty:price`
rows and a shortest path over a grid. Thirteen hints wrote back C++ or an Aether line that would do something else,
one of them a slice that silently took the whole row, and twelve lines had the wrong error, no hint or one that did not
fit.

- `r.substr(0, a)` was told "take a slice to the end, `r[0..length(r)]`", the length read as none; it is told `r[0..a]`.
  `r.substr(b + 1)` and `r.substr(a + 1, b - a - 1)` were told the general `r[a..a + n]`; they are told with their own
  arguments, `r[b + 1..]` and the rest, in a `let` and in the `try` hint's `try_parse_real(...)`.
- `r.find(':', a + 1)`, a search from a start, was told `index_of(r, x)`, which finds the first `:` again; it is told
  `a + 1 + index_of(r[a + 1..], ":")`, with a word on testing for -1 first.
- A loop's brace-less body was written back as C++: with `throw` in it the hint says that Aether has no exceptions,
  and a map's `qty[o.item] += o.qty` or `counts[w]++`, which stops the program on a missing key, is told `qty[o.item] =
  get(qty, o.item, 0) + o.qty`.
- `Order o{"pen", 3, 1.5};` was "missing operator or `=`" and `Grid g(rows);` was told to declare a function; both are
  told `new`, the values named by the fields in order.
- `queue<int>`, `stack<int>` and `queue<pair<int, int>>` were PREC-001, comparisons that do not chain; they are lists,
  and a pair a record. `q.pop()` is told the slice that drops the first, or the last for a stack; `pop_front` and its
  kin the first. `auto [r, c] = q.front();` over a list of records is told the record's fields, typed.
- `set<int> lens;` was told a map with Text keys, whose sorted keys put "10" before "5"; a set of numbers is told a list
  kept with `unique(sorted(...))`, and `lens.insert(x)` an append.
- `vector<vector<int>> dist(h, vector<int>(w, -1));` is told `[[-1; w]; h]`; `vector<string> rows = {` with its items
  below is told the brackets; `const int dr[] = {...};` had no hint and is told a `let` list.
- `sort` with a lambda over a function's value, `lineTotal(x) > lineTotal(y)`, is told a key field and `sorted_by_desc`;
  `transform(..., ::toupper)` is told `upper`; `string(10, '-')` is told `repeat("-", 10)`. A method's hint names a
  sibling method through `self`, `self.height()`.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-06-10`.

## 2026-12-06-10

The front end, on `1.11-dev`; not a release. Messages from walks of C++ programs and a model tester's rounds.
Nineteen hints wrote back C++ that would not compile, or an Aether line that would not do what the C++ did, and eleven
lines had the wrong error or a hint that did not fit.

- Lambdas: `accumulate(..., 0, [](int s, const Account& a) { return s + a.balance; })` was told back with its lambda,
  and in a print it was told `sum(accts)`; both are told to add in a loop. `max_element` with a comparator was told
  `real(max_of(accts))` or `max_of(accts)`, and `find_if` with a lambda was told back as written; they are told to find
  the position in a loop, then `accts[best]` (or `items[f]` when `f != -1`).
- Sorting with a comparator, `sort(items.begin(), items.end(), byQty)` or a lambda that calls a method, and
  `nums.erase(unique(...), nums.end())` were told "only a `type` declares methods"; they are told `items =
  sorted_by_desc(items, "qty");` (a method's value kept in a field first) and `nums = unique(nums);`. `sorted_by_desc`
  given a method's name is told that it sorts by a field, not "name one of the type's Int, Real or Text fields".
- Enums: `Level::High` was told to call a module's export; with `const HIGH` declared it is told `HIGH`, and lines
  that name `Level::High` or return `Level` are told `HIGH` and `-> Int`. Without the constant it is told that Aether
  has no enums and a case is a constant. In a condition without parens, `if lv == Level::High {` and `loop lv !=
  Level::High {` were "expected '{'"; they are told the same.
- `this->balance` was told `this.balance`; it is told `self.balance`, with "a method names its record `self`". A
  method's bare fields, `return qty * price;`, are told `ret self.qty * self.price;`. `best->getOwner()` keeps its
  `()`.
- `s.at(i)`, `stack.back()`, `tok.find(',')`, `tok.substr(0, comma)` and `stoi(...)` were kept in hints as written;
  they are told `s[i]`, `stack[length(stack) - 1]`, `index_of(tok, ",")`, `tok[0..comma]` and `parse_int(...)`.
  `!stack.empty()` was told `length(stack) == 0`; it is told `length(stack) > 0`.
- `nums.insert(nums.begin(), 0)` was told to build the array in a loop; it is told `nums = [0] + nums;` (and a slice
  join for `begin() + k`). `items.emplace_back("pen", 10, 1.5)` is told `new Item { name: "pen", qty: 10, price: 1.5
  }`, the values in the fields' order. A map's `count("mid")` is told `has(counts, "mid")`, the key as written.
- `while (getline(ss, tok, ';'))` over a `stringstream` was told to test `length(parts) == 1`; it is told `loop tok in
  split(line, ";") { ... }`. A counting loop with a brace-less `cout` body and a Text in it was "expected loop variable
  name"; it is told the `loop i in 0..length(nums)` form with the body in braces.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-06-9`.

## 2026-12-06-9

The front end, on `1.11-dev`; not a release. Messages from walks of three more C++ programs and a model tester's
rounds 642 to 644. Eleven lines were told the wrong error (a name not in scope, an unclosed list, a missing operator
or a function to declare), and twelve hints wrote back C++ that would not compile.

- Streams: `while (iss >> word)` and `while (cin >> x)` were SCOPE-001 for the stream and the variable; they are told
  that Aether has no streams, with the loop over the words, `loop word in parts { ... }`, or `read_line()` and
  `split(line, " ")` for stdin.
- C casts in a call's arguments, `min(3, (int)rows.size())` and `max(1.5, (double)total)`, were "expected ')' to close
  argument list"; they are told that Aether has no `(int)` cast, that `length(rows)` is an Int already, and
  `real(total)`. A counting loop's bound with a cast, `i < (int)rows.size()`, was told `0..length((int)rows)`; it is
  told `0..length(rows)`.
- `#define MAX_ITEMS 5` and `long long sum = 0;` were "missing operator or `=`"; they are told `const MAX_ITEMS: Int =
  5;` and `let sum: Int = 0;` (and the other two-word C types). `int arr[5] = {4, 8, 15};` is told `let arr: Int[] =
  [4, 8, 15];`, and `sizeof(arr) / sizeof(arr[0])` `length(arr)`.
- `vector<int> v(arr, arr + n);`, `vector<int> v(n, 7);` and `vector<double> w(4);` were told to declare a function
  with `fn`; they are told `let v: Int[] = arr;`, `[7; n]` and `[0.0; 4]`.
- `return make_tuple(lo, hi, (double)sum / v.size());` was told `ret make_tuple(...)`; it is told `ret (lo, hi,
  real(sum) / length(v));`.
- `rows.push_back({w, c});` and `accounts.push_back(Account("ann", 100.0));` were told `rows + [{w, c}]` and `[Account(
  "ann", 100.0)]`; they are told `rows = rows + [new WordCount { word: w, count: c }];`, the fields named. Braces alone
  as a value, `rows + [{w, c}]` or `let r = {w, c};`, had no hint; it is told `new T { a: x, b: y }`.
- `int evens = count_if(..., [](const Account& a) { ... });` was told back with its lambda; it is told to count in a
  loop. `reverse(rev.begin(), rev.end());` on a Text is told `rev = reversed(rev);`.
- A brace-less loop body that prints, `for (const auto& a : accounts) cout << a.owner << ": " << a.balance << endl;`,
  was "expected loop variable name", and without a Text in it was told with the `cout` kept; it is told `loop a in
  accounts { fx { println(a.owner, ": ", a.balance); } }`. `for (char c : s)` over a Text is told that each pass gives
  a one-letter Text.
- A list's smallest and largest: `auto lo = min(temps[k]);` was told `let lo = min(temps[k]);`, and that line was then
  TYPE-001 with the example `let lo: Real`; both are told `min_of(temps[k])` (`max_of` the same), and `max({lo, hi,
  n})` `max_of([lo, hi, n])`. `accumulate(temps[k], 0)` is told `sum(temps[k])`.
- `size_t pos = s.find("world");` is told `let pos: Int = index_of(s, "world");`. `if (pos != string::npos)` was
  "expected ')'" with no hint; it is told that `::` is not Aether syntax and to compare with `-1`.
- `switch (words.size())` was told `if words.size() == 3`; it is told `if length(words) == 3`.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-06-8`.

## 2026-12-06-8

The front end, on `1.11-dev`; not a release. LOOP-002 widened to a store into the loop variable's elements, and
messages from walks of four more C++ programs ahead of a model tester's C++ series (rounds 633 to 640). Seven
lines were told the wrong error (a missing operator, PREC-001, FLOW-001 or a list in a list), five hints wrote code
that would not compile, and one wrote a loop that changes nothing.

- **LOOP-002** (warning) now also fires for a store into the loop variable's elements that is never read again, `loop
  r in rows { r[0] = 9; }`: `r` is a copy, and `rows` is unchanged. A warning only (D75): the program runs as before.
- C++'s reference loop that writes its variable, `for (auto& s : scores) s += bonus;`, was told `loop s in scores { s
  += bonus; }`, which changes nothing; it is told the loop over the positions, `loop i in 0..length(scores) {
  scores[i] += bonus; }`, for a brace-less body, a braced body of one statement, and a list of Texts.
- `void addBonus(vector<int>& scores, int bonus)` was told `-> Void`, then ARR-001 once the body was mended; it is told
  `-> Int[] { ... ret scores; }` and the call `scores = addBonus(scores, ...);`. A `const` reference is told as before.
- Sets: `set<int> distinct;` and Java's `Set<String> seen = new HashSet<>();` were PREC-001, and `std::set<std::string>
  names = {"b", "a", "b"};` was told `set(...)`; they are told `let distinct: Map[Text, Bool] = {};` (with the literal's
  values as `true` keys), `distinct[k] = true;`, `has(distinct, k)` and `length(distinct)`. `distinct.insert(s.score)`
  is told `distinct[int_to_text(s.score)] = true;`.
- `vector<Student> students = {{"ann", 91}, ...};` was told `[{"ann", 91}, ...]`; it is told `[new Student { name:
  "ann", score: 91 }, ...]`, the fields named in the record's order.
- `pair<int, int> minMax(...)` and a `pair` variable were "missing operator or `=`"; the function is told `-> (Int,
  Int)`, and the variable a record, `type Pair { first: Text; second: Int; }` and `new Pair { first: "ann", second: 3
  }`, since a tuple comes only from a function's `ret`. `return {lo, hi};` was told `ret {lo, hi};`; it is told `ret
  (lo, hi);`. `auto [lo, hi] = minMax(scores);` was told about a list in a list; it is told `let (lo, hi) =
  minMax(scores);`.
- `int lo = xs[0], hi = xs[0];` was told `let lo: Int = xs[0], hi = xs[0];`; it is told one `let` for each name.
- Streams: `ostringstream out;` was "missing operator or `=`"; it is told to build a Text with `+`. `out << "[";` on a
  Text was FLOW-001, a value discarded; it is told `out = out + "[";`. `out.str()` was told `int_to_text(n)`; it is told
  to drop the call.
- `getline(ss, city, ',')` was a bare SCOPE-001; it is told `split(line, ",")`, `parts[0]` and `parts[1]`, and
  `length(parts) < 2` for a line with too few.
- A two-key `sort` with a lambda was told that only a `type` declares methods; it is told two stable sorts, the second
  key first: `students = sorted_by(students, "name"); students = sorted_by_desc(students, "score");`.
- `for (const string g : {"A", "B", "C"})` was "expected loop variable name"; it is told to name the list first, `let
  items: Text[] = ["A", "B", "C"]; loop g in items { ... }`.
- A brace-less counting loop, `for (size_t i = 0; i < names.size(); ++i) initials += toupper(names[i][0]);`, is told
  with its body, `loop i in 0..length(names) { initials += upper(names[i][0]); }`.
- `to_string(...)` in a declaration's value was kept; it is told `int_to_text(...)`.
- `cout << endl;` and a `cout` line with one value were told that `println` puts no space between the values; an empty
  line is told `println();`.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-06-7`.

## 2026-12-06-7

The front end, on `1.11-dev`; not a release. A new warning, LOOP-002, and messages from walks of two more C++ programs
ahead of a model tester's C++ series (rounds 629 to 632). Three hints wrote code that would not compile and one code
that stops on a new map key; one long hint never fired.

- **LOOP-002** (warning): a `loop x in xs` body that assigns `x` and never reads it again (`loop c in word { c =
  upper(c); }`) changes nothing in `xs`: `x` is a copy of each element. The message says so and gives the loop over the
  positions, `xs[i] = ...`, or for a Text a new text assigned after the loop. A store under an `if` whose test reads `x`
  counts. A warning only (D75): the program runs as before.
- `const int N = 4;` ("const declaration requires '= value'") and `constexpr int N = 4;` are told `const N: Int = 4;`;
  `size_t`, `int64_t`, `int32_t`, `uint64_t` and `uint32_t` are told `Int`, so `for (size_t i = 0; i < rows.size();
  i++)` is told `loop i in 0..length(rows)`.
- `enum class Dir { Up, Down };` was told to use `const` values; it is told `const UP: Int = 0; const DOWN: Int = 1;`,
  `Dir d = Dir::Down;` is told `let d: Int = DOWN;`, and `case Dir::Up:` in a `switch` is told `UP`.
- A `class` whose constructor builds a field from its argument (`Grid(int n) : cells(n, vector<int>(n, 0)) {}`) was told
  a default made of the constructor's code; a field with no literal default is told `new Grid { cells: ... }`. A map
  field is told `items: Map[Text, Int]` and `new Inventory { items: {} }`; a `string` or `vector` field with no
  initializer starts empty, as in C++, `label: Text = ""` or `xs: Int[] = []`.
- `...` copied from a hint into the program (`new Grid { cells: ... }`) was "expected an expression, found '..'"; it is
  told that it marks what to write there.
- `for (int x : xs) s += x;`, a brace-less body, was told the counting loop `loop x in 0..n`; it is told `loop x in xs {
  s += x; }`.
- `vector<pair<string, int>> rows(m.begin(), m.end());` was told that comparisons do not chain (PREC-001): its hint
  never fired. It is told `type Entry { key: Text; value: Int; }` and the loop over `sorted(keys(m))` that fills it.
- `Inventory inv;` was told `let inv: Inventory = ...;`; it is told `let inv = new Inventory { ... };`, the fields with
  no default given there.
- In a method, a field read without `self.` (`let q = items[name];`, `loop x in cells`) is told `self.items`; `for
  (auto& [name, q] : items)` there was "expected loop variable name" and is told the loop over
  `sorted(keys(self.items))`.
- `seen[word]++` on a map was told `seen[word] += 1;`, which stops on a new key; it is told `seen[word] = get(seen,
  word, 0) + 1;`. The stop on `m["a"] += 2` names the key as written, `get(m, "a", 0) + 2`. `auto it = seen.find("z");`
  was told `let it = seen.find("z");`; it is told `has(seen, "z")`, with `it->second` as `seen["z"]`.
- `do { ... } while (k < 10);` had the list of loop shapes; it is told `loop { ...; if k >= 10 { break; } }`.
- `static_cast<int>(r)` was told that comparisons do not chain (PREC-001); it is told `int(r)`, in a `cout` line too. A
  `cout` line's hint copied C's calls; `(c ? a : b)` is told `if c { a } else { b }`, `isdigit(c)` and the other C
  character tests `is_digit(c)` and the rest, `toupper(c)` `upper(c)`, and `c - 'a'` `ord(c) - ord("a")`.
- `string(n, '*')` is told `repeat("*", n)`.
- The `begin()`/`end()` algorithms: `sort` with a comparison is told `sorted_by(xs, "field")` (or `sorted_by_desc`),
  with `.first` and `.second` read as the record's `key` and `value`; plain `sort` `xs = sorted(xs);`; `reverse`
  `reversed`; `count` the counting loop; `find` `index_of`; `accumulate` `sum`.
- Text and list members: `word.substr(1, 3)` is told `word[1..4]` (C++'s second argument is a length); `word.find("LL")
  != string::npos` `index_of` or `contains`; `.c_str()` and `.data()` to leave out; `pop_back()` a slice; `back()`,
  `front()` and `at(i)` an index; `clear()` `= ""`, `= []` or `= {}`.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-06-6`.

## 2026-12-06-6

The front end, on `1.11-dev`; not a release. Messages from walks ahead of a model tester's Swift series (a seventh and
an eighth Swift program) and its C++ series (rounds 625 to 628). One hint wrote a hidden name, and one told a loop over
a map that printed in another order than C++ does.

- Swift's `mutating func restock(n: Int)` in a `struct` is told `fn restock(n: Int) -> Void { ... }`, changing the
  record's fields through `self`.
- A computed property, `var total: Double { ... }` in a type's body, is told a method, `fn total() -> Real { ret ...;
  }`, called `x.total()`.
- `var items = [Item(name: "pen", qty: 3), ...]` is told `let items: Item[] = [new Item { ... }, ...];`; the hint wrote
  `Int[]` and kept the calls.
- `while let top = stack.popLast()` (and `removeLast`, `popFirst`, `removeFirst`) is told the loop that takes the last
  (or first) value off with a slice.
- `c ? .pass : .fail` was told `?.`; it is told `if c { PASS } else { FAIL }`, the cases named once with `const`. `enum
  Grade { case pass, fail }` is told the cases as `const` values too, and a `switch` with range cases (`90...100`,
  `0..<60`) the `if` chain over the ranges.
- `Dictionary(grouping: words, by: { $0.first! })` is told the groups built in a loop.
- `let c = s[i]` on a Text, "cannot infer the type", is told `let c: Text = ...;`.
- `items.map { $0.name }.joined(separator: ", ")` is told the texts in a loop, then `join`; `items.map(\.total)` the
  list built in a loop, with the field's type or the method's `-> T`.
- `scores.max() ?? 0` is told `if length(scores) > 0 { max_of(scores) } else { 0 }`: `max_of` stops the program on an
  empty list.
- `\(grade(s))` in a text, a plain call, is told as its own argument.
- `print(counts["the"] ?? 0)` gave a second error, "Expected ':' in conditional expression."; it gives one.
- `var x = 3, y = 9` was told `let x = 3, y = 9;`, which one `let` cannot do; it is told `let x = 3; let y = 9;`.
- `swapPair(&x, &y)`, an `inout` argument, had no hint; it is told the function giving back what it changes, `let (x2,
  y2) = swapPair(x, y);`, then `x = x2; y = y2;`.
- `if let (q, r) = divide(17, 5)` was "unexpected token '='"; it is told the found flag, `let (q, r, ok) = divide(17,
  5);`, then `if ok { ... }`.
- `"a1b2c3".filter { $0.isLetter }` is told the loop over the characters with `is_alpha(ch)` (and `is_digit`,
  `is_upper`, ...); `"stressed".reversed()` is told `reversed("stressed")`, where it wrote `reversed(s)`.
- `for i in (0..<3).reversed()` is told `loop i in 2..-1 step -1 { ... }`.
- `if let at = nums.firstIndex(where: { ... })` was told the call back; it is told the position found in a loop.
- `counts.values.reduce(0, +)` is told `sum(values(counts))`; `Int.random(in: 1...6)` `1 + random(6)`, inside `fx`;
  `String(w)` of a word from `split` that it is `w`; and `nums.indices.count` `length(nums)`.
- C++'s run of `#include` lines and `using namespace std;` was told one line a round; the hint names the run, "leave out
  lines 1 to 8".
- `#include <map>` (and `<sstream>`, `<algorithm>`, `<iomanip>`, ...) was told `use "module_name";`, a module that is
  not there; an angle-bracket header is told a C or C++ header to leave out.
- `struct Stats { int low; ...; Stats(): low(0), ... {} };` is told the record with its defaults, `type Stats { low: Int
  = 0; ... }`, and `new Stats { }`.
- `map<string, vector<int>> temps;` was told `= ...;`; it is told `= {};` (a `vector` `[]`, a `string` `""`), and
  `string city, temp;` a `let` for each name.
- `stringstream ss(line);` with `getline(ss, city, ',')` is told `split(line, ",")` and the parts by position, under the
  names the `getline`s gave them.
- `try { int t = stoi(temp); ... } catch (...)` is told `let (t, ok) = try_parse_int(temp);`; `++skipped;` is told
  `skipped += 1;`.
- `temps[city].push_back(t)` on a map of lists was told `__aether_mr_1 = __aether_mr_1 + [v];`, a hidden name; it is
  told `temps[city] = get(temps, city, []) + [t];`.
- `cout << fixed << setprecision(1);` was told `print(fixed, setprecision(1));`; it is told to leave the line out and
  print a Real with `format_float(x, 1)`, which a later `cout` line's hint repeats.
- `for (const auto& kv : temps)` over a map is told `loop k in sorted(keys(temps))`: C++'s `map` goes in key order and
  Aether's in the order the keys were added, and the plain loop printed the cities unsorted.
- `auto lo = *min_element(xs.begin(), xs.end());` is told `min_of(xs)`, and `accumulate(...)` and
  `static_cast<double>(...)` `sum(xs)` and `real(...)`.
- `return 0;` at the end of `fn main() -> Void` was told `ret 0;`; it is told to leave it out.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-06-5`.

## 2026-12-06-5

The front end, on `1.11-dev`; not a release. Messages from a walk ahead of a model tester's Swift series (rounds 622 and
623) through a sixth Swift program; one hint named a builtin that does not exist.

- C#'s `double.TryParse(s, out var x)` was told `try_parse_float`, which is not a builtin; it is told `try_parse_real`.
- `split(...).map(String.init)` (and `.map { String($0) }` on texts) is told that the values are Text already.
- `parts.compactMap { Int($0) }` was "missing operator or `=` between `compactMap` and `{`"; it is told the loop that
  keeps the numbers with `try_parse_int` (`Double($0)`: `try_parse_real`).
- `var seen = Set<Int>()` was told `let seen = Set<Int>();`; it is told that a map with `true` values is the set,
  `let seen: Map[Text, Bool] = {};`, and `seen.insert(n)` on one is told `seen[int_to_text(n)] = true;`.
- `if let big = nums.first(where: { $0 > 5 })` was told `let big = nums.first(where:;`; it is told the position found in
  a loop, then `if at >= 0 { let big = nums[at]; ... }`.
- `print(String(format: "%.2f", area))` gave two errors, the second about a print format spec; it gives one, told
  `format_float(area, 2)` (`"%d"`: `int_to_text(n)`). `print(String(repeating: "-", count: 10))` loses the same second
  error.
- `repeat { ... } while i < 3` is told `loop { ...; if i >= 3 { break; } }`.
- `nums.forEach { print($0) }` is told `loop x in nums { println(x); }`.
- `Double.pi`, `Math.PI` and `math.pi` were told the conversions or the math functions; they are told that there is no pi
  constant, `let pi: Real = 4.0 * arctan(1.0);`.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-06-4`.

## 2026-12-06-4

The front end, on `1.11-dev`; not a release. Messages from a walk ahead of a model tester's Swift series (rounds 618 to
620) through a fifth Swift program; one hint of `2026-12-06-2` was wrong.

- `\(c.count)` in a text, `c` a record with a `count` field, was told `length(c)`; only a list's or a text's `count` is
  told `length(...)`.
- `class Counter { var count = 0; var name: String; init(...) ...; func ... }` (and a `struct` with methods) is told
  the record in its own fields, `type Counter { count: Int = 0; name: Text; }`, the methods as `fn` inside it, and
  `new Counter { name: ... }`; it was the general hint.
- `func minMax(_ xs: [Int]) -> (Int, Int)` is told `fn minMax(xs: Int[]) -> (Int, Int) { ... }`.
- `for key in freq.keys.sorted()` is told `sorted(keys(freq))`; `xs.sorted(by: >)` is told `sorted_desc(xs)`, where
  "give them in order, without names" led to `sorted(>)`.
- `nums.map { String($0) }.joined(separator: "-")` is told the texts built in a loop with `int_to_text`, then `join`.
- `let evens = (1...10).filter { $0 % 2 == 0 }` had no hint; it is told the loop over `1..11`.
- At the top of a file, `print(lo, hi)` is told `fx { println(lo, " ", hi); }`: Aether puts nothing between values.
- `\(xs.filter { $0 > 70 }.count)` in a text is told the counting loop on the lines above.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-06-3`.

## 2026-12-06-3

The front end, on `1.11-dev`; not a release. Messages from a walk ahead of a model tester's Swift series (rounds 613 to
617) through a fourth Swift program, and the rest of the series' file.

- `avgs.append(StudentAvg(name: name, avg: avg))` was told `avgs = avgs + [StudentAvg(name: name, avg: avg)];`, which
  kept the Swift initializer; it is told `new StudentAvg { name: name, avg: avg }`.
- `switch s {` over literal cases is told the `if` chain in the program's own words, `if s == "circle" { ... } else if
  s == "square" { ... } else { ... }`.
- `Array(repeating: 0, count: 5)` is told `[0; 5]`; the `var` hint copied the call. `Array(...)` around a list is
  told that a list is used as it is.
- `items.filter { $0.qty > 0 }.map { $0.name }`, `items.map { $0.name.uppercased() }` and `items.reduce(0) { $0 +
  $1.qty }` were a bare "write a `loop`"; they are told the loop in the line's own words, the list typed by the
  record's field. `xs.reduce(0) { $0 + $1 }` is told `sum(xs)`.
- `items.contains(where: { $0.name == "nut" })` was told `contains(items, where: { ... })`; it is told the test in a
  loop.
- `for (i, it) in items.enumerated()` over records was told the record's fields; it is told the positions.
- `grid[0] ?? -1` was told `get(grid, 0, -1)`, a map read; it is told `if length(grid) > 0 { grid[0] } else { -1 }`.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-06-2`.

## 2026-12-06-2

The front end, on `1.11-dev`; not a release. Messages from a model tester's Swift series (rounds 610 to 612) and a walk
ahead of it through a third Swift program.

- `guard parts.count == 3 else { ... }` was told `if !(parts.count == 3) { ... }`, which kept Swift's `count`; a
  `guard` test is told in Aether's words with one comparison turned over, `if length(parts) != 3 { ... }`.
- `avgs.append(x)`, `.push(x)` and `.add(x)` are told `avgs = avgs + [x];` with the value itself, and
  `xs.append(contentsOf: ys)` is told `xs = xs + ys;`.
- `Double(n)` is told that Aether's type is `Real`, `real(n)`; it was "did you mean `double`?".
- `print("\(s.name): \(String(format: "%.1f", s.avg))")` stopped with no hint; it is told the values as their own
  arguments, `println(s.name, ": ", format_float(s.avg, 1))`. `\(xs.count)` in a text is told `length(xs)`.
- At the top of a file, a call that needs an `fx` block is told `fx { print(...); }`, and `println` when nothing in the
  file ends a line.
- `words.max(by: { ... })` was told `max_of`, which compares the values themselves; it is told to keep the best in a
  loop. `.map { $0.price }.reduce(0, +)`, `.filter { ... }.count` and `.filter { ... }` are told the loop that does it.
- `xs.sort()` as a statement is told `xs = sorted(xs);`; `if let i = xs.firstIndex(of: v)` is told `index_of`;
  `hasPrefix` and `hasSuffix` are told `starts_with` and `ends_with` with the call's own values; `dropFirst()` is told
  the slice from 1; a force unwrap keeps a method's parentheses.
- `for (x, y) in zip(a, b)` was told to loop over the positions of a list named `zip`; `zip` is told that Aether has
  no zip, with the loop over both lists' positions.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-06-1`.

## 2026-12-06-1

The front end, on `1.11-dev`; not a release. Messages from a model tester's Swift series (rounds 603 to 609) and a walk
ahead of it through a second Swift program; one hint led to a loop one pass short.

- Kotlin's `for (i in 1..n)` (and Swift's `1...n`) was told `loop i in 1..n`, which leaves out the last pass; it is
  told `loop i in 1..n + 1`, and `..<` is told the range in its own bounds, `0..n`.
- `struct StudentAvg {` with `let` fields is told the whole record, `type StudentAvg { name: Text; avg: Real; }`.
- `var counts: [String: Int] = [:]` (and Kotlin's `val`) in a record's body was "the name comes first: `counts:
  var`"; it is told `counts: Map[Text, Int];`, leaving out the empty default, and a literal default is kept.
- Swift's `init() {}` and Kotlin's `constructor(...)` in a record's body are told that Aether has no constructors.
- `func add(_ w: String) {` in a record's body was "the name comes first: `add: func`"; a `func` or `fun` with typed
  parameters, in a body or at the top, is told the function in Aether's words, `fn add(w: Text) -> Void { ... }`.
- `if let n = Int(s)` is told `let (n, ok) = try_parse_int(s);` and `if ok { ... }`; it was told to test `n != nil`.
- `Int(s) ?? 0` and Kotlin's `s.toIntOrNull() ?: 0` are told `try_parse_int(s)`; they were told of maps and records.
- `text.split(separator: " ")`, `xs.joined(separator: ", ")`, `s.replacingOccurrences(of: a, with: b)` and
  `String(repeating: "-", count: 10)` are told `split`, `join`, `replace` and `repeat` with the call's own values.
- `let ks = m.keys.sorted()` was asked for a type with `let ks: Real` as the example; it is told `sorted(keys(m))`.
- `return n * 2` is told `ret n * 2;`, `print(i, terminator: " ")` is told `print(i, " ")`, and `Counter()` for a
  record is told `new Counter { counts: ... }` with the record's own fields.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-05-32`.

## 2026-12-05-32

The front end, on `1.11-dev`; not a release. Messages, and one warning, from a model tester's Swift series (round 602) and a walk ahead of it.

- Swift's `import Foundation` (and Kotlin's, Node's and more of Python's libraries) is told that Aether's builtins need
  no import; it was "imports are written `use "module_name";`", which led to a module that is not there.
- `let name: String` in a record's body is told that a field is `name: Text;`; it was "'let' is a reserved keyword"
  with "rename it (e.g. `letValue`)".
- `var scores = [String: [Int]]()` is told `let scores: Map[Text, Int[]] = {};`; it was `let scores: Int[] =
  [String: [Int]]();`.
- `row.components(separatedBy: ",")` is told `split(row, ",")`; `list.reduce(0, +)` is told `sum(list)`.
- `guard let n = Int(s) else { ... }` is told `let (n, ok) = try_parse_int(s);` and `if !ok { ... }`; a plain `guard c
  else { ... }` is told the opposite test in the line's own words.
- `scores[parts[0], default: []].append(n)` is told `scores[parts[0]] = get(scores, parts[0], []) + [n];`; a key with
  its own `[` was read from the inside, "`get(parts, 0], [])`".
- `avgs.sorted { $0.avg > $1.avg || ($0.avg == $1.avg && $0.name < $1.name) }` on a list of records is told
  `sorted_by_desc(sorted_by(avgs, "name"), "avg")`; it was `sorted(avgs)`, which stops at run time.
- `StudentAvg(name: name, avg: avg)` is told `new StudentAvg { name: name, avg: avg }`, the call's own values.
- A Swift `\(...)` around an expression in a text, `print("above 70: \(xs.filter { $0 > 70 }.count)")`, printed as
  written with nothing said; it is warned (FMT-001), and the program runs as before.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-05-31`.

## 2026-12-05-31

The front end, on `1.11-dev`; not a release. A D75 silent-wrong fix (D119, the owner's yes of 2026-12-05).

- A file's declarations are read ahead past a top-level statement. The forward scan stopped for good at the first
  top-level statement, or at a declaration that did not parse, so a record type or function declared below one
  was unknown above it: `let v = es[0].value * 3;` with a Real `value` of 7.5 printed `22`, and now prints `22.5`;
  `sorted_by(es, "key")` on that type was a false FIELD-002, and a call of a function declared below a statement
  was an uncoded "expects 0 arguments"; both now run (`type_below_statement_pass`, `fn_below_statement_pass`).
  The scan steps over a statement, or a declaration it cannot parse, to the next declaration at bracket depth 0.

Re-grading 44,217 archived attempts (25,978 guided, 18,239 from the fine-tuned models): every attempt grades as it did on `2026-12-05-30`, so no archived program changes class.

## 2026-12-05-30

The front end, on `1.11-dev`; not a release. Messages only.

- A record type below a declaration that does not parse is never read ahead, so `sorted_by(es, "key")` above it
  said "Unknown field 'key' in type 'Entry'", though `Entry` has one (a model tester's round 595: C#'s `{` doubled
  under a loop head left a block open, and `type Entry` at the foot sat inside `type Program`). When the file
  declares the type, the file's own error now comes first (`sorted_by_type_below_error_fail`).
- `type Name` inside another type's body was "'type' is a reserved keyword and cannot be used as a field name"; it
  is told that types do not nest and a `}` above is missing, naming a `{` doubled under a line that already ends
  with `{` when there is one (`type_inside_type_fail`). A field named `type` keeps the reserved-name message.
- C#'s `Parallel.For(0, n, i => work(i));` was told that Aether has no `=>`; it is told the par loop in the line's
  own words, `par i in 0..n { work(i); }` (`csharp_parallel_for_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-05-29`.

## 2026-12-05-29

The front end, on `1.11-dev`, with pscal-core and rea at new pins; not a release. The last two items of another
model's list for 1.2 (D118), as the owner chose them; every program that compiled before compiles and prints as
before.

- `par i in a..b { call(...); }` runs its calls once for each `i` from `a` up to but not including `b`, on one
  worker per core, each over a share of the range, and waits for all of them; it was SYN-001. `a` and `b` are
  evaluated once, and an empty range runs nothing. As in `par { }`, the body holds calls only and their output
  comes in no fixed order. A call may pass scalars and `xs[i]`, an array indexed by the loop's own name: each
  worker gets its own slice of `xs`, whose records are the caller's, so a call that writes `xs[i].f` writes the
  caller's record. A whole array or record passed to a call would be shared by every worker and is PAR-001, with
  the hint to pass `xs[i]` or copy the fields it reads into scalars (`par_loop_records_pass`,
  `par_loop_lines_pass`, `par_loop_mixed_pass`, `par_loop_show_pass`, `par_loop_shared_array_fail`,
  `par_loop_shared_record_fail`, `par_loop_statement_fail`). `par` followed by anything else is told both forms
  (`par_loop_fail`).
- `aether --check-cost prog.aether` (it implies `--no-cache`) times each call of a function whose `@cost` budget is
  in `ms` or `s`, and at exit warns on stderr, once per function, "`slow` ran over its @cost budget of 5 ms in 2 of
  2 calls; the longest took 31 ms." (COST-001); the exit code is unchanged. A budget in `ns`, `us` or steps is left
  unchecked and told so at compile time (COST-001). Without the flag `@cost` stays decorative
  (`cost_check_over_pass`, `cost_check_unit_warn_pass`, `cost_check_off_pass`).
- pscal-core adds the engine builtins behind them, `aether_cpu_count()` and `aether_cost_note(name, budget, t0)`;
  rea's shared driver takes the flag.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-05-28`.

## 2026-12-05-28

The front end, on `1.11-dev`; not a release. Messages only.

- `foreach (var line in lines)` with C#'s `{` on the next line was told `loop line in lines { ... }`, and a model
  tester put a `{` on the head line above the one already there (round 586); it is told `loop line in lines`, the
  `{` on the next line kept as it is (`csharp_foreach_fail` updated, `csharp_foreach_same_line_fail`).
- An unclosed block whose source has a `{` alone on the line right under one that already ends with `{` was
  "expected '}' to close block" with no hint; it is told that the second `{` opens a block of its own, and to leave
  one of the two out (`brace_doubled_open_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-05-27`.

## 2026-12-05-27

The front end, on `1.11-dev`; not a release. Messages only.

C# habits named (walk-aheads of a model tester's C# series, rounds 578 and on; its file, and a second one written
ahead of it, reach the right output on this build by following each message):

- `class Program` with its `{` on the next line, holding `static void Main()`, was told the record form; it is told
  to leave out `class Program {` and its closing `}`, as Java's `public class Main {` was
  (`csharp_class_program_fail`). Once `class` became `type`, `static void Main()` inside it was told the method
  form, `fn Main() -> Void { ... }`, and the file then ended at ENTRY-001 "nothing to run" with the hint to add
  `fn main`; both now say the entry point is a top-level `fn main() -> Void { ... }`, never a method, and to leave
  out `type Program {` and its closing `}` (`csharp_main_in_type_fail`, `entry_main_method_fail`).
- `var lines = new List<string> { "a", "b" };`, `var xs = new int[] { 3, 1, 2 };`,
  `var values = new Dictionary<string, double>();` and `var parts = line.Split(',');` were told
  `let lines = new List<string> ...;`, the value as written; they are told `let lines: Text[] = ["a", "b"];`,
  `let xs: Int[] = [3, 1, 2];`, `let values: Map[Text, Real] = {};` and `let parts: Text[] = line.split(",");`
  (`csharp_var_new_list_fail`, `csharp_var_new_array_fail`, `csharp_var_new_dictionary_fail`,
  `csharp_var_split_char_fail`). `double price = double.Parse(parts[2]);` is told
  `let price: Real = parse_float(parts[2]);`, and `int.Parse`, `Integer.parseInt`, `Convert.ToInt32` and
  `Convert.ToDouble` the same way (`csharp_double_parse_decl_fail`).
- A `var` whose value is longer than 80 characters and has no Aether form was written back cut at 80, inside a text
  when one fell there (`let lines = new List<string> { ..., "thing;`, a model tester's round 581); the value is
  written `...`, a list's type kept (`let names: Text[] = ...;`) (`var_long_value_fail`, `var_long_list_fail`).
- `foreach (var line in lines)` was told `loop item in items { ... }`; it is told `loop line in lines { ... }`,
  with no parentheses and no type on the loop variable (`csharp_foreach_fail`). Over LINQ's
  `values.OrderByDescending(kv => kv.Value).ThenBy(kv => kv.Key)` on a map it is told the entries recipe: a
  `type Entry { key: Text; value: Real; }`, the loop that fills it, and
  `sorted_by_desc(sorted_by(es, "key"), "value")` (`csharp_linq_orderby_fail`).
- `int.TryParse(parts[1], out int qty)` was told `let (n, ok) = try_parse_int(t);`, then a second error for the
  `int`; it is one error, told `let (qty, ok) = try_parse_int(parts[1]);` before the line (`try_parse_float` for
  `double.TryParse`). When a test before it on the line guards the index,
  `if (parts.Length != 3 || !int.TryParse(parts[1], out int qty))`, the message says to give that test an `if` of
  its own first (`csharp_out_arg_fail` updated, `csharp_out_arg_double_fail`, `csharp_out_arg_guarded_fail`).
- `Console.WriteLine($"{kv.Key}: {kv.Value:F2}");` was told `println("n = ", n)`; it is told the line's own call,
  `fx { println(kv.Key, ": ", format_float(kv.Value, 2)); }`, with `print` for `Console.Write`, `{x:F2}` as
  `format_float(x, 2)` and `values.Values.Sum()` as `sum(values(values))`. A `$"..."` that is not printed is told
  to pass the values to `println`, or to join texts with `+` (`csharp_interp_writeline_fail`,
  `csharp_interp_sum_chain_fail`, `csharp_interp_in_fx_fail`, `csharp_interp_let_fail`).
- `parts.Length` was "identifier 'Length' not in scope.", told `length(...)`; it is told `length(parts)`, as
  `parts.Count` is (`csharp_length_fail`). `values.ContainsKey(parts[0])` was told `has(values, k)`; it is told
  `has(values, parts[0])`, the call's own argument (`csharp_containskey_fail`).

Also: a message that writes back a line holding `has_toon()` or `has_ai()` wrote the call the compiler makes of it,
`if hasextbuiltin("yyjson", "YyjsonRead") {`; it writes the program's own (`if_no_brace_has_toon_fail`; found by
the diagnostics census, `tests/diag_census/2026-12-05-27.md`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-05-26`.

## 2026-12-05-26

The front end, on `1.11-dev`; not a release. Two forms that were errors (D118), destructure names checked as a
`let`'s, missing map keys told in the source's words, and two warnings. Every program that ran to the end before
still does.

- A method can return a tuple: `fn split() -> (Int, Int)` inside a `type` (was TUP-001 "only supported on
  top-level functions"). Its call is destructured (`let (a, b) = v.split();`, `self.split()` in another method),
  bound (`let t = v.split();`), read by position (`v.split().1`), checked by `@post` (`result.0`) and forwarded
  (`ret v.split();`); two types may each have a tuple method of the same name (`tuple_method_pass`).
- An array `+` as a list element is built ahead of the statement as a call's argument is,
  `table = table + [w + [entry[0]]];` (was TYPE-001), unless another call of the statement runs first
  (`list_element_concat_lift_pass`, `list_element_concat_after_call_fail`). It was the one error in another
  model's 1.2 showcase program, whose four stages now pass.
- `let (a, b) = ...` names are checked as a `let`'s. One naming a parameter that the call reads,
  `let (left, pos) = parseFactor(s, pos);`, handed the call a new, empty `pos` and stopped at run time; it is
  NAME-001 now, with the hint to destructure into a new name and assign it. One already declared in the same
  block, or differing from one only by case, was the backend's uncoded "duplicate variable", now NAME-001. A name
  that shadows a parameter the call does not read, a global or an outer block's local still runs as before
  (`tuple_destructure_redeclare_fail`, `tuple_destructure_shadow_pass`).
- A Text joined with a list as the whole value of a `let`, an assignment or a `ret` (`let a: Text = "xs " + xs;`)
  was taken for an array `+` and drew TYPE-001 errors about Char and Int (1.1 as well). It now gets the list-join
  warning and runs, as it does elsewhere (`text_join_list_warn_pass`).
- `_` used twice in one block's destructures, `let (_, a) = f(); let (_, b) = g();`, was the uncoded "duplicate
  variable"; NAME-001 now says `_` is an ordinary name, not a placeholder, and to give each unused value its own
  name (`tuple_underscore_twice_fail`).
- A missing map key under `m[k] += v` is told the statement in the source's words when the key is an element
  (`totals[parts[0]]`) or the right side is a call or an expression (`parse_int(parts[1])`, `x div 2`), taken as the
  line has it; the plain read of such a key names it too, `has(totals, parts[0])` (`map_key_plus_assign_call_fail`,
  `map_key_read_index_fail`). It was the key's value, `"ann"` (a model tester's round 576).
- A warning only: writing to a slice, `xs[a..b] = ys;`, changes the slice's copy and leaves `xs` as it was (1.1 as
  well); it now draws ARR-001 and runs as before (`slice_assign_copy_warn_pass`).

Re-grading 44,217 archived attempts moves 31 against `2026-12-05-25`. 24 leave a coded error (TUP-001 on a tuple-return
method) for a wrong answer of their own: 22 are one model's LRU caches (a `ret` out of `main` on the first miss, an
eviction order unlike the task's) and two a quicksort that writes into slices, now warned. 3 pass. 4 leave an uncoded
error for NAME-001: three re-declare in a destructure a parameter the call reads, one uses `_` twice.

## 2026-12-05-25

The front end, on `1.11-dev`, with pscal-core at a new pin; not a release. Twelve new builtins and three forms that
were errors (D118, from another model's list for 1.2); every program that compiled before compiles and prints as
before, unless it declares a function of one of these names, which still wins over the builtin.

- JSON out: `toon_encode(v)` writes an Int, Real, Text, Bool, list, `Map[Text, T]` or record as JSON text, nested
  records and lists of records included, so a program needs no hand-escaped quotes; `json_escape(t)` escapes a Text
  for use inside a JSON string. The engine's records carry no field names, so the front end passes `toon_encode`
  the field names of its argument's declared type (a type from a `use`d module included); a record whose type the
  compiler cannot see stops with "the field names of this record are not known here" and the hint to give it a
  declared type (`json_out_pass`, `toon_keys_pass`).
- `toon_keys(node)` lists a TOON object's keys in document order, `[]` for any other node (`toon_keys_pass`).
- Bytes of an `MStream`: `mstream_byte_at(ms, i)` (0 to 255; outside the stream it stops and says the range),
  `mstream_bytes(ms)` as an `Int[]`, NULs included, and `mstream_write_bytes(ms, bytes)`, which stops on an element
  outside 0 to 255 before writing any (`mstream_bytes_pass`, `mstream_byte_at_range_fail`,
  `mstream_write_bytes_range_fail`).
- Checked writes, in an `fx` block like the writes they mirror: `try_write_file(path, text)`,
  `try_append_file(path, text)` and `try_mstream_save(ms, path)` return `false` where `write_file` would stop
  (`checked_writes_pass`, `checked_write_needs_fx_fail`).
- On an ascending `Int[]`, `Real[]` or `Text[]`: `binary_search(xs, x)` (the first index of `x`, or -1) and
  `lower_bound(xs, x)` (the first index not below `x`); `unique(xs)` keeps each value's first occurrence, in order
  (`search_unique_pass`).
- Read straight off the program's own call: a tuple position (`pair().0`, was TUP-001), a field (`makePt(3).x`, was
  FIELD-002) and a method (`makeC(4).twice()`), and an array `+` as a call's argument (`solve(cols + [c], n)`, was
  TYPE-001). The call, or the `+`, runs ahead of the statement into a hidden variable, so each call still runs once.
  When another call of the same statement runs before it, moving it would change the order of the calls, so that
  case keeps its error, now worded to say so. A loop condition, the right of `&&` or `||`, an `if` branch and an
  `else if` condition evaluate theirs where they stand, and a `@pre` or `@post` clause ahead of its test
  (`call_result_lift_pass`, `own_call_field_fail`, `field_off_call_fail`, `array_plus_expr_fail`).

Re-grading 44,217 archived attempts moves 35 against `2026-12-05-24`, all of them out of a coded error. 18, all
fine-tuned models' answers, call `toon_keys`; the other 17 read a tuple position off a call or pass an array `+`
(`solve(cols + [c], n)`). 20 now pass and 14 print a wrong answer of their own making (a stack walked in reverse,
`print` with no newline, a digit count never raised). One stops with an uncoded "Cannot assign NIL to integer": past
its `parse_expr(e, 0).0` it re-declares a parameter in a destructure that reads it, `let (left, pos) = f(s, pos);`,
which `2026-12-05-24` lets through as well.

## 2026-12-05-24

The front end, on `1.11-dev`; not a release. A warning only: every program compiles and prints as before.

- An `if` or `else` with no `{` takes the next statement as its whole body (spec §6). Written as a Ruby or Python
  block, `if !ok` above two indented lines, the second line ran every time without a word, and a `}` under the
  `if` closed the loop instead, so the error came lines later on a `}` that "closes no `{`" (a walk-ahead of a
  model tester's Ruby series, round 567). The head is now warned: "the `if` on line 8 has no `{`, so its body is
  line 9 alone: line 10, indented with it, runs every time", with the hint "write `if !ok {`, and a `}` after the
  lines it guards."; over a `}`, "... and the `}` on line 6 closes the block around it". A one-line body, and a `}` that
  closes a block opened at the `if`'s own level, draw nothing (`unbraced_if_run_on_warn_pass`,
  `unbraced_else_run_on_warn_pass`, `unbraced_if_closer_fail`, `unbraced_if_quiet_pass`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-05-23`.

## 2026-12-05-23

The front end, on `1.11-dev`, with pscal-core at a new pin; not a release. Performance and a runtime message; every
program prints what it printed before.

- `xs = xs[0..b]` (and `xs[..b]`) copied the kept elements one by one into a temp and assigned it back, so a stack
  popped by slicing, `st = st[0..length(st) - 1]`, cost the whole stack on every pop: 8,000 pops took 5.3 s
  (another model's showcase programs). It now shrinks `xs` in place after the same bounds checks, and pscal-core
  shrinks an array nothing else holds without copying it (a shared one is still copied): 8,000 pops take 8 ms
  (`slice_shrink_in_place_pass`, `slice_shrink_empty_fail`, `slice_shrink_past_end_fail`).
- A missing map key read through a variable was told `use has(counts, "b") or get(counts, "b", default)`, the
  key's value where the source has `w`, and a hurried model could copy the `"b"` into a line run for every key. It
  is told in the source's names, `use has(counts, w) or get(counts, w, default)`, and `counts[w] += 1` is told the
  statement: `` `counts[w] += 1` reads the key first: write `counts[w] = get(counts, w, 0) + 1;` ``
  (`map_key_plus_assign_fail`, `map_key_read_name_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-05-22`.

## 2026-12-05-22

The front end, on `1.11-dev`; not a release. Messages only.

- A block left open, with the indentation showing which one (`loop w in ...` indented back to the level of the
  `loop line in ...` above it, whose `}` was missing), was told "expected '}' to close block (opened at line 1)":
  the outermost block, while the hint named the inner one. A `}` added at the end compiled with the second loop
  inside the first and printed wrong counts (a model tester's round 562 asked about the pair). The head line now
  says it: "by the indentation, the `}` missing is the one of line 4's block, above line 8, not one at the end"
  (`ruby_missing_brace_by_indent_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-05-21`.

## 2026-12-05-21

The front end, on `1.11-dev`, with rea at a new pin; not a release. Messages only.

- `counts.keys.sort.each do |w|` was told one method at a time, `keys(counts)`, then `sorted(...)`, then the loop:
  three steps, each right (a model tester's rounds 555 to 557). A Ruby chain of `keys`, `values`, `sort` and
  `reverse` before `.each` is told whole: `loop w in sorted(keys(counts)) { ... }` (`ruby_chain_each_fail`).
- `puts "words #{counts.values.sum}"` was told `fx { println("words ", counts.values.sum); }`, Ruby kept in the
  hint; a chain of those methods and `sum`, `size`, `length`, `count`, `upcase` and `downcase` is written as the
  calls, `sum(values(counts))`, and `puts words.sort` is told a loop, as `println` of a list is TYPE-001
  (`ruby_puts_chain_fail`, `ruby_puts_chain_bare_fail`).
- After `line = w + "!"` with no `let`, each later use of `line` in the function was told "declared on line 4,
  inside a block or loop that has ended: declare it before that block", against the first message's `let`. The
  first message stands for them (rea) (`ruby_bare_assign_later_use_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-05-20`.

## 2026-12-05-20

The front end, on `1.11-dev`, with rea at a new pin; not a release. Messages and a warning only.

- A template with an index or a field, `#{counts[w]}` or `${e.key}`, was left in the text by the FMT-001 hint
  (`w + ": #{counts[w]}"`); it is read whole, and a list's item or a map's value is written with its type:
  `w + ": " + int_to_text(counts[w])`, `println(w, " has ", counts[w])`. A template warning waits while the parse
  has an error, as the text may be cut short there (`ruby_template_index_warn_pass`).
- `["b a", "a c a"].each do |line|` was told `loop line in ["b a", "a c a"] { ... }`, which is TYPE-001 in turn (a
  model tester's round 552); it is told the typed `let` first, `let items: Text[] = ["b a", "a c a"];`, then
  `loop line in items { ... }` (`ruby_list_literal_each_fail`).
- `line = w + "!"` with no `let`, after a `loop line in ...` had ended, was told "'line' is declared on line 4,
  inside a block or loop that has ended: declare it before that block", which sent the model to the other loop
  (round 550's file). A plain `=` is a new name: it is told `let line: Text = ...;` (rea; a read of the name
  keeps the old hint) (`ruby_reused_loop_name_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-05-19`.

## 2026-12-05-19

The front end, on `1.11-dev`; not a release. Messages only.

- `if !(parts[1] =~ /\d+/)`: the `=~` hint gave one statement, `let (n, ok) = try_parse_int(parts[1]);`, and a
  model copying it in place of the test lost the `if`, so the skip below ran for every entry (a model tester's round
  545). In a test (`if`, `if !(...)`, `elsif`), the hint now says to parse on the line before and writes the test,
  `if !ok { ... }` or `if ok { ... }` (`ruby_regex_not_fail`; `ruby_regex_fail` checks the test too).
- A Ruby `{ |...| }` block after a method, `totals.sort_by { |name, total| ... }`, drew "missing operator or `=`",
  and a model put an `=` before the block (round 549); it is "a `{ |...| }` block is not Aether syntax.", told the
  loop in the block's own names. On an indented line outside any function, the hint says so and names the
  declaration above and the line it closes at, as a `}` closed it too soon. A block after `=` is named the same way
  (`ruby_block_outside_fail`, `ruby_brace_block_fail`, `ruby_block_value_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-05-18`.

## 2026-12-05-18

The front end, on `1.11-dev`; not a release. Messages and a warning only.

- A text that carries a Ruby `#{n}`, a Kotlin `${n}` or `$n`, or a Swift `\(n)` away from a print, as the value of a
  `let`, an assignment or a `ret` (or a piece of a `+` chain there), kept the text as written and nothing said so.
  It draws the FMT-001 warning, the program running as before, with the parts joined by `+` and each number written
  `int_to_text(n)` or `real_to_text(x)`: `let line: Text = "#{name}: #{total}";` is told
  `name + ": " + int_to_text(total)`. A bare `{n}`, the mark a `replace` fills, draws nothing
  (`ruby_template_let_warn_pass`, `kotlin_template_assign_warn_pass`, `swift_template_ret_warn_pass`,
  `text_replace_mark_pass`).
- Ruby's `count ||= 0` was "expected an expression after '||', found '='." with no hint; it is "`||=` is not Aether
  syntax.", told `let count: Int = 0;` for a name with no `let`, `if !has(m, k) { m[k] = ...; }` for a map key, and
  `ok = ok || ...;` for a Bool (`ruby_or_assign_fail`, `ruby_or_assign_key_fail`, `ruby_or_assign_bool_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-05-17`.

## 2026-12-05-17

The front end, on `1.11-dev`; not a release. Messages only.

More Ruby habits named (walk-aheads of a model tester's Ruby series, rounds 538 and on; its file reaches the right
output on this build by following each message):

- `name, score = e.split(":")` was told the tuple form `let (name, score) = ...;`, which failed in turn, and
  `let (name, score) = e.split(":");` was TUP-001 with a hint about tuple-return functions; both are told that a
  split gives a list, read by position: `let parts: Text[] = e.split(":"); let name: Text = parts[0]; ...`
  (`ruby_split_pair_fail`, `ruby_split_tuple_fail`).
- `parts[1] =~ /\d+/` was "expected an expression after '=', found '~'." with no hint; it is "`=~` is not Aether
  syntax.", told `let (n, ok) = try_parse_int(parts[1]);` and `contains` (`ruby_regex_fail`).
- `next` was "this expression has no effect."; it is told `continue;`, and `next if c` `if c { continue; }`
  (`ruby_next_fail`, `ruby_next_if_fail`).
- `total.to_s`, `parts[1].to_i` and `total.to_f`, with no parentheses, drew a field-read message; they are told
  `int_to_text(total)`, `parse_int(parts[1])` and `Real(total)`. A method hint on an Int or a Real, or on a receiver
  that is not a plain name, writes the receiver as the file has it (`ruby_to_s_fail`, `ruby_to_i_index_fail`,
  `ruby_to_f_fail`).
- `"=" * 40` was told `ord(c)` and `parse_int(t)`; it is told `repeat("=", 40)` (`ruby_text_repeat_fail`).
- `chomp`, `include?("c")` and `key?("a")` are told `trim(s)`, `contains(lines, "c")` and `has(counts, "a")`
  (`ruby_chomp_fail`, `ruby_include_fail`, `ruby_key_fail`).
- `puts "#{name}: #{total}"` is told the line's own call, `fx { println(name, ": ", total); }`
  (`ruby_puts_template_fail`; `ruby_puts_fail` updated).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-05-16`.

## 2026-12-05-16

The front end, on `1.11-dev`; not a release. Messages only.

- `val top = counts.entries.sortedByDescending { it.value }.take(3)` was told `let top =` with the Kotlin lambda
  written back as if it were Aether; a value with a closure in it is written `...` (a model tester's round 532;
  `tests/fx/diag/kotlin_val_closure_fail`).
- `.take(3)` on a call's result was told `xs[0..min(n, length(xs))]`, names the file does not have (round 534); the
  slice hints write the count, and a call's list is named first: `let all = sorted(xs);`, then
  `all[0..min(2, length(all))]` (`ruby_take_call_fail`; `kotlin_take_fail` and `swift_prefix_fail` updated).

Ruby habits named (a walk-ahead of the same tester's series, a word count written with Ruby's habits; with these
it reaches the right output by following each message):

- `Hash.new(0)`, `Array.new` and `Point.new(1, 2)` were "missing operator or `=` between `.` and `new`?"; they are
  told the typed map with `get(counts, k, 0)` for the missing key, the typed list, and `new Point { ... }`
  (`ruby_hash_new_fail`, `ruby_array_new_fail`, `ruby_point_new_fail`).
- `lines = [...]` with no `let`, then a loop over `lines`, was "identifier 'lines' not in scope." with no hint; the
  hint names the line that set it and writes its declaration, `let lines: Text[] = [...];`, its type from the
  first item (`ruby_loop_undeclared_fail`, `ruby_undeclared_each_fail`).
- `lines.each do |line|`, `each_with_index`, `counts.each do |w, c|`, `3.times` and `n.times` are told the loop in
  the block's own names, a call's list as written (`loop w in line.split(" ") { ... }`), and a list of records
  read by its fields (`ruby_each_do_fail`, `ruby_each_call_recv_fail`, `ruby_each_with_index_fail`,
  `ruby_map_each_fail`, `ruby_times_fail`, `ruby_int_times_fail`, `ruby_records_each_fail`).
- `end` was "this expression has no effect."; it is told that a block ends with `}` (`ruby_end_fail`).
- `puts x` was "missing operator or `=` between `puts` and `x`?"; it is told `println(x);` (`ruby_puts_fail`).
- `"#{w}: #{c}"` was warned with `println("#", w, ": #", c)`; it is warned with `println(w, ": ", c)`
  (`ruby_template_warn_pass`).
- `lines << "b"`, `xs.first(2)` and `counts.sort_by { ... }` are told `lines = lines + ["b"];`, the slice and the
  records recipe (`ruby_shovel_fail`, `ruby_first_n_fail`, `ruby_sort_by_fail`).
- A bare `main` on the last line is told to leave the line out: the program runs `main` by itself
  (`ruby_top_main_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-05-15`.

## 2026-12-05-15

The front end, on `1.11-dev`; not a release. Messages only.

- `val word = w.lowercase()` was told `let word = w.lowercase();`, which the next run refused; the `val`/`var` hint
  writes the function, `let word = lower(w);`, and `size`, `count`, `trim`, `toInt` and their kin likewise (a model
  tester's round 529; `tests/fx/diag/kotlin_val_method_fail`).

Swift habits named (a walk-ahead of the same tester's series):

- `var xs: [Int] = []` and `var counts: [String: Int] = [:]` were told only "declare bindings with ..."; they are
  told `let xs: Int[] = [];` and `let counts: Map[Text, Int] = {};`, and `var m = ["a": 1]` the map in braces
  (`swift_var_array_type_fail`, `swift_var_dict_fail`, `swift_var_dict_literal_fail`).
- `[:]` was "expected an expression, found ':'" with no hint, and `["a": 1, "b": 2]` was told `{"a": 1}`; they
  are told `{}` and the literal in braces (`swift_empty_dict_fail`, `swift_dict_literal_fail`).
- `counts[w, default: 0] += 1` was told that a list in a list takes two pairs of brackets; it is told
  `counts[w] = get(counts, w, 0) + 1;` (`swift_default_index_fail`, `swift_default_read_fail`).
- `for (w, c) in counts` is told `let c = counts[w];` with the line's own name, not `v`
  (`swift_pair_loop_map_fail`).
- `lowercased`, `joined`, `trimmingCharacters` and `prefix` are told `lower`, `join`, `trim` and the slice;
  `lines.count`, a property, is told `length(lines)`; `counts.sorted { ... }` the records recipe
  (`swift_lowercased_fail`, `swift_joined_fail`, `swift_trimming_fail`, `swift_prefix_fail`,
  `swift_count_property_fail`, `swift_dict_sorted_fail`).
- `print("\(w): \(c)")` was warned with `print(w, ": ", c)`, which runs the lines together: Swift's `print` ends its
  line and Aether's does not, so the warning writes `println` and says why (`swift_print_template_warn_pass`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-05-14`.

## 2026-12-05-14

The front end, on `1.11-dev`; not a release. Messages only.

- A list literal is never inferred (`let xs = [a, b];` is TYPE-001), but the `val`/`var` hint of 2026-12-05-12 and
  the `listOf` hint of 2026-12-05-13 wrote one without a type when the items were names or calls; they write the
  type, the items' own when the first is a name bound above (`let xs: Text[] = [a, a];`), otherwise `Int[]` said
  as an example, and an empty `mutableMapOf()` after `val` likewise (a model tester's round 525;
  `tests/fx/diag/kotlin_val_name_list_fail`, `kotlin_let_name_list_fail`, `kotlin_val_empty_map_fail`,
  `kotlin_val_call_list_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-05-13`.

## 2026-12-05-13

The front end, on `1.11-dev`; not a release. Messages only.

More Kotlin habits named (a model tester's round 524 and a walk-ahead of its series):

- `let lines = listOf("a", "b")` was told `[1, 2, 3]` and `Int[]`; it is told the line's own list,
  `let lines: Text[] = ["a", "b"];`, and `mapOf`, `mutableMapOf<String, Int>()` and `mutableListOf<Int>()` the
  same way, where `<...>` drew "comparison operators do not chain" or "missing operator", and `"a" to 1`
  "expected ')'" (`tests/fx/diag/kotlin_let_listof_fail`, `kotlin_let_map_generic_fail`,
  `kotlin_let_mapof_to_fail`, `kotlin_let_list_generic_fail`, `kotlin_let_empty_list_fail`,
  `kotlin_let_typed_listof_fail`; `kotlin_listof_fail` now reads the line; `kotlin_user_listof_pass` keeps a
  program's own `listOf`).
- `xs.sortedByDescending { it.length }` was "missing operator or `=`"; it is told that there are no closures, with
  `sorted_by_desc(xs, "field")` and `sorted_desc(xs)`; `sortedBy`, `maxBy`, `sumOf` and the rest are told to loop
  (`kotlin_sorted_lambda_fail`).
- `isNotEmpty`, `isBlank` and `isNotBlank` on a Text are told `s != ""` and `trim(s) == ""`, `joinToString` is
  told `join(xs, sep)` (`kotlin_text_tests_fail`).
- `println("${xs[0]}: ${m["a"]}")` was told to escape the quote inside `${...}`; it is told the values as
  arguments, `println(xs[0], ": ", m["a"])` (`kotlin_template_quote_fail`), and the warning for `"$w: $c"`
  writes every value, `println(w, ": ", c)`, not only the first (`text_template_all_warn_pass`).
- `repeat(3) { ... }` is told `loop i in 0..3 { ... }`, `Regex` that Aether has none, and `counts[w]!!` on a map
  `get(counts, w, 0)` rather than a test for `nil` (`kotlin_repeat_fail`, `kotlin_regex_fail`,
  `kotlin_map_bang_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-05-12`.

## 2026-12-05-12

The front end, on `1.11-dev`; not a release. Messages only.

Kotlin habits in a word count (a model tester's series, rounds 522 and 523, and a walk-ahead of it):

- `val lines = listOf("a", "b")` was told only "declare bindings with `let name: Type = value;`"; the hint writes the
  line's own declaration, `let lines: Text[] = ["a", "b"];`, with `listOf` and `mapOf` as literals, `to` as `:`,
  the type from `<T>` or the first value, and `let total = compute(3);` for a call
  (`tests/fx/diag/kotlin_val_list_names_fail`, `kotlin_var_map_fail`, `kotlin_val_map_literal_fail`,
  `kotlin_val_empty_list_fail`, `kotlin_val_call_fail`; `kotlin_val_fail` now reads `let n: Int = 5;`).
- `for (w in line.split(" "))` was "expected loop variable name"; it is "a loop header has no parentheses.", hint
  `loop w in line.split(" ") { ... }`, a Text in the header copied whole (`kotlin_for_split_fail`,
  `kotlin_for_text_brace_fail`; `loop_text_header_pass` keeps a Text holding ` in ` out of it).
- A method hint writes the receiver as named: `line.lowercase()` is told `lower(line)`, `scores.containsKey(k)`
  `has(scores, k)`, `ws.join(",")` `join(ws, sep)` (`kotlin_lowercase_recv_fail`, `map_method_recv_fail`;
  `method_join_fail`, `rust_text_parse_fail` and `java_equals_fail` now read the receiver).
- `counts.entries` or `counts.items()` on a line that sorts was told to loop over the keys; it is told the records
  recipe, `type Entry { key: Text; count: Int; }`, the loop that fills it and `sorted_by_desc(es, "count")`
  (`kotlin_entries_sort_fail`, `python_items_sort_fail`).
- `xs.take(3)` was told that only a `type` declares methods; `take`, `drop`, `first` and `last` on a list are told
  the slice or index (`kotlin_take_fail`).
- `for ((w, c) in top)` over a list of records was told to loop over the positions; it is told
  `loop e in top { let w: Text = e.word; let c: Int = e.count; ... }`, the record's fields with their types
  (`kotlin_record_pair_loop_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-05-11`.

## 2026-12-05-11

The front end, on `1.11-dev`; not a release. Messages only.

- `System.out.printf("%s %.2f%n", ...)` was told only to drop `System.out`, and the next run warned that `%n` prints
  as it is; the hint says both, with the format mended: `printf("%s %.2f\n", ...)` (a model tester's Java series,
  round 520; `tests/fx/diag/java_printf_percent_n_fail`).
- C++ habits named (a walk-ahead of the same tester's series):
  - `cout << "n=" << n << endl;` was "this expression has no effect."; it is "Aether has no `cout`", hint
    `println("n=", n);`, and `cin >> n;` is told `let t = read_line();`, then `n = parse_int(t);` (by `n`'s type)
    (`cpp_cout_fail`, `cpp_std_cout_fail`, `cpp_cout_space_fail`, `cpp_cin_fail`, `cpp_cin_text_fail`).
  - `std::vector<int>`, `std::string` and `std::map<...>` were told to call a module's export `vector(...)`; they are
    told `Int[]`, `Text` and `Map[Text, Int]`, and a declaration in C++'s order the whole `let`; `std::sort`,
    `std::to_string`, `std::max` and the rest are told the builtin (`cpp_std_vector_fail`, `cpp_std_string_fail`,
    `cpp_std_map_decl_fail`, `cpp_std_vector_decl_fail`, `cpp_std_sort_fail`, `cpp_std_to_string_fail`,
    `cpp_std_max_fail`).
  - `using namespace std;` was told `use "module_name";`; it is told to leave the line out
    (`cpp_using_namespace_fail`).
  - `auto n = 3;` is told `let n = 3;`; `const xs: Int[]` and `const std::vector<int>& v` as parameters were told to
    rename `const`, and are told `xs: Int[]` (`cpp_auto_fail`, `cpp_auto_text_fail`, `cpp_const_param_fail`,
    `cpp_const_ref_param_fail`).
  - `type P { ... };` with `fn main` said only "this file also has top-level statements"; it names the `;` after the
    `}` (`cpp_struct_semicolon_fail`).
  - `m.count(k)` on a map was told `length(m)`; it is told `has(m, k)` (`cpp_map_count_fail`); `nullptr`, `stoi`,
    `atoi`, `stod`, `atof` and `template` are named (`cpp_nullptr_fail`, `cpp_stoi_fail`, `cpp_template_fail`).
  - `cpp_names_pass` keeps `auto`, `template` and `cout` usable as names.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-05-10`.

## 2026-12-05-10

The front end, on `1.11-dev`; not a release. Messages only.

More Kotlin and Swift habits named (a walk-ahead of a model tester's series):

- `m["b"] ?: 0` was told "expected an expression after '?', found ':'."; `?:` and `??` are both told the map read in
  the file's names, `get(m, "b", 0)` (`tests/fx/diag/kotlin_elvis_fail`, `kotlin_elvis_field_fail`;
  `map_default_op_fail` now reads `get(m, "z", 0)`).
- `p!!.name` and `p!.name` were "expected ')' to close argument list" or "missing operator"; they are "Aether has no
  `!!`: a value is used as it is.", the hint writing the value as written, `find().name`, and how to test a record
  for `nil` (`kotlin_bangbang_fail`, `swift_force_unwrap_fail`, `call_bangbang_fail`).
- `[Int]` and `[String: Int]` where a type goes drew "missing operator", "this `]` closes no `[`" or "expected ')'";
  they are TYPE-002, "a list of Int is `Int[]`." and "a map is `Map[Text, Int]`." (`swift_array_type_fail`,
  `swift_dict_type_fail`, `swift_param_list_type_fail`, `swift_return_list_type_fail`).
- A parameter label, `_ x: Int` or `from a: Int`, was told "the name comes first: `x: _`"; it is "Aether has no
  argument labels." (`swift_underscore_label_fail`, `swift_label_fail`).
- `print(x, terminator: "")` and `separator:` were told of a format spec; they are told what `print` and `println` do
  (`swift_terminator_fail`, `swift_separator_fail`).
- `stride(from: 0, to: 10, by: 2)` is told `loop i in 0..10 step 2 { ... }`, and `through:` the end one past
  (`swift_stride_fail`, `swift_stride_through_fail`); `lateinit` is named (`kotlin_lateinit_fail`).
- `bang_ternary_get_pass` keeps `!a`, `!(a)`, `a != b`, `c ? a : b` and `get(m, k, d)` as they were.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-05-9`.

## 2026-12-05-9

The front end, on `1.11-dev`; not a release. Messages and one warning.

- A text template, `println("n=$n")`, `"${n} items"`, `"\(n)"` or `"{p.name}"`, where the name is a binding in scope,
  printed the braces as they are with no word; it now warns FMT-001 "`$n` in a text prints as it is: Aether puts no
  values inside a text." with the call rewritten, `println("n=", n)`. The program still compiles and runs as before
  (`tests/fx/diag/text_template_warn_pass`).
- Kotlin and Swift habits named (a walk-ahead of a model tester's series): `val` and `data class` are told the `let` and
  `type` forms; `for (i in 0 until 3)` and `loop i in 0 until 3` are told `loop i in 0..3 { ... }`, and `10 downTo 1` is
  told `10..0 step -1`; `when` is told the `if ... else if ... else` chain; `listOf`, `arrayOf`, `mutableListOf`,
  `mapOf` and the rest give the literal forms; `if let` is told to test the key or the record first, and `guard` the
  opposite test (`tests/fx/diag/kotlin_val_fail`, `kotlin_until_loop_fail`, `kotlin_for_until_fail`,
  `kotlin_downto_fail`, `kotlin_listof_fail`, `kotlin_when_fail`, `kotlin_data_class_fail`, `swift_if_let_fail`,
  `swift_guard_fail`; `val_as_name_pass` keeps `val` usable as a name).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-05-8`.

## 2026-12-05-8

The front end, on `1.11-dev`; not a release. Messages only.

- A `catch` left behind after the `try` hint's `let (s, ok) = try_parse_int(...)` was told only "Aether has no
  exceptions; return a status value and check it at the call site."; it is "after `let (s, ok) = ...`, write
  `if ok { ... } else { ... }`, the rest of the `try` block in the first braces and what the `catch` did in the second;
  leave out `catch (...)`." (a model tester's Java series, checked ahead of round 513;
  `tests/fx/diag/java_catch_after_try_parse_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-05-7`.

## 2026-12-05-7

The front end, on `1.11-dev`; not a release. Messages only.

- `players.add(p)` on a list was told "append with `xs = xs + [v];`"; the hint writes the list as written,
  `players = players + [v];`, and `b.items = b.items + [v];` for a field (a model tester's Java series, checked ahead of
  round 512; `tests/fx/diag/java_list_add_fail`, `list_field_add_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-05-6`.

## 2026-12-05-6

The front end, on `1.11-dev`; not a release. Messages only.

- `this.name` in a method was "identifier 'this' not in scope." with no hint; the hint is "inside a method of a `type`,
  the record is `self`: write `self.name`."
- `type Player implements Comparable<Player> {` and `type Player extends Base {` drew "missing operator or `=` between
  `implements` and `Comparable`?"; they are "Aether has no interfaces." and "Aether has no inheritance.", told to write
  `type Player { ... }` without the clause.
- Java's lambda `(a, b) -> b.score - a.score` drew the list-and-tuple hint; in a sort it names
  `sorted_by(xs, "score")` and `sorted_by_desc`, and elsewhere "Aether has no lambdas: declare one with `fn`".
- `counts[i]++` drew "missing operator", and `p.score++` was told `score += 1;`; the hint names the whole target,
  `counts[i] += 1;`, `p.score += 1;`.
- `p.getName()`, `p.isActive()` and `p.setScore(v)` on a record with that field were told to define the method; they are
  "Aether has no getters: read the field, `p.name`." and "Aether has no setters: write the field, `p.score = v;`."
- `List.of(...)` had no hint, and `int[] counts = new int[26];` was told `let counts: Int[] = ...;`; they name
  `[1, 2, 3]` and `[0; 26]` (a model tester's Java series, checked ahead of round 512; eleven fixtures,
  `tests/fx/diag/java_this_fail` to `java_new_int_array_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-05-5`.

## 2026-12-05-5

The front end, on `1.11-dev`; not a release. Messages only.

- The `try` hint wrote `let (n, ok) = try_parse_int(t);` whatever the file said; it takes the variable and the argument
  from the `parseInt` call inside the `try`: `int s = Integer.parseInt(parts[1]);` gives
  `let (s, ok) = try_parse_int(parts[1]);`, and `let n: Int = ...` names `n`, not its type (a model tester's Java
  series, round 510, whose paste made up a hint with the file's names; `tests/fx/diag/java_try_parseint_names_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-05-4`.

## 2026-12-05-4

The front end, on `1.11-dev`; not a release. Messages only.

- C#'s `namespace App {` drew "missing operator or `=` between `namespace` and `App`?"; it is "'namespace' is not Aether
  syntax.", hint "Aether has no namespaces: leave out this line and its closing `}`; what it holds is top-level." A
  variable named `namespace` is unchanged.
- `int.Parse(t)`, `long.Parse(t)` and `double.Parse(t)` drew SCOPE-001 on `int` with no hint; they name `parse_int(t)`,
  `try_parse_int(t)`, `parse_float(t)` and `try_parse_real(t)`. `string.Format(...)` is told what `String` is told.
- `int.TryParse(t, out int n)` drew "expected ')' to close argument list" alone; the hint is "Aether has no `out` or `ref`
  arguments: a function gives back two values, `let (n, ok) = try_parse_int(t);`" (a model tester's Java series, C#
  habits checked ahead of round 511; `tests/fx/diag/csharp_namespace_fail`, `csharp_int_parse_fail`,
  `csharp_out_arg_fail`, `namespace_as_name_pass`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-05-3`.

## 2026-12-05-3

The front end, on `1.11-dev`; not a release. Messages only.

- `StringBuilder sb = new StringBuilder();` was told "a variable is `let sb: StringBuilder = ...;`", a type Aether does
  not have; it is `let sb: Text = "";`, and `sb.append(t)` is already told `s = s + t;`.
- `for (Map.Entry<String, Integer> e : m.entrySet())` was "expected loop variable name." with the general loop hint; it is
  "a loop over a map is written with `in`, over its keys.", hint `loop k in m { let v = m[k]; ... }`. A loop over
  `m.keySet()` is told `loop k in m { ... }`, and one over `m.values()` `loop v in values(m) { ... }`.
- A method call on a list, map or other built-in value that has no such function, as `xs.stream()`, was told "Aether types
  have no methods", which records' methods contradict; it is "only a `type` declares methods: call a function with the
  value as an argument" (a model tester's Java series, checked ahead of round 509; `tests/fx/diag/java_stringbuilder_decl_fail`,
  `java_entryset_loop_fail`, `java_values_loop_fail`, `java_stream_method_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-05-2`.

## 2026-12-05-2

The front end, on `1.11-dev`; not a release. Messages only.

- `System.out.println(...)` outside an `fx` block was told only "call to 'println' requires an fx block.", so the next
  call named `System`; the hint now says both: "Aether has no `System.out`: write `println(...)` inside `fx { ... }`, with
  the values as separate arguments; it puts no space between them, so write the spaces into the text". `System.out.printf`
  and `System.out.print` are told to drop `System.out` and write the call inside `fx`.
- The `System` hint's `println(a, b)` read as Python's print: `println(name, format_float(avg, 2))` printed `cy13.50`. It
  is "print with `println(a, " ", b)` inside `fx { ... }`: it puts no space between values" (a model tester's Java
  series, checked ahead of round 508; `tests/fx/diag/java_system_out_fx_fail`, `java_system_println_space_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-05-1`.

## 2026-12-05-1

The front end, on `1.11-dev`; not a release. Messages only.

- A `}` at the top level that closes nothing, as the one left at the foot of a Java file once the `public class Main {`
  line is gone, was the parser's last resort, "unexpected token '}'; this construct could not be parsed.", hint "check this
  line against the Aether guide". It is "this `}` closes no `{`.", with where the last declaration above it opens and closes:
  "the last declaration above it opens at line 2 and closes at line 22: leave this `}` out, unless that one closed too soon."
  When a `}` inside a function closed it early, as in `if n > 2 { ... } }`, those lines point at it (a model tester's Java
  series, round 506; `tests/fx/diag/stray_close_brace_end_fail`, `stray_close_brace_early_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-04-43`.

## 2026-12-04-43

The front end, on `1.11-dev`; not a release. Messages only, and one new warning.

- A declaration in Java's or C#'s order drew a message about something else: `String[] lines = {"a", "b"};` was "empty index
  `[]`", `List<Player> players = new ArrayList<>();` PREC-001 (chained comparisons), `double avg = ...;`, `Player best =
  null;` and `final int N = 3;` "missing operator or `=` between ...". Each is now "a variable is declared with `let`, its type
  after its name." (or `const` for a `final` Int, Real, Text or Bool), with the line in Aether's words: `let lines: Text[] =
  ["a", "b"];`, `let players: Player[] = [];`, `let counts: Map[Text, Int] = {};`, `let best: Player = nil;`, `const N: Int =
  3;`; a `(double)` cast or `.size()` in the value is written `real(...)` and `length(...)`. `int total = 0;` keeps "'int' is
  not Aether syntax." and its hint is the line's own, `let total: Int = 0;` (a model tester's Java series, round 502;
  `tests/fx/diag/java_array_decl_fail`, `java_list_decl_fail`, `java_map_decl_fail`, `java_record_null_fail`,
  `java_final_const_fail`, `java_value_cast_fail`).
- `public class Main {` was told "write `fn` alone; a module shares a function with `export fn`." A class that holds `main` is
  now "Aether has no classes: leave out `public class Main {` and its closing `}`. ..."; a class of fields, `static class Player
  { String name; int score; ... }`, is told its record, `type Player { name: Text; score: Int; }`, and how to make one;
  `public static void main(String[] args) {` is told `fn main() -> Void { ... }` and `args()`; a method, `static int
  parse(String s) {`, is told `fn parse(s: Text) -> Int { ... }` (round 502; `java_public_class_fail`, `java_static_class_fail`,
  `java_psvm_fail`, `java_static_method_fail`).
- Inside a `type`, a constructor `Player(String name, int score) { ... }` was "expected ':' after field name in type." with no
  hint; it is told "Aether has no constructors: leave this out, and make the record with `new Player { name: ..., score: ...
  }`." A method without `fn` is told its `fn` line, and `private String name;` "a field is `name: Text;`" where the hint said
  "the name comes first: `String: private`" (`java_ctor_in_type_fail`, `java_method_in_type_fail`, `java_private_field_fail`).
- `(double) total` was "missing operator or `=` between `)` and `total`?"; it is "Aether has no `(double)` cast.", "convert
  with a call: `real(total)`." (`java_cast_fail`).
- `for (int i = 0; i < lines.size(); i++)` and `for (Player p : players)` were "expected loop variable name." with the
  general hint. The first gets the C-style loop's message with the line's own range, `loop i in 0..length(lines)`, and a loop
  that counts down, `for (int i = n - 1; i >= 0; i--)`, which was told `loop i in 0..n` in every language, is told `loop i in
  n - 1..-1 step -1`; the second is "a loop over a list is written with `in`.", "write `loop p in players { ... }`, with no
  parentheses or type." (`java_c_for_fail`, `java_c_for_down_fail`, `java_for_colon_fail`).
- `try { ... Integer.parseInt(t) ... } catch (...)` is told Aether's check, `let (n, ok) = try_parse_int(t);` and `if !ok`.
  `Integer`, `Long`, `Double`, `Boolean`, `Character`, `Math`, `Arrays`, `Collections`, `Scanner` and `StringBuilder` were a bare
  SCOPE-001 (or "did you mean 'double(...)'?"); each now names the builtins to use. `String` and `System` also name
  `format_float(x, 2)`, and `s.equals(t)` is told "compare with `==`" (`java_try_parseint_fail`, `java_helper_classes_fail`,
  `java_system_printf_fail`, `java_equals_fail`).
- New warning, FMT-001: `printf("%s %.2f%n", ...)` printed `cy 13.50%n` and no new line, as it still does; it now warns
  "printf has no `%n`: it prints \"%n\" and no new line; end the format with `\n`." (`java_printf_percent_n_warn_pass`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-04-42`.

## 2026-12-04-42

The front end, on `1.11-dev`; not a release. Messages only.

- A `)` or `]` after a whole expression that closes nothing, as when `Some(` is taken off `best = Some(Player { ... });` and
  its `)` stays, was "missing operator or `=` between `}` and `)`?", hint "two expressions on one line need an operator between
  them". It is "this `)` closes no `(`.", hint "leave it out, or add the `(` it was meant to close." (a model tester's Rust
  series, round 501; `tests/fx/diag/stray_close_paren_fail`, `stray_close_bracket_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-04-41`.

## 2026-12-04-41

The front end, on `1.11-dev`; not a release. Messages only.

- A Rust line with two casts, `let avg = total as f64 / lines.len() as f64;`, was told `real(total)` alone, and the second cast
  needed a call of its own. The hint now writes the whole conversion: "convert with calls: `real(total) / real(length(lines))`."
  A cast of a call's value, `lines.len() as f64`, was "convert with a call around the value: `real(...)`"; it is
  "convert with a call: `real(length(lines))`." (a model tester's Rust series, round 497;
  `tests/fx/diag/rust_as_two_casts_fail`, `rust_as_call_operand_fail`).
- The `println!` hint copied Rust's `.unwrap()` into its Aether call, `println("best: ", best.unwrap().name, ...)`, which met
  FIELD-002 next. It leaves out `.unwrap()`, `.as_ref()` and the like, as the `vec!` hint already left out `.to_string()`, and
  writes `lines.len()` as `length(lines)` (round 497, checked ahead; `tests/fx/diag/rust_println_unwrap_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-04-40`.

## 2026-12-04-40

The front end, on `1.11-dev`; not a release. Messages only.

- Rust's `best.as_ref().unwrap().score` and `best.unwrap().name` were "a field cannot be read straight off a call", hint "bind it
  first: `let r = unwrap(...); r.score`", and binding it met "method 'unwrap' is not defined" next. The message is "Aether has no
  Option: `.unwrap()` is Rust's, and a record that may be unset is read directly.", hint "write `best.score`, once `best != nil` has
  been tested." (a model tester's Rust series, checked ahead of round 490; `tests/fx/diag/rust_unwrap_field_fail`). With it and the
  messages of 2026-12-04-37 to -39 taken in turn, the series' program runs and prints the right answer.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-04-39`.

## 2026-12-04-39

The front end, on `1.11-dev`; not a release. Messages only. A model tester's Rust series, checked ahead of round 490:

- Rust's turbofish, `parts[1].parse::<i32>()`, was "`parse::<` is not Aether syntax: `::` does not qualify a name.", hint "call a
  module's export by its name, `<(...)`, or qualify it with a dot, `parse.<(...)`.", neither of them Aether. It is
  "`parts[1].parse::<i32>()` is Rust's, and Aether has no `::<...>`.", hint "convert with `parse_int(parts[1])`, or check it: `let
  (n, ok) = try_parse_int(parts[1]);` ..." (`parse_float` and `try_parse_real` for `f64`); another `name::<...>` is told to leave it
  out (`tests/fx/diag/rust_parse_turbofish_fail`).
- `let s: i32 = match parts[1].parse::<i32>() { Ok(v) => v, Err(_) => ... }` had the hint "pick a value with `if c { a } else if d {
  b } else { e }`"; for a parse it writes "`let (s, ok) = try_parse_int(parts[1]);`, then `if !ok { ... }` for the `Err` arm."
  (`rust_match_parse_fail`). A Text's `.parse()` gets `parse_int(s)` and `try_parse_int(s)` (`rust_text_parse_fail`).
- `for (i, x) in lines.iter().enumerate()`: "a loop has one variable." had the hint `loop i in 0..length(xs) { let x = xs[i]; ... }`;
  it uses the line's own list and second name, `loop i in 0..length(lines) { let x = lines[i]; ... }` (`rust_enumerate_loop_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-04-38`.

## 2026-12-04-38

The front end, on `1.11-dev`; not a release. Messages only. A model tester's Rust series, round 487 and the lines checked ahead of
it:

- `"ann:12".to_string()` on a Text was told "write `int_to_text(n)` for an Int, `format_float(x, 2)` for a Real"; on a Text it says
  "it is a Text already: leave out `.to_string()`" (`.to_owned()`, `.clone()`, `.as_str()` too;
  `tests/fx/diag/rust_text_to_string_fail`). A list's `.collect()`, `.iter()` and `.to_vec()` are told to leave the call out, and
  `.enumerate()` to loop over the positions; a Text's `to_uppercase()` and `to_lowercase()` are `upper(s)` and `lower(s)`
  (`rust_collect_fail`).
- Rust's `Option<Player>` and `Result<i32, String>` in a type were "missing operator or `=` between `Option` and `<`?" in a `let` and
  "unexpected token '<'" in a return type; the message is "`Option<Player>` is Rust's, and Aether has no Option type.", and the
  hint says a record may be `nil` (`let top: Player = nil;`, with the declared name), that an Int is never nil (keep a Bool beside
  it), or for `Result` to return a tuple whose Bool says it worked (`rust_option_record_fail`, `rust_option_int_fail`,
  `rust_result_return_fail`).
- `Some(...)`, `Ok(...)` and `Err(...)` name Aether's own way (`rust_some_value_fail`); `.is_none()` and `.is_some()` on a record are
  told `best == nil` and `best != nil`, and `.unwrap()` to use the record itself once tested, where the hint said to define the method
  (`rust_option_methods_fail`). In a `let`, `best.unwrap()` was "identifier 'Player.unwrap' not in scope"; it is "method 'unwrap' is
  not defined on type 'Player'." (`rust_unwrap_let_fail`).
- Rust's `total as f64` was "missing operator or `=` between `total` and `as`?"; it is "`as` is not Aether syntax.", hint "convert
  with a call: `real(total)`." (`int(...)` for an integer type; `rust_as_f64_fail`).
- `let total: i32 = 0;` had no suggestion; Rust's and Go's number types (`i32`, `u8`, `usize`, `f64`, `int64`, `float64`, ...) get
  "did you mean 'Int'?" or 'Real' (`rust_i32_let_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-04-37`.

## 2026-12-04-37

The front end, on `1.11-dev`; not a release. Messages only.

- Go's `fmt.Println("best:", name, "avg:", avg)`: the FX-001 hint said to pass the values as separate arguments, and Aether's `println`,
  which puts no space between them, printed `best:avg:0.0`; the hint adds "it puts no space between them, so write the spaces into
  the text: `println("best: ", name, " avg: ", avg)`." (a model tester's round 483; `tests/fx/diag/go_println_spaces_fail`).
- Rust's `Vec<i32>`: the hint wrote `i32[]`, a type Aether does not have; the element is written in Aether's words, `Int[]`, `Text[]`,
  `Real[]`, and `Vec<&str>` is read past its `&` (`tests/fx/diag/rust_vec_type_fail`). Rust's `u8` to `u64`, `i8`, `i16`, `isize` and
  `f32` join the other languages' type names the hints translate.
- Rust's `fn main() {`: "functions must declare an explicit return type." had the hint "write `fn name(args) -> Void { ... }`"; it
  names the function, "write `fn main() -> Void { ... }`: every function names its return type, `Void` when it returns nothing." (a
  model tester's round 484; `tests/fx/diag/rust_fn_main_no_return_fail`).
- Rust's macros, `vec![...]`, `println!(...)`, `format!(...)`, were each "missing operator or `=` between `vec` and `!`?"; the message
  is "`vec!` is a Rust macro, and Aether has no macros.", with the line's own list in brackets alone (less `.to_string()`), the
  `println` call with the values between the texts (`{:.2}` as `format_float(v, 2)`), or the Text joined with `+`; `panic!` and
  `assert!` stop with `halt(1)` (a model tester's round 486; `tests/fx/diag/rust_vec_macro_fail`, `rust_println_macro_fail`,
  `rust_format_macro_fail`).
- Rust's `struct Player { name: String, score: i32 }`: "'struct' is not Aether syntax." had the general shape, "records are `type
  Name { field: Type; }`"; the hint writes this record, "a record is declared `type Player { name: Text; score: Int; }` and made
  with `new Player { name: ..., score: ... }`" (checked ahead of the model tester's round 487;
  `tests/fx/diag/rust_struct_in_main_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-04-36`.

## 2026-12-04-36

rea and the front end, on `1.11-dev`; not a release. Messages only.

- Go's `use "fmt"`, kept after an earlier hint: the IMP-001 warning listed where it looked, and every unknown name after it, the loop's
  stray `i` included, was asked "if 'i' comes from module 'fmt' ...". For another language's library (`fmt`, `strings`, `math`, ...)
  the warning reads "module 'fmt' not found: it is another language's library, and Aether's builtins (println, split, parse_int, ...)
  need no `use`, so leave out this line; `use "name";` is for a module file of your own.", and later names get no such hint
  (`tests/fx/imports/use_foreign_library_warn_fail`).
- FIELD-002 on a record declared with its names and types the wrong way round, `type Player { string: name; int: score }`, said only
  "Its fields are: string, int.", and a model's reads followed those names to `best.int`; it adds "hint: `Player`'s fields are named
  after types: its declaration has names and types the wrong way round; mend it first, `type Player { name: Text; score: Int; }`." (a
  model tester's round 481; `tests/fx/diag/go_swapped_field_read_fail`). Both through two new optional engine hooks the front end fills.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-04-35`.

## 2026-12-04-35

The front end, on `1.11-dev`; not a release. Messages only.

- Go's `ret (n, nil)` in a function declared `-> (Int, Bool)`: TYPE-001 "this tuple slot is Bool, but this value is nil." ended "Use a
  value of the declared type, or fix the declaration."; for nil where a Bool, Int, Real or Text belongs it names the value to write:
  "A Bool is never nil: write `true` or `false` (in a result like `try_parse_int`'s `(Int, Bool)`, `true` says the value is good), or
  fix the declaration.", and `0`, `0.0` or `""` for the others (a model tester's Go series, checked ahead of round 481;
  `tests/fx/diag/go_return_nil_bool_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-04-34`.

## 2026-12-04-34

The front end, on `1.11-dev`; not a release. Messages only.

- An inferred type repeated a message from its source: with `fn parse(line: Text) -> (int, Bool)`, TYPE-002 for `int` came on the
  signature and again on `let (s, ok) = parse(x);` ("unknown type 'int' in the declaration of 's'"), a line that writes no type, and
  a model then wrote `let (s: Int, ok)`, which the parser refuses. A local declaration without a written type is checked after the
  rest of the file, and a type name already reported is left out; one reported nowhere else still is (a model tester's rounds 476
  and 478; `tests/fx/diag/inferred_let_type_once_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-04-33`.

## 2026-12-04-33

The front end, on `1.11-dev`; not a release. Messages only.

- A positional record literal, `Player{parts[0], s}`, for a record declared with its names and types the wrong way round, `type
  Player { string: name; int: score }`: the hint wrote `Player { string: parts[0], int: s }`, a right literal for a wrong record;
  when every field's name is a type word and every type a lowercase word that is not one, it goes on "But `Player`'s fields are
  named after types: its declaration has names and types the wrong way round, `type Player { name: Text; score: Int; }`." (a model
  tester's round 475; `tests/fx/diag/go_swapped_record_literal_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-04-32`.

## 2026-12-04-32

The front end, on `1.11-dev`; not a release. Messages only.

- Go's `_ = i` (a discard, so that an unused variable is "used"): SCOPE-001 for `_` said "declare it first with `let`: `let _: Int =
  ...;`"; it reads "`_ = x` is Go's way to use a variable; Aether does not require one to be used, so leave out this line." (a model
  tester's round 473; `tests/fx/diag/go_discard_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-04-31`.

## 2026-12-04-31

The front end, on `1.11-dev`; not a release. Messages only.

- Go's `[]string{"a", "b"}` after `let lines =`: the hint's example was `let xs: Text[] = ["a", "b"];`; it writes the program's own
  name, type and values, "a list is written in brackets, and its type after the name: `let lines: Text[] = ["ann:12", "bob:7"];`"
  (an idea from a model tester's round 469; `tests/fx/diag/go_slice_literal_values_fail`).
- A record field whose name is a type word and whose type is an unknown lowercase name, `type Player { string: name; int: score }`
  (the words put the wrong way round): the TYPE-002 hint reads "the field's name comes first, then its type: `name: Text`" (a model
  tester's round 460; `tests/fx/diag/go_swapped_field_fail`).
- Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-04-30`.

## 2026-12-04-30

The front end, on `1.11-dev`; not a release. Messages only.

- `func main() {` (Go, JavaScript): the general hint `fn name(arg: Type) -> ReturnType { ... }` left the return type to guess, and
  `fn main() {` drew a second message; for `main` it reads "declare functions with `fn`; this one is `fn main() -> Void { ... }`." (a
  model tester's rounds 466 and 467; `tests/fx/diag/go_func_main_fail`).
- `ret 0, err;` in a tuple-return function: the hint "return a tuple literal built from the parts: `ret (a, b);`" quotes the values
  now, "put the values in parentheses: `ret (0, err);`" (a model tester's round 465; `tests/fx/diag/go_ret_bare_list_fail`).
- Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-04-29`.

## 2026-12-04-29

The front end, on `1.11-dev`; not a release. Messages only.

- `return 0, err` (Go, Python): the hint "write `ret value;`" did not say that several values go back as one tuple; when the
  returned values hold a comma at the top level it reads "Aether returns with `ret`, and several values as one tuple: `ret (0,
  err);`, in a function declared `-> (A, B)`" (checked ahead of a model tester's round 465;
  `tests/fx/diag/go_return_several_fail`).
- Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-04-28`.

## 2026-12-04-28

The front end, on `1.11-dev`; not a release. Messages only.

- Go's and C's positional record literal, `Player{parts[0], s}`: "Expected ':' after field name in record initializer.", hint "write
  `parts: value`"; it reads "a record literal's values need their field names.", hint "a record literal names each field: `Player {
  name: parts[0], score: s }`" (the record's fields in order, with the values when their count matches; checked ahead of a model
  tester's round 462; `tests/fx/diag/go_positional_record_fail`, `c_positional_record_fail`). `n = 3` and `"n": 3` keep their hints.
- A `let` whose initializer already failed to parse no longer adds "cannot infer the type of 'x' from its initializer." with a `Real`
  example.
- Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-04-27`.

## 2026-12-04-27

The front end, on `1.11-dev`; not a release. Messages only.

- Go's `n, err := f(x)` and Python's `a, b = f()`, with no `let`: "missing operator or `=` between `n` and `,`?"; it reads "`n, err :=`
  is not Aether syntax.", hint "to take a tuple apart, write `let (n, err) = ...;`" (a model tester's round 461;
  `tests/fx/diag/go_multi_assign_fail`, `py_multi_assign_fail`).
- C's and JavaScript's `let x = 1, y = 2;`: the same weak message; it reads "one `let` declares one name.", hint "end this one with `;`
  and write `let y = ...;` for the next." (`tests/fx/diag/c_multi_decl_fail`).
- `let (n, err) = strconv.Atoi(line);`: "the callee must be a top-level tuple-return function defined in this module"; for a name of
  another language's library it reads "`strconv.Atoi` is not an Aether function:" with that library's hint (`parse_int(t)`, checked
  ahead of round 462; `tests/fx/diag/go_tuple_library_fail`).
- Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-04-26`.

## 2026-12-04-26

The front end, on `1.11-dev`; not a release. Messages only.

- `import "fmt"`, `import math` and the like: the hint `use "module_name";` led to `use "fmt";`, a module that is not there (a
  warning, and the program ran on); for another language's standard library it reads "Aether's builtins need no import: leave out
  this line ...", and other names keep the `use` advice (checked ahead of a model tester's round 457;
  `tests/fx/diag/import_std_lib_fail`, `import_own_module_fail`).
- `#include <stdio.h>`: the `<` was read as a comparison and the message was PREC-001 about chained comparisons; it is "`#include` is
  not Aether syntax." with the same advice (`tests/fx/diag/include_std_header_fail`).
- A field or parameter written in Go's order, `name string`: "expected ':' after field name" said "the name comes first: `string:
  name;`", swapping the two words; when the second word is a type it reads "a field is `name: Type`, with `:`: `name: Text`" (Go's
  type words mapped to Aether's), and C's order (`Int n`, `Player p`) keeps "the name comes first" with the type's own name (a
  model tester's round 459; `tests/fx/diag/go_field_order_fail`, `go_param_order_fail`, `type_first_user_type_fail`;
  `type_name_last_fail`'s expected hint loses its `;`).
- Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-04-25`.

## 2026-12-04-25

The front end, on `1.11-dev`; not a release. Messages only. Go's habits, checked ahead of a model tester's Go series (rounds 455 on):

- `package main`, `x := 3` and `[]string{"a", "b"}` were "missing operator or `=` between ..."; they are "`package` is not Aether
  syntax." (leave it out), "`:=` is not Aether syntax." (`let x = ...;`) and "`[]T{...}` is not Aether syntax." (`["a", "b"]`, type
  `Text[]`) (`tests/fx/diag/go_package_fail`, `go_short_decl_fail`, `go_slice_literal_fail`).
- `for i, x := range xs`: "expected 'in' in loop range." had no hint; it names `loop x in xs { ... }` and the positions form
  (`tests/fx/diag/go_range_loop_fail`).
- `strings.Split`, `strconv.Atoi`, `fmt.Println`: SCOPE-001 for `strings`/`strconv`/`fmt` names the builtins (`split`, `parse_int`,
  `println` in `fx`); `fmt.Println` reached FX-001 as 'Println' with only the `fx` advice, and its hint now says there is no `fmt`
  (`tests/fx/diag/go_packages_scope_fail`, `go_fmt_println_fail`).
- TYPE-002 in a tuple return type named the internal field `item0`; it reads "item 0 of a tuple return type", and `error`
  (`Exception`, `Result`) gets "Aether has no error type: return a status with the value, e.g. `-> (Int, Bool)` ..."
  (`tests/fx/diag/tuple_item_lower_type_fail`, `go_tuple_error_type_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-04-24`.

## 2026-12-04-24

The front end, on `1.11-dev`; not a release. Messages only.

- One undeclared type used in several places printed its TYPE-002 hint each time (eight times in a model tester's round 452); the
  first report carries the hint, and later ones read "unknown type 'Player' in ..., as on line 3." (`tests/fx/diag/type_unknown_repeated_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-04-23`.

## 2026-12-04-23

The front end, on `1.11-dev`; not a release. Messages only.

- A field read on a value whose type was never declared (`ps[i].score` with `ps: Player[]` and no `type Player`) reached SCOPE-001
  as "identifier 'score' not in scope" with no hint, ahead of the TYPE-002 that names the cause; a name read after a dot gets "if this
  is the field read `x.score`: the value before the dot has no declared record type with a field `score`; an unknown type is reported
  as TYPE-002, ..." (checked ahead of a model tester's round 453; `tests/fx/diag/field_read_unknown_type_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-04-22`.

## 2026-12-04-22

The front end, on `1.11-dev`; not a release. Messages only.

- TYPE-002 for an unknown capitalised type with no near spelling had no hint; it reads "declare it: `type Player { field: Type; ...
  }`, and make one with `new Player { field: value }`", adding "a function of the same name is not a type" when there is one: a
  JavaScript factory `fn Player(...) -> Player` stands in for a record type (checked ahead of a model tester's round 450;
  `tests/fx/diag/type_unknown_record_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-04-21`.

## 2026-12-04-21

The front end, on `1.11-dev`; not a release. Messages only.

- A `const` whose value is a list or a map with no declared type (`const ps = [1, 2];`, `const m = {"a": 1};`, at the top level or in
  a function), and a top-level `const` from a call (`const k = mk(1);`): the back end printed an uncoded "L2: Constant 'ps' must be
  compile-time evaluable." (with "Undefined variable" after it in a function). They are SYN-001 with a hint naming a `let` and the
  type, as the typed `const ps: Int[] = ...` already was (checked ahead of a model tester's JavaScript series;
  `tests/fx/diag/const_untyped_list_fail`, `const_untyped_map_fail`, `const_from_call_fail`, `const_local_list_fail`). Constant
  expressions over literals and other consts stay consts (`const_folded_exprs_pass`).
- `let best = nil;` with no type: TYPE-001's hint gave `let best: Real = ...;` as its example, a type with no `nil`; it reads "`nil`
  is a record that is not set: name the record type, `let best: T = nil;` ..." (`tests/fx/diag/let_nil_untyped_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-04-20`; four failing attempts (two first, two
repair) now stop with a coded message where they had an uncoded one.

## 2026-12-04-20

The front end, on `1.11-dev`; not a release. Messages only.

- A C-style `for (let i = 0; i < ps.length; i++)`: the hint said `loop i in 0..n { ... }; n is left out.`; it uses the loop's own
  start and bound, "count with `loop i in 0..ps.length { ... }`; the upper bound is left out.", and for `<=` adds 1 (a model
  tester's round 438; `tests/fx/diag/loop_c_style_bound_fail`, `loop_c_style_lesseq_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-04-19`.

## 2026-12-04-19

The front end, on `1.11-dev`; not a release. Messages only. Four JavaScript habits, checked ahead of a model tester's JavaScript
series (rounds 433 on):

- `{ name: "x", score: 2 }` with no declared type: the hint said only how to quote a map's keys, and a map cannot hold a Text and an
  Int; it reads "a record is a `type`: declare `type T { name: ...; }` and write `new T { name: ... }`; a map's keys are Text, ..."
  A literal declared as a Map keeps the map hint (`tests/fx/diag/js_object_literal_fail`; `map_bare_key_fail`). When the bare
  keys are names in scope, `{ name: name, score: score }` read as a map keyed by their values, and the Int key drew "write the key
  as Text: `\"1\"`"; it reads "a bare name before `:` reads as a map key, the value of `score`. A record is a `type`: ..."
  (`tests/fx/diag/js_object_names_in_scope_fail`).
- `(a, b) => a + b`: the comma drew a hint about lists and tuples; it reads "Aether has no arrow functions: declare one with `fn`, ...;
  a function is not a value." (`tests/fx/diag/js_arrow_fn_fail`).
- `for (const p of ps)`: "expected loop variable name." had no hint; it reads "a loop over a list is `loop p in ps { ... }`: no
  parentheses, no `const` or `let`, and `in` where JavaScript has `of`.", and other headers get the two loop forms
  (`tests/fx/diag/js_for_of_fail`).
- A template literal with `${...}`: the hint said only to use `"` quotes; it adds "Aether puts no values inside one: pass them one by
  one, `println("top: ", name)`." (`tests/fx/diag/js_template_literal_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-04-18`.

## 2026-12-04-18

The front end, on `1.11-dev`; not a release. Messages only.

- Where indentation and braces disagree, the brace hints say so. When a statement is indented back to (or past) the line that opened a
  block whose body was indented deeper, the first such line is kept, and the hints of "expected '}' to close block", FLOW-001, and a
  `def` or `fn` at the left margin inside open blocks add: "Line 8 is indented back to the level of line 6, yet the block opened there
  runs on to the `}` on line 13: its `}` likely belongs above line 8." (or "..., whose block is still open: ..."). A writer with Python
  habits leaves out `}` and goes by indentation; the messages had named only the braces, and a model test series ran sixteen rounds
  on one missing `}` (a model tester's rounds 404 to 429; `tests/fx/diag/indent_slip_missing_brace_fail`; among the failing fixtures
  only the six about missing braces get the note).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-04-17`.

## 2026-12-04-17

The front end, on `1.11-dev`; not a release. Messages only.

- A nested function called from outside its host: SCOPE-001 for `report` had no hint; it reads "'report' is declared on line 13
  inside the body of `grades_to_marks`, as a nested function, so only `grades_to_marks` can call it. If it should stand on its own,
  the body of `grades_to_marks` needs its `}` above line 13." A host whose `}` was missing had taken in the next function (a model
  tester's round 426; `tests/fx/diag/nested_fn_called_outside_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-04-16`.

## 2026-12-04-16

The front end, on `1.11-dev`; not a release. Messages only.

- -14's "did you mean" for a name assigned with no `let` leaves out names of one or two letters: `m = ...` beside a loop variable `g`
  said "did you mean `g`?" (checked ahead of a model tester's round 426; `tests/fx/diag/assign_without_let_short_name_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-04-15`.

## 2026-12-04-15

The front end, on `1.11-dev`; not a release. Messages only.

- FLOW-001's hint names where the function's body ends: "The body of `grade` runs from line 3 to line 7: the final `ret` goes just
  above the `}` on line 7, outside every `if` and loop." A model that added `ret marks;` beside a `ret` inside an `if` whose `}` it
  had not seen met the same message again; the body ran on past the next function (a model tester's round 422;
  `tests/fx/diag/flow001_body_lines_fail`, `flow001_ret_in_open_if_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-04-14`.

## 2026-12-04-14

The front end, on `1.11-dev`; not a release. Messages only.

- `total = 0;` with no `let` before it, as Python declares a variable: SCOPE-001 had no hint; it reads "declare it first with `let`:
  `let total: Int = ...;`. Aether has no declaration by assignment; ..." (the type when the value shows it, else `Type`), and for a
  name one or two letters from a local, "did you mean `total`? ..." (a model tester's round 417, checked ahead;
  `tests/fx/diag/assign_without_let_fail`, `assign_without_let_map_fail`, `assign_misspelled_local_fail`).
- FUNC-001 for a `fn` at the left margin inside blocks left open: "declare it beside this one" sent a model round in a loop, since the
  `fn` only looked nested; the hint reads "it starts at the left margin, so a `}` is likely missing above it: the blocks opened at
  lines ... are still open there; close them with `}` first." The message was printed twice for one `fn`; it is printed once
  (round 419; `tests/fx/diag/nested_fn_margin_open_blocks_fail`; `nested_fn_deep_fail` keeps the old hint).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-04-13`.

## 2026-12-04-13

The front end, on `1.11-dev`; not a release. Messages only.

- `def` (and `func`, `function`, `fun`) at the left margin inside blocks still open: the hint adds "Above it, the blocks opened at
  lines 1, 3 and 6 are still open: close them with `}` first." (a model tester's round 414; `tests/fx/diag/def_inside_open_blocks_fail`,
  `def_inside_open_block_fail`; a top-level `def` keeps the plain hint, `def_top_level_plain_fail`).
- `for i in range(n):`: -10's loop-body hint quoted `range(...)` back as the collection; it reads "a loop body is written in braces,
  and Aether has no range(): `loop i in 0..n { ... }` (n is excluded)." (round 415; `tests/fx/diag/loop_range_call_colon_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-04-12`.

## 2026-12-04-12

The front end, on `1.11-dev`; not a release. Messages only.

- "expected '}' to close block (opened at line N)" at the end of a file gains a hint when more than one block is open, listing them
  ("3 blocks are still open at the end: lines 3, 5 and 8."), and when a `fn` at the left margin was parsed inside them, naming it as
  where the `}`s belong; it named only the innermost block, and a Python writer's next `fn` became a nested one (a model tester's round
  413; `tests/fx/diag/unclosed_blocks_margin_fn_fail`, `unclosed_block_margin_fn_fail`). The message itself is as it was.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-04-11`.

## 2026-12-04-11

The front end, on `1.11-dev`; not a release. Messages only.

- `elif` (and `elsif`, `elseif`) as a statement: the hint "spell it `else if`." reads "spell it `else if`, after the closing `}`:
  `} else if c { ... }`.", since a Python writer has not written the `}` either (a model tester's round 408;
  `tests/fx/diag/elif_python_shape_fail`). The if-expression's hint is as it was.
- An `else` inside an `if` (or `else if`) body whose `}` is missing: the hint said "this `else` has no `if` before it: an `if` takes one
  `else`, the last.", with the `if` right above; it reads "close the `if` body with `}` before the `else`: `} else if c { ... }`" (or
  `} else { ... }`). A second `else` after a finished `if ... else` keeps the old hint (round 409;
  `tests/fx/diag/else_if_in_open_if_body_fail`, `else_in_open_if_body_fail`, `else_twice_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-04-10`.

## 2026-12-04-10

The front end, on `1.11-dev`; not a release. Messages only.

- A loop body opened with Python's `:`: `for g in grades:` was "expected '<low>..<high>' in loop range", when a collection is fine; it is
  "expected '{' to open the loop body, not ':'", hint `loop g in grades { ... }`. After a range (`for i in 0..2:`) and a `while` condition
  the "expected '{'" messages gain a hint, as `if c:` had one; other loop headers that are neither (`do ... end`) get a hint naming both
  forms (a model tester's round 405; `tests/fx/diag/loop_colon_body_fail`, `loop_range_colon_body_fail`, `while_colon_body_fail`,
  `loop_do_end_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-04-9`.

## 2026-12-04-9

The front end, on `1.11-dev`; not a release. Messages only.

- SYN-001 for `shop::total(...)` where `mod shop` is in the program's own file gives that `mod`'s advice (move it into `shop.aether`
  and `use` it); it said "qualify it with a dot, `shop.total(...)`", which such a `mod` refuses with SCOPE-001 (a model tester's rounds
  401 and 402; `tests/fx/imports/double_colon_entry_mod_fail`). A module in a file of its own keeps the dot advice, where both forms
  work (`tests/fx/imports/double_colon_module_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-04-8`.

## 2026-12-04-8

The front end, on `1.11-dev`; not a release. Messages only.

- TUP-001's hint names a record with the tuple's own item types: `type Pair { a: Int; b: Real; }` for `let ps: (Int, Real)[]`, where it
  always said `a: Int; b: Int;` (a model tester's round 398; `tests/fx/diag/tuple_real_list_hint_fail`, `tuple_field_hint_types_fail`).
- FUNC-001 for a function used as a value names it in the hint, "call it directly, `Names(...)`, with its arguments", where it said
  `name(args)` (round 400; `tests/fx/diag/fn_value_hint_name_fail`).

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-04-7`.

## 2026-12-04-7

The front end, on `1.11-dev`; not a release. Messages only.

- A name in a `@pre` or `@post` that is no parameter, global or function: SCOPE-001's hint names what the contract reads, the function's
  parameters (and `result` in a `@post`, `self` in a method), and the nearest one when a name is close; it said "did you mean 'borrow(...)'?"
  for `borrower` (`tests/fx/diag/contract_unknown_name_fail`).
- SYN-001 for a list or map `const` inside `mod` names an exported function that returns it; "declare it with a top-level `let`" led to a
  second refusal there (`tests/fx/imports/list_const_in_mod_warn`).
- Examples: Google's Carbon model's sixth showcase, `aether_ntt` with its module `ntt_algebra` (NTT polynomial and big-number multiplies, a
  Huffman round trip through files, worker tasks), joins `examples/showcase`; the examples run lap skips it on a build without yyjson.

Re-grading 44,217 archived attempts: every attempt grades as it did on `2026-12-04-5`, the last re-grade.

## 2026-12-04-6

**Release `1.1`** (D75, D116): declared by the owner on 2026-12-04 and tagged `1.1`; `--version` prints
`Aether Compiler Version: 2026-12-04-6 (1.1)`. It carries the 97 languages `2026-11-29-1` to `2026-12-04-6`: all of `main` on that date.
The roadmap had named the release after 1.01 `1.02`, a diagnostics batch; the owner chose `1.1` for what `main` holds instead (D116). Under D75
as amended on 2026-11-28, the decision rows D100 to D114 turn silently wrong 1.01 behaviours into coded errors or right values; D112 is a freeze
break in D91's line, carried to a module written on one line; and D117 accepts as a set the changes of `2026-11-30-1` to `2026-12-02-21` that had
no row of their own. KPI S has no board on 1.01 or 1.1, so this release reads S by paired replay, as 1.01 did: of 274 archived first attempts,
242 graded passes as archived and 216 on the release binary, all 44 moves waived and none unwaived, the same counts as 1.01's row; its
`bench/results/instrument_log.csv` row is logged right after the tag. Known at the tag (`docs/releases/1.1.md`): two names that differ only by
case meet in a module's file and give `nil`; a `fn` above a module's `mod` block stops with an uncoded "has no compiled body"; a free function
called like a method on a method's result is an uncoded compiler error; an `if` whose branches are a Real field read from a map and an Int is an
Int with NARROW-001; a misspelled method of another file's type stops only when its line runs (D113); a function holds about 128 locals.

The front end, rea and pscal-core, on `1.02-dev`; not a release. Programs that ran print otherwise (D111), and some that ran are refused
(D112, D114): the owner's decisions of 2026-12-04.

- D111: an inferred `let` from a field or a method of another file's record type has the declared type, as in one file: `let a = it.price * 3;`
  with a Real `price` gave 7 for 7.5; so did `it.cost() * 3`, `xs[0].price * 3`, `m["k"].cost() * 3`, `get(it.prices, "a", 0.0) * 3` and
  `it.all()[1] * 3` (`tests/fx/imports/imported_real_operand_pass`).
- D112: a module written on one line exports its consts like any other: a program's own `const K` or `let K` next to it is NAME-001, as for a
  module on several lines; it printed the program's value, or stopped at run time (`tests/fx/imports/one_line_module_const_fail`).
- D114: a list or map `let` outside a module's `mod` block is SYN-001, with a hint that names an exported function returning it; it was never
  set, so the module saw it empty or the compiler stopped with an uncoded "Undefined variable". An Int, Real, Text or Bool `let` there works
  as before (`tests/fx/imports/list_above_mod_fail`, `scalar_above_mod_pass`).
- SYN-001 "expected ')'" after a Text that a `"` inside it ended early says how to write a `"` in a Text (`tests/fx/diag/quote_inside_text_fail`).
- Two programs by Google's Carbon model join `examples/showcase` (`aether_vm`, `aether_sam_linalg`), and every Carbon example starts with two
  lines that say who wrote it.
- SCOPE-001 "identifier 'x' not in scope" is printed once per name and line, also when another name came between; a record literal of a type
  from a module that did not compile named `stops` twice (`tests/fx/imports/broken_module_names_once_fail`).
- A loop over a name that is not in scope is SCOPE-001 "identifier 'Colours' not in scope", not TYPE-001 "cannot infer the type of the collection"
  (`tests/fx/diag/loop_over_unknown_name_fail`).
- SYN-001 for a `let` inside `mod` named `const`, which holds no list; its hint now names an exported function that returns the list
  (`tests/fx/imports/module_let_fail`).
- FX-001 for two calls of one builtin on a line printed twice, once with its hint (`tests/fx/diag/fx_twice_on_a_line_fail`).
- The compiler's uncoded "Undefined variable" no longer prints the function's locals after it; that list was a debug print.

Re-grading 44,217 archived attempts: no attempt grades otherwise than on `2026-12-04-5`.

## 2026-12-04-5

The front end and pscal-core, on `1.02-dev`; not a release. Messages only.

- A method that a `use`d module's type does not have, found when the line runs: "'hafl' is not a method of 'engine'", with a hint at the `type` declaration.
  It was "'engine.hafl' is a name with no value of its own" with a hint at module exports (`tests/fx/imports/misspelled_method_stop`).
- TOON-001 for a ToonDoc variable where a ToonNode is wanted, and the other way round, says what to write: `toon_root(doc)`, `toon_close(doc)` or
  `toon_free(node)` (`tests/fx/diag/toon_free_of_doc_fail`).

Re-grading 44,217 archived attempts: no attempt grades otherwise than on `2026-12-04-4`.

## 2026-12-04-4

The front end only, on `1.02-dev`; not a release. Programs that stopped now run.

- A method straight on what a method returns, `car.engine().half()`, when the types come from a `use`d module, and `cars[0].engine().half()` in one file too,
  stopped with AETH-RUNTIME-NO-VALUE "'half' is a name with no value of its own"; as a statement it was "Invalid expression cannot be used as a variable
  reference". A program with a function of that name keeps calling the function (`tests/fx/imports/imported_method_chain_pass`,
  `imported_chain_function_pass`, `tests/fx/lower/method_chain_on_element_pass`).

Re-grading 44,217 archived attempts: no attempt grades otherwise than on `2026-12-04-3`.

## 2026-12-04-3

The front end and rea, on `1.02-dev`; not a release. Programs that were refused now run.

- A method of a type from a `use`d module: a loop, a quantifier and a slice over its result, and `let names = shelf.names();`, were TYPE-001 or
  SCOPE-001 "'Shelf.names' not in scope" (`tests/fx/imports/imported_method_loop_pass`).
- A map in a field of such a type: `s.stock[k]` was TYPE-001 "this map is indexed where its type cannot be named", `s.stock[k] = v` and
  `length(s.stock)` stopped at run time, `k in s.stock` was SYN-001. `let n = get(s.stock, k, 0);` is inferred
  (`tests/fx/imports/imported_map_field_stop`).
- Two modules that export a type of one name: a loop over a field that the two types declare differently is TYPE-001. It took the second module's type
  for both, so a loop over an `Int[]` could print `1.0`; that was new in `2026-12-03-25` (`tests/fx/imports/two_types_of_one_name_fail`).
- A function of another file named after a type, `shelf_size` beside `Shelf`, was "Legacy method call 'shelf_size' is no longer supported"; a name that
  is not in scope no longer gets that line as well (`tests/fx/imports/type_and_prefix_pass`, `prefix_not_in_scope_fail`).

Re-grading 44,217 archived attempts: no attempt grades otherwise than on `2026-12-04-2`.

## 2026-12-04-2

rea, on `1.02-dev`; not a release. Messages only.

- NAME-001 "ambiguous reference to 'name'" has a hint with the ways out: "more than one module exports it: write `alpha.name` or `beta.name`"
  (`tests/fx/imports/ambiguous_export_fail`).

Re-grading 44,217 archived attempts: no attempt grades otherwise than on `2026-12-04-1`.

## 2026-12-04-1

The front end only, on `1.02-dev`; not a release. Programs that were refused now run.

- **A second `use` on a line**: the fields of its types were not read, so a loop over one was TYPE-001 "cannot infer the type of the collection", and
  `sorted_by` of one stopped (`tests/fx/imports/two_uses_on_a_line_pass`).

Re-grading 44,217 archived attempts: no attempt grades otherwise than on `2026-12-03-26`.

## 2026-12-03-26

pscal-core and the front end, on `1.02-dev`; not a release. Messages only.

- The hint of a failed `@pre` names the file of the call when that is not the function's: "the call on line 3 of program.aether passed dbl an
  argument its @pre rejects" (`tests/fx/imports/contract_call_in_other_file_fail`).
- A module's constant that is called, `rate()` beside `export const Rate`, was "'rate' is not callable." with no code; it is FUNC-001
  (`tests/fx/imports/imported_const_called_fail`).

Re-grading 44,217 archived attempts: no attempt grades otherwise than on `2026-12-03-25`.

## 2026-12-03-25

The front end only, on `1.02-dev`; not a release. Programs that were refused now run.

- **A loop, a quantifier and a slice over a field of another file's record type** were TYPE-001 "cannot infer the type of the collection"
  (`tests/fx/imports/loop_over_imported_field_pass`).
- `loop x in sorted(o.items)`, and the same with `sorted_desc`, `sorted_by`, `sorted_by_desc` and `reversed`, of any record's field.

Re-grading 44,217 archived attempts moves one: a program with `loop op in reversed(script.ops)` was refused and now runs; it numbers its
steps from the wrong end, so it is a wrong answer. The rest grade as on `2026-12-03-24`.

## 2026-12-03-24

pscal-core, on `1.02-dev`; not a release.

- **A stop inside a module names the module's file**, not the main file with the module's line: a map key, an index, a division, a contract, in a function
  or a method, also from the cache and in a `par` branch (`tests/fx/imports/module_stop_names_its_file_fail`, `module_method_stop_names_its_file_fail`).

Re-grading 44,217 archived attempts: no attempt grades otherwise than on `2026-12-03-23`.

## 2026-12-03-23

The front end only, on `1.02-dev`; not a release. Programs that were refused or stopped now run; `1.01` has all these faults. The first
two, and the third example, come from programs that Google's Carbon model wrote.

- **PAR-001 no longer takes a record's field for a global**: two `par` branches that make a record, `new Net { n: count }`, were "the global 'n' is
  written by par branch 1" (`tests/fx/par/par_field_named_like_local_pass`). A global that a branch changes is refused as before
  (`par_global_in_literal_value_fail`, `par_global_record_field_fail`).
- **A list that is added over several lines**, with a call in its item, stopped with "'__aether_app_3_1' is a name with no value of its own"; so did
  a slice's bounds, a list in front of another, and a loop whose range starts on the next line (`tests/fx/lower/append_over_lines_pass`).
- **A TOON call over several lines** was BUILT-002 "takes 2 arguments, but 1 was given", and a header over several lines that returns a tuple was
  SYN-001 (`tests/fx/lower/toon_call_over_lines_pass`). `tests/reformat_invariance.known` is empty: 62 pairs, now 0.
- TOON-001 also sees a call that is written over several lines (`tests/fx/diag/toon_doc_over_lines_fail`).
- **`try_parse_int` and the other `try_` functions work inside a module**; they were the uncoded "Function 'try_parse_int' expects 0 arguments,
  got 1." (`tests/fx/imports/checked_parse_in_module_pass`).

Re-grading 44,217 archived attempts: no attempt grades otherwise than on `2026-12-03-22`.

## 2026-12-03-22

pscal-core, rea and the front end, on `1.02-dev`; not a release. The first three change what programs with the fault print; `1.01` has all of them.

- **A record's field wins over a constant of its name** (D108): after `const n: Int = 5;`, `p.n` was 5 whatever the record held
  (`tests/fx/names/field_named_like_const_pass`).
- **A ToonDoc where a ToonNode is needed, or the reverse, is TOON-001 everywhere** (D109): in a call, a field, a list, a map, an
  assignment and a `ret`, also with another file's functions and types and inside a module. Only a variable of the main file was
  checked; the rest read 0 or an empty Text (`tests/fx/diag/toon_doc_for_node_fail`, `imports/toon_doc_across_files_fail`).
- **An imported function named like a builtin is called by its bare name** (D110): `upper`, `sum` and `join` of a module were the
  builtin's (`tests/fx/imports/import_named_like_builtin_pass`).
- A builtin in one file beside another file's own function of its name was SCOPE-001 (`builtin_beside_other_files_fn_pass`).
- `sorted_by` of a record's field or of a list literal stopped with "element 0 has no field 'n'"
  (`tests/fx/builtins/sorted_by_field_and_literal_pass`).
- `let (a, b) = f();` of another file's `f`: the hint was to write what is refused too (`imports/tuple_across_use_destructured_fail`).
- An error in the body of a module's function names the module's file, not the main one (`tests/fx/imports/module_error_path_fail`).

Re-grading 44,217 archived attempts: no attempt grades otherwise than on `2026-12-03-21`.

## 2026-12-03-21

pscal-core, rea and the front end, on `1.02-dev`; not a release.

- **Each file keeps its own constants** (D107): two modules, or a module and the main file, with a constant of one name shared one
  value, so `K + 1` in one file could read the other's K. What such programs print changes (`tests/fx/imports/const_per_file_pass`).
- No more "Warning: makeValueForType called with unhandled type 0" for a list that was empty when it was read from a map outside a
  function (`tests/fx/builtins/map_list_append_silent_pass`).
- `toon_close` of what is not a ToonDoc is AETH-RUNTIME-TOON-HANDLE with a hint; it had no code.

Re-grading 44,217 archived attempts: no attempt grades otherwise than on `2026-12-03-20`.

## 2026-12-03-20

pscal-core, rea and the front end, on `1.02-dev`; not a release. Programs of several files that stopped now run; `1.01` has the faults.

- **A module calls its own function beside a main-file function of its name**: `fn help` in both was the uncoded "Function 'help' expects
  0 arguments, got 1.", or TYPE-001 in the module (`tests/fx/imports/same_fn_in_module_pass`).
- **A module may be named like its type**: `mod stack { type Stack { fn push ... } }` stopped with "Global 'stack_vtable' not found"
  (`tests/fx/imports/module_named_like_type_pass`).
- **A method of another module's type**: as a statement it was AETH-RUNTIME-NOT-FUNCTION when that module was compiled later, and
  SCOPE-001 "method 'say' is not defined on type 'Log'" with the two `use` lines swapped (`method_across_modules_pass`,
  `use_order_methods_pass`). A module is compiled after those it uses.
- A module may call its own private function in full (`own_tools.help(x)`); it was refused with no message.
- Messages: `UNIT = "px";` on an imported const is SYN-001 with a hint (it was "Undefined variable"), too few values for a method of
  an imported type TYPE-001 (it had no code), and the hint for a `let` in a module no longer sends it above the `mod` line.

Re-grading 44,217 archived attempts: no attempt grades otherwise than on `2026-12-03-19`.

## 2026-12-03-19

Front end only, on `1.02-dev`; not a release.

- **The number functions refuse a value that is not a number** (D106): `sqrt("9")` was 0.0, `pow(2, "9")` 1.0, `floor([9, 4])` 0 and
  `bool("true")` false, with no word. A Text, a list, a map, a record or a tuple where the type is known is TYPE-001, with what to
  write instead (`tests/fx/diag/number_fn_text_fail` and three more). Programs that ran with such a call are refused.
- **A program's own `double(t: Text)`, `real(t: Text)` or `float(t: Text)` runs**: it was TYPE-001, "real() converts numbers, not Text"
  (`tests/fx/names/own_number_fn_pass`). `1.01` has the fault.

Re-grading 30,442 archived attempts: no attempt grades otherwise than on `2026-12-03-18`.

## 2026-12-03-18

pscal-core, on `1.02-dev`; not a release. Error messages only: what programs print and how they end does not change.

- **A builtin that refuses its value says so with a code**: "upper expects a Text argument.", "join expects a Text[]; ...", "Trim expects
  1 string argument.", "int_to_text requires an integer-compatible argument." and 88 more had none. They are AETH-RUNTIME-ARG-TYPE,
  AETH-RUNTIME-ARG-COUNT, AETH-RUNTIME-TOON-HANDLE, AETH-RUNTIME-FILE or AETH-RUNTIME-SQLITE-HANDLE, in Aether's words and with a hint
  (`tests/fx/diag/join_int_list_fail` and seven more).

Re-grading 30,442 archived attempts: 119 that ended in an error with no code on `2026-12-03-17` have one, and nothing else changes.

## 2026-12-03-17

Front end only, on `1.02-dev`; not a release. Programs that were refused now run; `1.01` has the faults.

- **One name may have two types in two blocks**: a loop variable, a parameter or a block's `let` beside a `let` of the same name and
  another type elsewhere in the function was TYPE-001, "cannot assign Text binding 'k' to Int binding 'j'" (found by a model tester;
  `tests/fx/names/same_name_two_types_pass`). A name that is really of the wrong type is refused as before
  (`tests/fx/names/same_name_two_types_fail`).
- **The names of the top-level `fx` block stay in it**: `fn f(d: Int) -> Int { ret d + 1; }` beside `fx { let d: ToonDoc = ...; }` was
  TOON-001 (`tests/fx/names/toon_name_two_types_pass`).
- **A value that goes on on the next line, or that only starts with a Text or a TOON getter**: `flag = a` and `== b;` on the next line,
  `let ok: Bool = toon_len(r)` and `== 1;` there, and `flag = same;` after `let same = "a" == "b";` were TYPE-001
  (`tests/fx/diag/scalar_flow_two_lines_pass`, `tests/fx/diag/toon_call_two_lines_pass`).
- "cannot assign Text binding 'k' to Int binding 'j'." also says what to write (`parse_int(t)`, `int_to_text(n)`, ...).

Re-grading 30,442 archived attempts: 51 attempts (17 programs) that were refused with TOON-001, a `loop v in values` or `let v: Int`
after a block with a ToonNode `v`, now compile. 6 pass, and 45 fail by faults of their own (34 `join` or `int_to_text` of an Int[]). No
attempt that passed on `2026-12-03-16` fails.

## 2026-12-03-16

Front end only, on `1.02-dev`; not a release. Programs that were refused now run; `1.01` has the fault.

- **A function that returns a tuple may stand behind something else on its line**: `fn a() -> Int { ret 1; } fn b() -> (Int, Bool) {
  ret (2, true); }` was SYN-001, "expected ')' to close parenthesized expression" (a model tester;
  `tests/fx/lower/tuple_fn_mid_line_pass`).

Re-grading 30,442 archived attempts: no attempt grades otherwise than on `2026-12-03-15`.

## 2026-12-03-15

Front end only, on `1.02-dev`; not a release. One message changes.

- **TUP-001 for a list of tuples as a return type**: `fn f() -> (Int, Text)[]` was SYN-001, "missing operator or `=`" (a model tester;
  `tests/fx/diag/tuple_list_return_fail`).

Re-grading 30,442 archived attempts: no attempt grades otherwise than on `2026-12-03-14`.

## 2026-12-03-14

Engine (pscal-core), on `1.02-dev`; not a release. Programs that printed `<VOID_TYPE>` print the value, and some that stopped or were
refused run.

- **A list literal as a value at top level keeps its elements** (D105): outside every function, `first([n])` printed `<VOID_TYPE>`, and
  `sum([n, 1])`, `[n] == [4]` and `f([k])` stopped (`tests/fx/lower/top_level_list_literal_pass`).
- **A list literal in a call that stands alone**: `show([t[0], t]);` and `nums([length(t)]);` were refused, "expects type ARRAY but got
  ARRAY" (`tests/fx/lower/list_literal_statement_argument_pass`).

Re-grading 30,442 archived attempts: no attempt grades otherwise than on `2026-12-03-13`.
## 2026-12-03-13

Engine (pscal-core), on `1.02-dev`; not a release. Programs that printed a wrong value print the right one, and some that were refused
run.

- **A type named like a builtin but for capitals does not change the builtin** (D104): beside a `type Round`, `round(2.6)` gave 2.6;
  `abs`, `length`, `floor`, `ceil`, `trunc`, `sqrt`, `trim`, `ord`, `chr`, `ln`, `exp` and `cos` gave their argument back beside such a
  type, and `max(a, b)` beside a `type Max` was refused (`tests/fx/lower/builtin_beside_type_name_pass`).

Re-grading 30,442 archived attempts: no attempt grades otherwise than on `2026-12-03-12`.

## 2026-12-03-12

Engine (pscal-core) and front end, on `1.02-dev`; not a release. Four messages change.

- **Arguments in the wrong order**: TYPE-001 for `remove(key, m)`, `has(key, m)` and `get(key, m, d)` says that the map comes first (a
  model tester). `join(",", xs)` stops with AETH-RUNTIME-ARG-TYPE, where it had no code, and the hint for `contains(v, xs)`,
  `index_of(v, xs)` and `count(v, xs)` says what comes first (`tests/fx/diag/*_argument_order_fail`).
- **A builtin as a branch of `par`** stops with AETH-RUNTIME-NOT-FUNCTION and a hint. It was "VM Error: CreateThread requires a
  procedure pointer or closure.", with no code (`tests/fx/diag/par_builtin_branch_fail`).

Re-grading 30,442 archived attempts: no attempt grades otherwise than on `2026-12-03-11`.

## 2026-12-03-11

Front end only, on `1.02-dev`; not a release. Programs that were refused now run, and messages change; `1.01` has the faults.

- **A builtin may be called beside a variable that differs by capitals**: with a `const MAX`, `max(a, b)` was SCOPE-001, "identifier
  'max' not in scope"; so was every builtin beside such a `let`, constant, parameter or loop variable
  (`tests/fx/lower/builtin_beside_capital_name_pass`).
- **TYPE-001 for a call that returns nothing** as an operand, a builtin's argument, a slice bound, the value of a `let` without a type
  or of a `ret` in a Void function. It was "Procedure 'show' cannot be used as a function.", with no code (a model tester;
  `tests/fx/diag/void_call_operand_fail`).
- **146 made-up names have a hint**, and `max(xs)` and `min(a, b, c)` name `max_of` and the nested call
  (`tests/fx/diag/name_hints_2026_12_fail`, `max_of_list_hint_fail`).

Re-grading 30,442 archived attempts: one that was refused passes; six attempts of one task run and give the right numbers in a layout the
task does not accept. No other attempt grades otherwise than on `2026-12-03-10`.

## 2026-12-03-10

Engine (pscal-core) and front end, on `1.02-dev`; not a release. Lists hold other values than before where they held wrong ones
(D103), and two messages change.

- **The elements of a list literal have the list's own type** (D103): `let w: Real[] = [0, 0]; w[0] = 0.5;` stored 0,
  `let z: Real[] = [x * 3];` kept 7 of 7.5, an `Int[]` of `max(n, 1)` held 3.0, `[t[0] + t[1], t[0]]` gave `104` for `h`, and
  `[chr(65), "é"]` gave `Θ`. A whole number in a `Real[]` literal is a Real, so `let z: Real[] = [1, 2]; println(z[0]);` prints `1.0`
  and not `1` (`tests/fx/lower/list_literal_element_type_pass`).
- **A function with too many variables** says so once, with a hint. The message came once for each further variable, with "duplicate
  variable" and "not found in scope" lines after it (`tests/fx/diag/too_many_variables_fail`).
- **`t[i]` where the bytes of a Text are not UTF-8** stops with AETH-RUNTIME-NOT-UTF8 and a hint. It was "VM Error: Failed to decode
  UnicodeString character.", with no code (`tests/fx/diag/text_not_utf8_fail`).

Re-grading 30,442 archived attempts: no attempt grades otherwise than on `2026-12-03-9`.

## 2026-12-03-9

Engine (pscal-core), on `1.02-dev`; not a release. One message changes.

- **A recursion without end whose calls hold many variables** stops with AETH-RUNTIME-STACK-OVERFLOW and its hint, once. It was
  "VM Error: Stack overflow.", with no code and printed several times (a model tester;
  `tests/fx/diag/stack_values_overflow_fail`).

Re-grading 30,442 archived attempts: 19 that stopped with no code have one, and none passes or fails otherwise.

## 2026-12-03-8

Front end only, on `1.02-dev`; not a release. One hint is new.

- **FX-001 says where the `fx` block goes**: in the function's own body, since a block around a call of the function does not
  count. It had no hint (a model tester; `tests/fx/diag/fx_in_helper_fail`).

## 2026-12-03-7

Front end only, on `1.02-dev`; not a release. Programs that were refused now run; `1.01` has the fault.

- **A variable named like a type but for a capital letter may stand before a `{`**: with a type `Grid`, `loop row in grid { ... }` was
  SYN-001, "Expected ':' after field name in record initializer"; so were `if`, `while`, a range and an if-expression (a model
  tester; `tests/fx/lower/variable_named_like_type_pass`).

Re-grading 30,442 archived attempts: four that were refused pass, and three attempts of one program run and print its own wrong total.

## 2026-12-03-6

Engine (pscal-core) and front end, on `1.02-dev`; not a release. Programs that stopped now run; `1.01` has the fault.

- **A list of Texts may hold one non-ASCII character**: `let a: Text[] = ["a", "é"]; a[1] = a[1] + "!";` and a longer Text in
  `[t[1], "word"]` stopped with "Cannot assign multi-character string to WIDECHAR", with no code
  (`tests/fx/lower/text_list_one_character_pass`).

## 2026-12-03-5

Front end only, on `1.02-dev`; not a release. Programs that were refused or stopped now run; `1.01` has the fault.

- **A nested fn can use a variable of its host and hide it in an inner block**: `if n > 0 { let n: Int = 7; ... }` was
  "identifier 'n' not in scope", or stopped with AETH-RUNTIME-NO-VALUE. A call to a nested fn that reads the name, made from inside
  that block, is SCOPE-001 (`tests/fx/lower/nested_fn_inner_shadow_pass`, `tests/fx/diag/nested_fn_inner_shadow_call_fail`).

## 2026-12-03-4

Engine (pscal-core) and front end, on `1.02-dev`; not a release. A program that was refused now runs, and one message changes.

- **A call that stands alone takes two characters joined**: `put(t[0] + t[1]);` was "expects type UNICODESTRING but got INTEGER"
  (`tests/fx/lower/call_statement_arguments_pass`).
- **SYN-001 for an assignment to a variable named `par`, `fx`, `loop`, `ret`, `let`, `use` or `fn`** names the word: `par[k] = v;` was
  "expected '{' to open par block" (a model tester; `tests/fx/diag/word_assignment_fail`).

## 2026-12-03-3

Front end only, on `1.02-dev`; not a release. Four hints change.

- **SYN-001 for a record written another way** names the braces: `new G(m: 1)` and `G(m: 1)` were told to give the values in order, and
  `(m: 1)` and `new G { .m = 1 }` got no hint (a model tester; `tests/fx/diag/record_*`).

## 2026-12-03-2

Engine (pscal-core), on `1.02-dev`; not a release. Programs that stopped now run; `1.01` has the fault.

- **A character of an element the engine has no type for is read**: `split(t, ",")[0][0]`, `["ab"][0][1]`,
  `rows()[0][0][1]` and `m["a"][0][1]` on a `Map[Text, Text[]]`. They stopped with INDEX-NOT-ARRAY
  (`tests/fx/lower/text_index_of_untyped_element_*`).

## 2026-12-03-1

Engine (pscal-core) and front end, on `1.02-dev`; not a release. Programs that were refused now run, and a warning comes in more places; `1.01`
has the fault.

- **A call that stands alone takes every argument the same call takes where its value is used.** `put(t[i]);`,
  `put(split(t, ",")[0]);`, `num(max(n, 1));` and `dec(parse_float(t));` were refused with no code ("expects type UNICODESTRING but
  got POINTER"), and a Real for an Int parameter got the NARROW-001 warning and was refused as well (a model tester;
  `tests/fx/lower/call_statement_arguments_pass`).
- **NARROW-001 sees the types of elements, fields, tuple slots, map values and builtins**: `let n: Int = ys[0];` on a
  `Real[]` was cut with no warning. `Int / Int` stays quiet (`tests/fx/diag/narrow_typed_values_warn_pass`).

## 2026-12-02-52

Engine (pscal-core) and front end, on `1.02-dev`; not a release. Programs that stopped now run; `1.01` has the fault.

- **`real_to_text` takes an Int**, as the other builtins with a Real parameter do: `real_to_text(2)` is `"2.0"`. It
  stopped with "real_to_text expects 1 real argument" (`tests/fx/builtins/real_to_text_int_pass`).
- **TYPE-001 names the conversion for the two types**, `int(b)`, `parse_int(t)`, `n != 0` and so on. It gave one list
  for every pair, and for a Map too (`tests/fx/diag/type_*_into_*`).

## 2026-12-02-51

Front end only, on `1.02-dev`; not a release. One hint changes.

- **TUP-001 for `let (a, b) = f(...)`** says why `f` does not fit: no such name, a builtin or a function that gives one
  value (with the `try_` form when there is one), or a variable. One hint served them all (a model tester;
  `tests/fx/diag/tuple_callee_*`).

## 2026-12-02-50

Engine (pscal-core), on `1.02-dev`; not a release. Programs that stopped now run; `1.01` has the fault.

- **A Text of one non-ASCII character is taken by every builtin that takes a Text.** Written in place, or read from a
  list of such Texts, `"é"` stopped the TOON getters, `toon_has_key`, `toon_parse`, `file_exists`,
  `get_env`, `has_builtin`, `builtin_info` and `mstream_from_text` ("expects a string"); in a variable it worked
  (`tests/fx/builtins/one_character_*`).

## 2026-12-02-49

Front end only, on `1.02-dev`; not a release. One message changes.

- **CON-001 for a `@pre` that reads `self`** says that the argument or the record is at fault; it named the
  argument only (a model tester; `tests/fx/diag/contract_condition_method_fail`).

## 2026-12-02-48

Front end only, on `1.02-dev`; not a release. Programs that were refused now run; `1.01` has the fault.

- **`sorted_by` and `sorted_by_desc` work on a record type of an imported module.** They were FIELD-002,
  "Unknown field 'n' in type 'R'", though the field exists (`tests/fx/imports/sorted_by_import_*`).

## 2026-12-02-47

Front end only, on `1.02-dev`; not a release. A D75 silent-wrong fix by the owner's decision; programs that
ran can print something else. `1.0` and `1.01` have the fault.

- **`sorted_by` and `sorted_by_desc` on a record type with methods sort by the named field** (D102). They
  took the field before it: another order with no message, or a stop, "the sort field is not an Int, Real
  or Text" (`tests/fx/basic/sorted_by_method_type_pass`).

Re-grading 30,442 archived attempts changes none of them.

## 2026-12-02-46

Front end only, on `1.02-dev`; not a release. Programs that were refused now run; `1.01` has the fault.

- **A field or method of a record that a library call gives**: `get(m, k, d).x`, `values(m)[0].x`,
  `reversed(rs)[0].x`, `get(m, k, d).method()`, and `rows()[1].x` on an element of a list that the
  program's own function gives. They were "Unknown field 'x'", with no code or file (found by a model
  tester). `f().x` on the program's own function stays FIELD-002
  (`tests/fx/basic/call_record_receiver_pass`, `diag/own_call_field_fail`).

## 2026-12-02-45

Front end and engine (pscal-core), on `1.02-dev`; not a release. Two D75 silent-wrong fixes by the owner's
decision; programs that ran can print something else. `1.0` and `1.01` have both faults.

- **Two empty lists are equal** (D100, `W5-08`): an empty list from a slice, a call or a fill was not
  `== []`. `empty_array_eq` passes now (`tests/fx/basic/empty_list_equal_pass`).
- **A list `+` stored in an element uses the index** (D101): `rows[1] = rows[0] + [5]` appended to
  `rows[1]` and never read `rows[0]`; the same for `ls[1].n = ls[0].n + xs`
  (`tests/fx/basic/element_sum_index_pass`).

Re-grading 30,442 archived attempts changes none of them for either fix.

## 2026-12-02-44

Front end only, on `1.02-dev`; not a release. Programs that were refused now run; `1.01` has the fault.

- **A list `+` can be stored under a map's key.** `m[k] = xs + [v];` was TYPE-001, "only as the whole
  value of a `let`, an assignment or a `ret`", which it was; only `m[k] = m[k] + ...` worked. Found by a
  model tester (`tests/fx/basic/map_list_sum_pass`).

## 2026-12-02-43

Front end only, on `1.02-dev`; not a release. Programs that were refused now run; `1.01` has the fault.

- **Lists in records and in lists can be added.** `a.nums = a.nums + b.nums`, `a.nums = [7] + a.nums`,
  `a.nums += b.nums`, `x = rows[0] + rows[i]` and the like were TYPE-001, "only as the whole value of a
  `let`, an assignment or a `ret`", which they were, or stopped at run time. The sum is a list of its
  own, also when two names reach one list (`tests/fx/basic/list_field_sums_pass`).

## 2026-12-02-42

Front end only, on `1.02-dev`; not a release. Programs that were refused now run; `1.01` has the faults.

- **A record in a map parameter can be changed.** `m[k].cents = 5;` was ARR-001, "the caller never
  sees this change". Records are shared, so the caller does, as it does through a list parameter
  (`tests/fx/basic/map_record_param_pass`). A map's own values (`m[k] = v`, `remove`, a list or a
  map in it) are still the caller's copy, and ARR-001.
- **More writes to a record that a map holds**: `m[k].xs += [v]`, `m[k].xs = m[k].xs + [v]`,
  `m[k].xs = ys + [v]`, `m[k].by[q] += v`, a computed key, and the slice `m[k].xs[a..b]`
  (`tests/fx/basic/map_record_writes_pass`).

## 2026-12-02-41

Front end and engine (pscal-core and rea), on `1.02-dev`; not a release. Only messages change.

- **Words and numbers of other languages**: `assert`, `panic`, `lambda`, `spawn`, `await`, `with`,
  `echo`, `console.log`, `System.out`, `println n`, `end=` and `sep=`, `$"..."`, `2 ** 3`, `0b11`,
  `5L`, `2.5f` and `1,000` each say what to write, and so does `par i in ...`
  (`tests/fx/diag/assert_*_fail`, `number_*_fail` and others).
- **Tuples**: a tuple passed as a plain value, a field or `[0]` read from one, `let a, b = f();` and
  `let p = (1, 2);` say how a tuple is read and made; two of them named `__AetherTuple1`
  (`tests/fx/diag/tuple_*_fail`).

## 2026-12-02-40

Front end only, on `1.02-dev`; not a release. One warning is new.

- **A variable that hides an imported function has a warning** (FUNC-001): `let scale: Int = 7;`
  and then `scale(3)`, with `scale` from `use "tools";`, stops at run time, and nothing said why.
  A built-in or a function of the same file is never hidden (`tests/fx/diag/variable_hides_import_fail`).

## 2026-12-02-39

Front end and engine (pscal-core and rea), on `1.02-dev`; not a release. Only messages change, and
one warning is new.

- **A called variable has a warning** (FUNC-001): `xs(0)`, `m("a")` and `n(0)` where no function has
  the name. They compile and stop at run time, now as AETH-RUNTIME-NOT-FUNCTION in plain words
  (`tests/fx/diag/*_called_fail`, `variable_shares_name_pass`).
- **Mistakes from other languages**: `switch (n) { ... }`, `let t: Text = match n { ... };`, and
  `1 if b else 2` in a call, parentheses, a list or a `let` name the Aether form; `xs[0, 1]` says
  `xs[i][j]`; an if-expression without `else` says why it needs one.
- **Types and methods**: `Dish("a")` and `Dish.label(d)` say that `Dish` is a type; `d.label` says
  that it is a method; a method called with too many values has a code and counts them without its
  record (AETH-RUNTIME-ARG-COUNT).

## 2026-12-02-38

Engine (pscal-core and rea), on `1.02-dev`; not a release.

- **A list picked by an if-expression can go straight to a function.**
  `show(if b { mk(1) } else { mk(2) });` was refused, "expects type ARRAY but got ARRAY", when a
  branch is a call or a list literal (`1.01` has the fault). Branches of another type are still
  TYPE-001 (`tests/fx/basic/if_list_argument_pass`).
- **Changing a constant has a code, a file and a hint.** `K = 5;` printed no file and no code,
  and `shapes.SIDES = 5;` was "Undefined variable"; both are SYN-001, the code a nested
  function's write already had. `shapes.area = 1;` on a module's function is SCOPE-001 and says
  that it is a function (`tests/fx/diag/const_write_*`, `module_function_write_fail`). The same
  programs are refused.

## 2026-12-02-37

Engine (pscal-core), on `1.02-dev`; not a release. Found by a model tester; `1.01` has the same fault.

- **A list from one call can go straight to a `Void` function.** `show(quarter(p));` and
  `show(split(t, ","));` were refused, "expects type ARRAY but got ARRAY" (or VOID), when
  `show` returns nothing. They now run. A list of another type, a Text or an Int is still
  TYPE-001, and the callee's copy is its own (`tests/fx/basic/list_call_argument_pass`).
- **Codes and plain words for more stops at run time.** `contains`, `sorted`, `sum` and the
  like on a map (AETH-RUNTIME-ARG-TYPE); `"a" & "b"` and `[1] < [2]` (AETH-RUNTIME-OPERANDS);
  a name with no value, such as a module's (AETH-RUNTIME-NO-VALUE). `m += {...}` has a
  map's hint. The same programs stop in the same places (`tests/fx/builtins/*_map_fail`,
  `operands_*_fail`).

## 2026-12-02-36

Front end only, on `1.02-dev`; not a release. Only messages change.

- **A keyword used as a name says so.** `let nil: Text[] = [];` was "expected
  name after 'let'". The same for a parameter, a const, a type and a loop
  variable (`tests/fx/diag/keyword_*_fail`). `loop nil in 0..3` spoke of
  `while`, a mistake of `2026-12-02-28`.

## 2026-12-02-35

Front end only, on `1.02-dev`; not a release. One message changes.

- The error for joining two lists inside another expression showed a name the
  compiler makes up, `__aether_slice_0`, when the left side was a part of a
  list (`tests/fx/diag/list_plus_in_tuple_fail`).

## 2026-12-02-34

Front end only, on `1.02-dev`; not a release. Only messages change.

- **A module call with no `use` names the fix.** `shapes.area(5, 1)` with
  shapes.aether beside the program says to write `use "shapes";`. If the
  module in that file has another name, the message gives it.
- **Mistakes with a module have plainer errors:** `using`, `from ... import`,
  `#include`, `module Name`, and `pub fn` or `let` inside a `mod`.
- The fixtures are `tests/fx/imports/module_*`.

## 2026-12-02-33

Front end only, on `1.02-dev`; not a release. Every program that compiled
before still compiles and runs the same.

- **New warnings, SYN-001, for three mistakes that ran without a word**, on
  1.0 as well (`tests/fx/diag/if_semicolon_warn_pass`):
  - `if n > 9; { ... }`: the `;` is the whole body, so the block always runs.
  - `else; { ... }`: the same.
  - `word = "b" if n > 9;`: the `if` does not guard the statement before it.
- **Mistakes in a condition have plainer errors:** `===`, `<>`, `=<`, `is`,
  `then`, `between`, `elsif`, `unless`, `elif` in an if used as a value, a
  `:` for the braces, an extra `)`, two conditions with a comma, and a second
  `else`.
- The hint for `=>` in a condition spoke of functions only.
- The fixtures are `tests/fx/diag/if_*`.

## 2026-12-02-32

Front end only, on `1.02-dev`; not a release. Every program that compiled
before still compiles and runs the same.

- **Two hints of `2026-12-02-28` were wrong.** `loop k, v in m` on a map gave
  the advice for a list; it says to loop over the keys. "Aether has no `in`
  test" is false, since `"a" in m` works on a map; the hint says that `in`
  tests a map's keys only.
- **Mistakes with a map have plainer errors:** `{a: 1}` with no quotes,
  `{"a" = 1}`, `{"a" => 1}`, `["a": 1]`, `m["z"] ?? 0`, `del m["a"]`,
  `delete(m, "a")`, and `2 in xs` on a list.
- The fixtures are `tests/fx/diag/map_*_fail` and `in_*`.

## 2026-12-02-31

rea pin on `1.02-dev`; not a release. Every program that compiled before
still compiles and runs the same.

- **A call with the wrong number of values is TYPE-001** and says how many the
  function takes, their names, and how many the call gives. It had no code
  (`tests/fx/diag/call_few_fail`, `call_many_fail`).
- **Reading a field that a record does not have lists the fields it has**, and
  says "type", not "class" (`tests/fx/diag/field_read_unknown_fail`).
- **Mistakes in a function have plainer errors:** a parameter with no type or
  with the type first, `mut a`, a default value, `...b`, `<T>`, named values
  in a call, `=>`, a body after `:` or `=`, `-> Int, Int`, a function written
  as a value, and `pub`, `static`, `async`, `fun` or `int` in front.
- **New warning, NAME-001:** two parameters of one name. The last value won
  without a word, on 1.0 as well (`tests/fx/diag/param_twice_warn_pass`).

## 2026-12-02-30

Front end only, on `1.02-dev`; not a release.

- **`t += xs` with a Text on the left and a list on the right compiles
  again.** It ran on 1.0, and `2026-12-02-28` refused it by mistake.
- **New warning, TYPE-001:** a list or a record joined to a Text with `+`. It
  gives a place in memory, such as `ARRAY(dims:1, ...)`, not the values, on
  1.0 as well. What runs does not change
  (`tests/fx/diag/text_join_list_warn_pass`).
- **Mistakes with text have plainer errors:** `# comment`, `-- comment`,
  `r"abc"`, `"a" . "b"`, `"a" .. "b"`, backticks, `s[0..=1]`, `s.append(t)`,
  `s.is_empty()`, `s.charAt(1)`, `string(4)` and `sprintf(...)`.
- The fixtures are `tests/fx/diag/text_*`.

## 2026-12-02-29

pscal-core pin on `1.02-dev`; not a release. The same programs stop in the
same places; only the message changes.

- **Five stops at run time have a code and say what to write:**
  - `n[0]` on a number, `p[0]` on a record: AETH-RUNTIME-INDEX-NOT-ARRAY.
  - `xs["a"]` on a list, `t["a"]` on a Text, `p["n"]` on a record:
    AETH-RUNTIME-INDEX-KEY.
  - `xs + 4`, `xs - [1]`, `t -= "b"`, `p + p`: AETH-RUNTIME-OPERANDS, in
    Aether's own type names.
  - `new P(3)`: AETH-RUNTIME-NEW-ARGS.
- The fixtures are `tests/fx/builtins/index_*_fail`, `operands_*_fail` and
  `new_args_fail`.

## 2026-12-02-28

Front end only, on `1.02-dev`; not a release. Every program that compiled
before still compiles and runs the same.

- **`xs += [4]` works on a list**: it is `xs = xs + [4]`, as D7 says. It
  compiled and then stopped with the uncoded "Operands must be numbers"
  (`tests/fx/basic/list_plus_equals_pass`).
- **Mistakes in a loop header have plainer errors.** `while i in 0..3`,
  `loop (i in 0..3)`, `loop i = 0..3`, `loop i 0..3`, `loop x of xs`,
  `loop i, x in xs`, `for (...; ...; ...)`, `loop until ...`, `0..=2` and
  `0...3` say what to write; most were "expected '{' to open loop body".
- **So do mistakes with a list:** a missing `,`, `[... for x in xs]`,
  `(1, 2, 3)`, `xs[0:2]`, `[]Int`, `List<Int>`, `sum++` and `2 in xs`.
- The fixtures are `tests/fx/diag/loop_*`, `list_*`, `plus_plus_fail` and
  `in_test_fail`.

## 2026-12-02-27

Front end only, on `1.02-dev`; not a release. Two refusals of `2026-12-01-1`
are undone (D99): both forms ran correctly on 1.0 and 1.01.

- **`!n` on an Int asks whether it is zero again**, and its value is a Bool
  everywhere: `if !n` and `let b: Bool = !n` compile too, which 1.01 refused
  (`tests/fx/basic/int_not_pass`).
- **`toon_key_or(node, key, [])` compiles again.** A missing key now gives an
  empty node, as `toon_null()` does; 1.01 stopped with "Cannot assign ARRAY to
  integer" (`tests/fx/basic/toon_empty_list_fallback_pass`).

## 2026-12-02-26

Front end only, on `1.02-dev`; not a release. Every program that compiled
before still compiles and runs the same.

- **Mistakes in a record have plainer errors**, and one error each, not two:
  `=` for `:`, a missing `,`, `;` for `,`, a field with no value, quotes around
  a field name, `...p`, `p->n`, `p?.n`, `p.0`, `P(3, "x")` with no `new`,
  `type P = { ... }` and `Int n;` in a type.
- **A field declared twice in a type is NAME-001 at its line.** The error had
  no file, line or code.
- **New warnings, NAME-001:** a `type` declared twice in one file (the first
  one is ignored) and a field given twice in `new` (the first value is
  ignored). Both ran without a word, on 1.0 as well.
- The fixtures are `tests/fx/diag/record_*` and `type_*`.

## 2026-12-02-25

Front end only, on `1.02-dev`; not a release.

- **A contract that compares map literals compiles again.**
  `@pre {"a": 1} != {"b": 1}` runs on 1.0 and 1.01, and `2026-12-02-24`
  refused it as a contract in braces. Only a text that is all inside one pair
  of braces is refused (`tests/fx/diag/contract_near_miss_pass`).
- **A contract that cannot be read is an error at its own line.**
  `@pre a === 3`, `@pre && a > 0` and `@post: result > 0` were SYN-001
  "unexpected token 'fn'" at the program's last function.
- **Plainer messages, with no change to what compiles:** a condition that
  continues on the next line, a condition that is on the next line, a text
  after the condition (`@pre a > 0, "must be positive"`), `=` for `==`, and
  `result.5` on a pair, which named a compiler field. An error in a `mod` is
  reported once.
- **New warnings, ANN-001, with no change to what compiles or runs:** `@ pre`
  with a space, which checks nothing, and `@pre ok = true`, which sets `ok`
  and always passes.
- The fixtures are `tests/fx/diag/contract_*`.

## 2026-12-02-24

Front end only, on `1.02-dev`; not a release.

- **A contract written in braces no longer crashes the compiler.** The parser
  of a contract's text started with one field unset, so
  `@post { result.0 >= result.1 }` read whatever the stack held: a wrong
  SYN-001 at the next `fn` on 1.0 and 1.01, and a crash every time on
  `2026-12-02-23`. It is ANN-001 at the contract, with the condition to write
  (`tests/fx/diag/contract_braces_*`).
- **A contract that is not a Bool has its own message again.** Since
  `2026-12-01-1` `@pre a` on an Int said "`!` negates a Bool", for a `!` the
  compiler added. A list as a contract was an uncoded stop at run time; it is
  TYPE-001 (`tests/fx/diag/contract_not_bool_fail`, `contract_array_fail`).
- **`toon_key_or(node, key, [])` names the fallback**, not "the two branches
  of this if-expression" in a program with none
  (`tests/fx/diag/toon_fallback_array_fail`).

## 2026-12-02-23

Front end only, on `1.02-dev`; not a release.

- **A function type has its own message.** `less: fn (Rec, Rec) -> Bool` was
  SYN-001 "expected ')' to close parameter list", and
  `less: (Rec, Rec) -> Bool` was TUP-001 with advice to make a record. Both
  are FUNC-001: a function is not a value, so pass one that says which to use
  and branch with `if`. The same in a record field, a `let` and a return
  type. A parameter typed `Function` or `Callable` stays TYPE-002 and says
  the same (`tests/fx/diag/fn_type_*`).

## 2026-12-02-22

pscal-core pin on `1.02-dev`; not a release.

- **How programs run changes: one character of a plain-letter Text in a list
  can be set to any character.** `xs[0][1] = "😀";` after `["abcde", "x"]`
  stopped with the uncoded "Cannot assign multi-byte character", and `"é"`
  was stored as another letter, `Θ`, with no error. 1.0 and 1.01 do the same
  (`tests/fx/basic/text_character_set_pass`).
- **A type inside `let (a, b) = ...` has its own message.**
  `let (text: Text, ok: Bool) = f();` was SYN-001 "expected ')'"; it says the
  names take no types and shows what to write
  (`tests/fx/diag/tuple_names_typed_fail`).

## 2026-12-02-21

pscal-core pin on `1.02-dev`; not a release.

- **How programs run changes: a Text counts characters wherever it came
  from.** A value with an accent or an emoji stored into a list of
  plain-letter Texts (`a[0] = "ébcd";` after `["....", "ab"]`) was measured,
  indexed and sliced by bytes, with no error: its length was 5 and `a[0][1]`
  a broken byte. A piece of `split`, and the result of `trim`, a TOON text
  getter, `mstream_text`, `get_env`, `sqlite_column_text` or
  `sqlite_column_name` used directly, had the same fault. 1.0 and 1.01 have
  it too (`tests/fx/basic/text_list_counts_characters_pass`,
  `tests/fx/builtins/text_result_counts_characters_pass`).

## 2026-12-02-20

pscal-core pin on `1.02-dev`; not a release.

- **A failed `@pre` names the line of the call.** CON-001 gives the
  function's own line, and its hint said only that "a call" passed a bad
  argument; it now says which, "the call on line 100 passed withdraw an
  argument its @pre rejects". A `par` branch keeps the old wording
  (`tests/fx/diag/pre_failed_call_line_fail`).

## 2026-12-02-19

rea pin on `1.02-dev`; not a release.

- **SCOPE-001 for a local says where it was declared.** A local read after
  its `if` or loop, or above its own `let`, had no hint; the hint gives the
  line of the declaration and says to move it above the use or before the
  block (`tests/fx/diag/local_read_after_if_fail`,
  `loop_var_read_after_loop_fail`, `local_used_before_let_in_loop_fail`).

## 2026-12-02-18

rea pin on `1.02-dev`; not a release.

- **What compiles changes: a local used above its `let` from inside a loop or
  an `if` is SCOPE-001.** It compiled: a read stopped at run time with the
  uncoded "Undefined global variable 'b'", and a plain assignment was lost
  without a word. A use in the same block was already SCOPE-001, and a
  function may still read a global declared below it
  (`tests/fx/diag/local_used_before_let_in_loop_fail`,
  `local_used_before_let_in_if_fail`, `local_assigned_before_let_in_loop_fail`,
  `tests/fx/basic/local_order_legal_pass`).
- **PAR-001 for an array assigned from another** (`let b: Int[] = a;`) calls
  it an array, not a record, and shows the accepted copy, `b = a[0..];`
  (`tests/fx/par/par_aliased_array_fail`).

## 2026-12-02-17

rea pin on `1.02-dev`; not a release.

- **A module's private function called by its bare name has a hint.** It was
  SCOPE-001 with nothing more, while the qualified call said "is not
  exported". The hint names the module and says to write `export fn`
  (`tests/fx/imports/private_fn_bare_call_fail`).

## 2026-12-02-16

pscal-core pin on `1.02-dev`; not a release.

- **TOON stops print their hint on its own line.** AETH-RUNTIME-TOON-PARSE,
  -TOON-KEY-ARGS, -TOON-GET-INDEX-ARRAY and -TOON-GET-INT-ARITY wrote
  "hint:" on the message's line, so `--diagnostics-json` kept it inside
  `message`. A number too large for a Real in `toon_parse`'s input (`1e400`)
  now gets a hint to send it as a JSON string
  (`tests/fx/builtins/toon_parse_hint_line_fail`).

## 2026-12-02-15

Front-end diagnostics on `1.02-dev`; not a release.

- **An unsupported `@cost` unit lists the units** (ns, us, ms, s, op, ops,
  step, steps) in its ANN-001 hint (`tests/fx/diag/cost_unit_hint_fail`).
- **`self` in a top-level function's contract** is still SCOPE-001; the hint
  says to move the method into its `type` (`tests/fx/diag/self_toplevel_contract_fail`).

## 2026-12-02-14

pscal-core pin on `1.02-dev`; not a release.

- **How programs print changes: a Real with a width alone keeps its form
  (D33).** `println(1.5:8)` printed `1.500000E+00`; it prints `     1.5`,
  the shortest form `println(1.5)` gives, padded. A precision still fixes the
  decimals (`1.5:8:2` is `    1.50`).
- **`x:.2` means two decimals (D7, class 1).** It printed `3.141590E+00`;
  it now prints as `x:0:2` does. The spec's D.colonfmt.1 and the surface
  registry's `colon_precision` say so (`tests/fx/builtins/print_width_real_pass`).
- **What compiles changes: a builtin documented `-> Void` used as a value is
  TYPE-001.** `println("ok=", mstream_write_byte(ms, 68))` printed
  `<VOID_TYPE>`, and `let n: Int = mstream_write_byte(ms, 69);` stopped with
  the backend's uncoded "Cannot assign VOID to integer"; the front end's table
  of returns lacked those builtins, so the documented signature now decides.
  `http_cancel`, `socket_close` and `socket_set_blocking` are left out: they
  are documented `-> Void` but return an Int that programs may have stored
  (`tests/fx/diag/void_builtin_value_fail`). A binding of any Void call says
  the call "returns nothing" instead of asking for a conversion.
- **Hints for `parse_real` and `Int.MIN`**: SCOPE-001 now names
  `parse_float`/`try_parse_real`, and says `Int` is a type with no members
  (`tests/fx/diag/parse_real_name_fail`, `int_min_member_fail`).
- **What compiles changes: a leading UTF-8 byte-order mark is skipped.** A
  file saved with one was SYN-001 "unexpected token" quoting the mark's first
  byte (`tests/fx/basic/bom_source_pass`).
- **A non-ASCII character outside a Text literal or a comment is named.**
  `let café: Int` was "missing operator or `=` between `caf` and" a broken
  byte; it is SYN-001 "'é' (U+00E9) is not allowed outside a Text literal or
  a comment.", with hints for curly quotes, invisible spaces, `≤`, `≥`, `≠`,
  `→` and dashes (`tests/fx/diag/non_ascii_name_fail`, `curly_quote_text_fail`).

## 2026-12-02-13

pscal-core pin on `1.02-dev`; not a release.

- **A record field never set stops with a code.** After `new Outer()`, a
  field whose type is a record is empty; `o.inner.v` stopped with the
  engine's "Cannot access field on a nil pointer." It is
  `[AETH-RUNTIME-NIL-RECORD]` with a hint to assign the field or build it in
  the literal (`tests/fx/builtins/nil_record_field_fail`).
- **A sibling method called bare gets a hint.** `base()` inside another
  method of the same type is still SCOPE-001; the hint now says to call it
  through `self.base(...)` (`tests/fx/diag/method_bare_sibling_call_fail`).
- **What compiles changes: `has_builtin` with the wrong number of arguments
  is BUILT-002.** `has_builtin("println")` compiled and stopped at run time
  with the engine's uncoded "has_builtin expects exactly 2 arguments."; it is
  now rejected at compile time like every other arity slip
  (`tests/fx/diag/has_builtin_arity_fail`).

## 2026-12-02-12

Front-end diagnostic on `1.02-dev`; not a release.

- **An uninferred field read's hint names the field's type.** `let n = r.n;`
  is still TYPE-001 (a field read is not inferred), but its hint said
  `let n: Real = ...;` whatever the field was; it now gives the declared
  type, `let n: Int = ...;` (`tests/fx/diag/let_field_read_infer_hint_fail`).

## 2026-12-02-11

pscal-core pin on `1.02-dev`; not a release.

- **How programs print changes: a width is a minimum, in characters (D33,
  W5-13).** Inside `print`/`println`, `"é":3` printed `233`, a Text holding
  non-ASCII (`"naïve":7`) printed spaces and `?`, and a Text longer than its
  width was cut (`"abcdef":3` was `abc`). A Text now pads on the left to the
  width counted in characters and prints whole when longer, as a number
  does. A Bool with a width prints `true`/`false`, as without one (was
  `TRUE`/`FALSE`). The full guide's printing section, the spec's example
  G.Arg.3 and the conformance pack's `width_spec` say so
  (`tests/fx/builtins/print_width_text_utf8_pass`).
- **ANN-001 for a `@pure` function calling a non-pure one has a hint**:
  "remove @pure from 'f', or make the call where effects are allowed."

## 2026-12-02-10

pscal-core pin on `1.02-dev`; not a release.

- **How programs run changes: `round_to` keeps an exact value.**
  `round_to(7000000000000.0, 2)` was `7000000000000.01` and
  `round_to(1.0, 15)` `1.000000000000001`: the tolerance that lets a decimal
  half stored just below .5 round up grew with the scaled value until it
  reached the half. Decimal halves such as `round_to(2.675, 2)` still round
  away from zero (`tests/fx/builtins/round_to_exact_pass`).
- **Stops that printed a bare engine line are coded.** `round`, `trunc`,
  `floor` and `ceil` of a Real with no Int value are
  `[AETH-RUNTIME-INT-RANGE]`, as `int` was; `ln` of zero or a negative is
  `[AETH-RUNTIME-LN-DOMAIN]`; `factorial`/`fibonacci` of a negative
  `[AETH-RUNTIME-ARG-NEGATIVE]`; `random(n)` with `n <= 0`
  `[AETH-RUNTIME-RANDOM-BOUND]`; `[v; n]`, `repeat`, `replace` and `join`
  past their limits `[AETH-RUNTIME-TOO-LARGE]`; an array index past 32 bits
  `[ARR-003]`. Each has a hint (`tests/fx/builtins/*_fail`).

## 2026-12-02-9

Front-end diagnostic on `1.02-dev`; not a release.

- **A colon return type names `->`.** `fn step(k: Int): Text {` was SYN-001
  "functions must declare an explicit return type". It is still SYN-001, now
  "a return type follows `->`, not `:`." with the hint "write
  `fn step(...) -> Text { ... }`." (`tests/fx/diag/fn_colon_return_type_fail`).

## 2026-12-02-8

Front-end fix on `1.02-dev`; not a release.

- **What compiles changes: a loop over a global declared below its function
  works.** `loop r in rs` in a function above `let rs: R[] = ...;` was TYPE-001
  "cannot infer the type of the collection": the parser read bodies before it
  met the global's declaration. Each column-0 `let NAME: Type` is recorded
  first, so the parser knows a typed global's type wherever it is read
  (`tests/fx/basic/global_below_fn_pass`).

## 2026-12-02-7

Front-end fix on `1.02-dev` (rea `63ed72e`); not a release.

- **What compiles changes: a function may read a field of a record global
  declared below it.** `fn get() -> Int { ret one.v; }` above `let one: R =
  ...;` was "[SCOPE-001] identifier 'v' not in scope", while an Int or array
  global declared below its readers already worked, as the guide says. rea
  checked the field name as a variable while the global's type was not known
  yet; the compiler resolves it, and an unknown field is still FIELD-002
  (`tests/fx/basic/global_below_fn_pass`).

## 2026-12-02-6

Engine fix and diagnostics on `1.02-dev` (pscal-core `3002b93`); not a release.

- **What programs see changes: a top-level array literal with non-constant
  elements works.** `let rs: R[] = [new R { v: 1 }];`, `let grid: Int[][] =
  [[1, 2], [3, 4]];` or `let calc: Int[] = [two(), 3];` at the top level was
  folded into a constant at compile time, with each such element VOID: `rs[0].v`
  stopped with the uncoded "VM Error: Cannot access field on a
  non-record/non-pointer type." and `grid[1][0]` with INDEX-NOT-ARRAY. Such a
  literal is built when the program starts, as a local one always was
  (`tests/fx/basic/global_array_literal_pass`). Pre-existing in 1.01.
- **A front-end error repeated exactly is printed once:** `helper(3) +
  helper(4)` in a `@pure` fn gave two identical ANN-001s for one line
  (`tests/fx/diag/pure_call_reported_once_fail`).

## 2026-12-02-5

Diagnostics on `1.02-dev` (rea `764dd56`); not a release. From the model
tester's twenty-second round (modules and `par` by shape, with no wrong value).

- **A module member that is not exported is SCOPE-001,** with its file, line
  and the module's exports in the hint. `ModA.nothere(1)` printed a bare
  "L3: 'nothere' is not exported from module 'ModA'.", `code: null` under
  `--diagnostics-json` (`tests/fx/imports/not_exported_fail`).
- **A `use` cycle reports only its IMP-001.** A qualified call into a module
  still loading drew a false, uncoded "is not exported" beside it
  (`tests/fx/imports/use_cycle_qualified_fail`).

## 2026-12-02-4

Front-end diagnostics on `1.02-dev`; not a release. From the model tester's
twenty-first round (files, checked parsing and records, all as documented).

- **`filesize` is a removed spelling:** it takes a file variable, which Aether
  has none of, so it compiled and always stopped with the uncoded "FileSize
  argument must be a file variable." It is SCOPE-001 with the hint
  `length(read_file(path))` (`tests/fx/diag/filesize_removed_fail`).
- **Another language's to-string calls get a hint:** `to_string`, `tostring`,
  `to_str`, `to_text`, `bool_to_text`, `bool_to_string`, `int_to_string` and
  `real_to_string` name `int_to_text`, `real_to_text` or joining with `+`; they
  were a bare SCOPE-001 (`tests/fx/names/to_string_guess_fail`).
- The full guide (`2026-12-02-2`) says that `parse_int` stops at `Int`'s limit
  past its range, where `try_parse_int` fails.

## 2026-12-02-3

Front-end diagnostics on `1.02-dev`; not a release. From the model tester's
nineteenth round, which confirmed 2026-12-02-1 in seven programs.

- **`length` of an Int is caught at compile time where it can be:** in a
  contract, `@post length(result) >= 0` on an `-> Int` fn is ANN-001 ("length
  counts an array, a Text or a map", hint: compare `result` itself); and
  `length` of an Int literal or arithmetic is TYPE-001. Both compiled and
  stopped at run time with `AETH-RUNTIME-LEN`
  (`tests/fx/diag/contract_length_of_int_fail`, `length_of_int_expr_fail`). A
  declared Int variable is still judged at run time, since handles lower to
  Int.

## 2026-12-02-2

Front-end diagnostics on `1.02-dev`; not a release.

- **NARROW-001 names what the program wrote, not a compiler temp.** A `ret` in a
  function with a `@post` is staged into a temp, and so is an array append, and
  the warning said "'__aether_post_0' is Int" or "'__aether_app_4_1' is Int". It
  says "the function's result" and "the array's new element"
  (`tests/fx/diag/narrow_temp_names_warn_pass`).

## 2026-12-02-1

Front-end type checks on `1.02-dev`; not a release. A second battery, one level
deeper (if-expressions in calls, returns, fields, assignments and tuples; arrays
and maps of mixed literals; loops over records).

- **An if-expression with a Real branch, stored in an Int, is NARROW-001:** an
  Int parameter, an `-> Int` return, an Int field, an Int variable or an Int
  tuple slot truncated `if c { 1 } else { 2.5 }` to 2 with no warning; they get
  the warning a Real literal gets (`tests/fx/diag/if_expr_real_into_int_warn_pass`).
- **`let a = t.0;` infers the slot's type,** the form the guide shows; it was
  "cannot infer the type of 'a'" (`tests/fx/diag/tuple_slot_let_pass`).

## 2026-12-01-11

Front-end type inference on `1.02-dev`; not a release. From a mixed-type
battery over inferred operands (thirty traps over fn results, map reads,
record fields, module exports and tuple slots; every Bool, Text and Int mix
was already rejected).

- **What programs see changes: an if-expression with an Int and a Real branch
  is a Real.** `let v = if c { 1 } else { 2.5 };` took the first branch's type,
  so when the Real branch ran, `v` was truncated to 2 with no warning. The two
  join to Real, as `1 + 2.5` does, so the Int branch now prints `1.0`
  (`tests/fx/diag/if_expr_int_real_pass`; `mixed_types_still_legal_pass`'s
  output changes from `1` to `1.0`).
- **A tuple slot's type comes from the tuple's signature.** `let v = tp.0 +
  tp.1;` (Int + Text) was typed Int and stopped in the backend with the uncoded
  "Cannot assign UNICODESTRING to integer"; it is TYPE-001 with the "Text + a
  number builds a Text" hint (`tests/fx/diag/tuple_slot_text_plus_fail`). A
  slice of a tuple slot, `t.0[0..2]`, now compiles and runs: it was a TYPE-001
  asking to bind the base first (`slice_untyped_base_fail` becomes
  `slice_tuple_item_base_pass`).

## 2026-12-01-10

Front-end diagnostics on `1.02-dev`; not a release.

- **`@pure` (or `@cost`) on the same line as its `fn` is one ANN-001,** "an
  annotation takes its whole line". The rest of the line was skipped, so the
  function was never declared and the `@pure` fell on the next `fn`: the tester
  got two "@pure does not take arguments", a duplicate-`@pure` error and
  "pure function 'main' contains an fx block", then SCOPE-001s for the lost
  functions (`tests/fx/diag/pure_same_line_fn_fail`). `@pre` and `@post` had
  this case already.

## 2026-12-01-9

Front-end diagnostics on `1.02-dev`; not a release.

- **CON-001 names the condition that failed,** as written:
  `prog.aether:3: [CON-001] Aether @pre failed in half: n >= 0`. It named only
  the function. Two `@pre` lines are one guard and show as
  `(n >= 0) && (n < 100)`; a method's `self.bal` and a tuple `@post`'s
  `result.0` show as written, and text that would carry a compiler name is
  left out (`tests/fx/diag/contract_condition_method_fail`,
  `contract_condition_two_pre_fail`; the manual's CON-001 block, and
  `tests/run.sh`'s two checks, which anchored the line's end).

## 2026-12-01-8

Diagnostics on `1.02-dev` (rea `1ba90b3`); not a release. From the model
tester's eighteenth round.

- **One "not in scope" per name and line.** A qualified call on an unknown
  name (`Nowhere.f(1)`) and `i = i + 1` with no `i` printed the same SCOPE-001
  twice for one line, two records under `--diagnostics-json`
  (`tests/fx/diag/unknown_qualifier_once_fail`; `tests/run.sh`'s line-mapping
  check counts two TOON records, not three).
- **A `mod` written in the program's own file, then called by name,** gets a
  hint: a module lives in a file of its own, `tup_mod.aether`, brought in with
  `use "tup_mod";` (`tests/fx/imports/mod_in_entry_file_fail`).

## 2026-12-01-7

Diagnostics on `1.02-dev` (pscal-core `34252f8`); not a release. From the model
tester's seventeenth round.

- **A failed array-slice bound or contract stops with a run-time error,** so it
  names its file and line and has a hint:
  `prog.aether:3: [CON-001] Aether @pre failed in half`, then "hint: a call passed
  half an argument its @pre rejects: ...", then `[Error Location]`. Under
  `--diagnostics-json` the record had `"line":0` and `"hint":null`. The guards
  called `writeln(stderr, ...)` and `halt(1)`; they call the engine's new
  `aether_guard_stop` now. The slice messages end at the bound
  (`slice end 99 is past the array's length 3.`), with the rule in the hint
  line. Exit status 1, as before (`tests/fx/diag/json_slice_halt_fail`,
  `json_contract_halt_fail`; the manual's CON-001 block shows the new output).
- **What compiles changes: a module's export named like a builtin up to case
  can be called.** `export fn Sqrt` or `export fn Double`, called after `use`,
  was SCOPE-001 ("builtins are lowercase: did you mean `sqrt`?"): D70's case
  check ran before the modules loaded. In a file with a `use` it now waits for
  them, and a capitalised builtin that no module exports is still SCOPE-001,
  once, with the case hint (`tests/fx/imports/export_named_like_builtin_case_pass`,
  `builtin_case_with_use_fail`).

## 2026-12-01-6

Engine and front-end diagnostics on `1.02-dev` (pscal-core `35a68c8`); not a
release. From the model tester's rounds.

- **What programs see changes:**
  - **`builtins_json()` lists each name once.** Seven names (`trim`,
    `random`, `randomize`, `mkdir`, `rmdir`, `builtins_json`, `builtin_info`)
    were listed twice, the second time as a `core` entry with no signature:
    465 entries for 458 names (`tests/fx/builtins/builtins_json_unique_pass`).
  - **A task argument of the wrong type is TYPE-001:**
    `task_spawn("sleep", "s", "60")` compiled, and the task failed on its
    worker. `sleep` takes an Int and `dns_lookup` a Text
    (`tests/fx/builtins/task_arg_type_fail`).
- **Coded where the stop had no code:** `length` of a value that is not a
  Text, an array or a map (a TOON handle returned by a call) is
  `AETH-RUNTIME-LEN`, naming `length` and `toon_len`, where it was "len expects
  a string or array argument." (`tests/fx/diag/len_toon_from_call_fail`,
  `tests/fx/builtins/runtime_engine_name_fail`); a freed MStream used again is
  `AETH-RUNTIME-MSTREAM-FREED` in `mstream_length`, `mstream_text`,
  `mstream_save` and the other verbs, where it was told it was not an MStream
  (`tests/fx/builtins/mstream_freed_fail`, `mstream_text_freed_fail`).
- **Task and HTTP wording:** the TASK-TARGET and FUNC-001 messages say that a
  task runs `sleep` or `dns_lookup` and point HTTP at `http_request_async` and
  `http_await`; they promised the `http_*` builtins, which `task_spawn` cannot
  pass five arguments to. The registry's `task_stats`, `task_stats_json` and
  `http_try_await` descriptions say what they return.
- The full guide (`2026-12-01-4`) and the manual follow: a writable loop
  counter, LOOP-001 reading names, arrays of records sharing their records,
  `chr` of a surrogate, `clamp` with reversed bounds, a parameter named
  `result`, `task_stats` and `http_try_await`, and the narrowed task targets.

## 2026-12-01-5

Front-end diagnostics on `1.02-dev`; not a release. Every program that compiled
still compiles; each case below failed before, with a message about the wrong
thing.

- **A call that returns nothing, printed, used as an operand, an index or a
  condition, or bound by an inferred `let`, is TYPE-001:**
  `println(write_file(p, s))` stopped in the backend with "Built-in procedure
  'aether_write_file' cannot be used as a function in an expression", with no
  code and the front end's wrapper name, and `let ok = write_file(...)` was
  asked for a type with `let ok: Real` as the example. Both now say that
  `write_file` returns nothing and to call it as a statement. A fn declared
  `-> Void` is the same (`tests/fx/diag/void_call_value_fail`,
  `void_call_infer_fail`).
- **`x.0` on a value that is not a tuple is TUP-001,** naming its type and,
  for an array, a Text or a map, the bracket form. It drew "identifier 'item0'
  not in scope". A tuple from another module (TUP-001 on its declaration) no
  longer adds that SCOPE-001 for each slot read
  (`tests/fx/diag/tuple_slot_not_tuple_fail`, `imports/tuple_across_use_fail`).
- **A contract after the signature** (`fn half(n: Int) -> Int @pre n > 0 {`,
  or on a line between the signature and `{`) says that a contract goes on its
  own line above `fn half`. It was told to "join clauses with &&" or that it
  "must annotate the next function declaration"
  (`tests/fx/diag/contract_after_signature_fail`,
  `contract_between_signature_fail`).
- **`new Map[Text, Int]()`** says that a map starts from a literal, `{}`,
  instead of offering `[v; n]` (`tests/fx/map/new_map_fail`).
- **NAME-001 lists up to ten names declared twice,** the first three with
  their hint and the rest one line each, then a line saying that more follow.
  Only the first three were reported (`tests/fx/names/duplicate_names_many_fail`).

## 2026-12-01-4

Diagnostics fix on `1.02-dev` (rea `7af3d0a`); not a release. From the model
tester's runs under `--diagnostics-json`.

- **Under `--diagnostics-json` and `--diagnostics-toon`, a run that halts
  reports what it wrote.** Array-slice bounds and `@pre`/`@post` guards stop
  with a write to stderr and `halt(1)`, and the captured text was dropped at
  exit: the run exited 1 with an empty stderr. It is now an `ARR-003` or
  `CON-001` record (`tests/fx/diag/json_slice_halt_fail`,
  `json_contract_halt_fail`).
- **A run that ends normally reports what it wrote to stderr,** such as a
  task whose builtin failed on its worker: `AETH-RUNTIME-TASK-FAILED` with its
  hint, where there was nothing (`tests/fx/builtins/json_task_failed_pass`).
- The guards' records have line 0, as their plain message has no
  `file:line`.

## 2026-12-01-3

Engine fixes on `1.02-dev` (pscal-core `core-2`); not a release. The model
tester's run-time findings (`docs/ideas_and_todo.md`, the first, fifth, sixth
and ninth to sixteenth rounds).

- **What programs see changes:**
  - **`task_wait` returns 1 for a task whose builtin failed.** The join took
    the stored status to free the worker and threw it away, so `task_wait`
    returned 0 ("success") for `task_spawn("sleep", "s", "abc")`, while
    `task_status` read false. Both the builtin and the VM's own wait use the
    status now.
  - **A second `task_result` read before `task_wait` is
    `[AETH-RUNTIME-TASK-NO-RESULT]`.** It handed back `nil` with no code. The
    message no longer blames `consume = true`: a result is read once.
  - **`mstream_text` of a stream holding a NUL byte stops,**
    `[AETH-RUNTIME-MSTREAM-NUL]`, naming the byte's offset. It returned the
    text before the NUL and said nothing.
- **Coded, with a hint, where the stop had no code** (`"code": null` under
  `--diagnostics-json`): `AETH-RUNTIME-TASK-HANDLE`, `AETH-RUNTIME-TASK-FAILED`
  (a task's builtin failing on its worker, with no "Offset: 0, Line: 0"),
  `AETH-RUNTIME-SOCKET-FAMILY`, `AETH-RUNTIME-SQLITE-HANDLE` (a closed or unknown
  database or statement, `sqlite_errmsg` and `sqlite_close` twice included),
  `AETH-RUNTIME-SQLITE-COLUMN`, `AETH-RUNTIME-SQLITE-BIND`, `AETH-RUNTIME-FILE`, `AETH-RUNTIME-STACK-OVERFLOW`
  (naming the 131,072-call limit), `AETH-RUNTIME-TEXT-CHAR`,
  `AETH-RUNTIME-SQRT-NEGATIVE`, `AETH-RUNTIME-EMPTY`, `AETH-RUNTIME-ORD`,
  `AETH-RUNTIME-INT-RANGE` for `int()`, and `AETH-RUNTIME-MAP-KEY`. A Text index
  out of range is `[ARR-003]`, like an array, without the engine's
  `UnicodeString`.
- A negative array index gets its own ARR-003 hint, not "past the end".
- A name two imported modules both export, used bare, is NAME-001: rea's
  "ambiguous reference to 'shared'." had no code (`tests/fx/imports/ambiguous_export_fail`).
- Two modules each exporting the same `const` name, used qualified, no longer
  print the backend's "L2: Compiler warning: Constant 'shared' redefined.".
- `docs/aether_manual.md` shows the coded missing-key message. The fixtures
  are nineteen new ones under `tests/fx/builtins`, `diag` and `imports`
  (`task_wait_failed_pass`, `task_result_read_twice_fail`,
  `task_handle_invalid_fail`, `mstream_text_nul_fail`, `sqlite_bind_range_fail`,
  `socket_family_fail`, `read_file_missing_fail`, `text_index_oob_fail`,
  `text_char_assign_fail`, `sqrt_negative_fail`, `min_of_empty_fail`,
  `ord_multi_fail`, `array_negative_index_fail`, `stack_overflow_fail`,
  `int_cast_range_fail`, `two_modules_same_const_pass`, `sqlite_closed_handle_fail`,
  `sqlite_column_range_fail`, `ambiguous_export_fail`), and
  `task_result_taken_twice_fail` and `runtime_abs_path_tests_dir_fail` expect
  the new messages.

## 2026-12-01-2

Front-end fixes on `1.02-dev`; not a release. More of the model tester's
findings (`docs/ideas_and_todo.md`, the eighth to thirteenth rounds and the
ones after them).

- **Now compile, where they failed before:**
  - **An import's export named like a builtin, with its own arguments.**
    `export fn clamp(x: Int)` called as `clamp(5)` was judged against the
    builtin `clamp(x, lo, hi)`: "[BUILT-002] 'clamp' takes 3 arguments". Modules
    load after the arity check, so in a program that imports, the check now
    waits for them and skips a name a module declares.
  - **An exported tuple-return function inside `mod`.** The pre-pass that
    registers tuple signatures read only lines starting `fn `, so `export fn
    pairOf(...) -> (Int, Int)` failed at its `ret (a, b)` with SYN-001 and took
    the module down.
- **Now rejected, by D72, where they compiled and then stopped:** the
  run-together task and thread spellings (`taskspawn`, `threadpoolsubmit`,
  `threadgetresult` and eight more). `taskspawn` stopped with the engine's
  uncoded "TaskSpawn requires a procedure pointer or closure."; each now gets
  its snake_case name (`write task_spawn(...)`). The full guide's generated
  appendix drops them from its name-only list (stamp `2026-12-01-2`).
  `tests/thread_raw_fx_fail` expects the D72 message.
- **Diagnostics, with no change to what compiles:**
  - `fx main() -> Void {` is FX-001 "a function is declared with `fn`", as
    `fx fn` was; it was "[SYN-001] missing operator or `=` between `)` and `->`".
  - `const TAGS: Text[] = [...]` and `const M: Map[...]` say that a const holds
    one Int, Real, Text or Bool, with `let` as the fix; it was "const
    declaration requires '= value'".
  - A field read straight off `new T()`, a call or a method call is FIELD-002
    with a bind-first hint; it was the backend's uncoded "Unknown field", or a
    false SCOPE-001.
  - `LinkStore::add(...)` is SYN-001 naming the dot form and the bare call; it
    was "missing operator", or inside println a print-width error.
  - A pure fn calling a nested fn that shadows a top-level `@pure` fn of the
    same name: ANN-001 now says which `helper` it means.
  - A tuple from another module is TUP-001 "a tuple does not cross `use`",
    not TYPE-002 "unknown type '(Int, Int)'".
- The fixtures are `tests/fx/imports/export_named_like_builtin_pass`,
  `tuple_across_use_fail` and `double_colon_fail`, and `tests/fx/diag/`
  `fx_name_decl_fail`, `const_collection_fail`, `field_off_call_fail` and
  `task_runtogether_fail`, and `tests/fx/names/nested_shadow_pure_fail`.

## 2026-12-01-1

Type-checker fixes on `1.02-dev`; not a release. Each closed a hole through
which a wrong value passed in silence, found by a model tester's adversarial
rounds (`docs/ideas_and_todo.md`, the fourteenth round and the one after it).

- **Now `[TYPE-001]`, so programs that compiled before fail to compile.** None
  of them could run correctly both ways.
  - **An if-expression whose branches have different types** (`if c { 1 } else
    { "a" }`). It compiled, and stopped with the uncoded "Type mismatch: Cannot
    assign STRING to integer." only when the other branch ran. Int with Real,
    Text with a character and nil with a record still agree.
  - **A comparison across Text, Bool and numbers** (`"1" == 1`, `s < 3`,
    `1 < true`). The Text forms stopped at run time with the engine's
    "Operands not comparable ... UNICODESTRING ... INT64", and Bool against a
    number was silently false or true. Int with Real still compares as numbers.
  - **Bool where a number is needed, and a number or Text where a Bool is**
    (`true + true` printed 2; `x && y` on two Ints, `0 || 3` and `!2` were
    true, true and false). `if 1 { }` was already TYPE-001; `+` with a Text side
    still joins text.
  - **A provably Real value stored into a `Map[Text, Int]`** (`{"b": 2.9}`,
    `m["c"] = 7.9`). The map kept the Real, so it held a Real under an Int
    type, and adding two of its values was Real arithmetic.
- **Now warned, NARROW-001, with no change to what compiles or runs:** a
  provably Real value passed to an Int parameter, returned from an Int
  function, given to an Int field (an initializer, a default or an
  assignment), an Int array element or an Int tuple slot. Each truncated in
  silence, while `let n: Int = 3.7;` warned. The test is the `let` rule's, so
  Int / Int stays quiet here too.
- A mismatched tuple slot's TYPE-001 says "this tuple slot is", not "the
  assignment target is".
- **`==` on two records with equal fields is true after a method call**
  (pscal-core `8535e55`, the pin moves from `27e9a8e`). A fresh record's field
  names are filled in only when a method first runs, and the equality walk
  read the named hidden `__vtable` as a data field, so `a == b` turned false
  once any method, even a read-only one, had run on one side; the same on
  1.0. Programs that compared such records now print `true` where they
  printed `false`. Fixture `tests/fx/basic/record_eq_after_method_pass`.
- The fixtures are `tests/fx/diag/if_expr_branch_types_fail`,
  `compare_text_int_fail`, `compare_bool_int_fail`, `bool_operands_fail`,
  `map_real_into_int_fail`, `narrow_sinks_pass` and
  `mixed_types_still_legal_pass`; `real_arg_to_int_out_of_range_fail` gains
  NARROW-001.

## 2026-11-30-1

A bug fix on `1.02-dev`; not a release.

- **`println` and `print` of a whole record or tuple is `[TYPE-001]`,** like
  an array since D14. They printed the VM's pointer dump, such as
  `POINTER(@0x... -> RECORD{?: POINTER(@0x0 -> NIL_TARGET); x: 3; ?: 0})`,
  and exited 0. The address changed from run to run, and fields could print
  without their names.
  - The hint for a record is to print its fields (`println(p.x, " ", p.y)`).
    For a tuple, it is to print its elements (`println(t.0, " ", t.1)`) or to
    destructure it first.
  - A program that printed a whole record or tuple now fails to compile.
    Its output could not have been relied on.
  - The fixtures are `tests/fx/diag/println_record_fail`,
    `println_tuple_fail` and `println_record_fields_pass`.
  - Found by a model tester through `try_sqlite_exec`, whose `(Int, Bool)`
    result it printed whole: `docs/ideas_and_todo.md`, "The same tester's
    second round".
- **Diagnostics, with no change to what compiles: a guessed name now points
  at the function that exists.**
  - A shorter guess at a function the program declares or imports, ending
    where a word of the real name ends, gets a hint. `label(70)` with
    `labelScore` exported by `score_utils` is still SCOPE-001, now with
    "did you mean 'labelScore(...)'? Module 'score_utils' exports
    `fn labelScore`." Up to three fits are listed.
  - When the guess is itself a builtin, as `clamp(141)` is for an exported
    `clampScore`, its BUILT-002 arity error gets the same hint, prefixed
    "'clamp' is a builtin;".
  - The close-spelling hint (`lenght` for `length`) skipped every name with
    a capital letter, a rule meant for the engine's spellings of builtins.
    It now applies only to builtins, so `clampScor` points at `clampScore`.
    It also searches the imported functions.
  - The shorter-guess hint never offers a module's private functions, since
    the entry file cannot call them.
  - The fixtures are `tests/fx/imports/guess_*_fail` and
    `tests/fx/names/guess_local_*_fail`.
  - Found by the same tester: `docs/ideas_and_todo.md`, "The same tester's
    third round".

## 2026-11-29-1

A bug fix on `1.02-dev`; not a release.

- **A comment or a Text literal that mentions `fn NAME` no longer hides the
  builtin `NAME`.** The pre-pass that collects the program's own functions
  read `// see fn has_toon` or `"fn has_toon ..."` as a declaration. The
  builtin then went unaliased, so with that comment above it `if has_toon()`
  was `[SCOPE-001] identifier 'has_toon' not in scope`.
  - The pre-pass now skips `//` and `/* */` comments, and Text literals with
    their escapes, so such a program compiles and behaves as it does without
    the comment or the literal.
  - The fixtures are `tests/fx/names/fn_named_in_comment_pass` and
    `fn_named_in_text_pass`.
  - Found by an outside review: `docs/ideas_and_todo.md`, "The code pass of
    the same review".

## 2026-11-28-1

**Release `1.01`** (D75, D97): declared by the owner on 2026-11-28 (the
roadmap's Q6 and Q7, adopted by D97) and tagged `1.01`; `--version` prints
`Aether Compiler Version: 2026-11-28-1 (1.01)`. It carries languages
`2026-11-18-1`, `2026-11-24-1`, `2026-11-24-2` and the change below: all of
`main` on that date (Q6(a)). Under D75 as amended by Q7, D90, D92, D93, D94
and D95 turn silently wrong 1.0 behaviours into coded errors or right values.
D91 and D96 are freeze breaks the owner accepted on 2026-11-24: they stop
programs that ran correctly under 1.0, and no archived or replay program uses
either form. KPI S has no board on 1.0 or later, so this release waives the
board and reads S by paired replay: of 274 archived first attempts and 43
repairs, 0 move into silent_wrong on the release binary, and 0 regressions are
unwaived (its `bench/results/instrument_log.csv` row is logged right after the
tag). Known at the tag: `length` applied directly to a `ToonNode` that the
program's own function returns, or read from an array element or a record
field, stops at run time uncoded (held in a typed local it is TOON-001);
conformance expects two failures (W5-13 width spec, W5-08 empty-array
equality). The card is within its 2,000-token ceiling (1,996 under Qwen3.5
since stamp 2026-11-19-1). The next dev label is `1.02-dev`.

- **`has_builtin` answers for a core builtin under any category again,** as at
  `1.0` and as the full guide says ("a core builtin matches on the function
  name whatever category you pass"). pscal-core `d64986c` (2026-11-11), which
  hid the shell's `"shell"` category from every language front end in the iOS
  app, made `has_builtin("shell", f)` false for every `f` on every build:
  `has_builtin("shell", "socket_create")` answered `false`, so a call guarded
  by it was skipped. A hidden category now hides only its own extended
  functions (pscal-core `27e9a8e`). `tests/fx/sandbox/has_builtin_category_core_pass`
  prints what the `1.0` release binary prints. No archived or replay program
  calls `has_builtin`. Found while gating `1.01`, by running the `1.0` binary
  beside `main` after the roadmap's pin sort marked `d64986c` Aether-visible.

## 2026-11-24-2

From the review of 2026-11-24: seven behaviours that were silently wrong
under `1.0` (D90 to D96, each with its decision row), faster Text, and
diagnostics that named the wrong thing. Not a release; the dev label stays
`1.01-dev`.

**Under the D75 exception (a silently wrong program may become a coded
error).** The owner accepted all seven on 2026-11-24. None of the 6,716
distinct model-written programs archived under `bench/results`, and none of
the 218 replay programs, uses any of these forms; the evidence and its
commands are in `results/decisions/silent_wrong_2026-11-24.md`.

- **The TOON-001 and MS-001 handle checks read every statement, not every
  line** (D90). They saw a `let` only where it began a line, so a second
  statement on a line, or a function written on one line, was never checked:
  `let d = toon_parse(s); fx { println(toon_get_int(d, "a")); }` on one line
  printed 0, and `let a: Int = 1; let s: Int = mstream_new();` gave the
  engine's uncoded type mismatch. A `ToonDoc` passed to one of the program's
  own functions that declares a `ToonNode` parameter is TOON-001 as well; it
  compiled on any layout and the getters returned their fallbacks.
- **A name that an imported module exports as a `const` is NAME-001** (D91),
  for a top-level `const` or `let`, a local and a parameter, as the guides
  already said. The check read the module by the name in `use "m_util";`,
  which has no extension, found no file, and so knew no imported const: a
  program `const Limit` beside a module's exported `Limit` compiled with an
  uncoded "redefined" warning and printed the module's value.
- **`\xNN` and an octal escape name a code point** (D92), as `chr` does
  (D85): `"\xe9"` is `"\u00e9"`. At 0x80 and above each was one raw byte,
  which printed as another character, did not equal `chr(233)`, and stopped
  the program when a Text holding it was indexed.
- **A JSON integer from 2^63 to 2^64-1 is a real** (D93, pscal-core). It read
  as a negative `Int` (`10000000000000000000` as `-8446744073709551616`,
  `toon_type` `"int"`). `toon_get_real` gives its value, `toon_type` is
  `"real"`, and the `Int` getters fall back as they do for any non-integer.
- **A `Real` with no `Int` value stops the program when stored in an `Int`**
  (D94, pscal-core): `[AETH-RUNTIME-INT-RANGE]`, for a binding, an
  assignment, an argument or a result. `let a: Int = 1e19;` stored
  9223372036854775807 with an uncoded range warning and went on; `int(1e19)`
  already stopped.
- **A negative Text slice bound is ARR-003** (D95, pscal-core). `s[-3..]` and
  `s[..-1]` gave `""` with no message. The hint names
  `s[length(s) - n..]`. An end before the start still gives `""`, and a bound
  past the end is still cut.
- **A wrong argument count on a math builtin is BUILT-002 at compile time**
  (D96): `round`, `abs`, `sqrt`, `sqr`, `floor`, `ceil`, `trunc`, `sin`,
  `cos`, `tan`, `exp`, `ln`, `log10` (one argument) and `pow` (two).
  `round(1.567, 2)` compiled, ran when the line was never reached, and
  otherwise stopped with the engine's uncoded message. A program's own
  function of one of these names is judged by its own declaration.

**No valid program changes** in the rest:

- **Reading a Text by character is about 25 times faster.** `t[i]`, a slice,
  `loop c in t` and `length(t)` each decoded the whole Text on every use, one
  call per byte. A run of ASCII is now skipped eight bytes at a time, and an
  all-ASCII Text is indexed directly (pscal-core). Counting one letter in a
  131,072-character Text took 19 s and takes 0.75 s; a Text that is not all
  ASCII gives the same characters as before (`tests/fx/builtins/text_scan_large_pass`).
  Each of these is still proportional to the Text's length, so a scan is
  still quadratic: an `Int[]` of the same size takes 0.02 s.
- **An index into an empty array is ARR-003.** `let xs: Int[] = []; xs[0]`, a
  write to it, and an element of an empty row stopped with the uncoded
  `VM Error: Array element index out of bounds.` (pscal-core).
- **Other languages' literals get a hint.** `True`, `False`, `None`, `null`
  and `NULL` are SCOPE-001 with a hint naming `true`, `false` or `nil`.
  `let ok = True;` was TYPE-001 with a hint to write `let ok: Real`, and
  `loop i in range(0, 3)` was TYPE-001 asking for a typed `let`; it is
  SCOPE-001 naming `loop i in 0..n`.
- **Messages that named the wrong thing:**
  - PAR-001 for an array shared by two branches called it a record and said
    the threads write it. It says array, and its hint names the copy that is
    accepted, `let ys: Int[] = xs[0..];`.
  - The ANN-001 hint for an `@post` on an array result named the lowered
    temporary (`length(__aether_post_0) > 0`); it says `length(result) > 0`.
  - A Real slice bound (`s[..n / 2]`) was reported as "`copy()` needs an
    Int"; it says a slice bound.
  - `join` of an `Int[]` suggested `formatfloat`, which does not exist; it
    says `format_float` (pscal-core).

## 2026-11-24-1

Three engine changes that came in with the pscal-core pins between 2026-11-19
and 2026-11-21 (`912a9d1`, `4f99309`, `d51e663`) and had no entry until the
review of 2026-11-24. Not a release; the dev label stays `1.01-dev`.

- **`pollkeyany()` runs on every build.** It is a function with the `io`
  effect class everywhere, so it needs `fx` and `--deny io` refuses it. On the
  standard build it reads the terminal; on an SDL build it also reads the
  window's keys. Under `2026-11-18-1` the standard build compiled a call and
  stopped at run time with `Undefined global variable 'pollkeyany'`, and the
  line in that entry saying it is not callable there described that build. No
  program that ran under `1.0` changes.
- **A by-value read is a real copy while VM threads run** (pscal-core). A
  read that only shared a static array, record, set or string with its
  variable made the next writer swap in a clone, and a thread that still held
  an address into the old storage then lost its write or wrote into freed
  memory. This ended a threaded SDL program on iOS. Aether's `par` already
  rejects two branches sharing a record or array (PAR-001), and no Aether
  program's output changes; a `par` program that scans a large `Text` runs in
  the same time as before (19.5 s and 20.5 s on one 131,072-character scan).
- **SDL: a printable key is given once.** A key could arrive as its keycode
  and again as its text, and keys typed at one program were still queued for
  the next one run in the same process. SDL builds only.

## 2026-11-18-1

From the review of 2026-11-16, which ran the `1.0` release binary beside `main`.
Not a release; the dev label stays `1.01-dev`.

- **An interrupted program exits 130** (D89). Under `1.0` a program stopped by
  Ctrl-C (SIGINT) exited 0 from a running loop, as if it had finished, and 1
  from a blocked `read_line`. Both now exit 130, the shell convention for a
  SIGINT death, with nothing printed. The change came in with the pscal-core
  pins after the `1.0` tag and had no entry until this one. No program's
  output changes: of 1,441 programs in the tree, 1,432 print the same under
  both binaries and the other 9 differ only by `randomize()` or `par` order.
  No fixture pins it, since a fixture cannot send a signal; the review's
  check sent SIGINT to a looping program and to one blocked in `read_line`.
- **`pollkeyany` has the `io` effect class again** on an SDL build, as at
  `1.0`: it had become pure, so `--deny io` let it through (pscal-core). It is
  not callable on the standard build.
- **`extbuiltinfunctioncount("user")` is 10**, was 9: the engine registers one
  more function in that category.
- `--help` lists `--version`, `--deny`, `--fx-record` and `--fx-replay` (rea).
- A double free on a second compile on one thread, from tokens the
  by-reference shims built, is fixed (front end). A one-shot `aether` run
  never reached it.

## 2026-10-30-1

**Release `1.0`** (D75): declared by the owner and tagged `1.0`; `--version`
prints `Aether Compiler Version: 2026-10-30-1 (1.0)`. From this tag the
compatibility freeze is strict: a program that is valid under 1.0 keeps
compiling and printing the same output. Additions, better diagnostics,
performance work and bug fixes may still come, and a silently wrong 1.0
behaviour may become a coded error only with its own decision row. On top of
`1.0-beta17` it carries languages `2026-10-28-1`, `2026-10-28-2`,
`2026-10-28-3` and the change below, all from the reviews of `1.0-beta17` and
`1.0-beta18dev`. Among them:
- a `length` crossing on a handle parameter is TOON-001 at compile time, and a
  module that does not compile names its own file;
- a negative shift is `[AETH-RUNTIME-SHIFT-NEGATIVE]`;
- a task target that cannot run is FUNC-001, and `task_status` says it reads
  once;
- a bare `[]` takes its slot's element type, and array `+` inside another
  expression is TYPE-001;
- `--diagnostics-json` keeps a compiled program's warnings.

Known at the tag and documented: `length` of a `ToonNode` returned by your own
function, read from an array element or from a record field stops at run time
uncoded; conformance expects two failures (W5-13 width spec, W5-08 empty-array
equality); the card measures 2,126 tokens under Qwen3.5 against its 2,000
ceiling (1,984 under o200k). The next dev label is `1.01-dev`.

From the second review of `1.0-beta18dev`, which first shipped as a dev build
(`1.0-beta18dev`).

- **`--diagnostics-json` keeps the warnings of a program that compiles.** rea
  captured everything the compile printed and turned it into records only when
  the compile failed. A program that compiled with `NARROW-001`, `PARAM-001` or
  `IMP-001` therefore showed no warning at all under `--diagnostics-json` or
  `--diagnostics-toon`: no record and no text. A JSON consumer never saw one.
  The warnings are now `"severity":"warning"` records: an array of their own
  once the program has run (with `--no-run`, once it has compiled). If the run
  stops with an error, they follow that error in its array, so the first record
  is still the error. They print from an atexit handler when `halt` ends the
  program from inside the run. A program with no warnings still prints nothing
  on stderr, and a compile failure's records are unchanged (rea).
- **Guides.** The full guide's Diagnostics section says a program that compiles
  prints its warnings as records (full `2026-10-30-1`). The manual's "Diagnostics
  for tools" shows a warning record and says `column` is always `null`: a
  diagnostic names a line.

Fixtures `diag/json_warning_compiled_pass`, `diag/json_warning_runtime_fail`,
`diag/json_warning_halt_pass`. `tests/run.sh` had pinned the old empty output for
a missing import under `--diagnostics-json` and `--diagnostics-toon`; it now
requires the IMP-001 warning record.

## 2026-10-28-3

From the first review of `1.0-beta18dev`. Not a release; the dev label stays
`1.0-beta18dev`.

- **A bare `[]` takes the element type of where it goes.** Passed as an
  argument or returned with `ret []`, it was built with no element type, and
  every later append rebuilt each slot through the engine's internal
  `Warning: makeValueForType called with unhandled type 0 (UNKNOWN_VAR_TYPE)`,
  once per slot: 8-queens written as a free function that starts from `[]`
  printed 103,776 of them, and the run hit the output limit. The compiler gives
  the literal the parameter's or the return type's element type, as a `let`
  already did, and growing an array no place could type (an empty row of a
  nested literal, an `if` branch) no longer prints it (pscal-core).
- **Array `+` inside another expression is TYPE-001.** `+` between arrays
  builds a new array only as the whole value of a `let`, an assignment or a
  `ret`, where the compiler turns it into append steps. As an argument
  (`solve(cols + [c], n)`, `length(xs + ys)`), in an `if` branch, a comparison
  or a record field it compiled and stopped at run time with "Operands must be
  numbers for arithmetic operation '+' ... Got ARRAY and ARRAY". It is TYPE-001
  saying to bind it first. Only programs that stopped that way stop compiling.
- **Guides.** The full guide's LEN-001 rule names the run-time cases (your own
  function's result, an array element, a record field) instead of "anywhere
  but a variable or parameter" (a builtin's result is TOON-001 at compile
  time), its array rules say where `+` builds an array, and the task-target
  sentence says "any other target held in a variable" (full `2026-10-28-3`,
  37,546 → 37,683 o200k); the manual matches.

Fixtures `lower/empty_literal_typed_pass`, `diag/array_plus_expr_fail`.

## 2026-10-28-2

From the second review of `1.0-beta17`. Not a release; the dev label stays
`1.0-beta18dev`.

- **A task target that cannot run is FUNC-001.** `task_spawn` and
  `task_queue` run `sleep`, `dns_lookup` or an `http_*` builtin by name. A
  literal target naming any other builtin (`"read_file"`), the program's own
  function, or no builtin compiled and stopped at run time with an uncoded
  engine line (`Builtin 'aether_read_file' is not approved for threaded
  execution.`, `ThreadSpawnBuiltin received an unknown builtin identifier.`).
  It is FUNC-001 when the program compiles, naming what a task can run, or
  `par` for your own function. A target held in a variable stops at run time
  with `[AETH-RUNTIME-TASK-TARGET]` (pscal-core). A program that never
  reaches such a call stops compiling; no tree or archived program does.
- **`task_status` reads once, and says so.** Reading it takes the status. The
  listing called its second parameter `consume: Bool = false`, which read as
  "false keeps the status", but it is the engine's `drop_result` (also
  discard the task's result); a second read stopped with
  `[AETH-RUNTIME-TASK-NO-STATUS]` blaming `task_wait`. The parameter is listed
  as `drop_result`, and the error says an earlier `task_status`, `task_wait`
  or `task_result(t, true)` took the status. Behaviour is unchanged.
- **One error for an effect in a `@pure` function.** An `fx` block in one drew
  ANN-001 for the block and again for each effectful call in it; it is one
  ANN-001 at the block that names the first call ("contains an fx block
  calling effectful builtin 'println'"). A bare `println` drew FX-001 and
  ANN-001, where adding `fx` only moves the error; it is the ANN-001 alone.
- **Guides.** The full guide's concurrency section names the task builtins and
  the two codes, and shows `task_status(handle, drop_result = false)` (full
  `2026-10-28-2`, 37,445 → 37,546 o200k); the manual matches.

Fixtures `builtins/task_target_fail`, `task_target_dynamic_fail`,
`task_status_twice_fail`, `diag/pure_effect_once_fail`;
`builtins/task_status_after_wait_fail` and `diag/try_io_pure_fail` check the
new text and code set.

## 2026-10-28-1

From the first review of `1.0-beta17`. Not a release; the dev label stays
`1.0-beta18dev`.

- **A handle parameter is a handle to the LEN-001 check.** `len(node)` or
  `length(doc)` on a `ToonNode`, `ToonDoc` or `MStream` *parameter* compiled
  and stopped at run time with the uncoded `len expects a string or array
  argument.`; on a `let` of that type it has been TOON-001 since 2026-10-24-2.
  It is TOON-001 (MS-001 for an MStream) now. A program that never reaches
  such a call stops compiling; no tree or archived program changes verdict
  (7,456 compiled with both binaries).
- **Module errors name the module (rea).** A syntax error in a `use`d module
  was printed under the importing file's name at the module's line
  (`main.aether:5`, in a four-line file), and IMP-001 then said the module was
  "not found". The error names the module's file, IMP-001 says it was found
  but did not compile, and the SCOPE-001 hint for its names says the same. A
  module file with no `mod Name { ... }` block and a module that uses itself
  printed the engine's uncoded messages with no line; both are IMP-001 at the
  module's file. A stray `export` outside `mod` hints the block.
- **A negative shift is `[AETH-RUNTIME-SHIFT-NEGATIVE]`** (pscal-core), with a
  hint; it was the one arithmetic run-time error with no code.
- **Smaller.** The D88 TYPE-001 for an Int with a Bool names the Int operand
  as written (`7 != 0`) instead of `flags` and `mask`. `length(toon_root(doc))`
  names `length`, not `string_len`.
- **Guides.** All three said a `length`/`toon_len` crossing compiles and stops
  at run time; on a variable or parameter it is TOON-001, and the full guide
  names what still reaches run time. The `[PREC-001]` rule says the program
  does not compile, and the bitwise row names the new shift code (full, medium
  and small `2026-10-28-1`; medium 13,444 → 13,441 o200k).

Fixtures `diag/len_handle_param_fail`, `diag/length_toon_call_fail`,
`imports/use_broken_module_fail`, `use_unwrapped_module_fail`,
`use_plain_module_fail`, `use_self_module_fail`; `diag/shift_negative_fail`
and `diag/mixed_bitwise_fail` check the new text.

## 2026-10-27-3

**Release `1.0-beta17`** (D75): the seventeenth 1.0 beta and the third release
candidate, tagged `1.0-beta17`; `--version` prints `Aether Compiler Version:
2026-10-27-3 (1.0-beta17)`. The first review of `1.0-beta16` found a type rule
the compiler did not enforce, and closing it is a break, so the two review
rounds start again on this code; the owner tags `1.0` from it once both find
nothing that needs a break. On top of `1.0-beta16` it carries the change below.
The next dev label is `1.0-beta18dev`.

From the 1.0-beta16 review.

- **An Int combined with a Bool by `&`, `|` or `^` is an error (D88).** The
  guides said the bitwise operators take `Int`s, but the compiler had no type
  for the mix and let a Bool binding read the Int as a Bool: `let b: Bool =
  6 & 3 != 0` is `6 & (3 != 0)` = `6 & 1` = 0, so it printed false with only a
  PREC-001 warning, and `let b: Bool = 7 & (3 != 0)` printed true while
  `let b: Bool = 6 & 4` was TYPE-001.
  - `flags & mask != 0`, with an `Int` on the left and a comparison on the
    right, is the PREC-001 **error** (it was a warning), hinting
    `(a & b) != c`.
  - Any other mix (`7 & (3 != 0)`, `n | ok`, a call's Int result) is TYPE-001.
  - Two `Int`s (bitwise) and two `Bool`s (eager) are unchanged.
  - **Breaks:** a program with the old PREC-001 warning stops compiling,
    `if n & 1 == 1` included, which gave the right answer by accident. None
    of 5,954 distinct archived model-written programs contains one. In the
    tree, one corpus candidate did, silently: `47_baconian_cipher` wrote
    `if (idx >> bit) & 1 != 0`; it now reads `((idx >> bit) & 1) != 0`, with
    the same output.
- **A TOON handle into a scalar is TOON-001.** `let s: Text =
  toon_parse_string(...)` was TYPE-001 with "Convert it explicitly
  (int_to_text, parse_int, int, ...)". It now names the handle and the way in:
  `toon_root(doc)`, then `toon_get_text(root, "key")`.
- **Guides.** The full guide's `[IMP-001]` rule said a missing `use` target "is
  not reported by itself"; it has warned since D82. `task_result` shows its
  `consume` parameter, as the appendix does. An inferred `let` of `min`/`max`
  needs agreeing arguments (`let m: Real = min(5, 9.1)`). All three guides
  drop "warning" from PREC-001 (full `2026-10-27-2`, medium `2026-10-27-2`,
  small `2026-10-27-1`; medium 13,475 → 13,444 o200k).

`tests/bitwise_precedence_warn_pass` and its `run.sh` block become fixtures
`diag/prec_bitwise_fail` and `diag/prec_bitwise_ok_pass`;
`diag/prec_bool_binding_warn_pass` becomes `diag/prec_bool_binding_fail`. New:
`diag/mixed_bitwise_fail`, `diag/toon_doc_into_text_fail`; spec
`G.BitAndExpr.3` and `.4`. The manual's warning example is NARROW-001 now.

## 2026-10-27-2

**Release `1.0-beta16`** (D75): the sixteenth 1.0 beta and the second release
candidate, tagged `1.0-beta16`; `--version` prints `Aether Compiler Version:
2026-10-27-2 (1.0-beta16)`. The first review of `1.0-beta15` found a
silent-wrong answer, so the two review rounds start again on this code, and the
owner tags `1.0` from it once both find nothing that needs a break. On top of
`1.0-beta15` it carries the change below. The next dev label is `1.0-beta17dev`.

From the 1.0-beta15 review.

- **`min`, `max` and `clamp` take numbers (D87).** A `Text`, array, record or
  map argument is TYPE-001, naming the type: "min() compares numbers (Int, Real
  or Bool), and this value is Text: compare Text with `<`". An array given to
  `min` or `max` points at `min_of(xs)` / `max_of(xs)`. The engine read any
  non-number as 0, so `let c: Real = min("apple", "pear")` printed `0.0` and
  exited 0, `clamp` on Text gave 0, and `let c: Text = min(...)` drew an uncoded
  "Cannot assign REAL to string" that blamed the declaration. 1.0-beta14 did
  the same. An inferred `let c = min("a", "b")` now gets the same error instead
  of "cannot infer ... `let c: Real`". `Int`, `Real` and `Bool` are unchanged.
- **`%` on two Reals is one error.** `x % y` with both operands Real was
  reported once per operand. It is reported once, and a Real that is not a `/`
  quotient is told to convert with `trunc(x)` or `round(x)`; `a div b` is still
  the hint for `n / 10 % 10`. The same wording applies to an index, a range
  bound and a shift.
- **PREC-001 says what the mistake does.** Its hint said `flags & mask != 0`
  "compiles and prints a number". Bound to a `Bool` or tested by an `if`, the
  Int is read as true when it is not 0, so it printed `true`. The hint now says
  both, and so do the full and medium guides (stamps `2026-10-27-1`).

Fixtures `diag/minmax_text_fail`, `minmax_text_binding_fail`,
`minmax_infer_text_fail`, `minmax_array_fail`, `clamp_text_fail`,
`real_mod_vars_fail` and `prec_bool_binding_warn_pass`; spec `S.minmax.3`.

## 2026-10-27-1

**Release `1.0-beta15`** (D75): the fifteenth 1.0 beta and the release
candidate, tagged `1.0-beta15`; `--version` prints `Aether Compiler Version:
2026-10-27-1 (1.0-beta15)`. The owner tags `1.0` from this code once two review
rounds find nothing that needs a break. On top of `1.0-beta14` it carries
2026-10-26-2 and the change below:
- `min` and `max` infer from two arguments of one scalar type;
- `fx fn` is FX-001;
- `@cost(...)` and an unknown annotation warn ANN-001 instead of being dropped
  without a word;
- the small guide drops the host sections no small-board task uses
  (2026-10-26-3).

The next dev label is `1.0-beta16dev`.

Annotations that do nothing now say so. Before the freeze, the plan was to
make them errors; they compiled before 1.0, so they warn instead (D75).

- **`@cost(...)` warns ANN-001.** The form is `@cost 100 steps`, with a space.
  `@cost("O(n)")` was read as nothing at all: no diagnostic, no effect. It now
  draws a warning naming the form and the units, and the program still
  compiles. `@cost (...)`, with the space, was already an error.
- **An unknown annotation warns ANN-001.** `@inline` or `@test` above a
  function was dropped without a word. It now draws "unknown annotation
  `@inline` is ignored", naming the four annotations.
- **Neither line splits an annotation run.** `@pure` above `@cost("O(1)")` or
  `@inline` above a `fn` used to report "@pure must annotate the next function
  declaration"; the `@pure` now reaches its function.

`@pure()` was already read as `@pure` and checked; the spec and the
architecture doc said it was ignored, and now say otherwise.

Fixtures `diag/cost_paren_warn_pass` (the backlog probe `cost_free_text`,
moved) and `diag/annot_unknown_warn_pass`; spec `G.Annotation.4`.

## 2026-10-26-2

From the 1.0-beta14 review. More `let` bindings infer, and one misleading
diagnostic is replaced.

- **`min` and `max` infer from same-typed arguments.** `let lo = min(3, 9)`
  was TYPE-001: generic builtins needed a type. Two `Int` arguments now give
  `Int`, and two `Real` arguments give `Real`, which is what the engine returns.
  Mixed arguments still need the type written, and the hint names `Real`.
  `abs` and `max_of` still need a type.
- **`fx fn` is FX-001.** `fx fn main()` reads `fx` as a function modifier.
  A bare `fx` parsed as an empty statement, so at the top level the file drew
  ENTRY-001 ("this file also has top-level statements"), and inside a body
  nothing was said. Both are now FX-001: "`fx` opens a block, it does not mark
  a function", with a hint showing `fx { ... }` inside the body. A file with no
  `main` whose functions were written `fx fn` used to compile and now does not.
  No archived model program writes `fx fn`.

Fixtures `basic/infer_min_max_pass`, `diag/infer_min_max_mixed_hint_fail`,
`entry/fx_fn_modifier_fail`, `diag/fx_fn_nested_fail`; spec `G.FxBlock.4`,
`S.minmax.1`, `S.minmax.2`.

## 2026-10-26-1

**Release `1.0-beta14`** (D75): the fourteenth 1.0 beta, tagged `1.0-beta14`;
`--version` prints `Aether Compiler Version: 2026-10-26-1 (1.0-beta14)`. On
top of `1.0-beta13` it carries the change below:
- an inferred `let` takes any builtin's documented return type, so
  `let s = format_float(x, 2)` and `let n = parse_int(t)` compile;
- a wrong argument count to a builtin the arity table did not list is
  `BUILT-002` at compile time (`task_stats_json(h)`);
- `task_stats()` is documented as untyped, with a hint when it is bound;
- run-time errors name the Aether builtin (`sqlite_open`, `ai_chat`, `len`),
  not the engine's;
- the guide says SQLite handles count from 0.

The next dev label is `1.0-beta15dev`.

From the 1.0-beta13 review. An inferred `let` accepts more programs, and a
wrong argument count to more builtins is caught when the program compiles.

- **Inference follows documented return types.** The inference policy promises
  a type for "calls to functions with known declared return types", but
  `let x = f(...)` inferred only when `f` was in a hand-kept table:
  `format_float`, `parse_int` and `task_spawn` were TYPE-001 while `upper` and
  `clock_ms` inferred. A builtin missing from the table now takes the return
  type its builtins_json signature documents, when that type is a scalar, a
  TOON or stream handle, or an array of those (all overloads agreeing). The
  core builtins the engine lists without a signature join the table with the
  guide's types: the parsers, `round`/`trunc`/`floor`/`ceil`, `ord`, `chr`,
  the casts, and the Real-valued math. Generic builtins (`abs`, `min`,
  `max_of`) still need a type.
- **Arity from documented signatures.** A builtin that the compile-time arity
  table does not list is checked against its builtins_json signature (a
  default makes a parameter optional, `...` zero or more). This applies when
  the call is written with the Aether name and the prepass has not already
  judged it. `task_stats_json(h)` and `task_stats(1)` were run-time errors
  naming `ThreadStatsJson` and `ThreadStats`; they are now `BUILT-002`. No
  program in the tree changes.
- **`task_stats`.** Its documented `-> Array` read as a type, and
  `let a: Array` is TYPE-002. Now:
  - the signature is `task_stats() -> untyped array` (pscal-core);
  - the task list says the result cannot be bound;
  - `let a = task_stats();` gets a hint naming `len(task_stats())` and
    `task_stats_json()`.
- **Engine names at run time.** A run-time error an engine builtin raises
  under its own name now names the Aether builtin: `sqlite_open failed (14):
  ...` for `SqliteOpen`, and `len expects a string or array argument.` for
  `Length` (pscal-core).
- **SQLite handles.** The guide and `builtin_info` said nothing, or "-1 on
  failure", about `sqlite_open`'s result. Handles count from 0, so the first
  open returns 0, a valid handle. A failed open stops the program.

Fixtures `basic/infer_builtin_returns_pass`, `diag/builtin_arity_listed_fail`,
`diag/task_stats_bind_fail`, `builtins/runtime_engine_name_fail`. Full guide
`2026-10-26-1`, with the appendix regenerated.

## 2026-10-24-2

**Release `1.0-beta13`** (D75): the thirteenth 1.0 beta, tagged `1.0-beta13`;
`--version` prints `Aether Compiler Version: 2026-10-24-2 (1.0-beta13)`. On
top of `1.0-beta12` it carries only diagnostics, all from that beta's review:
- `use` inside a function or a block says it belongs at the top level of the
  file, where 1.0-beta11 had read it as a missing operator;
- `len` on a TOON handle, and a TOON reader handed an array, a Text or a map,
  are compile-time `TOON-001` naming the Aether call to use (they stopped at
  run time naming `Length` or `YyjsonGetLength`);
- a name not in scope gets more "did you mean" hints: case- and
  underscore-insensitive table lookups, `strlen`, and a conservative
  close-spelling pass that prefers the program's own names;
- the `ENTRY-001` hint says top-level `let` and `const` declarations are fine
  beside `main`;
- `chr` out of range is `AETH-RUNTIME-CHR-RANGE`, naming the value.

The language version is unchanged. The next dev label is `1.0-beta14dev`.

**Release `1.0-beta12`** (D75): the twelfth 1.0 beta, tagged `1.0-beta12`;
`--version` prints `Aether Compiler Version: 2026-10-24-2 (1.0-beta12)`. On
top of `1.0-beta11` it carries D86, below: a `loop x in xs` body may not change
`xs` (`LOOP-001`), with the worklist and snapshot rewrites in its hint. It also
carries a messages-only fix: a bare field name in a method (`ret v + 1;` for
`self.v`) is `SCOPE-001` naming `self.v`. It used to crash at run time with
"Cannot access field on a non-record/non-pointer type", or fail with an
uncoded "Undefined variable". The next dev label is `1.0-beta13dev`.

**A `loop x in xs` body may not change `xs`** (D86, `LOOP-001`). A variable, a
field or an index path was walked in place: the loop re-read its length and
element on every pass. So in the body:
- an append (`xs = xs + [x]`) kept the loop going for ever;
- a shrink stopped it early;
- a write ahead (`xs[2] = 99`) was seen;
- a new array (`xs = [7, 8, 9, 10]`) switched the walk to it mid-loop, printing
  `1 8 9 10`;
- `r = 1` in `loop x in rows[r]` switched rows.

Python gives the same text two meanings, and Swift and Go see none of it. Each
of these is now `[LOOP-001] Aether loop error: `loop x in xs` walks `xs`, and
its body changes it here: a loop may not change the collection it walks.`, on
the line of the write. It covers:
- an assignment or append rooted at the collection, or at a path above or
  below it (`o` or `o.items[i]` for `loop x in o.items`);
- an assignment to a variable in its index;
- a call to a nested function that writes it.

The hint gives both rewrites: a worklist walks by index (`let i: Int = 0; loop
i < len(xs) { ... }`), and a copy walks the old contents (`let snapshot: Int[] =
xs; loop x in snapshot { ... }`). A map's keys and an expression collection are
already copied, so their bodies may write. A method that changes the walked field
through its record is not detected. No program in the tree, and none of the 882
collection loops the census found in 4,236 programs, writes its collection.

Fixtures `diag/loop_writes_collection_fail`, `diag/loop_writes_index_fail`,
`diag/loop_nested_fn_writes_fail` and `lower/loop_collection_rewrites_pass`. The
spec gains the rule and D.foreach.1 and drops "`loop x in xs` reads `xs` as the
loop runs". The full guide is `2026-10-24-2` (the loop paragraph, LOOP-001 in
the code list and Repair rules), and the manual's loops section and code table
follow. Medium and small do not list LOOP-001 yet; that waits for a measured
guide pass.

Gate on the scoring Mac: paired replay identical to base (44 waived, 0
unwaived), check-gates 7/7, ctest 40/40. Diagnostics census
`tests/diag_census/2026-10-24-2` against `2026-10-24-1b`: every rate unchanged.

## 2026-10-24-1

**Release `1.0-beta11`** (D75): the eleventh 1.0 beta, tagged `1.0-beta11`;
`--version` prints `Aether Compiler Version: 2026-10-24-1 (1.0-beta11)`. On
top of `1.0-beta10` it carries the four silent-wrong fixes below, each a beta
break: a range loop evaluates its bounds once (D83), `result` is an ordinary
name outside `@post` (D84), `chr(n)` is the Unicode code point `n` (D85), and
two expressions on one line, or a statement that only computes a value, are
SYN-001 (D39 (a)). The next dev label is `1.0-beta12dev`.

Four silent-wrong fixes, each a D75 beta break: before them each program below
compiled, ran with exit 0 and printed a wrong answer. From the 1.0 readiness
review's backlog probes (`tests/backlog/`), which now move to `tests/fx/` as
regression fixtures.

- **A range loop evaluates its bounds once** (D83, W4-33). `loop i in 0..n`
  re-read `n` before every pass, so `loop i in 0..n { n = n - 1; }` ran 5
  times instead of 10, and `loop i in 0..len(xs)` over a growing `xs` ran
  over the new elements. A non-literal upper bound is now read once, after the
  low bound and before the step, as Python's `range(n)` does, and a slice or
  record literal in it is built once, ahead of the loop (the 2026-10-15-1 rule
  that rebuilt it before every test is gone with the re-read). `loop x in xs`
  is unchanged. Fixtures `lower/range_bound_once_pass` and the range line of
  `lower/slice_in_condition_pass` (now `5 5 step 4`).
- **`result` is an ordinary name** (D84, W4-43). pscal-core gave every
  value-returning Aether function Pascal's implicit `result` local, and the
  `@post` lowering staged its value there. A global named `result` read as
  `nil` inside any value-returning function, an assignment to it was lost, and
  a parameter named `result` read as `nil`. A `@post` `ret` now stages its
  value in its own temp, and the clause's `result` is renamed to it; the
  engine's local and scope rule are Pascal-only. Fixtures
  `names/result_global_pass`, `names/result_param_pass`.
- **`chr(n)` is the Unicode code point `n`** (D85, W5-18). `chr(128..255)`
  made a byte that printed through CP437: `chr(233)` was `Θ`, did not equal
  `"é"`, and `ord(chr(233))` stopped with an uncoded error. It is now `é`,
  like every code above 255 already was. Fixture `builtins/chr_unicode_pass`.
- **Two expressions on one line are SYN-001** (D39 (a), W4-03). `let t: Int =
  a b;` parsed as `let t = a;` and a discarded `b;`, so a deleted operator
  went unnoticed. The D39 census arm `tail=reject` is now the language:
  - a token that starts another expression on the same line, with no `;`
    before it, is `[SYN-001] missing operator or `=` between `a` and `b`?`;
  - a statement that only computes a value (`b;`, `x + 1;`) is `[SYN-001]
    this expression has no effect.`, or in a non-Void function
    `[FLOW-001] value computed and discarded; Aether has no implicit return.`
  The old rule stays as `AETHER_EXPERIMENT=tail=accept` for census work, and
  `tail=ret` (D39 (b)) is unchanged and not shipped. Neither check runs after an
  earlier error, whose recovery would otherwise add a second SYN-001. The
  2026-10-07 census found no program that compiles today rejected by it, and it
  turned a deleted binary operator or `=` from a wrong answer with exit 0 in 43%
  of mutants into a coded error. A line that starts with an operator still
  continues the line above (`let t: Int = a` then `+ b;`). Fixtures
  `diag/juxtaposed_expr_fail`, `diag/juxtaposed_calls_fail` (it quotes `println`,
  not the engine's `writeln`), `diag/discarded_value_fail`; tests/run.sh's
  missing-value-return check now expects the FLOW-001 "discarded" message.

The spec gains the rules and the examples G.Statement.3, G.Statement.4,
G.Statement.5, D.range.1, D.result.1 and D.chr.1, and its missing-`;` leniency
now says "only at the end of a line". The full guide is `2026-10-24-1`
(Statements, the range-loop paragraph, the contracts list); the manual's
loops, contracts, Text table and first-program notes say the same. The type
oracle walks a range loop's hidden counters as range-bound uses, so the D4
`div=ctx` arm still sees `0..a / b` as an Int demand. external: pscal-core
8d43311.

Gate on the scoring Mac: pin_gate PASS (corpus A/B 734 of 734 programs
unchanged), paired replay identical to base (44 waived, 0 unwaived),
check-gates 7/7, ctest 40/40. Diagnostics census `tests/diag_census/2026-10-24-1`
against `2026-10-22-2`: 58 more of the 1,500 deletion mutants stop with a coded
error instead of running, a hinted first error is up 17.8 points on the mutants
(15.8 overall), coded first error +1.3, `code: null` records -0.7.

## 2026-10-22-2

**Release `1.0-beta10`** (D75): the tenth 1.0 beta, tagged `1.0-beta10`;
`--version` prints `Aether Compiler Version: 2026-10-22-2 (1.0-beta10)`. On
top of `1.0-beta9` it carries diagnostics only: the task builtins' refusals
are coded, as `AETH-RUNTIME-TASK-RUNNING` (`task_status`/`task_result` on a
running task), `AETH-RUNTIME-TASK-NO-STATUS` and `AETH-RUNTIME-TASK-NO-RESULT`,
each with a hint and in Aether's words where they spoke of threads and "join".
`slice(...)` now gets the `s[a..b]` hint. The language version is unchanged.
The next dev label is `1.0-beta11dev`.

**Release `1.0-beta9`** (D75): the ninth 1.0 beta, tagged `1.0-beta9`;
`--version` prints `Aether Compiler Version: 2026-10-22-2 (1.0-beta9)`. On top
of `1.0-beta8` it carries D82, below: `use "name"` also finds `name.aether`, a
missing import is the warning IMP-001 by default, naming the files it looked
for, and a SCOPE-001 points back at it. Warnings in `--diagnostics-json` and
`--diagnostics-toon` keep their codes. The next dev label is `1.0-beta10dev`.

**`use` finds `name.aether`, and a missing import says so** (D82,
1.0-beta9dev). `use "score_utils"` found only a file named exactly
`score_utils`, with no extension. Name the module file `score_utils.aether` (the
name a person or a model gives it) and the import was missing, and a missing
import was ignored without a word unless `--verbose-compat` was given. Its
calls then failed with a bare `SCOPE-001 identifier ... not in scope`. Even the
guide's own module example failed that way. An agent testing 1.0-beta8 took an
import for working when the module had never been read.

Now:
- `use "name"` loads `name` if it exists, and otherwise `name.aether`;
- a `use` that finds neither is the warning `[IMP-001] module 'name' not
  found: looked for 'name' and 'name.aether' beside this file, in the working
  directory and on the import path`, by default;
- a `SCOPE-001` for a name, with no better hint, says that a missing import may
  be why.

A stray unused `use` still compiles, with the warning. In
`--diagnostics-json`/`--diagnostics-toon`, a warning printed before a compile
error is now a `severity: warning` record with its code (IMP-001, NARROW-001,
PARAM-001). It used to be an `error` record with `code: null`. rea; Aether
only, except the JSON severity fix, which reads any front end's `warning:`
lines. Fixtures `tests/fx/imports/` (the runner's new `.files` sidecar copies a
module beside the program). The full guide's Modules section, the small guide's
import line and the manual's chapter 16 say so. The repair drill
`repair_modimport_piano_file_extension` taught the old pitfall (`use
"piano_tuning"` failed beside `piano_tuning.aether`), which is now correct code,
so it becomes `repair_modimport_piano_misspelled`: a misspelled `use
"piano_tunning"`, fixed to the module's name.

## 2026-10-22-1

**Release `1.0-beta8`** (D75): the eighth 1.0 beta, tagged `1.0-beta8`;
`--version` prints `Aether Compiler Version: 2026-10-22-1 (1.0-beta8)`. On top
of `1.0-beta7` it carries D81, below: `task_result` on a task whose target
returns nothing is the coded `[AETH-RUNTIME-TASK-NO-RESULT]`, where it was an
uncoded type mismatch or a printed `<VOID_TYPE>`. The full guide (stamp
`2026-10-22-1`) also says that BUILT-001 is a rule name and that the compiler
reports an invented helper as SCOPE-001. The next dev label is `1.0-beta9dev`.

**`task_result` on a task with no result is a coded run-time error** (D81,
1.0-beta8dev; a silent-wrong fix under D75). `task_result` returns its target
builtin's own result, and a target that returns nothing (`sleep`) left a VOID
placeholder in the task's slot. Bound to a variable, it failed with the
uncoded `Type mismatch: Cannot assign VOID to string.` (`code: null` in
`--diagnostics-json`). Printed, it showed `<VOID_TYPE>` and the program carried
on. Both now stop with `[AETH-RUNTIME-TASK-NO-RESULT] task_result: this task's
target returns nothing, so there is no result to read.` and a hint to wait with
`task_wait(t)`. A target that returns a value (`dns_lookup`) is unchanged.
pscal-core; Aether only. Fixtures `tests/fx/builtins/task_result_no_result_*`.
The full guide's `task_result` bullet and the manual say so. The guide's rule
11 also says that BUILT-001 is a rule name: the compiler reports an invented
helper as `SCOPE-001`, with a hint naming the builtin when it knows one.

## 2026-10-21-10

**Release `1.0-beta7`** (D75): the seventh 1.0 beta, tagged `1.0-beta7`;
`--version` prints `Aether Compiler Version: 2026-10-21-10 (1.0-beta7)`. On
top of `1.0-beta6` it carries D80, below: under `--deny`, `has_builtin` and
`has_ai` answer false for a builtin the run refuses, so the documented guard
falls back instead of stopping. The full guide also says what shifts do at the
edge of `Int` (stamp `2026-10-21-8`) and how `has_builtin` meets `--deny`
(`2026-10-21-9`). The next dev label is `1.0-beta8dev`.

**`has_builtin` and `has_ai` answer for this run's `--deny`** (D80, 1.0-beta7dev).
The guides call `has_builtin` the answer to "can I call this?", and the
documented guard is `if has_builtin("network", "http_request") { ... }`. Under
`--deny`, the probe answered true for a builtin the policy refuses, so the guard
went in and the call stopped the program with `[AETH-RUNTIME-DENIED]`. An agent
running every program under its runner's `--deny net` found
`has_builtin("http", "http_session")` true and then the call refused. Both probes
now answer false for a builtin whose effect class the run denies (`net`: the
`http_*`, `socket_*` and `dns_lookup` families and `has_ai()`; `proc`: `task_*`;
`io`: printing, files and SQLite; `clock`; `random`). They answer as before with
no `--deny`. `halt` and `exit` are never refused, so they always answer true;
`par` is a statement, not a builtin. pscal-core; Aether only. Fixtures:
`tests/fx/sandbox/has_builtin_deny_*`. The full guide's probes bullet and the
manual's `--deny` section say so.

## 2026-10-21-9

**Release `1.0-beta6`** (D75): the sixth 1.0 beta, tagged `1.0-beta6`;
`--version` prints `Aether Compiler Version: 2026-10-21-9 (1.0-beta6)`. On top
of `1.0-beta5` it carries one diagnostic. A `--deny` refusal is coded
`[AETH-RUNTIME-DENIED]` and names the builtin as the program wrote it (`task_spawn`,
not the engine's `thread_spawn_named`) and the denied class in words ("using
tasks and threads", "network access"). A refused `proc` call gets a hint that
`par` runs your own functions in parallel. The old line gave internal names and
hex effect masks, and an agent read a sandbox refusal as a compiler bug. A
message only, so the language version is unchanged. The next dev label is
`1.0-beta7dev`.

**Release `1.0-beta5`** (D75): the fifth 1.0 beta, tagged `1.0-beta5`;
`--version` prints `Aether Compiler Version: 2026-10-21-9 (1.0-beta5)`. On top
of `1.0-beta4` it carries the run-time path fix below and the diagnostics that
an agent's review of 1.0-beta4 asked for. Those are messages only, so no
language version marks them:
- division and modulo by zero and integer overflow print
  `[AETH-RUNTIME-DIV-ZERO]` and `[AETH-RUNTIME-INT-OVERFLOW]` with a hint;
- a run-time error's hint is part of its `--diagnostics-json` record;
- array slices out of range get their own `ARR-003` messages;
- PAR-002's hint shows a `par` block.

The full guide (stamp `2026-10-21-7`) states the `Int` range, bitwise NOT and
how slice ends behave. The next dev label is `1.0-beta6dev`.

**Run-time error locations print the path as given** (1.0-beta5dev, a pscal-core
fix). A run-time error's `path:line:` prefix went through a helper that shortens
test paths for disassembly output, and it dropped every leading `/`:
`aether /tmp/p.aether` printed `tmp/p.aether:1: Runtime Error: Division by zero
(integer).` and `tmp/p.aether:1: write_file: cannot open ...`, a relative path
that does not exist, while the compile-time diagnostics on the same file kept the
`/`. A file under a directory named `Tests` lost even more
(`/x/Tests/sub/p.aether` printed `sub/p.aether`). The run-time prefix is now the
path exactly as `aether` was given it, the string compile-time diagnostics print;
a relative path prints as before, so the guides, the manual and every golden are
unchanged. The `raw` field of a run-time `--diagnostics-json` record carries the
same path (its `file` field already did). Engine change: pscal-core 853ad3d.
Fixtures: `tests/fx/diag/runtime_abs_path_fail` and
`runtime_abs_path_tests_dir_fail`, run by their absolute path through the
fixture runner's new `.abspath` sidecar. pin_gate: corpus A/B 745 programs, 734
compared, 734 same, 0 unexplained diffs (11 nondeterministic left out).

## 2026-10-21-8

**Release `1.0-beta4`** (D75): the fourth 1.0 beta, tagged `1.0-beta4`;
`--version` prints `Aether Compiler Version: 2026-10-21-8 (1.0-beta4)`. It is
the changes from 2026-10-21-3 to 2026-10-21-8 on top of `1.0-beta3`:
- `--deny proc` no longer stops a program from ending, so `fn main() -> Int`
  and failed contracts exit with their own status under the benchmark's and the
  MCP runner's sandbox;
- the builtin listing matches the compiler;
- PARAM-001 (D77);
- `\u`, `\U` and `\u{...}` Text escapes (D78, D79);
- `try_sqlite_exec` / `try_sqlite_prepare`;
- a hint for `mod(a, b)`, `div(a, b)` and `xor(a, b)`.

The next dev label is `1.0-beta5dev`.

**Checked SQL: `try_sqlite_exec` and `try_sqlite_prepare`** (1.0-beta4dev, a
D75 beta addition). `sqlite_exec` and `sqlite_prepare` stop the program on a
SQL error (a syntax error, a missing table, a constraint), and they still do:
code that does not check keeps failing loudly at the right line. The checked
forms report it instead, in the shape of `try_read_file`:
`let (rc, ok) = try_sqlite_exec(db, sql);` gives SQLite's result code (`1` an
error, `19` a constraint failure) and `rc == 0`;
`let (stmt, ok) = try_sqlite_prepare(db, sql);` gives a statement handle, or
`-1` with `ok` false. A database handle that is not open gives `(21, false)`
and `(-1, false)`. Neither stops the program, and `sqlite_errmsg(db)` then
reads SQLite's message. Both are effectful (FX-001 outside `fx`), declared
prelude fns over the Aether-private engine builtins `aether_try_sqlite_exec`
/ `aether_try_sqlite_prepare` (pscal-core); a build without SQLite leaves them
undeclared and names the missing support in the SCOPE-001 hint. Fixtures:
`builtins/sqlite_try_pass`, `diag/sqlite_exec_error_halts_fail`.

## 2026-10-21-7

**`\u{1F600}` Text escapes decode** (D79, 1.0-beta4dev; reverses D78's
`\u{...}` clause). Rust, JavaScript and Swift write a Unicode escape with
braces, and a model that writes `"\u{1F600}"` means the emoji, but the front end
kept it as written: `println("\u{1F600}")` printed the 9 characters
`\u{1F600}`, silently. Now `\u{` + hex digits + `}` writes that code point as
UTF-8 with any number of digits (`\u{e9}`, `\u{1F600}`, Swift's
`\u{0001F600}`), so the same program prints the emoji and its `length` is 1.
Braces hold a whole code point: a surrogate (`\u{D800}`; two braced halves do
not join) or a value past U+10FFFF (`\u{110000}`) is SYN-001 with a hint naming
`\u{1F600}` or the character itself, as D78 does for `\u` and `\U`. Braces with
no hex digits or no closing `}` (`\u{}`, `\u{name}`) stay an unknown escape kept
as written. Before the change no committed program, golden, seed pair or
archived benchmark attempt held a brace escape (census in
`results/decisions/d79_unicode_brace_escape_2026-10-21.md`), and the paired
replay report is identical to the D78 binary's, attempt for attempt. Fixtures:
`tests/fx/basic/text_unicode_brace_escape_pass` and
`tests/fx/diag/text_unicode_brace_escape_fail`; the surface registry pins it as
`unicode_brace_escape` (class 1). Spec §1.3 runs the decode (`L.lit.12`) and the
rejection (`L.lit.13`); the manual's Literals section shows `\u{1F600}`.

## 2026-10-21-6

**`\u` and `\U` Text escapes decode** (D78, 1.0-beta4dev). The spec and the full
guide list `\uNNNN` as an escape, but the front end kept it as written:
`println("caf\u00e9")` printed `caf\u00e9` and `length("caf\u00e9")` was 9.
Now `\u` with exactly 4 hex digits and `\U` with exactly 8 write that code point
as UTF-8, so the same program prints `café` and the length is 4. A UTF-16
surrogate pair, `\uD83D\uDE00` as JSON writes an emoji, joins into one
character. With fewer hex digits the escape is still unknown and kept as
written, so `"C:\users"` prints as before. An escape with all its digits that
names no character is SYN-001: a lone surrogate (`\uD800`) or a value past
U+10FFFF (`\U00110000`). The hint names the whole pair, the 8-digit code point
or the character itself. No committed program, golden, seed pair or archived
benchmark attempt holds such an escape (census in
`results/decisions/d78_unicode_escape_2026-10-21.md`), and the paired replay has
no unwaived regression. Fixtures: `tests/fx/basic/text_unicode_escape_pass` and
`tests/fx/diag/text_unicode_escape_fail`. Spec §1.3 lists every escape and runs
the decode (`L.lit.10`) and the rejection (`L.lit.11`). The manual's Literals
section shows `\u00e9` and `\U0001F600`.

## 2026-10-21-5

**PARAM-001: a scalar parameter used as a shared cursor** (D77, 1.0-beta4dev; a
warning, so every program compiles and runs as before, and stderr gains the
warning where it fires). A function that advances an `Int` or `Text` parameter
its caller expects to move compiles and prints wrong numbers: the parameter is
a copy. A recursive-descent parser that threads `pos: Int` through its levels
re-reads from the start at every level. The compiler now warns, once per callee
parameter, when the assigned, un-returned parameter shows one of three shapes:

- **dead**: a self-update (`pos = pos + 1`, `buf = buf + s`) that nothing reads
  again, reported at that update (in a module's own file for a module export);
- **thread**: a function advancing its own such parameter passes it to a callee
  that advances it too, then reads it in a condition or an index before writing
  it;
- **stuck**: the call is in a loop whose condition reads the argument, and the
  loop body never writes it.

The message names the parameter and the function and gives the fixes: return
the position with the result (`-> (Int, Int)`, `let (v, next) = f(s, pos);
pos = next;`), a nested fn that assigns the enclosing cursor (D64), or a record
field. A parameter used as the callee's own scratch counter (`gcd(a, b)`,
`siftDown(heap, i, n)`) stays silent, as do by-reference captures. Measured
before shipping: 0 of 6,393 known-correct programs that compile, 3 archived
silent-wrong attempts (`results/decisions/d77_param_cursor_2026-10-21.md`).
Fixtures `tests/fx/diag/param001_*`. The three guides list PARAM-001 in their
repair rules; full and medium say scalar parameters are copies in their arrays
section.

## 2026-10-21-4

**The builtin listing matches the compiler** (1.0-beta4dev): `builtins_json()`
and `builtin_info()` (and so the full guide's appendix) list what a program can
call, as it must be spelled. No program compiles differently; what these two
builtins return changes. Engine half in pscal-core (`registerBuiltinNameRejected`),
fixture `builtin_listing_compiler_pass`.

- **Added:** `int_to_text`, `task_cancel`, `task_pause`, `task_resume` and
  `task_set_name`, which the compiler always accepted, were absent from the
  listing; they have entries with signatures now.
- **Dropped:** the 162 engine names a call to which is SCOPE-001: the
  Pascal-era builtins (D55: `copy`, `pos`, `inttostr`, the File sequence), the
  run-together spellings D72 renamed (`fileexists`, `sqliteopen`,
  `httprequest`, `dnslookup`, `getcurrentdir`, ...), and the SDL placeholders
  of a build without SDL (`initgraph`). They were listed as `vm_builtin`, that
  is Aether-visible; `builtin_info` on one is now `null`, as for any unknown
  name. A camelCase engine name is listed in lower case (`apisend`), the
  spelling D70 accepts. `sleep`, `delay` and the other accepted names stay.
- **`task_result`** was documented `-> Int`. It returns the target builtin's
  own result, untyped (Text for `"dns_lookup"`); the listing says `T` and the
  signature names what it is.
- Tools: the appendix lists `length` again (`len` aliases it, and the
  generator dropped every alias target); `tools/aether_caps.py` detects curl by
  `http_request` as well as the engine spelling it no longer sees.

## 2026-10-21-3

**`--deny proc` no longer stops a program from ending** (1.0-beta4dev). The
sandbox classed `halt` and `exit` as process control, so under `--deny proc`
they raised "builtin 'halt' denied" and the program exited 1. Three
compiler-written exits go through `halt`, so this hit programs that never call
it: `fn main() -> Int` (its `ret n;` is the exit status), a failed `@pre` or
`@post` guard, and a slice-bounds guard. The benchmark harness and the MCP
runner run every program under `--deny net,proc`. A correct Int-main program
scored as a failure there. A broken contract's run ended on the sandbox's
message, not CON-001, so the repair feedback named the wrong problem (9 such
runs in the archived boards). An explicit `exit(n)` or `halt(n)` failed the
same way, which is why the bench's exit-status trap task had to take `proc`
back. Ending a program withholds nothing a program could not do by
returning, so `--deny` no longer gates `halt` and `exit` (pscal-core, every
front end). Spawning threads and tasks stays proc-class and denied.
`tests/fx/sandbox` checks Int main, `exit(n)`, a failed `@post` and, as the
control, a denied `task_spawn`. The umbrella's `Tests/vm_fx_policy` checks
Pascal's `halt` and `ThreadPoolSubmit`.

## 2026-10-21-2

**Release `1.0-beta3`** (D75): the third 1.0 beta, tagged `1.0-beta3`;
`--version` prints `Aether Compiler Version: 2026-10-21-2 (1.0-beta3)`. It is
the changes from 2026-10-20-13 to 2026-10-21-2 on top of `1.0-beta2`: the VM
audit's silent-wrong compiler fixes, `aether_version()`, out-of-range Int
literals, and the standard-library fixes below (with D76, `task_status ->
Bool`). The next dev label is `1.0-beta4dev`.

**Standard-library defects the stdlib training pack found** (1.0-beta3dev):
engine fixes in pscal-core and front-end fixes here, each with a fixture in
`tests/fx/`. Every one of the 84 `stdlib_*` seed pairs keeps its output.

- **Async HTTP** (engine). Progress read after `http_await` raced the
  worker's slot reset: with three requests in flight on one session,
  `http_get_async_total` read 0 while the progress read 7, or both read 0. A
  request's final counters now stay readable after it is awaited or
  cancelled, and a `file://` request reports the file's size as its total (it
  read 0). `http_is_done` on a cancelled request is `true` from the cancel on;
  by Int id it read `false` forever once the slot was released. Every builtin
  that takes a session now holds that session's lock: since pscal-core d65d981
  async workers no longer write the session, which fixed the 1.0-beta2 crash
  (SIGTRAP in `httpAsyncFinish`, 4 in 400 runs here), and the lock covers what
  is left, an await or a request on another thread
  (`http_async_progress_pass`).
- **Builtin names given at run time take the Aether spellings.**
  `has_builtin("core", "file_exists")`, `("sqlite", "sqlite_open")`,
  `("core", "println")` and the other documented names answered `false`
  while the engine spellings D72 removed answered `true`; `task_spawn` and
  `task_queue` stopped with "unknown builtin identifier" on `"dns_lookup"` or
  `"sleep"`. The engine spellings still work (`builtin_names_runtime_pass`).
- **`task_status` returns `Bool`** (D76): `let ok: Bool = task_status(h);`
  compiles, and an `Int` binding is TYPE-001 with a hint naming the Bool. It
  was typed `Int` although the engine returned a Bool.
- **`ai_chat`'s third parameter is a system prompt**, as documented: it is sent
  as a system message ahead of `messages`. It was spliced into the request as
  JSON fields, so a prompt made the request invalid JSON. Text that is JSON
  object fields (`"temperature": 0`) is still merged, so every request that
  worked before is sent unchanged (`ai_chat_system_prompt_pass`).
- `socket_create` of a type other than 0 (TCP) or 1 (UDP) is `-1`; it made a
  TCP socket. Unseeded `random` gives the same numbers on every platform: the
  engine used libc `rand_r`, so glibc hosts drew differently from macOS; the
  macOS sequence is kept (`runtime_edges_pass`).
- Diagnostics: `elif` is SYN-001 once (it was reported again by each
  enclosing block, three times inside a loop in `fx`), and `loop b in [0, 255]`
  names the typed binding to write (`let items: Int[] = [...];`) instead of
  "cannot infer the type of the collection".
- Docs: the full guide corrects `http_request`'s transport-error value and
  lists the error classes and 5xx behaviour, `builtins_json()`'s shape (an
  array of objects), `mkdir` of an existing directory (`0`), SQL errors in
  `sqlite_exec`/`sqlite_prepare` (they stop the program; `sqlite_errmsg`
  serves a failed `sqlite_step`; turning them into return codes would break
  the beta freeze and is left to an owner decision) and a missing `toon_key`
  (a missing node, not a null one).

## 2026-10-21-1

**Two defects found during the 2026-10-20 VM-audit compiler fixes** (1.0-beta3dev),
both bugs under the beta freeze.

- **An Int literal that does not fit 64 bits is SYN-001** (spec §1.3, `L.lit.7`
  to `L.lit.9`). It used to clamp with no word: `18446744073709551615` and
  `9223372036854775808` both printed 9223372036854775807, a whole-number
  literal past that bound in a `Real` binding became 9.223372036854776e+18, and
  a hex literal with more than 16 significant digits read as all ones (-1). The
  message gives the bound, and for a decimal literal the hint names the Real
  spelling (`9223372036854775808.0`). `-9223372036854775808`, the smallest Int,
  now reads as itself; it used to give -9223372036854775807. A hex literal of up to
  16 digits keeps its 64-bit pattern (`0xffffffffffffffff` is -1), and leading
  zeros do not count. Pascal's qword literals are unchanged (pscal-core), and so
  is Rea.
- **An inferred `let` over `+` now follows the typed pass.** The parser's
  inference typed `+` from the operands' parse-time types, which are unknown for a
  name, a field or a call, so with no literal in the expression it fell back to
  Int:
  - `let x = a + b;` with two Text bindings, and `p.first + p.last`, `s + f()`,
    `s[0] + s[1]`, failed in the backend with the uncoded "Type mismatch: Cannot
    assign UNICODESTRING to integer". These now infer Text (S.textplus.5).
  - `s + t + s` was reported as Text plus a number. It now infers Text.
  - `let x = s[0] + 1;` failed with that same uncoded line, while `s[0] + 2`
    printed "a2". `s[i]` is a one-character Text, so this is the inferred
    Text-plus-number form: TYPE-001 like `let x = "a" + 1;` (S.textplus.4, D7
    still open). The hint names `ord(s[i]) + 1` for the character code and
    `let x: Text` for the join. A Text field plus a number (`it.name + 1`) gets
    the same TYPE-001.
  - **Silent-wrong:** a Real field was not named either, so `let v = n + p.r;`
    was typed Int and truncated (5.5 printed 5, `p.r - n` printed 0 for -0.5).
    It is now Real, as it already was with a Real local.

  `-`, `*`, `div` and `mod` with a Text operand now reach the typed pass's
  TYPE-001 ("`-` needs numbers ...", naming `ord` and `parse_int`) instead of
  "cannot infer". An inferred `let c = s[0];` or `let x = o.f;` is unchanged.

Fixtures: `basic/int_literal_edges_pass`, `diag/int_literal_out_of_range_fail`,
`diag/int_literal_hex_out_of_range_fail`, `diag/int_literal_for_real_fail`,
`basic/infer_let_text_join_pass`, `basic/infer_real_field_mix_pass`,
`diag/infer_let_text_index_plus_int_fail`, `diag/infer_let_text_field_plus_int_fail`.

## 2026-10-20-14

**`aether_version()`** (D75, a 1.0-beta addition; release label still
`1.0-beta3dev`). A program can now ask which compiler runs it:
`aether_version()` returns the text `aether --version` prints after
"Version:", the language version and then the release label, e.g.
`"2026-10-20-14 (1.0-beta3)"` (a PBuild umbrella build adds its `+commit`).
It is pure and fixed for a given compiler, so the front end turns the call into
a string literal; a user's own `fn aether_version` still wins, and an argument
is BUILT-002. It is in the builtin listing (pscal-core), so `builtin_info` and
the full guide's appendix document it. An agent had looked for a version in
vain: no builtin, no environment variable, and the guide's stamp
(`2026-10-20-10`) is the guide's own revision, not the compiler's.
`tests/fx/builtins/aether_version_pass` and a `tests/run.sh` check against
`--version`; the full guide's probes list it (guide stamp `2026-10-20-11`).

The engine pin also fixes a crash: an async HTTP request's worker thread wrote
the session's last headers and error, so a cancelled request that finished
after `http_close` freed them twice (`http_loopback_pass` aborted in 4 of 180
runs at 12 in parallel). The awaiting thread now applies them in `http_await` and
`http_try_await`, and what those calls leave on the session is unchanged.

## 2026-10-20-13

**Silent-wrong fixes from the 2026-10-20 VM audit's compiler list** (1.0-beta3dev).
Each compiled a program that then ran the wrong way.

Fixed:
- **A function declared twice, or twice up to case, is NAME-001** (D70; W4-23,
  whose backlog probe is now `tests/fx/names/duplicate_fn_fail`). The engine
  keeps one routine per name, ignoring case, so the later body replaced the
  earlier one for every call: `fn foo` beside `fn Foo` printed `2 2`, and a
  helper written twice ran its second body. Two methods of one type are
  checked the same way; a function and a method, or methods of different
  types, may share a name, and a function and a value still may (D17).
- **Arithmetic other than `+` on Text is TYPE-001.** `-`, `*`, `/`, `div`,
  `%`, `shl`, `shr` and unary minus took a Text operand: `s[0] - 1` was 96 for
  "abc" (the character code), `-s[0]` was -97, and `t - 1` on a whole Text
  stopped only at run time ("Operands must be numbers"). The message names
  `ord(c)` and `parse_int(t)`, the forms the guides teach; `+` still joins
  Text. `"abc" << 1` is now this TYPE-001 at compile time instead of the VM's
  uncoded shift error (`tests/run.sh` updated).
- **A print width or precision above 255** (`println(x:300)`) used its low
  byte (width 44): pscal-core's wide FORMAT_VALUE16.
- Engine (pscal-core, no Aether program reaches it today, since nested
  functions are lifted and nothing captures): a closure kept past its
  defining routine, or a thread running a nested routine past its spawner's
  return, no longer reads and writes the dead frame's stack slots.

## 2026-10-20-12

**Release `1.0-beta2`** (D75): the second 1.0 beta, tagged `1.0-beta2`;
`--version` prints `Aether Compiler Version: 2026-10-20-12 (1.0-beta2)`. It is
the builtin-surface work below on top of `1.0-beta1`. The next dev label is
`1.0-beta3dev`.

**The whole builtin surface is checked, and what the check found is fixed**
(1.0-beta2 work; the release label is `1.0-beta2dev`). Of the 60 builtins D72
renamed, 45 were called by no test or example, so nothing showed that a
documented name reached a working engine function. `tools/check_builtin_surface.py`
(ctest `aether_builtin_surface`) now generates its programs from the tables:
every documented signature in the builtin listing, each overload with and
without its defaults, must compile with its documented arity, argument types and
return type (185 shapes); every other name the appendix lists must resolve
(197); every removed spelling (D55, D61, D66, D72; 102) must fail with
SCOPE-001 and a hint naming its replacement. `tests/fx/builtins` runs the
families offline: SQLite on `:memory:`, sockets and DNS over loopback, a real
HTTP GET through libcurl against an in-process loopback server plus the
file and async forms, and `get_env`, `get_env_int` (from a new `.env` fixture
sidecar), `get_current_dir` and `file_exists`.

Fixed:
- **SQLite and `ai_chat` were in no shipped build.** The standalone build used
  pscal-core's minimal configuration, so `sqlite_*` (21 builtins in the full
  guide's appendix) and `ai_chat` (in all three guides) were SCOPE-001 on every
  host and grader; only the PBuild umbrella compiled them. Both are now on by
  default (`AETHER_ENABLE_SQLITE`; `ai_chat` with curl). A Linux build needs the
  libsqlite3 development package (CI installs it). A build configured without
  one says so: "identifier 'sqlite_open' not in scope: SQLite support is not
  built into this compiler.", with the configure flag as the hint.
- **The async HTTP builtins were unusable.** `http_request_async` and
  `http_request_async_to_file` returned an engine task value that no Aether type
  holds, so the documented `let id: Int = http_request_async(...)` stopped with
  "Cannot assign TASK to integer". Under Aether they return the task id as an
  Int, and `http_await`, `http_try_await`, `http_is_done`, `http_cancel`,
  `http_get_async_progress` and `http_get_async_total` take it; `http_is_done`
  returns the documented Bool.
- **Wrong documented types.** `sqlite_column_type` returns the storage class as
  Text (`"INTEGER"`, `"FLOAT"`, `"TEXT"`, `"BLOB"`, `"NULL"`), not Int;
  `http_set_option` takes an Int or a Text value by key. `task_stats()` returns
  records with no Aether type: the guide now says to count them
  (`length(task_stats())`) and read fields through `task_stats_json()`.
- **`sqlite_finalize` stopped the program** after a failed step: it reported
  the statement's last error (a UNIQUE violation, say) as its own failure. It
  now returns that code like `sqlite_step` and `sqlite_reset`.
- **Compile-time checks for 57 builtins.** The environment, working-directory,
  DNS, HTTP, socket and SQLite builtins had no arity check and no argument
  types, so `get_env()` or `socket_connect(s, 80, "host")` compiled and failed
  at run time. Each now has BUILT-002 arity (from the engine's own argument
  guards) and TYPE-001 for an argument of the wrong type ("this parameter is
  Text, but this value is Int"); their return types are in the type oracle, so
  `let ct: Int = sqlite_column_type(q, 0);` is TYPE-001.
- **A cold cached run lost the file and line of a run-time error.** The first
  run of a program with the cache on (the default) printed run-time errors
  without the `file:line:` prefix that `--no-cache` and a warm run print: a
  cache miss reset the compiled chunk and dropped its source path (rea). The
  newly built-in `ai_chat` made the run-time line-mapping test run under the
  pin gate's cold-cache lap, which found it.
- **The listing and the appendix.** The listing (and so `builtin_info` and the
  appendix) had no entry for the 13 `socket_*` builtins or `dns_lookup`; it has
  them now. The appendix no longer lists names this build does not register
  (the SDL family in a build without SDL), and lists the camelCase engine names
  (`apiSend`, `dosExec`, ...) in the lowercase spelling D70 requires.

## 2026-10-20-11

**Release `1.0-beta1`** (D75): this version closes the 2026-10-20 review round
(D4, D8, D24, D68, D69, D70, D72, D73, D74) and is the first 1.0 beta, tagged
`1.0-beta1`. The label lives in `RELEASE`; `--version` prints it after the date
version, which stays the first token after `Version:` for tools: `Aether
Compiler Version: 2026-10-20-11 (1.0-beta1)`. Fixes during the beta are
`1.0-beta2`, and so on.

**An imported module follows the importer's effect rules (D69).** The walk that
enforces FX-001 and ANN-001 ran before `use`d modules were loaded, so it never
saw a module's body or its functions: a module function could call `println`
outside `fx`, a module's `@pure` export could call an effectful helper, and a
`@pure` function could call a module export that performs effects, all with no
diagnostic (an in-file `mod` block was always checked). Each loaded module is
now walked once modules are in, its diagnostics naming the module's own file,
and a `@pure` function's call to a name not declared in its file is judged
against the module functions. ARR-001 (D8) reaches module functions the same
way, and the type-oracle rules that already walked modules (REC-001, the
discarded array result, the Real-index rule) now name the module's file
instead of the importer's. `fx` stays local (D69): a function that holds its own
`fx` block may still be called from anywhere but a `@pure` function, across a
module boundary too.

Fixtures: `tests/module_effects_fail` (FX-001 and ANN-001 in the module, ANN-001
in the importer), `tests/module_effects_pass` and `tests/module_arr_param_fail`,
checked in `tests/run.sh`. The full guide's Modules rules and the spec's
modules section say so (full guide stamp `2026-10-20-9`).

## 2026-10-20-10

**A Real prints in its shortest round-trip form (D74).** The default text of a
Real -- `println(r)`, `"x=" + r`, `real_to_text(r)` -- was six fixed decimals
(`2.500000`, `0.300000` for `0.1 + 0.2`, `1e20` as 21 digits). It is now
Python's `repr`: the shortest digits that read back as the same value, with a
whole value keeping `.0` and scientific form when the point sits more than 16
places right or 4 left of the first digit: `2.5`, `100.0`,
`0.30000000000000004`, `1e+20`, `1e-05`. Fixed decimals stay with explicit
formatting, which is unchanged: `format_float(x, 2)` and `println(x:0:2)`.
`real_to_text` follows the default (it was always six decimals). Engine:
pscal-core prints Reals with `pscalFormatRealRepr` when the front end is
Aether; other front ends keep `%f`.

**Recaptured** (every one checked to differ only in the formatting of a Real):
13 fixture `.out` files, 12 expected outputs in `tests/run.sh`, four in
`tests/experiments/run.sh`, the guide
program goldens (`docs/guide_goldens.json`), two example goldens, the spec's
example outputs and six training-corpus goldens (`recapture_expected.py
--accept`; 731 ok, 0 drifted after). No benchmark task's `expected_stdout`
prints a default-format Real (all 234 checked), so none is recaptured; archived
attempts that printed one with `println` can now match. The guides and the
card describe the new form (guide stamps `2026-10-20-8`, card `2026-10-20-2`).
The `repair_float_formatting` drill printed `19.99`, which the default form now
gets right; it is repointed to `20.5` (prints `20.5`, wants `20.50`).

## 2026-10-20-9

**Names are case-sensitive (D70, superseding D17's case folding).** The shared
engine resolves names ignoring case, so `total = 5` reached a `let Total`,
`new point()` built a `Point`, `area(3)` called `fn Area` and `Println(x)`
printed. A reference must now be spelled exactly as its declaration: a name that
matches a declared one only up to case is SCOPE-001, "identifier 'Total' not in
scope: names are case-sensitive, and the one declared is 'total'. Did you mean
`total`?", and a builtin written in another case (`Println`, `SQRT`) is
SCOPE-001 naming the lowercase form. Types and values are separate namespaces
(`let board: Board` is fine), and the cast spellings `Int(x)`, `Real(x)`,
`Bool(x)`, `Text(x)` stay. Two names that differ only by case still cannot both
be declared (NAME-001, now worded "differs from 'Total' only by case"), because
the engine cannot keep them apart. Fields were already exact (FIELD-002).

Census before the switch, over `tests/` (the 218 replay programs included),
`examples/` and the training corpus, 1,234 programs: none relied on
case-insensitive lookup, so nothing is migrated. The surface registry's
`case_underscore_fold` (`intToText(n)`, tolerated under D7, pending) is class 2.
The spec's identifier rule, its L.ident.1 example and D17 note follow, with a new
L.ident.7; the guides' NAME-001 rule and repair line say names are
case-sensitive (guide stamps `2026-10-20-7`). The `repair_name_case_const`
drill's stored diagnostic is re-pinned to the new NAME-001 wording.

## 2026-10-20-8

**Builtin names are snake_case (D72).** The run-together legacy names are
renamed with an underscore between the words, and the old spellings are class 2:
SCOPE-001 whose hint names the new one (`write format_float(...)`), as D55, D61
and D66 did for earlier families. A program's own `fn` of an old name still
works.

- Files, environment and formatting: `fileexists` -> `file_exists` (it was a
  tolerated spelling, D60), `formatfloat` -> `format_float`, `realtostr` ->
  `real_to_text`, `getcurrentdir` -> `get_current_dir`, `getenv` -> `get_env`,
  `getenvint` -> `get_env_int`, `dnslookup` -> `dns_lookup`.
- HTTP: `http_session`, `http_close`, `http_set_header`, `http_request`,
  `http_request_to_file`, `http_request_async`, `http_request_async_to_file`,
  `http_await`, `http_try_await`, `http_is_done`, `http_cancel`,
  `http_get_async_progress`, `http_get_async_total`, `http_get_header`,
  `http_get_last_headers`, `http_clear_headers`, `http_set_option`,
  `http_error_code`, `http_last_error`.
- Sockets: `socket_create`, `socket_connect`, `socket_bind`, `socket_bind_addr`,
  `socket_listen`, `socket_accept`, `socket_send`, `socket_receive`,
  `socket_close`, `socket_peer_addr`, `socket_last_error`, `socket_set_blocking`,
  `socket_poll`.
- SQLite: `sqlite_open`, `sqlite_close`, `sqlite_exec`, `sqlite_prepare`,
  `sqlite_step`, `sqlite_finalize`, `sqlite_reset`, `sqlite_clear_bindings`,
  `sqlite_bind_int`, `sqlite_bind_double`, `sqlite_bind_text`, `sqlite_bind_null`,
  `sqlite_column_count`, `sqlite_column_type`, `sqlite_column_name`,
  `sqlite_column_int`, `sqlite_column_double`, `sqlite_column_text`,
  `sqlite_changes`, `sqlite_last_insert_rowid`, `sqlite_errmsg`.

The engine names are unchanged (the new names alias them), so effects, arity
and types carry over; diagnostics quote the name as written (`call to
'http_session' requires an fx block`), while a VM `--deny` message still names
the engine builtin. Migrated: 15 tests, 9 examples, 18 training-corpus programs (manifest
shas updated; the 13 that record a deterministic stdout print it unchanged),
55 calls in the seed instruction solutions, 249 in the four distilled
training batches (`training/distilled`), the spice-market repair drill, 7
bench reference solutions in 5 suites (not a grading field; `tasks_version`
unchanged; 204/204 references pass), the oracle check's sandbox probe (which
now also requires the refusal to be the sandbox's: the old `socketcreate` was
rejected as SCOPE-001 and the probe read that as a pass), the guides, the card
and the spec. An unknown callee's SCOPE-001 in an inferred `let` quotes the
name as written and says when a builtin is missing from this build
(`sqlite_open` without SQLite named the engine's `sqliteopen`), and
`unknown_callee_inferred_fail` calls `open_database`, since `sqlite_open` is
now real. The builtin listing uses the new names
(pscal-core), the surface registry gains four `removed_d72_*` class-2 entries
so the appendix does not list the old spellings, and `alias_fileexists` is
class 2. Archived benchmark attempts that call an old name now fail to compile:
those are declared breaks in `bench/replay_waivers.json`.

## 2026-10-20-7

**Checked file reads (D73).** Three new helpers return `(value, ok)`, the shape
`try_parse_int` already taught, instead of stopping the program when a file is
missing or unreadable:

- `try_read_file(path) -> (Text, Bool)` -- `("", false)` on failure;
- `try_read_lines(path) -> (Text[], Bool)` -- `([], false)` on failure;
- `try_toon_parse_file(path) -> (ToonDoc, Bool)` -- `ok` is false for a missing
  file or bad JSON, and the document is then JSON `null`, so `toon_root`,
  every accessor and `toon_close` keep working.

All three are effectful: a call needs `fx` (FX-001) and is barred from `@pure`
(ANN-001), exactly as `read_file` is. The unchecked forms are unchanged and
still stop with a run-time error. Each is one line of Aether over hidden engine
builtins (pscal-core: `aether_try_read_file_text`, `aether_try_read_lines_list`,
`aether_try_toon_read_file` and a per-thread `aether_last_io_ok`), injected only
when a program calls it, like the `try_parse_*` pair; the file is read once.
The builtin listing documents the three as `fx` (appendix 156 -> 159), and the guides'
file sections list them (guide stamps `2026-10-20-5`).

## 2026-10-20-6

**Int / Int is Real, and a Real in an Int-only place is an error (D4 B+, D18).**
`/` on two Ints keeps giving a Real (Python 3's reading: `7 / 2` is `3.5`), and
`a div b` is the integer quotient. A quotient that reaches a place only an Int
can fill is now TYPE-001 naming `a div b`, where it used to truncate silently:
an **array or Text index** (`xs[n / 2]` indexed with 1 for 3.5 / 2) and **every
part of a loop range**, both bounds and the step (`loop i in 0..7 / 2` ran four
times, to 3.5). `%`, `div`, shifts and `int_to_text` were already coded. A typed
sink keeps its D1 behaviour (`let q: Int = a / b;` truncates).

Also fixed: a postfix on a Text literal was dropped, so `"abcd"[i]` and
`"abcd"[1..3]` gave the whole literal; they index and slice now.

Migrated: one harvested training-corpus program (not canonical, no oracle, so
excluded from datasets) looped `2..sqrt(n)`; it now loops
`2..int(sqrt(n)) + 1`, which also stops it listing 4, 9, 25 and 49 as primes
(its golden is corrected and its manifest sha updated).

Backlog probe div_range_bound (W4-42) flips to TYPE-001 and moves to
`tests/fx/diag`; div_compare (`7 / 2 == 3` is false) is the decided behaviour
under B+ and moves to `tests/fx/basic/div_int_int_is_real_pass`. The spec's
G.MulExpr.3 is an `@ok` example; G.MulExpr.4 and G.Range.5 pin the new errors.
The guides' TYPE-001 repair lines name the index and the range bound (guide
stamps `2026-10-20-4`).

## 2026-10-20-5

**Arrays are values, strictly (D8 V-strict).** A change to an array parameter
that the function never returns is now ARR-001, an **error** -- an element
(`xs[i] = v`), a nested element (`grid[r][c] = v`), an append or resize
(`xs = xs + [v]`), or a reassignment (`xs = sorted(xs)`) -- in any function, not
just a `Void` one. It was a warning for an index write in a `Void` function
only, so a non-Void helper that sorted its parameter in place (the fine-tunes'
heap-sort miss, runs 6 and 7) compiled and printed the unsorted input. The
message says "Return it and reassign: `xs = f(xs)`", and for scratch work
"copy it to a local first". A call statement that throws away the array a call
returns after taking one (`sortDesc(xs);`, `sorted(xs);`) is ARR-001 too. A
nested function's by-reference capture (D64) is exempt: its writes are seen.
A record field named after the parameter (`new LineUp { heights: heights }`)
is not a write to it (`tests/fx/basic/arr_param_record_field_init_pass`).
A `Map[Text, T]` parameter (D68) is a value the same way: an un-returned write
to one (`m[k] = v`, `remove(m, k)`), D68's warning, is now this error, worded
for maps (`Return it and reassign: m = f(m)`), and so is a discarded returned
map; `tests/fx/map/map_param_write_warn_pass` is now `map_param_write_fail`.

Programs that wrote an array parameter as scratch space no longer compile; copy
the parameter to a local (`let work: Int[] = xs;`). Migrated: the training corpus's
`67_bitboard_twelve_queens` (its manifest sha updated; same output), three
`tests/fx/lower` copy fixtures (they now return the written parameter and bind
the result; same output), the old warning test (now
`tests/fx/diag/arr001_void_index_write_fail`) and `arr001_nested_write_warn_pass`
(now `_fail`), and five repair drills in `training/seed_repair_pairs*.json`
that taught the silent version (`repair_array_inplace_mutation`,
`repair_sort_helper_mutates_param`, `repair_arrvalue_heap_sort_void`,
`repair_arrvalue_reverse_void`, `repair_arrvalue_grid_mark_void`): they were
`behavioral` (runs, prints the unsorted input) and are now `repair` drills on
the ARR-001 error. The replay case `cs_nqueens__36a6031b` (backtracking that marks
and unmarks its parameter arrays) is a declared break in `tests/replay/WAIVED`.
The guides say ARR-001 is an error (guide stamps `2026-10-20-3`); the full
guide's list of emitted codes gains REC-001 (missed in `2026-10-20-3`) and
FUNC-001. The guide-snippet gate now gives a fragment its arrays (`xs`, `table`,
...) as locals rather than parameters.

## 2026-10-20-4

**A map type: `Map[Text, T]`** (decision D68, superseding D47; pscal-core
c0abe3e). A language-level container like arrays: Text keys, values of any one
type (`Int`, `Real`, `Text`, `Bool`, a record, an array, another map).
Nothing that compiled before changes meaning, except the names below that
now resolve.

- **Surface.** The type `Map[Text, T]` anywhere a type goes (`Map[Text, Int[]]`,
  `Map[Text, Map[Text, Int]]`, `Map[Text, P][]`); the literal
  `{"k": v, ...}` and the empty `{}`, which needs a declared type; `m[k]`
  (a missing key is a run-time error: `key "dee" is not in the map; use
  has(ages, "dee") or get(ages, "dee", default)`); `m[k] = v` and the
  compound forms; writes into a stored value (`m[k][i] = v`, `m[a][b] = v`,
  `m[k].f = v`, `remove(m[a], k)`), which need the key; `has(m, k)`,
  `get(m, k, default)`, `remove(m, k)` (a no-op when absent), `keys(m)`,
  `values(m)`, `length(m)` and `m.length`; `loop k in m` (a snapshot of the
  keys); `k in m` and `k not in m` as `has(m, k)` / `!has(m, k)`.
- **Semantics.** Insertion order everywhere (keys, values, loop, printing):
  overwriting keeps a key's place, remove then re-insert moves it to the end.
  A map is a value like an array (D8): `let b = m;` and a call copy it
  (copy-on-write in the engine, so a copy costs nothing until written), arrays
  stored in a map are copied with it, and a function that changes a map
  returns it; a nested fn that writes an enclosing map changes it (D64).
  An un-returned write to a map parameter is ARR-001, as for an
  array (a warning in a `Void` fn today; in the V-strict arm,
  `AETHER_EXPERIMENT=arrays=vstrict`, for any un-returned write). Records stored
  in a map are shared, as in an array of records. `==`/`!=` compare key sets
  and values, ignoring order, by D24's structural path (record values field by
  field). `println(m)` prints `{"ann": 31, "bob":
  27}`: Text quoted and escaped, a Real in its shortest round-trip form (D74:
  `0.5`, `1.0`, `1e+20`), arrays and nested maps inside. Every map operation is
  pure (`@pure` may build and change its own maps).
- **Judgment calls the proposal left open** (recorded in the proposal and the
  D68 row). `k in m` is accepted as sugar for `has(m, k)`, with `k not in m`:
  `in` has no other infix use in an expression, and the operand is parsed
  tentatively, so any non-map right operand parses exactly as before. A `{`
  that starts a statement opens a block; one directly after `if`, `loop`,
  `while` or `elif` is that statement's body (`if { }` stays SYN-001);
  elsewhere `{` is a map literal when it is followed by `}` or by an
  expression and `:`, so `if x == { ... }` keeps its SYN-001.
- **Diagnostics.** TYPE-001: a non-Text key (`m[k]` with an Int `k`, a literal
  key, `Map[Int, T]`), a value of the wrong type (`m[k] = v`, a literal value,
  `get`'s default), `{}` with no declared type, `==` against a non-map,
  ordering or arithmetic on a map, a slice of a map, printing a map of
  records. NAME-001: a key written twice in one literal. REC-001: `==` on maps
  whose values are a self-referential record type. SCOPE-001 with a
  hint naming the function: `m.get(k)`, `m.keys()`, `m.items()`, `m.pop(k)`
  and every other method spelling (D71), and `dict()`, `has_key`, `get_or`,
  `map_get`. TYPE-002 naming `Map[Text, T]`: `Dict[..]`, `HashMap<..>`,
  `Map<..>`; `Set[..]` names `Map[Text, Bool]`. BUILT-002: `get(m, k)`.
- **Names.** `has`, `get`, `remove`, `keys` and `values` are Aether aliases of
  the engine-private `aether_map_*` builtins; a program's own `fn` of the same
  name still wins. No other front end sees them.
- **Performance.** A 20,000-word tally over 2,000 keys runs in about 0.2 s
  (D47 measured 9.9 s for the record-of-parallel-arrays idiom).

Fixtures: `tests/fx/map/` (every operation and error, nested maps, records as
values, value semantics, insertion order, `==`, printing). Surface registry
entries `map_type`, `map_in`, `map_length_property`, `method_map`,
`alias_dict`, `type_dict`, `map_int_key`. No archived benchmark attempt or
corpus program used a map, so no replay waiver.

## 2026-10-20-3

**Records and tuples compare by value (D24).** `a == b` on two records was a
pointer comparison and printed `false` for equal fields with no warning; it now
compares field by field (a tuple slot by slot), recursing into nested records
and arrays, so an array of records compares element by element too. `!=` is its
negation and `== nil` / `!= nil` work as before.

- **`same(a, b)`** (new builtin, pure) answers whether two values are the same
  record: the identity test `==` used to be. Arguments that are not records are
  TYPE-001.
- **REC-001** for `==` / `!=` on a record type that reaches itself through its
  fields (`type Node { next: Node; }`), where a field-wise comparison could
  recurse without end: use `same(a, b)` or compare the fields.
- **TYPE-001** for comparing two different record types, which can never be
  equal.
- Engine: pscal-core compares two record pointers field by field when the front
  end is Aether (other front ends keep pointer identity), with a depth cap as a
  backstop, and registers `aether_same`.

Programs that compared records with `==` change output where the compared
records were distinct but equal (they printed `false`, now `true`). Backlog
probes record_eq and tuple_eq (W4-20) flip and move to `tests/fx/basic`; the
spec's D.receq.1 is an `@ok` example, the surface registry's record_equality
entry is class 1, and the three guides say `==` compares records by value
(guide stamps `2026-10-20-1`).

## 2026-10-20-2

**Engine fixes from the 2026-10-20 language review** (pscal-core
26fd454..5ac9b55). No new surface and no compile-time change. A program that
got a silently wrong number now gets the right one or stops with a runtime
error, and a program whose `par` branch failed now exits non-zero. Corpus A/B
(734 programs) and the replay lap are unchanged.

- **Real → Int conversions are 64-bit.** `int`, `trunc`, `round`, `floor` and
  `ceil` tagged their result INT32, so `int(5000000000.0)` and
  `trunc(5000000000.7)` printed 705032704 and `round(-3000000000.0)`
  1294967296, while the implicit Real → Int store was right. That made
  NARROW-001's "write `int(...)`" steer to the wrong answer. A Real with no
  64-bit Int value (NaN, an infinity, |x| >= 2^63) used to come back as garbage
  (`int(1e20)` was -1). It is now a runtime error:
  `int(1e+20) has no 64-bit integer value`.
- **Shifts are 64-bit on literals too.** `1 << 32` was 0 and `3 << 30`
  negative (the VM's fast path for two small operands), while the same shift
  on a variable was right. A count of 64 or more is now defined: `<<` gives 0
  and `>>` the sign fill (`one << 64` was 1).
- **Int builtins trap on overflow like `+` and `*`.** `sum([MAX, 1])`,
  `abs(MIN)` and `-MIN` returned MIN, `sqr(3037000500)` went negative, and
  `factorial(21..)` and `fibonacci(93..)` wrapped (`factorial(25)` =
  7034535277573963776). All raise `Runtime Error: Integer overflow.`.
- **A failing `par` branch fails the program** (W4-37). The branch's error was
  printed and the program went on and exited 0. Now, at the join, the program
  stops with a non-zero exit, and only the branch's own error is on stderr.
  This is in the engine (THREAD_JOIN under `frontendIsAether()`), so other
  front ends' threads are unchanged. D37d had placed this fix in the front end.
  The engine route needed no front-end change, because the worker already
  records a failed job's status and only the join discarded it.
- **A branch that fails after running its own `par` no longer hangs.** A
  nested worker's failed job was escalated to a program-wide interrupt, and
  the joiner deadlocked on its own lock: it hung in 4 of 4 runs at pscal-core
  26fd454, and a variant stopped early with exit 0.

Backlog probes flipped and moved to `tests/fx/`: real_to_int_32bit,
trunc_32bit, round_32bit, shift_literal_32bit, factorial_wrap, sum_wrap,
abs_min_wrap, par_branch_failure. Backend conformance `int64_paths` (W5-04)
passes. New fixtures cover the boundaries (`int_edges_64bit_pass`), the range
error, negate/sqr/fibonacci overflow and two nested-`par` failures.

## 2026-10-20-1

**Soundness fixes from the 2026-10-20 language review.** No new surface. Every
change turns a program that compiled and then ran wrong, returned nil or crashed
into a compile-time error with a code, except the inferred-Real fix, which
makes such programs print the right value. Paired replay over the archived
benchmark attempts: no unwaived pass→fail; the 218 frozen replay cases are
unchanged (185 pass).

- **TYPE-001 for a value of the wrong type** (W4-17). The type oracle already
  classified every typed sink but no rule reported a mismatch, so
  `fn g() -> Text { ret 5; }`, `xs[0] = "z"` on an `Int[]`, `a.x = "hello"`
  into an `Int` field, `greet(42)` into a `Text` parameter and
  `const N: Int = "ten"` compiled, as did record confusion
  (`let a: P = new Q()`, a `Q` passed for a `P`, a `Q` in a `P[]` literal),
  which then read the wrong type's data by slot. All are TYPE-001 now
  ("type mismatch: the function returns Text, but this value is Int").
  Int into Real still widens, Real into Int keeps its truncation and
  NARROW-001 warning, and anything the oracle cannot type passes.
- **A condition must be Bool.** `if x = 2 { }` assigned 2 and took the
  branch, and `if n { }` on an Int ran as `n != 0`. Both are TYPE-001.
- **An inferred `let` over Int and Real is Real.** `let c = n * y;` (Int `n`,
  Real `y`) followed its left operand, was typed Int and printed 7 for 7.5.
- **FLOW-001 checks every path** (W4-04). It fired only when a non-Void
  function had no value `ret` anywhere, so an `if`-only body returned nil. A
  function now passes when every path ends in `ret`, `halt`/`exit`, an `if`
  whose branches all do, or a `loop { }` nothing breaks out of.
- **PAR-001 sees globals, aliases and shared fields.** A global one branch's
  call graph writes and another uses, one record under two names
  (`let b: S = a; par { f(a); f(b); }`), and the same field expression in two
  branches raced: lost updates, or a VM double-release crash (exit 133). They
  are rejected at compile time; distinct array elements, separate records and
  read-only globals stay legal.
- **A method named like its own type is NAME-001.** `fn c` inside `type C`
  (names ignore case) became the engine's constructor and died with
  "VM Error: Local slot index 1 out of range".
- **Backend errors now coded:** FIELD-002 for an unknown field, a case slip
  (`t.Count` on `count`, naming the declared spelling) and an unknown
  `new T { y: ... }` initializer; SYN-001 for `break`/`continue` outside a
  loop, on its line (was "L0: Compiler error"); FUNC-001 for a top-level
  function used as a value (`let f = sq;`, `apply(sq)`), as D49 specifies.
- **ENTRY-001's hint** for `fn main(args: Text[])` names `args()` instead of
  the removed `paramcount()`/`paramstr(i)`.

Backlog probes flipped and moved to `tests/fx/`: flow001_tail_ret,
flow001_int_fallthrough, ret_text_from_int, bool_from_int, bool_from_int_ret,
ret_int_from_text, elem_store_wrong_type, field_store_wrong_type,
record_nominal_let, record_nominal_param, infer_int_times_real,
assign_in_condition, par_alias_append, method_named_like_type,
entry_hint_paramstr.

## 2026-10-19-3

**A method spelling that cannot reach its function is SCOPE-001, not a run-time
"Undefined global"** (W6-05, D56). No new surface: programs that ran before run
the same; programs that used to compile and then die at run time now fail to
compile, with a hint naming the call form.

- **Builtins known only by an alias.** `x.round_to(1)`, `s.index_of(",")`,
  `n.int_to_text()`, `xs.sorted_desc()`, `xs.min_of()`, `path.read_file()`, ...
  compiled as UFCS calls and failed at run time with "Undefined global variable
  'round_to'": the method check took the name as callable because its alias
  (`aether_round_to`) is a builtin, but only a direct `name(` call is aliased,
  so the UFCS call reached the backend under the written name. Every
  modern-surface helper (D56-D67) not already in the method-hint table was
  affected. Now SCOPE-001: `Real has no method 'round_to'`, hint
  ``write `round_to(x, ...)`: builtins are functions, the value goes first``
  (just `round_to(x)` for an empty argument list; the receiver as written when it
  is a variable or `a.b` field, else a placeholder). The hand-written hints
  (`s.upper()`, `s.is_digit()`, `xs.sort()`, ...) keep their own wording.
- **Nested functions (D62).** `xs.total()`, where `total` is a nested fn,
  compiled and failed the same way (a nested fn is lifted under another name and
  only direct calls are rewritten). Now SCOPE-001 with hint
  ``write `total(xs)`: a nested fn is called as a function, ...``.
- **More receivers checked.** The check also types a receiver reached through a
  record field (`r.line.index_of(",")`, `self.label.upper()`), which escaped it
  before; array elements, variables and call results were already covered.
- **Unchanged.** A builtin that answers to the written name stays a UFCS call,
  as the full guide documents (`s.trim()`, `s.split(sep)`, `n.abs()`,
  `x.sqrt()`; fixture `diag/ufcs_builtin_pass`), as do `.len()` / `.length()`
  (D7 class 1). A program's own top-level fn, extension method
  (`fn index_of(self: Text, ...)`) or record method of the same name still wins.
- **Tests.** Fixtures `diag/method_alias_builtin_fail`,
  `diag/method_alias_builtin_field_fail`, `diag/method_alias_builtin_noargs_fail`,
  `diag/method_nested_fn_fail` and `diag/method_alias_builtin_shadow_pass`.

## 2026-10-19-2

**`[]` on an opaque handle is a compile-time error.** Indexing a `ToonNode`,
a `ToonDoc` or an `MStream` with `[]` compiled: a handle is an Int slot on the
VM, so `toon_get_int_or(items[i], "n", 0)` on a TOON array node ran until the
index and stopped with an uncoded `VM Error: Pointer does not point to an
array for element access.` (a call result such as `toon_key(root, "items")[0]`
drew the runtime `AETH-RUNTIME-INDEX-NOT-ARRAY` line, whose hint is about 2-D
arrays). Each shape is now rejected where it is written. Front end only: the
pins stay at pscal-core `26fd454` and rea `94ea5f5`.

- **TOON-001 for `ToonNode` and `ToonDoc`, MS-001 for `MStream`**, kind
  `type`: ``cannot index 'items' with `[]`: it is a ToonNode, an opaque TOON
  handle, not an array.`` The hint names the taught form: `toon_at(items, i)`
  and `toon_len(items)` with a `loop i in 0..toon_len(items)` skeleton for a
  node; `toon_root(doc)` first, then `toon_at(root, i)` or `toon_key(root,
  "name")` for a document; `mstream_text(ms)`, then index the `Text`, for a
  stream. Judged on any base whose type the front end can name: a local, a
  parameter, a call result, a record field (`h.node[i]`), an indexed write
  (`items[0] = x`). A `ToonNode[]` is a real array and indexes as before.
- **The slice form moves from TYPE-001 to TOON-001 / MS-001.** `items[0..1]`
  on a `ToonNode` was already rejected, but its hint ("index one element with
  `[i]`") led straight into the run-time crash; it now carries the same hint
  as the index form.
- **Where:** `aetherCheckHandleIndex` in `src/aether/ast_checks.c`, called
  from `parsePostfix` before both the slice and the index lowering; the base
  type comes from `aetherInferSliceBaseTypeName`, which resolves fields.

Census: the paired replay (317 archived attempts) gives identical outcomes on
`2026-10-19-1` and this change, so no archived benchmark program indexed a
handle and there is no replay waiver; every `.aether` program in this repo
(1,203: tests, examples, the training corpus candidates) run on both binaries
differs only in the new fixtures and in ten programs whose stdout also varies
between two runs of the old binary (random, wall-clock, `par` order). The
dataset gates (`--check-gates`) pass: no training record uses the form.

Docs: the full guide's TOON-001 repair bullet names `node[i]` and `ms[i]`
(full guide `2026-10-19-2`; medium and small unchanged: they already teach
`toon_at`/`toon_len` and carry no repair bullet for the index form). Surface
registry: `toon_node_index`, `toon_doc_index`, `mstream_index` (class 2).

Fixtures: `diag/toon_node_index_fail`, `diag/toon_node_param_index_fail`,
`diag/toon_call_result_index_fail`, `diag/toon_field_index_fail`,
`diag/toon_node_slice_fail`, `diag/toon_node_index_assign_fail`,
`diag/toon_doc_index_fail`, `diag/mstream_index_fail`,
`diag/toon_handle_array_index_pass`.


## 2026-10-19-1

**Character-class builtins** (decision D67, accepted by the owner on 2026-10-19).
`is_digit(t)`, `is_alpha(t)`, `is_alnum(t)`, `is_space(t)`, `is_upper(t)` and
`is_lower(t)`, each `Text -> Bool`.

- **Meaning, Python-like.** True iff `t` is non-empty and every character of
  `t` is in the class, so `is_digit(s[i])` tests one character and
  `is_digit("123")` a whole field; `""` is false. ASCII classes only: digit
  `0-9`; alpha `A-Z a-z`; alnum = alpha or digit; space = space, tab,
  newline, carriage return, form feed, vertical tab; upper `A-Z`; lower
  `a-z`. A non-ASCII character is in no class. Decided byte by byte in the
  engine, never by the host's `<ctype.h>` locale, so Linux and macOS agree.
- **Pure.** Usable in `@pure` functions, in `@pre`/`@post`, and outside `fx`.
  A wrong argument count is BUILT-002; a non-`Text` argument is a run-time
  error, as for `upper`.
- **Why.** Aether had no character-class builtins; the only way to ask "is
  this a digit" was an `ord` range comparison. The run-6 fine-tune
  (`qwen38-27b-r6`) invented `is_digit` on a main benchmark suite, and these
  are the names models and people reach for.
- **Names a program already uses keep working.** A program's own top-level or
  nested `fn is_digit(...)` (any signature) still wins over the builtin, as
  for every aliased builtin; a local, parameter or field named `is_upper` is
  untouched (fixture `tests/fx/names/char_class_named_fn_pass`). An
  unqualified call of a module's exported `is_digit` reaches the builtin, as
  it does for `upper`; call it qualified (`Mod.is_digit(c)`).
- **Did-you-mean hints** (SCOPE-001): `isdigit`, `isalpha`, `isalnum`,
  `isspace`, `isupper`, `islower`, `is_letter`, `is_whitespace` name the
  builtin; the method spellings `s.is_digit()`, `s.isdigit()`,
  `s.isnumeric()`, `s.isalpha()`, `s.isspace()`, ... are SCOPE-001 with a
  hint naming the function, as for `s.upper()`.
- **Engine.** pscal-core registers them under Aether-private names
  (`aether_is_digit` .. `aether_is_lower`, `ext_builtins/strings/stdlib.c`)
  and lists them in `builtins_json` with their signatures.
- **Tests.** Surface registry `helper_char_class` (class 1; each builtin on
  single characters, whole strings and `""`, and inside a `@pure` fn, against
  an `ord`-range twin), `method_char_class`, `alias_isdigit` (class 2);
  fixtures `names/char_class_named_fn_pass`, `diag/char_class_arity_fail`.
  No archived benchmark attempt or corpus program changes meaning, so there
  is no replay waiver.
- **Docs.** Full guide (Strings table and method-spelling note, the
  "Validating before parsing" contract now uses `is_digit`, the regenerated
  builtin appendix), medium guide (one line in the Text helpers), decision
  register (D67 row).

## 2026-10-18-2

**MStream write verbs** (decision D66, accepted by the owner on 2026-10-18).
`mstream_append_text(ms, t)` is now `mstream_write_text(ms, t)` and
`mstream_append_byte(ms, b)` is now `mstream_write_byte(ms, b)`; the meaning
is unchanged (the bytes go at the end of the stream). Reverses D61's two
append names. The engine-private builtin keeps its name; pscal-core changes
only the run-time messages and the builtin listing.

- **The old names are removed, not aliased** (class 2, as the D55 removals):
  a call to `mstream_append_text` or `mstream_append_byte` is SCOPE-001 with
  the hint ``write `mstream_write_text(ms, t)` (it adds t's bytes at the
  end)`` or ``write `mstream_write_byte(ms, b)` (it adds one byte at the
  end)``, unless the program declares a function of that name itself. The
  engine spelling `mstreamappendbyte` now hints `mstream_write_byte`.
- **Why.** "append" carried a Pascal-era feel (it descends from
  `mstreamappendbyte`); the run-5 fine-tune independently invented
  `mstream_write_text` twice; in modern languages `write` on a stream already
  means add at the end (Python `.write()`, Go's `Writer`). One canonical name
  per operation (D55), so no alias.
- **Did-you-mean hints** (SCOPE-001) for invented spellings now name the
  write verbs: `mstream_append`, `mstream_write`, `mstream_put`,
  `mstreamwrite` (both verbs); `mstream_write_bytes`, `mstream_append_bytes`,
  `mstream_write_string`/`_str`, `mstream_append_string`/`_str`,
  `mstreamappendtext`, `mstreamappendbytes`, `mstreamwritetext`
  (`mstream_write_text`); `mstreamwritebyte` (`mstream_write_byte`);
  `mstream_write_char`, `mstream_append_char` (`mstream_write_byte(ms,
  ord(ch))`).
- **Migration.** `tools/modernize_surface.py` rewrites the two old names (and
  `mstreamappendbyte`) to the write verbs. Migrated in this release: the
  surface registry (`helper_mstream`; new `removed_mstream_append_text`,
  `removed_mstream_append_byte`), the seed instruction solutions (15 pairs,
  one prompt), the repair drills' fixed sources, one corpus program (manifest
  sha256 refreshed), and the reference solutions of three sealed TOON tasks
  (not a grading field; prompts and expected output unchanged). No archived
  benchmark attempt used the old names, so there is no replay waiver.
- **Docs.** Full guide (HTTP/MStream table, the removed-spellings table and
  bullet, the regenerated builtin appendix), medium guide (the MStream
  bullet), spec section 6.1, decision register (D66 row; D61 row notes the
  rename).

## 2026-10-18-1

**Nested functions assign their enclosing locals; annotations above a nested fn**
(decisions D64, option (c), and D65, accepted by the owner on 2026-10-18; the
proposal [`docs/proposals/2026-10-18-nested-fn-assignment.md`](docs/proposals/2026-10-18-nested-fn-assignment.md)).
One engine fix in pscal-core (`spawn` passes by-reference arguments); rea
unchanged.

- **Assignable capture (D64).** A nested fn may assign the enclosing
  parameters and locals it can see, write their elements and append to them:
  `count = count + 1;`, `cols[r] = c;`, `adj[u] = adj[u] + [v];` change the
  enclosing variable, and a later read, in the host or any nested fn, sees the
  new value. Each activation of the host has its own variables, so a recursive
  host is correct. Lowering (`aetherLiftNestedFns`): the D62 capture walk also
  collects the captures each nested fn writes (an assignment, an element
  write, `setlength`/`inc`/`dec`, which covers the append and slice lowerings),
  closed transitively through sibling calls like the reads; a written capture
  becomes a `by_ref` parameter of the lifted fn, and a read-only one stays the
  uncopied value parameter of D62. The D8 `arrays=ref` shims of
  `src/aether/experiment.c` now also run for those parameters (shim 2
  normalises a literal-built array before a call that resizes it, shim 3
  copies a whole-value read such as `let c = xs;` or `ret xs;`); they touch
  only array-typed by-reference parameters. ARR-001 no longer warns on a write
  to a by-reference parameter. A nested fn assigning a captured `const` is
  "cannot assign to constant". Everything else in D62 stands: not a value
  (FUNC-001), one level deep, free functions only (METH-001), visible after its
  declaration.
- **FUNC-002 is retired.** Nothing emits it; the code (kind `nested-assign`)
  stays reserved so archived diagnostics keep their meaning.
- **par (D64).** PAR-001 has a new case: a local that a nested fn assigns
  (directly or through a sibling) in one `par` branch may not be used by
  another branch of the same block, as a capture or a call argument. One
  writer per local in one branch runs.
- **spawn with by-reference arguments (pscal-core).** `compileSpawnArgument`
  passes a VAR parameter's address, as an ordinary call does; every `spawn`
  argument used to compile as an rvalue, so a by-reference capture in a `par`
  branch failed with "GET_INDIRECT requires an address on the stack".
- **Annotations on a nested fn (D65).** `@pure`, `@pre` and `@post` directly
  above a nested fn are collected in statement position and mean what they
  mean on any fn (they were SYN-001, "unexpected token in block"). Contract
  clauses may read the fn's parameters and its captures. A `@pure` nested fn
  may read its captures but not write one, itself or through a sibling
  (ANN-001); it calls only `@pure` functions, siblings included, and purity
  diagnostics quote the declared name, not `__aether_<host>_<name>`. An
  annotation in a body that no `fn` follows is ANN-001, as at top level.
- **Census** (`results/decisions/nested_assign_2026-10-18.md`, re-run on this
  release): the 21 archived attempts that stopped on FUNC-002 now run, and
  match the measured lowering exactly: 15 pass and 6 print a wrong answer
  (devstral's own N-Queens diagonal bug); first attempts 7 pass, 2 silent
  wrong. The 3 `hard2_grade_bands` attempts with `@pure` above a nested fn pass.
- **Fixtures:** `tests/fx/lower/nested_fn_*_pass` (counter, element write and
  append, N-Queens, adjacency appends, union-find compression, heap, recursive
  host, sibling writes, the by-reference shims, every value kind, host
  parameters, annotations), `tests/fx/par/nested_fn_par_write_pass`, and
  `tests/fx/diag/nested_fn_{par_twice,par_read,par_sibling,pure_write,pure_call,annot_detached,const_write}_fail`;
  `diag/nested_fn_assign_fail` and `nested_fn_element_fail` became pass
  fixtures. Registry: `nested_fn_assign` is class 1 with a top-level-`let`
  twin, new `nested_fn_par_write` (class 2, PAR-001) and `nested_fn_annotated`
  (class 1). Spec: `G.NestedFn.2` is `@ok`; new `G.NestedFn.4` (PAR-001) and
  `G.NestedFn.5` (ANN-001).
- **ANN-001 for an annotation in a body.** `@pre`/`@post`/`@pure` inside a
  function body with no `fn` after it was the generic SYN-001; it is ANN-001
  now, with a placement hint (spec `G.Annotation.3`; three drills re-pinned).
- The tracked replay (instrument check, b9f29b1) is unchanged attempt for
  attempt (it holds none of the nested-fn attempts): first attempts 242->219,
  42 waived (the D55 class), 0 unwaived; corpus drift 0; oracle 204/204;
  dataset gates pass. The gain is in the archive the census reads: 18 attempts
  move from coded error to pass (15 writers, 3 annotated).

## 2026-10-17-5

**The modern surface, Release B: quantifier expressions and nested functions with
read-only capture** (decisions D58 and D62; the accepted proposal
[`docs/proposals/2026-10-17-modern-surface.md`](docs/proposals/2026-10-17-modern-surface.md)).
Front end only: pscal-core stays at `a67836f`, rea at `94ea5f5`.

- **Quantifiers (D58).** `all NAME in COLLECTION: COND` and `any NAME in ...: COND`
  are `Bool` expressions, usable anywhere an expression is, `@pre`/`@post`
  included. The header is a `loop` header (`parseLoopRangeWith`, the body
  callback form of `parseLoopRange`): an array, a `Text`, a ToonNode array, or a
  range with an optional `step`. Lowered (`aetherParseQuantifier`, ast_lower.c)
  to a hoisted `let __aether_q_N: Bool = true|false;` and a block holding the
  loop, whose body tests COND and breaks on the first deciding element; COND's
  own hoists (a nested quantifier, a slice) run inside the loop. An empty
  collection leaves `all` true and `any` false. NAME is declared inside the loop
  block, so it is visible only in COND; it follows the loop-variable rule
  (NAME-001, `validateNoDuplicateLocals`, contract clauses checked against the
  next `fn`'s parameters). On the right of `&&`/`||` and in a `?:` branch the
  loop runs only when evaluated (the existing hoist deferral). COND certainly
  not a Bool (a literal, arithmetic, an Int/Real/Text name) is TYPE-001;
  `all(...)`/`any(...)` as calls stay SCOPE-001 with a hint naming the
  quantifier; `all`/`any` remain ordinary names elsewhere (a two-token
  lookahead for `NAME in`).
- **Contract clauses splice their hoists.** `buildContractGuard` takes the
  clause sub-parser's hoists (`parseExprFromText(..., outHoists)`, which now
  shares the temp counters) and places them ahead of the test, in a block of
  their own; `contractHoists` lets the short-circuit and conditional deferrals
  run there, so `@pre n <= length(xs) && all i in 0..n: xs[i] > 0` never
  indexes out of range. A failing quantified clause is CON-001 like any other.
- **Nested functions (D62).** A `fn` in the body of a free top-level function
  (not a method, a `mod` member or a `self` extension fn) reads the enclosing
  parameters and the locals declared before it, calls itself and its sibling
  nested fns (declared before or after), and is visible after its declaration
  in the block that declares it. Lowered by lambda lifting
  (`aetherLiftNestedFns`, run when the host body is complete): each becomes a
  top-level `__aether_<host>_<name>` with one extra parameter per enclosing
  local it reads, directly or through the siblings it calls (fixed point),
  passed by name at every call; prototypes and lifted fns are emitted ahead of
  the host. A capture parameter gets none of a declared array parameter's
  prologue copies (the VM shares an array value; not `by_ref`, whose
  whole-value reads fail the un-alias step): N-Queens n=8 reading a
  20,000-element array runs in 0.70 s against 30.17 s with the array as a
  copied top-level parameter, 0.18 s against 0.22 s with an 8-element one
  (best of three, `results/decisions/d62_readonly_capture.md`); recursion depth
  is unchanged (100,000 frames run, 1,000,000 overflow, either way).
- **FUNC-002 (new code).** A nested fn assigning an enclosing local, an element
  of one (`cols[r] = c`), or resizing it (`xs = xs + [v]`) is rejected: "return
  the new value and assign it in the enclosing function, or keep it in a record
  field". A field write through an enclosing record (`st.count = ...`) is
  allowed. Other nested-fn errors: storing, passing or returning it is
  FUNC-001; a `fn` inside a nested fn ("one level deep") or a method (METH-001)
  is FUNC-001; a call before the declaration, outside the declaring block, or
  where a reused name hides a captured local is SCOPE-001; a wrong argument
  count names the nested fn. Inside its host a nested fn shadows a builtin of
  the same name (`fn count(...)`), and nowhere else. The tuple pre-pass also
  registers indented `fn` lines (a nested tuple-returning fn) unless a
  column-0 `fn` has the name.
- **Registry:** `nested_fn` flips from class 2 (FUNC-001) to class 1 with a
  top-level twin; new `nested_fn_assign` (FUNC-002), `nested_fn_value`
  (FUNC-001), `quantifier` and `quantifier_contract` (class 1, hand-written
  twins) and `quantifier_call` (SCOPE-001). 128 entries.
- **Spec:** `NestedFn` joins `Statement` and `Quantifier` joins `Primary`;
  `G.FnDecl.3` (`@reject=FUNC-001`) becomes `G.NestedFn.1` (`@ok`), with
  `G.NestedFn.2` (`@reject=FUNC-002`), `G.NestedFn.3` (two deep, FUNC-001) and
  `G.Quantifier.1`/`.2`.
- **Fixtures:** `fx/lower/quantifier_{basic,positions,short_circuit,contract}_pass`
  (every expression position the lowering contract names),
  `fx/diag/quantifier_{contract,not_bool,missing_colon}_fail`,
  `fx/names/quantifier_name_reuse_fail`;
  `fx/lower/nested_fn_{nqueens,siblings,union_find,shared_copy,block}_pass` (the block one
  was `diag/nested_fn_block_fail`), `fx/diag/nested_fn_assign_fail` (was
  `nested_fn_fail`, now FUNC-002), `nested_fn_{element,value,deep,method,scope}_fail`.
- **Drills:** `repair_global_const_scope` taught "move the nested fn to the top
  level", now legal; repointed as `repair_nested_fn_assigns_local` (a nested fn
  accumulating into an enclosing `Real` -> return the area), in both overlays.
- **Replay (fine-tune first attempts):** the five no-guide attempts that wrote
  a nested helper (`cs_nqueens` x3, `cs_dijkstra`, `algo_union_find_components`)
  all assign captured state (`count = count + 1`, `adj = ...`, path
  compression on `parent`), so they move from FUNC-001 to FUNC-002 and none
  flips to pass under the read-only rule; the replay tallies of
  `training/training_runs/*/score` are otherwise identical to 2026-10-17-3.
  The tracked replay (instrument check, d67626c) is unchanged too: first
  attempts 242->219, 42 waived (the D55 class), 0 unwaived; corpus drift 0;
  oracle 204/204; dataset gates pass.

## 2026-10-17-4

**`[v; n]`: n copies of v** (decision D7, class 1; registry `repeat_literal`
holds). Language 2026-10-17-3 removed `setlength`, which left presizing an
array to a loop. pscal-core gains `aether_repeat_array` (in
`src/ext_builtins/strings/stdlib.c`); rea is unchanged.

- **Lowering.** The parser turns `[v; n]` into a call of
  `aether_repeat_array(v, n)`, so it is an ordinary expression in every
  position (let, assignment, `ret`, call argument, guard, `else if`, loop
  condition, tuple item, record field, if-expression, foreach collection, an
  operand of `+`; fixture `tests/fx/lower/repeat_literal_positions_pass`), and
  v and n are evaluated once each. A nested array value is copied per element,
  so `[[0; cols]; rows]` gives independent rows; n <= 0 gives `[]`; an Int
  element is 64-bit and a one-character literal is Text. Inferred `let`s type
  through it (`let ys = [0; 4];` is an `Int[]`).
- **A record value is TYPE-001** (`repeat_literal_record_fail`, registry
  `repeat_literal_record`): one record would fill every slot, so a write
  through one would show in all, a silent wrong answer. The hint names the
  loop; the engine refuses it at run time where the type is not known.
- **`[1, 2; 3]` and `[0; 3, 4]`** stay SYN-001 (`repeat_literal_list_fail`
  names the comma form).
- **`new Int[n]`**'s SYN-001 hint now names `[0; n]` (registry
  `new_sized_array`).
- **`reversed(xs)`** of a nested array copies the rows too (it shared them).
- **Spec:** the `ArrayLit` production gains `"[" Expr ";" Expr "]"`;
  `G.ArrayLit.3` flips from `@bug=D7` to `@ok`.
- **Migration:** the presizing loops written by the 2026-10-17-3 migration
  are `[0; n]` again in 6 bench reference solutions (tasks_scale, trap
  `trap_toplevel_init`) and 5 seed instruction pairs (stdout unchanged).

## 2026-10-17-3

**The modern standard surface, Release A: the Pascal-era forms are removed and a
small standard library ships in the same release** (decisions D55, D56, D57,
D59, D60, D61 and D63; the accepted proposal
[`docs/proposals/2026-10-17-modern-surface.md`](docs/proposals/2026-10-17-modern-surface.md)).
Owner decisions are final: `try_parse_int`/`try_parse_real`, `min_of`/`max_of`,
`sorted_by(xs, "field")` with a literal field name, and no transition period.
Engine: pscal-core gains `src/ext_builtins/strings/stdlib.c` and the stdin
readers in `builtin.c`, registered under Aether-private engine names
(`aether_upper`, `aether_count`, ...) that the Aether front end aliases its
surface names to: plain names would enter every front end's namespace, and
Pascal resolves a builtin's name ahead of a program's own `count` or `sum`
variable (two Pascal tests broke that way before the rename). rea is unchanged. Release B (quantifiers D58, nested
functions D62) is separate.

- **New helpers, class 1 (taught).** Text: `upper`, `lower` (whole string;
  `upcase`/`toupper` are now aliases of `upper`, shipping D21), `replace` (every
  occurrence), `contains`, `starts_with`, `ends_with`, `index_of` (zero-based
  code point, `-1` when absent), `count`, `repeat`, `reversed`, `join(Text[],
  sep)`. Arrays (`Int[]`, `Real[]`, `Text[]`; each returns a new value):
  `sum`, `min_of`, `max_of`, `sorted`, `sorted_desc` (stable), `reversed`,
  `contains`, `index_of`, `count`; records: `sorted_by(xs, "field")` /
  `sorted_by_desc` with a string-literal field name checked at compile time
  against the element type's `Int`/`Real`/`Text` fields (FIELD-002 otherwise)
  and lowered to the field's record slot. Checked parsing: `try_parse_int(t) ->
  (Int, Bool)` and `try_parse_real(t) -> (Real, Bool)` (surrounding whitespace
  and one sign allowed; `""`, `"12x"`, hex, inf/nan and out-of-range values are
  `(0, false)`), declared fns over four hidden pure builtins, parsed into a
  program that calls them; the parse is the engine's own, so Linux and macOS
  agree. `round_to(x, digits)` rounds half away from zero (2.675 -> 2.68).
  I/O, all effectful (FX-001, rejected in `@pure`, covered by `--deny`):
  `read_file`, `read_lines`, `write_file`, `append_file`, `delete_file`,
  `rename_file`, `file_exists` (alias of `fileexists`), `read_line`,
  `read_all_stdin`, `args`, `clock_ms`, `now_text`. MStream: `mstream_new`,
  `mstream_from_text`, `mstream_text`, `mstream_append_byte`, `mstream_save`,
  `mstream_free` (aliases), and new `mstream_append_text`, `mstream_length`,
  `mstream_load(path) -> MStream`. Inferred `let`s type through them
  (`let ys = sorted(xs);` is an `Int[]`, `let parts = split(t, ",");` a
  `Text[]`).
- **Removed, class 2.** `copy`, `pos`, `stringofchar`, `val`, `valreal`,
  `itoa`, `inttostr`/`IntToStr`, `assign`, `assignfile`, `reset`, `rewrite`,
  `append`, `close`, `closefile`, `eof`, `erase`, `rename`, `readln`, `read`,
  `paramcount`, `paramstr`, `gettime`, `getdate`, `setlength` and the
  unprefixed `mstreamcreate`/`mstreamfromstring`/`mstreambuffer`/
  `mstreamappendbyte`/`mstreamloadfromfile`/`mstreamsavetofile`/`mstreamfree`
  are SCOPE-001 at the call, with a hint naming the modern form (a program's own
  `fn rename(...)` still wins); the type `File` is TYPE-002 naming
  `read_file`/`write_file`. `writeln(f, ...)`/`readln(f, ...)` need a `File`,
  so they end there. Method spellings on builtin types (`s.upper()`,
  `s.contains(x)`, `xs.sort()`, `xs.join(",")`, `xs.sum()`, ...) stay SCOPE-001
  and the hint now names the function; `s.trim()`/`s.split(sep)` remain UFCS
  calls. Unknown-name hints point at the snake_case MStream family and the new
  file helpers.
- **Engine fixes riding along.** `parse_int` returns a 64-bit Int (it truncated
  through `makeInt` to 32 bits: `parse_int("3000000000")` was `-1294967296`;
  trap `trap_parse_int_big` now passes). `getBuiltinReturnType` knows the new
  Text helpers, so `upper(t)[0]` indexes a Text.
- **Registry:** 63 new entries (one per removed spelling, the method hints, a
  class-1 entry with a hand-written twin per helper, `fileexists` and
  `toupper` class 4); `itoa_family` became `removed_itoa`/`removed_inttostr`
  and `upcase_single_char` flipped to class 1 (holds). 122 entries.
- **Spec:** `File` leaves the `TypeName` production; the leniency table drops
  `itoa(n)` and adds `upcase`/`toupper` and `fileexists`; `LEN.len.1` prints
  `upcase("ab")` (`AB`) instead of `itoa(8)`; new section 6.1 with
  `REM.copy.1` (`@reject=SCOPE-001`), `REM.own.1` (`@ok`, a user `fn rename`)
  and `REM.file.1` (`@reject=TYPE-002`).
- **Migration, same release.** `tools/modernize_surface.py` rewrites the
  mechanical cases (`copy` -> slice, `pos` -> `index_of`, `itoa`/`inttostr` ->
  `int_to_text`, `stringofchar` -> `repeat`, `paramcount`/`paramstr` ->
  `args()`, the MStream names) and lists the rest for a hand edit. Applied to
  the examples (`base/file_io` rewritten on the one-call helpers), tests, the
  guides, 64 corpus programs (manifest sha256s refreshed; every one prints its
  manifest stdout, or, for the environment-dependent ones, exactly what the old
  program printed), 25 seed instruction pairs (prompts too), 1 distilled pair,
  the drill fixed sources, and 21 bench reference solutions (not a grading
  field: `tasks_version` unchanged; every reference prints its expected stdout,
  212/212 including the slow suite). Drill `repair_mstream_new_name` taught the
  inverse of D61 and is repointed as `repair_mstream_engine_names`
  (`mstreamcreate` -> `mstream_new`); `repair_array_slice` re-pinned to
  SCOPE-001; four drills added (`itoa`, `pos`, `val`, the File sequence).
- **Fixtures:** `tests/file_io_pass` and `readln_no_alias_pass` use the
  one-call helpers; `fx/basic/val_edges_pass` became `try_parse_edges_pass`;
  `fx/diag/file_{param,return,field}_fail` are TYPE-002 class-2 fixtures and
  `file_global_helper_pass` passes a path; `fx/basic/upcase_whole_text_pass`
  is the backlog probe `upcase_text` (W4-45) moved into tests; probe
  `eof_always_true` (W5-29) is retired with `eof`; backend conformance
  `stdin_pipe` (W5-12) passes through `read_line` and is `pass`.
- **Replay:** the 33 archived programs that call a removed form (26 `itoa`,
  4 `copy`, one each `assign`, `val`, `mstreamfromstring`) are waived as one
  class in `tests/replay/WAIVED`.

## 2026-10-17-2

**`toon_parse(raw)` reads `raw`; a TOON getter can be passed to a Void fn.**
Two bug fixes. pscal-core moves to `9464b57`.

- **`toon_parse(raw)` parsed `raw`'s first literal (silent wrong).** The
  builtin-alias pre-pass kept a line-ordered table of `let raw: Text = "..."`
  bindings and inlined that literal into `toon_parse(raw)`. It ignored a later
  `raw = ...` (in `fx` too) and any parameter or local of the same name in a
  later function. So `let raw: Text = "{}"; raw = "{\"w\": 5}";` parsed `{}`,
  and a first value of `""` failed at run time with "input length is 0".
  The table is gone and `toon_parse` always reads the variable. A program
  that never reassigns the name prints the same as before. Fixture
  `tests/fx/basic/toon_parse_reassigned_pass`.
- **A Text, Real or Bool TOON getter passed straight to a Void fn compiles.**
  `shout(toon_get_text(root, "k"))`, where `shout` returns `Void`, was
  "Compiler Error: argument 1 to 'shout' expects type UNICODESTRING but got
  VOID." The engine had no return type for `toon_get_text`, `toon_get_text_or`,
  `toon_text_value`, `toon_type`, the Real getters, `toon_get_bool_or` and the
  other Bool getters, and a call statement checks arguments exactly
  (pscal-core `9464b57`). Fixture
  `tests/fx/basic/toon_getter_into_void_fn_pass`.

## 2026-10-17-1

**Open-ended slices; a tuple-return function can forward a same-typed tuple;
a nested `fn` is FUNC-001.** Owner-approved (2026-10-16) from the Qwen3.8
fine-tune's no-guide failures on `tasks_cs` / `tasks_hard_nontoon`. Front end
only: pscal-core stays at `632f4d1`, rea at `a0fae25`.

- **`xs[a..]` and `xs[..b]` (W4-35).** `queue = queue[1..];` was `[SYN-001]
  expected an expression after '..', found ']'`. An open end means
  `length(base)` and an open start means `0`, for arrays, `Text` and fields
  (`o.f[a..]`, `self.f[..n]`); `xs[n..]` is empty. A Text slice still clamps
  (D37d): `s[a..]` lowers to one `copy` with a count past any end, so a start
  at or past the end gives `""`. `xs[..]` (no bound) is SYN-001 with a hint to
  assign the array, and a `loop` range still needs both bounds: `loop i in
  a.. {` and `loop i in ..n {` now say so (SYN-001, hints name `a..length(xs)`,
  `xs[a..]` and `0..n`) instead of "expected an expression after '..'".
  Backlog probe `open_slice` moved to `tests/fx/lower/slice_open_w435_pass`.
- **A slice evaluates its base and bounds once.** The array lowering copies
  element by element and used to re-evaluate the base per element and the
  bounds per pass, so `made()[1..3]` called `made()` twice and printed its
  effect twice. A base that is not a plain variable/field/index chain, or that
  makes a call, now goes into a temp first; so does a bound that makes a call.
  Plain bases are unchanged (no extra copy).
- **A reversed array slice is ARR-003.** `xs[2..1]`, or `xs[4..]` on three
  elements, failed with the uncoded backend line "SetLength: array length must
  be non-negative."; it is now `[ARR-003] slice start 4 is past its end 3:
  ...` on stderr, exit 1. A start or stop past the end of a bounded slice was
  already the VM's ARR-003 and is unchanged.
- **Tuple forwarding (D53).** In a function returning `(A, B)`, `ret g(x);`
  where `g` returns `(A, B)`, and `ret t;` where `t` holds one (`let t = g();`,
  `let t: (A, B) = g();`), used to be `[TUP-001] a tuple-return function must
  return a tuple literal`. They are accepted: each tuple fn has its own record
  type, so the value is copied field by field into this fn's tuple return, and
  a tuple `@post` sees it. Recursive-descent parsers written by models do
  exactly this (`ret parseNumber(s, pos);`). What stays TUP-001 names the legal
  forms: a different tuple type ("this function returns (Int, Int), but the
  returned value is (Int, Text)") or any other value ("... a tuple literal
  `(...)`, a call to a function returning (Int, Int), or a variable holding
  one").
- **A `fn` inside a function body is FUNC-001 (D50, W6).** Models write
  `fn backtrack(row: Int) -> Void { ... }` inside `main` to capture locals
  (N-Queens, Dijkstra); it was `[SYN-001] expected ')' to close argument list`.
  It is now `[FUNC-001] functions cannot be declared inside another function`,
  hint "move it to the top level and pass the values it needs as parameters (or
  a record for shared mutable state)", at the inner `fn`. Nested functions stay
  out of the language. Surface registry `nested_fn` now holds.

Spec: G.FnDecl.3 is `@reject=FUNC-001` (was SYN-001); new G.Postfix.4 (open
slices), G.Postfix.5 (`xs[..]`), G.RetStmt.4 (forwarding), G.RetStmt.5 (a scalar
from a tuple fn) and G.Range.4 (`loop i in 1..`). Fixtures: `tests/fx/lower/`
`slice_open_{array,text,field,w435}_pass`, `tuple_forward_pass`;
`tests/fx/diag/` `slice_open_past_end_fail`, `slice_reversed_fail`,
`slice_no_bounds_fail`, `loop_open_{range,low}_fail`,
`tuple_forward_mismatch_fail`, `tuple_ret_scalar_fail`,
`nested_fn{,_block}_fail`. Guides: full, medium and small `2026-10-17-1`.

## 2026-10-16-5

**A copy of a nested array copies its rows, however they were built; ARR-001
flags a nested write; a `Text[]` element can be indexed by character.**
Reported against `2026-10-16-3` (aether `96f099f`) while writing 2-D DP
training data. Front end only: pscal-core stays at `632f4d1`, rea at `a0fae25`.

- **Nested copies are deep (owner decision 2026-10-16, ahead of the rest of
  D8).** Copying an `Int[][]` used to copy the outer array only. A row written
  as a literal is a static array and was copied with it; a row built by
  appending is a dynamic array and stayed shared. So whether a write through a
  copy reached the original depended on how the row was made:
  `fn poke(t: Int[][]) -> Int { t[0][0] = 77; ret 0; }` left `[lit]` alone and
  changed `[built]`, and `let b2: Int[][] = a2; b2[0][0] = 99;` changed `a2`
  only when its rows were appended. Every copy site now copies each row (each
  level of an `Int[][][]`): `let` and assignment, a call result, concatenation
  (`a + [[3]]`, `f + a`, `a + a`, `ret t + [...]`), slices (`a[0..1]`), record
  and array literals and appends (W4-47, which copied "at depth 1"), and
  `loop row in m` over an `Int[][][]`. At the call boundary a nested parameter
  is copied with its rows when the body writes through two indices
  (`t[r][c] = v`, also `val(s, t[r][c], code)` and the other builtins that
  write an argument); a parameter the body only reads keeps the top-level copy,
  so a read-only grid helper costs what it did. The cost is O(cells) per copy:
  a helper that writes `dp[i][j]` and returns `dp`, called 300 times on a
  150x150 grid, went from 0.33 s to 2.0 s (Debug build), because it used to
  write the caller's rows in place. Lowering: `buildArrayUnaliasStmtRank` and
  `aetherBodyWritesNested` in `src/aether/ast_lower.c`. The rest of D8 (V-strict
  turning ARR-001 into an error, or by-ref) is still pending.
- **ARR-001 covers a write through two indices.** `fn mark(seen: Bool[][], r:
  Int, c: Int) -> Void { seen[r][c] = true; }` used to work on a loop-built
  grid only because its rows were shared, and drew no warning; the write is now
  lost like any other write to an array parameter, and ARR-001 says so.
- **ARR-002 lets a `Text[]` element be indexed by character.** `let lines:
  Text[] = ["ab", "cd"]; println(lines[1][0]);` was rejected ("'lines' is
  declared 'Text[]', a one-dimensional array, but is indexed twice here"). The
  second index on a `Text[]` is character access, read or written; an `Int[]`
  indexed twice is still ARR-002.

Census: the replay lap (218 cases), every `.aether` program under
`components/aether/tests`, `examples/` and the umbrella's `Tests/` (1,003
programs, run against `2026-10-16-3` and this change, stdout and exit status)
and the specialization dataset gates: nothing changes except
`lower/lit_alias_depth1_pass`, which pinned the depth-1 copy and is now
`lower/lit_alias_deep_pass` (`99 2 97 98` → `1 2 3 4`). Nine other programs
differ between runs of the old binary too (random, wall-clock, `par` order).

Docs: the full guide drops its interim caveat that appended rows stay shared on
copy, and its ARR-001 and ARR-002 entries name the nested write and the `Text[]`
case (full guide `2026-10-16-3`; medium and small state only the value-copy
rule, which now holds for every row).

Fixtures: `lower/nested_copy_param_pass`, `lower/nested_copy_sites_pass`,
`lower/lit_alias_deep_pass`, `diag/arr001_nested_write_warn_pass`,
`diag/text_array_char_index_pass`.

## 2026-10-16-4

**A self-append sees the array before it grows, a function named like a builtin
is the one called, and `new Int[n]` is a compile-time error.** Reported against
`2026-10-16-3` (aether `96f099f`). Needs pscal-core `632f4d1` (a user routine
keeps its own parameter modes); rea stays at `a0fae25`.

- **Silent wrong result: the appended element saw the grown array.** `t = t +
  [length(t)]` stored 2 for a one-element `t`, and `s = s + [s[length(s) - 1]]`
  appended 0, not the last element: the append grows the target first and then
  evaluates the element into the new slot. So the prefix-sum idiom `sums = sums
  + [sums[length(sums) - 1] + x]` over 4, 0, 12 gave `0 4 0 12`, not `0 4 4 16`,
  with exit 0. An element that reads the target's variable, or makes a call, is
  now evaluated into a temp before any append step (and before the copy in `b =
  a + [..b..]`); this covers fields (`o.xs = o.xs + [..]`), rows (`g[0] = g[0] +
  [..]`) and chains (`c = c + [length(c)] + [length(c)]` appends the old length
  twice). An element that does neither (`xs = xs + [i * 2]`) lowers as before.
- **A function named like a builtin.** `fn rename(xs: Int[]) -> Void` called as
  the statement `rename(a);` failed with "SetLength expects a string or dynamic
  array target" (exit 1): the compiler passed `a` by address, as the builtin's
  file parameter is. The same held for `inc`, `dec`, `close`, `reset`,
  `rewrite`, `append`, `assign`, `erase`, `read`, `readln`, `eof`, `readkey`,
  `dispose`, `blockread`, `getdate`, `gettime` and `getmousestate`. The engine's
  table of builtin VAR parameters now applies only when the call reaches the
  builtin, so the user function is called with its own parameter modes. A user
  `fn pow(b: Int, e: Int) -> Int` (or `sqrt`, `sin`, `exp`, ...) no longer draws
  the NARROW-001 warning meant for the Real-valued builtin.
- **NAME-001 for a builtin the compiler handles by name.** A function named
  `print`, `println`, `printf`, `write`, `writeln`, `assignfile`, `closefile`,
  `createthread`, `waitforthread`, `lock`, `unlock`, `destroy`, `mutex`,
  `rcmutex` or one of four `yyjson*` predicates, or like a TOON or memory-stream
  getter the type checks read by name (`toon_get_text`, `toon_key`,
  `mstreamcreate`, ...), is `[NAME-001] a function named 'X' collides with the
  builtin `X``. These compiled before and failed far from the cause: `printf`
  silently returned 0, `lock(xs)` was "Mutex id must be integer", and
  `toon_get_text` was a TYPE-001 against the builtin's return type. A method of
  any of these names is unaffected.
- **`new Int[4]` is SYN-001.** It compiled as `(new Int)[4]` and failed at run
  time with the uncoded `VM Error: Pointer does not point to an array for
  element access`. It is now `[SYN-001] `new Int[...]`: Aether has no sized array
  constructor`, with a hint to start from `[]` and grow the row in a loop.

Guides: the full guide is `2026-10-16-2` (the NAME-001 and SYN-001 lines);
medium and small are unchanged.

Fixtures: `lower/self_append_reads_target_pass`, `diag/new_sized_array_fail`,
`names/builtin_named_fn_pass`, `names/builtin_handled_by_name_fail`,
`names/toon_builtin_named_fn_fail`.

## 2026-10-16-3

**Two TOON false positives are gone, and the `_or` getters and `toon_len` do
what the guides say.** Reported against `2026-10-15-2`. Needs pscal-core
`e48ce37` (the native `_or` getters, `toon_len` on an absent node); rea
stays at `bdbf9ce`.

- **A field named like a TOON handle.** With a `ToonNode` local `orders` in
  scope, `b.orders = b.orders + 1` was `[TOON-001] opaque TOON handle 'orders'
  cannot be used in arithmetic expressions`; a `Text` local of the same name
  compiled. A name right after `.` is a field and is no longer looked up as a
  handle; `0..orders` is still a range bound, and a bare `orders` in the same
  expression is still TOON-001 (reported once, not twice).
- **A scalar getter inside a larger expression.** `let v: Real =
  toon_int_value(cell) * 1.0;`, `let big: Bool = toon_int_value(cell) > 2;` and
  `let c: Real = toon_get_int_or(root, "k", 0) * 1.0;` were `[TYPE-001] binding
  for 'v' must use Int when initialized from 'toon_int_value'`: the check read
  the first identifier on the right, not the whole expression. It now applies
  only when the getter call is the whole right-hand side; anything else is typed
  by the engine like any other expression. An Int getter also initializes or
  assigns a `Real` binding (`let w: Real = toon_int_value(cell);`, `r =
  toon_int_value(cell);`), as `let x: Real = n;` with `n: Int` already did. A
  `Text` or `Bool` binding from an Int getter is still TYPE-001.
- **`_or` getters fall back on null and on a wrong type.** `toon_get_int_or`,
  `toon_get_text_or`, `toon_get_real_or` and `toon_get_bool_or` returned the
  type's zero value when the key was present but null or of another type
  (`toon_get_int_or(root, "b", -1)` with `b: 2.5` was 0; `toon_get_text_or(root,
  "a", "fb")` with `a: 3` was `""`). They now return the fallback for a missing
  key, a null and a wrong-typed value alike; an Int still satisfies
  `toon_get_real_or`, and an Int fallback to it is a Real (`2.000000`, it printed
  `2`). Each lowers to one native call (`YyjsonGet{String,Int,Number,Bool}Or`)
  instead of `YyjsonHasKey(...) ? Getter(YyjsonGetKey(...)) : fallback`, so it
  resolves the key once and allocates no node handle.
- **`toon_len` on an absent node is 0.** `toon_len(toon_key(root, "zzz"))`, a
  dotted miss and `toon_at` past the end returned -1; they now return 0, as a
  null node does and as the guides' NEST-001 paragraph says. This closes
  W5-09: the backend conformance probe `toon_len_absent` is now `pass`.

Docs: `mstreamloadfromfile` is `-> Bool` in the builtin registry and the full
guide's appendix (the runtime always returned Bool); `toon_null_value` is noted
as Bool. Guides (their own stamps): full, medium and small are
`2026-10-16-1` (the `_or` rule; medium and small pay for it with cuts).

Fixtures: `diag/toon_handle_field_name_pass`, `diag/toon_handle_beside_field_fail`,
`diag/scalar_call_in_expr_pass`, `basic/toon_or_fallback_pass`.

## 2026-10-16-2

**`val` gives the same answer on every platform.** On Linux, `val("", n, code)`
reported a clean parse (`n = 0`, `code = 0`), while macOS reported `code 1` and
left `n` alone, as the guide says. The builtin read success from libc's
`strtoll`/`strtod` error reporting, which differs between glibc and Apple's
libc. A checked parse therefore accepted the empty string on the Linux graders,
and the reference for `tasks_frontier:val_checked_ledger` failed there.
pscal-core `08e2941` now checks the syntax itself, with Pascal `Val` semantics:

- `code` is 0 on success. Otherwise it is the 1-based position of the first bad
  character, or one past the end when the text stops early: `""` → 1, `"-"` →
  2, `"  "` → 3, `"1e"` → 3. `n` is left unchanged.
- Leading blanks and tabs are skipped. Anything after the number is an error,
  including trailing blanks.
- An `Int` overflow reports the digit that leaves the range (it reported one
  past the end).
- A `Real` target still accepts `inf`, `infinity` and `nan`. It now rejects hex
  floats (`"0x1p3"` → 2), and `"1e-400"` parses to 0 instead of failing.
- `""` into a `Real` is now an error on macOS too; it used to give `0.0` with
  `code 0`.

Programs that stay on the documented cases (the guide's table) print the same
output on macOS as before. Needs pscal-core `08e2941`; rea stays at `bdbf9ce`.
Fixture: `tests/fx/basic/val_edges_pass`.

## 2026-10-16-1

**`toon` is an ordinary name, and three TOON/MStream diagnostics name the real
helper.** The Qwen3.8-27B fine-tune pilot (2026-10-15) tripped on all three.
Needs rea `bdbf9ce`; pscal-core stays at `2cb751d`.

- **`toon` as a name.** Any `toon:` followed by whitespace was taken for the
  start of an embedded TOON block, so `fn count(toon: Int)`, `let toon: Int = 3;`
  and `Box { toon: 1 }` failed with an uncoded `Aether TOON parser error: only
  whitespace or comments may follow 'toon:'` — at line 1, because the block
  pass never counted the lines before a marker. A block marker now has to end
  its line (a `//` comment may follow); `toon:` with code after it is a name and
  compiles. After `=` it is still a marker, so inline TOON content
  (`let p: Text = toon: a: 1`) keeps that error, now `[SYN-001]` at the right
  line with a hint, as is `'toon:' must be followed by an indented TOON block`.
- **One-argument field getter.** `toon_get_text(node)` (likewise `_int`,
  `_real`, `_bool`) is still `[BUILT-002]`, but its hint now names the node-value
  accessor, `toon_text_value(node)`, instead of the `_or` fallback form: one
  argument almost always means an array element read with a field getter.
- **Invented helper names.** `[SCOPE-001] identifier 'x' not in scope.` is
  followed by `hint: did you mean ...?` for the common wrong guesses:
  `toon_get_root` → `toon_root`, `toon_get_key` → `toon_key`, `toon_get_at` →
  `toon_at`, `toon_get_str` → `toon_get_text`, the bare `toon_int`/`toon_text`/
  `toon_bool`/`toon_real` → the `_value` accessors, `toon_length` → `toon_len`,
  `has_toon_parser` → `has_toon`, `yyjson_parse_file` → `toon_parse_file`, and
  `mstream_new`/`mstream_create` (and the underscored spellings of the other
  MStream helpers) → `mstreamcreate` and friends. The table is
  `aetherUnknownIdentifierHint` (`diagnostics.c`); rea prints it through its new
  `unknownIdentifierHint` front-end hook. The diagnostic's first line is
  unchanged.

## 2026-10-15-2

**A broken contract is coded CON-001, on stderr.** A failed `@pre` or `@post`
printed `Aether @pre failed in f` as an ordinary line on **stdout**, with no code,
and exited 1. A harness diffing stdout read it as wrong output, and nothing tied
it to a guide section. It now prints `[CON-001] Aether @pre failed in f` (or
`@post`) to **stderr** and still exits 1; stdout carries only what the program
printed before the failure. The guard's `writeln` targets the VM's `stderr` file
(`buildContractGuard`). All three guides gain a CON-001 repair bullet. Front end
only; the pins stay at pscal-core `2cb751d` and rea `b1320cf`.

## 2026-10-15-1

**A foreach over a field compiles; a slice in a loop condition is rebuilt every
pass.** `loop x in o.items` was `[TYPE-001] cannot infer the type of the
collection`, and the full guide told models to bind the field to a typed local
first. An array slice or a record literal in a loop condition was built once,
before the loop, so `loop total(xs[i..n]) > 5 { i = i + 1; }` never ended. Front
end only; the pins stay at pscal-core `2cb751d` and rea `b1320cf`. Outside the
L-series: two defects, shipped together.

- **Foreach over a field.** `loop x in o.items` (and `o.inner.f`, `self.f` in a
  method or an extension method, `items[i].f`, a Text or String field, a row of a
  2-D field, a method called on a field) is typed the way a slice's base is and
  loops. Binding the field to a typed local first still works. An unknown field is
  `FIELD-002`; a bare field name in a method is `TYPE-001` with a hint to write
  `loop v in self.f`. A tuple item and a field of a type from a `use`d module still
  need the typed local.
- **Slices and record literals in conditions.** An array slice or a record literal
  in a loop condition (`loop`, `loop while`, `while`) or in a range loop's upper
  bound is now rebuilt before every test. In the right operand of `&&` / `||`, a
  branch of `?:` or an if-expression, or an `else if` condition it is built only
  when that part is evaluated, so `n <= length(xs) && total(xs[0..n]) > 0` is
  false instead of an `ARR-003` out-of-bounds stop.
- **Range upper bound.** A range loop re-reads its upper bound before every pass,
  with or without a slice in it, and a slice there now follows that rule. Backlog
  W4-33 records the re-read as the defect to fix: whoever makes the bound evaluate
  once must move the bound's hoists back ahead of the loop with it (the
  `aetherTakePendingHoists` call in `parseLoopRange`).

Guide: the full guide is `2026-10-15-1` (a field is a loop collection); medium and
small are unchanged.

Fixtures: `lower/foreach_field_pass`, `lower/slice_in_condition_pass`,
`diag/foreach_{unknown,bare}_field_fail`.

## 2026-10-13-1

**A slice of a field compiles.** `o.f[a..b]`, a nested field, `self.f[a..b]` in a
method or an extension method, a field of an array element (`items[i].tags[0..2]`),
a row of a 2-D field and the result of a method called on a field were all
`[SCOPE-001] identifier '__aether_slice_0' not in scope`: the slice's hoisted
temporary was declared without a type whenever its base was reached through a
record, and the resolver then refused it. Found on the B0 baseline boards, where
it cost first attempts in three model families (`hard2_expr_eval`,
`hard2_heap_sort`). Front end only; the pins stay at pscal-core `2cb751d` and rea
`b1320cf`. Outside the L-series: one defect, shipped on its own.

- **Typing.** The parser records each field's declared type; a slice base that is
  a field, a field of an element, or a method result on such a receiver takes its
  type from there. A slice of a Text field lowers to `copy` as a Text local does.
  Let-inference for other expressions is unchanged.
- **Diagnostics.** A slice the parser cannot type is `TYPE-001` at the slice
  (tuple item `t.0[a..b]`, a field of a record type declared in a `use`d module, a
  bare field name inside a method, with a hint to write `self.f[a..b]`), never an
  internal name. An unknown field is `FIELD-002`; a slice of a non-array is
  `TYPE-001` (it was an uncoded run-time error); an array slice inside `@pre` /
  `@post` is `ANN-001`.
- **Also changed:** a local declared `String` and sliced now behaves as a `Text`
  (it died at run time with "Cannot assign ARRAY to string").

Fixtures: `lower/slice_of_field_pass`, `diag/slice_{untyped_base,non_array,unknown_field,bare_field,in_contract}_fail`.

Replay (hard_nontoon first attempts of the B0 baseline, 116 attempts, against
2026-10-06-1): pass 53 -> 61; the 9 that move are `hard2_expr_eval` (8) and
`hard2_heap_sort` (1), all from the SCOPE-001 above; nothing that passed on L1
fails. One stored repair attempt moves from that SCOPE-001 to a wrong answer: its
own range drops two elements per step (`xs[0..n - 2]`), which the compile error
had been hiding.

Known and not fixed here: a slice in a `loop` condition is evaluated once, before
the loop; a call used as a slice base is called once per element copied.

## 2026-10-08-1

**Release L1 (front end batch A, with batch B items W4-19, W4-22, W4-25, W4-32 and
W4-47): the wrong priors models bring become coded errors, and several silent
behaviours stop being silent.** Placeholders in `println`, methods on builtin
types, `//` as division, chained comparisons, printing an array, `int()` of Text,
case-insensitive name collisions, a `fn main` that never runs and unterminated
strings all used to compile; most printed something plausible and exited 0. Each
is now a coded error whose hint names the Aether form. No engine change: the pins
stay at pscal-core `2cb751d` and rea `b1320cf`. Not in this release, because their
decisions wait on measurement: rejecting discarded values and definite-return
analysis (W4-03/W4-04, D39) and the `/` rule (W8-13, D4).

### Entry points and bindings

- **The entry-point rule (D16, ENTRY-001).** `fx { println("top"); } fn main() -> Void { ... }`
  printed `top` and skipped main with exit 0; it is now `[ENTRY-001] fn main will not
  run: this file also has top-level statements`. A file with nothing to run (no main
  and no statements, only comments, or empty) and `fn main(args: Text[])` /
  `fn main() -> Text` are ENTRY-001 too. Script mode (statements and no main), an
  explicit `main();` call and a file that declares a `mod` stay legal (W4-05).
- **A file-scope `let` with a non-literal initializer is in scope again.**
  `let xs: Int[] = mk();` beside `fn main` was `[SCOPE-001] identifier 'xs' not in
  scope` at every use since the 671882a pin; it now works, as do a file-scope record
  literal and a file-scope `let (a, b) = pair();`, which ran nothing (W4-06).
- **A main-program `let n: Int = 3.7;`** truncates with its NARROW-001 warning, as in
  a fn, instead of aborting with an uncoded `Cannot assign REAL to INT64`. `t = r;`
  from a Real binding is a NARROW-001 warning, not TYPE-001, and Int into a Real is
  accepted (W4-08).
- **`let n: Int = Int(x);`** (and `Real(...)`, `Bool(...)`) compiles; it was
  SCOPE-001. `fn __init__` in a type is `[SYN-001] '__init__' is not a constructor`
  naming `new T { field: value }`; it compiled as a method nothing called (W4-10).
- **An unterminated string literal is SYN-001.** `"abc;` printed `abc` with the `;`
  swallowed, `"C:\data\";` printed `C:\data"`, and a raw newline inside a literal was
  reported as SCOPE-001 on the next line (W4-13).
- **TOON Bool accessors print `true`/`false`** and are real Bools in `-> Bool` returns
  and Bool[] literals; they printed `1`/`0` (W4-09).

### Names and parsing

- **No more "Undefined global variable" from wrapped code.** Wrapping a `let` or a
  `let (a, b) =` before its initializer compiled clean and failed at run time; two
  destructures, inline-object calls or concat returns on one line collided.
  Synthesized temps now share their declaration's line and take the parse serial.
  The reformat-invariance known list loses every "Undefined global" pair (W7-04).
- **A contract clause is one whole expression.** `@pre x > 0, x < 100`, `@post a b`
  and `@pre v in 0..100` enforced only their first part; they are ANN-001 with a fix
  hint (W7-09).
- **Comparisons do not chain (D32).** `0 <= i < n`, `a == b == c`, `a < b == c` and an
  unparenthesised `not a == b` are PREC-001; `18 <= age < 65` computed
  `(18 <= age) < 65`. Parenthesised forms are unchanged (W4-15).
- **Methods no longer hijack builtins or free functions.** `f(obj)` calls a method
  only for an extension method; a function or method named `length`, `setlength`,
  `copy` or `halt`, and any identifier starting with `__`, is NAME-001 (W4-12).
- **NAME-001 ignores case and covers more scopes (D17).** `let limit` beside
  `const LIMIT` overwrote the const; a parameter `limit` answered to `LIMIT`; a loop
  variable named like a visible `let` left the `let` at 0. Each, and a local or
  parameter reusing a top-level or imported const or `let`, is NAME-001. Interim:
  `let s = trim(s)` with an outer `s` is NAME-001 until the engine compiles the
  initializer before the slot (W4-22). This reverses `tests/scoped_bindings_pass`.

### Wrong priors

- **FMT-001: no placeholders (D48).** `println("{} items", n)`, `{name}`, `{0}`,
  `{:.2}`, `${}` and `%d`/`%.2f` with more arguments printed the placeholder
  literally; they are compile errors naming `println("n = ", n)` and
  `formatfloat(x, 2)`. `f"..."` is FMT-001 instead of SYN-001 (W6-04).
- **`//` is never an operator (D45).** It always starts a comment. Directly after an
  expression, `// 2` or `// (` is error DIV-002 and other expression-shaped text a
  DIV-002 warning; `x // 2;` used to divide while the same line without `;` was a
  comment (W8-14).
- **Printing an array and `int()` of Text are TYPE-001 (D14).** An array argument to
  print/println printed `ARRAY(dims:1,...)`; `int(Text)` was 0. The hints name the
  element loop, `parse_int`/`parse_float` and `ord`. Reverses the 2026-07-19
  docs-only decision (W8-15).
- **A statically Real value into `%`, `div`, `shl`/`shr`, `int_to_text`, `chr`,
  `copy` or a Text index is TYPE-001**; these stopped with uncoded VM errors. A Real
  array index still truncates, pending the `/` decision (W4-19).
- **A `File` cannot be a parameter, return value, record field or copied binding**
  until File copies are reference-counted; it crashed with rc 139 or corrupted the
  heap (D34, W4-32).
- **Methods on builtin types (D7, D21).** `xs.push`, `.size()`, `s.contains`,
  `n.toString()`, `s.toUpper()` and `t.pos(x)` are SCOPE-001 naming the Aether form;
  they were codegen errors without a file, run-time "Undefined global" errors or
  silently wrong output. `xs.length` / `s.length` lower to `length(...)`; builtins
  whose first argument is the receiver keep working (`s.trim()`) (W6-05).
- **The TYPE-001 "cannot infer" hint names the initializer's type** (`Text[]`,
  `Real`, ...), never `let x: Int` for an array (D15, W6-06; inferring homogeneous
  array literals stays scheduled for L2).
- **Tuple annotations (D53).** `let t: (Int, Text) = f();` is accepted when it matches
  the called tuple fn. A mismatched annotation (also on destructuring, which used to
  swap fields silently), a tuple parameter, field or array element, and `(a, b) =
  f();` are TUP-001 (W4-25).

### Arrays in literals

- **An array placed in a record literal's field or an array literal's element is a
  copy (W4-47).** `new Box { data: xs }`, `Box { data: xs }`, `[xs]`, `g = g + [xs]`,
  `ret [xs]` and `f(new Box { data: xs })` used to share storage with an `xs` built by
  appending, so a later `b.data[0] = 99` silently changed `xs` (a literal-built `xs`
  was unaffected). They now copy as `x = xs` already did, one level deep: the rows
  of an `Int[][]` placed in a field stay shared with the source's rows, as in
  assignment. Field-to-field assignment (`b.data = c.data`) still aliases; it needs
  the typed pass and is tracked for L2.

Census: every program in tests/, examples/ and the umbrella's corpus candidates was
compared on its AST and diagnostics, exit status and stdout against b1a8bed, item by
item. The only changes outside the new fixtures are the ones each item names, plus
four corpus programs: two whose golden output was an array pointer dump (already
non-canonical), `09_linked_list` (a `length()` method, NAME-001) and
`61_module_const_import_quoted` (a local `greeting` beside an imported `Greeting`,
NAME-001). The umbrella re-records or renames them. The 218 frozen replay programs
are unchanged. The reformat-invariance known list falls from 90 to 62 entries.

## 2026-10-07-1

**Release L0 (front end batch A, pscal-core core-0, rea r-0): eight silent-wrong
or crashing behaviours fixed. A nested `continue` advances only its own loop,
a missing operand is `[SYN-001]`, `exit(n)` ends the program, `Int` arithmetic
from literals no longer wraps at 32 bits, array indexing no longer leaks, a
`println` from a `par` branch is never torn mid-line, `readln` writes no escape
into piped output, and a zero-argument record call assigned to an lvalue is a
call.** Every fix has a fixture; the gate log is in the pin commit.

### Front end

**A nested `continue` advances only its own loop** (`tests/loop_nested_continue_pass.aether`).
The range/foreach lowering puts the counter step before each `continue`. It
also reached into inner loops that were already lowered, so an inner
`continue` stepped every enclosing `loop i in a..b` / `loop x in xs` counter,
with exit 0:

```
loop i in 0..3 { loop j in 0..3 { if j == 1 { continue; } print("(", i, ",", j, ")"); } }
```

printed `(0,0)(1,2)(2,0)(3,2)` and now prints `(0,0)(0,2)(1,0)(1,2)(2,0)(2,2)`.
A `continue` in a `loop cond { }` nested in a range loop was hit the same way.
8-neighbour counts, pair loops and Life were silently wrong. All three guides
already state the correct semantics. Rea had the same rewriter and the same
bug; it is fixed in r-0 (below).

**A missing operand or index is `[SYN-001]`** (`tests/dangling_operand_fail.aether`,
`tests/array_empty_index_fail.aether`, `tests/param_list_single_error_fail.aether`).
An operator with nothing after it used to compile into a program with a hole
in it and exit 0. `if x == { ... }` ran neither branch, `ret x + ;` returned
nil from a `-> Int` function, `println(x + )` printed a blank line,
`let a: Int = xs[];` read whatever value was evaluated just before it, and
`println(xs[1..])` dropped its argument. Each is now
`[SYN-001] Aether parser error: expected an expression after '+', found ';'.`
The `xs[]` case says "empty index `[]`", and adds "to append, write
`xs = xs + [v];`" when an assignment follows. A bad parameter list now reports
one error; the false "functions must declare an explicit return type" that
followed it, even when the signature had `-> Int`, is gone. No program that
compiled correctly before is affected.

**`exit(n)` ends the program with status n, and an entry `fn main() -> Int`
sets the exit status** (`tests/exit_in_helper_status_pass.aether`,
`tests/main_returns_int_status_pass.aether`, `tests/user_fn_named_exit_pass.aether`,
`tests/exit_no_arg_pass.aether`). `exit` reached the backend's Pascal
`Exit(value)`, which returns from the enclosing function, so in a helper the
program carried on:

```
fn check(n: Int) -> Int { if n < 0 { fx { println("bad"); exit(1); } } ret n; }
```

printed bad, then 1, then the rest of the program, and exited 0. In a
`-> Bool` function exit returned true, in a `Text` function it was a type
error, and in a `Void` function an uncoded error. `exit` is now an alias of
`halt` (still fx). `fn main() -> Int { ret 2; }` now exits 2; it used to exit
0. A user's own `fn exit`, or any user function named like an aliased builtin
(`fn sleep(n: Int) -> Int` used to fail with "Built-in procedure 'delay'
cannot be used as a function"), is called as written.

### Engine

pscal-core core-0 (`b801f63`..`2cb751d`) and rea r-0 (`b1320cf`):

- **Indexing an array no longer leaks** (conformance `leak_guard`). Every
  element read or write allocated an ArrayObj that only the Pascal
  pointer-to-array path ever freed: 8e6 reads peaked at about 650 MB and now
  at 3 MB.
- **`Int` arithmetic on literal-derived values no longer wraps at 32 bits**
  (conformance `int64_literal`, `int64_overflow_trap`; `tests/recursion_pass.aether`
  now computes `factorial(20)`). An INT32 result that does not fit widens to
  INT64: `fact(20)` printed -2102132736 and now prints 2432902008176640000,
  `30*24*60*60*1000` is 2592000000, and `fact(25)` is a runtime integer
  overflow with exit 1 instead of 2076180480 with exit 0. `parse_int` past
  2^31 and `<<` still wrap (`int64_paths`, release L1). A store into a
  narrower Pascal or CLike variable still truncates there; only unstored
  intermediates change (D19 probes).
- **A `println` from a `par` branch is never torn mid-line**
  (`tests/par_stdout_lines_pass.aether`, now gating). One `write`/`writeln`
  call holds the stream lock from its first argument through the newline.
  Line order between branches is still unspecified.
- **`readln` from stdin no longer writes a cursor escape into piped or
  redirected output** (conformance `stdin_pipe_no_escape`). Piped output began
  with `ESC[?25h`. Leading-whitespace stripping and the 1023-byte line split
  are still open (`stdin_pipe`, release L1).
- **A zero-argument record- or tuple-returning call assigned to an existing
  variable, field or array element is a call** (conformance
  `zeroarg_record_call`). `r = mk();` stored `mk`'s address, and the next field
  read failed with "Cannot access field on a non-record", exit 1.
- **Rea: a `continue` in a nested loop runs only its own loop's step.**

Pin gate (pscal-core `2cb751d`, rea `b1320cf`): build, conformance, `tests/run.sh` uncached and on a cold and warm cache, rea's suite, the umbrella suites, the D19 probes and an AddressSanitizer lap all pass. Corpus A/B of the engine change over the umbrella's 748 corpus candidates: 735 compared, 0 differences (13 nondeterministic left out). D19 is settled ungated: only unstored Pascal and CLike intermediates moved, and every Pascal and CLike golden passes.
Lane census of the front-end changes over tests, examples, corpus candidates
and benchmark sources: the only program whose behaviour changes outside the
new fixtures is corpus `22_game_of_life_random` (its neighbour count uses a
nested `continue`), re-recorded in the umbrella. Deletion sweep (every single-token deletion of the test and example seeds that did not already fail with a code): all 67 deletions that left an operator without an operand and ran silently wrong now fail with `[SYN-001]`, and 37 that failed uncoded or crashed are now coded too; the 53 the sweep also flagged leave a valid expression (`n * f(x)` becomes `n * (x)`).

## 2026-10-06-1

**Raw sockets are effects, and the sandbox reaches builtins run on a thread.
A `socket*` call outside `fx` is now `FX-001`, a `@pure` function may no
longer open a socket, and `--deny net` now stops sockets and a network
builtin handed to `threadpoolsubmit` / `task_spawn`.**

The 13 socket builtins (`socketcreate`, `socketbind`, `socketbindaddr`,
`socketlisten`, `socketaccept`, `socketconnect`, `socketsend`,
`socketreceive`, `socketpoll`, `socketclose`, `socketsetblocking`,
`socketpeeraddr`, `socketlasterror`) had no effect classification in
pscal-core, so every check that reads it treated them as pure. All three
guides already listed `socket*` as effectful; the compiler did not agree:

```
@pure
fn openSocket() -> Int {
    let s: Int = socketcreate(0);   // compiled, and returned a live handle
    ret s;
}
```

and `aether --deny net,proc` let a program create, bind and listen on a
socket with exit 0, while `dnslookup` under the same flag was denied. The
benchmark harness runs model-written programs with `--sandbox-deny net,proc`,
so its network sandbox had the same hole.

They are now network effects like `dnslookup` and the `http*` family
(pscal-core `fb2cf14`). A program that already called sockets inside `fx`, as
the guides teach, is unaffected. One that called them outside `fx` now gets
`[FX-001] Aether effect error: call to 'socketcreate' requires an fx block.`,
and the `@pure` example above also gets `[ANN-001] Aether purity error: pure
function 'openSocket' cannot call effectful builtin 'socketcreate'.`
`builtin_info(...)` and `builtins_json(true)` now report `"effectful": true`
for all 13, and the generated builtin appendix in the full guide marks them
*fx*. `--fx-record` / `--fx-replay` are unchanged: sockets stay out of the
journal and run live on replay, as before.

A second route around `--deny` went through threads (pscal-core `607a4e8`). A
builtin started with `threadpoolsubmit` / `threadspawnbuiltin`, or through
the `task_spawn` / `task_queue` aliases, runs its handler on the worker
without passing the sandbox, so

```
let t: Int = threadpoolsubmit("dnslookup", "localhost");
```

printed `127.0.0.1` under `--deny net,proc` (the raw name was unclassified, so
`--deny proc` missed it too), and `task_spawn("dnslookup", ...)` did the same
under `--deny net`. The target builtin is now checked against the deny list
before the job is queued, and the raw spellings `threadpoolsubmit`,
`threadgetresult`, `threadgetstatus`, `threadcancel`, `threadlookup`,
`threadpause`, `threadresume`, `threadsetname`, `threadstats` and
`threadstatsjson` are effects like their `thread_*` aliases, so outside `fx`
they are now `FX-001`. `par` is unaffected.

## 2026-09-23-1

**A top-level `let` initializes where it stands. Every top-level `let` used to
run its initializer before the program's first statement, so a `let` read the
globals above it as they were before any statement had assigned them.**

The parser filed each top-level `let` with the declarations (functions, types,
consts) rather than with the statements around it, and the backend emitted the
declarations' initializers as one block ahead of the program body. In

```
let a: Int = 1;
a = 5;
let b: Int = a;
```

`b` came out 1, not 5. The same happened after a loop (`let captured = total;`
read `total` before the loop ran) and with records (`let other: Node = head;`
bound whatever `head` held before it was reassigned).

A top-level `let` now stays among the statements, and its initializer runs in
source order. Its binding is still hoisted: the backend defines every global's
slot before any code runs, so a `fn` can read or assign a global declared
below it, exactly as before. A file made of `let`s and a `fn main` still gets
the implicit `main()` call; the `let`s are declarations, not top-level
statements.

Rea had the same bug and gets the same fix (rea `parseRea`, pscal-core
`hoistStatementGlobalSlots`). Pascal (`var` sections precede `begin`) and CLike
(no top-level statements) never interleave the two and are unaffected.

## 2026-09-22-1

**A `use`d file's own `main()` no longer runs, and no longer stops the
importer's top level from running. An importer's globals used to read as
undefined whenever the file it `use`d declared a `main`.**

A file written to run on its own as well as to be `use`d declares a top-level
`fn main` for its self-test. When `use`d, its `main` was already kept from
becoming the program's entry point, but its call to `main` still ran as
module initialisation: the implicit one the parser adds to a file with no
top-level statements, or an explicit `main();`. That call bound to the
importer's `main` by bare name. Codegen then compiled that body on the spot
with no JUMP around it, so the program's top level ran into it and left
through its `ret`. The importer's `main` ran once and the output could look
right, but everything else in the importer's top level was skipped,
including the prologue that defines its globals. A global read in `main`
failed with `Undefined global variable`.

A `use`d file's call to `main()` is now dropped: its `main` is for running the
file on its own. Other top-level statements still run as module
initialisation. Separately, the shared backend now jumps over a routine it
compiles at a top-level call site, so no other call can make the top level run
into a routine body. Rea's parser gets the same change, since `#import` had
the same bug.

The load-time verifier found this. It now follows control flow from each entry
point across the whole chunk (pscal-core), and it rejected the cached bytecode
of `tests/module_imported_main_not_entry_point_pass.aether` for a top-level
JUMP into a routine body.

## 2026-09-05-1

**Loops iterate collections and step; the word operators exist; the shared
lexer no longer reserves other languages' words; arrays compare structurally;
TYPE-002 catches Pascal's scalar names.** Six language changes, each a construct
a model reached for and the language rejected (`docs/ideas_and_todo.md` carries
the traces):

- **`loop NAME in COLLECTION { }`** (also spelled `for`) iterates an array
  (`T[]`), a `Text` (one character at a time) or a TOON array node
  (`ToonNode`). The element is bound at the top of every iteration with the
  collection's element type, so `item.field` and `let x = item;` infer inside
  the body; a row of a nested array binds by value (the same un-alias step
  `let row: Int[] = table[i]` gets); `continue` advances; a call-valued or
  sliced collection is evaluated once. A non-collection is a coded `SYN-001`
  ("cannot iterate over a value of type Int"); an un-inferable one is
  `TYPE-001`. Lowering: `parseForeach` in `src/aether/ast_parser.c`, the same
  index-loop shape the range form emits.
- **`loop i in a..b step n`.** A literal step is inlined and its sign picks the
  comparison (`step -1` counts down with `i > b`); any other step is evaluated
  once before the loop and tested at run time in both directions; a literal
  `step 0` is rejected. `continue` still applies the step. The range variable
  is now registered in the parser's inference table as an `Int`, so
  `let s = i;` inside a range loop infers (it used to be a TYPE-001).
- **`and`, `or`, `not`** are exact synonyms of `&&`, `||`, `!` at the same
  precedence. They used to surface as `[SCOPE-001] identifier 'and' not in
  scope`.
- **The shared-lexer leak is closed.** rea's lexer reserves about 48 words and
  Aether used fewer than half. The rest -- `join`, `spawn`, `match`, `class`,
  `case`, `default`, `switch`, `try`, `catch`, `throw`, `super`, `extends`,
  `alias`, `module`, `import`, `do`, `return`, `my`, the operator word `mul`,
  and the lowercase type names `int`, `text`, `word`, `byte`, `char`, `str`,
  `bool`, `float`, `void`, `mstream` -- are demoted to ordinary identifiers at
  the token boundary (`aetherDemoteForeignKeyword`), so `let join: Int`, a
  field named `word` or `text`, and a method named `match` all work. The
  reserved set is now exactly Aether's own: its keywords and the operator
  words `div mod xor and or not`. Foreign *statement* keywords are still
  rejected, by text, at statement start, and now with a hint naming the
  Aether form (`'return' is not Aether syntax` / `Aether returns with ret`):
  `return`, `var`, `def`, `func`, `class`, `struct`, `import`, `elif`,
  `foreach` always; `match`, `switch`, `case`, `try`, `catch`, `throw`, `do`
  only when the next token cannot continue an expression statement, so
  `match = true;` stays a plain assignment. The `reserved_*` fixtures use
  `for` and `div` where they used `word` and `mul`.
- **`xs == ys` / `xs != ys` on arrays** compare structurally -- same rank and
  bounds, elements pairwise equal, nested arrays recursing, records by
  identity -- instead of dying with the uncoded "Operands not comparable"
  (pscal-core `src/vm/vm.c`, `pscalArraysDeepEqual`; ordering operators on
  arrays stay an error). This is a shared-VM change and benefits every front
  end; rea's own suite passes against it.
- **TYPE-002 completed.** `Char`, `Byte`, `Word`, `Str` and lowercase
  spellings such as `int` or `string` slipped past the 2026-08-17-1 check:
  rea's type resolver accepts Pascal's scalar keywords case-insensitively and
  hands back a transient stub that the guard mistook for a resolved type, so
  they surfaced later as an uncoded `identifier 'Char' not in scope` or, in
  parameter position, an internal `makeValueForType` warning. The check now
  judges a name by Aether's own type table plus registered `type`s
  (`aetherAstIsBuiltinTypeName`), in two stages: the names decidable before
  module loading (rea's scalars, case variants of Aether's types) are reported
  first and gate rea's pass, so the coded diagnostic is the only output;
  everything else is checked after imports load, as before. The suggestion
  table grew to match (`Char` -> `Text`, `Byte`/`Word` -> `Int`, `int` ->
  `Int`, `string` -> `Text`, ...).

Documentation only, same release: dotted TOON paths (`"server.port"` in
`toon_key`, `toon_has_key` and every getter -- objects only, never an array
index) were always supported but forbidden by KEY-001 in all three guides; the
rule now teaches them, and NEST-001 says what is true, that a missing
intermediate degrades rather than crashes. `setlength`, the numeric-cast
spellings `Int(x)` / `real(n)` / `bool(n)`, `toon_key_or` / `toon_null`,
`s[i] = "x"` and arrays of records inside records are documented.

New fixtures: `loop_foreach_pass`, `loop_foreach_scalar_fail`,
`loop_step_pass`, `loop_step_zero_fail`, `word_operators_pass`,
`array_equality_pass`, `identifier_foreign_keywords_pass`,
`foreign_keyword_return_fail`, `foreign_keyword_match_fail`,
`unknown_type_scalar_fail`, `toon_dotted_path_pass`; new example
`examples/base/loop_forms_foreach`.

### The TYPE-002 base work, drafted on 2026-08-17 and unshipped until now

Written against the 2026-08-06 tree, before the upstream `2026-08-11-2` change
that gave the same mistake the `SCOPE-001` spelling. It lands here, so `TYPE-002`
supersedes that spelling: every position and array depth `2026-08-11-2` covered
is still rejected, imported modules are still walked with each diagnostic
attributed to the module's own file, and the three `unknown_type_*` fixtures now
assert `TYPE-002`. What the code adds is the distinct code, the "did you mean"
suggestion, and the stage that runs before rea's pass (above).

**`TYPE-002`: a type name that does not resolve is now an error, and `Float` /
`String` are accepted aliases.**

A type name that was neither a builtin nor a declared `type` used to compile
silently. `buildTypeNode` emits a bare `AST_TYPE_REFERENCE` at `TYPE_UNKNOWN`
for any name it cannot resolve at parse time — which it must, because a
signature may legitimately name a record declared further down the file or
exported by a module that has not been loaded yet — and nothing ever went back
to ask whether the name eventually resolved.

That was not a cosmetic gap. An unresolved annotation lowers to a slot built by
`makeValueForType(TYPE_UNKNOWN)`, which accepts whatever value it is handed, so
the declared type did no checking at all:

```aether
fn asText(n: Int) -> Zorblatt { ret "text!"; }
fn asInt(n: Int)  -> Zorblatt { ret 40 + n; }
fn asReal(n: Int) -> Zorblatt { ret 1.5; }
```

All three compiled and ran — one undefined name behaving as `Text`, `Int` and
`Real` in a single program. A plain typo (`-> Txet`) did the same, with no
diagnostic anywhere. The observed case was a model writing `-> String`
throughout a program: it produced correct output, so nothing ever told the
author the annotation was inert.

`TYPE-002` now rejects such a name, naming the Aether spelling where one exists
(`Double` → `Real`, `Integer` → `Int`, `Boolean` → `Bool`) and the right shape
where it does not (`List` → `T[]`; `Map`/`Set` → no such type, use parallel
arrays or a `type` with array fields). It runs after module loading, so a name
still unresolved at that point is unresolvable rather than merely early —
forward references to a later `type` and to imported types both keep working.

Two knock-on fixes:

- The backend's internal `Warning: makeValueForType called with unhandled type 0
  (UNKNOWN_VAR_TYPE)` no longer reaches the user on this path. It carried no
  code and named nothing actionable; the program is now rejected before codegen.
- `let v: Nope = ...` used to produce an uncoded `identifier 'Nope' not in
  scope`, which pointed at the scope rules rather than the type name. It is
  `TYPE-002` too.

**`Float` and `String` are now documented, accepted spellings of `Real` and
`Text`.** `Float` was already a real alias in the type table but appeared in
none of the guides; `String` was not an alias at all and only "worked" via the
hole above. Both now lower identically to their canonical spellings and are
documented as accepted. They are the only two foreign type names accepted —
everything else is a `TYPE-002` naming what to write instead.

## 2026-08-11-4

**A function may now share a type's name. `new T()` used to dispatch to a
same-named function instead of constructing: an abort when the arities
disagreed, and silent execution of that function when they agreed.**

Aether identifiers are case-insensitive (PSCAL heritage), so `fn widget` and
`type Widget` are one name. A class publishes its constructor under its own bare
name, and codegen accepted whatever occupied that name as the constructor, so
`new Widget()` called the free function with the freshly allocated object as its
first argument. With `fn widget(t: Widget, v: Int)` the frame came up a slot
short and the VM aborted with `Local slot index 1 out of range (declared
window=1, live window=1)`, reported against the function's line rather than the
`new` that mis-dispatched. With `fn widget(v: Int)` the arities matched and the
call simply went through: the function ran during construction, printing and
mutating whatever it liked, and the program exited 0.

Aether has no user-defined constructors (`new T()` is the only one), so any hit
on that bare name was a collision, never a real constructor. Constructor
resolution now requires the `Class.Class` method shape that Rea's constructors
actually carry, and defining a free function no longer overwrites a same-named
class's constructor. Both halves live in pscal-core's shared codegen, so Rea gets
the same correction: a class constructor and a same-named free function are now
independent in either declaration order.

The collision is legal, not diagnosed. Naming a function after a type is still
worth avoiding for readability, and the guides steer away from it.

## 2026-08-11-3

**A `par` branch whose target is defined further down the file now runs. It used
to be skipped silently — no diagnostic, no output, exit 0.**

Declaration order was free everywhere in Aether except here, and the exception
failed in the worst way: the program looked like it succeeded. `par { workerA();
workerB(); }` in a `main` written above both workers produced nothing at all.
The boundary was the function *containing* the `par`, not `main`, so a `par`
inside a helper dropped any target defined below that helper. Branches with
arguments were affected identically.

The cause sits at the seam between Aether's parser and the shared backend.
Aether resolves forward references by running a pre-pass that appends a
body-less prototype for every top-level `fn` ahead of the real declarations
(`aetherRunForwardScan`). The backend compiles each prototype as a routine like
any other — an empty `JUMP`/`RETURN` stub — and in doing so sets the symbol's
`is_defined` flag and a `bytecode_address` pointing at that stub. The real body
compiles later and overwrites the address.

Ordinary calls never noticed, because `CALL_USER_PROC` names its callee and is
resolved late. `spawn` bakes the address in at compile time, and its guard
against exactly this case tested `is_defined` — which the prototype had already
set. So a branch whose body had not been compiled yet spawned a thread onto the
stub, which returned immediately. Rea, which has no prototype pre-pass, took the
guard's other path and worked in both directions all along; that difference is
what made this look like a `par` defect rather than an ordering one.

`is_defined` is documented as "the body has been compiled" but is set for
prototypes too, so a separate `is_body_compiled` now carries that meaning and
the spawn guard tests it. Forward targets take the existing resolve-by-name path
(`vmHostCreateThreadAddr` looks the routine up in the procedure table at spawn
time, when every address is final); targets already compiled still get the
direct address, so bytecode for code that worked before is unchanged.

`ORDER-001` is retired from the three LLM guides along with the silent-skip
warnings in their concurrency sections: top-level declaration order is now free
without exception. The locals constraint those rules also carried is already
stated by `SCOPE-001`.

## 2026-08-11-2

**An unknown type name in an annotation is now a compile error (SCOPE-001) in
every position. A typo'd element type such as `let v: Bogus[] = []` previously
compiled clean; so did `fn f(p: Bogus)`, a `Bogus` return type, and a `Bogus`
record field.**

Aether had no type-name validation of its own. It leaned on pscal-core's
var-decl path in `compiler.c`, which resolves a type specifier only when that
specifier is a bare `AST_TYPE_REFERENCE` sitting directly under the declaration.
That caught exactly one shape, `let v: Bogus = 1`, and nothing else: an array
annotation wraps the reference in an `AST_ARRAY_TYPE` (so `Bogus[]` slipped
past), and parameters, return types, record fields and tuple items are not var
decls at all. The unresolved annotation then reached the backend as
`TYPE_UNKNOWN`, where the only symptom was a runtime `makeValueForType called
with unhandled type 0` warning, or nothing whatsoever.

Validation now lives in Aether's own semantic pass, which checks every
`AST_TYPE_REFERENCE` the walk reaches. That covers all positions and any depth
of `[]` nesting without enumerating call sites, because the parser emits this
node type *only* for an annotation whose name it could not map. Known builtins
never appear (they become `AST_TYPE_IDENTIFIER`), and a type declared later in
the file still resolves, which is why the check cannot live in the parser.

The pass runs after `reaPerformSemanticAnalysis`, which is what resolves `use`
imports, so types exported by an imported module are registered before they are
checked. Imported modules are separate ASTs, so they are walked too, with each
diagnostic attributed to the module's own file rather than the importer's.

Diagnostics are deduplicated per file by (name, line): the parser's
forward-declaration pre-pass leaves every top-level signature in the AST twice,
which would otherwise double-report each unknown type in a parameter list or
return type.

Verified against the 282-program corpus in `Tests/aether_specialization` and
`examples/`: no previously-compiling program is newly rejected.

## 2026-08-11-1

**A tuple whose items include an array type, such as `(Int, Int[])`, now
compiles. It previously failed to destructure and leaked an internal warning
to stderr.**

An Aether type name carrying the `[]` array suffix is a string convention:
`(Int, Int[])` stores the item type literally as `"Int[]"`. Turning such a
name back into a type node is what `buildTypeNodeFromName` is for. It strips
one `[]` at a time and wraps each level in an `AST_ARRAY_TYPE`, matching the
shape the token-stream path builds for an explicit `: Int[]` annotation.
Both tuple sites called plain `buildTypeNode` instead, which has no notion of
the suffix and did a literal `lookupType("Int[]")`.

That single miss broke the two halves of the tuple lowering in different and
individually confusing ways:

* The **per-binding local** failed to resolve, and the failure surfaced as
  `identifier 'Int[]' not in scope`, blaming an absent variable for what was
  a perfectly valid type.
* The **synthesized record field** silently became `TYPE_UNKNOWN`, so
  instantiating it reached pscal-core's `makeValueForType` canary and printed
  `Warning: makeValueForType called with unhandled type 0 (UNKNOWN_VAR_TYPE)`.
  This half fired even when compilation *succeeded*: binding a tuple-returning
  call to a single name (`let t = pair();`) exited 0 while spraying one such
  warning per instantiation.

```aether
fn split() -> (Int, Int[]) {
    let xs: Int[] = [1, 2, 3];
    ret (3, xs);
}

let (n, xs): (Int, Int[]) = split();   // was: identifier 'Int[]' not in scope
```

Both the explicitly annotated and the inferred destructuring forms were
affected, in any item position, and at any array rank (`Int[][]` included).
No new diagnostic code was added, because there was never an unsupported type
here to report: `Int[]` has always been the correct spelling, and the fix is
that it is now accepted. Covered by `tests/tuple_array_item_pass.aether`,
which folds stderr into its expected-output comparison so a returning warning
fails the suite rather than passing quietly.

## 2026-08-09-1

**Array `+` works for chains of any length, in any position, and no longer
corrupts data when the destination is on the right. Bounds errors gain
`ARR-003` and a source line.**

Array `+` is not a VM operation: the front end lowers it to `setlength` plus an
indexed copy loop, which are *statements*, so each lowering has to provide a
statement position to splice into. Three of them do — the `let` initializer, the
`ret` temp, and assignment — and all three were incomplete.

**Chains.** Every lowering peeled exactly ONE operand and left the rest as the
initializer. With two terms that remainder is a plain array and everything
worked; with three or more it was still an array `+`, which reached the VM:

```aether
let r: Int[] = a + b;          // worked
let r: Int[] = a + b + c;      // Runtime Error: ... Got ARRAY and ARRAY
ret quicksort(less) + [pivot] + quicksort(greater);   // unwritable
```

Now a shared collector peels the whole left spine into an operand list and each
lowering initializes from the innermost operand, then appends one step group per
remaining operand — correct for any length, because every step mutates the
destination in place. Ordinary `Text`/`Int`/`Real` `+` is untouched: the walk
stops at the first right operand that is not manifestly array-valued.

**Self-reference.** When the destination appeared in the RIGHT operand, the copy
clobbered it before the steps read it — producing wrong data with no diagnostic
at all:

```aether
ys = [0] + ys;    // "0 0", should be "0 1 2"
xs = xs + [v];    // always correct -- its copy `xs = xs` is a no-op
```

Operands that read the destination are now hoisted into a temp before the copy.
The documented append idiom was only ever safe by that accident.

**`ARR-003`.** An out-of-range index was reported by `computeFlatOffset()`,
which has no VM pointer and so could only print a bare line and exit:

```
Runtime error: Index 1 out of bounds [0..0] in dimension 1.
```

No file, no line, no code — and it exited before the VM's own check could
produce a located error. Bounds are now checked where the VM is in scope, so the
failure carries a code, the offending index, the valid range and a source line.

Also: concat temps are named with a serial as well as a line, since a chain puts
several on one line and they collided (`duplicate variable
'__aether_concat_other_<line>'`).

Regression fixture: `tests/array_concat_chain_pass.aether` — mixed literal/call
operands, element order, five terms, an empty literal mid-chain, two concats on
one line, the `ret` position, assignment position, destination on the right,
both sides at once, self-duplication, and value semantics.

## 2026-07-26-9

**`PREC-001`, and `has_builtin` can now see core builtins.**

`PREC-001` is a new **warning** for a bitwise operator whose right operand is a
comparison. `&`, `|` and `^` bind looser than `== != < <= > >=`, so

```aether
(flags & mask) != 0    // true  -- Bool, what was meant
 flags & mask != 0     // 1     -- Int, parses as flags & (mask != 0)
```

The second is not an error. It yields an `Int` that prints as `1`, so a
permission check written that way looks like it passes.

It is not warned unconditionally, because `&` and `|` double as **eager**
(non-short-circuiting) boolean operators on `Bool` operands, where
`ready & (n == 0)` is a legitimate conjunction. The warning fires only when the
left operand is provably `Int` — an integer literal, or a variable declared
`Int` — which is the bitmask case and not the boolean one. Zero hits across all
66 examples and every fixture.

**`has_builtin` searched only the extended registry** (pscal-core `3a5de72`),
which made it inverted for core builtins rather than merely unhelpful:
`has_builtin("network", "SocketCreate")` answered false on a build where
`socketcreate(0)` returns a working handle, so a guard written the obvious way
skipped code that would have run. It now falls back to the core registry when
the category lookup misses. The category is ignored on that path since core
builtins are not filed under one. A name in neither registry still answers
false — the half that matters, so an absent OpenAI builtin is not waved through.

## 2026-07-26-8

**`readln` no longer aliases every copy of the `Text` it fills** (pscal-core
`7ac4275`, pointer bumped here).

Copying a string Value copies the `StringObj` pointer, so any number of Values
share one object. `readln` reused the object already attached to its
out-parameter, mutating every sharer at once:

```aether
readln(f, line);  a = line;    // "one"
readln(f, line);  b = line;    // "two"
readln(f, line);               // "three"
// a, b and line ALL read "three"
```

**Reading a file into an array produced N copies of the last line**, with no
error and no warning — in a language whose stated purpose is parsing structured
input. It surfaced because a new example that tracks the longest line it has
read reported the last line instead.

Plain assignment was never affected — `s = t;` then `t = "x";` leaves `s` alone,
because assignment rebinds rather than mutating. `readln` now does the same.

Also in this release: four examples closing the last corpus holes — `file_io`,
`sockets`, `branching`, and (from the previous commit) the text/tuple/bitwise
set. No other language behaviour changed.

## 2026-07-26-7

**The `FIELD-003` message no longer contradicts itself.** It said *"only
constant field defaults are supported; set computed values at construction"*
and hinted *"use a literal or constant expression"* — but the check rejects a
named `const` (`= MAX_SCORE`) and any arithmetic over one (`= MAX_SCORE + 1`).
Neither is *computed*, and the second is exactly what the hint recommended, so
someone who hit this the obvious way could not act on the message. It now says a
field default must be a **literal**, names the named-const case outright, and
points at construction for anything else.

No behaviour change — the same programs are accepted and rejected as before.

## 2026-07-26-6

**`ARR-002`: a one-dimensional array indexed twice is now a compile-time error.**
Declaring `Int[]` and then writing `dp[i][j]` is the DP-table shape models
produce — they get the *declaration's rank* wrong, not the indexing syntax.
Aether has real nested arrays, so the fix is one character in the type.

It used to compile and fail at runtime with an uncoded message that names
neither the variable nor the rank:

```
VM Error: Expected a pointer to an array for element access.
```

Per the cs-aug20 eval this was failing `cs_lcs` across models. The new
diagnostic names the binding and its declared type, and offers both remedies —
`Int[][]` with rows built as arrays, or a computed offset `dp[r * width + c]`.

The check is parse-time and deliberately narrow: it fires only when the base is
a plain variable whose *declared* type name carries exactly one `[]`. A slice
(`xs[a..b][i]`) lowers through a temp before the second index, a field base
(`self.rows[i][j]`) is not a bare variable, and `Text` has rank 0 — none are
judged. Zero hits across all 60 examples and every test fixture.

All three guides gain a nested-array section, since the corpus gap is what
produced the wrong declarations in the first place: `examples/base/nested_arrays`
landed in the previous commit and nothing before it showed `Int[][]` written
correctly.

## 2026-07-26-5

**An inferred `let` calling a name that does not exist now says so.** It used to
report a type-inference failure and advise an annotation — which then produced a
*different* diagnostic for the same root cause:

```aether
let db = sqlite_open("x");        // [TYPE-001] cannot infer the type of 'db'
                                  // hint: add an explicit type ...
let db: Int = sqlite_open("x");   // [SCOPE-001] identifier 'sqlite_open' not in scope
```

Both spellings share one cause — the builtin does not exist — and the inferred
form never said so. The hint made it worse by sending the reader toward the
annotation, so the real error looked like a consequence of following the advice.
A model alternating between the two forms sees one program yield two unrelated
codes; one did exactly that and spent a dozen turns concluding the compiler was
non-deterministic.

When the inferred-`let` path cannot derive a type and the initializer calls a
name that is provably unknown — not a declared top-level function, not a
registered VM builtin, not in the function-return table — it now reports
`SCOPE-001` naming the callee, with a hint pointing at the builtin list.

The redirect is deliberately narrow. A real builtin whose return type the
inference table does not carry (`let s = socketcreate(0);`) still gets
`TYPE-001` and the annotate hint, because there the hint is correct; so does an
untyped array literal.

## 2026-07-26-4

**Each thread gets its own random stream, and implicit `Real` → `Int`
truncation now warns as `NARROW-001`.** Both close findings recorded on
2026-07-26.

`rand_seed` in pscal-core is `_Thread_local`, which is what makes `rand_r`
thread-safe — but a worker that never seeded itself started from the same
constant `1` as every other worker and drew an **identical** sequence.
`randomize()` only ever touched the calling thread, and calling it inside each
branch did not help either: it seeded from `time(NULL)`, whose whole-second
resolution handed concurrent callers the same value. So every `par` branch
produced the same "random" numbers, and a parallel Monte Carlo, sampler, or
shuffle silently computed the same draws in each branch and reported a
confidently wrong aggregate.

Each thread now derives its seed on first draw from a shared base mixed with a
unique per-thread index. Three properties hold together: branches diverge
because their indices differ; with no `randomize()` a run stays bit-for-bit
reproducible; and `randomize()` moves the base with microsecond entropy, so two
runs launched inside the same second no longer replay. Which branch gets which
stream is not deterministic — indices are handed out in first-draw order — but
the streams are independent, which is the property that matters.

`NARROW-001` is a new **warning** (never an error — truncation is sometimes
meant) for a Real-valued expression stored in an `Int` target. It fires on a
Real literal, an always-Real builtin, a call to a function declared `-> Real`,
arithmetic with a Real operand, and specifically on zero-argument `random()`,
whose `[0, 1)` result truncates to a constant `0` and quietly pins every
"random" choice to the same value. `int(...)` is the explicit spelling and is
never flagged.

The check deliberately does not trust the AST's resolved types, because they
are wrong in exactly the places that matter: `min(3, 5)` is annotated `REAL`
though min/max/clamp/abs preserve their operand type, `7 / 2` is annotated
`REAL` though `Int / Int` evaluates to `Int`, `sqr(3)` comes through as `VOID`,
and zero-argument `random()` is annotated `INTEGER` even though that is the
Real arity. A naive check fires on ordinary integer code. Instead the pass uses
a hand-verified always-Real builtin table, an arity check for `random`, and a
newly recorded per-function "declared return type is Real" flag; the call
node's own `var_type` is still `0` during semantic analysis.

It also fires only on an **explicitly written** `: Int`. An inferred
`let x = intVal * realVal;` still reads as integral during the pass even though
it resolves to Real, so warning on it would be plain wrong — only a type the
author typed can contradict its initializer. Verified against the whole corpus:
zero warnings across all 58 examples and every test fixture.

## 2026-07-26-3

**A `type` with methods now survives a `use "..."` import.** Calling any method
on an imported type used to die at runtime with `Runtime Error: Global
'<class>_vtable' not found in symbol table.`, so an imported module could export
functions, constants and method-less records, but not the one thing a C builtin
cannot introduce — a type with behaviour.

An imported module is compiled as its own unit, and the backend prefixed the
enclosing module's name onto every routine name it compiled. For a plain export
that is correct (`StackMod.make`), but a method's name is *already* mangled by
the semantic pass as `class.method`, so a method arrived at codegen as
`stackmod.stack.push` and got a second, differently-named procedure symbol. The
canonical `stack.push` symbol — the one the class's method table, the vtable
emitter, and every call site resolve through — was left with no bytecode
address. `emitVTables` derives the vtable global from the text before the first
dot, so it emitted `stackmod_vtable` (the module's name, and a single table
shared by every class in the module) while `new Stack()` still loaded
`stack_vtable`, which nothing ever defined. Codegen now applies the unit prefix
only to unqualified routine names, leaving class-mangled methods on their
canonical symbol. A visible side effect: the compiler no longer emits a
duplicate copy of an imported method's body at its first call site, which it
did to give the address-less symbol an address.

Two limits are unchanged and unrelated to this fix. Type names are global, so
two imported modules that each export a same-named type still collide, and a
type and a function whose names differ only in case (`Shape` / `shape`) still
collide within a module.

## 2026-07-26-2

**Wrong builtin arity is a compile-time `BUILT-002`, and `toon_parse_string`
aliases to `toon_parse`.** Both come from a 2026-07-26 reasoning trace (full
writeup in `docs/ideas_and_todo.md`) in which a model wrote its first Aether
program from the guide alone.

`BUILT-002` is a new diagnostic for a call with the right builtin name and the
wrong argument count, checked at compile time for a hand-verified set of
fixed-arity conversion and math helpers (`formatfloat`, `realtostr`, `clamp`,
`min`, `max`, `ord`, `chr`, `copy`, `pos`, `trim`, `parse_int`, `parse_float`,
`parse_bool`, `split`). The motivating case is `formatfloat(r, 0, 2)` — the
width slot spliced out of the `println`-only `r:0:prec` form — which previously
reached the VM and failed with the uncoded runtime message `FormatFloat expects
(numeric [, integer precision])`. That meant a generated program passed a
`--no-run` gate and died on its first formatted number; the repair loop also saw
`code:null`. It now fails at compile time and carries `BUILT-002` through
`--diagnostics-json` / `--diagnostics-toon`.

Each arity range is read off the corresponding `arg_count` guard in pscal-core,
not off the published signature: `formatfloat`'s signature says
`(value: Real, precision: Int)` but the VM accepts one or two arguments, so a
signature-derived check would have rejected the valid one-argument call. A
name the user redeclares — a top-level `fn max(a, b, c)` or a method named
`min` — is not judged against the table. Variadic or overloaded builtins
(`length`, `println`, `write`) are deliberately absent.

**Breaking, narrowly:** a program that called one of those fourteen builtins
with a bad argument count used to compile and fail later at runtime. It now
fails to compile. Any such program was already broken at that line.

`toon_parse_string(text)` joins the existing compatibility-alias table
(`parse_json`, `root_node`, `close_doc`, `lookup_string`, `lookup_int`) and
rewrites to `toon_parse(text)`. The name is over-determined by our own surface:
`toon_parse_file(path)` exists, so `toon_parse` reads as a bare stem whose
`_string` sibling ought to exist. Matching is whole-identifier, so the real
`toon_parse` and `toon_parse_file` are untouched. As with every alias, it stays
out of the guides except as a never-generate entry — the canonical name is
`toon_parse`.

## 2026-07-26-1

**`Text` is 0-based.** `s[0]` is the first character (it was a runtime error),
`s[a..b]` is a real half-open substring like an array slice, `copy(s, start,
count)` takes a 0-based `start`, and `pos(needle, s)` returns `-1` when the
needle is absent instead of `0`. Arrays were always 0-based and are unchanged;
this removes the split where `Text` alone indexed from 1.

The semantics landed in `0a557a5` but the version stamp was missed at the time.
This entry records it retroactively, so `aether --version` and the benchmark
provenance stamp finally distinguish 0-based from 1-based builds. Anything
stamped `2026-07-20-1` or earlier is 1-based; note that the cs-aug20 training
corpus and eval results were produced against `0a557a5`/`c660b1b`, which are
0-based despite carrying the older stamp.

Migrating: a hand-managed cursor is the thing to look for, not just `copy()`
call sites. `loop i in 1..string_len(s) + 1`, `let i = n; loop i >= 1`, a
two-pointer seeded at `1`/`n`, `copy(s, i + 1, 1)` inside a `0..n` loop, and
`pos(...) == 0` as an absent-test all still compile and silently do the wrong
thing. The last one is the worst: absent is now `-1`, and `0` is a legitimate
match at the first character, so the test is wrong in both directions.

## 2026-07-20-1

**Three language-level fixes for gaps the corpus/specialization board had been
compensating for with training data instead:** chained `else if` in
if-expression position, array slicing sugar, and a new compile-time warning
for the array-value-copy/record-reference-backed mutation trap. All three
were previously tracked as `docs/ideas_and_todo.md` gaps/ideas; corpus
drilling was the fallback plan for the third, but a static check protects
every future model and human, not just whatever fine-tune got drilled on it.

- **Chained `else if` in if-expression position.** Statement-position
  `if`/`else if`/`else` already supported chains; the expression form
  (`let g: Text = if a {x} else if b {y} else {z};`) only accepted a single
  `else`, rejecting the chained form with a SYN-001. `parseIfExpr`
  (`src/aether/ast_parser.c`) now recurses into itself on `else if`, exactly
  mirroring `parseIfStmt`'s existing chain handling -- each nested branch is
  itself a fully-typed `AST_TERNARY`, so no changes were needed to
  `resolveConditionalType`.

- **Array slicing `xs[a..b]`.** Previously unsupported (`SYN-001: expected
  ']' to close index expression`) -- the most-reached-for missing collection
  operation across 13 model families per the idea-miner findings. Implemented
  as sugar scoped to indexing brackets (`parsePostfix`'s `[` handling),
  **not** a first-class Range value -- consistent with the earlier
  no-closures decision to avoid constructs that can float around ambiguously.
  Lowers to a hoisted temp-array declaration plus a presize-and-copy loop
  (`setlength` + indexed writes, the same idiom `buildArrayAppendSteps`
  already used for `xs + [item]`), spliced into the enclosing statement via
  the existing pending-object-literal mechanism. Half-open range, matching
  `loop i in a..b`'s convention. The element type is inferred from the base
  array's own type (reusing `inferLetTypeName`, the same inference `let x =
  e;` uses) so `xs[a..b]` works for `Int[]`/`Text[]`/`Real[]`/record arrays
  alike, both as a `let` initializer and directly as a call argument.

- **New warning `[ARR-001]`: array-parameter mutation with no observable
  effect on the caller.** Arrays are value-copied at the call boundary,
  unlike records (pointer-backed) -- a `Void` function that writes into an
  array parameter via indexed assignment can never have that mutation
  observed by its caller. This was the single largest compiled-but-wrong
  failure class the specialization board had found (17 identical unsorted
  `quick_sort` outputs across 10 model families). `ARR-001` is a genuine
  **warning**, not an error -- a new `reportAetherWarningCoded`/
  `reportAetherWarning` pair in `src/aether/semantic.c` deliberately does not
  increment `pascal_semantic_error_count`, so it never fails a build (a
  function may legitimately use an array parameter as pure internal scratch
  space). The check (`aetherValidateArrayParamMutation`) is a real AST walk
  modeled on the existing FX-001 effect-fence walk, not a source-text scan.
  Sweeping the full 682-item specialization corpus through this new check
  immediately found 3 real hits -- two were promoted training examples
  (`insertion_sort`, `bubbleSort`) whose verified "expected" stdout was
  *literally the unsorted input*, meaning the corpus itself had been
  training models that this no-op output is what correct sorting looks
  like; both fixed to return-and-reassign and reverified. See the
  Aether-specialization-findings doc / PBuild commit history for the corpus
  side of that fix.

New fixtures: `tests/else_if_expression_pass.aether`,
`tests/array_mutation_warning_pass.aether`, `tests/array_slice_pass.aether`.
Both guide docs updated (if-expression section, Dynamic arrays section).

## 2026-07-19-4

**Added a `File` type, closing the "no file-content read/write API reachable
from Aether's own type system" gap.** The underlying VM's Pascal-style file
I/O builtins (`assign`, `reset`, `rewrite`, `append`, `read`, `readln`,
`write`, `writeln`, `close`, `eof`, `erase`, `rename`) were always real and
working, but Aether's declared-type surface (`Int`, `Real`, `Text`, `Bool`,
`Void`, records, arrays, tuples, `ToonDoc`/`ToonNode`, `MStream`) had no
syntax for the "file variable" binding those builtins require -- `let f:
Text; assign(f, path);` failed at runtime with "First arg to Assign must be
a file variable.", and there was no type name that would satisfy that check.
Investigation found rea (the C-like frontend Aether lowers into) already has
exactly this: its lowercase `text` keyword (distinct from Aether's own
capitalized `Text` string type) maps to `TYPE_FILE`, and
`external/rea/examples/base/hangman5` already exercises the full
`text f; assign(f, path); reset(f); readln(f, line); eof(f); close(f);`
idiom end to end through the shared pscal-core compiler/VM. So this needed
no VAR-parameter-by-reference generality or new opaque-handle machinery --
`readln(f, line)`'s write-back into `line` is handled by compiler.c's
existing per-builtin-name lvalue-argument evaluation (`compiler.c` around
the `is_read_proc` / file-builtin-name checks), keyed purely on the arg's
`var_type == TYPE_FILE`, not on general by-ref params. The fix is a single
binding-table entry in `ast_parser.c`'s `mapAetherType` --
`{ "File", "text", TYPE_FILE }` -- so `let f: File;` now lowers to the same
AST shape rea's own parser produces for `text f;`. New fixture
`tests/file_io_pass.aether` exercises write (`assign`/`rewrite`/`writeln`/
`close`) then read-back (`reset`/`readln`/`eof`/`close`) then `erase`, and
both guides' "Files and environment" sections now document `File` and the
content-I/O builtins alongside the existing existence/metadata ones.

## 2026-07-15-2

**`ret expr` now coerces the value to the function's declared return type,
closing the last numeric-sink gap.** `/` on two Ints produces a Real at
runtime, and every Int-typed sink coerced it back -- `let m: Int = a / b;`
truncates, record fields and array elements truncate, and parameter passing
truncates via `assignRealToIntChecked` at `CALL_USER_PROC` argument setup --
except the function-return path: a `-> Int` function whose body ended in
`ret (a + b + c) / 3;` leaked the raw Real to the caller, so
`println(meanOfThree(12, 30, 30))` printed `24.000000` instead of `24`.
Longstanding, not a regression (reproduced on 2026-07-09-1 both pre- and
post- the setTypeValue fix); rea's `return` had the same gap since the fix
site is shared. Fixed in pscal-core#7 (`095cf67`, "fix(vm): returnFromCall
now coerces the value to the declared return type") by mirroring the
CALL-time parameter coercion against `function_symbol->type`: Real value
into an int-like declared type truncates (range-checked), and symmetrically
an Int value returned from a `-> Real` function now promotes (previously
`fn half(a: Int) -> Real { ret a; }` printed `5`, now `5.000000`). Declared
non-numeric return types are untouched. This makes the guides' "Int / Int
is integer-style division" rule hold through function returns; note that a
*direct* `println(7 / 2)` (no typed sink anywhere) still prints `3.500000`.
New fixture `tests/ret_int_division_pass.aether` pins both directions.

## 2026-07-15-1

**Fixed a SIGBUS/SIGSEGV crash on ordinary recursive functions that divide
their argument (e.g. `digitSum(n)` recursing on `n/10`).** Since
2026-07-09-1 (bisected culprit `e9dbd27`, "VM 2.0 Phase 4i checkpoint 3d --
the physical Value collapse"; last known good `2026-07-01-8`), pscal-core's
`setTypeValue()` freed the *old* `Int64Box`/`LongDoubleBox` when a `Value`
was already one of those box-owning types, but never zeroed `val->bits` when
retyping *into* `TYPE_INT64`/`TYPE_UINT64`/`TYPE_LONG_DOUBLE` from a
different family such as `TYPE_DOUBLE` (whose bits are a raw NaN-boxed
payload, not a pointer). The leftover bit pattern was then misread by the
next `SET_INT_VALUE`/`SET_REAL_VALUE` as a live box pointer and handed to
`pscalObjRelease`, corrupting memory. In practice this hit the Int/Int
division -> recursive-call path directly: a division boxes a `Double`
result, and the callee's Int64 parameter-coercion step (`CALL_USER_PROC`
argument setup, ~vm.c:11202) then retyped that slot and hit the stale bits.
Fixed in pscal-core#6 (`b90a2c7`, "fix(vm): zero bits when setTypeValue
retypes into a box-owning type"), pulled in via aether#10. Programs that
previously crashed now compile and run correctly with no source change; new
fixture `tests/ret_recursion_pass.aether` pins the digit-sum repro. (The
canonical minimal repros bisected upstream are pscal-core's
`Tests/aether_specialization/corpus_candidates/306_recursion_000` through
`_008`.)

Note for board readers: any cs-aug4 training corpus or eval board stamped
`2026-07-09-1` and dated on or after 2026-07-15 was already built against
the post-fix compiler (commit `9a44e67`) -- the stamp just hadn't been
bumped yet when those runs were produced. Boards stamped `2026-07-09-1` from
before 2026-07-15 predate the fix and ran on the crashing compiler.

## 2026-07-09-1

**`MStream` is now a first-class opaque Aether type; HTTP + memory streams
join the curated surface (new rule MS-001).** Previously the memory-stream
handle had no source-level type name at all -- `let s: MStream = ...` failed
`identifier 'MStream' not in scope`, `let s = mstreamcreate()` could not
infer, and the only "working" spelling (`let s: Int = ...`) compiled and then
crashed the VM at runtime with `Cannot assign MEMORY_STREAM to integer`. That
made `httprequest` (whose response body arrives in a memory-stream out-buffer)
unusable from typed Aether; observed in the wild as a local model burning 50
generate/repair iterations on a simple weather-API program with no valid
spelling available.

- `MStream` lowers to rea's `mstream` / `TYPE_MEMORYSTREAM` (unlike
  `ToonDoc`/`ToonNode`, which are integer handles). Explicit declarations,
  inference from `mstreamcreate()` / `mstreamfromstring()` /
  `socketreceive()`, and `mstreambuffer(ms) -> Text` extraction all
  type-check on both the AST parser and the textual type-flow pass.
- The opaque-handle semantic fences were generalized from the ToonDoc/ToonNode
  boolean to a three-kind model. New compile-time MS-001 diagnostics (with the
  standard `help:` guide pointer): a stream-returning builtin bound to a
  non-`MStream` type (the exact former runtime crash), arithmetic on an
  `MStream` binding, and cross-kind assignment/argument misuse between
  `MStream` and TOON handles (`mstreambuffer(doc)`, `let doc: ToonDoc =
  mstreamcreate()`). TOON diagnostics keep their historical wording and
  TOON-001 code.
- HTTP is now documented in both guides (new sections + rule MS-001 +
  repair-rule entry): `httpsession` / `httprequest` / `httpsetheader` /
  `httpclose` with the `MStream` out-buffer shape, fx-gating noted
  (`http*` and mstream file ops effectful; in-memory mstream ops pure), and
  `AETHER_ENABLE_CURL=ON` called out as the build prerequisite.
- New fixtures: `mstream_handle_pass`, `mstream_decl_int_fail` (pins the
  compile-time catch of the former runtime crash),
  `mstream_handle_arithmetic_fail`, `mstream_cross_kind_fail`,
  `http_session_fx_fail`, `http_mstream_compile_pass` (compile-only, passes on
  curl-less builds); new example `examples/base/http_weather` (runs live on a
  curl build).

## 2026-07-04-2

**Tuple returns lowered to a reentrant record-by-value instead of shared
globals; TUP-001's call-cycle rejection and PAR-003 removed as structurally
obsolete.** Since 2026-06-27, `ret (a, b)` / `let (a, b) = f(x)` lowered each
tuple slot to a shared per-function global (`__aether_tuple_N_itemK`), which
is not reentrant — the 2026-07-04-1 bump added compile-time *rejection* of
direct recursion, indirect recursion (`a() -> b() -> a()`), and concurrent
`par`-branch calls to the same tuple-returning function, but valid, idiomatic
code (e.g. a recursive accumulator returning two values) simply could not be
written as a tuple return and had to be rewritten as a record.

Tuple returns now synthesize a hidden record type per signature
(`__AetherTuple<id>`, fields `item0..itemN-1`) and return it through the same
reentrant, per-call-frame record-by-value path an ordinary record-returning
function already used (the VM deep-copies a record on every return —
`returnFromCall`/`copyRecord` in pscal-core). Each call — recursive or
concurrent — gets its own independent result, so the corruption class the
2026-07-04-1 checks existed to catch is now structurally impossible. TUP-001's
call-cycle rejection and PAR-003 are removed accordingly (the "not a known
tuple-return function" / arity-mismatch diagnostics, unrelated to reentrancy,
are unchanged and still carry `TUP-001`). Programs that previously failed to
compile under those two checks now compile and run correctly:
`tuple_recursion_pass.aether` (was `tuple_recursion_fail.aether`),
`tuple_indirect_recursion_pass.aether` (was `tuple_indirect_recursion_fail.aether`),
`par_shared_tuple_call_pass.aether` (was `par_shared_tuple_call_fail.aether`).

## 2026-07-04-1

**TUP-001 generalized to any call cycle through tuple-returning functions;
new PAR-003 for concurrent tuple-fn calls in `par`.** Tuple returns lower to
shared per-function globals (`__aether_tuple_N_itemK`), which are not
reentrant. The 2026-07-01-7 TUP-001 check only rejected a tuple-returning
function calling *itself* directly; indirect recursion (`a() -> b() -> a()`)
and two `par` branches calling the *same* tuple-returning function were both
still silently-corrupting gaps. TUP-001 is now a real call-graph cycle
detector (any cycle length, not just self-calls), and a new `[PAR-003]`
mirrors PAR-001's shared-record tracking for tuple-fn callees, rejecting the
same tuple-returning function called from more than one `par` branch.
Programs that previously compiled and silently corrupted their results in
either shape now fail to compile with a coded diagnostic instead.
Regressions: `tuple_indirect_recursion_fail.aether`,
`par_shared_tuple_call_fail.aether`.

## 2026-07-01-8

**`@pure` above `export fn` now compiles when the module file is the direct
compile target.** The textual annotation validator only accepted a bare `fn`
on the line after an annotation, so the guide-canonical module form
(`@pure` above `export fn`) failed `[ANN-001] @pure must annotate the next
function declaration` when a module file was compiled directly — imports were
unaffected because only the main source runs through that validator.
Surfaced by the 2026-07-01 training-corpus re-verification (12 of 14 module
candidates hit it); pre-existing, not introduced by the -5/-7 batch.
A truly detached annotation (e.g. `@pure` above `export const`) still fails.
Regression: `module_pure_export_direct_pass`.

## 2026-07-01-7

**The parser no longer tolerates malformed input silently.** Four
strictness/correctness fixes, all emitting standard coded diagnostics:

- **Missing closers are hard errors.** An unclosed block, argument list, index
  expression, parenthesized expression, if-expression branch, if-condition
  paren, tuple return/destructure pattern, parameter list, or `type` body now
  emits `[SYN-001] expected '<closer>' to close ... (opened at line N)` instead
  of parsing "successfully". A statement the parser cannot recognize mid-block
  is likewise a `[SYN-001]` instead of silently truncating the block.
- **Fixed-size array types diagnose cleanly.** `let xs: Int[3]` used to
  half-consume the suffix and corrupt the token stream (unrelated downstream
  error); it is now a single `[SYN-001] fixed-size array types are not
  supported.` with a hint pointing at `Int[]`.
- **Malformed print format specs diagnose cleanly.** A `:` in a
  `print`/`println` argument with no number after it (width or precision
  position) used to be swallowed, misaligning the stream; now
  `[SYN-001] expected a number after ':' in print format spec.`
- **Tuple-return functions may not call themselves.** Tuple returns lower to
  per-slot globals, so direct recursion silently corrupted results; it is now
  rejected at compile time with `[TUP-001] tuple-return functions cannot call
  themselves (tuple slots are not reentrant)` and a return-a-record hint.
  (Indirect recursion remains undetected; the guides note the rule.)

Regressions: `unclosed_block_fail`, `unclosed_call_fail`,
`fixed_size_array_fail`, `write_format_colon_fail`, `tuple_recursion_fail`,
`recursion_pass` (non-tuple recursion unaffected).

## 2026-07-01-6

**Every frontend diagnostic is now coded, and name/type tracking is scoped per
function.** Two hardening changes from the same review batch as -5:

- **Coded diagnostics everywhere.** The 44 remaining raw parser errors
  (`L<n>: ...` with no code, path, hint, or guide pointer) now emit the
  standard `path:line: [CODE] ...` format: syntax errors as `SYN-001`, tuple
  limitations as `TUP-001`, imports as `IMP-001`, field defaults as
  `FIELD-003`, inference as `TYPE-001`. The semantic scalar/TOON type-flow
  family (cross-assigns, helper argument mismatches, opaque-handle arithmetic,
  typed-binding rules) emits explicit `[TYPE-001]`/`[TOON-001]` codes at the
  site instead of relying on message-text inference, and the overbroad
  `" first argument"` -> TOON-001 inference pattern now requires a
  `call to 'toon_*'` context. `--diagnostics-json` code assertions added for
  the cross-assign fixtures.
- **Function-scoped binding tables.** The parser's inference bindings and the
  semantic scalar/TOON tables were program-global: one function's locals
  leaked into every later function (last-write-wins), mis-typing same-name
  locals and masking real misuse. Locals (and parameters) are now scoped to
  their function, with globals/imports/function signatures still visible
  program-wide and shadowed globals restored on function exit. Programs that
  accidentally relied on cross-function leakage now get the normal
  `[TYPE-001] cannot infer` / scope diagnostics; same-name locals of
  different types in different functions now each infer correctly, and
  previously-masked TOON handle misuse is reported. Regression fixtures:
  `scoped_bindings_pass` / `scoped_bindings_fail`.

## 2026-07-01-5

**The fx effect fence (FX-001) and @pure purity checks (ANN-001) now run on the
real AST instead of scanning physical source lines.** The parser registers the
facts it used to erase (fx blocks, @pure declarations, builtin-alias surface
spellings) in side registries, and semantic analysis walks the parsed tree.
Three verified line-scan defects are fixed:

- **Escape closed:** an effectful call split across lines (`println` on one
  line, `("hi");` on the next) compiled and ran with no fx anywhere; it is now
  rejected with the standard `[FX-001]` diagnostic at the call's true line.
- **False positive removed:** `fx` with its `{` on the following line parsed
  fine but drew a spurious `[FX-001]` from the text scan; it now compiles and
  runs.
- **Purity hole closed:** a `@pure` function containing an `fx { ... }` block
  compiled (only the calls inside were checked). Per the guide, @pure functions
  may not contain fx blocks at all: the block itself is now rejected with
  `[ANN-001] ... pure function 'f' contains an fx block.`, independent of its
  contents.

Diagnostics keep their codes, file:line format, and surface spellings (a call
written `println`/`sleep`/`task_spawn`/`ai_chat` is quoted that way even though
the AST carries the canonical builtin). Compiler-injected @pre/@post guard
bodies (writeln/halt) are exempt from the fence, as before. Also
`toon_parse_file`'s canonical lowering (`YyjsonReadFile`) is now classified
effectful in pscal-core, keeping file I/O behind the fence on the AST path.

Two more changes ride in this version:

- **The legacy text rewriter is retired.** `translate.c`/`translate.h`
  (~10k lines) are deleted; the AST parser is the only frontend. The
  `AETHER_PARSER` environment variable is no longer consulted and the
  `--dump-rewrite` CLI flag is gone. `docs/parser_roadmap.md` records the
  migration history.
- **Alias lowering no longer rewrites string literals or comments.** The
  per-line alias pass rewrote builtin names inside user strings, silently
  corrupting program output (`println("call sleep(5) now")` printed
  `call delay(5) now`). String literals (with `\"` escapes) and `//` comments
  are now copied verbatim; aliases outside strings lower unchanged.
  Regression: `tests/alias_string_literal_pass.aether`.
- **New examples compile lap.** `tests/run_examples.sh` compile-checks every
  shipped example (capability-gated), registered as the `aether_examples`
  CTest, so the examples tree cannot rot silently.

## 2026-07-01-4

**Record/type fields may now declare a constant default value:
`type Counter { value: Int = 7; }`.** Models reach for field defaults, and a
declared default previously hit the raw `L1: unexpected token in type body.`
parse error. This lands it as a coherent record-initialization improvement.

- **Constant field defaults (`field: Type = <const>`).** After a field's type,
  an `=` introduces a compile-time-constant default: `count: Int = 0`,
  `ratio: Real = 1.5`, `name: Text = ""`, `on: Bool = true`, `xs: Int[] = []`,
  and trivial constant expressions (`-3`, `2 + 3`). The default is applied at
  construction for `new T()` and for the unset fields of `new T { ... }`; an
  explicit construction-site value always overrides it. Parsed on the AST path
  (`ast_parser.c`); the frontend attaches the constant to the field's
  `AST_VAR_DECL`, and the shared engine's `emitDefaultFieldInitializers`
  (pscal-core `compiler.c`) applies it on top of the type-zero so string
  capacity and int→real widening match the record-literal path.
- **New coded diagnostic `FIELD-003`.** A non-constant default (references
  another field, `self`, or calls a function) or a populated array default is
  rejected with `[FIELD-003]` and a hint pointing at construction-time
  `new T { field: value }`, replacing the generic "unexpected token" error. A
  type-mismatched default (`value: Int = "x"`) is a `[TYPE-001]` type error.
- **Guides:** both guides now document constant field defaults (FIELD-003) and
  surface `new T { field: value }` as the recommended way to initialize with
  values (partial sets keep unset fields' defaults), while keeping the
  no-`__init__`/no-`fn new()` stance.

## 2026-07-01-3

**Three compiler errors that were still raw (no `code` in `--diagnostics-json`,
plain stderr) now join the coded set, so models and the repair loop can map each
to its guide section.** All fixes are on the default AST path (`ast_parser.c` /
the shared engine); the legacy `translate.c` rewriter (`AETHER_PARSER=rewriter`)
is untouched. A generative-testing pass 2 flagged these as the remaining uncoded
tier after the 2026-07-01 diagnostic work.

1. **Bare `ret;` in a non-`Void` function -> `FLOW-002`.** An empty `ret;` where a
   value is required used to emit a raw `L<n>: return requires a value.` with no
   code. It now routes through `reportAetherAstError` (kind `function`), emitting
   `[FLOW-002]`, a hint (`ret <expr>;`, or declare `-> Void`), and the guide-help
   pointer. `FLOW-002` is distinct from `FLOW-001` (the fallthrough rule) because
   the fix differs: give the existing return a value vs add a return.
2. **Non-call statement inside `par { ... }` -> `PAR-002`.** The par-arity rule
   ("only direct call statements are allowed inside par blocks") already routed
   through `reportAetherAstError` (kind `par`) but was uncoded because no `par`
   case existed in `aetherInferDiagnosticCode`. It now maps to `PAR-002`, distinct
   from `PAR-001` (the shared-record data-race crash, which is emitted separately).
3. **Backend `Unknown field` -> `FIELD-002` via a collector backstop.** rea's
   semantic pass already codes undefined-field access as `FIELD-002` for a
   resolvable receiver (the `state.state` case the pass flagged is caught here,
   already coded). But a receiver whose record type is *unresolvable* (e.g. a
   method call on a variable of an undefined type) slips past semantics to
   codegen, which emits a raw, uncoded `L<n>: Compiler error: Unknown field
   'T.m'.` The `--diagnostics-json` collector (`rea/src/rea/main.c`) now backfills
   the code for any bracket-less line via the registered frontend's inference, so
   that backend string (and any other uncoded-but-recognized message) carries its
   code in the JSON rather than `code: null`.

`aetherInferDiagnosticCode` (the single source of truth for the message-to-code
map) gains the `return requires a value` -> `FLOW-002` and `only direct call
statements` -> `PAR-002` entries. Both LLM guides gain `FLOW-002` and `PAR-002`
troubleshooting rows (and the enumerated code list in the long guide now includes
`PAR-001`/`PAR-002`, previously omitted). Locked in by `--diagnostics-json`
`"code"` assertions in `tests/run.sh` for all three (`function_empty_return_fail`,
`par_fail_non_call`, `backend_unknown_field_coded_fail`). No language capability
changed.

## 2026-07-01-2

**The tuple-destructuring diagnostic now carries the real `TUP-001` code (was the
placeholder `feature`) and, on the default AST path, an actionable hint.** A
generative-testing pass caught models reaching for multi-value destructuring
(`let (name, age, score) = parseLine(line);`) against a callee that is not a
defined top-level tuple-return function. That correctly fails, but the diagnostic
reported `code: "feature"` in `--diagnostics-json` and emitted no hint, so it did
not feed the code-to-guide-section map that the compiler and guide self-correction
loop rely on.

1. **Every tuple feature-limitation diagnostic now resolves to `TUP-001`:**
   destructure target is not a known tuple-return function, arity mismatch,
   "requires a direct call", binding a tuple-return call to a single name, and
   tuple-return methods. The former placeholder kind `feature` is now the semantic
   kind `tuple`, mapped to `TUP-001` in `aetherInferDiagnosticCode` (the single
   source of truth), so both the default AST path (`ast_parser.c`) and the legacy
   rewriter (`AETHER_PARSER=rewriter`, `translate.c`) agree.
2. **The AST-path destructuring diagnostics gained a hint.** The three were raw
   `aetherDiagf` calls with a hardcoded `[feature]` bracket and no hint; they now
   route through `reportAetherAstError`, emitting `TUP-001`, a hint (previously
   `null` in `--diagnostics-json`), and the guide-help pointer, byte-for-byte
   identical to the rewriter path.
3. **No language capability changed.** Destructuring a direct call to a defined
   top-level tuple-return function (`let (a, b) = pair();` where `pair -> (Int,
   Int)`) still compiles. Both LLM guides now document the alternative for the
   cases that legitimately cannot destructure (a method, an undefined helper, or a
   nested expression): return a record/object and read its fields.

## 2026-07-01-1

**Three silent-failure gaps in the AST frontend now produce coded diagnostics
instead of an empty exit 1 or a crash.** The common thread: a program that failed
with a nonzero exit code but *no message at all* (empty stderr, empty
`--diagnostics-json`) — or that crashed the VM — is the worst case for both humans
and the LLM repair loop, because there is nothing to react to. All three are on the
default AST path (`ast_parser.c`).

1. **Silent parse failures → `[SYN-001]` backstop.** A parse error that set the
   parser's error flag but reported nothing (a `NULL` propagating up a chain that
   only set `p->hadError`) used to exit 1 with empty output. Every parser
   diagnostic now funnels through one counting sink (`aetherDiagf`); after the
   authoritative parse, if it bailed with `hadError` but emitted nothing, a coded
   `[SYN-001]` is emitted, anchored at the token where parsing stalled. Example: a
   non-keyword top-level construct such as `rec Point { ... }` (a common slip for
   `type`) now reports `unexpected token ':'` instead of nothing.

2. **Undefined method on a record → `[SCOPE-001]` at compile time.** The parser
   lowers `recv.method()` on a user record to a call to the mangled global
   `Type.method`; with no such method it silently degraded to an undefined-global
   read that failed only at runtime (`Undefined global variable 'Point.distance'`).
   A post-parse walk (`aetherCheckMemberCalls`) verifies each `Type.method` call
   resolves to a defined method, mirroring the field-read check that already emits
   `FIELD-002`. Conservative by construction (only a real user record type with no
   parent, and only when the name is neither a method nor a field), so it does not
   reject valid corpus programs.

   ```
   let p: Point = Point { x: 1, y: 2 };
   fx { println(p.distance()); }   // before: runtime "Undefined global variable 'Point.distance'"
                                   // now:    [SCOPE-001] method 'distance' is not defined on type 'Point'
   ```

   (Code note: `SCOPE-001`, not `METH-001` — the latter already denotes the
   "methods do not capture outer locals" rule in the guide; the hint cross-references
   it.)

3. **`par` branches sharing a record → `[PAR-001]` at compile time.** Handing the
   *same* pointer-backed record to more than one `par` branch makes the spawned
   threads write it concurrently, a heap double-free that aborts the VM
   (SIGABRT/SIGTRAP) with no diagnostic. `parseParBlock` now rejects the aliased
   record at compile time; the safe idiom (each branch its own record, combined
   after the block) is unaffected. Only user aggregate args are flagged — scalars
   are value-copied per thread and are never shared.

   ```
   par {
       setname(a, "one");   // before: intermittent SIGABRT (concurrent double-free)
       setname(a, "two");   // now:    [PAR-001] record 'a' is shared by more than one par branch
   }
   ```

Regressions: `tests/method_undefined_fail.aether`, `tests/par_shared_record_fail.aether`,
`tests/unknown_construct_fail.aether` (full `tests/run.sh` green under the AST frontend).

## 2026-06-30-4

**A `@pre`/`@post` contract predicate that compares a whole collection to a
scalar is now rejected at compile time (`ANN-001`) instead of crashing the VM at
runtime.** A contract like `@post result > 0` on a `T[]`-returning function lowers
to a runtime guard `if (!(result > 0)) ...`; because pscal-core cannot compare an
array to an integer, that guard aborted with
`Runtime Error: Operands not comparable for operator '>'. Left operand: ARRAY,
Right operand: Int` — a runtime failure for what is really a type error in the
annotation:

```
@post result > 0
fn make(n: Int) -> Int[] { ... ret xs; }   // before: compiled, crashed at runtime
                                            // now:    ANN-001 at compile time
```

The AST frontend now type-checks each contract comparison as it lowers the guard
(`checkContractComparisons` in `ast_parser.c`): a bare `result` in a `@post`
resolves to the function's return-type name, every other operand goes through the
existing binding/return-type inference, and a comparison with exactly one array
operand and one scalar operand is reported with a coded diagnostic that points at
the fix:

```
prog.aether:7: [ANN-001] Aether contract rewrite error: @post predicate compares
an array (`Int[]`) to a scalar (`Int`) with `>`; arrays and scalars are not comparable.
hint: use a collection predicate, for example `length(result) > 0`.
```

The check is deliberately conservative to avoid false positives on the benchmark
corpus: it fires only for the unambiguous array-vs-scalar case (`< > <= >= == !=`)
and leaves array-vs-array and any operand whose type cannot be named untouched.
The documented fix — a collection predicate such as `length(result) > 0` — and all
scalar contracts (`@post result > value` on an `Int` return) compile unchanged.
The same check covers `@pre` predicates over array parameters. Reported by
`qwen3-coder-next`, which hit the runtime crash from a Sieve of Eratosthenes whose
`@post` compared the returned array to `0`.

## 2026-06-30-3

**A `-> Void` method now compiles on an object whose type was *inferred* from
`new`, not only when the instance is explicitly annotated.** Records are
pointer-backed, so a statement-level method call passes the receiver as the
method's `POINTER` `self` argument. The inferred-`let` path built the declared
type node by hand and, for any user type, emitted a bare `AST_TYPE_REFERENCE` at
`TYPE_UNKNOWN` — it never consulted `lookupType` to detect a record and wrap it in
`AST_POINTER_TYPE`. So the variable stayed untyped and a later statement-level
Void-method call failed:

```
type C { value: Int; fn inc() -> Void { self.value = self.value + 1; } }
let c = new C();   // inferred -> argument 1 to 'c.inc' expects type POINTER but got VOID
let c: C = new C(); // explicit -> OK
c.inc();
```

The inferred binding now routes through the same `buildTypeNode` helper the
explicit `: T` annotation uses, which resolves a record/class name to
`AST_POINTER_TYPE -> AST_TYPE_REFERENCE(RECORD)` (var_type `POINTER`). The inferred
and annotated forms now produce a byte-identical declaration, so `let c = new C();`
and `let c: C = new C();` behave the same. Builtin and un-inferable types are
unchanged (the "cannot infer" diagnostic still fires). The same fix covers an
inline object-literal method chain that returns a record
(`let x = Foo { ... }.makeBar();`). Reported by `mistral-small-24b`, which could
not recover from the raw `POINTER`/`VOID` message.

## 2026-06-30-2

**Trailing `//` comments on `@pre`/`@post` annotations no longer leak into the
contract guard.** The AST frontend captured the whole physical remainder of an
annotation line as the contract expression, so a trailing line comment was
lowered into the runtime guard and parsed as code. A comment that happened to
contain an undeclared word failed compilation, e.g.

```
@post result >= 1 // Factorial of 0 is 1, otherwise positive
   -> [SCOPE-001] identifier 'Factorial' not in scope.
```

whereas a comment whose words all resolved compiled silently — the diagnostic
depended on the *prose*, not the code. `collectPendingAnnotations` now stops the
expression at the first unquoted `//`, so comment text is stripped unconditionally
before lowering; a `//` inside a string literal in the expression (e.g.
`@post result != "http://none"`) is preserved. The guard itself is unchanged, so
a contract that should fire still fires. The legacy text-rewriter fallback
(`AETHER_PARSER=rewriter`, `extractAnnotationExpr`) got the symmetric fix, so both
frontends agree. **Not breaking:** programs that compiled
before still compile; programs that erred only because of an annotation comment
now compile. Companion to the still-open "malformed `@cost` is silently dropped"
gap. (Surfaced by generative-model testing; `gemini-3.1-pro-preview`.)

## 2026-06-30-1

**Reserved-word / member-name collisions now name the collision (SYN-001).** A
`type` field or a `fn` method named after a reserved word previously failed with
a generic parse error that never identified the cause: a field colliding with a
type-name keyword (`word`, `text`, `int`, `byte`, `bool`, ...) reported
`unexpected token in type body`, and a method colliding with an operator word
(`mul`/`div`/`mod`/`xor`) or a value/structure keyword (`new`, `for`, ...)
reported `expected function name after 'fn'`. This was the single broadest gap
generative-model testing surfaced (several distinct LLMs hit it) — neither the
model nor a human could act on the message. The AST frontend now emits a SYN-001
diagnostic that names the offending word and its class, e.g. `'word' is a
reserved type name and cannot be used as a field name` and `'mul' is a reserved
operator word and cannot be used as a method name`, each with a rename hint;
`fn new()` additionally points at the (absent) constructor idiom (`new T()` +
field assignment, or a top-level factory `fn`). **Not breaking:** these programs
were already rejected — only the diagnostic improved, on the default (AST) path;
the legacy rewriter path is unchanged. Both LLM guides gained a "reserved words
to avoid as member names" note.

## 2026-06-27-3

**Effect model now covers host interaction (FX-001 / `@pure` soundness).** The
effectful-builtin set that FX-001 enforces (and that `@pure` rejects) previously
covered only output, `read`/`readln`, `ai_chat`, tasks/threads, and `sleep`.
Filesystem (`mkdir`/`rmdir`/`fileexists`/file-handle I/O), environment
(`getenv`), CLI (`paramstr`/`paramcount`), `random`/`randomize`, the external
clock (`gettime`/`getdate`/`realtimeclock`), console input (`readkey`/
`keypressed`), networking (`http*`/`socket*`/`dnslookup`), database (`sqlite*`),
and the `task_wait` family all escaped both checks — so a `@pure` function could
read the environment or call `random` and still compile. These are now
effectful: they require an `fx { ... }` block and are rejected inside `@pure`
functions. Pure builtins (math, string, conversion, in-memory streams,
`toon_parse` on a string) are unaffected. The name match is now
case-insensitive, and the rule is enforced identically on the AST and rewriter
paths. **Breaking:** code that called these outside `fx` (or inside `@pure`)
must move the call into an `fx` block. SDL/graphics and terminal screen-control
builtins are intentionally left ungated.

## 2026-06-27-2

**AST frontend is now the default (P7 cutover).** `parseAether()` parses straight
to the shared AST by default; the legacy text rewriter is retained as a runtime-
reversible fallback via `AETHER_PARSER=rewriter` (or `=legacy`), and
`AETHER_PARSER=ast` remains an explicit synonym for the default. Gate met:
RW-vs-AST parity 1819/1851 on the model corpus with **zero AST-worse** (the 32
divergences are AST-better or out-differs, where the AST path is the more correct
one -- correct error line numbers, no compound-line mis-parses). Three negative-case
diagnostics were aligned to the rewriter's wording so the curated suite stays green
under the new default: the declaration `cannot infer the type of '<x>'` error
(mixed string/number initializers like `tag + 1` now bail instead of mis-inferring
Int), the `type fields must end with ';', not ','.` type error, and the
`non-Void functions have a fallthrough path with no return value.` FLOW-001 check.

## 2026-06-27-1

**Digit separators in numeric literals.** Underscores may now appear between
digits in integer, hexadecimal, and floating-point literals (`1_000_000`,
`0xFF_FF`, `3.141_592`); they are cosmetic and stripped before the value is
parsed. A `_` is only part of the number when it sits between two digits, so a
leading/trailing `_` still begins/ends a separate token. Both frontends (the
legacy rewriter and the AST parser) accept them, via the shared rea lexer.

## 2026-06-26-1

**Compound-line parsing** (frontend rewriter): multiple constructs sharing a
single physical line now parse correctly. Previously a `type` field sharing a
line with the next method (`budgeted: Real;fn ingest(...)`) silently dropped the
method, orphaning its body, and a function body inlined on its signature line
(`fn main() { let x: T = ... }`) was left untranslated — both surfaced as
misleading `SYN-001` errors (`Unexpected token ELSE` / `COLON`) at the wrong
line. The Aether-to-Rea rewriter now normalizes run-on `type` members and inline
`fn`/`type` bodies onto their own lines before lowering. Value braces
(`new T {}`), if-expressions (`if c { a } else { b }`), and control one-liners
are left untouched, so already-canonical code is unaffected.

## 2026-06-23-1

First versioned release; baseline of the current language. Notable recent
language-affecting fixes already folded into this baseline:

- **Method-to-method receiver fix** (pscal-core): a method that calls another
  method on `self` while passing an argument no longer passes the receiver onto
  the first parameter. Restored quicksort and other method-heavy programs.
- **2D chained array indexing** (`dp[i][j]`) now returns the element rather than
  the inner row.
- **Integer-recursion argument coercion** (`n % 2`, `n / 2`): integer arguments
  to recursive calls no longer coerce through Real, fixing collatz-style programs.
