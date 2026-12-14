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

# ---- stems ----------------------------------------------------------------------------------------------------
def stem(name):
    x = read(os.path.join(D, 'stems', name + '.wav'))[0]
    return x[:N] if len(x) >= N else np.pad(x, ((0, N - len(x)), (0, 0)))
def crush(x, bits, ratio):
    """Bit and sample-rate reduction with no anti-aliasing: the aliasing is the sound of old consoles."""
    y = np.repeat(x[::ratio], ratio, axis=0)[:len(x)]
    q = 2 ** (bits - 1) - 1
    return np.round(y * q) / q
def console16(x):
    """A 16-bit-console flavour: 22 kHz sample-rate, 12-bit steps, a dark low-pass, a little noise floor."""
    y = crush(lp(x, 9000, 2), 12, 2)
    return y + (np.random.default_rng(5).standard_normal(y.shape)) * 0.0008
def granulate(src, dur, density, grain_ms, pitch_fn, pos_fn, spread, level_fn, seed=1):
    rng = np.random.default_rng(seed); out = np.zeros((int(dur * SR) + SR, 2)); t = 0.0
    while t < dur:
        u = t / dur; gl = max(64, int(grain_ms(u) * 0.001 * SR)); pitch = 2 ** (pitch_fn(u, rng) / 12)
        n_src = int(gl * pitch) + 2; start = int(np.clip(pos_fn(u, rng), 0, 1) * max(1, len(src) - n_src - 1))
        seg = src[start:start + n_src]
        if len(seg) < n_src: seg = np.pad(seg, (0, n_src - len(seg)))
        g = np.interp(np.linspace(0, len(seg) - 1, gl), np.arange(len(seg)), seg) * np.hanning(gl) * level_fn(u)
        p = rng.uniform(-spread, spread); l = np.cos((p + 1) * np.pi / 4) * 1.414; r = np.sin((p + 1) * np.pi / 4) * 1.414
        s = int(t * SR); out[s:s + gl, 0] += g * l; out[s:s + gl, 1] += g * r
        t += rng.exponential(1.0 / density(u)) * 0.6 + 0.4 / density(u)
    return out[:int(dur * SR)]
def put(dest, src, pos):
    e = min(len(dest), pos + len(src)); dest[pos:e] += src[:e - pos]
