#!/usr/bin/env python3
"""Offline unit tests for tools/aether_doc_bench.py failure feedback.

No model calls and no compiler: these feed expected/observed stdout pairs into
``describe_stdout_mismatch`` / ``derive_failure_summary`` and assert that the
message handed to the repair round actually names the difference.

The motivating case is FMT-001-class whitespace failure. ``toon_fleet_rollup``
(tasks_frontier.json) produced output that was correct except for one extra
trailing blank line from a stray ``println("")``. ``describe_stdout_mismatch``
used to ``rstrip("\\n")`` both sides before diffing, so the only difference was
erased, the unified diff came back empty, and the repair prompt carried the bare
string ``stdout_mismatch`` plus two blobs that render identically. gpt-5-mini
burned two repair rounds in each of two independent runs without ever seeing
what was wrong. Any whitespace-only mismatch was effectively unrepairable, which
understates every model's score on exact-output tasks.

The later sections drive the whole harness as a subprocess, against
fake_aether.py (a directive-interpreting stand-in for the compiler, so they run
on a machine without one, such as the python-only CI job) or, where a test needs
real Aether semantics, the binary named by $AETHER_BIN (skipped when unset).

Run standalone:  python3 bench/test_doc_bench_offline.py
(also collects under pytest via the test_* functions.)
"""

from __future__ import annotations

import contextlib
import dataclasses
import hashlib
import json
import math
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(REPO_ROOT / "tools"))
import aether_doc_bench as adb  # noqa: E402

BENCH_DIR = REPO_ROOT / "bench"
HARNESS = REPO_ROOT / "tools" / "aether_doc_bench.py"
FAKE_AETHER = BENCH_DIR / "fake_aether.py"
MOCK_MODEL = BENCH_DIR / "mock_model.py"
SMOKE_TASKS = BENCH_DIR / "smoke_tasks.json"


class Skipped(Exception):
    """Raised by a test that cannot run here (e.g. no real aether binary)."""


def skip(reason: str) -> None:
    try:
        import pytest  # noqa: F401
    except ImportError:
        raise Skipped(reason)
    pytest.skip(reason)


def real_aether_bin() -> pathlib.Path:
    """The real compiler for tests that need Aether semantics, else skip."""
    candidates = [os.environ.get("AETHER_BIN") or ""]
    candidates += [str(REPO_ROOT / "build" / "aether")]
    for candidate in candidates:
        if candidate and os.path.isfile(candidate) and os.access(candidate, os.X_OK):
            return pathlib.Path(candidate)
    skip("no aether binary: set AETHER_BIN to run this test")
    raise AssertionError("unreachable")


@contextlib.contextmanager
def workdir():
    with tempfile.TemporaryDirectory(prefix="adb-offline-") as name:
        yield pathlib.Path(name)


UNSANDBOXED_BASELINE = "AETHER_BENCH_UNSANDBOXED_BASELINE"


@contextlib.contextmanager
def baseline_opt_out(value: str | None):
    """$AETHER_BENCH_UNSANDBOXED_BASELINE set to value (None: unset) for the
    block, then put back, so one test's choice never leaks into the next."""
    saved = os.environ.get(UNSANDBOXED_BASELINE)
    if value is None:
        os.environ.pop(UNSANDBOXED_BASELINE, None)
    else:
        os.environ[UNSANDBOXED_BASELINE] = value
    try:
        yield
    finally:
        if saved is None:
            os.environ.pop(UNSANDBOXED_BASELINE, None)
        else:
            os.environ[UNSANDBOXED_BASELINE] = saved


def repo_programs_baseline():
    """How this repo's own Python programs run: the py_refs references and the
    tests' inline snippets, never model output. On macOS they run under
    sandbox-exec, as a board's would. Elsewhere there is no baseline sandbox and
    the harness refuses every baseline program (it fails closed, 2026-10-09), so
    they take the recorded opt-out; a board run never gets it from here."""
    return baseline_opt_out(None if sys.platform == "darwin" else "1")


def write_json(path: pathlib.Path, payload) -> pathlib.Path:
    path.write_text(json.dumps(payload, indent=2), encoding="utf-8")
    return path


def mock_destination(dest_id: str = "mock", model_script: pathlib.Path = MOCK_MODEL, **extra) -> dict:
    entry = {
        "id": dest_id,
        "type": "command",
        "command_template": f"{sys.executable} {model_script} {{prompt_file}}",
    }
    entry.update(extra)
    return entry


def run_harness(argv: list[str], env: dict | None = None, timeout: int = 180,
                script: pathlib.Path = HARNESS) -> subprocess.CompletedProcess:
    full_env = dict(os.environ)
    for key in ("MOCK_SEED_LOG", "MOCK_MODEL_FAKE_PROGRAMS", "FAKE_AETHER_LOG", "FAKE_AETHER_VERSION"):
        full_env.pop(key, None)
    full_env.update(env or {})
    return subprocess.run(
        [sys.executable, str(script), *argv],
        cwd=str(REPO_ROOT),
        capture_output=True,
        text=True,
        timeout=timeout,
        env=full_env,
    )


def fake_run(tmp: pathlib.Path, extra_argv: list[str], *, tasks: pathlib.Path = SMOKE_TASKS,
             destinations: list[dict] | None = None, env: dict | None = None,
             allow_skew: bool = True) -> tuple[subprocess.CompletedProcess, dict | None]:
    """Run the harness on the fake compiler with the mock model; return the
    process and the parsed report (None when no report was written)."""
    config = write_json(tmp / "destinations.json", {"destinations": destinations or [mock_destination()]})
    out = tmp / "report.json"
    argv = [
        "--tasks", str(tasks),
        "--destinations-config", str(config),
        "--aether-bin", str(FAKE_AETHER),
        "--output-json", str(out),
    ]
    if allow_skew:
        argv.append("--allow-skew")
    if "--docs" not in extra_argv and not any(a.startswith("--doc") for a in extra_argv):
        argv += ["--docs", "none"]
    full_env = {"MOCK_MODEL_FAKE_PROGRAMS": "1"}
    full_env.update(env or {})
    proc = run_harness(argv + extra_argv, env=full_env)
    report = json.loads(out.read_text()) if out.exists() else None
    return proc, report


def all_cases(report: dict, key: str = "results"):
    for dest in report["destinations"]:
        for variant in dest["variants"]:
            for case in variant.get(key, []):
                yield dest, variant, case


# The real strings from the toon_fleet_rollup failure, hardcoded so the test
# does not depend on a session scratchpad that no longer exists.
TOON_EXPECTED = (
    "a1: cores=8 mem=32 tags=1\n"
    "b2: cores=4 mem=0 tags=0\n"
    "c3: cores=16 mem=128 tags=2\n"
    "totals cores=28 mem=160 tagged=2\n"
)
TOON_OBSERVED = TOON_EXPECTED + "\n"


def _run(returncode: int = 0, stdout: str = "", stderr: str = "") -> dict:
    """A run result shaped like aether_doc_bench.compile_and_run's return."""
    return {
        "command": ["aether", "--no-cache", "prog.aether"],
        "returncode": returncode,
        "stdout": stdout,
        "stderr": stderr,
        "diagnostics": None,
        "elapsed_seconds": 0.0,
        "exact_stdout_match": False,
    }


def test_toon_fleet_rollup_extra_blank_line_is_described():
    detail = adb.describe_stdout_mismatch(TOON_EXPECTED, TOON_OBSERVED)
    assert detail != "stdout_mismatch", "the regression: repair feedback carried no information"
    lowered = detail.lower()
    assert "trailing newline" in lowered
    # The counts have to be there; "they differ somehow" is not actionable.
    assert "1 newline character(s)" in detail
    assert "observed ends with 2" in detail
    # repr-style tails make the difference visible in a prompt.
    assert repr("tagged=2\n") in detail or "tagged=2\\n'" in detail
    assert "delete 1 trailing newline" in detail


def test_missing_final_newline_is_described():
    detail = adb.describe_stdout_mismatch("alpha\nbeta\n", "alpha\nbeta")
    assert detail != "stdout_mismatch"
    assert "trailing newline" in detail.lower()
    assert "emit 1 more trailing newline" in detail


def test_trailing_spaces_on_a_line_are_described():
    detail = adb.describe_stdout_mismatch("alpha\nbeta\n", "alpha  \nbeta\n")
    assert detail != "stdout_mismatch"
    assert "whitespace" in detail.lower()
    assert "line 1" in detail
    assert repr("alpha  \n") in detail


def test_leading_indentation_difference_is_described():
    detail = adb.describe_stdout_mismatch("alpha\n", "  alpha\n")
    assert "whitespace" in detail.lower()
    assert repr("  alpha\n") in detail


def test_crlf_line_endings_are_described():
    detail = adb.describe_stdout_mismatch("alpha\n", "alpha\r\n")
    assert "whitespace" in detail.lower()
    assert "\\r" in detail, "the carriage return must be visible, not silently rendered"


def test_single_line_whitespace_only_is_not_called_a_reordering():
    # The token branch used to answer "same tokens, different order/positions"
    # for these, which is actively misleading.
    detail = adb.describe_stdout_mismatch("total=42\n", "total=42\n\n")
    assert "order/positions" not in detail
    assert "trailing newline" in detail.lower()


def test_real_content_mismatch_still_produces_a_diff():
    detail = adb.describe_stdout_mismatch("alpha\nbeta\n", "alpha\nGAMMA\n")
    assert detail.startswith("stdout_mismatch:\n")
    assert "-beta" in detail
    assert "+GAMMA" in detail


def test_content_mismatch_also_flags_a_trailing_newline_delta():
    detail = adb.describe_stdout_mismatch("alpha\nbeta\n", "alpha\nGAMMA\n\n")
    assert "-beta" in detail
    assert "trailing newlines differ" in detail
    assert "expected 1, observed 2" in detail


def test_single_line_token_reordering_still_reported():
    detail = adb.describe_stdout_mismatch("a,b,c\n", "c,b,a\n")
    assert "same tokens, different order/positions" in detail


def test_single_line_missing_token_still_reported():
    detail = adb.describe_stdout_mismatch("a,b,c\n", "a,b\n")
    assert "missing: c" in detail
    assert "trailing newlines differ" not in detail


def test_token_mismatch_also_flags_a_trailing_newline_delta():
    # A content fix alone would not have made this exact; say so in the same
    # round rather than waiting for the next one.
    detail = adb.describe_stdout_mismatch("a b\n", "a c\n\n")
    assert "missing: b" in detail
    assert "trailing newlines differ" in detail
    assert "expected 1, observed 2" in detail


def test_derive_failure_summary_passes_whitespace_detail_through():
    # The repair path calls derive_failure_summary, not describe_stdout_mismatch
    # directly; make sure the detail survives the wrapper.
    summary = adb.derive_failure_summary(
        generated_ok=True,
        run=_run(returncode=0, stdout=TOON_OBSERVED),
        expected_stdout=TOON_EXPECTED,
    )
    assert summary != "stdout_mismatch"
    assert "trailing newline" in summary.lower()


def test_derive_failure_summary_unaffected_for_nonzero_exit():
    summary = adb.derive_failure_summary(
        generated_ok=True,
        run=_run(returncode=1, stderr="boom: it broke\nsecond line\n"),
        expected_stdout=TOON_EXPECTED,
    )
    assert summary == "boom: it broke"


def test_repair_prompt_embeds_the_whitespace_detail():
    task = adb.Task(
        task_id="toon_fleet_rollup",
        title="Fleet rollup",
        prompt="Print the rollup.",
        expected_stdout=TOON_EXPECTED,
    )
    summary = adb.derive_failure_summary(
        generated_ok=True,
        run=_run(returncode=0, stdout=TOON_OBSERVED),
        expected_stdout=TOON_EXPECTED,
    )
    prompt = adb.build_repair_prompt(
        doc_name="medium",
        doc_text="<guide>",
        task=task,
        previous_source="println(\"\")",
        attempt_number=1,
        failure_summary=summary,
        observed_stdout=TOON_OBSERVED,
        observed_stderr="",
    )
    assert "TRAILING NEWLINES" in prompt
    assert "delete 1 trailing newline" in prompt


# --------------------------------------------------------------------------- #
# W1-05: reproducibility -- destinations, seeds, binary snapshot, skew guard
# --------------------------------------------------------------------------- #


def _expect_load_failure(payload: dict, needle: str) -> None:
    with workdir() as tmp:
        path = write_json(tmp / "destinations.json", payload)
        try:
            adb.load_destinations(path)
        except SystemExit as exc:
            assert needle in str(exc), f"message {exc} does not name {needle!r}"
        else:
            raise AssertionError(f"load_destinations accepted {payload}")


def test_unknown_destination_key_fails():
    # The cs-aug18 shape: a key nothing reads used to vanish without a word.
    _expect_load_failure({"destinations": [mock_destination(sede=42)]}, "sede")
    _expect_load_failure({"seed": 42, "destinations": [mock_destination()]}, "seed")
    # Annotations and the miner's own keys stay legal.
    with workdir() as tmp:
        path = write_json(tmp / "d.json", {
            "_note": ["fine"],
            "destinations": [mock_destination(_tier="low", guide="small", system="x", seed=7)],
        })
        loaded = adb.load_destinations(path)
        assert loaded[0].seed == 7


def test_destination_seed_rules():
    _expect_load_failure({"destinations": [mock_destination(seed="42")]}, "integer")
    _expect_load_failure(
        {"destinations": [{"id": "r", "type": "openai_responses", "model": "m", "seed": 1}]},
        "cannot be seeded",
    )
    _expect_load_failure(
        {"destinations": [mock_destination(seed=1, extra_body={"seed": 2})]}, "extra_body.seed"
    )


def test_tracked_destination_files_have_no_unknown_keys():
    files = sorted(BENCH_DIR.glob("destinations*.json")) + [BENCH_DIR / "repair_test_destinations.json"]
    assert files
    for path in files:
        adb.validate_destination_config(json.loads(path.read_text()), path)


def test_request_seed_policy():
    local = adb.Destination(destination_id="l", kind="openai_chat_completions", base_url="http://host-a:8900/v1")
    cloud = adb.Destination(destination_id="c", kind="openai_chat_completions", base_url="https://api.example.com/v1")
    responses = adb.Destination(destination_id="r", kind="openai_responses", base_url="https://api.openai.com/v1")
    assert [adb.request_seed(local, r, 42) for r in range(3)] == [42, 43, 44]
    assert adb.request_seed(cloud, 0, 42) is None, "cloud destinations opt in with their own seed"
    cloud.seed = 5
    assert adb.request_seed(cloud, 2, 42) == 7
    assert adb.request_seed(responses, 0, 42) is None
    assert adb.request_seed(local, 1, None) is None


def test_chat_request_carries_seed_and_clamped_budget():
    seen = {}

    def fake_request(url, body, api_key, **kwargs):
        seen["body"] = body
        return {"choices": [{"message": {"content": "x"}, "finish_reason": "stop"}]}

    original = adb.http_json_request
    adb.http_json_request = fake_request
    try:
        dest = adb.Destination(destination_id="l", kind="openai_chat_completions", model="m",
                               base_url="http://h:1/v1", max_output_tokens=24000)
        adb.invoke_openai_chat_completions("p", dest, adb.RequestOptions(seed=43, max_tokens=7000))
    finally:
        adb.http_json_request = original
    assert seen["body"]["seed"] == 43
    assert seen["body"]["max_tokens"] == 7000


def _sent_bodies(dest: "adb.Destination") -> dict[str, dict]:
    """The body each builder that defaults the end-marker stop sends for dest."""
    seen: list[dict] = []

    def fake_request(url, body, api_key, **kwargs):
        seen.append(body)
        return {"choices": [{"message": {"content": "x"}, "text": "x", "finish_reason": "stop"}]}

    original = adb.http_json_request
    adb.http_json_request = fake_request
    try:
        adb.invoke_openai_chat_completions("p", dest)
        adb.invoke_openai_chat_completions_messages([{"role": "user", "content": "p"}], dest)
        adb.invoke_openai_completions("p", dataclasses.replace(dest, kind="openai_completions"))
    finally:
        adb.http_json_request = original
    return dict(zip(("chat", "chat_messages", "completions"), seen))


def _chat_destination(**extra) -> "adb.Destination":
    return adb.Destination(destination_id="t", kind="openai_chat_completions", model="m",
                           base_url="http://h:1/v1", **extra)


THINKING_ON_BODIES = (
    {"chat_template_kwargs": {"enable_thinking": True}},
    {"chat_template_kwargs": {"thinking": True}},
    {"reasoning_effort": "high"},
    {"reasoning_effort": "minimal"},
    {"reasoning": {"effort": "medium"}},
    {"reasoning": {"enabled": True}},
    {"reasoning": {"max_tokens": 4000}},
    {"thinking": {"type": "enabled", "budget_tokens": 4000}},
    {"think": True},
)
THINKING_OFF_BODIES = (
    None,
    {},
    {"top_p": 0.95},
    {"chat_template_kwargs": {"enable_thinking": False}},
    {"reasoning_effort": "none"},
    {"reasoning_effort": "off"},
    {"reasoning": {"effort": "none"}},
    {"reasoning": {"enabled": False}},
    {"thinking": {"type": "disabled"}},
    {"think": False},
)


def test_thinking_request_sends_no_end_marker_stop():
    # 2026-12-14: a looped Qwen3.8-27B adapter planned in numbered steps that
    # quoted the marker, the default stop fired inside its thinking, and 8 of
    # its first-try board failures came back with no code at all.
    for extra_body in THINKING_ON_BODIES:
        dest = _chat_destination(extra_body=extra_body)
        assert adb.destination_thinks(dest), extra_body
        for builder, body in _sent_bodies(dest).items():
            assert "stop" not in body, (extra_body, builder, body)
        assert adb.request_stop(dest) is None, extra_body
    # A model that thinks with nothing in the request saying so: the flag.
    flagged = _chat_destination(thinking=True)
    for builder, body in _sent_bodies(flagged).items():
        assert "stop" not in body, (builder, body)
    assert adb.request_stop(flagged) is None


def test_non_thinking_request_keeps_the_end_marker_stop():
    for extra_body in THINKING_OFF_BODIES:
        dest = _chat_destination(extra_body=extra_body)
        assert not adb.destination_thinks(dest), extra_body
        for builder, body in _sent_bodies(dest).items():
            assert body["stop"] == [adb.OUTPUT_END_MARKER], (extra_body, builder, body)
        assert adb.request_stop(dest) == [adb.OUTPUT_END_MARKER], extra_body
    # "thinking": false keeps the stop whatever the request asks for.
    dest = _chat_destination(thinking=False, extra_body={"reasoning_effort": "high"})
    assert not adb.destination_thinks(dest)
    for builder, body in _sent_bodies(dest).items():
        assert body["stop"] == [adb.OUTPUT_END_MARKER], (builder, body)
    assert adb.request_stop(dest) == [adb.OUTPUT_END_MARKER]


def test_explicit_extra_body_stop_wins_with_thinking_on_or_off():
    thinking = {"chat_template_kwargs": {"enable_thinking": True}}
    plain = {"chat_template_kwargs": {"enable_thinking": False}}
    for base in (thinking, plain):
        for stop, sent in ((["END"], ["END"]), (None, None)):
            dest = _chat_destination(extra_body={**base, "stop": stop})
            bodies = _sent_bodies(dest)
            for builder in ("chat", "chat_messages"):
                body = bodies[builder]
                # null removes the key: no server sees "stop": null.
                assert (body.get("stop", "absent") if sent else "stop" in body) == (sent or False), (
                    base, stop, builder, body)
            assert adb.request_stop(dest) == sent, (base, stop)
    # The flag gives way to an explicit stop too.
    dest = _chat_destination(thinking=True, extra_body={"stop": ["END"]})
    assert _sent_bodies(dest)["chat"]["stop"] == ["END"]


def test_thinking_flag_loads_and_must_be_a_bool():
    with workdir() as tmp:
        path = write_json(tmp / "destinations.json", {"destinations": [
            {"id": "a", "type": "openai_chat_completions", "model": "m", "thinking": True},
            {"id": "b", "type": "openai_chat_completions", "model": "m"},
        ]})
        loaded = adb.load_destinations(path)
    assert [d.thinking for d in loaded] == [True, None]
    assert adb.request_stop(loaded[0]) is None
    assert adb.request_stop(loaded[1]) == [adb.OUTPUT_END_MARKER]
    _expect_load_failure(
        {"destinations": [{"id": "a", "type": "openai_chat_completions", "thinking": "yes"}]}, "thinking"
    )


def test_report_records_the_stop_and_resume_compares_it():
    plain = _chat_destination()
    thinking = _chat_destination(extra_body={"reasoning_effort": "high"})
    assert adb.destination_request_settings(plain, 42)["stop"] == [adb.OUTPUT_END_MARKER]
    assert adb.destination_request_settings(thinking, 42)["stop"] is None
    # A tra_queue destination sends a stop only when it sets one.
    queue = adb.Destination(destination_id="q", kind="tra_queue", base_url="http://h:1",
                            extra_body={"stop": ["END"]})
    assert adb.request_stop(queue) == ["END"]
    assert adb.request_stop(adb.Destination(destination_id="q", kind="tra_queue")) is None
    assert adb.request_stop(adb.Destination(destination_id="c", kind="command")) is None
    # Flipping "thinking" leaves extra_body_sha256 alone; the recorded stop catches it.
    report = {"run_config": {"repair_after_no_answer": True}}
    prior = {"destinations": [{"destination_id": "t", "stop": [adb.OUTPUT_END_MARKER]}]}
    settings = {"t": adb.destination_request_settings(_chat_destination(thinking=True), 42)}
    problems = adb.resume_mismatches(prior, report, {}, settings)
    assert any("destination t stop" in p for p in problems), problems
    # A checkpoint written before the stop was recorded still resumes.
    assert not adb.resume_mismatches({"destinations": [{"destination_id": "t"}]}, report, {}, settings)


def test_mock_model_logs_seeds_42_43_44_across_repeats():
    with workdir() as tmp:
        log = tmp / "seeds.jsonl"
        proc, report = fake_run(
            tmp,
            ["--repeats", "3", "--seed-base", "42", "--task", "hello_fx", "--task", "classify_scores"],
            env={"MOCK_SEED_LOG": str(log)},
        )
        assert proc.returncode == 0, proc.stderr
        seen: dict[str, list[str]] = {}
        for line in log.read_text().splitlines():
            entry = json.loads(line)
            seen.setdefault(entry["task_ids"][0], []).append(entry["seed"])
        assert seen == {"hello_fx": ["42", "43", "44"], "classify_scores": ["42", "43", "44"]}, seen
        assert sorted({(c["repeat_index"], c["seed"]) for _, _, c in all_cases(report)}) == [(0, 42), (1, 43), (2, 44)]
        # A destination's own seed is its base, and --start-repeat re-runs one repeat.
        log.unlink()
        proc, _ = fake_run(
            tmp,
            ["--start-repeat", "2", "--repeats", "1", "--task", "hello_fx"],
            destinations=[mock_destination(seed=100)],
            env={"MOCK_SEED_LOG": str(log)},
        )
        assert proc.returncode == 0, proc.stderr
        assert [json.loads(x)["seed"] for x in log.read_text().splitlines()] == ["102"]


def test_report_carries_binary_and_guide_sha256s():
    with workdir() as tmp:
        guide = tmp / "medium.md"
        guide.write_text("# Guide\n\n*Guide version: 2026-09-05-1*\n\nbody\n", encoding="utf-8")
        proc, report = fake_run(tmp, ["--doc", f"medium={guide}"])
        assert proc.returncode == 0, proc.stderr
        fake_sha = hashlib.sha256(FAKE_AETHER.read_bytes()).hexdigest()
        assert report["binary_sha256"] == fake_sha
        assert report["toolchain"]["binary_sha256_at_end"] == fake_sha
        guide_sha = hashlib.sha256(guide.read_bytes()).hexdigest()
        assert report["guides"]["medium"]["sha256"] == guide_sha
        assert report["guides"]["medium"]["version"] == "2026-09-05-1"
        variant = report["destinations"][0]["variants"][0]
        assert variant["doc_name"] == "medium" and variant["doc_sha256"] == guide_sha
        assert report["tasks_sha256"] == hashlib.sha256(SMOKE_TASKS.read_bytes()).hexdigest()
        assert report["destinations_sha256"]
        assert report["harness"]["prompt_template"]["sha256"]
        assert report["harness"]["files"]["tools/aether_doc_bench.py"]
        assert report["provenance"]["umbrella_head"]
        assert "components_aether_submodule" in report["provenance"]
        assert report["skew_guard"]["allowed_by_flag"] is True and report["skew_guard"]["reasons"]
        shas = {a["run"]["binary_sha256"] for _, _, c in all_cases(report) for a in c["attempts"]}
        assert shas == {fake_sha}, shas
        assert all(c["run"]["exact_stdout_match"] for _, _, c in all_cases(report))


