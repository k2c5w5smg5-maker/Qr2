# "Skweepy Drop" v4: big dubstep-house at 140 BPM, F minor. Growls from bar 1, high energy throughout, a big break and a bigger drop.
# Every melodic/bass sound is Skweepy Cheep (growls = its sampler playing baked-wobble growl recordings). Drums/FX are CC0 samples.
import json, os, math
BPM = 110
D = os.path.dirname(os.path.abspath(__file__)); SC = os.path.join(D, 'scores'); GR = os.path.join(D, 'growls')
CHOIR = os.path.join(D, '..', 'track', 'drums', 'ambi_choir.wav')
DOT8 = round(60000.0 / BPM * 0.75, 1); EIGHTH = round(60000.0 / BPM * 0.5, 1)
S1, S2, S3, S4, S5, END = 0, 7, 14, 21, 28, 35
GAP_BAR, GAP_BEAT = 27, 3.0                       # total silence from here to the drop
def b(bar, beat=0.0): return bar * 4 + beat
ROOTS = [41, 37, 44, 39]; RNAME = ['F', 'Db', 'Ab', 'Eb']
VOICE = [(65, 68, 72), (65, 68, 73), (63, 68, 72), (63, 67, 70)]       # Fm, Db, Ab, Eb triads (mid register)
def ch(bar): return bar % 4
def subnote(n):
    while n > 40: n -= 12
    while n < 29: n += 12
    return n

BASE = {'dynamics': 2, 'breathCutoff': 0, 'gain': -6}
P = {}
P['robot'] = dict(osc1Wave=2, osc2On=1, osc2Wave=3, osc2Level=0.6, osc2Detune=6, osc3On=1, osc3Wave=2, osc3Semis=12, osc3Level=0.25,
                  filterOn=1, filterType=2, cutoff=900, resonance=0.55, keyTrack=0.6, drive=0.35, fltEnvAmount=0.25, fltAttack=30,
                  fltDecay=250, fltSustain=0.4, lfoOn=1, lfoShape=1, lfoSync=3, lfoToCutoff=0.18, ampAttack=3, ampDecay=300,
                  ampSustain=0.8, ampRelease=90, glideMode=1, glide=35, flangerOn=1, flangerRate=0.2, flangerDepth=0.4,
                  flangerFeedback=0.3, flangerMix=0.2, delayOn=1, delayTime=DOT8, delayFeedback=0.28, delayMix=0.16, reverb=0.18)
P['bell'] = dict(osc1Wave=0, osc2On=1, osc2Wave=1, osc2Semis=12, osc2Level=0.5, osc3On=1, osc3Wave=0, osc3Semis=19, osc3Level=0.18,
                 ampAttack=1, ampDecay=450, ampSustain=0.08, ampRelease=350, delayOn=1, delayTime=DOT8, delayFeedback=0.35, delayMix=0.22, reverb=0.35)
P['housebass'] = dict(osc1Wave=2, osc3On=1, osc3Wave=3, osc3Semis=-12, osc3Level=0.5, filterOn=1, filterType=0, cutoff=330,
                      resonance=0.35, drive=0.5, keyTrack=0.4, fltEnvAmount=0.42, fltAttack=1, fltDecay=180, fltSustain=0.22,
                      ampAttack=1, ampDecay=300, ampSustain=0.7, ampRelease=60, glideMode=1, glide=25)
P['sub'] = dict(osc1Wave=0, osc2On=1, osc2Wave=1, osc2Level=0.3, filterOn=1, filterType=0, cutoff=160, resonance=0.15, drive=0.05,
                keyTrack=0.5, lfoOn=0, lfoShape=0, lfoSync=4, lfoToAmp=0.0, lfoToCutoff=0.0, ampAttack=4, ampDecay=200,
                ampSustain=1, ampRelease=60, glideMode=1, glide=30)
P['yoi'] = dict(osc1Wave=2, osc2On=1, osc2Wave=3, osc2Level=0.7, osc2Detune=8, filterOn=1, filterType=2, cutoff=330, resonance=0.68,
                drive=0.55, keyTrack=0.35, fltEnvAmount=0.45, fltAttack=90, fltDecay=260, fltSustain=0.25, ampAttack=2,
                ampDecay=250, ampSustain=0.85, ampRelease=70, glideMode=1, glide=60, flangerOn=1, flangerRate=0.3,
                flangerDepth=0.55, flangerFeedback=0.6, flangerMix=0.25)
P['screech'] = dict(osc1Wave=3, pulseWidth=0.2, osc2On=1, osc2Wave=2, osc2Semis=12, osc2Level=0.5, filterOn=1, filterType=2,
                    cutoff=1700, resonance=0.78, drive=0.4, keyTrack=0.4, lfoOn=1, lfoShape=0, lfoSync=4, lfoToPw=0.6,
                    lfoToCutoff=0.22, ampAttack=1, ampDecay=200, ampSustain=0.9, ampRelease=50, glideMode=1, glide=90, flangerOn=1,
                    flangerRate=0.4, flangerDepth=0.8, flangerFeedback=0.88, flangerMix=0.5)
P['laser'] = dict(osc1Wave=3, osc2On=1, osc2Wave=0, osc2Level=0.7, filterOn=1, filterType=1, cutoff=3200, resonance=0.3,
                  keyTrack=0.3, lfoOn=1, lfoShape=2, lfoSync=0, lfoRate=7, lfoRetrigger=1, lfoToPitch=0.6, ampAttack=1,
                  ampDecay=120, ampSustain=0.5, ampRelease=40, delayOn=1, delayTime=EIGHTH, delayFeedback=0.3, delayMix=0.2)
P['gate'] = dict(osc1Wave=2, osc2On=1, osc2Wave=2, osc2Level=1, osc2Detune=25, osc3On=1, osc3Wave=2, osc3Level=0.8, osc3Detune=-18,
                 filterOn=1, filterType=1, cutoff=420, resonance=0.5, drive=0.45, keyTrack=0.3, lfoOn=1, lfoShape=4, lfoSync=5,
                 lfoToAmp=1.0, lfoToCutoff=0.3, ampAttack=6, ampDecay=300, ampSustain=1, ampRelease=90, flangerOn=1,
                 flangerRate=0.12, flangerDepth=0.7, flangerFeedback=0.6, flangerMix=0.4)
