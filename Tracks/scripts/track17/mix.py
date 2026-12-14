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


# ---- "Skweepy Grit": mix and master --------------------------------------------------------------------------------------
import random
song = json.load(open(os.path.join(D, 'song.json'))); S = song['sections']; BPM = song['bpm']; SPB = SR * 60.0 / BPM
N = int(((S['END'] + 2) * 4) * SPB)
def at(bar, beat=0.0): return int(round((bar * 4 + beat) * SPB))
def stem(name):
    x = read(os.path.join(D, 'stems', name + '.wav'))[0]
    return x[:N] if len(x) >= N else np.pad(x, ((0, N - len(x)), (0, 0)))
def level(x, target): l = lufs(x); return x * db(target - l) if l > -69 else x
DR = os.path.join(D, '..', 'track', 'drums'); _c = {}
def smp(n):
    if n not in _c: _c[n] = read(os.path.join(DR, n + '.wav'))[0]
    return _c[n]
def house_kick():
    k = smp('bd_haus').copy(); low = smp('bd_klub'); t = np.arange(len(low)) / SR
    low = (low * np.where(t < 0.04, 1.0, np.exp(-(t - 0.04) / 0.07))[:, None])[:int(0.26 * SR)]
    n_ = max(len(k), len(low)); y = np.zeros((n_, 2)); y[:len(k)] += k * 0.85; y[:len(low)] += low * 0.7
    y = peq(peq(hp(y, 62, 4), 90, 3.5, 1.2), 300, -3.0, 1.2); f = int(0.006 * SR); y[-f:] *= np.linspace(1, 0, f)[:, None]     # the kick's weight at 90 Hz
    return y / np.abs(y).max() * 0.95
_c['hk'] = house_kick()
def big_snare():                                          # layered, with a short gated room behind it
    n_ = int(0.55 * SR); y = np.zeros((n_, 2))
    for name, g in (('drum_snare_hard', -2), ('sn_dub', -3), ('perc_snap', -5), ('elec_hi_snare', -9)):
        s = smp(name)[:n_]; y[:len(s)] += s * db(g)
    rng = np.random.default_rng(5); ir = rng.standard_normal((int(0.4 * SR), 2)) * np.exp(-np.arange(int(0.4 * SR)) / (0.2 * SR))[:, None]
    wet = np.stack([signal.fftconvolve(y[:, c], ir[:, c])[:n_] for c in range(2)], axis=1); wet = hp(wet / np.abs(wet).max(), 350)
    gate = np.ones(n_); g0 = int(0.26 * SR); g1 = int(0.30 * SR); gate[g0:g1] = np.linspace(1, 0, g1 - g0); gate[g1:] = 0
    y = y + wet * 0.35 * gate[:, None]; y = np.tanh(y * 1.5) / 1.5
    return y / np.abs(y).max() * 0.95
_c['big'] = big_snare()
drum = {k: np.zeros((N, 2)) for k in ['kick', 'snare', 'hats', 'cymbal', 'fx', 'roll']}; kicks = []; snares = []
rnd = random.Random(140)
def hit(bus, name, pos, g=0.0, pan_=0.0, cut=None, rev=False):
    s = smp(name)
    if rev: s = s[::-1]
    if cut: n_ = min(len(s), int(cut * SR)); s = s[:n_] * (np.cos(np.linspace(0, np.pi / 2, n_)) ** 2)[:, None]
    s = (pan(s, pan_) if pan_ else s) * db(g)
    if pos < 0: s = s[-pos:]; pos = 0
    if pos >= N: return
    e = min(N, pos + len(s)); drum[bus][pos:e] += s[:e - pos]
