# "Skweepy Wavetable" dubstep demo: arranges the composed melody (melody.json) with drums, basses and effects into scores.
# 120 BPM: A1 intro, A2 build, B1 dubstep drop (half-time), C1 breakdown (no drums). 140 BPM: D four-on-the-floor drop, A3 outro.
import json, os, sys
M = json.load(open(sys.argv[1] if len(sys.argv) > 1 else 'melody.json'))['sections']
BARS = {'A1': 8, 'A2': 8, 'B1': 16, 'C1': 8, 'D': 16, 'A3': 8}
ORDER = ['A1', 'A2', 'B1', 'C1', 'D', 'A3']
OFF = {}; b = 0
for s in ORDER: OFF[s] = b; b += BARS[s] * 4
TOTAL = b                                   # beats
SWITCH = OFF['D']                           # the tempo change: 120 -> 140
BPM1, BPM2 = 120, 140
SYNC = {'free': 0, '1/2': 5, '1/4': 6, '1/8': 7, '1/16': 8, '1/32': 9, '1/4T': 11, '1/8T': 12, '1/16T': 13, '1/4.': 15, '1/8.': 16}

parts = {}
def part(name, preset, *params):
    parts[name] = {'head': ['bpm %d' % BPM1, 'tempo %d %d' % (SWITCH, BPM2), 'preset %s' % preset] + ['param %s %s' % p for p in params], 'ev': [], 'notes': []}
    return name
def note(name, beat, length, n, vel=100):
    parts[name]['ev'].append('note %.4f %.4f %d %d' % (beat, length, n, max(1, min(127, int(vel))))); parts[name]['notes'].append((beat, length, n, vel))
def setp(name, beat, pid, v): parts[name]['ev'].append('set %.4f %s %.4f' % (max(0, beat), pid, v))
def ramp(name, b0, b1, pid, v0, v1): parts[name]['ev'].append('ramp %.4f %.4f %s %.4f %.4f' % (b0, b1, pid, v0, v1))
def bendramp(name, b0, b1, v0, v1): parts[name]['ev'].append('bendramp %.4f %.4f %.4f %.4f' % (b0, b1, v0, v1))
def bend(name, beat, v): parts[name]['ev'].append('bend %.4f %.4f' % (beat, v))
def voice(sec, v):                          # the composed notes of a section, at their place in the song: (beat, len, note(s), vel)
    out = []
    for e in M[sec].get(v, []):
        out.append((OFF[sec] + e[0] * 4 + e[1], e[2], e[3], e[4] if len(e) > 4 else 100))
    return sorted(out, key=lambda t: t[0])
def root_at(sec, beat_in_sec):              # the composed bass note sounding at a beat of a section
    best = None
    for (bb, l, n, v) in voice(sec, 'roots'):
        s = bb - OFF[sec]
        if s <= beat_in_sec + 1e-6: best = n
    return best if best is not None else voice(sec, 'roots')[0][2]
def chord_at(sec, beat_in_sec):
    best = None
    for (bb, l, n, v) in voice(sec, 'chords'):
        s = bb - OFF[sec]
        if s <= beat_in_sec + 1e-6 and beat_in_sec < s + l + 1e-6: best = n
    if best is None:
        for (bb, l, n, v) in voice(sec, 'chords'):
            if bb - OFF[sec] <= beat_in_sec + 1e-6: best = n
    return best
B = lambda sec, bar, beat=0.0: OFF[sec] + bar * 4 + beat
S16 = lambda sec, bar, step: OFF[sec] + bar * 4 + step * 0.25

# =================================================================================================================================
# the melody, voice by voice
# =================================================================================================================================
# ---- A1: bell theme over a pad ---------------------------------------------------------------------------------------------------
part('bell', 'FM Bell', ('delay_on', 1), ('delay_time', 375), ('delay_mix', 0.22), ('reverb', 0.3))
part('marimba', 'Glass Marimba', ('reverb', 0.3))
part('pad', 'Glass Pad')
part('strings', 'Warm Strings', ('f1_cut', 700))
part('pluck', 'Big Room Pluck', ('delay_time', 375), ('delay_mix', 0.2))
for (bb, l, n, v) in voice('A1', 'lead'): note('bell', bb, max(l, 0.3), n, v)
for (bb, l, n, v) in voice('A1', 'counter'): note('marimba', bb, max(l, 0.3), n, v * 0.85)
for (bb, l, ns, v) in voice('A1', 'chords'):
    for n in ns: note('pad', bb, l, n, v * 0.8)
