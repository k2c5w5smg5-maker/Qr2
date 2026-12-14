# Songbird listened to the breakdown melody (Kiwibird's Vocal Lead) and wrote MIDI; this turns that MIDI into a Mockingbird part
# (Singing Organ, an octave below), and checks Songbird's notes against the notes that were written.
import json, struct
BPM = 112
def read_mid(fn):
    b = open(fn, 'rb').read(); assert b[:4] == b'MThd'; tpq = struct.unpack('>H', b[12:14])[0]; i = 14; ev = []
    while i < len(b):
        ln = struct.unpack('>I', b[i + 4:i + 8])[0]; tr = b[i + 8:i + 8 + ln]; i += 8 + ln; j = 0; t = 0; run = None
        while j < len(tr):
            dt = 0
            while True:
                c = tr[j]; j += 1; dt = (dt << 7) | (c & 0x7f)
                if c < 0x80: break
            t += dt; st = tr[j]
            if st == 0xff:
                l = 0; j += 2
                while True:
                    c = tr[j]; j += 1; l = (l << 7) | (c & 0x7f)
                    if c < 0x80: break
                j += l; continue
            if st in (0xf0, 0xf7):
                l = 0; j += 1
                while True:
                    c = tr[j]; j += 1; l = (l << 7) | (c & 0x7f)
                    if c < 0x80: break
                j += l; continue
            if st & 0x80: run = st; j += 1
            kind = run & 0xf0; n = 1 if kind in (0xc0, 0xd0) else 2; data = tr[j:j + n]; j += n
            ev.append((t, kind, data))
    return tpq, ev
out = {}
for s in ('05', '06'):
    tpq, ev = read_mid('song/s%s.mid' % s); on = {}; notes = []
    for t, k, dd in ev:
        sec = t / tpq * 0.5; beat = sec * BPM / 60.0
        if k == 0x90 and dd[1] > 0: on[dd[0]] = (beat, dd[1])
        elif k in (0x80, 0x90) and dd[0] in on:
            b0, v = on.pop(dd[0]); notes.append((b0, max(.1, beat - b0), dd[0], v))
    heard = len(notes); notes = [n for n in notes if n[1] >= .2]       # blips under a 16th (a slide caught mid-way) are left out
    written = [tuple(map(float, l.split()[1:5])) for l in open('scores/s%s_vox_kiwi_vocallead.score' % s) if l.startswith('note')]
    hit = sum(1 for w in written if any(abs(n[0] - w[0]) < .3 and n[2] == int(w[2]) for n in notes))
    print('section %s: Songbird heard %d notes (%d kept); %d of the %d written notes came back at the right pitch within a 16th or so' % (int(s) + 1, heard, len(notes), hit, len(written)))
    ctl = ['ramp 0 32 cyc_mix %s' % ('0.1 0.6' if s == '05' else '0.6 1.0'), 'ramp 0 32 vibrato 0.1 0.5']    # Mockingbird morphs A to B under the double
    lines = ['bpm %d' % BPM, 'preset Singing Organ'] + ctl + ['note %.4f %.4f %d %d' % (a, l * .97, p - 12, min(110, max(60, v))) for a, l, p, v in notes] + ['length 46']
    open('scores/s%s_double_hyb_singingorgan.score' % s, 'w').write('\n'.join(lines) + '\n')
    out['s%s_double_hyb_singingorgan' % s] = dict(role='double', tool='hyb', preset='Singing Organ', scene=int(s), notes=len(notes), lo=min(n[2] for n in notes) - 12, hi=max(n[2] for n in notes) - 12)
M = json.load(open('meta.json')); M['stems'].update(out); json.dump(M, open('meta.json', 'w'))
