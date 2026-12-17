# Mix for the simpler remakes (from the Gold Sevenths mix): lighter effects that come in as the track grows. A level and a pan per part; every effect is Woodpecker (its modules on each bus and on the master, its factory
# presets for every stutter, roll and stop) or Lyrebird (long stretches of a bus through one of its effects or defects). Drums: the sampled kit.
import json, subprocess, sys, os, numpy as np
sys.path.insert(0, '/tmp/claude-0/-home-user-Qr2/b075f5d3-1189-50cd-89c9-da236638e3e7/scratchpad/tools'); import kick808
exec(open('/tmp/claude-0/-home-user-Qr2/b075f5d3-1189-50cd-89c9-da236638e3e7/scratchpad/wob/fx.py').read())
M = json.load(open('meta.json')); BPM = M['bpm']; STY = M['styles']; NS = len(STY); START = M['starts'] + [M['end']]; EN = M['energy']
def I(beat): return int(round(beat * 60.0 / BPM * SR))
END = M['end']; N = I(END + 14)
B_ = '/tmp/claude-0/-home-user-Qr2/b075f5d3-1189-50cd-89c9-da236638e3e7/scratchpad/build'
STUT = B_ + '/skweepy_stut_check_artefacts/Release/skweepy_stut_check'; LYRE = B_ + '/skweepy_lyre_check_artefacts/Release/skweepy_lyre_check'
OUT = sys.argv[1]
def FR(f): return START[min(NS - 1, int(f * NS))]
os.makedirs('wp', exist_ok=True)

def loud(x):
    a = np.abs(x).max(axis=1); pk = a.max()
    if pk < 1e-6: return -99.0
    act = x[a > max(1e-5, 0.02 * pk)]
    if len(act) < int(0.05 * SR): return -99.0
    reps = int(np.ceil(3.0 * SR / len(act))); return meter.integrated_loudness(np.concatenate([act] * reps) if reps > 1 else act)
def level(x, target): l = loud(x); return (x * db(target - l), target - l) if l > -90 else (x, 0.0)
def smp(name):
    x, r = read('/tmp/claude-0/-home-user-Qr2/b075f5d3-1189-50cd-89c9-da236638e3e7/scratchpad/trap/drums/%s.flac' % name)
    if x.shape[1] == 1: x = np.repeat(x, 2, axis=1)
    return signal.resample_poly(x, SR, r, axis=0) if r != SR else x
