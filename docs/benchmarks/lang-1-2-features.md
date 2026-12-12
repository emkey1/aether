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

## Result

Not yet run.
