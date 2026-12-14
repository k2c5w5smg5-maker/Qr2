import subprocess, numpy as np, soundfile as sf, pyloudnorm as pyln
from scipy import signal
SR = 44100; BPM = 140.0; BEAT = int(round(SR * 60 / BPM)); BAR = BEAT * 4; S = '..'
F = dict(dub=('dub/Kiwibird Dubstep.wav', 140), trap=('trap/Kiwibird x Skweepy Cheep - Trap.wav', 140), ytrap=('track10/Skweepy Trap.wav', 144), slow=('track11/Skweepy Trap Slow.wav', 120),
         dark=('track12/Skweepy Trap Dark.wav', 120), grit=('track17/Skweepy Grit.wav', 140), four=('four2/Four on the Floor.wav', 126), party=('party/Kiwibird Party Electro.wav', 130),
         ehouse=('ehouse/Kiwibird x Skweepy Cheep.wav', 128), pop=('pop/Kiwibird x Skweepy Cheep - Top 40.wav', 124), mhouse=('mhouse/Kiwibird Modern House.wav', 124),
         country=('track14/Skweepy Country.wav', 112), n90s=('track15/Skweepy 90s.wav', 124), flip=('track16/Skweepy Flip.wav', 120), wedm=('edm/Skweepy Wavetable EDM.wav', 128),
         drop=('track4/Skweepy Drop v8.wav', 110), pump=('track7/Skweepy Pump.wav', 118), bounce=('track8/Skweepy Bounce.wav', 124), anthem=('track9/Skweepy Anthem.wav', 126))
def loud(nm, bars, rank=0):                               # the rank-th loudest window on the 4-bar grid, windows not overlapping
    f, bpm = F[nm]; x, r = sf.read('%s/%s' % (S, f), always_2d=True); step = 16 * 60 / bpm; n = int(bars * 4 * 60 / bpm * r); c = []
    for k in range(int(len(x) / r / step)):
        w = x[int(k * step * r):int(k * step * r) + n]
        if len(w) == n: c.append(((w ** 2).mean(), k * step))
    c.sort(reverse=True); picked = []
    for _, t in c:
        if all(abs(t - p) >= bars * 4 * 60 / bpm for p in picked): picked.append(t)
        if len(picked) > rank: break
    return picked[-1]
b = lambda beats, bpm: beats * 60 / bpm
# (track, start seconds, bars): trap and dubstep get the long blocks; the first tracks are two-bar cameos
F['cel'] = ('cel/Celestial Trap Drop.wav', 140)
PLAN = [('cel', 0.0, 8), ('dub', 80.0, 8), ('trap', b(32, 140), 8), ('ytrap', None, 8), ('dark', None, 8), ('dub', 80.0 + b(32, 140), 8), ('slow', None, 8),
        ('trap', b(96, 140), 8), ('dub', b(64, 120), 8), ('trap', b(128, 140), 8), ('cel', b(32, 140), 8)]
