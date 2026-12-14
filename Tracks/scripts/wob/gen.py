# Six styles, about 28 s each, every one with its own chord progression, melody and tempo where the style needs it.
# Trap + dubstep + jazz fusion at 140 BPM in F minor, on all three synths. Every part is a LAYER of synths, and the layer sets
# rotate every two bars (3.4 s). Stem names: s_ Skweepy, k_ Kiwibird, b_ Bittern; the part after the first two underscores is the role.
import json, random
random.seed(4410)
TR = 2                                                     # the whole track a tone up from the last one: G minor
BPM = 140
TEMPO = [(0, 140.0), (192, 128.0), (256, 174.0), (336, 140.0)]
SEC = [('trapCel', 0, 16), ('dropDub', 16, 32), ('breakJazz', 32, 48), ('edm', 48, 64), ('dnb', 64, 84), ('trapFin', 84, 100), ('outro', 100, 102)]
BARS = 102; LEN = BARS * 4 + 8
def secs(beat):
    t = 0.0
    for i, (b0, bpm) in enumerate(TEMPO):
        b1 = TEMPO[i + 1][0] if i + 1 < len(TEMPO) else 1e9
        if beat <= b0: break
        t += (min(beat, b1) - b0) * 60.0 / bpm
    return t
def sec(b):
    for n, a, z in SEC:
        if a <= b < z: return n, b - a, z - a
FAE = [5, 7, 8, 10, 0, 1, 3]; C7S = [0, 1, 4, 5, 7, 8, 10]; BBM = [10, 0, 2, 3, 5, 7, 9]; G7A = [7, 8, 10, 11, 1, 3, 5]; AMI = [9, 11, 0, 2, 4, 5, 7]
DMI = [2, 4, 5, 7, 9, 10, 0]; A7S = [9, 10, 1, 2, 4, 5, 7]; CMI = [0, 2, 3, 5, 7, 8, 10]
C1 = [(41, [56, 60, 63, 67], FAE), (49, [56, 60, 61, 65], FAE), (44, [55, 60, 63, 68], FAE), (51, [55, 58, 60, 65], FAE)]            # Fm9  Dbmaj7  Abmaj7  Eb6/9
C2 = [(41, [53, 56, 60, 65], FAE), (41, [53, 56, 60, 63], FAE), (49, [53, 56, 61, 65], FAE), (48, [52, 55, 58, 60], C7S)]            # Fm  Fm7  Db  C7
C3 = [(48, [58, 62, 63, 67], BBM), (41, [57, 62, 63, 67], BBM), (46, [57, 60, 62, 65], BBM), (43, [59, 63, 65, 70], G7A)]            # Cm9  F13  Bbmaj9  G7#9
C4 = [(45, [57, 60, 64, 69], AMI), (41, [57, 60, 65, 69], AMI), (48, [55, 60, 64, 67], AMI), (43, [55, 59, 62, 67], AMI)]            # Am  F  C  G
C5 = [(50, [57, 60, 64, 65], DMI), (46, [57, 58, 62, 65], DMI), (43, [58, 60, 62, 65], DMI), (45, [55, 61, 64, 69], A7S)]            # Dm9  Bbmaj7  Gm11  A7
C6 = [(41, [56, 60, 63, 67], CMI), (46, [56, 60, 62, 67], CMI), (51, [55, 58, 62, 65], CMI), (44, [55, 60, 63, 67], CMI),
      (50, [53, 56, 60, 65], CMI), (43, [53, 59, 63, 68], G7A), (48, [58, 62, 63, 67], CMI), (48, [58, 62, 63, 67], CMI)]            # Fm9 Bb13 Ebmaj9 Abmaj7 Dm7b5 G7alt Cm9
def chord(s, k):
    r, v, sc = chord0 (s, k)
    return (r + TR, [x + TR for x in v], [(x + TR) % 12 for x in sc])
