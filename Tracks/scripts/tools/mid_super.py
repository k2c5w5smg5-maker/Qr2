# The Skweepy Super Mix as an Ableton-ready folder: one multitrack MIDI file at 140 BPM with every song's parts placed exactly where they
# play in the mix (each song's own notes, moved and time-stretched the way its audio was), the drums for a Drum Rack, Woodpecker's moves
# and the stops as trigger tracks, the songs as markers; plus each song's audio clip as used, the finished mix, the kit, a track sheet,
# and the arrangement drawn as MIDI.
import sys, os, json, re, shutil, glob, numpy as np, soundfile as sf
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from make_mid import Song, read_score, PAD, drum_sample, NOTE_NAME, parse_back
OWN_KIT = {'jazz3': {'kick': 'drum_heavy_kick', 'cow': 'drum_cowbell', 'pedal': 'drum_cymbal_pedal', 'tom': 'drum_tom_mid_soft', 'ghost': 'drum_snare_soft',
                     'crash': 'drum_splash_soft'},
           'remix': {'boom': 'bd_808'}}
from piano_roll import draw

S = '/tmp/claude-0/-home-user-Qr2/b075f5d3-1189-50cd-89c9-da236638e3e7/scratchpad/'
OUT = sys.argv[1]; MIXWAV = sys.argv[2]; P = json.load(open(S + 'supermix/project_v5.json'))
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

ROLE_COL = [('bass', (180, 120, 255)), ('808', (180, 120, 255)), ('sub', (150, 100, 230)), ('growl', (210, 110, 200)), ('wob', (210, 110, 200)),
            ('lead', (90, 200, 250)), ('vox', (90, 200, 250)), ('answer', (90, 200, 250)), ('pad', (110, 160, 230)), ('keys', (120, 220, 170)),
            ('comp', (120, 220, 170)), ('organ', (120, 220, 170)), ('stab', (250, 205, 90)), ('pluck', (240, 150, 200)), ('arp', (240, 150, 200)),
            ('chirp', (250, 230, 140)), ('bell', (250, 230, 140)), ('twinkle', (250, 230, 140)), ('fx', (160, 165, 180))]
def rcol(role): return next((c for k, c in ROLE_COL if k in role.lower()), (160, 200, 110))

os.makedirs(OUT, exist_ok=True); clipdir = os.path.join(OUT, 'Song clips (audio)'); os.makedirs(clipdir, exist_ok=True)
kitdir = os.path.join(OUT, 'Drum Kit samples'); os.makedirs(kitdir, exist_ok=True)
song = Song(BPM); lanes = []; sheet = ['SKWEEPY SUPER MIX (5-20 extended v5) - track sheet', '', '140 BPM, 4/4. Bar 1 = 0:00 of the mix. Every song was time-stretched to 140 BPM;',
                                       'its MIDI below is stretched the same way, so it lines up with the audio.', '', 'Songs (also markers in the MIDI file):']
