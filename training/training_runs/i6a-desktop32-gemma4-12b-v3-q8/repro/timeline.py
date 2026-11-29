#!/usr/bin/env python3
"""The runner's memory over a run, from its 5-second samples: for the I6a desktop run and its repro.

    python3 training/training_runs/i6a-desktop32-gemma4-12b-v3-q8/repro/timeline.py OUT_DIR [--every SECONDS]

OUT_DIR is `../out` (the desktop run: sampler.sh's columns, where `ollama ps` SIZE is the only measure of the runner's
whole footprint) or `out` here (the repro: sampler2.sh's columns, with footprint(1)'s figure in bytes, Metal buffers
included). Prints a timeline every --every seconds (default 600), each suite's start, peak, low and end, and every drop
of 5 GiB or more within 30 seconds. `ollama ps` SIZE is in GB (10^9 bytes); footprint is shown in GiB.
"""
import csv
import gzip
import io
import json
import pathlib
import re
import sys

G = 2 ** 30


def text(path):
    for p in (path, path.with_name(path.name + ".gz")):
        if p.exists():
            raw = p.read_bytes()
            return (gzip.decompress(raw) if p.suffix == ".gz" else raw).decode(errors="replace")
    raise SystemExit(f"missing {path}")


def main():
    args = sys.argv[1:]
    every = 600
    if "--every" in args:
        i = args.index("--every"); every = int(args[i + 1]); del args[i:i + 2]
    out = pathlib.Path(args[0])
    events = {}
    for row in csv.reader(io.StringIO(text(out / "events.csv"))):
        if len(row) >= 3:
            events[row[2]] = int(row[1])
    rows = list(csv.DictReader(io.StringIO(text(out / "samples.csv"))))
    has_fp = "runner_footprint_b" in rows[0]

    def size(r):  # GiB: footprint(1) where sampled, else `ollama ps` SIZE
        if has_fp:
            return int(r["runner_footprint_b"] or 0) / G
        m = re.search(r"(\d+) GB", r["ollama_ps"] or "")
        return int(m.group(1)) * 1e9 / G if m else 0.0

    def pass_of(t):
        for p in ("r0", "r1", "r2"):
            if events.get(p + "_start", 1 << 40) <= t < events.get(p + "_end", 1 << 40):
                return p
        return "-"

    suites = suite_starts(out)
    samples = [(int(r["epoch"]), r) for r in rows]

    measure = "footprint GiB" if has_fp else "ps SIZE GiB"
    print(f"events: {events}")
    print()
    print(f"utc       pass  {measure:>13}  rss GiB  swap MiB  pressure")
    last = 0
    for t, r in samples:
        if t - last >= every or (t, r) == samples[-1]:
            last = t
            print(f'{r["utc"][11:19]}  {pass_of(t):4}  {size(r):13.1f}  {int(r["runner_rss_kib"] or 0) / 2 ** 20:7.1f}  '
                  f'{float(r["swap_used_mib"] or 0):8.0f}  {r["pressure"]}')
    if suites:
        print()
        print("suite                start   peak    low    end  (minutes)")
        bounds = suites + [(samples[-1][0] + 1, "end")]
        for (st, name), (en, _) in zip(bounds, bounds[1:]):
            v = [size(r) for t, r in samples if st <= t < en and size(r) > 0]
            if v:
                print(f"{name:18} {v[0]:6.1f} {max(v):6.1f} {min(v):6.1f} {v[-1]:6.1f}  ({(en - st) / 60:.0f})")
    print()
    print("drops of 5 GiB or more within 30 s (loaded samples only):")
    prev = None
    for i, (t, r) in enumerate(samples):
        j = i + 1
        while j < len(samples) and samples[j][0] - t <= 30:
            j += 1
        a, b = size(r), size(samples[j - 1][1])
        if j < len(samples) and a > 0 and b > 0 and a - b >= 5 and (prev is None or t - prev > 120):
            print(f'{r["utc"][11:19]}  {a:5.1f} -> {b:5.1f}  {pass_of(t)}')
            prev = t
        elif a > 0 and b > 0 and a - b >= 5:
            prev = t
    for p in ("r0", "r1", "r2"):
        v = [size(r) for t, r in samples if pass_of(t) == p and size(r) > 0]
        if v:
            print(f"{p}: first {v[0]:.1f}, min {min(v):.1f}, max {max(v):.1f}, last {v[-1]:.1f} ({measure})")


def suite_starts(out):
    """(epoch, "rN suite") from each report's created_at_unix; the drivers' logs are not committed (they name
    held-out tasks)."""
    starts = []
    for p in ("r0", "r1", "r2"):
        for f in sorted((out / p).glob("tuned__*.json.gz")) if (out / p).exists() else []:
            rep = json.loads(gzip.decompress(f.read_bytes()))
            starts.append((int(rep["created_at_unix"]), f"{p} {f.name[len('tuned__'):-len('.json.gz')]}"))
    return sorted(starts)


if __name__ == "__main__":
    main()
