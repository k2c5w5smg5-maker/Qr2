# "Skweepy Everything": a random, all-over-the-place showcase at 122 BPM in D major. Everything pitched is Skweepy Cheep; the angels play FM
# (operators A/B on the left angel, C/D on the right), the lead is breath-driven like a NuRAD would play it,
# and the eye (the sampler) answers with a real flute. Drums are CC0 samples (mixed in mix.py).
import json, os, math
BPM = 122
D = os.path.dirname(os.path.abspath(__file__)); SC = os.path.join(D, 'scores')
FL = os.path.join(D, '..', 'track4', 'flutes', 'ready'); GT = os.path.join(D, '..', 'track4', 'guitars', 'ready')
import random
rnd = random.Random(2026)
DOT8 = round(60000.0 / BPM * 0.75, 1)
END = 40; SLOTS = 20                           # twenty two-bar slots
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

parts = {}; ccs = {}; sets = {}; sets_last = {}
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


# ---- more voices for the showcase: subtractive, wobble, growl, the big sine, horns, pads, 8-bit ----------------
P['robot'] = dict(OFF1, osc2On=1, osc2Wave=2, osc3On=1, osc3Wave=3, osc3Level=0.6, osc3Detune=6, filterOn=1, filterType=2, cutoff=900, resonance=0.55,
                  keyTrack=0.6, drive=0.3, breathCutoff=0.2, fltEnvAmount=0.25, fltAttack=30, fltDecay=250, fltSustain=0.4, lfoOn=1, lfoShape=1, lfoSync=3,
                  lfoToCutoff=0.18, ampAttack=3, ampRelease=90, glideMode=1, glide=35, flangerOn=1, flangerRate=0.2, flangerDepth=0.4, flangerFeedback=0.3,
                  flangerMix=0.2, delayOn=1, delayTime=DOT8, delayFeedback=0.28, delayMix=0.16, reverb=0.18)
P['chip'] = dict(OFF1, osc2On=1, osc2Wave=3, pulseWidth=0.25, osc3On=1, osc3Wave=3, osc3Semis=12, osc3Level=0.35, lfoOn=1, lfoShape=1, lfoRate=5.0,
                 lfoToPw=0.5, ampAttack=1, ampDecay=90, ampSustain=0.5, ampRelease=40, reverb=0.08)
P['horn'] = fitted('trumpet', dict(OFF1, osc2On=1, osc2Fm=1, osc2Level=1.0, osc3On=1, osc3Fm=1, osc3Level=0.6, osc3Detune=6,
    **fm(dict(Ratio=1, Out=1, Attack=35, Decay=500, Sustain=1, Release=140), dict(Ratio=1, Out=0, Attack=70, Decay=500, Sustain=0.85, Release=140, Breath=0.9, Key=-0.25),
         dict(Ratio=1, Out=1, Attack=40, Decay=500, Sustain=1, Release=140), dict(Ratio=2, Out=0, Attack=60, Decay=400, Sustain=0.7, Release=140, Breath=1.0, Key=-0.3),
         fmBA=0.42, fmBB=0.15, fmDC=0.30)),
    lfoOn=1, lfoShape=0, lfoRate=5.0, lfoToPitch=0.006, lfoDelay=300, glideMode=1, glide=25, reverb=0.28, breathSmooth=10)
P['hstab'] = dict(P['horn'], dynamics=2, reverb=0.3)
P['wpad'] = dict(OFF1, osc2On=1, osc2Wave=2, osc2Spread=16, osc2Level=0.8, osc3On=1, osc3Wave=2, osc3Semis=-12, osc3Spread=10, osc3Level=0.5, dynamics=2,
                 filterOn=1, filterType=1, cutoff=750, resonance=0.2, keyTrack=0.4, breathCutoff=0, lfoOn=1, lfoShape=1, lfoSync=2, lfoToCutoff=0.22,
                 ampAttack=420, ampDecay=800, ampSustain=0.9, ampRelease=900, flangerOn=1, flangerRate=0.1, flangerDepth=0.7, flangerFeedback=0.3,
                 flangerMix=0.35, reverb=0.4)
