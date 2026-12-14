# Mix and master "Skweepy Drop" v2. Stems: Skweepy Cheep renders (stems/*.wav). Drums: CC0 samples (Sonic Pi / freesound).
import json, os, sys, subprocess
import numpy as np
from scipy import signal
from scipy.ndimage import maximum_filter1d, minimum_filter1d
import pyloudnorm as pyln
D = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(D, '..', 'track'))
from wavio import read, write

song = json.load(open(os.path.join(D, 'song.json'))); S = song['sections']; GAP = song['gap']
SR = 44100; BPM = song['bpm']; SPB = SR * 60.0 / BPM
N = int((S['END'] * 4 + 6) * SPB)
def at(bar, beat=0.0): return int(round((bar * 4 + beat) * SPB))
meter = pyln.Meter(SR)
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

import glob, random
S_ = S; spbar = 4 * 60.0 / BPM
N = int((S_['TAIL'] * 4 + 2) * SPB)
def stem(name):
    x = read(os.path.join(D, 'stems', name + '.wav'))[0]
    return x[:N] if len(x) >= N else np.pad(x, ((0, N - len(x)), (0, 0)))
def level(x, target): l = lufs(x); return x * db(target - l) if l > -69 else x
# ---- drums: CC0 samples, a country train beat (brushy snare 16ths) in the verse, a backbeat with ride in the choruses ----
DR = os.path.join(D, '..', 'track', 'drums'); _c = {}
def smp(n):
    if n not in _c: _c[n] = read(os.path.join(DR, n + '.wav'))[0]
    return _c[n]
drum = {k: np.zeros((N, 2)) for k in ['kick', 'snare', 'hats', 'cymbal']}
rnd = random.Random(5)
def hit(bus, name, pos, g=0.0, pan_=0.0, cut=None):
    s = smp(name)
    if cut: n_ = min(len(s), int(cut * SR)); s = s[:n_] * (np.cos(np.linspace(0, np.pi / 2, n_)) ** 2)[:, None]
    s = (pan(s, pan_) if pan_ else s) * db(g)
    pos = max(0, pos); e = min(N, pos + len(s)); drum[bus][pos:e] += s[:e - pos]
def hum(): return int(rnd.uniform(-0.004, 0.004) * SR)
def train(bar, g=0.0):
    for q in range(16):
        acc = q in (4, 12); light = q % 2 == 1
        hit('snare', 'drum_snare_soft', at(bar, q * 0.25) + hum(), g + (-4 if acc else -17 if light else -12), 0.1, cut=0.09 if not acc else 0.25)
    for bt in (0, 2): hit('kick', 'drum_bass_soft', at(bar, bt) + hum(), g - 3)
    for bt in (1, 3): hit('hats', 'drum_cymbal_pedal', at(bar, bt) + hum(), g - 16, 0.3)
def backbeat(bar, g=0.0, ride=True):
    for bt in (0, 2): hit('kick', 'drum_bass_hard', at(bar, bt) + hum(), g - 4)
    hit('kick', 'drum_bass_soft', at(bar, 2.5) + hum(), g - 9)
    for bt in (1, 3): hit('snare', 'drum_snare_hard', at(bar, bt) + hum(), g - 3, 0.1); hit('snare', 'sn_generic', at(bar, bt) + hum(), g - 14, 0.1)
    for e in range(8):
        if ride: hit('cymbal', 'ride_tri', at(bar, e * 0.5) + hum(), g - (17 if e % 2 else 14), -0.35, cut=0.5)
        else: hit('hats', 'drum_cymbal_closed', at(bar, e * 0.5) + hum(), g - (17 if e % 2 else 14), -0.3, cut=0.15)
def crash(pos, g=0.0): hit('cymbal', 'drum_splash_soft', pos, g - 9, 0.4); hit('cymbal', 'drum_cymbal_soft', pos, g - 11, -0.4)
def tomfill(bar):
    for i, (bt, t) in enumerate([(2.0, 'drum_tom_hi_hard'), (2.5, 'drum_tom_hi_hard'), (3.0, 'drum_tom_mid_hard'), (3.5, 'drum_tom_lo_hard')]):
        hit('snare', t, at(bar, bt), -11 + i, -0.3 + 0.2 * i, cut=0.4)