def chord0(s, k):
    if s == 'trapCel': return C1[(k // 2) % 4]
    if s == 'dropDub': return C2[(k // 2) % 4]
    if s == 'breakJazz': return C3[k % 4]
    if s == 'edm': return C4[(k // 2) % 4]
    if s == 'dnb': return C5[(k // 2) % 4] if k < 16 else C5[k - 16]
    if s == 'trapFin': return C6[k % 8]
    return C6[6]
# the fusion changes, eight bars round: (bass root, rootless voicing, scale the lead runs on)
AEO = [5, 7, 8, 10, 0, 1, 3]; C7S = [0, 1, 4, 5, 7, 8, 10]
# ii-V-i in F minor, then ii-V-I in A flat major; each "one" rings for two bars
S = {}; HEAD = {}; EXTRA = {}; ROLE = {}
def stem(syn, role, name): return '%s_%s_%s' % (syn, role, name.lower().replace(' ', '').replace('.', '').replace('-', ''))
def add(st, *n): S.setdefault(st, []).append(n)
def extra(st, line): EXTRA.setdefault(st, []).append(line)
# ---------------------------------------------------------------- grid envelopes (Skweepy): "1;sync;sustain;loop;time:level:curve,..."
def env(points, sync=1, loop=True):
    return '1;%d;%d;%d;%s' % (sync, len(points) - 1 if loop else -1, 0 if loop else -1, ','.join('%.4f:%.3f:%.2f' % (p + (0,))[:3] if len(p) == 2 else '%.4f:%.3f:%.2f' % p for p in points))
def steps(levels, step=.25):
    pts = []
    for i, l in enumerate(levels): pts += [(i * step, l), (i * step + step - .005, l)]
    return env(pts)
def gates(hits, total, hold=.8):
    pts = []
    for i, h in enumerate(hits):
        nxt = hits[i + 1] if i + 1 < len(hits) else total
        pts += [(h, 1.0), (h + (nxt - h) * hold, 1.0), (h + (nxt - h) * hold + .01, 0.0)]
        if nxt - (h + (nxt - h) * hold + .01) > .02: pts.append((nxt - .005, 0.0))
    return env(pts)
E = dict(stut16=env([(0, 1), (.12, 1), (.125, 0), (.25, 0)]),
         tres=gates([0, .75, 1.5], 2.0, .7),                                   # 3-3-2
         accel=env(sum([[(h, 1.0, .5), (n - .01, 0.0)] for h, n in zip([0, 1, 2, 3, 4, 4.5, 5, 5.5] + [6 + i * .25 for i in range(8)],
                                                                            [1, 2, 3, 4, 4.5, 5, 5.5, 6] + [6.25 + i * .25 for i in range(8)])], []), loop=False),
         ramp8=env([(0, 0), (8, 1, -.3)], loop=False),
         seqA=steps([.1, .9, .35, 1, .0, .6, .8, .25]), seqB=steps([1, .2, .7, .1, .9, .4, .0, .6]),
         yoi=env([(0, 0), (.5, 1, -.5), (1, 0, .5)]), trip=env([(0, 0), (.16667, 1), (.33333, 0)]),
         sawq=env([(0, 1), (.99, 0, .4)]), saw16=env([(0, 1), (.24, 0, .3)]),
         zap=env([(0, 1), (.07, 0, .6)], sync=0, loop=False), scoop=env([(0, 1), (.05, 0, .5)], sync=0, loop=False))
SK = {'gate': (203, ['gain -13'], []),
      'tres': (203, ['gain -13', 'osc2Env2Amount 0.6', 'drive 0.6', 'grit 0.3'], ['2 1 tres', '3 1 stut16']),
      'rise': (203, ['gain -13', 'osc2Env3Target 3', 'osc2Env3Amount 0.5', 'osc3Env3Target 3', 'osc3Env3Amount 0.5', 'osc2Env2Amount 0.6', 'resonance 0.5'],
               ['2 1 accel', '3 1 accel', '2 3 ramp8', '3 3 ramp8', '2 2 ramp8']),
      'scream': (203, ['gain -10', 'poly 0', 'osc2Env1Target 1', 'osc2Env1Amount 0.7', 'osc2Env2Target 3', 'osc2Env2Amount 0.12', 'osc2Env3Target 5',
                       'osc2Env3Amount 0.5', 'cutoff 600', 'resonance 0.55', 'drive 0.8', 'grit 0.5', 'delayMix 0.15'], ['2 1 seqA', '2 2 scoop', '2 3 saw16', '3 1 stut16']),
      'seq': (204, ['osc1Env1Amount 0.9', 'osc1Env2Amount 0.6', 'osc1Env3Target 2', 'osc1Env3Amount 0.4', 'grit 0.5', 'drive 0.7'], ['1 1 seqA', '1 2 seqB', '1 3 yoi']),
      'yoi': (204, ['osc1Table 4', 'osc1Env1Amount 0.9', 'osc1Env2Amount 0.65', 'osc1Env3Target 3', 'osc1Env3Amount -0.03', 'grit 0.35'], ['1 1 yoi', '1 2 yoi', '1 3 yoi']),
      'trip': (204, ['osc1Table 10', 'osc1Env2Amount 0.6', 'osc1Env3Target 5', 'osc1Env3Amount 0.45', 'grit 0.4', 'drive 0.6'], ['1 1 trip', '1 2 sawq', '1 3 seqB']),
      'rise2': (205, ['osc1Env1Amount -0.5', 'osc2Env1Amount -0.5', 'osc1Env3Amount 0.7', 'osc2Env3Amount 0.6', 'grit 0.5', 'drive 0.7'], ['1 3 saw16', '2 3 saw16']),
      'growl': (205, [], []),
      'zap': (205, ['osc1Env1Amount 1', 'osc2Env1Amount 1', 'osc1Env3Amount 0', 'osc2Env3Amount 0', 'ampRelease 50', 'octave 0'], ['1 1 zap', '2 1 zap'])}
def S_(role, what):                        # a Skweepy stem: one of the envelope patches above (a name) or a factory preset (a number)
    if isinstance(what, int):
        st = 's_%s_f%d' % (role, what); HEAD[st] = 'factory %d' % what + ('\nparam gain -15' if role in ('keys', 'pad') else '')
    else:
        f, params, envs = SK[what]; st = 's_%s_%s' % (role, what)
        HEAD[st] = '\n'.join(['factory %d' % f] + ['param ' + p for p in params] + ['env %s %s %s' % (e.split()[0], e.split()[1], E[e.split()[2]]) for e in envs])
    ROLE[st] = role; return st
def K_(role, preset, more=()):
    st = stem('k', role, preset); HEAD[st] = '\n'.join(['preset ' + preset, 'param bend 12'] + ['param ' + m for m in more]); ROLE[st] = role; return st
BIT = {'wob': ['preset Big Wobble', 'an_sub 0', 'wob_rate 4', 'wob_filter 0.8', 'wob_morph 0.55', 'wob_grit 0.12', 'glide 45'],
       'chew': ['preset Growl Chew', 'wt_sub 0', 'wob_rate 6', 'wob_filter 0.75', 'wob_morph 0.7', 'wob_grit 0.14', 'glide 45'],
       'fyoi': ['preset FM Yoi', 'fm_sub 0', 'wob_rate 4', 'wob_filter 0.55', 'wob_morph 0.8', 'wob_grit 0.12', 'glide 45'],
       'talk': ['preset Talking Wobble', 'wt_sub 0', 'wob_rate 4', 'wob_filter 0.45', 'wob_morph 0.9', 'wob_grit 0.1', 'glide 45'],
       'tide': ['preset Reese Tide', 'an_sub 0', 'wob_rate 2', 'wob_filter 0.8', 'wob_morph 0.3', 'wob_grit 0.1', 'glide 45'],
       'sub': ['preset Moog Low', 'an_shape 0', 'an_sub 0', 'an_cut 420', 'an_res 0', 'an_fenv 0.05', 'an_aa 2', 'an_ad 300', 'an_as 1', 'an_ar 60', 'glide 45'],
       'grw': ['preset Growl Sweep', 'wt_sub 0', 'wt_lshape 0', 'wt_lsync 7', 'wt_lcut 0.45', 'wt_ltimb 0.6', 'wt_cut 1100', 'wt_res 0.4', 'wt_don 1', 'wt_dtype 1',
               'wt_ddrive 0.6', 'wt_dmix 0.8', 'wt_flon 1', 'wt_flrate 0.15', 'wt_fldepth 0.4', 'wt_flfb 0.4', 'wt_flmix 0.25', 'glide 45'],
       'fmg': ['preset FM Growl', 'fm_sub 0', 'fm_lsync 10', 'fm_ltimb 0.55', 'fm_lcut 0.3', 'fm_ddrive 0.6', 'fm_dmix 0.85', 'fm_fb 0.55', 'glide 45'],
       'fold': ['preset Fold Wobble', 'wt_sub 0', 'wt_lsync 8', 'wt_ltimb 0.65', 'wt_ddrive 0.6', 'wt_dmix 0.8', 'wt_dtype 2', 'glide 45'],
       '808': ['preset Moog Low', 'an_shape 0', 'an_sub 0', 'an_cut 700', 'an_res 0', 'an_fenv 0.15', 'an_aa 1', 'an_ad 900', 'an_as 0.55', 'an_ar 180', 'an_don 1',
               'an_dtype 1', 'an_ddrive 0.45', 'an_dmix 0.5', 'glide 110'],
       'sine': ['preset Moog Low', 'an_shape 0', 'an_sub 0', 'an_cut 900', 'an_res 0', 'an_fenv 0', 'an_aa 3', 'an_ad 300', 'an_as 1', 'an_ar 70', 'glide 45'],
       'soft': ['preset Moog Low', 'an_shape 0.3', 'an_sub 0.3', 'an_cut 520', 'an_res 0.15', 'an_fenv 0.25', 'an_aa 3', 'an_ad 350', 'an_as 0.8', 'an_ar 70', 'glide 45'],
       'walk': ['preset Moog Low', 'an_shape 0.3', 'an_sub 0.2', 'an_cut 900', 'an_res 0.15', 'an_fenv 0.3', 'an_aa 3', 'an_ad 350', 'an_as 0.7', 'an_ar 90', 'glide 70']}
def B_(role, what):
    st = 'b_%s_%s' % (role, what); l = BIT[what]; HEAD[st] = '\n'.join([l[0]] + ['param ' + x for x in l[1:]] + ['param bend 12']); ROLE[st] = role; return st
def M_(role, preset):                    # a Mockingbird stem
    st = stem('m', role, preset); HEAD[st] = 'preset ' + preset; ROLE[st] = role; return st
def PL(role, syn, what):
    if syn == 'k': return K_(role, what)
    st = 's_%s_f%d' % (role, what); HEAD[st] = 'factory %d\nparam gain -15' % what; ROLE[st] = role; return st
MID = [B_('mid', 'wob'), B_('mid', 'chew'), B_('mid', 'fyoi'), K_('mid', 'Yoi Bass'), S_('mid', 'yoi')]
WOBT = B_('tbass', 'tide'); TALK = B_('tbass', 'talk'); WOBS = [MID[0], MID[1], MID[2], WOBT, TALK]
SINE = B_('sine', 'sine'); SUB = B_('sub', 'sub'); B808 = B_('sub', '808'); BWALK = B_('sub', 'walk')
TB = [K_('tbass', 'Rubber Bass'), S_('tbass', 85)]; WALKL = [S_('walk', 91), K_('walk', 'Rubber Bass')]
REESE = [K_('tbass', 'Reese Wobble'), B_('tbass', 'fold'), WOBT]
KEY1 = [S_('keys', 107), K_('keys', 'Silk Keys')]; KEY3 = [S_('keys', 108), K_('keys', 'Drawbar Organ'), M_('keys', 'Singing Organ')]; CLAV = S_('keys', 109)
KEY5 = [S_('keys', 107), K_('keys', 'Chorus Keys')]; KEY6 = [S_('keys', 114), K_('keys', 'Digital Keys')]
STUT1 = [S_('stut', 'gate'), K_('stut', 'Rhythmic Gate')]; STUT6 = [S_('stut', 'tres'), K_('stut', 'Rave Stab')]; FLICK = M_('stut', 'Octave Flicker')
SAW4 = [K_('stut', 'Festival Supersaw'), K_('stut', 'Pumping Chords'), S_('pad', 126)]
PAD1 = [K_('pad', 'Fog Choir'), S_('pad', 123), M_('pad', 'Steady Hybrid')]; PAD5 = [K_('pad', 'Aurora'), S_('pad', 125), M_('pad', 'Half and Half')]; PAD2 = [K_('pad', 'Vox Cloud')]
BELL1 = [PL('pluck', 'k', 'Glass Pluck'), PL('pluck', 's', 112), M_('pluck', 'Plucked Voice')]; PLK4 = [PL('pluck', 'k', 'Big Room Pluck'), PL('pluck', 's', 114)]
PLK5 = [PL('pluck', 'k', 'Star Pluck'), PL('pluck', 's', 112), BELL1[2]]
LEAD3 = [K_('lead', 'Melodica'), S_('lead', 194), M_('lead', 'Bowed Brass')]; LEAD6 = [K_('lead', 'Fold Flute'), S_('lead', 148), M_('lead', 'Flute String')]
GROWL = S_('hit', 'growl'); KSTAB = K_('hit', 'Metal Stab'); IMPACT = K_('fx', 'Drop Impact')
RISERS = [K_('fx', 'Noise Riser'), K_('fx', 'Sky Riser'), K_('fx', 'Vapor Riser')]; DOWN = K_('fx', 'Downlifter')
BP = [[(0, 3, 0, None), (3, 1, 0, None), (6, 2, 12, 'dn'), (8, 4, 7, None), (12, 2, 0, None)],
      [(0, 4, 0, 'up'), (6, 1, 3, None), (7, 1, 5, None), (8, 6, 0, None), (14, 2, -2, None)],
      [(0, 2, 0, None), (2, 2, 12, None), (4, 2, 0, None), (8, 8, 7, 'dn')],
      [(0, 6, 0, None), (8, 2, 12, None), (10, 2, 10, None), (12, 3, 7, 'dn')]]
FILL = [(0, 4, 0, None), (4, 2, 7, None)] + [(8 + i, 1, [0, 3, 5, 7, 10, 12, 15, 17][i], None) for i in range(8)]
TRAP = [[(0, 6, 0, None), (6, 2, 0, None), (10, 6, 12, 'dn')], [(0, 3, 0, None), (3, 5, 7, None), (8, 8, 0, None)],
        [(0, 6, 0, None), (8, 2, 3, None), (10, 2, 5, None), (12, 4, 7, 'dn')], [(0, 10, 0, 'dn'), (12, 4, -2, None)]]
TRAP6 = [[(0, 4, 0, None), (4, 2, 12, None), (8, 3, 0, None), (11, 5, 7, 'dn')], [(0, 2, 0, None), (3, 3, 0, None), (8, 8, 0, 'dn')]]
def fold(n, lo=39, hi=55):
    while n > hi: n -= 12
    while n < lo: n += 12
    return n
GRIT = []
def bassline(t, root, ph, subs, mids, vel):
    for i, (st, ln, off, mv) in enumerate(ph):
        beat = t + st / 4.0; note = fold(root + off); dur = ln / 4.0 - .03
        for L in subs + mids:
            if L[0] == 's':
                add(L, beat, dur * (.5 if mv == 'dn' else 1), note + 12, vel); continue
            extra(L, 'bend %.4f 0' % beat)
            if mv == 'dn': extra(L, 'bendramp %.4f %.4f 0 -1' % (beat + ln / 8.0, beat + ln / 4.0 - .03))
            if mv == 'up': extra(L, 'bendramp %.4f %.4f -0.25 0' % (beat, beat + .2))
            add(L, beat, dur, note + (12 if L == SINE else 0), vel)
def walk(t, root, nxt_root):
    r = fold(root); tgt = fold(nxt_root)
    line = [r, fold(r + 7), fold(r + random.choice([10, 12, 3])), tgt + random.choice([-1, 1])]
    out = [(t + i, .93, n) for i, n in enumerate(line)]
    if random.random() < .5: out.append((t + 3.5, .4, fold(tgt + 2)))
    return out
def run(t, ch, pos, dense):
    root, voic, scale = ch; tones = sorted(set((v % 12) for v in voic)); pcs = set(scale)
    notes = []; s = 0
    while s < 8:
        if random.random() < (.2 if dense else .35) and s % 2 == 0: s += 2; continue
        ln = 1 if random.random() < (.5 if dense else .3) else 2
        if s % 2 == 0 or ln == 2:
            d = random.choice([-1, 1]); c = [n for n in range(pos - 7, pos + 8) if n % 12 in tones and n != pos and (n - pos) * d > 0] or [pos]
            pos = min(c, key=lambda n: abs(n - pos))
        else:
            d = random.choice([-1, 1]); pos += d
            while pos % 12 not in pcs: pos += d
        pos = max(60, min(77, pos))
        if s + ln >= 8 or random.random() < .2: ln = min(8 - s, 4)
        notes.append((t + s / 2.0, ln / 2.0 * .92, pos)); s += ln
    return notes, pos
def motif(layers, t, voic, m, vel=92, cap=81):
    for bt, ln, idx, octv in m:
        n = voic[idx] + 12 * octv
        while n > cap: n -= 12
        for L in layers: add(L, t + bt, ln, n, vel)
# each style's own melody, written on the chord's notes (beat, length, chord note, octave)
M1 = [[(0, 1.5, 3, 1), (1.5, 1.5, 2, 1), (3, 1, 1, 1), (4, 2, 3, 1), (6.5, .5, 2, 1), (7, 1, 0, 2)],
      [(0, .75, 0, 2), (.75, .75, 3, 1), (1.5, 2.5, 2, 1), (4.5, .5, 1, 1), (5, 1, 2, 1), (6, 2, 3, 1)]]
M2 = [[(0, .25, 1, 1), (.75, .25, 1, 1), (1.5, .5, 2, 1), (4, .25, 3, 1), (4.5, .25, 2, 1), (5.25, .25, 1, 1), (6, 1, 0, 1)],
      [(0, .25, 3, 1), (.5, .25, 3, 1), (1.25, .25, 2, 1), (2, .5, 1, 1), (4.75, .25, 0, 1), (5.5, .25, 1, 1), (6.5, .5, 2, 1)]]
M3 = [[(0, .2, 0, 0), (.5, .2, 2, 0), (.75, .2, 3, 0), (1.5, .2, 1, 0), (2.25, .2, 2, 0), (2.75, .2, 0, 1), (3.5, .2, 3, 0)],
      [(.25, .2, 1, 0), (.75, .2, 3, 0), (1.25, .2, 2, 0), (2, .2, 0, 1), (2.5, .2, 3, 0), (3.25, .2, 1, 0), (3.75, .2, 2, 0)]]
M4 = [[(0, .5, 3, 1), (.75, .5, 3, 1), (1.5, .5, 2, 1), (2, .5, 3, 1), (2.75, .5, 0, 2), (3.5, .5, 3, 1), (4, .5, 2, 1), (4.75, .5, 2, 1), (5.5, .5, 1, 1), (6, 1, 2, 1), (7, .5, 3, 1), (7.5, .5, 0, 2)],
      [(0, .5, 0, 2), (.75, .5, 3, 1), (1.5, .5, 0, 2), (2, 1, 1, 2), (3.5, .5, 0, 2), (4, .5, 3, 1), (4.75, .5, 2, 1), (5.5, .5, 3, 1), (6, 2, 0, 2)]]
M5 = [[(0, 3, 2, 1), (3, 1, 3, 1), (4, 2.5, 0, 2), (6.5, 1.5, 3, 1)], [(0, 2, 3, 1), (2, 1, 2, 1), (3, 1, 1, 1), (4, 4, 2, 1)]]
ARP5 = [(i * .5, .3, [0, 2, 1, 3, 2, 0, 3, 1][i], 0) for i in range(8)]
ARP6 = [(i * .5, .45, [0, 1, 2, 3, 3, 2, 1, 2][i], 0) for i in range(8)]
def turn(m):
    end = max(bt + ln for bt, ln, i, o in m)
    return sorted((round(end - bt - ln, 3), ln, 3 - i, o) for bt, ln, i, o in m)
M1, M2, M3, M4, M5 = [[turn(m) for m in M] for M in (M1, M2, M3, M4, M5)]
ARP5 = [(i * .5, .3, [3, 1, 2, 0, 1, 3, 0, 2][i], 0) for i in range(8)]
ARP6 = [(i * .5, .45, [3, 2, 0, 1, 2, 3, 1, 0][i], 0) for i in range(8)]
RATES = [4, 5, 6, 4, 2, 6, 5, 7]                            # the wobble's speed changes every two bars: 1/8, 1/8T, 1/16, 1/8, 1/4, 1/16, 1/8T, 1/16T
D = {k: [] for k in ('kick', 'snare', 'clap', 'hat', 'ohat', 'crash', 'tick', 'rim', 'ride')}
STOPS = []; STUTTERS = []; REVERSES = []; LOG = []
pos = 70
for b in range(BARS):
    s, k, n = sec(b); t = b * 4; c = k % 4; ch = chord(s, k); root, voic, scale = ch; nroot = chord(*sec(min(b + 1, BARS - 1))[:2])[0]
    u = (k // 2) % 2; half2 = k >= n // 2
    if b % 2 == 0 and s in ('dropDub', 'trapFin', 'trapCel'):
        for L in WOBS: extra(L, 'set %d wob_rate %d' % (t, RATES[(b // 2) % 8] if s != 'trapCel' else [2, 4][(b // 2) % 2]))
    if k == 0 and s == 'edm':
        for L in WOBS: extra(L, 'set %d wob_rate 4' % t)
    if k == 0 and s == 'dnb':
        for L in WOBS: extra(L, 'set %d wob_rate 3' % t)
    def comp(layers, hits, vel=84):
        for bt, ln in hits:
            for i, v in enumerate(voic):
                for L in layers: add(L, t + bt + i * .012, ln, v + (12 if L[0] == 'k' else 0), vel)
    def pad(layers, vel=70):
        for v in voic:
            for L in layers: add(L, t, 3.95, v + (12 if L[0] == 'k' else 0), vel)
    if s == 'trapCel':                                         # celestial trap: choir pads, electric piano, a bell melody, 808
        pad(PAD1); comp(KEY1, [[(0, 2.4), (2.5, 1.3)], [(0, 1.4), (1.5, 2.3)]][k % 2], 78)
        if k % 2 == 0: motif(BELL1, t, voic, M1[u], 90)
        if half2:
            for v in voic:
                add(STUT1[0], t, 3.9, v, 80)
                for bt in (0, 1.5, 3): add(STUT1[1], t + bt, .4, v + 12, 84)
        bassline(t, root, TRAP[c], [B808], (TB if half2 else []) + [WOBT], 112)
    if s == 'dropDub':                                         # dubstep: sine bass, then the shaped basses; stab riff; growl hits
        ph = FILL if k % 8 == 7 else BP[[0, 1, 0, 2, 0, 3, 2, 1][k % 8]]
        if (k // 4) % 2 == 0: bassline(t, root, ph, [SUB, SINE], [WOBT], 108)
        else:
            bassline(t, root, ph, [SUB], MID, 108)
            if k % 4 == 0: GRIT.append((t, t + 16, k // 8, 'd'))
        if k % 4 == 0: add(GROWL, t, 1.5, root + 12, 108); add(GROWL, t, 1.5, root + 19, 96)
        if k % 2 == 0: motif([KSTAB], t, voic, M2[u], 96)
        pad(PAD2, 64)
        if c in (1, 3):
            for v in voic[1:]: add(STUT1[0], t + 2, 1.9, v + 12, 92)
    if s == 'breakJazz':                                       # jazz funk: organ and Wurlitzer comp, clavinet riff, walking bass, sax line
        comp(KEY3, [[(0, .9), (1.5, .4), (2.5, 1.3)], [(0, .4), (.75, .6), (2, 1.8)]][k % 2], 86)
        motif([CLAV], t, voic, M3[k % 2], 96)
        for bt, ln, nn in walk(t, root, nroot):
            add(BWALK, bt, ln, nn, 100)
            for L in WALKL: add(L, bt, ln, nn + (12 if L[0] == 's' else 0), 92)
        if k >= 4:
            line, pos = run(t, ch, pos, dense=False)
            for bt, ln, nn in line:
                for L in LEAD3: add(L, bt, ln, nn, 92)
    if s == 'edm':                                             # dance: four on the floor, supersaw chords, off-beat bass, a pluck hook
        for v in voic:
            add(SAW4[0], t, 3.9, v + 12, 88); add(SAW4[2], t, 3.95, v, 70)
            for bt in (0, .75, 1.5, 2.5, 3.25): add(SAW4[1], t + bt, .5, v + 12, 88)
        for bt in (.5, 1.5, 2.5, 3.5):
            add(SUB, t + bt, .42, fold(root), 104)
            for L in TB: add(L, t + bt, .42, fold(root) + (12 if L[0] == 's' else 0), 100)
        if k % 2 == 0 and k >= 4: motif(PLK4, t, voic, M4[u], 96, cap=84)
        add(TALK, t, 3.9, fold(root), 104); add(MID[0], t, 3.9, fold(root), 104)       # a held wobble under the off-beat bass
        if k % 8 == 0: GRIT.append((t, t + 32, 1, 'e'))
    if s == 'dnb':                                             # drum and bass: reese bass, Rhodes arpeggio, pads, a long-note melody
        pad(PAD5, 72); motif(KEY5, t, voic, ARP5, 80)
        if k % 2 == 0:
            for bt, ln, off in ((0, 3.4, 0), (3.5, .45, 12), (4, 2.4, 0), (6.5, 1.4, 7)):
                add(SUB, t + bt, ln, fold(root + off), 106)
                for L in REESE: add(L, t + bt, ln, fold(root + off), 104)
            if k >= 4: motif(PLK5, t, voic, M5[u], 94)
    if s == 'trapFin':                                         # finale: trap drums, harpsichord arpeggio, shaped bass, a flugelhorn line
        motif(KEY6, t, voic, ARP6, 82); comp(KEY6[1:], [(0, 3.7)], 74)
        for v in voic:
            add(STUT6[0], t, 3.9, v, 80)
            for bt in (0, .75, 1.5, 2.5): add(STUT6[1], t + bt, .4, v + 12, 84)
            if half2: add(FLICK, t, 3.9, v, 78)
        if (k // 4) % 2 == 0: bassline(t, root, TRAP6[k % 2], [B808, SINE], [WOBT, TALK], 112)
        else:
            bassline(t, root, TRAP6[k % 2], [B808], MID, 112)
            if k % 4 == 0: GRIT.append((t, t + 16, 2 + k // 8, 't'))
        if k % 4 == 0: add(GROWL, t, 1.5, root + 12, 104)
        if half2:
            line, pos = run(t, ch, pos, dense=True)
            for bt, ln, nn in line:
                for L in LEAD6: add(L, bt, ln, nn, 92)
    if s == 'outro' and k == 0:
        for v in voic:
            for L in PAD1 + KEY1: add(L, t, 7.5, v + (12 if L[0] == 'k' else 0), 74)
        add(SUB, t, 6, fold(root), 90)
    # ---- section joins: a riser into each new style, an impact on its first beat
    if s != 'outro' and k == n - 2: R = RISERS[(b // 16) % 3]; add(R, t, 7.0, 64, 100); extra(R, 'ramp %d %d macro1 0 1' % (t, t + 7))
    if k == 0 and b > 0: add(IMPACT, t, 6, fold(root), 112); add(DOWN, t, 4, 72, 90); D['crash'].append((t, 1.0))
    # ---- drums
    if s == 'dropDub':
        for kk in [[0], [0, 2.75], [0, 1.5], [0, .75, 3.5]][(k * 3) % 4]: D['kick'].append((t + kk, 1.0))
        D['snare'].append((t + 2, 1.0)); D['clap'].append((t + 2, .8))
        for j in range(8): D['hat'].append((t + j * .5, .8 if j % 2 == 0 else .5))
        if c == 3: D['ohat'].append((t + 3.5, .8))
        if k % 8 == 7:
            for j in range(8): D['snare'].append((t + 3 + j / 8, .3 + .08 * j))
    if s in ('trapCel', 'trapFin'):
        for kk in [[0, 2.5], [0, .75, 2.5], [0, 1.5, 2.75], [0, 2.5, 3.25]][c]: D['kick'].append((t + kk, 1.0))
        D['clap'].append((t + 2, 1.0)); D['snare'].append((t + 2, .7))
        j = 0.0
        while j < 4:
            if random.random() < .2 and j % 1 == 0:
                div = random.choice([3, 4, 6])
                for q in range(div): D['hat'].append((t + j + q * .5 / div, .35 + .5 * q / div))
            else: D['hat'].append((t + j, .9 if j % 1 == 0 else .55))
            j += .5
        if c == 3: D['ohat'].append((t + 3.5, .7))
    if s == 'breakJazz':
        for j in (0, 1, 1.5, 2, 3, 3.5): D['ride'].append((t + j, .8 if j % 1 == 0 else .5))
        D['rim'].append((t + 1, .7)); D['rim'].append((t + 3, .8)); D['kick'].append((t, .9)); D['kick'].append((t + 2.5, .8))
        D['snare'].append((t + 1, .45)); D['snare'].append((t + 3, .5))
        if k % 2 == 1: D['kick'].append((t + 1.75, .6))
    if s == 'edm':
        for j in range(4): D['kick'].append((t + j, 1.0)); D['ohat'].append((t + j + .5, .8))
        D['clap'].append((t + 1, 1.0)); D['clap'].append((t + 3, 1.0))
        for j in range(16):
            if j % 4 != 2: D['hat'].append((t + j / 4, .35))
        if k % 4 == 3:
            for j in range(4): D['snare'].append((t + 3 + j / 4, .4 + .1 * j))
    if s == 'dnb':
        for kk in ([0, 2.5] if k % 4 != 3 else [0, 1.75, 2.5]): D['kick'].append((t + kk, 1.0))
        D['snare'].append((t + 1, 1.0)); D['snare'].append((t + 3, 1.0)); D['snare'].append((t + 2.25, .3))
        if k % 2 == 1: D['snare'].append((t + 3.75, .35))
        for j in range(8): D['hat'].append((t + j * .5, .8 if j % 2 == 0 else .55))
        for j in (.75, 2.75): D['hat'].append((t + j, .35))
        if k % 8 == 0: D['crash'].append((t, .7))
    LOG.append((b, s, []))
# ---- edits: a stop or a glitch where one style hands over to the next and half-way through each, and a few small stutters
kinds = ['stop', 'stutstop', 'revstop', 'stutstop', 'stop', 'revstop']
for i, (name, a, z) in enumerate(SEC[:-1]):
    B = z * 4; kd = kinds[i]
    if kd == 'stop': STOPS.append((B - 1, B))
    if kd == 'stutstop': STUTTERS.append((B - 2, 1.5, 16)); STOPS.append((B - .5, B))
    if kd == 'revstop': REVERSES.append((B - 2, B - 1)); STOPS.append((B - 1, B))
    m = (a + (z - a) // 2) * 4
    if i % 3 == 0: STUTTERS.append((m - 2, 2.0, 8))
    elif i % 3 == 1: STOPS.append((m - .5, m))
    else: STUTTERS.append((m - 1, .5, 32)); STOPS.append((m - .5, m))
    q = (z - a) // 4
    for bar in (a + q - 1, a + 3 * q - 1):
        t = bar * 4; kind = random.choice(['s32', 'trip', 's16'])
        STUTTERS.append({'s32': (t + 3.5, .5, 32), 'trip': (t + 3, 1.0, 12), 's16': (t + 3, 1.0, 16)}[kind])
import os
for f in os.listdir('scores'): os.remove('scores/' + f)
SB = lambda beat: secs(beat) * 140.0 / 60.0
for st, notes in S.items():
    with open('scores/%s.score' % st, 'w') as f:
        f.write('bpm 140\n%s\n' % HEAD[st])
        if st[0] == 's':                                      # Skweepy's renderer has one tempo: its notes are written in 140-BPM beats
            f.write('length %.3f\n' % SB(LEN))
            for a, ln, nn, v in sorted(notes): f.write('note %.4f %.4f %d %d\n' % (SB(a), SB(a + ln) - SB(a), nn, v))
        else:
            f.write('length %d\n' % LEN)
            for b0, bpm in TEMPO[1:]: f.write('tempo %d %g\n' % (b0, bpm))
            for e in EXTRA.get(st, []): f.write(e + '\n')
            for nn in sorted(notes): f.write('note %.4f %.4f %d %d\n' % nn)
json.dump({'tempo': TEMPO, 'bars': BARS, 'sections': SEC, 'kicks': sorted(set(x for x, g in D['kick'] if g >= .8)), 'drums': D, 'stops': STOPS, 'stutters': STUTTERS, 'reverses': REVERSES, 'grit': GRIT,
           'roles': {st: ROLE[st] for st in S}, 'log': LOG}, open('meta.json', 'w'))
by = {p: sum(1 for st in S if st[0] == p) for p in 'skbm'}
print(len(S), 'stems: Skweepy %d, Kiwibird %d, Bittern %d, Mockingbird %d' % (by['s'], by['k'], by['b'], by['m']), '|', len(STOPS), 'stops', len(STUTTERS), 'stutters', len(REVERSES), 'reversed beats | %.1f s' % secs(BARS * 4))
for n_, a, z in SEC: print(n_, '%.1f-%.1f s' % (secs(a * 4), secs(z * 4)), end='; ')
