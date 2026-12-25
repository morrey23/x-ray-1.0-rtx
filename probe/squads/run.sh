#!/bin/bash
# run.sh [days] [time factor] : some days of the Zone without the game, see squads.lua for STORY, WHO, SEED, SAVE and LOAD. The game is only read.
# GAME=folder of the game, OVER=folder of a gamedata to try before the one of this branch
cd "$(dirname "$0")"; GAME=${GAME:-../../../game}; T="$(cygpath -m "${TEMP:-/tmp}")/squads"
[ -f "$T/data.lua" ] || { mkdir -p "$T"
  node unpack.js "$T/gamedata" '^scripts\\.*\.script$|^config\\.*\.ltx$|^config\\gameplay\\(character_desc|npc_profile).*\.xml$|^game\.graph$|^spawns\\all\.spawn$' "$GAME"/gamedata.db? | grep -v ^wrote
  node data.js "$T/gamedata" "$T/data.lua"; } || exit 1
py lua.py ../../sdk/binaries/lua51.dll squads.lua "$T/data.lua" ${1:-3} ${2:-60} ${OVER:+"$OVER"} ../../gamedata "$GAME/gamedata" "$T/gamedata"
