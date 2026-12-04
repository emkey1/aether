#!/usr/bin/env python3
"""Re-run every Aether program of the training data on one or more builds.

Covers the built datasets (training/datasets/*/ and the older training/out_cs_aug*/
exports), the corpus candidates (the union of the four manifests), the seed
instruction and repair pairs, and the distilled Aether pairs. Python solutions
are not run.

Each program is run as the dataset builder runs it
(aether_specialization_build_dataset.run_aether: `sample.aether` in a fresh
directory with its support files) and classed per build:

  program  ok | ok_warns | stdout_differs | fails | timeout
           (against the stored or expected stdout and exit; ok_warns: right, but with a warning)
  compile  ok | ok_warns | fails                    (module candidates with no expected stdout: --no-run)
  broken   diag_same | diag_text_changed | diag_code_changed | broken_now_runs
           (the broken half of a repair pair against the diagnostic its prompt shows;
            a dataset record must match exactly, a seed pair's pinned line must appear)

The first --bin is the reference: the report lists every item whose class on a
later build differs from it, so `--bin 1.0=... --bin main=...` answers "does
anything that worked on 1.0 behave differently now?".

usage: recheck_training_data.py --bin NAME=PATH [--bin ...] [--repo DIR] [--out FILE] [--jobs N]
"""
import argparse
import collections
import concurrent.futures as cf
import glob
import hashlib
import json
import pathlib
import re
import sys

CODE_RE = re.compile(r"\[([A-Z]+-\d{3})\]")
WARN_RE = re.compile(r": warning: ")
DEFAULT_REPO = pathlib.Path(__file__).resolve().parents[1]


def first_code(text):
    m = CODE_RE.search(text or "")
    return m.group(1) if m else None


class Plan:
    def __init__(self, bd, fixtures):
        self.bd = bd
        self.fixtures = fixtures
        self.jobs = {}
        self.items = []  # (pool, id, role, key, expect)

    def add(self, pool, rid, role, source, files, expect, extra=(), infer=True):
        if not files and infer:
            files = self.bd.infer_support_files(source, self.fixtures)
        h = hashlib.sha256(source.encode())
        h.update(json.dumps(files or {}, sort_keys=True).encode())
        h.update(" ".join(extra).encode())
        k = h.hexdigest()
        self.jobs[k] = (source, files or {}, tuple(extra))
        self.items.append((pool, rid, role, k, expect))


def plan_datasets(plan, tr):
    dirs = sorted(p for p in (tr / "datasets").iterdir() if p.is_dir())
    dirs += sorted(pathlib.Path(p) for p in glob.glob(str(tr / "out_cs_aug*")))
    for d in dirs:
        for kind in ("instruction", "repair"):
            path = d / f"aether_{kind}_sft.jsonl"
            if not path.exists():
                continue
            pool = f"{d.parent.name}/{d.name}:{kind}"
            for line in path.open(encoding="utf-8"):
                rec = json.loads(line)
                ver = rec.get("verification") or {}
                if rec.get("language") == "python" or ver.get("skipped"):
                    continue
                files = rec.get("files") or {}
                stored_rc = ver.get("returncode", 0)
                stored_out = ver.get("stdout", rec.get("expected_stdout"))
                plan.add(pool, rec["id"], "program", rec["messages"][-1]["content"], files,
                         {"returncode": stored_rc, "stdout": stored_out}, infer=False)
                if kind == "repair":
                    user = rec["messages"][0]["content"]
                    marker = "Broken source:\n"
                    if marker in user:
                        plan.add(pool, rec["id"], "broken", user.split(marker, 1)[1], files,
                                 {"diagnostic": rec.get("diagnostic") or "", "exact": True}, infer=False)


def plan_sources(plan, tr, repo):
    for p in json.loads((tr / "seed_instruction_pairs.json").read_text())["pairs"]:
        plan.add("seed_instruction", p["id"], "program", p["solution"], p.get("files"),
                 {"returncode": 0, "stdout": p.get("expected_stdout")})
    for f in sorted(tr.glob("seed_repair_pairs*.json")):
        pool = "seed_repair" + f.name[len("seed_repair_pairs"):-len(".json")]
        for p in json.loads(f.read_text())["pairs"]:
            plan.add(pool, p["id"], "program", p["fixed_source"], p.get("files"),
                     {"returncode": 0, "stdout": p.get("expected_stdout")})
            plan.add(pool, p["id"], "broken", p["broken_source"], p.get("files"),
                     {"diagnostic": p.get("diagnostic") or "", "exact": False})
    for f in sorted(tr.glob("distilled/*.json")):
        if f.stem.endswith("_python"):
            continue
        for p in json.loads(f.read_text())["pairs"]:
            if p.get("language") == "python":
                continue
            plan.add("distilled/" + f.stem, p["id"], "program", p["solution"], p.get("files"),
                     {"returncode": 0, "stdout": p.get("expected_stdout")})
    seen = set()
    for mf in ("corpus_candidates_manifest.json", "corpus_candidates_manifest_1x.json",
               "corpus_candidates_manifest_2x.json", "corpus_candidates_manifest_3x.json"):
        for it in json.loads((tr / mf).read_text())["items"]:
            rp = it["repo_path"]
            if rp in seen:
                continue
            seen.add(rp)
            path = repo / rp
            if not path.exists():
                path = tr / "corpus_candidates_archive_old" / pathlib.Path(rp).name
            if not path.exists():
                plan.items.append(("corpus", rp, "missing", None, {}))
                continue
            meta = it.get("metadata") or {}
            pool = "corpus:env" if meta.get("environment_dependent") else "corpus"
            src = path.read_text(encoding="utf-8")
            if "stdout" in it:
                plan.add(pool, rp, "program", src, None, {"returncode": 0, "stdout": it["stdout"]})
            else:
                plan.add(pool, rp, "compile", src, None, {}, extra=("--no-run",))