P['wob'] = dict(OFF1, osc2On=1, osc2Wave=2, osc2Spread=14, osc3On=1, osc3Wave=3, osc3Level=0.6, dynamics=2, filterOn=1, filterType=0, cutoff=190, resonance=0.45,
                drive=0.55, keyTrack=0.3, breathCutoff=0, lfoOn=1, lfoShape=0, lfoSync=4, lfoToCutoff=0.72, ampAttack=2, ampRelease=60, glideMode=1, glide=25,
                flangerOn=1, flangerRate=0.18, flangerDepth=0.5, flangerFeedback=0.45, flangerMix=0.2)
P['growl'] = dict(OFF1, osc2On=1, osc2Wave=2, osc3On=1, osc3Wave=3, osc3Level=0.6, dynamics=2, fmAmount=0.45, fmRatio=2, lfoOn=1, lfoShape=0, lfoSync=5,
                  lfoToFm=0.3, lfoToCutoff=0.4, filterOn=1, filterType=5, cutoff=700, resonance=0.6, drive=0.5, keyTrack=0.2, breathCutoff=0, grit=0.6,
                  ampAttack=1, ampRelease=35, flangerOn=1, flangerRate=0.22, flangerDepth=0.6, flangerFeedback=0.7, flangerMix=0.3)
P['sine'] = dict(OFF1, osc2On=1, osc2Wave=0, osc3On=1, osc3Wave=0, osc3Semis=12, osc3Level=0.45, dynamics=2, fmAmount=0.08, fmRatio=1, lfoOn=1, lfoShape=0,
                 lfoSync=4, lfoToAmp=0.8, lfoToPitch=0.07, lfoToFm=0.3, grit=0.25, ampAttack=6, ampRelease=120, glideMode=2, glide=140)
P['sub'] = dict(OFF1, osc2On=1, osc2Wave=0, osc3On=0, dynamics=2, ampAttack=4, ampRelease=70, glideMode=1, glide=30)
P['chip16'] = dict(OFF1, osc2On=1, osc2Wave=2, osc3On=1, osc3Wave=1, osc3Semis=12, osc3Level=0.4, dynamics=2, filterOn=1, filterType=1, cutoff=5200, resonance=0.2,
                   breathCutoff=0, ampAttack=2, ampDecay=300, ampSustain=0.4, ampRelease=120, delayOn=1, delayTime=DOT8, delayFeedback=0.35, delayMix=0.25, reverb=0.2)
P['bellm'] = dict(P['bell'])
for k_ in ('lead', 'vln', 'horn', 'robot', 'chip', 'bellm'): P[k_].pop('dynamics', None)

MEL1 = MEL_A + [(st + 32, ln, n, sl) for st, ln, n, sl in MEL_B]          # 16 bars, part 1
MEL2 = VLN_A + [(st + 32, ln, n, sl) for st, ln, n, sl in VLN_B]          # 16 bars, part 2
HOME = dict(lead=0, vln=0, horn=-12, robot=0, chip=12, bellm=12, flute=12)   # each instrument's comfortable octave for these lines
def play(inst, bar0, notes, shift, peak=104):
    if inst == 'flute':
        for st, ln, n, _ in notes: flute(b(bar0) + st, max(0.3, ln - 0.08), n + shift, 92)
    else:
        phrase(bar0, [(st, ln, n + shift, sl) for st, ln, n, sl in notes], part=inst, peak=peak)
def fit_range(notes, shift, lo, hi):          # keep a line inside an instrument's range by octaves
    top = max(n for _, _, n, _ in notes) + shift; bot = min(n for _, _, n, _ in notes) + shift
    while top > hi: shift -= 12; top -= 12; bot -= 12
    while bot < lo: shift += 12; bot += 12
    return shift
