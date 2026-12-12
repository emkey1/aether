# Aether Doc Benchmark

This directory defines a small benchmark corpus for measuring how well an LLM
can learn Aether from the current guide documents.

The main corpus now contains a couple dozen tasks ranging from tiny `hello
world` programs to larger agent-style TOON/reporting prompts that should push
models toward much longer answers.

## Purpose

The benchmark compares document variants such as:

- `docs/aether_for_llms_and_others.md`
- `docs/aether_for_llms_with_small_contexts.md`
- no guide at all (`--docs none`)

against the same set of programming tasks.

Success is measured pragmatically:

1. did the model return source code?
2. did the source compile with `build/aether`?
3. did the program run successfully?
4. did stdout match the expected output exactly?

Optionally, the harness can also do repair iterations:

5. when a case fails, feed the failure back to the model
6. measure whether the model can recover on a later attempt

That makes the tool useful in two different ways:

- documentation refinement: repeated repair-needed patterns usually point to
  unclear or incomplete guidance
- Aether debugging: repeated failures on otherwise reasonable repaired code may
  indicate a compiler/runtime defect

## Runner

Use:

```bash
python3 tools/aether_doc_bench.py --text-summary
```

Write a JSON report:

```bash
python3 tools/aether_doc_bench.py \
  --output-json bench/out/latest.json \
  --text-summary
```

Run one task only:

```bash
python3 tools/aether_doc_bench.py --task hello_fx --text-summary
```

Enable one repair attempt after an initial failure:

```bash
python3 tools/aether_doc_bench.py \
  --task hello_fx \
  --repair-attempts 1 \
  --text-summary
```

Batch several Aether tasks behind one shared-guide prompt:

```bash
python3 tools/aether_doc_bench.py \
  --destination command-template \
  --shared-guide-batch-size 4 \
  --text-summary
```

Run the no-guide baseline:

```bash
python3 tools/aether_doc_bench.py \
  --docs none \
  --text-summary
```

List configured destinations:

```bash
python3 tools/aether_doc_bench.py --list-destinations
```

## Reproducibility: binary, guides, seeds

Every report names exactly what produced it, and the harness refuses to start
when it cannot:

- **Binary.** At start-up the harness copies `--aether-bin` into a private
  temp dir, hashes it, and runs every case on that copy, so a rebuild mid-run
  cannot mix compilers. Each run records `binary_sha256`.
- **Skew guard.** The run stops if the binary was built from a dirty tree
  (`-dirty`), if the binary's `+sha` is not `--aether-root`'s HEAD, or (only
  when the harness runs from a PBuild umbrella checkout) if `components/aether`
  is not at the umbrella's gitlink (`+` in `git submodule status`). A standalone build (no `+sha`) always needs `--allow-skew` together with
  `--aether-bin-sha256 <its sha256>`. `--allow-skew` is recorded with its
  reasons under `skew_guard`.
- **Guides.** `--doc NAME=PATH` (repeatable) defines or replaces a variant;
  `--aether-root DIR` moves the default `docs/`. Each variant records its path,
  stamp and sha256 (`guides`, `doc_sha256`). For a board, point `--doc` (or
  `--aether-root`) at the `docs/` of the same `~/aether-<sha>` checkout that
  built the binary.
- **Tasks and destinations.** `tasks_sha256`, `tasks_version` and
  `destinations_sha256`; the checkout's HEAD and dirty flag
  (`provenance.umbrella_head`, named from when the harness lived in the PBuild
  umbrella); and the harness's
  own sha plus a sha256 of every prompt template (`harness.prompt_template`),
  which is what identifies a harness change now that harness-only guide-stamp
  bumps are retired.
- **Seeds.** A destination's top-level `seed` is its base; `--seed-base N`
  sets one for every self-hosted destination without its own. Repeat `r` sends
  `seed = base + r` (the protocol is T=0.2, seed 42+r, 3 repeats locally; cloud
  x1). `--start-repeat R --repeats 1` re-runs exactly repeat R. A destination
  key the harness does not read is now an error, not silently ignored.
