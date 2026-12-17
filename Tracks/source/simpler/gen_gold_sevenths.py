# Gold Sevenths, simpler, with Nightjar (FM) for the Rhodes, the marimba, the drop bass, the riser and two of the 'different' leads: house, F major, IVmaj7-viiø7-Imaj7-vim7. Rhodes and a stab for chords, one pad, one sparkle, two Bittern basses.
NAME = 'sevens'; SEED = 31
TYPE = ['intro', 'verse', 'build', 'drop', 'break_', 'verse', 'build', 'drop', 'outro']
_K = lambda n: ('kiwi', n); _M = lambda n: ('mag', n); _H = lambda n: ('hyb', n); _B = lambda n: ('bass', n); _C = lambda i: ('cheep', i); _N = lambda n: ('nj', n)
PAL = dict(drums='house', bass=[_B('Velvet Low'), _N('Deep House Bass')], chordsA=_N('Tine Piano'), chordsB=_M('Jackin Stab'), pad=_M('Halo'), colour=_N('Marimba'),
           riser=_N('Riser'), impact=_M('Abduction'), lo=53, hi=72,
           fam=['Torch', 'Rip', 'Scream', 'Streak'], other=[_N('Solo Trumpet'), _H('Singing Organ'), _N('Harmonica')], lead_hi=82)
exec(open('../simple/core.py').read())
