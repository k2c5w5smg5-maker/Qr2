import json
M = json.load(open('meta.json')); BPM = M['bpm']
I = lambda beat: int(beat * 60.0 / BPM * SR)
st = lambda n: read('stems/%s.wav' % n)[0]
N = len(st('kick'))
def level(x, t): l = lufs(x); return x * db(t - l) if l > -69 else x
duck = np.zeros(N)
for b in M['kicks']:
    if I(b) < N: duck[I(b)] = 1.0
env = np.minimum(signal.lfilter([1.0], [1, -np.exp(-1 / (0.09 * SR))], duck), 1.0)
env = np.maximum(env, np.convolve(duck, np.linspace(0, 1, int(0.004 * SR)), 'full')[:N])
sc = lambda x, d: x * (1 - d * env)[:, None]
kick = level(mono_below(hp(st('kick'), 55), 200), -11.0)
clap = level(hp(st('clap'), 200), -16.5); clap = clap + reverb(clap) * db(-13)
hats = pan(level(hp(st('hat'), 5000), -27), 0.2) + pan(level(hp(st('ohat'), 4000), -24.5), -0.2)
fx = level(lp(hp(st('crash'), 2500), 12000), -24) + level(hp(st('impact'), 60), -17) + widen(level(st('riser'), -21), 9, 0.4)
drums = comp(kick + clap + hats, -13, 2.0, 8, 110) + fx
sub = sc(level(mono_below(lp(hp(st('sub'), 62), 400), 200), -15.5), 0.75)
bass = sc(level(mono_below(lp(hp(st('bass'), 62), 2500), 200), -17.0), 0.6)
pad = sc(widen(level(hp(st('pad'), 200), -21.0), 12, 0.5), 0.5)
saw = sc(widen(level(hp(st('saw'), 250), -18.5), 12, 0.5), 0.5)
stab = sc(widen(level(hp(st('stab'), 300), -22.0), 10, 0.4), 0.45)
pluck = sc(widen(level(hp(st('pluck'), 200), -19.0), 8, 0.35), 0.25)
vox = level(peq(hp(st('vox'), 220), 2800, 2.0, 0.8), -14.0); vox = comp(vox, -20, 3.0, 5, 80) * db(2); vox = vox + reverb(hp(vox, 400)) * db(-15)
chop = sc(widen(level(peq(hp(st('chop'), 250), 2500, 2.5, 0.9), -15.0), 9, 0.3), 0.3)
def secg(x, gains):
    g = np.ones(N)
    for k, d in gains.items(): a, e = M['sec'][k]; g[I(a * 4):I(e * 4)] = db(d)
    return x * np.convolve(g, np.ones(2205) / 2205, 'same')[:, None]
quietpre = {'pre': -4.5, 'break': -3.5}
pluck = secg(pluck, quietpre); pad = secg(pad, quietpre); fx = secg(fx, {'pre': -3})
drums = comp(kick + clap + hats, -13, 2.0, 8, 110); drums = secg(drums, {'pre': -3.5}) + fx
saw = saw * db(1.5); chop = chop * db(1.5)
m = hp(drums + sub + bass + pad + saw + stab + pluck + vox + chop, 62)
pre = m * db(-12.0 - meter.integrated_loudness(m))
for it in range(6):
    y = limiter(soft_clip(pre, -1.5), -1.2, 2.0, 100)
    tp = 20 * np.log10(np.abs(signal.resample_poly(y, 4, 1, axis=0)).max())
    if tp > -1.0: y *= db(-1.0 - tp)
    got = meter.integrated_loudness(y)
    if abs(got + 8.5) < 0.15: break
    pre = pre * db(-8.5 - got)
fade = int(3 * SR); y[-fade:] *= np.linspace(1, 0, fade)[:, None] ** 2
spec = np.abs(np.fft.rfft(y.mean(axis=1))) ** 2; f = np.fft.rfftfreq(len(y), 1 / SR); low = spec[f < 200].sum()
print('%.1f s, %.1f LUFS | below 75 Hz %.1f%% of all energy, %.0f%% of the low end is in 75-200 Hz' % (len(y) / SR, meter.integrated_loudness(y), 100 * spec[f < 75].sum() / spec.sum(), 100 * spec[(f >= 75) & (f < 200)].sum() / low))
for nm, (a, b) in M['sec'].items(): print(nm, '%.1f LUFS' % meter.integrated_loudness(y[I(a * 4):I(b * 4)]))
write('Kiwibird x Skweepy Cheep - Top 40.wav', y, SR)
subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-i', 'Kiwibird x Skweepy Cheep - Top 40.wav', '-b:a', '320k', 'Kiwibird x Skweepy Cheep - Top 40.mp3'], check=True)
