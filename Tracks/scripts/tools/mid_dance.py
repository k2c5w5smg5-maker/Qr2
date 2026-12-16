# Four Part Dance as an Ableton-ready folder: one multitrack MIDI file (every part named by plug-in and preset, the drums for a Drum
# Rack, Woodpecker's moves as trigger notes, the tempo change, the sections as markers), the drum kit's samples named by pad, the
# finished mix, and a track sheet.
import sys, os, json, re, shutil, numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from make_mid import Song, read_score, PAD, drum_sample, NOTE_NAME, parse_back

S = '/tmp/claude-0/-home-user-Qr2/b075f5d3-1189-50cd-89c9-da236638e3e7/scratchpad'
D = S + '/dance'; OUT = sys.argv[1]; MIX = sys.argv[2]
M = json.load(open(D + '/meta.json'))
SBT = M['sb'] * 4; HB = M['half'] * SBT; BPA, BPB = M['bpm_a'], M['bpm']
CHEEP = re.findall(r'\{ "([A-Z0-9][^"]*)",', open('/home/user/Qr2/SkweepyCheep/Source/FactoryPresets.h').read())
TOOL = {'mag': 'Magpipes', 'bass': 'Bittern', 'kiwi': 'Kiwibird', 'cheep': 'Skweepy Cheep', 'hyb': 'Mockingbird', 'star': 'Magpipes', 'song': 'Songbird'}
ROLE = {'bass': 'Bass 808', 'subd': 'Sub drop', 'growl': 'Growl', 'grit': 'Gritty bass', 'ugrowl': 'Unison growl', 'lead': 'Lead', 'vox': 'Vocal lead',
        'double': 'Double', 'stab': 'Stabs', 'arp': 'Arp', 'bell': 'Bells', 'twinkle': 'Twinkle', 'pad': 'Pad', 'keys': 'Keys', 'organ': 'Organ',
        'pan': 'Steel pan', 'wood': 'Woodblock', 'ubell': 'Unison bells', 'fx': 'FX'}
ORDER = list(ROLE)
SEC = {'intro': 'Intro', 'build': 'Build', 'drop': 'Drop', 'break': 'Slow part 1', 'break2': 'Slow part 2', 'drop2': 'Drop 2', 'outro': 'Outro'}
def pname(info):
    p = info['preset']
    return CHEEP[int(p)] if info['tool'] == 'cheep' and str(p).isdigit() and int(p) < len(CHEEP) else str(p)
