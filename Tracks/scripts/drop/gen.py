# Skrillex-style drop for Bittern: 140 BPM, F minor, 30 bars. Writes one score per voice and meta.json for the mix.
import json, os
BPM = 140.0
F2, Gb2, G2, Ab2, Bb2, C3, Db3, Eb3, F3, Ab3, Bb3, C4, Eb4, F4 = 41, 42, 43, 44, 46, 48, 49, 51, 53, 56, 58, 60, 63, 65
VOICES = {
    'yoi':     ('Yoi Talker',      {'wt_cut': 8000, 'wt_res': 0.32}),
    'gun':     ('Machine Gun',     {'wt_cut': 7000}),
    'chew':    ('Chewer',          {'wt_cut': 6500}),
    'screech': ('Screech',         {}),
    'wub':     ('Wub Machine',     {'an_cut': 4200, 'an_res': 0.45}),
    'reese':   ('Reese Tear',      {'an_cut': 3600}),
    'donk':    ('Donk Stab',       {}),
    'zap':     ('Metal Zap',       {}),
    'dive':    ('Dive Bomb',       {}),
    'slide':   ('808 Slide',       {}),
    'vowel':   ('Vowel Roll',      {}),
    'fold':    ('Fractal Fold',    {'wt_cut': 6000}),
    'stut':    ('Digital Stutter', {}),
    'stack':   ('Stack Attack',    {'an_cut': 3800, 'wt_cut': 6000}),
    'laser':   ('Laser Sub',       {}),
}
ev, sets, bends, stops, glitch = [], {}, {}, [], []
def n(v, bar, beat, ln, note, vel=108): ev.append((v, 4.0 * bar + beat, ln, note, vel))
def st(v, bar, beat, pid, val): sets.setdefault(v, []).append((4.0 * bar + beat, pid, val))
def bend(v, bar, b0, b1, v0, v1): bends.setdefault(v, []).append((4.0 * bar + b0, 4.0 * bar + b1, v0, v1))
def stop(bar, b0, b1): stops.append((4.0 * bar + b0, 4.0 * bar + b1))
def gl(kind, bar, beat, *a): glitch.append([kind, 4.0 * bar + beat] + list(a))
SW = 0.035                                             # swing: the off sixteenths sit a little late

# ---- build, bars 0-3 -------------------------------------------------------------------------------------------------
n('reese', 0, 0, 11.6, F2, 70)
for b in (0, 2): n('laser', 0, b, 0.5, F2, 96)
for i, p in enumerate((F2, F2, Ab2, Ab2)): n('laser', 1, i, 0.45, p, 100)
for i, p in enumerate((F2, F2, F2, F2, Ab2, Ab2, C3, C3)): n('laser', 2, i * 0.5, 0.4, p, 104)
for i, p in enumerate((F2, F2, Ab2, Ab2, Bb2, Bb2, C3, C3, Eb3, Eb3, F3, F3)): n('laser', 3, i * 0.25, 0.2, p, 108 + i)
stop(3, 3.0, 3.5)
n('yoi', 3, 3.5, 0.5, F3, 120); st('yoi', 3, 3.4, 'ev_col_rate', 8); st('yoi', 3, 3.4, 'ev_fb_rate', 8)

