import json
M = json.load(open('meta.json'))
SW, B1, B2 = M['switch'], M['bpm1'], M['bpm2']
def T(beat):                                           # seconds at a beat, across the tempo change
    return beat * 60.0 / B1 if beat <= SW else SW * 60.0 / B1 + (beat - SW) * 60.0 / B2
def I(beat): return int(T(beat) * SR)
OFF = M['off']; END = M['total']
_cache = {}
def S(n):
    if n not in _cache: _cache[n] = read('stems/%s.wav' % n)[0] if n in M['parts'] else None
    return _cache[n]
N = len(S('kick'))
Z = lambda: np.zeros((N, 2))
def st(*names):
    out = Z()
    for n in names:
        x = S(n)
        if x is not None: out = out + x[:N]
    return out
def level(x, t): l = lufs(x); return x * db(t - l) if l > -69 else x
def seg_level(x, t, b0, b1):                           # level a stem by its loudness inside one stretch of the song
    l = lufs(x[I(b0):I(b1)]); return x * db(t - l) if l > -69 else x
def dist(x, k): return np.tanh(x * k) / np.tanh(k)
def crush(x, bits=8, hold=2):
    y = x[::hold].repeat(hold, axis=0)[:len(x)]; q = 2 ** (bits - 1); return np.round(y * q) / q
def comb(x, hz, fb=0.6, sign=-1.0):                    # a short feedback comb: the ringing, metallic colour
    d = max(2, int(round(SR / hz))); a = np.zeros(d + 1); a[0] = 1.0; a[d] = -sign * fb
    return signal.lfilter([1.0], a, x, axis=0) * (1.0 - 0.5 * fb)
def punch(x, amount=1.5):
    a = np.abs(x).max(axis=1); fast = signal.lfilter([0.02], [1, -0.98], a); slow = signal.lfilter([0.002], [1, -0.998], a)
    return x * (1.0 + amount * np.clip((fast - slow) / (slow + 1e-3), 0.0, 1.5))[:, None]
def ott(x, amount=1.0):                                # three bands, each squeezed hard, then summed: dense, forward, "in your face"
    lo = lp(x, 180); hi = hp(x, 2500); mid = x - lo - hi
    out = 0
    for band, th in ((lo, -24), (mid, -26), (hi, -30)):
        c = comp(band, th, 4.0, 3, 60); out = out + c * db(-th * 0.35 * amount)
    return out
def gate_region(x, b0, b1, fade=0.01):                 # keep only the stretch b0..b1 (beats)
    g = np.zeros(N); i0, i1 = I(b0), min(N, I(b1)); g[i0:i1] = 1.0; k = int(fade * SR)
    if k > 1: g = np.convolve(g, np.ones(k) / k, 'same')
    return x * g[:, None]
def xfade_at(a, b, beat, ms=30):                       # a before the beat, b after it
    k = int(ms * SR / 1000); i = I(beat); g = np.zeros(N); g[i:] = 1.0
    if k > 1: g = np.convolve(g, np.ones(k) / k, 'same')
    return a * (1 - g)[:, None] + b * g[:, None]

# ---- sidechain: every kick ducks the music ------------------------------------------------------------------------------------
duck = np.zeros(N)
for b in M['kicks']:
    i = I(b)
    if i < N: duck[i] = 1.0
env = np.minimum(signal.lfilter([1.0], [1, -np.exp(-1 / (0.085 * SR))], duck), 1.0)
att = int(0.004 * SR); env = np.maximum(env, np.convolve(duck, np.linspace(0, 1, att), 'full')[:N])
def sc(x, depth): return x * (1 - depth * env)[:, None]
def follow(x, ms=40):                                  # a smooth loudness envelope, 0..1
    a = np.abs(x).max(axis=1); e = signal.lfilter([1 - np.exp(-1 / (ms * SR / 1000))], [1, -np.exp(-1 / (ms * SR / 1000))], a)
    return e / (e.max() + 1e-9)

