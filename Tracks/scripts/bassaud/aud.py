# Bass lineup: eight basses from the user's own synths (Bittern, Kiwibird), each playing the same 4-bar jazz line over Gm9 | C13 | Fmaj9 | Bbmaj9
# at 140 BPM with a soft pad and the sampled drums. Bars 1-2 deep (49-87 Hz), bars 3-4 an octave higher (98-175 Hz).
import json, subprocess, os, numpy as np
exec(open('../wob/fx.py').read())
B = '/tmp/claude-0/-home-user-Qr2/b075f5d3-1189-50cd-89c9-da236638e3e7/scratchpad/build/'
TOOL = {'bass': B + 'skweepy_bass_check_artefacts/Release/skweepy_bass_check', 'kiwi': B + 'skweepy_wt_check_artefacts/Release/skweepy_wt_check'}
OC = json.load(open('../halo/octaves.json'))
BPM = 140; SPB = 60.0 / BPM; I = lambda b: int(round(b * SPB * SR))
LINE = [(0, 1.5, 31), (1.5, .5, 38), (2, 1, 41), (3, .5, 40), (3.5, .5, 35),
        (4, 1.5, 36), (5.5, .5, 31), (6, 1, 34), (7, .5, 33), (7.5, .5, 40),
        (8, 1.5, 53), (9.5, .5, 48), (10, 1, 52), (11, .5, 48), (11.5, .5, 45),
        (12, 2, 46), (14, .5, 53), (14.5, .5, 50), (15, .5, 48), (15.5, .5, 45)]
CAND = [('Deep sine', [('bass', 'Deep Ground')]), ('Warm analog saw', [('bass', 'Warm Saw')]), ('Round square', [('bass', 'Motown Round')]),
        ('Rubber bass', [('kiwi', 'Rubber Bass')]), ('Sine turning into growl', [('bass', 'Deep Ground'), ('bass', 'Bear Growl')]),
        ('Reese', [('bass', 'Classic Reese')]), ('Deep 808', [('bass', 'Fat 808')]), ('Wobble growl over sine', [('kiwi', 'Liquid Growl'), ('bass', 'Deep Ground')])]
def render(tool, pre, notes, length, tag):
    oc = OC['%s_%s' % (tool, pre.replace(' ', '_'))]
    lines = ['bpm %d' % BPM, 'preset %s' % pre] + ['note %.4f %.4f %d %d' % (a, l * .96, n - 12 * oc, v) for a, l, n, v in notes] + ['length %d' % length]
    open(tag + '.score', 'w').write('\n'.join(lines) + '\n')
    r = subprocess.run([TOOL[tool], '--render', tag + '.score', tag + '.wav'], capture_output=True, text=True, stdin=subprocess.DEVNULL)
    if r.returncode: raise SystemExit(r.stdout + r.stderr)
    x, sr = read(tag + '.wav'); return x[:I(length)] if len(x) >= I(length) else np.pad(x, ((0, I(length) - len(x)), (0, 0)))
# pad: the chords, voiced close, Kiwibird Heaven Pad
CH = [[55, 58, 62, 65, 69], [52, 57, 58, 62, 64], [57, 60, 64, 67], [57, 60, 62, 65]]          # Gm9 (G Bb D F A), C13 (E A Bb D), Fmaj9 (A C E G), Bbmaj9 (A C D F)
pad = render('kiwi', 'Heaven Pad', [(b * 4, 3.9, n, 70) for b in range(4) for n in CH[b]], 18, 'pad')
def smp(name):
    x, r = read('../trap/drums/%s.flac' % name)
    if x.shape[1] == 1: x = np.repeat(x, 2, axis=1)
    return signal.resample_poly(x, SR, r, axis=0) if r != SR else x
L = I(16) + int(1.0 * SR)
def place(x, beats, g=1.0):
    out = np.zeros((L, 2))
    for b in beats:
        i = I(b); k = min(len(x), L - i)
        if k > 0: out[i:i + k] += x[:k] * g
    return out
kick = place(hp(smp('bd_tek'), 50), [0, 2.5, 4, 6.75, 8, 10.5, 12, 14.75])
snare = place(smp('drum_snare_hard'), [2, 6, 10, 14]) + 0.6 * place(smp('perc_snap'), [2, 6, 10, 14])
hats = place(hp(smp('drum_cymbal_closed'), 6000)[:int(.12 * SR)], [k * .5 for k in range(32)])
def lufs(x): return meter.integrated_loudness(x) if np.abs(x).max() > 1e-6 else -99
def at(x, t): return x * db(t - lufs(x))
drums = at(kick, -19) + at(snare, -22) + at(pan(hats, .2), -31)
pad = np.pad(pad, ((0, max(0, L - len(pad))), (0, 0)))[:L]; pad = at(pad, -25)
fade = np.clip(np.linspace(-.25, 1.1, I(16)), 0, 1) ** 1.3          # the growl comes in over the four bars
segs = []; stamps = []; t = 0.0
for ci, (name, layers) in enumerate(CAND):
    parts = []
    for li, (tool, pre) in enumerate(layers):
        x = render(tool, pre, [(a, l, n, 100) for a, l, n in LINE], 18, 'c%d_%d' % (ci, li))
        x = np.pad(x, ((0, max(0, L - len(x))), (0, 0)))[:L]; parts.append(x)
    if name == 'Sine turning into growl':
        g = parts[1].copy(); g[:I(16)] *= fade[:, None]; g[I(16):] *= fade[-1]; bass = at(parts[0], -17) + at(parts[1], -17) / at(parts[1], -17).std() * 0 + at(g, -17) * 1.0
        bass = at(parts[0], -17.5) + db(-17.5 - lufs(parts[1])) * g
    elif len(parts) == 2: bass = at(parts[0], -17) + at(parts[1], -21)
    else: bass = at(parts[0], -17)
    x = bass + drums + pad
    x[-int(.4 * SR):] *= np.linspace(1, 0, int(.4 * SR))[:, None]
    stamps.append((t, name)); segs.append(x); t += len(x) / SR
y = np.concatenate(segs); y = y / np.abs(y).max() * 0.89
write('Bass lineup.wav', y, SR)
subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-i', 'Bass lineup.wav', '-b:a', '256k', 'Bass lineup.mp3'], check=True)
for k, (a, n) in enumerate(stamps): print('%d  %d:%02d  %s' % (k + 1, int(a) // 60, int(a) % 60, n))
print('length %.1f s, loudness %.1f LUFS' % (len(y) / SR, lufs(y)))