def test_dirty_binary_aborts():
    with workdir() as tmp:
        proc, report = fake_run(tmp, [], env={"FAKE_AETHER_VERSION": "2026-10-06-1+abc1234-dirty"},
                                allow_skew=False)
        assert proc.returncode != 0
        assert "dirty" in proc.stderr and "skew guard" in proc.stderr, proc.stderr
        assert report is None, "a refused run must not write a report"
        # --allow-skew lets it through and records why.
        proc, report = fake_run(tmp, [], env={"FAKE_AETHER_VERSION": "2026-10-06-1+abc1234-dirty"})
        assert proc.returncode == 0, proc.stderr
        assert any("dirty" in r for r in report["skew_guard"]["reasons"])


def test_standalone_binary_needs_allow_skew_and_its_sha():
    env = {"FAKE_AETHER_VERSION": "2026-10-06-1 (latest tag: untagged)"}
    fake_sha = hashlib.sha256(FAKE_AETHER.read_bytes()).hexdigest()
    with workdir() as tmp:
        proc, _ = fake_run(tmp, [], env=env, allow_skew=False)
        assert proc.returncode != 0 and "standalone" in proc.stderr, proc.stderr
        proc, _ = fake_run(tmp, [], env=env)
        assert proc.returncode != 0 and "--aether-bin-sha256" in proc.stderr, proc.stderr
        proc, _ = fake_run(tmp, ["--aether-bin-sha256", "0" * 64], env=env)
        assert proc.returncode != 0 and "does not match" in proc.stderr, proc.stderr
        proc, report = fake_run(tmp, ["--aether-bin-sha256", fake_sha], env=env)
        assert proc.returncode == 0, proc.stderr
        assert report["toolchain"]["standalone_build"] is True
        assert report["skew_guard"]["expected_binary_sha256"] == fake_sha


def _git_repo_with_docs(root: pathlib.Path) -> str:
    (root / "docs").mkdir(parents=True)
    (root / "docs" / "aether_for_llms_medium_contexts.md").write_text("*Guide version: 2026-09-05-1*\n")
    env = dict(os.environ, GIT_AUTHOR_NAME="t", GIT_AUTHOR_EMAIL="t@example.invalid",
               GIT_COMMITTER_NAME="t", GIT_COMMITTER_EMAIL="t@example.invalid")
    for argv in (["init", "-q"], ["add", "."], ["commit", "-q", "-m", "docs"]):
        subprocess.run(["git", "-C", str(root), *argv], check=True, capture_output=True, env=env)
    return subprocess.run(["git", "-C", str(root), "rev-parse", "HEAD"], check=True,
                          capture_output=True, text=True).stdout.strip()


def test_binary_commit_must_match_the_aether_root_head():
    with workdir() as tmp:
        head = _git_repo_with_docs(tmp / "aether")
        root_args = ["--aether-root", str(tmp / "aether"), "--docs", "medium"]
        proc, report = fake_run(tmp, root_args, env={"FAKE_AETHER_VERSION": f"2026-10-06-1+{head[:7]}"},
                                allow_skew=False)
        assert proc.returncode == 0, proc.stderr
        assert report["skew_guard"]["ok"] is True
        assert report["provenance"]["aether_root_checkout"]["head"] == head
        assert report["destinations"][0]["variants"][0]["doc_version"] == "2026-09-05-1"
        proc, _ = fake_run(tmp, root_args, env={"FAKE_AETHER_VERSION": "2026-10-06-1+0000000"}, allow_skew=False)
        assert proc.returncode != 0 and "+0000000" in proc.stderr, proc.stderr


def test_variants_interleave_per_task_with_rotation():
    with workdir() as tmp:
        a, b = tmp / "a.md", tmp / "b.md"
        a.write_text("guide A\n")
        b.write_text("guide B\n")
        proc, report = fake_run(tmp, ["--doc", f"ga={a}", "--doc", f"gb={b}"])
        assert proc.returncode == 0, proc.stderr
        order = sorted(
            (c["case_sequence"], c["task_id"], v["doc_name"]) for _, v, c in all_cases(report)
        )
        task_ids = [t["id"] for t in json.loads(SMOKE_TASKS.read_text())["tasks"]]
        expected = []
        for index, task_id in enumerate(task_ids):
            pair = ["ga", "gb"] if index % 2 == 0 else ["gb", "ga"]
            expected += [(task_id, name) for name in pair]
        assert [(t, d) for _, t, d in order] == expected, order


def test_aether_args_reach_every_call_and_the_snapshot_is_used():
    with workdir() as tmp:
        log = tmp / "calls.jsonl"
        proc, report = fake_run(tmp, ["--aether-arg=--strict", "--task", "hello_fx"],
                                env={"FAKE_AETHER_LOG": str(log)})
        assert proc.returncode == 0, proc.stderr
        calls = [json.loads(x)["argv"] for x in log.read_text().splitlines()]
        runs = [c for c in calls if "--version" not in c]
        assert runs, calls
        for argv in calls:
            assert pathlib.Path(argv[0]).resolve() != FAKE_AETHER.resolve(), "ran the original, not the snapshot"
            assert "aether-bench-run-" in argv[0]
        for argv in runs:
            assert argv.index("--strict") < len(argv) - 1, argv
            assert argv[-1].endswith(".aether")
        assert report["toolchain"]["aether_args"] == ["--strict"]
        case = next(c for _, _, c in all_cases(report))
        assert "--strict" in case["run"]["command"]


def test_doc_override_wrapper_maps_to_doc_flag():
    with workdir() as tmp:
        guide = tmp / "g.md"
        guide.write_text("*Guide version: 2026-01-01-1*\n")
        config = write_json(tmp / "d.json", {"destinations": [mock_destination()]})
        proc = run_harness(
            ["medium", str(guide), "--tasks", str(SMOKE_TASKS), "--destinations-config", str(config),
             "--aether-bin", str(FAKE_AETHER), "--allow-skew", "--preflight-only"],
            script=REPO_ROOT / "tools" / "run_aether_doc_bench_with_doc.py",
        )
        assert proc.returncode == 0, proc.stderr
        summary = json.loads(proc.stdout)
        assert summary["docs"] == {"medium": hashlib.sha256(guide.read_bytes()).hexdigest()}


def test_smoke_run_on_the_real_binary_has_one_binary_sha256():
    binary = real_aether_bin()
    with workdir() as tmp:
        config = write_json(tmp / "d.json", {"destinations": [mock_destination()]})
        out = tmp / "r.json"
        proc = run_harness([
            "--tasks", str(SMOKE_TASKS), "--destinations-config", str(config), "--docs", "none",
            "--aether-bin", str(binary), "--allow-skew",
            "--aether-bin-sha256", hashlib.sha256(binary.read_bytes()).hexdigest(),
            "--output-json", str(out),
        ])
        assert proc.returncode == 0, proc.stderr
        report = json.loads(out.read_text())
        shas = {a["run"]["binary_sha256"] for _, _, c in all_cases(report) for a in c["attempts"]}
        assert shas == {report["binary_sha256"]}, shas
        assert sum(c["run"]["exact_stdout_match"] for _, _, c in all_cases(report)) == 4



# --------------------------------------------------------------------------- #
# W1-06: a run timeout is a measured failure that keeps its source
# --------------------------------------------------------------------------- #

# A command "model" driven by a JSON plan in $SCRIPTED_MODEL_PLAN:
#   {"initial": SOURCE, "repair": SOURCE, "fail_on": "initial"|"repair"|null,
#    "prompt_log": FILE}
# It answers SOURCE for the matching round (repair rounds are recognised by the
# repair prompt's "Repair attempt number:" line), exits 1 for a fail_on round,
# and appends every prompt it is sent to prompt_log as one JSON line.
SCRIPTED_MODEL = r'''
import json, os, pathlib, sys
plan = json.loads(os.environ["SCRIPTED_MODEL_PLAN"])
prompt = pathlib.Path(sys.argv[1]).read_text(encoding="utf-8")
kind = "repair" if "Repair attempt number:" in prompt else "initial"
if plan.get("prompt_log"):
    with open(plan["prompt_log"], "a", encoding="utf-8") as handle:
        handle.write(json.dumps({"kind": kind, "prompt": prompt,
                                 "max_tokens": os.environ.get("AETHER_BENCH_MAX_TOKENS", ""),
                                 "seed": os.environ.get("AETHER_BENCH_SEED", "")}) + "\n")
if plan.get("fail_on") == kind:
    sys.stderr.write("upstream exploded\n")
    raise SystemExit(1)
if plan.get("fail_after_n") is not None:
    counter = pathlib.Path(plan["counter"])
    seen = int(counter.read_text()) if counter.exists() else 0
    counter.write_text(str(seen + 1))
    if seen >= plan["fail_after_n"]:
        sys.stderr.write("HTTP API error 503: upstream down\n")
        raise SystemExit(1)
elif plan.get("fail_first_n"):
    counter = pathlib.Path(plan["counter"])
    seen = int(counter.read_text()) if counter.exists() else 0
    counter.write_text(str(seen + 1))
    if seen < plan["fail_first_n"]:
        sys.stderr.write("HTTP API error 429: rate limited\n")
        raise SystemExit(1)
sys.stdout.write(plan.get(kind) or plan.get("initial") or "")
'''


def scripted_run(tmp: pathlib.Path, plan: dict, extra_argv: list[str], tasks: list[dict],
                 env: dict | None = None) -> tuple[subprocess.CompletedProcess, dict | None]:
    script = tmp / "scripted_model.py"
    script.write_text(SCRIPTED_MODEL, encoding="utf-8")
    manifest = write_json(tmp / "tasks.json", {"version": "test-1", "tasks": tasks})
    full_env = {"SCRIPTED_MODEL_PLAN": json.dumps(plan)}
    full_env.update(env or {})
    return fake_run(tmp, extra_argv, tasks=manifest,
                    destinations=[mock_destination("scripted", model_script=script)], env=full_env)


def simple_task(task_id: str = "t1", expected: str = "ok\n", **extra) -> dict:
    task = {"id": task_id, "title": task_id, "prompt": f"Print {expected!r}.", "expected_stdout": expected}
    task.update(extra)
    return task


def test_strip_run_dirs_from_paths():
    samples = {
        "/var/folders/0s/n0_9/T/aether-doc-bench-ab12_x/t1.aether:3: [FX-001] boom":
            "t1.aether:3: [FX-001] boom",
        "/private/var/folders/0s/T/aether-doc-bench-zz9/t1.aether:3: x": "t1.aether:3: x",
        "error in /tmp/python-doc-bench-q1w2/t1.py line 2": "error in t1.py line 2",
        "no paths here": "no paths here",
    }
    for raw, want in samples.items():
        assert adb.strip_run_dirs(raw) == want, (raw, adb.strip_run_dirs(raw))
    fp = adb.derive_failure_fingerprint({
        "generated_ok": True,
        "run": {"returncode": 1, "stderr": "/tmp/aether-doc-bench-k3/t1.aether:1: boom\n", "diagnostics": None},
    })
    assert fp == "run_error:boom", fp


def test_run_captured_times_out_without_raising_and_caps_output():
    with workdir() as tmp:
        looping = adb.run_captured([sys.executable, "-c", "import time\nprint('partial', flush=True)\nwhile True: time.sleep(0.05)"],
                                   cwd=tmp, timeout=1)
        assert looping["returncode"] == 124 and looping["timed_out"] is True
        assert looping["stdout"] == "partial\n"
        flood = adb.run_captured([sys.executable, "-c", "import sys\nsys.stdout.write('x' * 50000)"],
                                 cwd=tmp, timeout=20, cap_bytes=1000)
        assert flood["returncode"] == 0 and len(flood["stdout"]) == 1000 and flood["stdout_truncated"] is True
        echoed = adb.run_captured([sys.executable, "-c", "import sys; print(sys.stdin.read().count('\\n'))"],
                                  cwd=tmp, timeout=20)
        assert echoed["stdout"] == "0\n", "a program with no task stdin reads EOF, not the harness's terminal"
        if os.name == "posix":
            # A CPU ceiling the run cannot reach before its wall timeout, so a
            # program orphaned by a stopped harness dies on its own.
            capped = adb.run_captured([sys.executable, "-c", "import resource; print(resource.getrlimit(resource.RLIMIT_CPU)[0])"],
                                      cwd=tmp, timeout=2)
            limit = int(capped["stdout"].strip())
            assert 2 < limit <= 2 * (os.cpu_count() or 8) + 30, capped


def test_carriage_returns_are_scored_as_written():
    # "a\rb" used to be translated to "a\nb" before the comparison and passed.
    with workdir() as tmp:
        script = tmp / "cr.py"
        script.write_text("import sys\nsys.stdout.buffer.write(b'a\\rb\\r\\nc\\n')\n", encoding="utf-8")
        run = adb.run_captured([sys.executable, str(script)], cwd=tmp, timeout=20)
        assert run["stdout"] == "a\rb\r\nc\n", run
    task = adb.Task(task_id="cr", title="cr", prompt="", expected_stdout="a\nb\n")
    assert adb.is_exact(task, 0, "a\nb\n") and not adb.is_exact(task, 0, "a\rb\n")
    assert not adb.is_exact(task, 0, "a\r\nb\r\n")
    assert "WHITESPACE" in adb.describe_stdout_mismatch("a\nb\n", "a\r\nb\r\n")


def test_python_lane_timeout_is_rc_124():
    task = adb.Task(task_id="loop", title="loop", prompt="", expected_stdout="", timeout_seconds=1)
    with repo_programs_baseline():
        run = adb.run_python_task(task, "while True:\n    pass\n")
    assert run["returncode"] == 124 and run["timed_out"] is True
    assert adb.derive_failure_fingerprint({"generated_ok": True, "run": run}, "loop") == "timeout:loop"


def _host_has_baseline_sandbox() -> str | None:
    """Why this host cannot run the real baseline sandbox (None: it can)."""
    mechanism = adb.baseline_sandbox_mechanism()
    if mechanism == "sandbox-exec":
        return None
    if mechanism == "docker":
        probe = subprocess.run(["docker", "image", "inspect", adb.baseline_sandbox_image()],
                               capture_output=True, text=True)
        return None if probe.returncode == 0 else f"docker image {adb.baseline_sandbox_image()} is not local"
    return "no baseline sandbox on this host (sandbox-exec on macOS, docker on Linux)"


def _sandbox_task(task_id: str, expected: str = "") -> "adb.Task":
    return adb.Task(task_id=task_id, title=task_id, prompt="", expected_stdout=expected, timeout_seconds=20,
                    files={"data.txt": "42\n"})


@baseline_opt_out(None)
def test_python_baseline_runs_sandboxed():
    if (why := _host_has_baseline_sandbox()):
        raise Skipped(why)
    ok = adb.run_python_task(_sandbox_task("ok", "42 hi\n"),
                             "import math\nopen('note.txt', 'w').write('hi')\n"
                             "print(open('data.txt').read().strip(), open('note.txt').read())\n")
    assert ok["returncode"] == 0 and ok["exact_stdout_match"], ok
    sentinel = pathlib.Path(tempfile.gettempdir()) / f"aether-sandbox-sentinel-{os.getpid()}"
    sentinel.write_text("x", encoding="utf-8")
    blocked = {
        "network": "import socket\nsocket.create_connection(('1.1.1.1', 80), timeout=3)\nprint('ESCAPED')\n",
        "subprocess": "import subprocess\nsubprocess.run(['/bin/echo', 'x'])\nprint('ESCAPED')\n",
        "os.system": "import os\nrc = os.system('/bin/echo x')\nprint('ESCAPED' if rc == 0 else 'blocked')\n",
        "home read": "import os\nprint(os.listdir(os.path.expanduser('~'))[:1], 'ESCAPED')\n",
        "home write": "import os\nopen(os.path.expanduser('~/.aether_sandbox_probe'), 'w').write('x')\nprint('ESCAPED')\n",
        # The host's own temp directory holds a sentinel the program must not see.
        "tmp read": f"import os\nprint('ESCAPED' if os.path.exists({str(sentinel)!r}) else 'hidden')\n",
        "tmp list": "import os\nprint(os.listdir('/private/tmp' if os.path.isdir('/private/tmp') else '/tmp'))\n",
        "fork": "import os\npid = os.fork()\nprint('ESCAPED')\n",
        "multiprocessing": "import multiprocessing as m\nprint(m.Pool(2).map(abs, [-1]), 'ESCAPED')\n",
    }
    try:
        for name, code in blocked.items():
            run = adb.run_python_task(_sandbox_task(name.replace(' ', '_')), code)
            assert "ESCAPED" not in run["stdout"] and sentinel.name not in run["stdout"], (name, run)
            assert not run.get("infra_failed"), (name, run)
    finally:
        sentinel.unlink()
    assert not os.path.exists(os.path.expanduser("~/.aether_sandbox_probe"))
    assert adb.baseline_sandbox_preflight() == []
    info = adb.baseline_sandbox_info()
    if info["mechanism"] == "docker":
        assert len(info["seccomp_sha256"]) == 64 and info["image_id"], info
        threads = adb.run_python_task(_sandbox_task("threads", "ok\n"),
                                      "import threading\nt = threading.Thread(target=lambda: None)\n"
                                      "t.start(); t.join(); print('ok')\n")
        assert threads["exact_stdout_match"], threads  # threads are not processes
        slow = adb.Task(task_id="slow", title="slow", prompt="", expected_stdout="", timeout_seconds=2)
        timed = adb.run_python_task(slow, "import time\ntime.sleep(60)\n")
        assert timed.get("timed_out") or timed["returncode"] == adb.TIMEOUT_RETURNCODE, timed
        left = subprocess.run(["docker", "ps", "-q", "--filter", "name=aether-baseline-"],
                              capture_output=True, text=True)
        assert left.stdout.strip() == "", "a timed-out container was left running"
    else:
        assert info["mechanism"] == "sandbox-exec" and len(info["profile_sha256"]) == 64


@baseline_opt_out(None)
def test_python_baseline_fails_closed_without_a_sandbox():
    real_which = adb.shutil.which
    adb.shutil.which = lambda name, *a, **k: (None if name in ("sandbox-exec", "docker")
                                              else real_which(name, *a, **k))
    try:
        run = adb.run_python_task(_sandbox_task("nosandbox", "x\n"), "print('x')\n")
        assert run.get("infra_failed") and run["returncode"] == -1 and "sandbox" in run["stderr"], run
        assert run["stdout"] == "", run  # never ran
        assert adb.baseline_sandbox_preflight(), "pre-flight must report the missing sandbox"
    finally:
        adb.shutil.which = real_which


@baseline_opt_out(None)
def test_baseline_board_runs_the_sandbox_preflight_and_refuses_without_it():
    if (why := _host_has_baseline_sandbox()):
        raise Skipped(why)
    with workdir() as tmp:
        proc, _ = fake_run(tmp, ["--python-baseline", "--skip-aether", "--task", "hello_fx", "--preflight-only"])
        assert proc.returncode == 0, proc.stderr
        assert json.loads(proc.stdout)["baseline_sandbox_preflight"] == "ok", proc.stdout
        # No sandbox-exec or docker on PATH: the board must refuse before any model call.
        bindir = tmp / "bin"
        bindir.mkdir()
        (bindir / "python3").symlink_to(os.path.realpath(sys.executable))
        proc, report = fake_run(tmp, ["--python-baseline", "--skip-aether", "--task", "hello_fx"],
                                env={"PATH": str(bindir)})
        assert proc.returncode != 0 and "baseline sandbox pre-flight failed" in proc.stderr, proc.stderr
        assert report is None or not any(True for _ in all_cases(report, "python_baseline_results"))


def test_python_prompt_fingerprint_is_unchanged():
    # The sandbox changes how a baseline program runs, never what the model is asked.
    assert adb.prompt_template_fingerprint()["sha256"].startswith("4941abd6"), adb.prompt_template_fingerprint()


def test_infinite_loop_is_a_measured_timeout_with_a_repair_round():
    import importlib.util

    with workdir() as tmp:
        log = tmp / "prompts.jsonl"
        plan = {"initial": "//! print partial\n//! loop\n", "repair": "//! loop\n", "prompt_log": str(log)}
        proc, report = scripted_run(tmp, plan, ["--repair-attempts", "1"],
                                    [simple_task("hangs", timeout_seconds=2)])
        assert proc.returncode == 0, proc.stderr
        case = next(c for _, _, c in all_cases(report))
        first = case["attempts"][0]
        assert first["run"]["returncode"] == 124 and first["run"]["timed_out"] is True
        assert first["run"]["stdout"] == "partial\n", "partial stdout must survive the kill"
        assert first["source_code"].startswith("//! print partial"), "the source must be kept"
        assert case["generated_ok"] is True
        assert case["attempt_count"] == 2, "a repair round is issued after a timeout"
        assert case["failure_fingerprint"] == "timeout:hangs", case["failure_fingerprint"]
        prompts = [json.loads(x) for x in log.read_text().splitlines()]
        assert [p["kind"] for p in prompts] == ["initial", "repair"]
        assert "your program exceeded 2 s" in prompts[1]["prompt"]
        assert "partial" in prompts[1]["prompt"]
        # rerun_nogen_cases.py re-rolls provider events only; a timeout is a
        # measurement and must be left alone.
        spec = importlib.util.spec_from_file_location("rerun_nogen_cases", BENCH_DIR / "rerun_nogen_cases.py")
        rerun = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(rerun)
        board = tmp / "board"
        board.mkdir()
        (board / "scripted_simple.json").write_text(json.dumps(report))
        assert rerun.find_nogen(board) == []
        assert rerun.find_nogen(board, include_truncated=True) == []


def test_real_aether_infinite_loop_times_out():
    binary = real_aether_bin()
    task = adb.Task(task_id="spin", title="spin", prompt="", expected_stdout="", timeout_seconds=2)
    source = "fn main() -> Void {\n    let i: Int = 0;\n    loop i >= 0 {\n        i = i + 1;\n    }\n    ret;\n}\n"
    run = adb.compile_and_run(task, source, adb.argparse.Namespace(aether_bin=binary, sandbox_deny="net,proc"))
    assert run["returncode"] == 124 and run["timed_out"] is True, run
    assert "diagnostics_timed_out" not in run, "the diagnostics rerun is skipped after a timeout"


def test_compile_error_stderr_and_fingerprint_carry_no_temp_path():
    with workdir() as tmp:
        plan = {"initial": "not a directive program\n"}
        proc, report = scripted_run(tmp, plan, [], [simple_task("broken")])
        assert proc.returncode == 0, proc.stderr
        case = next(c for _, _, c in all_cases(report))
        assert case["run"]["stderr"].startswith("broken.aether:1: [SYN-001]"), case["run"]["stderr"]
        assert "-doc-bench-" not in json.dumps(case)


def test_provider_error_in_a_repair_round_keeps_the_first_attempt():
    with workdir() as tmp:
        plan = {"initial": "//! print wrong\n", "fail_on": "repair"}
        proc, report = scripted_run(tmp, plan, ["--repair-attempts", "2"], [simple_task("t1")])
        assert proc.returncode in (0, 3), proc.stderr
        case = next(c for _, _, c in all_cases(report))
        assert len(case["attempts"]) == 2, case["attempts"]
        assert case["attempts"][0]["source_code"] == "//! print wrong"
        assert case["attempts"][0]["run"]["stdout"] == "wrong\n"
        assert case["attempts"][1]["generated_ok"] is False
        assert "command provider failed" in case["attempts"][1]["generation_error"]



# --------------------------------------------------------------------------- #
# W1-07: repair prompt -- bounded full source, a window round the cited line
# --------------------------------------------------------------------------- #


def _long_program(lines: int = 400, width: int = 30) -> str:
    return "\n".join(f"    let v{i:04d}: Int = {i};".ljust(width) for i in range(1, lines + 1)) + "\n"


