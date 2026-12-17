# Simple arranger shared by the three redone tracks. Each track's gen.py sets NAME (its material file), TYPE (what each section does), PAL (the sounds)
# and SEED, then runs this. Same songs as before (chords and melody from the old versions); far fewer parts, every part moving, sounds that come back.
#   Lead rotation, one preset per 4-bar phrase: similar, similar, DIFFERENT, similar, similar, DIFFERENT ... the similar ones are a family of four
#   Magpipes presets that keep coming back; every third phrase is a completely different sound from another plug-in.
import json, random, math, os, re, itertools
R = random.Random(SEED)
SP = '/tmp/claude-0/-home-user-Qr2/b075f5d3-1189-50cd-89c9-da236638e3e7/scratchpad'
SRC = '/home/user/Qr2/SkweepyCheep/Source'
MAT = json.load(open('%s/simple/%s_material.json' % (SP, NAME)))
BPM = PAL.get('bpm', MAT['bpm']); SWING = MAT.get('swing', .25); SECS = MAT['sections']; NS = len(SECS)
START = [float(s[0]) for s in SECS]; BARS = [int(round(s[1])) for s in SECS]; END = float(MAT['end'])
CHORDS = MAT['chords']; MEL = MAT['melody']
assert len(TYPE) == NS, (len(TYPE), NS)
def sw(t):
    if SWING <= .25 + 1e-9 or not PAL.get('swing'): return t
    h = math.floor(t * 2) / 2; p = t - h
    return h + (p * SWING / .25 if p < .25 else SWING + (p - .25) * (.5 - SWING) / .25)
def chord_at(t):
    c = CHORDS[0]
    for x in CHORDS:
        if x[0] <= t + 1e-6: c = x
        else: break
    return c                                                   # (start, length, root, chord tones, scale, kind)
def sec_of(t): return max(i for i in range(NS) if START[i] <= t + 1e-6)
def sec_end(si): return START[si] + BARS[si] * 4.0

_OC = json.load(open(SP + '/sevens/octaves.json')); _OC.update(json.load(open(SP + '/simple/aud_oct.json')))
CUSTOM = PAL.get('custom', {})
def base(pre): return (CUSTOM[pre][0] or '') if pre in CUSTOM else pre
def tag(inst): return 'cheep_%d' % inst[1] if inst[0] == 'cheep' else '%s_%s' % (inst[0], str(inst[1]).replace(' ', '_'))
def octv(inst):
    if tag(inst) not in _OC: raise SystemExit('no octave measurement for %s' % tag(inst))
    return _OC[tag(inst)]
K = lambda n: ('kiwi', n); C = lambda i: ('cheep', i); B = lambda n: ('bass', n); M = lambda n: ('mag', n); H = lambda n: ('hyb', n); N = lambda n: ('nj', n)

EV, D, EXTRA = {}, {}, {}; ORGANED = set()
def add(role, inst, t, ln, note, vel, si=None):
    si = sec_of(t) if si is None else si
    if t < PAL.get('organ_until', -1) and role in PAL.get('organ', {}): inst = PAL['organ'][role]; ORGANED.add((role, inst, si))
    EV.setdefault((role,) + inst + (si,), []).append((round(t - START[si], 4), round(max(ln, .05), 4), int(note) - 12 * octv(inst), int(max(1, min(127, vel)))))
def d(k, t, g=1.0): D.setdefault(k, []).append((round(t, 4), round(g, 3)))
def autom(role, inst, si, lines): EXTRA.setdefault((role,) + inst + (si,), []).extend(lines)

# ---- each preset's own settings, so the movement swings around where the preset sits ----------------------------------------------------------
_MAG = {}
for m in re.finditer(r'\{ "([^"]+)", "[^"]+", "([^"]+)" \}', open(SRC + '/star/StarPresetBank.h').read()):
    _MAG[m.group(1)] = dict(kv.split('=') for kv in m.group(2).split(';') if '=' in kv)
_KIWI = {}
_ks = open(SRC + '/wt/WtPresets.h').read()
for m in re.finditer(r'PB \("([^"]+)"\)(.*?)\.done\(\)', _ks, re.S):
    body = m.group(2); o = re.search(r'\.osc \(0, "[^"]+", ([0-9.]+)f', body); f = re.search(r'\.filt \(0, "[^"]+", ([0-9.]+)f', body)
    _KIWI[m.group(1)] = dict(pos=float(o.group(1)) if o else .5, cut=float(f.group(1)) if f else None)
