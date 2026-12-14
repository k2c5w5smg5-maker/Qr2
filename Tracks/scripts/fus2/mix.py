import json, subprocess, numpy as np, glob, os
exec(open('fx.py').read())
M = json.load(open('meta.json')); BPM = M['bpm']
I = lambda beat: int(round(beat * 60.0 / BPM * SR))
st = lambda n: read('stems/%s.wav' % n)[0]
N = len(st('b_sub_sub'))
def level(x, t): l = lufs(x); return x * db(t - l) if l > -69 else x
def sat(x, drive): return np.tanh(x * drive) / np.tanh(drive)
def norm(x): return x / (np.abs(x).max() + 1e-9)
def crush(x, hold=4, bits=7):                                  # sample-and-hold + coarse steps: digital grit
    y = np.repeat(x[::hold], hold, axis=0)[:len(x)]; q = 2 ** bits
    return np.round(y * q) / q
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
def place(name, hits, cut=None):
    x = smp(name); out = np.zeros((N, 2))
    if cut: x = x[:int(cut * SR)] * np.linspace(1, 0, int(cut * SR))[:, None] ** 2
    for bt, gn in hits:
        i = I(bt); n = min(len(x), N - i)
        if n > 0: out[i:i + n] += x[:n] * gn
    return out
D = M['drums']
# ---- drums: driven, still a little under the music
kick = hp(place('bd_tek', D['kick']), 80, 6); kick = level(mono_below(kick + .35 * hp(sat(norm(kick), 6), 150), 200), -15.5)
snare = level(hp(place('drum_snare_hard', D['snare']), 180) + .6 * hp(place('elec_snare', D['snare']), 200), -19.0) + level(hp(place('perc_snap', D['clap']), 300), -21.0)
snare = sat(norm(snare), 2.2) * np.abs(snare).max(); snare = snare + reverb(snare) * db(-12)
hats = pan(level(hp(place('drum_cymbal_closed', D['hat']), 6000), -28.5), 0.2) + pan(level(hp(place('drum_cymbal_open', D['ohat']), 4000), -28), -0.25)
ride = pan(level(hp(place('drum_cymbal_open', D['ride'], .28), 5000), -29), 0.3)
perc = pan(level(hp(place('elec_tick', D['tick']), 2000), -30), -0.3) + pan(level(hp(place('elec_hi_snare', D['rim'], .12), 400), -27), 0.3)
crash = level(hp(place('drum_splash_hard', D['crash']), 2000), -25)
drums = comp(kick + snare + hats + ride + perc, -16, 2.0, 8, 100); drums = sat(drums, 1.4) + crash
# ---- every stem by its role; in a layer the Kiwibird part leans left and the Skweepy part right, Bittern in the middle
bus = {}
def put(b, x): bus[b] = bus.get(b, 0) + x
side = {'k': -0.3, 's': 0.3, 'b': 0.0}
for name, role in M['roles'].items():
    x = st(name); syn = name[0]; p = side[syn]
    if role == 'sub':
        if name.endswith('808'): x = level(mono_below(lp(hp(sat(norm(x), 2.5), 64, 6), 1200, 2), 300), -16.0)
        elif name.endswith('walk'): x = level(mono_below(lp(hp(x, 64, 6), 1500, 2), 300), -17.0)
        else: x = level(mono_below(lp(hp(x, 66, 6), 200, 4), 300), -17.5)
        put('bass', x)
    elif role == 'sine':
        put('sine', mono_below(lp(hp(x, 120, 4), 900, 4), 300))
    elif role == 'mid':
        x = sat(norm(hp(x, 120)), 1.6)
        if name.endswith('seq') or 'machinegun' in name or 'digitalgrind' in name: x = crush(x, 5, 6)
        x = mono_below(lp(hp(x, 190, 4), 8000), 260); put('mid', pan(level(x, -20.5 if syn != 'b' else -20.0), p * .8))
    elif role in ('tbass', 'walk'):
        x = sat(norm(x), 2.0); x = lp(hp(x, 200, 4), 5000); put('mid', pan(level(x, -23.0), p))
    elif role == 'keys':
        x = level(hp(x, 180), -20.5 if syn == 's' else -22.5); x = pan(x, p * .7); put('keys', x + reverb(hp(x, 400)) * db(-12))
    elif role == 'stut':
        x = hp(x, 200); x = widen(level(sat(norm(x), 1.8), -20.5), 12, 0.5) if syn == 's' else pan(level(sat(norm(x), 1.8), -22.5), p)
        put('stut', x + reverb(hp(x, 400)) * db(-11))
    elif role == 'lead':
        x = lp(sat(norm(hp(x, 250)), 1.3), 6000, 2)
        x = pan(level(x, -19.0), p * .5); put('lead', x + reverb(x) * db(-10))
    elif role == 'pad':
        x = widen(level(hp(x, 250), -24.5), 13, 0.6); put('pad', x + reverb(x) * db(-8))
    elif role == 'hit':
        t = {'growl': -19.0, 'metalstab': -21.5}[name.split('_')[2]]
        x = pan(level(sat(norm(hp(x, 150, 4)), 2.5), t), p * .6); put('hit', x + reverb(hp(x, 500)) * db(-13))
    elif role == 'fx':
        t = {'rise': -19.0, 'dropimpact': -18.0, 'downlifter': -24.0, 'glitchbits': -24.0}.get(name.split('_')[2], -20.0)
        x = hp(x, 80 if 'impact' in name else 200)
        if 'glitch' in name: x = crush(x, 6, 6)
        x = level(x, t); put('fx', x + reverb(hp(x, 400)) * db(-10))
