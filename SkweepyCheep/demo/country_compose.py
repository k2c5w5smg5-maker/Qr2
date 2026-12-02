# "Skweepy Country" v2: every instrument is a real recording played through Skweepy's sampler (the tongue), one recording
# loaded per note (nearest pitch, dynamic layer, a fresh take), with the synth's glide for slides and bends and its envelope
# for volume-pedal swells. The fiddle is glitched with the tongue's granular mode, stutters, pitch jumps and a tape stop.
#   acoustic + electric guitar: Karoryfer "Shinyguitar" (CC0)          fiddle: VSCO 2 CE solo violin, arco vibrato (CC0)
#   upright bass: VSCO 2 CE solo contrabass pizzicato (CC0)              piano: VSCO 2 CE upright piano (Ivy Audio, free)
import json, os, math, random, re, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'track')); from wavio import read
import numpy as np
BPM = 112
D = os.path.dirname(os.path.abspath(__file__)); SC = os.path.join(D, 'scores'); SPD = os.path.join(D, '..')
rnd = random.Random(1977)
def b(bar, beat=0.0): return bar * 4 + beat
parts = {}; ccs = {}; sets = {}; sws = {}
def ev(part, st, ln, note, vel=96): parts.setdefault(part, []).append((st, ln, note, vel))
def cc(part, beat, num, val): ccs.setdefault(part, []).append((beat, num, max(0, min(127, int(round(val))))))
def setp(part, beat, pid, val): sets.setdefault(part, []).append((beat, pid, val))
def breath_note(part, st, ln, peak=104, start=52, end=70, legato=False):
    steps = max(4, int(ln * 8))
    for i in range(steps + 1):
        u = i / steps
        v = start + (peak - start) * math.sin(min(1.0, u / 0.35) * math.pi / 2) if u < 0.35 else peak + (end - peak) * ((u - 0.35) / 0.65) ** 1.3
        cc(part, st + u * ln, 2, v)
    if not legato: cc(part, st + ln + 0.02, 2, 0)
# ---- sample banks: (root, layer, take) -> file; each file's onset becomes its start marker -------------------------------
PC = dict(c=0, db=1, d=2, eb=3, e=4, f=5, gb=6, g=7, ab=8, a=9, bb=10, b=11)
PCS = {'C': 0, 'C#': 1, 'D': 2, 'D#': 3, 'E': 4, 'F': 5, 'F#': 6, 'G': 7, 'G#': 8, 'A': 9, 'A#': 10, 'B': 11}
_onset = {}
def onset_frac(path):
    if path not in _onset:
        x, sr = read(path); a = np.abs(x).max(axis=1); i = int(np.argmax(a > 0.06 * a.max()))
        _onset[path] = max(0.0, (i - int(0.004 * sr)) / len(a))
    return _onset[path]
def shiny(kind, suffix):
    bank = {}
    folder = os.path.join(SPD, 'dl', 'shiny', 'Samples', kind)
    for f in os.listdir(folder):
        m = re.match(r'([a-g]b?)(\d)_vl(\d)_rr(\d)_%d\.wav$' % suffix, f)
        if m: bank.setdefault((12 * (int(m.group(2)) + 1) + PC[m.group(1)], int(m.group(3))), []).append(os.path.join(folder, f))
    return bank
ACOU = shiny('acoustic', 1); ELEC = shiny('electric', 2)
VLN = {}
vdir = os.path.join(SPD, 'vsco', 'repo', 'Strings', 'Solo Violin', 'Arco Vib')
for f in os.listdir(vdir):
    m = re.match(r'LLVln_ArcoVib_([A-G]#?)(\d)_(p|f)\.wav$', f)
    if m: VLN.setdefault((12 * (int(m.group(2)) + 1) + PCS[m.group(1)], 1 if m.group(3) == 'p' else 2), []).append(os.path.join(vdir, f))
BASS = {}
bdir = os.path.join(SPD, 'samples', 'cbass')                 # the VSCO files, linked without '#' in their names
for f in os.listdir(bdir):
    m = re.match(r'BKCtbss_Pizz_([A-G]s?)(\d)_v(\d)_rr(\d)\.wav$', f)
    if m: BASS.setdefault((12 * (int(m.group(2)) + 2) + PCS[m.group(1).replace('s', '#')], int(m.group(3))), []).append(os.path.join(bdir, f))
