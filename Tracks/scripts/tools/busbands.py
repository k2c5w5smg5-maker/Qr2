import numpy as np
edges = [20, 45, 90, 180, 360, 720, 1440, 2880, 5760, 11520, 20000]; sr = 44100
def bandpow(m):
    P = np.zeros(len(edges) - 1); n = 1 << 15
    for i in range(0, len(m) - n, n):
        X = np.abs(np.fft.rfft(m[i:i + n] * np.hanning(n))) ** 2; fr = np.fft.rfftfreq(n, 1 / sr)
        for k in range(len(P)): P[k] += X[(fr >= edges[k]) & (fr < edges[k + 1])].sum()
    return P
B = {k: bandpow(np.load('bus_%s.npy' % k).mean(1)) for k in ('drums', 'bass', 'music', 'lead')}
tot = sum(B.values())
for k, v in B.items(): print('%-6s' % k, ' '.join('%6.1f' % x for x in 10 * np.log10(v / tot.sum() + 1e-12)))
print('%-6s' % 'all', ' '.join('%6.1f' % x for x in 10 * np.log10(tot / tot.sum())))
np.save('busbands.npy', np.array([B[k] for k in ('drums', 'bass', 'music', 'lead')]))
