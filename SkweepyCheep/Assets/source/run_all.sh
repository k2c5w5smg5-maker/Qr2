#!/bin/bash
# Re-generate the whole celestial art set.
#   ./run_all.sh [workdir] [assetsdir]
# workdir  : scratch folder for the venv and the raw EXR frames (default /tmp/skweepy-art)
# assetsdir: where the final files go (default: the folder above this script)
# Needs Blender 4.0.x on PATH (Cycles, CPU) and python3. Takes about 50 min on 4 CPU cores.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
WORK=${1:-/tmp/skweepy-art}
ASSETS=${2:-$(dirname "$HERE")}
RAW=$WORK/raw
mkdir -p "$RAW"
if [ ! -x "$WORK/venv/bin/python" ]; then
  python3 -m venv "$WORK/venv"
  "$WORK/venv/bin/pip" install -q numpy Pillow OpenEXR scipy imagequant zopfli
fi
PY=$WORK/venv/bin/python
B="blender -b --factory-startup -P"
$B "$HERE/knob.py"   -- "$RAW/knob"   all 96
$B "$HERE/orb.py"    -- "$RAW/orb"    384
$B "$HERE/fader.py"  -- "$RAW/fader"  256
$B "$HERE/eye.py"    -- "$RAW/eye"    all 112 512
$B "$HERE/ophan.py"  -- "$RAW/ophan"  all 128 448
$B "$HERE/seraph.py" -- "$RAW/seraph" all 96 448
"$PY" "$HERE/build.py" "$RAW" "$ASSETS"
"$PY" "$HERE/sky.py" "$ASSETS/sky.jpg"
"$PY" "$HERE/contact.py" "$ASSETS"
