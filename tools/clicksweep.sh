#!/bin/bash
# usage: tools/clicksweep.sh <tabIdx> [lang] - clicks a grid of points in the content area under Wine; reports ImGui errors and whether the program survived
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
T=$1; L=${2:-0}
export DISPLAY=:99 WINEDEBUG=-all
pgrep -x Xvfb >/dev/null || { Xvfb :99 -screen 0 1600x960x24 +extension GLX >/dev/null 2>&1 & sleep 1; }
wineserver -k 2>/dev/null; sleep 1
rm -f /tmp/imerr_c$T.txt
( env FIZLAB_NOMAX=1 FIZLAB_NOSPLASH=1 FIZLAB_TAB=$T FIZLAB_LANG=$L FIZLAB_ERRLOG="Z:\\tmp\\imerr_c$T.txt" FIZLAB_PERF="Z:\\tmp\\perf_c$T.txt" wine "$ROOT/build-win/SavasPhysicsSimulator.exe" >/tmp/wine_c$T.log 2>&1 & )
sleep 7
for y in $(seq 110 22 890); do for x in $(seq 24 52 1470); do xdotool mousemove $x $y click 1; sleep 0.05; done; done
sleep 1
mkdir -p /tmp/sh
import -window root /tmp/sh/click_$T.png
ALIVE=$(pgrep -f SavasPhysicsSimulator.exe | wc -l)
wineserver -k 2>/dev/null
echo "tab $T: alive=$ALIVE errors=$(cat /tmp/imerr_c$T.txt 2>/dev/null | wc -l) perf: $(tail -2 /tmp/perf_c$T.txt 2>/dev/null | tr '\n' ' ')"
