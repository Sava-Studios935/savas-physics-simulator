#!/bin/bash
# usage: tools/sweep.sh <tabIdx> [lang]  - hovers over a grid of the window under Wine and logs ImGui programmer errors to /tmp/imerr_<tab>.txt
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
T=$1; L=${2:-0}
export DISPLAY=:99 WINEDEBUG=-all
pgrep -x Xvfb >/dev/null || { Xvfb :99 -screen 0 1600x960x24 +extension GLX >/dev/null 2>&1 & sleep 1; }
wineserver -k 2>/dev/null; sleep 1
rm -f /tmp/imerr_$T.txt
( env FIZLAB_NOMAX=1 FIZLAB_NOSPLASH=1 FIZLAB_TAB=$T FIZLAB_LANG=$L FIZLAB_ERRLOG="Z:\\tmp\\imerr_$T.txt" wine "$ROOT/build-win/SavasPhysicsSimulator.exe" >/tmp/wine_$T.log 2>&1 & )
sleep 7
for y in $(seq 100 24 890); do for x in $(seq 20 70 1480); do xdotool mousemove $x $y; sleep 0.11; done; done
sleep 1
wineserver -k 2>/dev/null
echo "tab $T: $(wc -l < /tmp/imerr_$T.txt 2>/dev/null || echo 0) error lines"
