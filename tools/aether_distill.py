#!/usr/bin/env python3
"""Distil the guide into the model: verified task -> Aether pairs from a guided model.

The untrained base model writes correct Aether far more often with the guide in
its prompt than a fine-tune does without one. This pipeline harvests that: fresh
tasks, solved twice by independent models, kept only where both agree.

    python3 tools/aether_distill.py BATCH tasks --count 300      # open lane (T'Ra `large-open`) writes task statements
    python3 tools/aether_distill.py BATCH python-cmd               # harness command: MiMo writes Python, output hidden
    python3 tools/aether_distill.py BATCH python-cmd --second      # optional: a second, independent Python pass
    python3 tools/aether_distill.py BATCH freeze                   # Python stdout becomes each task's expected stdout
    python3 tools/aether_distill.py BATCH freeze --agree           # ... only where both Python programs print the same
    python3 tools/aether_distill.py BATCH provenance               # every generation request served by an allowed model?
    python3 tools/aether_distill.py BATCH filter-cmd               # optional: harness command, a fine-tune answers unguided
    python3 tools/aether_distill.py BATCH filter                   # optional: split the frozen tasks by that pass or fail
    python3 tools/aether_distill.py BATCH aether-cmd               # harness command: guided base model writes Aether
    python3 tools/aether_distill.py BATCH harvest                  # exact Aether programs -> instruction pairs

BATCH is a directory under training/distill/. Every stage
reads and writes files there and can be re-run; `tasks` appends until --count.

Filter: a batch aimed at a fine-tune's own failures has that fine-tune answer each frozen task as the board would ask
(no guide, no repair). `filter` writes tasks_failed.json and tasks_passed.json with the model's name and each failure's
class. It reads the model's programs only for pass or fail: they never reach those files or a pair. `aether-cmd --from
failed` and `harvest --from failed` then work on that split.

Correctness: a pair is kept only when the guided model's Aether prints exactly
what an independently written Python program (another model) prints for the same
task statement. Pairs are rendered in the board's own prompt format with no guide
(`build_prompt("none", ...)`), so the fine-tune trains on the shape it is scored
on. Tasks avoid every board and sealed topic, and harvested pairs go through
tools/aether_specialization_check_pairs.py (stdout and similarity gates) before
they can train.

The python-cmd / aether-cmd stages print the harness command rather than running
it: the Python stage should run where model-written Python may execute (a GPU host),
the Aether stage where the guided model is served.

Provenance: task statements come only from the proxy's open lane (T'Ra model
`large-open`, its open-lane proxy target -- AETHER_DISTILL_TRA_TARGET in the private
fleet overlay -- and proxy route default-large-open), whose
pool holds only members marked "training_use": "allowed" (MiMo-V2.6-Flash, MIT;
Bonsai 2 27B, Apache-2.0); it answers 503 rather than fall back to a restricted
or unknown model. Each tasks.json request records the T'Ra job, model and the
target that served it. The proxy's X-Training-Use header does not reach this
tool through T'Ra, so per-request member provenance lives on the proxy host in
~/.openclaw/workspace/dashboard/state/proxy_requests.jsonl: records with
srv=default-large-open carry open_only, training_use, member and model. The
provenance stage reads them.
"""

from __future__ import annotations

import argparse
import json
import pathlib
import random
import re
import sys
import time

_SCRIPT_DIR = pathlib.Path(__file__).resolve().parent
if str(_SCRIPT_DIR) not in sys.path:
    sys.path.insert(0, str(_SCRIPT_DIR))
import aether_doc_bench as adb  # noqa: E402
import aether_specialization_corpus_policy as policy  # noqa: E402
import fleet_env  # noqa: E402

REPO_ROOT = _SCRIPT_DIR.parent
DISTILL_DIR = REPO_ROOT / "training" / "distill"

CATEGORIES = [
    "table-based dynamic programming (counting ways, best totals, reachability) with small fixed inputs",
    "grid simulations on a small fixed 2-D grid (cellular rules, paths, regions, scoring)",
    "number theory and integer arithmetic (divisors, digits, bases, modular patterns)",
    "text processing on short fixed strings (counting, transforming, validating, formatting)",
    "records and aggregation over a fixed list of items (totals, ranking, grouping by a key, filtering)",
    "stack, queue and ring-buffer simulations driven by a fixed list of operations",
    "parsing simple line-based text formats given inline (key=value lines, commands, fixed-width fields)",
    "scheduling and simulation with a fixed timeline of events (queues, timers, resource use)",
    "small combinatorics and recursion (generating or counting arrangements of a few items)",
    "matrix operations on small fixed matrices",
    "finite state machines processing a fixed input sequence",
    "searching and scanning arrays (pairs, windows of fixed size, longest runs, first/last occurrences)",
    "sorting and selection written by hand (insertion, selection, counting sort; ranking with ties)",
    "date-free calendar and time arithmetic in minutes and seconds (no real dates, no leap years)",
]
# Structured-data and file tasks (language 2026-10-17-3+: TOON JSON helpers, one-call file reads).
# --with-toon-files adds each twice, so they make up about a third of a batch.
TOON_FILE_CATEGORIES = [
    "processing a small JSON document given inline (nested objects and arrays; totals, lookups with defaults, "
    "filtering, missing keys)",
    "reading a small JSON data file provided with the exercise and reporting from it (records with optional fields, "
    "grouping, ranking)",
    "reading a small text data file provided with the exercise, one record per line (parse fields, validate, summarise)",
    "converting between a JSON document and formatted text output (tables, key paths, type checks of mixed values)",
]
# Keyed-data categories for language 1.0's Map[Text, T] (D68). The task statements stay language-neutral; Python
# answers with a dict, Aether with a map. Both keep insertion order, so each category asks the task to state its
# output order (first appearance, or sorted) and the two programs agree on it.
MAP_CATEGORIES = [
    "counting and tallying by a text key over a fixed list (word frequencies, votes, item counts); the task states "
    "the output order: first appearance or sorted by key or by count with a tie rule",
    "grouping fixed records by a text key and reporting per-group totals, minimums, maximums or averages; the task "
    "states the output order of the groups",
    "lookups and joins between two small fixed tables keyed by name or code (prices by product, owners by id), "
    "reporting missing keys explicitly, in a stated output order",
    "applying a fixed list of add, remove and transfer operations to named balances or stock levels, then reporting "
    "the final state in a stated order",
    "reverse lookups and simple inverted indexes over a few short fixed texts (which lines contain each word), in a "
    "stated order",
    "two-level grouping (totals per region per product, scores per student per subject), printed in a stated order",
]
DOMAINS = ["a bakery", "a library", "a train network", "a garden", "a warehouse", "a chess club", "a weather station",
           "a music playlist", "a bike-share", "a school timetable", "a parking garage", "a board game", "an orchard",
           "a ferry service", "a recipe book", "a fitness log", "a museum", "a vending machine", "a robot on a grid",
           "a lighthouse", "a beekeeper", "a marathon", "a print shop", "an aquarium", "a mountain hut"]
