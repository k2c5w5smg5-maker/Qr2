import json, os, sys, subprocess
import numpy as np
from scipy import signal
from scipy.ndimage import maximum_filter1d, minimum_filter1d
import pyloudnorm as pyln
D = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(D, '..', 'track'))
from wavio import read, write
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


# ---- "Skweepy Flip": each ten-second song is mixed on its own (its drums, its balance, its decade's colour), brought to the
# same loudness, cut to its exact length and butted against the next with a 3 ms fade. One master over the whole thing.
import random
song = json.load(open(os.path.join(D, 'song.json')))
DR = os.path.join(D, '..', 'track', 'drums'); _c = {}
def smp(n, speed=1.0):
    key = (n, speed)
    if key not in _c:
        x = read(os.path.join(DR, n + '.wav'))[0]
        if speed != 1.0: x = signal.resample_poly(x, 100, int(round(100 * speed)), axis=0)
        _c[key] = x
    return _c[key]
def house_kick():                                         # a tight club kick: the click of one sample on the short body of another
    k = smp('bd_haus').copy(); low = smp('bd_klub'); t = np.arange(len(low)) / SR
    low = (low * np.where(t < 0.04, 1.0, np.exp(-(t - 0.04) / 0.07))[:, None])[:int(0.26 * SR)]
    n_ = max(len(k), len(low)); y = np.zeros((n_, 2)); y[:len(k)] += k * 0.85; y[:len(low)] += low * 0.7
    y = peq(peq(hp(y, 38, 4), 55, 2.5, 1.2), 300, -3.0, 1.2); f = int(0.006 * SR); y[-f:] *= np.linspace(1, 0, f)[:, None]
    return y / np.abs(y).max() * 0.95
_c[('hk', 1.0)] = house_kick()
def gated_snare():                                        # the 80s snare: a burst of reverb, shut off after a quarter second
    s = smp('drum_snare_hard'); n_ = int(0.5 * SR); dry = np.zeros((n_, 2)); dry[:min(n_, len(s))] = s[:n_]
    rng = np.random.default_rng(11); ir = rng.standard_normal((int(0.5 * SR), 2)) * np.exp(-np.arange(int(0.5 * SR)) / (0.25 * SR))[:, None]
    wet = np.stack([signal.fftconvolve(dry[:, c], ir[:, c])[:n_] for c in range(2)], axis=1); wet = hp(wet / np.abs(wet).max(), 300)
    gate = np.ones(n_); g0 = int(0.24 * SR); g1 = int(0.27 * SR); gate[g0:g1] = np.linspace(1, 0, g1 - g0); gate[g1:] = 0
    y = dry * 0.9 + wet * 0.55 * gate[:, None]; return y / np.abs(y).max() * 0.95
_c[('gated', 1.0)] = gated_snare()
def level(x, target): l = lufs(x); return x * db(target - l) if l > -69 else x

ROLE = dict(bass=dict(lv=-15.5, w=0.0), sub=dict(lv=-14.5, w=0.0), chord=dict(lv=-18.0, w=0.45), pad=dict(lv=-21.5, w=0.7), lead=dict(lv=-16.5, w=0.0),
            arp=dict(lv=-20.5, w=0.3), stab=dict(lv=-18.5, w=0.5), fx=dict(lv=-24.0, w=0.6),
            dkick=dict(lv=-14.5, w=0.0), dsnare=dict(lv=-17.5, w=0.0), dclap=dict(lv=-19.5, w=0.2), dhat=dict(lv=-25.0, w=0.3), dperc=dict(lv=-24.0, w=-0.35))
def role_eq(role, x):
    if role == 'bass': return mono_below(lp(hp(x, 42), 6000), 200)
    if role == 'sub':  return mono_below(lp(hp(x, 36), 3500), 300)
    if role == 'dkick': return mono_below(hp(x, 35), 200)
    if role in ('dsnare', 'dclap', 'dhat', 'dperc'): return hp(x, 150)
    if role == 'pad':  return hp(x, 220)
    return hp(x, 170)

