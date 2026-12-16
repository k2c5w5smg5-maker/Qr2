# Lays a song's parts out the way a person would in a DAW: a fixed set of tracks by role (kick, drums, 808, growl, lead, chords, pad,
# arp, bells, FX), not one track per preset. Each part is cut into clips where it rests for 4 bars or more. Each sound keeps one track
# all the way through; sounds of the same role share a track when they take turns, and a role only gets a second (third ...) track
# where its sounds really play at the same time.

GROUPS = ['Kick', 'Drums', '808 & Sub', 'Growl', 'Lead', 'Chords', 'Pad', 'Arp & Pluck', 'Bells & Perc', 'FX']
COLOR = {'Kick': (236, 112, 99), 'Drums': (236, 150, 99), '808 & Sub': (180, 120, 255), 'Growl': (210, 110, 200), 'Lead': (90, 200, 250),
         'Chords': (250, 205, 90), 'Pad': (110, 160, 230), 'Arp & Pluck': (240, 150, 200), 'Bells & Perc': (250, 230, 140), 'FX': (160, 165, 180)}
_ROLE = {
    '808 & Sub': 'bass sub subd tbass walk sine boom twob thumb glide 808 b808',
    'Growl': 'growl grit ugrowl wobble wob mid bear neuro howler hoover talk yoi rattle riddim chain donk reese',
    'Lead': 'lead vox double answer saw soar run bvoice brass wind hook solo',
    'Chords': 'stab cstab comp keys organ rhodes dx chop rave sky chord piano',
    'Pad': 'pad aurora strings choir',
    'Arp & Pluck': 'arp pluck chirp pvoice seq',
    'Bells & Perc': 'bell ubell twinkle pan wood mallet',
    'FX': 'fx hit impact zap laser stut synapse riser sweep noise',
}
ROLE_GROUP = {w: g for g, ws in _ROLE.items() for w in ws.split()}
KICK_PADS = {32, 33, 34, 35, 36}

def group_of(role):
    r = role.lower()
    for cand in (r, r.rstrip('0123456789'), r.rstrip('abcd')):         # growlA -> growl, pluck2 -> pluck
        if cand in ROLE_GROUP: return ROLE_GROUP[cand]
    return 'FX'

def clips_of(notes, gap=16.0):
    """splits sorted notes [(beat, len, pitch, vel)] into clips wherever nothing plays for `gap` beats"""
    out, cur, end = [], [], None
    for n in sorted(notes):
        if cur and n[0] - end >= gap: out.append(cur); cur = []; end = None
        cur.append(n); end = n[0] + n[1] if end is None else max(end, n[0] + n[1])
    if cur: out.append(cur)
    return out

def layout(parts):
    """parts: [(group, sound label, notes)]. Returns [dict(name, group, notes, clips=[(a, z, sound)], sounds=[...])], in GROUPS order.
    Each sound stays on one track for the whole song; a track takes another sound only where they never play at the same time."""
    by = {}
    for g, sound, notes in parts:
        for c in clips_of(notes, 2.0 if g == 'FX' else 16.0):        # FX hits are one-shots: they can sit between each other on one track
            by.setdefault((g, sound), []).append((min(b for b, l, p, v in c), max(b + l for b, l, p, v in c), c))
    lanes = {g: [] for g in GROUPS}
    order = sorted(by, key=lambda k: (min(a for a, z, c in by[k]), -sum(len(c) for a, z, c in by[k])))
    for g, sound in order:
        pcs = sorted(by[(g, sound)], key=lambda t: t[0])
        fits = lambda ln: all(z <= a2 + 1e-6 or z2 <= a + 1e-6 for a, z, c in pcs for a2, z2, s2 in ln['clips'])
        pick = next((ln for ln in lanes[g] if fits(ln)), None)
        if pick is None: pick = dict(group=g, notes=[], clips=[], sounds=[]); lanes[g].append(pick)
        pick['sounds'].append(sound)
        for a, z, c in pcs: pick['notes'] += c; pick['clips'].append((a, z, sound))
    out = []
    for g in GROUPS:
        for k, ln in enumerate(lanes[g]):
            ln['clips'].sort()
            merged = []
            for a, z, snd in ln['clips']:                       # the same sound carrying on after a short rest: one clip
                if merged and merged[-1][2] == snd and a - merged[-1][1] < 16.0: merged[-1] = (merged[-1][0], max(z, merged[-1][1]), snd)
                else: merged.append((a, z, snd))
            ln['clips'] = merged
            base = g if len(lanes[g]) == 1 else '%s %d' % (g, k + 1)
            ln['name'] = base + (' - ' + ln['sounds'][0] if len(ln['sounds']) == 1 else '')
            ln['notes'].sort(); out.append(ln)
    return out

def drum_lanes(hits):
    """hits [(beat, len, pad, vel)] -> the Kick track and the rest of the kit (one Drum Rack each)"""
    k = sorted(h for h in hits if h[2] in KICK_PADS); d = sorted(h for h in hits if h[2] not in KICK_PADS)
    return [x for x in (('Kick', k), ('Drums', d)) if x[1]]
