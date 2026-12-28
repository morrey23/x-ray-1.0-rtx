#!/bin/bash
# hands.sh [section] : the keys of the player are pressed by the tool of the game : takes the thing, carries it, turns, throws it into a man. Pictures hands_1..4 in shots
cd "$(dirname "$0")"; export MCP_PORT=3739 MODE=1280x720 FULL=off FPS=45 MINUTES=5; M="node ../../../game/mcp.js"; D=$(pwd -W); mkdir -p shots
R=$(KEEP=1 bash cover.sh arena | head -1); echo "$R"; [ "$R" = ready ] || { bash cover.sh back; exit 1; }
c() { timeout 12 $M console "$1" >/dev/null 2>&1; sleep 0.3; }
shot() { f=$(timeout 8 $M screenshot 2>/dev/null | tail -1); [ -f "$f" ] && mv "$f" "shots/hands_$1.jpg"; }
say() { timeout 5 $M log lines=${1:-1} filter=HANDS 2>/dev/null | sed 's/.*HANDS //'; }
# the look goes down or up till it is where it has to be
aim() { for i in 1 2 3 4 5 6 7 8; do c "run_string hands.aim($1)"; read -r now want <<< "$(say | sed -E 's/pitch (\S+) wanted (\S+),.*/\1 \2/')"; d=$(node -e 'const e=Math.asin(+process.argv[1])-Math.asin(+process.argv[2]);console.log(Math.abs(e)<.03?0:Math.round(e*'${K:-300}'))' -- "$now" "$want"); [ "$d" = 0 ] && break; timeout 5 $M mouse x=0 y=$d >/dev/null; sleep 0.3; done; say; }
for x in "g_god on" "run_string dofile([[$D/fight.lua]]) dofile([[$D/arena.lua]]) dofile([[$D/objects.lua]]) dofile([[$D/polygon.lua]]) dofile([[$D/hands.lua]])" "run_string hands.go(${1:+[[$1]]})"; do c "$x"; done
for i in $(seq 1 12); do say | grep -q ready && break; sleep 1; done; say
aim; shot 1; c "run_string hands.tell('before')"; say
$M key 33 >/dev/null; sleep 1.2; c "run_string hands.tell('taken')"; say; shot 2
timeout 5 $M mouse x=200 y=0 >/dev/null; sleep 1; c "run_string hands.tell('turned')"; say
c "run_string hands.face(1, 0)"; sleep 1; aim 1.1; c "run_string hands.tell('before the throw')"; say; shot 3
c "run_string hands.watch(2500)"; $M key 337 >/dev/null; sleep 0.4; shot 4; sleep 2.5; say 30
c flush; L=$(ls -t ../../../game/_cover_/logs/*.log | grep -v lua | head -1); grep -aE "SCRIPT RUNTIME|hands.lua|FATAL" "$L" | head -4 | cut -c1-200; timeout 10 $M console quit >/dev/null 2>&1
while ps -W | grep -qi xrEngine; do sleep 1; done; sleep 1; bash cover.sh back; echo "hands done $(date +%T)"
