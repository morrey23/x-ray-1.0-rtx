#!/bin/bash
# duels.sh "<pairs>" [rounds of a pair] [limit of a round, s] : a series of fights without the actor in the probe copy, till it is over or the guard closes the window (8 minutes)
#   bash duels.sh "900:100 900:100x2 900:100x4 900:450 450:450" 4		ranks and numbers of men
#   bash duels.sh "100:bloodsucker_normal 450x3:bloodsucker_normal 900:bloodsucker_normal"
#   bash duels.sh "900@wpn_groza:900 450+bar_dolg_respawn_3:450"		a weapon and a profile, that is an armour, of one side
# GUN=wpn_ak74 SECTION=esc_stalker_respawn_1 COMMUNITY=stalker : of both sides. PLACES=6 : so many fights at once, the arena and up to five places round the Bar, whose people are sent away
# NUMBERS="dispersion_novice_k=0.6 dispersion_experienced_k=0.09" : numbers of [ranks_properties] to try, the sources stay as they are
# It runs from engine_covers/probe/covers or from another folder beside the game.
# FROM=<folder> : whose library and configs, see cover.sh. OUT=<folder> : where the logs are gathered; the table is made of all of them, so several windows add up. Another set of numbers needs another folder
HERE=$(cd "$(dirname "$0")" && pwd -W); cd "$HERE"; export MCP_PORT=3739; M="node ../../../game/mcp.js"; OUT=${OUT:-${TEMP:-/tmp}/duels}; mkdir -p "$OUT"; OUT=$(cd "$OUT" && pwd -W)
[ "$1" ] || { sed -n '2,9p' duels.sh; exit 1; }
if [ "$NUMBERS" ]; then	# a folder with the same library and with configs of its own; the way to the library is a junction, never delete it with rm -r
	E=$(cd "../../../game"; cd "${FROM:-../engine_covers}" && pwd -W); TRY="$OUT/try"; mkdir -p "$TRY"; cp -r "$E/gamedata" "$TRY/"
	[ -e "$TRY/binaries" ] && cmd //c rmdir "$(cygpath -w "$TRY/binaries")"
	cmd //c mklink //J "$(cygpath -w "$TRY/binaries")" "$(cygpath -w "$E/binaries")" >/dev/null || exit 1
	node numbers.js "$TRY/gamedata/config/creatures/game_relations.ltx" $NUMBERS || exit 1; export FROM="$TRY"
fi
T=$(date +%s); bash cover.sh arena | head -1; L=$(ls -t ../../../game/_cover_/logs/*.log | grep -v lua | head -1)
[ "$(stat -c %Y "$L")" -ge "$T" ] || { echo "the game has not started"; exit 1; }
for c in "g_god on" "hud_weapon off" "run_string dofile([[$HERE/fight.lua]]) dofile([[$HERE/arena.lua]]) dofile([[$HERE/duels.lua]])" \
	"run_string duels.gun = [[${GUN:-wpn_ak74}]] duels.section = [[${SECTION:-esc_stalker_respawn_1}]] duels.community = [[${COMMUNITY:-stalker}]]" \
	"run_string duels.start([[$1]], ${2:-3}, ${3:-120}, ${PLACES:-1})"; do $M console "$c" >/dev/null || exit 1; sleep 0.4; done
echo "$(date +%T) the series goes on"
while sleep 5; do timeout 8 $M console flush >/dev/null 2>&1 || { sleep 3; ps -W | grep -qi xrEngine || break; }; grep -aq "DUEL series is over" "$L" && break; done
N="$OUT/duels_$(date +%m%d_%H%M%S).log"; grep -aE "DUEL|PROBE_(DEATH|WOUNDED|LASTSTAND)|\.lua:[0-9]+:" "$L" > "$N"; timeout 8 $M console quit >/dev/null 2>&1
echo "$(date +%T) $N"; grep -aE "\.lua:[0-9]+:|has no room|are sent away" "$N" | sort | uniq -c | head; node duels.js "$OUT"/duels_*.log
