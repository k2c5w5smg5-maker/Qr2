#!/usr/bin/env python3
"""Writes Source/star/StarPresetBank.h: Magpipes' 300 factory presets for bass house.

Twenty families (organ bass, Reese, donk, wobble, talk bass, acid, FM bass, sub, square stack, rubber, metal, growl, formant,
jackin' stabs, garage keys, plucks, sync leads, pipe leads, pads, effects), fifteen variations of each, made with a fixed seed so
the bank is the same every time. Every preset is thick and layered (thicken()): wide detuned unison, a second oscillator layer, and
for the basses a solid mono sub under the wide top. Then:  skweepy_magpipes_check --levels  measures each one through the plug-in, and
  magpipes_presets.py --levels levels.txt  writes the bank again with every preset's Master set so it plays at its family's level.

    python3 Tools/magpipes_presets.py [--levels levels.txt]
"""
import os, random, sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, '..', 'Source', 'star', 'StarPresetBank.h')

# ---- indices (Source/star/StarTypes.h) --------------------------------------------------------------------------------------------
T = {n: i for i, n in enumerate(['Basic Shapes', 'Pulse Width', 'Harmonic Sweep', 'Spectral Tilt', 'Vowels', 'Choir', 'Digital FM', 'Drawbar Organ',
     'Glass', 'Hard Sync', 'Wavefold', 'Stairs', 'Odd to Even', 'Random Phase', 'Bass Growl', 'Resonant Sweep', 'Donk', 'Organ Bass', 'FM Growl',
     'Rubber', 'Square Stack', 'Hollow Pipe', 'Metal Bass', 'Talk Bass', 'Acid Saw', 'Sub Blend', 'Jacking Stab', 'Garage Bell'])}
MODE = {n: i for i, n in enumerate(['Standard', 'Bend', 'Mirror', 'Sync', 'Wrap', 'Formant', 'Fracture', 'Beast', 'Random', 'Jitter'])}
INS = {n: i for i, n in enumerate(['Off', 'Osc', 'Phase', 'Crush', 'Dist', 'Fold', 'Shift', 'Ring', 'Hold', 'Comb', 'Util', 'Anima'])}
FIL = {n: i for i, n in enumerate(['Ladder', 'Mono', 'Comb', 'Creak', 'Vowel', 'Scanner', 'SVF', 'SVFPar', 'SVFSer'])}
FX = {n: i for i, n in enumerate(['Off', 'Dimension', 'Eq', 'Flanger', 'Nonlinear', 'Phaser', 'Chorus', 'Reverb', 'Delay', 'Expander'])}
HARM = {n: i for i, n in enumerate(['Off', 'Octaves', 'Fifths', 'Major', 'Minor', 'Sus4', 'Min7', 'Maj7', 'Dom7', 'Min9', 'Fourths', 'SubFifth'])}
SYNC = {'free': 0, '1bar': 4, '1/2': 5, '1/4': 6, '1/8': 7, '1/16': 8, '1/32': 9, '1/4T': 11, '1/8T': 12, '1/16T': 13, '1/8.': 16, '1/4.': 15}
NMOD, NPERF, NTRACK, NMACRO = 8, 3, 4, 16
S_AMP, S_MOD, S_PERF, S_TRACK, S_MACRO = 1, 2, 2 + NMOD, 2 + NMOD + NPERF, 2 + NMOD + NPERF + NTRACK
S_VEL = S_MACRO + NMACRO; S_KEY, S_WHEEL, S_BEND, S_AT, S_BREATH, S_RND1, S_RND2 = S_VEL + 1, S_VEL + 2, S_VEL + 3, S_VEL + 4, S_VEL + 5, S_VEL + 6, S_VEL + 7
def OSC(o, w): return 2 + o * 10 + ['pitch', 'fine', 'pos', 'a', 'b', 'level', 'pan', 'pm1', 'pm2', 'aux'].index(w)
D_PITCH, D_PM1P, D_PM1L, D_PM2P, D_PM2L, D_N1L, D_N1C = 1, 22, 23, 24, 25, 26, 27
def DINS(k, w): return 30 + k * 3 + w
D_CUT, D_RES, D_THIRD, D_FMIX, D_AMP, D_PAN, D_FB, D_DET, D_SPREAD = 39, 40, 41, 42, 43, 44, 45, 46, 47
def DFX(k, w): return 48 + k * 3 + w

