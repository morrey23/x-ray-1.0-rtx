#!/bin/bash
# barrels.sh <numbers> : in the running probe copy (a save of Yantar, things.find() done) a soldier fights from behind these barrels, prints what he chose
cd "$(dirname "$0")"; export MCP_PORT=3739; M="node ../../../game/mcp.js"; L=../../../game/_cover_/logs/xray_max.log
for k in "$@"; do $M console "run_string log([[=== barrel $k]]) things.fight($k)" >/dev/null 2>&1; sleep 7; $M console "run_string fight.where(1)" >/dev/null 2>&1; sleep 0.5; f=$($M screenshot 2>/dev/null | tail -1); [ -f "$f" ] && mv "$f" shots/barrel_$k.jpg; done
$M console flush >/dev/null 2>&1; sed -n '/=== barrel/,$p' $L | grep -E "=== |PROBE.*soldier|FIGHT 1|\.script" | sed -E 's/PROBE_THING \S+/THING/; s/, short.*//; s/PROBE esc_soldier_respawn_[0-9]+/PROBE/' | cut -c1-170 | uniq
