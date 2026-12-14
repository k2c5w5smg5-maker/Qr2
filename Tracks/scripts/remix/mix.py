# Mix of the all-synths remix: drums, Bittern bass and the stabs through Woodpecker, then keys, pads and leads on top.
import json, subprocess, sys, numpy as np
exec(open('../wob/fx.py').read())
M = json.load(open('meta.json')); BPM = M['bpm']
I = lambda beat: int(round(beat * 60.0 / BPM * SR))
END = M['bars'] * 4.0; N = I(END) + int(2.0 * SR)
STUT = '/tmp/claude-0/-home-user-Qr2/b075f5d3-1189-50cd-89c9-da236638e3e7/scratchpad/build/skweepy_stut_check_artefacts/Release/skweepy_stut_check'
def st(n):
    x, r = read('stems/%s.wav' % n); x = x[:N]
    return np.pad(x, ((0, N - len(x)), (0, 0)))
def active_rms(x, win=0.05):
    h = int(win * SR); m = x.mean(axis=1)[: len(x) // h * h].reshape(-1, h)
    r = np.sqrt((m ** 2).mean(axis=1)); a = r[r > 0.1 * r.max()] if r.max() > 0 else r
    return float(np.sqrt((a ** 2).mean())) if len(a) else 0.0
def to(x, target_db): r = active_rms(x); return x * db(target_db) / r if r > 1e-6 else x
def sat(x, drive): return np.tanh(x * drive) / np.tanh(drive)
def norm(x): return x / (np.abs(x).max() + 1e-9)
def smp(name):
    x, r = read('../trap/drums/%s.flac' % name)
    if x.shape[1] == 1: x = np.repeat(x, 2, axis=1)
    return signal.resample_poly(x, SR, r, axis=0) if r != SR else x
def place(name, hits, cut=None):
    x = smp(name); out = np.zeros((N, 2))
    if cut: x = x[:int(cut * SR)] * np.linspace(1, 0, min(len(x), int(cut * SR)))[:, None] ** 2
    for bt, gn in hits:
        i = I(bt); k = min(len(x), N - i)
        if k > 0: out[i:i + k] += x[:k] * gn
    return out
D = M['drums']
# ---- the kick ducks the bass ----------------------------------------------------------------------------------------------------
duck = np.zeros(N)
for b, g in D['kick']: duck[min(N - 1, I(b))] = 1.0
env = np.minimum(signal.lfilter([1.0], [1, -np.exp(-1 / (0.07 * SR))], duck), 1.0)
sc = lambda x, dd: x * (1 - dd * env)[:, None]

# ---- drums (sampled), a little quieter than the last one -------------------------------------------------------------------------
kick = hp(place('bd_tek', D['kick']), 60, 4) + 0.5 * hp(place('bd_haus', D['kick'], cut=0.18), 90, 2)
kick = to(mono_below(kick + 0.3 * hp(sat(norm(kick), 5), 150), 200), -17.0)
snare = hp(place('drum_snare_hard', D['snare']), 170) + 0.7 * hp(place('elec_snare', D['snare']), 200) + 0.5 * hp(place('sn_dolf', D['snare']), 250)
snare = to(sat(norm(snare), 2.4), -18.0) + to(hp(place('perc_snap', D['clap']), 400), -23.0)
snap = pan(to(hp(place('perc_snap2', D['snap']), 300), -22.0), 0.1)
ghost = pan(to(hp(place('elec_hi_snare', D['ghost'], cut=0.1), 500), -28.5), 0.25)
roll = to(hp(place('elec_snare', D['roll'], cut=0.14), 250), -22.5) + to(hp(place('elec_hi_snare', D['roll'], cut=0.1), 600), -26.5)
hats = pan(to(hp(place('drum_cymbal_closed', D['hat'], cut=0.12), 6500), -29.0), 0.22) + pan(to(hp(place('drum_cymbal_open', D['ohat'], cut=0.35), 4500), -28.0), -0.25)
tick = pan(to(hp(place('elec_tick', D['tick']), 2500), -31.0), -0.35)
crash = to(hp(place('drum_splash_hard', D['crash']), 1500), -23.5)
boom = to(lp(hp(place('bd_808', D['boom']), 70, 4), 220, 2), -15.0)
drums = comp(kick + snare + snap + ghost + roll + hats + tick, -16.5, 2.5, 6, 90); drums = sat(drums, 1.3) + crash + boom
snare_send = snare + 0.6 * roll + snap

# ---- Bittern: a clean sub in the middle, the voices over it ---------------------------------------------------------------------------
LV = {'yoi': -16.5, 'bear': -16.5, 'chain': -17.0, 'riddim': -16.5, 'twob': -16.5, 'donk': -17.5, 'neuro': -16.5, 'hoover': -17.0, 'talk': -17.0,
      'howler': -17.5, 'rattle': -17.5, 'synapse': -17.0, 'zap': -20.0, 'laser': -18.0}
PAN = {'donk': 0.2, 'zap': -0.25, 'talk': 0.1, 'rattle': -0.1}
mids = np.zeros((N, 2)); voices = {}
for v, lv in LV.items():
    x = to(hp(st(v), 150 if v not in ('donk', 'zap', 'laser') else 110, 4), lv)
    if v in PAN: x = pan(x, PAN[v])
    voices[v] = x; mids += x
low = to(mono_below(lp(hp(st('sub'), 62, 4), 260, 4), 400), -15.0)
glide = to(mono_below(hp(st('glide'), 62, 4), 300), -14.5); low = low + lp(glide, 300, 2); mids = mids + hp(glide, 300, 2)
mids = sat(mids, 1.7); mids = shelf(mids, 2800, 3.0); mids = peq(mids, 420, -2.0, 1.2)
mids = widen(comp(mids, -18.5, 2.5, 8, 120), 9.0, 0.45, 350)
bass = sc(low, 0.65) + sc(mids, 0.3)
walk = to(mono_below(lp(hp(st('walk'), 55, 4), 1800, 2), 250), -17.5) + to(mono_below(hp(st('thumb'), 55, 4), 250), -17.5)

# ---- the chords and leads: Skweepy Cheep, Kiwibird and Mockingbird ---------------------------------------------------------------------
def part(v, lv, p=0.0, hpf=180, w=0.0):
    x = to(hp(st(v), hpf, 2), lv)
    if p: x = pan(x, p)
    if w: x = widen(x, 12.0, w, 300)
    return x
stabs = part('rave', -20.0, 0.0, 250, 0.5) + part('sky', -20.5, 0.0, 250, 0.5) + part('cstab', -21.0, -0.3, 250) + part('brass', -20.0, 0.3, 200)
keys = part('rhodes', -19.5, -0.15) + part('dx', -19.5, 0.15)
pads = part('pad', -23.5, 0, 150, 0.6) + part('aurora', -23.5, 0, 150, 0.6)
leads = part('wind', -19.0, 0.1) + part('bvoice', -19.0, -0.1) + part('pvoice', -20.0, 0.25) + part('saw', -20.5, 0, 300, 0.5) + part('arp', -24.0, -0.3, 300)
stabs = sc(stabs, 0.25)

# ---- Woodpecker on the drop bus: drums, bass and stabs ------------------------------------------------------------------------------
bus = drums + bass + stabs
scale = 0.5 / (np.abs(bus).max() + 1e-9)
write('wp_in.wav', bus * scale, SR)
lines = ['bpm %g' % BPM, 'tail 0', 'param trigger 1', 'param on 1', 'param depth 1', 'param mix 1', 'param refresh 6', 'param refresh_sync 1', 'param stutter_sync 1']
for g in M['glitch']:
    a = g['at']
    if 'module' in g:
        lines += ['set %.4f %s_on 1' % (a - 0.01, g['module']), 'set %.4f %s_amt 0.55' % (a - 0.01, g['module']), 'set %.4f %s_on 0' % (a + g['len'], g['module'])]
        continue
    lines.append('set %.4f stutter %d' % (a - 0.02, g['stutter']))
    for k in ('roll', 'pitch', 'reverse'):
        if k in g: lines.append('set %.4f %s %g' % (a - 0.02, k, g[k]))
    lines.append('note %.4f %.4f 60' % (a, g['len']))
    for k in ('roll', 'pitch', 'reverse'):
        if k in g: lines.append('set %.4f %s 0' % (a + g['len'] + 0.01, k))
open('wp.score', 'w').write('\n'.join(lines) + '\n')
r = subprocess.run([STUT, '--process', 'wp_in.wav', 'wp.score', 'wp_out.wav'], capture_output=True, text=True)
print(r.stdout.strip() or r.stderr.strip())
bus = read('wp_out.wav')[0][:N] / scale; bus = np.pad(bus, ((0, N - len(bus)), (0, 0)))

# ---- the stops, the tape stops, the risers and the room ------------------------------------------------------------------------------
dry = bus + walk + keys + pads + leads
for at, ln in M['tapes']:
    a, b = I(at), I(at + ln); k = b - a; u = np.arange(k) / k; pos = k * (u - 0.5 * u * u)
    seg = dry[a:b + 4].copy(); i0 = np.floor(pos).astype(int); fr = (pos - i0)[:, None]
    dry[a:b] = (seg[i0] * (1 - fr) + seg[i0 + 1] * fr) * (1.0 - u ** 3)[:, None]
    if at + ln >= END - 0.01: dry[b:] = 0.0
gate = np.ones(N)
for a, b in M['stops']:
    i, j = I(a), I(b); k = int(0.003 * SR); gate[i:j] = 0.0; gate[i - k:i] = np.linspace(1, 0, k); gate[j:j + k] = np.linspace(0, 1, k)
dry = dry * gate[:, None]
rng = np.random.default_rng(11); riser = np.zeros((N, 2))
for b0, b1 in ((16, 31.5), (112, 127.5)):
    a, b = I(b0), I(b1); z = np.zeros((N, 2)); z[a:b] = rng.standard_normal((b - a, 2)); t0, T = a / SR, (b - a) / SR
    z = stft_filter(z, lambda t, t0=t0, T=T: 400.0 * (30.0 ** np.clip((t - t0) / T, 0, 1)), 'hp')
    ramp = np.zeros(N); ramp[a:b] = np.linspace(0, 1, b - a) ** 2.2; riser += to(z * ramp[:, None], -25.0)
wet = reverb(snare_send * gate[:, None] + 0.5 * (keys + leads) + 0.3 * stabs + 0.5 * crash) * db(-14.0)
wet = wet * (0.06 + 0.94 * np.convolve(gate, np.ones(int(0.012 * SR)) / int(0.012 * SR), 'same'))[:, None]
mix = hp(dry + riser * gate[:, None] + hp(wet, 250), 40, 2)

# ---- master ---------------------------------------------------------------------------------------------------------------------------
mix = comp(mix, -13, 1.8, 20, 150)
target = float(sys.argv[1]) if len(sys.argv) > 1 else -9.0
def tpk(z): return 20 * np.log10(np.abs(signal.resample_poly(z, 4, 1, axis=0)).max() + 1e-12)
def finish(z): z = limiter(soft_clip(z, -2.0), -1.8); return z * db(min(0.0, -1.0 - tpk(z)))
for _ in range(6):
    y = finish(mix); l = lufs(y)
    if abs(l - target) < 0.1: break
    mix = mix * db(target - l)
y = finish(mix)
OUT = 'Bittern Drop - All Synths Remix'
write(OUT + '.wav', y, SR)
subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-i', OUT + '.wav', '-b:a', '320k', OUT + '.mp3'], check=True)

# ---- the numbers ------------------------------------------------------------------------------------------------------------------------
m = y.mean(axis=1)
def shares(seg):
    X = np.abs(np.fft.rfft(seg * np.hanning(len(seg)))) ** 2; f = np.fft.rfftfreq(len(seg), 1 / SR); t = X.sum() + 1e-12
    return [100 * X[(f >= a) & (f < b)].sum() / t for a, b in ((0, 75), (75, 200), (200, 2000), (2000, 30000))]
tp = tpk(y)
print('length %.1f s   %.1f LUFS   true peak %.2f dBTP   clipped samples %d' % (len(y) / SR, lufs(y), tp, int((np.abs(y) > 0.999).sum())))
for name, a, b in (('intro (ii-V-I)', 0, 32), ('drop A (i-IV-V)', 32, 96), ('break (ii-V-I)', 96, 128), ('drop B (i-IV-V)', 128, 192), ('outro (ii-V-i)', 192, 208)):
    s = shares(m[I(a):I(b)])
    print('%-18s %5.1f LUFS   below 75 Hz %4.1f%%   75-200 Hz %4.1f%%   200 Hz-2 kHz %4.1f%%   above 2 kHz %4.1f%%' % (name, lufs(y[I(a):I(b)]), *s))
for name, x in (('drums', drums), ('Bittern bass', bass), ('stabs', stabs), ('keys', keys), ('pads', pads), ('leads', leads)):
    print('%s %.1f LUFS' % (name, lufs(x[I(32):I(192)] if name not in ('keys', 'pads') else x)), end='   ')
print()
# chord check: in each bar of the drops, how much of the 12 pitch classes' energy (200 Hz - 2 kHz) belongs to the bar's chord
PC = {'Fm': {5, 8, 0}, 'Bb': {10, 2, 5}, 'C': {0, 4, 7}, 'G0': {7, 10, 1, 5}, 'C7': {0, 4, 7, 10, 1}, 'Fm9': {5, 8, 0, 3, 7}}
def chroma(seg):
    X = np.abs(np.fft.rfft(seg * np.hanning(len(seg)))) ** 2; f = np.fft.rfftfreq(len(seg), 1 / SR); c = np.zeros(12)
    k = (f > 100) & (f < 2000); pcs = np.round(12 * np.log2(f[k] / 440.0) + 9).astype(int) % 12
    np.add.at(c, pcs, X[k]); return c / (c.sum() + 1e-12)
fits = {}
for bar in range(52):
    if 8 <= bar < 24 or 32 <= bar < 48: c = ('Fm', 'Fm', 'Bb', 'C')[bar % 4]
    else: k = bar % 8; c = 'G0' if k < 2 else 'C7' if k < 4 else 'Fm9'
    if bar >= 48: c = ('G0', 'C7', 'Fm9', 'Fm9')[bar - 48]
    ch = chroma(m[I(4 * bar):I(4 * bar + 3.4)]); fits.setdefault(c, []).append(sum(ch[p] for p in PC[c]))
print('share of the energy on the bar\'s chord notes: ' + '   '.join('%s %.0f%%' % (c, 100 * np.mean(v)) for c, v in fits.items()))
print('Woodpecker moves:', len(M['glitch']), '  stops:', len(M['stops']), '  tape stops:', len(M['tapes']))
