# "Skweepy Dawn": warm, deep house at 122 BPM in D major. Everything pitched is Skweepy Cheep; the angels play FM
# (operators A/B on the left angel, C/D on the right), the lead is breath-driven like a NuRAD would play it,
# and the eye (the sampler) answers with a real flute. Drums are CC0 samples (mixed in mix.py).
import json, os, math
BPM = 122
D = os.path.dirname(os.path.abspath(__file__)); SC = os.path.join(D, 'scores')
FL = os.path.join(D, '..', 'track4', 'flutes', 'ready'); GT = os.path.join(D, '..', 'track4', 'guitars', 'ready')
DOT8 = round(60000.0 / BPM * 0.75, 1)
INTRO, A, B, BREAK, C, OUTRO, END = 0, 8, 16, 24, 28, 36, 40
def b(bar, beat=0.0): return bar * 4 + beat
CH = [dict(keys=(54, 57, 61, 64), bass=38), dict(keys=(54, 57, 59, 62), bass=35), dict(keys=(54, 55, 59, 62), bass=31), dict(keys=(52, 55, 57, 62), bass=33)]
def ch(bar): return CH[bar % 4]

def fm(a=None, b_=None, c=None, d=None, **matrix):
    out = {}
    for letter, op in zip('ABCD', (a, b_, c, d)):
        for k, v in (op or {}).items(): out['op%s%s' % (letter, k)] = v
    out.update(matrix); return out
P = {}
OFF1 = dict(osc1On=0)
P['keys'] = dict(OFF1, osc2On=1, osc2Fm=1, osc2Level=1.0, osc3On=1, osc3Fm=1, osc3Level=0.5, osc3Detune=5, dynamics=2,
    **fm(dict(Ratio=1, Out=1, Attack=2, Decay=900, Sustain=0.2, Release=180), dict(Ratio=1, Out=0, Attack=1, Decay=500, Sustain=0.15, Release=180, Breath=0.6, Key=-0.3),
         dict(Ratio=2, Out=0.6, Attack=2, Decay=700, Sustain=0.15, Release=180), dict(Ratio=14, Out=0, Attack=1, Decay=110, Sustain=0, Release=80, Breath=0.8, Key=-0.4),
         fmBA=0.34, fmDC=0.24),
    lfoOn=1, lfoShape=0, lfoRate=4.6, lfoToAmp=0.12, ampAttack=2, ampDecay=400, ampSustain=1, ampRelease=300, reverb=0.3)
P['bass'] = dict(OFF1, osc2On=1, osc2Fm=1, osc2Level=1.0, osc3On=1, osc3Wave=0, osc3Level=0.6, osc3Semis=0, dynamics=2,
    **fm(dict(Ratio=1, Out=1, Attack=2, Decay=500, Sustain=0.5, Release=90), dict(Ratio=1, Out=0, Attack=1, Decay=140, Sustain=0.08, Release=80, Breath=0.5), fmBA=0.46, fmBB=0.2),
    filterOn=1, filterType=1, cutoff=900, resonance=0.1, breathCutoff=0, keyTrack=0.3, ampAttack=3, ampRelease=120, glideMode=1, glide=30)
P['lead'] = dict(OFF1, osc2On=1, osc2Fm=1, osc2Level=1.0, osc3On=1, osc3Fm=1, osc3Level=0.3, osc3Semis=12, noiseLevel=0.025,
    **fm(dict(Ratio=1, Out=1, Attack=25, Decay=400, Sustain=1, Release=180), dict(Ratio=1, Out=0, Attack=40, Decay=500, Sustain=0.8, Release=180, Breath=0.9, Key=-0.2),
         dict(Ratio=1, Out=1, Attack=40, Decay=400, Sustain=1, Release=200), dict(Ratio=3, Out=0, Attack=10, Decay=300, Sustain=0.5, Release=150, Breath=1.0),
         fmBA=0.33, fmBB=0.28, fmDC=0.18),
    lfoOn=1, lfoShape=0, lfoRate=5.3, lfoToPitch=0.012, lfoDelay=350, filterOn=1, filterType=1, cutoff=1800, resonance=0.1, breathCutoff=0.35,
    keyTrack=0.5, ampAttack=20, ampDecay=300, ampSustain=1, ampRelease=180, glideMode=1, glide=45, reverb=0.32, delayOn=1, delayTime=DOT8,
    delayFeedback=0.3, delayMix=0.14, breathSmooth=14)
