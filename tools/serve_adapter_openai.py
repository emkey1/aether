#!/usr/bin/env python3
"""Serve a model in its training form over the OpenAI chat-completions API: the base as the trainer loads it
(4-bit by default), with a LoRA adapter attached when one is given.

    python serve_adapter_openai.py --model-id BASE [--adapter DIR] --served-model-name NAME --port 8000

For a model whose merged form is too large to serve where it trained (a 16-bit merge of Qwen3.8-Flash-Next is about
360 GB), this is what `aether_train_run.py score` serves when the family's serve block says "kind": "adapter": the
harness then scores an adapter minutes after training wrote it, and the base in the same form is the same command
without --adapter. It is a scoring tool, not a production server: one request is generated at a time by default
(the model trained on unpadded single records, and a padded batch is a different input for an architecture with
recurrent layers; --max-batch above 1 is there to be measured, not assumed), there is no streaming, and nothing is
cached between requests.

Endpoints, the ones the harness uses: POST /v1/chat/completions, GET /v1/models (with max_model_len), POST /tokenize
(vLLM's shape), GET /health.

The HTTP layer and the queue have no model in them: `Engine` is the only part that needs torch, so
training/test_serve_adapter_offline.py drives the server with a stub engine.
"""
from __future__ import annotations

import argparse
import json
import os
import queue
import sys
import threading
import time
import uuid
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

EXIT_MEMORY = 7  # the trainer's status for the same stop


def mem_available_gb() -> float | None:
    try:
        with open("/proc/meminfo", encoding="utf-8") as fh:
            for line in fh:
                if line.startswith("MemAvailable:"):
                    return int(line.split()[1]) / (1024 * 1024)
    except OSError:
        pass
    return None


class MemoryGuard(threading.Thread):
    """Exit the server before the host runs out of memory: on a GPU that shares memory with the CPU, running out
    freezes the host instead of failing the allocation. `floor_gb` 0 turns it off."""

    def __init__(self, floor_gb: float, interval: float = 1.0, report=None, log_seconds: float = 0.0):
        super().__init__(daemon=True)
        self.floor_gb, self.interval, self.report, self.log_seconds = floor_gb, interval, report, log_seconds

    def run(self) -> None:
        last = time.monotonic()
        while True:
            time.sleep(self.interval)
            available = mem_available_gb()
            if self.log_seconds and time.monotonic() - last >= self.log_seconds:
                last = time.monotonic()
                print(f"[memory] {self.report() if self.report else available}", flush=True)
            if self.floor_gb > 0 and available is not None and available < self.floor_gb:
                print(f"MEMORY GUARD: {available:.1f} GiB available, under the {self.floor_gb:g} GiB floor; "
                      f"stopping the server (exit {EXIT_MEMORY})", flush=True)
                os._exit(EXIT_MEMORY)


class BadRequest(Exception):
    """A request the server refuses; the text goes back to the client with status 400."""


def flatten_content(content) -> str:
    """A message's content as text: a string, or the text parts of the list form."""
    if isinstance(content, str):
        return content
    if isinstance(content, list):
        parts = []
        for part in content:
            if isinstance(part, dict) and part.get("type") == "text" and isinstance(part.get("text"), str):
                parts.append(part["text"])
            elif isinstance(part, str):
                parts.append(part)
            else:
                raise BadRequest("only text content is served")
        return "".join(parts)
    if content is None:
        return ""
    raise BadRequest("message content must be a string or a list of text parts")


def cut_at_stop(text: str, stops: list[str]) -> tuple[str, bool]:
    """`text` up to the earliest stop string, and whether one was found."""
    cut = min((i for i in (text.find(s) for s in stops if s) if i >= 0), default=-1)
    return (text[:cut], True) if cut >= 0 else (text, False)


def trim_row(new: list[int], budget: int, eos: set[int], pad: int | None) -> tuple[list[int], bool]:
    """A generated row's own tokens: up to its budget, cut before the first end-of-sequence token, and without the
    padding a batch adds after a row has stopped. Returns the tokens and whether the model ended the answer."""
    new = new[:budget]
    for i, token in enumerate(new):
        if token in eos:
            return new[:i], True
    while new and new[-1] == pad:
        new = new[:-1]
    return new, False


