# "Skweepy Flip": twelve different songs, one every ten seconds, cut hard into each other like turning a radio dial:
# 70s disco, modern trap, 80s synth-pop, 90s jungle, 70s funk, modern dubstep, 80s electro, 90s house, 70s prog waltz,
# modern future bass, 90s G-funk and 80s synthwave. Every pitched sound is a Skweepy Cheep factory preset (59 of them,
# four to eight per song); in the electro song the drums are factory presets too. Other drums: CC0 samples (mix.py).
# Every score sets Octave to 0 and the notes are written at the pitch they sound, so no bass ends up below the speakers.
import json, os
from presets import load          # presets.py, beside this file
D = os.path.dirname(os.path.abspath(__file__)); SC = os.path.join(D, 'scores')
PRESETS = load()
SECTIONS = []

class Sec:
    def __init__(s, name, era, bpm, bars, bpb=4, pump=0.0):
        s.name, s.era, s.bpm, s.bars, s.bpb, s.pump = name, era, bpm, bars, bpb, pump
        s.parts = {}; s.sets = {}; s.legato = set(); s.over = {}
        SECTIONS.append(s)
    def b(s, bar, beat=0.0): return bar * s.bpb + beat
    def ev(s, part, preset, role, st, ln, note, vel=100):
        p = s.parts.setdefault(part, dict(preset=preset, role=role, notes=[]))
        assert p['preset'] == preset, (part, preset)
        p['notes'].append((st, ln, int(note), int(max(1, min(127, vel)))))
    def setp(s, part, beat, pid, val): s.sets.setdefault(part, []).append((beat, pid, val))
    def param(s, part, **kw): s.over.setdefault(part, {}).update(kw)
    def chord(s, group, preset, role, st, ln, notes, vel=96, spread=0.008):
        for k, n in enumerate(notes): s.ev('%s%d' % (group, k), preset, role, st + spread * k, ln, n, vel - 2 * k)
    def seconds(s): return s.bars * s.bpb * 60.0 / s.bpm

VOW = [350, 800, 1600, 600, 2400, 420]

# ============ 1. 70s disco, 120 BPM, D minor: four on the floor ======================================================
s = Sec('disco', '70s', 120, 5, pump=3.0)
CH = [dict(r=38, t=3, v=(65, 69, 72)), dict(r=43, t=4, v=(65, 71, 74)), dict(r=36, t=4, v=(64, 67, 71)), dict(r=33, t=4, v=(64, 67, 73)), dict(r=38, t=3, v=(65, 69, 72))]
RIFF = [0, None, 0, 't', None, 0, None, 5, 7, None, None, 0, 't', None, 0, None]
for bar in range(4):
    c = CH[bar]
    for e in range(8): s.ev('bass', 'Funk Slap Bass', 'bass', s.b(bar, e * 0.5), 0.38, c['r'] + (12 if e % 2 else 0), 112 if e % 2 == 0 else 98)
    s.chord('str', 'Seventies Strings', 'pad', s.b(bar), 3.9, [n + 12 for n in c['v']], 88, 0.0)
    for i, o in enumerate(RIFF):
        if o is not None: s.ev('clav', 'Clavinet', 'arp', s.b(bar, i * 0.25), 0.2, c['r'] + 24 + (c['t'] if o == 't' else o), 108 if i % 4 == 0 else 92)
    for st, ln in [(0, .5), (1.5, .3), (3.5, .3)]: s.chord('wur', 'Wurly', 'chord', s.b(bar, st), ln, c['v'], 96)
LINE = {0: [(0, 3.9, 86)], 1: [(0, 1.5, 86), (1.5, .5, 84), (2, 1.9, 83)], 2: [(0, 1.9, 84), (2, .9, 83), (3, .9, 79)],
        3: [(0, 1.9, 81)] + [(2 + .25 * i, .24, n) for i, n in enumerate([81, 83, 85, 86, 88, 89, 91, 93])]}
for bar, notes in LINE.items():
    for st, ln, n in notes: s.ev('strl', 'Seventies Strings', 'lead', s.b(bar, st), ln, n, 104)
