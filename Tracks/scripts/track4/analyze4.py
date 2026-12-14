import json, sys, numpy as np, pyloudnorm as pyln
from scipy import signal
sys.path.insert(0, '../track')
from wavio import read
path = sys.argv[1]
x, sr = read(path); song = json.load(open('song.json')); S = song['sections']; spb = sr * 60 / song['bpm']
meter = pyln.Meter(sr); names = [k for k in S]
bands = [(20, 60), (60, 250), (250, 2000), (2000, 8000), (8000, 18000)]
print('%-8s %6s %6s %5s  %s' % ('section', 'LUFS', 'peak', 'PLR', ' sub  bass  mids highs  air (dB rel. total)'))
for a, b in zip(names[:-1], names[1:]):
    seg = x[int(S[a] * 4 * spb):int(S[b] * 4 * spb)]
    L = meter.integrated_loudness(seg) if len(seg) > sr * 0.5 else -70
    pk = 20 * np.log10(np.abs(seg).max() + 1e-9)
    f, P = signal.welch(seg.mean(axis=1), sr, nperseg=8192); tot = P.sum()
    bd = ['%5.1f' % (10 * np.log10(P[(f >= lo) & (f < hi)].sum() / tot + 1e-12)) for lo, hi in bands]
    print('%-8s %6.1f %6.1f %5.1f  %s' % (a, L, pk, pk - L, ' '.join(bd)))
gp = song['gap']; g0 = int((gp[0] * 4 + gp[1]) * spb); seg = x[g0 + 600:g0 + int(0.9 * spb)]
print('the stop (%.2f s of the beat after the cut): rms %.5f; first 20 ms of the drop: peak %.2f' % (0.9 * spb / sr, np.sqrt((seg ** 2).mean()), np.abs(x[int(S['DROP2'] * 4 * spb):int(S['DROP2'] * 4 * spb) + 900]).max()))
print('integrated %.1f LUFS; stereo correlation %.2f' % (meter.integrated_loudness(x), np.corrcoef(x[:, 0], x[:, 1])[0, 1]))
d = np.abs(np.diff(x[:, 0])); idx = np.argsort(d)[-3:]; print('largest sample steps:', ', '.join('%.2f at %.2fs' % (d[i], i / sr) for i in sorted(idx)))