class Job:
    """One chat-completions request on its way through the engine."""

    def __init__(self, body: dict, defaults: dict):
        messages = body.get("messages")
        if not isinstance(messages, list) or not messages:
            raise BadRequest("messages must be a non-empty list")
        self.messages = []
        for message in messages:
            if not isinstance(message, dict) or message.get("role") not in ("system", "user", "assistant"):
                raise BadRequest("each message needs a role of system, user or assistant")
            self.messages.append({"role": message["role"], "content": flatten_content(message.get("content"))})
        if body.get("stream"):
            raise BadRequest("streaming is not served")
        if body.get("n", 1) != 1:
            raise BadRequest("n must be 1")
        budget = body.get("max_completion_tokens", body.get("max_tokens", defaults["max_new_tokens"]))
        if not isinstance(budget, int) or isinstance(budget, bool) or budget <= 0:
            raise BadRequest("max_tokens must be a positive whole number")
        self.max_new_tokens = min(budget, defaults["max_new_tokens_cap"])
        temperature = body.get("temperature", 0)
        if not isinstance(temperature, (int, float)) or isinstance(temperature, bool) or temperature < 0:
            raise BadRequest("temperature must be 0 or more")
        self.temperature = float(temperature)
        top_p = body.get("top_p", 1.0)
        if not isinstance(top_p, (int, float)) or isinstance(top_p, bool) or not 0 < top_p <= 1:
            raise BadRequest("top_p must be above 0 and at most 1")
        self.top_p = float(top_p)
        seed = body.get("seed")
        if seed is not None and (not isinstance(seed, int) or isinstance(seed, bool)):
            raise BadRequest("seed must be a whole number")
        self.seed = seed
        stop = body.get("stop")
        stop = [stop] if isinstance(stop, str) else (stop or [])
        if not isinstance(stop, list) or not all(isinstance(s, str) for s in stop):
            raise BadRequest("stop must be a string or a list of strings")
        self.stop = [s for s in stop if s]
        kwargs = body.get("chat_template_kwargs", {})
        if not isinstance(kwargs, dict):
            raise BadRequest("chat_template_kwargs must be an object")
        self.chat_template_kwargs = dict(defaults["chat_template_kwargs"]) | kwargs
        self.done = threading.Event()
        self.result: dict | None = None
        self.error: tuple[int, str] | None = None
        self.queued_at = time.monotonic()

    def batch_key(self) -> tuple:
        """Jobs generated together share their settings. A sampled job goes alone, so that its seed is its own; a
        greedy job's seed changes nothing."""
        if self.temperature > 0:
            return ("alone", id(self))
        return ("greedy", json.dumps(self.chat_template_kwargs, sort_keys=True))

    def finish(self, text: str, finish_reason: str, prompt_tokens: int, completion_tokens: int) -> None:
        self.result = {"text": text, "finish_reason": finish_reason, "prompt_tokens": prompt_tokens,
                       "completion_tokens": completion_tokens}
        self.done.set()

    def fail(self, status: int, message: str) -> None:
        self.error = (status, message)
        self.done.set()


