D = os.path.dirname(os.path.abspath('.')) if False else '.'
def st(n):
    x = read('stems/%s.wav' % n)[0]; return x
def level(x, t): l = lufs(x); return x * db(t - l) if l > -69 else x
import json
CNT = json.load(open('parts.json'))
N = min(len(st(n)) for n in ['ewi', 'pno0', 'bass0', 'kick'])
def S(n): return st(n)[:N]
def crush(x, bits=7, hold=3):                         # 8-bit: fewer levels and a lower sample rate
    y = x[::hold].repeat(hold, axis=0)[:len(x)]; q = 2 ** (bits - 1); return np.round(y * q) / q
def dist(x, k):                                            # extra bite: soft-clip, then back to the same loudness
    y = np.tanh(x * k) / np.tanh(k); return y
ewi_raw = peq(peq(hp(crush(S('ewi') * 1.3, 8, 1), 250), 3000, 2.5, 0.9), 450, -2.0, 1.0)
ewi = widen(level(dist(ewi_raw * 1.3, 1.2), -9.5), 5.0, 0.15)
def punch(x, amount=1.6):                            # transient shaper: more of the first few ms of every chord
    a = np.abs(x).max(axis=1); fast = signal.lfilter([0.02], [1, -0.98], a); slow = signal.lfilter([0.002], [1, -0.998], a)
    return x * (1.0 + amount * np.clip((fast - slow) / (slow + 1e-3), 0.0, 1.5))[:, None]
gtr = widen(level(hp(sum(S('sp%d' % i) for i in range(CNT['sp'])), 120), -13.5), 7.0, 0.25)           # the solo: real upright piano, nearly full note lengths
pno = sum(pan(S('pno%d' % i), -0.45 + 0.9 * (i % 6) / 5.0) for i in range(CNT['pno']))
ep = widen(level(punch(hp(pno, 80)), -15.0), 12.0, 0.4)
brass = widen(level(punch(hp(S('brass'), 200), 2.0), -17.0), 12.0, 0.5)
bass = level(mono_below(lp(hp(sum(S('bass%d' % i) for i in range(CNT['bass'])), 32), 5000), 200), -14.5)
kick = level(mono_below(hp(S('kick'), 35), 200), -16.0)
snare = level(hp(S('snare'), 120), -19.0)
hat = pan(level(hp(S('hat'), 500), -28.0), 0.3) + pan(level(hp(S('hatp'), 500), -33.0), 0.3)
ride = pan(level(hp(S('ride'), 400), -30.0), -0.35)
crash = pan(level(hp(S('crash'), 400), -28.0), 0.2)
tom = pan(level(hp(S('tomL'), 60), -24.0), -0.3) + pan(level(hp(S('tomH'), 60), -24.0), 0.3)
band = ewi + gtr + ep + brass + bass
drums = comp(kick + snare + hat + ride + crash + tom, -16, 2.0, 10, 120)
verb = reverb(hp(ep * 0.25 + snare * 0.4, 300)) * db(-14)

hall = 0
mix = band + drums + verb                                          # the lead keeps only the synth's own reverb
m = hp(mix, 28, 2); m = mono_below(m, 120); m = comp(m, -17, 1.6, 25, 220)
pre = m * db(-12.0 - meter.integrated_loudness(m))
for it in range(6):
    y = limiter(soft_clip(pre, -1.5), -1.2, 2.0, 100)
    up = signal.resample_poly(y, 4, 1, axis=0); tp = 20 * np.log10(np.abs(up).max())
    if tp > -1.0: y *= db(-1.0 - tp)
    got = meter.integrated_loudness(y)
    if abs(got - (-8.0)) < 0.15: break
    pre = pre * db(-8.0 - got)
m = y; fade = int(3 * SR); m[-fade:] *= np.linspace(1, 0, fade)[:, None] ** 2
write('Skweepy Cheep plays the score.wav', m + (np.random.default_rng(7).random(m.shape) - np.random.default_rng(8).random(m.shape)) / 32768.0, SR)
subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-i', 'Skweepy Cheep plays the score.wav', '-b:a', '320k', 'Skweepy Cheep plays the score.mp3'], check=True)
print('%.1f s, %.1f LUFS, true peak %.2f dBTP' % (len(m) / SR, meter.integrated_loudness(m), tp))
