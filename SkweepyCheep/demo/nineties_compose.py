# "Skweepy 90s": pumping 90s house at 124 BPM in A minor, every pitched sound a factory preset picked at random for its role
# (organ, piano, bass, pad, stab, hook, acid, fx), plus a diva-style choir chop in the sampler. Drums: CC0 samples (mix.py).
import json, os, random, re
BPM = 124
D = os.path.dirname(os.path.abspath(__file__)); SC = os.path.join(D, 'scores')
SRC = '/home/user/Qr2/SkweepyCheep/Source/FactoryPresets.h'
NAMES = re.findall(r'^\s*\{ "([^"]+)",\s*(?://.*)?$', open(SRC).read(), re.M)
IDX = {n: i for i, n in enumerate(NAMES)}
rnd = random.Random(1990)
POOLS = dict(
    organ=['House Organ', 'M1 House Organ', 'Gospel Organ', 'Drawn Organ'],
    piano=['FM Piano', 'Rhodes Mk1', 'DX7 E.Piano', 'FM Keys', 'Wurly'],
    bass=['FM House Bass', 'French House Bass', 'Garage Bass', 'Synth Pop Bass', 'Minimoog Bass', 'Rubber Bass', 'Donk Bass'],
    pad=['Juno Pad', 'Seventies Strings', 'PWM Strings', 'Solina', 'Warm Analog', 'String Section'],
    stab=['Brass Stab', 'House Brass Hit', 'Jump Brass', 'Synth Brass'],
    hook=['Trance Lead', 'Future Pluck', 'Sharkfin Pluck', 'Bounce Pluck', 'Prophet Sync', 'CZ Phase Lead', 'FM Bell', 'Supersaw Lead', 'Glass Bell'],
    acid=['Acid 303'],
    fx=['Noise Riser', 'Hoover'])
PICK = {role: rnd.choice(pool) for role, pool in POOLS.items()}
PICK['hook2'] = rnd.choice([n for n in POOLS['hook'] if n != PICK['hook']])     # the last drop changes the hook's sound
for n in PICK.values(): assert n in IDX, n
def b(bar, beat=0.0): return bar * 4 + beat
parts = {}; sets = {}
def ev(part, st, ln, note, vel=100): parts.setdefault(part, []).append((st, ln, note, vel))
def setp(part, beat, pid, val): sets.setdefault(part, []).append((beat, pid, val))
ROLE = {}                                  # part -> preset name (or 'chop')
def part(name, role): ROLE[name] = PICK[role] if role in PICK else role; return name
# chords: Am7 - Fmaj7 - Dm7 - Em7 (one bar each)
CH = [dict(v=(57, 60, 64, 67), r=33), dict(v=(53, 57, 60, 64), r=29), dict(v=(57, 60, 62, 65), r=26), dict(v=(55, 59, 62, 64), r=28)]
def ch(bar): return CH[bar % 4]
STABS = [(0.0, 0.35), (0.75, 0.22), (1.5, 0.35), (2.5, 0.3), (3.0, 0.3), (3.75, 0.22)]
def piano(bar, vel=96):
    for st, ln in STABS:
        for k, n in enumerate(ch(bar)['v']): ev(part('piano%d' % k, 'piano'), b(bar, st) + 0.01 * k, ln, n + 12, vel - 3 * k)
def organ_bass(bar, vel=104):                  # the M1-style organ riff, an octave above the bass
    r = ch(bar)['r'] + 24
    for st, ln, iv in [(0, .3, 0), (.75, .2, 12), (1.5, .3, 0), (2.5, .2, 12), (3, .3, 0), (3.5, .3, 7)]:
        ev(part('organ', 'organ'), b(bar, st), ln, r + iv, vel)
def bass(bar, vel=108):                        # off-beat house bass: the kick takes the downbeat
    r = ch(bar)['r'] + 12
    for st, ln, iv in [(0.5, .35, 0), (1.5, .35, 0), (2.5, .35, 12 if bar % 2 else 0), (3.5, .3, 7)]:
        ev(part('bass', 'bass'), b(bar, st), ln, r + iv, vel)
def pad(bar, vel=84):
    for k, n in enumerate(ch(bar)['v'][1:]): ev(part('pad%d' % k, 'pad'), b(bar) + 0.02, 3.96, n + 12, vel)
def stab(bar, vel=104):
    for k, n in enumerate(ch(bar)['v'][1:]):
        for st in (0.75, 2.75): ev(part('stab%d' % k, 'stab'), b(bar, st), 0.3, n + 12, vel)
HOOK = [(0.0, .5, 76), (0.5, .5, 76), (1.0, .25, 74), (1.5, .5, 72), (2.5, .5, 69), (3.0, .5, 72),
        (4.0, .5, 76), (4.5, .5, 79), (5.0, .5, 77), (5.5, .5, 76), (6.5, .5, 74), (7.0, 1.0, 72)]
