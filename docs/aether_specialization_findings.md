# Fine-Tuned, No Guide: Aether Specialization Findings

*The no-guide, fine-tuned half of "can a language model write Aether." Companion to
[`aether_guided_benchmark.md`](aether_guided_benchmark.md) — the in-context,
untrained half. Broader historical findings are preserved at
[`archive/aether_specialization_findings.md`](archive/aether_specialization_findings.md).*

Every results table below is stamped with the **training corpus** and **test-suite
version** it was produced against — both change over time, and a number without its
provenance is not comparable to a later one. Test-suite versions are the `version`
field baked into each `bench/tasks_*.json` file; corpus names match
the `training/out_<corpus>/` directory that produced the SFT data.

**Model shorthand names encode generation and MoE-vs-dense, not just family —
read them literally.** `qwen3-8b` is Qwen3 (`Qwen3ForCausalLM`). `qwen25-14b`
is Qwen2.5-Coder-14B-Instruct (`Qwen2ForCausalLM`) — an older generation
despite the larger parameter count; this name was `qwen14b` before
2026-07-17, which read as if it were same-generation as `qwen3-8b` and
caused a real "why does the smaller model win" confusion until the configs
were checked. `qwen36-27b` (dense) and `qwen36-35b-a3b` (MoE, 256
experts/8 active) are both Qwen3.6 (`qwen3_5`/`qwen3_5_moe` in HF's own
internal naming — the project uses the vendor's "3.6" branding, not HF's
internal string); `qwen36-35b-a3b` was `q36` before 2026-07-18, a name that
gave no hint of size or MoE-ness and was easy to misread as a 3.6B or 36B
dense model. `qwen3-coder30b-a3b` (MoE, 128 experts/8 active,
`Qwen3MoeForCausalLM`) was `a3b-coder30b` before the same date — that name
had no Qwen/generation prefix at all. **"A3B" means ~3B *active* parameters
per token, not total size** — don't read `qwen36-35b-a3b`'s "3b" as its
real size (35B total) or `qwen3-coder30b-a3b`'s (30B total). `mistral24b`
and `deepseek6.7b` have no Qwen-generation ambiguity. When in doubt, check
`config.json`'s `architectures`/`model_type` fields on the actual weights
rather than trusting a name at face value.

---

## Since 2026-10-17: where the later results are (added 2026-11-24)

The sections below end at the `cs-aug` boards and were last revised on
2026-10-17. Everything since is recorded per run, beside the reports that
produced it, and is not repeated here. "Current primary board" in the next
heading is therefore out of date: the released models train on the datasets
`v1-20261021` and later, not `cs-aug20`.

| what | result | where |
|---|---|---|
| MoE (`qwen36-35b-a3b-e3`, published), no guide, T=0 | 65 (70) of 73 main, 39 (47) of 53 held-out, first attempt (after repair) | `training/training_runs/qwen36-35b-a3b-e3/RESULTS.md` |
| two epochs or three for the MoE, 2,802 fresh tasks | no readable difference: e3 minus e2 is +0.29 points [-0.79, +1.36] (+0.25 [-0.82, +1.32] without four defective tasks, 2026-12-09). The earlier "the third pass carries the gain" (53 held-out tasks) does not hold | `training/distill/fep-20261118/README.md` |
| Gemma 4 12B plus 298 pairs from its own failures, 126 benchmark tasks | no gain by the fixed reading: held-out +5.7 points [-5.7, +17.0], two seeds a side | `training/training_runs/gemma4-12b-v3/RESULTS.md` |
| the same pairs, 1,026 fresh tasks | +3.70 points [+1.90, +5.46] for these four sets of weights (+3.67 [+1.96, +5.43] without four defective tasks, 2026-12-09: `known_defects_effect.md` there). The interval resamples tasks, not seeds, and the two baseline seeds alone differ by 2.4 points | `training/distill/fv3-20261105/README.md` |
| Qwen3.8-Flash-Next (`qwen38-flash-next-v1`), no guide, T=0, on Aether 1.2 | 70 (73) of 73 main, 37 (50) of 53 held-out; level with the 27B fine-tune scored again on the same grader (107 (123) against 106 (123) of 126); as a 4-bit GGUF 102 (122); with the medium guide 116 (125), level with its guided base's 119 (124) | `training/training_runs/qwen38-flash-next-v1/RESULTS.md` |
| the 27B and MoE fine-tunes on the 1.2 grader against the 1.0 grader, same day | no readable grader effect: after repair 4 tasks against 0 for the 27B (p = 0.125) and 1 against 2 for the MoE | `training/training_runs/regrade-1.2-20261209/README.md` |
| control arm for those pairs (tasks the fine-tune passed) | reading fixed; no result recorded yet | `training/distill/c1-20261118/README.md` |
| LoRA on the linear-attention layers, Qwen3.5-4B | reading fixed; no result recorded yet | `training/training_runs/qwen35-4b-la/README.md` |

`training/training_runs/` holds one record per run, and
`bench/results/instrument_log.csv` one row per instrument check.

---

## cs-aug20 (0-based `Text` corpus -- current primary board)

**Corpus:** `cs-aug20` (`training/out_cs_aug20`, dataset
`2026-07-25-1`), 726 instruction + 38 repair records, built against aether
`c660b1b`. Predecessor `cs-aug19` was 723 + 38.

**Coverage:** 11 models -- the 8B/9B precision grid (2 models x 4/8/16-bit) plus
the 14B-35B roster (5 models, 4-bit). This supersedes `cs-aug4` as the
full-roster board.

**What changed vs cs-aug19:** the 0-based `Text` migration was finished in the
corpus. `bc6b719b4` had rewritten `copy()` call sites but missed every
hand-managed cursor, leaving `ok=679 drifted=3 run-failed=11`; the corpus is now
`ok=729 drifted=0 run-failed=0`. Two seed repair pairs were also found inverted:
`repair_string_zero_index` taught rewriting correct 0-based code *into* the
broken 1-based form, and `repair_array_slice` taught replacing now-valid
`vals[1..3]` slice sugar with a hand-rolled loop, cutting against the TYPE-001
hint added in `bf9f2d8`. Both were fixed; the latter now teaches
`copy(arr, start, count)` -> `arr[start..start + count]`.

**Recipe:** r=32 alpha=64 lr=1e-4 bs=1 ga=8, nominal 3 epochs (every run
early-stops -- see below). Eval `--docs none`, 3 repeats, temperature 0,
`--repair-attempts 2`, graded by aether `c660b1b` **pinned** for the life of the
board.

