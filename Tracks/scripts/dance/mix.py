# Mix of the four-part dance track, plug-ins only. The mixer here does only what a mixer does: a level and a pan for each part, and level rides
# per section. Every effect is Woodpecker: its modules (sidechain duck, saturate, comp, reverb, delay, spread, limiter) on each bus and on the
# master, and its factory presets for every stutter, roll, stop and glitch. Drums are the sampled kit (the one exception the user allowed).
import json, subprocess, sys, os, numpy as np
sys.path.insert(0, '../tools'); import kick808
exec(open('../wob/fx.py').read())
M = json.load(open('meta.json')); BPM = M['bpm']; SB = M['sb']; STY = M['styles'] + ['outro']; NS = len(M['styles']); SBT = SB * 4
BPM_A = M.get('bpm_a', BPM); HB = M.get('half', 0) * SBT          # the first half runs at BPM_A, from beat HB on at BPM
def I(beat):
    sec = beat * 60.0 / BPM_A if beat < HB else HB * 60.0 / BPM_A + (beat - HB) * 60.0 / BPM
    return int(round(sec * SR))
END = M['end']; N = I(END + 14)
STUT = '/tmp/claude-0/-home-user-Qr2/b075f5d3-1189-50cd-89c9-da236638e3e7/scratchpad/build/skweepy_stut_check_artefacts/Release/skweepy_stut_check'
OUT = sys.argv[1] if len(sys.argv) > 1 else 'Four Part Dance'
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
def wp_run(x, lines, tag, bpm):                          # one Woodpecker pass at one tempo
    write('wp/%s_in.wav' % tag, x, SR); open('wp/%s.score' % tag, 'w').write('\n'.join(['bpm %g' % bpm, 'tail 0'] + lines) + '\n')
    r = subprocess.run([STUT, '--process', 'wp/%s_in.wav' % tag, 'wp/%s.score' % tag, 'wp/%s_out.wav' % tag], capture_output=True, text=True, stdin=subprocess.DEVNULL)
    if r.returncode: raise SystemExit('Woodpecker failed on %s: %s' % (tag, r.stdout + r.stderr))
    y = read('wp/%s_out.wav' % tag)[0][:len(x)]; y = np.pad(y, ((0, len(x) - len(y)), (0, 0)))
    os.remove('wp/%s_in.wav' % tag); os.remove('wp/%s_out.wav' % tag)
    return y
PRE = 4.0                                                 # the second half's pass starts 4 beats early so its reverb and delay are already running
def half_lines(lines, lo, hi, off):                       # the lines for one half: timed lines moved by off; settings from before the half land at its start
    out = []
    for ln in lines:
        w = ln.split()
        if w[0] == 'note':
            a, d = float(w[1]), float(w[2])
            if a >= hi or a + d <= lo: continue
            if a < lo: d -= lo - a; a = lo
            out.append('note %.4f %.4f %s' % (a - off, d, ' '.join(w[3:])))
        elif w[0] == 'set':
            a = float(w[1])
            if a >= hi: continue
            out.append('set %.4f %s' % (max(0.0, a - off), ' '.join(w[2:])))
        elif w[0] == 'ramp':
            a, b = float(w[1]), float(w[2])
            if a >= hi: continue
            if b <= lo: out.append('set 0 %s %s' % (w[3], w[5])); continue
            out.append('ramp %.4f %.4f %s' % (max(0.0, a - off), b - off, ' '.join(w[3:])))
        else: out.append(ln)
    return out
def woodpecker(x, lines, tag, scale=True):               # runs Woodpecker over a signal with a score; the level going in is kept going out
    s = 0.5 / (np.abs(x).max() + 1e-9) if scale else 1.0
    if not HB: return wp_run(x * s, lines, tag, BPM) / s
    cut = I(HB); pre = int(round(PRE * 60.0 / BPM * SR)); xf = int(0.03 * SR)
    a = wp_run(x[:cut + pre] * s, half_lines(lines, -1e9, HB, 0.0), tag + '_a', BPM_A)
    b = wp_run(x[cut - pre:] * s, half_lines(lines, HB, 1e9, HB - PRE), tag + '_b', BPM)
    y = np.zeros_like(x); y[:cut] = a[:cut]; y[cut:] = b[pre:]
    r = np.linspace(0, 1, xf)[:, None]; y[cut:cut + xf] = a[cut:cut + xf] * (1 - r) + b[pre:pre + xf] * r   # 30 ms crossfade at the tempo change
    return y / s
