import subprocess, numpy as np, soundfile as sf, pyloudnorm as pyln
from scipy import signal
SR = 44100; BEAT = 18900; BAR = BEAT * 4; meter = pyln.Meter(SR)
src = {k: sf.read(p, always_2d=True)[0] for k, p in dict(cel='../cel/Celestial Trap Drop.wav', remix='../glitch/Celestial Trap and Dubstep Remix.wav',
       tm='../trapmix/Trap Megamix.wav', heavy='../glitch/Megamix - Trap and Dubstep heavy.wav').items()}
# (mix, first bar, bars): every stretch is a different part, and the two megamixes never give the same section twice
PLAN = [('cel', 0, 8), ('remix', 8, 8), ('tm', 1, 8), ('heavy', 24, 16), ('remix', 24, 8), ('tm', 33, 8), ('heavy', 84, 16), ('remix', 56, 8), ('tm', 57, 8),
        ('heavy', 108, 8), ('remix', 64, 8), ('tm', 81, 8), ('cel', 8, 8)]
def fade(x, n=300):
    x = x.copy(); r = np.linspace(0, 1, n)[:, None]; x[:n] *= r; x[-n:] *= r[::-1]; return x
out = []
for i, (k, b0, nb) in enumerate(PLAN):
    x = src[k][b0 * BAR:(b0 + nb) * BAR]; x = np.pad(x, ((0, nb * BAR - len(x)), (0, 0)))
    x = x * 10 ** ((-10 - meter.integrated_loudness(x)) / 20); out.append(fade(x))
for i in range(1, len(out)):                              # soft joins: every other change, the next part swells in backwards over the last beat
    if i % 2 == 0:
        sw = out[i][:BEAT][::-1] * np.linspace(0, 0.7, BEAT)[:, None] ** 2; out[i - 1][-BEAT:] = out[i - 1][-BEAT:] * np.linspace(1, 0.5, BEAT)[:, None] + sw
y = np.concatenate(out); fo = 3 * BAR; y[-fo:] *= np.linspace(1, 0, fo)[:, None] ** 1.5
lo = signal.sosfilt(signal.butter(2, 220, 'lp', fs=SR, output='sos'), y, axis=0); y = y - lo * (1 - 10 ** (-3.5 / 20))      # bass down 3.5 dB
y = y * 10 ** ((-9.0 - meter.integrated_loudness(y)) / 20); y = np.tanh(y * 1.3) / np.tanh(1.3) * 0.89
y = y * 10 ** ((-8.5 - meter.integrated_loudness(y)) / 20); pk = np.abs(y).max()
if pk > 0.89: y = np.tanh(y / pk * 1.6) / np.tanh(1.6) * 0.89
sp = np.abs(np.fft.rfft(y.mean(axis=1))) ** 2; f = np.fft.rfftfreq(len(y), 1 / SR)
print('%.1f s, %.1f LUFS, peak %.2f, below 75 Hz %.1f%%, below 220 Hz %.0f%%' % (len(y) / SR, meter.integrated_loudness(y), np.abs(y).max(), 100 * sp[f < 75].sum() / sp.sum(), 100 * sp[f < 220].sum() / sp.sum()))
sf.write('Ultra Megamix.wav', y, SR, subtype='PCM_24')
subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-i', 'Ultra Megamix.wav', '-b:a', '320k', 'Ultra Megamix.mp3'], check=True)
