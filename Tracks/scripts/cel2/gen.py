import json, random
random.seed(21)
BPM = 140; SB = 8; MINOR = [0, 2, 3, 5, 7, 8, 10]
def deg(key, d, octave=0): return key + MINOR[d % 7] + 12 * (d // 7) + 12 * octave
Pa = [(0, .5, 4), (.75, .5, 2), (1.5, 1, 0), (3, .5, 1), (3.5, .5, 2)]; Pb = [(0, .75, 4), (.75, .75, 5), (1.5, 2, 7)]; Pc = [(0, 1.5, 2), (1.5, .5, 4), (2, 1.8, 7)]
Pd = [(0, .5, 7), (.5, .5, 6), (1, .5, 4), (2, .75, 6), (2.75, .75, 4), (3.5, .5, 2)]; Pe = [(0, 1, 4), (1, .5, 7), (1.5, .5, 4), (2, 1.9, 2)]; Pf = [(0, 1.9, 4), (2, 1.9, 2)]
Pg = [(0, .5, 0), (.5, .5, 2), (1, .5, 4), (1.5, .5, 7), (2, .5, 4), (2.5, .5, 2), (3, .9, 4)]; Ph = [(0, 3.8, 2)]
MOT = dict(A=[Pa, Pb, Pa, Pc], B=[Pd, Pe, Pd, Pf], C=[Pf, Pc, Pf, Ph], D=[Pg, Pg, Pe, Pb], E=[Pe, Pa, Pc, Pf])
PROG = [[0, 5, 2, 6], [0, 3, 5, 4], [0, 6, 5, 6], [5, 6, 0, 0], [0, 2, 5, 3]]
ARP = [[0, 2, 4, 7, 4, 2, 4, 7, 9, 7, 4, 2, 4, 7, 4, 2], [0, None, 4, None, 7, None, 4, 2, None, 4, None, 7, 9, None, 7, 4], [0, 4, 7, 4, 2, 4, 7, 9]]
KICK = [[0, .75, 2.5], [0, 1.5, 2.75, 3.5], [0, .75, 2.5, 3.25], [0, 1.5, 2.5, 3.75]]
GR_A = [[(0, .95), (1, .45), (1.5, .45)], [(0, .45), (.5, .45), (1, .95)], [(0, 1.45), (1.5, .45)], [(0, .3), (.33, .3), (.67, .3), (1, .95)]]
GR_B = [[(2.5, .45), (3, .22), (3.25, .22), (3.5, .45)], [(2.5, .7), (3.25, .7)], [(2.5, .45), (3, .95)], [(2.5, .22), (2.75, .22), (3, .45), (3.5, .45)]]
# key (tonic near middle C), style, progression, motif, then the presets by role
SC = [dict(key=57, st='cel', pr=0, mo='A', pad=['Heaven Pad'], bass=['Velvet Sub'], lead='Melodica', pluck='Music Box', arp=1),
      dict(key=57, st='trap', pr=0, mo='B', pad=['Velvet Strings'], bass=['Glide 808'], lead='Starlight Lead', pluck='Star Pluck', arp=0, chop='Ooh Chop'),
      dict(key=53, st='dub', pr=2, mo='D', pad=['Aurora'], bass=['Liquid Growl', 'Halo Wobble'], lead='Talk Lead', pluck='Sparkle Arp', arp=0, stab='Rave Angel'),
      dict(key=62, st='cel', pr=4, mo='E', pad=['Night Drone'], bass=['Purr Bass'], lead='Sitar', pluck='Gamelan', arp=1, tick=1),
      dict(key=55, st='trap', pr=1, mo='A', pad=['Glass Cathedral'], bass=['Deep Pulse'], lead='Silk Whistle', pluck='Kalimba Sky', arp=1, chop='Wub Stab'),
      dict(key=55, st='dub', pr=1, mo='B', pad=['Vox Cloud'], bass=['Formant Yawn', 'Sync Snarl'], lead='Neon Sync', pluck='Pizz Pop', arp=2, stab='Choir Stab'),
      dict(key=60, st='cel', pr=3, mo='C', pad=['Angel Breath', 'Organ Halo'], bass=['Velvet Sub'], lead='Fold Flute', pluck='Harp Glint', arp=2, keys='Silk Keys'),
      dict(key=60, st='two', pr=3, mo='D', pad=['Pulse Tide'], bass=['Halo Wobble'], lead='Crystal Saw', pluck='Comb Pluck', arp=0, chop='Glitch Bits'),
      dict(key=64, st='trap', pr=2, mo='E', pad=['Silver Lining'], bass=['Glide 808'], lead='Siren Angel', pluck='Moon Bell', arp=2, keys='Silk Keys'),
      dict(key=64, st='dub', pr=2, mo='A', pad=['Digital Dawn'], bass=['Neuro Silk', 'Stair Stepper'], lead='Odd Lead', pluck='Laser Harp', arp=1, stab='Rave Angel'),
      dict(key=59, st='cel', pr=4, mo='C', pad=['Starfield', 'Warm Blanket'], bass=['Velvet Sub'], lead='Vibra Glass', pluck='Digi Mallet', arp=1, answer='Sitar'),
      dict(key=59, st='trap', pr=0, mo='B', pad=['Breathing Pad', 'Tilt Swell'], bass=['Deep Pulse'], lead='Square Glide', pluck='Star Pluck', arp=0, double='Melodica'),
      dict(key=57, st='dub', pr=0, mo='A', pad=['Heaven Pad', 'Comb Mist'], bass=['Liquid Growl', 'Purr Bass'], lead='Starlight Lead', pluck='Gamelan', arp=0, stab='Choir Stab', hats=1)]
BARS = SB * len(SC); LEN = BARS * 4 + 12
S = {}; ROLE = {}; EXTRA = {}
def add(role, pre, *n): k = pre; S.setdefault(k, []).append(n); ROLE.setdefault(k, role)
D = dict(kick=[], snare=[], clap=[], hat=[], ohat=[], tick=[], crash=[])
def hats(t, dens):
    k = 0.0
    while k < 4:
        if random.random() < dens and k % 1 == 0:
            div = random.choice([3, 4, 6])
            for j in range(div): D['hat'].append((t + k + j * .5 / div, .45 + .5 * j / div))
        else: D['hat'].append((t + k, 1.0 if k % 1 == 0 else .6))
        k += .5
for si, sc in enumerate(SC):
    key = sc['key']; st = sc['st']; pr = PROG[sc['pr']]; mot = MOT[sc['mo']]
    for lb in range(SB):
        b = si * SB + lb; t = b * 4; c = lb % 4; cd = pr[c]; last = lb == SB - 1
        broot = 51 + (deg(key, cd) - 51) % 12                                   # bass note: its sub lands in 78 to 147 Hz
        chord = [deg(key, cd + o) for o in (0, 2, 4, 6)]; chord = [n - 12 if n > key + 9 else n for n in chord]
        for p in sc['pad']:
            for n in chord + [chord[0] + 12]: add('pad', p, t, 3.95, n, 78)
        if 'keys' in sc:
            for i, n in enumerate(chord): add('keys', sc['keys'], t + i * .05, 3.6, n, 80)
        # melody: in from the third bar of a scene, so every scene opens on its pads and groove
        if lb >= 2 or st == 'cel':
            for bt, ln, d in mot[c]:
                add('lead', sc['lead'], t + bt, ln, deg(key, cd + d, 1 if st != 'cel' else 0) + (0 if sc['lead'] not in ('Sitar',) else -12) + 12 * (sc['lead'] in ('Melodica', 'Vibra Glass', 'Fold Flute')), 100)
                if 'double' in sc and lb >= 4: add('lead', sc['double'], t + bt, ln, deg(key, cd + d, 1), 86)
            if 'answer' in sc and c % 2 == 1:
                for bt, ln, d in Pg: add('lead', sc['answer'], t + bt, ln, deg(key, cd + d, 0), 88)
        ar = ARP[sc['arp']]; step = 4.0 / len(ar)
        if lb >= (0 if st == 'cel' else 1):
            for i, d in enumerate(ar):
                if d is not None: add('pluck', sc['pluck'], t + i * step, step * .8, deg(key, cd + d, 1), 70 + 22 * (i % 4 == 0))
        if st == 'cel':
            add('bass', sc['bass'][0], t, 3.8, broot, 100)
            if sc.get('tick') or lb >= 4: D['tick'] += [(t + k * .5, .8 if k % 2 == 0 else .5) for k in range(8)]
            if lb >= 4: D['clap'].append((t + 2, .7))
        elif st == 'trap':
            ks = KICK[c]
            for i, k in enumerate(ks):
                D['kick'].append((t + k, 1.0)); end = ks[i + 1] if i + 1 < len(ks) else 4.0
                add('bass', sc['bass'][0], t + k, min(end - k, 1.8) * .96, broot, 108)
            D['snare'].append((t + 2, 1.0)); D['clap'].append((t + 2, 1.0)); hats(t, .25)
            if c == 3: D['snare'] += [(t + 3.5, .5), (t + 3.75, .7)]; D['ohat'].append((t + 3.5, 1.0))
        elif st == 'dub':
            for k in ([0, 2.5] if c % 2 == 0 else [0, 1.5, 2.75]): D['kick'].append((t + k, 1.0))
            D['snare'].append((t + 2, 1.0)); D['clap'].append((t + 2, 1.0)); hats(t, .3 if sc.get('hats') else .1)
            if c == 3: D['snare'] += [(t + 3.5, .5), (t + 3.75, .7)]
            for bt, ln in GR_A[(b * 3) % 4]: add('bass', sc['bass'][0], t + bt, ln, broot, 110)
            for bt, ln in GR_B[(b * 5 + 1) % 4]: add('bass', sc['bass'][1], t + bt, ln, broot, 108)
        elif st == 'two':
            for k in (0, 2.5): D['kick'].append((t + k, 1.0))
            for k in (1, 3): D['snare'].append((t + k, .9)); D['clap'].append((t + k, .8))
            hats(t, .15); D['ohat'].append((t + 1.5, .8))
            for bt, ln in ((0, .9), (1.5, .45), (2.5, .9), (3.5, .45)): add('bass', sc['bass'][0], t + bt, ln, broot, 106)
        if 'chop' in sc and lb >= 2:
            for bt in ((1, 1.25, 3.5) if c % 2 == 0 else (.5, 3, 3.25)): add('chop', sc['chop'], t + bt, .22, chord[2] + 12, 100)
        if 'stab' in sc and c in (0, 2):
            for n in chord: add('stab', sc['stab'], t, .4, n + 12, 104)
        if last:                                                                  # into the next scene: a swell, and a riser before the loud ones
            nxt = SC[si + 1] if si + 1 < len(SC) else None
            if nxt:
                nk = nxt['key']; nc = PROG[nxt['pr']][0]
                for n in [deg(nk, nc + o) for o in (0, 2, 4)]: add('fx', 'Reverse Swell', t + .5, 3.45, n, 96)
    t0 = si * SB * 4
    add('fx', 'Shimmer Hit', t0, 4, deg(key, 0, 1), 100); D['crash'].append((t0, 1.0 if st != 'cel' else .5))
    if st == 'cel': add('fx', 'Downlifter', t0, 6, 60, 90)
    if si + 1 < len(SC) and SC[si + 1]['st'] != 'cel':
        add('fx', 'Sky Riser', t0 + (SB - 2) * 4, 8, deg(key, 0), 100); EXTRA.setdefault('Sky Riser', []).append('ramp %d %d macro1 0 1' % (t0 + (SB - 2) * 4, t0 + SB * 4))
        k = 0.0
        while k < 4: D['snare'].append((t0 + (SB - 1) * 4 + k, .3 + .12 * k)); k += .5 if k < 2 else .25
names = {}
for i, (k, notes) in enumerate(sorted(S.items())):
    fn = '%02d_%s_%s' % (i, ROLE[k], k.lower().replace(' ', '')); names[fn] = dict(role=ROLE[k], preset=k)
    with open('scores/%s.score' % fn, 'w') as f:
        f.write('bpm %d\npreset %s\nlength %d\n' % (BPM, k, LEN))
        for e in EXTRA.get(k, []): f.write(e + '\n')
        for n in sorted(notes): f.write('note %.4f %.4f %d %d\n' % n)
json.dump({'bpm': BPM, 'bars': BARS, 'sb': SB, 'styles': [s['st'] for s in SC], 'kicks': sorted(set(x for x, _ in D['kick'])), 'drums': D, 'stems': names}, open('meta.json', 'w'))
print(len(S), 'presets used;', BARS, 'bars')
