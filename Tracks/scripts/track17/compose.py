# "Skweepy Grit": gritty dubstep at 140 BPM in A minor (Phrygian). The drops are call and response between 17 growl
# presets, a different one almost every slot, each with extra Grit; the tempo-synced LFOs change speed inside the notes
# (quarter-note wobble, then eighths, then triplets). A sine sub with a little grit doubles every growl at 78-196 Hz,
# so the bass sits between 75 and 200 Hz. Every score sets Octave to 0 and writes notes at sounding pitch.
import json, os, random
from presets import load          # presets.py, beside this file
D = os.path.dirname(os.path.abspath(__file__)); SC = os.path.join(D, 'scores')
PRESETS = load(); BPM = 140
rnd = random.Random(808)
def b(bar, beat=0.0): return bar * 4 + beat
parts = {}; sets = {}; over = {}; legato = set()
def ev(part, preset, role, st, ln, note, vel=110):
    p = parts.setdefault(part, dict(preset=preset, role=role, notes=[])); assert p['preset'] == preset
    p['notes'].append((st, ln, int(note), int(max(1, min(127, vel)))))
def setp(part, beat, pid, val): sets.setdefault(part, []).append((beat, pid, val))
def param(part, **kw): over.setdefault(part, {}).update(kw)

INTRO, BUILD, DROP1, BREAK, BUILD2, DROP2, OUTRO, END = 0, 8, 12, 28, 32, 34, 50, 52
A = 45                                                       # A2, 110 Hz: where the growls sit; the sub is an octave below
MIDS = ['FM Growl', 'Vowel Yoi', 'Neuro Bass', 'FM Talk', 'Scream Wah', 'Gargle', 'Robot Step', 'Machine Code', 'Vowel Wobble', 'Wub Bass', 'Triplet Chatter',
        'Yoi Talk Bass', 'FM Wobble', 'Gated Reese', 'Grit Flange', 'Rise Wobble', 'Deep Wobble']
WOBBLERS = ['Wub Bass', 'Vowel Yoi', 'Rise Wobble', 'Deep Wobble', 'Vowel Wobble', 'FM Wobble', 'Gargle', 'Robot Step', 'Neuro Bass', 'Scream Wah', 'FM Talk', 'FM Growl', 'Machine Code']
VOWELS = [500, 900, 1500, 700, 2200, 420]
def pname(preset): return 'g_' + preset.lower().replace(' ', '_').replace('-', '_')
vow_i = 0
def growl(preset, st, ln, note, sync=None, vel=118):
    """one growl note; sync = [(beat offset, LFO sync index)]: the wobble changes speed inside the note"""
    global vow_i
    part = pname(preset); vals = PRESETS[preset][1]
    ev(part, preset, 'growl', st, ln, note, vel)
    if vals.get('lfoOn', 0) >= 1 and vals.get('lfoSync', 0) > 0:
        for off, idx in (sync or [(0, int(vals['lfoSync']))]): setp(part, st + off - 0.01, 'lfoSync', idx)
    if vals.get('filterOn', 0) >= 1 and int(vals.get('filterType', 0)) == 5:
        setp(part, st - 0.01, 'cutoff', VOWELS[vow_i % len(VOWELS)]); vow_i += 1
    sub = note                                                             # the sub follows inside 75-200 Hz (D#2 to G3):
    while sub > 55: sub -= 12                                              # A2 110 Hz, G2 98 Hz, A#2 117 Hz, C3 131 Hz, E3 165 Hz
    while sub < 39: sub += 12
    if ln >= 0.28: ev('sub', None, 'sub', st, ln, sub, 118)
for m in MIDS:
    v = PRESETS[m][1]
    param(pname(m), grit=round(min(0.95, v.get('grit', 0) + 0.35), 2), drive=round(min(1.0, v.get('drive', 0.15) + 0.25), 2))
param('sub', grit=0.35, ampAttack=4, ampRelease=60, glideMode=1, glide=30)

# ---- bar templates: (voice, start, length, semitones from A, wobble speeds). X, Y, Z are three different growls; H is a screech
def T1(): return [('X', 0, 1.9, 0, [(0, 4), (1, 5)]), ('Y', 2, .45, 0, None), ('Y', 2.5, .45, 0, None), ('Z', 3, .9, 3, [(0, 5)])]
def T2(): return [('X', 0, .9, 0, [(0, 5)]), ('X', 1, .45, 0, None), ('Y', 1.5, .45, 12, None)] + [('Z', 2 + i / 3.0, .3, 0, None) for i in range(3)] + [('H', 3, .9, 0, None)]
def T3(): return [('X', 0, 1.9, 1, [(0, 4)]), ('X', 2, 1.9, 0, [(0, 6)])]
def T4(): return [('X', i * .25, .2, -2, None) for i in range(4)] + [('Y', 1, .9, -2, [(0, 7)]), ('Z', 2, .45, 7, None), ('H', 2.5, .4, 3, None), ('H', 3, .4, 0, None)]
def T5(): return [('X', i / 3.0, .3, (0 if i % 3 else 3), None) for i in range(6)] + [('Y', 2, 1.9, 0, [(0, 6), (1, 5)])]
def T6(): return [('X', q, .45, 0, [(0, 5)]) for q in range(4)] + [('Y', q + .5, .4, 12 if q < 3 else 10, None) for q in range(4)]
order = MIDS[:]; rnd.shuffle(order); pick_i = 0
def next_growl(wobbler=False, avoid=()):
    global pick_i
    for _ in range(len(order) * 2):
        c = order[pick_i % len(order)]; pick_i += 1
        if c not in avoid and (not wobbler or c in WOBBLERS): return c
    return order[0]
