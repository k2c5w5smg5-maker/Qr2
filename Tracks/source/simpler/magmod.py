# Magpipes modulation design: all eight modulators in use (four envelopes, four LFOs), routed through matrix slots 10-32 to many different controls,
# with some modulators changing the speed or depth of others. Everything is slow (envelopes of seconds, LFOs over 2-8 bars or under 0.2 Hz), so sounds
# rise and fall rather than wobble, and each patch gets its own plan so no two move alike.
import random as _rnd
# matrix sources: 1 amp env, 2-9 mod 1-8, 39/40 random 1/2.  destinations (see StarTypes.h Dest): osc k position/level/pan/mode A, filter, fx, mod rates
def _od(osc, which):                      # osc 1-8; which: 2 position, 3 mode A, 4 mode B, 5 level, 6 pan
    return (2 + (osc - 1) * 10 if osc <= 2 else 65 + (osc - 3) * 10) + which
CUT, RES, THIRD, DET, SPREAD, UPOS = 39, 40, 41, 46, 47, 125
FXX, FXY, FXZ = 50, 53, 56                 # the mix of each effect slot
def RATE(m): return 56 + m                # mod m's rate
SRC = lambda m: 1 + m                     # mod m as a source

def modset(seed, gentle=False, oscs=8):
    r = _rnd.Random(seed); out = []; g = .55 if gentle else 1.0
    # four envelopes, each a different slow shape: a rise, a fall, a delayed swell, a long arc
    shapes = [dict(delay=0, attack=r.uniform(1500, 4000), hold=0, decay=r.uniform(3000, 8000), sustain=r.uniform(.6, .9), curve=.35),     # rises
              dict(delay=0, attack=2, hold=r.uniform(100, 400), decay=r.uniform(4000, 9000), sustain=r.uniform(0, .2), curve=.7),          # falls
              dict(delay=r.uniform(400, 1200), attack=r.uniform(2500, 6000), hold=0, decay=6000, sustain=1, curve=.5),                     # swells late
              dict(delay=0, attack=r.uniform(6000, 10000), hold=r.uniform(500, 1500), decay=r.uniform(6000, 12000), sustain=.3, curve=.6)]  # long arc
    r.shuffle(shapes)
    for m in range(1, 5):
        s = shapes[m - 1]; out += ['param mod%d_type 0' % m] + ['param mod%d_%s %.3f' % (m, k, v) for k, v in s.items()] + ['param mod%d_release %d' % (m, r.uniform(800, 3000))]
    # four slow LFOs, all shared by every note so they move like a slow tide across the phrase
    lfo = [(6, 2), (1, 1), (0, 3), (5, 2), (2, 1), (3, 3)]        # (shape, sync): smooth random / triangle / sine / random over 8, 4, 2 bars
    r.shuffle(lfo)
    for i, m in enumerate(range(5, 9)):
        sh, sy = lfo[i]
        out += ['param mod%d_type %d' % (m, 3 if sh == 5 else 2), 'param mod%d_shape %d' % (m, sh), 'param mod%d_sync %d' % (m, sy), 'param mod%d_rate %.3f' % (m, r.uniform(.04, .18)),
                'param mod%d_global 1' % m, 'param mod%d_retrig 0' % m, 'param mod%d_bipolar 1' % m, 'param mod%d_smooth %.2f' % (m, r.uniform(.4, .9)),
                'param mod%d_phase %.2f' % (m, r.random())]
    out.append('param m02_amt 0.003')                            # the preset's vibrato slot, nearly off: no wobble
    # the routings: every modulator to two or three different controls, directions chosen at random
    osc_ids = list(range(1, oscs + 1)); r.shuffle(osc_ids)
    dests = [_od(o, w) for o in osc_ids for w in (2, 5)] + [_od(o, 3) for o in osc_ids[:3]] + [CUT, CUT, RES, THIRD, DET, SPREAD, UPOS, FXX, FXY, FXZ]
    r.shuffle(dests); slot = 10
    def route(src, dst, amt, via=0):
        nonlocal slot
        if slot > 32: return
        out.extend(['param m%02d_src %d' % (slot, src), 'param m%02d_dst %d' % (slot, dst), 'param m%02d_amt %.3f' % (slot, amt), 'param m%02d_via %d' % (slot, via)]); slot += 1
    def amount(dst):
        big = .45 if dst not in (RES, CUT, DET) else (.12 if dst == RES else .3)
        return r.choice((-1, 1)) * r.uniform(.5, 1.0) * big * g
    k = 0
    for m in range(1, 9):
        for _ in range(2):
            route(SRC(m), dests[k % len(dests)], amount(dests[k % len(dests)])); k += 1
    # the modulators steering each other: speeds and depths that change as the note and the phrase go on
    route(SRC(8), RATE(7), .4 * g); route(SRC(1), RATE(6), .3 * g); route(SRC(2), RATE(5), -.3 * g)
    route(SRC(6), CUT, .25 * g, via=SRC(3))                        # an LFO on the filter whose depth grows with the late-swell envelope
    route(SRC(7), _od(osc_ids[0], 2), .35 * g, via=SRC(4))        # another LFO on a wavetable, scaled by the long arc
    route(40, RATE(8), .2 * g)                                     # a random value per note sets how fast the slowest LFO turns
    return out

