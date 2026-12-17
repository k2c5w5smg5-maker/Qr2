#!/bin/bash
# renders one score with the plug-in that plays it (the third word of the file name says which)
B=/tmp/claude-0/-home-user-Qr2/b075f5d3-1189-50cd-89c9-da236638e3e7/scratchpad/build
v=$(basename "$1" .score); tool=$(echo "$v" | cut -d_ -f3)
case $tool in
  bass) bin=$B/skweepy_bass_check_artefacts/Release/skweepy_bass_check;;
  kiwi) bin=$B/skweepy_wt_check_artefacts/Release/skweepy_wt_check;;
  hyb) bin=$B/skweepy_hyb_check_artefacts/Release/skweepy_hyb_check;;
  mag) bin=$B/skweepy_magpipes_check_artefacts/Release/skweepy_magpipes_check;;
  cheep) bin=$B/skweepy_plugin_check_artefacts/Release/skweepy_plugin_check;;
  nj) bin=$B/skweepy_nightjar_check_artefacts/Release/skweepy_nightjar_check;;
esac
$bin --render "$1" "stems/$v.wav" > "stems/$v.log" 2>&1 </dev/null || echo "FAIL $v"