P['riser'] = dict(osc1On=0, noiseLevel=1, filterOn=1, filterType=3, cutoff=150, resonance=0.35, keyTrack=0, ampAttack=2500,
                  ampDecay=100, ampSustain=1, ampRelease=200, reverb=0.3, flangerOn=1, flangerRate=0.25, flangerDepth=0.8,
                  flangerFeedback=0.6, flangerMix=0.35)
P['downer'] = dict(osc1On=0, noiseLevel=1, filterOn=1, filterType=1, cutoff=9000, resonance=0.3, keyTrack=0, ampAttack=2,
                   ampDecay=1500, ampSustain=0.0, ampRelease=600, reverb=0.4)
P['dive'] = dict(osc1Wave=0, osc2On=1, osc2Wave=3, osc2Level=0.35, glideMode=2, glide=1100, ampAttack=2, ampDecay=900,
                 ampSustain=0.6, ampRelease=300)
P['choir'] = dict(osc1Wave=5, sampleLoop=0, sampleStart=0.15, sampleEnd=0.85, sampleRoot=72, osc1Detune=-47, ampAttack=6,
                  ampDecay=300, ampSustain=0.9, ampRelease=140, delayOn=1, delayTime=DOT8, delayFeedback=0.3, delayMix=0.2, reverb=0.35)
# growls: the sampler plays a baked-wobble growl (one bar at 140 BPM, one per chord root) with a saw and a square sub underneath
GROWL = dict(osc1Wave=5, osc1Level=1.0, sampleLoop=1, sampleStart=0, sampleEnd=1, osc2On=1, osc2Wave=2, osc2Level=0.22, osc2Detune=12,
             osc3On=1, osc3Wave=3, osc3Level=0.4, osc3Semis=-12, pulseWidth=0.5, filterOn=1, filterType=0, cutoff=4200, resonance=0.25,
             drive=0.55, keyTrack=0.2, fltEnvAmount=0.2, fltDecay=180, fltSustain=0.7, ampAttack=2, ampDecay=200, ampSustain=1,
             ampRelease=50, glideMode=1, glide=20, flangerOn=1, flangerRate=0.22, flangerDepth=0.65, flangerFeedback=0.75, flangerMix=0.4,
             lfoOn=1, lfoShape=1, lfoSync=3, lfoToCutoff=0.2, reverb=0.04)
P['wob'] = dict(osc1Wave=2, osc2On=1, osc2Wave=3, osc2Level=0.6, osc3On=1, osc3Wave=2, osc3Level=0.5, osc3Detune=14, filterOn=1,
                filterType=0, cutoff=190, resonance=0.45, drive=0.55, keyTrack=0.3, lfoOn=1, lfoShape=0, lfoSync=4, lfoToCutoff=0.72,
                fmRatio=2, ampAttack=2, ampDecay=200, ampSustain=1, ampRelease=60, glideMode=1, glide=25, flangerOn=1,
                flangerRate=0.18, flangerDepth=0.5, flangerFeedback=0.45, flangerMix=0.2)
# wobble variants: filter type, cutoff, resonance, LFO shape, LFO sync, LFO->cutoff, FM, grit, octave shift
# (sync: 2 = 1 bar, 3 = 1/2, 4 = 1/4, 5 = 1/8, 6 = 1/8 T, 7 = 1/16; shapes: 0 sine, 1 triangle, 3 saw up, 4 square, 5 random)
WOBS = {
    'wub':     dict(filterType=0, cutoff=190, resonance=0.45, lfoShape=0, lfoSync=4, lfoToCutoff=0.72, fmAmount=0.0,  grit=0.0,  octv=0),
    'yoi':     dict(filterType=5, cutoff=800, resonance=0.55, lfoShape=0, lfoSync=4, lfoToCutoff=0.40, fmAmount=0.2,  grit=0.25, octv=0),
    'chatter': dict(filterType=0, cutoff=220, resonance=0.50, lfoShape=0, lfoSync=6, lfoToCutoff=0.68, fmAmount=0.0,  grit=0.1,  octv=0),
    'rise':    dict(filterType=0, cutoff=260, resonance=0.50, lfoShape=3, lfoSync=3, lfoToCutoff=0.70, fmAmount=0.0,  grit=0.1,  octv=0),
    'deep':    dict(filterType=0, cutoff=120, resonance=0.40, lfoShape=0, lfoSync=3, lfoToCutoff=0.60, fmAmount=0.0,  grit=0.0,  octv=-1),
    'deepyoi': dict(filterType=5, cutoff=600, resonance=0.50, lfoShape=1, lfoSync=4, lfoToCutoff=0.35, fmAmount=0.1,  grit=0.15, octv=-1),
    'scream':  dict(filterType=2, cutoff=900, resonance=0.65, lfoShape=0, lfoSync=5, lfoToCutoff=0.45, fmAmount=0.0,  grit=0.2,  octv=1),
    'robot':   dict(filterType=0, cutoff=240, resonance=0.55, lfoShape=4, lfoSync=5, lfoToCutoff=0.60, fmAmount=0.0,  grit=0.0,  octv=0),
    'gargle':  dict(filterType=1, cutoff=260, resonance=0.70, lfoShape=1, lfoSync=5, lfoToCutoff=0.62, fmAmount=0.0,  grit=0.1,  octv=0),
    'machine': dict(filterType=0, cutoff=300, resonance=0.55, lfoShape=5, lfoSync=7, lfoToCutoff=0.55, fmAmount=0.0,  grit=0.15, octv=0),
}
DEEP = dict(GROWL, cutoff=2600, osc3Level=0.25, osc2Level=0.15, flangerMix=0.3, drive=0.45)
P['deep'] = dict(DEEP); P['deep_b'] = dict(DEEP, osc2Detune=-12, flangerRate=0.17)
P['sinewob'] = dict(osc1Wave=0, osc2On=1, osc2Wave=0, osc2Semis=12, osc2Level=0.3, lfoOn=1, lfoShape=0, lfoSync=4, lfoToAmp=0.85,
                    lfoToPitch=0.02, ampAttack=8, ampDecay=200, ampSustain=1, ampRelease=120, glideMode=1, glide=40)
