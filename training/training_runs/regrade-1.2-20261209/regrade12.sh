#!/bin/bash
# Re-score an existing fine-tune on this Mac's Ollama, without a guide, on the 1.2 grader and then, as a same-day
# control, on the 1.0 release grader: the same model, server, harness, prompts and seeds; only the grader differs.
# usage: regrade12.sh TAG   (Ollama model aether-TAG-32k must exist). Resumable: --resume and .done markers.
#
# The reading, fixed before the run (2026-12-09): the measure is tasks solved after repair, of 126, grader 1.2 minus
# grader 1.0, paired by task, with a two-sided sign test on the tasks that differ. p < 0.05 with 1.2 ahead is a gain
# from the grader (its diagnostics and the language changes since 1.0); anything else is no readable difference.
# First tries are reported beside it, with how many first programs are the same text in both passes: at T=0 they
# should be, and where they are not the two passes are not the same experiment for that task.
#
# Guards (added 2026-12-09 after this Mac ran its battery down mid-pass): the pass runs only on a charger of 60 W or
# more with the battery at 10% or more, and with at least 8% of memory free. When either fails, the harness is stopped, the model
# is unloaded, and the suite resumes (--resume) once the Mac is on mains at 12% or more.
set -u
export PATH=/opt/homebrew/bin:/usr/local/bin:$PATH
TAG=$1
SRC=$HOME/aether-models/src-1.2
OUT=$HOME/aether-models/regrade12_$TAG; mkdir -p "$OUT"
LOG=$OUT/score.log
log() { echo "[$(date -u +%Y-%m-%dT%H:%M:%SZ)] $*" >> "$LOG"; }
cd "$SRC" || exit 2
ollama show "aether-$TAG-32k" > /dev/null 2>&1 || { echo "no Ollama model aether-$TAG-32k; refusing to score" >&2; exit 3; }
. ~/aether-models/ollama_guard.sh "aether-$TAG-32k"
# caffeinate is held per suite (below), not for the whole script: while the pass waits for a charger the Mac may sleep.
cat > "$OUT/dest.json" <<JSON
{"destinations": [{"id": "$TAG-aether-host-d-ollama", "type": "openai_chat_completions",
  "base_url": "http://localhost:11434/v1", "api_key": "", "model": "aether-$TAG-32k",
  "temperature": 0, "max_output_tokens": 8192, "prompt_context_limit": 32768, "request_timeout_seconds": 900,
  "request_max_retries": 2, "retry_backoff_seconds": 5, "cooldown_seconds": 0,
  "extra_body": {"reasoning_effort": "none"}}]}
JSON
complete() { # report tasks-file
  python3 - "$1" "$2" <<'PY'
import json, sys
s = json.load(open(sys.argv[1]))["destinations"][0]["variants"][0]["summary"]
n = len(json.load(open(sys.argv[2]))["tasks"])
sys.exit(0 if s.get("total_cases") == n and not s.get("infra_failed") else 1)
PY
}
charge() { pmset -g batt | grep -oE '[0-9]+%' | head -1 | tr -d '%'; }
adapter_w() { pmset -g ac 2>/dev/null | sed -n 's/.*Wattage = *\([0-9]*\)W.*/\1/p' | head -1; }
# "AC Power" alone is not enough: a data cable from another computer counts as AC at about 8 W while the battery drains.
on_ac() { local w; w=$(adapter_w); pmset -g batt | head -1 | grep -q "'AC Power'" && [ -n "$w" ] && [ "$w" -ge 60 ]; }
mem_free() { memory_pressure 2>/dev/null | sed -n 's/.*free percentage: *\([0-9]*\)%.*/\1/p' | tail -1; }
power_state() { echo "$(on_ac && echo mains || echo 'no charger') $(adapter_w)W, battery $(charge)%, memory free $(mem_free)%"; }
guard_trip() { # prints the reason and returns 0 when the pass must stop
  local c m; c=$(charge); m=$(mem_free)
  on_ac || { echo "no charger (source $(adapter_w)W), battery at ${c}%"; return 0; }
  [ -n "$c" ] && [ "$c" -lt 10 ] && { echo "battery at ${c}% on mains"; return 0; }
  [ -n "$m" ] && [ "$m" -lt 8 ] && { echo "memory free ${m}%"; return 0; }
  return 1
}
wait_power() { # block until on mains with the battery at 12% or more and 15% of memory free
  local c m said=0
  while :; do
    c=$(charge); m=$(mem_free)
    if on_ac && { [ -z "$c" ] || [ "$c" -ge 12 ]; } && { [ -z "$m" ] || [ "$m" -ge 15 ]; }; then
      [ $said = 1 ] && log "clear again ($(power_state)); resuming"
      return 0
    fi
    [ $said = 0 ] && { log "PAUSED: $(power_state); waiting for mains at 12% or more and 15% of memory free"; said=1; }
    sleep 30
  done
}
pass() { # label grader version
  local L=$1 G=$2 WANT=$3 SHA S rc H W why
  [ -x "$G" ] || { log "ABORT $L: grader missing"; return 2; }
  case "$($G --version 2>&1 | head -1)" in *"$WANT"*) ;; *) log "ABORT $L: grader is not $WANT"; return 2 ;; esac
  SHA=$(shasum -a 256 "$G" | cut -d' ' -f1)
  mkdir -p "$OUT/$L"
  log "=== $L: grader $($G --version | head -1) sha256 $SHA; harness $(git rev-parse --short HEAD); ollama $(ollama --version 2>&1 | head -1)"
  for S in v2_pos hard_v2 hard_nontoon cs frontier frontier_algo frontier_spec sealed_toon; do
    [ -f "$OUT/$L/aether__$S.done" ] && continue
    while :; do
      wait_power
      log "--- $L $S ($(power_state))"
      rm -f "$OUT/.guard_stop"
      python3 -u tools/aether_doc_bench.py --destinations-config "$OUT/dest.json" --tasks bench/tasks_$S.json \
        --docs none --repeats 1 --repair-attempts 2 --seed-base 42 --aether-bin "$G" --aether-bin-sha256 "$SHA" \
        --allow-skew --keep-loaded --resume --output-json "$OUT/$L/aether__$S.json" --text-summary >> "$LOG" 2>&1 &
      H=$!
      caffeinate -i -w $H &
      ( while kill -0 $H 2>/dev/null; do
          why=$(guard_trip) && { touch "$OUT/.guard_stop"; log "GUARD: $why; stopping the harness"; kill $H 2>/dev/null; break; }
          sleep 20
        done ) &
      W=$!
      wait $H; rc=$?
      kill $W 2>/dev/null; wait $W 2>/dev/null
      [ -f "$OUT/.guard_stop" ] || break
      rm -f "$OUT/.guard_stop"; ollama stop "aether-$TAG-32k" > /dev/null 2>&1; sleep 30
    done
    if [ $rc -eq 0 ] && complete "$OUT/$L/aether__$S.json" bench/tasks_$S.json; then touch "$OUT/$L/aether__$S.done"; log "$L $S done"
    else log "$L $S INCOMPLETE (exit $rc)"; fi
  done
}
pass g12 "$SRC/build/aether" 2026-12-08-11
pass g10 "$HOME/aether-models/gemma4-12b-v2-q8/grader/aether-1.0-macos-arm64/bin/aether" 2026-10-30-1
N=$(ls "$OUT"/g12/*.done "$OUT"/g10/*.done 2>/dev/null | wc -l | tr -d ' ')
log "pass finished: $N of 16 suite reports complete"
[ "$N" = 16 ] && touch "$OUT/ALL.done"