class Engine:
    """The model: Unsloth's loader, the adapter if there is one, and greedy or sampled generation."""

    def __init__(self, args):
        import torch
        from unsloth import FastLanguageModel

        self.torch = torch
        if args.loader == "fast_model":
            from unsloth import FastModel as loader
        else:
            loader = FastLanguageModel
        kwargs = dict(attn_implementation="sdpa", model_name=args.adapter or args.model_id,
                      max_seq_length=args.max_model_len, dtype=None, load_in_4bit=args.load_in_4bit,
                      load_in_8bit=False, local_files_only=True, device_map="auto")
        overrides = json.loads(args.loader_kwargs)
        if not isinstance(overrides, dict):
            raise SystemExit("--loader-kwargs must be a JSON object")
        for key, value in overrides.items():  # as the trainer reads them: null drops the argument
            if value is None:
                kwargs.pop(key, None)
            else:
                kwargs[key] = value
        started = time.monotonic()
        model, loaded = loader.from_pretrained(**kwargs)
        self.tokenizer = loaded.tokenizer if hasattr(loaded, "tokenizer") else loaded
        if self.tokenizer.pad_token is None:
            self.tokenizer.pad_token = self.tokenizer.eos_token
        self.tokenizer.padding_side = "left"
        self.model = loader.for_inference(model) or model
        self.model.eval()
        self.max_model_len = args.max_model_len
        adapters = sorted(getattr(self.model, "peft_config", {}) or {})
        if args.adapter and not adapters:
            raise SystemExit(f"--adapter {args.adapter}: the loaded model carries no adapter")
        print(f"model loaded in {time.monotonic() - started:.0f} s: {args.adapter or args.model_id}; "
              f"adapters {adapters or 'none'}; {self.memory_report()}", flush=True)

    def memory_report(self) -> str:
        torch = self.torch
        text = f"host available {mem_available_gb() or 0:.1f} GiB"
        if torch.cuda.is_available():
            gib = 1024 ** 3
            text += (f" | cuda allocated {torch.cuda.memory_allocated() / gib:.1f}, "
                     f"reserved {torch.cuda.memory_reserved() / gib:.1f}, "
                     f"peak {torch.cuda.max_memory_allocated() / gib:.1f}")
        return text

    def count_tokens(self, text: str) -> list[int]:
        return self.tokenizer(text, add_special_tokens=False)["input_ids"]

    def render(self, job: Job) -> list[int]:
        text = self.tokenizer.apply_chat_template(job.messages, tokenize=False, add_generation_prompt=True,
                                                  **job.chat_template_kwargs)
        return self.tokenizer(text, add_special_tokens=False)["input_ids"]

    def stop_on_text(self, jobs: list[Job], width: int):
        """A stopping rule that ends a row once the text it has generated holds one of its request's stop strings.
        It reads the row's last tokens at each step, which costs nothing beside a step of the model."""
        from transformers import StoppingCriteria, StoppingCriteriaList

        torch, tokenizer = self.torch, self.tokenizer

        class StopOnText(StoppingCriteria):
            def __init__(self):
                self.stopped = [False] * len(jobs)

            def __call__(self, input_ids, scores, **kwargs):
                for i, job in enumerate(jobs):
                    if self.stopped[i] or not job.stop or input_ids.shape[1] <= width:
                        continue
                    tail = input_ids[i, max(width, input_ids.shape[1] - 48):].tolist()
                    text = tokenizer.decode(tail, skip_special_tokens=True)
                    self.stopped[i] = any(stop in text for stop in job.stop)
                return torch.tensor(self.stopped, dtype=torch.bool, device=input_ids.device)

        return StoppingCriteriaList([StopOnText()])

    def generate(self, jobs: list[Job]) -> None:
        """Generate for jobs that share a batch key, and finish each one."""
        torch, tokenizer = self.torch, self.tokenizer
        prompts, live = [], []
        for job in jobs:
            ids = self.render(job)
            if len(ids) >= self.max_model_len:
                job.fail(400, f"the prompt is {len(ids)} tokens, and the server's context is {self.max_model_len}")
                continue
            job.max_new_tokens = min(job.max_new_tokens, self.max_model_len - len(ids))
            prompts.append(ids)
            live.append(job)
        if not live:
            return
        width = max(len(p) for p in prompts)
        pad = tokenizer.pad_token_id
        device = next(self.model.parameters()).device
        input_ids = torch.tensor([[pad] * (width - len(p)) + p for p in prompts], device=device)
        mask = torch.tensor([[0] * (width - len(p)) + [1] * len(p) for p in prompts], device=device)
        first = live[0]
        sampling = dict(do_sample=True, temperature=first.temperature, top_p=first.top_p) \
            if first.temperature > 0 else dict(do_sample=False)
        if first.seed is not None:
            torch.manual_seed(first.seed)
        budget = max(job.max_new_tokens for job in live)
        extra = {}
        if any(job.stop for job in live):
            extra["stopping_criteria"] = self.stop_on_text(live, width)
        started = time.monotonic()
        out = self.model.generate(input_ids=input_ids, attention_mask=mask, max_new_tokens=budget,
                                  pad_token_id=pad, use_cache=True, **sampling, **extra)
        seconds = time.monotonic() - started
        eos = self.model.generation_config.eos_token_id
        eos = {t for t in (*(eos if isinstance(eos, (list, tuple)) else [eos]), tokenizer.eos_token_id)
               if t is not None}
        total = 0
        for job, prompt, row in zip(live, prompts, out.tolist()):
            new, ended = trim_row(row[width:], job.max_new_tokens, eos, pad)
            text = tokenizer.decode(new, skip_special_tokens=True)
            text, stopped = cut_at_stop(text, job.stop)
            total += len(new)
            job.finish(text, "stop" if ended or stopped or len(new) < job.max_new_tokens else "length",
                       len(prompt), len(new))
        waited = started - min(job.queued_at for job in live)
        print(f"[generate] {len(live)} request(s), prompts {[len(p) for p in prompts]} tokens, {total} new tokens in "
              f"{seconds:.1f} s ({total / seconds if seconds else 0:.1f} tokens/s), queued {waited:.1f} s, "
              f"finish {[job.result['finish_reason'] for job in live]}", flush=True)


