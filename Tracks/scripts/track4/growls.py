# Growl recordings for the Skweepy Cheep sampler: one bar (4 beats at 140 BPM) per file, perfectly loopable.
# Four styles x four chord roots (F, Db, Ab, Eb). The wobble is baked in at 140 BPM, so a note played at its root keeps the tempo.
import numpy as np, wave, os, sys
D = os.path.dirname(os.path.abspath(__file__))
sr = 44100; bpm = 140.0; beat = 60.0 / bpm; BAR = 4 * beat; n = int(round(sr * BAR))
ROOTS = {'F': 41, 'Db': 37, 'Ab': 44, 'Eb': 39}          # MIDI notes (F2 ...)
def hz(m): return 440.0 * 2 ** ((m - 69) / 12)
def saw(p): return 2 * ((p / (2 * np.pi)) % 1) - 1
VOW = {'u': (300, 870, 2240), 'o': (500, 800, 2500), 'a': (730, 1090, 2440), 'e': (530, 1840, 2480), 'i': (270, 2290, 3010)}
def vowel_path(path, v):                                  # path in 0..1 across a list of vowels
    keys = [np.array(VOW[k], float) for k in v]
    pos = np.clip(path, 0, 1) * (len(keys) - 1); i = np.minimum(pos.astype(int), len(keys) - 2); f = (pos - i)[:, None]
    return np.stack([keys[j] for j in range(len(keys))])[i] * (1 - f) + np.stack([keys[j] for j in range(len(keys))])[i + 1] * f
def svf_bank(x, F, Q, gains):
    y = np.zeros_like(x)
    for k in range(3):
        g = np.tan(np.pi * np.clip(F[:, k], 40, 9000) / sr); r = 1.0 / Q; low = band = 0.0
        for i in range(len(x)):
            h = (x[i] - (r + g[i]) * band - low) / (1 + r * g[i] + g[i] * g[i])
            b2 = g[i] * h + band; low = g[i] * b2 + low; band = g[i] * h + b2; y[i] = y[i] + gains[k] * band
    return y

def make(style, root_note, seed=1):
    f_target = hz(root_note); cycles = max(1, round(f_target * BAR)); f0 = cycles / BAR     # whole cycles per bar -> seamless loop
    reps = 3; N3 = n * reps; t = np.arange(N3) / sr; tb = (t % BAR) / beat                   # beat position, repeating every bar
    pos = (tb % 1.0)
    if style == 'wub':        # slow: one wobble per beat, u -> a, like the "wub" of a classic dubstep drop
        wobs = np.ones(4); vow = ['u', 'a']; fm = (0.8, 3.5); dip = 0.0; Q = 5.0; drive = 3.0
    elif style == 'yoi':      # a scoop and a vowel slide each beat: "yoi-yoi-yoi-yoi"
        wobs = np.ones(4); vow = ['u', 'o', 'a', 'i']; fm = (0.5, 2.5); dip = 0.05; Q = 6.0; drive = 3.5
    elif style == 'chatter':  # eighth-note triplets, a sixteenth stutter on the last beat
        wobs = np.array([2, 2, 3, 6.0]); vow = ['o', 'a', 'e']; fm = (1.5, 5.5); dip = 0.0; Q = 5.5; drive = 4.5
    else:                     # 'rise': the wobble accelerates through the bar (for builds): 1, 2, 4, 8 per beat
        wobs = np.array([1, 2, 4, 8.0]); vow = ['u', 'a', 'e', 'i']; fm = (1.0, 5.0); dip = 0.0; Q = 6.0; drive = 4.0
    rate = wobs[np.minimum((tb).astype(int) % 4, 3)] / beat
    lp = 2 * np.pi * np.cumsum(rate) / sr
    # the LFO must complete whole cycles per bar for the loop to close: scale
    tot = lp[n * 2 - 1] - lp[n - 1]; k = round(tot / (2 * np.pi)) * 2 * np.pi / tot; lp = lp * k
    lfo = 0.5 - 0.5 * np.cos(lp)
    pitch = f0 * (1 - dip * np.exp(-pos * 14))
    ph = 2 * np.pi * np.cumsum(pitch) / sr
    tot = ph[n * 2 - 1] - ph[n - 1]; ph = ph * (2 * np.pi * cycles / tot)                  # whole cycles per bar
    fmIdx = fm[0] + (fm[1] - fm[0]) * lfo; mod = np.sin(ph * 2) * fmIdx
    x = 0.5 * saw(ph * 1.004 + 0.3 * mod) + 0.5 * saw(ph * 0.996 + 0.3 * mod) + 0.3 * np.sign(np.sin(ph + mod))
    F = vowel_path(lfo, vow) * (1 + 0.15 * (f0 / 87.5 - 1))
    y = 0.65 * svf_bank(x, F, Q, (1.0, 0.7, 0.4)) + 0.25 * x * (0.3 + 0.7 * lfo)
    y = y / (np.abs(y).max() + 1e-9)
    y = np.tanh(drive * y)
    y = np.sin(1.2 * np.pi * y) * 0.5 + y * 0.5                                            # a little fold
    y = y[n * 2:n * 3]; y = y - y.mean(); y = 0.9 * y / np.abs(y).max()
    # the sub weight lives in the synth's own sub oscillator: remove the loop-click risk by checking the seam
    seam = abs(y[0] - y[-1]); step = np.abs(np.diff(y)).max()
    return y, seam, step

if __name__ == '__main__':
    only = sys.argv[1:] 
    for style in ['wub', 'yoi', 'chatter', 'rise']:
        for name, note in ROOTS.items():
            fn = os.path.join(D, 'growls', 'G_%s_%s.wav' % (style, name))
            y, seam, step = make(style, note)
            w = wave.open(fn, 'wb'); w.setnchannels(1); w.setsampwidth(2); w.setframerate(sr)
            w.writeframes((np.clip(y, -1, 1) * 32767).astype('<i2').tobytes()); w.close()
            print('%-8s %-3s seam jump %.3f (largest normal step %.3f)' % (style, name, seam, step))
