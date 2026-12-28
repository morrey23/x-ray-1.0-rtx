#!/bin/bash
# broken.sh : the trials of broken.lua in a small cool window, a picture of the planks : shots/broken.jpg
cd "$(dirname "$0")"; export MCP_PORT=3739 COOL=yes MODE=1024x576 FULL=off FPS=50 MINUTES=4; M="node ../../../game/mcp.js"; D=$(pwd -W)
R=$(KEEP=1 bash cover.sh arena | head -1); echo "$R"; [ "$R" = ready ] || { bash cover.sh back; exit 1; }
for x in "g_god on" "run_string dofile([[$D/fight.lua]]) dofile([[$D/arena.lua]]) dofile([[$D/objects.lua]]) dofile([[$D/polygon.lua]]) dofile([[$D/broken.lua]])" "run_string arena.watch()" "run_string broken.all()"; do timeout 8 $M console "$x" >/dev/null 2>&1; sleep 0.4; done
for i in $(seq 1 40); do sleep 1; timeout 5 $M log lines=1 filter=BROKEN 2>/dev/null | grep -q "done" && break; [ $i = 9 ] && { f=$(timeout 8 $M screenshot 2>/dev/null | tail -n 1); [ -f "$f" ] && mv "$f" shots/broken.jpg; }; done
$M console flush >/dev/null 2>&1; L=$(ls -t ../../../game/_cover_/logs/*.log | grep -v lua | head -n 1); grep -aE "BROKEN|FATAL|RUNTIME|broken.lua" "$L" | sed 's/.*BROKEN //' | cut -c1-160
timeout 10 $M console quit >/dev/null 2>&1; while ps -W | grep -qi xrEngine; do sleep 1; done; bash cover.sh back; echo "broken done $(date +%T)"
