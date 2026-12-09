#!/usr/bin/env python3
"""Offline tests of tools/serve_adapter_openai.py: the HTTP layer and the request queue, with a stub in place of the
model (no torch, no GPU).

    python3 training/test_serve_adapter_offline.py
"""
from __future__ import annotations

import contextlib
import io
import json
import pathlib
import sys
import threading
import time
import unittest
import urllib.error
import urllib.request

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "tools"))
import serve_adapter_openai as srv  # noqa: E402

DEFAULTS = {"max_new_tokens": 64, "max_new_tokens_cap": 128, "max_model_len": 4096,
            "chat_template_kwargs": {"enable_thinking": False}}


class StubEngine:
    """Answers "echo:" + the last message; records the batches it was given."""

    def __init__(self):
        self.batches: list[list[srv.Job]] = []
        self.gate = threading.Event()
        self.gate.set()
        self.fail_next = False

    def count_tokens(self, text):
        return list(range(len(text.split())))

    def generate(self, jobs):
        self.gate.wait(10)
        self.batches.append(list(jobs))
        if self.fail_next:
            self.fail_next = False
            raise RuntimeError("boom")
        for job in jobs:
            text, stopped = srv.cut_at_stop("echo:" + job.messages[-1]["content"], job.stop)
            words = text.split()
            ended = stopped or len(words) <= job.max_new_tokens
            job.finish(" ".join(words[:job.max_new_tokens]), "stop" if ended else "length", 5,
                       min(len(words), job.max_new_tokens))


class ServerCase(unittest.TestCase):
    max_batch = 1

    def setUp(self):
        self.engine = StubEngine()
        self.httpd, self.batcher = srv.serve(self.engine, "m-tuned", DEFAULTS, "127.0.0.1", 0,
                                             max_batch=self.max_batch, batch_wait=0.3)
        self.base = f"http://127.0.0.1:{self.httpd.server_address[1]}"
        threading.Thread(target=self.httpd.serve_forever, daemon=True).start()

    def tearDown(self):
        self.httpd.shutdown()
        self.httpd.server_close()

    def call(self, path, body=None):
        request = urllib.request.Request(self.base + path, method="POST" if body is not None else "GET",
                                         data=json.dumps(body).encode() if body is not None else None,
                                         headers={"Content-Type": "application/json"})
        try:
            with urllib.request.urlopen(request, timeout=20) as reply:
                return reply.status, json.loads(reply.read())
        except urllib.error.HTTPError as exc:
            with exc:
                return exc.code, json.loads(exc.read())

    def chat(self, content, **extra):
        return self.call("/v1/chat/completions", {"model": "m-tuned",
                                                  "messages": [{"role": "user", "content": content}], **extra})


