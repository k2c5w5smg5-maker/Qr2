# Plays every candidate sound once (a held note and a short one) and measures how it speaks, so each can be cast in the right role.
import subprocess, json, os, sys, numpy as np, soundfile as sf
from concurrent.futures import ThreadPoolExecutor
B = '/tmp/claude-0/-home-user-Qr2/b075f5d3-1189-50cd-89c9-da236638e3e7/scratchpad/build/'
BIN = dict(kiwi=B + 'skweepy_wt_check_artefacts/Release/skweepy_wt_check', bass=B + 'skweepy_bass_check_artefacts/Release/skweepy_bass_check',
           hyb=B + 'skweepy_hyb_check_artefacts/Release/skweepy_hyb_check', cheep=B + 'skweepy_plugin_check_artefacts/Release/skweepy_plugin_check')
KIWI = '''Velvet Sub, Halo Wobble, Liquid Growl, Purr Bass, Neuro Silk, Glide 808, Formant Yawn, Stair Stepper, Sync Snarl, Deep Pulse, Reese Wobble, Sub Pressure, Sine Grit Flip, Square Shadow, Rubber Bass, Modern Bass,
Starlight Lead, Silk Whistle, Siren Angel, Neon Sync, Crystal Saw, Talk Lead, Fold Flute, Odd Lead, Laser Harp, Square Glide, Hollow Whistle, Ribbon Sync, Vocal Lead, Pulse Lead,
Heaven Pad, Aurora, Angel Breath, Velvet Strings, Glass Cathedral, Night Drone, Vox Cloud, Organ Halo, Tilt Swell, Comb Mist, Silver Lining, Warm Blanket, Pulse Tide, Breathing Pad, Digital Dawn, Starfield, Fog Choir, Tidal Pad, Moss Strings, Glass Pad, Choir Pad, Evolving, Warm Strings, Phased Pad, Silk Chords, Sky Chords,
Moon Bell, Star Pluck, Silk Keys, Kalimba Sky, Harp Glint, Music Box, Digi Mallet, Vibra Glass, Pizz Pop, Comb Pluck, Gamelan, Sitar, Melodica, Rain Bell, Hex Pluck, Water Drop, Bit Scatter, FM Bell, Glass Marimba, Digital Keys, Pluck Sweep, Glass Pluck, Chorus Keys, Kiwi Arp, Big Room Pluck,
Choir Stab, Ooh Chop, Rave Angel, Reverse Swell, Sparkle Arp, Sky Riser, Downlifter, Glitch Bits, Wub Stab, Shimmer Hit, Vapor Riser, Inhale Swell, Exhale Drop, Prism Hit, Vocal Chop, Drop Impact, Rave Stab, Hey Stab'''
CHEEP = [107, 82, 108, 111, 112, 115, 116, 117, 119, 121, 123, 124, 125, 127, 45, 40, 5, 51, 169, 170, 173, 174, 175, 68, 167, 201, 84, 181, 188, 135, 103, 99, 138, 185, 140, 113, 110, 47, 26, 58, 78, 86, 126, 128, 200, 202, 63, 65, 171, 67, 131]
HYB = ['Plucked Voice', 'Singing Organ', 'Flute String', 'Click Bow', 'Half and Half', 'Third Cycle', 'Slow Motion', 'Wide Vibrato', 'Steady Hybrid', 'Octave Flicker', 'Splice Sweep']
BASS = '''Clean Sub, Velvet Low, Trap Glide, Glide Sine, Long Tail 808, Boom Sub, Fat 808, Bouncy 808, Knock 808, 808 Slide, Sine Thump, Low Hum, Sub Swell, Deep Ground, Midnight Bass, Warm Saw, Soft Harmonic, Choir Under, Motown Round, Upright Sub,
Yoi Yoi, Wah Wah, Ooh Aah, Talk Box, Choir Talk, Yawn, Formant Rise, Formant Fall, Vowel Steps, Howl, Mouth Harp, Say Yeah, Throat Sing,
Bear Growl, Hungry Growl, Howler, Vowel Roll, Yoi Talker, Chewer, Throat, Monster, Snarl Roll, Feral,
Half Wob, Quarter Wob, Eighth Wob, Triplet Wob, Slow Yawn, Choir Wob, Glass Wob, Harmonic Wob, Dotted Wob, Bounce Wob, Resonant Wob, Tilt Wob, Reese Wob,
Riddim One, Riddim Two, Hollow Riddim, Choir Riddim, Glass Riddim, Halftime Riddim, Dub Riddim, Harmonic Riddim,
Classic Reese, Wide Reese, Choir Reese, Glass Reese, Moving Reese, Reese Swell, Neuro Spine, Synapse, Liquid Metal, Plasma, Neon Grid, Cortex,
Glass Pick, Bell Bass, Harp Low, Tine Pluck, Choir Pluck, Glass Pluck, Thumb Bass, Key Bass, Funk Pluck, Glass Stab, Choir Stab, Organ Stab, Donk Hit,
Laser Drop, Space Zap, Uplifter, Riser Bass, Drop Hit, Power Down, Tape Stop Bass, Bomb Fall, Warp, Glass Gate, Trance Gate, Pump Bass'''
jobs = [('kiwi', n.strip()) for n in KIWI.replace('\n', ' ').split(',') if n.strip()] + [('cheep', i) for i in CHEEP] + [('hyb', n) for n in HYB] + [('bass', n.strip()) for n in BASS.replace('\n', ' ').split(',') if n.strip()]
SR = 44100; BEAT = 60.0 / 140
def run(job):
    tool, pre = job; tag = '%s_%s' % (tool, str(pre).replace(' ', '_')); n1 = 41 if tool == 'bass' else 60
    hdr = ['bpm 140', ('factory %d' % pre) if tool == 'cheep' else ('preset %s' % pre)] + (['param poly 1'] if tool == 'cheep' else [])
    open('aud/%s.score' % tag, 'w').write('\n'.join(hdr + ['note 0 4 %d 100' % n1, 'note 8 0.5 %d 100' % (n1 + 7), 'length 14']) + '\n')
    r = subprocess.run([BIN[tool], '--render', 'aud/%s.score' % tag, 'aud/%s.wav' % tag], capture_output=True, stdin=subprocess.DEVNULL)
    if r.returncode != 0 or not os.path.exists('aud/%s.wav' % tag): return dict(tool=tool, pre=pre, err=(r.stdout + r.stderr).decode()[-200:])
    x, sr = sf.read('aud/%s.wav' % tag, always_2d=True); m = x.mean(axis=1); s = (x[:, 0] - x[:, 1]) / 2
    hop = 441; nfr = len(m) // hop; env = np.sqrt((m[:nfr * hop].reshape(nfr, hop) ** 2).mean(axis=1) + 1e-14)
    a, b = 0, int(4 * BEAT * sr / hop); hold = env[a:b]; pk = hold.max()
    att = float(np.argmax(hold >= 0.7 * pk) * hop / sr)
    late = float(20 * np.log10(hold[int(1.3 * sr / hop):].mean() / pk + 1e-9))               # level late in the held note, relative to its peak
    rel = env[b:int(8 * BEAT * sr / hop)]; below = np.where(rel < pk * 10 ** (-30 / 20))[0]; relt = float(below[0] * hop / sr) if len(below) else 9.9
    seg = m[int(0.25 * sr):int(1.6 * sr)]; X = np.abs(np.fft.rfft(seg * np.hanning(len(seg)))) ** 2; f = np.fft.rfftfreq(len(seg), 1 / sr)
    cen = float((X * f).sum() / X.sum()); f0 = 440 * 2 ** ((n1 - 69) / 12.0)
    # where the fundamental really is: the strongest of f0 / 4 .. f0 * 4 in octaves
    octs = {}
    for o in (-2, -1, 0, 1, 2):
        fo = f0 * 2 ** o; k = (f > fo * 0.97) & (f < fo * 1.03); octs[o] = X[k].sum()
    low = min(o for o in octs if octs[o] > 0.03 * max(octs.values()))
    wid = float(10 * np.log10(((s[int(0.25 * sr):int(1.6 * sr)] ** 2).mean() + 1e-15) / ((seg ** 2).mean() + 1e-15)))
    short = env[int(8 * BEAT * sr / hop):]; spk = short.max(); sb = np.where(short < spk * 10 ** (-20 / 20))[0]; sb = sb[sb > np.argmax(short)]
    return dict(tool=tool, pre=pre, peak=float(np.abs(x).max()), rms=float(20 * np.log10(np.sqrt((seg ** 2).mean()) + 1e-9)), att=att, late=late, rel=relt, cen=cen, low=low, wid=wid, shortlen=float(sb[0] * hop / sr) if len(sb) else 9.9, lowshare=float(X[f < 200].sum() / X.sum()))
with ThreadPoolExecutor(8) as ex: res = list(ex.map(run, jobs))
json.dump(res, open('audition.json', 'w'))
print('%-5s %-18s %5s %6s %5s %6s %5s %6s %4s %6s %5s' % ('tool', 'sound', 'peak', 'rms', 'att', 'late', 'rel', 'cen', 'oct', 'width', 'short'))
for r in res:
    if 'err' in r: print('ERR', r['tool'], r['pre'], r['err'].replace('\n', ' ')[-120:]); continue
    print('%-5s %-18s %5.2f %6.1f %5.2f %6.1f %5.2f %6.0f %4d %6.1f %5.2f' % (r['tool'], str(r['pre'])[:18], r['peak'], r['rms'], r['att'], r['late'], r['rel'], r['cen'], r['low'], r['wid'], r['shortlen']))
