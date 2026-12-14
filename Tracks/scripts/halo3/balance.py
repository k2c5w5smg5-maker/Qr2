# Finds the bus levels whose sum is closest, octave by octave, to the average of the user's two favourite earlier mixes (gains only)
import numpy as np, json, os
from scipy.optimize import minimize
T = np.array([-40, -10.5, -6.5, -7.3, -7.7, -8.9, -10.7, -12.6, -14.9, -18.9])   # Ultra Megamix and Celestial Ultra Mix, averaged
W = np.array([0.3, 1.5, 2.5, 1, 1, 1, 1, 1, 1, 0.7])
B = np.load('busbands.npy'); names = ('drums', 'bass', 'music', 'lead')
old = json.load(open('offsets.json')) if os.path.exists('offsets.json') else {}
def curve(g): t = (10 ** (np.array(g)[:, None] / 10) * B).sum(axis=0); return 10 * np.log10(t / t.sum())
def cost(g): return (W * (curve(g) - T) ** 2).sum() + 0.05 * (np.array(g) ** 2).sum()
r = minimize(cost, np.zeros(4), bounds=[(-4, 4)] * 4)
print('now   ', ' '.join('%6.1f' % v for v in curve(np.zeros(4))))
print('after ', ' '.join('%6.1f' % v for v in curve(r.x)))
print('target', ' '.join('%6.1f' % v for v in T))
new = {k: round(old.get(k, 0.0) + float(v), 2) for k, v in zip(names, r.x)}
print('bus offsets', new); json.dump(new, open('offsets.json', 'w'))
