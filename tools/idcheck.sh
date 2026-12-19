#!/bin/bash
# usage: tools/idcheck.sh  - opens every screen in every language and logs widgets sharing an ID (no mouse needed)
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
export DISPLAY=:99 WINEDEBUG=-all
pgrep -x Xvfb >/dev/null || { Xvfb :99 -screen 0 1600x960x24 +extension GLX >/dev/null 2>&1 & sleep 1; }
rm -f /tmp/idcheck.txt
for L in 0 1 2 3 4 5; do for T in 0 1 2 3 4 5 6 7 8 9 10 11 12; do
  wineserver -k 2>/dev/null; sleep 0.5
  rm -f /tmp/idc.txt
  ( env FIZLAB_NOMAX=1 FIZLAB_NOSPLASH=1 FIZLAB_TAB=$T FIZLAB_LANG=$L FIZLAB_ERRLOG='Z:\tmp\idc.txt' timeout 9 wine "$ROOT/build-win/SavasPhysicsSimulator.exe" >/dev/null 2>&1 )
  [ -f /tmp/idc.txt ] && sed "s/^/lang $L tab $T: /" /tmp/idc.txt >> /tmp/idcheck.txt
done; done
wineserver -k 2>/dev/null
echo "IDCHECK DONE: $(wc -l < /tmp/idcheck.txt 2>/dev/null || echo 0) conflicts"
