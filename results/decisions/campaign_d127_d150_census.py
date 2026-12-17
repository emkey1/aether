#!/usr/bin/env python3
"""Census of D127 to D150 (the test campaign's decisions of 2026-12-17).

    python3 results/decisions/campaign_d127_d150_census.py --old OLD --new NEW \
        [--workers 3] [--json out.json] [--root .]

Every distinct program in the archived reports (bench/results, packed or
plain), tests/replay, examples and the training datasets' final answers is
compiled (`--no-run`) by the binary before the rows (OLD) and after (NEW).

  Stage 1, compile. A program OLD compiled and NEW refuses is a freeze break of
  one of the error rows (D127 to D138, D149); its row is named from NEW's
  message. A program OLD refused and NEW compiles is listed too.
  Stage 2, run. A program both compile that holds a form an output row
  changes (D140 to D147) is run by both, with empty stdin, in its own empty
  directory; a different exit status or stdout is listed with both outputs.
  A program that reads stdin, files or the network ran with none: the replay
  (tools/replay_bench.py) is the graded check, this one only finds the forms.

For each program the report says whether it scored an exact stdout match
when it was written (archived attempts only).
"""
import argparse, collections, concurrent.futures as cf, glob, gzip, hashlib, json, os, re
import shutil, subprocess, sys, tempfile

ROWS = [  # (row, pattern in NEW's stderr)
    ("D127", re.compile(r"`0x` has no hex digits")),
    ("D128", re.compile(r"\[FLOW-002\].*(Void|takes no value)")),
    ("D129", re.compile(r"`[-+*/%]=` puts an? \w+ value into")),
    ("D130", re.compile(r"an index is an Int, but this value is Bool")),
    ("D131", re.compile(r"compares an? \w+ with|records have no order")),
    ("D132", re.compile(r"appears twice in this map literal, written two ways")),
    ("D133", re.compile(r"goes past the Int range")),
    ("D134", re.compile(r"loop variable .* differ only in case|reuses the name of")),
    ("D135", re.compile(r"`not`")),
    ("D136", re.compile(r"is written by the body of this par loop")),
    ("D137", re.compile(r"\[BUILT-002\].*takes \d+ arguments?, but")),
    ("D138", re.compile(r"\[TOON-001\]")),
    ("D149", re.compile(r"\[TYPE-001\] (Too many|Not enough) arguments for '")),
]
FORMS = {  # output rows: a cheap filter; both binaries decide
    "D140 const /": re.compile(r"^[ \t]*const\b[^\n;]*[^/\n]/(?!/)[^\n;]*;", re.M),
    "D141 map element to a call": re.compile(r"\w\s*\(\s*[\w.]+\[[^\[\]\n]+\]\s*[,)]"),
    "D142 mkdir": re.compile(r"\bmkdir\s*\("),
    "D143 stdin": re.compile(r"\bread_(line|all_stdin)\s*\("),
    "D144 -0.0": re.compile(r"-\s*0\.0\b"),
    "D145 min/max/clamp": re.compile(r"\b(min|max|clamp)\s*\("),
    "D146 TOON path": re.compile(r'toon_\w+\([^)\n]*"(\.[^"\n]*|[^"\n]*\.\.[^"\n]*|[^"\n]*\.)"'),
    "D147 map literal": None,  # 128 or more `:` in the program
}
TAG = re.compile(r"\[([A-Z]+-\d+)\]")


def sources(root):
    """(sha1, source, origin, scored-exact or None), once per distinct program."""
    seen = {}

    def add(src, origin, ok):
        h = hashlib.sha1(src.encode()).hexdigest()
        if h not in seen:
            seen[h] = [src, origin, ok]
        elif ok and not seen[h][2]:
            seen[h][2] = ok

    def walk(o, origin):
        if isinstance(o, dict):
            s = o.get("source_code")
            if isinstance(s, str) and s.strip():
                add(s, origin, bool((o.get("run") or {}).get("exact_stdout_match")))
            for v in o.values():
                walk(v, origin)
        elif isinstance(o, list):
            for v in o:
                walk(v, origin)

    for f in sorted(glob.glob(os.path.join(root, "bench/results/**/*.json*"), recursive=True)):
        if not (f.endswith(".json") or f.endswith(".json.gz")):
            continue
        try:
            with (gzip.open(f, "rt", encoding="utf-8") if f.endswith(".gz") else open(f, encoding="utf-8")) as fh:
                walk(json.load(fh), os.path.relpath(f, root))
        except Exception:
            continue
    for f in sorted(glob.glob(os.path.join(root, "tests/replay/**/*.aether"), recursive=True)):
        add(open(f, encoding="utf-8", errors="replace").read(), os.path.relpath(f, root), None)
    for f in sorted(glob.glob(os.path.join(root, "examples/**/*"), recursive=True)):
        if os.path.isfile(f) and not f.endswith((".md", ".json")):
            s = open(f, encoding="utf-8", errors="replace").read()
            if "fn main" in s:
                add(s, os.path.relpath(f, root), None)
    for f in sorted(glob.glob(os.path.join(root, "training/datasets/**/*.jsonl"), recursive=True)):
        for line in open(f, encoding="utf-8", errors="replace"):
            try:
                d = json.loads(line)
            except Exception:
                continue
            msgs = d.get("messages") or []
            if msgs and msgs[-1].get("role") == "assistant":
                s = msgs[-1].get("content") or ""
                m = re.search(r"```aether\n(.*?)```", s, re.S)
                if m:
                    s = m.group(1)
                if "fn main" in s:
                    add(s, os.path.relpath(f, root), None)
    return [(h, v[0], v[1], v[2]) for h, v in seen.items()]


