#!/bin/bash
v=$(basename "$1" .score); tool=$(python3 -I -c "import json;print(json.load(open('meta.json'))['tools']['$v'])")
case $tool in
  bass) bin=/tmp/claude-0/-home-user-Qr2/b075f5d3-1189-50cd-89c9-da236638e3e7/scratchpad/build/skweepy_bass_check_artefacts/Release/skweepy_bass_check;;
  kiwi) bin=/tmp/claude-0/-home-user-Qr2/b075f5d3-1189-50cd-89c9-da236638e3e7/scratchpad/build/skweepy_wt_check_artefacts/Release/skweepy_wt_check;;
  hyb) bin=/tmp/claude-0/-home-user-Qr2/b075f5d3-1189-50cd-89c9-da236638e3e7/scratchpad/build/skweepy_hyb_check_artefacts/Release/skweepy_hyb_check;;
  cheep) bin=/tmp/claude-0/-home-user-Qr2/b075f5d3-1189-50cd-89c9-da236638e3e7/scratchpad/build/skweepy_plugin_check_artefacts/Release/skweepy_plugin_check;;
esac
$bin --render "$1" "stems/$v.wav" > "stems/$v.log" 2>&1 </dev/null || echo "FAIL $v ($tool)"
