# Remix of the Bittern drop with all five plug-ins: 140 BPM, F minor, 52 bars.
# Drops on i-IV-V (Fm - Bb - C), intro, break and outro on ii-V-I (G half-diminished - C7(b9) - Fm9).
import json, os
BPM = 140.0; BARS = 52
F2, G2, Ab2, A2, Bb2, B2, C3, Db3, D3, Eb3, E3, F3 = 41, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53
Eb2, E2, Gb2 = 39, 40, 42
F4, G4, Ab4, Bb4, C5, Db5, D5, Eb5, E5, F5, G5 = 65, 67, 68, 70, 72, 73, 74, 75, 76, 77, 79
E4, Eb4 = 64, 63
# which tool plays each part: (tool, preset or factory index, extra score lines)
PARTS = {
    # Bittern (bass), new presets
    'sub': ('bass', 'Clean Sub', []), 'yoi': ('bass', 'Yoi Yoi', []), 'bear': ('bass', 'Bear Growl', []), 'chain': ('bass', 'Chain Saw', []),
    'riddim': ('bass', 'Riddim One', []), 'twob': ('bass', 'Triplet Wob', []), 'donk': ('bass', 'Donk Hit', []), 'neuro': ('bass', 'Neuro Spine', []),
    'hoover': ('bass', 'Hoover Stab', []), 'laser': ('bass', 'Laser Drop', []), 'glide': ('bass', 'Trap Glide', []), 'talk': ('bass', 'Talk Box', []),
    'howler': ('bass', 'Howler', []), 'rattle': ('bass', 'Rattle', []), 'synapse': ('bass', 'Synapse', []), 'zap': ('bass', 'Space Zap', []),
    'walk': ('bass', 'Velvet Low', []), 'thumb': ('bass', 'Thumb Bass', []),
    # Skweepy Cheep (keys and stabs)
    'rhodes': ('cheep', 107, ['param poly 1']), 'dx': ('cheep', 82, ['param poly 1']), 'cstab': ('cheep', 199, ['param poly 1']), 'brass': ('cheep', 74, ['param poly 1']),
    # Kiwibird (pads, stabs, arp, lead)
    'pad': ('kiwi', 'Heaven Pad', []), 'aurora': ('kiwi', 'Aurora', []), 'rave': ('kiwi', 'Rave Stab', []), 'sky': ('kiwi', 'Sky Chords', []),
    'arp': ('kiwi', 'Kiwi Arp', []), 'saw': ('kiwi', 'Festival Supersaw', []),
    # Mockingbird (voices and leads)
    'wind': ('hyb', 'Wind Lead', []), 'bvoice': ('hyb', 'Brass Voice', []), 'pvoice': ('hyb', 'Plucked Voice', []),
}
ev = []; stops = []; glitch = []; tapes = []
def n(v, bar, beat, ln, note, vel=108): ev.append((v, 4.0 * bar + beat, ln, note, vel))
def chord(v, bar, beat, ln, notes, vel=90, up=0):
    for x in notes: n(v, bar, beat, ln, x + up, vel)
def stop(bar, b0, b1): stops.append((4.0 * bar + b0, 4.0 * bar + b1))
def wp(bar, beat, ln, stutter, **moves): glitch.append({'at': 4.0 * bar + beat, 'len': ln, 'stutter': stutter, **moves})
def tape(bar, beat, ln): tapes.append((4.0 * bar + beat, ln))
SW = 0.035

VO = {'G0': [55, 58, 61, 65], 'C7': [52, 58, 61, 67], 'Fm9': [56, 60, 63, 67], 'Fm': [53, 56, 60, 65], 'Bb': [53, 58, 62, 65], 'C': [52, 55, 60, 64]}
ROOT = {'Fm': (F2, Ab2, C3), 'Bb': (Bb2, D3, F2), 'C': (C3, E2, G2)}       # root, third, fifth, all between 75 and 200 Hz
def drop_chord(bar): return ('Fm', 'Fm', 'Bb', 'C')[bar % 4]
def jazz_chord(bar):
    k = bar % 8
    return 'G0' if k < 2 else 'C7' if k < 4 else 'Fm9'

# ---- intro, bars 0-7: ii-V-I, Rhodes, pad, walking bass, a wind lead -------------------------------------------------------------
for bar in range(8):
    c = jazz_chord(bar)
    chord('rhodes', bar, 0, 1.4, VO[c], 72 + (bar % 2) * 6); chord('rhodes', bar, 2.5, 0.9, VO[c], 66)
