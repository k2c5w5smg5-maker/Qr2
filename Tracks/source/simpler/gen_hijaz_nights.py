# Hijaz Nights, simpler: the sung melody, trap half-time at 105, organs and pads, 808s from Bittern.
NAME = 'hijaz'; SEED = 33
TYPE = ['intro', 'verse', 'verse', 'build', 'drop', 'break_', 'verse', 'drop', 'outro']
_K = lambda n: ('kiwi', n); _M = lambda n: ('mag', n); _H = lambda n: ('hyb', n); _B = lambda n: ('bass', n); _C = lambda i: ('cheep', i)
PAL = dict(drums='trap', bass=[_B('Fat 808'), _B('Long Tail 808')], chordsA=_C(54), chordsB=_K('Organ Halo'), pad=_K('Heaven Pad'), colour=_K('Kalimba Sky'),
           riser=_M('Riser'), impact=_M('Abduction'), lo=53, hi=72, bass_lo=28, colour_beats=(0, 1, 1.5, 3),
           fam=['Beam', 'Torch', 'Glow', 'Streak'], other=[_K('Sitar'), _H('Singing Organ'), _K('Gamelan')], lead_hi=79, lead_lo=58, lead_on=('verse', 'drop', 'break_', 'build'),
           break_lyre='Grain Cloud', mid_lyre='Lush Chorus')
exec(open('../simple/core.py').read())