### Results -- small tier, first attempt only (comparable to cs-aug19, which ran repair-0)

| model | simple (35) | large (9) | cs (19) |
|---|---|---|---|
| `qwen3-8b-nothink` 4bit | 27 -> 27 (0) | 3 -> 2 (-1) | 10 -> **11** (+1) |
| `qwen3-8b-nothink` 8bit | 27 -> 30 (+3) | 4 -> 6 (+2) | 10 -> **13** (+3) |
| `qwen3-8b-nothink` 16bit | 28 -> 25 (-3) | 3 -> 3 (0) | 9 -> **12** (+3) |
| `qwen35-9b` 4bit | 24 -> 30 (+6) | 4 -> 1 (-3) | 8 -> **12** (+4) |
| `qwen35-9b` 8bit | 30 -> 32 (+2) | 4 -> 6 (+2) | 9 -> **11** (+2) |
| `qwen35-9b` 16bit | 24 -> 29 (+5) | 1 -> 1 (0) | 8 -> **11**+ (+3) |
| **total** | **160 -> 173 (+13)** | **19 -> 19 (0)** | **54 -> 70 (+16)** |

### Results -- larger tier, with repair (cs-aug4 ran repair-1, we run repair-2)

| model | simple (35) | large (9) | cs (19) |
|---|---|---|---|
| `qwen25-14b` | 34 -> 33 (-1) | 7 -> 4 (-3) | 12 -> **15** (+3) |
| `mistral24b` | 32 -> 34 (+2) | 5 -> 7 (+2) | 9 -> **14** (+5) |
| `qwen36-27b` | 33 -> 32 (-1) | 6 -> 6 (0) | 9 -> **19** (+10) |
| `qwen3-coder30b-a3b` | 28 -> 28 (0) | 7 -> 8 (+1) | 9 -> **16** (+7) |
| `qwen36-35b-a3b` | 34 -> 34 (0) | 6 -> 7 (+1) | 12 -> **19** (+7) |
| **total** | **161 -> 161 (0)** | **31 -> 32 (+1)** | **51 -> 83 (+32)** |

+ floor: `cs_collatz` returns empty content on all 3 repeats for `qwen35-9b`
16bit (reproducible across two independent runs), so `gen_ok` is 54/57 there.

**cs-aug4 baseline cells are 4-tuples** -- *Compiled/Correct/Retried/Fixed*,
overlapping tallies. The exact-match score is the **second** number. Reading the
first (Compiled) inflates the baseline and manufactures a regression; this cost
a wrong delta once during this run.

### Both tiers on identical settings (repair-2), for cross-tier comparison

| tier | model | simple (35) | large (9) | cs (19) |
|---|---|---|---|---|
| small | `qwen3-8b-nothink` 4bit | 33 | 4 | 14 |
| small | `qwen3-8b-nothink` 8bit | 30 | 7 | 14 |
| small | `qwen3-8b-nothink` 16bit | 27 | 6 | 15 |
| small | `qwen35-9b` 4bit | 33 | 4 | 13 |
| small | `qwen35-9b` 8bit | 32 | 8 | 11 |
| small | `qwen35-9b` 16bit | 32 | 2 | 11+ |
| large | `qwen25-14b` | 33 | 4 | 15 |
| large | `mistral24b` | 34 | 7 | 14 |
| large | `qwen36-27b` | 32 | 6 | **19** |
| large | `qwen3-coder30b-a3b` | 28 | 8 | 16 |
| large | `qwen36-35b-a3b` | 34 | 7 | **19** |

### Findings

**`cs` improved in 11 of 11 models, +48 aggregate**, across both tiers, both
model families, all precisions, with no negatives. `cs` holds the
substring/LCS/merge-sort tasks where the three fixed failure modes lived
(0-based `Text`, `copy()`-as-array-slice, hallucinated `toon_int`), so the
improvement lands exactly where the corpus work was aimed. `simple` is +13 on
the small tier and exactly 0 on the larger one; `large` is +0/+1. Eleven
independent positive results on one suite with flat neighbours is not a
plausible noise pattern.

**The gains scale with model size**: +1..+4 on 8B/9B, +3..+10 on 14B-35B, with
two perfect 19/19 scores (`qwen36-27b`, `qwen36-35b-a3b`). Consistent with the
three failure modes being the binding constraint for models otherwise capable of
these tasks.

**All three originally-diagnosed tasks now pass.** `cs_substring` and
`cs_merge_sort` pass first-attempt; `cs_lcs` passes after repair (see
Known-open). They had cost 6, 9 and 15 attempts respectively.

**Repair matters more than precision.** With repair enabled the precision spread
largely dissolves -- 8B goes `cs` 14/14/15 and 9B 14/11/11, neither monotonic,
and the two families move in opposite directions on `simple` (33/30/27 vs
33/32/32). The "8-bit always wins" pattern from cs-aug18/19 was substantially an
artifact of repair-0 scoring: it measured which models needed a second attempt,
not which were better. Do not carry that finding forward without re-testing it
under repair.

### Methodological notes

**Grader drift is real; pin it.** Another session pushed `13f241f`, `d05ee22`
(BUILT-002 compile-time builtin arity check), `3e37352` and more while this board
was running, and autodeploy moved every GPU host's `aether-current` with them. The
8B/9B half had been graded with `c660b1b`. Fixed by building `c660b1b` at
`~/aether-c660b1b` on host-b **and** host-c and pinning `--aether-bin` to
it. A differential probe did not find a case where the compilers disagree, so
treat this as a control, not a known correction.

**`--repair-attempts` defaults to 0.** cs-aug4 ran with 1. Scoring cs-aug20 at
the default silently gave the baseline a free extra attempt on every failure.
Per-attempt records are kept in the result JSON, so one repair-2 run yields both
metrics (`scratchpad/score2.py`): first-attempt for repair-0 comparisons, final
for repair-1+. Rescue rates on `qwen25-14b`: 18 cases by repair #1, a further 6
by repair #2 -- a 25% rescue rate on what remained, so 2 is worth its runtime.

**Every run early-stops, and the criterion is high-variance.** Runs stopped
between 0.53 and 2.77 epochs of a nominal 3. The default is a **12-sample** eval
set checked every 5 steps with `early_stopping_threshold=0.0` and patience 2, so
a 0.03% uptick ends training. Tested directly: `qwen3-8b-nothink-8bit` re-trained
with a 75-case holdout, threshold 0.001, patience 4, eval every 20 steps ran to
epoch 2.77 instead of 1.70 -- **but scored the same** (30/7/13 vs 30/7/14). With
a proper eval set the true optimum is ~epoch 1.85 and eval_loss genuinely rises
after, and `load_best_model_at_end` means both runs export a near-best
checkpoint regardless. So the criterion is noisy but not systematically costly;
it does not invalidate this board. (Caveat: the treatment also trained on 8%
fewer records, 689 vs 752, because of the larger holdout.) A
`--early-stopping-threshold` flag was added, defaulting to 0.0 for
backward compatibility.

