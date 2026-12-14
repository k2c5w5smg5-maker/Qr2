import subprocess, numpy as np, soundfile as sf, pyloudnorm as pyln
from scipy import signal
SR = 44100; BPM = 132.0; BEAT = int(round(SR * 60 / BPM)); BAR = BEAT * 4; BLK = BAR * 8
S = '..'
# (name, file, start seconds, source bpm)
SRC = [('party', 'party/Kiwibird Party Electro.wav', 96 * 60 / 130, 130), ('ehouse', 'ehouse/Kiwibird x Skweepy Cheep.wav', 64 * 60 / 128, 128),
       ('trap', 'trap/Kiwibird x Skweepy Cheep - Trap.wav', 32 * 60 / 140, 140), ('four', 'four2/Four on the Floor.wav', 96 * 60 / 126, 126),
       ('dub', 'dub/Kiwibird Dubstep.wav', 80.0, 140), ('pop', 'pop/Kiwibird x Skweepy Cheep - Top 40.wav', 64 * 60 / 124, 124),
       ('mhouse', 'mhouse/Kiwibird Modern House.wav', 64 * 60 / 124, 124), ('four2', 'four2/Four on the Floor.wav', 224 * 60 / 126, 126),
       ('trap2', 'trap/Kiwibird x Skweepy Cheep - Trap.wav', 128 * 60 / 140, 140), ('party2', 'party/Kiwibird Party Electro.wav', 224 * 60 / 130, 130)]
SRC = [x + (8,) for x in SRC]
OLD = [('drop', 'track4/Skweepy Drop v8.wav', 110), ('dawn', 'track5/Skweepy Dawn.wav', 122), ('every', 'track6/Skweepy Everything.wav', 122), ('pump', 'track7/Skweepy Pump.wav', 118),
       ('fm', 'fmonly/Skweepy FM.wav', 118), ('bounce', 'track8/Skweepy Bounce.wav', 124), ('anthem', 'track9/Skweepy Anthem.wav', 126), ('ytrap', 'track10/Skweepy Trap.wav', 144),
       ('slow', 'track11/Skweepy Trap Slow.wav', 120), ('dark', 'track12/Skweepy Trap Dark.wav', 120), ('country', 'track14/Skweepy Country.wav', 112), ('n90s', 'track15/Skweepy 90s.wav', 124),
       ('flip', 'track16/Skweepy Flip.wav', 120), ('grit', 'track17/Skweepy Grit.wav', 140), ('score', 'track20/Skweepy Cheep plays the score.wav', 135), ('wedm', 'edm/Skweepy Wavetable EDM.wav', 128)]
def loudest(f, bpm, bars=4):                              # the loudest window on the 4-bar grid
    x, r = sf.read('%s/%s' % (S, f), always_2d=True); step = 16 * 60 / bpm; n = int(bars * 4 * 60 / bpm * r); best, t0 = -1, 0.0
    for k in range(int(len(x) / r / step)):
        w = x[int(k * step * r):int(k * step * r) + n]
        if len(w) == n and (w ** 2).mean() > best: best, t0 = (w ** 2).mean(), k * step
    return t0
old = [(nm, f, loudest(f, bpm), bpm, 4) for nm, f, bpm in OLD]
mixed = []                                                # today's and yesterday's tracks take turns
for i in range(max(len(SRC), len(old))):
    if i < len(old): mixed.append(old[i])
    if i < len(SRC): mixed.append(SRC[i])
SRC = mixed; NB = {x[0]: x[4] for x in SRC}
seg = {}
for nm, f, t0, bpm, nb in SRC:
    out = 'seg/%s.wav' % nm; dur = (nb * 4 + 2) * 60 / bpm; L = BAR * nb
    subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-ss', '%.4f' % t0, '-t', '%.4f' % dur, '-i', '%s/%s' % (S, f), '-af', 'rubberband=tempo=%.6f' % (BPM / bpm), '-ar', str(SR), '-ac', '2', out], check=True)
    x, _ = sf.read(out, always_2d=True); x = np.pad(x, ((0, max(0, L - len(x))), (0, 0)))[:L]
    seg[nm] = x * 10 ** ((-10 - pyln.Meter(SR).integrated_loudness(x)) / 20)
