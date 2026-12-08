#!/usr/bin/env python3
"""1.1 against the 1.2 candidate of 2026-12-08 (D124), paired by model, guide, suite, repeat and task.

    python3 bench/results/ver_ab_20261208/analyze_ver_ab.py [DIR]

FA is the first try, FX after the repair rounds. Only units that both arms
finished are paired. The intervals are 95% bootstrap intervals over tasks."""
import collections
import glob
import gzip
import json
import os
import random
import re

import sys

HERE = sys.argv[1] if len(sys.argv) > 1 else os.path.dirname(os.path.abspath(__file__))
PAT = re.compile(r"((?:or|local)-[^_]+)__(tasks_\w+?)__r(\d)__(old|new)\.json(?:\.gz)?$")
rows = collections.defaultdict(dict)
harness = [0, 0]
for f in sorted(glob.glob(os.path.join(HERE, "*.json*"))):
    m = PAT.search(os.path.basename(f))
    if not m:
        continue
    model, suite, rep, arm = m.group(1), m.group(2), int(m.group(3)), m.group(4)
    with (gzip.open if f.endswith(".gz") else open)(f, "rt", encoding="utf-8") as fh:
        d = json.load(fh)
    for v in d["destinations"][0]["variants"]:
        harness[0] += v["summary"]["first_attempt_exact"]
        harness[1] += v["summary"]["final_exact"]
        for c in v["results"]:
            good = [bool((x.get("run") or {}).get("exact_stdout_match")) and
                    x["run"].get("returncode") == x["run"].get("expected_returncode", 0)
                    for x in c.get("attempts") or []]
            rows[(model, v["doc_name"], suite, rep, c["task_id"])][arm] = (
                bool(good and good[0]), bool(good and good[-1]))
pairs = {k: v for k, v in rows.items() if len(v) == 2}
print("check: the harness counts FA %d FX %d, this script FA %d FX %d" % (
    harness[0], harness[1], sum(v[a][0] for v in rows.values() for a in v),
    sum(v[a][1] for v in rows.values() for a in v)))
rnd = random.Random(1)


def report(name, sel):
    keys = [k for k in pairs if sel(k)]
    if not keys:
        return
    n = len(keys)
    out = []
    for idx, label in ((0, "FA"), (1, "FX")):
        o = sum(pairs[k]["old"][idx] for k in keys)
        w = sum(pairs[k]["new"][idx] for k in keys)
        by = collections.defaultdict(list)
        for k in keys:
            by[(k[2], k[4])].append(pairs[k]["new"][idx] - pairs[k]["old"][idx])
        groups = list(by.values())
        bs = []
        for _ in range(2000):
            s = [x for g in (groups[rnd.randrange(len(groups))] for _ in groups) for x in g]
            bs.append(100.0 * sum(s) / len(s))
        bs.sort()
        out.append("%s %d -> %d (%.1f%% -> %.1f%%, %+.2f [%+.2f, %+.2f])" % (
            label, o, w, 100 * o / n, 100 * w / n, 100 * (w - o) / n, bs[50], bs[1949]))
    print("%-38s n=%-5d %s   %s" % (name, n, out[0], out[1]))


for m in sorted({k[0] for k in pairs}):
    report(m, lambda k: k[0] == m)
    for doc in sorted({k[1] for k in pairs}):
        report("  %s" % doc, lambda k: k[0] == m and k[1] == doc)
print("pairs %d, unpaired task rows %d" % (len(pairs), len(rows) - len(pairs)))
report("all models", lambda k: True)
for doc in sorted({k[1] for k in pairs}):
    report("  %s" % doc, lambda k: k[1] == doc)
for suite in sorted({k[2] for k in pairs}):
    report("  %s" % suite, lambda k: k[2] == suite)
print("tasks whose first try moved most, new minus old, over models, guides and repeats:")
diff = collections.Counter()
for k, v in pairs.items():
    diff[(k[2], k[4])] += v["new"][0] - v["old"][0]
for (suite, task), x in sorted(diff.items(), key=lambda p: p[1])[:8] + sorted(diff.items(), key=lambda p: -p[1])[:8]:
    print("  %+d %s %s" % (x, suite, task))
