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

import glob
S_ = S; spbar = 4 * 60.0 / BPM
N = int((S_['TAIL'] * 4 + 2) * SPB)
def stem(name):
    x = read(os.path.join(D, 'stems', name + '.wav'))[0]
    return x[:N] if len(x) >= N else np.pad(x, ((0, N - len(x)), (0, 0)))
def level(x, target): l = lufs(x); return x * db(target - l) if l > -69 else x
DR = os.path.join(D, '..', 'track', 'drums'); _c = {}
def smp(n):
    if n not in _c: _c[n] = read(os.path.join(DR, n + '.wav'))[0]
    return _c[n]
drum = {k: np.zeros((N, 2)) for k in ['kick', 'clap', 'hats', 'perc', 'cymbal', 'fx']}; kicks = []
def hit(b_, name, pos, g=0.0, pan_=0.0, cut=None, rev=False):
    s = smp(name)
    if rev: s = s[::-1]
    if cut: n_ = min(len(s), int(cut * SR)); s = s[:n_] * (np.cos(np.linspace(0, np.pi / 2, n_)) ** 2)[:, None]
    s = (pan(s, pan_) if pan_ else s) * db(g)
    if pos < 0: s = s[-pos:]; pos = 0
    e = min(N, pos + len(s)); drum[b_][pos:e] += s[:e - pos]
def house_kick():                                         # a 909-ish kick: the house click on a short, tight body
    k = smp('bd_haus').copy(); low = smp('bd_klub'); t = np.arange(len(low)) / SR
    low = (low * np.where(t < 0.04, 1.0, np.exp(-(t - 0.04) / 0.07))[:, None])[:int(0.26 * SR)]
    n_ = max(len(k), len(low)); y = np.zeros((n_, 2)); y[:len(k)] += k * 0.85; y[:len(low)] += low * 0.7
    y = peq(peq(hp(y, 38, 4), 55, 2.5, 1.2), 300, -3.0, 1.2); f = int(0.006 * SR); y[-f:] *= np.linspace(1, 0, f)[:, None]
    return y / np.abs(y).max() * 0.95
_c['hk'] = house_kick()
SW = 0.035                                                # a light 90s shuffle on the off 16ths
def bar_groove(bar, kick_on=True, clap_on=True, open_on=True, hats=True, shaker=True, ride=False, g=0.0):
    for beat in range(4):
        if kick_on: hit('kick', 'hk', at(bar, beat), g); kicks.append(at(bar, beat))
        if open_on: hit('hats', 'drum_cymbal_open', at(bar, beat + 0.5), -9 + g, 0.25, cut=0.2)
        if hats:
            hit('hats', 'hat_raw', at(bar, beat + 0.25 + SW), -21 + g, -0.3); hit('hats', 'hat_tap', at(bar, beat + 0.75 + SW), -16 + g, -0.25)
        if ride: hit('perc', 'ride_via', at(bar, beat + 0.5), -22 + g, -0.4, cut=0.35)
    if clap_on:
        for beat in (1, 3): hit('clap', 'perc_snap', at(bar, beat), -1 + g); hit('clap', 'sn_generic', at(bar, beat), -10 + g); hit('clap', 'perc_snap2', at(bar, beat) + int(0.012 * SR), -8 + g, 0.2)
    if shaker:
        for q in range(16): hit('perc', 'hat_cats', at(bar, q * 0.25 + (SW if q % 2 else 0)), -26 + (4 if q % 4 == 2 else 0) + g, 0.5)
def crash(pos, g=0.0): hit('cymbal', 'drum_splash_hard', pos, g - 5); hit('cymbal', 'drum_cymbal_hard', pos, g - 8, 0.2)
def revcrash(pos, g=0.0): hit('fx', 'drum_cymbal_hard', pos - len(smp('drum_cymbal_hard')), g - 4, rev=True)
def roll(bar, beats=4):                                   # the snare roll into a drop: 8ths, 16ths, 32nds, rising
    t0 = 4.0 - beats; i = 0; t = t0
    while t < 4.0 - 1e-9:
        step = 0.5 if t < t0 + beats * 0.4 else 0.25 if t < t0 + beats * 0.75 else 0.125
        hit('clap', 'sn_dub', at(bar, t), -22 + 14 * (t - t0) / beats, cut=0.15); t += step
for bar in range(0, 4): bar_groove(bar, clap_on=False, open_on=False, shaker=False, g=-2)
for bar in range(4, 8): bar_groove(bar, clap_on=False, shaker=bar >= 6, g=-1)
for bar in range(8, 16): bar_groove(bar)
for bar in range(16, 24): bar_groove(bar, ride=True)
for bar in range(24, 28): bar_groove(bar, kick_on=False, open_on=False, hats=bar >= 26, shaker=True, clap_on=bar >= 26, g=-3)
for bar in range(28, 38): bar_groove(bar, ride=bar >= 32)
for bar in (38, 39): bar_groove(bar, open_on=False, shaker=False, g=-2)
roll(15, 4); roll(27, 8 if False else 4); roll(26, 4)
for b_ in (8, 16, 28, 32): crash(at(b_), -2 if b_ in (16, 28) else -5)
revcrash(at(16)); revcrash(at(28)); hit('kick', 'hk', at(40), 0); crash(at(40), -3)
def duck(trigs, depth_db, release_ms):
    env = np.zeros(N); n_ = int(release_ms * 0.001 * SR * 4); t = np.arange(n_) / SR; shape = np.exp(-t / (release_ms * 0.001)); shape[:100] = np.linspace(0, 1, 100)
    for p_ in trigs: e = min(N, p_ + n_); env[p_:e] = np.maximum(env[p_:e], shape[:e - p_])
    return db(-depth_db * env)[:, None]
