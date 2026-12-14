# Top-40 style EDM: Kiwibird + Skweepy Cheep. 124 BPM, F major, Dm Bb F C (vi IV I V).
# intro 4 | verse 8 | pre-chorus 4 | chorus drop 8 | breakdown 4 | final chorus 8 | outro 2
import json
BPM = 124; INTRO, VERSE, PRE, DROP, BRK, FIN, OUT = 0, 4, 12, 16, 24, 28, 36; BARS = 38; TOTAL = BARS * 4
parts = {}
def part(name, synth, preset, *params):
    parts[name] = {'head': ['bpm %d' % BPM] + (['preset %s' % preset] if synth == 'kiwi' else ['factory %d' % preset]) + ['param %s %s' % p for p in params], 'ev': []}
def note(n, b, l, m, v=100): parts[n]['ev'].append('note %.4f %.4f %d %d' % (b, l, m, max(1, min(127, int(v)))))
def ramp(n, b0, b1, pid, v0, v1): parts[n]['ev'].append('ramp %.4f %.4f %s %.4f %.4f' % (b0, b1, pid, v0, v1))
def setp(n, b, pid, v): parts[n]['ev'].append('set %.4f %s %.4f' % (b, pid, v))
B = lambda bar, beat=0: bar * 4 + beat
DM, BB, F, C = (50, [62, 65, 69, 74]), (46, [62, 65, 70, 74]), (41, [60, 65, 69, 72]), (48, [60, 64, 67, 72])
PROG = [DM, BB, F, C]
PRE_PROG = [BB, C, DM, C]
def chord_at(bar): return PRE_PROG[bar - PRE] if PRE <= bar < DROP else PROG[bar % 4]
part('vox', 'kiwi', 'Vocal Lead', ('reverb', 0.22), ('delay_on', 1), ('delay_time', 362.9), ('delay_mix', 0.16))
part('chop', 'kiwi', 'Vocal Chop', ('delay_time', 362.9))
part('pad', 'kiwi', 'Sky Chords'); part('sub', 'kiwi', 'Sub Drop'); part('bass', 'kiwi', 'Rolling Bass')
part('kick', 'kiwi', 'Wavetable Kick'); part('clap', 'kiwi', 'Wavetable Clap'); part('hat', 'kiwi', 'Wavetable Hat')
part('ohat', 'kiwi', 'Wavetable Hat', ('env1_dec', 220), ('env1_rel', 140)); part('riser', 'kiwi', 'Noise Riser'); part('impact', 'kiwi', 'Drop Impact')
part('crash', 'kiwi', 'Wavetable Hat', ('env1_dec', 1500), ('env1_rel', 900), ('f1_cut', 4500))
part('pluck', 'cheep', 200); part('saw', 'cheep', 197); part('stab', 'cheep', 199)
# ---- the tune ----
VERSE_MEL = [[(0.5, .5, 62), (1, .5, 65), (1.5, 1, 69), (2.5, .5, 67), (3, 1, 65)], [(0.5, .5, 62), (1, .5, 65), (1.5, 1.5, 67), (3, 1, 65)],
             [(0.5, .5, 60), (1, .5, 65), (1.5, 1, 69), (2.5, .5, 67), (3, 1, 65)], [(0, 2, 64)],
             [(0.5, .5, 62), (1, .5, 65), (1.5, 1, 69), (2.5, .5, 70), (3, 1, 69)], [(0.5, .5, 65), (1, .5, 67), (1.5, 1.5, 69), (3, 1, 67)],
             [(0.5, .5, 65), (1, .5, 69), (1.5, 1, 72), (2.5, .5, 70), (3, 1, 69)], [(0, 1, 64), (1, 1, 67), (2, 2, 72)]]
