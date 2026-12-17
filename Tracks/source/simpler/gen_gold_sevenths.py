# Gold Sevenths, simpler, from-scratch Magpipes lead basses on the lead, with Nightjar (FM) for the Rhodes, the marimba, the drop bass, the riser and two of the 'different' leads: house, F major, IVmaj7-viiø7-Imaj7-vim7. Rhodes and a stab for chords, one pad, one sparkle, two Bittern basses.
NAME = 'sevens'; SEED = 31
TYPE = ['intro', 'verse', 'build', 'drop', 'break_', 'verse', 'build', 'drop', 'outro']
_K = lambda n: ('kiwi', n); _M = lambda n: ('mag', n); _H = lambda n: ('hyb', n); _B = lambda n: ('bass', n); _C = lambda i: ('cheep', i); _N = lambda n: ('nj', n)
PAL = dict(drums='house', bass=[_B('Velvet Low'), _N('Deep House Bass')], chordsA=_N('Tine Piano'), chordsB=_M('Jackin Stab'), pad=_M('Halo'), colour=_N('Marimba'),
           riser=_N('Riser'), impact=_M('Abduction'), lo=53, hi=72,
           fam=['Torch', 'Rip', 'Scream', 'Streak'], other=[_N('Solo Trumpet'), _H('Singing Organ'), _N('Harmonica')], lead_hi=82)
# the lead: lead basses made from scratch in Magpipes (no preset; 5-6 oscillators each, see leadbass.py), played in the low-mid register.
# Family: one random stack (seed 17) in three versions with different slow modulation plans; every third phrase one of two other random stacks (19, 14).
exec(open('../simple/magmod.py').read()); exec(open('../simple/leadbass.py').read())
PAL['custom'] = {'Lead Bass A1': (None, leadbass(17, 1017)), 'Lead Bass A2': (None, leadbass(17, 2017)), 'Lead Bass A3': (None, leadbass(17, 3017)),
                 'Lead Bass B': (None, leadbass(19, 1019)), 'Lead Bass C': (None, leadbass(14, 1014))}
PAL['fam'] = ['Lead Bass A1', 'Lead Bass A2', 'Lead Bass A3']; PAL['other'] = [_M('Lead Bass B'), _M('Lead Bass C')]
PAL['lead_lo'] = 50; PAL['lead_hi'] = 72
exec(open('../simple/core.py').read())