D0, D1, A30, A31 = OFF['D'], OFF['A3'], OFF['A3'], END
# ---- drums ---------------------------------------------------------------------------------------------------------------------
kick = level(mono_below(hp(st('kick'), 55), 200), -11.0)
kick = kick + level(hp(st('kick'), 1800), -27.0)
kick = xfade_at(kick, dist(kick * 1.6, 1.6) * 0.8, D0)                                   # the 140 kick is driven harder
sn = punch(hp(st('snare'), 120), 1.2) + level(hp(st('clap'), 300), -24.0) * (lufs(st('clap')) > -69)
snare = level(sn, -13.5); snare = dist(snare * 1.5, 1.4) * 0.85
snare = snare + reverb(hp(snare, 400)) * db(-15)
snare = xfade_at(snare, snare + comb(hp(snare, 500), 1400, 0.5) * db(-7), D0)             # a metallic ring on the 140 snare
hats = pan(level(lp(hp(st('hat'), 4000), 13000), -27.0), 0.25) + pan(level(lp(hp(st('ohat'), 3500), 12000), -27.5), -0.2)
mh = pan(lp(hp(st('mhat'), 4500), 13500), 0.3) + pan(lp(hp(st('mohat'), 4000), 13000), -0.25)
hats = hats + level(mh, -23.5)
crash = level(lp(hp(st('crash'), 2500), 12000), -24.0)
tom = level(hp(st('tom'), 70), -19.0)
impact = level(hp(st('impact'), 60), -15.0); impact = impact + reverb(impact) * db(-10)
riser = widen(level(st('riser'), -20.5), 9.0, 0.4)
drums = comp(kick + snare + hats + crash + tom, -13, 2.2, 8, 110) + impact

# ---- bass: the sub carries 78-196 Hz; the growls are cut below it and driven ----------------------------------------------------
sub = st('sub'); sub = mono_below(lp(hp(sub, 62), 230), 400)
sub = sc(seg_level(dist(sub * 2.0, 1.5), -16.5, OFF['B1'], OFF['C1']), 0.8)
def section_gain(x, gains):                            # a gain in dB per section, with short crossfades
    g = np.ones(N)
    for k, d in gains.items():
        keys = list(OFF); j = keys.index(k); e = OFF[keys[j + 1]] if j + 1 < len(keys) else END
        g[I(OFF[k]): I(e)] = db(d)
    g = np.convolve(g, np.ones(2205) / 2205, 'same'); return x * g[:, None]
sub = section_gain(sub, {'A1': -9, 'A2': -5, 'C1': -7, 'D': -1.5, 'A3': -5})          # under the quiet sections the sub only supports
g1 = hp(st('yoi', 'robot', 'growl', 'tear', 'dropg', 'gun', 'grind'), 110)
lead_env = follow(st('screech'))
dry1 = ott(dist(g1 * 3.0, 2.2), 1.0)
b1bus = dry1 * (1 - 0.35 * lead_env)[:, None]                                             # the growls step back when the screech answers
grit = crush(dist(g1 * 6.0, 3.5), 9, 2)                                                   # 140: far more drive, bit-crush, and a comb that rings
metal = comb(grit, 1150, 0.62) * 0.55 + comb(grit, 1730, 0.5, 1.0) * 0.35 + grit * 0.6
dbus = shelf(ott(lp(metal, 11000), 1.25), 2500, 4.0)
growls = xfade_at(seg_level(b1bus, -11.5, OFF['B1'], OFF['C1']), seg_level(dbus, -9.5, D0, D1), D0)
growls = sc(mono_below(growls, 220), 0.55)

