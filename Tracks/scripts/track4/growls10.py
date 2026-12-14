# Ten growl styles for the Skweepy Cheep sampler, one bar (4 beats at 140 BPM) each, seamless loops, one per chord root.
import numpy as np, wave, os, sys
D = os.path.dirname(os.path.abspath(__file__))
sr = 44100; bpm = 140.0; beat = 60.0 / bpm; BAR = 4 * beat; n = int(round(sr * BAR))
ROOTS = {'F': 41, 'Db': 37, 'Ab': 44, 'Eb': 39}
def hz(m): return 440.0 * 2 ** ((m - 69) / 12)
def saw(p): return 2 * ((p / (2 * np.pi)) % 1) - 1
VOW = {'u': (300, 870, 2240), 'o': (500, 800, 2500), 'a': (730, 1090, 2440), 'e': (530, 1840, 2480), 'i': (270, 2290, 3010)}
def vowel_path(path, v):
    keys = np.stack([np.array(VOW[k], float) for k in v])
    pos = np.clip(path, 0, 1) * (len(v) - 1); i = np.minimum(pos.astype(int), len(v) - 2); f = (pos - i)[:, None]
    return keys[i] * (1 - f) + keys[i + 1] * f
def svf_bank(x, F, Q, gains):
    y = np.zeros_like(x)
    for k in range(3):
        g = np.tan(np.pi * np.clip(F[:, k], 40, 9000) / sr); r = 1.0 / Q; low = band = 0.0; out = np.empty_like(x)
        for i in range(len(x)):
            h = (x[i] - (r + g[i]) * band - low) / (1 + r * g[i] + g[i] * g[i])
            b2 = g[i] * h + band; low = g[i] * b2 + low; band = g[i] * h + b2; out[i] = band
        y += gains[k] * out
    return y
def lowpass(x, fc):
    a = np.exp(-2 * np.pi * fc / sr); y = np.empty_like(x); s = 0.0
    for i in range(len(x)): s = x[i] + (s - x[i]) * a; y[i] = s
    return y

STYLES = {   # octave, wobbles per beat (4 beats), vowels, FM index range, pitch dip, Q, drive, extras
    'wub':     dict(octv=0,  wobs=[1, 1, 1, 1],      vow='ua',   fm=(0.8, 3.5), dip=0.0,  Q=5.0, drive=3.0),
    'yoi':     dict(octv=0,  wobs=[1, 1, 1, 1],      vow='uoai', fm=(0.5, 2.5), dip=0.05, Q=6.0, drive=3.5),
    'chatter': dict(octv=0,  wobs=[2, 2, 3, 6],      vow='oae',  fm=(1.5, 5.5), dip=0.0,  Q=5.5, drive=4.5),
    'rise':    dict(octv=0,  wobs=[1, 2, 4, 8],      vow='uaei', fm=(1.0, 5.0), dip=0.0,  Q=6.0, drive=4.0),
    'deep':    dict(octv=-1, wobs=[.5, .5, .5, .5],  vow='uo',   fm=(0.3, 1.6), dip=0.0,  Q=4.0, drive=2.4, dark=1400, subsine=0.5),
    'deepyoi': dict(octv=-1, wobs=[1, 1, 1, 1],      vow='uoa',  fm=(0.4, 2.2), dip=0.08, Q=5.0, drive=3.0, dark=2200, subsine=0.4),
    'scream':  dict(octv=1,  wobs=[2, 2, 2, 2],      vow='aei',  fm=(2.0, 7.0), dip=0.0,  Q=7.0, drive=5.0),
    'robot':   dict(octv=0,  wobs=[1, 1, 1, 1],      vow='uoaei', fm=(1.2, 3.0), dip=0.0, Q=8.0, drive=3.5, stepped=8),
    'gargle':  dict(octv=0,  wobs=[1, 1, 1, 1],      vow='ao',   fm=(1.0, 4.0), dip=0.03, Q=5.0, drive=3.5, am=28.0),
    'machine': dict(octv=0,  wobs=[2, 2, 2, 2],      vow='oe',   fm=(1.5, 4.5), dip=0.0,  Q=6.0, drive=4.0, gate='x.xxx.x.x.xxx.xx', ring=1.5),
}

