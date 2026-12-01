# Skweepy Cheep - "celestial" art assets

Pre-rendered 3D art for the celestial look: oscillator 1 is the All-Seeing Eye, oscillators 2 and 3
are the two "biblically accurate" angels (an Ophan and a Seraph); knobs, toggles and fader caps are
filmstrips. Everything except the sky is PNG **RGBA with straight (non-premultiplied) alpha** on a
transparent background. Sprite sheets are laid out **left-to-right, top-to-bottom**; frame `i` sits at
column `i % cols`, row `i / cols`. Unused cells are fully transparent.

| File | Size (px) | Frames | Cell | Grid | Bytes |
|---|---|---|---|---|---|
| `knob.png` | 1440x1584 | 101 | 144x144 | 10 x 11 (cells 101-109 empty) | 1596848 |
| `orb.png` | 192x96 | 2 | 96x96 | 2 x 1 (0 = off, 1 = on) | 18470 |
| `fader_cap.png` | 72x40 | 1 | 72x40 | single image | 3426 |
| `eye.png` | 1920x1920 | 36 (loop) | 320x320 | 6 x 6 | 3050413 |
| `ophan.png` | 1920x1920 | 36 (loop) | 320x320 | 6 x 6 | 3319639 * |
| `seraph.png` | 1920x1920 | 36 (loop) | 320x320 | 6 x 6 | 3931019 * |
| `sky.jpg` | 2480x1952 | - | - | JPEG, quality 85, RGB | 167603 |
| `contact.png` | 1560x2110 | - | - | reviewer sheet only (8-bit palette PNG, no alpha needed) | 752386 |

\* Stored as 8-bit RGBA (PNG colour type 6) like the others, but the colours were reduced with
libimagequant (ophan 256, seraph 224 colours, dithered) to stay under 4 MB; truecolour they would be 4.2 MB
and 5.2 MB. The difference is not visible at display size.

## The files

