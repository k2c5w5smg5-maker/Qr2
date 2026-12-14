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
def bus(prefix):
    y = np.zeros((N, 2))
    for f in sorted(glob.glob(os.path.join(D, 'stems', prefix + '*.wav'))): y += stem(os.path.basename(f)[:-4])
    return y
def crush(x, bits, ratio):
    y = np.repeat(x[::ratio], ratio, axis=0)[:len(x)]; q = 2 ** (bits - 1) - 1
    return np.round(y * q) / q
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

plan = song['plan']; DROP0, DROP1 = 18, 23                    # no drums at all for these bars (about 10 seconds)
def dub_bar(bar):                                             # half-time flavour for the wobble and growl slots: kick on every beat, one big snare on 3
    bar_groove(bar, clap_on=False, rim=False)
    hit('clap', 'sn_dub', at(bar, 2), 0.0); hit('clap', 'perc_snap', at(bar, 2), -3.0); hit('clap', 'sn_zome', at(bar, 2), -6.0)
for s_i, slot in enumerate(plan):
    for bar in (2 * s_i, 2 * s_i + 1):
        if DROP0 <= bar < DROP1: continue
        mode = slot['drums']
        if mode == 'intro': bar_groove(bar, kick_on=bar >= 1, clap_on=bar >= 2, open_on=bar >= 2, shaker=bar >= 1, g=-1.0)
        elif mode == 'house' or mode == 'break': bar_groove(bar, rim=bar % 4 >= 2, ride=bar >= 24)
        elif mode == 'half': dub_bar(bar)
        elif mode == 'end':
            if bar == 2 * s_i: crash(at(bar), 0); hit('kick', 'hk', at(bar), 1.0); kicks.append(at(bar))
        if bar % 4 == 3 and mode in ('house', 'half') and bar + 1 != DROP0: fill(bar)
        if bar % 8 == 0 and bar > 0 and mode != 'end': crash(at(bar), -3)
# into the dropout: one last crash; out of it: a tom run, a reverse cymbal and a crash
crash(at(DROP0), -4)
for i, t_ in enumerate(['drum_tom_hi_hard', 'drum_tom_hi_hard', 'drum_tom_mid_hard', 'drum_tom_mid_hard', 'drum_tom_lo_hard', 'drum_tom_lo_hard', 'drum_tom_lo_hard', 'drum_tom_lo_hard']):
    hit('perc', t_, at(DROP1 - 1, 2.0 + 0.25 * i), -9 + i * 0.6, [-0.4, -0.3, -0.1, 0, 0.1, 0.2, 0.3, 0.4][i])
revcrash(at(DROP1), -4); crash(at(DROP1), 0)
def duck(trigs, depth_db, release_ms):
    env = np.zeros(N); n_ = int(release_ms * 0.001 * SR * 4); t = np.arange(n_) / SR; shape = np.exp(-t / (release_ms * 0.001)); shape[:130] = np.linspace(0, 1, 130)
    for p_ in trigs: e = min(N, p_ + n_); env[p_:e] = np.maximum(env[p_:e], shape[:e - p_])
    return db(-depth_db * env)
pump = duck(kicks, 5.5, 140); pump_b = duck(kicks, 4.5, 100)


def level(x, target): l = lufs(x); return x * db(target - l) if l > -69 else x
def have(name): return os.path.exists(os.path.join(D, 'stems', name + '.wav'))
music = np.zeros((N, 2)); bass = np.zeros((N, 2))
def add_bus(prefix, target, eq, pans, pump_amt=0.0, wide=None, to_bass=False):
    global music, bass
    names = sorted(os.path.basename(f)[:-4] for f in glob.glob(os.path.join(D, 'stems', prefix + '*.wav')) if os.path.basename(f)[:-4][len(prefix):].isdigit() or os.path.basename(f)[:-4] == prefix)
    if not names: return
    y = np.zeros((N, 2))
    for i, n in enumerate(names): y += pan(eq(stem(n)), pans[i % len(pans)]) if pans[i % len(pans)] else eq(stem(n))
    y = level(y, target)
    if wide: y = widen(y, *wide)
    y = y * ((pump_b if to_bass else pump) ** pump_amt)[:, None]
    if to_bass: bass += y
    else: music += y
