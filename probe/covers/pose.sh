#!/bin/bash
# pose.sh <name> <x> <y> <z> <dx> <dz> <crouch 0|1> <motion prefix> <AI node> : one stalker, one wall, one pose; pictures from the side and from the enemy
export MCP_PORT=3739; cd "$(dirname "$0")"; D=$(pwd -W); G=../../../game; mkdir -p shots
N=$1 X=$2 Y=$3 Z=$4 DX=$5 DZ=$6 C=$([ "$7" = 1 ] && echo true || echo false) P=$8 L=$9
run() { node $G/mcp.js console "run_string $1" >/dev/null; }
shot() { f=$(node $G/mcp.js screenshot | tail -1); mv "$f" "shots/${N}_$1.jpg" && echo "shots/${N}_$1.jpg"; }
B=$(case $N in *left|*up) echo 215;; *) echo 145;; esac)	# from behind, on the side he leans to
run "dofile([[$D/probe.lua]])"; sleep 0.3; run "cov.spawn($X,$Y,$Z,$L,$DX,$DZ,$C)"; sleep 1.5; run "cov.cam($DX,$DZ,$B,2.8)"; run "cov.gun()"; sleep 2
run "cov.play({[[${P}_idle_0]]})"; sleep 1; run "cov.where()"; shot side_hide
run "cov.play({[[${P}_attack_in_0]],[[${P}_attack_idle_0]]})"; sleep 0.5; shot side_move; sleep 2.2; run "cov.where()"; shot side_fire
run "cov.cam($DX,$DZ,10,4)"; sleep 0.8; shot enemy_fire
run "cov.play({[[${P}_attack_out_0]],[[${P}_idle_0]]})"; sleep 2.8; shot enemy_hide
run "cov.gone()"; sleep 0.3; node $G/mcp.js log lines=60 filter=COV | tail -3
