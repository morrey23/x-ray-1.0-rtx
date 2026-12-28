#!/bin/bash
# hang.sh [section rope load] : a load over a man on the arena, its rope is shot through. Pictures hang_1..5 in shots
cd "$(dirname "$0")"; export MCP_PORT=3739 COOL=yes MODE=1280x720 FULL=off FPS=50 MINUTES=3; M="node ../../../game/mcp.js"; D=$(pwd -W); mkdir -p shots
R=$(KEEP=1 bash cover.sh arena | head -1); echo "$R"; [ "$R" = ready ] || { bash cover.sh back; exit 1; }
c() { timeout 8 $M console "$1" >/dev/null 2>&1; sleep 0.2; }
shot() { f=$(timeout 8 $M screenshot 2>/dev/null | tail -n 1); [ -f "$f" ] && mv "$f" "shots/hang_$1.jpg"; }
for x in "g_god on" "run_string dofile([[$D/fight.lua]]) dofile([[$D/arena.lua]]) dofile([[$D/polygon.lua]]) dofile([[$D/hang.lua]])" "run_string level.disable_input()" "run_string hang.go('${1:-probe_krane_01}', '${2:-bone02}', '${3:-bone04}')"; do c "$x"; done
for i in $(seq 1 20); do timeout 5 $M log lines=1 filter=HANG 2>/dev/null | grep -q "into the load" && break; sleep 0.2; done; for k in 1 2 3 4 5; do shot $k; done
for i in $(seq 1 15); do timeout 5 $M log lines=1 filter=HANG 2>/dev/null | grep -q " end" && break; sleep 1; done
c flush; L=$(ls -t ../../../game/_cover_/logs/*.log | grep -v lua | head -n 1); grep -aE "HANG|FATAL|RUNTIME|hang.lua" "$L" | sed 's/.*HANG //' | cut -c1-150; timeout 10 $M console quit >/dev/null 2>&1; while ps -W | grep -qi xrEngine; do sleep 1; done; bash cover.sh back; echo "hang done $(date +%T)"
