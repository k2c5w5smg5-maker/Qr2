# Celestial Ultra II: a new piece in the style of the Ultra Megamix and the Celestial mixes.
# 140 BPM, sixteen 8-bar scenes (cel / trap / dub / two-step), every scene on ii-V-I or i-IV-V, a new set of sounds every scene.
# Writes one score per (role, sound) and meta.json for the mix.
import json, random, itertools, os
random.seed(11)
BPM = 140; SB = 8; SW = 0.03
K = lambda n: ('kiwi', n); C = lambda i: ('cheep', i); B = lambda n: ('bass', n); H = lambda n: ('hyb', n)
NAMES = ['C', 'Db', 'D', 'Eb', 'E', 'F', 'F#', 'G', 'Ab', 'A', 'Bb', 'B']
MIN = [0, 2, 3, 5, 7, 8, 10]; MAJ = [0, 2, 4, 5, 7, 9, 11]
# chord kinds: the chord's notes and the scale a melody uses over it (both as semitones above the chord's root)
CH = {'m9': ([0, 3, 7, 10, 14], [0, 2, 3, 5, 7, 9, 10]), 'm69': ([0, 3, 7, 9, 14], [0, 2, 3, 5, 7, 9, 10]), 'o': ([0, 3, 6, 10], [0, 1, 3, 5, 6, 8, 10]),
      '7b9': ([0, 4, 7, 10, 13], [0, 1, 4, 5, 7, 8, 10]), '9': ([0, 4, 7, 10, 14], [0, 2, 4, 5, 7, 9, 10]), '13': ([0, 4, 10, 14, 21], [0, 2, 4, 5, 7, 9, 10]),
      '7': ([0, 4, 7, 10], [0, 1, 4, 5, 7, 8, 10]), 'M9': ([0, 4, 7, 11, 14], [0, 2, 4, 5, 7, 9, 11]), '69': ([0, 4, 7, 9, 14], [0, 2, 4, 5, 7, 9, 11])}
SUFFIX = {'m9': 'm9', 'm69': 'm6/9', 'o': 'm7b5', '7b9': '7b9', '9': '9', '13': '13', '7': '7', 'M9': 'maj9', '69': '6/9'}
# the only progressions used: ii-V-I (minor and major) and i-IV-V in three orders. (semitones above the key note, chord kind) per bar
PROG = {'251m': [(2, 'o'), (7, '7b9'), (0, 'm9'), (0, 'm69')], '251M': [(2, 'm9'), (7, '13'), (0, 'M9'), (0, '69')],
        '145a': [(0, 'm9'), (0, 'm9'), (5, '9'), (7, '7')], '145b': [(0, 'm9'), (5, '9'), (7, '7'), (0, 'm9')], '145c': [(0, 'm9'), (5, '9'), (0, 'm9'), (7, '7')]}
PNAME = {'251m': 'ii-V-i', '251M': 'ii-V-I', '145a': 'i-i-IV-V', '145b': 'i-IV-V-i', '145c': 'i-IV-i-V'}
# sounds whose strongest pitch is not the played key: octaves above (+) or below (-) it. Every note below is written at the pitch it should sound.
OCT = {K('Talk Lead'): 1, K('Vocal Lead'): 1, K('Vox Cloud'): 1, K('Fog Choir'): 1, K('Music Box'): 1, K('Ooh Chop'): 1, K('Wub Stab'): 1,
       K('Vocal Chop'): 1, C(138): 1, C(111): 1, C(169): 2, C(170): 2, C(173): 2, C(68): 1, C(51): 1, C(167): -1}
ZERO808 = {'Fat 808', 'Long Tail 808', 'Knock 808', '808 Slide', 'Trap Glide', 'Bouncy 808'}      # these sound at the played key; every other bass an octave below it

