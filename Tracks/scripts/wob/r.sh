#!/bin/bash
B=/tmp/claude-0/-home-user-Qr2/b075f5d3-1189-50cd-89c9-da236638e3e7/scratchpad/build
f=$1; n=$(basename $f .score)
case $n in b_*) T=$B/skweepy_bass_check_artefacts/Release/skweepy_bass_check ;; m_*) T=$B/skweepy_hyb_check_artefacts/Release/skweepy_hyb_check ;; k_*) T=$B/skweepy_wt_check_artefacts/Release/skweepy_wt_check ;; *) T=$B/skweepy_plugin_check_artefacts/Release/skweepy_plugin_check ;; esac
$T --render $f stems/$n.wav > stems/$n.log 2>&1 || echo FAIL $n
