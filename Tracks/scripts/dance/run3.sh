#!/bin/bash
set -e
cd /tmp/claude-0/-home-user-Qr2/b075f5d3-1189-50cd-89c9-da236638e3e7/scratchpad/dance
B=/tmp/claude-0/-home-user-Qr2/b075f5d3-1189-50cd-89c9-da236638e3e7/scratchpad/build
ls scores/*.score | grep -v double | xargs -P 6 -n 1 ./render.sh
for s in 05 06; do $B/skweepy_songbird_check_artefacts/Release/skweepy_songbird_check --render stems/s${s}_vox_kiwi_vocallead.wav song/s$s.mid "Strict and Steady" </dev/null | tail -1; done
python3 -I songbird.py
ls scores/*double*.score | xargs -P 2 -n 1 ./render.sh
grep -l "nknown\|rror" stems/*.log || echo "no render errors"
python3 -I mix.py > mix.log 2>&1 </dev/null
tail -25 mix.log
