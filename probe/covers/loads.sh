#!/bin/bash
# loads.sh [levels...] : to every load on a rope of these levels. Pictures load_<level>_<n> in shots
cd "$(dirname "$0")"; export MCP_PORT=3739 COOL=yes MODE=1280x720 FULL=off FPS=45 MINUTES=9; M="node ../../../game/mcp.js"; D=$(pwd -W); mkdir -p shots; rm -f shots/load_*.jpg
R=$(KEEP=1 bash cover.sh new | head -1); echo "$R"; [ "$R" = ready ] || { bash cover.sh back; exit 1; }
c() { timeout 8 $M console "$1" >/dev/null 2>&1; sleep 0.3; }
said() { for i in $(seq 1 12); do timeout 5 $M log lines=1 filter=LOADS 2>/dev/null | grep -qE "$1" && break; sleep 0.7; done; }
c "g_god on"; for l in ${@:-l02_garbage}; do c "jump_to_level $l"; ok=; for i in $(seq 1 80); do sleep 1; timeout 5 $M statistic 2>/dev/null | grep -q "level: $l" && { ok=1; break; }; ps -W | grep -qi xrEngine || break; done; [ $ok ] || { echo "$l did not open"; break; }; sleep 5
	c "g_god on"; c "run_string dofile([[$D/loads.lua]])"; c "run_string level.disable_input()"; c "run_string loads.find()"; said "hang"; n=$(timeout 5 $M log lines=1 filter=LOADS | grep -oE "[0-9]+ hang" | cut -d' ' -f1)
	for k in $(seq 1 ${n:-0}); do c "run_string loads.go($k)"; said "load $k"; f=$(timeout 8 $M screenshot 2>/dev/null | tail -n 1); [ -f "$f" ] && mv "$f" "shots/load_${l}_$k.jpg"; done
	[ "${n:-0}" -gt 0 ] && { c "run_string loads.tear($n)"; said "torn"; f=$(timeout 8 $M screenshot 2>/dev/null | tail -n 1); [ -f "$f" ] && mv "$f" "shots/load_${l}_torn.jpg"; }; done
c flush; L=$(ls -t ../../../game/_cover_/logs/*.log | grep -v lua | head -n 1); grep -aE "LOADS|FATAL|RUNTIME|loads.lua|hanging_loads" "$L" | sed 's/.*LOADS //' | grep -v loaded | cut -c1-170; timeout 10 $M console quit >/dev/null 2>&1; while ps -W | grep -qi xrEngine; do sleep 1; done; bash cover.sh back; echo "loads done $(date +%T)"