def fx_lines(mods, extra=()):                            # Woodpecker as an effects rack: always on, no repeats, only its modules
    out = ['param trigger 0', 'param on 1', 'param depth 0', 'param mix 1', 'param stop 0']
    for m, (amt, x) in mods.items(): out += ['param %s_on 1' % m, 'param %s_amt %g' % (m, amt), 'param %s_x %g' % (m, x)]
    return out + list(extra)
def glitch_lines(preset, events):                        # one factory preset, played only while its key is held
    out = ['preset %s' % preset, 'param trigger 1', 'param on 1']
    for a, ln in events: out.append('note %.4f %.4f 60' % (a, ln))
    return out
KICKED = ('build', 'drop', 'drop2', 'outro')
Q2, Q3, Q4 = 80.0, 160.0, 256.0
def grow(mods, steps):                                    # modules start at their base settings; steps = {beat: {module: (amount, x) or None for off}}
    lines, extra = [], []
    every = set(mods) | {m for st in steps.values() for m in st}
    for m in every:
        amt, xx = mods[m] if m in mods else next(st[m] for b, st in sorted(steps.items()) if st.get(m))
        lines += ['param %s_on %d' % (m, 1 if m in mods else 0), 'param %s_amt %g' % (m, amt), 'param %s_x %g' % (m, xx)]
    for b, st in sorted(steps.items()):
        for m, v in st.items():
            if v is None: extra.append('set %.3f %s_on 0' % (b, m)); continue
            extra += ['set %.3f %s_on 1' % (b, m), 'set %.3f %s_amt %g' % (b, m, v[0]), 'set %.3f %s_x %g' % (b, m, v[1])]
    return lines, extra
def duck_by_section(amt):                                # the sidechain pump only in the sections with a kick
    out = []
    for si in range(NS + 1):
        on = STY[si] in KICKED; out += ['set %.3f duck_on %d' % (si * SBT - .05 if si else 0, 1 if on else 0)]
    return out

# ---- drums (sampled kit, levels only) ----------------------------------------------------------------------------------------------------
D = M['drums']; dr = lambda k: D.get(k, [])
kick = place(unit(smp('bd_tek')), dr('kick_bd_tek')) + place(unit(smp('bd_haus')), dr('kick_bd_haus'))
kick_raw = kick.copy(); kick, PUNCH = kick808.kick_eq(kick, SR)                 # the 808 vs kick cheat sheet: low cut, punch, mud cut, click
print('kick punch at %.0f Hz' % PUNCH, flush=True)
kick = level(kick, -16.0)[0]                                          # a heavier house kick
snare = sum(place(unit(smp(s)), dr('sn_' + s)) for s in ('elec_snare', 'sn_dolf'))
snare = level(snare, -19.0)[0]
clap = level(place(unit(smp('perc_snap')), dr('clap_perc_snap')), -18.5)[0]
hats = pan(level(place(unit(smp('drum_cymbal_closed'), .12), dr('hat')), -21.0)[0], 0.22) + pan(level(place(unit(smp('drum_cymbal_open'), .35), dr('ohat')), -22.5)[0], -0.25)
tick = pan(level(place(unit(smp('elec_tick')), dr('tick')), -25.0)[0], -0.3)
snap = pan(level(place(unit(smp('perc_snap2')), dr('snap')), -24.0)[0], 0.12)
softk = level(kick808.kick_eq(place(unit(smp('bd_boom'), .35), dr('softkick')), SR, PUNCH)[0], -21.0)[0]
ghost = pan(level(place(unit(smp('elec_hi_snare'), .1), dr('ghost')), -30.0)[0], 0.25)
roll = level(place(unit(smp('elec_snare'), .14), dr('roll')) + 0.6 * place(unit(smp('elec_hi_snare'), .1), dr('roll')), -23.0)[0]
crash = level(place(unit(smp('drum_splash_hard')), dr('crash')), -23.0)[0]
subdrop = level(kick808.eq808(place(unit(smp('bd_808')), dr('subdrop')), SR, PUNCH), -22.0)[0]
drums = kick + snare + clap + hats + tick + snap + softk + ghost + roll + crash + subdrop
print('drums ready', flush=True)

