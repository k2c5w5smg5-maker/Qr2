import sys, numpy as np, soundfile as sf
edges = [20, 45, 90, 180, 360, 720, 1440, 2880, 5760, 11520, 20000]
print('%-34s' % 'file', ' '.join('%6d' % e for e in edges[:-1]))
for f in sys.argv[1:]:
    x, sr = sf.read(f, dtype='float32', always_2d=True); m = x.mean(1)
    P = np.zeros(len(edges) - 1); n = 1 << 15
    for i in range(0, len(m) - n, n):
        X = np.abs(np.fft.rfft(m[i:i + n] * np.hanning(n))) ** 2; fr = np.fft.rfftfreq(n, 1 / sr)
        for k in range(len(P)): P[k] += X[(fr >= edges[k]) & (fr < edges[k + 1])].sum()
    P = 10 * np.log10(P / P.sum()); print('%-34s' % f.split('/')[-1][:34], ' '.join('%6.1f' % p for p in P))