**Serving constants are per-model and per-host, not global.**
`--gpu-memory-utilization 0.18` fits the 8B on host-c but **not** the 9B, which
needs 0.22 (17.66 GiB of weights against a ~21.5 GiB budget leaves too little for
KV cache; the failure is a bare "Engine core initialization failed"). The
14B-35B merges (28-67 GB) do not fit host-c at all and were served on host-b at
0.85, which is what `serve_any.sh` has always defaulted to. torch
`mem_get_info` reports only ~26% of unified memory as free on these GPU hosts
(host-b 31.8 GiB of 121.6, host-c ~27, host-a 6.5 with something resident); that
figure bounds serving but **not** training. No NVFP4 step is needed for this
tier. Also: the serve loop's `docker logs --tail 15` captures only the outer
wrapper traceback, not the EngineCore root cause -- use ~120.

**Per-model response-masking markers.** `unsloth_qwen_coder_30b_sft.py` defaults
`--instruction-part`/`--response-part` to ChatML/Qwen. Mistral-Small-24B renders
`<s>[SYSTEM_PROMPT]..[/SYSTEM_PROMPT][INST]user[/INST]assistant</s>`, so the
defaults matched nothing, `train_on_responses_only` masked every token, and the
run died with `Removed 752 out of 752 samples ... num_samples=0`. Fix:
`--instruction-part '[INST]' --response-part '[/INST]'`, no trailing whitespace.
Check a new model with `host-b:/storage/render_template.py <model_path>` **before**
training. `qwen36-27b`/`35b-a3b` render `<|im_start|>assistant\n<think>\n\n</think>\n\n`
-- the default marker is still present, so they are fine.