P['beep'] = dict(osc1Wave=0, osc2On=1, osc2Wave=3, osc2Semis=12, osc2Level=0.25, ampAttack=1, ampDecay=70, ampSustain=0.0,
                 ampRelease=40, delayOn=1, delayTime=DOT8, delayFeedback=0.35, delayMix=0.3, reverb=0.15)
# violins: a CC0 violin section (VSCO 2 Community Edition) in the sampler; short bows (spiccato) and sustained bows, one part per zone
VSPIC = dict(osc1Wave=5, sampleLoop=0, sampleStart=0, sampleEnd=1, ampAttack=1, ampDecay=400, ampSustain=1, ampRelease=120, reverb=0.3)
VSUS = dict(osc1Wave=5, sampleLoop=1, sampleStart=0.03, sampleEnd=0.97, ampAttack=35, ampDecay=300, ampSustain=1, ampRelease=220, reverb=0.35)
ZONES = {62: 'D3', 66: 'Fs3', 69: 'A3', 72: 'C4', 76: 'E4', 79: 'G4', 83: 'B4', 86: 'D5'}
SAMPLE_OF = {}
for root, tag in ZONES.items():
    P['vspic%d' % root] = dict(VSPIC, sampleRoot=root); SAMPLE_OF['vspic%d' % root] = os.path.join(D, 'violins', 'ready', 'spic_%s.wav' % tag)
    P['vsus%d' % root] = dict(VSUS, sampleRoot=root); SAMPLE_OF['vsus%d' % root] = os.path.join(D, 'violins', 'ready', 'sus_%s.wav' % tag)
    for k in range(3):
        P['vch%d_%d' % (k, root)] = dict(VSUS, sampleRoot=root, ampAttack=120, ampRelease=500); SAMPLE_OF['vch%d_%d' % (k, root)] = SAMPLE_OF['vsus%d' % root]
FZONES = {72: 'C4', 76: 'E4', 81: 'A4', 84: 'C5', 88: 'E5', 93: 'A5', 96: 'C6'}
for root, tag in FZONES.items():
    P['flst%d' % root] = dict(VSPIC, sampleRoot=root, ampRelease=90, reverb=0.3); SAMPLE_OF['flst%d' % root] = os.path.join(D, 'flutes', 'ready', 'stac_%s.wav' % tag)
    P['flsu%d' % root] = dict(VSUS, sampleRoot=root, ampAttack=25, reverb=0.35); SAMPLE_OF['flsu%d' % root] = os.path.join(D, 'flutes', 'ready', 'sus_%s.wav' % tag)
def fzone(note): return min(FZONES, key=lambda r: abs(r - note))
def flute(st, ln, note, vel=108, long=None):
    if long is None: long = ln >= 0.9
    ev(('flsu%d' if long else 'flst%d') % fzone(note), st, ln if long else max(ln, 0.25), note, vel)
# guitar: a power chord (root E3), harmonics (B4) and an Em9 strum (E2), all pitched by the notes; grit for crunch
P['gtr'] = dict(osc1Wave=5, sampleLoop=0, sampleStart=0, sampleEnd=1, sampleRoot=52, grit=0.45, ampAttack=1, ampDecay=600, ampSustain=0.8, ampRelease=70, reverb=0.12)
P['gtrh'] = dict(osc1Wave=5, sampleLoop=0, sampleStart=0, sampleEnd=1, sampleRoot=71, ampAttack=1, ampDecay=900, ampSustain=0.6, ampRelease=300, reverb=0.3,
                 delayOn=1, delayTime=DOT8, delayFeedback=0.35, delayMix=0.25)
P['gtr9'] = dict(osc1Wave=5, sampleLoop=0, sampleStart=0, sampleEnd=1, sampleRoot=40, grit=0.2, ampAttack=1, ampDecay=3000, ampSustain=0.5, ampRelease=600, reverb=0.25)
for part_, file_ in (('gtr', 'guit_e_fifths'), ('gtrh', 'guit_harmonics'), ('gtr9', 'guit_em9')): SAMPLE_OF[part_] = os.path.join(D, 'guitars', 'ready', file_ + '.wav')
def zone(note): return min(ZONES, key=lambda r: abs(r - note))
def violin(st, ln, note, vel=110, long=None):
    if long is None: long = ln >= 0.9
    ev(('vsus%d' if long else 'vspic%d') % zone(note), st, ln if long else max(ln, 0.3), note, vel)
def violin_chord(bar, vel=100, ln=3.9, up=12):
    for k, n in enumerate(VOICE[ch(bar)]): ev('vch%d_%d' % (k, zone(n + up)), b(bar) + 0.02, ln, n + up, vel)
def violin_hook(bar0, transpose=0, ending=82, vel=112):
    eighths = [77, 80, 84, 80, 77, 80, 84, 87, 85, 84, 80, 77, 85, 84, 80, 84]
    for i, note in enumerate(eighths): violin(b(bar0) + i * 0.5, 0.45, note + transpose, vel, long=False)
    violin(b(bar0) + 8.0, 0.95, 84 + transpose, vel, long=True)
    violin(b(bar0) + 9.0, 0.22, 72 + transpose, vel, long=False); violin(b(bar0) + 9.25, 0.22, 75 + transpose, vel, long=False)
    for st, note in [(9.5, 77), (10.0, 80), (10.5, 84), (11.0, 87), (11.5, 84)]: violin(b(bar0) + st, 0.45, note + transpose, vel, long=False)
    violin(b(bar0) + 12.0, 2.8, ending + transpose, vel, long=True)
