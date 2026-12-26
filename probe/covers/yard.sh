#!/bin/bash
# yard.sh : soldiers storm the car yard of Kordon where bandits live, nobody touches the actor. The camera is free : the mouse looks, its left button flies forward and the right one back, A D to the sides, W S up and down, Esc back to the actor
# FREE=no : without the free camera. PICTURES=8 : so many, in shots
cd "$(dirname "$0")"; export MCP_PORT=3739; M="node ../../../game/mcp.js"; D=$(pwd -W); KEEP=1 bash cover.sh new | head -1
lua() { timeout 12 $M console "run_string $1" >/dev/null 2>&1; sleep 0.4; }
$M console "g_god on" >/dev/null; $M console "hud_weapon off" >/dev/null; $M console "hud_draw off" >/dev/null 2>&1
bash noon.sh 11 >/dev/null 2>&1
lua "dofile([[$D/fight.lua]]) dofile([[$D/military.lua]]) dofile([[$D/yard.lua]]) yard.go()"; sleep 7
lua "yard.guard()"; lua "yard.storm()"; lua "yard.look()"; lua "dofile([[$D/pace.lua]])"
[ "$FREE" = no ] || $M console "demo_record yard" >/dev/null 2>&1; echo "the fight goes on"
P=0; while sleep 6; do timeout 10 $M console "run_string yard.look()" >/dev/null 2>&1 || break
	[ $P -lt "${PICTURES:-0}" ] && { P=$((P + 1)); f=$(timeout 8 $M screenshot 2>/dev/null | tail -1); [ -f "$f" ] && mkdir -p shots && mv "$f" "shots/yard_$P.jpg"; }; done
while ps -W | grep -qi xrEngine; do sleep 3; done; sleep 2; bash cover.sh back
