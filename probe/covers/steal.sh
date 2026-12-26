#!/bin/bash
# steal.sh npc|player|squad [night|day] [rank] [rank2] [lamp] : a master (900) and a novice (50) steal up, each by himself, on one who stands under a lamp of the Bar and looks away
# npc : a stalker who looks back for two seconds every nine; player : the actor, turn him yourself; squad : a master and two novices in one squad against two who fight
# To look at : who crouches and stands still when the head turns, who goes round the light, whose torch is on, how near each of them comes, what the noticed one does. The log is printed after a minute
# The probe copy opens from the save "arena" as in arena.sh; the next scene in the same window : bash steal.sh again player day. FOR=90 : so many seconds
cd "$(dirname "$0")"; export MCP_PORT=3739; M="node ../../../game/mcp.js"; D=$(pwd -W); L=../../../game/_cover_/logs/xray_max.log
[ "$1" = again ] && shift || { bash cover.sh arena | head -1; }
S=${1:-npc}; T=${2:-night}; lua() { $M console "run_string $1" >/dev/null 2>&1; sleep 0.4; }
bash noon.sh $([ "$T" = night ] && echo 1 || echo 12)
lua "dofile([[$D/fight.lua]]) dofile([[$D/arena.lua]]) dofile([[$D/steal.lua]])"
lua "log([[=== steal $S $T]]) steal.find()"; sleep 1
lua "steal.start([[$S]], ${3:-900}, ${4:-50}, ${5:-1})"
end=$(( $(date +%s) + ${FOR:-60} )); while [ "$(date +%s)" -lt $end ]; do sleep 1; $M console "run_string steal.where()" >/dev/null 2>&1 || { echo "the game is gone"; break; }; done
$M console flush >/dev/null 2>&1; sed -n "/=== steal $S $T/,\$p" $L | grep -E "=== |PROBE_STEAL|STEAL|PROBE_PLAN|\.script|\.lua:|error" | cut -c1-200 | tail -${LINES_OF:-120}