# orchestra
STR = dict(osc1Wave=2, osc2On=1, osc2Wave=2, osc2Detune=9, osc2Level=0.9, osc3On=1, osc3Wave=2, osc3Detune=-9, osc3Level=0.9,
           filterOn=1, filterType=1, cutoff=2200, resonance=0.1, keyTrack=0.4, fltEnvAmount=0.15, fltAttack=300, fltDecay=900,
           fltSustain=0.7, ampAttack=220, ampDecay=900, ampSustain=0.9, ampRelease=700, flangerOn=1, flangerRate=0.1,
           flangerDepth=0.8, flangerFeedback=0.2, flangerMix=0.45, lfoOn=1, lfoShape=0, lfoRate=5.2, lfoToPitch=0.01, reverb=0.35)
for k in range(3): P['str%d' % k] = dict(STR)
P['stacc'] = dict(STR, ampAttack=4, ampDecay=110, ampSustain=0.0, ampRelease=50, fltAttack=1, fltDecay=100, fltSustain=0.0,
                  fltEnvAmount=0.4, lfoOn=0, reverb=0.2, flangerMix=0.3)
BRASS = dict(osc1Wave=2, osc2On=1, osc2Wave=2, osc2Detune=7, osc2Level=0.8, osc3On=1, osc3Wave=3, osc3Level=0.35, osc3Semis=-12,
             pulseWidth=0.35, filterOn=1, filterType=0, cutoff=700, resonance=0.2, drive=0.3, keyTrack=0.5, fltEnvAmount=0.55,
             fltAttack=70, fltDecay=350, fltSustain=0.45, ampAttack=22, ampDecay=300, ampSustain=0.85, ampRelease=160,
             glideMode=1, glide=20, reverb=0.3)
for k in range(3): P['bras%d' % k] = dict(BRASS)
P['brasM'] = dict(BRASS, ampAttack=12, ampSustain=0.9)
P['timp'] = dict(osc1Wave=0, osc2On=1, osc2Wave=1, osc2Semis=12, osc2Level=0.25, noiseLevel=0.06, filterOn=1, filterType=1,
                 cutoff=900, resonance=0.1, keyTrack=0.5, ampAttack=1, ampDecay=900, ampSustain=0, ampRelease=250, glideMode=2,
                 glide=70, reverb=0.35)
P['harp'] = dict(osc1Wave=1, osc2On=1, osc2Wave=0, osc2Semis=12, osc2Level=0.35, ampAttack=1, ampDecay=380, ampSustain=0,
                 ampRelease=300, delayOn=1, delayTime=DOT8, delayFeedback=0.4, delayMix=0.3, reverb=0.4, filterOn=1, filterType=1,
                 cutoff=3500, resonance=0.1, keyTrack=0.5)
# digital: 8-bit square arp and a 16-bit-console style saw/triangle arp (crushed / lo-fi'd in the mix)
P['chip'] = dict(osc1Wave=3, pulseWidth=0.25, osc2On=1, osc2Wave=3, osc2Semis=12, osc2Level=0.35, lfoOn=1, lfoShape=1, lfoSync=0,
                 lfoRate=5.0, lfoToPw=0.5, filterOn=0, ampAttack=1, ampDecay=90, ampSustain=0.4, ampRelease=30, reverb=0.05)
P['chip16'] = dict(osc1Wave=2, osc2On=1, osc2Wave=1, osc2Semis=12, osc2Level=0.4, filterOn=1, filterType=1, cutoff=5200,
                   resonance=0.2, ampAttack=2, ampDecay=300, ampSustain=0.4, ampRelease=120, delayOn=1, delayTime=DOT8,
                   delayFeedback=0.35, delayMix=0.25, reverb=0.2)

parts = {}; sets = {}; switches = {}
def add(part, st, ln, note, vel=110): parts.setdefault(part, []).append((st, ln, note, vel))
def setp(part, beat, pid, val): sets.setdefault(part, []).append((beat, pid, val))
GAP0 = b(GAP_BAR, GAP_BEAT); GAP1 = b(S5)
def clipgap(st, ln):                       # nothing sounds in the gap before the big drop
    if st >= GAP0 and st < GAP1: return None
    if st < GAP0 and st + ln > GAP0: ln = GAP0 - st - 0.02
    return ln
def ev(part, st, ln, note, vel=110):
    ln = clipgap(st, ln)
    if ln is not None and ln > 0.02: add(part, st, ln, note, vel)

ALIAS = {'chat': 'chatter'}
DEEPS = ('deep', 'deepyoi')
def growl(style, bar, ln=3.8, vel=122, beat0=0.0):          # now a wobble: the name is kept for the arrangement code
    style = ALIAS.get(style, style); w = WOBS[style]; root = ROOTS[ch(bar)]; t0 = b(bar, beat0)
    if clipgap(t0, ln) is None: return
    for k, v in w.items():
        if k != 'octv': setp('wob', t0 - 0.05, k, v)
    ev('wob', t0, ln, root + 12 * w['octv'], vel)
    ev('sub', t0, ln, subnote(root), 110)
def sinewob(bar, beat0, ln, rate=4, vel=112, up=12):
    setp('sinewob', b(bar, beat0) - 0.02, 'lfoSync', rate); ev('sinewob', b(bar, beat0), ln, subnote(ROOTS[ch(bar)]) + up, vel)

def hook(bar0, part, transpose=0, ending=82, vel=108, scale=0.9):
    eighths = [77, 80, 84, 80, 77, 80, 84, 87, 85, 84, 80, 77, 85, 84, 80, 84]
    for i, note in enumerate(eighths): ev(part, b(bar0) + i * 0.5, 0.5 * scale, note + transpose, vel)
    for st, ln, note in [(8.0, 0.95, 84), (9.0, 0.22, 72), (9.25, 0.22, 75), (9.5, 0.45, 77), (10.0, 0.45, 80), (10.5, 0.45, 84),
                         (11.0, 0.45, 87), (11.5, 0.45, 84), (12.0, 2.6, ending)]:
        ev(part, b(bar0) + st, ln, note + transpose, vel)

