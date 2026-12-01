"""sky.jpg: procedural heavenly dusk sky, 2480x1952 (numpy).  venv/bin/python sky.py <out.jpg> [scale]
Gradient deep blue -> golden horizon -> calm dusky sea of clouds, fractal-noise cloud layers lit from
behind, crepuscular rays from the upper centre (radial blur of the light that leaks between clouds),
and faint stars near the top. The lower 45 % is kept soft and low-contrast for the controls."""
import sys, numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter, map_coordinates, zoom

OUT = sys.argv[1]
SC = float(sys.argv[2]) if len(sys.argv) > 2 else 1.0
W, H = int(2480 * SC), int(1952 * SC)
rng = np.random.default_rng(20261201)


def s2l(c):
    c = np.asarray(c, np.float64)
    return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)


def l2s(c):
    c = np.clip(c, 0, None)
    return np.where(c <= 0.0031308, c * 12.92, 1.055 * np.power(c, 1 / 2.4) - 0.055)


def fbm(h, w, beta=2.4, ax=1.0, ay=1.0, seed=0, lo=2.0):
    """Gaussian noise with a 1/f^beta power spectrum; ax > ay stretches features horizontally."""
    r = np.random.default_rng(seed)
    n = r.standard_normal((h, w))
    F = np.fft.rfft2(n)
    fy = np.fft.fftfreq(h)[:, None] * h
    fx = np.fft.rfftfreq(w)[None, :] * w
    f = np.sqrt((fx * ax) ** 2 + (fy * ay) ** 2)
    f[0, 0] = 1
    amp = 1.0 / np.maximum(f, lo) ** (beta / 2)
    out = np.fft.irfft2(F * amp, s=(h, w))
    out = (out - out.mean()) / out.std()
    return out


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


yy, xx = np.mgrid[0:H, 0:W].astype(np.float64)
v = yy / (H - 1)
u = xx / (W - 1)
asp = W / H

# ------------------------------------------------------------------ base gradient (linear light)
stops = [(0.00, (0.030, 0.048, 0.160)), (0.16, (0.075, 0.110, 0.300)), (0.30, (0.220, 0.240, 0.470)),
         (0.40, (0.560, 0.470, 0.540)), (0.47, (0.930, 0.740, 0.520)), (0.505, (1.000, 0.840, 0.580)),
         (0.56, (0.780, 0.620, 0.560)), (0.70, (0.420, 0.380, 0.500)), (1.00, (0.170, 0.175, 0.330))]
pos = np.array([s[0] for s in stops])
cols = s2l(np.array([s[1] for s in stops]))
sky = np.stack([np.interp(v, pos, cols[:, c]) for c in range(3)], -1)

# light source: just above the top centre
SX, SY = 0.5, -0.06
dx = (u - SX) * asp
dy = (v - SY)
dist = np.sqrt(dx * dx + dy * dy)
glow_col = s2l(np.array([1.0, 0.80, 0.58]))
glow = np.clip(0.80 * np.exp(-(dist / 0.17) ** 2) + 0.30 * np.exp(-(dist / 0.38) ** 2), 0, 0.88)
rose = s2l(np.array([0.78, 0.58, 0.62]))
ring_t = np.clip(glow * 2.2, 0, 1)[..., None]
glow_mix = rose * (1 - ring_t) + glow_col * 0.85 * ring_t
sky = sky * (1 - glow[..., None]) + glow_mix * glow[..., None]
# warm horizon haze broadening
hz = np.exp(-((v - 0.50) / 0.07) ** 2)
sky = sky + (hz * 0.12)[..., None] * s2l(np.array([1.0, 0.80, 0.55]))

# ------------------------------------------------------------------ clouds
# work at reduced resolution for noise, then upsample (clouds are soft anyway)
DS = 4
h4, w4 = H // DS, W // DS
n_hi = fbm(h4, w4, beta=3.0, ax=2.6, ay=1.0, seed=1, lo=3)            # high wispy streaks
n_hi2 = fbm(h4, w4, beta=2.2, ax=3.5, ay=1.0, seed=2, lo=6)
n_mid = fbm(h4, w4, beta=3.2, ax=3.0, ay=1.0, seed=3, lo=2)           # horizon banks
n_low = fbm(h4, w4, beta=3.4, ax=1.8, ay=1.0, seed=4, lo=2)           # cloud sea (big billows)
n_low2 = fbm(h4, w4, beta=2.6, ax=2.2, ay=1.0, seed=5, lo=4)


