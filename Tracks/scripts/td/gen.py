import json, random
random.seed(12)
BPM = 140; BARS = 68; LEN = BARS * 4 + 8
ROOT = [55, 51, 53, 62]                                   # G Eb F D: 98, 78, 87, 147 Hz once the presets drop their octave
CH = [[55, 58, 62, 65, 69], [51, 55, 58, 62, 65], [53, 57, 60, 64, 67], [50, 54, 57, 60, 64]]   # Gm9 Ebmaj9 Fmaj9 D9
MEL = [[(0, .5, 74), (.75, .5, 70), (1.5, 1, 67), (3, .5, 69), (3.5, .5, 70)], [(0, .75, 74), (.75, .75, 75), (1.5, 2, 79)],
       [(0, .5, 77), (.75, .5, 76), (1.5, 1, 72), (3, .5, 69), (3.5, .5, 72)], [(0, 1.5, 74), (1.5, .5, 72), (2, 1.8, 66)]]
MEL_A = MEL
MEL_B = [[(0, .5, 79), (.5, .5, 77), (1, .5, 74), (2, .75, 77), (2.75, .75, 74), (3.5, .5, 70)], [(0, 1, 79), (1, .5, 82), (1.5, .5, 79), (2, 1.9, 75)],
         [(0, .5, 81), (.5, .5, 79), (1, .5, 76), (2, .75, 79), (2.75, .75, 76), (3.5, .5, 72)], [(0, 1, 78), (1, .5, 81), (1.5, .5, 78), (2, 1.9, 74)]]
MEL_C = [[(0, 1.9, 74), (2, 1.9, 70)], [(0, 1.9, 67), (2, .9, 70), (3, .9, 74)], [(0, 1.9, 72), (2, 1.9, 69)], [(0, 3.8, 67)]]
def mel_for(b):                                           # the melody's six appearances: A B A B A C
    if b < 8: return MEL_A
    if b < 16: return MEL_B
    if b < 48: return MEL_A
    if b < 56: return MEL_B
    if b < 64: return MEL_A
    return MEL_C
KICK = [[0, .75, 2.5], [0, 1.5, 2.75, 3.5], [0, .75, 2.5, 3.25], [0, 1.5, 2.5, 3.75]]
GROWL = ['Yoi Bass', 'Tearout Wobble', 'Metal Grinder', 'Robot Talk']
PH_A = [[(0, .95), (1, .45), (1.5, .45)], [(0, .45), (.5, .45), (1, .95)], [(0, 1.45), (1.5, .45)], [(0, .3), (.33, .3), (.67, .3), (1, .95)]]
PH_B = [[(2.5, .45), (3, .22), (3.25, .22), (3.5, .45)], [(2.5, .7), (3.25, .7)], [(2.5, .45), (3, .95)], [(2.5, .22), (2.75, .22), (3, .45), (3.5, .45)]]
S = {}; PRE = {}
def add(k, pre, *n): S.setdefault(k, []).append(n); PRE[k] = pre
def rng(b, *rs): return any(a <= b < z for a, z in rs)
D = dict(kick=[], snare=[], clap=[], hat=[], ohat=[], tick=[], crash=[])
def hats(t, dens):
    k = 0.0
    while k < 4:
        if random.random() < dens and k % 1 == 0:
            div = random.choice([3, 4, 6])
            for j in range(div): D['hat'].append((t + k + j * .5 / div, .45 + .5 * j / div))
        else: D['hat'].append((t + k, 1.0 if k % 1 == 0 else .6))
        k += .5