def classify(role, expect, run):
    if role == "missing":
        return "missing"
    if role == "compile":
        return ("ok_warns" if WARN_RE.search(run["stderr"]) else "ok") if run["returncode"] == 0 else "fails"
    if role == "program":
        if run["returncode"] == expect["returncode"] and run["stdout"] == expect["stdout"]:
            return "ok_warns" if WARN_RE.search(run["stderr"]) else "ok"
        if run["returncode"] == 124:
            return "timeout"
        if run["returncode"] != 0:
            return "fails"
        return "stdout_differs"
    old = expect["diagnostic"].strip()
    new = run["stderr"]
    if run["returncode"] == 0:
        return "broken_now_runs"
    if (new.strip() == old) if expect["exact"] else (old and old in new):
        return "diag_same"
    if first_code(new) == first_code(old):
        return "diag_text_changed"
    return "diag_code_changed"


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--repo", default=str(DEFAULT_REPO))
    ap.add_argument("--bin", action="append", required=True, help="NAME=PATH; the first is the reference")
    ap.add_argument("--out", help="write the per-item JSON report here")
    ap.add_argument("--jobs", type=int, default=4)
    ap.add_argument("--only", choices=("datasets", "sources"), help="check one half only")
    args = ap.parse_args()
    repo = pathlib.Path(args.repo).expanduser().resolve()
    sys.path.insert(0, str(repo / "tools"))
    import aether_specialization_build_dataset as bd  # noqa: E402

    tr = repo / "training"
    bins = []
    for spec in args.bin:
        name, path = spec.split("=", 1)
        bins.append((name, pathlib.Path(path).expanduser().resolve()))
    plan = Plan(bd, tr / "fixtures")
    if args.only != "sources":
        plan_datasets(plan, tr)
    if args.only != "datasets":
        plan_sources(plan, tr, repo)
    print(f"{len(plan.items)} checks, {len(plan.jobs)} distinct programs, {len(bins)} builds", flush=True)

    def run_one(item):
        (bname, bpath), k = item
        source, files, extra = plan.jobs[k]
        return (bname, k), bd.run_aether(aether_bin=bpath, source=source, files=files, extra_args=extra)

    results = {}
    work = [(b, k) for b in bins for k in plan.jobs]
    with cf.ThreadPoolExecutor(max_workers=args.jobs) as ex:
        for n, (rk, run) in enumerate(ex.map(run_one, work), 1):
            results[rk] = run
            if n % 1000 == 0:
                print(f"  {n}/{len(work)} runs", flush=True)

    ref = bins[0][0]
    summary = collections.defaultdict(collections.Counter)
    moved = collections.defaultdict(collections.Counter)
    report = []
    for pool, rid, role, k, expect in plan.items:
        cls = {b: classify(role, expect, results.get((b, k))) for b, _ in bins}
        for b, _ in bins:
            summary[(pool, role, b)][cls[b]] += 1
        for b, _ in bins[1:]:
            if cls[b] != cls[ref]:
                moved[(pool, role, b)][f"{cls[ref]}->{cls[b]}"] += 1
        if any(c not in ("ok", "diag_same") for c in cls.values()):
            entry = {"pool": pool, "id": rid, "role": role, "classes": cls,
                     "expect": {a: (v[:600] if isinstance(v, str) else v) for a, v in expect.items()}}
            for b, _ in bins:
                run = results.get((b, k)) if k else None
                if run:
                    entry[b] = {"returncode": run["returncode"], "stdout": run["stdout"][:600],
                                "stderr": run["stderr"][:900]}
            report.append(entry)

    for (pool, role, b), c in sorted(summary.items()):
        print(f"{pool:44} {role:8} {b:6} " + "  ".join(f"{x}={y}" for x, y in sorted(c.items())))
    print(f"changed against {ref}:" + ("" if moved else " none"))
    for (pool, role, b), c in sorted(moved.items()):
        print(f"{pool:44} {role:8} {b:6} " + "  ".join(f"{x}={y}" for x, y in sorted(c.items())))
    if args.out:
        pathlib.Path(args.out).write_text(json.dumps({
            "builds": {n: str(p) for n, p in bins},
            "summary": [{"pool": p, "role": r, "build": b, "counts": dict(c)}
                        for (p, r, b), c in sorted(summary.items())],
            "changed": [{"pool": p, "role": r, "build": b, "counts": dict(c)}
                        for (p, r, b), c in sorted(moved.items())],
            "items": report,
        }, indent=1) + "\n")


if __name__ == "__main__":
    main()
