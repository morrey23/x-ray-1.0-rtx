#!/bin/bash
# soak.sh [seconds on a level] [levels...] : through the levels of the game one after another, does anything fall. The actor cannot die. A line for each level : men, frames in a second, errors
cd "$(dirname "$0")"; export MCP_PORT=3739; M="node ../../../game/mcp.js"; D=$(pwd -W); T=${1:-40}; shift; LEVELS=${*:-l02_garbage l03_agroprom l04_darkvalley l05_bar l07_military l08_yantar}
KEEP=1 bash cover.sh new | head -1; $M console "g_god on" >/dev/null
for l in $LEVELS; do
	$M console "jump_to_level $l" >/dev/null 2>&1; ok=; for i in $(seq 1 90); do sleep 1; timeout 5 $M statistic 2>/dev/null | grep -q "level: $l" && { ok=1; break; }; ps -W | grep -qi xrEngine || break; done
	[ "$ok" ] || { echo "$l : did not open"; break; }
	sleep 5; $M console "g_god on" >/dev/null; $M console "run_string dofile([[$D/fight.lua]]) dofile([[$D/military.lua]]) dofile([[$D/soak.lua]]) soak.go()" >/dev/null; sleep 6; $M console "run_string soak.fight()" >/dev/null; sleep "$T"
	echo "$l $(timeout 8 $M statistic 2>/dev/null | sed -n 2p), $(nvidia-smi --query-gpu=temperature.gpu --format=csv,noheader) degrees"; timeout 8 $M console flush >/dev/null 2>&1 || { echo "$l : fell"; break; }
done
L=$(ls -t ../../../game/_cover_/logs/*.log | grep -v lua | head -1); grep -aE "SOAK|FATAL|stack trace|LUA. .*script:|^! \[LUA\]" "$L" | cut -c1-170 | sort | uniq -c | head -40
$M console quit >/dev/null 2>&1; while ps -W | grep -qi xrEngine; do sleep 2; done; sleep 2; bash cover.sh back
