# The 27B and MoE fine-tunes re-scored on the 1.2 grader (2026-12-09)

The first Qwen3.8-Flash-Next fine-tune (`../qwen38-flash-next-v1/`) is scored on the 1.2 grader. The published fine-tunes'
archived scores come from older graders and from another serving stack, so they cannot be set beside it. This pass
scores both again with no guide on the 126 benchmark tasks, on the 1.2 grader, and then on the 1.0 release grader as a
same-day control: the same model, server, harness, prompts and seeds, and only the grader differs.

## Setup

- **Models:** `qwen38-27b-v1` as its bf16 Ollama import and `qwen36-35b-a3b-e3` as its int8 Ollama import, both with a
  32K context, on the scoring Mac. Temperature 0, reasoning off.
- **Pass:** no guide, first try plus two repairs, seed base 42, the eight suites. The settings of the fine-tunes' own passes.
- **Graders:** 1.2 (`2026-12-08-11`, built from the tag, binary sha256 `f109948a0e56...`) into `score/<model>/g12/`, then
  the published `aether-1.0-macos-arm64` release binary (`2026-10-30-1`) into `score/<model>/g10/`.
- **Driver:** `regrade12.sh`. Its header holds the reading, fixed before the run. The passes were interrupted and
  resumed with `--resume`; no report has an unmeasured case.

## Results: no guide, T=0, first try (after repair)

| model | grader | main (73) | held-out (53) | all (126) |
|---|---|---|---|---|
| 27B fine-tune, bf16 | 1.2 | 70 (73) | 36 (50) | 106 (123) |
| 27B fine-tune, bf16 | 1.0 | 69 (73) | 36 (46) | 105 (119) |
| MoE fine-tune (e3), int8 | 1.2 | 65 (68) | 37 (43) | 102 (111) |
| MoE fine-tune (e3), int8 | 1.0 | 64 (69) | 38 (43) | 102 (112) |

The archived scores, for reference: the 27B fine-tune 71 (72) and 37 (46) (grader `2026-10-20-12`, main served by vLLM), e3
65 (70) and 39 (47) (bf16 on vLLM, grader `2026-10-21-8`).

## The fixed reading: no readable grader effect

The measure is tasks solved after repair, grader 1.2 minus grader 1.0, paired by task, with a two-sided sign test on the
tasks that differ. A gain needs p < 0.05 with 1.2 ahead.

| model | 1.2 alone | 1.0 alone | sign test | first programs identical |
|---|---:|---:|---:|---:|
| 27B fine-tune | 4 | 0 | p = 0.125 | 110 of 126 |
| MoE fine-tune (e3) | 1 | 2 | p = 1.0 | 89 of 126 |

- **The 27B's four tasks are all held-out** (one in `frontier`, three in `sealed_toon`), solved in repair under 1.2 and
  not under 1.0. Four differing tasks cannot reach 0.05 whatever they show (the smallest possible p is 0.125), so this
  test could not have confirmed a gain of that size. e3 does not repeat the direction.
- **First tries do not move:** 1.2 alone 1 and 1.0 alone 0 for the 27B, 2 and 2 for e3.
- **The int8 serve is not repeatable at T=0.** e3 wrote the same first program in both passes for 89 of the 126 tasks
  only, so its pairing compares two samples of the model as much as two graders. The 27B's 16 differing first programs
  never change a first-try outcome.

## What the pass is for

On one grader (1.2), with no guide, first try (after repair): the Flash-Next fine-tune 107 (123), the 27B fine-tune
106 (123), e3 at int8 102 (111). The comparison is in `../qwen38-flash-next-v1/RESULTS.md`.
