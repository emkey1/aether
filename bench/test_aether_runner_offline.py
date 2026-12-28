#!/usr/bin/env python3
"""Offline tests for tools/aether_runner.py (check_piece, check_program, run_program, lookup).

No compiler needed: the text functions (masking, the declaration scan, default values, stubbing) are tested
directly, and bench/fake_aether.py stands in for the compiler where a tool runs one. With AETHER_BIN set to a
real `aether`, test_real_compiler also checks pieces against it (skipped otherwise, as in the python-only CI job).
lookup is tested on the guides in docs/, as it runs, and on a small pair of guides written here.

Run standalone:  python3 bench/test_aether_runner_offline.py
"""

from __future__ import annotations

import contextlib
import io
import json
import os
import pathlib
import re
import sys
import tempfile
import textwrap

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(REPO_ROOT / "tools"))
import aether_runner as r  # noqa: E402

FAKE_AETHER = REPO_ROOT / "bench" / "fake_aether.py"

CONTEXT = textwrap.dedent(
    """\
    // helpers, a "{" in a comment
    type Item {
      name: Text;
      weight: Int = 0;
      fn label() -> Text { ret self.name + "}"; }
    }
    @pure
    fn scale(x: Int) -> Int {
      let s = "}{";
      ret x * 2;
    }
    fn weight(x: Int) -> Int
    fn names(xs: Item[]) -> Text[];
    fn parse(t: Text) -> ToonDoc;
    fn pair(a: Int) -> (Int, Text) { ret (a, "x"); }
    fn tally(m: Map[Text, Int]) -> Map[Text, Int] { ret m; }
    fn first(xs: Item[]) -> Item { ret xs[0]; }
    if 1 > 0 {
      let z = 1;
    } else {
      let z = 2;
    }
    fn main() -> Void {
      fx { println(scale(2)); }
    }
    """
)


def fake_bin(tmp: pathlib.Path) -> pathlib.Path:
    fake = tmp / "aether"
    fake.write_text(f"#!/bin/sh\nexec {sys.executable} {FAKE_AETHER} \"$@\"\n")
    fake.chmod(0o755)
    return fake


def test_mask() -> None:
    src = 'let s = "a{\\"b}"; // c { d\n/* e\n} */ x'
    m = r.mask(src)
    assert len(m) == len(src) and m.count("\n") == src.count("\n")
    assert "{" not in m and "}" not in m, m
    assert m.startswith('let s = "') and m.endswith(" x"), m
    assert r.blank("ab\ncd") == "  \n  "


def test_split_and_match() -> None:
    assert r.split_top("Map[Text, Int], (Int, Text), Int") == ["Map[Text, Int]", "(Int, Text)", "Int"]
    assert r.match_close("f(a, (b), [c])x", 1) == 14


def test_scan_decls() -> None:
    m = r.mask(CONTEXT)
    ds = r.scan_decls(m)
    kinds = [(d.kind, d.name) for d in ds]
    assert kinds == [("type", "Item"), ("fn", "scale"), ("fn", "weight"), ("fn", "names"), ("fn", "parse"),
                     ("fn", "pair"), ("fn", "tally"), ("fn", "first"), ("stmt", None), ("fn", "main")], kinds
    by = {d.name: d for d in ds if d.name}
    assert CONTEXT[by["scale"].start:].startswith("@pure"), "the annotation belongs to the function"
    assert by["weight"].signature_only and by["names"].signature_only and not by["scale"].signature_only
    assert CONTEXT[by["names"].start:by["names"].end].endswith(";")
    assert by["pair"].ret == "(Int, Text)" and by["tally"].ret == "Map[Text, Int]" and by["main"].ret == "Void"
    assert [(d.kind, d.name, d.ret) for d in by["Item"].inner if d.kind == "fn"] == [("fn", "label", "Text")]
    stmt = [d for d in ds if d.kind == "stmt"][0]
    assert CONTEXT[stmt.start:stmt.end].rstrip().endswith("}") and "else" in CONTEXT[stmt.start:stmt.end]
    exported = r.scan_decls(r.mask("export fn f() -> Int { ret 1; }\nexport type T { x: Int = 0; }\n"))
    assert [(d.kind, d.name) for d in exported] == [("fn", "f"), ("type", "T")]


