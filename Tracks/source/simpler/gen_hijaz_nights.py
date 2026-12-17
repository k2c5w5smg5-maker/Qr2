# Hijaz Nights, take 2: all-new sounds (two modelled on a sitar and an electric guitar), faster (112 BPM), the parts swapped into different sections, and a lead family of four Magpipes patches that each
# use all 8 wavetable oscillators (built on the Rip lead: two sub layers, one octave up, the rest detuned and spread, each on its own wavetable).
NAME = 'hijaz'; SEED = 44
TYPE = ['intro', 'verse', 'verse', 'build', 'drop', 'break_', 'verse', 'drop', 'outro']
_K = lambda n: ('kiwi', n); _M = lambda n: ('mag', n); _H = lambda n: ('hyb', n); _B = lambda n: ('bass', n); _C = lambda i: ('cheep', i)
def _eight(tables, poss, modes=(3, 0, 0, 0, 0, 0, 0, 0)):
    octs = (0, -1, 0, 0, 1, -1, 0, 0); fine = (0, 9, -7, 12, -11, 5, -4, 7); lvl = (.8, .5, .38, .38, .26, .32, .3, .3); pan = (0, 0, -.6, .6, -.3, .3, -.8, .8)
    out = ['param unison 3', 'param unidetune 0.18']
    for i in range(8):
        o = i + 1
        out += ['param o%d_on 1' % o, 'param o%d_table %d' % (o, tables[i]), 'param o%d_pos %.2f' % (o, poss[i]), 'param o%d_mode %d' % (o, modes[i]),
                'param o%d_oct %d' % (o, octs[i]), 'param o%d_fine %d' % (o, fine[i]), 'param o%d_level %.2f' % (o, lvl[i]), 'param o%d_pan %.1f' % (o, pan[i])]
    return out
exec(open('../simple/magmod.py').read())
# the lead family: four 8-oscillator patches on the Rip lead, each with its own full modulation plan (all 4 envelopes, all 4 LFOs, cross-modulated)
CUSTOMS = {'Eight A': ('Rip', _eight((0, 4, 5, 8, 2, 12, 7, 15), (.39, .3, .5, .2, .6, .4, .7, .3)) + modset(101)),
           'Eight B': ('Rip', _eight((5, 4, 8, 0, 12, 2, 15, 7), (.5, .6, .3, .4, .2, .7, .5, .35)) + modset(202)),
           'Eight C': ('Rip', _eight((2, 8, 0, 5, 7, 4, 12, 10), (.3, .45, .6, .25, .55, .35, .4, .2)) + modset(303)),
           'Eight D': ('Rip', _eight((12, 5, 4, 8, 0, 15, 2, 7), (.45, .25, .4, .65, .3, .5, .6, .4)) + modset(404))}
FAMILY = list(CUSTOMS)
# sounds modelled on real instruments, plus the organ chords and the pad with gentler modulation plans of their own
CUSTOMS.update({'Sitar Model': ('Pluck', sitar(505)), 'Electric Guitar Model': ('Pluck', eguitar(606) + ['param master -10']),
                'Organ Tide': ('Dirty Organ', modset(707, gentle=True, oscs=2)), 'Aurora Tide': ('Aurora', modset(808, gentle=True, oscs=2))})
import os as _os, json as _json
if _os.environ.get('DUMP_CUSTOMS'): _json.dump(CUSTOMS, open('customs.json', 'w')); raise SystemExit
PAL = dict(drums='trap', flip=True, bass=[_B('Trap Glide'), _B('Knock 808')], chordsA=_K('Chorus Keys'), chordsB=_M('Organ Tide'), pad=_M('Aurora Tide'),
           colour=_K('Harp Glint'), riser=_K('Sky Riser'), impact=_K('Drop Impact'), lo=53, hi=72, bass_lo=28, colour_beats=(0, .75, 1.5, 2, 3),
           custom=CUSTOMS, fam=FAMILY, other=[_M('Sitar Model'), _M('Electric Guitar Model'), _H('Plucked Voice')], bpm=112, lead_hi=79, lead_lo=58,
           lead_on=('verse', 'drop', 'break_', 'build'), break_lyre='Talking Vowels', mid_lyre='VHS Memories')
exec(open('../simple/core.py').read())
