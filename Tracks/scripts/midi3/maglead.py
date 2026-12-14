# Turns the two Skweepy lead scores into Magpipes scores (same notes, breath and timing), translating each
# section's lead settings: filter brightness, the small LFO filter wobble, flanger, delay, and the three
# 3-second drive bursts in the last minute (as a Distortion insert).
import re
PRESET = 'Laser'     # a Magpipes lead patch, rebuilt as a modern supersaw lead
# (filter type, mode, envelope -> cutoff, slow LFO -> cutoff, slow LFO -> third control, LFO sync, cutoff scale)
#  types: 0 Ladder, 4 Vowel, 5 Scanner, 6 SVF, 7 SVF Parallel; amounts are x8 octaves (0.1 = 0.8 octave)
RECIPES = [   # way more filter: deep sweeps from low starting points, strong resonance
    (6, 0, 0.42, 0.00, 0.0, 3, 0.30, 0.55),    # SVF low-pass, every note sweeps open by over 3 octaves
    (0, 0, 0.00, 0.30, 0.0, 3, 0.35, 0.60),    # ladder low-pass, a big 2-bar sweep up and down
    (4, 1, 0.20, 0.00, 0.9, 4, 0.60, 0.50),    # vowel filter, the vowel sliding right across every bar
    (6, 0, 0.30, 0.22, 0.0, 2, 0.30, 0.55),    # SVF low-pass, note sweeps plus a 4-bar sweep
    (5, 0, 0.15, 0.25, 0.8, 3, 0.45, 0.55),    # scanner filter, scanning hard over 2 bars
    (0, 0, 0.45, 0.00, 0.0, 3, 0.25, 0.65),    # ladder low-pass, a deep resonant note sweep (classic acid-style lead)
    (7, 0, 0.30, 0.28, 0.0, 4, 0.35, 0.55),    # two SVFs in parallel, note sweeps and a 1-bar sweep
]
CUT_SCALE = 2.5      # the supersaw is darker than the sync lead these settings were made for: open every filter a little over an octave
DROP = (383.9, 416.0)        # bars 97-104, in beats
MORE = 2.0                   # modulate more: every section's filter sweeps twice as deep
EASE = 68.0                  # a smoother start: the sweeps grow from a fifth of their depth to full over the first 30 s
LIKED = 315.9                # 2:20: the user likes the lead from here to the end, so everything before it copies it
def late_states(src):
    # the lead's section settings from 2:20 to the end (not the drop's, not the distortion bursts)
    st, sets, out = {}, {}, []
    for l in open(src):
        t = l.split()
        if len(t) == 3 and t[0] == 'param': st[t[1]] = float(t[2])
        if len(t) == 4 and t[0] == 'set': sets.setdefault(float(t[1]), {})[t[2]] = float(t[3])
    for i, at in enumerate(sorted(sets)):
        st.update(sets[at])
        if at >= LIKED and not (DROP[0] <= at < DROP[1]):
            d = dict(st); d['drive'] = 0.0; d['_sec'] = i; out.append(d)
    return out
