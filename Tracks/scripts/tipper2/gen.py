# Tipper-style glitch hop with all-new presets: 90 BPM half-time, C minor, on the jazz chart's chords (shortened). Only the drum samples are reused.
import json, random
random.seed(90)
BPM = 90; BARS = 64; LEN = BARS * 4 + 8
PHR = [0, 2, 3, 5, 7, 8, 10]                                           # C natural minor
def deg(root, d): return root + PHR[d % 7] + 12 * (d // 7)
S = {}; SYN = {}; EXTRA = {}
def add(name, syn, pre, *n): S.setdefault(name, []).append(n); SYN[name] = (syn, pre)
def extra(name, line): EXTRA.setdefault(name, []).append(line)
D = dict(kick=[], snare=[], ghost=[], hat=[], ohat=[], tick=[], snap=[], crash=[])
def sec(b):
    for a, z, n in ((0, 8, 'intro'), (8, 16, 'build'), (16, 32, 'dropA'), (32, 40, 'break'), (40, 44, 'build2'), (44, 60, 'dropB'), (60, 64, 'outro')):
        if a <= b < z: return n
# the chart, abbreviated. Main loop (one chord a bar): Cm7 | Ab7 | Bb7 | G7b9. Break (two a bar): Fm7 Gm7 | AbMaj7 Bb | Fm7 Gm7 | G7sus4 G
# each chord: (bass root in 75-200 Hz, the third above the root for the bass lines, voicing)
CH = dict(Cm7=(48, 3, [51, 55, 58, 60, 62]), Ab7=(44, 4, [54, 56, 60, 63, 65]), Bb7=(46, 4, [53, 56, 58, 62, 65]), G7b9=(43, 4, [53, 56, 59, 62, 67]),
          Fm7=(41, 3, [51, 53, 56, 60, 63]), Gm7=(43, 3, [50, 53, 55, 58, 62]), AbMaj7=(44, 4, [51, 55, 56, 60, 63]), Bb=(46, 4, [50, 53, 58, 62, 65]),
          G7sus4=(43, 5, [53, 55, 60, 62, 65]), G=(43, 4, [50, 55, 59, 62, 67]))
MAIN = ['Cm7', 'Ab7', 'Bb7', 'G7b9']
BREAK = [('Fm7', 'Gm7'), ('AbMaj7', 'Bb'), ('Fm7', 'Gm7'), ('G7sus4', 'G')]
ROOTS = [CH[n][0] for n in MAIN]; CHORDS = [CH[n][2] for n in MAIN]
# bass phrases in sixteenths: (start, length, semitones, bend). Notes touch (legato) so the mono voice glides between them.
BP = [[(0, 6, 0, None), (6, 2, 12, 'dn'), (8, 4, 0, None), (12, 2, 3, None), (14, 2, 5, 'up')],
      [(0, 4, 0, 'up'), (4, 3, 7, None), (7, 1, 5, None), (8, 6, 0, None), (14, 2, -2, 'dn')],
      [(0, 3, 0, None), (3, 3, 3, None), (6, 2, 0, None), (8, 8, 7, 'dn')],
      [(0, 8, 0, None), (8, 2, 12, None), (10, 2, 10, None), (12, 4, 7, 'dn')]]
FILL = [(0, 4, 0, None), (4, 2, 7, None), (6, 2, 12, 'dn')] + [(8 + i, 1, [0, 3, 5, 7, 10, 12, 15, 17][i], None) for i in range(8)]
MEL = [[(0, 1, 4), (1, .5, 3), (1.5, 1.5, 1), (3, 1, 0)], [(0, 1.5, 2), (1.5, .5, 1), (2, 2, 0)],
       [(0, .5, 4), (.5, .5, 5), (1, 1, 4), (2, .5, 3), (2.5, 1.5, 1)], [(0, 3, 0), (3, .5, 1), (3.5, .5, 2)]]
# the drop lead answers the bass: it plays in the second half of bars 2 and 4 of each four
ANS = [[(2, .5, 7), (2.5, .5, 8), (3, 1, 7)], [(2, .75, 9), (2.75, .25, 8), (3, .5, 7), (3.5, .5, 4)]]
PADS = {'intro': ['Fog Choir'], 'build': ['Moss Strings'], 'dropA': ['Tidal Pad'], 'break': ['Fog Choir', 'Moss Strings'], 'build2': ['Tidal Pad'], 'dropB': ['Moss Strings', 'Tidal Pad'], 'outro': ['Fog Choir']}
def key(n): return n.lower().replace(' ', '')
for b in range(BARS):
    s = sec(b); t = b * 4; c = b % 4; root = ROOTS[c]; ch = CHORDS[c]; third = CH[MAIN[c]][1]; drop = s in ('dropA', 'dropB')
    halves = [(0, 4, MAIN[c])] if s != 'break' else [(0, 2, BREAK[c][0]), (2, 2, BREAK[c][1])]
    if s == 'break': ch = CH[BREAK[c][0]][2]
    for h0, hl, cn in halves:
        for p in PADS[s]:
            for n in CH[cn][2][:4]: add('pad_' + key(p), 'k', p, t + h0, hl - .05, n, 72 if drop else 82)
        if s in ('intro', 'break', 'outro', 'build') and (b % 2 == 0 or s == 'break'):
            for i, n in enumerate(CH[cn][2][:4]): add('keys_dewkeys', 'c', 201, t + h0 + i * .07, hl - .4, n, 84)
    if s in ('intro', 'break', 'outro') and b % 8 >= 2:
        for bt, ln, d in MEL[c]: add('lead_rainbell', 'k', 'Rain Bell', t + bt, ln, deg(72, d), 92)
    if s == 'break' and b >= 36:
        for bt, ln, d in MEL[c]: add('lead_hollowwhistle', 'k', 'Hollow Whistle', t + bt + .5, ln * .95, deg(72, d), 92)
    if drop and c in (1, 3):
        lead = 'Hollow Whistle' if s == 'dropA' else 'Ribbon Sync'
        for bt, ln, d in ANS[(b // 4) % 2]: add('lead_' + key(lead), 'k', lead, t + bt, ln * .95, deg(72 if lead == 'Hollow Whistle' else 60, d), 100)
    if drop and c in (0, 2) and b % 8 >= 4:
        for k, d in enumerate([4, 2, 1, 0, 1, 2]): add('pluck_hexpluck', 'k', 'Hex Pluck', t + 2.5 + k * .25, .22, deg(72, d), 84 - 4 * k)
    if s in ('build', 'build2', 'break'):
        for k in range(8): add('pluck_waterdrop', 'k', 'Water Drop', t + k * .5, .3, (CH[BREAK[c][k // 4]][2] if s == 'break' else ch)[k % 5] + 12, 70 + 12 * (k % 2))
    if s != 'outro':
        for k in range(2 if drop else 1):
            add('chirp_sparkchirp', 'c', 202, t + random.choice([1.25, 1.75, 2.75, 3.25, 3.75]), .14, random.choice([79, 84, 87, 91]), 100)
    if s in ('intro', 'build', 'break', 'build2', 'dropB') and random.random() < .5:
        add('chirp_bitscatter', 'k', 'Bit Scatter', t + random.choice([1, 2.5, 3]), .5, random.choice([63, 67, 72]), 90)
    # ---- the bass: one mono voice. Drop A on Sine Grit Flip; drop B on Square Shadow, with Sine Grit Flip taking the fills
    if drop:
        fill = b % 8 == 7
        pre = 'Sine Grit Flip' if (s == 'dropA' or fill) else 'Square Shadow'; name = 'bass_' + key(pre)
        ph = FILL if fill else BP[[0, 1, 0, 2, 0, 3, 2, 1][b % 8]]
        for i, (st, ln, off, bend) in enumerate(ph):
            beat = t + st / 4.0; note = root + {3: third, 15: third + 12}.get(off, off)
            while note > 55: note -= 12
            while note < 40: note += 12
            extra(name, 'bend %.4f 0' % beat)
            if bend == 'dn': extra(name, 'bendramp %.4f %.4f 0 -1' % (beat + ln / 8.0, beat + ln / 4.0 - .02))
            if bend == 'up': extra(name, 'bendramp %.4f %.4f -0.42 0' % (beat, beat + .18))
            nxt = ph[i + 1][0] if i + 1 < len(ph) else 16
            legato = bend is None and nxt == st + ln and random.random() < .5
            add(name, 'k', pre, beat, ln / 4.0 + (.03 if legato else -.03), note, 108)
        if b in (16, 24, 44, 52): extra(name, 'ramp %d %d macro1 0 0.8' % (t, t + 32))
    if s in ('build', 'build2') and b % 2 == 0: add('bass_sinegritflip', 'k', 'Sine Grit Flip', t, 7.8, root + (12 if root < 40 else 0), 84)
    if s == 'break':
        for h0, hl, cn in halves: add('bass_squareshadow', 'k', 'Square Shadow', t + h0, hl - .1, CH[cn][0], 74)
    # ---- drums: the same Sonic Pi samples as before
    if drop or s == 'build2' or (s == 'build' and b >= 12):
        kp = [[0, 10], [0, 3, 10], [0, 6, 11], [0, 10, 14]][(b * 3) % 4] if drop else [0]
        for k in kp: D['kick'].append((t + k / 4.0, 1.0))
        D['snare'].append((t + 2, 1.0))
        if drop:
            for g in random.sample([5, 7, 13, 15], 2): D['ghost'].append((t + g / 4.0, .35 + .2 * random.random()))
            for k in range(16):
                if random.random() < .16 and k % 4 != 0:
                    div = random.choice([2, 3, 4])
                    for j in range(div): D['hat'].append((t + k / 4.0 + j * .25 / div, .35 + .45 * j / div))
                else: D['hat'].append((t + k / 4.0 + (.03 if k % 2 else 0), [1, .45, .7, .45][k % 4]))
            if c in (1, 3): D['ohat'].append((t + 3.5, .8))
            if b % 8 == 7:
                for k in range(16): D['ghost'].append((t + 3 + k / 16.0, .25 + .05 * k))
        else:
            for k in range(0, 16, 2): D['hat'].append((t + k / 4.0, .7 if k % 4 == 0 else .45))
    if s in ('intro', 'break'):
        for k in range(16):
            if random.random() < .45: D['tick'].append((t + k / 4.0, .3 + .5 * random.random()))
        if b % 2 == 1: D['snap'].append((t + 2, .6))
    if s in ('build', 'build2') and b % 4 == 3:
        k = 0.0
        while k < 4: D['snare'].append((t + k, .2 + .18 * k)); k += .5 if k < 2 else .25
    if b in (16, 44): D['crash'].append((t, 1.0))
    if b in (24, 52): D['crash'].append((t, .7))
for b in (14, 42): add('fx_vaporriser', 'k', 'Vapor Riser', b * 4, 8, 64, 100); extra('fx_vaporriser', 'ramp %d %d macro1 0 1' % (b * 4, b * 4 + 8))
for b in (15, 31, 43, 59):
    for n in CHORDS[0][:3]: add('fx_inhaleswell', 'k', 'Inhale Swell', b * 4 + .5, 3.45, n, 96)
for b in (16, 32, 44, 60): add('fx_exhaledrop', 'k', 'Exhale Drop', b * 4, 6, 60, 100); add('fx_prismhit', 'k', 'Prism Hit', b * 4, 4, 64, 100)
for name, notes in S.items():
    syn, pre = SYN[name]
    with open('scores/%s.%s.score' % (name, syn), 'w') as f:
        f.write('bpm %d\n%s\nlength %d\n' % (BPM, ('preset %s' % pre) if syn == 'k' else ('factory %d' % pre), LEN))
        for e in EXTRA.get(name, []): f.write(e + '\n')
        for n in sorted(notes): f.write('note %.4f %.4f %d %d\n' % n)
json.dump({'bpm': BPM, 'bars': BARS, 'kicks': sorted(set(x for x, _ in D['kick'])), 'drums': D, 'stems': {n: v[0] for n, v in SYN.items()}}, open('meta.json', 'w'))
print(len(S), 'stems:', ' '.join(sorted(S)))
