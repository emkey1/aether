# I9-F, fixed specifications: open-programs-fixed-20261214

Fixed-spec file `bench/open_programs/fixed-20261214.json` (sha256 9960e97fa8339dc0): 280 specifications, 40 per category, written by `deepseek/deepseek-v4.1-flash` (guide `medium`) and confirmed by both judges (`mistralai/mistral-large-2512`, `qwen/qwen3.8-flash`). First attempt only; no repairs. Deciding (D126).

A program passes when it compiles, runs cleanly and prints the confirmed output, without holding more than half of the output's digit-bearing lines as fixed strings (counted under Copied).

| Run | Model | Guide | Passes | Compiles | Runs cleanly | Silent wrong | Copied output | No program | Required features used |
|---|---|---|---|---|---|---|---|---|---|
| v5-none | `i9f-v5-none` | none | 240 of 280 (86%) | 252 of 280 (90%) | 251 of 280 (90%) | 11 | 0 | 0 | 713 of 720 (99%) |
| s42-none | `i9f-s42-none` | none | 222 of 280 (79%) | 234 of 280 (84%) | 232 of 280 (83%) | 10 | 0 | 0 | 687 of 720 (95%) |
| v4-none | `i9f-v4-none` | none | 223 of 280 (80%) | 235 of 280 (84%) | 234 of 280 (84%) | 11 | 0 | 0 | 689 of 720 (96%) |
| v3-none | `i9f-v3-none` | none | 219 of 280 (78%) | 231 of 280 (82%) | 229 of 280 (82%) | 10 | 0 | 0 | 688 of 720 (96%) |
| q4v2-none | `i9f-q4v2-none` | none | 259 of 280 (92%) | 262 of 280 (94%) | 262 of 280 (94%) | 3 | 0 | 0 | 694 of 720 (96%) |
| q4v1-none | `i9f-q4v1-none` | none | 242 of 280 (86%) | 249 of 280 (89%) | 248 of 280 (89%) | 6 | 0 | 0 | 690 of 720 (96%) |
| q4v1-medium | `i9f-q4v1-medium` | medium | 264 of 280 (94%) | 270 of 280 (96%) | 269 of 280 (96%) | 5 | 0 | 0 | 702 of 720 (98%) |
| q4base-medium | `i9f-q4base-medium` | medium | 246 of 280 (88%) | 256 of 280 (91%) | 255 of 280 (91%) | 9 | 0 | 0 | 709 of 720 (98%) |
| flash2-none | `i9f-flash2-none` | none | 259 of 280 (92%) | 262 of 280 (94%) | 262 of 280 (94%) | 3 | 0 | 0 | 712 of 720 (99%) |
| flash1-none | `i9f-flash1-none` | none | 247 of 280 (88%) | 251 of 280 (90%) | 251 of 280 (90%) | 4 | 0 | 0 | 693 of 720 (96%) |
| v5s800-none | `i9f-v5s800-none` | none | 232 of 280 (83%) | 249 of 280 (89%) | 248 of 280 (89%) | 16 | 0 | 0 | 715 of 720 (99%) |
| q4v2s375-none | `i9f-q4v2s375-none` | none | 254 of 280 (91%) | 261 of 280 (93%) | 260 of 280 (93%) | 6 | 0 | 0 | 705 of 720 (98%) |
| q4v2s42-none | `i9f-q4v2s42-none` | none | 260 of 280 (93%) | 266 of 280 (95%) | 265 of 280 (95%) | 5 | 0 | 0 | 701 of 720 (97%) |

Passes by category (of 40):

| Category | v5-none | s42-none | v4-none | v3-none | q4v2-none | q4v1-none | q4v1-medium | q4base-medium | flash2-none | flash1-none | v5s800-none | q4v2s375-none | q4v2s42-none |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Text processing | 34 | 37 | 37 | 35 | 39 | 37 | 38 | 35 | 39 | 38 | 35 | 39 | 38 |
| Records with methods | 39 | 39 | 37 | 40 | 40 | 38 | 40 | 37 | 40 | 39 | 36 | 40 | 38 |
| JSON and TOON | 35 | 35 | 35 | 37 | 38 | 34 | 38 | 38 | 39 | 36 | 31 | 33 | 36 |
| File effects | 27 | 16 | 15 | 12 | 35 | 25 | 40 | 39 | 30 | 31 | 23 | 33 | 39 |
| Contracts | 38 | 29 | 36 | 31 | 37 | 36 | 36 | 31 | 36 | 28 | 38 | 39 | 38 |
| Concurrency with par | 37 | 32 | 30 | 32 | 37 | 39 | 40 | 35 | 39 | 39 | 36 | 37 | 39 |
| Numeric work | 30 | 34 | 33 | 32 | 33 | 33 | 32 | 31 | 36 | 36 | 33 | 33 | 32 |

