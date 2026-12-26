#!/bin/bash
# arena.sh [count] : in the running probe copy puts the actor before the checkpoint and two soldiers with rifles against him
export MCP_PORT=3739; cd "$(dirname "$0")"; M="node ../../../game/mcp.js"; D=$(pwd -W)
for c in "g_god on" "run_string level.hide_indicators()" "run_string dofile([[$D/fight.lua]])"; do $M console "$c" >/dev/null; done; sleep 0.3
$M console "run_string fight.stop() fight.actor(-157.5,-30.0,-328.3,-155,-348.6)" >/dev/null; sleep 0.4
$M console "run_string fight.start(-159.6,-30.45,-348.6,89743,${1:-2}) for _,i in ipairs(fight.ids) do level.object_by_id(i):invulnerable(true) end" >/dev/null
