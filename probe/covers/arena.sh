#!/bin/bash
# arena.sh [count] [rank] [rank2] : a fight to look at on the arena of the Bar, the probe copy opens from the save "arena", the actor stands above and nobody touches him.
# The next fight in the same window : bash arena.sh again [count] [rank] [rank2]
lua() { [ "$1" ] && echo "[[$1]]" || echo nil; }
# SIDE2=bandit : the faction of the second team, GUNNER=wpn_pkm GUNNER2=wpn_rg-6 : the weapon of the first man of the first and of the second team (without GUNNER2 the same),
# GUN=wpn_groza GUN2=wpn_ak74 : the weapon of the others, MEDKITS=true : everybody has a medkit and a bandage, SMOKES=true : two men of each team have two smoke grenades each, SPECTATOR=true : nobody takes notice of the actor
cd "$(dirname "$0")"; export MCP_PORT=3739; M="node ../../../game/mcp.js"; D=$(pwd -W); [ "$1" = again ] && shift || { bash cover.sh arena | head -1; }
for c in "g_god on" "hud_weapon off" "run_string dofile([[$D/fight.lua]]) dofile([[$D/arena.lua]]) dofile([[$D/launchers.lua]])" "run_string arena.side2 = [[${SIDE2:-stalker}]] arena.gunner = $(lua $GUNNER) arena.gunner2 = $(lua $GUNNER2) arena.medkits = ${MEDKITS:-false} arena.spectator = ${SPECTATOR:-false} arena.smokes = ${SMOKES:-false}" "run_string arena.watch()" "run_string arena.start(${1:-3}, ${2:-900}, ${3:-900}, $(lua $GUN), $(lua $GUN2))"; do $M console "$c" >/dev/null; sleep 0.4; done; echo "the fight goes on"
(while sleep 5; do $M console "run_string arena.help()" >/dev/null 2>&1 || break; done) >/dev/null 2>&1 &