def test_default_value() -> None:
    recs = {"Item"}
    cases = {"Int": "0", "Real": "0.0", "Text": '""', "Bool": "false", "Int[]": "[]", "Item[][]": "[]",
             "Map[Text, Int]": "{}", "(Int, Text)": '(0, "")', "Item": "new Item()", "Void": "", "": ""}
    for t, v in cases.items():
        assert r.default_value(t, recs) == v, (t, r.default_value(t, recs))
    for t in ("ToonDoc", "MStream", "Unknown", "(Int, ToonDoc)"):
        assert r.default_value(t, recs) is None, t
    assert r.stub_text("") == "{ ret; }" and r.stub_text("0") == "{ ret 0; }"
    assert r.stub_text(None) == "{ while true { } }"


def test_stub_source() -> None:
    s = r.stub_source(CONTEXT, drop={"tally"}, records=r.declared_types(CONTEXT))
    assert s.text.count("\n") == CONTEXT.count("\n"), "line structure kept"
    lines = s.text.splitlines()
    assert "@pure" in lines[6] and lines[7] == "fn scale(x: Int) -> Int { ret 0; }", lines[6:9]
    assert lines[8].strip() == "" and lines[9].strip() == ""
    assert lines[4].strip() == 'fn label() -> Text { ret ""; }', lines[4]
    assert lines[11] == "fn weight(x: Int) -> Int { ret 0; }", lines[11]
    assert lines[12] == "fn names(xs: Item[]) -> Text[] { ret []; }", lines[12]
    assert lines[13] == "fn parse(t: Text) -> ToonDoc { while true { } }", "no default: a body that never returns"
    assert lines[14] == 'fn pair(a: Int) -> (Int, Text) { ret (0, ""); }'
    assert lines[15].strip() == "", "a dropped declaration is blanked"
    assert lines[16] == "fn first(xs: Item[]) -> Item { ret new Item(); }"
    assert all(not ln.strip() for ln in lines[17:22]), "top-level statements are blanked"
    assert lines[22] == "fn main() -> Void { ret; }" and s.has_main
    assert s.stubbed == ["Item.label", "scale", "weight", "names", "parse", "pair", "first", "main"], s.stubbed
    no_main = r.stub_source(CONTEXT, drop=set(), records=set(), keep_main=False)
    assert not no_main.has_main and "fn main" not in no_main.text
    only = r.stub_named("fn a() -> Int { ret 1; }\nfn b() -> Int {\n  ret 2;\n}\n", {"b"}, set())
    assert only == "fn a() -> Int { ret 1; }\nfn b() -> Int { ret 0; }\n\n\n", repr(only)


