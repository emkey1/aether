# Open-ended programs (I9): open-programs-20261211

Category file `bench/open_programs/categories-20261211.json` (sha256 70f405d436ad75ee). Reported, not deciding (D98). First attempt only; no repairs.

A reply with no program (for example a budget spent on hidden reasoning) counts as not compiling; the per-run sections count them.

| Run | Items | Spec parsed | Compiles | Runs cleanly | Prints its spec's output | Confirmed specs | Matches the oracle | Silent wrong (of confirmed) | Spec wrong / unresolved | Self-consistent but wrong | Required features used | Near-duplicates |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| s42-none | 140 | 128 | 94 of 128 (73%) | 92 of 128 (72%) | 50 of 128 (39%) | 66 | 44 of 66 (67%) | 2 of 66 (3%) | 29 / 33 | 1 | 307 of 325 (94%) | 1 |
| v4-none | 140 | 127 | 80 of 127 (63%) | 80 of 127 (63%) | 42 of 127 (33%) | 66 | 39 of 66 (59%) | 3 of 66 (5%) | 31 / 30 | 0 | 303 of 323 (94%) | 0 |
| tuned | 140 | 133 | 75 of 133 (56%) | 75 of 133 (56%) | 29 of 133 (22%) | 44 | 27 of 44 (61%) | 0 of 44 (0%) | 47 / 42 | 0 | 298 of 344 (87%) | 0 |
| v5-none | 140 | 109 | 85 of 109 (78%) | 81 of 109 (74%) | 40 of 109 (37%) | 55 | 37 of 55 (67%) | 6 of 55 (11%) | 36 / 18 | 0 | 259 of 274 (95%) | 0 |
| base | 140 | 140 | 109 of 140 (78%) | 106 of 140 (76%) | 50 of 140 (36%) | 39 | 32 of 39 (82%) | 0 of 39 (0%) | 34 / 67 | 1 | 325 of 360 (90%) | 0 |
| qwen4-medium | 140 | 137 | 118 of 137 (86%) | 114 of 137 (83%) | 41 of 137 (30%) | 36 | 31 of 36 (86%) | 0 of 36 (0%) | 50 / 51 | 1 | 328 of 352 (93%) | 0 |
| s42-small | 140 | 130 | 79 of 130 (61%) | 73 of 130 (56%) | 34 of 130 (26%) | 44 | 25 of 44 (57%) | 3 of 44 (7%) | 48 / 38 | 1 | 306 of 333 (92%) | 0 |

## s42-none

Model `i9-s42-none`, guide `none`, grader `Aether Compiler Version: 2026-12-08-11 (1.2)` (sha256 4d25d182864d7fa8). Replies with no program: 0.

| Category | Spec parsed | Compiles | Runs cleanly | Prints its spec's output | Confirmed | Matches the oracle | Silent wrong | Required features used | Contract stops |
|---|---|---|---|---|---|---|---|---|---|
| Text processing | 19 of 20 | 18 of 19 (95%) | 18 of 19 (95%) | 2 of 19 (11%) | 2 | 2 of 2 (100%) | 0 of 2 (0%) | 48 of 57 (84%) | 0 |
| Records with methods | 20 of 20 | 20 of 20 (100%) | 20 of 20 (100%) | 13 of 20 (65%) | 14 | 13 of 14 (93%) | 1 of 14 (7%) | 60 of 60 (100%) | 0 |
| JSON and TOON | 20 of 20 | 17 of 20 (85%) | 16 of 20 (80%) | 15 of 20 (75%) | 17 | 14 of 17 (82%) | 0 of 17 (0%) | 40 of 40 (100%) | 0 |
| File effects | 19 of 20 | 16 of 19 (84%) | 16 of 19 (84%) | 10 of 19 (53%) | 7 | 5 of 7 (71%) | 1 of 7 (14%) | 56 of 57 (98%) | 0 |
| Contracts | 11 of 20 | 8 of 11 (73%) | 8 of 11 (73%) | 6 of 11 (55%) | 9 | 6 of 9 (67%) | 0 of 9 (0%) | 32 of 33 (97%) | 0 |
| Concurrency with par | 20 of 20 | 0 of 20 (0%) | 0 of 20 (0%) | 0 of 20 (0%) | 13 | 0 of 13 (0%) | 0 of 13 (0%) | 39 of 40 (98%) | 0 |
| Numeric work | 19 of 20 | 15 of 19 (79%) | 14 of 19 (74%) | 4 of 19 (21%) | 4 | 4 of 4 (100%) | 0 of 4 (0%) | 32 of 38 (84%) | 0 |