for b0, b1, c in ((0, 2, 'G0'), (2, 4, 'C7'), (4, 8, 'Fm9')): chord('pad', b0, 0, 4.0 * (b1 - b0) - (0.5 if b1 == 8 else 0.1), [x - 12 for x in VO[c]], 58)
for bar, notes in ((0, (G2, Bb2)), (1, (Db3, B2)), (2, (C3, G2)), (3, (Bb2, E2)), (4, (F2, C3)), (5, (Ab2, G2)), (6, (F2, Eb2))):
    n('walk', bar, 0, 1.9, notes[0], 92); n('walk', bar, 2, 1.9, notes[1], 88)
n('walk', 7, 0, 3.4, F2, 96)
for x in ((4, 0, 1.5, G4), (4, 1.5, .5, Ab4), (4, 2, 2, C5), (5, 0, 1, Bb4), (5, 1, 1, Ab4), (5, 2, 1.5, G4), (5, 3.5, .5, F4),
          (6, 0, 1, Eb4), (6, 1, 1, F4), (6, 2, 2, G4), (7, 0, 3.4, C5)):
    n('wind', x[0], x[1], x[2], x[3], 96)
stop(7, 3.5, 4.0)

# ---- drop A, bars 8-23: i-IV-V, call and answer -----------------------------------------------------------------------------------
def sub_bar(bar, ln=4.0):
    r = ROOT[drop_chord(bar)][0]; n('sub', bar, 0, ln - 0.05, r, 100)
for bar in range(8, 24): sub_bar(bar, 3.5 if bar in (9, 15, 23) else 4.0)
# phrase 1
n('yoi', 8, 0, 1.5, F2, 118); n('donk', 8, 1.5, .25, F3, 116); n('chain', 8, 2, 1, F2, 114); n('bear', 8, 3, 1, Ab2, 114)
n('twob', 9, 0, 2, F2, 116); n('riddim', 9, 2, 1.4, C3, 116); stop(9, 3.5, 4.0)
n('hoover', 10, 0, 1, Bb2, 116); n('neuro', 10, 1, 1.5, Bb2, 114); n('donk', 10, 2.5, .25, D3 + 12, 116); n('yoi', 10, 3, 1, F2, 114)
n('chain', 11, 0, 1, C3, 116); n('bear', 11, 1, 1, G2, 114); n('twob', 11, 2, 1.4, C3, 114); n('laser', 11, 3.5, .5, C3, 118)
# phrase 2
n('neuro', 12, 0, 1, F2, 116); n('yoi', 12, 1, 1, Ab2, 114); n('donk', 12, 2, .25, C3 + 24, 116); n('donk', 12, 2.5, .25, Ab2 + 24, 110); n('riddim', 12, 3, 1, F2, 116)
n('bear', 13, 0, 1.5, F2, 116); n('chain', 13, 1.5, .5, F2, 112); n('talk', 13, 2, 2, C3, 114); wp(13, 3.0, 1.0, 4)
n('twob', 14, 0, 2, Bb2, 116); n('yoi', 14, 2, 1, D3, 114); n('hoover', 14, 3, 1, F2, 114)
n('riddim', 15, 0, 1, C3, 116); n('neuro', 15, 1, 1, G2, 114); n('chain', 15, 2, 1.4, C3, 116); stop(15, 3.5, 4.0)
# phrase 3: the locked groove, following the chords
def lock(bar, alt=False):
    r, t, f = ROOT[drop_chord(bar)]
    n('bear', bar, 0, .5, r, 120); n('bear', bar, .75 + SW, .25, r, 106); n('donk', bar, 1, .25, t + 12, 114)
    n('talk' if alt else 'yoi', bar, 1.5, 1, r, 116); n('zap', bar, 2.5, .25, f + 24, 106); n('chain', bar, 3, .5, f, 114); n('howler', bar, 3.5, .5, r, 114)
