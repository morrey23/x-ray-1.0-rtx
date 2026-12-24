#!/bin/bash
# cover.sh [save|new] : a separate copy of the game for the cover probe, port 3739. It never touches the copy on 3738 nor the player's game:
# it refuses to start while any other game runs, and its guard closes it when another one appears or the card gets hot.
cd "$(dirname "$0")/../../../game"; export MCP_PORT=3739; SAVE=${1:-new}
running() { tasklist 2>/dev/null | grep -ci xrEngine; }
if node mcp.js statistic >/dev/null 2>&1; then node mcp.js console quit >/dev/null 2>&1; for i in $(seq 1 20); do [ "$(running)" = 0 ] && break; sleep 0.5; done; fi
[ "$(running)" = 0 ] || { echo "another game runs, not started"; exit 1; }
mkdir -p bin_cover _cover_/savedgames _cover_/logs
[ -f bin_cover/xrEngine.exe ] || cp bin_mcp/*.{dll,exe,pdb} bin_cover/
E=../engine_covers; [ -f $E/binaries/Release/xrGame.dll ] && cp $E/binaries/Release/xrGame.{dll,pdb} bin_cover/	# the game library of the covers branch
cp -r $E/gamedata/config/misc $E/gamedata/config/creatures gamedata/config/
cp $E/gamedata/scripts/*.script gamedata/scripts/
[ -d _cover_/shaders ] || cp -r _mcp_/shaders _cover_/
sed 's/_mcp_/_cover_/' fsgame_mcp.ltx > fsgame_cover.ltx
sed -e 's/^renderer .*/renderer renderer_r5/' -e 's/^rs_fps_limit .*/rs_fps_limit 30/' -e 's/^rs_always_active .*/rs_always_active on/' -e 's/^r2_sun_quality .*/r2_sun_quality st_opt_low/' -e 's/^r2_sun_shafts .*/r2_sun_shafts st_opt_off/' _mcp_/user.ltx > _cover_/user.ltx
[ "$SAVE" = new ] && START="server(all/single/alife/new)" || { cp -n _mcp_/savedgames/$SAVE.* _cover_/savedgames/ 2>/dev/null; START="server($SAVE/single/alife/load)"; }
for i in $(seq 1 25); do [ "$(nvidia-smi --query-gpu=temperature.gpu --format=csv,noheader | cut -d. -f1)" -le 72 ] && break; sleep 1; done
(./bin_cover/xrEngine.exe -nointro -fsltx fsgame_cover.ltx -mcp_port $MCP_PORT -start "$START" "client(localhost)" >/dev/null 2>&1 &)
( end=$(( $(date +%s) + 480 )); sleep 8
  while [ "$(running)" -gt 0 ]; do t=$(nvidia-smi --query-gpu=temperature.gpu --format=csv,noheader | cut -d. -f1); echo "$(date +%T) $t" >> _cover_/cool.log
    if [ "$(running)" -gt 1 ] || [ "$t" -gt 82 ] || [ "$(date +%s)" -gt $end ]; then echo "$(date +%T) closed: games $(running), $t degrees" >> _cover_/cool.log; node mcp.js console quit >/dev/null 2>&1; break; fi; sleep 4; done ) >/dev/null 2>&1 &
for i in $(seq 1 45); do sleep 1; s=$(node mcp.js statistic 2>/dev/null)
  echo "$s" | grep -q 'level: l' && echo "$s" | grep -q 'left: 0' && { echo "ready"; echo "$s"; exit 0; }
  [ $i -gt 8 ] && [ "$(running)" = 0 ] && break; done
echo "not ready"; tail -25 _cover_/logs/*.log