pump = duck(kicks, 9.0, 140); pumpb = duck(kicks, 12.0, 110)          # the 90s pump: everything breathes with the kick
def group(prefix, pans, eq, target):
    y = np.zeros((N, 2))
    for k, p_ in pans.items():
        f = os.path.join(D, 'stems', '%s%s.wav' % (prefix, k))
        if os.path.exists(f): y += pan(eq(stem('%s%s' % (prefix, k))), p_)
    return level(y, target)
bass = level(mono_below(peq(lp(hp(stem('bass'), 55), 4000), 700, 2.0, 0.8), 200), -16.0) * pumpb
organ = widen(level(peq(hp(stem('organ'), 120), 900, 1.5, 0.8), -17.0), 8.0, 0.4) * pump
piano = widen(group('piano', {0: -0.35, 1: -0.12, 2: 0.12, 3: 0.35}, lambda x: hp(x, 180), -16.5), 10.0, 0.4) * pump
pad = widen(group('pad', {0: -0.6, 1: 0.0, 2: 0.6}, lambda x: hp(x, 220), -21.0), 14.0, 0.7) * pump
stab = widen(group('stab', {0: -0.4, 1: 0.0, 2: 0.4}, lambda x: hp(x, 200), -18.5), 11.0, 0.5) * pump
hook = widen(level(hp(stem('hook'), 250), -17.5), 9.0, 0.5) * pump
hook2 = widen(level(hp(stem('hook2'), 250), -17.5), 9.0, 0.5) * pump
acid = pan(level(hp(stem('acid'), 90), -18.5), 0.1) * pump
chop = widen(level(hp(stem('chop'), 250), -18.0), 13.0, 0.6) * pump
fx = widen(level(hp(stem('fx'), 300), -21.0), 15.0, 0.8)
music = bass + organ + piano + pad + stab + hook + hook2 + acid + chop + fx
drum['clap'] = shelf(hp(drum['clap'], 150), 6000, 2.5); drum['hats'] = hp(drum['hats'], 600); drum['cymbal'] = hp(drum['cymbal'], 300)
drums = drum['kick'] * db(0.5) + drum['clap'] * db(-1) + shelf(drum['hats'], 9000, 1.5) * db(-1) + drum['perc'] * db(-2) + drum['cymbal'] * db(-6)
drums = comp(drums, -15, 2.0, 10, 120); drums = level(drums, -12.5)
pk = 20 * np.log10(np.abs(drums).max()); drums = soft_clip(drums, pk - 3.0)
verb = reverb(hp(drum['clap'] * db(-4) + music * 0.15, 300)) * db(-14) * pump
mixbus = music + drums + verb + drum['fx'] * db(-4)
def sweep(t):                                              # intro opens up; the break closes down and lifts back
    if t < 8 * spbar: return 700 * ((18000 / 700) ** ((t / (8 * spbar)) ** 1.6))
    if 24 * spbar <= t < 28 * spbar: u = (t - 24 * spbar) / (4 * spbar); return 1200 * ((18000 / 1200) ** (u ** 2.2))
    return None
mixbus = stft_filter(mixbus, sweep, mode='lp', reso_db=3.0)
m = hp(mixbus, 25, 2); m = mono_below(m, 130); m = shelf(m, 7000, 1.5); m = comp(m, -17, 1.6, 25, 220)
TARGET = -9.0
il = meter.integrated_loudness(m); m *= db(-12.0 - il); pre = m
for it in range(6):
    y = limiter(soft_clip(pre, -1.5), -1.2, 2.0, 100)
    up = signal.resample_poly(y, 4, 1, axis=0); tp = 20 * np.log10(np.abs(up).max())
    if tp > -1.0: y *= db(-1.0 - tp)
    got = meter.integrated_loudness(y)
    if abs(got - TARGET) < 0.15: break
    pre = pre * db(TARGET - got)
m = y; fade = int(2.0 * SR); m[-fade:] *= np.linspace(1, 0, fade)[:, None] ** 2
final = meter.integrated_loudness(m); up = signal.resample_poly(m, 4, 1, axis=0); tp = 20 * np.log10(np.abs(up).max())
m16 = m + (np.random.default_rng(7).random(m.shape) - np.random.default_rng(8).random(m.shape)) / 32768.0
write(os.path.join(D, 'Skweepy 90s.wav'), m16, SR)
subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-i', os.path.join(D, 'Skweepy 90s.wav'), '-b:a', '320k', os.path.join(D, 'Skweepy 90s.mp3')], check=True)
print('master: %.1f s, integrated %.1f LUFS, true peak %.2f dBTP' % (len(m) / SR, final, tp))
