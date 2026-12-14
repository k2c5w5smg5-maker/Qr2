import subprocess, numpy as np, soundfile as sf, pyloudnorm as pyln, json
from scipy import signal
SR = 44100; BEAT = 18900; BAR = BEAT * 4; M = json.load(open('meta.json')); SB = M['sb']; meter = pyln.Meter(SR); rnd = np.random.RandomState(4)
y, _ = sf.read('Kiwibird Celestial Ultra.wav', always_2d=True); n_sc = len(M['styles'])
def fade(x, n=96):
    x = x.copy(); n = min(n, len(x) // 2); r = np.linspace(0, 1, n)[:, None]; x[:n] *= r; x[-n:] *= r[::-1]; return x
def stutter(b, div): n = len(b) // div; return np.concatenate([fade(b[:n])] * div)[:len(b)]
glitches = 0
for si, sty in enumerate(M['styles']):
    a = si * SB * BAR
    if sty != 'cel':                                        # a soft wobble over two bars in the middle of the loud scenes
        a0 = a + 4 * BAR; n = 2 * BAR; z = y[a0:a0 + n]; per = BEAT * (1.0, 0.5, 2.0 / 3.0)[si % 3]
        lpz = signal.sosfilt(signal.butter(3, 500, 'lp', fs=SR, output='sos'), z, axis=0); g = (0.5 - 0.5 * np.cos(2 * np.pi * np.arange(n) / per))[:, None]
        edge = np.minimum(1, np.minimum(np.arange(n), n - np.arange(n)) / (BEAT / 2))[:, None]; g = 1 - (1 - g) * edge * 0.8
        y[a0:a0 + n] = z * g + lpz * (1 - g) * 1.3
        for bar in (3, 6):                                  # and a very occasional stutter or reverse on an off beat
            if rnd.rand() < 0.45:
                p = a + bar * BAR + 3 * BEAT; b = y[p:p + BEAT].copy(); y[p:p + BEAT] = stutter(b, rnd.choice([3, 4])) if rnd.rand() < 0.6 else fade(b[::-1]); glitches += 1
    if 0 < si and si % 2 == 0:                              # the next scene swells in backwards over the last beat of this one
        sw = y[a:a + BEAT][::-1] * (np.linspace(0, 0.6, BEAT)[:, None] ** 2); y[a - BEAT:a] = y[a - BEAT:a] * np.linspace(1, 0.6, BEAT)[:, None] + sw
lo = signal.sosfilt(signal.butter(2, 220, 'lp', fs=SR, output='sos'), y, axis=0); y = y - lo * (1 - 10 ** (-3.5 / 20))      # bass down 3.5 dB
y = y * 10 ** ((-9.5 - meter.integrated_loudness(y)) / 20); y = np.tanh(y * 1.3) / np.tanh(1.3) * 0.89
y = y * 10 ** ((-9.0 - meter.integrated_loudness(y)) / 20); pk = np.abs(y).max()
if pk > 0.89: y = np.tanh(y / pk * 1.6) / np.tanh(1.6) * 0.89
sp = np.abs(np.fft.rfft(y.mean(axis=1))) ** 2; f = np.fft.rfftfreq(len(y), 1 / SR)
print('%.1f s, %.1f LUFS, peak %.2f, below 75 Hz %.1f%%, below 220 Hz %.0f%%, %d glitched beats' % (len(y) / SR, meter.integrated_loudness(y), np.abs(y).max(), 100 * sp[f < 75].sum() / sp.sum(), 100 * sp[f < 220].sum() / sp.sum(), glitches))
sf.write('Celestial Ultra Mix.wav', y, SR, subtype='PCM_24')
subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-i', 'Celestial Ultra Mix.wav', '-b:a', '320k', 'Celestial Ultra Mix.mp3'], check=True)
