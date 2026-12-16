# Draws an arrangement as MIDI, like a DAW's arrangement view with MIDI clips: one lane per track, each clip outlined, its notes inside
# (pitch up, time across), section markers on the ruler.
import numpy as np
from PIL import Image, ImageDraw, ImageFont

FT = '/usr/share/fonts/opentype/inter/'
def F(sz, w='Medium'): return ImageFont.truetype(FT + 'Inter-%s.otf' % w, sz)
BG = (24, 25, 30); PANEL = (34, 36, 43); LINE = (52, 55, 66); TXT = (225, 227, 235); DIM = (145, 150, 165)

def draw(out, title, subtitle, end_beat, lanes, markers, tempo_text, length_text, sec_of, row_h=58, width=3600, head=640, info=()):
    """lanes: [dict(name, sub, color, clips=[(a, z, label)], notes=[(beat, len, pitch, vel)], drum=False)]; markers: [(beat, text)]"""
    TOP = 150; RUL = 74; X0 = head + 10; X1 = width - 30
    H = TOP + RUL + len(lanes) * row_h + 60
    img = Image.new('RGB', (width, H), BG); d = ImageDraw.Draw(img)
    bx = lambda b: X0 + (X1 - X0) * b / end_beat
    d.rectangle((0, 0, width, 112), fill=(17, 18, 22))
    d.text((30, 20), title, font=F(44, 'Bold'), fill=TXT); d.text((30, 76), subtitle, font=F(23), fill=DIM)
    tx = width - 30 - 340 * (2 + len(info))
    for lab, val in (('TEMPO', tempo_text), ('LENGTH', length_text)) + tuple(info):
        d.rounded_rectangle((tx, 24, tx + 320, 92), 12, fill=PANEL); d.text((tx + 18, 30), lab, font=F(19), fill=DIM); d.text((tx + 18, 52), val, font=F(28, 'SemiBold'), fill=TXT); tx += 340
    y = TOP
    d.rectangle((X0, y, X1, y + RUL), fill=PANEL)
    step = 4 if end_beat / 4 < 120 else 8 if end_beat / 4 < 240 else 16
    for bar in range(0, int(end_beat // 4) + 1, step):
        xx = bx(bar * 4); d.line((xx, y + 36, xx, y + RUL), fill=LINE); d.text((xx + 4, y + 40), str(bar + 1), font=F(18), fill=DIM)
    for i, (b, t) in enumerate(markers):
        nb = markers[i + 1][0] if i + 1 < len(markers) else end_beat
        d.rectangle((bx(b), y, bx(nb) - 2, y + 32), fill=(58, 62, 80) if i % 2 else (70, 64, 88)); d.text((bx(b) + 6, y + 4), t[:max(1, int((bx(nb) - bx(b)) / 12))], font=F(19), fill=TXT)
        d.text((bx(b) + 6, y + 56), sec_of(b), font=F(16), fill=(120, 125, 140))
    y += RUL
    for i, ln in enumerate(lanes):
        yy = y + i * row_h; col = ln['color']
        d.rectangle((0, yy, head, yy + row_h - 2), fill=PANEL); d.rectangle((0, yy, 8, yy + row_h - 2), fill=col)
        d.text((20, yy + 6), ln['name'][:46], font=F(22, 'SemiBold'), fill=TXT); d.text((20, yy + 33), ln.get('sub', '')[:58], font=F(17), fill=DIM)
        d.rectangle((X0, yy, X1, yy + row_h - 2), fill=(28, 29, 35))
        for bar in range(0, int(end_beat // 4) + 1, step): d.line((bx(bar * 4), yy, bx(bar * 4), yy + row_h - 2), fill=(37, 39, 47))
        for a, z, lab in ln['clips']:
            d.rounded_rectangle((bx(a) + 1, yy + 3, max(bx(a) + 4, bx(z) - 1), yy + row_h - 5), 5, fill=tuple(int(c * .2) for c in col), outline=tuple(int(c * .8) for c in col))
            if lab and bx(z) - bx(a) > 70: d.text((bx(a) + 6, yy + 4), lab[:int((bx(z) - bx(a)) / 10)], font=F(15), fill=tuple(int(c * .95) for c in col))
        for a, z, pk in ln.get('waves', ()):                  # audio clips: the waveform, like the Arrangement view draws it
            xa, xb = int(bx(a)) + 2, int(bx(z)) - 2; mid = yy + (row_h + 16) / 2; half = (row_h - 26) / 2
            if xb <= xa or len(pk) == 0: continue
            idx = np.linspace(0, len(pk) - 1, xb - xa).astype(int)
            for k, xx in enumerate(range(xa, xb)):
                h = half * float(pk[idx[k]]); d.line((xx, mid - h, xx, mid + h), fill=tuple(int(c * .85) for c in col))
        ns = ln['notes']
        if not ns: continue
        ps = [p for b, l, p, v in ns]; lo, hi = min(ps), max(ps)
        if ln.get('drum'): pads = sorted(set(ps)); idx = {p: k for k, p in enumerate(pads)}; span = max(1, len(pads))
        top, bot = yy + 21, yy + row_h - 8
        for b, l, p, v in ns:
            if ln.get('drum'): fy = idx[p] / span; hh = max(2, (bot - top) / span - 1)
            else: fy = 1 - (p - lo) / max(1, hi - lo + 1); hh = max(2, (bot - top) / max(12, hi - lo + 1))
            py = top + fy * (bot - top - hh) if not ln.get('drum') else top + fy * (bot - top)
            xa = bx(b); xb = max(xa + 2, bx(b + l))
            br = 0.55 + 0.45 * min(1.0, v / 110)
            d.rectangle((xa, py, xb, py + hh), fill=tuple(int(c * br) for c in col))
    img.save(out); return img.size
