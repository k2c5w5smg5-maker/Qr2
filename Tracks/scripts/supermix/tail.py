# The Skweepy Super Mix from 5:15 to the end, rebuilt: each song gets 12 bars instead of 8, the four songs the user cut stay out,
# and Woodpecker does every stop, glitch, stutter and granular smear (its factory presets), plus the finishing comp and limiter.
import subprocess, json, sys, os, numpy as np
exec(open('../wob/fx.py').read())
ROOT = '/tmp/claude-0/-home-user-Qr2/b075f5d3-1189-50cd-89c9-da236638e3e7/scratchpad/'
STUT = ROOT + 'build/skweepy_stut_check_artefacts/Release/skweepy_stut_check'
BPM = 140.0; BEAT = SR * 60 / BPM; NB = 12; LB = NB * 4                 # beats per block
I = lambda b: int(round(b * BEAT))
TR = [('glitch/Celestial Trap and Dubstep Remix', 140), ('td/Kiwibird x Skweepy Cheep - Trap Dubstep', 140), ('cel2/Kiwibird Celestial Ultra', 140),
      ('jazz3/Jazz Funk Chart', 125), ('jazz3/Funk Organ Glitch', 125), ('tipper2/Kiwibird x Skweepy Cheep - Glitch Hop', 90),
      ('tipper5/Kiwibird x Skweepy Cheep - Glitch Hop (Upbeat Analog v2)', 105), ('sgd/Stutter Wobble Drop', 140), ('fus/Fusion Trapstep', 140),
      ('fus2/Two Five One', 140), ('mock/Mockingbird Demo', 80), ('remix/Bittern Drop - All Synths Remix', 140), ('halo/Celestial Ultra II', 140), ('halo3/Celestial Ultra III', 140)]
os.makedirs('seg3', exist_ok=True); os.makedirs('wp', exist_ok=True)
def src(p): return ROOT + p + ('.wav' if os.path.exists(ROOT + p + '.wav') else '.mp3')
def loudest(path, bpm):
    if path.endswith('.mp3'): subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-i', path, '-ar', str(SR), '-ac', '2', 'seg3/dec.wav'], check=True); path = 'seg3/dec.wav'
    x, r = read(path); m = x.mean(axis=1); step = 16 * 60.0 / bpm; n = int(LB * 60.0 / bpm * r); best = (-1, 0.0)
    for k in range(int(len(x) / r / step)):
        a = int(k * step * r)
        if a + n > len(x): continue
        v = (m[a:a + n] ** 2).mean()
        if v > best[0]: best = (v, k * step)
    return best[1]
seg = []
for i, (p, bpm) in enumerate(TR):
    eff = min((bpm, bpm * 2, bpm / 2), key=lambda b: abs(np.log(BPM / b))); ratio = BPM / eff
    t0 = loudest(src(p), eff); dur = (LB + 2) * 60.0 / eff; out = 'seg3/p%02d.wav' % i
    flt = ['-af', 'rubberband=tempo=%.6f' % ratio] if abs(ratio - 1) > 1e-4 else []
    subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-ss', '%.4f' % t0, '-t', '%.4f' % dur, '-i', src(p)] + flt + ['-ar', str(SR), '-ac', '2', out], check=True)
    x = read(out)[0]; L = I(LB); x = np.pad(x, ((0, max(0, L - len(x))), (0, 0)))[:L]
    n = 220; r = np.linspace(0, 1, n)[:, None]; x[:n] *= r; x[-n:] *= r[::-1]
    seg.append(x * db(-14.0 - meter.integrated_loudness(x)))
    print('%2d %-58s from %5.1f s  speed x%.3f' % (i + 1, p.split('/', 1)[1], t0, ratio), flush=True)
