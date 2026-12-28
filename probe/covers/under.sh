#!/bin/bash
# under.sh : a crate is taken away from under a box, the box has to fall. A small cool window, less than a minute
cd "$(dirname "$0")"; export MCP_PORT=3739 COOL=yes MODE=1024x576 FULL=off FPS=45 MINUTES=3; M="node ../../../game/mcp.js"; D=$(pwd -W)
R=$(KEEP=1 bash cover.sh arena | head -1); echo "$R"; [ "$R" = ready ] || { bash cover.sh back; exit 1; }
c() { timeout 12 $M console "$1" >/dev/null 2>&1; sleep 0.3; }
say() { timeout 5 $M log lines=${1:-1} filter=HANDS 2>/dev/null | sed 's/.*HANDS //'; }
for x in "g_god on" "run_string dofile([[$D/fight.lua]]) dofile([[$D/arena.lua]]) dofile([[$D/objects.lua]]) dofile([[$D/polygon.lua]]) dofile([[$D/hands.lua]])" "run_string hands.go()"; do c "$x"; done
for i in $(seq 1 12); do say | grep -q ready && break; sleep 1; done
timeout 5 $M mouse x=0 y=45 >/dev/null; c "run_string hands.under()"; for i in $(seq 1 8); do say | grep -q "the box lies" && break; sleep 1; done; say
$M key 33 >/dev/null; sleep 1; c "run_string hands.fallen('a second after')"; say; timeout 5 $M mouse x=500 y=0 >/dev/null; sleep 1.5; c "run_string hands.fallen('he has turned away')"; say; c "run_string hands.tell('the crate')"; say
$M console flush >/dev/null 2>&1; timeout 10 $M console quit >/dev/null 2>&1; while ps -W | grep -qi xrEngine; do sleep 1; done; bash cover.sh back; echo "under done $(date +%T)"
