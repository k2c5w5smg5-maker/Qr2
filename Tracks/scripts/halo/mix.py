# Mix of Celestial Ultra II. The chain is the Celestial Ultra one (levels by role and scene, kick ducking, soft clip, limiter, the tape-style
# saturation, filter wobbles, backwards swells), with Woodpecker doing the stutters, and the finished tone and width matched to the two
# reference mixes (Ultra Megamix and Celestial Ultra Mix).
import json, subprocess, sys, os, numpy as np
exec(open('../wob/fx.py').read())
M = json.load(open('meta.json')); BPM = M['bpm']; SB = M['sb']; STY = M['styles'] + ['cel']; NS = len(M['styles']); SBT = SB * 4
I = lambda beat: int(round(beat * 60.0 / BPM * SR))
END = M['end']; N = I(END + 14); BEAT = I(1); BAR = I(4)
STUT = '/tmp/claude-0/-home-user-Qr2/b075f5d3-1189-50cd-89c9-da236638e3e7/scratchpad/build/skweepy_stut_check_artefacts/Release/skweepy_stut_check'
OUT = sys.argv[1] if len(sys.argv) > 1 else 'Celestial Ultra II'
TARGET = float(sys.argv[2]) if len(sys.argv) > 2 else -8.8
EDGES = [20, 40, 75, 120, 200, 350, 600, 1000, 1800, 3200, 5600, 9000, 14000, 20000]
REF = json.load(open('ref.json')); R = [v for k, v in REF.items() if 'Ultra Megamix' in k or 'Celestial Ultra Mix' in k]
REF_BANDS = np.mean([r['bands'] for r in R], axis=0); REF_WIDTH = float(np.mean([np.mean(r['width'][5:11]) for r in R]))

def loud(x):                                             # loudness of the sounding part of a signal, however short
    a = np.abs(x).max(axis=1); pk = a.max()
    if pk < 1e-6: return -99.0
    act = x[a > max(1e-5, 0.02 * pk)]
    if len(act) < int(0.05 * SR): return -99.0
    reps = int(np.ceil(3.0 * SR / len(act))); return meter.integrated_loudness(np.concatenate([act] * reps) if reps > 1 else act)
def level(x, target): l = loud(x); return (x * db(target - l), target - l) if l > -90 else (x, 0.0)
def sat(x, drive): return np.tanh(x * drive) / np.tanh(drive)
def norm(x): return x / (np.abs(x).max() + 1e-9)
def smp(name):
    x, r = read('../trap/drums/%s.flac' % name)
    if x.shape[1] == 1: x = np.repeat(x, 2, axis=1)
    return signal.resample_poly(x, SR, r, axis=0) if r != SR else x