# melodies: one string per bar, "degree/beats" in the key's scale (0 = the key note at `base`), "-" is a rest
SC = [
 dict(st='cel', key=2, mode='m', pr='251m', base=74, pad=[K('Heaven Pad'), C(119)], keys=C(107), lead=K('Fold Flute'), pluck=K('Harp Glint'), arp=2, twk=C(45), bass=K('Velvet Sub'),
      run=C(107), runs='scale', chimes=1,
      mel=["-/1 -4/1 -2/1 0/1", "1/2.5 -1/.5 -2/1", "-3/3 -3/.5 -1/.5", "1/1 0/1 -/2", "-/1 -2/1 0/1 3/1", "5/1.5 4/1.5 1/1", "2/3 1/1", "0/3 -/1"]),
 dict(st='trap', key=2, mode='m', pr='145a', base=74, pad=[K('Velvet Strings')], keys=C(82), gate=0, lead=K('Silk Whistle'), pluck=K('Star Pluck'), arp=0, chop=K('Ooh Chop'), chp=0,
      b808=B('Fat 808'), bshape=K('Purr Bass'), kick='bd_tek', sn=('drum_snare_hard', 'perc_snap'), bell=K('FM Bell'),
      mel=["", "", "0/.75 2/.75 0/.5 -2/2", "1/.75 3/.75 1/.5 -1/2", "4/1.5 2/.5 1/.5 0/.5 -1/1", "-3/1.5 -1/.5 0/2", "0/.75 2/.75 3/.5 5/1 4/1", "3/.75 1/.75 -1/.5 1/1 -/1"]),
 dict(st='dub', key=2, mode='m', pr='145b', base=74, pad=[K('Aurora')], stab=K('Rave Angel'), lead=K('Talk Lead'), pluck=K('Gamelan'), arp=1,
      gr=dict(A=B('Yoi Yoi'), B=B('Bear Growl'), C=B('Glass Wob'), D=K('Liquid Growl'), Z=B('Space Zap')), seq=[6, 0, 6, 1, 0, 2, 5, 3],
      mel=["", "-/2 -4/.5 -2/.5 0/.5 -2/.5", "", "-/2 0/.5 -1/.5 -3/1", "", "-/2 0/.5 -2/.5 -3/.5 -5/.5", "", "-/2 2/.5 1/.5 0/1"]),
 dict(st='cel', key=5, mode='M', pr='251M', base=65, pad=[K('Glass Cathedral'), C(181)], keys=K('Silk Keys'), lead=C(138), pluck=K('Kalimba Sky'), arp=5, twk=C(169), bass=B('Velvet Low'),
      run=K('Silk Keys'), runs='thirds', chimes=1, extra=H('Half and Half'),
      mel=["5/1.5 7/.5 9/2", "8/1 6/1 5/2", "4/.5 5/.5 6/.5 8/.5 9/2", "8/1 7/1 -/2", "10/1.5 9/.5 7/2", "6/1 8/1 9/1.5 8/.5", "6/2 4/1 2/1", "1/1 2/2 -/1"]),
 dict(st='trap', key=7, mode='m', pr='145c', base=67, pad=[K('Organ Halo')], keys=C(108), gate=1, lead=K('Square Glide'), pluck=K('Moon Bell'), arp=4, chop=K('Vocal Chop'), chp=1,
      b808=B('Long Tail 808'), bshape=K('Deep Pulse'), kick='bd_haus', sn=('sn_dolf', 'perc_snap2'),
      mel=["", "", "7/1 6/.5 4/.5 6/.5 4/.5 2/1", "3/1.5 4/.5 6/2", "7/2 9/1 8/1", "7/.75 5/.75 4/.5 2/2", "2/.5 4/.5 6/.5 7/.5 9/2", "8/1 6/1 4/1 -/1"]),
 dict(st='dub', key=7, mode='m', pr='145a', base=67, pad=[K('Night Drone')], stab=K('Choir Stab'), lead=K('Neon Sync'), pluck=K('Digi Mallet'), arp=3,
      gr=dict(A=B('Talk Box'), B=B('Howler'), C=B('Triplet Wob'), D=K('Halo Wobble'), Z=B('Laser Drop')), seq=[2, 4, 0, 7, 2, 1, 6, 5],
      mel=["", "-/2 2/.5 4/.5 2/.5 0/.5", "", "-/2 3/.5 1/.5 -1/1", "", "-/2 4/.25 4/.25 -/.5 6/.5 4/.5", "", "-/1 -1/.5 1/.5 3/.5 4/.5 -/1"]),
 dict(st='cel', key=10, mode='M', pr='251M', base=70, pad=[K('Angel Breath'), K('Warm Strings')], keys=C(107), lead=K('Melodica'), pluck=C(127), arp=6, twk=C(111), bass=K('Velvet Sub'),
      run=C(107), runs='thirds', chimes=0, kickin=1,
      mel=["-/.5 2/.5 3/.5 5/1.5 3/1", "2/1.5 1/.5 -1/2", "-/.5 0/.5 1/.5 2/.5 4/2", "5/1 4/1 -/2", "7/1.5 5/.5 3/1 2/1", "3/1 2/.5 3/.5 6/2", "6/1.5 4/.5 2/1 1/1", "0/3 -/1"]),
 dict(st='two', key=0, mode='m', pr='145b', base=72, pad=[K('Pulse Tide')], keys=C(82), lead=C(188), pluck=K('Comb Pluck'), arp=8, chop=K('Glitch Bits'), chp=2, bass=B('Thumb Bass'),
      answer=C(112), kick='bd_haus', sn=('elec_snare', 'perc_snap'),
      mel=["4/.5 -/.5 2/.5 4/.5 6/1 4/1", "5/.5 4/.5 2/.5 0/.5 -2/2", "-1/.333 1/.333 3/.334 4/1 3/.5 1/.5 -1/1", "0/1.5 2/.5 1/2",
           "-/.5 0/.5 2/.5 4/.5 6/1 4/1", "5/1 7/.5 5/.5 4/.5 2/.5 0/1", "1/.5 3/.5 4/.5 6/.5 8/1 6/.5 4/.5", "7/1 4/1 2/1 0/1"]),
 dict(st='trap', key=0, mode='m', pr='251m', base=72, pad=[K('Silver Lining')], keys=K('Chorus Keys'), gate=2, lead=K('Siren Angel'), pluck=C(68), arp=7, chop=K('Wub Stab'), chp=3,
      b808=K('Glide 808'), bshape=B('Ooh Aah'), kick='bd_tek', sn=('drum_snare_hard', 'perc_snap'), double=K('FM Bell'),
      mel=["", "", "4/2 2/2", "1/3 0/1", "3/2 5/2", "6/2 5/1 3/1", "4/3 6/1", "7/2 -/2"]),
 dict(st='dub', key=0, mode='m', pr='145a', base=72, pad=[K('Digital Dawn')], stab=K('Rave Angel'), lead=K('Ribbon Sync'), pluck=K('Hex Pluck'), arp=10,
      gr=dict(A=B('Hungry Growl'), B=B('Vowel Roll'), C=B('Riddim One'), D=K('Neuro Silk'), E=K('Stair Stepper'), Z=B('Space Zap')), seq=[1, 5, 4, 3, 7, 0, 2, 6],
      mel=["", "-/2 0/.5 -1/.5 0/.5 2/.5", "", "-/2 4/.5 3/.5 1/.5 -1/.5", "", "-/2 4/.75 2/.75 0/.5", "", "-/1 1/.5 3/.5 4/1 -/1"]),
 dict(st='cel', key=3, mode='M', pr='251M', base=63, pad=[K('Starfield'), K('Warm Blanket')], keys=C(201), lead=K('Hollow Whistle'), pluck=K('Rain Bell'), arp=11, twk=C(170), bass=B('Glide Sine'),
      run=K('Sitar'), runs='scale', chimes=1, bowl=1,
      mel=["9/2 7/1 5/1", "6/1.5 8/.5 9/2", "8/1 9/1 11/2", "9/2 -/2", "10/1.5 9/.5 8/1 7/1", "6/2 5/1 4/1", "2/1 4/1 6/2", "7/3 -/1"]),
 dict(st='trap', key=5, mode='m', pr='145b', base=65, pad=[K('Breathing Pad'), K('Tilt Swell')], keys=C(107), gate=3, lead=C(5), pluck=K('Glass Pluck'), arp=9, chop=H('Plucked Voice'), chp=4,
      b808=B('Knock 808'), bshape=K('Formant Yawn'), kick='bd_haus', sn=('sn_dolf', 'perc_snap2'),
      mel=["", "", "8/.5 10/.5 11/1 10/.5 8/.5 6/1", "7/1.5 9/.5 8/2", "4/.5 6/.5 7/1 9/1 7/1", "9/1.5 7/.5 5/2", "6/1 8/1 10/1 8/1", "7/2 4/1 -/1"]),
 dict(st='dub', key=5, mode='m', pr='145a', base=65, pad=[K('Vox Cloud')], stab=K('Choir Stab'), lead=K('Vocal Lead'), pluck=C(65), arp=3,
      gr=dict(A=B('Yoi Talker'), B=B('Chewer'), C=B('Dotted Wob'), D=K('Sync Snarl'), E=B('Monster'), Z=B('Space Zap')), seq=[4, 0, 7, 2, 3, 5, 1, 6],
      mel=["", "-/2 7/.5 9/.5 7/.5 6/.5", "", "-/2 8/.5 6/.5 4/1", "", "-/2 4/.5 6/.5 7/1", "", "-/1 4/.5 6/.5 8/.5 10/.5 -/1"]),
 dict(st='cel', key=5, mode='M', pr='251M', base=65, pad=[K('Fog Choir'), K('Comb Mist')], keys=C(26), lead=K('Silk Whistle'), double=K('Vibra Glass'), pluck=K('Music Box'), arp=2, twk=C(51),
      bass=K('Velvet Sub'), run=C(26), runs='scale', chimes=1, extra=H('Slow Motion'), handpan=C(174), kickin=1,
      mel=["7/1 8/1 10/2", "9/1.5 8/.5 6/2", "4/1 6/1 8/1 9/1", "11/2 -/2", "10/1.5 9/.5 8/1 7/1", "6/1 5/1 3/2", "2/.5 4/.5 6/1 8/2", "7/3 -/1"]),
 dict(st='trap', key=2, mode='m', pr='145c', base=74, pad=[K('Heaven Pad'), K('Tidal Pad')], keys=C(82), gate=4, lead=K('Fold Flute'), double=K('Melodica'), pluck=K('Kiwi Arp'), arp=0, chop=K('Vocal Chop'), chp=0,
      b808=B('808 Slide'), bshape=B('Wah Wah'), kick='bd_tek', sn=('drum_snare_hard', 'perc_snap'),
      mel=["", "", "-3/.5 -1/.5 0/1 2/1 0/1", "1/1.5 -1/.5 -3/2", "4/2 2/.5 1/.5 0/1", "-2/1 0/1 2/1 3/1", "4/1.5 6/.5 4/1 2/1", "1/2 -1/1 -/1"]),
 dict(st='dub', key=2, mode='m', pr='145b', base=74, pad=[K('Aurora'), H('Singing Organ')], stab=K('Rave Angel'), stab2=K('Choir Stab'), lead=K('Talk Lead'), soar=K('Starlight Lead'), pluck=K('Gamelan'), arp=7,
      gr=dict(A=B('Bear Growl'), B=B('Yoi Yoi'), C=B('Neuro Spine'), D=K('Liquid Growl'), E=B('Synapse'), F=K('Halo Wobble'), Z=B('Space Zap')), seq=[0, 1, 2, 3, 4, 5, 7, 6],
      mel=["", "-/2 2/.5 0/.5 -2/.5 0/.5", "", "-/2 4/.5 2/.5 0/1", "", "-/2 -2/.5 0/.5 2/.5 3/.5", "", "-/4"],
      soarmel=["", "", "", "", "4/4", "5/2 3/2", "4/2 1/2", "0/2 -/2"]),
]
NS = len(SC); BARS = NS * SB; END = BARS * 4.0
ARPS = [[0, 1, 2, 3, 4, 3, 2, 1, 0, 1, 2, 3, 4, 5, 4, 2], [0, None, 2, None, 4, None, 2, 1, None, 2, None, 4, 5, None, 4, 2], [0, 2, 4, 2, 1, 3, 5, 3],
        [0, 2, 4, 0, 2, 4, 0, 3, 1, 3, 5, 1, 3, 5, 1, 4], [4, 3, 2, 1, 4, 3, 2, 0], [0, None, None, 3, None, None, 2, None, None, 4, None, None, 3, None, 1, None],
        [0, 4, 1, 5, 2, 6, 3, 7], [0, 1, 2, 4, None, 4, 2, 1, 0, 1, 2, 4, None, 5, 4, 2], [None, 2, 4, None, 2, 4, None, 1, None, 3, 5, None, 3, 5, None, 2],
        [0, 2, 4, 5, 4, 2, 1, 3, 5, 6, 5, 3], [0, None, 4, 2, None, 4, None, 2, 0, None, 5, 2, None, 4, None, 3], [5, 4, 2, 0, None, None, 5, 4, 2, 1, None, None, 6, 5, 4, 2]]