def make(style, root_note):
    c = STYLES[style]
    f_target = hz(root_note + 12 * c['octv']); cycles = max(1, round(f_target * BAR)); f0 = cycles / BAR
    N3 = n * 3; t = np.arange(N3) / sr; tb = (t % BAR) / beat; pos = tb % 1.0
    rate = np.array(c['wobs'], float)[np.minimum(tb.astype(int) % 4, 3)] / beat
    lp_ = 2 * np.pi * np.cumsum(rate) / sr
    tot = lp_[2 * n - 1] - lp_[n - 1]; lp_ = lp_ * (max(1, round(tot / (2 * np.pi))) * 2 * np.pi / tot)
    lfo = 0.5 - 0.5 * np.cos(lp_)
    if c.get('stepped'):                                    # a robot: the mouth jumps between random vowel positions
        steps = c['stepped']; rng = np.random.default_rng(11); table = rng.uniform(0, 1, steps * 4)
        idx = (tb * steps / 1.0).astype(int) % (steps * 4) if False else ((tb * 2).astype(int) % 8)
        target = table[idx]; lfo = np.empty(N3); s = target[0]; a = np.exp(-1 / (0.006 * sr))
        for i in range(N3): s = target[i] + (s - target[i]) * a; lfo[i] = s
    pitch = f0 * (1 - c['dip'] * np.exp(-pos * 14))
    ph = 2 * np.pi * np.cumsum(pitch) / sr
    tot = ph[2 * n - 1] - ph[n - 1]; ph = ph * (2 * np.pi * cycles / tot)
    fmIdx = c['fm'][0] + (c['fm'][1] - c['fm'][0]) * lfo; mod = np.sin(ph * 2) * fmIdx
    x = 0.5 * saw(ph * 1.004 + 0.3 * mod) + 0.5 * saw(ph * 0.996 + 0.3 * mod) + 0.3 * np.sign(np.sin(ph + mod))
    if c.get('ring'): x = x * (0.5 + 0.5 * np.sin(ph * c['ring']))
    F = vowel_path(lfo, list(c['vow'])) * (1 + 0.15 * (hz(root_note) / 87.5 - 1))
    y = 0.65 * svf_bank(x, F, c['Q'], (1.0, 0.7, 0.4)) + 0.25 * x * (0.3 + 0.7 * lfo)
    y = y / (np.abs(y).max() + 1e-9)
    if c.get('am'):
        amc = round(c['am'] * BAR) / BAR; y = y * (0.4 + 0.6 * (0.5 + 0.5 * np.sin(2 * np.pi * amc * t)))
    y = np.tanh(c['drive'] * y); y = np.sin(1.2 * np.pi * y) * 0.5 + y * 0.5
    if c.get('gate'):
        g = np.array([1.0 if ch == 'x' else 0.0 for ch in c['gate']])[(tb * 4).astype(int) % 16]
        k = int(0.004 * sr); g = np.convolve(g, np.ones(k) / k, 'same'); y = y * g
    if c.get('dark'): y = lowpass(lowpass(y, c['dark']), c['dark'])
    if c.get('subsine'): y = y + c['subsine'] * np.sin(ph) * (0.5 + 0.5 * lfo)
    y = y[2 * n:3 * n]; y = y - y.mean()
    return 0.9 * y / np.abs(y).max()

if __name__ == '__main__':
    todo = [(s, r) for s in STYLES for r in ROOTS]
    part = int(sys.argv[1]) if len(sys.argv) > 1 else None
    if part is not None: todo = todo[part::4]
    for style, name in todo:
        y = make(style, ROOTS[name])
        w = wave.open(os.path.join(D, 'growls', 'G_%s_%s.wav' % (style, name)), 'wb'); w.setnchannels(1); w.setsampwidth(2); w.setframerate(sr)
        w.writeframes((np.clip(y, -1, 1) * 32767).astype('<i2').tobytes()); w.close()
    print('done', part, len(todo))
