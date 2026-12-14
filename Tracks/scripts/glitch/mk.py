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
seg = {}
for nm, f, t0, bpm in SRC:
    out = 'seg/%s.wav' % nm; dur = 34 * 60 / bpm
    subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-ss', '%.4f' % t0, '-t', '%.4f' % dur, '-i', '%s/%s' % (S, f), '-af', 'rubberband=tempo=%.6f' % (BPM / bpm), '-ar', str(SR), out], check=True)
    x, _ = sf.read(out, always_2d=True); x = np.pad(x, ((0, max(0, BLK - len(x))), (0, 0)))[:BLK]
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
    x = seg[nm]; other = seg[names[(bi + 1) % len(names)]]; y = np.zeros_like(x)
    for bar in range(8):
        for bt in range(4):
            a = bar * BAR + bt * BEAT; b = x[a:a + BEAT]; r = rnd.rand(); busy = 0.35 + 0.25 * (bar >= 4)
            if bt == 0 and bar % 2 == 0: z = b                                   # keep the downbeats: the groove stays
            elif r < busy * .30: z = stutter(b, rnd.choice([2, 4, 4, 8, 3, 6]))
            elif r < busy * .45: z = fade(b[::-1])
            elif r < busy * .60: z = gate(b, rnd.choice([4, 8]))
            elif r < busy * .72: z = crush(b)
            elif r < busy * .82: z = half(b)
            elif r < busy * 1.2 and bar >= 4: z = fade(other[a:a + BEAT])        # a beat of the next track cuts in
            else: z = b
            y[a:a + BEAT] = z
    if bi % 2 == 1: y[7 * BAR:] = ramp_stutter(x[7 * BAR:])                      # build into the next track
    else: y[7 * BAR + 2 * BEAT:] = tapestop(x[7 * BAR + 2 * BEAT:]) if bi % 4 == 2 else np.concatenate([stutter(other[7 * BAR + 2 * BEAT:7 * BAR + 3 * BEAT], 4), stutter(other[7 * BAR + 3 * BEAT:], 8)])
    out.append(y)
# intro: two bars of the first track stuttering open; outro: tape stop
first = seg[names[0]]; intro = np.concatenate([stutter(first[:BEAT], 2)] * 2 + [stutter(first[:BEAT], 4)] * 2 + [stutter(first[:BEAT], 8)] * 2 + [stutter(first[:BEAT], 16)] * 2)
intro = signal.sosfilt(signal.butter(2, 600, 'hp', fs=SR, output='sos'), intro, axis=0) * np.linspace(0.3, 1, len(intro))[:, None]
last = out[-1]; last[6 * BAR:] = tapestop(last[6 * BAR:])
y = np.concatenate([intro] + out)
# limit and set loudness
m = pyln.Meter(SR); y = y * 10 ** ((-9.0 - m.integrated_loudness(y)) / 20); y = np.tanh(y * 1.4) / np.tanh(1.4) * 0.89
y = y * 10 ** ((-8.5 - m.integrated_loudness(y)) / 20); pk = np.abs(y).max()
if pk > 0.89: y = np.tanh(y / pk * 1.6) / np.tanh(1.6) * 0.89
sp = np.abs(np.fft.rfft(y.mean(axis=1))) ** 2; f = np.fft.rfftfreq(len(y), 1 / SR)
print('%.1f s, %.1f LUFS, peak %.2f, below 75 Hz %.1f%%' % (len(y) / SR, m.integrated_loudness(y), np.abs(y).max(), 100 * sp[f < 75].sum() / sp.sum()))
sf.write('Glitch Megamix.wav', y, SR, subtype='PCM_24')
subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-i', 'Glitch Megamix.wav', '-b:a', '320k', 'Glitch Megamix.mp3'], check=True)