class TestServer(ServerCase):
    def test_models_names_the_model_and_its_context(self):
        status, payload = self.call("/v1/models")
        self.assertEqual(status, 200)
        self.assertEqual([(m["id"], m["max_model_len"]) for m in payload["data"]], [("m-tuned", 4096)])
        self.assertEqual(self.call("/health")[0], 200)

    def test_a_completion_comes_back_in_the_openai_shape(self):
        status, payload = self.chat("fn main", max_tokens=32, temperature=0)
        self.assertEqual(status, 200)
        choice = payload["choices"][0]
        self.assertEqual((choice["message"]["role"], choice["message"]["content"], choice["finish_reason"]),
                         ("assistant", "echo:fn main", "stop"))
        self.assertEqual(payload["usage"], {"prompt_tokens": 5, "completion_tokens": 2, "total_tokens": 7})
        self.assertEqual(payload["model"], "m-tuned")

    def test_a_stop_string_ends_the_answer_before_it(self):
        _, payload = self.chat("one two END three", stop=["END"])
        self.assertEqual(payload["choices"][0]["message"]["content"], "echo:one two")
        self.assertEqual(payload["choices"][0]["finish_reason"], "stop")

    def test_the_budget_is_the_requests_up_to_the_servers_cap(self):
        _, payload = self.chat("a b c d e", max_tokens=3)
        self.assertEqual(payload["choices"][0]["finish_reason"], "length")
        self.chat("x", max_tokens=100000)
        self.assertEqual(self.engine.batches[-1][0].max_new_tokens, 128)
        self.chat("x")
        self.assertEqual(self.engine.batches[-1][0].max_new_tokens, 64)
        self.chat("x", max_completion_tokens=7, max_tokens=9)
        self.assertEqual(self.engine.batches[-1][0].max_new_tokens, 7)

    def test_template_switches_are_the_servers_unless_the_request_sets_them(self):
        self.chat("x")
        self.assertEqual(self.engine.batches[-1][0].chat_template_kwargs, {"enable_thinking": False})
        self.chat("x", chat_template_kwargs={"enable_thinking": True, "reasoning_effort": "low"})
        self.assertEqual(self.engine.batches[-1][0].chat_template_kwargs,
                         {"enable_thinking": True, "reasoning_effort": "low"})

    def test_text_parts_are_joined(self):
        _, payload = self.call("/v1/chat/completions", {"messages": [
            {"role": "user", "content": [{"type": "text", "text": "a "}, {"type": "text", "text": "b"}]}]})
        self.assertEqual(payload["choices"][0]["message"]["content"], "echo:a b")

    def test_what_is_not_served_is_refused_with_400(self):
        for extra, said in (({"stream": True}, "streaming"), ({"n": 2}, "n must be 1"),
                            ({"max_tokens": 0}, "max_tokens"), ({"temperature": -1}, "temperature"),
                            ({"top_p": 0}, "top_p"), ({"stop": 3}, "stop"), ({"seed": "x"}, "seed"),
                            ({"model": "other"}, "serves 'm-tuned'"), ({"chat_template_kwargs": []}, "object")):
            status, payload = self.chat("x", **extra)
            self.assertEqual(status, 400, extra)
            self.assertIn(said, payload["error"]["message"])
        status, _ = self.call("/v1/chat/completions", {"messages": []})
        self.assertEqual(status, 400)
        status, _ = self.call("/v1/chat/completions", {"messages": [{"role": "tool", "content": "x"}]})
        self.assertEqual(status, 400)
        status, _ = self.call("/v1/chat/completions", {"messages": [{"role": "user", "content": [{"type": "image"}]}]})
        self.assertEqual(status, 400)
        self.assertEqual(self.engine.batches, [])
        self.assertEqual(self.call("/v1/nothing", {})[0], 404)
        self.assertEqual(self.call("/nothing")[0], 404)

    def test_tokenize_counts_in_the_shape_the_harness_reads(self):
        status, payload = self.call("/tokenize", {"model": "m-tuned", "prompt": "a b c"})
        self.assertEqual((status, payload["count"], len(payload["tokens"])), (200, 3, 3))
        self.assertEqual(self.call("/tokenize", {"content": "a b"})[1]["count"], 2)
        self.assertEqual(self.call("/tokenize", {})[0], 400)

    def test_a_failed_generation_answers_500_and_the_server_goes_on(self):
        self.engine.fail_next = True
        status, payload = self.chat("x")
        self.assertEqual(status, 500)
        self.assertIn("boom", payload["error"]["message"])
        self.assertEqual(self.chat("y")[0], 200)

    def test_one_request_at_a_time_by_default(self):
        self.engine.gate.clear()
        results = []
        threads = [threading.Thread(target=lambda i=i: results.append(self.chat(f"r{i}"))) for i in range(3)]
        for t in threads:
            t.start()
        self.engine.gate.set()
        for t in threads:
            t.join(20)
        self.assertEqual(sorted(len(b) for b in self.engine.batches), [1, 1, 1])
        self.assertEqual(sorted(r[1]["choices"][0]["message"]["content"] for r in results),
                         ["echo:r0", "echo:r1", "echo:r2"])


