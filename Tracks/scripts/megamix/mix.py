# A quick continuous mix of the four Skweepy Cheep demos, all time-stretched to 118 BPM (pitch unchanged).
import numpy as np, sys, subprocess, pyloudnorm as pyln
from scipy import signal
sys.path.insert(0, '../track')
from wavio import read, write
SR = 44100; BAR = 4 * 60.0 / 118 * SR
meter = pyln.Meter(SR)
def seg(name, b0, b1):
    x, _ = read(name + '.wav'); a, e = int(round(b0 * BAR)), int(round(b1 * BAR))
    y = x[a:e]; y = np.pad(y, ((0, max(0, e - a - len(y))), (0, 0)))
    return y * 10 ** ((-9.5 - meter.integrated_loudness(x)) / 20)          # every track at the same loudness
def hp(x, f): return signal.sosfiltfilt(signal.butter(2, f, 'hp', fs=SR, output='sos'), x, axis=0)
# (track, first bar, last bar): the highlights
PLAN = [('dawn', 16, 32), ('pump', 10, 46), ('every', 4, 26), ('drop', 14, 37)]
XF = 4                                                                     # bars of crossfade, beat-matched
out = seg(*PLAN[0]); pos = len(out)
for name, b0, b1 in PLAN[1:]:
    y = seg(name, b0, b1); n = int(round(XF * BAR)); half = n // 2
    a = out[-n:].copy(); bb = y[:n].copy()
    t = np.linspace(0, np.pi / 2, n)[:, None]
    a_lo_cut = np.concatenate([a[:half], hp(a[half:], 180)]); b_lo_cut = np.concatenate([hp(bb[:half], 180), bb[half:]])   # bass swap at the halfway point
    blend = a_lo_cut * np.cos(t) + b_lo_cut * np.sin(t)
    out = np.concatenate([out[:-n], blend, y[n:]])
f = int(3.0 * SR); out[-f:] *= np.linspace(1, 0, f)[:, None] ** 2
# master: a look-ahead limiter to -1 dB, then the loudness of the other demos
from scipy.ndimage import maximum_filter1d, minimum_filter1d
def limiter(x, ceiling_db=-1.2, look_ms=2.0, release_ms=90.0, chunk=32):
    c = 10 ** (ceiling_db / 20); L = int(look_ms * 0.001 * SR)
    pk = maximum_filter1d(np.abs(x).max(axis=1), size=2 * L + 1); graw = np.minimum(1.0, c / (pk + 1e-12))
    n = len(x) // chunk + 1; gp = np.pad(graw, (0, n * chunk - len(graw)), constant_values=1).reshape(n, chunk).min(axis=1)
    g = np.ones(n); cur = 1.0; r = np.exp(-chunk / (release_ms * 0.001 * SR))
    for i in range(n):
        t_ = gp[i]; cur = t_ if t_ < cur else t_ + (cur - t_) * r; g[i] = cur
    gs = minimum_filter1d(np.interp(np.arange(len(x)), np.arange(n) * chunk, g), size=chunk * 2 + 1)
    return x * gs[:, None]
pre = out
for it in range(5):
    y = limiter(pre); got = meter.integrated_loudness(y)
    if abs(got + 9.5) < 0.15: break
    pre = pre * 10 ** ((-9.5 - got) / 20)
out = y
print('mix: %.1f s, %.1f LUFS, peak %.2f dBFS' % (len(out) / SR, meter.integrated_loudness(out), 20 * np.log10(np.abs(out).max())))
write('Skweepy Cheep Mix.wav', out, SR)
subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-i', 'Skweepy Cheep Mix.wav', '-b:a', '320k', 'Skweepy Cheep Mix.mp3'], check=True)
t = 0.0
for name, b0, b1 in PLAN:
    print('  %5.1f s  %s (bars %d-%d)' % (t, name, b0, b1)); t += (b1 - b0 - XF) * BAR / SR
