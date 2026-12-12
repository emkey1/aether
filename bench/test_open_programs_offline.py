#!/usr/bin/env python3
"""Offline tests for tools/aether_open_programs.py (I9, open-ended programs).

No model and no compiler: a command destination answers with a scripted mock,
bench/fake_aether.py stands in for the grader, and the Python oracle runs
unsandboxed only inside this test (the tool itself always uses the harness's
sandbox). Covers the reply parser, output comparison, feature detection, the
oracle's verdicts, and generate -> oracle -> report end to end, resume included.

Run standalone:  python3 bench/test_open_programs_offline.py
"""

from __future__ import annotations

import json
import pathlib
import subprocess
import sys
import tempfile
import textwrap

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(REPO_ROOT / "tools"))
import aether_open_programs as op  # noqa: E402
import aether_doc_bench as adb  # noqa: E402

FAKE_AETHER = REPO_ROOT / "bench" / "fake_aether.py"

MOCK = textwrap.dedent(
    '''\
    import os, pathlib, re, sys
    prompt = pathlib.Path(sys.argv[1]).read_text()
    seed = int(os.environ.get("AETHER_BENCH_SEED") or 0)
    role = sys.argv[2]
    if "Reply in exactly this format" in prompt:
        cat = re.search(r"^Category: (.+)$", prompt, re.M).group(1)
        n = seed % 100
        earlier = prompt.count("\\n- Say ")
        if n == 1 and "Second" in cat:
            print("I would rather not.")          # an unparsed specification
        else:
            print(f"TITLE: Say {cat} {n} (after {earlier})")
            print("SPECIFICATION:")
            print(f"Print the word hello{n}.")
            print("EXPECTED STDOUT:")
            print("```text")
            print(f"hello{n}   ")                  # trailing spaces: normalised away
            print("```")
    elif "Aether source:" in prompt:
        n = int(re.search(r"Print the word hello(\\d+)", prompt).group(1))
        if "Second" in prompt and n == 0:
            print("//! print wrong")              # runs cleanly, wrong output
        elif "First" in prompt and n == 1:
            print('//! diag [{"severity":"error","phase":"compile","code":"SCOPE-001","message":"identifier \\'toon_ok\\' not in scope"}]')
            print("//! exit 1")
        else:
            print(f"//! print hello{n}")
        print("__AETHER_BENCH_END__")
    else:
        n = int(re.search(r"Print the word hello(\\d+)", prompt).group(1))
        expr = f"'hello' + str({n})"            # computed, as an implementation would
        if role == "b" and n == 1:
            expr = "'different'"                  # the two oracles disagree on item 1
        print("```python")
        print(f"print({expr})")
        print("```")
    '''
)


def write_setup(tmp: pathlib.Path) -> dict[str, pathlib.Path]:
    cats = json.loads((REPO_ROOT / "bench" / "open_programs" / "categories-20261211.json").read_text())
    cats["programs_per_category"] = 2
    cats["categories"] = [
        {"id": "first", "name": "First", "about": "one", "requires": ["user_fn"], "lines": [1, 5]},
        {"id": "second", "name": "Second", "about": "two", "requires": ["loop"], "lines": [1, 5]},
    ]
    paths = {"cats": tmp / "cats.json", "mock": tmp / "mock.py", "model": tmp / "model.json", "oracles": tmp / "oracles.json"}
    paths["cats"].write_text(json.dumps(cats))
    paths["mock"].write_text(MOCK)
    def dest(i: str, model: str, role: str) -> dict:
        return {"id": i, "type": "command", "model": model,
                "command_template": f"{sys.executable} {paths['mock']} {{prompt_file}} {role}", "request_timeout_seconds": 60}
    paths["model"].write_text(json.dumps({"destinations": [dest("under-test", "mock-model", "m")]}))
    m = cats["oracle"]["models"]
    paths["oracles"].write_text(json.dumps({"destinations": [dest("oracle-a", m[0], "a"), dest("oracle-b", m[1], "b")]}))
    return paths


def plain_python(task, source):
    """Test-only stand-in for the sandboxed runner."""
    with tempfile.TemporaryDirectory() as d:
        p = pathlib.Path(d) / "o.py"
        p.write_text(source)
        r = subprocess.run([sys.executable, str(p)], capture_output=True, text=True, timeout=20, cwd=d)
        return {"returncode": r.returncode, "stdout": r.stdout, "stderr": r.stderr, "timed_out": False}


