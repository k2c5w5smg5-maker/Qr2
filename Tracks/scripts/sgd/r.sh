#!/bin/bash
B=/tmp/claude-0/-home-user-Qr2/b075f5d3-1189-50cd-89c9-da236638e3e7/scratchpad/build
f=$1; n=$(basename $f .score); n=${n%.*}
case $f in *.b.score) $B/skweepy_bass_check_artefacts/Release/skweepy_bass_check --render $f stems/$n.wav ;; *) $B/skweepy_plugin_check_artefacts/Release/skweepy_plugin_check --render $f stems/$n.wav ;; esac > stems/$n.log 2>&1 || echo FAIL $n