s.param('strl', ampAttack=25, ampRelease=120)
for bar, hits in {1: [(2.5, .25), (3, .6)], 3: [(0, .25), (0.75, .25), (1.5, .6)]}.items():
    for st, ln in hits: s.chord('brs', 'Brass Section', 'stab', s.b(bar, st), ln, [CH[bar]['v'][1] + 12, CH[bar]['v'][2] + 12], 108)
for st, ln in [(0, .4), (0.75, .25), (1.5, .9)]:                       # bar 5: three hits together, then the drums fill
    c = CH[4]
    s.ev('bass', 'Funk Slap Bass', 'bass', s.b(4, st), ln, c['r'], 116)
    s.chord('wur', 'Wurly', 'chord', s.b(4, st), ln, c['v'], 104)
    s.chord('brs', 'Brass Section', 'stab', s.b(4, st), ln, [c['v'][1] + 12, c['v'][2] + 12], 112)
    s.ev('strl', 'Seventies Strings', 'lead', s.b(4, st), ln, 86, 110)
    s.ev('clav', 'Clavinet', 'arp', s.b(4, st), min(ln, .3), 62, 110)

# ============ 2. modern trap, 140 BPM half-time, A minor ==============================================================
s = Sec('trap', 'modern', 140, 6)
R808 = [33, 33, 41, 41, 38, 40]
BELL = [[(0, .5, 76), (0.75, .5, 72), (1.5, .5, 69), (2.5, .5, 71), (3, .9, 72)], [(0, .5, 76), (0.75, .5, 72), (1.5, .5, 69), (2.5, .5, 79), (3, .9, 76)],
        [(0, .5, 77), (0.75, .5, 72), (1.5, .5, 69), (2.5, .5, 72), (3, .9, 69)], [(0, .5, 77), (0.75, .5, 72), (1.5, .5, 69), (2.5, .5, 81), (3, .9, 77)],
        [(0, .5, 77), (0.75, .5, 74), (1.5, .5, 69), (2.5, .5, 74), (3, .9, 76)], [(0, .5, 76), (0.75, .5, 71), (1.5, .5, 68), (2.5, .5, 71), (3, .9, 80)]]
PADS = [(57, 60, 64), (57, 60, 64), (57, 60, 65), (57, 60, 65), (57, 62, 65), (56, 59, 64)]
for bar in range(6):
    r = R808[bar]
    for st, ln, n in [(0, 1.3, r), (1.5, .45, r), (2.25, .7, r + 12 if bar % 2 else r), (3.25, .55, r)]: s.ev('808', 'Trap 808', 'sub', s.b(bar, st), ln, n, 118)
    if bar % 2 == 1 and bar < 5: s.ev('808', 'Trap 808', 'sub', s.b(bar, 3.6), 0.5, R808[bar + 1], 118)     # slides into the next root
    for st, ln, n in BELL[bar]: s.ev('bell', 'FM Bell', 'lead', s.b(bar, st), ln, n, 100)
    s.chord('ooh', 'Choir Ooh', 'pad', s.b(bar), 3.95, PADS[bar], 88, 0.0)
s.legato.add('808')
for bar, notes in {2: [(2, .5, 84), (2.5, .5, 81), (3, .9, 77)], 3: [(1, .5, 81), (1.5, .5, 84), (2, 1.9, 89)], 5: [(0, .75, 88), (1, .5, 83), (1.5, 2.4, 80)]}.items():
    for st, ln, n in notes: s.ev('whistle', 'Whistle', 'arp', s.b(bar, st), ln, n, 100)

# ============ 3. 80s synth-pop, 118 BPM, A major: four on the floor, gated snare ====================================
s = Sec('synthpop', '80s', 118, 5, pump=2.0)
CH = [dict(r=45, v=(57, 61, 64)), dict(r=42, v=(57, 61, 66)), dict(r=50, v=(57, 62, 66)), dict(r=52, v=(56, 59, 64)), dict(r=45, v=(57, 61, 64))]
LEAD = {0: [(0, 1, 76), (1, .5, 73), (1.5, 1.5, 69), (3, .5, 71), (3.5, .5, 73)], 1: [(0, 1.5, 73), (1.5, .5, 69), (2, 2, 66)],
        2: [(0, 1, 74), (1, .5, 78), (1.5, 1.5, 81), (3, .5, 78), (3.5, .5, 74)], 3: [(0, 1.5, 76), (1.5, .5, 80), (2, 2, 83)], 4: [(0, 1, 81), (1, .5, 85), (1.5, 2.5, 88)]}