def test_long_source_window_contains_the_cited_line():
    source = _long_program()
    assert len(source) > 10000
    run = {"returncode": 1, "stdout": "", "stderr": "", "diagnostics": [
        {"severity": "error", "code": "TYPE-001", "line": 300, "message": "bad"}]}
    feedback = adb.build_repair_feedback(source, run, source_limit=8000, feedback_limit=1200)
    shown = feedback["previous_source"]
    assert "let v0300: Int = 300;" in shown
    assert "let v0280: Int = 280;" in shown and "let v0320: Int = 320;" in shown
    assert "let v0001: Int = 1;" in shown and "let v0400: Int = 400;" in shown
    assert "lines omitted" in shown
    assert len(shown) <= 8000
    assert feedback["meta"]["source_truncated"] is True and feedback["meta"]["cited_line"] == 300
    # The repair prompt carries it, and the cited line is found from stderr too.
    stderr_run = {"returncode": 1, "stdout": "", "stderr": "t.aether:300: [TYPE-001] bad\n", "diagnostics": None}
    assert adb.cited_source_line(stderr_run) == 300
    small = adb.build_repair_feedback("fn main() -> Void { ret; }\n", run)
    assert small["meta"]["source_truncated"] is False


def test_warning_flood_collapses_to_one_line():
    flood = "t.aether:1: warning: [NARROW-001] narrowing\n" * 1024 + "t.aether:9: [SCOPE-001] identifier 'x' not in scope.\n"
    feedback = adb.build_repair_feedback("src", {"returncode": 1, "stdout": "", "stderr": flood, "diagnostics": None})
    stderr = feedback["observed_stderr"]
    assert "[repeated 1024 times]" in stderr
    assert stderr.count("NARROW-001") == 1
    assert "SCOPE-001" in stderr, "the coded error must survive the cap"
    assert feedback["meta"]["stderr_collapsed"] is True


def test_repair_attempt_records_truncation_end_to_end():
    with workdir() as tmp:
        log = tmp / "prompts.jsonl"
        long_source = "".join(f"// filler line {i}\n" for i in range(1, 500))  # >8K chars, no directives
        plan = {"initial": long_source, "repair": "//! print ok\n", "prompt_log": str(log)}
        proc, report = scripted_run(tmp, plan, ["--repair-attempts", "1"], [simple_task("big")])
        assert proc.returncode == 0, proc.stderr
        case = next(c for _, _, c in all_cases(report))
        repair = case["attempts"][1]
        assert repair["source_truncated"] is True and repair["source_cap"] == 8000
        assert "stderr_collapsed" in repair
        prompt = json.loads(log.read_text().splitlines()[1])["prompt"]
        assert "lines omitted" in prompt
        assert case["run"]["exact_stdout_match"] is True


# --------------------------------------------------------------------------- #
# W1-08: the context guard counts output and measured tokens
# --------------------------------------------------------------------------- #

# Synthetic guides sized like the real tiers in measured tokens (~29K full,
# ~15.9K medium, ~11.9K small). The filler is sized by the harness's own
# counter, so the tiers measure the same under tiktoken o200k (one token per
# "word ") and under the chars/3.4 fallback (about 1.47 tokens per "word ").
GUIDE_TOKENS = {"full": 29000, "medium": 15913, "small": 11898}


def _synthetic_guides(tmp: pathlib.Path) -> dict:
    sample_words = 1000
    tokens_per_word = adb.count_prompt_tokens("word " * sample_words)[0] / sample_words
    variants = {}
    for name, tokens in GUIDE_TOKENS.items():
        path = tmp / f"{name}.md"
        words = int(tokens / tokens_per_word)
        path.write_text(f"*Guide version: 2026-09-05-1*\n" + ("word " * words), encoding="utf-8")
        variants[name] = path
    variants["none"] = None
    return variants


def test_context_guard_clamps_a_32k_request_and_records_it():
    with workdir() as tmp:
        guides = _synthetic_guides(tmp)
        log = tmp / "prompts.jsonl"
        plan = {"initial": "//! print ok\n", "prompt_log": str(log)}
        script = tmp / "scripted_model.py"
        script.write_text(SCRIPTED_MODEL, encoding="utf-8")
        manifest = write_json(tmp / "tasks.json", {"version": "t", "tasks": [simple_task("t1")]})
        dest = mock_destination("q32k", model_script=script, prompt_context_limit=32768, max_output_tokens=24000)
        proc, report = fake_run(tmp, ["--doc", f"medium={guides['medium']}"], tasks=manifest,
                                destinations=[dest], env={"SCRIPTED_MODEL_PLAN": json.dumps(plan)})
        assert proc.returncode == 0, proc.stderr
        case = next(c for _, _, c in all_cases(report))
        fit = case["attempts"][0]["context_fit"]
        assert fit["context_limit"] == 32768 and fit["context_source"] == "config"
        assert fit["clamped"] is True
        assert fit["max_tokens_sent"] == 32768 - fit["prompt_tokens_measured"] - 512
        assert 14000 < fit["max_tokens_sent"] < 18000, fit
        assert case["attempts"][0]["request"]["max_tokens"] == fit["max_tokens_sent"]
        sent = json.loads(log.read_text().splitlines()[0])["max_tokens"]
        assert sent == str(fit["max_tokens_sent"]), "the clamp must reach the request"
        assert report["destinations"][0]["variants"][0]["doc_tokens_o200k"] is None or \
            report["destinations"][0]["variants"][0]["doc_tokens_o200k"] > 10000


def test_context_overflow_is_not_sent_blind():
    with workdir() as tmp:
        guides = _synthetic_guides(tmp)
        log = tmp / "prompts.jsonl"
        plan = {"initial": "//! print ok\n", "prompt_log": str(log)}
        script = tmp / "scripted_model.py"
        script.write_text(SCRIPTED_MODEL, encoding="utf-8")
        manifest = write_json(tmp / "tasks.json", {"version": "t", "tasks": [simple_task("t1")]})
        dest = mock_destination("q8k", model_script=script, prompt_context_limit=8192, max_output_tokens=4000)
        proc, report = fake_run(tmp, ["--doc", f"small={guides['small']}"], tasks=manifest,
                                destinations=[dest], env={"SCRIPTED_MODEL_PLAN": json.dumps(plan)})
        case = next(c for _, _, c in all_cases(report))
        assert case["attempts"][0]["not_sent"] == "context_overflow"
        assert "context_overflow" in case["attempts"][0]["generation_error"]
        assert not log.exists(), "the model must not be called"


def test_token_counting_and_context_detection_paths():
    calls = []

    def fake_post(url, body, api_key, **kwargs):
        calls.append(url)
        return {"tokens": list(range(37))}

    def fake_get(url, api_key):
        if url.endswith("/v1/models"):
            return {"data": [{"id": "m", "max_model_len": 32768}]}
        raise RuntimeError("404")

    saved = (adb.http_json_request, adb.http_json_get)
    adb.http_json_request, adb.http_json_get = fake_post, fake_get
    try:
        local = adb.Destination(destination_id="vllm-x", kind="openai_chat_completions", model="m",
                                base_url="http://host-9:8000/v1")
        assert adb.count_prompt_tokens("hello world", local) == (37, "provider_tokenize:llama_cpp")
        assert calls == ["http://host-9:8000/tokenize"]
        assert adb.resolve_context_limit(local) == (32768, "models_api")
        cloud = adb.Destination(destination_id="cloud-x", kind="openai_chat_completions", model="m",
                                base_url="https://api.example.com/v1")
        count, method = adb.count_prompt_tokens("x" * 340, cloud)
        assert method in ("tiktoken_o200k", "chars_div_3.4") and calls == ["http://host-9:8000/tokenize"]
        if method == "chars_div_3.4":
            assert count == 100
        assert adb.resolve_context_limit(cloud) == (None, None)
        assert adb.context_limit_required(local) and not adb.context_limit_required(cloud)
        assert adb.context_limit_required(adb.Destination(destination_id="t", kind="tra_queue"))
        assert not adb.context_limit_required(adb.Destination(destination_id="c", kind="command"))
    finally:
        adb.http_json_request, adb.http_json_get = saved


def test_unknown_context_on_a_self_hosted_destination_is_refused():
    def fail_get(url, api_key):
        raise RuntimeError("unreachable")

    with workdir() as tmp:
        config = write_json(tmp / "d.json", {"destinations": [
            {"id": "lane", "type": "openai_chat_completions", "model": "m", "base_url": "http://127.0.0.1:9/v1"}]})
        # In-process so no socket is opened: the detector is stubbed to fail.
        saved = adb.http_json_get
        adb.http_json_get = fail_get
        try:
            try:
                adb.main(["--tasks", str(SMOKE_TASKS), "--destinations-config", str(config), "--docs", "none",
                          "--aether-bin", str(FAKE_AETHER), "--allow-skew", "--preflight-only"])
            except SystemExit as exc:
                assert "prompt_context_limit" in str(exc), exc
            else:
                raise AssertionError("an unknown self-hosted context must be refused")
        finally:
            adb.http_json_get = saved


def test_prompt_token_gap_is_recorded():
    attempt = {"usage": {"prompt_tokens": 1000}, "context_fit": {"prompt_tokens_measured": 1100,
                                                                 "prompt_tokens_method": "chars_div_3.4"}}
    adb.record_prompt_token_gap(attempt, adb.Destination(destination_id="gap", kind="command"))
    assert attempt["prompt_token_gap"] == 0.1


def test_miner_routes_by_measured_fit():
    sys.path.insert(0, str(REPO_ROOT / "tools"))
    import aether_idea_miner as miner

    with workdir() as tmp:
        guides = _synthetic_guides(tmp)

        def prompt_for(name, text):
            return miner.build_generation_prompt(guide_name=name, guide_text=text, n_programs=5, avoid_intents=[])

        def pick(context, output):
            dest = adb.Destination(destination_id=f"m{context}", kind="command",
                                   prompt_context_limit=context, max_output_tokens=output)
            return miner.choose_guide_name(dest, "auto", None, guides, prompt_for_guide=prompt_for)

        assert pick(32768, 8000) == "medium"
        assert pick(8192, 2000) is None, "small (~11.9K) cannot fit 8K; never route it there"
        assert pick(131072, 8000) == "full"
        assert pick(24576, 8000) == "small"


# --------------------------------------------------------------------------- #
# W1-09: FA/FX, thesis failure classes, CIs, infra separation
# --------------------------------------------------------------------------- #


def _case(task_id, first_run, final_run=None, repeat=0, **first_extra):
    first = {"generated_ok": True, "source_code": "src", "run": first_run, **first_extra}
    attempts = [first] + ([{"generated_ok": True, "source_code": "src2", "run": final_run}] if final_run else [])
    final = attempts[-1]
    return {"task_id": task_id, "repeat_index": repeat, "attempts": attempts,
            "generated_ok": final["generated_ok"], "run": final["run"],
            "resolved_after_repair": bool(final_run and final_run["exact_stdout_match"])}


def _r(rc=0, exact=False, stdout="", stderr="", **extra):
    return {"returncode": rc, "exact_stdout_match": exact, "stdout": stdout, "stderr": stderr, **extra}


def test_summary_classifies_first_attempt_failures():
    results = [
        _case("a", _r(exact=True)),                                       # pass
        _case("b", _r(rc=0, stdout="wrong\n")),                           # silent_wrong
        _case("c", _r(rc=124, timed_out=True), _r(exact=True)),           # crash_hang, fixed
        _case("d", _r(rc=139)),                                           # crash_hang (signal)
        _case("e", _r(rc=1, stderr="t.aether:3: [FX-001] needs fx\n"), _r(exact=True)),  # coded
        _case("f", _r(rc=1, stderr="Runtime Error: boom\n")),            # uncoded
        _case("i", _r(rc=1, stderr="[CON-001] Aether @post failed in g\n")),  # contract_violation
        _case("g", _r(rc=1, stderr="", diagnostics=[{"code": "SCOPE-001"}])),  # coded via diagnostics
        _case("h", _r(rc=3, stdout="x\n", expected_returncode=3)),        # silent_wrong at expected rc
    ]
    summary = adb.summarize(results)
    assert summary["first_attempt_classes"] == {
        "pass": 1, "silent_wrong": 2, "crash_hang": 2, "no_answer": 0, "contract_violation": 1,
        "uncoded_error": 1, "coded_error": 2, "infra_failed": 0, "not_sent": 0,
    }, summary["first_attempt_classes"]
    assert summary["first_attempt_exact"] == 1 and summary["final_exact"] == 3
    lo, hi = summary["fa_ci95"]
    assert 0 < lo < 0.125 < hi < 0.6, summary["fa_ci95"]
    assert summary["headline_ok"] is True


def test_summary_majority_flaky_and_wilson():
    results = [_case("t", _r(exact=True), repeat=0), _case("t", _r(rc=0, stdout="no"), repeat=1),
               _case("t", _r(exact=True), repeat=2), _case("u", _r(exact=True), repeat=0)]
    summary = adb.summarize(results)
    assert summary["task_majority_fa"] == 2 and summary["tasks"] == 2
    assert summary["flaky_fa"] == ["t"]
    assert summary["per_task"]["t"] == {"repeats": 3, "fa_passes": 2, "fx_passes": 2}
    assert summary["per_task_first_attempt_classes"]["t"] == {"pass": 2, "silent_wrong": 1}
    assert adb.wilson_interval(15, 15) == [0.7961, 1.0]
    assert adb.wilson_interval(0, 0) is None


def test_infra_failures_stay_in_the_denominator_and_block_the_headline():
    infra = {"task_id": "z", "repeat_index": 0, "generated_ok": False, "infra_failed": True,
             "infra_kind": "rate_limited", "generation_error": "HTTP API error 429: slow down",
             "attempts": [{"generated_ok": False, "infra_failed": True, "infra_kind": "rate_limited",
                           "run": _r(rc=-1)}], "run": _r(rc=-1)}
    legacy = {"task_id": "y", "generated_ok": False, "generation_error": "HTTP API error 402: insufficient_quota",
              "attempts": [], "run": _r(rc=-1)}
    summary = adb.summarize([_case("a", _r(exact=True)), infra, legacy])
    assert summary["total_cases"] == 3, "never dropped from the denominator"
    assert summary["infra_failed"] == 2 and summary["headline_ok"] is False
    assert summary["first_attempt_classes"]["infra_failed"] == 2
    assert "HEADLINE WITHHELD" in adb.headline_line(summary)
    for message, kind in (("HTTP API error 429: x", "rate_limited"), ("insufficient_quota", "quota"),
                          ("RESOURCE_EXHAUSTED", "quota"), ("HTTP API error 503: x", "http_5xx"),
                          ("provider request exceeded 900 seconds", "provider_timeout"),
                          ("HTTP API request failed: [Errno 61] Connection refused", "transport")):
        assert adb.classify_infra_failure(message) == kind, message
    assert adb.classify_infra_failure("t.aether:3: [FX-001] boom") is None


def test_infra_failure_exits_3_and_rerun_nogen_cases_measures_it():
    with workdir() as tmp:
        plan = {"initial": "//! print ok\n", "fail_first_n": 1, "counter": str(tmp / "count")}
        proc, report = scripted_run(tmp, plan, [], [simple_task("t1"), simple_task("t2")])
        assert proc.returncode == 3, (proc.returncode, proc.stderr)
        assert "no headline" in proc.stderr
        variant = report["destinations"][0]["variants"][0]
        assert variant["summary"]["infra_failed"] == 1 and variant["summary"]["total_cases"] == 2
        bad = [c for c in variant["results"] if c.get("infra_failed")]
        assert bad and bad[0]["infra_kind"] == "rate_limited"
        rerun = run_harness(["--report", str(tmp / "report.json"), "--apply"],
                            env={"MOCK_MODEL_FAKE_PROGRAMS": "1",
                                 "SCRIPTED_MODEL_PLAN": json.dumps(plan)},
                            script=BENCH_DIR / "rerun_nogen_cases.py")
        assert rerun.returncode == 0, rerun.stdout + rerun.stderr
        patched = json.loads((tmp / "report.json").read_text())
        variant = patched["destinations"][0]["variants"][0]
        assert variant["summary"]["infra_failed"] == 0 and variant["summary"]["headline_ok"] is True
        assert variant["summary"]["final_exact"] == 2
        fixed = [c for c in variant["results"] if c.get("rerun_of_infra_failure")]
        assert len(fixed) == 1 and fixed[0]["task_id"] == bad[0]["task_id"]


def test_finish_reason_is_stored_on_each_attempt():
    def fake_request(url, body, api_key, **kwargs):
        return {"choices": [{"message": {"content": "x"}, "finish_reason": "length"}]}

    original = adb.http_json_request
    adb.http_json_request = fake_request
    try:
        dest = adb.Destination(destination_id="l", kind="openai_chat_completions", model="m",
                               base_url="https://h/v1")
        out = adb.invoke_openai_chat_completions("p", dest)
    finally:
        adb.http_json_request = original
    assert out["finish_reason"] == "length"


def test_resummarize_ds4_board_reproduces_15_of_15_with_a_ci():
    path = BENCH_DIR / "results" / "local_tiers_20260811" / "high-ds4__tasks_frontier.json"
    proc = run_harness(["--resummarize", str(path)])
    assert proc.returncode == 0, proc.stderr
    assert "FA 15/15" in proc.stdout and "FX 15/15" in proc.stdout and "[79.6-100.0%]" in proc.stdout, proc.stdout


def test_paired_bootstrap_non_inferiority():
    import importlib.util

    spec = importlib.util.spec_from_file_location("sfm", BENCH_DIR / "summarize_full_vs_medium.py")
    sfm = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(sfm)

    def report(full_pass, medium_pass):
        def variant(name, passes):
            return {"doc_name": name, "results": [
                {"task_id": f"t{i}", "run": {"exact_stdout_match": ok},
                 "attempts": [{"run": {"exact_stdout_match": ok}}]} for i, ok in enumerate(passes)]}
        return {"destinations": [{"variants": [variant("full", full_pass), variant("medium", medium_pass)]}]}

    equal = {("m", "simple"): report([True] * 30, [True] * 30)}
    mean, lo, hi = sfm.bootstrap_ci(sfm.paired_differences(equal, "fa"), 500, 1)
    assert mean == 0 and lo == 0 and hi == 0
    worse = {("m", "simple"): report([True] * 30, [True] * 20 + [False] * 10)}
    mean, lo, hi = sfm.bootstrap_ci(sfm.paired_differences(worse, "fx"), 500, 1)
    assert round(mean, 1) == -33.3 and hi < -3, (mean, lo, hi)


# --------------------------------------------------------------------------- #
# W1-21: expected exit code, stdin, hidden expected stdout
# --------------------------------------------------------------------------- #


def test_hidden_prompt_has_no_expected_block_but_repairs_do():
    with workdir() as tmp:
        manifest = write_json(tmp / "traps.json", {"version": "t", "hide_expected_stdout": True, "tasks": [
            simple_task("trap", expected="SECRET-OUTPUT\n", prompt="Print the secret word, then a newline."),
            simple_task("shown", expected="VISIBLE\n", hide_expected_stdout=False)]})
        tasks = {t.task_id: t for t in adb.load_tasks(manifest)}
    trap, shown = tasks["trap"], tasks["shown"]
    assert trap.hide_expected_stdout and not shown.hide_expected_stdout
    prompt = adb.build_prompt("medium", "guide", trap)
    assert "Expected stdout" not in prompt and "SECRET-OUTPUT" not in prompt
    assert "the output the task specifies" in prompt
    assert prompt.rstrip().endswith("\n        Aether source:") or prompt.rstrip().endswith("\nAether source:")
    assert "        Aether source:" not in prompt.replace("\n        Aether source:", "")
    assert "VISIBLE" in adb.build_prompt("medium", "guide", shown)
    repair = adb.build_repair_prompt(doc_name="medium", doc_text="g", task=trap, previous_source="s",
                                     attempt_number=1, failure_summary="f", observed_stdout="o", observed_stderr="")
    assert "Expected stdout:" in repair and "SECRET-OUTPUT" in repair, "repairs show it (D37a option b)"
    batch = adb.build_batch_prompt("medium", "guide", [trap, shown])
    assert "SECRET-OUTPUT" not in batch and "VISIBLE" in batch
    for builder in (adb.build_python_prompt, adb.build_rust_prompt):
        assert "SECRET-OUTPUT" not in builder(trap)


# The trap and scale suites were built on the W1-21 fields (hidden expected,
# exit status, stdin); every suite before them keeps its prompts byte for byte.
NEW_SCHEMA_SUITES = {"tasks_traps.json", "tasks_scale.json"}


def test_existing_suites_keep_their_prompts():
    for path in sorted(BENCH_DIR.glob("*tasks*.json")):
        if path.name in NEW_SCHEMA_SUITES:
            continue
        for task in adb.load_tasks(path):
            assert not task.hide_expected_stdout and task.expected_returncode == 0 and task.stdin is None, task.task_id
            assert task.expected_stdout in adb.build_prompt("medium", "g", task)


def test_expected_returncode_task_passes_with_exit_3():
    with workdir() as tmp:
        task = simple_task("halts", expected="bye\n", expected_returncode=3)
        plan = {"initial": "//! print bye\n//! exit 3\n"}
        proc, report = scripted_run(tmp, plan, [], [task])
        assert proc.returncode == 0, proc.stderr
        case = next(c for _, _, c in all_cases(report))
        assert case["run"]["returncode"] == 3 and case["run"]["exact_stdout_match"] is True
        assert report["destinations"][0]["variants"][0]["summary"]["fa_rate"] == 1.0
        status = adb.Task(task_id="halts", title="t", prompt="p", expected_stdout="bye\n", expected_returncode=3)
        assert "Expected exit status:" in adb.build_prompt("none", "", status)
        summary = adb.derive_failure_summary(True, {"returncode": 0, "stdout": "bye\n", "expected_returncode": 3},
                                             expected_stdout="bye\n")
        assert summary.startswith("exit_status_mismatch: the task requires exit status 3")


def test_real_aether_halt_3_passes_an_rc_3_task():
    binary = real_aether_bin()
    task = adb.Task(task_id="halts", title="t", prompt="", expected_stdout="bye\n", expected_returncode=3)
    source = 'fn main() -> Void {\n    fx {\n        println("bye");\n        halt(3);\n    }\n}\n'
    # Since language 2026-10-21-3 --deny no longer gates halt and exit, so an
    # exit-status task passes under the bench's default --deny net,proc too
    # (tests/fx/sandbox keeps a denied task_spawn as the proc-class control).
    for deny in ("net,proc", "net"):
        run = adb.compile_and_run(task, source, adb.argparse.Namespace(aether_bin=binary, sandbox_deny=deny))
        assert run["returncode"] == 3 and run["exact_stdout_match"] is True, (deny, run)


def test_stdin_task_reads_three_lines():
    with workdir() as tmp:
        task = simple_task("filter", expected="lines=3\n", stdin="one\ntwo\nthree\n")
        proc, report = scripted_run(tmp, {"initial": "//! count-stdin\n"}, [], [task])
        assert proc.returncode == 0, proc.stderr
        assert next(c for _, _, c in all_cases(report))["run"]["exact_stdout_match"] is True
    from_file = adb.Task(task_id="f", title="f", prompt="", expected_stdout="three|two|one\n",
                         files={"in.txt": "one\ntwo\nthree\n"}, stdin={"file": "in.txt"})
    with repo_programs_baseline():
        py = adb.run_python_task(from_file, "import sys\nprint('|'.join(reversed(sys.stdin.read().split())))\n")
    assert py["exact_stdout_match"] is True, py


def test_real_aether_reads_three_stdin_lines():
    binary = real_aether_bin()
    task = adb.Task(task_id="rd", title="t", prompt="", expected_stdout="three|two|one\n", stdin="one\ntwo\nthree\n")
    source = ('fn main() -> Void {\n    let a: Text = "";\n    let b: Text = "";\n    let c: Text = "";\n'
              '    fx {\n        a = read_line();\n        b = read_line();\n        c = read_line();\n'
              '        println(c, "|", b, "|", a);\n    }\n}\n')
    run = adb.compile_and_run(task, source, adb.argparse.Namespace(aether_bin=binary, sandbox_deny="net,proc"))
    assert run["returncode"] == 0 and run["exact_stdout_match"] is True, run


# --------------------------------------------------------------------------- #
# W6-03: severity-aware failure summary and fingerprint
# --------------------------------------------------------------------------- #

