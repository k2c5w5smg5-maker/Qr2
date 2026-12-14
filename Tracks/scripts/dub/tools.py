import json, sys, collections
SECS = {'A1': 8, 'A2': 8, 'B1': 16, 'C1': 8, 'D': 16, 'A3': 8}
SCALE = {5, 7, 8, 10, 0, 1, 3}; COLOUR = {4, 6, 11}
RANGE = {'lead': (60, 91), 'counter': (53, 84), 'chords': (48, 77), 'roots': (39, 55)}
def grid(x): return abs(x * 48 - round(x * 48)) < 1e-6
def load(p): return json.load(open(p))
def spans(sec, voice):
    out = []
    for e in sec.get(voice, []):
        s = e[0] * 4 + e[1]; out.append((s, s + e[2], e[3], e))
    return sorted(out, key=lambda t: t[0])
def validate(d):
    errs, warns = [], []
    if set(d.get('sections', {})) != set(SECS): errs.append('sections must be exactly %s' % sorted(SECS))
    for sid, bars in SECS.items():
        sec = d.get('sections', {}).get(sid)
        if sec is None: continue
        total = bars * 4
        for voice in ('lead', 'counter', 'chords', 'roots'):
            if voice not in sec: errs.append('%s: missing "%s"' % (sid, voice)); continue
            lo, hi = RANGE[voice]; prev_end = -1
            for (s, e, n, raw) in spans(sec, voice):
                want = 4 if voice == 'roots' else 5
                if len(raw) != want: errs.append('%s %s: %s should have %d fields' % (sid, voice, raw, want)); continue
                if not (0 <= raw[1] < 4) or raw[0] < 0 or raw[0] >= bars or raw[0] != int(raw[0]): errs.append('%s %s: bad bar/beat %s' % (sid, voice, raw))
                if raw[2] <= 0 or not grid(raw[1]) or not grid(raw[2]): errs.append('%s %s: beat/len off the 1/48 grid or len <= 0: %s' % (sid, voice, raw))
                if e > total + 1e-6: errs.append('%s %s: note runs past the end of the section: %s' % (sid, voice, raw))
                notes = n if voice == 'chords' else [n]
                if voice == 'chords' and not (3 <= len(notes) <= 5): errs.append('%s chords: need 3-5 notes: %s' % (sid, raw))
                for x in notes:
                    if not isinstance(x, int) or not (lo <= x <= hi): errs.append('%s %s: note %s outside %d..%d' % (sid, voice, x, lo, hi))
                    elif x % 12 not in SCALE and x % 12 not in COLOUR: errs.append('%s %s: note %d is outside F minor and not a colour tone (E, Gb, B)' % (sid, voice, x))
                if voice != 'roots' and not (1 <= raw[4] <= 127): errs.append('%s %s: velocity out of range: %s' % (sid, voice, raw))
                if voice in ('lead', 'counter'):
                    if s < prev_end - 1e-6: errs.append('%s %s: overlapping notes at bar %d beat %.3f' % (sid, voice, raw[0], raw[1]))
                    prev_end = e
            if voice in ('lead', 'counter'):
                ns = [n for (_, _, n, _) in spans(sec, voice)]
                if ns:
                    col = sum(1 for n in ns if n % 12 in COLOUR) / len(ns)
                    if col > 0.10: warns.append('%s %s: %.0f%% colour tones (keep it under 10%%)' % (sid, voice, col * 100))
        def bars_covered(voice): return {int(s // 4) for (s, e, n, raw) in spans(sec, voice)} | {b for (s, e, n, raw) in spans(sec, voice) for b in range(int(s // 4), int((e - 1e-6) // 4) + 1)}
        need = ['roots'] + ([] if sid == 'B1' else ['chords'])
        for voice in need:
            miss = sorted(set(range(bars)) - bars_covered(voice))
            if miss: errs.append('%s %s: nothing sounds in bars %s' % (sid, voice, miss))
        if not sec.get('lead'): errs.append('%s: the lead is empty' % sid)
        if sid in ('C1', 'D') and len(sec.get('counter', [])) < 8: errs.append('%s: needs a real counter-melody (at least 8 notes)' % sid)
        cut = {'A2': (bars - 1) * 4 + 2.0, 'C1': (bars - 1) * 4 + 3.0}.get(sid)
        if cut is not None:
            for voice in ('lead', 'counter', 'chords', 'roots'):
                for (s, e, n, raw) in spans(sec, voice):
                    if e > cut + 1e-6: errs.append('%s %s: must be silent from beat %.1f of the last bar: %s' % (sid, voice, cut % 4, raw))
        if sid == 'B1':
            lead = spans(sec, 'lead'); on = sum(e - s for (s, e, n, raw) in lead) / total
            if on > 0.55: errs.append('B1 lead sounds %.0f%% of the time; it must stay under 55%% (the basses need room)' % (on * 100))
            for unit in range(0, bars, 2):
                a, b = unit * 4, unit * 4 + 8; pts = [a] + sorted(x for (s, e, n, raw) in lead for x in (max(a, min(b, s)), max(a, min(b, e)))) + [b]
                busy = sorted((max(a, s), min(b, e)) for (s, e, n, raw) in lead if e > a and s < b)
                gap, cur = 0.0, a
                for (s, e) in busy: gap = max(gap, s - cur); cur = max(cur, e)
                gap = max(gap, b - cur)
                if gap < 1.5 - 1e-6: errs.append('B1 lead: bars %d-%d have no gap of 1.5 beats (longest %.2f)' % (unit, unit + 1, gap))
    return errs, warns
def stats(d):
    for sid, bars in SECS.items():
        sec = d['sections'][sid]; print('== %s (%d bars)' % (sid, bars))
        for voice in ('lead', 'counter'):
            sp = spans(sec, voice)
            if not sp: print('  %-8s (rests)' % voice); continue
            ns = [n for (_, _, n, _) in sp]; iv = [abs(b - a) for a, b in zip(ns, ns[1:])]
            rhythm = collections.defaultdict(list)
            for (s, e, n, raw) in sp: rhythm[raw[0]].append((round(raw[1] * 48), round(raw[2] * 48)))
            pats = [tuple(rhythm.get(b, [])) for b in range(bars)]; pitch = collections.defaultdict(list)
            for (s, e, n, raw) in sp: pitch[raw[0]].append((round(raw[1] * 48), n))
            ppats = [tuple(pitch.get(b, [])) for b in range(bars)]
            rep = sum(1 for i, p in enumerate(pats) if p and p in pats[:i]) / max(1, sum(1 for p in pats if p))
            exact = sum(1 for i, p in enumerate(ppats) if p and p in ppats[:i]) / max(1, sum(1 for p in ppats if p))
            off = sum(1 for (s, e, n, raw) in sp if abs(raw[1] - round(raw[1])) > 1e-6) / len(sp)
            synco = sum(1 for (s, e, n, raw) in sp if abs(raw[1] * 2 - round(raw[1] * 2)) > 1e-6 or (int(s // 4) != int((e - 1e-6) // 4))) / len(sp)
            print('  %-8s %3d notes, %.1f per bar, range %d..%d (%d semitones), sounding %.0f%%, distinct bar rhythms %d/%d, bars repeating an earlier rhythm %.0f%%, exact pitch+rhythm repeats %.0f%%'
                  % (voice, len(sp), len(sp) / bars, min(ns), max(ns), max(ns) - min(ns), 100 * sum(e - s for (s, e, n, raw) in sp) / (bars * 4), len(set(p for p in pats if p)), bars, rep * 100, exact * 100))
            print('           off the beat %.0f%%, on 16ths or tied over a bar line %.0f%%, steps %.0f%% / thirds %.0f%% / leaps(>4) %.0f%%, biggest leap %d, highest note in bar %d'
                  % (off * 100, synco * 100, 100 * sum(1 for i in iv if 1 <= i <= 2) / max(1, len(iv)), 100 * sum(1 for i in iv if 3 <= i <= 4) / max(1, len(iv)), 100 * sum(1 for i in iv if i > 4) / max(1, len(iv)), max(iv or [0]), max(sp, key=lambda t: t[2])[3][0]))
        print('  chords   %d, roots %d: %s' % (len(sec['chords']), len(sec['roots']), ' '.join(str(r[3]) for r in sec['roots'][:24])))
def clash(d):
    n_bad = 0
    for sid in SECS:
        sec = d['sections'][sid]; ch = spans(sec, 'chords'); ro = spans(sec, 'roots')
        for voice in ('lead', 'counter'):
            for (s, e, n, raw) in spans(sec, voice):
                if e - s < 0.5 - 1e-6: continue                                     # passing notes are fine
                under = []
                for (cs, ce, cn, craw) in ch:
                    if min(e, ce) - max(s, cs) >= 0.5 - 1e-6: under += [(x, 'chord') for x in cn]
                for (rs, re, rn, rraw) in ro:
                    if min(e, re) - max(s, rs) >= 0.5 - 1e-6: under.append((rn, 'root'))
                bad = sorted({(x % 12, what) for (x, what) in under if (n - x) % 12 in (1, 11)})
                if bad: n_bad += 1; print('%s %s bar %d beat %.2f note %d (len %.2f) is a semitone from %s' % (sid, voice, raw[0], raw[1], n, e - s, bad))
        lead, cnt = spans(sec, 'lead'), spans(sec, 'counter')
        for (s, e, n, raw) in lead:
            for (cs, ce, cn, craw) in cnt:
                if min(e, ce) - max(s, cs) >= 0.5 - 1e-6 and (n - cn) % 12 in (1, 11): n_bad += 1; print('%s lead %d vs counter %d at bar %d beat %.2f: a semitone apart' % (sid, n, cn, raw[0], raw[1]))
    print('%d clashes' % n_bad)
if __name__ == '__main__':
    cmd, path = sys.argv[1], sys.argv[2]; d = load(path)
    if cmd == 'validate':
        errs, warns = validate(d)
        for w in warns: print('warning:', w)
        for e in errs: print('ERROR:', e)
        print('VALID' if not errs else 'INVALID (%d errors)' % len(errs)); sys.exit(1 if errs else 0)
    elif cmd == 'stats': stats(d)
    elif cmd == 'clash': clash(d)
