import json
BPM = 124; LEN = 240
K, C, H, B, P, S = 59, 60, 61, 62, 63, 64   # factory indexes of the six Modern presets
bars = range(60)
def bar_in(b, *rs): return any(a <= b <= z for a, z in rs)
kick_bars = lambda b: bar_in(b, (0, 31), (40, 55))
clap_bars = lambda b: bar_in(b, (8, 31), (40, 55))
hat_bars  = lambda b: bar_in(b, (4, 31), (40, 55))
bass_bars = lambda b: bar_in(b, (4, 31), (40, 55))
pluck_bars= lambda b: bar_in(b, (16, 55))
chords_bars = lambda b: b >= 4
CH = [[57, 60, 64, 67], [53, 57, 60, 64], [60, 64, 67, 71], [55, 59, 62, 66]]   # Am7 Fmaj7 Cmaj7 G
BASS = [57, 53, 60, 55]
kicks = []
def write(name, idx, notes):
    with open('scores/%s.score' % name, 'w') as f:
        f.write('bpm %d\nfactory %d\nlength %d\n' % (BPM, idx, LEN))
        for beat, ln, m, v in notes: f.write('note %.4f %.4f %d %d\n' % (beat, ln, m, v))
kick, clap, hat, bass, pluck, chords = [], [], [], [], [], []
for b in bars:
    c = b % 4; t = b * 4
    if kick_bars(b):
        for k in range(4): kick.append((t + k, 0.2, 36, 110)); kicks.append(t + k)
    if clap_bars(b):
        for k in (1, 3): clap.append((t + k, 0.2, 60, 100))
    if hat_bars(b):
        for k in range(8): hat.append((t + k * 0.5 + 0.5, 0.15, 72, 70))
    if bass_bars(b):
        for k, o in ((0, 0), (0.75, 0), (1.5, 12), (2, 0), (2.75, 0), (3.5, 12)):
            bass.append((t + k, 0.4, BASS[c] + o, 100))
    if pluck_bars(b):
        for s in range(16):
            n = CH[c][s % 4] + 12 * ((s // 4) % 2)
            pluck.append((t + s * 0.25, 0.2, n, 80))
    if chords_bars(b):
        for n in CH[c]: chords.append((t, 3.8, n, 85))
write('kick', K, kick); write('clap', C, clap); write('hat', H, hat)
write('bass', B, bass); write('pluck', P, pluck); write('chords', S, chords)
json.dump({'bpm': BPM, 'total': LEN, 'kicks': sorted(set(kicks)), 'synth': {'all': 'kiwi'}}, open('meta.json', 'w'))
print('scores written; kicks', len(set(kicks)))