def hook(bar0, role='hook', reps=4, vel=104):
    for r in range(reps):
        for st, ln, n in HOOK: ev(part(role, role), b(bar0 + 2 * r) + st, ln, n + (12 if r == 3 and st >= 4 else 0), vel)
def acid(bar, vel=100):
    r = ch(bar)['r'] + 24
    pat = [0, 0, 12, 0, 3, 0, 15, 12, 0, 7, 0, 12, 10, 0, 12, 7]
    for i, iv in enumerate(pat):
        if i in (3, 11): continue
        ev(part('acid', 'acid'), b(bar) + i * 0.25, 0.3 if i % 4 == 1 else 0.2, r + iv, vel + (14 if i % 4 == 0 else 0))
    setp('acid', b(bar), 'cutoff', 180 + 90 * (bar % 8))           # the filter climbs over 8 bars
CHOIR = os.path.join(D, '..', 'track', 'drums', 'ambi_choir.wav')
def chop(bar, vel=104):                        # "diva" stabs: the choir sample, pitched to the chord
    n = ch(bar)['v'][3] + 12
    for st, ln in [(0.0, .25), (0.5, .25), (1.75, .4), (3.0, .25), (3.25, .4)]: ev(part('chop', 'chop'), b(bar, st), ln, n, vel)
# ---- the arrangement (bars) ------------------------------------------------------------------------------------------
INTRO, BUILD, DROP, BREAK, DROP2, END = 0, 8, 16, 24, 28, 40
for bar in range(0, 16): organ_bass(bar, 100)
for bar in range(BUILD, BREAK): piano(bar, 92 if bar < DROP else 98)
for bar in range(BUILD, BREAK): bass(bar)
for bar in range(0, END): pad(bar, 76 if bar < DROP else 84)
for bar in range(DROP, BREAK): stab(bar); chop(bar) if bar % 2 == 1 else None
hook(DROP, 'hook')
for bar in range(BREAK, DROP2): piano(bar, 84); acid(bar, 92)
ev(part('fx', 'fx'), b(BREAK + 2), 8.0, 64, 100)                        # the riser into the last drop
for bar in range(DROP2, END - 2): bass(bar, 112); piano(bar, 100); organ_bass(bar, 96); acid(bar, 100)
for bar in range(DROP2, END - 2): stab(bar) if bar >= DROP2 + 4 else None; chop(bar) if bar % 2 == 0 else None
hook(DROP2, 'hook2'); hook(DROP2 + 8, 'hook', reps=1)
for k, n in enumerate(ch(0)['v']): ev(part('piano%d' % k, 'piano'), b(END - 2), 6.0, n + 12, 96)
ev(part('bass', 'bass'), b(END - 2), 4.0, 45, 110)
# ---- scores ------------------------------------------------------------------------------------------------------------
CHOP = dict(osc1On=1, osc2On=0, osc3On=0, sampleLoop=0, sampleStart=0.15, sampleEnd=0.85, sampleRoot=72, osc1Detune=-47, dynamics=2, ampAttack=3,
            ampDecay=300, ampSustain=1, ampRelease=90, filterOn=1, filterType=1, cutoff=6000, reverb=0.3, delayOn=1, delayTime=round(60000.0 / BPM * 0.75, 1),
            delayFeedback=0.3, delayMix=0.2, poly=0)
for name, notes in parts.items():
    role = ROLE[name]
    with open(os.path.join(SC, name + '.score'), 'w') as f:
        f.write('bpm %d\n' % BPM)
        if role == 'chop':
            f.write('sample "%s"\n' % CHOIR)
            for k, v in CHOP.items(): f.write('param %s %s\n' % (k, v))
        else:
            f.write('factory %d\n' % IDX[role])
            f.write('param poly 0\n')                 # one note per part: every voice of a chord has its own part
            f.write('param dynamics 2\n')             # played by velocity (no breath controller in a score)
            if name == 'bass': f.write('param octave 0\n')   # the preset sits two octaves down; this line is written at pitch (73-110 Hz)
        f.write('param gain -6\n')
        for (beat, pid, val) in sorted(sets.get(name, []), key=lambda t: t[0]): f.write('set %.4f %s %s\n' % (beat, pid, val))
        for (st, ln, n, v) in sorted(notes): f.write('note %.4f %.4f %d %d\n' % (st, ln, n, v))
        f.write('length %d\n' % ((END + 2) * 4))
json.dump({'bpm': BPM, 'sections': dict(START=0, BUILD=BUILD, DROP=DROP, BREAK=BREAK, DROP2=DROP2, END=END, TAIL=END + 2), 'gap': [0, 0],
           'parts': sorted(parts), 'picks': PICK}, open(os.path.join(D, 'song.json'), 'w'), indent=1)
print('picks:', PICK)
print('parts:', ', '.join('%s(%d)' % (k, len(v)) for k, v in sorted(parts.items())))
