#!/bin/bash
# Score Dory2.0 models on the Aether board, served by NVIDIA's vLLM fork or the Dory2.0
# llama.cpp fork (the two agree to within bf16 noise: README.md, "Reference parity").
#
#   score_board.sh OUT BENCH NAME=MODEL [NAME=MODEL ...]
#
# OUT    host directory for reports and the log (OUT/score.log)
# BENCH  host copy of the harness: tools/aether_doc_bench.py, tools/aether_oracle_check.py,
#        tools/fleet_env.py, bench/, docs/, VERSION, plus smoke_tasks.json and
#        check_generations.py as tools/aether_train_run.py writes them
# MODEL  ENGINE=vllm: the model directory as the serving container sees it;
#        ENGINE=llamacpp: a GGUF file on this host
#
# Environment: GRADER (the aether binary, required), GRADER_VERSION_WANT (default
# 2026-12-08-11), VLLM_CONTAINER (a running container with the fork installed and
# the models mounted; default dory2-vllm), PORT (default 18019), LOOPS (default 2),
# ENGINE (vllm, the default, or llamacpp), LLAMA_SERVER (the fork's llama-server binary,
# for ENGINE=llamacpp; it runs on this host, Metal or CUDA).
#
# The board is the one the other Aether runs report: the eight suites below, no guide,
# one repeat, two repairs, temperature 0, 8192 output tokens, seed base 42. Each model
# gets a three-task smoke check first (empty output or a reasoning trace stops it).
# Re-run to resume: finished suites have a .done marker and the harness resumes a
# report. Exit 0 when every model is done, 1 on a failure or an incomplete suite,
# 2 when the grader is missing or the wrong language.
set -u
OUT=$1; B=$2; shift 2
GRADER=${GRADER:?set GRADER to the aether binary}
WANT=${GRADER_VERSION_WANT:-2026-12-08-11}
C=${VLLM_CONTAINER:-dory2-vllm}
PORT=${PORT:-18019}
DOCS=${DOCS:-none}          # guide variant: none, medium, full
CTX=${CTX:-16384}            # served context; the full guide needs about 64k
GPU_MEM=${GPU_MEM:-0.3}      # vLLM share, lower it to serve several at once
SERVE=${SERVE:-1}            # 0: use a server already listening on PORT as NAME, and leave it running
LOOPS=${LOOPS:-2}
ENGINE=${ENGINE:-vllm}
case "$ENGINE" in
  vllm) ;;
  llamacpp) [ -x "${LLAMA_SERVER:-}" ] || { echo "set LLAMA_SERVER to the fork's llama-server"; exit 2; } ;;
  *) echo "ENGINE must be vllm or llamacpp"; exit 2 ;;
esac
sha256() { if command -v sha256sum >/dev/null; then sha256sum "$1"; else shasum -a 256 "$1"; fi | cut -d' ' -f1; }
SERVER_PID=""
SUITES="v2_pos=bench/tasks_v2_pos.json hard_v2=bench/tasks_hard_v2.json hard_nontoon=bench/tasks_hard_nontoon.json
cs=bench/tasks_cs.json frontier=bench/tasks_frontier.json frontier_algo=bench/tasks_frontier_algo.json
frontier_spec=bench/tasks_frontier_spec.json sealed_toon=bench/tasks_sealed_toon.json"
LEAK='["<think", "thinking"]'
mkdir -p "$OUT"
LOG="$OUT/score.log"
log() { echo "[$(date -u +%Y-%m-%dT%H:%M:%SZ)] $*" | tee -a "$LOG"; }
stop_server() {
  [ "$SERVE" = 0 ] && return 0
  if [ "$ENGINE" = vllm ]; then docker exec "$C" pkill -f "vllm serve .* --port $PORT " >/dev/null 2>&1; sleep 10
  elif [ -n "$SERVER_PID" ]; then kill "$SERVER_PID" 2>/dev/null; wait "$SERVER_PID" 2>/dev/null; SERVER_PID=""; fi
}
trap 'stop_server; log "served model stopped"' EXIT
FAILED=""

[ -x "$GRADER" ] || { log "ABORT grader missing: $GRADER"; exit 2; }
GV=$("$GRADER" --version 2>&1 | head -1)
GRADER_SHA=$(sha256 "$GRADER")
log "grader $GV sha256 $GRADER_SHA"
case "$GV" in *"$WANT"*) ;; *) log "ABORT grader is not language $WANT"; exit 2 ;; esac
if [ "$ENGINE" = vllm ]; then
  [ "$(docker inspect -f '{{.State.Running}}' "$C" 2>/dev/null)" = true ] || docker start "$C" >/dev/null
fi