for bar in range(5):
    c = CH[bar]
    for e in range(8): s.ev('bass', 'Synth Pop Bass', 'bass', s.b(bar, e * 0.5), 0.4, c['r'] + (12 if e % 2 else 0), 110 if e % 2 == 0 else 96)
    s.chord('juno', 'Juno Pad', 'pad', s.b(bar), 3.95, c['v'], 88, 0.0)
    tones = [n + 12 for n in c['v']] + [n + 24 for n in c['v']]
    for i in range(16): s.ev('chime', 'FM Chime', 'arp', s.b(bar, i * 0.25), 0.22, tones[[0, 1, 2, 3, 4, 5, 4, 3, 2, 1, 0, 1, 2, 3, 4, 5][i]], 86 if i % 4 else 98)
    for st, ln in [(0, .45), (1.5, .4), (2.5, .9)]: s.chord('jump', 'Jump Brass', 'stab', s.b(bar, st), ln, [n + 12 for n in c['v']], 104)
    for st, ln, n in LEAD[bar]: s.ev('lead', 'Sync Lead', 'lead', s.b(bar, st), ln - 0.05, n, 106)

# ============ 4. 90s jungle, 168 BPM, E minor: breakbeat ==============================================================
s = Sec('jungle', '90s', 168, 7)
CH = [dict(r=40, v=(55, 59, 62, 66)), dict(r=40, v=(55, 59, 62, 66)), dict(r=36, v=(55, 59, 60, 64)), dict(r=36, v=(55, 59, 60, 64)),
      dict(r=33, v=(55, 57, 60, 64)), dict(r=35, v=(54, 57, 59, 63)), dict(r=40, v=(55, 59, 62, 66))]
for bar in range(7):
    c = CH[bar]; r = c['r']
    notes = [(0, 2.4, r), (2.5, 1.4, r)] if bar % 2 == 0 else [(0, 1.4, r), (1.5, .9, r + 12), (2.5, 1.4, r)]
    for st, ln, n in notes: s.ev('reese', 'Reese Bass', 'bass', s.b(bar, st), ln, n, 112)
    for st, ln in [(0, 2.3), (2.5, 1.3)]: s.chord('rhodes', 'Rhodes Mk1', 'chord', s.b(bar, st), ln, c['v'], 92)
for bar, notes in {1: [(0, .7, 64), (0.75, .7, 64), (1.5, 1.4, 67)], 3: [(0, .7, 64), (0.75, .7, 67), (1.5, 1.4, 72)], 5: [(0, .7, 63), (0.75, .7, 66), (1.5, 2.4, 71)]}.items():
    for st, ln, n in notes: s.ev('hoover', 'Hoover', 'stab', s.b(bar, st), ln, n, 108)
s.ev('siren', 'Siren', 'fx', s.b(0), 7.5, 76, 84); s.ev('siren', 'Siren', 'fx', s.b(6), 3.9, 79, 96)

# ============ 5. 70s funk, 100 BPM, E9 ==================================================================================
s = Sec('funk', '70s', 100, 4)
LINE = [(0, .4, 0), (0.75, .2, 0), (1, .2, 12), (1.5, .4, 7), (2, .2, 10), (2.25, .2, 12), (3, .4, 0), (3.5, .2, 3), (3.75, .2, 4)]
for bar, root in enumerate([52, 52, 57]):
    for st, ln, iv in LINE: s.ev('bass', 'Minimoog Bass', 'bass', s.b(bar, st), ln, root + iv, 112 if st in (0, 3) else 100)