def test_parse_spec_reply() -> None:
    good = "<think>plan</think>\nTITLE: **Word count**\nSPECIFICATION:\nCount.\n\nEXPECTED STDOUT:\n```text\n3  \n\n```\n"
    spec, why = op.parse_spec_reply(good)
    assert spec == {"title": "Word count", "specification": "Count.", "expected_stdout": "3\n"}, (spec, why)
    assert op.parse_spec_reply("SPECIFICATION:\nx\nTITLE: t\nEXPECTED STDOUT:\n```\n1\n```")[0] is None
    assert op.parse_spec_reply("TITLE: t\nSPECIFICATION:\nx\nEXPECTED STDOUT:\n```text\n\n```")[1] == "empty expected stdout"
    spec, _ = op.parse_spec_reply("TITLE: t\nSPECIFICATION:\nx\nEXPECTED STDOUT:\n1\n2\n")
    assert spec["expected_stdout"] == "1\n2\n"
    # Markdown emphasis or heading marks on the headings (a real reply, 2026-12-11 trial)
    bold = ("Here is one:\n\n**TITLE:** Line stats\n\n**SPECIFICATION:**\nCount lines.\n\n"
            "## EXPECTED STDOUT:\n```text\nlines: 3\n```\n\nThis keeps it deterministic.")
    spec, why = op.parse_spec_reply(bold)
    assert spec == {"title": "Line stats", "specification": "Count lines.", "expected_stdout": "lines: 3\n"}, (spec, why)


def test_normalize_output() -> None:
    assert op.outputs_match("a\nb\n", "a  \r\nb\n\n\n")
    assert not op.outputs_match("a\nb\n", "a\n\nb\n")
    assert not op.outputs_match(" a\n", "a\n")


def test_features() -> None:
    feats = json.loads((REPO_ROOT / "bench" / "open_programs" / "categories-20261211.json").read_text())["features"]
    src = textwrap.dedent(
        """\
        // fn helper() in a comment does not count, nor "par {" in a string
        type Item {
            price: Int = 0;
            fn doubled() -> Int { ret self.price * 2; }
        }
        @pure
        @pre x > 0
        fn half(x: Int) -> Int { ret x div 2; }
        fn main() -> Void {
            let items: Item[] = [new Item { price: 3 }];
            fx { println("par { ", half(4)); }
            ret;
        }
        """
    )
    used = op.features_used(src, feats)
    assert used["method"] and used["type_decl"] and used["record_array"] and used["pure"] and used["pre"]
    assert used["int_math"] and used["user_fn"]
    assert not used["par"] and not used["post"] and not used["loop"]
    assert not op.method_in_type("type A {\n x: Int = 0;\n}\nfn f(a: A) -> Int { ret 1; }\n")


def test_near_duplicate() -> None:
    prog = "fn main() -> Void {\n    let total: Int = 0;\n    loop i in 0..10 { total = total + i; }\n    fx { println(total); }\n    ret;\n}\n"
    renamed = prog.replace("10", "12")
    other = "type A {\n    x: Int = 0;\n}\nfn main() -> Void {\n    let a: A = new A();\n    fx { println(a.x); }\n    ret;\n}\n"
    corpus = [("same", op.shingles(renamed)), ("other", op.shingles(other))]
    score, rid = op.nearest(prog, corpus)
    assert rid == "same" and score >= 0.5, (score, rid)
    assert op.nearest(other.replace("x", "y"), [("same", op.shingles(prog))])[0] < 0.5


def test_oracle_verdict() -> None:
    spec = {"expected_stdout": "1\n"}
    def rec(a, b):
        return {"impls": {"x": {"source_code": "p", "run": {"returncode": 0, "stdout": a}},
                          "y": {"source_code": "p", "run": {"returncode": 0, "stdout": b}}}}
    assert op.oracle_verdict(spec, rec("1\n", "1"), ["x", "y"]) == "confirmed"
    assert op.oracle_verdict(spec, rec("2\n", "2\n"), ["x", "y"]) == "spec_wrong"
    assert op.oracle_verdict(spec, rec("1\n", "2\n"), ["x", "y"]) == "unresolved"
    r = rec("1\n", "1\n")
    r["impls"]["y"]["run"]["returncode"] = 1
    assert op.oracle_verdict(spec, r, ["x", "y"]) == "unresolved"
    # an implementation that holds the claimed output's digit-bearing lines as fixed strings
    claim = {"expected_stdout": "total: 12\nmean: 4.00\n"}
    src = 'print("total: 12")\nprint("mean: 4.00")'
    assert op.copied_lines(src, claim["expected_stdout"]) == (2, 2)
    assert op.copied_lines("t = sum(xs)\nprint(f'total: {t}')", claim["expected_stdout"]) == (0, 2)
    r = rec("total: 12\nmean: 4.00\n", "total: 12\nmean: 4.00\n")
    r["impls"]["x"]["copied"] = [2, 2]
    assert op.oracle_verdict(claim, r, ["x", "y"]) == "unresolved"
    r["impls"]["x"]["copied"] = [0, 2]
    assert op.oracle_verdict(claim, r, ["x", "y"]) == "confirmed"