y = np.concatenate(seg); N = len(y); NBK = len(seg)
# ---- the moves, all Woodpecker factory presets (each press as long as the preset's cycle) ----
GLITCH = ['Glitch Hop', 'Broken CD', 'Data Burst', 'Coin Flip', 'Robot Hiccup', 'Scratch', 'Backspin']
STUTTER = ['Classic 16ths', 'Ratchet', 'Triplet Roll', 'Buzz Roll', 'Roll Up', 'Dotted Skip', 'Jet Stutter']
GRAIN = ['Granular Smear', 'Reverb Freeze', 'Shimmer Roll', 'Wash Out']
STOPP = ['Quick Stop', 'Tape Stop Bar', 'Stutter and Stop', 'Power Down', 'Drop Fall']
LEN = {'Glitch Hop': 1, 'Broken CD': .5, 'Data Burst': .5, 'Coin Flip': 2, 'Robot Hiccup': 1, 'Scratch': 1, 'Backspin': 2, 'Classic 16ths': 2, 'Ratchet': 1,
       'Triplet Roll': 2, 'Buzz Roll': 1, 'Roll Up': 4, 'Dotted Skip': 4, 'Jet Stutter': 4, 'Granular Smear': 2, 'Reverb Freeze': 4, 'Shimmer Roll': 4, 'Wash Out': 2,
       'Quick Stop': 1, 'Tape Stop Bar': 4, 'Stutter and Stop': 4, 'Power Down': 8, 'Drop Fall': 4}