def beat_repeat(x, segments):
    """segments: (start_sample, end_sample, slice_samples): the first slice repeats through the segment (a glitch stutter)."""
    for a, b_, L in segments:
        sl = x[a:a + L].copy(); f = min(L // 4, int(0.003 * SR)); sl[:f] *= np.linspace(0, 1, f)[:, None]; sl[-f:] *= np.linspace(1, 0, f)[:, None]
        n_ = (b_ - a) // L + 1; x[a:b_] = np.tile(sl, (n_, 1))[:b_ - a]
    return x

SPEC = {   # name: (target LUFS while playing, EQ, pan)
    'sub':       (-19.5, lambda x: mono_below(lp(hp(x, 30), 100), 400), 0.0),
    'housebass': (-17.0, lambda x: shelf(hp(x, 95), 2500, -2), 0.0),
    'growl':     (-16.5, lambda x: shelf(hp(x, 80), 3000, 2.0), -0.55), 'growl_b': (-16.5, lambda x: shelf(hp(x, 80), 3000, 2.0), 0.55),
    'deep':      (-16.0, lambda x: lp(hp(x, 40), 7000), -0.3), 'deep_b':  (-16.0, lambda x: lp(hp(x, 40), 7000), 0.3),
    'sinewob':   (-16.5, lambda x: lp(hp(x, 45), 1500), 0.0),
    'beep':      (-27.0, lambda x: hp(x, 600), 0.0),
    'yoi':       (-16.5, lambda x: peq(peq(hp(x, 95), 900, 1.5, 0.8), 2600, 3.0, 1.0), 0.0),
    'gate':      (-18.5, lambda x: hp(x, 90), 0.0),
    'screech':   (-19.0, lambda x: shelf(hp(x, 200), 7000, -2), 0.0),
    'laser':     (-19.5, lambda x: hp(x, 180), 0.0),
    'dive':      (-21.0, lambda x: lp(x, 2000), 0.0),
    'robot':     (-17.5, lambda x: peq(hp(x, 180), 2800, 2.0, 0.9), 0.0),
    'bell':      (-24.0, lambda x: hp(x, 300), 0.0),
    'chip':      (-20.5, lambda x: hp(x, 250), 0.0),
    'chip16':    (-22.0, lambda x: hp(x, 250), 0.0),
    'harp':      (-23.0, lambda x: hp(x, 200), 0.0),
    'str0':      (-26.5, lambda x: lp(hp(x, 160), 11000), -0.8), 'str1': (-26.5, lambda x: lp(hp(x, 160), 11000), 0.0), 'str2': (-26.5, lambda x: lp(hp(x, 160), 11000), 0.8),
    'stacc':     (-23.0, lambda x: hp(x, 220), 0.0),
    'bras0':     (-24.0, lambda x: hp(x, 120), -0.4), 'bras1': (-24.0, lambda x: hp(x, 120), 0.0), 'bras2': (-24.0, lambda x: hp(x, 120), 0.4),
    'brasM':     (-18.5, lambda x: peq(hp(x, 140), 1800, 2.0, 0.8), 0.0),
    'timp':      (-20.5, lambda x: lp(hp(x, 45), 3000), 0.0),
    'choir':     (-21.0, lambda x: hp(x, 160), 0.0),
    'riser':     (-26.0, lambda x: hp(x, 150), 0.0),
    'downer':    (-25.0, lambda x: hp(x, 150), 0.0),
}
BASSY = ('sub', 'housebass', 'growl', 'growl_b', 'deep', 'deep_b', 'sinewob', 'yoi', 'gate', 'dive')
GRIT = ('housebass', 'growl', 'growl_b', 'yoi', 'gate', 'screech')
ORCH = ('str0', 'str1', 'str2', 'bras0', 'bras1', 'bras2', 'brasM', 'timp', 'harp', 'stacc')

# ---- drums (CC0 samples) ----------------------------------------------------------------------------------------
DR = os.path.join(D, '..', 'track', 'drums'); _cache = {}
def smp(name):
    if name not in _cache: _cache[name] = read(os.path.join(DR, name + '.wav'))[0]
    return _cache[name]
drum = {k: np.zeros((N, 2)) for k in ['kick', 'snare', 'hats', 'perc', 'cymbal', 'fx']}
kicks, snares = [], []
def hit(bus, name, pos, gain_db=0.0, pan_=0.0, cut=None, rev=False):
    s = smp(name)
    if rev: s = s[::-1]
    if cut: n_ = min(len(s), int(cut * SR)); s = s[:n_] * (np.cos(np.linspace(0, np.pi / 2, n_)) ** 2)[:, None]
    s = (pan(s, pan_) if pan_ else s) * db(gain_db)
    if pos < 0: s = s[-pos:]; pos = 0
    e = min(N, pos + len(s)); drum[bus][pos:e] += s[:e - pos]
def tight_kick():
    k = smp('bd_klub').copy(); z = smp('bd_zum'); t = np.arange(len(k)) / SR
    k = k * np.where(t < 0.045, 1.0, np.exp(-(t - 0.045) / 0.055))[:, None]; k = k[:int(0.26 * SR)]
    k[:len(z)] += z[:len(k)] * db(-9)
    k = peq(peq(peq(hp(k, 42, 6), 60, 2.0, 1.4), 300, -4.0, 1.2), 3500, 2.5, 1.0)
    f = int(0.006 * SR); k[-f:] *= np.linspace(1, 0, f)[:, None]
    return k / np.abs(k).max() * 0.95
_cache['tight_kick'] = tight_kick()
def kick(pos, g=0.0): hit('kick', 'tight_kick', pos, g); kicks.append(pos)
def snare(pos, g=0.0, big=True):
    hit('snare', 'sn_dub', pos, g); hit('snare', 'perc_snap', pos, g - 4)
    if big: hit('snare', 'sn_zome', pos, g - 6); snares.append(pos)
def clap(pos, g=0.0): hit('snare', 'perc_snap', pos, g - 1); hit('snare', 'sn_generic', pos, g - 7)
def crash(pos, g=0.0): hit('cymbal', 'drum_splash_hard', pos, g - 2); hit('cymbal', 'drum_cymbal_hard', pos, g - 5, 0.2)
def revcrash(pos, g=0.0): hit('fx', 'drum_cymbal_hard', pos - len(smp('drum_cymbal_hard')), g, rev=True)
def impact(pos, g=0.0): hit('fx', 'misc_cineboom', pos, g, cut=4.5)

def groove(bar, kick_on=True, hats16=True, open_hat=True, ride=True, snare_mode='back', g=0.0):
    for beat in range(4):
        if kick_on: kick(at(bar, beat), g)
        if open_hat: hit('hats', 'drum_cymbal_open', at(bar, beat + 0.5), -9 + g, 0.25, cut=0.28)
        else: hit('hats', 'drum_cymbal_closed', at(bar, beat + 0.5), -10 + g, 0.25)
        if hats16:
            for q, gg in ((0.25, -19), (0.75, -17)): hit('hats', 'hat_raw', at(bar, beat + q), gg + g, -0.3)
        if ride: hit('perc', 'ride_via', at(bar, beat), -20 + g, -0.35, cut=0.5)
    if snare_mode == 'back':                       # snare and clap on 2 and 4: the house backbeat, with the big dubstep snare
        for beat in (1, 3): snare(at(bar, beat), -1 + g); clap(at(bar, beat), -5 + g)
    elif snare_mode == 'half':                     # dubstep half-time: one huge snare on 3
        snare(at(bar, 2), 1 + g); clap(at(bar, 2), -3 + g)
    elif snare_mode == 'light':
        for beat in (1, 3): clap(at(bar, beat), -2 + g)
    for q in range(16): hit('perc', 'hat_cats', at(bar, q * 0.25), -27 + (3 if q % 4 == 2 else 0) + g, 0.45)
def tom_fill(bar):
    for i, t in enumerate(['drum_tom_hi_hard'] * 2 + ['drum_tom_mid_hard'] * 2 + ['drum_tom_lo_hard'] * 2):
        hit('perc', t, at(bar, 2.5 + 0.25 * i), -6, [-0.4, -0.2, 0, 0.1, 0.3, 0.4][i])
    for t in range(6): hit('hats', 'hat_snap', at(bar, 1.0 + t / 6.0), -16 + t, 0.2)
def snare_roll(bar0, bars, last_end=4.0):
    for bar in range(bar0, bar0 + bars):
        step = [1.0, 0.5, 0.25, 0.125][min(3, bar - bar0 + (4 - bars))]
        t = 0.0
        while t < (last_end if bar == bar0 + bars - 1 else 4.0):
            g = -17 + 12 * ((bar - bar0) * 4 + t) / (bars * 4.0); snare(at(bar, t), g, big=False); t += step
def hybrid_run(b0, b1, fill_every=4, first_half=0):
    for i, bar in enumerate(range(b0, b1)):
        groove(bar, snare_mode='half' if i < first_half else 'back')
        if fill_every and i % fill_every == fill_every - 1 and bar < b1 - 0: tom_fill(bar)
        if i % 4 == 0 and i > 0: crash(at(bar), -5)
        if kicks and (i % 4 == 3): kick(at(bar, 3.75), -3)

S_ = S
# INTRO: the growl from beat one, with a kick from the first bar, hats and a backbeat entering
for bar in range(S_['INTRO'], S_['VERSE']):
    groove(bar, kick_on=True, hats16=bar >= 2, open_hat=bar >= 2, ride=bar >= 4, snare_mode='light' if bar < 4 else ('back' if bar >= 6 else 'light'))
crash(at(S_['INTRO']), -3); impact(at(S_['INTRO']), -4); crash(at(S_['INTRO'] + 4), -6)
# VERSE
crash(at(S_['VERSE']), -3)
for i, bar in enumerate(range(S_['VERSE'], S_['BUILD1'])):
    groove(bar, snare_mode='back'); 
    if i % 4 == 3: tom_fill(bar)
    if i % 4 == 0 and i: crash(at(bar), -6)
# BUILD 1
for bar in range(S_['BUILD1'], S_['DROP1']):
    for beat in range(4):
        if bar < S_['DROP1'] - 1 or beat < 2: kick(at(bar, beat), -2)
    for e in range(8): hit('hats', 'drum_cymbal_closed', at(bar, e * 0.5 + 0.5), -14, 0.25)
snare_roll(S_['BUILD1'], 4)
revcrash(at(S_['DROP1']), -4)
# DROP 1: half-time snare for the first four bars (the dubstep feel), then the hybrid with fills
crash(at(S_['DROP1'])); impact(at(S_['DROP1']), -3); kick(at(S_['DROP1']), 2)
hybrid_run(S_['DROP1'], S_['BREAK'], fill_every=4, first_half=4)
# BIG BREAK: no kick; a heartbeat of timpani (from the synth), ride and shaker, then a snare roll
for i, bar in enumerate(range(S_['BREAK'], S_['BUILD2'])):
    for beat in range(4):
        hit('perc', 'ride_via', at(bar, beat), -22, -0.35, cut=0.6)
        if bar >= S_['BREAK'] + 4 and beat in (0, 2): kick(at(bar, beat), -6)
    for q in range(16): hit('perc', 'hat_cats', at(bar, q * 0.25), -28 + (3 if q % 4 == 2 else 0), 0.45)
    if bar >= S_['BREAK'] + 6:
        for beat in (1, 3): clap(at(bar, beat), -4)
crash(at(S_['BREAK']), -6); impact(at(S_['BREAK']), -9)
# BUILD 2 and the stop
gap_pos = at(GAP[0], GAP[1]); drop2 = at(S_['DROP2'])
for bar in range(S_['BUILD2'], S_['DROP2']):
    for beat in range(4): kick(at(bar, beat), -2)
    for e in range(8): hit('hats', 'drum_cymbal_closed', at(bar, e * 0.5 + 0.5), -13, 0.25)
snare_roll(S_['BUILD2'], 4, last_end=3.0)
revcrash(gap_pos, -3)                                             # the reverse cymbal rides through the silence into the drop
hit('fx', 'perc_swoosh', gap_pos - 2000, -4)
# DROP 2: the biggest
crash(drop2, 2); impact(drop2, 0); kick(drop2, 3); hit('fx', 'bd_boom', drop2, -3)
hybrid_run(S_['DROP2'], S_['OUTRO'], fill_every=4, first_half=0)
# OUTRO
for bar in range(S_['OUTRO'], S_['OUTRO'] + 2): groove(bar, snare_mode='back')
crash(at(S_['OUTRO'] + 2), 2); impact(at(S_['OUTRO'] + 2), 0); kick(at(S_['OUTRO'] + 2), 3)

# ---- sidechain ----------------------------------------------------------------------------------------------------
def duck_env(trigs, depth_db, release_ms, attack_ms=3.0):
    env = np.zeros(N); n_ = int(release_ms * 0.001 * SR * 4); t = np.arange(n_) / SR; a = int(attack_ms * 0.001 * SR)
    shape = np.exp(-t / (release_ms * 0.001)); shape[:a] = np.linspace(0, 1, a)
    for p_ in trigs: e = min(N, p_ + n_); env[p_:e] = np.maximum(env[p_:e], shape[:e - p_])
    return db(-depth_db * env)
pump_music = duck_env(kicks, 5.0, 150); pump_bass = duck_env(kicks + snares, 4.0, 110)

# ---- granular layers (made from the growl and choir recordings in the mix, since the synth has no granular engine yet) -----
choir_src = read(os.path.join(DR, 'ambi_choir.wav'))[0].mean(axis=1)
growl_src = read(os.path.join(D, 'growls', 'G_rise_F.wav'))[0][:, 0]
wub_src = read(os.path.join(D, 'growls', 'G_wub_F.wav'))[0][:, 0]
granular = np.zeros((N, 2))
spbar = 4 * 60.0 / BPM
# intro cloud: choir grains, pitch scattered across octaves and a fifth, denser toward the verse
d = S_['VERSE'] * spbar
put(granular, granulate(choir_src, d, lambda u: 6 + 40 * u, lambda u: 160 - 90 * u, lambda u, r: r.choice([-24, -12, -12, 0, 7, 12]),
                        lambda u, r: r.uniform(0.1, 0.9), 0.9, lambda u: 0.25 + 0.5 * u, seed=2), at(S_['INTRO']))
# build risers: the rising growl as a cloud of shrinking grains that climb in pitch
for b0, bars in ((S_['BUILD1'], 4), (S_['BUILD2'], 3.75)):
    d = bars * spbar
    put(granular, granulate(growl_src, d, lambda u: 10 + 150 * u ** 1.5, lambda u: 130 - 105 * u, lambda u, r: 12 * u + r.choice([-12, 0, 0, 7]) * (1 - u),
                            lambda u, r: r.uniform(0, 1), 0.8, lambda u: 0.2 + 0.8 * u ** 1.3, seed=3), at(b0))
# the break: a granular chord cloud frozen out of the strings
str_mix = (stem('str0') + stem('str1') + stem('str2')).mean(axis=1)
seg = str_mix[at(S_['BREAK'] + 1):at(S_['BREAK'] + 3)]
d = (S_['BUILD2'] - S_['BREAK']) * spbar
put(granular, granulate(seg, d, lambda u: 22, lambda u: 320, lambda u, r: r.choice([0, 0, 12, 12, 19, -12]), lambda u, r: r.uniform(0, 1), 1.0,
                        lambda u: 0.55 * min(1, u * 6) * min(1, (1 - u) * 4), seed=4), at(S_['BREAK']))
# a growl stutter-cloud on the drops' downbeats (tiny grains of the wub, a digital shimmer)
for b0 in (S_['DROP1'], S_['DROP2']):
    put(granular, granulate(wub_src, 2 * spbar, lambda u: 80, lambda u: 25 + 50 * u, lambda u, r: r.choice([0, 12, 24, 7]), lambda u, r: r.uniform(0, 1), 1.0,
                            lambda u: 0.5 * (1 - u) ** 2, seed=5), at(b0))
beep_src = stem('beep').mean(axis=1) if os.path.exists(os.path.join(D, 'stems', 'beep.wav')) else np.zeros(N)
total = N / SR
put(granular, granulate(beep_src, total, lambda u: 16, lambda u: 55, lambda u, r: r.choice([0, 0, 12, -12, 7, 19]),
                        lambda u, r: u + r.uniform(-0.0018, 0.0018), 1.0, lambda u: 1.6, seed=9), 0)
granular = hp(granular, 180)

# ---- process and balance stems ---------------------------------------------------------------------------------------
music = np.zeros((N, 2)); bass = np.zeros((N, 2)); orch = np.zeros((N, 2)); report = []
for name, (target, eq, p_) in SPEC.items():
    if not os.path.exists(os.path.join(D, 'stems', name + '.wav')): continue
    x = stem(name)
    if name == 'chip': x = crush(x, 8, 4)                                  # 8-bit, 11 kHz, aliasing included
    elif name == 'chip16': x = console16(x)
    elif name == 'beep': x = crush(x, 8, 2)
    x = eq(x)
    if name in ('chip', 'chip16'): x = lp(x, 14000)
    if name in GRIT:
        up = signal.resample_poly(x, 2, 1, axis=0); sat = hp(signal.resample_poly(np.tanh(4.0 * up) / 4.0, 1, 2, axis=0)[:len(x)], 150)
        sat *= np.sqrt((x ** 2).mean() / max((sat ** 2).mean(), 1e-12)); x = x * 0.7 + sat * 0.6
    if p_: x = pan(x, p_)
    if name in ('growl', 'growl_b', 'deep', 'deep_b'): x = mono_below(x, 140)
    l = lufs(x); g = target - l if l > -69 else 0
    x = x * db(g)
    if name in BASSY: x = x * pump_bass[:, None]; bass += x
    elif name in ORCH: x = x * (pump_music ** 0.6)[:, None]; orch += x
    elif name in ('bell', 'choir', 'robot', 'chip', 'chip16', 'beep'):
        if name in ('bell', 'choir', 'robot', 'beep'): x = widen(x, 13.0, 0.6)
        x = x * pump_music[:, None]; music += x
    else: x = x * duck_env(kicks, 2.5, 110)[:, None]; music += x
    report.append('%-9s %6.1f LUFS -> %+5.1f dB' % (name, l, g))
import glob
def bus(prefixes):
    y = np.zeros((N, 2))
    for f in sorted(glob.glob(os.path.join(D, 'stems', 'v*.wav'))):
        if os.path.basename(f).startswith(prefixes): y += stem(os.path.basename(f)[:-4])
    return y
vmel = shelf(hp(bus(('vspic', 'vsus')), 180), 6000, 2.0); vchd = hp(bus(('vch',)), 180)
vchd = pan(np.stack([vchd[:, 0], np.concatenate([np.zeros(500), vchd[:-500, 1]])], axis=1), 0.0)       # a touch of width
vmel = widen(vmel, 9.0, 0.5) * db(-16.0 - lufs(vmel)); vchd = widen(vchd, 15.0, 0.8) * db(-22.5 - lufs(vchd))
violins = vmel + vchd
orch += violins * (pump_music ** 0.4)[:, None]
report.append('violins: melody and chords from %d sampler stems' % len(glob.glob(os.path.join(D, 'stems', 'v*.wav'))))
orch_verb = reverb(hp(orch, 250)) * db(-13)                                  # a hall for the orchestra
orch = orch + orch_verb

# drums: per-bus EQ and a bus compressor
drum['kick'] = drum['kick']
drum['snare'] = shelf(peq(hp(drum['snare'], 120), 220, 2.0, 1.2), 6000, 3.0)
drum['hats'] = hp(drum['hats'], 400); drum['perc'] = hp(drum['perc'], 150); drum['cymbal'] = hp(drum['cymbal'], 300)
drums = drum['kick'] * db(-1) + drum['snare'] * db(0.0) + drum['hats'] * db(-1) + drum['perc'] * db(-2) + drum['cymbal'] * db(-5)
drums = comp(drums, -14, 2.5, 8, 120)
dl = lufs(drums); drums *= db(-12.5 - dl)
pk = 20 * np.log10(np.abs(drums).max()); drums = soft_clip(drums, pk - 4.0)
verb = reverb(hp(drum['snare'] * db(2.0) + music * 0.25, 250)) * db(-13)

gran_g = db(-7.0)
def hp_sweep(t):                                       # the music rises out of the bass in each build
    for b0, bars in ((S_['BUILD1'], 4), (S_['BUILD2'], 3.75)):
        t0, t1 = b0 * spbar, (b0 + bars) * spbar
        if t0 <= t < t1: return 30 * (10.0 ** ((t - t0) / (t1 - t0)))
    return None
body = music + bass + orch + granular * gran_g
body = stft_filter(body, hp_sweep, mode='hp', reso_db=1.5)
mixbus = body + drums + verb
ride_ = np.zeros(N)
for a_, b_, gdb in [('BUILD1', 'DROP1', -1.5), ('DROP1', 'BREAK', 1.8), ('BREAK', 'BUILD2', -3.0), ('BUILD2', 'DROP2', -1.0), ('DROP2', 'OUTRO', 2.8), ('OUTRO', 'END', 1.0)]:
    ride_[at(S_[a_]):at(S_[b_])] = gdb
mixbus = mixbus * db(np.convolve(ride_, np.ones(2205) / 2205, 'same'))[:, None]
# glitch stutter into the first drop (the second drop gets total silence instead)
e1 = at(S_['DROP1'])
mixbus = beat_repeat(mixbus, [(e1 - int(2.0 * SPB), e1 - int(1.0 * SPB), int(0.5 * SPB)), (e1 - int(1.0 * SPB), e1 - int(0.5 * SPB), int(0.25 * SPB)),
                              (e1 - int(0.5 * SPB), e1, int(0.125 * SPB))])
# the stop: a hard cut one beat before the big drop, with the reverse cymbal and swoosh riding through it
gate = np.ones(N); f = int(0.012 * SR); gate[gap_pos - f:gap_pos] = np.linspace(1, 0, f); gate[gap_pos:drop2 - 1] = 0; gate[drop2 - 1:drop2 - 1 + f] = np.linspace(0, 1, f)
mixbus = mixbus * gate[:, None]
mixbus = mixbus + stft_filter(drum['fx'], lambda t: None) * db(-3)

def lp_sweep(t):                                       # the very end closes like a filter-house record
    t_out = (S_['OUTRO'] + 2) * spbar; t_end = S_['END'] * spbar
    return 18000 * ((400 / 18000) ** min(1, (t - t_out) / (t_end - t_out))) if t >= t_out else None
mixbus = stft_filter(mixbus, lp_sweep, mode='lp', reso_db=3.0)

# ---- master ----------------------------------------------------------------------------------------------------
m = hp(mixbus, 25, 2); m = mono_below(m, 140); m = shelf(m, 9000, 1.0); m = comp(m, -16, 1.8, 20, 200)
TARGET = -8.8
il = meter.integrated_loudness(m); m *= db(-11.0 - il); pre = m
for it in range(6):
    y = limiter(soft_clip(pre, -2.0), -1.2, 2.0, 90)
    up = signal.resample_poly(y, 4, 1, axis=0); tp = 20 * np.log10(np.abs(up).max())
    if tp > -1.0: y *= db(-1.0 - tp)
    got = meter.integrated_loudness(y); print('  pass %d: %.2f LUFS' % (it, got))
    if abs(got - TARGET) < 0.15: break
    pre = pre * db(TARGET - got)
m = y
fade = int(2.5 * SR); m[-fade:] *= np.linspace(1, 0, fade)[:, None] ** 2
final = meter.integrated_loudness(m); up = signal.resample_poly(m, 4, 1, axis=0); tp = 20 * np.log10(np.abs(up).max())
m16 = m + (np.random.default_rng(7).random(m.shape) - np.random.default_rng(8).random(m.shape)) / 32768.0
write(os.path.join(D, 'Skweepy Drop v5.wav'), m16, SR)
subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-i', os.path.join(D, 'Skweepy Drop v5.wav'), '-b:a', '320k', os.path.join(D, 'Skweepy Drop v5.mp3')], check=True)
print('\n'.join(report)); print('master: %.1f s, integrated %.1f LUFS, true peak %.2f dBTP' % (len(m) / SR, final, tp))