Paired, new minus old (95% percentile bootstrap over the specifications, seed 7, 20,000 resamples; McNemar's exact test on the discordant pairs). Better: the interval is above zero.

| New − old | Both pass | New only | Old only | Neither | Difference (points) | 95% interval | McNemar p | Reading |
|---|---|---|---|---|---|---|---|---|
| v5-none − s42-none | 203 | 37 | 19 | 21 | +6.4 | [+1.1, +11.4] | 0.0222 | better |
| v5-none − v4-none | 209 | 31 | 14 | 26 | +6.1 | [+1.4, +10.7] | 0.0161 | better |
| v5-none − v3-none | 204 | 36 | 15 | 25 | +7.5 | [+2.5, +12.5] | 0.0046 | better |
| q4v2-none − q4v1-none | 234 | 25 | 8 | 13 | +6.1 | [+2.1, +10.0] | 0.00455 | better |
| flash2-none − flash1-none | 238 | 21 | 9 | 12 | +4.3 | [+0.7, +8.2] | 0.0428 | better |
| q4v1-medium − q4v1-none | 238 | 26 | 4 | 12 | +7.9 | [+4.3, +11.8] | 5.95e-05 | better |
| q4base-medium − q4v1-none | 219 | 27 | 23 | 11 | +1.4 | [-3.6, +6.4] | 0.672 | not separable |
| q4base-medium − q4v1-medium | 241 | 5 | 23 | 11 | -6.4 | [-10.0, -2.9] | 0.000912 | worse |
| q4v2-none − q4base-medium | 237 | 22 | 9 | 12 | +4.6 | [+0.7, +8.6] | 0.0294 | better |
| s42-none − v3-none | 202 | 20 | 17 | 41 | +1.1 | [-3.2, +5.4] | 0.743 | not separable |
| v5s800-none − v5-none | 218 | 14 | 22 | 26 | -2.9 | [-7.1, +1.1] | 0.243 | not separable |
| q4v2s375-none − q4v2-none | 247 | 7 | 12 | 14 | -1.8 | [-5.0, +1.1] | 0.359 | not separable |
| v5s800-none − s42-none | 198 | 34 | 24 | 24 | +3.6 | [-1.8, +8.9] | 0.237 | not separable |
| q4v2s375-none − q4v1-none | 232 | 22 | 10 | 16 | +4.3 | [+0.4, +8.2] | 0.0501 | better |
| q4v2s42-none − q4v1-none | 237 | 23 | 5 | 15 | +6.4 | [+2.9, +10.4] | 0.000912 | better |
| q4v2s42-none − q4v2-none | 249 | 11 | 10 | 10 | +0.4 | [-2.9, +3.6] | 1 | not separable |

## v5-none

Model `i9f-v5-none`, guide `none`, grader `Aether Compiler Version: 2026-12-08-11 (1.2)` (sha256 4d25d182864d7fa8).

Failing programs by first diagnostic: SCOPE-001 12, ran, wrong output 11, SYN-001 6, NAME-001 5, TYPE-001 2, PAR-002 2, AETH-RUNTIME-ARG-TYPE 1, FX-001 1.

Names not in scope (what it reached for): `ignore` 5, `atan` 4, `reverse` 1, `existsBefore` 1, `popcount` 1.

## s42-none

Model `i9f-s42-none`, guide `none`, grader `Aether Compiler Version: 2026-12-08-11 (1.2)` (sha256 4d25d182864d7fa8).

Failing programs by first diagnostic: SCOPE-001 21, ran, wrong output 10, PAR-002 8, SYN-001 5, FX-001 5, ANN-001 3, NAME-001 3, AETH-RUNTIME-ARG-TYPE 2, BUILT-002 1.

Names not in scope (what it reached for): `PI` 7, `rename` 6, `remove_file` 4, `ignore` 1, `file_delete` 1, `bisis` 1.

## v4-none

Model `i9f-v4-none`, guide `none`, grader `Aether Compiler Version: 2026-12-08-11 (1.2)` (sha256 4d25d182864d7fa8).

Failing programs by first diagnostic: SCOPE-001 19, ran, wrong output 11, PAR-002 10, FX-001 7, NAME-001 5, SYN-001 4, AETH-RUNTIME-NOT-FUNCTION 1.

Names not in scope (what it reached for): `rename` 13, `remove_file` 2, `map` 1, `temp1` 1, `file_delete` 1, `PI` 1.

## v3-none

Model `i9f-v3-none`, guide `none`, grader `Aether Compiler Version: 2026-12-08-11 (1.2)` (sha256 4d25d182864d7fa8).

Failing programs by first diagnostic: SCOPE-001 19, SYN-001 11, ran, wrong output 10, PAR-002 7, FX-001 6, TYPE-001 3, NAME-001 3, AETH-RUNTIME-ARG-TYPE 2.

Names not in scope (what it reached for): `rename` 10, `PI` 6, `remove_file` 2, `DIAG_A` 1.

## q4v2-none

Model `i9f-q4v2-none`, guide `none`, grader `Aether Compiler Version: 2026-12-08-11 (1.2)` (sha256 4d25d182864d7fa8).

Failing programs by first diagnostic: NAME-001 6, FX-001 5, SYN-001 4, ran, wrong output 3, SCOPE-001 1, BUILT-002 1, PAR-002 1.

Names not in scope (what it reached for): `Text_lower` 1.

## q4v1-none

Model `i9f-q4v1-none`, guide `none`, grader `Aether Compiler Version: 2026-12-08-11 (1.2)` (sha256 4d25d182864d7fa8).

Failing programs by first diagnostic: SCOPE-001 9, FX-001 7, SYN-001 7, ran, wrong output 6, NAME-001 6, AETH-RUNTIME-ARG-TYPE 1, BUILT-002 1, PAR-002 1.

Names not in scope (what it reached for): `rename` 5, `Text` 1, `waxOz` 1, `key` 1, `readln` 1.

## q4v1-medium

Model `i9f-q4v1-medium`, guide `medium`, grader `Aether Compiler Version: 2026-12-08-11 (1.2)` (sha256 4d25d182864d7fa8).

Failing programs by first diagnostic: NAME-001 6, ran, wrong output 5, SYN-001 3, AETH-RUNTIME-ARG-TYPE 1, SCOPE-001 1.

Names not in scope (what it reached for): `int_to_real` 1.

## q4base-medium

Model `i9f-q4base-medium`, guide `medium`, grader `Aether Compiler Version: 2026-12-08-11 (1.2)` (sha256 4d25d182864d7fa8).

Failing programs by first diagnostic: SYN-001 10, ran, wrong output 9, NAME-001 6, ANN-001 4, AETH-RUNTIME-STACK-OVERFLOW 1, ENTRY-001 1, FUNC-001 1, SCOPE-001 1, PAR-002 1.

Names not in scope (what it reached for): `d` 1.

## flash2-none

Model `i9f-flash2-none`, guide `none`, grader `Aether Compiler Version: 2026-12-08-11 (1.2)` (sha256 4d25d182864d7fa8).

Failing programs by first diagnostic: SYN-001 8, NAME-001 6, SCOPE-001 3, ran, wrong output 3, PAR-002 1.

Names not in scope (what it reached for): `map_len` 1, `try_delete_file` 1, `remove_file` 1.

## flash1-none

Model `i9f-flash1-none`, guide `none`, grader `Aether Compiler Version: 2026-12-08-11 (1.2)` (sha256 4d25d182864d7fa8).

Failing programs by first diagnostic: ANN-001 11, SYN-001 7, SCOPE-001 6, ran, wrong output 4, FX-001 3, PAR-002 1, NAME-001 1.

Names not in scope (what it reached for): `ignore` 2, `distinct` 1, `rename` 1, `remove_file` 1, `fileExists` 1.

## v5s800-none

Model `i9f-v5s800-none`, guide `none`, grader `Aether Compiler Version: 2026-12-08-11 (1.2)` (sha256 4d25d182864d7fa8).

Failing programs by first diagnostic: ran, wrong output 16, FX-001 11, SCOPE-001 6, NAME-001 5, SYN-001 4, TYPE-001 2, PAR-002 2, AETH-RUNTIME-STACK-OVERFLOW 1, PAR-001 1.

Names not in scope (what it reached for): `ignore` 2, `reverse` 1, `file_delete` 1, `bool_to_text` 1, `popcount` 1.

## q4v2s375-none

Model `i9f-q4v2s375-none`, guide `none`, grader `Aether Compiler Version: 2026-12-08-11 (1.2)` (sha256 4d25d182864d7fa8).

Failing programs by first diagnostic: FX-001 7, ran, wrong output 6, NAME-001 4, SYN-001 3, TOON-001 2, SCOPE-001 2, AETH-RUNTIME-ARG-TYPE 1, PAR-002 1.

Names not in scope (what it reached for): `int_pow` 1.

## q4v2s42-none

Model `i9f-q4v2s42-none`, guide `none`, grader `Aether Compiler Version: 2026-12-08-11 (1.2)` (sha256 4d25d182864d7fa8).

Failing programs by first diagnostic: ran, wrong output 5, SYN-001 5, NAME-001 4, FX-001 2, SCOPE-001 2, AETH-RUNTIME-ARG-TYPE 1, TYPE-001 1.

Names not in scope (what it reached for): `key` 1, `popcount` 1.

