#!/bin/bash
# chain.sh : the barrels, the falls and the lamps in a small window. Pictures chain_1..6 in shots
cd "$(dirname "$0")"; export MCP_PORT=3739 COOL=yes MODE=1280x720 FULL=off FPS=50 MINUTES=4; M="node ../../../game/mcp.js"; D=$(pwd -W); mkdir -p shots; rm -f shots/chain_*.jpg
R=$(KEEP=1 bash cover.sh arena | head -1); echo "$R"; [ "$R" = ready ] || { bash cover.sh back; exit 1; }
c() { timeout 8 $M console "$1" >/dev/null 2>&1; sleep 0.2; }
shot() { f=$(timeout 8 $M screenshot 2>/dev/null | tail -n 1); [ -f "$f" ] && mv "$f" "shots/chain_$1.jpg"; }
wait_for() { for i in $(seq 1 25); do timeout 5 $M log lines=1 filter=CHAIN 2>/dev/null | grep -q "$1" && break; sleep 1; done; }
for x in "g_god on" "run_string dofile([[$D/fight.lua]]) dofile([[$D/arena.lua]]) dofile([[$D/objects.lua]]) dofile([[$D/polygon.lua]]) dofile([[$D/chain.lua]])" "run_string level.disable_input()" "run_string chain.falls()"; do c "$x"; done; wait_for "falls end"
c "run_string chain.barrels()"; for i in $(seq 1 12); do timeout 5 $M log lines=1 filter="CHAIN lamps near" 2>/dev/null | grep -q near && break; sleep 0.3; done; for k in 1 2 3 4 5 6; do shot $k; done; wait_for "barrels end"
c flush; L=$(ls -t ../../../game/_cover_/logs/*.log | grep -v lua | head -n 1); grep -aE "CHAIN|FATAL|RUNTIME|chain.lua" "$L" | sed 's/.*CHAIN //' | cut -c1-170; timeout 10 $M console quit >/dev/null 2>&1; while ps -W | grep -qi xrEngine; do sleep 1; done; bash cover.sh back; echo "chain done $(date +%T)"
