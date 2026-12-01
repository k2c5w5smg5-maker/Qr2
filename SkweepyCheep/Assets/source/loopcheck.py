"""Seamless-loop check: mean abs difference between consecutive frames, including 35 -> 0."""
import sys, numpy as np
from PIL import Image
im = np.asarray(Image.open(sys.argv[1]).convert('RGBA')).astype(np.float32) / 255
n, cols = 36, 6
fw = im.shape[1] // cols
fr = []
for i in range(n):
    r, c = divmod(i, cols)
    f = im[r * fw:(r + 1) * fw, c * fw:(c + 1) * fw]
    fr.append(np.concatenate([f[..., :3] * f[..., 3:4], f[..., 3:4]], -1))
d = [np.abs(fr[(i + 1) % n] - fr[i]).mean() for i in range(n)]
print(' '.join('%.4f' % x for x in d))
print('median step %.4f   wrap 35->0 %.4f' % (np.median(d), d[-1]))