class Kit:                                                # drums for one section
    def __init__(k, sec, n):
        k.spb = SR * 60.0 / sec['bpm']; k.bpb = sec['bpb']; k.n = n; k.kicks = []
        k.bus = {b: np.zeros((n, 2)) for b in ['kick', 'snare', 'hats', 'perc', 'cymbal']}
        k.rnd = random.Random(hash(sec['name']) % 1000 if False else len(sec['name']) * 7 + sec['bpm'])
    def at(k, bar, beat=0.0): return int(round((bar * k.bpb + beat) * k.spb))
    def hit(k, bus, name, bar, beat, g=0.0, pan_=0.0, cut=None, speed=1.0):
        s = smp(name, speed)
        if cut: n_ = min(len(s), int(cut * SR)); s = s[:n_] * (np.cos(np.linspace(0, np.pi / 2, n_)) ** 2)[:, None]
        s = (pan(s, pan_) if pan_ else s) * db(g)
        pos = k.at(bar, beat) + int(k.rnd.uniform(-0.0015, 0.0015) * SR) * (bus != 'kick')
        pos = max(0, pos)
        if pos >= k.n: return
        e = min(k.n, pos + len(s)); k.bus[bus][pos:e] += s[:e - pos]
        if bus == 'kick': k.kicks.append(pos)
    def crash(k, bar, beat=0.0, g=0.0): k.hit('cymbal', 'drum_splash_hard', bar, beat, g - 6); k.hit('cymbal', 'drum_cymbal_hard', bar, beat, g - 9, 0.2)
    def toms(k, bar, beat, g=-8.0):
        for i, t in enumerate(['drum_tom_hi_hard', 'drum_tom_hi_hard', 'drum_tom_mid_hard', 'drum_tom_mid_hard', 'drum_tom_lo_hard', 'drum_tom_lo_hard']):
            k.hit('snare', t, bar, beat + 0.25 * i, g + 0.6 * i, -0.4 + 0.16 * i, cut=0.35)

def drums_disco(k):
    for bar in range(4):
        for bt in range(4):
            k.hit('kick', 'drum_bass_hard', bar, bt, -2)
            k.hit('hats', 'drum_cymbal_open', bar, bt + 0.5, -11, 0.25, cut=0.17)
            for q in (0, 0.25, 0.75): k.hit('hats', 'drum_cymbal_closed', bar, bt + q, -17 if q else -14, 0.25, cut=0.08)
        for bt in (1, 3): k.hit('snare', 'drum_snare_hard', bar, bt, -5, 0.05); k.hit('snare', 'perc_snap', bar, bt, -8)
    for bt in (0, 0.75, 1.5): k.hit('kick', 'drum_bass_hard', 4, bt, -1); k.hit('snare', 'drum_snare_hard', 4, bt, -6); k.hit('cymbal', 'drum_splash_soft', 4, bt, -10, 0.3)
    k.toms(4, 2.5, -7); k.crash(0, 0, -3)
    return -14.0
