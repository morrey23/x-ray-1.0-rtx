#!/bin/bash
# military.sh [count] [rank] : the Army Warehouses, the people of Freedom on their base against squads of Dolg that come from outside, one after another; the actor cannot die
# KEEP=1 : a change of the level reads the configs and scripts again, they are given back when the window is closed
cd "$(dirname "$0")"; export MCP_PORT=3739; M="node ../../../game/mcp.js"; D=$(pwd -W); KEEP=1 bash cover.sh new | head -1
$M console "g_god on" >/dev/null; $M console "jump_to_level l07_military" >/dev/null
for i in $(seq 1 90); do sleep 1; $M statistic 2>/dev/null | grep -q "l07_military" && break; done; sleep 5; $M console "g_god on" >/dev/null
$M console "run_string dofile([[$D/fight.lua]]) dofile([[$D/military.lua]]) military.go()" >/dev/null; sleep 9
$M console "run_string military.raid(${1:-6}, ${2:-700})" >/dev/null; echo "the fight goes on"
while sleep 6; do timeout 8 $M console "run_string if military.wake() == 0 then military.raid(${1:-6}, ${2:-700}) end" >/dev/null 2>&1 || break; done
while ps -W | grep -qi xrEngine; do sleep 3; done; sleep 2; bash cover.sh back
