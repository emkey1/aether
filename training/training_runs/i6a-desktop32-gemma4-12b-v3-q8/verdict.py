#!/usr/bin/env python3
"""Judge an I6a run by results/decisions/q28_fit_test_2026-11-28.md and print the result as Markdown.

    python3 training/training_runs/i6a-desktop32-gemma4-12b-v3-q8/verdict.py OUT_DIR

OUT_DIR is the run's output directory on the desktop (samples.csv, events.csv, processes.txt, ollama-serve.log,
r0/ and r1/ reports, speed.txt). Every condition, threshold and window below is the fit test's; this script only
applies it. Held-out suites contribute pass and fail totals only.
"""
from __future__ import annotations

import csv
import gzip
import json
import pathlib
import re
import statistics
import sys

REPO = pathlib.Path(__file__).resolve().parents[3]
sys.path.insert(0, str(REPO / "tools"))
import aether_doc_bench as adb  # noqa: E402
from aether_specialization_corpus_policy import SEALED_MANIFESTS  # noqa: E402

GIB = 1024 ** 3
SWAP_ALLOWANCE_MIB = 1024.0
CONTEXT = "32768"
MAIN = ("v2_pos", "hard_v2", "hard_nontoon", "cs")
HELD = ("frontier", "frontier_algo", "frontier_spec", "sealed_toon")
# Operating-system paths; anything else above 0.5 GiB must be Ollama, the harness or the grader.
OS_PREFIXES = ("/System/", "/usr/libexec/", "/usr/sbin/", "/sbin/", "/usr/bin/", "/Library/Apple/")
ALLOWED = re.compile(r"ollama|python|aether", re.I)
LOAD_ERRORS = re.compile(r"out of memory|failed to load|runner (process )?(has )?terminated|signal: killed|"
                         r"insufficient memory|unable to allocate", re.I)


def read_report(path: pathlib.Path) -> dict | None:
    for p in (path, path.with_suffix(path.suffix + ".gz")):
        if p.exists():
            raw = p.read_bytes()
            return json.loads(gzip.decompress(raw) if p.suffix == ".gz" else raw)
    return None


def events(out: pathlib.Path) -> dict[str, int]:
    marks = {}
    for line in (out / "events.csv").read_text().splitlines():
        _, epoch, name = line.split(",", 2)
        marks[name] = int(epoch)
    return marks


def samples(out: pathlib.Path) -> list[dict]:
    rows = []
    with open(out / "samples.csv", newline="") as fh:
        for r in csv.DictReader(fh):
            try:
                r["epoch"] = int(r["epoch"])
                r["swap"] = float(r["swap_used_mib"])
                r["pressure"] = int(r["pressure"])
                r["rss"] = int(r["runner_rss_kib"] or 0) * 1024
                r["in_use"] = (int(r["active_pages"]) + int(r["wired_pages"]) + int(r["compressed_pages"])) * int(r["page_size"])
            except (KeyError, ValueError):
                continue
            rows.append(r)
    return rows


def void_processes(out: pathlib.Path) -> list[str]:
    bad = []
    for line in (out / "processes.txt").read_text().splitlines():
        if line.startswith("#") or not line.strip():
            continue
        rss, _pid, comm = line.split(None, 2)
        if not comm.startswith(OS_PREFIXES) and not ALLOWED.search(comm):
            bad.append(f"{int(rss) / 1048576:.1f} GiB {comm}")
    return sorted(set(bad))


def judge_pass(name: str, out: pathlib.Path, marks: dict, rows: list[dict], baseline_swap: float) -> dict:
    start, end = marks[f"{name}_start"], marks[f"{name}_end"]
    window = [r for r in rows if start <= r["epoch"] <= end]
    loaded = [r for r in window if r["ollama_ps"].strip()]
    gpu_bad = [r for r in loaded if "100% GPU" not in r["ollama_ps"] or CONTEXT not in r["ollama_ps"]]
    restarts = sum(1 for a, b in zip(loaded, loaded[1:]) if a["runner_pids"] and b["runner_pids"]
                   and a["runner_pids"] != b["runner_pids"])
    infra = 0
    scores = {}
    for suite in MAIN + HELD:
        rep = read_report(out / name / f"tuned__{suite}.json")
        if rep is None:
            scores[suite] = None
            continue
        cases = [c for d in rep["destinations"] for v in d.get("variants") or [] for c in v.get("results") or []]
        infra += sum(1 for c in cases if c.get("infra_failed") or adb.case_is_infra_failed(c))
        first = {c["task_id"]: adb.classify_attempt(adb.first_attempt_of(c)) == "pass" for c in cases}
        final = sum(1 for c in cases if c.get("resolved_after_repair")
                    or adb.classify_attempt(adb.first_attempt_of(c)) == "pass")
        sealed = pathlib.PurePath(str(rep.get("tasks_file") or "")).name in SEALED_MANIFESTS or suite in HELD
        scores[suite] = {"n": len(cases), "first": sum(first.values()), "final": final, "sealed": sealed,
                         "per_task": None if sealed else first}
    peak_swap = max((r["swap"] for r in window), default=float("nan"))
    return {
        "window_s": end - start, "samples": len(window), "loaded": len(loaded),
        "c1": bool(loaded) and not gpu_bad, "gpu_bad": len(gpu_bad),
        "c2": peak_swap <= baseline_swap + SWAP_ALLOWANCE_MIB, "peak_swap": peak_swap,
        "c3": all(r["pressure"] != 4 for r in window),
        "warn_samples": sum(1 for r in window if r["pressure"] == 2),
        "c4": infra == 0 and restarts == 0, "infra": infra, "restarts": restarts,
        "peak_rss": max((r["rss"] for r in window), default=0),
        "peak_in_use": max((r["in_use"] for r in window), default=0),
        "scores": scores,
    }