class Batcher(threading.Thread):
    """The one thread that calls the engine: requests wait in a queue and are generated in arrival order, up to
    `max_batch` with the same batch key at a time."""

    def __init__(self, engine, max_batch: int = 1, batch_wait: float = 0.05):
        super().__init__(daemon=True)
        self.engine, self.max_batch, self.batch_wait = engine, max(1, max_batch), batch_wait
        self.jobs: queue.Queue = queue.Queue()
        self.held: list[Job] = []  # taken off the queue while a batch was gathered, but with another key

    def submit(self, job: Job) -> None:
        self.jobs.put(job)

    def next_batch(self) -> list[Job]:
        first = self.held.pop(0) if self.held else self.jobs.get()
        batch, key = [first], first.batch_key()
        if key[0] == "alone":
            return batch
        deadline = time.monotonic() + self.batch_wait
        while len(batch) < self.max_batch:
            match = next((j for j in self.held if j.batch_key() == key), None)
            if match is not None:
                self.held.remove(match)
                batch.append(match)
                continue
            try:
                job = self.jobs.get(timeout=max(0.0, deadline - time.monotonic()))
            except queue.Empty:
                break
            (batch if job.batch_key() == key else self.held).append(job)
        return batch

    def run(self) -> None:
        while True:
            batch = self.next_batch()
            try:
                self.engine.generate(batch)
            except Exception as exc:  # noqa: BLE001 - a failed generation answers its requests; the server stays up
                print(f"[generate] FAILED: {exc!r}", flush=True)
                for job in batch:
                    if not job.done.is_set():
                        job.fail(500, f"generation failed: {exc!r}")
            for job in batch:
                if not job.done.is_set():
                    job.fail(500, "the engine returned without an answer")


def make_handler(batcher: Batcher, engine, name: str, defaults: dict):
    class Handler(BaseHTTPRequestHandler):
        protocol_version = "HTTP/1.1"

        def log_message(self, fmt, *args):  # the engine's own lines are the log
            pass

        def send_json(self, status: int, payload: dict) -> None:
            data = json.dumps(payload).encode("utf-8")
            self.send_response(status)
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(data)))
            self.end_headers()
            self.wfile.write(data)

        def send_error_json(self, status: int, message: str) -> None:
            self.send_json(status, {"error": {"message": message, "type": "invalid_request_error" if status == 400
                                              else "server_error", "code": status}})

        def read_body(self) -> dict:
            try:
                length = int(self.headers.get("Content-Length") or 0)
                body = json.loads(self.rfile.read(length).decode("utf-8") or "{}")
            except (ValueError, UnicodeDecodeError) as exc:
                raise BadRequest(f"the body is not JSON: {exc}") from None
            if not isinstance(body, dict):
                raise BadRequest("the body must be a JSON object")
            return body

        def do_GET(self):
            path = self.path.split("?")[0].rstrip("/")
            if path in ("/v1/models", "/models"):
                self.send_json(200, {"object": "list", "data": [
                    {"id": name, "object": "model", "owned_by": "aether", "max_model_len": defaults["max_model_len"]}]})
            elif path == "/health":
                self.send_json(200, {"status": "ok"})
            else:
                self.send_error_json(404, f"no such path: {path}")

        def do_POST(self):
            path = self.path.split("?")[0].rstrip("/")
            try:
                body = self.read_body()
                if path == "/tokenize":
                    text = body.get("prompt", body.get("content"))
                    if not isinstance(text, str):
                        raise BadRequest("tokenize needs a prompt")
                    tokens = engine.count_tokens(text)
                    self.send_json(200, {"count": len(tokens), "tokens": tokens,
                                         "max_model_len": defaults["max_model_len"]})
                    return
                if path not in ("/v1/chat/completions", "/chat/completions"):
                    self.send_error_json(404, f"no such path: {path}")
                    return
                if body.get("model") not in (None, name):
                    raise BadRequest(f"this server serves {name!r}, not {body.get('model')!r}")
                job = Job(body, defaults)
            except BadRequest as exc:
                self.send_error_json(400, str(exc))
                return
            batcher.submit(job)
            job.done.wait()
            if job.error is not None:
                self.send_error_json(*job.error)
                return
            result = job.result
            self.send_json(200, {
                "id": "chatcmpl-" + uuid.uuid4().hex, "object": "chat.completion", "created": int(time.time()),
                "model": name,
                "choices": [{"index": 0, "finish_reason": result["finish_reason"],
                             "message": {"role": "assistant", "content": result["text"]}}],
                "usage": {"prompt_tokens": result["prompt_tokens"], "completion_tokens": result["completion_tokens"],
                          "total_tokens": result["prompt_tokens"] + result["completion_tokens"]}})

    return Handler


