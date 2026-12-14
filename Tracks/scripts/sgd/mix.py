import json, subprocess, numpy as np
exec(open('fx.py').read())
M = json.load(open('meta.json')); BPM = M['bpm']
I = lambda beat: int(round(beat * 60.0 / BPM * SR))
st = lambda n: read('stems/%s.wav' % n)[0]
N = len(st('saw'))
def level(x, t): l = lufs(x); return x * db(t - l) if l > -69 else x
def sat(x, drive): return np.tanh(x * drive) / np.tanh(drive)
# the kick ducks the bass and the wobble
duck = np.zeros(N)
for b in M['kicks']:
    if I(b) < N: duck[I(b)] = 1.0
env = np.minimum(signal.lfilter([1.0], [1, -np.exp(-1 / (0.08 * SR))], duck), 1.0)
env = np.maximum(env, np.convolve(duck, np.linspace(0, 1, int(0.004 * SR)), 'full')[:N])
sc = lambda x, d: x * (1 - d * env)[:, None]
def smp(name):
    x, r = read('../trap/drums/%s.flac' % name)
    if x.shape[1] == 1: x = np.repeat(x, 2, axis=1)
    return signal.resample_poly(x, SR, r, axis=0) if r != SR else x
def place(name, hits):
    x = smp(name); out = np.zeros((N, 2))
    for bt, gn in hits:
        i = I(bt); n = min(len(x), N - i)
        if n > 0: out[i:i + n] += x[:n] * gn
    return out
D = M['drums']
# ---- drums (kept a little under the music, as asked)
kick = level(mono_below(hp(place('bd_tek', D['kick']), 80, 6), 200), -15.5)
snare = level(hp(place('drum_snare_hard', D['snare']), 180), -19.0) + level(hp(place('perc_snap', D['clap']), 300), -21.0); snare = snare + reverb(snare) * db(-12)
hats = pan(level(hp(place('drum_cymbal_closed', D['hat']), 6000), -28.5), 0.2) + pan(level(hp(place('drum_cymbal_open', D['ohat']), 4000), -28), -0.25)
perc = pan(level(hp(place('elec_tick', D['tick']), 2000), -30), -0.3) + pan(level(hp(place('elec_hi_snare', D['rim']), 400), -27), 0.3)
crash = level(hp(place('drum_splash_hard', D['crash']), 2000), -25)
drums = comp(kick + snare + hats + perc, -16, 2.0, 8, 100) + crash
# ---- the bass bus: Bittern's sub (only under 200 Hz, mono) + its growl (only over 180 Hz, driven, a little wide), glued together
sub = mono_below(lp(hp(st('sub'), 66, 6), 200, 4), 300)
grw = sat(hp(st('grw'), 180, 4), 2.2); grw = mono_below(lp(grw, 7000), 250); grw = widen(grw, 8, 0.25, 500)
b808 = mono_below(lp(hp(st('b808'), 64, 6), 900, 2), 300)
bass = level(sub, -17.5) + level(grw, -19.0) + level(b808, -16.5)
bass = comp(bass, -20, 3.0, 5, 120)
bass = sc(bass, 0.55)
# ---- the three Skweepy presets
saw = st('saw'); hook = st('sawhook')
sec_at = lambda name: [(a * 4, z * 4) for nm, a, z in M['sections'] if nm == name]
def sweep_at(t):                                             # the intro opens up; every build closes the lows off
    bt = t * BPM / 60
    if bt < 32: return 300 * (60 ** (bt / 32))
    return None
saw = stft_filter(saw, sweep_at, 'lp')
saw = widen(level(hp(saw, 200), -19.5), 12, 0.5); saw = saw + reverb(hp(saw, 400)) * db(-11)
hook = pan(level(hp(hook, 250), -19.5), -0.15); hook = hook + reverb(hook) * db(-9)
wob = sc(widen(level(hp(st('wob'), 220, 4), -20.0), 10, 0.35), 0.35)
growl = level(hp(st('growl'), 150, 4), -18.5); growl = growl + reverb(hp(growl, 500)) * db(-14)
music = saw + hook + wob + growl
# builds: everything but the drums slowly loses its lows
def build_hp(t):
    bt = t * BPM / 60
    for a, z in sec_at('build'):
        if a <= bt < z: return 40 * (25 ** ((bt - a) / (z - a)))
    return None
mix = hp(drums + bass + stft_filter(music, build_hp, 'hp', reso_db=4.0), 42)
# ---- stops and stutters, on the whole mix
for a, ln, div in M['stutters']:
    i = I(a); sl = I(a + 4.0 / div) - i; n = I(a + ln) - i
    piece = mix[i:i + sl].copy(); r = min(120, sl // 4)
    piece[:r] *= np.linspace(0, 1, r)[:, None]; piece[-r:] *= np.linspace(1, 0, r)[:, None]
    reps = np.tile(piece, (n // sl + 1, 1))[:n]
    g = np.linspace(1, .55, n)[:, None]                       # each repeat a little quieter
    mix[i:i + n] = reps * g
for a, z in M['stops']:
    i, j = I(a), I(z); r = int(.004 * SR)
    mix[i:i + r] *= np.linspace(1, 0, r)[:, None]; mix[i + r:j] = 0
pre = mix * db(-12.0 - meter.integrated_loudness(mix))
for it in range(6):
    y = limiter(soft_clip(pre, -1.5), -1.2, 2.0, 100)
    tp = 20 * np.log10(np.abs(signal.resample_poly(y, 4, 1, axis=0)).max())
    if tp > -1.0: y *= db(-1.0 - tp)
    got = meter.integrated_loudness(y)
    if abs(got + 9.0) < 0.15: break
    pre = pre * db(-9.0 - got)
end = I(M['bars'] * 4 + 4); y = y[:end]; fade = int(6 * SR); y[-fade:] *= np.linspace(1, 0, fade)[:, None] ** 2
spec = np.abs(np.fft.rfft(y.mean(axis=1))) ** 2; f = np.fft.rfftfreq(len(y), 1 / SR); low = spec[f < 200].sum()
print('%.1f s, %.1f LUFS, true peak %.2f dB | below 75 Hz %.1f%% of all energy, %.0f%% of the low end is in 75-200 Hz' % (len(y) / SR, meter.integrated_loudness(y),
      20 * np.log10(np.abs(signal.resample_poly(y, 4, 1, axis=0)).max()), 100 * spec[f < 75].sum() / spec.sum(), 100 * spec[(f >= 75) & (f < 200)].sum() / low))
for nm, a, z in M['sections']: print('%s %.1f' % (nm, meter.integrated_loudness(y[I(a * 4):I(z * 4)])), end=' | ')
print()
for a, z in M['stops']: print('stop at bar %d: %.1f dB' % (a // 4, 20 * np.log10(np.abs(y[I(a) + 300:I(z)]).max() + 1e-9)), end='; ')
print()
for nm, x in (('drums', drums), ('bass', bass), ('music', music)): print(nm, '%.1f LUFS' % lufs(x), end='  ')
bs = bass.mean(axis=1); sp2 = np.abs(np.fft.rfft(bs)) ** 2; f2 = np.fft.rfftfreq(len(bs), 1 / SR)
print('bass bus: %.0f%% of its energy in 75-200 Hz, %.1f%% below 75' % (100 * sp2[(f2 >= 75) & (f2 < 200)].sum() / sp2.sum(), 100 * sp2[f2 < 75].sum() / sp2.sum()))
write('Stutter Wobble Drop.wav', y, SR)
subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-i', 'Stutter Wobble Drop.wav', '-b:a', '320k', 'Stutter Wobble Drop.mp3'], check=True)