class P(dict):
    """A preset under construction: parameter id -> value, plus helpers that fill the next free matrix slot."""
    def __init__(self, **kv):
        super().__init__(**kv); self.slots = 0
    def slot(self, src, dst, amt, via=0):
        self.slots += 1; n = '%02d' % self.slots
        self['m%s_src' % n], self['m%s_dst' % n], self['m%s_amt' % n] = src, dst, round(amt, 3)
        if via: self['m%s_via' % n] = via
        return self
    def env(self, i, a=1, d=250, s=0.0, r=150, curve=0.6, vel=0.0):
        self.update({'mod%d_type' % i: 0, 'mod%d_attack' % i: a, 'mod%d_decay' % i: d, 'mod%d_sustain' % i: s, 'mod%d_release' % i: r, 'mod%d_curve' % i: curve, 'mod%d_vel' % i: vel})
        return self
    def lfo(self, i, sync='1/8', shape=0, rate=2.0, bip=True, retrig=True, glob=False, fade=0):
        self.update({'mod%d_type' % i: 2, 'mod%d_sync' % i: SYNC[sync], 'mod%d_shape' % i: shape, 'mod%d_rate' % i: rate, 'mod%d_bipolar' % i: int(bip),
                     'mod%d_retrig' % i: int(retrig), 'mod%d_global' % i: int(glob), 'mod%d_fade' % i: fade})
        return self
    def amp(self, a=1, d=400, s=0.8, r=120, vel=0.5):
        self.update(amp_attack=a, amp_decay=d, amp_sustain=s, amp_release=r, amp_vel=vel); return self
    def fx(self, k, kind, p1=.5, p2=.5, p3=.5, mix=.25):
        x = 'XYZ'[k]; self.update({'fx%s_type' % x: FX[kind], 'fx%s_p1' % x: p1, 'fx%s_p2' % x: p2, 'fx%s_p3' % x: p3, 'fx%s_mix' % x: mix}); return self
    def ins(self, k, kind, p1=.5, p2=.5, mix=1.0):
        x = 'ABC'[k]; self.update({'ins%s_type' % x: INS[kind], 'ins%s_p1' % x: p1, 'ins%s_p2' % x: p2, 'ins%s_mix' % x: mix}); return self
    def fil(self, kind, mode=0, cut=1200, res=.2, third=0.0, key=.3):
        self.update(fil_type=FIL[kind], fil_mode=mode, fil_cutoff=cut, fil_res=res, fil_third=third, fil_key=key); return self
    def osc(self, o, table, pos=0.0, mode='Standard', a=0.0, b=0.0, oct=0, semi=0, fine=0.0, level=.8, on=1):
        k = 'o%d_' % (o + 1)
        self.update({k + 'on': on, k + 'table': T[table], k + 'pos': pos, k + 'mode': MODE[mode], k + 'a': a, k + 'b': b, k + 'oct': oct, k + 'semi': semi, k + 'fine': fine, k + 'level': level})
        return self
    def performance(self, wheel_dst=D_CUT, wheel_amt=.3):
        """Every preset: the mod wheel and macros 1-4 do something useful, breath and aftertouch open the filter."""
        self.slot(S_WHEEL, wheel_dst, wheel_amt)
        self.slot(S_MACRO, D_CUT, .35).slot(S_MACRO + 1, OSC(0, 'pos'), .4).slot(S_MACRO + 2, OSC(0, 'a'), .5).slot(S_MACRO + 3, DFX(0, 2), .5)
        self.slot(S_AT, D_CUT, .2).slot(S_BREATH, D_CUT, .25)
        return self

# ---- the families --------------------------------------------------------------------------------------------------------------------
def organ_bass(r):
    p = P(vmode=1, glide=r.choice([0, 0, 25, 40])).osc(0, 'Organ Bass', pos=r.uniform(.2, .8)).osc(1, 'Drawbar Organ', pos=r.uniform(0, .6), oct=r.choice([0, 1]), level=r.uniform(.3, .6))
    p.fil(r.choice(['Ladder', 'SVF']), 0, r.uniform(500, 1600), r.uniform(.1, .35)).amp(1, r.uniform(180, 420), r.uniform(0, .35), 60)
    p.env(1, 1, r.uniform(120, 300)).slot(S_MOD, D_CUT, r.uniform(.25, .5))
    if r.random() < .5: p.ins(0, 'Dist', r.uniform(.2, .5), r.uniform(0, .6), .6)
    return p
