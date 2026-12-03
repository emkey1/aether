# 1.01 against main of 2026-12-02 (guided)

Do the fixes of 1.02-dev change what models write? The same tasks, guides and models on two builds:

| Arm | Build | Guides |
|---|---|---|
| `old` | 1.01, language `2026-11-28-1` | those of 1.01 |
| `new` | `c8ec431`, language `2026-12-02-35` | those of that commit |

Full and medium guide, up to two repair rounds. A unit is one model, suite, repeat and arm; only units that both arms finished are
paired. `python3 bench/results/ver_ab_20261202/analyze_ver_ab.py` prints every number below from the packed reports (and checks its
counts against the harness's own).

## Result

The five hosted models that finished, 5,256 pairs:

| | `old` | `new` | Difference in points (95% interval) |
|---|---|---|---|
| First try | 4,506 (85.7%) | 4,512 (85.8%) | +0.11 [-0.78, +0.99] |
| After repair | 4,953 (94.2%) | 4,975 (94.7%) | +0.42 [-0.15, +0.95] |

**No difference that can be told from chance.** Full guide after repair +0.80 [-0.04, +1.60], medium +0.04 [-0.65, +0.72].

| Model | Pairs | First try | After repair |
|---|---|---|---|
| claude-haiku-5.5 | 1,752 | 1,629 -> 1,607 | 1,747 -> 1,747 |
| deepseek-v4.1-flash | 876 | 846 -> 857 | 848 -> 858 |
| gemma-4-26b-a4b | 876 | 663 -> 668 | 789 -> 792 |
| gpt-oss-120b | 876 | 799 -> 804 | 873 -> 876 |
| mistral-small-3.2-24b | 876 | 569 -> 576 | 696 -> 702 |
| qwen3.5-9b, 8 bit, local | 146 | 83 -> 80 | 103 -> 101 |

## Read these before quoting a number

- **Haiku's full-guide first try fell** from 92.4% to 89.6% (-2.74 [-5.14, -0.34]) over six repeats. It was one of ten groups looked at, repeats 3
  to 5 were run because repeats 0 to 2 had dropped, and alone they show 402 and 402 of 438.
- **Two models were stopped before they ended** (`or-granite-42-8b`, `or-qwen35-9b`), after a look at their numbers. Their reports are here, but they
  are not in the result above: what was kept was not chosen blind.
- **The local Qwen run has thinking off** (an empty think block before the answer), one task at a time, 4,000 tokens: 11 of 523 answers hit that
  limit. The hosted Qwen run had thinking on and 48,000 tokens, so the two are not comparable. Its harness copy was patched for the empty
  think block only; the patch is not in this repository.
- Hosted spending was capped by the owner at $45; $34.19 was spent.
