#!/bin/bash
# watch.sh <seconds> [look] : follows the soldiers of fight.lua in the running probe copy, the log goes to the disk at every step
export MCP_PORT=3739; M="node $(dirname "$0")/../../../game/mcp.js"
for i in $(seq 1 $1); do $M console "run_string fight.where(${2:-})" >/dev/null 2>&1 || { echo "the game is gone after $i s"; break; }; $M console flush >/dev/null 2>&1; sleep 0.8; done