SCOPE_ERROR = {"severity": "error", "phase": "semantic", "kind": "scope", "code": "SCOPE-001",
               "file": "w.aether", "line": 6, "message": "identifier 'printn' not in scope."}
# --diagnostics-json for a PREC-001 warning ahead of the error, as today's rea
# emits it (captured from the 2026-10-06-1 binary) ...
WARNING_FIRST_TODAY = [
    {"severity": "error", "phase": "compile", "kind": "generic", "code": None, "file": "w.aether", "line": 4,
     "message": "warning: [PREC-001] Aether precedence warning: '&' binds looser than '==', so this parses as "
                "`a & (b == c)` and produces an Int, not a Bool."},
    SCOPE_ERROR,
]
# ... and as it will once rea parses "warning: [CODE]" (W6-15).
WARNING_FIRST_W615 = [
    {"severity": "warning", "phase": "compile", "kind": "precedence", "code": "PREC-001", "file": "w.aether",
     "line": 4, "message": "Aether precedence warning: '&' binds looser than '=='."},
    SCOPE_ERROR,
]


def test_warning_first_diagnostics_summarise_the_error():
    for fixture in (WARNING_FIRST_TODAY, WARNING_FIRST_W615):
        run = {"returncode": 1, "stdout": "", "stderr": "", "diagnostics": fixture}
        assert adb.derive_failure_summary(True, run) == "SCOPE-001: identifier 'printn' not in scope."
        assert adb.derive_failure_fingerprint({"generated_ok": True, "run": run}) == "run_error_code:SCOPE-001"
        assert adb.cited_source_line(run) == 6
    # A warnings-only list still falls back to the first record.
    only = {"returncode": 1, "stdout": "", "stderr": "", "diagnostics": WARNING_FIRST_W615[:1]}
    assert adb.derive_failure_summary(True, only).startswith("PREC-001")


def test_miner_primary_diagnostic_skips_warnings():
    sys.path.insert(0, str(REPO_ROOT / "tools"))
    import aether_idea_miner as miner

    for fixture in (WARNING_FIRST_TODAY, WARNING_FIRST_W615):
        f = miner.analyze_failure("1\n2\n3\n4\n5\nprintn(c);\n", {"returncode": 1, "stdout": "", "stderr": "",
                                                                  "diagnostics": fixture})
        assert f["code"] == "SCOPE-001" and miner.finding_key(f) == "missing:printn", f


def test_real_aether_warning_before_error():
    # A missing `use` is IMP-001, a warning printed before the error it
    # explains. This used `a & b == 2` for a PREC-001 warning until D88 made
    # that shape an error.
    binary = real_aether_bin()
    task = adb.Task(task_id="w", title="w", prompt="", expected_stdout="")
    source = ("use \"missing_helpers\";\n\nfn main() -> Void {\n    let c: Int = 2;\n"
              "    fx {\n        printn(c);\n    }\n}\n")
    run = adb.compile_and_run(task, source, adb.argparse.Namespace(aether_bin=binary, sandbox_deny="net,proc"))
    assert run["diagnostics"] and "IMP-001" in json.dumps(run["diagnostics"][0]), run["diagnostics"]
    assert adb.derive_failure_summary(True, run) == "SCOPE-001: identifier 'printn' not in scope."
    assert adb.derive_failure_fingerprint({"generated_ok": True, "run": run}) == "run_error_code:SCOPE-001"


# --------------------------------------------------------------------------- #
# W1-10: the oracle lap
# --------------------------------------------------------------------------- #


def test_sliding_window_expected_matches_a_python_reference():
    task = next(t for t in json.loads((BENCH_DIR / "tasks_frontier_algo.json").read_text())["tasks"]
                if t["id"] == "algo_sliding_window_max")
    xs, k = [1, 3, -1, -3, 5, 3, 6, 7], 3
    maxes = [max(xs[i:i + k]) for i in range(len(xs) - k + 1)]
    python_expected = "maxes:" + "".join(f" {m}" for m in maxes) + f"\nwindows={len(maxes)}\n"
    assert python_expected == "maxes: 3 3 5 5 6 7\nwindows=6\n"
    assert task["expected_stdout"] == python_expected
    assert "loop t in 0..pending" in task["reference_solution"], "the reference must hoist the bound"
    assert json.loads((BENCH_DIR / "tasks_frontier_algo.json").read_text())["version"] != "2026-08-10-1"


def test_list_tasks_works_on_all_16_manifests():
    manifests = sorted(BENCH_DIR.glob("*tasks*.json"))
    assert len(manifests) == 16, [m.name for m in manifests]
    for manifest in manifests:
        proc = run_harness(["--tasks", str(manifest), "--list-tasks"])
        assert proc.returncode == 0 and proc.stdout.strip(), (manifest.name, proc.stderr)
    assert adb.DEFAULT_TASKS.name == "tasks_v2_pos.json"
    ids = [t.task_id for t in adb.load_tasks(BENCH_DIR / "tasks_v2.json")]
    assert "effect_boundary_reject" not in ids, "should_fail entries are not tasks"
    assert "module_toon_report" not in [t.task_id for t in adb.load_tasks(BENCH_DIR / "tasks.json")], "D37c"


def test_oracle_lint_only_needs_no_binary():
    proc = run_harness(["--lint-only"], script=REPO_ROOT / "tools" / "aether_oracle_check.py")
    assert proc.returncode == 0, proc.stdout + proc.stderr
    assert "16 manifests, 0 problem(s)" in proc.stdout


_ORACLE_LAP: dict = {}


def _oracle_lap() -> dict:
    """One default oracle lap on the real binary, shared by the two tests below:
    the process, its report, and the user-mode CPU seconds its process tree used."""
    if not _ORACLE_LAP:
        import resource

        binary = real_aether_bin()
        with workdir() as tmp:
            out = tmp / "oracle.json"
            before = resource.getrusage(resource.RUSAGE_CHILDREN).ru_utime
            # The timeout only ends a hang. It is far above any wall time a busy
            # machine has shown (121 s), so load cannot fail the lap.
            proc = run_harness(["--aether-bin", str(binary), "--quiet", "--report-json", str(out)],
                               script=REPO_ROOT / "tools" / "aether_oracle_check.py", timeout=1800)
            user = resource.getrusage(resource.RUSAGE_CHILDREN).ru_utime - before
            _ORACLE_LAP.update(proc=proc, user_cpu_seconds=user,
                               report=json.loads(out.read_text()) if out.exists() else None)
    return _ORACLE_LAP


def test_oracle_check_passes_on_the_real_binary():
    lap = _oracle_lap()
    proc, report = lap["proc"], lap["report"]
    assert proc.returncode == 0, proc.stdout + proc.stderr
    assert report["references_passed"] == report["references_total"] == 328
    assert report["python_references_passed"] == report["python_references_total"] == PY_CHECKED
    assert report["board_agreement"]["agreeing"] == report["board_agreement"]["tasks"] == 114
    assert sum(n["ok"] for n in report["negatives"]) == len(report["negatives"]) == 4
    assert report["sandbox_probe"]["ok"] is True


def test_oracle_check_stays_quick_on_the_real_binary():
    # The target is under 10 s of wall time on an idle Release build, but wall
    # time measures the machine as much as the lap: on one loaded laptop the same
    # lap took 48 to 121 s. The user-mode CPU its processes burn does not move
    # with load (20-22 s across those runs, also beside 20 busy loops), and it is
    # what a slow reference adds: with the scale suite let into the default lap
    # it is 276 s. So the limit is on that, with room for a slower machine or an
    # -O0 build; the wall time is reported, not judged.
    lap = _oracle_lap()
    assert lap["report"] is not None, lap["proc"].stdout + lap["proc"].stderr
    elapsed = lap["report"]["elapsed_seconds"]
    if elapsed >= 10:
        print(f"note: oracle check took {elapsed:.1f} s of wall time (target < 10 s idle), "
              f"{lap['user_cpu_seconds']:.1f} s of user CPU")
    assert lap["user_cpu_seconds"] < 120, (lap["user_cpu_seconds"], elapsed)


def test_harness_preflight_aborts_on_a_broken_reference():
    with workdir() as tmp:
        good = simple_task("good", reference_solution="//! print ok\n")
        broken = simple_task("broken", reference_solution="//! print WRONG\n")
        plan = {"initial": "//! print ok\n"}
        proc, report = scripted_run(tmp, plan, [], [good, broken])
        assert proc.returncode != 0 and "oracle pre-flight failed" in proc.stderr, proc.stderr
        assert "broken" in proc.stderr and report is None
        proc, report = scripted_run(tmp, plan, ["--allow-broken-oracle"], [good, broken])
        assert proc.returncode == 0, proc.stderr
        assert report["oracle"]["broken"] == ["broken"] and report["oracle"]["sandbox_probe"]["ok"] is True
        oracle = {c["task_id"]: c["oracle_ok"] for _, _, c in all_cases(report)}
        assert oracle == {"good": True, "broken": False}


# --------------------------------------------------------------------------- #
# W1-11: an independent oracle for every board task
# --------------------------------------------------------------------------- #

# Python references run once per manifest that carries the task id: the 114
# board tasks, the traps, and the ids tasks.json / tasks_v2*.json / tasks_hard /
# smoke share (identical tasks), and the 1.1/1.2 feature suite -- the default
# lap skips the scale suite.
PY_CHECKED = 334


def test_every_board_task_has_both_references():
    import aether_oracle_check as oracle_check

    count = 0
    for name in oracle_check.BOARD_MANIFESTS:
        for task in adb.load_tasks(BENCH_DIR / name):
            count += 1
            assert task.reference_solution, (name, task.task_id)
            assert (BENCH_DIR / "py_refs" / f"{task.task_id}.py").is_file(), (name, task.task_id)
    assert count == 114, count
    assert sum(1 for t in adb.load_tasks(BENCH_DIR / "tasks_cs.json") if t.reference_solution) == 19


def test_board_python_references_agree_without_a_compiler():
    import aether_oracle_check as oracle_check

    bad = {}
    for name in oracle_check.BOARD_MANIFESTS:
        with repo_programs_baseline():
            results = oracle_check.check_python_references(adb.load_tasks(BENCH_DIR / name))
        for task_id, result in results.items():
            if not result["ok"]:
                bad[f"{name}:{task_id}"] = result["detail"]
    assert not bad, bad
    ambiguities = json.loads((BENCH_DIR / "py_refs" / "ambiguities.json").read_text())["tasks"]
    assert {a["id"] for a in ambiguities if a["disagreed"]} == {"eligibility_bool_logic", "spec_tokenizer_positions"}


# --------------------------------------------------------------------------- #
# W1-22: the silent-wrong trap suite
# --------------------------------------------------------------------------- #

TRAPS = BENCH_DIR / "tasks_traps.json"


def test_trap_suite_shape():
    raw = json.loads(TRAPS.read_text())
    items = raw["tasks"]
    assert raw["hide_expected_stdout"] is True and raw["version"]
    assert 20 <= len(items) <= 25, len(items)
    for item in items:
        assert item["id"].startswith("trap_"), item["id"]
        trap = item["trap"]
        assert trap["natural_program"] and trap["class"] and trap["fix"], item["id"]
        assert (BENCH_DIR / "py_refs" / f"{item['id']}.py").is_file(), item["id"]
        assert item["reference_solution"], item["id"]
        assert "Expected stdout" not in adb.build_prompt("none", "", adb.load_tasks(TRAPS)[0])
    # At least 70% of the traps are silent rc-0 shapes on the frozen B0/B1 binary.
    frozen = [item["trap"]["observed"]["2026-10-06-1"] for item in items]
    assert sum(c == "silent_wrong" for c in frozen) >= 0.7 * len(items), frozen
    assert all(c != "pass" for c in frozen), frozen
    # Every task is hidden on the first attempt.
    assert all(t.hide_expected_stdout for t in adb.load_tasks(TRAPS))


def test_trap_python_references_match_without_a_compiler():
    import aether_oracle_check as oracle_check

    with repo_programs_baseline():
        results = oracle_check.check_python_references(adb.load_tasks(TRAPS))
    assert len(results) == 24 and all(r["ok"] for r in results.values()), \
        {k: v["detail"] for k, v in results.items() if not v["ok"]}


def test_sandbox_sys_dropped_for_an_older_binary():
    # An aether older than the sys class refuses the whole --deny list, so the
    # harness leaves sys out for it; a current one keeps it.
    with workdir() as tmp:
        old = pathlib.Path(tmp) / "old_aether"
        old.write_text("#!/bin/sh\necho \"Error: --deny: unrecognized token in 'sys' (expected io,net).\" >&2\nexit 1\n")
        new = pathlib.Path(tmp) / "new_aether"
        new.write_text("#!/bin/sh\necho 'Aether Compiler Version: x'\n")
        old.chmod(0o755)
        new.chmod(0o755)
        args = adb.argparse.Namespace(sandbox_deny="net,proc,sys", aether_args=[], aether_bin=old)
        assert adb.aether_flags(args) == ["--deny", "net,proc"]
        args.aether_bin = new
        assert adb.aether_flags(args) == ["--deny", "net,proc,sys"]


def test_sandbox_allow_narrows_only_its_own_task():
    args = adb.argparse.Namespace(sandbox_deny="net,proc", aether_args=[])
    plain = adb.Task(task_id="a", title="a", prompt="", expected_stdout="")
    exits = adb.Task(task_id="b", title="b", prompt="", expected_stdout="", expected_returncode=2,
                     sandbox_allow=("proc",))
    assert adb.aether_flags(args, plain) == ["--deny", "net,proc"]
    assert adb.aether_flags(args, exits) == ["--deny", "net"]
    assert adb.aether_flags(args) == ["--deny", "net,proc"]
    task = next(t for t in adb.load_tasks(TRAPS) if t.task_id == "trap_exit_status")
    assert task.sandbox_allow == ("proc",) and task.expected_returncode == 2
    import aether_oracle_check as oracle_check

    with workdir() as tmp:
        bad = write_json(tmp / "tasks_bad.json", {"version": "t", "tasks": [simple_task("x", sandbox_allow=["net"])]})
        assert any("sandbox_allow" in p for p in oracle_check.lint_manifest(bad))


def test_rc0_on_a_failure_status_task_is_silent_wrong():
    # trap_exit_status on 2026-10-06-1: exit(2) returned from the helper, the
    # program carried on and exited 0 -- a success status, wrong result.
    attempt = {"generated_ok": True, "source_code": "x",
               "run": {"returncode": 0, "expected_returncode": 2, "exact_stdout_match": False, "stderr": ""}}
    assert adb.classify_attempt(attempt) == "silent_wrong"
    attempt["run"]["returncode"] = 1
    assert adb.classify_attempt(attempt) == "uncoded_error"


def test_a_broken_contract_is_a_contract_violation():
    # Language 2026-10-15-2: `[CON-001] Aether @pre failed in f` on stderr, rc 1.
    run = {"returncode": 1, "expected_returncode": 0, "exact_stdout_match": False,
           "stdout": "", "stderr": "[CON-001] Aether @pre failed in inc\n"}
    attempt = {"generated_ok": True, "source_code": "x", "run": run}
    assert adb.classify_attempt(attempt) == "contract_violation"
    # Earlier compilers: the same words, uncoded, on stdout after the output so far.
    run.update(stdout="1\nAether @post failed in inc\n", stderr="")
    assert adb.classify_attempt(attempt) == "contract_violation"
    # It said why it stopped, even when its exit status is the one the task expects.
    run.update(expected_returncode=1)
    assert adb.classify_attempt(attempt) == "contract_violation"
    # Via --diagnostics-json.
    run.update(stdout="", diagnostics=[{"code": "CON-001"}])
    assert adb.classify_attempt(attempt) == "contract_violation"
    # A program that printed the words and exited 0 broke nothing.
    run.update(returncode=0, expected_returncode=0, stdout="Aether @pre failed in inc\n", diagnostics=[])
    assert adb.classify_attempt(attempt) == "silent_wrong"
    # Language 2026-12-28-1: the compiler warns of a literal argument a @pre rejects. The call may never run.
    run.update(stdout="wrong\n", diagnostics=[{"code": "CON-001", "severity": "warning"}])
    assert adb.classify_attempt(attempt) == "silent_wrong"
    # Any other coded failure stays coded.
    run.update(returncode=1, stdout="", stderr="t.aether:3: [FX-001] needs fx\n")
    assert adb.classify_attempt(attempt) == "coded_error"


def test_real_aether_trap_programs_match_their_recorded_classes():
    binary = real_aether_bin()
    version, _ = adb.capture_aether_version(binary)
    items = json.loads(TRAPS.read_text())["tasks"]
    if not any(version in (item["trap"].get("observed") or {}) for item in items):
        skip(f"no trap classes recorded for aether {version}")
    import aether_oracle_check as oracle_check

    args = adb.argparse.Namespace(aether_bin=binary, sandbox_deny="net,proc", aether_args=[])
    results = oracle_check.check_traps(TRAPS, args, version)
    drift = {r["id"]: (r["recorded"], r["class"]) for r in results if r["recorded"] != r["class"]}
    assert not drift, drift


# --------------------------------------------------------------------------- #
# W1-23: the performance/scale tier
# --------------------------------------------------------------------------- #

SCALE = BENCH_DIR / "tasks_scale.json"


def test_scale_suite_shape_and_timeouts():
    raw = json.loads(SCALE.read_text())
    items = raw["tasks"]
    assert len(items) == 8 and raw["version"]
    for item in items:
        assert item["id"].startswith("scale_") and item["reference_solution"], item["id"]
        assert (BENCH_DIR / "py_refs" / f"{item['id']}.py").is_file(), item["id"]
        scale = item["scale"]
        assert scale["natural_program"] and scale["stresses"], item["id"]
        ref = max(scale["timing"]["reference_seconds"].values())
        assert item["timeout_seconds"] == max(20, math.ceil(10 * ref)), (item["id"], ref)
    # The instrument has to see the eager-copy / quadratic paths today.
    frozen = [i["scale"]["observed"].get("2026-10-06-1", {}).get("returncode") for i in items]
    assert frozen.count(124) >= 3, frozen
    sizes = {name: len(text) for t in adb.load_tasks(SCALE) for name, text in (t.files or {}).items()}
    assert sizes["orders.json"] > 4_500_000 and sizes["corpus.txt"] >= 100_000, sizes


def test_generated_files_are_deterministic_and_sha_checked():
    sys.path.insert(0, str(BENCH_DIR))
    import scale_inputs

    spec = {"generator": "word_stream", "seed": 3, "words": 50, "keys": 20}
    assert scale_inputs.generate(spec) == scale_inputs.word_stream(3, 50, 20)
    digest = scale_inputs.sha256_text(scale_inputs.generate(spec))
    with workdir() as tmp:
        good = simple_task("g", expected="x\n", generated_files={"w.txt": {**spec, "sha256": digest}})
        bad = simple_task("b", expected="x\n", generated_files={"w.txt": {**spec, "sha256": "0" * 64}})
        tasks = adb.load_tasks(write_json(tmp / "tasks_ok.json", {"version": "t", "tasks": [good]}))
        assert tasks[0].files["w.txt"] == scale_inputs.generate(spec)
        try:
            adb.load_tasks(write_json(tmp / "tasks_bad.json", {"version": "t", "tasks": [bad]}))
        except SystemExit as exc:
            assert "sha256" in str(exc)
        else:
            raise AssertionError("a generated file with the wrong sha256 must not load")
        import aether_oracle_check as oracle_check

        unpinned = simple_task("u", expected="x\n", generated_files={"w.txt": spec})
        problems = oracle_check.lint_manifest(write_json(tmp / "tasks_u.json", {"version": "t", "tasks": [unpinned]}))
        assert any("sha256" in p for p in problems), problems


def test_scale_python_references_match():
    import aether_oracle_check as oracle_check

    with repo_programs_baseline():
        results = oracle_check.check_python_references(adb.load_tasks(SCALE))
    assert len(results) == 8 and all(r["ok"] for r in results.values()), \
        {k: v["detail"] for k, v in results.items() if not v["ok"]}


def test_oracle_default_lap_skips_the_slow_scale_references():
    import aether_oracle_check as oracle_check

    assert "tasks_scale.json" in oracle_check.SLOW_MANIFESTS
    assert SCALE in oracle_check.default_manifests()


def test_replay_task_keeps_sandbox_allow_and_generated_files():
    sys.path.insert(0, str(REPO_ROOT / "tools"))
    import replay_bench

    raw = next(t for t in json.loads(TRAPS.read_text())["tasks"] if t["id"] == "trap_exit_status")
    assert replay_bench.to_task(raw).sandbox_allow == ("proc",)
    raw = next(t for t in json.loads(SCALE.read_text())["tasks"] if t["id"] == "scale_text_scan")
    assert len(replay_bench.to_task(raw).files["corpus.txt"]) >= 100_000
    assert "sandbox_allow" in replay_bench.GRADING_FIELDS and "generated_files" in replay_bench.GRADING_FIELDS


# --------------------------------------------------------------------------- #
# W1-20: first-attempt failure histogram
# --------------------------------------------------------------------------- #

HISTOGRAM = REPO_ROOT / "tools" / "aether_failure_histogram.py"


def _hist_case(task_id: str, rc: int, stdout: str, stderr: str = "", diagnostics=None, timed_out=False,
               exact=False, expected_rc=0, source="fn main() -> Void { ret; }\n") -> dict:
    run = {"returncode": rc, "stdout": stdout, "stderr": stderr, "diagnostics": diagnostics,
           "exact_stdout_match": exact, "timed_out": timed_out, "expected_returncode": expected_rc}
    first = {"generated_ok": True, "source_code": source, "run": run}
    return {"task_id": task_id, "repeat_index": 0, "generated_ok": True, "source_code": source,
            "run": run, "attempts": [first]}


def test_failure_histogram_buckets_first_attempts():
    with workdir() as tmp:
        tasks = write_json(tmp / "tasks_h.json", {"version": "h-1", "tasks": [
            simple_task("num", expected="avg = 3\n"), simple_task("miss", expected="a\nb\nc\n"),
            simple_task("code", expected="x\n"), simple_task("unc", expected="x\n"),
            simple_task("slow", expected="x\n"), simple_task("ok", expected="x\n"),
            simple_task("status", expected="bye\n", expected_returncode=2)]})
        scope = [{"severity": "warning", "code": "PREC-001", "message": "warning: precedence"},
                 {"severity": "error", "code": "SCOPE-001", "message": "identifier 'sum' not in scope", "line": 1}]
        cases = [
            _hist_case("num", 0, "avg = 3.500000\n"), _hist_case("miss", 0, "a\nc\n"),
            _hist_case("code", 1, "", "/tmp/aether-doc-bench-x/code.aether:1: [SCOPE-001] boom", scope),
            _hist_case("unc", 1, "", "/tmp/aether-doc-bench-y/unc.aether:7: Runtime Error: index 12 out of range"),
            _hist_case("slow", 124, "", timed_out=True), _hist_case("ok", 0, "x\n", exact=True),
            _hist_case("status", 0, "bye\n", expected_rc=2),
        ]
        report = {"tasks_file": str(tasks), "aether_version": "2026-10-07-1",
                  "guides": {"medium": {"version": "2026-09-05-1"}},
                  "destinations": [{"destination_id": "d1", "variants": [
                      {"doc_name": "medium", "results": cases}, {"doc_name": "none", "results": cases[:3]}]}]}
        write_json(tmp / "report.json", report)
        out_md, out_json = tmp / "h.md", tmp / "h.json"
        proc = run_harness([str(tmp), "--out-md", str(out_md), "--out-json", str(out_json)], script=HISTOGRAM)
        assert proc.returncode == 0, proc.stderr
        result = json.loads(out_json.read_text())
        medium = next(g for g in result["groups"] if g["variant"] == "medium")
        assert (medium["guide_stamp"], medium["aether_version"], medium["attempts"]) == ("2026-09-05-1", "2026-10-07-1", 7)
        buckets = {(b["class"], b["bucket"]): b["tasks"] for b in medium["buckets"]}
        assert buckets[("silent_wrong", "stdout:numeric_format")] == ["num"], buckets
        assert buckets[("silent_wrong", "stdout:missing_line")] == ["miss"]
        assert buckets[("silent_wrong", "stdout:exit_status")] == ["status"]
        assert buckets[("coded_error", "SCOPE-001")] == ["code"], "the error, not the warning before it"
        assert buckets[("uncoded_error", "uncoded: <path>:N: Runtime Error: index N out of range")] == ["unc"], buckets
        assert buckets[("crash_hang", "timeout")] == ["slow"]
        text = out_md.read_text()
        assert "## medium @ 2026-09-05-1 on aether 2026-10-07-1" in text and "/tmp/" not in text
        proc = run_harness([str(tmp / "report.json"), "--doc", "none", "--by-construct", "--out-json", str(out_json)],
                           script=HISTOGRAM)
        assert proc.returncode == 0, proc.stderr
        none = json.loads(out_json.read_text())["groups"]
        assert [g["variant"] for g in none] == ["none"]
        tags = {b["bucket"] for b in none[0]["buckets"]}
        assert "missing: sum" in tags, tags


