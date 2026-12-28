#!/bin/bash
# bang.sh [grenade] : a crate, a barrel and a chair round a grenade, how fast and how far they fly
cd "$(dirname "$0")"; export MCP_PORT=3739 COOL=yes MODE=1024x576 FULL=off FPS=50 MINUTES=3; M="node ../../../game/mcp.js"; D=$(pwd -W)
R=$(KEEP=1 bash cover.sh arena | head -1); echo "$R"; [ "$R" = ready ] || { bash cover.sh back; exit 1; }
for x in "g_god on" "run_string dofile([[$D/fight.lua]]) dofile([[$D/arena.lua]]) dofile([[$D/objects.lua]]) dofile([[$D/polygon.lua]]) dofile([[$D/bang.lua]])" "run_string level.disable_input()" "run_string bang.go('${1:-grenade_f1}')"; do timeout 8 $M console "$x" >/dev/null 2>&1; sleep 0.3; done
for i in $(seq 1 30); do timeout 5 $M log lines=1 filter=BANG 2>/dev/null | grep -q " end" && break; sleep 0.7; done
$M console flush >/dev/null 2>&1; L=$(ls -t ../../../game/_cover_/logs/*.log | grep -v lua | head -n 1); grep -aE "BANG|FATAL|RUNTIME|bang.lua" "$L" | sed 's/.*BANG //' | cut -c1-140; timeout 10 $M console quit >/dev/null 2>&1; while ps -W | grep -qi xrEngine; do sleep 1; done; bash cover.sh back; echo "bang done $(date +%T)"
