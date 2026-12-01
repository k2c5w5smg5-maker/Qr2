# Skweepy Cheep - "celestial" art assets

Pre-rendered 3D art for the celestial look: oscillator 1 is the All-Seeing Eye, oscillators 2 and 3
are the two "biblically accurate" angels (an Ophan and a Seraph); knobs, toggles and fader caps are
filmstrips. Everything except the sky is PNG **RGBA with straight (non-premultiplied) alpha** on a
transparent background. Sprite sheets are laid out **left-to-right, top-to-bottom**; frame `i` sits at
column `i % cols`, row `i / cols`. Unused cells are fully transparent. The three loop sheets are 6 x 6;
their frame size is simply `imageWidth / 6` (eye 512 px, angels 448 px). Each being fills its frame
to about 95 % of the half-width (10-12 px of empty margin per side, ~2.5 % of the frame width) and
never touches the edge.

| File | Size (px) | Frames | Cell | Grid | Bytes |
|---|---|---|---|---|---|
| `knob.png` | 1440x1584 | 101 | 144x144 | 10 x 11 (cells 101-109 empty) | 1596848 |
| `orb.png` | 192x96 | 2 | 96x96 | 2 x 1 (0 = off, 1 = on) | 18470 |
| `fader_cap.png` | 72x40 | 1 | 72x40 | single image | 3423 |
| `eye.png` | 3072x3072 | 36 (loop) | 512x512 | 6 x 6 | 6721947 |
| `ophan.png` | 2688x2688 | 36 (loop) | 448x448 | 6 x 6 | 7314857 |
| `seraph.png` | 2688x2688 | 36 (loop) | 448x448 | 6 x 6 | 7711756 * |
| `sky.jpg` | 2480x1952 | - | - | JPEG, quality 85, RGB | 167603 |
| `contact.png` | 1560x2110 | - | - | reviewer sheet only (8-bit palette PNG, no alpha needed) | 743063 |

\* Stored as 8-bit RGBA (PNG colour type 6) like the others, but the colours were reduced with
libimagequant (seraph: 160 colours, dithered) to keep the sheet under 8 MB; truecolour it would be
9.8 MB. The difference is not visible at display size (checked side by side at 2x zoom).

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