def up(a):
    return zoom(a, (H / a.shape[0], W / a.shape[1]), order=3)[:H, :W]


v4 = np.linspace(0, 1, h4)[:, None] * np.ones((1, w4))
u4 = np.ones((h4, 1)) * np.linspace(0, 1, w4)[None, :]
d4 = np.sqrt(((u4 - SX) * asp) ** 2 + (v4 - SY) ** 2)

# high clouds: band 0.10..0.42, thinner near the light (an opening in the clouds above the centre)
hi = 0.75 * n_hi + 0.35 * n_hi2
band_hi = smooth(0.06, 0.20, v4) * (1 - smooth(0.34, 0.45, v4))
open_ = smooth(0.18, 0.42, d4)
dens_hi = np.clip((hi - 0.15) * 0.55, 0, 1) * band_hi * (0.35 + 0.65 * open_)
# horizon banks 0.40..0.58
mid = n_mid + 0.35 * n_hi2
band_mid = smooth(0.38, 0.46, v4) * (1 - smooth(0.54, 0.60, v4))
dens_mid = np.clip((mid + 0.3) * 0.5, 0, 1) * band_mid
# cloud sea: covers the lower part almost completely, gentle undulation
low = n_low + 0.3 * n_low2
dens_low = np.clip(0.55 + 0.22 * low, 0, 1) * smooth(0.50, 0.60, v4)

dens_hi = gaussian_filter(dens_hi, 1.0)
dens_mid = gaussian_filter(dens_mid, 1.2)
dens_low = gaussian_filter(dens_low, 2.5)


def rim(d, step=3.0):
    """brightness of edges that face the light (light comes from SX,SY)."""
    gy, gx = np.mgrid[0:h4, 0:w4].astype(np.float64)
    ly = (SY * (h4 - 1) - gy)
    lx = (SX * (w4 - 1) - gx)
    ln = np.sqrt(lx * lx + ly * ly) + 1e-6
    shifted = map_coordinates(d, [gy + ly / ln * step, gx + lx / ln * step], order=1, mode='nearest')
    return np.clip(d - shifted, 0, 1)


rim_hi = up(gaussian_filter(rim(dens_hi, 3.0), 0.8))
rim_mid = up(gaussian_filter(rim(dens_mid, 4.0), 1.0))
low_top = np.clip(-np.gradient(gaussian_filter(dens_low, 3), axis=0) * 40.0, 0, 1)   # tops of billows
low_top = up(gaussian_filter(low_top, 2.0))
dens_hi, dens_mid, dens_low = up(dens_hi), up(dens_mid), up(dens_low)

# cloud colours (linear); lit by the warm light, shadowed sides cool lavender
c_hi_body = s2l(np.array([0.42, 0.36, 0.52]))
c_hi_lit = s2l(np.array([1.00, 0.84, 0.62]))
near = np.exp(-(dist / 0.55) ** 2)
body_hi = c_hi_body * (1 - near[..., None]) + s2l(np.array([0.85, 0.68, 0.62])) * near[..., None]
sky = sky * (1 - dens_hi[..., None] * 0.85) + dens_hi[..., None] * 0.85 * body_hi
sky = sky + (rim_hi * (0.5 + 1.2 * near))[..., None] * c_hi_lit * 1.2

c_mid_body = s2l(np.array([0.86, 0.66, 0.56]))
c_mid_lit = s2l(np.array([1.0, 0.90, 0.70]))
sky = sky * (1 - dens_mid[..., None] * 0.8) + dens_mid[..., None] * 0.8 * c_mid_body
sky = sky + (rim_mid * 0.9)[..., None] * c_mid_lit