Failing programs by first diagnostic: ran, wrong output 42, PAR-002 19, SCOPE-001 9, SYN-001 2, TYPE-001 2, (no code) 1, BUILT-002 1, AETH-RUNTIME-TOON-KEY-ARGS 1, TOON-001 1.

Names not in scope (what it reached for): `rename` 2, `area` 1, `isPositive` 1, `file_size` 1, `math` 1, `par_spawn` 1, `Text` 1, `toon_text` 1.

Features in its programs (any category): loop 87, user_fn 68, record_array 52, type_decl 41, real_math 30, int_math 30, method 20, toon_nav 20, toon_parse 20, file_query 19, file_write 19, par 19, file_read 18, text_builtin 17, post 11, pre 11, pure 11, map 1.

Near-duplicates of a training record: toon-06 (0.50, `102_toon_doc_root_bridge`).

## v4-none

Model `i9-v4-none`, guide `none`, grader `Aether Compiler Version: 2026-12-08-11 (1.2)` (sha256 4d25d182864d7fa8). Replies with no program: 0.

| Category | Spec parsed | Compiles | Runs cleanly | Prints its spec's output | Confirmed | Matches the oracle | Silent wrong | Required features used | Contract stops |
|---|---|---|---|---|---|---|---|---|---|
| Text processing | 19 of 20 | 18 of 19 (95%) | 18 of 19 (95%) | 4 of 19 (21%) | 4 | 4 of 4 (100%) | 0 of 4 (0%) | 47 of 57 (82%) | 0 |
| Records with methods | 20 of 20 | 20 of 20 (100%) | 20 of 20 (100%) | 8 of 20 (40%) | 9 | 8 of 9 (89%) | 1 of 9 (11%) | 60 of 60 (100%) | 0 |
| JSON and TOON | 19 of 20 | 16 of 19 (84%) | 16 of 19 (84%) | 14 of 19 (74%) | 17 | 14 of 17 (82%) | 1 of 17 (6%) | 37 of 38 (97%) | 0 |
| File effects | 20 of 20 | 2 of 20 (10%) | 2 of 20 (10%) | 1 of 20 (5%) | 8 | 1 of 8 (12%) | 0 of 8 (0%) | 59 of 60 (98%) | 0 |
| Contracts | 10 of 20 | 9 of 10 (90%) | 9 of 10 (90%) | 7 of 10 (70%) | 5 | 5 of 5 (100%) | 0 of 5 (0%) | 26 of 30 (87%) | 0 |
| Concurrency with par | 19 of 20 | 0 of 19 (0%) | 0 of 19 (0%) | 0 of 19 (0%) | 13 | 0 of 13 (0%) | 0 of 13 (0%) | 38 of 38 (100%) | 0 |
| Numeric work | 20 of 20 | 15 of 20 (75%) | 15 of 20 (75%) | 8 of 20 (40%) | 10 | 7 of 10 (70%) | 1 of 10 (10%) | 36 of 40 (90%) | 0 |

Failing programs by first diagnostic: ran, wrong output 38, SCOPE-001 26, PAR-002 18, SYN-001 2, TYPE-001 1.

Names not in scope (what it reached for): `rename` 16, `pi` 2, `format_int` 2, `base` 1, `create_file` 1, `mstream_open` 1, `PI` 1, `reverse` 1, `toon_parse_json` 1.

Features in its programs (any category): loop 70, record_array 50, user_fn 49, type_decl 39, real_math 38, int_math 24, file_query 20, file_read 20, method 20, file_write 19, par 19, toon_nav 19, toon_parse 18, text_builtin 16, post 10, pre 10, pure 6, map 4.

## tuned

Model `qwen4-35b-a3b-tuned-i9`, guide `none`, grader `Aether Compiler Version: 2026-12-08-11 (1.2)` (sha256 4d25d182864d7fa8). Replies with no program: 0.

