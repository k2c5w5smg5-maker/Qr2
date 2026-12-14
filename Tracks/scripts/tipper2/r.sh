#!/bin/bash
f=$1; n=$(basename $f .score); n=${n%.*}
case $f in *.k.score) /tmp/claude-0/-home-user-Qr2/b075f5d3-1189-50cd-89c9-da236638e3e7/scratchpad/build/skweepy_wt_check_artefacts/Release/skweepy_wt_check --render $f stems_new/$n.wav ;; *) /tmp/claude-0/-home-user-Qr2/b075f5d3-1189-50cd-89c9-da236638e3e7/scratchpad/build/skweepy_plugin_check_artefacts/Release/skweepy_plugin_check --render $f stems_new/$n.wav ;; esac > stems_new/$n.log 2>&1 || echo FAIL $n
