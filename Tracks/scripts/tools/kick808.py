# The 808 vs kick EQ cheat sheet, as functions every mix script can call.
#
#   Kick: low cut under 40 Hz (the 808 owns the sub), +5 dB punch at 60-120 Hz, -5 dB mud at 200-500 Hz, +6 dB click at 2-5 kHz.
#   808 (and every bass part sitting in the low end): -5 dB at the kick's punch frequency, -5 dB mud at 200-500 Hz.
#
# The punch frequency is measured from the kick itself (its strongest point between 60 and 120 Hz) so the 808's dip lands exactly
# where the kick hits. Signals are float arrays, mono (N,) or stereo (N, 2).
import numpy as np
from scipy import signal

PUNCH_LO, PUNCH_HI = 60.0, 120.0
MUD_HZ = 300.0           # middle of 200-500 Hz (geometric)
CLICK_HZ = 3500.0        # middle of 2-5 kHz
KICK_LOWCUT = 40.0


def peak_sos(f0, gain_db, q, sr):
    """RBJ peaking EQ as one second-order section."""
    a = 10 ** (gain_db / 40.0); w = 2 * np.pi * f0 / sr; al = np.sin(w) / (2 * q); c = np.cos(w)
    b0, b1, b2 = 1 + al * a, -2 * c, 1 - al * a
    a0, a1, a2 = 1 + al / a, -2 * c, 1 - al / a
    return np.array([[b0 / a0, b1 / a0, b2 / a0, 1.0, a1 / a0, a2 / a0]])


def _run(sos, x):
    return signal.sosfilt(sos, x, axis=0)


def punch_freq(kick, sr):
    """The kick's strongest frequency between 60 and 120 Hz."""
    m = kick.mean(axis=1) if kick.ndim == 2 else kick
    if np.abs(m).max() < 1e-6: return 85.0
    # loudest stretch (the hits), so silence does not count
    n = 1 << 16; best, f = None, None
    hop = n // 2
    env = [np.sum(m[i:i + n] ** 2) for i in range(0, max(1, len(m) - n), hop)] or [0]
    i = int(np.argmax(env)) * hop
    seg = m[i:i + n]
    if len(seg) < n: seg = np.pad(seg, (0, n - len(seg)))
    X = np.abs(np.fft.rfft(seg * np.hanning(n))); fr = np.fft.rfftfreq(n, 1 / sr)
    band = (fr >= PUNCH_LO) & (fr <= PUNCH_HI)
    # smooth over ~4 Hz so a single bin does not decide
    Xs = np.convolve(X, np.ones(9) / 9, mode='same')
    return float(fr[band][np.argmax(Xs[band])])


def kick_eq(kick, sr, punch=None):
    """The kick's side of the sheet. Returns (eq'd kick, punch frequency used)."""
    if punch is None: punch = punch_freq(kick, sr)
    sos = np.vstack([signal.butter(4, KICK_LOWCUT, 'highpass', fs=sr, output='sos'),
                     peak_sos(punch, +5.0, 1.0, sr),
                     peak_sos(MUD_HZ, -5.0, 0.9, sr),
                     peak_sos(CLICK_HZ, +6.0, 0.9, sr)])
    return _run(sos, kick), punch


def eq808(bass, sr, punch):
    """The 808's side: a dip where the kick punches and the same mud cut."""
    sos = np.vstack([peak_sos(punch, -5.0, 1.4, sr), peak_sos(MUD_HZ, -5.0, 0.9, sr)])
    return _run(sos, bass)


def band_db(x, sr, lo, hi, at=None, length=0.1):
    """Energy in a band (dB), over the whole signal or only over windows starting at the sample positions in `at`."""
    m = x.mean(axis=1) if x.ndim == 2 else x
    sos = signal.butter(4, [lo, hi], 'bandpass', fs=sr, output='sos'); y = signal.sosfilt(sos, m)
    if at is not None:
        L = int(length * sr); y = np.concatenate([y[a:a + L] for a in at if a < len(y)] or [y[:1]])
    return 10 * np.log10(np.mean(y ** 2) + 1e-20)


def report(name, kick0, bass0, kick1, bass1, sr, hits):
    """How much more the kick owns its punch band over the bass on the hits, before and after."""
    p0 = band_db(kick0, sr, PUNCH_LO, PUNCH_HI, hits) - band_db(bass0, sr, PUNCH_LO, PUNCH_HI, hits)
    p1 = band_db(kick1, sr, PUNCH_LO, PUNCH_HI, hits) - band_db(bass1, sr, PUNCH_LO, PUNCH_HI, hits)
    m0 = band_db(kick0 + bass0, sr, 200, 500) - band_db(kick0 + bass0, sr, 30, 20000)
    m1 = band_db(kick1 + bass1, sr, 200, 500) - band_db(kick1 + bass1, sr, 30, 20000)
    print('%s: kick over bass at 60-120 Hz on the hits %+.1f -> %+.1f dB; 200-500 Hz share of kick+bass %.1f -> %.1f dB' % (name, p0, p1, m0, m1), flush=True)


def hits_of(kick, sr, thresh_db=-30):
    """Sample positions where kick hits start (simple onset finder on the kick stem)."""
    m = np.abs(kick.mean(axis=1) if kick.ndim == 2 else kick)
    hop = int(0.005 * sr); e = np.array([m[i:i + hop].max() for i in range(0, len(m) - hop, hop)])
    if e.max() <= 0: return []
    th = e.max() * 10 ** (thresh_db / 20); out = []; last = -10 ** 9
    for i in range(1, len(e)):
        if e[i] > th and e[i - 1] <= th and i - last > 20: out.append(i * hop); last = i
    return out