def clamp(x, a=0.0, b=1.0): return max(a, min(b, x))

def ramp(role, inst, si, b0, b1, pid, v0, v1):
    """a control moving from v0 to v1 between two beats of the section"""
    if b1 - b0 < .05: return
    if inst[0] == 'cheep':
        n = max(1, int((b1 - b0) * 4)); autom(role, inst, si, ['set %.3f %s %.4f' % (b0 + (b1 - b0) * i / n, pid, v0 + (v1 - v0) * i / n) for i in range(n + 1)])
    else: autom(role, inst, si, ['ramp %.3f %.3f %s %.4f %.4f' % (b0, b1, pid, v0, v1)])
def swell(role, inst, si, b0, b1, pid, lo, hi, back=True):
    """up and (optionally) back down across a span: the basic breathing movement"""
    if back: m = (b0 + b1) / 2; ramp(role, inst, si, b0, m, pid, lo, hi); ramp(role, inst, si, m, b1, pid, hi, lo)
    else: ramp(role, inst, si, b0, b1, pid, lo, hi)
def move(role, inst, si, b0, b1, depth, back=True):
    """the movement for one stretch of one part, by plug-in: wavetable position, filter, macros, blend"""
    tool, pre = inst; dp = clamp(depth, .1, 1.0)
    if tool == 'mag':
        p = dict(_MAG.get(base(pre), {})); p.update({l.split()[1]: l.split()[2] for l in CUSTOM.get(pre, ('', []))[1] if l.startswith('param ')})
        pos = float(p.get('o1_pos', .5)); cut = float(p.get('fil_cutoff', 8000))
        for o in range(3, 9):                                                    # every extra oscillator sweeps its own way
            if 'o%d_pos' % o in p:
                q = float(p['o%d_pos' % o]); sg = 1 if o % 2 else -1; swell(role, inst, si, b0, b1, 'o%d_pos' % o, clamp(q - .25 * dp * sg), clamp(q + .3 * dp * sg), back)
        swell(role, inst, si, b0, b1, 'o1_pos', clamp(pos - .3 * dp), clamp(pos + .35 * dp), back)
        if 'o2_pos' in p:
            p2 = float(p['o2_pos']); swell(role, inst, si, b0, b1, 'o2_pos', clamp(p2 + .3 * dp), clamp(p2 - .3 * dp), back)
        swell(role, inst, si, b0, b1, 'fil_cutoff', max(300, cut * (1 - .55 * dp)), min(16000, cut * (1 + .5 * dp)), back)
        swell(role, inst, si, b0, b1, 'macro1', .1, .2 + .7 * dp, back); swell(role, inst, si, b0, b1, 'macro2', .6 * dp, .05, back)
    elif tool == 'kiwi':
        p = _KIWI.get(pre, dict(pos=.5, cut=None))
        swell(role, inst, si, b0, b1, 'oscA_pos', clamp(p['pos'] - .3 * dp), clamp(p['pos'] + .35 * dp), back)
        if p['cut']: swell(role, inst, si, b0, b1, 'f1_cut', max(300, p['cut'] * (1 - .5 * dp)), min(16000, p['cut'] * (1 + .6 * dp)), back)
        swell(role, inst, si, b0, b1, 'macro1', .1, .2 + .7 * dp, back)
    elif tool == 'bass':
        swell(role, inst, si, b0, b1, 'wt_pos', .45 - .25 * dp, .5 + .3 * dp, back)
    elif tool == 'hyb':
        swell(role, inst, si, b0, b1, 'cyc_mix', .15, .3 + .65 * dp, back); swell(role, inst, si, b0, b1, 'vibrato', .1, .1 + .4 * dp, back)
    elif tool == 'nj':                                                           # Nightjar: the FM index (brightness), feedback, filter op, a little detune
        swell(role, inst, si, b0, b1, 'easy_bright', .75 - .3 * dp, 1.0 + .55 * dp, back); swell(role, inst, si, b0, b1, 'easy_fb', 1.0 + .5 * dp, .8, back)
        swell(role, inst, si, b0, b1, 'easy_filter', -.8 * dp, .6 * dp, back); swell(role, inst, si, b0, b1, 'easy_detune', 0, 1.2 * dp, back)
    elif tool == 'cheep':
        swell(role, inst, si, b0, b1, 'cutoff', 900 + 1500 * (1 - dp), 2500 + 6500 * dp, back)
        autom(role, inst, si, ['cc %.3f 1 %d' % (b, int(20 + 70 * dp * (.5 + .5 * math.sin((b - b0) / max(1, b1 - b0) * math.pi)))) for b in range(int(b0), int(b1), 2)])