for st, ln, n in [(0, .4, 59), (0.75, .2, 59), (1, .2, 71), (1.5, .4, 66), (2, .2, 67), (2.25, .2, 69), (3, .4, 57), (3.5, .2, 55), (3.75, .2, 54)]:
    s.ev('bass', 'Minimoog Bass', 'bass', s.b(3, st), ln, n, 108)
ORG = [(56, 62, 66), (56, 62, 66), (55, 61, 64), (57, 63, 66)]
for bar in range(4):
    for st, ln in [(0.5, .2), (1.5, .25), (2.75, .2), (3.5, .25)]:
        v = ORG[bar] if not (bar == 3 and st >= 2) else (55, 61, 64)
        s.chord('organ', 'Gospel Organ', 'chord', s.b(bar, st), ln, [n + 12 for n in v], 100)
TALK = {0: [(0, .5, 76), (0.5, .25, 74), (0.75, .7, 71), (2, .5, 69), (2.5, .5, 71), (3, .9, 64)], 1: [(0.5, .5, 71), (1, .5, 74), (1.5, .9, 76), (3, .5, 79), (3.5, .45, 76)],
        2: [(0, .9, 73), (1, .5, 76), (1.5, .9, 81), (3, .5, 79), (3.5, .45, 76)], 3: [(0, 1.4, 75), (2, .5, 73), (2.5, .5, 69), (3, .9, 64)]}
i = 0
for bar, notes in TALK.items():
    for st, ln, n in notes:
        s.setp('talk', s.b(bar, st) - 0.02, 'cutoff', VOW[i % len(VOW)]); i += 1
        s.ev('talk', 'Talkbox Lead', 'lead', s.b(bar, st), ln - 0.04, n, 108)
for st, ln, a, b_ in [(0, 7.9, 83, 80), (8, 3.9, 85, 81), (12, 1.9, 87, 83), (14, 1.9, 85, 81)]:
    s.ev('sol0', 'Solina', 'pad', st, ln, a, 88); s.ev('sol1', 'Solina', 'pad', st, ln, b_, 84)

# ============ 6. modern dubstep, 140 BPM half-time, G minor: a different bass every bar ==================================
s = Sec('dubstep', 'modern', 140, 6)
s.ev('wob', 'Wobble Sub', 'bass', s.b(0), 3.9, 43, 118)
for st, ln, n in [(0, .45, 43), (0.5, .45, 43), (1, .9, 43), (2, .45, 46), (2.5, .45, 43), (3, .9, 41)]: s.ev('growl', 'FM Growl', 'bass', s.b(1, st), ln, n, 118)
s.ev('wob', 'Wobble Sub', 'bass', s.b(2), 1.9, 46, 118); s.ev('wob', 'Wobble Sub', 'bass', s.b(2, 2), 1.9, 41, 118)
for st, ln, n in [(0, .9, 43), (1, .9, 43), (2, .9, 55)]: s.ev('yoi', 'Vowel Yoi', 'bass', s.b(3, st), ln, n, 118)
s.ev('screech', 'Metal Screech', 'stab', s.b(3, 3), .9, 79, 104)
s.ev('sinew', 'Sine Wobble', 'bass', s.b(4), 3.9, 43, 118)
for i in range(6): s.ev('growl', 'FM Growl', 'bass', s.b(5, i / 3.0), 0.28, 43 if i % 3 else 46, 118)
for st, ln, n in [(2, .45, 82), (2.5, .45, 79)]: s.ev('screech', 'Metal Screech', 'stab', s.b(5, st), ln, n, 104)
s.ev('yoi', 'Vowel Yoi', 'bass', s.b(5, 3), .9, 43, 118)

# ============ 7. 80s electro, 120 BPM, C minor: the drums are factory presets too ========================================
s = Sec('electro', '80s', 120, 5)
ROOT = [36, 36, 44, 34, 36]
ARP = [(72, 75, 79, 84), (72, 75, 79, 84), (72, 75, 80, 84), (70, 74, 77, 82), (72, 75, 79, 84)]
ROBOT = {0: [(0, .45, 60), (0.5, .45, 60), (1, .45, 63), (1.5, .9, 65), (3, .45, 63), (3.5, .45, 60)], 1: [(0, .45, 67), (0.5, .45, 67), (1, .45, 65), (1.5, .9, 63), (3, .9, 60)],
         2: [(0, .45, 68), (0.5, .45, 68), (1, .45, 72), (1.5, .9, 75), (3, .45, 72), (3.5, .45, 68)], 3: [(0, .45, 70), (0.5, .45, 70), (1, .45, 74), (1.5, .9, 77), (3, .9, 74)],
         4: [(0, .45, 72), (0.5, .45, 72), (1, .45, 75), (1.5, 2.4, 79)]}
