import sys, glob, numpy as np, soundfile as sf
for f in sorted(glob.glob(sys.argv[1] + '/*.flac')):
    x, sr = sf.read(f); x = x.mean(1) if x.ndim > 1 else x
    env = np.sqrt(np.convolve(x * x, np.ones(441) / 441, 'same')); pk = env.max(); on = np.argmax(env > .1 * pk)
    end = len(env) - np.argmax(env[::-1] > .01 * pk)
    seg = x[on + int(.1 * sr): on + int(.6 * sr)]; X = np.abs(np.fft.rfft(seg * np.hanning(len(seg)), 1 << 17)); fr = np.fft.rfftfreq(1 << 17, 1 / sr)
    m = (fr > 30) & (fr < 140); f0 = fr[m][np.argmax(X[m])]
    noise = 20 * np.log10(np.sqrt(np.mean(x[:max(1, on - int(.01 * sr))] ** 2) + 1e-12) / pk) if on > sr * .02 else float('nan')
    E = X ** 2; band = lambda a, b: E[(fr >= a) & (fr < b)].sum() / E[fr < 5000].sum()
    print('%-14s %d Hz %.2fs  onset %.3fs  ring %.2fs  peak %.2f  f0 %.1f  pre-noise %.0f dB  <75 %.0f%% 75-200 %.0f%% 200+ %.0f%%' % (
        f.split('/')[-1], sr, len(x) / sr, on / sr, (end - on) / sr, abs(x).max(), f0, noise, 100 * band(0, 75), 100 * band(75, 200), 100 * band(200, 5000)))