AVOID = ("factorial; Euclidean GCD alone; FizzBuzz; Fibonacci; Sieve of Eratosthenes; Collatz; Towers of Hanoi; "
         "bubble sort; binary search; N-Queens; coin change; longest increasing subsequence; longest common "
         "subsequence; edit distance; merge sort; quicksort; BFS traversal; Dijkstra; substring search; spiral fill; "
         "expression evaluator; run-length encoding; heaps; topological sort; interval merging; LRU cache; "
         "union-find; sliding window maximum; bracket validation; knapsack; big-number addition; merging k sorted "
         "lists; league tables; tokenizer positions; ledger rounding; Luhn; histogram bins; duration phrases; leap "
         "years; word wrap; semantic versions; CSV quoting; Roman numerals; percentiles")
NO_STRUCTURED = "; JSON or TOON parsing"

# Feature categories for the forms Aether 1.1 and 1.2 added. v3e-20261208, the data every 1.2-era fine-tune trained
# on, holds none of them (training/training_data_recheck_2026-12-08.md; owner, 2026-12-12: teach them). The statements
# stay language-neutral, so Python answers them too; each names a data shape whose most direct Aether 1.2 program uses
# the form. `harvest` keeps a pair from one of these tasks only when its program uses the form (`uses_form`), so a
# batch teaches the form and not a 1.0 way around it. `tasks --features` writes a batch of these alone.
FEATURE_CATEGORIES = {
    "int_map": "counting, grouping or summing values keyed by integer ids or codes (room numbers, years, bib numbers, "
               "product numbers) over 8 to 15 records that the statement writes out in full, one per line; the task states "
               "the output order: first appearance or ascending id",
    "int_map_join": "two small tables of records, written out in the statement, joined on an integer id (orders "
                    "by customer number, readings by sensor number): each output line combines one id's fields from "
                    "both tables, and ids missing from either table are reported explicitly, in a stated order",
    "array_param_inplace": "a helper procedure that updates or rearranges a list in place (reverse a segment, rotate, "
                           "clamp, normalise, swap neighbours), applied several times to the same list, printing the "
                           "list after each step",
    "slice_write": "replacing a run of consecutive elements of a list, or of characters in a short code or label, at "
                   "stated positions, printing the result after each replacement",
    "list_builtins": "queries against a sorted list of numbers: whether each query value is present and at which "
                     "position, where a value would be inserted to keep the order, and the distinct values of a list "
                     "with repeats",
    "list_append_store": "collecting items into per-group lists from a sequence of events written out in the statement (each item appended to "
                         "its group's list, the groups held in a list of lists or keyed by name), then printing each "
                         "group's list",
    "toon_encode": "turning records or lists written out in the statement into compact one-line JSON text (no spaces after commas or colons, "
                   "object keys in a stated order, numbers as written), one JSON line per record or for the whole "
                   "collection",
    "json_escape": "producing JSON text from strings given in the statement that contain double quotes, "
                   "backslashes or line breaks, each one escaped as a JSON string value, in a stated layout",
    "toon_keys": "processing a small JSON object given inline whose keys are not known in advance: listing every key "
                 "in document order with its value's type or total, and treating a missing list as empty",
    "mstream_bytes": "byte-level processing of short ASCII texts given in the statement (checksums, byte sums, XOR "
                     "of a text's bytes, counting byte values, decimal or hex byte dumps of each text)",
    "sorted_by": "ranking 6 to 10 records, written out in full in the statement, one per line, that also carry a "
                 "method computing a derived value (a total, a label), by "
                 "one field with a second field breaking ties (ascending or descending as stated), printing the ranked "
                 "list with each record's derived value",
    "try_write": "writing a small report to a named output file, appending more lines to it, attempting one write "
                 "into a directory that does not exist and reporting that it failed, then printing what the file "
                 "holds and its line count",
}
# Coverage categories for 1.0 features v3e barely holds (training/PLAN-v3f-coverage.md, owner 2026-12-12: "Yes, go
# ahead"): of its 2,356 Aether programs 14 have a `par` block, 10 write a file, 56 give a type a method and about 45
# carry a contract, and the fine-tunes fail I9's programs of those kinds on names and rules they never saw. `tasks
# --coverage` writes a batch of these alone; harvest keeps a pair only if its program uses the feature, as for
# FEATURE_CATEGORIES.
COVERAGE_CATEGORIES = {
    "par_split": "splitting the work over two to four independent parts of data written out in the statement (one "
                 "part per region, shift, sensor or team): each part's totals or statistics are computed separately "
                 "into a result of its own, then the parts' results are combined and printed in a stated order",
    "file_roundtrip": "keeping a small log or report in files in the program's own working directory: writing a "
                      "file, appending lines to it, reading the lines back to compute a summary, renaming or deleting "
                      "a file and checking which named files exist, then printing what was found in a stated layout",
    "record_methods": "6 to 10 records written out in full in the statement, one per line, whose type carries the "
                      "operations on it (a derived total, a status label, an update applied by a list of events "
                      "written out in the statement), printing each record's state in a stated order",
    "contracts": "functions whose inputs and results must satisfy stated conditions (a score between 0 and 100, a "
                 "non-empty list, a result no larger than its input), applied to data written out in the "
                 "statement, printing every result in a stated layout",
    "toon_nav": "reading values from a small nested JSON document written out in the statement, where some records "
                "lack some keys or nested objects: each missing value takes a stated default, and the program prints "
                "one line per record in a stated layout",
}
# The coverage pilot (2026-12-12) showed the statements alone do not ask for the feature: the guided 27B answered 19
# of 19 par_split and 18 of 18 record_methods tasks exactly, every one sequentially or with free functions, so harvest
# kept none. `ask` writes tasks_asked.json, the frozen tasks with this line added to the prompt, for the solvers and
# for the pair (harvest --from asked), as I9's specifications name the features a program must use. The expected
# output is unchanged: the ask changes how the program is written, not what it prints.
COVERAGE_ASK = {
    "par_split": "Compute each part in a function of its own that writes into a record of its own, call those "
                 "functions together in one `par` block, and combine the parts' results after the block.",
    "record_methods": "Give the record type methods of its own for these operations, and call them on each record.",
    "contracts": "State each function's conditions as `@pre` and `@post` annotations on it.",
}
FEATURE_OF = {text: feature for feature, text in {**FEATURE_CATEGORIES, **COVERAGE_CATEGORIES}.items()}
# JSON is the point, so the avoid list allows it
FEATURE_STRUCTURED = {"toon_encode", "json_escape", "toon_keys", "toon_nav"}
FEATURE_LANGUAGE = (" Maps may also be keyed by integers, a program can write files and check whether each write "
                    "succeeded, and a text can be read as bytes.")