def serve(engine, name: str, defaults: dict, host: str, port: int, max_batch: int = 1,
          batch_wait: float = 0.05) -> tuple[ThreadingHTTPServer, Batcher]:
    """Start the batcher and bind the HTTP server; the caller runs serve_forever()."""
    batcher = Batcher(engine, max_batch=max_batch, batch_wait=batch_wait)
    batcher.start()
    httpd = ThreadingHTTPServer((host, port), make_handler(batcher, engine, name, defaults))
    httpd.daemon_threads = True
    return httpd, batcher


def parse_args(argv=None) -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--model-id", required=True, help="the base model's folder")
    parser.add_argument("--adapter", default="", help="a LoRA adapter's folder (its config names the base); "
                                                      "without it the base is served alone")
    parser.add_argument("--served-model-name", required=True)
    parser.add_argument("--host", default="0.0.0.0")
    parser.add_argument("--port", type=int, default=8000)
    parser.add_argument("--loader", choices=("language", "fast_model"), default="language")
    parser.add_argument("--load-in-4bit", action="store_true", default=True)
    parser.add_argument("--no-load-in-4bit", dest="load_in_4bit", action="store_false")
    parser.add_argument("--loader-kwargs", default="{}",
                        help="JSON over the loader's arguments, as the trainer's flag: null drops one")
    parser.add_argument("--chat-template-kwargs", default="{}",
                        help="JSON defaults for the chat template; a request's own chat_template_kwargs win")
    parser.add_argument("--max-model-len", type=int, default=32768, help="prompt plus answer, in tokens")
    parser.add_argument("--max-new-tokens-cap", type=int, default=8192, help="the most one answer may hold")
    parser.add_argument("--max-batch", type=int, default=1,
                        help="requests generated together (left-padded); 1 serves each as it was trained")
    parser.add_argument("--batch-wait-ms", type=float, default=50.0)
    parser.add_argument("--min-available-gb", type=float, default=0.0,
                        help="exit 7 when the host's available memory falls under this (0: off)")
    parser.add_argument("--memory-log-seconds", type=float, default=0.0)
    return parser.parse_args(argv)


def main(argv=None) -> int:
    args = parse_args(argv)
    defaults = {"max_new_tokens": min(1024, args.max_new_tokens_cap), "max_new_tokens_cap": args.max_new_tokens_cap,
                "max_model_len": args.max_model_len, "chat_template_kwargs": json.loads(args.chat_template_kwargs)}
    if not isinstance(defaults["chat_template_kwargs"], dict):
        raise SystemExit("--chat-template-kwargs must be a JSON object")
    guard = MemoryGuard(args.min_available_gb, log_seconds=args.memory_log_seconds)
    guard.start()
    engine = Engine(args)
    guard.report = engine.memory_report
    httpd, _ = serve(engine, args.served_model_name, defaults, args.host, args.port, max_batch=args.max_batch,
                     batch_wait=args.batch_wait_ms / 1000.0)
    print(f"serving {args.served_model_name} on {args.host}:{args.port} (max batch {args.max_batch})", flush=True)
    try:
        httpd.serve_forever()
    except KeyboardInterrupt:
        pass
    return 0


if __name__ == "__main__":
    sys.exit(main())
