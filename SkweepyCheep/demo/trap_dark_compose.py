# "Skweepy Trap" (dark): hip hop (trap) at 120 BPM, Phrygian (Cm - Db - Ab - G) half-time in C minor: Cm - Ab - Eb - G7(b9). Everything pitched is Skweepy Cheep; the angels play FM
# (operators A/B on the left angel, C/D on the right), the lead is breath-driven like a NuRAD would play it,
# and the eye (the sampler) answers with a real flute. Drums are CC0 samples (mixed in mix.py).
import json, os, math
BPM = 120
D = os.path.dirname(os.path.abspath(__file__)); SC = os.path.join(D, 'scores')
FL = os.path.join(D, '..', 'track4', 'flutes', 'ready'); GT = os.path.join(D, '..', 'track4', 'guitars', 'ready')
DOT8 = round(60000.0 / BPM * 0.75, 1)
KICK, END = 8, 40                               # the kick (and the guitar) arrive at bar 22 = 44.7 s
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


# ---- the harmony: Am9 | Fmaj9 | Cmaj7 | G6, one bar each, all the way through (simple) ------------------------
CHD = [dict(v=(60, 64, 67, 71), bass=33), dict(v=(60, 64, 67, 69), bass=29), dict(v=(59, 64, 67, 72), bass=36), dict(v=(59, 62, 64, 67), bass=31)]
def cc_(bar): return CHD[bar % 4]
# ---- the new melody: two-note pickups leaping up a sixth, then falling back --------------------------------
MEL_1 = [(0.5, .25, 76), (0.75, .25, 76), (1.0, 1.0, 84), (2.5, .25, 83), (2.75, .25, 81), (3.0, 1.0, 76),
         (4.5, .25, 77), (4.75, .25, 79), (5.0, 1.5, 81), (7.0, .5, 79), (7.5, .5, 76),
         (8.5, .25, 76), (8.75, .25, 76), (9.0, 1.0, 86), (10.5, .25, 84), (10.75, .25, 83), (11.0, 1.0, 79),
         (12.0, .5, 81), (12.5, .5, 83), (13.0, 2.0, 76), (15.0, 1.0, 74)]
MEL_2 = MEL_1[:11] + [(8.5, .25, 76), (8.75, .25, 79), (9.0, 1.0, 84), (10.5, .25, 83), (10.75, .25, 79), (11.0, 1.0, 76),
                      (12.0, .5, 74), (12.5, .5, 76), (13.0, 3.0, 81)]
VOWELS = 'aiaoeuaoiaeoaiuoea'
VCUT = dict(u=210, o=420, a=820, e=1650, i=3100)
P['talk'] = dict(OFF1, osc2On=1, osc2Wave=2, osc2Level=1.0, osc2Spread=7, osc3On=1, osc3Wave=3, osc3Level=0.55, noiseLevel=0.03,
                 filterOn=1, filterType=5, cutoff=820, resonance=0.62, drive=0.25, keyTrack=0.08, breathCutoff=0, ampAttack=12, ampDecay=300,
                 ampSustain=1, ampRelease=110, glideMode=1, glide=28, flangerOn=1, flangerRate=0.25, flangerDepth=0.35, flangerFeedback=0.2,
                 flangerMix=0.15, delayOn=1, delayTime=DOT8, delayFeedback=0.25, delayMix=0.12, reverb=0.2, breathSmooth=10)
P['egtr'] = dict(OFF1, osc2On=1, osc2Wave=2, osc2Level=1.0, osc2Spread=6, osc3On=1, osc3Wave=3, osc3Level=0.6, osc3Detune=7, pulseWidth=0.45,
                 filterOn=1, filterType=1, cutoff=2600, resonance=0.25, keyTrack=0.5, drive=0.6, breathCutoff=0, fltEnvAmount=0.35, fltAttack=1,
                 fltDecay=220, fltSustain=0.5, grit=0.6, ampAttack=1, ampDecay=1400, ampSustain=0.55, ampRelease=160, glideMode=1, glide=45,
                 lfoOn=1, lfoShape=0, lfoRate=5.5, lfoToPitch=0.01, lfoDelay=300, flangerOn=1, flangerRate=0.3, flangerDepth=0.4, flangerFeedback=0.1,
                 flangerMix=0.12, delayOn=1, delayTime=DOT8, delayFeedback=0.22, delayMix=0.1, reverb=0.16, dynamics=2)
