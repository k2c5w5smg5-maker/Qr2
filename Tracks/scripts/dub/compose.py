# The melody of the dubstep track, written out phrase by phrase. Durations are in sixteenths ("4/3" = one note of an eighth triplet).
# Germ cell X, "leap and fall": C5 F5 . Eb5 C5 (eighth, dotted eighth, sixteenth, long). Y: three stepwise sixteenths into a downbeat.
# Part A (bell): X, X filled in, X a third up, half cadence.  Part B (screech): X upside down, F5 C5 . Db5 F5, in short calls.
# Part C (singing lead): X at half speed with suspensions, a second voice in contrary motion.  D joins B's call to C's line at 140.
import json
from fractions import Fraction as Fr
NAMES = {'C': 0, 'D': 2, 'E': 4, 'F': 5, 'G': 7, 'A': 9, 'B': 11}
def midi(s):
    n = NAMES[s[0]]; i = 1
    while s[i] in 'b#': n += -1 if s[i] == 'b' else 1; i += 1
    return n + 12 * (int(s[i:]) + 1)
S = {k: {'lead': [], 'counter': [], 'chords': [], 'roots': []} for k in ('A1', 'A2', 'B1', 'C1', 'D', 'A3')}
def line(sec, voice, bar, text, vel=100, bars=None, cres=None):
    """A stream of NOTE:sixteenths tokens starting at a bar line. '-' rests, '!' accents, ',' softens."""
    pos = Fr(0); toks = text.split(); total = sum(Fr(t.split(':')[1].rstrip('!,')) for t in toks)
    if bars is not None: assert total == bars * 16, '%s %s bar %d: %s sixteenths, wanted %d' % (sec, voice, bar, total, bars * 16)
    for t in toks:
        name, d = t.split(':'); acc = 14 if d.endswith('!') else -14 if d.endswith(',') else 0; d = Fr(d.rstrip('!,'))
        if name != '-':
            v = vel if cres is None else cres[0] + (cres[1] - cres[0]) * float(pos / total)
            b = bar * 4 + pos / 4
            S[sec][voice].append([int(b // 4), float(b % 4), float(d / 4), midi(name), int(max(1, min(127, v + acc)))])
        pos += d
def chord(sec, bar, beat, length, notes, vel=90): S[sec]['chords'].append([bar, beat, length, notes, vel])
def root(sec, bar, beat, length, n): S[sec]['roots'].append([bar, beat, length, n])

Fm7 = [53, 60, 63, 68]; Fm = [53, 60, 65, 68]; Dbadd9 = [49, 56, 63, 65]; Db = [49, 56, 61, 65]; Ab = [56, 60, 63, 68]; Ab5 = [56, 63, 68, 75]
Eb = [51, 58, 63, 67]; Bbm7 = [58, 61, 65, 68]; Bbm11 = [58, 65, 68, 75]; Csus = [48, 55, 60, 65]; C = [48, 55, 60, 64]; Cm7 = [48, 55, 58, 63]; Cm = [48, 55, 60, 63]
F2, Gb2, G2, Ab2, Bb2, C3, Db3, Eb3 = 41, 42, 43, 44, 46, 48, 49, 51

# ---- A1: the theme, on a bell ------------------------------------------------------------------------------------------------------
THEME = ['C5:2 F5:3! Eb5:1 C5:6 -:1 Ab4:1, Bb4:1, C5:1',                 # X ... and the run-up (Y)
         'Db5:3! C5:1 Ab4:6 -:4 Bb4:2,',                                   # X on Ab, its leap filled in by the run
         'Eb5:2 Ab5:3! G5:1 Eb5:2 F5:2 Eb5:2 C5:4',                       # X a third higher, and down the scale
         'Bb4:3 Ab4:1 G4:8 -:2 C5:2,']                                    # ... to rest on G. The pick-up pushes the theme early
for i, t in enumerate(THEME): line('A1', 'lead', i, t, 94, 1)
line('A1', 'lead', 4, 'F5:3! Eb5:1 C5:2 Eb5:2 Ab5:3! G5:1 F5:4', 98, 1)                 # X displaced (the leap now lands on the beat), answered a third up
line('A1', 'lead', 5, 'Db5:2 Ab5:3 G5:1 F5:6 -:1 F5:1, G5:1, Ab5:1', 98, 1)
line('A1', 'lead', 6, 'Bb5:3! Ab5:1 F5:4 Db5:2 F5:2 Eb5:2 Db5:2', 104, 1)               # the high point of the theme
line('A1', 'lead', 7, 'C5:2 F5:6 E5:8', 92, 1)                                          # the leap without its fall: a half cadence, 4-3
line('A1', 'counter', 1, '-:8 Db4:2 F4:2 Ab4:2 -:2', 76, 1)
line('A1', 'counter', 3, '-:6 Eb4:2 Bb4:2 Eb5:2 -:4', 76, 1)
line('A1', 'counter', 4, 'Ab4:8 C5:8 Ab4:8 F4:8 F4:8 Bb4:8 G4:16', 80, 4)
for bar, (ch, r) in enumerate([(Fm7, F2), (Dbadd9, Db3), (Ab, Ab2), (Eb, Eb3), (Fm7, F2), (Dbadd9, Db3), (Bbm7, Bb2)]):
    chord('A1', bar, 0, 4, ch, 84); root('A1', bar, 0, 4, r)
chord('A1', 7, 0, 2, Csus, 84); chord('A1', 7, 2, 2, C, 88); root('A1', 7, 0, 4, C3)

# ---- A2: the build ------------------------------------------------------------------------------------------------------------------
line('A2', 'lead', 0, 'C5:2 F5:3! Eb5:1 C5:6 -:1 Ab4:1, Bb4:1, C5:1', 98, 1)
# the filled-in form climbs a step each bar; from the second time its top note arrives a sixteenth early and hangs over the bar line
line('A2', 'lead', 1, 'Db5:3! C5:1 Ab4:4 -:4 Bb4:1, C5:1, Db5:1 Eb5:4! Db5:1 Bb4:4 -:4 C5:1, Db5:1, Eb5:1 F5:4! Eb5:1 C5:4 -:2 Eb5:2 F5:2 G5:2', 102, 3)
line('A2', 'lead', 4, 'Ab5:3! G5:1 F5:2 Db5:2 F5:2 Ab5:3! G5:1 F5:2', 108, 1)                # half-bar cells
line('A2', 'lead', 5, 'G5:2 Bb5:3! Ab5:1 G5:2 Bb5:2 C6:3! Bb5:1 G5:2', 112, 1)
line('A2', 'lead', 6, 'G5:1 C6:1 Bb5:1 G5:1 Bb5:1 C6:1 Bb5:1 G5:1 C6:1 C6:1 Bb5:1 C6:1 C6:1 C6:1 C6:1 C6:1', bars=1, cres=(104, 118))   # one cell a beat, then one note
line('A2', 'lead', 7, 'C6:1 C6:1 C6:1 C6:1 C6:1/2 C6:1/2 C6:1/2 C6:1/2 C6:1/2 C6:1/2 C6:1/2 C6:1/2', cres=(112, 127))                  # ... and the gap before the drop
line('A2', 'counter', 0, '-:8 F4:2 C4:3 Db4:1 F4:2', 84, 1)                                  # the theme upside down: the drop's call, heard early
line('A2', 'counter', 1, '-:8 Ab4:2 Eb4:3 F4:1 Ab4:2', 86, 1)
line('A2', 'counter', 2, '-:8 Bb4:2 F4:3 Ab4:1 Bb4:2', 88, 1)
line('A2', 'counter', 3, '-:8 C5:2 G4:3 Ab4:1 C5:2', 90, 1)
line('A2', 'counter', 4, 'Db4:3 F4:3 Ab4:2 Db5:3 Ab4:3 F4:2', 94, 1)                         # 3-3-2
line('A2', 'counter', 5, 'Eb4:3 G4:3 Bb4:2 Eb5:3 Bb4:3 G4:2', 98, 1)
line('A2', 'counter', 6, 'C4:3 F4:3 G4:2 Bb4:3 G4:3 Bb4:2', 102, 1)
line('A2', 'counter', 7, 'G4:2 Bb4:2 C5:2 E5:2', 108)
for bar, (ch, r) in enumerate([(Fm, F2), (Ab5, Ab2), (Bbm7, Bb2), ([60, 63, 67, 70], C3), ([61, 65, 68, 73], Db3), ([63, 67, 70, 75], Eb3), ([60, 65, 67, 70], C3)]):
    chord('A2', bar, 0, 4, ch, 80 + bar * 5); root('A2', bar, 0, 4, r)
chord('A2', 7, 0, 2, [60, 64, 67, 70], 118); root('A2', 7, 0, 2, C3)

# ---- B1: the drop. Short calls on the screech; the basses answer in the gaps -------------------------------------------------------
L = lambda bar, t, bars=1, vel=114: line('B1', 'lead', bar, t, vel, bars)
L(0, 'F5:1! -:1 F5:1 -:1 F5:2! -:2 C5:2 Db5:3! C5:2 C6:1')              # stutter, the semitone, a flick
L(2, '-:8 F5:2 C5:3 Db5:1 F5:2 Ab5:6! -:10', 2)                          # the call complete: X upside down, up to Ab
L(4, '-:13 C6:1 Bb5:1 Ab5:1 G5:2 Ab5:2 C6:8! -:4', 2)                    # the run (Y) falling into the scream
L(6, '-:8 Ab5:2 Eb5:3 F5:1 Ab5:2 G5:4 E5:6! -:6', 2)                     # the call on Ab; the phrase hangs on the leading note
L(8, 'F5:1! -:1 F5:1 -:1 C6:2! -:2 C6:2 Db6:3! C6:2 Eb6:1', vel=118)     # the stutter leaps up
L(10, '-:8 Ab5:2 Eb5:3 F5:1 Ab5:2 C6:6! -:10', 2, 118)
L(12, 'C6:2 Eb6:6! Db6:1 C6:1 Ab5:2 -:4', vel=122)                       # the top of the drop
L(13, '-:8 Db6:2 Ab5:3 Bb5:1 Db6:2', vel=120)
L(14, 'F5:1 C5:1 Db5:1 F5:1 Ab5:1 Eb5:1 F5:1 Ab5:1 G5:2 E5:2 C5:2 E5:2 F5:4! -:12', 2, 120)   # the call squeezed into two beats, twice; home
C_ = lambda bar, t, bars=1: line('B1', 'counter', bar, t, 104, bars)
C_(7, 'G4:4 C4:6 -:6'); C_(12, 'C5:2 Eb5:6 Db5:1 C5:1 Ab4:2 -:4'); C_(13, '-:8 Db5:2 Ab4:3 Bb4:1 Db5:2'); C_(14, '-:8 G4:2 E4:2 C4:2 C4:2 F4:4 -:12', 2)
FF = [53, 65, 77]
for bar in (0, 2, 4, 8, 10): chord('B1', bar, 0, 8, FF, 70)
chord('B1', 6, 0, 4, Db, 74); chord('B1', 7, 0, 4, C, 78); chord('B1', 12, 0, 4, [56, 63, 68], 76); chord('B1', 13, 0, 4, [58, 61, 65], 76)
chord('B1', 14, 0, 2, Db, 78); chord('B1', 14, 2, 2, C, 80); chord('B1', 15, 0, 4, FF, 80)
for bar in (0, 1, 2, 4, 5, 8, 9, 10, 15): root('B1', bar, 0, 4, F2)
root('B1', 3, 0, 3.5, F2); root('B1', 3, 3.5, 0.5, Gb2)                  # a flick of the flat second
root('B1', 6, 0, 4, Db3); root('B1', 7, 0, 4, C3)
root('B1', 11, 0, 3, F2); root('B1', 11, 3, 1, G2); root('B1', 12, 0, 4, Ab2); root('B1', 13, 0, 4, Bb2); root('B1', 14, 0, 2, Db3); root('B1', 14, 2, 2, C3)

# ---- C1: the breakdown. X at half speed, hanging over the bar lines; a second voice moves against it ------------------------------
line('C1', 'lead', 0, 'F5:4 Bb5:6! Ab5:2 F5:8 Eb5:6 -:2 Eb5:2, F5:2,', 96, 2)             # the ninth over Eb resolves down
line('C1', 'lead', 2, 'G5:4 C6:6! Bb5:2 G5:10 F5:2 -:2 Ab5:2 Bb5:2 C6:2', 102, 2)         # a step higher; the run-up at half speed
line('C1', 'lead', 4, 'Db6:6! C6:2 Ab5:8', 112, 1)                                        # the high point, and the sigh
line('C1', 'lead', 5, 'C6:6 Bb5:2 G5:8', 106, 1)
line('C1', 'lead', 6, 'Bb5:6 Ab5:2 F5:4 Eb5:2 F5:2', 100, 1)
line('C1', 'lead', 7, 'F5:2 G5:2 E5:4/3 G5:4/3 Bb5:4/3 C6:4!', cres=(100, 118))           # a triplet lifts it toward the new tempo
line('C1', 'counter', 0, 'Ab4:4 Eb4:6 F4:2 Ab4:4 G4:4 Bb4:4 C5:4 Bb4:4', 84, 2)           # X upside down against X
line('C1', 'counter', 2, 'Eb5:4 Bb4:6 C5:2 Eb5:4', 88, 1)
line('C1', 'counter', 3, 'C5:2 F5:3! Eb5:1 C5:6 Eb5:2 C5:2', 92, 1)                       # the theme itself, at pitch, under the held note
line('C1', 'counter', 4, 'Bb4:6 F5:4 Eb5:2 Db5:4 G4:6 Eb5:4 C5:2 Bb4:4 F4:6 Db5:4 Bb4:2 Ab4:4', 90, 3)
line('C1', 'counter', 7, 'C5:4 Bb4:4 E4:4', 96)                                           # falls as the lead climbs
for bar, (ch, r) in enumerate([(Dbadd9, Db3), (Eb, Eb3), (Cm7, C3)]): chord('C1', bar, 0, 4, ch, 82); root('C1', bar, 0, 4, r)
chord('C1', 3, 0, 2, [53, 60, 67], 84); chord('C1', 3, 2, 2, [53, 60, 68], 86); root('C1', 3, 0, 4, F2)
for bar, (ch, r) in zip((4, 5, 6), [(Bbm11, Bb2), (Eb, Eb3), (Db, Db3)]): chord('C1', bar, 0, 4, ch, 90); root('C1', bar, 0, 4, r)
chord('C1', 7, 0, 1, Csus, 92); chord('C1', 7, 1, 2, C, 98); root('C1', 7, 0, 3, C3)

# ---- D: 140 BPM. B's call and C's line in one tune; the repeat climbs to the top note of the track ------------------------------
L = lambda bar, t, bars=1, vel=116: line('D', 'lead', bar, t, vel, bars)
L(0, 'F5:8! -:4 F5:1 -:1 F5:1 F5:1')                                      # one long note: room for the stutter and the screech
L(1, 'F5:2 C5:3 Db5:1 F5:2 Ab5:8!')                                       # B's call
L(2, 'F5:4 Bb5:6! Ab5:2 F5:6 Eb5:2 G5:3 Bb5:3 G5:2 -:1 C6:1 Bb5:1 Ab5:1', 2)   # C's line; the falling run
L(4, 'G5:3 Ab5:1 C6:8! -:2 Ab5:6 F5:2 C5:2 Eb5:2 F5:2 Ab5:2 C6:2', 2)     # B's scream; Fm arrives an eighth early
L(6, 'Db6:6! C6:2 Ab5:4 Bb5:2 Ab5:2')                                     # C's sigh
L(7, 'Bb5:3 G5:3 Eb5:2 G5:3 E5:3 C5:2')
L(8, 'F5:2 C5:3 Db5:1 F5:2 Ab5:2 Eb5:3 F5:1 Ab5:2', vel=120)              # the call chained: on F, on Ab ...
L(9, 'C6:8! Bb5:2 Ab5:2 F5:2 Ab5:2', vel=120)                             # ... to C
L(10, 'F5:4 Bb5:6! Ab5:2 Bb5:4 Eb6:8! Db6:2 C6:2 Bb5:2 G5:2', 2, 122)     # C's line with its tail turned upward: X's rising fourth
L(12, 'Db6:2 Ab5:3 Bb5:1 Db6:4! -:6', vel=122)
L(13, 'Ab5:3 Bb5:3 C6:2 Db6:3 Eb6:3 Db6:1 Eb6:1', vel=124)                # the long run
L(14, 'F6:6! Eb6:2 C6:4 Ab5:2 C6:2', vel=127)                             # the top: F, Eb, C: the theme's own notes
L(15, 'Bb5:2 G5:2 F5:4 E5:4 -:1 G4:1, Ab4:1, Bb4:1', vel=118)             # B's cadence; the theme's run-up leads into the outro
C_ = lambda bar, t, bars=1, vel=100: line('D', 'counter', bar, t, vel, bars)
C_(1, '-:8 C5:2 F5:3! Eb5:1 C5:2')                                        # the theme answers
C_(2, 'Ab4:4 Eb4:6 F4:2 Ab4:4 G4:4 Bb4:4 C5:4 Bb4:4', 2)
C_(4, '-:4 G4:2 C5:3! Bb4:1 G4:2 -:2 C5:6 -:4 C5:2 Bb4:2 Ab4:2 F4:2', 2)
C_(6, 'Bb4:6 F5:4 Eb5:2 Db5:4')
C_(7, 'G4:3 Bb4:3 G4:2 Bb4:3 G4:3 E4:2')
C_(8, 'C4:4 F4:6! Eb4:2 C4:4', vel=104)                                   # the theme at half speed, underneath
C_(9, 'C5:2 F5:3! Eb5:1 C5:2 Ab4:4 F4:4', vel=104)
C_(10, 'Ab4:4 Eb4:6 F4:2 Db5:4', vel=104)
C_(11, 'Bb4:2 Eb5:3! Db5:1 Bb4:2 Bb4:2 C5:2 Db5:2 Eb5:2', vel=106)        # rises as the lead falls
C_(12, 'Bb4:4 Db5:4 F4:2 Bb4:3! Ab4:1 F4:2', vel=106)
C_(13, 'Eb5:3 C5:3 Ab4:2 Bb4:3 G4:3 Eb4:2', vel=108)                      # falls as the lead climbs
C_(14, 'Ab4:8 C5:2 F5:3! Eb5:1 C5:2', vel=110)
C_(15, 'C5:4 Bb4:4 G4:4 -:4', vel=104)
for bar, (ch, r) in zip((0, 1, 2, 3, 6, 8, 9, 10, 11, 12, 14), [(Fm, F2), (Fm, F2), (Db, Db3), (Eb, Eb3), (Bbm11, Bb2), (Fm, F2), (Fm, F2), (Db, Db3), (Eb, Eb3), (Bbm11, Bb2), (Fm, F2)]):
    chord('D', bar, 0, 4, ch, 100); root('D', bar, 0, 4, r)
chord('D', 4, 0, 3.5, Cm, 100); root('D', 4, 0, 3.5, C3); chord('D', 4, 3.5, 4.5, Fm, 104); root('D', 4, 3.5, 4.5, F2)
chord('D', 7, 0, 2, Eb, 100); root('D', 7, 0, 2, Eb3); chord('D', 7, 2, 2, C, 104); root('D', 7, 2, 2, C3)
chord('D', 13, 0, 2, Ab, 102); root('D', 13, 0, 2, Ab2); chord('D', 13, 2, 2, Eb, 104); root('D', 13, 2, 2, Eb3)
chord('D', 15, 0, 2, Csus, 102); chord('D', 15, 2, 2, C, 106); root('D', 15, 0, 4, C3)

# ---- A3: the theme comes home -------------------------------------------------------------------------------------------------------
for i, t in enumerate(THEME[:3]): line('A3', 'lead', i, t, 100 - i * 2, 1)
line('A3', 'lead', 3, 'Bb4:3 Ab4:1 G4:8 -:4', 92, 1)
line('A3', 'lead', 4, 'C5:2 Eb5:3! Db5:1 C5:6 -:4', 88, 1)                # the leap shrinks to a third
line('A3', 'lead', 5, 'Ab4:2 C5:3 Bb4:1 Ab4:6 -:4', 82, 1)
line('A3', 'lead', 6, 'Bb4:4 Ab4:4 G4:4 E4:4', 80, 1)                     # the drop's cadence, low
line('A3', 'lead', 7, 'F4:4 C5:4 F5:8', 84, 1)                            # the leap without its fall
line('A3', 'counter', 1, '-:8 Db4:2 F4:2 Ab4:2 -:2', 76, 1)
line('A3', 'counter', 3, '-:6 Eb4:2 Bb4:2 Eb5:2 -:4', 74, 1)
line('A3', 'counter', 4, 'Ab4:8 F4:8 C4:8 Eb4:8 Db4:8 C4:8 Ab4:16', 72, 4)
for bar, (ch, r) in enumerate([(Fm7, F2), (Dbadd9, Db3), (Ab, Ab2), (Eb, Eb3), (Fm, F2), (Ab, Ab2)]): chord('A3', bar, 0, 4, ch, 86 - bar * 2); root('A3', bar, 0, 4, r)
chord('A3', 6, 0, 2, Bbm7, 76); root('A3', 6, 0, 2, Bb2); chord('A3', 6, 2, 2, C, 76); root('A3', 6, 2, 2, C3)
chord('A3', 7, 0, 4, Fm, 74); root('A3', 7, 0, 4, F2)

json.dump({'title': 'Leap and Fall', 'concept': 'One four-note cell (C F Eb C: a leap that lands off the beat, then falls) and a three-note run-up. '
           'A states and climbs it on a bell; B turns it upside down (F C Db F) as short screech calls; C slows it to half speed over suspensions, '
           'with its mirror image as a second voice; D joins B\'s call to C\'s line at 140 and climbs to F6; A returns to close on F.', 'sections': S},
          open('melody.json', 'w'), indent=0)

# ---- the basses, written around the lead: (sound, sixteenth, length, semitones above the root, wobble). 'sub' is the sub alone ------
B1 = [
    [('yoi', 0, 6, 0, '1/4'), ('yoi', 6, 2, 0, '1/8'), ('sub', 8, 8, 0, '')],                                                    # under the stutter, then out of the lead's way
    [('robot', 0, 3, 0, '1/8'), ('robot', 3, 3, 0, '1/8'), ('robot', 6, 2, 3, '1/16'), ('tear', 10, 6, 0, '1/8T')],              # the answer
    [('growl', 0, 4, 0, '1/4'), ('growl', 4, 2, 0, '1/8'), ('growl', 6, 2, 12, '1/16'), ('sub', 8, 8, 0, '')],
    [('sub', 0, 6, 0, ''), ('tear', 6, 2, 0, '1/16'), ('tear', 9, 5, 0, '1/8T'), ('tear', 14, 2, 0, '1/16')],                    # the last note is the flat second
    [('yoi', 0, 6, 0, '1/4'), ('yoi', 6, 2, 0, '1/8'), ('robot', 9, 3, 0, '1/8'), ('sub', 12, 4, 0, '')],
    [('sub', 0, 12, 0, ''), ('dropg', 12, 4, 0, '1/16')],                                                                        # the scream owns this bar
    [('dropg', 0, 3, 0, '1/8'), ('dropg', 3, 3, 0, '1/8'), ('dropg', 6, 2, 7, '1/16'), ('sub', 8, 8, 0, '')],
    [('sub', 0, 10, 0, ''), ('gun', 10, 6, 0, '1/16')],
    [('yoi', 0, 6, 0, '1/4'), ('yoi', 6, 2, 0, '1/8'), ('sub', 8, 8, 0, '')],
    [('robot', 0, 3, 0, '1/8'), ('growl', 3, 3, 0, '1/8'), ('tear', 6, 2, 0, '1/16'), ('tear', 9, 3, 0, '1/8T'), ('robot', 12, 2, 7, '1/16'), ('robot', 14, 2, 0, '1/16')],
    [('dropg', 0, 4, 0, '1/4'), ('dropg', 4, 2, 0, '1/8'), ('dropg', 6, 2, 12, '1/16'), ('sub', 8, 8, 0, '')],
    [('sub', 0, 6, 0, ''), ('robot', 6, 2, 0, '1/16'), ('robot', 9, 3, 0, '1/8'), ('growl', 12, 4, 0, '1/8T')],                  # the last note walks up through G
    [('sub', 0, 12, 0, ''), ('yoi', 12, 4, 0, '1/8')],
    [('tear', 0, 3, 0, '1/8'), ('tear', 3, 3, 0, '1/8'), ('tear', 6, 2, 5, '1/16'), ('sub', 8, 8, 0, '')],
    [('robot', 0, 4, 0, '1/8'), ('sub', 4, 4, 0, ''), ('robot', 8, 4, 0, '1/8'), ('sub', 12, 4, 0, '')],
    [('sub', 0, 4, 0, ''), ('gun', 4, 4, 0, '1/16'), ('gun', 9, 7, 0, '1/32')],
]
json.dump(B1, open('b1_plan.json', 'w'))
D = []
for bar in range(16):
    if bar in (7, 15): cell = [('grind', 2, 2, 0, '1/16'), ('grind', 6, 2, 0, '1/16'), ('gun', 8, 8, 0, '1/16' if bar == 7 else '1/32')]
    elif bar in (3, 11): cell = [('grind', 2, 2, 0, '1/16'), ('grind', 6, 2, 0, '1/8'), ('grind', 10, 2, 0, '1/16'), ('gun', 12, 4, 0, '1/16')]
    elif bar == 4: cell = [('grind', 2, 2, 0, '1/16'), ('grind', 6, 2, 0, '1/8'), ('grind', 10, 2, 12, '1/16'), ('grind', 14, 2, 0, '1/16')]   # the early Fm
    else: cell = [('grind', 2, 2, 0, '1/16'), ('grind', 6, 2, 0, '1/8'), ('grind', 10, 2, 12 if bar % 2 else 0, '1/16'), ('grind', 13, 3, 0, '1/8T' if bar % 2 else '1/16')]
    D.append(cell)
json.dump(D, open('d_plan.json', 'w'))
print('wrote melody.json, b1_plan.json, d_plan.json')
