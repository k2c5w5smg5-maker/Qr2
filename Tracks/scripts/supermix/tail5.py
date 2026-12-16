# The Skweepy Super Mix from 5:15 to the end, rebuilt: each song gets 12 bars instead of 8, the four songs the user cut stay out,
# and Woodpecker does every stop, glitch, stutter and granular smear (its factory presets), plus the finishing comp and limiter.
import subprocess, json, sys, os, numpy as np
exec(open('../wob/fx.py').read())
ROOT = '/tmp/claude-0/-home-user-Qr2/b075f5d3-1189-50cd-89c9-da236638e3e7/scratchpad/'
STUT = ROOT + 'build/skweepy_stut_check_artefacts/Release/skweepy_stut_check'
BPM = 140.0; BEAT = SR * 60 / BPM; NB = 12; LB = NB * 4                 # beats per ordinary block
LONG = {5: 48, 9: 24, 10: 4, 11: 72, 12: 24, 13: 68}                 # bars: the jazzy Glitch Hop part (1:43 in the last version) twice as long, and Two Five One (3:05) extended
SKIP = {10: 32}                       # Mockingbird Demo: its first 8 bars (3:26-3:40 in the last version) are cut; the last 4 stay, with what they had
CALM = {5}
FIXT0 = {0: 18 * 960.0 / 140, 1: 12 * 960.0 / 140, 2: 22 * 960.0 / 140, 3: 96 * 60.0 / 125, 6: 2 * 960.0 / 105, 7: 21 * 960.0 / 140, 8: 31 * 960.0 / 140, 9: 30 * 960.0 / 140, 10: 48.0, 12: 26 * 960.0 / 140, 13: 96.0, 11: 0.0, 4: 96 * 60.0 / 125, 5: 38 * 4 * 60.0 / 90}   # v5: every song starts where it did in v4 (the 808/kick EQ must not move the picks)        # the jazzy part: the 24 bars heard before (song bars 50-62) with the 24 before them in front (its whistle break, the build)
TITLE = {13: 'Celestial Ultra III', 11: 'Bittern Drop - All Synths Remix', 4: 'Funk Organ Glitch', 5: 'Kiwibird x Skweepy Cheep - Glitch Hop'}
CUTB = 100.0                           # the mix now starts here (0:43 of the last version), fading in over two bars
QUIET = {3: 'gs', 4: 'gsr'}             # no glitch/stutter of mine in Jazz Funk Chart (the one at 1:09); none, and no roll, in Funk Organ Glitch (1:34-1:40)                            # half as many stutter glitches there
NBAR = [LONG.get(i, NB) for i in range(14)]; BEATS = [n * 4 for n in NBAR]; START = [sum(BEATS[:i]) for i in range(15)]
I = lambda b: int(round(b * BEAT))
TR = [('glitch/Celestial Trap and Dubstep Remix', 140), ('td/Kiwibird x Skweepy Cheep - Trap Dubstep', 140), ('cel2/Kiwibird Celestial Ultra', 140),
      ('jazz3/Jazz Funk Chart', 125), ('jazz3/Funk Organ Glitch calm', 125), ('tipper2/Glitch Hop clean', 90),
      ('tipper5/Kiwibird x Skweepy Cheep - Glitch Hop (Upbeat Analog v2)', 105), ('sgd/Stutter Wobble Drop', 140), ('fus/Fusion Trapstep', 140),
      ('fus2/Two Five One', 140), ('mock/Mockingbird Demo', 80), ('remix/Bittern Drop long', 140), ('halo/Celestial Ultra II', 140), ('halo3/Celestial Ultra III short wobble', 140)]
SEGINFO = []; os.makedirs('seg3', exist_ok=True); os.makedirs('wp', exist_ok=True)
def src(p): return ROOT + p + ('.wav' if os.path.exists(ROOT + p + '.wav') else '.mp3')
def loudest(path, bpm, beats):
    # the same 12-bar pick as before (so a longer part starts where the old one did and simply carries on), moved earlier only if the song ends too soon
    if path.endswith('.mp3'): subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-i', path, '-ar', str(SR), '-ac', '2', 'seg3/dec.wav'], check=True); path = 'seg3/dec.wav'
    x, r = read(path); m = x.mean(axis=1); step = 16 * 60.0 / bpm; n = int(LB * 60.0 / bpm * r); best = (-1, 0.0)
    for k in range(int(len(x) / r / step)):
        a = int(k * step * r)
        if a + n > len(x): continue
        v = (m[a:a + n] ** 2).mean()
        if v > best[0]: best = (v, k * step)
    t0 = best[1]; need = (beats + 2) * 60.0 / bpm
    while t0 > 0 and t0 + need > len(x) / r: t0 -= step
    return max(0.0, t0)
