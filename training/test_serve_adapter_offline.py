#!/usr/bin/env python3
"""Offline tests of tools/serve_adapter_openai.py: the HTTP layer and the request queue, with a stub in place of the
model (no torch, no GPU).

    python3 training/test_serve_adapter_offline.py
"""
from __future__ import annotations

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


if __name__ == "__main__":
    unittest.main()
