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