def test_check_piece_with_fake() -> None:
    with tempfile.TemporaryDirectory() as d:
        fake = fake_bin(pathlib.Path(d))
        ok = r.check_piece("fn f() -> Int {\n  //! print x\n  ret 1;\n}", "", fake, [], 20)
        assert ok["text"].startswith("check_piece: compiles") and ok["meta"]["added_main"], ok
        # A diagnostic is placed by the synthetic file's layout: piece (3 lines), a blank line, the context.
        ctx = "fn g() -> Int {\n  ret 2;\n}\n//! diag [{\"severity\":\"error\",\"code\":\"TYPE-001\",\"line\":6,\"message\":\"m\"}]\n//! exit 1\n"
        bad = r.check_piece("fn f() -> Int {\n  ret g();\n}", ctx, fake, [], 20)
        assert "context line 2: [TYPE-001] m" in bad["text"], bad["text"]
        assert bad["meta"]["codes"] == ["TYPE-001"] and bad["meta"]["stubbed"] == ["g"], bad["meta"]
        # Two functions: the whole file reports only the first one's error (the compiler stops at a phase);
        # checked alone, the second one's error appears too, and an undeclared name is listed with its arity.
        piece = textwrap.dedent(
            """\
            fn a(x: Int) -> Int {
              //! diag [{"severity":"error","code":"SCOPE-001","line":3,"message":"identifier 'heavy' not in scope."}]
              ret heavy(x, 2);
              //! exit 1
            }
            fn b() -> Int {
              //! diag [{"severity":"error","code":"TYPE-001","line":8,"message":"returns Int, but this is Text"}]
              ret "s";
              //! exit 1
            }
            """
        )
        both = r.check_piece(piece, "", fake, [], 20)
        t = both["text"]
        assert t.startswith("check_piece: 2 errors"), t
        assert "piece line 3: [SCOPE-001]" in t and "piece line 8 (fn b checked alone): [TYPE-001]" in t, t
        assert "not in scope: heavy, called with 2 arguments" in t, t
        assert both["meta"]["isolated_codes"] == ["TYPE-001"]
        assert both["meta"]["undeclared"] == [{"name": "heavy", "arity": 2}]
        # A name the compiler explains (a field, a method) or one that is not called is not a function to write.
        explained = textwrap.dedent(
            """\
            fn a(e: Item) -> Int {
              //! diag [{"severity":"error","code":"SCOPE-001","line":3,"message":"Aether scope error: identifier 'weight' not in scope: 'weight' is a field of Item"},{"severity":"error","code":"SCOPE-001","line":4,"message":"identifier 'isHeavy' not in scope.","hint":"'isHeavy' is a method of Item: call it through self"},{"severity":"error","code":"SCOPE-001","line":5,"message":"identifier 'total' not in scope."}]
              let w = weight + isHeavy();
              ret total;
              //! exit 1
            }
            """
        )
        ex = r.check_piece(explained, "", fake, [], 20)
        assert ex["meta"]["codes"] == ["SCOPE-001"] * 3 and ex["meta"]["undeclared"] == [], ex["meta"]
        assert "No builtin has that name" not in ex["text"], ex["text"]
        # A context declaration the piece redefines is dropped; a main in the context means none is added.
        red = r.check_piece("fn g() -> Int {\n  ret 3;\n}", "fn g() -> Int { ret 2; }\nfn main() -> Void { ret; }\n",
                            fake, [], 20)
        assert red["meta"]["stubbed"] == ["main"] and not red["meta"]["added_main"], red["meta"]


def test_program_tools_with_fake() -> None:
    with tempfile.TemporaryDirectory() as d:
        fake = fake_bin(pathlib.Path(d))
        c = r.check_program("//! print hi\n", fake, ["--deny", "net,proc"], 20)
        assert c["text"] == "check_program: compiles" and c["meta"]["ok"]
        e = r.check_program('//! diag [{"severity":"error","code":"SYN-001","line":4,"message":"bad","hint":"fix it"}]\n//! exit 1\n',
                            fake, [], 20)
        assert e["text"] == "check_program: 1 error\nline 4: [SYN-001] bad\n  hint: fix it", e["text"]
        u = r.check_program("no directives\n", fake, [], 20)
        assert u["text"].startswith("check_program: does not compile\nprogram.aether:1: [SYN-001]"), u["text"]
        assert "aether-doc-bench-" not in u["text"], "temporary paths are scrubbed"
        run = r.run_program("//! print hello\n//! stderr oops\n//! exit 3\n", fake, [], 20)
        assert run["text"] == "run_program: exit status 3\nstdout:\nhello\n\nstderr:\noops\n", repr(run["text"])
        long = r.run_program("//! print " + "x" * 3000 + "\n", fake, [], 20, limit=100)
        assert "...[truncated]..." in long["text"] and len(long["text"]) < 400
        with tempfile.NamedTemporaryFile("w", suffix=".aether", delete=False) as f:
            f.write("//! print hi\n")
        try:
            out = io.StringIO()
            with contextlib.redirect_stdout(out):
                assert r.main(["check-program", "--aether-bin", str(fake), f.name]) == 0
                assert r.main(["run-program", "--aether-bin", str(fake), "--deny", "", f.name, "--json"]) == 0
            assert out.getvalue().startswith("check_program: compiles\n{"), out.getvalue()
        finally:
            os.unlink(f.name)


