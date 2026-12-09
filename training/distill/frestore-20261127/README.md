# frestore-20261127: gemma4-12b-v3 with its early layers put back to the base (written 2026-11-27, before any candidate was built or scored)

The owner asked on 2026-11-27 whether v3's changes to layers 0 to 15 are what damages its Python, and what restoring
the untrained layers there does to Python and to Aether, and said yes to running it on the training host.

**What is known before the session.**
- The published model's card, `training/config/hf_release/README.gemma.int8.md`: on the benchmark's 126 tasks in
  Python at int8, the untrained base passes 109 first attempts (125 after repair) and v3 68 (94). Many failed first
  attempts carry Aether into Python: `for i in 0..5:`, `has_toon()`, `toon_parse()`.
- `../fgraft-20261126/`, on 298 Aether records held out of both v3 seeds: the base with only v3's changes to layers 20
  to 47 has eval loss 0.0456 (v3 0.0430, base 0.7696), about 99.6% of v3's drop; with only v3's changes to layers 0 to
  19 it has 0.7878, slightly worse than the base. Between the two v3 seeds, the cosine of their changes to the base is
  0.000 in layers 0 to 15.
- `../../training_runs/gemma4-12b-late/`: LoRA trained on layers 20 to 47 only. Its preliminary reading on the
  training host is -1.36 points [-3.02, +0.29] in Aether against the all-layer recipe; the deciding session on the
  scoring Mac is still running. Its Python has not been measured.

