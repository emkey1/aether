# fbranch-20261108: two late branches of v3, averaged, read on 1,026 fresh tasks

Averaging and TIES-merging the two seeds of `gemma4-12b-v2` both failed (`../favg-20261105/`, `../fties-20261106/`): runs that diverge from the first step learn changes that barely line up (cosine 0.23). Runs that share most of their training and split late usually stay compatible. This tests that, on the owner's word, after `../fpolish-20261108/`.

- **Trunk:** the published `gemma4-12b-v3` merged weights.
- **Branches:** `gemma4-12b-v3-branch-s3407` and `gemma4-12b-v3-branch-s42`, each a fresh LoRA trained for one more epoch of `v3-20261104` at lr 5e-5, differing only in seed.
- **Merge:** `average_weights.py`, the mean of the two branches, with the trunk as base for the cosine between their changes.
- **Read:** all three at int8 on the 1,026 fresh tasks of `../fv3-20261105/`, no guide, no repair. None of them trained on those tasks.

## The reading, fixed before training

The average against the better branch (fewer failures): tasks only one of the two fails on first attempt, exact two-sided sign test.

| result | reading |
|---|---|
| fewer failures than the better branch, p < 0.05 | **late-branch averaging helps**; publishing anything is the owner's decision |
| p >= 0.05 | **no better than a branch** |
| more failures than the better branch, p < 0.05 | **worse than a branch** |

**Reported, not deciding:** each branch against `gemma4-12b-v3` itself (does an extra epoch help on its own), the average against v3, the cosine between the branches' changes, and failure classes.

## Limits, stated now

- **One branch length and learning rate,** fixed now.
- **First attempts only,** at int8, on one pair of branches.

## Result (2026-11-09)

Both branches trained in about 80 minutes each on the training host; the three passes ran side by side on the scoring Mac with no infrastructure failures, and every smoke passed.

| 1,026 fresh tasks, first attempt | failed | coded / return code / wrong output |
|---|---:|---|
| v3 (the trunk, published) | 134 | 43 / 5 / 86 |
| branch, seed 3407 | 132 | 44 / 6 / 82 |
| "branch, seed 42": not the branch (this pass answered with `gemma4-12b-v3-s42`; see the correction below) | 140 | 48 / 4 / 88 |
| **average of the branches** | **148** | **45 / 5 / 98** |

**The reading: no better than a branch.** Against the better branch, seed 3407 (the only branch read; see the correction below), the average fails alone 45 tasks and the branch 29, p=0.08, so the direction is against averaging.

- **An extra epoch did nothing measurable:** 45 to 47 against v3 for seed 3407 (p=0.92); the 64 to 58 (p=0.65) once given for seed 42 is v3's other training seed against v3, not the branch (see the correction below).
- **This was not the late branch it meant to be.** Each branch trained a fresh LoRA, and a fresh LoRA starts from random matrices set by its seed, so the two learned in unrelated directions from their first step: the cosine between their changes to the trunk is 0.002 (`average_stats.json`), against 0.23 between the two full seeds. A true late branch resumes one adapter from a shared checkpoint and changes only the data order. That was not tested.

Nothing follows for publishing.

**Review note (2026-11-17).** The explanation above for the cosine of 0.002 is not established. The two full seeds were also fresh LoRAs from different random starts, and their changes had a cosine of 0.23. The branches' changes are small (norm about 5, against 26), and they are measured between exports already rounded to BF16, where a change that small is mostly zero or one step. Rounding may account for much of the low figure. What stands: this was not a test of resuming one adapter with two data orders.

**Correction (2026-11-28): the seed-42 pass did not answer with the seed-42 branch.** Found by roadmap R3's step 0 (`results/decisions/r3_seed_pairs_step0_2026-11-28.md`, "fbranch") and checked again for this note:

- `report__filter_s42.json.gz` was served as `aether-gemma4-12b-v3-s42-q8-32k`, the model name `../fv3-20261105/report__filter_v3_s42.json.gz` used for `gemma4-12b-v3-s42`, v3's other full training seed. The seed-3407 branch had a name of its own.
- Its first programs are byte-identical to fv3's v3-s42 pass on 1,008 of 1,026 tasks, and to v3's on 135. The seed-3407 branch matches v3 on 250, and v3's two seeds match each other on 134. A one-epoch branch of v3 cannot answer like v3's other seed on nearly every task.
- So that pass most likely answered with the v3-s42 model already in the scoring Mac's model store under that name. The scoring script is not committed, so this is inferred from the reports, not confirmed from a log.

What it changes: the seed-42 branch was never read. Its row in the table, and the 64 to 58 above, describe v3-s42 against v3 (886 passes here against 885 in fv3).

What stands:
- The average itself. `average_stats.json` shows the merged parent's change from the trunk has norm 5.11, a branch-sized change against about 26 for a full seed, so the average holds the real seed-42 branch, and so does the cosine of 0.002.
- The reading. The average (148 failures) was compared with seed 3407 (132) as the better branch. Had the unread seed-42 branch failed fewer than 132, it would have been the comparison instead, and the average would only look worse. So "no better than a branch" can only move towards "worse than a branch", never towards "helps", and nothing follows for publishing.

## Amendment (2026-12-09): four defective tasks left out

Four of fv3's 1,026 tasks have a frozen expected output that contradicts the task's own wording, and every prompt showed both (`../fv3-20261105/known_defects.json`). No answer to them can be scored fairly, so `compare.py` now leaves them out of every count. `--with-defects` counts them and prints the figures recorded above, which stay as they were written. `../fv3-20261105/known_defects_effect.md` has every study's figures side by side.

**The verdict is unchanged: no better than a branch.** No pair of runs disagrees on any of the four, so only the failure counts move. Without the four tasks `compare.py` prints:

```text
note: left out 4 tasks with a defective expected output (known_defects.json); --with-defects counts them
branch s3407  failed  130 of 1022: coded 42, return code 6, wrong output 82
branch s42    failed  138 of 1022: coded 47, return code 4, wrong output 87
average       failed  146 of 1022: coded 43, return code 5, wrong output 98
v3            failed  132 of 1022: coded 41, return code 5, wrong output 86

THE READING, average against the better branch (branch s3407): the average fails alone 45, the branch 29, p=0.081
  NO BETTER THAN A BRANCH

reported
  branch s3407 against v3: fails alone 45, v3 fails alone 47, p=0.92
  branch s42 against v3: fails alone 64, v3 fails alone 58, p=0.65
  average against v3: fails alone 52, v3 fails alone 38, p=0.17
```
