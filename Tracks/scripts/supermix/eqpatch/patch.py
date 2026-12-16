# Applies the 808-vs-kick cheat sheet to each source song of the Super Mix. Writes <script>_eq.py next to the original.
import sys, os
S = '/tmp/claude-0/-home-user-Qr2/b075f5d3-1189-50cd-89c9-da236638e3e7/scratchpad'
IMP = "import sys as _s; _s.path.insert(0, '%s/tools'); import kick808\n" % S
REP = 'kick808.report(%r, _kraw, _braw, kick, %s, SR, kick808.hits_of(_kraw, SR))\n'
P = {
 'cel2/mix.py': [
  ("kick = level(mono_below(hp(place('bd_tek', D['kick']), 65), 200), -13.5)",
   "_kraw = place('bd_tek', D['kick']); _k, PUNCH = kick808.kick_eq(_kraw, SR); kick = level(mono_below(_k, 200), -13.5); print('kick punch %.0f Hz' % PUNCH)"),
  ("if r == 'bass': x = sc(by_scene(mono_below(lp(hp(x, 72, 6), 5000), 200), -15.5), 0.5)",
   "if r == 'bass': x = sc(by_scene(mono_below(lp(kick808.eq808(hp(x, 32, 4), SR, PUNCH), 5000), 200), -15.5), 0.5)"),
  ("m = hp(m, 65)\n", "m = hp(m, 30)\n")],
 'jazz3/mix.py': [
  ("kick = level(mono_below(hp(place('drum_heavy_kick', D['kick']), 60), 200), -14.0)",
   "_kraw = place('drum_heavy_kick', D['kick']); _k, PUNCH = kick808.kick_eq(_kraw, SR); kick = level(mono_below(_k, 200), -14.0); print('kick punch %.0f Hz' % PUNCH)"),
  ("if r == 'bass': x = sc(by_scene(mono_below(lp(hp(x, 72, 6), 5000), 200), -15.0), 0.3)",
   "if r == 'bass': x = sc(by_scene(mono_below(lp(kick808.eq808(hp(x, 32, 4), SR, PUNCH), 5000), 200), -15.0), 0.3)"),
  ("m = hp(m, 62)\n", "m = hp(m, 30)\n")],
 'tipper2/mix_clean.py': [
  ("kick = level(mono_below(hp(place('bd_boom', D['kick']), 80, 6) * 0.45 + hp(place('bd_tek', D['kick']), 90) * 0.6, 200), -17.5)",
   "_kraw = place('bd_boom', D['kick']) * 0.45 + place('bd_tek', D['kick']) * 0.6; _k, PUNCH = kick808.kick_eq(_kraw, SR); kick = level(mono_below(_k, 200), -17.5); print('kick punch %.0f Hz' % PUNCH)"),
  ("if r == 'bass': x = sc(mono_below(lp(hp(x, 78, 8), 4000), 220), 0.45); x = level(x, T[r])",
   "if r == 'bass': x = sc(mono_below(lp(kick808.eq808(hp(x, 32, 4), SR, PUNCH), 4000), 220), 0.45); x = level(x, T[r])"),
  ("m = hp(m, 72, 6)\n", "m = hp(m, 30)\n")],
 'tipper5/mix.py': [
  ("kick = level(mono_below(hp(place('bd_boom', D['kick']), 80, 6) * 0.45 + hp(place('bd_tek', D['kick']), 90) * 0.6, 200), -17.5)",
   "_kraw = place('bd_boom', D['kick']) * 0.45 + place('bd_tek', D['kick']) * 0.6; _k, PUNCH = kick808.kick_eq(_kraw, SR); kick = level(mono_below(_k, 200), -17.5); print('kick punch %.0f Hz' % PUNCH)"),
  ("        x = mono_below(lp(hp(x, 78, 8), 5000), 220)\n", "        x = mono_below(lp(kick808.eq808(hp(x, 32, 4), SR, PUNCH), 5000), 220)\n"),
  ("m = hp(m, 72, 6)\n", "m = hp(m, 30)\n")],
 'sgd/mix.py': [
  ("kick = level(mono_below(hp(place('bd_tek', D['kick']), 80, 6), 200), -15.5)",
   "_kraw = place('bd_tek', D['kick']); _k, PUNCH = kick808.kick_eq(_kraw, SR); kick = level(mono_below(_k, 200), -15.5); print('kick punch %.0f Hz' % PUNCH)"),
  ("sub = mono_below(lp(hp(st('sub'), 66, 6), 200, 4), 300)", "sub = mono_below(lp(hp(st('sub'), 32, 4), 200, 4), 300)"),
  ("b808 = mono_below(lp(hp(st('b808'), 64, 6), 900, 2), 300)", "b808 = mono_below(lp(hp(st('b808'), 32, 4), 900, 2), 300)"),
  ("bass = comp(bass, -20, 3.0, 5, 120)\n", "bass = kick808.eq808(comp(bass, -20, 3.0, 5, 120), SR, PUNCH)\n"),
  ("stft_filter(music, build_hp, 'hp', reso_db=4.0), 42)", "stft_filter(music, build_hp, 'hp', reso_db=4.0), 28)")],
}
for f in ('fus/mix.py', 'fus2/mix.py'):
  P[f] = [
  ("kick = hp(place('bd_tek', D['kick']), 80, 6); kick = level(mono_below(kick + .35 * hp(sat(norm(kick), 6), 150), 200), -15.5)",
   "_kraw = place('bd_tek', D['kick']); _k, PUNCH = kick808.kick_eq(_kraw, SR); kick = level(mono_below(_k, 200), -15.5); print('kick punch %.0f Hz' % PUNCH)"),
  ("drums = sat(drums, 1.4) + crash", "drums = drums + crash"),
  ("x = level(mono_below(lp(hp(sat(norm(x), 2.5), 64, 6), 1200, 2), 300), -16.0)", "x = level(mono_below(lp(hp(sat(norm(x), 2.5), 32, 4), 1200, 2), 300), -16.0)"),
  ("x = level(mono_below(lp(hp(x, 64, 6), 1500, 2), 300), -17.0)", "x = level(mono_below(lp(hp(x, 32, 4), 1500, 2), 300), -17.0)"),
  ("else: x = level(mono_below(lp(hp(x, 66, 6), 200, 4), 300), -17.5)", "else: x = level(mono_below(lp(hp(x, 32, 4), 200, 4), 300), -17.5)"),
  ("bass = sc(level(comp(bus['bass'], -20, 3.0, 5, 120), -16.5), 0.55)", "bass = sc(level(kick808.eq808(comp(bus['bass'], -20, 3.0, 5, 120), SR, PUNCH), -16.5), 0.55)"),
  ("stft_filter(music, build_hp, 'hp', reso_db=4.0), 42)", "stft_filter(music, build_hp, 'hp', reso_db=4.0), 28)")]
