import json, random, math
random.seed(8)
BPM = 125; SWING = 0.325                                     # where the second 16th of each 8th lands (0.25 is straight)
def sw(t):
    h = math.floor(t * 2) / 2; p = t - h
    return h + (p * SWING / .25 if p < .25 else SWING + (p - .25) * (.5 - SWING) / .25)
Q = dict(m7=([0, 2, 3, 5, 7, 9, 10], [3, 7, 10, 14]), d7=([0, 2, 4, 5, 7, 9, 10], [4, 9, 10, 14]), d7b9=([0, 1, 4, 5, 7, 8, 10], [4, 7, 10, 13]),
         M7=([0, 2, 4, 5, 7, 9, 11], [4, 7, 11, 14]), M=([0, 2, 4, 5, 7, 9, 11], [0, 4, 7, 14]), m=([0, 2, 3, 5, 7, 8, 10], [3, 7, 12, 14]), sus=([0, 2, 5, 5, 7, 9, 10], [5, 7, 10, 14]))
C, F, G, Ab, Bb = 0, 5, 7, 8, 10
A_ = [[(C, 'm7')]] * 4
B1 = [[(Ab, 'd7')], [(Ab, 'd7')], [(Bb, 'd7')], [(Bb, 'd7')], [(Ab, 'd7')], [(Ab, 'd7')], [(Bb, 'd7')], [(G, 'd7b9')]]
B2 = [[(F, 'm7'), (G, 'm7')], [(Ab, 'M7'), (Bb, 'M')], [(F, 'm7'), (G, 'm7')], [(C, 'm'), (Bb, 'd7'), (Ab, 'M7'), (G, 'm7')],
      [(F, 'm7'), (G, 'm7')], [(Ab, 'M7'), (Bb, 'M')], [(Ab, 'M7'), (F, 'm7')], [(G, 'sus'), (G, 'M')]]
L1 = [(0.5, .25, 0), (0.75, .25, 3), (1, .5, 7), (1.75, .25, 5), (2, .75, 3), (3, .5, 0), (3.5, .5, -2), (4, 1.5, 0), (6.5, .25, 3), (6.75, .25, 5), (7, .75, 7)]
L2 = [(0, .5, 7), (0.75, .25, 10), (1, .25, 12), (1.5, .5, 10), (2.25, .25, 7), (2.5, .5, 5), (3, .75, 3), (4.5, .5, 5), (5, .5, 7), (5.75, .25, 3), (6, 1.5, 0)]
L3 = [(1, .25, 12), (1.25, .25, 10), (1.5, .25, 7), (1.75, .25, 5), (2, .5, 3), (2.75, .25, 5), (3, .9, 7), (4.5, .25, 0), (4.75, .25, 3), (5, .25, 5), (5.25, .25, 7), (5.5, .5, 10), (6.25, .5, 7), (7, .9, 3)]
L4 = [(0, 1.5, 7), (2, .5, 5), (2.5, 1.4, 3), (4, .5, 0), (4.75, .75, 3), (5.5, .5, 5), (6, 1.8, 7)]
L5 = [(0.5, .5, 3), (1, .25, 5), (1.25, .25, 7), (1.75, .25, 10), (2, .5, 12), (2.75, .75, 10), (3.5, .5, 7), (4, .25, 5), (4.5, .5, 3), (5, .5, 5), (5.75, .25, 0), (6, .5, -2), (6.5, 1, 0)]
LINES = dict(A=[L1, L3], B1=[L2, L4, L2, L3], B2=[L5, L3, L5, L4])
COMP = [[(0, .2), (.75, .15), (1.25, .15), (1.5, .3), (2.25, .15), (2.75, .2), (3.5, .2)], [(0.5, .2), (.75, .15), (1.5, .2), (2.25, .15), (2.5, .2), (3.25, .15), (3.75, .15)],
        [(0, .2), (0.25, .12), (0.75, .2), (2, .2), (2.25, .12), (2.75, .2), (3.5, .25)], [(0, .5), (1.25, .15), (1.75, .2), (2.5, .5), (3.75, .15)]]
