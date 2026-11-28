#!/bin/bash
# I6a (roadmap step 5): the published Gemma 4 12B fine-tune at int8 on a 32 GB consumer desktop, run and judged by
# results/decisions/q28_fit_test_2026-11-28.md. Everything runs on the desktop: Ollama, the harness and the 1.0
# grader. A full pass (r0) and a repeat (r1) of the eight suites with the recipe of ../gemma4-12b-v3-q8/ (no guide,
# T=0, seed 42, two repair rounds), a sampler every 5 seconds throughout, then the speed check behind the recorded
# 39.4 tok/s. See README.md.
#
# On the desktop, from a clone of aether at the commit that holds this file and the fit test, AFTER its production
# services are stopped and its pool members parked:
#   nohup bash training/training_runs/i6a-desktop32-gemma4-12b-v3-q8/score.sh > /dev/null 2>&1 &
# Re-run to continue: a finished suite has a .done marker. SMOKE_ONLY=1 stops after the smoke test.
set -u
HERE=$(cd "$(dirname "$0")" && pwd)
B=$(cd "$HERE/../../.." && pwd)
Q8=$HERE/../gemma4-12b-v2-q8
W=${I6A_WORK:-$HOME/i6a}
OUT=$W/out
LOG=$OUT/score.log
EVENTS=$OUT/events.csv
OLLAMA=${I6A_OLLAMA:-$HOME/Applications/Ollama.app/Contents/Resources/ollama}
GRADER=${I6A_GRADER:-$W/grader/aether-1.0-macos-arm64/bin/aether}
GRADER_1_0=b968240e919cf7e577389cef8a3c66b9068d7c0fcb507ec9edd630fa6f5aed25
MODEL=aether-gemma4-12b-v3-q8-32k
# The scoring Mac's build of the model: its manifest blob. Any other build voids the pass (the fit test).
MANIFEST=sha256-7d5fcd1f48e4e1e180196f703a4eefe71a5066aaed68703bb772eaf4047cbccf
LEAKS='["thinking", "<think", "<|channel", "okay, "]'
SUITES="v2_pos=bench/tasks_v2_pos.json hard_v2=bench/tasks_hard_v2.json hard_nontoon=bench/tasks_hard_nontoon.json cs=bench/tasks_cs.json frontier=bench/tasks_frontier.json frontier_algo=bench/tasks_frontier_algo.json frontier_spec=bench/tasks_frontier_spec.json sealed_toon=bench/tasks_sealed_toon.json"
export PATH="$(dirname "$OLLAMA"):/usr/bin:/bin:/usr/sbin:/sbin:$PATH"
mkdir -p "$OUT/r0" "$OUT/r1"
log() { echo "[$(date -u +%Y-%m-%dT%H:%M:%SZ)] $*" | tee -a "$LOG"; }
event() { echo "$(date -u +%Y-%m-%dT%H:%M:%SZ),$(date +%s),$1" >> "$EVENTS"; }
snapshot() {  # every process above 0.5 GiB resident, for the fit test's "other processes" rule
  { echo "# $1 $(date -u +%Y-%m-%dT%H:%M:%SZ)"; ps -axo rss=,pid=,comm= | awk '$1 > 524288'; } >> "$OUT/processes.txt"
}

# --- checks: the grader, the model build, the server
GRADER_SHA=$(shasum -a 256 "$GRADER" | cut -d' ' -f1)
log "grader $("$GRADER" --version 2>&1 | head -1) sha256 $GRADER_SHA; harness $(git -C "$B" rev-parse --short HEAD)"
[ "$GRADER_SHA" = "$GRADER_1_0" ] || { log "ABORT the grader is not the 1.0 release"; exit 2; }
LINK=$HOME/.ollama/models/manifests-v2/ollama.com/library/$MODEL/latest
[ "$(basename "$(readlink "$LINK")")" = "$MANIFEST" ] || { log "ABORT $MODEL is not the scoring Mac's build ($LINK)"; exit 2; }
if ! curl -s --max-time 3 http://127.0.0.1:11434/api/version > /dev/null; then
  log "start ollama serve"
  nohup "$OLLAMA" serve >> "$OUT/ollama-serve.log" 2>&1 &
  for _ in $(seq 1 30); do curl -s --max-time 2 http://127.0.0.1:11434/api/version > /dev/null && break; sleep 1; done
