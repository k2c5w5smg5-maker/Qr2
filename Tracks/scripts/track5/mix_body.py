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
for i, bar in enumerate(range(S_['INTRO'], S_['A'])):
    bar_groove(bar, kick_on=i >= 2, clap_on=i >= 4, open_on=i >= 4, hats=True, shaker=i >= 2, g=-1.0)
fill(S_['A'] - 1); revcrash(at(S_['A']), -8); crash(at(S_['A']), -2)
for i, bar in enumerate(range(S_['A'], S_['B'])): bar_groove(bar, rim=i >= 4)
fill(S_['B'] - 1); crash(at(S_['B']), -3)
for i, bar in enumerate(range(S_['B'], S_['BREAK'])): bar_groove(bar, rim=True, ride=i >= 4)
crash(at(S_['BREAK']), -6)
for i, bar in enumerate(range(S_['BREAK'], S_['C'])):
    bar_groove(bar, kick_on=False, clap_on=i >= 2, open_on=False, hats=True, shaker=True, g=-4.0)
for i, t_ in enumerate(['drum_tom_hi_hard', 'drum_tom_hi_hard', 'drum_tom_mid_hard', 'drum_tom_mid_hard', 'drum_tom_lo_hard', 'drum_tom_lo_hard']):
    hit('perc', t_, at(S_['C'] - 1, 2.5 + 0.25 * i), -9, [-0.4, -0.2, 0, 0.1, 0.3, 0.4][i])
revcrash(at(S_['C']), -5); crash(at(S_['C']), 0)
for i, bar in enumerate(range(S_['C'], S_['OUTRO'])): bar_groove(bar, rim=True, ride=True)
crash(at(S_['OUTRO']), -4)
for i, bar in enumerate(range(S_['OUTRO'], S_['OUTRO'] + 3)): bar_groove(bar, kick_on=i < 2, clap_on=i < 2, open_on=i < 2, shaker=True, g=-1.0 - 2 * i)
crash(at(S_['OUTRO'] + 3), -5)

def duck(trigs, depth_db, release_ms):
    env = np.zeros(N); n_ = int(release_ms * 0.001 * SR * 4); t = np.arange(n_) / SR; shape = np.exp(-t / (release_ms * 0.001)); shape[:130] = np.linspace(0, 1, 130)
    for p_ in trigs: e = min(N, p_ + n_); env[p_:e] = np.maximum(env[p_:e], shape[:e - p_])
    return db(-depth_db * env)
pump = duck(kicks, 5.5, 140); pump_b = duck(kicks, 4.5, 100)

def level(x, target): l = lufs(x); return x * db(target - l) if l > -69 else x
music = np.zeros((N, 2)); rep_ = []
bass = level(mono_below(lp(hp(stem('bass'), 35), 3500), 300), -15.0) * pump_b[:, None]
for k, p_ in enumerate((-0.6, -0.2, 0.2, 0.6)): music += pan(level(hp(stem('keys%d' % k), 180), -23.5), p_) * pump[:, None]
for k, p_ in enumerate((-0.7, 0.0, 0.7)): music += pan(level(lp(hp(stem('str%d' % k), 200), 10000), -25.5), p_) * (pump ** 0.8)[:, None]
music += widen(level(hp(stem('bell'), 400), -24.5), 13.0, 0.7) * (pump ** 0.5)[:, None]
uke = np.zeros((N, 2))
for k, p_ in enumerate((-0.5, -0.15, 0.2, 0.55)): uke += pan(hp(stem('uke%d' % k), 300), p_)
music += widen(level(shelf(uke, 5000, 2.0), -19.5), 9.0, 0.4) * (pump ** 0.4)[:, None]
lead = pan(widen(level(peq(hp(stem('lead'), 200), 3000, 2.0, 0.9), -16.5), 9.0, 0.3), -0.25)
vln = pan(widen(level(peq(hp(stem('vln'), 180), 2500, 1.5, 0.9), -17.0), 9.0, 0.3), 0.25)
lead = lead + vln            # the two melody parts, a little apart
fl = bus('fl'); fs = bus('fs')
fl = widen(level(shelf(hp(fl, 300), 7000, 1.5), -21.5), 11.0, 0.5); fs = widen(level(hp(fs, 300), -19.0), 11.0, 0.5)
music += lead + fl + fs + level(hp(stem('gtrh'), 300), -24.0) + level(hp(stem('air'), 200), -29.0)
drum['clap'] = shelf(hp(drum['clap'], 150), 6000, 2.0); drum['hats'] = hp(drum['hats'], 500); drum['perc'] = hp(drum['perc'], 200); drum['cymbal'] = hp(drum['cymbal'], 300)
drums = drum['kick'] * db(-1) + drum['clap'] * db(-3) + drum['hats'] * db(1.5) + drum['perc'] * db(-2) + drum['cymbal'] * db(-6)
drums = comp(drums, -15, 2.0, 10, 120); drums = level(drums, -13.5)
pk = 20 * np.log10(np.abs(drums).max()); drums = soft_clip(drums, pk - 3.0)
verb = reverb(hp(drum['clap'] * db(-3) + music * 0.15, 300)) * db(-15)
mixbus = music + bass + drums + verb + drum['fx'] * db(-6)
ride_ = np.zeros(N)
for a_, b_, gdb in [('INTRO', 'A', -1.0), ('A', 'B', 0.0), ('B', 'BREAK', 0.6), ('BREAK', 'C', -2.0), ('C', 'OUTRO', 1.4), ('OUTRO', 'TAIL', -0.5)]: ride_[at(S_[a_]):at(S_[b_])] = gdb
mixbus = mixbus * db(np.convolve(ride_, np.ones(2205) / 2205, 'same'))[:, None]
def lp_sweep(t):                                        # the intro opens like a filter-house record; the last chord closes
    t1 = 4 * spbar; t_out = (S_['OUTRO'] + 3) * spbar; t_end = S_['TAIL'] * spbar
    if t < t1: return 350 * ((18000 / 350) ** ((t / t1) ** 1.5))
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
write(os.path.join(D, 'Skweepy Dawn.wav'), m16, SR)
subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-i', os.path.join(D, 'Skweepy Dawn.wav'), '-b:a', '320k', os.path.join(D, 'Skweepy Dawn.mp3')], check=True)
print('master: %.1f s, integrated %.1f LUFS, true peak %.2f dBTP' % (len(m) / SR, final, tp))
