import numpy as np, soundfile as sf
B = 60 / 135
y, sr = sf.read('stems/w00_lead_mag_a.wav'); m = y.mean(1)
def rng(a, z):
    out = []
    for t in np.arange(a, z, 0.05):
        s = m[int(t * sr):int((t + .05) * sr)]; X = np.abs(np.fft.rfft(s)) ** 2; f = np.fft.rfftfreq(len(s), 1 / sr)
        if X.sum() > 1e-4: out.append((X * f).sum() / X.sum())
    return np.percentile(out, 10), np.percentile(out, 90)
for name, a, z in (('before (bars 89-96)', 352, 384), ('drop, no burst (beats 384-395)', 384, 395.5), ('drop, no burst (beats 403-416)', 403, 416), ('after (bars 105-113)', 416, 447)):
    lo, hi = rng(a * B, z * B); print('%-32s %4.0f..%4.0f Hz (%.1f octaves)' % (name, lo, hi, np.log2(hi / lo)))
