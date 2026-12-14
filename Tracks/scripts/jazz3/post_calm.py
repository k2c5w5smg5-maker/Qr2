import sys, subprocess, json, numpy as np, soundfile as sf, pyloudnorm as pyln
from scipy import signal
SR = 44100; M = json.load(open('meta.json')); BEAT = SR * 60 / M['bpm']; m = pyln.Meter(SR); rnd = np.random.RandomState(9)
y, _ = sf.read('Jazz Funk Chart.wav', always_2d=True); I = lambda b: int(round(b * BEAT)); nb = M['bars'] * 4
def fade(x, n=96):
    x = x.copy(); n = min(n, len(x) // 2); r = np.linspace(0, 1, n)[:, None]; x[:n] *= r; x[-n:] *= r[::-1]; return x
def stutter(b, div): n = len(b) // div; o = np.concatenate([fade(b[:n])] * div); return np.pad(o, ((0, len(b) - len(o)), (0, 0)))
def gate(b, div):
    o = b.copy(); n = len(b) // div
    for i in range(div): o[i * n + n // 2:(i + 1) * n] = 0; o[i * n:i * n + n // 2] = fade(o[i * n:i * n + n // 2])
    return o
def half(b): return fade(signal.resample(b[:len(b) // 2], len(b), axis=0))
def tapestop(b):
    n = len(b); idx = np.minimum(np.cumsum(np.linspace(1, 0, n)).astype(int), n - 1); return b[idx] * np.linspace(1, 0.3, n)[:, None]
def crush(b): h = 5; z = np.repeat(b[::h], h, axis=0)[:len(b)]; return np.round(z * 24) / 24
FX = [lambda b: stutter(b, 3), lambda b: stutter(b, 4), lambda b: fade(b[::-1]), lambda b: gate(b, 4), half, lambda b: stutter(b, 6), crush, lambda b: gate(b, 3)]   # threes and sixes sit in the swing
pz = M['pauses']; inp = lambda bt: any(a - 1.01 <= bt < z for a, z in pz); last = -1; count = 0
src = y.copy(); SKIPB = set(int(v) for v in sys.argv[1].split(',')) if len(sys.argv) > 1 and sys.argv[1] else set()   # beats whose glitch is left out
for bt in range(8, nb):
    if bt % 4 == 0 or inp(bt): continue
    if rnd.rand() < 0.13:
        k = rnd.choice([j for j in range(len(FX)) if j != last]); last = k; count += 1
        a, b = I(bt), I(bt + 1)
        if bt not in SKIPB: y[a:b] = FX[k](src[a:b])[:b - a]
for i, (a, z) in enumerate(pz):                             # into each pause: a stutter that speeds up, or a tape stop
    b0 = int(np.floor(a - 0.5)); s0, s1 = I(a - 1), I(a)
    if s0 < 0: continue
    seg = src[s0:s1]
    if i % 3 == 0: y[s0:s1] = tapestop(seg)
    elif i % 3 == 1: h = len(seg) // 2; y[s0:s1] = np.concatenate([stutter(seg[:h], 2), stutter(seg[:len(seg) - h], 4)])
    count += 1 if i % 3 != 2 else 0
lo = signal.sosfilt(signal.butter(2, 220, 'lp', fs=SR, output='sos'), y, axis=0); y = y - lo * (1 - 10 ** (-3.0 / 20))
y = y * 10 ** ((-9.5 - m.integrated_loudness(y)) / 20); y = np.tanh(y * 1.2) / np.tanh(1.2)
y = y * 10 ** ((-9.5 - m.integrated_loudness(y)) / 20); y *= min(1.0, 0.89 / np.abs(y).max())
print('%.1f s, %.1f LUFS, peak %.2f, %d glitches over %d beats, %d pauses' % (len(y) / SR, m.integrated_loudness(y), np.abs(y).max(), count, nb, len(pz)))
sf.write('Funk Organ Glitch calm.wav', y, SR, subtype='PCM_24')