def strings(bar0, bars, vel=95):
    for bar in range(bar0, bar0 + bars):
        v = VOICE[ch(bar)]
        for k in range(3): ev('str%d' % k, b(bar) + 0.02, 3.95, v[k] + (0 if k < 2 else 0), vel)
def stab(bar, beat, ln=0.9, vel=120, bigger=True):             # an orchestra hit: brass power chord + timpani
    r = ROOTS[ch(bar)] + 12
    for k, n in enumerate((r, r + 7, r + 12)): ev('bras%d' % k, b(bar, beat), ln, n, vel)
    timp(bar, beat, ROOTS[ch(bar)] - 12 + 12, vel)
def timp(bar, beat, note, vel=118):
    ev('timp', b(bar, beat), 0.06, note + 7, vel); ev('timp', b(bar, beat) + 0.03, 0.9, note, vel)
def timp_roll(bar0, bars, vel0=70):
    n = int(bars * 8)
    for i in range(n):
        st = b(bar0) + i * 0.5; ev('timp', st, 0.4, ROOTS[ch(bar0)] - 12 + 12, int(vel0 + 55 * i / n))
def housebass(bar0, bars, vel=112):
    for bar in range(bar0, bar0 + bars):
        r = ROOTS[ch(bar)]
        for st, ln, iv in [(0.0, 0.3, 0), (0.5, 0.2, 12), (0.75, 0.2, 0), (1.5, 0.3, 12), (2.0, 0.3, 0), (2.5, 0.2, 7), (2.75, 0.2, 12),
                           (3.5, 0.3, 7 if bar % 2 == 0 else 10 if ch(bar) == 0 else 12)]:
            ev('housebass', b(bar, st), ln, r + iv, vel); ev('sub', b(bar, st), ln, subnote(r), 90)
def arp(part, bar0, bars, pattern, step=0.25, ln=0.2, vel=100, up=12, offset=0):
    for bar in range(bar0, bar0 + bars):
        v = VOICE[ch(bar)]; tones = [v[0], v[1], v[2], v[0] + 12]
        for i in range(int(4 / step)):
            ev(part, b(bar, i * step), ln, tones[pattern[i % len(pattern)] % 4] + up + offset, vel)
def stabs_offbeat(bar0, bars, pattern, vel=100):
    for bar in range(bar0, bar0 + bars):
        v = VOICE[ch(bar)]
        for st, ln in pattern:
            for k in range(3): ev('bras%d' % k, b(bar, st), ln, v[k] + 12, vel)
OFFBEATS = [(0.5, 0.3), (1.5, 0.3), (2.5, 0.3), (3.5, 0.3)]
def fx_riser(bar0, bars):
    ev('riser', b(bar0), bars * 4 - 0.1, 60, 120)
    steps = bars * 16
    for i in range(steps + 1): setp('riser', b(bar0) + i * bars * 4 / steps, 'cutoff', 150 * (60.0 ** (i / steps)))
def fx_downer(bar):
    add('downer', b(bar), 3.5, 60, 120)
    for i in range(33): setp('downer', b(bar) + i * 0.1, 'cutoff', 9000 * (0.03 ** (i / 32)))
def fx_dive(bar):
    add('dive', b(bar), 0.3, 65, 120); add('dive', b(bar) + 0.25, 3.5, 29, 120)

def yoi_hit(bar, st, ln, note, vel=118):
    ev('yoi', b(bar, st) - 0.06, 0.09, note - 3, vel); ev('yoi', b(bar, st), ln, note, vel)
def fills(bar0, kind, c):                # call and response answered in the second half of a growl bar
    r = ROOTS[c]
    if kind == 'yoi':
        for st, ln, iv in [(2.0, 0.45, 0), (2.5, 0.2, 3), (3.0, 0.45, 7), (3.5, 0.3, 10)]: yoi_hit(bar0, st, ln, r + 12 + iv)
    elif kind == 'laser':
        for k, n in enumerate([84, 80, 77, 72]): ev('laser', b(bar0, 2.0 + 0.25 * k), 0.2, n)
        for k, n in enumerate([72, 75, 77, 80]): ev('laser', b(bar0, 3.0 + 0.25 * k), 0.2, n)
    elif kind == 'sine':
        sinewob(bar0, 2.0, 1.9, rate=6 if bar0 % 2 else 4)
    elif kind == 'screech':
        ev('screech', b(bar0, 2.5), 0.22, 65); ev('screech', b(bar0, 2.75), 0.22, 68); ev('screech', b(bar0, 3.0), 0.45, 72)
        ev('gate', b(bar0, 3.5), 0.45, r + 12)
HOLD2 = ('wub', 'deep', 'gargle', 'robot')            # these hold two beats and something answers
def drop_block(bar0, bars, styles, big=False):
    for i in range(bars):
        bar = bar0 + i; c = ch(bar); st = styles[i % len(styles)]
        if st in ('chatter', 'machine', 'scream'):
            growl(st, bar, 3.0); fills(bar, 'laser', c); add('choir', b(bar, 3.5), 0.4, ROOTS[c] + 36, 110)
        elif st in HOLD2:
            growl(st, bar, 2.0); fills(bar, ['yoi', 'sine', 'screech', 'sine'][i % 4], c)
        else:
            growl(st, bar, 3.8)
        if i % 4 == 0: stab(bar, 0.0, 0.8, 120)
        if i % 4 == 2 and big: stab(bar, 0.0, 0.8, 115)


P['sinewob'] = dict(osc1Wave=0, osc2On=1, osc2Wave=0, osc2Semis=12, osc2Level=0.45, osc3On=1, osc3Wave=1, osc3Semis=-12, osc3Level=0.55,
                    fmAmount=0.08, fmRatio=1, lfoOn=1, lfoShape=0, lfoSync=4, lfoToAmp=0.8, lfoToPitch=0.07, lfoToFm=0.3, grit=0.25,
                    ampAttack=6, ampDecay=200, ampSustain=1, ampRelease=120, glideMode=2, glide=140)
