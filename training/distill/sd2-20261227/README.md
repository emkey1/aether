# sd2-20261227: Dory2.0-4B at loops 4 teaches itself at loops 2 (2026-12-27)

**Why.** dory2-4b-v1 was trained at loops 2, yet scores higher the more loops it runs: 58/64, 75/89, 87/99 and 93/102
of 126 (first attempt / final) at loops 1, 2, 3 and 4, no guide. The owner asked for the deeper model to teach the
shallower one ("Go ahead with the loops 4 teaching loops 2 plan", 2026-12-27). `sd1-20261226` and `sd1b-20261227`
used the medium guide as the teacher; here the teacher is two more loops, with no guide.

**Tasks.** `tasks_failed.json` (the same as `tasks_frozen.json`): the 342 pool tasks dory2-4b-v1 fails at loops 2 with
no guide, from the filters of sd1 (111), sd1b (225) and sd1r (6). Left out: tasks with a known defective output and the
originals of three ambiguous tasks repaired in `../sd1r-20261227/`. `provenance.json` is sd1's.

**Run.** `run.sh` on a GPU host: dory2-4b-v1 merged (bf16, loops 4, vLLM fork), no guide, two repairs, temperature 0,
seed 42, 8,192 output tokens, 8 requests at a time. Grader aether 1.2 (`2026-12-08-11`).

## Results

**Solve** (`report__aether.json.gz`): 220 of 342 exact (156 on the first attempt, 64 after a repair). By source: sd1
62/111, sd1b 156/225, sd1r 2/6. The guide solved 47/111 and 109/236 of the sd1 and sd1b failures at loops 2 (sd1b's
236 include tasks left out here).

**Harvest.** 176 pairs (135 first-attempt, 41 after a repair). 44 exact programs are dropped for not using their task's
feature form (`sorted_by` 18, `int_map_join` 11, `toon_encode` 5, `slice_write` 3, others 1 or 2 each). All 176 pass
`aether_specialization_check_pairs.py`. 105 of the tasks also have a guide-taught pair in sd1 or sd1b; 71 do not.

**Not in `training/distilled/`.** Those 105 ids would clash with the sd1 and sd1b pairs there and stop every default
dataset build. A build that wants this batch names its manifests (`--instruction-manifest`), as v3h-20261227 does.
