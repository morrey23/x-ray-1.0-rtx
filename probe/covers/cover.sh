#!/bin/bash
# cover.sh [save|new] : a separate copy of the game for the cover probe, port 3739. It never touches the copy on 3738 nor the player's game:
# COOL=yes : without the rays and with a small picture, for a fight that nobody looks at the card stays cold.
# it refuses to start while any other game runs, and its guard closes it when another one appears or the card gets hot.
HERE=$(cd "$(dirname "$0")" && pwd -W); cd "$(dirname "$0")/../../../game"; export MCP_PORT=3739; SAVE=${1:-new}
# tasklist asks a service of Windows that may hang for minutes, ps does not
running() { ps -W | grep -ci xrEngine; }
# a question that hangs is not a cold card : without an answer it is taken for hot
heat() { local t=$(timeout 10 nvidia-smi --query-gpu=temperature.gpu --format=csv,noheader | cut -d. -f1); echo "${t:-99}"; }
if node mcp.js statistic >/dev/null 2>&1; then timeout 10 node mcp.js console quit >/dev/null 2>&1; for i in $(seq 1 20); do [ "$(running)" = 0 ] && break; sleep 0.5; done; fi
[ "$(running)" = 0 ] || { echo "another game runs, not started"; exit 1; }
mkdir -p bin_cover _cover_/savedgames _cover_/logs
# the engine, the renderers and their shaders are the ones that the player has, the game library is of the covers branch or of FROM
[ -f bin_cover/xrEngine.exe ] || cp bin_mcp/*.{dll,exe} bin_cover/
cp -u bin_ready/*.{dll,exe} bin_cover/; rm -rf _cover_/shaders; cp -r gamedata/shaders _cover_/
E=${FROM:-../engine_covers};	# FROM=../engine : the common tree
[ -d $E/gamedata/shaders ] && cp -r $E/gamedata/shaders/. _cover_/shaders/	# the renderer of the branch needs its own
 cp $E/binaries/Release/xrGame.{dll,pdb} bin_cover/ || exit 1
[ -f $E/binaries/Release/xrRender_R5.dll ] && cp $E/binaries/Release/xrRender_R5.dll bin_cover/	# the branch may have changed what the game asks of the renderer
[ -f $E/binaries/Release/xrEngine.exe ] && cp $E/binaries/Release/xrEngine.exe bin_cover/	# and the engine itself
[ -f $E/binaries/Release/ode.dll ] && cp $E/binaries/Release/ode.dll bin_cover/	# the game and the physics know the same contact
[ -f $E/binaries/Release/xrGameSpy.dll ] && cp $E/binaries/Release/xrGameSpy.dll bin_cover/	# it knows the version of the game
# the configs and scripts of the branch lie in the common gamedata only while the probe copy starts : the player's game has an older library
B=_cover_/common; [ -d $B ] && [ "$SAVE" != back ] && { echo "the common files were not given back, look into $B"; exit 1; }
give() { mkdir -p $B/old; node "$HERE/give.js" "$E/gamedata" gamedata $B; }
take_back() { [ -d $B ] || return; [ -f $B/new ] && while read -r x; do rm -f "gamedata/$x"; done < $B/new; cp -rp $B/old/. gamedata/ && rm -rf $B; }
[ "$SAVE" = back ] && { take_back; exit 0; }
[ "$KEEP" ] || trap take_back EXIT; give	# KEEP=1 : till bash cover.sh back, a change of the level reads the scripts again
sed 's/_mcp_/_cover_/' fsgame_mcp.ltx > fsgame_cover.ltx
sed -e 's/^renderer .*/renderer renderer_r5/' -e "s/^rs_fps_limit .*/rs_fps_limit ${FPS:-30}/" -e 's/^rs_always_active .*/rs_always_active on/' -e 's/^r__wallmark_ttl .*/r__wallmark_ttl 300/' -e 's/^r2_sun_quality .*/r2_sun_quality st_opt_low/' -e 's/^r2_sun_shafts .*/r2_sun_shafts st_opt_off/' _mcp_/user.ltx > _cover_/user.ltx
[ "$MODE" ] && sed -i -E "s/^vid_mode .*/vid_mode $MODE/; s/^rs_fullscreen .*/rs_fullscreen ${FULL:-on}/" _cover_/user.ltx	# MODE=1920x1080 : the whole screen, FULL=off : a window of this size, so that it can be recorded
[ "$COOL" ] && sed -i -E 's/^(r5_(bounce|mirror|air|smoke)_rays) .*/\1 off/; s/^r5_scene_height .*/r5_scene_height 360/' _cover_/user.ltx
[ "$SAVE" = new ] && START="server(all/single/alife/new)" || { cp -n _mcp_/savedgames/$SAVE.* _cover_/savedgames/ 2>/dev/null; START="server($SAVE/single/alife/load)"; }
for i in $(seq 1 25); do [ "$(heat)" -le 72 ] && break; sleep 1; done
(./bin_cover/xrEngine.exe -nointro -fsltx fsgame_cover.ltx -mcp_port $MCP_PORT $EXTRA -start "$START" "client(localhost)" >/dev/null 2>&1; echo "$(date +%T) the game ended with $?" >> _cover_/cool.log) &
( end=$(( $(date +%s) + ${MINUTES:-8} * 60 )); sleep 8
  while [ "$(running)" -gt 0 ]; do t=$(heat); echo "$(date +%T) $t" >> _cover_/cool.log
    if [ "$(running)" -gt 1 ] || [ "$t" -gt ${HOT:-82} ] || [ "$(date +%s)" -gt $end ]; then echo "$(date +%T) closed: games $(running), $t degrees" >> _cover_/cool.log; timeout 10 node mcp.js console quit >/dev/null 2>&1; break; fi; sleep 4; done ) >/dev/null 2>&1 &
for i in $(seq 1 45); do sleep 1; s=$(node mcp.js statistic 2>/dev/null)
  echo "$s" | grep -q 'level: l' && echo "$s" | grep -q 'left: 0' && { sleep 4; echo "ready"; echo "$s"; exit 0; }
  [ $i -gt 8 ] && [ "$(running)" = 0 ] && break; done
echo "not ready"; tail -25 _cover_/logs/*.log
