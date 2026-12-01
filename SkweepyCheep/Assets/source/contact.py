"""contact.png: reviewer contact sheet built from the delivered files.
venv/bin/python contact.py <assetsdir>"""
import sys, os
import numpy as np
from PIL import Image, ImageDraw, ImageFont

A = sys.argv[1]
GREY = (110, 110, 112)
W = 1560
try:
    FONT = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', 18)
    SMALL = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', 13)
except OSError:
    FONT = SMALL = ImageFont.load_default()


def cell(img, cols, fw, fh, i):
    r, c = divmod(i, cols)
    return img.crop((c * fw, r * fh, (c + 1) * fw, (r + 1) * fh))


def load(name):
    return Image.open(os.path.join(A, name)).convert('RGBA')


knob, orb, fader = load('knob.png'), load('orb.png'), load('fader_cap.png')
eye, oph, ser = load('eye.png'), load('ophan.png'), load('seraph.png')
sky = Image.open(os.path.join(A, 'sky.jpg')).convert('RGB')

sheet = Image.new('RGB', (W, 2330), GREY)
d = ImageDraw.Draw(sheet)
y = 14
d.text((20, y), "Skweepy Cheep - celestial asset set (frame numbers under each tile; 36-frame loops shown downscaled to 240 px)", fill=(240, 240, 240), font=FONT)
y += 36
# controls row
x = 20
d.text((x, y), "knob.png  (101 frames, 144 px)", fill=(235, 235, 235), font=SMALL)
d.text((800, y), "orb.png  (off / on, 96 px)", fill=(235, 235, 235), font=SMALL)
d.text((1080, y), "fader_cap.png  (72x40, shown 1x and 3x)", fill=(235, 235, 235), font=SMALL)
y += 20
for k, f in enumerate([0, 25, 50, 75, 100]):
    t = cell(knob, 10, 144, 144, f)
    sheet.paste(t, (x + k * 150, y), t)
    d.text((x + k * 150 + 60, y + 146), str(f), fill=(230, 230, 230), font=SMALL)
for k in range(2):
    t = cell(orb, 2, 96, 96, k)
    sheet.paste(t, (800 + k * 110, y + 24), t)
    d.text((800 + k * 110 + 34, y + 146), ['off', 'on'][k], fill=(230, 230, 230), font=SMALL)
sheet.paste(fader, (1080, y + 52), fader)
f3 = fader.resize((216, 120), Image.NEAREST)
sheet.paste(f3, (1170, y + 12), f3)
y += 176


def anim_row(img, label, frames, y):
    d.text((20, y), label, fill=(235, 235, 235), font=SMALL)
    y += 20
    fw = img.width // 6
    for k, f in enumerate(frames):
        t = cell(img, 6, fw, fw, f).resize((240, 240), Image.LANCZOS)
        sheet.paste(t, (20 + k * 255, y), t)
        d.text((20 + k * 255 + 110, y + 242), str(f), fill=(230, 230, 230), font=SMALL)
    return y + 266


y = anim_row(eye, "eye.png - The All-Seeing Eye, 512 px frames (blink frames 15-20)", [0, 8, 15, 16, 17, 27], y)
y = anim_row(oph, "ophan.png - Angel One, the Ophan, 448 px frames (24 free eyes lining the wheels, each a different colour)", [0, 6, 12, 18, 24, 30], y)
y = anim_row(ser, "seraph.png - Angel Two, the Seraph, 448 px frames", [0, 6, 12, 18, 24, 30], y)
# mock-up on the sky
d.text((20, y), "mock-up on sky.jpg (scaled to 50 %; frame 0 of each asset; layout is only illustrative)", fill=(235, 235, 235), font=SMALL)
y += 20
mw, mh = 1240, 976
mock = sky.resize((mw, mh), Image.LANCZOS).convert('RGBA')


def put(img, cx, cy, size=None):
    if size:
        img = img.resize(size, Image.LANCZOS)
    mock.alpha_composite(img, (int(cx - img.width / 2), int(cy - img.height / 2)))


# plug-in sizes: eye ~420 px, angels ~360 px on the 1240x976 design (shown here at 50 %)
put(cell(eye, 6, eye.width // 6, eye.width // 6, 0), mw / 2, 200, (210, 210))
put(cell(oph, 6, oph.width // 6, oph.width // 6, 0), mw * 0.2, 340, (180, 180))
put(cell(ser, 6, ser.width // 6, ser.width // 6, 0), mw * 0.8, 340, (180, 180))
for k in range(6):
    put(cell(knob, 10, 144, 144, [0, 20, 40, 60, 80, 100][k]), 170 + k * 180, 650, (108, 108))
for k in range(4):
    put(cell(orb, 2, 96, 96, k % 2), 260 + k * 240, 780, (64, 64))
for k in range(5):
    sx = 150 + k * 235
    d2 = ImageDraw.Draw(mock)
    d2.rounded_rectangle((sx - 3, 820, sx + 3, 950), 3, fill=(30, 24, 40, 200))
    put(fader, sx, 845 + 25 * ((k * 37) % 4), (54, 30))
sheet.paste(mock.convert('RGB'), ((W - mw) // 2, y))
y += mh + 10
sheet = sheet.crop((0, 0, W, y))
out = os.path.join(A, 'contact.png')
sheet.save(out, optimize=True)
if os.path.getsize(out) > 1_900_000:
    import imagequant
    q = imagequant.quantize_pil_image(sheet.convert('RGBA'), dithering_level=1.0, max_colors=256)
    q.save(out, optimize=True)
print(out, sheet.size, os.path.getsize(out))