P['remix/mix_fl.py'] = [
  ("kick = hp(place('bd_tek', D['kick']), 60, 4) + 0.5 * hp(place('bd_haus', D['kick'], cut=0.18), 90, 2)\nkick = to(mono_below(kick + 0.3 * hp(sat(norm(kick), 5), 150), 200), -17.0)",
   "_kraw = place('bd_tek', D['kick']) + 0.5 * place('bd_haus', D['kick'], cut=0.18); _k, PUNCH = kick808.kick_eq(_kraw, SR)\nkick = to(mono_below(_k, 200), -17.0); print('kick punch %.0f Hz' % PUNCH)"),
  ("drums = sat(drums, 1.3) + crash + boom", "drums = drums + crash + boom"),
  ("boom = to(lp(hp(place('bd_808', D['boom']), 70, 4), 220, 2), -15.0)", "boom = to(lp(kick808.eq808(hp(place('bd_808', D['boom']), 32, 4), SR, PUNCH), 220, 2), -15.0)"),
  ("low = to(mono_below(lp(hp(st('sub'), 62, 4), 260, 4), 400), -15.0)", "low = to(mono_below(lp(hp(st('sub'), 32, 4), 260, 4), 400), -15.0)"),
  ("glide = to(mono_below(hp(st('glide'), 62, 4), 300), -14.5)", "glide = to(mono_below(hp(st('glide'), 32, 4), 300), -14.5)"),
  ("bass = sc(low, 0.65) + sc(mids, 0.3)", "low = kick808.eq808(low, SR, PUNCH); mids = kick808.eq808(mids, SR, PUNCH)\nbass = sc(low, 0.65) + sc(mids, 0.3)"),
  ("hp(wet, 250), 40, 2)", "hp(wet, 250), 28, 2)")]