class TestBatching(ServerCase):
    max_batch = 3

    def setUp(self):
        super().setUp()
        self.batcher.batch_wait = 15.0  # a full batch never waits this out; a short one would
        self.submitted = 0
        submit = self.batcher.submit

        def counting(job):
            submit(job)
            self.submitted += 1

        self.batcher.submit = counting

    def test_waiting_requests_with_the_same_settings_are_generated_together(self):
        self.engine.gate.clear()
        results = {}

        def ask(name, **extra):
            results[name] = self.chat(name, **extra)

        threads = [threading.Thread(target=ask, args=("a",)), threading.Thread(target=ask, args=("b",)),
                   threading.Thread(target=ask, args=("c",), kwargs={"seed": 1}),
                   threading.Thread(target=ask, args=("d",), kwargs={"temperature": 0.7}),
                   threading.Thread(target=ask, args=("e",), kwargs={"temperature": 0.7, "seed": 2})]
        for t in threads:
            t.start()
        deadline = time.monotonic() + 10
        while self.submitted < 5 and time.monotonic() < deadline:
            time.sleep(0.01)
        self.assertEqual(self.submitted, 5)
        self.engine.gate.set()
        for t in threads:
            t.join(20)
        shapes = sorted(sorted(j.messages[-1]["content"] for j in batch) for batch in self.engine.batches)
        # the three greedy requests (a seed changes nothing there) fill one batch; each sampled one goes alone
        self.assertEqual(shapes, [["a", "b", "c"], ["d"], ["e"]])
        self.assertEqual({name: r[1]["choices"][0]["message"]["content"] for name, r in results.items()},
                         {name: "echo:" + name for name in "abcde"})


class TestPieces(unittest.TestCase):
    def test_cut_at_stop_takes_the_earliest_stop(self):
        self.assertEqual(srv.cut_at_stop("abc END def STOP", ["STOP", "END"]), ("abc ", True))
        self.assertEqual(srv.cut_at_stop("abc", ["END", ""]), ("abc", False))
        self.assertEqual(srv.cut_at_stop("abc", []), ("abc", False))

    def test_a_row_is_cut_at_its_budget_its_end_token_and_its_padding(self):
        eos, pad = {2, 9}, 0
        self.assertEqual(srv.trim_row([5, 6, 2, 0, 0], 10, eos, pad), ([5, 6], True))
        self.assertEqual(srv.trim_row([5, 6, 9, 7], 10, eos, pad), ([5, 6], True))
        # no end token inside the budget: the answer ran out of tokens
        self.assertEqual(srv.trim_row([5, 6, 7, 2], 3, eos, pad), ([5, 6, 7], False))
        # a row a stop string ended is padded while the rest of its batch goes on
        self.assertEqual(srv.trim_row([5, 6, 0, 0], 10, eos, pad), ([5, 6], False))
        self.assertEqual(srv.trim_row([], 10, eos, pad), ([], False))
        # a pad token that is also the end token ends the row
        self.assertEqual(srv.trim_row([5, 2, 2], 10, {2}, 2), ([5], True))

    def test_flatten_content(self):
        self.assertEqual(srv.flatten_content(None), "")
        self.assertEqual(srv.flatten_content(["a", {"type": "text", "text": "b"}]), "ab")
        with self.assertRaises(srv.BadRequest):
            srv.flatten_content(3)

    def test_arguments(self):
        args = srv.parse_args(["--model-id", "/m", "--served-model-name", "n"])
        self.assertEqual((args.max_batch, args.load_in_4bit, args.adapter, args.port), (1, True, "", 8000))
        self.assertEqual((args.prefix_cache_min_tokens, args.prefix_cache_verify, args.prefix_cache_verify_every,
                          args.prefix_cache_tolerance), (2048, 3, 25, 0.5))

    def test_common_prefix(self):
        self.assertEqual(srv.common_prefix([1, 2, 3, 4], [1, 2, 9, 4]), 2)
        self.assertEqual(srv.common_prefix([1, 2], [1, 2, 3]), 2)
        self.assertEqual(srv.common_prefix([], [1]), 0)

    def test_a_run_knows_when_each_token_was_there(self):
        run = srv.Run([7, 8, 9], 4.0, [1.0, 2.0, 3.0])
        self.assertEqual((run.at(1), run.at(3), run.at(4), run.at(0)), (1.0, 3.0, 4.0, 4.0))
        self.assertEqual(run.pace(), "prompt read in 1.0 s, then 1.0 tokens/s")
        self.assertEqual(srv.Run([7], 4.0).at(1), 4.0)   # untimed: the whole run
        self.assertEqual(srv.Run([7], 4.0, [1.0]).pace(), "")


