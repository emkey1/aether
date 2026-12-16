#!/bin/bash
# fl12-20261212, the solve on the scoring Mac: the guided untrained Qwen3.8-27B under the Mac's one-model lock, then the
# open lane with the same guide on what the 27B did not solve with the task's form, both with two repairs, graded by the
# 1.2 release binary. The guide is the 1.2 medium guide with forms_1_2.md appended. It stops at aether.json: harvest
# (after provenance) and check_pairs follow, and no dataset or training.
# Run from a clone at this batch's commit, with tasks_frozen.json in the batch folder:
#   bash training/distill/fl12-20261212/run.sh
#   ONLY=open bash training/distill/fl12-20261212/run.sh   # the open lane on every frozen task, no Ollama
# The pilot ran ONLY=open first (on the proxy host, owner 2026-12-12, while the scoring Mac was busy), then this
# script without ONLY on the scoring Mac with aether_open.json and aether_open.done copied in: the 27B then solves
# every task, the open-lane stage is skipped, and the merge prefers the 27B's kept program.
# DEST_DIR holds the two private destination files (endpoints): dest_base_guided_m5.json and dest_mimo_guided.json.
# Re-run to continue: each stage has a .done marker.
set -u
export PATH=/opt/homebrew/bin:/usr/local/bin:$PATH
B=fl12-20261212
SRC=$(cd "$(dirname "$0")/../../.." && pwd)
D=$SRC/training/distill/$B
DEST_DIR=${DEST_DIR:-$HOME/aether-models/fl12}
G=${AETHER_GRADER:-$HOME/aether-models/fl12/grader/aether-1.2-macos-arm64/bin/aether}
GSHA_WANT=bcce2e8e0d84f8af849fcfd8678386aa48935928ff75ba9d02e18d462783c341
GUIDE_SHA=71be69d029587a7d7ecee0fda11269c89efbacb55e332ae8fc55ce6abb534b2f   # docs/aether_for_llms_medium_contexts.md at 1.2
CARD=$D/card_1.2_forms.md
BASE_MODEL=aether-qwen38-27b-base-32k
PY=${PYTHON:-python3}
LOG=$D/driver.log
log() { echo "[$(date -u +%Y-%m-%dT%H:%M:%SZ)] $*" | tee -a "$LOG"; }
finish() { log "$1"; echo "$1" > "$D/finished"; exit "$2"; }
rm -f "$D/finished"
cd "$SRC" || finish "FAILED no clone" 2
GSHA=$(shasum -a 256 "$G" | cut -d' ' -f1)
[ "$GSHA" = "$GSHA_WANT" ] || finish "FAILED the grader is not the 1.2 macOS release binary" 2
[ -f "$D/tasks_frozen.json" ] || finish "FAILED no tasks_frozen.json in $D" 2
ONLY=${ONLY:-}
DESTS="dest_base_guided_m5.json dest_mimo_guided.json"
[ "$ONLY" = open ] && DESTS=dest_mimo_guided.json
for f in $DESTS; do
  [ -f "$D/$f" ] || cp "$DEST_DIR/$f" "$D/$f" || finish "FAILED no $f in $DEST_DIR" 2
done
git show 1.2:docs/aether_for_llms_medium_contexts.md > "$D/medium_guide_1.2.md"
[ "$(shasum -a 256 "$D/medium_guide_1.2.md" | cut -d' ' -f1)" = "$GUIDE_SHA" ] || finish "FAILED the guide is not the 1.2 medium guide" 2
cat "$D/medium_guide_1.2.md" "$D/forms_1_2.md" > "$CARD"
CARD_SHA=$(shasum -a 256 "$CARD" | cut -d' ' -f1)
log "clone at $(git rev-parse --short HEAD); guide+forms sha256 $CARD_SHA; $(wc -c < "$CARD") bytes"
bench() {  # destinations tasks report [extra...]
  local dest=$1 tasks=$2 report=$3; shift 3
  $PY -u tools/aether_doc_bench.py --destinations-config "$dest" --tasks "$tasks" --repeats 1 --seed-base 42 \
    --aether-bin "$G" --aether-bin-sha256 "$GSHA" --allow-skew --keep-loaded --resume --output-json "$report" \
    "$@" --text-summary
}
retry() {  # the harness exits 3 when a case failed in the infrastructure; --resume re-runs only those
  local n rc
  for n in 1 2 3; do "$@"; rc=$?; [ $rc -ne 3 ] && return $rc; log "infra failures (try $n), resuming"; sleep 60; done
  return $rc
}
check() {  # report: the guide is this batch's card and every case was measured
  $PY tools/check_bench_report.py "$1" --complete --guide "card=$CARD_SHA" --leak thinking --leak "<think" | tee -a "$LOG"
  return "${PIPESTATUS[0]}"
}

if [ "$ONLY" = open ]; then
  if [ ! -f "$D/aether_open.done" ]; then
    log "--- aether_open: the open lane with the guide on every frozen task"
    retry bench "$D/dest_mimo_guided.json" "$D/tasks_frozen.json" "$D/aether_open.json" \
      --doc "card=$CARD" --docs card --repair-attempts 2 >> "$D/aether_open.log" 2>&1 || finish "FAILED aether_open; re-run to resume" 1
    check "$D/aether_open.json" || finish "FAILED aether_open report check" 1
    touch "$D/aether_open.done"
  fi
  $PY "$D/merge_solvers.py" alone "$D" aether_open.json | tee -a "$LOG"
  finish "OPEN DONE: aether_open.json; next the 27B on the scoring Mac (run.sh without ONLY)" 0
fi
if [ ! -f "$D/aether_base.done" ]; then
  log "--- aether_base: guided Qwen3.8-27B"
  ( . "$SRC/tools/ollama_guard.sh" "$BASE_MODEL"
    retry bench "$D/dest_base_guided_m5.json" "$D/tasks_frozen.json" "$D/aether_base.json" \
      --doc "card=$CARD" --docs card --repair-attempts 2 >> "$D/aether_base.log" 2>&1
    rc=$?; ollama stop "$BASE_MODEL" >> "$D/aether_base.log" 2>&1; exit $rc ) \
    || finish "FAILED aether_base; re-run to resume" 1
  check "$D/aether_base.json" || finish "FAILED aether_base report check" 1
  touch "$D/aether_base.done"
fi
if [ ! -f "$D/aether_open.done" ]; then
  $PY "$D/merge_solvers.py" left "$D" | tee -a "$LOG"
  if [ "$($PY -c 'import json,sys;print(len(json.load(open(sys.argv[1]))["tasks"]))' "$D/tasks_left.json")" -gt 0 ]; then
    log "--- aether_open: the open lane with the guide on what the 27B left"
    retry bench "$D/dest_mimo_guided.json" "$D/tasks_left.json" "$D/aether_open.json" \
      --doc "card=$CARD" --docs card --repair-attempts 2 >> "$D/aether_open.log" 2>&1 || finish "FAILED aether_open; re-run to resume" 1
    check "$D/aether_open.json" || finish "FAILED aether_open report check" 1
  else
    $PY -c 'import json,sys;r=json.load(open(sys.argv[1]));r["destinations"][0]["variants"][0]["results"]=[];json.dump(r,open(sys.argv[2],"w"))' \
      "$D/aether_base.json" "$D/aether_open.json"
  fi
  touch "$D/aether_open.done"
fi
$PY "$D/merge_solvers.py" merge "$D" | tee -a "$LOG"
finish "SOLVE DONE: aether.json written; next provenance, harvest and check_pairs" 0
