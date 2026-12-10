#!/usr/bin/env python3
"""One resumable driver for an Aether fine-tuning run: dataset -> train -> smoke -> score.

    python3 tools/aether_train_run.py RUN.json plan       # print everything, change nothing
    python3 tools/aether_train_run.py RUN.json dataset    # build + gate the dataset here
    python3 tools/aether_train_run.py RUN.json push       # copy dataset, trainer, harness, scripts to the host
    python3 tools/aether_train_run.py RUN.json train      # launch the training container (detached)
    python3 tools/aether_train_run.py RUN.json merge      # a merge_from twin: merge another run's kept adapter (detached tmux)
    python3 tools/aether_train_run.py RUN.json twins      # write a scoring-only twin config per kept checkpoint
    python3 tools/aether_train_run.py RUN.json progress   # pass rate by step: the twins' and the run's fetched scores
    python3 tools/aether_train_run.py RUN.json score      # serve + smoke + score each variant (detached tmux)
    python3 tools/aether_train_run.py RUN.json status     # where the run is, from the host's own files
    python3 tools/aether_train_run.py RUN.json fetch      # copy the run's records (not weights) back here
    python3 tools/aether_train_run.py RUN.json release    # stop this run's containers and tmux session

A run is one JSON file under training/config/runs/. It names
a model family from training/families.json (chat markers, LoRA targets, image,
thinking switch, tokenizer fix, serving settings), the base model path on the
host, the host, the dataset, the LoRA recipe and the scoring plan. Nothing about a
family is hard-coded here, so a new family is a registry entry, not a new script.

Every stage is idempotent and decides what is left from files: the dataset
manifest here, the merged export and the per-suite `.done` markers on the host.
Long work never runs in this process: training is a detached container and
scoring a detached tmux session on the host, so this laptop can sleep and any
stage can be re-run to continue. `status` answers from the host's files.

Guards, each from an earlier failed round:
- a stage that needs the GPU refuses to start while another of this run's
  containers is up, or while the host has less memory available than the run's
  `min_available_gb` (a shared box: ComfyUI, a MiMo trial);
- a kept checkpoint is merged by `merge.sh`, generated and pushed with the twin's own copy of the trainer, so
  no hand-copied script on the host can go stale (a stale one cost three hours on 2026-10-23);
- the trainer fails before step 1 when the chat markers mask every label;
- with train.divergence_stop_ratio (off unless set), an eval loss above that many times the best so far, or a NaN
  or inf one, ends training with no export and exit 6, recorded in train/run_metadata.json; status reports it,
  train refuses to resume it and the score waiter gives up on it (gemma4-12b-c1 diverged at step 54, trained on
  to the end and exported the diverged model, 2026-11-25);
- the base model and the image are checked on the host before launch;
- a smoke pass (three easy tasks, no guide) runs before every scored variant and
  stops the variant on empty output or a reasoning trace in the content;
- the grader binary is pinned by version and sha256, recorded per run, and probed on the host by push and
  check, so a missing or wrong grader stops a run before training, not after it (2026-11-25);
- score.sh exits non-zero when a variant failed or was left incomplete, and score_when_ready.sh waits for the
  memory the served model asks for, logging the shortfall, then logs score.sh's exit status; a direct score
  refuses to start without that memory (2026-11-25);
- families with `tokenizer_from_base` are served with the base tokenizer;
- with train.memory_floor_gb the trainer watches the host's available memory itself and exits 7 under the floor:
  on a host whose CPU and GPU share memory, running out freezes the machine instead of raising CUDA OOM. Before
  that, under 6 GiB over the floor and at each eval and save, it hands back the device memory PyTorch holds unused
  (a spike's reservation is otherwise kept for the rest of the run: qwen38-flash-next-v1, 2026-12-08).

A family may also carry `loader_kwargs` and `peft_kwargs`, merged over the trainer's own arguments (null drops
one), and a run an `env` for the training container, `train.max_seq_length`, `train.order` (longest-first, a fit
test), `train.memory_log_seconds` (a line every so often saying where the memory is) and
`export.merged_16bit: false` (the run ends at its final adapter).

A family whose serve block says `"kind": "adapter"` is served in its training form: the base as the trainer loads
it with the run's adapter attached (tools/serve_adapter_openai.py, in the training image), and `base` is the same
without the adapter. It is for a model whose merged form is too large to serve where it trained; such a run sets
export.merged_16bit false, its score stage serves train/final, and a `merge_from` twin serves the source run's kept
adapter as it is, with no merge stage.

Hosts stay out of tracked files: a run names its host by a neutral alias
(`"host": "host-c"`), and the private fleet overlay (tools/fleet_env.py,
~/.config/pscal/fleet.env, never in a repo) maps it to a real name:
AETHER_HOST_<ALIAS>, e.g. AETHER_HOST_C for host-c. The ssh user is
AETHER_TRAIN_SSH_USER there too; neither has a default. Generated scripts use
$HOME and the run's paths only.
"""

from __future__ import annotations

import argparse
import datetime
import gzip
import hashlib
import json
import math
import pathlib
import re
import shlex
import subprocess
import sys

_SCRIPT_DIR = pathlib.Path(__file__).resolve().parent
if str(_SCRIPT_DIR) not in sys.path:
    sys.path.insert(0, str(_SCRIPT_DIR))
import fleet_env  # noqa: E402
from aether_specialization_corpus_policy import SEALED_MANIFESTS  # noqa: E402  (the held-out suites)

REPO_ROOT = _SCRIPT_DIR.parent
TRAINING_DIR = REPO_ROOT / "training" / "config"
FAMILIES_PATH = TRAINING_DIR / "families.json"
DATASETS_DIR = REPO_ROOT / "training" / "datasets"
RUNS_OUT_DIR = REPO_ROOT / "training" / "training_runs"
TRAINER = _SCRIPT_DIR / "unsloth_qwen_coder_30b_sft.py"
ADAPTER_SERVER = _SCRIPT_DIR / "serve_adapter_openai.py"

# What the scoring harness needs on the host, relative to the repo root.
HARNESS_FILES = [
    "tools/aether_doc_bench.py",
    "tools/aether_oracle_check.py",
    "tools/fleet_env.py",
    "bench/",
    "docs/",
    "VERSION",
]
HARNESS_EXCLUDES = ["results/", "harness_out/", "*.bak*", "destinations.*.json", "__pycache__/"]
# What a dataset is built from; a change here (committed or not) is a different dataset.
DATASET_INPUTS = ["training/corpus_candidates", "training/corpus_candidates_manifest.json",
                  "training/seed_instruction_pairs.json", "training/seed_repair_pairs*.json", "training/distilled",
                  "bench/tasks*.json", "tools/aether_specialization_*.py", "tools/recapture_expected.py"]
DATASET_FILES = ["aether_instruction_sft.jsonl", "aether_repair_sft.jsonl", "aether_training_mix.json",
                 "aether_build_report.json"]
# Anything like these in a dataset or a fetched record must not reach the public repo.
PRIVATE = re.compile(r"/Users/|/home/[a-z]+/|\.ts\.net|\b100\.(?:6[4-9]|[7-9]\d|1[01]\d|12[0-7])\.\d+\.\d+\b|"
                     r"\b192\.168\.|sk-[A-Za-z0-9_-]{8,}|Bearer [A-Za-z0-9._-]{12,}")
PRECISION_FLAGS = {"4bit": [], "8bit": ["--load-in-8bit", "--no-load-in-4bit"], "16bit": ["--no-load-in-4bit"]}


# --------------------------------------------------------------------------- config