def unit(x, cut=None):
    if cut: n = min(len(x), int(cut * SR)); x = x[:n] * np.linspace(1, 0, n)[:, None] ** 2
    h = int(.1 * SR); m = x.mean(axis=1); r = max(np.sqrt((m[i:i + h] ** 2).mean()) for i in range(0, max(1, len(m) - h), max(1, h // 4)))
    return x / (r + 1e-9)
def place(x, hits):
    out = np.zeros((N, 2))
    for bt, gn in hits:
        i = I(bt); k = min(len(x), N - i)
        if k > 0: out[i:i + k] += x[:k] * gn
    return out
def run_tool(tool, x, lines, tag, scale=True):
    s = 0.5 / (np.abs(x).max() + 1e-9) if scale else 1.0
    _sf.write('wp/%s_in.wav' % tag, x * s, SR, subtype='FLOAT')        # float: nothing clips on the way in
    open('wp/%s.score' % tag, 'w').write('\n'.join(lines) + '\n')
    r = subprocess.run([tool, '--process', 'wp/%s_in.wav' % tag, 'wp/%s.score' % tag, 'wp/%s_out.wav' % tag], capture_output=True, text=True, stdin=subprocess.DEVNULL)
    if r.returncode: raise SystemExit('%s failed on %s: %s' % (os.path.basename(tool), tag, r.stdout + r.stderr))
    y = read('wp/%s_out.wav' % tag)[0][:len(x)]; y = np.pad(y, ((0, len(x) - len(y)), (0, 0)))
    os.remove('wp/%s_in.wav' % tag); os.remove('wp/%s_out.wav' % tag)
    return y / s
def woodpecker(x, lines, tag, scale=True): return run_tool(STUT, x, ['bpm %g' % BPM, 'tail 0'] + lines, tag, scale)
def lyrebird(x, preset, tag): return run_tool(LYRE, x, ['bpm %g' % BPM, 'preset "%s"' % preset, 'tail 0'], tag)
def fx_lines(mods, extra=()):
    out = ['param trigger 0', 'param on 1', 'param depth 0', 'param mix 1', 'param stop 0']
    for m, (amt, x) in mods.items(): out += ['param %s_on 1' % m, 'param %s_amt %g' % (m, amt), 'param %s_x %g' % (m, x)]
    return out + list(extra)
def glitch_lines(preset, events):
    out = ['preset %s' % preset, 'param trigger 1', 'param on 1']
    for a, ln in events: out.append('note %.4f %.4f 60' % (a, ln))
    return out
KICKED = tuple(M['kicked'])
def duck_by_section():
    return ['set %.3f duck_on %d' % (START[si] - .05 if si else 0, 1 if STY[si] in KICKED else 0) for si in range(NS)]
def grad(mods, extra=()):
    # each module comes in at its beat and grows with the track's energy: mods = {module: (from beat, amount at energy 0, amount at energy 1, second control)}
    lines, ex = [], []
    for m, (sb, a0, a1, x) in mods.items():
        lines += ['param %s_on %d' % (m, 1 if sb == 0 else 0), 'param %s_amt %g' % (m, a0), 'param %s_x %g' % (m, x)]
        if sb: ex.append('set %.3f %s_on 1' % (sb, m))
        for si in range(NS):
            b0, b1 = max(START[si], sb), START[si + 1]
            if b1 <= b0: continue
            e0 = EN[STY[si - 1]] if si else EN[STY[0]]; e1 = EN[STY[si]]
            ex.append('ramp %.3f %.3f %s_amt %.4f %.4f' % (b0, min(b1, b0 + 4), m, a0 + (a1 - a0) * e0, a0 + (a1 - a0) * e1))
    return fx_lines({}, lines + list(extra) + ex)

# ---- drums ----------------------------------------------------------------------------------------------------------------------------------
D = M['drums']; dr = lambda k: D.get(k, []); KIT = M['kit']
if KIT == 'house': kick = place(unit(smp('bd_haus'), .4), dr('kick')) + 0.35 * place(unit(smp('bd_boom'), .3), dr('kick'))
elif KIT == 'funk': kick = place(unit(smp('bd_tek'), .35), dr('kick')) + 0.4 * place(unit(smp('bd_haus'), .3), dr('kick'))
else: kick = place(unit(smp('bd_boom'), .5), dr('kick')) + 0.5 * place(unit(smp('bd_tek')), dr('kick'))
kick_raw = kick.copy(); kick, PUNCH = kick808.kick_eq(kick, SR); print('kick punch at %.0f Hz' % PUNCH, flush=True)
kick = level(kick, -18.0 if KIT != 'trap' else -16.5)[0]
snare = level(place(unit(smp('drum_snare_hard')), dr('snare')) + 0.5 * place(unit(smp('sn_dolf')), dr('snare')), -18.5)[0] if dr('snare') else 0
ghost = level(place(unit(smp('elec_hi_snare'), .12), dr('ghost')), -25.0)[0] if dr('ghost') else 0
clap = pan(level(place(unit(smp('perc_snap')), dr('clap')), -20.0)[0], -.05) if dr('clap') else 0
hats = pan(level(place(unit(smp('drum_cymbal_closed'), .1), dr('hat')), -22.5)[0], 0.2)
if dr('ohat'): hats = hats + pan(level(place(unit(smp('drum_cymbal_open'), .4), dr('ohat')), -24.5)[0], -0.25)
tick = pan(level(place(unit(smp('elec_tick')), dr('tick')), -26.0)[0], -0.3) if dr('tick') else 0
roll = level(place(unit(smp('elec_snare'), .14), dr('roll')), -22.0)[0] if dr('roll') else 0
crash = level(place(unit(smp('drum_splash_hard')), dr('crash')), -23.0)[0]
subhit = level(kick808.eq808(place(unit(smp('bd_808')), dr('subhit')), SR, PUNCH), -20.0)[0] if dr('subhit') else 0
drums = kick + snare + ghost + clap + hats + tick + roll + crash + subhit
print('drums ready', flush=True)

# ---- the synth parts ------------------------------------------------------------------------------------------------------------------------
TG = {'perc': -19.0, 'drone': -25.0, 'lead': -16.5, 'pad': -21.5, 'keys': -19.5, 'stab': -20.5, 'colour': -23.5, 'bass': -16.0, 'fx': -22.0}
PAN = {'perc': 0.08, 'pad': 0.0, 'keys': -0.12, 'stab': 0.12, 'colour': 0.25}
BUS = {'bass': 'bass', 'lead': 'lead'}
bus = {k: np.zeros((N, 2)) for k in ('bass', 'lead', 'music')}; parts = {}; grp = {}
def put(buf, x, a):
    k = min(len(x), N - a)
    if k > 0: buf[a:a + k] += x[:k]
for fn, info in sorted(M['stems'].items()):
    x, r = read('stems/%s.wav' % fn); assert r == SR
    role = info['role']; si = info['scene']; a = I(START[si]); x = x[:max(0, min(len(x), N - a))]
    x, g = level(x, TG[role])
    if role in PAN: x = pan(x, PAN[role])
    b = BUS.get(role, 'music'); put(bus[b], x, a)
    if role == 'lead': parts.setdefault(si, np.zeros((N, 2))); put(parts[si], x, a)
    grp.setdefault(role, []).append(round(g))
bus['bass'] = kick808.eq808(bus['bass'], SR, PUNCH)
print('%d parts; gain per role (dB): %s' % (len(M['stems']), '  '.join('%s %s' % (k, v) for k, v in sorted(grp.items()))), flush=True)

# ---- the melody on top: per section the lead at least 3 dB over everything else in 500 Hz-4 kHz ---------------------------------------------------
def band(x, a, b):
    f, t, Z = signal.stft(x.mean(axis=1), SR, nperseg=2048, noverlap=1024); m = (f >= a) & (f < b); return (np.abs(Z[m]) ** 2).sum(axis=0) + 1e-12
ride = np.zeros(N); others = bus['music'] + drums
for si in parts:
    a, b = I(START[si]), I(START[si + 1]); el = band(parts[si][a:b], 500, 4000); eo = band(others[a:b], 500, 4000); on = el > 0.05 * el.max()
    if on.sum() < 10: continue
    ride[a:b] = float(np.clip(3.0 - np.median(10 * np.log10(el[on] / eo[on])), -5, 6))
ride = signal.lfilter([0.002], [1, -0.998], ride); bus['lead'] = bus['lead'] * db(ride)[:, None]

# ---- Lyrebird stretches (not the master ones yet) ------------------------------------------------------------------------------------------------
def lyre_span(x, b0, b1, preset, wet, tag):
    a, z = I(b0), min(N, I(b1)); pad = I(4) - I(0)
    lo, hi = max(0, a - pad), min(N, z + pad)
    y = lyrebird(x[lo:hi], preset, tag); y = y * (np.sqrt((x[lo:hi] ** 2).mean()) / (np.sqrt((y ** 2).mean()) + 1e-12))   # same level going in and out
    w = np.zeros(hi - lo); f = min(I(1), (z - a) // 4); w[a - lo:z - lo] = wet
    w[a - lo:a - lo + f] = np.linspace(0, wet, f); w[z - lo - f:z - lo] = np.linspace(wet, 0, f)
    out = x.copy(); out[lo:hi] = x[lo:hi] * (1 - w[:, None]) + y * w[:, None]
    print('  Lyrebird "%s" on the %s, beats %.0f-%.0f, %.0f%% wet' % (preset, tag.split('_')[0], b0, b1, 100 * wet), flush=True)
    return out
for i, (bn, b0, b1, pr, wet) in enumerate(M['lyre']):
    if bn != 'master': bus[bn] = lyre_span(bus[bn], b0, b1, pr, wet, '%s_lyre%d' % (bn, i))

# ---- Woodpecker on the buses: glitches, then effects --------------------------------------------------------------------------------------------
WP = M['wp']
def glitch_bus(x, name):
    for pr in sorted(set(w['preset'] for w in WP if w['bus'] == name)):
        ev = [(w['at'], w['len']) for w in WP if w['bus'] == name and w['preset'] == pr]
        x = woodpecker(x, glitch_lines(pr, ev), '%s_%s' % (name, pr.replace(' ', '_')))
    print('  Woodpecker on the %s: %d moves' % (name, sum(1 for w in WP if w['bus'] == name)), flush=True)
    return x
for k in ('bass', 'lead', 'music'): bus[k] = glitch_bus(bus[k], k)
drums = woodpecker(drums, grad({'hp': (0, .1, .1, 0.0), 'comp': (0, .3, .35, .3), 'reverb': (0, .02, .05, .35)}), 'drums_fx')
bus['bass'] = woodpecker(bus['bass'], grad({'hp': (0, .12, .12, 0.0), 'duck': (0, .45, .45, .3), 'comp': (0, .3, .35, .4), 'sat': (0, .05, .2, .1)}, duck_by_section()), 'bass_fx')
bus['music'] = woodpecker(bus['music'], grad({'hp': (0, .2, .2, 0.0), 'duck': (0, .25, .25, .3), 'reverb': (0, .05, .12, .45), 'delay': (0, .08, .22, .8),
    'spread': (0, .5, .75, .5), 'chorus': (FR(.3), 0, .25, .4), 'phaser': (FR(.55), 0, .3, .55)}, duck_by_section()), 'music_fx')
bus['lead'] = woodpecker(bus['lead'], grad({'hp': (0, .25, .25, 0.0), 'delay': (0, .15, .35, .85), 'reverb': (0, .07, .14, .45), 'chorus': (FR(.5), 0, .25, .5)}), 'lead_fx')
# Lyrebird EQ: a dip in the low mids (where the mud lives) and a lift on top, per bus
def lyre_eq(x, low, mid, midf, q, high, tag):
    return run_tool(LYRE, x, ['bpm %g' % BPM, 'tail 0', 'slot 1 eq', 'knob 1 Low %g' % low, 'knob 1 "Low Freq" 120', 'knob 1 Mid %g' % mid,
                              'knob 1 "Mid Freq" %g' % midf, 'knob 1 "Mid Q" %g' % q, 'knob 1 High %g' % high], tag)
bus['music'] = lyre_eq(bus['music'], 0, -3.5, 300, 0.8, 2.0, 'music_eq')
bus['lead'] = lyre_eq(bus['lead'], 0, -2.0, 350, 0.9, 1.0, 'lead_eq')
bus['bass'] = lyre_eq(bus['bass'], 0, -2.0, 280, 1.0, 0, 'bass_eq')
print('buses through Woodpecker', flush=True)

# ---- the master -----------------------------------------------------------------------------------------------------------------------------
lv = {'drums': -16.0, 'bass': -19.5, 'music': -15.0, 'lead': -14.5}
BUSES = {'drums': level(drums, lv['drums'])[0], **{k: level(bus[k], lv[k])[0] for k in ('bass', 'music', 'lead')}}
mix = sum(BUSES.values())
def _band(x, lo, hi):
    m = x.mean(1); P = np.zeros(4097)
    for i in range(0, len(m) - 8192, 8192 * 4): P += np.abs(np.fft.rfft(m[i:i + 8192] * np.hanning(8192))) ** 2
    f = np.fft.rfftfreq(8192, 1 / SR); return P[(f >= lo) & (f < hi)].sum()
_tot = _band(mix, 20, 20000)
for k, x in BUSES.items(): print('  bus %-6s 20-60 %.1f%%  60-120 %.1f%%  all %.1f%%' % (k, 100 * _band(x, 20, 60) / _tot, 100 * _band(x, 60, 120) / _tot, 100 * _band(x, 20, 20000) / _tot), flush=True)
SG = M['sg']
g = np.zeros(N)
for si in range(NS): g[I(START[si]):min(N, I(START[si + 1]) if si + 1 < NS else N)] = SG[STY[si]]
mix = mix * db(signal.lfilter([0.002], [1, -0.998], g))[:, None]
mix = mix * db(-16.0 - meter.integrated_loudness(mix))
for pr in sorted(set(w['preset'] for w in WP if w['bus'] == 'master'), key=lambda p: min(w['at'] for w in WP if w['preset'] == p and w['bus'] == 'master')):
    ev = [(w['at'], w['len']) for w in WP if w['bus'] == 'master' and w['preset'] == pr]
    mix = woodpecker(mix, glitch_lines(pr, ev), 'master_%s' % pr.replace(' ', '_'))
print('  Woodpecker on the master: %d moves' % sum(1 for w in WP if w['bus'] == 'master'), flush=True)
for i, (bn, b0, b1, pr, wet) in enumerate(M['lyre']):
    if bn == 'master': mix = lyre_span(mix, b0, b1, pr, wet, 'master_lyre%d' % i)
def tp(x): u = signal.resample_poly(x, 4, 1, axis=0); return 20 * np.log10(np.abs(u).max() + 1e-12)
CUT = []                                                   # the stops are a plain mute after the master (below)
np.save('premaster.npy', mix.astype(np.float32))
z = woodpecker(mix, fx_lines({'hp': (0.04, 0.0), 'excite': (0.1, 0.55), 'comp': (0.1, 0.4)}, CUT), 'master', scale=False)
pre = z * db(-16.0 - meter.integrated_loudness(z))
def lyre_limit(x, drive):                                  # Lyrebird's Limiter on the master: ceiling -1.2 dB, DRIVE pushes the mix into it
    return run_tool(LYRE, x, ['bpm %g' % BPM, 'tail 0', 'slot 1 limiter', 'knob 1 Ceiling -1.2', 'knob 1 Release 80', 'knob 1 Drive %.2f' % drive], 'master_lim', scale=False)
lo_, hi_ = 0.0, 24.0
for it in range(9):                                        # find the drive that lands the mix at -10.5 LUFS
    dv = (lo_ + hi_) / 2; y = lyre_limit(pre, dv)
    got = meter.integrated_loudness(y * db(min(0.0, -1.0 - tp(y))))   # measured after the -1 dBTP trim, so the trim costs nothing
    print('  Lyrebird limiter drive %.1f dB: %.1f LUFS' % (dv, got), flush=True)
    if abs(got + 10.5) < 0.2: break
    if got < -10.5: lo_ = dv
    else: hi_ = dv
gate = np.ones(N); fd = int(0.004 * SR)                     # the written silences: everything muted, 4 ms fades
for b0, b1 in M['stops']:
    a, z = I(b0), I(b1); gate[a:z] = 0.0; gate[max(0, a - fd):a] = np.minimum(gate[max(0, a - fd):a], np.linspace(1, 0, a - max(0, a - fd))); gate[z:z + fd] = np.linspace(0, 1, fd)
y = y * gate[:len(y), None]
y = y * db(min(0.0, -1.0 - tp(y)))
write(OUT + '.wav', y, SR)
subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-i', OUT + '.wav', '-b:a', '320k', OUT + '.mp3'], check=True)
L = meter.integrated_loudness(y); rms = np.sqrt((y ** 2).mean())
print('length %d:%02d   %.1f LUFS   true peak %.2f dBTP   crest %.1f dB' % (int(len(y) / SR) // 60, int(len(y) / SR) % 60, L, tp(y), 20 * np.log10(np.abs(y).max() / rms)))
for si in range(NS):
    a, b = I(START[si]), I(START[si + 1]); print('%d %-6s %.1f LUFS  lead ride %+.1f dB' % (si + 1, STY[si], meter.integrated_loudness(y[a:b]), ride[(a + b) // 2]))