WP = []; STOPS = []
for b in range(NBK):
    b0 = b * LB
    # inside the block: a glitch, a stutter and a granular smear, on different bars, plus a half-beat silence in every other block
    WP.append(dict(at=b0 + 15.0, preset=GLITCH[b % len(GLITCH)]))
    WP.append(dict(at=b0 + 28.0 if LEN[STUTTER[b % 7]] <= 2 else b0 + 28.0, preset=STUTTER[(b * 3) % len(STUTTER)]))
    if b % 2 == 0: WP.append(dict(at=b0 + 36.0, preset=GRAIN[(b // 2) % len(GRAIN)]))
    else: STOPS.append((b0 + 23.5, b0 + 24.0))                         # a written stop on the "and" of beat 4, bar 6
    STOPS.append((b0 + 39.5, b0 + 40.0)) if b % 3 == 1 else None
    if b + 1 < NBK:                                                     # into the next song: a Woodpecker stop, or a dead stop of silence
        if b % 2 == 0: pr = STOPP[(b // 2) % len(STOPP)]; WP.append(dict(at=b0 + LB - LEN[pr], preset=pr))
        else: STOPS.append((b0 + LB - .75, b0 + LB))
for w in WP: w['len'] = float(LEN[w['preset']])
scale = 0.5 / np.abs(y).max()
def woodpecker(x, lines, tag):
    write('wp/%s_in.wav' % tag, x * scale, SR); open('wp/%s.score' % tag, 'w').write('\n'.join(['bpm %g' % BPM, 'tail 0'] + lines) + '\n')
    r = subprocess.run([STUT, '--process', 'wp/%s_in.wav' % tag, 'wp/%s.score' % tag, 'wp/%s_out.wav' % tag], capture_output=True, text=True, stdin=subprocess.DEVNULL)
    if r.returncode: raise SystemExit(r.stdout + r.stderr)
    z = read('wp/%s_out.wav' % tag)[0][:len(x)]; os.remove('wp/%s_in.wav' % tag); os.remove('wp/%s_out.wav' % tag)
    return np.pad(z, ((0, len(x) - len(z)), (0, 0))) / scale
before = y.copy(); sims = []
for pr in sorted(set(w['preset'] for w in WP)):
    ev = [w for w in WP if w['preset'] == pr]
    y0 = y; y = woodpecker(y, ['preset %s' % pr, 'param trigger 1', 'param on 1'] + ['note %.4f %.4f 60' % (w['at'], w['len']) for w in ev], pr.replace(' ', '_'))
    for w in ev:
        u, v = y0[I(w['at']):I(w['at'] + w['len'])].mean(1), y[I(w['at']):I(w['at'] + w['len'])].mean(1); sims.append(np.dot(u, v) / (np.linalg.norm(u) * np.linalg.norm(v) + 1e-9))
print('%d Woodpecker moves with %d presets; similarity to the untouched sound: max %.2f, median %.2f' % (len(WP), len(set(w['preset'] for w in WP)), max(sims), np.median(sims)), flush=True)
# ---- Woodpecker's comp and limiter, with the written stops as output-volume cuts (twice, 48 dB) ----
CUT = []
for a, b in STOPS: CUT += ['set %.3f volume -24' % (a - .06), 'set %.3f volume 0' % (b - .04)]
FX = ['param trigger 0', 'param on 1', 'param depth 0', 'param mix 1', 'param stop 0']
for m, a, x in (('hp', .1, 0), ('comp', .15, .4), ('limit', .6, .4)): FX += ['param %s_on 1' % m, 'param %s_amt %g' % (m, a), 'param %s_x %g' % (m, x)]
y = woodpecker(y * db(-16 - meter.integrated_loudness(y)) / 1.0, FX + CUT, 'tailmaster')
y = woodpecker(y, ['param trigger 0', 'param on 1', 'param depth 0', 'param mix 1', 'param stop 0'] + CUT, 'tailcut2')
fo = I(8); y[-fo:] *= np.linspace(1, 0, fo)[:, None] ** 1.5
# ---- join onto the current mix at 5:15, the same loudness as the part before it ----
head, r = read('Skweepy Super Mix.wav'); J = int(round(23 * 8 * 4 * BEAT))
y = y * db(meter.integrated_loudness(head[J - int(60 * SR):J]) - meter.integrated_loudness(y[:int(60 * SR)]))
k = int(.03 * SR); rr = np.linspace(0, 1, k)[:, None]
z = np.concatenate([head[:J - k], head[J - k:J] * (1 - rr) + y[:k] * rr, y[k:]])
def tp(v): return 20 * np.log10(np.abs(signal.resample_poly(v, 4, 1, axis=0)).max() + 1e-12)
t = tp(z)
if t > -1.0: z = z * db(-1.0 - t)
OUT = 'Skweepy Super Mix v2'; write(OUT + '.wav', z, SR); subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-i', OUT + '.wav', '-b:a', '256k', OUT + '.mp3'], check=True)
yy = z.mean(1)
print('length %d:%02d  %.1f LUFS  true peak %.1f dBTP  clipped %d' % (len(z) // SR // 60, len(z) // SR % 60, meter.integrated_loudness(z), tp(z), int((np.abs(z) >= .999).sum())))
print('stops: %d, depth %s dB' % (len(STOPS), ' '.join('%.0f' % (20 * np.log10(np.sqrt((yy[J + I(a) - I(2):J + I(a)] ** 2).mean()) / (np.sqrt((yy[J + I(a) + 1500:J + I(b) - 900] ** 2).mean()) + 1e-9))) for a, b in STOPS)))
blk = [meter.integrated_loudness(z[J + I(i * LB):J + I((i + 1) * LB)]) for i in range(NBK)]
print('block loudness: %.1f to %.1f LUFS (the minute before 5:15: %.1f)' % (min(blk), max(blk), meter.integrated_loudness(head[J - int(60 * SR):J])))
lines = [l for l in open('full - track list.txt').read().splitlines() if (lambda t: int(t.split(':')[0]) * 60 + int(t.split(':')[1]))(l.split()[0]) < J / SR - 1]
for i, (p, _) in enumerate(TR): s = J / SR + I(i * LB) / SR; lines.append('%d:%02d  %s' % (s // 60, s % 60, p.split('/', 1)[1]))
open(OUT + ' - track list.txt', 'w').write('\n'.join(lines) + '\n')
