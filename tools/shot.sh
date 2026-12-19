#!/bin/bash
# usage: tools/shot.sh out.png [wait_seconds] [shell commands run while the app is up]
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT=${1:-/tmp/shot.png}; WAIT=${2:-6}; shift 2
export DISPLAY=:99 WINEDEBUG=-all
pgrep -x Xvfb >/dev/null || { Xvfb :99 -screen 0 1600x960x24 +extension GLX >/dev/null 2>&1 & sleep 1; }
env FIZLAB_NOMAX=1 ${TAB:+FIZLAB_TAB=$TAB} ${PRESET:+FIZLAB_PRESET=$PRESET} wine "$ROOT/build-win/SavasPhysicsSimulator.exe" >/tmp/wine.log 2>&1 &
PID=$!
sleep $WAIT
if [ $# -gt 0 ]; then eval "$@"; fi
import -window root "$OUT"
kill $PID 2>/dev/null; wineserver -k 2>/dev/null