def load_run(path: pathlib.Path, families_path: pathlib.Path = FAMILIES_PATH) -> dict:
    """The run config with its family resolved and every default filled in."""
    run = json.loads(path.read_text(encoding="utf-8"))
    registry = json.loads(families_path.read_text(encoding="utf-8"))
    for key in ("tag", "family", "base_model", "host", "dataset"):
        if key not in run:
            raise SystemExit(f"{path}: missing required key {key!r}")
    if not re.fullmatch(r"[a-z0-9][a-z0-9.-]*", run["tag"]):
        raise SystemExit(f"{path}: tag {run['tag']!r} must be lower-case letters, digits, '.' and '-'")
    family = registry["families"].get(run["family"])
    if family is None:
        raise SystemExit(f"{path}: unknown family {run['family']!r} (known: {', '.join(registry['families'])})")
    run["family_config"] = family
    run["families_version"] = registry.get("version")
    run.setdefault("precision", "4bit")
    if run["precision"] not in PRECISION_FLAGS:
        raise SystemExit(f"{path}: precision must be one of {', '.join(PRECISION_FLAGS)}")
    run["image"] = run.get("image") or family["image"]
    run["lora"] = {"r": 32, "alpha": 64, "dropout": 0.0} | run.get("lora", {})
    # A run may name its own LoRA targets (an MoE's fused expert weights, `gate_up_proj`, are not in the
    # family's dense list); otherwise the family's list applies.
    targets = run["lora"].get("target_modules")
    if targets is not None and (not isinstance(targets, list) or not targets
                                or not all(isinstance(t, str) and t for t in targets)):
        raise SystemExit(f"{path}: lora.target_modules must be a non-empty list of module names")
    # A run may also restrict LoRA to some decoder layers by index (PEFT's layers_to_transform); otherwise every layer.
    layers = run["lora"].get("layers_to_transform")
    if layers is not None and (not isinstance(layers, list) or not layers
                               or not all(isinstance(i, int) and not isinstance(i, bool) and i >= 0 for i in layers)
                               or layers != sorted(set(layers))):
        raise SystemExit(f"{path}: lora.layers_to_transform must be a non-empty, ascending list of distinct layer indices")
    run["train"] = {"epochs": 3, "learning_rate": 1e-4, "batch_size": 1, "grad_accum": 8, "seed": 3407,
                    "early_stopping_patience": 2, "early_stopping_threshold": 0.0} | run.get("train", {})
    # The divergence stop is off unless the run names a ratio; no default is filled in, so a run without it resolves
    # exactly as before.
    ratio, min_evals = run["train"].get("divergence_stop_ratio"), run["train"].get("divergence_stop_min_evals")
    if ratio is not None and (not isinstance(ratio, (int, float)) or isinstance(ratio, bool)
                              or not math.isfinite(ratio) or ratio <= 1):
        raise SystemExit(f"{path}: train.divergence_stop_ratio must be a number above 1 (2 is the c1-20261118 rule)")
    if min_evals is not None:
        if ratio is None:
            raise SystemExit(f"{path}: train.divergence_stop_min_evals does nothing without "
                             "train.divergence_stop_ratio")
        if not isinstance(min_evals, int) or isinstance(min_evals, bool) or min_evals < 1:
            raise SystemExit(f"{path}: train.divergence_stop_min_evals must be a whole number of evals, 1 or more")
    run["dataset"] = {"repair_manifest": "training/seed_repair_pairs.json"} | run["dataset"]
    if "id" not in run["dataset"]:
        raise SystemExit(f"{path}: dataset.id is required")
    # A dataset may name its instruction-pair files (repo-relative) instead of the builder's default, the seed
    # pairs plus every approved batch in training/distilled/: a control arm swaps one batch for another this way.
    manifests = run["dataset"].get("instruction_manifests")
    if manifests is not None:
        if not isinstance(manifests, list) or not manifests or not all(isinstance(m, str) and m for m in manifests):
            raise SystemExit(f"{path}: dataset.instruction_manifests must be a non-empty list of repo-relative paths")
        if len(set(manifests)) != len(manifests):
            raise SystemExit(f"{path}: dataset.instruction_manifests names a file twice")
    score = {"variants": ["base", "tuned"], "docs": "none", "repeats": 1, "repair_attempts": 2,
             "temperature": 0, "max_output_tokens": 8192, "seed_base": 42, "port": 8019,
             "request_timeout_seconds": 900, "smoke_tasks": 3,
             "grader": "$HOME/aether-current/build/aether",
             # score_when_ready.sh gives up after this long short of the serve's memory share.
             "memory_wait_hours": 24,
             "suites": {"v2_pos": "bench/tasks_v2_pos.json",
                        "hard_v2": "bench/tasks_hard_v2.json",
                        "hard_nontoon": "bench/tasks_hard_nontoon.json",
                        "cs": "bench/tasks_cs.json"}}
    run["score"] = score | run.get("score", {})
    for variant in run["score"]["variants"]:
        if variant.split(":")[0] not in ("base", "tuned"):
            raise SystemExit(f"{path}: score variant {variant!r} is not base[:docs] or tuned[:docs]")
    hours = run["score"]["memory_wait_hours"]
    if not isinstance(hours, (int, float)) or isinstance(hours, bool) or hours <= 0:
        raise SystemExit(f"{path}: score.memory_wait_hours must be a positive number of hours")
    run.setdefault("min_available_gb", 60)
    # A run may end at its final adapter (train/final) with no merged 16-bit export: a model whose merged form is
    # hundreds of GB. Its score stage refuses, unless the family serves adapters (serve.kind "adapter").
    run["export"] = {"merged_16bit": True} | run.get("export", {})
    if not isinstance(run["export"]["merged_16bit"], bool):
        raise SystemExit(f"{path}: export.merged_16bit must be true or false")
    serve = family.get("serve") or {}
    if serve.get("kind", "vllm") not in ("vllm", "adapter"):
        raise SystemExit(f"{families_path}: family {run['family']!r}: serve.kind must be \"vllm\" or \"adapter\"")
    if serve.get("kind") == "adapter":
        for key in ("max_model_len", "max_batch"):
            if not isinstance(serve.get(key), int) or isinstance(serve.get(key), bool) or serve[key] <= 0:
                raise SystemExit(f"{families_path}: family {run['family']!r}: an adapter serve needs serve.{key}, "
                                 "a positive whole number")
        if run["export"]["merged_16bit"]:
            raise SystemExit(f"{path}: family {run['family']!r} is served as base plus adapter; set "
                             "export.merged_16bit false")
        if run["precision"] == "8bit":
            raise SystemExit(f"{path}: an adapter serve loads at 4 or 16 bits, not 8")
    elif not run["export"]["merged_16bit"] and run.get("merge_from"):
        raise SystemExit(f"{path}: a merge_from twin is its merged export; export.merged_16bit cannot be false")
    # Environment of the training container (a library switch a family needs on these hosts), names and text only.
    env = run.setdefault("env", {})
    if not isinstance(env, dict) or not all(re.fullmatch(r"[A-Z][A-Z0-9_]*", str(k)) and isinstance(v, str)
                                            for k, v in env.items()):
        raise SystemExit(f"{path}: env must map upper-case variable names to strings")
    # On a host whose CPU and GPU share memory the device reports as free only what the page cache has not taken,
    # and a loader that plans by that figure refuses a model the host has room for (the fit test's first launch,
    # 2026-12-08: 4 GB "free" of 112 GB available, after the base weights were copied). train.sh then drops the
    # cache before it launches, as the rig's sweep scripts did.
    if not isinstance(run.setdefault("drop_page_cache", False), bool):
        raise SystemExit(f"{path}: drop_page_cache must be true or false")
    order = run["train"].get("order")
    if order is not None and order not in ("shuffled", "longest-first"):
        raise SystemExit(f"{path}: train.order must be shuffled or longest-first")
    for key in ("memory_floor_gb", "max_seq_length", "memory_log_seconds"):
        value = run["train"].get(key)
        if value is not None and (not isinstance(value, (int, float)) or isinstance(value, bool) or value <= 0):
            raise SystemExit(f"{path}: train.{key} must be a positive number")
    for key in ("loader_kwargs", "peft_kwargs"):
        if not isinstance(family.get(key, {}), dict):
            raise SystemExit(f"{families_path}: family {run['family']!r}: {key} must be an object")
    if not (run["lora"].get("target_modules") or family.get("target_modules")
            or "target_modules" in family.get("peft_kwargs", {})):
        raise SystemExit(f"{families_path}: family {run['family']!r} names no target_modules, and its peft_kwargs "
                         "does not drop them (\"target_modules\": null) for the loader's own module switches")
    run.setdefault("remote_root", "$HOME/aether-train")
    # A scoring-only twin: this run's merged export is another run's kept adapter (train.keep_checkpoint_steps
    # there), merged by the merge stage. It is never trained on its own.
    source = run.get("merge_from")
    if source is not None:
        if (not isinstance(source, dict) or not re.fullmatch(r"[a-z0-9][a-z0-9.-]*", str(source.get("run", "")))
                or not isinstance(source.get("step"), int) or isinstance(source.get("step"), bool)
                or source["step"] <= 0 or source["run"] == run["tag"]):
            raise SystemExit(f"{path}: merge_from must be {{\"run\": \"<another run's tag>\", \"step\": <kept step>}}")
    run.setdefault("weights_root", "/storage/aether-train")
    run["paths"] = {
        "remote": f"{run['remote_root']}/{run['tag']}",
        "bench": f"{run['remote_root']}/{run['tag']}/bench",
        "weights": f"{run['weights_root']}/{run['tag']}",
        "merged": f"{run['weights_root']}/{run['tag']}/merged_16bit",
        # What an adapter serve attaches for `tuned`: this run's last step, or for a twin the source's kept step.
        "adapter": (f"{run['remote_root']}/{source['run']}/train/keep/checkpoint-{source['step']}" if source
                    else f"{run['remote_root']}/{run['tag']}/train/final"),
        "dataset_local": str(DATASETS_DIR / run["dataset"]["id"]),
        "out_local": str(RUNS_OUT_DIR / run["tag"]),
    }
    run["containers"] = {"train": f"aether-train-{run['tag']}", "serve": f"aether-serve-{run['tag']}",
                         "merge": f"aether-train-merge-{run['tag']}"}
    run["tmux"] = f"aether-score-{run['tag']}"
    return run


def host_variable(alias: str) -> str:
    """The fleet-overlay variable that names the machine behind a run's host alias:
    host-c -> AETHER_HOST_C, gpu-2 -> AETHER_HOST_GPU_2."""
    stem = alias[len("host-"):] if alias.startswith("host-") else alias
    return "AETHER_HOST_" + re.sub(r"[^A-Za-z0-9]+", "_", stem).strip("_").upper()


def resolve_host(alias: str) -> str:
    variable = host_variable(alias)
    name = fleet_env.get(variable)
    if not name:
        raise SystemExit(f"run host {alias!r}: set {variable} to the machine's name in the private fleet "
                         f"overlay ({fleet_env.path()}) or the environment")
    return name


def ssh_target(run: dict) -> str:
    user = fleet_env.get("AETHER_TRAIN_SSH_USER")
    if not user:
        raise SystemExit(f"set AETHER_TRAIN_SSH_USER (the ssh user on the run's host) in the private fleet "
                         f"overlay ({fleet_env.path()}) or the environment")
    return f"{user}@{resolve_host(run['host'])}"


# --------------------------------------------------------------------------- scripts

def trainer_argv(run: dict) -> list[str]:
    """The trainer's command line inside the container (workspace = the run dir)."""
    fam, lora, train = run["family_config"], run["lora"], run["train"]
    argv = [
        "python", "/workspace/scripts/unsloth_qwen_coder_30b_sft.py",
        "--model-id", run["base_model"],
        "--instruction-jsonl", "/workspace/data/aether_instruction_sft.jsonl",
        "--repair-jsonl", "/workspace/data/aether_repair_sft.jsonl",
        "--output-dir", "/workspace/train",
        *PRECISION_FLAGS[run["precision"]],
        "--epochs", str(train["epochs"]),
        "--learning-rate", str(train["learning_rate"]),
        "--batch-size", str(train["batch_size"]),
        "--grad-accum", str(train["grad_accum"]),
        "--seed", str(train["seed"]),
        "--random-state", str(train["seed"]),
        "--early-stopping-patience", str(train["early_stopping_patience"]),
        "--early-stopping-threshold", str(train["early_stopping_threshold"]),
        "--lora-r", str(lora["r"]),
        "--lora-alpha", str(lora["alpha"]),
        "--lora-dropout", str(lora["dropout"]),
        "--instruction-part", fam["instruction_part"].replace("\n", "\\n"),
        "--response-part", fam["response_part"].replace("\n", "\\n"),
        "--chat-template-kwargs", json.dumps(fam.get("chat_template_kwargs") or {}),
    ]
    targets = lora.get("target_modules") or fam.get("target_modules")
    if targets:
        argv += ["--target-modules", ",".join(targets)]
    if run["export"]["merged_16bit"]:
        argv += ["--export-merged-16bit", "--merged-output-dir", run["paths"]["merged"]]
    else:
        argv += ["--no-export-merged-16bit"]
    # What a family's loader takes and refuses (Unsloth's FastModel picks LoRA modules with its own switches and
    # does not take every argument the trainer passes by default): a null drops the trainer's argument.
    if fam.get("loader_kwargs"):
        argv += ["--loader-kwargs", json.dumps(fam["loader_kwargs"], sort_keys=True)]
    if fam.get("peft_kwargs"):
        argv += ["--peft-kwargs", json.dumps(fam["peft_kwargs"], sort_keys=True)]
    # The trainer's own floor on the host's available memory while it runs (exit 7); min_available_gb above is
    # the gate before launch.
    if train.get("memory_floor_gb") is not None:
        argv += ["--min-available-gb", str(train["memory_floor_gb"])]
    if train.get("max_seq_length") is not None:
        argv += ["--max-seq-length", str(int(train["max_seq_length"]))]
    if train.get("memory_log_seconds") is not None:
        argv += ["--memory-log-seconds", str(train["memory_log_seconds"])]
    if train.get("order"):
        argv += ["--order", train["order"]]
    if lora.get("layers_to_transform"):
        argv += ["--layers-to-transform", ",".join(str(i) for i in lora["layers_to_transform"])]
    if fam.get("loader"):
        argv += ["--loader", fam["loader"]]
    if fam.get("render_as_served"):
        argv += ["--render-as-served"]
    if train.get("max_steps"):
        argv += ["--max-steps", str(train["max_steps"])]
    # An over-training run (early_stopping_patience 0) exports its last step, not its best eval loss, and may
    # keep chosen steps' adapters (epoch boundaries) to merge and score afterwards.
    if train.get("load_best_model_at_end") is False:
        argv += ["--no-load-best-model-at-end"]
    if train.get("keep_checkpoint_steps"):
        argv += ["--keep-checkpoint-steps", ",".join(str(int(x)) for x in train["keep_checkpoint_steps"])]
    # The held-out split behind early stopping: 12 records (the trainer default) let two noise-sized
    # eval-loss rises stop run qwen38-27b-modern at 0.35 epoch; a run can ask for more, and evaluate less
    # often to keep the overhead flat.
    if train.get("eval_cases"):
        argv += ["--eval-cases", str(train["eval_cases"])]
    if train.get("eval_steps"):
        argv += ["--eval-steps", str(train["eval_steps"]), "--save-steps", str(train["eval_steps"])]
    # Off unless named: an eval loss above ratio x the best so far (or NaN/inf) ends the run with no export, exit 6.
    if train.get("divergence_stop_ratio") is not None:
        argv += ["--divergence-stop-ratio", str(train["divergence_stop_ratio"])]
        if train.get("divergence_stop_min_evals") is not None:
            argv += ["--divergence-stop-min-evals", str(train["divergence_stop_min_evals"])]
    return argv