- **Variant order.** Variants run back to back per task, in an order that
  rotates by one each task, instead of variant-major; `case_sequence` records
  the order cases actually ran in.
- **Extra compiler flags.** `--aether-arg=FLAG` (repeatable) goes in front of
  the program on every aether call and is recorded, for language A/Bs.

- **Context fit.** Every request is guarded on measured prompt tokens +
  the output budget + a 512-token margin (`--context-margin`) <= the context
  window. Tokens are counted with the server's own `/tokenize` (llama.cpp,
  vLLM) on self-hosted http endpoints, else tiktoken o200k when importable,
  else chars/3.4; `context_fit.prompt_tokens_method` says which. The output
  budget is clamped to what is left (`context_fit.clamped`,
  `max_tokens_sent`); below `--min-output-tokens` (1024) the request is not
  sent and the attempt records `not_sent: context_overflow`. The window comes
  from `prompt_context_limit`, else LM Studio / vLLM / llama.cpp / T'Ra
  `/api/targets`. A self-hosted or T'Ra destination whose window is neither
  configured nor detectable is refused at start-up unless
  `--allow-unknown-context`. A >5% gap between the measured prompt and the
  provider's `usage.prompt_tokens` is recorded (`prompt_token_gap`) and warned
  about. `doc_approx_tokens` (chars/4) stays for comparability next to
  `doc_tokens_o200k`.

