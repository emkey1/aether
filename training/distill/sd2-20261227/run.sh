#!/bin/bash
# sd2: dory2-4b-v1 at LOOPS (4) answers tasks_failed.json, the tasks it fails at loops 2. No guide, two repairs.
# Waits for the loop boards when WAIT_LOG names their log. Re-running resumes.
set -u
C=dory2-vllm; B=~/dory2/score/bench; D=~/dory2/sd2; PORT=18041; LOOPS=${LOOPS:-4}
G=$HOME/aether-1.2/aether-1.2-src/build/aether; GSHA=$(sha256sum $G | cut -d' ' -f1); LOG=$D/solve.log
log() { echo "[$(date -u +%Y-%m-%dT%H:%M:%SZ)] $*" >> $LOG; }
[ -n "${WAIT_LOG:-}" ] && until grep -q LOOP_BOARDS_DONE "$WAIT_LOG"; do sleep 60; done
trap 'docker exec $C pkill -f "vllm serve .* --port $PORT "; log "server stopped"' EXIT
docker exec -d $C bash -c "vllm serve /work/runs/dory2-4b-v1/merged --served-model-name tuned --host 127.0.0.1 --port $PORT \
  --hf-overrides '{\"n_recurrent_loops\": $LOOPS, \"recurrent_kv_cache_mode\": \"per_loop\"}' \
  --gpu-memory-utilization 0.45 --max-model-len 16384 --enforce-eager --no-enable-prefix-caching > /work/sd2_server.log 2>&1"
UP=0; for i in $(seq 1 240); do curl -s --max-time 5 http://127.0.0.1:$PORT/v1/models | grep -q '"tuned"' && { UP=1; break; }; sleep 5; done
[ $UP = 1 ] || { log "FAIL server never became ready"; exit 1; }
log "server ready at loops $LOOPS"
cat > $D/dest.json <<JSON
{"destinations": [{"id": "dory2-4b-v1-loops$LOOPS", "type": "openai_chat_completions", "base_url": "http://127.0.0.1:$PORT/v1",
  "api_key": "", "model": "tuned", "temperature": 0, "max_output_tokens": 8192,
  "request_timeout_seconds": 3600, "request_max_retries": 2, "retry_backoff_seconds": 5, "cooldown_seconds": 0,
  "extra_body": {"chat_template_kwargs": {"enable_thinking": false}}}]}
JSON
for n in 1 2 3; do
  AETHER_BENCH_WORKERS=8 python3 -u $B/tools/aether_doc_bench.py --destinations-config $D/dest.json --tasks $D/tasks_failed.json \
    --repeats 1 --seed-base 42 --aether-bin $G --aether-bin-sha256 $GSHA --allow-skew --keep-loaded --resume \
    --output-json $D/aether.json --docs none --repair-attempts 2 --text-summary >> $LOG 2>&1
  rc=$?; [ $rc -ne 3 ] && break; sleep 60
done
log "SOLVE_EXIT $rc"