LATE = late_states('scores/w00_lead_cheep_4.score')
def conv(src, dst, first=0):
    out = ['bpm 135', 'preset ' + PRESET,
           # a modern supersaw lead: seven detuned saws spread wide, plus a saw an octave up for shine
           'param o1_table 0', 'param o1_pos 0.66', 'param o1_mode 0', 'param o1_a 0', 'param o1_b 0.45', 'param o2_b 0.45', 'param m01_amt 0',   # softened saws, no per-note skew
           'param o1_oct -1',
           'param unison 7', 'param unidetune 0.3', 'param unispread 0.95',
           'param o2_on 1', 'param o2_table 0', 'param o2_pos 0.66', 'param o2_oct 0', 'param o2_fine 7', 'param o2_level 0.35',
           'param glide 40', 'param amp_attack 3', 'param amp_sustain 0.9', 'param amp_release 160',
           'param mod5_type 2', 'param mod5_rate 5', 'param mod5_fade 500', 'param mod5_bipolar 1',
           'param m14_amt 0',                                              # the patch has its own vibrato
           'param fxX_type 3', 'param fxY_type 7',
           'param fxY_mix 0.04',                       # the reverb: kept very low
           'param fxZ_type 8', 'param fxZ_mix 0',      # stereo delay, set per section
           'param insC_type 4', 'param insC_p1 0.6', 'param insC_mix 0',   # distortion after the filter, only in the bursts
           # filter modulation from Magpipes itself: Mod 1 (an envelope per note) and Mod 7 (a slow LFO) on the filter
           'param mod1_type 0', 'param mod1_attack 5', 'param mod1_decay 180', 'param mod1_sustain 0.2', 'param mod1_release 300',
           'param mod7_type 2', 'param mod7_shape 1', 'param mod7_retrig 0', 'param mod7_global 1',
           'param m11_src 2', 'param m11_dst 39', 'param m11_amt 0',      # envelope -> cutoff
           'param m12_src 8', 'param m12_dst 39', 'param m12_amt 0',      # slow LFO -> cutoff
           'param m13_src 8', 'param m13_dst 41', 'param m13_amt 0',      # slow LFO -> the filter's third control (vowel, scan)
           'param mod6_type 2', 'param mod6_shape 0', 'param mod6_retrig 0', 'param mod6_global 1',
           'param m09_src 7', 'param m09_dst 39', 'param m09_amt 0',        # LFO -> cutoff (the wobble)
           'param m10_src 39', 'param m10_dst 39', 'param m10_amt 0.25']    # breath opens the filter a lot     # breath -> cutoff
    st = {}
    sets = {}
    for l in open(src):
        t = l.split()
        if not t: continue
        if t[0] in ('note', 'cc', 'length'): out.append(l.strip()); continue
        if t[0] == 'param' and len(t) == 3: st[t[1]] = float(t[2])
        if t[0] == 'set': sets.setdefault(float(t[1]), {})[t[2]] = float(t[3])
    def emit(at, s, cmd, ease=1.0):
        at = float(at)
        g = lambda k, d: s.get(k, d)
        cut = min(6000, max(1100, 2640 * (g('cutoff', 600) / 600) ** 0.8))
        res = min(0.5, max(0.1, 0.25 + (g('resonance', 0.5) - 0.75) * 0.5))
        sync = {6: 12, 7: 8, 5: 7, 4: 6}.get(int(g('lfoSync', 6)), 0)
        wob = g('lfoToCutoff', 0) * 0.5 if g('lfoOn', 0) > 0.5 else 0.0
        fl = g('flangerMix', 0) * 0.4 if g('flangerOn', 0) > 0.5 else 0.0
        dl = g('delayMix', 0) * 0.6 if g('delayOn', 1) > 0.5 else 0.0
        dr = 0.8 if g('drive', 0) > 0.3 else 0.0
        # each section gets its own filter and its own movement
        ftype, fmode, env, lfo, third, lsync, base, res = RECIPES[s['_sec'] % len(RECIPES)]
        if DROP[0] <= at < DROP[1]:      # the drop (2:50-3:05): the biggest sweeps in the track
            ftype, fmode, env, lfo, third, lsync, base, res = 0, 0, 0.60, 0.70, 0.0, 5, 0.28, 0.72   # ladder, the biggest half-note sweeps
        else:
            env, lfo, third = min(0.75, env * MORE) * ease, min(0.6, lfo * MORE) * ease, min(1.0, third * 1.3) * ease
        res = min(res, 0.28)       # less resonance: smoother, not gritty
        cut *= base * CUT_SCALE
        vals = [('fil_cutoff', round(cut)), ('fil_res', round(res, 3)), ('mod6_sync', sync), ('mod6_rate', g('lfoRate', 1)),
                ('m09_amt', round(wob, 4)), ('fil_type', ftype), ('fil_mode', fmode), ('m11_amt', env), ('m12_amt', lfo),
                ('m13_amt', third), ('mod7_sync', lsync), ('fxX_mix', round(fl, 3)), ('fxZ_mix', round(dl, 3)), ('insC_mix', 0.5 if dr else 0.0), ('insC_p1', 0.7 if dr else 0.6)]
        for k, v in vals: out.append(('set %.3f %s %s' % (at, k, v)) if cmd == 'set' else ('param %s %s' % (k, v)))
    k = 0
    ease = lambda b: min(1.0, 0.2 + 0.8 * b / EASE)
    emit(0, dict(LATE[0]), 'param', ease(0))
    times = sorted(sets)
    for i, at in enumerate(times):
        st.update(sets[at]); st['_sec'] = first + i
        if at < LIKED:               # before 2:20: use the 2:20-to-the-end settings, in the same order
            cur = dict(LATE[k % len(LATE)]); k += 1
            emit(at, cur, 'set', ease(at))
            nxt = times[i + 1] if i + 1 < len(times) else 1e9
            b = (int(at / 4) + 1) * 4.0
            while b < min(nxt, EASE):      # the start: deepen the sweeps a little every bar
                emit(b, cur, 'set', ease(b)); b += 4.0
        else:
            emit(at, st, 'set')
    open(dst, 'w').write('\n'.join(out) + '\n')
conv('scores/w00_lead_cheep_4.score', 'scores/w00_lead_mag_a.score')
conv('scores/w00_lead_cheep_81.score', 'scores/w00_lead_mag_b.score', first=5)
print('ok')
