# "Stutter, Wobble, Drop": 140 BPM, F minor, built like the Ultra Megamix (dubstep drops traded with trap sections,
# breaks, stops and stutters). Skweepy plays its three grid-envelope presets; Bittern plays the bass in two layers.
import json, random
random.seed(140)
BPM = 140
SEC = [('intro', 0, 8), ('build', 8, 16), ('dropA', 16, 32), ('trapA', 32, 48), ('break', 48, 56), ('build', 56, 64),
       ('dropB', 64, 80), ('trapB', 80, 96), ('break2', 96, 104), ('build', 104, 112), ('dropC', 112, 136), ('outro', 136, 144)]
BARS = 144; LEN = BARS * 4 + 8
def sec(b):
    for n, a, z in SEC:
        if a <= b < z: return n, b - a, z - a
CH = [[53, 56, 60, 63, 67], [49, 53, 56, 60, 63], [56, 60, 63, 67, 70], [51, 55, 58, 62, 65]]   # Fm9 Dbmaj9 Abmaj9 Eb9
ROOT = [41, 49, 44, 39]                     # F2 87 Hz, Db3 139 Hz, Ab2 104 Hz, Eb2 78 Hz: every root in 75-200 Hz
S = {}; HEAD = {}; EXTRA = {}
def add(k, *n): S.setdefault(k, []).append(n)
def extra(k, line): EXTRA.setdefault(k, []).append(line)
SAW, WOB, GROWL = 203, 204, 205
HEAD['saw'] = 'factory %d\nparam gain -13' % SAW; HEAD['sawhook'] = 'factory %d' % SAW; HEAD['wob'] = 'factory %d' % WOB; HEAD['growl'] = 'factory %d' % GROWL
# ---- Bittern: the sub (a plain analog sine-ish wave, no filter movement: weight without mud) ...
HEAD['sub'] = '\n'.join(['preset Moog Low', 'param an_shape 0', 'param an_sub 0', 'param an_cut 420', 'param an_res 0', 'param an_fenv 0.05',
                         'param an_aa 2', 'param an_ad 300', 'param an_as 1', 'param an_ar 60', 'param glide 45', 'param bend 12'])
# ... and the growl on top (the wavetable synth's Bass Growl table, its LFO synced to the tempo; the mix keeps it above 200 Hz)
HEAD['grw'] = '\n'.join(['preset Growl Sweep', 'param wt_sub 0', 'param wt_lshape 0', 'param wt_lsync 7', 'param wt_lcut 0.45', 'param wt_ltimb 0.6',
                         'param wt_cut 1100', 'param wt_res 0.35', 'param wt_don 1', 'param wt_dtype 0', 'param wt_ddrive 0.45', 'param wt_dmix 0.6',
                         'param wt_flon 1', 'param wt_flrate 0.15', 'param wt_fldepth 0.4', 'param wt_flfb 0.4', 'param wt_flmix 0.25',
                         'param glide 45', 'param bend 12'])
# ---- the trap bass: Bittern's analog synth as an 808, long glides and dives
HEAD['b808'] = '\n'.join(['preset Moog Low', 'param an_shape 0', 'param an_sub 0', 'param an_cut 600', 'param an_res 0', 'param an_fenv 0.1',
                          'param an_aa 1', 'param an_ad 900', 'param an_as 0.55', 'param an_ar 180', 'param an_don 1', 'param an_dtype 0',
                          'param an_ddrive 0.25', 'param an_dmix 0.35', 'param glide 110', 'param bend 12'])
# dubstep bass phrases in sixteenths: (start, length, semitones over the root, move). Gaps are the stops.
BP = [[(0, 3, 0, None), (3, 1, 0, None), (6, 2, 12, 'dn'), (8, 4, 7, None), (12, 2, 0, None)],
      [(0, 4, 0, 'up'), (6, 1, 3, None), (7, 1, 5, None), (8, 6, 0, 'wob16'), (14, 2, -2, None)],
      [(0, 2, 0, None), (2, 2, 12, None), (4, 2, 0, None), (8, 8, 7, 'dn')],
      [(0, 6, 0, 'wob16'), (8, 2, 12, None), (10, 2, 10, None), (12, 3, 7, 'dn')]]