lock(16); lock(17, True); wp(17, 2.0, 1.0, 7, roll=0.7); lock(18); lock(19, True); wp(19, 3.0, 1.0, 2, pitch=12)
# phrase 4: the roll
n('twob', 20, 0, 2, F2, 118); n('glide', 20, 2, .5, Ab2, 116); n('glide', 20, 2.5, .5, F2, 112); n('rattle', 20, 3, 1, F2, 116)
n('neuro', 21, 0, 1.5, C3, 116); n('donk', 21, 1.5, .25, F3, 114); n('bear', 21, 2, 1, Ab2, 114); n('howler', 21, 3, 1, F2, 114); wp(21, 3.5, 0.5, 4, reverse=1.0)
n('hoover', 22, 0, 1, Bb2, 118); n('twob', 22, 1, 2, Bb2, 116); n('rattle', 22, 3, 1, F2, 116)
n('chain', 23, 0, 1, C3, 118); n('glide', 23, 1, .5, G2, 114); n('glide', 23, 1.5, .5, C3, 114); n('laser', 23, 2, 1.4, C3, 118); wp(23, 2.0, 1.5, 5)
stop(23, 3.5, 4.0)
# chords over drop A: Kiwibird stabs on every chord change, Skweepy stabs answering on the IV and V, a Mockingbird hook
for bar in range(8, 24):
    c = drop_chord(bar)
    if bar % 4 in (0, 2, 3): chord('rave', bar, 0, .3, VO[c], 92, 12)
    if c in ('Bb', 'C'): chord('cstab', bar, 2.5, .3, VO[c], 88, 12)
    if bar >= 16 and bar < 20: chord('cstab', bar, 1.5 + SW, .2, VO[c], 78, 12)
for x in ((12, 2.5, .5, C5), (13, 2.5, .5, Ab4), (14, 2.5, .5, D5), (15, 2.5, .5, E5), (20, 1, .5, F5), (21, 1, .5, Eb5), (22, 1, .5, F5), (22, 1.5, .5, D5), (23, 1, .5, E5)):
    n('pvoice', *x, 104)

# ---- break, bars 24-31: ii-V-I again, electric piano, arp, brass voice lead, a plucked walking bass --------------------------------
for bar in range(24, 32):
    c = jazz_chord(bar)
    chord('dx', bar, 0, .7, VO[c], 80); chord('dx', bar, 1.5, 1.0, VO[c], 74)
    if bar % 2 == 1 and bar < 31: chord('dx', bar, 3.5, .6, VO[jazz_chord(bar + 1)], 70)
for b0, b1, c in ((24, 26, 'G0'), (26, 28, 'C7'), (28, 32, 'Fm9')): chord('aurora', b0, 0, 4.0 * (b1 - b0) - (0.5 if b1 == 32 else 0.1), [x - 12 for x in VO[c]], 56)
for bar in range(24, 30):
    tones = sorted(VO[jazz_chord(bar)]); seq = tones + [t + 12 for t in tones]
    order = seq if bar % 2 == 0 else seq[::-1]
    for i in range(8): n('arp', bar, i * 0.5 + (SW if i % 2 else 0), .4, order[i] + 12, 70 + (8 if i % 2 == 0 else 0))
WALK = {24: (G2, Bb2, Db3, C3), 25: (F2, G2, Bb2, B2), 26: (C3, G2, E2, G2), 27: (Bb2, A2, Ab2, G2), 28: (F2, Ab2, C3, Eb3), 29: (F2, G2, Ab2, A2)}
for bar, notes in WALK.items():
    for i, x in enumerate(notes): n('thumb', bar, i, .9, x, 100 - 6 * (i % 2))
n('thumb', 30, 0, 1.9, F2, 104); n('thumb', 30, 2, 1.9, C3, 98); n('thumb', 31, 0, 3.4, F2, 104)
for x in ((24, 0, 1, F5), (24, 1, 1, Db5), (24, 2, 2, Bb4), (25, 0, 1.5, Ab4), (25, 1.5, .5, G4), (25, 2, 2, F4),
          (26, 0, 1, E4), (26, 1, 1, G4), (26, 2, 1, Bb4), (26, 3, 1, Db5), (27, 0, 2, C5), (27, 2, 1, Bb4), (27, 3, 1, G4),
          (28, 0, 3, Ab4), (28, 3, 1, G4), (29, 0, 2, F4), (29, 2, 2, C5), (30, 0, 3.9, Eb5), (31, 0, 3.4, F5)):
    n('bvoice', *x, 100)
stop(31, 3.5, 4.0)

# ---- drop B, bars 32-47: i-IV-V, heavier, Woodpecker on the drums and bass, a supersaw hook in the second half --------------------
for bar in range(32, 48): sub_bar(bar, 3.5 if bar in (35, 39, 47) else 4.0)
def riddim_bar(bar, alt=False):
    r, t, f = ROOT[drop_chord(bar)]
    n('riddim', bar, 0, 1, r, 120); n('riddim', bar, 1.5, .5, r, 112); n('chain', bar, 2, 1, f, 116); n('donk', bar, 3, .25, t + 12, 114)
    n('talk' if alt else 'yoi', bar, 3.25, .75, r, 116)