P['str'] = dict(OFF1, osc2On=1, osc2Fm=1, osc2Level=1.0, osc2Detune=-8, osc3On=1, osc3Fm=1, osc3Level=1.0, osc3Detune=9, dynamics=2,
    **fm(dict(Ratio=1, Out=1, Attack=280, Decay=900, Sustain=0.9, Release=700), dict(Ratio=1, Out=0, Attack=350, Decay=1200, Sustain=0.7, Release=600, Key=-0.25),
         dict(Ratio=1, Out=1, Attack=320, Decay=900, Sustain=0.9, Release=700), dict(Ratio=2, Out=0, Attack=400, Decay=1200, Sustain=0.6, Release=600, Key=-0.3),
         fmBA=0.30, fmBB=0.52, fmDC=0.24, fmDD=0.45),
    lfoOn=1, lfoShape=0, lfoRate=5.0, lfoToPitch=0.008, lfoDelay=450, filterOn=1, filterType=1, cutoff=2600, resonance=0.1, breathCutoff=0,
    keyTrack=0.4, ampAttack=200, ampDecay=600, ampSustain=1, ampRelease=700, reverb=0.4)
P['bell'] = dict(OFF1, osc2On=1, osc2Fm=1, osc2Level=1.0, osc3On=1, osc3Fm=1, osc3Level=0.3, osc3Semis=12, dynamics=2,
    **fm(dict(Ratio=1, Out=1, Attack=1, Decay=1600, Sustain=0, Release=900), dict(Ratio=3.5, Out=0, Attack=1, Decay=900, Sustain=0, Release=600, Breath=0.5),
         dict(Ratio=1, Out=1, Attack=1, Decay=900, Sustain=0, Release=600), dict(Ratio=5.01, Out=0, Attack=1, Decay=300, Sustain=0, Release=200),
         fmBA=0.42, fmDC=0.3),
    ampAttack=1, ampDecay=400, ampSustain=1, ampRelease=900, reverb=0.4, delayOn=1, delayTime=DOT8, delayFeedback=0.42, delayMix=0.28)
# ukulele: a short FM pluck (a bright 3:1 modulator that dies fast), four strings strummed down and up
P['uke'] = dict(OFF1, osc2On=1, osc2Fm=1, osc2Level=1.0, osc3On=1, osc3Fm=1, osc3Level=0.35, osc3Semis=12, dynamics=2,
    **fm(dict(Ratio=1, Out=1, Attack=1, Decay=520, Sustain=0, Release=180), dict(Ratio=3, Out=0, Attack=1, Decay=70, Sustain=0.04, Release=60, Breath=0.6, Key=-0.3),
         dict(Ratio=1, Out=1, Attack=1, Decay=260, Sustain=0, Release=120), dict(Ratio=4, Out=0, Attack=1, Decay=40, Sustain=0, Release=40, Breath=0.7),
         fmBA=0.40, fmDC=0.30),
    filterOn=1, filterType=1, cutoff=5200, resonance=0.12, breathCutoff=0, keyTrack=0.4, ampAttack=1, ampDecay=400, ampSustain=1, ampRelease=160, reverb=0.22)
UKE = [(69, 74, 78, 81), (71, 74, 78, 83), (71, 74, 79, 83), (69, 73, 76, 81)]          # D, Bm, G, A in ukulele range
def strum(bar, vel=96):
    chord = UKE[bar % 4]
    for st, down, dv in [(0.0, True, 0), (1.0, True, -8), (1.5, False, -14), (2.5, False, -12), (3.0, True, -4), (3.5, False, -14)]:
        order = range(4) if down else range(3, -1, -1)
        for j, k in enumerate(order): ev('uke%d' % k, b(bar, st) + 0.022 * j, 0.42, chord[k] + (0, 0, 0, 12, 0, -12, 0, 12)[bar % 8], vel + dv - 2 * j)
def fitted(name, fallback, **extra):
    path = os.path.join(D, '..', 'fit', name + '_preset.json')
    d = dict(json.load(open(path))) if os.path.exists(path) else dict(fallback)
    d.update(extra); return d
