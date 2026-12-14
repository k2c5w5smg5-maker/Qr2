# checks the finished mix against the plan: drum timing, section loudness, low-end range, grit/metal in the 140 drop, the stutter
import json, sys, numpy as np, soundfile as sf, pyloudnorm as pyln
from scipy import signal
import matplotlib; matplotlib.use('Agg'); import matplotlib.pyplot as plt
M = json.load(open('meta.json')); SW, B1, B2 = M['switch'], M['bpm1'], M['bpm2']; OFF = M['off']; END = M['total']
def T(beat): return beat * 60.0 / B1 if beat <= SW else SW * 60.0 / B1 + (beat - SW) * 60.0 / B2
x, sr = sf.read('Kiwibird Dubstep.wav'); meter = pyln.Meter(sr)
secs = [('A1 intro', 'A1'), ('A2 build', 'A2'), ('B1 dubstep drop', 'B1'), ('C1 breakdown', 'C1'), ('D 140 drop', 'D'), ('A3 outro', 'A3')]
ends = {'A1': OFF['A2'], 'A2': OFF['B1'], 'B1': OFF['C1'], 'C1': OFF['D'], 'D': OFF['A3'], 'A3': END}
def cut(y, a, b): return y[int(T(a) * sr): int(T(b) * sr)]
def bandpow(seg, lo, hi):
    f, P = signal.welch(seg.mean(1), sr, nperseg=16384); return P[(f >= lo) & (f < hi)].sum()
print('length %.1f s | whole track %.1f LUFS' % (len(x) / sr, meter.integrated_loudness(x)))
print('\n-- sections: time, loudness, balance')
for name, k in secs:
    seg = cut(x, OFF[k], ends[k]); tot = bandpow(seg, 20, 20000)
    print('%-16s %5.1f-%5.1f s  %5.1f LUFS | <75 Hz %4.1f%%  75-200 %4.1f%%  200-2k %4.1f%%  2k-8k %4.1f%%  >8k %4.1f%% | of the low end (<200), %2.0f%% is in 75-200'
          % (name, T(OFF[k]), T(ends[k]), meter.integrated_loudness(seg), 100 * bandpow(seg, 20, 75) / tot, 100 * bandpow(seg, 75, 200) / tot, 100 * bandpow(seg, 200, 2000) / tot,
             100 * bandpow(seg, 2000, 8000) / tot, 100 * bandpow(seg, 8000, 20000) / tot, 100 * bandpow(seg, 75, 200) / max(1e-12, bandpow(seg, 20, 200))))
tot = bandpow(x, 20, 20000); print('whole track: %.1f%% of the energy is below 75 Hz' % (100 * bandpow(x, 20, 75) / tot))

print('\n-- drums: are the hits where the plan says? (kick stem and snare stem onsets)')
def onsets(stem, thresh=0.25):
    y, _ = sf.read('stems/%s.wav' % stem); a = np.abs(y).max(1); e = signal.lfilter([1 - np.exp(-1 / (0.002 * sr))], [1, -np.exp(-1 / (0.002 * sr))], a)
    hot = e > thresh * e.max(); idx = np.flatnonzero(hot[1:] & ~hot[:-1]); out = []
    for i in idx:
        if not out or i - out[-1] > 0.06 * sr: out.append(i)
    return np.array(out) / sr
for stem, plan in (('kick', M['kicks']), ('snare', M['snares'])):
    got = onsets(stem, 0.06); want = np.array([T(b) for b in plan]); miss = [w for w in want if np.abs(got - w).min() > 0.02]
    print('%s: %d planned, %d detected, %d planned hits not found within 20 ms' % (stem, len(want), len(got), len(miss)))
def grid(k, bar, plan):
    row = ['.'] * 16
    for b in plan:
        s = (b - OFF[k] - bar * 4) * 4
        if 0 <= s < 16 and abs(s - round(s)) < 1e-6: row[int(round(s))] = 'x'
    return ''.join(row[i:i + 4] if False else row[i] + ('' if (i + 1) % 4 else ' ') for i in range(16))
for k, bars in (('B1', (0, 1, 2, 3)), ('C1', (0, 7)), ('D', (0, 1, 7))):
    for bar in bars: print('  %s bar %2d   kick %s  snare %s' % (k, bar, grid(k, bar, M['kicks']), grid(k, bar, M['snares'])))
def per_bar(plan, k): return len([b for b in plan if OFF[k] <= b < ends[k]]) / (M['bars'][k])
print('  kicks per bar: B1 %.1f, C1 %.1f, D %.1f | D kicks on every beat: %s | first D kick at %.3f s (tempo change at %.3f s); D beat spacing %.4f s (140 BPM = %.4f)'
      % (per_bar(M['kicks'], 'B1'), per_bar(M['kicks'], 'C1'), per_bar(M['kicks'], 'D'),
         all(any(abs(b - (OFF['D'] + i)) < 1e-6 for b in M['kicks']) for i in range(64)), T(OFF['D']), T(SW), T(OFF['D'] + 1) - T(OFF['D']), 60 / 140))

print('\n-- grit and metal: the 140 drop against the 120 drop (growl bus, lead bus, full mix)')
def texture(y):
    m = y.mean(1); f, t, S = signal.spectrogram(m, sr, nperseg=4096, noverlap=2048); P = S + 1e-20; band = (f > 150) & (f < 9000)
    flat = (np.exp(np.log(P[band]).mean(0)) / P[band].mean(0)); loud = P.sum(0) > np.percentile(P.sum(0), 40)
    cen = (f[:, None] * P).sum(0) / P.sum(0); crest = np.abs(m).max() / (np.sqrt((m ** 2).mean()) + 1e-12)
    hi = P[(f > 2000) & (f < 9000)].sum() / P[(f > 150) & (f < 9000)].sum()
    return flat[loud].mean(), cen[loud].mean(), hi, 20 * np.log10(crest)
for nm in ('bus_growls', 'bus_loud', None):
    y = x if nm is None else sf.read('stems/%s.wav' % nm)[0]
    a, b = texture(cut(y, OFF['B1'], ends['B1'])), texture(cut(y, OFF['D'], ends['D']))
    print('%-11s 120 drop: flatness %.3f, centroid %5.0f Hz, share above 2 kHz %4.1f%%, crest %4.1f dB | 140 drop: flatness %.3f, centroid %5.0f Hz, above 2 kHz %4.1f%%, crest %4.1f dB'
          % (nm or 'full mix', a[0], a[1], 100 * a[2], a[3], b[0], b[1], 100 * b[2], b[3]))

if len(sys.argv) > 1:
    fig, ax = plt.subplots(4, 1, figsize=(15, 11))
    for a, (title, t0, t1, fmax) in zip(ax, [('whole track', 0, len(x) / sr, 12000), ('120 drop, first 4 bars', T(OFF['B1']) - 1, T(OFF['B1'] + 16), 8000),
                                             ('breakdown end -> tempo change -> 140 drop (stutter in the first beat)', T(SW) - 4, T(SW + 12), 10000), ('140 drop bars 7-9', T(SW + 26), T(SW + 36), 10000)]):
        seg = x[int(t0 * sr): int(t1 * sr)].mean(1)
        a.specgram(seg, NFFT=2048, Fs=sr, noverlap=1536, cmap='magma', vmin=-105, vmax=-25, xextent=(t0, t1)); a.set_ylim(0, fmax); a.set_title(title, fontsize=10)
    plt.tight_layout(); plt.savefig(sys.argv[1], dpi=65); plt.close()