def test_end_to_end() -> None:
    with tempfile.TemporaryDirectory() as d:
        tmp = pathlib.Path(d)
        p = write_setup(tmp)
        fake = tmp / "aether"
        fake.write_text(f"#!/bin/sh\nexec {sys.executable} {FAKE_AETHER} \"$@\"\n")
        fake.chmod(0o755)
        run = tmp / "run.json"
        base = ["generate", "--categories", str(p["cats"]), "--destinations-config", str(p["model"]),
                "--aether-bin", str(fake), "--sandbox-deny", "", "--out", str(run)]
        rc = op.main(base + ["--only", "first"])
        assert rc == 0, rc
        assert set(json.loads(run.read_text())["items"]) == {"first-00", "first-01"}
        rc = op.main(base)  # resumes: only the second category is new
        assert rc == 0, rc
        r = json.loads(run.read_text())
        items = r["items"]
        assert set(items) == {"first-00", "first-01", "second-00", "second-01"}
        assert items["first-00"]["spec"]["expected_stdout"] == "hello0\n"
        assert "(after 1)" in items["first-01"]["spec"]["title"], items["first-01"]["spec"]["title"]
        assert items["first-00"]["grade"]["prints_spec"]
        assert not items["first-01"]["grade"]["compiled"]
        assert items["first-01"]["grade"]["compile_diagnostics"][0]["code"] == "SCOPE-001"
        assert items["second-00"]["grade"]["runs_cleanly"] and not items["second-00"]["grade"]["prints_spec"]
        assert items["second-01"]["spec"] is None and items["second-01"]["spec_parse_error"]
        assert items["first-01"]["spec_seed"] == 7101 and items["second-00"]["spec_seed"] == 8100

        saved = adb.run_python_task
        adb.run_python_task = plain_python
        try:
            orc = tmp / "oracle.json"
            rc = op.main(["oracle", "--categories", str(p["cats"]), "--oracle-destinations", str(p["oracles"]),
                          "--run", str(run), "--out", str(orc)])
        finally:
            adb.run_python_task = saved
        assert rc == 0, rc
        verdicts = {v["title"]: v["verdict"] for v in json.loads(orc.read_text())["specs"].values()}
        assert sorted(verdicts.values()) == ["confirmed", "confirmed", "unresolved"], verdicts

        # A dated oracle file replaces the category file's oracle block; the output records it, and a resume
        # under a changed oracle file is refused.
        ocfg = tmp / "oracle-cfg.json"
        block = json.loads(p["cats"].read_text())["oracle"]
        ocfg.write_text(json.dumps({"version": "t", "rule": block["rule"], "models": block["models"],
                                    "order": list(reversed(block["order"])), "second_only_if_first_ran": False}))
        orc2 = tmp / "oracle2.json"
        adb.run_python_task = plain_python
        try:
            rc = op.main(["oracle", "--categories", str(p["cats"]), "--oracle-destinations", str(p["oracles"]),
                          "--oracle-config", str(ocfg), "--run", str(run), "--out", str(orc2)])
            assert rc == 0, rc
            o2 = json.loads(orc2.read_text())
            assert o2["oracle_config"]["sha256"] == adb.sha256_file(ocfg), o2["oracle_config"]
            assert {v["title"]: v["verdict"] for v in o2["specs"].values()} == verdicts
            ocfg.write_text(ocfg.read_text().replace('"version": "t"', '"version": "t2"'))
            try:
                op.main(["oracle", "--categories", str(p["cats"]), "--oracle-destinations", str(p["oracles"]),
                         "--oracle-config", str(ocfg), "--run", str(run), "--out", str(orc2)])
                raise AssertionError("a changed oracle file was resumed")
            except SystemExit as stop:
                assert "oracle file changed" in str(stop), stop
        finally:
            adb.run_python_task = saved

        corpus = tmp / "corpus.jsonl"
        corpus.write_text(json.dumps({"id": "rec1", "messages": [{"role": "user", "content": "x"},
                                                                 {"role": "assistant", "content": "//! print hello0\n__AETHER_BENCH_END__\n"}]}) + "\n")
        md = tmp / "r.md"
        js = tmp / "r.json"
        rc = op.main(["report", "--categories", str(p["cats"]), "--run", str(run), "--names", "mock",
                      "--oracle", str(orc), "--corpus", str(corpus), "--out-md", str(md), "--out-json", str(js)])
        assert rc == 0
        L = json.loads(js.read_text())["runs"]["mock"]["ladder"]
        assert L["items"] == 4 and L["spec_ok"] == 3, L
        assert L["compiled"] == 2 and L["runs_cleanly"] == 2 and L["prints_spec"] == 1, L
        assert L["confirmed"] == 2 and L["unresolved"] == 1, L
        assert L["matches_oracle"] == 1 and L["silent_wrong"] == 1, L
        text = md.read_text()
        assert "`toon_ok` 1" in text, text
        assert L["near_dup_flagged"] == 0  # the fake programs are all comments: nothing to compare


if __name__ == "__main__":
    failed = 0
    for name, fn in sorted(globals().items()):
        if name.startswith("test_") and callable(fn):
            try:
                fn()
                print(f"ok   {name}")
            except Exception as exc:  # noqa: BLE001
                failed += 1
                print(f"FAIL {name}: {type(exc).__name__}: {exc}")
    sys.exit(1 if failed else 0)
