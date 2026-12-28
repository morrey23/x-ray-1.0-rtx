#!/bin/bash
# pond.sh : the player stands at the pond of the Dark Valley, crates, barrels and chairs lie on the bank and on the water, two dead men float
cd "$(dirname "$0")"; export MCP_PORT=3739 FPS=${FPS:-45} MINUTES=40 HOT=87 MODE=${MODE:-1600x900} FULL=${FULL:-off} EXTRA="-center_screen $EXTRA"; M="node ../../../game/mcp.js"; D=$(pwd -W)
R=$(KEEP=1 bash cover.sh new | head -1); echo "$R"; [ "$R" = ready ] || { bash cover.sh back; exit; }
c() { timeout 12 $M console "$1" >/dev/null 2>&1; sleep 0.4; }
c "g_god on"; c "r5_scene_height ${LINES_:-600}"; c "jump_to_level l04_darkvalley"; for i in $(seq 1 70); do sleep 1; timeout 5 $M statistic 2>/dev/null | grep -q "level: l04_darkvalley" && break; done; sleep 4
c "g_god on"; c "run_string dofile([[$D/fight.lua]]) dofile([[$D/arena.lua]]) dofile([[$D/polygon.lua]]) dofile([[$D/water.lua]])"; c "run_string water.go() water.bank()"
echo "the pond is open $(date +%T)"; while ps -W | grep -qi xrEngine; do sleep 3; done; sleep 2; bash cover.sh back
