#!/usr/bin/env python3
"""Run Unsloth QLoRA SFT for Aether on Qwen3-Coder-30B-A3B-Instruct."""

from __future__ import annotations

import argparse
import faulthandler
import importlib.util
import json
import math
import os
import random
import shutil
import re
import signal
import threading
import time
from pathlib import Path

# Match the existing Qwen training harness workaround.
_real_find_spec = importlib.util.find_spec


def _patched_find_spec(name: str, package: str | None = None):  # type: ignore[override]
    if name == "kernels" or name.startswith("kernels."):
        return None
    return _real_find_spec(name, package)


importlib.util.find_spec = _patched_find_spec

import torch
from datasets import Dataset
from unsloth import FastLanguageModel
from transformers import AutoTokenizer, EarlyStoppingCallback, TrainerCallback
from trl import SFTConfig, SFTTrainer

# peft's LoRA layer dispatcher probes is_torchao_available() for every target module
# regardless of whether the model actually uses torchao quantization; this pipeline
# never does (only bitsandbytes 4-bit/8-bit, or no quantization at all for 16-bit), but
# the tf520-fla image's installed torchao (0.14.0) is older than peft's minimum
# (0.16.0), so the probe raises ImportError instead of returning False -- crashing
# get_peft_model() for the plain (non-quantized) 16-bit LoRA case specifically, since
# quantized cases match a different dispatcher first and never reach this check. Patch
# it to a no-op False so PEFT falls through to the ordinary LoRA dispatcher.
try:
    import peft.import_utils as _peft_import_utils

    _peft_import_utils.is_torchao_available = lambda: False
except ImportError:
    pass
try:
    import peft.tuners.lora.torchao as _peft_lora_torchao

    _peft_lora_torchao.is_torchao_available = lambda: False
except ImportError:
    pass


TARGET_MODULES = [
    "q_proj",
    "k_proj",
    "v_proj",
    "o_proj",
    "gate_proj",
    "up_proj",
    "down_proj",
]


def mem_available_gb() -> float | None:
    """MemAvailable of the host, in GiB (a container sees the host's /proc/meminfo)."""
    try:
        with open("/proc/meminfo", encoding="ascii") as fh:
            for line in fh:
                if line.startswith("MemAvailable:"):
                    return int(line.split()[1]) / 1048576
    except OSError:
        pass
    return None


def swap_used_gb() -> float | None:
    """Swap in use on the host, in GiB; None without swap. MemAvailable alone hides a squeeze the kernel met by
    swapping this process out, as it did in qwen38-flash-next-v1's step 268."""
    total = free = None
    try:
        with open("/proc/meminfo", encoding="ascii") as fh:
            for line in fh:
                if line.startswith("SwapTotal:"):
                    total = int(line.split()[1])
                elif line.startswith("SwapFree:"):
                    free = int(line.split()[1])
    except OSError:
        return None
    if not total or free is None:
        return None
    return (total - free) / 1048576


def cuda_memory_gib() -> dict | None:
    """The device's allocator figures in GiB, or None without a CUDA device (a CPU run, the offline tests)."""
    cuda = getattr(torch, "cuda", None)
    if cuda is None or not cuda.is_available():
        return None
    return {"allocated": cuda.memory_allocated() / 2**30, "reserved": cuda.memory_reserved() / 2**30,
            "peak_allocated": cuda.max_memory_allocated() / 2**30, "peak_reserved": cuda.max_memory_reserved() / 2**30}


def memory_report() -> str:
    """Where the memory is: the host's available figure, this process's private and file-backed pages (a table
    left memory-mapped is file-backed and can be evicted; one read into private memory cannot), and the device's."""
    rss = {}
    try:
        with open("/proc/self/status", encoding="ascii") as fh:
            for line in fh:
                if line.startswith(("RssAnon:", "RssFile:", "RssShmem:")):
                    rss[line.split(":")[0]] = int(line.split()[1]) / 1048576
    except OSError:
        pass
    free = mem_available_gb()
    parts = [f"host available {'?' if free is None else f'{free:.1f}'} GiB"]
    swapped = swap_used_gb()
    if swapped is not None:
        parts.append(f"swap used {swapped:.1f}")
    parts += [f"{name} {value:.1f}" for name, value in rss.items()]
    cuda = cuda_memory_gib()
    if cuda is not None:
        parts.append(f"cuda allocated {cuda['allocated']:.1f}, reserved {cuda['reserved']:.1f}, peak "
                     f"{cuda['peak_allocated']:.1f}")
    return " | ".join(parts)


def release_cuda_cache() -> float:
    """Hand the device memory PyTorch holds but is not using back to the system; returns how many GiB that was.

    PyTorch's allocator keeps what a spike reserved. qwen38-flash-next-v1 (2026-12-08) allocated 93.3 GiB inside its
    step 268, 9.5 more than in any step before it, and from then on held 95.4 GiB reserved with 75.0 in use. On a box
    whose CPU and GPU share one memory those 20 GiB are the host's: seven steps later a checkpoint save took the host
    under its floor and the run ended at step 275 of 975. Only blocks no tensor uses are freed, so any thread may call
    this at any time; what a later step needs it reserves again."""
    cuda = getattr(torch, "cuda", None)
    if cuda is None or not cuda.is_available():
        return 0.0
    before = cuda.memory_reserved()
    cuda.empty_cache()
    return max(0.0, (before - cuda.memory_reserved()) / 2**30)


class MemoryGuard(threading.Thread):
    """On a box whose CPU and GPU share one memory, running out freezes the host instead of raising CUDA OOM. This
    watches MemAvailable and ends the process (exit 7) before that, and keeps the low-water mark for the record.

    Before it ends a run it hands back the device memory PyTorch holds unused (release_cuda_cache): whenever the host
    has less than relief_gb available, at most once every relief_seconds, and once more under the floor, where the run
    ends only if the host is still under it afterwards."""

    def __init__(self, min_available_gb: float, interval: float = 1.0, log_seconds: float = 0.0,
                 relief_gb: float = 0.0, relief_seconds: float = 15.0):
        super().__init__(daemon=True)
        self.min_available_gb = min_available_gb
        self.interval = interval
        self.log_seconds = log_seconds
        self.relief_gb = relief_gb
        self.relief_seconds = relief_seconds
        self.low_water_gb: float | None = None
        self.releases = 0  # the times a release handed something back, and how much in all: for run_metadata.json
        self.released_gb = 0.0
        self._last_relief: float | None = None

    def short(self, free: float | None) -> bool:
        """Is the host under the relief level?"""
        return self.relief_gb > 0 and free is not None and free < self.relief_gb

    def relieve(self, why: str) -> float:
        """Release the unused device memory and say so when it was worth a line; returns the GiB handed back."""
        freed = release_cuda_cache()
        self._last_relief = time.monotonic()
        if freed >= 0.1:
            self.releases += 1
            self.released_gb += freed
            print(f"[memory] {why}: handed back {freed:.1f} GiB of device memory held unused | {memory_report()}",
                  flush=True)
        return freed

    def check(self) -> None:
        """One look at the host: note the low-water mark, release under the relief level, end the run under the floor."""
        free = mem_available_gb()
        if free is None:
            return
        if self.low_water_gb is None or free < self.low_water_gb:
            self.low_water_gb = free
        if self.min_available_gb > 0 and free < self.min_available_gb:
            if self.relieve(f"{free:.1f} GiB available, under the {self.min_available_gb:g} GiB floor") > 0:
                time.sleep(0.2)  # the freed pages show in MemAvailable a moment later
                again = mem_available_gb()
                if again is not None and again >= self.min_available_gb:
                    return
                free = free if again is None else again
            print(f"MEMORY GUARD: {free:.1f} GiB available, under the {self.min_available_gb:g} GiB floor; "
                  f"ending the run before the host freezes (exit {EXIT_MEMORY})", flush=True)
            os._exit(EXIT_MEMORY)
        elif self.short(free) and (self._last_relief is None
                                   or time.monotonic() - self._last_relief >= self.relief_seconds):
            self.relieve(f"{free:.1f} GiB available, under the {self.relief_gb:g} GiB relief level")

    def run(self) -> None:
        last_log = time.monotonic()
        while True:
            if self.log_seconds > 0 and time.monotonic() - last_log >= self.log_seconds:
                last_log = time.monotonic()
                print(f"[memory] {memory_report()}", flush=True)
            self.check()
            time.sleep(self.interval)


