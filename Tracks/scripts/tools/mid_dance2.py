# Four Part Dance as an Ableton-ready folder, laid out the way a producer would: a fixed set of tracks by role (Kick, Drums, 808 & Sub,
# Growl, Lead, Chords, Pad, Arp & Pluck, Bells & Perc, FX) and one Woodpecker track per bus it sits on, instead of a track per preset.
# One multitrack MIDI file (tempo change, sections as markers), the kit's samples named by pad, the finished mix, a track sheet that
# says which sound each clip uses, and the arrangement drawn like a DAW.
import sys, os, json, re, shutil
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from make_mid import Song, read_score, PAD, drum_sample, NOTE_NAME, parse_back
from roles import layout, group_of, drum_lanes, COLOR
from piano_roll import draw

S = '/tmp/claude-0/-home-user-Qr2/b075f5d3-1189-50cd-89c9-da236638e3e7/scratchpad'
D = S + '/dance'; OUT = sys.argv[1]; MIX = sys.argv[2]
M = json.load(open(D + '/meta.json'))
SBT = M['sb'] * 4; HB = M['half'] * SBT; BPA, BPB = M['bpm_a'], M['bpm']
CHEEP = re.findall(r'\{ "([A-Z0-9][^"]*)",', open('/home/user/Qr2/SkweepyCheep/Source/FactoryPresets.h').read())
TOOL = {'mag': 'Magpipes', 'bass': 'Bittern', 'kiwi': 'Kiwibird', 'cheep': 'Skweepy Cheep', 'hyb': 'Mockingbird', 'star': 'Magpipes', 'song': 'Songbird'}
SEC = {'intro': 'Intro', 'build': 'Build', 'drop': 'Drop', 'break': 'Slow part 1', 'break2': 'Slow part 2', 'drop2': 'Drop 2', 'outro': 'Outro'}
def pname(info):
    p = info['preset']
    return CHEEP[int(p)] if info['tool'] == 'cheep' and str(p).isdigit() and int(p) < len(CHEEP) else str(p)