# Where the trainer leaves the last step's adapter: the result of a run with export.merged_16bit false.
FINAL_ADAPTER = "train/final/adapter_model.safetensors"


def docker_mounts(run: dict) -> list[str]:
    mounts = ["-v", f"{run['paths']['remote']}:/workspace", "-v", "/storage:/storage"]
    for extra in run.get("extra_mounts", []):
        mounts += ["-v", f"{extra}:{extra}"]
    return mounts


def train_script(run: dict) -> str:
    c = run["containers"]["train"]
    docker = ["docker", "run", "-d", "--name", c, "--gpus", "all", "--ipc=host", "--shm-size=16g",
              "--ulimit", "memlock=-1", "--ulimit", "stack=67108864", *docker_mounts(run),
              "-e", "HF_HOME=/storage/hf", "-e", "HF_HUB_OFFLINE=1",
              *[x for k, v in sorted(run["env"].items()) for x in ("-e", f"{k}={v}")],
              run["image"], *trainer_argv(run)]
    quoted = " ".join(_q(a) for a in docker)
    drop = ('sync; echo 3 | sudo -n tee /proc/sys/vm/drop_caches >/dev/null 2>&1 '
            '|| echo "could not drop the page cache (sudo -n)"\n'
            'echo "device memory before launch: $(free -g | awk \'/^Mem:/{print $4 " GB free, " $7 " GB available"}\')"\n'
            if run["drop_page_cache"] else "")
    done = (f'if [ -f {run["paths"]["merged"]}/config.json ]; then echo "merged export already exists"; exit 0; fi'
            if run["export"]["merged_16bit"] else
            f'if [ -f "$R/{FINAL_ADAPTER}" ]; then echo "final adapter already exists"; exit 0; fi')
    return f"""#!/bin/bash
# Generated by tools/aether_train_run.py for run {run['tag']}; do not edit by hand.
set -u
R={run['paths']['remote']}
mkdir -p "$R/train" "$R/logs" {run['paths']['weights']}
{done}
if [ "$(docker inspect -f '{{{{.State.Running}}}}' {c} 2>/dev/null)" = "true" ]; then echo "already running"; exit 0; fi
docker rm -f {c} >/dev/null 2>&1
docker image inspect {_q(run['image'])} --format '{{{{.Id}}}}' > "$R/logs/image_id.txt" || {{ echo "image missing: {run['image']}"; exit 3; }}
docker run --rm --entrypoint python {_q(run['image'])} -c 'import importlib.metadata as m, json
v={{}}
for p in ["torch","transformers","trl","peft","unsloth","unsloth_zoo","bitsandbytes","accelerate","datasets","flash-linear-attention"]:
    try: v[p]=m.version(p)
    except Exception: pass
print(json.dumps(v))' > "$R/logs/image_libraries.json" 2>/dev/null
echo "launched $(date -u +%Y-%m-%dT%H:%M:%SZ)" >> "$R/logs/train_launches.txt"
{drop}{quoted}
"""


def merge_script(run: dict) -> str:
    """merge.sh for a run with merge_from: the source run's kept adapter into this run's merged export, by the
    trainer's own export path. The trainer is this run's pushed copy, so a stale script on the host cannot be used.
    The container is named aether-train-*, so the one-GPU-job gates of the other stages see it."""
    source, fam, c = run["merge_from"], run["family_config"], run["containers"]["merge"]
    src_dir = f"{run['remote_root']}/{source['run']}"
    adapter = f"train/keep/checkpoint-{source['step']}"
    argv = ["python", "/workspace/scripts/unsloth_qwen_coder_30b_sft.py",
            "--model-id", run["base_model"],
            "--instruction-jsonl", "/workspace/data/aether_instruction_sft.jsonl",
            "--repair-jsonl", "/workspace/data/aether_repair_sft.jsonl",
            "--output-dir", "/workspace/merge",
            *PRECISION_FLAGS[run["precision"]],
            "--adapter-dir", f"/source/{adapter}",
            "--export-merged-16bit", "--merged-output-dir", run["paths"]["merged"]]
    if fam.get("loader"):
        argv += ["--loader", fam["loader"]]
    docker = ["docker", "run", "--name", c, "--gpus", "all", "--ipc=host", "--shm-size=16g",
              "--ulimit", "memlock=-1", "--ulimit", "stack=67108864", *docker_mounts(run),
              "-v", f"{src_dir}:/source:ro", "-e", "HF_HOME=/storage/hf", "-e", "HF_HUB_OFFLINE=1",
              run["image"], *argv]
    quoted = " ".join(_q(a) for a in docker)
    return f"""#!/bin/bash
# Generated by tools/aether_train_run.py for run {run['tag']}; do not edit by hand.
# Merges step {source['step']} of run {source['run']} into this run's 16-bit export.
set -u
R={run['paths']['remote']}
S={src_dir}
mkdir -p "$R/logs" "$R/train" {run['paths']['weights']}
if [ -f {run['paths']['merged']}/config.json ]; then echo "merged export already exists"; exit 0; fi
if [ ! -f "$S/{adapter}/adapter_model.safetensors" ]; then echo "no kept adapter at $S/{adapter}"; exit 2; fi
if ! cmp -s "$R/scripts/unsloth_qwen_coder_30b_sft.py" "$S/scripts/unsloth_qwen_coder_30b_sft.py"; then
  echo "note: this run's trainer differs from the one that trained {source['run']}" >> "$R/logs/merge.log"
fi
OTHERS=$(docker ps --format '{{{{.Names}}}}' | grep -E '^aether-(train|serve)-' | tr '\n' ' ')
if [ -n "$OTHERS" ]; then echo "busy: $OTHERS"; exit 4; fi
docker rm -f {c} >/dev/null 2>&1
echo "merge started $(date -u +%Y-%m-%dT%H:%M:%SZ)" >> "$R/logs/merge.log"
{quoted} >> "$R/logs/merge.log" 2>&1
rc=$?
docker rm -f {c} >/dev/null 2>&1
(cd "$S/{adapter}" && sha256sum adapter_model.safetensors) > "$R/train/merged_from.sha256"
echo "merge exit $rc $(date -u +%Y-%m-%dT%H:%M:%SZ)" >> "$R/logs/merge.log"
if [ $rc -eq 0 ] && [ -f {run['paths']['merged']}/config.json ]; then echo MERGED; else echo "MERGE FAILED rc=$rc; see $R/logs/merge.log"; exit 1; fi
"""


def serves_adapter(run: dict) -> bool:
    """The family is served in its training form (base plus adapter), not from a merged export."""
    return run["family_config"]["serve"].get("kind") == "adapter"


def adapter_serve_command(run: dict, variant: str) -> list[str]:
    """The training image running tools/serve_adapter_openai.py: the base as the trainer loads it, and for `tuned`
    the adapter. The container has the run's own folder at /workspace, so its final adapter is /workspace/train/final
    (the host's path for it does not exist in there: qwen38-flash-next-v1's first serve failed on that, 2026-12-09);
    a twin's source run is mounted read-only where the host has it, and paths.adapter holds as it is."""
    fam, s = run["family_config"], run["family_config"]["serve"]
    tuned = variant.split(":")[0] == "tuned"
    mounts = docker_mounts(run)
    if tuned and run.get("merge_from"):
        source = f"{run['remote_root']}/{run['merge_from']['run']}"
        mounts += ["-v", f"{source}:{source}:ro"]
    argv = ["docker", "run", "-d", "--name", run["containers"]["serve"], "--gpus", "all", "--ipc=host",
            "--shm-size=16g", "--ulimit", "memlock=-1", *mounts, "-p", f"{run['score']['port']}:8000",
            "-e", "HF_HOME=/storage/hf", "-e", "HF_HUB_OFFLINE=1",
            *[x for k, v in sorted(run["env"].items()) for x in ("-e", f"{k}={v}")],
            run["image"], "python", "/workspace/scripts/serve_adapter_openai.py",
            "--model-id", run["base_model"], "--served-model-name", served_name(run, variant), "--port", "8000",
            *[flag for flag in PRECISION_FLAGS[run["precision"]] if flag != "--load-in-8bit"],
            "--loader", "fast_model" if fam.get("loader") == "fast_model" else "language",
            "--loader-kwargs", json.dumps(fam.get("loader_kwargs") or {}, sort_keys=True),
            "--chat-template-kwargs", json.dumps(fam.get("chat_template_kwargs") or {}, sort_keys=True),
            "--max-model-len", str(s["max_model_len"]), "--max-batch", str(s["max_batch"]),
            "--max-new-tokens-cap", str(run["score"]["max_output_tokens"]), "--memory-log-seconds", "300"]
    if run["train"].get("memory_floor_gb") is not None:
        argv += ["--min-available-gb", str(run["train"]["memory_floor_gb"])]
    if tuned:
        argv += ["--adapter", run["paths"]["adapter"] if run.get("merge_from") else "/workspace/train/final"]
    return argv


