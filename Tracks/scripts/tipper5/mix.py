import json, os, sys, subprocess
import numpy as np
from scipy import signal
from scipy.ndimage import maximum_filter1d, minimum_filter1d
import pyloudnorm as pyln
D = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(D, '..', 'track'))
import soundfile as _sf
def read(p): x, r = _sf.read(p, dtype="float64", always_2d=True); return x, r
def write(p, x, r): _sf.write(p, np.clip(x, -1, 1), r, subtype="PCM_24")
SR = 44100; meter = pyln.Meter(SR)
def lufs(x):
    a = np.abs(x).max(axis=1); act = x[a > 1e-4]
    return meter.integrated_loudness(act) if len(act) > SR else -70.0
def db(v): return 10 ** (v / 20.0)

# ---- filters -------------------------------------------------------------------------------------------------
def hp(x, f, order=4): return signal.sosfilt(signal.butter(order, f, 'hp', fs=SR, output='sos'), x, axis=0)
def lp(x, f, order=4): return signal.sosfilt(signal.butter(order, f, 'lp', fs=SR, output='sos'), x, axis=0)
def peq(x, f, gain_db, q=1.0):
    A = 10 ** (gain_db / 40); w = 2 * np.pi * f / SR; al = np.sin(w) / (2 * q)
    bb = [1 + al * A, -2 * np.cos(w), 1 - al * A]; aa = [1 + al / A, -2 * np.cos(w), 1 - al / A]
    return signal.lfilter(np.array(bb) / aa[0], np.array(aa) / aa[0], x, axis=0)
def shelf(x, f, gain_db, high=True):
    A = 10 ** (gain_db / 40); w = 2 * np.pi * f / SR; al = np.sin(w) / 2 * np.sqrt(2); c = np.cos(w); s = 2 * np.sqrt(A) * al
    if high:
        bb = [A * ((A + 1) + (A - 1) * c + s), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - s)]
        aa = [(A + 1) - (A - 1) * c + s, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - s]
    else:
        bb = [A * ((A + 1) - (A - 1) * c + s), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - s)]
        aa = [(A + 1) + (A - 1) * c + s, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - s]
    return signal.lfilter(np.array(bb) / aa[0], np.array(aa) / aa[0], x, axis=0)
def pan(x, p):                                       # constant-power pan of a stereo signal, p in -1..1
    m = x.mean(axis=1); l = np.cos((p + 1) * np.pi / 4) * np.sqrt(2); r = np.sin((p + 1) * np.pi / 4) * np.sqrt(2)
    return np.stack([m * l, m * r], axis=1) * 0.5 + x * 0.5 * np.array([l, r])
def mono_below(x, f):                                # keeps everything under f in the middle
    mid = x.mean(axis=1, keepdims=True); side = x - mid
    return mid + hp(side, f, 2)

def widen(x, ms=11.0, amount=0.5, above=300):
    """Adds width to everything above `above` Hz: the side signal gets a short delayed copy (Haas), mono-safe below."""
    d = int(ms * 0.001 * SR); hi = hp(x, above, 2)
    m = hi.mean(axis=1); dl = np.concatenate([np.zeros(d), m[:-d]])
    side = (m - dl) * 0.5 * amount
    return x + np.stack([side, -side], axis=1)

def comp(x, thresh_db, ratio, attack_ms, release_ms, knee_db=6.0, key=None, chunk=64):
    """Feed-forward RMS-ish compressor, chunk-wise gain (smooth), optional external key."""
    k = (key if key is not None else x)
    lvl = np.sqrt(signal.lfilter([1 - np.exp(-1 / (0.005 * SR))], [1, -np.exp(-1 / (0.005 * SR))], (k ** 2).mean(axis=1)) + 1e-12)
    n = len(x) // chunk + 1; g = np.ones(n); cur = 1.0
    a = np.exp(-chunk / (attack_ms * 0.001 * SR)); r = np.exp(-chunk / (release_ms * 0.001 * SR))
    lv = np.pad(lvl, (0, n * chunk - len(lvl)))[: n * chunk].reshape(n, chunk).max(axis=1)
    over = 20 * np.log10(lv + 1e-12) - thresh_db
    gr = np.where(over <= -knee_db / 2, 0, np.where(over >= knee_db / 2, over * (1 - 1 / ratio),
                  (1 - 1 / ratio) * (over + knee_db / 2) ** 2 / (2 * knee_db)))
    target = db(-gr)
    for i in range(n):
        t = target[i]; cur = t + (cur - t) * (a if t < cur else r); g[i] = cur
    gs = np.interp(np.arange(len(x)), np.arange(n) * chunk + chunk / 2, g)
    return x * gs[:, None]

