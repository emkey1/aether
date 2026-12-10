# qwen38-flash-next-v1 as a 4-bit GGUF (2026-12-09)

The fine-tune `../qwen38-flash-next-v1/` merged into its base and quantized for llama.cpp, scored with no guide on the
eight suites and on the first 200 fresh tasks. It asks whether the form that runs locally keeps the scores of the
adapter serve the fine-tune was trained and chosen with.

## Setup

- **Model.** The last step's adapter merged at 16 bits (336 GB), converted by llama.cpp `1352b6e` to one 16-bit GGUF
  (359.2 GB, 1,086 tensors), then `llama-quantize` type `Q4_K_M` with `--tensor-type ffn_down_exps=q4_0 --tensor-type
  per_layer_token_embd=q4_0`: 101,717,801,184 bytes, 4.53 bits a weight, 11 minutes. `gguf_quant.sh` is the script.
  The stock recipes are larger (Q4_K_S 113.3 GB, Q4_K_M 121.1 GB); `../qwen38-flash-next-v1/RESULTS.md` has the table
  and the reason.
- **Server.** The same llama.cpp's `llama-server`, 32K context, one slot, every layer on the GPU, thinking off through
  the chat template. It loads in 92 seconds and holds about 96 GB of memory.
- **Pass.** `gguf_score.sh`: the run's own harness copy, grader (1.2, `2026-12-08-11`) and destination settings, so
  temperature 0, seed base 42, no guide, first try plus two repairs on the 126 tasks, and first try only on the fresh
  tasks (`training/distill/fv3-20261105/tasks_frozen.json`, the first 200). 368 requests, 40.0 tokens a second over
  the pass, no infra failures, empty generations or length caps.

## Results: no guide, T=0, first try (after repair)

| | main (73) | held-out (53) | all (126) | fresh tasks, first try (196) |
|---|---|---|---|---:|
| the adapter on the 4-bit base, as trained | 70 (73) | 37 (50) | 107 (123) | 188 |
| **the merged model as this 4-bit GGUF** | **69 (72)** | **33 (50)** | **102 (122)** | **183** |

| suite | tasks | adapter | GGUF |
|---|---:|---|---|
| v2_pos | 35 | 33 (35) | 33 (35) |
| hard_v2 | 14 | 14 (14) | 14 (14) |
| hard_nontoon | 5 | 4 (5) | 4 (4) |
| cs | 19 | 19 (19) | 18 (19) |
| frontier | 15 | 13 (14) | 10 (13) |
| frontier_algo | 14 | 9 (13) | 9 (13) |
| frontier_spec | 12 | 8 (11) | 8 (12) |
| sealed_toon | 12 | 7 (12) | 6 (12) |

The fresh figures leave out the four defective tasks (`training/distill/fv3-20261105/known_defects.json`); counting
them, 188 and 183 of 200, since neither form passed any of the four.

## The reading: a few first tries lower, not distinguishable from zero

No reading was fixed before this pass. It was run as a check that the file works, so these are reported differences.

| GGUF minus adapter | difference | 95% interval | tasks gained, lost |
|---|---|---|---|
| main (73), first try | -1.4 points | [-6.9, +2.7] | 1, 2 |
| main (73), after repair | -1.4 points | [-4.1, 0.0] | 0, 1 |
| fresh (196), first try | -2.6 points | [-6.1, +1.0] | 4, 9 (sign test p = 0.27) |

- Over the main and fresh tasks together (269) the GGUF alone solves 5 and the adapter alone 11, sign test p = 0.21.
  The held-out suites are not paired by task: 33 first tries against 37, and 50 after repair for both.
- Every difference is negative and every interval includes zero. A small real cost is likely; the fresh tasks rule
  out a loss larger than about 6 points.
- **The two forms are different samples of the model.** They wrote the same first program for 22 of the 73 main
  tasks and 34 of the 196 fresh ones. They differ in the quantization (the base at 4 bits with the adapter attached,
  against the merged weights at 4.53 bits) and in the software that runs them. The 16-bit merged model does not fit
  the host, so the cost of the quantization alone was not measured.
- A recipe one step larger, with the expert down projections at 5 bits (106.9 GB), still fits the host and was not
  scored.