| Category | Spec parsed | Compiles | Runs cleanly | Prints its spec's output | Confirmed | Matches the oracle | Silent wrong | Required features used | Contract stops |
|---|---|---|---|---|---|---|---|---|---|
| Text processing | 20 of 20 | 16 of 20 (80%) | 16 of 20 (80%) | 6 of 20 (30%) | 8 | 6 of 8 (75%) | 0 of 8 (0%) | 50 of 60 (83%) | 0 |
| Records with methods | 20 of 20 | 20 of 20 (100%) | 20 of 20 (100%) | 8 of 20 (40%) | 7 | 7 of 7 (100%) | 0 of 7 (0%) | 60 of 60 (100%) | 0 |
| JSON and TOON | 15 of 20 | 8 of 15 (53%) | 8 of 15 (53%) | 4 of 15 (27%) | 8 | 3 of 8 (38%) | 0 of 8 (0%) | 24 of 30 (80%) | 0 |
| File effects | 19 of 20 | 5 of 19 (26%) | 5 of 19 (26%) | 3 of 19 (16%) | 7 | 3 of 7 (43%) | 0 of 7 (0%) | 55 of 57 (96%) | 0 |
| Contracts | 19 of 20 | 9 of 19 (47%) | 9 of 19 (47%) | 5 of 19 (26%) | 8 | 5 of 8 (62%) | 0 of 8 (0%) | 44 of 57 (77%) | 0 |
| Concurrency with par | 20 of 20 | 0 of 20 (0%) | 0 of 20 (0%) | 0 of 20 (0%) | 2 | 0 of 2 (0%) | 0 of 2 (0%) | 37 of 40 (92%) | 0 |
| Numeric work | 20 of 20 | 17 of 20 (85%) | 17 of 20 (85%) | 3 of 20 (15%) | 4 | 3 of 4 (75%) | 0 of 4 (0%) | 28 of 40 (70%) | 0 |

Failing programs by first diagnostic: ran, wrong output 46, SCOPE-001 23, SYN-001 12, PAR-002 12, ANN-001 3, PAR-001 3, FX-001 2, TOON-001 2, TYPE-001 1.

Names not in scope (what it reached for): `rename` 7, `create_file` 2, `Text` 2, `json_parse` 2, `basisPoints` 1, `pi` 1, `format_int` 1, `file_size` 1, `PI` 1, `indexOf` 1, `chrAt` 1, `json_key` 1, `toon_toon_doc` 1, `int_len` 1.

Features in its programs (any category): loop 118, record_array 98, user_fn 86, type_decl 58, real_math 53, pure 41, text_builtin 30, int_math 22, method 21, file_write 19, file_query 18, file_read 18, pre 17, par 17, post 15, toon_nav 13, toon_parse 11, tuple_return 1.

## v5-none

Model `i9-v5-none`, guide `none`, grader `Aether Compiler Version: 2026-12-08-11 (1.2)` (sha256 4d25d182864d7fa8). Replies with no program: 0.

| Category | Spec parsed | Compiles | Runs cleanly | Prints its spec's output | Confirmed | Matches the oracle | Silent wrong | Required features used | Contract stops |
|---|---|---|---|---|---|---|---|---|---|
| Text processing | 20 of 20 | 18 of 20 (90%) | 18 of 20 (90%) | 7 of 20 (35%) | 7 | 7 of 7 (100%) | 0 of 7 (0%) | 52 of 60 (87%) | 0 |
| Records with methods | 16 of 20 | 16 of 16 (100%) | 16 of 16 (100%) | 8 of 16 (50%) | 9 | 8 of 9 (89%) | 1 of 9 (11%) | 48 of 48 (100%) | 0 |
| JSON and TOON | 18 of 20 | 16 of 18 (89%) | 12 of 18 (67%) | 9 of 18 (50%) | 13 | 8 of 13 (62%) | 1 of 13 (8%) | 36 of 36 (100%) | 0 |
| File effects | 17 of 20 | 14 of 17 (82%) | 14 of 17 (82%) | 9 of 17 (53%) | 12 | 8 of 12 (67%) | 2 of 12 (17%) | 51 of 51 (100%) | 0 |
| Contracts | 3 of 20 | 3 of 3 (100%) | 3 of 3 (100%) | 2 of 3 (67%) | 2 | 2 of 2 (100%) | 0 of 2 (0%) | 9 of 9 (100%) | 0 |
| Concurrency with par | 15 of 20 | 5 of 15 (33%) | 5 of 15 (33%) | 3 of 15 (20%) | 9 | 3 of 9 (33%) | 1 of 9 (11%) | 30 of 30 (100%) | 0 |
| Numeric work | 20 of 20 | 13 of 20 (65%) | 13 of 20 (65%) | 2 of 20 (10%) | 3 | 1 of 3 (33%) | 1 of 3 (33%) | 33 of 40 (82%) | 0 |

Failing programs by first diagnostic: ran, wrong output 41, SCOPE-001 10, PAR-002 10, AETH-RUNTIME-TOON-PARSE 3, FX-001 1, TYPE-001 1, AETH-RUNTIME-ARG-TYPE 1, SYN-001 1, NAME-001 1.

