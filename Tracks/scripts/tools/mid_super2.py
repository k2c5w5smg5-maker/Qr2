# The Skweepy Super Mix as an Ableton set laid out the way a DJ would: the songs' audio on two "deck" tracks taking turns (A, B, A, B ...),
# Woodpecker on the master fed by one MIDI track, and the stops; plus, to dig into a song, one small MIDI file per song with its parts on
# role tracks (Kick, Drums, 808 & Sub, Growl, Lead, Chords, Pad, Arp & Pluck, Bells & Perc, FX), placed and stretched where they play.
import sys, os, re, shutil
import numpy as np, soundfile as sf
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from make_mid import Song, PAD, drum_sample, NOTE_NAME, parse_back
from roles import layout, group_of, drum_lanes, COLOR, GROUPS
from piano_roll import draw
import superdata as sd

OUT = sys.argv[1]; MIXWAV = sys.argv[2]
P, BPM, CUTB, S = sd.P, sd.BPM, sd.CUTB, sd.S
mmss = lambda b: '%d:%02d' % (int(b * 60 / BPM) // 60, int(b * 60 / BPM) % 60)
bar = lambda b: int(b // 4) + 1
clean = lambda t: re.sub(r'[\\/:*?"<>|]', '', t)
os.makedirs(OUT, exist_ok=True)
audir = os.path.join(OUT, 'Audio clips'); os.makedirs(audir, exist_ok=True)
smdir = os.path.join(OUT, 'Song MIDI (optional)'); os.makedirs(smdir, exist_ok=True)
kitdir = os.path.join(OUT, 'Drum Kit samples'); os.makedirs(kitdir, exist_ok=True)

main = Song(BPM)
deck = {'A': [], 'B': []}; waves = {'A': [], 'B': []}
role_lanes = {g: dict(notes=[], clips=[]) for g in GROUPS}
pads_used = set(); song_files = []
segs = [(i, s) for i, s in enumerate(P['segs']) if s['start'] + s['bars'] * 4 > CUTB + 1]
for k, (i, s) in enumerate(segs):
    proj, name = s['path'].split('/', 1); proj = sd.PROJ_OF.get(name, proj); title = P['title'].get(str(i), name)
    eff = BPM / s['ratio']; a_mix = s['start'] - CUTB; z_mix = a_mix + s['bars'] * 4; vis_a = max(0.0, a_mix)
    main.marker(vis_a, '%02d %s' % (k + 1, title))
    dk = 'AB'[k % 2]
    # the song's audio as it plays in the mix (before Woodpecker and the master), trimmed to the bars heard
    y, sr = sf.read(S + 'supermix/seg3/r%02d.wav' % i, always_2d=True)
    y = y[:int(round(s['bars'] * 4 * 60 / BPM * sr))]
    if a_mix < 0: y = y[int(round(-a_mix * 60 / BPM * sr)):]
    fn = 'Deck %s - %02d %s (bar %d).flac' % (dk, k + 1, clean(title), bar(vis_a))
    sf.write(os.path.join(audir, fn), y, sr, subtype='PCM_16')
    hop = max(1, len(y) // 1200); m = np.abs(y).max(axis=1); pk = np.array([m[j:j + hop].max() for j in range(0, len(m), hop)]); pk = pk / max(1e-9, pk.max())
    deck[dk].append((vis_a, z_mix, '%02d %s' % (k + 1, title), fn, s)); waves[dk].append((vis_a, z_mix, pk))
    if proj == 'mock': song_files.append((k + 1, title, None, [])); continue

    # the song's own MIDI, moved and stretched the way its audio was, on role tracks
    def to_mix(src_sec): return [a_mix + (v - s['t0']) * eff / 60.0 for v in sd.variant_times(name, src_sec)]
    parts_raw, M = sd.parts_of(proj); parts = []
    for fnm, role, tool, pre, sbpm, off, notes in parts_raw:
        tn = []
        for b, l, p, v in notes:
            for mb in to_mix((b + off) * 60.0 / sbpm):
                ml = l * 60.0 / sbpm * eff / 60.0
                if max(a_mix, 0) <= mb < z_mix: tn.append((mb, min(ml, z_mix - mb), p, v))
        if tn: parts.append((group_of(role), '%s: %s' % (tool, pre), tn))
    hits = []
    for key, lst in (M.get('drums') or {}).items():
        if not isinstance(lst, list): continue
        smp = sd.OWN_KIT.get(proj, {}).get(key) or drum_sample(key); pad = PAD[smp]
        for h in lst:
            try: b, g = (float(h[0]), float(h[1])) if isinstance(h, (list, tuple)) else (float(h), 1.0)
            except (TypeError, ValueError): continue
            for mb in to_mix(b * 60.0 / M['bpm']):
                if max(a_mix, 0) <= mb < z_mix: hits.append((mb, 0.25, pad, int(round(127 * min(1.0, max(0.05, g)))))); pads_used.add((pad, smp))
    tracks = layout(parts); dr = drum_lanes(hits)
    sm = Song(BPM); sm.marker(vis_a, '%02d %s' % (k + 1, title))
    for nm, h in dr: sm.track(nm + ' - Drum Rack', h, channel=9)
    for t in tracks: sm.track(t['name'], t['notes'])
    mf = os.path.join(smdir, '%02d %s.mid' % (k + 1, clean(title))); sm.save(mf)
    song_files.append((k + 1, title, mf, [(nm + ' - Drum Rack', None) for nm, h in dr] + [(t['name'], t) for t in tracks]))
    for nm, h in dr: role_lanes[nm]['notes'] += h; role_lanes[nm]['clips'].append((vis_a, z_mix, '%02d' % (k + 1)))
    for t in tracks:
        role_lanes[t['group']]['notes'] += t['notes']
        if not role_lanes[t['group']]['clips'] or role_lanes[t['group']]['clips'][-1][2] != '%02d' % (k + 1):
            role_lanes[t['group']]['clips'].append((vis_a, z_mix, '%02d' % (k + 1)))

# Woodpecker on the master, and the stops
wps = sorted((w for w in P['wp'] if w['at'] + w['len'] > CUTB), key=lambda w: w['at'])
main.track('Woodpecker (master)', [(max(0.0, w['at'] - CUTB), max(0.125, w['len']), 60, int(127 * w.get('mix', 1.0))) for w in wps])
stops = [(a - CUTB, b - a, 60, 127) for a, b in P['stops'] if a > CUTB]
main.track('Stops', stops)
mid = main.save(os.path.join(OUT, 'Skweepy Super Mix v5.mid'))
for pad, smp in sorted(pads_used):
    src = next((S + d + '/drums/' + smp + '.flac' for d in ('trap', 'jazz') if os.path.exists(S + d + '/drums/' + smp + '.flac')), '')
    if src: shutil.copyfile(src, os.path.join(kitdir, '%d %s %s.flac' % (pad, NOTE_NAME(pad), smp)))
    else: print('NO SAMPLE FILE for', smp)
mixout = os.path.join(OUT, 'Skweepy Super Mix v5 (finished mix).flac')
x, sr = sf.read(MIXWAV); sf.write(mixout, x, sr, subtype='PCM_16')

# the track sheet
END = P['segs'][-1]['start'] + P['segs'][-1]['bars'] * 4 - CUTB
L = ['SKWEEPY SUPER MIX (5-20 extended v5) - how to set it up in Ableton Live', '',
     '140 BPM, 4/4, length %s. Set the project to 140 BPM. Bar 1 = 0:00 of the mix.' % mmss(END), '',
     'THE SET (4 tracks, the way a DJ lays out a mix)', '',
     '  1  Deck A  (audio)  the odd-numbered songs', '  2  Deck B  (audio)  the even-numbered songs',
     '  3  Woodpecker (master)  (MIDI)  Woodpecker on the master in HOLD A KEY mode; its MIDI To points at the master', '  4  Stops  (MIDI or automation)  the dead stops: the master volume drops to silence for each note', '',
     '1. Drag "Skweepy Super Mix v5.mid" into the Arrangement: it makes the Woodpecker and Stops tracks and the song markers.',
     '2. Make two audio tracks, Deck A and Deck B, and drop each file from "Audio clips" at the bar in its name (the list below).',
     '   They are already at 140 BPM: turn Warp off on each clip (or leave it on at 140 BPM). Each song starts exactly where the one',
     '   before ends, so the clips sit end to end, switching deck every song.', '', 'AUDIO CLIPS', '']
for a, dk, lab, fn, z in sorted((a, dk, lab, fn, z) for dk in 'AB' for a, z, lab, fn, s in deck[dk]):
    L.append('  Deck %s  bar %3d  %s  %-62s %d bars' % (dk, bar(a), mmss(a), fn, round((z - a) / 4)))
L += ['', 'WOODPECKER PRESSES (load the preset named before each press; the note velocity is the mix):', '']
for w in wps: L.append('  bar %3d  %s  %-26s %s' % (bar(max(0.0, w['at'] - CUTB)), mmss(max(0.0, w['at'] - CUTB)), w['preset'], '%d %% mix' % round(100 * w.get('mix', 1.0))))
L += ['', 'SONG MIDI (optional): to dig into a song, drag its file from "Song MIDI (optional)" into the Arrangement. Its parts land where', 'they play in the mix, on role tracks; mute the deck while you play them. Drum tracks play a Drum Rack (the samples are in "Drum Kit samples",', 'named by pad).', '']
for num, title, mf, tl in song_files:
    if mf is None: L.append('  %02d %s: audio only (its project files were not kept)' % (num, title)); continue
    L.append('  %02d %s  (%d tracks)' % (num, title, len(tl)))
    for nm, t in tl:
        if t is None or len(t['sounds']) == 1: L.append('       %s' % nm)
        else: L.append('       %s: %s' % (nm, ', '.join('bar %d %s' % (bar(a), snd) for a, z, snd in t['clips'])))
L += ['', 'Drum Rack pads:'] + ['  note %d (%s)  %s' % (p, NOTE_NAME(p), smp) for p, smp in sorted(pads_used)]
open(os.path.join(OUT, 'Track sheet.txt'), 'w').write('\n'.join(L) + '\n')
back, tempos = parse_back(mid)
print(mid, '| tracks', len(back) - 1, '| songs', len(segs), '| song MIDI files', sum(1 for f in song_files if f[2]))
for num, title, mf, tl in song_files: print('  %02d %-50s %s' % (num, title, '%d tracks' % len(tl) if mf else 'audio only'))

# the picture: the set as it sits in the Arrangement, with the song MIDI underneath by role
lanes = [dict(name='Deck %s' % dk, sub='audio: songs %s' % ', '.join(lab[:2] for a, z, lab, fn, s in deck[dk]), color=(90, 200, 250) if dk == 'A' else (110, 210, 150),
              clips=[(a, z, lab) for a, z, lab, fn, s in deck[dk]], notes=[], waves=waves[dk]) for dk in 'AB']
lanes.append(dict(name='Woodpecker (master)', sub='%d presses, %d presets' % (len(wps), len({w['preset'] for w in wps})), color=(120, 220, 220), drum=True,
                  clips=[(max(0.0, w['at'] - CUTB), max(0.0, w['at'] - CUTB) + max(0.5, w['len']), w['preset']) for w in wps], notes=[(max(0.0, w['at'] - CUTB), max(0.125, w['len']), 60, 100) for w in wps]))
lanes.append(dict(name='Stops', sub='%d dead stops' % len(stops), color=(190, 140, 250), drum=True, clips=[], notes=stops))
for g in GROUPS:
    rl = role_lanes[g]
    if rl['notes']: lanes.append(dict(name='Song MIDI: ' + g, sub='optional, from the song MIDI files', color=tuple(int(c * .8) for c in COLOR[g]),
                                      drum=g in ('Kick', 'Drums'), clips=rl['clips'], notes=rl['notes']))
print(draw(OUT + '/Skweepy Super Mix v5 - arrangement.png', 'Skweepy Super Mix v5  -  arrangement',
           'The set as a DJ lays it out: the songs on two decks, Woodpecker and the stops on the master; underneath, each song\'s own MIDI by role (optional)',
           END, lanes, sorted((a, lab[:2]) for dk in 'AB' for a, z, lab, fn, s in deck[dk]),
           '140 BPM', mmss(END), mmss, row_h=64, info=(('SET', '4 tracks'), ('SONGS', '%d' % len(segs)))))
