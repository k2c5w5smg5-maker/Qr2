"""Post-processing for the Skweepy Cheep celestial art set (run with the venv python).

Reads Blender's linear multilayer EXR frames (premultiplied Combined + Emit),
adds a baked bloom glow around emissive parts, tone maps with an AgX
approximation, converts to straight alpha and assembles sprite sheets.
"""
import numpy as np, OpenEXR, os, glob
from PIL import Image
from scipy.ndimage import gaussian_filter

LUMA = np.array([0.2126, 0.7152, 0.0722], np.float32)


def read_exr(path):
    with OpenEXR.File(path) as f:
        ch = f.channels()
        comb = None
        emit = None
        for k, v in ch.items():
            if k.endswith('Combined'):
                comb = v.pixels.astype(np.float32)
            elif k.endswith('Emit'):
                emit = v.pixels.astype(np.float32)
    if emit is None:
        emit = np.zeros(comb.shape[:2] + (3,), np.float32)
    return comb, emit


# ---------------------------------------------------------------- AgX (approx)
_AGX = np.array([[0.842479062253094, 0.0423282422610123, 0.0423756549057051],
                 [0.0784335999999992, 0.878468636469772, 0.0784336],
                 [0.0792237451477643, 0.0791661274605434, 0.879142973793104]], np.float32)
_AGX_INV = np.array([[1.19687900512017, -0.0528968517574562, -0.0529716355144438],
                     [-0.0980208811401368, 1.15190312990417, -0.0980434501171241],
                     [-0.0990297440797205, -0.0989611768448433, 1.15107367264116]], np.float32)


def agx(rgb, power=1.25, sat=1.25, exposure=0.0):
    """Scene-linear -> display (sRGB-encoded) values, AgX base + a 'punchy' look."""
    x = np.maximum(rgb * (2.0 ** exposure), 1e-10) @ _AGX
    lo, hi = -12.47393, 4.026069
    x = (np.clip(np.log2(x), lo, hi) - lo) / (hi - lo)
    x2 = x * x
    x4 = x2 * x2
    x = (15.5 * x4 * x2 - 40.14 * x4 * x + 31.96 * x4 - 6.868 * x2 * x + 0.4298 * x2
         + 0.1191 * x - 0.00232)
    # look (ASC CDL in display space)
    luma = (x @ LUMA)[..., None]
    x = np.maximum(x, 0) ** power
    luma2 = (x @ LUMA)[..., None]
    x = luma2 + sat * (x - luma2)
    x = x @ _AGX_INV
    return np.clip(x, 0, 1)


def bloom_source(comb, emit, emit_gain=1.0, thresh=None, thresh_gain=0.0):
    src = emit * emit_gain
    if thresh is not None and thresh_gain > 0:
        lum = comb[..., :3] @ LUMA
        k = np.clip((lum - thresh) / max(thresh, 1e-3), 0, None)[..., None]
        src = src + comb[..., :3] * k * thresh_gain
    return src


def bloom(src, sigmas=(2, 6, 16), weights=(0.5, 0.35, 0.25)):
    g = np.zeros_like(src)
    for s, w in zip(sigmas, weights):
        g += w * np.stack([gaussian_filter(src[..., c], s, mode='constant') for c in range(3)], -1)
    return g


def finish(comb, glow=None, power=1.25, sat=1.25, exposure=0.0, glow_gain=1.0, alpha_floor=0.0):
    """premultiplied linear RGBA (+ additive glow) -> straight-alpha display RGBA in [0,1]."""
    a = np.clip(comb[..., 3:4], 0, 1)
    straight = comb[..., :3] / np.maximum(a, 1e-4)
    d = agx(straight, power, sat, exposure) * a          # display, premultiplied
    if glow is not None:
        gd = 1.0 - np.exp(-glow * glow_gain)                # soft-clipped additive glow
        gd = np.clip(gd, 0, 1)
        d = d + gd * (1.0 - d)                              # screen blend in premult space
        ga = gd.max(-1, keepdims=True)
        a = a + ga * (1.0 - a)
    a = np.clip(a, 0, 1)
    rgb = np.clip(d / np.maximum(a, 1e-4), 0, 1)
    rgb[a[..., 0] < 1e-4] = 0
    out = np.concatenate([rgb, a], -1)
    return out


def to8(rgba):
    return (np.clip(rgba, 0, 1) * 255 + 0.5).astype(np.uint8)


def sheet(frames, cols, rows):
    h, w = frames[0].shape[:2]
    out = np.zeros((rows * h, cols * w, frames[0].shape[2]), frames[0].dtype)
    for i, f in enumerate(frames):
        r, c = divmod(i, cols)
        out[r * h:(r + 1) * h, c * w:(c + 1) * w] = f
    return out


def save_png(arr8, path, quantize=None):
    im = Image.fromarray(arr8, 'RGBA')
    if quantize:
        im = im.quantize(colors=quantize, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.FLOYDSTEINBERG)
        im = im.convert('RGBA')
        # quantising RGBA with octree is fine for preview; for final we keep truecolour if possible
    im.save(path, optimize=True, compress_level=9)
    return os.path.getsize(path)


def over_grey(rgba, grey=0.35):
    a = rgba[..., 3:4]
    return rgba[..., :3] * a + grey * (1 - a)