Names not in scope (what it reached for): `pi` 4, `file_size` 2, `rand` 1, `atan` 1, `t_len` 1, `reverse` 1.

Features in its programs (any category): loop 79, user_fn 48, type_decl 33, record_array 32, int_math 25, real_math 25, text_builtin 19, toon_nav 18, toon_parse 18, file_query 17, file_read 17, file_write 17, method 16, par 15, pure 7, post 3, pre 3, tuple_return 3, map 1.

## base

Model `qwen4-35b-a3b-base-i9`, guide `medium`, grader `Aether Compiler Version: 2026-12-08-11 (1.2)` (sha256 4d25d182864d7fa8). Replies with no program: 0.

| Category | Spec parsed | Compiles | Runs cleanly | Prints its spec's output | Confirmed | Matches the oracle | Silent wrong | Required features used | Contract stops |
|---|---|---|---|---|---|---|---|---|---|
| Text processing | 20 of 20 | 10 of 20 (50%) | 9 of 20 (45%) | 1 of 20 (5%) | 2 | 1 of 2 (50%) | 0 of 2 (0%) | 46 of 60 (77%) | 0 |
| Records with methods | 20 of 20 | 20 of 20 (100%) | 20 of 20 (100%) | 10 of 20 (50%) | 9 | 9 of 9 (100%) | 0 of 9 (0%) | 60 of 60 (100%) | 0 |
| JSON and TOON | 20 of 20 | 18 of 20 (90%) | 18 of 20 (90%) | 8 of 20 (40%) | 3 | 3 of 3 (100%) | 0 of 3 (0%) | 40 of 40 (100%) | 0 |
| File effects | 20 of 20 | 19 of 20 (95%) | 18 of 20 (90%) | 13 of 20 (65%) | 4 | 4 of 4 (100%) | 0 of 4 (0%) | 57 of 60 (95%) | 0 |
| Contracts | 20 of 20 | 14 of 20 (70%) | 13 of 20 (65%) | 7 of 20 (35%) | 11 | 6 of 11 (55%) | 0 of 11 (0%) | 48 of 60 (80%) | 1 |
| Concurrency with par | 20 of 20 | 15 of 20 (75%) | 15 of 20 (75%) | 6 of 20 (30%) | 5 | 4 of 5 (80%) | 0 of 5 (0%) | 40 of 40 (100%) | 0 |
| Numeric work | 20 of 20 | 13 of 20 (65%) | 13 of 20 (65%) | 5 of 20 (25%) | 5 | 5 of 5 (100%) | 0 of 5 (0%) | 34 of 40 (85%) | 0 |

Failing programs by first diagnostic: ran, wrong output 56, SYN-001 23, ARR-003 2, CON-001 1, ENTRY-001 1, SCOPE-001 1, ANN-001 1, PAR-002 1, BUILT-002 1, NAME-001 1, TYPE-001 1, FIELD-003 1.

Names not in scope (what it reached for): `FAVOR_COST_PER_GUEST` 1.

Features in its programs (any category): loop 121, record_array 105, user_fn 104, type_decl 82, real_math 78, pure 63, text_builtin 53, method 42, int_math 33, par 20, toon_nav 20, toon_parse 20, file_query 19, file_read 19, file_write 19, pre 15, post 14, map 8, tuple_return 3.

## qwen4-medium

Model `i9-qwen4-medium`, guide `medium`, grader `Aether Compiler Version: 2026-12-08-11 (1.2)` (sha256 4d25d182864d7fa8). Replies with no program: 0.

| Category | Spec parsed | Compiles | Runs cleanly | Prints its spec's output | Confirmed | Matches the oracle | Silent wrong | Required features used | Contract stops |
|---|---|---|---|---|---|---|---|---|---|
| Text processing | 19 of 20 | 16 of 19 (84%) | 14 of 19 (74%) | 5 of 19 (26%) | 6 | 5 of 6 (83%) | 0 of 6 (0%) | 51 of 57 (89%) | 0 |
| Records with methods | 20 of 20 | 19 of 20 (95%) | 19 of 20 (95%) | 6 of 20 (30%) | 6 | 6 of 6 (100%) | 0 of 6 (0%) | 60 of 60 (100%) | 0 |
| JSON and TOON | 20 of 20 | 20 of 20 (100%) | 20 of 20 (100%) | 6 of 20 (30%) | 5 | 5 of 5 (100%) | 0 of 5 (0%) | 40 of 40 (100%) | 0 |
| File effects | 20 of 20 | 19 of 20 (95%) | 17 of 20 (85%) | 10 of 20 (50%) | 4 | 3 of 4 (75%) | 0 of 4 (0%) | 60 of 60 (100%) | 0 |
| Contracts | 19 of 20 | 15 of 19 (79%) | 15 of 19 (79%) | 4 of 19 (21%) | 5 | 3 of 5 (60%) | 0 of 5 (0%) | 49 of 57 (86%) | 0 |
| Concurrency with par | 20 of 20 | 12 of 20 (60%) | 12 of 20 (60%) | 8 of 20 (40%) | 8 | 7 of 8 (88%) | 0 of 8 (0%) | 39 of 40 (98%) | 0 |
| Numeric work | 19 of 20 | 17 of 19 (89%) | 17 of 19 (89%) | 2 of 19 (11%) | 2 | 2 of 2 (100%) | 0 of 2 (0%) | 29 of 38 (76%) | 0 |

