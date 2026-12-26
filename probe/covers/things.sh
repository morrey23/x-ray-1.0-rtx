#!/bin/bash
# things.sh barrels [rank] [rank2] : two teams of three on the arena of the Bar with explosive barrels beside them, who sees one near an enemy and thinks of it fires at it (PROBE_THING)
# The probe copy opens from the save "arena" as in arena.sh; the next scene in the same window : bash things.sh again barrels 900 100. The log is printed after a minute
cd "$(dirname "$0")"; export MCP_PORT=3739; M="node ../../../game/mcp.js"; D=$(pwd -W); L=../../../game/_cover_/logs/xray_max.log
[ "$1" = again ] && shift || { bash cover.sh arena | head -1; }
S=${1:-barrels}; lua() { $M console "run_string $1" >/dev/null 2>&1; sleep 0.4; }
$M console "g_god on" >/dev/null; $M console "hud_weapon off" >/dev/null
lua "dofile([[$D/fight.lua]]) dofile([[$D/arena.lua]]) dofile([[$D/objects.lua]]) arena.spectator = true"
lua "log([[=== things $S]]) arena.watch()"
case $S in
	barrels) lua "arena.start(3, ${2:-900}, ${3:-900})"; lua "objects.barrels()";;
esac
(while sleep 5; do $M console "run_string arena.help()" >/dev/null 2>&1 || break; done) >/dev/null 2>&1 & W=$!
sleep "${SECONDS_OF:-60}"; kill $W 2>/dev/null; lua "objects.where()"; $M console flush >/dev/null 2>&1
sed -n '/=== things/,$p' $L | grep -E "=== |PROBE_THING|OBJECTS|\.script|error" | cut -c1-200 | tail -60