def mmss(beat):
    s = beat * 60 / BPA if beat < HB else HB * 60 / BPA + (beat - HB) * 60 / BPB
    return '%d:%02d' % (int(s) // 60, int(s) % 60)
bar = lambda b: int(b // 4) + 1

os.makedirs(OUT, exist_ok=True)
song = Song(BPA); song.tempo(HB, BPB)
for si, st in enumerate(M['styles']): song.marker(si * SBT, '%s (part %d)' % (SEC.get(st, st), M['parts'][si]))

# the synth parts, by role
parts = []
for fn, info in sorted(M['stems'].items()):
    notes = read_score(D + '/scores/' + fn + '.score')[2]
    if not notes: continue
    a = info['scene'] * SBT
    parts.append((group_of(info['role']), '%s: %s' % (TOOL.get(info['tool'], info['tool']), pname(info)), [(a + b, l, p, v) for b, l, p, v in notes]))
tracks = layout(parts)

# the drums: the kick on its own track (for sidechain and Bittern's Kick Room), the rest of the kit on another
hits = []
for key, lst in M['drums'].items():
    pad = PAD[drum_sample(key)]
    for h in lst:
        b, g = (h[0], h[1]) if isinstance(h, (list, tuple)) else (h, 1.0)
        hits.append((b, 0.25, pad, int(round(127 * min(1.0, max(0.05, g))))))
        if key == 'roll': hits.append((b, 0.25, PAD['elec_hi_snare'], int(round(76 * min(1.0, g)))))
drums = drum_lanes(hits)

sheet = ['FOUR PART DANCE v5 - track sheet', '', 'Tempo: %g BPM, changing to %g BPM at bar %d (%s). 4/4.' % (BPA, BPB, HB // 4 + 1, mmss(HB)), '',
         'Sections (also markers in the MIDI file):']
for si, st in enumerate(M['styles']): sheet.append('  bar %3d  %s  %s (part %d)' % (si * SBT // 4 + 1, mmss(si * SBT), SEC.get(st, st), M['parts'][si]))
sheet += ['', 'TRACKS', '', 'Drag "Four Part Dance v5.mid" into the Arrangement: one track each, in this order. A track named with one sound plays only',
          'that sound: load that plug-in and preset on it. A track that changes sound lists its clips below; either put an Instrument Rack on',
          'it with one chain per sound and switch chains at those bars (Chain Selector in each clip\'s envelope), or split the clip there and',
          'move that part to a track of its own.', '']
n = 0
for name, h in drums[:1]:
    song.track(name + ' - Drum Rack', h, channel=9); n += 1; sheet.append('  %2d  %-46s %4d hits, Drum Rack (MIDI channel 10)' % (n, name + ' - Drum Rack', len(h)))
for name, h in drums[1:]:
    song.track(name + ' - Drum Rack', h, channel=9); n += 1; sheet.append('  %2d  %-46s %4d hits, Drum Rack (MIDI channel 10)' % (n, name + ' - Drum Rack', len(h)))
for t in tracks:
    song.track(t['name'], t['notes']); n += 1
    sheet.append('  %2d  %-46s %4d notes%s' % (n, t['name'], len(t['notes']), '' if len(t['sounds']) == 1 else ', %d sounds:' % len(t['sounds'])))
    if len(t['sounds']) > 1:
        for a, z, snd in t['clips']: sheet.append('        bars %3d-%-3d  %s' % (bar(a), bar(z - 0.01), snd))
wp = {}
for w in M['wp']: wp.setdefault(w.get('bus', 'master'), []).append(w)
for bus in sorted(wp, key=lambda b: (b != 'master', b)):
    lst = sorted(wp[bus], key=lambda w: w['at'])
    song.track('Woodpecker (%s)' % bus, [(w['at'], max(0.125, w['len']), 60, 100) for w in lst]); n += 1
    sheet.append('  %2d  %-46s %4d presses (Woodpecker on the %s, HOLD A KEY mode; the preset for each press:)' % (n, 'Woodpecker (%s)' % bus, len(lst), bus))
    for w in lst: sheet.append('        bar %3d  %s' % (bar(w['at']), w['preset']))
mid = song.save(os.path.join(OUT, 'Four Part Dance v5.mid'))

kit = os.path.join(OUT, 'Drum Kit samples'); os.makedirs(kit, exist_ok=True)
used = sorted({h[2] for h in hits}); name_of = {v: k for k, v in PAD.items()}
sheet += ['', 'Drum Rack pads (the samples are in "Drum Kit samples", named by pad; Kick and Drums use the same kit):']
for pad in used:
    s = name_of[pad]; src = S + '/trap/drums/' + s + '.flac'
    if os.path.exists(src): shutil.copyfile(src, os.path.join(kit, '%d %s %s.flac' % (pad, NOTE_NAME(pad), s)))
    sheet.append('  note %d (%s)  %s' % (pad, NOTE_NAME(pad), s))
import soundfile as sf; _x, _sr = sf.read(MIX); sf.write(os.path.join(OUT, 'Four Part Dance v5 (finished mix).flac'), _x, _sr, subtype='PCM_16')
sheet += ['', 'Four Part Dance v5 (finished mix).flac: the mix as heard, for reference (it follows the tempo change: Warp off, or warp it at',
          '%g BPM up to bar %d and %g BPM after).' % (BPA, HB // 4 + 1, BPB)]
open(os.path.join(OUT, 'Track sheet.txt'), 'w').write('\n'.join(sheet) + '\n')
back, tempos = parse_back(mid)
print(mid, '| tracks', len(back) - 1, '| notes', sum(c for _, c, _, _ in back), '| tempos', tempos)
for t in tracks: print('  %-44s %d sounds, %d clips' % (t['name'], len(t['sounds']), len(t['clips'])))

# the picture: one row per track, as in the Arrangement view
short = lambda snd: snd.split(': ', 1)[1] if ': ' in snd else snd
lanes = []
for name, h in drums:
    lanes.append(dict(name=name, sub='Drum Rack: sampled kit, %d pads' % len({x[2] for x in h}), color=COLOR[name], drum=True,
                      clips=[(si * SBT, (si + 1) * SBT, '') for si in range(len(M['styles'])) if any(si * SBT <= x[0] < (si + 1) * SBT for x in h)], notes=h))
for t in tracks:
    tools = sorted({s.split(':')[0] for s in t['sounds']})
    sub = t['sounds'][0] if len(t['sounds']) == 1 else '%d sounds: %s' % (len(t['sounds']), ', '.join(tools))
    lanes.append(dict(name=t['name'] if len(t['sounds']) > 1 else t['name'].split(' - ')[0], sub=sub, color=COLOR[t['group']],
                      clips=[(a, z, short(s)) for a, z, s in t['clips']], notes=t['notes']))
for bus in sorted(wp, key=lambda b: (b != 'master', b)):
    lanes.append(dict(name='Woodpecker (%s)' % bus, sub='%d presses, %d presets' % (len(wp[bus]), len({w['preset'] for w in wp[bus]})), color=(120, 220, 220),
                      drum=True, clips=[(w['at'], w['at'] + max(0.5, w['len']), w['preset']) for w in wp[bus]], notes=[(w['at'], max(0.125, w['len']), 60, 100) for w in wp[bus]]))
print(draw(OUT + '/Four Part Dance v5 - arrangement.png', 'Four Part Dance v5  -  arrangement',
           'One track per role, as a producer lays it out; each clip is named by the sound it plays (the same tracks as Four Part Dance v5.mid)',
           M['end'], lanes, [(si * SBT, SEC.get(st, st)) for si, st in enumerate(M['styles'])], '%g > %g BPM' % (BPA, BPB), mmss(M['end']), mmss,
           row_h=64, info=(('TRACKS', '%d' % (len(back) - 1)), ('NOTES', '%d' % sum(c for _, c, _, _ in back)))))
