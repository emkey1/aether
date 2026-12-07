#!/bin/bash
# Baseline of the production Qwen3.8-Flash-Next (NVIDIA FP4-Local on host-c, through T'Ra target host-e_proxy_qwen38),
# before an Aether fine-tune. Owner approved 2026-12-07 ("Yes, start"); owner the same day: test with the current dev 1.2
# (main 0e6a7f2, language 2026-12-07-13), since 1.2 only fixes bugs from here. Grader and guides from that tree.
# Units, in order (each suite is its own resumable file with a .done marker):
#   U1 nothink, no guide, 126 tasks, 2 repairs  -- the condition the fine-tune will be scored in
#   U2 nothink, medium guide, 126 tasks, 2 repairs
#   U3 nothink, no guide, 1,026 fresh tasks (fv3 frozen), first attempt only
#   U4 thinking at medium effort, medium guide, 126 tasks, 2 repairs -- a ceiling reference
# U3 was capped at its first 200 tasks (owner 2026-12-07, "Yes, stop at 200"; cap-u3.sh wrote the .capped file).
# Re-run to resume. results/STOP stops it before the next suite. status.log ends with FINISHED.
set -u
W=$HOME/q38-baseline-20261207; A=$HOME/aether-dev-0e6a7f2fed6c; R=$W/results-dev-0e6a7f2; mkdir -p "$R/logs"
PY=/Library/Frameworks/Python.framework/Versions/3.13/bin/python3
G=$A/build/aether; SHA=$(shasum -a 256 "$G" | cut -c1-64)
LOG=$R/status.log; note() { echo "$(date -u +%FT%TZ) $*" >> "$LOG"; }
SUITES="v2_pos hard_v2 hard_nontoon cs frontier frontier_algo frontier_spec sealed_toon"
FRESH=$A/training/distill/fv3-20261105/tasks_frozen.json
verdict() { "$PY" - "$1" "$2" <<'PYEOF'
import json, sys
d = json.load(open(sys.argv[1])); want = len(json.load(open(sys.argv[2]))["tasks"])
vs = (d.get("destinations") or [{}])[0].get("variants") or []
if len(vs) != 1: print("SHORT %d variants" % len(vs)); raise SystemExit
res = vs[0].get("results") or []
bad = sum(1 for c in res if c.get("infra_failed") or ((c.get("attempts") or [c])[0]).get("infra_failed"))
if len(res) != want or bad: print("SHORT %d/%d cases, %d unmeasured" % (len(res), want, bad)); raise SystemExit
s = vs[0].get("summary") or {}
print("ACCEPT fa=%s fx=%s of %d" % (s.get("first_attempt_exact"), s.get("final_exact"), want))
PYEOF
}
suite() { # NAME DEST DOCS TASKS REPAIRS
  local name=$1 dest=$2 docs=$3 tasks=$4 rep=$5 out=$R/$1.json try v
  { [ -f "$out.done" ] || [ -f "$out.capped" ]; } && return 0   # .capped: stopped early on the owner's word
  for try in 1 2 3; do
    [ -e "$R/STOP" ] && { note "[stop] STOP file present; not starting $name"; exit 0; }
    note "[run ] $name (try $try)"
    (cd "$A" && AETHER_BENCH_WORKERS=2 "$PY" tools/aether_doc_bench.py --tasks "$tasks" \
       --destinations-config "$W/destinations.json" --destination "$dest" --docs "$docs" \
       --repeats 1 --repair-attempts "$rep" --seed-base 42 --aether-bin "$G" --aether-root "$A" \
       --aether-bin-sha256 "$SHA" --allow-skew --keep-loaded --resume --output-json "$out" \
       --text-summary --progress >> "$R/logs/$name.log" 2>&1)
    v=$(verdict "$out" "$tasks" 2>&1 | tail -1)
    case "$v" in ACCEPT*) touch "$out.done"; note "[done] $name ${v#ACCEPT }"; return 0 ;; esac
    note "[short] $name: $v"; sleep 60
  done
  note "[fail] $name stayed short after 3 tries"
}
note "=== pass start; grader $($G --version | head -1) sha256 $SHA"
for S in $SUITES; do suite "U1_nothink_none__$S" q38-fp4local-nothink none "$A/bench/tasks_$S.json" 2; done
for S in $SUITES; do suite "U2_nothink_medium__$S" q38-fp4local-nothink medium "$A/bench/tasks_$S.json" 2; done
suite "U3_nothink_none__fresh1026" q38-fp4local-nothink none "$FRESH" 0
for S in $SUITES; do suite "U4_thinkmed_medium__$S" q38-fp4local-think-medium medium "$A/bench/tasks_$S.json" 2; done
note "FINISHED"