# ---- A2: the build: pluck and bell together, strings opening up ---------------------------------------------------------------
for (bb, l, n, v) in voice('A2', 'lead'): note('pluck', bb, l, n, v); note('bell', bb, max(l, 0.25), n + 12 if n + 12 <= 96 else n, v * 0.7)
for (bb, l, n, v) in voice('A2', 'counter'): note('marimba', bb, max(l, 0.25), n, v * 0.9)
for (bb, l, ns, v) in voice('A2', 'chords'):
    for n in ns: note('strings', bb, l, n, v * 0.9); note('pad', bb, l, n, v * 0.55)
ramp('strings', OFF['A2'], OFF['A2'] + 30, 'f1_cut', 700, 7000)
# ---- B1: the screech lead answers the basses -----------------------------------------------------------------------------------
part('screech', 'Screech', ('delay_time', 375), ('delay_mix', 0.12), ('reverb', 0.18), ('glide', 55))
part('hoover', 'Hoover Lead', ('delay_time', 375))
part('drone', 'Dark Drone')
for (bb, l, n, v) in voice('B1', 'lead'): note('screech', bb, l, n, v)
for (bb, l, n, v) in voice('B1', 'counter'): note('hoover', bb, l, n, v * 0.8)
for (bb, l, ns, v) in voice('B1', 'chords'):
    for n in ns: note('drone', bb, l, n, v * 0.7)
# ---- C1: the breakdown: a singing lead, a second voice, choir and pad ---------------------------------------------------------
part('vocal', 'Vocal Lead', ('reverb', 0.35), ('delay_on', 1), ('delay_time', 375), ('delay_mix', 0.18))
part('pulse', 'Pulse Lead', ('reverb', 0.3))
part('choir', 'Choir Pad')
for (bb, l, n, v) in voice('C1', 'lead'): note('vocal', bb, l, n, v)
for (bb, l, n, v) in voice('C1', 'counter'): note('pulse', bb, l, n, v * 0.8)
for (bb, l, ns, v) in voice('C1', 'chords'):
    for n in ns: note('choir', bb, l, n, v * 0.85); note('pad', bb, l, n + 12 if n + 12 <= 84 else n, v * 0.5)
# ---- D: the 140 BPM drop: an iron lead, supersaws on the repeat, metal stabs off the beat --------------------------------------
part('iron', 'Iron Lead', ('delay_time', 321), ('delay_mix', 0.14))
part('saw', 'Festival Supersaw', ('delay_time', 321), ('delay_mix', 0.12))
part('sync', 'Sync Lead', ('delay_time', 321))
part('mstab', 'Metal Stab')
for (bb, l, n, v) in voice('D', 'lead'):
    note('iron', bb, l, n, v)
    if bb >= B('D', 8): note('saw', bb, l * 0.95, n + 12 if n + 12 <= 96 else n, v * 0.85)          # the repeat, an octave up on supersaws
for (bb, l, n, v) in voice('D', 'counter'): note('sync', bb, l, n, v * 0.85)
for bar in range(BARS['D']):
    for beat in range(4):
        ch = chord_at('D', bar * 4 + beat + 0.5)
        if ch:
            for n in ch: note('mstab', B('D', bar, beat + 0.5), 0.36, n, 104)
            if bar >= 8: note('mstab', B('D', bar, beat + 0.5), 0.36, ch[0] + 12, 92)
# ---- A3: the theme returns over the four-on-the-floor, then lets go --------------------------------------------------------------
setp('bell', OFF['D'], 'delay_time', 321); setp('pluck', OFF['D'], 'delay_time', 321)
for (bb, l, n, v) in voice('A3', 'lead'):
    note('bell', bb, max(l, 0.3), n, v); note('pluck', bb, l, n, v * 0.8)
    if bb < B('A3', 4): note('saw', bb, l * 0.95, n, v * 0.7)
for (bb, l, n, v) in voice('A3', 'counter'): note('marimba', bb, max(l, 0.25), n, v * 0.9)
for (bb, l, ns, v) in voice('A3', 'chords'):
    for n in ns: note('pad', bb, l, n, v * 0.75)
for bar in range(4):
    for beat in range(4):
        ch = chord_at('A3', bar * 4 + beat + 0.5)
        if ch:
            for n in ch: note('mstab', B('A3', bar, beat + 0.5), 0.36, n, 96 - bar * 6)

