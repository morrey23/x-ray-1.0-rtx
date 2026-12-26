#!/bin/bash
# drag.sh [rank] [rank of the enemies] : a man falls in the open on the arena of the Bar, a comrade drags him behind a cover while enemies fire. The probe copy opens from the save "arena" as in arena.sh.
# The next one in the same window : bash drag.sh again 900 300. MAN=150,103 : where he falls, SAFE=false : the comrades can be hit, SECONDS_OF=90 : so long. The library has to have norm_drag_0, see probe/anims/drag.js
# A novice goes without a look, the experienced wait till the others cover the way or it is hidden : "PROBE_HELP ... goes to". The log : who drags whom, how far the hand is from the collar, the body in the floor, why it ends
cd "$(dirname "$0")"; export MCP_PORT=3739; M="node ../../../game/mcp.js"; D=$(pwd -W); L=../../../game/_cover_/logs/xray_max.log
[ "$1" = again ] && shift || { bash cover.sh arena | head -1; }
lua() { $M console "run_string $1" >/dev/null 2>&1; sleep 0.4; }
$M console "g_god on" >/dev/null; $M console "hud_weapon off" >/dev/null
lua "dofile([[$D/fight.lua]]) dofile([[$D/arena.lua]]) dofile([[$D/drag.lua]])"
lua "log([[=== drag]]) drag.man = { ${MAN:-150,103} } drag.safe = ${SAFE:-true}"
lua "drag.start(${1:-600}, ${2:-300})"; sleep 4; lua "drag.fall()"
end=$(( $(date +%s) + ${SECONDS_OF:-60} )); while [ "$(date +%s)" -lt $end ]; do sleep 1; $M console "run_string drag.where()" >/dev/null 2>&1 || { echo "the game is gone"; break; }; done
$M console flush >/dev/null 2>&1; tac $L | sed '/=== drag/q' | tac | grep -E "=== |PROBE_DRAG|PROBE_HELP|DRAG |\.script|\.lua:|error" | cut -c1-260 | tail -${LINES_OF:-80}
