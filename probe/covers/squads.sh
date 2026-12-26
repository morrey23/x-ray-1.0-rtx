#!/bin/bash
# squads.sh [seconds] [lines] [rank of the soldiers] [rank of the stalkers] : in the running probe copy three soldiers fight three stalkers and the actor at the checkpoint of Kordon, prints what they chose
cd "$(dirname "$0")"; export MCP_PORT=3739; M="node ../../../game/mcp.js"
$M console "run_string fight.stop() fight.actor(-157.5,-30.0,-328.3,-155,-348.6)" >/dev/null; sleep 0.6
$M console "run_string local a = db.actor:position() things.squads(-159.6,-30.45,-348.6,89743, a.x+3,a.y,a.z+4,level.vertex_in_direction(db.actor:level_vertex_id(),vector():set(0.6,0,0.8),5),3,${3:-nil},${4:-nil}) for i, id in ipairs(fight.ids) do local n = level.object_by_id(id) if n then n:invulnerable(true) if i > 3 then n:set_relation(game_object.friend, db.actor) end end end" >/dev/null
end=$(( $(date +%s) + ${1:-30} )); while [ "$(date +%s)" -lt $end ]; do sleep 1; $M console "run_string fight.where()" >/dev/null 2>&1 || { echo "the game is gone"; break; }; $M console flush >/dev/null 2>&1; done
L=$(ls -t ../../../game/_cover_/logs/*[!a].log | head -1); echo "$L"; grep -E "PROBE" "$L" | cut -c1-190 | tail -${2:-40}; grep -E "ERROR|traceback|\.lua:" "$L" | tail -4
