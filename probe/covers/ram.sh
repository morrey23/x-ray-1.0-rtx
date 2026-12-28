#!/bin/bash
# ram.sh [section...] : each of them runs at the player through crates and barrels. Pictures beast_<section>_1..4 in shots
cd "$(dirname "$0")"; export MCP_PORT=3739 COOL=yes MODE=1280x720 FULL=off FPS=50 MINUTES=5; M="node ../../../game/mcp.js"; D=$(pwd -W); mkdir -p shots
R=$(KEEP=1 bash cover.sh arena | head -1); echo "$R"; [ "$R" = ready ] || { bash cover.sh back; exit 1; }
c() { timeout 8 $M console "$1" >/dev/null 2>&1; sleep 0.3; }
for x in "g_god on" "run_string dofile([[$D/fight.lua]]) dofile([[$D/arena.lua]]) dofile([[$D/objects.lua]]) dofile([[$D/polygon.lua]]) dofile([[$D/ram.lua]])"; do c "$x"; done
c "run_string level.disable_input()"; for s in "${@:-gigant_normal}"; do c "run_string beasts.go('$s')"; sleep 7
	for k in 1 2 3 4; do f=$(timeout 8 $M screenshot 2>/dev/null | tail -n 1); [ -f "$f" ] && mv "$f" "shots/beast_${s}_$k.jpg"; sleep 0.5; done
	for i in $(seq 1 24); do timeout 5 $M log lines=1 filter="BEAST" 2>/dev/null | grep -q "$s : flew" && break; sleep 1; done; timeout 5 $M log lines=1 filter="BEAST" | sed 's/.*BEAST //'; done
c flush; L=$(ls -t ../../../game/_cover_/logs/*.log | grep -v lua | head -n 1); grep -aE "FATAL|RUNTIME|ram.lua" "$L" | head -n 4 | cut -c1-180; timeout 10 $M console quit >/dev/null 2>&1; while ps -W | grep -qi xrEngine; do sleep 1; done; bash cover.sh back; echo "beasts done $(date +%T)"
