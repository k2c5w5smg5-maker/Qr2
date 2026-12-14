# Which octave each auditioned sound is heard in, from its harmonics: a full series is heard at the played key; only even harmonics, an octave up;
# only multiples of four, two octaves up; a strong half-frequency partial, an octave down.
import json, glob, numpy as np, soundfile as sf
def octave_of(path, key):
    x, sr = sf.read(path, always_2d=True); m = x.mean(axis=1)[int(0.08 * sr):int(1.7 * sr)]
    X = np.abs(np.fft.rfft(m * np.hanning(len(m)))) ** 2; f = np.fft.rfftfreq(len(m), 1 / sr); f0 = 440 * 2 ** ((key - 69) / 12)
    H = lambda k: X[(f > f0 * k * 0.98) & (f < f0 * k * 1.02)].sum()
    h = np.array([H(k) for k in range(1, 9)]); half = H(0.5) + H(1.5) + H(2.5); tot = h.sum() + half + 1e-20
    if half / tot > 0.3: return -1, half / tot
    odd = h[[0, 2, 4, 6]].sum() / (h.sum() + 1e-20)
    if odd > 0.1: return 0, odd
    two = h[[1, 5]].sum() / (h[[1, 3, 5, 7]].sum() + 1e-20)
    return (1, odd) if two > 0.1 else (2, odd)
out = {}
for p in sorted(glob.glob('aud/kiwi_*.wav') + glob.glob('aud/bass_*.wav')):
    tag = p[4:-4]; key = 41 if tag.startswith('bass') else 60; o, s = octave_of(p, key); out[tag] = o
json.dump(out, open('octaves.json', 'w'))
print('heard away from the played key:', {k: v for k, v in out.items() if v != 0 and k.startswith('kiwi')})
print('bass sounds heard an octave below the played key:', sorted(k[5:] for k, v in out.items() if k.startswith('bass') and v == -1))
print('bass sounds heard at the played key:', sorted(k[5:] for k, v in out.items() if k.startswith('bass') and v == 0))