PRE_MEL = [[(i * .5, .5, n) for i, n in enumerate([65, 65, 67, 69, 69, 67, 65, 67])], [(i * .5, .5, n) for i, n in enumerate([67, 67, 69, 70, 70, 69, 67, 69])],
           [(i * .5, .5, n) for i, n in enumerate([69, 69, 70, 72, 72, 70, 69, 74])], [(0, 2, 72)]]
HOOK = [[(0, .5, 69), (.5, .5, 69), (1, .5, 72), (1.5, 1.5, 74), (3, .5, 72), (3.5, .5, 69)], [(0, 1, 70), (1, .5, 69), (1.5, .5, 67), (2, 2, 65)],
        [(0, .5, 69), (.5, .5, 69), (1, .5, 72), (1.5, 1.5, 77), (3, .5, 76), (3.5, .5, 74)], [(0, 1.5, 72), (1.5, .5, 74), (2, 2, 76)]]
HOOK2 = HOOK[:2] + [[(0, .5, 69), (.5, .5, 72), (1, .5, 74), (1.5, 1.5, 77), (3, 1, 79)], [(0, 2, 77), (2, 2, 72)]]
def sing(start, bars_mel, vel=104):
    for i, bar in enumerate(bars_mel):
        for (bt, l, n) in bar: note('vox', B(start + i, bt), l * 0.97, n, vel + (8 if l >= 1.5 else 0))
sing(VERSE, VERSE_MEL, 96); sing(PRE, PRE_MEL, 104); sing(BRK, HOOK, 96); sing(FIN, HOOK + HOOK2, 112)
# the drop hook: vocal chops (the hook, cut up and syncopated)
CHOPS = [[(0, 74), (.75, 72), (1.5, 74), (2, 77), (2.5, 74), (3, 72), (3.5, 69)], [(0, 74), (.75, 72), (1.5, 70), (2, 69), (2.5, 70), (3.25, 65)],
         [(0, 72), (.75, 72), (1.5, 74), (2, 77), (2.5, 76), (3, 74), (3.5, 72)], [(0, 76), (.75, 74), (1.5, 72), (2, 67), (2.5, 72), (3, 74), (3.5, 76)]]
for start in (DROP, DROP + 4, FIN + 4):
    for i, bar in enumerate(CHOPS):
        for (bt, n) in bar: note('chop', B(start + i, bt), 0.3, n, 112 if bt in (0, 2) else 96); note('chop', B(start + i, bt), 0.3, n - 12, 70)
for bar in range(INTRO, VERSE):                                   # the intro teases the chops, filtered
    for (bt, n) in CHOPS[bar % 4]: note('chop', B(bar, bt), 0.3, n, 80)
setp('chop', 0, 'macro1', -0.6); setp('chop', B(VERSE) - 0.05, 'macro1', 0.0)
# ---- harmony ----
for bar in range(INTRO, DROP):                                    # pop pluck chords: a dotted rhythm, louder through the pre-chorus
    r, ch = chord_at(bar)
    for bt in (0, 0.75, 1.5, 2.5, 3.0):
        for n in ch: note('pluck', B(bar, bt), 0.4, n, (78 if bar < PRE else 92) + (8 if bt == 0 else 0))
for bar in range(BRK, FIN):
    r, ch = chord_at(bar)
    for n in ch: note('pluck', B(bar), 1.8, n, 80); note('pluck', B(bar, 2.5), 1.0, n, 70)
for bar in list(range(PRE, DROP)) + list(range(BRK, FIN)):
    r, ch = chord_at(bar)
    for n in ch: note('pad', B(bar), 3.9, n - 12 if n > 70 else n, 64 + (bar - PRE) * 3 if bar < DROP else 66)
for start in (DROP, FIN):                                         # the chorus: wide supersaw chords on Skweepy Cheep, pumping pad on Kiwibird, stabs
    for bar in range(start, start + 8):
        r, ch = chord_at(bar)
        for n in ch: note('saw', B(bar), 3.9, n, 92); note('pad', B(bar), 3.9, n, 84)
        for bt in (1.5, 3.5): [note('stab', B(bar, bt), 0.25, n + 12, 92) for n in ch[1:]]