def mmss(beat):
    s = beat * 60 / BPA if beat < HB else HB * 60 / BPA + (beat - HB) * 60 / BPB
    return '%d:%02d' % (int(s) // 60, int(s) % 60)

os.makedirs(OUT, exist_ok=True)
song = Song(BPA); song.tempo(HB, BPB)
for si, st in enumerate(M['styles']): song.marker(si * SBT, '%s (part %d)' % (SEC.get(st, st), M['parts'][si]))
sheet = ['FOUR PART DANCE v5 - track sheet', '', 'Tempo: %g BPM, changing to %g BPM at bar %d (%s). 4/4.' % (BPA, BPB, HB // 4 + 1, mmss(HB)), '',
         'Sections (also markers in the MIDI file):']
for si, st in enumerate(M['styles']): sheet.append('  bar %3d  %s  %s (part %d)' % (si * SBT // 4 + 1, mmss(si * SBT), SEC.get(st, st), M['parts'][si]))
sheet += ['', 'MIDI tracks: load the plug-in on each track and pick the preset named in the track.', '']

sounds = {}
for fn, info in M['stems'].items():
    bpm, pre, notes = read_score(D + '/scores/' + fn + '.score')
    if not notes: continue
    a = info['scene'] * SBT
    sounds.setdefault((info['role'], info['tool'], pname(info)), []).extend((a + b, l, p, v) for b, l, p, v in notes)
keys = sorted(sounds, key=lambda k: (ORDER.index(k[0]) if k[0] in ORDER else 99, k[1], k[2]))
for i, k in enumerate(keys):
    role, tool, pre = k; n = sorted(sounds[k]); name = '%s - %s: %s' % (ROLE.get(role, role.title()), TOOL.get(tool, tool), pre)
    song.track(name, n)
    sheet.append('  %2d  %-52s %4d notes, bars %d-%d' % (i + 1, name, len(n), n[0][0] // 4 + 1, (n[-1][0] + n[-1][1]) // 4 + 1))

hits = []
for key, lst in M['drums'].items():
    pad = PAD.get(drum_sample(key), 60)
    for h in lst:
        b, g = (h[0], h[1]) if isinstance(h, (list, tuple)) else (h, 1.0)
        hits.append((b, 0.25, pad, int(round(127 * min(1.0, max(0.05, g))))))
        if key == 'roll': hits.append((b, 0.25, PAD['elec_hi_snare'], int(round(76 * min(1.0, g)))))
song.track('Drums - Drum Rack: sampled kit', sorted(hits), channel=9)
kit = os.path.join(OUT, 'Drum Kit samples'); os.makedirs(kit, exist_ok=True)
used = sorted({(PAD.get(drum_sample(k), 60), drum_sample(k)) for k in M['drums']} | {(PAD['elec_hi_snare'], 'elec_hi_snare')})
sheet += ['  %2d  %-52s %4d hits (MIDI channel 10)' % (len(keys) + 1, 'Drums - Drum Rack: sampled kit', len(hits)), '',
          'Drum Rack pads (the samples are in "Drum Kit samples", named by pad):']
for pad, s in used:
    src = S + '/trap/drums/' + s + '.flac'
    if os.path.exists(src): shutil.copyfile(src, os.path.join(kit, '%d %s %s.flac' % (pad, NOTE_NAME(pad), s)))
    sheet.append('  note %d (%s)  %s' % (pad, NOTE_NAME(pad), s))

wp = {}
for w in M['wp']: wp.setdefault((w['preset'], w.get('bus', 'master')), []).append(w)
sheet += ['', 'Woodpecker tracks: Woodpecker (trigger mode, the preset named) on the bus named, fed by this track\'s notes (C3 = press):']
for (pre, bus), lst in sorted(wp.items()):
    song.track('Woodpecker: %s (on %s)' % (pre, bus), [(w['at'], max(0.125, w['len']), 60, 100) for w in lst])
    sheet.append('  %-34s on %-7s %3d presses' % (pre, bus, len(lst)))
mid = song.save(os.path.join(OUT, 'Four Part Dance v5.mid'))
shutil.copyfile(MIX, os.path.join(OUT, 'Four Part Dance v5 (finished mix).wav'))
sheet += ['', 'Four Part Dance v5 (finished mix).wav: the mix as heard, for reference (it follows the tempo change, so set it to Warp off or',
          'warp it at %g BPM up to bar %d and %g BPM after).' % (BPA, HB // 4 + 1, BPB)]
open(os.path.join(OUT, 'Track sheet.txt'), 'w').write('\n'.join(sheet) + '\n')
back, tempos = parse_back(mid)
print(mid, '| tracks', len(back), '| notes', sum(c for _, c, _, _ in back), '| tempos', tempos)
for name, cnt, a, z in back[:4] + back[-3:]: print('  %-55s %5d  %s-%s' % (name, cnt, a, z))

# ---- the arrangement as MIDI, as a picture: one lane per role (each sound's clips and notes in it), the drums, Woodpecker ----
from piano_roll import draw
RC = {'bass': (180, 120, 255), 'subd': (150, 100, 230), 'growl': (210, 110, 200), 'grit': (210, 110, 200), 'ugrowl': (210, 110, 200),
      'lead': (90, 200, 250), 'vox': (90, 200, 250), 'double': (110, 180, 240), 'stab': (250, 205, 90), 'keys': (120, 220, 170), 'organ': (120, 220, 170),
      'pad': (110, 160, 230), 'arp': (240, 150, 200), 'bell': (250, 230, 140), 'twinkle': (250, 230, 140), 'ubell': (250, 230, 140), 'pan': (240, 170, 70),
      'wood': (240, 170, 70), 'fx': (160, 165, 180)}
lanes = []
for role in ORDER:
    ks = [k for k in keys if k[0] == role]
    if not ks: continue
    clips = []
    for fn, info in M['stems'].items():
        if (info['role'], info['tool'], pname(info)) in ks:
            n = read_score(D + '/scores/' + fn + '.score')[2]
            if n: a = info['scene'] * SBT; clips.append((a + min(b for b, l, p, v in n), a + max(b + l for b, l, p, v in n), pname(info)))
    lanes.append(dict(name=ROLE[role], sub=', '.join(sorted({'%s %s' % (TOOL.get(t, t), p) for r, t, p in ks}))[:58], color=RC[role], clips=clips,
                      notes=[x for k in ks for x in sounds[k]]))
lanes.append(dict(name='Drums', sub='Drum Rack: sampled kit, %d pads' % len(used), color=(236, 112, 99), drum=True,
                  clips=[(si * SBT, (si + 1) * SBT, '') for si in range(len(M['styles'])) if any(si * SBT <= h[0] < (si + 1) * SBT for h in hits)], notes=hits))
lanes.append(dict(name='Woodpecker', sub='%d presses, %d presets' % (len(M['wp']), len({w['preset'] for w in M['wp']})), color=(120, 220, 220), drum=True,
                  clips=[(w['at'], w['at'] + w['len'], '') for w in M['wp']], notes=[(w['at'], w['len'], {'master': 60, 'bass': 61, 'lead': 62, 'music': 63}.get(w.get('bus'), 64), 100) for w in M['wp']]))
END = M['end']
print(draw(OUT + '/Four Part Dance v5 - MIDI arrangement.png', 'Four Part Dance v5  -  MIDI arrangement',
           'Every part as MIDI notes, from the project files (the same notes as Four Part Dance v5.mid); lanes group the sounds by role',
           END, lanes, [(si * SBT, '%s' % SEC.get(st, st)) for si, st in enumerate(M['styles'])], '%g > %g BPM' % (BPA, BPB), mmss(END), mmss,
           info=(('TRACKS', '%d MIDI' % len(back[1:])), ('NOTES', '%d' % sum(c for _, c, _, _ in back)))))