def serve_command(run: dict, variant: str) -> list[str]:
    if serves_adapter(run):
        return adapter_serve_command(run, variant)
    fam, s = run["family_config"], run["family_config"]["serve"]
    model = run["paths"]["merged"] if variant.split(":")[0] == "tuned" else run["base_model"]
    argv = ["docker", "run", "-d", "--name", run["containers"]["serve"], "--gpus", "all", "--ipc=host",
            "--shm-size=16g", *docker_mounts(run)[2:], "-p", f"{run['score']['port']}:8000", s["image"],
            "--model", model, "--served-model-name", served_name(run, variant),
            "--dtype", s["dtype"], "--max-model-len", str(s["max_model_len"]),
            "--gpu-memory-utilization", str(s["gpu_memory_utilization"]), "--port", "8000", *s["extra_args"]]
    if fam.get("tokenizer_from_base") and model != run["base_model"]:
        argv += ["--tokenizer", run["base_model"]]
    return argv


def served_name(run: dict, variant: str) -> str:
    return f"{run['tag']}-{variant.split(':')[0]}"


def destinations(run: dict, variant: str) -> dict:
    dest = {
        "id": served_name(run, variant),
        "type": "openai_chat_completions",
        "base_url": f"http://localhost:{run['score']['port']}/v1",
        "api_key": "",
        "model": served_name(run, variant),
        "temperature": run["score"]["temperature"],
        "max_output_tokens": run["score"]["max_output_tokens"],
        "request_timeout_seconds": run["score"]["request_timeout_seconds"],
        "request_max_retries": 2,
        "retry_backoff_seconds": 5,
        "cooldown_seconds": 0,
    }
    kwargs = run["family_config"].get("chat_template_kwargs") or {}
    if kwargs:
        dest["extra_body"] = {"chat_template_kwargs": kwargs}
    return {"destinations": [dest]}


def grader_version(run: dict) -> str:
    """The language the grader must report. It may be newer than the compiler that built the dataset (a release
    that lands between training and scoring); score.grader_version says so."""
    return run["score"].get("grader_version") or run["dataset"].get("aether_version", "")


def grader_probe_cmd(run: dict) -> str:
    """Prints grader=ok|missing|not-executable and, when it runs, grader_version=<first --version line, blanks as
    '_'>: one token per fact, as stage_check parses them. score.sh makes the same checks before it serves."""
    g = _q(run["score"]["grader"])
    return (f"if [ ! -e {g} ]; then echo grader=missing; elif [ ! -x {g} ]; then echo grader=not-executable; "
            f"else echo grader=ok; echo \"grader_version=$({g} --version 2>&1 | head -1 | tr -s ' \\t\\r' '___')\"; fi")


def score_script(run: dict) -> str:
    s, p = run["score"], run["paths"]
    variants = " ".join(s["variants"])
    suites = " ".join(f"{name}={path}" for name, path in s["suites"].items())
    serve = {v: " ".join(_q(a) for a in serve_command(run, v)) for v in s["variants"]}
    serve_cases = "\n".join(f"    {_q(v)}) {serve[v]} ;;" for v in s["variants"])
    leak = json.dumps(run["family_config"].get("leak_prefixes", []))
    want_grader = grader_version(run)
    # What the tuned variant is served from, and what to say while it is not there yet.
    if serves_adapter(run):
        tuned_file, tuned_what = f"{p['adapter']}/adapter_model.safetensors", "adapter"
    else:
        tuned_file, tuned_what = f"{p['merged']}/config.json", "merged export"
    # A loader that sizes the model against the device's free memory does not count the page cache as free.
    drop = ('  sync; echo 3 | sudo -n tee /proc/sys/vm/drop_caches >/dev/null 2>&1 '
            '|| echo "could not drop the page cache (sudo -n)"\n' if run["drop_page_cache"] else "")
    batch = run["family_config"]["serve"].get("max_batch", 1) if serves_adapter(run) else 1
    workers = f"export AETHER_BENCH_WORKERS={batch}  # as many requests at once as the serve generates together\n" \
        if batch > 1 else ""
    # score.python_check: the served tuned model also writes Python for every suite, the check the scoring Mac
    # runs, for a model too large to import there beside its other residents. The harness sandboxes
    # model-written Python with sandbox-exec (macOS only) and refuses to run it unsandboxed elsewhere, so on a
    # Linux host this stays off until a Linux sandbox exists (smoke test, 2026-10-22).
    python_pending = python_block = ""
    if s.get("python_check"):
        python_pending = (f'  if [ "$KIND" = tuned ]; then\n'
                          f'    for PAIR in {suites}; do [ -f "$OUT/python__${{PAIR%%=*}}.done" ] || PENDING=1; done\n'
                          f'  fi\n')
        python_block = f"""  if [ "$KIND" = tuned ]; then
    for PAIR in {suites}; do
      SUITE=${{PAIR%%=*}}; TASKS="$B/${{PAIR#*=}}"
      [ -f "$OUT/python__$SUITE.done" ] && continue
      log "--- python $SUITE"
      if python3 -u "$B/tools/aether_doc_bench.py" --destinations-config "$DEST" --tasks "$TASKS" \\
          --python-baseline --skip-aether --allow-broken-oracle \\
          --docs none --repeats {s['repeats']} --repair-attempts {s['repair_attempts']} --seed-base {s['seed_base']} \\
          --aether-bin "$GRADER" --aether-bin-sha256 "$GRADER_SHA" --allow-skew --keep-loaded \\
          --resume --output-json "$OUT/python__$SUITE.json" --text-summary >> "$LOG" 2>&1; then
        touch "$OUT/python__$SUITE.done"
      else
        ALL=0; log "WARN python $SUITE exited nonzero (an unmeasured case?); re-run to resume"
      fi
    done
  fi
"""
    return f"""#!/bin/bash
# Generated by tools/aether_train_run.py for run {run['tag']}; do not edit by hand.
# Serves each variant, smoke-tests it on {s['smoke_tasks']} easy tasks, then scores every
# suite with --resume. Re-run to continue; finished suites have a .done marker.
# Exit status: 0 when every variant is done; 1 when a variant failed (no container, never
# ready, smoke check) or was left incomplete, re-run to resume; 2 when the grader is missing
# or not the run's language. The last log line starts "score pass finished" either way.
set -u
R={p['remote']}
B={p['bench']}
OUT="$R/score"
LOG="$OUT/score.log"
GRADER={s['grader']}
mkdir -p "$OUT"
log() {{ echo "[$(date -u +%Y-%m-%dT%H:%M:%SZ)] $*" | tee -a "$LOG"; }}
cleanup() {{ docker rm -f {run['containers']['serve']} >/dev/null 2>&1; log "served model stopped"; }}
trap cleanup EXIT
FAILED=""  # "variant: why" for each variant this pass failed or left incomplete
failed() {{ FAILED="${{FAILED:+$FAILED; }}$VARIANT: $*"; }}

[ -x "$GRADER" ] || {{ log "ABORT grader missing: $GRADER"; exit 2; }}
GRADER_VERSION=$($GRADER --version 2>&1 | head -1)
GRADER_SHA=$(sha256sum "$GRADER" | cut -d' ' -f1)
log "grader $GRADER_VERSION sha256 $GRADER_SHA"
case "$GRADER_VERSION" in *{want_grader}*) ;; *) log "ABORT grader is not language {want_grader}"; exit 2 ;; esac
echo "$GRADER_SHA" > "$OUT/grader.sha256"

{workers}serve() {{
  docker rm -f {run['containers']['serve']} >/dev/null 2>&1
{drop}  case "$1" in
{serve_cases}
  esac
}}

for VARIANT in {variants}; do
  KIND=${{VARIANT%%:*}}; DOCS={s['docs']}
  case "$VARIANT" in *:*) DOCS=${{VARIANT#*:}} ;; esac
  TAGV=${{VARIANT//:/-}}
  # Done when every suite of the current plan is done (suites may be added later).
  PENDING=0
  for PAIR in {suites}; do [ -f "$OUT/${{TAGV}}__${{PAIR%%=*}}.done" ] || PENDING=1; done
{python_pending}  [ $PENDING -eq 0 ] && {{ log "SKIP $VARIANT (every suite done)"; continue; }}
  if [ "$KIND" = tuned ] && [ ! -f {tuned_file} ]; then log "SKIP $VARIANT: no {tuned_what} yet"; failed "no {tuned_what}"; continue; fi
  NAME={run['tag']}-$KIND
  log "=== $VARIANT: serving $NAME"
  serve "$VARIANT" >> "$LOG" 2>&1 || {{ log "FAIL docker run for $VARIANT"; failed "docker run failed"; continue; }}
  READY=0
  for i in $(seq 1 180); do
    curl -s --max-time 5 http://localhost:{s['port']}/v1/models 2>/dev/null | grep -q "\\"$NAME\\"" && {{ READY=1; break; }}
    [ "$(docker inspect -f '{{{{.State.Running}}}}' {run['containers']['serve']} 2>/dev/null)" = "true" ] || break
    sleep 10
  done
  if [ $READY -ne 1 ]; then
    log "FAIL $VARIANT never became ready"; docker logs --tail 80 {run['containers']['serve']} >> "$LOG" 2>&1
    failed "never became ready"; continue
  fi
  log "READY $VARIANT"
  DEST="$R/destinations.$KIND.json"
  run_suite() {{  # name tasks repeats repairs
    EXTRA=""
    case " {' '.join(s.get('allow_broken_oracle', []))} " in *" $1 "*) EXTRA="--allow-broken-oracle" ;; esac
    python3 -u "$B/tools/aether_doc_bench.py" --destinations-config "$DEST" --tasks "$2" $EXTRA \\
      --docs "$DOCS" --repeats "$3" --repair-attempts "$4" --seed-base {s['seed_base']} \\
      --aether-bin "$GRADER" --aether-bin-sha256 "$GRADER_SHA" --allow-skew --keep-loaded \\
      --resume --output-json "$OUT/${{TAGV}}__$1.json" --text-summary >> "$LOG" 2>&1
  }}
  if [ ! -f "$OUT/${{TAGV}}__smoke.ok" ]; then
    run_suite smoke "$R/smoke_tasks.json" 1 0
    if ! python3 "$R/check_generations.py" "$OUT/${{TAGV}}__smoke.json" '{leak}' >> "$LOG" 2>&1; then
      log "FAIL $VARIANT smoke: empty output or a reasoning trace; not scoring it"; failed "smoke check"; continue
    fi
    touch "$OUT/${{TAGV}}__smoke.ok"
  fi
  ALL=1
  for PAIR in {suites}; do
    SUITE=${{PAIR%%=*}}; TASKS="$B/${{PAIR#*=}}"
    [ -f "$OUT/${{TAGV}}__$SUITE.done" ] && continue
    log "--- $VARIANT $SUITE"
    run_suite "$SUITE" "$TASKS" {s['repeats']} {s['repair_attempts']}
    if python3 "$R/check_generations.py" "$OUT/${{TAGV}}__$SUITE.json" '{leak}' --complete >> "$LOG" 2>&1; then
      touch "$OUT/${{TAGV}}__$SUITE.done"
    else
      ALL=0; log "WARN $VARIANT $SUITE incomplete or suspicious; re-run to resume"
    fi
  done
{python_block}  if [ $ALL -eq 1 ]; then touch "$OUT/$TAGV.done"; log "DONE $VARIANT"; else failed "incomplete"; fi
  docker rm -f {run['containers']['serve']} >/dev/null 2>&1
done
if [ -n "$FAILED" ]; then
  log "score pass finished with failures: $FAILED (re-run to resume)"
  exit 1
fi
log "score pass finished"
"""