COVERAGE_LANGUAGE = (" A program can also run several of its own functions at the same time and wait for all of "
                     "them, write, append to, rename and delete files in its working directory, give a record type "
                     "methods of its own, and state conditions on a function's inputs and result.")
_BR = r"\[(?:[^\[\]\n]|\[[^\[\]\n]*\])*\]"  # one bracketed index, which may hold one more
_FORM_RES = {
    "int_map": r"Map\[\s*Int\s*,",
    "int_map_join": r"Map\[\s*Int\s*,",
    "slice_write": rf"\w(?:{_BR})*\[[^\]\n]*\.\.[^\]\n]*\]\s*=(?!=)",
    "list_builtins": r"\b(?:binary_search|lower_bound|unique)\(",
    # 1.1's `xs += [x]`. A list `+` stored back into a field or element (`s.cats = s.cats + [c]`) is in 1.0 data
    # already, so it does not count.
    "list_append_store": r"\+=\s*\[",
    "toon_encode": r"\btoon_encode\(",
    "json_escape": r"\bjson_escape\(",
    "toon_keys": r"\btoon_keys\(",
    "mstream_bytes": r"\b(?:mstream_byte_at|mstream_bytes|mstream_write_bytes)\(",
    "sorted_by": r"\bsorted_by(?:_desc)?\(",
    "try_write": r"\btry_(?:write_file|append_file|mstream_save)\(",
    # Coverage categories (the patterns of I9's feature checks, bench/open_programs on the i9 branch)
    "par_split": r"\bpar\s*(?:\{|\w+\s+in\b)",
    "contracts": r"(?m)^\s*@(?:pre|post)\b",
}
_TYPE_WITH_METHOD = r"\btype\s+\w+\s*\{[^}]*\bfn\b"
_FILE_WRITE = r"\b(?:try_)?(?:write_file|append_file)\("
_FILE_READ = r"\b(?:try_)?(?:read_file|read_lines)\("
_TOON_DEFAULT = r"\btoon_(?:key_or|get_(?:text|int|real|bool)_or)\("


def _inplace_array_writes(source: str) -> bool:
    """A function that writes into an array parameter and never returns it: D122's in-place form (the caller's array
    changes; one that returns the array, `xs = f(xs)`, still works on a copy)."""
    for m in re.finditer(r"\bfn\s+\w+\s*\(([^)]*)\)[^{\n]*\{", source):
        params = re.findall(r"(\w+)\s*:\s*\w+\s*(?:\[\s*\])+", m.group(1))
        depth, i = 1, m.end()
        while i < len(source) and depth:
            depth += {"{": 1, "}": -1}.get(source[i], 0)
            i += 1
        body = source[m.end():i]
        for p in params:
            q = re.escape(p)
            if (re.search(rf"\b{q}(?:\s*{_BR})+\s*[-+*/]?=(?!=)", body)
                    and not re.search(rf"\bret\s+{q}\s*;", body)):
                return True
    return False


def uses_form(feature: str, source: str) -> bool:
    """Whether an Aether program uses the form a feature category teaches (an unknown feature passes)."""
    # A form named in a comment or a string is not used.
    source = re.sub(r"//[^\n]*", "", re.sub(r'"(?:[^"\\\n]|\\.)*"', '""', source))
    if feature == "array_param_inplace":
        return _inplace_array_writes(source)
    if feature == "list_builtins" and re.search(r"\bfn\s+(?:binary_search|lower_bound|unique)\b", source):
        return False  # the program's own function of that name, not the builtin
    if feature == "sorted_by" and not re.search(_TYPE_WITH_METHOD, source):
        return False  # 1.0 data sorts plain records already; 1.1 (D102) made it right for a type with methods
    if feature == "record_methods":  # a method inside the type (a top-level fn taking `self` is not one)
        return re.search(_TYPE_WITH_METHOD, source) is not None
    if feature == "file_roundtrip":  # the program writes its own file and reads it back
        return re.search(_FILE_WRITE, source) is not None and re.search(_FILE_READ, source) is not None
    if feature == "toon_nav":  # a parsed document read with a default for a missing value
        return re.search(r"\btoon_parse\(", source) is not None and re.search(_TOON_DEFAULT, source) is not None
    pattern = _FORM_RES.get(feature)
    return True if pattern is None else re.search(pattern, source) is not None

TASK_PROMPT = """You write programming exercises for a benchmark of a small, simple, statically typed imperative \
language. It has functions (including nested helper functions), loops, if/else, Int, Real, Bool and Text values, \
arrays and 2-D arrays, records with fields, maps keyed by text, a small standard library (string helpers, sums, \
sorting, searching), JSON document helpers and one-call file reading. It has no regular expressions and no \
exceptions.{language}

Write {k} new exercises. Category: {category}. Set each one in a different everyday setting; suggestions: {domains}.

Rules for every exercise:
- Self-contained: all input data is written literally in the statement (at most about 20 values or a short text){file_rule}. \
No user input, no randomness, no clocks, no network.
- Exactly one correct output. Specify the EXACT output format line by line: labels, separators, spacing, order. \
If a Real is printed, say how many decimal places, and choose data so no value falls exactly halfway when rounded.
- Between 2 and 15 output lines. No trailing spaces. Do not state the expected output and do not hint at an \
implementation.
- Solvable with loops, arrays and helper functions in about 20-60 lines.
- Avoid these topics entirely: {avoid}.
- Avoid these titles, already used: {used}.

Return only a JSON array of objects with keys "title" (short, unique) and "prompt" (the full statement){files_key}. \
No commentary, no Markdown fences."""
FILE_RULE = (", or, for an exercise that reads a file, in one small input file you supply (at most 30 lines; the "
             "statement names the file and describes its format; never paste the file's content into the statement)")
FILES_KEY = (", plus \"files\" (an object mapping the one file name to its full content) for an exercise that reads a "
             "file")


def batch_dir(name: str) -> pathlib.Path:
    path = DISTILL_DIR / name
    path.mkdir(parents=True, exist_ok=True)
    return path


# A task writer sometimes spells out the exact output lines in the prompt ("Line 3: `Car 4 -> turned away`") and
# gets one wrong; the Python program then prints the true value and the pair teaches a prompt that contradicts its
# answer. Placeholders (N, <name>, {x}, [count], ...) in a quoted line are wildcards. A bracket is one only when it
# names something: `[0]` and `[3, 5]` are output, and reading them as wildcards let `zones[1]/shelves[0]` pass for a
# line the program never printed (fv3-20261105, task 0122).
_PLACEHOLDER = re.compile(r"<[^>]*>|\{[^}]*\}|\[[A-Za-z][^\]]*\]|\b[A-Z]{1,3}\b|\b[a-z]\b|\.\.\.|\u2026")


