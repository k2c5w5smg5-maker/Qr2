# What the Super Mix is made of: each song's project (its scores, roles, plug-ins and presets) and how a time in the song maps to the
# file the mix took its part from. Shared by the Ableton builders.
import os, json, re, glob
from make_mid import read_score
OWN_KIT = {'jazz3': {'kick': 'drum_heavy_kick', 'cow': 'drum_cowbell', 'pedal': 'drum_cymbal_pedal', 'tom': 'drum_tom_mid_soft', 'ghost': 'drum_snare_soft',
                     'crash': 'drum_splash_soft'},
           'remix': {'boom': 'bd_808'}}

S = '/tmp/claude-0/-home-user-Qr2/b075f5d3-1189-50cd-89c9-da236638e3e7/scratchpad/'
P = json.load(open(S + 'supermix/project_v5.json'))
BPM = P['bpm']; CUTB = P['cutb']; BAR = 4 * 60.0 / 140
CHEEP = re.findall(r'\{ "([A-Z0-9][^"]*)",', open('/home/user/Qr2/SkweepyCheep/Source/FactoryPresets.h').read())
TOOLS = {'bass': 'Bittern', 'kiwi': 'Kiwibird', 'cheep': 'Skweepy Cheep', 'hyb': 'Mockingbird', 'mag': 'Magpipes', 'b': 'Bittern', 'k': 'Kiwibird', 'c': 'Skweepy Cheep'}
PROJ_OF = {'Funk Organ Glitch calm': 'jazz3', 'Glitch Hop clean': 'tipper2', 'Bittern Drop long': 'remix', 'Celestial Ultra III short wobble': 'halo3'}

def parts_of(proj):
    """[(name, role, tool, preset, score bpm, beat offset, notes)] for every score of a project."""
    d = S + proj; M = json.load(open(d + '/meta.json')); st = M.get('stems') or {}
    sdir = d + ('/scores2' if proj == 'halo' else '/scores'); out = []
    for f in sorted(glob.glob(sdir + '/*.score')):
        fn = os.path.basename(f)[:-6]; bpm, pre, notes = read_score(f)
        if not notes: continue
        base, ext = (fn.rsplit('.', 1) + [''])[:2] if '.' in fn else (fn, '')
        w = base.split('_'); off = 0.0
        if proj in ('halo', 'halo3'): role, tool = w[1], w[2]; info = st.get(fn, {}); off = info.get('scene', 0) * M['sb'] * 4
        elif proj in ('fus', 'fus2'): tool = {'b': 'bass', 'k': 'kiwi', 's': 'cheep'}.get(w[0], 'cheep'); role = (M.get('roles') or {}).get(fn, w[1])
        elif proj == 'remix': role = base; tool = (M.get('tools') or {}).get(base, 'bass')
        elif proj == 'cel2': role, tool = w[1], 'kiwi'
        elif proj == 'jazz3': role, tool = w[1], ext or 'c'
        else: role, tool = w[0], ext or 'c'
        if proj == 'sgd': role = {'b808': 'bass', 'grw': 'growl', 'sub': 'sub', 'wob': 'wobble', 'saw': 'lead', 'sawhook': 'lead'}.get(base, base)
        tname = TOOLS.get(tool, tool)
        if tname == 'Skweepy Cheep' and pre.isdigit() and int(pre) < len(CHEEP): pre = CHEEP[int(pre)]
        out.append((fn, role, tname, pre or base, bpm, off, notes))
    return out, M

def variant_times(name, s):
    """the times (s) in the file the mix took its stretch from, for a time s in the project's own song"""
    if name == 'Bittern Drop long': return ([s - 24 * BAR] if 24 * BAR <= s < 48 * BAR else []) + ([s + 24 * BAR] if s < 48 * BAR else [])
    if name == 'Celestial Ultra III short wobble': return [s] if s < 98 * BAR else [s - 4 * BAR] if s >= 102 * BAR else []
    return [s]