fi
log "ollama $(curl -s --max-time 3 http://127.0.0.1:11434/api/version); wired limit $(sysctl -n iogpu.wired_limit_mb) MiB (0 = default)"
[ "$(sysctl -n iogpu.wired_limit_mb)" = 0 ] || { log "ABORT the GPU wired limit is not the default"; exit 2; }
for L in $(ollama ps 2>/dev/null | awk 'NR > 1 {print $1}'); do ollama stop "$L" >> "$LOG" 2>&1; done

# --- sampler and baseline (model unloaded)
nohup bash "$HERE/sampler.sh" "$OUT/samples.csv" "$OLLAMA" > /dev/null 2>&1 &
SAMPLER=$!
trap 'kill $SAMPLER 2> /dev/null' EXIT
if [ ! -f "$OUT/baseline.done" ]; then
  snapshot baseline
  event baseline_start; sleep 60; event baseline_end
  touch "$OUT/baseline.done"
fi

run_suite() {  # outdir name tasks repairs
  python3 -u "$B/tools/aether_doc_bench.py" --destinations-config "$HERE/destinations.json" --tasks "$3" \
    --docs none --repeats 1 --repair-attempts "$4" --seed-base 42 \
    --aether-bin "$GRADER" --aether-bin-sha256 "$GRADER_SHA" --allow-skew \
    --resume --output-json "$1/tuned__$2.json" --text-summary >> "$LOG" 2>&1
}

if [ ! -f "$OUT/smoke.ok" ]; then
  event smoke_start
  run_suite "$OUT" smoke "$Q8/smoke_tasks.json" 0
  event smoke_end
  if ! python3 "$Q8/check_generations.py" "$OUT/tuned__smoke.json" "$LEAKS" >> "$LOG" 2>&1; then
    log "FAIL smoke: empty output or a reasoning trace; not scoring it"; exit 1
  fi
  touch "$OUT/smoke.ok"; log "SMOKE OK"
fi
[ "${SMOKE_ONLY:-0}" = 1 ] && { ollama stop "$MODEL" >> "$LOG" 2>&1; exit 0; }

for R in r0 r1; do
  [ -f "$OUT/$R/all.done" ] && continue
  snapshot "$R start"; event "${R}_start"; log "=== pass $R"
  ALL=1
  for PAIR in $SUITES; do
    SUITE=${PAIR%%=*}
    [ -f "$OUT/$R/$SUITE.done" ] && continue
    log "--- $R $SUITE"
    run_suite "$OUT/$R" "$SUITE" "$B/${PAIR#*=}" 2
    if python3 "$Q8/check_generations.py" "$OUT/$R/tuned__$SUITE.json" "$LEAKS" --complete >> "$LOG" 2>&1; then
      touch "$OUT/$R/$SUITE.done"
    else
      ALL=0; log "WARN $R $SUITE incomplete or suspicious; re-run to resume"
    fi
  done
  event "${R}_end"; snapshot "$R end"
  [ $ALL -eq 1 ] || { log "pass $R incomplete; stopping"; exit 1; }
  touch "$OUT/$R/all.done"; log "pass $R DONE"
done

if [ ! -f "$OUT/speed.txt" ]; then
  event speed_start
  python3 "$Q8/measure_speed.py" "$MODEL" > "$OUT/speed.txt" 2>&1
  event speed_end
fi
ollama stop "$MODEL" >> "$LOG" 2>&1
log "DONE; judge with: python3 $HERE/verdict.py $OUT"
