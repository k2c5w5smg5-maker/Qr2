import sys, json, numpy as np, soundfile as sf, pyloudnorm as pyln
from scipy import signal
EDGES = [20, 40, 75, 120, 200, 350, 600, 1000, 1800, 3200, 5600, 9000, 14000, 20000]
def measure(path):
    x, sr = sf.read(path, always_2d=True); m = x.mean(axis=1); s = (x[:, 0] - x[:, 1]) / 2
    meter = pyln.Meter(sr); L = meter.integrated_loudness(x)
    f, P = signal.welch(m, sr, nperseg=16384); _, Ps = signal.welch(s, sr, nperseg=16384)
    tot = P.sum(); bands = []; width = []
    for a, b in zip(EDGES[:-1], EDGES[1:]):
        k = (f >= a) & (f < b); bands.append(10 * np.log10(P[k].sum() / tot + 1e-12)); width.append(10 * np.log10((Ps[k].sum() + 1e-15) / (P[k].sum() + 1e-15)))
    n = int(3 * sr); st = [meter.integrated_loudness(x[i:i + n]) for i in range(0, len(x) - n, sr)]
    st = np.array([v for v in st if v > -40])
    crest = 20 * np.log10(np.abs(x).max() / np.sqrt((x ** 2).mean()))
    corr = np.corrcoef(x[:, 0], x[:, 1])[0, 1]
    return dict(lufs=L, peak=float(np.abs(x).max()), crest=crest, corr=corr, lra=float(np.percentile(st, 95) - np.percentile(st, 10)), st_lo=float(np.percentile(st, 10)), st_hi=float(np.percentile(st, 95)), bands=bands, width=width, secs=len(x) / sr)
if __name__ == '__main__':
    out = {}
    for p in sys.argv[1:]:
        r = measure(p); out[p] = r
        print(p.split('/')[-1]); print('  %.0f s  %.1f LUFS  peak %.2f  crest %.1f dB  L/R corr %.2f  short-term %.1f..%.1f (range %.1f)' % (r['secs'], r['lufs'], r['peak'], r['crest'], r['corr'], r['st_lo'], r['st_hi'], r['lra']))
        print('  bands dB ', ' '.join('%6.1f' % v for v in r['bands'])); print('  width dB ', ' '.join('%6.1f' % v for v in r['width']))
    print('  edges    ', ' '.join('%6d' % e for e in EDGES[:-1]))
    json.dump(out, open('ref.json', 'w'))
