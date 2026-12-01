"""preview.py <rawdir> <preset> <frames> <out.png> [scale]  - frames over grey, dark blue and a gold-ish sky."""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from presets import *
raw, preset, frames, out = sys.argv[1:5]
scale = int(sys.argv[5]) if len(sys.argv) > 5 else 2
fr = [int(x) for x in frames.split(',')]
rows = []
for bg in [(0.35, 0.35, 0.35), (0.06, 0.08, 0.20), (0.75, 0.55, 0.35)]:
    tiles = []
    for f in fr:
        o = process(os.path.join(raw, 'f_%04d.exr' % f), preset)
        a = o[..., 3:4]
        tiles.append(o[..., :3] * a + np.array(bg) * (1 - a))
    rows.append(np.concatenate(tiles, 1))
img = np.concatenate(rows, 0)
im = Image.fromarray((img * 255 + 0.5).astype(np.uint8))
if scale != 1:
    im = im.resize((im.width * scale, im.height * scale), Image.LANCZOS if scale < 1 else Image.NEAREST)
im.save(out)
