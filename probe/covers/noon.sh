#!/bin/bash
# noon.sh [hour] : makes it eleven o'clock, or the hour, in the running probe copy and takes the indicators off the screen
export MCP_PORT=3739; M="node $(dirname "$0")/../../../game/mcp.js"
for c in "g_god on" "hud_weapon off" "run_string level.hide_indicators()" "time_factor 6000"; do $M console "$c" >/dev/null; done
for i in $(seq 1 60); do $M console 'run_string log("COV hour " .. level.get_time_hours())' >/dev/null; sleep 0.25; h=$($M log lines=8 filter="COV hour" | tail -1 | grep -oE "[0-9]+$"); [ "$h" = "${1:-11}" ] && break; done
$M console "time_factor 10" >/dev/null; echo "hour $h"