P['egtrlo'] = dict(P['egtr'], cutoff=1800, grit=0.55)
P['egtrm'] = dict(P['egtr'], ampDecay=90, ampSustain=0.0, ampRelease=40, cutoff=1300, fltEnvAmount=0.3, glideMode=0, delayOn=0)
P['wpad'] = dict(OFF1, osc2On=1, osc2Wave=2, osc2Spread=16, osc2Level=0.8, osc3On=1, osc3Wave=2, osc3Semis=-12, osc3Spread=10, osc3Level=0.5, dynamics=2,
                 filterOn=1, filterType=1, cutoff=900, resonance=0.2, keyTrack=0.4, breathCutoff=0, ampAttack=300, ampDecay=800, ampSustain=0.9,
                 ampRelease=700, flangerOn=1, flangerRate=0.12, flangerDepth=0.7, flangerFeedback=0.35, flangerMix=0.35, reverb=0.35)
P['hbass'] = dict(OFF1, osc2On=1, osc2Wave=2, osc3On=1, osc3Wave=3, osc3Semis=-12, osc3Level=0.6, dynamics=2, filterOn=1, filterType=0, cutoff=320,
                  resonance=0.35, drive=0.4, keyTrack=0.4, breathCutoff=0, fltEnvAmount=0.42, fltAttack=1, fltDecay=170, fltSustain=0.2,
                  ampAttack=1, ampDecay=300, ampSustain=0.7, ampRelease=60, glideMode=1, glide=25)
sets = {}
def setp(part, beat, pid, val): sets.setdefault(part, []).append((beat, pid, val))
def talk(bar0, mel, transpose=0, peak=104, part='talk'):
    for i, (st, ln, n) in enumerate(mel):
        t0 = b(bar0) + st; v = VOWELS[(i + bar0) % len(VOWELS)]
        setp(part, t0 - 0.02, 'cutoff', VCUT[v])
        ev(part, t0, ln - 0.04, n + transpose, 100)
        breath_note(part, t0, ln, peak=peak, start=60, end=78)
