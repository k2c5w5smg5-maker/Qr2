# the sampled parts: real electric guitar, upright piano and upright bass recordings, one recording loaded per note into the sampler
import os, re, random, sys
sys.path.insert(0, '.'); from midi import parse
import numpy as np
sys.path.insert(0, '../track'); from wavio import read
SPD = '..'; rnd = random.Random(7)
div, tempos, tracks = parse('/root/.claude/uploads/b075f5d3-1189-50cd-89c9-da236638e3e7/beab062f-score.mid')
BPM = 135.0; T = {n: sorted([e for e in ev if e[0] == 'n'], key=lambda e: e[1]) for n, ev in tracks}
END = max(e[1] + e[2] for n in T for e in T[n]) + 4
PC = dict(c=0, db=1, d=2, eb=3, e=4, f=5, gb=6, g=7, ab=8, a=9, bb=10, b=11); PCS = {'C': 0, 'C#': 1, 'D': 2, 'D#': 3, 'E': 4, 'F': 5, 'F#': 6, 'G': 7, 'G#': 8, 'A': 9, 'A#': 10, 'B': 11}
_on = {}
def onset(path):
    if path not in _on:
        x, sr = read(path); a = np.abs(x).max(axis=1); i = int(np.argmax(a > 0.06 * a.max())); _on[path] = max(0.0, (i - int(0.004 * sr)) / len(a))
    return _on[path]
ELEC = {}; fd = SPD + '/dl/shiny/Samples/electric'
for f in os.listdir(fd):
    m = re.match(r'([a-g]b?)(\d)_vl(\d)_rr(\d)_2\.wav$', f)
    if m: ELEC.setdefault((12 * (int(m.group(2)) + 1) + PC[m.group(1)], int(m.group(3))), []).append(os.path.join(fd, f))
BASS = {}; fd = SPD + '/samples/cbass'
for f in os.listdir(fd):
    m = re.match(r'BKCtbss_Pizz_([A-G]s?)(\d)_v(\d)_rr(\d)\.wav$', f)
    if m: BASS.setdefault((12 * (int(m.group(2)) + 2) + PCS[m.group(1).replace('s', '#')], int(m.group(3))), []).append(os.path.join(fd, f))
PNO = {}; fd = SPD + '/vsco/repo/Keys/Upright Piano'
for f in os.listdir(fd):
    m = re.match(r'Player_dyn(\d)_rr1_(\d+)\.wav$', f)
    if m: PNO.setdefault((21 + 2 * int(m.group(2)), int(m.group(1))), []).append(os.path.join(fd, f))
def choose(bank, note, layer):
    roots = sorted({r for r, l in bank}); root = min(roots, key=lambda r: (abs(r - note), -r))
    lay = min({l for r, l in bank if r == root}, key=lambda l: abs(l - layer)); return root, rnd.choice(bank[(root, lay)])
def voices(notes, release_ms):                     # one part per voice; a part takes a new note only after the last one has faded out,
    tail = release_ms * 0.001 * 1.4 * BPM / 60.0 + 0.04      # so loading the next recording never lands on a sounding tail
    parts = []
    for e in notes:
        for p in parts:
            if p[-1][1] + p[-1][2] + tail <= e[1]: p.append(e); break
        else: parts.append([e])
    return parts
def write(name, bank, notes, layer_of, release):
    path = 'scores/%s.score' % name; first = None; lines = []
    for e in notes:
        st, ln, n, v = e[1], max(0.06, e[2]), e[3], e[4]
        root, f = choose(bank, n, layer_of(v)); first = first or f
        lines.append('samplesw %.4f "%s"' % (st - 0.03, f)); lines.append('set %.4f sampleRoot %d' % (st - 0.025, root)); lines.append('set %.4f sampleStart %.5f' % (st - 0.025, onset(f)))
        lines.append('note %.4f %.4f %d %d' % (st, ln, n, v))
    with open(path, 'w') as o:
        o.write('bpm %g\nsample "%s"\n' % (BPM, first))
        o.write('param gain -6\nparam osc1On 1\nparam osc2On 0\nparam osc3On 0\nparam sampleLoop 0\nparam sampleStart 0\nparam sampleEnd 1\nparam osc1Level 1\nparam dynamics 2\nparam filterOn 0\n'
                'param glideMode 0\nparam ampAttack 0.5\nparam ampDecay 4000\nparam ampSustain 1\nparam ampRelease %d\nparam reverb 0\nparam lfoOn 0\nparam poly 0\n' % release)
        o.write('\n'.join(lines) + '\n'); o.write('length %d\n' % int(END))
    return len(notes)
vel = lambda e, k: (e[0], e[1], e[2], e[3], max(1, min(127, int(e[4] * k))))
n = 0
import json
counts = {}
bp = voices([vel(e, 1.0) for e in T['Bass']], 140)
for i, p in enumerate(bp): write('bass%d' % i, BASS, p, lambda v: 3 if v >= 90 else 1, 140)
counts['bass'] = len(bp)
pv = voices([vel(e, 1.15) for e in T['Electric Piano']], 180)
for i, p in enumerate(pv): write('pno%d' % i, PNO, p, lambda v: 3 if v >= 100 else 2 if v >= 70 else 1, 180)
counts['pno'] = len(pv)
stac = lambda e: (e[0], e[1], max(0.08, e[2] * 0.92), e[3], max(1, min(127, int(e[4] * 1.1))))      # the solo: nearly the full written length
sv = voices([stac(e) for e in T['Guitar']], 120)
for i, p in enumerate(sv): write('sp%d' % i, PNO, p, lambda v: 3 if v >= 100 else 2 if v >= 70 else 1, 120)
counts['sp'] = len(sv)
json.dump(counts, open('parts.json', 'w')); print('parts:', counts)
