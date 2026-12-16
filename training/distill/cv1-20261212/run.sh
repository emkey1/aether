#!/bin/bash
# cv1-20261212, the solve on the scoring Mac, as fl12-20261212/run.sh: the guided untrained Qwen3.8-27B, then the open
# lane on what the 27B did not solve with the task's feature, both with two repairs, graded by the 1.2 release binary.
# The card is the 1.2 medium guide, fl12's forms_1_2.md (write the 1.2 way) and this batch's coverage_note.md. It
# stops at aether.json: provenance, harvest and check_pairs follow, and no dataset or training.
# The solvers answer tasks_asked.json: the frozen tasks with COVERAGE_ASK's line for par_split, record_methods and
# contracts (the pilot's 27B answered those exactly without the feature). Harvest with --from asked.
#   bash training/distill/cv1-20261212/run.sh
#   ONLY=open bash training/distill/cv1-20261212/run.sh   # the open lane on every frozen task, no Ollama
# DEST_DIR holds the two private destination files (endpoints): dest_base_guided_m5.json and dest_mimo_guided.json.
# Re-run to continue: each stage has a .done marker.
set -u
export PATH=/opt/homebrew/bin:/usr/local/bin:$PATH
B=${BATCH:-cv1-20261212}   # cv1b-20261212/run.sh runs this script with BATCH=cv1b-20261212
SRC=$(cd "$(dirname "$0")/../../.." && pwd)
D=$SRC/training/distill/$B
M=$SRC/training/distill/fl12-20261212/merge_solvers.py   # the pilot's merge script
DEST_DIR=${DEST_DIR:-$HOME/aether-models/fl12}
G=${AETHER_GRADER:-$HOME/aether-models/fl12/grader/aether-1.2-macos-arm64/bin/aether}
GSHA_WANT=bcce2e8e0d84f8af849fcfd8678386aa48935928ff75ba9d02e18d462783c341
GUIDE_SHA=71be69d029587a7d7ecee0fda11269c89efbacb55e332ae8fc55ce6abb534b2f   # docs/aether_for_llms_medium_contexts.md at 1.2
CARD=$D/card.md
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
$PY tools/aether_distill.py "$B" ask >> "$LOG" 2>&1 || finish "FAILED the ask stage" 2
TASKS=$D/tasks_asked.json
export MERGE_TASKS=tasks_asked.json   # merge_solvers.py reads the same task file
ONLY=${ONLY:-}
DESTS="dest_base_guided_m5.json dest_mimo_guided.json"
[ "$ONLY" = open ] && DESTS=dest_mimo_guided.json
for f in $DESTS; do
  [ -f "$D/$f" ] || cp "$DEST_DIR/$f" "$D/$f" || finish "FAILED no $f in $DEST_DIR" 2
done
git show 1.2:docs/aether_for_llms_medium_contexts.md > "$D/medium_guide_1.2.md"
[ "$(shasum -a 256 "$D/medium_guide_1.2.md" | cut -d' ' -f1)" = "$GUIDE_SHA" ] || finish "FAILED the guide is not the 1.2 medium guide" 2
cat "$D/medium_guide_1.2.md" "$SRC/training/distill/fl12-20261212/forms_1_2.md" \
  "$SRC/training/distill/cv1-20261212/coverage_note.md" > "$CARD"
CARD_SHA=$(shasum -a 256 "$CARD" | cut -d' ' -f1)
log "clone at $(git rev-parse --short HEAD); card sha256 $CARD_SHA; $(wc -c < "$CARD") bytes"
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
    retry bench "$D/dest_mimo_guided.json" "$TASKS" "$D/aether_open.json" \
      --doc "card=$CARD" --docs card --repair-attempts 2 >> "$D/aether_open.log" 2>&1 || finish "FAILED aether_open; re-run to resume" 1
    check "$D/aether_open.json" || finish "FAILED aether_open report check" 1
    touch "$D/aether_open.done"
  fi
  $PY "$M" alone "$D" aether_open.json | tee -a "$LOG"
  finish "OPEN DONE: aether_open.json; next the 27B on the scoring Mac (run.sh without ONLY)" 0
fi
if [ ! -f "$D/aether_base.done" ]; then
  log "--- aether_base: guided Qwen3.8-27B"
  ( . "$SRC/tools/ollama_guard.sh" "$BASE_MODEL"
    retry bench "$D/dest_base_guided_m5.json" "$TASKS" "$D/aether_base.json" \
      --doc "card=$CARD" --docs card --repair-attempts 2 >> "$D/aether_base.log" 2>&1
    rc=$?; ollama stop "$BASE_MODEL" >> "$D/aether_base.log" 2>&1; exit $rc ) \
    || finish "FAILED aether_base; re-run to resume" 1
  check "$D/aether_base.json" || finish "FAILED aether_base report check" 1
  touch "$D/aether_base.done"
fi
if [ ! -f "$D/aether_open.done" ]; then
  $PY "$M" left "$D" | tee -a "$LOG"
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
$PY "$M" merge "$D" | tee -a "$LOG"
finish "SOLVE DONE: aether.json written; next provenance, harvest and check_pairs" 0