def reese(r):
    p = P(vmode=1, glide=r.choice([0, 30, 60]), unison=r.choice([2, 3, 4]), unidetune=r.uniform(.25, .5), unispread=r.uniform(.5, .9))
    p.osc(0, 'Basic Shapes', pos=r.uniform(.55, .72)).osc(1, 'Basic Shapes', pos=r.uniform(.55, .72), fine=r.uniform(8, 22), level=.7)
    p.fil('Ladder', r.choice([0, 1]), r.uniform(350, 1100), r.uniform(.15, .4), r.uniform(.1, .5)).amp(3, 500, .9, 150)
    p.lfo(5, 'free', 6, r.uniform(.15, .5)).slot(S_MOD + 4, D_CUT, r.uniform(.08, .2))
    if r.random() < .6: p.ins(2, r.choice(['Dist', 'Fold']), r.uniform(.15, .45), r.uniform(.2, .7), r.uniform(.3, .7))
    return p
def donk(r):
    p = P(vmode=1).osc(0, 'Donk', pos=r.uniform(0, .7)).osc(1, 'Sub Blend', pos=r.uniform(0, .3), oct=-1, level=r.uniform(.3, .6))
    p.fil(r.choice(['Ladder', 'SVF']), 0, r.uniform(700, 2200), r.uniform(.2, .55)).amp(0, r.uniform(140, 300), 0, 60)
    p.env(1, 0, r.uniform(25, 70)).slot(S_MOD, D_PITCH, r.uniform(.25, .55))
    p.env(2, 0, r.uniform(90, 220)).slot(S_MOD + 1, D_CUT, r.uniform(.3, .6))
    return p
def wobble(r):
    p = P(vmode=1, glide=r.choice([0, 40])).osc(0, 'Bass Growl', pos=r.uniform(.2, .6), mode=r.choice(['Standard', 'Bend', 'Wrap']), a=r.uniform(.1, .5))
    p.osc(1, 'Basic Shapes', pos=.66, oct=-1, level=.5)
    p.fil('Ladder', 0, r.uniform(250, 600), r.uniform(.35, .7), r.uniform(.2, .6)).amp(2, 500, .9, 120)
    p.lfo(5, r.choice(['1/8', '1/4', '1/8T', '1/16', '1/8.']), r.choice([0, 1, 3]), retrig=True).slot(S_MOD + 4, D_CUT, r.uniform(.35, .6)).slot(S_MOD + 4, OSC(0, 'pos'), r.uniform(.1, .3))
    p.ins(1, r.choice(['Dist', 'Fold']), r.uniform(.3, .6), r.uniform(.2, .8), .6)
    return p
def talk(r):
    p = P(vmode=1, glide=r.choice([20, 50])).osc(0, 'Talk Bass', pos=r.uniform(0, .5), mode=r.choice(['Formant', 'Standard']), a=r.uniform(.2, .6))
    p.fil('Vowel', r.choice([0, 1]), r.uniform(600, 1500), r.uniform(.3, .6), r.uniform(.2, .7)).amp(2, 500, .85, 100)
    p.lfo(5, r.choice(['1/4', '1/8', '1/2']), r.choice([0, 6])).slot(S_MOD + 4, OSC(0, 'pos'), r.uniform(.25, .5)).slot(S_MOD + 4, D_THIRD, r.uniform(.2, .45))
    p.ins(2, 'Dist', r.uniform(.2, .45), r.uniform(0, .5), .5)
    return p
def acid(r):
    p = P(vmode=2, glide=r.uniform(40, 90)).osc(0, 'Acid Saw', pos=r.uniform(0, .6))
    p.fil(r.choice(['Ladder', 'Mono']), 0, r.uniform(250, 700), r.uniform(.6, .85), r.uniform(.2, .6)).amp(1, 300, .7, 80)
    p.env(1, 0, r.uniform(140, 320), 0, 100, vel=.5).slot(S_MOD, D_CUT, r.uniform(.4, .7)).slot(S_VEL, D_CUT, .15)
    if r.random() < .5: p.ins(2, 'Dist', r.uniform(.3, .6), r.uniform(.3, .8), .5)
    return p
def fm_bass(r):
    p = P(vmode=1).osc(0, r.choice(['FM Growl', 'Digital FM']), pos=r.uniform(0, .6)).update_ret(o1_pm1=r.uniform(.15, .45), pm1_ratio=r.choice([1, 2, 3, .5]))
    p.fil('SVF', 0, r.uniform(1200, 4000), r.uniform(.1, .3)).amp(0, r.uniform(250, 600), r.uniform(.3, .7), 80)
    p.env(1, 0, r.uniform(80, 250)).slot(S_MOD, OSC(0, 'pm1'), r.uniform(.3, .6))
    return p
