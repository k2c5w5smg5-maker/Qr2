#!/bin/bash
S=/tmp/claude-0/-home-user-Qr2/b075f5d3-1189-50cd-89c9-da236638e3e7/scratchpad
r() { cd $S/$1 && python3 -I $2 > ${2%.py}.log 2>&1 </dev/null && echo "OK $1/$2 $(date +%T)" || echo "FAIL $1/$2"; }
( r cel2 mix_eq.py; r tipper2 mix_clean_eq.py; r sgd mix_eq.py; r halo mix_eq.py ) &
( r jazz3 mix_eq.py; cd $S/jazz3 && python3 -I post_calm.py 89,91,101 > post_calm_eq.log 2>&1 </dev/null && echo "OK calm"; r tipper5 mix_eq.py; r fus mix_eq.py ) &
( r fus2 mix_eq.py; r remix mix_fl_eq.py; r halo3 mix_eq.py ) &
wait