# ---- the synth parts: a level and a pan each, into four buses ---------------------------------------------------------------------------------
TG = {'subd': -18.0, 'growl': -15.0, 'stab': {'build': -20.0, 'drop': -20.5, 'drop2': -21.0}, 'arp': {'intro': -20.0, 'outro': -20.5, 'drop2': -24.0},
      'bell': -22.0, 'twinkle': -26.0, 'vox': -18.0, 'double': -21.0, 'fx': -22.0, 'pad': {'intro': -20.0, 'break': -20.0, 'break2': -20.0, 'outro': -21.0},
      'keys': {'break': -19.0, 'break2': -19.5, 'outro': -19.5}, 'lead': -17.5,
      'organ': {'intro': -24.0, 'break': -24.0, 'outro': -23.5}, 'pan': -28.0, 'wood': -29.0, 'ubell': -29.0, 'grit': -25.0, 'ugrowl': -26.0,
      'bass': {'intro': -18.0, 'build': -17.5, 'drop': -15.0, 'break': -18.5, 'break2': -18.5, 'outro': -18.5}}
PAN = {'organ': -0.1, 'pan': 0.3, 'wood': -0.35, 'ubell': 0.2, 'pad': 0.0, 'keys': -0.15, 'stab': 0.12, 'arp': 0.28, 'bell': -0.25, 'twinkle': -0.3, 'double': 0.15, 'fx': 0.0}
BUS = {'bass': 'bass', 'subd': 'bass', 'growl': 'bass', 'grit': 'bass', 'ugrowl': 'bass', 'lead': 'lead', 'vox': 'lead', 'double': 'lead'}
bus = {k: np.zeros((N, 2)) for k in ('bass', 'lead', 'music')}; parts = {}; grp = {}
def put(buf, x, a, g=1.0):
    k = min(len(x), N - a)
    if k > 0: buf[a:a + k] += x[:k] * g
for fn, info in sorted(M['stems'].items()):
    x, r = read('stems/%s.wav' % fn); assert r == SR
    role = info['role']; si = info['scene']; sty = STY[si]; a = I(si * SBT); x = x[:max(0, min(len(x), N - a))]
    tg = TG[role]; tg = tg[sty] if isinstance(tg, dict) else tg
    x, g = level(x, tg)
    if role in PAN: x = pan(x, PAN[role] * (-1 if (si % 2 and role in ('arp', 'bell', 'twinkle')) else 1))
    b = BUS.get(role, 'music'); put(bus[b], x, a)
    if role in ('lead', 'vox'): parts.setdefault(si, np.zeros((N, 2))); put(parts[si], x, a)
    grp.setdefault(role, []).append(g)
bass_raw = bus['bass'].copy(); bus['bass'] = kick808.eq808(bus['bass'], SR, PUNCH)
HITS = kick808.hits_of(kick_raw, SR); kick808.report('Four Part Dance', level(kick_raw, -16.0)[0], bass_raw, kick, bus['bass'], SR, HITS)
print('%d parts placed; gain needed per role (dB, median): ' % len(M['stems']) + '  '.join('%s %+.0f' % (k, np.median(v)) for k, v in sorted(grp.items())), flush=True)

# ---- the melody stays on top: per section, the lead at least 3.5 dB over the rest in 500 Hz-4 kHz while it plays (a level ride) ---------------
def band(x, a, b):
    f, t, Z = signal.stft(x.mean(axis=1), SR, nperseg=2048, noverlap=1024); m = (f >= a) & (f < b); return (np.abs(Z[m]) ** 2).sum(axis=0) + 1e-12