i = 0
for bar in range(5):
    for st in [0, 6, 10] + ([13] if bar % 2 else []): s.ev('kick', 'Kick Drum', 'dkick', s.b(bar, st * .25), .2, 41, 120)
    for st in (4, 12): s.ev('snare', 'Snare', 'dsnare', s.b(bar, st * .25), .15, 57, 112); s.ev('clap', 'Hand Clap', 'dclap', s.b(bar, st * .25), .15, 60, 110)
    if bar == 3: s.ev('clap', 'Hand Clap', 'dclap', s.b(bar, 3.75), .15, 60, 100)
    for st in range(16): s.ev('hat', 'Hi-Hat', 'dhat', s.b(bar, st * .25), .08, 84, 104 if st % 2 == 0 else 66)
    if bar >= 1:
        for st in (2, 5, 8, 11, 14): s.ev('cow', 'Cowbell', 'dperc', s.b(bar, st * .25), .12, 60, 96)
        for st in range(16): s.ev('chip', '8-Bit Chip', 'arp', s.b(bar, st * .25), .2, ARP[bar][[0, 1, 2, 3, 2, 1][st % 6]], 90)
    r = ROOT[bar]
    for st, iv in [(0, 0), (2, 0), (3, 12), (6, 0), (8, 0), (10, 3), (11, 12), (14, -2 if r > 35 else 10)]: s.ev('bass', 'Console 16', 'bass', s.b(bar, st * .25), .22, r + iv, 110)
    for st, ln, n in ROBOT[bar]:
        s.setp('robot', s.b(bar, st) - 0.02, 'cutoff', VOW[i % len(VOW)]); i += 1
        s.ev('robot', 'Robot Talk Lead', 'lead', s.b(bar, st), ln - 0.04, n, 106)

# ============ 8. 90s house, 124 BPM, A minor: four on the floor, pumping =================================================
s = Sec('house', '90s', 124, 5, pump=9.0)
CH = [dict(r=45, v=(57, 60, 64, 67)), dict(r=41, v=(53, 57, 60, 64)), dict(r=38, v=(57, 60, 62, 65)), dict(r=40, v=(55, 59, 62, 64)), dict(r=45, v=(57, 60, 64, 67))]
STABS = [(0.0, 0.35), (0.75, 0.22), (1.5, 0.35), (2.5, 0.3), (3.0, 0.3), (3.75, 0.22)]
for bar in range(5):
    c = CH[bar]; r = c['r']
    for st, ln, iv in [(0, .3, 0), (.75, .2, 12), (1.5, .3, 0), (2.5, .2, 12), (3, .3, 0), (3.5, .3, 7)]: s.ev('organ', 'M1 House Organ', 'arp', s.b(bar, st), ln, r + 12 + iv, 104)
    for st, ln, iv in [(0.5, .35, 0), (1.5, .35, 0), (2.5, .35, 12 if bar % 2 else 0), (3.5, .3, 7)]: s.ev('bass', 'FM House Bass', 'bass', s.b(bar, st), ln, r + iv, 110)
    for st, ln in STABS: s.chord('piano', 'FM Piano', 'chord', s.b(bar, st), ln, [n + 12 for n in c['v']], 98)
    for st in (0.75, 2.75): s.chord('hit', 'House Brass Hit', 'stab', s.b(bar, st), .3, [n + 12 for n in c['v'][1:]], 104)
    if bar >= 3:
        for k, iv in enumerate([0, 0, 12, 0, 3, 0, 15, 12, 0, 7, 0, 12, 10, 0, 12, 7]):
            if k not in (3, 11): s.ev('acid', 'Acid 303', 'lead', s.b(bar, k * .25), .3 if k % 4 == 1 else .2, r + 12 + iv, 100 + (14 if k % 4 == 0 else 0))
        s.setp('acid', s.b(bar), 'cutoff', 300 + 500 * (bar - 3))

