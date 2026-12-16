#!/usr/bin/env python3
"""Offline tests for tools/aether_distill.py helpers (no network, no models)."""

from __future__ import annotations

import argparse
import pathlib
import sys
import tempfile
import unittest
from unittest import mock

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(REPO_ROOT / "tools"))
import aether_distill as distill  # noqa: E402


class PromptContradictionTests(unittest.TestCase):
    def test_wrong_literal_line_is_reported(self):
        prompt = "Line 1: `Car 1 -> spot 1`\nLine 2: `Car 4 -> turned away`"
        self.assertEqual(distill.prompt_contradictions(prompt, "Car 1 -> spot 1\nCar 4 -> spot 5\n"),
                         ["Car 4 -> turned away"])

    def test_placeholders_are_wildcards(self):
        prompt = "Line 1: `TANK REPORT`\nLine 2: `Filled: N`\nLine 3: `Lowest: <name>`"
        self.assertEqual(distill.prompt_contradictions(prompt, "TANK REPORT\nFilled: 3\nLowest: Kelp\n"), [])

    def test_quoted_prefix_matches_a_longer_line(self):
        prompt = "Line 2: `Filled: ` followed by the count\nLine 3: `Missing species:` then names"
        self.assertEqual(distill.prompt_contradictions(prompt, "TANK\nFilled: 3\nMissing species: Kelp\n"), [])

    def test_prompt_without_line_specs_passes(self):
        self.assertEqual(distill.prompt_contradictions("Print the total.", "42\n"), [])

    def test_an_index_in_brackets_is_output_not_a_placeholder(self):
        # fv3-20261105 task 0122: the prompt listed a line the program never printed, and `[1]`, `[0]` read as
        # wildcards matched it against `zones[0]/shelves[0]`.
        prompt = "Line 14: `zones[1]/shelves`\nLine 15: `zones[1]/shelves[0]`"
        stdout = "zones[0]/shelves[0]\nzones[1]/shelves\n"
        self.assertEqual(distill.prompt_contradictions(prompt, stdout), ["zones[1]/shelves[0]"])
        self.assertEqual(distill.prompt_contradictions("Line 1: `Picked: [3, 5]`", "Picked: [3, 6]\n"), ["Picked: [3, 5]"])

    def test_a_named_bracket_is_still_a_placeholder(self):
        prompt = "Line 1: `Row [letter] Seat [number] ([count] in row)`\nLine 2: `parent[i]`"
        self.assertEqual(distill.prompt_contradictions(prompt, "Row A Seat 1 (1 in row)\nparent[4]\n"), [])



class CategoryTests(unittest.TestCase):
    def test_map_categories_state_an_output_order(self):
        self.assertEqual(len(distill.MAP_CATEGORIES), 6)
        for c in distill.MAP_CATEGORIES:
            self.assertIn("order", c)
        self.assertFalse(set(distill.MAP_CATEGORIES) & set(distill.CATEGORIES))

    def test_every_feature_category_has_a_form_check(self):
        for feature in distill.FEATURE_CATEGORIES:
            self.assertTrue(feature == "array_param_inplace" or feature in distill._FORM_RES, feature)
        self.assertFalse(set(distill.FEATURE_CATEGORIES.values()) & set(distill.CATEGORIES))


