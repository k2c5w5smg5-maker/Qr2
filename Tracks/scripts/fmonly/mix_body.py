import glob
S_ = S; N = int((S_['TAIL'] * 4 + 2) * SPB)
def stem(name):
    x = read(os.path.join(D, 'stems', name + '.wav'))[0]
    return x[:N] if len(x) >= N else np.pad(x, ((0, N - len(x)), (0, 0)))
def level(x, target): l = lufs(x); return x * db(target - l) if l > -69 else x
def bus(prefix, pans, eq):
    y = np.zeros((N, 2))
    names = sorted(os.path.basename(f)[:-4] for f in glob.glob(os.path.join(D, 'stems', prefix + '*.wav')))
    for i, n in enumerate([n for n in names if n == prefix or n[len(prefix):].isdigit()]): y += pan(eq(stem(n)), pans[i % len(pans)])
    return y
# the kick is a synth part here: its note-ons (from the score) drive the pump
kicks = [int(float(l.split()[1]) * SPB) for l in open(os.path.join(D, 'scores', 'fmkick.score')) if l.startswith('note') and int(l.split()[3]) < 40]
def duck(trigs, depth_db, release_ms):
    env = np.zeros(N); n_ = int(release_ms * 0.001 * SR * 4); t = np.arange(n_) / SR; shape = np.exp(-t / (release_ms * 0.001)); shape[:130] = np.linspace(0, 1, 130)
    for p_ in trigs: e = min(N, p_ + n_); env[p_:e] = np.maximum(env[p_:e], shape[:e - p_])
    return db(-depth_db * env)
pump = duck(kicks, 5.5, 150)
kick = level(hp(stem('fmkick'), 30), -13.0)
snare = level(hp(stem('fmsnare'), 150), -18.0)
hats = level(hp(stem('fmhat'), 3000), -23.0)
drums = soft_clip(kick + snare + pan(hats, 0.25), 20 * np.log10(np.abs(kick + snare + hats).max() + 1e-9) - 2.0)
bass = level(mono_below(lp(hp(stem('bass'), 35), 3500), 300), -15.0) * pump[:, None]
keys = level(bus('keys', (-0.5, -0.15, 0.15, 0.5), lambda x: hp(x, 200)), -19.5) * pump[:, None]
strs = level(bus('str', (-0.7, 0.0, 0.7), lambda x: lp(hp(x, 200), 10000)), -21.0) * (pump ** 0.8)[:, None]
uke = widen(level(bus('uke', (-0.5, -0.15, 0.2, 0.55), lambda x: shelf(hp(x, 300), 5000, 2.0)), -19.5), 9.0, 0.4) * (pump ** 0.5)[:, None]
lead = widen(level(peq(hp(stem('lead'), 200), 3000, 2.0, 0.9), -16.0), 9.0, 0.3)
bell = widen(level(hp(stem('bell'), 400), -22.0), 13.0, 0.7)
music = bass + keys + strs + uke + lead + bell
verb = reverb(hp(snare + music * 0.15, 300)) * db(-15)
mixbus = music + drums + verb