HIGHS = ['Metal Screech', 'Screamer', 'Metal Screech', 'Laser Zap']; high_i = 0
def drop(bar0, plan):
    global high_i
    for ph, phrase in enumerate(plan):
        for k, T in enumerate(phrase):
            bar = bar0 + ph * 4 + k; slots = T()
            long_x = any(v == 'X' and ln > 1 for v, st, ln, off, sy in slots)
            X = next_growl(wobbler=long_x); Y = next_growl(wobbler=any(v == 'Y' and ln > 1 for v, st, ln, off, sy in slots), avoid=(X,)); Z = next_growl(avoid=(X, Y))
            for v, st, ln, off, sy in slots:
                if v == 'H':
                    h = HIGHS[high_i % len(HIGHS)]; high_i += 1
                    ev('h_' + h.lower().replace(' ', '_'), h, 'high', b(bar, st), ln, (84 if h == 'Laser Zap' else 81 if h == 'Metal Screech' else 69) + off, 106)
                else:
                    growl(dict(X=X, Y=Y, Z=Z)[v], b(bar, st), ln, A + off, sy)
drop(DROP1, [[T1, T2, T3, T4], [T1, T5, T3, T4], [T6, T2, T3, T4], [T1, T2, T5, T4]])
drop(DROP2, [[T6, T5, T3, T4], [T1, T2, T6, T4], [T5, T2, T3, T4], [T6, T5, T2, T4]])
# drop 2 extras: a screaming lead over the third bar of each phrase, and random beeps
for ph in range(4):
    bar = DROP2 + ph * 4 + 2
    for st, ln, n in [(0, .45, 69), (0.5, .45, 72), (1, .9, 76), (2, .45, 75), (2.5, .45, 72), (3, .9, 69 if ph % 2 == 0 else 81)]: ev('h_lead', 'Screamer', 'high', b(bar, st), ln, n, 104)
for _ in range(14):
    bar = DROP2 + rnd.randrange(16); st = rnd.randrange(16) * .25
    ev('beep', 'Beep', 'fx', b(bar, st), .1, rnd.choice([93, 96, 100, 105]), 96)
# a choir stab at the top of each phrase, for air above the bass
for bar in list(range(DROP1, BREAK, 4)) + list(range(DROP2, OUTRO, 4)):
    for k, n in enumerate((57, 60, 64)): ev('ooh%d' % k, 'Choir Ooh', 'pad', b(bar), 3.5, n + 12, 92)

# ---- intro: a drone, a bell tolling, a music box, a low voice -----------------------------------------------------------
ev('drone', 'Dark Drone', 'pad', b(0), 15.9, A, 96); ev('drone', 'Dark Drone', 'pad', b(4), 15.9, A, 100)
for k, n in enumerate((69, 76)): ev('ghost%d' % k, 'Ghost Pad', 'pad', b(0), 31.5, n, 90)
for bar in (0, 4): ev('bell', 'Church Bell', 'bell', b(bar), 8.0, 57, 104)
BOX = [(0, .5, 81), (0.5, .5, 84), (1, .5, 83), (1.5, .5, 88), (2, 1, 87), (3, 1, 84)]
for bar, up in ((2, 0), (6, 0)):
    for st, ln, n in BOX: ev('box', 'Music Box', 'box', b(bar, st), ln, n + up, 96)
for st, ln, n in [(0, .5, 81), (0.5, .5, 84), (1, .5, 88), (1.5, .5, 91), (2, 2, 93)]: ev('box', 'Music Box', 'box', b(7, st), ln, n, 100)
VOX = [(b(4), 3.5, 57, 380), (b(6), 1.9, 60, 700), (b(6, 2), 1.9, 59, 330)]
for st, ln, n, cut in VOX:
    setp('vox', st - 0.02, 'cutoff', cut); ev('vox', 'Deep Vocal Synth', 'vox', st, ln, n, 106)