GATES = [[0, .75, 1.5, 2.5, 3.25], [0, 1, 1.75, 2.5, 3.5], [.5, 1.25, 2, 2.75, 3.5], [0, .5, 1.5, 2, 3, 3.5], [0, .75, 1.5, 2.25, 3, 3.5]]
CHOPS = [((1, 1.25, 3.5), (.5, 3, 3.25)), ((.75, 1.5, 3.75), (1.25, 2.75, 3.5)), ((1.5, 1.75, 3), (.5, .75, 3.5)), ((.5, 1.25, 2.75), (1, 3.25, 3.75)), ((1, 1.75, 3.25), (.25, 1.5, 3.5))]
KICKT = [[0, .75, 2.5], [0, 1.5, 2.75, 3.5], [0, .75, 2.5, 3.25], [0, 1.5, 2.5, 3.75]]
KICKD = [[0, 2.5], [0, 1.5, 2.75], [0, .75, 2.5], [0, 1.5, 3.5]]
# dubstep bass bars: (beat, beats long, voice). S is the sine sub by itself, Z a short zap, the letters are the scene's growls and wobbles
CELLS = [[(0, 1.0, 'A'), (1, .5, 'B'), (1.5, .5, 'B'), (2, 1.5, 'C'), (3.5, .5, 'Z')],
         [(0, .5, 'A'), (.5, .5, 'A'), (1, 1.0, 'D'), (2, .75, 'B'), (2.75, .75, 'B'), (3.5, .5, 'A')],
         [(0, 2.0, 'C'), (2, .5, 'A'), (2.5, .5, 'Z'), (3, 1.0, 'D')],
         [(0, .333, 'B'), (.333, .333, 'B'), (.667, .333, 'B'), (1, 1.0, 'A'), (2, .5, 'D'), (2.5, .5, 'D'), (3, .5, 'A')],
         [(0, 1.5, 'D'), (1.5, .5, 'A'), (2, 1.0, 'C'), (3, .25, 'B'), (3.25, .25, 'B'), (3.5, .5, 'B')],
         [(0, .75, 'A'), (.75, .75, 'A'), (1.5, .5, 'Z'), (2, 2.0, 'B')],
         [(0, 1.0, 'S'), (1, 1.0, 'A'), (2, 1.0, 'S'), (3, 1.0, 'D')],
         [(0, .5, 'C'), (.5, .5, 'C'), (1, .5, 'C'), (1.5, .5, 'A'), (2, 1.0, 'D'), (3, .5, 'B')]]
