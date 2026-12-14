# The user's MIDI track, every note as written. ONE lead all the way through: Skweepy Cheep's Skweep Lead, played like a wind
# controller (breath on CC2 shaping each phrase, mod-wheel vibrato that blooms on long notes) and modulated section by section
# (filter, resonance, LFO, flanger, delay). Everything else from the user's plug-ins: Kiwibird and Skweepy keys, pads, stabs and
# guitar-like plucks; Bittern and Kiwibird basses (the eight the user picked); sampled drums; every glitch and stop by Woodpecker.
import sys, json, os, random
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from midiparse import parse
BPM = 135
K = lambda n: ('kiwi', n); C = lambda i: ('cheep', i); B = lambda n: ('bass', n)
OC = json.load(open('octaves.json'))
def octv(inst):
    tag = '%s_%s' % (inst[0], str(inst[1]).replace(' ', '_'))
    if tag not in OC: raise SystemExit('no octave measurement for %s' % tag)
    return OC[tag]
div, tempos, tracks = parse('/root/.claude/uploads/b075f5d3-1189-50cd-89c9-da236638e3e7/beab062f-score.mid')
T = {name: [e for e in ev if e[0] == 'n'] for name, ev in tracks if name}
END = max(e[1] + e[2] for v in T.values() for e in v)
# windows of bars (1-based, inclusive) that follow the song's sections, each about 8 bars (14 s at 135 BPM)
WIN = [(1, 9), (10, 17), (18, 26), (27, 33), (34, 41), (42, 50), (51, 62), (63, 71), (72, 79), (80, 88), (89, 96), (97, 104), (105, 113), (114, 119)]
GTR = [K('Pizz Pop'), K('Harp Glint'), K('Kalimba Sky'), C(109), K('Digi Mallet'), K('Moon Bell'), K('Gamelan'), K('Pizz Pop'), K('Harp Glint'), K('Kalimba Sky'), K('Digi Mallet'), C(109), K('Moon Bell'), K('Pizz Pop')]
# the chords the user liked (the section before the solo, bars 51-62), now for the whole song: clavinet keys, the Starfield pad, Wub Stab hits
KEYS = [C(109)] * 14
PAD = [K('Digital Keys')] * 14        # Starfield (65 % reverb, 3 s release, a random pan every sixteenth) is gone; the dry Digital Keys from Two Five One holds the harmony
STAB = [K('Wub Stab')] * 14
ORGAN = []                             # the two reverb-heavy pads (Hollow Pad, Vox Cloud) are gone: they muddied the mix
BASS = [B('Deep Ground')] * 14          # one simple sine bass all the way: Bittern's Deep Ground with its sub-octave and its pitch jump switched off
# Bittern's own wobble / growl / screech in some windows: (wob_rate, wob_filter, wob_grit, screech on the last bar)
BFX = {}
NW = len(WIN)
def win_of(beat): b = int(beat // 4) + 1; return next(i for i, (a, z) in enumerate(WIN) if a <= b <= z) if b <= WIN[-1][1] else NW - 1
EV = {}
def add(role, inst, t, ln, note, vel, wi):
    note = int(note) - 12 * octv(inst); t0 = (WIN[wi][0] - 1) * 4.0
    EV.setdefault((role,) + inst + (wi,), []).append((round(t - t0, 4), round(max(ln, .05), 4), note, int(max(1, min(127, vel)))))
LEADN = sorted((round(e[1], 4), round(max(e[2], .05), 4), int(e[3]), int(e[4])) for e in T['EWI'])
# the guitar solo (bars 63-79) is played by the same Skweep Lead as the melody, in the same breath-shaped way; of two notes struck together the top one sings
SOLO = {}
for e in T['Guitar']:
    wi = win_of(e[1]); solo = 63 <= int(e[1] // 4) + 1 <= 79
    if solo:
        k = round(e[1], 2)
        if k not in SOLO or e[3] > SOLO[k][2]: SOLO[k] = (round(e[1], 4), round(max(e[2], .05), 4), int(e[3]), 100)
    else: add('gtr', GTR[wi], e[1], e[2], e[3], e[4], wi)
s0, s1 = min(SOLO), max(v[0] + v[1] for v in SOLO.values())
dropped = [n for n in LEADN if s0 - .01 <= n[0] < s1]
LEADN = sorted([n for n in LEADN if not (s0 - .01 <= n[0] < s1)] + list(SOLO.values()))
print('solo on the lead: %d notes, beats %.1f-%.1f; melody notes it replaces there: %d' % (len(SOLO), s0, s1, len(dropped)))
for e in T['Electric Piano']:
    wi = win_of(e[1]); add('keys', KEYS[wi], e[1], e[2], e[3], e[4], wi)
for e in T['Brass']:
    wi = win_of(e[1]); add('stab', STAB[wi], e[1], e[2], e[3] + 12 if e[3] < 60 else e[3], e[4], wi)
# pads hold the electric piano's harmony: in each half bar, the (up to four) notes the piano holds longest, all within 60..84 (above the keys and bass, out of the mud)
for h in range(int(END // 2) + 1):
    a, z = h * 2.0, h * 2.0 + 2.0; dur = {}
    for e in T['Electric Piano']:
        o = min(e[1] + e[2], z) - max(e[1], a)
        if o > 0:
            n = e[3]
            while n < 60: n += 12
            while n > 84: n -= 12
            dur[n] = dur.get(n, 0) + o
    keep = sorted([n for n in dur if dur[n] >= 0.5], key=lambda n: -dur[n])[:4]
    wi = win_of(a)
    for n in keep:
        add('pad', PAD[wi], a, 1.98, n, 72, wi)
        for inst in ORGAN: add('organ', inst, a, 1.98, n, 72, wi)        # the organ-like pads from Two Five One (3:45 in the extended super mix) hold the same harmony
# the bass as written, with notes under C2 (65 Hz) played an octave up so the whole line sits in 65-150 Hz
moved = 0
for e in T['Bass']:
    wi = win_of(e[1]); n = e[3]
    if n < 36: n += 12; moved += 1
    add('bass', BASS[wi], e[1], e[2], n, e[4], wi)
# drums, from the drum track: General MIDI numbers to the sampled kit; toms on Skweepy Cheep's Tom Drum at their written pitch
D = {}; KICKS = []
GM = {36: [('kick_bd_tek', 1.0), ('kick_bd_haus', .45)], 38: [('sn_drum_snare_hard', 1.0), ('sn_elec_snare', .5)], 42: [('hat', 1.0)], 44: [('phat', 1.0)],
      51: [('ride', 1.0)], 49: [('crash', 1.0)]}
for e in T['Drums']:
    g = e[4] / 127.0
    for k, gg in GM.get(e[3], []): D.setdefault(k, []).append((round(e[1], 4), round(g * gg, 3)))
    if e[3] == 36: KICKS.append(round(e[1], 4))
    if e[3] in (41, 45): D.setdefault('tom%d' % e[3], []).append((round(e[1], 4), round(g, 3)))      # toms are samples too: the Boom drum sample played faster (below, in the mix)
# Woodpecker: stutters and rolls on the last beat or two of most windows, and two silences before the big entrances
GL = []; STOPS = []
PRE = ['Classic 16ths', 'Roll Up', 'Dotted Skip', 'Pitch Ladder Down', 'Tape Stop Bar', 'Triplet Roll', 'Glitch Hop', 'Backspin', 'Snare Roll', 'Stutter and Stop',
       'Jet Stutter', 'Riser Roll', 'Half Bar Echo']
LEN = {'Classic 16ths': 2, 'Roll Up': 4, 'Dotted Skip': 4, 'Pitch Ladder Down': 4, 'Tape Stop Bar': 4, 'Triplet Roll': 2, 'Glitch Hop': 1, 'Backspin': 2,
       'Snare Roll': 4, 'Stutter and Stop': 4, 'Jet Stutter': 4, 'Riser Roll': 8, 'Half Bar Echo': 4}
SHORT = {4: 2.0, 8: 4.0}                     # how much of the preset's cycle to hold before a window ends
for i, (a, z) in enumerate(WIN[:-1]):
    pr = PRE[i]; ln = min(LEN[pr], SHORT.get(LEN[pr], LEN[pr])) if pr not in ('Riser Roll', 'Roll Up', 'Tape Stop Bar', 'Stutter and Stop') else LEN[pr]
    at = z * 4.0 - ln
    if WIN[i + 1][0] in (34, 80): STOPS.append((z * 4.0 - .5, z * 4.0))
    GL.append(dict(at=at, len=ln, preset=pr, bus='master'))
dead = STOPS
for k in D: D[k] = sorted(h for h in D[k] if not any(a <= h[0] < b for a, b in dead))
KICKS = sorted(k for k in KICKS if not any(a <= k < b for a, b in dead))
os.makedirs('scores', exist_ok=True); os.makedirs('stems', exist_ok=True)
stems = {}
for k, notes in sorted(EV.items(), key=lambda kv: (kv[0][3], kv[0][0])):
    role, tool, pre, wi = k; fn = 'w%02d_%s_%s_%s' % (wi, role, tool, str(pre).lower().replace(' ', ''))
    span = (WIN[wi][1] - WIN[wi][0] + 1) * 4
    lines = ['bpm %d' % BPM, ('factory %d' % pre) if tool == 'cheep' else ('preset %s' % pre)] + (['param poly 1'] if tool == 'cheep' else [])
    if role == 'bass': lines += ['param an_sub 0', 'param ev_pi_amt 0']
    if tool == 'kiwi': lines += ['param reverb 0.015', 'param delay_on 0']     # v14: half the reverb on the keys          # the backing is dry
    if tool == 'bass' and wi in BFX and role == 'bass':
        r_, f_, g_, scr = BFX[wi]; lines += ['param wob_rate %d' % r_, 'param wob_filter %g' % f_, 'param wob_morph 0.3', 'param wob_grit %g' % g_]
        if scr:
            e_ = 'wt' if pre == 'Bear Growl' else 'an'; b0 = span - 4.0
            lines += ['set %.2f oct_shift 2' % b0, 'set %.2f %s_ron 1' % (b0, e_), 'set %.2f %s_rmix 0.5' % (b0, e_), 'set %.2f %s_res 0.85' % (b0, e_)]
    lines += ['note %.4f %.4f %d %d' % n for n in sorted(notes)] + ['length %d' % (max(span, max(n[0] + n[1] for n in notes)) + 12)]
    open('scores/%s.score' % fn, 'w').write('\n'.join(lines) + '\n')
    stems[fn] = dict(role=role, tool=tool, preset=pre, scene=wi, start=(WIN[wi][0] - 1) * 4.0, notes=len(notes))
# ---- the lead: one Skweep Lead, breath-shaped phrases, vibrato on long notes, a different colour per window ----
LOOK = [dict(), dict(cutoff=600, delayMix=.18), dict(lfoOn=1, lfoSync=5, lfoToCutoff=.25), dict(cutoff=500, flangerOn=1, flangerMix=.35, flangerRate=.3),
        dict(cutoff=900, resonance=.5, flangerOn=0, lfoOn=0), dict(lfoOn=1, lfoSync=4, lfoToCutoff=.35, resonance=.8, cutoff=500),
        dict(lfoOn=0, cutoff=1200, resonance=.6, delayMix=.2),
        dict(cutoff=700, resonance=.55, drive=.3, delayMix=.2, lfoOn=0, flangerOn=0),                       # the solo, first half: the open singing colour of bars 34-41, its filter opening bar by bar (below)
        dict(cutoff=900, resonance=.62, drive=.4, lfoOn=1, lfoSync=7, lfoShape=0, lfoRate=1, lfoToCutoff=.3, flangerOn=1, flangerMix=.3, flangerRate=.25),   # second half: filter LFO and flanger
        dict(lfoOn=1, lfoSync=7, lfoRate=1, lfoToCutoff=.2, drive=.5, cutoff=700, resonance=.75, delayMix=.25, flangerOn=0),
        dict(lfoOn=0, flangerOn=1, flangerMix=.4, cutoff=750, drive=.35), dict(flangerOn=0, lfoOn=1, lfoSync=6, lfoToCutoff=.3, cutoff=600),
        dict(lfoOn=0, cutoff=1000, resonance=.65, drive=.45, delayMix=.18), dict(cutoff=420, resonance=.72, drive=.3, delayMix=.2)]
L = ['bpm %d' % BPM, 'factory 4', 'param dynamics 1', 'param breathSource 1', 'param breathSmooth 10', 'param vibRate 5.2', 'param vibDepth 30', 'param poly 0', 'param reverb 0.04', 'param delayMix 0.16']
# the lead is set in the first half exactly as in the last half: window i takes everything window i + 7 has (its full state, not just what changed there)
cum = []; state = {}
for lk in LOOK: state = dict(state, **lk); cum.append(dict(state))
LOOK = [cum[i + 7] for i in range(7)] + [cum[i] for i in range(7, 14)]
for i in range(7): LOOK[i] = dict(LOOK[11])   # half the wobble (the filter LFO's depth) from 10 s on
#                  # from 10 to 35 seconds the Skweep Lead plays, set exactly as it is at 2:58-3:00 (bars 97-104)
LOOK[7] = dict(LOOK[8])                                        # the whole solo is set as it is at 2:12 (bars 72-79): filter LFO, flanger, more drive
print('lead at the start:', LOOK[0]); print('lead in the solo :', LOOK[7])
for wi, lk in enumerate(LOOK):
    for k, v in lk.items(): L.append('set %.3f %s %g' % ((WIN[wi][0] - 1) * 4.0 - .02 if wi else 0, k, v))
for k in range(0, 18):                                         # solo, first nine bars: the filter held where it is at 2:12 (about 1380 Hz), moving only a little
    L.append('set %.3f cutoff %g' % ((WIN[7][0] - 1) * 4.0 + k * 2.0, 1300 + 100 * __import__('math').sin(3.14159 * k / 18.0)))
for w0 in (7,):                                                # then it swells through the next eight bars
    for k in range(1, 16):
        L.append('set %.3f cutoff %g' % ((WIN[w0 + 1][0] - 1) * 4.0 + k * 2.0, 900 + 500 * __import__('math').sin(3.14159 * k / 16.0)))
ph = [[LEADN[0]]]
for n in LEADN[1:]:
    p = ph[-1][-1]
    if n[0] - (p[0] + p[1]) > .45: ph.append([n])
    else: ph[-1].append(n)
cc = []
for p in ph:
    t0, t1 = p[0][0], p[-1][0] + p[-1][1]; d = max(t1 - t0, .25)
    for k in range(int(d / .125) + 1):                         # the breath of a phrase: a quick push, a rise to the middle, easing off at the end
        t = t0 + k * .125; u = (t - t0) / d
        b = 62 + 50 * min(1, u * 6) * (1 - .35 * u) + 12 * __import__('math').sin(3.14159 * u)
        cc.append((t, 2, int(max(30, min(127, b)))))
    cc.append((t1 + .02, 2, 0))
    for n in p:                                                # accents: each note a little push of breath at its start
        cc.append((n[0] + .01, 2, int(min(127, 96 + (n[3] - 90) * .3 + 14))))
        if n[1] >= 1.0:                                        # long notes: vibrato blooms in after a third of a beat
            for k in range(9):
                t = n[0] + .33 + k * min(.15, (n[1] - .4) / 9); cc.append((t, 1, int(70 * k / 8)))
            cc.append((n[0] + n[1], 1, 0))
cc.sort()
# the lead changes instrument: Skweepy's Moog Lead from the start to the phrase gap nearest 2:27, the Skweep Lead (exactly as it was) from there to the end
import math
want = 147.0 * BPM / 60.0
SPLIT = min((p[0][0] for p in ph[1:]), key=lambda t: abs(t - want)) - .2
HEAD = min((p[0][0] for p in ph[1:]), key=lambda t: abs(t - 10.0 * BPM / 60.0)) - .2          # the first 10 seconds stay on the Moog Lead (to the nearest phrase gap)
MID = min((p[0][0] for p in ph[1:]), key=lambda t: abs(t - 35.0 * BPM / 60.0)) - .2           # 35 seconds in (the nearest phrase gap)
gaps = [p[0][0] for p in ph[1:]]
X0 = min(gaps, key=lambda t: abs(t - 95.0 * BPM / 60.0)) - .2; X1 = min(gaps, key=lambda t: abs(t - 130.0 * BPM / 60.0)) - .2
XM = min((t for t in gaps if X0 + 8 < t < X1 - 8), key=lambda t: abs(t - (X0 + X1) / 2.0)) - .2
A_N = [n for n in LEADN if n[0] < HEAD or MID <= n[0] < X0 or X1 <= n[0] < SPLIT]; B_N = [n for n in LEADN if HEAD <= n[0] < MID or X0 <= n[0] < X1 or n[0] >= SPLIT]
wa, wb, wx = win_of(170.0 * BPM / 60.0 + 2), win_of(195.0 * BPM / 60.0 + 2), win_of(X1)
keep = []
for ln in L:
    t = ln.split()
    if t[0] == 'set' and X0 - .5 <= float(t[1]) < X1: continue
    keep.append(ln)
L = keep + ['set %.3f %s %g' % (X0 - .1, k, v) for k, v in LOOK[wa].items()] + ['set %.3f %s %g' % (XM, k, v) for k, v in LOOK[wb].items()] + ['set %.3f %s %g' % (X1, k, v) for k, v in LOOK[wx].items()]
f = lambda t: '%d:%04.1f' % (int(t * 60 / BPM) // 60, t * 60 / BPM % 60)
print('1:35-2:10: Skweep Lead from %s to %s set as bars %d-%d (2:50), from %s to %s as bars %d-%d (3:15); %d notes' % (f(X0), f(XM), WIN[wa][0], WIN[wa][1], f(XM), f(X1), WIN[wb][0], WIN[wb][1], len([n for n in LEADN if X0 <= n[0] < X1])))
print('  setting A:', LOOK[wa]); print('  setting B:', LOOK[wb])
print('Moog Lead to %.1f s, Skweep Lead (set as at 2:58) to %.1f s (beat %.1f, bar %d), Moog Lead again to the split' % (HEAD * 60 / BPM, MID * 60 / BPM, MID, int(MID // 4) + 1))
print('lead split at beat %.2f (%d:%05.2f, bar %d): %d notes on the Moog Lead, %d on the Skweep Lead' % (SPLIT, int(SPLIT * 60 / BPM) // 60, SPLIT * 60 / BPM % 60, int(SPLIT // 4) + 1, len(A_N), len(B_N)))
# v13: the 30 seconds before 2:23 (from the phrase gap nearest 1:53 to the split) are the Skweep Lead set as it is in the 30 seconds after 2:23:
# first as bars 80-88 (2:20-2:36: sixteenth-note filter LFO), then, about 13 seconds in, as bars 89-96 (2:36-2:53: flanger)
T9 = (WIN[9][0] - 1) * 4.0 - .02
Y0 = min(gaps, key=lambda t: abs(t - 113.0 * BPM / 60.0)) - .2
YM = min((t for t in gaps if Y0 + 8 < t < T9 - 8), key=lambda t: abs(t - 126.5 * BPM / 60.0)) - .2
A_N = [n for n in LEADN if n[0] < HEAD or MID <= n[0] < X0]; B_N = [n for n in LEADN if HEAD <= n[0] < MID or X0 <= n[0]]
A_N = [n for n in A_N if n[0] < Y0] + [n for n in LEADN if X1 <= n[0] < Y0]; B_N = [n for n in LEADN if not (n[0] < HEAD or MID <= n[0] < X0 or X1 <= n[0] < Y0)]
L = [ln for ln in L if not (ln.split()[0] == 'set' and Y0 - .05 <= float(ln.split()[1]) < T9)]
L += ['set %.3f %s %g' % (Y0 - .05, k, v) for k, v in LOOK[9].items()] + ['set %.3f %s %g' % (YM, k, v) for k, v in LOOK[10].items()]
print('v13: Skweep Lead from %s (set as 2:20-2:36), from %s (set as 2:36-2:53), Moog Lead now ends at %s; %d Moog notes, %d Skweep notes' % (f(Y0), f(YM), f(Y0), len(A_N), len(B_N)))
L += ['cc %.4f %d %d' % c for c in cc] + ['note %.4f %.4f %d %d' % n for n in B_N] + ['length %d' % (int(END) + 16)]
WOB = 0.25
def calm(lines):
    out = []
    for ln in lines:
        t = ln.split()
        if t[0] in ('set', 'param') and t[-2] in ('lfoToCutoff', 'lfoToPw', 'lfoToAmp', 'lfoToPitch'): t[-1] = '%g' % (float(t[-1]) * WOB); ln = ' '.join(t)
        if t[0] in ('set', 'param') and t[-2] == 'drive': t[-1] = '0'; ln = ' '.join(t)          # v15: no distortion on the lead
        if t[0] == 'factory': out.append(ln); ln = 'param drive 0'
        out.append(ln)
    return out
# v15: the only distortion left on the lead: three bursts of three seconds in the last minute (each starts on the lead note nearest the time)
BURST = []; burst_at = []
for want_s in (153.0, 176.0, 199.0):
    b0 = min((n[0] for n in LEADN), key=lambda t: abs(t - want_s * BPM / 60.0)); b1 = b0 + 3.0 * BPM / 60.0
    BURST += ['set %.3f drive 0.55' % (b0 - .02), 'set %.3f drive 0' % b1]; burst_at.append((b0 * 60 / BPM, b1 * 60 / BPM))
print('lead distortion bursts at', ', '.join('%d:%04.1f-%d:%04.1f' % (a // 60, a % 60, z // 60, z % 60) for a, z in burst_at))
open('scores/w00_lead_cheep_4.score', 'w').write('\n'.join(calm(L) + BURST) + '\n')
stems['w00_lead_cheep_4'] = dict(role='lead', tool='cheep', preset=4, scene=0, start=0.0, notes=len(B_N))
NEW = C(81); up = -12 * octv(NEW)
BASE = dict(cutoff=900, resonance=.35, drive=.45, delayMix=0, lfoOn=0, lfoSync=0, lfoShape=0, lfoRate=5.5, lfoToCutoff=0, lfoToPitch=0, lfoToAmp=0, lfoToPw=0, lfoDelay=0,
            flangerOn=0, flangerMix=0, flangerRate=.25, pulseWidth=.5)
# a different kind of movement in every section of the first half (each line is the whole state of the lead for that window)
ALOOK = [dict(cutoff=800, drive=.4),                                                                    # bars 1-9: plain and warm, the filter opening slowly (below)
         dict(cutoff=850, resonance=.45, lfoOn=1, lfoSync=5, lfoShape=0, lfoToCutoff=.22),                           # 10-17: a gentle wah in eighth notes
         dict(cutoff=1000, lfoOn=1, lfoSync=0, lfoShape=1, lfoRate=.4, lfoToPw=.5),                    # 18-26: slow pulse-width movement, more echo
         dict(cutoff=850, resonance=.4, flangerOn=1, flangerMix=.35, flangerRate=.2),                                # 27-33: flanger
         dict(cutoff=1200, drive=.5, lfoOn=1, lfoSync=6, lfoShape=1, lfoToAmp=.35),                                  # 34-41: tremolo in eighth-note triplets, brighter
         dict(cutoff=700, resonance=.7),                                                                # 42-50: a resonant filter sweeping by hand over two bars (below)
         dict(cutoff=900, resonance=.55, lfoOn=1, lfoSync=2, lfoShape=2, lfoToCutoff=.35, flangerOn=1, flangerMix=.2),   # 51-62: a falling sweep every bar, light flanger
         dict(cutoff=1300, resonance=.62, drive=.4, lfoOn=1, lfoSync=7, lfoShape=0, lfoToCutoff=.3, flangerOn=1, flangerMix=.3),   # the solo, as it was set at 2:12: sixteenth-note filter LFO and flanger
         dict(cutoff=900, resonance=.62, drive=.4, lfoOn=1, lfoSync=7, lfoShape=0, lfoToCutoff=.3, flangerOn=1, flangerMix=.3),
         dict(cutoff=700, resonance=.6, drive=.5, lfoOn=1, lfoSync=7, lfoShape=0, lfoToCutoff=.2)]      # 80 to the split
LA = ['bpm %d' % BPM, 'factory %d' % NEW[1], 'param dynamics 1', 'param breathSource 1', 'param breathSmooth 10', 'param vibRate 5.2', 'param vibDepth 30', 'param poly 0', 'param reverb 0', 'param delayOn 0']       # dry: no echo, no reverb behind the lead
LA += ['param %s %g' % kv for kv in dict(BASE, **ALOOK[0]).items()]
for wi, lk in enumerate(ALOOK):
    if wi: LA += ['set %.3f %s %g' % ((WIN[wi][0] - 1) * 4.0 - .02, k, v) for k, v in dict(BASE, **lk).items()]
w = lambda i: (WIN[i][0] - 1) * 4.0
for k in range(1, 18): LA.append('set %.3f cutoff %g' % (w(0) + k * 2.0, 800 + 350 * k / 17.0))
for k in range(1, 18): LA.append('set %.3f cutoff %g' % (w(5) + k * 2.0, 950 + 550 * math.sin(2 * math.pi * k / 4.0 - 1.57)))
for k in range(1, 16): LA.append('set %.3f cutoff %g' % (w(8) + k * 2.0, 900 + 500 * math.sin(3.14159 * k / 16.0)))
LA += ['cc %.4f %d %d' % c for c in cc if c[0] < Y0] + ['cc %.4f 2 0' % Y0, 'cc %.4f 1 0' % Y0]
LA += ['note %.4f %.4f %d %d' % (n[0], n[1], n[2] + up, n[3]) for n in A_N] + ['length %d' % (int(Y0) + 12)]
open('scores/w00_lead_cheep_%d.score' % NEW[1], 'w').write('\n'.join(calm(LA)) + '\n')
stems['w00_lead_cheep_%d' % NEW[1]] = dict(role='lead', tool='cheep', preset=NEW[1], scene=0, start=0.0, notes=len(A_N))
# granular: none in the first 17 bars, then Woodpecker's Granular Smear swells slowly in and out of the backing instruments (start, peak, end in bars; nothing after the split)
GRAIN = [(19, 22, 25, .225), (35, 38, 41, .25), (52, 56, 60, .25), (72, 75, 78, .2)]     # v14: half as deep
print('lead: %d notes in %d phrases, %d breath / vibrato points' % (len(LEADN), len(ph), len(cc)))
GL = [g for g in GL if g['at'] >= END / 2.0 or g['preset'] == 'Tape Stop Bar']
for g in GL:
    if g['preset'] == 'Stutter and Stop': g['at'] += g['len'] * .75; g['len'] *= .25     # v15: a quarter of the stutter at 2:35, ending where it did     # v14: no stutters in the first half (the tape stop and the silences stay)
json.dump(dict(bpm=BPM, end=END, wins=WIN, grain=GRAIN, split=SPLIT, kicks=KICKS, drums=D, stems=stems, glitch=GL, stops=STOPS, tapes=[]), open('meta.json', 'w'))
print('%d stem files, %d notes, %.0f beats (%d:%02d at %d BPM); bass notes moved up an octave: %d of %d; %d Woodpecker moves, %d silences' % (
    len(stems), sum(len(v) for v in EV.values()), END, int(END * 60 / BPM) // 60, int(END * 60 / BPM) % 60, BPM, moved, len(T['Bass']), len(GL), len(STOPS)))
tools = {}
for s in stems.values(): tools.setdefault(s['tool'], set()).add(str(s['preset']))
print('  '.join('%s %d sounds' % (t, len(v)) for t, v in sorted(tools.items())))
print('drum hits:', {k: len(v) for k, v in D.items()})
