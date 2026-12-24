#!/bin/bash
# show.sh : a fight to look at and to take part in: the probe copy opens at the checkpoint of Kordon, two soldiers who can die, a rifle for the actor
cd "$(dirname "$0")"; export MCP_PORT=3739; M="node ../../../game/mcp.js"; D=$(pwd -W)
bash cover.sh new | head -1
for c in "g_god on" "death_anim_debug 1" "run_string dofile([[$D/fight.lua]])"; do $M console "$c" >/dev/null; done; sleep 0.4
$M console "run_string fight.actor(-157.5,-30.0,-328.3,-155,-348.6) local a = db.actor alife():create([[wpn_ak74]], a:position(), a:level_vertex_id(), a:game_vertex_id(), a:id()) for i = 1, 6 do alife():create_ammo([[ammo_5.45x39_fmj]], a:position(), a:level_vertex_id(), a:game_vertex_id(), a:id(), 30) end" >/dev/null
sleep 1; $M console "run_string fight.start(-159.6,-30.45,-348.6,89743,2)" >/dev/null; echo "fight started"; date