def wonk(bar, beat0=0.0, ln=3.8, rate=4, vel=120, shape=0):
    """the big wonky sine: a wobbling note that slides up a fifth, dips below and comes home"""
    r = subnote(ROOTS[ch(bar)]) + 12; t0 = b(bar, beat0)
    if clipgap(t0, ln) is None: return
    setp('sinewob', t0 - 0.03, 'lfoSync', rate); setp('sinewob', t0 - 0.03, 'lfoShape', shape)
    ev('sinewob', t0, ln * 0.52, r, vel)
    ev('sinewob', t0 + ln * 0.5, ln * 0.27, r + 7, vel)            # overlaps: a slide, not a new attack
    ev('sinewob', t0 + ln * 0.75, ln * 0.14, r - 5, vel)
    ev('sinewob', t0 + ln * 0.87, ln * 0.13, r, vel)
# ---- FM patches (the synth's new FM operator, vowel filter and grit) -----------------------------------------
P['fmwob'] = dict(osc1Wave=0, osc2On=1, osc2Wave=0, osc2Semis=-12, osc2Level=0.5, fmAmount=0.12, fmRatio=1, lfoOn=1, lfoShape=0, lfoSync=4,
                  lfoToFm=0.6, filterOn=1, filterType=1, cutoff=2600, resonance=0.2, keyTrack=0.3, grit=0.15, ampAttack=3, ampDecay=200,
                  ampSustain=1, ampRelease=70, glideMode=1, glide=30, flangerOn=1, flangerRate=0.15, flangerDepth=0.4, flangerFeedback=0.3, flangerMix=0.2)
P['fmbell'] = dict(osc1Wave=0, osc2On=1, osc2Wave=0, osc2Semis=12, osc2Level=0.3, fmAmount=0.55, fmRatio=3.5, ampAttack=1, ampDecay=520,
                   ampSustain=0.0, ampRelease=420, delayOn=1, delayTime=DOT8, delayFeedback=0.4, delayMix=0.25, reverb=0.3)
P['fmkeys'] = dict(osc1Wave=0, osc2On=1, osc2Wave=0, osc2Semis=12, osc2Level=0.2, fmAmount=0.3, fmRatio=1, lfoOn=1, lfoShape=0, lfoRate=4.5,
                   lfoToAmp=0.15, ampAttack=2, ampDecay=700, ampSustain=0.2, ampRelease=300, reverb=0.35, delayOn=1, delayTime=DOT8,
                   delayFeedback=0.3, delayMix=0.18)
P['fmbrass'] = dict(osc1Wave=0, osc2On=1, osc2Wave=2, osc2Level=0.45, osc2Detune=7, fmAmount=0.5, fmRatio=1, grit=0.25, filterOn=1,
                    filterType=1, cutoff=1500, resonance=0.2, keyTrack=0.5, fltEnvAmount=0.4, fltAttack=40, fltDecay=300, fltSustain=0.6,
                    ampAttack=12, ampDecay=300, ampSustain=0.9, ampRelease=120, glideMode=1, glide=25, reverb=0.25, delayOn=1,
                    delayTime=DOT8, delayFeedback=0.25, delayMix=0.14)
P['fmlead'] = dict(osc1Wave=0, fmAmount=0.75, fmRatio=2, lfoOn=1, lfoShape=1, lfoSync=3, lfoToFm=0.2, osc2On=1, osc2Wave=3, osc2Semis=12,
                   osc2Level=0.2, ampAttack=2, ampDecay=250, ampSustain=0.7, ampRelease=100, delayOn=1, delayTime=DOT8, delayFeedback=0.3,
                   delayMix=0.2, reverb=0.2)
P['growlfm'] = dict(osc1Wave=2, osc2On=1, osc2Wave=3, osc2Level=0.6, osc3On=1, osc3Wave=3, osc3Semis=-12, osc3Level=0.4, fmAmount=0.45,
                    fmRatio=2, lfoOn=1, lfoShape=0, lfoSync=5, lfoToFm=0.3, lfoToCutoff=0.4, filterOn=1, filterType=5, cutoff=700,
                    resonance=0.6, drive=0.5, keyTrack=0.2, grit=0.6, ampAttack=1, ampDecay=200, ampSustain=1, ampRelease=35,
                    flangerOn=1, flangerRate=0.22, flangerDepth=0.6, flangerFeedback=0.7, flangerMix=0.3)
WOBS.update({
    'vowel':   dict(filterType=5, cutoff=750, resonance=0.6, lfoShape=0, lfoSync=4, lfoToCutoff=0.45, fmAmount=0.3, grit=0.2, octv=0),
    'fmtalk':  dict(filterType=5, cutoff=900, resonance=0.5, lfoShape=1, lfoSync=5, lfoToCutoff=0.40, fmAmount=0.5, grit=0.3, octv=0),
})
import random
rnd = random.Random(110)
def wobble(style, bar, beat0=0.0, ln=3.8, vel=122, note=None):
    w = WOBS[style]; root = ROOTS[ch(bar)] if note is None else note; t0 = b(bar, beat0)
    if clipgap(t0, ln) is None: return
    for k, v in w.items():
        if k != 'octv': setp('wob', t0 - 0.05, k, v)
    ev('wob', t0, ln, root + 12 * w['octv'], vel); ev('sub', t0, ln, subnote(root), 110)
def stutter(bar, beat0=0.0, vel=124, tail=1.9, note=None):
    """g-g-g-g-gr-gr-growwwl: four sixteenths, two eighths, then the long growl"""
    r = ROOTS[ch(bar)] if note is None else note; t = b(bar, beat0)
    for k in range(4): ev('growlfm', t + 0.25 * k, 0.16, r, vel)
    for k in range(2): ev('growlfm', t + 1.0 + 0.5 * k, 0.36, r, vel)
    ev('growlfm', t + 2.0, tail, r, vel)
    ev('sub', t, 0.9, subnote(r), 110); ev('sub', t + 1.0, 0.9, subnote(r), 110); ev('sub', t + 2.0, tail, subnote(r), 110)