def kick(bar, beat, g=0.0): hit('kick', 'hk', at(bar, beat), g); hit('kick', 'bd_fat', at(bar, beat), g - 6); kicks.append(at(bar, beat))
def snare(bar, beat, g=0.0): hit('snare', 'big', at(bar, beat), g); snares.append(at(bar, beat))
def crash(bar, g=0.0): hit('cymbal', 'drum_splash_hard', at(bar), g - 5); hit('cymbal', 'drum_cymbal_hard', at(bar), g - 8, 0.2)
def revcrash(bar, g=0.0): hit('fx', 'drum_cymbal_hard', at(bar) - len(smp('drum_cymbal_hard')), g - 4, rev=True)
def roll(bar, beat0, beat1, div, g0, g1):
    n_ = int(round((beat1 - beat0) * div))
    for i in range(n_): hit('roll', 'sn_dub', at(bar, beat0 + i / div), g0 + (g1 - g0) * i / max(1, n_ - 1), cut=0.16); hit('roll', 'drum_snare_soft', at(bar, beat0 + i / div), g0 - 4 + (g1 - g0) * i / max(1, n_ - 1), cut=0.14)
def drop_bar(bar, heavy=False):
    kick(bar, 0)
    if bar % 2 == 1: kick(bar, 2.75, -3)
    if heavy and bar % 4 == 2: kick(bar, 1.5, -5)
    snare(bar, 2)
    if bar % 4 == 3: hit('snare', 'drum_snare_soft', at(bar, 3.75), -8, 0.1, cut=0.15); hit('snare', 'drum_snare_hard', at(bar, 3.5), -9, 0.1, cut=0.15)
    for e in range(8): hit('hats', 'hat_snap', at(bar, e * .5) + int(rnd.uniform(-.001, .001) * SR), -12 if e % 2 == 0 else -15, 0.25)
    if heavy:
        for q in range(1, 16, 2): hit('hats', 'hat_raw', at(bar, q * .25), -22, -0.3)
    hit('hats', 'drum_cymbal_open', at(bar, 3.5), -13, -0.25, cut=0.25)
    if rnd.random() < 0.3:
        for i in range(4): hit('hats', 'hat_snap', at(bar, 1.5 + i * .125), -17 + i, 0.25)
for bar in range(4, 8): kick(bar, 0, -4); [hit('hats', 'hat_tap', at(bar, e * .5), -18 if e % 2 else -15, 0.3) for e in range(8)]
for bar in (8, 9): [kick(bar, bt, -2) for bt in range(4)]
roll(8, 0, 4, 2, -16, -12); roll(9, 0, 4, 2, -12, -9); roll(10, 0, 4, 4, -11, -6); roll(11, 0, 2, 8, -8, -2)
revcrash(12, 0); revcrash(34, 0); revcrash(8, -6)
for bar in range(12, 28): drop_bar(bar)
for bar in range(34, 50): drop_bar(bar, heavy=True)
for bar in (12, 20, 34, 42): crash(bar, -2 if bar in (12, 34) else -5)
for bar in (12, 34): hit('fx', 'misc_cineboom', at(bar), -5, cut=3.0)
kick(28, 0, -3); kick(30, 0, -3); snare(29, 2, -4); snare(31, 2, -4)
roll(32, 0, 4, 4, -14, -8); roll(33, 0, 3, 8, -9, -2)
kick(50, 0); snare(50, 0, -3); crash(50, 0); hit('fx', 'misc_cineboom', at(50), -4, cut=4.0)

def duck(trigs, depth_db, release_ms):
    env = np.zeros(N); n_ = int(release_ms * 0.001 * SR * 4); t = np.arange(n_) / SR; shape = np.exp(-t / (release_ms * 0.001)); shape[:100] = np.linspace(0, 1, 100)
    for p_ in trigs: e = min(N, p_ + n_); env[p_:e] = np.maximum(env[p_:e], shape[:e - p_])
    return db(-depth_db * env)[:, None]
def crush(x, bits=8, hold=3):
    y = x[::hold].repeat(hold, axis=0)[:len(x)]; q = 2 ** (bits - 1); return np.round(y * q) / q
# ---- the growl bus: every growl at the same loudness, then drive, a crushed copy underneath, and presence -----------------
growls = np.zeros((N, 2)); gp = random.Random(3)
for name, p in sorted(song['parts'].items()):
    if p['role'] != 'growl': continue
    x = hp(stem(name), 85 if name != 'g_sub_wobble' else 72)
    x = level(x, -17.0 if name != 'g_sub_wobble' else -16.0)
    growls += pan(x, gp.uniform(-0.18, 0.18)) if name != 'g_sub_wobble' else mono_below(x, 250)