# stutters (Woodpecker): scene -> (bar 1-8, beat, beats long, slice size, extras). slice: 2 = 1/32, 3 = 1/16T, 4 = 1/16, 5 = 1/8T, 6 = 1/16D, 7 = 1/8, 10 = 1/4
GL = {1: [(4, 3.0, 1.0, 7, {}), (8, 2.0, 1.5, 4, {'roll': 1.0})], 2: [(2, 3.5, .5, 2, {}), (4, 3.0, 1.0, 4, {'pitch': -12}), (6, 3.0, 1.0, 5, {})],
      4: [(4, 3.0, 1.0, 5, {}), (8, 2.5, 1.0, 4, {})], 5: [(2, 3.0, 1.0, 7, {'reverse': 1}), (4, 2.0, 2.0, 10, {}), (6, 3.5, .5, 2, {})],
      7: [(4, 3.0, 1.0, 4, {}), (8, 3.0, 1.0, 3, {'roll': .8})], 8: [(4, 3.0, .5, 2, {}), (8, 2.0, 1.5, 7, {'roll': .8, 'pitch': 7})],
      9: [(2, 3.0, 1.0, 6, {}), (4, 2.0, 2.0, 7, {'roll': 1.0}), (6, 3.5, .5, 2, {})], 11: [(4, 3.0, 1.0, 10, {'reverse': 1}), (8, 3.0, .5, 3, {})],
      12: [(2, 3.5, .5, 2, {}), (4, 3.0, 1.0, 4, {'pitch': -12}), (6, 2.0, 2.0, 5, {'roll': .7})], 14: [(4, 3.0, 1.0, 7, {}), (8, 2.0, 1.5, 4, {'roll': 1.0, 'pitch': 12})],
      15: [(2, 3.5, .5, 2, {}), (4, 2.0, 2.0, 10, {'reverse': 1}), (6, 3.0, 1.0, 4, {'roll': -1.0})]}
STOPS = {1: [(8, 3.5, 4.0)], 4: [(8, 3.5, 4.0)], 8: [(4, 3.5, 4.0), (8, 3.5, 4.0)], 11: [(8, 3.5, 4.0)], 14: [(8, 3.5, 4.0)]}      # silences: scene -> (bar, from beat, to beat)
TAPES = {2: (8, 2.0, 2.0), 5: (8, 3.0, 1.0), 9: (8, 2.0, 2.0), 12: (8, 3.0, 1.0), 15: (8, 2.0, 2.0)}                            # tape stops: scene -> (bar, beat, beats long)
WOB = {2: 1.0, 4: 2.0 / 3, 5: .5, 9: 2.0 / 3, 11: 1.0, 12: 1.0, 15: .5}                                                           # the soft filter wobble over bars 5-6: scene -> beats per wobble
CRUSH = {9: 7}                                                                                                                    # bit crush over one bar: scene -> bar

EV = {}; D = {}; KICKS = []; glitch = []; stops = []; tapes = []; EXTRA = {}; report = []
def add(role, inst, t, ln, note, vel):
    note = int(note) - 12 * OCT.get(inst, 0)
    si = min(int(t / (SB * 4.0) + 1e-6), NS)
    EV.setdefault((role,) + inst + (si,), []).append((round(t - si * SB * 4.0, 4), round(max(ln, .05), 4), note, int(max(1, min(127, vel)))))
