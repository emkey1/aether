#!/bin/bash
# sd1-20261226 filter: the tuned Dory answers the 600 pilot tasks as the board asks (no guide, no repair).
set -u
B=~/dory2/score/bench; D=~/dory2/sd1; PORT=18024; NAME=tuned
G=$HOME/aether-1.2/aether-1.2-src/build/aether; GSHA=$(sha256sum $G | cut -d' ' -f1)
log() { echo "[$(date -u +%Y-%m-%dT%H:%M:%SZ)] $*" | tee -a $D/filter.log; }
trap 'docker exec dory2-vllm pkill -f "vllm serve .* --port $PORT " ; log "server stopped"' EXIT
docker exec -d dory2-vllm bash -c "vllm serve /work/runs/dory2-4b-v1/merged --served-model-name $NAME --host 127.0.0.1 --port $PORT \
  --hf-overrides '{\"n_recurrent_loops\": 2, \"recurrent_kv_cache_mode\": \"per_loop\"}' \
  --gpu-memory-utilization 0.15 --max-model-len 16384 --enforce-eager --no-enable-prefix-caching > /work/sd1_filter_server.log 2>&1"
for i in $(seq 1 180); do curl -s --max-time 5 http://127.0.0.1:$PORT/v1/models | grep -q "\"$NAME\"" && break; sleep 5; done
log "ready"
cat > $D/dest_filter.json <<JSON
{"destinations": [{"id": "dory2-4b-v1", "type": "openai_chat_completions", "base_url": "http://127.0.0.1:$PORT/v1",
  "api_key": "", "model": "$NAME", "temperature": 0, "max_output_tokens": 8192,
  "request_timeout_seconds": 3600, "request_max_retries": 2, "retry_backoff_seconds": 5, "cooldown_seconds": 0,
  "extra_body": {"chat_template_kwargs": {"enable_thinking": false}}}]}
JSON
for n in 1 2 3; do
  python3 -u $B/tools/aether_doc_bench.py --destinations-config $D/dest_filter.json --tasks $D/tasks_frozen.json \
    --repeats 1 --seed-base 42 --aether-bin $G --aether-bin-sha256 $GSHA --allow-skew --keep-loaded --resume \
    --output-json $D/filter.json --docs none --repair-attempts 0 --text-summary >> $D/filter.log 2>&1
  rc=$?; [ $rc -ne 3 ] && break; log "infra failures, resuming"; sleep 60
done
log "FILTER_EXIT $rc"
