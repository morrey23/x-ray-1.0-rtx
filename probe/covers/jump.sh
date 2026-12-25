#!/bin/bash
# jump.sh <seconds> <pictures> : in the running probe copy with a fight (EXTRA=-slow_jump bash cover.sh new; squads.sh) waits for jumps, looks at the one who jumps, takes pictures
cd "$(dirname "$0")"; export MCP_PORT=3739; M="node ../../../game/mcp.js"; end=$(( $(date +%s) + $1 )); n=0; last=
$M console "run_string function jump_look(id) local o, a = level.object_by_id(id), db.actor:position() if o then local p = o:position() db.actor:set_actor_position(vector():set(p.x + (jump_x or 3.5), p.y + 0.1, p.z + (jump_z or -3.5))) local b = db.actor:position() db.actor:set_actor_direction(math.atan2(p.x - b.x, p.z - b.z)) end end" >/dev/null
while [ "$(date +%s)" -lt $end ] && [ $n -lt $2 ]; do
  s=$($M log lines=3 filter=PROBE_JUMP 2>/dev/null | tail -1); case "$s" in *starts*) id=$(echo "$s" | sed 's/.*PROBE_JUMP \([0-9]*\).*/\1/'); [ "$s" != "$last" ] && { last=$s; echo "$s"; $M console "run_string jump_look($id)" >/dev/null; sleep 0.15; }
    f=$($M screenshot 2>/dev/null | tail -1); [ -f "$f" ] && mv "$f" shots/jump_$n.jpg && n=$((n+1));; *) sleep 0.15;; esac; done; echo "$n pictures"