CHECK_GENERATIONS = '''#!/usr/bin/env python3
"""Fail on a report whose generations are empty or reasoning traces (written by aether_train_run.py).

    check_generations.py REPORT.json LEAK_PREFIXES_JSON [--complete]

--complete also fails when a case was never measured (infra failure or missing).
Prints the first-attempt and final exact counts either way.
"""
import json, sys

path, prefixes = sys.argv[1], [p.lower() for p in json.loads(sys.argv[2])]
try:
    report = json.load(open(path))
except (OSError, ValueError) as exc:
    print(f"check: cannot read {path}: {exc}")
    sys.exit(1)
variant = report["destinations"][0]["variants"][0]
results, summary = variant["results"], variant["summary"]
def first_source(r):
    attempts = r.get("attempts") or []
    return ((attempts[0].get("source_code") if attempts else None) or r.get("source_code") or "")
empty = sum(1 for r in results if not first_source(r).strip())
leak = sum(1 for r in results if prefixes and first_source(r).lstrip().lower().startswith(tuple(prefixes)))
infra = summary.get("infra_failed", 0)
print(f"check {path.rsplit('/', 1)[-1]}: cases={summary['total_cases']} FA={summary.get('first_attempt_exact')} "
      f"FX={summary.get('final_exact')} empty={empty} leak={leak} infra={infra}")
bad = leak > 0 or (results and empty == len(results))
if "--complete" in sys.argv[3:]:
    bad = bad or infra > 0 or report.get("infra_failed")
sys.exit(1 if bad else 0)
'''


def smoke_tasks(run: dict) -> dict:
    source = json.loads((REPO_ROOT / run["score"]["suites"].get("v2_pos", "bench/tasks_v2_pos.json"))
                        .read_text(encoding="utf-8"))
    return {"version": f"smoke-{source.get('version', '')}",
            "description": f"first {run['score']['smoke_tasks']} tasks of tasks_v2_pos, for the export smoke test",
            "tasks": source["tasks"][: run["score"]["smoke_tasks"]]}


# Prints model=ok only when every shard the weight index names is present and
# non-empty and no download is still in flight; config.json alone (the first
# file a download writes) is model=partial.
MODEL_PROBE = (
    "import glob, json, os, sys\n"
    "p = sys.argv[1]\n"
    "if not os.path.isfile(p + '/config.json'):\n"
    "    print('model=missing'); sys.exit()\n"
    "idx = p + '/model.safetensors.index.json'\n"
    "files = set(json.load(open(idx))['weight_map'].values()) if os.path.isfile(idx) else "
    "{os.path.basename(f) for f in glob.glob(p + '/*.safetensors')}\n"
    "missing = [f for f in files if not os.path.isfile(p + '/' + f) or os.path.getsize(p + '/' + f) == 0]\n"
    "busy = glob.glob(p + '/.cache/huggingface/download/*.incomplete')\n"
    "print('model=ok' if files and not missing and not busy else 'model=partial')\n"
)


def model_probe_cmd(path: str) -> str:
    return f"python3 -c {shlex.quote(MODEL_PROBE)} {_q(path)}"


# The trainer's exit status, and the score waiter's, when train.divergence_stop_ratio ended the run (EXIT_DIVERGED
# in the trainer).
EXIT_DIVERGED = 6

# Prints diverged=<the record, one line of JSON> when the trainer's divergence stop ended the run (the "diverged"
# key of train/run_metadata.json), and nothing otherwise.
DIVERGED_PROBE = (
    "import json, sys\n"
    "try:\n"
    "    record = json.load(open(sys.argv[1])).get('diverged')\n"
    "except (OSError, ValueError, AttributeError):\n"
    "    record = None\n"
    "if isinstance(record, dict):\n"
    "    print('diverged=' + json.dumps(record, separators=(',', ':')))\n"
)


def diverged_probe_cmd(run: dict) -> str:
    return f"python3 -c {shlex.quote(DIVERGED_PROBE)} {_q(run['paths']['remote'] + '/train/run_metadata.json')}"


def diverged_message(record: dict) -> str:
    return (f"DIVERGED: training stopped at step {record.get('step', '?')}: {record.get('message', 'no message')}. "
            "No final adapter or merged export was written, and the checkpoints are past the divergence: retrain "
            "under a new tag (train refuses to resume this one)")


def diverged_in(stdout: str) -> dict | None:
    """The record a diverged_probe_cmd line in stdout carries, if any."""
    for line in stdout.splitlines():
        if line.startswith("diverged="):
            try:
                record = json.loads(line[len("diverged="):])
            except ValueError:
                return {"message": line[len("diverged="):]}
            return record if isinstance(record, dict) else {"message": str(record)}
    return None


def when_ready_script(run: dict) -> str:
    return f"""#!/bin/bash
# Generated by tools/aether_train_run.py for run {run['tag']}; do not edit by hand.
# Waits until the base weights are complete, the host has {run['min_available_gb']} GB available
# and no other aether-train/aether-serve container runs, then starts train.sh once.
set -u
R={run['paths']['remote']}
LOG="$R/logs/when_ready.log"
mkdir -p "$R/logs"
log() {{ echo "[$(date -u +%Y-%m-%dT%H:%M:%SZ)] $*" >> "$LOG"; }}
log "waiting for weights, memory and a free GPU"
while true; do
  MODEL=$({model_probe_cmd(run['base_model'])})
  AVAIL=$(free -g | awk '/^Mem:/{{print $7}}')
  OTHERS=$(docker ps --format '{{{{.Names}}}}' | grep -E '^aether-(train|serve)-' | grep -v '^{run['containers']['train']}$' | tr '\n' ' ')
  if [ "$MODEL" = model=ok ] && [ "$AVAIL" -ge {run['min_available_gb']} ] && [ -z "$OTHERS" ]; then
    log "ready ($MODEL, $AVAIL GB available); starting training"
    bash "$R/train.sh" >> "$LOG" 2>&1
    log "train.sh exit $?"
    exit 0
  fi
  log "not yet: $MODEL, $AVAIL GB available, others: ${{OTHERS:-none}}"
  sleep 300
done
"""


# The device memory a serve competes for, read the same way by score_when_ready.sh and the score stage's gate.
MEMORY_MIB = """# "TOTAL AVAILABLE" in MiB: the GPU's own when nvidia-smi reports them; on unified memory it
# prints [N/A], and the host's available memory (free, as the driver's other gates read it)
# stands in for the device's.
memory_mib() {
  local g
  g=$(nvidia-smi --query-gpu=memory.total,memory.free --format=csv,noheader,nounits 2>/dev/null | head -1 | tr -d ' ')
  case "$g" in [0-9]*,[0-9]*) echo "${g%%,*} ${g#*,}"; return ;; esac
  free -m 2>/dev/null | awk '/^Mem:/{print $2, $7}'
}"""


def serve_share_mib(run: dict, total_mib: int) -> int:
    """What vLLM asks for at engine init: --gpu-memory-utilization of the device, rounded up (as the waiter's awk)."""
    return math.ceil(total_mib * run["family_config"]["serve"]["gpu_memory_utilization"])


