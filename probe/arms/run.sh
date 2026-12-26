#!/bin/bash
# run.sh <folder of make.sh> <body.ogf> <section> : how far the hands go from where the animation has them, 12 cm is the most
H="$(cd "$(dirname "$0")" && pwd)"; O="$1"; R="cr_idle_1:cr_torso_#_reload_0"; A="norm_idle_0:norm_torso_#_aim_0"; C="cr_idle_1:cr_torso_#_aim_0"; I="norm_idle_1:norm_torso_#_idle_1"
one() { node "$(cygpath -m "$H/feed.js")" "$O/frames.bin" "$body" "$gun" "$2" && printf "%-24s " "$1" && "$O/arms.exe" "$O/frames.bin" $3; }; body="$2"; gun="$3"
one "reload standing" "30;norm_idle_0:norm_torso_#_reload_0:6:reload"
one "reload crouched" "30;$R:6:reload"
one "wounded, reload" "30;dmg_norm_idle_0:dmg_norm_torso_#_reload_0:6:reload"
one "wounded, walks" "30;dmg_norm_walk_fwd_0:dmg_norm_torso_#_walk_0:6"
one "sits down, gets up" "30;$A:1,$C:1,$A:1,$R:1:reload,$I:1,$C:1"
one "turns round, runs" "30;norm_run_fwd_0:norm_torso_#_run_0:6;turn=3,2;speed=4;yaw=.8,1.3"
one "aims up and down" "30;$A:6;pitch=.9,2.5;yaw=.7,1.7"
one "crouched, up and down" "30;$C:3,$R:3:reload;pitch=.9,2.5"
one "barrel raised at a wall" "30;$A:6;lift=.87,2"
one "feet on a slope" "30;norm_walk_fwd_1:norm_torso_#_walk_1:6;legs=.15,1.5;speed=1.5"
one "back, hands, back" "30;$I:2:back,$I:2,$I:2:back"
one "10 frames in a second" "10;$R:6:reload;pitch=.6,2"
one "120 frames in a second" "120;$R:6:reload;pitch=.6,2"
one "somebody else pulls" "60;$A:7;turn=1,3" drag