RANGE = dict(lead=(55, 98), vln=(55, 100), horn=(52, 88), robot=(50, 96), chip=(60, 108), bellm=(60, 108), flute=(60, 100))
plan = []
mel_pool = ['lead', 'vln', 'horn', 'flute', 'robot', 'chip', 'bellm']; bass_pool = ['fm', 'wob', 'growl', 'sine', 'fm', 'wob']
chord_pool = ['keys', 'uke', 'wpad', 'horns', 'strings', 'keys', 'uke']; arp_pool = ['bell', 'chip16', None, 'bell']
last = dict(m1=None, m2=None, bass=None, chord=None)
def pick(pool, avoid):
    while True:
        c = rnd.choice(pool)
        if c not in avoid: return c
for s in range(SLOTS):
    bar = 2 * s; frag = (bar - 4) % 16 * 4
    if s < 2:   slot = dict(m1=None, m2=None, bass='fm' if s == 1 else None, chord='wpad', arp='bell', drums='intro')
    elif s == SLOTS - 1: slot = dict(m1=None, m2=None, bass=None, chord='end', arp=None, drums='end')
    elif s in (9, 14): slot = dict(m1=pick(['vln', 'flute', 'lead'], [last['m1']]), m2=pick(['horn', 'lead', 'vln'], [last['m2']]), bass='sine', chord='strings', arp=None, drums='break')
    else:
        slot = dict(m1=pick(mel_pool, [last['m1']]), bass=pick(bass_pool, [last['bass']]), chord=pick(chord_pool, [last['chord']]), arp=rnd.choice(arp_pool), drums='house')
        slot['m2'] = pick(mel_pool, [slot['m1'], last['m2']]) if rnd.random() < 0.75 else None
        if slot['bass'] in ('wob', 'growl'): slot['drums'] = 'half'
    if slot['m1'] == slot['m2']: slot['m2'] = None
    slot['o1'] = rnd.choice([-12, 0, 0, 12]); slot['o2'] = rnd.choice([-12, 0, 12, 12])
    plan.append(slot); last.update({k: slot[k] for k in last})
    # ---- melody: two parts, each on this slot's instrument and octave ------------------------------------
    for key, src_, okey in (('m1', MEL1, 'o1'), ('m2', MEL2, 'o2')):
        inst = slot[key]
        if inst is None: continue
        notes = [(st - frag, ln, n, sl) for st, ln, n, sl in src_ if frag <= st < frag + 8]
        if not notes: continue
        notes[-1] = notes[-1][:3] + (False,)
        shift = fit_range(notes, HOME[inst] + slot[okey], *RANGE[inst]); play(inst, bar, notes, shift)
    # ---- bass ---------------------------------------------------------------------------------------------------
    for bb in (bar, bar + 1):
        r = ch(bb)['bass']
        if slot['bass'] == 'fm': bassline(bb, 104)
        elif slot['bass'] == 'wob':
            for k, v in dict(lfoSync=rnd.choice([3, 4, 4, 5, 6]), lfoShape=rnd.choice([0, 0, 1, 4]), filterType=rnd.choice([0, 0, 5, 1]), cutoff=rnd.choice([190, 240, 700])).items():
                if k == 'cutoff' : v = 700 if sets_last.get('filterType') == 5 else v if v != 700 else 190
                sets.setdefault('wob', []).append((b(bb) - 0.05, k, v)); sets_last[k] = v
            ev('wob', b(bb), 3.8, r + 12, 118); ev('sub', b(bb), 3.8, r if r >= 33 else r + 12, 108)
        elif slot['bass'] == 'growl':
            t = b(bb)
            for k in range(4): ev('growl', t + 0.25 * k, 0.16, r + 12, 122)
            for k in range(2): ev('growl', t + 1.0 + 0.5 * k, 0.36, r + 12, 122)
            ev('growl', t + 2.0, 1.9, r + 12, 122); ev('sub', t, 3.8, r if r >= 33 else r + 12, 108)
        elif slot['bass'] == 'sine':
            t = b(bb); n0 = r + 12
            sets.setdefault('sine', []).append((t - 0.03, 'lfoSync', rnd.choice([3, 4, 4, 6])))
            ev('sine', t, 2.0, n0, 118); ev('sine', t + 1.9, 1.1, n0 + 7, 118); ev('sine', t + 2.9, 0.6, n0 - 5, 118); ev('sine', t + 3.4, 0.5, n0, 118)
            ev('sub', t, 3.8, r if r >= 33 else r + 12, 104)
    # ---- chords ----------------------------------------------------------------------------------------------------
    for bb in (bar, bar + 1):
        v = ch(bb)['keys']
        if slot['chord'] == 'keys': comp(bb, 92)
        elif slot['chord'] == 'uke': strum(bb, 96)
        elif slot['chord'] == 'wpad':
            for k, n in enumerate(v[1:]): ev('wpad%d' % k, b(bb) + 0.02, 3.96, n + 12, 84)
        elif slot['chord'] == 'strings': pad(bb, 84)
        elif slot['chord'] == 'horns':
            for st, ln in ((0.0, 0.9), (1.5, 0.4), (2.5, 1.2)):
                for k, n in enumerate(v[1:]): ev('hstab%d' % k, b(bb, st), ln, n + 12, 104)
        elif slot['chord'] == 'end':
            if bb == bar:
                for k, n in enumerate((62, 69, 73, 76)): ev('keys%d' % k, b(bb) + 0.05 * k, 7.0, n, 80)
                for k, n in enumerate((69, 73, 76)): ev('str%d' % k, b(bb), 7.0, n, 72); ev('wpad%d' % k, b(bb), 7.0, n, 76)
                for k, n in enumerate((57, 62, 66)): ev('hstab%d' % k, b(bb), 5.0, n + 12, 92)
                ev('sub', b(bb), 5.0, 38, 100); flute(b(bb) + 0.5, 5.0, 62, 96)
                for i, n in enumerate([86, 90, 93, 98]): ev('bell', b(bb, 0.5 + i * 0.5), 1.0, n, 72 - 4 * i)
        if slot['arp'] == 'bell': bells(bb, 62)
        elif slot['arp'] == 'chip16':
            for i in range(16): ev('chip16', b(bb, i * 0.25), 0.2, v[(0, 2, 1, 3)[i % 4]] + 12 + 12 * ((i // 8 + bb) % 2), 84)
ev('air', b(0), 15.5, 60, 90); ev('air', b(16), 7.5, 60, 96); ev('air', b(26), 7.5, 60, 96)

for name, notes in parts.items():
    base = name if (name in P) else name.rstrip('0123456789')
    patch = dict(P[base])
    with open(os.path.join(SC, name + '.score'), 'w') as f:
        f.write('bpm %d\n' % BPM)
        if name in SAMPLE_OF: f.write('sample "%s"\n' % SAMPLE_OF[name])
        f.write('param gain -6\n')
        for k, v in patch.items(): f.write('param %s %s\n' % (k, v))
        for (beat, pid, val) in sorted(sets.get(name, []), key=lambda t: t[0]): f.write('set %.4f %s %s\n' % (beat, pid, val))
        for (beat, num, val) in sorted(ccs.get(name, [])): f.write('cc %.4f %d %d\n' % (beat, num, val))
        for (st, ln, n, v) in sorted(notes): f.write('note %.4f %.4f %d %d\n' % (st, ln, n, v))
        f.write('length %d\n' % ((END + 1) * 4))
json.dump({'bpm': BPM, 'sections': dict(START=0, END=END, TAIL=END + 2), 'gap': [0, 0], 'plan': plan, 'parts': sorted(parts)}, open(os.path.join(D, 'song.json'), 'w'), indent=1)
for i, s_ in enumerate(plan): print('slot %2d (bar %2d): melody %-6s/%-6s oct %+3d/%+3d  bass %-5s chords %-7s arp %-6s drums %s' % (i, 2 * i, s_['m1'], s_['m2'], s_['o1'], s_['o2'], s_['bass'], s_['chord'], s_['arp'], s_['drums']))
print(len(parts), 'parts')
