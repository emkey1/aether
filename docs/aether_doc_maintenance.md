# Aether Doc Maintenance Notes

This file is for human maintainers. It should not be appended to the LLM-facing
reference documents.

## The three LLM-facing guides

| Guide | Budget | Audience |
|---|---|---|
| `aether_for_llms_with_small_contexts.md` | ceiling **8,000 tokens** (D11), not yet met: measures 10,475 o200k / 11,144 Qwen3.5 (2026-12-06-2) | ~16K context models |
| `aether_for_llms_medium_contexts.md` | hard ceiling **15K tokens** | ~32K context models |
| `aether_for_llms_and_others.md` | no ceiling | frontier models (256K–1M) |

Each guide carries its own `YYYY-MM-DD-N` stamp in its front matter. That stamp
is what `aether_guided_benchmark.md` records per row, so a guide whose text
changes under an unchanged stamp, or a stamp with no changelog row, leaves a
score nothing can be attributed to. Every guide edit, medium included:

1. Edit the guide.
2. Run `python3 tools/bump_guide_version.py docs/aether_for_llms_<guide>.md`.
   It computes the next stamp from `git show HEAD:<guide>`, so it is
   idempotent: a second run, or a run after an earlier one, leaves the stamp
   alone. It writes the stamp's entry in [`guide_stamps.json`](guide_stamps.json)
   (body sha256, o200k, date) and prints the changelog row, with net tokens
   when tiktoken is installed.
3. Paste the row at the top of the guide's table in
   [`aether_guide_changelog.md`](aether_guide_changelog.md) and write its
   change text. Leave the commit column as `(this commit)`: the row lands in
   the same commit as the stamp, and `tools/check_guide_stamps.py --commits`
   derives the hash from git when anyone needs it, so no follow-up commit
   fills it in.
4. Commit the guide, `guide_stamps.json` and the row together.

`ctest` enforces this through `aether_guide_stamps`
(`tools/check_guide_stamps.py`): each guide's body hash (its bytes without the
stamp line) must equal the manifest entry for its stamp; every manifest stamp
needs a changelog row, the current one first; a commit hash typed into such a
row must be the commit that introduced the stamp; and `VERSION` must equal the
top `CHANGELOG.md` entry. A stamp without a text change is refused:
harness-only bumps are retired, because the benchmark MANIFEST's harness and
prompt-template sha256s now identify the harness. Changelog rows written before
this rule keep their meaning. `guide_stamps.json` doubles as the stamp → sha256
map a benchmark row can record beside the stamp.

The `pre-commit` hook in `tools/hooks` no longer bumps anything. With
`core.hooksPath` pointed there it only warns when a staged guide still carries
HEAD's stamp; it never edits, stages or blocks, and the gate does not depend on
it.

The medium guide must leave a ~32K window room for the prompt, a reasoning trace,
the emitted program, and one repair round. **Hard ceiling: 15K tokens**, measured
— roughly half the window, leaving ~17K for everything else. If it grows past
15K it stops being the thing it exists to be — cut, do not creep.

**Measure the budget, do not estimate it.** A `chars / 4` estimate undercounts
these guides by roughly 16% — they are dense with code fences, tables, and
backticked identifiers, all of which tokenize badly. Measured with `o200k_base`
(`cl100k_base` is within 0.5%):

| Guide | ceiling | 2026-08-06 | 2026-08-11 (SCOPE-001) | 2026-08-11 (ORDER-001) | 2026-08-11 (ORDER-001 retired) | 2026-09-05 | headroom |
|---|---|---|---|---|---|---|---|
| small | 8,000 (D11; was a stated ~9K) | 11,369 | 11,613 | 11,631 | 11,534 | 11,898 | −3,898 |
| medium | 15K | 14,350 | 14,922 | 14,922 | 14,849 | 14,985 | 15 |
| full | none | 25,646 | 26,960 | 27,099 | 26,950 | 28,892 | n/a |

The 2026-09-05 additions (foreach and `step` loops, the word operators, array
`==`, the rewritten reserved-word and KEY-001/NEST-001 rules, TYPE-002 with the
`Float`/`String` aliases, `setlength`, the cast spellings, `toon_key_or` /
`toon_null`) landed against the paired-cut constraint. The cuts: the KEY-001 and NEST-001
examples are one or two lines, the cast spellings sit in the existing `int(x)`
sentence instead of a table row, the reserved-word bullet shrank because fewer
words are reserved, the precedence paragraph is a sentence, the array-printing
and getter-on-a-`ToonDoc` examples are one-liners (the former now shows the
foreach form), the `shout` iteration example is a sentence, and the "a `type`
may be declared after another `type`" bullet went (ORDER-001's retirement made
it a statement about an ordering that no longer exists), the duplicated
single-`println` block under Effects went, and the inference paragraph lost its
examples list. The
medium guide measures 14,985, under the 15,000 ceiling by 15 tokens.

