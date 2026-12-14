# The super mix, built the way the Ultra Megamix was: eight bars of every song so far, each brought to 140 BPM so the beat never breaks,
# in the order the songs were made, with stutters, tape stops, silences and backwards swells at the joins and the same finishing chain.
import subprocess, json, sys, os, numpy as np
exec(open('../wob/fx.py').read())
ROOT = '/tmp/claude-0/-home-user-Qr2/b075f5d3-1189-50cd-89c9-da236638e3e7/scratchpad/'
STUT = ROOT + 'build/skweepy_stut_check_artefacts/Release/skweepy_stut_check'
BPM = 140.0; BEAT = int(round(SR * 60 / BPM)); BAR = BEAT * 4; NB = 8; L = BAR * NB
# (file, the song's own tempo, where to look from in seconds or None). A tempo is doubled or halved when that needs less stretching.
TR = [('track4/Skweepy Drop v8', 110), ('track5/Skweepy Dawn', 122), ('track6/Skweepy Everything', 122), ('track7/Skweepy Pump', 118), ('fmonly/Skweepy FM', 118),
      ('track8/Skweepy Bounce', 124), ('track9/Skweepy Anthem', 126), ('track10/Skweepy Trap', 144), ('track11/Skweepy Trap Slow', 120), ('track12/Skweepy Trap Dark', 120),
      ('track14/Skweepy Country', 112), ('track15/Skweepy 90s', 124), ('track16/Skweepy Flip', 120), ('track17/Skweepy Grit', 140), ('edm/Skweepy Wavetable EDM', 128),
      ('dub/Kiwibird Dubstep', 140, 80.0), ('ehouse/Kiwibird x Skweepy Cheep', 128), ('pop/Kiwibird x Skweepy Cheep - Top 40', 124), ('mhouse/Kiwibird Modern House', 124),
      ('party/Kiwibird Party Electro', 130), ('four2/Four on the Floor', 126), ('trap/Kiwibird x Skweepy Cheep - Trap', 140), ('cel/Celestial Trap Drop', 140),
      ('glitch/Celestial Trap and Dubstep Remix', 140), ('td/Kiwibird x Skweepy Cheep - Trap Dubstep', 140), ('cel2/Kiwibird Celestial Ultra', 140), ('jazz3/Jazz Funk Chart', 125),
      ('jazz3/Funk Organ Glitch', 125), ('tipper2/Kiwibird x Skweepy Cheep - Glitch Hop', 90), ('tipper5/Kiwibird x Skweepy Cheep - Glitch Hop (Upbeat Analog v2)', 105),
      ('sgd/Stutter Wobble Drop', 140), ('fus/Fusion Trapstep', 140), ('fus2/Two Five One', 140), ('mock/Mockingbird Demo', 80), ('rmx/Six Styles Remix', 140),
      ('mock2/Mockingbird Big Bass Demo', 140), ('bit/Bittern Wobble Demo', 140), ('wob/Wobble Remix', 140), ('drop/Bittern Drop', 140), ('remix/Bittern Drop - All Synths Remix', 140),
      ('halo/Celestial Ultra II', 140), ('halo3/Celestial Ultra III', 140)]
TR = [t for t in TR if os.path.exists(ROOT + t[0] + '.wav') or os.path.exists(ROOT + t[0] + '.mp3')]
os.makedirs('seg2', exist_ok=True)
def src(p): return ROOT + p + ('.wav' if os.path.exists(ROOT + p + '.wav') else '.mp3')
def loudest(path, bpm, frm):                              # the loudest eight bars that start on a four-bar line
    x, r = read(path) if path.endswith('.wav') else (None, None)
    if x is None:
        subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-i', path, '-ar', str(SR), '-ac', '2', 'seg2/dec.wav'], check=True); x, r = read('seg2/dec.wav')
    step = 16 * 60.0 / bpm; n = int(NB * 4 * 60.0 / bpm * r); best = (-1, 0.0); m = x.mean(axis=1)
    lo = signal.sosfilt(signal.butter(2, 200, 'lp', fs=r, output='sos'), m)
    for k in range(int(len(x) / r / step)):
        t = k * step; a = int(t * r)
        if t < (frm or 0) or a + n > len(x): continue
        v = (m[a:a + n] ** 2).mean() + 0.5 * (lo[a:a + n] ** 2).mean()
        if v > best[0]: best = (v, t)
    return best[1]