class FormTests(unittest.TestCase):
    """`uses_form`: a feature task's pair must use the 1.1/1.2 form, not a 1.0 way around it."""

    def test_int_map_needs_an_int_keyed_map(self):
        self.assertTrue(distill.uses_form("int_map", "let rooms: Map[Int, Text] = {101: \"a\"};"))
        self.assertFalse(distill.uses_form("int_map", "let rooms: Map[Text, Text] = {}; rooms[int_to_text(101)] = \"a\";"))

    def test_in_place_needs_a_write_to_an_array_parameter_that_is_not_returned(self):
        inplace = "fn bump(xs: Int[]) -> Void { loop i in 0..length(xs) { xs[i] += 1; } }"
        returned = "fn bump(xs: Int[]) -> Int[] { loop i in 0..length(xs) { xs[i] = xs[i] + 1; } ret xs; }"
        counted = "fn rev(xs: Int[]) -> Int { let t: Int = xs[0]; xs[0] = xs[1]; xs[1] = t; ret 1; }"
        grid = "fn mark(g: Int[][], r: Int) -> Void { g[r][0] = 1; }"
        self.assertTrue(distill.uses_form("array_param_inplace", inplace))
        self.assertFalse(distill.uses_form("array_param_inplace", returned))
        self.assertTrue(distill.uses_form("array_param_inplace", counted))
        self.assertTrue(distill.uses_form("array_param_inplace", grid))
        self.assertFalse(distill.uses_form("array_param_inplace", "fn total(xs: Int[]) -> Int { ret sum(xs); }"))

    def test_slices_appends_and_builtins(self):
        self.assertTrue(distill.uses_form("slice_write", "track[1..3] = [21, 22];"))
        self.assertTrue(distill.uses_form("slice_write", "words[j][0..1] = first;"))
        self.assertFalse(distill.uses_form("slice_write", "let part: Int[] = track[1..3];"))
        self.assertTrue(distill.uses_form("list_append_store", "groups[g] += [item];"))
        self.assertFalse(distill.uses_form("list_append_store", "s.cats = s.cats + [cat];"))  # 1.0 data has it
        self.assertTrue(distill.uses_form("list_builtins", "let i: Int = binary_search(ids, q);"))
        own = "fn binary_search(xs: Int[], q: Int) -> Int { ret 0; } fn main() { let i: Int = binary_search(a, 3); }"
        self.assertFalse(distill.uses_form("list_builtins", own))

    def test_a_form_named_in_a_comment_or_a_string_is_not_used(self):
        self.assertFalse(distill.uses_form("list_builtins", "// expect: binary_search(70) = 7\nlet i: Int = 0;"))
        self.assertFalse(distill.uses_form("toon_encode", "println(\"toon_encode(x) prints it\");"))
        self.assertTrue(distill.uses_form("toon_encode", "println(toon_encode(items));"))

    def test_sorted_by_counts_only_beside_a_type_with_methods(self):
        plain = "type P { n: Int; } fn main() { let s: P[] = sorted_by(ps, \"n\"); }"
        methods = "type P { n: Int; fn twice() -> Int { ret self.n * 2; } } fn main() { let s: P[] = sorted_by(ps, \"n\"); }"
        self.assertFalse(distill.uses_form("sorted_by", plain))
        self.assertTrue(distill.uses_form("sorted_by", methods))

    def test_an_ordinary_task_needs_no_form(self):
        self.assertTrue(distill.uses_form("no_such_feature", "fn main() {}"))

    def test_every_coverage_category_has_a_form_check(self):
        special = {"record_methods", "file_roundtrip", "toon_nav"}
        for feature in distill.COVERAGE_CATEGORIES:
            self.assertTrue(feature in special or feature in distill._FORM_RES, feature)
            self.assertEqual(distill.FEATURE_OF[distill.COVERAGE_CATEGORIES[feature]], feature)
        self.assertFalse(set(distill.COVERAGE_CATEGORIES) & set(distill.FEATURE_CATEGORIES))
        self.assertFalse(set(distill.COVERAGE_CATEGORIES.values()) & set(distill.CATEGORIES))

    def test_coverage_forms(self):
        self.assertTrue(distill.uses_form("par_split", "par {\n    tally(a, xs);\n    tally(b, ys);\n}"))
        self.assertTrue(distill.uses_form("par_split", "par r in 0..3 {\n    work(rows[r]);\n}"))
        self.assertFalse(distill.uses_form("par_split", "let parts: Int = 2; fn parse(t: Text) -> Int { ret 0; }"))
        self.assertTrue(distill.uses_form("contracts", "@pre score >= 0\n@post result <= 100\nfn f(score: Int) -> Int {"))
        self.assertFalse(distill.uses_form("contracts", "// @pre score >= 0\nfn f(score: Int) -> Int {"))
        self.assertFalse(distill.uses_form("contracts", "@pure\nfn f(score: Int) -> Int {"))
        inside = "type Shelf {\n    count: Int = 0;\n    fn add(n: Int) -> Void { self.count = self.count + n; ret; }\n}"
        outside = "type Shelf {\n    count: Int = 0;\n}\nfn add(self: Shelf, n: Int) -> Void { ret; }"
        self.assertTrue(distill.uses_form("record_methods", inside))
        self.assertFalse(distill.uses_form("record_methods", outside))
        self.assertTrue(distill.uses_form("file_roundtrip", "write_file(\"a.txt\", t);\nlet ls: Text[] = read_lines(\"a.txt\");"))
        self.assertTrue(distill.uses_form("file_roundtrip", "append_file(p, t);\nlet s: Text = try_read_file(p);"))
        self.assertFalse(distill.uses_form("file_roundtrip", "write_file(\"a.txt\", t);\nprintln(\"done\");"))
        self.assertTrue(distill.uses_form("toon_nav", "let r: ToonNode = toon_parse(doc);\nlet n: Int = toon_get_int_or(r, \"n\", 0);"))
        self.assertFalse(distill.uses_form("toon_nav", "let r: ToonNode = toon_parse(doc);\nlet n: Int = toon_get_int(r, \"n\");"))
        self.assertFalse(distill.uses_form("toon_nav", "let n: Int = toon_get_int_or(r, \"n\", 0);"))

    def test_the_ask_reaches_only_coverage_tasks_that_have_one(self):
        self.assertLessEqual(set(distill.COVERAGE_ASK), set(distill.COVERAGE_CATEGORIES))
        frozen = {"version": "b", "tasks": [
            {"id": "p", "prompt": "Split it.\n", "expected_stdout": "1\n", "features": ["par_split"]},
            {"id": "f", "prompt": "Keep a log.", "expected_stdout": "2\n", "features": ["file_roundtrip"]},
            {"id": "m", "prompt": "Map it.", "expected_stdout": "3\n", "features": ["int_map"]},
            {"id": "o", "prompt": "Plain.", "expected_stdout": "4\n"}]}
        asked, counts = distill.asked_tasks(frozen)
        prompts = {t["id"]: t["prompt"] for t in asked["tasks"]}
        self.assertEqual(prompts["p"], "Split it.\n\n" + distill.COVERAGE_ASK["par_split"])
        self.assertEqual([prompts[k] for k in "fmo"], ["Keep a log.", "Map it.", "Plain."])
        self.assertEqual(counts, {"par_split": 1})
        self.assertEqual([t["expected_stdout"] for t in asked["tasks"]], ["1\n", "2\n", "3\n", "4\n"])
        self.assertEqual(frozen["tasks"][0]["prompt"], "Split it.\n")  # the frozen file is not changed


class ApproveTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = pathlib.Path(tmp.name)
        patcher = mock.patch.object(distill, "DISTILL_DIR", self.root / "distill")
        patcher.start()
        self.addCleanup(patcher.stop)
        self.batch = distill.batch_dir("b")
        self.args = mock.Mock(batch="b", note="x" * 90, force=False)

    def test_an_approved_batch_lands_in_distilled_with_its_provenance(self):
        distill.save_json(self.batch / "provenance.json", {"ok": True, "pool": "large-open",
                                                           "requests_by_model": {"m": 3}, "checked_at": "t"})
        distill.save_json(self.batch / "pairs.json", {"pairs": [{"id": "a", "prompt": "p", "solution": "s"}]})
        self.assertEqual(distill.stage_approve(self.args), 0)
        approved = distill.load_json(self.root / "distilled" / "b.json", None)
        self.assertEqual(approved["provenance"], {"pool": "large-open", "requests_by_model": {"m": 3}, "checked_at": "t"})
        self.assertEqual([p["id"] for p in approved["pairs"]], ["a"])
        with self.assertRaises(SystemExit):  # an approved file is not replaced without --force
            distill.stage_approve(self.args)

    def test_approve_refuses_without_provenance_pairs_or_a_note(self):
        distill.save_json(self.batch / "pairs.json", {"pairs": [{"id": "a"}]})
        with self.assertRaises(SystemExit):
            distill.stage_approve(self.args)
        distill.save_json(self.batch / "provenance.json", {"ok": True})
        distill.save_json(self.batch / "pairs.json", {"pairs": []})
        with self.assertRaises(SystemExit):
            distill.stage_approve(self.args)
        distill.save_json(self.batch / "pairs.json", {"pairs": [{"id": "a"}]})
        with self.assertRaises(SystemExit):
            distill.stage_approve(mock.Mock(batch="b", note="short", force=False))
        self.assertFalse((self.root / "distilled" / "b.json").exists())


class FeatureHarvestTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        patcher = mock.patch.object(distill, "DISTILL_DIR", pathlib.Path(tmp.name))
        patcher.start()
        self.addCleanup(patcher.stop)
        self.batch = distill.batch_dir("b")
        distill.save_json(self.batch / "tasks_frozen.json", {"version": "b", "tasks": [
            {"id": "new", "title": "new", "prompt": "task new", "expected_stdout": "ok\n", "features": ["int_map"]},
            {"id": "old", "title": "old", "prompt": "task old", "expected_stdout": "ok\n", "features": ["int_map"]},
            {"id": "plain", "title": "plain", "prompt": "task plain", "expected_stdout": "ok\n"}]})

    def test_a_feature_task_solved_the_old_way_is_dropped(self):
        distill.save_json(self.batch / "aether.json", report("solver", [
            result("new", "let m: Map[Int, Int] = {};", True),
            result("old", "let m: Map[Text, Int] = {};", True),
            result("plain", SOLVER_PROGRAM, True)], doc_name="card"))
        with mock.patch("builtins.print") as printed:
            distill.stage_harvest(argparse.Namespace(batch="b", split="frozen", skip_provenance=True))
        pairs = distill.load_json(self.batch / "pairs.json", None)["pairs"]
        self.assertEqual([p["id"] for p in pairs], ["new", "plain"])
        self.assertEqual(pairs[0]["_provenance"]["features"], ["int_map"])
        self.assertNotIn("features", pairs[1]["_provenance"])
        self.assertIn("{'int_map': 1}", " ".join(str(c.args[0]) for c in printed.call_args_list))


def python_report(model, programs):
    """A Python-pass report: programs maps task id -> (source, stdout, returncode)."""
    return {"destinations": [{"model": model, "variants": [{"doc_name": "none", "python_baseline_results": [
        {"task_id": i, "attempts": [{"source_code": src, "run": {"returncode": rc, "stdout": out}}]}
        for i, (src, out, rc) in programs.items()]}]}]}


class FreezeTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        patcher = mock.patch.object(distill, "DISTILL_DIR", pathlib.Path(tmp.name))
        patcher.start()
        self.addCleanup(patcher.stop)
        self.batch = distill.batch_dir("b")
        self.ids = ["same", "differ", "second_failed", "second_silent", "missing", "first_failed"]
        distill.save_json(self.batch / "tasks.json", {"version": "b", "tasks": [
            {"id": i, "title": i, "prompt": f"Count the seats in {i}.", "expected_stdout": "",
             "hide_expected_stdout": True} for i in self.ids]})
        first = {i: (f"print('first {i}')", f"answer {i}\n", 0) for i in self.ids}
        first["first_failed"] = ("raise SystemExit(1)", "", 1)
        distill.save_json(self.batch / "python.json", python_report("writer-a", first))

    def write_second(self, **changes):
        second = {i: (f"print('second {i}')", f"answer {i}\n", 0) for i in self.ids if i != "missing"}
        second["differ"] = ("print('second differ')", "another answer\n", 0)
        second["second_failed"] = ("raise SystemExit(1)", "", 1)
        second["second_silent"] = ("pass", "  \n", 0)
        second.update(changes)
        distill.save_json(self.batch / "python2.json", python_report("writer-b", second))

    def freeze(self, agree):
        code = distill.stage_freeze(argparse.Namespace(batch="b", agree=agree))
        return code, {t["id"]: t for t in distill.load_json(self.batch / "tasks_frozen.json", None)["tasks"]}

    def test_without_agree_the_first_program_alone_freezes(self):
        self.write_second()
        code, frozen = self.freeze(False)
        self.assertEqual(code, 0)
        self.assertEqual(set(frozen), set(self.ids) - {"first_failed"})
        self.assertEqual({t["achievability"] for t in frozen.values()}, {"python-agreed-candidate"})

    def test_agree_keeps_only_tasks_both_programs_answer_alike(self):
        self.write_second()
        with mock.patch("builtins.print") as printed:
            code, frozen = self.freeze(True)
        self.assertEqual(code, 0)
        self.assertEqual(set(frozen), {"same"})
        self.assertEqual(frozen["same"]["expected_stdout"], "answer same\n")
        self.assertFalse(frozen["same"]["hide_expected_stdout"])
        self.assertEqual(frozen["same"]["achievability"], "two-python-agreed-candidate")
        said = " ".join(str(c.args[0]) for c in printed.call_args_list)
        for reason in ("'programs disagree': 1", "'second program failed': 2", "'no second program': 1",
                       "'python failed': 1", "2 compared, 0 the same text"):
            self.assertIn(reason, said)

    def test_agree_needs_the_second_report(self):
        with self.assertRaises(SystemExit) as ctx:
            distill.stage_freeze(argparse.Namespace(batch="b", agree=True))
        self.assertIn("python-cmd --second", str(ctx.exception))

    def test_a_second_pass_that_repeats_the_first_freezes_nothing(self):
        distill.save_json(self.batch / "python2.json", distill.load_json(self.batch / "python.json", None))
        with self.assertRaises(SystemExit) as ctx:
            distill.stage_freeze(argparse.Namespace(batch="b", agree=True))
        self.assertIn("repeats the first", str(ctx.exception))
        self.assertFalse((self.batch / "tasks_frozen.json").exists())

    def test_the_second_python_command_writes_its_own_report_with_another_seed(self):
        args = argparse.Namespace(batch="b", destinations="D.json", aether_bin="build/aether")
        with mock.patch("builtins.print") as printed:
            distill.stage_python_cmd(argparse.Namespace(**vars(args), second=False))
            distill.stage_python_cmd(argparse.Namespace(**vars(args), second=True))
        first, note, second = (str(c.args[0]) for c in printed.call_args_list)
        self.assertIn("python.json", first)
        self.assertIn("--seed-base 42", first)
        self.assertIn("independent", note)
        self.assertIn("python2.json", second)
        self.assertIn("--seed-base 43", second)
        self.assertIn(str(self.batch / "tasks.json"), second)   # the file that still hides the expected output


MODEL_PROGRAM = "fn main() { print(\"written by the filter model\"); }"
SOLVER_PROGRAM = "fn main() { print(\"written by the guided solver\"); }"


def report(model, results, doc_name="none"):
    return {"aether_version": "test", "destinations": [{"model": model, "variants": [{"doc_name": doc_name,
                                                                                      "results": results}]}]}


def result(task_id, source, stdout_ok, *, returncode=0, stderr="", **extra):
    return {"task_id": task_id, **extra, "attempts": [{"source_code": source, "run": {
        "exact_stdout_match": stdout_ok, "returncode": returncode, "expected_returncode": 0, "stderr": stderr}}]}


class FilterTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        patcher = mock.patch.object(distill, "DISTILL_DIR", pathlib.Path(tmp.name))
        patcher.start()
        self.addCleanup(patcher.stop)
        self.batch = distill.batch_dir("b")
        ids = ["pass", "coded", "rc", "wrong", "infra", "missing"]
        distill.save_json(self.batch / "tasks_frozen.json", {"version": "b", "tasks": [
            {"id": i, "title": i, "prompt": f"task {i}", "expected_stdout": "ok\n"} for i in ids]})

    def run_filter(self):
        distill.save_json(self.batch / "filter.json", report("tuned", [
            result("pass", MODEL_PROGRAM, True),
            result("coded", MODEL_PROGRAM, False, returncode=1, stderr="error [SYN-001]: expected ;"),
            result("rc", MODEL_PROGRAM, False, returncode=1),
            result("wrong", MODEL_PROGRAM, False),
            result("infra", MODEL_PROGRAM, False, infra_failed=True)]))
        return distill.stage_filter(argparse.Namespace(batch="b"))

    def tasks(self, split):
        return {t["id"]: t for t in distill.load_json(self.batch / f"tasks_{split}.json", None)["tasks"]}

    def test_splits_by_first_attempt_and_class(self):
        self.assertEqual(self.run_filter(), 1)  # two tasks were not measured
        self.assertEqual({i: t["filter"]["first_attempt"] for i, t in self.tasks("failed").items()},
                         {"coded": "coded", "rc": "rc", "wrong": "wrong"})
        self.assertEqual(set(self.tasks("passed")), {"pass"})

    def test_a_task_not_measured_joins_neither_split(self):
        self.run_filter()
        for name in ("infra", "missing"):
            self.assertNotIn(name, self.tasks("failed"))
            self.assertNotIn(name, self.tasks("passed"))

    def list_defect(self, *ids):
        distill.save_json(self.batch / distill.KNOWN_DEFECTS, {"defects": [{"id": i, "why": "contradicts its wording"} for i in ids]})

    def test_a_listed_defect_joins_neither_split(self):
        self.list_defect("wrong", "pass")
        with mock.patch("builtins.print") as printed:
            self.run_filter()
        self.assertEqual(set(self.tasks("failed")), {"coded", "rc"})
        self.assertEqual(set(self.tasks("passed")), set())
        self.assertIn("left out of both splits: 2 tasks", " ".join(str(c.args[0]) for c in printed.call_args_list))

    def test_a_listed_defect_never_becomes_a_pair(self):
        self.run_filter()
        self.list_defect("coded")  # listed after the split was written
        distill.save_json(self.batch / "aether.json", report("solver", [
            result("coded", SOLVER_PROGRAM, True), result("rc", SOLVER_PROGRAM, True)], doc_name="medium"))
        distill.stage_harvest(argparse.Namespace(batch="b", split="failed", skip_provenance=True))
        self.assertEqual([p["id"] for p in distill.load_json(self.batch / "pairs.json", None)["pairs"]], ["rc"])

    def test_a_guided_report_is_refused(self):
        distill.save_json(self.batch / "filter.json", report("tuned", [], doc_name="medium"))
        with self.assertRaises(SystemExit):
            distill.stage_filter(argparse.Namespace(batch="b"))

    def test_the_filter_models_programs_never_reach_a_pair(self):
        self.run_filter()
        distill.save_json(self.batch / "aether.json", report("solver", [
            result("coded", SOLVER_PROGRAM, True), result("rc", SOLVER_PROGRAM, False)], doc_name="medium"))
        distill.stage_harvest(argparse.Namespace(batch="b", split="failed", skip_provenance=True))
        for name in ("tasks_failed.json", "tasks_passed.json", "pairs.json"):
            self.assertNotIn("written by the filter model", (self.batch / name).read_text(encoding="utf-8"))
        pairs = distill.load_json(self.batch / "pairs.json", None)["pairs"]
        self.assertEqual([p["id"] for p in pairs], ["coded"])
        self.assertEqual(pairs[0]["solution"], SOLVER_PROGRAM)
        self.assertEqual(pairs[0]["_provenance"]["filter"], {"model": "tuned", "first_attempt": "coded"})

    def test_harvest_keeps_only_the_chosen_split(self):
        self.run_filter()
        distill.save_json(self.batch / "aether.json", report("solver", [
            result("pass", SOLVER_PROGRAM, True), result("coded", SOLVER_PROGRAM, True)], doc_name="medium"))
        distill.stage_harvest(argparse.Namespace(batch="b", split="passed", skip_provenance=True))
        self.assertEqual([p["id"] for p in distill.load_json(self.batch / "pairs.json", None)["pairs"]], ["pass"])

    def test_a_merged_report_names_each_pairs_solver(self):
        self.run_filter()
        merged = report("solver", [result("coded", SOLVER_PROGRAM, True), result("rc", SOLVER_PROGRAM, True)], doc_name="medium")
        merged["destinations"][0]["variants"][0]["results"][1]["_solver"] = "second"
        distill.save_json(self.batch / "aether.json", merged)
        distill.stage_harvest(argparse.Namespace(batch="b", split="failed", skip_provenance=True))
        self.assertEqual({p["id"]: p["_provenance"]["solver"] for p in distill.load_json(self.batch / "pairs.json", None)["pairs"]},
                         {"coded": "solver", "rc": "second"})


class KnownDefectTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        patcher = mock.patch.object(distill, "DISTILL_DIR", pathlib.Path(tmp.name))
        patcher.start()
        self.addCleanup(patcher.stop)
        for batch, ids in (("one", ["b"]), ("two", ["d", "not in this reading"])):
            distill.save_json(distill.batch_dir(batch) / distill.KNOWN_DEFECTS, {"defects": [{"id": i, "why": "w"} for i in ids]})

    def scored(self, keys, argv):
        with mock.patch("builtins.print") as printed:
            kept = distill.scored_keys(keys, argv)
        return kept, [str(c.args[0]) for c in printed.call_args_list]

    def test_every_batchs_list_is_read(self):
        self.assertEqual(distill.known_defect_ids(), {"b", "d", "not in this reading"})

    def test_a_reading_leaves_listed_tasks_out_in_order_and_says_so(self):
        kept, said = self.scored(["e", "d", "c", "b", "a"], [])
        self.assertEqual(kept, ["e", "c", "a"])
        self.assertEqual(len(said), 1)
        self.assertIn("left out 2 tasks", said[0])
        self.assertIn("--with-defects", said[0])

    def test_with_defects_counts_them_and_says_so(self):
        kept, said = self.scored(["a", "b", "c", "d"], ["--host", "--with-defects"])
        self.assertEqual(kept, ["a", "b", "c", "d"])
        self.assertIn("counting 2 tasks", said[0])

    def test_a_reading_without_listed_tasks_is_silent(self):
        self.assertEqual(self.scored(["a", "c"], []), (["a", "c"], []))


class CommittedDefectListTests(unittest.TestCase):
    """The lists in the repo: every entry names a frozen task of its batch and says why, and the batch says so."""

    def test_each_entry_is_a_frozen_task_with_a_reason(self):
        lists = sorted(distill.DISTILL_DIR.glob(f"*/{distill.KNOWN_DEFECTS}"))
        self.assertTrue(lists)
        for path in lists:
            frozen = {t["id"] for t in distill.load_json(path.parent / "tasks_frozen.json", None)["tasks"]}
            entries = distill.load_json(path, None)["defects"]
            self.assertEqual(len({e["id"] for e in entries}), len(entries), path)
            for entry in entries:
                self.assertIn(entry["id"], frozen, path)
                self.assertGreater(len(entry["why"]), 40, entry["id"])
            self.assertIn(distill.KNOWN_DEFECTS, (path.parent / "README.md").read_text(encoding="utf-8"), path)
            words = ["no", "one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten", "eleven",
                     "twelve"]
            self.assertIn(f"lists {words[len(entries)] if len(entries) < len(words) else len(entries)} of",
                          (path.parent / "known_defects_effect.md").read_text(encoding="utf-8"), path)


if __name__ == "__main__":
    unittest.main()
