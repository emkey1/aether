# Four defective tasks: what leaving them out changes (2026-12-09)

`known_defects.json` lists four of this batch's 1,026 frozen tasks whose expected output contradicts the task's own wording. Since 2026-12-09 every reading leaves them out. This file records what that changes in the results recorded before then. **No study's verdict changes.**

## Why they are left out and not rescored

- **Every prompt showed both.** A frozen task's prompt shows its expected output under its wording (`hide_expected_stdout` is false on all 1,026 tasks). On these four, each model was asked for two different answers at once.
- **No key is fair to the answers already given.** The archive holds 160 first attempts at these four tasks, in 40 reports (the two repair reports re-ask only failed tasks and are not counted here). 51 of them printed the shown output and passed; the rest failed, some by following the wording. Scoring the wording's answer instead would fail those 51, and accepting either answer would make these four tasks easier than the others.
- **One task's wording does not decide its answer.** It gives grid cells as number pairs without saying which number is the row.

## What stays as it was

- **The task file and the reports.** `tasks_frozen.json` and every archived report are unchanged: a report carries the task file's hash, and archived reports are never rewritten. A run on this file still asks the four tasks; they are dropped when the report is read.
- **Each study's recorded figures.** The result text of each study stays as written on its date. Each README has an amendment of 2026-12-09 with the figures without the four tasks.
- **Documents that quote those results.** Run result files, the model cards, the roadmap and the decision evidence quote the figures as recorded. A deciding difference moves by 0.09 points at most, and a run's count by three passes at most.

## What changed in the tools

- **The studies' scripts** (`compare.py` in each study below, and `repair.py` here) leave the listed tasks out of every count. `--with-defects` counts them and reproduces the recorded output line for line.
- **`tools/aether_paired.py`** leaves them out too, says so in its first line, and takes the same `--with-defects`.
- **`tools/aether_distill.py`** skips a listed task in `filter`, `harvest` and `harvest-python`, so a failure on one is never aimed at and none becomes a training pair.

## Each study's reading

All intervals are 95%, in points. "Recorded" counts every task; the verdict is the one the study's own rule gives, and it is the same in both columns.

| study | reading | recorded | without the four | verdict |
|---|---|---|---|---|
| `fv3-20261105` | targeted minus baseline | +3.70 [+1.90, +5.46], 1,026 tasks | +3.67 [+1.96, +5.43], 1,022 tasks | a gain |
| `fv3-20261105`, repair test | passing alone after repair, v3 against seed 42 | 51 against 33, p=0.063 | 51 against 33, p=0.063 | no difference after repair |
| `c1-20261118` | targeted minus control | +1.41 [-0.24, +3.07] | +1.32 [-0.29, +2.98] | not shown |
| `fbranch-20261108` | failing alone, average against the better branch | 45 against 29, p=0.081 | 45 against 29, p=0.081 | no better than a branch |
| `fpolish-20261108` | failing alone, polish against v3 | 108 against 63, p=0.00072 | 106 against 63, p=0.0012 | worse than a plain run |
| `fep-20261118` | three epochs minus two | +0.29 [-0.79, +1.36], 2,802 tasks | +0.25 [-0.82, +1.32], 2,798 tasks | no readable difference |
| `frestore-20261127` | Python, r16 minus v3 | -1.27 [-2.92, +0.39] | -1.27 [-2.94, +0.39] | no Python recovery shown |
| `frestore-20261127` | Aether, r16 minus v3 | -2.73 [-4.97, -0.58] | -2.74 [-4.89, -0.59] | costs Aether |
| `training_runs/gemma4-12b-late` | late minus all | -1.85 [-3.61, -0.15] | -1.81 [-3.52, -0.10] | a loss not separable from seed noise |
| `training_runs/gemma4-12b-late`, training host's session | late minus all | -1.36 [-3.02, +0.29] | -1.22 [-2.84, +0.44] | not resolved |
| `training_runs/qwen35-4b-la` | la minus base | +0.75 [-0.30, +1.78], 2,802 tasks | +0.73 [-0.32, +1.79], 2,798 tasks | no readable difference |

One reported line that decides nothing crosses 0.05: in `fep-20261118`, two epochs minus e3 at epoch 2 has a sign test of p=0.0515 with every task and p=0.044 without the four. Its interval excluded zero both times.

## The runs that brought the four tasks to light

Scored on the first 200 tasks of this file on 2026-12-09, first attempts without a guide. Their reports were filed after this page was first written (`training/training_runs/qwen38-flash-next-v1*/score/` and `training/training_runs/base-qwen38-flash-next-python-20261209/score/`) and are rows of the table below:

