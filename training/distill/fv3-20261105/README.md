# fv3-20261105: re-testing the targeted pairs on new fresh tasks

**Result, 2026-11-06: a gain.** Targeted minus baseline +3.70 points, 95% interval [+1.90, +5.46]. See "Result" below.

`../../training_runs/gemma4-12b-v3/` found no gain from the 298 targeted pairs, but its reading rests on 53 held-out tasks, which only resolve about 11 points either way. The 1,776 tasks of `f1`, `f2` and `f3-20261103` cannot settle it, because `v3-20261104` trained on pairs made from them. This batch writes about 1,000 new tasks that neither arm has seen, and has all four existing runs answer them at int8, with no guide and no repair, on the 1.0 release binary. No training is involved.

| arm | run | seed |
|---|---|---|
| baseline | `gemma4-12b-v2` (the published int8 form) | 3407 |
| baseline | `gemma4-12b-v2-s42` | 42 |
| targeted | `gemma4-12b-v3` | 3407 |
| targeted | `gemma4-12b-v3-s42` | 42 |

Tasks and Python come through T'Ra's large-open lane as in `f3-20261103`, with the same category rotation. The dataset builder never takes `training/distill/`. Earlier batches' tasks count as duplicates, so these do not repeat the ones behind the pairs. The programs are read for pass or fail and for which sorting calls they use, and nothing here reaches a dataset.

## The reading, fixed before the tasks are written

`compare.py` computes it. The measure is the first-attempt pass rate, averaged over each arm's two seeds, targeted minus baseline, with a paired bootstrap over tasks (10,000 resamples, seed 42).

| 95% interval | reading | what follows |
|---|---|---|
| above zero | **a gain** | the owner decides on the control arm in `../../PLAN-failure-targeted-batch.md`, and on a batch filtered on two seeds |
| below zero | **a loss** | no retraining on these pairs |
| includes zero | **no readable difference** | no retraining on these pairs, and the upper end says how large a gain is ruled out |

By my estimate, about 1,000 tasks resolve about 1.6 points either way, against 11 on the 53 held-out tasks. This reading replaces nothing: the verdict in `../../training_runs/gemma4-12b-v3/RESULTS.md` stands for its own test.

**Reported, not deciding:**
- Each seed's difference, with a sign test, and the gap between the seeds in each arm.
- Failure class and area for each run.
- **Does a taught idiom transfer?** How many programs in each arm use `sorted_by` or `sorted_by_desc` and how many of those pass, and how many pass `sorted` an extra argument. v2's data uses these builtins in at most 9 of 2,058 Aether instruction records, and the 298 pairs add 14 more uses (`../coverage-20261105/`).

## Limits, stated now

- **First attempts only,** at int8. Seed 42's baseline is known to be stronger on the earlier tasks, and both baseline seeds count equally in the average.
- **The rotation is not the benchmark's mix.**
- **All four runs share one Mac and one Ollama server.** The driver stops if the server's version changes between passes.

## Result (2026-11-06)

1,056 tasks were written and 1,026 survived freezing. The four passes ran on the scoring Mac at int8 on Ollama 0.40.13, on the 1.0 grader, with no infrastructure failures or empty answers, and all prompts match. On the owner's word the last pass, seed 42's targeted run, ran beside the others instead of after them, which was about 1.3 times faster. `compare.py` prints the tables.

| first attempt, 1,026 tasks | passed | failed | coded / return code / wrong output |
|---|---:|---:|---|
| baseline, seed 3407 | 838 | 188 | 49 / 9 / 130 |
| baseline, seed 42 | 863 | 163 | 66 / 7 / 90 |
| targeted, seed 3407 | 892 | 134 | 43 / 5 / 86 |
| targeted, seed 42 | 885 | 141 | 48 / 4 / 89 |

**The reading: a gain.** Targeted minus baseline is +3.70 points, with a 95% interval of [+1.90, +5.46], about 38 tasks of 1,026.

- **Both seeds point the same way.** At seed 3407 the targeted run gains 110 tasks and loses 56 (p=3e-5), and at seed 42 it gains 89 and loses 67 (p=0.09). Both targeted runs fail fewer tasks than either baseline.
- **Wrong output fell most:** 130 and 90 at baseline, 86 and 89 targeted. The plan expected this class to respond least.
- **The taught idiom transferred, a little.** `sorted_by` appears in 6 and 1 baseline programs and in 12 and 5 targeted ones. Seed 42's 14 calls of `sorted` with an extra argument fall to 2.
- **Every area improves,** core most: 94 and 75 failures at baseline, 60 and 69 targeted.