GUIDE = list(range(1000, 1300))   # 300 tokens that every "guided" prompt begins with


def guided(task: list[int]) -> list[int]:
    return GUIDE + task


class Model:
    """A stand-in for the three ways to generate. The answer to a prompt is a function of the whole prompt, so an
    answer from a held prefix is right only if the prefix plus what follows it is the prompt."""

    def __init__(self, cache: "srv.PrefixCache | None" = None):
        self.calls: list[tuple] = []
        self.plain_seconds, self.cached_seconds = 60.0, 5.0
        self.flip: dict[int, int] = {}      # step -> the token the cached path writes there instead
        self.waver: dict[int, int] = {}     # step -> the token a second whole-prompt reading writes there
        self.tops: dict[int, tuple] = {}    # step -> (best, second, gap) reported by the second reading
        self.raise_in = ""
        self.ids: list[int] = []

    def tokens(self, ids, limit):
        return [(sum(ids) + 31 * i) % 997 for i in range(8)][:limit]

    def build(self, ids):
        self.calls.append(("build", len(ids)))
        if self.raise_in == "build":
            raise RuntimeError("no room")
        return {"prefix": list(ids), "written": False}

    def fork(self, state):
        self.calls.append(("fork", len(state["prefix"])))
        return {"prefix": list(state["prefix"]), "written": False}

    def plain(self, limit):
        self.calls.append(("plain", limit))
        return srv.Run(self.tokens(self.ids, limit), self.plain_seconds)

    def cached(self, state, limit):
        self.calls.append(("cached", len(state["prefix"]), limit))
        if self.raise_in == "cached":
            raise RuntimeError("shape mismatch")
        assert state["prefix"] == self.ids[:len(state["prefix"])], "the held prefix is not this prompt's start"
        state["written"] = True
        out = self.tokens(self.ids, limit)
        for step, token in self.flip.items():
            if step < len(out):
                out[step] = token
        return srv.Run(out, self.cached_seconds)

    def redo(self, steps):
        self.calls.append(("redo", steps))
        if self.raise_in == "redo":
            raise RuntimeError("no scores")
        out = self.tokens(self.ids, steps)
        for step, token in self.waver.items():
            if step < len(out):
                out[step] = token
        tops = [self.tops.get(i, (out[i], -1, 9.0)) for i in range(len(out))]
        return out, tops


