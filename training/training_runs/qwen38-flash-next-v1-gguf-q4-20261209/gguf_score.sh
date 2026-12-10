#!/bin/bash
# Serve one quantized GGUF of the run with llama-server (the host's CUDA build) and score it with no guide:
# the run's eight suites (first try plus two repairs), then the first 200 fresh tasks (first try only), with the
# run's own harness copy, grader and destination settings, so the figures compare with the adapter-served pass.
# Resumable: each part ends with a .done marker. One model load at a time; the server is stopped at the end.
# usage: gguf_score.sh NAME [--wait]      NAME as in qwen38-flash-next-aether-v1-NAME.gguf
set -u
NAME=${1:?name}; WAIT=${2:-}
TAG=qwen38-flash-next-v1
L=/storage/llamacpp-20261209; S=/storage/aether-train/$TAG; R=$HOME/aether-train/$TAG; B=$R/bench
GG=$S/gguf/qwen38-flash-next-aether-v1-$NAME.gguf; QLOG=$R/logs/gguf_quant_$NAME.log
OUT=$R/score_gguf_$NAME; LOG=$OUT/score.log; SLOG=$OUT/server.log
GRADER=$HOME/aether-1.2/aether-1.2-src/build/aether
MODEL=$TAG-gguf-$NAME; PORT=8019; DEST=$OUT/destinations.json
FRESH=$HOME/aether-train/q38/fresh200.json
mkdir -p "$OUT"
log() { echo "[$(date -u +%Y-%m-%dT%H:%M:%SZ)] $*" | tee -a "$LOG"; }
stop() { log "GGUF SCORE STOPPED: $*"; exit 1; }

if [ "$WAIT" = "--wait" ]; then
  log "waiting for the quantization of $NAME"
  until grep -q -E "^QUANTIZED|^QUANTIZE FAILED" "$QLOG" 2>/dev/null; do sleep 30; done
fi
grep -q "^QUANTIZED" "$QLOG" 2>/dev/null || stop "no QUANTIZED marker in $QLOG"
[ -s "$GG" ] || stop "missing $GG"
for F in "$R/score.sh" "$R/destinations.tuned.json" "$R/check_generations.py" "$R/smoke_tasks.json" "$FRESH"; do [ -f "$F" ] || stop "missing $F"; done
[ -x "$GRADER" ] || stop "grader missing"
GRADER_VERSION=$($GRADER --version 2>&1 | head -1)
case "$GRADER_VERSION" in *2026-12-08-11*) ;; *) stop "grader is not language 2026-12-08-11" ;; esac
GRADER_SHA=$(sha256sum "$GRADER" | cut -d' ' -f1)
if docker ps --format '{{.Names}}' | grep -q -E '^aether-(train|serve|gguf|merge)' || pgrep -f '[l]lama-(server|quantize)' > /dev/null; then stop "a model job is already running"; fi

python3 - "$R/destinations.tuned.json" "$DEST" "$MODEL" <<'PY'
import json, sys
src, dst, model = sys.argv[1:]
d = json.load(open(src))
assert len(d["destinations"]) == 1
d["destinations"][0]["id"] = model; d["destinations"][0]["model"] = model
json.dump(d, open(dst, "w"), indent=1)
PY
[ -s "$DEST" ] || stop "could not write $DEST"

export LD_LIBRARY_PATH=$L/build/bin
log "grader $GRADER_VERSION sha256 $GRADER_SHA"
log "model $GG ($(stat -c %s "$GG") bytes); llama.cpp $(git -C $L rev-parse --short HEAD 2>/dev/null)"
sync; echo 3 | sudo -n tee /proc/sys/vm/drop_caches >/dev/null 2>&1 || log "could not drop the page cache (sudo -n)"
log "=== serving $MODEL"
nohup $L/build/bin/llama-server -m "$GG" -a "$MODEL" --host 127.0.0.1 --port $PORT -c 32768 -np 1 -ngl all \
  --jinja --chat-template-kwargs '{"enable_thinking":false}' -cram 0 --no-webui > "$SLOG" 2>&1 &
