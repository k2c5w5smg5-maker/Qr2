# Celestial Ultra III. Only the user's plug-ins make sound (Kiwibird, Skweepy Cheep, Bittern) plus the sampled drums; Woodpecker does every
# stutter, stop, roll and effect. 140 BPM, 128 bars: one 32-bar jazz form (A A B A, ii-V-I throughout, extended chords, tritone subs) played
# four times, the third time a minor third up, with a written ending. The melody is composed bar by bar and never repeats a bar.
# The bass: the eight Bittern / Kiwibird basses the user picked, deep in the heavy sections and an octave up in the light ones,
# with Bittern's own wobble, grit, ring-mod screech and octave jump automated in the score.
import json, random, itertools, os
BPM = 140; SB = 8; SW = 0.03
K = lambda n: ('kiwi', n); C = lambda i: ('cheep', i); B = lambda n: ('bass', n)
NAMES = ['C', 'Db', 'D', 'Eb', 'E', 'F', 'F#', 'G', 'Ab', 'A', 'Bb', 'B']
# chord kinds: (chord tones and tensions, scale for the melody), semitones above the root
CH = {'m9': ([0, 3, 7, 10, 14], [0, 2, 3, 5, 7, 9, 10]), 'm11': ([0, 3, 7, 10, 14, 17], [0, 2, 3, 5, 7, 9, 10]),
      'm69': ([0, 3, 7, 9, 14], [0, 2, 3, 5, 7, 9, 10]), 'o': ([0, 3, 6, 10, 17], [0, 2, 3, 5, 6, 8, 10]),
      '7b9': ([0, 4, 7, 10, 13], [0, 1, 4, 5, 7, 8, 10]), '7#9': ([0, 4, 10, 15, 20], [0, 1, 3, 4, 6, 8, 10]),
      '7alt': ([0, 4, 10, 13, 20], [0, 1, 3, 4, 6, 8, 10]), '13': ([0, 4, 7, 10, 14, 21], [0, 2, 4, 5, 7, 9, 10]),
      '13sus': ([0, 5, 10, 14, 21], [0, 2, 4, 5, 7, 9, 10]), '7#11': ([0, 4, 10, 14, 18], [0, 2, 4, 6, 7, 9, 10]),
      'M9': ([0, 4, 7, 11, 14], [0, 2, 4, 5, 7, 9, 11]), 'M7#11': ([0, 4, 7, 11, 14, 18], [0, 2, 4, 6, 7, 9, 11]),
      '69': ([0, 4, 7, 9, 14], [0, 2, 4, 5, 7, 9, 11]), 'dim7': ([0, 3, 6, 9], [0, 2, 3, 5, 6, 8, 9, 11])}
VO = {'m9': [3, 10, 14, 7], 'm11': [3, 10, 14, 17], 'm69': [3, 9, 14, 7], 'o': [3, 6, 10, 17], '7b9': [4, 10, 13, 7], '7#9': [4, 10, 15, 20],
      '7alt': [4, 10, 13, 20], '13': [4, 10, 14, 21], '13sus': [5, 10, 14, 21], '7#11': [4, 10, 14, 18], 'M9': [4, 11, 14, 7],
      'M7#11': [4, 11, 14, 18], '69': [4, 9, 14, 7], 'dim7': [0, 3, 6, 9]}
SUF = {'m9': 'm9', 'm11': 'm11', 'm69': 'm6/9', 'o': 'm7b5', '7b9': '7b9', '7#9': '7#9', '7alt': '7alt', '13': '13', '13sus': '13sus',
       '7#11': '7#11', 'M9': 'maj9', 'M7#11': 'maj7#11', '69': '6/9', 'dim7': 'dim7'}
AVOID = {'M9': [5], '69': [5], '13': [5], '7b9': [5], '7#9': [5], '7alt': [5], '7#11': [], '13sus': [4], 'm9': [], 'm11': [], 'm69': [], 'o': [1], 'M7#11': [], 'dim7': []}
_OC = json.load(open('../halo/octaves.json'))
def octv(inst):
    tag = '%s_%s' % (inst[0], str(inst[1]).replace(' ', '_'))
    if tag not in _OC: raise SystemExit('no octave measurement for %s' % tag)
    return _OC[tag]

# ---- the form: 8 bars per part, each bar one chord or two (two beats each), as (semitones above the key note, kind) ------------------------
A1 = [[(5, 'm9')], [(10, '13')], [(3, 'M9')], [(8, 'M9')], [(2, 'o')], [(7, '7b9')], [(0, 'm9')], [(0, 'm69'), (7, '7alt')]]
A2 = [[(5, 'm11')], [(10, '13sus'), (10, '13')], [(3, 'M9')], [(8, 'M7#11')], [(2, 'o')], [(7, '7#9')], [(0, 'm9')], [(0, 'm9'), (5, '7alt')]]
BR = [[(10, 'm9')], [(3, '13')], [(8, 'M9')], [(1, 'M7#11')], [(2, 'o')], [(7, '7b9')], [(0, 'm9')], [(7, 'o'), (0, '7b9')]]
A3 = [[(5, 'm9')], [(10, '13'), (4, '7#11')], [(3, 'M9')], [(8, 'M9'), (8, '69')], [(2, 'o')], [(7, '7alt')], [(0, 'm9')], [(7, 'o'), (0, '7b9')]]
KEYS = [2, 2, 5, 2]                                   # D minor, D minor, F minor, D minor
def chorus(c):
    parts = [[list(b) for b in p] for p in (A1, A2, BR, A3)]
    if c in (1, 3):                                   # the second and last times: tritone subs and altered dominants
        parts[0][1] = [(10, '13'), (4, '7#11')]; parts[0][5] = [(7, '7#9')]
        parts[2][1] = [(3, '13'), (9, '7#11')]; parts[3][5] = [(7, '7b9'), (1, '7#11')]
    if c == 2: parts[1][3] = [(8, 'M9'), (8, '69')]; parts[2][5] = [(7, '7alt')]
    return parts
CHART = []                                            # 128 bars of [(beat in bar, beats, root pitch class, kind)]
for c in range(4):
    parts = chorus(c); key = KEYS[c]
    for pi, part in enumerate(parts):
        for bi, bar in enumerate(part):
            if c < 3 and pi == 3 and bi == 7:         # the turnaround into the next time round, in that time's key
                nk = KEYS[c + 1]; bar = [((nk - key + 7) % 12, 'o'), ((nk - key) % 12, '7b9')]
            if c == 3 and pi == 3 and bi == 7: bar = [(2, 'o'), (7, '7b9')]
            n = len(bar); CHART.append([(j * 4.0 / n, 4.0 / n, (key + off) % 12, kind) for j, (off, kind) in enumerate(bar)])