def score_when_ready_script(run: dict) -> str:
    """score_when_ready.sh: waits for the export, the training container, the other GPU jobs and the memory the
    served model asks for, then runs score.sh. vLLM takes --gpu-memory-utilization of the device's memory at
    engine init and fails there when less is free; on 2026-11-25 a process outside the rig held about 65 GB, the
    engine failed and scoring went on to nothing, so the waiter checks that share itself and logs the shortfall."""
    hours = run["score"]["memory_wait_hours"]
    train = run["containers"]["train"]
    if serves_adapter(run):
        # No share of the device is asked for at start: the load needs what a training run needs.
        export, what = f"{run['paths']['adapter']}/adapter_model.safetensors", "adapter"
        shown, hint = export, ""
        util = "0"
        need = f"NEED={int(run['min_available_gb']) * 1024}"
        asks = f"the serve needs $((NEED / 1024)) GiB (the run's min_available_gb)"
        memory_note = f"the memory the run's min_available_gb names ({run['min_available_gb']} GB)"
    else:
        export, what = f"{run['paths']['merged']}/config.json", "merged export"
        shown, hint = run["paths"]["merged"], " (or lower serve.gpu_memory_utilization)"
        util = run["family_config"]["serve"]["gpu_memory_utilization"]
        need = 'NEED=$(awk -v t="$TOTAL" -v u="$UTIL" \'BEGIN { n = t * u; printf "%d", (n > int(n)) ? int(n) + 1 : n }\')'
        asks = "the serve asks for $((NEED / 1024)) GiB ($UTIL of $((TOTAL / 1024)) GiB)"
        memory_note = f"the memory the served model asks for ({util} of the device:\n# vLLM's --gpu-memory-utilization)"
    wait_export = ""
    if any(v.split(":")[0] == "tuned" for v in run["score"]["variants"]):
        # Training may not have started yet when this is armed. A run the divergence stop ended has no export to come.
        wait_export = (f'if [ ! -f {export} ]; then\n'
                       f'  log "waiting for the {what} {shown}"\n'
                       f'  until [ -f {export} ]; do\n'
                       f'    DIVERGED=$({diverged_probe_cmd(run)})\n'
                       f'    if [ -n "$DIVERGED" ]; then\n'
                       f'      log "GAVE UP: training stopped diverged and wrote no export (retrain under a new tag): '
                       f'${{DIVERGED#diverged=}}"\n'
                       f'      exit {EXIT_DIVERGED}\n'
                       f'    fi\n'
                       f'    sleep 300\n'
                       f'  done\n'
                       f'fi\n')
    return f"""#!/bin/bash
# Generated by tools/aether_train_run.py for run {run['tag']}; do not edit by hand.
# Waits for this run's training container to exit, for no other aether-train/aether-serve
# container to run, and for {memory_note}, then runs score.sh and exits with its status.
# Exits 5 after {hours} h short of that memory (another process holds it), and {EXIT_DIVERGED} without scoring
# when the trainer's divergence stop ended the run (no export will come). Logs to logs/when_ready.log.
set -u
R={run['paths']['remote']}
LOG="$R/logs/when_ready.log"
mkdir -p "$R/logs"
log() {{ echo "[$(date -u +%Y-%m-%dT%H:%M:%SZ)] $*" >> "$LOG"; }}
UTIL={util}
MAX_WAIT={int(float(hours) * 3600)}
{MEMORY_MIB}
{wait_export}if [ "$(docker inspect -f '{{{{.State.Running}}}}' {train} 2>/dev/null)" = "true" ]; then
  log "waiting for {train} to exit"
  while [ "$(docker inspect -f '{{{{.State.Running}}}}' {train} 2>/dev/null)" = "true" ]; do sleep 300; done
fi
WAITED=0  # seconds spent short of memory alone; waiting for this rig's own jobs does not count
while true; do
  OTHERS=$(docker ps --format '{{{{.Names}}}}' | grep -E '^aether-(train|serve)-' | tr '\\n' ' ')
  if [ -n "$OTHERS" ]; then log "not yet: other GPU jobs running: $OTHERS"; sleep 300; continue; fi
  set -- $(memory_mib)
  TOTAL=${{1:-}}; AVAIL=${{2:-}}
  if ! [[ "$TOTAL" =~ ^[0-9]+$ && "$AVAIL" =~ ^[0-9]+$ ]]; then
    log "cannot read the device's memory (nvidia-smi, free); scoring without the memory wait"; break
  fi
  {need}
  SHARE="{asks}, $((AVAIL / 1024)) GiB available"
  if [ "$AVAIL" -ge "$NEED" ]; then log "memory ok: $SHARE"; break; fi
  if [ "$WAITED" -ge "$MAX_WAIT" ]; then
    log "GAVE UP after $((WAITED / 60)) min short of memory: $SHARE; free it{hint} and re-arm"
    exit 5
  fi
  log "waiting for memory: $SHARE; waited $((WAITED / 60)) of $((MAX_WAIT / 60)) min"
  sleep 300; WAITED=$((WAITED + 300))
done
log "scoring"
bash "$R/score.sh"
RC=$?
if [ $RC -eq 0 ]; then log "score.sh exit 0"; else log "score.sh exit $RC; see $R/score/score.log"; fi
exit $RC
"""


def _q(arg: str) -> str:
    """Quote for bash, but leave $HOME expandable."""
    if arg.startswith("$HOME/") and re.fullmatch(r"[A-Za-z0-9_./$:=-]+", arg):
        return arg
    return shlex.quote(arg)


# --------------------------------------------------------------------------- stages

def sh(argv: list[str], *, check: bool = True, capture: bool = False,
       cwd: pathlib.Path | None = None) -> subprocess.CompletedProcess:
    print("+ " + " ".join(shlex.quote(a) for a in argv), flush=True)
    return subprocess.run(argv, check=check, text=True, capture_output=capture, cwd=cwd)


def remote(run: dict, command: str, *, check: bool = True, capture: bool = True) -> subprocess.CompletedProcess:
    return sh(["ssh", "-o", "ConnectTimeout=15", ssh_target(run), command], check=check, capture=capture)