P['vln'] = fitted('violin', dict(OFF1, osc2On=1, osc2Fm=1, osc2Level=1.0, osc3On=1, osc3Fm=1, osc3Level=0.5,
    **fm(dict(Ratio=1, Out=1, Attack=60, Decay=600, Sustain=1, Release=160), dict(Ratio=1, Out=0, Attack=70, Decay=600, Sustain=0.9, Release=160, Breath=0.8, Key=-0.3),
         dict(Ratio=2, Out=1, Attack=60, Decay=600, Sustain=1, Release=160), dict(Ratio=3, Out=0, Attack=40, Decay=500, Sustain=0.7, Release=140, Breath=0.9, Key=-0.3),
         fmBA=0.34, fmBB=0.5, fmDC=0.25)),
    lfoOn=1, lfoShape=0, lfoRate=5.6, lfoToPitch=0.016, lfoDelay=220, glideMode=1, glide=35, reverb=0.3, breathSmooth=12)
P['air'] = dict(OFF1, osc2On=0, noiseLevel=1, filterOn=1, filterType=2, cutoff=900, resonance=0.25, keyTrack=0, breathCutoff=0, dynamics=2,
    lfoOn=1, lfoShape=1, lfoSync=1, lfoToCutoff=0.25, ampAttack=1800, ampDecay=400, ampSustain=1, ampRelease=1500, reverb=0.4)
FZ = {60: 'C3', 64: 'E3', 69: 'A3', 72: 'C4', 76: 'E4', 81: 'A4', 84: 'C5', 88: 'E5', 93: 'A5', 96: 'C6'}; SAMPLE_OF = {}
FZS = {69: 'A3', 72: 'C4', 76: 'E4', 81: 'A4', 84: 'C5', 88: 'E5', 93: 'A5', 96: 'C6'}        # short notes
for root, tag in FZ.items():
    P['fl%d' % root] = dict(osc1On=1, osc2On=0, sampleLoop=1, sampleStart=0.03, sampleEnd=0.97, sampleRoot=root, osc1Level=1, dynamics=2,
                            ampAttack=40, ampDecay=300, ampSustain=1, ampRelease=260, reverb=0.4)
    SAMPLE_OF['fl%d' % root] = os.path.join(FL, 'sus_%s.wav' % tag)
P['gtrh'] = dict(osc1On=1, osc2On=0, sampleLoop=0, sampleStart=0, sampleEnd=1, sampleRoot=71, dynamics=2, ampAttack=1, ampDecay=900, ampSustain=0.6,
                 ampRelease=400, reverb=0.4, delayOn=1, delayTime=DOT8, delayFeedback=0.35, delayMix=0.25)
SAMPLE_OF['gtrh'] = os.path.join(GT, 'guit_harmonics.wav')
for root, tag in FZS.items():                    # short flute notes for the house riffs
    P['fs%d' % root] = dict(osc1On=1, osc2On=0, sampleLoop=0, sampleStart=0, sampleEnd=1, sampleRoot=root, osc1Level=1, dynamics=2,
                            ampAttack=1, ampDecay=300, ampSustain=1, ampRelease=90, reverb=0.35, delayOn=1, delayTime=DOT8, delayFeedback=0.3, delayMix=0.2)
    SAMPLE_OF['fs%d' % root] = os.path.join(FL, 'stac_%s.wav' % tag)

parts = {}; ccs = {}
def ev(part, st, ln, note, vel=96): parts.setdefault(part, []).append((st, ln, note, vel))
def cc(part, beat, num, val): ccs.setdefault(part, []).append((beat, num, max(0, min(127, int(round(val))))))

STABS = ((0.0, 0.4, 0), (0.75, 0.25, -8), (1.5, 0.4, -2), (2.5, 0.3, -4), (3.0, 0.3, -10), (3.75, 0.22, -6))     # piano-house syncopation
def comp(bar, vel=92, pattern=STABS):
    for st, ln, dv in pattern:
        for k, n in enumerate(ch(bar)['keys']): ev('keys%d' % k, b(bar, st) + 0.012 * k, ln, n + 12 + (0, 0, 12, 0, 0, -12, 12, 0)[bar % 8], vel + dv - 3 * k)
def hold(bar, vel=74):
    for k, n in enumerate(ch(bar)['keys']): ev('keys%d' % k, b(bar) + 0.03 * k, 3.6, n + 12, vel - 3 * k)
def bassline(bar, vel=104):
    r = ch(bar)['bass']
    for st, ln, iv in [(0.0, 0.22, 0), (0.75, 0.2, 0), (1.5, 0.22, 12), (2.0, 0.22, 0), (2.75, 0.2, 24 if bar % 4 == 3 else 0), (3.5, 0.3, 7 if bar % 2 else 12)]:
        ev('bass', b(bar, st), ln, r + iv, vel)