def _template_re(snippet: str) -> re.Pattern:
    parts, pos = [], 0
    for m in _PLACEHOLDER.finditer(snippet):
        parts += [re.escape(snippet[pos:m.start()]), r".+?"]
        pos = m.end()
    parts.append(re.escape(snippet[pos:]))
    # "`Filled: ` followed by the count" quotes a prefix, not a whole line.
    prefix = snippet != snippet.rstrip() or snippet.rstrip().endswith(":")
    return re.compile("^" + "".join(parts) + (".*" if prefix else "$"))


def prompt_contradictions(prompt: str, stdout: str) -> list[str]:
    """Quoted `Line N:` output lines in the prompt that no line of stdout matches."""
    lines = stdout.splitlines()
    snippets = re.findall(r"Line \d+:\s*`([^`\n]*)`", prompt)
    return [s for s in snippets if s not in lines and not any(_template_re(s).match(line) for line in lines)]


KNOWN_DEFECTS = "known_defects.json"


def known_defect_ids() -> set[str]:
    """Frozen tasks whose expected output contradicts their own wording, as each batch's known_defects.json lists them.

    Every prompt showed that output beside the wording, so no answer to such a task can be scored fairly."""
    return {entry["id"] for path in sorted(DISTILL_DIR.glob(f"*/{KNOWN_DEFECTS}"))
            for entry in load_json(path, {}).get("defects", [])}


def scored_keys(keys, argv: list[str] | None = None) -> list[str]:
    """The task ids a reading counts: `keys` in their order, without the known defects. Says on stdout what it did.

    A study's script calls this once it has checked that its reports cover the whole task file. `--with-defects` on the
    command line counts every task, which gives a figure as it was recorded before the list existed."""
    keys = list(keys)
    defects = known_defect_ids() & set(keys)
    if not defects:
        return keys
    if "--with-defects" in (sys.argv[1:] if argv is None else argv):
        print(f"note: counting {len(defects)} tasks that {KNOWN_DEFECTS} lists as defective (--with-defects)")
        return keys
    print(f"note: left out {len(defects)} tasks with a defective expected output ({KNOWN_DEFECTS}); --with-defects counts them")
    return [k for k in keys if k not in defects]


def load_json(path: pathlib.Path, default):
    return json.loads(path.read_text(encoding="utf-8")) if path.exists() else default


def save_json(path: pathlib.Path, data) -> None:
    path.write_text(json.dumps(data, indent=1, ensure_ascii=False) + "\n", encoding="utf-8")


def word_shingles(text: str, n: int = 5) -> set:
    words = re.findall(r"[a-z0-9]+", text.lower())
    return {tuple(words[i:i + n]) for i in range(len(words) - n + 1)}


def jaccard(a: set, b: set) -> float:
    return len(a & b) / len(a | b) if a and b else 0.0


def board_prompts() -> list[tuple[str, set]]:
    out = []
    for manifest in policy.default_board_manifests():
        for task in policy.load_tasks(manifest):
            out.append((f"{manifest.stem}:{task.get('id')}", word_shingles(task.get("prompt") or "")))
    return out


def parse_task_array(text: str) -> list[dict]:
    text = adb.strip_markdown_fences(text or "").strip()
    start, end = text.find("["), text.rfind("]")
    if start == -1 or end <= start:
        return []
    try:
        items = json.loads(text[start:end + 1])
    except json.JSONDecodeError:
        return []
    return [i for i in items if isinstance(i, dict) and isinstance(i.get("title"), str) and isinstance(i.get("prompt"), str)]


def tra_destination(model: str, target: str, temperature: float, max_tokens: int) -> adb.Destination:
    return adb.Destination(destination_id=f"distill-{model}", kind="tra_queue", model=model,
                           base_url=fleet_env.get("TRA_QUEUE_URL"), temperature=temperature,
                           max_output_tokens=max_tokens, request_timeout_seconds=1800, preferred_targets=[target],
                           extra_body={"disable_thinking": True, "submitter": "aether-distill"})


def stage_tasks(args) -> int:
    out = batch_dir(args.batch)
    tasks_path = out / "tasks.json"
    doc = load_json(tasks_path, {"version": args.batch, "description": "distillation tasks (generated)", "tasks": []})
    tasks = doc["tasks"]
    boards = board_prompts()
    # Earlier batches count as duplicates too: a later batch aimed at the same categories must not
    # re-ask their tasks.
    prior = [t for other in sorted(out.parent.glob("*/tasks.json")) if other.parent != out
             for t in load_json(other, {"tasks": []})["tasks"]]
    prior_shingles = [(t["title"].lower(), word_shingles(t["prompt"])) for t in prior]
    rng = random.Random(len(tasks) + 7)
    dest = tra_destination(args.model, args.target, 0.8, 8000)
    log = open(out / "tasks.log", "a", encoding="utf-8")
    rejected = {"duplicate": 0, "board": 0, "short": 0}
    while len(tasks) < args.count:
        rotation = CATEGORIES + (TOON_FILE_CATEGORIES * 2 if args.with_toon_files else [])
        rotation += MAP_CATEGORIES * 2 if args.with_maps else []
        if args.features:
            rotation = list(FEATURE_CATEGORIES.values())
        if args.coverage:
            rotation = list(COVERAGE_CATEGORIES.values()) + (rotation if args.features else [])
        if args.category:
            # Aim a batch at categories where the guided solver's yield (and the fine-tune) was weakest.
            rotation = [c for c in rotation
                        if any(k.lower() in c.lower() or k == FEATURE_OF.get(c) for k in args.category)]
            if not rotation:
                raise SystemExit(f"--category {args.category} matches no category")
        category = rotation[len(doc.get("requests", [])) % len(rotation)]
        feature = FEATURE_OF.get(category)
        structured = category in TOON_FILE_CATEGORIES or feature in FEATURE_STRUCTURED
        files_ok = category in TOON_FILE_CATEGORIES and "file" in category
        avoid = AVOID + ("" if structured else NO_STRUCTURED)
        if feature == "list_builtins":  # the builtin is the point; the board topic is a hand-written search
            avoid = avoid.replace("binary search; ", "")
        used = "; ".join(t["title"] for t in tasks[-60:]) or "none yet"
        prompt = TASK_PROMPT.format(k=args.per_request, category=category, domains=", ".join(rng.sample(DOMAINS, 5)),
                                    avoid=avoid, used=used,
                                    language=(COVERAGE_LANGUAGE if feature in COVERAGE_CATEGORIES
                                              else FEATURE_LANGUAGE if feature else ""),
                                    file_rule=FILE_RULE if files_ok else "", files_key=FILES_KEY if files_ok else "")
        started = time.time()
        try:
            reply = adb.invoke_tra_queue(prompt, dest)
        except Exception as exc:  # noqa: BLE001 - a failed request is logged and retried
            log.write(f"request failed: {exc}\n")
            time.sleep(10)
            continue
        doc.setdefault("requests", []).append({"t0": round(started, 1), "t1": round(time.time(), 1),
                                               "model": args.model, "job": reply.get("response_id")})
        items = parse_task_array(reply.get("raw_text", ""))
        kept = 0
        for item in items:
            shingles = word_shingles(item["prompt"])
            if len(item["prompt"]) < 80:
                rejected["short"] += 1
                continue
            if any(jaccard(shingles, word_shingles(t["prompt"])) >= 0.5 or t["title"].lower() == item["title"].lower()
                   for t in tasks) or any(jaccard(shingles, s) >= 0.5 or title == item["title"].lower()
                                          for title, s in prior_shingles):
                rejected["duplicate"] += 1
                continue
            if any(jaccard(shingles, ref) >= 0.35 for _, ref in boards):
                rejected["board"] += 1
                continue
            files = item.get("files") if files_ok else None
            if files is not None:
                ok = (isinstance(files, dict) and len(files) == 1
                      and all(isinstance(k, str) and re.fullmatch(r"[A-Za-z0-9_.-]{1,40}", k) and k in item["prompt"]
                              and isinstance(v, str) and 0 < v.count("\n") + 1 <= 30 for k, v in files.items()))
                if not ok:
                    rejected["bad_file"] = rejected.get("bad_file", 0) + 1
                    continue
            task = {"id": f"dst_{args.batch.replace('-', '_')}_{len(tasks):04d}", "title": item["title"].strip(),
                    "prompt": item["prompt"].strip(), "expected_stdout": "", "hide_expected_stdout": True,
                    "reference_solution": "", "category": category, "achievability": "distill-candidate"}
            if feature:
                task["features"] = [feature]
            if files:
                task["files"] = {k: v if v.endswith("\n") else v + "\n" for k, v in files.items()}
            tasks.append(task)
            kept += 1
        save_json(tasks_path, doc)
        log.write(f"{time.strftime('%H:%M:%S')} {category[:40]!r}: {len(items)} returned, {kept} kept, "
                  f"{len(tasks)} total, {time.time() - started:.0f}s, rejected so far {rejected}\n")
        log.flush()
        print(f"{len(tasks)}/{args.count} tasks ({kept} kept of {len(items)}; rejected {rejected})", flush=True)
    return 0