K = lambda p: ('k', p)
RH, CLAV = ('c', 107), ('c', 109)
ORGANS = [('c', 54), ('k', 'Drawbar Organ'), ('c', 53), ('c', 180)]      # Gospel, Kiwibird drawbar, House, M1 House
# section, comp, pad, bass, lead: a new set of sounds for every section, five times round the chart
SC = [('A', RH, 'Warm Blanket', 'Purr Bass', 'Melodica'), ('B1', K('Pizz Pop'), 'Organ Halo', 'Deep Pulse', 'Fold Flute'), ('B2', K('Silk Keys'), 'Velvet Strings', 'Velvet Sub', 'Vibra Glass'),
      ('A', CLAV, 'Pulse Tide', 'Stair Stepper', 'Square Glide'), ('B1', K('Choir Stab'), 'Aurora', 'Halo Wobble', 'Talk Lead'), ('B2', RH, 'Heaven Pad', 'Purr Bass', 'Silk Whistle'),
      ('A', K('Gamelan'), 'Night Drone', 'Formant Yawn', 'Sitar'), ('B1', CLAV, 'Glass Cathedral', 'Glide 808', 'Starlight Lead'), ('B2', K('Kalimba Sky'), 'Vox Cloud', 'Deep Pulse', 'Melodica'),
      ('A', K('Wub Stab'), 'Digital Dawn', 'Neuro Silk', 'Neon Sync'), ('B1', RH, 'Silver Lining', 'Sync Snarl', 'Crystal Saw'), ('B2', K('Harp Glint'), 'Angel Breath', 'Velvet Sub', 'Siren Angel'),
      ('A', K('Digi Mallet'), 'Starfield', 'Liquid Growl', 'Odd Lead'), ('B1', K('Moon Bell'), 'Breathing Pad', 'Halo Wobble', 'Laser Harp'), ('B2', RH, 'Comb Mist', 'Purr Bass', 'Melodica')]
FORM = dict(A=A_, B1=B1, B2=B2)
PAUSE = []; _b = 0
for _si, _sc in enumerate(SC):
    for _lb in range(len(FORM[_sc[0]])):
        last = _lb == len(FORM[_sc[0]]) - 1
        if _lb % 4 == 3: PAUSE.append((_b * 4 + (1.5 if (_sc[0] == 'A' or (_lb == 3 and _si % 2 == 0)) else 2.5), _b * 4 + 4, (_si + _lb) % 3 == 0))    # start, end, organ keeps playing
        _b += 1
def paused(t, lead=False):
    for a, z, keep in PAUSE:
        if a - 1e-6 <= t < z - 1e-6: return not (lead and keep)
    return False
def clip(t, ln):
    for a, z, keep in PAUSE:
        if t < a < t + ln: return a - t - .05
    return ln
S = {}; ROLE = {}
def add(role, pre, t, ln, n, v):
    if role in ('bass', 'comp', 'pad', 'lead') and paused(t, role == 'lead'): return
    if role in ('bass', 'comp', 'pad'): ln = clip(t, ln)
    S.setdefault(pre, []).append((sw(t), ln, int(n), int(v))); ROLE.setdefault(pre, role)
def fold(n, lo): return lo + (n - lo) % 12
def snap(target, root, q, strong):
    scale, _ = Q[q]; tones = [0, scale[2], 7, scale[6]] if strong else scale
    return min((root + 12 * o + s for o in range(3, 8) for s in tones), key=lambda x: abs(x - target))
D = {k: [] for k in 'kick snare ghost hat ohat pedal cow tom crash'.split()}
def dr(k, t, g):
    if k == 'crash' or not paused(t): D[k].append((sw(t), g))