class TestPrefixCache(unittest.TestCase):
    def setUp(self):
        self.model = Model()
        self.lines: list[str] = []
        self.released = 0

        def release():
            self.released += 1

        self.cache = srv.PrefixCache(self.model.build, self.model.fork, release, min_tokens=100, margin=10, verify=2,
                                     verify_every=4, tolerance=0.5, check_tokens=5, log=self.lines.append)

    def ask(self, ids, budget=8):
        self.model.ids = ids
        self.model.calls.clear()
        run, note = self.cache.answer(ids, budget, self.model.plain, self.model.cached, self.model.redo)
        return run.tokens, note, [call[0] for call in self.model.calls]

    def right(self, ids, budget=8):
        return self.model.tokens(ids, budget)

    def test_a_short_prompt_never_touches_the_cache(self):
        tokens, note, calls = self.ask([1, 2, 3])
        self.assertEqual((tokens, note, calls), (self.right([1, 2, 3]), "", ["plain"]))
        self.assertEqual(self.ask(list(range(100)))[2], ["plain"])   # "longer than", not "as long as"
        self.assertIsNone(self.cache.state)

    def test_a_short_prompt_between_two_long_ones_changes_nothing(self):
        self.ask(guided([1]))
        self.ask([1, 2, 3])
        self.assertEqual(self.ask(guided([2]))[2][0], "build")        # the long prompt before it is still remembered

    def test_the_second_long_prompt_builds_the_prefix_and_the_third_uses_it(self):
        a, b, c = guided([1, 2, 3]), guided([4, 5, 6]), guided([7, 8, 9, 10])
        self.assertEqual(self.ask(a)[1:], ("", ["plain"]))
        tokens, note, calls = self.ask(b)
        # built once, generated from a copy, and (a first use) checked against the whole prompt
        self.assertEqual(calls, ["build", "fork", "cached", "plain"])
        self.assertEqual(self.model.calls[0], ("build", 290))        # the shared 300 tokens less the margin
        self.assertEqual(self.model.calls[3], ("plain", 5))          # a check generates check_tokens at most
        self.assertEqual((tokens, note), (self.right(b), "290 of 303 prompt tokens from the held prefix, checked"))
        tokens, note, calls = self.ask(c)
        self.assertEqual(calls, ["fork", "cached", "plain"])
        self.assertEqual(tokens, self.right(c))
        self.assertFalse(self.cache.state["written"])                # generation wrote into copies only
        self.assertEqual((self.cache.builds, self.cache.hits, self.cache.checks), (1, 2, 2))

    def test_after_the_first_checks_only_every_nth_answer_is_checked(self):
        for task in ([1], [2], [3]):
            self.ask(guided(task))
        kinds = [self.ask(guided([10 + i]))[2] for i in range(6)]    # hits 3 to 8; every 4th is checked
        self.assertEqual(kinds, [["fork", "cached"], ["fork", "cached", "plain"], ["fork", "cached"],
                                 ["fork", "cached"], ["fork", "cached"], ["fork", "cached", "plain"]])
        self.assertEqual(self.ask(guided([99]))[1], "290 of 301 prompt tokens from the held prefix")

    def test_a_prompt_that_leaves_the_prefix_early_gets_a_shorter_one(self):
        self.ask(guided([1]))
        self.ask(guided([2]))
        early = GUIDE[:280] + [5, 5, 5]
        tokens, note, calls = self.ask(early)
        self.assertEqual(self.model.calls[0], ("build", 270))
        self.assertEqual(tokens, self.right(early))
        self.assertEqual(self.released, 1)                           # the longer state was dropped first
        self.assertIn("left it early", self.lines[-2])
        self.assertEqual(self.ask(guided([3]))[2][:2], ["fork", "cached"])   # the shorter prefix serves both kinds

    def test_an_unrelated_long_prompt_is_read_whole_and_the_prefix_stays(self):
        self.ask(guided([1]))
        self.ask(guided([2]))
        other = list(range(5000, 5400))
        self.assertEqual(self.ask(other)[1:], ("", ["plain"]))
        self.assertEqual(len(self.cache.ids), 290)
        self.assertEqual(self.ask(guided([3]))[2][:2], ["fork", "cached"])
        # a second prompt of the other kind moves the prefix to what those two share
        self.assertEqual(self.ask(other + [1])[2][0], "build")
        self.assertEqual(len(self.cache.ids), 390)

    def test_a_tie_between_the_models_two_best_tokens_is_accepted(self):
        self.ask(guided([1]))
        prompt = guided([2])
        right = self.right(prompt)
        self.model.flip = {2: 555}
        self.model.tops = {2: (right[2], 555, 0.2)}
        tokens, note, calls = self.ask(prompt)
        self.assertEqual(calls, ["build", "fork", "cached", "plain", "redo"])
        self.assertEqual(self.model.calls[-1], ("redo", 3))          # scores up to the step that differs
        self.assertEqual(tokens[2], 555)                             # the answer from the prefix stands
        self.assertIn("checked", note)
        self.assertEqual((self.cache.off, self.cache.ties), ("", 1))
        self.assertIn("a tie", self.lines[-1])

    def test_a_real_difference_turns_the_cache_off_and_the_whole_prompt_answers(self):
        for second, gap in ((555, 3.0), (444, 0.1)):   # the two best tokens too far apart; not the two best tokens
            self.setUp()
            self.ask(guided([1]))
            prompt = guided([2])
            right = self.right(prompt)
            self.model.flip = {2: 555}
            self.model.tops = {2: (right[2], second, gap)}
            tokens, note, calls = self.ask(prompt)
            self.assertEqual(tokens, right)
            self.assertEqual(note, "")
            # the check's own run was cut at check_tokens, so the answer is generated in full
            self.assertEqual(calls, ["build", "fork", "cached", "plain", "redo", "plain"])
            self.assertEqual(self.model.calls[-1], ("plain", 8))
            self.assertIn("no tie", self.cache.off)
            self.assertIsNone(self.cache.state)
            self.assertEqual(self.ask(guided([3]))[2], ["plain"])     # and it stays off
            self.assertIn("OFF for the rest of this process", self.lines[-1])

    def test_a_failed_check_that_ran_to_its_end_is_the_answer(self):
        self.ask(guided([1]))
        self.model.flip = {1: 555}
        tokens, _, calls = self.ask(guided([2]), budget=4)           # under check_tokens: the check is the full answer
        self.assertEqual(calls, ["build", "fork", "cached", "plain", "redo"])
        self.assertEqual(tokens, self.right(guided([2]), 4))

    def test_a_whole_prompt_that_wavers_by_a_tie_is_not_held_against_the_prefix(self):
        self.ask(guided([1]))
        prompt = guided([2])
        right = self.right(prompt)
        self.model.flip = {3: 555}                                   # the prefix differs at step 3 ...
        self.model.waver = {1: 777}                                  # ... but a second whole reading parts at step 1
        self.model.tops = {1: (777, right[1], 0.1)}
        self.assertIn("checked", self.ask(prompt)[1])
        self.assertIn("two readings of the whole prompt part at token 2", self.lines[-1])
        # the same waver with a wide gap is not a tie
        self.setUp()
        self.ask(guided([1]))
        self.model.flip, self.model.waver, self.model.tops = {3: 555}, {1: 777}, {1: (777, right[1], 2.0)}
        self.assertEqual(self.ask(prompt)[1], "")
        self.assertIn("no tie", self.cache.off)

    def test_an_answer_that_ends_where_the_other_goes_on_differs(self):
        cache = self.cache
        self.assertEqual(cache.verdict([1, 2, 3], [1, 2, 3], 5, None)[0], "same")
        # the whole-prompt run was cut at the check's limit, so the longer answer is not a difference
        self.assertEqual(cache.verdict([1, 2, 3, 4, 5, 6, 7], [1, 2, 3, 4, 5], 5, None)[0], "same")
        self.assertEqual(cache.verdict([1, 2, 3], [1, 2], 5, None)[0], "differs")
        self.assertEqual(cache.verdict([1, 2], [1, 2, 3], 5, None)[0], "differs")

    def test_an_exception_anywhere_turns_the_cache_off_and_the_request_is_still_answered(self):
        for where, calls in (("build", ["build", "plain"]), ("cached", ["build", "fork", "cached", "plain"]),
                             ("redo", ["build", "fork", "cached", "plain", "redo", "plain"])):
            self.setUp()
            self.ask(guided([1]))
            self.model.raise_in = where
            self.model.flip = {2: 555}
            prompt = guided([2])
            tokens, note, seen = self.ask(prompt)
            self.assertEqual((tokens, note, seen), (self.right(prompt), "", calls), where)
            self.assertTrue(self.cache.off, where)
            self.assertIsNone(self.cache.state)

    def test_checks_that_show_no_time_saved_turn_the_cache_off(self):
        self.model.cached_seconds = 70.0                             # slower than reading the whole prompt
        for task in ([1], [2]):
            self.ask(guided(task))
        self.assertEqual(self.cache.off, "")                          # one check is not enough
        tokens, note, _ = self.ask(guided([3]))
        self.assertEqual(tokens, self.right(guided([3])))             # the checked answer stands
        self.assertIn("no time saved over the first 2 checks", self.cache.off)
        self.assertEqual(self.ask(guided([4]))[2], ["plain"])

    def test_a_failure_says_how_many_answers_went_unchecked(self):
        for task in ([1], [2], [3], [4]):                             # hits 1 and 2 checked, hit 3 not
            self.ask(guided(task))
        self.model.flip = {0: 555}
        self.ask(guided([5]))                                         # hit 4: checked, and it differs
        self.assertIn("1 answer(s) since the last check came from it", self.lines[-1])


