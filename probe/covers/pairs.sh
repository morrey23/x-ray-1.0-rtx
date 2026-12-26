#!/bin/bash
# pairs.sh [count] [count2] : soldiers of the ranks 500 to 900 against bandits in a field of Kordon where nobody else is, the actor stands beside the soldiers and nobody takes notice of him.
#   4 soldiers are two pairs, the fifth is a machine gunner. When one side is beaten the next fight begins. After SECONDS_OF (150) the log is counted by pairs.js, the window stays open
# SIDE=freedom SIDE2=bandit : the factions, how strictly they fight by pairs is the last number of communities_plans in game_relations.ltx
# The next scene in the same window : bash pairs.sh again 4 6 ; only the actor to the squad again : bash pairs.sh look
cd "$(dirname "$0")"; export MCP_PORT=3739; M="node ../../../game/mcp.js"; D=$(pwd -W)
lua() { $M console "run_string $1" >/dev/null 2>&1; sleep 0.4; }
[ "$1" = look ] && { lua "by_pairs.look()"; exit 0; }
[ "$1" = again ] && shift || { bash cover.sh new | head -1; for c in "g_god on" "hud_weapon off"; do $M console "$c" >/dev/null; done; sleep 1; }
L=$(ls -t ../../../game/_cover_/logs/*.log | grep -v lua | head -1)
lua "dofile([[$D/fight.lua]]) dofile([[$D/arena.lua]]) dofile([[$D/pairs.lua]])"
lua "log([[=== pairs]]) by_pairs.community = [[${SIDE:-military}]] by_pairs.community2 = [[${SIDE2:-bandit}]] by_pairs.start(${1:-5}, ${2:-6})"
end=$(( $(date +%s) + ${SECONDS_OF:-150} ))
while [ "$(date +%s)" -lt $end ]; do sleep 5; timeout 8 $M console "run_string by_pairs.help()" >/dev/null 2>&1 || { echo "the game is gone"; break; }; done
$M console flush >/dev/null 2>&1; T=$(mktemp); tac "$L" | sed '/=== pairs$/q' | tac > "$T"
grep -aE "^PAIRS|\] PAIRS|\.lua:[0-9]+:" "$T" | cut -c1-200 | tail -12; node pairs.js "$T"; rm -f "$T"