def guitar(bar0, mel, vel=110):
    """the electric guitar plays the melody as a riff: a power chord under each note, a slide into the long ones, palm-muted chugs between"""
    notes = sorted(mel)
    for i, (st, ln, n) in enumerate(notes):
        t0 = b(bar0) + st
        if ln >= 1.0: ev('egtr', t0 - 0.06, 0.09, n - 2, vel)                     # a bend up into the long notes
        ev('egtr', t0, ln - 0.02, n, vel); ev('egtrlo', t0, ln - 0.02, n - 12, vel - 6); ev('egtr5', t0, ln - 0.02, n - 5, vel - 10)
    taken = [(st, st + ln) for st, ln, _ in notes]
    for q in range(16 * 4 // 4 * 4 if False else 64):
        t = q * 0.25
        if any(a - 0.01 <= t < e for a, e in taken): continue
        if q % 2 == 0 or q % 4 == 3:
            ev('egtrm', b(bar0) + t, 0.12, cc_(bar0 + q // 16)['bass'] + 24, 84 + (8 if q % 4 == 0 else 0))
P['egtr5'] = dict(P['egtr'], cutoff=2000)
def pad(bar, vel=80):
    for k, n in enumerate(cc_(bar)['v']): ev('wpad%d' % k, b(bar) + 0.02, 3.96, n, vel)
def stabs(bar, vel=92):                          # FM piano on the off-beats: the pumping house chord
    for st in (0.5, 1.5, 2.5, 3.5):
        for k, n in enumerate(cc_(bar)['v']): ev('keys%d' % k, b(bar, st) + 0.01 * k, 0.3, n + 12, vel - 3 * k)
def bassline(bar, vel=106, kick=False):
    r = cc_(bar)['bass'] + 12
    pat = [(0.5, 0.35, 0), (1.5, 0.35, 0), (2.5, 0.35, 0), (3.5, 0.35, 12 if bar % 2 else 7)]
    if kick: pat = [(0.0, 0.2, 0)] + pat + [(2.0, 0.2, 0)]
    for st, ln, iv in pat: ev('hbass', b(bar, st), ln, r + iv, vel)


P['horn'] = dict(OFF1, osc2On=1, osc2Fm=1, osc2Level=1.0, osc3On=1, osc3Fm=1, osc3Level=0.6, osc3Detune=6, dynamics=2,
    **fm(dict(Ratio=1, Out=1, Attack=30, Decay=500, Sustain=1, Release=140), dict(Ratio=1, Out=0, Attack=60, Decay=500, Sustain=0.85, Release=140, Breath=0.9, Key=-0.25),
         dict(Ratio=1, Out=1, Attack=35, Decay=500, Sustain=1, Release=140), dict(Ratio=2, Out=0, Attack=50, Decay=400, Sustain=0.7, Release=140, Breath=1.0, Key=-0.3),
         fmBA=0.42, fmBB=0.15, fmDC=0.30),
    lfoOn=1, lfoShape=0, lfoRate=5.0, lfoToPitch=0.006, lfoDelay=300, glideMode=1, glide=25, reverb=0.28, delayOn=1, delayTime=DOT8, delayFeedback=0.2, delayMix=0.1)
P['chip'] = dict(OFF1, osc2On=1, osc2Wave=3, pulseWidth=0.25, osc3On=1, osc3Wave=3, osc3Semis=12, osc3Level=0.35, lfoOn=1, lfoShape=1, lfoRate=5.0,
                 lfoToPw=0.5, ampAttack=1, ampDecay=90, ampSustain=0.5, ampRelease=40, reverb=0.08, dynamics=2)
P['sine'] = dict(OFF1, osc2On=1, osc2Wave=0, osc3On=1, osc3Wave=0, osc3Semis=12, osc3Level=0.45, dynamics=2, fmAmount=0.08, fmRatio=1, lfoOn=1, lfoShape=0,
                 lfoSync=4, lfoToAmp=0.8, lfoToPitch=0.05, lfoToFm=0.3, grit=0.25, ampAttack=6, ampRelease=120, glideMode=2, glide=140)
for k_ in ('keys', 'str', 'uke', 'bass', 'bell'): P[k_] = dict(P[k_], dynamics=2)
fades = {}                                      # part -> list of (beat, gain 0..1): volume automation, applied in the mix
def fade(part, beat, gain): fades.setdefault(part, []).append((beat, gain))
def talk_slide(part, t0, n_from, n_to, ln, glide_ms):
    """a long, slow slide between two notes (the robot voice sinking or rising)"""
    setp(part, t0 - 0.05, 'glide', glide_ms)
    ev(part, t0, 0.3, n_from, 100); ev(part, t0 + 0.2, ln, n_to, 100)
    breath_note(part, t0, ln + 0.2, peak=100, start=80, end=70)
    setp(part, t0 + ln + 0.3, 'glide', 28)
def chords(inst, bar, vel=92):
    v = cc_(bar)['v']
    if inst == 'keys':
        for st in (0.5, 1.5, 2.5, 3.5):
            for k, n in enumerate(v): ev('keys%d' % k, b(bar, st) + 0.01 * k, 0.3, n + 12, vel - 3 * k)
    elif inst == 'uke':
        for st, down, dv in [(0.0, True, 0), (1.0, True, -8), (1.5, False, -14), (2.5, False, -12), (3.0, True, -4), (3.5, False, -14)]:
            order = range(4) if down else range(3, -1, -1)
            for j, k in enumerate(order): ev('uke%d' % k, b(bar, st) + 0.022 * j, 0.42, v[k] + 12, vel + dv - 2 * j)
    elif inst == 'str':
        for k, n in enumerate(v[1:]): ev('str%d' % k, b(bar) + 0.02, 3.96, n + 12, vel - 8)
    elif inst == 'pad':
        for k, n in enumerate(v): ev('wpad%d' % k, b(bar) + 0.02, 3.96, n, vel - 12)
def bassline2(inst, bar, vel=106, kick=False):
    r = cc_(bar)['bass'] + 12
    if inst == 'sine':
        t = b(bar); ev('sine', t, 2.0, r, 116); ev('sine', t + 1.9, 1.1, r + 7, 116); ev('sine', t + 2.9, 0.6, r - 5, 116); ev('sine', t + 3.4, 0.5, r, 116); return
    pat = [(0.5, 0.35, 0), (1.5, 0.35, 0), (2.5, 0.35, 0), (3.5, 0.35, 12 if bar % 2 else 7)]
    if kick: pat = [(0.0, 0.2, 0)] + pat + [(2.0, 0.2, 0)]
    for st, ln, iv in pat: ev(inst, b(bar, st), ln, r + iv, vel)
def riff(inst, bar0, mel, transpose=0, vel=110):
    if inst == 'guitar': guitar(bar0, mel, vel); return
    for st, ln, n in mel: ev(inst, b(bar0) + st, ln - 0.03, n + transpose, vel)


# ---- two long, opposite melodies (8 bars each), always one after the other --------------------------------------
# A climbs and leaps, with syncopated pickups, high and bright
MEL_A = [(0.5, .5, 76), (1.0, 1.5, 84), (2.5, .5, 83), (3.0, 1.0, 81),
         (4.0, .5, 79), (4.5, .5, 81), (5.0, 2.0, 84), (7.0, 1.0, 76),
         (8.5, .5, 76), (9.0, 1.5, 86), (10.5, .5, 84), (11.0, 1.0, 79),
         (12.0, 1.0, 81), (13.0, 1.0, 83), (14.0, 2.0, 86),
         (16.5, .5, 76), (17.0, 1.5, 88), (18.5, .5, 86), (19.0, 1.0, 84),
         (20.0, .5, 81), (20.5, .5, 84), (21.0, 2.0, 89), (23.0, 1.0, 88),
         (24.0, 1.0, 86), (25.0, 1.0, 84), (26.0, 1.0, 83), (27.0, 1.0, 79),
         (28.0, 1.0, 79), (29.0, 3.0, 81)]
# B falls step by step in long held notes, low and calm
MEL_B = [(0.0, 2.0, 72), (2.0, 2.0, 71),
         (4.0, 3.0, 69), (7.0, 1.0, 67),
         (8.0, 2.0, 64), (10.0, 1.0, 67), (11.0, 1.0, 64),
         (12.0, 4.0, 62),
         (16.0, 2.0, 64), (18.0, 2.0, 60),
         (20.0, 3.0, 57), (23.0, 1.0, 60),
         (24.0, 2.0, 55), (26.0, 2.0, 64),
         (28.0, 4.0, 62)]
def shifted(mel, by_bar):                         # transpose two-bar chunks: by_bar[i] semitones for bars 2i, 2i + 1
    return [(st, ln, n + by_bar[int(st // 8)]) for st, ln, n in mel]


import sys
sys.path.insert(0, D)
from waves import WAVES
waves = {}                                       # part -> [(beat, osc index, shape)]
def wave(part, beat, osc, name): waves.setdefault(part, []).append((beat, osc, list(WAVES[name])))
# Ab major, common-tone voicings that keep C and Eb on top: Abmaj9 | Fm9 | Dbmaj9 | Eb6/9
CHD = [dict(v=(60, 63, 67, 70), bass=36), dict(v=(60, 65, 68, 72), bass=37), dict(v=(60, 63, 68, 72), bass=32), dict(v=(59, 62, 65, 68), bass=31)]
P['organ'] = dict(OFF1, osc2On=1, osc2Wave=4, osc2Level=1.0, osc3On=1, osc3Wave=4, osc3Level=0.45, osc3Semis=0, noiseLevel=0.015, dynamics=2,
                  filterOn=1, filterType=1, cutoff=6500, resonance=0.1, breathCutoff=0, keyTrack=0.2, ampAttack=1.5, ampDecay=180, ampSustain=0.75,
                  ampRelease=70, lfoOn=1, lfoShape=0, lfoRate=6.4, lfoToPitch=0.004, lfoToAmp=0.08, flangerOn=1, flangerRate=0.9, flangerDepth=0.35,
                  flangerFeedback=0.1, flangerMix=0.25, reverb=0.18)
P['reese'] = dict(OFF1, osc2On=1, osc2Wave=2, osc2Level=1.0, osc2Spread=28, osc3On=1, osc3Wave=2, osc3Level=0.8, osc3Semis=0, osc3Spread=20, osc3Detune=-6,
                  dynamics=2, filterOn=1, filterType=0, cutoff=520, resonance=0.25, drive=0.5, keyTrack=0.4, breathCutoff=0, fltEnvAmount=0.2, fltDecay=300,
                  fltSustain=0.6, lfoOn=1, lfoShape=1, lfoSync=2, lfoToCutoff=0.22, grit=0.2, ampAttack=4, ampDecay=300, ampSustain=1, ampRelease=80,
                  glideMode=1, glide=55, flangerOn=1, flangerRate=0.15, flangerDepth=0.6, flangerFeedback=0.5, flangerMix=0.3)
P['shark'] = dict(OFF1, osc2On=1, osc2Wave=4, osc2Level=1.0, osc3On=1, osc3Wave=4, osc3Semis=12, osc3Level=0.35, dynamics=2, filterOn=1, filterType=1,
                  cutoff=2400, resonance=0.3, keyTrack=0.5, breathCutoff=0, fltEnvAmount=0.4, fltDecay=180, fltSustain=0.2, ampAttack=1, ampDecay=260,
                  ampSustain=0.3, ampRelease=120, delayOn=1, delayTime=DOT8, delayFeedback=0.35, delayMix=0.22, reverb=0.25, glideMode=1, glide=20)
P['keys'] = dict(P['keys'], dynamics=2)
ORGAN = [(0.0, 0.2), (0.75, 0.2), (1.5, 0.2), (2.25, 0.2), (2.75, 0.2), (3.5, 0.3)]          # the bounce
PIANO = [(0.5, 0.4), (1.5, 0.35), (2.0, 0.2), (2.5, 0.4), (3.25, 0.2), (3.5, 0.4)]
def organ(bar, vel=100, up=0):
    for st, ln in ORGAN:
        for k, n in enumerate(cc_(bar)['v']): ev('organ%d' % k, b(bar, st) + 0.004 * k, ln, n + up, vel + (6 if st == 0 else 0))
def piano(bar, vel=96):
    for st, ln in PIANO:
        for k, n in enumerate(cc_(bar)['v']): ev('keys%d' % k, b(bar, st) + 0.012 * k, ln, n + 12, vel - 3 * k + (4 if st in (0.5, 2.5) else 0))
def reese(bar, vel=110):
    r = cc_(bar)['bass'] + 12
    for st, ln, iv in [(0.0, 0.6, 0), (0.75, 0.2, 0), (1.5, 0.55, 12), (2.0, 0.3, 0), (2.5, 0.2, 0), (2.75, 0.2, 7), (3.5, 0.55, 12 if bar % 2 else 10)]:
        ev('reese', b(bar, st), ln, r + iv, vel)
HOOK = [(0.5, .25, 75), (0.75, .25, 77), (1.0, .5, 79), (1.75, .25, 77), (2.0, .5, 75), (3.0, .5, 72), (3.5, .5, 75),
        (4.5, .25, 75), (4.75, .25, 77), (5.0, .5, 79), (5.75, .25, 82), (6.0, 1.0, 84), (7.0, .5, 82), (7.5, .5, 79)]
def hook(bar0, vel=104):
    for st, ln, n in HOOK: ev('shark', b(bar0) + st, ln, n, vel)



CHOIR = os.path.join(D, '..', 'track', 'drums', 'ambi_choir.wav')
P['808'] = dict(OFF1, osc2On=1, osc2Wave=0, osc2Level=1.0, osc3On=1, osc3Wave=1, osc3Level=0.15, dynamics=2, grit=0.35, filterOn=1, filterType=1,
                cutoff=1400, resonance=0.1, keyTrack=0.2, breathCutoff=0, ampAttack=1, ampDecay=1400, ampSustain=0.55, ampRelease=220, glideMode=1, glide=90)
P['bellfm'] = dict(P['bell'], dynamics=2, reverb=0.55, delayMix=0.3, opBRatio=1.41, fmBA=0.36, osc3Detune=14, filterOn=1, filterType=1, cutoff=1500, keyTrack=0.2, breathCutoff=0)
P['pianod'] = dict(P['keys'], dynamics=2, reverb=0.5, opDRatio=1, fmDC=0.2, filterOn=1, filterType=1, cutoff=1100, keyTrack=0.2, breathCutoff=0)
P['choirpad'] = dict(osc1On=1, osc2On=0, osc1Wave=5, sampleLoop=1, sampleStart=0.15, sampleEnd=0.85, sampleRoot=72, osc1Detune=-47, dynamics=2,
                     ampAttack=300, ampDecay=400, ampSustain=1, ampRelease=800, filterOn=1, filterType=1, cutoff=2500, breathCutoff=0, reverb=0.5)
P['chop'] = dict(P['choirpad'], sampleLoop=0, ampAttack=3, ampRelease=90, cutoff=2600, reverb=0.3, delayOn=1, delayTime=DOT8, delayFeedback=0.3, delayMix=0.2)
SAMPLE_OF['choirpad'] = CHOIR; SAMPLE_OF['chop'] = CHOIR
# the melody: a dark, sparse bell line (2 bars), repeating with variation
MEL = [(0.0, .5, 79), (0.75, .5, 75), (1.5, .5, 72), (2.0, .75, 73), (3.0, .5, 75), (3.5, .5, 73),
       (4.0, .5, 79), (4.75, .5, 75), (5.5, .5, 72), (6.0, 1.0, 80), (7.0, .5, 79), (7.5, .5, 74)]
def melody(part, bar0, up=0, vel=100):
    for rep in range(0, 8, 2):
        for st, ln, n in MEL:
            if rep == 6 and st >= 6.0: n = n - (1 if n != 80 else 0)        # the last pass lifts at the end
            ev(part, b(bar0 + rep) + st, ln, n + up, vel)
# the 808 pattern per bar: syncopated, with glides into the next root (overlaps = slides)
def bass808(bar, vel=118, slide=True):
    r = cc_(bar)['bass']; nxt = cc_(bar + 1)['bass']
    pat = [(0.0, 1.2, r), (1.5, 0.4, r), (2.25, 0.6, r + 12 if bar % 2 else r), (3.25, 0.55, r)]
    for st, ln, n in pat: ev('808', b(bar, st), ln, n, vel)
    if slide and bar % 2 == 1: ev('808', b(bar, 3.6), 0.6, nxt, vel)              # slides into the next bar
for bar in range(0, 8):                                                           # 0:00 intro: choir pad + bell, no drums
    for k, n in enumerate(cc_(bar)['v'][:3]): ev('choirpad%d' % k, b(bar), 3.95, n - 24, 90)
melody('bellfm', 0, 0, 88)
for bar in range(8, 24):                                                          # 0:13 verse: drums, 808, piano + bell
    bass808(bar)
    for k, n in enumerate(cc_(bar)['v']): ev('pianod%d' % k, b(bar), 1.8, n, 84); ev('pianod%d' % k, b(bar, 2.5), 1.2, n, 78)
melody('bellfm', 8, 0, 90); melody('bellfm', 16, 0, 90)
for bar in range(16, 24, 2):
    for st, n in [(1.5, 72), (1.75, 72), (3.0, 75), (3.5, 79)]: ev('chop', b(bar, st), 0.2, n - 24, 100)
for bar in range(24, 36):                                                         # 0:40 hook: everything, choir pad back, 808 harder
    bass808(bar, 124)
    for k, n in enumerate(cc_(bar)['v'][:3]): ev('choirpad%d' % k, b(bar), 3.95, n - 24, 84)
    for k, n in enumerate(cc_(bar)['v']): ev('pianod%d' % k, b(bar), 1.8, n, 84); ev('pianod%d' % k, b(bar, 2.5), 1.2, n, 78)
melody('bellfm', 24, 0, 94); melody('lead', 24, -12, 100)
for bar in range(24, 36):
    for st, n in [(0.5, 79), (1.5, 75), (2.5, 72), (3.25, 74), (3.5, 75)]: ev('chop', b(bar, st), 0.2, n - 24, 96)
for bar in range(36, 40):                                                         # outro
    for k, n in enumerate(cc_(bar)['v'][:3]): ev('choirpad%d' % k, b(bar), 3.95, n - 24, 80)
ev('808', b(36), 3.5, 36, 118)

# ---- added: a deep reese bass under the 808, and a deep vocal synth (vowel filter) ------------------------------
P['dbass'] = dict(OFF1, osc2On=1, osc2Wave=2, osc2Level=1.0, osc2Spread=14, osc3On=1, osc3Wave=0, osc3Semis=-12, osc3Level=0.9, dynamics=2,
                  filterOn=1, filterType=0, cutoff=260, resonance=0.2, drive=0.35, keyTrack=0.2, breathCutoff=0, grit=0.2,
                  lfoOn=1, lfoShape=0, lfoSync=3, lfoToCutoff=0.18, ampAttack=8, ampDecay=400, ampSustain=1, ampRelease=200, glideMode=1, glide=60)
def dbass(bar, vel=110):
    r = cc_(bar)['bass']
    ev('dbass', b(bar), 2.4, r, vel); ev('dbass', b(bar, 2.5), 1.45, r + (7 if bar % 2 else 0), vel - 6)
P['vox'] = dict(OFF1, osc2On=1, osc2Wave=2, osc2Level=1.0, osc2Spread=5, osc3On=1, osc3Wave=3, osc3Semis=-12, osc3Level=0.6, pulseWidth=0.35,
                noiseLevel=0.04, filterOn=1, filterType=5, cutoff=600, resonance=0.68, drive=0.3, keyTrack=0.0, breathCutoff=0,
                ampAttack=60, ampDecay=300, ampSustain=1, ampRelease=260, glideMode=1, glide=90, lfoOn=1, lfoShape=0, lfoRate=4.8,
                lfoToPitch=0.014, lfoDelay=450, flangerOn=1, flangerRate=0.18, flangerDepth=0.4, flangerFeedback=0.25, flangerMix=0.2,
                delayOn=1, delayTime=DOT8, delayFeedback=0.28, delayMix=0.14, reverb=0.38, breathSmooth=14)
VCUT_DEEP = dict(u=180, o=330, a=600, e=1100, i=2000)
VOXMEL = [(0, 1.5, 55, 'o'), (1.5, .5, 58, 'a'), (2, 2, 60, 'o'), (4, 3, 61, 'u'), (7, 1, 60, 'a'),
          (8, 1.5, 56, 'o'), (9.5, .5, 58, 'a'), (10, 2, 60, 'u'), (12, 2.5, 59, 'a'), (14.5, 1.5, 55, 'u')]
def vox(bar0, transpose=-12, peak=100):
    for st, ln, n, v in VOXMEL:
        t0 = b(bar0) + st
        setp('vox', t0 - 0.03, 'cutoff', VCUT_DEEP[v]); setp('vox', t0 + ln * 0.6, 'cutoff', VCUT_DEEP[v] * 0.8)
        ev('vox', t0, ln - 0.05, n + transpose, 100); breath_note('vox', t0, ln, peak=peak, start=50, end=72)
for bar in range(8, 36): dbass(bar, 104 if bar < 24 else 114)
P['drone'] = dict(OFF1, osc2On=1, osc2Wave=2, osc2Spread=25, osc3On=1, osc3Wave=2, osc3Semis=-12, osc3Spread=25, osc3Level=0.8, dynamics=2, filterOn=1, filterType=0,
                  cutoff=380, resonance=0.3, keyTrack=0.1, breathCutoff=0, lfoOn=1, lfoShape=0, lfoRate=0.07, lfoToCutoff=0.3, ampAttack=1500, ampDecay=1000,
                  ampSustain=1, ampRelease=2500, reverb=0.5)
for bar in range(0, 40, 2): ev('drone', b(bar), 7.9, cc_(bar)['bass'] + 12, 90)
for bar0 in (4, 12, 16, 20, 28, 32): vox(bar0, -12)

for name, notes in parts.items():
    base = name if name in P else name.rstrip('0123456789')
    if base not in P: base = name
    patch = dict(P[base])
    with open(os.path.join(SC, name + '.score'), 'w') as f:
        f.write('bpm %d\n' % BPM)
        if name in SAMPLE_OF or base in SAMPLE_OF: f.write('sample "%s"\n' % SAMPLE_OF.get(name, SAMPLE_OF.get(base)))
        f.write('param gain -6\n')
        for k, v in patch.items(): f.write('param %s %s\n' % (k, v))
        for (beat, pid, val) in sorted(sets.get(name, []), key=lambda t: t[0]): f.write('set %.4f %s %s\n' % (beat, pid, val))
        for (beat, osc, shape) in waves.get(name, []): f.write('wave %.4f %d %s\n' % (beat, osc, ' '.join('%.4f' % v for v in shape)))
        for (beat, num, val) in sorted(ccs.get(name, [])): f.write('cc %.4f %d %d\n' % (beat, num, val))
        for (st, ln, n, v) in sorted(notes): f.write('note %.4f %.4f %d %d\n' % (st, ln, n, v))
        f.write('length %d\n' % ((END + 1) * 4))
json.dump({'bpm': BPM, 'sections': dict(START=0, KICK=KICK, END=END, TAIL=END + 2), 'gap': [0, 0], 'parts': sorted(parts)}, open(os.path.join(D, 'song.json'), 'w'), indent=1)
print('parts:', ', '.join('%s(%d)' % (k, len(v)) for k, v in sorted(parts.items())))
