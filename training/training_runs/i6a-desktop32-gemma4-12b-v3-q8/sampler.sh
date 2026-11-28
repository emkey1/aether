#!/bin/bash
# The fit test's sampler (results/decisions/q28_fit_test_2026-11-28.md): one CSV row every 5 seconds until killed.
#   bash sampler.sh OUT.csv OLLAMA_BIN
# Columns: UTC time, epoch, the Ollama runner PIDs and their summed RSS (KiB), the `ollama ps` line for the model,
# swap used (MiB), the swap-out counter, the memory-pressure level (1 normal, 2 warning, 4 critical), and the
# active, wired and compressor page counts with the page size.
OUT=$1
OLLAMA=$2
PAGE=$(sysctl -n hw.pagesize)
[ -s "$OUT" ] || echo "utc,epoch,runner_pids,runner_rss_kib,ollama_ps,swap_used_mib,swapouts,pressure,active_pages,wired_pages,compressed_pages,page_size" > "$OUT"
while :; do
  NOW=$(date -u +%Y-%m-%dT%H:%M:%SZ); EPOCH=$(date +%s)
  RUN=$(ps -axo pid=,rss=,args= | awk '/[o]llama runner/ {p = p (p ? " " : "") $1; r += $2} END {print p "," r + 0}')
  PSLINE=$("$OLLAMA" ps 2>/dev/null | awk 'NR > 1 {$1 = $1; print; exit}' | tr ',' ';')
  SWAP=$(sysctl -n vm.swapusage | awk '{for (i = 1; i <= NF; i++) if ($i == "used") {v = $(i + 2); sub(/M/, "", v); print v}}')
  VM=$(vm_stat | awk -F: '
    /^Swapouts/ {gsub(/[ .]/, "", $2); so = $2}
    /^Pages active/ {gsub(/[ .]/, "", $2); a = $2}
    /^Pages wired down/ {gsub(/[ .]/, "", $2); w = $2}
    /^Pages occupied by compressor/ {gsub(/[ .]/, "", $2); c = $2}
    END {print so "," a "," w "," c}')
  SO=${VM%%,*}; REST=${VM#*,}
  PRESSURE=$(sysctl -n kern.memorystatus_vm_pressure_level)
  echo "$NOW,$EPOCH,$RUN,\"$PSLINE\",$SWAP,$SO,$PRESSURE,$REST,$PAGE" >> "$OUT"
  sleep 5
done