def sub(r):
    p = P(vmode=1, glide=r.choice([0, 30])).osc(0, 'Sub Blend', pos=r.uniform(0, .5)).osc(1, 'Basic Shapes', pos=r.uniform(.3, .5), oct=1, level=r.uniform(.1, .3))
    p.fil('SVF', 0, r.uniform(300, 900), .1).amp(2, 500, .95, 120)
    if r.random() < .5: p.ins(2, 'Dist', r.uniform(.1, .3), 0, .4)
    return p
def square_stack(r):
    p = P(vmode=1).osc(0, 'Square Stack', pos=r.uniform(0, .8)).osc(1, 'Pulse Width', pos=r.uniform(.1, .5), oct=-1, level=.4)
    p.fil('Ladder', r.choice([0, 2]), r.uniform(500, 1500), r.uniform(.2, .45)).amp(0, r.uniform(200, 450), r.uniform(.2, .5), 70)
    p.env(1, 0, r.uniform(100, 250)).slot(S_MOD, D_CUT, r.uniform(.25, .5))
    return p
def rubber(r):
    p = P(vmode=1, glide=r.choice([30, 60, 90])).osc(0, 'Rubber', pos=r.uniform(0, .7), mode=r.choice(['Bend', 'Mirror']), a=r.uniform(.2, .6))
    p.fil('SVF', 0, r.uniform(500, 1400), r.uniform(.25, .5)).amp(0, 350, .5, 80)
    p.env(1, 0, r.uniform(40, 120)).slot(S_MOD, D_PITCH, r.uniform(-.3, -.15)).slot(S_MOD, OSC(0, 'a'), .3)
    return p
def metal(r):
    p = P(vmode=1).osc(0, 'Metal Bass', pos=r.uniform(0, .6), mode=r.choice(['Fracture', 'Standard', 'Jitter']), a=r.uniform(.1, .4))
    p.ins(0, r.choice(['Ring', 'Shift', 'Comb']), r.uniform(.2, .5), r.uniform(.2, .6), r.uniform(.3, .6))
    p.fil('Ladder', 0, r.uniform(500, 1400), r.uniform(.25, .5)).amp(1, 400, .7, 100)
    p.lfo(5, r.choice(['1/16', '1/8T', '1/8']), 4).slot(S_MOD + 4, DINS(0, 2), r.uniform(.2, .4))
    return p
def growl(r):
    p = P(vmode=1, unison=r.choice([1, 2])).osc(0, r.choice(['Bass Growl', 'FM Growl', 'Wavefold']), pos=r.uniform(.2, .8), mode='Beast', a=r.uniform(.3, .7), b=r.uniform(0, 1))
    p.osc(1, 'Sub Blend', oct=-1, level=.5)
    p.fil(r.choice(['Ladder', 'Creak', 'Ladder']), r.choice([0, 1]), r.uniform(500, 1600), r.uniform(.2, .5), r.uniform(.2, .6)).amp(1, 500, .9, 100)
    p.update_ret(perf1_on=1, perf1_rate=r.choice([2, 4]), perf1_pattern=r.choice([1, 3, 7, 11])).slot(S_PERF, OSC(0, 'pos'), r.uniform(.3, .6)).slot(S_PERF, D_CUT, r.uniform(.2, .4))
    p.ins(2, 'Dist', r.uniform(.2, .5), r.uniform(0, 1), .5)
    return p
def formant(r):
    p = P(vmode=1, glide=30).osc(0, 'Vowels', pos=r.uniform(0, 1), mode='Formant', a=r.uniform(.3, .7), b=r.uniform(0, .5)).osc(1, 'Sub Blend', oct=-1, level=.45)
    p.fil('Vowel', r.choice([0, 1]), r.uniform(700, 1600), r.uniform(.3, .5), r.uniform(.3, .7)).amp(1, 400, .85, 100)
    p.update_ret(perf1_on=1, perf1_rate=r.choice([2, 4, 6]), perf1_pattern=r.choice([2, 4, 6, 9])).slot(S_PERF, OSC(0, 'pos'), r.uniform(.4, .8))
    p['remote'] = 2
    return p