# ---- drop A1, bars 4-11: call and answer, a different voice every beat or two ----------------------------------------
st('yoi', 4, -0.1, 'ev_col_rate', 4); st('yoi', 4, -0.1, 'ev_fb_rate', 4)
n('yoi', 4, 0, 2.0, F2, 118); n('gun', 4, 2, 1.0, F2, 112); n('donk', 4, 3, 0.25, F3, 118); n('donk', 4, 3.5, 0.25, Ab3, 110)
n('screech', 5, 0, 0.75, F2, 116); st('wub', 5, 0.9, 'ev_fb_rate', 4); st('wub', 5, 0.9, 'ev_col_rate', 4)
n('wub', 5, 1.0, 1.5, Ab2, 112); n('zap', 5, 2.5, 0.25, C4, 112); n('yoi', 5, 3.0, 0.5, Bb2, 114); stop(5, 3.5, 4.0)
n('fold', 6, 0, 1.5, F2, 116); n('donk', 6, 1.5, 0.25, F3, 112); n('chew', 6, 2.0, 1.0, Gb2, 114)
st('gun', 6, 2.9, 'ev_gain_rate', 8); n('gun', 6, 3.0, 1.0, F2, 118)
n('reese', 7, 0, 2.0, F2, 116); n('reese', 7, 2.0, 1.5, F2, 116); bend('reese', 7, 2.0, 3.5, 0.0, -1.0)
gl('stutter', 7, 3.5, 0.125, 4, 3.375)
st('yoi', 8, -0.1, 'ev_col_rate', 8); st('yoi', 8, -0.1, 'ev_fb_rate', 8)
n('yoi', 8, 0, 1.0, F2, 118); n('screech', 8, 1.0, 0.5, Ab2, 114); n('vowel', 8, 1.5, 1.0, F2, 112); n('stack', 8, 2.5, 0.5, Eb3, 116)
st('wub', 8, 2.9, 'ev_fb_rate', 6); st('wub', 8, 2.9, 'ev_col_rate', 6); n('wub', 8, 3.0, 1.0, F2, 114)
st('gun', 9, -0.1, 'ev_gain_rate', 4); n('gun', 9, 0, 0.75, F2, 114); n('donk', 9, 0.75 + SW, 0.25, C4, 116); n('chew', 9, 1.0, 1.0, Ab2, 114)
stop(9, 2.0, 2.5); n('zap', 9, 2.5, 0.25, F4, 112); st('yoi', 9, 2.9, 'ev_col_rate', 4); st('yoi', 9, 2.9, 'ev_fb_rate', 4); n('yoi', 9, 3.0, 1.0, Bb2, 116)
n('fold', 10, 0, 1.0, F2, 116); n('stut', 10, 1.0, 1.0, F2, 114); n('screech', 10, 2.0, 0.5, Gb2, 116)
n('donk', 10, 2.5, 0.2, Ab3, 114); n('donk', 10, 2.75 + SW, 0.2, F3, 108); n('reese', 10, 3.0, 1.0, Ab2, 114)
st('gun', 11, -0.1, 'ev_gain_rate', 4); st('gun', 11, 1.0, 'ev_gain_rate', 8); n('gun', 11, 0, 2.0, F2, 120)
n('dive', 11, 2.0, 1.5, F3, 120); stop(11, 3.5, 4.0)

# ---- drop A2, bars 12-19: the locked groove - one bar that keeps coming back, a little different each time ------------
def lock(bar, yoi='yoi', tail='stack', pops=True):
    n('stack', bar, 0, 0.5, F2, 122); n('stack', bar, 0.75 + SW, 0.25, F2, 108)
    if pops: n('donk', bar, 1.0, 0.25, Ab3, 116)
    n(yoi, bar, 1.5, 1.0, F2, 116)
    if pops: n('zap', bar, 2.5, 0.25, C4, 110)
    n('chew', bar, 3.0, 0.5, Ab2, 114); n(tail, bar, 3.5, 0.5, Gb2, 118)
st('yoi', 12, -0.1, 'ev_col_rate', 8); st('yoi', 12, -0.1, 'ev_fb_rate', 8)
lock(12); lock(13, tail='screech'); lock(14, yoi='vowel')
n('stack', 15, 0, 0.5, F2, 122); n('stack', 15, 0.75 + SW, 0.25, F2, 108); n('donk', 15, 1.0, 0.25, Ab3, 116); n('yoi', 15, 1.5, 0.5, F2, 116)
st('gun', 15, 1.9, 'ev_gain_rate', 8); n('gun', 15, 2.0, 1.75, F2, 120); stop(15, 3.75, 4.0)
lock(16); gl('reverse', 16, 3.5, 0.5)
lock(17, pops=False); gl('stutter', 17, 2.0, 0.25, 4, 2.0); gl('stutter', 17, 3.0, 0.125, 8, 3.0)
lock(18, tail='screech'); gl('crush', 18, 2.0, 1.0); gl('tapestop', 18, 3.5, 0.5)
n('stack', 19, 0, 0.5, F2, 124); n('slide', 19, 0.5, 1.05, Eb3, 118); n('slide', 19, 1.5, 1.5, F2, 112)
stop(19, 3.0, 3.5); st('yoi', 19, 3.4, 'ev_col_rate', 8); n('yoi', 19, 3.5, 0.5, F3, 122)

