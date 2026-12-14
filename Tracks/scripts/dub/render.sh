#!/bin/bash
# renders every score in scores/ to stems/ (two at a time: the composers are using the other cores)
X=../build/skweepy_wt_check_artefacts/Release/skweepy_wt_check
cd "$(dirname "$0")"
ls scores/*.score | xargs -P ${1:-2} -I{} sh -c 'n=$(basename {} .score); '$X' --render {} stems/$n.wav > stems/$n.log 2>&1 || echo "FAIL $n"'
grep -h rendered stems/*.log | sed 's|.*/stems/||' | tr '\n' ';' | cut -c1-900