FIRST_ATTEMPT_HISTOGRAM = REPO_ROOT / "tools" / "aether_first_attempt_histogram.py"
# Strings that may only ever sit inside the fixture: program text, a held-out task id, codes only held-out or
# unnamed reports carry, and stderr text an uncoded error quotes.
_SEALED_LEAKS = ("SOURCE_MARKER_ZQ", "HELD_SOURCE_ZQ", "held_secret", "unnamed_task", "TOON-001", "ARR-003",
                 "zq_board_marker")


def _write_packed(path: pathlib.Path, payload) -> pathlib.Path:
    import gzip

    path.write_bytes(gzip.compress(json.dumps(payload).encode("utf-8")))
    return path


def _aggregate_fixture(tmp: pathlib.Path) -> None:
    """A board report, a held-out (sealed) report and one naming no tasks file, all packed."""
    board = write_json(tmp / "tasks_board.json", {"version": "b-1", "tasks": [
        simple_task(t, expected="x\n") for t in ("b_fx_second", "b_fx_first", "b_unc", "b_ok")]})
    held = write_json(tmp / "tasks_frontier.json", {"version": "f-1", "tasks": [
        simple_task(t, expected="x\n") for t in ("held_secret_a", "held_secret_b")]})
    source = "// SOURCE_MARKER_ZQ\nfn main() -> Void { ret; }\n"
    err = lambda code, msg: {"severity": "error", "code": code, "message": msg, "line": 1}  # noqa: E731
    cases = [
        _hist_case("b_fx_second", 1, "", "p.aether:1: [SCOPE-001] boom\np.aether:2: [FX-001] effect",
                   [err("SCOPE-001", "boom"), err("FX-001", "effect")], source=source),
        _hist_case("b_fx_first", 1, "", "p.aether:1: [FX-001] effect", [err("FX-001", "effect")], source=source),
        _hist_case("b_unc", 1, "", "p.aether:7: Runtime Error: zq_board_marker is undefined", source=source),
        _hist_case("b_ok", 0, "x\n", exact=True, source=source),
    ]
    held_source = "// HELD_SOURCE_ZQ\nfn main() -> Void { ret; }\n"
    held_cases = [
        _hist_case("held_secret_a", 1, "", "p.aether:1: [TOON-001] handle", [err("TOON-001", "handle")],
                   source=held_source),
        _hist_case("held_secret_b", 0, "x\n", exact=True, source=held_source),
    ]
    unnamed = [_hist_case("unnamed_task", 1, "", "p.aether:1: [ARR-003] index", [err("ARR-003", "index")],
                          source=held_source)]

    def report(tasks_file, results):
        out = {"aether_version": "2026-11-28-1", "guides": {"medium": {"version": "2026-11-28-1"}},
               "destinations": [{"destination_id": "d1", "variants": [{"doc_name": "medium", "results": results}]}]}
        if tasks_file:
            out["tasks_file"] = str(tasks_file)
        return out

    _write_packed(tmp / "board.json.gz", report(board, cases))
    _write_packed(tmp / "held.json.gz", report(held, held_cases))
    _write_packed(tmp / "unnamed.json.gz", report(None, unnamed))


def test_failure_histogram_aggregate_only_totals_held_out_and_prints_no_program_text():
    with workdir() as tmp:
        _aggregate_fixture(tmp)
        out_md, out_json = tmp / "h.md", tmp / "h.json"
        proc = run_harness([str(tmp), "--aggregate-only", "--out-md", str(out_md), "--out-json", str(out_json)],
                           script=HISTOGRAM)
        assert proc.returncode == 0, proc.stderr
        result = json.loads(out_json.read_text())
        assert result["aggregate_only"] is True
        assert [(g["variant"], g["attempts"]) for g in result["groups"]] == [("medium", 4)], result["groups"]
        held = {h["suite"]: (h["attempts"], h["pass"], h["fail"]) for h in result["held_out"]}
        assert held == {"tasks_frontier.json": (2, 1, 1), "(no tasks_file)": (1, 0, 1)}, held
        buckets = {(b["class"], b["bucket"]): b["tasks"] for b in result["groups"][0]["buckets"]}
        assert buckets[("uncoded_error", "uncoded")] == ["b_unc"], buckets
        assert buckets[("coded_error", "SCOPE-001")] == ["b_fx_second"]
        everything = out_md.read_text() + out_json.read_text() + proc.stdout + proc.stderr
        for leak in _SEALED_LEAKS:
            assert leak not in everything, leak
        assert "| tasks_frontier.json | medium |" in out_md.read_text()
        for extra in (["--examples", "1"], ["--by-construct"]):
            refused = run_harness([str(tmp), "--aggregate-only", *extra], script=HISTOGRAM)
            assert refused.returncode != 0 and "no program text" in refused.stderr, (extra, refused.stderr)
        # Without the mode the held-out suites are still totals only; only the uncoded line comes back.
        proc = run_harness([str(tmp), "--out-json", str(out_json)], script=HISTOGRAM)
        assert proc.returncode == 0, proc.stderr
        everything = proc.stdout + out_json.read_text()
        for leak in ("HELD_SOURCE_ZQ", "held_secret", "unnamed_task", "TOON-001", "ARR-003"):
            assert leak not in everything, leak
        assert "zq_board_marker" in everything


def test_first_attempt_histogram_counts_carried_codes_and_totals_held_out():
    with workdir() as tmp:
        _aggregate_fixture(tmp)
        rows_json = tmp / "rows.json"
        proc = run_harness([str(tmp / "*.json.gz"), "--json", str(rows_json)], script=FIRST_ATTEMPT_HISTOGRAM)
        assert proc.returncode == 0, proc.stderr
        out = proc.stdout
        assert "first attempts: 4 (graded 4)" in out, out
        assert "FX-001 share of first-attempt failures: 1 / 3 = 33.3%" in out, out
        assert "first attempts carrying FX-001 anywhere: 2 / 4 = 50.0%; of failing first attempts 2 / 3" in out, out
        assert "tasks_frontier.json" in out and "attempts    2  pass    1  fail    1" in out, out
        assert "(no tasks_file)" in out
        rows = json.loads(rows_json.read_text())
        assert sorted(r["task"] for r in rows) == ["b_fx_first", "b_fx_second", "b_ok", "b_unc"], rows
        assert next(r for r in rows if r["task"] == "b_fx_second")["carried"] == ["FX-001", "SCOPE-001"]
        everything = out + proc.stderr + rows_json.read_text()
        for leak in _SEALED_LEAKS:
            assert leak not in everything, leak
        proc = run_harness([str(tmp / "*.json.gz"), "--carrying", "SCOPE-001"], script=FIRST_ATTEMPT_HISTOGRAM)
        assert "first attempts carrying SCOPE-001 anywhere: 1 / 4" in proc.stdout, proc.stdout
        assert "carrying FX-001" not in proc.stdout


# --------------------------------------------------------------------------- #
# tools/aether_paired.py: the one analysis tool (roadmap B1)
# --------------------------------------------------------------------------- #

PAIRED = REPO_ROOT / "tools" / "aether_paired.py"


def _paired():
    import aether_paired

    return aether_paired


def test_paired_tool_reproduces_the_committed_r1_and_r2_readings():
    paired = _paired()
    distill = REPO_ROOT / "training" / "distill"
    c1, fv3 = distill / "c1-20261118", distill / "fv3-20261105"
    load = lambda where, tag: paired.load_run(str(where / f"report__filter_{tag}.json.gz"), "filter")  # noqa: E731
    r1 = paired.compare({"targeted": [load(c1, "v3_c1s"), load(c1, "v3_s42_c1s")],
                         "control": [load(c1, "c1"), load(c1, "c1_s42")]},
                        paired.task_keys([str(fv3 / "tasks_frozen.json")]), pairs=False)
    readme = (c1 / "README.md").read_text(encoding="utf-8")
    for text in (paired.span(r1["difference"]), paired.span(r1["seed_check"]["seed_only"])):
        assert text in readme, text
    assert paired.span(r1["difference"]) == "+1.41 points [-0.24, +3.07]"
    assert r1["seed_check"]["pair_totals"] == [20, 16, 13, 9] and r1["seed_check"]["met"] is False
    assert [round(100 * g[0]["total_diff"] / r1["tasks"], 2) for g in r1["seed_gaps"].values()] == [0.68, -0.39]

    la = REPO_ROOT / "training" / "training_runs" / "qwen35-4b-la"
    run = lambda name: paired.load_run(str(la / f"report__filter_qwen35-4b-la-{name}.json.gz"), "filter")  # noqa: E731
    batches = ("f1-20261103", "f2-20261103", "f3-20261103", "fv3-20261105")
    r2 = paired.compare({"la": [run("la-s3407"), run("la-s42")], "base": [run("base-s3407"), run("base-s42")]},
                        paired.task_keys([str(distill / b / "tasks_frozen.json") for b in batches]), pairs=False)
    readme = (la / "README.md").read_text(encoding="utf-8")
    for text in (paired.span(r2["difference"]), paired.span(r2["seed_check"]["seed_only"])):
        assert text in readme, text
    assert paired.span(r2["difference"]) == "+0.75 points [-0.30, +1.78]" and r2["tasks"] == 2802
    assert r2["seed_check"]["pair_totals"] == [-8, 19, 23, 50] and r2["seed_check"]["met"] is False


def test_paired_tool_leaves_known_defects_out_and_the_amendments_hold_those_readings():
    paired = _paired()
    sys.path.insert(0, str(REPO_ROOT / "tools"))
    import aether_distill

    distill = REPO_ROOT / "training" / "distill"
    c1, fv3 = distill / "c1-20261118", distill / "fv3-20261105"
    # Every batch's list is read; these readings are on fv3's tasks, so only its four count (compare() intersects too).
    defects = aether_distill.known_defect_ids() & set(paired.task_keys([str(fv3 / "tasks_frozen.json")]))
    assert len(defects) == 4, defects
    load = lambda where, tag: paired.load_run(str(where / f"report__filter_{tag}.json.gz"), "filter")  # noqa: E731
    r1 = paired.compare({"targeted": [load(c1, "v3_c1s"), load(c1, "v3_s42_c1s")],
                         "control": [load(c1, "c1"), load(c1, "c1_s42")]},
                        paired.task_keys([str(fv3 / "tasks_frozen.json")]), pairs=False, leave_out=defects)
    assert r1["tasks"] == 1022 and r1["left_out_defects"] == 4, r1["tasks"]
    assert paired.span(r1["difference"]) == "+1.32 points [-0.29, +2.98]", paired.span(r1["difference"])
    for run in r1["runs"]:  # the classes are those of the tasks counted
        assert sum(run["classes"].values()) == run["failed"] == 1022 - run["passed"], run
    amendment = (c1 / "README.md").read_text(encoding="utf-8").split("## Amendment (2026-12-09)")[1]
    for text in (paired.span(r1["difference"]), paired.span(r1["seed_check"]["seed_only"])):
        assert text in amendment, text
    assert "4 with a defective expected output left out" in paired.render(r1).splitlines()[0]

    la = REPO_ROOT / "training" / "training_runs" / "qwen35-4b-la"
    run = lambda name: paired.load_run(str(la / f"report__filter_qwen35-4b-la-{name}.json.gz"), "filter")  # noqa: E731
    batches = ("f1-20261103", "f2-20261103", "f3-20261103", "fv3-20261105")
    r2 = paired.compare({"la": [run("la-s3407"), run("la-s42")], "base": [run("base-s3407"), run("base-s42")]},
                        paired.task_keys([str(distill / b / "tasks_frozen.json") for b in batches]), pairs=False,
                        leave_out=defects)
    amendment = (la / "README.md").read_text(encoding="utf-8").split("## Amendment (2026-12-09)")[1]
    assert paired.span(r2["difference"]) == "+0.73 points [-0.32, +1.79]" and r2["tasks"] == 2798
    for text in (paired.span(r2["difference"]), paired.span(r2["seed_check"]["seed_only"])):
        assert text in amendment, text


def test_fresh_pool_defect_table_matches_the_archive():
    script = REPO_ROOT / "training" / "distill" / "fv3-20261105" / "defects_effect.py"
    done = subprocess.run([sys.executable, str(script), "--check"], cwd=REPO_ROOT, capture_output=True, text=True)
    assert done.returncode == 0, done.stdout + done.stderr


def _filter_report(tasks_file: pathlib.Path, outcomes: dict) -> dict:
    results = [{"task_id": k, "attempts": [{"run": {"exact_stdout_match": ok, "returncode": 0,
                                                    "expected_returncode": 0, "stderr": ""}}]}
               for k, ok in outcomes.items()]
    return {"tasks_file": str(tasks_file), "destinations": [{"variants": [{"doc_name": "none", "results": results}]}]}


def test_paired_tool_recovers_a_planted_difference_and_reads_an_aa_as_null():
    import random

    rng = random.Random(11)
    tasks = [f"t{i:04d}" for i in range(1200)]
    p = {k: rng.uniform(0.2, 0.95) for k in tasks}
    draw = lambda: {k: rng.random() < p[k] for k in tasks}  # noqa: E731
    a1, a2, b1, b2 = draw(), draw(), draw(), draw()
    # Plant +75 tasks (+6.25 points) in arm a: tasks that both of a's runs failed now pass in both.
    planted = [k for k in tasks if not a1[k] and not a2[k]][:75]
    assert len(planted) == 75
    pa1, pa2 = dict(a1), dict(a2)
    for k in planted:
        pa1[k] = pa2[k] = True
    with workdir() as tmp:
        frozen = write_json(tmp / "tasks_frozen.json", {"tasks": [{"id": k} for k in tasks]})
        paths = {}
        for name, outcomes in (("a1", a1), ("a2", a2), ("b1", b1), ("b2", b2), ("pa1", pa1), ("pa2", pa2),
                               ("pa1_again", pa1), ("b1_again", b1)):
            paths[name] = _write_packed(tmp / f"report__filter_{name}.json.gz", _filter_report(frozen, outcomes))

        def read(a: tuple, b: tuple) -> dict:
            proc = run_harness(["--tasks", str(frozen), "--arm", "a=" + ",".join(str(paths[x]) for x in a),
                                "--arm", "b=" + ",".join(str(paths[x]) for x in b),
                                "--resamples", "2000", "--json"], script=PAIRED)
            assert proc.returncode == 0, proc.stderr
            return json.loads(proc.stdout)

        null = read(("a1", "a2"), ("b1", "b2"))
        d = null["difference"]
        assert d["low"] < 0 < d["high"] and d["excludes_zero"] is False, d
        assert null["seed_check"]["met"] is False
        res = read(("pa1", "pa2"), ("b1", "b2"))
        d = res["difference"]
        assert abs(d["mean"] - null["difference"]["mean"] - 75 / 1200) < 1e-12, d
        assert 0 < d["low"] < 75 / 1200 < d["high"] and d["excludes_zero"] is True, d
        assert res["seed_check"]["met"] is True, res["seed_check"]
        assert res["seed_check"]["matched"] == [["pa1", "b1"], ["pa2", "b2"]]
        r = res["resolution"]
        assert r["tasks"] == 1200 and (r["runs_a"], r["runs_b"]) == (2, 2) and 0 < r["aa_half_width"] < 0.03, r
        # For equal run counts the A/A half-width is B3's 1.96 sqrt(q / (T R)).
        assert abs(r["aa_half_width"] - 1.96 * math.sqrt(r["within_arm_q"] / (1200 * 2))) < 1e-12
        # Identical runs within each arm are repeats, not seeds: the check says it does not apply.
        repeats = read(("pa1", "pa1_again"), ("b1", "b1_again"))
        assert repeats["seed_check"]["met"] is None and "repeats, not seeds" in repeats["seed_check"]["why"]
        assert "aa_half_width" not in repeats["resolution"] and repeats["resolution"]["within_arm_q"] == 0
        # One run a side: the seed check does not run, and there is no within-arm discordance.
        single = read(("pa1",), ("b1",))
        assert single["seed_check"]["met"] is None and "not run" in single["seed_check"]["why"]
        assert single["resolution"]["within_arm_q"] is None
        # Unequal run counts: (q / 2T)(1/R_a + 1/R_b), from arm a's two runs.
        uneven = read(("pa1", "pa2"), ("b1",))["resolution"]
        assert abs(uneven["aa_half_width"] - 1.96 * math.sqrt(uneven["within_arm_q"] / 2400 * 1.5)) < 1e-12
        # A run that misses a task is refused, naming no task.
        short = _write_packed(tmp / "report__filter_short.json.gz",
                              _filter_report(frozen, {k: v for k, v in b1.items() if k != "t0007"}))
        proc = run_harness(["--tasks", str(frozen), "--arm", f"a={paths['a1']}", "--arm", f"b={short}"], script=PAIRED)
        assert proc.returncode != 0 and "does not cover the 1200 paired tasks" in (proc.stderr + proc.stdout)
        assert "t0007" not in proc.stderr + proc.stdout


def test_paired_tool_totals_held_out_suites_and_prints_no_task_or_program():
    with workdir() as tmp:
        board = write_json(tmp / "tasks_board.json", {"version": "b-1", "tasks": [
            simple_task(t, expected="x\n") for t in ("b_one", "b_two", "b_three")]})
        held = write_json(tmp / "tasks_frontier.json", {"version": "f-1", "tasks": [
            simple_task(t, expected="x\n") for t in ("held_secret_a", "held_secret_b")]})
        source, held_source = "// SOURCE_MARKER_ZQ\n", "// HELD_SOURCE_ZQ\n"

        def report(tasks_file, results):
            out = {"destinations": [{"destination_id": "d1", "variants": [{"doc_name": "none", "results": results}]}]}
            if tasks_file:
                out["tasks_file"] = str(tasks_file)
            return out

        for run, oks in (("r0", (True, False, True, False)), ("r1", (True, True, False, True))):
            d = tmp / "out" / run
            d.mkdir(parents=True)
            cases = [_hist_case(t, 0, "x\n" if ok else "y\n", exact=ok, source=source)
                     for t, ok in zip(("b_one", "b_two", "b_three"), oks)]
            _write_packed(d / "tuned__board.json.gz", report(board, cases))
            _write_packed(d / "tuned__frontier.json.gz", report(held, [
                _hist_case("held_secret_a", 0, "x\n", exact=oks[3], source=held_source),
                _hist_case("held_secret_b", 1, "", "p.aether:1: [TOON-001] handle", source=held_source)]))
            _write_packed(d / "tuned__unnamed.json.gz", report(None, [
                _hist_case("unnamed_task", 1, "", "p.aether:1: [ARR-003] index", source=held_source)]))
            _write_packed(d / "tuned__smoke.json.gz", report(board, [_hist_case("smoke_only", 0, "x\n", exact=True)]))
        proc = run_harness(["--pass", "first", "--arm", f"repeat={tmp / 'out' / 'r1'}",
                            "--arm", f"first={tmp / 'out' / 'r0'}", "--resamples", "200"], script=PAIRED)
        assert proc.returncode == 0, proc.stderr
        out = proc.stdout
        assert "3 paired tasks" in out, out
        assert "tasks_frontier.json: out/r1 1/2; out/r0 0/2" in out, out
        assert "(no tasks_file): out/r1 0/1; out/r0 0/1" in out, out
        assert "out/r1 minus out/r0: +0.00 points" in out and "gained 1, lost 1" in out, out
        as_json = run_harness(["--pass", "first", "--arm", f"repeat={tmp / 'out' / 'r1'}",
                               "--arm", f"first={tmp / 'out' / 'r0'}", "--resamples", "200", "--json"], script=PAIRED)
        assert as_json.returncode == 0, as_json.stderr
        for leak in _SEALED_LEAKS + ("b_one", "b_two", "b_three", "smoke_only"):
            assert leak not in out + proc.stderr + as_json.stdout + as_json.stderr, leak
        # Runs that hold only held-out reports give their totals and no difference.
        for run in ("r0", "r1"):
            only = tmp / "held_only" / run
            only.mkdir(parents=True)
            shutil.copy(tmp / "out" / run / "tuned__frontier.json.gz", only / "tuned__frontier.json.gz")
        proc = run_harness(["--pass", "first", "--arm", f"a={tmp / 'held_only' / 'r1'}",
                            "--arm", f"b={tmp / 'held_only' / 'r0'}"], script=PAIRED)
        assert proc.returncode == 0, proc.stderr
        assert "no paired tasks: held-out totals only" in proc.stdout and "held_only/r1 1/2" in proc.stdout
        for leak in _SEALED_LEAKS:
            assert leak not in proc.stdout + proc.stderr, leak


def test_paired_tool_refuses_unmeasured_variants_and_repeats_and_reads_after_repair():
    with workdir() as tmp:
        board = write_json(tmp / "tasks_board.json", {"version": "b-1", "tasks": [
            simple_task(t, expected="x\n") for t in ("k1", "k2", "k3")]})

        def report(results, variants=None):
            blocks = variants or [{"doc_name": "none", "results": results}]
            return {"tasks_file": str(board), "destinations": [{"destination_id": "d1", "variants": blocks}]}

        ok, bad = (lambda t: _hist_case(t, 0, "x\n", exact=True)), (lambda t: _hist_case(t, 0, "y\n"))
        repaired = bad("k2")
        repaired["attempts"].append(ok("k2")["attempts"][0])
        repaired["resolved_after_repair"] = True
        a = _write_packed(tmp / "tuned__a.json.gz", report([ok("k1"), repaired, bad("k3")]))
        b = _write_packed(tmp / "tuned__b.json.gz", report([ok("k1"), bad("k2"), bad("k3")]))
        first = json.loads(run_harness(["--pass", "first", "--arm", f"a={a}", "--arm", f"b={b}", "--resamples", "200",
                                        "--json"], script=PAIRED).stdout)
        final = json.loads(run_harness(["--pass", "final", "--arm", f"a={a}", "--arm", f"b={b}", "--resamples", "200",
                                        "--json"], script=PAIRED).stdout)
        assert [r["passed"] for r in first["runs"]] == [1, 1] and [r["passed"] for r in final["runs"]] == [2, 1]
        assert final["pairs"][0]["gained"] == 1 and final["pairs"][0]["lost"] == 0
        # An infra-failed case is refused, then left out of every run with --drop-infra.
        infra = bad("k3")
        infra["infra_failed"] = True
        infra["attempts"][0]["infra_failed"] = True
        c = _write_packed(tmp / "tuned__c.json.gz", report([ok("k1"), bad("k2"), infra]))
        proc = run_harness(["--pass", "first", "--arm", f"a={a}", "--arm", f"c={c}"], script=PAIRED)
        assert proc.returncode != 0 and "unmeasured (infra-failed)" in proc.stderr + proc.stdout, proc.stderr
        assert "k3" not in proc.stderr + proc.stdout
        dropped = json.loads(run_harness(["--pass", "first", "--arm", f"a={a}", "--arm", f"c={c}", "--drop-infra",
                                          "--resamples", "200", "--json"], script=PAIRED).stdout)
        assert dropped["tasks"] == 2 and dropped["dropped_unmeasured"] == 1, dropped
        # Two variants, or repeats, in one report: refused until one is chosen.
        two = _write_packed(tmp / "tuned__two.json.gz", report(None, [
            {"doc_name": "medium", "results": [ok("k1"), ok("k2"), bad("k3")]},
            {"doc_name": "none", "results": [ok("k1"), bad("k2"), bad("k3")]}]))
        proc = run_harness(["--pass", "first", "--arm", f"a={two}", "--arm", f"b={b}"], script=PAIRED)
        assert proc.returncode != 0 and "name one as RUN#VARIANT" in proc.stderr + proc.stdout
        # The two arms of an A/B kept in one report.
        ab = json.loads(run_harness(["--pass", "first", "--arm", f"medium={two}#medium", "--arm", f"none={two}#none",
                                     "--resamples", "200", "--json"], script=PAIRED).stdout)
        assert [r["passed"] for r in ab["runs"]] == [2, 1] and ab["runs"][0]["label"] == "two#medium", ab["runs"]
        reps = [ok("k1"), bad("k2"), bad("k3")] + [dict(ok(t), repeat_index=1) for t in ("k1", "k2", "k3")]
        rep = _write_packed(tmp / "tuned__rep.json.gz", report(reps))
        proc = run_harness(["--pass", "first", "--arm", f"a={rep}", "--arm", f"b={b}"], script=PAIRED)
        assert proc.returncode != 0 and "name one as RUN@REPEAT" in proc.stderr + proc.stdout
        repeats = json.loads(run_harness(["--pass", "first", "--arm", f"a={rep}@1,{rep}@0", "--arm", f"b={b}",
                                          "--resamples", "200", "--json"], script=PAIRED).stdout)
        assert [r["passed"] for r in repeats["runs"]] == [3, 1, 1], repeats["runs"]
        # The same file under two spellings is one run given twice.
        proc = run_harness(["--pass", "first", "--arm", f"a={b}", "--arm", f"b={tmp}/./{b.name}"], script=PAIRED)
        assert proc.returncode != 0 and "the same run is given twice" in proc.stderr + proc.stdout


