# 1.1 against the 1.2 candidate (guided, D124)

1.2's measurement row (D124): do the changes since 1.1 change what models write? The same tasks, guides and models on two builds:

| Arm | Build | Guides |
|---|---|---|
| `old` | 1.1, language `2026-12-04-6` | those of 1.1 |
| `new` | `08a0bc9`, language `2026-12-08-11` (the 1.2 candidate) | those of that commit |

Five hosted models, nine suites, three repeats, full and medium guide, up to two repair rounds; the design was the one of
`ver_ab_20261202` and was fixed before the start. A unit is one model, suite, repeat and arm; only units that both arms finished
are paired (all 270 did). `python3 bench/results/ver_ab_20261208/analyze_ver_ab.py` prints every number below from the packed
reports (and checks its counts against the harness's own).

## Result

4,380 pairs:

| | `old` | `new` | Difference in points (95% interval) |
|---|---|---|---|
| First try | 3,695 (84.4%) | 3,736 (85.3%) | +0.94 [-0.07, +1.96] |
| After repair | 4,110 (93.8%) | 4,145 (94.6%) | +0.80 [+0.16, +1.44] |

**After repair the candidate is about a point better, and the interval clears zero; the first try is level within chance.** Full
guide after repair +0.82 [-0.23, +1.83], medium +0.78 [-0.14, +1.78]; first try full +1.23 [-0.27, +2.74], medium +0.64
[-0.82, +2.19].

| Model | Pairs | First try | After repair |
|---|---|---|---|
| claude-haiku-5.5 | 876 | 802 -> 818 | 871 -> 875 |
| deepseek-v4.1-flash | 876 | 846 -> 852 | 852 -> 854 |
| gemma-4-26b-a4b | 876 | 665 -> 692 | 811 -> 839 |
| gpt-oss-120b | 876 | 804 -> 792 | 874 -> 876 |
| mistral-small-3.2-24b | 876 | 578 -> 582 | 702 -> 701 |

Most of the gain is Gemma's: +3.08 [+0.23, +5.94] first try, +3.20 [+1.14, +5.59] after repair.

## The same programs on the other binary

Sampling decides which program a model writes; re-grading the stored programs on the other arm's binary
(`tools/replay_bench.py`, no model calls) shows what the build alone does to them.

- **Every `old` attempt on the candidate:** first tries 3,695 -> 3,715 passes, 20 fail -> pass, **none pass -> fail**. Eleven
  attempts (eight programs) move from a coded error to a wrong answer: six LRU programs with a method that returns a tuple (TUP-001
  on 1.1) and two that write an array parameter in place (ARR-001 on 1.1, D122). Each was checked against a Python model of the
  program under Aether's rules (a returned array is a copy; a parameter written and never returned is the caller's): each prints
  what its own logic computes. None is a compiler fault.
- **Every `new` attempt on 1.1:** **no first try that fails on the candidate passes on 1.1.** 56 that pass on the candidate fail on
  1.1: ARR-001 27, SCOPE-001 17, TYPE-001 10, TUP-001 1, one uncoded.

## Read these before quoting a number

- **About ten model-and-guide groups were looked at**: one interval clear of zero by chance is expected. gpt-oss-120b's full-guide
  first try fell, -2.51 [-5.71, +0.46].
- **The task that moved most**, `algo_lru_eviction` (-7 first tries), is sampling: every `new` first try that failed it fails on
  1.1 too (Gemma's four were checked one by one; gpt-oss's three call `join` on an `Int[]`, a run-time stop on both builds).
- **The board was looked at twice while it ran** (at 141 and 169 of 270 units). Nothing was stopped, added or rerun after a look.
- **Thirteen units** (ten Mistral, three Haiku) first ended with cases the provider never answered; a later pass resumed them,
  and every report here has every case measured.
- **The Haiku lane stalled for 32 minutes** after its first pair: the driver's bare `wait` in its main shell also waited on the
  spend watcher. A separate watcher with the same limit replaced it, and the lane went on. No unit was lost or run twice.
- Units stopped starting at $26 of spending and every request stopped at $27.50 (the key had about $35 left that month);
  $21.94 was spent.