def note_lengths(model, lengths: list) -> bool:
    """Have the model note the shape of each batch it is called on, for StepProbe's line: a step that is slow or large
    can then be matched to the records it held. A convenience, so nothing here may stop a run: False when the model
    takes no such hook."""
    def note(module, args, kwargs):
        try:
            ids = kwargs.get("input_ids") if kwargs else None
            if ids is None and args:
                ids = args[0]
            lengths.append(tuple(int(n) for n in ids.shape))
        except Exception:  # noqa: BLE001
            pass

    try:
        model.register_forward_pre_hook(note, with_kwargs=True)
    except Exception as exc:  # noqa: BLE001
        print(f"note: step lines will not show token counts ({exc!r})", flush=True)
        return False
    return True


def shape_text(shape: tuple) -> str:
    """A batch's shape as StepProbe prints it: the tokens of a one-row batch, rows x tokens otherwise."""
    if len(shape) == 2 and shape[0] == 1:
        return str(shape[1])
    return "x".join(str(n) for n in shape)


class StepProbe(TrainerCallback):
    """One line per optimizer step: its wall time, the tokens of each batch in it (note_lengths), the CUDA peak so far
    and the host's available memory.

    Under a memory floor it also hands unused device memory back to the host (MemoryGuard.relieve): before every eval
    and save, which need host memory of their own, between the eval and the save, and after a step that left the host
    under the relief level."""

    def __init__(self, guard: MemoryGuard | None, lengths: list | None = None):
        self.guard = guard
        self.lengths = lengths
        self.last = time.monotonic()

    def guarded(self) -> bool:
        return self.guard is not None and self.guard.min_available_gb > 0

    def on_train_begin(self, args, state, control, **kwargs):
        if self.lengths is not None:
            del self.lengths[:]  # whatever a check before training ran through the model

    def on_step_end(self, args, state, control, **kwargs):
        now = time.monotonic()
        low = self.guard.low_water_gb if self.guard is not None else None
        tokens = ""
        if self.lengths:
            tokens = f" | tokens {'+'.join(shape_text(shape) for shape in self.lengths)}"
            del self.lengths[:]
        print(f"[step {state.global_step}] {now - self.last:.1f} s{tokens} | {memory_report()} | host low "
              f"{'?' if low is None else f'{low:.1f}'}", flush=True)
        self.last = now
        if not self.guarded():
            return
        if getattr(control, "should_evaluate", False) or getattr(control, "should_save", False):
            self.guard.relieve(f"step {state.global_step}, before its eval and save")
        elif self.guard.short(mem_available_gb()):
            self.guard.relieve(f"step {state.global_step} left the host under the "
                               f"{self.guard.relief_gb:g} GiB relief level")

    def on_evaluate(self, args, state, control, **kwargs):
        if self.lengths is not None:
            del self.lengths[:]  # the eval's batches are not the next step's
        if self.guarded():
            self.guard.relieve(f"step {state.global_step}, after its eval")


def memory_relief_gb(floor_gb: float, asked: float | None) -> float:
    """The relief level a run gets: none without a floor, the one asked for, else 6 GiB over the floor. In
    qwen38-flash-next-v1 (floor 6) the host had 15 to 16.4 GiB available after a normal step and 11.7 after the step
    whose spike the allocator kept, so 12 tells the two apart."""
    if floor_gb <= 0:
        return 0.0
    if asked is not None:
        return max(0.0, asked)
    return floor_gb + 6.0


class KeepCheckpoints(TrainerCallback):
    """Copy the adapter (not the optimizer state) of chosen steps' checkpoints to output_dir/keep/, beyond
    save_total_limit's reach, so a long run leaves its intermediate points to be merged and scored."""

    SKIP = {"optimizer.pt", "scheduler.pt", "rng_state.pth", "training_args.bin"}

    def __init__(self, output_dir: Path, steps: set[int]):
        self.output_dir, self.steps = Path(output_dir), steps

    def on_save(self, args, state, control, **kwargs):
        if state.global_step not in self.steps:
            return
        src = self.output_dir / f"checkpoint-{state.global_step}"
        dst = self.output_dir / "keep" / f"checkpoint-{state.global_step}"
        try:  # keeping is a convenience: a failure here must never stop the training run
            if src.is_dir() and not dst.exists():
                dst.mkdir(parents=True)
                for f in src.iterdir():
                    if f.is_file() and f.name not in self.SKIP:
                        shutil.copy2(f, dst / f.name)
                print(f"kept {dst} (epoch {state.epoch:.3f})", flush=True)
        except Exception as exc:  # noqa: BLE001
            print(f"WARNING: could not keep {src}: {exc!r}", flush=True)


# The exit status of a run the divergence stop ended: the container's exit code, which `docker ps -a` shows. The
# driver's score waiter gives up with the same status.
EXIT_DIVERGED = 6
EXIT_MEMORY = 7


def _finite_or_text(value: float) -> float | str:
    """A loss as JSON can hold it: json.dumps writes NaN and Infinity, which strict readers refuse."""
    return value if math.isfinite(value) else str(value)


class DivergenceStop(TrainerCallback):
    """Stop a run whose eval loss has left its best behind (--divergence-stop-ratio; off unless given).

    From the min_evals-th eval on (the first only sets the best), an eval loss above ratio x the best eval loss of the
    earlier evals stops training at that step. main() then writes no final adapter and no merged export, records the
    stop under "diverged" in run_metadata.json and exits EXIT_DIVERGED. gemma4-12b-c1 (2026-11-25) diverged at step 54
    of 978: eval loss 0.14 at step 50, 6.59 at step 75 and 4.13 at the end. With load_best_model_at_end false its export
    was the diverged model, about 1.8 GPU hours after the divergence was visible. Healthy runs of that recipe end within
    1.2 x their best eval loss.

    A NaN or inf eval loss stops the run at any eval, before min_evals too. It means non-finite logits or weights, which
    no later step recovers from (the optimizer carries a NaN on), and a ratio test never fires on one (NaN > x is
    false), so without this the run would train to its end on it. Training loss is not watched: the Trainer's
    logging_nan_inf_filter hides a non-finite step loss in the logs, and a step that poisons the weights makes the next
    eval loss non-finite.

    Until it fires the callback only reads eval losses, so a run it never stops trains, saves and exports as it would
    without it.
    """

    def __init__(self, ratio: float, min_evals: int):
        self.ratio, self.min_evals = ratio, min_evals
        self.history: list[tuple[int, float]] = []  # (step, eval loss), every eval of the run
        self.stopped: dict | None = None

    def on_train_begin(self, args, state, control, **kwargs):
        # A resumed run's earlier evals come back with the checkpoint's trainer state.
        self.history = [(int(e.get("step", 0)), float(e["eval_loss"])) for e in state.log_history if "eval_loss" in e]

    def on_evaluate(self, args, state, control, metrics=None, **kwargs):
        loss = (metrics or {}).get("eval_loss")
        if loss is None or self.stopped is not None:
            return
        self.stopped = self.check(int(state.global_step), float(loss))
        if self.stopped is not None:
            control.should_training_stop = True
            print(f"DIVERGED: {self.stopped['message']}; stopping without an export", flush=True)

    def check(self, step: int, loss: float) -> dict | None:
        """Record one eval; the stop's record when this eval ends the run, else None."""
        earlier = [(s, value) for s, value in self.history if math.isfinite(value)]
        self.history.append((step, loss))
        best_step, best = min(earlier, key=lambda e: e[1]) if earlier else (None, None)
        if not math.isfinite(loss):
            message = f"eval loss {loss} at step {step} is not finite"
        elif best is not None and len(self.history) >= self.min_evals and loss > self.ratio * best:
            message = (f"eval loss {loss:.4f} at step {step} is {loss / best:.2f} x the best, {best:.4f} at step "
                       f"{best_step} (the stop is above {self.ratio:g} x, from eval {self.min_evals})")
        else:
            return None
        return {"step": step, "eval_loss": _finite_or_text(loss), "best_eval_loss": best, "best_step": best_step,
                "evals": len(self.history), "ratio": self.ratio, "min_evals": self.min_evals, "message": message}