def look(query: str) -> tuple[str, list[str]]:
    res = r.lookup(query)
    return res["text"], [a["how"] for a in res["meta"]["answers"]]


def test_lookup_knows_every_builtin() -> None:
    ref = r.load_reference()
    appendix = (REPO_ROOT / "docs" / r.FULL_GUIDE).read_text(encoding="utf-8")
    stated = re.search(r"\*\*(\d+)\*\* with a signature below, \*\*(\d+)\*\* whose signatures .*? \*\*(\d+)\*\* more", appendix)
    with_signature, earlier, name_only = map(int, stated.groups())
    assert len(ref.builtins) == with_signature + earlier + name_only, len(ref.builtins)
    bare = [b.name for b in ref.builtins.values() if b.signature is None]
    assert len(bare) == name_only, "a builtin documented in the body has no signature: " + ", ".join(bare)
    for b in ref.builtins.values():
        if b.signature:
            assert b.signature.startswith(b.name + "("), b
    assert ref.builtins["round"].signature == "round(x) -> Int" and ref.builtins["parse_int"].signature == "parse_int(t)"


def test_lookup_builtin() -> None:
    text, how = look("rename_file")
    assert how == ["builtin"] and "`rename_file(from: Text, to: Text) -> Bool` (effectful" in text, text
    assert "renamed" in text and "\n" not in text, "a signature and one line on what it does"
    assert "effectful" not in look("split")[0]
    for q in ("`trim`", "trim(s)", "s.trim()", "trim(s: Text) -> Text", "name: trim", '("trim")', '{"query": "trim"}', "1. trim",
              "```\ntrim\n```", "@trim"):
        assert "`trim(s: Text) -> Text`" in look(q)[0], (q, look(q))
    text, how = look("split, join")
    assert how == ["builtin", "builtin"] and "`split(t, sep)`" in text and "`join(xs: Text[], sep: Text) -> Text`" in text
    text, how = look("a1, b2, c3, d4, e5")
    assert len(how) == r.LOOKUP_MAX_QUERIES and "only the first 4" in text, text
    text, how = look("fopen")  # a real name whose signature the appendix withholds
    assert "signature is not documented" in text and "fopen(" not in text, text


def test_lookup_near_miss() -> None:
    # the names models reached for in the I9-F runs, and what the answer must hold
    wanted = {"rename": "rename_file(", "remove_file": "delete_file(", "file_delete": "delete_file(", "atan": "`arctan`",
              "PI": "arctan(", "ignore": "as a statement", "popcount": "bit_count(", "fileExists": "file_exists(",
              "reverse": "reversed(", "readln": "read_line()", "map_len": "len(", "int_to_real": "real(n)",
              "log": "`ln`", "substring": "s[a..b]", "json_parse": "toon_parse("}
    for name, form in wanted.items():
        text, how = look(name)
        assert how == ["near"] and f"there is no builtin `{name}`" in text and form in text, (name, text)
        assert len(text) < 1500, (name, len(text))
    text, _ = look("file_rename")
    assert text.count("\n- ") == 1 and "rename_file(" in text, "the same words: that builtin alone"
    text, how = look("waxPricePerCandle")
    assert how == ["none"] and "Maps" in text and not r.lookup("waxPricePerCandle")["meta"]["ok"], text