- **Baseline sandbox.** Model-written Python and Rust baseline programs run
  sandboxed: no network, no child processes, writes only in the case's temp
  directory, no host home or temp directory. On macOS this is `sandbox-exec`;
  on Linux a throwaway docker container (`--network none`, a seccomp filter
  that refuses process creation but not threads, no capabilities, a read-only
  root from a local image with the host's `/usr` bound read-only, so the
  host's own `python3` runs). `$AETHER_BENCH_SANDBOX_IMAGE` names the image
  (default `ubuntu:24.04`; it is never pulled). The report's
  `harness.baseline_sandbox` records the mechanism and the profile or image
  id. With no sandbox, a baseline case is an infrastructure failure and a
  board's pre-flight refuses to start; `AETHER_BENCH_UNSANDBOXED_BASELINE=1`
  is the recorded opt-out.

`--preflight-only` runs these checks and prints what it found. The drivers
(`bench_one_destination.sh`, `bench_one_destination_cfg.sh`,
`run_cloud_spectrum.sh`) call it once before their suite loop, take guide
overrides from `DOC="NAME=PATH ..."` and pass `BENCH_ARGS` through to the
harness.

## Providers

The harness now prefers named destination profiles from:

- `bench/destinations.template.json`
- optional local overrides such as `bench/destinations.local.json`

Each destination has an `id` and a `type`.

Current destination types:

- `openai_responses`
- `openai_chat_completions`
- `command`

`--shared-guide-batch-size` affects only the Aether initial-generation lane.
When set above `1`, the harness sends one prompt containing the selected guide
plus multiple tasks, expects one JSON reply with one program per task, then
splits prompt/usage accounting back across those cases. Repairs still run
per failed case. The Python baseline remains per-case because it has no guide
overhead to amortize.

Small models are forced back to per-task mode even when a larger batch size is
requested. Today the harness treats models at `8B` and below as small for this
purpose, because multi-program JSON batching is a poor fit for weak code models.

Optional pacing / cleanup fields:

- `after_each_command`: shell command run after every benchmark case
- `after_each_timeout_seconds`: timeout for that cleanup command
- `cooldown_seconds`: sleep after each benchmark case
- `request_timeout_seconds`: timeout for a single provider API request. For a
  `tra_queue` destination it bounds the job's run, counted from the moment the
  queue starts it, not the time it waits for a slot
- `queue_timeout_seconds` (`tra_queue` only, default 21600): how long a job may
  wait in the queue before it starts. A job that never starts is withdrawn and
  recorded as an infra failure (`queue_timeout`), never as a model failure
- `request_max_retries`: retry transient HTTP/API failures this many times
- `retry_backoff_seconds`: base delay for exponential backoff between retries

Those fields are useful for local-model workflows where you want to unload a
model or let memory settle between runs.
They are also useful for hosted APIs that enforce rate limits, such as Gemini.

### OpenAI Responses

Set `OPENAI_API_KEY`, then run:

```bash
python3 tools/aether_doc_bench.py \
  --destination openai-gpt-5-mini \
  --text-summary
```

### OpenAI-compatible `/chat/completions`

Add a destination like this:

```json
{
  "id": "my-local-model",
  "type": "openai_chat_completions",
  "base_url": "http://host:port/v1",
  "api_key": "",
  "model": "provider/model-name",
  "temperature": 0.2,
  "max_output_tokens": 3000,
  "request_timeout_seconds": 120,
  "request_max_retries": 4,
  "retry_backoff_seconds": 5,
  "after_each_command": "",
  "after_each_timeout_seconds": 60,
  "cooldown_seconds": 2
}
```

Then run:

```bash
python3 tools/aether_doc_bench.py \
  --destinations-config bench/destinations.local.json \
  --destination my-local-model \
  --text-summary
```

### External command

For other LLM workflows, point the harness at a command that consumes a prompt
file and prints raw Aether source to stdout via a `command` destination.

The command receives a `{prompt_file}` placeholder.

Example shape:

```json
{
  "id": "my-command-runner",
  "type": "command",
  "command_template": "my-llm-runner --prompt-file {prompt_file}"
}
```

### Deterministic self-test

This repository also includes a fake model so the harness itself can be tested
without any network calls:

```bash
python3 tools/aether_doc_bench.py \
  --tasks bench/smoke_tasks.json \
  --destination command-template \
  --text-summary
```

Batch-mode self-test:

```bash
python3 tools/aether_doc_bench.py \
  --tasks bench/smoke_tasks.json \
  --destination command-template \
  --shared-guide-batch-size 2 \
  --text-summary
```

There is also a repair-path self-test:

```bash
python3 tools/aether_doc_bench.py \
  --tasks bench/smoke_tasks.json \
  --destinations-config bench/repair_test_destinations.json \
  --destination command-repair-template \
  --task hello_fx \
  --repair-attempts 1 \
  --text-summary
```

## Local config

Keep machine-specific or private model settings in:

- `bench/destinations.local.json`

That local file should not be committed.

For example, a local OpenAI-compatible endpoint with no API key:

```json
{
  "destinations": [
    {
      "id": "c1t-gpt-oss-120b",
      "type": "openai_chat_completions",
      "base_url": "http://c1t:8001/v1",
      "api_key": "",
      "model": "openai/gpt-oss-120b",
      "temperature": 0.2,
      "max_output_tokens": 3000
    }
  ]
}
```

If your local runtime needs help managing memory, add:

```json
"request_timeout_seconds": 180,
"after_each_command": "your-unload-command-here",
"cooldown_seconds": 2
```

If your hosted provider rate-limits aggressively, add retry/backoff as well:

```json
"request_timeout_seconds": 180,
"request_max_retries": 4,
"retry_backoff_seconds": 5,
"cooldown_seconds": 3
```

For smaller local models, it is often better to treat them as a
small-context core lane rather than forcing them through the larger guide.
In practice that means:

- run them against `docs/aether_for_llms_with_small_contexts.md`
- keep only one local model loaded at a time
- unload a model before loading the next one
- count stability as part of the result, not just final exact-match rate

## Task manifest

Tasks live in one manifest per suite. The boards use `tasks_v2_pos.json`
(simple, the default), `tasks_hard_v2.json`, `tasks_hard_nontoon.json`,
`tasks_cs.json` and the three `tasks_frontier*.json` suites; the trap suite
`tasks_traps.json` is its own board (below). `tasks.json` is
the original v1 set, off the boards and kept for history. Check every
reference solution, negative and the sandbox probe against a binary with
`python3 tools/aether_oracle_check.py --aether-bin <bin>`; the harness runs the
reference and sandbox checks for the tasks it is about to score as a
pre-flight and stops on a failure unless `--allow-broken-oracle`.

Each task currently defines:

- `id`
- `title`
- `prompt`
- `expected_stdout`
- optional `timeout_seconds`
- optional `cwd`
- optional `files`
- optional `reference_solution` (checked by `tools/aether_oracle_check.py`)
- optional `expected_returncode` (default 0). A case is exact only when the
  exit status AND stdout match. Note that `halt` is a proc-class effect, so a
  task that needs it must run with `--sandbox-deny net`, not the default
  `net,proc`.
- optional `stdin`: a string, or `{"file": NAME}` naming one of `files`, fed to
  the program; without it the program reads EOF.
- optional `hide_expected_stdout` (also settable for the whole suite at the
  top level of the manifest). The first-attempt prompt then omits the
  `Expected stdout` block, so the task prompt must specify the output format
  completely; repair rounds still show it (D37a). Only trap suites use it, so
  every existing suite keeps its prompts byte for byte.

- optional `sandbox_allow`: effect classes this one task takes back from the
  run's `--sandbox-deny` list. Only `["proc"]` is accepted (the oracle lint
  rejects anything else, `net` above all); it is for tasks graded on
  `exit(n)` / `halt(n)`, so the rest of the suite keeps `net,proc`. Since
  language 2026-10-21-3, `--deny` no longer gates `halt`/`exit`, so it
  matters only to runs and replays on older binaries.

