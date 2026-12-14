# Turns the two Skweepy lead scores into Magpipes scores (same notes, breath and timing), translating each
# section's lead settings: filter brightness, the small LFO filter wobble, flanger, delay, and the three
# 3-second drive bursts in the last minute (as a Distortion insert).
import re
PRESET = 'Breath Lead'
# (filter type, mode, envelope -> cutoff, slow LFO -> cutoff, slow LFO -> third control, LFO sync, cutoff scale)
#  types: 0 Ladder, 4 Vowel, 5 Scanner, 6 SVF, 7 SVF Parallel; amounts are x8 octaves (0.1 = 0.8 octave)
RECIPES = [
    (6, 0, 0.12, 0.00, 0.0, 3, 0.80),    # SVF low-pass, each note opens with an envelope sweep
    (0, 0, 0.00, 0.10, 0.0, 3, 0.85),    # ladder low-pass, slow 2-bar sweep up and down
    (4, 0, 0.04, 0.00, 0.6, 4, 1.00),    # vowel filter, the vowel moving every bar
    (6, 0, 0.08, 0.06, 0.0, 2, 0.75),    # SVF low-pass, envelope plus a 4-bar sweep
    (5, 0, 0.00, 0.05, 0.5, 3, 1.00),    # scanner filter, scanning over 2 bars
    (0, 0, 0.14, 0.00, 0.0, 3, 0.70),    # ladder low-pass, a deep envelope sweep (a classic synth lead)
    (7, 0, 0.06, 0.08, 0.0, 4, 0.90),    # two SVFs in parallel, envelope and a 1-bar sweep
]
def conv(src, dst, first=0):
    out = ['bpm 135', 'preset ' + PRESET,
           'param o1_oct 0', 'param o2_oct 0',         # the patch sits two octaves up: play the written notes
           'param fxY_mix 0.04',                       # the reverb: kept very low
           'param fxZ_type 8', 'param fxZ_mix 0',      # stereo delay, set per section
           'param insC_type 4', 'param insC_p1 0.6', 'param insC_mix 0',   # distortion after the filter, only in the bursts
           # filter modulation from Magpipes itself: Mod 1 (an envelope per note) and Mod 7 (a slow LFO) on the filter
           'param mod1_type 0', 'param mod1_attack 5', 'param mod1_decay 450', 'param mod1_sustain 0.2', 'param mod1_release 300',
           'param mod7_type 2', 'param mod7_shape 1', 'param mod7_retrig 0', 'param mod7_global 1',
           'param m11_src 2', 'param m11_dst 39', 'param m11_amt 0',      # envelope -> cutoff
           'param m12_src 8', 'param m12_dst 39', 'param m12_amt 0',      # slow LFO -> cutoff
           'param m13_src 8', 'param m13_dst 41', 'param m13_amt 0',      # slow LFO -> the filter's third control (vowel, scan)
           'param mod6_type 2', 'param mod6_shape 0', 'param mod6_retrig 0', 'param mod6_global 1',
           'param m09_src 7', 'param m09_dst 39', 'param m09_amt 0',        # LFO -> cutoff (the wobble)
           'param m10_src 39', 'param m10_dst 39', 'param m10_amt 0.1']     # breath -> cutoff
    st = {}
    sets = {}
    for l in open(src):
        t = l.split()
        if not t: continue
        if t[0] in ('note', 'cc', 'length'): out.append(l.strip()); continue
        if t[0] == 'param' and len(t) == 3: st[t[1]] = float(t[2])
        if t[0] == 'set': sets.setdefault(float(t[1]), {})[t[2]] = float(t[3])
    def emit(at, s, cmd):
        g = lambda k, d: s.get(k, d)
        cut = min(6000, max(1100, 2640 * (g('cutoff', 600) / 600) ** 0.8))
        res = min(0.5, max(0.1, 0.25 + (g('resonance', 0.5) - 0.75) * 0.5))
        sync = {6: 12, 7: 8, 5: 7, 4: 6}.get(int(g('lfoSync', 6)), 0)
        wob = g('lfoToCutoff', 0) * 0.5 if g('lfoOn', 0) > 0.5 else 0.0
        fl = g('flangerMix', 0) * 0.4 if g('flangerOn', 0) > 0.5 else 0.0
        dl = g('delayMix', 0) * 0.6 if g('delayOn', 1) > 0.5 else 0.0
        dr = 0.8 if g('drive', 0) > 0.3 else 0.0
        # each section gets its own filter and its own movement
        ftype, fmode, env, lfo, third, lsync, base = RECIPES[s['_sec'] % len(RECIPES)]
        cut *= base
        vals = [('fil_cutoff', round(cut)), ('fil_res', round(res, 3)), ('mod6_sync', sync), ('mod6_rate', g('lfoRate', 1)),
                ('m09_amt', round(wob, 4)), ('fil_type', ftype), ('fil_mode', fmode), ('m11_amt', env), ('m12_amt', lfo),
                ('m13_amt', third), ('mod7_sync', lsync), ('fxX_mix', round(fl, 3)), ('fxZ_mix', round(dl, 3)), ('insC_mix', dr), ('insC_p1', 0.95 if dr else 0.6)]
        for k, v in vals: out.append(('set %.3f %s %s' % (at, k, v)) if cmd == 'set' else ('param %s %s' % (k, v)))
    st['_sec'] = first
    emit(0, st, 'param')
    for i, at in enumerate(sorted(sets)):
        st.update(sets[at]); st['_sec'] = first + i; emit(at, st, 'set')
    open(dst, 'w').write('\n'.join(out) + '\n')
conv('scores/w00_lead_cheep_4.score', 'scores/w00_lead_mag_a.score')
conv('scores/w00_lead_cheep_81.score', 'scores/w00_lead_mag_b.score', first=5)
print('ok')
