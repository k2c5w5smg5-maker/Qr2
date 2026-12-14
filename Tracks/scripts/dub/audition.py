# renders test notes of presets and draws their spectrograms, so the sound design can be judged by eye and by numbers
import subprocess, sys, os, numpy as np, soundfile as sf
import matplotlib; matplotlib.use('Agg'); import matplotlib.pyplot as plt
from scipy import signal
X = '../build/skweepy_wt_check_artefacts/Release/skweepy_wt_check'
def render(name, preset, lines, bpm=120):
    open('aud/%s.score' % name, 'w').write('\n'.join(['bpm %d' % bpm, 'preset %s' % preset] + lines) + '\n')
    r = subprocess.run([X, '--render', 'aud/%s.score' % name, 'aud/%s.wav' % name], capture_output=True, text=True)
    if r.returncode: print(r.stdout, r.stderr); raise SystemExit(1)
    x, sr = sf.read('aud/%s.wav' % name); return x, sr
def describe(name, x, sr, t0=0.0, t1=None):
    m = x.mean(1); seg = m[int(t0 * sr): int((t1 or len(m) / sr) * sr)]
    f, t, S = signal.spectrogram(seg, sr, nperseg=4096, noverlap=3072); P = S + 1e-18
    cen = (f[:, None] * P).sum(0) / P.sum(0); flat = np.exp(np.log(P[5:1200]).mean(0)) / P[5:1200].mean(0)
    act = P.sum(0) > P.sum(0).max() * 1e-3
    print('%-16s peak %.2f rms %.3f | centroid %5.0f Hz (moves %5.0f..%5.0f) | flatness %.3f | <75 Hz %4.1f%%, 75-200 Hz %4.1f%%'
          % (name, np.abs(x).max(), np.sqrt((seg ** 2).mean()), cen[act].mean(), np.percentile(cen[act], 5), np.percentile(cen[act], 95), flat[act].mean(),
             100 * P[f < 75].sum() / P.sum(), 100 * P[(f >= 75) & (f < 200)].sum() / P.sum()))
def sheet(items, out, fmax=8000, secs=None):
    n = len(items); fig, ax = plt.subplots(n, 1, figsize=(14, 2.3 * n))
    for a, (name, x, sr) in zip(np.atleast_1d(ax), items):
        m = x.mean(1); m = m[: int((secs or len(m) / sr) * sr)]
        a.specgram(m, NFFT=2048, Fs=sr, noverlap=1536, cmap='magma', vmin=-110, vmax=-30); a.set_ylim(0, fmax); a.set_ylabel(name, fontsize=9)
    plt.tight_layout(); plt.savefig(out, dpi=70); plt.close()
if __name__ == '__main__':
    which = sys.argv[1]
    if which == 'bass':
        items = []
        for p in ['Yoi Bass', 'Robot Talk', 'Tearout Wobble', 'Metal Grinder', 'Machine Gun', 'Growl Bass', 'Drop Growl']:
            x, sr = render(p.replace(' ', '_'), p, ['param bass_on 0', 'note 0 3.8 53 110', 'note 4 1.8 53 110', 'note 6 0.9 56 110', 'note 7 0.9 51 110', 'length 8'])
            describe(p, x, sr, 0, 4); items.append((p, x, sr))
        sheet(items, 'aud/bass.png', 6000, 4.2)
    if which == 'lead':
        items = []
        for p in ['Screech', 'Iron Lead', 'Metal Stab', 'Vocal Lead', 'FM Bell']:
            x, sr = render(p.replace(' ', '_'), p, ['note 0 1.8 72 110', 'note 2 0.9 75 110', 'note 3 0.9 77 110', 'note 4 3.5 68 110', 'length 8'])
            describe(p, x, sr, 0, 4); items.append((p, x, sr))
        sheet(items, 'aud/lead.png', 10000, 4.2)
    if which == 'kit':
        items = []
        for p, n in [('Dubstep Kick', 41), ('Dubstep Snare', 55), ('Metal Hat', 60), ('Drop Impact', 41), ('Wavetable Kick', 41), ('Wavetable Clap', 60)]:
            x, sr = render(p.replace(' ', '_'), p, ['note 0 0.5 %d 120' % n, 'note 2 0.5 %d 120' % n, 'length 4'])
            describe(p, x, sr, 0, 1); items.append((p, x, sr))
            m = x.mean(1)
            for a, b in [(0, .008), (.008, .03), (.03, .1), (.1, .3)]:
                seg = m[int(a * sr): int(b * sr)]; w = seg * np.hanning(len(seg)); F = np.abs(np.fft.rfft(w, 16384)); fr = np.fft.rfftfreq(16384, 1 / sr)
                print('     %3d-%3d ms: peak %6.0f Hz, rms %.3f' % (a * 1000, b * 1000, fr[F.argmax()], np.sqrt((seg ** 2).mean())))
        sheet(items, 'aud/kit.png', 12000, 1.0)