def drums_trap(k):
    for bar in range(6):
        for st in ((0.0, 1.75, 2.5) if bar % 2 == 0 else (0.0, 0.75, 2.75, 3.25)): k.hit('kick', 'hk', bar, st, -2)
        k.hit('snare', 'perc_snap', bar, 2.0, 0); k.hit('snare', 'sn_dub', bar, 2.0, -5)
        t = 0.0
        while t < 4.0:
            if k.rnd.random() < 0.22 and t % 1.0 >= 0.5:
                div = k.rnd.choice([6, 8, 12])
                for i in range(div // 2): k.hit('hats', 'hat_snap', bar, t + i * (1.0 / div), -14 + i * 0.6, 0.2)
                t += 0.5
            else:
                k.hit('hats', 'hat_snap', bar, t, -11 if t % 1.0 == 0 else -14, 0.2); t += 0.25
        if bar % 2 == 1: k.hit('hats', 'drum_cymbal_open', bar, 3.5, -12, -0.2, cut=0.3)
    k.crash(0, 0, -4)
    return -14.5
def drums_synthpop(k):
    for bar in range(5):
        for bt in range(4):
            k.hit('kick', 'hk', bar, bt, -1)
            for q in (0, 0.5): k.hit('hats', 'drum_cymbal_closed', bar, bt + q, -15 if q else -13, 0.3, cut=0.1)
        for bt in (1, 3): k.hit('snare', 'gated', bar, bt, -1); k.hit('snare', 'perc_snap', bar, bt, -10)
    k.toms(4, 2.5, -6); k.crash(0, 0, -4)
    return -13.5
def drums_jungle(k):
    A = dict(K=[0, 10], S=[4, 12], G=[7, 9]); B = dict(K=[0, 2, 10, 11], S=[4, 13], G=[7, 9, 15])
    for bar in range(7):
        pat = A if bar % 2 == 0 else B
        for st in pat['K']: k.hit('kick', 'drum_bass_hard', bar, st * .25, -2, speed=1.15)
        for st in pat['S']: k.hit('snare', 'drum_snare_hard', bar, st * .25, -2, 0.05, speed=1.25)
        for st in pat['G']: k.hit('snare', 'drum_snare_soft', bar, st * .25, -11, 0.1, speed=1.25, cut=0.12)
        for st in range(0, 16, 2): k.hit('hats', 'drum_cymbal_closed', bar, st * .25, -13 if st % 4 == 0 else -16, 0.3, speed=1.2, cut=0.09)
        k.hit('hats', 'drum_cymbal_open', bar, 3.5, -13, -0.3, speed=1.2, cut=0.2)
    for i in range(8): k.hit('snare', 'drum_snare_hard', 6, 2 + i * .25, -12 + i, 0.05, speed=1.25, cut=0.12)
    k.crash(0, 0, -5)
    return -13.0
def drums_funk(k):
    for bar in range(4):
        for st in (0, 7, 10): k.hit('kick', 'drum_bass_hard', bar, st * .25, -2)
        for st in (4, 12): k.hit('snare', 'drum_snare_hard', bar, st * .25, -3, 0.05)
        for st in (6, 9, 15): k.hit('snare', 'drum_snare_soft', bar, st * .25, -13, 0.1, cut=0.12)
        for st in range(16):
            if st != 14: k.hit('hats', 'drum_cymbal_closed', bar, st * .25, -14 if st % 2 == 0 else -19, 0.3, cut=0.07)
        k.hit('hats', 'drum_cymbal_open', bar, 3.5, -11, 0.3, cut=0.22)
    for st in (13, 14, 15): k.hit('snare', 'drum_snare_hard', 3, st * .25, -8 + (st - 13) * 2, 0.05, cut=0.15)
    return -14.5
def drums_dubstep(k):
    for bar in range(6):
        k.hit('kick', 'hk', bar, 0, 0); k.hit('kick', 'bd_fat', bar, 0, -6)
        if bar % 2 == 1: k.hit('kick', 'hk', bar, 2.75, -3)
        k.hit('snare', 'drum_snare_hard', bar, 2, -1); k.hit('snare', 'sn_dub', bar, 2, -4); k.hit('snare', 'perc_snap', bar, 2, -5)
        for e in range(8): k.hit('hats', 'hat_snap', bar, e * .5, -15 if e % 2 else -12, 0.25)
        for i in range(4): k.hit('hats', 'hat_snap', bar, 3.5 + i * .125, -17 + i, 0.25)
    k.crash(0, 0, -3); k.crash(4, 0, -5)
    return -13.5
def drums_electro(k): return None                        # the drums are synth presets (stems)
def drums_house(k):
    SW = 0.035
    for bar in range(5):
        for bt in range(4):
            k.hit('kick', 'hk', bar, bt, 0)
            k.hit('hats', 'drum_cymbal_open', bar, bt + 0.5, -9, 0.25, cut=0.2)
            k.hit('hats', 'hat_raw', bar, bt + 0.25 + SW, -21, -0.3); k.hit('hats', 'hat_tap', bar, bt + 0.75 + SW, -16, -0.25)
        for bt in (1, 3): k.hit('snare', 'perc_snap', bar, bt, -1); k.hit('snare', 'sn_generic', bar, bt, -10); k.hit('snare', 'perc_snap2', bar, bt + 0.02, -8, 0.2)
        for q in range(16): k.hit('perc', 'hat_cats', bar, q * .25 + (SW if q % 2 else 0), -26 + (4 if q % 4 == 2 else 0), 0.5)
    k.crash(0, 0, -4)
    return -12.5
def drums_prog(k):
    for bar in range(8):
        k.hit('kick', 'drum_bass_soft', bar, 0, -2)
        for bt in range(3): k.hit('cymbal', 'ride_tri', bar, bt, -13 if bt == 0 else -16, -0.35, cut=0.5)
        k.hit('snare', 'drum_snare_soft', bar, 2, -7, 0.05)
        if bar in (3, 7):
            for i, t in enumerate(['drum_tom_hi_hard', 'drum_tom_mid_hard', 'drum_tom_mid_hard', 'drum_tom_lo_hard']): k.hit('snare', t, bar, 1 + i * .5, -9 + i, -0.3 + 0.2 * i, cut=0.4)
    k.crash(0, 0, -6); k.crash(4, 0, -4)
    return -16.5
def drums_future(k):
    for bar in range(6):
        for st in ((0, 1.5) if bar % 2 == 0 else (0, 2.75)): k.hit('kick', 'hk', bar, st, 0)
        k.hit('snare', 'perc_snap', bar, 2, 0); k.hit('snare', 'sn_generic', bar, 2, -6); k.hit('snare', 'elec_hi_snare', bar, 2, -8)
        for e in range(8): k.hit('hats', 'hat_snap', bar, e * .5, -16 if e % 2 else -13, 0.25)
        if bar % 2 == 1:
            for i in range(6): k.hit('hats', 'hat_snap', bar, 3.0 + i / 6.0, -17 + i * 0.7, 0.25)
    for i in range(8): k.hit('snare', 'sn_dub', 5, 2 + i * .25, -18 + 1.8 * i, cut=0.14)
    k.crash(0, 0, -3)
    return -14.0
def drums_gfunk(k):
    SW = 0.06
    for bar in range(4):
        for st in (0, 3, 8, 10): k.hit('kick', 'drum_bass_hard', bar, st * .25 + (SW if st % 2 else 0), -2 if st in (0, 8) else -5)
        for bt in (1, 3): k.hit('snare', 'drum_snare_hard', bar, bt, -3, 0.05); k.hit('snare', 'perc_snap', bar, bt, -6)
        for e in range(8): k.hit('hats', 'drum_cymbal_closed', bar, e * .5, -14 if e % 2 == 0 else -17, 0.3, cut=0.09)
        for q in range(1, 16, 2): k.hit('perc', 'hat_cats', bar, q * .25 + SW, -25, 0.5)
        if bar % 2 == 1: k.hit('hats', 'drum_cymbal_open', bar, 3.5, -12, 0.3, cut=0.25)
    return -14.5
def drums_synthwave(k):
    for bar in range(4):
        for bt in range(4):
            k.hit('kick', 'hk', bar, bt, -1)
            for q in range(4): k.hit('hats', 'drum_cymbal_closed', bar, bt + q * .25, -15 if q == 0 else -19 if q != 2 else -17, 0.3, cut=0.07)
        for bt in (1, 3): k.hit('snare', 'gated', bar, bt, 0)
    k.toms(3, 2.5, -6)
    k.hit('kick', 'hk', 4, 0, 0); k.hit('snare', 'gated', 4, 0, -2); k.crash(4, 0, 1); k.crash(0, 0, -4)
    return -13.5
DRUMS = dict(disco=drums_disco, trap=drums_trap, synthpop=drums_synthpop, jungle=drums_jungle, funk=drums_funk, dubstep=drums_dubstep, electro=drums_electro,
             house=drums_house, prog=drums_prog, future=drums_future, gfunk=drums_gfunk, synthwave=drums_synthwave)
VERB = {'70s': 0.14, '80s': 0.22, '90s': 0.12, 'modern': 0.16}

def colour(era, x):
    if era == '70s':                                      # tape: softer top, a little saturation, a narrower picture
        x = lp(np.tanh(x * 1.6) / 1.6, 10500, 2); m = x.mean(axis=1, keepdims=True); return m + (x - m) * 0.8
    if era == '80s': return shelf(x, 8000, 1.5)
    if era == '90s': return peq(x, 3000, 1.0, 0.8)
    return shelf(x, 10000, 1.5)

out = []; marks = []
TAIL = int(2.5 * SR)
for si, sec in enumerate(song['sections']):
    n = int(round(sec['seconds'] * SR)); last = si == len(song['sections']) - 1; full = n + TAIL
    def stem(name):
        x = read(os.path.join(D, 'stems', name + '.wav'))[0]
        return x[:full] if len(x) >= full else np.pad(x, ((0, full - len(x)), (0, 0)))
    kit = Kit(sec, full); drum_level = DRUMS[sec['name']](kit)
    duck = np.ones((full, 1))
    if sec['pump'] > 0 and kit.kicks:
        env = np.zeros(full); rel = 0.13; n_ = int(rel * SR * 4); t = np.arange(n_) / SR; shape = np.exp(-t / rel); shape[:100] = np.linspace(0, 1, 100)
        for p_ in kit.kicks: e = min(full, p_ + n_); env[p_:e] = np.maximum(env[p_:e], shape[:e - p_])
        duck = db(-sec['pump'] * env)[:, None]
    music = np.zeros((full, 2)); synth_drums = np.zeros((full, 2))
    for gname, g in sorted(sec['groups'].items()):
        role = g['role']; R = ROLE[role]; k_ = len(g['stems']); y = np.zeros((full, 2))
        for j, sname in enumerate(sorted(g['stems'])):
            p_ = (R['w'] * (2.0 * j / (k_ - 1) - 1.0)) if k_ > 1 else (R['w'] if role in ('dhat', 'dperc', 'dclap') else 0.0)
            x = role_eq(role, stem(sname)); y += pan(x, p_) if p_ else x
        y = level(y, R['lv'] + (1.5 if (role == 'bass' and sec['name'] == 'dubstep') else 0.0))
        if role in ('chord', 'pad', 'arp', 'stab', 'fx') and k_ == 1: y = widen(y, 11.0, 0.4)
        if role.startswith('d'): synth_drums += y
        else: music += y * (duck ** (1.3 if role in ('bass', 'sub') else 1.0))
    drums = np.zeros((full, 2))
    if drum_level is not None:
        b = kit.bus
        drums = b['kick'] + shelf(hp(b['snare'], 120), 6000, 1.5) * db(-1) + hp(b['hats'], 500) * db(-1) + hp(b['perc'], 500) * db(-2) + hp(b['cymbal'], 300) * db(-4)
        drums = level(comp(drums, -15, 2.0, 10, 120), drum_level)
        pk = 20 * np.log10(np.abs(drums).max() + 1e-9); drums = soft_clip(drums, pk - 2.5)
        if sec['name'] == 'jungle': drums = np.tanh(drums * 2.0) / 2.0 * 1.25                 # the crunch of a sampled break
    else:
        synth_drums = comp(synth_drums, -14, 2.0, 5, 100)
    snare_send = (kit.bus['snare'] if drum_level is not None else synth_drums * 0.3)
    wet = reverb(hp(music * VERB[sec['era']] + snare_send * db(-9), 280)) * db(-12)
    x = colour(sec['era'], music + drums + synth_drums + wet)
    x = comp(hp(x, 28, 2), -16, 1.6, 20, 200)
    x *= db(-13.0 - meter.integrated_loudness(x[:n]))                                         # every song at the same loudness
    f_in = int(0.001 * SR); f_out = int(0.003 * SR)
    if last:
        x = x[:full].copy(); fade = int(2.0 * SR); x[-fade:] *= (np.linspace(1, 0, fade) ** 2)[:, None]
    else:
        x = x[:n].copy(); x[-f_out:] *= np.linspace(1, 0, f_out)[:, None]                     # the cut: gone within 3 ms
    x[:f_in] *= np.linspace(0, 1, f_in)[:, None]
    marks.append((sum(len(o) for o in out) / SR, sec['name'], sec['era'], 20 * np.log10(np.abs(x).max())))
    out.append(x)
m = np.concatenate(out, axis=0)
m = mono_below(hp(m, 25, 2), 120)
TARGET = -9.5
pre = m * db(-12.5 - meter.integrated_loudness(m))
for it in range(6):
    y = limiter(soft_clip(pre, -1.5), -1.2, 2.0, 100)
    up = signal.resample_poly(y, 4, 1, axis=0); tp = 20 * np.log10(np.abs(up).max())
    if tp > -1.0: y *= db(-1.0 - tp)
    got = meter.integrated_loudness(y)
    if abs(got - TARGET) < 0.15: break
    pre = pre * db(TARGET - got)
m = y
final = meter.integrated_loudness(m); up = signal.resample_poly(m, 4, 1, axis=0); tp = 20 * np.log10(np.abs(up).max())
m16 = m + (np.random.default_rng(7).random(m.shape) - np.random.default_rng(8).random(m.shape)) / 32768.0
write(os.path.join(D, 'Skweepy Flip.wav'), m16, SR)
subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-i', os.path.join(D, 'Skweepy Flip.wav'), '-b:a', '320k', os.path.join(D, 'Skweepy Flip.mp3')], check=True)
for t, name, era, pk in marks: print('%6.2f s  %-10s %-6s section peak %.1f dB' % (t, name, era, pk))
print('master: %.1f s, integrated %.1f LUFS, true peak %.2f dBTP' % (len(m) / SR, final, tp))