Failing programs by first diagnostic: ran, wrong output 73, ANN-001 4, SCOPE-001 3, SYN-001 3, PAR-001 3, TYPE-001 2, AETH-RUNTIME-FILE 2, PAR-002 1, FIELD-002 1, FIELD-003 1, BUILT-002 1, ARR-003 1, AETH-RUNTIME-STACK-OVERFLOW 1.

Names not in scope (what it reached for): `cases` 1, `daysLate` 1, `pi` 1.

Features in its programs (any category): loop 131, record_array 107, user_fn 99, real_math 79, type_decl 70, pure 67, text_builtin 48, method 39, int_math 26, toon_nav 21, toon_parse 21, file_query 20, file_read 20, file_write 20, post 19, pre 19, par 19, map 6.

## s42-small

Model `i9-s42-small`, guide `small`, grader `Aether Compiler Version: 2026-12-08-11 (1.2)` (sha256 4d25d182864d7fa8). Replies with no program: 0.

| Category | Spec parsed | Compiles | Runs cleanly | Prints its spec's output | Confirmed | Matches the oracle | Silent wrong | Required features used | Contract stops |
|---|---|---|---|---|---|---|---|---|---|
| Text processing | 17 of 20 | 15 of 17 (88%) | 14 of 17 (82%) | 2 of 17 (12%) | 1 | 1 of 1 (100%) | 0 of 1 (0%) | 47 of 51 (92%) | 0 |
| Records with methods | 19 of 20 | 15 of 19 (79%) | 13 of 19 (68%) | 5 of 19 (26%) | 7 | 4 of 7 (57%) | 1 of 7 (14%) | 55 of 57 (96%) | 0 |
| JSON and TOON | 19 of 20 | 14 of 19 (74%) | 14 of 19 (74%) | 11 of 19 (58%) | 12 | 9 of 12 (75%) | 0 of 12 (0%) | 38 of 38 (100%) | 0 |
| File effects | 20 of 20 | 17 of 20 (85%) | 15 of 20 (75%) | 8 of 20 (40%) | 8 | 4 of 8 (50%) | 2 of 8 (25%) | 60 of 60 (100%) | 0 |
| Contracts | 17 of 20 | 8 of 17 (47%) | 7 of 17 (41%) | 6 of 17 (35%) | 9 | 5 of 9 (56%) | 0 of 9 (0%) | 44 of 51 (86%) | 1 |
| Concurrency with par | 18 of 20 | 0 of 18 (0%) | 0 of 18 (0%) | 0 of 18 (0%) | 3 | 0 of 3 (0%) | 0 of 3 (0%) | 36 of 36 (100%) | 0 |
| Numeric work | 20 of 20 | 10 of 20 (50%) | 10 of 20 (50%) | 2 of 20 (10%) | 4 | 2 of 4 (50%) | 0 of 4 (0%) | 26 of 40 (65%) | 0 |

Failing programs by first diagnostic: ran, wrong output 39, PAR-002 18, BUILT-002 12, SCOPE-001 9, ANN-001 7, AETH-RUNTIME-FILE 2, AETH-RUNTIME-ARG-TYPE 2, SYN-001 1, CON-001 1, FX-001 1, TUP-001 1, NAME-001 1, ARR-003 1, TOON-001 1.

Names not in scope (what it reached for): `pi` 3, `Int` 2, `finalLines` 1, `remainder` 1, `self` 1, `qty` 1.

Features in its programs (any category): loop 111, user_fn 82, record_array 66, pure 61, type_decl 41, real_math 35, text_builtin 29, method 28, int_math 22, toon_nav 22, toon_parse 22, file_query 20, file_read 20, file_write 20, pre 18, par 18, post 17, tuple_return 11, map 5.