| run | recorded, of 200 | without the four, of 196 |
|---|---|---|
| Qwen3.8-Flash-Next fine-tune, last step, Aether | 188 | 188 |
| the same run at step 650 | 187 | 186 |
| the same run at step 325 | 184 | 183 |
| the last step merged and quantized to a 4-bit GGUF (scored after the four were found) | 183 | 183 |
| the untrained base model, Python | 189 | 189 |

The untrained base model writing Aether without a guide passed none of them (the last row of the table below). The checkpoint choice those runs were scored for is unchanged: the last step.

## Every archived report

Printed by `python3 training/distill/fv3-20261105/defects_effect.py`; `--check` compares this file with what it prints. A pass is a first attempt with the exact output and the expected return code. The two repair reports re-ask only the tasks a run failed, so they hold two of the four.

| report | scored | cases | passed | listed tasks in it | of those passed | cases without them | passed without them |
|---|---|---|---|---|---|---|---|
| `training/distill/c1-20261118/report__filter_c1.json.gz` | Aether, first attempt | 1026 | 866 | 4 | 1 | 1022 | 865 |
| `training/distill/c1-20261118/report__filter_c1_s42.json.gz` | Aether, first attempt | 1026 | 870 | 4 | 1 | 1022 | 869 |
| `training/distill/c1-20261118/report__filter_v3_c1s.json.gz` | Aether, first attempt | 1026 | 886 | 4 | 2 | 1022 | 884 |
| `training/distill/c1-20261118/report__filter_v3_s42_c1s.json.gz` | Aether, first attempt | 1026 | 879 | 4 | 2 | 1022 | 877 |
| `training/distill/fbranch-20261108/report__filter_avg.json.gz` | Aether, first attempt | 1026 | 878 | 4 | 2 | 1022 | 876 |
| `training/distill/fbranch-20261108/report__filter_s3407.json.gz` | Aether, first attempt | 1026 | 894 | 4 | 2 | 1022 | 892 |
| `training/distill/fbranch-20261108/report__filter_s42.json.gz` | Aether, first attempt | 1026 | 886 | 4 | 2 | 1022 | 884 |
| `training/distill/fep-20261118/report__filter_e2.json.gz` | Aether, first attempt | 2802 | 2477 | 4 | 0 | 2798 | 2477 |
| `training/distill/fep-20261118/report__filter_e3.json.gz` | Aether, first attempt | 2802 | 2485 | 4 | 1 | 2798 | 2484 |
| `training/distill/fep-20261118/report__filter_e3_ep2.json.gz` | Aether, first attempt | 2802 | 2445 | 4 | 1 | 2798 | 2444 |
| `training/distill/fpolish-20261108/report__filter.json.gz` | Aether, first attempt | 1026 | 847 | 4 | 0 | 1022 | 847 |
| `training/distill/frestore-20261127/report__aether_r16.json.gz` | Aether, first attempt | 1026 | 856 | 4 | 2 | 1022 | 854 |
| `training/distill/frestore-20261127/report__aether_v3.json.gz` | Aether, first attempt | 1026 | 884 | 4 | 2 | 1022 | 882 |
| `training/distill/frestore-20261127/report__python_base.json.gz` | Python, first attempt | 1026 | 964 | 4 | 2 | 1022 | 962 |
| `training/distill/frestore-20261127/report__python_e16.json.gz` | Python, first attempt | 1026 | 968 | 4 | 3 | 1022 | 965 |
| `training/distill/frestore-20261127/report__python_r16.json.gz` | Python, first attempt | 1026 | 928 | 4 | 2 | 1022 | 926 |
| `training/distill/frestore-20261127/report__python_v3.json.gz` | Python, first attempt | 1026 | 941 | 4 | 2 | 1022 | 939 |
| `training/distill/frestore-20261127/report__python_v3_late.json.gz` | Python, first attempt | 1026 | 944 | 4 | 2 | 1022 | 942 |
| `training/distill/fv3-20261105/report__filter_v2.json.gz` | Aether, first attempt | 1026 | 838 | 4 | 1 | 1022 | 837 |
| `training/distill/fv3-20261105/report__filter_v2_s42.json.gz` | Aether, first attempt | 1026 | 863 | 4 | 2 | 1022 | 861 |
| `training/distill/fv3-20261105/report__filter_v3.json.gz` | Aether, first attempt | 1026 | 892 | 4 | 2 | 1022 | 890 |
| `training/distill/fv3-20261105/report__filter_v3_s42.json.gz` | Aether, first attempt | 1026 | 885 | 4 | 2 | 1022 | 883 |
| `training/distill/fv3-20261105/report__repair_v2_s42.json.gz` | Aether, first attempt | 163 | 21 | 2 | 0 | 161 | 21 |
| `training/distill/fv3-20261105/report__repair_v2_s42.json.gz` | Aether, last attempt | 163 | 66 | 2 | 0 | 161 | 66 |
| `training/distill/fv3-20261105/report__repair_v3.json.gz` | Aether, first attempt | 134 | 15 | 2 | 0 | 132 | 15 |
| `training/distill/fv3-20261105/report__repair_v3.json.gz` | Aether, last attempt | 134 | 55 | 2 | 0 | 132 | 55 |
| `training/training_runs/base-qwen38-flash-next-python-20261209/score/python__fresh200.json.gz` | Python, first attempt | 200 | 189 | 4 | 0 | 196 | 189 |
| `training/training_runs/gemma4-12b-late/report__filter_v3.json.gz` | Aether, first attempt | 1026 | 890 | 4 | 2 | 1022 | 888 |
| `training/training_runs/gemma4-12b-late/report__filter_v3_late.json.gz` | Aether, first attempt | 1026 | 857 | 4 | 1 | 1022 | 856 |
| `training/training_runs/gemma4-12b-late/report__filter_v3_late_s42.json.gz` | Aether, first attempt | 1026 | 874 | 4 | 2 | 1022 | 872 |
| `training/training_runs/gemma4-12b-late/report__filter_v3_s42.json.gz` | Aether, first attempt | 1026 | 879 | 4 | 2 | 1022 | 877 |
| `training/training_runs/gemma4-12b-late/report__host_v3.json.gz` | Aether, first attempt | 1026 | 872 | 4 | 2 | 1022 | 870 |
| `training/training_runs/gemma4-12b-late/report__host_v3_late.json.gz` | Aether, first attempt | 1026 | 857 | 4 | 1 | 1022 | 856 |
| `training/training_runs/gemma4-12b-late/report__host_v3_late_s42.json.gz` | Aether, first attempt | 1026 | 874 | 4 | 0 | 1022 | 874 |
| `training/training_runs/gemma4-12b-late/report__host_v3_s42.json.gz` | Aether, first attempt | 1026 | 887 | 4 | 2 | 1022 | 885 |
| `training/training_runs/qwen35-4b-la/report__filter_qwen35-4b-la-base-s3407.json.gz` | Aether, first attempt | 2802 | 2077 | 4 | 0 | 2798 | 2077 |
| `training/training_runs/qwen35-4b-la/report__filter_qwen35-4b-la-base-s42.json.gz` | Aether, first attempt | 2802 | 2050 | 4 | 0 | 2798 | 2050 |
| `training/training_runs/qwen35-4b-la/report__filter_qwen35-4b-la-la-s3407.json.gz` | Aether, first attempt | 2802 | 2069 | 4 | 0 | 2798 | 2069 |
| `training/training_runs/qwen35-4b-la/report__filter_qwen35-4b-la-la-s42.json.gz` | Aether, first attempt | 2802 | 2100 | 4 | 1 | 2798 | 2099 |
| `training/training_runs/qwen38-flash-next-v1/score/tuned__fresh200.json.gz` | Aether, first attempt | 200 | 188 | 4 | 0 | 196 | 188 |
| `training/training_runs/qwen38-flash-next-v1-gguf-q4-20261209/score/tuned__fresh200.json.gz` | Aether, first attempt | 200 | 183 | 4 | 0 | 196 | 183 |
| `training/training_runs/qwen38-flash-next-v1-s325/score/tuned__fresh200.json.gz` | Aether, first attempt | 200 | 184 | 4 | 1 | 196 | 183 |
| `training/training_runs/qwen38-flash-next-v1-s650/score/tuned__fresh200.json.gz` | Aether, first attempt | 200 | 187 | 4 | 1 | 196 | 186 |
| `bench/results/q38_baseline_20261207/U3_nothink_none__fresh1026.json.gz` | Aether, first attempt | 218 | 0 | 4 | 0 | 214 | 0 |

## What is not known

- **The rest of this file.** Only the first 200 tasks were scored that day, and only the four that failed for both models were read against their wording. A defective task that a model passed by printing the shown output would not have been noticed. The other 826 tasks are unchecked.
- **The earlier batches.** `f1-20261103`, `f2-20261103` and `f3-20261103` were frozen the same way: one program's output, checked only for line patterns the prompt quotes. They are unchecked, and they are also where the distilled training pairs came from.
- **How a future batch avoids it.** `freeze --agree` keeps a task only where two programs print the same output; see this batch's README for what that costs.