PNO = {}
pdir = os.path.join(SPD, 'vsco', 'repo', 'Keys', 'Upright Piano')
for f in os.listdir(pdir):
    m = re.match(r'Player_dyn(\d)_rr1_(\d+)\.wav$', f)
    if m: PNO.setdefault((21 + 2 * int(m.group(2)), int(m.group(1))), []).append(os.path.join(pdir, f))
def choose(bank, note, layer):
    roots = sorted({r for (r, l) in bank})
    root = min(roots, key=lambda r: (abs(r - note), -r))
    layers = sorted({l for (r, l) in bank if r == root})
    lay = min(layers, key=lambda l: abs(l - layer))
    return root, rnd.choice(bank[(root, lay)])
def play(part, bank, st, ln, note, vel, layer, start_extra=0.0, switch=True):
    """one real note: load the recording just before it, set its root and its start marker (its onset)"""
    if switch:
        root, path = choose(bank, note, layer)
        sws.setdefault(part, []).append((st - 0.012, path))
        setp(part, st - 0.011, 'sampleRoot', root)
        setp(part, st - 0.011, 'sampleStart', round(onset_frac(path) + start_extra, 5))
    ev(part, st, ln, note, vel)
SAMPLER = dict(osc1On=1, osc2On=0, osc3On=0, sampleLoop=0, sampleStart=0.0, sampleEnd=1.0, osc1Level=1.0, dynamics=2, filterOn=0, glideMode=0, glide=0,
               ampAttack=0.5, ampDecay=4000, ampSustain=1, ampRelease=45, reverb=0.0, lfoOn=0, grainOn=0)
P = {}
P['g'] = dict(SAMPLER)
P['bass'] = dict(SAMPLER, ampRelease=90)
P['piano'] = dict(SAMPLER, ampRelease=220)
P['fiddle'] = dict(SAMPLER, dynamics=1, breathSmooth=14, ampAttack=6, ampRelease=140, glideMode=1, glide=70, grainSize=70, grainDensity=45, grainSpray=0.05,
                   grainPitch=0.0, grainScan=0.0, reverb=0.0)
P['steel'] = dict(SAMPLER, ampAttack=320, ampDecay=6000, ampRelease=700, glideMode=1, glide=300, lfoOn=1, lfoShape=0, lfoRate=4.6, lfoToPitch=0.004,
                  lfoDelay=700, delayOn=1, delayTime=round(60000.0 / BPM * 0.75, 1), delayFeedback=0.22, delayMix=0.16)
P['lead'] = dict(SAMPLER, ampRelease=60, glideMode=1, glide=65, grit=0.12, delayOn=1, delayTime=round(60000.0 / BPM / 4.8, 1), delayFeedback=0.08, delayMix=0.22)
def vlayer(vel, n=4): return 1 + min(n - 1, max(0, int((vel - 40) / (88.0 / n))))
# ---- the form ---------------------------------------------------------------------------------------------------------
VO = dict(G=[43, 47, 50, 55, 59, 67], C=[43, 48, 52, 55, 60, 64], D=[None, 45, 50, 57, 62, 66], D7=[None, 45, 50, 57, 60, 66])
ALT = dict(G=(0, 2), C=(1, 0), D=(2, 1), D7=(2, 1))
INTRO = ['G', 'C', 'D', 'G']; VERSE = ['G', 'G', 'C', 'G', 'G', 'G', 'D', 'D']; CHORUS = ['C', 'G', 'D', 'G', 'C', 'G', 'D7', 'G']
BREAK = ['G', 'G', 'C', 'G', 'D', 'D', 'G', 'G']; OUTRO = ['C', 'D7', 'G']
FORM = INTRO + VERSE + CHORUS + BREAK + CHORUS + OUTRO; END = len(FORM)
def chord(bar): return FORM[min(bar, END - 1)]
# ---- acoustic guitars (two players, one sampler per string) -------------------------------------------------------------
gstrum = {}
def strum(player, t, ch, strings, down, vel, spread):
    order = strings if down else list(reversed(strings))
    for j, s in enumerate(order):
        n = VO[ch][s]
        if n is None: continue
        gstrum.setdefault((player, s), []).append((t + j * spread + rnd.uniform(-0.006, 0.006), max(40, min(118, vel - (3 * j if down else 2 * j) + rnd.randint(-4, 4))), n))