def stab(r):
    p = P(voices=8, unison=r.choice([2, 3, 4]), harmony=r.choice([HARM['Min7'], HARM['Min9'], HARM['Minor'], HARM['Dom7'], HARM['Sus4'], HARM['Maj7']]), unidetune=r.uniform(.05, .15))
    p.osc(0, r.choice(['Jacking Stab', 'Drawbar Organ', 'Organ Bass']), pos=r.uniform(0, .7), oct=1)
    p.fil(r.choice(['SVF', 'Ladder']), 0, r.uniform(900, 3000), r.uniform(.15, .4)).amp(0, r.uniform(150, 320), 0, r.uniform(60, 160))
    p.env(1, 0, r.uniform(80, 200)).slot(S_MOD, D_CUT, r.uniform(.25, .45))
    p.fx(0, 'Reverb', .45, .5, .2, r.uniform(.12, .22)).fx(1, r.choice(['Delay', 'Chorus']), .4, .35, .5, r.uniform(.1, .2))
    return p
def keys(r):
    p = P(voices=8).osc(0, r.choice(['Garage Bell', 'Glass', 'Digital FM']), pos=r.uniform(0, .8), oct=1).osc(1, 'Drawbar Organ', pos=r.uniform(0, .5), oct=1, level=r.uniform(.2, .45))
    p.fil('SVF', 0, r.uniform(2500, 7000), .15).amp(0, r.uniform(400, 900), r.uniform(.1, .4), 250)
    p.fx(0, 'Chorus', .3, .4, .6, .25).fx(1, 'Reverb', .5, .5, .2, r.uniform(.15, .3))
    return p
def pluck(r):
    p = P(voices=8, unison=r.choice([1, 2]), unidetune=.1).osc(0, r.choice(['Harmonic Sweep', 'Glass', 'Hard Sync', 'Pulse Width']), pos=r.uniform(0, .8), oct=1)
    p.fil(r.choice(['SVF', 'Ladder']), 0, r.uniform(600, 1800), r.uniform(.2, .5)).amp(0, r.uniform(150, 350), 0, r.uniform(120, 300))
    p.env(1, 0, r.uniform(60, 180)).slot(S_MOD, D_CUT, r.uniform(.4, .7))
    p.fx(0, 'Delay', r.choice([.25, .4, .5]), .35, .5, r.uniform(.12, .25)).fx(1, 'Reverb', .5, .5, .3, .15)
    return p
def sync_lead(r):
    p = P(vmode=2, glide=r.uniform(30, 80), unison=r.choice([1, 2, 3]), unidetune=.15).osc(0, r.choice(['Hard Sync', 'Basic Shapes']), pos=r.uniform(.2, .5), mode='Sync', a=r.uniform(.2, .5), oct=2)
    p.fil('SVF', 0, r.uniform(3000, 6500), .2).amp(4, 500, .85, 150)
    p.env(1, 0, r.uniform(200, 500)).slot(S_MOD, OSC(0, 'a'), r.uniform(.3, .5))
    p.lfo(5, 'free', 0, 5.2, fade=400).slot(S_MOD + 4, D_PITCH, .012)
    p.fx(0, 'Delay', .4, .4, .5, .18).fx(1, 'Reverb', .5, .5, .3, .15)
    return p
def pipe_lead(r):
    p = P(vmode=2, glide=r.uniform(20, 60), wind=0).osc(0, 'Hollow Pipe', pos=r.uniform(0, .7), oct=2).osc(1, 'Spectral Tilt', pos=r.uniform(.2, .6), oct=2, fine=7, level=.35)
    p.fil('SVF', 0, r.uniform(1800, 4000), .25).amp(r.uniform(5, 30), 400, .9, 180)
    p.lfo(5, 'free', 0, 5.0, fade=500).slot(S_MOD + 4, D_PITCH, .01)
    p.fx(0, 'Flanger', .2, .4, .3, r.uniform(.1, .25)).fx(1, 'Reverb', .5, .45, .3, .2)
    return p
def pad(r):
    p = P(voices=8, unison=r.choice([3, 4, 6]), unidetune=r.uniform(.15, .3), unispread=.9).osc(0, r.choice(['Choir', 'Glass', 'Spectral Tilt', 'Harmonic Sweep']), pos=r.uniform(0, .8), oct=1)
    p.osc(1, 'Basic Shapes', pos=.33, oct=1, fine=-6, level=.4)
    p.fil('SVF', 0, r.uniform(1200, 3500), .2).amp(r.uniform(250, 700), 1200, .8, r.uniform(700, 1500))
    p.lfo(5, '1bar', 6, glob=True).slot(S_MOD + 4, OSC(0, 'pos'), r.uniform(.15, .35))
    p.fx(0, 'Chorus', .3, .5, .7, .3).fx(1, 'Reverb', .75, .4, .3, r.uniform(.3, .45))
    return p
