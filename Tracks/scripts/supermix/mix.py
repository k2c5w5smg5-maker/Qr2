# The super mix: a section of every song made so far, in the order they were made, each cut on the beat, with a Woodpecker roll
# on the last two beats of each one into the next.
import subprocess, json, numpy as np, os
exec(open('../wob/fx.py').read())
ROOT = '/tmp/claude-0/-home-user-Qr2/b075f5d3-1189-50cd-89c9-da236638e3e7/scratchpad/'
STUT = ROOT + 'build/skweepy_stut_check_artefacts/Release/skweepy_stut_check'
TRACKS = [l.strip() for l in open('list.txt') if l.strip()]
SEG = 24.0
def load(p):
    f = ROOT + p + ('.wav' if os.path.exists(ROOT + p + '.wav') else '.mp3')
    if f.endswith('.mp3'):
        subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-i', f, '-ar', str(SR), '-ac', '2', 'tmp/dec.wav'], check=True); f = 'tmp/dec.wav'
    x, r = read(f)
    if x.shape[1] == 1: x = np.repeat(x, 2, axis=1)
    return signal.resample_poly(x, SR, r, axis=0) if r != SR else x
def onset_env(x, hop=512):
    m = x.mean(axis=1); n = len(m) // hop
    e = np.sqrt((m[:n * hop].reshape(n, hop) ** 2).mean(axis=1) + 1e-12)
    lo = lp(x, 150, 2).mean(axis=1)[:n * hop].reshape(n, hop); el = np.sqrt((lo ** 2).mean(axis=1) + 1e-12)
    o = np.maximum(0, np.diff(np.log(e + 1e-6), prepend=0)) + np.maximum(0, np.diff(np.log(el + 1e-6), prepend=0))
    return o, SR / hop
def tempo(o, fr):
    o = o - o.mean(); ac = np.correlate(o, o, 'full')[len(o) - 1:]
    best, bpm = -1, 120.0
    for b in np.arange(70, 181, 0.5):
        lag = 60.0 / b * fr; k = int(round(lag)); f = lag - k
        if k + 1 >= len(ac): continue
        v = (1 - f) * ac[k] + f * ac[k + 1] + 0.5 * ((1 - f) * ac[2 * k] + f * ac[2 * k + 1] if 2 * k + 1 < len(ac) else 0)
        if v > best: best, bpm = v, b
    return bpm
def pick(x, bpm, o, fr):
    bar = 240.0 / bpm; bars = max(4, int(round(SEG / bar / 2)) * 2); L = bars * bar
    hop = int(0.5 * SR); m = x.mean(axis=1); best, at = -1e9, 0
    for s in range(0, max(1, len(m) - int(L * SR)), hop):
        seg = m[s:s + int(L * SR)]; v = np.sqrt((seg ** 2).mean()) + 0.3 * np.sqrt((lp(seg[::4, None], 150, 2) ** 2).mean())
        if v > best: best, at = v, s
    # snap to the strongest onset within half a bar, and that onset's bar grid
    i0 = int(at / SR * fr); w = int(0.5 * bar * fr); k = i0 - w + int(np.argmax(o[max(0, i0 - w):i0 + w])) if i0 - w > 0 else i0
    start = max(0, int(k / fr * SR)); n = int(L * SR)
    if start + n > len(x): start = max(0, len(x) - n)
    return start, n, bars
def woodpecker(seg, bpm, i):
    # the last two beats roll: 1/8, then faster, falling a little
    write('tmp/in.wav', seg * 0.5, SR); beats = len(seg) / SR * bpm / 60.0
    sc = ['bpm %g' % bpm, 'tail 0', 'param trigger 1', 'param depth 1', 'param mix 1', 'param refresh 6', 'param stutter 7',
          'param roll %g' % (0.6 + 0.4 * (i % 2)), 'param pitch %g' % (-5 if i % 3 == 0 else 0), 'note %.4f 2.0 60' % (beats - 2.0)]
    open('tmp/wp.score', 'w').write('\n'.join(sc) + '\n')
    subprocess.run([STUT, '--process', 'tmp/in.wav', 'tmp/wp.score', 'tmp/out.wav'], check=True, capture_output=True)
    y = read('tmp/out.wav')[0][:len(seg)] * 2.0
    return np.pad(y, ((0, len(seg) - len(y)), (0, 0)))
out = []; times = []; pos = 0.0; info = []
for i, p in enumerate(TRACKS):
    x = load(p); o, fr = onset_env(x); bpm = tempo(o, fr)
    start, n, bars = pick(x, bpm, o, fr)
    seg = x[start:start + n].copy()
    l = lufs(seg); seg = seg * db(-11.0 - l)                     # every section at the same loudness
    if i < len(TRACKS) - 1: seg = woodpecker(seg, bpm, i)
    k = int(0.012 * SR); seg[:k] *= np.linspace(0, 1, k)[:, None]
    if i < len(TRACKS) - 1:                                    # the last beat dips through a high-pass into the next song
        b = int(60.0 / bpm * SR); tail = seg[-b:]; seg[-b:] = tail * np.linspace(1, 0.25, b)[:, None] ** 1.5
    else:
        f = int(3.0 * SR); seg[-f:] *= np.linspace(1, 0, f)[:, None] ** 2
    title = p.split('/', 1)[1]
    info.append((pos, title, bpm, bars, start / SR)); out.append(seg); pos += len(seg) / SR
    print('%5.1f s  %-62s %5.1f BPM  %2d bars from %5.1f s' % (info[-1][0], title, bpm, bars, start / SR), flush=True)
mix = np.concatenate(out)
mix = comp(mix, -14, 1.6, 20, 150)
def tpk(z): return 20 * np.log10(np.abs(signal.resample_poly(z, 4, 1, axis=0)).max() + 1e-12)
def finish(z): z = limiter(soft_clip(z, -2.0), -1.8); return z * db(min(0.0, -1.0 - tpk(z)))
for _ in range(6):
    y = finish(mix); l = lufs(y)
    if abs(l + 9.5) < 0.1: break
    mix = mix * db(-9.5 - l)
y = finish(mix)
write('Skweepy Super Mix.wav', y, SR)
subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-i', 'Skweepy Super Mix.wav', '-b:a', '256k', 'Skweepy Super Mix.mp3'], check=True)
with open('Skweepy Super Mix - track list.txt', 'w') as f:
    for t, title, bpm, bars, src in info: f.write('%d:%02d  %s\n' % (int(t) // 60, int(t) % 60, title))
m = y.mean(axis=1)
sec = [lufs(y[int(info[i][0] * SR):int((info[i + 1][0] if i + 1 < len(info) else len(y) / SR) * SR)]) for i in range(len(info))]
print('length %d:%02d   %.1f LUFS   true peak %.2f dBTP   clipped samples %d   sections from %.1f to %.1f LUFS' % (int(len(y) / SR) // 60, int(len(y) / SR) % 60, lufs(y), tpk(y), int((np.abs(y) > 0.999).sum()), min(sec), max(sec)))