P['halo/mix.py'] = [
  ("kick = level(mono_below(hp(kick, 65), 200), -13.5)[0]",
   "_kraw = kick; _k, PUNCH = kick808.kick_eq(kick, SR); kick = level(mono_below(_k, 200), -13.5)[0]; print('kick punch %.0f Hz' % PUNCH)"),
  ("softk = level(lp(place(unit(smp('bd_boom'), 55), dr('softkick')), 300, 2), -19.5)[0]",
   "softk = level(lp(kick808.kick_eq(place(unit(smp('bd_boom'), 55), dr('softkick')), SR, PUNCH)[0], 300, 2), -19.5)[0]"),
  ("x = mono_below(lp(hp(x, 72, 6), 5000), 200)", "x = mono_below(lp(kick808.eq808(hp(x, 32, 4), SR, PUNCH), 5000), 200)"),
  ("x = mono_below(lp(hp(x, 62, 4), 420, 2), 500)", "x = mono_below(lp(kick808.eq808(hp(x, 32, 4), SR, PUNCH), 420, 2), 500)"),
  ("mix = hp(mix, 65)", "mix = hp(mix, 30)")]
P['halo3/mix.py'] = [
  ("kick = level(kick, -19.0)[0]", "_kraw = kick; kick, PUNCH = kick808.kick_eq(kick, SR); kick = level(kick, -19.0)[0]; print('kick punch %.0f Hz' % PUNCH)"),
  ("softk = level(place(unit(smp('bd_boom'), .35), dr('softkick')), -22.0)[0]", "softk = level(kick808.kick_eq(place(unit(smp('bd_boom'), .35), dr('softkick')), SR, PUNCH)[0], -22.0)[0]"),
  ("subdrop = level(place(unit(smp('bd_808')), dr('subdrop')), -22.0)[0]", "subdrop = level(kick808.eq808(place(unit(smp('bd_808')), dr('subdrop')), SR, PUNCH), -22.0)[0]"),
  ("drums = woodpecker(drums, fx_lines({'hp': (0.1, 0.0), 'comp': (0.3, 0.3), 'sat': (0.15, 0.0)}), 'drums_fx')",
   "drums = woodpecker(drums, fx_lines({'hp': (0.1, 0.0), 'comp': (0.3, 0.3)}), 'drums_fx')"),
  ("bus['bass'] = woodpecker(bus['bass'], fx_lines({'hp': (0.14, 0.0)}), 'bass_hp2')       # a second pass: the two high-passes together cut 24 dB per octave",
   "bus['bass'] = woodpecker(bus['bass'], fx_lines({'hp': (0.14, 0.0)}), 'bass_hp2')       # a second pass: the two high-passes together cut 24 dB per octave\n_braw = bus['bass'].copy(); bus['bass'] = kick808.eq808(bus['bass'], SR, PUNCH)")]
bad = 0
for f, reps in P.items():
    s = open(os.path.join(S, f)).read()
    for a, b in reps:
        n = s.count(a)
        if n != 1: print('%s: %d matches for %r' % (f, n, a[:70])); bad += 1; continue
        s = s.replace(a, b)
    # the import goes after the first block of imports
    lines = s.split('\n'); k = max(i for i, l in enumerate(lines[:12]) if l.startswith(('import', 'from', 'exec(')))
    lines.insert(k + 1, IMP.rstrip()); s = '\n'.join(lines)
    out = os.path.join(S, f[:-3] + '_eq.py'); open(out, 'w').write(s); print('wrote', out[len(S) + 1:])
print('problems', bad)