bar = 0; starts = []; chords = []                              # chords: (start beat, length, root, quality)
for si, (sec, comp, pad, bass, lead) in enumerate(SC):
    form = FORM[sec]; starts.append(bar * 4); loop = si // 3; center = 72 + (0, 0, 5, -2, 3)[loop]
    for lb, cb in enumerate(form):
        t = bar * 4; n = len(cb); span = 4.0 / n; first_bars = si == 0 and lb < 2
        for ci, (root, q) in enumerate(cb):
            ct = t + ci * span; chords.append((ct, span, root, q)); scale, voic = Q[q]
            for v in voic: add('pad', K(pad), ct, span * .98, fold(48 + root + v, 55), 76)
            add('pad', K(pad), ct, span * .98, fold(48 + root, 48), 70)
            # bass: root, a ghosted octave, the seventh or fifth, and a step into the next chord
            br = fold(root, 51); nxt = (form[lb + 1][0][0] if lb + 1 < len(form) else FORM[SC[(si + 1) % len(SC)][0]][0][0][0]) if ci == n - 1 else cb[ci + 1][0]
            app = fold(nxt, 51) + random.choice([-1, 1])
            if n == 1: pat = [(0, .45, br, 114), (.75, .15, br + 12, 84), (1.25, .15, br + 12, 70), (1.5, .3, br + scale[6] - 12 if br + scale[6] - 12 >= 51 else br + 7, 100), (2.25, .15, br, 80), (2.5, .35, br, 110), (3, .2, br + 7, 94), (3.25, .15, br + 12, 76), (3.75, .2, app, 98)]
            elif n == 2: pat = [(0, .55, br, 112), (.75, .2, br + 12, 80), (1.5, .35, br + 7 if ci == 0 else app, 96)]
            else: pat = [(0, .5, br, 110), (.75, .2, br + 12 if ci < n - 1 else app, 84)]
            if not first_bars:
                for bt, ln, nn, v in pat: add('bass', K(bass), ct + bt, ln, nn, v)
        for bt, ln in COMP[(si + lb // 2) % 4]:                # comping: rootless voicings, stabbed
            ct = t + bt; root, q = cb[min(n - 1, int(bt / span))]
            for v in Q[q][1]: add('comp', comp, ct, ln, fold(48 + root + v, 56), 96 if bt == 0 else 84)
        # drums: kick, backbeat, ghost notes and swung 16th hats; a lighter pattern every third section
        if not first_bars:
            light = si % 3 == 2
            for k in ([0, .75, 2.5] if lb % 2 == 0 else [0, 1.5, 2.5, 3.75]) if not light else [0, 2.5]: dr('kick', t + k, 1.0 if k in (0, 2.5) else .7)
            for k in (1, 3): dr('snare', t + k, 1.0)
            for k in ((.25, 1.75, 2.25, 3.25) if lb % 2 == 0 else (.25, 1.25, 1.75, 2.75, 3.5)): dr('ghost', t + k, .5)
            for k in range(16):
                if light and k % 2 == 1: continue
                dr('hat', t + k * .25, (1.0 if k % 4 == 0 else .75 if k % 2 == 0 else .45))
            if lb % 2 == 1: dr('ohat', t + 3.5, .9)
            if light: [dr('cow', t + k, .7) for k in (.5, 2, 3.5)]
            if lb == len(form) - 1:
                for k, tm in ((3, 'tom'), (3.25, 'tom'), (3.5, 'snare'), (3.75, 'snare')): dr(tm, t + k, .8)
        else: [dr('pedal', t + k * .5, .7) for k in range(8)]
        bar += 1
    # the melody: a written contour, each note moved to the nearest note of the chord under it
    lines = LINES[sec]; t0 = starts[-1]
    for li, line in enumerate(lines):
        if si == 0 and li == 0: continue
        for bt, ln, h in line[(loop % 2) * 0:]:
            at = t0 + li * 8 + bt
            if at >= bar * 4: continue
            cs = [c for c in chords if c[0] <= at + 1e-6][-1]; strong = ln >= .5 or abs(bt - round(bt)) < 1e-6
            org = ORGANS[si % len(ORGANS)]; nn = snap(center + h, cs[2], cs[3], strong)
            add('lead', org, at, ln, nn, 104)
            if strong and ln >= .5: add('lead', org, at, ln, snap(nn - 4, cs[2], cs[3], True) if snap(nn - 4, cs[2], cs[3], True) != nn else nn - 12, 84)      # a second note under the long ones
    for a, z, keep in PAUSE:
        if t0 <= a < bar * 4 and not keep and PAUSE.index((a, z, keep)) % 2 == 0:      # the other pauses are left empty
            cs = [c for c in chords if c[0] <= a + 1e-6][-1]
            for j, h in enumerate((7, 3, 0)): add('answer', K(lead), a + .5 + j * .5, .3, snap(center + h, cs[2], cs[3], True), 92)
    add('fx', K('Shimmer Hit'), t0, 4, 84, 96); dr('crash', t0, 1.0)
    add('fx', K('Reverse Swell'), bar * 4 - 3.5, 3.45, 60, 92); add('fx', K('Reverse Swell'), bar * 4 - 3.5, 3.45, 67, 92)
    if si % 3 == 1:
        for k in range(8): add('fx', K('Sparkle Arp'), bar * 4 - 2 + k * .25, .2, 84 + (0, 3, 7, 10, 12, 10, 7, 3)[k], 80)
# the last chord: C minor 9, held
t = bar * 4
for v in (48, 55, 58, 62, 63, 67): add('pad', K('Heaven Pad'), t, 7.5, v, 80); add('comp', RH, t, 6, v, 90)
add('bass', K('Purr Bass'), t, 6, 60, 105); add('fx', K('Shimmer Hit'), t, 6, 84, 100); dr('crash', t, 1.0); dr('kick', t, 1.0)
LEN = bar * 4 + 16; starts.append(bar * 4); names = {}
for i, (k, notes) in enumerate(sorted(S.items(), key=lambda x: str(x[0]))):
    syn, pre = k; fn = '%02d_%s_%s.%s' % (i, ROLE[k], str(pre).lower().replace(' ', ''), syn); names[fn] = dict(role=ROLE[k])
    with open('scores/%s.score' % fn, 'w') as f:
        f.write('bpm %d\n%s\nlength %d\n' % (BPM, ('preset %s' % pre) if syn == 'k' else ('factory %d' % pre), LEN))
        for n in sorted(notes): f.write('note %.4f %.4f %d %d\n' % n)
json.dump({'bpm': BPM, 'bars': bar, 'swing': SWING, 'pauses': [(sw(a), z) for a, z, k in PAUSE], 'keep': [k for a, z, k in PAUSE], 'starts': starts, 'kicks': sorted(set(x for x, _ in D['kick'])), 'drums': D, 'stems': names}, open('meta.json', 'w'))
print(len(S), 'sounds;', bar, 'bars; %.0f s' % (LEN * 60 / BPM))
