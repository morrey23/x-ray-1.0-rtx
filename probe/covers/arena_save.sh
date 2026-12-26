#!/bin/bash
# arena_save.sh : makes the save "arena" anew : a new game, a jump to the Bar, the actor stands above the arena, nobody has fought there yet
cd "$(dirname "$0")"; export MCP_PORT=3739; M="node ../../../game/mcp.js"; D=$(pwd -W); KEEP=1 bash cover.sh new | head -1; $M console "g_god on" >/dev/null; $M console "jump_to_level l05_bar" >/dev/null
for i in $(seq 1 60); do sleep 1; $M statistic 2>/dev/null | grep -q "l05_bar" && break; done; sleep 4
$M console "run_string dofile([[$D/fight.lua]]) dofile([[$D/arena.lua]]) arena.watch()" >/dev/null; sleep 1.5; $M console "save arena" >/dev/null; sleep 1.5; bash cover.sh back; echo "the scene is saved"
