# Per scene: the melody's loudness against everything else that plays pitched parts, in the band where melodies live (500 Hz - 4 kHz).
import json, numpy as np
exec(open('../wob/fx.py').read())
M = json.load(open('meta.json')); src = open('mix.py').read()
exec(src[src.index('def loud(x)'):src.index('def sat(x, drive)')])
TG = eval(src[src.index("TG = {") + 5:src.index("ADJ = {int(k)")].strip())
STY = M['styles'] + ['cel']; NS = len(M['styles'])
import os
ADJ = {int(k): v for k, v in json.load(open('leadadj.json')).items()} if os.path.exists('leadadj.json') and os.environ.get('USEADJ') else {}
rows = {}
for fn, info in M['stems'].items():
    role = info['role']; si = info['scene']
    if si >= NS or role in ('bass', 'sub', 'subd', 'zap', 'impact', 'fx') or role.startswith('growl'): continue
    rk = role; tg = TG[rk]; tg = tg[STY[si]] if isinstance(tg, dict) else tg
    tg += ADJ.get(si, 0) * (0.6 if rk in ('lead', 'soar') else -0.4)
    x = read('stems/%s.wav' % fn)[0][:int(32 * 60 / 140 * SR)]; x = level(x, tg)[0]
    x = lp(hp(x, 500, 4), 4000, 4); grp = 'mel' if rk in ('lead', 'soar') else 'acc'
    d = rows.setdefault(si, {}); d[grp] = d.get(grp, 0) + np.pad(x, ((0, int(32 * 60 / 140 * SR) - len(x)), (0, 0)))
need = {}
for si in sorted(rows):
    m, a = rows[si].get('mel'), rows[si].get('acc')
    # only where the melody plays: frames where it is within 20 dB of its own peak
    h = 2205; n = len(m) // h; em = np.sqrt((m.mean(axis=1)[:n * h].reshape(n, h) ** 2).mean(axis=1)); ea = np.sqrt((a.mean(axis=1)[:n * h].reshape(n, h) ** 2).mean(axis=1))
    on = em > em.max() * 0.1
    need[si] = float(np.clip(3.5 - np.median(20 * np.log10(em[on] / ea[on])), 0, 6)) + ADJ.get(si, 0)
    print('%2d %-4s melody above the rest (500 Hz-4 kHz, while it plays): %+5.1f dB median, %+5.1f dB at its quietest tenth' % (
        si + 1, STY[si], np.median(20 * np.log10(em[on] / ea[on])), np.percentile(20 * np.log10(em[on] / ea[on]), 10)))
if not os.environ.get('USEADJ'): json.dump(need, open('leadadj.json', 'w')); print('wrote leadadj.json', {k: round(v, 1) for k, v in need.items()})