def beeps(bar0, bars, density=0.85, vel=(60, 100)):
    for i in range(bars * 8):
        if rnd.random() > density: continue
        ev('beep', b(bar0) + i * 0.5, 0.2, 89 if rnd.random() < 0.75 else rnd.choice([84, 92, 96, 87]), rnd.randint(*vel))
def synth_note(part):
    return lambda st, ln, note, vel, long=None: ev(part, st, ln, note, vel)
def hook7(bar0, play, transpose=0, vel=108, stutter=True, octave_move=True):
    """the melody over seven bars, with stutters (da-da-da-da on the accents) and the last three bars an octave up"""
    if isinstance(play, str): play = synth_note(play)
    eighths = [77, 80, 84, 80, 77, 80, 84, 87, 85, 84, 80, 77, 85, 84, 80, 84]
    def run(t0, tr, v):
        for i, note in enumerate(eighths):
            if stutter and i in (0, 8):                                      # stutter the first note of each bar
                play(t0 + i * 0.5, 0.2, note + tr, v, False); play(t0 + i * 0.5 + 0.25, 0.2, note + tr, v, False)
            else: play(t0 + i * 0.5, 0.45, note + tr, v, False)
    run(b(bar0), transpose, vel)
    if stutter:
        for k in range(4): play(b(bar0) + 8.0 + 0.25 * k, 0.2, 84 + transpose, vel, False)      # da-da-da-da
    else: play(b(bar0) + 8.0, 0.95, 84 + transpose, vel, True)
    play(b(bar0) + 9.0, 0.22, 72 + transpose, vel, False); play(b(bar0) + 9.25, 0.22, 75 + transpose, vel, False)
    for st, note in [(9.5, 77), (10.0, 80), (10.5, 84), (11.0, 87), (11.5, 84)]: play(b(bar0) + st, 0.45, note + transpose, vel, False)
    play(b(bar0) + 12.0, 2.8, 82 + transpose, vel, True)
    up = transpose + (12 if octave_move else 0)
    run(b(bar0 + 4), up, vel)
    if stutter:
        for k in range(8): play(b(bar0 + 6) + 0.25 * k, 0.2, 89 + up - 12 * (k % 2 if octave_move else 0), min(127, vel + k), False)   # octave-flipping stutter
        play(b(bar0 + 6) + 2.0, 1.8, 89 + up, vel, True)
    else: play(b(bar0 + 6), 3.0, 89 + up, vel, True)

# ===== SECTION 1 (0:00): guitars: power-chord chugs, harmonics, a strum; flute answers; the big wonky sine =========
GROOT = [53, 49, 56, 51]                                            # F3, Db3, Ab3, Eb3 power chords
for i, bar in enumerate(range(S1, S2)):
    g = GROOT[ch(bar)]
    for st, ln, v in [(0.0, 0.45, 124), (0.75, 0.2, 100), (1.0, 0.2, 96), (1.5, 0.45, 118), (2.25, 0.2, 100), (2.5, 0.2, 96), (3.0, 0.3, 116), (3.5, 0.45, 122)]:
        ev('gtr', b(bar, st), ln, g + (12 if (i % 4 == 3 and st >= 3.0) else 0), v)
    v_ = VOICE[ch(bar)]
    for k in range(8): ev('gtrh', b(bar, k * 0.5), 0.45, [v_[0], v_[2], v_[1], v_[2]][k % 4] + (12 if i % 2 else 0), 84)      # harmonics arp, octave moving
    wonk(bar, 0.0, 3.8, rate=[4, 6, 4, 3, 5, 4, 6][i], shape=i % 2)
ev('gtr9', b(S1), 7.5, 41, 118); ev('gtr9', b(S1 + 4), 7.5, 41, 118)
for i, note in enumerate([84, 87, 89, 87, 84, 80, 84, 87]): flute(b(S1 + 2) + 2 + i * 0.25, 0.22, note, 104, long=False)
flute(b(S1 + 3), 3.5, 89, 104, long=True)
for i, note in enumerate([89, 87, 84, 87, 89, 92, 89, 87]): flute(b(S1 + 5) + i * 0.5, 0.4, note, 106, long=False)
flute(b(S1 + 6), 3.0, 84, 106, long=True)
fx_riser(S2 - 2, 2)
# ===== SECTION 2 (0:15): house bass, the melody on the robot lead, brass stabs, 8-bit counter line ============
housebass(S2, 7)
hook7(S2, 'robot'); hook7(S2, flute, 0, 100, stutter=False)
for bar in range(S2 + 4, S3): violin_chord(bar, 88)
stabs_offbeat(S2, 7, OFFBEATS, 96)
for bar in range(S2, S3): arp('chip', bar, 1, [0, 1, 2, 3, 2, 1, 3, 2], 0.25, 0.2, 86, 24 if (bar - S2) % 2 else 12)
stab(S2, 0.0, 1.0, 118); stab(S2 + 4, 0.0, 1.0, 118)
# ===== SECTION 3 (0:30): the drop: stuttered FM growl against wobbles, screeches, lasers ========================
plan3 = ['sine', 'wub', 'stut', 'sine', 'chatter', 'sine', 'stut']
for i, kind in enumerate(plan3):
    bar = S3 + i
    if kind == 'sine':
        wonk(bar, 0.0, 3.8, rate=[4, 5, 6, 4, 3, 6, 4][i], shape=i % 2, vel=124)
    elif kind == 'stut':
        stutter(bar, 0.0, tail=1.9)
        if i in (2, 6): fills(bar, 'laser', ch(bar))
    else:
        wobble(kind, bar, 0.0, 2.9); ev('screech', b(bar, 3.0), 0.3, 77 + 3 * i, 116); ev('screech', b(bar, 3.2), 0.6, 84 + 3 * i, 116)