def limiter(x, ceiling_db=-1.0, look_ms=2.0, release_ms=80.0, chunk=32):
    c = db(ceiling_db); L = int(look_ms * 0.001 * SR)
    pk = maximum_filter1d(np.abs(x).max(axis=1), size=2 * L + 1)
    graw = np.minimum(1.0, c / (pk + 1e-12))
    n = len(x) // chunk + 1; gp = np.pad(graw, (0, n * chunk - len(graw)), constant_values=1).reshape(n, chunk).min(axis=1)
    g = np.ones(n); cur = 1.0; r = np.exp(-chunk / (release_ms * 0.001 * SR))
    for i in range(n):
        t = gp[i]; cur = t if t < cur else t + (cur - t) * r; g[i] = cur
    gs = np.interp(np.arange(len(x)), np.arange(n) * chunk, g)
    gs = minimum_filter1d(gs, size=chunk * 2 + 1)
    return x * gs[:, None]

def soft_clip(x, ceiling_db):
    """Oversampled soft clipper: shaves the very tops of transients smoothly (4x, so no aliasing grit)."""
    c = db(ceiling_db); up = signal.resample_poly(x, 4, 1, axis=0)
    k = 0.85 * c
    y = np.where(np.abs(up) <= k, up, np.sign(up) * (k + (c - k) * np.tanh((np.abs(up) - k) / (c - k))))
    return signal.resample_poly(y, 1, 4, axis=0)[:len(x)]

def stft_filter(x, cutoff_at, mode='lp', nfft=4096, hop=1024, reso_db=2.5):
    """Time-varying filter sweep in the STFT domain: cutoff_at(t_seconds) -> Hz (None = bypass)."""
    win = signal.windows.hann(nfft, sym=False)
    out = np.zeros((len(x) + nfft, 2)); norm = np.zeros(len(x) + nfft)
    f = np.fft.rfftfreq(nfft, 1 / SR)
    xp = np.pad(x, ((0, nfft), (0, 0)))
    for s in range(0, len(x), hop):
        c = cutoff_at((s + nfft / 2) / SR)
        frame = xp[s:s + nfft] * win[:, None]
        if c is not None:
            r = (f / c) if mode == 'lp' else (c / np.maximum(f, 1))
            H = 1 / np.sqrt(1 + r ** 8) * (1 + (db(reso_db) - 1) * np.exp(-0.5 * (np.log2(np.maximum(f, 1) / c) / 0.25) ** 2))
            frame = np.fft.irfft(np.fft.rfft(frame, axis=0) * H[:, None], nfft, axis=0)
        out[s:s + nfft] += frame * win[:, None]; norm[s:s + nfft] += win ** 2
    return out[:len(x)] / np.maximum(norm[:len(x)], 1e-6)[:, None]

def reverb_ir(seconds=1.8, predelay_ms=18, damp=0.55, seed=3):
    rng = np.random.default_rng(seed); n = int(seconds * SR); t = np.arange(n) / SR
    env = np.exp(-6.9 * t / seconds)
    ir = rng.standard_normal((n, 2)) * env[:, None]
    # darker as it decays
    for ch in range(2):
        ir[:, ch] = signal.sosfilt(signal.butter(1, 9000, 'lp', fs=SR, output='sos'), ir[:, ch])
    lp2 = signal.sosfilt(signal.butter(2, 2500, 'lp', fs=SR, output='sos'), ir, axis=0)
    mix = np.clip(t / seconds * 1.5, 0, 1)[:, None] * damp
    ir = ir * (1 - mix) + lp2 * mix
    ir = np.pad(ir, ((int(predelay_ms * 0.001 * SR), 0), (0, 0)))
    return ir / np.sqrt((ir ** 2).sum() / 2)
IR = reverb_ir()
def reverb(x): return np.stack([signal.fftconvolve(x[:, c], IR[:, c])[:len(x)] for c in range(2)], axis=1)

import json
M = json.load(open('meta.json')); BPM = M['bpm']
I = lambda beat: int(beat * 60.0 / BPM * SR)
st = lambda n: read('stems/%s.wav' % n)[0]
N = len(st(sorted(M['stems'])[0]))
def level(x, t): l = lufs(x); return x * db(t - l) if l > -69 else x
duck = np.zeros(N)
for b in M['kicks']:
    if I(b) < N: duck[I(b)] = 1.0
