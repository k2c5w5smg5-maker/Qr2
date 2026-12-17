# Hijaz Nights, take 3 material: the sung melody (re-transcribed, melody2.json), at the memo's own tempo (114 BPM), in C harmonic minor (= G Hijaz),
# plain chords picked bar by bar to fit the melody, the classic Cm-Ab-Fm-G loop where there is no melody.
import json
SP = '/tmp/claude-0/-home-user-Qr2/b075f5d3-1189-50cd-89c9-da236638e3e7/scratchpad'
MEL = json.load(open(SP + '/melody/melody2.json'))                     # (beat, length, pitch), 8 bars, sung low: up two octaves
SCALE = [0, 2, 3, 5, 7, 8, 11]
CH = {'Cm': (0, [0, 3, 7], 'm'), 'Fm': (5, [5, 8, 0], 'm'), 'G7': (7, [7, 11, 2, 5], '7'), 'Ab': (8, [8, 0, 3], 'M'), 'Bdim7': (11, [11, 2, 5, 8], 'dim7'),
      'Cm7': (0, [0, 3, 7, 10], 'm7')}
CAND = ['Cm', 'Fm', 'G7', 'Ab', 'Bdim7']
GOOD = {('G7', 'Cm'): .6, ('G7', 'Ab'): .4, ('Fm', 'G7'): .5, ('Ab', 'G7'): .4, ('Ab', 'Fm'): .3, ('Cm', 'Fm'): .3, ('Cm', 'Ab'): .3, ('Bdim7', 'Cm'): .5, ('Fm', 'Bdim7'): .2}
def fit(bar, name):
    r, tones, _ = CH[name]; sc = 0
    for a, l, p in MEL:
        if not bar * 4 <= a < bar * 4 + 4: continue
        w = l + (.5 if (a - bar * 4) in (0, 2) else 0); pc = p % 12
        if pc in tones: sc += w + (.3 * w if pc == r else 0)
        elif any((pc - t) % 12 == 1 for t in tones): sc -= .7 * w
    return sc
# Viterbi over the 8 bars: melody fit + good moves - staying put; the last bar leans to G (it ends on G and goes round to the start)
best = {c: (fit(0, c) + (.4 if c in ('Cm', 'Fm', 'Ab') else 0), [c]) for c in CAND}
for b in range(1, 8):
    nb = {}
    for c in CAND:
        sc, path = max(((best[p][0] + GOOD.get((p, c), 0) - (.6 if p == c else 0), best[p][1]) for p in CAND), key=lambda x: x[0])
        nb[c] = (sc + fit(b, c) + (.5 if b == 7 and c == 'G7' else 0), path + [c])
    best = nb
PROG = max(best.values(), key=lambda x: x[0])[1]
print('melody chords:', ' '.join(PROG))
LOOP = ['Cm', 'Cm', 'Ab', 'Ab', 'Fm', 'Fm', 'G7', 'G7']
BUILD = ['Fm', 'Fm', 'G7', 'G7']
# sections: (style, bars, chords, melody?)
SECT = [('intro', 8, LOOP, False), ('verse', 8, PROG, True), ('verse', 8, LOOP, False), ('build', 4, BUILD, False), ('drop', 8, PROG, True), ('drop', 8, PROG, True),
        ('break', 8, PROG, True), ('verse', 8, PROG, False), ('build', 4, BUILD, False), ('drop', 8, PROG, True), ('drop', 8, PROG, True), ('outro', 8, LOOP, False)]
chords, sections, melody, t = [], [], [], 0.0
for st, nb, prog, mel in SECT:
    sections.append([t, nb, st])
    for b in range(nb):
        r, tones, kind = CH[prog[b % len(prog)]]
        if chords and chords[-1][2] == r and chords[-1][3] == tones: chords[-1][1] += 4
        else: chords.append([t + 4 * b, 4, r, tones, SCALE, kind])
    if mel:
        for rep in range(nb // 8):
            for a, l, p in MEL: melody.append([t + rep * 32 + a, l, p + 24, 'lead'])
    t += 4 * nb
json.dump(dict(bpm=114, swing=0.25, chords=chords, sections=sections, melody=melody, end=t), open(SP + '/simple/hijaz5_material.json', 'w'))
print('%d sections, %d chords, %d melody notes, %d beats = %d:%02d' % (len(sections), len(chords), len(melody), t, int(t * 60 / 114) // 60, int(t * 60 / 114) % 60))
