# "Skweepy Wavetable" EDM demo: 128 BPM, F minor, Fm - Db - Ab - Eb; every part is a factory preset of the wavetable synth.
import json
BPM = 128; BARS = 72
CH = [[56, 60, 65], [56, 61, 65], [56, 60, 63], [55, 58, 63]]       # Fm Db Ab Eb (voice-led around Ab3)
ROOT = [41, 37, 44, 39]                                             # F2 Db2 Ab2 Eb2
MEL = [[(0, .5, 72), (.75, .25, 72), (1.5, .5, 68), (2, .5, 72), (2.5, .5, 75), (3, .75, 72)],
       [(0, .5, 73), (.75, .25, 73), (1.5, .5, 72), (2, .5, 68), (2.5, .5, 65), (3, .75, 68)],
       [(0, .5, 72), (.75, .25, 72), (1.5, .5, 75), (2, .5, 77), (2.5, .5, 75), (3, .75, 72)],
       [(0, .5, 70), (.75, .25, 70), (1.5, .5, 67), (2, .5, 70), (2.5, .5, 72), (3, .75, 75)]]
INTRO, BUILD, DROP, BREAK, BUILD2, DROP2, OUTRO = range(0, 8), range(8, 16), range(16, 32), range(32, 40), range(40, 48), range(48, 64), range(64, 72)
parts = {}
def part(name, preset, *params):
    parts[name] = {'head': ['bpm %d' % BPM, 'preset %s' % preset] + ['param %s %s' % p for p in params], 'ev': []}
def note(name, beat, length, n, vel=100): parts[name]['ev'].append('note %.4f %.4f %d %d' % (beat, length, n, vel))
def setp(name, beat, pid, v): parts[name]['ev'].append('set %.4f %s %.4f' % (beat, pid, v))
def ch(bar): return bar % 4
B = lambda bar, beat=0: bar * 4 + beat

# ---- drums --------------------------------------------------------------------------------------------------------------------
part('kick', 'Wavetable Kick'); part('clap', 'Wavetable Clap'); part('hat', 'Wavetable Hat')
part('crash', 'Wavetable Hat', ('env1_dec', 1500), ('env1_rel', 900), ('f1_cut', 4500))
kicks = []
for bar in list(INTRO[4:]) + list(BUILD[:6]) + list(DROP) + list(BUILD2[:6]) + list(DROP2) + list(OUTRO[:4]):
    for b in range(4): note('kick', B(bar, b), .3, 31, 120); kicks.append(B(bar, b))
for bar in list(DROP) + list(DROP2) + list(BUILD[:4]) + list(BUILD2[:4]):
    for b in (1, 3): note('clap', B(bar, b), .25, 60, 110)
for sec in (BUILD, BUILD2):                                         # the snare roll: quarters, eighths, sixteenths, thirty-seconds
    for i, bar in enumerate(sec[4:]):
        step = [1, .5, .25, .125][i]; k = int(4 / step)
        for j in range(k): note('clap', B(bar, j * step), step * .8, 60, int(60 + 60 * (i * k + j) / (4 * k)))
for bar in list(INTRO[4:]) + list(DROP) + list(DROP2) + list(BREAK[4:]) + list(OUTRO[:4]) + list(BUILD[:6]) + list(BUILD2[:6]):
    for b in range(4):
        note('hat', B(bar, b + .5), .2, 60, 105)                    # the off-beat
        if bar in DROP or bar in DROP2:
            note('hat', B(bar, b + .25), .1, 60, 55); note('hat', B(bar, b + .75), .1, 60, 65)
for bar in (16, 24, 32, 48, 56, 64): note('crash', B(bar), 2, 60, 110)

# ---- risers: a long note while macro 1 sweeps the filter and the pitch up --------------------------------------------------
part('riser', 'Noise Riser')
for sec in (BUILD, BUILD2):
    s0 = B(sec[0]); note('riser', s0, 32, 53, 100)
    for i in range(129): setp('riser', s0 + i * .25, 'macro1', (i / 128) ** 1.6)
    setp('riser', s0 + 32.1, 'macro1', 0)

# ---- bass ---------------------------------------------------------------------------------------------------------------------
part('sub', 'Sub Drop')
for bar in list(DROP) + list(OUTRO[:4]):
    for b in range(4): note('sub', B(bar, b + .5), .42, ROOT[ch(bar)], 110)
part('growl', 'Drop Growl')
for bar in DROP2:
    r = ROOT[ch(bar)]
    for (s, l, o) in [(0, .7, 0), (1, .45, 0), (1.75, .2, 12), (2.5, .7, 0), (3.5, .45, 0)]: note('growl', B(bar, s), l, r + o, 115)
for bar in DROP2[::8]: pass

# ---- chords -------------------------------------------------------------------------------------------------------------------
part('stabs', 'Festival Supersaw')
for bar in list(DROP) + list(DROP2):
    for b in range(4):
        for n in CH[ch(bar)] + [CH[ch(bar)][0] + 12]: note('stabs', B(bar, b + .5), .38, n, 100)
part('pump', 'Pumping Chords')
for bar in list(BUILD) + list(BUILD2) + list(OUTRO):
    for n in CH[ch(bar)]: note('pump', B(bar), 3.95, n - 12 if False else n, 95)
    note('pump', B(bar), 3.95, ROOT[ch(bar)] + 12, 85)
for sec in (BUILD, BUILD2):                                         # the chords open as the build rises
    for i in range(33): setp('pump', B(sec[0]) + i, 'macro1', i / 32)
setp('pump', B(OUTRO[0]), 'macro1', 0.6)
for i in range(33): setp('pump', B(OUTRO[0]) + i, 'macro1', 0.6 * (1 - i / 32))
part('pad', 'Glass Pad')
for bar in BREAK:
    for n in CH[ch(bar)] + [ROOT[ch(bar)] + 12]: note('pad', B(bar), 4.0, n, 90)

# ---- melody: the pluck states it, the hoover and supersaws take it in the drops --------------------------------------------------
part('pluck', 'Big Room Pluck')
for bar in INTRO:                                                   # an arpeggio of the chord tones
    tones = CH[ch(bar)] + [CH[ch(bar)][0] + 12]
    for i in range(16): note('pluck', B(bar, i * .25), .2, tones[[0, 1, 2, 3, 2, 1, 2, 3][i % 8]] + 12, 100 if i % 4 == 0 else 75)
for bar in list(BUILD) + list(BREAK) + list(OUTRO[:4]):
    for (s, l, n) in MEL[ch(bar)]: note('pluck', B(bar, s), l, n, 100)
part('lead', 'Hoover Lead')
for bar in list(DROP) + list(DROP2):
    for (s, l, n) in MEL[ch(bar)]: note('lead', B(bar, s), l * .95, n, 110)
part('leadhi', 'Festival Supersaw')
for bar in list(DROP[8:]) + list(DROP2):
    for (s, l, n) in MEL[ch(bar)]: note('leadhi', B(bar, s), l * .95, n + 12, 100)

for name, p in parts.items():
    open('scores/%s.score' % name, 'w').write('\n'.join(p['head'] + ['length %d' % (BARS * 4)] + p['ev']) + '\n')
json.dump({'bpm': BPM, 'kicks': kicks, 'bars': BARS}, open('meta.json', 'w'))
print(len(parts), 'parts:', ', '.join(parts))