def test_lookup_topic() -> None:
    heads = {"files": "Files and environment", "maps": "Maps", "map": "Maps", "records": "Records", "math": "Math builtins",
             "printing": "Printing and formatting", "loops": "Loops", "par": "Concurrency", "read a file": "Files and environment"}
    for q, head in heads.items():
        text, how = look(q)
        assert how == ["topic"] and text.startswith(f"lookup {q}: {head}"), (q, text[:200])
    assert "write_file(path, text)" in look("files")[0] and "get(m, k, default)" in look("maps")[0]
    for s in r.load_reference().sections:
        text = r.lookup(re.sub(r"[`:,]", " ", s.heading))["text"]
        assert len(text) <= r.LOOKUP_LIMIT_DEFAULT + 400 and text.count("```") % 2 == 0, (s.heading, len(text))
    text, how = look("PAR-002")
    assert how == ["code"] and "[PAR-002]" in text and "PAR-001" not in text, text
    for q in ("", "fn main() -> Void {\n  fx { println(1); }\n}\n"):
        res = r.lookup(q)
        assert not res["meta"]["ok"] and "give the name of a builtin or a topic" in res["text"], res


def test_lookup_answers_from_the_docs() -> None:
    """Every answer comes from the guides in the folder given: none is written in the tool."""
    full = textwrap.dedent(
        """\
        # Aether for LLMs - a test guide

        ## Widgets and gears

        | Builtin | Signature |
        |---|---|
        | `spin_gear(g)` | `(Int) -> Int` — turns gear `g` once |

        ## Shapes

        | Group | Builtins |
        |---|---|
        | round | `disc(r)` (flat), `ball(r)` |

        Write **`disc`** (not `circle`). To flatten a shape, squash it.

        ### Removed spellings

        | Written | Write instead |
        |---|---|
        | `twirl(g)` | `spin_gear(g)` |

        ## Appendix

        <!-- BEGIN GENERATED BUILTIN INVENTORY -->
        ### Documented signatures

        | Signature | Effect |
        |---|---|
        | `spin_gear(g: Int) -> Int` | `fx` |

        ### Documented earlier in this document

        **Core** — `disc`, `ball` *fx*

        ### Name only

        **Core** — `lathe` *fx*
        <!-- END GENERATED BUILTIN INVENTORY -->
        """
    )
    with tempfile.TemporaryDirectory() as d:
        docs = pathlib.Path(d)
        (docs / r.FULL_GUIDE).write_text(full)
        (docs / r.SHORT_GUIDE).write_text("# Aether for LLMs - short\n\n## Widgets\n\nA widget spins.\n")

        def ask(q: str) -> str:
            return r.lookup(q, docs)["text"]

        assert ask("spin_gear") == ("lookup spin_gear: `spin_gear(g: Int) -> Int` (effectful: call it inside `fx { }`): "
                                    "turns gear `g` once"), ask("spin_gear")
        assert ask("disc").startswith("lookup disc: `disc(r)`: round (flat). Write **`disc`** (not `circle`)"), ask("disc")
        assert "`ball(r)` (effectful" in ask("ball") and "`lathe` (effectful) is a builtin" in ask("lathe")
        assert "`twirl(g)`: not Aether; write `spin_gear(g)`" in ask("twirl"), ask("twirl")
        assert "Write **`disc`** (not `circle`)" in ask("circle") and "To flatten a shape, squash it." in ask("flatten")
        assert "- `spin_gear(g: Int) -> Int`" in ask("gearSpin"), ask("gearSpin")
        assert ask("widgets").startswith("lookup widgets: Widgets\nA widget spins."), "the short guide's section comes first"
        assert "[other sections: Widgets and gears]" in ask("widgets")
        assert r.lookup("rename", docs)["meta"]["answers"] == [{"query": "rename", "how": "none"}]
        assert r.lookup_sha256(docs) != r.lookup_sha256()
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            assert r.main(["lookup", "spin_gear", "--docs-dir", str(docs)]) == 0
            assert r.main(["lookup", "rename", "--docs-dir", str(docs), "--json"]) == 1
        assert out.getvalue().startswith("lookup spin_gear: `spin_gear(") and '"how": "none"' in out.getvalue()
    assert r.run_tool("lookup", {"query": "trim"}, pathlib.Path("no-compiler"), [], 1)["meta"]["ok"], "needs no compiler"