class FakeTensor:
    def __init__(self, rows):
        self.rows = rows

    def tolist(self):
        return self.rows


class FakeTorch:
    """The few torch calls Engine.generate makes itself."""

    def __init__(self):
        self.seeds = []

    def tensor(self, rows, device=None):
        return FakeTensor(rows)

    def manual_seed(self, seed):
        self.seeds.append(seed)


class FakeLM:
    """generate() as the engine calls it: the prompt's rows with new tokens after them."""

    class Config:
        eos_token_id = [2]

    generation_config = Config()

    def __init__(self):
        self.calls: list[dict] = []
        self.answer = [11, 12, 13, 2]
        self.whole_prompt_seconds = 0.0

    def parameters(self):
        return iter([type("P", (), {"device": "cpu"})()])

    def generate(self, input_ids, attention_mask, max_new_tokens, pad_token_id, use_cache, **more):
        self.calls.append(dict(more, max_new_tokens=max_new_tokens, rows=input_ids.tolist()))
        if more.get("cache") is None:
            time.sleep(self.whole_prompt_seconds)
        rows = [row + self.answer[:max_new_tokens] for row in input_ids.tolist()]
        for criteria in more.get("stopping_criteria", []):
            for _ in self.answer[:max_new_tokens]:
                criteria(FakeTensor(rows), None)
        if more.get("return_dict_in_generate"):
            return type("Out", (), {"sequences": FakeTensor(rows), "logits": ["step"] * min(max_new_tokens, 4)})()
        return FakeTensor(rows)


