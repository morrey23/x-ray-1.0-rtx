#!/bin/bash
# boards.sh [level] : a crate, a boar and a zombie against the boards that are nailed over the passages of a level
cd "$(dirname "$0")"; export MCP_PORT=3739 COOL=yes MODE=1280x720 FULL=off FPS=50 MINUTES=4; M="node ../../../game/mcp.js"; D=$(pwd -W); mkdir -p shots
R=$(KEEP=1 bash cover.sh new | head -1); echo "$R"; [ "$R" = ready ] || { bash cover.sh back; exit 1; }
c() { timeout 8 $M console "$1" >/dev/null 2>&1; sleep 0.3; }
c "g_god on"; c "jump_to_level ${1:-l07_military}"; for i in $(seq 1 70); do sleep 1; timeout 5 $M statistic 2>/dev/null | grep -q "level: ${1:-l07_military}" && break; done; sleep 4
for x in "g_god on" "run_string dofile([[$D/fight.lua]]) dofile([[$D/arena.lua]]) dofile([[$D/polygon.lua]]) dofile([[$D/boards.lua]])" "run_string level.disable_input()" "run_string boards.find()"; do c "$x"; done
k=1; for w in ${KINDS:-crate boar_normal zombie_normal}; do c "run_string boards.go($k, '$w')"; for i in $(seq 1 14); do sleep 1; [ $i = 2 ] && { f=$(timeout 8 $M screenshot 2>/dev/null | tail -n 1); [ -f "$f" ] && mv "$f" "shots/boards_$k.jpg"; }; timeout 5 $M log lines=1 filter=BOARDS 2>/dev/null | grep -qE "board $k against|nobody walks|no board" && break; done; f=$(timeout 8 $M screenshot 2>/dev/null | tail -n 1); [ -f "$f" ] && mv "$f" "shots/boards_end_$k.jpg"; c "run_string if boards.last then alife():release(alife():object(boards.last), true) boards.last = nil end"; k=$((k + 1)); done
c flush; L=$(ls -t ../../../game/_cover_/logs/*.log | grep -v lua | head -n 1); grep -aE "BOARDS|FATAL|RUNTIME|boards.lua" "$L" | sed 's/.*BOARDS //' | cut -c1-150; timeout 10 $M console quit >/dev/null 2>&1; while ps -W | grep -qi xrEngine; do sleep 1; done; bash cover.sh back; echo "boards done $(date +%T)"
