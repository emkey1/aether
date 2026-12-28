#!/usr/bin/env python3
"""Offline tests for tools/aether_open_programs.py (I9, open-ended programs).

No model and no compiler: a command destination answers with a scripted mock,
bench/fake_aether.py stands in for the grader, and the Python oracle runs
unsandboxed only inside this test (the tool itself always uses the harness's
sandbox). Covers the reply parser, output comparison, feature detection, the
oracle's verdicts, and generate -> oracle -> report end to end, resume included;
and I9-F: a spec writer's run -> oracle -> freeze -> programs for the frozen
specifications -> the paired report; and the tool lap (arms a0, a1, a2, a1-lookup): the
request parser, the turn prompt, and runs of every arm through to the report.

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
        elif "First" in prompt and n == 0:
            print("//! write hello")              # computed: the line "hello0" is not in the source
            print("//! print 0")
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


def test_paired_difference() -> None:
    new = [True] * 30 + [False] * 10 + [True] * 5 + [False] * 5
    old = [True] * 30 + [False] * 10 + [False] * 5 + [True] * 5
    d = op.paired_difference(new, old)
    assert (d["both"], d["new_only"], d["old_only"], d["neither"]) == (30, 5, 5, 10), d
    assert d["difference"] == 0.0 and d["reading"] == "not separable", d
    assert abs(op.mcnemar_exact(5, 5) - 1.0) < 1e-12
    assert abs(op.mcnemar_exact(0, 6) - 2 / 64) < 1e-12
    assert op.mcnemar_exact(0, 0) == 1.0
    d = op.paired_difference([True] * 40 + [False] * 10, [False] * 50)
    assert d["reading"] == "better" and d["low"] > 0 and d["difference"] == 80.0, d
    assert op.paired_difference([False] * 50, [True] * 40 + [False] * 10)["reading"] == "worse"
    assert op.is_copied([2, 3]) and not op.is_copied([1, 2]) and not op.is_copied([0, 0]) and not op.is_copied(None)


def test_fixed_end_to_end() -> None:
    with tempfile.TemporaryDirectory() as d:
        tmp = pathlib.Path(d)
        p = write_setup(tmp)
        fake = tmp / "aether"
        fake.write_text(f"#!/bin/sh\nexec {sys.executable} {FAKE_AETHER} \"$@\"\n")
        fake.chmod(0o755)
        common = ["--categories", str(p["cats"]), "--destinations-config", str(p["model"]),
                  "--aether-bin", str(fake), "--sandbox-deny", ""]
        writer = tmp / "writer.json"
        rc = op.main(["generate", *common, "--specs-only", "--seed-base", "500", "--out", str(writer)])
        assert rc == 0, rc
        w = json.loads(writer.read_text())
        assert w["mode"] == "specs_only" and w["spec_seed_base"] == 500, w
        assert all("grade" not in it and "program_reply" not in it for it in w["items"].values())
        assert w["items"]["second-01"]["spec_seed"] == 1501 and w["items"]["second-01"]["spec"] is None
        try:  # a resume with another mode is refused
            op.main(["generate", *common, "--seed-base", "500", "--out", str(writer)])
            raise AssertionError("a writer's run was resumed as an open run")
        except SystemExit as stop:
            assert "mode differs" in str(stop), stop

        saved = adb.run_python_task
        adb.run_python_task = plain_python
        try:
            orc = tmp / "oracle.json"
            rc = op.main(["oracle", "--categories", str(p["cats"]), "--oracle-destinations", str(p["oracles"]),
                          "--run", str(writer), "--out", str(orc)])
        finally:
            adb.run_python_task = saved
        assert rc == 0, rc

        frozen = tmp / "fixed.json"
        freeze = ["freeze", "--categories", str(p["cats"]), "--run", str(writer), "--oracle", str(orc),
                  "--version", "t-fixed", "--out", str(frozen)]
        try:
            op.main(freeze + ["--per-category", "2"])
            raise AssertionError("froze with too few confirmed specifications")
        except SystemExit as stop:
            assert "too few confirmed" in str(stop) and "first (1 of 2)" in str(stop), stop
        assert op.main(freeze + ["--per-category", "1"]) == 0
        fx = json.loads(frozen.read_text())
        assert [s["id"] for s in fx["specs"]] == ["first-00", "second-00"], fx["specs"]
        assert fx["counts"]["first"] == {"written": 2, "confirmed": 1, "unresolved": 1}, fx["counts"]
        assert fx["counts"]["second"] == {"written": 2, "confirmed": 1, "unparsed": 1}, fx["counts"]
        assert fx["writer"]["model"] == "mock-model" and fx["writer"]["runs"][0]["file"] == "writer.json"

        outs = {}
        for name in ("a", "b"):
            outs[name] = tmp / f"{name}.json"
            rc = op.main(["generate", *common, "--specs", str(frozen), "--out", str(outs[name])])
            assert rc == 0, rc
        r = json.loads(outs["a"].read_text())
        assert r["mode"] == "fixed" and r["specs_sha256"] == adb.sha256_file(frozen), r.get("mode")
        assert set(r["items"]) == {"first-00", "second-00"} and "spec_reply" not in r["items"]["first-00"]
        assert r["items"]["first-00"]["grade"]["prints_spec"] and not op.is_copied(r["items"]["first-00"]["copied"])

        js = tmp / "f.json"
        md = tmp / "f.md"
        rc = op.main(["report", "--categories", str(p["cats"]), "--specs", str(frozen), "--run", str(outs["a"]),
                      "--run", str(outs["b"]), "--names", "a", "b", "--pair", "a:b", "--out-json", str(js), "--out-md", str(md)])
        assert rc == 0, rc
        rep = json.loads(js.read_text())
        S = rep["runs"]["a"]["summary"]
        assert S["passes"] == 1 and S["silent_wrong"] == 1 and S["copied"] == 0 and S["missing"] == 0, S
        assert rep["pairs"]["a:b"]["difference"] == 0.0 and rep["pairs"]["a:b"]["reading"] == "not separable"
        assert "| a − b | 1 | 0 | 0 | 1 |" in md.read_text(), md.read_text()

        # a frozen text changed after the freeze is refused
        fx["specs"][0]["expected_stdout"] = "x\n"
        tampered = tmp / "tampered.json"
        tampered.write_text(json.dumps(fx))
        try:
            op.main(["generate", *common, "--specs", str(tampered), "--out", str(tmp / "c.json")])
            raise AssertionError("a changed fixed-spec file was used")
        except SystemExit as stop:
            assert "does not match" in str(stop), stop


TOOL_MOCK = textwrap.dedent(
    """\
    import os, pathlib, re, sys
    prompt = pathlib.Path(sys.argv[1]).read_text()
    seed = int(os.environ.get("AETHER_BENCH_SEED") or 0)
    n = int(re.search(r"Print the word hello(\\d+)", prompt).group(1))
    if "Tools:" not in prompt:                    # arm a0: today's first attempt
        print("//! write hello")
        print(f"//! print {n}")
        print("__AETHER_BENCH_END__")
        sys.exit(0)
    turn = prompt.count("[Your reply ")
    has_piece = "- check_piece:" in prompt
    has_lookup = "- lookup:" in prompt
    print(f"Thinking it over (seed {seed}).")      # prose before the request is tolerated
    if "First" in prompt:
        if turn == 0:
            print("TOOL: check_program")
            print("```aether")
            print(f"//! print hello{n}")
            print("```")
        elif turn == 1 and has_piece:
            print("**TOOL: check_piece**")
            print("fn f() -> Int {")
            print('  //! diag [{"severity":"error","code":"SCOPE-001","line":3,"message":"identifier \\'heavy\\' not in scope."}]')
            print("  ret heavy(1);")
            print("  //! exit 1")
            print("}")
            print("CONTEXT:")
            print("fn g() -> Int")
        elif turn == 1 and has_lookup:
            print("TOOL: lookup rename_files")
        elif turn == 1:
            print("TOOL: run_program")
            print(f"//! print hello{n}")
        else:
            print("//! write hello")
            print(f"//! print {n}")
    else:                                         # never stops asking: an overrun
        if turn == 0 and has_lookup:
            print("TOOL: lookup\\nwaxPricePerCandle")
        elif turn == 0:
            print("TOOL: check_piece")
            print("fn f() -> Int {\\n  //! print x\\n  ret 1;\\n}")
            print("CONTEXT:")
        else:
            print("TOOL: run_program")
            print("//! print wrong")
    print("__AETHER_BENCH_END__")
    """
)


def test_parse_tool_request() -> None:
    assert op.parse_tool_request("fn main() -> Void { ret; }\n__AETHER_BENCH_END__") is None
    assert op.parse_tool_request(None) is None
    req = op.parse_tool_request("<think>x</think>\nLet me check.\n`TOOL: check_program`\n```aether\nfn main() -> Void { ret; }\n```\n"
                                "__AETHER_BENCH_END__\ntrailing")
    assert req == {"tool": "check_program", "program": "fn main() -> Void { ret; }"}, req
    req = op.parse_tool_request("TOOL: check_piece\nfn f() -> Int { ret g(); }\n**CONTEXT:**\nfn g() -> Int\n")
    assert req == {"tool": "check_piece", "piece": "fn f() -> Int { ret g(); }", "context": "fn g() -> Int"}, req
    # code on the CONTEXT: line itself belongs to the context (Dory 2.0 4B wrote it so, smoke run 2026-12-28)
    req = op.parse_tool_request("TOOL: check_piece\nfn f() -> Int { ret n; }\nCONTEXT: let n: Int = 3;\nfn g() -> Int\n")
    assert req == {"tool": "check_piece", "piece": "fn f() -> Int { ret n; }", "context": "let n: Int = 3;\nfn g() -> Int"}, req
    req = op.parse_tool_request("## TOOL: check_piece\nfn f() -> Int { ret 1; }\n")
    assert req == {"tool": "check_piece", "piece": "fn f() -> Int { ret 1; }", "context": ""}, req
    assert op.parse_tool_request("TOOL: frobnicate\nx")["tool"] == "frobnicate"
    # lookup's input is a name or a topic, on the line after or on the TOOL: line; only an arm with lookup reads it so
    lk = op.ARMS["a1-lookup"]
    for reply in ("TOOL: lookup\nrename\n__AETHER_BENCH_END__\n", "I need a name.\n**TOOL: lookup** rename", "TOOL: lookup: rename",
                  "TOOL: lookup\nrename\nTOOL: run_program\nx"):
        assert op.parse_tool_request(reply, lk) == {"tool": "lookup", "query": "rename"}, (reply, op.parse_tool_request(reply, lk))
    assert op.parse_tool_request("TOOL: lookup\ntext\n", lk)["query"] == "text", "not cleaned as a program would be"
    assert op.parse_tool_request("TOOL: run_program\nx\nTOOL: lookup\nrename", lk)["tool"] == "run_program", "the first call"
    assert op.parse_tool_request("TOOL: lookup rename") is None and "query" not in op.parse_tool_request("TOOL: lookup\nrename")
    assert op.parse_tool_request('fn main() -> Void { fx { println("TOOL: lookup x"); } }', lk) is None
    # a TOOL: inside a line of code is not a request
    assert op.parse_tool_request('fn main() -> Void { fx { println("TOOL: x"); } }') is None


def test_tool_prompt() -> None:
    base = "You are writing Aether code.\n\nTask:\nPrint hi.\n\nExpected stdout:\nhi\n\nAether source:\n"
    p1 = op.tool_prompt(base, op.ARMS["a1"], 3, [], 3)
    p2 = op.tool_prompt(base, op.ARMS["a2"], 3, [], 3)
    assert "Aether source:" not in p1 and p1.startswith("You are writing Aether code.") and p1.endswith("Your reply:\n")
    assert "Expected stdout:\nhi\n" in p1 and "Tool calls left: 3." in p1
    d1, d2 = p1.splitlines(), p2.splitlines()
    assert [ln for ln in d2 if ln not in d1] == ["- " + op.TOOL_DESCRIPTIONS["check_piece"]], "the arms differ only in the tool list"
    turns = [{"turn": i, "request": {"tool": "check_program", "program": "x" * 9000}, "result": f"result {i}"}
             for i in range(5)]
    last = op.tool_prompt(base, op.ARMS["a1"], 5, turns, 0)
    assert "No tool calls are left" in last and "[Your reply 5]" in last and "result 4" in last
    assert "earlier tool calls omitted]" in last and "[Your reply 1]" not in last, "the oldest turns go first"
    p3 = op.tool_prompt(base, op.ARMS["a1-lookup"], 3, [], 3)
    assert p3 == p1.replace("\n\nTool calls left", "\n- " + op.TOOL_DESCRIPTIONS["lookup"] + "\n\nTool calls left")
    echoed = op.tool_prompt(base, op.ARMS["a1-lookup"], 3, [{"turn": 0, "request": {"tool": "lookup", "query": "rename"},
                                                             "result": "r"}], 2)
    assert "[Your reply 1]\nTOOL: lookup\nrename\n[Result 1]\nr\n" in echoed, echoed
    assert len(last) < op.TRANSCRIPT_LIMIT + len(base) + 2000
    assert last.count("...[truncated]...") >= 1, "an echoed input is capped"


def test_earlier_arms_are_frozen() -> None:
    """The prompts of a1 and a2, byte for byte as on 2026-12-28 (3195c8ce), before a1-lookup: a run under either can
    be paired with one made later. a0 has no tool block: test_tool_lap_end_to_end runs it."""
    base = "You are writing Aether code.\n\nTask:\nPrint hi.\n\nExpected stdout:\nhi\n\nAether source:\n"
    replies = [("TOOL: check_program\nfn main() -> Void { ret; }", "check_program: compiles"),
               ("TOOL: check_piece\nfn f() -> Int { ret 1; }\nCONTEXT:\nfn g() -> Int", "check_piece: compiles"),
               ("TOOL: lookup\nrename\n", "no tool named lookup here; the tools are: check_program, run_program")]
    turns = [{"turn": i, "request": op.parse_tool_request(text), "result": result} for i, (text, result) in enumerate(replies)]
    want = {"a1": ["f902a06472bef06a", "a0682e6979c4d7be", "67b22117cf6008a1"],
            "a2": ["888ad551110ca971", "2d050de43c24d2a1", "32b322cd1f77a078"]}
    assert op.ARMS["a0"] == () and "a3" not in op.ARMS, "a3 is kept for run_function"
    for arm, hashes in want.items():
        got = [adb.sha256_text(op.tool_prompt(base, op.ARMS[arm], 6, ts, left))[:16] for ts, left in (([], 6), (turns, 3), (turns, 0))]
        assert got == hashes, (arm, got)


def test_tool_lap_end_to_end() -> None:
    with tempfile.TemporaryDirectory() as d:
        tmp = pathlib.Path(d)
        p = write_setup(tmp)
        cats = op.load_categories(p["cats"])
        specs = []
        for cat, title in (("first", "Say First 0"), ("second", "Say Second 0")):
            s = {"id": f"{cat}-00", "category": cat, "index": 0, "title": title,
                 "specification": "Print the word hello0.", "expected_stdout": "hello0\n"}
            s["spec_sha256"] = op.spec_sha256(s)
            specs.append(s)
        frozen = tmp / "fixed.json"
        frozen.write_text(json.dumps({"schema": op.FIXED_SCHEMA, "version": "t-fixed", "categories_sha256": cats["_sha256"],
                                      "writer": {"model": "w", "docs": "none"}, "oracle": {"models": ["x", "y"]},
                                      "per_category": 1, "specs": specs}))
        (tmp / "tool_mock.py").write_text(TOOL_MOCK)
        p["model"].write_text(json.dumps({"destinations": [{
            "id": "under-test", "type": "command", "model": "mock-model", "request_timeout_seconds": 60,
            "command_template": f"{sys.executable} {tmp / 'tool_mock.py'} {{prompt_file}}"}]}))
        fake = tmp / "aether"
        fake.write_text(f"#!/bin/sh\nexec {sys.executable} {FAKE_AETHER} \"$@\"\n")
        fake.chmod(0o755)
        common = ["generate", "--categories", str(p["cats"]), "--destinations-config", str(p["model"]),
                  "--aether-bin", str(fake), "--sandbox-deny", "", "--specs", str(frozen)]
        try:
            op.main(common[:-2] + ["--arm", "a1", "--out", str(tmp / "open.json")])
            raise AssertionError("a tool arm ran without --specs")
        except SystemExit as stop:
            assert "takes --specs" in str(stop), stop
        outs = {arm: tmp / f"{arm}.json" for arm in ("a0", "a1", "a2", "a1-lookup")}
        for arm, out in outs.items():
            assert op.main(common + ["--arm", arm, "--tool-calls", "2", "--out", str(out)]) == 0, arm
        r0 = json.loads(outs["a0"].read_text())
        assert "arm" not in r0 and "tools" not in r0, "a0 writes today's header, so earlier runs resume unchanged"
        assert "turns" not in r0["items"]["first-00"] and r0["items"]["first-00"]["grade"]["prints_spec"]
        r1, r2 = json.loads(outs["a1"].read_text()), json.loads(outs["a2"].read_text())
        assert r1["arm"] == "a1" and r1["tools"] == ["check_program", "run_program"] and r1["tool_calls_max"] == 2
        assert r2["tools"] == ["check_program", "run_program", "check_piece"] and r2["tool_protocol"] == op.TOOL_PROTOCOL
        assert r1["mode"] == "fixed", "a tool run pairs with a0 in the fixed report"

        f1 = r1["items"]["first-00"]
        assert [t["tool"] for t in f1["turns"]] == ["check_program", "run_program"] and f1["tool_calls"] == 2
        assert f1["turns"][0]["result"] == "check_program: compiles", f1["turns"][0]["result"]
        assert f1["turns"][1]["result"].startswith("run_program: exit status 0\nstdout:\nhello0\n")
        assert [f"seed {42 + i}" in t["reply"]["text"] for i, t in enumerate(f1["turns"])] == [True, True]
        assert "seed 44" in f1["program_reply"]["text"], "turn t uses the program call's seed + t"
        assert f1["grade"]["prints_spec"] and f1["source_code"] == "Thinking it over (seed 44).\n//! write hello\n//! print 0"
        s1 = r1["items"]["second-00"]
        assert s1["turns"][0]["result"].startswith("no tool named check_piece here"), s1["turns"][0]["result"]
        assert s1["overrun"] and s1["grade"]["no_program"] and s1["tool_calls"] == 2, "a request on the last turn is no program"

        f2 = r2["items"]["first-00"]
        assert [t["tool"] for t in f2["turns"]] == ["check_program", "check_piece"]
        piece = f2["turns"][1]
        assert piece["request"]["context"] == "fn g() -> Int", piece["request"]
        assert "piece line 3: [SCOPE-001]" in piece["result"] and "not in scope: heavy, called with 1 argument." in piece["result"]
        assert piece["meta"]["stubbed"] == ["g"] and not piece["meta"]["ok"], piece["meta"]
        s2 = r2["items"]["second-00"]
        assert s2["turns"][0]["result"].startswith("check_piece: compiles") and s2["turns"][0]["meta"]["ok"]

        r3 = json.loads(outs["a1-lookup"].read_text())
        assert r3["tools"] == ["check_program", "run_program", "lookup"] and len(r3["lookup_sha256"]) == 64
        assert "lookup_sha256" not in r1 and "lookup_sha256" not in r2, "the earlier arms' headers are as they were"
        f3, s3 = r3["items"]["first-00"], r3["items"]["second-00"]
        assert f3["turns"][1]["request"] == {"tool": "lookup", "query": "rename_files"} and f3["grade"]["prints_spec"]
        assert "`rename_file(from: Text, to: Text) -> Bool`" in f3["turns"][1]["result"], f3["turns"][1]["result"]
        assert not s3["turns"][0]["meta"]["ok"] and s3["overrun"], s3["turns"][0]

        try:  # a resume on other guides is refused, as on another guide in the prompt
            r3["lookup_sha256"] = "0" * 64
            outs["a1-lookup"].with_name("moved.json").write_text(json.dumps(r3))
            op.main(common + ["--arm", "a1-lookup", "--tool-calls", "2", "--out", str(tmp / "moved.json")])
            raise AssertionError("a lookup run was resumed on other guides")
        except SystemExit as stop:
            assert "lookup_sha256 differs" in str(stop), stop
        try:  # a resume under another arm is refused
            op.main(common + ["--arm", "a2", "--tool-calls", "2", "--out", str(outs["a1"])])
            raise AssertionError("an a1 run was resumed as a2")
        except SystemExit as stop:
            assert "arm differs" in str(stop), stop
        try:
            op.main(common + ["--arm", "a1", "--tool-calls", "3", "--out", str(outs["a1"])])
            raise AssertionError("a run was resumed under another budget")
        except SystemExit as stop:
            assert "tool_calls_max differs" in str(stop), stop

        js, md = tmp / "t.json", tmp / "t.md"
        rc = op.main(["report", "--categories", str(p["cats"]), "--specs", str(frozen), "--run", str(outs["a0"]),
                      "--run", str(outs["a1"]), "--run", str(outs["a2"]), "--run", str(outs["a1-lookup"]),
                      "--names", "a0", "a1", "a2", "a1-lookup", "--pair", "a2:a1", "--pair", "a1-lookup:a1", "--pair", "a1:a0", "--out-json", str(js), "--out-md", str(md)])
        assert rc == 0, rc
        rep = json.loads(js.read_text())
        assert rep["runs"]["a1"]["summary"]["passes"] == 1 and rep["runs"]["a1"]["summary"]["no_program"] == 1
        row = [x for x in rep["runs"]["a2"]["rows"] if x["id"] == "first-00"][0]
        assert row["tool_calls"] == 2 and row["tools_called"] == ["check_program", "check_piece"] and row["check_piece_ok"] == 0
        assert "tool_calls" not in rep["runs"]["a0"]["rows"][0]
        text = md.read_text()
        assert "reported, not deciding, until a decision row adopts the tool lap" in text, text
        # an a1 call of check_piece, a tool a1 does not have, is counted under its name (and answered as unknown)
        assert "| a1 | a1 (2) | 4 | 2.00 | 2 of 2 (100%) | 1 | 2 | 1 (0) | 0 (0) | 1 | 1 of 2 | not reported | 0 min |" in text, text
        assert "| a2 | a2 (2) | 4 | 2.00 | 2 of 2 (100%) | 1 | 1 | 2 (1) | 0 (0) | 1 | 1 of 2 | not reported | 0 min |" in text, text
        assert "| a1-lookup | a1-lookup (2) | 4 | 2.00 | 2 of 2 (100%) | 1 | 1 | 0 (0) | 2 (1) | 1 | 1 of 2 | not reported | 0 min |" in text, text
        assert "check_piece (compiles) | lookup (answered) | Overruns |" in text and "| a1-lookup − a1 | 1 | 0 | 0 | 1 |" in text, text
        assert rep["runs"]["a0"]["summary"]["passes"] == 2 and rep["pairs"]["a1:a0"]["old_only"] == 1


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