def fx_sound(r):
    p = P(voices=4).osc(0, r.choice(['Random Phase', 'Stairs', 'Resonant Sweep']), pos=r.uniform(0, 1), mode=r.choice(['Random', 'Jitter', 'Fracture']), a=r.uniform(.3, .8))
    p.update(n1_on=1, n1_type=r.choice([0, 7, 8, 10]), n1_color=r.uniform(.3, .8), n1_level=r.uniform(.3, .6))
    p.fil(r.choice(['Comb', 'Scanner', 'SVF']), 0, r.uniform(600, 3000), r.uniform(.4, .7), .4).amp(r.uniform(200, 1500), 1500, .9, 900)
    p.lfo(5, r.choice(['1bar', '1/2']), 2).slot(S_MOD + 4, D_CUT, r.uniform(.4, .7))
    p.fx(0, 'Phaser', .3, .6, .5, .3).fx(1, 'Reverb', .8, .4, .4, .4)
    return p

def thicken(p, fam, cat, r):
    """Every preset big, thick and layered: wide detuned unison, a second oscillator layer, and for the basses a solid mono sub
    (a SOLO oscillator or the Oscillator insert a octave down) so the low end stays tight under the wide top."""
    has2 = p.get('o2_on', 0) == 1
    saw = dict(table='Basic Shapes', pos=.66)
    def layer2(oct=0, level=.5):
        p.osc(1, saw['table'], pos=saw['pos'], oct=oct, fine=r.choice([-1, 1]) * r.uniform(7, 14), level=level)
    def sub_insert(level):
        used = {k for k in 'ABC' if p.get('ins%s_type' % k, 0)}
        for k, x in enumerate('ABC'):
            if x not in used:
                p.ins(k, 'Osc', .375, 0.0, level); return      # p1 .375 = an octave down, p2 0 = a sine
    if cat == 'Bass':
        if fam == 'Sub':
            p.update(unison=3, unidetune=r.uniform(.12, .2), unispread=r.uniform(.5, .7), o1_uni=0)      # the sine stays solid
            p['o2_level'] = max(p.get('o2_level', .2), .3)
            return p
        p.update(unison=max(p.get('unison', 1), r.choice([3, 4, 5])), unidetune=max(p.get('unidetune', 0), r.uniform(.15, .3)),
                 unispread=max(p.get('unispread', 0), r.uniform(.6, .85)))
        if has2 and (p.get('o2_table') == T['Sub Blend'] or p.get('o2_oct', 0) < 0):
            p['o2_uni'] = 0;  p['o2_level'] = max(p['o2_level'], .55)                                  # its sub layer: solo, solid
        else:
            if not has2: layer2(0, r.uniform(.4, .55))
            sub_insert(r.uniform(.35, .5))
    elif cat == 'Lead':
        p.update(unison=r.choice([5, 6, 7]), unidetune=r.uniform(.18, .3), unispread=r.uniform(.8, .95), o1_oct=0)
        if fam == 'Sync Lead': layer2(-1, r.uniform(.5, .62))
        else: p.update(o2_oct=-1, o2_level=r.uniform(.45, .55))
        p.fx(2, 'Dimension', .5, .5, .5, r.uniform(.25, .4))
    elif cat == 'Pad':
        p.update(unison=r.choice([7, 8]), unidetune=r.uniform(.25, .35), unispread=.95, o2_level=r.uniform(.45, .6), o2_fine=-9)
        p.fx(2, 'Dimension', .5, .5, .5, .3)
    elif cat == 'Keys':
        p.update(unison=3, unidetune=r.uniform(.08, .12), unispread=.7, o2_level=max(p.get('o2_level', .3), .4))
        p.fx(2, 'Dimension', .4, .5, .5, .25)
    elif cat == 'Pluck':
        p.update(unison=r.choice([4, 5]), unidetune=r.uniform(.12, .2), unispread=.8)
        if not has2: layer2(0, r.uniform(.4, .5))
        sub_insert(.25)
        p.fx(2, 'Dimension', .4, .5, .5, .25)
    elif cat == 'Stab':
        p.update(unidetune=r.uniform(.12, .18), unispread=.85)          # its unison voices are the chord
        if not has2: layer2(0, r.uniform(.5, .6))
        p.fx(2, 'Dimension', .5, .5, .5, .3)
    else:   # FX
        p.update(unison=4, unidetune=r.uniform(.25, .4), unispread=1.0)
        if not has2: layer2(0, .4)
    return p

def update_ret(self, **kv): self.update(kv); return self
P.update_ret = update_ret