**The Mistral Tekken tokenizer bug recurred, and `tokenizer.json` does not
detect it.** cs-aug4 documented it; cs-aug20 hit it again. The Unsloth merge
drops **`tekken.json`** (Mistral's native tokenizer) and rewrites
`tokenizer_config.json`/`special_tokens_map.json`, so vLLM falls back to the HF
path and drops spaces in generated text: `"hello from benchmark"` ->
`"hellofrombenchmark"`, `"95 => "` -> `"95=>"`. `mistral24b` scored **9/35** on
`simple` until served with `--tokenizer <base snapshot>`, then **34/35** on
identical weights. Note the merged `tokenizer.json` is **byte-identical to the
base** and a tokenizer round-trip test passes -- neither detects this. The
absent `tekken.json` is the tell.

**`enable_thinking=false` applies to `qwen36-*` as well as `qwen35-*`** -- same
`qwen3_5`/`qwen3_5_moe` lineage. Verified 0 reasoning-trace leaks across the
larger tier.

**The 3 repeats are ~97% deterministic, not 100%.** At temperature 0, one task
in 37 split across repeats (`hard_expense_outliers`: F/T/T), consistent with
vLLM continuous batching perturbing numerics by batch composition. Score
per-task by majority of repeats; a suite total not divisible by the repeat count
is the tell. Generation itself is fully reproducible across runs and hosts: all
six small-tier first-attempt scores reproduced their repair-0 originals exactly.

### Known-open

**`cs_lcs`** no longer fails on `Text` indexing -- models correctly write
`loop i in 1..(n + 1)` with `a[i - 1]`. It now fails first-attempt because they
declare `let dp: Int[] = []` and index `dp[i][j]`, which surfaces at runtime as a
generic `VM Error: Expected a pointer to an array for element access`. Repair
rescues it (`qwen36-27b`: 0/3 first, 3/3 final), so it costs a first attempt
rather than the task. A coded diagnostic would convert it to a first-attempt
pass.

**Redefining a builtin reports `[SYN-001] expected parameter name`.** Models
write `fn has_toon() -> Bool` as a helper -- natural, since the guide's own
examples call `has_toon()` -- but it is a builtin, and the resulting parse error
describes nothing about the real problem, so repair cannot fix it (the model
rewrites a signature that was never wrong). Name-specific: `has_toon` fails,
`has_toon_support`/`has_too`/`printer`/`copy_of` all parse. Cost 3 of 9 `large`
tasks for `qwen25-14b` (9 cases); **0 cases in the other four larger models**, so
it is not a board-wide artifact. Renaming clears SYN-001 and the program then
proceeds to a genuine `FX-001`, so fixing the diagnostic would not by itself pass
the task -- it would let repair attack the real error.

---

## cs-aug4 (superseded by cs-aug20)

**Corpus:** `cs-aug4` (`training/out_cs_aug4`, dataset
`2026-07-15-1`) — same instruction+repair shape as `cs-aug3` (390 corpus items,
408 instruction records, 38 repair records), regenerated from scratch against
a **fixed compiler**: `aether 2026-07-09-1` at commit `9a44e67`, which includes
[pscal-core#6](https://github.com/emkey1/pscal-core/pull/6)/[aether#10](https://github.com/emkey1/aether/pull/10) —
a real VM crash on ordinary recursion (`setTypeValue` leaving stale bits
across a Real→Int retype, misread as a live box pointer and freed) bisected
and fixed during this generation's prep. The prior `cs-aug3` corpus was
silently generated and verified against the *broken* `2026-07-09-1` build
before the bug was known; `cs-aug4` is the first corpus verified clean
against the fix.

**Test suite:** `tasks_v2_pos.json` v`2026-07-15-1` (simple, **35** — up from
30) · `tasks_hard.json` v`2026-07-15-1` (large, **9** — up from 8) ·
`tasks_cs.json` v`2026-06-23-1` (cs, 19, unchanged). The simple/large bumps
are **not comparable cell-by-cell to `2026-06-21-1` rows** — 11 stale
reference solutions were repaired (fx-gating changed since they were written)
and 6 new tasks were added targeting language features with previously zero
coverage: `MStream`/HTTP memory streams, *recursive* tuple-returning
functions, constant field defaults, digit separators, `@pure` above a
module's `export fn`, and large-N array-append growth. All six new goldens
were confirmed absent from the `cs-aug4` training corpus before scoring.

**Eval date:** 2026-07-16. **Serving:** vLLM bf16, `--enforce-eager`,
temperature 0.2, `--repair-attempts 1`, single pass (not the 3-repeat
convention used for `qwen36-27b-cs-aug3`). The two Qwen3.6-family models
(`qwen36-27b`, `qwen36-35b-a3b`) were served with `chat_template_kwargs: {enable_thinking:
false}` — with thinking on, `qwen36-27b` needed ~4 hours just for the 35-task
simple suite (each generation was an 8-9K-character reasoning trace); with it
off, the same suite took about 13 minutes. This is a deliberate protocol
difference from `cs-aug3`'s thinking-on treatment of this model family, not a
degraded run.

### Setup

- **Same 7 models as the `cs-aug2-builtins`/`cs-aug3` cohort**, retrained
  QLoRA (bf16 for `qwen36-27b`, 4-bit for the rest) on `cs-aug4`, in size
  order: `deepseek6.7b`, `qwen3-8b-nothink`, `qwen25-14b`, `mistral24b`,
  `qwen36-27b`, `qwen3-coder30b-a3b`, `qwen36-35b-a3b`.
- **`qwen35-9b` added 2026-07-18** as an eighth, size-comparison model —
  Qwen3.5-9B (`qwen3_5` architecture, released 2026-03-02), chosen as a
  newer-generation counterpart to `qwen3-8b-nothink` at a near-identical
  parameter count, after `mistral24b`/`qwen25-14b` both underperformed their
  size class relative to `qwen3-8b-nothink` on this board. Trained 4-bit
  QLoRA, same recipe/hyperparameters as `qwen3-8b-nothink` (`--lora-r 32
  --lora-alpha 64 --learning-rate 1e-4 --epochs 3`), served with
  `chat_template_kwargs: {enable_thinking: false}` like the other `qwen3_5`
  family members. Seed-pinned (`seed: 42`), so this result — unlike most of
  the rest of this board — is directly comparable to any other seed-pinned
  run without the pre-2026-07-17 noise caveat.
- **Training queue was interrupted twice by host-b hardware faults** (see
  `host-b` reliability notes) mid-run; the resumable queue design (skip if
  `merged_16bit` already exists) meant no completed model was lost or
  redone — only the in-flight model at each interruption retrained from
  scratch.
- **Two serving-side tokenizer bugs surfaced and were fixed before scoring**,
  both now recognized as a recurring failure class in this project (a third,
  training-side instance is `deepseek6.7b`'s exclusion below): `mistral24b`'s
  Unsloth-merged export's rewritten `tokenizer.json` reproduced the
  archived Tekken space-dropping bug (`0=>0` instead of `0 => 0`); serving
  with the base model's tokenizer (`--tokenizer <base snapshot>`) fixed it
  cleanly (16/35 broken → 32/35 correct, identical weights). Applied
  pre-emptively to `deepseek6.7b` as well given its documented tokenizer
  history.

### Results — no guide (`--docs none`), repair-attempts 1

| model | corpus | simple (35) | large (9) | cs (19) |
|---|---|---|---|---|
| `qwen25-14b` | cs-aug4 | 34/**34**/1/0 | 9/7/3/1 | 14/12/8/1 |
| `qwen36-35b-a3b` (35B-A3B hybrid, no-think) | cs-aug4 | 34/**34**/3/2 | 6/6/4/1 | 12/**12**/7/1 |
| `qwen36-27b` (dense, no-think) | cs-aug4 | 33/33/5/3 | 7/6/7/4 | 11/9/10/2 |
| `mistral24b` | cs-aug4 | 33/32/5/2 | 7/5/8/4 | 12/9/10/0 |
| `qwen3-coder30b-a3b` (30B-A3B MoE) | cs-aug4 | 29/28/9/2 | **8**/7/3/1 | 12/9/9/0 |
| `qwen3-8b-nothink` | cs-aug4 | 30/30/7/2 | 8/6/5/2 | 11/9/10/0 |
| `deepseek6.7b`† | cs-aug4 | 30/28/7/0 | 5/4/5/0 | 12/8/13/2 |
| `qwen35-9b` (no-think) | cs-aug4 | 31/30/10/5 | 5/4/8/3 | 14/6/12/0 |

*Cells are Compiled/Correct/Retried/Fixed (overlapping tallies, not a
partition — they do not sum to N): Compiled = ran rc 0; Correct = exact
stdout; Retried = needed ≥2 attempts; Fixed = a repair turned a failure into
a pass. `Compiled ≥ Correct` is not guaranteed here (a program can compile,
run, and produce wrong output) but held in every cell on this board.
†`deepseek6.7b` served via llama.cpp/GGUF, not vLLM — see below.*

### `qwen35-9b-cs-aug4` — newer generation, similar size, still not a clean win

Added specifically to test whether generation (Qwen3.5, `qwen3_5`
architecture) beats parameter count at explaining the `qwen3-8b-nothink` vs.
`mistral24b`/`qwen25-14b` pattern noted above. It doesn't, at least not here:
`qwen35-9b` trails `qwen3-8b-nothink` on every suite (simple 30 vs. 30 correct
— tied — but large 4 vs. 6, and cs a clear 6 vs. 9), despite being the newer
architecture at a comparable parameter count and using the identical training
recipe.

The cs-suite gap is the most striking: 6/19 correct with **zero** of the 12
retried tasks recovered by repair — every other model on this board recovers
at least one retried task via repair (`qwen25-14b` and `qwen36-35b-a3b` both recover 1,
`qwen36-27b`/`mistral24b`/`qwen3-coder30b-a3b` recover 2-4). Raw generations were
checked for the tokenizer/serving corruption class documented in
[[tokenizer-serving-gotcha]] — none found; failures are genuine task misses
(e.g. `cs_fibonacci` printed each value on its own line with a stray leading
comma, `0\n, \n1\n, \n1\n...`, instead of a single comma-joined line), not a
detokenization artifact. Read together with the guided-benchmark board (where
`qwen3-8b-base` also outperformed both `mistral24b-base` and
`qwen25-14b-base`), the emerging picture is that **parameter count and
release date are weak predictors of Aether specialization quality** for this
task — `qwen3-8b`'s underlying base model appears to just be unusually strong
for this narrow domain, a property that didn't carry forward into its
`qwen3_5`-generation successor at a similar size.

### `deepseek6.7b-cs-aug4` — a vLLM serving bug, not a training defect

This model's first-pass numbers (9/35 simple) looked like a broken
fine-tune — every generation was missing inter-word spaces and leaking
literal byte-level BPE glyphs (`Ġ` = space, `Ċ` = newline;
`println("hello from benchmark")` → `hellofrombenchmark`). The investigation
took several wrong turns before landing on the real cause (full chain
recorded in the tokenizer-serving-gotcha project note, since each wrong turn
looked convincing on its own):

- Tokenizer round-trip, chat-template rendering, and Unsloth's masking
  boundary all checked out clean against real training data.
- The 408-record training corpus had zero anomalous records.
- A bf16 retrain (vs. the original 4-bit QLoRA) produced clean output
  under direct `transformers.generate()` — but **the same checkpoint
  reproduced the identical corruption once served through vLLM**, including
  via the raw completions endpoint with a pre-rendered prompt (bypassing
  vLLM's own chat-template logic). The bf16 result was a false signal from
  testing against the wrong path, not a fix.
- Decisive test: the **stock, never-fine-tuned** base
  `deepseek-coder-6.7b-instruct`, served through the same vLLM setup,
  produced the same glyph corruption. **This is a vLLM bug in decoding this
  model's tokenizer, unrelated to anything about our training, corpus, or
  quantization choice.**
- A plausible-looking harness-side fix (substitute `Ġ`→space, `Ċ`→newline in
  vLLM's raw output before scoring) was tested end-to-end against all 25
  failing cases and recovered **zero** — the structural/syntax spacing came
  back, but the specific string-literal content the task asks the model to
  echo was still corrupted underneath, not just mis-displayed.
- **Actual fix:** exported the checkpoint to GGUF (Unsloth's built-in
  `save_pretrained_gguf`) and served it with `llama.cpp` instead of vLLM.
  Completely clean — the historical llama.cpp pre-tokenizer gap that
  blocked this model's GGUF path in the cs-aug2-builtins era appears fixed
  upstream. The results above are this llama.cpp-served run.

Net: `deepseek6.7b` is a perfectly normal small-model result once served
correctly — smallest model in the cohort, near the bottom of the pack, no
sign of a defect. The real finding is infrastructural: **vLLM cannot
currently serve this model's tokenizer correctly on this project's stack;
llama.cpp/GGUF can.** Worth checking whether other deepseek-family models
hit the same vLLM issue before assuming any one of them is serving-safe.

### Findings

- **The hard-task gap the project has tracked since `cs-aug2-builtins`
  (fine-tunes hit 25-29/30 simple but only 3-7/8 large with no guide) is
  visibly narrower on this corpus generation.** Six of seven models score
  5-7/9 on the large suite — the same range this project's guided
  *frontier* models have historically held, not the 3-5/8 no-guide fine-tune
  floor (`deepseek6.7b`, the smallest model in the cohort at 6.7B, is the
  exception at 4/9 — plausibly just a capacity floor, not evidence against
  the pattern). `qwen25-14b` and `qwen36-35b-a3b` both reach 12/19 on cs-classics,
  matching or beating the previous best fine-tuned no-guide score on that
  instrument. Whether this is the corpus refresh (bench-log-mined drills,
  the newly fixed compiler letting more corpus cases verify cleanly), the
  larger/more current base models, or some mix, is not yet isolated — worth
  a same-corpus/different-vintage-compiler A/B if it matters later.
- **`qwen25-14b` is the strongest model on this board**, leading or tying the
  top score on all three suites — a change from earlier boards where the
  30B-class MoE (`qwen3-coder30b-a3b`) or the reasoning hybrid (`qwen36-35b-a3b`) usually led.
- **New-task coverage results are a clean signal of real corpus gaps, not
  eval noise.** Per-task pass counts across all 7 models: `mstream_roundtrip`
  **0/7** (total, uniform failure — the `MStream`/HTTP surface added
  2026-07-09 has zero training exposure in this corpus); `tuple_recursive_digits`
  5/7; `field_defaults_gauge` 6/7; `module_pure_export` 6/7;
  `digit_separators_sum` 6/7; `hard_append_growth` **7/7**. The
  append-in-loop idiom is universally solid; digit separators are solid bar
  one model; recursive tuple returns, field defaults, and `@pure`-annotated
  module exports are each a near-miss (one or two models fail) — plausible
  next-corpus drill candidates alongside the outright `MStream` gap.
- **Tokenizer/serving bugs remain the single biggest threat to trusting a
  low score at face value — this board hit two, of different severity.**
  `mistral24b` needed a one-flag fix (serve with the base model's
  tokenizer). `deepseek6.7b` needed a full serving-backend switch (vLLM →
  llama.cpp/GGUF) after training-side theories about the same symptom were
  investigated and ruled out — see below. A naive read of either model's
  first-pass result would have logged a false "bad fine-tune" finding, and
  in `deepseek6.7b`'s case nearly did so through two different wrong
  root-cause claims before the actual fix was found and verified end-to-end.

### Precision experiment: does bf16 beat 4-bit on this corpus size? (2026-07-18/19)

Motivated by `qwen35-9b`'s bf16-vs-4bit note above (a newer generation didn't
close the gap) — the follow-up question was whether **precision itself**
matters given how small `cs-aug4` is (434 training records). `qwen36-27b` was
already trained bf16 for capacity reasons (see Setup); this experiment
retrained the four remaining ≤27B models — `qwen3-8b-nothink`, `qwen25-14b`,
`mistral24b`, `qwen35-9b` — at full bf16 (`--no-load-in-4bit`), same recipe
otherwise, and compared against their existing 4-bit results above.
(`deepseek6.7b` was retrained bf16 too — the attempt initially hit
`num_samples=0` mid-training, root-caused to Unsloth's `train_on_responses_only`
masking silently dropping every record because the default instruction/response
markers are ChatML, and this model's chat template isn't; fixed by passing its
actual `### Instruction:` / `### Response:` markers explicitly, at which point
training succeeded — but it was never re-evaluated, since the eval sweep's
default vLLM serving path is the same broken one described above for this
model, and setting up a fresh GGUF/llama.cpp path for it wasn't reached this
round. Its 4-bit numbers above stand as its current board entry.)

| model | suite | 4-bit correct | bf16 correct | delta |
|---|---|---|---|---|
| `qwen3-8b-nothink` | simple/large/cs | 30/6/9 | 29/4/6 | −1/−2/−3 |
| `qwen25-14b` | simple/large/cs | 34/7/12 | 33/5/8 | −1/−2/−4 |
| `mistral24b` | simple/large/cs | 32/5/9 | 30/4/11 | −2/−1/**+2** |
| `qwen35-9b` | simple/large/cs | 30/4/6 | 32/4/9 | **+2**/0/**+3** |

**Not a clean win either way.** `qwen3-8b-nothink` and `qwen25-14b` regress
across all three suites under bf16. `mistral24b` and `qwen35-9b` instead
*improve* on `cs` (the hardest, most discriminating suite) while holding
roughly flat or softening slightly on the easier ones. Checked the `large`-suite
regressions for the known tokenizer-corruption failure class — none found,
genuine misses. The split doesn't line up cleanly by architecture family
either, so this isn't simply "bf16 is worse" — the effect is real but mixed.

**Follow-up: is this an early-stopping artifact, not a precision effect?**
Every run here uses `EarlyStoppingCallback(patience=2)` — training stops once
eval loss (on a 12-example internal holdout) stops improving for 2 consecutive
checks, and `load_best_model_at_end=True` exports whichever checkpoint had the
best internal eval loss, not necessarily the last one. Comparing
`qwen35-9b`'s actual training curves: 4-bit stopped at step ~65/165 (epoch
1.18) with eval_loss 0.1251; bf16 stopped *earlier*, at step 60/165 (epoch
1.09), with a *better* internal eval_loss of 0.1178 — so bf16 wasn't
undertrained by this internal metric, it just optimized a thin 12-example
proxy more tightly without that translating to better task generalization.

To test whether more raw exposure (independent of the early-stopping
criterion) would help, `qwen3-8b-nothink` and `qwen35-9b` were retrained a
third way: full 3 epochs / 165 steps forced (`--early-stopping-patience 999`
+ a new `--no-load-best-model-at-end` flag, exporting the actual final-step
weights instead of the internally-best checkpoint):

| model | suite | 4-bit | bf16 (early-stopped) | bf16 (full 3 epochs) |
|---|---|---|---|---|
| `qwen3-8b-nothink` | simple/large/cs | 30/6/9 | 29/4/6 | **34**/2/8 |
| `qwen35-9b` | simple/large/cs | 30/4/6 | 32/4/9 | 32/3/8 |

Forcing the full schedule recovers (and for `qwen3-8b-nothink`, exceeds) the
4-bit baseline on `simple`, but makes `large` *worse* than even the
early-stopped bf16 run for both models — below the 4-bit baseline too. That
pattern — more steps helping the easy suite while actively hurting the
hardest one — reads as genuine overfitting to the 434-example corpus, not
"just needed more exposure." **Conclusion: corpus size, not epoch count or
precision alone, looks like the binding constraint for `large`/`cs`** — which
is what motivated the corpus-expansion work (see `ideas_and_todo.md` and the
+24-candidate import) rather than further precision/schedule tuning. This
board's existing rows stay 4-bit (`qwen36-27b` excepted, already bf16 for
capacity reasons); the bf16/full-epoch variants above are not (yet) adopted
as the primary board.

### Filling the 8-bit gap, re-tested on a larger corpus (2026-07-19/20)

The precision experiment above never covered 8-bit — `unsloth_qwen_coder_30b_sft.py`
only had `--load-in-4bit`/`--no-load-in-4bit`. Added a genuine `--load-in-8bit` flag
(bitsandbytes 8-bit, mirroring the 4-bit plumbing through both
`FastLanguageModel.from_pretrained` call sites), verified empirically before use —
Unsloth `2026.6.6` supports `load_in_8bit=True` for both `Qwen3ForCausalLM` and the
`qwen3_5` hybrid-attention arch, confirmed with a real LoRA forward+backward step, not
just a load check. At the same time, re-ran the full precision comparison on the
*current* corpus (`out_cs_aug18`, 649 instruction / 38 repair records, `aether_version
2026-07-19-9`) instead of the old 434-record `cs-aug4`, for `qwen3-8b-nothink` and
`qwen35-9b` — the same recipe as the original precision experiment (r=32, alpha=64,
lr=1e-4, epochs=3, bs=1, ga=8), each now at all three precisions (4-bit/8-bit/16-bit),
a clean 2x3 grid.

| model | precision | simple (35) | large (9) | cs (19) |
|---|---|---|---|---|
| `qwen3-8b-nothink` | 4-bit | 29 | 4 | 11 |
| `qwen3-8b-nothink` | 8-bit | **32** | **7** | 10 |
| `qwen3-8b-nothink` | 16-bit | 30 | 3 | 9 |
| `qwen35-9b` | 4-bit | 26 | 1 | 7 |
| `qwen35-9b` | 8-bit | **32** | **6** | **9** |
| `qwen35-9b` | 16-bit | 29 | 2 | 7 |

**8-bit is the strongest precision on every suite in both families except
`qwen3-8b-nothink`'s `cs`**, where 4-bit edges ahead by a single task (11 vs 10) —
not a meaningful gap on a 19-item suite (standard error on a ~55% success rate is
roughly ±11 percentage points at this n, so a 1-task swing is inside the noise band).
**16-bit is never the strongest precision on the harder suites in either family** — it's
the weakest or near-weakest on `large` for both (3/9 and 2/9, vs 8-bit's 7/9 and 6/9).
This replicates, on an independent corpus (~55% larger) and a second model family, the
overfitting pattern the original precision experiment above already found for bf16 on
`cs-aug4`: full precision optimizes the small internal eval-loss proxy more tightly
without that translating to held-out task generalization, while quantization noise
during training appears to act as a mild, useful regularizer. Training-step convergence
was notably tighter for `qwen35-9b` (all three precisions stopped within steps 94-95 of
255) than for `qwen3-8b-nothink` (steps 65-95) — an interesting asymmetry that doesn't
obviously explain the score pattern (both families still show the same 8-bit-strong,
16-bit-weak shape) but is worth a closer look if this experiment is repeated again.

Corpus growth (434 → 675 effective training records, ~55%) did not close the `large`/`cs`
gap fine-tunes have shown throughout this board — `qwen3-8b-nothink-4bit`'s absolute
early-stopping step count (~65) was actually *unchanged* from its `cs-aug4` run, while
the other five configurations needed more steps (~90-95) to plateau. Read together with
the original precision experiment's "corpus size, not epoch count or precision alone,
looks like the binding constraint" conclusion, this round's data doesn't contradict that
— but a ~55% larger corpus clearly wasn't enough on its own to eliminate the
full-precision overfitting signature, so whatever the real fix is (much larger corpus,
different regularization, fewer LoRA params), it isn't fully explained by corpus size
alone either.

Several infra bugs surfaced and were fixed along the way (see commit history in the
`PBuild` repo, `tools/unsloth_qwen_coder_30b_sft.py` and
`bench/bench_cs_aug18_precision*.sh`): an Unsloth 8-bit export crash
(a monkeypatched `get_loading_attributes` lambda on the quantization config isn't
JSON-serializable, and `unsloth_zoo`'s merge path serializes it before its own cleanup
runs); a `peft` LoRA-dispatcher crash specific to non-quantized 16-bit loads on an
older-`torchao` image; a host-b host-memory leak that accumulates across vLLM container
lifecycles (worked around with a pre-flight free-memory check + auto-reboot, not yet
root-caused); and a benchmark-harness config bug that silently left `qwen35-9b` thinking
enabled during eval (wrong destination-config key), which inflated its apparent
repair-recovery rate before being caught and re-run clean.

### Methodological note: `repair-attempts` comparisons before 2026-07-17 are not controlled experiments

While investigating why `repair-attempts=1` (this board's convention) and
`repair-attempts=2` (the guided-benchmark side's convention) gave visibly
noisy, sometimes-worse-not-better deltas per model when re-run back to back,
we found the harness (`tools/aether_doc_bench.py`) had **no random seed
pinning anywhere** — every request to every destination sampled fresh at
`temperature=0.2` with no `seed` parameter. This means two harness
invocations of "the same" task, including the very *first* attempt (not just
repair retries), are independent stochastic draws — confirmed empirically by
diffing `qwen36-27b`'s attempt-0 raw generations between a `repair=1` run and
a `repair=2` run for tasks that flipped pass/fail: the initial generations
were textually different, not just the repair path. So a `repair-attempts=1`
vs `repair-attempts=2` re-run is not isolating the repair-budget variable —
it's two uncontrolled samples, and a "regression" under more repair attempts
can simply mean the first attempt drew a worse sample that time, unrelated to
having more retries available.

**Fixed 2026-07-17**: `tools/aether_doc_bench.py` now supports a
per-destination `"seed"` field (threaded through all three OpenAI-compatible
request builders), verified to produce byte-identical output across repeated
calls with the same seed. All `cs-aug4` sweep scripts now pin `seed: 42` by
default. **Every repair-attempts / corpus-version / any other A/B comparison
in this document from before this fix should be read as directional, not a
controlled measurement** — this includes the `cs-aug2-builtins` vs `cs-aug3`
guide-corpus comparisons and the repair-recovery-rate figures throughout.
This matters most for smaller, less capable models, whose outputs are
noisier and more sensitive to a bad initial draw than frontier models are.

### Status

Full board landed in one session (2026-07-16) after two host-b hardware
interruptions and two tokenizer/serving fixes (one one-flag fix for
`mistral24b`, one full backend switch for `deepseek6.7b`). The `MStream`-drill
gap identified here is a natural target for the next corpus generation. A
`repair-attempts=1` vs `repair-attempts=2` re-run of the full board (2026-07-17)
found a small net gain (+5 correct out of 441 suite-task pairs) but with
inconsistent per-model direction — see the methodological note above; this
was the investigation that surfaced the harness's missing seed pinning, now
fixed.

---

## cs-aug2-builtins

**Corpus:** `cs-aug2-builtins` (`training/out_cs_aug2_builtins`) —
instruction + repair SFT set adding the non-SDL builtin reference to the training data.
**Test suite:** `tasks_v2_pos.json` v`2026-06-21-1` (simple, 30) · `tasks_hard.json`
v`2026-06-21-1` (large, 8) · `tasks_cs.json` v`2026-06-23-1` (cs, 19).
**Eval date:** 2026-06-29. **Aether compiler:** `2026-06-27-3` for all five
cs-aug2-builtins models; the `cs-aug2` (old) baseline row ran one build earlier,
`2026-06-27-2`.

This edition reports the models fine-tuned on the **cs-aug2-builtins** corpus — the
instruction + repair SFT set that adds the non-SDL **builtin reference** to the
training data — each evaluated with **no guide in the prompt** (`--docs none`) and
the repair loop on. The question it answers: how far does training alone carry a
model when there is *nothing* in context to lean on?

### Setup

- **Five models, QLoRA fine-tuned** on the cs-aug2-builtins corpus (419 train / 12
  eval records; instruction + repair JSONL), each served on host-b's Ollama and asked
  to solve the same three instruments as the guide side — the simple set (30), the
  large set (8), and CS-classics (19) — exact-stdout scored against an oracle, repair on.
- **Scoring is identical to the guide side:** **Compiled / Correct / Retried /
  Fixed**. Compiled = ran rc 0; Correct = exact stdout; Retried = needed ≥2 attempts;
  Fixed = a repair turned a failure into a pass. These four are overlapping tallies
  over the same N tasks (NOT a partition — they do not sum to N: `Compiled ≥ Correct ≥
  Fixed`, `Fixed ⊆ Retried`); a task that never produced a usable program counts 0 in
  all four.
- **A control for the corpus change.** The same Mistral-24B base, trained on the
  *previous* corpus (`cs-aug2`, **without** the builtin reference), is included as a
  baseline — an old-vs-new corpus A/B, both judged with no guide.

### Results — no guide (`--docs none`)

| model | corpus | simple (30) | large (8) | cs (19) |
|---|---|---|---|---|
| `qwen3-coder30b-a3b` (30B-A3B) | cs-aug2-builtins | **29**/29/3/2 | 5/5/4/1 | 12/9/11/1 |
| `mistral24b` | cs-aug2-builtins | 28/27/4/1 | 7/3/5/0 | 8/6/15/2 |
| `qwen36-35b-a3b` (35B-A3B hybrid) | cs-aug2-builtins | 27/27/13/12 | 6/6/7/6 | 13/13/9/5 |
| `qwen3-8b-nothink` | cs-aug2-builtins | 27/26/6/3 | 3/3/3/0 | 9/7/11/0 |
| `qwen25-14b` | cs-aug2-builtins | 25/25/6/1 | 6/4/4/0 | 13/10/11/2 |
| `mistral24b` *(baseline)* | cs-aug2 (old) | 25/25/7/2 | **0**/0/8/0 | 11/9/12/2 |

*Cells are Compiled/Correct/Retried/Fixed (overlapping tallies, not a partition).*

### Findings

- **Training buys the easy set, not the hard set.** With no guide at all, the
  fine-tuned models hit the **simple** set at **25–29/30** — right alongside the guided frontier
  models on the [other board](aether_guided_benchmark.md). But on the large set they
  fall to **3–7 compiled / 3–5 correct of 8**, and on `cs` to **6–10 correct of 19**,
  while the *guided* frontier models hold 7–8 and 17–18. Fine-tuning teaches the
  corpus distribution — which the simple set resembles — not the language's reasoning;
  in-context rules generalize to novel and harder shapes better than weights do.
  Sharpest tell: trained `mistral24b` compiles **7/8** on the large set but only
  **3** are correct. It writes valid Aether for hard novel tasks, then gets the
  algorithm wrong.
- **The builtins corpus broadened hard-task range — the point of the change.** The
  old-corpus baseline compiled **0 of 8** on the large set: it could not produce
  valid Aether for those novel tasks at all. The builtins-augmented model compiles
  **7 of 8** (3 correct), with a small simple-set gain on top. It dipped on `cs` (−3, but
  inside that board's small-n noise). Net: adding the builtin reference made the
  fine-tune materially more robust on novel shapes without hurting the core — exactly
  the hoped-for result.
- **MoE punches above its active parameters.** `qwen3-coder30b-a3b` (30B total, ~3B active)
  tops the set at **29/30 on simple with no guide** — the closest a fine-tune comes to
  the guided frontier tier, on a fraction of the active compute.
- **Without the guide in context, repair helps less.** The trained models retry
  heavily on `cs` but fix little (`mistral24b`: 15 retried, 2 fixed). The guide
  side's self-correction works because the coded diagnostic points back into a guide
  section the model can re-read; a fine-tune with nothing in context has only its
  weights to fall back on, and the second pass mostly repeats the first.

### What this does and does not show

- It shows a fine-tune can **stand in for the guide on simple-class work** — useful for
  offline or tiny-context deployment where you cannot spend the prompt tokens.
- It does **not** close the hard-task gap that in-context rules do. For a capable
  model the practical recommendation remains: paste the
  [concise guide](aether_for_llms_with_small_contexts.md) and skip fine-tuning;
  fine-tune only when you genuinely cannot put the guide in context.

### Status

`qwen36-35b-a3b` (Qwen3.6-35B-A3B, hybrid `qwen3_5_moe`) is now included, served as **bf16** (q8 is
broken for this hybrid arch). It needed the reasoning-model `stop:null` handling to score
at all — note its heavy repair use (simple: 13 retried, 12 fixed), the most of any model
here. `deepseek6.7b-cs-aug2-builtins` trained intact but is blocked from this board by an
upstream llama.cpp GGUF pre-tokenizer gap (see the deploy notes); its merged
checkpoint is preserved. Tables regenerate from the per-model result JSONs.

---

## cs-aug3

**Corpus:** `cs-aug3` (`training/out_cs_aug3`, generated
2026-07-01, corpus tag `2026-07-01-1`) — retrain of the full cs-aug2-builtins model
set (`mistral24b`, `qwen25-14b`, `qwen3-8b-nothink`, `qwen3-coder30b-a3b`) plus, for the first
time, a dense ~27B model (`qwen36-27b`, Qwen3.6 dense).
**Test suite:** same three instruments/versions as above (`tasks_v2_pos.json`
`2026-06-21-1`, `tasks_hard.json` `2026-06-21-1`, `tasks_cs.json` `2026-06-23-1`),
`--docs none`, repair on.

`qwen36-27b` was evaluated at two serving precisions: **NVFP4/vLLM (host-b)** and
**Q8 GGUF/ollama (host-a)**. Two real budget bugs were found and fixed mid-run on
both before any result could be trusted: (1) the ollama Modelfile pinned `num_ctx
8192`, far too small for this reasoning model's thinking phase on harder tasks —
raised to 40960; (2) `request_timeout_seconds` was set well under the worst-case
decode time for a full 32768-token reasoning response at this hardware's throughput
(~5.4 tok/s Q8/host-a, ~13 tok/s NVFP4/host-b) — raised to 9000s and 5400s
respectively. Even after both fixes, host-a's Q8/ollama board kept producing an
unreliable signal — orphaned in-flight generations repeatedly survived client-side
kills and wedged the server's single decode slot, plus a reproducible cluster of
instant failures at every relaunch — and was abandoned as not worth the ongoing
recovery cost. **The `qwen36-27b-cs-aug3` result below is NVFP4/vLLM on host-b
only**; no Q8/ollama number for this model is reported.

### Results — `qwen36-27b-cs-aug3` (NVFP4/vLLM, host-b), no guide, 3 repeats/task

| instrument | n (tasks×3 repeats) | generated | compiled | exact (rate) | fixed by repair | aether ver |
|---|---|---|---|---|---|---|
| simple (v2_pos) | 90 | 87 | 69 | 66 (73.3%) | 21 | `2026-07-01-4` |
| large | 24 | 20 | 7 | 7 (29.2%) | 7 | `2026-07-01-8` |
| cs | 57 | 54 | 36 | 36 (63.2%) | 18 | `2026-07-01-8` |

**This board's `simple` pass is not directly comparable to its `large`/`cs`
passes — real compiler drift, not rebuild noise.** These originally recorded
as opaque local build-timestamps (`20260701.1525_DEV` /
`20260702.1858_DEV`) — an umbrella build-versioning bug that silently
discarded Aether's real language version, fixed 2026-07-04 (see
[`aether_guided_benchmark.md`](aether_guided_benchmark.md)). Decoded against
git history, `20260701.1525_DEV` (`simple`) was built under language version
`2026-07-01-4`, four version bumps *before* `20260702.1858_DEV`
(`large`/`cs`, `2026-07-01-8`). The gap in between includes the AST-frontend
cutover (the text rewriter retired as the default frontend), several new
strict-rejection parser rules, and diagnostic recoding — not cosmetic
changes. So this board's own three numbers were not scored by the same
compiler: treat the `simple` result as a different, earlier-language-version
run than `large`/`cs`, not as one coherent 3-instrument sweep.

Run with `--repeats 3` (not the single-pass convention of the rest of this
table) for reliability given this model's reasoning-heavy, noisier generation
behavior — cells are raw totals out of the repeated case count, not directly
comparable cell-by-cell to the single-pass rows above without dividing by 3.
Normalized to the same **/30, /8, /19** basis as the rest of the table:
**~22/30 simple, ~2.3/8 large, ~12/19 cs** — squarely in line with the other
cs-aug3-generation dense/MoE models on this board, and consistent with the
broader finding above that fine-tuning buys the easy set, not the hard tail.

The other four cs-aug3 models (`mistral24b`, `qwen25-14b`, `qwen3-8b-nothink`,
`qwen3-coder30b-a3b`) were not re-verified in this session — their board status
should be checked the next time host-b is back up before folding them into
this table.
