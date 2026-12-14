import json, subprocess, numpy as np
exec(open('../wob/fx.py').read())
M = json.load(open('meta.json')); BPM = M['bpm']; I = lambda b: int(round(b * 60.0 / BPM * SR))
STUT = '/tmp/claude-0/-home-user-Qr2/b075f5d3-1189-50cd-89c9-da236638e3e7/scratchpad/build/skweepy_stut_check_artefacts/Release/skweepy_stut_check'
mix = np.load('glitched.npy').astype(np.float64)
def tp(x): u = signal.resample_poly(x, 4, 1, axis=0); return 20 * np.log10(np.abs(u).max() + 1e-12)
for lim in (0.25, 0.35, 0.45, 0.55):
    write('wp/lt_in.wav', mix, SR)
    lines = ['bpm %g' % BPM, 'tail 0', 'param trigger 0', 'param on 1', 'param depth 0', 'param mix 1', 'param stop 0']
    for m, (a, x) in {'hp': (0.04, 0.0), 'excite': (0.1, 0.55), 'comp': (0.1, 0.4), 'limit': (lim, 0.4)}.items(): lines += ['param %s_on 1' % m, 'param %s_amt %g' % (m, a), 'param %s_x %g' % (m, x)]
    open('wp/lt.score', 'w').write('\n'.join(lines) + '\n')
    subprocess.run([STUT, '--process', 'wp/lt_in.wav', 'wp/lt.score', 'wp/lt_out.wav'], capture_output=True, stdin=subprocess.DEVNULL, check=True)
    y = read('wp/lt_out.wav')[0][:len(mix)]; y = y * db(min(0.0, -1.0 - tp(y)))
    sec = [meter.integrated_loudness(y[I(si * 32):I(si * 32 + 32)]) for si in range(11)]
    cr = 20 * np.log10(np.abs(y).max() / np.sqrt((y ** 2).mean()))
    print('limit %.2f: %.1f LUFS, crest %.1f | intro %.1f drop1 %.1f break %.1f drop2 %.1f outro %.1f' % (lim, meter.integrated_loudness(y), cr, sec[0], np.mean(sec[2:5]), sec[5], np.mean(sec[7:10]), sec[10]), flush=True)