def boom_chicka(player, bar, vel=92, extra_up=False):
    ch = chord(bar); rs, alt = ALT[ch]; t0 = b(bar)
    strum(player, t0, ch, [rs], True, vel + 6, 0.022); strum(player, t0 + 1, ch, list(range(rs + 1, 6)), True, vel, 0.022)
    strum(player, t0 + 2, ch, [alt], True, vel + 2, 0.022); strum(player, t0 + 3, ch, list(range(rs + 1, 6)), True, vel - 2, 0.022)
    for u in (1.5, 3.5) + ((2.5,) if extra_up else ()): strum(player, t0 + u, ch, [3, 4, 5], False, vel - 16, 0.018)
def full_strums(player, bar, vel=96):
    ch = chord(bar); rs, _ = ALT[ch]; t0 = b(bar); all_ = list(range(rs, 6))
    for st, down, dv, strs in [(0, True, 4, all_), (1, True, -2, all_[1:]), (1.5, False, -14, [2, 3, 4, 5]), (2.5, False, -12, [3, 4, 5]),
                               (3, True, -4, all_[1:]), (3.5, False, -14, [2, 3, 4, 5])]:
        strum(player, t0 + st, ch, strs, down, vel + dv, 0.024 if down else 0.017)
def crosspick(player, bar, vel=84):                       # the break: picked arpeggios instead of strums
    ch = chord(bar); rs, _ = ALT[ch]; seq = [rs, 3, 4, 5, rs + 1, 3, 4, 5] if rs < 2 else [rs, 3, 4, 5, rs + 1, 4, 3, 5]
    for i, s in enumerate(seq): strum(player, b(bar) + 0.5 * i, ch, [s], True, vel + (8 if i % 4 == 0 else 0), 0.0)
for bar in range(0, 4): boom_chicka('A', bar, 84)
for bar in range(4, 12): boom_chicka('A', bar, 92)
for bar in list(range(12, 20)) + list(range(28, 36)): full_strums('A', bar, 98); boom_chicka('B', bar, 86, extra_up=True)
for bar in range(20, 28): boom_chicka('A', bar, 92, extra_up=bar >= 24); crosspick('B', bar, 80)
for bar in (36, 37): full_strums('A', bar, 96); boom_chicka('B', bar, 84)
strum('A', b(38), 'G', [0, 1, 2, 3, 4, 5], True, 108, 0.05); strum('B', b(38) + 0.02, 'G', [0, 1, 2, 3, 4, 5], True, 100, 0.06)
for (player, s), hits in gstrum.items():
    hits.sort()
    for i, (t, v, n) in enumerate(hits):
        nxt = hits[i + 1][0] if i + 1 < len(hits) else t + 6
        play('g%s%d' % (player, s), ACOU, t, max(0.08, min(6.0, nxt - t - 0.07)), n, v, 4 if v >= 100 else 3 if v >= 76 else 2)
for bar in range(4, 36):                                  # "chicka" chucks on 2 and 4
    if 20 <= bar < 24: continue
    for st in (1, 3):
        path = os.path.join(SPD, 'dl', 'shiny', 'Samples', 'acoustic', 'mute_strings%d_rr%d_1.wav' % (rnd.randint(1, 4), rnd.randint(1, 5)))
        sws.setdefault('gmute', []).append((b(bar, st) - 0.002, path)); setp('gmute', b(bar, st) - 0.001, 'sampleRoot', 60); ev('gmute', b(bar, st) + 0.01, 0.2, 60, 72 if bar < 12 else 82)
# ---- upright bass (real pizzicato) ----------------------------------------------------------------------------------------
FIFTH = dict(G=38, C=43, D=45, D7=45); ROOT = dict(G=43, C=36, D=38, D7=38)
for bar in range(4, 38):
    ch = chord(bar); nx = chord(bar + 1); r = ROOT[ch]; f = FIFTH[ch]
    play('bass', BASS, b(bar, 0), 0.95, r, 108, 3)
    if nx != ch and bar < 37:
        t = ROOT[nx]; w = [t - 2, t - 1] if t > r else [t + 2, t + 1]
        play('bass', BASS, b(bar, 2), 0.95, f, 100, 3); play('bass', BASS, b(bar, 3), 0.48, w[0], 94, 1); play('bass', BASS, b(bar, 3.5), 0.48, w[1], 98, 1)
    else:
        play('bass', BASS, b(bar, 2), 0.95, f, 100, 3)
