import json, random
random.seed(3)
BPM = 140; BARS = 16; LEN = BARS * 4 + 12
CH = [[53, 56, 60, 63, 67], [49, 53, 56, 60, 63], [56, 60, 63, 67, 70], [51, 55, 58, 62, 65]]   # Fm9 Dbmaj9 Abmaj9 Eb9
ROOT = [53, 61, 56, 51]                                   # the wobble's bass oscillator plays the octave below: 87, 139, 104, 78 Hz
LEAD = [[(0, 1.4, 72), (1.5, .5, 75), (2, 1.9, 79)], [(0, .7, 77), (.75, .7, 75), (1.5, 2.3, 72)],
        [(0, 1.4, 75), (1.5, .5, 79), (2, 1.0, 82), (3, .9, 79)], [(0, .7, 77), (.75, .7, 74), (1.5, 1.0, 70), (2.5, 1.4, 74)]]
KICK = [[0, .75, 2.5], [0, 1.5, 2.75, 3.5], [0, .75, 2.5, 3.25], [0, 1.5, 2.5, 3.75]]
S = {}; PRE = {}
def add(k, pre, *n): S.setdefault(k, []).append(n); PRE[k] = pre
D = dict(kick=[], snare=[], clap=[], hat=[], ohat=[], crash=[(0, 1.0)])
for b in range(BARS):
    c = b % 4; t = b * 4; ks = KICK[c]
    for i, k in enumerate(ks):
        D['kick'].append((t + k, 1.0)); end = ks[i + 1] if i + 1 < len(ks) else 4.0
        add('wob', ('k', 'Reese Wobble'), t + k, (end - k) * .97, ROOT[c], 110)
    D['snare'].append((t + 2, 1.0)); D['clap'].append((t + 2, 1.0))
    if c == 3: D['snare'] += [(t + 3.5, .5), (t + 3.75, .7)]; D['ohat'].append((t + 3.5, 1.0))
    k = 0.0
    while k < 4:
        if random.random() < .22 and k % 1 == 0:
            div = random.choice([3, 4, 6])
            for j in range(div): D['hat'].append((t + k + j * .5 / div, .45 + .5 * j / div))
        else: D['hat'].append((t + k, 1.0 if k % 1 == 0 else .6))
        k += .5
    for i, n in enumerate(CH[c]): add('rhodes', ('c', 107), t + i * .06, 3.7, n, 84)             # a slow strum
    for bt in (2.5,):
        for n in CH[c][1:4]: add('rhodes', ('c', 107), t + bt, 1.2, n + 12, 70)
    for n in CH[c][1:]: add('choir', ('c', 119), t, 3.9, n + 12, 78)
    for n in (CH[c][0], CH[c][2], CH[c][4]): add('glass', ('k', 'Glass Pad'), t, 3.9, n + 12, 72)
    for s in range(16):                                                                           # twinkles, way up high
        if (s * 5 + b) % 3 != 1: add('twinkle', ('c', 45), t + s * .25, .2, CH[c][(s * 3 + b) % 5] + 36 - (12 if s % 4 == 3 else 0), 62 + 18 * (s % 4 == 0))
    if b >= 4:
        for bt, ln, n in LEAD[c]: add('breath', ('c', 5), t + bt, ln, n, 100)
    if b >= 8:
        for bt, ln, n in LEAD[c]: add('bell', ('k', 'FM Bell'), t + bt, ln, n + 12, 88)
    if c == 3: add('tub', ('c', 116), t + 4 - .0, 3.5, 77 if b < 12 else 84, 96)
add('impact', ('k', 'Drop Impact'), 0, 6, 41, 112)
for k, notes in S.items():
    syn, pre = PRE[k]
    with open('scores/%s.%s.score' % (k, syn), 'w') as f:
        f.write('bpm %d\n%s\nlength %d\n' % (BPM, ('preset %s' % pre) if syn == 'k' else ('factory %d' % pre), LEN))
        for n in sorted(notes): f.write('note %.4f %.4f %d %d\n' % n)
json.dump({'bpm': BPM, 'bars': BARS, 'kicks': sorted(set(x for x, _ in D['kick'])), 'drums': D}, open('meta.json', 'w'))