def pad(bar, vel=80):
    for k, n in enumerate(ch(bar)['keys'][1:]): ev('str%d' % k, b(bar) + 0.02, 3.96, n + 12, vel)
def breath_note(part, st, ln, peak=104, start=52, end=70, legato=False):
    """a breath swell for one note: rises to the peak in the first third, eases off, then falls at the end"""
    steps = max(4, int(ln * 8))
    for i in range(steps + 1):
        u = i / steps
        v = start + (peak - start) * math.sin(min(1.0, u / 0.35) * math.pi / 2) if u < 0.35 else peak + (end - peak) * ((u - 0.35) / 0.65) ** 1.3
        cc(part, st + u * ln, 2, v)
    if not legato: cc(part, st + ln + 0.02, 2, 0)
def phrase(bar0, notes, part='lead', transpose=0, peak=104):
    """notes: (beat, length, midi, slur_into_next)"""
    for i, (st, ln, n, slur) in enumerate(notes):
        t0 = b(bar0) + st
        ev(part, t0, ln + (0.08 if slur else -0.06), n + transpose, 100)
        breath_note(part, t0, ln, peak=peak + (6 if n >= 81 else 0), start=48 if not (i and notes[i - 1][3]) else 78, legato=slur)
MEL_A = [(0, 2, 78, True), (2, 1, 81, True), (3, 1, 83, False),          (4, 1.5, 81, True), (5.5, 0.5, 78, True), (6, 2, 74, False),
         (8, 1, 71, True), (9, 1, 74, True), (10, 1, 76, True), (11, 1, 78, False),   (12, 3, 76, False),
         (16, 1, 78, True), (17, 1, 81, True), (18, 2, 86, False),          (20, 1.5, 85, True), (21.5, 0.5, 83, True), (22, 2, 81, False),
         (24, 1, 79, True), (25, 1, 83, True), (26, 1, 81, True), (27, 1, 78, False),  (28, 1, 76, True), (29, 3, 74, False)]
MEL_B = [(0, 1, 81, True), (1, 1, 83, True), (2, 2, 86, False),           (4, 1, 85, True), (5, 0.5, 86, True), (5.5, 0.5, 85, True), (6, 2, 81, False),
         (8, 1.5, 83, True), (9.5, 0.5, 81, True), (10, 1, 79, True), (11, 1, 78, False), (12, 2, 76, True), (14, 2, 81, False),
         (16, 1, 86, True), (17, 1, 88, True), (18, 2, 90, False),          (20, 1, 88, True), (21, 1, 86, True), (22, 2, 85, False),
         (24, 1, 83, True), (25, 1, 86, True), (26, 1, 85, True), (27, 1, 81, False),  (28, 4, 78, False)]
VLN_A = [(0, 1, 62, True), (1, 1, 66, True), (2, 1, 69, True), (3, 1, 74, False),   (4, 2, 78, True), (6, 1, 74, True), (7, 1, 71, False),
         (8, .5, 67, True), (8.5, .5, 71, True), (9, .5, 74, True), (9.5, .5, 79, True), (10, 1, 83, True), (11, 1, 86, False),   (12, 2, 85, True), (14, 2, 88, False),
         (16, 1.5, 90, True), (17.5, .5, 86, True), (18, 1, 81, True), (19, 1, 78, False),   (20, 1, 74, True), (21, 1, 71, True), (22, 1, 66, True), (23, 1, 62, False),
         (24, 2, 55, True), (26, 1, 59, True), (27, 1, 62, False),   (28, 1, 64, True), (29, 1, 69, True), (30, 1, 73, True), (31, 1, 76, False)]
VLN_B = [(0, 1, 81, True), (1, 1, 78, True), (2, 2, 86, False),   (4, 1, 83, True), (5, 1, 90, True), (6, 2, 86, False),
         (8, .5, 79, True), (8.5, .5, 83, True), (9, .5, 86, True), (9.5, .5, 91, True), (10, 2, 95, False),   (12, 1, 93, True), (13, 1, 88, True), (14, 1, 85, True), (15, 1, 81, False),
         (16, 1, 62, True), (17, 1, 69, True), (18, 1, 78, True), (19, 1, 86, False),   (20, 1, 59, True), (21, 1, 66, True), (22, 1, 74, True), (23, 1, 83, False),
         (24, 1, 55, True), (25, 1, 62, True), (26, 1, 71, True), (27, 1, 79, False),   (28, 1, 57, True), (29, 1, 64, True), (30, 1, 73, True), (31, .5, 81, True), (31.5, .5, 88, False)]