play('bass', BASS, b(38), 3.0, 43, 112, 3)
# ---- fiddle: real solo violin through the tongue, breath-shaped bows, slides into long notes, and glitches ----------------
VMEL = [(0, .5, 67), (.5, .5, 69), (1, 1, 71), (2, 1, 74), (3, 1, 71), (4, 1.5, 69), (5.5, .5, 67), (6, 2, 67),
        (8, .5, 67), (8.5, .5, 69), (9, 1, 72), (10, 1, 76), (11, 1, 72), (12, 3, 71), (15, 1, 69),
        (16, .5, 67), (16.5, .5, 69), (17, 1, 71), (18, 1, 74), (19, 1, 76), (20, 1.5, 74), (21.5, .5, 71), (22, 2, 67),
        (24, 1, 66), (25, 1, 69), (26, 1, 74), (27, 1, 72), (28, 3, 69)]
CMEL = [(0, 1, 76), (1, .5, 74), (1.5, .5, 72), (2, 1.5, 76), (3.5, .5, 79), (4, 1.5, 79), (5.5, .5, 76), (6, 2, 74),
        (8, 1, 74), (9, .5, 72), (9.5, .5, 71), (10, 1, 69), (11, 1, 66), (12, 3, 67), (15, 1, 71),
        (16, 1, 72), (17, .5, 74), (17.5, .5, 76), (18, 1.5, 79), (19.5, .5, 76), (20, 1, 79), (21, 1, 83), (22, 2, 81),
        (24, 1, 78), (25, .5, 76), (25.5, .5, 74), (26, 1, 78), (27, 1, 81), (28, 3, 79), (31, 1, 74)]
def bowed(part, t, ln, n, peak, layer, slide=False):
    if slide:                                             # slide up a tone into the note: the recording of the target, bent up
        play(part, VLN, t, 0.16, n - 2, 100, layer); ev(part, t + 0.1, ln - 0.13, n, 100)
    else:
        play(part, VLN, t, ln - 0.03, n, 100, layer)
    breath_note(part, t, ln - 0.03, peak=peak, start=58, end=80)
def stutter(part, t, n, count=6, step=0.125, peak=104):
    """retrigger the same recording in 32nds/16ths: the attack repeats (no new recording between hits)"""
    setp(part, t - 0.01, 'ampRelease', 12)
    for i in range(count):
        play(part, VLN, t + i * step, step * 0.7, n, 100, 2, switch=(i == 0)); cc(part, t + i * step, 2, peak - 2 * i)
    cc(part, t + count * step, 2, 0); setp(part, t + count * step, 'ampRelease', 140)
def freeze(part, t, ln, n, pitch_spread=0.0, peak=96):
    """granular freeze: the tongue's grains hold one spot of the recording and smear it"""
    setp(part, t - 0.01, 'grainOn', 1); setp(part, t - 0.01, 'grainScan', 0.0); setp(part, t - 0.01, 'grainPitch', pitch_spread)
    play(part, VLN, t, ln, n, 100, 2, start_extra=0.03); breath_note(part, t, ln, peak=peak, start=70, end=60)
    setp(part, t + ln + 0.05, 'grainOn', 0)
def tape_stop(part, t, ln, n, peak=100):
    setp(part, t - 0.01, 'glideMode', 2); setp(part, t - 0.01, 'glide', 900)
    play(part, VLN, t, 0.25, n, 100, 2); ev(part, t + 0.2, ln - 0.2, n - 24, 100)
    breath_note(part, t, ln, peak=peak, start=90, end=40)
    setp(part, t + ln + 0.05, 'glideMode', 1); setp(part, t + ln + 0.05, 'glide', 70)
for st, ln, n in VMEL:                                    # verse: softer bows
    bowed('fiddle', b(4) + st, ln, n, 84, 1, slide=ln >= 2)