FAMILIES = [  # (family, category, maker, name words)
    ('Organ Bass', 'Bass', organ_bass, ['Ninety One', 'Warehouse', 'Jackin', 'Chicago', 'Pump', 'Dirty Organ', 'Sunday', 'Velvet Rope', 'Back Room', 'Tunnel', 'Strobe', 'Cellar', 'Low Organ', 'Midnight', 'Club Org']),
    ('Reese', 'Bass', reese, ['Twin Saw', 'Drift', 'Undertow', 'Night Bus', 'Steel Reese', 'Grime', 'Cold Front', 'Shadow', 'Basement', 'Wide Reese', 'Thick Air', 'Subway', 'Riot', 'Long Reese', 'Fog']),
    ('Donk', 'Bass', donk, ['Donk', 'Hard Donk', 'Bouncer', 'Ping Donk', 'Rubber Donk', 'Click Donk', 'Bump', 'Hop', 'Kick Donk', 'Tin Donk', 'Short Donk', 'Bonk', 'Pebble', 'Thud', 'Knock']),
    ('Wobble', 'Bass', wobble, ['Wobbler', 'Swing Wob', 'Eighths', 'Triplet Wob', 'Slow Wob', 'Dotted', 'Shudder', 'Swirl', 'Quiver', 'Jelly', 'Warble', 'Bubble', 'Gargle', 'Wobble Up', 'Tremor']),
    ('Talk Bass', 'Bass', talk, ['Yapper', 'Mouth', 'Talk Box', 'Yoi', 'Chatter', 'Wah Talk', 'Gossip', 'Ooh Aah', 'Speech', 'Tongue', 'Jaw', 'Lips', 'Voice Box', 'Whisper Bass', 'Say What']),
    ('Acid', 'Bass', acid, ['Squelch', 'Acid Line', 'Three Oh', 'Rubber Acid', 'Slide', 'Smiley', 'Acid Rain', 'Burn', 'Squeal', 'Sting', 'Corrode', 'Hot Wire', 'Melt', 'Fizz', 'Etch']),
    ('FM Bass', 'Bass', fm_bass, ['Clang', 'FM Pluck', 'Digital Bass', 'Bell Bass', 'Ratio', 'Operator', 'Snap FM', 'Glass Bass', 'Chime Bass', 'Tine', 'Chirp', 'Spark', 'Fork', 'Prism', 'Shard']),
    ('Sub', 'Bass', sub, ['Sub Floor', 'Deep', 'Round Sub', 'Pressure', 'Pure Sub', 'Weight', 'Heartbeat', 'Rumble', 'Sine Floor', 'Low Down', 'Foundation', 'Under', 'Bedrock', 'Hum', 'Ground']),
    ('Square Stack', 'Bass', square_stack, ['Garage Square', 'Stack', 'Speed Garage', 'Two Step', 'Boxy', 'Square Up', 'Hollow Box', 'Brick', 'Blocks', 'Crate', 'Pillar', 'Frame', 'Cube', 'Grid', 'Tile']),
    ('Rubber', 'Bass', rubber, ['Elastic', 'Boing', 'Rubber Band', 'Stretch', 'Gum', 'Spring', 'Sling', 'Bounce Back', 'Yoyo', 'Bungee', 'Putty', 'Rebound', 'Slinky', 'Flex', 'Snap Back']),
    ('Metal', 'Bass', metal, ['Iron', 'Ringer', 'Clank', 'Forge', 'Anvil', 'Rivet', 'Chrome', 'Gear', 'Piston', 'Rail', 'Girder', 'Foundry', 'Bolt', 'Grinder', 'Scrap']),
    ('Growl', 'Bass', growl, ['Beast', 'Snarl', 'Grizzly', 'Roar', 'Maw', 'Feral', 'Howl', 'Bite', 'Fang', 'Claw', 'Lair', 'Prowl', 'Pack', 'Den', 'Wild']),
    ('Formant', 'Bass', formant, ['Vowel Chop', 'Ah Eh', 'Choir Bass', 'Ee Oh', 'Yeah', 'Uh Huh', 'Vocal Pump', 'Diva Bass', 'Chant', 'Mantra', 'Echo Mouth', 'Oi', 'Hey', 'Woah', 'Mmm']),
    ('Stab', 'Stab', stab, ['Jackin Stab', 'Minor Seven', 'Rave Stab', 'Nine Stab', 'House Chord', 'Sus Stab', 'Classic Chord', 'Hit', 'Punch Chord', 'Stab Up', 'Uplift', 'Blast', 'Shot', 'Clipped', 'Spot']),
    ('Garage Keys', 'Keys', keys, ['Garage Bell', 'Glass Keys', 'Organ Bell', 'Chime', 'Sparkle', 'Bell Tower', 'Crystal', 'Ice', 'Dew', 'Glint', 'Twinkle', 'Halo Keys', 'Pearl', 'Opal', 'Frost']),
    ('Pluck', 'Pluck', pluck, ['Pluck', 'Pizz', 'Plink', 'Tick', 'Drop', 'Ripple', 'Pick', 'Flick', 'Tap', 'Nudge', 'Pip', 'Blip', 'Dot', 'Dash', 'Spark Pluck']),
    ('Sync Lead', 'Lead', sync_lead, ['Sync Lead', 'Laser', 'Rip', 'Scream', 'Cutter', 'Blade', 'Torch', 'Beam', 'Arc', 'Bolt Lead', 'Flash', 'Streak', 'Flare', 'Neon', 'Glow']),
    ('Pipe Lead', 'Lead', pipe_lead, ['Pipe', 'Breath Lead', 'Air Lead', 'Wind Lead', 'Reed', 'Hollow', 'Tube', 'Chimney', 'Pan', 'Siren', 'Calling', 'Signal', 'Beacon', 'Horizon', 'Sky']),
    ('Pad', 'Pad', pad, ['Halo', 'Cloud', 'Aurora', 'Nebula', 'Drift Pad', 'Haze', 'Mist', 'Velvet', 'Dawn', 'Dusk', 'Glow Pad', 'Silk', 'Vapour', 'Orbit', 'Cosmos']),
    ('FX', 'FX', fx_sound, ['Riser', 'Sweep', 'Abduction', 'Tractor Beam', 'Saucer', 'Landing', 'Signal Lost', 'Static Storm', 'Warp', 'Hyperspace', 'Transmission', 'Probe', 'Crop Circle', 'Area 51', 'Mothership']),
]
TARGET = {'Bass': 0.13, 'Stab': 0.10, 'Keys': 0.08, 'Pluck': 0.08, 'Lead': 0.09, 'Pad': 0.07, 'FX': 0.06}