def addb(role, inst, t, ln, snd, vel):          # a bass note given as the pitch that should sound (39..50 is 78..147 Hz)
    add(role, inst, t, ln, snd + (0 if inst[1] in ZERO808 else 12), vel)
def d(k, t, g=1.0): D.setdefault(k, []).append((round(t, 4), round(g, 3)))
def sroot(pc): return 39 + (pc - 39) % 12        # the bass's sounding root: 78 to 147 Hz
def chord_at(sc, lb): off, kind = PROG[sc['pr']][lb % 4]; return ((sc['key'] + off) % 12, kind)
def voice(root, kind, prev, lo=55, hi=75):       # the chord's upper notes (the bass has the root), placed as close as possible to the last chord
    pcs = [(root + t) % 12 for t in CH[kind][0][1:]]
    if len(pcs) < 4: pcs.append(root)
    best = None
    for combo in itertools.product(*[[n for n in range(lo, hi + 1) if n % 12 == pc] for pc in pcs]):
        v = sorted(combo); gaps = [b - a for a, b in zip(v, v[1:])]
        if min(gaps) < 1 or v[-1] - v[0] > 15: continue
        cost = sum(abs(a - b) for a, b in zip(v, prev)) if prev else 4 * abs(sum(v) / 4.0 - 65)
        cost += 2 * sum(1 for g in gaps if g == 1) + (3 if gaps[0] <= 2 else 0)
        if best is None or cost < best[0]: best = (cost, v)
    return best[1]
def parse(s):
    out = []; t = 0.0
    for tok in s.split():
        a, b = tok.split('/'); ln = float(b)
        if a != '-': out.append((t, ln, int(a)))
        t += ln
    assert abs(t - 4.0) < 0.01 or not s, (s, t)
    return out
