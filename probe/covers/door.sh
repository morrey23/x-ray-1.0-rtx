#!/bin/bash
# door.sh [n of the opening] [aside] [far] : a bloodsucker (KINDS="{ 'zombie_normal' }" COUNT=3 : somebody else) breaks out of a boarded house of the Warehouses, in good pictures without the interface : shots/door_01..40
cd "$(dirname "$0")"; export MCP_PORT=3739 MODE=1920x1080 FULL=off FPS=40 MINUTES=6 HOT=87; M="node ../../../game/mcp.js"; D=$(pwd -W); mkdir -p shots; rm -f shots/door_*.jpg
R=$(KEEP=1 bash cover.sh new | head -1); echo "$R"; [ "$R" = ready ] || { bash cover.sh back; exit 1; }
c() { timeout 8 $M console "$1" >/dev/null 2>&1; sleep 0.3; }
c "g_god on"; c "jump_to_level l07_military"; for i in $(seq 1 70); do sleep 1; timeout 5 $M statistic 2>/dev/null | grep -q "level: l07_military" && break; done; sleep 4
for x in "g_god on" "hud_info off" "hud_crosshair off" "run_string level.hide_indicators()" "hud_weapon off" "r5_scene_height 1080" "run_string dofile([[$D/fight.lua]]) dofile([[$D/arena.lua]]) dofile([[$D/polygon.lua]]) dofile([[$D/boards.lua]])" "run_string level.disable_input()" "run_string boards.find()"; do c "$x"; done
lua() { timeout 12 $M console "run_string $1" >/dev/null 2>&1; sleep 0.2; }; HOUR=${HOUR:-11}
lua "level.set_time_factor(4000)"; for i in $(seq 1 60); do lua 'log("HOUR "..level.get_time_hours())'; h=$($M log lines=1 filter=HOUR | grep -oE 'HOUR [0-9]+' | cut -d' ' -f2); [ "$h" = "${HOUR:-11}" ] && break; done; lua "level.set_time_factor(1) level.set_weather('${WEATHER:=default_clear_sky}',true)"
c "run_string boards.film(${1:-2}, ${COUNT:-1}, ${2:-1.2}, ${3:-3.6}, ${KINDS:-{ 'bloodsucker_strong' \}})"; for i in $(seq 1 25); do timeout 5 $M log lines=1 filter=BOARDS 2>/dev/null | grep -qE "filming|nobody|no board" && break; sleep 0.4; done
c "time_factor ${SLOW:-0.13}"; for k in $(seq -w 1 ${SHOTS:-60}); do f=$(timeout 8 $M screenshot 2>/dev/null | tail -n 1); [ -f "$f" ] && mv "$f" "shots/door_$k.jpg"; done; c "time_factor 1"
c flush; L=$(ls -t ../../../game/_cover_/logs/*.log | grep -v lua | head -n 1); grep -aE "BOARDS|FATAL|RUNTIME|boards.lua|Unknown command" "$L" | sed 's/.*BOARDS //' | cut -c1-140 | tail -n 16; timeout 10 $M console quit >/dev/null 2>&1; while ps -W | grep -qi xrEngine; do sleep 1; done; bash cover.sh back; echo "door done $(date +%T)"
