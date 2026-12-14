import json
BPM = 130; BARS = 70; LEN = BARS * 4 + 8
def rng(b, *rs): return any(a <= b < z for a, z in rs)
INTRO, GROOVE, BUILD1, DROP1, BREAK, BUILD2, DROP2, OUTRO, END = 0, 8, 16, 24, 40, 44, 48, 64, 68
# 4-bar loop: Fm | Fm | Db | Eb
RIFF = [  # (beat, length, note)
 [(0, .5, 65), (.75, .5, 65), (1.5, .4, 68), (2, .4, 65), (2.5, .4, 72), (3, .4, 70), (3.5, .4, 68)],
 [(0, .5, 65), (.75, .5, 65), (1.5, .4, 68), (2, .6, 70), (2.75, .4, 72), (3.25, .2, 75), (3.5, .4, 72)],
 [(0, .5, 68), (.75, .5, 68), (1.5, .4, 65), (2, .4, 68), (2.5, .4, 73), (3, .4, 72), (3.5, .4, 68)],
 [(0, .5, 67), (.75, .5, 67), (1.5, .4, 70), (2, .4, 67), (2.5, .4, 75), (3, .25, 72), (3.25, .25, 70), (3.5, .4, 67)]]
RIFF2 = [  # drop 2 answer phrase, higher and busier
 [(0, .25, 77), (.25, .25, 72), (.75, .5, 77), (1.5, .4, 80), (2, .25, 77), (2.25, .25, 75), (2.5, .4, 72), (3, .4, 75), (3.5, .4, 72)],
 [(0, .5, 77), (.75, .5, 75), (1.5, .4, 72), (2, .25, 70), (2.25, .25, 72), (2.5, .25, 75), (2.75, .25, 77), (3, .4, 80), (3.5, .4, 84)],
 [(0, .25, 80), (.25, .25, 77), (.75, .5, 80), (1.5, .4, 77), (2, .4, 73), (2.5, .4, 77), (3, .4, 80), (3.5, .4, 85)],
 [(0, .5, 82), (.75, .5, 79), (1.5, .4, 75), (2, .25, 79), (2.25, .25, 82), (2.5, .4, 87), (3, .25, 84), (3.25, .25, 82), (3.5, .4, 79)]]
ROOT = [53, 53, 61, 51]                                  # the bass oscillator adds the octave below: 87, 87, 139, 78 Hz
CHORD = [[65, 68, 72, 77], [65, 68, 72, 77], [65, 68, 73, 77], [67, 70, 75, 79]]
S = {k: [] for k in 'kick clap hat ohat bass lead lead2 stab hey siren riser impact roll'.split()}
EXTRA = {k: [] for k in S}
kicks = []
for b in range(BARS):
    c = b % 4; t = b * 4
    drop = rng(b, (DROP1, BREAK), (DROP2, OUTRO))
    lastbar = b in (BUILD1 + 7, BUILD2 + 3)                          # the bar of silence before each drop
    if rng(b, (INTRO, BUILD1 + 6), (DROP1, BREAK), (DROP2, END)) :
        for k in range(4): S['kick'].append((t + k, .25, 36, 115)); kicks.append(t + k)
        if drop and c == 3: S['kick'].append((t + 3.5, .2, 36, 100)); kicks.append(t + 3.5)
    if rng(b, (4, BUILD1 + 4), (DROP1, BREAK), (DROP2, OUTRO)):
        for k in (1, 3): S['clap'].append((t + k, .2, 60, 110))
    if rng(b, (INTRO, BUILD1 + 6), (DROP1, BREAK), (DROP2, END)):
        for k in range(16):
            if k % 4 != 2: S['hat'].append((t + k * .25, .1, 72, 96 if k % 4 == 0 else 60))
    if rng(b, (GROOVE, BUILD1 + 6), (DROP1, BREAK), (DROP2, OUTRO)):
        for k in range(4): S['ohat'].append((t + k + .5, .3, 72, 100))
    if rng(b, (GROOVE, BUILD1 + 4), (DROP1, BREAK), (DROP2, OUTRO)):
        for k in range(4):
            S['bass'].append((t + k + .5, .3, ROOT[c], 110))
            if drop: S['bass'].append((t + k + .75, .2, ROOT[c] + (12 if k == 3 else 0), 90))
    if rng(b, (INTRO, BUILD1 + 7), (DROP1, BREAK), (BREAK, BUILD2 + 3), (DROP2, END)):
        for bt, ln, n in RIFF[c]: S['lead'].append((t + bt, ln, n, 105))
    if rng(b, (DROP2 + 8, OUTRO)):
        for bt, ln, n in RIFF2[c]: S['lead2'].append((t + bt, ln, n, 100))
    if drop:
        for bt in (0, .75, 1.5, 3):
            for n in CHORD[c]: S['stab'].append((t + bt, .3 if bt != 3 else .45, n, 105 if bt == 0 else 92))
    if rng(b, (BUILD1, BUILD1 + 7)) or rng(b, (BREAK, BUILD2 + 3)):   # long chords under the builds and the break
        for n in CHORD[c]: S['stab'].append((t, 3.6, n, 70))
    if rng(b, (BUILD1, BUILD1 + 8), (BUILD2, BUILD2 + 4)) and not lastbar:
        for k in (1, 3): S['hey'].append((t + k, .4, 65, 110))
    if drop and c == 3: S['hey'].append((t + 3.5, .4, 72, 115))
    if drop and c == 1: S['hey'].append((t + 3, .4, 65, 100))
