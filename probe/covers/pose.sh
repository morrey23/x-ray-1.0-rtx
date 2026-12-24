#!/bin/bash
# pose.sh <name> <x> <y> <z> <dx> <dz> <crouch 0|1> <motion prefix> [idle suffix] : one stalker, one wall, one pose; pictures from the side and from the enemy
export MCP_PORT=3739; cd "$(dirname "$0")"; D=$(pwd -W); G=../../../game; mkdir -p shots
N=$1 X=$2 Y=$3 Z=$4 DX=$5 DZ=$6 C=$([ "$7" = 1 ] && echo true || echo false) P=$8
run() { node $G/mcp.js console "run_string $1" >/dev/null; }
shot() { f=$(node $G/mcp.js screenshot | tail -1); mv "$f" "shots/${N}_$1.jpg" && echo "shots/${N}_$1.jpg"; }
run "dofile([[$D/probe.lua]])"; sleep 0.3; run "cov.spawn($X,$Y,$Z)"; run "cov.cam($DX,$DZ,100,3.2)"; sleep 3
run "cov.arm()"; sleep 1.5; run "cov.hold($DX,$DZ,$C)"; sleep 2.5
run "cov.play({[[${P}_idle_0]]})"; sleep 1.2; run "cov.where()"; shot side_hide
run "cov.play({[[${P}_attack_in_0]],[[${P}_attack_idle_0]]})"; sleep 0.5; shot side_move; sleep 2.2; run "cov.where()"; shot side_fire
run "cov.cam($DX,$DZ,10,5)"; sleep 0.8; shot enemy_fire
run "cov.play({[[${P}_attack_out_0]],[[${P}_idle_0]]})"; sleep 2.8; shot enemy_hide
run "cov.gone()"; sleep 0.3; node $G/mcp.js log lines=60 filter=COV | tail -8; node $G/mcp.js log lines=60 filter=! | tail -4