# =================================================================================================================================
# the low end: one sub part doubles every bass note (played an octave up: the bass oscillator sounds the octave below, 78-196 Hz)
# =================================================================================================================================
part('sub', 'Sub Drop', ('bass_att', 4), ('bass_rel', 60))
def fold(n):                                 # keep a bass note inside Eb2..G3 (78-196 Hz)
    while n < 39: n += 12
    while n > 55: n -= 12
    return n
def sub(beat, length, root, vel=105): note('sub', beat, length, fold(root) + 12, vel)
for sec in ('A1', 'A2', 'C1'):                                                # soft sustained roots under the quiet sections
    for (bb, l, n, v) in voice(sec, 'roots'): sub(bb, l * 0.98, n, 70 if sec != 'A2' else 85)
for (bb, l, n, v) in voice('A3', 'roots'):
    if bb >= B('A3', 4): sub(bb, l * 0.98, n, 80)

# ---- B1: growl riffs, a different sound every two bars; each note sets its own wobble speed -------------------------------------
GROWLS = {'yoi': 'Yoi Bass', 'robot': 'Robot Talk', 'growl': 'Growl Bass', 'tear': 'Tearout Wobble', 'dropg': 'Drop Growl', 'gun': 'Machine Gun', 'grind': 'Metal Grinder'}
for k, p in GROWLS.items(): part(k, p, ('bass_on', 0))
def growl(sec, name, bar, step, steps, semis=0, sync='1/8', vel=112, sub_too=True):
    beat = S16(sec, bar, step); length = steps * 0.25
    r = root_at(sec, bar * 4 + step * 0.25)
    setp(name, beat - 0.02, 'lfo1_sync', SYNC[sync])
    note(name, beat, length * 0.96, r + 12 + semis, vel)
    if sub_too: sub(beat, length * 0.96, r + (semis if abs(semis) < 12 else 0), 108)
# riff cells: (step, length in 16ths, semitones above the root, wobble)
CELL = {
    'a': [(0, 6, 0, '1/4'), (6, 2, 0, '1/8'), (10, 2, 12, '1/16'), (12, 4, 0, '1/8T')],
    'b': [(0, 3, 0, '1/8'), (3, 3, 0, '1/8'), (6, 2, 3, '1/16'), (10, 6, 0, '1/8T')],
    'c': [(0, 8, 0, '1/8T'), (10, 2, 0, '1/16'), (12, 2, 7, '1/16'), (14, 2, 0, '1/16')],
    'd': [(0, 2, 0, '1/16'), (2, 2, 0, '1/16'), (4, 4, 0, '1/8'), (10, 3, -2, '1/8'), (13, 3, 0, '1/8T')],
    'e': [(0, 4, 0, '1/4'), (4, 4, 0, '1/8')],                                       # first half only: the lead owns the rest
    'f': [(8, 4, 0, '1/8'), (12, 4, 0, '1/16')],                                     # second half only
    'g': [(0, 16, 0, '1/8T')],
    'gun': [(0, 8, 0, '1/16'), (8, 8, 0, '1/32')],
}
B1_PLAN = json.load(open('b1_plan.json')) if os.path.exists('b1_plan.json') else [
    ('yoi', 'a'), ('yoi', 'b'), ('robot', 'a'), ('robot', 'c'), ('growl', 'd'), ('growl', 'b'), ('tear', 'c'), ('gun', 'gun'),
    ('yoi', 'a'), ('robot', 'b'), ('dropg', 'a'), ('dropg', 'c'), ('tear', 'd'), ('robot', 'b'), ('yoi', 'c'), ('gun', 'gun')]
for bar, plan in enumerate(B1_PLAN):
    if len(plan) == 2 and isinstance(plan[0], str): plan = [(plan[0],) + tuple(c) for c in (CELL[plan[1]] if isinstance(plan[1], str) else plan[1])]
    for (name, step, steps, semis, sync) in plan:
        if name == 'sub': sub(S16('B1', bar, step), steps * 0.25 * 0.96, root_at('B1', bar * 4 + step * 0.25) + semis, 100)
        else: growl('B1', name, bar, step, steps, semis, sync)

# ---- D: the metal grinder rolls between the kicks; machine-gun stutters close the phrases ----------------------------------------
D_PLAN = json.load(open('d_plan.json')) if os.path.exists('d_plan.json') else None
for bar in range(BARS['D']):
    last = bar % 4 == 3
    if D_PLAN: cell = D_PLAN[bar]
    elif last: cell = [('grind', 2, 2, 0, '1/16'), ('grind', 6, 2, 0, '1/16'), ('gun', 8, 8, 0, '1/16' if bar % 8 == 3 else '1/32')]
    else: cell = [('grind', 2, 2, 0, '1/16'), ('grind', 6, 2, 0, '1/8'), ('grind', 10, 2, 12 if bar % 2 else 0, '1/16'), ('grind', 13, 3, 0, '1/8T' if bar % 2 else '1/16')]
    for (name, step, steps, semis, sync) in cell: growl('D', name, bar, step, steps, semis, sync, vel=118)