ntr = 0; nnotes = 0; allhits = []; pads_used = set()
mmss = lambda b: '%d:%02d' % (int(b * 60 / BPM) // 60, int(b * 60 / BPM) % 60)
segs = [(i, s) for i, s in enumerate(P['segs']) if s['start'] + s['bars'] * 4 > CUTB + 1]
for k, (i, s) in enumerate(segs):
    proj, name = s['path'].split('/', 1); proj = PROJ_OF.get(name, proj); title = P['title'].get(str(i), name)
    eff = BPM / s['ratio']; a_mix = s['start'] - CUTB; z_mix = a_mix + s['bars'] * 4
    vis_a = max(0.0, a_mix)
    song.marker(vis_a, '%02d %s' % (k + 1, title))
    sheet.append('  bar %3d  %s  %02d %s  (from %d:%02d in the song%s, %d bars)' % (vis_a // 4 + 1, mmss(vis_a), k + 1, title, int(s['t0']) // 60, int(s['t0']) % 60,
                 ', x%.2f speed' % s['ratio'] if abs(s['ratio'] - 1) > 1e-3 else '', s['bars']))
    # the song's audio as it plays in the mix (before Woodpecker and the master), trimmed to what is heard
    seg = S + 'supermix/seg3/r%02d.wav' % i
    if os.path.exists(seg):
        y, sr = sf.read(seg, always_2d=True); y = y[:int(round(s['bars'] * 4 * 60 / BPM * sr))]
        if a_mix < 0: y = y[int(round(-a_mix * 60 / BPM * sr)):]
        cn = '%02d %s (bar %d).wav' % (k + 1, re.sub(r'[\\/:*?"<>|]', '', title), vis_a // 4 + 1); sf.write(os.path.join(clipdir, cn), y, sr, subtype='PCM_24')
    def to_mix(src_sec):
        return [a_mix + (v - s['t0']) * eff / 60.0 for v in variant_times(name, src_sec)]
    if proj == 'mock':
        lanes.append(dict(name='%02d %s' % (k + 1, title), sub='audio only (no project files kept)', color=(120, 125, 140), clips=[(vis_a, z_mix, 'audio clip')], notes=[]))
        continue
    parts, M = parts_of(proj)
    lane_notes, lane_clips, lane_tools = [], [], set()
    for fn, role, tool, pre, sbpm, off, notes in parts:
        tn = []
        for b, l, p, v in notes:
            ss = (b + off) * 60.0 / sbpm
            for mb in to_mix(ss):
                ml = l * 60.0 / sbpm * eff / 60.0
                if mb + ml <= max(a_mix, 0) or mb >= z_mix: continue
                b0 = max(mb, a_mix, 0.0); tn.append((b0, min(mb + ml, z_mix) - b0, p, v))
        if not tn: continue
        tn.sort(); trk = '%02d %s - %s: %s' % (k + 1, title[:22], tool, pre)
        song.track(trk, tn); ntr += 1; nnotes += len(tn); lane_notes += tn; lane_tools.add(tool)
        lane_clips.append((tn[0][0], max(b + l for b, l, p, v in tn), ''))
    # drums (each song's own samples: the jazz songs play the jazz kit, the Bittern Drop's 'boom' is the 808)
    hits = []
    for key, lst in (M.get('drums') or {}).items():
        if not isinstance(lst, list): continue
        smp = OWN_KIT.get(proj, {}).get(key) or drum_sample(key); pad = PAD[smp]
        for h in lst:
            try: b, g = (float(h[0]), float(h[1])) if isinstance(h, (list, tuple)) else (float(h), 1.0)
            except (TypeError, ValueError): continue
            for mb in to_mix(b * 60.0 / M['bpm']):
                if max(a_mix, 0) <= mb < z_mix: hits.append((mb, 0.25, pad, int(round(127 * min(1.0, max(0.05, g)))))); pads_used.add((pad, smp))
    if hits:
        hits.sort(); song.track('%02d %s - Drums (Drum Rack: sampled kit)' % (k + 1, title[:22]), hits, channel=9); ntr += 1; allhits += hits
    lanes.append(dict(name='%02d %s' % (k + 1, title), sub=', '.join(sorted(lane_tools)) + ('  +  drums' if hits else ''), color=(110, 210, 150) if k % 2 else (90, 200, 250),
                      clips=[(vis_a, z_mix, '%d parts' % len(lane_clips))], notes=lane_notes))

# Woodpecker moves and the stops
wp = {}
for w in P['wp']:
    if w['at'] + w['len'] > CUTB: wp.setdefault(w['preset'], []).append(w)
for pre, lst in sorted(wp.items()):
    song.track('Woodpecker: %s (on the master)' % pre, [(max(0, w['at'] - CUTB), w['len'], 60, int(127 * w.get('mix', 1.0))) for w in lst]); ntr += 1
stops = [(a - CUTB, b - a, 60, 127) for a, b in P['stops'] if a > CUTB]
song.track('Stops (volume to silence: Woodpecker output, or a utility gain)', stops); ntr += 1
for pad, smp in sorted(pads_used):
    src = next((S + d + '/drums/' + smp + '.flac' for d in ('trap', 'jazz') if os.path.exists(S + d + '/drums/' + smp + '.flac')), '')
    if not src: print('NO SAMPLE FILE for', smp)
    if os.path.exists(src): shutil.copyfile(src, os.path.join(kitdir, '%d %s %s.flac' % (pad, NOTE_NAME(pad), smp)))
mid = song.save(os.path.join(OUT, 'Skweepy Super Mix v5.mid'))
shutil.copyfile(MIXWAV, os.path.join(OUT, 'Skweepy Super Mix v5 (finished mix).wav'))
END = P['segs'][-1]['start'] + P['segs'][-1]['bars'] * 4 - CUTB
sheet += ['', 'MIDI tracks: %d. Each is named "<song number> <song> - <plug-in>: <preset>"; load that plug-in and preset on it.' % ntr,
          'Drum tracks (MIDI channel 10) play a Drum Rack; the samples are in "Drum Kit samples", named by pad:']
sheet += ['  note %d (%s)  %s' % (p, NOTE_NAME(p), s) for p, s in sorted(pads_used)]
sheet += ['', 'Woodpecker tracks: Woodpecker on the master in trigger mode with the preset named, fed by the track\'s notes (C3 = press; velocity = mix).',
          'Stops: each note is a dead stop (the mix silenced for the note\'s length).', '',
          '"Song clips (audio)": each song exactly as it plays in the mix before Woodpecker and the master, already at 140 BPM; drop each at the bar in its name.',
          '"Skweepy Super Mix v5 (finished mix).wav": the finished mix, from bar 1 (warp at 140 BPM).',
          'Mockingbird Demo has no project files any more, so it is audio only.']
open(os.path.join(OUT, 'Track sheet.txt'), 'w').write('\n'.join(sheet) + '\n')
back, tempos = parse_back(mid)
lanes.append(dict(name='Drums (all songs)', sub='Drum Rack, %d pads, %d hits' % (len(pads_used), len(allhits)), color=(236, 112, 99), drum=True,
                  clips=[(c[0], c[1], '') for ln in lanes[:len(segs)] for c in ln['clips']], notes=allhits))
lanes.append(dict(name='Woodpecker', sub='%d presses, %d presets (master)' % (sum(len(v) for v in wp.values()), len(wp)), color=(120, 220, 220), drum=True,
                  clips=[(max(0, w['at'] - CUTB), w['at'] - CUTB + w['len'], '') for v in wp.values() for w in v],
                  notes=[(max(0, w['at'] - CUTB), w['len'], 60 + sorted(wp).index(pre) % 6, 100) for pre, v in wp.items() for w in v]))
lanes.append(dict(name='Stops', sub='%d dead stops' % len(stops), color=(180, 120, 255), drum=True, clips=[(a, a + l, '') for a, l, p, v in stops], notes=stops))
print(draw(os.path.join(OUT, 'Skweepy Super Mix v5 - MIDI arrangement.png'), 'Skweepy Super Mix v5  -  MIDI arrangement',
           'Every song\'s parts as MIDI notes where they play in the mix (the same notes as Skweepy Super Mix v5.mid); one lane per song',
           END, lanes, [(max(0, s['start'] - CUTB), '%02d' % (k + 1)) for k, (i, s) in enumerate(segs)], '140 BPM', mmss(END), mmss, row_h=70,
           info=(('TRACKS', '%d MIDI' % ntr), ('NOTES', '%d' % sum(c for _, c, _, _ in back)))))
print(mid, '| tracks', len(back) - 1, '| notes', sum(c for _, c, _, _ in back), '| tempos', tempos)