for PAIR in "$@"; do
  NAME=${PAIR%%=*}; MODEL=${PAIR#*=}
  PENDING=0
  for S in $SUITES; do [ -f "$OUT/${NAME}__${S%%=*}.done" ] || PENDING=1; done
  [ $PENDING -eq 0 ] && { log "SKIP $NAME (every suite done)"; continue; }
  log "=== $NAME: serving $MODEL at loops $LOOPS ($ENGINE)"
  stop_server
  if [ "$SERVE" = 0 ]; then :
  elif [ "$ENGINE" = vllm ]; then
    docker exec -d "$C" bash -c "vllm serve $MODEL --served-model-name $NAME --host 127.0.0.1 --port $PORT \
      --hf-overrides '{\"n_recurrent_loops\": $LOOPS, \"recurrent_kv_cache_mode\": \"per_loop\"}' \
      --gpu-memory-utilization $GPU_MEM --max-model-len $CTX --enforce-eager --no-enable-prefix-caching \
      > /work/score_server_${NAME}_$PORT.log 2>&1"
  else
    # The parity runs' settings, with the scoring context; --jinja for the chat template's kwargs.
    "$LLAMA_SERVER" -m "$MODEL" --alias "$NAME" --host 127.0.0.1 --port "$PORT" \
      -ngl 999 --ctx-size "$CTX" --parallel 1 --batch-size 512 --ubatch-size 512 \
      --cache-type-k f16 --cache-type-v f16 --flash-attn on --no-context-shift --jinja \
      --override-kv "dory2.num_loops=int:$LOOPS,dory2.recurrent_kv_cache_mode=str:per_loop" \
      > "$OUT/server_$NAME.log" 2>&1 &
    SERVER_PID=$!
  fi
  READY=0
  for i in $(seq 1 180); do
    curl -s --max-time 5 "http://127.0.0.1:$PORT/v1/models" 2>/dev/null | grep -q "\"$NAME\"" && { READY=1; break; }
    sleep 5
  done
  [ $READY -eq 1 ] || { log "FAIL $NAME never became ready"; FAILED="$FAILED $NAME"; continue; }
  log "READY $NAME"
  DEST="$OUT/destinations.$NAME.json"
  cat > "$DEST" <<JSON
{"destinations": [{"id": "$NAME", "type": "openai_chat_completions", "base_url": "http://127.0.0.1:$PORT/v1",
  "api_key": "", "model": "$NAME", "temperature": 0, "max_output_tokens": 8192,
  "request_timeout_seconds": 3600, "request_max_retries": 2, "retry_backoff_seconds": 5, "cooldown_seconds": 0,
  "extra_body": {"chat_template_kwargs": {"enable_thinking": false}}}]}
JSON
  run_suite() {  # suite tasks repeats repairs
    python3 -u "$B/tools/aether_doc_bench.py" --destinations-config "$DEST" --tasks "$2" \
      --docs "$DOCS" --repeats "$3" --repair-attempts "$4" --seed-base 42 \
      --aether-bin "$GRADER" --aether-bin-sha256 "$GRADER_SHA" --allow-skew --keep-loaded \
      --resume --output-json "$OUT/${NAME}__$1.json" --text-summary >> "$LOG" 2>&1
  }
  if [ ! -f "$OUT/${NAME}__smoke.ok" ]; then
    run_suite smoke "$B/smoke_tasks.json" 1 0
    if ! python3 "$B/check_generations.py" "$OUT/${NAME}__smoke.json" "$LEAK" >> "$LOG" 2>&1; then
      log "FAIL $NAME smoke: empty output or a reasoning trace; not scoring it"; FAILED="$FAILED $NAME"; continue
    fi
    touch "$OUT/${NAME}__smoke.ok"
  fi
  ALL=1
  for S in $SUITES; do
    SUITE=${S%%=*}
    [ -f "$OUT/${NAME}__$SUITE.done" ] && continue
    log "--- $NAME $SUITE"
    run_suite "$SUITE" "$B/${S#*=}" 1 2
    if python3 "$B/check_generations.py" "$OUT/${NAME}__$SUITE.json" "$LEAK" --complete >> "$LOG" 2>&1; then
      touch "$OUT/${NAME}__$SUITE.done"
    else
      ALL=0; log "WARN $NAME $SUITE incomplete or suspicious; re-run to resume"
    fi
  done
  if [ $ALL -eq 1 ]; then touch "$OUT/$NAME.done"; log "DONE $NAME"; else FAILED="$FAILED $NAME"; fi
done
[ -n "$FAILED" ] && { log "score pass finished with failures:$FAILED (re-run to resume)"; exit 1; }
log "score pass finished"