def chorus_fiddle(bar0, glitch_ends=True):
    for st, ln, n in CMEL:
        t = b(bar0) + st
        if glitch_ends and st in (12, 28):                # the long notes at the ends of the lines break up
            bowed('fiddle', t, 1.0, n, 108, 2); stutter('fiddle', t + 1.0, n, 8, 0.125); freeze('fiddle', t + 2.0, ln - 2.0, n + 12, 0.0, 84)
        else:
            bowed('fiddle', t, ln, n, 108, 2, slide=ln >= 1.5)
chorus_fiddle(12)
# the glitch break (bars 20-23): the violin chopped, pitched, frozen and stopped by the tongue
GB = b(20)
for i, (st, n) in enumerate([(0, 67), (0.75, 71), (1.5, 74), (2.0, 79)]): bowed('fiddle', GB + st, 0.5 if st < 2 else 1.0, n, 110, 2)
stutter('fiddle', GB + 3.0, 79, 8, 0.125)
freeze('fiddle', GB + 4.0, 2.0, 72, 0.0, 100); freeze('fiddle', GB + 6.0, 2.0, 76, 7.0, 96)
for i, n in enumerate([79, 91, 79, 67, 79, 91, 86, 74]): play('fiddle', VLN, GB + 8 + 0.25 * i, 0.2, n, 100, 2, switch=(i == 0 or n == 79 and i == 2)); cc('fiddle', GB + 8 + 0.25 * i, 2, 108)
cc('fiddle', GB + 10.0, 2, 0)
stutter('fiddle', GB + 10.0, 74, 4, 0.25); stutter('fiddle', GB + 11.0, 74, 8, 0.125)
bowed('fiddle', GB + 12.0, 1.5, 71, 112, 2); tape_stop('fiddle', GB + 13.5, 2.5, 74)
chorus_fiddle(28)
HARM = {79: 76, 76: 72, 74: 71, 72: 69, 71: 67, 69: 66, 67: 64, 66: 62, 83: 79, 81: 78, 78: 74}
for st, ln, n in CMEL: bowed('fiddle2', b(28) + st, ln, HARM.get(n, n - 3), 92, 1)
for st, ln, n in [(0, 2, 74), (2, 2, 78), (4, 4, 79)]: bowed('fiddle', b(36) + st, ln, n, 104, 2, slide=st == 0)
# ---- pedal steel: real electric guitar, volume-pedal swells, bar slides between chords ------------------------------------
STV = dict(G=(74, 71), C=(76, 72), D=(78, 74), D7=(78, 72))
def steel(bars, vel=96):
    for v in (0, 1):
        part = 'steel%d' % v
        for k, bar in enumerate(bars):
            ch = chord(bar); n = STV[ch][v]; t = b(bar)
            last = k + 1 == len(bars)
            slide_in = k > 0 and k % 2 == 1                  # every other chord: slide the bar instead of picking again
            ln = 4.12 if (not last and (k + 1) % 2 == 1) else 3.9
            if v == 1 and ch == 'G' and not slide_in:       # the A-to-B pedal bend
                play(part, ELEC, t, 0.7, n - 2, vel, 3); ev(part, t + 0.55, ln - 0.55, n, vel)
            elif slide_in:
                ev(part, t, ln, n, vel)
            else:
                play(part, ELEC, t, ln, n, vel, 3)
steel(list(range(0, 4)), 92); steel(list(range(12, 20)), 90); steel(list(range(28, 39)), 96)
# ---- lead guitar: real electric, chicken pickin' with bends (overlapping notes glide) -------------------------------------
SOLO = [(0, .25, 66), (.25, .25, 69), (.5, .5, 74, 72), (1, .25, 72), (1.25, .25, 69), (1.5, .5, 66), (2, .5, 64), (2.5, .25, 62), (2.75, .25, 64), (3, 1, 66),
        (4, .5, 69, 67), (4.5, .5, 69), (5, .25, 72), (5.25, .25, 74), (5.5, .5, 72), (6, .25, 69), (6.25, .25, 66), (6.5, .5, 64), (7, .5, 62), (7.5, .5, 60),
        (8, 1, 59), (9, .25, 62), (9.25, .25, 64), (9.5, .5, 67), (10, .25, 69), (10.25, .25, 71), (10.5, .5, 74, 72), (11, .5, 71), (11.5, .5, 67),
        (12, .25, 64), (12.25, .25, 62), (12.5, .5, 59), (13, .5, 62), (13.5, .5, 64), (14, 2, 67, 65)]
