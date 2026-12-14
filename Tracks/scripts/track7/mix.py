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
import glob
S_ = S; spbar = 4 * 60.0 / BPM
N = int((S_['TAIL'] * 4 + 2) * SPB)
def stem(name):
    x = read(os.path.join(D, 'stems', name + '.wav'))[0]
    return x[:N] if len(x) >= N else np.pad(x, ((0, N - len(x)), (0, 0)))
def bus(prefix):
    y = np.zeros((N, 2))
    for f in sorted(glob.glob(os.path.join(D, 'stems', prefix + '*.wav'))): y += stem(os.path.basename(f)[:-4])
    return y
# ---- drums (CC0 samples), house at 122 BPM with a light swing on the off 16ths -----------------------------------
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
def house_kick():
    k = smp('bd_haus').copy(); low = smp('bd_klub'); t = np.arange(len(low)) / SR
    low = (low * np.where(t < 0.04, 1.0, np.exp(-(t - 0.04) / 0.06))[:, None])[:int(0.24 * SR)]
    n_ = max(len(k), len(low)); y = np.zeros((n_, 2)); y[:len(k)] += k * 0.8; y[:len(low)] += low * 0.7
    y = peq(peq(hp(y, 40, 4), 58, 2.0, 1.3), 280, -3.0, 1.2); f = int(0.006 * SR); y[-f:] *= np.linspace(1, 0, f)[:, None]
    return y / np.abs(y).max() * 0.95
_c['hk'] = house_kick()
SW = 0.035                                               # swing: the 2nd and 4th 16th of each beat arrive late
def bar_groove(bar, kick_on=True, clap_on=True, open_on=True, hats=True, shaker=True, rim=False, ride=False, g=0.0):
    for beat in range(4):
        if kick_on: hit('kick', 'hk', at(bar, beat), g); kicks.append(at(bar, beat))
        if open_on: hit('hats', 'drum_cymbal_open', at(bar, beat + 0.5), -10 + g, 0.25, cut=0.22)
        if hats:
            hit('hats', 'hat_raw', at(bar, beat + 0.25 + SW), -20 + g, -0.3); hit('hats', 'hat_tap', at(bar, beat + 0.75 + SW), -15 + g, -0.25)
            if not open_on: hit('hats', 'drum_cymbal_closed', at(bar, beat + 0.5), -12 + g, 0.25)
        if ride: hit('perc', 'ride_via', at(bar, beat), -21 + g, -0.4, cut=0.45); hit('perc', 'ride_via', at(bar, beat + 0.5), -25 + g, -0.4, cut=0.3)
    if clap_on:
        for beat in (1, 3): hit('clap', 'perc_snap', at(bar, beat), -1 + g); hit('clap', 'sn_generic', at(bar, beat), -9 + g)
    if shaker:
        for q in range(16): hit('perc', 'hat_cats', at(bar, q * 0.25 + (SW if q % 2 else 0)), -27 + (4 if q % 4 == 2 else 0) + g, 0.5)
    if rim:
        for beat in (1.75 + SW, 3.25 + SW): hit('perc', 'elec_wood', at(bar, beat), -15 + g, 0.4)
def crash(pos, g=0.0): hit('cymbal', 'drum_splash_hard', pos, g - 4); hit('cymbal', 'drum_cymbal_hard', pos, g - 7, 0.2)
def revcrash(pos, g=0.0): hit('fx', 'drum_cymbal_hard', pos - len(smp('drum_cymbal_hard')), g, rev=True)
def fill(bar):
    for i in range(8): hit('clap', 'sn_dub', at(bar, 3.0 + 0.125 * i), -20 + 1.6 * i, cut=0.12)

K = S_['KICK']
_c['click'] = hp(smp('bd_zum'), 900) * 1.6                      # the click on top of every kick
def clicks(bar, g=0.0, full=True):
    for q in range(16):
        acc = q % 4 == 0
        hit('perc', 'elec_tick', at(bar, q * 0.25 + (SW if q % 2 else 0)), (-14 if acc else -20) + g, 0.35 if q % 2 else -0.35)
    for beat in (0.75, 1.75, 2.75, 3.75): hit('perc', 'elec_wood', at(bar, beat + SW), -13 + g, 0.4)
    if full:
        for beat in (1, 3): hit('clap', 'perc_snap2', at(bar, beat) + 220, -6 + g, 0.2)
        hit('hats', 'hat_snap', at(bar, 1.5), -12 + g, -0.3); hit('hats', 'hat_snap', at(bar, 3.5), -12 + g, 0.3)
