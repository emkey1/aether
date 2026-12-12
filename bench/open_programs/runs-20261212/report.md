# Open-ended programs (I9): open-programs-20261211

Category file `bench/open_programs/categories-20261211.json` (sha256 70f405d436ad75ee). Reported, not deciding (D98). First attempt only; no repairs.

A reply with no program (for example a budget spent on hidden reasoning) counts as not compiling; the per-run sections count them.

| Run | Items | Spec parsed | Compiles | Runs cleanly | Prints its spec's output | Confirmed specs | Matches the oracle | Silent wrong (of confirmed) | Spec wrong / unresolved | Self-consistent but wrong | Required features used | Near-duplicates |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| tuned | 140 | 133 | 75 of 133 (56%) | 75 of 133 (56%) | 29 of 133 (22%) | 39 | 25 of 39 (64%) | 0 of 39 (0%) | 43 / 51 | 0 | 298 of 344 (87%) | 0 |
| base | 140 | 140 | 109 of 140 (78%) | 106 of 140 (76%) | 50 of 140 (36%) | 37 | 28 of 37 (76%) | 1 of 37 (3%) | 33 / 70 | 0 | 325 of 360 (90%) | 0 |

## tuned

Model `qwen4-35b-a3b-tuned-i9`, guide `none`, grader `Aether Compiler Version: 2026-12-08-11 (1.2)` (sha256 4d25d182864d7fa8). Replies with no program: 0.

| Category | Spec parsed | Compiles | Runs cleanly | Prints its spec's output | Confirmed | Matches the oracle | Silent wrong | Required features used | Contract stops |
|---|---|---|---|---|---|---|---|---|---|
| Text processing | 20 of 20 | 16 of 20 (80%) | 16 of 20 (80%) | 6 of 20 (30%) | 7 | 6 of 7 (86%) | 0 of 7 (0%) | 50 of 60 (83%) | 0 |
| Records with methods | 20 of 20 | 20 of 20 (100%) | 20 of 20 (100%) | 8 of 20 (40%) | 6 | 6 of 6 (100%) | 0 of 6 (0%) | 60 of 60 (100%) | 0 |
| JSON and TOON | 15 of 20 | 8 of 15 (53%) | 8 of 15 (53%) | 4 of 15 (27%) | 7 | 3 of 7 (43%) | 0 of 7 (0%) | 24 of 30 (80%) | 0 |
| File effects | 19 of 20 | 5 of 19 (26%) | 5 of 19 (26%) | 3 of 19 (16%) | 5 | 2 of 5 (40%) | 0 of 5 (0%) | 55 of 57 (96%) | 0 |
| Contracts | 19 of 20 | 9 of 19 (47%) | 9 of 19 (47%) | 5 of 19 (26%) | 7 | 5 of 7 (71%) | 0 of 7 (0%) | 44 of 57 (77%) | 0 |
| Concurrency with par | 20 of 20 | 0 of 20 (0%) | 0 of 20 (0%) | 0 of 20 (0%) | 3 | 0 of 3 (0%) | 0 of 3 (0%) | 37 of 40 (92%) | 0 |
| Numeric work | 20 of 20 | 17 of 20 (85%) | 17 of 20 (85%) | 3 of 20 (15%) | 4 | 3 of 4 (75%) | 0 of 4 (0%) | 28 of 40 (70%) | 0 |

Failing programs by first diagnostic: ran, wrong output 46, SCOPE-001 23, SYN-001 12, PAR-002 12, ANN-001 3, PAR-001 3, FX-001 2, TOON-001 2, TYPE-001 1.

Names not in scope (what it reached for): `rename` 7, `create_file` 2, `Text` 2, `json_parse` 2, `basisPoints` 1, `pi` 1, `format_int` 1, `file_size` 1, `PI` 1, `indexOf` 1, `chrAt` 1, `json_key` 1, `toon_toon_doc` 1, `int_len` 1.

Features in its programs (any category): loop 118, record_array 98, user_fn 86, type_decl 58, real_math 53, pure 41, text_builtin 30, int_math 22, method 21, file_write 19, file_query 18, file_read 18, pre 17, par 17, post 15, toon_nav 13, toon_parse 11, tuple_return 1.

## base

Model `qwen4-35b-a3b-base-i9`, guide `medium`, grader `Aether Compiler Version: 2026-12-08-11 (1.2)` (sha256 4d25d182864d7fa8). Replies with no program: 0.

| Category | Spec parsed | Compiles | Runs cleanly | Prints its spec's output | Confirmed | Matches the oracle | Silent wrong | Required features used | Contract stops |
|---|---|---|---|---|---|---|---|---|---|
| Text processing | 20 of 20 | 10 of 20 (50%) | 9 of 20 (45%) | 1 of 20 (5%) | 2 | 0 of 2 (0%) | 1 of 2 (50%) | 46 of 60 (77%) | 0 |
| Records with methods | 20 of 20 | 20 of 20 (100%) | 20 of 20 (100%) | 10 of 20 (50%) | 10 | 10 of 10 (100%) | 0 of 10 (0%) | 60 of 60 (100%) | 0 |
| JSON and TOON | 20 of 20 | 18 of 20 (90%) | 18 of 20 (90%) | 8 of 20 (40%) | 3 | 3 of 3 (100%) | 0 of 3 (0%) | 40 of 40 (100%) | 0 |
| File effects | 20 of 20 | 19 of 20 (95%) | 18 of 20 (90%) | 13 of 20 (65%) | 1 | 1 of 1 (100%) | 0 of 1 (0%) | 57 of 60 (95%) | 0 |
| Contracts | 20 of 20 | 14 of 20 (70%) | 13 of 20 (65%) | 7 of 20 (35%) | 10 | 5 of 10 (50%) | 0 of 10 (0%) | 48 of 60 (80%) | 1 |
| Concurrency with par | 20 of 20 | 15 of 20 (75%) | 15 of 20 (75%) | 6 of 20 (30%) | 5 | 4 of 5 (80%) | 0 of 5 (0%) | 40 of 40 (100%) | 0 |
| Numeric work | 20 of 20 | 13 of 20 (65%) | 13 of 20 (65%) | 5 of 20 (25%) | 6 | 5 of 6 (83%) | 0 of 6 (0%) | 34 of 40 (85%) | 0 |

Failing programs by first diagnostic: ran, wrong output 56, SYN-001 23, ARR-003 2, CON-001 1, ENTRY-001 1, SCOPE-001 1, ANN-001 1, PAR-002 1, BUILT-002 1, NAME-001 1, TYPE-001 1, FIELD-003 1.

Names not in scope (what it reached for): `FAVOR_COST_PER_GUEST` 1.

Features in its programs (any category): loop 121, record_array 105, user_fn 104, type_decl 82, real_math 78, pure 63, text_builtin 53, method 42, int_math 33, par 20, toon_nav 20, toon_parse 20, file_query 19, file_read 19, file_write 19, pre 15, post 14, map 8, tuple_return 3.

