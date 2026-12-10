#!/bin/bash
# The base Qwen3.8-Flash-Next (the production build, through the scheduler, thinking off, T=0: the destination of the
# 2026-12-07 baseline) writes PYTHON for the benchmark's tasks, to set beside its Aether scores and the fine-tune's.
#   P1: the 126 benchmark tasks, no guide, 2 repairs, seed base 42 (the settings of the Aether passes)
#   P2: the first 200 fresh tasks (the file the fine-tune's checkpoints were scored on), first try only
# Model-written Python runs under the harness's sandbox (sandbox-exec). Resumable: --resume and .done markers.
set -u
export PATH=/opt/homebrew/bin:/usr/local/bin:$PATH
SRC=$HOME/aether-models/src-1.2; OUT=$HOME/aether-models/pybase_q38; mkdir -p "$OUT"
LOG=$OUT/score.log; log() { echo "[$(date -u +%Y-%m-%dT%H:%M:%SZ)] $*" >> "$LOG"; }
G=$SRC/build/aether; SHA=$(shasum -a 256 "$G" | cut -d' ' -f1)
cd "$SRC" || exit 2
complete() { # report tasks-file
  python3 - "$1" "$2" <<'PY'
import json, sys
v = json.load(open(sys.argv[1]))["destinations"][0]["variants"][0]
s = v.get("python_baseline_summary") or {}
t = json.load(open(sys.argv[2])); n = len(t["tasks"] if isinstance(t, dict) else t)
bad = s.get("infra_failed") or 0
print("python: %s first try, %s after repair, of %s (want %d, unmeasured %s)" % (s.get("first_attempt_exact"), s.get("final_exact"), s.get("total_cases"), n, bad))
sys.exit(0 if s.get("total_cases") == n and not bad else 1)
PY
}
unit() { # name tasks repairs
  local N=$1 T=$2 R=$3 rc
  [ -f "$OUT/$N.done" ] && return 0
  log "--- $N ($(python3 --version 2>&1))"
  AETHER_BENCH_WORKERS=2 python3 -u tools/aether_doc_bench.py --destinations-config "$OUT/destinations.json" \
    --destination q38-fp4local-nothink --tasks "$T" --python-baseline --skip-aether --allow-broken-oracle \
    --docs none --repeats 1 --repair-attempts "$R" --seed-base 42 --aether-bin "$G" --aether-bin-sha256 "$SHA" \
    --allow-skew --resume --output-json "$OUT/$N.json" --text-summary >> "$LOG" 2>&1
  rc=$?
  if [ $rc -eq 0 ] && complete "$OUT/$N.json" "$T" >> "$LOG" 2>&1; then touch "$OUT/$N.done"; log "$N done"
  else log "$N INCOMPLETE (exit $rc)"; fi
}
log "=== base model writing Python; harness $(git describe --tags --always | head -1); grader sha256 $SHA (not used for Python)"
for S in v2_pos hard_v2 hard_nontoon cs frontier frontier_algo frontier_spec sealed_toon; do unit "python__$S" "bench/tasks_$S.json" 2; done
[ -f "$OUT/fresh200.json" ] && unit "python__fresh200" "$OUT/fresh200.json" 0
log "pass finished: $(ls "$OUT"/*.done 2>/dev/null | wc -l | tr -d ' ') of 9 reports complete"