def main() -> int:
    out = pathlib.Path(sys.argv[1])
    marks, rows = events(out), samples(out)
    base = [r["swap"] for r in rows if marks["baseline_start"] <= r["epoch"] <= marks["baseline_end"]]
    baseline_swap = statistics.mean(base) if base else float("nan")
    serve_log = (out / "ollama-serve.log").read_text(errors="replace") if (out / "ollama-serve.log").exists() else ""
    load_errors = len(LOAD_ERRORS.findall(serve_log))
    void = void_processes(out)
    passes = {name: judge_pass(name, out, marks, rows, baseline_swap) for name in ("r0", "r1")
              if f"{name}_end" in marks}
    complete = len(passes) == 2 and all(all(s is not None for s in p["scores"].values()) for p in passes.values())
    fits = complete and not void and load_errors == 0 and all(p["c1"] and p["c2"] and p["c3"] and p["c4"]
                                                              for p in passes.values())
    verdict = ("VOID: a process outside the allowed set held more than 0.5 GiB" if void
               else "INCOMPLETE: both passes have not finished" if not complete
               else "FITS" if fits else "DOES NOT FIT")
    L = [f"# I6a verdict: **{verdict}**", "",
         "Judged by `results/decisions/q28_fit_test_2026-11-28.md`, conditions 1 to 4 on both passes.", "",
         f"- baseline swap used: {baseline_swap:.0f} MiB ({len(base)} samples); allowance +{SWAP_ALLOWANCE_MIB:.0f} MiB",
         f"- server log lines matching a load error: {load_errors}",
         f"- processes above 0.5 GiB outside the allowed set: {', '.join(void) if void else 'none'}", "",
         "| pass | wall time | samples (loaded) | 1 GPU at 32K | 2 swap peak | 3 never critical (warning samples) | "
         "4 no infra failure / restart | peak runner RSS | peak in use | headroom |",
         "|---|---|---|---|---|---|---|---|---|---|"]
    for name, p in passes.items():
        L.append(f"| {name} | {p['window_s'] / 3600:.2f} h | {p['samples']} ({p['loaded']}) | "
                 f"{'yes' if p['c1'] else 'NO'} ({p['gpu_bad']} off) | {'yes' if p['c2'] else 'NO'} "
                 f"({p['peak_swap']:.0f} MiB) | {'yes' if p['c3'] else 'NO'} ({p['warn_samples']}) | "
                 f"{'yes' if p['c4'] else 'NO'} ({p['infra']} / {p['restarts']}) | {p['peak_rss'] / GIB:.1f} GiB | "
                 f"{p['peak_in_use'] / GIB:.1f} GiB | {32 - p['peak_in_use'] / GIB:.1f} GiB |")
    L += ["", "## Scores (reported, not deciding), beside the recorded int8 reading 95 (102) of 126", "",
          "| pass | main first (after repair), of 73 | held-out first (after repair), of 53 | all, of 126 |",
          "|---|---|---|---|"]
    for name, p in passes.items():
        s = p["scores"]
        tot = lambda keys, k: sum((s[x] or {}).get(k, 0) for x in keys)  # noqa: E731
        L.append(f"| {name} | {tot(MAIN, 'first')} ({tot(MAIN, 'final')}) | {tot(HELD, 'first')} ({tot(HELD, 'final')}) "
                 f"| {tot(MAIN + HELD, 'first')} ({tot(MAIN + HELD, 'final')}) |")
    if len(passes) == 2:
        a, b = (passes[n]["scores"] for n in ("r0", "r1"))
        flips = sum(1 for x in MAIN if a[x] and b[x] for t in a[x]["per_task"]
                    if t in b[x]["per_task"] and a[x]["per_task"][t] != b[x]["per_task"][t])
        L += ["", f"Pass-to-repeat discordance on the main suites' first attempts (the A/A): {flips} of 73 tasks. "
              "Held-out suites give totals only."]
    speed = out / "speed.txt"
    if speed.exists():
        L += ["", "## Speed (`measure_speed.py`, after the repeat), beside 39.4 tok/s on the scoring Mac", "", "```",
              speed.read_text().strip()[-1500:], "```"]
    print("\n".join(L))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