# ---- drop B, bars 20-27: the roll - triplet wobbles, slides and machine-gun runs --------------------------------------
st('wub', 20, -0.1, 'ev_fb_rate', 6); st('wub', 20, -0.1, 'ev_col_rate', 6)
n('wub', 20, 0, 2.0, F2, 120); n('slide', 20, 2.0, 0.55, Ab2, 116); n('slide', 20, 2.5, 0.5, F2, 112)
st('gun', 20, 2.9, 'ev_gain_rate', 6); n('gun', 20, 3.0, 1.0, F2, 116)
st('wub', 21, -0.1, 'ev_fb_rate', 4); st('wub', 21, -0.1, 'ev_col_rate', 4)
n('wub', 21, 0, 1.5, Ab2, 116); n('donk', 21, 1.5, 0.25, C4, 116); n('fold', 21, 2.0, 1.0, Bb2, 116); n('screech', 21, 3.0, 0.5, F2, 116); n('zap', 21, 3.5, 0.25, F4, 112)
n('stut', 22, 0, 2.0, F2, 118); n('chew', 22, 2.0, 1.0, Ab2, 114); st('gun', 22, 2.9, 'ev_gain_rate', 8); n('gun', 22, 3.0, 1.0, F2, 120)
n('reese', 23, 0, 1.5, F2, 118); stop(23, 1.5, 2.0); st('yoi', 23, 1.9, 'ev_col_rate', 8); n('yoi', 23, 2.0, 1.0, F2, 118); n('dive', 23, 3.0, 1.0, F3, 118)
st('wub', 24, -0.1, 'ev_fb_rate', 6); st('wub', 24, -0.1, 'ev_col_rate', 6)
n('wub', 24, 0, 2.0, Ab2, 120); n('slide', 24, 2.0, 0.55, C3, 116); n('slide', 24, 2.5, 0.5, Ab2, 112)
st('gun', 24, 2.9, 'ev_gain_rate', 6); n('gun', 24, 3.0, 1.0, Ab2, 116)
st('wub', 25, -0.1, 'ev_fb_rate', 8); st('wub', 25, -0.1, 'ev_col_rate', 8)
n('wub', 25, 0, 1.5, F2, 118); n('donk', 25, 1.5, 0.25, Eb4, 116); n('vowel', 25, 2.0, 1.0, F2, 116); n('stack', 25, 3.0, 0.5, Gb2, 120); n('zap', 25, 3.5, 0.25, C4, 112)
gl('stutter', 25, 3.5, 0.0625, 8, 3.5)
st('gun', 26, -0.1, 'ev_gain_rate', 4); st('gun', 26, 1.0, 'ev_gain_rate', 6); st('gun', 26, 2.0, 'ev_gain_rate', 8); st('gun', 26, 3.0, 'ev_gain_rate', 16)
n('gun', 26, 0, 4.0, F2, 124); bend('gun', 26, 0.0, 4.0, 0.0, 1.0)
n('stack', 27, 0, 0.5, F2, 127); stop(27, 0.5, 0.75); n('stack', 27, 0.75, 0.5, F2, 124); stop(27, 1.25, 1.5); n('stack', 27, 1.5, 0.5, Ab2, 127)
n('dive', 27, 2.0, 2.0, F3, 124); gl('tapestop', 27, 3.0, 1.0)

# ---- outro, bars 28-29: one last hit and it falls away ------------------------------------------------------------------
n('slide', 28, 0, 3.0, F2, 124)

# ---- the sub: a clean sine under every mid voice, always between 87 and 156 Hz ------------------------------------------------
SUBBED = {'yoi', 'gun', 'chew', 'screech', 'wub', 'reese', 'vowel', 'fold', 'stut', 'stack'}
sub = []
for v, b, ln, note, vel in ev:
    if v in SUBBED and b >= 16.0:
        sub.append((b, ln, 41 + (note - 41) % 12, 112))

# ---- drums ----------------------------------------------------------------------------------------------------------------
D = {k: [] for k in ('kick', 'snare', 'clap', 'ghost', 'hat', 'ohat', 'tick', 'crash', 'roll', 'boom')}
def d(k, bar, beat, g=1.0): D[k].append([4.0 * bar + beat, g])
for bar in range(0, 2):                                                    # build: four on the floor, thin
    for b in range(4): d('kick', bar, b, 0.8); d('hat', bar, b + 0.5, 0.7)