# ---- the melody instruments --------------------------------------------------------------------------------------------------------
bell = widen(level(hp(st('bell'), 250), -17.0), 9.0, 0.35)
marimba = pan(level(hp(st('marimba'), 200), -21.0), -0.3)
pluck = widen(level(hp(st('pluck'), 220), -18.0), 8.0, 0.3)
pad = widen(level(hp(st('pad'), 180), -19.5), 14.0, 0.5)
strings = widen(level(hp(st('strings'), 160), -19.0), 12.0, 0.45)
screech = level(peq(lp(hp(st('screech'), 500), 9000), 3200, 2.0, 0.9), -14.0); screech = dist(screech * 1.4, 1.3) * 0.9
hoover = widen(level(hp(st('hoover'), 250), -20.0), 9.0, 0.4)
drone = widen(level(hp(st('drone'), 150), -22.0), 12.0, 0.4)
vocal = level(hp(st('vocal'), 220), -15.5)
pulse = pan(level(hp(st('pulse'), 220), -20.5), 0.25)
choir = widen(level(hp(st('choir'), 180), -18.5), 14.0, 0.5)
iron = st('iron'); iron = dist(hp(iron, 250) * 3.0, 2.0); iron = iron * 0.7 + comb(iron, 2100, 0.45) * 0.4        # gritty and ringing
iron = sc(level(shelf(peq(lp(iron, 11500), 2800, 2.5, 0.9), 4500, 3.0), -11.0), 0.25)
saw = sc(widen(level(shelf(hp(st('saw'), 400), 6000, 2.5), -18.5), 10.0, 0.5), 0.35)
sync = sc(pan(level(hp(st('sync'), 300), -19.0), 0.2), 0.3)
ms = st('mstab'); ms = dist(hp(ms, 200) * 2.5, 2.0); ms = ms * 0.7 + comb(ms, 1320, 0.5) * 0.35
mstab = sc(widen(level(shelf(lp(ms, 10500), 3000, 3.0), -14.5), 12.0, 0.45), 0.6)
scr2 = level(lp(hp(st('scr2'), 600), 9500), -17.5); scr2 = widen(dist(scr2 * 1.5, 1.4), 8.0, 0.3)
quiet = bell + marimba + pluck + pad + strings + vocal + pulse + choir + drone + hoover
quiet = quiet + reverb(hp(bell + marimba + vocal + pulse, 400)) * db(-13)
loud = screech + iron + saw + sync + mstab + scr2
loud = loud + reverb(hp(screech + iron + scr2, 500)) * db(-17)
music = sc(quiet, 0.35) + loud + growls + sub + riser

# ---- a little stutter as the 140 drop lands: the first slice of the music repeats, the kick underneath does not -------------------
def stutter(x, beat, plan):                            # plan: (slice length in beats, repeats) one after another, all taken from the first slice
    y = x.copy(); pos = I(beat); src0 = pos
    for (lb, reps) in plan:
        n = I(beat + lb) - I(beat); sl = x[src0: src0 + n].copy(); k = min(64, n // 4)
        sl[:k] *= np.linspace(0, 1, k)[:, None]; sl[-k:] *= np.linspace(1, 0, k)[:, None]
        for r in range(reps):
            y[pos: pos + n] = sl[: max(0, min(n, N - pos))]; pos += n
    return y
music = stutter(music, D0, [(0.25, 2), (0.125, 4)])                 # one beat: two sixteenths, then four thirty-seconds
music = stutter(music, D0 + 32, [(0.25, 2)])                        # half a beat at the repeat
music = stutter(music, D0 + 60, [(0.5, 1), (0.25, 2), (0.125, 4)])  # into the last bar

m = hp(drums + music, 62)
m[I(END) + int(1.0 * SR):] = 0
pre = m * db(-12.0 - meter.integrated_loudness(m))
for it in range(6):
    y = limiter(soft_clip(pre, -1.5), -1.2, 2.0, 100)
    up = signal.resample_poly(y, 4, 1, axis=0); tp = 20 * np.log10(np.abs(up).max())
    if tp > -1.0: y *= db(-1.0 - tp)
    got = meter.integrated_loudness(y)
    if abs(got - (-8.5)) < 0.15: break
    pre = pre * db(-8.5 - got)
m = y[: I(END) + int(3.5 * SR)]; fade = int(3.0 * SR); m[-fade:] *= np.linspace(1, 0, fade)[:, None] ** 2
up = signal.resample_poly(m, 4, 1, axis=0)
print('%.1f s, %.1f LUFS, true peak %.2f dBTP' % (len(m) / SR, meter.integrated_loudness(m), 20 * np.log10(np.abs(up).max())))
write('Kiwibird Dubstep.wav', m, SR)
subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-i', 'Kiwibird Dubstep.wav', '-b:a', '320k', 'Kiwibird Dubstep.mp3'], check=True)
# stems of the buses, for checking
for nm, x in (('bus_drums', drums), ('bus_growls', growls), ('bus_sub', sub), ('bus_loud', loud), ('bus_quiet', quiet)):
    write('stems/%s.wav' % nm, np.clip(x[: len(m)] * 0.5, -1, 1), SR)
