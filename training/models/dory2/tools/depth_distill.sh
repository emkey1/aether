#!/bin/bash
# Depth distillation rounds: sample answers from the current model at loops 1, 2 and 3 (vLLM fork),
# train one pass over them (depth_distill.py), repeat. Re-running resumes: finished samples and
# rounds are skipped, a cut round runs again from its start.
#   depth_distill.sh NAME START_MODEL PROMPTS
# Paths are as both containers see them (WORK is mounted at /work, this port at /work/port/dory2).
# SEED drives the sampled answers, their order and the LoRA's start; the held answers always use the
# default seed, so runs measure their KL on the same text.
# ENGINE is a running container with the vLLM fork; IMAGE is the training image.
set -u
NAME=$1 START=$2 PROMPTS=$3
WORK=${WORK:-$HOME/dory2} ENGINE=${ENGINE:-dory2-vllm} IMAGE=${IMAGE:?set IMAGE to the training image}
ROUNDS=${ROUNDS:-6} COUNT=${COUNT:-480} ACCUM=${ACCUM:-8} LR=${LR:-5e-5} SEED=${SEED:-3407} EXTRA=${EXTRA:-}
R=/work/runs/$NAME; H=$WORK/runs/$NAME-samples; C=/work/runs/$NAME-samples; LOG=$WORK/$NAME.log
mkdir -p "$H"
log() { echo "[$(date -u +%Y-%m-%dT%H:%M:%SZ)] $*" >> "$LOG"; }
sample() { # tag round loops model
  local out=$1-loops$3.jsonl seed=$SEED
  [ "$1" = held ] && seed=3407
  [ -s "$H/$out" ] && return 0
  docker exec -e HF_HUB_OFFLINE=1 "$ENGINE" python3 /work/port/dory2/tools/depth_sample.py "$4" --prompts "$PROMPTS" \
    --round "$2" --count "$COUNT" --loops "$3" --seed "$seed" --output "$C/$out" > "$H/$1-loops$3.log" 2>&1
  [ -s "$H/$out" ] || { log "FAIL sampling $out: $(tail -1 "$H/$1-loops$3.log")"; exit 1; }
  log "$(grep SAMPLED "$H/$1-loops$3.log")"
}
STEPS=$(( ROUNDS * ((COUNT + ACCUM - 1) / ACCUM) ))
log "start $NAME: $ROUNDS rounds of $COUNT answers, $STEPS steps, lr $LR, seed $SEED $EXTRA"
for k in 1 2 3; do sample held -1 $k "$START"; done
for r in $(seq 0 $((ROUNDS - 1))); do
  [ -s "$WORK/runs/$NAME/round-$r/state.json" ] && continue
  M=$R/merged; [ "$r" = 0 ] && M=$START
  for k in 1 2 3; do sample "round$r" "$r" $k "$M"; done
  docker run --rm --name "$NAME-train" --gpus all --ipc=host --network host ${MODELS:+-v "$MODELS:/models:ro"} \
    -v "$WORK:/work" -w /work/port -e PYTHONUNBUFFERED=1 -e HF_HUB_OFFLINE=1 --entrypoint python3 "$IMAGE" \
    dory2/tools/depth_distill.py "$START" --round "$r" --total-steps "$STEPS" --grad-accum "$ACCUM" --learning-rate "$LR" --seed "$SEED" \
    --samples "$C/round$r-loops1.jsonl" "$C/round$r-loops2.jsonl" "$C/round$r-loops3.jsonl" \
    --held "$C/held-loops1.jsonl" "$C/held-loops2.jsonl" "$C/held-loops3.jsonl" \
    --output-dir "$R" $EXTRA >> "$LOG" 2>&1
  rc=$?
  [ $rc = 0 ] || { log "FAIL round $r exit $rc"; exit $rc; }
done
log "DISTILL_DONE"
