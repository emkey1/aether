# sd1b-20261227: Dory2.0-4B teaches itself, the rest of the pool (2026-12-27)

**Why.** The owner asked to scale the `sd1-20261226` pilot ("Scale the pilot", 2026-12-27). That pilot took 600 of
the 1,756 tasks in its pool; this batch is the other 1,156, with the same pipeline.

**Tasks.** `tasks_frozen.json` is `sd1-20261226`'s pool rebuilt the same way (earlier batches' frozen tasks whose
prompts are not in `v3f-20261213`, de-duplicated by prompt, seed-42 order): the rebuilt first 600 match the pilot's
file exactly, and these are the 1,156 after them. By source: f3 850, fl12b 137, f2 85, f1 49, fl12 31, cv1b 4.
`provenance.json` is the pilot's.

**Runs.** `run.sh filter`, then `run.sh solve`, on the training host. Grader aether 1.2 (`2026-12-08-11`),
temperature 0, seed 42, 8,192 output tokens, dory2-4b-v1 merged (bf16, loops 2, vLLM fork), 8 requests at a time.

## Results

**Filter** (no guide, no repair; `report__filter.json.gz`): dory2-4b-v1 passes 913 of the 1,149 measured tasks (79%).
7 tasks with a known defective output are left out of both splits. The 236 failures: 148 wrong outputs, 76 coded
errors, 12 wrong exit codes.

**Solve** (the medium guide at 1.2, two repairs; `report__aether.json.gz`): 109 of the 236 exact (88 on the first
attempt, 21 after a repair).

**Harvest.** 87 pairs (71 first-attempt, 16 after a repair). 22 exact programs are dropped for not using their
task's feature form (`sorted_by` 11, `int_map_join` 8, `toon_keys` 2, `mstream_bytes` 1). All 87 pass
`aether_specialization_check_pairs.py`.

**Task defects.** 34 unsolved tasks print the same non-empty wrong output unguided and guided. All 34 were read:
in 26 the frozen output is right and the model is wrong. 8 are defects: 5 frozen outputs wrong for their own
statement, 1 statement without its data, 2 statements that contradict their output. They are listed in their
batches' `known_defects.json` (f3 6, cv1b 1, fl12b 1). 3 more have wording that allows another output. All 11 are
repaired in `../sd1r-20261227/`.

**Not approved** into `training/distilled/`: a dataset and a second Dory run wait for the owner.
