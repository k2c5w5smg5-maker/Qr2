import json, subprocess, sys, numpy as np
exec(open('../wob/fx.py').read())
M = json.load(open('meta.json')); BPM = M['bpm']
I = lambda beat: int(round(beat * 60.0 / BPM * SR))
END = M['bars'] * 4.0; N = I(END) + int(1.5 * SR)
def st(n):
    x = read('stems/b_%s.wav' % n)[0][:N]
    return np.pad(x, ((0, N - len(x)), (0, 0)))
def active_rms(x, win=0.05):
    h = int(win * SR); m = x.mean(axis=1)[: len(x) // h * h].reshape(-1, h)
    r = np.sqrt((m ** 2).mean(axis=1)); a = r[r > 0.1 * r.max()] if r.max() > 0 else r
    return float(np.sqrt((a ** 2).mean())) if len(a) else 0.0
def to(x, target_db):                                # the stem's level while it sounds
    r = active_rms(x); return x * db(target_db) / r if r > 1e-6 else x
def sat(x, drive): return np.tanh(x * drive) / np.tanh(drive)
def norm(x): return x / (np.abs(x).max() + 1e-9)
def smp(name):
    x, r = read('../trap/drums/%s.flac' % name)
    if x.shape[1] == 1: x = np.repeat(x, 2, axis=1)
    return signal.resample_poly(x, SR, r, axis=0) if r != SR else x
def place(name, hits, cut=None, tune=1.0):
    x = smp(name); out = np.zeros((N, 2))
    if tune != 1.0: x = signal.resample(x, int(len(x) / tune), axis=0)
    if cut: x = x[:int(cut * SR)] * np.linspace(1, 0, min(len(x), int(cut * SR)))[:, None] ** 2
    for bt, gn in hits:
        i = I(bt); n = min(len(x), N - i)
        if n > 0: out[i:i + n] += x[:n] * gn
    return out
D = M['drums']
# ---- the kick ducks the bass ----------------------------------------------------------------------------------------------------
duck = np.zeros(N)
for b in M['kicks']: duck[min(N - 1, I(b))] = 1.0
env = np.minimum(signal.lfilter([1.0], [1, -np.exp(-1 / (0.07 * SR))], duck), 1.0)
env = np.maximum(env, np.convolve(duck, np.linspace(0, 1, int(0.004 * SR)), 'full')[:N])
sc = lambda x, d: x * (1 - d * env)[:, None]

# ---- drums (sampled), a little under the bass --------------------------------------------------------------------------------------
kick = hp(place('bd_tek', D['kick']), 60, 4) + 0.5 * hp(place('bd_haus', D['kick'], cut=0.18), 90, 2)
kick = to(mono_below(kick + 0.3 * hp(sat(norm(kick), 5), 150), 200), -15.5)
snare = hp(place('drum_snare_hard', D['snare']), 170) + 0.7 * hp(place('elec_snare', D['snare']), 200) + 0.5 * hp(place('sn_dolf', D['snare']), 250)
snare = to(sat(norm(snare), 2.4), -16.5) + to(hp(place('perc_snap', D['clap']), 400), -21.5)
ghost = pan(to(hp(place('elec_hi_snare', D['ghost'], cut=0.1), 500), -27.0), 0.25)
roll = to(hp(place('elec_snare', D['roll'], cut=0.14), 250), -21.0) + to(hp(place('elec_hi_snare', D['roll'], cut=0.1), 600), -25.0)
hats = pan(to(hp(place('drum_cymbal_closed', D['hat'], cut=0.12), 6500), -27.5), 0.22) + pan(to(hp(place('drum_cymbal_open', D['ohat'], cut=0.35), 4500), -26.5), -0.25)
tick = pan(to(hp(place('elec_tick', D['tick']), 2500), -30.0), -0.35)
crash = to(hp(place('drum_splash_hard', D['crash']), 1500), -22.0)
boom = to(lp(hp(place('bd_808', D['boom'], tune=1.0), 70, 4), 220, 2), -13.5)
drums = comp(kick + snare + ghost + roll + hats + tick, -15, 2.5, 6, 90); drums = sat(drums, 1.3) + crash + boom
snare_send = snare + 0.6 * roll

# ---- the bass: a clean sub in the middle, the mid voices over it ---------------------------------------------------------------------
LV = {'yoi': -15.0, 'gun': -15.0, 'chew': -15.5, 'screech': -18.0, 'wub': -15.0, 'reese': -15.5, 'vowel': -15.5, 'fold': -15.0, 'stut': -15.5,
      'stack': -14.5, 'donk': -15.5, 'zap': -17.5, 'laser': -17.0}
PAN = {'donk': 0.2, 'zap': -0.25, 'screech': 0.0, 'vowel': 0.1, 'stut': -0.1}
mids = np.zeros((N, 2)); voices = {}
for v, lv in LV.items():
    x = hp(st(v), 150 if v not in ('donk', 'zap', 'laser') else 110, 4)
    x = to(x, lv)
    if v == 'reese':                                      # in the build it fades in from far away
        ramp = np.ones(N); a, b = I(0), I(12); ramp[a:b] = np.linspace(0.05, 0.5, b - a) ** 1.5; x = x * ramp[:, None]
    if v in PAN: x = pan(x, PAN[v])
    voices[v] = x; mids += x
low = to(mono_below(lp(hp(st('sub'), 62, 4), 260, 4), 400), -13.5)
for v, lv in (('dive', -13.0), ('slide', -12.5)):
    x = to(mono_below(hp(st(v), 62, 4), 300), lv); voices[v] = x; low = low + lp(x, 300, 2); mids = mids + hp(x, 300, 2)
voices['sub'] = low
mids = sat(mids, 1.7); mids = shelf(mids, 2800, 3.5); mids = peq(mids, 420, -2.0, 1.2)
mids = widen(comp(mids, -17, 2.5, 8, 120), 9.0, 0.45, 350)
bass = sc(low, 0.65) + sc(mids, 0.3)

# ---- the edits: stutter, reverse, crush, tape stop - and the stops (silence) -----------------------------------------------------------
dry = drums + bass
def fade(seg, ms=2.0):
    k = min(len(seg) // 2, int(ms * 0.001 * SR)); w = np.ones(len(seg)); w[:k] = np.linspace(0, 1, k); w[-k:] = np.linspace(1, 0, k)
    return seg * w[:, None]
for g in M['glitch']:
    kind, at = g[0], g[1]; bar0 = np.floor(at / 4.0) * 4.0
    if kind == 'stutter':
        sl, count, src = g[2], int(g[3]), bar0 + g[4]
        piece = fade(dry[I(src):I(src) + (I(src + sl) - I(src))].copy())
        for k in range(count):
            a = I(at + k * sl); dry[a:a + len(piece)] = piece * (1.0 - 0.04 * k)
    elif kind == 'reverse':
        a, b = I(at), I(at + g[2]); dry[a:b] = fade(dry[a:b][::-1].copy(), 4.0)
    elif kind == 'crush':
        a, b = I(at), I(at + g[2]); seg = dry[a:b]; y = np.repeat(seg[::7], 7, axis=0)[:len(seg)]; dry[a:b] = fade(np.round(y * 24) / 24 * 0.9)
    elif kind == 'tapestop':
        a, b = I(at), I(at + g[2]); n = b - a; u = np.arange(n) / n; pos = n * (u - 0.5 * u * u)
        seg = dry[a:b + 4].copy(); i0 = np.floor(pos).astype(int); fr = (pos - i0)[:, None]
        dry[a:b] = (seg[i0] * (1 - fr) + seg[i0 + 1] * fr) * (1.0 - u ** 3)[:, None]
gate = np.ones(N)
for a, b in M['stops']:
    i, j = I(a), I(b); k = int(0.003 * SR); gate[i:j] = 0.0; gate[i - k:i] = np.linspace(1, 0, k); gate[j:j + k] = np.linspace(0, 1, k)
dry = dry * gate[:, None]

# ---- the build's riser, and the room ---------------------------------------------------------------------------------------------------
rng = np.random.default_rng(7); a, b = I(4), I(15)
noise = np.zeros((N, 2)); noise[a:b] = rng.standard_normal((b - a, 2))
t0 = a / SR; T = (b - a) / SR
noise = stft_filter(noise, lambda t: 400.0 * (30.0 ** np.clip((t - t0) / T, 0, 1)), 'hp')
ramp = np.zeros(N); ramp[a:b] = np.linspace(0, 1, b - a) ** 2.2
riser = to(noise * ramp[:, None], -24.0)
wet = reverb(snare_send * gate[:, None] + 0.25 * (voices['donk'] + voices['zap']) + 0.5 * crash) * db(-13.0)
wet = wet * (0.06 + 0.94 * np.convolve(gate, np.ones(int(0.012 * SR)) / int(0.012 * SR), 'same'))[:, None]
mix = hp(dry + riser + hp(wet, 250), 48, 2)
tail = np.ones(N); a = I(END - 4.0); tail[a:] = np.concatenate([np.linspace(1, 0, I(END + 0.5) - a) ** 1.5, np.zeros(N - I(END + 0.5))])
mix = mix * tail[:, None]

# ---- master --------------------------------------------------------------------------------------------------------------------------------
mix = comp(mix, -12, 1.8, 20, 150)
target = float(sys.argv[1]) if len(sys.argv) > 1 else -8.5
def tpk(z): return 20 * np.log10(np.abs(signal.resample_poly(z, 4, 1, axis=0)).max() + 1e-12)
def finish(z):                                        # limit, then trim so the true peak sits at -1 dBTP
    z = limiter(soft_clip(z, -2.0), -1.8); return z * db(min(0.0, -1.0 - tpk(z)))
for _ in range(6):
    y = finish(mix); l = lufs(y)
    if abs(l - target) < 0.1: break
    mix = mix * db(target - l)
y = finish(mix)
write('Bittern Drop.wav', y, SR)
subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-i', 'Bittern Drop.wav', '-b:a', '320k', 'Bittern Drop.mp3'], check=True)
np.save('voices.npy', {k: active_rms(v) for k, v in voices.items()}, allow_pickle=True)

# ---- the numbers -------------------------------------------------------------------------------------------------------------------------
m = y.mean(axis=1)
def shares(seg):
    X = np.abs(np.fft.rfft(seg * np.hanning(len(seg)))) ** 2; f = np.fft.rfftfreq(len(seg), 1 / SR); t = X.sum() + 1e-12
    return [100 * X[(f >= a) & (f < b)].sum() / t for a, b in ((0, 75), (75, 200), (200, 2000), (2000, 30000))]
tp = 20 * np.log10(np.abs(signal.resample_poly(y, 4, 1, axis=0)).max())
print('length %.1f s   %.1f LUFS   true peak %.2f dBTP   clipped samples %d' % (len(y) / SR, lufs(y), tp, int((np.abs(y) > 0.999).sum())))
for name, a, b in (('build', 0, 16), ('drop A1', 16, 48), ('drop A2 (lock)', 48, 80), ('drop B (roll)', 80, 112), ('whole', 0, 120)):
    s = shares(m[I(a):I(b)])
    print('%-16s rms %5.1f dB   below 75 Hz %4.1f%%   75-200 Hz %4.1f%%   200 Hz-2 kHz %4.1f%%   above 2 kHz %4.1f%%' % (name, 20 * np.log10(np.sqrt((m[I(a):I(b)] ** 2).mean()) + 1e-9), *s))
lowband = lp(hp(y, 20, 2), 200, 4).mean(axis=1); X = np.abs(np.fft.rfft(lowband[I(16):I(112)])) ** 2; f = np.fft.rfftfreq(I(112) - I(16), 1 / SR)
print('of everything under 200 Hz in the drop, %.0f%% sits between 75 and 200 Hz' % (100 * X[(f >= 75) & (f < 200)].sum() / X[f < 200].sum()))
ref = np.sqrt((m[I(16):I(112)] ** 2).mean())
for g in M['glitch']:
    if g[0] == 'stutter':
        n = I(g[1] + g[2]) - I(g[1]); a = I(g[1]); c = [float(np.corrcoef(m[a:a + n], m[a + k * n:a + (k + 1) * n])[0, 1]) for k in range(1, int(g[3]))]
        print('stutter at bar %d beat %.2f: %d slices of %.3f beat, slice-to-slice match %.2f' % (g[1] // 4 + 1, g[1] % 4 + 1, g[3], g[2], min(c)))
    if g[0] == 'tapestop':
        a, b = I(g[1]), I(g[1] + g[2]); h = (b - a) // 3
        def cen(seg):
            X = np.abs(np.fft.rfft(seg * np.hanning(len(seg)))); f = np.fft.rfftfreq(len(seg), 1 / SR); return float((X * f).sum() / (X.sum() + 1e-12))
        print('tape stop at bar %d beat %.2f: brightness centre %.0f -> %.0f -> %.0f Hz' % (g[1] // 4 + 1, g[1] % 4 + 1, cen(m[a:a + h]), cen(m[a + h:a + 2 * h]), cen(m[a + 2 * h:b])))
print('stops (level against the drop):', '  '.join('bar %d beat %.2f: %.0f dB' % (a // 4 + 1, a % 4 + 1, 20 * np.log10(np.sqrt((m[I(a) + 300:I(b) - 300] ** 2).mean()) / ref + 1e-9)) for a, b in M['stops']))
for name, x in (('drums', drums), ('bass (sub + mids)', bass), ('sub', sc(low, 0.65)), ('mid voices', sc(mids, 0.3))): print('%s %.1f LUFS' % (name, lufs(x[I(16):I(112)])), end='   ')
print()
per = {}
for v, b, ln, note in M['notes']: per.setdefault(int(b // 4), set()).add(v)
print('voices per bar:', ' '.join('%d' % len(per.get(k, ())) for k in range(M['bars'])))