ride = np.zeros(N)
others = bus['music'] + drums
for si in range(NS):
    a, b = I(si * SBT), I((si + 1) * SBT)
    if si not in parts: continue
    el = band(parts[si][a:b], 500, 4000); eo = band(others[a:b], 500, 4000); on = el > 0.05 * el.max()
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
bus['lead'] = glitch_bus(bus['lead'], 'lead')
bus['music'] = glitch_bus(bus['music'], 'music')
# Woodpecker's HI PASS takes out the rumble under the notes (cutoff 20 Hz x 200^amount: .1 = 34 Hz, .15 = 44 Hz, .2 = 58 Hz); EXCITE adds top above 4.6 kHz
drums = woodpecker(drums, fx_lines({'hp': (0.1, 0.0), 'comp': (0.3, 0.3)}), 'drums_fx')      # no saturation on the drums
def grad(mods, extra=()):
    # every module comes in at its bar and grows slowly to the end: mods = {module: (from bar, amount then, amount at the end, second control)}
    lines, ex = [], []
    for m, (bar, a0, a1, x) in mods.items():
        sb = bar * 4.0; v = lambda b: a0 + (a1 - a0) * max(0.0, min(1.0, (b - sb) / (END - sb))) ** 1.5
        lines += ['param %s_on %d' % (m, 1 if bar == 0 else 0), 'param %s_amt %g' % (m, a0), 'param %s_x %g' % (m, x)]
        if bar: ex.append('set %.3f %s_on 1' % (sb, m))
        for si in range(NS + 1):
            b0, b1 = max(si * SBT, sb), (si + 1) * SBT
            if b1 > b0 and a1 != a0: ex.append('ramp %.3f %.3f %s_amt %.4f %.4f' % (b0, b1, m, v(b0), v(b1)))
    return fx_lines({}, lines + list(extra) + ex)
# all of Woodpecker's tools, each slowly turned up towards the end (never saturation, distortion or crushing on the drums)
drums = woodpecker(drums, grad({'hp': (0, .1, .1, 0.0), 'comp': (0, .3, .3, .3), 'deess': (0, .2, .35, .5), 'spread': (40, 0, .25, .5), 'reverb': (64, 0, .12, .4), 'phaser': (72, 0, .18, .4)}), 'drums_fx')
bus['bass'] = woodpecker(bus['bass'], grad({'hp': (0, .12, .12, 0.0), 'duck': (0, .45, .45, .3), 'comp': (0, .3, .3, .4), 'sat': (0, .15, .4, .1), 'lp': (0, .05, .12, .2),
    'tape': (16, .05, .3, .4), 'phaser': (48, 0, .3, .5), 'crush': (52, 0, .15, .4), 'dist': (64, 0, .15, .2), 'lofi': (72, 0, .15, .3)}, duck_by_section(0.45)), 'bass_fx')
bus['music'] = woodpecker(bus['music'], grad({'hp': (0, .2, .2, 0.0), 'excite': (0, .2, .3, .5), 'duck': (0, .25, .25, .3), 'reverb': (0, .2, .5, .55), 'delay': (0, .1, .35, .8),
    'spread': (0, .3, .65, .5), 'chorus': (16, 0, .3, .4), 'tape': (24, 0, .3, .4), 'phaser': (32, 0, .45, .55), 'vinyl': (40, 0, .25, .4), 'flanger': (48, 0, .4, .6),
    'vib': (56, 0, .2, .3), 'trem': (68, 0, .25, .5), 'lofi': (76, 0, .2, .3), 'crush': (80, 0, .1, .4)}, duck_by_section(0.25)), 'music_fx')
bus['lead'] = woodpecker(bus['lead'], grad({'hp': (0, .25, .25, 0.0), 'excite': (0, .15, .25, .6), 'delay': (0, .2, .45, .85), 'reverb': (0, .2, .45, .5),
    'chorus': (24, 0, .3, .5), 'flanger': (40, 0, .45, .6), 'phaser': (56, 0, .4, .6), 'vib': (64, 0, .25, .5), 'sat': (72, 0, .2, .1), 'trem': (80, 0, .2, .5), 'phone': (82, 0, .25, .5)}), 'lead_fx')
print('buses through Woodpecker', flush=True)

