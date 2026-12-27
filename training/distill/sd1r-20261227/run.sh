#!/bin/bash
# sd1b_run.sh PHASE: filter (tuned, no guide, no repair, on tasks_frozen.json) or solve (medium guide, 2 repairs, on tasks_failed.json).
set -u
PH=$1; C=dory2-vllm; B=~/dory2/score/bench; D=${D:-~/dory2/sd1b}
G=$HOME/aether-1.2/aether-1.2-src/build/aether; GSHA=$(sha256sum $G | cut -d' ' -f1)
LOG=$D/$PH.log
log() { echo "[$(date -u +%Y-%m-%dT%H:%M:%SZ)] $*" >> $LOG; }
docker exec -d $C bash -c "vllm serve /work/runs/dory2-4b-v1/merged --served-model-name tuned --host 127.0.0.1 --port 18030 \
  --hf-overrides '{\"n_recurrent_loops\": 2, \"recurrent_kv_cache_mode\": \"per_loop\"}' \
  --gpu-memory-utilization 0.5 --max-model-len 65536 --enforce-eager --no-enable-prefix-caching > /work/sd1x_server.log 2>&1"
trap 'docker exec $C pkill -f "vllm serve .* --port 18030 "; log "server stopped"' EXIT
for i in $(seq 1 240); do curl -s --max-time 5 http://127.0.0.1:18030/v1/models | grep -q '"tuned"' && break; sleep 5; done
log "server ready"
export AETHER_BENCH_WORKERS=8
if [ "$PH" = filter ]; then T=tasks_frozen.json; O=filter.json; A="--docs none --repair-attempts 0"
else T=tasks_failed.json; O=aether.json; A="--docs medium --repair-attempts 2"; fi
for n in 1 2 3; do
  python3 -u $B/tools/aether_doc_bench.py --destinations-config ~/dory2/sd1/dest_filter.json --tasks $D/$T \
    --repeats 1 --seed-base 42 --aether-bin $G --aether-bin-sha256 $GSHA --allow-skew --keep-loaded --resume \
    --output-json $D/$O $A --text-summary >> $LOG 2>&1
  rc=$?; [ $rc -ne 3 ] && break; sleep 60
done
log "PHASE_EXIT $rc"