def pitch(sc, deg): scale = MIN if sc['mode'] == 'm' else MAJ; return sc['base'] + scale[deg % 7] + 12 * (deg // 7)
def adapt(p, root, kind, structural):            # a written melody note, moved (by a semitone or two at most) so it belongs to the bar's chord
    tones, scale = CH[kind]; spc = {(root + s) % 12 for s in scale}; tpc = {(root + t) % 12 for t in tones} | {(root + scale[4]) % 12}
    if kind == 'o': tpc.add((root + 5) % 12)
    if p % 12 not in spc:
        guide = {(root + tones[1]) % 12, (root + tones[2 if kind == '13' else 3]) % 12}
        c = [p + k for k in (-1, 1) if (p + k) % 12 in spc]; gt = [x for x in c if x % 12 in guide]; ct = [x for x in c if x % 12 in tpc]; p = (gt or ct or c or [p])[0]
    if structural and p % 12 not in tpc:
        for k in (-1, 1, -2, 2):
            if (p + k) % 12 in tpc: p += k; break
    return p
def melody(role, inst, sc, t0, bars, vel=100, shift=0, double=None, dfrom=0):
    ok = n = 0; names = []
    for lb, s in enumerate(bars):
        root, kind = chord_at(sc, lb); row = []
        for bt, ln, deg in parse(s):
            st = ln >= 1.0 or abs(bt % 2) < 0.01; p = adapt(pitch(sc, deg), root, kind, st)
            add(role, inst, t0 + lb * 4 + bt, ln * .97, p + shift, vel if st else vel - 8)
            if double and lb >= dfrom: add('double', double, t0 + lb * 4 + bt, ln * .97, p + shift + (12 if double == K('FM Bell') else 0), vel - 20)
            tpc = {(root + t) % 12 for t in CH[kind][0]} | {(root + CH[kind][1][4]) % 12} | ({(root + 5) % 12} if kind == 'o' else set())
            if st: n += 1; ok += p % 12 in tpc
            row.append(NAMES[p % 12] + str(p // 12 - 1))
        if row: names.append('%s%s: %s' % (NAMES[root], SUFFIX[kind], ' '.join(row)))
    return ok, n, names
def run(inst, t, now, nxt, up, kind, reg=77):    # a slow jazz run over the last two beats of a bar, landing on a chord note of the next bar
    scale = {(now[0] + s) % 12 for s in CH[now[1]][1]}; ladder = [m for m in range(52, 100) if m % 12 in scale]
    good = [(nxt[0] + t_) % 12 for t_ in CH[nxt[1]][0][1:4]]
    target = min([m for m in range(reg - 7, reg + 8) if m % 12 in good], key=lambda m: abs(m - (reg + (3 if up else -3))))
    below = [i for i, m in enumerate(ladder) if m < target]; above = [i for i, m in enumerate(ladder) if m > target]
    if kind == 'scale': idx = below[-5:] if up else above[:5][::-1]
    else: i = below[-1] if up else above[0]; s = -1 if up else 1; idx = [i + 3 * s, i + s, i + 2 * s, i, i + s]
    for k, bt in enumerate((2.0, 2.5, 3.0, 3.3333, 3.6667)):
        add('run', inst, t + bt, (.5 if k < 3 else .3333) * .95, ladder[idx[k]], 84 + 4 * k)
    add('run', inst, t + 4.0, 1.4, target, 100)

prev = None; chart = []; melcheck = [0, 0]
for si, sc in enumerate(SC):
    st = sc['st']; t0 = si * SB * 4.0; nxt = SC[si + 1] if si + 1 < NS else None; rng = random.Random(100 + si)
    loud_next = nxt is not None and nxt['st'] != 'cel'
    chart.append('%2d %-4s %s %s  %-9s %s' % (si + 1, st, NAMES[sc['key']], 'minor' if sc['mode'] == 'm' else 'major', PNAME[sc['pr']],
                                              ' | '.join(NAMES[chord_at(sc, b)[0]] + SUFFIX[chord_at(sc, b)[1]] for b in range(4))))
    voic = []
    for lb in range(SB):
        root, kind = chord_at(sc, lb); prev = voice(root, kind, prev); voic.append(prev)
    for lb in range(SB):
        t = t0 + lb * 4; c = lb % 4; root, kind = chord_at(sc, lb); v = voic[lb]; last = lb == SB - 1; sr = sroot(root)
        ladder = v + [x + 12 for x in v] + [v[0] + 24]
        # ---- pads: the voiced chord and its root underneath ---------------------------------------------------------------------
        for p in sc['pad']:
            for n in [48 + (root - 48) % 12] + v: add('pad', p, t, 3.96, n, 76)
        if 'extra' in sc:
            for n in v[1:]: add('pad', sc['extra'], t, 3.96, n, 70)
        # ---- keys ---------------------------------------------------------------------------------------------------------------
        if st == 'cel':
            for i, n in enumerate([48 + (root - 48) % 12] + v): add('keys', sc['keys'], t + i * .06, 3.6 - i * .06, n, 82 - 3 * i)      # a slow strum
            for n in v[1:]: add('keys', sc['keys'], t + 2.5, 1.2, n + 12, 68)
        elif st == 'trap':                                                                                                             # gated chords
            for i, bt in enumerate(GATES[sc['gate']]):
                if lb >= 1 or i == 0:
                    for n in v: add('keys', sc['keys'], t + bt, .34, n, 96 - 10 * (i % 2) - 6 * (i > 2))
        elif st == 'two':                                                                                                              # a Charleston comp
            for bt, ln in ((0, 1.3), (1.5, .4)) if c % 2 == 0 else ((.5, .4), (1.5, 1.2), (3.5, .4)):
                for n in v: add('keys', sc['keys'], t + bt, ln, n, 88)
        else:                                                                                                                          # dub: stabs
            if c in (0, 2):
                for n in v: add('stab', sc['stab'], t, .4, n + 12, 104)
            if c == 3 and 'stab2' in sc:
                for bt in (2.5, 3.25):
                    for n in v[1:]: add('stab', sc['stab2'], t + bt, .3, n + 12, 100)
        # ---- arpeggio -----------------------------------------------------------------------------------------------------------
        ar = ARPS[sc['arp']]; step = 4.0 / len(ar)
        if lb >= (0 if st == 'cel' else 1):
            for i, k in enumerate(ar):
                if k is None: continue
                sw = SW if (len(ar) == 16 and i % 2) else 0
                add('pluck', sc['pluck'], t + i * step + sw, step * .85, ladder[k] + 12, 72 + 20 * (i % (len(ar) // 4) == 0) + rng.randint(-4, 4))
        # ---- twinkles, way up high (cel) ----------------------------------------------------------------------------------------
        if 'twk' in sc and lb >= 1:
            for s in range(16):
                if (s * 5 + lb + si) % 3 != 1 and (s + lb) % 8 != 5: add('twinkle', sc['twk'], t + s * .25, .2, ladder[(s * 3 + lb) % 5] + 24 - (12 if s % 4 == 3 else 0), 58 + 18 * (s % 4 == 0))
        if 'handpan' in sc and lb >= 2:
            for bt, k in ((0, 0), (.75, 2), (1.5, 1), (2.5, 3), (3.25, 2)): add('pluck2', sc['handpan'], t + bt, .6, v[k], 84 - 8 * (bt > 0))
        # ---- bass and drums by style --------------------------------------------------------------------------------------------
        cut = [b for (bb, a, b) in STOPS.get(si, []) if bb == lb + 1]; tp = TAPES.get(si); hold = 4.0
        if st == 'cel':
            addb('sub', sc['bass'], t, 2.9 if c == 3 else 3.85, sr, 100)
            if c == 3: addb('sub', sc['bass'], t + 3, .9, sroot(root + 7), 92)
            if lb >= 2: d_ticks = [(t + k * .5 + (SW if k % 2 else 0), .8 if k % 2 == 0 else .5) for k in range(8)]; [d('tick', a, g) for a, g in d_ticks]
            if lb >= 4: d('snap', t + 2, .7)
            if lb >= 4 and sc.get('kickin'): d('softkick', t, .8); d('softkick', t + 2.5, .55)
        elif st == 'trap':
            ks = KICKT[(c + si) % 4]
            for i, k in enumerate(ks):
                d('kick_' + sc['kick'], t + k, 1.0); KICKS.append(t + k); end = ks[i + 1] if i + 1 < len(ks) else 4.0
                shaped = c % 2 == 1 and k >= 2                                              # sine and shaped bass take turns
                addb('bass', sc['bshape'] if shaped else sc['b808'], t + k, min(end - k, 1.8) * .96, sr, 108)
            d('sn_' + sc['sn'][0], t + 2, 1.0); d('clap_' + sc['sn'][1], t + 2, 1.0)
            if c == 3: d('sn_' + sc['sn'][0], t + 3.5, .5); d('sn_' + sc['sn'][0], t + 3.75, .7); d('ohat', t + 3.5, 1.0)
            roll = {0: (3.0, 3), 1: (1.5, 4), 2: (2.5, 6), 3: (3.0, 4)}[(c + si) % 4]
            for k in range(8):
                bt = k * .5
                if abs(bt - roll[0]) < .01 or (roll[1] == 4 and c == 3 and bt == 3.5):
                    for j in range(roll[1]): d('hat', t + bt + j * .5 / roll[1], .5 + .45 * j / roll[1])
                else: d('hat', t + bt, 1.0 if k % 2 == 0 else .62)
            if c % 2 == 1: d('tick', t + 1.75 + SW, .6); d('tick', t + 3.25 + SW, .5)
            if c == 1: d('ghost', t + 3.75, .55)
        elif st == 'dub':
            for k in KICKD[(c + si) % 4]: d('kick_bd_tek', t + k, 1.0); d('kick_bd_boom', t + k, .5); KICKS.append(t + k)
            for s_, g_ in (('drum_snare_hard', 1.0), ('elec_snare', .5), ('sn_dolf', .4)): d('sn_' + s_, t + 2, g_)
            d('clap_perc_snap', t + 2, .8)
            if c == 3: d('sn_drum_snare_hard', t + 3.5, .5); d('sn_drum_snare_hard', t + 3.75, .7)
            for k in range(8):
                if lb >= 2 or k % 2 == 0: d('hat', t + k * .5 + (SW if k % 2 else 0), .7 if k % 2 == 0 else .45)
            if c == 1: d('hat', t + 3.75, .5); d('ghost', t + 1.25 + SW, .5)
            if c == 3: d('ohat', t + 1.5, .7)
            m = dict(sc['gr'])
            if lb >= 4 and 'E' in m: m['A'], m['E'] = m['E'], m['A']                         # the second half swaps voices in
            if lb >= 4 and 'F' in m: m['D'], m['F'] = m['F'], m['D']
            for bt, ln, s_ in CELLS[sc['seq'][lb]]:
                if s_ == 'Z': addb('zap', m['Z'], t + bt, ln * .9, sr + 24, 108); continue
                addb('subd', B('Clean Sub'), t + bt, ln * .97, sr, 104)
                if s_ != 'S': addb('growl' + s_ if s_ in 'ABCD' else 'growlA', m[s_], t + bt, ln * .95, sr, 112)
        elif st == 'two':
            d('kick_' + sc['kick'], t, 1.0); d('kick_' + sc['kick'], t + 2.5, .9); KICKS += [t, t + 2.5]
            if c % 2: d('kick_' + sc['kick'], t + 1.75 + SW, .6); KICKS.append(t + 1.75 + SW)
            for bt in (1, 3): d('sn_' + sc['sn'][0], t + bt, .95); d('clap_' + sc['sn'][1], t + bt, .8)
            for k in range(16):
                if k % 4 != 1 or c == 3: d('hat', t + k * .25 + (SW * 1.5 if k % 2 else 0), (.9, .4, .65, .4)[k % 4])
            d('ohat', t + 1.5, .7); d('ghost', t + 3.75, .5)
            nr = sroot(chord_at(sc, lb + 1)[0]); ap = nr - 1 if nr - 1 >= 38 else nr + 2
            for bt, ln, n in ((0, .9, sr), (1.5, .45, sr + 7 if sr + 7 <= 52 else sr - 5), (2.5, .9, sr + 12 if sr <= 43 else sr), (3.5, .45, ap)): addb('bass', sc['bass'], t + bt, ln, n, 104 - 8 * (bt > 0))
        # ---- chops --------------------------------------------------------------------------------------------------------------
        if 'chop' in sc and lb >= 2:
            for j, bt in enumerate(CHOPS[sc['chp']][c % 2]): add('chop', sc['chop'], t + bt, .22, v[(2 + j + lb) % 4] + 12, 100)
        # ---- slow jazz runs in the gaps the melody leaves (cel), answers (two-step) ---------------------------------------------
        if 'run' in sc and c == 3 and not (last and loud_next):
            nx = chord_at(sc, lb + 1) if not last else chord_at(nxt, 0) if nxt else chord_at(sc, 0)
            run(sc['run'], t, (root, kind), nx, lb == 3, sc['runs'], 79 if sc['run'] != K('Sitar') else 70)
        if 'answer' in sc and c in (1, 3):
            for bt, k in ((3.0, 3), (3.5, 1)): add('run', sc['answer'], t + bt, .9, v[k] + 12, 90)
    # ---- melody --------------------------------------------------------------------------------------------------------------------
    ok, n, names = melody('lead', sc['lead'], sc, t0, sc['mel'], 100, 0, sc.get('double'), 4 if st == 'trap' and sc.get('double') != K('FM Bell') else 0)
    melcheck[0] += ok; melcheck[1] += n; report.append((si + 1, names))
    if 'soarmel' in sc: melody('soar', sc['soar'], sc, t0, sc['soarmel'], 92)
    if 'bell' in sc:                                                                          # a bell answers the whistle at the end of each of its lines
        for lb in (3, 5, 7):
            v = voic[lb]; add('double', sc['bell'], t0 + lb * 4 + 2.5, 1.2, v[3] + 12, 84); add('double', sc['bell'], t0 + lb * 4 + 3.25, .7, v[2] + 12, 76)
    # ---- the scene's first beat and its last bars -----------------------------------------------------------------------------------
    key = sc['key']; ktop = 72 + (key - 72) % 12
    add('fx', K('Shimmer Hit'), t0, 4, ktop, 100); d('crash', t0, 1.0 if st != 'cel' else .5)
    if st == 'cel':
        add('fx', K('Downlifter') if si % 2 == 0 else K('Exhale Drop'), t0, 6, 60, 90)
        if sc.get('chimes'):
            sca = MIN if sc['mode'] == 'm' else MAJ; kl = [m for m in range(84, 110) if (m - key) % 12 in sca]                 # wind chimes: down the key's scale
            for j in range(9): add('twinkle', C(173), t0 + .1 + j * .17, .5, kl[-1 - j], 70 - 3 * j)
        if sc.get('bowl'): add('fx', C(167), t0, 8, 48 + (key - 48) % 12, 96)
    if st == 'dub': add('impact', K('Drop Impact'), t0, 6, 41 + (key - 41) % 12, 112); d('subdrop', t0, 1.0)
    if nxt:
        nk = chord_at(nxt, 0); nv = voice(nk[0], nk[1], prev)
        tl = t0 + (SB - 1) * 4
        for n_ in nv[:3]: add('fx', K('Reverse Swell') if si % 2 == 0 else K('Inhale Swell'), tl + .5, 3.45, n_, 96)
        if loud_next:
            riser = K('Sky Riser') if si % 4 < 2 else K('Vapor Riser')
            add('fx', riser, t0 + (SB - 2) * 4, 8, 60 + (key - 60) % 12, 100)
            if riser == K('Sky Riser'): EXTRA[('fx',) + riser + (si,)] = ['ramp %d %d macro1 0 1' % ((SB - 2) * 4, SB * 4)]
            if st == 'cel' and nxt['st'] != 'two':                                            # a snare roll that grows over the last two bars
                k = 0.0
                while k < 8: d('roll', tl - 4 + k, .22 + .07 * k); k += 1.0 if k < 4 else .5 if k < 6 else .25 if k < 7.5 else .125
            elif st == 'cel': d('roll', tl + 3, .5); d('roll', tl + 3.5, .6); d('roll', tl + 3.75, .75)
            else:                                                                             # trap or two-step into the next loud scene
                k = 2.0
                while k < 4: d('roll', tl + k, .45 + .14 * (k - 2)); k += .25 if k < 3 else .125
    for bar, bt, ln, sl, kw in GL.get(si, []): glitch.append(dict(at=t0 + (bar - 1) * 4 + bt, len=ln, stutter=sl, **kw))
    for bar, a, b in STOPS.get(si, []): stops.append((t0 + (bar - 1) * 4 + a, t0 + (bar - 1) * 4 + b))
    if si in TAPES: bar, bt, ln = TAPES[si]; tapes.append((t0 + (bar - 1) * 4 + bt, ln))
    if si in CRUSH: glitch.append(dict(at=t0 + (CRUSH[si] - 1) * 4, len=4.0, module='crush'))
# ---- the last chord: D minor 9, left to ring ------------------------------------------------------------------------------------------
fin = voice(2, 'm9', prev)
for i, n in enumerate([50] + fin): add('keys', C(107), END + i * .07, 9, n, 84 - 3 * i)
for n in [50] + fin: add('pad', K('Heaven Pad'), END, 9, n, 74)
for j, n in enumerate(fin + [fin[0] + 12, fin[1] + 12]): add('twinkle', C(45), END + .5 + j * .5, .4, n + 24, 66 - 4 * j)
addb('sub', K('Velvet Sub'), END, 8, sroot(2), 96); d('crash', END, .6)
# drum hits inside a silence or a tape stop's second half are dropped
dead = list(stops) + [(a + ln * .5, a + ln) for a, ln in tapes]
for k in D: D[k] = sorted(h for h in D[k] if not any(a <= h[0] < b for a, b in dead))
KICKS = sorted(set(round(k, 4) for k in KICKS if not any(a <= k < b for a, b in dead)))

os.makedirs('scores2', exist_ok=True); os.makedirs('stems', exist_ok=True)
stems = {}
for k, notes in sorted(EV.items(), key=lambda kv: (kv[0][3], kv[0][0], str(kv[0][2]))):
    role, tool, pre, si = k; fn = 's%02d_%s_%s_%s' % (si, role, tool, str(pre).lower().replace(' ', ''))
    lines = ['bpm %d' % BPM, ('factory %d' % pre) if tool == 'cheep' else ('preset %s' % pre)] + (['param poly 1'] if tool == 'cheep' else []) + EXTRA.get(k, [])
    lines += ['note %.4f %.4f %d %d' % n for n in sorted(notes)] + ['length %d' % (SB * 4 + 14)]
    open('scores2/%s.score' % fn, 'w').write('\n'.join(lines) + '\n')
    stems[fn] = dict(role=role, tool=tool, preset=pre, scene=si, notes=len(notes), lo=min(n[2] for n in notes), hi=max(n[2] for n in notes))
chords = [[chord_at(sc, lb)[0], chord_at(sc, lb)[1]] for sc in SC for lb in range(SB)]
json.dump(dict(bpm=BPM, bars=BARS, sb=SB, end=END, styles=[s['st'] for s in SC], keys=[[s['key'], s['mode']] for s in SC], kicks=KICKS, drums=D, stems=stems, glitch=glitch,
               stops=stops, tapes=tapes, wob={str(k): v for k, v in WOB.items()}, chords=chords, scales={k: v[1] for k, v in CH.items()}, tones={k: v[0] for k, v in CH.items()}), open('meta.json', 'w'))
print('\n'.join(chart))
print('%d stem files, %d notes, %d bars (%.1f s); %d stutters, %d silences, %d tape stops, %d filter wobbles' % (len(stems), sum(len(v) for v in EV.values()), BARS, END * 60 / BPM, len(glitch), len(stops), len(tapes), len(WOB)))
print('melody notes on the strong beats and long notes that are chord notes: %d of %d' % tuple(melcheck))
tools = {}
for s in stems.values(): tools.setdefault(s['tool'], set()).add(str(s['preset']))
print('  '.join('%s %d sounds' % (t, len(v)) for t, v in sorted(tools.items())))
if os.environ.get('SHOW'):
    for si, names in report: print('scene %d\n   ' % si + '\n   '.join(names))
    for fn, s in sorted(stems.items()): print('%-44s %4d notes  keys %d-%d' % (fn, s['notes'], s['lo'], s['hi']))
