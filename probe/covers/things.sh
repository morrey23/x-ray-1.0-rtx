#!/bin/bash
# things.sh barrels [rank] [rank2] : two teams of three on the arena of the Bar with explosive barrels beside them, who sees one near an enemy and thinks of it fires at it (PROBE_THING)
# things.sh kick [rank] [section] : three men with crates, chairs and barrels before them against a beast, a dog if nothing else is said; kick_men [rank] [rank2] : two teams with the same things.
# They kick them at the one who comes near : "goes to kick", "kicks", "hits"; the library has to have norm_kick_N, see probe/anims/kick.js
# things.sh climb [rank] [count] [section] : two men against a pack of four dogs, those who are weaker climb on a container and fire from there : "goes to climb", "climbs", "jumps down"; the library has to have norm_climb_N, see probe/anims/climb.js
# things.sh walk [rank] [rank2] : two teams with crates, chairs and barrels on the way between them : "pushes ... aside", "is thrown up"; at the end "OBJECTS" shows where the things are
# The probe copy opens from the save "arena" as in arena.sh; the next scene in the same window : bash things.sh again barrels 900 100. The log is printed after a minute
cd "$(dirname "$0")"; export MCP_PORT=3739; M="node ../../../game/mcp.js"; D=$(pwd -W); L=../../../game/_cover_/logs/xray_max.log
[ "$1" = again ] && shift || { bash cover.sh arena | head -1; }
S=${1:-barrels}; lua() { $M console "run_string $1" >/dev/null 2>&1; sleep 0.4; }
$M console "g_god on" >/dev/null; $M console "hud_weapon off" >/dev/null
lua "dofile([[$D/fight.lua]]) dofile([[$D/arena.lua]]) dofile([[$D/beast.lua]]) dofile([[$D/objects.lua]]) arena.spectator = true"
lua "log([[=== things $S]]) arena.watch()"
case $S in
	barrels) lua "arena.start(3, ${2:-900}, ${3:-900})"; lua "objects.barrels()";;
	kick) lua "beast.start(${2:-900}, [[${3:-dog_normal}]])"; lua "objects.before(beast.ids, beast.lair)";;
	climb) lua "beast.start(${2:-300}, [[${4:-dog_normal}]], 2)"; lua "objects.crate([[konteyner_01]], 152, 96)"; lua "objects.beasts = {} objects.pack([[${4:-dog_normal}]], ${3:-4} - 1, beast.lair)"; sleep 2; lua "objects.hunt(beast.ids)";;
	walk) lua "arena.start(3, ${2:-900}, ${3:-900})"; lua "objects.litter() objects.where()";;
	kick_men) lua "arena.start(3, ${2:-900}, ${3:-900})"; lua "objects.before(arena.soldiers, { 161, 118 }) objects.before(arena.stalkers, { 144, 94 })";;
esac
[[ "$S" = kick || "$S" = climb ]] && lua "arena.help = function() beast.where() end"
(while sleep 5; do $M console "run_string arena.help()" >/dev/null 2>&1 || break; done) >/dev/null 2>&1 & W=$!
sleep "${SECONDS_OF:-60}"; kill $W 2>/dev/null; lua "objects.where()"; $M console flush >/dev/null 2>&1
sed -n '/=== things/,$p' $L | grep -E "=== |PROBE_THING|OBJECTS|BEAST|\.script|error" | cut -c1-200 | tail -60