meter = pyln.Meter(SR); rnd = np.random.RandomState(23); seg = []
for i, (nm, t0, nb) in enumerate(PLAN):
    f, bpm = F[nm]
    if t0 is None: t0 = loud(nm, nb)
    elif t0 == 1: t0 = loud(nm, nb, 1)
    out = 'seg/p%02d.wav' % i; L = BAR * nb
    subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-ss', '%.4f' % t0, '-t', '%.4f' % ((nb * 4 + 2) * 60 / bpm), '-i', '%s/%s' % (S, f), '-af', 'rubberband=tempo=%.6f' % (BPM / bpm), '-ar', str(SR), '-ac', '2', out], check=True)
    x, _ = sf.read(out, always_2d=True); x = np.pad(x, ((0, max(0, L - len(x))), (0, 0)))[:L]
    seg.append(x * 10 ** ((-10 - meter.integrated_loudness(np.concatenate([x] * (1 + 4 // nb)))) / 20))
def fade(x, n=96):
    x = x.copy(); n = min(n, len(x) // 2); r = np.linspace(0, 1, n)[:, None]; x[:n] *= r; x[-n:] *= r[::-1]; return x
def stutter(b, div):
    n = len(b) // div; o = np.concatenate([fade(b[:n])] * div); return np.pad(o, ((0, len(b) - len(o)), (0, 0)))
def gate(b, div):
    o = b.copy(); n = len(b) // div
    for i in range(div): o[i * n + n // 2:(i + 1) * n] = 0; o[i * n:i * n + n // 2] = fade(o[i * n:i * n + n // 2])
    return o
def half(b): return fade(signal.resample(b[:len(b) // 2], len(b), axis=0))
def tapestop(b):
    n = len(b); idx = np.minimum(np.cumsum(np.linspace(1, 0, n)).astype(int), n - 1); return b[idx] * np.linspace(1, 0.2, n)[:, None]
FX = [lambda b: stutter(b, 4), lambda b: fade(b[::-1]), lambda b: gate(b, 4), half, lambda b: stutter(b, 3), lambda b: stutter(b, 8), lambda b: gate(b, 8)]
out = []; lastfx = -1; glitches = 0
for bi, x in enumerate(seg):
    nb = PLAN[bi][2]; y = x.copy()
    for bar in range(nb):
        for bt in (1, 3):                                 # only the off beats, and never the same effect twice in a row
            if rnd.rand() < 0.06 * (1 + (bar >= nb // 2)):
                k = rnd.choice([j for j in range(len(FX)) if j != lastfx]); lastfx = k; glitches += 1
                a = bar * BAR + bt * BEAT; y[a:a + BEAT] = FX[k](x[a:a + BEAT])
    if bi not in (0, len(seg) - 1):
        a0 = (4 if bi % 2 else 2) * BAR; n = 2 * BAR; z = y[a0:a0 + n]; per = BEAT * (1.0, 0.5, 2.0 / 3.0)[bi % 3]
        lpz = signal.sosfilt(signal.butter(3, 450, 'lp', fs=SR, output='sos'), z, axis=0); g = (0.5 - 0.5 * np.cos(2 * np.pi * np.arange(n) / per))[:, None]
        edge = np.minimum(1, np.minimum(np.arange(n), n - np.arange(n)) / (BEAT / 2))[:, None]; g = 1 - (1 - g) * edge * 0.9
        y[a0:a0 + n] = z * g + lpz * (1 - g) * 1.3
    if nb >= 8 and bi % 4 == 2: y[-2 * BEAT:] = tapestop(x[-2 * BEAT:])
    elif nb >= 8 and bi % 4 == 0 and bi + 1 < len(seg): y[-BEAT:] = stutter(seg[bi + 1][:BEAT], 4)      # the next track stutters in
    out.append(fade(y, 200))
fo = 2 * BAR; out[-1][-fo:] *= np.linspace(1, 0, fo)[:, None]
y = np.concatenate(out); y = signal.sosfilt(signal.butter(6, 72, 'hp', fs=SR, output='sos'), y, axis=0)
lo = signal.sosfilt(signal.butter(2, 220, 'lp', fs=SR, output='sos'), y, axis=0); y = y - lo * (1 - 10 ** (-5.0 / 20))      # bass down 4 dB
y = y * 10 ** ((-9.0 - meter.integrated_loudness(y)) / 20); y = np.tanh(y * 1.4) / np.tanh(1.4) * 0.89
y = y * 10 ** ((-8.5 - meter.integrated_loudness(y)) / 20); pk = np.abs(y).max()
if pk > 0.89: y = np.tanh(y / pk * 1.6) / np.tanh(1.6) * 0.89
sp = np.abs(np.fft.rfft(y.mean(axis=1))) ** 2; f = np.fft.rfftfreq(len(y), 1 / SR)
bars = sum(p[2] for p in PLAN); td = sum(p[2] for p in PLAN if p[0] in ('dub', 'trap', 'ytrap', 'slow', 'dark'))
low = sp[f < 220].sum() / sp.sum()
print('bass share %.0f%% |' % (100 * low), '%.1f s, %.1f LUFS, peak %.2f, below 75 Hz %.1f%% | %d bars, %d trap/dubstep, %d glitched beats of %d' % (len(y) / SR, meter.integrated_loudness(y), np.abs(y).max(), 100 * sp[f < 75].sum() / sp.sum(), bars, td, glitches, bars * 4))
sf.write('Celestial Trap and Dubstep Remix.wav', y, SR, subtype='PCM_24')
subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-i', 'Celestial Trap and Dubstep Remix.wav', '-b:a', '320k', 'Celestial Trap and Dubstep Remix.mp3'], check=True)