def lead(bar0, notes, vel=104):
    for x in notes:
        st, ln, n = x[:3]; t = b(bar0) + st
        if len(x) > 3: play('lead', ELEC, t, 0.14, x[3], vel, 4); ev('lead', t + 0.09, ln - 0.12, n, vel)
        else: play('lead', ELEC, t, ln * (0.55 if ln <= 0.25 else 0.9), n, vel + rnd.randint(-8, 4), 4 if vel > 100 else 3)
lead(24, SOLO)
for bar in (15, 31): lead(bar, [(2, .25, 74), (2.25, .25, 71), (2.5, .25, 69), (2.75, .25, 67), (3, .5, 64), (3.5, .5, 67, 65)], 98)
FILLS = {7: [(2, .5, 50), (2.5, .5, 52), (3, .5, 54), (3.5, .5, 55)], 11: [(2, .5, 57), (2.5, .25, 54), (2.75, .25, 52), (3, 1, 50)]}
for bar, notes in FILLS.items():
    for st, ln, n in notes: play('gfill', ACOU, b(bar, st), ln, n, 100, 4)
# ---- piano: real upright, backbeat triads and a slip-note run -----------------------------------------------------------------
TRI = dict(G=(67, 71, 74), C=(67, 72, 76), D=(66, 69, 74), D7=(66, 72, 74))
for bar in list(range(12, 20)) + list(range(28, 38)):
    for st in (1, 3):
        for k, n in enumerate(TRI[chord(bar)]):
            v = 82 + rnd.randint(-6, 6); play('piano%d' % k, PNO, b(bar, st) + 0.008 * k, 0.45, n + 12, v, 2)
for bar in (11, 27):
    for i, n in enumerate([86, 84, 83, 81, 79, 76, 74, 71]): play('piano%d' % (i % 3), PNO, b(bar, 2) + i * 0.25, 0.3, n, 92, 2)
for k, n in enumerate((67, 71, 74)): play('piano%d' % k, PNO, b(38), 3.5, n + 12, 96, 3)
# ---- write the scores ---------------------------------------------------------------------------------------------------------
def patch_of(name):
    for key in ('fiddle', 'steel', 'piano', 'bass', 'lead'):
        if name.startswith(key): return P[key]
    return P['g']
for name, notes in parts.items():
    patch = dict(patch_of(name))
    with open(os.path.join(SC, name + '.score'), 'w') as f:
        f.write('bpm %d\n' % BPM)
        f.write('param gain -6\n')
        f.write('sample "%s"\n' % sorted(sws[name])[0][1])
        for k, v in patch.items(): f.write('param %s %s\n' % (k, v))
        for (beat, fn) in sorted(sws.get(name, [])): f.write('samplesw %.4f "%s"\n' % (beat, fn))
        for (beat, pid, val) in sorted(sets.get(name, []), key=lambda t: t[0]): f.write('set %.4f %s %s\n' % (beat, pid, val))
        for (beat, num, val) in sorted(ccs.get(name, [])): f.write('cc %.4f %d %d\n' % (beat, num, val))
        for (st, ln, n, v) in sorted(notes): f.write('note %.4f %.4f %d %d\n' % (st, ln, n, v))
        f.write('length %d\n' % ((END + 2) * 4))
json.dump({'bpm': BPM, 'sections': dict(START=0, VERSE=4, CHORUS=12, BREAK=20, SOLO=24, CHORUS2=28, OUTRO=36, END=END, TAIL=END + 2), 'gap': [0, 0],
           'parts': sorted(parts)}, open(os.path.join(D, 'song.json'), 'w'), indent=1)
print('parts:', ', '.join('%s(%d)' % (k, len(v)) for k, v in sorted(parts.items())))
print('banks: acoustic %d, electric %d, violin %d, bass %d, piano %d' % (len(ACOU), len(ELEC), len(VLN), len(BASS), len(PNO)))