**eye.png** - THE ALL-SEEING EYE (oscillator 1), 36 frames of 512x512 (meant to be shown at ~420 px). A realistic eye (white sclera with faint veins, amber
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

**ophan.png** - ANGEL ONE, the Ophan, 36 frames of 448x448 (meant to be shown at ~360 px). Three
nested gold wheels (engraved bands with a groove along each face and rim) tumble around a core of
white-gold light with a slowly turning starburst, and **every wheel is lined with eyes**: 24 free
(socket-less) eyes ride in their wheel's plane on a concentric lane hugging the wheel's inner edge -
11 on the big wheel, 8 on the middle one, 5 on the small one, irregularly spaced - so they trace the
rings and turn with them as the wheels tumble through each other. Along its lane each eye slides at its
own pace with a slight hover and bob, so gaps open and close: on the big wheel the eyes drift back and
forth (some clockwise, some counter-clockwise at any moment), on the middle wheel they make one net turn
one way per loop, on the small wheel one net turn the other way. **Every eye has a different iris
colour**: sapphire, emerald, amber, violet, crimson, teal, gold, hazel, ice blue, rose, jade, magenta,
copper, cobalt, chartreuse, turquoise, lilac, orange, ruby, aquamarine, indigo, honey, silver and
scarlet, arranged so that neighbouring eyes clearly differ. Each eye has a white sclera, a saturated
iris with radial fibres and a faint inner glow, a dark pupil, a glossy wet highlight and gold lids with
a dark lash line; eyeball radius is about 17 px on the big wheel, 15 px on the middle and 10 px on the
small one. Every eyeball turns to look at the viewer (clamped to 40 degrees in its lids) and about half
of them blink once at random moments.
36-frame seamless loop: each wheel makes exactly one full turn per loop about an axis lying in its own
plane (outer: vertical, middle: horizontal, inner: diagonal), 60 degrees out of phase so they are never
face-on or edge-on at the same time; every eye's position along its lane is a whole number of turns
plus whole-cycle sines, the hover / bob / wobble / pupil terms are whole-cycle sines, and no blink
straddles the loop boundary, so frame 35 flows into frame 0. No eye ever touches a wheel or an eye on
another wheel: the three lanes lie in separate radial shells between the wheels (a wheel only occupies
its own radial band, whatever its orientation); eyes on the same lane keep their order and their
clearance and the frame margin are verified over 360 time steps before rendering.
The iris hues are the only strongly coloured parts; a run-time hue rotation shifts them all together
(they stay different from each other).

**seraph.png** - ANGEL TWO, the Seraph, 36 frames of 448x448 (meant to be shown at ~360 px). Six white-gold feathered wings (two raised, two spread, two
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
frames, the fader cap, six frames of each loop, and a rough mock-up of everything composited on the sky at the plug-in's
display sizes (eye ~420 px, angels ~360 px on the 1240x976 design, shown at 50 %).

## Using them in the plug-in

- Knob: `frame = juce::roundToInt (value01 * 100)`; source rect `x = (frame % 10) * 144`,
  `y = (frame / 10) * 144`. Draw at 144 px (or scale down; the art has ~10 px margin).
- Orb: frame 0 = off, frame 1 = on (96x96 each).
- Loops: 36 frames, 6x6; eye 512x512 (show at ~420 px), ophan and seraph 448x448 (show at
  ~360 px). Frame size = image width / 6. Designed for about 12-15 fps (2.4-3 s per loop).
  Frame 35 -> frame 0 is continuous.
- Tinting: the eye and the seraph are mostly neutral gold / ivory / white so a run-time hue rotation
  recolours them cleanly; the emissive cores are warm white. Their irises are amber. The ophan's 24
  irises are deliberately multicoloured and rotate with the hue shift.
- Glow is baked into the alpha channel (straight alpha), so draw with normal alpha blending; additive
  blending is not needed.

## How they were made

All 3D assets were rendered headless with **Blender 4.0.2, Cycles on the CPU**, no denoiser (this
build has no OpenImageDenoise), fixed noise seed (`use_animated_seed = False`, so static parts do not
shimmer between frames), filter 1.2 px, indirect clamp 6 (3 for the orb), film transparent. Frames are
written as linear multilayer OpenEXR (Combined + Emit passes) and finished in Python/numpy:

1. a bloom (radii scaled with the frame size) is built from the **Emit pass only** (so it glows around emissive parts while metal and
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
| eye | 512x512 | 112 | orthographic, glass cornea over a recessed iris disc |
| ophan | 448x448 | 128 | 24 linked-duplicate eyes with per-object iris materials on lanes along the wheels; clearance verified, gaze solved per frame |
| seraph | 448x448 | 96 | 6 wings x 33 feathers, 24 wing eyes, curve-based Metatron cube |

The sky is fully procedural numpy (`sky.py`): 1/f^beta FFT noise for three cloud layers, rim lighting
from the density gradient toward the light, crepuscular rays as a radial blur of the light leaking
between the high clouds, a few hundred faint stars, then a soft blur and vignette on the lower part.

## Source

`source/` holds every script; `source/run_all.sh [workdir] [assetsdir]` re-creates the whole set
(creates a venv with numpy, Pillow, OpenEXR, scipy, imagequant; about 50 minutes on 4 CPU cores).

| Script | Role |
|---|---|
| `common.py` | Blender helpers: render setup, studio world, lights, camera, materials, lathe, baking modifiers |
| `eyes.py` | eye shader (iris fibres, pupil, veins), glass cornea, rotating eyelid shells, cloning, gaze |
| `knob.py`, `orb.py`, `fader.py` | control scenes (`blender -b --factory-startup -P knob.py -- <rawdir> all 96`) |
| `eye.py`, `ophan.py`, `seraph.py` | the three beings (`-- <rawdir> all <samples> <res>`, e.g. `all 112 512`; a frame list such as `0,17` renders a subset) |
| `post.py`, `presets.py` | EXR reading, bloom, AgX tone map, straight alpha, per-asset settings |
| `build.py` | assembles the sprite sheets from the raw EXR frames (`build.py <rawdir> <assetsdir>`) |
| `sky.py` | the background (`sky.py <out.jpg>`) |
| `contact.py` | the contact sheet (`contact.py <assetsdir>`) |
| `loopcheck.py` | prints frame-to-frame differences of a loop sheet, including 35 -> 0 |
| `preview.py` | quick previews of raw frames over grey / navy / gold backgrounds |
