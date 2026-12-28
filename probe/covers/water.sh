#!/bin/bash
# water.sh : things and two dead men fall into the pond of the Dark Valley. Pictures water_1..3 in shots
cd "$(dirname "$0")"; export MCP_PORT=3739 COOL=yes MODE=1280x720 FULL=off FPS=45 MINUTES=5; M="node ../../../game/mcp.js"; D=$(pwd -W); mkdir -p shots
R=$(KEEP=1 bash cover.sh new | head -1); echo "$R"; [ "$R" = ready ] || { bash cover.sh back; exit 1; }
c() { timeout 12 $M console "$1" >/dev/null 2>&1; sleep 0.3; }
shot() { f=$(timeout 8 $M screenshot 2>/dev/null | tail -n 1); [ -f "$f" ] && mv "$f" "shots/water_$1.jpg"; }
c "g_god on"; c "jump_to_level l04_darkvalley"; for i in $(seq 1 60); do sleep 1; timeout 5 $M statistic 2>/dev/null | grep -q "level: l04_darkvalley" && break; done; sleep 4
c "g_god on"; c "run_string dofile([[$D/fight.lua]]) dofile([[$D/arena.lua]]) dofile([[$D/polygon.lua]]) dofile([[$D/water.lua]])"; c "run_string level.disable_input()"; c "run_string water.go()"
for i in $(seq 1 15); do timeout 5 $M log lines=1 filter=WATER 2>/dev/null | grep -q "all are" && break; sleep 1; done
shot 1; sleep 3; c "run_string water.tell('after 4 s')"; shot 2; sleep 5; c "run_string water.tell('after 10 s')"; shot 3
c flush; L=$(ls -t ../../../game/_cover_/logs/*.log | grep -v lua | head -n 1); grep -aE "WATER|FATAL|RUNTIME|water.lua" "$L" | sed 's/.*WATER //' | cut -c1-170; timeout 10 $M console quit >/dev/null 2>&1; while ps -W | grep -qi xrEngine; do sleep 1; done; bash cover.sh back; echo "water done $(date +%T)"