# cloud sea: tone graded with depth (brighter, warmer near the horizon)
depth = smooth(0.52, 1.0, v)
c_low_far = s2l(np.array([0.74, 0.60, 0.60]))
c_low_near = s2l(np.array([0.21, 0.21, 0.37]))
c_low = c_low_far * (1 - depth[..., None]) + c_low_near * depth[..., None]
shade = 0.86 + 0.18 * (dens_low - 0.55) / 0.22
c_low = c_low * shade[..., None]
c_low = c_low + (low_top * (1 - depth) * 0.35)[..., None] * s2l(np.array([1.0, 0.85, 0.65]))
k_low = np.clip(dens_low * 1.6, 0, 1) * smooth(0.50, 0.58, v)
sky = sky * (1 - k_low[..., None]) + c_low * k_low[..., None]

# ------------------------------------------------------------------ crepuscular rays
# light that leaks through the gaps of the high clouds, smeared away from the source
hs, ws = H // 4, W // 4
leak = zoom(np.clip(1.0 - dens_hi * 1.6, 0, 1) * np.exp(-(dist / 0.45) ** 2), (hs / H, ws / W), order=1)
ang = np.arctan2((np.linspace(0, 1, hs)[:, None] - SY), (np.linspace(0, 1, ws)[None, :] - SX) * asp)
streak = np.interp(ang, np.linspace(-np.pi, np.pi, 721), np.clip(0.75 + 0.25 * fbm(1, 721, beta=1.8, seed=9, lo=10)[0], 0.3, 1.3),
                   period=2 * np.pi)
leak = leak * streak
cy, cx = SY * (hs - 1), SX * (ws - 1)
acc = np.zeros_like(leak)
wsum = 0
gy, gx = np.mgrid[0:hs, 0:ws].astype(np.float64)
for i in range(48):
    s = 1.0 - 0.018 * i
    smp = map_coordinates(leak, [cy + (gy - cy) * s, cx + (gx - cx) * s], order=1, mode='constant')
    wgt = 0.965 ** i
    acc += smp * wgt
    wsum += wgt
rays = acc / wsum
rays = gaussian_filter(rays, 2.5)
rays = zoom(rays, (H / hs, W / ws), order=3)[:H, :W]
fade = (1 - smooth(0.20, 0.62, v)) * np.exp(-(dist / 0.75) ** 2)
sky = sky + (rays * fade * 0.24)[..., None] * s2l(np.array([1.0, 0.86, 0.62]))

# ------------------------------------------------------------------ stars (top only, very subtle)
st = np.zeros((H, W))
nst = int(700 * SC * SC)
sx = rng.integers(0, W, nst)
sy = (rng.random(nst) ** 1.8 * 0.34 * H).astype(int)
sb = rng.random(nst) ** 3
st[sy, sx] = sb
st = gaussian_filter(st, 0.8 * max(SC, 0.5)) * 6.0
vis = (1 - smooth(0.05, 0.34, v)) * (1 - np.clip(dens_hi * 2, 0, 1)) * (1 - near * 0.9)
sky = sky + (st * vis * 0.35)[..., None] * s2l(np.array([0.95, 0.93, 1.0]))

# ------------------------------------------------------------------ calm lower part + finish
low_blur = np.stack([gaussian_filter(sky[..., c], 10 * SC) for c in range(3)], -1)
calm = smooth(0.52, 0.66, v)[..., None]
sky = sky * (1 - calm * 0.65) + low_blur * calm * 0.65
vig = 1 - 0.18 * (((u - 0.5) * 1.4) ** 2) - 0.10 * smooth(0.75, 1.0, v)
sky = sky * vig[..., None]
# gentle highlight roll-off
sky = np.where(sky < 0.6, sky, 0.6 + 0.4 * (1 - np.exp(-(sky - 0.6) / 0.4)))
out = l2s(sky)
out = out + (rng.random(out.shape) - 0.5) / 255.0     # dither against banding
img = Image.fromarray((np.clip(out, 0, 1) * 255 + 0.5).astype(np.uint8), 'RGB')
img.save(OUT, quality=85, optimize=True, progressive=True)
print(OUT, img.size)