H = lambda f: (lambda x: hp(x, f))
# basses (sub stays clean and mono)
add_bus('bass', -15.0, lambda x: mono_below(lp(hp(x, 35), 3500), 300), [0], 1.0, to_bass=True)
add_bus('wob', -15.5, lambda x: shelf(hp(x, 85), 2000, 3.0), [0], 1.0, to_bass=True)
add_bus('growl', -16.5, lambda x: shelf(hp(x, 80), 3000, 1.5), [0], 1.0, to_bass=True)
add_bus('sine', -14.5, lambda x: lp(hp(x, 40), 5000), [0], 1.0, to_bass=True)
add_bus('sub', -19.5, lambda x: mono_below(lp(hp(x, 30), 110), 400), [0], 1.0, to_bass=True)
# chords and pads
add_bus('keys', -18.0, H(180), [-0.6, -0.2, 0.2, 0.6], 1.0)
add_bus('uke', -19.5, lambda x: shelf(hp(x, 300), 5000, 2.0), [-0.5, -0.15, 0.2, 0.55], 0.4, wide=(9.0, 0.4))
add_bus('wpad', -20.5, lambda x: lp(hp(x, 160), 9000), [-0.7, 0.0, 0.7], 0.9)
add_bus('str', -20.5, lambda x: lp(hp(x, 200), 10000), [-0.7, 0.0, 0.7], 0.8)
add_bus('hstab', -18.5, lambda x: peq(hp(x, 150), 2000, 1.5, 0.9), [-0.4, 0.0, 0.4], 0.5)
# melody voices: part 1 a little left, part 2 a little right is not known per stem, so each instrument gets its own place
for name, tgt, p_, eq in [('lead', -16.5, -0.2, lambda x: peq(hp(x, 200), 3000, 2.0, 0.9)), ('vln', -16.5, 0.25, lambda x: peq(hp(x, 180), 2500, 1.5, 0.9)),
                          ('horn', -16.0, 0.1, lambda x: peq(hp(x, 150), 1800, 1.5, 0.9)), ('robot', -17.5, -0.1, lambda x: peq(hp(x, 180), 2800, 2.0, 0.9)),
                          ('chip', -20.5, 0.3, lambda x: lp(crush(hp(x, 250), 8, 3), 14000)), ('bellm', -19.5, -0.3, H(300))]:
    if have(name): music += pan(widen(level(eq(stem(name)), tgt), 9.0, 0.3), p_)
add_bus('fl', -18.0, lambda x: shelf(hp(x, 250), 7000, 1.5), [0.15], 0.0, wide=(11.0, 0.5))
add_bus('fs', -19.0, H(300), [0.15], 0.0, wide=(11.0, 0.5))
add_bus('bell', -24.0, H(400), [0], 0.5, wide=(13.0, 0.7))
add_bus('chip16', -23.0, lambda x: lp(crush(hp(x, 250), 12, 2), 9000), [0], 0.5)
add_bus('gtrh', -24.0, H(300), [0], 0.0); add_bus('air', -29.0, H(200), [0], 0.0)
drum['clap'] = shelf(hp(drum['clap'], 150), 6000, 2.0); drum['hats'] = hp(drum['hats'], 500); drum['perc'] = hp(drum['perc'], 200); drum['cymbal'] = hp(drum['cymbal'], 300)
drums = drum['kick'] * db(-1) + drum['clap'] * db(-3) + drum['hats'] * db(1.5) + drum['perc'] * db(-2) + drum['cymbal'] * db(-6)
drums = comp(drums, -15, 2.0, 10, 120); drums = level(drums, -13.5)
pk = 20 * np.log10(np.abs(drums).max()); drums = soft_clip(drums, pk - 3.0)
verb = reverb(hp(drum['clap'] * db(-3) + music * 0.15, 300)) * db(-15)
mixbus = music + bass + drums + verb + drum['fx'] * db(-6)
# random stutters of the whole beat (seeded): a half-beat of 1/16 repeats at the end of some slots
rng = np.random.default_rng(2026); segs = []
for bar in range(5, 38, 2):
    if DROP0 - 1 <= bar <= DROP1 or rng.random() > 0.45: continue
    a = at(bar, 3.5); L = int((0.125 if rng.random() < 0.5 else 0.25) * SPB); segs.append((a, at(bar + 1), L))
def beat_repeat(x, segments):
    for a, b_, L in segments:
        sl = x[a:a + L].copy(); f = min(L // 4, int(0.003 * SR)); sl[:f] *= np.linspace(0, 1, f)[:, None]; sl[-f:] *= np.linspace(1, 0, f)[:, None]
        x[a:b_] = np.tile(sl, ((b_ - a) // L + 1, 1))[:b_ - a]
    return x
mixbus = beat_repeat(mixbus, segs)
def lp_sweep(t):
    t1 = 2 * spbar; t_out = (S_['END'] - 1) * spbar; t_end = S_['TAIL'] * spbar
    if t < t1: return 400 * ((18000 / 400) ** ((t / t1) ** 1.5))
    if t >= t_out: return 18000 * ((500 / 18000) ** min(1, (t - t_out) / (t_end - t_out)))
    return None
mixbus = stft_filter(mixbus, lp_sweep, mode='lp', reso_db=3.0)
m = hp(mixbus, 25, 2); m = mono_below(m, 130); m = shelf(m, 7000, 2.0); m = comp(m, -17, 1.6, 25, 220)
TARGET = -10.0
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
write(os.path.join(D, 'Skweepy Everything.wav'), m16, SR)
subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-i', os.path.join(D, 'Skweepy Everything.wav'), '-b:a', '320k', os.path.join(D, 'Skweepy Everything.mp3')], check=True)
print('master: %.1f s, integrated %.1f LUFS, true peak %.2f dBTP' % (len(m) / SR, final, tp))