# ---- the master: buses at their levels, section levels, then Woodpecker's glitch presets, then its comp and limiter ----------------------------
lv = {'drums': -15.5, 'bass': -15.5, 'music': -15.0, 'lead': -15.5}           # heavier bass and beat
if os.path.exists('offsets.json'): lv = {k: v + json.load(open('offsets.json')).get(k, 0.0) for k, v in lv.items()}; print('bus offsets', json.load(open('offsets.json')))
for k, x in (('drums', drums),) + tuple(bus.items()): print('%s %.1f LUFS' % (k, meter.integrated_loudness(x)), end='   ')
print(flush=True)
BUSES = {'drums': level(drums, lv['drums'])[0], **{k: level(bus[k], lv[k])[0] for k in ('bass', 'music', 'lead')}}
for k, v in BUSES.items(): np.save('bus_%s.npy' % k, v.astype(np.float32))
mix = sum(BUSES.values())
g = np.zeros(N)
for si in range(NS + 1): g[I(si * SBT):min(N, I((si + 1) * SBT))] = {'intro': -6.5, 'build': -4.0, 'drop': 0.0, 'break': -9.0, 'break2': -8.0, 'drop2': 0.0, 'outro': -8.0}[STY[si]]
mix = mix * db(signal.lfilter([0.002], [1, -0.998], g))[:, None]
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
for lim, cmp in ((0.45, 0.1),):          # measured: drops about 6 dB over the intro, crest 11 dB                            # Woodpecker's comp and limiter on the master; the amount picked by measuring
    y = woodpecker(mix, fx_lines({'hp': (0.04, 0.0), 'excite': (0.1, 0.55), 'comp': (cmp, 0.4), 'limit': (lim, 0.4)}, CUT), 'master', scale=False)[:N]; fade = -1.0 - tp(y); y = y * db(min(0.0, fade))
    L_ = meter.integrated_loudness(y); cr = 20 * np.log10(np.abs(y).max() / np.sqrt((y ** 2).mean()))
    print('  master comp %.2f, limiter %.2f: %.1f LUFS at -1 dBTP, crest %.1f dB' % (cmp, lim, L_, cr), flush=True)
    if cr >= 7.8 and (best is None or L_ > best[0]): best = (L_, lim, y)
    if best is None: best = (L_, lim, y)
y = best[2]; print('  using limiter %.2f' % best[1])
y = woodpecker(y, fx_lines({}, CUT), 'cut2')
write(OUT + '.wav', y, SR)
subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-i', OUT + '.wav', '-b:a', '320k', OUT + '.mp3'], check=True)

# ---- report ----------------------------------------------------------------------------------------------------------------------------------
L = meter.integrated_loudness(y); rms = np.sqrt((y ** 2).mean()); corr = np.corrcoef(y[:, 0], y[:, 1])[0, 1]
print('length %d:%02d   %.1f LUFS   true peak %.2f dBTP   peak %.2f   clipped samples %d   crest %.1f dB   left/right correlation %.2f' % (
    int(len(y) / SR) // 60, int(len(y) / SR) % 60, L, tp(y), np.abs(y).max(), int((np.abs(y) >= 0.999).sum()), 20 * np.log10(np.abs(y).max() / rms), corr))
bb = bus['bass'].mean(axis=1); X = np.abs(np.fft.rfft(bb)) ** 2; fr = np.fft.rfftfreq(len(bb), 1 / SR); tot = X[fr < 8000].sum()
print('bass bus: below 75 Hz %.0f%%, 75-200 Hz %.0f%%, above 200 Hz %.0f%%' % (100 * X[fr < 75].sum() / tot, 100 * X[(fr >= 75) & (fr < 200)].sum() / tot, 100 * X[(fr >= 200) & (fr < 8000)].sum() / tot))
for si in range(NS):
    a, b = I(si * SBT), I((si + 1) * SBT); seg = y[a:b]; bs = bus['bass'][a:b].mean(axis=1); Xb = np.abs(np.fft.rfft(bs)) ** 2; fb = np.fft.rfftfreq(len(bs), 1 / SR); tb = Xb[fb < 8000].sum() + 1e-12
    print('%2d %-4s %.1f LUFS   bass below 75 Hz %2.0f%%  75-200 %2.0f%%   lead ride %+.1f dB' % (si + 1, STY[si], meter.integrated_loudness(seg), 100 * Xb[fb < 75].sum() / tb,
                                                                       100 * Xb[(fb >= 75) & (fb < 200)].sum() / tb, ride[(a + b) // 2]))
gl = sum(1 for w in WP if w['bus'] == 'master')
print('%d Woodpecker moves on the master, %d on the bass, %d on the lead; %d different factory presets' % (gl, sum(1 for w in WP if w['bus'] == 'bass'), sum(1 for w in WP if w['bus'] == 'lead'),
                                                                                                       len(set(w['preset'] for w in WP))))