# ---- voicings ----------------------------------------------------------------------------------------------------------------------------------
def voice(tones, root, prev, lo, hi):
    pcs = [p for p in tones if p != root % 12] if len(tones) >= 4 else list(tones)
    pcs = pcs[:4]; best = None
    for combo in itertools.product(*[[n for n in range(lo, hi + 1) if n % 12 == pc] for pc in pcs]):
        v = sorted(combo); gaps = [b - a for a, b in zip(v, v[1:])]
        if (gaps and min(gaps) < 1) or v[-1] - v[0] > 15: continue
        cost = sum(abs(a - b) for a, b in zip(v, prev)) if prev and len(prev) == len(v) else 3 * abs(sum(v) / len(v) - (lo + hi) / 2)
        cost += 1.5 * sum(1 for g in gaps if g == 1)
        if best is None or cost < best[0]: best = (cost, v)
    return best[1] if best else sorted(lo + (p - lo) % 12 for p in pcs)
def place(pc, lo): return lo + (pc - lo) % 12

# ---- the energy of each section and its name in the mix ---------------------------------------------------------------------------------------
BASE_E = dict(intro=.12, verse=.35, build=.5, drop=.85, break_=.3, outro=.3)
SEEN = {}
EN, NAMES = [], []
for si, ty in enumerate(TYPE):
    SEEN[ty] = SEEN.get(ty, 0) + 1
    EN.append(min(1.0, BASE_E[ty] + .12 * (SEEN[ty] - 1))); NAMES.append('%s%d' % (ty.rstrip('_'), si + 1))