def test_no_doc_names_the_missing_triage_tool():
    for path in [REPO_ROOT / "training" / "README_corpus_structure.md",
                 BENCH_DIR / "README.md"]:
        assert "none_fail_detail" not in path.read_text(), path


# --------------------------------------------------------------------------- #
# W1-16: paired replay with declared-break waivers
# --------------------------------------------------------------------------- #

REPLAY = REPO_ROOT / "tools" / "replay_bench.py"


def _replay_fixture(tmp: pathlib.Path) -> pathlib.Path:
    manifest = write_json(tmp / "tasks.json", {"version": "r-1", "tasks": [simple_task("t1", expected="hello\n")]})
    source = "//! print hello\n"
    report = {
        "tasks_file": str(manifest), "tasks_version": "r-1", "aether_version": "2026-01-01-1+abc1234",
        "destinations": [{"destination_id": "m", "variants": [{"doc_name": "medium", "results": [{
            "task_id": "t1", "repeat_index": 0, "generated_ok": True,
            "attempts": [{"generated_ok": True, "source_code": source,
                          "run": {"returncode": 0, "stdout": "hello\n", "stderr": "", "exact_stdout_match": True}}],
        }]}]}],
    }
    (tmp / "board").mkdir()
    return write_json(tmp / "board" / "r.json", report)


def test_replay_gate_fails_on_a_broken_arm_and_honours_waivers():
    import hashlib as _h

    with workdir() as tmp:
        report = _replay_fixture(tmp)
        out = tmp / "replay.json"
        base = ["--aether-bin", str(FAKE_AETHER), str(report), "--report-json", str(out)]
        same = run_harness(base + ["--waivers", str(tmp / "none.json")], script=REPLAY)
        assert same.returncode == 0, same.stdout + same.stderr
        assert json.loads(out.read_text())["tallies"]["first"]["new_pass"] == 1
        broken = run_harness(base + ["--aether-arg=--fake-flip", "--waivers", str(tmp / "none.json")], script=REPLAY)
        assert broken.returncode == 1 and "UNWAIVED pass->fail" in broken.stdout, broken.stdout
        sha = _h.sha256(b"//! print hello\n").hexdigest()
        for version, expect in (("2026-10-06-1", 0), ("2025-12-31-1", 1), ("2026-12-01-1", 1)):
            write_json(tmp / "w.json", {"schema": 1, "waivers": {version: {
                "reason": "declared", "entries": [{"task_id": "t1", "source_sha256": sha}]}}})
            proc = run_harness(base + ["--aether-arg=--fake-flip", "--waivers", str(tmp / "w.json")], script=REPLAY)
            assert proc.returncode == expect, (version, proc.stdout)


def _replay_moves_fixture(tmp: pathlib.Path) -> pathlib.Path:
    """A report whose attempts, replayed on the fake compiler, stay put, cross
    the pass boundary, and move between failure classes, under two guides."""
    ids = ("t_coded", "t_fix", "t_into", "t_pass", "t_same")
    manifest = write_json(tmp / "tasks.json", {"version": "m-1", "tasks": [simple_task(i, expected="hello\n") for i in ids]})
    ok, wrong, coded = "//! print hello\n", "//! print nope\n", "//! stderr prog.aether:1: [SYN-001] boom\n//! exit 1\n"

    def attempt(source: str, rc: int, stdout: str = "", stderr: str = "") -> dict:
        return {"generated_ok": True, "source_code": source,
                "run": {"returncode": rc, "stdout": stdout, "stderr": stderr, "exact_stdout_match": stdout == "hello\n"}}

    def case(task_id: str, *attempts: dict, repeat: int = 0) -> dict:
        return {"task_id": task_id, "repeat_index": repeat, "generated_ok": True, "attempts": list(attempts)}

    silent = (0, "nope\n")
    medium = [
        case("t_fix", attempt(ok, *silent)),                                    # silent_wrong -> pass
        case("t_coded", attempt(coded, *silent),                                # silent_wrong -> coded_error
             attempt(coded, 1, "", "Runtime Error: boom")),                     # repair: uncoded_error -> coded_error
        case("t_same", attempt(wrong, *silent)),                                # silent_wrong, as before
        case("t_into", attempt(wrong, 1, "", "prog.aether:1: [SYN-001] boom")),  # coded_error -> silent_wrong (gated)
        case("t_pass", attempt(ok, 0, "hello\n")),                              # pass, as before
    ]
    card = [case("t_coded", attempt(coded, *silent)), case("t_coded", attempt(wrong, *silent), repeat=1),
            case("t_same", attempt(ok, 0, "hello\n"))]
    report = {"tasks_file": str(manifest), "tasks_version": "m-1", "aether_version": "2026-01-01-1+abc1234",
              "destinations": [{"destination_id": "m", "variants": [
                  {"doc_name": "medium", "results": medium}, {"doc_name": "card", "results": card}]}]}
    (tmp / "board").mkdir()
    return write_json(tmp / "board" / "r.json", report)


def test_replay_report_keeps_every_class_move_per_case():
    with workdir() as tmp:
        report = _replay_moves_fixture(tmp)
        out = tmp / "replay.json"
        proc = run_harness(["--aether-bin", str(FAKE_AETHER), str(report), "--report-json", str(out),
                            "--waivers", str(tmp / "none.json")], script=REPLAY)
        result = json.loads(out.read_text())
        moved = {(m["doc"], m["task_id"], m["repeat_index"], m["attempt"], m["kind"], m["old_class"], m["new_class"])
                 for m in result["moves"]}
        assert moved == {
            ("medium", "t_fix", 0, 0, "first", "silent_wrong", "pass"),
            ("medium", "t_coded", 0, 0, "first", "silent_wrong", "coded_error"),
            ("medium", "t_coded", 0, 1, "repair", "uncoded_error", "coded_error"),
            ("medium", "t_into", 0, 0, "first", "coded_error", "silent_wrong"),
            ("card", "t_coded", 0, 0, "first", "silent_wrong", "coded_error"),
        }, result["moves"]
        assert len(result["moves"]) == len(moved)
        coded = "//! stderr prog.aether:1: [SYN-001] boom\n//! exit 1\n"
        for move in result["moves"]:
            assert move["report"].endswith("r.json") and move["destination"] == "m", move
            if move["task_id"] == "t_coded":
                assert move["source_sha256"] == hashlib.sha256(coded.encode()).hexdigest(), move
        # The older fields mean what they did: flips is the pass boundary plus the
        # gated moves, each of them also a move, and the tallies count the moves.
        key = ("doc", "task_id", "repeat_index", "attempt", "old_class", "new_class")
        flips = [tuple(f[k] for k in key) for f in result["flips"]]
        assert sorted(flips) == [("medium", "t_fix", 0, 0, "silent_wrong", "pass"),
                                 ("medium", "t_into", 0, 0, "coded_error", "silent_wrong")], result["flips"]
        assert set(flips) <= {tuple(m[k] for k in key) for m in result["moves"]}
        for kind, tally in result["tallies"].items():
            assert sum(tally["transitions"].values()) == sum(m["kind"] == kind for m in result["moves"]), tally
        assert result["tallies"]["first"]["transitions"]["silent_wrong->coded_error"] == 2
        assert proc.returncode == 1 and [r["task_id"] for r in result["unwaived"]] == ["t_into"], proc.stdout
        assert result["unwaived"][0]["transition"] == "into_silent_wrong"
        assert all("transition" not in m for m in result["moves"])
        levels = {(r["kind"], r["doc"], r["task_id"]): r for r in result["task_classes"]}
        assert levels[("first", "card", "t_coded")] == {
            "kind": "first", "doc": "card", "task_id": "t_coded", "attempts": 2,
            "old": {"silent_wrong": 2}, "new": {"coded_error": 1, "silent_wrong": 1}}
        assert levels[("first", "medium", "t_same")]["new"] == {"silent_wrong": 1}
        assert levels[("repair", "medium", "t_coded")]["old"] == {"uncoded_error": 1}


def test_replay_by_task_prints_silent_wrong_first_attempts_per_guide():
    with workdir() as tmp:
        base = ["--aether-bin", str(FAKE_AETHER), str(_replay_moves_fixture(tmp)), "--waivers", str(tmp / "none.json")]
        plain = run_harness(base, script=REPLAY).stdout.splitlines()
        table = run_harness(base + ["--by-task"], script=REPLAY).stdout.splitlines()
        # Without the option the output is what it was (line 0 carries the run time).
        assert not any("by task" in line for line in plain), plain
        assert table[1:len(plain)] == plain[1:] and len(plain) > 3, (plain, table)
        assert [" ".join(line.split()) for line in table[len(plain):]] == [
            "silent_wrong first attempts by task and guide (before -> after of attempts):",
            "task card medium",
            "t_coded 2 -> 1 of 2 1 -> 0 of 1",
            "t_fix - 1 -> 0 of 1",
            "t_into - 0 -> 1 of 1",
            "t_same 0 -> 0 of 1 1 -> 1 of 1",
            "total 2 -> 1 of 3 3 -> 2 of 5",
            "not listed: 1 task(s) with no silent_wrong first attempt before or after",
        ], table[len(plain):]


def test_replay_default_input_is_the_tracked_reports_only():
    sys.path.insert(0, str(REPO_ROOT / "tools"))
    import replay_bench

    with workdir() as tmp:
        tmp = tmp.resolve()
        results = tmp / "repo" / "bench" / "results" / "board"
        (results / "rejected").mkdir(parents=True)
        for name in ("tracked.json", "packed.json.gz", "rejected/r.json", "scratch.json"):
            (results / name).write_text("{}")
        root = tmp / "repo"
        subprocess.run(["git", "-C", str(root), "init", "-q"], check=True, capture_output=True)
        subprocess.run(["git", "-C", str(root), "add", "--", "bench/results/board/tracked.json",
                        "bench/results/board/packed.json.gz",
                        "bench/results/board/rejected/r.json"], check=True, capture_output=True)
        excludes = replay_bench.DEFAULT_EXCLUDES
        # Tracked plain .json only: not the scratch file, the packed report or rejected/.
        assert replay_bench.default_report_paths(excludes, root) == [results / "tracked.json"]
        # A glob the user gives names what it names, tracked or not.
        named = replay_bench.iter_report_paths(replay_bench.DEFAULT_RESULTS, excludes, root)
        assert named == [results / "scratch.json", results / "tracked.json"], named
        # Outside a git checkout there is no tracked set, so the default is the glob.
        shutil.rmtree(root / ".git")
        assert replay_bench.tracked_files(root) is None
        assert replay_bench.default_report_paths(excludes, root) == named
    # In this checkout the default set is tracked files, none of them packed.
    tracked = replay_bench.tracked_files()
    if tracked is not None:
        paths = replay_bench.default_report_paths(replay_bench.DEFAULT_EXCLUDES)
        assert paths and set(paths) <= tracked and all(p.suffix == ".json" for p in paths)


def test_tracked_waiver_file_is_valid():
    proc = run_harness(["--check-waivers"], script=REPLAY)
    assert proc.returncode == 0, proc.stdout
    data = json.loads((BENCH_DIR / "replay_waivers.json").read_text())
    assert set(data["waivers"]) == {"2026-07-26-1", "2026-08-09-1", "2026-10-07-1", "2026-10-08-1", "2026-10-13-1",
                                  "2026-10-17-3", "2026-10-20-5", "2026-10-20-8"}


def test_instrument_check_lint_only_runs_without_a_binary():
    proc = subprocess.run(["bash", str(REPO_ROOT / "tools" / "instrument_check.sh"), "--lint-only"],
                          cwd=str(REPO_ROOT), capture_output=True, text=True, timeout=120)
    assert proc.returncode == 0, proc.stdout + proc.stderr


def test_tracked_replay_reproduces_242_to_217_with_every_regression_waived():
    # 2026-10-17-3 (D55): the 32 first attempts that call a removed Pascal-era
    # form (itoa, copy, val, assign, mstreamfromstring) are waived as one class;
    # it was 242 -> 245 with 8 waived pass->fail before. 2026-10-20-5 (ARR-001)
    # and 2026-10-20-8 (D72 snake_case) waive 3 more: 242 -> 216, 35 waived.
    # 2026-12-08-11 (D122): an array parameter that a function writes and never
    # returns is the caller's array, so the ARR-001 rejection of ornith's
    # cs_nqueens is gone and it passes again: 242 -> 217, 34 waived.
    binary = real_aether_bin()
    with workdir() as tmp:
        out = tmp / "replay.json"
        proc = run_harness(["--aether-bin", str(binary), "--report-json", str(out)], script=REPLAY, timeout=600)
        assert proc.returncode == 0, proc.stdout + proc.stderr
        result = json.loads(out.read_text())
        first = result["tallies"]["first"]
        assert (first["attempts"], first["old_pass"], first["new_pass"]) == (274, 242, 217), first
        assert (first["fail_to_pass"], first["pass_to_fail"]) == (9, 34), first
        assert result["unwaived"] == []
        assert sum(1 for r in result["waived"] if r["kind"] == "first" and r["transition"] == "pass->fail") == 34


def _seed_log_calls(log: pathlib.Path) -> list[tuple[str, str]]:
    return [(json.loads(x)["task_ids"][0], json.loads(x)["seed"]) for x in log.read_text().splitlines()]


def test_resume_runs_only_missing_and_infra_failed_cases():
    with workdir() as tmp:
        log = tmp / "seeds.jsonl"
        argv = ["--repeats", "2", "--seed-base", "42", "--task", "hello_fx", "--task", "classify_scores"]
        proc, report = fake_run(tmp, argv, env={"MOCK_SEED_LOG": str(log)})
        assert proc.returncode == 0, proc.stderr
        assert len(list(all_cases(report))) == 4
        # A crash after three cases: the checkpoint lost the fourth, and one of the
        # three it kept measured nothing.
        results = report["destinations"][0]["variants"][0]["results"]
        results.sort(key=lambda c: c["case_sequence"])
        lost = results.pop()
        infra = results[0]
        infra["infra_failed"] = True
        (tmp / "report.json").write_text(json.dumps(report), encoding="utf-8")
        log.unlink()
        proc, resumed = fake_run(tmp, argv + ["--resume"], env={"MOCK_SEED_LOG": str(log)})
        assert proc.returncode == 0, proc.stderr
        assert "[resume]" in proc.stderr and "keeping 2 finished case(s)" in proc.stderr, proc.stderr
        rerun = sorted(_seed_log_calls(log))
        want = sorted((c["task_id"], str(c["seed"])) for c in (lost, infra))
        assert rerun == want, (rerun, want)
        cases = list(all_cases(resumed))
        assert sorted((c["task_id"], c["repeat_index"]) for _, _, c in cases) == sorted(
            (t, r) for t in ("hello_fx", "classify_scores") for r in (0, 1))
        assert not any(c.get("infra_failed") for _, _, c in cases)
        sequences = [c["case_sequence"] for _, _, c in cases]
        assert len(set(sequences)) == len(sequences), sequences
        assert resumed["created_at_unix"] == report["created_at_unix"]
        entry = resumed["resumed"][-1]
        assert entry["kept_cases"] == 2 and entry["dropped_infra_cases"] == 1, entry
        # Resuming a finished report runs nothing.
        log.unlink()
        proc, again = fake_run(tmp, argv + ["--resume"], env={"MOCK_SEED_LOG": str(log)})
        assert proc.returncode == 0, proc.stderr
        assert not log.exists() or not log.read_text().strip()
        assert len(list(all_cases(again))) == 4 and len(again["resumed"]) == 2


def test_resume_refuses_a_report_from_another_configuration():
    with workdir() as tmp:
        argv = ["--seed-base", "42", "--task", "hello_fx"]
        proc, _ = fake_run(tmp, argv)
        assert proc.returncode == 0, proc.stderr
        proc, _ = fake_run(tmp, ["--seed-base", "7", "--task", "hello_fx", "--resume"])
        assert proc.returncode != 0
        assert "was not made by this configuration" in proc.stderr and "run_config.seed_base" in proc.stderr, proc.stderr
        proc, _ = fake_run(tmp, argv + ["--resume"], destinations=[mock_destination(model="other-model")])
        assert proc.returncode != 0 and "destination mock" in proc.stderr, proc.stderr


def test_resume_without_a_report_starts_fresh_and_needs_output_json():
    with workdir() as tmp:
        proc, report = fake_run(tmp, ["--task", "hello_fx", "--resume"])
        assert proc.returncode == 0, proc.stderr
        assert "starting a fresh run" in proc.stderr
        assert len(list(all_cases(report))) == 1 and "resumed" not in report
        proc = run_harness(["--task", "hello_fx", "--resume", "--allow-skew", "--docs", "none",
                            "--aether-bin", str(FAKE_AETHER)])
        assert proc.returncode != 0 and "--resume needs --output-json" in proc.stderr, proc.stderr


def test_resume_refuses_changed_request_settings_and_compiler_flags():
    # Review 2026-11-24: temperature, the output budget, the extra body and the
    # compiler flags all change what is asked or how it is scored, and none of
    # them stopped a resume.
    with workdir() as tmp:
        argv = ["--seed-base", "42", "--task", "hello_fx"]
        base = dict(temperature=0.0, max_output_tokens=3000, extra_body={"reasoning": {"effort": "low"}})
        proc, first = fake_run(tmp, argv, destinations=[mock_destination(**base)])
        assert proc.returncode == 0, proc.stderr
        recorded = first["destinations"][0]
        assert recorded["temperature"] == 0.0 and recorded["max_output_tokens"] == 3000, recorded
        assert len(recorded["extra_body_sha256"]) == 64, recorded
        for change, needle in (
            ({"temperature": 0.7}, "destination mock temperature"),
            ({"max_output_tokens": 9000}, "destination mock max_output_tokens"),
            ({"extra_body": {"reasoning": {"effort": "high"}}}, "destination mock extra_body_sha256"),
        ):
            proc, _ = fake_run(tmp, argv + ["--resume"], destinations=[mock_destination(**{**base, **change})])
            assert proc.returncode != 0 and needle in proc.stderr, (change, proc.stderr)
        proc, _ = fake_run(tmp, argv + ["--resume", "--aether-arg=--fake-flip"],
                           destinations=[mock_destination(**base)])
        assert proc.returncode != 0 and "toolchain.aether_args" in proc.stderr, proc.stderr
        # The same configuration still resumes, and so does a checkpoint from
        # before these settings were recorded.
        proc, _ = fake_run(tmp, argv + ["--resume"], destinations=[mock_destination(**base)])
        assert proc.returncode == 0, proc.stderr
        old = json.loads((tmp / "report.json").read_text())
        for key in ("temperature", "extra_body_sha256"):
            old["destinations"][0].pop(key)
        (tmp / "report.json").write_text(json.dumps(old), encoding="utf-8")
        proc, _ = fake_run(tmp, argv + ["--resume"], destinations=[mock_destination(**{**base, "temperature": 0.7})])
        assert proc.returncode == 0, proc.stderr


def test_resume_allow_mismatch_records_what_differed():
    with workdir() as tmp:
        argv = ["--seed-base", "42", "--task", "hello_fx"]
        proc, _ = fake_run(tmp, argv, destinations=[mock_destination(temperature=0.0)])
        assert proc.returncode == 0, proc.stderr
        proc, report = fake_run(tmp, argv + ["--resume", "--resume-allow-mismatch"],
                                destinations=[mock_destination(temperature=0.7)])
        assert proc.returncode == 0 and "allowed by --resume-allow-mismatch" in proc.stderr, proc.stderr
        allowed = report["resumed"][-1]["allowed_mismatches"]
        assert len(allowed) == 1 and "temperature" in allowed[0], allowed


def test_resume_only_compares_the_guides_it_uses():
    prior = {"tasks_sha256": "t", "binary_sha256": "b", "aether_version": "v",
             "guides": {"medium": {"sha256": "m1"}, "full": {"sha256": "f1"}},
             "run_config": {"docs": ["medium"]}, "destinations": []}
    report = {"tasks_sha256": "t", "binary_sha256": "b", "aether_version": "v",
              "guides": {"medium": {"sha256": "m1"}, "full": {"sha256": "f2"}},
              "run_config": {"docs": ["medium"]}}
    for key in adb.RESUME_RUN_CONFIG_KEYS:
        report["run_config"].setdefault(key, None)
        prior["run_config"].setdefault(key, None)
    prior["run_config"]["repair_after_no_answer"] = report["run_config"]["repair_after_no_answer"] = False
    assert adb.resume_mismatches(prior, report, {}) == []
    report["guides"]["medium"] = {"sha256": "m2"}
    problems = adb.resume_mismatches(prior, report, {})
    assert len(problems) == 1 and problems[0].startswith("guide medium"), problems


REPAIR_OUTAGE_PLAN = {"initial": "//! print wrong\n", "repair": "//! print ok\n"}


def _prompt_kinds(log: pathlib.Path) -> list[str]:
    return [json.loads(line)["kind"] for line in log.read_text().splitlines()] if log.exists() else []


def test_resume_continues_a_case_after_its_measured_first_attempt():
    # Review 2026-11-24: a repair round that failed in the infrastructure made
    # the whole case infra, and resuming asked it again from the start. Only a
    # failed first attempt can reach a repair round, so only failures got a
    # second draw at the first attempt.
    with workdir() as tmp:
        argv = ["--repair-attempts", "2", "--seed-base", "42"]
        proc, report = scripted_run(tmp, {**REPAIR_OUTAGE_PLAN, "fail_on": "repair"}, argv, [simple_task("t1")])
        assert proc.returncode == 3, proc.stderr
        case = next(c for _, _, c in all_cases(report))
        assert case["infra_failed"] and case["infra_stage"] == "repair" and len(case["attempts"]) == 2, case
        first = case["attempts"][0]
        assert adb.measured_attempts_before_infra(case) == [first]
        log = tmp / "prompts.jsonl"
        proc, resumed = scripted_run(tmp, {**REPAIR_OUTAGE_PLAN, "prompt_log": str(log)}, argv + ["--resume"],
                                     [simple_task("t1")])
        assert proc.returncode == 0, proc.stderr
        assert _prompt_kinds(log) == ["repair"], "the first attempt must not be asked again"
        assert "1 of them after the attempts they had measured" in proc.stderr, proc.stderr
        case = next(c for _, _, c in all_cases(resumed))
        assert [a["prompt_kind"] for a in case["attempts"]] == ["initial", "repair"], case["attempts"]
        assert case["attempts"][0] == first, "the measured first attempt is kept as it was"
        assert case["run"]["exact_stdout_match"] and not case["infra_failed"] and case["resolved_after_repair"]
        assert case["continued_after_infra"] == {"kept_attempts": 1, "infra_kind": "provider_error",
                                                 "infra_stage": "repair"}, case["continued_after_infra"]
        entry = resumed["resumed"][-1]
        assert entry["dropped_infra_cases"] == 1 and entry["continued_cases"] == 1, entry
        summary = resumed["destinations"][0]["variants"][0]["summary"]
        assert summary["final_exact"] == 1 and summary["first_attempt_classes"].get("pass", 0) == 0, summary