env = np.minimum(signal.lfilter([1.0], [1, -np.exp(-1 / (0.11 * SR))], duck), 1.0)
env = np.maximum(env, np.convolve(duck, np.linspace(0, 1, int(0.004 * SR)), 'full')[:N])
sc = lambda x, d: x * (1 - d * env)[:, None]
def smp(name):
    x, r = read('../trap/drums/%s.flac' % name)
    if x.shape[1] == 1: x = np.repeat(x, 2, axis=1)
    return signal.resample_poly(x, SR, r, axis=0) if r != SR else x
def place(name, hits, pitch=1.0):
    x = smp(name)
    if pitch != 1.0: x = signal.resample_poly(x, 100, int(100 * pitch), axis=0)
    out = np.zeros((N, 2))
    for bt, gn in hits:
        i = I(bt); n = min(len(x), N - i)
        if n > 0: out[i:i + n] += x[:n] * gn
    return out
D = M['drums']
kick = level(mono_below(hp(place('bd_boom', D['kick']), 80, 6) * 0.45 + hp(place('bd_tek', D['kick']), 90) * 0.6, 200), -17.5)
snare = level(hp(place('drum_snare_hard', D['snare']), 180), -17.5) + level(hp(place('sn_dolf', D['snare']), 250), -21.0)
snare = snare + reverb(snare) * db(-10)
ghost = pan(level(hp(place('elec_snare', D['ghost']), 300), -26.0), -0.15)
hats = pan(level(hp(place('drum_cymbal_closed', D['hat']), 6500), -27.5), 0.25) + pan(level(hp(place('drum_cymbal_open', D['ohat']), 4000), -27), -0.25)
perc = pan(level(hp(place('elec_tick', D['tick']), 1500), -27), -0.2) + pan(level(hp(place('perc_snap', D['snap']), 400), -24), 0.15)
drums = comp(kick + snare + ghost + hats, -16, 2.0, 8, 110) + perc + level(hp(place('drum_splash_hard', D['crash']), 2000), -26)
T = {'bass': -18.0, 'pad': -21.5, 'keys': -21.5, 'lead': -16.5, 'pluck': -21.5, 'chirp': -23.5, 'fx': -22.0}
snaps = pan(level(hp(place('perc_snap2', D['snap']), 400), -23), -0.1)
drums = drums + snaps
m = drums.copy(); k = 0
for fn in sorted(M['stems']):
    x = st(fn); r = fn.split('_')[0]; k += 1; side = (-1, 1)[k % 2]
    if r == 'bass':
        x = mono_below(lp(hp(x, 78, 8), 5000), 220)
        grit = lp(np.tanh(hp(x, 300, 2) * 40.0), 6000)                  # parallel saturation: harmonics above the bass, the bass itself untouched
        x = sc(x + grit * (np.sqrt(np.mean(x ** 2)) / (np.sqrt(np.mean(grit ** 2)) + 1e-9)) * db(-5), 0.45); x = level(x, T[r])
    elif r == 'pad': x = level(widen(hp(x, 250), 14, 0.6), T[r]); x = sc(x + reverb(x) * db(-14), 0.35)
    elif r == 'keys': x = level(pan(hp(x, 200), -0.2), T[r]); x = x + reverb(x) * db(-13)
    elif r == 'lead': x = level(widen(hp(x, 280), 9, 0.3), T[r]); x = sc(x + reverb(x) * db(-14), 0.2)
    elif r == 'pluck': x = level(pan(hp(x, 350), 0.35 * side), T[r]); x = x + pan(reverb(x), -0.35 * side) * db(-11)
    elif r == 'chirp': x = level(pan(hp(x, 600), 0.45 * side), T[r]); x = x + pan(reverb(x), -0.4 * side) * db(-12)
    else: x = widen(level(hp(x, 250), T['fx']), 12, 0.5)
    print('%-22s %6.1f LUFS' % (fn, lufs(x))); m = m + x