# Runs on the proxy host: which pool members served requests inside the windows,
# mapped to the model each member serves (from the routes file).
PROVENANCE_PROBE = r"""
import json, os, sys
windows, pool, log_path, routes_path = json.loads(sys.argv[1]), sys.argv[2], sys.argv[3], sys.argv[4]
models = {}
def walk(o):
    if isinstance(o, dict):
        up = o.get("upstream") or o.get("_parked_upstream")
        if isinstance(up, str) and "default_model" in o:
            models[up.split("://", 1)[-1].rstrip("/")] = o["default_model"]
        for v in o.values():
            walk(v)
    elif isinstance(o, list):
        for v in o:
            walk(v)
walk(json.load(open(os.path.expanduser(routes_path))))
counts, uses = {}, {}
for line in open(os.path.expanduser(log_path)):
    try:
        r = json.loads(line)
    except ValueError:
        continue
    if r.get("pool") != pool or not any(a <= r.get("t", 0) <= b for a, b in windows):
        continue
    member = str(r.get("member"))
    key = r.get("model") or models.get(member) or models.get(member.split("/", 1)[0]) or ("unknown member " + member)
    counts[key] = counts.get(key, 0) + 1
    use = r.get("training_use", "not logged")
    uses[use] = uses.get(use, 0) + 1
print(json.dumps({"counts": counts, "training_use": uses}))
"""


def stage_provenance(args) -> int:
    """Refuse a batch any of whose generation requests a restricted model may have served.

    The proxy log does not say which client sent a request, so every request to the
    pool inside the batch's windows counts: one served by a model outside --allow
    fails the batch, whoever sent it.
    """
    out = batch_dir(args.batch)
    windows = []
    if args.since and args.until:
        windows.append((args.since, args.until))
    else:
        for r in load_json(out / "tasks.json", {}).get("requests", []):
            windows.append((r["t0"] - 5, r["t1"] + 5))
        report = load_json(out / "python.json", None)
        if report:
            windows.append((report["created_at_unix"] - 5, report.get("updated_at_unix", time.time()) + 5))
        # Aether solves the open lane served (e.g. aether_mimo.json for the base's leftovers) train too.
        for path in sorted(out.glob("aether*.json")):
            report = load_json(path, None)
            if report and report["destinations"][0].get("model") == args.model:
                windows.append((report["created_at_unix"] - 5, report.get("updated_at_unix", time.time()) + 5))
    if not windows:
        raise SystemExit("no request windows recorded; pass --since/--until (epoch seconds)")
    import subprocess
    import shlex
    remote = " ".join(shlex.quote(a) for a in ["python3", "-", json.dumps(windows), args.pool, args.proxy_log,
                                                args.proxy_routes])
    probe = subprocess.run(["ssh", "-o", "BatchMode=yes", args.proxy_host, remote],
                           input=PROVENANCE_PROBE, text=True, capture_output=True, timeout=300)
    if probe.returncode != 0:
        raise SystemExit(f"provenance probe failed: {probe.stderr.strip()[:300]}")
    found = json.loads(probe.stdout)
    counts, uses = found["counts"], found["training_use"]
    allowed = set(args.allow)
    bad = {model: n for model, n in counts.items() if model not in allowed}
    # Records from before the proxy logged training_use (2026-10-17) say "not logged".
    bad_use = {use: n for use, n in uses.items() if use not in ("allowed", "not logged")}
    verdict = {"ok": not bad and not bad_use and bool(counts), "pool": args.pool, "allowed_models": sorted(allowed),
               "windows": windows, "requests_by_model": counts, "requests_by_training_use": uses,
               "disallowed": bad, "disallowed_training_use": bad_use,
               "checked_at": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime())}
    save_json(out / "provenance.json", verdict)
    print(json.dumps(verdict, indent=1))
    return 0 if verdict["ok"] else 1


def harness_cmd(args, *, tasks: str, report: str, extra: list[str], seed_base: int = 42) -> str:
    return " ".join(["python3 -u tools/aether_doc_bench.py", "--destinations-config", args.destinations,
                     "--tasks", tasks, "--repeats 1", f"--seed-base {seed_base}", "--aether-bin", args.aether_bin,
                     "--allow-skew --keep-loaded --resume", "--output-json", report, *extra, "--text-summary"])