g = np.tanh(growls * 3.0) / 3.0 * 1.6                                   # drive
g = g + crush(hp(g, 300) * 1.5, 7, 4) / 1.5 * db(-9)                    # grit: a 7-bit, quarter-rate copy of the mids
g = peq(peq(g, 2600, 2.5, 0.8), 350, -1.5, 1.0)
g = widen(mono_below(g, 160), 9.0, 0.45, above=350)
growl_bus = level(comp(g, -14, 2.5, 5, 90), -13.0) * duck(kicks, 5.0, 90) * duck(snares, 3.0, 70)
sub_raw = hp(stem('sub'), 70); sub_raw = np.tanh(sub_raw * 3.0) / 3.0                      # the sub plays 78-196 Hz; a little saturation
sub = level(mono_below(lp(sub_raw, 350), 400), -15.0) * duck(kicks, 9.0, 90)
highs = np.zeros((N, 2))
for name, lv, pn in (('h_metal_screech', -19.5, 0.3), ('h_screamer', -19.5, -0.3), ('h_laser_zap', -19.0, 0.0), ('h_lead', -18.5, 0.1)):
    highs += pan(level(hp(stem(name), 400), lv), pn)
highs = widen(np.tanh(highs * 2.0) / 2.0, 12.0, 0.5)
beep = widen(level(hp(stem('beep'), 800), -24.0), 15.0, 0.8)
ooh = level(pan(hp(stem('ooh0'), 250), -0.5) + hp(stem('ooh1'), 250) + pan(hp(stem('ooh2'), 250), 0.5), -22.5)
drone = widen(level(hp(stem('drone'), 78), -19.0), 14.0, 0.7)
ghost = widen(level(hp(stem('ghost0') + stem('ghost1'), 300), -24.0), 16.0, 0.8)
bell = level(hp(stem('bell'), 120), -18.0) + pan(level(hp(stem('bowl'), 200), -21.0), -0.2)
box = pan(level(hp(stem('box'), 500), -19.5), 0.25)
vox = level(peq(hp(stem('vox'), 90), 1200, 2.0, 0.8), -16.5)
riser = level(hp(stem('riser'), 300), -17.0)
for a_, b_ in ((at(S['BUILD']), at(S['DROP1'], -2)), (at(S['BUILD2']), at(S['DROP2'], -1))):             # the riser swells
    riser[a_:b_] *= (np.linspace(0.05, 1, b_ - a_) ** 1.5)[:, None]
siren = widen(level(hp(stem('siren'), 300), -22.0), 13.0, 0.7)
atmos = ooh + drone + ghost + bell + box + vox + riser + siren + beep
music = growl_bus + sub + highs + atmos
drum['snare'] = shelf(hp(drum['snare'], 110), 6000, 2.0); drum['hats'] = hp(drum['hats'], 600); drum['cymbal'] = hp(drum['cymbal'], 300); drum['roll'] = hp(drum['roll'], 200)
drums = hp(drum['kick'], 62) * db(0.5) + drum['snare'] * db(0.5) + shelf(drum['hats'], 9000, 1.5) * db(-2) + drum['cymbal'] * db(-5) + drum['roll'] * db(-2)
drums = comp(drums, -14, 2.5, 8, 110); drums = np.tanh(drums * 1.8) / 1.8                               # gritty drums too
drums = level(drums, -12.0)
verb = reverb(hp(drum['snare'] * db(-7) + drum['roll'] * db(-8) + highs * 0.25 + atmos * 0.3, 300)) * db(-11)
mixbus = music + drums + verb + hp(drum['fx'], 75) * db(-3)
# the builds thin out from below, so the drops land with all their weight; the intro opens up from dark
spbar = 4 * 60.0 / BPM
def hp_sweep(t):
    for b0, b1 in ((S['BUILD'], S['DROP1']), (S['BUILD2'], S['DROP2'])):
        if b0 * spbar <= t < b1 * spbar: u = (t - b0 * spbar) / ((b1 - b0) * spbar); return 30 * ((500 / 30.0) ** (u ** 1.4))
    return None