**knob.png** - celestial control knob seen from above with a 16 degree tilt: a polished gold bezel
with engraved sun-ray ticks (11 major rays at the decade positions -135, -108 ... +135 degrees, minor
ticks between them, a four-point star in the dead zone at 6 o'clock), a domed white-marble cap with a
gold collar and a gold pointer inlaid in a black-enamel channel, ending in a small glowing gem.
Frame `f` shows the pointer at `-135 + 2.7 * f` degrees clockwise from 12 o'clock: frame 0 = 7:30
(minimum), frame 50 = 12:00, frame 100 = 4:30 (maximum), linear in between, so
`frame = round(normalisedValue * 100)`. Only the cap rotates; bezel, lights and the soft contact
shadow (lower right) are fixed (bezel pixels differ by about 0.3/255 between frames, from the cap's
changing reflections). The knob body spans about x 12..134, y 15..135
inside each 144x144 cell; the faint shadow is faded out before the cell edge.

**orb.png** - on/off switch: a crystal orb held by six gold claws in a small gold cup. Frame 0 (left)
= OFF, dark smoky glass with a faint ember; frame 1 (right) = ON, glowing warm white-gold light inside
plus a baked glow. Identical framing and lighting in both frames, so the switch can simply swap frames.

**fader_cap.png** - gold fader handle seen from the front (slightly from above): a rounded gold bar
with two fine grip grooves and a white enamel centre line. The centre line covers rows 19-21, i.e. it is
centred on y = 20, the middle of the image: align that row with the fader value. The cap body spans
rows 1-34 (it is seen slightly from above, so the top face shows).

**eye.png** - THE ALL-SEEING EYE (oscillator 1). A realistic eye (white sclera with faint veins, amber
iris with radial fibres and crypts, dark pupil, glass cornea with a highlight) set in a sculpted gold
almond inside a golden equilateral triangle with a dark star-flecked panel, golden light rays behind,
and a thin gold ring engraved with 24 small symbols (sun, star, crescent, star, repeated six times).
36-frame seamless loop:
- the outer ring turns 60 degrees (exactly its 6-fold symmetry) clockwise per loop;
- the rays turn 30 degrees (12-fold symmetry) the other way and pulse gently;
- the iris pattern (built with 6-fold symmetry) turns 60 degrees;
- the pupil dilates and contracts once (sine over the loop);
- one blink: frames 15-20 (closing 15-16, shut 17, reopening 18-20).
The eye looks straight at the viewer.

**ophan.png** - ANGEL ONE, the Ophan ("wheels within wheels, their rims full of eyes"). Three nested
gold wheels around a core of white-gold light with a slowly turning starburst. Both faces of every wheel
carry eyes (18 / 12 / 6 per face, outer to inner); each eye has gold lids with a dark lash line, its
eyeball turns to look at the viewer (clamped to 40 degrees inside the socket) and about half of them
blink once at random moments. 36-frame seamless loop: each wheel tumbles exactly 180 degrees about an
axis lying in its own plane (outer: vertical, middle: horizontal, inner: diagonal), with the three
wheels 60 degrees out of phase so they are never face-on or edge-on at the same time. A half turn
about an in-plane axis maps the wheel and its two-sided, evenly spaced eye layout exactly onto itself,
and no eye is mid-blink at the loop boundary, so frame 35 flows into frame 0.

**seraph.png** - ANGEL TWO, the Seraph. Six white-gold feathered wings (two raised, two spread, two
lowered, mirror-symmetric) with gold leading-edge bones, four eyes on each wing, around a radiant core:
a single gold-lidded eye in a crown of flickering flame-light. Behind it a thin gold Metatron's cube
(13 circles, all 78 connecting lines) inside a double ring, faintly self-lit. 36-frame seamless loop:
the wings make one full beat (sweep in the picture plane plus a fold toward the viewer; the pairs are
slightly phase-shifted so the beat ripples from the upper to the lower pair, and the feathers spread
and close), the Metatron ring turns 60 degrees (its 6-fold symmetry), the core light flickers (sum of
sines with whole-number cycles per loop), the core eye blinks once (frames 23-27) and some wing eyes
blink at random moments.

**sky.jpg** - 2480x1952 background, JPEG quality 85. Golden-hour sky above a sea of clouds: deep blue
at the top with faint stars, a warm glow and soft god rays coming from the upper centre, back-lit
altocumulus clouds with gold rims, a luminous gold horizon band at about 50 % height, and below it a
calm, soft, low-contrast dusky lavender cloud sea that darkens toward the bottom (the lower 45 % has
almost no local detail, so controls read clearly on it).

**contact.png** - reviewer sheet (not used by the plug-in): knob frames 0/25/50/75/100, both orb
frames, the fader cap, six frames of each loop, and a rough mock-up of everything composited on the sky.

## Using them in the plug-in

- Knob: `frame = juce::roundToInt (value01 * 100)`; source rect `x = (frame % 10) * 144`,
  `y = (frame / 10) * 144`. Draw at 144 px (or scale down; the art has ~10 px margin).
- Orb: frame 0 = off, frame 1 = on (96x96 each).
- Loops (eye, ophan, seraph): 36 frames of 320x320, 6x6. They were designed for about 12-15 fps
  (2.4-3 s per loop) and look right displayed at 200-320 px. Frame 35 -> frame 0 is continuous.
- Tinting: the beings are mostly neutral gold / ivory / white so a run-time hue rotation recolours
  them cleanly; the emissive cores are warm white. The irises are amber (moderately saturated) and
  will take the hue rotation too.
- Glow is baked into the alpha channel (straight alpha), so draw with normal alpha blending; additive
  blending is not needed.

## How they were made

All 3D assets were rendered headless with **Blender 4.0.2, Cycles on the CPU**, no denoiser (this
build has no OpenImageDenoise), fixed noise seed (`use_animated_seed = False`, so static parts do not
shimmer between frames), filter 1.2 px, indirect clamp 6 (3 for the orb), film transparent. Frames are
written as linear multilayer OpenEXR (Combined + Emit passes) and finished in Python/numpy:

1. a bloom is built from the **Emit pass only** (so it glows around emissive parts while metal and
   ivory edges stay clean; the orb also blooms pixels brighter than 3.0), as a sum of Gaussians;
2. the image is tone mapped with an **AgX approximation** plus a mild "punchy" look
   (power 1.25, saturation 1.25), applied to un-premultiplied colour;
3. the glow is screen-blended in and folded into alpha; the result is written with straight alpha
   (fully transparent pixels are zeroed); a smooth radial alpha fade keeps soft shadows / glow from
   ever touching a cell edge (measured maximum edge alpha: 0/255 for the beings and the fader, under
   1/255 for the knob, 2/255 for the orb).

Lighting: polished gold uses metallic Principled BSDF (F0 1.0/0.70/0.30, roughness 0.10-0.15) that
reflects a procedural "studio HDRI" world (gradient + soft boxes) and three area lights: a soft warm
key from the upper left, a rim light from behind right and a warm fill from the right/below. The lights
never move between frames.

| Asset | Resolution | Samples | Notes |
|---|---|---|---|
| knob | 144x144 | 96 | orthographic, 16 degree tilt, shadow catcher, boolean-engraved bezel |
| orb | 96x96 | 384 | glass + volume, shadow rays pass through the glass to avoid caustic noise |
| fader | 72x40 | 256 | boolean grooves, white enamel inlay |
| eye | 320x320 | 144 | orthographic, glass cornea over a recessed iris disc |
| ophan | 320x320 | 128 | 108 linked-duplicate eyes, gaze solved per frame in Python |
| seraph | 320x320 | 128 | 6 wings x 33 feathers, 24 wing eyes, curve-based Metatron cube |

The sky is fully procedural numpy (`sky.py`): 1/f^beta FFT noise for three cloud layers, rim lighting
from the density gradient toward the light, crepuscular rays as a radial blur of the light leaking
between the high clouds, a few hundred faint stars, then a soft blur and vignette on the lower part.

## Source

`source/` holds every script; `source/run_all.sh [workdir] [assetsdir]` re-creates the whole set
(creates a venv with numpy, Pillow, OpenEXR, scipy, imagequant; about 40 minutes on 4 CPU cores).

| Script | Role |
|---|---|
| `common.py` | Blender helpers: render setup, studio world, lights, camera, materials, lathe, baking modifiers |
| `eyes.py` | eye shader (iris fibres, pupil, veins), glass cornea, rotating eyelid shells, cloning, gaze |
| `knob.py`, `orb.py`, `fader.py` | control scenes (`blender -b --factory-startup -P knob.py -- <rawdir> all 96`) |
| `eye.py`, `ophan.py`, `seraph.py` | the three beings (`-- <rawdir> all <samples>`; a frame list such as `0,17` renders a subset) |
| `post.py`, `presets.py` | EXR reading, bloom, AgX tone map, straight alpha, per-asset settings |
| `build.py` | assembles the sprite sheets from the raw EXR frames (`build.py <rawdir> <assetsdir>`) |
| `sky.py` | the background (`sky.py <out.jpg>`) |
| `contact.py` | the contact sheet (`contact.py <assetsdir>`) |
| `loopcheck.py` | prints frame-to-frame differences of a loop sheet, including 35 -> 0 |
| `preview.py` | quick previews of raw frames over grey / navy / gold backgrounds |
