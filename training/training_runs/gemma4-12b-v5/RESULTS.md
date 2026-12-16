# gemma4-12b-v5: results and release (scored 2026-12-13 to 15, published 2026-12-15)

**Retrained on the v3f data, the Gemma 4 12B fine-tune passes the release rule and replaced v3, the published
model trained on Aether 1.0.** v3f (`v3f-20261213`) is the v3e data plus batches for what v3e left out: the forms
Aether 1.1 and 1.2 added, `par`, file effects, methods and contracts. With no guide, its 6-bit GGUF solves 240 of the
280 frozen I9-F specifications against v3's 219, and 115 benchmark tasks after repair against 108. It is the first
release of this model trained on 1.2, and the first as a GGUF.

All scores are for the 6-bit GGUF (Q6_K, 9.8 GB) of the last training step, served by llama.cpp, no guide in the
prompt, graded by the 1.2 compiler. The seed-42 run is the 12B trained on v3e (the 1.2 data before v3f); it was the
baseline of the rule.

| Measure | v5 | v3, published | seed 42, v3e | v5 − v3, points (95% interval) | v5 − seed 42 |
|---|---|---|---|---|---|
| I9-F, 280 frozen specifications | 240 | 219 | 222 | +7.5 [+2.5, +12.5] | +6.4 [+1.1, +11.4] |
| Benchmark, 126 tasks, first attempt (after repair) | 103 (115) | 96 (108) | 98 (107) | after repair +5.6 [0.0, +11.1] | after repair +6.3 |
| Aether 1.1 and 1.2 forms, 124 tasks | 87 | 79 | 74 | +6.5 [-1.6, +14.5] | +10.5 [+1.6, +19.4] |
| 826 fresh tasks | 737 | 714 | 703 | +2.8 [+0.5, +5.1] | +4.1 [+1.6, +6.8] |

**The rule.** Two rules, each fixed before the score it reads existed, compared v5 with the seed-42 run. The first,
fixed before training, required a gain on the 1.1/1.2 forms with the benchmark and the fresh tasks as guards; v5
passed it on 2026-12-13. From 2026-12-14 I9-F decides (D126): a paired difference with a 95% interval above zero, and
none of the benchmark after repair, the fresh tasks and the 1.1/1.2 forms falling by more than 3 points. v5 passed
that too, and it is ahead of v3 on all four. The last step is released, as fixed before training. The step with the
lowest eval loss (800) was scored for inspection: 232 on I9-F, 107 after repair on the benchmark, 73 on the
1.1/1.2 forms.

**The 8-bit model for Ollama** was made from the same merged weights with Ollama's MLX quantization (8 bits, groups
of 64), exported and imported again, and scored under Ollama 0.40.22: 104 (115) on the benchmark, against 103 (115)
for the 6-bit GGUF.

`score_gguf_Q6_K/` holds the 6-bit GGUF's unit reports, packed: the eight benchmark suites, the smoke check, the
1.1/1.2 forms (`lang12`) and the 826 fresh tasks. `run.resolved.json` is the run as trained.

## Where the rest is

These are on pushed branches, not yet on `main`:

- **The run and its data** (branch `feature-tasks-1-2`): `training/config/runs/gemma4-12b-v5.json`, the dataset
  `training/datasets/v3f-20261213/` and the plan `training/PLAN-v3f-coverage.md`.
- **The I9-F programs and report** (branch `i9-open-programs`): `bench/open_programs/runs-fixed-20261214/`, with the
  readings in `bench/open_programs/README.md`.
- **The model cards** (branch `i9-open-programs`): `training/config/hf_release/README.gemma.gguf.md`,
  `README.gemma.merged.md`, `README.gemma.lora.md` and `README.gemma.int8.md`.

## Released on Hugging Face (2026-12-15)

| repository | what | size | Hub revision |
|---|---|---:|---|
| `emkey1/Gemma-4-12B-Aether-GGUF` | the 6-bit GGUF above (a new repository) | 9.8 GB | `7c7a7296` |
| `emkey1/Gemma-4-12B-Aether-int8` | the 8-bit model for Ollama | 12.8 GB | `f40a4469` |
| `emkey1/Gemma-4-12B-Aether` | the merged 16-bit model | 24.0 GB | `a99b3a2a` |
| `emkey1/Gemma-4-12B-Aether-LoRA` | the last step's adapter | 0.6 GB | `44bd8650` |

- **Staged, then promoted.** The three existing repositories had their published `main` tagged `v3` first; v5 was
  uploaded to a branch `v5`, checked file by file (the file list, the sizes and the SHA-256 of every file read back
  from the Hub against the local files), then `main` was moved to it and checked again. The GGUF repository was
  created private, checked on `main`, and made public with the others. v3 stays at the tag `v3`.
- **Read back with no token** after the promotion: all four repositories are public and serve the v5 card on `main`.
- **v5 reached `main` in all four within three minutes**, after the int8 upload was checked, because each card links
  the int8 repository.

## Not done, not known

- **Python and other languages** were not measured. v3 writes worse Python than its base model.
- **The merged model and the adapter** were not scored as such; every v5 score is for the 6-bit GGUF or the 8-bit
  model made from the same weights.
- **Memory on a 32 GB Mac:** the 8-bit model starts at 12 GB, but Ollama's runner grew to 77 GB over a full benchmark
  pass on a larger machine. On a 32 GB Mac, v3's 8-bit model finished a first pass, and by the second the runner
  reached 59 GB and swapped heavily. v5 was not run there.
