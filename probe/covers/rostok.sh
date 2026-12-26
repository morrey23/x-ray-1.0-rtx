#!/bin/bash
# rostok.sh [loners] [rank] [metres] : the Wild Territory, the mercenaries of the level against a few loners who come with the actor; the actor cannot die and is fired at like the others
# KEEP=1 : a change of the level reads the configs and scripts again, they are given back when the window is closed. PICTURES=8 : so many, in shots
cd "$(dirname "$0")"; export MCP_PORT=3739; M="node ../../../game/mcp.js"; D=$(pwd -W); KEEP=1 bash cover.sh new | head -1
$M console "g_god on" >/dev/null; $M console "jump_to_level l06_rostok" >/dev/null
for i in $(seq 1 90); do sleep 1; $M statistic 2>/dev/null | grep -q "l06_rostok" && break; done; sleep 5; $M console "g_god on" >/dev/null
$M console "run_string dofile([[$D/fight.lua]]) dofile([[$D/military.lua]]) dofile([[$D/rostok.lua]]) rostok.go(${3:-55})" >/dev/null; sleep 9
$M console "run_string rostok.squad(${1:-5}, ${2:-500})" >/dev/null; $M console "run_string dofile([[$D/pace.lua]])" >/dev/null; echo "the fight goes on"
P=0; while sleep 6; do timeout 8 $M console "run_string rostok.look()" >/dev/null 2>&1 || break
	[ $P -lt "${PICTURES:-0}" ] && { P=$((P + 1)); f=$(timeout 8 $M screenshot 2>/dev/null | tail -1); [ -f "$f" ] && mkdir -p shots && mv "$f" "shots/rostok_$P.jpg"; }; done
while ps -W | grep -qi xrEngine; do sleep 3; done; sleep 2; bash cover.sh back