FILL = [(0, 4, 0, None), (4, 2, 7, None)] + [(8 + i, 1, [0, 3, 5, 7, 10, 12, 15, 17][i], None) for i in range(8)]
TRAP = [[(0, 6, 0, None), (6, 2, 0, None), (10, 6, 12, 'dn')], [(0, 3, 0, None), (3, 5, 7, 'glide'), (8, 8, 0, None)],
        [(0, 6, 0, None), (8, 2, 3, None), (10, 2, 5, None), (12, 4, 7, 'dn')], [(0, 10, 0, 'dn'), (12, 4, -2, None)]]
HOOK = [[(0, .75, 72), (.75, .75, 75), (1.5, 1, 77), (3, .5, 75), (3.5, .5, 72)], [(0, 1.5, 68), (2, .5, 72), (2.5, 1.5, 75)],
        [(0, .75, 72), (.75, .75, 75), (1.5, 1, 79), (3, 1, 77)], [(0, 2, 75), (2, .5, 74), (2.5, 1.5, 70)]]
D = {k: [] for k in ('kick', 'snare', 'clap', 'hat', 'ohat', 'crash', 'tick', 'rim')}
STOPS = []; STUTTERS = []
def bassline(t, root, ph, layers, vel):
    for i, (st, ln, off, mv) in enumerate(ph):
        beat = t + st / 4.0; note = root + off
        while note > 55: note -= 12
        while note < 39: note += 12
        dur = ln / 4.0 - .03
        nxt = ph[i + 1][0] if i + 1 < len(ph) else 16
        if mv is None and nxt == st + ln and random.random() < .5: dur += .06          # touching notes slide into each other
        for L in layers:
            extra(L, 'bend %.4f 0' % beat)
            if mv == 'dn': extra(L, 'bendramp %.4f %.4f 0 -1' % (beat + ln / 8.0, beat + ln / 4.0 - .03))
            if mv == 'up': extra(L, 'bendramp %.4f %.4f -0.25 0' % (beat, beat + .2))
            add(L, beat, dur, note, vel)
        if mv == 'wob16' and 'grw' in layers:
            extra('grw', 'set %.4f wt_lsync 10' % beat); extra('grw', 'set %.4f wt_lsync 7' % (beat + ln / 4.0))