Both constrained guides had silently drifted over their old budgets, because the
`chars / 4` estimate was flattering. The medium ceiling was **re-baselined from
13K to 15K on 2026-08-06** against real counts rather than trimming the guide.

**Re-measure before every medium-guide edit, not just after.** Between
2026-08-06 and 2026-08-11 the medium guide grew 572 tokens across several
edits while this table still advertised 650 tokens of headroom, so the SCOPE-001
addition on 2026-08-11 was planned against a number that had already been spent.
It fit, with 78 tokens to spare. **The next medium-guide addition of any size
needs a paired cut** — this is now a hard constraint, not a caution.

The ORDER-001 revision was the first edit made under that constraint, and it
held for medium: 14,922 in and 14,922 out, across two rounds of edits. The
paired cut was the "capture-free way to parallelize user code" tail of the
`par` section, whose actual steer was already carried verbatim by the
FUNC-001 entry in the rule list. **Duplication between a rule and the section
that elaborates it is the cheapest place to look for a cut** — it is the one
kind of deletion that costs no information.

ORDER-001 was then **retired outright** the same day, once the compiler bug that
justified it was fixed (language `2026-08-11-3`): a `par` branch now resolves its
target like any other call, so top-level order is free with no exception, and a
rule stating a non-constraint does not earn a slot in a scarce list. Its one
still-true clause (locals need `let` before use) was already carried by
SCOPE-001 in all three guides, so the deletion cost nothing. Medium gave back 73
tokens (14,922 → 14,849), taking headroom from 78 to 151. **A rule that exists
to warn about a compiler defect should be deleted when the defect is fixed, not
softened** — and the paired-cut constraint above still binds the next addition;
this repayment does not license a spend.

Note the small guide grew (+18) in the same revision. It had no enforced
ceiling to pair against, only an estimate-derived ~9K, so cuts there were
opportunistic rather than mandatory, and that asymmetry is why it kept drifting.

**The small tier is decided (D11, option (a), 2026-10-06).** The small guide is
for **~16K-context models** (the local 16K cohort: DeepSeek-Coder 6.7B with its
hard 16,384 window, Qwen3-8B without thinking, Qwen3.5-9B), and its ceiling is
**8,000 tokens** counted in the largest tokenizer of that cohort,
DeepSeek-Coder's included, which is the same half-window rule as medium. It
measured 11,898 o200k (12,633 Qwen3.5) when D11 was decided and 10,381 (11,045)
at 2026-10-27-1, so it does not fit an 8K window and leaves about 5K of a 16K
window after the prompt. The cut to 8,000 happens in
A/B-validated steps in the small-guide pass (W3-15), not in one edit; if
DeepSeek-Coder counts well above o200k (not yet measured), the o200k-equivalent
ceiling falls toward 6,500–7,000. Until that pass lands, `aether_guide_tokens`
only reports small. The stated "~9K; 8–16K" is retired.

**A one-step cut failed (2026-10-26).** A dense rewrite to 4,106 o200k (stamp
2026-10-26-2: terse rules without code formatting, one list for the rules, repair
rules and checklist, 4 complete programs) lost 34 points of first attempt against
2026-10-26-1 on the small board (qwen3.5-9b, 219 paired cases). Nearly all of the
loss is empty first attempts: the model reasons to the output cap instead of
answering. It was not adopted. `bench/results/small_ab_20261026/README.md` has the
board and one probe of the loop. Take the next cuts in smaller A/B-validated steps.

**The host sections went (2026-10-26-3).** `par`, HTTP, sockets and tasks/AI,
which no small-board task uses, came out of the small guide (11,849 → 10,388
o200k; the rules still name their calls). On the same board the first attempt
fell 2.3 points (95% CI [−9.1, +4.6]) and after repair 1.4, inside run-to-run
noise: the same guide run twice with the same seeds differs in 42 of 219 first
attempts. That is not a D37d pass. One model at 3 repeats gives an interval of
about ±7 points, so the −3 bound clears only for a clearly better guide. The
owner shipped it as a close result. Run the next small-guide A/B on a local
board with about 15 repeats, which can show non-inferiority:
`bench/results/small_ab_hostcut_20261026/README.md`.

**The medium rules bind small too.** Re-measure (o200k and Qwen3.5) before every
small-guide edit, not only after, and pair every addition with a cut of at least
its size until the guide is under its ceiling.

To reproduce these counts, run the gate that enforces them
(`ctest -R aether_guide_tokens` runs the same script):

```sh
pip install -r tools/requirements-docs.txt   # tiktoken; tokenizers is optional
tools/fetch_tokenizers.sh                    # o200k_base + Qwen3.5 into ~/.cache/aether-tokenizers
python3 tools/check_guide_tokens.py          # prints the table, writes build/guide_sizes.md
```