def stage_python_cmd(args) -> int:
    """The harness command for the Python pass. --second: the same tasks again into python2.json, for
    `freeze --agree`. The task file still hides the expected output, so the second program is written without
    the first one's answer; it is independent only if --destinations names another model for it, or the same
    model samples (a temperature above zero; the seed base differs)."""
    out = batch_dir(args.batch)
    second = getattr(args, "second", False)
    if second:
        print("the second pass must be independent of the first: point --destinations at another model, or at "
              "the same one with a temperature above zero", file=sys.stderr)
    print(harness_cmd(args, tasks=str(out / "tasks.json"), report=str(out / ("python2.json" if second else "python.json")),
                      extra=["--docs none --python-baseline --skip-aether --repair-attempts 0 --allow-broken-oracle"],
                      seed_base=43 if second else 42))
    return 0


def python_first_attempts(report: dict) -> dict[str, dict]:
    """Task id -> the Python pass's first attempt: its program text and its run."""
    out = {}
    for result in report["destinations"][0]["variants"][0].get("python_baseline_results", []):
        attempt = (result.get("attempts") or [result])[0]
        out[result.get("task_id")] = {"source": attempt.get("source_code") or result.get("source_code") or "",
                                      "run": attempt.get("run") or result.get("run") or {}}
    return out


def asked_tasks(frozen: dict) -> tuple[dict, dict]:
    """The frozen tasks with COVERAGE_ASK's line added to each coverage task that has one, and the count per feature."""
    tasks, counts = [], {}
    for task in frozen["tasks"]:
        feature = (task.get("features") or [None])[0]
        ask = COVERAGE_ASK.get(feature)
        if ask:
            task = {**task, "prompt": task["prompt"].rstrip() + "\n\n" + ask}
            counts[feature] = counts.get(feature, 0) + 1
        tasks.append(task)
    return {**frozen, "description": "frozen tasks with the coverage asks (COVERAGE_ASK)", "tasks": tasks}, counts


def stage_ask(args) -> int:
    out = batch_dir(args.batch)
    frozen = load_json(out / "tasks_frozen.json", None)
    if frozen is None:
        raise SystemExit("no tasks_frozen.json yet: run the freeze stage first")
    asked, counts = asked_tasks(frozen)
    save_json(out / "tasks_asked.json", asked)
    print(f"tasks_asked.json: {len(asked['tasks'])} tasks, the ask added to {sum(counts.values())} ({counts}); "
          "solve and harvest with --from asked")
    return 0


def stage_freeze(args) -> int:
    out = batch_dir(args.batch)
    tasks = {t["id"]: t for t in load_json(out / "tasks.json", {"tasks": []})["tasks"]}
    report = load_json(out / "python.json", None)
    if report is None:
        raise SystemExit("no python.json yet: run the python-cmd command first")
    board_stdout = {t.get("expected_stdout") for m in policy.default_board_manifests() for t in policy.load_tasks(m)}
    # --agree: one program's output is an answer, not a checked answer. Where the writer's wording and the first
    # program part ways (a repeated seat counted twice, a cell read as column then row), a second program written
    # from the same wording usually prints something else, and the task is dropped instead of frozen wrong.
    agree = getattr(args, "agree", False)
    second = None
    if agree:
        second_report = load_json(out / "python2.json", None)
        if second_report is None:
            raise SystemExit("no python2.json yet: run the `python-cmd --second` command first")
        second = python_first_attempts(second_report)
    elif (out / "python2.json").exists():
        print("note: python2.json is here but --agree was not given; freezing on the first program alone")
    frozen, reasons, compared, same_text = [], {}, 0, 0
    for task_id, first in python_first_attempts(report).items():
        run = first["run"]
        stdout = run.get("stdout") or ""
        task = tasks.get(task_id)
        why = None
        if task is None:
            why = "unknown task"
        elif run.get("returncode") != 0:
            why = "python failed"
        elif not stdout.strip():
            why = "no output"
        elif stdout.count("\n") > 30 or len(stdout) > 1500:
            why = "output too long"
        elif "Traceback" in stdout or stdout in board_stdout:
            why = "unusable output"
        elif prompt_contradictions(task.get("prompt", ""), stdout):
            why = "prompt contradicts output"
        elif second is not None:
            other = second.get(task_id)
            other_run = (other or {}).get("run") or {}
            if other is None:
                why = "no second program"
            elif other_run.get("returncode") != 0 or not (other_run.get("stdout") or "").strip():
                why = "second program failed"
            else:
                compared += 1
                same_text += bool(first["source"].strip()) and other["source"].strip() == first["source"].strip()
                if other_run.get("stdout") != stdout:
                    why = "programs disagree"
        if why:
            reasons[why] = reasons.get(why, 0) + 1
            continue
        frozen.append(task | {"expected_stdout": stdout, "hide_expected_stdout": False,
                              "achievability": "two-python-agreed-candidate" if agree else "python-agreed-candidate"})
    if compared and same_text == compared:
        raise SystemExit(f"the second pass repeats the first: all {compared} programs are the same text, so their "
                         "agreement checks nothing. Use another model, or a temperature above zero; nothing was frozen")
    save_json(out / "tasks_frozen.json", {"version": args.batch, "description": "distillation tasks with the "
                                          "independent Python program's stdout as expected output"
                                          + (", kept only where a second Python program printed the same" if agree else ""),
                                          "tasks": frozen})
    print(f"frozen {len(frozen)} of {len(tasks)} tasks; dropped {reasons}")
    if agree:
        print(f"second program: {compared} compared, {same_text} the same text as the first")
    return 0


def stage_filter_cmd(args) -> int:
    out = batch_dir(args.batch)
    print(harness_cmd(args, tasks=str(out / "tasks_frozen.json"), report=str(out / "filter.json"),
                      extra=["--docs none --repair-attempts 0"]))
    return 0


def filter_failure_class(run: dict) -> str | None:
    """None for a pass; otherwise coded, rc or wrong, as the fine-tune RESULTS tables count them."""
    if run.get("exact_stdout_match") and run.get("returncode") == run.get("expected_returncode"):
        return None
    if re.search(r"\b[A-Z]{2,}-\d{3}\b", str(run.get("stderr") or "")):
        return "coded"
    return "wrong" if run.get("returncode") in (None, run.get("expected_returncode")) else "rc"


