# Lead basses made from scratch in Magpipes: no preset, an empty patch built up oscillator by oscillator. A random stack of five or six oscillators
# (a fat main wave, two detuned copies panned apart, a square or saw an octave down for weight, a vowel/formant layer an octave up for bite), legato with
# a little glide, a ladder low-pass that follows the keys, a touch of drive, and a gentle modulation plan (magmod) so it slowly opens and closes.
import random as _r2
_MAIN = [14, 2, 9, 24, 23, 22, 18, 19, 10]       # Bass Growl, Harmonic Sweep, Hard Sync, Acid Saw, Talk Bass, Metal Bass, FM Growl, Rubber, Wavefold
_LOW = [0, 1, 20, 17]                            # Basic Shapes, Pulse Width, Square Stack, Organ Bass
_TOP = [4, 5, 6, 8]                              # Vowels, Choir, Digital FM, Glass
def stack(seed):
    r = _r2.Random(seed); main = r.choice(_MAIN); out = ['param vmode 2', 'param glide %d' % r.randint(40, 90), 'param unison %d' % r.choice((2, 3)),
          'param unidetune %.2f' % r.uniform(.1, .2), 'param unispread .7']
    oscs = [(main, r.uniform(.25, .7), r.choice((0, 0, 3, 5)), 0, 0, .8, 0),                                            # (table, pos, mode, oct, fine, level, pan)
            (main, r.uniform(.2, .8), 0, 0, r.uniform(7, 14), .42, -.6), (r.choice(_MAIN), r.uniform(.2, .8), 0, 0, -r.uniform(7, 14), .42, .6),
            (r.choice(_LOW), r.uniform(.1, .5), 0, -1, 0, .5, 0), (r.choice(_TOP), r.uniform(.2, .7), r.choice((0, 5)), 1, r.uniform(-5, 5), .2, r.uniform(-.3, .3))]
    if r.random() < .6: oscs.append((r.choice(_MAIN), r.uniform(0, 1), 0, 0, r.uniform(-20, 20), .25, r.choice((-.85, .85))))
    for i, (t, p, m, o, f, l, pn) in enumerate(oscs):
        k = i + 1
        out += ['param o%d_on 1' % k, 'param o%d_table %d' % (k, t), 'param o%d_pos %.2f' % (k, p), 'param o%d_mode %d' % (k, m), 'param o%d_a %.2f' % (k, r.uniform(.15, .45)),
                'param o%d_oct %d' % (k, o), 'param o%d_fine %.1f' % (k, f), 'param o%d_level %.2f' % (k, l), 'param o%d_pan %.2f' % (k, pn)]
    out += ['param fil_type 0', 'param fil_mode 0', 'param fil_cutoff %d' % r.randint(1400, 2600), 'param fil_res %.2f' % r.uniform(.15, .35), 'param fil_key 0.5',
            'param amp_attack 4', 'param amp_decay 500', 'param amp_sustain 0.85', 'param amp_release %d' % r.randint(90, 180),
            'param insA_type 4', 'param insA_p1 %.2f' % r.uniform(.15, .3), 'param insA_mix %.2f' % r.uniform(.2, .35), 'param master -8']
    return out, len(oscs)
def leadbass(stack_seed, mod_seed):
    lines, n = stack(stack_seed)
    return lines + modset(mod_seed, gentle=True, oscs=n)