# soft glitch edits: a sixteenth stutter, a beat repeat and a tape stop, each on its own half beat
def stutter(y, b0, beats, div):
    a = I(b0); seg = I(b0 + 1.0 / div) - a; n = I(b0 + beats) - a
    w = np.ones(seg); f = min(64, seg // 4); w[:f] = np.linspace(0, 1, f); w[-f:] = np.linspace(1, 0, f)
    rep = np.tile(y[a:a + seg] * w[:, None], (n // seg + 1, 1))[:n]
    y[a:a + n] = rep
def tapestop(y, b0, beats):
    a = I(b0); n = I(b0 + beats) - a; sp = np.linspace(1, 0.05, n); pos = np.cumsum(sp); pos = pos - pos[0]
    for ch in range(2): y[a:a + n, ch] = np.interp(pos, np.arange(n), y[a:a + n, ch]) * np.linspace(1, 0, n) ** 0.5
def stop(y, b0, beats):
    a = I(b0); n = I(b0 + beats) - a; f = int(0.004 * SR)
    w = np.zeros(n); w[:f] = np.linspace(1, 0, f); w[-f:] = np.linspace(0, 1, f)
    y[a:a + n] *= w[:, None]
import random as _r
_r.seed(7); log = []
drops = [b for a0, z0, nm in M['secs'] if nm.startswith('drop') for b in range(a0, z0)]
for b in drops:
    t = b * 4; ph = b % 8
    if ph == 7: tapestop(m, t + 3, 1); log.append('tape'); continue
    kind = _r.choice(['st16', 'st32', 'rep', 'stop', 'stop2', 'st16', 'rep'])
    if kind == 'st16': stutter(m, t + 3.5, .5, 8)
    elif kind == 'st32': stutter(m, t + 3.75, .25, 16); stutter(m, t + 1.5, .25, 16)
    elif kind == 'rep': stutter(m, t + 3, 1, 4)
    elif kind == 'stop': stop(m, t + 3.5, .5)
    else: stop(m, t + 1.75, .25); stop(m, t + 3.75, .25)
    log.append(kind)
    if ph == 3 and _r.random() < .5: stutter(m, t + 1, .5, 8); log.append('st16b')
for a0, z0, nm in M['secs']:
    if nm.startswith('drop'): stop(m, a0 * 4 - 1, 1); log.append('predrop stop')
SE = {n: (a, z) for a, z, n in M['secs']}
tapestop(m, (SE['dropA'][1] - 1) * 4 + 3, 1)
print('glitch edits:', {k: log.count(k) for k in set(log)})
m = hp(m, 72, 6)
g = np.zeros(N)
for a0, z0, gd in ((0, 8, -1.0), tuple(SE['break']) + (-3.0,), tuple(SE['build2']) + (-1.5,), (SE['outro'][0], SE['outro'][1] + 4, -1.0)): g[I(a0 * 4):I(z0 * 4)] = gd
m = m * db(signal.lfilter([0.0005], [1, -0.9995], g))[:, None]
m = shelf(m, 220, -4.0, high=False)
pre = m * db(-12.0 - meter.integrated_loudness(m))
for it in range(6):
    y = limiter(soft_clip(pre, -1.5), -1.2, 2.0, 100)
    tp = 20 * np.log10(np.abs(signal.resample_poly(y, 4, 1, axis=0)).max())
    if tp > -1.0: y *= db(-1.0 - tp)
    got = meter.integrated_loudness(y)
    if abs(got + 9.5) < 0.15: break
    pre = pre * db(-9.5 - got)
fade = int(5 * SR); y[-fade:] *= np.linspace(1, 0, fade)[:, None] ** 2
spec = np.abs(np.fft.rfft(y.mean(axis=1))) ** 2; f = np.fft.rfftfreq(len(y), 1 / SR); low = spec[f < 200].sum()
print('%.1f s, %.1f LUFS | below 75 Hz %.1f%% of all energy, %.0f%% of the low end is in 75-200 Hz, below 220 Hz %.0f%% of all' % (len(y) / SR, meter.integrated_loudness(y), 100 * spec[f < 75].sum() / spec.sum(), 100 * spec[(f >= 75) & (f < 200)].sum() / low, 100 * spec[f < 220].sum() / spec.sum()))
for k in range(0, M['bars'] * 4, 32): print(k // 4, '%.1f' % meter.integrated_loudness(y[I(k):I(k + 32)]), end=' | ')
print()
write('Kiwibird x Skweepy Cheep - Glitch Hop (Upbeat Analog v2).wav', y, SR)
subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-i', 'Kiwibird x Skweepy Cheep - Glitch Hop (Upbeat Analog v2).wav', '-b:a', '320k', 'Kiwibird x Skweepy Cheep - Glitch Hop (Upbeat Analog v2).mp3'], check=True)