riddim_bar(32); riddim_bar(33, True); wp(33, 2.0, 2.0, 7, roll=1.0); riddim_bar(34); riddim_bar(35, True); wp(35, 3.0, 0.5, 2); tape(35, 3.5, .5)
n('neuro', 36, 0, 2, F2, 118); n('glide', 36, 2, .5, Ab2, 116); n('glide', 36, 2.5, .5, F2, 112); n('rattle', 36, 3, 1, F2, 116)
n('howler', 37, 0, 1.5, C3, 116); n('chain', 37, 1.5, 1.4, F2, 114); n('donk', 37, 3, .25, C3 + 24, 114); n('donk', 37, 3.5, .25, Ab2 + 24, 110); wp(37, 3.0, 1.0, 3, pitch=-12)
n('bear', 38, 0, 1, Bb2, 118); n('twob', 38, 1, 2, Bb2, 116); n('yoi', 38, 3, 1, F2, 114)
n('synapse', 39, 0, 2, C3, 118); n('laser', 39, 2, 1.4, C3, 118); wp(39, 2.0, 1.5, 10, roll=0.8, pitch=7); stop(39, 3.5, 4.0)
def lock2(bar):
    r, t, f = ROOT[drop_chord(bar)]
    n('riddim', bar, 0, .5, r, 120); n('riddim', bar, .75 + SW, .25, r, 106); n('neuro', bar, 1.5, 1, r, 116); n('donk', bar, 2.5 + SW, .25, t + 12, 112); n('bear', bar, 3, .5, f, 116)
for bar in range(40, 44): lock2(bar)
wp(41, 3.0, 1.0, 4, reverse=0.5); wp(43, 3.0, 1.0, 1); glitch.append({'at': 4.0 * 43, 'len': 4.0, 'module': 'crush'})
n('twob', 44, 0, 2, F2, 118); n('chain', 44, 2, 1, Ab2, 116); n('rattle', 44, 3, 1, F2, 116)
n('yoi', 45, 0, 1, C3, 118); n('howler', 45, 1, 1, F2, 116); n('glide', 45, 2, .5, Ab2, 116); n('glide', 45, 2.5, .5, Bb2, 114); wp(45, 2.0, 2.0, 6)
n('hoover', 46, 0, 1, Bb2, 118); n('neuro', 46, 1, 1, D3, 116); n('riddim', 46, 2, 2, Bb2, 118)
n('chain', 47, 0, 1, C3, 118); n('bear', 47, 1, 1, G2, 116); n('laser', 47, 2, 1.4, C3, 118); wp(47, 3.0, 0.5, 2, pitch=-24); stop(47, 3.5, 4.0)
for bar in range(32, 48):
    c = drop_chord(bar)
    if bar % 4 in (0, 2, 3): chord('sky', bar, 0, .35, VO[c], 90, 12)
    if c in ('Bb', 'C'): chord('brass', bar, 2.5, .35, VO[c], 92)
for x in ((40, 0, 1, C5), (40, 1, .5, Ab4), (40, 1.5, .5, C5), (40, 2, 2, F5), (41, 0, 1, Eb5), (41, 1, 1, C5), (41, 2, 1.9, Ab4),
          (42, 0, 1, D5), (42, 1, 1, F5), (42, 2, 1.9, Bb4), (43, 0, 1, E5), (43, 1, 1, G5), (43, 2, 1.4, C5),
          (44, 0, 2, F5), (44, 2, 1, Eb5), (44, 3, 1, C5), (45, 0, 3, Ab4), (45, 3, 1, G4), (46, 0, 1, F4), (46, 1, 1, Bb4), (46, 2, 1.9, D5),
          (47, 0, 2, E5), (47, 2, 1, G4), (47, 3, .5, C5)):
    n('saw', *x, 100)

# ---- outro, bars 48-51: ii-V-i, and a tape stop to finish --------------------------------------------------------------------------
for bar, c in ((48, 'G0'), (49, 'C7'), (50, 'Fm9')):
    chord('rhodes', bar, 0, 3.9 if bar < 50 else 7.5, VO[c], 76)
for b0, ln, c in ((48, 3.9, 'G0'), (49, 3.9, 'C7'), (50, 7.5, 'Fm9')): chord('pad', b0, 0, ln, [x - 12 for x in VO[c]], 60)
n('walk', 48, 0, 3.9, G2, 96); n('walk', 49, 0, 3.9, C3, 96); n('walk', 50, 0, 7.5, F2, 96)
for x in ((48, 0, 2, F5), (48, 2, 2, Db5), (49, 0, 2, E5), (49, 2, 2, Bb4), (50, 0, 7.5, C5)): n('wind', *x, 92)
tape(51, 2.0, 2.0)

