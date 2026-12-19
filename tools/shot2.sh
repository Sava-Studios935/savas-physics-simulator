#!/bin/bash
# usage: tools/shot2.sh out.png wait [extra env assignments...]   (waits; runs xdotool actions from $ACT if given)
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT=$1; WAIT=${2:-8}; shift 2
export DISPLAY=:99 WINEDEBUG=-all
pgrep -x Xvfb >/dev/null || { Xvfb :99 -screen 0 1600x960x24 +extension GLX >/dev/null 2>&1 & sleep 1; }
wineserver -k 2>/dev/null; sleep 1
( env FIZLAB_NOMAX=1 "$@" wine "$ROOT/build-win/SavasPhysicsSimulator.exe" >/tmp/wine.log 2>&1 & )
sleep $WAIT
if [ -n "$ACT" ]; then eval "$ACT"; sleep 1.5; fi
import -window root "$OUT"
wineserver -k 2>/dev/null
