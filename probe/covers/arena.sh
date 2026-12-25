#!/bin/bash
# arena.sh [count] [rank] [rank2] : a fight to look at on the arena of the Bar, the probe copy opens from the save "arena", the actor stands above and nobody touches him.
# The next fight in the same window : bash arena.sh again [count] [rank] [rank2]
GUN=nil; [ "$GUNNER" ] && GUN="[[$GUNNER]]"	# SIDE2=bandit : the faction of the second team, GUNNER=wpn_pkm : the weapon of the first man of each team
cd "$(dirname "$0")"; export MCP_PORT=3739; M="node ../../../game/mcp.js"; D=$(pwd -W); [ "$1" = again ] && shift || { bash cover.sh arena | head -1; }
for c in "g_god on" "hud_weapon off" "run_string dofile([[$D/fight.lua]]) dofile([[$D/arena.lua]])" "run_string arena.side2 = [[${SIDE2:-stalker}]] arena.gunner = $GUN" "run_string arena.watch()" "run_string arena.start(${1:-3}, ${2:-900}, ${3:-900})"; do $M console "$c" >/dev/null; sleep 0.4; done; echo "the fight goes on"
(while sleep 5; do $M console "run_string arena.help()" >/dev/null 2>&1 || break; done) >/dev/null 2>&1 &