names = [s[0] for s in SRC]; rnd = np.random.RandomState(11)
def fade(x, n=96):
    x = x.copy(); n = min(n, len(x) // 2); r = np.linspace(0, 1, n)[:, None]; x[:n] *= r; x[-n:] *= r[::-1]; return x
def stutter(b, div, pitch_fall=False):
    n = len(b) // div; s = fade(b[:n]); out = np.concatenate([s * (1 - 0.0 * i) for i in range(div)])
    return np.pad(out, ((0, len(b) - len(out)), (0, 0)))
def gate(b, div):
    out = b.copy(); n = len(b) // div
    for i in range(div):
        out[i * n + n // 2:(i + 1) * n] = 0; out[i * n:i * n + n // 2] = fade(out[i * n:i * n + n // 2])
    return out
def crush(b, bits=5, hold=6):
    y = np.repeat(b[::hold], hold, axis=0)[:len(b)]; q = 2 ** bits; return np.round(y * q) / q
def half(b):
    h = b[:len(b) // 2]; return fade(signal.resample(h, len(b), axis=0))
def tapestop(b):
    n = len(b); pos = np.cumsum(np.linspace(1, 0, n)); idx = np.minimum(pos.astype(int), n - 1); return b[idx] * np.linspace(1, 0.2, n)[:, None]
def ramp_stutter(b4):                                     # one bar: slices that get shorter and shorter
    out = []; n = len(b4); pos = 0
    for div, reps in ((8, 4), (16, 4), (32, 8)):
        s = fade(b4[:n // div]); out += [s] * reps
    out = np.concatenate(out); return np.pad(out, ((0, max(0, n - len(out))), (0, 0)))[:n]
out = []
for bi, nm in enumerate(names):
    x = seg[nm]; nb = NB[nm]; o = seg[names[(bi + 1) % len(names)]]; other = np.concatenate([o] * (1 + len(x) // len(o)))[:len(x)]; y = np.zeros_like(x)
    for bar in range(nb):
        for bt in range(4):
            a = bar * BAR + bt * BEAT; b = x[a:a + BEAT]; r = rnd.rand(); late = bar >= nb // 2; busy = (0.35 + 0.25 * late) * 0.35
            if bt == 0 and bar % 2 == 0: z = b
            elif r < busy * .30: z = stutter(b, rnd.choice([2, 4, 4, 8, 3, 6]))
            elif r < busy * .45: z = fade(b[::-1])
            elif r < busy * .60: z = gate(b, rnd.choice([4, 8]))
            elif r < busy * .72: z = crush(b)
            elif r < busy * .82: z = half(b)
            elif r < busy * 1.2 and late: z = fade(other[a:a + BEAT])
            else: z = b
            y[a:a + BEAT] = z
    e = (nb - 1) * BAR
    if bi % 6 == 1: y[e:] = ramp_stutter(x[e:])
    elif bi % 3 != 0: pass
    elif bi % 6 == 3: y[e + 2 * BEAT:] = tapestop(x[e + 2 * BEAT:])
    else: y[e + 2 * BEAT:] = np.concatenate([stutter(other[2 * BEAT:3 * BEAT], 4), stutter(other[3 * BEAT:4 * BEAT], 8)])
    out.append(y)
# intro: two bars of the first track stuttering open; outro: tape stop
first = seg[names[0]]; intro = np.concatenate([stutter(first[:BEAT], 2)] * 2 + [stutter(first[:BEAT], 4)] * 2 + [stutter(first[:BEAT], 8)] * 2 + [stutter(first[:BEAT], 16)] * 2)
intro = signal.sosfilt(signal.butter(2, 600, 'hp', fs=SR, output='sos'), intro, axis=0) * np.linspace(0.3, 1, len(intro))[:, None]
last = out[-1]; last[-2 * BAR:] = tapestop(last[-2 * BAR:])
y = np.concatenate([intro] + out)
y = signal.sosfilt(signal.butter(6, 72, 'hp', fs=SR, output='sos'), y, axis=0)
# limit and set loudness
m = pyln.Meter(SR); y = y * 10 ** ((-9.0 - m.integrated_loudness(y)) / 20); y = np.tanh(y * 1.4) / np.tanh(1.4) * 0.89
y = y * 10 ** ((-8.5 - m.integrated_loudness(y)) / 20); pk = np.abs(y).max()
if pk > 0.89: y = np.tanh(y / pk * 1.6) / np.tanh(1.6) * 0.89
sp = np.abs(np.fft.rfft(y.mean(axis=1))) ** 2; f = np.fft.rfftfreq(len(y), 1 / SR)
print('%.1f s, %.1f LUFS, peak %.2f, below 75 Hz %.1f%%' % (len(y) / SR, m.integrated_loudness(y), np.abs(y).max(), 100 * sp[f < 75].sum() / sp.sum()))
sf.write('Megamix - Two Days (light glitch).wav', y, SR, subtype='PCM_24')
subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-i', 'Megamix - Two Days (light glitch).wav', '-b:a', '320k', 'Megamix - Two Days (light glitch).mp3'], check=True)