def build():
    r = random.Random(20261212)
    out = []
    for fam, cat, make, words in FAMILIES:
        for k, w in enumerate(words):
            p = make(r)
            p.performance()
            if cat == 'Bass' and r.random() < .35: p.fx(2, r.choice(['Dimension', 'Expander', 'Nonlinear']), .4, .4, .4, r.uniform(.1, .3))
            thicken(p, fam, cat, random.Random('%s %s' % (fam, w)))
            vals = {k2: v for k2, v in p.items()}
            out.append((w, cat + ' / ' + fam, vals))
    names = [o[0] for o in out]
    dup = {n for n in names if names.count(n) > 1}
    assert not dup, dup
    return out

def write(bank, gains=None):
    lines = ['// Written by Tools/magpipes_presets.py: do not edit by hand.', '#pragma once', '#include <vector>', 'namespace skweepy::star::presets', '{',
             'inline const std::vector<BankEntry>& bank()', '{', '    static const std::vector<BankEntry> b {']
    for i, (name, cat, vals) in enumerate(bank):
        v = dict(vals)
        if gains and name in gains: v['master'] = round(max(-24.0, min(12.0, gains[name])), 2)
        body = ';'.join('%s=%s' % (k, ('%g' % x) if isinstance(x, float) else x) for k, x in v.items())
        lines.append('        { "%s", "%s", "%s" },' % (name, cat, body))
    lines += ['    };', '    return b;', '}', '} // namespace skweepy::star::presets', '']
    open(OUT, 'w').write('\n'.join(lines))

if __name__ == '__main__':
    bank = build()
    gains = None
    if len(sys.argv) >= 3 and sys.argv[1] == '--levels':
        import math
        gains = {}
        meas = {}
        for ln in open(sys.argv[2]):
            t = ln.rstrip('\n').split('\t')
            if len(t) >= 6 and t[0] == 'P': meas[t[2]] = (float(t[3]), float(t[4]))
        for name, cat, vals in bank:
            if name not in meas: continue
            rms, pk = meas[name]
            old = vals.get('master', 0.0)
            want = 20 * math.log10(TARGET[cat.split(' / ')[0]] / max(rms, 1e-6))
            want = min(want, 20 * math.log10(0.85 / max(pk, 1e-6)))           # and never a peak over 0.85
            gains[name] = old + want
    write(bank, gains)
    print('wrote %d presets to %s' % (len(bank), os.path.normpath(OUT)))