# the intro opens the stutter chords up
def sweep_at(t):
    bt = t * BPM / 60
    return 300 * (60 ** (bt / 32)) if bt < 32 else None
stut = level(stft_filter(bus['stut'], sweep_at, 'lp'), -21.5)
bass = sc(level(comp(bus['bass'], -20, 3.0, 5, 120), -16.5), 0.55)
mid = level(comp(bus['mid'], -18, 3.0, 4, 90), -16.0)
# each shaped stretch fades in over its two bars, and the higher its rung on the ladder the harder it is driven
shaped = np.zeros_like(mid)
for a, z, rung, kind in M['grit']:
    i, j = I(a), min(I(z), N); g = 1.0 + 0.9 * rung
    seg = np.tanh(mid[i:j] * g * 3) / np.tanh(g * 3) * np.abs(mid[i:j]).max()
    shaped[i:j] = seg * np.linspace(.35, 1.0, j - i)[:, None] * db(-5.0 + 0.7 * rung)
mid = sc(level(shaped, -17.5), 0.4) + sc(level(bus['sine'], -18.5), 0.4)
music = sat(level(bus['keys'], -19.0) + stut + level(bus['lead'], -22.0) + level(bus['pad'], -21.5) + level(bus['hit'], -21.5) + level(bus['fx'], -21.0), 1.15)
drums = level(drums, -18.5)
sec_at = lambda name: [(a * 4, z * 4) for nm, a, z in M['sections'] if nm == name]
def build_hp(t):
    bt = t * BPM / 60
    for a, z in sec_at('build'):
        if a <= bt < z: return 40 * (25 ** ((bt - a) / (z - a)))
    return None
