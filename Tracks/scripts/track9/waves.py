# New single-cycle waves for Skweepy Cheep's drawn-wave oscillators (128 points, -1..1).
import numpy as np
N = 128; ph = np.arange(N) / N; tau = 2 * np.pi
def norm(w): w = w - w.mean(); return w / np.abs(w).max()
def partials(amps, phases=None):
    w = np.zeros(N)
    for k, a in enumerate(amps, 1): w += a * np.sin(tau * k * ph + (phases[k - 1] if phases else 0.0))
    return norm(w)
WAVES = {
    # drawbars: 8' 4' 2 2/3' 2' 1 3/5' 1 1/3' (1') -> harmonics 1, 2, 3, 4, 5, 6, (8)
    'House Organ':   partials([1.0, 0.85, 0.65, 0.55, 0.0, 0.35, 0.0, 0.3]),
    'Gospel Organ':  partials([1.0, 0.7, 0.35, 0.2]),
    'Organ 4ft':     partials([0.0, 1.0, 0.0, 0.5, 0.0, 0.0, 0.0, 0.3]),
    'Sharkfin':      norm(np.where(ph < 0.5, np.sin(np.pi * ph / 0.5 / 2) ** 0.6, -np.sin(np.pi * (ph - 0.5) / 0.5 / 2) ** 0.6 + 2 * (ph - 0.5) * 0) - 0.0),
    'Stairs':        norm(np.round(np.sin(tau * ph) * 4) / 4),
    'Half Sine':     norm(np.abs(np.sin(np.pi * ph)) - 0.5),
    'Formant Ah':    partials([np.exp(-((k * 110 - 750) / 300) ** 2) + 0.6 * np.exp(-((k * 110 - 1150) / 250) ** 2) + 0.15 for k in range(1, 30)]),
    'Glass':         partials([1.0, 0.0, 0.5, 0.0, 0.33, 0.0, 0.0, 0.0, 0.2], [0, 0, 1.0, 0, 2.0, 0, 0, 0, 0.5]),
    'Bounce':        norm(np.sin(tau * ph) * np.exp(-3 * ph) + 0.5 * np.sin(tau * 3 * ph) * np.exp(-6 * ph)),
    'Hollow Pulse':  norm(np.where((ph % 0.5) < 0.18, 1.0, -0.3) * np.sign(np.sin(tau * ph) + 1e-9)),
}
if __name__ == '__main__':
    for k, w in WAVES.items(): print('%-13s peak %.2f, mean %.3f' % (k, np.abs(w).max(), w.mean()))