# ---- sounds modelled on real instruments -------------------------------------------------------------------------------------------------
def sitar(seed):
    # bright buzzing pluck: comb filter tuned to the note for the jawari buzz, a drone an octave up, a pitch scoop at the start (meend),
    # a slow vibrato that only fades in on long notes
    out = ['param vmode 2', 'param glide 90', 'param unison 1',
           'param o1_on 1', 'param o1_table 0', 'param o1_pos 0.85', 'param o1_mode 5', 'param o1_a 0.55', 'param o1_level 0.8',
           'param o2_on 1', 'param o2_table 9', 'param o2_pos 0.4', 'param o2_oct 1', 'param o2_fine 4', 'param o2_level 0.22',
           'param o3_on 1', 'param o3_table 8', 'param o3_pos 0.6', 'param o3_oct 2', 'param o3_fine -6', 'param o3_level 0.12', 'param o3_pan 0.4',
           'param fil_type 2', 'param fil_mode 0', 'param fil_cutoff 2400', 'param fil_res 0.62', 'param fil_key 1',
           'param amp_attack 1', 'param amp_decay 1800', 'param amp_sustain 0.25', 'param amp_release 700',
           'param insA_type 4', 'param insA_p1 0.25', 'param insA_mix 0.25', 'param fxX_type 7', 'param fxX_mix 0.18']
    out += modset(seed, gentle=True, oscs=3)
    out += ['param mod1_type 0', 'param mod1_attack 0', 'param mod1_decay 140', 'param mod1_sustain 0', 'param mod1_curve 0.8',   # the meend scoop
            'param m08_src 2', 'param m08_dst 1', 'param m08_amt -0.03', 'param m08_via 0',
            'param m09_src 2', 'param m09_dst 39', 'param m09_amt 0.35', 'param m09_via 0']
    return out
def eguitar(seed):
    # clean-to-crunchy electric guitar: a saw/square mix through a ladder low-pass that closes after the pick, light distortion, slight detune
    out = ['param vmode 2', 'param glide 25', 'param unison 2', 'param unidetune 0.08',
           'param o1_on 1', 'param o1_table 0', 'param o1_pos 0.66', 'param o1_mode 0', 'param o1_level 0.8',
           'param o2_on 1', 'param o2_table 0', 'param o2_pos 0.95', 'param o2_fine -5', 'param o2_level 0.45',
           'param o3_on 1', 'param o3_table 12', 'param o3_pos 0.3', 'param o3_oct -1', 'param o3_level 0.2',
           'param fil_type 0', 'param fil_mode 0', 'param fil_cutoff 1800', 'param fil_res 0.22', 'param fil_key 0.5',
           'param amp_attack 2', 'param amp_decay 2500', 'param amp_sustain 0.45', 'param amp_release 350',
           'param insA_type 4', 'param insA_p1 0.45', 'param insA_p2 0.4', 'param insA_mix 0.55', 'param fxX_type 3', 'param fxX_mix 0.15', 'param fxZ_type 7', 'param fxZ_mix 0.15']
    out += modset(seed, gentle=True, oscs=3)
    out += ['param mod1_type 0', 'param mod1_attack 0', 'param mod1_decay 600', 'param mod1_sustain 0.15', 'param mod1_curve 0.7',   # the pick opens the filter
            'param m09_src 2', 'param m09_dst 39', 'param m09_amt 0.45', 'param m09_via 0']
    return out
