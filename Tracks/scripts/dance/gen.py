# A four-part dance track, made only with the user's plug-ins (Magpipes, Kiwibird, Skweepy Cheep, Mockingbird, Bittern; Woodpecker for
# every stutter, stop and effect; Songbird turns the sung-style breakdown melody into MIDI for Mockingbird) plus the sampled drums.
# 126 BPM. Two chord progressions:
#   A  i - IV - V - i in A minor:   Am9 | D9 | E7b9 | Am9         (part 1 and part 2, and the outro)
#   B  ii - V - I in C major:      Dm9 | G13 | Cmaj9 | C6/9      (part 3 and part 4)
# Part 1 intro + build (16 bars), part 2 first drop (24), part 3 breakdown + build (16), part 4 second drop (24), then an 8-bar outro.
import json, random, itertools, os
BPM = 112; SB = 8; BPM_A = 100; HALF = 5   # slowed down: the first half (sections 1-5) at 100 BPM, the rest at 112
SW = 0.03; HSW = 0.09                        # HSW: the house shuffle on the 16ths
TOKS = [(.75, 2.75), (1.75, 3.25, 3.75), (.75, 2.25, 3.75), (1.75, 2.75)]
K = lambda n: ('kiwi', n); C = lambda i: ('cheep', i); B = lambda n: ('bass', n); M = lambda n: ('mag', n); H = lambda n: ('hyb', n)
CH = {'m9': ([0, 3, 7, 10, 14], [0, 2, 3, 5, 7, 9, 10]), '9': ([0, 4, 7, 10, 14], [0, 2, 4, 5, 7, 9, 10]),
      '7b9': ([0, 4, 7, 10, 13], [0, 1, 4, 5, 7, 8, 10]), '13': ([0, 4, 7, 10, 14, 21], [0, 2, 4, 5, 7, 9, 10]),
      'M9': ([0, 4, 7, 11, 14], [0, 2, 4, 5, 7, 9, 11]), '69': ([0, 4, 7, 9, 14], [0, 2, 4, 5, 7, 9, 11]),
      'm7b5': ([0, 3, 6, 10, 14], [0, 2, 3, 5, 6, 8, 10])}
VO = {'m9': [3, 10, 14, 7], '9': [4, 10, 14, 7], '7b9': [4, 10, 13, 7], '13': [4, 10, 14, 21], 'M9': [4, 11, 14, 7], '69': [4, 9, 14, 7], 'm7b5': [3, 10, 14, 6]}
SUF = {'m9': 'm9', '9': '9', '7b9': '7b9', '13': '13', 'M9': 'maj9', '69': '6/9', 'm7b5': 'm7b5'}
AVOID = {'m9': [], '9': [5], '7b9': [5], '13': [5], 'M9': [5], '69': [5], 'm7b5': []}
NAMES = ['C', 'Db', 'D', 'Eb', 'E', 'F', 'F#', 'G', 'Ab', 'A', 'Bb', 'B']
PROG = {'A': [(9, 'm9'), (2, '9'), (4, '7b9'), (9, 'm9')],                  # i - IV - V - i
        'B': [(11, 'm7b5'), (4, '7b9'), (9, 'm9'), (9, 'm9')],              # ii - V - i in A minor: darker than the major ii - V - I
        'C': [(4, '7b9')] * 5 + [(9, 'm9'), (4, '7b9'), (9, 'm9'), (4, '7b9'), (9, 'm9'), (11, '7b9'), (9, 'm9')]}   # the user's: V V V V V i V i V i II i

_OC = json.load(open('octaves.json'))
def octv(inst):
    tag = '%s_%s' % (inst[0], str(inst[1]).replace(' ', '_'))
    if inst == M('Lead'): return 0
    if tag not in _OC: raise SystemExit('no octave measurement for %s' % tag)
    return _OC[tag]

# ---- the sections --------------------------------------------------------------------------------------------------------------------------
SC = [dict(st='intro', pr='A', part=1), dict(st='build', pr='A', part=1),
      dict(st='drop', pr='A', part=2, bass='organ'), dict(st='drop', pr='A', part=2, bass='organ'), dict(st='drop', pr='A', part=2, bass='reese'),
      dict(st='break', pr='B', part=3), dict(st='break2', pr='B', part=3),
      dict(st='drop2', pr='C', part=4, bass='talk'), dict(st='drop2', pr='C', part=4, bass='growl'), dict(st='drop2', pr='C', part=4, bass='all'),
      dict(st='outro', pr='A', part=5)]
NS = len(SC); NBARS = NS * SB; END = NBARS * 4.0
CHART = []
runc = 0
for sc in SC:
    for b in range(SB):
        pr = PROG[sc['pr']]
        if sc['pr'] == 'C': r, k = pr[runc % len(pr)]; runc += 1
        else: r, k = pr[b % 4]
        CHART.append([(0.0, 4.0, r, k)])