for b in range(BARS):
    s, k, n = sec(b); t = b * 4; c = b % 4; root = ROOT[c]; ch = CH[c]
    drop = s.startswith('drop'); trap = s.startswith('trap')
    # ---- Stutter Saw: held chords chop themselves into sixteenths; in the drops it only answers on beats 3-4
    if s in ('intro', 'break', 'break2', 'build', 'outro', 'trapA', 'trapB'):
        for i, nn in enumerate(ch[:4]): add('saw', t, 3.9 if s != 'build' or k < n - 1 else 2.9, nn, 70 if trap else 84)
    if drop and c in (1, 3):
        for nn in ch[1:4]: add('saw', t + 2, 1.9, nn + 12, 92)
    if trap and k >= 4 or s == 'break2':
        for bt, ln, nn in HOOK[c]: add('sawhook', t + bt, ln * .95, nn, 96)
    # ---- Table Wobble: the mid wobble, an octave over the bass, in the drops and the builds
    if drop or (s == 'build' and k >= 4):
        add('wob', t, 3.95, root + 12 if root + 12 >= 52 else root + 24, 100 if drop else 80)
    if s == 'break':
        add('wob', t, 3.95, ch[2], 72)
    # ---- Drop Growl: every phrase of a drop starts with a dive; it answers the bass at the end of bars 2 and 4
    if drop and k % 4 == 0: add('growl', t, 1.5, root + 24, 112); add('growl', t, 1.5, root + 31, 100)
    if drop and c in (1, 3) and k % 8 != 7: add('growl', t + 3, .9, root + 24 + (7 if c == 3 else 3), 104)
    if s == 'build' and k == n - 1:
        for j in range(4): add('growl', t + j * .5, .45, root + 24 + 3 * j, 90 + 6 * j)
    # ---- the bass
    if drop:
        ph = FILL if k % 8 == 7 else BP[[0, 1, 0, 2, 0, 3, 2, 1][k % 8]]
        bassline(t, root, ph, ['sub', 'grw'], 108)
    if trap:
        bassline(t, root, TRAP[c], ['b808'], 112)
        if k % 4 == 3: extra('b808', 'bendramp %.4f %.4f 0 -1' % (t + 3, t + 3.9))
    if s in ('break', 'break2') and k % 2 == 0:
        add('sub', t, 7.8, root, 80)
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
        while j < 4:                                                     # trap hats with triplet and 32nd rolls
            if random.random() < .2 and j % 1 == 0:
                div = random.choice([3, 4, 6])
                for q in range(div): D['hat'].append((t + j + q * .5 / div, .35 + .5 * q / div))
                j += .5
            else:
                D['hat'].append((t + j, .9 if j % 1 == 0 else .55)); j += .5
        if c == 3: D['ohat'].append((t + 3.5, .7))
    if s in ('intro', 'break', 'break2', 'outro'):
        for j in range(16):
            if random.random() < .35: D['tick'].append((t + j / 4, .3 + .4 * random.random()))
        if b % 2 == 1: D['rim'].append((t + 2, .6))
    if s == 'build':
        D['kick'].append((t, .8))
        if k >= 4:
            step = 1.0 if k < 6 else .5 if k < 7 else .25
            j = 0.0
            while j < 4: D['snare'].append((t + j, .25 + .6 * (k * 4 + j) / (n * 4))); j += step
        else: D['clap'].append((t + 2, .6))
    if s in ('dropA', 'dropB', 'dropC', 'trapA', 'trapB') and k == 0: D['crash'].append((t, 1.0))
    if drop and k == 8: D['crash'].append((t, .7))
# stops: the beat before every drop and trap section is silent; stutters: the last beat of some phrases repeats
for name, a, z in SEC:
    if name.startswith('drop') or name.startswith('trap'): STOPS.append((a * 4 - 1, a * 4))
    if name.startswith('drop') or name.startswith('trap'):
        for bar in range(a + 3, z, 4):
            if (bar - a) % 8 == 3: STUTTERS.append((bar * 4 + 3, 1.0, 16))       # a sixteenth repeated over the last beat
            elif (bar - a) % 16 == 15: STUTTERS.append((bar * 4 + 2, 2.0, 8))    # eighths over the last two beats
            elif bar % 3 == 0: STUTTERS.append((bar * 4 + 3.5, .5, 32))
for kname, notes in S.items():
    syn = 'b' if kname in ('sub', 'grw', 'b808') else 'c'
    with open('scores/%s.%s.score' % (kname, syn), 'w') as f:
        f.write('bpm %d\n%s\nlength %d\n' % (BPM, HEAD[kname], LEN))
        for e in EXTRA.get(kname, []): f.write(e + '\n')
        for nn in sorted(notes): f.write('note %.4f %.4f %d %d\n' % nn)
json.dump({'bpm': BPM, 'bars': BARS, 'sections': SEC, 'kicks': sorted(set(x for x, _ in D['kick'])), 'drums': D, 'stops': STOPS, 'stutters': STUTTERS}, open('meta.json', 'w'))
print(len(S), 'stems', sorted(S), len(STOPS), 'stops', len(STUTTERS), 'stutters')
