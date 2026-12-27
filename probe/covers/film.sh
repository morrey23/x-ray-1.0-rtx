#!/bin/bash
# film.sh : the fight in the yard to be filmed : the whole screen, a sunny day, no words on the picture, half an hour long. The camera as in yard.sh
# HOUR=11 : the time of the day. WEATHER=default_clear_sky_rain : another one than the sunny day.
# SIDES=monolith : the Monolith against Dolg instead of bandits against soldiers
# LEVEL=l07_military CROWD=freedom : the Monolith storms the people who live there, instead of the yard of Kordon ; KIND=duel : eight against eight, one fight and nobody comes to help
# SAVE=arena CROWD=all KIND=arena : four factions on the arena of the Bar ; LEVEL=l07_military CROWD=freedom KIND=royale : the same on the Warehouses
# TEST=yes : pictures and frames instead of the free camera, then it ends
cd "$(dirname "$0")"; export MCP_PORT=3739 FPS=${FPS:-60} MINUTES=40 HOT=87 MODE=${MODE:-1600x900} FULL=${FULL:-off} EXTRA="-center_screen $EXTRA"; M="node ../../../game/mcp.js"; D=$(pwd -W); R=$(KEEP=1 bash cover.sh ${SAVE:-new} | head -1); echo "$R"; [ "$R" = ready ] || exit 1
c() { timeout 12 $M console "$1" >/dev/null 2>&1; }; lua() { c "run_string $1"; sleep 0.4; }
[ "$LEVEL" ] && { c "g_god on"; c "jump_to_level $LEVEL"; for i in $(seq 1 60); do sleep 1; $M statistic 2>/dev/null | grep -q "level: $LEVEL" && break; done; sleep 6; }
for x in "g_god on" "hud_weapon off" "fog_kind ${FOG:-0}" "r5_scene_height ${LINES_:-720}"; do c "$x"; done
lua "level.set_time_factor(4000)"; for i in $(seq 1 60); do lua 'log("HOUR "..level.get_time_hours())'; h=$($M log lines=1 filter=HOUR | grep -oE 'HOUR [0-9]+' | cut -d' ' -f2); [ "$h" = "${HOUR:-11}" ] && break; done; lua "level.set_time_factor(1) level.set_weather('${WEATHER:=default_clear_sky}',true)"
lua "arena = arena or {} dofile([[$D/fight.lua]]) dofile([[$D/arena.lua]]) dofile([[$D/military.lua]]) dofile([[$D/launchers.lua]])"; lua "dofile([[$D/yard.lua]]) dofile([[$D/film.lua]]) film.weather='$WEATHER' $([ "$CROWD" ] && echo "film.${KIND:-storm}('$CROWD')" || echo "yard.go()")"; sleep 7; [ "$SIDES" ] && { lua "film.$SIDES()"; sleep 2; }
lua "film.begin()"; sleep 8; lua "film.look() level.hide_indicators()"
c "run_string film.eye(${PITCH:-0.35})"; c "demo_record film"; lua "film.leave()"; $M log lines=1 filter="YARD alive" 2>/dev/null | grep "alive" | cut -c1-80 && echo "the fight goes on $(date +%T)" || echo "the scene was closed"
P=0; while sleep 5; do c "run_string film.look()"; $M statistic >/dev/null 2>&1 || break
	[ "$TEST" ] && { P=$((P + 1)); f=$(timeout 8 $M screenshot 2>/dev/null | tail -1); [ -f "$f" ] && mkdir -p shots && mv "$f" "shots/film_$P.jpg"; $M statistic | sed -n 2p; [ $P -ge ${SHOTS:-8} ] && c quit; }; done
while ps -W | grep -qi xrEngine; do sleep 3; done; sleep 2; bash cover.sh back