def test_resume_continues_from_the_round_that_failed_not_the_first_repair():
    with workdir() as tmp:
        argv = ["--repair-attempts", "3", "--seed-base", "42"]
        # Round 1 of repair is measured (still wrong); round 2 gets the outage.
        plan = {"initial": "//! print wrong\n", "repair": "//! print still wrong\n",
                "fail_first_n": 0, "counter": str(tmp / "count")}
        proc, report = scripted_run(tmp, {**plan, "fail_after_n": 2}, argv, [simple_task("t1")])
        case = next(c for _, _, c in all_cases(report))
        assert proc.returncode == 3 and [a.get("infra_failed", False) for a in case["attempts"]] == [
            False, False, True], case["attempts"]
        log = tmp / "prompts.jsonl"
        proc, resumed = scripted_run(tmp, {"initial": "//! print wrong\n", "repair": "//! print ok\n",
                                           "prompt_log": str(log)}, argv + ["--resume"], [simple_task("t1")])
        assert proc.returncode == 0, proc.stderr
        prompts = [json.loads(line) for line in log.read_text().splitlines()]
        import re

        assert [p["kind"] for p in prompts] == ["repair"], prompts
        assert re.search(r"Repair attempt number:\s+2\b", prompts[0]["prompt"]), prompts[0]["prompt"][-600:]
        assert "still wrong" in prompts[0]["prompt"], "the repair is of the last measured attempt"
        case = next(c for _, _, c in all_cases(resumed))
        assert len(case["attempts"]) == 3 and case["continued_after_infra"]["kept_attempts"] == 2, case


def _rerun_tool(tmp: pathlib.Path, plan: dict, extra: list[str] | None = None) -> subprocess.CompletedProcess:
    return run_harness(["--report", str(tmp / "report.json"), "--apply", "--max-rounds", "1", *(extra or [])],
                       env={"MOCK_MODEL_FAKE_PROGRAMS": "1", "SCRIPTED_MODEL_PLAN": json.dumps(plan)},
                       script=BENCH_DIR / "rerun_nogen_cases.py")


def test_rerun_nogen_keeps_the_measured_first_attempt():
    with workdir() as tmp:
        argv = ["--repair-attempts", "2", "--seed-base", "42"]
        proc, report = scripted_run(tmp, {**REPAIR_OUTAGE_PLAN, "fail_on": "repair"}, argv, [simple_task("t1")])
        assert proc.returncode == 3, proc.stderr
        first = next(c for _, _, c in all_cases(report))["attempts"][0]
        log = tmp / "prompts.jsonl"
        rerun = _rerun_tool(tmp, {**REPAIR_OUTAGE_PLAN, "prompt_log": str(log)})
        assert rerun.returncode == 0, rerun.stdout + rerun.stderr
        assert "keeps 1 measured attempt(s)" in rerun.stdout, rerun.stdout
        assert _prompt_kinds(log) == ["repair"]
        patched = json.loads((tmp / "report.json").read_text())
        case = next(c for _, _, c in all_cases(patched))
        assert case["attempts"][0] == first and case["run"]["exact_stdout_match"], case
        assert case["rerun_of_infra_failure"]["kept_attempts"] == 1, case["rerun_of_infra_failure"]
        assert case["rerun_of_infra_failure"]["infra_stage"] == "repair"
        summary = patched["destinations"][0]["variants"][0]["summary"]
        assert summary["infra_failed"] == 0 and summary["first_attempt_classes"].get("pass", 0) == 0, summary


def test_rerun_nogen_refuses_a_report_whose_guide_or_destination_changed():
    # Review 2026-11-24: the re-run read today's guide, tasks file and
    # destinations file and checked only the binary's hash, so a patched case
    # of a guide A/B could be measured under a later guide.
    with workdir() as tmp:
        guide = tmp / "guide.md"
        guide.write_text("*Guide version: 2026-01-01-1*\nold text\n", encoding="utf-8")
        kept = tmp / "guide_as_run.md"
        kept.write_text(guide.read_text(encoding="utf-8"), encoding="utf-8")
        plan = {"initial": "//! print ok\n", "fail_first_n": 1, "counter": str(tmp / "count")}
        proc, report = scripted_run(tmp, plan, ["--doc", f"g={guide}", "--docs", "g"], [simple_task("t1")])
        assert proc.returncode == 3, proc.stderr
        before = (tmp / "report.json").read_text()
        guide.write_text("*Guide version: 2026-02-02-1*\nnew text\n", encoding="utf-8")
        rerun = _rerun_tool(tmp, plan)
        assert rerun.returncode == 3, rerun.stdout + rerun.stderr
        assert "NOT re-run" in rerun.stdout and "guide g" in rerun.stdout, rerun.stdout
        after = json.loads((tmp / "report.json").read_text())
        assert after["destinations"] == json.loads(before)["destinations"], "the unmeasured case is kept"
        assert pathlib.Path(plan["counter"]).read_text() == "1", "the model was not asked"
        # A changed destination is refused too, with the guide restored.
        config = json.loads((tmp / "destinations.json").read_text())
        (tmp / "destinations.json").write_text(json.dumps(
            {"destinations": [{**config["destinations"][0], "temperature": 0.9}]}), encoding="utf-8")
        rerun = _rerun_tool(tmp, plan, ["--guide", f"g={kept}"])
        assert rerun.returncode == 3 and "destination scripted temperature" in rerun.stdout, rerun.stdout
        (tmp / "destinations.json").write_text(json.dumps(config), encoding="utf-8")
        # The restored guide is accepted: its sha256 is the report's.
        rerun = _rerun_tool(tmp, plan, ["--guide", f"g={kept}"])
        assert rerun.returncode == 0, rerun.stdout + rerun.stderr
        case = next(c for _, _, c in all_cases(json.loads((tmp / "report.json").read_text())))
        assert case["run"]["exact_stdout_match"] and case["rerun_of_infra_failure"]["kept_attempts"] == 0, case
        assert "allowed_mismatches" not in case["rerun_of_infra_failure"]


def test_rerun_nogen_allow_mismatch_records_the_difference():
    with workdir() as tmp:
        guide = tmp / "guide.md"
        guide.write_text("*Guide version: 2026-01-01-1*\nold text\n", encoding="utf-8")
        plan = {"initial": "//! print ok\n", "fail_first_n": 1, "counter": str(tmp / "count")}
        proc, _ = scripted_run(tmp, plan, ["--doc", f"g={guide}", "--docs", "g"], [simple_task("t1")])
        assert proc.returncode == 3, proc.stderr
        guide.write_text("*Guide version: 2026-02-02-1*\nnew text\n", encoding="utf-8")
        rerun = _rerun_tool(tmp, plan, ["--allow-mismatch"])
        assert rerun.returncode == 0, rerun.stdout + rerun.stderr
        case = next(c for _, _, c in all_cases(json.loads((tmp / "report.json").read_text())))
        allowed = case["rerun_of_infra_failure"]["allowed_mismatches"]
        assert len(allowed) == 1 and allowed[0].startswith("guide g"), allowed


def test_rerun_nogen_passes_the_no_answer_rule_and_batch_size_of_the_report():
    import importlib.util

    spec = importlib.util.spec_from_file_location("rerun_nogen_cases_argv", BENCH_DIR / "rerun_nogen_cases.py")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    report = {"tasks_file": "bench/tasks.json", "destinations_config": "bench/d.json", "aether_bin": "build/aether",
              "run_config": {"repair_after_no_answer": False, "shared_guide_batch_size": 4, "repair_attempts": 2}}
    variant = {"doc_name": "none", "doc_path": None}
    argv = mod.harness_rerun_argv(report, "d", variant, "t1", 2, pathlib.Path("out.json"))
    assert "--resume" in argv and "--repair-after-no-answer" not in argv, argv
    assert argv[argv.index("--shared-guide-batch-size") + 1] == "4" and argv[argv.index("--start-repeat") + 1] == "2"
    report["run_config"]["repair_after_no_answer"] = True
    assert "--repair-after-no-answer" in mod.harness_rerun_argv(report, "d", variant, "t1", 0, pathlib.Path("o"))
    del report["run_config"]["repair_after_no_answer"]  # a report from before the rule repaired them
    assert "--repair-after-no-answer" in mod.harness_rerun_argv(report, "d", variant, "t1", 0, pathlib.Path("o"))
    argv = mod.harness_rerun_argv(report, "d", variant, "t1", 0, pathlib.Path("o"), key="python_baseline_results")
    assert "--python-baseline" in argv and "--skip-aether" in argv, argv
    # The one-case checkpoint names exactly the case, and nothing else of the report.
    full = {**report, "resumed": [{}], "guides": {},
            "destinations": [{"destination_id": "d", "model": "m", "variants": [
                {"doc_name": "g", "doc_sha256": "abc", "summary": {"x": 1},
                 "results": [{"task_id": "t0", "repeat_index": 0}, {"task_id": "t1", "repeat_index": 2}]}]}]}
    dest = full["destinations"][0]
    prior = mod.one_case_prior(full, dest, dest["variants"][0], "results", dest["variants"][0]["results"][1])
    config = prior["run_config"]
    assert (config["docs"], config["repeats"], config["start_repeat"], config["task_ids"]) == (["g"], 1, 2, ["t1"])
    assert config["shared_guide_batch_size"] == 4 and "resumed" not in prior
    assert prior["guides"] == {"g": {"sha256": "abc", "path": None}}, prior["guides"]
    assert prior["destinations"][0]["variants"] == [
        {"doc_name": "g", "doc_sha256": "abc", "batch_runs": [], "results": [{"task_id": "t1", "repeat_index": 2}]}]


def test_board_mode_names_the_one_record_to_replace():
    # --board used to overwrite every repeat of a task with the one fresh record.
    import importlib.util

    spec = importlib.util.spec_from_file_location("rerun_nogen_cases_board", BENCH_DIR / "rerun_nogen_cases.py")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    good = {"task_id": "t1", "repeat_index": 0, "generated_ok": True, "attempts": [], "run": {"exact_stdout_match": True}}
    dead = {"task_id": "t1", "repeat_index": 1, "generated_ok": False, "attempts": [], "run": {}}
    with workdir() as tmp:
        write_json(tmp / "m_simple.json", {"destinations": [{"destination_id": "m", "variants": [
            {"doc_name": "medium", "results": [good, dead]}]}]})
        todo = mod.find_nogen(tmp)
        assert len(todo) == 1 and (todo[0]["destination_id"], todo[0]["result_index"]) == ("m", 1), todo


def test_fenced_program_reads_info_strings_and_skips_sample_output():
    # Review 2026-11-24. An info string with a space in it was not seen as a
    # fence, so the closing fence opened the "block" and the text after the
    # program was scored as the program.
    program = 'fn main() -> Void {\n    fx { println("hi"); }\n}'
    titled = f"Here it is:\n```aether title=main.aether\n{program}\n```\nExpected output:\n```\nhi\n```\n"
    assert adb.sanitize_code(titled) == program
    assert adb.sanitize_code(f"```aether (complete program)\n{program}\n```") == program
    # Sample output shown before the program is not the program.
    assert adb.sanitize_code(f"It prints:\n```text\nhi\n```\nProgram:\n```aether\n{program}\n```") == program
    assert adb.sanitize_code(f"It prints:\n```\nhi\n```\nProgram:\n```aether\n{program}\n```") == program
    assert adb.sanitize_code(f"```output\nhi\n```\n```\n{program}\n```") == program
    # What already worked is unchanged: one block, tagged or not, prose around
    # it; the first of two program blocks; no fence at all; an unclosed fence.
    assert adb.sanitize_code(f"Sure.\n```aether\n{program}\n```\nDone.") == program
    assert adb.sanitize_code(f"```\n{program}\n```") == program
    assert adb.sanitize_code(f"```aether\n{program}\n```\nOr:\n```aether\nfn other() {{}}\n```") == program
    assert adb.sanitize_code(f"```rust\n{program}\n```\n```text\nhi\n```") == program
    assert adb.sanitize_code(program) == program
    assert adb.sanitize_code(f"```aether\n{program}") == program
    assert adb.sanitize_code("```text\nonly this\n```") == "only this"
    # Each runner prefers its own language's block.
    both = "```aether\nA\n```\n```python\nP\n```\n```rs\nR\n```"
    assert (adb.sanitize_code(both), adb.sanitize_code(both, "python"), adb.sanitize_code(both, "rust")) == (
        "A", "P", "R")


def test_release_posts_the_model_to_the_queue_and_skips_other_kinds():
    import http.server
    import threading

    seen: list[dict] = []

    class Queue(http.server.BaseHTTPRequestHandler):
        def do_POST(self):  # noqa: N802
            body = json.loads(self.rfile.read(int(self.headers["Content-Length"])))
            seen.append({"path": self.path, "body": body})
            reply = json.dumps({"model": body["model"], "targets": [
                {"target": "host-d_remote", "model": body["model"],
                 "released": [{"model": body["model"], "instance_id": "i1"}]}]}).encode()
            self.send_response(200)
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(reply)))
            self.end_headers()
            self.wfile.write(reply)

        def log_message(self, *args):
            pass

    server = http.server.HTTPServer(("127.0.0.1", 0), Queue)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    try:
        dest = adb.Destination(destination_id="q", kind="tra_queue", model="qwen/qwen3.6-35b-a3b",
                               base_url=f"http://127.0.0.1:{server.server_port}",
                               preferred_targets=["host-d_remote"])
        reply = adb.release_destination_model(dest)
        assert seen == [{"path": "/api/llm/release", "body": {
            "model": "qwen/qwen3.6-35b-a3b", "submitter": "aether_doc_bench", "targets": ["host-d_remote"]}}], seen
        assert reply["targets"][0]["released"][0]["instance_id"] == "i1"
    finally:
        server.shutdown()
    # An unreachable queue is reported, never raised: the run's results stand.
    dead = adb.Destination(destination_id="q", kind="tra_queue", model="m", base_url="http://127.0.0.1:9")
    assert "error" in adb.release_destination_model(dead)
    assert "skipped" in adb.release_destination_model(adb.Destination(destination_id="c", kind="command"))


def test_each_destination_records_its_release_unless_kept_loaded():
    with workdir() as tmp:
        proc, report = fake_run(tmp, ["--task", "hello_fx"])
        assert proc.returncode == 0, proc.stderr
        assert "skipped" in report["destinations"][0]["model_release"]
        proc, report = fake_run(tmp, ["--task", "hello_fx", "--keep-loaded"])
        assert proc.returncode == 0, proc.stderr
        assert "model_release" not in report["destinations"][0]


def _no_answer_attempt(**extra):
    attempt = {"generated_ok": False, "source_code": "", "finish_reason": "length",
               "run": {"returncode": -1, "stdout": "", "stderr": "", "exact_stdout_match": False}}
    attempt.update(extra)
    return attempt


def test_cap_hit_without_a_program_is_no_answer_not_infra():
    # An older record tagged the cap hit as infra (empty_output); it is still a verdict.
    attempt = _no_answer_attempt(infra_failed=True, infra_kind="empty_output")
    assert adb.classify_attempt(attempt) == "no_answer"
    case = {"task_id": "t", "generated_ok": False, "infra_failed": True, "attempts": [attempt],
            "run": attempt["run"]}
    assert not adb.case_is_infra_failed(case)
    summary = adb.summarize([case])
    assert summary["first_attempt_classes"]["no_answer"] == 1, summary["first_attempt_classes"]
    assert summary["first_attempt_classes"]["infra_failed"] == 0
    assert summary["headline_ok"] and summary["first_attempt_exact"] == 0
    # An empty reply that did NOT hit the cap is still infra.
    plain = _no_answer_attempt(finish_reason="stop", infra_failed=True, infra_kind="empty_output")
    assert adb.classify_attempt(plain) == "infra_failed"


def test_no_answer_error_makes_a_no_answer_attempt_with_repair_feedback():
    exc = adb.NoAnswerError("no answer: still generating", "deadline", {"run_seconds": 8800.0})
    attempt = adb.failed_generation_attempt("initial", "aether", exc, None)
    assert attempt["no_answer"] == "deadline" and not attempt.get("infra_failed"), attempt
    assert attempt["no_answer_detail"]["run_seconds"] == 8800.0
    assert adb.classify_attempt(attempt) == "no_answer"
    summary = adb.derive_failure_summary(False, attempt["run"], generation_error=attempt["generation_error"])
    assert summary.startswith("no_answer:") and "[" not in summary, summary


def test_no_answer_first_attempt_ends_the_case_without_repair():
    """Owner's rule of 2026-10-12: an empty first attempt is the result; no repair round is sent."""
    task = adb.Task(task_id="t", title="t", prompt="p", expected_stdout="ok\n")
    args = adb.argparse.Namespace(repair_attempts=2, repair_feedback_limit=1200, repair_source_limit=8000)
    calls = []

    def fake_evaluate(prompt, prompt_kind, destination, task, args, runner="aether", options=None):
        calls.append(prompt_kind)
        raise adb.NoAnswerError("no answer: cap", "length")

    saved = adb.evaluate_attempt
    adb.evaluate_attempt = fake_evaluate
    try:
        case = adb.execute_case(initial_prompt="p", destination=None, task=task, args=args,
                                runner="aether", repair_prompt_builder=lambda **kw: "repair prompt")
    finally:
        adb.evaluate_attempt = saved
    assert calls == ["initial"], calls
    assert len(case["attempts"]) == 1 and case["attempts"][0]["no_answer"] == "length", case
    assert case["attempts"][0]["no_repair_after_no_answer"] is True
    assert not case["run"]["exact_stdout_match"] and not case["infra_failed"], case
    assert adb.classify_attempt(case["attempts"][0]) == "no_answer"


def test_no_answer_first_attempt_goes_to_repair_when_asked():
    """--repair-after-no-answer reproduces the boards before the 2026-10-12 rule."""
    task = adb.Task(task_id="t", title="t", prompt="p", expected_stdout="ok\n")
    args = adb.argparse.Namespace(repair_attempts=2, repair_feedback_limit=1200, repair_source_limit=8000,
                                  repair_after_no_answer=True)
    calls, summaries = [], []
    passing = {"generated_ok": True, "source_code": "print ok", "finish_reason": "stop",
               "run": {"returncode": 0, "stdout": "ok\n", "stderr": "", "exact_stdout_match": True}}

    def fake_evaluate(prompt, prompt_kind, destination, task, args, runner="aether", options=None):
        calls.append(prompt_kind)
        if len(calls) == 1:
            raise adb.NoAnswerError("no answer: cap", "length")
        return dict(passing)

    def builder(**kwargs):
        summaries.append(kwargs["failure_summary"])
        return "repair prompt"

    saved = adb.evaluate_attempt
    adb.evaluate_attempt = fake_evaluate
    try:
        case = adb.execute_case(initial_prompt="p", destination=None, task=task, args=args,
                                runner="aether", repair_prompt_builder=builder)
    finally:
        adb.evaluate_attempt = saved
    assert calls == ["initial", "repair"], calls
    assert case["attempts"][0]["no_answer"] == "length"
    assert case["resolved_after_repair"] and not case["infra_failed"], case
    assert summaries and summaries[0].startswith("no_answer:"), summaries


def test_deadline_verdict_needs_a_running_job_for_most_of_the_deadline():
    from datetime import datetime, timedelta, timezone
    now = datetime.now(timezone.utc)
    replies = {}
    saved = adb.http_json_get
    adb.http_json_get = lambda url, key: replies["status"]
    try:
        replies["status"] = {"status": "running", "started_at": (now - timedelta(seconds=9000)).isoformat()}
        verdict = adb._deadline_verdict(("http://q", "job1"), 8900)
        assert verdict and verdict["job_id"] == "job1" and verdict["run_seconds"] >= 8999, verdict
        replies["status"] = {"status": "pending", "started_at": None}        # queued: infra
        assert adb._deadline_verdict(("http://q", "job1"), 8900) is None
        replies["status"] = {"status": "running", "started_at": (now - timedelta(seconds=600)).isoformat()}
        assert adb._deadline_verdict(("http://q", "job1"), 8900) is None     # started late: infra
        assert adb._deadline_verdict(None, 8900) is None                     # no job reported
    finally:
        adb.http_json_get = saved


def test_rerun_nogen_never_reruns_no_answer():
    import importlib.util
    spec = importlib.util.spec_from_file_location("rerun_nogen_cases_t", BENCH_DIR / "rerun_nogen_cases.py")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    no_answer = _no_answer_attempt(no_answer="deadline")
    assert not mod.needs_rerun({"generated_ok": False, "attempts": [no_answer], "run": no_answer["run"]})
    infra = _no_answer_attempt(finish_reason=None, infra_failed=True, infra_kind="provider_timeout")
    assert mod.needs_rerun({"generated_ok": False, "attempts": [infra], "run": infra["run"]})


# --- the T'Ra queue path: queue wait vs run time, cancel on give-up, failed replies ---


def _iso(stamp: float) -> str:
    from datetime import datetime, timezone
    return datetime.fromtimestamp(stamp, timezone.utc).isoformat()


@contextlib.contextmanager
def fake_tra_queue(job_record):
    """A local stand-in for the queue server. job_record(state) is the job's record
    for GET /jobs/{id}; state has "age" (seconds since the submit), "cancelled" and
    "posts". As on the real queue, a cancel withdraws only a job that has not started."""
    import http.server
    import threading
    import time

    state = {"submitted": None, "cancelled": False, "posts": [], "age": 0.0}

    class Queue(http.server.BaseHTTPRequestHandler):
        def _reply(self, payload, code=200):
            data = json.dumps(payload).encode()
            self.send_response(code)
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(data)))
            self.end_headers()
            self.wfile.write(data)

        def _record(self):
            state["age"] = time.time() - (state["submitted"] or time.time())
            return {"status": "canceled"} if state["cancelled"] else job_record(state)

        def do_POST(self):  # noqa: N802
            self.rfile.read(int(self.headers.get("Content-Length") or 0))
            state["posts"].append(self.path)
            if self.path == "/jobs/explain":
                self._reply({"routable": True})
            elif self.path == "/jobs":
                state["submitted"] = time.time()
                self._reply({"id": "job1"})
            elif self._record().get("status") == "pending":
                state["cancelled"] = True
                self._reply({"status": "canceled"})
            else:
                self._reply({"detail": "only a pending job can be cancelled"}, 409)

        def do_GET(self):  # noqa: N802
            if "wait=" in self.path:
                time.sleep(0.05)  # the long poll, shortened
            self._reply(self._record())

        def log_message(self, *args):
            pass

    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Queue)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    try:
        yield f"http://127.0.0.1:{server.server_port}", state
    finally:
        server.shutdown()
        server.server_close()


def _queue_destination(base_url: str, **extra) -> "adb.Destination":
    settings = {"destination_id": "q", "kind": "tra_queue", "model": "m", "base_url": base_url,
                "prompt_context_limit": 32768, "request_timeout_seconds": 600,
                "extra_body": {"wait_seconds": 0}}
    settings.update(extra)
    return adb.Destination(**settings)


@contextlib.contextmanager
def _no_give_up_slack():
    saved = adb._TRA_GIVE_UP_SLACK_SECONDS
    adb._TRA_GIVE_UP_SLACK_SECONDS = 0.0
    try:
        yield
    finally:
        adb._TRA_GIVE_UP_SLACK_SECONDS = saved


def test_queue_timeout_seconds_is_a_destination_key_with_a_long_default():
    import types
    queued = {"id": "b", "type": "tra_queue", "model": "m", "base_url": "http://q"}
    with workdir() as tmp:
        path = write_json(tmp / "d.json", {"destinations": [
            dict(queued, id="a"), dict(queued, queue_timeout_seconds=900)]})
        loaded = adb.load_destinations(path)
    assert loaded[0].queue_timeout_seconds == adb.DEFAULT_QUEUE_TIMEOUT_SECONDS >= 3 * 3600
    assert loaded[1].queue_timeout_seconds == 900 and adb._queue_timeout_for(loaded[1]) == 900
    # Only a queue destination has a queue: anywhere else the key would be read by nothing.
    _expect_load_failure({"destinations": [mock_destination(queue_timeout_seconds=900)]}, "tra_queue")
    # A Destination pickled by a harness that predates the field has no such attribute.
    assert adb._queue_timeout_for(types.SimpleNamespace()) == adb.DEFAULT_QUEUE_TIMEOUT_SECONDS