**Why the 53 held-out tasks did not show it.** This interval is about six times narrower. The held-out estimate of +5.7 points is consistent with this +3.7, and its interval of about 11 points either way could not exclude zero.

**What it does not show:**
- **That targeting is what helps.** These tasks come from the same writer and category rotation as the 1,776 behind the pairs, so they sit close to the pairs' distribution, closer than the benchmark does. More pairs of this style might help as much whether or not they target failures. That is the question the control arm in `../../PLAN-failure-targeted-batch.md` answers: v2 plus the same number of pairs from tasks the fine-tune passed.
- **Repair.** First attempts only. On the benchmark after repair the targeted runs were behind, 38.5 against 40.5 on held-out.
- **The benchmark's tasks.** This set is not their mix.

The verdict of `../../training_runs/gemma4-12b-v3/RESULTS.md` stands for its own test. What follows is the owner's decision: the control arm, and a batch filtered on two seeds.

## Repair test (set up 2026-11-07, before any of it ran)

The owner chose v3 (seed 3407) to replace the published model on these first attempts, but on the benchmark at int8 its repair is weak: 95 (102) against seed 42's 96 (114), and repair fixed 7 of its 31 failures (`../../training_runs/gemma4-12b-v3-q8/`). Before the swap is merged, each candidate re-answers its own failed tasks here with two repair rounds, as the benchmark does: v3's 134 and seed 42's baseline's 163. A task counts as passed after repair if its first attempt passed in the run above, or if the repair run passes it. `repair.py` computes the reading.

- **The reading:** tasks only one of the two passes after repair, over all 1,026, with an exact two-sided sign test. **v3 is better after repair** with more tasks in its favour at p < 0.05, **seed 42 is better after repair** with the reverse, and otherwise **no difference after repair**. Which to publish stays the owner's decision.
- **Reported:** how many re-asked first attempts reproduce the original at T=0, and each candidate's failures fixed by repair.

**Repair result (2026-11-07): no difference after repair.** v3 passes 947 of 1,026 after repair and seed 42's baseline 929. v3 alone passes 51 tasks and seed 42 alone 33, p=0.063, so the direction favours v3 but misses the bar. Repair fixed 55 of v3's 134 failures and 66 of seed 42's 163. On these tasks v3's repair is not the weakness the 126 benchmark tasks suggested (2 to 14 there).

Only 79 and 85 of the re-asked first programs matched the original run's byte for byte, at T=0, on the same Mac and model. Several models shared the Mac for these runs, and the earlier ones too, so generation is not fully reproducible from run to run here. That adds noise to single-pass comparisons, not bias.

## Review notes (2026-11-17)

A review of this batch found the numbers right and three statements too strong.

- **The interval is conditional on these four sets of weights.** It resamples tasks, not seeds. A seed alone moves these totals by about 2.4 points (838 against 863 for the two baselines), and the gain is +5.3 points at seed 3407 and +2.1 at seed 42. With two runs a side, a rough recipe-level figure is +3.7 points give or take about 3. "These two targeted runs beat these two baseline runs" stands. "The pairs give +3.7 [+1.9, +5.5]" as a statement about the recipe is weaker than the Result section reads.
- **The repair figures include a second first attempt.** The repair run asks each failed task again from the start. 15 of v3's 134 and 21 of seed 42's 163 passed on that fresh first attempt, with no repair. Repair itself fixed 40 of 119 and 45 of 142. The totals 947 and 929 therefore give failed tasks two first attempts and are not the benchmark's protocol. The sign test's direction is unaffected, since the extra draws favour seed 42.
- **The gain sits where the pairs sit.** No near-copies were found: the highest word 5-gram overlap between a task here and a pair's task is 0.11. But the five categories with the most pairs hold 249 of these tasks and give 22 of the 38 tasks gained. This is a gain on tasks of the pairs' own kind.

`gemma4-12b-v3` (seed 3407) was then chosen for publishing on these same tasks, over `gemma4-12b-v2-s42`. Its 134 is the lowest of the four runs here, and it is not separable from its own second seed (65 to 58, p=0.59).

## Known defective tasks (found 2026-12-09)