class FakeTokenizer:
    pad_token_id, eos_token_id = 0, 2

    def decode(self, tokens, skip_special_tokens=True):
        return " ".join(str(t) for t in tokens)


class TestEngineGenerate(unittest.TestCase):
    """Engine.generate with a stand-in model: the calls it makes with and without a held prefix."""

    def setUp(self):
        self.engine = srv.Engine.__new__(srv.Engine)
        self.engine.torch, self.engine.model, self.engine.tokenizer = FakeTorch(), FakeLM(), FakeTokenizer()
        self.engine.max_model_len, self.engine.cache_kwarg, self.engine.prefix = 4096, "cache", None
        self.prompt: list[int] = []
        self.engine.render = lambda job: list(self.prompt)
        self.engine.top_two = lambda logits: [(11, 99, 9.0)] * len(logits)

        class Ticker(list):
            def __init__(inner):
                super().__init__([inner])
                inner.ticks = []

            def __call__(inner, input_ids, scores):
                inner.ticks.append(time.monotonic())

        self.engine.stop_on_text = lambda jobs, width: Ticker()
        self.lines: list[str] = []

    def job(self, **body):
        return srv.Job({"model": "m", "messages": [{"role": "user", "content": "x"}], **body}, DEFAULTS)

    def run_one(self, prompt, **body):
        self.prompt = prompt
        job = self.job(**body)
        self.engine.model.calls.clear()
        with contextlib.redirect_stdout(io.StringIO()) as printed:
            self.engine.generate([job])
        self.printed = printed.getvalue()
        self.assertTrue(job.done.wait(1))
        return job.result, self.engine.model.calls

    def test_without_a_prefix_cache_one_plain_call(self):
        result, calls = self.run_one([5, 6, 7])
        self.assertEqual(result["text"], "11 12 13")
        self.assertEqual(result["finish_reason"], "stop")
        self.assertEqual((result["prompt_tokens"], result["completion_tokens"]), (3, 3))
        self.assertEqual(calls, [{"do_sample": False, "max_new_tokens": 64, "rows": [[5, 6, 7]]}])

    def test_the_budget_cuts_the_answer(self):
        result, _ = self.run_one([5, 6, 7], max_tokens=2)
        self.assertEqual((result["text"], result["finish_reason"]), ("11 12", "length"))

    def test_a_held_prefix_is_passed_as_the_cache_and_checked_against_a_plain_call(self):
        states = []

        def build(ids):
            states.append(("built", len(ids)))
            return {"held": len(ids)}

        self.engine.prefix = srv.PrefixCache(build, lambda state: dict(state, copy=True), min_tokens=100, margin=10,
                                             verify=1, verify_every=0, check_tokens=2, log=self.lines.append)
        self.engine.model.whole_prompt_seconds = 0.05
        self.assertEqual(len(self.run_one(guided([1]), stop=["END"])[1]), 1)        # the first long prompt: plain
        result, calls = self.run_one(guided([2]), stop=["END"])
        self.assertEqual(states, [("built", 290)])
        self.assertEqual(result["text"], "11 12 13")
        # from the held prefix with the request's own budget, then the check from the whole prompt, cut short
        self.assertEqual([(call.get("cache"), call["max_new_tokens"]) for call in calls],
                         [({"held": 290, "copy": True}, 64), (None, 2)])
        self.assertTrue(all("stopping_criteria" in call for call in calls))
        self.assertIn("check 1: the same 2 tokens", self.lines[-1])
        self.assertIn("; 290 of 301 prompt tokens from the held prefix, checked", self.printed)
        self.assertIn("; prompt read in ", self.printed)
        _, calls = self.run_one(guided([3]), stop=["END"])                          # later answers: one call
        self.assertEqual([call.get("cache") for call in calls], [{"held": 290, "copy": True}])

    def test_a_differing_answer_reads_the_scores_and_falls_back(self):
        self.engine.prefix = srv.PrefixCache(lambda ids: {"held": len(ids)}, lambda state: dict(state),
                                             min_tokens=100, margin=10, verify=1, verify_every=0, check_tokens=3,
                                             log=self.lines.append)
        self.run_one(guided([1]))
        model = self.engine.model
        plain_generate = model.generate

        def generate(input_ids, attention_mask, max_new_tokens, pad_token_id, use_cache, **more):
            out = plain_generate(input_ids, attention_mask, max_new_tokens, pad_token_id, use_cache, **more)
            if more.get("cache") is not None:
                out.rows[0][-3] = 77          # the held prefix writes a different second token
            return out

        model.generate = generate
        result, calls = self.run_one(guided([2]))
        self.assertEqual(result["text"], "11 12 13")                 # the whole prompt's answer
        self.assertEqual([(call.get("cache") is not None, call["max_new_tokens"],
                           call.get("output_logits", False)) for call in calls],
                         [(True, 64, False), (False, 3, False), (False, 2, True), (False, 64, False)])
        self.assertIn("no tie", self.engine.prefix.off)

    def test_sampling_and_batches_go_the_plain_way(self):
        self.engine.prefix = srv.PrefixCache(lambda ids: {"held": len(ids)}, lambda state: dict(state),
                                             min_tokens=100, margin=10, log=self.lines.append)
        for _ in range(3):
            _, calls = self.run_one(guided([1]), temperature=0.7, seed=5)
            self.assertEqual([call.get("cache") for call in calls], [None])
        self.assertEqual(self.engine.torch.seeds, [5, 5, 5])
        self.assertEqual(self.engine.prefix.last, [])


if __name__ == "__main__":
    unittest.main()
