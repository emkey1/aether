#!/bin/bash
# sd1_solve.sh: one tuned server; solve the 111 filter failures (medium guide, 2 repairs), then resume the tuned full board.
set -u
C=dory2-vllm; R=~/dory2/score; B=$R/bench; D=~/dory2/sd1
G=$HOME/aether-1.2/aether-1.2-src/build/aether; GSHA=$(sha256sum $G | cut -d' ' -f1)
LOG=$D/solve.log
log() { echo "[$(date -u +%Y-%m-%dT%H:%M:%SZ)] $*" >> $LOG; }
docker exec -d $C bash -c "vllm serve /work/runs/dory2-4b-v1/merged --served-model-name tuned --host 127.0.0.1 --port 18030 \
  --hf-overrides '{\"n_recurrent_loops\": 2, \"recurrent_kv_cache_mode\": \"per_loop\"}' \
  --gpu-memory-utilization 0.5 --max-model-len 65536 --enforce-eager --no-enable-prefix-caching > /work/solve_server.log 2>&1"
trap 'docker exec $C pkill -f "vllm serve .* --port 18030 "; log "server stopped"' EXIT
for i in $(seq 1 240); do curl -s --max-time 5 http://127.0.0.1:18030/v1/models | grep -q '"tuned"' && break; sleep 5; done
log "server ready"
export AETHER_BENCH_WORKERS=8
for n in 1 2 3; do
  python3 -u $B/tools/aether_doc_bench.py --destinations-config $D/dest_filter.json --tasks $D/tasks_failed.json \
    --repeats 1 --seed-base 42 --aether-bin $G --aether-bin-sha256 $GSHA --allow-skew --keep-loaded --resume \
    --output-json $D/aether.json --docs medium --repair-attempts 2 --text-summary >> $LOG 2>&1
  rc=$?; [ $rc -ne 3 ] && break; sleep 60
done
log "SOLVE_EXIT $rc"
GRADER=$G SERVE=0 DOCS=full CTX=65536 PORT=18030 bash $B/score_board.sh $R/dory2-4b-v1-full-tuned $B tuned=unused
echo "SCORE_EXIT $?" >> $R/dory2-4b-v1-full-tuned/score.log
log "ALL_DONE"