for bar in range(4, 12): train(bar, -1.0 if bar < 8 else 0.0)
for bar in list(range(12, 20)) + list(range(28, 36)): backbeat(bar, 0.0)
for bar in range(20, 24): train(bar, -0.5)
for bar in range(24, 28): backbeat(bar, -0.5, ride=False)
for bar in (36, 37): backbeat(bar, 0.0)
for bar in (11, 19, 27, 35): tomfill(bar)
for bar in (4, 12, 20, 24, 28, 36): crash(at(bar), -2 if bar in (12, 28) else -5)
hit('kick', 'drum_bass_hard', at(38), -3); crash(at(38), 0)
# ---- the band ------------------------------------------------------------------------------------------------------
def group(prefix, pans, eq, target):
    y = np.zeros((N, 2))
    for k, p_ in pans.items():
        f = os.path.join(D, 'stems', '%s%s.wav' % (prefix, k))
        if os.path.exists(f): y += pan(eq(stem('%s%s' % (prefix, k))), p_)
    return level(y, target)
geq = lambda x: shelf(peq(peq(hp(x, 80), 220, -2.5, 1.0), 3200, 1.5, 0.8), 9000, 2.0)
gA = group('gA', {k: -0.55 + 0.04 * k for k in range(6)}, geq, -17.5)     # the main acoustic, left
gB = group('gB', {k: 0.6 - 0.04 * k for k in range(6)}, geq, -20.5)       # the double, right
gm = pan(level(hp(stem('gmute'), 200), -27.0), -0.3)
gf = pan(level(geq(stem('gfill')), -19.0), 0.25)
bass = level(mono_below(lp(hp(stem('bass'), 35), 4000), 250), -16.5)
def crush(x, bits=6, hold=6):
    y = x[::hold].repeat(hold, axis=0)[:len(x)]; q = 2 ** (bits - 1); return np.round(y * q) / q
fid_raw = peq(hp(stem('fiddle'), 180), 2800, 1.0, 0.9)
vg = np.ones(N); vg[at(4) - 2000:at(12)] = db(9.0); vg = np.convolve(vg, np.ones(2000) / 2000, 'same'); fid_raw = fid_raw * vg[:, None]
gl = np.zeros(N)                                           # the glitch break and the frozen tails get crushed a little
for a_, b_ in [(at(20), at(24))]: gl[a_:b_] = 1.0
gl = np.convolve(gl, np.ones(400) / 400, 'same')[:, None]
fid_raw = fid_raw * (1 - gl) + crush(fid_raw * 1.5, 7, 4) / 1.5 * gl
fid = pan(level(fid_raw, -16.5), 0.12)
fid2 = pan(level(hp(stem('fiddle2'), 200), -21.0), -0.35)
steel = widen(level(hp(stem('steel0') + stem('steel1'), 150), -20.0), 13.0, 0.6)
lead = pan(level(peq(hp(stem('lead'), 120), 2500, 1.5, 0.8), -17.5), 0.2)
piano = group('piano', {0: -0.25, 1: 0.0, 2: 0.25}, lambda x: lp(hp(x, 150), 11000), -21.5)
music = gA + gB + gm + gf + bass + fid + fid2 + steel + lead + piano
drum['snare'] = hp(drum['snare'], 120); drum['hats'] = hp(drum['hats'], 400); drum['cymbal'] = hp(drum['cymbal'], 300)
drums = drum['kick'] * db(-1.0) + lp(drum['snare'], 9000) + drum['hats'] * db(-2) + drum['cymbal'] * db(-3)
drums = comp(drums, -18, 2.0, 8, 120); drums = level(drums, -17.0)
verb = reverb(hp(music * 0.22 + drum['snare'] * db(-8), 250)) * db(-13)
mixbus = music + drums + verb
m = hp(mixbus, 28, 2); m = mono_below(m, 120); m = shelf(m, 8000, 1.5); m = comp(m, -18, 1.5, 30, 250)
TARGET = -10.5
il = meter.integrated_loudness(m); m *= db(-14.0 - il); pre = m
for it in range(6):
    y = limiter(soft_clip(pre, -1.5), -1.2, 2.0, 100)
    up = signal.resample_poly(y, 4, 1, axis=0); tp = 20 * np.log10(np.abs(up).max())
    if tp > -1.0: y *= db(-1.0 - tp)
    got = meter.integrated_loudness(y)
    if abs(got - TARGET) < 0.15: break
    pre = pre * db(TARGET - got)
m = y; fade = int(2.5 * SR); m[-fade:] *= np.linspace(1, 0, fade)[:, None] ** 2
final = meter.integrated_loudness(m); up = signal.resample_poly(m, 4, 1, axis=0); tp = 20 * np.log10(np.abs(up).max())
m16 = m + (np.random.default_rng(7).random(m.shape) - np.random.default_rng(8).random(m.shape)) / 32768.0
write(os.path.join(D, 'Skweepy Country.wav'), m16, SR)
subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-i', os.path.join(D, 'Skweepy Country.wav'), '-b:a', '320k', os.path.join(D, 'Skweepy Country.mp3')], check=True)
print('master: %.1f s, integrated %.1f LUFS, true peak %.2f dBTP' % (len(m) / SR, final, tp))
