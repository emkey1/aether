#!/bin/bash
# Owner 2026-12-07: "Yes, stop at 200". Let U3 (1,026 fresh tasks, no guide, first attempt) run until its
# first 200 tasks (file order) are measured, stop it, score those 200 with the harness's own summarize(),
# then restart the driver (the new run-dev.sh skips a suite with a .capped file) so U4 runs.
set -u
W=$HOME/q38-baseline-20261207; A=$HOME/aether-dev-0e6a7f2fed6c; R=$W/results-dev-0e6a7f2
PY=/Library/Frameworks/Python.framework/Versions/3.13/bin/python3
OUT=$R/U3_nothink_none__fresh1026.json; FRESH=$A/training/distill/fv3-20261105/tasks_frozen.json
LOG=$R/status.log; note() { echo "$(date -u +%FT%TZ) $*" >> "$LOG"; }
say() { echo "$(date -u +%FT%TZ) $*"; }
CAP=200
missing() { "$PY" -I - "$OUT" "$FRESH" "$CAP" <<'PYEOF'
import json, sys
d = json.load(open(sys.argv[1])); ids = [t["id"] for t in json.load(open(sys.argv[2]))["tasks"]][:int(sys.argv[3])]
have = {c.get("task_id") for c in d["destinations"][0]["variants"][0]["results"]}
print(sum(1 for i in ids if i not in have))
PYEOF
}
say "waiting for the first $CAP fresh tasks"
while :; do
  m=$(missing 2>/dev/null | tail -1)
  case "$m" in 0) break ;; ''|*[!0-9]*) say "checkpoint unreadable ($m); retrying" ;; esac
  sleep 60
done
say "first $CAP measured; stopping U3"
touch "$R/STOP"
HP=$(pgrep -f '[a]ether_doc_bench.py.*U3_nothink_none__fresh1026' | head -1)
if [ -n "$HP" ]; then
  kill -TERM "$HP" 2>/dev/null
  for i in $(seq 1 36); do kill -0 "$HP" 2>/dev/null || break; sleep 5; done
  if kill -0 "$HP" 2>/dev/null; then say "harness $HP ignored TERM for 3 min; KILL"; kill -KILL "$HP"; fi
fi
say "waiting for the driver to exit"
for i in $(seq 1 60); do pgrep -f '[r]un-dev.sh' >/dev/null || break; sleep 10; done
if pgrep -f '[r]un-dev.sh' >/dev/null; then say "driver still running after 10 min; leaving STOP in place, not restarting"; exit 1; fi
S=$("$PY" -I - "$OUT" "$FRESH" "$CAP" "$A/tools" <<'PYEOF'
import json, sys
sys.path.insert(0, sys.argv[4]); import aether_doc_bench as b
d = json.load(open(sys.argv[1])); ids = [t["id"] for t in json.load(open(sys.argv[2]))["tasks"]][:int(sys.argv[3])]
res = d["destinations"][0]["variants"][0]["results"]; first = {}
for c in res: first.setdefault(c.get("task_id"), c)
sub = [first[i] for i in ids]
s = b.summarize(sub)
out = {"capped_at": len(ids), "measured_total": len(res), "task_ids_first": ids[0], "task_ids_last": ids[-1],
       "owner": "2026-12-07: Yes, stop at 200", "summary": s}
json.dump(out, open(sys.argv[1] + ".capped", "w"), indent=2)
print("fa=%s fx=%s of %d (first %d in file order; %d measured in all; infra %d)" % (
    s.get("first_attempt_exact"), s.get("final_exact"), len(sub), len(ids), len(res), len(s.get("infra_failed_cases") or [])))
PYEOF
)
if [ ! -f "$OUT.capped" ]; then say "could not score the capped U3 ($S); leaving STOP in place"; exit 1; fi
note "[capped] U3_nothink_none__fresh1026 $S"
say "capped: $S"
rm -f "$R/STOP"
mv "$W/run-dev.sh.new" "$W/run-dev.sh"
cd "$W" && nohup /bin/bash run-dev.sh > "$W/run-dev.out" 2>&1 &
say "driver restarted for U4 (pid $!)"
