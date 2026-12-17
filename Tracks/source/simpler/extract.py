# pulls the chords, the melody and the section layout out of the old generators (run in a throwaway copy), so the new arrangements keep the same songs
import os, sys, json, shutil, io, contextlib
S = '/tmp/claude-0/-home-user-Qr2/b075f5d3-1189-50cd-89c9-da236638e3e7/scratchpad'
name = sys.argv[1]; src = os.path.join(S, name); tmp = os.path.join(S, 'x_' + name)
shutil.rmtree(tmp, ignore_errors=True); os.makedirs(tmp)
for f in os.listdir(src):
    if f.endswith(('.py', '.json', '.mid', '.npy')) and not f.startswith('premaster'): shutil.copy(os.path.join(src, f), tmp)
os.chdir(tmp); g = {'__name__': 'old'}
with contextlib.redirect_stdout(io.StringIO()): exec(open('gen.py').read(), g)
out = dict(bpm=g['BPM'], swing=g.get('SWING', 0.25))
if name == 'jfr':
    Q = g['Q']; ch = g['chords']; starts = g['starts']
    out['chords'] = [(c[0], c[1], c[2], sorted({(c[2] + v) % 12 for v in Q[c[3]][1]} | {c[2]}), sorted({(c[2] + v) % 12 for v in Q[c[3]][0]}), c[3]) for c in ch]
    out['sections'] = [(starts[i], (starts[i + 1] - starts[i]) / 4, g['SC'][i][0]) for i in range(len(starts) - 1)]
    mel = []
    for k, notes in g['S'].items():
        if k[0] in ('lead', 'answer'):
            o = g['octv'](k[1:]); mel += [(t, l, n + 12 * o, k[0]) for t, l, n, v in notes]
    out['melody'] = sorted(mel); out['end'] = starts[-1]
else:
    CH = g['CH']; START = g['START']; SC = g['SC']
    tone = (lambda k: CH[k][0]) if isinstance(CH[next(iter(CH))], tuple) else (lambda k: CH[k])
    scl = (lambda r, k: sorted({(r + s) % 12 for s in CH[k][1]})) if isinstance(CH[next(iter(CH))], tuple) else (lambda r, k: sorted(g['FMAJ']))
    chords = []
    for si, sc in enumerate(SC):
        for lb, bar in enumerate(sc['ch']):
            for j, (bt, root, kind) in enumerate(bar):
                nb = bar[j + 1][0] if j + 1 < len(bar) else 4
                chords.append((START[si] + lb * 4 + bt, nb - bt, root, sorted({(root + x) % 12 for x in tone(kind)}), scl(root, kind), kind))
    out['chords'] = chords
    out['sections'] = [(START[i], sc['bars'], sc['st']) for i, sc in enumerate(SC)]
    mel = []
    for k, notes in g['EV'].items():
        if k[0] == 'lead': mel += [(START[k[3]] + a, l, n - 12, 'lead') for a, l, n, v in notes]       # the old lead played an octave under what was written
    out['melody'] = sorted(mel); out['end'] = g['END']
json.dump(out, open(os.path.join(S, 'simple', name + '_material.json'), 'w'))
ps = [m[2] for m in out['melody']]
print(name, out['bpm'], 'bpm;', len(out['sections']), 'sections', [s[2] for s in out['sections']], '; %d melody notes %d-%d; %d chords' % (len(ps), min(ps), max(ps), len(out['chords'])))
