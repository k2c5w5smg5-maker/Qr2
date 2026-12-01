"""Per-asset post settings (bloom + tone mapping) shared by preview.py and build.py."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from post import *

PRESETS = {
    # emit_gain scales the Emit pass that feeds the bloom; thresh/thresh_gain add very bright
    # non-emissive pixels (e.g. light seen through glass); sigmas in output pixels.
    'knob':  dict(emit_gain=0.06, thresh=None, thresh_gain=0.0, sigmas=(1.2, 3.0), weights=(0.6, 0.4), glow_gain=1.0),
    'orb':   dict(emit_gain=0.10, thresh=3.0, thresh_gain=0.05, sigmas=(2, 5, 11), weights=(0.5, 0.35, 0.25), glow_gain=1.0),
    'fader': dict(emit_gain=0.0, thresh=None, thresh_gain=0.0, sigmas=(1,), weights=(0,), glow_gain=0.0),
    'eye':   dict(emit_gain=0.05, thresh=None, thresh_gain=0.0, sigmas=(2, 6, 14), weights=(0.5, 0.35, 0.3), glow_gain=1.0),
    'ophan': dict(emit_gain=0.06, thresh=None, thresh_gain=0.0, sigmas=(2, 6, 16), weights=(0.5, 0.4, 0.35), glow_gain=1.0),
    'seraph': dict(emit_gain=0.06, thresh=None, thresh_gain=0.0, sigmas=(2, 6, 16), weights=(0.5, 0.4, 0.35), glow_gain=1.0),
}


def process(path, preset):
    p = PRESETS[preset]
    c, e = read_exr(path)
    glow = None
    if p['glow_gain'] > 0:
        glow = bloom(bloom_source(c, e, p['emit_gain'], p['thresh'], p['thresh_gain']), p['sigmas'], p['weights'])
    return finish(c, glow, glow_gain=p['glow_gain'])
