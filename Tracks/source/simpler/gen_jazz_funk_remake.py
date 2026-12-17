# Jazz Funk Chart - Magpipes Remake, simpler: the same chart and tune, swung funk drums, talking Magpipes leads.
NAME = 'jfr'; SEED = 32
TYPE = ['intro', 'verse', 'verse', 'build', 'drop', 'drop', 'break_', 'break_', 'verse', 'build', 'drop', 'drop', 'break_', 'drop', 'drop']
_K = lambda n: ('kiwi', n); _M = lambda n: ('mag', n); _H = lambda n: ('hyb', n); _B = lambda n: ('bass', n); _C = lambda i: ('cheep', i)
PAL = dict(drums='funk', swing=True, bass=[_B('Funk Pluck'), _B('Thumb Bass')], chordsA=_M('Minor Seven'), chordsB=_C(54), pad=_M('Nebula'), colour=_M('Garage Bell'),
           riser=_M('Riser'), impact=_M('Abduction'), lo=55, hi=74, bass_lo=31,
           fam=['Talk Box', 'Wah Talk', 'Voice Box', 'Yapper'], other=[_M('Torch'), _K('Melodica'), _H('Plucked Voice')], lead_hi=84, lead_lo=60,
           break_lyre='VHS Memories', mid_lyre='Lo-Fi Hip Hop')
exec(open('../simple/core.py').read())