Nothing here retrains anything. Every candidate is a fixed edit of fixed weights, so the readings describe these
weights (seed 3407's, the published ones), not a recipe, and training-seed noise does not enter them.

## Candidates

`build_restore.py` builds r16 and e16 from `gemma4-12b-v3`'s merged export and the untrained `gemma-4-12B-it`, by
layer, byte for byte, for each of the 328 LoRA-target tensors (the seven target projections in the 48 decoder layers).
It stops unless every other tensor is already byte-identical in the two files and every target tensor of v3 differs
from the base's, so r16 is exactly "v3 without its changes to layers 0 to 15". The header, config, tokenizer and chat
template are v3's. Its `restore_manifest.json` (copied here as `restore_manifest_<tag>.json`) records the inputs' and
the output's SHA-256.

| tag | layers 0-15 | layers 16-47 | answers |
|---|---|---|---|
| `base` | base | base | Python |
| `v3` | v3 | v3 | Python, Aether |
| `r16` (the question) | **base** | v3 | Python, Aether |
| `e16` (the reverse) | v3 | **base** | Python |
| `v3_late` (`gemma4-12b-v3-late`, LoRA trained on layers 20-47 only, seed 3407) | | | Python |

## The session

`score_host.sh`, on the training host, in one session: each model served at bf16 from its merged export by the vLLM
image of gemma4-12b-late's training-host session (`sha256:30a38a1d…`; it was removed from this host on 2026-11-27, is
copied back from another GPU host for this session and removed after it, on the owner's word), 16 requests at a time.
Every model answers `../fv3-20261105/`'s 1,026 frozen tasks with no guide and no repair, at T=0, seed 42:
- **Aether**, graded by the 1.0 release built for Linux (SHA-256 `923415…`), as in gemma4-12b-late's session.
- **Python**, the harness's `--python-baseline --skip-aether`: the program runs under the host's `python3` in the
  harness's docker sandbox (no network, no child processes) and passes on exactly the expected output and exit code.
  Every one of the 1,026 expected outputs was matched by an independent Python program when the tasks were frozen
  (`achievability: python-agreed-candidate`), so each task is solvable in Python.

Order: r16 (Aether, Python), v3 (Aether, Python), base, e16, v3_late (Python). `session_server_version.txt` records
the image, the grader, the worker count, the host's python3 and the sandbox image before the first pass; every pass
checks them and the session stops if one changed. A pass counts only with all 1,026 tasks measured, no infrastructure
failure, no empty answer and no leaked reasoning (`check_report.py`). The reports are packed as
`report__{python,aether}_<tag>.json.gz`.

## The reading, fixed now

`compare.py` computes it: first-attempt pass or fail per task, differences paired over the 1,026 tasks, 95% intervals
from a paired bootstrap over tasks (10,000 resamples, seed 42).

**Python (the question): r16 minus v3.**

| 95% interval | reading |
|---|---|
| above zero | **restoring layers 0-15 recovers part of v3's Python**; the share of the base-minus-v3 gap it recovers is reported with its interval |
| includes zero | **no Python recovery shown**; the upper end says how large a recovery is ruled out |
| below zero | **restoring layers 0-15 makes v3's Python worse** |

**Aether (the price): r16 minus v3,** at the 2.0-point margin of gemma4-12b-late:

| 95% interval | reading |
|---|---|
| above zero | **better at Aether than v3** |
| lower end at or above -2.0 points | **keeps Aether** |
| below zero | **costs Aether** |
| otherwise | **not resolved** |

**What follows.** Only "recovers part of v3's Python" together with "better" or "keeps Aether" makes r16 a candidate,
and a candidate changes nothing by itself: the same edit is first answered at int8 on the scoring Mac (the card's
eight Python suites and fv3's Aether), and anything about a release stays the owner's decision. Every other outcome:
no change, v3 stays as it is. Nothing here touches the published repositories.

**Reported, not deciding:**
- Where the Python damage sits: e16 minus base (do v3's changes to layers 0-15 alone cost Python?), and r16 minus base.
- The late-only LoRA run: v3_late minus v3 and minus base, in Python.
- Failure classes: Python (exit code, wrong output), Aether (coded, return code, wrong output).
- Aether written into Python: of each model's failed first Python programs, how many carry any of five markers fixed
  in `compare.py` before any program was read (`in a..b` outside a comment, a TOON builtin call, `println(`, an
  `fx {` block, an Aether `fn` / `let x:` / `loop` line), and how many carry each.
- v3's Aether answers here against the same weights' answers in gemma4-12b-late's training-host session (same image,
  grader and worker count): same first program and same pass or fail, when that report is present.

**Limits.** One set of weights. bf16 through vLLM, not the int8 Ollama form people download. First attempts only, no
repair. The 1,026 tasks were written for Aether by one writer; that they are solvable in Python is known, but they may
favour neither language's habits. The split at layer 16 is where the two seeds' changes stop being unrelated, not a
tuned boundary.

## Result (2026-11-27)

The session ran on the training host from 09:48Z to 15:54Z at 31a8c5f, in the order above, on one setup
(`session_server_version.txt`). Every pass answered all 1,026 tasks with no infrastructure failure, empty answer or
leaked reasoning. Both builds passed every check (`restore_manifest_<tag>.json`): r16 took 218 target tensors from v3
and 110 from the base, e16 the reverse; the other 349 tensors were byte-identical in both inputs, and no v3 target
equalled the base's. `compare.py` printed the same reading on the training host and from the packed reports here.

First attempts, of 1,026:

| tag | Python passed | Python failed: error / wrong output | Aether passed | Aether failed: coded / return code / wrong output |
|---|---:|---|---:|---|
| `base` | 964 | 8 / 54 | | |
| `v3` | 941 | 14 / 71 | 884 | 44 / 8 / 90 |
| `r16` | 928 | 19 / 79 | 856 | 49 / 9 / 112 |
| `e16` | 968 | 9 / 49 | | |
| `v3_late` | 944 | 16 / 66 | | |

**The reading.**
- Python, r16 minus v3: -1.27 points [-2.92, +0.39] (gained 32, lost 45): **no Python recovery shown**. A recovery
  above 0.39 points is ruled out. Against the base-minus-v3 gap of +2.24 points [+0.49, +4.00], the share recovered is
  -57% [-350%, +13%].
- Aether, r16 minus v3: -2.73 points [-4.97, -0.58] (gained 52, lost 80): **costs Aether**.
- So **no change: v3 stays as it is.** r16 is not a candidate, and nothing goes to the scoring Mac.

**Reported, not deciding.**
- Where the Python cost sits: e16 minus base is +0.39 points [-0.97, +1.75] (gained 29, lost 25), so v3's changes to
  layers 0 to 15 on their own cost no Python that this measures. r16 minus base is -3.51 points [-5.36, -1.75]: v3's
  later layers without its early ones are further from the base in Python than v3 is.
- The late-only LoRA run: v3_late minus v3 is +0.29 points [-1.36, +1.95] (gained 40, lost 37), minus base -1.95
  points [-3.61, -0.29]. Training only layers 20 to 47 leaves about the same Python cost as the all-layer recipe.
- Aether written into Python: none of the 385 failed first Python programs (base 62, v3 85, r16 98, e16 58, v3_late
  82) carries any of the five markers.
- v3's Aether here against the same weights in gemma4-12b-late's training-host session: the same first program on 819
  of 1,026 tasks and the same pass or fail on 1,004; 884 passed here, 872 there. Between two sessions on one setup the
  same weights changed pass or fail on 22 tasks; r16 and v3 differ on 132.

**What this answers and what it does not.** In this setting (fv3's tasks, bf16 through vLLM, no guide, first attempts),
v3's Python cost against the base is small, 2.24 points. It does not come from v3's changes to layers 0 to 15, removing
those changes makes both languages worse, and no failed Python program here carries Aether. The card's gap, 109 against
68 of 126 at int8 with Aether in many failed programs, is not reproduced, so this session does not locate that larger
damage. The card's numbers differ from these in their tasks and in the int8 Ollama form. On the card, too, v3 is nearly
level with the base on the algorithms suite (18 against 19 of 19) and loses most on the TOON, core, surface and
specification suites.

The r16 and e16 exports (24 GB each) are kept on the training host until the owner decides what to do with them.

## Amendment (2026-12-09): four defective tasks left out

Four of fv3's 1,026 tasks have a frozen expected output that contradicts the task's own wording, and every prompt showed both (`../fv3-20261105/known_defects.json`). No answer to them can be scored fairly, so `compare.py` now leaves them out of every count. `--with-defects` counts them and prints the figures recorded above, which stay as they were written. `../fv3-20261105/known_defects_effect.md` has every study's figures side by side.

**The verdict is unchanged: no Python recovery shown, a cost in Aether, v3 stays as it is.** Without the four tasks `compare.py` prints:

```text
note: left out 4 tasks with a defective expected output (known_defects.json); --with-defects counts them

first attempt, 1022 tasks
  Python: passed, failed: error / wrong output
    base       962  8 / 52
    v3         939  14 / 69
    r16        926  19 / 77
    e16        965  8 / 49
    v3_late    942  16 / 64
  Aether: passed, failed: coded / return code / wrong output
    v3         882  42 / 8 / 90
    r16        854  48 / 9 / 111

THE READING
  Python, r16 minus v3: -1.27 points [-2.94, +0.39], gained 32, lost 45  -> no Python recovery shown
    the gap it is read against, base minus v3: +2.25 points [+0.49, +4.01]
    share of that gap recovered: -57% [-367%, 14%]
  Aether, r16 minus v3: -2.74 points [-4.89, -0.59], gained 52, lost 80  -> costs Aether
  -> no change: v3 stays as it is
```
