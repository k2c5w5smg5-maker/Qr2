import json
M = json.load(open('meta.json')); SPB = SR * 60 / M['bpm']
def S(n): return read('stems/%s.wav' % n)[0]
N = len(S('kick'))
def level(x, t): l = lufs(x); return x * db(t - l) if l > -69 else x
# sidechain: every kick ducks the music, then lets it back up over ~180 ms
duck = np.zeros(N)
for b in M['kicks']: duck[int(b * SPB)] = 1.0
env = signal.lfilter([1.0], [1, -np.exp(-1 / (0.09 * SR))], duck); env = np.minimum(env, 1.0)
att = int(0.004 * SR); env = np.maximum(env, np.convolve(duck, np.linspace(0, 1, att), 'full')[:N])
def sc(x, depth): return x * (1 - depth * env)[:, None]

kick = level(mono_below(hp(S('kick'), 30), 200), -12.5)
kick = kick + level(hp(S('kick'), 1500), -30.0)                    # a little extra click on top
clap = level(hp(S('clap'), 200), -19.0); clap = clap + reverb(clap) * db(-12)
hat = pan(level(hp(S('hat'), 3000), -23.0), 0.25)
crash = level(hp(S('crash'), 2000), -26.0)
riser = widen(level(S('riser'), -21.0), 9.0, 0.4)
sub = sc(level(mono_below(lp(S('sub'), 250), 250), -15.5), 0.9)
growl = sc(level(mono_below(hp(S('growl'), 30), 150), -13.5), 0.55)
stabs = sc(widen(level(shelf(hp(S('stabs'), 180), 6000, 3.0), -15.5), 12.0, 0.4), 0.6)
pump = sc(widen(level(hp(S('pump'), 150), -17.0), 12.0, 0.4), 0.3)
pad = widen(level(hp(S('pad'), 120), -16.0), 14.0, 0.5)
pluck = widen(level(hp(S('pluck'), 200), -17.5), 8.0, 0.3)
lead = sc(level(peq(hp(S('lead'), 200), 2500, 2.0, 0.8), -15.0), 0.25)
leadhi = sc(widen(level(shelf(hp(S('leadhi'), 400), 6000, 3.0), -19.5), 10.0, 0.5), 0.35)
music = sub + growl + stabs + pump + pad + pluck + lead + leadhi + riser
drums = comp(kick + clap + hat + crash, -14, 2.0, 8, 100)
m = drums + music
pre = m * db(-12.0 - meter.integrated_loudness(m))
for it in range(6):
    y = limiter(soft_clip(pre, -1.5), -1.2, 2.0, 100)
    up = signal.resample_poly(y, 4, 1, axis=0); tp = 20 * np.log10(np.abs(up).max())
    if tp > -1.0: y *= db(-1.0 - tp)
    got = meter.integrated_loudness(y)
    if abs(got - (-8.5)) < 0.15: break
    pre = pre * db(-8.5 - got)
m = y[:int((M['bars'] * 4 + 2) * SPB)]; fade = int(4 * SR); m[-fade:] *= np.linspace(1, 0, fade)[:, None] ** 2
up = signal.resample_poly(m, 4, 1, axis=0)
print('%.1f s, %.1f LUFS, true peak %.2f dBTP' % (len(m) / SR, meter.integrated_loudness(m), 20 * np.log10(np.abs(up).max())))
write('Skweepy Wavetable EDM.wav', m, SR)
subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-i', 'Skweepy Wavetable EDM.wav', '-b:a', '320k', 'Skweepy Wavetable EDM.mp3'], check=True)
