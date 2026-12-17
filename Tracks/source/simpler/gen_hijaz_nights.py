# Hijaz Nights, take 3: rebuilt from scratch. The sung melody re-transcribed from the voice memo at its own tempo (114 BPM), plain C harmonic minor / G Hijaz
# chords that fit it, a maqsum darbuka groove (dum tek - tek dum - tek -) with a light trap kick under it, a C drone, and mostly Nightjar FM sounds:
# clarinet, oboe and talking leads, koto, tonewheel organ, FM strings, harp. Every third lead phrase is a different instrument (trumpet, sitar, harmonica).
NAME = 'hijaz5'; SEED = 53
TYPE = ['intro', 'verse', 'verse', 'build', 'drop', 'drop', 'break_', 'verse', 'build', 'drop', 'drop', 'outro']
_K = lambda n: ('kiwi', n); _M = lambda n: ('mag', n); _H = lambda n: ('hyb', n); _B = lambda n: ('bass', n); _N = lambda n: ('nj', n)
exec(open('../simple/magmod.py').read())
CUSTOMS = {'Sitar Model': ('Pluck', sitar(505))}
PAL = dict(drums='maqsum', bass=[_N('Fretless FM'), _B('Long Tail 808')], chordsA=_N('Tonewheel Organ'), chordsB=_N('Koto'), pad=_N('FM Strings'),
           colour=_N('Harp'), riser=_N('Riser'), impact=_N('Metal Hit'), lo=53, hi=72, bass_lo=28, colour_beats=(0, .5, 1.5, 2, 3),
           dum=_N('FM Tom'), tek=_N('Woodblock'), dum_note=43, tek_note=76, drone=_N('Dark Drone'), drone_notes=(36, 43),
           custom=CUSTOMS, fam=[_N('Clarinet'), _N('Oboe Reed'), _N('Talking Lead')], other=[_N('Solo Trumpet'), _M('Sitar Model'), _N('Harmonica')],
           lead_hi=79, lead_lo=60, break_lyre='Talking Vowels', mid_lyre='VHS Memories')
exec(open('../simple/core.py').read())
