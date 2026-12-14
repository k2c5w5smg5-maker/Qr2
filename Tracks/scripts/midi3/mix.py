# Mix of the user's MIDI track, re-voiced: plug-ins only, sampled drums, every effect, glitch and stop by Woodpecker. Levels and pans only otherwise.
import json, subprocess, sys, os, numpy as np
exec(open('../wob/fx.py').read())
M = json.load(open('meta.json')); BPM = M['bpm']; WIN = M['wins']; NS = len(WIN)
WB = [((a - 1) * 4.0, z * 4.0) for a, z in WIN]; M['wp'] = M['glitch']
I = lambda beat: int(round(beat * 60.0 / BPM * SR))
END = M['end']; N = I(END + 14)
STUT = '/tmp/claude-0/-home-user-Qr2/b075f5d3-1189-50cd-89c9-da236638e3e7/scratchpad/build/skweepy_stut_check_artefacts/Release/skweepy_stut_check'
OUT = sys.argv[1] if len(sys.argv) > 1 else 'Your MIDI Track - Skweep Lead'
TARGET = float(sys.argv[2]) if len(sys.argv) > 2 else -9.0
os.makedirs('wp', exist_ok=True)

def loud(x):                                             # loudness of the sounding part of a signal, however short
    a = np.abs(x).max(axis=1); pk = a.max()
    if pk < 1e-6: return -99.0
    act = x[a > max(1e-5, 0.02 * pk)]
    if len(act) < int(0.05 * SR): return -99.0
    reps = int(np.ceil(3.0 * SR / len(act))); return meter.integrated_loudness(np.concatenate([act] * reps) if reps > 1 else act)
def level(x, target): l = loud(x); return (x * db(target - l), target - l) if l > -90 else (x, 0.0)
def smp(name):
    x, r = read('../trap/drums/%s.flac' % name)
    if x.shape[1] == 1: x = np.repeat(x, 2, axis=1)
    return signal.resample_poly(x, SR, r, axis=0) if r != SR else x