It measures whole documents. Until 2026-11-18 it failed only when the medium
guide exceeded 15,000 o200k tokens. Since then (stage `g1`; guide pass 1 was
adopted) **the medium ceiling is counted in the largest cached cohort
tokenizer** (max(o200k, Qwen3.5, ...) ≤ 15,000), falling back to o200k ≤ 14,100
when only o200k is cached, because o200k undercounts the Qwen cohort by about
6%; small and full are reported. At the flip medium measured 13,484 o200k and
14,295 Qwen3.5. The stage is one constant (`STAGE`) in the script;
`--stage pre-g1` applies the old rule. Without tiktoken, or with
o200k_base not cached, the test reports **Skipped**, never Passed: it downloads
nothing unless run with `--allow-download`. The core/library split (Files,
HTTP, Sockets, Tasks/AI and the appendices count as library) is reported and
never gated.

Measured 2026-10-06 at `a208b98`, whole documents (Qwen3.5 is the cached
Qwen3.5/3.6 `tokenizer.json`, sha256 `87a7830d63fc`):

| Guide | stamp | o200k | Qwen3.5 | core (o200k) | library (o200k) |
|---|---|---|---|---|---|
| small | 2026-09-05-1 | 11,898 | 12,633 | 10,019 | 1,879 |
| medium | 2026-09-05-1 | 14,985 | **15,913** | 13,757 | 1,228 |
| full | 2026-10-06-1 | 28,961 | 30,661 | 21,622 | 7,339 |

Medium is already over 15,000 in Qwen3.5, the tokenizer of the local cohort it
serves; the gate warns about that now and enforces it from the first guide
pass. Devstral's Tekken and DeepSeek-Coder counts are not measured: neither
tokenizer was available to fetch.

Guide pass 1 drafts, measured 2026-10-13 on language 2026-10-08-1 (same two
tokenizers). One row per measured variant; the core/library split is o200k:

| Variant | Guide | stamp | o200k | Qwen3.5 | core | library |
|---|---|---|---|---|---|---|
| accuracy-only | small | 2026-10-13-1 | 11,644 | 12,385 | 9,939 | 1,705 |
| accuracy-only | medium | 2026-10-13-1 | 14,584 | **15,497** | 13,519 | 1,065 |
| accuracy-only | full | 2026-10-13-1 | 29,645 | 31,392 | 22,221 | 7,424 |
| accuracy + named cuts | medium | 2026-10-13-2 | 14,071 | 14,958 | 13,006 | 1,065 |
| full draft | small | 2026-10-13-2 | 11,600 | 12,352 | 9,879 | 1,721 |
| full draft | medium | 2026-10-13-3 | 13,950 | 14,827 | 12,885 | 1,065 |
| full draft | full | 2026-10-13-2 | 30,439 | 32,217 | 23,014 | 7,425 |

Accuracy-only removes 568 o200k tokens of false or stale text from medium and
adds 264 for what the L1 compiler does (the wider NAME-001, the wrong-kind
TYPE-001 cases, chained comparisons, repair entries for FMT-001, DIV-002 and
ENTRY-001, and the uncoded run-time error a crossed `toon_len` / `length`
really gives); two canonical-table cuts, N10 and N11, take 52 back. That leaves
medium **over** the 15,000 ceiling in Qwen3.5, so
this variant passes the pre-G1 rule only (o200k ≤ 15,000) and cannot take the
`STAGE = "g1"` flip by itself: the paired-cut ledger's cuts are what bring
medium under.

"Accuracy + named cuts" applies the ledger's dedup and verbosity cuts to the
accuracy-only medium text and adds nothing: V1, V3, V4, P1 (to one line), D1 to
D6 and D9 to D11, 513 o200k tokens. D7, D8 and V2 stay reserved, S4 is not a
cut (the caveat is true) and S5's two sentences are corrected in the
accuracy-only text, not cut. Medium is then 42
tokens under the ceiling in Qwen3.5 (`--stage g1` passes), which is all the
room there is: **the next addition still needs its own cut.**

The full draft adds 284 o200k tokens to medium (the file-reading shapes, range
ends, `//`, the loop-variable shape, the `println` separator, `%`, sibling
calls, escapes) and pays with nine further named cuts, N1 to N9 (405), so it
ends 121 below the cuts variant and 173 under the ceiling in Qwen3.5. In the
small guide the additions (316) are paired with five dedup cuts, SC1 to SC5
(377), and its host I/O moves to a trailing appendix, which is why its library
share is unchanged while its core shrinks. The medium guide's file-reading
template reads `tests/guide_modules/scores.json`, a data stub that sits beside
the module stubs so that the program runs under the gate.

Because the medium guide now covers the 32K tier, **the full guide is free to
grow**. It no longer has to be the document that fits everywhere, so prefer
adding depth there over compressing it. The builtin appendix is the first thing
added on that basis: it would have been unaffordable when the full guide had to
serve constrained contexts, and it costs ~3K tokens of a budget that no longer
has a ceiling.

### The builtin appendix is generated