seg = []; info = []
for i, t in enumerate(TR):
    p, bpm = t[0], float(t[1]); frm = t[2] if len(t) > 2 else None
    eff = min((bpm, bpm * 2, bpm / 2), key=lambda b: abs(np.log(BPM / b)))          # 90 is treated as 180, 80 as 160
    t0 = loudest(src(p), bpm, frm); ratio = BPM / eff; dur = (NB * 4 + 2) * 60.0 / eff; out = 'seg2/p%02d.wav' % i
    flt = ['-af', 'rubberband=tempo=%.6f' % ratio] if abs(ratio - 1) > 1e-4 else []
    subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-ss', '%.4f' % t0, '-t', '%.4f' % dur, '-i', src(p)] + flt + ['-ar', str(SR), '-ac', '2', out], check=True)
    x = read(out)[0]; x = np.pad(x, ((0, max(0, L - len(x))), (0, 0)))[:L]
    x = x * db(-10.0 - meter.integrated_loudness(x)); seg.append(x); info.append((p.split('/', 1)[1], bpm, eff, t0, ratio))
    print('%2d %-58s %5.1f BPM  from %5.1f s  speed x%.3f' % (i + 1, info[-1][0], bpm, t0, ratio), flush=True)
def fade(x, n=200):
    x = x.copy(); r = np.linspace(0, 1, n)[:, None]; x[:n] *= r; x[-n:] *= r[::-1]; return x
y = np.concatenate([fade(s) for s in seg]); N = len(y)
# the soft filter wobble over bars 5-6 of every third block
for bi in range(1, len(seg), 3):
    a0 = bi * L + 4 * BAR; n = 2 * BAR; z = y[a0:a0 + n]; per = BEAT * (1.0, 0.5, 2.0 / 3.0)[bi % 3]
    lpz = signal.sosfilt(signal.butter(3, 500, 'lp', fs=SR, output='sos'), z, axis=0); g = (0.5 - 0.5 * np.cos(2 * np.pi * np.arange(n) / per))[:, None]
    edge = np.minimum(1, np.minimum(np.arange(n), n - np.arange(n)) / (BEAT / 2))[:, None]; g = 1 - (1 - g) * edge * 0.8
    y[a0:a0 + n] = z * g + lpz * (1 - g) * 1.3