seg = []
for i, (p, bpm) in enumerate(TR):
    eff = min((bpm, bpm * 2, bpm / 2), key=lambda b: abs(np.log(BPM / b))); ratio = BPM / eff
    t0 = FIXT0[i] if i in FIXT0 else loudest(src(p), eff, BEATS[i] + SKIP.get(i, 0)); dur = (BEATS[i] + 2) * 60.0 / eff; out = 'seg3/r%02d.wav' % i
    flt = ['-af', 'rubberband=tempo=%.6f' % ratio] if abs(ratio - 1) > 1e-4 else []
    t0 += SKIP.get(i, 0) * 60.0 / eff
    subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-ss', '%.4f' % t0, '-t', '%.4f' % dur, '-i', src(p)] + flt + ['-ar', str(SR), '-ac', '2', out], check=True)
    x = read(out)[0]; L = I(START[i + 1]) - I(START[i]); x = np.pad(x, ((0, max(0, L - len(x))), (0, 0)))[:L]
    n = 220; r = np.linspace(0, 1, n)[:, None]; x[:n] *= r; x[-n:] *= r[::-1]
    seg.append(x * db(-14.0 - meter.integrated_loudness(x))); SEGINFO.append(dict(path=p, t0=t0, ratio=ratio, bars=NBAR[i], start=START[i]))
    print('%2d %-58s from %5.1f s  speed x%.3f  %d bars' % (i + 1, p.split('/', 1)[1], t0, ratio, NBAR[i]), flush=True)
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
    b0 = START[b]; LBb = BEATS[b]
    if b in CALM:                                                       # the jazzy part: no stutter or glitch at all (its whistle answers and breaks stay clean); one written stop
        STOPS.append((b0 + 143.5, b0 + 144.0))
        # 2:15-2:30 of the last version: four mild moves (at 60 % mix), on the bars where the lead is not answering
        for at, pr in ((81.0, 'Data Burst'), (85.0, 'Granular Smear'), (97.5, 'Broken CD'), (101.0, 'Wash Out')): WP.append(dict(at=b0 + at, preset=pr, mix=.6))
    elif b in SKIP:
        STOPS.append((b0 + 7.5, b0 + 8.0))
        if (b // 2) % 2 == 0: WP.append(dict(at=b0 + 4.0, preset=GRAIN[(b // 2) % len(GRAIN)]))
    else:
        for h in range(-(-LBb // LB)):                                      # every 12 bars: ONE glitch or stutter (half of before), a granular smear in every fourth; the silences as before
            c0 = b0 + h * LB; k = b + 7 * h
            rest = LBb // LB >= 2 and h % 3 == 1                        # in the long songs every third stretch plays untouched
            q = QUIET.get(b, ''); fits = lambda off: c0 + off + 8 <= b0 + LBb          # a last, shorter stretch only takes what fits before the hand-over
            if rest or 'g' in q: pass
            elif k % 2: WP.append(dict(at=c0 + 15.0, preset=GLITCH[k % len(GLITCH)]))
            elif fits(28): WP.append(dict(at=c0 + 28.0, preset=STUTTER[(k * 3) % len(STUTTER)]))
            if k % 4 == 0 and not rest and 'r' not in q and fits(36): WP.append(dict(at=c0 + 36.0, preset=GRAIN[(k // 2) % len(GRAIN)]))
            if k % 2: STOPS.append((c0 + 23.5, c0 + 24.0))
            if k % 3 == 1 and fits(39.5): STOPS.append((c0 + 39.5, c0 + 40.0))
    if b + 1 < NBK:                                                     # into the next song: a Woodpecker stop, or a dead stop of silence
        if b % 2 == 0: pr = STOPP[(b // 2) % len(STOPP)]; WP.append(dict(at=b0 + LBb - LEN[pr], preset=pr))
        else: STOPS.append((b0 + LBb - .75, b0 + LBb))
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
    mx = ['param mix %g' % ev[0]['mix']] if 'mix' in ev[0] else []
    y0 = y; y = woodpecker(y, ['preset %s' % pr, 'param trigger 1', 'param on 1'] + mx + ['note %.4f %.4f 60' % (w['at'], w['len']) for w in ev], pr.replace(' ', '_'))
    for w in ev:
        u, v = y0[I(w['at']):I(w['at'] + w['len'])].mean(1), y[I(w['at']):I(w['at'] + w['len'])].mean(1); sims.append(np.dot(u, v) / (np.linalg.norm(u) * np.linalg.norm(v) + 1e-9))
print('%d Woodpecker moves with %d presets; similarity to the untouched sound: max %.2f, median %.2f' % (len(WP), len(set(w['preset'] for w in WP)), max(sims), np.median(sims)), flush=True)
# ---- Woodpecker's comp and limiter, with the written stops as output-volume cuts (twice, 48 dB) ----
CUT = []
for a, b in STOPS: CUT += ['set %.3f volume -24' % (a - .06), 'set %.3f volume 0' % (b - .04)]
FX = ['param trigger 0', 'param on 1', 'param depth 0', 'param mix 1', 'param stop 0']
def tp(v): return 20 * np.log10(np.abs(signal.resample_poly(v, 4, 1, axis=0)).max() + 1e-12)
TARGET = -9.0                                                           # about 1 LUFS up from the last version (-9.9)
pre = y * db(-16 - meter.integrated_loudness(y))
best = None
for lim in (.66, .7, .74, .78):
    F2 = list(FX)
    for m, a, x in (('hp', .1, 0), ('comp', .15, .4), ('limit', lim, .4)): F2 += ['param %s_on 1' % m, 'param %s_amt %g' % (m, a), 'param %s_x %g' % (m, x)]
    z = woodpecker(pre, F2 + CUT, 'tailmaster')
    z = woodpecker(z, ['param trigger 0', 'param on 1', 'param depth 0', 'param mix 1', 'param stop 0'] + CUT, 'tailcut2')
    z = z[I(CUTB):].copy(); fi = I(8); z[:fi] *= (0.5 - 0.5 * np.cos(np.pi * np.linspace(0, 1, fi)))[:, None]
    g = min(TARGET - meter.integrated_loudness(z), -1.0 - tp(z)); z = z * db(g)
    print('limiter %.2f: %.2f LUFS  %.2f dBTP' % (lim, meter.integrated_loudness(z), tp(z)), flush=True)
    if best is None or abs(meter.integrated_loudness(z) - TARGET) < abs(best[0] - TARGET): best = (meter.integrated_loudness(z), z)
    if meter.integrated_loudness(z) >= TARGET - .1: break
z = best[1]
fo = I(8); z[-fo:] *= np.linspace(1, 0, fo)[:, None] ** 1.5
OFF = I(CUTB); OUT = 'Skweepy Super Mix - from 5-20 extended v5'; write(OUT + '.wav', z, SR); subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-i', OUT + '.wav', '-b:a', '256k', OUT + '.mp3'], check=True)
yy = z.mean(1)
print('length %d:%02d  %.1f LUFS  true peak %.1f dBTP  clipped %d' % (len(z) // SR // 60, len(z) // SR % 60, meter.integrated_loudness(z), tp(z), int((np.abs(z) >= .999).sum())))
print('stops: %d, depth %s dB' % (sum(1 for a, b in STOPS if a > CUTB + 2), ' '.join('%.0f' % (20 * np.log10(np.sqrt((yy[I(a) - I(2) - OFF:I(a) - OFF] ** 2).mean()) / (np.sqrt((yy[I(a) + 1500 - OFF:I(b) - 900 - OFF] ** 2).mean()) + 1e-9))) for a, b in STOPS if a > CUTB + 2)))
blk = [meter.integrated_loudness(z[max(0, I(START[i]) - OFF):I(START[i + 1]) - OFF]) for i in range(NBK) if START[i + 1] > CUTB + 24]
print('block loudness: %.1f to %.1f LUFS' % (min(blk), max(blk)))
lines = []
for i, (p, _) in enumerate(TR):
    if START[i + 1] <= CUTB: continue
    s_ = max(0, I(START[i]) - OFF) / SR; lines.append('%d:%02d  %s%s' % (s_ // 60, s_ % 60, TITLE.get(i, p.split('/', 1)[1]), '  (%d bars)' % NBAR[i] if NBAR[i] > NB else '  (last 4 bars)' if NBAR[i] < NB else ''))
open(OUT + ' - track list.txt', 'w').write('\n'.join(lines) + '\n'); print('\n'.join(lines))
INNER = [w for w in WP if w['preset'] in GLITCH + STUTTER + GRAIN and w['at'] >= CUTB]
print('glitch / stutter / granular moves: %d = %.1f a minute (the last version had 20 in 8:20 = 2.4 a minute)' % (len(INNER), len(INNER) / (len(z) / SR / 60)))
print('moves per block:', [sum(1 for w in WP if START[i] <= w['at'] < START[i + 1]) for i in range(NBK)])
for w in WP:
    if START[3] <= w['at'] < START[6]: t_ = (I(w['at']) - OFF) / SR; print('   %d:%04.1f  %s%s' % (t_ // 60, t_ % 60, w['preset'], '  (60 %% mix)' if 'mix' in w else ''))
json.dump(dict(bpm=BPM, cutb=CUTB, segs=SEGINFO, wp=WP, stops=STOPS, title={str(k): v for k, v in TITLE.items()}, quiet={str(k): v for k, v in QUIET.items()}, calm=sorted(CALM), length=len(z) / SR,
               lufs=meter.integrated_loudness(z), tp=tp(z)), open('project_v5.json', 'w'), indent=1)
