# Standard MIDI files (format 1) for Ableton: a tempo/marker track, then one track per part, each named. Dragging the file into Live's
# Arrangement makes one MIDI track per part, notes where they play. Own writer, no outside code.
import struct

PPQ = 480

def _vlq(n):
    n = int(n); out = [n & 0x7F]; n >>= 7
    while n: out.append(0x80 | (n & 0x7F)); n >>= 7
    return bytes(reversed(out))

def _track(events):
    """events: [(tick, order, bytes)] -> MTrk chunk (sorted, delta times, end of track)."""
    data, last = b'', 0
    for tick, _, ev in sorted(events, key=lambda e: (e[0], e[1])):
        data += _vlq(tick - last) + ev; last = tick
    data += _vlq(0) + b'\xff\x2f\x00'
    return b'MTrk' + struct.pack('>I', len(data)) + data

def _meta(kind, text):
    b = text.encode('utf-8')[:255]
    return bytes([0xFF, kind]) + _vlq(len(b)) + b

class Song:
    def __init__(self, bpm):
        self.tempos = [(0.0, float(bpm))]; self.markers = []; self.tracks = []; self.ts = (4, 4)

    def tempo(self, beat, bpm): self.tempos = [t for t in self.tempos if t[0] != beat] + [(float(beat), float(bpm))]
    def marker(self, beat, text): self.markers.append((float(beat), text))
    def track(self, name, notes, channel=0):
        """notes: [(beat, length_beats, pitch, velocity)] in song beats."""
        self.tracks.append((name, notes, channel))

    def save(self, path):
        tk = lambda b: int(round(max(0.0, b) * PPQ))
        ev = [(0, 0, _meta(0x03, 'Tempo and sections')), (0, 1, b'\xff\x58\x04' + bytes([self.ts[0], {1: 0, 2: 1, 4: 2, 8: 3, 16: 4}[self.ts[1]], 24, 8]))]
        for b, bpm in sorted(self.tempos):
            us = int(round(60_000_000 / bpm)); ev.append((tk(b), 2, b'\xff\x51\x03' + us.to_bytes(3, 'big')))
        for b, t in self.markers: ev.append((tk(b), 3, _meta(0x06, t)))
        chunks = [_track(ev)]
        for name, notes, ch in self.tracks:
            e = [(0, 0, _meta(0x03, name))]
            for b, l, p, v in notes:
                if not 0 <= p <= 127: continue
                a, z = tk(b), max(tk(b) + 1, tk(b + l))
                e.append((a, 2, bytes([0x90 | ch, int(p), int(max(1, min(127, v)))])))
                e.append((z, 1, bytes([0x80 | ch, int(p), 64])))               # note-offs before note-ons at the same tick
            chunks.append(_track(e))
        with open(path, 'wb') as f:
            f.write(b'MThd' + struct.pack('>IHHH', 6, 1, len(chunks), PPQ) + b''.join(chunks))
        return path


def read_score(path):
    """-> (bpm, preset, [(beat, length, pitch, velocity)])"""
    bpm, preset, notes = 120.0, '', []
    for ln in open(path):
        w = ln.split()
        if not w: continue
        if w[0] == 'bpm': bpm = float(w[1])
        elif w[0] == 'preset': preset = ' '.join(w[1:])
        elif w[0] == 'note' and len(w) >= 5: notes.append((float(w[1]), float(w[2]), int(float(w[3])), int(float(w[4]))))
    return bpm, preset, notes


# the drum sample each hit list plays, and the Drum Rack pad (MIDI note) it gets
DRUM_SAMPLE = {'hat': 'drum_cymbal_closed', 'ohat': 'drum_cymbal_open', 'tick': 'elec_tick', 'snap': 'perc_snap2', 'ghost': 'elec_hi_snare',
               'roll': 'elec_snare', 'crash': 'drum_splash_hard', 'softkick': 'bd_boom', 'subdrop': 'bd_808', 'kick': 'bd_tek', 'snare': 'drum_snare_hard',
               'clap': 'perc_snap', 'rim': 'elec_hi_snare', 'ride': 'drum_cymbal_soft', 'perc': 'elec_tick'}
PAD = {'bd_tek': 36, 'bd_haus': 35, 'bd_boom': 34, 'bd_808': 33, 'drum_heavy_kick': 32, 'drum_snare_hard': 38, 'elec_snare': 40, 'sn_dolf': 41,
       'elec_hi_snare': 37, 'perc_snap': 39, 'perc_snap2': 43, 'drum_cymbal_closed': 42, 'drum_cymbal_open': 46, 'elec_tick': 44,
       'drum_splash_hard': 49, 'drum_cymbal_soft': 51,
       'drum_tom_mid_soft': 45, 'drum_cymbal_pedal': 47, 'drum_snare_soft': 48, 'drum_splash_soft': 52, 'drum_cowbell': 56}   # the jazz kit
NOTE_NAME = lambda n: ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'][n % 12] + str(n // 12 - 2)     # Live's naming (C3 = 60)

def drum_sample(key):
    for pre in ('kick_', 'sn_', 'clap_'):
        if key.startswith(pre): return key[len(pre):]
    return DRUM_SAMPLE.get(key, key)


def parse_back(path):
    """Reads a file written above back: [(track name, note count, first beat, last beat)] and the tempo list. For checking."""
    b = open(path, 'rb').read(); assert b[:4] == b'MThd'
    _, fmt, n, ppq = struct.unpack('>IHHH', b[4:14]); pos = 14; out = []; tempos = []
    for _ in range(n):
        assert b[pos:pos + 4] == b'MTrk'; ln = struct.unpack('>I', b[pos + 4:pos + 8])[0]; d = b[pos + 8:pos + 8 + ln]; pos += 8 + ln
        i, t, name, cnt, first, last, run = 0, 0, '', 0, None, 0, 0
        while i < len(d):
            v = 0
            while True:
                c = d[i]; i += 1; v = (v << 7) | (c & 0x7F)
                if not c & 0x80: break
            t += v; st = d[i]
            if st == 0xFF:
                kind = d[i + 1]; i += 2; L = 0
                while True:
                    c = d[i]; i += 1; L = (L << 7) | (c & 0x7F)
                    if not c & 0x80: break
                if kind == 0x03: name = d[i:i + L].decode()
                if kind == 0x51: tempos.append((t / ppq, 60_000_000 / int.from_bytes(d[i:i + 3], 'big')))
                i += L
            else:
                if st & 0xF0 == 0x90 and d[i + 2] > 0:
                    cnt += 1; first = t / ppq if first is None else first; last = t / ppq
                i += 3
        out.append((name, cnt, first, last))
    return out, tempos
