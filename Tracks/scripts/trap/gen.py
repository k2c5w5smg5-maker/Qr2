import json, random
random.seed(7)
BPM = 140; BARS = 56; LEN = BARS * 4 + 8
ROOT = [53, 53, 56, 51]                                   # F2 Ab2 Eb2: 87, 104, 78 Hz
CH = [[53, 56, 60], [53, 56, 60], [56, 60, 63], [51, 55, 58]]
MEL = [[(0, .5, 72), (.75, .5, 68), (1.5, .5, 65), (2.5, .5, 68), (3, .5, 67), (3.5, .5, 65)],
       [(0, .5, 72), (.75, .5, 73), (1.5, 1, 72), (3, .5, 68), (3.5, .5, 67)],
       [(0, .5, 75), (.75, .5, 72), (1.5, .5, 68), (2.5, .5, 72), (3, .5, 70), (3.5, .5, 68)],
       [(0, .5, 70), (.75, .5, 67), (1.5, 1, 63), (3, .25, 67), (3.25, .25, 68), (3.5, .5, 67)]]
FLUTE = [[(0, 1.5, 77), (2, .5, 75), (2.5, 1.4, 72)], [(0, .75, 72), (.75, .75, 75), (1.5, 2.3, 77)],
         [(0, 1.5, 80), (2, .5, 79), (2.5, 1.4, 75)], [(0, 1, 79), (1, 1, 75), (2, 1.8, 74)]]
KICK = [[0, .75, 2.5], [0, 1.5, 2.75, 3.5], [0, .75, 2.5, 3.25], [0, 1.5, 2.5, 3.75]]
S = {}; PRE = {}
def add(k, pre, *n): S.setdefault(k, []).append(n); PRE[k] = pre
def rng(b, *rs): return any(a <= b < z for a, z in rs)
D = dict(kick=[], snare=[], clap=[], hat=[], ohat=[], tick=[], crash=[])
for b in range(BARS):
    c = b % 4; t = b * 4
    hook = rng(b, (8, 24), (32, 48)); bridge = rng(b, (24, 32)); stop = b in (23, 31, 47)
    if hook and not stop:
        for k in KICK[c]:
            D['kick'].append((t + k, 1.0))
        ks = KICK[c]
        for i, k in enumerate(ks):                                    # 808 follows the kick, each note held to the next
            end = ks[i + 1] if i + 1 < len(ks) else 4.0
            n = ROOT[c] + (12 if (c == 3 and i == len(ks) - 1) else 0)
            add('b808', ('c', 85), t + k, min(end - k, 1.6) * .95, n, 112)
        D['snare'].append((t + 2, 1.0)); D['clap'].append((t + 2, 1.0))
        if c == 3: D['snare'] += [(t + 3.5, .5), (t + 3.75, .7)]
        k = 0.0
        while k < 4:                                                  # hats: 8ths with rolls
            r = random.random(); roll = r < .22 and k % 1 == 0
            if roll:
                div = random.choice([3, 4, 6]); 
                for j in range(div): D['hat'].append((t + k + j * .5 / div * 2 * .5, .45 + .5 * j / div))
                k += .5
            else: D['hat'].append((t + k, 1.0 if k % 1 == 0 else .6)); k += .5
        if c % 2 == 1: D['ohat'].append((t + 3.5, 1.0))
    if bridge and not stop:
        add('b808', ('c', 85), t, 3.6, ROOT[c], 105); D['tick'] += [(t + k * .5, .8) for k in range(8)]; D['clap'].append((t + 2, .8))
    if b < 8: D['tick'] += [(t + k, .7) for k in range(4)] if b >= 4 else []
    if b in (8, 32, 24, 48): D['crash'].append((t, 1.0))
    if rng(b, (0, 24), (32, 52)) and not stop:                        # piano: dark chords
        for bt in (0, 2.5):
            for n in CH[c] + [CH[c][0] - 12]: add('piano', ('c', 47), t + bt, 1.8, n, 88 if bt == 0 else 72)
    if rng(b, (4, 52)):
        for n in CH[c]: add('pad', ('k', 'Choir Pad'), t, 3.9, n + 12, 75)
    if rng(b, (8, 24), (40, 48)) and not stop:
        for bt, ln, n in MEL[c]: add('bell', ('k', 'FM Bell'), t + bt, ln, n + 12, 98)
    if rng(b, (0, 8), (48, 56)):
        for bt, ln, n in MEL[c]: add('gbell', ('c', 45), t + bt, ln, n, 90)
    if rng(b, (24, 40)) and not stop:
        for bt, ln, n in FLUTE[c]: add('flute', ('c', 138), t + bt, ln, n, 100)
    if rng(b, (16, 24), (32, 48)) and not stop:
        for bt in ((1, 1.25, 3.5) if c % 2 == 0 else (.5, 3, 3.25)): add('chop', ('k', 'Vocal Chop'), t + bt, .22, CH[c][2] + 12, 100)
    if rng(b, (32, 48)) and c == 0 and not stop:
        for n in CH[c]: add('brass', ('c', 196), t, .5, n + 12, 110); add('brass', ('c', 196), t + .75, .4, n + 12, 100)
    if stop:
        for n in CH[c]: add('strings', ('c', 37), t, .3, n + 12, 110)
        for k in range(8): D['snare'].append((t + 2 + k * .25, .4 + .08 * k))
for b in (8, 24, 32, 48): add('impact', ('k', 'Drop Impact'), b * 4, 6, 41, 110)
for b in (6, 30, 46): add('riser', ('k', 'Noise Riser'), b * 4, 8, 60, 100)
for k, notes in S.items():
    syn, pre = PRE[k]
    with open('scores/%s.%s.score' % (k, syn), 'w') as f:
        f.write('bpm %d\n%s\nlength %d\n' % (BPM, ('preset %s' % pre) if syn == 'k' else ('factory %d' % pre), LEN))
        if k == 'riser':
            for b in (6, 30, 46): f.write('ramp %d %d macro1 0 1\n' % (b * 4, b * 4 + 8))
        for n in sorted(notes): f.write('note %.4f %.4f %d %d\n' % n)
json.dump({'bpm': BPM, 'bars': BARS, 'kicks': sorted(set(x for x, _ in D['kick'])), 'drums': D}, open('meta.json', 'w'))