# ---- drums (sampled) ------------------------------------------------------------------------------------------------------------
D = {k: [] for k in ('kick', 'snare', 'ghost', 'hat', 'ohat', 'tick', 'crash', 'boom', 'roll', 'clap', 'snap')}
def d(k, bar, beat, g=1.0): D[k].append([4.0 * bar + beat, g])
for bar in range(8):                                             # intro: hats, a snap on the half-time backbeat, kicks from bar 2
    for i in range(8): d('hat', bar, i * .5 + (SW if i % 2 else 0), .55 if i % 2 else .7)
    d('snap', bar, 2, .8)
    if 2 <= bar < 6: d('kick', bar, 0, .75); d('kick', bar, 2.5 + SW, .6)
    if bar < 6: d('tick', bar, 3.5, .6)
for i in range(8): d('roll', 6, i * .5, .35 + .03 * i)
for i in range(12): d('roll', 7, i * .25, .5 + .03 * i)
for i in range(4): d('roll', 7, 3.0 + i * .125, .85)
def drop_drums(bar, var):
    d('kick', bar, 0, 1.0); d('snare', bar, 2, 1.0); d('clap', bar, 2, .7)
    if var == 0: d('kick', bar, 1.5, .85); d('kick', bar, 2.75 + SW, .8)
    elif var == 1: d('kick', bar, .75 + SW, .85); d('kick', bar, 3.5, .85)
    elif var == 2: d('kick', bar, 1.5, .85); d('kick', bar, 1.75 + SW, .8); d('kick', bar, 3.25 + SW, .8)
    else: d('kick', bar, .5, .85); d('kick', bar, 3.0, .85); d('ghost', bar, 3.75, .7)
    for i in range(8): d('hat', bar, i * .5 + (SW if i % 2 else 0), .8 if i % 2 == 0 else .6)
    d('ohat', bar, 1.5, .7); d('ghost', bar, 1.25 + SW, .55); d('ghost', bar, 3.25 + SW, .6)
for bar in list(range(8, 24)) + list(range(32, 48)): drop_drums(bar, bar % 4)
for bar in (8, 16, 32, 40): d('crash', bar, 0, 1.0); d('boom', bar, 0, 1.0)
for bar in (12, 20, 36, 44): d('crash', bar, 0, .7)
for bar in range(24, 32):                                        # break: half time, open and swung
    d('kick', bar, 0, .85); d('snare', bar, 2, .75)
    if bar % 2: d('kick', bar, 2.75 + SW, .65)
    for i in range(8): d('hat', bar, i * .5 + (SW if i % 2 else 0), .5 if i % 2 else .65)
    d('ohat', bar, 3.5, .45); d('ghost', bar, 1.25 + SW, .4)
d('crash', 24, 0, .8)
for i in range(16): d('roll', 31, i * .1875 if i < 16 else 0, .4 + .035 * i)
d('crash', 48, 0, .9); d('boom', 48, 0, .7)
for bar in (48, 49):
    for i in range(8): d('hat', bar, i * .5 + (SW if i % 2 else 0), .45)
    d('snap', bar, 2, .6)
d('crash', 50, 0, .6)
# a stop silences everything except the pads, keys and leads that ring through it; drum hits inside a stop are dropped
for k in D: D[k] = [h for h in D[k] if not any(a <= h[0] < b for a, b in stops)]

# ---- write the scores -------------------------------------------------------------------------------------------------------------
tools = {}
for v, (tool, preset, extra) in PARTS.items():
    notes = sorted([e for e in ev if e[0] == v], key=lambda e: e[1])
    if not notes: continue
    lines = ['bpm %g' % BPM]
    lines.append('factory %d' % preset if tool == 'cheep' else 'preset %s' % preset)
    lines += extra
    end = 0.0
    for _, b, ln, note, vel in notes:
        lines.append('note %.4f %.4f %d %d' % (b, ln, note, vel)); end = max(end, b + ln)
    lines.append('length %.2f' % (end + 6.0))
    open('scores/%s.score' % v, 'w').write('\n'.join(lines) + '\n'); tools[v] = tool
json.dump({'bpm': BPM, 'bars': BARS, 'stops': stops, 'glitch': glitch, 'tapes': tapes, 'drums': D, 'tools': tools,
           'notes': [[e[0], e[1], e[2], e[3]] for e in ev]}, open('meta.json', 'w'))
print(len(tools), 'parts;', len(ev), 'notes;', len(glitch), 'woodpecker moves;', len(stops), 'stops')