def stage_filter(args) -> int:
    out = batch_dir(args.batch)
    frozen = load_json(out / "tasks_frozen.json", None)
    report = load_json(out / "filter.json", None)
    if frozen is None or report is None:
        raise SystemExit("need tasks_frozen.json and filter.json: run freeze and the filter-cmd command first")
    destination = report["destinations"][0]
    variant = destination["variants"][0]
    if variant.get("doc_name") != "none":
        raise SystemExit(f"filter.json has a guide ({variant.get('doc_name')}): the filter is unguided")
    results = {r.get("task_id"): r for r in variant["results"]}
    model = destination.get("model")
    failed, passed, classes, unmeasured = [], [], {}, []
    defects = known_defect_ids()
    for task in frozen["tasks"]:
        # A task with a defective expected output joins neither split: a failure on it must not be aimed at.
        if task["id"] in defects:
            continue
        result = results.get(task["id"])
        attempts = (result or {}).get("attempts") or []
        # A task the harness could not measure says nothing about the model, so it joins neither split.
        if result is None or result.get("infra_failed") or not attempts:
            unmeasured.append(task["id"])
            continue
        failure = filter_failure_class(attempts[0].get("run") or {})
        if failure is None:
            passed.append(task | {"filter": {"model": model, "first_attempt": "pass"}})
        else:
            classes[failure] = classes.get(failure, 0) + 1
            failed.append(task | {"filter": {"model": model, "first_attempt": failure}})
    for name, tasks in (("failed", failed), ("passed", passed)):
        save_json(out / f"tasks_{name}.json", frozen | {"description": f"frozen tasks {model} {name} unguided",
                                                        "tasks": tasks})
    measured = len(failed) + len(passed)
    print(f"{model}: failed {len(failed)} of {measured} measured ({100 * len(failed) / max(measured, 1):.0f}%), "
          f"by class {classes}; unmeasured {len(unmeasured)}")
    left_out = sum(t["id"] in defects for t in frozen["tasks"])
    if left_out:
        print(f"left out of both splits: {left_out} tasks with a defective expected output ({KNOWN_DEFECTS})")
    return 1 if unmeasured else 0


def stage_aether_cmd(args) -> int:
    out = batch_dir(args.batch)
    print(harness_cmd(args, tasks=str(out / f"tasks_{args.split}.json"), report=str(out / "aether.json"),
                      extra=[f"--docs {args.docs} --repair-attempts 2"]))
    return 0


def stage_harvest(args) -> int:
    out = batch_dir(args.batch)
    defects = known_defect_ids()  # a task with a defective expected output never becomes a pair
    frozen = {t["id"]: t for t in load_json(out / f"tasks_{args.split}.json", {"tasks": []})["tasks"]
              if t["id"] not in defects}
    report = load_json(out / "aether.json", None)
    if report is None:
        raise SystemExit("no aether.json yet: run the aether-cmd command first")
    provenance = load_json(out / "provenance.json", None)
    if not args.skip_provenance and not (provenance and provenance.get("ok")):
        raise SystemExit("no passing provenance.json: run the provenance stage (task and Python generation must "
                         "come only from models whose outputs may train), or pass --skip-provenance")
    pairs, first, repaired, formless = [], 0, 0, {}
    for result in report["destinations"][0]["variants"][0]["results"]:
        task = frozen.get(result.get("task_id"))
        attempts = result.get("attempts") or []
        exact = [a for a in attempts if (a.get("run") or {}).get("exact_stdout_match")]
        if task is None or not exact:
            continue
        source = exact[0].get("source_code") or ""
        # A feature task's pair must use its form: a right answer the 1.0 way teaches nothing the data lacks.
        missing = [f for f in task.get("features") or [] if not uses_form(f, source)]
        if missing:
            for f in missing:
                formless[f] = formless.get(f, 0) + 1
            continue
        if attempts[0] is exact[0]:
            first += 1
        else:
            repaired += 1
        board_task = adb.Task(task_id=task["id"], title=task["title"], prompt=task["prompt"],
                              expected_stdout=task["expected_stdout"])
        pair = {"id": task["id"], "prompt": adb.build_prompt("none", "", board_task), "solution": source,
                      "expected_stdout": task["expected_stdout"],
                      "_provenance": {"category": task.get("category"), "first_attempt": attempts[0] is exact[0],
                                      "solver": result.get("_solver") or report["destinations"][0].get("model"),
                                      "guide": report["destinations"][0]["variants"][0].get("doc_version"),
                                      "grader": report.get("aether_version"),
                                      "generator_models": sorted((provenance or {}).get("requests_by_model", {})),
                                      "generator_pool": (provenance or {}).get("pool")}}
        if task.get("filter"):
            pair["_provenance"]["filter"] = task["filter"]
        if task.get("features"):
            pair["_provenance"]["features"] = task["features"]
        if task.get("files"):
            pair["files"] = task["files"]
        pairs.append(pair)
    save_json(out / "pairs.json", {"pairs": pairs})
    dropped = f"; dropped for not using their feature's form: {formless}" if formless else ""
    print(f"harvested {len(pairs)} pairs ({first} first-attempt, {repaired} after repair) of {len(frozen)} frozen "
          f"tasks{dropped}; next: tools/aether_specialization_check_pairs.py {out / 'pairs.json'}")
    return 0


def stage_approve(args) -> int:
    """Write a batch the owner approved to training/distilled/BATCH.json, the folder every dataset build reads by
    default (aether_specialization_build_dataset.default_instruction_manifests). Needs a passing provenance.json and
    a non-empty pairs.json (harvest, then aether_specialization_check_pairs.py); --note says what the batch is and
    names the owner's yes. The build gates every pair again."""
    out = batch_dir(args.batch)
    provenance = load_json(out / "provenance.json", None)
    if not (provenance and provenance.get("ok")):
        raise SystemExit("no passing provenance.json: run the provenance stage first")
    pairs = (load_json(out / "pairs.json", None) or {}).get("pairs") or []
    if not pairs:
        raise SystemExit("no pairs in pairs.json: run harvest and check_pairs first")
    if len(args.note or "") < 80:
        raise SystemExit("--note: what the batch is and the owner's yes (at least 80 characters)")
    dest = DISTILL_DIR.parent / "distilled" / f"{args.batch}.json"
    if dest.exists() and not args.force:
        raise SystemExit(f"{dest} exists (--force replaces it)")
    dest.parent.mkdir(parents=True, exist_ok=True)
    save_json(dest, {"_note": args.note,
                     "provenance": {k: provenance.get(k) for k in ("pool", "requests_by_model", "checked_at")},
                     "pairs": pairs})
    print(f"approved: {dest.relative_to(REPO_ROOT) if dest.is_relative_to(REPO_ROOT) else dest} with {len(pairs)} pairs")
    return 0