for bar in range(S3, S4): arp('fmlead', bar, 1, [0, 2, 1, 3, 2, 3, 1, 2], 0.25, 0.2, 88, 24 if (bar - S3) % 2 == 0 else 36)
fx_dive(S3); fx_downer(S3)
ev('screech', b(S3 + 1, 1.5), 0.3, 80, 110); ev('screech', b(S3 + 1, 1.7), 0.5, 87, 110)
# ===== SECTION 4 (0:46): real violins with the melody, FM keys, timpani, strings; then the build and the stop ===
violin_hook(S4, 0, 82, 116)
for i, note in enumerate([84, 87, 89, 92, 89, 87, 84, 80]): flute(b(S4 + 2) + i * 0.5, 0.45, note, 102, long=False)
flute(b(S4 + 3), 3.6, 89, 104, long=True); flute(b(S4 + 4), 3.6, 92, 104, long=True)
for bar in range(S4, S4 + 4): violin_chord(bar, 85, up=0)
arp('fmkeys', S4, 7, [0, 2, 1, 3, 2, 3, 1, 2], 0.25, 0.3, 92, 12)
for bar in range(S4 + 5, S4 + 7):
    v = VOICE[ch(bar)]; tones = [v[0] + 12, v[1] + 12, v[2] + 12, v[0] + 24]
    for i in range(16):
        st = b(bar, i * 0.25)
        if clipgap(st, 0.2) is not None: violin(st, 0.2, tones[[0, 1, 2, 3, 2, 1][i % 6]], 112, long=False)
strings(S4, 5, 92)
for bar in range(S4, S4 + 5): timp(bar, 0.0, ROOTS[ch(bar)], 105); wonk(bar, 0.0, 3.9, rate=3, vel=104)
for i, note in enumerate([77, 80, 84, 80, 77, 80, 84, 87, 85, 84, 80, 77, 85, 84, 80, 84]): violin(b(S4 + 4) + i * 0.5, 0.45, note, 118, long=False)
for bar in range(S4 + 4, S4 + 7): violin_chord(bar, 100)
arp('stacc', S4 + 5, 2, [0, 1, 2, 3, 2, 1], 0.25, 0.2, 108, 12)
timp_roll(S4 + 5, 2, 75); fx_riser(S4 + 5, 2)
for i in range(12): ev('sinewob', b(S4 + 6) + i * 0.25, 0.3, 41 + i, 100 + i)          # the sine climbs into the stop
add('choir', b(S4 + 6, 2.0), 0.7, 72, 120)
# ===== SECTION 5 (1:01): the final drop: FM brass melody, vowel and FM-talk wobbles, stutters, 16-bit arps ======
hook7(S5, 'fmbrass', 0, 120); hook7(S5, 'fmlead', 12, 96)
hook7(S5, violin, 0, 108, stutter=False); hook7(S5, flute, 12, 98, stutter=False, octave_move=False)
for bar in range(S5, END): violin_chord(bar, 90)
plan5 = ['sine', 'vowel', 'sine', 'deep', 'stut', 'sine', 'robot']
for i, kind in enumerate(plan5):
    bar = S5 + i
    if kind == 'sine': wonk(bar, 0.0, 3.8, rate=[4, 4, 6, 4, 4, 5, 4][i], shape=(i // 2) % 2, vel=126)
    elif kind == 'stut': stutter(bar, 0.0, tail=1.9)
    else: wobble(kind, bar, 0.0, 3.8)
    if i % 2 == 0: stab(bar, 0.0, 0.8, 120)
arp('chip16', S5, 7, [0, 1, 2, 3], 0.25, 0.2, 90, 12); arp('fmbell', S5, 7, [3, 1, 2, 0, 2, 1], 0.5, 0.4, 84, 24)
beeps(S5, 7, 0.9)
fx_dive(S5); fx_downer(S5)
ev('screech', b(S5 + 3, 3.25), 0.3, 84, 116); ev('screech', b(S5 + 3, 3.45), 0.5, 91, 116)
# the end: one last hit
stab(END, 0.0, 4.0, 124); setp('sinewob', b(END) - 0.03, 'lfoSync', 3); ev('sinewob', b(END), 3.8, 41, 124); ev('sinewob', b(END) + 3.0, 2.5, 29, 124); strings(END, 1, 95)
# ---- score writing ----------------------------------------------------------------------------------------------
for name, notes in parts.items():
    pn = P[name]
    patch = dict(BASE); patch.update(pn)
    if name == 'sub':
        for bar0, on, amp_, cut_ in [(S1, 0, 0, 0)]:
            setp('sub', b(bar0) - 0.02, 'lfoOn', on); setp('sub', b(bar0) - 0.02, 'lfoToAmp', amp_); setp('sub', b(bar0) - 0.02, 'lfoToCutoff', cut_)
    with open(os.path.join(SC, name + '.score'), 'w') as f:
        f.write('bpm %d\n' % BPM)
        if name == 'choir': f.write('sample "%s"\n' % CHOIR)
        if name in SAMPLE_OF: f.write('sample "%s"\n' % SAMPLE_OF[name])
        for k, v in patch.items(): f.write('param %s %s\n' % (k, v))
        for (st, file) in sorted(switches.get(name, [])): f.write('samplesw %.4f "%s"\n' % (st, file))
        for (beat, pid, val) in sorted(sets.get(name, []), key=lambda t: t[0]): f.write('set %.4f %s %s\n' % (beat, pid, val))
        shift = -12 if name == 'choir' else 0
        for (st, ln, n, v) in sorted(notes): f.write('note %.4f %.4f %d %d\n' % (st, ln, n + shift, v))
        f.write('length %d\n' % ((END + 1) * 4))
for name in list(sets):
    if name not in parts: print('warning: settings for a part with no notes:', name)
json.dump({'bpm': BPM, 'sections': dict(S1=S1, S2=S2, S3=S3, S4=S4, S5=S5, END=END, TAIL=END + 2), 'gap': [GAP_BAR, GAP_BEAT], 'parts': sorted(parts)}, open(os.path.join(D, 'song.json'), 'w'), indent=1)
print('parts:', ', '.join('%s(%d)' % (k, len(v)) for k, v in sorted(parts.items())))