# ============ 9. 70s prog waltz, 144 BPM in 3/4, D minor ===================================================================
s = Sec('prog', '70s', 144, 8, bpb=3)
CH = [dict(r=38, v=(62, 65, 69)), dict(r=36, v=(60, 64, 67)), dict(r=34, v=(58, 62, 65)), dict(r=33, v=(57, 61, 64)),
      dict(r=38, v=(62, 65, 69)), dict(r=41, v=(60, 65, 69)), dict(r=43, v=(59, 62, 67)), dict(r=33, v=(57, 61, 64))]
MOOG = {0: [(0, 2, 74), (2, 1, 77)], 1: [(0, 2, 76), (2, 1, 72)], 2: [(0, 1, 74), (1, 1, 77), (2, 1, 82)], 3: [(0, 3, 81)],
        4: [(0, 2, 86), (2, 1, 84)], 5: [(0, 1, 81), (1, 1, 84), (2, 1, 89)], 6: [(0, 2, 86), (2, 1, 83)], 7: [(0, 3, 85)]}
for bar in range(8):
    c = CH[bar]; r = c['r']
    s.chord('flute', 'Tape Flute', 'chord', s.b(bar), 2.9, [n + 12 for n in c['v']], 92, 0.0)
    s.ev('bass', 'Fretless', 'bass', s.b(bar), 1.9, r, 108); s.ev('bass', 'Fretless', 'bass', s.b(bar, 2), .9, r + 7, 98)
    s.ev('pwm0', 'PWM Strings', 'pad', s.b(bar), 2.95, r + 24, 84); s.ev('pwm1', 'PWM Strings', 'pad', s.b(bar), 2.95, r + 31, 80)
    for st, ln, n in MOOG[bar]: s.ev('moog', 'Moog Lead', 'lead', s.b(bar, st), ln - 0.06, n, 108)
for k, n in enumerate([93, 96, 98, 97]): s.ev('ther', 'Theremin', 'arp', s.b(4 + k), 3.05 if k < 3 else 2.9, n, 92)
s.legato.add('ther')

# ============ 10. modern future bass, 150 BPM half-time, E flat ===========================================================
s = Sec('future', 'modern', 150, 6, pump=5.0)
CH = [dict(r=44, v=(63, 68, 72, 75)), dict(r=46, v=(62, 65, 70, 74)), dict(r=48, v=(63, 67, 72, 75)), dict(r=48, v=(63, 67, 72, 75)),
      dict(r=44, v=(63, 68, 72, 75)), dict(r=46, v=(62, 65, 70, 74))]
PLUCK = [[(0, .45, 87), (0.5, .45, 84), (1, .45, 80), (1.5, .45, 79), (2, .45, 80), (2.5, .45, 84), (3, .9, 87)],
         [(0, .45, 86), (0.5, .45, 82), (1, .45, 77), (1.5, .45, 79), (2, .45, 82), (2.5, .45, 86), (3, .9, 89)],
         [(0, .45, 91), (0.5, .45, 87), (1, .45, 84), (1.5, .45, 79), (2, .45, 84), (2.5, .45, 87), (3, .9, 91)],
         [(0, .45, 87), (0.5, .45, 84), (1, .45, 79), (1.5, .45, 75), (2, 1.9, 79)]]
