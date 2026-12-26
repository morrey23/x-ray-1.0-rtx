#!/bin/bash
# contacts.sh [name] : in the running copy puts the actor beside the nearest people, counts who has a PDA and takes a picture of the page of contacts (key H)
HERE=$(cd "$(dirname "$0")" && pwd -W); cd "$HERE/../../../game" || exit 1; export MCP_PORT=${MCP_PORT:-3739}; SHOT="$HERE/shots/contacts_${1:-now}.jpg"
node mcp.js console "run_string dofile([[$HERE/contacts.lua]])" >/dev/null; sleep 6
node mcp.js key code=35 >/dev/null; sleep 2; f=$(node mcp.js screenshot 2>/dev/null | tail -1); [ -f "$f" ] && mkdir -p "$HERE/shots" && mv "$f" "$SHOT" && echo "$SHOT"
node mcp.js key code=1 >/dev/null; node mcp.js console flush >/dev/null; grep -a PDA_CHECK "$(ls -t _cover_/logs/*.log | grep -v lua | head -1)" | tail -1