# ---- bass: root notes played an octave up; the bass oscillator sounds the root (87-147 Hz) ----
for bar in range(VERSE, DROP):
    r, ch = chord_at(bar); note('sub', B(bar), 3.8, r + 12, 80 if bar < PRE else 92)
for start in (DROP, FIN):
    for bar in range(start, start + 8):
        r, ch = chord_at(bar)
        note('sub', B(bar), 0.45, r + 12, 112)
        for bt in (0.5, 1.5, 2.5, 3.5): note('bass', B(bar, bt), 0.4, r + 12, 110)
        for bt in (1, 2, 3): note('sub', B(bar, bt), 0.4, r + 12, 96)
for bar in range(BRK, FIN): r, ch = chord_at(bar); note('sub', B(bar), 3.8, r + 12, 78)
# ---- drums ----
kicks = []
def kick(b, v): note('kick', b, 0.3, 41, v); kicks.append(b)
for bar in range(VERSE, PRE):                                     # verse: a soft kick on 1 and 3, finger-snap clap on 2 and 4
    kick(B(bar), 96); kick(B(bar, 2), 90); note('clap', B(bar, 1), .2, 60, 76); note('clap', B(bar, 3), .2, 60, 76)
    for bt in range(8): note('hat', B(bar, bt * .5), .1, 60, 60 if bt % 2 else 48)
for bar in range(PRE, DROP - 1):
    for bt in range(4): kick(B(bar, bt), 100)
for i, bar in enumerate(range(PRE, DROP)):                        # the clap roll into the drop, then a gap
    step = [1, .5, .25, .125][i]
    for j in range(int((3.0 if bar == DROP - 1 else 4) / step)): note('clap', B(bar, j * step), step * .8, 60, 64 + i * 12 + j)
for start in (DROP, FIN):
    for bar in range(start, start + 8):
        for bt in range(4):
            kick(B(bar, bt), 122); note('ohat', B(bar, bt + .5), .3, 60, 96)
            note('hat', B(bar, bt + .25), .1, 60, 54); note('hat', B(bar, bt + .75), .1, 60, 62)
        for bt in (1, 3): note('clap', B(bar, bt), .25, 60, 112)
    note('crash', B(start), 2, 60, 112); note('impact', B(start), 3, 41, 116)
note('riser', B(PRE), 15.0, 57, 100); ramp('riser', B(PRE), B(DROP - 1, 3), 'macro1', 0.0, 1.0)
note('riser', B(BRK + 2), 7.8, 57, 96); ramp('riser', B(BRK + 2), B(FIN - 1, 3.8), 'macro1', 0.1, 1.0)
for bar in range(BRK + 2, FIN):                                   # the breakdown brings a kick roll back in
    for bt in range(4 if bar == FIN - 1 else 2): kick(B(bar, bt * (1 if bar == FIN - 1 else 2)), 90)
# ---- outro ----
r, ch = DM
for n in ch: note('pluck', B(OUT), 3, n, 84); note('pad', B(OUT), 6, n, 70)
note('sub', B(OUT), 4, r + 12, 96); kick(B(OUT), 118); note('impact', B(OUT), 4, 41, 100); note('crash', B(OUT), 3, 60, 100)
note('vox', B(OUT), 3.5, 74, 100)
for n, p in parts.items(): open('scores/%s.score' % n, 'w').write('\n'.join(p['head'] + ['length %d' % TOTAL] + p['ev']) + '\n')
json.dump({'bpm': BPM, 'total': TOTAL, 'kicks': kicks, 'sec': {'intro': [0, VERSE], 'verse': [VERSE, PRE], 'pre': [PRE, DROP], 'drop': [DROP, BRK], 'break': [BRK, FIN], 'final': [FIN, OUT]}}, open('meta.json', 'w'))
print(len(parts), 'parts')
