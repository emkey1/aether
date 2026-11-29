#!/bin/bash
# One CSV row every 5 seconds until killed: the runner children of one Ollama server, their RSS and their true
# footprint (footprint(1), Metal buffers included), the IOAccelerator part of it, the `ollama ps` line, swap
# and memory pressure. Writes GUARD (and the driver stops at the next suite) when swap passes 1 GiB, pressure
# leaves normal, or the runner passes 64 GiB; kills the server outright past 2 GiB of swap or 80 GiB.
#   bash sampler2.sh OUT.csv OLLAMA_BIN SERVE_PID GUARD_FILE
OUT=$1; OLLAMA=$2; SERVE=$3; GUARD=$4
TMP=$(mktemp -d)
[ -s "$OUT" ] || echo "utc,epoch,runner_pids,runner_rss_kib,runner_footprint_b,runner_ioaccel_dirty_b,ollama_ps,swap_used_mib,pressure" > "$OUT"
while :; do
  NOW=$(date -u +%Y-%m-%dT%H:%M:%SZ); EPOCH=$(date +%s)
  PIDS=$(pgrep -P "$SERVE" | tr '\n' ' ')
  RSS=0; FP=0; IOA=0
  if [ -n "$PIDS" ]; then
    RSS=$(ps -o rss= -p "$(echo $PIDS | tr ' ' ',')" | awk '{s += $1} END {print s + 0}')
    ARGS=""; for P in $PIDS; do ARGS="$ARGS -p $P"; done
    if footprint $ARGS -j "$TMP/f.json" > /dev/null 2>&1; then
      read -r FP IOA < <(python3 -I -c '
import json, sys
d = json.load(open(sys.argv[1]))
fp = ioa = 0
for p in d.get("processes", []):
    fp += p.get("footprint", 0)
    for name, c in (p.get("categories") or {}).items():
        if name.startswith("IOAccelerator"):
            ioa += c.get("dirty", 0) if isinstance(c, dict) else 0
print(fp, ioa)' "$TMP/f.json")
    fi
  fi
  PSLINE=$("$OLLAMA" ps 2>/dev/null | awk 'NR > 1 {$1 = $1; print; exit}' | tr ',' ';')
  SWAP=$(sysctl -n vm.swapusage | awk '{for (i = 1; i <= NF; i++) if ($i == "used") {v = $(i + 2); sub(/M/, "", v); print v}}')
  PRESSURE=$(sysctl -n kern.memorystatus_vm_pressure_level)
  echo "$NOW,$EPOCH,${PIDS% },$RSS,${FP:-0},${IOA:-0},\"$PSLINE\",$SWAP,$PRESSURE" >> "$OUT"
  GIB=$(( ${FP:-0} / 1073741824 ))
  SW=${SWAP%.*}; SW=${SW:-0}
  if [ "$SW" -gt 2048 ] || [ "$GIB" -ge 80 ]; then
    echo "$NOW hard limit: swap ${SWAP} MiB, runner ${GIB} GiB; server killed" >> "$GUARD"; kill "$SERVE"; exit 0
  fi
  if [ ! -f "$GUARD" ] && { [ "$SW" -gt 1024 ] || [ "$PRESSURE" != 1 ] || [ "$GIB" -ge 64 ]; }; then
    echo "$NOW soft limit: swap ${SWAP} MiB, pressure $PRESSURE, runner ${GIB} GiB" > "$GUARD"
  fi
  sleep 5
done