setp('grind', OFF['D'], 'macro1', 0.3); ramp('grind', B('D', 8), B('D', 16), 'macro1', 0.3, 0.9)      # the FM digs in harder through the repeat
for bar in range(4):                                                                                   # the outro keeps the grinder for four bars
    for (step, steps, semis, sync) in [(2, 2, 0, '1/16'), (6, 2, 0, '1/8'), (10, 2, 0, '1/16'), (14, 2, 0, '1/16')]: growl('A3', 'grind', bar, step, steps, semis, sync, vel=110 - bar * 8)

# ---- a little screech in the 140 drop: short answers that bend up, at the entry and at the phrase ends ---------------------------
part('scr2', 'Screech', ('delay_time', 321), ('delay_mix', 0.2), ('reverb', 0.25), ('glide', 40))
def screech_hit(beat, length, n, up=True):
    note('scr2', beat, length, n, 118); bend('scr2', beat - 0.05, -0.6 if up else 0.5); bendramp('scr2', beat, beat + length * 0.8, -0.6 if up else 0.5, 0.35 if up else -1.0); bend('scr2', beat + length + 0.3, 0)
for (bar, beat, length, up) in [(0, 2.0, 1.5, True), (7, 2.5, 1.5, False), (8, 2.0, 1.0, True), (15, 2.0, 2.0, False)]:
    screech_hit(B('D', bar, beat), length, min(86, fold(root_at('D', bar * 4 + beat)) + 31), up)

# =================================================================================================================================
# drums
# =================================================================================================================================
part('kick', 'Dubstep Kick'); part('snare', 'Dubstep Snare'); part('clap', 'Wavetable Clap')
part('hat', 'Wavetable Hat'); part('ohat', 'Wavetable Hat', ('env1_dec', 260), ('env1_rel', 160), ('f1_cut', 6500))
part('mhat', 'Metal Hat'); part('mohat', 'Metal Hat', ('env1_dec', 240), ('env1_rel', 150))
part('crash', 'Wavetable Hat', ('env1_dec', 1700), ('env1_rel', 1000), ('f1_cut', 4200))
part('tom', 'Dubstep Kick', ('env1_dec', 220), ('f1_cut', 3000))
part('impact', 'Drop Impact'); part('riser', 'Noise Riser')
KICK, SNARE = 41, 55
kicks, snares = [], []
def kick(beat, vel=122): note('kick', beat, 0.3, KICK, vel); kicks.append(beat)
def snare(beat, vel=120, clap=True):
    note('snare', beat, 0.3, SNARE, vel); snares.append(beat)
    if clap: note('clap', beat, 0.25, 60, vel - 12)
def hat(name, beat, vel): note(name, beat, 0.15 if 'o' not in name[:2] or name == 'mhat' else 0.4, 60, vel)

# ---- A2: a light half-time pulse, then the roll --------------------------------------------------------------------------------
for bar in range(4):
    kick(B('A2', bar), 100); snare(B('A2', bar, 2), 84, clap=False)
    for i in range(8): hat('hat', B('A2', bar, i * 0.5), 62 if i % 2 else 78)
for i, bar in enumerate(range(4, 8)):                                         # snare roll: quarters, eighths, sixteenths, then the gap
    step = [1, 0.5, 0.25, 0.25][i]; upto = 2.0 if bar == 7 else 4.0
    k = int(upto / step)
    for j in range(k): snare(B('A2', bar, j * step), int(64 + 50 * (i * 4 + j * step) / 16), clap=False)
    if bar < 7: kick(B('A2', bar), 104)
note('riser', B('A2', 0), 30, 53, 100); ramp('riser', B('A2', 0), B('A2', 7, 2), 'macro1', 0.0, 1.0); setp('riser', B('A2', 7, 2.05), 'macro1', 0)