def unit(x, cut=None):                                   # a drum sample at a standard level (its loudest tenth of a second at RMS 1), optionally shortened
    if cut: n = min(len(x), int(cut * SR)); x = x[:n] * np.linspace(1, 0, n)[:, None] ** 2
    h = int(.1 * SR); m = x.mean(axis=1); r = max(np.sqrt((m[i:i + h] ** 2).mean()) for i in range(0, max(1, len(m) - h), max(1, h // 4)))
    return x / (r + 1e-9)
def place(x, hits):
    out = np.zeros((N, 2))
    for bt, gn in hits:
        i = I(bt); k = min(len(x), N - i)
        if k > 0: out[i:i + k] += x[:k] * gn
    return out
def woodpecker(x, lines, tag):                           # runs Woodpecker over a signal with a score; the level going in is kept going out
    pk = np.abs(x).max() + 1e-9; s = 0.5 / pk
    write('wp/%s_in.wav' % tag, x * s, SR); open('wp/%s.score' % tag, 'w').write('\n'.join(['bpm %g' % BPM, 'tail 0'] + lines) + '\n')
    r = subprocess.run([STUT, '--process', 'wp/%s_in.wav' % tag, 'wp/%s.score' % tag, 'wp/%s_out.wav' % tag], capture_output=True, text=True, stdin=subprocess.DEVNULL)
    if r.returncode: raise SystemExit('Woodpecker failed on %s: %s' % (tag, r.stdout + r.stderr))
    y = read('wp/%s_out.wav' % tag)[0][:len(x)]; y = np.pad(y, ((0, len(x) - len(y)), (0, 0)))
    os.remove('wp/%s_in.wav' % tag); os.remove('wp/%s_out.wav' % tag)
    return y / s
def fx_lines(mods, extra=()):                            # Woodpecker as an effects rack: always on, no repeats, only its modules
    out = ['param trigger 0', 'param on 1', 'param depth 0', 'param mix 1', 'param stop 0']
    for m, (amt, x) in mods.items(): out += ['param %s_on 1' % m, 'param %s_amt %g' % (m, amt), 'param %s_x %g' % (m, x)]
    return out + list(extra)
def glitch_lines(preset, events):                        # one factory preset, played only while its key is held
    out = ['preset %s' % preset, 'param trigger 1', 'param on 1']
    for a, ln in events: out.append('note %.4f %.4f 60' % (a, ln))
    return out
def duck_by_section(amt): return []

# ---- drums (sampled kit, levels only) ----------------------------------------------------------------------------------------------------
D = M['drums']; dr = lambda k: D.get(k, [])
kick = level(place(unit(smp('bd_tek')), dr('kick_bd_tek')) + place(unit(smp('bd_haus')), dr('kick_bd_haus')), -18.5)[0]
snare = level(place(unit(smp('sn_dolf')), dr('sn_drum_snare_hard')) + place(unit(smp('elec_hi_snare')), dr('sn_elec_snare')), -16.0)[0]     # v13: clean snares (the old two were clipped recordings)
hats = pan(level(place(unit(smp('drum_cymbal_closed'), .12), dr('hat')), -22.0)[0], 0.22) + pan(level(place(unit(smp('drum_cymbal_closed'), .05), dr('phat')), -27.0)[0], 0.3)
ride = pan(level(place(unit(smp('drum_cymbal_open'), .45), dr('ride')), -25.0)[0], -0.3)
crash = pan(level(place(unit(smp('drum_splash_hard')), dr('crash')), -23.0)[0], 0.15)
def faster(x, r): return signal.resample_poly(x, 100, int(round(100 * r)), axis=0)       # a sample played r times as fast (and as high)
toms = pan(place(unit(faster(smp('bd_boom'), 1.45), .45), dr('tom41')), -0.25) + pan(place(unit(faster(smp('bd_boom'), 1.85), .4), dr('tom45')), 0.05)
toms = level(toms, -21.0)[0]
drums = kick + snare + hats + ride + crash + toms
print('drums ready', flush=True)

# ---- the synth parts: a level and a pan each, into four buses ---------------------------------------------------------------------------------
TG = {'organ': -24.5, 'lead': -14.5, 'gtr': -20.5, 'gsolo': -16.5, 'keys': -19.0, 'stab': -20.0, 'pad': -23.5, 'bass': -17.5, 'tom': -21.0}
PAN = {'organ': 0.0, 'pad': 0.0, 'keys': -0.2, 'stab': 0.12, 'gtr': 0.3, 'gsolo': 0.1, 'tom': -0.15}
BUS = {'bass': 'bass', 'lead': 'lead', 'tom': 'drums'}; drumsyn = np.zeros((N, 2))
bus = {k: np.zeros((N, 2)) for k in ('bass', 'lead', 'music')}; parts = {}; grp = {}; leadraw = np.zeros((N, 2))
def put(buf, x, a, g=1.0):
    k = min(len(x), N - a)
    if k > 0: buf[a:a + k] += x[:k] * g
for fn, info in sorted(M['stems'].items()):
    x, r = read('stems/%s.wav' % fn); assert r == SR
    role = info['role']; si = info['scene']; a = I(info['start']); x = x[:max(0, min(len(x), N - a))]
    tg = TG[role] - (2.5 if role == 'organ' and info['tool'] == 'kiwi' else 0)
    x, g = level(x, tg)
    if role in PAN: x = pan(x, PAN[role])
    b = BUS.get(role, 'music')
    if b == 'drums': put(drumsyn, x, a)
    else: put(bus[b], x, a)
    if role == 'lead': put(leadraw, x, a)
    grp.setdefault(role, []).append(g)
print('%d parts placed; gain needed per role (dB, median): ' % len(M['stems']) + '  '.join('%s %+.0f' % (k, np.median(v)) for k, v in sorted(grp.items())), flush=True)

# ---- the melody stays on top: per section, the lead at least 3.5 dB over the rest in 500 Hz-4 kHz while it plays (a level ride) ---------------
def band(x, a, b):
    f, t, Z = signal.stft(x.mean(axis=1), SR, nperseg=2048, noverlap=1024); m = (f >= a) & (f < b); return (np.abs(Z[m]) ** 2).sum(axis=0) + 1e-12
ride = np.zeros(N)
others = bus['music'] + drums
drums = drums + drumsyn
for si in range(NS):
    a, b = I(WB[si][0]), I(WB[si][1])
    el = band(leadraw[a:b], 500, 4000); eo = band(others[a:b], 500, 4000); on = el > 0.05 * el.max()
    if on.sum() < 10: continue
    over = np.median(10 * np.log10(el[on] / eo[on])); need = float(np.clip(3.5 - over, -2, 6))
    ride[a:b] = need
ride = signal.lfilter([0.002], [1, -0.998], ride)
bus['lead'] = bus['lead'] * db(ride)[:, None]

# ---- Woodpecker on the bass and lead buses: their own glitches first, then their effects ------------------------------------------------------
WP = M['wp']
def glitch_bus(x, name):
    for pr in sorted(set(w['preset'] for w in WP if w['bus'] == name)):
        ev = [(w['at'], w['len']) for w in WP if w['bus'] == name and w['preset'] == pr]
        x0 = x; x = woodpecker(x, glitch_lines(pr, ev), '%s_%s' % (name, pr.replace(' ', '_')))
        sim = []
        for at, ln in ev:
            u, v = x0[I(at):I(at + ln)].mean(axis=1), x[I(at):I(at + ln)].mean(axis=1)
            sim.append(np.dot(u, v) / (np.linalg.norm(u) * np.linalg.norm(v) + 1e-9) if np.abs(u).max() > 1e-4 else float('nan'))
        print('  Woodpecker "%s" on the %s: %d moves, similarity to the untouched sound %s' % (pr, name, len(ev), ' '.join('%.2f' % q for q in sim)), flush=True)
    return x
bus['bass'] = glitch_bus(bus['bass'], 'bass')
# granular swells on the backing instruments: Woodpecker's Granular Smear held through each swell, its mix ramped slowly from nothing up and back to nothing
GR = M.get('grain', [])
if GR:
    dry = bus['music'].copy(); ln = ['preset Granular Smear', 'param trigger 1', 'param on 1', 'param mix 0']
    for b0, bp, b1, pk in GR:
        a, p, z = (b0 - 1) * 4.0, (bp - 1) * 4.0, (b1 - 1) * 4.0
        ln += ['set %.3f mix 0' % a, 'ramp %.3f %.3f mix 0 %g' % (a, p, pk), 'ramp %.3f %.3f mix %g 0' % (p, z, pk), 'note %.4f %.4f 60' % (a, z - a)]
    bus['music'] = woodpecker(bus['music'], ln, 'music_grain')
    def simbar(bar):
        u, v = dry[I((bar - 1) * 4):I(bar * 4)].mean(axis=1), bus['music'][I((bar - 1) * 4):I(bar * 4)].mean(axis=1)
        return np.dot(u, v) / (np.linalg.norm(u) * np.linalg.norm(v) + 1e-9)
    for b0, bp, b1, pk in GR: print('  granular swell bars %d-%d: likeness to the dry backing, bar by bar: %s' % (b0, b1 - 1, ' '.join('%.2f' % simbar(b) for b in range(b0, b1))), flush=True)
    print('  outside the swells (bars 1-17 and 85 on): %.3f  %.3f' % (min(simbar(b) for b in range(2, 18)), min(simbar(b) for b in range(85, 112))), flush=True)
bus['lead'] = glitch_bus(bus['lead'], 'lead')
# Woodpecker's HI PASS takes out the rumble under the notes (cutoff 20 Hz x 200^amount: .1 = 34 Hz, .15 = 44 Hz, .2 = 58 Hz); EXCITE adds top above 4.6 kHz
drums = woodpecker(drums, fx_lines({'hp': (0.1, 0.0), 'comp': (0.3, 0.3)}), 'drums_fx')     # v13: no saturation on the drums
bus['bass'] = woodpecker(bus['bass'], fx_lines({'hp': (0.15, 0.0), 'duck': (0.2, 0.3), 'comp': (0.2, 0.4)}, duck_by_section(0.45)), 'bass_fx')
bus['bass'] = woodpecker(bus['bass'], fx_lines({'hp': (0.14, 0.0)}), 'bass_hp2')       # a second pass: the two high-passes together cut 24 dB per octave
bus['music'] = woodpecker(bus['music'], fx_lines({'hp': (0.38, 0.0), 'excite': (0.2, 0.5), 'spread': (0.4, 0.5)}, duck_by_section(0.25)), 'music_fx')
bus['lead'] = woodpecker(bus['lead'], fx_lines({'hp': (0.25, 0.0)}), 'lead_fx')     # v15: no exciter on the lead (it adds grit)          # dry: the lead's own small delay and reverb only
print('buses through Woodpecker', flush=True)

# ---- the master: buses at their levels, section levels, then Woodpecker's glitch presets, then its comp and limiter ----------------------------
lv = {'drums': -17.0, 'bass': -17.0, 'music': -17.0, 'lead': -14.5}
if os.path.exists('offsets.json'): lv = {k: v + json.load(open('offsets.json')).get(k, 0.0) for k, v in lv.items()}; print('bus offsets', json.load(open('offsets.json')))
for k, x in (('drums', drums),) + tuple(bus.items()): print('%s %.1f LUFS' % (k, meter.integrated_loudness(x)), end='   ')
print(flush=True)
BUSES = {'drums': level(drums, lv['drums'])[0], **{k: level(bus[k], lv[k])[0] for k in ('bass', 'music', 'lead')}}
for k, v in BUSES.items(): np.save('bus_%s.npy' % k, v.astype(np.float32))
mix = sum(BUSES.values())
mix = mix * db(-16.0 - meter.integrated_loudness(mix))
before = mix.copy()
for pr in sorted(set(w['preset'] for w in WP if w['bus'] == 'master'), key=lambda p: min(w['at'] for w in WP if w['preset'] == p and w['bus'] == 'master')):
    ev = [(w['at'], w['len']) for w in WP if w['bus'] == 'master' and w['preset'] == pr]
    mix = woodpecker(mix, glitch_lines(pr, ev), 'master_%s' % pr.replace(' ', '_'))
    print('  Woodpecker "%s" on the master: %d moves' % (pr, len(ev)), flush=True)
np.save('before.npy', before.astype(np.float32)); np.save('glitched.npy', mix.astype(np.float32))
def tp(x): u = signal.resample_poly(x, 4, 1, axis=0); return 20 * np.log10(np.abs(u).max() + 1e-12)
best = None
# the written silences (stops): Woodpecker's output volume drops 24 dB for each one, in this pass and again in a second pass (48 dB in all)
CUT = []
for b0, b1 in M['stops']: CUT += ['set %.3f volume -24' % b0, 'set %.3f volume 0' % (b1 - 0.04)]
for lim in (0.7, 0.85, 1.0):                            # Woodpecker's comp and limiter on the master; the amount picked by measuring
    write('wp/master_in.wav', mix, SR)
    open('wp/master.score', 'w').write('\n'.join(['bpm %g' % BPM, 'tail 0'] + fx_lines({'hp': (0.04, 0.0), 'excite': (0.1, 0.55), 'comp': (0.1, 0.4), 'limit': (lim, 0.4)}, CUT)) + '\n')
    r = subprocess.run([STUT, '--process', 'wp/master_in.wav', 'wp/master.score', 'wp/master_out.wav'], capture_output=True, text=True, stdin=subprocess.DEVNULL)
    if r.returncode: raise SystemExit(r.stdout + r.stderr)
    y = read('wp/master_out.wav')[0][:N]; fade = -1.0 - tp(y); y = y * db(min(0.0, fade))
    L_ = meter.integrated_loudness(y); cr = 20 * np.log10(np.abs(y).max() / np.sqrt((y ** 2).mean()))
    print('  master limiter %.2f: %.1f LUFS at -1 dBTP, crest %.1f dB' % (lim, L_, cr), flush=True)
    if cr >= 8.5 and (best is None or L_ > best[0]): best = (L_, lim, y)
    if best is None: best = (L_, lim, y)
os.remove('wp/master_in.wav'); os.remove('wp/master_out.wav')
y = best[2]; print('  using limiter %.2f' % best[1])
FO0, FO1 = I(END - 22.0), I(END + 2.0)                    # the fade out: the last five and a half bars, down to nothing
y = y[:FO1].copy(); y[FO0:] *= (0.5 + 0.5 * np.cos(np.pi * np.linspace(0, 1, FO1 - FO0)))[:, None] ** 1.3; N = len(y)
y = woodpecker(y, fx_lines({}, CUT), 'cut2'); y = y * db(min(-9.4 - meter.integrated_loudness(y), -1.0 - tp(y)))     # the level the user chose for the super mix
write(OUT + '.wav', y, SR)
subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-i', OUT + '.wav', '-b:a', '320k', OUT + '.mp3'], check=True)

# ---- report ----------------------------------------------------------------------------------------------------------------------------------
L = meter.integrated_loudness(y); rms = np.sqrt((y ** 2).mean()); corr = np.corrcoef(y[:, 0], y[:, 1])[0, 1]
print('length %d:%02d   %.1f LUFS   true peak %.2f dBTP   peak %.2f   clipped samples %d   crest %.1f dB   left/right correlation %.2f' % (
    int(len(y) / SR) // 60, int(len(y) / SR) % 60, L, tp(y), np.abs(y).max(), int((np.abs(y) >= 0.999).sum()), 20 * np.log10(np.abs(y).max() / rms), corr))
bb = bus['bass'].mean(axis=1); X = np.abs(np.fft.rfft(bb)) ** 2; fr = np.fft.rfftfreq(len(bb), 1 / SR); tot = X[fr < 8000].sum()
print('bass bus: below 75 Hz %.0f%%, 75-200 Hz %.0f%%, above 200 Hz %.0f%%' % (100 * X[fr < 75].sum() / tot, 100 * X[(fr >= 75) & (fr < 200)].sum() / tot, 100 * X[(fr >= 200) & (fr < 8000)].sum() / tot))
for si in range(NS):
    a, b = I(WB[si][0]), I(WB[si][1]); print('bars %3d-%3d  %.1f LUFS   lead ride %+.1f dB' % (WIN[si][0], WIN[si][1], meter.integrated_loudness(y[a:b]), ride[(a + b) // 2]))
gl = sum(1 for w in WP if w['bus'] == 'master')
print('%d Woodpecker moves on the master, %d on the bass, %d on the lead; %d different factory presets' % (gl, sum(1 for w in WP if w['bus'] == 'bass'), sum(1 for w in WP if w['bus'] == 'lead'),
                                                                                                       len(set(w['preset'] for w in WP))))