for i in range(8):  d('roll', 2, i * 0.5, 0.45 + 0.05 * i)
for i in range(8):  d('roll', 3, i * 0.25, 0.6 + 0.04 * i)
for i in range(8):  d('roll', 3, 2.0 + i * 0.125, 0.75 + 0.03 * i)
def half(bar, kicks, ghosts=(1.75, 3.75), ohat=True, hats=8):
    for k in kicks: d('kick', bar, k, 1.0 if k in (0, 0.0) else 0.85)
    d('snare', bar, 2, 1.0); d('clap', bar, 2, 1.0)
    for g in ghosts: d('ghost', bar, g + SW, 0.45)
    step = 4.0 / hats
    for i in range(hats):
        b = i * step
        if ohat and abs(b - 3.5) < 1e-6: d('ohat', bar, b, 0.8)
        else: d('hat', bar, b + (SW if (i % 2 == 1 and hats == 16) else 0.0), 1.0 if i % (hats // 4) == 0 else 0.6)
KA = [(0, 1.5, 2.75), (0, 0.75, 2.5), (0, 1.5, 3.25), (0, 0.75, 2.5, 3.5), (0, 1.5, 2.75), (0, 0.75, 2.5), (0, 1.5, 3.25), (0, 0.5, 1.0, 1.5)]
for i, bar in enumerate(range(4, 12)): half(bar, KA[i], hats=8 if i % 2 == 0 else 16)
for bar in range(12, 20):                                                  # the lock: the same kick every bar, ticks on the sixteenths
    half(bar, (0, 0.75 + SW, 2.5, 3.25 + SW), ghosts=(1.25, 3.75), hats=16)
    for i in range(16):
        if i % 4 != 0: d('tick', bar, i * 0.25 + (SW if i % 2 else 0), 0.5)
for bar in range(20, 28):                                                  # the roll: triplet hats
    half(bar, (0, 1.5, 2.5) if bar % 2 == 0 else (0, 0.75, 2.5, 3.5), ghosts=(), ohat=False, hats=12)
for bar in (4, 12, 20, 28): d('crash', bar, 0); d('boom', bar, 0)
for i in range(8):  d('roll', 11, 2.0 + i * 0.1875, 0.6 + 0.05 * i)          # fills before the stops
for i in range(8):  d('roll', 19, 2.0 + i * 0.125, 0.6 + 0.05 * i)
for i in range(16): d('roll', 26, i * 0.25, 0.5 + 0.03 * i)
for i in range(16): d('roll', 27, 2.0 + i * 0.125, 0.5 + 0.03 * i)
d('kick', 28, 0, 1.0); d('snare', 28, 0, 0.9)
for k in D:                                                                # nothing sounds inside a stop
    D[k] = [h for h in D[k] if not any(a - 1e-6 <= h[0] < b - 1e-6 for a, b in stops)]

# ---- write the scores ------------------------------------------------------------------------------------------------------
LEN = 30 * 4
def write(name, head, notes, sets=(), bends=()):
    with open('scores/b_%s.score' % name, 'w') as f:
        f.write('bpm %g\n%s' % (BPM, head))
        for b, pid, val in sorted(sets): f.write('set %.4f %s %g\n' % (max(0.0, b), pid, val))
        for b0, b1, v0, v1 in bends: f.write('bendramp %.4f %.4f %g %g\nbend %.4f 0\n' % (b0, b1, v0, v1, b1 + 0.05))
        for b, ln, note, vel in sorted(notes): f.write('note %.4f %.4f %d %d\n' % (b, ln, note, vel))
        f.write('length %d\n' % LEN)
for v, (preset, params) in VOICES.items():
    head = 'preset %s\n' % preset + ''.join('param %s %g\n' % kv for kv in params.items()) + 'param bend 12\n'
    write(v, head, [(b, ln, note, vel) for vv, b, ln, note, vel in ev if vv == v], sets.get(v, ()), bends.get(v, ()))
write('sub', 'engine Sub Sine\nparam an_sub 0\nparam an_level 0.9\nparam an_ar 60\nparam gmode 0\n', sub)
json.dump({'bpm': BPM, 'bars': 30, 'stops': stops, 'glitch': glitch, 'drums': D, 'kicks': [h[0] for h in D['kick']],
           'notes': [[v, b, ln, note] for v, b, ln, note, vel in ev]}, open('meta.json', 'w'))
print(len(ev), 'notes,', len(sub), 'sub notes,', sum(len(x) for x in D.values()), 'drum hits,', len(stops), 'stops,', len(glitch), 'glitch edits')