`docs/aether_for_llms_and_others.md` ends with a complete builtin inventory
between `<!-- BEGIN GENERATED BUILTIN INVENTORY -->` / `<!-- END ... -->`
markers. **Do not hand-edit it.** Regenerate after adding, renaming or removing
a builtin:

```sh
python3 tools/gen_builtin_appendix.py
```

It reads `builtins_json(true)` from the built compiler, so it reflects that
build. `--check` renders the same region and compares it with the file instead
of writing it; that is the CTest `aether_builtin_appendix`, so an appendix that
drifts from the compiler fails `ctest` until it is regenerated (and the full
guide's stamp bumped). The canonical generator build is the standalone default
(CURL on, SDL off); on an SDL build, which registers the graphics builtins for
real, `--check` reports Skipped rather than a false diff. Two tiers, and the
second is the point: names with a documented signature
are safe to call, while name-only entries confirm a name is real *without*
licensing a guess at its arguments. Anything in neither tier does not exist,
which is what makes BUILT-001 checkable instead of an assertion.

The generator drops host-registered `3d` / `user` categories (demo and graphics
surfaces that are not the language) and internal backend spellings (any name
that is another entry's `backend_name`, since the Aether-facing alias is what
should be written). If a build registers a new host category, add it to
`SKIP_CATEGORIES` rather than letting it into the guide.

### What the medium guide must preserve

Everything in the small-context checklist below, plus the depth that makes rules
stick rather than merely be stated:

- a violating shape (`✗ ... ✓ ...`) alongside each Highest-Value Rule
- the conversion, arity, and math tables **near the top** — ordering is load
  bearing, see below
- worked, self-contained examples for TOON classification, nested extraction, a
  record with methods, and a method taking caller context
- **Array helpers** and the Text helper list — `sum`, `sorted`, `sorted_by`,
  `join`, `upper`, `replace`, `contains`, ... exist since language 2026-10-17-3
  (D56, D57), and naming them near the top is what stops helper invention; the
  loops that remain hand-written are filter/map and a lookup table.

### Two invariants for the medium guide

**Ordering survives truncation.** Sections are ordered so a truncated copy loses
the capability appendix (files, HTTP, sockets, tasks) first and the conversion
and math tables last. A 2026-07-26 transcript recorded a model that hand-rolled a
clamp because `min`/`max`/`clamp` sat at line 653 of the full guide, past where
its copy was cut. Do not reorder these toward the front:

1. Highest-Value Rules → 2. Never Generate → 3. Canonical vs accepted →
4. Conversions/arities/math → 5. Safe generation algorithm

**LLM-applicable content only.** The medium guide is audited against four
categories, all of which must return zero hits:

- implementation or provenance (PSCAL, rea, the VM, yyjson, curl, opcodes,
  bytecode) — including inside *string literals in templates*, which models copy
  verbatim into their own output
- build and human workflow (CMake flags, `./build`, `ctest`, "run the compiler")
- history and rationale ("historically", "used to", "we chose", "heritage")
- cross-document or repo meta (`docs/`, `README`, `examples/`, benchmark names,
  references to the other guides)

`tools/audit_guides.py` (CTest `aether_guide_audit`) automates this audit
for medium **and small**, and checks all three guides, full included, for the
copied `"yyjson unavailable"` template literal and for benchmark identifiers
(task ids, task module and file names, and their mod and export names) listed
in `tools/bench_identifiers.txt`. That list is regenerated from the task
suites in `bench/` with `python3 tools/audit_guides.py --refresh`, so the test
never reads the suites themselves. A per-guide `ALLOWLIST` keeps
the deliberate hits: the small guide's Pascal naming mnemonic (`arctan` not
`atan`). The guide pass 1 drafts have
no hits (`--strict` exits 0); the pass was adopted and the CTest runs it with
`--strict` since 2026-11-18. `tools/check_guide_contamination.py` (CTest `aether_guide_contamination`, strict since 2026-11-28 with no hit waived) also runs each guide's and the card's blocks, and fails on a block printing a board task's expected stdout, a board support-module identifier, or a board reference line; `aether_guide_contamination_seeded` checks that a seeded block fails it.

Runtime-discovery advice is a special case: `builtin_info` / `builtins_json` are
*runtime* calls a one-shot generator cannot make. Since guide pass 1 the medium
guide does not name them at all, and no constrained guide offers discovery as a
fallback for an unlisted name.

### Verifying the guides

CTest runs the guide gates. `ctest -R 'aether_guide|aether_builtin_appendix'`
selects them, and they are part of the default `ctest -LE 'stress|metric'`:

| CTest | What it checks | Fails when |
|---|---|---|
| `aether_guide_snippets_full`, `_medium`, `_small` | every ` ```aether ` block in that guide, compiled `--no-run --diagnostics-json` by `tools/verify_guide_snippets.py` | a block does not compile; an `EXPECT_FAIL` block compiles, or fails with codes other than its entry's, or with an uncoded record; a fragment compiles only inside an `fx` block it does not show |
| `aether_guide_snippet_keys` | every `EXPECT_FAIL` key still matches a block, across all three guides (`verify_guide_snippets.py --keys-only`) | a stale key |
| `aether_builtin_appendix` | the full guide's generated appendix against what this build registers (`tools/gen_builtin_appendix.py --check`) | any difference; Skipped on a non-canonical (SDL) build |
| `aether_guide_tokens` | whole-document token counts (`tools/check_guide_tokens.py`, above) | medium over 15,000 in the largest cached tokenizer (o200k alone: over 14,100); the card over 2,000; Skipped without tiktoken |
| `aether_guide_stamps` | each guide's text against its stamp's manifest entry, the changelog rows, `VERSION` against `CHANGELOG.md` (`tools/check_guide_stamps.py`, above) | text changed under a stamp; a stamp without its row; a typed commit that did not introduce the stamp |
| `aether_guide_audit` | the content audit above (`tools/audit_guides.py`) | any hit (`--strict` since 2026-11-18; guide pass 1 was adopted and the audit is clean) |
| `aether_diag_codes` | the codes the fixtures make the compiler print, against code literals in the sources and each guide's repair rules and full's "actually emits" list (`tools/check_diag_codes.py`) | any finding (`--strict` since 2026-11-18). A code literal the default compiler cannot print (DIV-001, experiment switch only; FUNC-002, retired and reserved) is listed in the tool's `SOURCE_ONLY` with its reason; the dead MUT-001 inference was removed |
| `aether_spec` | every tagged example in `docs/aether_spec.md`: `@ok` programs run to their stated stdout, `@reject` programs fail with exactly their code, each §2 production has both (`verify_guide_snippets.py --spec`) | a wrong stdout or code, a duplicate id, a production without both kinds; a pinned `@bug` that flips is printed as FLIPPED and does not fail |
| `aether_surface_registry` | every entry of `tests/surface/registry.json` (`tools/check_surface_registry.py`): class 1/4 fixtures print what their canonical twins print, class 2/3 fixtures fail with exactly their code (and name the Aether form when the entry has a `hint`), every `decided` names a register row | a class check fails, or a field is malformed; a `pending` entry whose outcome changed is printed as FLIPPED and does not fail |
| `aether_doc_refs` | every commit hash cited in `README.md`, `CHANGELOG.md` and `docs/**/*.md` resolves in aether, rea, pscal-core, or the umbrella when `PSCAL_UMBRELLA` names a checkout (`tools/check_doc_refs.py`) | an unresolvable hash, or a placeholder written where a hash belongs; Skipped in a shallow clone. The umbrella's CI runs the same tool over the documents of all the repositories (`docs_commits` there) |
| `aether_guide_run` | every complete program (a block with its own `fn main`) in the three guides is **run**, against [`guide_goldens.json`](guide_goldens.json), and the recipe drivers in `tests/guide_recipes/` run against their hand-written `.out` (`verify_guide_snippets.py --run`) | a program exits non-zero or prints other than its golden; a program with no golden; a stale golden; a recipe's output differs |
| `aether_examples_run` | every example program runs from a copy of its own directory; the "best example files" below print their `tests/example_goldens/` output (`tests/run_examples.sh --run`) | a non-zero exit, a timeout, or a golden mismatch |

Still manual, because no gate does it: acting on the content audit's report
until it turns strict. To run the snippet check by hand over all three
guides, which includes the key check:
`python3 tools/verify_guide_snippets.py docs/aether_for_llms_*.md`
(`AETHER_BIN` defaults to `build/aether`); one path checks one guide.

The snippet check extracts every ` ```aether ` block, wraps fragments in a
function with a context prelude supplying the names prose snippets reference,
appends a trivial `main` to declaration-only blocks, and runs `aether --no-run
--diagnostics-json` over the lot. A fragment that fails is retried inside an
`fx { }` block, but only to explain the failure: a fragment that compiles only
that way is **UNEXPECTED**, because a model copies the block as written and a
bare `println` at function scope is exactly what rule 1 forbids. Guide pass 1
wrapped the three small-guide blocks that used to be allowlisted in
`FX_RESCUED` (the inline-if `println`, the per-character `print` loop and the
array-printing loop), so that list is empty; the retry remains only to explain
a failure. Exit status is nonzero on any unexpected result, so it can gate.