def stage_harvest_python(args) -> int:
    """Python pairs from the batch: the independent Python program for every task whose guided Aether agreed.

    They train the model to keep the two languages apart (a fine-tune on Aether alone leaked `fx { }`,
    `ret;` and `Text` into its Python, 2026-10-17). Prompts are the harness's own Python prompt
    (`build_python_prompt`); `language: python` tells the dataset builder not to verify them with the Aether
    compiler (each already ran in the harness's sandbox and printed the expected output).
    """
    out = batch_dir(args.batch)
    defects = known_defect_ids()
    frozen = {t["id"]: t for t in load_json(out / "tasks_frozen.json", {"tasks": []})["tasks"] if t["id"] not in defects}
    pyrep = load_json(out / "python.json", None) or load_gz(out / "report__python.json.gz")
    aerep = load_json(out / "aether.json", None) or load_gz(out / "report__aether.json.gz")
    provenance = load_json(out / "provenance.json", None)
    if pyrep is None or aerep is None:
        raise SystemExit("need the batch's Python and Aether harness reports")
    if not args.skip_provenance and not (provenance and provenance.get("ok")):
        raise SystemExit("no passing provenance.json (the Python came from the generation lane); run provenance first")
    agreed = {r["task_id"] for r in aerep["destinations"][0]["variants"][0]["results"]
              if any((a.get("run") or {}).get("exact_stdout_match") for a in r.get("attempts") or [])}
    pairs = []
    for result in pyrep["destinations"][0]["variants"][0].get("python_baseline_results", []):
        task = frozen.get(result.get("task_id"))
        attempt = (result.get("attempts") or [result])[0]
        run = attempt.get("run") or {}
        if (task is None or task["id"] not in agreed or run.get("returncode") != 0
                or run.get("stdout") != task["expected_stdout"]):
            continue
        board_task = adb.Task(task_id=task["id"], title=task["title"], prompt=task["prompt"],
                              expected_stdout=task["expected_stdout"])
        pair = {"id": task["id"] + "_py", "language": "python", "prompt": adb.build_python_prompt(board_task),
                "solution": attempt.get("source_code") or "", "expected_stdout": task["expected_stdout"],
                "_provenance": {"category": task.get("category"),
                                "author_models": sorted((provenance or {}).get("requests_by_model", {})),
                                "verified": "ran in the harness's macOS sandbox; its output agreed with the guided "
                                            "Aether program"}}
        if task.get("files"):
            pair["files"] = task["files"]
        pairs.append(pair)
    save_json(out / "pairs_python.json", {"pairs": pairs})
    print(f"harvested {len(pairs)} Python pairs of {len(agreed)} agreed tasks -> {out / 'pairs_python.json'}")
    return 0


def load_gz(path: pathlib.Path):
    import gzip
    return json.load(gzip.open(path)) if path.exists() else None


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("batch")
    ap.add_argument("stage", choices=["tasks", "python-cmd", "freeze", "ask", "provenance", "filter-cmd", "filter",
                                      "aether-cmd", "harvest", "harvest-python", "approve"])
    ap.add_argument("--from", dest="split", choices=["frozen", "failed", "passed", "asked"], default="frozen",
                    help="aether-cmd, harvest: which tasks to solve and keep (failed and passed come from the filter; "
                    "asked from the ask stage, whose prompts become the pairs' prompts)")
    ap.add_argument("--with-maps", action="store_true",
                    help="tasks stage: add the keyed-data categories (Map[Text, T], language 1.0) to the rotation, "
                    "twice each")
    ap.add_argument("--with-toon-files", action="store_true",
                    help="tasks: add the JSON/TOON and data-file categories (about a third of a batch)")
    ap.add_argument("--features", action="store_true",
                    help="tasks stage: only the categories for the forms Aether 1.1 and 1.2 added (FEATURE_CATEGORIES); "
                    "--category may name a feature; harvest keeps a pair only if its program uses the form")
    ap.add_argument("--coverage", action="store_true",
                    help="tasks stage: only the coverage categories for 1.0 features v3e barely holds "
                    "(COVERAGE_CATEGORIES: par, files, methods, contracts, JSON defaults); with --features, both sets; "
                    "--category may name one; harvest keeps a pair only if its program uses the feature")
    ap.add_argument("--category", action="append", default=None,
                    help="tasks stage: only categories containing this text (repeatable)")
    ap.add_argument("--second", action="store_true",
                    help="python-cmd: the command for a second, independent Python pass (python2.json)")
    ap.add_argument("--agree", action="store_true",
                    help="freeze: keep a task only where the second Python program (python2.json) printed the same "
                         "output as the first")
    ap.add_argument("--count", type=int, default=300)
    ap.add_argument("--per-request", type=int, default=8)
    # Change these two together. T'Ra serves `large-open` only on the open-lane proxy target, so with
    # that target missing or disabled the job waits; a `large` job would fall back to the plain large
    # proxy target and so to restricted models (Claude Haiku: its outputs may not train) even with this
    # target preferred. Target and proxy host names are fleet facts: the private overlay supplies them.
    ap.add_argument("--model", default="large-open", help="T'Ra model for task writing (open lane only)")
    ap.add_argument("--target", default=fleet_env.get("AETHER_DISTILL_TRA_TARGET"),
                    help="T'Ra target for task writing (default: AETHER_DISTILL_TRA_TARGET from the fleet overlay)")
    ap.add_argument("--destinations", default="DESTINATIONS.json", help="harness destinations file (cmd stages)")
    ap.add_argument("--aether-bin", default="build/aether")
    ap.add_argument("--docs", default="medium")
    ap.add_argument("--allow", action="append", default=None,
                    help="model whose outputs may be training data (repeatable; default mimo-v2.6-flash, MIT, "
                         "and bonsai-2-27b, Apache-2.0)")
    ap.add_argument("--pool", default="large-open", help="proxy pool to check (batches before 2026-10-17: large)")
    ap.add_argument("--proxy-host", default=fleet_env.get("AETHER_DISTILL_PROXY_HOST"),
                    help="ssh name of the proxy host (default: AETHER_DISTILL_PROXY_HOST from the fleet overlay)")
    ap.add_argument("--proxy-log", default="~/.openclaw/workspace/dashboard/state/proxy_requests.jsonl")
    ap.add_argument("--proxy-routes", default="~/.openclaw/workspace/dashboard/ai-routes.json")
    ap.add_argument("--since", type=float, default=None, help="provenance window start (epoch s), with --until")
    ap.add_argument("--until", type=float, default=None)
    ap.add_argument("--skip-provenance", action="store_true", help="harvest without a passing provenance check")
    ap.add_argument("--note", default=None, help="approve: the approved file's _note (what the batch is, the owner's yes)")
    ap.add_argument("--force", action="store_true", help="approve: replace an existing approved file")
    args = ap.parse_args()
    args.allow = args.allow or ["mimo-v2.6-flash", "bonsai-2-27b"]
    if args.stage == "tasks" and not args.target:
        raise SystemExit("set --target or AETHER_DISTILL_TRA_TARGET (the open-lane proxy's T'Ra target) "
                         f"in the private fleet overlay ({fleet_env.path()})")
    if args.stage == "provenance" and not args.proxy_host:
        raise SystemExit("set --proxy-host or AETHER_DISTILL_PROXY_HOST in the private fleet overlay "
                         f"({fleet_env.path()})")
    return {"harvest-python": stage_harvest_python, "provenance": stage_provenance, "tasks": stage_tasks, "python-cmd": stage_python_cmd, "freeze": stage_freeze, "ask": stage_ask,
            "filter-cmd": stage_filter_cmd, "filter": stage_filter, "aether-cmd": stage_aether_cmd,
            "harvest": stage_harvest, "approve": stage_approve}[args.stage](args)


if __name__ == "__main__":
    sys.exit(main())
