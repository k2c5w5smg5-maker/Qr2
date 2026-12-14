import subprocess, re, numpy as np, soundfile as sf, pyloudnorm as pyln
from scipy import signal
SR = 44100; BPM = 140.0; BEAT = int(round(SR * 60 / BPM)); BAR = BEAT * 4; NB = 4; L = BAR * NB
S = '..'; G = open('../glitch/mk2.py').read()
exec(G[G.index("SRC = ["):G.index("seg = {}")].replace("x + (8,)", "x + (4,)"))        # the same track list as the glitch megamix
NB = 4; L = BAR * NB; seen = set(); TR = []
for nm, f, t0, bpm, nb in SRC:
    if f in seen: continue
    seen.add(f); TR.append((nm, f, t0, bpm))
rnd = np.random.RandomState(5); meter = pyln.Meter(SR)
def sos(x, f, kind, order=4): return signal.sosfilt(signal.butter(order, f, kind, fs=SR, output='sos'), x, axis=0)
def fade(x, n=96):
    x = x.copy(); n = min(n, len(x) // 2); r = np.linspace(0, 1, n)[:, None]; x[:n] *= r; x[-n:] *= r[::-1]; return x
def smp(name):
    x, r = sf.read('../trap/drums/%s.flac' % name, always_2d=True)
    if x.shape[1] == 1: x = np.repeat(x, 2, axis=1)
    return signal.resample_poly(x, SR, r, axis=0) if r != SR else x
KICKS = [[0, .75, 2.5], [0, 1.5, 2.75, 3.5], [0, .75, 2.5, 3.25], [0, 1.5, 2.5, 3.75]]
kick, snare, snap, hat, ohat = smp('bd_tek'), smp('drum_snare_hard'), smp('perc_snap'), smp('drum_cymbal_closed'), smp('drum_cymbal_open')
b8, _ = sf.read('b808.wav', always_2d=True); N808 = [b8[i * 8 * BEAT:i * 8 * BEAT + 4 * BEAT] for i in range(12)]     # notes 51..62 (78..147 Hz)
def put(buf, x, at, g=1.0):
    n = min(len(x), len(buf) - at)
    if n > 0: buf[at:at + n] += x[:n] * g
total = L * len(TR) + BAR * 3
mus = np.zeros((total, 2)); dr = np.zeros((total, 2)); kk = np.zeros((total, 2)); sub = np.zeros((total, 2)); duck = np.zeros(total)
for bi, (nm, f, t0, bpm) in enumerate(TR):
    out = 'seg_%s.wav' % nm; dur = (NB * 4 + 2) * 60 / bpm
    subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-ss', '%.4f' % t0, '-t', '%.4f' % dur, '-i', '%s/%s' % (S, f), '-af', 'rubberband=tempo=%.6f' % (BPM / bpm), '-ar', str(SR), '-ac', '2', out], check=True)
    x, _ = sf.read(out, always_2d=True); x = np.pad(x, ((0, max(0, L - len(x))), (0, 0)))[:L]
    # the block's bass note, for the 808
    m = x.mean(axis=1); sp = np.abs(np.fft.rfft(m * np.hanning(len(m)))); fr = np.fft.rfftfreq(len(m), 1 / SR); band = (fr > 39) & (fr < 300)
    pc = np.zeros(12)
    for fq, a in zip(fr[band], sp[band] ** 2): pc[int(round(69 + 12 * np.log2(fq / 440))) % 12] += a
    note = 51 + (int(np.argmax(pc)) - 51 % 12) % 12
    x = sos(x, 190, 'hp'); x = x * 10 ** ((-16 - meter.integrated_loudness(x)) / 20)
    y = x.copy()
    for bar in range(NB):                                  # light chops: a triplet stutter or a half-speed beat here and there
        for bt in (1, 3):
            a = bar * BAR + bt * BEAT; b = x[a:a + BEAT]; r = rnd.rand()
            if r < .16: n = BEAT // 3; y[a:a + 3 * n] = np.concatenate([fade(b[:n])] * 3)
            elif r < .26: y[a:a + BEAT] = fade(signal.resample(b[:BEAT // 2], BEAT, axis=0))
            elif r < .32: n = BEAT // 4; y[a:a + 4 * n] = np.concatenate([fade(b[:n])] * 4)
    o = bi * L + BAR * 1; put(mus, fade(y, 400), o)
    for bar in range(NB):
        t = o + bar * BAR; ks = KICKS[bar]; last = bar == NB - 1
        for i, k in enumerate(ks):
            at = t + int(k * BEAT); put(kk, kick, at); duck[at] = 1.0
            end = ks[i + 1] if i + 1 < len(ks) else 4.0; n = int(min(end - k, 1.6) * BEAT * .95)
            put(sub, fade(N808[note - 51][:n], 300), at)
        put(dr, snare, t + 2 * BEAT, 0.9); put(dr, snap, t + 2 * BEAT, 0.6)
        if last: put(dr, snare, t + int(3.5 * BEAT), .5); put(dr, snare, t + int(3.75 * BEAT), .7); put(dr, ohat, t + int(3.5 * BEAT), .5)
        k = 0.0
        while k < 4:
            if rnd.rand() < .2 and k % 1 == 0:
                div = rnd.choice([3, 4, 6])
                for j in range(div): put(dr, hat, t + int((k + j * .5 / div) * BEAT), .25 + .3 * j / div)
            else: put(dr, hat, t + int(k * BEAT), .5 if k % 1 == 0 else .3)
            k += .5
env = np.minimum(signal.lfilter([1.0], [1, -np.exp(-1 / (0.1 * SR))], duck), 1.0)
kk = sos(kk, 65, 'hp'); kk *= 10 ** ((-15.5 - meter.integrated_loudness(kk)) / 20)
dr = sos(dr, 200, 'hp'); dr *= 10 ** ((-18.5 - meter.integrated_loudness(dr)) / 20)
sub = sos(sos(sub, 72, 'hp', 6), 3000, 'lp'); sub = np.tanh(sub * 3) ; sub = sub.mean(axis=1, keepdims=True).repeat(2, axis=1); sub *= 10 ** ((-18.5 - meter.integrated_loudness(sub)) / 20)
y = kk + dr + sub * (1 - .5 * env)[:, None] + mus * (1 - .35 * env)[:, None]
# intro: the first track alone, filtered; then the beat drops
y[:BAR] = sos(mus[BAR:2 * BAR], 800, 'hp') * np.linspace(.3, 1, BAR)[:, None]
y = sos(y, 68, 'hp', 6)
y = y * 10 ** ((-10.0 - meter.integrated_loudness(y)) / 20); y = np.tanh(y * 1.5) / np.tanh(1.5) * 0.89
y = y * 10 ** ((-9.0 - meter.integrated_loudness(y)) / 20)
if np.abs(y).max() > 0.89: y = np.tanh(y / np.abs(y).max() * 1.6) / np.tanh(1.6) * 0.89
fd = int(2 * SR); y[-fd:] *= np.linspace(1, 0, fd)[:, None]
sp = np.abs(np.fft.rfft(y.mean(axis=1))) ** 2; f = np.fft.rfftfreq(len(y), 1 / SR); low = sp[f < 200].sum()
print('%d tracks, %.1f s, %.1f LUFS, peak %.2f, below 75 Hz %.1f%%, %.0f%% of the low end in 75-200 Hz' % (len(TR), len(y) / SR, meter.integrated_loudness(y), np.abs(y).max(), 100 * sp[f < 75].sum() / sp.sum(), 100 * sp[(f >= 75) & (f < 200)].sum() / low))
sf.write('Trap Megamix.wav', y, SR, subtype='PCM_24')
subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-i', 'Trap Megamix.wav', '-b:a', '320k', 'Trap Megamix.mp3'], check=True)