def diverged_record(output_dir: Path) -> dict | None:
    """The "diverged" record of an earlier attempt of this run in output_dir, if it stopped that way."""
    try:
        record = json.loads((output_dir / "run_metadata.json").read_text(encoding="utf-8")).get("diverged")
    except (OSError, ValueError, AttributeError):
        return None
    return record if isinstance(record, dict) else None


def merged_kwargs(defaults: dict, overrides_json: str, flag: str) -> dict:
    """`defaults` with a family's JSON overrides applied: a null value drops the argument, anything else sets it."""
    overrides = json.loads(overrides_json)
    if not isinstance(overrides, dict):
        raise SystemExit(f"{flag} must be a JSON object")
    out = dict(defaults)
    for key, value in overrides.items():
        if value is None:
            out.pop(key, None)
        else:
            out[key] = value
    return out


def load_text_tokenizer(model_id: str, local_files_only: bool):
    """The tokenizer whose chat template renders the training text, before the model loads. A checkpoint that ships a
    tiktoken vocabulary at its top level and keeps tokenizer.json and the Jinja template in `tokenizer-compat/`
    (Qwen4-35B-A3B) loads from the top level with no template; the folder is read instead, as Unsloth's loader does.
    The two give the same ids (probed on every record of v3e-20261208, 2026-12-10)."""
    tokenizer = AutoTokenizer.from_pretrained(model_id, use_fast=True, local_files_only=local_files_only)
    compat = Path(str(model_id)) / "tokenizer-compat"
    if getattr(tokenizer, "chat_template", None) is None and compat.is_dir():
        tokenizer = AutoTokenizer.from_pretrained(str(compat), use_fast=True, local_files_only=local_files_only)
        print(f"tokenizer: no chat template at the top level of {model_id}; rendering with {compat}", flush=True)
    return tokenizer


def fast_loader(name: str):
    """The Unsloth entry point a family loads through. FastLanguageModel is the text path; a multimodal architecture
    (Gemma 4) goes through FastModel, which returns a processor where the text path returns a tokenizer."""
    if name == "fast_model":
        from unsloth import FastModel

        return FastModel
    return FastLanguageModel


def describe_lora_coverage(model) -> dict:
    """Where LoRA attached, by kind of layer, and the trainable share. For an MoE this answers whether the routed
    experts are trained or only attention and the shared expert (a family's dense target names miss fused experts)."""
    groups: dict[str, int] = {}
    for name, _ in model.named_modules():
        if not name.endswith("lora_A"):
            continue
        kind = ("routed experts" if ".experts." in name or name.split(".lora_A")[0].endswith(".experts")
                else "shared expert" if "shared_expert" in name
                else "attention" if any(k in name for k in ("self_attn", "linear_attn", "attention"))
                else "mlp")
        groups[kind] = groups.get(kind, 0) + 1
    for name, param in model.named_parameters():
        if "lora" in name and param.requires_grad and ".experts" in name and "lora_A" not in name:
            groups.setdefault("routed experts (parameters)", 0)
            groups["routed experts (parameters)"] += 1
    trainable = sum(p.numel() for p in model.parameters() if p.requires_grad)
    total = sum(p.numel() for p in model.parameters())
    return {"lora_modules": groups, "trainable_params": trainable, "total_params": total,
            "trainable_pct": round(100 * trainable / max(total, 1), 4)}


def lora_layer_indices(module_names) -> dict[int, int]:
    """LoRA modules per decoder layer index, from module names like ...layers.20.self_attn.q_proj.lora_A."""
    layers: dict[int, int] = {}
    for name in module_names:
        if name.endswith("lora_A"):
            match = re.search(r"\.layers\.(\d+)\.", name)
            key = int(match.group(1)) if match else -1
            layers[key] = layers.get(key, 0) + 1
    return layers


def check_lora_layers(model, wanted: list[int]) -> None:
    """Stop unless LoRA sits on every wanted layer and on no other: an ignored layers_to_transform would train every
    layer, and a run asked to adapt layers 20 to 47 would then measure the all-layer recipe."""
    found = lora_layer_indices(name for name, _ in model.named_modules())
    if set(found) != set(wanted):
        extra, missing = sorted(set(found) - set(wanted)), sorted(set(wanted) - set(found))
        raise SystemExit(f"LoRA layers differ from --layers-to-transform: extra {extra}, missing {missing}")
    print(f"LoRA layer check: {sum(found.values())} LoRA modules on exactly the {len(wanted)} requested layers", flush=True)


def find_resumable_checkpoint(output_dir: Path) -> str | None:
    """Return the highest-step checkpoint dir with an intact trainer_state.json, or None.

    host-b has crashed mid-training more than once; a crash mid-checkpoint-write leaves a
    zero-byte, corrupt checkpoint-N dir with a *higher* step number than the last good
    one, and transformers' own get_last_checkpoint() doesn't validate contents -- it would
    pick the corrupt one. Validate instead of trusting the highest step number.
    """
    if not output_dir.exists():
        return None
    candidates: list[tuple[int, str]] = []
    for entry in output_dir.iterdir():
        if not entry.is_dir():
            continue
        match = re.match(r"^checkpoint-(\d+)$", entry.name)
        if not match:
            continue
        state_file = entry / "trainer_state.json"
        if not state_file.exists() or state_file.stat().st_size == 0:
            continue
        try:
            json.loads(state_file.read_text(encoding="utf-8"))
        except (json.JSONDecodeError, OSError):
            continue
        candidates.append((int(match.group(1)), str(entry)))
    if not candidates:
        return None
    candidates.sort()
    return candidates[-1][1]


def fully_masked_rows(dataset) -> int | None:
    """Rows whose labels are all -100 (None when the dataset has no labels column)."""
    try:
        if "labels" not in dataset.column_names:
            return None
        return sum(1 for labels in dataset["labels"] if all(value == -100 for value in labels))
    except Exception as exc:  # pragma: no cover - depends on the image's datasets
        print(f"response masking check skipped: {exc}", flush=True)
        return None


def file_sha256(path: Path | None) -> str | None:
    if path is None or not path.exists():
        return None
    import hashlib

    return hashlib.sha256(path.read_bytes()).hexdigest()


def library_versions() -> dict[str, str]:
    import importlib.metadata as metadata

    versions: dict[str, str] = {}
    for name in ("torch", "transformers", "trl", "peft", "unsloth", "unsloth_zoo", "bitsandbytes",
                 "accelerate", "datasets", "flash-linear-attention"):
        try:
            versions[name] = metadata.version(name)
        except metadata.PackageNotFoundError:
            pass
    return versions


def read_jsonl(path: Path) -> list[dict]:
    rows: list[dict] = []
    with path.open("r", encoding="utf-8") as handle:
        for line in handle:
            line = line.strip()
            if line:
                rows.append(json.loads(line))
    return rows


def read_json(path: Path) -> dict:
    return json.loads(path.read_text(encoding="utf-8"))


