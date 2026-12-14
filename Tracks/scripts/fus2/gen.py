# Trap + dubstep + jazz fusion at 140 BPM in F minor, on all three synths. Every part is a LAYER of synths, and the layer sets
# rotate every two bars (3.4 s). Stem names: s_ Skweepy, k_ Kiwibird, b_ Bittern; the part after the first two underscores is the role.
import json, random
random.seed(1140)
BPM = 140
SEC = [('intro', 0, 8), ('build', 8, 16), ('dropA', 16, 32), ('trapA', 32, 48), ('break', 48, 56), ('build', 56, 64),
       ('dropB', 64, 80), ('trapB', 80, 96), ('break2', 96, 104), ('build', 104, 112), ('dropC', 112, 136), ('outro', 136, 144)]
BARS = 144; LEN = BARS * 4 + 8
def sec(b):
    for n, a, z in SEC:
        if a <= b < z: return n, b - a, z - a
# the fusion changes, eight bars round: (bass root, rootless voicing, scale the lead runs on)
AEO = [5, 7, 8, 10, 0, 1, 3]; C7S = [0, 1, 4, 5, 7, 8, 10]
# ii-V-i in F minor, then ii-V-I in A flat major; each "one" rings for two bars
PROG = [(43, [58, 61, 65, 67], AEO), (48, [52, 58, 61, 67], C7S), (41, [56, 60, 63, 67], AEO), (41, [56, 60, 63, 67], AEO),
        (46, [56, 61, 65, 72], AEO), (51, [55, 61, 65, 72], AEO), (44, [55, 60, 63, 70], AEO), (44, [55, 60, 63, 70], AEO)]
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
BIT = {'sub': ['preset Moog Low', 'an_shape 0', 'an_sub 0', 'an_cut 420', 'an_res 0', 'an_fenv 0.05', 'an_aa 2', 'an_ad 300', 'an_as 1', 'an_ar 60', 'glide 45'],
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
# ---------------------------------------------------------------- the layer sets, each cycle stepping every two bars
# one bass sound all the way through: four bars of sine, then four bars of the same shaped trio, driven a step harder each time round
MID = [B_('mid', 'grw'), K_('mid', 'Yoi Bass'), S_('mid', 'yoi')]
SINE = B_('sine', 'sine')
# three sets of instruments take turns, eight bars (14 s) each: (keys, gated chords, pads, lead), every one a Skweepy + Kiwibird layer
KEYS = [[S_('keys', 107), K_('keys', 'Silk Keys')], [S_('keys', 114), K_('keys', 'Digital Keys')], [S_('keys', 108), K_('keys', 'Chorus Keys')]]
STUT = [[S_('stut', 'gate'), K_('stut', 'Rhythmic Gate')], [S_('stut', 'tres'), K_('stut', 'Rave Stab')], [S_('stut', 'gate'), K_('stut', 'Pumping Chords')]]
PAD = [[K_('pad', 'Fog Choir'), S_('pad', 123)], [K_('pad', 'Vox Cloud'), S_('pad', 126)], [K_('pad', 'Aurora'), S_('pad', 125)]]
LEAD = [[K_('lead', 'Square Glide'), S_('lead', 187)], [K_('lead', 'Melodica'), S_('lead', 194)], [K_('lead', 'Fold Flute'), S_('lead', 148)]]
TB = [K_('tbass', 'Rubber Bass'), S_('tbass', 85)]
WALK = [[S_('walk', 91), K_('walk', 'Rubber Bass')]]
SUB = B_('sub', 'sub'); B808 = B_('sub', '808'); BWALK = B_('sub', 'walk')
GROWL = S_('hit', 'growl'); RISE = S_('fx', 'rise'); KSTAB = K_('hit', 'Metal Stab'); IMPACT = K_('fx', 'Drop Impact')
RISERS = [K_('fx', 'Noise Riser'), K_('fx', 'Sky Riser'), K_('fx', 'Vapor Riser')]; DOWN = K_('fx', 'Downlifter'); BITS = K_('fx', 'Glitch Bits')
CYCLES = []                                                    # (bar, role, names) for the notes at the end
def cyc(L, b, off=0): return L[(b // 8 + off) % len(L)]          # a new line-up every eight bars (14 s)
# ---------------------------------------------------------------- phrases
BP = [[(0, 3, 0, None), (3, 1, 0, None), (6, 2, 12, 'dn'), (8, 4, 7, None), (12, 2, 0, None)],
      [(0, 4, 0, 'up'), (6, 1, 3, None), (7, 1, 5, None), (8, 6, 0, None), (14, 2, -2, None)],
      [(0, 2, 0, None), (2, 2, 12, None), (4, 2, 0, None), (8, 8, 7, 'dn')],
      [(0, 6, 0, None), (8, 2, 12, None), (10, 2, 10, None), (12, 3, 7, 'dn')]]
FILL = [(0, 4, 0, None), (4, 2, 7, None)] + [(8 + i, 1, [0, 3, 5, 7, 10, 12, 15, 17][i], None) for i in range(8)]
TRAP = [[(0, 6, 0, None), (6, 2, 0, None), (10, 6, 12, 'dn')], [(0, 3, 0, None), (3, 5, 7, None), (8, 8, 0, None)],
        [(0, 6, 0, None), (8, 2, 3, None), (10, 2, 5, None), (12, 4, 7, 'dn')], [(0, 10, 0, 'dn'), (12, 4, -2, None)]]
def fold(n, lo=39, hi=55):
    while n > hi: n -= 12
    while n < lo: n += 12
    return n
GRIT = []
def bassline(t, root, ph, subs, mids, vel):
    for i, (st, ln, off, mv) in enumerate(ph):
        beat = t + st / 4.0; note = fold(root + off); dur = ln / 4.0 - .03
        nxt = ph[i + 1][0] if i + 1 < len(ph) else 16
        if mv is None and nxt == st + ln and random.random() < .5: dur += .06
        for L in subs + mids:
            if L[0] == 's':                                   # Skweepy: no wheel in its renderer, so it lets go before a dive
                add(L, beat, dur * (.5 if mv == 'dn' else 1), note + 12, vel); continue
            extra(L, 'bend %.4f 0' % beat)
            if mv == 'dn': extra(L, 'bendramp %.4f %.4f 0 -1' % (beat + ln / 8.0, beat + ln / 4.0 - .03))
            if mv == 'up': extra(L, 'bendramp %.4f %.4f -0.25 0' % (beat, beat + .2))
            add(L, beat, dur, note + (12 if L == SINE else 0), vel)
def walk(t, root, nxt_root):                                  # a walking line: root, chord tones, a chromatic step into the next root
    r = fold(root); tgt = fold(nxt_root)
    line = [r, fold(r + random.choice([3, 4, 7]) if False else r + 7), fold(r + random.choice([10, 12, 3])), tgt + random.choice([-1, 1])]
    out = [(t + i, .93, n) for i, n in enumerate(line)]
    if random.random() < .5: out.append((t + 3.5, .4, fold(tgt + 2)))
    return out
def run(t, chord, pos, dense):                                # an unhurried line: eighths and longer notes landing on chord tones
    root, voic, scale = chord; tones = sorted(set((v % 12) for v in voic)); pcs = set(scale)
    notes = []; s = 0
    while s < 8:
        if random.random() < (.2 if dense else .35) and s % 2 == 0: s += 2; continue                           # a breath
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
COMP = [[(0, 2.4), (2.5, 1.3)], [(0, 1.4), (1.5, 2.3)], [(0, 3.7)], [(0, 2.4), (2.5, 1.3)]]
D = {k: [] for k in ('kick', 'snare', 'clap', 'hat', 'ohat', 'crash', 'tick', 'rim', 'ride')}
STOPS = []; STUTTERS = []; LOG = []
pos = 70
for b in range(BARS):
    s, k, n = sec(b); t = b * 4; c = b % 4; ch = PROG[b % 8]; root, voic, scale = ch; nroot = PROG[(b + 1) % 8][0]
    drop = s.startswith('drop'); trap = s.startswith('trap'); brk = s.startswith('break')
    lead = cyc(LEAD, b); keys = cyc(KEYS, b); stut = cyc(STUT, b); wk = cyc(WALK, b); pad = cyc(PAD, b)
    used = []
    # ---- keys comp: Skweepy electric piano + a Kiwibird keys patch, the voicing with its top note doubled
    if s in ('intro', 'outro') or trap or brk or drop or (s == 'build' and k < 6):
        for bt, ln in ([(0, 1.8)] if drop else COMP[(b * 3) % 4 if not s in ('intro', 'outro') else 2]):
            for i, v in enumerate(voic):
                for L in keys: add(L, t + bt + i * .012, ln, v + (12 if L[0] == 'k' else 0), 78 if trap else 86)
        used += keys
    # ---- stutter chords: Skweepy's gated saws + a Kiwibird stab on the same voicing
    if s in ('intro', 'break2', 'outro') or (trap and k % 4 >= 2) or (s == 'build' and k < 6):
        for v in voic[:4]:
            add(stut[0], t, 3.9, v, 80)
            for bt in ([0, 1.5, 3] if 'gate' in stut[0] else [0, .75, 1.5, 2.5]): add(stut[1], t + bt, .4, v + 12, 84)
        used += stut
    if drop and c in (1, 3):
        for v in voic[1:4]:
            add(stut[0], t + 2, 1.9, v + 12, 92); add(KSTAB, t + 2, .5, v + 12, 96)
        used += stut
    # ---- pads under the breaks and the intro
    if s != 'build':
        for v in voic[:4]:
            for L in pad: add(L, t, 3.95, v + (12 if L[0] == 'k' else 0), 70)
        used += pad
    # ---- fusion lead: a Kiwibird lead + a Skweepy one in unison (the Skweepy horn or guitar an octave under the harsher synths)
    if (trap and k % 8 >= 4) or (brk and k % 4 != 0):
        line, pos = run(t, ch, pos, dense=trap)
        for bt, ln, nn in line:
            add(lead[0], bt, ln, nn, 92); add(lead[1], bt, ln, nn, 92)
        used += lead
    # ---- the basses
    if drop:
        ph = FILL if k % 8 == 7 else BP[[0, 1, 0, 2, 0, 3, 2, 1][k % 8]]
        if (k // 4) % 2 == 0:
            bassline(t, root, ph, [SUB, SINE], [], 108); used += [SINE]
        else:
            mid = MID; rung = len([g for g in GRIT if g[3] == 'd']) if k % 4 == 0 else GRIT[-1][2]
            bassline(t, root, ph, [SUB], mid, 108); used += mid
            if k % 4 == 0: GRIT.append((t, t + 16, rung, 'd'))
        if k % 4 == 0: add(GROWL, t, 1.5, root + 12, 108); add(GROWL, t, 1.5, root + 19, 96)
    if trap:
        if (k // 4) % 2 == 0: bassline(t, root, TRAP[c], [B808], [], 112)
        else:
            tb = TB; bassline(t, root, TRAP[c], [B808], tb, 112); used += tb
            if k % 4 == 0: GRIT.append((t, t + 16, len([g for g in GRIT if g[3] == 't']), 't'))
    if brk:
        for bt, ln, nn in walk(t, root, nroot):
            add(BWALK, bt, ln, nn, 100)
            for L in wk: add(L, bt, ln, nn + (12 if L[0] == 's' else 0), 92)
        used += wk
    if s == 'intro' and k >= 4: add(SUB, t, 3.9, fold(root), 80)
    # ---- builds: Skweepy's accelerating gate with its pitch riser, a Kiwibird riser, a pedal bass
    if s == 'build':
        if k == n - 2:
            for v in voic[:3]: add(RISE, t, 7.0, v, 96)
            add(RISERS[(b // 48) % 3], t, 7.0, 64, 100); extra(RISERS[(b // 48) % 3], 'ramp %d %d macro1 0 1' % (t, t + 7))
        if k % 2 == 0 and k < 6: add(SUB, t, 7.8, 41, 84)
    if s == 'intro' and random.random() < .5: add(BITS, t + random.choice([1, 2.5, 3]), .4, random.choice([65, 68, 72]), 84)
    if (drop or trap) and k == 0: add(IMPACT, t, 6, 41, 112); add(DOWN, t, 4, 72, 90)
    LOG.append((b, s, sorted(set(used))))
    # ---- drums
    if drop:
        for kk in [[0], [0, 2.75], [0, 1.5], [0, .75, 3.5]][(k * 3) % 4]: D['kick'].append((t + kk, 1.0))
        D['snare'].append((t + 2, 1.0)); D['clap'].append((t + 2, .8))
        for j in range(8): D['hat'].append((t + j * .5, .8 if j % 2 == 0 else .5))
        if c == 3: D['ohat'].append((t + 3.5, .8))
        if k % 8 == 7:
            for j in range(8): D['snare'].append((t + 3 + j / 8, .3 + .08 * j))
    if trap:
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
    if brk:                                                    # a jazz ride pattern with a cross-stick on 2 and 4
        for j in (0, 1, 1.5, 2, 3, 3.5): D['ride'].append((t + j, .8 if j % 1 == 0 else .5))
        D['rim'].append((t + 1, .6)); D['rim'].append((t + 3, .7)); D['kick'].append((t, .6))
        if k % 2 == 1: D['kick'].append((t + 2.5, .5))
    if s in ('intro', 'outro'):
        for j in range(16):
            if random.random() < .35: D['tick'].append((t + j / 4, .3 + .4 * random.random()))
        if b % 2 == 1: D['rim'].append((t + 2, .6))
    if s == 'build':
        D['kick'].append((t, .8))
        if k >= 4:
            step = 1.0 if k < 6 else .5 if k < 7 else .25; j = 0.0
            while j < 4: D['snare'].append((t + j, .25 + .6 * (k * 4 + j) / (n * 4))); j += step
        else: D['clap'].append((t + 2, .6))
    if (drop or trap) and k % 8 == 0: D['crash'].append((t, 1.0 if k == 0 else .7))
REVERSES = []
for name, a, z in SEC:
    if name.startswith('drop') or name.startswith('trap'): STOPS.append((a * 4 - 1, a * 4))
    if name in ('intro', 'outro'): continue
    busy = name.startswith('drop') or name.startswith('trap')
    for bar in range(a, z):
        k = bar - a; t = bar * 4
        if k % 4 == 3 and bar != z - 1:                              # the end of every four-bar phrase gets an edit
            kind = random.choice(['s16', 's16', 's8', 's32', 'trip', 'rev', 'stop'])
            if kind == 's16': STUTTERS.append((t + 3, 1.0, 16))
            if kind == 's8': STUTTERS.append((t + 2, 2.0, 8))
            if kind == 's32': STUTTERS.append((t + 3.5, .5, 32))
            if kind == 'trip': STUTTERS.append((t + 3, 1.0, 12))
            if kind == 'rev': REVERSES.append((t + 3, t + 4))
            if kind == 'stop': STOPS.append((t + 3.5, t + 4))
        elif busy and k % 4 == 1 and random.random() < .6:           # and now and then one in the middle of a phrase
            pos = random.choice([1.5, 2.5, 3.5]); kind = random.choice(['s32', 'stop', 's16', 'rev'])
            if kind == 's32': STUTTERS.append((t + pos, .5, 32))
            if kind == 's16': STUTTERS.append((t + pos - .5, 1.0, 16))
            if kind == 'stop': STOPS.append((t + pos, t + pos + .5))
            if kind == 'rev': REVERSES.append((t + pos - .5, t + pos + .5))
        elif not busy and k % 4 == 1 and random.random() < .35: STUTTERS.append((t + 3.5, .5, 32))
import os
for f in os.listdir('scores'): os.remove('scores/' + f)
for st, notes in S.items():
    with open('scores/%s.score' % st, 'w') as f:
        f.write('bpm %d\n%s\nlength %d\n' % (BPM, HEAD[st], LEN))
        for e in EXTRA.get(st, []): f.write(e + '\n')
        for nn in sorted(notes): f.write('note %.4f %.4f %d %d\n' % nn)
json.dump({'bpm': BPM, 'bars': BARS, 'sections': SEC, 'kicks': sorted(set(x for x, g in D['kick'] if g >= .8)), 'drums': D, 'stops': STOPS, 'stutters': STUTTERS, 'reverses': REVERSES, 'grit': GRIT,
           'roles': {st: ROLE[st] for st in S}, 'log': LOG}, open('meta.json', 'w'))
by = {p: sum(1 for st in S if st[0] == p) for p in 'skb'}
print(len(S), 'stems: Skweepy %d, Kiwibird %d, Bittern %d' % (by['s'], by['k'], by['b']), '|', len(STOPS), 'stops', len(STUTTERS), 'stutters', len(REVERSES), 'reversed beats', '| grit steps', [g[2] for g in GRIT])
