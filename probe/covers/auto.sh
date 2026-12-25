#!/bin/bash
# auto.sh : checks that need nobody at the window: a campfire goes out and flares up, squads leave the camps and find new ones
cd "$(dirname "$0")"; export MCP_PORT=3739; M="node ../../../game/mcp.js"; D=$(pwd -W)
bash cover.sh new | head -1; for c in "g_god on" "run_string dofile([[$D/check.lua]])"; do $M console "$c" >/dev/null; done; sleep 0.5
$M console "run_string db.actor:set_actor_position(vector():set(-206,-19.6,-141)) db.actor:set_actor_direction(math.atan2(-2,5))" >/dev/null; sleep 3
fire() { $M console "run_string check.fire()" >/dev/null; sleep 0.5; f=$($M screenshot | tail -1); mv "$f" shots/fire_$1.jpg; }
fire before; $M console "run_string check.fire(false)" >/dev/null; sleep 5; fire off; $M console "run_string check.fire(true)" >/dev/null; sleep 5; fire on
$M console "run_string check.life() dofile([[$D/squads.lua]])" >/dev/null; $M console "time_factor 300" >/dev/null
for i in 1 2 3 4 5; do sleep 38; $M console "run_string check.life() dofile([[$D/squads.lua]])" >/dev/null 2>&1 || break; $M console flush >/dev/null; done; sleep 1
$M log lines=400 2>/dev/null | grep -E "CHECK|ERROR|\.lua:|sim_squad|smart_terrain" | cut -c1-190; $M console quit >/dev/null 2>&1; sleep 4; tail -3 ../../../game/_cover_/cool.log