def round_up(value: int, multiple: int) -> int:
    if multiple <= 0:
        return value
    return ((value + multiple - 1) // multiple) * multiple


# Passed to every apply_chat_template call (--chat-template-kwargs). Training text
# must render the way the served prompt does: Qwen3.8's template inserts a
# "Reasoning effort is set to xhigh" system turn unless enable_thinking=False is
# given, which the benchmark's requests always send (Qwen3.6's never did).
CHAT_TEMPLATE_KWARGS: dict = {}
# --render-as-served: a record is the served prompt plus the rest of the template's own rendering. Gemma 4 with thinking
# off ends its generation prompt with an empty thought channel that a finished turn does not have.
RENDER_AS_SERVED = False


def materialize_chat_text(tokenizer: AutoTokenizer, messages: list[dict]) -> str:
    rendered = tokenizer.apply_chat_template(
        messages,
        tokenize=False,
        add_generation_prompt=False,
        **CHAT_TEMPLATE_KWARGS,
    )
    if not isinstance(rendered, str):
        raise TypeError("chat template did not return text")
    if RENDER_AS_SERVED:
        prompt = tokenizer.apply_chat_template(
            messages[:-1],
            tokenize=False,
            add_generation_prompt=True,
            **CHAT_TEMPLATE_KWARGS,
        )
        rendered = prompt + rendered[len(os.path.commonprefix([prompt, rendered])):]
    return rendered


def check_served_prefix(trainer, tokenizer: AutoTokenizer, record: dict) -> None:
    """Fail before the first step unless the first row begins with the served prompt, token for token, and its loss
    begins right after it. A doubled <bos> or a lost thought channel would otherwise show only as a worse score."""
    prompt = tokenizer.apply_chat_template(
        record["messages"][:-1],
        tokenize=False,
        add_generation_prompt=True,
        **CHAT_TEMPLATE_KWARGS,
    )
    want = tokenizer(prompt, add_special_tokens=False)["input_ids"]
    row = trainer.train_dataset[0]
    if list(row["input_ids"][:len(want)]) != want:
        raise SystemExit(f"first row does not begin with the served prompt: {list(row['input_ids'][:6])} against {want[:6]}")
    if "labels" in row:
        labels = list(row["labels"])
        if any(value != -100 for value in labels[:len(want)]) or labels[len(want)] == -100:
            raise SystemExit("response masking does not start the loss right after the served prompt")
    print(f"served-prompt check: first row starts with the {len(want)}-token served prompt", flush=True)


def chunk_reference_text(text: str, *, max_chars: int = 6000) -> list[str]:
    sections: list[str] = []
    current: list[str] = []
    current_len = 0
    for line in text.splitlines():
        is_heading = line.startswith("#")
        line_len = len(line) + 1
        if current and ((is_heading and current_len >= max_chars // 2) or current_len + line_len > max_chars):
            sections.append("\n".join(current).strip() + "\n")
            current = []
            current_len = 0
        current.append(line)
        current_len += line_len
    if current:
        sections.append("\n".join(current).strip() + "\n")
    return [section for section in sections if section.strip()]


def slugify(value: str) -> str:
    return re.sub(r"[^A-Za-z0-9._-]+", "_", value).strip("._-") or "reference"


def load_supervised_records(path: Path) -> list[dict]:
    if not path.exists():
        return []
    rows = read_jsonl(path)
    records: list[dict] = []
    for row in rows:
        verification = row.get("verification") or {}
        if verification.get("returncode") != 0:
            continue
        records.append(
            {
                "id": row.get("id", ""),
                "kind": row.get("kind", ""),
                "messages": row.get("messages", []),
            }
        )
    return records


def load_reference_records(path: Path | None) -> list[dict]:
    if path is None or not path.exists():
        return []
    payload = read_json(path)
    records: list[dict] = []
    for item in payload.get("items", []):
        ref_path = str(item.get("path", "reference"))
        content = str(item.get("content", "")).strip()
        if not content:
            continue
        for idx, chunk in enumerate(chunk_reference_text(content), start=1):
            records.append(
                {
                    "id": f"{slugify(ref_path)}_chunk_{idx}",
                    "kind": "reference_corpus",
                    "text": f"### REFERENCE\n{ref_path}\n\n{chunk}".strip() + "\n",
                }
            )
    return records


def load_raw_corpus_records(path: Path | None) -> list[dict]:
    if path is None or not path.exists():
        return []
    payload = read_json(path)
    records: list[dict] = []
    for item in payload.get("items", []):
        corpus_path = str(item.get("path", "corpus"))
        content = str(item.get("content", "")).strip()
        if not content:
            continue
        records.append(
            {
                "id": f"raw_{slugify(corpus_path)}",
                "kind": "raw_aether_corpus",
                "text": content + "\n",
            }
        )
    return records


def attach_text(records: list[dict], tokenizer: AutoTokenizer) -> list[dict]:
    enriched: list[dict] = []
    for record in records:
        text = record.get("text")
        if not isinstance(text, str):
            text = materialize_chat_text(tokenizer, record["messages"])
        enriched.append(
            {
                "id": record["id"],
                "kind": record["kind"],
                "messages": record.get("messages", []),
                "text": text,
            }
        )
    return enriched


def compute_dynamic_max_seq_length(
    records: list[dict],
    tokenizer: AutoTokenizer,
    *,
    margin_tokens: int,
    round_multiple: int,
    min_seq_length: int,
    max_seq_length_cap: int,
) -> tuple[int, int]:
    longest = 0
    for record in records:
        token_count = len(tokenizer(record["text"], add_special_tokens=False)["input_ids"])
        if token_count > longest:
            longest = token_count
    suggested = round_up(longest + margin_tokens, round_multiple)
    suggested = max(suggested, min_seq_length)
    suggested = min(suggested, max_seq_length_cap)
    return suggested, longest


def build_datasets(
    *,
    instruction_jsonl: Path,
    repair_jsonl: Path,
    corpus_json: Path | None,
    reference_json: Path | None,
    seed: int,
    eval_cases: int,
    tokenizer: AutoTokenizer,
    include_raw_corpus: bool,
    include_reference: bool,
) -> tuple[list[dict], list[dict]]:
    supervised = load_supervised_records(instruction_jsonl) + load_supervised_records(repair_jsonl)
    raw_corpus = load_raw_corpus_records(corpus_json) if include_raw_corpus else []
    reference_records = load_reference_records(reference_json) if include_reference else []

    rng = random.Random(seed)

    if supervised:
        # Hold the eval split out of the instruction-style records so eval_loss and
        # load_best_model_at_end track instruction-following, not raw continuation.
        # (v6 held out raw corpus and therefore selected the most over-specialized,
        # least instruction-following checkpoint -> no-guide accuracy collapsed to 0.)
        pool = list(supervised)
        rng.shuffle(pool)
        holdout = min(max(1, eval_cases), len(pool) - 1)
        eval_records = pool[:holdout]
        train_records = pool[holdout:] + raw_corpus + reference_records
    else:
        # Legacy fallback: no supervised data, hold out from raw corpus.
        if len(raw_corpus) < 2:
            raise SystemExit(
                "need supervised records (instruction/repair) or at least two raw corpus records"
            )
        pool = list(raw_corpus)
        rng.shuffle(pool)
        holdout = min(max(1, eval_cases), len(pool) - 1)
        eval_records = pool[:holdout]
        train_records = pool[holdout:] + reference_records

    return attach_text(train_records, tokenizer), attach_text(eval_records, tokenizer)


# What a FastModel merge takes back from the base. Its weights keep the base's names and layout, but a newer transformers
# rewrites config.json in a form the serving image's older one cannot read (Gemma 4: per_layer_config replaces
# global_head_dim and num_global_key_value_heads, and vLLM stops at the missing value).
BASE_FILES = ("config.json", "generation_config.json", "tokenizer.json", "tokenizer_config.json",
              "chat_template.jinja", "processor_config.json")


def restore_base_files(base: Path, merged: Path) -> None:
    for name in BASE_FILES:
        if (base / name).is_file():
            shutil.copy2(base / name, merged / name)
    print(f"merged export: non-weight files restored from {base}", flush=True)
    # A quantized base (an FP8 release) says so in its config.json. The merged weights are 16-bit and carry no scale
    # tensors, so that claim must not come back with the file: a loader would look for scales that are not there.
    config = merged / "config.json"
    if config.is_file():
        data = json.loads(config.read_text(encoding="utf-8"))
        if data.pop("quantization_config", None) is not None:
            config.write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")
            print("merged export: quantization_config left out of the restored config.json (the merged weights are 16-bit)",
                  flush=True)


def export_merged_16bit(model, tokenizer, output_dir: Path) -> Path:
    """Dequantize the 4-bit base, merge the LoRA, and write a 16-bit HF checkpoint.

    This is the vLLM-loadable / Model-Optimizer-loadable artifact. NVFP4 export
    (modelopt_nvfp4_export.py) consumes exactly this directory. ~57 GiB for the
    30B base, so point --merged-output-dir at /storage (NFS), not / (constrained).
    """
    output_dir.mkdir(parents=True, exist_ok=True)
    # Unsloth's 8-bit loading path (FastBaseModel.from_pretrained) monkeypatches a
    # get_loading_attributes lambda directly onto the BitsAndBytesConfig instance;
    # unsloth_zoo's merged_16bit save calls config.save_pretrained() (which JSON-dumps
    # quantization_config) BEFORE its own _remove_quantization_config cleanup runs, so
    # that lambda crashes json.dumps with "Object of type function is not JSON
    # serializable". Strip it before saving; no-op when absent (4-bit/16-bit runs).
    quant_config = getattr(model.config, "quantization_config", None)
    if quant_config is not None and hasattr(quant_config, "get_loading_attributes"):
        try:
            delattr(quant_config, "get_loading_attributes")
        except (AttributeError, TypeError):
            pass
    model.save_pretrained_merged(str(output_dir), tokenizer, save_method="merged_16bit")
    return output_dir


def export_gguf_variants(model, tokenizer, output_dir: Path, methods: list[str]) -> list[str]:
    completed: list[str] = []
    if not methods:
        return completed
    gguf_dir = output_dir / "gguf"
    gguf_dir.mkdir(parents=True, exist_ok=True)
    for method in methods:
        target = gguf_dir / method
        target.parent.mkdir(parents=True, exist_ok=True)
        model.save_pretrained_gguf(str(target), tokenizer, quantization_method=method)
        completed.append(method)
    return completed


def export_only(
    *,
    model_id: str,
    adapter_dir: Path,
    export_dir: Path,
    methods: list[str],
    max_seq_length: int,
    dtype: torch.dtype | None,
    load_in_4bit: bool,
    load_in_8bit: bool,
    local_files_only: bool,
    device_map: str,
    gpu_memory_utilization: float,
    export_merged: bool = False,
    merged_output_dir: Path | None = None,
    loader: str = "language",
    loader_kwargs: str = "{}",
) -> list[str]:
    # The same family overrides as the training load: a loader that refuses one of the trainer's default arguments
    # refuses it here too, and a merge that loaded differently from the training would not be that model's merge.
    model, loaded = fast_loader(loader).from_pretrained(**merged_kwargs(
        dict(
            attn_implementation="sdpa",
            model_name=str(adapter_dir),
            max_seq_length=max_seq_length,
            dtype=dtype,
            load_in_4bit=load_in_4bit,
            load_in_8bit=load_in_8bit,
            local_files_only=local_files_only,
            device_map=device_map,
            gpu_memory_utilization=gpu_memory_utilization,
        ),
        loader_kwargs, "--loader-kwargs"))
    print(f"adapter loaded for export: {memory_report()}", flush=True)
    tokenizer = loaded.tokenizer if loader == "fast_model" else loaded
    if tokenizer.pad_token is None:
        tokenizer.pad_token = tokenizer.eos_token
    tokenizer.padding_side = "right"
    export_dir.mkdir(parents=True, exist_ok=True)
    if export_merged:
        merged_dir = merged_output_dir if merged_output_dir is not None else (export_dir / "merged_16bit")
        export_merged_16bit(model, loaded, merged_dir)
        if loader == "fast_model":
            restore_base_files(Path(model_id), merged_dir)
    return export_gguf_variants(model, tokenizer, export_dir, methods)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--model-id", default="unsloth/Qwen3-Coder-30B-A3B-Instruct")
    parser.add_argument("--instruction-jsonl", type=Path, required=True)
    parser.add_argument("--repair-jsonl", type=Path, required=True)
    parser.add_argument("--corpus-json", type=Path)
    parser.add_argument("--reference-json", type=Path)
    parser.add_argument("--output-dir", type=Path, required=True)
    parser.add_argument("--adapter-dir", type=Path)
    parser.add_argument("--seed", type=int, default=3407)
    parser.add_argument("--eval-cases", type=int, default=12)
    # v7 defaults: short + gentle. 8 epochs at 2e-4 over ~130 tiny records (v6)
    # over-specialized the model and eroded base instruction-following.
    parser.add_argument("--epochs", type=float, default=3.0)
    parser.add_argument("--batch-size", type=int, default=1)
    parser.add_argument("--grad-accum", type=int, default=8)
    parser.add_argument("--learning-rate", type=float, default=1e-4)
    parser.add_argument("--weight-decay", type=float, default=0.0)
    parser.add_argument("--warmup-ratio", type=float, default=0.03)
    parser.add_argument("--logging-steps", type=int, default=1)
    parser.add_argument("--eval-steps", type=int, default=5)
    parser.add_argument("--save-steps", type=int, default=5)
    parser.add_argument("--early-stopping-patience", type=int, default=2)
    parser.add_argument("--early-stopping-threshold", type=float, default=0.0,
                        help="minimum eval_loss improvement to reset patience. 0.0 (default, legacy) means any uptick counts, which fires on noise for small eval sets.")
    parser.add_argument("--divergence-stop-ratio", type=float, default=None,
                        help="stop without an export when an eval loss exceeds this many times the best so far, or is "
                             "NaN or inf; exit 6 (off unless given; see DivergenceStop)")
    parser.add_argument("--divergence-stop-min-evals", type=int, default=2,
                        help="the first eval the ratio applies at, counting from 1 (default 2: the first sets the best)")
    parser.add_argument("--load-best-model-at-end", action="store_true", default=True)
    parser.add_argument("--keep-checkpoint-steps", default="",
                        help="comma-separated steps whose adapters are kept in OUTPUT/keep/ (no optimizer state)")
    parser.add_argument("--no-load-best-model-at-end", dest="load_best_model_at_end", action="store_false", help="export the final-step checkpoint instead of the best-eval-loss one")
    parser.add_argument("--margin-tokens", type=int, default=64)
    parser.add_argument("--round-multiple", type=int, default=128)
    parser.add_argument("--min-seq-length", type=int, default=1024)
    parser.add_argument("--max-seq-length-cap", type=int, default=32768)
    parser.add_argument("--max-seq-length", type=int, default=0, help="override auto-sized max_seq_length when > 0")
    parser.add_argument("--dtype", default="auto", choices=["auto", "bfloat16", "float16"])
    parser.add_argument("--load-in-4bit", action="store_true", default=True)
    parser.add_argument("--no-load-in-4bit", dest="load_in_4bit", action="store_false")
    parser.add_argument("--load-in-8bit", action="store_true", default=False,
                         help="bitsandbytes 8-bit quantization; mutually exclusive with "
                              "--load-in-4bit (pass --no-load-in-4bit alongside this)")
    parser.add_argument("--local-files-only", action="store_true", default=True)
    parser.add_argument("--allow-network-download", dest="local_files_only", action="store_false")
    parser.add_argument("--device-map", default="cuda:0")
    parser.add_argument("--gpu-memory-utilization", type=float, default=0.92)
    parser.add_argument("--lora-r", type=int, default=16)
    parser.add_argument("--lora-alpha", type=int, default=32)
    parser.add_argument("--lora-dropout", type=float, default=0.0)
    parser.add_argument("--random-state", type=int, default=3407)
    parser.add_argument("--target-modules", default="",
                        help="comma-separated LoRA target module names; empty uses the default set. "
                             "For hybrid-attention archs (qwen3_5) add the linear_attn projections.")
    parser.add_argument("--layers-to-transform", default="",
                        help="comma-separated decoder layer indices to put LoRA on (PEFT layers_to_transform); "
                             "empty means every layer. The run stops unless LoRA lands on exactly these layers.")
    parser.add_argument("--max-steps", type=int, default=-1,
                        help="cap optimizer steps, overriding epochs when > 0 (smoke tests)")
    parser.add_argument("--gradient-checkpointing", default="unsloth",
                        choices=["unsloth", "true", "false"],
                        help="gradient checkpointing mode; 'false' disables it (needs more VRAM, "
                             "but avoids Unsloth's offload-recompute path)")
    parser.add_argument(
        "--export-gguf",
        default="",
        help="comma-separated GGUF methods to export after training; empty disables (v7 targets NVFP4, not GGUF)",
    )
    # v7: instruction-only supervision. Raw corpus and the reference guide are NOT
    # language-modeled as bare completions by default -- doing so taught the model to
    # echo Aether/guide text and is what drove no-guide accuracy to 0. Each corpus
    # program already appears as the assistant response inside the instruction JSONL.
    parser.add_argument("--include-raw-corpus", action="store_true", default=False,
                        help="also train on bare corpus source as plain completions (off by default)")
    parser.add_argument("--include-reference", action="store_true", default=False,
                        help="also train on reference-guide chunks as plain completions (off by default)")
    parser.add_argument("--train-on-responses-only", dest="train_on_responses_only",
                        action="store_true", default=True,
                        help="mask the prompt; compute loss on assistant Aether only (default)")
    parser.add_argument("--no-train-on-responses-only", dest="train_on_responses_only",
                        action="store_false")
    parser.add_argument("--instruction-part", default="<|im_start|>user\n",
                        help="prompt-turn marker for response masking (default: ChatML/Qwen; "
                             "Granite uses '<|start_of_role|>user<|end_of_role|>'). Supports \\n escapes.")
    parser.add_argument("--response-part", default="<|im_start|>assistant\n",
                        help="assistant-turn marker for response masking (default: ChatML/Qwen). Supports \\n escapes.")
    parser.add_argument("--chat-template-kwargs", default="{}",
                        help='JSON object passed to apply_chat_template when rendering training text, '
                             'e.g. \'{"enable_thinking": false}\' for the Qwen3.5+ family; use the same '
                             'kwargs the served requests send.')
    parser.add_argument("--loader", default="language", choices=["language", "fast_model"],
                        help="Unsloth entry point; fast_model is for multimodal architectures such as Gemma 4")
    parser.add_argument("--loader-kwargs", default="{}",
                        help="JSON object merged over this script's from_pretrained arguments; a null value drops "
                             "the argument (a family whose loader does not take attn_implementation or device_map)")
    parser.add_argument("--peft-kwargs", default="{}",
                        help="JSON object merged over this script's get_peft_model arguments; a null value drops the "
                             "argument (a family that picks modules with Unsloth's finetune_* switches, not names)")
    parser.add_argument("--min-available-gb", type=float, default=0.0,
                        help="end the run (exit 7) when the host's MemAvailable falls under this many GiB; for boxes "
                             "whose CPU and GPU share memory. 0: only record the low-water mark")
    parser.add_argument("--memory-relief-gb", type=float, default=None,
                        help="under this many GiB of MemAvailable, hand the device memory PyTorch holds unused back "
                             "to the host (also done before each eval and save). Default: 6 over --min-available-gb; "
                             "0: off. Nothing without --min-available-gb")
    parser.add_argument("--memory-log-seconds", type=float, default=0.0,
                        help="print where the memory is every this many seconds, from the load on (0: off)")
    parser.add_argument("--order", default="shuffled", choices=["shuffled", "longest-first"],
                        help="longest-first feeds the longest records first, in order: a fit test's first steps then "
                             "show the peak memory a full run would reach. Not for a real run")
    parser.add_argument("--render-as-served", action="store_true", default=False,
                        help="render each record as the served prompt plus the completion, for templates whose "
                             "generation prompt differs from the start of a finished turn")
    parser.add_argument("--export-merged-16bit", dest="export_merged_16bit",
                        action="store_true", default=True,
                        help="write a merged 16-bit HF checkpoint for vLLM / NVFP4 (default)")
    parser.add_argument("--no-export-merged-16bit", dest="export_merged_16bit",
                        action="store_false")
    parser.add_argument("--merged-output-dir", type=Path, default=None,
                        help="where to write the merged 16-bit checkpoint; defaults to <output-dir>/final/merged_16bit. "
                             "Point at /storage for the 30B (~57 GiB) to avoid filling /.")
    args = parser.parse_args()

    if args.load_in_8bit and args.load_in_4bit:
        raise SystemExit("--load-in-8bit requires --no-load-in-4bit (both quantizations cannot be active)")
    # At 1 or below it would stop on any eval that does not improve: early stopping, not divergence.
    if args.divergence_stop_ratio is not None and not (math.isfinite(args.divergence_stop_ratio)
                                                       and args.divergence_stop_ratio > 1):
        raise SystemExit("--divergence-stop-ratio must be a number above 1")
    if args.divergence_stop_min_evals < 1:
        raise SystemExit("--divergence-stop-min-evals must be 1 or more")

    CHAT_TEMPLATE_KWARGS.update(json.loads(args.chat_template_kwargs))
    global RENDER_AS_SERVED
    RENDER_AS_SERVED = args.render_as_served
    random.seed(args.seed)
    torch.manual_seed(args.seed)

    dtype = None
    if args.dtype == "bfloat16":
        dtype = torch.bfloat16
    elif args.dtype == "float16":
        dtype = torch.float16

    methods = [method.strip() for method in args.export_gguf.split(",") if method.strip()]
    if args.adapter_dir is not None:
        # The export loads the whole model too: the same floor on the host's memory as a training run (exit 7).
        export_guard = MemoryGuard(args.min_available_gb, log_seconds=args.memory_log_seconds,
                                   relief_gb=memory_relief_gb(args.min_available_gb, args.memory_relief_gb))
        export_guard.start()
        exported = export_only(
            model_id=args.model_id,
            adapter_dir=args.adapter_dir,
            export_dir=args.output_dir,
            methods=methods,
            max_seq_length=args.max_seq_length if args.max_seq_length > 0 else args.min_seq_length,
            dtype=dtype,
            load_in_4bit=args.load_in_4bit,
            load_in_8bit=args.load_in_8bit,
            local_files_only=args.local_files_only,
            device_map=args.device_map,
            gpu_memory_utilization=args.gpu_memory_utilization,
            export_merged=args.export_merged_16bit,
            merged_output_dir=args.merged_output_dir,
            loader=args.loader,
            loader_kwargs=args.loader_kwargs,
        )
        if exported:
            (args.output_dir / "gguf_exports.json").write_text(
                json.dumps({"methods": exported}, indent=2),
                encoding="utf-8",
            )
        return 0

    # A run the divergence stop ended is not resumed: its last checkpoints are past the divergence, and starting
    # again would overwrite the record in run_metadata.json. Checked before anything loads.
    earlier = diverged_record(args.output_dir)
    if earlier is not None:
        print(f"DIVERGED earlier: {earlier.get('message', earlier)}. Not resuming: retrain under a new tag, or remove "
              f"{args.output_dir} to start this one over", flush=True)
        return EXIT_DIVERGED

    tokenizer = load_text_tokenizer(args.model_id, args.local_files_only)
    if tokenizer.pad_token is None:
        tokenizer.pad_token = tokenizer.eos_token
    tokenizer.padding_side = "right"

    train_records, eval_records = build_datasets(
        instruction_jsonl=args.instruction_jsonl,
        repair_jsonl=args.repair_jsonl,
        corpus_json=args.corpus_json,
        reference_json=args.reference_json,
        seed=args.seed,
        eval_cases=args.eval_cases,
        tokenizer=tokenizer,
        include_raw_corpus=args.include_raw_corpus,
        include_reference=args.include_reference,
    )

    all_records = train_records + eval_records
    auto_max_seq_length, longest_record = compute_dynamic_max_seq_length(
        all_records,
        tokenizer,
        margin_tokens=args.margin_tokens,
        round_multiple=args.round_multiple,
        min_seq_length=args.min_seq_length,
        max_seq_length_cap=args.max_seq_length_cap,
    )
    max_seq_length = args.max_seq_length if args.max_seq_length > 0 else auto_max_seq_length

    # `docker kill -s USR1 <container>` prints every thread's stack to the log: what a load or a step is doing when it
    # stalls or its memory grows, without stopping it.
    if hasattr(signal, "SIGUSR1"):
        faulthandler.register(signal.SIGUSR1, all_threads=True)
    guard = MemoryGuard(args.min_available_gb, log_seconds=args.memory_log_seconds,
                        relief_gb=memory_relief_gb(args.min_available_gb, args.memory_relief_gb))
    guard.start()
    loader_kwargs = merged_kwargs(
        dict(
            attn_implementation="sdpa",
            model_name=args.model_id,
            max_seq_length=max_seq_length,
            dtype=dtype,
            load_in_4bit=args.load_in_4bit,
            load_in_8bit=args.load_in_8bit,
            local_files_only=args.local_files_only,
            device_map=args.device_map,
            gpu_memory_utilization=args.gpu_memory_utilization,
        ),
        args.loader_kwargs, "--loader-kwargs")
    model, loaded = fast_loader(args.loader).from_pretrained(**loader_kwargs)
    print(f"model loaded: {memory_report()}", flush=True)
    # Training sees only a processor's text tokenizer; the saved model keeps the whole processor, which a server needs.
    unsloth_tokenizer = loaded.tokenizer if args.loader == "fast_model" else loaded
    if unsloth_tokenizer.pad_token is None:
        unsloth_tokenizer.pad_token = unsloth_tokenizer.eos_token
    unsloth_tokenizer.padding_side = "right"

    target_modules = [m.strip() for m in args.target_modules.split(",") if m.strip()] or TARGET_MODULES
    print(f"LoRA target modules ({len(target_modules)}): {target_modules}", flush=True)
    gc_value = {"unsloth": "unsloth", "true": True, "false": False}[args.gradient_checkpointing]
    print(f"use_gradient_checkpointing = {gc_value!r}", flush=True)
    layers_to_transform = [int(i) for i in args.layers_to_transform.split(",") if i.strip()] or None
    # Passed only when asked, so a run without it calls get_peft_model exactly as before.
    layer_kwargs = {"layers_to_transform": layers_to_transform} if layers_to_transform else {}
    if layers_to_transform:
        print(f"LoRA layers ({len(layers_to_transform)}): {layers_to_transform}", flush=True)
    peft_kwargs = merged_kwargs(
        dict(
            r=args.lora_r,
            target_modules=target_modules,
            lora_alpha=args.lora_alpha,
            lora_dropout=args.lora_dropout,
            bias="none",
            use_gradient_checkpointing=gc_value,
            random_state=args.random_state,
            use_rslora=False,
            loftq_config=None,
            **layer_kwargs,
        ),
        args.peft_kwargs, "--peft-kwargs")
    if "target_modules" not in peft_kwargs:
        target_modules = []
        print("LoRA modules: chosen by the loader's own switches (--peft-kwargs), not by name", flush=True)
    model = fast_loader(args.loader).get_peft_model(model, **peft_kwargs)
    print(f"adapters attached: {memory_report()}", flush=True)
    lora_coverage = describe_lora_coverage(model)
    print(f"LoRA coverage: {json.dumps(lora_coverage)}", flush=True)
    if layers_to_transform:
        check_lora_layers(model, layers_to_transform)

    if args.order == "longest-first":
        lengths = {id(r): len(tokenizer(r["text"], add_special_tokens=False)["input_ids"]) for r in train_records}
        train_records.sort(key=lambda r: lengths[id(r)], reverse=True)
        print(f"order: longest-first; the first records hold {[lengths[id(r)] for r in train_records[:24]]} tokens",
              flush=True)
    train_dataset = Dataset.from_list(train_records)
    eval_dataset = Dataset.from_list(eval_records)
    # Newer TRL (transformers 5.x) treats a `messages` column as a conversational
    # dataset and re-templates it, which conflicts with our pre-rendered `text`
    # (RuntimeError: Could not infer dtype of dict). Keep only `text` so SFTTrainer
    # tokenizes the strings we already built via materialize_chat_text.
    train_dataset = train_dataset.remove_columns([c for c in train_dataset.column_names if c != "text"])
    eval_dataset = eval_dataset.remove_columns([c for c in eval_dataset.column_names if c != "text"])

    args.output_dir.mkdir(parents=True, exist_ok=True)

    trainer = SFTTrainer(
        model=model,
        tokenizer=unsloth_tokenizer,
        train_dataset=train_dataset,
        eval_dataset=eval_dataset,
        dataset_text_field="text",
        max_seq_length=max_seq_length,
        args=SFTConfig(
            output_dir=str(args.output_dir),
            num_train_epochs=args.epochs,
            max_steps=args.max_steps,
            per_device_train_batch_size=args.batch_size,
            per_device_eval_batch_size=1,
            gradient_accumulation_steps=args.grad_accum,
            learning_rate=args.learning_rate,
            weight_decay=args.weight_decay,
            warmup_ratio=args.warmup_ratio,
            logging_steps=args.logging_steps,
            eval_steps=args.eval_steps,
            save_steps=args.save_steps,
            eval_strategy="steps",
            save_strategy="steps",
            save_total_limit=2,
            load_best_model_at_end=args.load_best_model_at_end,
            metric_for_best_model="eval_loss",
            greater_is_better=False,
            bf16=True,
            optim="adamw_8bit",
            lr_scheduler_type="linear",
            seed=args.seed,
            report_to="none",
            packing=False,
        ),
    )

    if args.train_on_responses_only:
        # Compute loss on the assistant Aether only, not on the system/user prompt.
        # Qwen3-Coder uses the ChatML turn markers below. The trainer previously
        # computed loss over the whole sequence (prompt included).
        try:
            from unsloth.chat_templates import train_on_responses_only
        except Exception as exc:  # pragma: no cover - depends on remote image
            raise SystemExit(
                f"train_on_responses_only unavailable ({exc}); "
                "rerun with --no-train-on-responses-only to disable prompt masking"
            )
        trainer = train_on_responses_only(
            trainer,
            instruction_part=args.instruction_part.encode().decode("unicode_escape"),
            response_part=args.response_part.encode().decode("unicode_escape"),
        )
        # A wrong marker pair masks every label and the run trains on nothing
        # (twice so far: "Per-model response-masking markers" in the findings).
        # Fail before the first step rather than after hours of zero loss.
        masked = fully_masked_rows(trainer.train_dataset)
        if masked is not None:
            total = len(trainer.train_dataset)
            print(f"response masking: {masked} of {total} training rows have no unmasked label", flush=True)
            if total and masked > total // 10:
                raise SystemExit(
                    f"response masking left {masked} of {total} rows with no trainable token: "
                    f"--instruction-part {args.instruction_part!r} / --response-part {args.response_part!r} "
                    "do not match this model's chat template"
                )

    if args.render_as_served:
        check_served_prefix(trainer, unsloth_tokenizer, train_records[0])
    if args.order == "longest-first":
        from torch.utils.data import SequentialSampler
        trainer._get_train_sampler = lambda *a, **k: SequentialSampler(trainer.train_dataset)
    step_lengths: list = []
    trainer.add_callback(StepProbe(guard, step_lengths if note_lengths(trainer.model, step_lengths) else None))

    # Patience 0 turns early stopping off: the run trains its whole schedule (an over-training study).
    if args.early_stopping_patience > 0:
        trainer.add_callback(
            EarlyStoppingCallback(
                early_stopping_patience=args.early_stopping_patience,
                early_stopping_threshold=args.early_stopping_threshold,
            )
        )
    else:
        print("early stopping: off (patience 0)", flush=True)
    keep_steps = {int(x) for x in args.keep_checkpoint_steps.split(",") if x.strip()}
    if keep_steps:
        trainer.add_callback(KeepCheckpoints(args.output_dir, keep_steps))
        print(f"keeping the adapters of steps {sorted(keep_steps)} in {args.output_dir / 'keep'}", flush=True)
    divergence = None
    if args.divergence_stop_ratio is not None:
        divergence = DivergenceStop(args.divergence_stop_ratio, args.divergence_stop_min_evals)
        trainer.add_callback(divergence)
        print(f"divergence stop: an eval loss above {args.divergence_stop_ratio:g} x the best so far, from eval "
              f"{args.divergence_stop_min_evals} on, or a NaN or inf one, ends the run without an export", flush=True)
    else:
        print("divergence stop: off", flush=True)

    metadata = {
        "model_id": args.model_id,
        "instruction_jsonl": str(args.instruction_jsonl),
        "repair_jsonl": str(args.repair_jsonl),
        "corpus_json": str(args.corpus_json) if args.corpus_json else None,
        "reference_json": str(args.reference_json) if args.reference_json else None,
        "train_records": len(train_records),
        "eval_records": len(eval_records),
        "eval_case_ids": [record["id"] for record in eval_records],
        "longest_tokenized_record": longest_record,
        "max_seq_length": max_seq_length,
        "auto_max_seq_length": auto_max_seq_length,
        "epochs": args.epochs,
        "batch_size": args.batch_size,
        "grad_accum": args.grad_accum,
        "learning_rate": args.learning_rate,
        "load_in_4bit": args.load_in_4bit,
        "load_in_8bit": args.load_in_8bit,
        "lora_target_modules": target_modules,
        "lora_layers_to_transform": layers_to_transform,
        "lora_coverage": lora_coverage,
        "local_files_only": args.local_files_only,
        "dtype": args.dtype,
        "device_map": args.device_map,
        "gpu_memory_utilization": args.gpu_memory_utilization,
        "target_modules": target_modules,
        "lora_r": args.lora_r,
        "lora_alpha": args.lora_alpha,
        "lora_dropout": args.lora_dropout,
        "learning_rate": args.learning_rate,
        "train_on_responses_only": args.train_on_responses_only,
        "include_raw_corpus": args.include_raw_corpus,
        "include_reference": args.include_reference,
        "eval_holdout_source": "supervised" if load_supervised_records(args.instruction_jsonl) or load_supervised_records(args.repair_jsonl) else "raw_corpus",
        "seed": args.seed,
        "random_state": args.random_state,
        "early_stopping_patience": args.early_stopping_patience,
        "keep_checkpoint_steps": sorted(keep_steps),
        "early_stopping_threshold": args.early_stopping_threshold,
        "load_best_model_at_end": args.load_best_model_at_end,
        # None: off. When the stop ends the run, "diverged" (DivergenceStop.check's record) is added below.
        "divergence_stop_ratio": args.divergence_stop_ratio,
        "divergence_stop_min_evals": args.divergence_stop_min_evals if divergence is not None else None,
        "chat_template_kwargs": CHAT_TEMPLATE_KWARGS,
        "loader": args.loader,
        "loader_kwargs": json.loads(args.loader_kwargs),
        "peft_kwargs": json.loads(args.peft_kwargs),
        "order": args.order,
        "min_available_gb": args.min_available_gb,
        "memory_relief_gb": guard.relief_gb,
        "render_as_served": args.render_as_served,
        "first_train_text_head": train_records[0]["text"][:400] if train_records else None,
        "instruction_part": args.instruction_part,
        "response_part": args.response_part,
        "dataset_sha256": {
            "instruction_jsonl": file_sha256(args.instruction_jsonl),
            "repair_jsonl": file_sha256(args.repair_jsonl),
            "corpus_json": file_sha256(args.corpus_json),
            "reference_json": file_sha256(args.reference_json),
        },
        "libraries": library_versions(),
        "export_merged_16bit": args.export_merged_16bit,
        "merged_output_dir": str(args.merged_output_dir) if args.merged_output_dir is not None else str(args.output_dir / "final" / "merged_16bit"),
    }
    (args.output_dir / "run_metadata.json").write_text(json.dumps(metadata, indent=2), encoding="utf-8")

    resume_from_checkpoint = find_resumable_checkpoint(args.output_dir)
    if resume_from_checkpoint is not None:
        print(f"Resuming training from checkpoint: {resume_from_checkpoint}", flush=True)
    trainer.train(resume_from_checkpoint=resume_from_checkpoint)
    if divergence is not None and divergence.stopped is not None:
        # No final adapter and no export: a diverged model must not reach scoring, and with load_best_model_at_end
        # the best checkpoint's export would read as a finished run. The checkpoints stay for whoever looks.
        metadata["diverged"] = divergence.stopped
        (args.output_dir / "run_metadata.json").write_text(json.dumps(metadata, indent=2), encoding="utf-8")
        print(f"DIVERGED: {divergence.stopped['message']}. No final adapter or merged export was written; "
              f"the stop is recorded under \"diverged\" in {args.output_dir / 'run_metadata.json'}", flush=True)
        return EXIT_DIVERGED
    cuda = cuda_memory_gib()
    metadata["memory"] = {
        "cuda_peak_allocated_gib": None if cuda is None else round(cuda["peak_allocated"], 2),
        "cuda_peak_reserved_gib": None if cuda is None else round(cuda["peak_reserved"], 2),
        "host_available_low_gib": None if guard.low_water_gb is None else round(guard.low_water_gb, 2),
        # the times unused device memory was handed back to the host (release_cuda_cache), and how much in all
        "cuda_cache_releases": guard.releases,
        "cuda_cache_released_gib": round(guard.released_gb, 2),
    }
    (args.output_dir / "run_metadata.json").write_text(json.dumps(metadata, indent=2), encoding="utf-8")
    print(f"memory: {json.dumps(metadata['memory'])}", flush=True)
    final_dir = args.output_dir / "final"
    trainer.save_model(str(final_dir))
    loaded.save_pretrained(str(final_dir))

    if args.export_merged_16bit:
        merged_dir = args.merged_output_dir if args.merged_output_dir is not None else (final_dir / "merged_16bit")
        export_merged_16bit(model, loaded, merged_dir)
        if args.loader == "fast_model":
            restore_base_files(Path(args.model_id), merged_dir)
        (args.output_dir / "merged_export.json").write_text(
            json.dumps({"merged_16bit": str(merged_dir)}, indent=2),
            encoding="utf-8",
        )

    exported = export_gguf_variants(model, unsloth_tokenizer, final_dir, methods)
    if exported:
        (args.output_dir / "gguf_exports.json").write_text(
            json.dumps({"methods": exported}, indent=2),
            encoding="utf-8",
        )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
