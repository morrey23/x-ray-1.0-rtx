#!/bin/bash
# play.sh : the playground of the physics, play.lua : the player walks on the arena himself. EVERY=14 : seconds between two events, 0 : none
cd "$(dirname "$0")"; export MCP_PORT=3739 FPS=${FPS:-45} MINUTES=40 HOT=87 MODE=${MODE:-1600x900} FULL=${FULL:-off} EXTRA="-center_screen $EXTRA"; M="node ../../../game/mcp.js"; D=$(pwd -W)
R=$(KEEP=1 bash cover.sh arena | head -1); echo "$R"; [ "$R" = ready ] || { bash cover.sh back; exit; }
c() { timeout 12 $M console "$1" >/dev/null 2>&1; sleep 0.4; }
for x in "g_god on" "r5_scene_height ${LINES_:-640}" "run_string dofile([[$D/fight.lua]]) dofile([[$D/arena.lua]]) dofile([[$D/objects.lua]]) dofile([[$D/polygon.lua]]) dofile([[$D/play.lua]])" "run_string play.go()"; do c "$x"; done
for i in $(seq 1 30); do sleep 1; $M log lines=1 filter="PLAY built" 2>/dev/null | grep -q built && break; done; echo "the playground is open $(date +%T)"
while sleep ${EVERY:-14}; do $M statistic >/dev/null 2>&1 || break; [ "${EVERY:-14}" = 0 ] || c "run_string play.event()"; done
while ps -W | grep -qi xrEngine; do sleep 3; done; sleep 2; bash cover.sh back