def test_real_compiler() -> None:
    bin_path = os.environ.get("AETHER_BIN")
    if not bin_path:
        print("     (skipped: set AETHER_BIN to a real aether to check pieces against it)")
        return
    aether = pathlib.Path(bin_path)
    flags = ["--deny", "net,proc"]
    ctx = textwrap.dedent(
        """\
        type Item {
          name: Text;
          weight: Int;
        }
        fn load(path: Text) -> Item[] {
          let out: Item[] = [];
          ret out;
        }
        fn weight(x: Int) -> Int
        fn names(xs: Item[]) -> Text[];
        """
    )
    good = "fn total(xs: Item[]) -> Int {\n  let s = 0;\n  for it in xs {\n    s = s + weight(it.weight);\n  }\n  ret s;\n}\n"
    res = r.check_piece(good, ctx, aether, flags, 30)
    assert res["meta"]["ok"], res["text"]
    bad = good.replace("weight(it.weight)", "heavy(it.weight, 2)") + "\nfn avg(xs: Item[]) -> Real {\n  ret total(xs) / \"x\";\n}\n"
    res = r.check_piece(bad, ctx, aether, flags, 30)
    assert not res["meta"]["ok"] and res["meta"]["codes"] == ["SCOPE-001"], res
    assert res["meta"]["isolated_codes"] == ["TYPE-001"], res
    assert res["meta"]["undeclared"] == [{"name": "heavy", "arity": 2}], res
    assert "piece line 4: [SCOPE-001]" in res["text"] and "piece line 10 (fn avg checked alone)" in res["text"], res["text"]
    # a @pure stub stays pure: a default return, not a trapping halt
    pure = r.check_piece("@pure\nfn twice(x: Int) -> Int {\n  ret scale(scale(x));\n}\n",
                         "@pure\nfn scale(x: Int) -> Int {\n  ret x * 2;\n}\n", aether, flags, 30)
    assert pure["meta"]["ok"], pure["text"]
    fx = r.check_piece("fn shout(t: Text) -> Void {\n  println(t);\n}\n", "", aether, flags, 30)
    assert fx["meta"]["codes"] == ["FX-001"] and "piece line 2" in fx["text"], fx
    prog = r.run_program("fn main() -> Void {\n  fx { println(\"hi\"); }\n}\n", aether, flags, 30)
    assert prog["text"].startswith("run_program: exit status 0\nstdout:\nhi\n"), prog["text"]
    chk = r.check_program("fn main() -> Void {\n  fx { println(nope); }\n}\n", aether, flags, 30)
    assert "line 2: [SCOPE-001]" in chk["text"], chk["text"]
    # what lookup answers for PI, atan, ignore, rename and remove_file is Aether
    pi = re.search(r"`(let pi: Real = [^;]+;)", r.lookup("PI")["text"]).group(1)
    prog = r.run_program(f"fn main() -> Void {{\n  {pi}\n  fx {{\n    println(format_float(pi, 6), \" \", format_float(4.0 * arctan(1.0), 6));\n"
                         "    write_file(\"a\", \"x\");\n    rename_file(\"a\", \"b\");\n    delete_file(\"b\");\n"
                         "    println(file_exists(\"a\"), file_exists(\"b\"));\n  }\n}\n", aether, flags, 30)
    assert prog["text"].startswith("run_program: exit status 0\nstdout:\n3.141593 3.141593\nfalsefalse\n"), prog["text"]
    print(f"     (checked against {json.dumps(str(aether))})")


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