VOX = {1: [(2.5, .45, 63), (3, .7, 67)], 3: [(2, .45, 67), (2.5, .45, 63), (3, .9, 60)], 5: [(2.5, .45, 65), (3, .9, 70)]}
i = 0
for bar in range(6):
    c = CH[bar]
    for st, ln in [(0, 1.4), (1.5, .4), (2, .9), (3, .4), (3.5, .4)]: s.chord('saw', 'Supersaw Lead', 'chord', s.b(bar, st), ln, c['v'], 104, 0.0)
    for st, ln, n in PLUCK[bar % 4]: s.ev('pluck', 'Future Pluck', 'lead', s.b(bar, st), ln, n, 100)
    s.ev('sub', 'Deep Sub', 'sub', s.b(bar), 2.4, c['r'], 112); s.ev('sub', 'Deep Sub', 'sub', s.b(bar, 2.5), 1.4, c['r'], 108)
    for st, ln, n in VOX.get(bar, []):
        s.setp('vox', s.b(bar, st) - 0.02, 'cutoff', [700, 330, 1100, 420][i % 4]); i += 1
        s.ev('vox', 'Deep Vocal Synth', 'stab', s.b(bar, st), ln - 0.04, n, 106)
    if bar >= 4:
        tones = [c['v'][0] + 12, c['v'][1] + 12, c['v'][2] + 12, c['v'][3] + 12]
        for k in range(16): s.ev('kal', 'Kalimba', 'arp', s.b(bar, k * .25), .22, tones[[0, 1, 2, 3, 2, 1][k % 6]], 92)
s.param('vox', ampAttack=8)

# ============ 11. 90s G-funk, 96 BPM, G minor ================================================================================
s = Sec('gfunk', '90s', 96, 4)
WHINE = {0: [(0, 1.5, 86), (1.5, .5, 84), (2, 2, 82)], 1: [(0, .5, 79), (0.5, .5, 82), (1, 1, 84), (2, 2, 86)],
         2: [(0, 1.5, 87), (1.5, .5, 86), (2, 1, 84), (3, 1, 79)], 3: [(0, 2, 81), (2, 2, 78)]}
for bar, notes in WHINE.items():
    for st, ln, n in notes: s.ev('whine', 'G-Funk Whine', 'lead', s.b(bar, st), ln + 0.03, n, 104)
s.legato.add('whine')
RUB = {0: [(0, .7, 43), (1.5, .2, 43), (1.75, .2, 55), (2.5, .45, 46), (3, .45, 43), (3.5, .4, 46)], 1: [(0, .7, 43), (1.5, .2, 43), (1.75, .2, 55), (2.5, .45, 50), (3, .45, 46), (3.5, .4, 47)],
       2: [(0, .7, 48), (1.5, .2, 48), (1.75, .2, 60), (2.5, .45, 51), (3, .45, 48), (3.5, .4, 49)], 3: [(0, .7, 50), (1.5, .2, 50), (1.75, .2, 62), (2.5, .45, 54), (3, .45, 57), (3.5, .4, 54)]}
for bar, notes in RUB.items():
    for st, ln, n in notes: s.ev('bass', 'Rubber Bass', 'bass', s.b(bar, st), ln, n, 110)
KEYS = [(53, 58, 62, 67), (53, 58, 62, 67), (55, 58, 63, 67), (54, 57, 60, 66)]
for bar in range(4):
    for st, ln in [(0, 1.8), (2.5, 1.2)]: s.chord('ep', 'DX7 E.Piano', 'chord', s.b(bar, st), ln, [n + 12 for n in KEYS[bar]], 92, 0.012)
for bar, notes in {1: [(3, .45, 74), (3.5, .45, 79)], 3: [(2, .45, 81), (2.5, .45, 78), (3, .9, 74)]}.items():
    for st, ln, n in notes: s.ev('vibes', 'Vibraphone', 'arp', s.b(bar, st), ln, n + 12, 96)

# ============ 12. 80s synthwave, 126 BPM, C sharp minor: four on the floor, and the last chord rings ========================
s = Sec('synthwave', '80s', 126, 5, pump=4.0)
CH = [dict(r=49, v=(56, 61, 64)), dict(r=45, v=(57, 61, 64)), dict(r=52, v=(56, 59, 64)), dict(r=47, v=(54, 59, 63)), dict(r=49, v=(56, 61, 64))]
PRO = {0: [(0, 1.5, 80), (1.5, .5, 76), (2, 1.9, 73)], 1: [(0, 1.5, 76), (1.5, .5, 73), (2, 1.9, 69)], 2: [(0, .9, 71), (1, .9, 76), (2, .9, 80), (3, .9, 83)],
       3: [(0, 1.5, 87), (1.5, .5, 83), (2, 1.9, 78)], 4: [(0, 3.6, 85)]}