# ---- the lead: the old melody, one preset per 4-bar phrase -------------------------------------------------------------------------------------
FAM = [n if isinstance(n, tuple) else M(n) for n in PAL['fam']]; OTHER = PAL['other']; ROT = []
def lead_preset(k):
    if k % 3 == 2: return OTHER[(k // 3) % len(OTHER)]
    return FAM[(k - k // 3) % len(FAM)]
LEAD_ON = PAL.get('lead_on', ('verse', 'drop', 'break_'))
k = 0; LEAD_SECS = set()
for si, ty in enumerate(TYPE):
    if ty not in LEAD_ON: continue
    for ph in range(0, BARS[si], 4):
        a, z = START[si] + ph * 4, min(sec_end(si), START[si] + ph * 4 + 16)
        notes = [m for m in MEL if a - 1e-6 <= m[0] < z - 1e-6]
        if ty == 'break_': notes = [m for m in notes if m[1] >= .45]          # in the breaks only the long notes: the tune, sparse
        elif ty == 'verse': notes = [m for m in notes if m[1] >= .45 or abs(m[0] * 2 - round(m[0] * 2)) < 1e-6]   # no 16th fills in the verses
        if len(notes) < 2: continue
        LEAD_SECS.add(si); inst = lead_preset(k)
        if 'lead_swap' in PAL: inst = PAL['lead_swap'](k, a * 60.0 / BPM, inst)
        ROT.append((NAMES[si], ph // 4 + 1, tag(inst))); k += 1
        for t, l, p, _ in notes:
            while p > PAL.get('lead_hi', 84): p -= 12
            while p < PAL.get('lead_lo', 57): p += 12
            add('lead', inst, t, min(l, z - t) * .96, p, (104 if l >= .9 else 94) + R.randint(-4, 4), si)
        move('lead', inst, si, a - START[si], z - START[si], .35 + .6 * EN[si])

# ---- chords, pad, colour ----------------------------------------------------------------------------------------------------------------------
COMP = dict(house=dict(A=[(0, 1.5), (2.5, 1.2)], B=[(0, .35), (.75, .35), (1.5, .4), (2.5, .35), (3.25, .5)]),
            funk=dict(A=[(0, .2), (.75, .15), (1.5, .3), (2.25, .15), (2.75, .2), (3.5, .2)], B=[(0, .5), (1.25, .15), (1.75, .2), (2.5, .5), (3.75, .15)]),
            trap=dict(A=[(0, 3.8)], B=[(0, 1.4), (1.5, 1.0), (2.5, 1.4)]),
            maqsum=dict(A=[(0, 3.8)], B=[(0, .4), (.5, .3), (1.5, .4), (2, .9), (3, .6)]))[PAL['drums']]
prev = {}
def chords_part(role, inst, si, pattern, vel, lo, hi, bars=None):
    for lb in range(BARS[si]) if bars is None else bars:
        t = START[si] + lb * 4
        for bt, ln in pattern:
            c = chord_at(t + bt); v = voice(c[3], c[2], prev.get(role), lo, hi); prev[role] = v
            ln = min(ln, c[0] + c[1] - (t + bt) - .02) if c[0] + c[1] > t + bt + .1 else ln
            for n in v: add(role, inst, sw(t + bt), max(.1, ln), n, vel + R.randint(-5, 4), si)
def pad_part(inst, si, vel=78, bars=None):
    for c in CHORDS:
        if not START[si] <= c[0] < sec_end(si): continue
        if bars is not None and int((c[0] - START[si]) // 4) not in bars: continue
        v = voice(c[3], c[2], prev.get('pad'), 55, 74); prev['pad'] = v
        for n in v: add('pad', inst, c[0], c[1] * .99, n, vel, si)
        add('pad', inst, c[0], c[1] * .99, place(c[2], 43), vel - 8, si)
def colour_part(inst, si, every=False):
    for lb in range(BARS[si]):
        if (lb // 4) % 2 == 0 and not every: continue                                            # every other phrase: it comes and goes
        t = START[si] + lb * 4; c = chord_at(t); up = sorted(place(p, 72) for p in c[3])
        for j, bt in enumerate(PAL.get('colour_beats', (0, .75, 1.5, 2.5, 3.25))):
            add('colour', inst, sw(t + bt), .4, up[j % len(up)] + (12 if j == 3 else 0), 80, si)

# ---- bass --------------------------------------------------------------------------------------------------------------------------------------
BASSPAT = dict(house=[[(0, .4, 0), (.5, .4, 12), (1.5, .4, 0), (2.5, .4, 0), (3, .25, 12), (3.5, .4, 7)],
                      [(.5, .4, 0), (1.5, .4, 0), (1.75, .2, 12), (2.5, .4, 0), (3.5, .4, 0)]],
               funk=[[(0, .45, 0), (.75, .15, 12), (1.5, .3, 7), (2.25, .15, 0), (2.5, .35, 0), (3, .2, 7), (3.25, .15, 12)],
                     [(0, .45, 0), (.75, .15, 12), (1.25, .15, 12), (2.5, .35, 0), (3, .2, 10), (3.5, .3, 7)]],
               trap=[[(0, 2.4, 0), (2.5, 1.4, 0)], [(0, .7, 0), (.75, 1.6, 0), (2.5, .9, 0), (3.5, .45, 12)]],
               maqsum=[[(0, 1.4, 0), (2, .9, 0), (3, .45, 7)], [(0, 1.4, 0), (1.5, .4, 12), (2, .9, 0), (3, .45, 10)]])[PAL['drums']]
def bass_part(inst, si, vel=104):
    for lb in range(BARS[si]):
        t = START[si] + lb * 4
        for a, l, iv in BASSPAT[(lb // 2) % 2]:
            c = chord_at(t + a); r = place(c[2], PAL.get('bass_lo', 29)); n = r + iv
            if iv == 7 and (r + 7) % 12 not in c[3]: n = r + (6 if (r + 6) % 12 in c[3] else 5)
            if iv == 10 and (r + 10) % 12 not in c[3]: n = r + 12
            add('bass', inst, sw(t + a), l, n, vel + (6 if a % 1 == .5 else 0), si)

# ---- drums (sample names are chosen in the mix) -------------------------------------------------------------------------------------------------
def darbuka(t, lb, si, ty, nb, g=1.0):
    dum, tek = PAL['dum'], PAL['tek']; full = ty == 'drop'
    for x in (0, 2): add('perc', dum, t + x, .5, PAL.get('dum_note', 43), int(112 * g), si)
    for x in (.5, 1.5, 3): add('perc', tek, t + x, .2, PAL.get('tek_note', 76), int(100 * g), si)
    if ty in ('verse', 'drop', 'build'):
        for x in ((2.5, 3.5) if not full else (1.25, 2.5, 3.5, 3.75)): add('perc', tek, t + x, .12, PAL.get('tek_note', 76) - 5, int(62 * g), si)   # the soft ka strokes
    if lb % 4 == 3 and ty != 'intro':
        for x in (3.25, 3.5, 3.75): add('perc', tek, t + x, .12, PAL.get('tek_note', 76) - 2, int((70 + 12 * (x - 3)) * g), si)               # a little roll into the next phrase
def drums_bar(t, lb, si, ty, nb):
    if PAL['drums'] == 'maqsum' and not (ty == 'build' and lb >= nb - 1) and not (ty == 'intro' and lb < nb // 2) and not (ty == 'outro' and lb >= nb - 2):
        darbuka(t, lb, si, ty, nb, .7 if ty in ('intro', 'break_', 'outro') else 1.0)
    st = PAL['drums']; last = lb == nb - 1; e = EN[si]
    if ty == 'build' and lb >= nb - 4:                                             # the build: kicks thin out, a roll speeds up, the last beat empty
        step = 1.0 if lb < nb - 2 else (.5 if lb < nb - 1 else .25); x = 0.0
        while x < (3 if last else 4): d('roll', t + x, .3 + .5 * (lb - nb + 4 + x / 4) / 4); x += step
        if not last: d('kick', t, .9); d('kick', t + 2, .8)
        d('hat', t + .5, .4); d('hat', t + 2.5, .4); return
    if ty in ('intro', 'break_'):
        if ty == 'intro' and lb < nb // 2: return
        for x in (.5, 1.5, 2.5, 3.5): d('hat', sw(t + x), .35)
        if st == 'trap' and lb % 2 == 1: d('tick', t + 3.25, .4)
        return
    if ty == 'outro' and lb >= nb // 2:
        for x in (.5, 1.5, 2.5, 3.5): d('hat', t + x, .3)
        return
    full = ty == 'drop'
    if st == 'house':
        for x in range(4): d('kick', t + x, 1.0 if x % 2 == 0 else .93)
        d('clap', t + 1, .9); d('clap', t + 3, .9)
        for x in (.5, 1.5, 2.5, 3.5): d('hat', t + x, .55)
        if full:
            for x in (.25, .75, 1.25, 1.75, 2.25, 2.75, 3.25, 3.75): d('hat', t + x, .22)
            d('ohat', t + 1.5, .4); d('ohat', t + 3.5, .45)
            if lb % 2 == 1: d('tick', t + 2.75, .45)
    elif st == 'funk':
        for x in ([0, .75, 2.5] if lb % 2 == 0 else [0, 1.5, 2.5, 3.75]): d('kick', sw(t + x), 1.0 if x in (0, 2.5) else .7)
        d('snare', t + 1, 1.0); d('snare', t + 3, 1.0)
        for x in ((.25, 1.75, 2.25, 3.25) if lb % 2 == 0 else (.25, 1.25, 2.75, 3.5)): d('ghost', sw(t + x), .45)
        for j in range(8 if not full else 16):
            x = j * (.5 if not full else .25); d('hat', sw(t + x), (1.0 if j % (2 if not full else 4) == 0 else .6) * .8)
        if full and lb % 2 == 1: d('ohat', t + 3.5, .8)
    elif st == 'maqsum':                                                           # trap kick and clap under the darbuka
        for x in ([0, 2] if lb % 2 == 0 else [0, 2, 2.75]): d('kick', t + x, 1.0 if x == 0 else .85)
        d('clap', t + 3, .8 if full else .6)
        if full: d('clap', t + 1, .7); d('snare', t + 3, .8)
        for j in range(8): d('hat', t + j * .5, .45 if j % 2 == 0 else .3)
        if full and lb % 2 == 1:
            for j in range(6): d('hat', t + 3 + j / 6, .25 + .05 * j)
    else:                                                                          # trap: half time
        for x in ([0, 2.5] if lb % 2 == 0 else [0, .75, 2.5]): d('kick', t + x, 1.0 if x == 0 else .85)
        d('snare', t + 2, 1.0); d('clap', t + 2, .5)
        for j in range(8): d('hat', t + j * .5, .55 if j % 2 == 0 else .4)
        if full and lb % 2 == 1:
            for j in range(6): d('hat', t + 3 + j / 6, .3 + .05 * j)               # a triplet roll at the end of every other bar
        if full and lb % 4 == 3: d('tick', t + 3.5, .5)
    if lb % 8 == 0 and full: d('crash', t, .55)

# ---- the arrangement ----------------------------------------------------------------------------------------------------------------------------
P = PAL; WPM = []; STOPW = []; LYRE = []
def wp(beat, ln, pr, bus): WPM.append(dict(at=beat, len=ln, preset=pr, bus=bus))
for si, ty in enumerate(TYPE):
    t0, nb, L, e = START[si], BARS[si], BARS[si] * 4.0, EN[si]
    for lb in range(nb): drums_bar(t0 + lb * 4, lb, si, ty, nb)
    bass = P['bass'][0] if ty in ('verse', 'build', 'outro') else P['bass'][1]
    if P.get('flip') and ty in ('intro', 'verse', 'drop', 'break_'):
        if ty == 'intro':                                                       # the colour sound opens the track instead of the chords
            pad_part(P['pad'], si, 70); colour_part(P['colour'], si, every=True); move('colour', P['colour'], si, 0, L, .9, back=False); move('pad', P['pad'], si, 0, L, .6)
        elif ty == 'verse':                                                     # the stab chords and the colour play the verses
            bass_part(bass, si); chords_part('stab', P['chordsB'], si, COMP['B'], 86, P['lo'], P['hi']); colour_part(P['colour'], si)
            for q in range(0, nb, 4): move('stab', P['chordsB'], si, q * 4, min(L, q * 4 + 16), .4 + .5 * e); move('bass', bass, si, q * 4, min(L, q * 4 + 16), .4 + .3 * e)
            for q in range(4, nb, 8): move('colour', P['colour'], si, q * 4, min(L, q * 4 + 16), .7)
        elif ty == 'drop':                                                      # the keys and a big pad carry the drops
            bass_part(bass, si); chords_part('keys', P['chordsA'], si, COMP['A'], 94, P['lo'], P['hi']); pad_part(P['pad'], si, 72)
            add('fx', P['impact'], t0, 4, 60, 100, si); d('crash', t0, 1.0); d('subhit', t0, 1.0)
            for q in range(0, nb, 4): move('keys', P['chordsA'], si, q * 4, min(L, q * 4 + 16), .5 + .5 * e); move('bass', bass, si, q * 4, min(L, q * 4 + 16), .5 + .4 * e)
            for q in range(0, nb, 8): move('pad', P['pad'], si, q * 4, min(L, q * 4 + 32), .8)
            for q in range(8, nb + 1, 8): wp(t0 + q * 4 - 2, 2, 'Half Bar Echo' if (q // 8) % 2 else 'Triplet Roll', 'music' if (q // 8) % 2 else 'lead')
        else:                                                                   # the break: bass, colour and the lead, no chords at all
            bass_part(P['bass'][0], si, 92); colour_part(P['colour'], si, every=True); move('colour', P['colour'], si, 0, L, 1.0); move('bass', P['bass'][0], si, 0, L, .9)
            LYRE.append(('music', t0, t0 + L, P.get('break_lyre', 'Lush Chorus'), .35)); wp(t0 + L - 4, 3, 'Reverb Freeze', 'music')
    elif ty == 'intro':
        pad_part(P['pad'], si); move('pad', P['pad'], si, 0, L, .5, back=False)
        chords_part('keys', P['chordsA'], si, COMP['A'], 80, P['lo'], P['hi'], bars=range(nb // 2, nb)); move('keys', P['chordsA'], si, L / 2, L, .3, back=False)
    elif ty == 'verse':
        bass_part(bass, si); chords_part('keys', P['chordsA'], si, COMP['A'], 88, P['lo'], P['hi'])
        if si not in LEAD_SECS: colour_part(P['colour'], si); [move('colour', P['colour'], si, q * 4, min(L, q * 4 + 16), .7) for q in range(4, nb, 8)]
        for q in range(0, nb, 8): move('bass', bass, si, q * 4, min(L, q * 4 + 32), .4 + .3 * e); move('keys', P['chordsA'], si, q * 4, min(L, q * 4 + 32), .3 + .5 * e)
    elif ty == 'build':
        bass_part(bass, si, 96); chords_part('keys', P['chordsA'], si, COMP['A'], 86, P['lo'], P['hi'])
        move('keys', P['chordsA'], si, 0, L, 1.0, back=False); move('bass', bass, si, 0, L, .8, back=False)
        add('fx', P['riser'], t0 + max(0, L - 16), min(16, L) - 1, 60, 100, si); ramp('fx', P['riser'], si, max(0, L - 16), L, *(('easy_bright', .3, 2.0) if P['riser'][0] == 'nj' else ('macro1', 0, 1)))
        STOPW.append((t0 + L - 1, t0 + L)); wp(t0 + L - 3, 2, 'Stutter and Stop', 'master')
    elif ty == 'drop':
        bass_part(bass, si); chords_part('stab', P['chordsB'], si, COMP['B'], 92, P['lo'], P['hi'])
        colour_part(P['colour'], si); add('fx', P['impact'], t0, 4, 60, 100, si); d('crash', t0, 1.0); d('subhit', t0, 1.0)
        for q in range(0, nb, 4):                                                   # faster movement in the drops: every phrase opens and closes
            move('stab', P['chordsB'], si, q * 4, min(L, q * 4 + 16), .5 + .5 * e); move('bass', bass, si, q * 4, min(L, q * 4 + 16), .5 + .4 * e)
        for q in range(4, nb, 8): move('colour', P['colour'], si, q * 4, min(L, q * 4 + 16), .8)
        for q in range(8, nb + 1, 8): wp(t0 + q * 4 - 2, 2, 'Half Bar Echo' if (q // 8) % 2 else 'Triplet Roll', 'music' if (q // 8) % 2 else 'lead')
    elif ty == 'break_':
        pad_part(P['pad'], si); chords_part('keys', P['chordsA'], si, COMP['A'], 78, P['lo'], P['hi'])
        move('pad', P['pad'], si, 0, L, .9); move('keys', P['chordsA'], si, 0, L, .6)
        LYRE.append(('music', t0, t0 + L, P.get('break_lyre', 'Lush Chorus'), .35)); wp(t0 + L - 4, 3, 'Reverb Freeze', 'music')
    elif ty == 'outro':
        pad_part(P['pad'], si); chords_part('keys', P['chordsA'], si, COMP['A'], 80, P['lo'], P['hi'], bars=range(0, max(1, nb // 2)))
        bass_part(bass, si, 96) if nb > 4 else None
        move('pad', P['pad'], si, 0, L, .7, back=False); move('keys', P['chordsA'], si, 0, L, .6, back=False)
        if si == NS - 1: wp(t0 + L - 4, 4, 'Wash Out', 'master')
    if ty == 'verse' and si + 1 < NS and TYPE[si + 1] == 'drop':                    # a verse straight into a drop gets the stop too
        STOPW.append((t0 + L - 1, t0 + L)); wp(t0 + L - 3, 2, 'Stutter and Stop', 'master')
    if ty in ('verse', 'drop'): wp(t0 + L - 1.5, .5, 'Echo Throw', 'lead')
for role, inst, si in sorted(ORGANED):                                              # the opening organ breathes too
    for q in range(0, BARS[si], 4): move(role, inst, si, q * 4, min(BARS[si] * 4.0, q * 4 + 16), .5)
if PAL.get('drone'):
    for si, ty in enumerate(TYPE):
        if ty == 'build': continue
        for n in PAL.get('drone_notes', (36, 43)): add('drone', PAL['drone'], START[si], BARS[si] * 4.0 - .1, n, 74, si)
        move('drone', PAL['drone'], si, 0, BARS[si] * 4.0, .6)
# the last chord, held
c = CHORDS[-1]; last = NS - 1; tl = END - START[last]
if TYPE[last] != 'outro':
    for n in voice(c[3], c[2], prev.get('pad'), 55, 74): add('pad', P['pad'], END, 7.5, n, 80, last)
    add('bass', P['bass'][0], END, 6, place(c[2], 29), 100, last); d('crash', END, 1.0); d('kick', END, 1.0)
LYRE.append(('music', START[NS // 2], START[NS // 2] + 32, P.get('mid_lyre', 'Dusty Record'), .3))

# clear everything inside the stops
for kk in list(EV):
    si = kk[3]; s0_ = START[si]; keep = []
    for a, l, n, v in EV[kk]:
        A = s0_ + a
        if any(s0 <= A < s1 for s0, s1 in STOPW): continue
        cut = [s0 - A for s0, s1 in STOPW if A < s0 < A + l]
        keep.append((a, round(min([l] + cut), 4), n, v))
    EV[kk] = keep
    if not keep: del EV[kk]
for kk in D: D[kk] = sorted(h for h in D[kk] if not any(a <= h[0] < b for a, b in STOPW))

# ---- write the scores -------------------------------------------------------------------------------------------------------------------------
FX_HEAD = dict(mag=lambda r: ['param fxZ_type 6', 'param fxZ_mix 0.2'] if r == 'pad' else [],
               magchord=lambda pre: ['param master %.2f' % (float(_MAG.get(base(pre), {}).get('master', 0)) - 9)],
               cheep=lambda r: ['param delayOn 1', 'param delayTime %d' % int(60000 / BPM * .75), 'param delayFeedback 0.25', 'param delayMix 0.12', 'param reverb 0.1'],
               nj=lambda r: ['param volume -18'] if r in ('pad', 'drone', 'keys', 'stab') else [],
               kiwi=lambda r: ['param chorus_on 1', 'param chorus_mix 0.25', 'param delay_on 1', 'param delay_mix 0.15'])
os.makedirs('scores', exist_ok=True)
for f in os.listdir('scores'): os.remove(os.path.join('scores', f))
stems = {}
for kk, notes in sorted(EV.items(), key=lambda kv: (kv[0][3], kv[0][0], str(kv[0][2]))):
    role, tool, pre, si = kk; fn = 's%02d_%s_%s_%s' % (si, role, tool, str(pre).lower().replace(' ', ''))
    head = ['factory %d' % pre, 'param poly 1'] if tool == 'cheep' else (([] if CUSTOM[pre][0] is None else ['preset %s' % CUSTOM[pre][0]]) + list(CUSTOM[pre][1]) if pre in CUSTOM else ['preset %s' % pre])
    lines = ['bpm %g' % BPM] + head + FX_HEAD.get(tool, lambda r: [])(role) + EXTRA.get(kk, [])
    if tool == 'mag' and role in ('keys', 'stab', 'pad'): lines[2:2] = FX_HEAD['magchord'](pre)
    lines += ['note %.4f %.4f %d %d' % n for n in sorted(notes)] + ['length %d' % (BARS[si] * 4 + 14 + (8 if si == NS - 1 else 0))]
    open('scores/%s.score' % fn, 'w').write('\n'.join(lines) + '\n')
    stems[fn] = dict(role=role, tool=tool, preset=pre, scene=si, notes=len(notes))
SG = {NAMES[i]: round(-4.5 + 4.5 * EN[i], 1) for i in range(NS)}
json.dump(dict(bpm=BPM, end=END, starts=START, bars=BARS, styles=NAMES, drums=D, stems=stems, wp=WPM, stops=sorted(set(STOPW)), lyre=LYRE,
               energy={NAMES[i]: EN[i] for i in range(NS)}, sg=SG, kicked=[NAMES[i] for i in range(NS) if TYPE[i] in ('verse', 'drop', 'build')],
               kit=PAL['drums'], rotation=ROT), open('meta.json', 'w'))
print('%d stems, %d notes, %d bars, %d:%02d; %d Woodpecker moves, %d stops' % (len(stems), sum(len(v) for v in EV.values()), sum(BARS),
      int(END * 60 / BPM) // 60, int(END * 60 / BPM) % 60, len(WPM), len(STOPW)))
print('lead rotation:', ' | '.join('%s.%d %s' % r for r in ROT))
tools = {}
for s in stems.values(): tools.setdefault(s['tool'], set()).add(str(s['preset']))
print('  '.join('%s: %s' % (t, ', '.join(sorted(v))) for t, v in sorted(tools.items())))