for b in range(BARS):
    c = b % 4; t = b * 4; MEL = mel_for(b)
    intro = rng(b, (0, 8)); verse = rng(b, (8, 16)); build = rng(b, (16, 20), (44, 48)); drop = rng(b, (20, 36), (48, 64)); brk = rng(b, (36, 44)); outro = b >= 64
    if intro or brk or outro or build:                                        # the celestial side
        for i, n in enumerate(CH[c]): add('rhodes', ('c', 107), t + i * .06, 3.7, n, 82)
        for n in CH[c][1:]: add('choir', ('c', 119), t, 3.9, n + 12, 76)
    if intro or brk or outro:
        if intro:
            for bt, ln, n in MEL[c]: add('marimba', ('k', 'Glass Marimba'), t + bt, ln, n, 92)
        if outro:
            for bt, ln, n in MEL[c]: add('gbell', ('c', 45), t + bt, ln, n, 92)
        D['tick'] += [(t + k, .7) for k in range(4)]
    if brk:
        for bt, ln, n in MEL[c]: add('flute', ('c', 138), t + bt, ln, n + 12, 96)
        add('b808', ('c', 85), t, 3.6, ROOT[c], 100); D['clap'].append((t + 2, .8))
    if verse:
        for i, k in enumerate(KICK[c]):
            D['kick'].append((t + k, 1.0)); end = KICK[c][i + 1] if i + 1 < len(KICK[c]) else 4.0
            add('b808', ('c', 85), t + k, min(end - k, 1.6) * .95, ROOT[c], 110)
        D['snare'].append((t + 2, 1.0)); D['clap'].append((t + 2, 1.0)); hats(t, .25)
        for bt, ln, n in MEL[c]: add('bell', ('k', 'FM Bell'), t + bt, ln, n + 12, 96)
        for n in CH[c][:4]: add('rhodes', ('c', 107), t, 3.7, n, 78)
    if build:
        st = 16 if b < 20 else 44; f = (b - st) / 4
        step = .5 if f < .5 else .25
        k = 0.0
        while k < 4: D['snare'].append((t + k, .35 + .6 * (f + k / 16))); k += step if not (b - st == 3 and k >= 2) else .125
        for bt in (0, 1.5, 3): add('chop', ('k', 'Vocal Chop'), t + bt, .25, CH[c][2] + 12, 100)
    if drop:
        second = b >= 48
        for k in ([0, 2.5] if c % 2 == 0 else [0, 1.5, 2.75]): D['kick'].append((t + k, 1.0))
        D['snare'].append((t + 2, 1.0)); D['clap'].append((t + 2, 1.0))
        if c == 3: D['snare'] += [(t + 3.5, .5), (t + 3.75, .7)]; D['ohat'].append((t + 3.5, 1.0))
        hats(t, .3 if second else .12)
        g = GROWL[(b + (b // 8)) % 4]; root = ROOT[0] if c < 2 else ROOT[c]       # the growls sit on the root, then follow the last two chords
        for bt, ln in PH_A[(b * 3) % 4]: add('g_' + g.split()[0].lower(), ('k', g), t + bt, ln, root, 112)
        ans = ('talk', 105) if (b // 2) % 2 == 0 else ('robot', 29)
        for bt, ln in PH_B[(b * 5 + 1) % 4]: add(ans[0], ('c', ans[1]), t + bt, ln, root + 12 + (7 if bt >= 3.5 else 0), 108)
        for bt, ln in [(0, 1.9), (2.5, 1.4)]: add('sub', ('k', 'Sub Drop'), t + bt, ln, root, 105)
        if c == 0: 
            for n in CH[0][:4]: add('stab', ('k', 'Metal Stab'), t, .4, n + 12, 105)
        if second:
            for bt, ln, n in MEL[c]:
                if b < 56: add('laser', ('c', 106), t + bt, ln, n, 96)
                else: add('iron', ('k', 'Iron Lead'), t + bt, ln, n, 100)
            for n in CH[c][1:]: add('choir', ('c', 119), t, 3.9, n + 12, 66)
        elif c == 3: add('screech', ('k', 'Screech'), t + 2.5, 1.4, root + 12, 100)
for b in (8, 20, 36, 48, 64): D['crash'].append((b * 4, 1.0)); add('impact', ('k', 'Drop Impact'), b * 4, 6, 43, 110)
for b in (16, 44): add('riser', ('k', 'Noise Riser'), b * 4, 16, 60, 100)
for k, notes in S.items():
    syn, pre = PRE[k]
    with open('scores/%s.%s.score' % (k, syn), 'w') as f:
        f.write('bpm %d\n%s\nlength %d\n' % (BPM, ('preset %s' % pre) if syn == 'k' else ('factory %d' % pre), LEN))
        if k == 'riser':
            for b in (16, 44): f.write('ramp %d %d macro1 0 1\n' % (b * 4, b * 4 + 16))
        for n in sorted(notes): f.write('note %.4f %.4f %d %d\n' % n)
json.dump({'bpm': BPM, 'bars': BARS, 'kicks': sorted(set(x for x, _ in D['kick'])), 'drums': D, 'stems': sorted(S)}, open('meta.json', 'w'))
print(sorted(S))