def chord_at(beat):
    b = max(0, min(int(beat // 4), NBARS - 1)); return CHART[b][0][2], CHART[b][0][3]
def tones(root, kind): return {(root + t) % 12 for t in CH[kind][0]}
def strong_pcs(root, kind): return tones(root, kind) - {(root + a) % 12 for a in AVOID[kind]}
def scale_pcs(root, kind): return {(root + s) % 12 for s in CH[kind][1]}
def place(pc, lo): return lo + (pc - lo) % 12

EV = {}; D = {}; KICKS = []; EXTRA = {}; STOPW = []; BASSLOG = []
ONLY_MB = (7, 8)                                       # the part the user named (2:00-2:35 in v3): Magpipes, Bittern and the drum samples only
def add(role, inst, t, ln, note, vel):
    si_ = min(int(t / (SB * 4.0) + 1e-6), NS - 1)
    if si_ in ONLY_MB and inst[0] not in ('mag', 'bass'): raise SystemExit('only Magpipes and Bittern in sections 8-9, not %s' % (inst,))
    if role in ('bass', 'subd'): BASSLOG.append((t, ln, int(note), role))
    note = int(note) - 12 * octv(inst)
    si = min(int(t / (SB * 4.0) + 1e-6), NS - 1)
    EV.setdefault((role,) + inst + (si,), []).append((round(t - si * SB * 4.0, 4), round(max(ln, .05), 4), note, int(max(1, min(127, vel)))))
def d(k, t, g=1.0): D.setdefault(k, []).append((round(t, 4), round(g, 3)))
def autom(role, inst, si, lines): EXTRA.setdefault((role,) + inst + (si,), []).extend(lines)
def voice(root, kind, prev, lo=52, hi=73):
    pcs = [(root + t) % 12 for t in VO[kind]]; best = None
    for combo in itertools.product(*[[n for n in range(lo, hi + 1) if n % 12 == pc] for pc in pcs]):
        v = sorted(combo); gaps = [b - a for a, b in zip(v, v[1:])]
        if min(gaps) < 1 or v[-1] - v[0] > 16: continue
        cost = sum(abs(a - b) for a, b in zip(v, prev)) if prev else 4 * abs(sum(v) / 4.0 - 62)
        cost += 1.5 * sum(1 for g in gaps if g == 1) + (3 if gaps[0] <= 2 and v[0] < 60 else 0)
        if best is None or cost < best[0]: best = (cost, v)
    return best[1]

# ---- the melody: composed bar by bar from rhythm cells and the chords; no bar is ever repeated ------------------------------------------------
CELLS = {'drop': [([.75, .75, .5], 5), ([.5, .5, 1], 4), ([1.5, .5], 4), ([.75, 1.25], 3), ([-.5, .5, .5, .5], 3), ([.5, .25, .25, 1], 2), ([1, 1], 3), ([-.75, .75, .5], 3), ([.5, 1, .5], 3)],
         'vox': [([2], 5), ([1.5, .5], 5), ([1, 1], 4), ([.5, 1.5], 3), ([-1, 1], 3), ([1, .5, .5], 2), ([-.5, .5, 1], 2), ([.75, 1.25], 2)]}
ENDS = [([1.5, -.5], 4), ([1, -1], 4), ([.5, .5, -1], 3), ([1, .5, -.5], 3), ([.5, -1.5], 2), ([2], 2), ([-2], 1)]
SHAPES = ['arch', 'down', 'up', 'valley', 'wave', 'arch2']
def shape_at(sh, u):
    return {'arch': 1 - abs(2 * u - 1) * 1.6, 'arch2': 1 - abs(2 * u - .7) * 1.4, 'down': 1 - 1.6 * u, 'up': -.6 + 1.6 * u, 'valley': abs(2 * u - 1) * 1.4 - .5,
            'wave': .6 * __import__('math').sin(u * 6.28 * 1.25)}[sh]
SEEN = set(); RHY = {}; FIT = [0, 0]
def sig(notes, t0):
    r = tuple((round(a - t0, 3), round(l, 3)) for a, l, p in notes); iv = tuple(b[2] - a[2] for a, b in zip(notes, notes[1:])); return r, iv
def compose(si, role, lead, lo, hi, rng, plays, cells, vel=100, climb=0.5):
    t0 = si * SB * 4.0; prev = (lo + hi) // 2 + rng.randint(-3, 3); out = []
    for ph in range(0, SB, 2):
        bars = [b for b in (ph, ph + 1) if b in plays]
        if not bars: continue
        sh = rng.choice(SHAPES); centre = lo + (hi - lo) * min(.85, climb + rng.uniform(-.15, .15) + .05 * (ph // 2)); amp = rng.uniform(3, 7)
        for b in bars:
            answer = b == ph + 1 or len(bars) == 1
            for attempt in range(400):
                r = random.Random(rng.random())
                first = [c for c, w in cells]; wts = [w for c, w in cells]
                c1 = r.choices(first, wts)[0]
                c2 = r.choices([c for c, w in ENDS], [w for c, w in ENDS])[0] if answer else r.choices(first, wts)[0]
                rh = []; x = 0.0
                for dd in c1 + c2: rh.append((x, abs(dd), dd < 0)); x += abs(dd)
                notes = []; p = prev; tb = t0 + b * 4
                for a, l, rest in rh:
                    if rest: continue
                    at = tb + a; root, kind = chord_at(at); u = ((b - ph) * 4 + a) / 8.0
                    want = centre + amp * shape_at(sh, u)
                    strong = abs(a % 2) < 1e-6 or l >= 1
                    if strong:
                        cand = [q for q in range(lo, hi + 1) if q % 12 in strong_pcs(root, kind)]
                        q = min(cand, key=lambda q: abs(q - want) * .5 + abs(q - p) * .35 + (2.5 if q == p else 0) + (5 if abs(q - p) > 7 else 0) + r.uniform(0, 1.6))
                    else:
                        scl = sorted(scale_pcs(root, kind)); up = want >= p if r.random() < .8 else want < p
                        if r.random() < .15:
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
                for at, l, q in notes:
                    root, kind = chord_at(at); strong = abs((at - tb) % 2) < 1e-6 or l >= 1
                    if strong: FIT[1] += 1; FIT[0] += (q % 12) in tones(root, kind)
                    v = vel + (6 if l >= 1.5 else 0) - (0 if strong else 10) + rng.randint(-4, 4)
                    out.append((at, l * .96, q, v)); add(role, lead, at, l * .96, q, v)
                prev = notes[-1][2]
    return out

# ---- the Magpipes lead: the modern supersaw the user liked (soft saws, low resonance), its filter moving section by section ------------------
LEAD_HEAD = ['param o1_table 0', 'param o1_pos 0.66', 'param o1_mode 0', 'param o1_a 0', 'param o1_b 0.45', 'param o2_b 0.45', 'param m01_amt 0', 'param o1_oct -1',
             'param unison 7', 'param unidetune 0.3', 'param unispread 0.95',
             'param o2_on 1', 'param o2_table 0', 'param o2_pos 0.66', 'param o2_oct 0', 'param o2_fine 7', 'param o2_level 0.35',
             'param glide 40', 'param amp_attack 3', 'param amp_sustain 0.9', 'param amp_release 160', 'param m14_amt 0',
             'param fxX_type 3', 'param fxX_mix 0.12', 'param fxY_type 7', 'param fxY_mix 0.04', 'param fxZ_type 8', 'param fxZ_mix 0.12',
             'param insC_type 0',
             'param mod1_type 0', 'param mod1_attack 5', 'param mod1_decay 180', 'param mod1_sustain 0.2', 'param mod1_release 300',
             'param mod7_type 2', 'param mod7_shape 1', 'param mod7_retrig 0', 'param mod7_global 1',
             'param m11_src 2', 'param m11_dst 39', 'param m12_src 8', 'param m12_dst 39', 'param m13_src 8', 'param m13_dst 41',
             'param mod6_type 2', 'param mod6_shape 0', 'param mod6_retrig 0', 'param mod6_global 1', 'param mod6_sync 8',
             'param m09_src 7', 'param m09_dst 39', 'param m09_amt 0.03']
# (filter type, mode, envelope -> cutoff, slow LFO -> cutoff, LFO -> third control, LFO sync, cutoff Hz) - the set-ups heard from 2:20 on
LEAD_RECIPES = [(5, 0, 0.30, 0.50, 1.0, 3, 2400), (0, 0, 0.75, 0.00, 0.0, 3, 1700), (7, 0, 0.60, 0.56, 0.0, 4, 2000), (6, 0, 0.75, 0.00, 0.0, 3, 1800)]
def lead_sets(si, k):
    ft, fm, env, lfo, third, sync, cut = LEAD_RECIPES[k % len(LEAD_RECIPES)]
    return [('fil_on', 1), ('fil_type', ft), ('fil_mode', fm), ('fil_cutoff', cut), ('fil_res', 0.26), ('m11_amt', env), ('m12_amt', lfo), ('m13_amt', third), ('mod7_sync', sync)]

# ---- bass lines ------------------------------------------------------------------------------------------------------------------------------
DEEP = 31                                              # deep roots: 31-42 (49-92 Hz); the light register an octave up
ORGAN = [[(0, .5, 'r'), (.75, .25, 'r'), (1.5, .5, 'o'), (2.5, .5, 'r'), (3, .25, '7'), (3.5, .5, 'o')],
         [(0, .75, 'r'), (1, .5, 'o'), (1.75, .25, 'r'), (2.5, .5, 'r'), (3.25, .5, '5')],
         [(.5, .5, 'r'), (1.5, .5, 'r'), (2, .25, 'o'), (2.5, .5, 'r'), (3.5, .5, 'o')],
         [(0, .5, 'r'), (.5, .25, 'o'), (1.5, .75, 'r'), (2.5, .25, '5'), (2.75, .5, 'r'), (3.5, .5, '7')],
         [(0, 1, 'r'), (1.5, .5, 'o'), (2.5, .5, 'r'), (3, .5, '5'), (3.5, .25, 'o'), (3.75, .25, 'r')],
         [(.5, .5, 'r'), (1, .25, 'r'), (1.5, .5, 'o'), (2.5, .5, '5'), (3.5, .5, 'r')]]
def bn(sym, root, kind, lo):
    r = place(root, lo)
    if sym == 'r': return r
    if sym == 'o': return r + 12
    if sym == '5': return r + 7
    if sym == '7': return r + (10 if kind != 'M9' else 11)
    return r
DCELLS = [[(0, 1.0, 'G'), (1, .5, 'G'), (1.5, .5, 'Z'), (2, 1.5, 'G'), (3.5, .5, 'S')],
          [(0, .5, 'G'), (.5, .5, 'G'), (1, 1.0, 'S'), (2, .75, 'G'), (2.75, .75, 'Z'), (3.5, .5, 'G')],
          [(0, 2.0, 'G'), (2, .5, 'X'), (2.5, .5, 'G'), (3, 1.0, 'S')],
          [(0, 1.5, 'G'), (1.5, .5, 'Z'), (2, 1.0, 'G'), (3, .25, 'G'), (3.25, .25, 'G'), (3.5, .5, 'X')],
          [(0, .75, 'G'), (.75, .75, 'G'), (1.5, .5, 'S'), (2, 2.0, 'G')],
          [(0, .5, 'G'), (.5, .5, 'G'), (1, .5, 'X'), (1.5, .5, 'G'), (2, 1.0, 'Z'), (3, .5, 'G'), (3.5, .5, 'S')]]
WOB = [(2, .5, .2, .1), (4, .6, .3, .2), (3, .65, .35, .3), (4, .7, .4, .35), (5, .75, .5, .5), (2, .7, .45, .4), (6, .8, .55, .6), (5, .85, .6, .75)]
def eng(inst): return 'wt' if inst[1] in ('Bear Growl',) else 'an'
def bass_growl(si, growls, rng, stops):
    t0 = si * SB * 4.0; seq = rng.sample(range(len(DCELLS)), len(DCELLS)); seq = seq + seq[::-1]; auto = {g: (['param master 0.5'] if g[0] == 'bass' else []) for g in growls}   # Bittern's output turned down: the screech hits peak hard
    for b in range(SB):
        tb = t0 + b * 4; cell = DCELLS[seq[b]]; g = growls[(b // 2) % len(growls)]
        if g[0] == 'bass':
            rate, flt, mor, grit = WOB[(b + si) % len(WOB)]; rb = b * 4 - .02
            auto[g] += ['set %.3f wob_rate %d' % (rb, rate), 'set %.3f wob_filter %.2f' % (rb, flt), 'set %.3f wob_morph %.2f' % (rb, mor), 'set %.3f wob_grit %.2f' % (rb, grit)]
        for a, l, v in cell:
            at = tb + a
            if any(s0 <= at < s1 for s0, s1 in stops): continue
            l = min([l] + [s0 - at for s0, s1 in stops if s0 > at])
            root, kind = chord_at(at); q = place(root, DEEP)
            add('subd', B('Deep Ground'), at, l * .97, q, 104 if v == 'S' else 92)
            if v == 'S': continue
            if v == 'X' and g[0] == 'bass':
                e = eng(g); rel = at - t0
                auto[g] += ['set %.3f oct_shift 2' % (rel - .01), 'set %.3f %s_ron 1' % (rel - .01, e), 'set %.3f %s_rmix 0.55' % (rel - .01, e), 'set %.3f %s_res 0.85' % (rel - .01, e),
                            'set %.3f oct_shift 1' % (rel + l), 'set %.3f %s_ron 0' % (rel + l, e), 'set %.3f %s_res 0.3' % (rel + l, e)]
                add('growl', g, at, l * .95, q + 12, 112)
            else: add('growl', g, at, l * .95, q + (24 if v == 'Z' else 12), 110 if v == 'G' else 104)
    for g, lines in auto.items():
        if lines: autom('growl', g, si, lines)

ARPS = [[0, 1, 2, 3, 4, 3, 2, 1, 0, 1, 2, 3, 4, 5, 4, 2], [0, None, 2, None, 4, None, 2, 1, None, 2, None, 4, 5, None, 4, 2], [0, 2, 4, 2, 1, 3, 5, 3],
        [0, 2, 4, 0, 2, 4, 0, 3, 1, 3, 5, 1, 3, 5, 1, 4], [4, 3, 2, 1, 4, 3, 2, 0], [0, None, None, 3, None, None, 2, None, None, 4, None, None, 3, None, 1, None],
        [0, 1, 2, 4, None, 4, 2, 1, 0, 1, 2, 4, None, 5, 4, 2], [None, 2, 4, None, 2, 4, None, 1, None, 3, 5, None, 3, 5, None, 2]]
GATES = [[.5, 1.5, 2.5, 3.5], [.5, 1.5, 2.25, 3.5], [0, .75, 1.5, 2.5, 3.5], [.5, 1.25, 2.5, 3.25], [.5, 1.5, 2.5, 3, 3.5], [.75, 1.5, 2.75, 3.5]]
# ---- Woodpecker: every factory preset, used more and more as the track goes on (a few gentle moves at the start, crazy at the end) ----------
# moves: (section, bar 1-8, beat, beats long, factory preset, bus); stops: (bar 1-8, from beat, to beat), everything rests.
WPM = []; STOPS = {}
def stop(gbar, a, b): STOPS.setdefault(gbar // SB, []).append((gbar % SB + 1, a, b))
def move(gbar, bt, ln, pr, bus): WPM.append((gbar // SB, gbar % SB + 1, bt, ln, pr, bus))
ALLWP = ['Echo Throw', 'Half Bar Echo', 'Swing Gate', 'Pluck Gate', 'Dub Stutter', 'Shimmer Roll', 'Reverb Freeze', 'Wash Out', 'Dusty Loop', 'Old Sampler',
         'Worn Tape', 'Tremolo 16ths', 'Vibrato Wobble', 'Phase Roll', 'Wide Chop', 'Granular Smear', 'Chop 8ths', 'Trance Gate', 'Triplet Gate', 'Pump It',
         'Classic 16ths', 'Dotted Skip', 'Triplet Roll', 'Roll Up', 'Roll Down', 'Snare Roll', 'Riser Roll', 'Radio Cut', 'Telephone Stutter', 'Robot Hiccup',
         'Data Burst', 'Glitch Hop', 'Coin Flip', 'Broken CD', 'Jet Stutter', 'Scratch', 'Backspin', 'Pitch Ladder Up', 'Pitch Ladder Down', 'Ratchet',
         'Buzz Roll', 'Play the Keys', 'Hold to Stutter', 'Key Rolls', 'Bright Cut', 'Crunch Roll', 'Smash', 'Quick Stop', 'Stutter and Stop', 'Hold to Stop',
         'Tape Stop Bar', 'Drop Fall']                      # gentle to wild
_wpsrc = open('/home/user/Qr2/SkweepyCheep/Source/stut/StutPresets.h').read()
for p in ALLWP + ['Power Down']: assert '"%s"' % p in _wpsrc, p
NOT_DRUMS = {'Smash', 'Crunch Roll', 'Bright Cut', 'Old Sampler', 'Worn Tape', 'Dusty Loop', 'Radio Cut', 'Telephone Stutter'}   # these distort: never over the drums
KEEP = {15, 39, 47, 55, 56}                                # bars with their own endings, and the first bar of the second drop
qr = random.Random(5151); used = set()
for gbar in range(NS * SB):
    if gbar in KEEP: continue
    p = gbar / (NS * SB - 1.0); lb = gbar % SB
    lam = 0.06 + 2.6 * p ** 1.7                            # how many moves this bar, on average
    n = int(lam) + (1 if qr.random() < lam - int(lam) else 0)
    spots = [(3.0, .5), (3.5, .5), (2.5, .5), (1.5, .5), (2.0, 1.0), (3.0, 1.0), (1.0, 1.0), (.5, .5)]
    for bt, ln in qr.sample(spots, min(n, len(spots))):
        if lb == 0 and bt < 1: continue
        if p < 0.35: ln = min(ln, .5)
        k = int(round(p * (len(ALLWP) - 1) + qr.gauss(0, 7))); k = max(0, min(len(ALLWP) - 1, k))
        pr = ALLWP[k]; used.add(pr)
        bus = qr.choice(['bass', 'lead', 'music'] if pr in NOT_DRUMS else ['master', 'master', 'bass', 'lead', 'music'])
        move(gbar, bt, ln, pr, bus)
    if qr.random() < 0.12 + 0.55 * p and lb % 2 == 1:   # little stops: rare at first, more as it goes
        stop(gbar, qr.choice([3.5, 3.75]) if p < .6 else qr.choice([3.0, 3.5, 3.75]), 4.0)
    if p > .7 and lb % 4 in (1, 2) and qr.random() < p - .5: stop(gbar, qr.choice([1.75, 2.75]), None)   # quarter-beat holes near the end
missing = [p for p in ALLWP if p not in used]
late = [g for g in range(40, NS * SB) if g not in KEEP]
for i, pr in enumerate(missing):                           # every preset gets used at least once, near where its strength belongs
    g = late[min(len(late) - 1, int(len(late) * ALLWP.index(pr) / len(ALLWP)))] if ALLWP.index(pr) > 20 else 22 + 2 * i
    move(g, 2.5, .5, pr, 'bass' if pr in NOT_DRUMS else 'master')
for k in list(STOPS): STOPS[k] = [(b, a, (z if z is not None else a + .25)) for b, a, z in STOPS[k]]
# the endings kept from before: the build's half-beat stop; the first drop's Power Down; the second slow part's glitch and cut-out
stop(15, 3.5, 4.0); move(39, 0.0, 4.0, 'Power Down', 'master')
move(55, 0.0, 2.0, 'Glitch Hop', 'master'); move(55, 2.0, 1.0, 'Stutter and Stop', 'master'); stop(55, 3.0, 4.0)
for k in STOPS: STOPS[k] = sorted(set(STOPS[k]))

prev = None; chart = []
for si, sc in enumerate(SC):
    st = sc['st']; t0 = si * SB * 4.0; nxt = SC[si + 1] if si + 1 < NS else None; rng = random.Random(900 + si)
    stops = [(t0 + (bar - 1) * 4 + a, t0 + (bar - 1) * 4 + b) for bar, a, b in STOPS.get(si, [])]; STOPW += stops
    chart.append('part %d, section %2d %-6s  %s' % (sc['part'], si + 1, st, ' | '.join('%s%s' % (NAMES[c[0][2]], SUF[c[0][3]]) for c in CHART[si * SB:si * SB + 4])))
    lead_k = 0
    for lb in range(SB):
        t = t0 + lb * 4; root, kind = chord_at(t); v = voice(root, kind, prev); prev = v
        ladder = sorted(set([n for n in range(48, 100) if n % 12 in tones(root, kind)]))
        ladder = [n for n in ladder if n >= v[0]][:8]
        # ---- chords: pads and keys in the quiet parts, house stabs in the drops ----
        if st in ('intro', 'break', 'break2', 'outro'):
            for n in v: add('pad', M('Velvet'), t, 3.96, n, 70 if st != 'outro' or lb < 6 else 60)
        if st in ('intro', 'outro') and (lb >= 4 or st == 'outro'):           # a soft gospel organ under the pad
            for n in v: add('organ', C(54), t, 3.9, n, 52)
        if st == 'break' and lb >= 4:
            for n in v[:3]: add('organ', C(54), t, 3.9, n - 12 if n > 64 else n, 48)
        if st in ('break', 'break2', 'outro'):
            comp = rng.choice([[(0, 1.9), (2, 1.9)], [(0, 1.4), (1.5, 2.4)], [(0, 3.9)], [(-.5, 2.4), (2.5, 1.4)], [(0, .9), (1.5, 1.4), (3, .9)]])
            if lb == 0: comp = [(a, l) for a, l in comp if a >= 0] or [(0, 3.9)]
            for a, l in comp:
                for j, n in enumerate([place(root, 43)] + v): add('keys', C(54) if st == 'break2' else C(107), t + a + j * .012, l, n, (74 if st == 'break2' else 82) - 3 * j)
        if st in ('build', 'drop'):
            for a in GATES[(lb * 3 + si) % len(GATES)]:
                for n in v: add('stab', C(180), t + a, .22, n, 96 if a % 1 == .5 else 88)
        if st == 'drop2':                                     # organ stabs: Magpipes' Dirty Organ where only Magpipes and Bittern play, then Skweepy's M1 organ
            for a in GATES[(lb * 5 + si) % len(GATES)]:
                for n in v[:3]: add('stab', M('Dirty Organ') if si in ONLY_MB else C(180), t + a, .22, n + (0 if si in ONLY_MB else 12), 92)
        # ---- arpeggios and answers ----
        if st in ('intro', 'outro') or (st == 'drop2' and si >= 8):
            pat = ARPS[(lb + si * 3) % len(ARPS)]; step = 4.0 / len(pat); ai = M('Ripple') if si in ONLY_MB else H('Plucked Voice')
            for j, k in enumerate(pat):
                if k is None or k >= len(ladder): continue
                add('arp', ai, t + j * step + (SW if j % 2 else 0), step * .9, ladder[k] + (12 if st != 'outro' else 0), 78 + (12 if j % 4 == 0 else 0))
        if st == 'drop' and si >= 3 and lb % 2 == 1:
            for bt, kk in rng.choice([((3.0, 3), (3.5, 1)), ((2.5, 2), (3.25, 3)), ((3.0, 1), (3.5, 2), (3.75, 3))]):
                add('bell', M('Garage Bell'), t + bt, .45, v[min(kk, 3)] + 12, 90)
        if st == 'drop2' and lb % 2 == 1:
            for bt, kk in rng.choice([((2.5, 3), (3.0, 1), (3.5, 2)), ((3.0, 2), (3.5, 3)), ((2.75, 1), (3.25, 2), (3.5, 3))]):
                add('bell', M('Bell Tower') if si in ONLY_MB else K('Star Pluck'), t + bt, .4, v[min(kk, 3)] + 12, 88)
        if st == 'break' and lb >= 2:
            for s_ in sorted(rng.sample(range(8), rng.randint(2, 4))): add('twinkle', K('Moon Bell'), t + s_ * .5, .4, ladder[rng.randint(1, 5)] + 12, 60)
        # ---- drums (sampled kit) ----
        c = lb % 4
        if st == 'intro':
            if lb >= 2:
                for k in range(8): d('tick', t + k * .5 + (SW if k % 2 else 0), .8 if k % 2 == 0 else .5)
            if lb >= 4:
                d('softkick', t, .9); d('softkick', t + 2, .7); KICKS += [t, t + 2]
                for k in range(4): d('ohat', t + k + .5, .45)
        elif st in ('build', 'drop', 'drop2', 'outro') and not (st == 'outro' and lb >= 4):
            # a bouncy deep house beat with room in it: four on the floor, a soft extra kick that bounces, claps on 2 and 4, the open hat
            # on the offbeats, only a few 16th hats, and a trap hat roll at the end of every other bar
            for k in range(4): d('kick_bd_haus', t + k, 1.0); KICKS.append(t + k)
            if st != 'build':
                for k in (0, 2): d('kick_bd_tek', t + k, .3)
                if lb % 2 == 1: d('softkick', t + 3.5 + HSW, .55)              # the bounce
                elif lb % 4 == 2: d('softkick', t + 1.75 + HSW, .45)
            if st != 'build' or lb >= 2:
                for bt in (1, 3): d('clap_perc_snap', t + bt, 1.0); d('sn_sn_dolf', t + bt, .3)
            if st != 'build' or lb >= 4:
                for k in range(4): d('ohat', t + k + .5, (.7 if k % 2 else .55) if st != 'outro' else .45)
            if st in ('drop', 'drop2') or (st == 'build' and lb >= 2) or st == 'outro':
                for k in (1, 7, 9, 15) if lb % 2 == 0 else (3, 7, 11):          # sparse swung 16ths
                    d('hat', t + k * .25 + (HSW if k % 2 else 0), .45 if k % 4 == 3 else .35)
            if st in ('drop', 'drop2'):
                if lb % 2 == 1:                                                  # trap hat roll: 16th triplets, then 32nds
                    rl = [3.0 + i / 6.0 for i in range(6)] if (lb // 2) % 2 == 0 else [3.0 + i / 6.0 for i in range(3)] + [3.5 + i / 8.0 for i in range(4)]
                    for i, h in enumerate(rl): d('hat', t + h, .25 + .05 * i)
                if lb % 2 == 0:
                    for bt in TOKS[(lb + si) % len(TOKS)]: d('snap', t + bt + (HSW if (bt * 4) % 2 else 0), .55)
                if lb % 4 == 3: d('ghost', t + 3.75 + HSW, .6)
                if lb % 4 == 0: d('subdrop', t, .55)                             # the 808 under the first bar of each four
                if lb == SB - 1:
                    for k in range(4): d('sn_elec_snare', t + 3 + k * .25, .4 + .12 * k)
            if st == 'build' and lb >= 6:
                step = .5 if lb == 6 else .25; k = 0.0
                while k < 4: d('roll', t + k, .35 + .1 * (k / 4) + (.2 if lb == 7 else 0)); k += step if not (lb == 7 and k >= 2) else .125
        elif st == 'break' and lb >= 4:
            for k in range(8): d('tick', t + k * .5 + (SW if k % 2 else 0), .6 if k % 2 == 0 else .35)
        elif st == 'break2':
            if lb < 7:
                for k in range(8): d('tick', t + k * .5 + (SW if k % 2 else 0), .6 if k % 2 == 0 else .35)
            else:                                                        # the last bar: hits for Woodpecker to stutter, then the cut-out
                for k in range(6): d('kick_bd_haus', t + k * .5, .8); d('clap_perc_snap', t + k * .5 + .25, .5)
        # ---- bass ----
        if st == 'intro' and lb >= 4: add('bass', B('Deep Ground'), t, 3.9, place(root, DEEP), 100)
        if st in ('break', 'outro') and not (st == 'outro' and lb >= 6): add('bass', B('Deep Ground'), t, 3.9, place(root, DEEP), 98)
        if st == 'break2': add('bass', B('Deep Ground'), t, 3.9, place(root, DEEP), 98)
        if st == 'build':
            for k in range(4): add('bass', B('Motown Round'), t + k + .5, .42, place(root, 36) + (12 if (k + lb) % 3 == 2 else 0), 100)
        if st == 'drop' and sc['bass'] == 'organ':
            pat = ORGAN[(lb * 5 + si) % len(ORGAN)]
            for a, l, s_ in pat:
                add('bass', M('Ninety One'), t + a, l * .92, bn(s_, root, kind, 33), 104 if a in (0, .5) else 94)
                add('subd', B('Deep Ground'), t + a, l * .92, place(root, DEEP), 100)
    if st == 'drop' and sc['bass'] == 'reese': bass_growl(si, [B('Classic Reese'), M('Ninety One')], rng, stops)
    if st == 'drop2':
        g = {'talk': [M('Yapper')], 'growl': [M('Beast'), B('Bear Growl')], 'all': [M('Yapper'), B('Bear Growl'), M('Beast'), B('Classic Reese')]}[sc['bass']]
        bass_growl(si, g, rng, stops)
    # ---- melody ----
    if st in ('drop', 'drop2'):
        lo, hi = (67, 86) if st == 'drop' else (69, 88)
        plays = list(range(SB)) if si not in (2, 7) else list(range(1, SB))
        compose(si, 'lead', M('Lead'), lo, hi, rng, plays, CELLS['drop'], 100, climb=.35 + .1 * (si % 3))
        autom('lead', M('Lead'), si, ['set %.3f %s %s' % (b * 4 - .02 if b else 0, k_, v_) for b in range(0, SB, 2) for k_, v_ in lead_sets(si, b // 2 + si)])
    if st in ('break', 'break2'):
        compose(si, 'vox', K('Vocal Lead'), 64, 81, rng, list(range(SB)) if st == 'break' else list(range(7)), CELLS['vox'], 96, climb=.4 if st == 'break' else .6)
    # ---- the first beat of a section and its last bars ----
    if st in ('drop', 'drop2') and (si == 0 or SC[si - 1]['st'] not in ('drop', 'drop2')):
        add('fx', M('Abduction') if si in ONLY_MB else K('Shimmer Hit'), t0, 4, 72 + (chord_at(t0)[0] - 72) % 12, 100); d('subdrop', t0, 1.0); d('crash', t0, 1.0)
    elif st in ('drop', 'drop2', 'build'): d('crash', t0, .7)
    if nxt and nxt['st'] in ('break', 'outro'): add('fx', K('Downlifter'), t0 + (SB - 1) * 4, 8, 60, 92)
    if st == 'build': add('fx', M('Riser'), t0 + (SB - 2) * 4, 7.5, 60, 100)

# ---- the plug-ins' own controls, moving: macros, filters, morphs, LFOs and the mod wheel ------------------------------------------------------
def ramp(role, inst, si, b0, b1, pid, v0, v1, curve=1.0):
    if inst[0] == 'cheep':                               # Skweepy's score reader has no ramp: a set every 16th
        n = max(1, int((b1 - b0) * 4)); autom(role, inst, si, ['set %.3f %s %.4f' % (b0 + (b1 - b0) * i / n, pid, v0 + (v1 - v0) * (i / n) ** curve) for i in range(n + 1)])
    else: autom(role, inst, si, ['ramp %.3f %.3f %s %.4f %.4f' % (b0, b1, pid, v0, v1)])
for si, sc in enumerate(SC):
    st = sc['st']; L = SB * 4.0; r = random.Random(77 + si)
    if st in ('intro', 'break', 'break2', 'outro'):          # the pad's macros open across the section (closing again in the outro)
        up = st != 'outro'
        ramp('pad', M('Velvet'), si, 0, L, 'macro1', 0.0 if up else .9, .9 if up else 0.0); ramp('pad', M('Velvet'), si, 8, L, 'macro2', 0.0, .6 if up else .2)
    if st in ('intro', 'outro'):                              # Mockingbird morphs the arpeggio from sound A to sound B and back
        ramp('arp', H('Plucked Voice'), si, 0, L, 'cyc_mix', 0.0 if st == 'intro' else 1.0, 1.0 if st == 'intro' else 0.0)
    if st == 'drop2' and si >= 8: ramp('arp', H('Plucked Voice'), si, 0, L, 'cyc_mix', .2, .9)
    if st == 'build':                                         # the classic house filter opening on the organ stabs, and Bittern's movement growing
        ramp('stab', C(180), si, 0, L, 'cutoff', 500, 7000, 2.0); ramp('stab', C(180), si, 0, L, 'resonance', .15, .45)
        ramp('bass', B('Motown Round'), si, 0, L, 'mod_depth', .3, 1.0)
        ramp('fx', M('Riser'), si, 24, L, 'macro1', 0, 1); ramp('fx', M('Riser'), si, 24, L, 'macro2', 0, 1)
    if st == 'drop':
        for q in range(0, SB, 2):                             # organ stabs breathe open and shut every two bars; the organ bass's macros sweep
            ramp('stab', C(180), si, q * 4, q * 4 + 4, 'cutoff', 2200, 6500, 1.5); ramp('stab', C(180), si, q * 4 + 4, q * 4 + 8, 'cutoff', 6500, 2200, .7)
        if sc['bass'] == 'organ':
            for q in range(0, SB, 4):
                ramp('bass', M('Ninety One'), si, q * 4, q * 4 + 14, 'macro1', .1, .8); ramp('bass', M('Ninety One'), si, q * 4 + 14, q * 4 + 16, 'macro1', .8, .1)
            ramp('bass', M('Ninety One'), si, 0, L, 'macro2', .2, .7)
        if si >= 3: ramp('bell', M('Garage Bell'), si, 0, L, 'macro1', .2, .9)
    if st == 'drop2':
        for q in range(0, SB, 2):
            if si in ONLY_MB: ramp('stab', M('Dirty Organ'), si, q * 4, q * 4 + 8, 'macro1', .1 + .1 * (q % 4), .9)
            else: ramp('stab', C(180), si, q * 4, q * 4 + 8, 'cutoff', 1500 + 400 * (q % 4), 6500, 1.5)
        for g in ([M('Yapper')] if sc['bass'] == 'talk' else [M('Beast')] if sc['bass'] == 'growl' else [M('Yapper'), M('Beast')]):
            for q in range(0, SB, 2):                         # the talking and growling basses' macros move every two bars, each time a new shape
                a0, a1 = r.choice([(0, .9), (.9, .1), (.2, .7), (.6, 1.0)]); ramp('growl', g, si, q * 4, q * 4 + 8, 'macro1', a0, a1)
                ramp('growl', g, si, q * 4, q * 4 + 8, 'macro3', r.uniform(0, .4), r.uniform(.4, .9))
        if si in ONLY_MB: ramp('bell', M('Bell Tower'), si, 0, L, 'macro1', .2, .9)
        else: ramp('bell', K('Star Pluck'), si, 0, L, 'f1_cut', 1500, 7000)
    if st in ('break', 'break2'):                             # the singing lead's vowel LFO speeds up; the Rhodes gets the mod wheel; Songbird's organ double morphs
        ramp('vox', K('Vocal Lead'), si, 0, L, 'lfo1_rate', .3 if st == 'break' else .9, .9 if st == 'break' else 2.2)
        autom('keys', C(107), si, ['cc %.3f 1 %d' % (b, int(40 + 40 * __import__('math').sin(b / 8.0))) for b in range(0, int(L), 2)])
        ramp('double', H('Singing Organ'), si, 0, L, 'cyc_mix', .1 if st == 'break' else .6, .6 if st == 'break' else 1.0)
        ramp('double', H('Singing Organ'), si, 0, L, 'vibrato', .1, .5)

# ---- every 30 seconds or so: bells, woodblock, pan drum, a gritty bass and a growl, soft, in unison with the bass line (4 bars each) ----------
SPOTS = [8, 20, 32, 44, 56, 70, 82]
UNI = []
for g0 in SPOTS:
    a, b = g0 * 4.0, g0 * 4.0 + 16.0; si = int(a // (SB * 4))
    src = [n for n in BASSLOG if a <= n[0] < b and n[3] == 'bass'] or [n for n in BASSLOG if a <= n[0] < b and n[3] == 'subd']
    seen_t = set(); mb = si in ONLY_MB
    for t, ln, note, role in sorted(src):
        if round(t, 3) in seen_t: continue
        seen_t.add(round(t, 3)); low = note
        while low < 33: low += 12
        while low > 45: low -= 12
        add('ubell', M('Bell Tower') if mb else K('Moon Bell'), t, min(ln, 1.5), low + 36, 62)
        add('pan', M('Tin Donk') if mb else C(69), t, min(ln, 1.0), low + 24, 72)
        add('wood', M('Knock') if mb else C(162), t, .2, low + 36, 70)
        if ln >= 1.5:                                         # long bass notes: the woodblock keeps an offbeat pulse going
            k = .5
            while k < ln - .2: add('wood', M('Knock') if mb else C(162), t + k + HSW, .15, low + 43, 52); k += 1.0
        add('grit', B('Gritty Reese'), t, ln * .95, low + 12, 84)
        add('ugrowl', M('Snarl'), t, ln * .95, low + 12, 80)
    UNI.append((g0 + 1, len(seen_t)))

# ---- the plug-ins' own effects, deeper as the track goes on; Magpipes detuned now and then -----------------------------------------------------
def fx_head(role, inst, si):
    f = 0.35 + 0.65 * si / (NS - 1.0); tool = inst[0]
    if tool == 'mag' and role != 'lead':
        ty = {'pad': 6, 'stab': 5, 'bell': 8, 'ubell': 8, 'growl': 3, 'ugrowl': 3, 'bass': 5, 'arp': 8, 'pan': 8, 'wood': 8}.get(role)
        return ['param fxZ_type %d' % ty, 'param fxZ_mix %.2f' % ((.45 if ty in (5, 3, 6) else .3) * f)] if ty else []
    if tool == 'cheep':
        out = ['param delayOn 1', 'param delayTime %d' % int(60000 / (BPM_A if si < HALF else BPM) * .75), 'param delayFeedback 0.3', 'param delayMix %.2f' % (.22 * f)]
        if role in ('stab', 'organ', 'keys'): out += ['param flangerOn 1', 'param flangerRate 0.2', 'param flangerMix %.2f' % (.35 * f)]
        return out + ['param reverb %.2f' % (.08 * f)]
    if tool == 'kiwi':
        return ['param chorus_on 1', 'param chorus_mix %.2f' % (.35 * f), 'param phaser_on 1', 'param phaser_mix %.2f' % (.3 * f),
                'param delay_on 1', 'param delay_mix %.2f' % (.2 * f)]
    if tool == 'bass' and inst[1] in ('Gritty Reese', 'Bear Growl', 'Classic Reese'):
        return ['param an_don 1', 'param an_dmix %.2f' % (.5 * f), 'param wt_don 1', 'param wt_dmix %.2f' % (.5 * f)]
    return []
dr_ = random.Random(31337)
for k in list(EV):
    role, tool, pre, si = k
    if tool != 'mag': continue
    L = SB * 4.0; n = 1 + (1 if dr_.random() < si / (NS - 1.0) else 0)
    for i in range(n):                                         # now and then: oscillator 1 drifts off pitch and back; the unison spreads wider
        b0 = dr_.choice([4.0, 12.0, 20.0]) + i * 8 if n > 1 else dr_.choice([4.0, 12.0, 20.0]); cents = dr_.choice([-1, 1]) * dr_.uniform(12, 30)
        autom(role, (tool, pre), si, ['ramp %.2f %.2f o1_fine 0 %.1f' % (b0, b0 + 1.5, cents), 'ramp %.2f %.2f o1_fine %.1f 0' % (b0 + 6, b0 + 8, cents),
                                      'ramp %.2f %.2f unidetune %.2f 0.85' % (b0, b0 + 1.5, .3 if role == 'lead' else .25), 'ramp %.2f %.2f unidetune 0.85 %.2f' % (b0 + 6, b0 + 8, .3 if role == 'lead' else .25)])

# ---- the last chord: A minor 9, left to ring -------------------------------------------------------------------------------------------------
fin = voice(9, 'm9', prev)
for i, n in enumerate([45] + fin): add('keys', C(107), END - 32 + 28 + i * .07, 8, n, 84 - 3 * i)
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
for f in os.listdir('scores'): os.remove(os.path.join('scores', f))
stems = {}
for k, notes in sorted(EV.items(), key=lambda kv: (kv[0][3], kv[0][0], str(kv[0][2]))):
    role, tool, pre, si = k; fn = 's%02d_%s_%s_%s' % (si, role, tool, str(pre).lower().replace(' ', ''))
    if tool == 'cheep': head = ['factory %d' % pre, 'param poly 1']
    elif (tool, pre) == M('Lead'): head = ['preset Laser'] + LEAD_HEAD
    else: head = ['preset %s' % pre]
    lines = ['bpm %d' % (BPM_A if si < HALF else BPM)] + head + fx_head(role, (tool, pre), si) + EXTRA.get(k, [])
    lines += ['note %.4f %.4f %d %d' % n for n in sorted(notes)] + ['length %d' % (SB * 4 + 14)]
    open('scores/%s.score' % fn, 'w').write('\n'.join(lines) + '\n')
    stems[fn] = dict(role=role, tool=tool, preset=pre, scene=si, notes=len(notes), lo=min(n[2] for n in notes), hi=max(n[2] for n in notes))
json.dump(dict(bpm=BPM, bpm_a=BPM_A, half=HALF, bars=NBARS, sb=SB, end=END, styles=[s['st'] for s in SC], parts=[s['part'] for s in SC], kicks=KICKS, drums=D, stems=stems, wp=wp,
               stops=STOPW, chart=CHART), open('meta.json', 'w'))
print('\n'.join(chart))
print('%d stem files, %d notes, %d bars (%.1f s); %d Woodpecker moves, %d written silences' % (
    len(stems), sum(len(v) for v in EV.values()), NBARS, HALF * SB * 4 * 60 / BPM_A + (NS - HALF) * SB * 4 * 60 / BPM, len(wp), len(STOPW)))
for qn, (a, z) in enumerate(((0, 22), (22, 44), (44, 66), (66, 88))): print('quarter %d (bars %d-%d): %d Woodpecker moves, %d stops' % (qn + 1, a + 1, z, sum(1 for w in wp if a * 4 <= w['at'] < z * 4), sum(1 for x0, x1 in STOPW if a * 4 <= x0 < z * 4)))
print('unison spots (bar, bass notes):', UNI)
print('melody: %d bars composed, all different; strong-beat and long notes on chord tones: %d of %d' % (len([s for s in SEEN if s[0] != 'iv']), FIT[0], FIT[1]))
tools = {}
for s in stems.values(): tools.setdefault(s['tool'], set()).add(str(s['preset']))
print('  '.join('%s: %s' % (t, ', '.join(sorted(v))) for t, v in sorted(tools.items())))
