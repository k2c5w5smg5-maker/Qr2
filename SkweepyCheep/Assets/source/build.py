"""Assemble the final deliverables from the raw EXR frames.
venv/bin/python build.py <rawdir> <outdir> [assets...]   (assets: knob orb fader eye ophan seraph contact)"""
import sys, os, io
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from presets import *

RAW, OUT = sys.argv[1], sys.argv[2]
WANT = sys.argv[3:] or ['knob', 'orb', 'fader', 'eye', 'ophan', 'seraph']
os.makedirs(OUT, exist_ok=True)
LIMIT = 3_990_000


def radial_fade(rgba, cx, cy, r0, r1):
    """Fade alpha to zero between radii r0..r1 (px) so soft shadows/glow never touch the frame edge."""
    h, w = rgba.shape[:2]
    yy, xx = np.mgrid[0:h, 0:w]
    r = np.sqrt((xx + 0.5 - cx) ** 2 + (yy + 0.5 - cy) ** 2)
    t = np.clip((r - r0) / (r1 - r0), 0, 1)
    k = 1 - t * t * (3 - 2 * t)
    out = rgba.copy()
    out[..., 3] *= k
    return out


def frames(name, preset, n, fade=None):
    res = []
    for f in range(n):
        o = process(os.path.join(RAW, name, 'f_%04d.exr' % f), preset)
        if fade:
            o = radial_fade(o, *fade)
        res.append(o)
    return res


def _png_bytes(im):
    """Smallest of Pillow's encodings (optimize on/off) - colour type is kept as given."""
    best = None
    for opt in (True, False):
        b = io.BytesIO()
        im.save(b, 'PNG', optimize=opt, compress_level=9)
        v = b.getvalue()
        if best is None or len(v) < len(best):
            best = v
    return best


def write(arr_f, path):
    """Always writes colour type 6 (8-bit RGBA, straight alpha). If the truecolour file is over the
    size budget, the colours are first reduced with libimagequant (still stored as RGBA)."""
    a8 = to8(arr_f)
    a8[a8[..., 3] == 0, :3] = 0                    # clean fully transparent pixels
    im = Image.fromarray(a8, 'RGBA')
    data = _png_bytes(im)
    note = 'truecolour RGBA'
    if len(data) > LIMIT:
        import imagequant
        for colors in (256, 224, 192, 160, 128):
            q = imagequant.quantize_pil_image(im, dithering_level=1.0, max_colors=colors).convert('RGBA')
            data = _png_bytes(q)
            note = 'RGBA, colours reduced to %d (libimagequant, dithered)' % colors
            if len(data) <= LIMIT:
                break
    with open(path, 'wb') as fh:
        fh.write(data)
    print('%-14s %s  %d bytes  %s' % (os.path.basename(path), im.size, len(data), note))
    return a8


def check_edges(fr, name, thresh=2):
    worst = 0
    for o in fr:
        a = (o[..., 3] * 255)
        worst = max(worst, a[0].max(), a[-1].max(), a[:, 0].max(), a[:, -1].max())
    print('   %s: max edge alpha %.1f/255' % (name, worst))


if 'knob' in WANT:
    fr = frames('knob', 'knob', 101, fade=(72.5, 74.0, 63.0, 70.0))
    check_edges(fr, 'knob')
    blank = np.zeros_like(fr[0])
    write(sheet(fr + [blank] * 9, 10, 11), os.path.join(OUT, 'knob.png'))
if 'orb' in WANT:
    fr = frames('orb', 'orb', 2, fade=(48.5, 52.0, 39.0, 44.5))
    check_edges(fr, 'orb')
    write(sheet(fr, 2, 1), os.path.join(OUT, 'orb.png'))
if 'fader' in WANT:
    fr = frames('fader', 'fader', 1)
    check_edges(fr, 'fader')
    write(fr[0], os.path.join(OUT, 'fader_cap.png'))
for nm in ('eye', 'ophan', 'seraph'):
    if nm in WANT:
        fr = frames(nm, nm, 36, fade=(160.0, 160.0, 148.0, 159.5))
        check_edges(fr, nm)
        write(sheet(fr, 6, 6), os.path.join(OUT, nm + '.png'))
