#!/bin/bash
# Reproduce the I6a runner growth on a large-memory Mac: the same model build, Ollama build, harness commit,
# recipe and suites as the desktop run, on a private Ollama server (its own port, OLLAMA_NUM_PARALLEL=2 as the
# desktop's automatic choice, no pruning), up to three passes, with a sampler that records the runner's true
# footprint (Metal buffers included) every 5 seconds. A guard ends the run early if memory gets tight.
#   nohup bash repro.sh > /dev/null 2>&1 &
set -u
W=$(cd "$(dirname "$0")" && pwd)
B=$W/aether
RUN=$B/training/training_runs/i6a-desktop32-gemma4-12b-v3-q8
Q8=$B/training/training_runs/gemma4-12b-v2-q8
OUT=$W/out
LOG=$OUT/repro.log
EVENTS=$OUT/events.csv
OLLAMA=/Applications/Ollama.app/Contents/Resources/ollama
GRADER=$HOME/aether-models/gemma4-12b-v2-q8/grader/aether-1.0-macos-arm64/bin/aether
GRADER_1_0=b968240e919cf7e577389cef8a3c66b9068d7c0fcb507ec9edd630fa6f5aed25
MODEL=aether-gemma4-12b-v3-q8-32k
MANIFEST=sha256-7d5fcd1f48e4e1e180196f703a4eefe71a5066aaed68703bb772eaf4047cbccf
PASSES=${PASSES:-r0 r1 r2}
SUITES="v2_pos=bench/tasks_v2_pos.json hard_v2=bench/tasks_hard_v2.json hard_nontoon=bench/tasks_hard_nontoon.json cs=bench/tasks_cs.json frontier=bench/tasks_frontier.json frontier_algo=bench/tasks_frontier_algo.json frontier_spec=bench/tasks_frontier_spec.json sealed_toon=bench/tasks_sealed_toon.json"
export OLLAMA_HOST=127.0.0.1:11436 OLLAMA_NUM_PARALLEL=2 OLLAMA_NOPRUNE=1
export PATH="/usr/bin:/bin:/usr/sbin:/sbin:/opt/homebrew/bin:$PATH"
mkdir -p "$OUT"
log() { echo "[$(date -u +%Y-%m-%dT%H:%M:%SZ)] $*" | tee -a "$LOG"; }
event() { echo "$(date -u +%Y-%m-%dT%H:%M:%SZ),$(date +%s),$1" >> "$EVENTS"; }

GRADER_SHA=$(shasum -a 256 "$GRADER" | cut -d' ' -f1)
log "grader sha256 $GRADER_SHA; harness $(git -C "$B" rev-parse --short HEAD); ollama $("$OLLAMA" --version 2>&1 | tail -1)"
[ "$GRADER_SHA" = "$GRADER_1_0" ] || { log "ABORT grader"; exit 2; }
LINK=$HOME/.ollama/models/manifests-v2/ollama.com/library/$MODEL/latest
[ "$(basename "$(readlink "$LINK")")" = "$MANIFEST" ] || { log "ABORT model build"; exit 2; }
if curl -s --max-time 2 "http://$OLLAMA_HOST/api/version" > /dev/null; then log "ABORT something already serves $OLLAMA_HOST"; exit 2; fi

nohup "$OLLAMA" serve >> "$OUT/ollama-serve.log" 2>&1 &
SERVE=$!
for _ in $(seq 1 30); do curl -s --max-time 2 "http://$OLLAMA_HOST/api/version" > /dev/null && break; sleep 1; done
log "serve pid $SERVE on $OLLAMA_HOST: $(curl -s --max-time 3 "http://$OLLAMA_HOST/api/version")"
nohup bash "$W/sampler2.sh" "$OUT/samples.csv" "$OLLAMA" "$SERVE" "$OUT/GUARD" > "$OUT/sampler.err" 2>&1 &
SAMPLER=$!
cleanup() { kill "$SAMPLER" 2> /dev/null; "$OLLAMA" stop "$MODEL" > /dev/null 2>&1; sleep 3; kill "$SERVE" 2> /dev/null; }
trap cleanup EXIT
event baseline_start; sleep 30; event baseline_end

for R in $PASSES; do
  mkdir -p "$OUT/$R"; event "${R}_start"; log "=== pass $R"
  for PAIR in $SUITES; do
    [ -f "$OUT/GUARD" ] && break 2
    SUITE=${PAIR%%=*}
    log "--- $R $SUITE"
    python3 -u "$B/tools/aether_doc_bench.py" --destinations-config "$W/destinations.json" --tasks "$B/${PAIR#*=}" \
      --docs none --repeats 1 --repair-attempts 2 --seed-base 42 \
      --aether-bin "$GRADER" --aether-bin-sha256 "$GRADER_SHA" --allow-skew \
      --resume --output-json "$OUT/$R/tuned__$SUITE.json" --text-summary >> "$LOG" 2>&1
    python3 "$Q8/check_generations.py" "$OUT/$R/tuned__$SUITE.json" '["thinking", "<think", "<|channel", "okay, "]' --complete >> "$LOG" 2>&1 \
      || log "WARN $R $SUITE incomplete"
  done
  event "${R}_end"; log "pass $R end"
done
if [ -f "$OUT/GUARD" ]; then log "STOPPED by the guard: $(cat "$OUT/GUARD")"; fi
event idle_start; log "idle 60 s with the model still loaded"; sleep 60; event idle_end
"$OLLAMA" stop "$MODEL" >> "$LOG" 2>&1; sleep 10; event unloaded
log "DONE"