`known_defects.json` lists four of the 1,026 tasks whose frozen expected output contradicts the task's own wording. **Every reading now leaves them out**, and `known_defects_effect.md` records what that changes in each study and each archived report.

- **How they were found.** The first 200 tasks in file order were answered once by a fine-tune writing Aether (188 exact) and once by an untrained base model writing Python (189 exact), both without a guide. Four tasks failed for both, and each was read against its wording.
- **Why they exist.** A task's expected output is the stdout of one model-written Python program (`tools/aether_distill.py freeze`). Where that program read the wording differently from its writer, its answer was frozen anyway.
- **Why they are left out and not rescored.** A frozen task's prompt shows its expected output under its wording, so every model was asked for two different answers at once. Some answers in the archive followed the shown output and passed; others followed the wording and failed. No key is fair to both, and one of the four gives grid cells without saying which number is the row.
- **What stays as it was.** `tasks_frozen.json` and every archived report are unchanged, because reports hash the task file: a run on this file still asks the four tasks, and they are dropped when it is read. The figures in the sections above stay as recorded.
- **What is not known.** Only those 200 tasks were scored that day, and only the four that failed for both models were read. A defective task that a model passed by following the shown output would not have been seen. The other 826 tasks here, and the batches frozen the same way before this one, are unchecked.

### The reading without the four tasks

`compare.py` and `repair.py` leave the listed tasks out; `--with-defects` counts them and prints the figures recorded above. **Both verdicts are unchanged: a gain, and no difference after repair.**

```text
note: left out 4 tasks with a defective expected output (known_defects.json); --with-defects counts them
audit
  baseline, seed 3407  1022 tasks, empty 0, length caps 0, grader timeouts 0, prompts matching the first run 1022, grader ['b968240e919c']
  baseline, seed 42    1022 tasks, empty 0, length caps 3, grader timeouts 0, prompts matching the first run 1022, grader ['b968240e919c']
  targeted, seed 3407  1022 tasks, empty 0, length caps 0, grader timeouts 0, prompts matching the first run 1022, grader ['b968240e919c']
  targeted, seed 42    1022 tasks, empty 0, length caps 1, grader timeouts 0, prompts matching the first run 1022, grader ['b968240e919c']

first attempt, 1022 tasks: passed, failed, coded / return code / wrong output
  baseline, seed 3407   837  185   48 / 9 / 128
  baseline, seed 42     861  161   65 / 7 / 89
  targeted, seed 3407   890  132   41 / 5 / 86
  targeted, seed 42     883  139   47 / 4 / 88

THE READING: targeted minus baseline +3.67 points, 95% interval [+1.96, +5.43], 56 tasks of 1022 at the upper end
  A GAIN

reported, not deciding
  seed 3407: targeted gains 109, loses 56, p=4.5e-05
  seed 42: targeted gains 89, loses 67, p=0.092
  baseline seeds: seed 3407 alone passes 69, seed 42 alone passes 93, p=0.07
  targeted seeds: seed 3407 alone passes 65, seed 42 alone passes 58, p=0.59
```

```text
note: left out 4 tasks with a defective expected output (known_defects.json); --with-defects counts them
v3     : first attempt 890 of 1022, repair fixed 55 of 132, after repair 945; re-asked first programs identical 79 of 132
v2_s42 : first attempt 861 of 1022, repair fixed 66 of 161, after repair 927; re-asked first programs identical 85 of 161

THE READING: after repair v3 alone passes 51, seed 42 alone passes 33, p=0.063
  NO DIFFERENCE AFTER REPAIR
```

### What changed in the tool

- **Reading.** `aether_distill.scored_keys` gives a reading its task ids without the listed ones, and `tools/aether_paired.py` does the same. The `filter`, `harvest` and `harvest-python` stages skip a listed task, so a failure on one is never aimed at and none becomes a training pair.
- **Freezing.** `prompt_contradictions` no longer reads a bracketed index such as `[0]` as a placeholder: over the 3,995 frozen tasks of every batch here, that flags one task more, `dst_fv3_20261105_0122`, and no other. `python-cmd --second` and `freeze --agree` keep a task only where a second Python program prints the same output. Measured on these 200 tasks with the base model's Python as the second program, that drops 11: the four listed and seven the Aether fine-tune solved, so about one sound task in thirty is lost. That second program saw the expected output in its prompt, which a real second pass does not, so a real one may drop more.
