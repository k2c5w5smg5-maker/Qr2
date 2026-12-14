# Quick electro-house demo: Kiwibird (wavetable) and Skweepy Cheep together. 128 BPM, A minor: Am F C G.
# Intro 8 bars, build 8, drop 16, short tail. Cheep plays the supersaw lead, the acid line and stabs; Kiwibird the rest.
import json
BPM = 128; BARS = 34; TOTAL = BARS * 4
parts = {}
def part(name, synth, preset, *params):
    head = ['bpm %d' % BPM] + (['preset %s' % preset] if synth == 'kiwi' else ['factory %d' % preset]) + ['param %s %s' % p for p in params]
    parts[name] = {'synth': synth, 'head': head, 'ev': [], 'notes': []}
def note(n, b, l, m, v=100): parts[n]['ev'].append('note %.4f %.4f %d %d' % (b, l, m, max(1, min(127, int(v))))); parts[n]['notes'].append(b)
def ramp(n, b0, b1, pid, v0, v1): parts[n]['ev'].append('ramp %.4f %.4f %s %.4f %.4f' % (b0, b1, pid, v0, v1))
def setp(n, b, pid, v): parts[n]['ev'].append('set %.4f %s %.4f' % (b, pid, v))
B = lambda bar, beat=0: bar * 4 + beat
PROG = [(57, [57, 60, 64, 69]), (53, [57, 60, 65, 69]), (60, [55, 60, 64, 67]), (55, [55, 59, 62, 67])]     # root (A3 F3 C4 G3: the bass osc adds the octave below), chord
# Kiwibird
part('arp', 'kiwi', 'Kiwi Arp', ('delay_time', 351.6)); part('bass', 'kiwi', 'Rolling Bass'); part('chords', 'kiwi', 'Sky Chords')
part('zap', 'kiwi', 'Laser Zap'); part('kick', 'kiwi', 'Wavetable Kick'); part('clap', 'kiwi', 'Wavetable Clap'); part('hat', 'kiwi', 'Wavetable Hat')
part('ohat', 'kiwi', 'Wavetable Hat', ('env1_dec', 220), ('env1_rel', 140)); part('riser', 'kiwi', 'Noise Riser'); part('impact', 'kiwi', 'Drop Impact')
part('crash', 'kiwi', 'Wavetable Hat', ('env1_dec', 1500), ('env1_rel', 900), ('f1_cut', 4500))
# Skweepy Cheep: its three new presets
CH = 197
part('lead', 'cheep', CH); part('acid', 'cheep', CH + 1); part('stab', 'cheep', CH + 2)
def chord_of(bar): return PROG[bar % 4]
ARP = [0, 2, 1, 3, 2, 1, 3, 2]                                    # an up-and-down pattern through the chord, sixteenths
for bar in range(0, 32):
    r, ch = chord_of(bar); tones = sorted(ch) + [ch[1] + 12]
    for i in range(16):
        if bar < 16 or i % 2 == 0 or bar >= 24:
            n = tones[ARP[i % 8]] + 12
            note('arp', B(bar, i * 0.25), 0.22, n, (96 if i % 4 == 0 else 74) - (10 if bar >= 16 else 0))
ramp('arp', 0, B(16), 'macro1', 0.0, 1.0); setp('arp', B(16) - 0.02, 'macro1', 0.5)
for bar in range(8, 16):                                           # the build: chords swell in
    r, ch = chord_of(bar)
    for n in ch: note('chords', B(bar), 3.9, n, 70 + (bar - 8) * 5)
for bar in range(0, 8):
    r, ch = chord_of(bar)
    for n in ch: note('chords', B(bar), 3.9, n, 60)
ramp('chords', 0, B(16), 'macro1', -0.6, 0.4)
# the drop: rolling off-beat bass, pumping chords, Cheep supersaw lead and acid line, stabs
for bar in range(16, 32):
    r, ch = chord_of(bar)
    for beat in range(4):
        note('bass', B(bar, beat + 0.5), 0.4, r, 112); note('bass', B(bar, beat + 0.75), 0.2, r, 92)
    for n in ch: note('chords', B(bar), 3.95, n, 92)
    for beat in (0.75, 2.75): [note('stab', B(bar, beat), 0.25, n + 12, 100) for n in ch[1:]]