**It compiles; it does not run.** Because the sweep is `--no-run`, a snippet
that compiles clean and then aborts at runtime passes the gate. That is not
hypothetical: from `091e4f0` (2026-07-26) to `652fd4c` (2026-08-11) the medium
guide's `par` example named its type `Tally` and its function `tally`, and on
the 2026-08-11 compiler that case-insensitive collision aborts with a VM
slot-window error the moment it executes. Sixteen days of green snippet checks
across every edit in between, because none of them ran it. (How much of that
window the compiler was actually broken for is unmeasured — the collision bug
was found by this route, not bisected.) The compile sweep is still `--no-run`;
the complete programs are now run by `ctest -R aether_guide_run`
(`verify_guide_snippets.py --run`). Each one must exit 0 within 20 s and print
the stdout [`guide_goldens.json`](guide_goldens.json) records for it, keyed by
the sha256 of the block's text, so an edited program fails until its output is
re-blessed: run `python3 tools/verify_guide_snippets.py --run --update
docs/aether_for_llms_*.md` and read the printed stdout before committing. Two
entries are `rc_only` (the medium guide's epoch/date program and the full
guide's `home=` program print time- or host-dependent text) and one is `skip`
(the full guide's live HTTP GET). Since guide pass 1 the three module-import
programs import the `tests/guide_modules/` stubs and run like the rest. A
socket program's port literal is rewritten to a free port in the temp copy. At
the accuracy-only draft, 36 of the 37 complete programs run (34 to golden
stdout, 2 rc-only); with the named cuts the medium guide's clock program is a
fragment, so it is 35 of 36 (34 and 1); the full draft has 37 again (the small
guide gains a tuple program) and runs 36 of them (35 and 1). `CONTEXT` names its record `TallyRec`
beside `fn tally` for the same reason.

Blocks that *must* fail are listed in `EXPECT_FAIL` by a distinctive
substring, each with the exact set of diagnostic codes it must fail with. The
gate fails when such a block compiles, when its codes differ from the set, and
when any record is uncoded (`code` null) — a negative example has to fail for
the reason the guide gives, not for any reason. A key that matches no block in
any guide also fails (`aether_guide_snippet_keys`; the dict is shared by all
three guides, so that check runs over all three). `CODE_CHECK_REPORT_ONLY`
held the one block whose code check was printed but not enforced: the full
guide's WRONG/RIGHT `self` contrast kept both halves in one fence, so the
RIGHT half's in-type `get` collided with the WRONG half's extension method and
added an uncoded "Duplicate method" record. The full draft splits the fence, so
the list is empty and the WRONG half is held to exactly `SCOPE-001`. The
blocks that remain fall into two kinds: negative examples (a TOON getter
handed a `ToonDoc`, guessed wrapper names for a module's exports, the WRONG
half) and prose sketches that show two alternatives or a bare call in one
fence. Guide pass 1 retired the other two kinds, `...` elisions and imports of
modules that are not on disk: every file in `tests/guide_modules/` (today the
module stubs `score_utils` and `geometry`, and the data stub `scores.json`) is copied next to each compiled block, so
an import example written against one of them compiles for real, and an
unqualified call to an export the stub does not have fails with `SCOPE-001`
exactly as it would for a model. (A qualified
`Module.missing()` call fails with an uncoded record today; spec example
`P.import.2` pins it.)

Two maintenance notes. When a fragment references a new name, add it to
`CONTEXT` rather than dropping the block from the check. And keep `EXPECT_FAIL`
keys **specific** — a key broad enough to match a block in another guide will
mark a perfectly good snippet as expected-to-fail and hide a real regression.

The recipes in **Writing what the surface does not give you** are run by
`ctest -R aether_guide_run`. `tests/guide_recipes/writing_surface.driver.aether`
names the guides (full and medium) and the recipe functions in its header; the
gate extracts each function from each guide by name, with the annotations
above it, appends the driver's edge cases, and compares the output with
`writing_surface.out`. That file states what the recipes **should** print and
is written by hand, never blessed: a sort or a `replaceFirst` that compiles and
computes the wrong answer would be worse than not shipping one. Add a call to
the driver, and its expected line to the `.out`, for any recipe you add. Avoid `...` elisions
inside fenced blocks anywhere in this guide; models copy them verbatim and get
a `SYN-001`.

## Guide pass checklist

The pre-commit hook only warns (and is off unless `core.hooksPath` points at
`tools/hooks`), so a guide pass depends on the maintainer doing every step. The
2026-08-11 medium miss and the stale ledger entries are what happens when one is
skipped. Run this list on every guide pass (G1, G2, each G-sync) and on any
one-off guide edit:

1. **Re-measure before editing.** `python3 tools/check_guide_tokens.py` (o200k
   and Qwen3.5); write the starting counts in the pass's notes.
2. **Edit.** For medium, and for small until it is under its ceiling, pair every
   addition with a cut of at least its size.
3. **Run the gates.** `ctest --test-dir build -L guide` (the three snippet
   gates and the key check, the builtin appendix `--check`, tokens, stamps,
   audit, diagnostic codes, doc references) and `ctest --test-dir build -L spec`
   (the spec and the surface registry: a guide sentence that disagrees with
   them is wrong). Add `check_guides` and `check_guide_facts` when the guide
   workstream lands them.
4. **Run every complete program you touched, and every recipe, by hand** and
   read the output, until the snippet gate runs programs (W3-06; closed: `aether_guide_run` has run them, and the recipe drivers, since 2026-10-07).
5. **Stamp each touched guide** with `python3 tools/bump_guide_version.py
   <guide>` and paste the printed row into `aether_guide_changelog.md` in the
   same commit (D28). The row names the counterpart rows in the other two
   guides, or says `n/a` and why.
6. **Update the size table** above with the new counts and the commit.
7. **Close the ledger entries the pass makes stale**, each with a status token
   (*fixed*, *resolved*, *superseded*, *reopened*) and a date. Find them by
   heading, since line numbers drift. For guide pass 1:
   - `ideas_and_todo.md`, "Misleading `FLOW-001` on `ret` inside `fx`": `ret`
     inside `fx` compiles and runs today (checked 2026-10-07), so the full
     guide's "`ret` is not legal inside an `fx` block" is the thing to fix, and
     the entry closes with it.
   - "Integer division (`div` / `//`) is undiscoverable": action (a) is done;
     drop `//` from the advice (D45).
   - "Models reach for `Int(...)` / `Real(...)` casts — resolved (docs-only)":
     reopened until the cast rows land (W3-19; closed: the entry is fixed by W4-10).
   - "`replace` / whole-string case conversion": it says the recipes section is
     in all three guides; it is in full and medium only.
   - Item 4, "Truncation drops the exact tables": superseded by the medium guide.
   - Item 5, "Contradictory import guidance": its "verified" silent no-op changes
     under D25.
   - The `paramstr(0)` entry: D33 decides it returns the program path.
   - The snippet gate's `fx` retry and `FX_RESCUED`: deleted by D27.
   - In this file: "a violating shape alongside each Highest-Value Rule" and the
     conservative-inference lines, where D43 and D10 amend them, and the small
     checklist's `_or` warning if the small pass changes it (D43).
8. **Ask the corpus workstream to regenerate the reference corpora** from the
   medium guide (D10), in the pass's gitlink commit.
9. **Schedule the board.** Cadence (within D3): boards at the baseline (B0, B1),
   after each guide pass, and at each language batch boundary, each scored on the
   (`VERSION`, guide stamps) pair together. A stamp made between those points
   (a sync stamp) is marked *unscored* in the changelog instead of getting a
   board of its own.

## Release train

Engine fixes ship in batches, called releases, not one at a time. Each fix
moved alone costs a pscal-core commit, an aether pin bump, an umbrella gitlink,
a `VERSION` bump and a `CHANGELOG.md` entry. Benchmark rows are attributed by
`VERSION` and guide stamp, so a guide edit made in the middle of a batch leaves
no result attributable to either one.

- **Accumulate upstream.** A release collects on a `core-N` branch in pscal-core
  (and in rea when rea changes too). Every fix arrives with its fixture, and
  `tools/pin_gate.sh --core core-N --rea <ref>` runs on every push. At the cut,
  `main` fast-forwards to `core-N`. rea built standalone fetches pscal-core at
  `GIT_TAG main`, so it only ever sees whole releases. aether and the umbrella
  build from pins.
- **One pin commit per release.** `tools/bump_pins.sh --core <ref> --rea <ref>
  --gate` moves aether's `external/` pins once per release. It resolves each ref
  after fetching it and refuses a SHA that does not resolve, is not on the
  submodule's `origin/main`, or would move a pin backwards. It refuses when the
  checkout is behind `origin`. It runs `ctest -LE 'stress|metric'`, and the gate
  summary goes in the commit message. Any front-end change the new pins need is
  staged before running it, so the change and its pins land in one commit; the
  tool refuses pins that fail the tests. (0e51e8c and bbfd7a2 are the two commits
  where a front-end change landed apart from its pins and left `main` failing.)
- **Conformance flips land with the pin.** `tests/backend_conformance/manifest.txt`
  lists today's known engine defects as `xfail:<item>`. Once a pin bump fixes
  one, its probe passes and the pack fails, so the line changes to `pass` in that
  same pin commit. Raising `tests/recursion_pass.aether` to `factorial(20)`
  belongs to the INT64 release.
- **One `VERSION` bump and one `CHANGELOG.md` entry per release.** The entry lists
  every fix with its fixture or backlog-probe id. It cites the corpus A/B line
  from the gate log (every changed program, each one explained) and, once the
  bench workstream records it, the release's measurement row. `bump_pins.sh` flags
  upstream subjects that may change what programs compile or print. A pin-only
  release whose replay and conformance pack show 0 output differences takes no
  `VERSION` bump.
- **Guides never interleave with a release.** A guide pass starts only after the
  outgoing stamps have a recorded measurement (measurement before churn), and
  it never runs while a release is open. A release lands on aether as one commit
  per front-end fix (each bisects and reverts on its own), then one pin commit
  carrying the pins, any front-end change they need, the conformance flips,
  `VERSION` and the `CHANGELOG.md` entry, then the guide sync if one is needed.
  Never a changelog-only commit.
- **A measurement row closes each release.** It is the bench workstream's
  paired replay or board row, run on the release binary.
- **Names** follow the remediation plan's batch field: pscal-core batch 1 (the
  effect table including Pascal file ops, line-atomic write, INT64 widening,
  ...), FE batch A, guide pass 1, and so on. Use the same name in the
  `core-N` branch, the pin commit and the `CHANGELOG.md` entry.

What `pin_gate.sh` runs: aether built from the working tree over scratch clones
of the candidates; the conformance pack; `tests/run.sh` uncached, then cold and
warm on a private cache; `tests/run.sh` on Linux, in a local Docker image
(`tools/linux_fixtures.py`, skipped without one); rea's own `tests/run.sh`; the umbrella suites when
`PSCAL_UMBRELLA` names an umbrella checkout (pascal, clike, rea, aether,
pscalvm_frontend and json2bc CTests, plus exsh, pscalasm, vm_fx_policy and
vm_thread_stress, each failure compared against the umbrella on its own pins);
the D19 Pascal/CLike wrap probes; `tools/corpus_ab.py`; and, with `--asan`, an
AddressSanitizer lap for releases that touch ownership. Each step can be
selected or skipped with `--steps` and `--skip`. It never modifies `external/`,
the umbrella or any repo it clones from.

### Cutting a release

A release label (`1.01`, D75) is the owner's decision. Cutting one:

1. Gate the release tree (fixtures, ctest, paired replay, check-gates; pin_gate
   when the pins moved since their last gate).
2. One release commit: `RELEASE` set to the label; a `**Release \`<label>\`**`
   paragraph at the top of the current `CHANGELOG.md` entry, saying what is
   known at the tag; the GitHub release notes in `docs/releases/<label>.md`;
   and the manual brought to the label: its subtitle, and in "Release labels
   and versions" its list of releases, its release-label bullet and its
   version-line examples, which show the release's own `--version` line.
   `tools/check_release_docs.py` (ctest `aether_release_docs`) fails until
   they do. Run the whole ctest on this commit, not only on step 1's tree: the
   manual's and the examples' programs are run against what they print, and
   the release commit is what the tag ships.
3. An annotated tag named after the label, on that commit.
4. A second commit setting `RELEASE` to the next dev label (`1.02-dev`), then
   push `main` and the tag, and move the umbrella's gitlink to that commit.
5. The tag starts `.github/workflows/release.yml`. It builds and tests the tag
   on macOS arm64 and Linux x86_64 (the corpus, then the tag's docs and
   examples: `aether_release_docs`, the manual's, the guides' and the examples'
   programs against what they show, so a stale manual stops the release before
   any draft), packages each `cmake --install` tree with
   the license files, builds a source archive with the submodules filled in
   (GitHub's own tag archives leave `external/` empty), and opens a **draft**
   release with `SHA256SUMS`. The notes come from `docs/releases/<label>.md` on
   the default branch, so they can be fixed after the tag. Read the draft, then
   publish it (`gh release edit <label> --draft=false`). For an existing tag,
   run the workflow by hand with that tag.

Release-label tags never move once published.

## Small-context LLM doc extraction checklist

When updating `docs/aether_for_llms_with_small_contexts.md`, preserve these
items from the full reference:

- Highest-Value Rules
- Never Generate These
- Canonical vs accepted forms for high-risk syntax
- smallest useful program
- safe generation algorithm
- `fx` rules
- print/formatting rules
- conservative inference policy
- import rules
- TOON handle rules
- TOON root-shape rule
- TOON `_or` fallback warning
- tuple limitations
- repair rules
- validation checklist

Do not let the small-context document become a general overview. Its job is to
make generated Aether valid.

## Where to look next

Practical examples:

- `examples/base/README.md`
- `examples/showcase/README.md`

Implementation notes:

- [`aether_spec.md`](aether_spec.md), the normative grammar and its executable
  examples, and
  [`aether_architecture_and_rationale.md`](aether_architecture_and_rationale.md) §2,
  the pipeline as built. `src/aether/DESIGN.md` and `src/aether/README.md` are
  historical and describe the deleted rewriter.

Best example files to copy from (`tests/run_examples.sh --run` holds each to
its `tests/example_goldens/` stdout; keep its `BEST_EXAMPLES` list in step):

- `examples/base/hello`
- `examples/base/contracts`
- `examples/base/contract_layouts`
- `examples/base/inferred_decls`
- `examples/base/function_inference`
- `examples/base/object_inference`
- `examples/base/self_mutation`
- `examples/base/toon_access`
- `examples/base/toon_defaults`
- `examples/showcase/agent_report`

## Bottom Line

If you want valid Aether today, keep generated code compact, explicit about
effects, modest about inference, typed around TOON handles and extracted values,
careful about imports, conservative with tuples, and close to the existing
examples. That is still the fastest path for both humans and LLMs to produce
working Aether code.
