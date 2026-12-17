# Gold Sevenths, simpler: house, F major, IVmaj7-viiø7-Imaj7-vim7. Rhodes and a stab for chords, one pad, one sparkle, two Bittern basses.
NAME = 'sevens'; SEED = 31
TYPE = ['intro', 'verse', 'build', 'drop', 'break_', 'verse', 'build', 'drop', 'outro']
_K = lambda n: ('kiwi', n); _M = lambda n: ('mag', n); _H = lambda n: ('hyb', n); _B = lambda n: ('bass', n); _C = lambda i: ('cheep', i)
PAL = dict(drums='house', bass=[_B('Velvet Low'), _B('Pump Bass')], chordsA=_C(107), chordsB=_M('Jackin Stab'), pad=_M('Halo'), colour=_K('Sparkle Arp'),
           riser=_M('Riser'), impact=_M('Abduction'), lo=53, hi=72,
           fam=['Cutter', 'Rip', 'Scream', 'Streak'], other=[_K('Square Glide'), _H('Singing Organ'), _M('Organ Bell')], lead_hi=82)
exec(open('../simple/core.py').read())