SPID=$!
trap 'kill $SPID 2>/dev/null; wait $SPID 2>/dev/null; log "served model stopped"' EXIT
READY=0
for i in $(seq 1 540); do
  curl -s --max-time 5 http://127.0.0.1:$PORT/health 2>/dev/null | grep -q '"ok"' && { READY=1; break; }
  kill -0 $SPID 2>/dev/null || break
  [ $((i % 30)) -eq 0 ] && log "still loading: $(free -g | awk 'NR==2{print "used " $3 " GB, available " $7 " GB"}')"
  sleep 10
done
if [ $READY -ne 1 ]; then tail -n 40 "$SLOG" | cut -c1-300 >> "$LOG"; stop "the server never became ready"; fi
curl -s --max-time 5 http://127.0.0.1:$PORT/v1/models | grep -q "\"$MODEL\"" || stop "the server does not list $MODEL"
log "READY: $(free -g | awk 'NR==2{print "used " $3 " GB, available " $7 " GB"}'); $(grep -c "offloaded" "$SLOG") offload lines: $(grep -E "offloaded [0-9]+/[0-9]+ layers" "$SLOG" | tail -n 1 | cut -c1-120)"

run_suite() {  # name tasks repeats repairs
  python3 -u "$B/tools/aether_doc_bench.py" --destinations-config "$DEST" --tasks "$2" \
    --docs none --repeats "$3" --repair-attempts "$4" --seed-base 42 \
    --aether-bin "$GRADER" --aether-bin-sha256 "$GRADER_SHA" --allow-skew --keep-loaded \
    --resume --output-json "$OUT/tuned__$1.json" --text-summary >> "$LOG" 2>&1
}
CHECK='["thinking", "<think", "okay, "]'
if [ ! -f "$OUT/tuned__smoke.ok" ]; then
  run_suite smoke "$R/smoke_tasks.json" 1 0
  python3 "$R/check_generations.py" "$OUT/tuned__smoke.json" "$CHECK" >> "$LOG" 2>&1 || stop "smoke: empty output or a reasoning trace; not scoring"
  touch "$OUT/tuned__smoke.ok"; log "smoke ok"
fi
PAIRS=$(grep -m 1 -o 'for PAIR in [^;]*' "$R/score.sh" | sed 's/^for PAIR in //')
[ -n "$PAIRS" ] || stop "no suite list in score.sh"
ALL=1
for PAIR in $PAIRS; do
  SUITE=${PAIR%%=*}; TASKS="$B/${PAIR#*=}"
  [ -f "$OUT/tuned__$SUITE.done" ] && continue
  log "--- $SUITE"
  run_suite "$SUITE" "$TASKS" 1 2
  if python3 "$R/check_generations.py" "$OUT/tuned__$SUITE.json" "$CHECK" --complete >> "$LOG" 2>&1; then touch "$OUT/tuned__$SUITE.done"; else ALL=0; log "WARN $SUITE incomplete or suspicious; run again to resume"; fi
done
[ $ALL -eq 1 ] && log "BENCH DONE: $(free -g | awk 'NR==2{print "used " $3 " GB, available " $7 " GB"}')"
if [ ! -f "$OUT/tuned__fresh200.done" ]; then
  log "--- fresh200 (tasks sha256 $(sha256sum "$FRESH" | cut -c1-16))"
  run_suite fresh200 "$FRESH" 1 0
  if python3 "$R/check_generations.py" "$OUT/tuned__fresh200.json" "$CHECK" --complete >> "$LOG" 2>&1; then touch "$OUT/tuned__fresh200.done"; else ALL=0; log "WARN fresh200 incomplete or suspicious; run again to resume"; fi
fi
grep -E "prompt eval time|       eval time" "$SLOG" | tail -n 2 | cut -c1-200 >> "$LOG"
if [ $ALL -eq 1 ]; then log "GGUF SCORE DONE $NAME"; else stop "a part is incomplete"; fi
