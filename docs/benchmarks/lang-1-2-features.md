# Fine-tunes on the 1.1/1.2 feature suite (2026-12-12)

## The reading, fixed before any model answered

Written 2026-12-12, before any model answered these tasks. On 2026-12-11 the
owner asked whether seed 42's last step of the Gemma 4 12B retrain
(`gemma4-12b-v4-s42`, trained on 1.2 data) should replace the published v3
(trained on 1.0 data), with a rule fixed beforehand on 826 unused fresh tasks
of `training/distill/fv3-20261105`: v3 solved 714, seed 42 703, so by that rule
v3 stayed. Those tasks were frozen on 2026-11-05, before 1.1 and 1.2, and
re-run on the 1.0 grader they showed only Int map keys in either model's
programs. The owner chose seed 42 anyway, since it was trained on the newer
language, and then: "Please fix the missing features from the task set. We
should never evaluate a newer trained model against an older feature set. That
will not give an accurate picture." This run is that picture.

- **Tasks:** `bench/tasks_lang_1_2.json` as frozen on 2026-12-12, sha256
  `6009cbd5ec830a6f127b1997f1ce3bc1e360d36173e0fd501f7e742b4152e154` (124
  tasks; see "The 1.1/1.2 feature suite" in `bench/README.md`).
- **Models:** `gemma4-12b-v3` (published) and `gemma4-12b-v4-s42` (last
  step), both as Q6_K GGUF files through the same llama.cpp build on the
  training host; and the published Qwen4-35B-A3B fine-tune (Q4_K_M, 1.2 data)
  as a reference point, outside the Gemma comparison.
- **Setup:** first try only, no guide, the 1.2 release grader, the seed and
  settings of the 826-task passes (the harness's fresh-task part, report name
  `lang12`).
- **Reported:** each model's count; for the Gemma pair, the paired counts, the
  difference with a 95% bootstrap interval (10,000 resamples, seed 42) and an
  exact sign test; counts by kind (named, natural), release and feature; first
  failures by kind.
- **What it decides:** nothing by itself. The owner has chosen seed 42; this
  gives him the accurate picture before anything is published.
- **No look at part results decides anything.** A task found defective after
  freezing is left out for every model, whatever the effect, and named here.
- **Known tilts:** the tasks and references were written by Claude subagents
  and checked by others in Python; neither Gemma model was trained on them.
  Named tasks spell out builtins that the medium guide does not list (the
  MStream byte calls and the checked writes appear only in the full guide's
  appendix), so a no-guide run tests what training taught.

## Result (2026-12-12)

All three passes ran on the 124 tasks with no empty answers, no reasoning-trace
leaks and no infrastructure failures; no task was found defective after
freezing, so none is left out. First try, no guide, 1.2 grader:

| | v3 | seed 42 | Qwen4 (reference) |
|---|---|---|---|
| all (124) | **79** | **74** | 76 |
| named (66) | 44 | 41 | 40 |
| natural (58) | 35 | 33 | 36 |
| 1.1 features (39) | 23 | 23 | 24 |
| 1.2 features (85) | 56 | 51 | 52 |

- **Gemma pair:** both pass 64, both fail 35, seed 42 alone 10, v3 alone 15.
  Seed 42 minus v3 is -4.03 points, 95% interval [-12.10, +4.03]; exact sign
  test p = 0.424. Seed 42 shows no advantage on the newer features either;
  the difference is within noise, and leans the same way as the 826 fresh
  tasks (714 against 703).
- **Features no model has learned:** MStream byte calls (6 tasks: 0, 0, 1),
  the `sorted_by` methods (4: 0, 0, 2) and the checked writes `try_*` (4: 0,
  1, 0). These are training-data gaps: no model's training data holds them,
  and the medium guide does not list them either.
- **By feature** (v3, seed 42, Qwen4; tasks may carry several features):

| feature | n | v3 | s42 | Qwen4 |
|---|---|---|---|---|
| array_param_inplace | 18 | 12 | 11 | 13 |
| int_map | 14 | 11 | 11 | 7 |
| list_plus_store | 8 | 4 | 3 | 5 |
| new_list_builtins | 8 | 7 | 7 | 6 |
| slice_write | 8 | 6 | 6 | 7 |
| sorted_keys | 8 | 5 | 6 | 3 |
| toon_encode | 8 | 7 | 5 | 6 |
| list_plus_eq | 7 | 4 | 5 | 3 |
| list_semantics | 7 | 5 | 5 | 6 |
| mstream_bytes | 6 | 0 | 0 | 1 |
| toon_keys | 6 | 4 | 2 | 2 |
| unicode_text | 6 | 3 | 4 | 3 |
| call_chain | 5 | 3 | 3 | 3 |
| json_escape | 5 | 4 | 4 | 3 |
| nested_append_host_param | 5 | 2 | 2 | 3 |
| print_width | 4 | 2 | 1 | 2 |
| sorted_by_methods | 4 | 0 | 0 | 2 |
| toon_key_or_empty | 4 | 2 | 2 | 3 |
| try_write | 4 | 0 | 1 | 0 |
| decl_below_use | 3 | 3 | 1 | 3 |
| int_not | 3 | 3 | 3 | 2 |
| mixed_if_expr | 3 | 3 | 3 | 3 |
| multiline_call | 3 | 2 | 3 | 2 |

- **First failures by kind:**
  - v3 (45): wrong output 13, SCOPE-001 10, SYN-001 7, TYPE-001 4, FX-001 4,
    AETH-RUNTIME-MAP-KEY 2, ARR-003 2, FIELD-002 1, AETH-RUNTIME-TOON-PARSE 1,
    BUILT-002 1.
  - seed 42 (50): wrong output 19, TYPE-001 6, SCOPE-001 6, FX-001 5, ARR-003
    4, BUILT-002 3, SYN-001 2, AETH-RUNTIME-MAP-KEY 1, FUNC-001 1,
    AETH-RUNTIME-ARG-TYPE 1, TOON-001 1, NAME-001 1.
  - Qwen4 (48): wrong output 16, SCOPE-001 12, SYN-001 7, AETH-RUNTIME-ARG-TYPE
    4, TOON-001 2, FX-001 2, BUILT-002 1, FUNC-001 1, ARR-003 1, PREC-001 1,
    ANN-001 1.
- **What seed 42 was trained on.** "Trained on 1.2 data" means dataset
  `v3e-20261208`: v3's data (`v3-20261104`) re-verified and re-stamped on the
  1.2 release, less five repair drills D122 made void. 2,655 of its 2,658
  records have byte-identical answers to v3's, and
  `training/training_data_recheck_2026-12-08.md` says it holds nothing 1.2
  added. A scan of the answers finds no `Map[Int`, `sorted_keys`, `toon_encode`,
  `sorted_by` or `try_*` call in either dataset. So seed 42 is v3's recipe at
  another seed on the same data; it was never shown the forms this suite tests.
  The Qwen4 fine-tune was trained on the same `v3e-20261208`.
- **Reading:** seed 42 is level with v3 within noise (5 behind on the point
  estimate), as two seeds of one recipe on one dataset would be. Both solve the
  feature tasks only where a 1.0 form still works on 1.2. Teaching the 1.1/1.2
  forms needs new training pairs; no run so far has had them.
