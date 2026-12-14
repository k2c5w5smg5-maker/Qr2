import re, os, sys
sys.path.insert(0, '.'); from midi import parse
SP = '/tmp/claude-0/-home-user-Qr2/b075f5d3-1189-50cd-89c9-da236638e3e7/scratchpad'
names = re.findall(r'^\s*\{ "([^"]+)",\s*(?://.*)?$', open('/home/user/Qr2/SkweepyCheep/Source/FactoryPresets.h').read(), re.M)
IDX = {n: i for i, n in enumerate(names)}
div, tempos, tracks = parse('/root/.claude/uploads/b075f5d3-1189-50cd-89c9-da236638e3e7/beab062f-score.mid')
BPM = 135.0                       # the file says 100; 135 was asked for
T = {n: [e for e in ev if e[0] == 'n'] for n, ev in tracks}
END = max(e[1] + e[2] for n in T for e in T[n]) + 4
# part: (preset, notes [(start, len, note, vel)], extra params)
def sel(name, f=lambda e: True, tr=lambda n: n, vs=1.0): return [(e[1], max(0.05, e[2]), tr(e[3]), max(1, min(127, int(e[4] * vs)))) for e in T[name] if f(e)]
D = lambda n: (lambda e: e[3] == n)
parts = {
  'ewi':   ('Muted Trumpet', sel('EWI', vs=1.15), dict(poly=0, octave=0, lfoOn=1, lfoShape=0, lfoSync=4, lfoRetrigger=0, lfoToPitch=0.012, lfoToCutoff=0.5, lfoToAmp=0.12,
                                                  filterOn=1, filterType=1, cutoff=3600, resonance=0.25, drive=0.15, grit=0.05, breathCutoff=0.25, ampAttack=6, gain=-3,
                                                  osc3On=1, osc3Fm=0, osc3Wave=2, osc3Level=0.55, osc3Semis=0, osc3Detune=7, osc3Spread=12, osc2Level=1.0)),
  'sol':   ('Saxophone', [(e[1], max(0.06, e[2] * 0.93), e[3], max(1, min(127, int(e[4] * 1.1)))) for e in T['Guitar']],
            dict(poly=1, glideMode=0, octave=0, lfoOn=1, lfoShape=0, lfoSync=0, lfoRate=5.4, lfoRetrigger=1, lfoDelay=350, lfoToPitch=0.014, lfoToAmp=0.06, lfoToCutoff=0.12,
                 ampAttack=18, ampRelease=140, cutoff=1500, breathCutoff=0.5, resonance=0.35, drive=0.1, reverb=0.18)),
  'brass': ('Brass Section', sel('Brass', vs=1.15), dict(poly=1, glideMode=0, ampAttack=3, fltAttack=1, fltEnvAmount=0.5, fltDecay=120)),
  'kick':  ('Kick Drum', sel('Drums', D(36), lambda n: 38), dict(octave=0, poly=0)),
  'snare': ('Snare', sel('Drums', D(38), lambda n: 57), dict(poly=0)),
  'hat':   ('Hi-Hat', sel('Drums', D(42), lambda n: 60), dict(poly=0)),
  'hatp':  ('Hi-Hat', sel('Drums', D(44), lambda n: 60, 0.55), dict(poly=0, ampRelease=25)),
  'ride':  ('Ride Cymbal', sel('Drums', D(51), lambda n: 60), dict(poly=0)),
  'crash': ('Crash Cymbal', sel('Drums', D(49), lambda n: 60), dict(poly=0)),
  'tomL':  ('Tom Drum', sel('Drums', D(41), lambda n: 41), dict(octave=0, poly=0)),
  'tomH':  ('Tom Drum', sel('Drums', D(45), lambda n: 47), dict(octave=0, poly=0)),
}
for name, (preset, notes, extra) in parts.items():
    with open('scores/%s.score' % name, 'w') as f:
        f.write('bpm %g\nfactory %d\nparam dynamics 2\nparam gain -6\n' % (BPM, IDX[preset]))
        for k, v in extra.items(): f.write('param %s %s\n' % (k, v))
        for st, ln, n, v in sorted(notes): f.write('note %.4f %.4f %d %d\n' % (st, ln, n, v))
        f.write('length %d\n' % int(END))
    print('%-6s %-14s %4d notes' % (name, preset, len(notes)))
print('bpm', BPM, 'beats', END, 'seconds', END * 60 / BPM)