ghost = [at(bar, beat) for bar in range(0, S_['END']) for beat in range(4)]        # the pump runs from the first beat
# ---- drums: no kick until bar 22 (44.7 s) -----------------------------------------------------------------------------
for bar in range(0, K):
    if bar < 4: continue
    bar_groove(bar, kick_on=False, clap_on=bar >= 12, open_on=bar >= 8, hats=True, shaker=True, rim=bar >= 16, g=-1.5)
    clicks(bar, -3.0, full=bar >= 12)
for i in range(16):                                              # the build: a snare roll into a short stop
    t = 2 * 4 + i * 0.5 if False else None
s0 = at(K - 2); 
for q in range(28):
    beat = q * 0.25 if q < 16 else 4 + (q - 16) * 0.125 * 2
    if beat >= 7.25: break
    hit('clap', 'sn_dub', s0 + int(beat * SPB), -18 + q * 0.5, cut=0.15)
revcrash(at(K), -3); hit('fx', 'perc_swoosh', at(K) - 9000, -4)
crash(at(K), 1); hit('fx', 'misc_cineboom', at(K), -6, cut=3.0)
for i, bar in enumerate(range(K, S_['END'] - 2)):
    bar_groove(bar, rim=True, ride=i >= 8)
    clicks(bar, 0.0)
    for beat in range(4): hit('kick', 'click', at(bar, beat), -2.0)
    if i % 8 == 7: fill(bar)
    if i % 8 == 0 and i: crash(at(bar), -3)
crash(at(S_['END'] - 2), 0); hit('kick', 'hk', at(S_['END'] - 2), 1.0); kicks.append(at(S_['END'] - 2))

def duck(trigs, depth_db, release_ms):
    env = np.zeros(N); n_ = int(release_ms * 0.001 * SR * 4); t = np.arange(n_) / SR; shape = np.exp(-t / (release_ms * 0.001)); shape[:130] = np.linspace(0, 1, 130)
    for p_ in trigs: e = min(N, p_ + n_); env[p_:e] = np.maximum(env[p_:e], shape[:e - p_])
    return db(-depth_db * env)
pre = np.zeros(N); pre[:at(K)] = 1.0; pre = np.convolve(pre, np.ones(4000) / 4000, 'same')
pump = duck(ghost, 6.0, 170) ** pre * duck(ghost, 7.5, 170) ** (1 - pre)
pump_b = duck(ghost, 5.0, 120)
def level(x, target): l = lufs(x); return x * db(target - l) if l > -69 else x
def sumparts(prefix, pans, eq):
    names = sorted(os.path.basename(f)[:-4] for f in glob.glob(os.path.join(D, 'stems', prefix + '*.wav')))
    names = [n for n in names if n == prefix or n[len(prefix):].isdigit()]
    y = np.zeros((N, 2))
    for i, n in enumerate(names): y += pan(eq(stem(n)), pans[i % len(pans)])
    return y
FADES = song.get('fades', {})
def faded(x, part):
    pts = sorted(FADES.get(part, []))
    if not pts: return x
    t = np.array([p[0] for p in pts]) * SPB; g = np.array([p[1] for p in pts])
    env = np.interp(np.arange(len(x)), t, g, left=g[0], right=g[-1]) ** 2           # equal-power-ish curve
    return x * env[:, None]
def has(n): return os.path.exists(os.path.join(D, 'stems', n + '.wav'))
pad_ = level(sumparts('wpad', (-0.7, -0.25, 0.25, 0.7), lambda x: lp(hp(x, 150), 9000)), -21.0) * pump[:, None]
keys_ = level(sumparts('keys', (-0.5, -0.15, 0.15, 0.5), lambda x: hp(x, 200)), -19.5) * pump[:, None]
uke_ = widen(level(sumparts('uke', (-0.5, -0.15, 0.2, 0.55), lambda x: shelf(hp(x, 300), 5000, 2.0)), -19.0), 9.0, 0.4) * (pump ** 0.5)[:, None]
str_ = level(sumparts('str', (-0.7, 0.0, 0.7), lambda x: lp(hp(x, 200), 10000)), -21.0) * (pump ** 0.8)[:, None]
bass = (level(mono_below(lp(hp(stem('hbass'), 35), 4000), 300), -15.5) + level(mono_below(lp(hp(stem('bass'), 35), 3500), 300), -15.0)
        + level(lp(hp(stem('sine'), 40), 5000), -14.5)) * pump_b[:, None]
