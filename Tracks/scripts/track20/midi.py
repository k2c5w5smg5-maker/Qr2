import struct, collections
def parse(path):
    d = open(path, 'rb').read(); fmt, ntr, div = struct.unpack('>HHH', d[8:14]); pos = 14; tracks = []; tempos = []
    def vlq(p):
        v = 0
        while True:
            b = d[p]; p += 1; v = (v << 7) | (b & 127)
            if not b & 128: return v, p
    for t in range(ntr):
        ln = struct.unpack('>I', d[pos+4:pos+8])[0]; p = pos + 8; end = p + ln; run = 0; tick = 0; name = ''; ev = []; on = {}
        while p < end:
            dt, p = vlq(p); tick += dt; b = d[p]
            if b == 0xFF:
                ty = d[p+1]; l, q = vlq(p+2); data = d[q:q+l]; p = q + l
                if ty == 3: name = data.decode('latin1')
                elif ty == 0x51: tempos.append((tick, 60000000 / int.from_bytes(data, 'big')))
            elif b in (0xF0, 0xF7): l, q = vlq(p+1); p = q + l
            else:
                if b & 128: run = b; p += 1
                st = run & 0xF0; ch = run & 15; n = 1 if st in (0xC0, 0xD0) else 2; a = d[p]; c = d[p+1] if n == 2 else 0; p += n
                if st == 0x90 and c > 0: on.setdefault((ch, a), []).append((tick, c))
                elif st == 0x80 or (st == 0x90 and c == 0):
                    if on.get((ch, a)):
                        t0, v = on[(ch, a)].pop(0); ev.append(('n', t0 / div, (tick - t0) / div, a, v))
                elif st == 0xB0: ev.append(('c', tick / div, a, c))
        tracks.append((name, ev)); pos = end
    return div, tempos, tracks
if __name__ == '__main__':
    div, tempos, tracks = parse('/root/.claude/uploads/b075f5d3-1189-50cd-89c9-da236638e3e7/beab062f-score.mid')
    print('tempos', tempos)
    for name, ev in tracks:
        ns = [e for e in ev if e[0] == 'n']; cs = collections.Counter(e[2] for e in ev if e[0] == 'c')
        if ns: print(name, len(ns), 'range', min(e[3] for e in ns), max(e[3] for e in ns), 'max chord', max(collections.Counter(round(e[1], 3) for e in ns).values()), 'ccs', dict(cs))
        if name == 'Drums': print(' drum notes', sorted(collections.Counter(e[3] for e in ns).items()))