def test_tra_queue_job_that_waits_longer_than_the_deadline_still_runs():
    """The request deadline bounds the run, not the wait for a slot: this job is queued for
    longer than its whole deadline and is answered all the same."""
    import time

    def record(state):
        if state["age"] < 2.5:
            return {"status": "pending", "started_at": None}
        if state["age"] < 2.8:
            return {"status": "running", "started_at": _iso(time.time())}
        return {"status": "done", "target_name": "t1",
                "result": json.dumps({"content": "print ok", "finish_reason": "stop"})}

    with fake_tra_queue(record) as (base, state):
        dest = _queue_destination(base, request_timeout_seconds=2,
                                  extra_body={"wait_seconds": 0, "poll_timeout_seconds": 2})
        reply = adb.invoke_tra_queue("p", dest)
    assert reply["raw_text"] == "print ok" and reply["model"] == "t1", reply
    assert state["age"] >= 2.5 and "/jobs/job1/cancel" not in state["posts"], state


def test_tra_queue_job_that_never_starts_is_a_queue_timeout_and_is_cancelled():
    with fake_tra_queue(lambda state: {"status": "pending", "started_at": None}) as (base, state):
        dest = _queue_destination(base, queue_timeout_seconds=1)
        with _no_give_up_slack():
            try:
                adb.invoke_tra_queue("p", dest)
            except adb.ProviderTimeoutError as exc:
                error = exc
            else:
                raise AssertionError("a job that never starts must not be waited on for ever")
    assert error.infra_kind == "queue_timeout" and error.detail["cancel"]["cancelled"] is True, error.detail
    assert state["cancelled"] and state["posts"].count("/jobs/job1/cancel") == 1, state["posts"]
    # The worker hands its parent the message alone; that classifies the same way.
    assert adb.classify_infra_failure(str(error)) == "queue_timeout", str(error)
    attempt = adb.failed_generation_attempt("initial", "aether", error, None)
    assert attempt["infra_failed"] and attempt["infra_kind"] == "queue_timeout", attempt
    assert attempt["infra_detail"]["cancel"]["cancelled"] is True
    assert adb.classify_attempt(attempt) == "infra_failed" and not adb.attempt_is_no_answer(attempt)


def test_tra_queue_run_deadline_is_no_answer_and_records_the_refused_cancel():
    import time
    started = time.time() - 9000

    def running(state):
        return {"status": "running", "started_at": _iso(started)}

    with fake_tra_queue(running) as (base, state):
        dest = _queue_destination(base, request_timeout_seconds=8900)
        try:
            adb.invoke_tra_queue("p", dest)
        except adb.NoAnswerError as exc:
            error = exc
        else:
            raise AssertionError("a run past the deadline must end as no_answer")
    assert error.kind == "deadline" and error.detail["run_seconds"] >= 9000, error.detail
    cancel = error.detail["cancel"]
    assert cancel["cancelled"] is False and cancel["job_status"] == "running" and "409" in cancel["note"], cancel
    assert not state["cancelled"]
    attempt = adb.failed_generation_attempt("initial", "aether", error, None)
    assert attempt["no_answer"] == "deadline" and attempt["no_answer_detail"]["cancel"] == cancel


def test_tra_queue_job_stopped_at_its_runtime_limit_keeps_what_the_queue_reported():
    import time
    now = time.time()
    record = {"status": "failed", "error": "job timed out after max_runtime_seconds",
              "started_at": _iso(now - 8900), "completed_at": _iso(now),
              "result": json.dumps({"usage": {"prompt_tokens": 14000, "completion_tokens": 51000}})}
    with fake_tra_queue(lambda state: record) as (base, state):
        try:
            adb.invoke_tra_queue("p", _queue_destination(base, request_timeout_seconds=8900))
        except adb.NoAnswerError as exc:
            error = exc
        else:
            raise AssertionError("a job stopped at its runtime limit is no_answer")
    # A job that has ended has nothing to cancel.
    assert "cancel" not in error.detail and "/jobs/job1/cancel" not in state["posts"], (error.detail, state)
    attempt = adb.failed_generation_attempt("initial", "aether", error, None)
    assert attempt["usage"]["completion_tokens"] == 51000 and attempt["usage"]["total_tokens"] == 65000, attempt
    assert "usage" not in attempt["no_answer_detail"] and attempt["no_answer_detail"]["run_seconds"] >= 8899


def _evaluate_reply(reply: dict) -> dict:
    """The case record the harness writes when the model call returns `reply`."""
    task = adb.Task(task_id="t", title="t", prompt="p", expected_stdout="ok\n")
    args = adb.argparse.Namespace(repair_attempts=0, repair_feedback_limit=1200, repair_source_limit=8000)
    saved = adb.run_model_with_deadline
    adb.run_model_with_deadline = lambda prompt, destination, options=None: reply
    try:
        return adb.execute_case(initial_prompt="p", destination=_queue_destination("http://q"), task=task,
                                args=args, runner="aether", repair_prompt_builder=lambda **kw: "repair prompt")
    finally:
        adb.run_model_with_deadline = saved


def test_tra_queue_empty_reply_without_a_finish_reason_is_infra_not_no_answer():
    """2026-10-11: the model server failed mid-stream and the queue marked the job done with
    {"content": ""}. That is the provider's failure; only finish_reason "length" is the model's."""
    result: dict = {}

    def done(state):
        return {"status": "done", "target_name": "t1", "result": json.dumps(result)}

    with fake_tra_queue(done) as (base, state):
        dest = _queue_destination(base)

        result.update({"content": ""})
        reply = adb.invoke_tra_queue("p", dest)
        assert reply["infra_kind"] == "empty_reply_no_finish" and "provider_error" not in reply, reply
        case = _evaluate_reply(reply)
        first = case["attempts"][0]
        assert case["infra_failed"] and case["infra_kind"] == "empty_reply_no_finish", case
        assert adb.case_is_infra_failed(case) and adb.classify_attempt(first) == "infra_failed"
        assert not adb.attempt_is_no_answer(first) and "no_answer" not in first
        assert first["generation"]["response_id"] == "job1", "the job id stays on the attempt"

        result.update({"content": "", "error": "model server returned HTTP 500", "finish_reason": "stop"})
        reply = adb.invoke_tra_queue("p", dest)
        assert reply["infra_kind"] == "empty_reply_no_finish" and "HTTP 500" in reply["provider_error"], reply

        # Cut off at the output cap with nothing written: the model's own failure, as before.
        usage = {"completion_tokens": 96000, "completion_tokens_details": {"reasoning_tokens": 96000}}
        result.clear()
        result.update({"content": "", "finish_reason": "length", "usage": usage})
        reply = adb.invoke_tra_queue("p", dest)
        assert "infra_kind" not in reply, reply
        case = _evaluate_reply(reply)
        first = case["attempts"][0]
        assert first["no_answer"] == "length" and not case["infra_failed"], case
        assert adb.classify_attempt(first) == "no_answer" and first["no_repair_after_no_answer"] is True
        assert first["usage"]["completion_tokens"] == 96000 and first["usage"]["reasoning_tokens"] == 96000

        # An empty reply that ended normally keeps its old kind; a full one is untouched.
        result.clear()
        result.update({"content": "", "finish_reason": "stop"})
        case = _evaluate_reply(adb.invoke_tra_queue("p", dest))
        assert case["infra_failed"] and case["infra_kind"] == "empty_output", case
        result.clear()
        result.update({"content": "print ok"})  # some targets report no finish reason at all
        reply = adb.invoke_tra_queue("p", dest)
        assert reply["raw_text"] == "print ok" and "infra_kind" not in reply, reply
    assert "/jobs/job1/cancel" not in state["posts"]


def test_chat_no_answer_attempt_keeps_usage_and_finish_reason():
    usage = {"prompt_tokens": 13800, "completion_tokens": 32000, "total_tokens": 45800,
             "completion_tokens_details": {"reasoning_tokens": 31990}}

    def fake_request(url, body, api_key, **kwargs):
        return {"id": "gen-1", "provider": "SomeHost", "usage": usage, "choices": [{
            "message": {"content": "", "reasoning": "still thinking"},
            "finish_reason": "length", "native_finish_reason": "MAX_TOKENS"}]}

    original = adb.http_json_request
    adb.http_json_request = fake_request
    try:
        dest = adb.Destination(destination_id="c", kind="openai_chat_completions", model="m",
                               base_url="https://h/v1", max_output_tokens=96000)
        try:
            adb.invoke_openai_chat_completions("p", dest)
        except adb.NoAnswerError as exc:
            error = exc
        else:
            raise AssertionError("an empty reply cut off at the cap is no_answer")
    finally:
        adb.http_json_request = original
    attempt = adb.failed_generation_attempt("initial", "aether", error, None)
    assert attempt["no_answer"] == "length" and attempt["finish_reason"] == "length", attempt
    # 32,000 tokens produced against a 96,000 budget: the provider cut this reply off early.
    assert attempt["usage"]["completion_tokens"] == 32000 and attempt["usage"]["reasoning_tokens"] == 31990
    detail = attempt["no_answer_detail"]
    assert detail["max_tokens"] == 96000 and detail["native_finish_reason"] == "MAX_TOKENS", detail
    assert detail["provider"] == "SomeHost" and detail["response_id"] == "gen-1" and "usage" not in detail
    assert adb.classify_attempt(attempt) == "no_answer" and not attempt.get("infra_failed")
    assert adb.summarize_usage([{"attempts": [attempt]}])["attempts_with_usage"] == 1
    # A provider that reports nothing leaves the record as it was.
    bare = adb.failed_generation_attempt("initial", "aether", adb.NoAnswerError("no answer: cap", "length"), None)
    assert "usage" not in bare and "finish_reason" not in bare and "no_answer_detail" not in bare, bare


class _FakeClock:
    def __init__(self):
        self.t = 1_800_000_000.0

    def __call__(self) -> float:
        return self.t


class _FakeWorker:
    """The parent's view of a request worker: its pipe, with each message due at a
    time on the fake clock, and the process."""

    def __init__(self, clock, messages=()):
        self.clock, self.messages = clock, [(clock.t + at, message) for at, message in messages]
        self.alive, self.terminated, self.exitcode = True, False, None

    def get(self, timeout=None):
        if self.messages and self.messages[0][0] <= self.clock.t + timeout:
            due, message = self.messages.pop(0)
            self.clock.t = max(self.clock.t, due)
            return message
        self.clock.t += timeout
        raise adb.queue_module.Empty

    def is_alive(self):
        return self.alive

    def terminate(self):
        self.terminated, self.alive = True, False

    def join(self, timeout=None):
        pass


class _FakeQueueJob:
    """The queue's side of one job on the fake clock: pending until starts_at."""

    def __init__(self, clock, starts_at=None):
        self.clock, self.zero, self.starts_at = clock, clock.t, starts_at
        self.cancelled, self.cancel_calls, self.unreachable = False, 0, False

    def record(self):
        if self.cancelled:
            return {"status": "canceled"}
        if self.starts_at is None or self.clock.t < self.zero + self.starts_at:
            return {"status": "pending", "started_at": None}
        return {"status": "running", "started_at": _iso(self.zero + self.starts_at)}

    def get(self, url, api_key):
        if self.unreachable:
            raise RuntimeError("HTTP API request failed: unreachable")
        return self.record()

    def post(self, url, body, api_key, **kwargs):
        assert url.endswith("/jobs/job1/cancel"), url
        self.cancel_calls += 1
        if self.unreachable or self.record()["status"] != "pending":
            raise RuntimeError("HTTP API error 409: only a pending job can be cancelled")
        self.cancelled = True
        return {"status": "canceled"}


def _await(worker, job, clock, **settings):
    """Run the parent's wait against a fake worker and a fake queue job."""
    saved = (adb.http_json_get, adb.http_json_request)
    adb.http_json_get, adb.http_json_request = job.get, job.post
    try:
        return adb._await_worker(worker, worker, _queue_destination("http://q", **settings), now=clock)
    finally:
        adb.http_json_get, adb.http_json_request = saved


_JOB_MESSAGE = (1, ("job", ("http://q", "job1")))


def test_parent_deadline_starts_when_the_job_starts_not_when_it_is_submitted():
    # One slot, another job ahead: 3,000 s in the queue against a 600 s deadline, then a 400 s run.
    clock = _FakeClock()
    job = _FakeQueueJob(clock, starts_at=3000)
    worker = _FakeWorker(clock, [_JOB_MESSAGE, (3400, ("ok", {"raw_text": "print ok"}))])
    status, payload = _await(worker, job, clock)
    assert (status, payload) == ("ok", {"raw_text": "print ok"})
    assert abs(clock.t - job.zero - 3400) < 1 and not worker.terminated and job.cancel_calls == 0


def test_parent_gives_up_on_a_job_that_never_starts_and_cancels_it():
    clock = _FakeClock()
    job = _FakeQueueJob(clock)
    worker = _FakeWorker(clock, [_JOB_MESSAGE])
    try:
        _await(worker, job, clock, queue_timeout_seconds=7200)
    except adb.ProviderTimeoutError as exc:
        error = exc
    else:
        raise AssertionError("the queue wait has its own limit")
    assert error.infra_kind == "queue_timeout" and 7200 <= clock.t - job.zero <= 7210, (error, clock.t - job.zero)
    assert worker.terminated and job.cancelled and job.cancel_calls == 1
    assert error.detail["cancel"] == {"job_id": "job1", "cancelled": True, "job_status": "canceled"}, error.detail
    assert error.detail["queued_seconds"] >= 7199 and adb.classify_infra_failure(str(error)) == "queue_timeout"
    attempt = adb.failed_generation_attempt("initial", "aether", error, None)
    assert attempt["infra_kind"] == "queue_timeout" and adb.classify_attempt(attempt) == "infra_failed"


def test_parent_gives_up_on_a_run_past_the_deadline_and_records_the_refused_cancel():
    clock = _FakeClock()
    job = _FakeQueueJob(clock, starts_at=3000)
    worker = _FakeWorker(clock, [_JOB_MESSAGE])  # the worker hangs: it never reports
    try:
        _await(worker, job, clock)
    except adb.NoAnswerError as exc:
        error = exc
    else:
        raise AssertionError("a run past the deadline ends as no_answer")
    # 600 s of run, plus the margin in which the worker would have reported it itself.
    assert 3600 <= clock.t - job.zero <= 3600 + 2 * adb._tra_give_up_margin(_queue_destination("http://q"))
    assert error.kind == "deadline" and error.detail["run_seconds"] >= 600, error.detail
    cancel = error.detail["cancel"]
    assert cancel["cancelled"] is False and cancel["job_status"] == "running" and "409" in cancel["note"], cancel
    assert worker.terminated and job.cancel_calls == 1 and not job.cancelled


def test_parent_cancels_the_job_of_a_worker_that_died():
    clock = _FakeClock()
    job = _FakeQueueJob(clock)
    worker = _FakeWorker(clock, [_JOB_MESSAGE])
    worker.alive, worker.exitcode = False, -9
    try:
        _await(worker, job, clock)
    except adb.ProviderTimeoutError as exc:
        error = exc
    else:
        raise AssertionError("a dead worker cannot answer")
    assert error.infra_kind == "worker_died" and "-9" in str(error), error
    assert job.cancelled and error.detail["cancel"]["cancelled"] is True and clock.t - job.zero < 60


def test_parent_without_a_queue_job_keeps_the_plain_request_deadline():
    clock = _FakeClock()
    job = _FakeQueueJob(clock)
    worker = _FakeWorker(clock)
    try:
        _await(worker, job, clock, kind="openai_chat_completions")
    except adb.ProviderTimeoutError as exc:
        error = exc
    else:
        raise AssertionError("no reply within the deadline")
    assert str(error) == "provider request exceeded 600 seconds" and abs(clock.t - job.zero - 600) < 1
    assert worker.terminated and job.cancel_calls == 0 and not error.detail
    assert adb.failed_generation_attempt("initial", "aether", error, None)["infra_kind"] == "provider_timeout"


def test_parent_gives_up_as_infra_when_the_queue_stops_answering():
    clock = _FakeClock()
    job = _FakeQueueJob(clock, starts_at=10)
    job.unreachable = True
    worker = _FakeWorker(clock, [_JOB_MESSAGE])
    try:
        _await(worker, job, clock)
    except adb.ProviderTimeoutError as exc:
        error = exc
    else:
        raise AssertionError("an unreachable queue cannot say the model was generating")
    attempt = adb.failed_generation_attempt("initial", "aether", error, None)
    assert attempt["infra_kind"] == "provider_timeout" and attempt["infra_detail"]["cancel"]["cancelled"] is False
    assert 600 < clock.t - job.zero < 900 and worker.terminated


def _read_as_the_parent_of_20261009(messages):
    """run_model_with_deadline's read loop as of 20426ef7..d3ec1209, which a harness
    started before a deploy still runs against the newer worker."""
    job = None
    for status, payload in messages:
        if status == "job":
            base, job_id = job = payload
            continue
        if status == "ok":
            return "ok", payload, job
        if status == "no_answer":
            message, kind, detail = payload
            return "no_answer", (message, kind, detail), job
        return "err", str(RuntimeError(payload)), job
    raise AssertionError("the worker sent no result")


def test_worker_messages_stay_readable_by_an_older_parent():
    class Pipe(list):
        put = list.append

    def worker_messages(record, **settings):
        with fake_tra_queue(record) as (base, state):
            pipe = Pipe()
            try:
                adb._run_model_worker("p", _queue_destination(base, **settings), pipe, None)
            finally:
                adb._JOB_REPORTER = None
        assert [m[0] for m in pipe[:-1]] == ["job"] and pipe[0][1] == (base, "job1"), pipe
        return _read_as_the_parent_of_20261009(pipe)

    import time
    started = time.time() - 9000
    done = {"status": "done", "result": json.dumps({"content": ""})}
    status, reply, job = worker_messages(lambda state: done)
    assert status == "ok" and reply["raw_text"] == "" and job[1] == "job1", reply
    status, (message, kind, detail), job = worker_messages(
        lambda state: {"status": "running", "started_at": _iso(started)}, request_timeout_seconds=8900)
    assert status == "no_answer" and kind == "deadline" and detail["cancel"]["cancelled"] is False, detail
    with _no_give_up_slack():
        status, message, job = worker_messages(lambda state: {"status": "pending"}, queue_timeout_seconds=1)
    assert status == "err" and isinstance(message, str) and "did not start within" in message, message
    # And this parent ignores a kind it does not know instead of taking it for the result.
    clock = _FakeClock()
    worker = _FakeWorker(clock, [(1, ("progress", {"tokens": 10})), (2, ("ok", {"raw_text": "x"}))])
    assert _await(worker, _FakeQueueJob(clock), clock) == ("ok", {"raw_text": "x"})


def test_request_deadline_end_to_end_through_a_spawned_worker():
    """The real parent and a real spawned worker against the stand-in queue: a job queued for
    twice its deadline is answered, and one that never starts is cancelled at the queue limit."""
    def slow_slot(state):
        if state["age"] < 4:
            return {"status": "pending", "started_at": None}
        return {"status": "done", "result": json.dumps({"content": "print ok", "finish_reason": "stop"})}

    # The worker is pickled by module name, and an earlier test's
    # rerun_nogen_cases.load_harness() leaves a second copy of the harness under it.
    saved = sys.modules.get("aether_doc_bench")
    sys.modules["aether_doc_bench"] = adb
    try:
        with fake_tra_queue(slow_slot) as (base, state):
            reply = adb.run_model_with_deadline("p", _queue_destination(base, request_timeout_seconds=2))
            assert reply["raw_text"] == "print ok" and "/jobs/job1/cancel" not in state["posts"], (reply, state)

        with fake_tra_queue(lambda state: {"status": "pending", "started_at": None}) as (base, state):
            try:
                adb.run_model_with_deadline("p", _queue_destination(base, queue_timeout_seconds=2))
            except adb.ProviderTimeoutError as exc:
                error = exc
            else:
                raise AssertionError("a job that never starts must be given up on")
            assert error.infra_kind == "queue_timeout" and error.detail["cancel"]["cancelled"] is True, error.detail
            assert state["cancelled"] and state["posts"].count("/jobs/job1/cancel") == 1, state["posts"]
    finally:
        if saved is not None:
            sys.modules["aether_doc_bench"] = saved


# --------------------------------------------------------------------------- #
# A stop signal ends a parallel run (AETHER_BENCH_WORKERS > 1): the queued units
# are cancelled, and the ones in flight finish and are checkpointed. Before the
# fix the thread pool ran its whole queue on the way out of its `with`, so a
# SIGTERM to a 1,026-task board was ignored until SIGKILL.
# --------------------------------------------------------------------------- #

SLOW_MODEL = r'''
import os, sys, time
with open(os.environ["SLOW_MODEL_LOG"], "a", encoding="utf-8") as handle:
    handle.write("call\n")
time.sleep(float(os.environ.get("SLOW_MODEL_SECONDS", "0.4")))
sys.stdout.write("//! print ok\n")
'''


def test_sigterm_stops_a_parallel_run_and_keeps_its_finished_cases():
    import signal
    import time

    with workdir() as tmp:
        script = tmp / "slow_model.py"
        script.write_text(SLOW_MODEL, encoding="utf-8")
        log = tmp / "calls.log"
        tasks = [simple_task(f"t{i:02d}") for i in range(40)]
        manifest = write_json(tmp / "tasks.json", {"version": "test-1", "tasks": tasks})
        config = write_json(tmp / "destinations.json",
                            {"destinations": [mock_destination("slow", model_script=script)]})
        out = tmp / "report.json"
        env = dict(os.environ)
        for key in ("MOCK_SEED_LOG", "MOCK_MODEL_FAKE_PROGRAMS", "FAKE_AETHER_LOG", "FAKE_AETHER_VERSION"):
            env.pop(key, None)
        env.update({"SLOW_MODEL_LOG": str(log), "AETHER_BENCH_WORKERS": "2"})

        def calls() -> int:
            return len(log.read_text(encoding="utf-8").splitlines()) if log.exists() else 0

        with open(tmp / "stdout.txt", "w") as so, open(tmp / "stderr.txt", "w") as se:
            proc = subprocess.Popen(
                [sys.executable, str(HARNESS), "--tasks", str(manifest), "--destinations-config", str(config),
                 "--aether-bin", str(FAKE_AETHER), "--allow-skew", "--docs", "none",
                 "--repair-attempts", "0", "--output-json", str(out)],
                cwd=str(REPO_ROOT), stdout=so, stderr=se, env=env)
            try:
                deadline = time.monotonic() + 60
                while calls() < 4 and proc.poll() is None and time.monotonic() < deadline:
                    time.sleep(0.05)
                assert proc.poll() is None, f"the run ended before it could be stopped (rc {proc.returncode})"
                before = calls()
                assert before >= 4, "the run never got going"
                proc.send_signal(signal.SIGTERM)
                proc.wait(timeout=30)
            finally:
                if proc.poll() is None:
                    proc.kill()
                    proc.wait()
        stderr = (tmp / "stderr.txt").read_text(encoding="utf-8")
        assert proc.returncode == 128 + signal.SIGTERM, (proc.returncode, stderr[-2000:])
        total = calls()
        # At most the two units in flight (and one a worker took up in the race
        # with the signal) start after it; the rest of the 40 never do.
        assert total <= before + 4 and total < len(tasks) // 2, (
            f"{total} of {len(tasks)} units ran after a SIGTERM at {before}: the queue was not cancelled")
        assert "[stop] slow: stopped; cancelled" in stderr, stderr[-2000:]
        report = json.loads(out.read_text(encoding="utf-8"))
        cases = [case for _, _, case in all_cases(report)]
        assert len(cases) == total, ("every unit that started must be checkpointed", len(cases), total)
        assert all(case["run"]["exact_stdout_match"] for case in cases)


def _main() -> int:
    failures = 0
    skipped = 0
    for name, fn in sorted(globals().items()):
        if not name.startswith("test_") or not callable(fn):
            continue
        try:
            fn()
        except Skipped as exc:
            skipped += 1
            print(f"skip {name}: {exc}")
        except AssertionError as exc:
            failures += 1
            print(f"FAIL {name}: {exc}")
        except Exception as exc:  # noqa: BLE001
            failures += 1
            print(f"ERROR {name}: {type(exc).__name__}: {exc}")
        else:
            print(f"ok   {name}")
    note = f" ({skipped} skipped)" if skipped else ""
    print(("FAILED" if failures else "all tests passed") + note)
    return 1 if failures else 0


if __name__ == "__main__":
    raise SystemExit(_main())
