#!/bin/bash
# catch.sh <file> : waits at the running probe copy with a debugger, when it falls the stack goes to the file and the game is closed
cd "$(dirname "$0")/../../../game"; P=$(powershell -NoProfile -Command "(Get-CimInstance Win32_Process -Filter \"Name='xrEngine.exe'\" | Where-Object { \$_.CommandLine -match 'fsgame_cover' }).ProcessId" | tr -d '\r')
[ "$P" ] || { echo "the probe copy does not run"; exit 1; }
"/c/Program Files (x86)/Windows Kits/10/Debuggers/x64/cdb.exe" -p $P -y "$(pwd -W | tr / '\\')\\bin_cover" -c ".symopt+0x40; sxd ld; sxd ud; sxn eh; sxn e06d7363; sxe -c \".echo FELL; r; dps @rsp L180; q\" av; sxe -c \".echo FELL; kn 40; q\" sov; bp ntdll!NtTerminateProcess \".echo ENDS; kn 40; q\"; g" > "$1" 2>&1