mix = hp(drums + bass + mid + stft_filter(music, build_hp, 'hp', reso_db=4.0), 42)
for a, ln, div in M['stutters']:
    i = I(a); sl = I(a + 4.0 / div) - i; n = I(a + ln) - i
    piece = mix[i:i + sl].copy(); r = min(120, sl // 4)
    piece[:r] *= np.linspace(0, 1, r)[:, None]; piece[-r:] *= np.linspace(1, 0, r)[:, None]
    mix[i:i + n] = np.tile(piece, (n // sl + 1, 1))[:n] * np.linspace(1, .55, n)[:, None]
for a, z in M['reverses']:
    i, j = I(a), I(z); seg = mix[i:j][::-1].copy(); r = 200; seg[:r] *= np.linspace(0, 1, r)[:, None]; seg[-r:] *= np.linspace(1, 0, r)[:, None]; mix[i:j] = seg
for a, z in M['stops']:
    i, j = I(a), I(z); r = int(.004 * SR)
    mix[i:i + r] *= np.linspace(1, 0, r)[:, None]; mix[i + r:j] = 0
# each kind of section at its own level: the drops on top, then the trap sections, the breaks and builds under them
REL = {'drop': 0.0, 'trap': -0.7, 'break': -3.0, 'build': -3.0, 'intro': -5.0, 'outro': -5.0}
gain = np.ones(len(mix))
for nm, a, z in M['sections']:
    seg = mix[I(a * 4):I(z * 4)]; g = db(-12.0 + [v for k, v in REL.items() if nm.startswith(k)][0] - meter.integrated_loudness(seg)); gain[I(a * 4):I(z * 4)] = g
gain = np.convolve(gain, np.ones(2205) / 2205, 'same'); mix = mix * gain[:, None]
pre = mix * db(-12.0 - meter.integrated_loudness(mix))
for it in range(6):
    y = limiter(soft_clip(pre, -1.5), -1.2, 2.0, 100)
    tp = 20 * np.log10(np.abs(signal.resample_poly(y, 4, 1, axis=0)).max())
    if tp > -1.0: y *= db(-1.0 - tp)
    got = meter.integrated_loudness(y)
    if abs(got + 8.7) < 0.15: break
    pre = pre * db(-8.7 - got)
end = I(M['bars'] * 4 + 4); y = y[:end]; fade = int(6 * SR); y[-fade:] *= np.linspace(1, 0, fade)[:, None] ** 2
spec = np.abs(np.fft.rfft(y.mean(axis=1))) ** 2; f = np.fft.rfftfreq(len(y), 1 / SR); low = spec[f < 200].sum()
print('%.1f s, %.1f LUFS, true peak %.2f dB | below 75 Hz %.1f%% of all energy, %.0f%% of the low end is in 75-200 Hz, above 2 kHz %.1f%%' % (len(y) / SR, meter.integrated_loudness(y),
      20 * np.log10(np.abs(signal.resample_poly(y, 4, 1, axis=0)).max()), 100 * spec[f < 75].sum() / spec.sum(), 100 * spec[(f >= 75) & (f < 200)].sum() / low, 100 * spec[f > 2000].sum() / spec.sum()))
for nm, a, z in M['sections']: print('%s %.1f' % (nm, meter.integrated_loudness(y[I(a * 4):I(z * 4)])), end=' | ')
print()
print('%d stops, the loudest of them at %.1f dB' % (len(M['stops']), max(20 * np.log10(np.abs(y[I(a) + 300:I(z) - 50]).max() + 1e-9) for a, z in M['stops'])))
print()
for nm, x in (('drums', drums), ('bass', bass), ('mid-bass layers', mid), ('music', music)): print(nm, '%.1f LUFS' % lufs(x), end='  ')
print()
# how much of the track each synth carries (energy of its processed stems is not kept separately, so: seconds each one is sounding)
for syn, label in (('s', 'Skweepy'), ('k', 'Kiwibird'), ('b', 'Bittern')):
    act = np.zeros(N, bool)
    for name in M['roles']:
        if name[0] == syn: act |= np.abs(st(name)).max(axis=1) > 1e-3
    print('%s sounding %.0f%% of the time' % (label, 100 * act[:end].mean()), end='; ')
print()
sets = [tuple(u) for _, _, u in M['log']]; ch = sum(1 for i in range(1, len(sets)) if sets[i] != sets[i - 1])
print('%d different instrument combinations, the line-up changes %d times in %d bars' % (len(set(sets)), ch, len(sets)))
for nm in ('dropA', 'dropB', 'dropC'):
    a, z = [(a, z) for n2, a, z in M['sections'] if n2 == nm][0]; seg = y[I(a * 4):I(z * 4)].mean(axis=1); sp3 = np.abs(np.fft.rfft(seg)) ** 2; f3 = np.fft.rfftfreq(len(seg), 1 / SR)
    print('%s: %.1f%% of its energy above 1 kHz' % (nm, 100 * sp3[f3 > 1000].sum() / sp3.sum()), end='; ')
print()
write('Two Five One.wav', y, SR)
subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-i', 'Two Five One.wav', '-b:a', '320k', 'Two Five One.mp3'], check=True)
