#!/bin/bash
# gore.sh : what comes off by shots, to be filmed : the whole screen, a sunny day, no words on the picture, a free camera, every 14 seconds three men more
# HOUR=11 : the time of the day. WEATHER=default_clear_sky_rain : another one. EVERY=14 : seconds
cd "$(dirname "$0")"; export MCP_PORT=3739 FPS=60 MINUTES=40 HOT=87 MODE=${MODE:-1600x900} FULL=${FULL:-off} EXTRA="-center_screen $EXTRA"; M="node ../../../game/mcp.js"; D=$(pwd -W); R=$(KEEP=1 bash cover.sh new | head -1); echo "$R"; [ "$R" = ready ] || exit 1
c() { timeout 12 $M console "$1" >/dev/null 2>&1; }; lua() { c "run_string $1"; sleep 0.4; }; W=${WEATHER:-default_clear_sky}
for x in "g_god on" "ai_ignore_actor on" "hud_weapon off" "fog_kind 0" "r5_scene_height ${LINES_:-720}"; do c "$x"; done
lua "dofile([[$D/road.lua]]) dofile([[$D/gore.lua]]) road.eye(4.5,0.9,0.22) level.hide_indicators()"
lua "level.set_time_factor(4000)"; for i in $(seq 1 60); do lua 'log("HOUR "..level.get_time_hours())'; h=$($M log lines=1 filter=HOUR | grep -oE 'HOUR [0-9]+' | cut -d' ' -f2); [ "$h" = "${HOUR:-11}" ] && break; done
lua "level.set_time_factor(1) level.set_weather('$W',true) gore.weather='$W'"; sleep 2; lua "road.eye(4.5,0.9,0.22) gore.film(${EVERY:-14})"; sleep 5
f=$(timeout 8 $M screenshot 2>/dev/null | tail -1); [ -f "$f" ] && mkdir -p shots && mv "$f" shots/gore_first.jpg
c "demo_record gore"; $M log lines=1 filter="GORE a wave" 2>/dev/null | grep wave | cut -c1-80 && echo "the scene goes on $(date +%T)" || echo "the scene was closed"
while ps -W | grep -qi xrEngine; do sleep 3; done; sleep 2; bash cover.sh back