def octaves(notes, shifts):                     # move whole bars by octaves: shifts[bar] in semitones
    return [(st, ln, n + shifts[int(st // 4) % len(shifts)], slur) for st, ln, n, slur in notes]
def flute(st, ln, note, vel=84):
    z = min(FZ, key=lambda r: abs(r - note)); ev('fl%d' % z, st, ln, note, vel)
def riff(bar, notes, vel=92):                   # short flute hits: (beat, midi)
    for st, n in notes:
        z = min(FZS, key=lambda r: abs(r - n)); ev('fs%d' % z, b(bar, st), 0.22, n, vel)
def bells(bar, vel=62, pat=(0, 2, 3, 2, 1, 2, 3, 1)):
    for i in range(16): ev('bell', b(bar, i * 0.25), 0.2, ch(bar)['keys'][pat[i % len(pat)]] + 12 + 12 * ((i // 4 + bar) % 3) + (12 if i % 8 >= 6 else 0), vel + 5 * (i % 4 == 0))
RIFF_A = [(0.5, 86), (1.0, 90), (1.5, 93), (2.75, 90), (3.5, 86)]
RIFF_B = [(0.5, 93), (0.75, 90), (1.5, 86), (2.5, 88), (3.0, 90), (3.5, 93)]
RIFF_LOW = [(0.5, 69), (1.0, 66), (1.5, 62), (2.5, 64), (2.75, 66), (3.5, 62)]          # the flute drops to its low register
RIFF_DIVE = [(0.5, 86), (1.0, 81), (1.5, 78), (2.0, 74), (2.5, 69), (3.0, 66), (3.5, 62)]  # a run from high to low

# ---- intro: the groove assembles; held FM piano, bells, air ----------------------------------------------------
for bar in range(INTRO, A):
    if bar < 4: hold(bar, 70)
    else: comp(bar, 84); bassline(bar, 96)
    for i, k in enumerate([3, 2, 1, 2]): ev('bell', b(bar, i) + 0.5, 0.4, ch(bar)['keys'][k] + 24, 66)
ev('air', b(INTRO + 4), 15.5, 60, 90)
ev('gtrh', b(INTRO + 7, 2.0), 1.5, 78, 80)
# ---- A: full house groove, the breath-played lead, flute riffs answering ----------------------------------------
for bar in range(A, B): comp(bar); bassline(bar)
for bar in range(A + 4, B): strum(bar, 92)
phrase(A, octaves(MEL_A, [0, 0, -12, -12, 0, 0, 12, 0]))
phrase(A, VLN_A, part='vln', peak=100)
riff(A + 3, RIFF_A); riff(A + 7, RIFF_LOW, 100)
for bar in range(A + 1, B, 2): ev('bell', b(bar, 3.0), 0.4, 90, 70); ev('bell', b(bar, 3.5), 0.4, 93, 66)
# ---- B: strings, bell arps, the melody climbs; the flute doubles the long notes ----------------------------------
for bar in range(B, BREAK): comp(bar, 94); bassline(bar, 106); pad(bar, 80); bells(bar); strum(bar, 96)
phrase(B, octaves(MEL_B, [0, 0, 0, -12, -12, 0, 0, 12]), peak=110)
phrase(B, VLN_B, part='vln', peak=104)
for st, ln, n, _ in MEL_B:
    if ln >= 1.5:
        k_ = int(st // 4)
        flute(b(B) + st + 0.25, ln - 0.3, (n + 12 if n < 86 else n) if k_ % 2 == 0 else n - 12 - (12 if n >= 86 else 0), 80 if k_ % 2 == 0 else 96)
riff(B + 3, RIFF_DIVE, 98); riff(B + 7, RIFF_LOW, 100)
# ---- break: no kick; strings, held piano, the lead alone, air rising ---------------------------------------------
for bar in range(BREAK, C): hold(bar, 76); pad(bar, 86); strum(bar, 84)
phrase(BREAK, [(0, 3, 86, True), (3, 1, 85, False), (4, 2, 83, True), (6, 2, 81, False), (8, 2, 79, True), (10, 2, 83, False), (12, 3.5, 81, False)], peak=102)
phrase(BREAK, [(0, 2, 62, True), (2, 2, 69, False), (4, 2, 59, True), (6, 2, 66, False), (8, 1, 55, True), (9, 1, 62, True), (10, 2, 71, False), (12, 1, 57, True), (13, 1, 64, True), (14, .5, 73, True), (14.5, .5, 81, True), (15, 1, 88, False)], part='vln', peak=96)
ev('air', b(BREAK), 15.5, 60, 100)
for bar, n in zip(range(BREAK, C), (62, 59 + 12, 67, 64)): flute(b(bar) + 0.1, 3.7, n if n >= 60 else n + 12, 98)          # a low flute line under the lead
for i in range(16): ev('bell', b(C - 1, i * 0.25), 0.2, 74 + [0, 4, 7, 11][i % 4] + 12 * (i // 8), 58 + 3 * i)
# ---- C: everything; the first melody an octave up with the flute, riffs every other bar --------------------------
for bar in range(C, OUTRO): comp(bar, 96); bassline(bar, 108); pad(bar, 82); bells(bar, 64, (3, 1, 2, 0, 2, 1, 3, 2)); strum(bar, 98)
phrase(C, octaves(MEL_B, [-12, 0, 0, 12, 0, -12, 0, 12]), peak=112)
phrase(C, octaves(VLN_B, [0, 0, 0, 0, 12, 12, 12, 12]) , part='vln', peak=106)
for st, ln, n, _ in MEL_A:
    if ln >= 1.0: flute(b(C) + st, ln - 0.1, n + 12, 76)
for bar, r_ in zip(range(C + 1, OUTRO, 2), (RIFF_A, RIFF_DIVE, RIFF_LOW, RIFF_DIVE)): riff(bar, r_, 98)
# ---- outro: the groove thins to the last chord -----------------------------------------------------------------------
for bar in range(OUTRO, OUTRO + 2): comp(bar, 84); bassline(bar, 96); strum(bar, 86)
for j, n in enumerate((69, 74, 78, 81)): ev('uke%d' % j, b(OUTRO + 3) + 0.05 * j, 3.0, n, 90)
for bar in range(OUTRO, OUTRO + 3): pad(bar, 72)
phrase(OUTRO, [(0, 2, 78, True), (2, 2, 81, False), (4, 1, 83, True), (5, 1, 81, True), (6, 2, 78, False), (8, 4, 74, False)], peak=98)
phrase(OUTRO, [(0, 1, 66, True), (1, 1, 74, True), (2, 2, 86, False), (4, 2, 78, True), (6, 2, 66, False), (8, 2, 62, True), (10, 5, 50 + 12, False)], part='vln', peak=94)
for k, n in enumerate((62, 69, 73, 76)): ev('keys%d' % k, b(OUTRO + 3) + 0.05 * k, 6.0, n, 78)
for k, n in enumerate((69, 73, 76)): ev('str%d' % k, b(OUTRO + 3), 6.0, n, 70)
ev('bass', b(OUTRO + 3), 4.0, 38, 92)
flute(b(OUTRO + 3) + 0.5, 5.0, 62, 96)                    # the last word: a low D on the flute
for i, n in enumerate([86, 90, 93, 98]): ev('bell', b(OUTRO + 3, 0.5 + i * 0.5), 1.0, n, 72 - 4 * i)

for name, notes in parts.items():
    base = name.rstrip('0123456789') if not (name.startswith('fl') or name.startswith('fs')) else name
    patch = dict(P[name] if name in P else P[base])
    with open(os.path.join(SC, name + '.score'), 'w') as f:
        f.write('bpm %d\n' % BPM)
        if name in SAMPLE_OF: f.write('sample "%s"\n' % SAMPLE_OF[name])
        f.write('param gain -6\n')
        for k, v in patch.items(): f.write('param %s %s\n' % (k, v))
        for (beat, num, val) in sorted(ccs.get(name, [])): f.write('cc %.4f %d %d\n' % (beat, num, val))
        for (st, ln, n, v) in sorted(notes): f.write('note %.4f %.4f %d %d\n' % (st, ln, n, v))
        f.write('length %d\n' % ((END + 1) * 4))
json.dump({'bpm': BPM, 'sections': dict(INTRO=INTRO, A=A, B=B, BREAK=BREAK, C=C, OUTRO=OUTRO, END=END, TAIL=END + 2), 'gap': [0, 0], 'parts': sorted(parts)}, open(os.path.join(D, 'song.json'), 'w'), indent=1)
print('parts:', ', '.join('%s(%d)' % (k, len(v)) for k, v in sorted(parts.items())))
