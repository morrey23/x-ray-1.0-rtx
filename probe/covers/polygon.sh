#!/bin/bash
# polygon.sh [name] : the trials of polygon.lua in a small cool window, the results go to polygon_<name>.txt. FROM=../engine : the common tree
cd "$(dirname "$0")"; export MCP_PORT=3739 COOL=yes MODE=1024x576 FULL=off FPS=${FPS:-60} MINUTES=6; M="node ../../../game/mcp.js"; D=$(pwd -W); O=polygon_${1:-now}.txt
KEEP=1 bash cover.sh arena | head -1 | tee $O; grep -q "^ready" $O || { bash cover.sh back; exit 1; }
for x in "g_god on" "run_string dofile([[$D/fight.lua]]) dofile([[$D/arena.lua]]) dofile([[$D/objects.lua]]) dofile([[$D/polygon.lua]])" "run_string arena.watch()" "run_string polygon.all()"; do timeout 8 $M console "$x" >/dev/null 2>&1; sleep 0.5; done
for i in $(seq 1 120); do sleep 1.5; timeout 5 $M log lines=60 filter=POLY 2>/dev/null > $O.now; grep -q "POLY done\|not running" $O.now && break; done; $M console flush >/dev/null 2>&1
L=$(ls -t ../../../game/_cover_/logs/*.log | grep -v lua | head -1); grep -a "POLY " "$L" | sed 's/.*POLY //' > $O; grep -aE "SCRIPT RUNTIME|polygon.lua|OBJECTS (no|there)" "$L" | head -4 | cut -c1-180 >> $O; $M console quit >/dev/null 2>&1; rm -f $O.now
while ps -W | grep -qi xrEngine; do sleep 1; done; sleep 1; bash cover.sh back; cat $O
