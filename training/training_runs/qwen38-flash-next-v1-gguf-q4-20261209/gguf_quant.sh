#!/bin/bash
# usage: gguf_quant.sh dry|run NAME TYPE [llama-quantize options...]   (CPU and disk only; one job at a time)
# run: quantizes inside its own tmux session, so the job does not die with the caller.
set -u
MODE=${1:?dry|run}; NAME=${2:?name}; T=${3:?type}; shift 3
L=/storage/llamacpp-20261209; S=/storage/aether-train/qwen38-flash-next-v1; R=$HOME/aether-train/qwen38-flash-next-v1
IN=$S/gguf/qwen38-flash-next-aether-v1-bf16.gguf; OUT=$S/gguf/qwen38-flash-next-aether-v1-$NAME.gguf; LOG=$R/logs/gguf_quant_$NAME.log
export LD_LIBRARY_PATH=$L/build/bin
grep -q "^CONVERTED" $R/logs/gguf_convert.log || { echo "no CONVERTED marker"; exit 1; }
if [ "$MODE" = dry ]; then
  $L/build/bin/llama-quantize --dry-run "$@" $IN $T 2>&1 | grep -E "quant size|model size|per_layer_token_embd|blk\.(0|24)\.ffn_(down|up)_exps|required fallback|error|invalid|unknown" | cut -c1-200; exit 0
fi
if docker ps --format '{{.Names}}' | grep -q -E '^aether-(train|serve|gguf|merge)' || pgrep -f '[l]lama-quantize' > /dev/null; then echo busy; exit 1; fi
[ -e $OUT ] && { echo "exists: $OUT"; exit 1; }
printf '%q ' "$@" > $R/logs/gguf_quant_$NAME.args
tmux new-session -d -s "q38-quant-$NAME" "export LD_LIBRARY_PATH=$L/build/bin; date -u +%FT%TZ > $LOG; echo \"args: $(cat $R/logs/gguf_quant_$NAME.args) type $T\" >> $LOG; $L/build/bin/llama-quantize $(cat $R/logs/gguf_quant_$NAME.args) $IN $OUT $T 20 >> $LOG 2>&1; rc=\$?; ls -la $OUT >> $LOG 2>&1; if [ \$rc -eq 0 ]; then echo \"QUANTIZED $NAME \$(date -u +%FT%TZ)\" >> $LOG; else echo \"QUANTIZE FAILED $NAME rc=\$rc \$(date -u +%FT%TZ)\" >> $LOG; fi"
sleep 5; tmux ls | grep "q38-quant"; pgrep -af '[l]lama-quantize' | cut -c1-200; tail -n 2 $LOG | cut -c1-200