growl('Vowel Yoi', b(7, 2), .9, A, [(0, 4)], 100); growl('Vowel Yoi', b(7, 3), .9, A + 3, [(0, 5)], 104)       # a taste of what is coming
# ---- build: a riser, a growl climbing, then a zap and one beat of silence ---------------------------------------------------
ev('riser', 'Noise Riser', 'riser', b(BUILD), 14.0, 60, 110)
for k, n in enumerate([45, 48, 52]): growl('Rise Wobble', b(BUILD + k), 3.9, n, [(0, 3)], 112)
growl('Rise Wobble', b(BUILD + 3), 1.9, 57, [(0, 4)], 118)
ev('siren', 'Siren', 'fx', b(BUILD + 2), 5.9, 69, 96)
ev('h_laser_zap', 'Laser Zap', 'high', b(BUILD + 3, 2), .9, 84, 110)
# ---- break: the low sine wobble alone, the bowl, the music box and the voice --------------------------------------------------
ev('g_sub_wobble', 'Sub Wobble', 'growl', b(BREAK), 7.9, 45, 116); ev('g_sub_wobble', 'Sub Wobble', 'growl', b(BREAK + 2), 3.9, 48, 116); ev('g_sub_wobble', 'Sub Wobble', 'growl', b(BREAK + 3), 3.9, 46, 116)
param('g_sub_wobble', grit=0.4)
ev('bowl', 'Singing Bowl', 'bell', b(BREAK), 15.5, 69, 100)
for k, n in enumerate((69, 76)): ev('ghost%d' % k, 'Ghost Pad', 'pad', b(BREAK), 15.5, n, 90)
for bar in (BREAK + 1, BREAK + 3):
    for st, ln, n in BOX: ev('box', 'Music Box', 'box', b(bar, st), ln, n, 96)
for st, ln, n, cut in [(b(BREAK), 3.5, 57, 380), (b(BREAK + 2), 1.9, 60, 700), (b(BREAK + 2, 2), 1.9, 58, 330)]:
    setp('vox', st - 0.02, 'cutoff', cut); ev('vox', 'Deep Vocal Synth', 'vox', st, ln, n, 106)
ev('riser', 'Noise Riser', 'riser', b(BUILD2), 7.0, 60, 110)
for k, n in enumerate([45, 48, 52]): growl('Rise Wobble', b(BUILD2, k * 2), 1.9, n, [(0, 4)], 114)
ev('h_laser_zap', 'Laser Zap', 'high', b(BUILD2 + 1, 2.5), .45, 84, 110)
# ---- outro: one last hit that dies away ----------------------------------------------------------------------------------------
growl('FM Growl', b(OUTRO), 3.9, A, [(0, 4), (2, 3)], 118)
ev('drone', 'Dark Drone', 'pad', b(OUTRO), 7.5, A, 100); ev('bell', 'Church Bell', 'bell', b(OUTRO), 8.0, 57, 110)

# ---- scores ---------------------------------------------------------------------------------------------------------------------
used = set(); info = {}
for part, p in sorted(parts.items()):
    notes = sorted(p['notes'])
    if part not in legato:
        for k in range(len(notes) - 1):
            st, ln, n, v = notes[k]; gap = notes[k + 1][0] - st
            if ln > gap - 0.02: notes[k] = (st, max(0.05, gap - 0.02), n, v)
    with open(os.path.join(SC, part + '.score'), 'w') as f:
        f.write('bpm %g\n' % BPM)
        if p['preset'] is not None:
            idx, vals = PRESETS[p['preset']]; used.add(p['preset']); f.write('factory %d\n' % idx)
            if vals.get('delayOn', 0) >= 1: f.write('param delayTime %.1f\n' % (60000.0 / BPM * 0.75))
        f.write('param poly 0\nparam dynamics 2\nparam octave 0\nparam gain -6\n')
        for k, v in over.get(part, {}).items(): f.write('param %s %s\n' % (k, v))
        for (beat, pid, val) in sorted(sets.get(part, []), key=lambda t: t[0]): f.write('set %.4f %s %s\n' % (max(0.0, beat), pid, val))
        for (st, ln, n, v) in notes: f.write('note %.4f %.4f %d %d\n' % (st, ln, n, v))
        f.write('length %d\n' % ((END + 2) * 4))
    info[part] = dict(role=p['role'], preset=p['preset'], notes=len(notes))
json.dump(dict(bpm=BPM, sections=dict(INTRO=INTRO, BUILD=BUILD, DROP1=DROP1, BREAK=BREAK, BUILD2=BUILD2, DROP2=DROP2, OUTRO=OUTRO, END=END), parts=info),
          open(os.path.join(D, 'song.json'), 'w'), indent=1)
print('%d parts, %d presets, %.1f s' % (len(parts), len(used), END * 240.0 / BPM))
print(', '.join('%s(%d)' % (k, v['notes']) for k, v in sorted(info.items())))