Entries with `should_fail: true` are negative-tier compiler invariants (a fixed
`program` plus `expected_error_code`), not tasks; the harness skips them.
Generated ones come from `AETHER_BIN=... python3 tools/aether_wild_eval.py
--mode negatives --seed N --dump out.json`: each wild-eval reference broken six
ways (FX-001, ANN-001, SYN-001, BUILT-002, TYPE-002, CON-001), kept only when
the program fails with exactly that one code; check them with
`tools/aether_oracle_check.py --tasks out.json`. CON-001 needs a compiler at
language 2026-10-15-2 or later (older ones print the contract failure uncoded).

- optional `generated_files`: `{NAME: {"generator": ..., args..., "sha256": ...}}`,
  produced by `scale_inputs.py` when the manifest loads and checked against the
  recorded sha256 (a generator change cannot silently move expected output).
  For inputs too large to check in.

### The scale tier (`tasks_scale.json`, board S0)

Eight workloads the correctness suites never reach (their largest input was
467 bytes): 10^4 binary searches over 10^5 Ints, memoised Fibonacci, DFS on
10^3 nodes, a 100 KB Text scan, a 5 MB TOON rollup, 10^7 Int steps, a
20,000-word count and a 5000-Int sort. Each task's `timeout_seconds` is
`max(20, ceil(10 x its reference's time))`, recorded in `scale.timing` with
the Python reference's time for comparison; the references are the fast safe
form, and `scale.natural_program` is the plausible program each task
stresses (an array-parameter helper, a memo `Int[]` parameter, `s[i]` over the
whole text, a parallel-array lookup), with its class and time per binary in
`scale.observed`. The shipped times come from a loaded development machine:
before S0, re-time on the board host with `python3 tools/aether_scale_retime.py
--aether-bin <bin> --write` (it bumps the suite version when a timeout
moves). Report S0 apart from the correctness boards. The oracle lap skips
this suite's references unless `--include-slow` or `--tasks` names it (the
TOON rollup takes minutes until P4 is fixed).

### Independent Python references (`py_refs/`)

`py_refs/<task_id>.py` is a Python program written from the task prompt alone
that must print the same expected stdout (and exit status) through the
harness's python lane. `tools/aether_oracle_check.py` runs every one of them
next to the Aether references (`--no-python` skips the lap); a reference whose
only check is the Aether compiler can bake a compiler bug into the oracle, as
algo_sliding_window_max once did. Every one of the 114 board tasks has both
references and the check prints `board: 114/114 tasks with agreeing Aether and
Python references`. `py_refs/ambiguities.json` lists the tasks whose prompts
allow a second reading (unstated 0- vs 1-based numbering, an unnamed token
kind): the reference follows expected_stdout, and the prompt fix waits for the
suite's next version, not the running baseline.