def run(cmd, cwd, stdin=b"", timeout=20):
    try:
        p = subprocess.run(cmd, cwd=cwd, input=stdin, capture_output=True, timeout=timeout)
        return p.returncode, p.stdout.decode("utf-8", "replace"), p.stderr.decode("utf-8", "replace")
    except subprocess.TimeoutExpired:
        return "timeout", "", ""


def one(args, item):
    h, src, origin, ok = item
    d = tempfile.mkdtemp(prefix="c_")
    try:
        with open(os.path.join(d, "p.aether"), "w", encoding="utf-8") as fh:
            fh.write(src)
        res = {"sha1": h, "origin": origin, "scored_exact": ok}
        for tag, b in (("old", args.old), ("new", args.new)):
            rc, _, err = run([b, "--no-cache", "--no-run", "p.aether"], d)
            res[tag + "_compile"] = rc
            res[tag + "_codes"] = sorted(set(TAG.findall(err)))
            if tag == "new":
                res["new_err"] = err[:1500]
        forms = [k for k, p in FORMS.items() if (p.search(src) if p else src.count(":") >= 128)]
        res["forms"] = forms
        if forms and res["old_compile"] == 0 and res["new_compile"] == 0:
            for tag, b in (("old", args.old), ("new", args.new)):
                for f in os.listdir(d):
                    if f != "p.aether":
                        p = os.path.join(d, f)
                        shutil.rmtree(p) if os.path.isdir(p) else os.remove(p)
                rc, out, _ = run([b, "--no-cache", "p.aether"], d, timeout=10)
                res[tag + "_rc"], res[tag + "_out"] = rc, out[:4000]
        return res
    finally:
        shutil.rmtree(d, ignore_errors=True)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--old", required=True)
    ap.add_argument("--new", required=True)
    ap.add_argument("--root", default=".")
    ap.add_argument("--workers", type=int, default=3)
    ap.add_argument("--json")
    ap.add_argument("--limit", type=int, default=0)
    args = ap.parse_args()
    args.old, args.new = os.path.abspath(args.old), os.path.abspath(args.new)
    items = sources(args.root)
    if args.limit:
        items = items[: args.limit]
    print(f"{len(items)} distinct programs", file=sys.stderr)
    out = []
    with cf.ThreadPoolExecutor(args.workers) as ex:
        for i, r in enumerate(ex.map(lambda it: one(args, it), items), 1):
            out.append(r)
            if i % 1000 == 0:
                print(f"  {i}", file=sys.stderr)
    breaks = collections.defaultdict(list)
    fixed, changed, unclassified = [], collections.defaultdict(list), []
    for r in out:
        if r["old_compile"] == 0 and r["new_compile"] not in (0,):
            rows = [row for row, p in ROWS if p.search(r["new_err"])] or ["unclassified"]
            for row in rows:
                breaks[row].append(r)
        elif r["old_compile"] != 0 and r["new_compile"] == 0:
            fixed.append(r)
        if "old_rc" in r and (r["old_rc"], r["old_out"]) != (r["new_rc"], r["new_out"]):
            for f in r["forms"]:
                changed[f].append(r)
    print(f"\n{len(out)} distinct programs; old compiles {sum(r['old_compile'] == 0 for r in out)}, "
          f"new compiles {sum(r['new_compile'] == 0 for r in out)}")
    print("\nCompiled before, refused now (freeze breaks), by row:")
    for row in [r for r, _ in ROWS] + ["unclassified"]:
        rs = breaks.get(row, [])
        print(f"  {row}: {len(rs)} programs, {sum(1 for r in rs if r['scored_exact'])} of them scored exact")
        for r in rs[:6]:
            first = next((ln for ln in r["new_err"].splitlines() if "[" in ln), "")
            print(f"      {r['origin']} {r['sha1'][:10]}: {first[:170]}")
    print(f"\nRefused before, compile now: {len(fixed)}")
    for r in fixed[:10]:
        print(f"      {r['origin']} {r['sha1'][:10]} old codes {r['old_codes']}")
    print("\nOutput rows: programs holding the form, and those whose run changed:")
    for f in FORMS:
        held = [r for r in out if f in r["forms"]]
        ran = [r for r in held if "old_rc" in r]
        print(f"  {f}: {len(held)} hold it, {len(ran)} ran under both, {len(changed.get(f, []))} changed")
        for r in changed.get(f, [])[:8]:
            o = (r["old_out"].strip().splitlines() or [""])[-1][:70]
            n = (r["new_out"].strip().splitlines() or [""])[-1][:70]
            print(f"      {r['origin']} {r['sha1'][:10]} rc {r['old_rc']}->{r['new_rc']}: {o!r} -> {n!r}")
    if args.json:
        with open(args.json, "w", encoding="utf-8") as fh:
            json.dump({"programs": len(out),
                       "breaks": {k: [{x: r[x] for x in ("sha1", "origin", "scored_exact", "new_codes")}
                                      for r in v] for k, v in breaks.items()},
                       "fixed": [{x: r[x] for x in ("sha1", "origin", "old_codes")} for r in fixed],
                       "changed": {k: [{x: r.get(x) for x in ("sha1", "origin", "scored_exact", "old_rc",
                                                             "new_rc", "old_out", "new_out")} for r in v]
                                   for k, v in changed.items()}}, fh, indent=1)


if __name__ == "__main__":
    main()