def roll(start, bars):                                              # snare roll: 8ths, 16ths, then 32nds, getting louder
    n = bars * 4; t = 0.0
    while t < n - 1e-6:
        f = t / n; step = .5 if f < .5 else .25 if f < .8 else .125
        S['roll'].append((start * 4 + t, .1, 60 + int(f > .75) * int((f - .75) * 16), int(55 + 70 * f))); t += step
roll(BUILD1 + 4, 3); roll(BUILD2, 3)
for start, bars in ((BUILD1, 7), (BUILD2 - 2, 5), (DROP2 - 0 + 12, 4)):
    S['riser'].append((start * 4, bars * 4, 60, 100)); EXTRA['riser'].append('ramp %d %d macro1 0 1' % (start * 4, (start + bars) * 4))
for b in (DROP1, DROP2, BREAK, END): S['impact'].append((b * 4, 6, 41, 115))
for b in (BUILD1 + 4, BUILD2 + 1): S['siren'].append((b * 4, 11.5 if b == BUILD1 + 4 else 7.5, 77, 100))
for b in (DROP2, DROP2 + 8): S['siren'].append((b * 4 + 12, 3.8, 84, 90))
# "everybody stop" bars: the riff alone, pitch falling into the drop
for b in (BUILD1 + 7, BUILD2 + 3):
    t = b * 4
    for k in range(6): S['lead'].append((t + k * .5, .3, 77, 110))
    S['lead'].append((t + 3, .9, 77, 115)); EXTRA['lead'] += ['bendramp %.2f %.2f 0 -1' % (t + 3.1, t + 3.9), 'bend %d 0' % (t + 4)]
EXTRA['lead'] += ['param bend 12', 'ramp 0 32 macro1 0.85 0', 'set %d macro1 0.6' % (BREAK * 4), 'ramp %d %d macro1 0.6 0' % (BREAK * 4, (BUILD2 + 3) * 4),
                  'ramp %d %d macro1 0 0.9' % (OUTRO * 4, END * 4)]
PRE = dict(kick='Stomp Kick', clap='Party Clap', hat='Modern Hat', ohat='Open Hat', bass='Dirty Electro Bass', lead='Party Lead', lead2='Party Lead', stab='Party Stab',
           hey='Hey Stab', siren='Party Siren', riser='Noise Riser', impact='Drop Impact', roll='Party Clap')
for k, notes in S.items():
    with open('scores/%s.score' % k, 'w') as f:
        f.write('bpm %d\npreset %s\nlength %d\n' % (BPM, PRE[k], LEN))
        for e in EXTRA[k]: f.write(e + '\n')
        for bt, ln, n, v in sorted(notes): f.write('note %.4f %.4f %d %d\n' % (bt, ln, n, v))
json.dump({'bpm': BPM, 'total': LEN, 'kicks': sorted(set(kicks)),
           'sec': dict(intro=[0, 32], groove=[32, 64], build=[64, 96], drop1=[96, 160], brk=[160, 192], drop2=[192, 256], outro=[256, 272])}, open('meta.json', 'w'))
print({k: len(v) for k, v in S.items()})
