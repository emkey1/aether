#!/usr/bin/env python3
"""First-attempt failure histogram over stored benchmark results (the D12 gate,
W8-10).

For every result row in the given results JSON files, take its first attempt
(the initial generation, before any repair round) and classify it:

  pass          rc 0 and stdout equal to the task's expected stdout
  silent-wrong  rc 0, wrong stdout
  coded         rejected or failed with a [CODE] diagnostic (histogram key: the
                first code printed)
  uncoded       nonzero rc with no code (runtime errors, crashes, timeouts)
  no-source     the generation produced no program

Two readings:
  stored        the rc/stdout/stderr the benchmark recorded (the binary of the
                day)
  --recompile   recompile and run each first-attempt source with --aether-bin
                (optionally under --experiment, an AETHER_EXPERIMENT value), in
                a directory holding the task's `files`, and compare with the
                task's expected stdout, read from the tasks file the results
                name (resolved against --bench-root, default this repo; an
                umbrella-era Tests/aether_doc_bench/ path maps onto bench/)

The D12 gate is FX-001's share of first-attempt failures: run the fx A/B only if
it is at least 5%. Q12(b) (D97) reads instead the share of first attempts
carrying FX-001 anywhere in their diagnostics, not only as the first code:
`--carrying CODE` (default FX-001, repeatable) prints that count (L2).

Held-out suites (SEALED_MANIFESTS in aether_specialization_corpus_policy.py),
and any report that names no tasks file, give pass and fail totals per suite
and nothing else: none of their attempts reaches the class, code, destination
or carrying tables or the `--json` rows. The tool prints no program text, so
every reading is the aggregate-only mode Q5 allows for packed held-out and
fine-tune reports. Packed reports (`.json.gz`) are read like plain ones.

    tools/aether_first_attempt_histogram.py 'bench/results/**/*.json*'
    tools/aether_first_attempt_histogram.py \\
        --recompile --aether-bin build/aether 'bench/results/**/*.json*'
"""
import argparse
import collections
import glob
import gzip
import json
import os
import re
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from aether_specialization_corpus_policy import SEALED_MANIFESTS  # noqa: E402

CODE_RE = re.compile(r"\[([A-Z]+-\d{3})\]")
UNNAMED_SUITE = "(no tasks_file)"
REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# Where the benchmark lived in the PBuild umbrella until 2026-10-17; archived
# reports still name their tasks files there.
LEGACY_BENCH = "Tests/aether_doc_bench/"


def load_expected(bench_root, tasks_file, cache):
    if tasks_file in cache:
        return cache[tasks_file]
    exp = {}
    path = os.path.join(bench_root, tasks_file) if bench_root else tasks_file
    if not os.path.exists(path) and tasks_file.startswith(LEGACY_BENCH):
        path = os.path.join(bench_root or REPO, "bench", tasks_file[len(LEGACY_BENCH):])
    try:
        for t in json.load(open(path)).get("tasks", []):
            if "expected_stdout" in t:
                exp[t["id"]] = (t["expected_stdout"], t.get("files") or {})
    except (OSError, ValueError):
        pass
    cache[tasks_file] = exp
    return exp


def held_out_suite(tasks_file):
    """The suite name when a report's results may only be totalled, else None.

    A report that names no tasks file cannot be shown not to be held out, so it counts as one."""
    if not tasks_file:
        return UNNAMED_SUITE
    name = os.path.basename(str(tasks_file).replace("\\", "/"))
    return name if name in SEALED_MANIFESTS else None


def read_report(path):
    if path.endswith(".gz"):
        with gzip.open(path, "rt", encoding="utf-8") as f:
            return json.load(f)
    with open(path, encoding="utf-8") as f:
        return json.load(f)


def carried_codes(stderr, diagnostics):
    """Every code an attempt's diagnostics carry, at any position and severity."""
    codes = set(CODE_RE.findall(stderr or ""))
    for diag in diagnostics if isinstance(diagnostics, list) else []:
        if isinstance(diag, dict) and diag.get("code"):
            codes.add(str(diag["code"]))
    return sorted(codes)


def classify(rc, stdout, stderr, expected, source):
    if not source:
        return "no-source", None
    if rc == 0:
        if expected is None:
            return "unknown-expected", None
        return ("pass", None) if stdout == expected else ("silent-wrong", None)
    m = CODE_RE.search(stderr or "")
    if m:
        return "coded", m.group(1)
    return "uncoded", None


