import json
BPM = 126; BARS = 68; LEN = BARS * 4 + 8
TONES = [[69, 72, 76, 81], [65, 69, 72, 77], [67, 72, 76, 79], [67, 71, 74, 79]]     # Am F C G
ROOT = [57, 53, 60, 55]
A = [(0, .5, 0), (.75, .5, 2), (1.5, .5, 1), (2.5, .4, 2), (3, .4, 3), (3.5, .4, 2)]
B = [(0, 1.4, 2), (1.5, .9, 3), (2.5, .4, 2), (3, .9, 1)]
C = [(s * .25, .2, (s * 3) % 4) for s in range(16)]
D = [(0, .25, 3), (.5, .25, 3), (1, .5, 2), (1.75, .5, 1), (2.5, .7, 2), (3.5, .4, 0)]
# name: (synth, preset, bars, motif, octave shift)
LEADS = dict(arp=('k', 'Kiwi Arp', [(0, 8), (64, 68)], C, 0), pluck=('c', 200, [(8, 16)], A, 0), pulse=('k', 'Pulse Lead', [(16, 24)], D, 0),
             super=('c', 197, [(24, 32), (56, 64)], B, 0), vocal=('k', 'Vocal Lead', [(32, 40)], B, -12), acid=('c', 198, [(40, 48)], C, -12),
             party=('k', 'Party Lead', [(48, 56)], A, 0), saw=('k', 'Super Saw', [(56, 64)], D, 12))
S = {}; PRE = {}
def add(k, pre, *n): S.setdefault(k, []).append(n); PRE[k] = pre
def rng(b, rs): return any(a <= b < z for a, z in rs)
kicks = []
for b in range(BARS):
    c = b % 4; t = b * 4; brk = 32 <= b < 40
    if not brk:
        for k in range(4): kicks.append(t + k)
    if 8 <= b < 64 and not brk:
        for k in (.5, 1.5, 2.5, 3.5, 3.75): add('bass', ('k', 'Rolling Bass'), t + k, .3, ROOT[c], 105)
    if 4 <= b < 64 and not (32 <= b < 36):                                   # house organ: offbeat stabs
        for bt in (.5, 1.5, 2.25, 3, 3.5):
            for n in TONES[c][:3]: add('organ', ('c', 180), t + bt, .22, n - 12, 96)
    if 16 <= b < 64:                                                         # keys: held chords
        for n in TONES[c][:3]: add('keys', ('k', 'Chorus Keys'), t, 3.8, n - 12, 85)
    if rng(b, [(24, 40), (48, 64)]):                                         # house piano
        for bt in (0, .75, 1.5, 2.5, 3.25):
            for n in TONES[c][:3] + [TONES[c][0] - 24]: add('piano', ('c', 47), t + bt, .4, n, 100 if bt == 0 else 84)
    if 32 <= b < 40:                                                         # drawbar organ pad in the break
        for n in TONES[c]: add('drawbar', ('k', 'Drawbar Organ'), t, 3.9, n - 12, 80)
    for name, (syn, pre, bars, motif, shift) in LEADS.items():
        if rng(b, bars):
            for bt, ln, i in motif: add(name, (syn, pre), t + bt, ln, TONES[c][i] + shift, 100)
for b in (8, 24, 40, 56): add('impact', ('k', 'Drop Impact'), b * 4, 6, 41, 110)
for b in (20, 36, 52): add('riser', ('k', 'Noise Riser'), b * 4, 16, 60, 100)
for k, notes in S.items():
    syn, pre = PRE[k]
    with open('scores/%s.%s.score' % (k, syn), 'w') as f:
        f.write('bpm %d\n%s\nlength %d\n' % (BPM, ('preset %s' % pre) if syn == 'k' else ('factory %d' % pre), LEN))
        if k == 'riser':
            for b in (20, 36, 52): f.write('ramp %d %d macro1 0 1\n' % (b * 4, b * 4 + 16))
        for n in sorted(notes): f.write('note %.4f %.4f %d %d\n' % n)
json.dump({'bpm': BPM, 'bars': BARS, 'kicks': sorted(set(kicks))}, open('meta.json', 'w'))
