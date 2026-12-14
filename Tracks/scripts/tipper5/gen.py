# Glitch hop, upbeat and analog: 105 BPM half-time, C minor on the jazz chart's chords (shortened).
# Leads rotate through presets we already have (every two bars in the drops). Only the drum samples are reused.
import json, random
random.seed(105)
BPM = 105; BARS = 68; LEN = BARS * 4 + 8
PHR = [0, 2, 3, 5, 7, 8, 10]
def deg(root, d): return root + PHR[d % 7] + 12 * (d // 7)
S = {}; SYN = {}; EXTRA = {}
def add(name, syn, pre, *n): S.setdefault(name, []).append(n); SYN[name] = (syn, pre)
def extra(name, line): EXTRA.setdefault(name, []).append(line)
D = dict(kick=[], snare=[], ghost=[], hat=[], ohat=[], tick=[], snap=[], crash=[])
# the first half now does what the second half does: a short way in, then a drop built like drop B
SECS = ((0, 4, 'intro'), (4, 8, 'build'), (8, 28, 'dropA'), (28, 36, 'break'), (36, 40, 'build2'), (40, 60, 'dropB'), (60, 68, 'outro'))
START = {n: a for a, z, n in SECS}; END = {n: z for a, z, n in SECS}
def sec(b):
    for a, z, n in SECS:
        if a <= b < z: return n
CH = dict(Cm7=(48, 3, [51, 55, 58, 60, 62]), Ab7=(44, 4, [54, 56, 60, 63, 65]), Bb7=(46, 4, [53, 56, 58, 62, 65]), G7b9=(43, 4, [53, 56, 59, 62, 67]),
          Fm7=(41, 3, [51, 53, 56, 60, 63]), Gm7=(43, 3, [50, 53, 55, 58, 62]), AbMaj7=(44, 4, [51, 55, 56, 60, 63]), Bb=(46, 4, [50, 53, 58, 62, 65]),
          G7sus4=(43, 5, [53, 55, 60, 62, 65]), G=(43, 4, [50, 55, 59, 62, 67]))
MAIN = ['Cm7', 'Ab7', 'Bb7', 'G7b9']
BREAK = [('Fm7', 'Gm7'), ('AbMaj7', 'Bb'), ('Fm7', 'Gm7'), ('G7sus4', 'G')]
ROOTS = [CH[n][0] for n in MAIN]; CHORDS = [CH[n][2] for n in MAIN]
# bass phrases in sixteenths (start, length, semitones, bend); 3 = the chord's third. Busier than before.
BP = [[(0, 2, 0, None), (2, 1, 0, None), (3, 1, 12, None), (4, 2, 0, None), (6, 2, 12, 'dn'), (8, 2, 0, None), (10, 1, 3, None), (11, 1, 5, None), (12, 2, 7, None), (14, 2, 5, 'up')],
      [(0, 3, 0, 'up'), (3, 1, 7, None), (4, 1, 0, None), (5, 1, 0, None), (6, 1, 10, None), (7, 1, 12, None), (8, 4, 0, None), (12, 1, 3, None), (13, 1, 3, None), (14, 2, -2, 'dn')],
      [(0, 1, 0, None), (1, 1, 0, None), (2, 2, 12, 'dn'), (4, 2, 3, None), (6, 2, 0, None), (8, 2, 7, 'up'), (10, 1, 5, None), (11, 1, 3, None), (12, 4, 0, 'dn')],
      [(0, 4, 0, None), (4, 1, 12, None), (5, 1, 10, None), (6, 1, 7, None), (7, 1, 5, None), (8, 2, 3, None), (10, 2, 0, None), (12, 1, 0, None), (13, 1, 12, None), (14, 1, 0, None), (15, 1, 12, None)]]
FILL = [(i, 1, [0, 12, 0, 12, 3, 15, 5, 17][i], None) for i in range(8)] + [(8 + i, .5, [12, 10, 7, 5, 3, 0][i % 6], None) for i in range(16)]
# lead melodies, two per chord, in scale degrees from C5
LM = {'Cm7': [[(0, .5, 4), (.5, .5, 2), (1, .75, 4), (1.75, .25, 5), (2, 1, 4), (3, .5, 2), (3.5, .5, 0)], [(0, .25, 7), (.25, .25, 6), (.5, .5, 4), (1.5, .5, 2), (2, 1.5, 4), (3.5, .5, 5)]],
      'Ab7': [[(0, 1, 2), (1, .5, 0), (1.5, .5, -2), (2, 1.5, 0), (3.5, .5, 2)], [(0, .5, 5), (.5, .5, 4), (1, .5, 2), (1.5, 1.5, 0), (3, 1, -1)]],
      'Bb7': [[(0, .5, 1), (.5, .5, 3), (1, 1, 4), (2, .5, 3), (2.5, 1.5, 1)], [(0, .75, 6), (.75, .75, 4), (1.5, .5, 3), (2, 2, 1)]],
      'G7b9': [[(0, 1.5, 0), (1.5, .5, -1), (2, .5, -2), (2.5, .5, -3), (3, 1, -3)], [(0, .5, 4), (.5, .5, 3), (1, 1, 1), (2, 2, 0)]]}
LEADS = [('c', 81), ('k', 'Square Glide'), ('c', 101), ('k', 'Pulse Lead'), ('c', 102), ('k', 'Hollow Whistle'), ('c', 4), ('k', 'Neon Sync'),
         ('c', 105), ('k', 'Ribbon Sync'), ('c', 98), ('k', 'Sync Lead'), ('c', 100)]
LNAME = {81: 'moog', 101: 'synclead', 102: 'gfunk', 4: 'skweeplead', 105: 'talkbox', 98: 'chip', 100: 'screamer', 78: 'junopad', 122: 'warmanalog',
         124: 'seventies', 86: 'pwmstrings', 84: 'futurepluck', 202: 'sparkchirp', 106: 'laser', 109: 'clav'}
def key(syn, pre): return LNAME[pre] if syn == 'c' else pre.lower().replace(' ', '')
PADS = {'intro': [('c', 122)], 'build': [('c', 86)], 'dropA': [('c', 78), ('k', 'Tidal Pad')], 'break': [('c', 124), ('k', 'Moss Strings')], 'build2': [('c', 86)], 'dropB': [('c', 78), ('k', 'Tidal Pad')], 'outro': [('c', 122)]}
lead_i = 0
for b in range(BARS):
    s = sec(b); t = b * 4; c = b % 4; root = ROOTS[c]; ch = CHORDS[c]; third = CH[MAIN[c]][1]; drop = s in ('dropA', 'dropB')
    halves = [(0, 4, MAIN[c])] if s != 'break' else [(0, 2, BREAK[c][0]), (2, 2, BREAK[c][1])]
    for h0, hl, cn in halves:
        for syn, pre in PADS[s]:
            for n in CH[cn][2][:4]: add('pad_' + key(syn, pre), syn, pre, t + h0, hl - .05, n, 70 if drop else 82)
    # ---- the lead: a new preset every two bars in the drops, every four elsewhere
    if s != 'intro':
        if b % (2 if drop else 4) == 0: lead_i += 1
        syn, pre = LEADS[lead_i % len(LEADS)]
        mel = LM[MAIN[c]][(b // 4) % 2]
        if s == 'break': mel = LM[MAIN[c]][1][:3]
        play = drop or (s in ('build', 'build2') and c % 2 == 0) or s in ('break', 'outro', 'intro')
        if play:
            for bt, ln, d in mel:
                if s == 'outro' and b >= BARS - 4: break
                add('lead_' + key(syn, pre), syn, pre, t + bt, ln * .92, deg(72, d) - (12 if syn == 'c' and pre in (81, 102) else 0), 104 if drop else 92)
    if drop and c in (0, 2) and b % 8 >= 4:
        for k, d in enumerate([4, 2, 1, 0, 1, 2, 4, 7]): add('pluck_futurepluck', 'c', 84, t + 2 + k * .25, .2, deg(72, d), 92 - 3 * k)
    if s in ('build', 'build2', 'break', 'intro'):
        for k in range(8): add('pluck_hexpluck', 'k', 'Hex Pluck', t + k * .5, .3, (CH[BREAK[c][k // 4]][2] if s == 'break' else ch)[k % 5] + 12, 70 + 12 * (k % 2))
    if s != 'outro':
        for k in range(3 if drop else 1):
            syn, pre = random.choice([('c', 202), ('c', 106)])
            add('chirp_' + key(syn, pre), syn, pre, t + random.choice([.75, 1.25, 1.75, 2.75, 3.25, 3.75]), .14, random.choice([79, 84, 87, 91]), 100)
    if drop and random.random() < .5: add('chirp_bitscatter', 'k', 'Bit Scatter', t + random.choice([1, 2.5, 3]), .5, random.choice([63, 67, 72]), 90)
    # ---- bass: grittier Sine Grit Flip in drop A, Square Shadow in drop B (Sine Grit Flip on the fills)
    if drop:
        fill = b % 8 == 7
        pre = 'Sine Grit Flip' if fill else 'Square Shadow'; name = 'bass_' + pre.lower().replace(' ', '')
        ph = FILL if fill else BP[[0, 1, 0, 2, 0, 3, 2, 1][b % 8]]
        for i, (st, ln, off, bend) in enumerate(ph):
            beat = t + st / 4.0; note = root + {3: third, 15: third + 12}.get(off, off)
            while note > 55: note -= 12
            while note < 40: note += 12
            extra(name, 'bend %.4f 0' % beat)
            if bend == 'dn': extra(name, 'bendramp %.4f %.4f 0 -1' % (beat + ln / 8.0, beat + ln / 4.0 - .02))
            if bend == 'up': extra(name, 'bendramp %.4f %.4f -0.42 0' % (beat, beat + .15))
            add(name, 'k', pre, beat, ln / 4.0 - .03, note, 110)
        if b - START[s] in (0, 8): extra(name, 'ramp %d %d macro1 0 0.8' % (t, t + 32))
    if s in ('build', 'build2') and b % 2 == 0: add('bass_sinegritflip', 'k', 'Sine Grit Flip', t, 7.8, root, 84)
    if s == 'break':
        for h0, hl, cn in halves: add('bass_squareshadow', 'k', 'Square Shadow', t + h0, hl - .1, CH[cn][0], 74)
    # ---- drums: the same samples; busier and more upbeat
    if drop or s == 'build2' or s == 'build' or (s == 'outro' and b < BARS - 4):
        kp = [[0, 6, 10], [0, 3, 10, 14], [0, 6, 8, 11], [0, 10, 13]][(b * 3) % 4] if drop else [0, 10]
        for k in kp: D['kick'].append((t + k / 4.0, 1.0))
        D['snare'].append((t + 2, 1.0))
        D['snap'] += [(t + 1, .55), (t + 3, .55)] if drop else []
        for k in range(16):
            if drop and random.random() < .14 and k % 4 != 0:
                div = random.choice([2, 3, 4])
                for j in range(div): D['hat'].append((t + k / 4.0 + j * .25 / div, .35 + .45 * j / div))
            else: D['hat'].append((t + k / 4.0 + (.035 if k % 2 else 0), [1, .4, .75, .45][k % 4]))
        for k in (2, 6, 10, 14):
            if drop or k in (6, 14): D['ohat'].append((t + k / 4.0, .55 if k % 8 == 2 else .75))
        if drop:
            for g in random.sample([5, 7, 9, 13, 15], 3): D['ghost'].append((t + g / 4.0, .3 + .25 * random.random()))
            if b % 4 == 3:
                for k in range(8): D['ghost'].append((t + 3.5 + k / 16.0, .3 + .07 * k))
    if s in ('intro', 'break'):
        for k in range(16):
            if random.random() < .5: D['tick'].append((t + k / 4.0, .3 + .5 * random.random()))
        D['snap'].append((t + 2, .6))
    if s in ('build', 'build2') and b % 4 == 3:
        k = 0.0
        while k < 4: D['snare'].append((t + k, .2 + .18 * k)); k += .5 if k < 2 else .25
    if b in (START['dropA'], START['dropB']): D['crash'].append((t, 1.0))
    if b in (START['dropA'] + 8, START['break'], START['dropB'] + 8, START['outro']): D['crash'].append((t, .7))
for b in (START['dropA'] - 2, START['dropB'] - 2): add('fx_vaporriser', 'k', 'Vapor Riser', b * 4, 8, 64, 100); extra('fx_vaporriser', 'ramp %d %d macro1 0 1' % (b * 4, b * 4 + 8))
for b in (START['dropA'] - 1, START['break'] - 1, START['dropB'] - 1, START['outro'] - 1):
    for n in CHORDS[0][:3]: add('fx_inhaleswell', 'k', 'Inhale Swell', b * 4 + .5, 3.45, n, 96)
for b in (START['dropA'], START['break'], START['dropB'], START['outro']): add('fx_exhaledrop', 'k', 'Exhale Drop', b * 4, 6, 60, 100); add('fx_prismhit', 'k', 'Prism Hit', b * 4, 4, 72, 100)
for name, notes in S.items():
    syn, pre = SYN[name]
    with open('scores/%s.%s.score' % (name, syn), 'w') as f:
        f.write('bpm %d\n%s\nlength %d\n' % (BPM, ('preset %s' % pre) if syn == 'k' else ('factory %d' % pre), LEN))
        for e in EXTRA.get(name, []): f.write(e + '\n')
        for n in sorted(notes): f.write('note %.4f %.4f %d %d\n' % n)
json.dump({'bpm': BPM, 'bars': BARS, 'secs': SECS, 'kicks': sorted(set(x for x, _ in D['kick'])), 'drums': D, 'stems': {n: v[0] for n, v in SYN.items()}}, open('meta.json', 'w'))
print(len(S), 'stems:', ' '.join(sorted(S)))
