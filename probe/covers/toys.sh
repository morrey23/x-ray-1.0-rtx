#!/bin/bash
# toys.sh [seconds] : bored dogs on the arena, the player is not seen. KIND="'boar_normal', 'boar_normal'" : others, but of one species, or they fight. Pictures toys_1..6 in shots
cd "$(dirname "$0")"; export MCP_PORT=3739 COOL=yes MODE=1280x720 FULL=off FPS=45 MINUTES=4; M="node ../../../game/mcp.js"; D=$(pwd -W); mkdir -p shots; T=${1:-45}
R=$(KEEP=1 bash cover.sh arena | head -1); echo "$R"; [ "$R" = ready ] || { bash cover.sh back; exit 1; }
c() { timeout 8 $M console "$1" >/dev/null 2>&1; sleep 0.2; }
for x in "g_god on" "run_string dofile([[$D/fight.lua]]) dofile([[$D/arena.lua]]) dofile([[$D/polygon.lua]]) dofile([[$D/toys.lua]])" "run_string level.disable_input()" "run_string toys.go({ ${KIND:-'dog_normal', 'dog_normal', 'dog_normal'} }, $T)"; do c "$x"; done
for k in 1 2 3 4 5 6; do sleep 7; f=$(timeout 8 $M screenshot 2>/dev/null | tail -n 1); [ -f "$f" ] && mv "$f" "shots/toys_$k.jpg"; done
for i in $(seq 1 30); do timeout 5 $M log lines=1 filter=TOYS 2>/dev/null | grep -q " end" && break; sleep 1; done
c flush; L=$(ls -t ../../../game/_cover_/logs/*.log | grep -v lua | head -n 1); grep -aE "TOYS|FATAL|RUNTIME|toys.lua|ignore_actor" "$L" | sed 's/.*TOYS //' | cut -c1-150; timeout 10 $M console quit >/dev/null 2>&1; while ps -W | grep -qi xrEngine; do sleep 1; done; bash cover.sh back; echo "toys done $(date +%T)"
