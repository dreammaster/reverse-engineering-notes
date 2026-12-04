#!/bin/sh
# usage: tools/trace_all.sh [steps]  -- run build/roomtrace.exe on every room DLL, traces to ida/trace/
cd "$(dirname "$0")/.."
R="d:/GOG Games/Quest for Glory 5/WData/Rooms"; mkdir -p ida/trace; ok=0; fail=0
for f in "$R"/Room*.dll; do n=$(basename "$f" .dll)
  timeout 30 build/roomtrace.exe "$f" ${1:-1} > ida/trace/$n.txt 2>&1
  if grep -q "== Init done" ida/trace/$n.txt; then ok=$((ok+1)); else fail=$((fail+1)); echo "$n: $(grep -m1 EXCEPTION ida/trace/$n.txt | sed 's/.*at \([0-9a-f]*\) (access addr \(.*\))/\1 access \2/')"; fi
done 2>/dev/null
echo "ok=$ok fail=$fail"