# Woodpecker: a stutter in the middle of some blocks and a roll into every fourth join
MOVES = [(7, {}), (4, {'roll': 1.0}), (5, {}), (4, {'pitch': -12}), (10, {'reverse': 1}), (2, {}), (6, {}), (7, {'roll': .8, 'pitch': 7}), (3, {})]
glitch = []; joins = []
for bi in range(len(seg)):
    b0 = bi * NB * 4.0
    if bi % 2 == 1: sl, kw = MOVES[(bi // 2) % len(MOVES)]; glitch.append(dict(at=b0 + 15.0, len=1.0, stutter=sl, **kw))
    kind = ('swell', 'roll', 'tape', 'stop')[bi % 4] if bi + 1 < len(seg) else 'end'
    if kind == 'roll': glitch.append(dict(at=b0 + 30.0, len=2.0, stutter=4, roll=1.0))
    joins.append(kind)
scale = 0.5 / (np.abs(y).max() + 1e-9); write('wp2_in.wav', y * scale, SR)
lines = ['bpm %g' % BPM, 'tail 0', 'param trigger 1', 'param on 1', 'param depth 1', 'param mix 1', 'param refresh 6', 'param refresh_sync 1', 'param stutter_sync 1']
for gl in glitch:
    a = gl['at']; lines.append('set %.4f stutter %d' % (a - 0.02, gl['stutter']))
    for k in ('roll', 'pitch', 'reverse'):
        if k in gl: lines.append('set %.4f %s %g' % (a - 0.02, k, gl[k]))
    lines.append('note %.4f %.4f 60' % (a, gl['len']))
    for k in ('roll', 'pitch', 'reverse'):
        if k in gl: lines.append('set %.4f %s 0' % (a + gl['len'] + 0.01, k))
open('wp2.score', 'w').write('\n'.join(lines) + '\n')
r = subprocess.run([STUT, '--process', 'wp2_in.wav', 'wp2.score', 'wp2_out.wav'], capture_output=True, text=True, stdin=subprocess.DEVNULL)
print('Woodpecker:', (r.stdout.strip() or r.stderr.strip())[-160:], flush=True)
y = read('wp2_out.wav')[0][:N] / scale; y = np.pad(y, ((0, N - len(y)), (0, 0)))
for bi, kind in enumerate(joins):
    e = (bi + 1) * L
    if kind == 'tape':
        a, b = e - 2 * BEAT, e; k = b - a; u = np.arange(k) / k; pos = k * (u - 0.5 * u * u); s = y[a:b + 4].copy(); i0 = np.floor(pos).astype(int); fr = (pos - i0)[:, None]
        y[a:b] = (s[i0] * (1 - fr) + s[i0 + 1] * fr) * (1.0 - u ** 3)[:, None]
    elif kind == 'stop':
        a = e - BEAT // 2; k = int(0.003 * SR); y[a:e] = 0.0; y[a - k:a] *= np.linspace(1, 0, k)[:, None]
    elif kind == 'swell':
        sw = y[e:e + BEAT][::-1] * (np.linspace(0, 0.7, BEAT)[:, None] ** 2); y[e - BEAT:e] = y[e - BEAT:e] * np.linspace(1, 0.5, BEAT)[:, None] + sw
fo = 2 * BAR; y[-fo:] *= np.linspace(1, 0, fo)[:, None] ** 1.5
# the finishing chain of the Ultra Megamix, with the tone moved toward that mix's balance
EDGES = [20, 40, 75, 120, 200, 350, 600, 1000, 1800, 3200, 5600, 9000, 14000, 20000]
REF = json.load(open('../halo/ref.json')); REF_BANDS = np.array([v for k, v in REF.items() if 'Ultra Megamix' in k][0]['bands'])
def bands(x):
    f, P = signal.welch(x.mean(axis=1), SR, nperseg=16384); tot = P.sum()
    return np.array([10 * np.log10(P[(f >= a) & (f < b)].sum() / tot + 1e-12) for a, b in zip(EDGES[:-1], EDGES[1:])])
def sat4(x, drive): up = signal.resample_poly(x, 4, 1, axis=0); return signal.resample_poly(np.tanh(up * drive) / np.tanh(drive), 1, 4, axis=0)[:len(x)]
def finish(x):
    z = x * db(-9.0 - meter.integrated_loudness(x)); z = sat4(z, 1.3) * 0.89; z = z * db(-8.7 - meter.integrated_loudness(z)); pk = np.abs(z).max()
    return sat4(z / pk, 1.6) * 0.89 if pk > 0.89 else z
y = hp(y, 60, 4)
for it in range(3):
    z = finish(y); diff = np.clip(REF_BANDS - bands(z), -4.0, 4.0); diff[0] = diff[1]; diff[-1] = min(diff[-1], 2.0)
    if np.abs(diff[1:12]).max() < 0.5: break
    fc = np.sqrt(np.array(EDGES[:-1]) * np.array(EDGES[1:])); fr = np.concatenate([[0], fc, [SR / 2]]) / (SR / 2); gn = db(np.concatenate([[diff[0]], diff, [diff[-1]]]) * 0.9)
    h = signal.firwin2(8191, fr, gn); y = np.stack([signal.fftconvolve(y[:, c], h)[4095:4095 + len(y)] for c in range(2)], axis=1)
for it in range(3):                                      # every song's block at the same loudness after the finishing chain
    z = finish(y); sec = np.array([meter.integrated_loudness(z[i * L:(i + 1) * L]) for i in range(len(seg))]); tgt = float(np.median(sec))
    if np.abs(sec - tgt).max() < 0.4: break
    g = np.repeat(np.clip(tgt - sec, -5, 5), L); g = np.pad(g, (0, len(y) - len(g)), mode='edge')
    k = int(0.05 * SR); g = np.convolve(np.pad(g, (k, k), mode='edge'), np.ones(2 * k + 1) / (2 * k + 1), 'valid')
    y = y * db(g)[:, None]; print('  level pass %d: blocks %.1f to %.1f LUFS' % (it + 1, sec.min(), sec.max()), flush=True)
z = finish(y)
def tpk(v): return 20 * np.log10(np.abs(signal.resample_poly(v, 4, 1, axis=0)).max() + 1e-12)
tp = tpk(z)
if tp > -1.0: z = z * db(-1.0 - tp)
OUT = 'Skweepy Super Mix'
write(OUT + '.wav', z, SR); subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-i', OUT + '.wav', '-b:a', '256k', OUT + '.mp3'], check=True)
with open(OUT + ' - track list.txt', 'w') as f:
    for i, (name, bpm, eff, t0, ratio) in enumerate(info): t = i * L / SR; f.write('%d:%02d  %s\n' % (int(t) // 60, int(t) % 60, name))
sec = [meter.integrated_loudness(z[i * L:(i + 1) * L]) for i in range(len(seg))]; mb = bands(z)
crest = 20 * np.log10(np.abs(z).max() / np.sqrt((z ** 2).mean()))
print('%d songs   length %d:%02d   %.1f LUFS   true peak %.2f dBTP   clipped samples %d   crest %.1f dB   blocks from %.1f to %.1f LUFS' % (
    len(seg), int(len(z) / SR) // 60, int(len(z) / SR) % 60, meter.integrated_loudness(z), tpk(z), int((np.abs(z) > 0.999).sum()), crest, min(sec), max(sec)))
print('band (Hz)     ' + ' '.join('%6d' % e for e in EDGES[1:-1])); print('this mix      ' + ' '.join('%6.1f' % v for v in mb[1:])); print('Ultra Megamix ' + ' '.join('%6.1f' % v for v in REF_BANDS[1:]))
print('joins: ' + ', '.join('%d %s' % (joins.count(k), k) for k in ('swell', 'roll', 'tape', 'stop')) + '; %d stutters in all; %d filter wobbles' % (len(glitch), len(range(1, len(seg), 3))))
# the beat really is continuous: how strongly each block pulses at 140 BPM (energy of the onset pattern at the beat rate against its neighbours)
def pulse(x):
    m = x.mean(axis=1); h = 256; n = len(m) // h; e = np.sqrt((m[:n * h].reshape(n, h) ** 2).mean(axis=1)); o = np.maximum(0, np.diff(np.log(e + 1e-5)))
    o = o - o.mean(); F = np.abs(np.fft.rfft(o * np.hanning(len(o)))); fr = np.fft.rfftfreq(len(o), h / SR) * 60
    def at(b): k = (fr > b * 0.985) & (fr < b * 1.015); return F[k].max()
    return max(at(140), at(280), at(70)) / (np.median(F[(fr > 60) & (fr < 300)]) + 1e-9)
ps = [pulse(z[i * L:(i + 1) * L]) for i in range(len(seg))]
print('beat strength at 140 BPM per block (above about 3 is a clear pulse): ' + ' '.join('%.0f' % v for v in ps))
