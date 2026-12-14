# How far the lead's filter moves: level swing (dB, 10th..90th percentile) of the 1-4 kHz band
# relative to the whole lead, in 50 ms slices while the lead plays.
import sys, numpy as np, soundfile as sf
def swing(fn, a, z):
    y, sr = sf.read(fn); x = y.mean(1); out = []
    n = int(.05 * sr)
    for t in np.arange(a, z, .05):
        s = x[int(t * sr):int(t * sr) + n]
        if len(s) < n or np.sqrt((s ** 2).mean()) < .01: continue
        X = np.abs(np.fft.rfft(s * np.hanning(n))) ** 2; f = np.fft.rfftfreq(n, 1 / sr)
        out.append(10 * np.log10(X[(f > 1000) & (f < 4000)].sum() / X.sum() + 1e-9))
    return np.percentile(out, 90) - np.percentile(out, 10) if len(out) > 10 else float('nan')
W = [(0, 16, 'start 0:00-0:16'), (16, 32, '0:16-0:32'), (45, 60, '0:45-1:00'), (90, 120, '1:30-2:00'),
     (140, 150, '2:20-2:30'), (170.7, 176, 'drop 2:51-2:56'), (179.5, 185, 'drop 3:00-3:05'), (186, 200, 'after drop')]
for a, z, n in W: print('%-16s' % n, '  '.join('%s %4.1f dB' % (lab, swing(fn, a, z)) for lab, fn in zip(sys.argv[1::2], sys.argv[2::2])))