NBARS = len(CHART); NS = NBARS // SB; END = NBARS * 4.0
def chord_at(beat):
    b = min(int(beat // 4), NBARS - 1); x = beat - 4 * b
    for s, l, r, k in CHART[b]:
        if s - 1e-6 <= x < s + l - 1e-6: return r, k
    return CHART[b][-1][2], CHART[b][-1][3]
def tones(root, kind): return {(root + t) % 12 for t in CH[kind][0]}
def strong_pcs(root, kind): return tones(root, kind) - {(root + a) % 12 for a in AVOID[kind]}
def scale_pcs(root, kind): return {(root + s) % 12 for s in CH[kind][1]}

# ---- the sections: styles and sounds. Leads, pads and keys as in Celestial Ultra II (the user liked them), basses new -------------------------
SC = [
 dict(st='cel', pad=[K('Heaven Pad'), K('Choir Pad')], keys=K('Silk Keys'), lead=K('Fold Flute'), pluck=K('Harp Glint'), twk=K('Moon Bell'), run=K('Vibra Glass'), chimes=1,
      bass=[B('Deep Ground')]),
 dict(st='trap', pad=[K('Velvet Strings')], keys=C(201), lead=K('Silk Whistle'), pluck=K('Star Pluck'), chop=K('Ooh Chop'), kick='bd_tek', sn=('drum_snare_hard', 'perc_snap'),
      b808=B('Fat 808'), bshape=B('Motown Round'), bell=K('FM Bell')),
 dict(st='dub', pad=[K('Aurora')], stab=K('Rave Angel'), lead=K('Talk Lead'), pluck=K('Gamelan'),
      sub=B('Deep Ground'), gr=[B('Bear Growl')], plan='sine_to_growl'),
 dict(st='cel', pad=[K('Glass Cathedral'), C(78)], keys=K('Silk Keys'), lead=K('Starlight Lead'), pluck=K('Kalimba Sky'), twk=K('Star Pluck'), run=K('Silk Keys'), chimes=1,
      bass=[B('Warm Saw')]),
 dict(st='trap', pad=[K('Organ Halo')], keys=K('Digital Keys'), lead=C(4), pluck=K('Moon Bell'), chop=K('Vocal Chop'), kick='bd_haus', sn=('sn_dolf', 'perc_snap2'),
      b808=B('Fat 808'), bshape=K('Rubber Bass')),
 dict(st='dub', pad=[K('Night Drone')], stab=K('Choir Stab'), lead=K('Neon Sync'), pluck=K('Digi Mallet'),
      sub=B('Deep Ground'), gr=[B('Classic Reese')], plan='reese'),
 dict(st='cel', pad=[K('Angel Breath'), C(86)], keys=K('Silk Chords'), lead=K('Square Glide'), pluck=K('Glass Marimba'), twk=K('Rain Bell'), run=K('Vibra Glass'), chimes=0, kickin=1,
      bass=[B('Motown Round')]),
 dict(st='two', pad=[K('Pulse Tide')], keys=K('Chorus Keys'), lead=C(183), pluck=K('Comb Pluck'), chop=K('Glitch Bits'), kick='bd_haus', sn=('elec_snare', 'perc_snap'),
      bass=[B('Warm Saw')], answer=K('Vibra Glass')),
 dict(st='trap', pad=[K('Silver Lining')], keys=K('Silk Keys'), lead=K('Siren Angel'), pluck=C(84), chop=K('Wub Stab'), kick='bd_tek', sn=('drum_snare_hard', 'perc_snap'),
      b808=B('Fat 808'), bshape=B('Motown Round'), double=K('FM Bell')),
 dict(st='dub', pad=[K('Digital Dawn')], stab=K('Rave Angel'), lead=C(177), pluck=K('Hex Pluck'),
      sub=B('Deep Ground'), gr=[K('Liquid Growl'), B('Bear Growl')], plan='wobble_screech'),
 dict(st='cel', pad=[K('Starfield'), C(126)], keys=K('Silk Keys'), lead=K('Hollow Whistle'), pluck=K('Harp Glint'), twk=K('Glass Pluck'), run=K('Digital Keys'), chimes=1,
      bass=[B('Deep Ground')]),
 dict(st='trap', pad=[K('Breathing Pad'), K('Tilt Swell')], keys=K('Chorus Keys'), lead=C(83), pluck=C(200), chop=K('Ooh Chop'), kick='bd_haus', sn=('sn_dolf', 'perc_snap2'),
      b808=B('Fat 808'), bshape=K('Rubber Bass')),
 dict(st='dub', pad=[K('Vox Cloud')], stab=K('Choir Stab'), lead=K('Vocal Lead'), pluck=K('Digi Mallet'),
      sub=B('Deep Ground'), gr=[B('Bear Growl'), B('Classic Reese')], plan='screech'),
 dict(st='cel', pad=[K('Fog Choir'), C(117)], keys=K('Chorus Keys'), lead=K('Silk Whistle'), double=K('Vibra Glass'), pluck=K('Music Box'), twk=K('Moon Bell'), run=K('Silk Keys'),
      chimes=1, kickin=1, bass=[B('Warm Saw')]),
 dict(st='trap', pad=[K('Heaven Pad'), K('Tidal Pad')], keys=C(197), lead=K('Fold Flute'), double=K('Square Glide'), pluck=K('Kiwi Arp'), chop=K('Vocal Chop'), kick='bd_tek',
      sn=('drum_snare_hard', 'perc_snap'), b808=B('Fat 808'), bshape=B('Motown Round')),
 dict(st='dub', pad=[K('Aurora'), K('Organ Halo')], stab=K('Rave Angel'), stab2=C(199), lead=K('Talk Lead'), soar=K('Starlight Lead'), pluck=K('Gamelan'),
      sub=B('Deep Ground'), gr=[B('Classic Reese'), B('Bear Growl'), K('Liquid Growl')], plan='all'),
]
assert len(SC) == NS
EV = {}; D = {}; KICKS = []; EXTRA = {}; STOPW = []
def add(role, inst, t, ln, note, vel):
    note = int(note) - 12 * octv(inst)
    si = min(int(t / (SB * 4.0) + 1e-6), NS)
    EV.setdefault((role,) + inst + (si,), []).append((round(t - si * SB * 4.0, 4), round(max(ln, .05), 4), note, int(max(1, min(127, vel)))))
def d(k, t, g=1.0): D.setdefault(k, []).append((round(t, 4), round(g, 3)))
def autom(role, inst, si, lines): EXTRA.setdefault((role,) + inst + (si,), []).extend(lines)
def voice(root, kind, prev, lo=55, hi=76):
    pcs = [(root + t) % 12 for t in VO[kind]]; best = None
    for combo in itertools.product(*[[n for n in range(lo, hi + 1) if n % 12 == pc] for pc in pcs]):
        v = sorted(combo); gaps = [b - a for a, b in zip(v, v[1:])]
        if min(gaps) < 1 or v[-1] - v[0] > 16: continue
        cost = sum(abs(a - b) for a, b in zip(v, prev)) if prev else 4 * abs(sum(v) / 4.0 - 66)
        cost += 1.5 * sum(1 for g in gaps if g == 1) + (3 if gaps[0] <= 2 and v[0] < 60 else 0)
        if best is None or cost < best[0]: best = (cost, v)
    return best[1]
def place(pc, lo):                                     # the pitch of a pitch class at or above lo
    return lo + (pc - lo) % 12

# ---- the melody: composed bar by bar from rhythm cells and the chords, never repeating a bar ------------------------------------------------
CELLS = {'cel': [([2], 5), ([1.5, .5], 5), ([1, 1], 4), ([.5, 1.5], 3), ([1, .5, .5], 3), ([-1, 1], 2), ([-.5, .5, 1], 3), ([2 / 3, 2 / 3, 2 / 3], 2), ([.5, .5, 1], 3), ([-1.5, .5], 1), ([.75, 1.25], 2)],
         'trap': [([.75, .75, .5], 5), ([.5, .25, .25, 1], 3), ([1.5, .5], 4), ([.75, 1.25], 3), ([-.5, .5, .5, .5], 3), ([.25, .25, .5, 1], 2), ([1, 1], 3), ([2], 2), ([-.75, .75, .5], 2), ([2 / 3, 2 / 3, 2 / 3], 2)],
         'two': [([.5, .5, .5, .5], 5), ([1 / 3, 1 / 3, 1 / 3, 1], 3), ([.5, .5, 1], 4), ([1, .5, .5], 3), ([-.5, .5, .5, .5], 3), ([.75, .75, .5], 3), ([1.5, .5], 2), ([2 / 3, 2 / 3, 2 / 3], 2)],
         'dub': [([.5, .5, 1], 4), ([1, 1], 3), ([2], 3), ([.5, .5, .5, .5], 2), ([-1, .5, .5], 3), ([1.5, .5], 3), ([.75, .75, .5], 3), ([-.5, 1.5], 2)]}
ENDS = [([1.5, -.5], 4), ([1, -1], 4), ([.5, .5, -1], 3), ([1, .5, -.5], 3), ([.5, -1.5], 2), ([2], 2), ([-2], 1), ([2 / 3, 2 / 3, -2 / 3], 1)]
SHAPES = ['arch', 'down', 'up', 'valley', 'wave', 'arch2']
def shape_at(sh, u):
    return {'arch': 1 - abs(2 * u - 1) * 1.6, 'arch2': 1 - abs(2 * u - .7) * 1.4, 'down': 1 - 1.6 * u, 'up': -.6 + 1.6 * u, 'valley': abs(2 * u - 1) * 1.4 - .5,
            'wave': .6 * __import__('math').sin(u * 6.28 * 1.25)}[sh]
SEEN = set(); RHY = {}
def sig(notes, t0):
    r = tuple((round(a - t0, 3), round(l, 3)) for a, l, p in notes); iv = tuple(b[2] - a[2] for a, b in zip(notes, notes[1:])); return r, iv
def compose(si, lead, lo, hi, rng, plays, vel=100, double=None, dshift=0):
    """plays: list of bar numbers (0..7) the lead plays in this section; phrases are pairs of bars."""
    st = SC[si]['st']; t0 = si * SB * 4.0; prev = (lo + hi) // 2 + rng.randint(-3, 3); out = []; fit = [0, 0]
    climb = 0.25 + 0.5 * ((si * 7) % 11) / 10.0 + (0.2 if si >= 12 else 0)
    for ph in range(0, SB, 2):
        bars = [b for b in (ph, ph + 1) if b in plays]
        if not bars: continue
        sh = rng.choice(SHAPES); centre = lo + (hi - lo) * min(.85, climb + rng.uniform(-.15, .15)); amp = rng.uniform(3, 7)
        for b in bars:
            answer = b == ph + 1 or len(bars) == 1
            for attempt in range(400):
                r = random.Random(rng.random())
                cells = CELLS[st]; first = [c for c, w in cells]; wts = [w for c, w in cells]
                c1 = r.choices(first, wts)[0]
                c2 = r.choices([c for c, w in ENDS], [w for c, w in ENDS])[0] if answer else r.choices(first, wts)[0]
                if b == 0 and si == 0: c1 = [-1, 1] if attempt % 2 else [-.5, .5, 1]
                rh = []; x = 0.0
                for dd in c1 + c2: rh.append((x, abs(dd), dd < 0)); x += abs(dd)
                notes = []; p = prev; tb = t0 + b * 4
                for k, (a, l, rest) in enumerate(rh):
                    if rest: continue
                    at = tb + a; root, kind = chord_at(at); u = ((b - ph) * 4 + a) / 8.0
                    want = centre + amp * shape_at(sh, u)
                    change = abs(a % 2) < 1e-6 and chord_at(at - .01) != (root, kind)
                    strong = abs(a % 2) < 1e-6 or l >= 1 or change
                    if strong:
                        pcs = strong_pcs(root, kind)
                        cand = [q for q in range(lo, hi + 1) if q % 12 in pcs]
                        def cost(q):
                            cst = abs(q - want) * .5 + abs(q - p) * .35 + (2.5 if q == p else 0) + (5 if abs(q - p) > 7 else 0)
                            if change and (q - root) % 12 in ((CH[kind][0][1] % 12), (CH[kind][0][3 if len(CH[kind][0]) > 3 else 2] % 12)): cst -= 1.5
                            return cst + r.uniform(0, 1.6)
                        q = min(cand, key=cost)
                    else:
                        scl = sorted(scale_pcs(root, kind)); up = want >= p if r.random() < .8 else want < p
                        if r.random() < (.22 if st in ('two', 'trap') else .1):
                            nxt_at = tb + a + l; nr, nk = chord_at(nxt_at); tgt = [q for q in range(p - 4, p + 5) if q % 12 in strong_pcs(nr, nk) and q != p]
                            q = (r.choice(tgt) + (-1 if up else 1)) if tgt else p + (1 if up else -1)
                        elif r.random() < .15:
                            cand = [q for q in range(p - 7, p + 8) if q % 12 in tones(root, kind) and 3 <= abs(q - p) <= 7]; q = r.choice(cand) if cand else p
                        else:
                            q = p + (1 if up else -1)
                            while q % 12 not in scl: q += (1 if up else -1)
                            if r.random() < .3:
                                q2 = q + (1 if up else -1)
                                while q2 % 12 not in scl: q2 += (1 if up else -1)
                                q = q2
                        q = max(lo, min(hi, q))
                    notes.append((at, l, q)); p = q
                if not notes: break
                s = sig(notes, tb)
                if s in SEEN or (len(s[1]) >= 3 and ('iv', s[1]) in SEEN) or RHY.get(s[0], 0) >= 2: continue
                break
            if notes:
                SEEN.add(s); SEEN.add(('iv', s[1])); RHY[s[0]] = RHY.get(s[0], 0) + 1
                for k, (at, l, q) in enumerate(notes):
                    root, kind = chord_at(at); strong = abs((at - tb) % 2) < 1e-6 or l >= 1
                    if strong: fit[1] += 1; fit[0] += (q % 12) in tones(root, kind)
                    v = vel + (6 if l >= 1.5 else 0) - (0 if strong else 10) + rng.randint(-4, 4)
                    out.append((at, l * .96, q, v)); add('lead', lead, at, l * .96, q, v)
                    if double: add('double', double, at, l * .96, q + dshift, v - 18)
                prev = notes[-1][2]
    return out, fit
def soar_line(si, inst, rng):
    t0 = si * SB * 4.0; prev = 79
    for b in range(4, SB):
        for h in (0, 2) if b % 2 else (0,):
            at = t0 + b * 4 + h; root, kind = chord_at(at)
            cand = [q for q in range(74, 88) if q % 12 in strong_pcs(root, kind) and q % 12 != root]
            q = min(cand, key=lambda q: abs(q - prev) + (3 if q == prev else 0) + rng.uniform(0, 2)); prev = q
            add('soar', inst, at, (2 if b % 2 else 4) * .96, q, 92)
def run(inst, t, up, reg, rng):                       # a slow jazz run into the next bar's chord, never the same twice
    nr, nk = chord_at(t + 4.0); root, kind = chord_at(t + 2.5)
    ladder = [m for m in range(52, 100) if m % 12 in scale_pcs(root, kind)]
    good = [m for m in range(reg - 6, reg + 7) if m % 12 in strong_pcs(nr, nk)]
    target = rng.choice(good)
    n = rng.choice([3, 4, 5, 6]); trip = rng.random() < .5; step = 1 / 3 if trip else .5
    below = [m for m in ladder if m < target]; above = [m for m in ladder if m > target]
    seq = (below[-n:] if up else above[:n][::-1])
    if rng.random() < .4 and len(seq) >= 3: seq = seq[:1] + seq[2:] + [seq[1]] if not up else seq
    start = 4.0 - step * len(seq)
    for k, m in enumerate(seq): add('run', inst, t + start + k * step, step * .95, m, 82 + 3 * k)
    add('run', inst, t + 4.0, rng.choice([1.0, 1.5, 2.0]), target, 98)

# ---- the bass lines ---------------------------------------------------------------------------------------------------------------------------
HI_LO, DEEP_LO = 40, 31                                # light sections: roots 40-51 (82-156 Hz). Heavy: roots 31-42 (49-92 Hz)
LIGHT = [[(0, 2, 'r'), (2, 1.5, '5'), (3.5, .5, 'a')], [(0, 1.5, 'r'), (1.5, .5, '5'), (2, 1, '3'), (3, .5, '5'), (3.5, .5, 'a')],
         [(0, 3, 'r'), (3, 1, 'a')], [(0, 1, 'r'), (1, 1, '7'), (2, 1, '5'), (3, 1, 'a')], [(0, .75, 'r'), (1.5, .5, 'o'), (2, 1.5, '3'), (3.5, .5, 'a')],
         [(0, 1.5, 'r'), (2, 1, 'o'), (3, 1, 'a')], [(0, 1, 'r'), (1, .5, '5'), (1.5, 1.5, '7'), (3, .5, '5'), (3.5, .5, 'a')]]
HALF = [[(0, 1.5, 'r'), (1.5, .5, 'a')], [(0, 1, 'r'), (1, 1, '5')], [(0, 2, 'r')], [(0, .5, 'r'), (.5, 1, '3'), (1.5, .5, 'a')]]
def bnote(sym, root, kind, nxt_root, lo, p_prev):
    r = place(root, lo)
    if sym == 'r': return r
    if sym == 'o': return r + 12 if r + 12 <= lo + 17 else r
    if sym == '5': ivs = [t for t in CH[kind][0] if t % 12 in (6, 7)]; return r + (ivs[0] % 12 if ivs else 7)
    if sym == '3': return r + CH[kind][0][1] % 12
    if sym == '7': return r + [t for t in CH[kind][0] if t % 12 in (9, 10, 11)][0] % 12 if any(t % 12 in (9, 10, 11) for t in CH[kind][0]) else r + 7
    if sym == 'a':                                     # approach: a half step above or below the next root, whichever is nearer
        nr = place(nxt_root, lo); cands = [nr - 1, nr + 1, nr - 12 + 1 if nr - 11 >= lo - 2 else nr + 1]
        return min(cands, key=lambda q: abs(q - p_prev))
def bass_light(si, insts, rng, lo=HI_LO):
    t0 = si * SB * 4.0; last = -1; pv = lo + 5
    for b in range(SB):
        tb = t0 + b * 4; segs = CHART[si * SB + b]
        if len(segs) == 1:
            k = rng.choice([i for i in range(len(LIGHT)) if i != last]); last = k; pat = LIGHT[k]; base = [(0.0, segs[0])]
        else: pat = None
        inst = insts[(b // 2) % len(insts)]
        if pat:
            root, kind = segs[0][2], segs[0][3]; nr = chord_at(tb + 4.0)[0]
            for a, l, s_ in pat: q = bnote(s_, root, kind, nr, lo, pv); add('bass', inst, tb + a, l * .94, q, 104 if a == 0 else 94); pv = q
        else:
            for s, l, root, kind in segs:
                hp = rng.choice(HALF); nr = chord_at(tb + s + l)[0]
                for a, ln, s_ in hp: q = bnote(s_, root, kind, nr, lo, pv); add('bass', inst, tb + s + a, ln * .94, q, 104 if a == 0 else 94); pv = q
KICKT = [[0, .75, 2.5], [0, 1.5, 2.75, 3.5], [0, .75, 2.5, 3.25], [0, 1.5, 2.5, 3.75], [0, 1, 2.75], [0, .75, 1.5, 2.5]]
def bass_trap(si, sc, rng):                             # 808 on the kicks, deep; the shaped bass takes over some hits (sine and shaped take turns)
    t0 = si * SB * 4.0; pv = DEEP_LO + 6
    for b in range(SB):
        tb = t0 + b * 4; ks = KICKT[(b * 5 + si) % len(KICKT)] if b % 4 != 3 else KICKT[(b + si) % len(KICKT)]
        for i, k in enumerate(ks):
            d('kick_' + sc['kick'], tb + k, 1.0); KICKS.append(tb + k)
            end = ks[i + 1] if i + 1 < len(ks) else 4.0; root, kind = chord_at(tb + k)
            q = place(root, DEEP_LO) if k in (0, 2.5, 2.75) or i == 0 else place(root, DEEP_LO) + rng.choice([0, 0, 7, 12])
            shaped = b % 2 == 1 and k >= 2
            if shaped: add('bass', sc['bshape'], tb + k, min(end - k, 1.6) * .94, q + 12, 100)
            else: add('bass', sc['b808'], tb + k, min(end - k, 1.8) * .96, q, 108)
# dub cells: (beat, beats, voice) S = the sine by itself, G = a growl, X = a growl screeching (octave up, ring mod), Z = growl an octave up
DCELLS = [[(0, 1.0, 'G'), (1, .5, 'G'), (1.5, .5, 'Z'), (2, 1.5, 'G'), (3.5, .5, 'S')],
          [(0, .5, 'G'), (.5, .5, 'G'), (1, 1.0, 'S'), (2, .75, 'G'), (2.75, .75, 'Z'), (3.5, .5, 'G')],
          [(0, 2.0, 'G'), (2, .5, 'X'), (2.5, .5, 'G'), (3, 1.0, 'S')],
          [(0, 1 / 3, 'G'), (1 / 3, 1 / 3, 'G'), (2 / 3, 1 / 3, 'Z'), (1, 1.0, 'G'), (2, .5, 'S'), (2.5, .5, 'G'), (3, 1.0, 'X')],
          [(0, 1.5, 'G'), (1.5, .5, 'Z'), (2, 1.0, 'G'), (3, .25, 'G'), (3.25, .25, 'G'), (3.5, .5, 'X')],
          [(0, .75, 'G'), (.75, .75, 'G'), (1.5, .5, 'S'), (2, 2.0, 'G')],
          [(0, 1.0, 'S'), (1, 1.0, 'G'), (2, 1.0, 'S'), (3, 1.0, 'Z')],
          [(0, .5, 'G'), (.5, .5, 'G'), (1, .5, 'X'), (1.5, .5, 'G'), (2, 1.0, 'Z'), (3, .5, 'G'), (3.5, .5, 'S')]]
# per bar of a dub section: (wobble rate: 2 = 1/4, 3 = 1/4T, 4 = 1/8, 5 = 1/8T, 6 = 1/16, filter, morph, grit), or None for the sine alone
PLANS = {'sine_to_growl': [None, None, (2, .5, .2, .1), (2, .6, .3, .2), (4, .7, .4, .35), (4, .75, .5, .5), (5, .8, .55, .7), (6, .85, .6, .85)],
         'reese': [(2, .55, .3, .15), (3, .6, .35, .2), (4, .7, .4, .3), (4, .7, .45, .35), (5, .75, .5, .45), (4, .8, .55, .55), (6, .85, .6, .7), (5, .9, .65, .8)],
         'wobble_screech': [(4, .7, .4, .3), (5, .75, .45, .4), (2, .6, .35, .25), (6, .8, .5, .5), (4, .75, .5, .45), (3, .7, .55, .55), (6, .85, .6, .75), (7, .9, .7, .9)],
         'screech': [(5, .75, .5, .5), (4, .8, .55, .6), (6, .8, .6, .65), (2, .7, .5, .55), (5, .85, .6, .7), (6, .85, .65, .8), (7, .9, .7, .9), (6, .9, .75, 1.0)],
         'all': [(4, .7, .5, .5), (5, .75, .55, .6), (6, .8, .6, .7), (3, .7, .5, .55), (4, .8, .6, .7), (5, .85, .65, .8), (6, .9, .7, .9), (7, .95, .75, 1.0)]}
def is_bittern(inst): return inst[0] == 'bass'
def eng(inst): return 'wt' if inst[1] in ('Bear Growl',) else 'an'
def bass_dub(si, sc, rng, stops):
    t0 = si * SB * 4.0; plan = PLANS[sc['plan']]; grs = sc['gr']; seq = rng.sample(range(len(DCELLS)), len(DCELLS)); auto = {g: [] for g in grs}
    for b in range(SB):
        tb = t0 + b * 4; cell = DCELLS[seq[b]]; pl = plan[b]; g = grs[(b // (2 if len(grs) > 1 else 8)) % len(grs)] if sc['plan'] != 'all' else grs[b % len(grs)]
        if pl and is_bittern(g):
            rate, flt, mor, grit = pl; rb = b * 4 - .02
            auto[g] += ['set %.3f wob_rate %d' % (rb, rate), 'set %.3f wob_filter %.2f' % (rb, flt), 'set %.3f wob_morph %.2f' % (rb, mor), 'set %.3f wob_grit %.2f' % (rb, grit)]
        for a, l, v in cell:
            at = tb + a
            if any(s0 <= at < s1 for s0, s1 in stops): continue
            l = min(l, min([s0 - at for s0, s1 in stops if s0 > at] + [l]))
            root, kind = chord_at(at); q = place(root, DEEP_LO)
            if v == 'S' or pl is None: add('subd', sc['sub'], at, l * .97, q, 104); continue
            add('subd', sc['sub'], at, l * .97, q, 92)
            if v == 'X' and is_bittern(g):
                e = eng(g); rel = at - t0
                auto[g] += ['set %.3f oct_shift 2' % (rel - .01), 'set %.3f %s_ron 1' % (rel - .01, e), 'set %.3f %s_rmix 0.55' % (rel - .01, e), 'set %.3f %s_res 0.85' % (rel - .01, e),
                            'set %.3f oct_shift 1' % (rel + l), 'set %.3f %s_ron 0' % (rel + l, e), 'set %.3f %s_res 0.3' % (rel + l, e)]
                add('growl', g, at, l * .95, q + 12, 112)
            else: add('growl', g, at, l * .95, q + (24 if v == 'Z' else 12), 110 if v == 'G' else 104)
    for g, lines in auto.items():
        if lines: autom('growl', g, si, lines)

# ---- arpeggios, keys, stabs and the rest: patterns that change from bar to bar ---------------------------------------------------------------
ARPS = [[0, 1, 2, 3, 4, 3, 2, 1, 0, 1, 2, 3, 4, 5, 4, 2], [0, None, 2, None, 4, None, 2, 1, None, 2, None, 4, 5, None, 4, 2], [0, 2, 4, 2, 1, 3, 5, 3],
        [0, 2, 4, 0, 2, 4, 0, 3, 1, 3, 5, 1, 3, 5, 1, 4], [4, 3, 2, 1, 4, 3, 2, 0], [0, None, None, 3, None, None, 2, None, None, 4, None, None, 3, None, 1, None],
        [0, 4, 1, 5, 2, 6, 3, 7], [0, 1, 2, 4, None, 4, 2, 1, 0, 1, 2, 4, None, 5, 4, 2], [None, 2, 4, None, 2, 4, None, 1, None, 3, 5, None, 3, 5, None, 2],
        [0, 2, 4, 5, 4, 2, 1, 3, 5, 6, 5, 3], [0, None, 4, 2, None, 4, None, 2, 0, None, 5, 2, None, 4, None, 3], [5, 4, 2, 0, None, None, 5, 4, 2, 1, None, None, 6, 5, 4, 2],
        [7, 5, 3, 1, 6, 4, 2, 0], [0, 3, 6, 2, 5, 1, 4, 7], [2, None, 1, None, 3, None, 0, 4]]
GATES = [[0, .75, 1.5, 2.5, 3.25], [0, 1, 1.75, 2.5, 3.5], [.5, 1.25, 2, 2.75, 3.5], [0, .5, 1.5, 2, 3, 3.5], [0, .75, 1.5, 2.25, 3, 3.5],
         [0, 1.5, 2, 3.5], [.25, 1, 1.75, 2.5, 3.25], [0, .75, 2, 2.75, 3.5]]
CHOPS = [((1, 1.25, 3.5), (.5, 3, 3.25)), ((.75, 1.5, 3.75), (1.25, 2.75, 3.5)), ((1.5, 1.75, 3), (.5, .75, 3.5)), ((.5, 1.25, 2.75), (1, 3.25, 3.75)), ((1, 1.75, 3.25), (.25, 1.5, 3.5))]
KICKD = [[0, 2.5], [0, 1.5, 2.75], [0, .75, 2.5], [0, 1.5, 3.5]]
# Woodpecker moves (all done by the plug-in): (section, bar 1-8, beat, beats long, preset, bus). Each preset is a factory preset, one per move.
WPM = [(0, 8, 2.0, 2.0, 'Reverb Freeze', 'master'),
       (1, 4, 3.0, 1.0, 'Classic 16ths', 'master'), (1, 6, 3.0, 1.0, 'Ratchet', 'bass'), (1, 8, 0.0, 4.0, 'Riser Roll', 'master'),
       (2, 2, 3.0, 1.0, 'Robot Hiccup', 'bass'), (2, 4, 2.0, 2.0, 'Backspin', 'master'), (2, 6, 3.0, 1.0, 'Buzz Roll', 'bass'), (2, 8, 0.0, 4.0, 'Power Down', 'master'),
       (3, 4, 2.0, 2.0, 'Shimmer Roll', 'lead'), (3, 8, 2.0, 2.0, 'Echo Throw', 'lead'),
       (4, 2, 3.0, 1.0, 'Glitch Hop', 'master'), (4, 4, 3.0, 1.0, 'Scratch', 'bass'), (4, 6, 2.0, 2.0, 'Triplet Roll', 'master'), (4, 8, 0.0, 4.0, 'Tape Stop Bar', 'master'),
       (5, 2, 3.0, 1.0, 'Data Burst', 'bass'), (5, 4, 2.0, 2.0, 'Dub Stutter', 'master'), (5, 6, 3.0, 1.0, 'Stutter and Stop', 'master'), (5, 8, 2.0, 2.0, 'Pitch Ladder Down', 'bass'),
       (6, 4, 2.0, 2.0, 'Half Bar Echo', 'lead'), (6, 8, 0.0, 4.0, 'Roll Up', 'master'),
       (7, 2, 3.0, 1.0, 'Telephone Stutter', 'master'), (7, 4, 2.0, 2.0, 'Coin Flip', 'master'), (7, 6, 3.0, 1.0, 'Broken CD', 'master'), (7, 8, 2.0, 2.0, 'Jet Stutter', 'master'),
       (8, 2, 3.0, 1.0, 'Ratchet', 'bass'), (8, 4, 2.0, 2.0, 'Phase Roll', 'master'), (8, 6, 3.0, 1.0, 'Dotted Skip', 'master'), (8, 8, 0.0, 4.0, 'Snare Roll', 'master'),
       (9, 2, 3.0, 1.0, 'Robot Hiccup', 'bass'), (9, 4, 3.0, 1.0, 'Quick Stop', 'master'), (9, 6, 2.0, 2.0, 'Scratch', 'bass'), (9, 8, 0.0, 4.0, 'Drop Fall', 'master'),
       (10, 4, 2.0, 2.0, 'Granular Smear', 'lead'), (10, 8, 0.0, 4.0, 'Riser Roll', 'master'),
       (11, 2, 3.0, 1.0, '8-Bit Roll', 'master'), (11, 4, 3.0, 1.0, 'Buzz Roll', 'bass'), (11, 6, 2.0, 2.0, 'Pitch Ladder Up', 'master'), (11, 8, 0.0, 4.0, 'Stutter and Stop', 'master'),
       (12, 2, 3.0, 1.0, 'Data Burst', 'bass'), (12, 4, 2.0, 2.0, 'Backspin', 'master'), (12, 6, 3.0, 1.0, 'Robot Hiccup', 'bass'), (12, 8, 2.0, 2.0, 'Wash Out', 'master'),
       (13, 4, 2.0, 2.0, 'Shimmer Roll', 'lead'), (13, 8, 0.0, 4.0, 'Roll Up', 'master'),
       (14, 2, 3.0, 1.0, 'Glitch Hop', 'master'), (14, 4, 3.0, 1.0, 'Ratchet', 'bass'), (14, 6, 2.0, 2.0, 'Triplet Roll', 'master'), (14, 8, 0.0, 4.0, 'Riser Roll', 'master'),
       (15, 2, 3.0, 1.0, 'Scratch', 'bass'), (15, 4, 2.0, 2.0, 'Dub Stutter', 'master'), (15, 6, 3.0, 1.0, 'Broken CD', 'bass'), (15, 7, 2.0, 2.0, 'Pitch Ladder Up', 'master'),
       (15, 8, 0.0, 4.0, 'Power Down', 'master')]
# silences written into the arrangement (everything rests): (section, bar, from beat, to beat)
STOPS = {1: [(8, 3.5, 4.0)], 4: [(4, 3.5, 4.0)], 7: [(4, 3.5, 4.0)], 10: [(8, 3.5, 4.0)], 12: [(4, 3.5, 4.0)], 13: [(8, 3.5, 4.0)]}

prev = None; chart = []; fitall = [0, 0]
for si, sc in enumerate(SC):
    st = sc['st']; t0 = si * SB * 4.0; nxt = SC[si + 1] if si + 1 < NS else None; rng = random.Random(500 + si)
    loud_next = nxt is not None and nxt['st'] != 'cel'
    stops = [(t0 + (bar - 1) * 4 + a, t0 + (bar - 1) * 4 + b) for bar, a, b in STOPS.get(si, [])]; STOPW += stops
    chart.append('%2d %-4s ' % (si + 1, st) + ' | '.join(' '.join(NAMES[r] + SUF[k] for s, l, r, k in CHART[si * SB + b]) for b in range(SB)))
    last_arp = [-1, -1]; last_gate = -1
    for lb in range(SB):
        t = t0 + lb * 4; segs = CHART[si * SB + lb]
        for s, l, root, kind in segs:
            v = prev = voice(root, kind, prev); ladder = v + [x + 12 for x in v] + [v[0] + 24]; ts = t + s
            # pads: the voicing and the root under it
            for p in sc['pad']:
                for n in [48 + (root - 48) % 12] + v: add('pad', p, ts, l - .04, n, 74)
            # keys
            if st == 'cel':
                hits = [(0, 1.0)] if l < 4 else rng.choice([[(0, 1.0)], [(0, 1.0), (2.5, .7)], [(0, 1.0), (1.5, .6)], [(0, 1.0), (3, .6)], [(.5, .9), (2.5, .7)]])
                for hb, hv in hits:
                    for i, n in enumerate([48 + (root - 48) % 12] + v):
                        add('keys', sc['keys'], ts + hb + i * .06 * hv + rng.uniform(-.01, .01), (l - hb) * .9 - i * .05, n + (12 if hb > 0 and i > 0 else 0), int((82 - 3 * i) * hv) + rng.randint(-5, 5))
            elif st == 'trap':
                k = rng.choice([i for i in range(len(GATES)) if i != last_gate]); last_gate = k
                for i, bt in enumerate(GATES[k]):
                    if s <= bt < s + l and (lb >= 1 or bt < 1):
                        for n in v: add('keys', sc['keys'], t + bt + rng.uniform(-.008, .008), .34, n, 96 - 10 * (i % 2) - 6 * (i > 2) + rng.randint(-4, 4))
            elif st == 'two':
                pat = rng.choice([((0, 1.3), (1.5, .4)), ((.5, .4), (1.5, 1.2), (3.5, .4)), ((0, .4), (.75, .9), (2.5, .4)), ((0, 1.0), (2.5, .4), (3.25, .4))])
                for bt, ln in pat:
                    if s <= bt < s + l:
                        for n in v: add('keys', sc['keys'], t + bt, ln, n, 88)
            else:
                pos = rng.choice([(0,), (0, 2.5), (0, 1.5), (0, 3.5), (.5, 2)])
                for bt in pos:
                    if s <= bt < s + l:
                        for n in v: add('stab', sc['stab'], t + bt, .4, n + 12, 104 - 8 * (bt > 0))
                if 'stab2' in sc and lb % 2 == 1:
                    for bt in rng.choice([(2.5, 3.25), (1.75, 3.5), (3, 3.5)]):
                        if s <= bt < s + l:
                            for n in v[1:]: add('stab', sc['stab2'], t + bt, .3, n + 12, 100)
            # arpeggio: a different pattern each bar (and each chord), resting now and then
            if lb >= (0 if st == 'cel' else 1) and not (lb == 3 and st == 'dub') and not (lb == 7 and rng.random() < .5):
                k = rng.choice([i for i in range(len(ARPS)) if i not in last_arp]); last_arp = [last_arp[1], k]; ar = ARPS[k]
                if rng.random() < .3: ar = ar[::-1]
                step = 4.0 / len(ar); sh = rng.choice([12, 12, 0, 24])
                for i, kk in enumerate(ar):
                    bt = i * step
                    if kk is None or not (s <= bt < s + l): continue
                    sw = SW if (len(ar) == 16 and i % 2) else 0
                    add('pluck', sc['pluck'], t + bt + sw, step * .85, ladder[min(kk, len(ladder) - 1)] + sh - (12 if sh == 24 and ladder[min(kk, len(ladder) - 1)] > 72 else 0),
                        72 + 20 * (i % max(1, len(ar) // 4) == 0) + rng.randint(-4, 4))
        v = prev; ladder = v + [x + 12 for x in v] + [v[0] + 24]; root, kind = chord_at(t)
        # twinkles, way up high (cel)
        if 'twk' in sc and lb >= 1:
            on = rng.sample(range(16), rng.randint(5, 10))
            for s_ in sorted(on): add('twinkle', sc['twk'], t + s_ * .25, .2, ladder[rng.randint(0, 4)] + 24 - (12 if rng.random() < .3 else 0), 58 + 18 * (s_ % 4 == 0))
        # bell answers (trap 2)
        if 'bell' in sc and lb in (3, 5, 7):
            add('double', sc['bell'], t + 2.5, 1.2, v[3] + 12, 84); add('double', sc['bell'], t + rng.choice([3.25, 3.5]), .7, v[rng.randint(1, 2)] + 12, 76)
        # chops
        if 'chop' in sc and lb >= 2:
            pat = CHOPS[rng.randint(0, len(CHOPS) - 1)][lb % 2]
            for j, bt in enumerate(pat): add('chop', sc['chop'], t + bt, .22, ladder[(2 + j + lb + rng.randint(0, 2)) % 5] + 12, 100)
        # answers (two-step)
        if 'answer' in sc and lb % 2 == 1:
            for bt, kk in rng.choice([((3.0, 3), (3.5, 1)), ((2.5, 2), (3.25, 3)), ((3.0, 1), (3.5, 2), (3.75, 3))]): add('run', sc['answer'], t + bt, .45, v[kk] + 12, 90)
        # drums by style (sampled kit, allowed)
        c = lb % 4
        if st == 'cel':
            if lb >= 2:
                for k in range(8): d('tick', t + k * .5 + (SW if k % 2 else 0), .8 if k % 2 == 0 else .5)
            if lb >= 4: d('snap', t + 2, .7)
            if lb >= 4 and sc.get('kickin'): d('softkick', t, .8); d('softkick', t + 2.5, .55)
        elif st == 'trap':
            d('sn_' + sc['sn'][0], t + 2, 1.0); d('clap_' + sc['sn'][1], t + 2, 1.0)
            if c == 3: d('sn_' + sc['sn'][0], t + 3.5, .5); d('sn_' + sc['sn'][0], t + 3.75, .7); d('ohat', t + 3.5, 1.0)
            roll = {0: (3.0, 3), 1: (1.5, 4), 2: (2.5, 6), 3: (3.0, 4)}[(c + si + lb // 4) % 4]
            for k in range(8):
                bt = k * .5
                if abs(bt - roll[0]) < .01:
                    for j in range(roll[1]): d('hat', t + bt + j * .5 / roll[1], .5 + .45 * j / roll[1])
                else: d('hat', t + bt, 1.0 if k % 2 == 0 else .62)
            if c % 2 == 1: d('tick', t + 1.75 + SW, .6); d('tick', t + 3.25 + SW, .5)
        elif st == 'dub':
            for k in KICKD[(c + si + lb // 4) % 4]: d('kick_bd_tek', t + k, 1.0); d('kick_bd_boom', t + k, .5); KICKS.append(t + k)
            for s_, g_ in (('drum_snare_hard', 1.0), ('elec_snare', .5), ('sn_dolf', .4)): d('sn_' + s_, t + 2, g_)
            d('clap_perc_snap', t + 2, .8)
            if c == 3: d('sn_drum_snare_hard', t + 3.5, .5); d('sn_drum_snare_hard', t + 3.75, .7)
            for k in range(8):
                if lb >= 2 or k % 2 == 0: d('hat', t + k * .5 + (SW if k % 2 else 0), .7 if k % 2 == 0 else .45)
            if c == 1: d('hat', t + 3.75, .5); d('ghost', t + 1.25 + SW, .5)
            if c == 3: d('ohat', t + 1.5, .7)
        elif st == 'two':
            d('kick_' + sc['kick'], t, 1.0); d('kick_' + sc['kick'], t + 2.5, .9); KICKS += [t, t + 2.5]
            if c % 2: d('kick_' + sc['kick'], t + 1.75 + SW, .6); KICKS.append(t + 1.75 + SW)
            for bt in (1, 3): d('sn_' + sc['sn'][0], t + bt, .95); d('clap_' + sc['sn'][1], t + bt, .8)
            for k in range(16):
                if k % 4 != 1 or c == 3: d('hat', t + k * .25 + (SW * 1.5 if k % 2 else 0), (.9, .4, .65, .4)[k % 4])
            d('ohat', t + 1.5, .7); d('ghost', t + 3.75, .5)
    # ---- bass ----------------------------------------------------------------------------------------------------------------------------------
    if st == 'cel': bass_light(si, sc['bass'], rng)
    elif st == 'two':
        bass_light(si, sc['bass'], rng, lo=36)
        autom('bass', sc['bass'][0], si, ['set 15.98 wob_rate 4', 'set 15.98 wob_filter 0.35', 'set 15.98 wob_morph 0.2', 'set 15.98 wob_grit 0.1',
                                          'set 23.98 wob_rate 5', 'set 23.98 wob_filter 0.45', 'set 23.98 wob_grit 0.2'])
    elif st == 'trap': bass_trap(si, sc, rng)
    else: bass_dub(si, sc, rng, stops)
    # ---- melody ----------------------------------------------------------------------------------------------------------------------------------
    plays = {'cel': list(range(SB)), 'trap': list(range(2, SB)), 'two': list(range(SB)), 'dub': [1, 3, 4, 5, 7]}[st]
    lo, hi = {'cel': (65, 84), 'trap': (67, 86), 'two': (67, 86), 'dub': (62, 81)}[st]
    if sc['lead'] == K('Neon Sync'): lo, hi = lo - 2, hi - 2
    _, fit = compose(si, sc['lead'], lo, hi, rng, plays, 100, sc.get('double'), 12 if sc.get('double') == K('FM Bell') else 0)
    fitall[0] += fit[0]; fitall[1] += fit[1]
    if 'soar' in sc: soar_line(si, sc['soar'], rng)
    if 'run' in sc:
        for lb in range(SB):
            if lb % 2 == 1 and rng.random() < .75 and not (lb == 7 and loud_next): run(sc['run'], t0 + lb * 4, rng.random() < .5, rng.choice([74, 77, 79, 81]), rng)
    # ---- the section's first beat and its last bars -----------------------------------------------------------------------------------------
    key = KEYS[si // 4]; ktop = 72 + (key - 72) % 12
    if st != 'cel': add('fx', K('Shimmer Hit'), t0, 4, ktop, 100)
    d('crash', t0, 1.0 if st != 'cel' else .5)
    if st == 'cel':
        if si > 0: add('fx', K('Downlifter') if si % 2 == 0 else K('Exhale Drop'), t0, 6, 60, 90)
        if sc.get('chimes'):
            r0, k0 = chord_at(t0); kl = [m for m in range(84, 110) if m % 12 in scale_pcs(r0, k0)]
            for j in range(9): add('twinkle', K('Glass Pluck'), t0 + .1 + j * .17, .5, kl[-1 - j] - 12, 66 - 3 * j)
    if st == 'dub': add('impact', K('Drop Impact'), t0, 6, 41 + (key - 41) % 12, 112); d('subdrop', t0, 1.0)
    if nxt:
        tl = t0 + (SB - 1) * 4; nr, nk = chord_at(tl + 4.0); nv = voice(nr, nk, prev)
        for n_ in nv[:3]: add('fx', K('Reverse Swell') if si % 2 == 0 else K('Inhale Swell'), tl + .5, 3.45, n_, 96)
        if loud_next:
            riser = K('Sky Riser') if si % 4 < 2 else K('Vapor Riser')
            add('fx', riser, t0 + (SB - 2) * 4, 8, 60 + (key - 60) % 12, 100)
            if riser == K('Sky Riser'): EXTRA[('fx',) + riser + (si,)] = ['ramp %d %d macro1 0 1' % ((SB - 2) * 4, SB * 4)]
            if st == 'cel' and nxt['st'] != 'two':
                k = 0.0
                while k < 8: d('roll', tl - 4 + k, .22 + .07 * k); k += 1.0 if k < 4 else .5 if k < 6 else .25 if k < 7.5 else .125
            elif st == 'cel': d('roll', tl + 3, .5); d('roll', tl + 3.5, .6); d('roll', tl + 3.75, .75)
            else:
                k = 2.0
                while k < 4: d('roll', tl + k, .45 + .14 * (k - 2)); k += .25 if k < 3 else .125

# ---- the last chord: D minor 9, left to ring ------------------------------------------------------------------------------------------------------
fin = voice(2, 'm9', prev)
for i, n in enumerate([50] + fin): add('keys', K('Silk Keys'), END + i * .07, 9, n, 84 - 3 * i)
for n in [50] + fin: add('pad', K('Heaven Pad'), END, 9, n, 74)
for j, n in enumerate(fin + [fin[0] + 12, fin[1] + 12]): add('twinkle', K('Moon Bell'), END + .5 + j * .5, .4, n + 24, 66 - 4 * j)
add('bass', B('Deep Ground'), END, 8, 38, 96); d('crash', END, .6)
# the written silences: notes that start inside one are dropped, notes that run into one are cut short; drum hits there are dropped
for k in list(EV):
    si = k[3]; base = si * SB * 4.0; keep = []
    for a, l, n, v in EV[k]:
        A = base + a
        if any(s0 <= A < s1 for s0, s1 in STOPW): continue
        cut = [s0 - A for s0, s1 in STOPW if A < s0 < A + l]
        keep.append((a, round(min([l] + cut), 4), n, v))
    EV[k] = keep
    if not keep: del EV[k]
for k in D: D[k] = sorted(h for h in D[k] if not any(a <= h[0] < b for a, b in STOPW))
KICKS = sorted(set(round(k, 4) for k in KICKS if not any(a <= k < b for a, b in STOPW)))
wp = [dict(at=si * SB * 4.0 + (bar - 1) * 4 + bt, len=ln, preset=pr, bus=bus) for si, bar, bt, ln, pr, bus in WPM]

os.makedirs('scores', exist_ok=True)
stems = {}
for k, notes in sorted(EV.items(), key=lambda kv: (kv[0][3], kv[0][0], str(kv[0][2]))):
    role, tool, pre, si = k; fn = 's%02d_%s_%s_%s' % (si, role, tool, str(pre).lower().replace(' ', ''))
    lines = ['bpm %d' % BPM, ('factory %d' % pre) if tool == 'cheep' else ('preset %s' % pre)] + (['param poly 1'] if tool == 'cheep' else []) + EXTRA.get(k, [])
    lines += ['note %.4f %.4f %d %d' % n for n in sorted(notes)] + ['length %d' % (SB * 4 + 14)]
    open('scores/%s.score' % fn, 'w').write('\n'.join(lines) + '\n')
    stems[fn] = dict(role=role, tool=tool, preset=pre, scene=si, notes=len(notes), lo=min(n[2] for n in notes), hi=max(n[2] for n in notes))
json.dump(dict(bpm=BPM, bars=NBARS, sb=SB, end=END, styles=[s['st'] for s in SC], kicks=KICKS, drums=D, stems=stems, wp=wp, stops=STOPW,
               chart=CHART), open('meta.json', 'w'))
print('\n'.join(chart))
print('%d stem files, %d notes, %d bars (%.1f s); %d Woodpecker moves (%d different presets), %d written silences' % (
    len(stems), sum(len(v) for v in EV.values()), NBARS, END * 60 / BPM, len(wp), len(set(w['preset'] for w in wp)), len(STOPW)))
print('melody: %d bars composed, all different; strong-beat and long notes on chord tones: %d of %d' % (len([s for s in SEEN if s[0] != 'iv']), fitall[0], fitall[1]))
tools = {}
for s in stems.values(): tools.setdefault(s['tool'], set()).add(str(s['preset']))
print('  '.join('%s %d sounds' % (t, len(v)) for t, v in sorted(tools.items())))
