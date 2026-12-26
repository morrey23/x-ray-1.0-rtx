#!/bin/bash
# beasts.sh <scene> [rank] [section of the beast] : beasts against men on the arena of the Bar, the actor watches from above. What each of them decides : PROBE_BEAST in the log, printed after a minute
#   dogs		two men on containers of a metre, four dogs : they leap up at them (needs the library of dogs that merge_beast.js makes)
#   pack		three men on the ground, four dogs : they bite on the run
#   boars		three men, two boars : the same, and the charge
#   sucker		two men, a bloodsucker
#   controller	one man, a master without a rank named : the controller aims his mind at him or slaps him
#   burer		two men with grenades, crates beside them : the wave, the shield, the grenade thrown back, the weapon pulled out of the hands
#   chimera		two men : leaps at them and past them
#   hide		nobody but the actor above, whom the dogs do not reach : they hide in covers
# The probe copy opens from the save "arena" as in arena.sh; the next scene in the same window : bash beasts.sh again boars 450. SECONDS_OF=120 : the length. PICTURES=6 : so many
cd "$(dirname "$0")"; export MCP_PORT=3739; M="node ../../../game/mcp.js"; D=$(pwd -W); L=../../../game/_cover_/logs/xray_max.log
[ "$1" = again ] && shift || { [ "$1" ] || { sed -n '2,12p' beasts.sh; exit 1; }; bash cover.sh arena | head -1; }
S=$1; R=${2:-450}; lua() { $M console "run_string $1" >/dev/null 2>&1; sleep 0.4; }
$M console "g_god on" >/dev/null; $M console "hud_weapon off" >/dev/null
lua "dofile([[$D/fight.lua]]) dofile([[$D/arena.lua]]) dofile([[$D/objects.lua]]) dofile([[$D/beast.lua]])"
start() { lua "log([[=== beasts $S]]) beast.pack = $1 beast.boxes = ${4:-false} beast.grenades = ${5:-false} beast.start($R, [[${B:-$2}]], $3)"; }
B=$3
case $S in
	dogs) start 4 dog_normal 2 true;;
	pack) start 4 dog_normal 3;;
	boars) start 2 boar_normal 3;;
	sucker) start 1 bloodsucker_normal 2;;
	controller) R=${2:-950}; start 1 m_controller_normal 1;;
	burer) start 1 burer_normal_indoor 2 false true; for at in "150, 112" "154, 114" "149, 116" "156, 119" "152, 121"; do lua "objects.crate([[box_wood_01]], $at, false, 60)"; done;;
	chimera) R=${2:-950}; start 1 chimera_weak 2;;
	hide) start 3 dog_normal 0;;
	*) echo "no such scene"; exit 1;;
esac
T=${SECONDS_OF:-60}; P=${PICTURES:-0}
for i in $(seq 1 "$P"); do sleep $((T / P)); f=$($M screenshot 2>/dev/null | tail -1); [ -f "$f" ] && mkdir -p shots && mv "$f" "shots/beasts_${S}_$i.jpg"; done; [ "$P" = 0 ] && sleep "$T"
lua "beast.where()"; $M console flush >/dev/null 2>&1
sed -n "/=== beasts $S/,\$p" $L | grep -E "=== |PROBE_BEAST|BEAST|OBJECTS|\.script|\.lua:|error" | cut -c1-220 | tail -80
