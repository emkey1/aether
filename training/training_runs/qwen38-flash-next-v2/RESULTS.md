# qwen38-flash-next-v2: results and release (scored 2026-12-14 and 15, published 2026-12-16)

**Retrained on the v3f data, the Qwen3.8-Flash-Next fine-tune passes the release rule against v1 and replaced it on
Hugging Face.** v3f (`v3f-20261213`) is the v3e data plus batches for what v3e left out: the forms Aether 1.1 and
1.2 added, `par`, file effects, methods and contracts. The recipe is v1's. With no guide, its 4-bit GGUF solves 259 of
the 280 frozen I9-F specifications against v1's 247, and 114 benchmark tasks on the first attempt against 102.

All scores are for the form that ships: the last training step, merged at 16 bits and quantized to the 4-bit GGUF
(Q4_K_M with the expert down projections and the per-layer token table at q4_0, 101.7 GB), served by llama.cpp,
no guide in the prompt, graded by the 1.2 compiler.

| Measure | v2 | v1 | Difference, points (95% interval) |
|---|---|---|---|
| I9-F, 280 frozen specifications, first attempt | 259 | 247 | +4.3 [+0.7, +8.2] |
| Benchmark, 126 tasks, first attempt | 114 | 102 | +9.5 [+3.2, +16.7] |
| Benchmark, after repair | 124 | 122 | +1.6 [-2.4, +5.6] |
| Aether 1.1 and 1.2 forms, 124 tasks, first attempt | 92 | 86 | +4.8 [-2.4, +12.1] |
| 826 fresh tasks, first attempt | 767 | 765 | +0.2 [-1.5, +1.9] |

**The rule (D126), fixed before any score of v2 existed:** v2 replaces v1 when its paired difference on I9-F has a
95% interval above zero, and none of the other three falls by more than 3 points. It passed on all four. The last
step is released, as fixed before training; the adapters kept at the ends of epochs 1 and 2 were for inspection.

`score_gguf_Q4_K_M-q4_0/` holds the unit reports, packed: the eight benchmark suites, the smoke check, the 1.1/1.2
forms (`lang12`) and the 826 fresh tasks. `run.resolved.json` is the run as trained.

## Where the rest is

These are on pushed branches, not yet on `main`:

- **The run and its data** (branch `feature-tasks-1-2`): `training/config/runs/qwen38-flash-next-v2.json`, the
  dataset `training/datasets/v3f-20261213/` and the plan `training/PLAN-v3f-coverage.md`.
- **The I9-F programs and report** (branch `i9-open-programs`): `bench/open_programs/runs-fixed-20261214/`, with the
  readings in `bench/open_programs/README.md`.
- **The model cards** (branch `i9-open-programs`): `training/config/hf_release/README.q38fn.gguf.md` and
  `README.q38fn.lora.md`.

## Released on Hugging Face (2026-12-16)

| repository | what | size | Hub revision |
|---|---|---:|---|
| `emkey1/Qwen3.8-Flash-Next-Aether-GGUF` | the 4-bit GGUF above, split into three parts of at most 45 GB | 101.7 GB | `9257cb3e` |
| `emkey1/Qwen3.8-Flash-Next-Aether-LoRA` | the last step's adapter, with the tokenizer and chat template it was trained under | 5.7 GB | `5df0b20f` |

- **Staged, then promoted.** Each repository's published `main` was tagged `v1` first. v2 was uploaded to a branch
  `v2`, checked file by file (the file list, the sizes and the SHA-256 of every file read back from the Hub against the
  local files), then `main` was moved to it in one commit and checked again. v1's GGUF parts are no longer on `main`;
  they stay at the tag `v1`, as does v1's adapter.
- **Read back with no token** after the promotion: both repositories are public, `main` lists only the v2 files, and
  its card is the v2 card.
- **The 16-bit merged model is not published.** The adapter and the base rebuild it, and the GGUF is the form that
  was scored.

## Not done, not known

- **Python and other languages** were not measured. The fine-tunes before 1.2 lost much of theirs.
- **With the guide** v2 was not scored. For v1 the medium guide added 15 tasks on the 1.1/1.2 forms (101 against 86).
- **One seed.** No second seed of v2 was trained.