def lp_sweep(t):
    if t < 8 * spbar: return 500 * ((18000 / 500.0) ** ((t / (8 * spbar)) ** 1.7))
    return None
mixbus = stft_filter(stft_filter(mixbus, hp_sweep, mode='hp', reso_db=2.0), lp_sweep, mode='lp', reso_db=2.0)
def stutter(x, src, slice_len, dst, repeats):                                                         # the whole mix repeats a slice
    f = int(0.002 * SR); sl = x[src:src + slice_len].copy(); sl[:f] *= np.linspace(0, 1, f)[:, None]; sl[-f:] *= np.linspace(1, 0, f)[:, None]
    for i in range(repeats): x[dst + i * slice_len:dst + (i + 1) * slice_len] = sl
for bar, src_beat, div, reps in ((S['DROP2'] + 5, 2.5, 4, 4), (S['DROP2'] + 13, 2.0, 8, 8), (S['DROP1'] + 9, 1.0, 4, 2)):
    sl = int(SPB / div); stutter(mixbus, at(bar, src_beat), sl, at(bar, 4.0) - reps * sl, reps)
m = hp(mixbus, 62, 4); m = mono_below(m, 120)                 # nothing is asked of the speakers below the bass range (75-200 Hz); m = shelf(m, 8000, 1.5); m = comp(m, -16, 1.8, 20, 180)
TARGET = -8.5
pre = m * db(-11.5 - meter.integrated_loudness(m))
for it in range(6):
    y = limiter(soft_clip(pre, -1.2), -1.0, 2.0, 90)
    up = signal.resample_poly(y, 4, 1, axis=0); tp = 20 * np.log10(np.abs(up).max())
    if tp > -1.0: y *= db(-1.0 - tp)
    got = meter.integrated_loudness(y)
    if abs(got - TARGET) < 0.15: break
    pre = pre * db(TARGET - got)
m = y[:at(S['END'], 6)].copy(); fade = int(3.0 * SR); m[-fade:] *= (np.linspace(1, 0, fade) ** 2)[:, None]
final = meter.integrated_loudness(m); up = signal.resample_poly(m, 4, 1, axis=0); tp = 20 * np.log10(np.abs(up).max())
m16 = m + (np.random.default_rng(7).random(m.shape) - np.random.default_rng(8).random(m.shape)) / 32768.0
write(os.path.join(D, 'Skweepy Grit.wav'), m16, SR)
subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-i', os.path.join(D, 'Skweepy Grit.wav'), '-b:a', '320k', os.path.join(D, 'Skweepy Grit.mp3')], check=True)
print('master: %.1f s, integrated %.1f LUFS, true peak %.2f dBTP' % (len(m) / SR, final, tp))
# where the low end sits
x = m.mean(axis=1)
for label, b0, b1 in (('intro', 0, 8), ('drop 1', S['DROP1'], S['BREAK']), ('break', S['BREAK'], S['BUILD2']), ('drop 2', S['DROP2'], S['OUTRO'])):
    s_ = x[at(b0):at(b1)]; X = np.abs(np.fft.rfft(s_)) ** 2; f = np.fft.rfftfreq(len(s_), 1 / SR); tot = X.sum()
    band = lambda lo, hi: 100 * X[(f >= lo) & (f < hi)].sum() / tot
    low = X[f < 250].sum()
    print('%-7s %5.1f LUFS  under 75 Hz %4.1f%%  75-200 Hz %4.1f%%  200-2k %4.1f%%  2k+ %4.1f%%   (of everything under 250 Hz, %2.0f%% is in 75-200)' % (
        label, meter.integrated_loudness(m[at(b0):at(b1)]), band(0, 75), band(75, 200), band(200, 2000), band(2000, 22050), 100 * X[(f >= 75) & (f < 200)].sum() / low))
