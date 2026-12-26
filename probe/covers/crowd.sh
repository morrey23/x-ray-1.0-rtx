#!/bin/bash
# MEASURE=90 : for so many seconds, without g_god, how many lives of the actor they take; FROM=../engine : the same of the common tree
# crowd.sh level faction [metres] : the actor alone, armed and immortal, before the thickest crowd of a faction, e.g. crowd.sh l12u_sarcofag monolith 25. PICTURES=8 : so many, in shots
cd "$(dirname "$0")"; export MCP_PORT=3739; M="node ../../../game/mcp.js"; D=$(pwd -W); KEEP=1 bash cover.sh new | head -1
$M console "g_god on" >/dev/null; $M statistic 2>/dev/null | grep -q "$1" || $M console "jump_to_level $1" >/dev/null
for i in $(seq 1 90); do sleep 1; $M statistic 2>/dev/null | grep -q "$1" && break; done; sleep 5; $M console "g_god on" >/dev/null
$M console "run_string dofile([[$D/fight.lua]]) dofile([[$D/military.lua]]) dofile([[$D/crowd.lua]]) crowd.go([[$2]], ${3:-25})" >/dev/null; sleep 6
$M console "run_string dofile([[$D/pace.lua]])" >/dev/null; [ "$MEASURE" ] && { $M console "g_god off" >/dev/null; $M console "run_string crowd.measure()" >/dev/null; }; echo "the fight goes on"
P=0; END=$(($(date +%s) + ${MEASURE:-100000})); while sleep 6 && { [ $(date +%s) -lt $END ] || { $M console quit >/dev/null 2>&1; false; }; }; do timeout 8 $M console "run_string crowd.look()" >/dev/null 2>&1 || break
	[ $P -lt "${PICTURES:-0}" ] && { P=$((P + 1)); f=$(timeout 8 $M screenshot 2>/dev/null | tail -1); [ -f "$f" ] && mkdir -p shots && mv "$f" "shots/crowd_$P.jpg"; }; done
while ps -W | grep -qi xrEngine; do sleep 3; done; sleep 2; bash cover.sh back