def unit(x, hpf=0, cut=None):                            # a drum sample at a standard loudness: its loudest tenth of a second has RMS 1
    if cut: n = min(len(x), int(cut * SR)); x = x[:n] * np.linspace(1, 0, n)[:, None] ** 2
    if hpf: x = hp(x, hpf, 2)
    h = int(.1 * SR); m = x.mean(axis=1); r = max(np.sqrt((m[i:i + h] ** 2).mean()) for i in range(0, max(1, len(m) - h), max(1, h // 4)))
    return x / (r + 1e-9)
def place(x, hits):
    out = np.zeros((N, 2))
    for bt, gn in hits:
        i = I(bt); k = min(len(x), N - i)
        if k > 0: out[i:i + k] += x[:k] * gn
    return out
D = M['drums']; dr = lambda k: D.get(k, [])
# ---- the kick ducks the bass and, a little, the pads and leads --------------------------------------------------------------------
duck = np.zeros(N)
for b in M['kicks']: duck[min(N - 1, I(b))] = 1.0
env = np.minimum(signal.lfilter([1.0], [1, -np.exp(-1 / (0.09 * SR))], duck), 1.0)
env = np.maximum(env, np.convolve(duck, np.linspace(0, 1, int(0.004 * SR)), 'full')[:N])

# ---- drums (sampled) ----------------------------------------------------------------------------------------------------------------
kick = place(unit(smp('bd_tek'), 60), dr('kick_bd_tek')) + place(unit(smp('bd_haus'), 60), dr('kick_bd_haus')) + lp(place(unit(smp('bd_boom'), 55), dr('kick_bd_boom')), 220, 2)
kick = level(mono_below(hp(kick, 65), 200), -13.5)[0]
snare = sum(place(unit(smp(s), f), dr('sn_' + s)) for s, f in (('drum_snare_hard', 180), ('elec_snare', 200), ('sn_dolf', 250)))
snare = level(snare, -16.5)[0]
clap = level(place(unit(smp('perc_snap'), 300), dr('clap_perc_snap')) + place(unit(smp('perc_snap2'), 300), dr('clap_perc_snap2')), -19.5)[0]
snare = snare + clap
hats = pan(level(place(unit(smp('drum_cymbal_closed'), 6000, .12), dr('hat')), -27.0)[0], 0.22) + pan(level(place(unit(smp('drum_cymbal_open'), 4000, .35), dr('ohat')), -26.0)[0], -0.25)
tick = pan(level(place(unit(smp('elec_tick'), 1500), dr('tick')), -27.5)[0], -0.3)
snap = pan(level(place(unit(smp('perc_snap2'), 300), dr('snap')), -22.5)[0], 0.12)
softk = level(lp(place(unit(smp('bd_boom'), 55), dr('softkick')), 300, 2), -19.5)[0]
ghost = pan(level(place(unit(smp('elec_hi_snare'), 500, .1), dr('ghost')), -28.0)[0], 0.25)
roll = level(place(unit(smp('elec_snare'), 250, .14), dr('roll')) + 0.6 * place(unit(smp('elec_hi_snare'), 600, .1), dr('roll')), -21.5)[0]
crash = level(place(unit(smp('drum_splash_hard'), 2000), dr('crash')), -24.5)[0]
t_ = np.arange(int(1.0 * SR)) / SR; sd = np.sin(2 * np.pi * np.cumsum(82 + 70 * np.exp(-t_ / 0.09)) / SR) * np.exp(-t_ / 0.28)      # a sub drop from 150 down to 82 Hz
subdrop = level(place(np.repeat(sd[:, None], 2, axis=1), dr('subdrop')), -17.5)[0]
drums = comp(kick + snare + hats + tick + snap + softk + ghost + roll, -14, 2.0, 8, 100) + crash + subdrop
print('drums ready', flush=True)

# ---- the synth parts: one short stem per (role, sound, scene), levelled to its role's place in that kind of scene ----------------------
TG = {'bass': -15.5, 'sub': -17.0, 'subd': -17.0, 'growl': -17.5, 'zap': -21.0, 'impact': -18.0, 'stab': -18.5, 'soar': -18.0, 'double': -21.0, 'pluck': -20.0, 'pluck2': -21.5,
      'twinkle': -24.5, 'chop': -19.5, 'run': -17.5, 'fx': -21.0,
      'pad': {'cel': -18.5, 'trap': -19.5, 'two': -19.5, 'dub': -21.5}, 'keys': {'cel': -18.5, 'trap': -19.0, 'two': -18.5, 'dub': -19.0},
      'lead': {'cel': -15.5, 'trap': -14.5, 'two': -15.0, 'dub': -16.5}}
ADJ = {int(k): v for k, v in json.load(open('leadadj.json')).items()} if os.path.exists('leadadj.json') else {}      # melody clearance per scene, from leadcheck.py
bassb = np.zeros((N, 2)); growl = np.zeros((N, 2)); music = np.zeros((N, 2)); hall = np.zeros((N, 2)); plate = np.zeros((N, 2)); echo = np.zeros((N, 2)); gains = []; grp = {}
def put(buf, x, a, g=1.0):
    k = min(len(x), N - a)
    if k > 0: buf[a:a + k] += x[:k] * g
for fn, info in sorted(M['stems'].items()):
    x, r = read('stems/%s.wav' % fn); assert r == SR
    role = info['role']; si = info['scene']; sty = STY[si]; a = I(si * SBT); L = min(len(x), N - a); x = x[:L]; e = env[a:a + L]; side = (-1, 1)[si % 2]
    rk = 'growl' if role.startswith('growl') else role; tg = TG[rk]; tg = tg[sty] if isinstance(tg, dict) else tg
    if rk in ('lead', 'soar'): tg += 0.6 * ADJ.get(si, 0)
    elif rk in ('pad', 'keys', 'stab', 'double', 'pluck', 'pluck2', 'twinkle', 'chop', 'run'): tg -= 0.4 * ADJ.get(si, 0)
    sc = lambda z, dd: z * (1 - dd * e)[:, None]
    if rk == 'bass':
        x = mono_below(lp(hp(x, 72, 6), 5000), 200); x = x + 0.22 * hp(sat(norm(x), 4.0), 160) * np.abs(x).max()      # a little grit so the 808 reads on small speakers
        x, g = level(x, tg); put(bassb, sc(x, 0.5), a)
    elif rk in ('sub', 'subd'):
        x = mono_below(lp(hp(x, 62, 4), 420, 2), 500); x, g = level(x, tg); put(bassb, sc(x, 0.5), a)
    elif rk == 'growl':
        x, g = level(hp(x, 150, 4), tg); put(growl, x, a)
    elif rk == 'zap':
        x, g = level(hp(x, 110, 2), tg); put(growl, pan(x, -0.25), a)
    elif rk == 'impact':
        x, g = level(hp(x, 75), tg); put(music, x, a); put(plate, x, a, db(-16))
    elif rk == 'pad':
        x, g = level(widen(hp(x, 220), 14, 0.6), tg); x = sc(x, 0.3); put(music, x, a); put(hall, x, a, db(-13))
    elif rk == 'keys':
        x, g = level(pan(hp(x, 180), -0.15), tg); put(music, x, a); put(hall, x, a, db(-14))
    elif rk == 'stab':
        x, g = level(widen(hp(x, 250), 11, 0.5), tg); x = sc(x, 0.3); put(music, x, a); put(plate, x, a, db(-13))
    elif rk == 'lead':
        x, g = level(widen(hp(x, 300), 9, 0.3), tg); x = sc(x, 0.2); put(music, x, a); put(hall, x, a, db(-13)); put(echo, x, a, db(-15))
    elif rk == 'soar':
        x, g = level(widen(hp(x, 300), 12, 0.55), tg); put(music, x, a); put(hall, x, a, db(-9))
    elif rk == 'double':
        x, g = level(pan(hp(x, 400), 0.22), tg); put(music, x, a); put(hall, x, a, db(-11))
    elif rk == 'pluck':
        x, g = level(pan(hp(x, 350), 0.32 * side), tg); put(music, x, a); put(plate, pan(x, -0.5 * side), a, db(-11))
    elif rk == 'pluck2':
        x, g = level(pan(hp(x, 200), -0.3), tg); put(music, x, a); put(plate, x, a, db(-12))
    elif rk == 'twinkle':
        x, g = level(widen(pan(hp(x, 800), -0.25 * side), 12, 0.6), tg); put(music, x, a); put(hall, x, a, db(-9))
    elif rk == 'chop':
        x, g = level(pan(hp(x, 350), 0.26 * side), tg); put(music, x, a); put(plate, x, a, db(-13)); put(echo, x, a, db(-16))
    elif rk == 'run':
        x, g = level(pan(hp(x, 250), 0.2), tg); put(music, x, a); put(hall, x, a, db(-12)); put(echo, x, a, db(-18))
    else:
        x, g = level(widen(hp(x, 250), 12, 0.5), tg); put(music, x, a); put(hall, x, a, db(-14))
    gains.append((g, fn)); grp.setdefault(rk, []).append(g)
growl = sat(growl * 2.0, 1.6) / 2.0; growl = peq(shelf(growl, 2800, 2.5), 420, -2.0, 1.2); growl = widen(comp(growl, -18.5, 2.5, 8, 120), 9.0, 0.45, 350)
bassb = bassb + growl * (1 - 0.3 * env)[:, None]
print('%d stems placed; gain needed per role (dB, median): ' % len(gains) + '  '.join('%s %+.0f' % (k, np.median(v)) for k, v in sorted(grp.items())), flush=True)
odd = [(round(g, 1), fn) for g, fn in gains if g > 45 or g == 0.0]
if odd: print('  check these stems (very quiet or silent):', odd)

# ---- rooms and echo -------------------------------------------------------------------------------------------------------------------
IRH = reverb_ir(3.2, 28, 0.65, 5); IRP = reverb_ir(1.4, 12, 0.5, 7)
def conv(x, ir): return np.stack([signal.fftconvolve(x[:, c], ir[:, c])[:len(x)] for c in range(2)], axis=1)
def pingpong(x, beats=0.75, fb=0.4, taps=5):             # dotted-eighth echo, left then right
    dly = I(beats); out = np.zeros_like(x); m = x.mean(axis=1)
    for k in range(1, taps + 1):
        g = fb ** (k - 1); ch = k % 2; out[k * dly:, ch] += m[:len(m) - k * dly] * g; out[k * dly:, 1 - ch] += m[:len(m) - k * dly] * g * 0.2
    return lp(hp(out, 450, 2), 4500, 2)
snr = snare + 0.6 * roll + snap
wet = lp(hp(conv(hall, IRH), 280, 2), 9000, 2) + hp(conv(plate + snr * db(-12), IRP), 250, 2) + pingpong(echo)
mix = drums + bassb + music + wet
for name, x in (('drums', drums), ('bass', bassb), ('music', music), ('rooms and echo', wet)): print('%s %.1f LUFS' % (name, lufs(x)), end='   ')
print(flush=True)
# ---- scene levels: the quiet scenes sit a little under the loud ones ---------------------------------------------------------------------
g = np.zeros(N)
for si in range(NS + 1): g[I(si * SBT):min(N, I((si + 1) * SBT))] = {'cel': -2.5, 'trap': -0.5, 'two': -0.5, 'dub': 0.0}[STY[si]]
mix = hp(mix, 65) * db(signal.lfilter([0.002], [1, -0.998], g))[:, None]
mix = mix * db(-14.0 - meter.integrated_loudness(mix))

# ---- the soft filter wobble over bars 5-6 of the loud scenes ---------------------------------------------------------------------------
for k, per in M['wob'].items():
    a0 = I(int(k) * SBT + 16); n = 2 * BAR; z = mix[a0:a0 + n]; p = BEAT * per
    lpz = signal.sosfilt(signal.butter(3, 500, 'lp', fs=SR, output='sos'), z, axis=0); gg = (0.5 - 0.5 * np.cos(2 * np.pi * np.arange(n) / p))[:, None]
    edge = np.minimum(1, np.minimum(np.arange(n), n - np.arange(n)) / (BEAT / 2))[:, None]; gg = 1 - (1 - gg) * edge * 0.8
    mix[a0:a0 + n] = z * gg + lpz * (1 - gg) * 1.3

# ---- Woodpecker: the stutters, rolls, pitch drops and the crush, on the whole mix ---------------------------------------------------------
scale = 0.5 / (np.abs(mix).max() + 1e-9); write('wp_in.wav', mix * scale, SR)
lines = ['bpm %g' % BPM, 'tail 0', 'param trigger 1', 'param on 1', 'param depth 1', 'param mix 1', 'param refresh 6', 'param refresh_sync 1', 'param stutter_sync 1']
for gl in M['glitch']:
    a = gl['at']
    if 'module' in gl:
        lines += ['set %.4f %s_on 1' % (a - 0.01, gl['module']), 'set %.4f %s_amt 0.5' % (a - 0.01, gl['module']), 'set %.4f %s_on 0' % (a + gl['len'], gl['module'])]; continue
    lines.append('set %.4f stutter %d' % (a - 0.02, gl['stutter']))
    for k in ('roll', 'pitch', 'reverse'):
        if k in gl: lines.append('set %.4f %s %g' % (a - 0.02, k, gl[k]))
    lines.append('note %.4f %.4f 60' % (a, gl['len']))
    for k in ('roll', 'pitch', 'reverse'):
        if k in gl: lines.append('set %.4f %s 0' % (a + gl['len'] + 0.01, k))
open('wp.score', 'w').write('\n'.join(lines) + '\n')
r = subprocess.run([STUT, '--process', 'wp_in.wav', 'wp.score', 'wp_out.wav'], capture_output=True, text=True, stdin=subprocess.DEVNULL)
print('Woodpecker:', (r.stdout.strip() or r.stderr.strip())[-200:], flush=True)
before = mix.copy(); mix = read('wp_out.wav')[0][:N] / scale; mix = np.pad(mix, ((0, N - len(mix)), (0, 0)))

# ---- tape stops, silences, and the next scene swelling in backwards ----------------------------------------------------------------------
for at, ln in M['tapes']:
    a, b = I(at), I(at + ln); k = b - a; u = np.arange(k) / k; pos = k * (u - 0.5 * u * u)
    seg = mix[a:b + 4].copy(); i0 = np.floor(pos).astype(int); fr = (pos - i0)[:, None]
    mix[a:b] = (seg[i0] * (1 - fr) + seg[i0 + 1] * fr) * (1.0 - u ** 3)[:, None]
gate = np.ones(N)
for a, b in M['stops']:
    i, j = I(a), I(b); k = int(0.003 * SR); gate[i:j] = 0.0; gate[i - k:i] = np.linspace(1, 0, k); gate[j:j + k] = np.linspace(0, 1, k)
mix = mix * gate[:, None]
quiet = [round(b, 3) for a, b in M['stops']] + [round(a + ln, 3) for a, ln in M['tapes']]; swells = 0
for si in range(1, NS):
    a = I(si * SBT)
    if round(si * SBT, 3) in quiet: continue
    sw = mix[a:a + BEAT][::-1] * (np.linspace(0, 0.6, BEAT)[:, None] ** 2); mix[a - BEAT:a] = mix[a - BEAT:a] * np.linspace(1, 0.6, BEAT)[:, None] + sw; swells += 1

# ---- master: glue, tone and width matched to the reference mixes, soft clip, limiter, saturation ---------------------------------------------
def bands(x):
    f, P = signal.welch(x.mean(axis=1), SR, nperseg=16384); tot = P.sum()
    return np.array([10 * np.log10(P[(f >= a) & (f < b)].sum() / tot + 1e-12) for a, b in zip(EDGES[:-1], EDGES[1:])])
def width(x):
    f, Pm = signal.welch(x.mean(axis=1), SR, nperseg=16384); _, Ps = signal.welch((x[:, 0] - x[:, 1]) / 2, SR, nperseg=16384)
    return np.array([10 * np.log10((Ps[(f >= a) & (f < b)].sum() + 1e-15) / (Pm[(f >= a) & (f < b)].sum() + 1e-15)) for a, b in zip(EDGES[:-1], EDGES[1:])])
def match_eq(x, lim=5.0):                                # a smooth linear-phase EQ that moves each band toward the reference balance
    diff = np.clip(REF_BANDS - bands(x), -lim, lim); diff[0] = diff[1]; diff[-1] = min(diff[-1], 2.0)
    fc = np.sqrt(np.array(EDGES[:-1]) * np.array(EDGES[1:])); fr = np.concatenate([[0], fc, [SR / 2]]) / (SR / 2); gn = db(np.concatenate([[diff[0]], diff, [diff[-1]]]))
    h = signal.firwin2(8191, fr, gn); y = np.stack([signal.fftconvolve(x[:, c], h)[4095:4095 + len(x)] for c in range(2)], axis=1)
    return y, diff
def set_width(x):
    w = float(np.mean(width(x)[5:11])); gdb = float(np.clip(REF_WIDTH - w, -4.0, 5.0)); mid = x.mean(axis=1, keepdims=True); side = x - mid; hs = hp(side, 250, 2)
    return mid + (side - hs) + hs * db(gdb), w, gdb
def sat4(x, drive):                                      # tanh saturation at four times the sample rate (no aliasing)
    up = signal.resample_poly(x, 4, 1, axis=0); return signal.resample_poly(np.tanh(up * drive) / np.tanh(drive), 1, 4, axis=0)[:len(x)]
def tpk(z): return 20 * np.log10(np.abs(signal.resample_poly(z, 4, 1, axis=0)).max() + 1e-12)
mix = comp(mix, -13, 1.6, 20, 150)
body = slice(0, I(END))
def chain(x):
    pre = x * db(-12.0 - meter.integrated_loudness(x[body]))
    for it in range(6):
        y = limiter(soft_clip(pre, -1.5), -1.2, 2.0, 100); got = meter.integrated_loudness(y[body])
        if abs(got + 9.5) < 0.15: break
        pre = pre * db(-9.5 - got)
    y = sat4(y * db(-9.5 - meter.integrated_loudness(y[body])), 1.3) * 0.89
    y = y * db(TARGET - meter.integrated_loudness(y[body])); pk = np.abs(y).max()
    if pk > 0.89: y = sat4(y / pk, 1.6) * 0.89
    return y
mix, w0, wg = set_width(mix)
for it in range(3):                                      # the saturation shifts the balance a little, so match on the finished signal
    y = chain(mix); _, diff = match_eq(y, 5.0)
    if np.abs(diff[1:12]).max() < 0.5: break
    fc = np.sqrt(np.array(EDGES[:-1]) * np.array(EDGES[1:])); fr = np.concatenate([[0], fc, [SR / 2]]) / (SR / 2); gn = db(np.concatenate([[diff[0]], diff, [diff[-1]]]) * 0.9)
    h = signal.firwin2(8191, fr, gn); mix = np.stack([signal.fftconvolve(mix[:, c], h)[4095:4095 + len(mix)] for c in range(2)], axis=1)
    print('  tone pass %d: band moves (dB) %s' % (it + 1, ' '.join('%+.1f' % v for v in diff)), flush=True)
y = chain(mix)
tp = tpk(y)
if tp > -1.0: y = y * db(-1.0 - tp)
fo = int(6 * SR); y[-fo:] *= np.linspace(1, 0, fo)[:, None] ** 2
write(OUT + '.wav', y, SR)
subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-i', OUT + '.wav', '-b:a', '320k', OUT + '.mp3'], check=True)
np.save('before.npy', before.astype(np.float32)); np.save('bass.npy', bassb.astype(np.float32))

# ---- the numbers ----------------------------------------------------------------------------------------------------------------------------
yb = y[body]; mb = bands(yb); wb = width(yb)
crest = 20 * np.log10(np.abs(yb).max() / np.sqrt((yb ** 2).mean())); corr = np.corrcoef(yb[:, 0], yb[:, 1])[0, 1]
print('length %d:%02d   %.1f LUFS   true peak %.2f dBTP   peak %.2f   clipped samples %d   crest %.1f dB   left/right correlation %.2f' % (
    int(len(y) / SR) // 60, int(len(y) / SR) % 60, meter.integrated_loudness(yb), tpk(y), np.abs(y).max(), int((np.abs(y) > 0.999).sum()), crest, corr))
print('band (Hz)      ' + ' '.join('%6d' % e for e in EDGES[1:-1]))
print('this mix       ' + ' '.join('%6.1f' % v for v in mb[1:])); print('reference mixes' + ' '.join('%6.1f' % v for v in REF_BANDS[1:]) + '   (share of the energy, dB)')
print('width, this    ' + ' '.join('%6.1f' % v for v in wb[1:])); print('width, refs    ' + ' '.join('%6.1f' % v for v in np.mean([r['width'] for r in R], axis=0)[1:]) + '   (side against middle, dB; side gain used %+.1f dB)' % wg)
f, P = signal.welch(bassb[body].mean(axis=1), SR, nperseg=32768); t = P.sum()
print('bass parts: below 75 Hz %.1f%%, 75-200 Hz %.1f%%, above 200 Hz %.1f%%' % tuple(100 * P[(f >= a) & (f < b)].sum() / t for a, b in ((0, 75), (75, 200), (200, 30000))))
f, P = signal.welch(yb.mean(axis=1), SR, nperseg=32768); t = P.sum()
print('whole mix:  below 75 Hz %.1f%%, 75-200 Hz %.1f%%, 200 Hz-2 kHz %.1f%%, above 2 kHz %.1f%%' % tuple(100 * P[(f >= a) & (f < b)].sum() / t for a, b in ((0, 75), (75, 200), (200, 2000), (2000, 30000))))
def chroma(seg):
    X = np.abs(np.fft.rfft(seg * np.hanning(len(seg)))) ** 2; f = np.fft.rfftfreq(len(seg), 1 / SR); c = np.zeros(12)
    k = (f > 100) & (f < 2000); np.add.at(c, np.round(12 * np.log2(f[k] / 440.0) + 9).astype(int) % 12, X[k]); return c / (c.sum() + 1e-12)
m = y.mean(axis=1); row = []
for si in range(NS):
    ct = []; cs = []
    for lb in range(SB):
        root, kind = M['chords'][si * SB + lb]; ch = chroma(m[I((si * SB + lb) * 4):I((si * SB + lb) * 4 + 3.4)])
        ct.append(sum(ch[(root + t) % 12] for t in set(x % 12 for x in M['tones'][kind]))); cs.append(sum(ch[(root + s) % 12] for s in M['scales'][kind]))
    row.append('%2d %-4s %5.1f LUFS  chord notes %2.0f%%  chord scale %2.0f%%' % (si + 1, STY[si], meter.integrated_loudness(y[I(si * SBT):I((si + 1) * SBT)]), 100 * np.mean(ct), 100 * np.mean(cs)))
print('\n'.join(row))
# did each stutter really repeat? the second slice against the first, before and after Woodpecker
SL = {2: 0.125, 3: 1 / 6.0, 4: 0.25, 5: 1 / 3.0, 6: 0.375, 7: 0.5, 10: 1.0}; res = []
after = read('wp_out.wav')[0][:N] / scale
for gl in M['glitch']:
    if 'module' in gl: continue
    n = I(SL[gl['stutter']]); a = I(gl['at'])
    def c(z): u = z[a:a + n].mean(axis=1); v = z[a + n:a + 2 * n].mean(axis=1); return float(np.corrcoef(u, v)[0, 1]) if u.std() > 0 and v.std() > 0 else 0.0
    res.append('%.2f>%.2f' % (c(before), c(after)))
print('stutters (repeat match before > after): ' + ' '.join(res))
print('%d stutters, %d silences, %d tape stops, %d filter wobbles, %d backwards swells' % (len(res), len(M['stops']), len(M['tapes']), len(M['wob']), swells))