def sha256(path: pathlib.Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def git_head(path: pathlib.Path) -> str:
    out = subprocess.run(["git", "-C", str(path), "rev-parse", "HEAD"], text=True, capture_output=True)
    return out.stdout.strip()


def stage_plan(run: dict, args) -> int:
    shown = {k: v for k, v in run.items() if k != "family_config"}
    print(json.dumps(shown, indent=2))
    print("\nfamily:", json.dumps(run["family_config"], indent=2))
    print("\ntrain.sh:\n" + train_script(run))
    print("score.sh:\n" + score_script(run))
    return 0


def _instruction_manifest(name: str) -> pathlib.Path:
    """A repo-relative instruction-pair file a dataset names; it must exist."""
    path = REPO_ROOT / name
    if not path.is_file():
        raise SystemExit(f"dataset.instruction_manifests: {name} does not exist")
    return path


def stage_dataset(run: dict, args) -> int:
    out = pathlib.Path(run["paths"]["dataset_local"])
    manifest_path = out / "DATASET_MANIFEST.json"
    aether_bin = pathlib.Path(args.aether_bin)
    if manifest_path.exists() and not args.force:
        manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
        bad = [n for n, h in manifest["files"].items() if not (out / n).exists() or sha256(out / n) != h]
        if bad:
            raise SystemExit(f"{manifest_path}: files changed since the manifest was written: {bad} (use --force to rebuild)")
        print(f"dataset {run['dataset']['id']} already built and intact ({manifest['records']})")
        return 0
    version = subprocess.run([str(aether_bin), "--version"], text=True, capture_output=True).stdout.strip()
    want = run["dataset"].get("aether_version")
    if want and want not in version:
        raise SystemExit(f"{aether_bin} is {version!r}, the run wants language {want}")
    sh([sys.executable, str(_SCRIPT_DIR / "aether_specialization_prepare_assets.py"), "--output-dir", str(out),
        "--aether-bin", str(aether_bin), "--repair-manifest", str(REPO_ROOT / run["dataset"]["repair_manifest"]),
        "--version", run["dataset"].get("version", f"{datetime.date.today().isoformat()}-1"),
        *(["--max-python-pairs", str(run["dataset"]["max_python_pairs"])]
          if run["dataset"].get("max_python_pairs") is not None else []),
        *(["--no-system-message"] if run["dataset"].get("system_message") is False else []),
        *[arg for name in run["dataset"].get("instruction_manifests") or []
          for arg in ("--instruction-manifest", str(_instruction_manifest(name)))]])
    leaks = {}
    for name in DATASET_FILES:
        found = sorted(set(PRIVATE.findall((out / name).read_text(encoding="utf-8"))))
        if found:
            leaks[name] = found[:5]
    if leaks:
        raise SystemExit(f"dataset holds host or credential detail, not publishable: {leaks}")
    mix = json.loads((out / "aether_training_mix.json").read_text(encoding="utf-8"))
    # umbrella_commit/umbrella_dirty: the commit of this checkout and whether the
    # dataset inputs differ from it. The keys keep the names they had while this
    # lived in the PBuild umbrella, so every DATASET_MANIFEST.json reads alike.
    manifest = {
        "dataset_id": run["dataset"]["id"],
        "built_at": datetime.datetime.now(datetime.timezone.utc).isoformat(timespec="seconds"),
        "umbrella_commit": git_head(REPO_ROOT),
        "umbrella_dirty": bool(subprocess.run(["git", "-C", str(REPO_ROOT), "status", "--porcelain", "--", *DATASET_INPUTS],
                                              text=True, capture_output=True).stdout.strip()),
        "aether_version": mix.get("aether_version"),
        "aether_sha256": mix.get("aether_sha256"),
        "repair_manifest": run["dataset"]["repair_manifest"],
        "max_python_pairs": run["dataset"].get("max_python_pairs"),
        "system_message": run["dataset"].get("system_message", True),
        # None: the builder's default (the seed pairs and every file in training/distilled/).
        "instruction_manifests": ({name: sha256(_instruction_manifest(name))
                                   for name in run["dataset"]["instruction_manifests"]}
                                  if run["dataset"].get("instruction_manifests") else None),
        "records": {"instruction": mix.get("instruction_records"), "repair": mix.get("repair_records")},
        "files": {name: sha256(out / name) for name in DATASET_FILES},
    }
    # The raw and reference corpora are rebuilt from tracked sources; only the
    # files the trainer reads (and their reports) are kept with the dataset.
    for name in ("aether_raw_corpus.json", "aether_reference_corpus.json", "aether_recapture_report.json"):
        (out / name).unlink(missing_ok=True)
    manifest_path.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    print(f"dataset {run['dataset']['id']}: {manifest['records']} -> {out}")
    return 0


def write_local_scripts(run: dict) -> pathlib.Path:
    out = pathlib.Path(run["paths"]["out_local"])
    out.mkdir(parents=True, exist_ok=True)
    (out / "train.sh").write_text(train_script(run), encoding="utf-8")
    (out / "score.sh").write_text(score_script(run), encoding="utf-8")
    (out / "train_when_ready.sh").write_text(when_ready_script(run), encoding="utf-8")
    (out / "score_when_ready.sh").write_text(score_when_ready_script(run), encoding="utf-8")
    (out / "check_generations.py").write_text(CHECK_GENERATIONS, encoding="utf-8")
    if run.get("merge_from") and not serves_adapter(run):
        (out / "merge.sh").write_text(merge_script(run), encoding="utf-8")
        (out / "merge.sh").chmod(0o755)
    (out / "smoke_tasks.json").write_text(json.dumps(smoke_tasks(run), indent=2) + "\n", encoding="utf-8")
    kinds = sorted({v.split(":")[0] for v in run["score"]["variants"]})
    for kind in kinds:
        (out / f"destinations.{kind}.json").write_text(json.dumps(destinations(run, kind), indent=2) + "\n",
                                                       encoding="utf-8")
    # Local paths are recorded relative to the repo: this file is committed with the run.
    paths = {k: (str(pathlib.Path(v).relative_to(REPO_ROOT)) if k.endswith("_local") else v)
             for k, v in run["paths"].items()}
    resolved = {k: v for k, v in run.items()} | {"paths": paths, "resolved_at": datetime.datetime.now(
        datetime.timezone.utc).isoformat(timespec="seconds"), "umbrella_commit": git_head(REPO_ROOT)}
    (out / "run.resolved.json").write_text(json.dumps(resolved, indent=2) + "\n", encoding="utf-8")
    for name in ("train.sh", "train_when_ready.sh", "score_when_ready.sh", "score.sh", "check_generations.py"):
        (out / name).chmod(0o755)
    return out


def stage_push(run: dict, args) -> int:
    data = pathlib.Path(run["paths"]["dataset_local"])
    if not (data / "DATASET_MANIFEST.json").exists():
        raise SystemExit(f"no dataset at {data}; run the dataset stage first")
    out = write_local_scripts(run)
    rdir = run["paths"]["remote"]
    remote(run, f"mkdir -p {rdir}/data {rdir}/scripts {rdir}/bench {rdir}/logs {rdir}/score", capture=False)
    target = ssh_target(run)
    rpath = rdir.replace("$HOME/", "")  # rsync paths are relative to the remote home
    sh(["rsync", "-a", f"{data}/", f"{target}:{rpath}/data/"])
    sh(["rsync", "-a", str(TRAINER), *([str(ADAPTER_SERVER)] if serves_adapter(run) else []),
        f"{target}:{rpath}/scripts/"])
    sh(["rsync", "-aR", *[f"--exclude={e}" for e in HARNESS_EXCLUDES], *HARNESS_FILES,
        f"{target}:{rpath}/bench/"], cwd=REPO_ROOT)
    sh(["rsync", "-a", f"{out}/", f"{target}:{rpath}/"])
    return stage_check(run, args)


def stage_check(run: dict, args) -> int:
    """Read-only preconditions on the host: model, images, the grader score.sh uses, memory, nothing of ours
    already running. A missing grader was found only after four runs had trained (2026-11-25), so it is a problem
    here, before any GPU time is spent."""
    p = run["paths"]
    probe = remote(run, " ; ".join([
        model_probe_cmd(run["base_model"]),
        f"docker image inspect {_q(run['image'])} >/dev/null 2>&1 && echo image=ok || echo image=missing",
        f"docker image inspect {_q(serve_image(run))} >/dev/null 2>&1 && echo serve_image=ok || echo serve_image=missing",
        grader_probe_cmd(run),
        "echo avail_gb=$(free -g | awk '/^Mem:/{print $7}')",
        "echo containers=$(docker ps --format '{{.Names}}' | tr '\\n' ,)",
        f"test -f {p['merged']}/config.json && echo merged=yes || echo merged=no",
        f"echo disk_gb=$(df -BG --output=avail {run['weights_root'].rsplit('/', 1)[0] or '/'} | tail -1 | tr -dc 0-9)",
    ]), check=False)
    facts = dict(line.split("=", 1) for line in probe.stdout.split() if "=" in line)
    print(json.dumps(facts, indent=2))
    problems = []
    if facts.get("model") != "ok" and not (facts.get("model") == "partial" and getattr(args, "when_ready", False)):
        problems.append(f"base model {facts.get('model', 'missing')} on {run['host']}: {run['base_model']}")
    if facts.get("image") != "ok":
        problems.append(f"training image missing on {run['host']}: {run['image']}")
    scored_here = run["export"]["merged_16bit"] or serves_adapter(run)
    if scored_here and facts.get("serve_image") != "ok":
        problems.append(f"serving image missing on {run['host']}: {serve_image(run)}")
    grader, want = run["score"]["grader"], grader_version(run)
    if not scored_here:
        pass  # served and scored outside this driver: its score.sh never runs
    elif facts.get("grader") != "ok":
        problems.append(f"grader {facts.get('grader', 'missing')} on {run['host']}: {grader} "
                        f"(score.sh grades with it; install the language {want or 'pinned'} build there)")
    elif want and want not in facts.get("grader_version", ""):
        reported = facts.get("grader_version", "").replace("_", " ").strip() or "nothing"
        problems.append(f"grader on {run['host']} reports {reported!r}, not language {want}: {grader}")
    for line in problems:
        print("PROBLEM:", line)
    return 1 if problems else 0


def serve_image(run: dict) -> str:
    """An adapter serve runs in the training image; a merged export in the family's serving image."""
    return run["image"] if serves_adapter(run) else run["family_config"]["serve"]["image"]


def host_busy(run: dict) -> tuple[int, list[str]]:
    probe = remote(run, "free -g | awk '/^Mem:/{print $7}'; docker ps --format '{{.Names}}'", check=False)
    lines = probe.stdout.split()
    avail = int(lines[0]) if lines and lines[0].isdigit() else -1
    return avail, lines[1:]


def gpu_gate(run: dict, args, own: str) -> None:
    avail, names = host_busy(run)
    others = [n for n in names if n.startswith(("aether-train-", "aether-serve-")) and n != own]
    if others:
        raise SystemExit(f"{run['host']} already runs {others}; one GPU job at a time")
    if avail < run["min_available_gb"] and not args.ignore_memory:
        raise SystemExit(f"{run['host']} has {avail} GB available, the run needs {run['min_available_gb']} "
                         f"(containers up: {names}); free the box or pass --ignore-memory")


def serve_memory_gate(run: dict, args) -> None:
    """Before a direct score: the device must have the share vLLM asks for at engine init. min_available_gb is a
    training figure (30 GB for a 4B run) and passed on 2026-11-25 while the serve's 0.85 of the device did not fit
    beside another process; the engine then failed at init. score --when-ready waits for this share instead."""
    if args.ignore_memory or serves_adapter(run):
        return
    probe = remote(run, MEMORY_MIB + "\nmemory_mib", check=False)
    parts = probe.stdout.split()
    if len(parts) != 2 or not all(p.isdigit() for p in parts):
        print(f"warning: cannot read the device memory on {run['host']} (nvidia-smi, free); not checking the "
              f"serve's share", flush=True)
        return
    total, avail = (int(p) for p in parts)
    need = serve_share_mib(run, total)
    if avail < need:
        util = run["family_config"]["serve"]["gpu_memory_utilization"]
        raise SystemExit(f"{run['host']} has {avail // 1024} GiB of device memory available; the serve asks for "
                         f"{need // 1024} GiB ({util} of {total // 1024} GiB, the family's serve."
                         f"gpu_memory_utilization), so vLLM would fail at engine init. Free it, arm "
                         f"`score --when-ready` to wait for it, or pass --ignore-memory")


def stage_merge(run: dict, args) -> int:
    """On the host, detached: merge the kept adapter named by merge_from. Push first, so merge.sh is current."""
    if not run.get("merge_from"):
        raise SystemExit(f"run {run['tag']} has no merge_from: nothing to merge")
    if serves_adapter(run):
        raise SystemExit(f"run {run['tag']} is served as base plus adapter: its kept adapter is scored as it is "
                         f"({run['paths']['adapter']}); push, then score")
    if remote(run, f"test -f {run['paths']['merged']}/config.json", check=False).returncode == 0:
        print("merged export exists: the merge is done")
        return 0
    session = f"aether-merge-{run['tag']}"
    if remote(run, f"tmux has-session -t {session} 2>/dev/null", check=False).returncode == 0:
        print(f"{session} is already running; see logs/merge.log")
        return 0
    if remote(run, f"test -f {run['paths']['remote']}/merge.sh", check=False).returncode != 0:
        raise SystemExit("merge.sh is not on the host; run the push stage first")
    gpu_gate(run, args, run["containers"]["merge"])
    remote(run, f"tmux new-session -d -s {session} "
                f"'bash {run['paths']['remote']}/merge.sh > {run['paths']['remote']}/logs/merge.out 2>&1'",
           capture=False)
    print(f"started {session} on {run['host']}; logs/merge.out ends with MERGED when the export is complete")
    return 0


def stage_train(run: dict, args) -> int:
    if run.get("merge_from"):
        raise SystemExit(f"run {run['tag']} is a scoring-only twin (merge_from); use the merge stage, not train")
    if stage_check(run, args):
        return 1
    if remote(run, f"test -f {run['paths']['merged']}/config.json", check=False).returncode == 0:
        print("merged export exists: training is done")
        return 0
    if not run["export"]["merged_16bit"] and remote(
            run, f"test -f {run['paths']['remote']}/{FINAL_ADAPTER}", check=False).returncode == 0:
        print("final adapter exists: training is done (this run exports no merged model)")
        return 0
    running = remote(run, f"docker inspect -f '{{{{.State.Running}}}}' {run['containers']['train']} 2>/dev/null",
                     check=False).stdout.strip()
    if running == "true":
        print("training container is running")
        return 0
    # The trainer refuses to resume a diverged run too, but only inside a detached container; say so here.
    diverged = diverged_in(remote(run, diverged_probe_cmd(run), check=False).stdout)
    if diverged is not None:
        print(diverged_message(diverged))
        return 1
    if args.when_ready:
        session = f"aether-train-wait-{run['tag']}"
        if remote(run, f"tmux has-session -t {session} 2>/dev/null", check=False).returncode == 0:
            print(f"{session} is already waiting; see logs/when_ready.log")
            return 0
        remote(run, f"tmux new-session -d -s {session} 'bash {run['paths']['remote']}/train_when_ready.sh'",
               capture=False)
        print(f"started {session} on {run['host']}: training begins when the weights are complete and the box is free")
        return 0
    gpu_gate(run, args, run["containers"]["train"])
    remote(run, f"bash {run['paths']['remote']}/train.sh", capture=False)
    return 0


def stage_score(run: dict, args) -> int:
    if not run["export"]["merged_16bit"] and not serves_adapter(run):
        raise SystemExit(f"run {run['tag']} exports no merged model (export.merged_16bit false): it ends at "
                         f"{FINAL_ADAPTER} and is merged, quantized, served and scored outside this driver")
    if remote(run, f"tmux has-session -t {run['tmux']} 2>/dev/null", check=False).returncode == 0:
        print(f"scoring session {run['tmux']} is already running")
        return 0
    if args.when_ready:
        remote(run, f"tmux new-session -d -s {run['tmux']} 'bash {run['paths']['remote']}/score_when_ready.sh'",
               capture=False)
        print(f"started {run['tmux']} on {run['host']}: scoring begins when {run['containers']['train']} has exited")
        return 0
    gpu_gate(run, args, run["containers"]["serve"])
    serve_memory_gate(run, args)
    remote(run, f"tmux new-session -d -s {run['tmux']} 'bash {run['paths']['remote']}/score.sh'", capture=False)
    print(f"started tmux session {run['tmux']} on {run['host']}")
    return 0


def stage_status(run: dict, args) -> int:
    """Where the run is, from the host's files. Exits 1 when the divergence stop ended training: that run is over,
    with no export, and says so in place of "merged export: not yet"."""
    p, c = run["paths"], run["containers"]
    cmd = " ; ".join([
        f"echo '--- containers'; docker ps -a --filter name=aether-.*-{run['tag']} --format '{{{{.Names}}}} {{{{.Status}}}}'",
        f"echo '--- training'; ls {p['remote']}/train 2>/dev/null | grep checkpoint | tail -2",
        f"docker logs --tail 3 {c['train']} 2>&1 | tr '\\r' '\\n' | tail -3",
        diverged_probe_cmd(run),
        (f"test -f {p['merged']}/config.json && echo 'merged export: present' || echo 'merged export: not yet'"
         if run["export"]["merged_16bit"] else
         f"test -f {p['remote']}/{FINAL_ADAPTER} && echo 'final adapter: present' || echo 'final adapter: not yet'"),
        f"tail -1 {p['remote']}/logs/when_ready.log 2>/dev/null",
        f"echo '--- scoring'; tmux has-session -t {run['tmux']} 2>/dev/null && echo 'tmux: running' || echo 'tmux: not running'",
        f"ls {p['remote']}/score 2>/dev/null | grep -E '\\.(done|ok)$'",
        f"tail -5 {p['remote']}/score/score.log 2>/dev/null",
        "echo \"--- host: $(free -g | awk '/^Mem:/{print $7}') GB available\"",
    ])
    out = remote(run, cmd, check=False).stdout
    diverged = diverged_in(out)
    if diverged is None:
        print(out)
        return 0
    for line in out.splitlines():
        if line.startswith("diverged="):
            print(diverged_message(diverged))
        elif line == "merged export: not yet":
            print("merged export: none (the run diverged)")
        else:
            print(line)
    return 1


def stage_fetch(run: dict, args) -> int:
    out = pathlib.Path(run["paths"]["out_local"])
    out.mkdir(parents=True, exist_ok=True)
    rpath = run["paths"]["remote"].replace("$HOME/", "")
    target = ssh_target(run)
    sh(["rsync", "-a", "--exclude=checkpoint-*", "--exclude=*.safetensors", "--exclude=*.bin",
        "--exclude=optimizer.pt", "--exclude=final/", f"{target}:{rpath}/train/", f"{out}/train/"], check=False)
    sh(["rsync", "-a", f"{target}:{rpath}/score/", f"{out}/score/"], check=False)
    sh(["rsync", "-a", f"{target}:{rpath}/logs/", f"{out}/logs/"], check=False)
    remote(run, f"docker logs {run['containers']['train']} > {run['paths']['remote']}/logs/train_container.log 2>&1",
           check=False)
    sh(["rsync", "-a", f"{target}:{rpath}/logs/train_container.log", f"{out}/logs/"], check=False)
    print(f"fetched into {out}; scrub and pack before committing (bench/results/pack_reports.py)")
    return 0


def stage_release(run: dict, args) -> int:
    c = run["containers"]
    # Killing the tmux session is not enough: a harness mid-request outlives it by
    # seconds and can rewrite its report after the files were moved (2026-10-15).
    remote(run, f"tmux kill-session -t {run['tmux']} 2>/dev/null; tmux kill-session -t aether-train-wait-{run['tag']} 2>/dev/null; "
                f"pkill -f {run['paths']['remote']}/bench/tools/aether_doc_bench.py 2>/dev/null; sleep 3; "
                f"docker rm -f {c['serve']} 2>/dev/null; "
                + (f"docker rm -f {c['train']} 2>/dev/null; " if args.include_training else "")
                + "true", check=False, capture=False)
    return 0


# ---------------------------------------------------------------- progress by execution
# Eval loss was a misleading stopping signal (MoE e3: it said stop at epoch 0.64 while the benchmark improved to epoch
# 3). The execution signal: keep adapters at chosen steps (train.keep_checkpoint_steps), merge and score each as a
# scoring-only twin on a development pool, and read pass rate by step. `progress.suites` in the run config names that
# pool (default: the run's own scoring suites); keep held-out suites out of it, or they stop being held out.

def twin_tag(tag: str, step: int) -> str:
    return f"{tag}-s{step}"


def twin_config(raw: dict, step: int) -> dict:
    """A scoring-only twin of the run in raw (its config as written) for the kept adapter at step."""
    twin = {k: v for k, v in raw.items() if k not in ("_note", "merge_from", "progress")}
    twin["_note"] = (f"Scoring-only twin of {raw['tag']}: its step-{step} adapter, merged by the merge stage (or "
                     "served as it is by a family that serves adapters). "
                     "Never trained on its own. Written by `aether_train_run.py RUN.json twins`.")
    twin["tag"] = twin_tag(raw["tag"], step)
    twin["merge_from"] = {"run": raw["tag"], "step": step}
    score = dict(raw.get("score") or {})
    score["variants"] = ["tuned"]
    suites = (raw.get("progress") or {}).get("suites")
    if suites:
        score["suites"] = suites
    twin["score"] = score
    return twin


def stage_twins(run: dict, args) -> int:
    if run.get("merge_from"):
        raise SystemExit(f"run {run['tag']} is itself a twin")
    raw = json.loads(args.run.read_text(encoding="utf-8"))
    steps = [int(x) for x in (run["train"].get("keep_checkpoint_steps") or [])]
    if not steps:
        raise SystemExit(f"run {run['tag']} keeps no checkpoints: set train.keep_checkpoint_steps before training")
    suites = (raw.get("progress") or {}).get("suites") or run["score"]["suites"]
    if not isinstance(suites, dict) or not suites:
        raise SystemExit("progress.suites must map suite names to task files, like score.suites")
    held = [name for name, path in suites.items() if pathlib.PurePath(str(path)).name in SEALED_MANIFESTS]
    if held:
        raise SystemExit(f"progress suites include held-out suites ({', '.join(held)}): name a development pool in "
                         "progress.suites, or the held-out score stops being an untouched estimate")
    for step in steps:
        path = args.run.with_name(f"{twin_tag(run['tag'], step)}.json")
        if path.exists() and not args.force:
            print(f"kept {path.name} (exists; --force rewrites it)")
            continue
        path.write_text(json.dumps(twin_config(raw, step), indent=2) + "\n", encoding="utf-8")
        load_run(path)  # the twin must load as a run
        print(f"wrote {path.name}: push, merge (after training), then score; fetch to read `progress`")
    return 0


def report_counts(path: pathlib.Path) -> tuple[int, int, int] | None:
    """(cases, first-attempt exact, final exact) of a fetched report, packed (.json.gz) or not."""
    for candidate in (path.with_suffix(".json.gz"), path.with_suffix(".json")):
        if candidate.exists():
            opener = gzip.open if candidate.suffix == ".gz" else open
            with opener(candidate, "rt", encoding="utf-8") as fh:
                report = json.load(fh)
            summary = report["destinations"][0]["variants"][0]["summary"]
            return (summary.get("total_cases", 0), summary.get("first_attempt_exact", 0), summary.get("final_exact", 0))
    return None


def progress_rows(run: dict, run_path: pathlib.Path, out_root: pathlib.Path = RUNS_OUT_DIR) -> list[dict]:
    """One row per kept step that has fetched scores, then the run's own final export."""
    suite_paths = (run.get("progress") or {}).get("suites") or run["score"]["suites"]
    suites = list(suite_paths)
    held = {name for name, path in suite_paths.items() if pathlib.PurePath(str(path)).name in SEALED_MANIFESTS}
    steps = [int(x) for x in (run["train"].get("keep_checkpoint_steps") or [])]
    meta_path = out_root / run["tag"] / "train" / "run_metadata.json"
    per_epoch = None
    if meta_path.exists():
        meta = json.loads(meta_path.read_text(encoding="utf-8"))
        effective = max(1, int(meta.get("batch_size", 1)) * int(meta.get("grad_accum", 1)))
        if meta.get("train_records"):
            per_epoch = -(-int(meta["train_records"]) // effective)
    twins = {}  # step -> tag, from every config in the run's directory that merges this run's kept adapter
    for path in sorted(run_path.parent.glob("*.json")):
        try:
            other = json.loads(path.read_text(encoding="utf-8"))
        except (OSError, ValueError):
            continue
        source = other.get("merge_from") if isinstance(other, dict) else None
        if isinstance(source, dict) and source.get("run") == run["tag"] and isinstance(source.get("step"), int):
            twins.setdefault(source["step"], other.get("tag"))
    for step in steps:
        twins.setdefault(step, twin_tag(run["tag"], step))
    rows = []
    for label, tag, step in [*[(f"step {s}", twins[s], s) for s in sorted(twins)], ("final", run["tag"], None)]:
        cells = {suite: report_counts(out_root / tag / "score" / f"tuned__{suite}.json") for suite in suites}
        if not any(cells.values()):
            continue
        row = {"label": label, "tag": tag, "step": step,
               "epoch": round(step / per_epoch, 2) if (step and per_epoch) else None,
               "suites": cells, "complete": all(cells.values())}
        for group, wanted in (("dev", False), ("held_out", True)):
            done = [c for name, c in cells.items() if c and (name in held) == wanted]
            row[group] = (sum(c[0] for c in done), sum(c[1] for c in done), sum(c[2] for c in done))
        rows.append(row)
    return rows


def stage_progress(run: dict, args) -> int:
    rows = progress_rows(run, args.run)
    if not rows:
        print(f"no fetched scores for {run['tag']} or its twins (run `twins`, then merge, score and fetch each)")
        return 1
    def cell(counts: tuple[int, int, int]) -> str:
        cases, first, final = counts
        return f"{first:>4} ({final:>4}) of {cases:<4}" if cases else f"{'-':<18}"
    print("first attempt (after repair); the stopping signal is the development pool, never held-out")
    print(f"{'checkpoint':<12} {'epoch':>6}  {'development':<18}  {'held-out':<18}")
    for r in rows:
        epoch = f"{r['epoch']:.2f}" if r["epoch"] is not None else "-"
        print(f"{r['label']:<12} {epoch:>6}  {cell(r['dev'])}  {cell(r['held_out'])}"
              + ("" if r["complete"] else "  (partial)"))
    return 0


STAGES = {"plan": stage_plan, "dataset": stage_dataset, "push": stage_push, "check": stage_check,
          "train": stage_train, "merge": stage_merge, "score": stage_score, "status": stage_status, "fetch": stage_fetch,
          "release": stage_release, "twins": stage_twins, "progress": stage_progress}


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("run", type=pathlib.Path)
    ap.add_argument("stage", choices=list(STAGES))
    ap.add_argument("--aether-bin", default=str(REPO_ROOT / "build" / "aether"),
                    help="compiler that builds the dataset (dataset stage)")
    ap.add_argument("--force", action="store_true",
                    help="dataset: rebuild although a manifest exists; twins: rewrite existing twin configs")
    ap.add_argument("--ignore-memory", action="store_true", help="train/score: skip the available-memory gates (score: also the serve's device share)")
    ap.add_argument("--include-training", action="store_true", help="release: also remove the training container")
    ap.add_argument("--when-ready", action="store_true",
                    help="train: wait on the host (tmux) for complete weights and a free box, then start")
    args = ap.parse_args(argv)
    run = load_run(args.run)
    return STAGES[args.stage](run, args)


if __name__ == "__main__":
    sys.exit(main())