for bar in range(8, 16):                                           # the build bass: quarters getting louder
    r, ch = chord_of(bar)
    for beat in range(4): note('bass', B(bar, beat), 0.5, r, 70 + (bar - 8) * 5)
LEAD = [  # (bar offset, beat, len, midi) over 4 bars, then answered
    (0, 0, 1.5, 76), (0, 1.5, 0.5, 74), (0, 2, 1, 72), (0, 3, 0.5, 71), (0, 3.5, 0.5, 72), (1, 0, 1.5, 72), (1, 1.5, 0.5, 69), (1, 2, 2, 72),
    (2, 0, 1, 79), (2, 1, 0.5, 76), (2, 1.5, 1, 72), (2, 2.5, 0.5, 76), (2, 3, 1, 79), (3, 0, 1.5, 81), (3, 1.5, 0.5, 79), (3, 2, 1, 74), (3, 3, 1, 71),
]
LEAD2 = LEAD[:12] + [(3, 0, 1.5, 84), (3, 1.5, 0.5, 83), (3, 2, 2, 81)]
for start, phrase in ((16, LEAD), (20, LEAD2), (24, LEAD), (28, LEAD2)):
    for (bo, bt, l, m) in phrase:
        note('lead', B(start + bo, bt), l * 0.95, m, 110)
        if start >= 24: note('lead', B(start + bo, bt), l * 0.95, m - 12, 90)       # an octave below on the repeat
ACID = [0, None, 12, 0, None, 0, 10, None, 0, 12, None, 7, 0, None, 3, 5]          # a sixteenth-note acid riff over each root
for bar in range(24, 32):
    r, ch = chord_of(bar)
    for i, s in enumerate(ACID):
        if s is not None: note('acid', B(bar, i * 0.25), 0.3 if i % 3 else 0.2, r + 12 + s, 104 if i % 4 == 0 else 86)
# drums
kicks = []
for bar in list(range(8, 14)) + list(range(16, 32)):
    for beat in range(4): note('kick', B(bar, beat), 0.3, 41, 122 if bar >= 16 else 104); kicks.append(B(bar, beat))
for bar in range(16, 32):
    for beat in (1, 3): note('clap', B(bar, beat), 0.25, 60, 112)
    for beat in range(4):
        note('ohat', B(bar, beat + 0.5), 0.3, 60, 100); note('hat', B(bar, beat + 0.25), 0.1, 60, 58); note('hat', B(bar, beat + 0.75), 0.1, 60, 66)
for i, bar in enumerate(range(12, 16)):                             # the clap roll
    step = [1, 0.5, 0.25, 0.125][i]
    for j in range(int((3.5 if bar == 15 else 4) / step)): note('clap', B(bar, j * step), step * 0.8, 60, 60 + i * 14 + j)
note('riser', B(8), 31.5, 57, 100); ramp('riser', B(8), B(15, 3.5), 'macro1', 0.0, 1.0)
for bar in (16, 24): note('crash', B(bar), 2, 60, 112); note('impact', B(bar), 3, 41, 118)
for bar in (19, 23, 27, 31): note('zap', B(bar, 3), 0.5, 79, 100)
note('zap', B(15, 3.5), 0.5, 84, 110)
# the tail: one last chord and hit
for n in PROG[0][1]: note('chords', B(32), 6, n, 80)
note('impact', B(32), 4, 41, 110); note('crash', B(32), 3, 60, 100); note('kick', B(32), 0.3, 41, 120); kicks.append(B(32))
for n, p in parts.items():
    open('scores/%s.score' % n, 'w').write('\n'.join(p['head'] + ['length %d' % TOTAL] + p['ev']) + '\n')
json.dump({'bpm': BPM, 'total': TOTAL, 'kicks': kicks, 'synth': {n: p['synth'] for n, p in parts.items()}}, open('meta.json', 'w'))
print(len(parts), 'parts')
