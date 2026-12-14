#!/bin/bash
n=$(basename "$1" .score); ./render_bin --render "$1" "stems/$n.wav" > "stems/$n.log" 2>&1 || echo "FAIL $n"