talk = faded(widen(level(peq(hp(stem('talk'), 60), 2500, 2.0, 0.9), -16.0), 9.0, 0.3), 'talk')
g = faded(stem('egtr'), 'egtr') + 0.8 * faded(stem('egtrlo'), 'egtr') + 0.6 * faded(stem('egtr5'), 'egtr')
gtr = level(peq(peq(hp(g, 90), 400, -2.0, 1.0), 2200, 2.5, 0.9), -15.0)
gtr = np.stack([gtr.mean(axis=1), np.concatenate([np.zeros(600), gtr.mean(axis=1)[:-600]])], axis=1)          # double-tracked
gtrm = level(hp(stem('egtrm'), 120), -20.5)
horn = faded(widen(level(peq(hp(stem('horn'), 150), 1800, 1.5, 0.9), -16.0), 9.0, 0.3), 'horn')
gtr_bus = (gtr + pan(gtrm, -0.3)) * (pump ** 0.4)[:, None]
fx = level(hp(stem('air'), 200), -28.0) + level(hp(stem('bell'), 400), -24.0)
# the filter-house intro: everything musical opens up from 300 Hz over the first eight bars
def lp_sweep(t):
    t1 = 8 * spbar; t_out = (S_['END'] - 2) * spbar; t_end = S_['TAIL'] * spbar
    if t < t1: return 300 * ((18000 / 300) ** ((t / t1) ** 1.4))
    if t >= t_out: return 18000 * ((600 / 18000) ** min(1, (t - t_out) / (t_end - t_out)))
    return None
loop = stft_filter(pad_ + keys_ + uke_ + str_ + bass, lp_sweep, mode='lp', reso_db=4.0)
music = loop + talk + horn + gtr_bus + fx
drum['clap'] = shelf(hp(drum['clap'], 150), 6000, 2.0); drum['hats'] = hp(drum['hats'], 500); drum['perc'] = hp(drum['perc'], 200); drum['cymbal'] = hp(drum['cymbal'], 300)
drums = drum['kick'] * db(0) + drum['clap'] * db(-3) + shelf(drum['hats'], 8000, 3.0) * db(1.0) + shelf(drum['perc'], 5000, 2.0) * db(-1) + drum['cymbal'] * db(-6)
drums = comp(drums, -15, 2.0, 10, 120); drums = level(drums, -13.0)
pk = 20 * np.log10(np.abs(drums).max()); drums = soft_clip(drums, pk - 3.0)
verb = reverb(hp(drum['clap'] * db(-3) + talk * 0.3 + horn * 0.2 + gtr * 0.15, 300)) * db(-15)
mixbus = music + drums + verb + drum['fx'] * db(-5)
gp = at(K, -0.25); f_ = int(0.01 * SR)                       # a short stop before the kick: everything but the swoosh and reverse cymbal
gate = np.ones(N); gate[gp - f_:gp] = np.linspace(1, 0, f_); gate[gp:at(K) - 1] = 0; gate[at(K) - 1:at(K) - 1 + f_] = np.linspace(0, 1, f_)
mixbus = (mixbus - drum['fx'] * db(-5)) * gate[:, None] + drum['fx'] * db(-5)
ride_ = np.zeros(N); ride_[:at(K)] = -1.5; ride_[at(K):] = 0.8
mixbus = mixbus * db(np.convolve(ride_, np.ones(2205) / 2205, 'same'))[:, None]
m = hp(mixbus, 25, 2); m = mono_below(m, 130); m = shelf(m, 7000, 2.0); m = comp(m, -17, 1.6, 25, 220)
TARGET = -9.5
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
write(os.path.join(D, 'Skweepy Pump.wav'), m16, SR)
subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-i', os.path.join(D, 'Skweepy Pump.wav'), '-b:a', '320k', os.path.join(D, 'Skweepy Pump.mp3')], check=True)
print('master: %.1f s, integrated %.1f LUFS, true peak %.2f dBTP' % (len(m) / SR, final, tp))