for bar in range(5):
    c = CH[bar]; last = bar == 4
    if last: s.ev('bass', 'Bassist', 'bass', s.b(bar), 3.6, c['r'], 112)
    else:
        for e in range(8): s.ev('bass', 'Bassist', 'bass', s.b(bar, e * 0.5), 0.4, c['r'], 110 if e % 2 == 0 else 98)
        tones = [n + 12 for n in c['v']] + [n + 24 for n in c['v']]
        for k in range(16): s.ev('cz', 'CZ Phase Lead', 'arp', s.b(bar, k * .25), .22, tones[[0, 2, 1, 3, 2, 4, 3, 5, 4, 3, 2, 1, 0, 1, 2, 3][k]], 88 if k % 4 else 100)
    s.chord('ppg', 'PPG Wave', 'pad', s.b(bar), 3.6 if last else 3.95, c['v'], 90, 0.0)
    for st, ln in ([(0, 3.6)] if last else [(0, .4), (1.5, .4), (2.5, .9)] if bar >= 2 else [(0, .4)]): s.chord('fmb', 'FM Brass', 'stab', s.b(bar, st), ln, [n + 12 for n in c['v']], 106)
    for st, ln, n in PRO[bar]: s.ev('pro', 'Prophet Sync', 'lead', s.b(bar, st), ln - 0.05, n, 106)

# ---- write the scores ---------------------------------------------------------------------------------------------------------
song = dict(sections=[])
used = set()
for i, s in enumerate(SECTIONS):
    tail = 2.5 * s.bpm / 60.0                                   # 2.5 s of tail, kept only where the mix wants it
    groups = {}
    for part, p in sorted(s.parts.items()):
        idx, vals = PRESETS[p['preset']]; used.add(p['preset'])
        notes = sorted(p['notes'])
        if part not in s.legato:                                # one voice per part: keep notes from running into each other
            for k in range(len(notes) - 1):
                st, ln, n, v = notes[k]; gap = notes[k + 1][0] - st
                if ln > gap - 0.02: notes[k] = (st, max(0.05, gap - 0.02), n, v)
        fn = 's%02d_%s' % (i + 1, part)
        with open(os.path.join(SC, fn + '.score'), 'w') as f:
            f.write('bpm %g\n' % s.bpm)
            f.write('factory %d\n' % idx)
            f.write('param poly 0\nparam dynamics 2\nparam octave 0\nparam gain -6\n')
            if vals.get('delayOn', 0) >= 1: f.write('param delayTime %.1f\n' % (60000.0 / s.bpm * 0.75))
            for k, v in s.over.get(part, {}).items(): f.write('param %s %s\n' % (k, v))
            for (beat, pid, val) in sorted(s.sets.get(part, []), key=lambda t: t[0]): f.write('set %.4f %s %s\n' % (max(0.0, beat), pid, val))
            for (st, ln, n, v) in notes: f.write('note %.4f %.4f %d %d\n' % (st, ln, n, v))
            f.write('length %.3f\n' % (s.bars * s.bpb + tail))
        g = part.rstrip('0123456789')
        groups.setdefault(g, dict(role=p['role'], preset=p['preset'], stems=[]))['stems'].append(fn)
    song['sections'].append(dict(name=s.name, era=s.era, bpm=s.bpm, bars=s.bars, bpb=s.bpb, pump=s.pump, seconds=s.seconds(), groups=groups))
json.dump(song, open(os.path.join(D, 'song.json'), 'w'), indent=1)
t = 0.0
for sec in song['sections']:
    print('%5.1f s  %-10s %-6s %3d BPM  %s' % (t, sec['name'], sec['era'], sec['bpm'], ', '.join(sorted({g['preset'] for g in sec['groups'].values()}))))
    t += sec['seconds']
print('total %.1f s, %d presets, %d scores' % (t, len(used), sum(len(g['stems']) for sec in song['sections'] for g in sec['groups'].values())))