# ---- B1: half-time dubstep at 120: kick on one, snare on three, syncopated kicks around them ------------------------------------
PAT = [  # two-bar cells, in 16th steps: kicks, snares (soft ghost notes as negative steps), per bar
    ([0, 6, 13], [8]), ([0, 3, 6, 10], [8, -15]),
    ([0, 6, 13], [8]), ([0, 3, 6], [8, -11, 12, 14, 15]),
]
for bar in range(BARS['B1']):
    ks, ss = PAT[bar % 4]
    fill = bar % 8 == 7
    for s in ks: kick(S16('B1', bar, s), 124 if s == 0 else 108)
    for s in ss:
        if s < 0: snare(S16('B1', bar, -s), 70, clap=False)
        elif s == 8: snare(S16('B1', bar, s), 124)
        elif fill or bar % 4 == 3: snare(S16('B1', bar, s), 96 + (s - 11) * 5, clap=False)
    if fill:
        for j, t in enumerate([12, 13, 14, 15]): note('tom', S16('B1', bar, t), 0.2, [53, 50, 46, 43][j], 104)
    for i in range(8):                                                       # hats: eighths, the off-beats open, a sixteenth run into the next bar
        st = i * 2
        if st in (4, 12): hat('ohat', S16('B1', bar, st + 2), 86)
        hat('hat', S16('B1', bar, st), 92 if i % 2 == 0 else 72)
    for st in range(1, 16, 2): hat('hat', S16('B1', bar, st), 44 if st % 4 == 1 else 54)             # the sixteenths in between, quietly: a shaker
    if bar % 4 == 2: snare(S16('B1', bar, 8) - 0.06, 62, clap=False)                                   # a flam before the snare
    if bar % 4 == 1:
        for j in range(6): hat('hat', B('B1', bar, 3 + j / 6.0), 52 + j * 6)        # a triplet flurry
for bar in (0, 8): note('crash', B('B1', bar), 2, 60, 112)
note('impact', B('B1', 0), 3, 41, 120)

# ---- C1: no drums at all. A riser lifts the last two bars into the tempo change ---------------------------------------------------
note('riser', B('C1', 6), 6.9, 53, 100); ramp('riser', B('C1', 6), B('C1', 7, 2.9), 'macro1', 0.1, 1.0); setp('riser', B('C1', 7, 3.0), 'macro1', 0)

# ---- D: four-on-the-floor at 140 -------------------------------------------------------------------------------------------------
for sec, bars in (('D', range(BARS['D'])), ('A3', range(4))):
    for bar in bars:
        soft = 0 if sec == 'D' else bar * 5
        for beat in range(4):
            kick(B(sec, bar, beat), 124 - soft)
            if beat in (1, 3): snare(B(sec, bar, beat), 116 - soft)
            hat('mohat', B(sec, bar, beat + 0.5), 100 - soft)                # the off-beat, open and metallic
            hat('mhat', B(sec, bar, beat + 0.25), 58); hat('mhat', B(sec, bar, beat + 0.75), 66)
        if sec == 'D' and bar % 8 == 7:                                       # a fill into the next phrase
            for j in range(8): snare(B(sec, bar, 2 + j * 0.25), 80 + j * 6, clap=False)
            for j, t in enumerate([3.0, 3.25, 3.5, 3.75]): note('tom', B(sec, bar, t), 0.2, [55, 51, 48, 44][j], 108)
        elif sec == 'D' and bar % 4 == 3:
            for j in range(4): snare(B(sec, bar, 3 + j * 0.25), 84 + j * 8, clap=False)
for bar in (0, 8): note('crash', B('D', bar), 2, 60, 118)
note('crash', B('A3', 0), 2, 60, 108)
note('impact', B('D', 0), 3, 41, 124)
for bar in range(4, 8):                                                       # the outro thins: hats only, then a last hit
    for beat in range(4): hat('mhat', B('A3', bar, beat + 0.5), 80 - (bar - 4) * 14)
kick(B('A3', 4), 110); note('impact', B('A3', 4), 3, 41, 100)

# =================================================================================================================================
os.makedirs('scores', exist_ok=True)
for f in os.listdir('scores'):
    if f.endswith('.score'): os.remove(os.path.join('scores', f))
used = []
for name, p in parts.items():
    if not any(e.startswith('note') for e in p['ev']): continue
    used.append(name)
    open('scores/%s.score' % name, 'w').write('\n'.join(p['head'] + ['length %d' % TOTAL] + p['ev']) + '\n')
json.dump({'bpm1': BPM1, 'bpm2': BPM2, 'switch': SWITCH, 'total': TOTAL, 'off': OFF, 'bars': BARS, 'kicks': sorted(kicks), 'snares': sorted(snares),
           'parts': {n: parts[n]['notes'] for n in used}, 'presets': {n: parts[n]['head'][2][7:] for n in used}}, open('meta.json', 'w'))
print(len(used), 'parts:', ', '.join(used))