### The 1.1/1.2 feature suite (`tasks_lang_1_2.json`)

The correctness suites and the fresh-task sets were written for Aether 1.0
(the boards' suites by 2026-10-17, the fresh sets of `training/distill/` by
2026-11-05). Owner, 2026-12-12: "We should never evaluate a newer trained model
against an older feature set." So a model trained on data of a later release
is scored on a suite that covers what that release added, and this is the one
for 1.1 and 1.2. It is not a board suite; it runs as a fresh-task part or with
`--tasks`.

Its 124 tasks each target a form added in 1.1 or 1.2, tagged in `features` and
`mechanisms`, with `release` (39 tasks for 1.1, 85 for 1.2) and `kind`: 66
*named* tasks ask for the form ("store the counts in a `Map[Int, Int]`", "use
`binary_search`"), and 58 *natural* ones pose a problem whose most direct 1.2
solution uses it (a helper that reorders the caller's array, counts keyed by an
integer id). Report the two kinds apart: a named task asks whether a model knows
a form, a natural one whether it reaches for it.

Every task passed four checks before it was frozen: its `reference_solution`
prints `expected_stdout` byte-exact with nothing on stderr on the 1.2 release
grader; the same reference is refused or prints otherwise on 1.0 and on 1.01,
so it needs a later form; its `py_refs/<id>.py`, written in Python from the
prompt alone by a checker who never saw the expected output, prints the same
stdout; and the oracle lap passes both. Nine drafts that also passed on 1.01
were rewritten, and four prompts that left a separator, a tie rank or a slice
end open were made explicit. Tasks and references were written by Claude
subagents and checked by others; see `docs/benchmarks/lang-1-2-features.md` for
the first comparison run on it.

| feature | release | tasks | named | natural |
|---|---|---:|---:|---:|
| `array_param_inplace` | 1.2 | 18 | 8 | 10 |
| `int_map` | 1.2 | 14 | 7 | 7 |
| `list_plus_store` | 1.1/1.2 | 8 | 3 | 5 |
| `new_list_builtins` (`unique`, `binary_search`, `lower_bound`) | 1.2 | 8 | 5 | 3 |
| `slice_write` | 1.2 | 8 | 4 | 4 |
| `sorted_keys` | 1.2 | 8 | 5 | 3 |
| `toon_encode` | 1.2 | 8 | 5 | 3 |
| `list_plus_eq` | 1.1 | 7 | 4 | 3 |
| `list_semantics` (D100, D101, D103, D105) | 1.1 | 7 | 4 | 3 |
| `mstream_bytes` | 1.2 | 6 | 4 | 2 |
| `toon_keys` | 1.2 | 6 | 3 | 3 |
| `unicode_text` | 1.1/1.2 | 6 | 2 | 4 |
| `call_chain` | 1.2 | 5 | 3 | 2 |
| `json_escape` | 1.2 | 5 | 3 | 2 |
| `nested_append_host_param` | 1.2 | 5 | 3 | 2 |
| `print_width` | 1.1 | 4 | 2 | 2 |
| `sorted_by_methods` | 1.1 | 4 | 2 | 2 |
| `toon_key_or_empty` | 1.1 | 4 | 2 | 2 |
| `try_write` | 1.2 | 4 | 2 | 2 |
| `decl_below_use` | 1.2 | 3 | 3 | 0 |
| `int_not` | 1.1 | 3 | 2 | 1 |
| `mixed_if_expr` | 1.1 | 3 | 1 | 2 |
| `multiline_call` (supporting form only) | 1.1/1.2 | 3 | 1 | 2 |

A task can carry two tags. Left out: `par` over calls (its output order is not
fixed) and several-file programs. When a later release adds forms, write the
next suite the same way before scoring models trained on it.

### The silent-wrong trap suite (`tasks_traps.json`, board B1)

Each task is a natural program shape that compiles, exits 0 and prints the
wrong answer on some aether binary: Int `/` (in `==`, `* k`, a range bound,
`println`, before `%`), INT32 literal arithmetic, `parse_int` and `<<` past 32
bits, a nested `continue`, a range bound re-read while popping, 2-D aliasing,
record `==`, a case-aliased const, Rust-style tail expressions, a top-level
statement beside `fn main`, `toon_len` of an absent key, `upcase`, `s:8`,
`exit(n)` and stdin. The suite hides expected stdout on the first attempt,
so its prompts state the format completely; `expected_stdout` is the answer
the task specifies (computed by its `py_refs` program), even where the
current language differs. `reference_solution` is the safe form, passing on
2026-10-06-1 and 2026-10-07-1. `trap.natural_program` is the plausible program
the trap catches and `trap.observed` its class on each binary it was run on
(last refreshed for language 2026-11-24-2: 12 of 24 still fire, 5 of them
silent); `python3 tools/aether_oracle_check.py --tasks
bench/tasks_traps.json --traps --aether-bin <bin>` re-runs
them, and `trap.fix` names the change that closed each. A fix shows up as that trap's class turning `pass`, and its first-attempt
silent-wrong count on replay going to 0. Report the suite on its own, never
merged into another: `summary.per_task_first_attempt_classes` holds the
silent-wrong count per trap per variant.

Keep tasks small, deterministic, and exact-output based.

The goal is not to test every language feature here. The goal is to measure
how reliably a model can turn the guide into working Aether.

## Report fields

Every variant report includes the original per-case results plus aggregate
rollups. When batch mode is enabled it also includes:

- `shared_guide_batch_size`
- `batch_mode_enabled`
- `batch_runs`

Each `batch_runs` entry records the grouped task ids, shared prompt token
estimate, and shared provider-usage block for that batch request.

## Headline metrics and infra failures

Each variant `summary` carries, besides the old counts:

- `first_attempt_exact` / `fa_rate` / `fa_ci95` (FA) and `final_exact` /
  `fx_rate` / `fx_ci95` (FX), with Wilson 95% intervals over cases (repeats of
  a task are not independent, so read them as a lower bound on uncertainty);
- `first_attempt_classes`: the thesis failure classes of each first attempt,
  worst first -- `silent_wrong` (exited as a success, wrong stdout),
  `crash_hang` (timeout, signal, rc >= 128), `contract_violation` (stopped on
  a failed `@pre`/`@post`: `[CON-001] Aether @pre failed in f` on stderr, or
  the uncoded stdout line compilers before language 2026-10-15-2 printed),
  `uncoded_error` (no `CODE-NNN`), `coded_error` -- plus `pass`, `infra_failed`
  and `not_sent`;
- `per_task`, `task_majority_fa/fx` and the `flaky_fa/fx` task sets.

A case whose generation measured nothing (HTTP 4xx/5xx, 402/429/quota,
`RESOURCE_EXHAUSTED`, transport, a provider deadline, an empty reply) is
tagged `infra_failed` with an `infra_kind`. It stays in the denominator, the
text summary prints `HEADLINE WITHHELD`, and the harness exits **3** after
writing the report. Re-run those cases with
`bench/rerun_nogen_cases.py --report REPORT --apply`, which
reads everything it needs (binary and its sha256, guide, seed base, repeat)
from the report; the drivers do this automatically. Each attempt also stores
the provider's `finish_reason`.

The re-run goes through `--resume` on a one-case copy of the report, so it is
checked the way a resume is (below): where the guide, the tasks file, the
binary, the compiler flags or the destination's settings are no longer what
the report recorded, the case is left unmeasured and the tool says what
differs. `--guide NAME=PATH` reads a variant's guide from a restored copy
(its sha256 must still be the report's); `--allow-mismatch` re-runs anyway
and records the differences on the patched case
(`rerun_of_infra_failure.allowed_mismatches`). Baseline cases are re-run too.

**A failed repair round keeps the first attempt.** When a repair round fails
in the infrastructure, the attempts measured before it stay: a resume or a
re-run asks only for the missing rounds, from the last measured attempt, and
marks the case `continued_after_infra` (`kept_attempts`, `infra_kind`,
`infra_stage`). Until 2026-11-24 such a case was asked again from the start.
Only a case whose first attempt failed can reach a repair round, so only
failed first attempts were drawn twice, which reads FA high. Reports made
before then do not say which patched or resumed cases were re-drawn this way
(`rerun_of_infra_failure` has no `kept_attempts` there).

**`--resume`** continues the run checkpointed in `--output-json`. It is refused
when anything that changes what a model is asked or how its answer is scored
differs from the checkpoint: the tasks file, the binary, `--aether-arg` and
`--sandbox-deny`, the guides the run uses, the run settings, and each
destination's model, temperature, output budget, seed and `extra_body`
(compared by sha256). `--resume-allow-mismatch` continues anyway and records
the differences in the report's `resumed` entry. A checkpoint written before
2026-11-24 has no temperature or `extra_body_sha256`, so those two are not
compared for it.

**What is scored.** The program is the reply's fenced block tagged `aether`
(the first, where there are several; `python` or `rust` on a baseline lane).
Without one it is the first block not tagged as output (`text`, `output`,
`console` and the like), and without a fence the whole reply. An info string
may hold more than the language (` ```aether title=x `). stdout is compared
byte for byte with the expected text: a carriage return is not a newline.
Before 2026-11-24 the first block was always taken, an info string with a
space was not read as a fence (the text after the program was then scored),
and `\r` was translated to `\n` before the comparison. Over the archive this
changes 4 of 11,217 stored replies and no verdict
(`results/decisions/bench_tools_2026-11-24.md`).

On the T'Ra queue path three infra kinds say what happened to the job:
`queue_timeout` (it never started within `queue_timeout_seconds`),
`empty_reply_no_finish` (the queue returned an empty reply with no finish
reason, or with an error: the model server failed under the request) and
`worker_died` (the harness's request worker exited without a result). When the
harness gives up on a job it asks the queue to cancel it and records the
outcome as `cancel` in the attempt's `infra_detail` or `no_answer_detail`; the
queue cancels only a job that has not started, so for a running job the record
reads `"cancelled": false`. A `no_answer` attempt keeps the provider's `usage`
and `finish_reason` where the provider reported them.

`--resummarize REPORT` recomputes an old
report's summaries; `summarize_full_vs_medium.py` adds a paired bootstrap
non-inferiority test (`--margin`, default 3 points).

## Paired readings

`tools/aether_paired.py` (roadmap B1) reads one arm minus another, with tasks as the unit. Each arm is one or more
runs. A run can be given as:
- a report file;
- a directory holding one pass's `tuned__*` reports, as the score scripts write them;
- a quoted glob of a board's per-suite files.

A run can name a variant and a repeat as `FILE#VARIANT@REPEAT`. Infra-failed cases are refused unless
`--drop-infra` is given.

A fresh task whose expected output contradicts its own wording is listed in its batch's `known_defects.json`
(`training/distill/fv3-20261105/` has four, found 2026-12-09). The tool leaves a listed task out of every run and says
how many in its first line; `--with-defects` counts them, which gives a reading as it was recorded before the list.

It prints:
- the task-clustered bootstrap interval of the difference;
- discordant counts and sign tests for every cross-arm run pair;
- each arm's seed gap, and the two-seed check when each arm has two runs;
- a resolution row giving B3's A/A half-width.

```bash
python3 tools/aether_paired.py --tasks training/distill/fv3-20261105/tasks_frozen.json \
  --arm targeted=training/distill/c1-20261118/report__filter_v3_c1s.json.gz,training/distill/c1-20261118/report__filter_v3_s42_c1s.json.gz \
  --arm control=training/distill/c1-20261118/report__filter_c1.json.gz,training/distill/c1-20261118/report__filter_c1_s42.json.gz
python3 tools/aether_paired.py --pass first \
  --arm new='bench/results/card_ab_20261119/qwen35-9b__tasks_cs.json.gz#card_new' \
  --arm old='bench/results/card_ab_20261119/qwen35-9b__tasks_cs.json.gz#card_old'
python3 tools/aether_paired.py --pass first --arm r0='results/<board>/<model>__*__r0.json.gz' \
  --arm r1='results/<board>/<model>__*__r1.json.gz'
python3 tools/aether_paired.py --pass final --arm a=training/training_runs/<run>/out/r0 --arm b=training/training_runs/<run>/out/r1
```

It draws the bootstrap the way R1's and R2's `compare.py` do, so it reproduces both committed readings (a test checks
this). The seed check matches runs by position, so list both arms' seeds in the same order. Held-out suites give
per-suite totals only. The tool reports and decides nothing: a study's reading rule stays in its README.

## Interpreting repeated failures

The failure patterns above describe each case's FINAL state. For the first
attempt -- what the guide alone produced -- run the histogram over the board's
reports:

```bash
python3 tools/aether_failure_histogram.py results/<board>/ --out-md results/<board>/failure_histogram.md
python3 tools/aether_failure_histogram.py <reports> --doc none --by-construct --examples 3
```

It groups by (variant, guide stamp, aether VERSION), buckets coded and
uncoded errors by their first code or normalised first stderr line, and
splits wrong stdout into numeric_format / numeric_value / whitespace / case /
order / missing_line / extra_line / no_output / exit_status / value. The
`--by-construct` form keys `none` failures by the construct the model reached
for, with the failing generations inline: the triage entry point for a new
model family.

If one task fails far more often than the others:

- it may indicate a documentation gap for that language surface
- it may indicate an Aether frontend/backend defect

The JSON report now records:

- every attempt per case
- whether the case was resolved after repair
- a compact failure fingerprint
- aggregate failure-pattern counts per document variant
- normalized provider token usage per attempt when the endpoint returns it
- aggregate token-usage totals per document variant
- a `doc_token_reference` block with both long and short guide sizes for each run
- a `doc_token_reference` entry for the no-guide baseline (`none`), which is size `0`

When Aether exposes a structured diagnostic `code`, the benchmark prefers that
stable identifier over raw stderr text. This means recurring failures collapse
into buckets like `run_error_code:AETH-EFFECT-FX-REQUIRED` instead of being
split apart by line numbers or wording drift.

That makes it easier to see whether the same effect-boundary, inference,
TOON-shape, or runtime issue keeps surfacing across multiple models.

For OpenAI-compatible providers that return a `usage` object, each attempt now
includes a normalized `usage` block with:

- `prompt_tokens`
- `completion_tokens`
- `total_tokens`
- `cached_tokens` when available
- `reasoning_tokens` when available
- `provider_raw` for the original provider payload

Each doc variant also includes a `usage_summary` rollup so you can compare the
token cost of the long and short guides in addition to correctness.

To separate language compactness from retry overhead, the report now includes
three different token views:

- `usage_summary`: total workflow tokens across all attempts
- `final_source_token_summary`: final answer size only, one program per case
- `exact_final_source_token_summary`: final answer size only for exact-match cases

Matching usage rollups also exist for final attempts:

- `final_usage_summary`
- `run_ok_final_usage_summary`
- `exact_final_usage_summary`

There is also an optional Python comparison lane:

```bash
python3 tools/aether_doc_bench.py --python-baseline --text-summary
```

When enabled, each case also asks the same model for a Python 3 solution,
executes it locally with `python3`, and records:

- per-attempt normalized usage
- per-attempt approximate answer tokens
- exact-output success/failure
- per-variant Python usage and answer-token rollups

This is intended to make Aether-vs-Python token comparisons straightforward.