def run(binary, experiment, source, files, timeout=20):
    env = dict(os.environ)
    env.pop("AETHER_EXPERIMENT", None)
    if experiment:
        env["AETHER_EXPERIMENT"] = experiment
    with tempfile.TemporaryDirectory() as d:
        env["HOME"] = d
        for name, text in files.items():
            fp = os.path.join(d, name)
            os.makedirs(os.path.dirname(fp), exist_ok=True)
            with open(fp, "w") as f:
                f.write(text)
        p = os.path.join(d, "attempt.aether")
        with open(p, "w") as f:
            f.write(source)
        try:
            r = subprocess.run([binary, "--no-cache", p], cwd=d, env=env, capture_output=True,
                               text=True, timeout=timeout, stdin=subprocess.DEVNULL)
            return r.returncode, r.stdout, r.stderr
        except subprocess.TimeoutExpired:
            return 124, "", ""


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("results", nargs="+", help="results JSON globs")
    ap.add_argument("--bench-root", default=REPO,
                    help="directory the results' tasks_file paths are relative to (default: this repo)")
    ap.add_argument("--recompile", action="store_true")
    ap.add_argument("--aether-bin")
    ap.add_argument("--experiment", default="")
    ap.add_argument("--carrying", action="append", metavar="CODE",
                    help="count first attempts carrying CODE anywhere in their diagnostics (default FX-001)")
    ap.add_argument("--json", help="write per-attempt rows here (held-out suites leave none)")
    args = ap.parse_args()
    carrying = args.carrying or ["FX-001"]

    cache = {}
    rows = []
    held = collections.defaultdict(collections.Counter)
    for g in args.results:
        for rf in sorted(glob.glob(g, recursive=True)):
            try:
                d = read_report(rf)
            except (OSError, ValueError):
                continue
            if not isinstance(d, dict):
                continue
            suite = held_out_suite(d.get("tasks_file"))
            exp = load_expected(args.bench_root, d.get("tasks_file", ""), cache)
            for dest in d.get("destinations", []):
                for v in dest.get("variants", []):
                    for r in v.get("results", []):
                        attempts = r.get("attempts") or [r]
                        a = attempts[0]
                        source = a.get("source_code") or ""
                        run_rec = a.get("run") or {}
                        expected, files = exp.get(r.get("task_id"), (None, {}))
                        diagnostics = None
                        if args.recompile and source:
                            rc, out, err = run(args.aether_bin, args.experiment, source, files)
                        else:
                            try:
                                rc = int(run_rec.get("returncode", 1))
                            except (TypeError, ValueError):
                                rc = 1
                            out = run_rec.get("stdout") or ""
                            err = run_rec.get("stderr") or ""
                            diagnostics = run_rec.get("diagnostics")
                        cls, code = classify(rc, out, err, expected, source)
                        if suite:
                            totals = held[(suite, v.get("doc_name"))]
                            totals["attempts"] += 1
                            totals["pass" if cls == "pass" else "ungraded" if cls == "unknown-expected" else "fail"] += 1
                            continue
                        rows.append({"file": os.path.basename(rf), "task": r.get("task_id"),
                                     "destination": dest.get("destination_id"),
                                     "doc": v.get("doc_name"), "class": cls, "code": code,
                                     "carried": carried_codes(err, diagnostics)})
    if held:
        print("held-out and unnamed suites (pass and fail totals only, in no table below):")
        for (suite, doc), t in sorted(held.items(), key=lambda kv: (kv[0][0], str(kv[0][1]))):
            print("  %-28s %-10s attempts %4d  pass %4d  fail %4d  ungraded %4d"
                  % (suite, doc, t["attempts"], t["pass"], t["fail"], t["ungraded"]))
    classes = collections.Counter(r["class"] for r in rows)
    codes = collections.Counter(r["code"] for r in rows if r["class"] == "coded")
    graded = [r for r in rows if r["class"] != "unknown-expected"]
    failures = [r for r in graded if r["class"] != "pass"]
    fx = sum(1 for r in failures if r["code"] == "FX-001")
    print("first attempts: %d (graded %d)" % (len(rows), len(graded)))
    for k, n in classes.most_common():
        print("  %-16s %4d" % (k, n))
    print("first coded diagnostic of a failing first attempt:")
    for k, n in codes.most_common():
        print("  %-16s %4d" % (k, n))
    share = (100.0 * fx / len(failures)) if failures else 0.0
    print("FX-001 share of first-attempt failures: %d / %d = %.1f%%" % (fx, len(failures), share))
    sourced = [r for r in failures if r["class"] != "no-source"]
    share2 = (100.0 * fx / len(sourced)) if sourced else 0.0
    print("FX-001 share of failing first attempts that produced a program: %d / %d = %.1f%%"
          % (fx, len(sourced), share2))
    per_dest = collections.defaultdict(lambda: [0, 0])
    for r in failures:
        per_dest[r["destination"]][1] += 1
        if r["code"] == "FX-001":
            per_dest[r["destination"]][0] += 1
    print("by destination (FX-001 / failures):")
    for k, (a, b) in sorted(per_dest.items()):
        print("  %-40s %3d / %3d" % (k, a, b))
    for want in carrying:
        carriers = [r for r in rows if want in r["carried"]]
        failing = [r for r in carriers if r["class"] != "pass"]
        print("first attempts carrying %s anywhere: %d / %d = %.1f%%; of failing first attempts %d / %d = %.1f%%"
              % (want, len(carriers), len(rows), (100.0 * len(carriers) / len(rows)) if rows else 0.0,
                 len(failing), len(failures), (100.0 * len(failing) / len(failures)) if failures else 0.0))
        by_dest = collections.defaultdict(lambda: [0, 0])
        for r in rows:
            by_dest[r["destination"]][1] += 1
            if want in r["carried"]:
                by_dest[r["destination"]][0] += 1
        print("by destination (carrying %s / first attempts):" % want)
        for k, (a, b) in sorted(by_dest.items(), key=lambda kv: str(kv[0])):
            print("  %-40s %3d / %3d" % (k, a, b))
    if args.json:
        with open(args.json, "w") as f:
            json.dump(rows, f, indent=1)
    return 0


if __name__ == "__main__":
    sys.exit(main())
