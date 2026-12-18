# Skweepy Cheep

A breath-driven synthesizer plug-in (VST3, plus a standalone app) made for the Berglund NuRAD
wind controller. Plug the NuRAD in and play: breath, slurs, the bend pads, the vibrato lever,
bite-sensor glide and the lip sensor all work with factory settings and nothing to map. It also
plays from a MIDI keyboard, MPE controllers, the on-screen keyboard (mouse or touch) and the
computer keys.

- **One face**: an animated tongue and two angels over a sky, with every control on it. The beings play too: drag or
  tap their eyes, wings, rings, lips and tongue to change the sound (see [Touch the angels](#touch-the-angels)). The **SOUND** button at the
  top right opens the sound page (LFO, Growl, Breath & MIDI, Poly and the output scope); **CLOSE** goes back.
- **The tongue is a wavetable synth** (oscillator 1): 16 tables (Basic Shapes, Pulse Width, Harmonic Sweep, Vowels,
  Choir, Glass, Hard Sync, Wavefold, Bass Growl, ...) in a large square window. **Position** picks the frame (drag
  or scroll the window), an envelope set to **Position** moves through the table on every note, and **Voices**
  (1 to 4) with **Spread** stacks detuned copies for width.
- **The two angels** (oscillators 2 and 3) play sine, triangle, saw, square or a wave you draw in their square
  windows, each with **Spread**, a detuned twin.
- **A shape library**: the **SHAPES** button under each window saves the wave (or the tongue's current frame) as a
  named shape, loads a saved shape into any angel, and deletes shapes. Shapes are shared by every project.
- **Grid envelopes, four per oscillator**: each oscillator has its own filter and four envelopes that all run on every
  note. Under each oscillator a grid shows one of them (pick it in the drop-down); draw it with points, bend the
  segments, set a sustain point and a loop, sync it to the tempo (stutters, gates, wobbles). Each envelope moves its
  oscillator's **Cutoff**, **Resonance**, **Pitch**, **Level** or **Growl** (or the tongue's wavetable **Position**) by its
  **Amount**. The **LIBRARY** button saves, loads and deletes named envelopes, shared by every project.
- **Shape it**: a switchable filter (24 dB ladder, 12 dB low-pass, band-pass, high-pass, notch, and **Vowel**, which
  sings u-o-a-e-i as the cutoff moves; every oscillator runs through its own), **Grit** (drive and wave-folding),
  **Growl** (a sine at a ratio of the note that bends every oscillator's phase, for snarls and talk), noise, an amp
  ADSR and the grid envelopes, an **LFO** (six
  shapes, free or synced to the host from 2 bars to 1/32, retrigger, fade-in delay) to cutoff, pitch, volume, pulse
  width and Growl, flanger, delay, reverb, master volume.
- **Breath everywhere**: breath (CC 2 from the NuRAD) drives loudness and brightness, so blowing harder brightens the
  tone like bow pressure.
- **Init is a plain sine.** Over 60 factory presets: the classic ladder-filter bass **Bassist**, wobbles and growls
  (Wub Bass, Vowel Yoi, FM Growl, ...), keys, strings, winds, plucks and bells on the tongue's wavetables (FM Piano,
  FM Strings, FM Wind Lead, FM Ukulele, FM Chime, ...; the old names are kept), organs on drawn waves (House Organ,
  Gospel Organ), Reese Bass, Sharkfin Pluck, and grid-envelope sounds (Stutter Saw, Table Wobble, Drop Growl) and more.
- **Presets**: save your own, step through them, and compare two sounds with the A and B buttons.
- **Macros**: four macro knobs; click **MAP**, then click any knob to assign it (it lights in the macro's colour),
  and **DONE**. The count under each macro opens its list of targets.
- **See the sound**: the tongue shows its table and lit frame, every angel shows its wave and you draw on it to change it;
  a live oscilloscope shows the output.
- **Demo tracks** made entirely with Skweepy Cheep (drums are public-domain samples) are in [demo/](demo/).

![Skweepy Cheep](docs/screenshot.png)

## Touch the angels

The tongue and the two angels are instruments too. Point at a part and it lights up and says what it plays; drag it
**up and down** for one thing and **sideways** for another (hold Shift for fine moves), **tap** it for its own trick, and
**double-click** to put both back. Touching a part switches on whatever it needs to be heard (its oscillator, the
filter, the LFO, the flanger or the delay). While a macro is being mapped, clicking a part maps its up-and-down control.

| Being | Part | Up and down | Sideways | Tap |
|---|---|---|---|---|
| The tongue | **Tongue** | wavetable Position | Fine tune | jump through the table |
| | **Lips** | filter Cutoff | Resonance | next filter type (Vowel sings) |
| | **Triangle** | Grit | filter Drive | step the grit |
| | **Rays** (between the triangle and the ring) | LFO sweeping the filter | LFO speed | step the sweep |
| | **Ring** | Voices (1 to 4) | Spread | one more voice |
| The ophan (II) | **Eyes** (round the wheel) | vibrato (the mod wheel) | vibrato speed | step the vibrato |
| | **Golden wheel** | Pitch in semitones | Fine tune | a fifth, an octave up, an octave down |
| | **Inner wheel** | Growl | Growl ratio | step the growl |
| | **Light** (the heart) | Level | Spread (its detuned twin) | next wave |
| The seraph (III) | **Eye** | breath Noise | Level | next wave |
| | **Upper wings** | Reverb | Spread (its detuned twin) | step the reverb |
| | **Middle wings** | Flanger depth | Flanger mix | flanger on or off |
| | **Lower wings** | Delay mix | Delay time | delay on or off |
| | **Halo** | Pitch in semitones | Fine tune | a fifth, an octave up, an octave down |

![Touching the angels](docs/screens/skweepy-touch.png)

## Poly and the mod wheel

Angel II and the tongue are polyphonic with **Poly** on: each held key gets its own voice with its own
envelopes and filter, up to eight. Angel III and the noise follow the newest note. A wind controller still plays one legato
line. The **MOD** wheel beside the keyboard (or CC1) adds vibrato and, as set on the sound page, brings in the LFO, opens the
filter or adds Growl.

## Kiwibird, the wavetable synth

This project also builds **Kiwibird**, a second plug-in.
- **Oscillators:** three wavetable oscillators (16 built-in tables, or your own .wav), each with two warps and 16-voice unison, plus a mono bass
  oscillator that keeps the low end tight.
- **Shaping:** two filters with 14 types, four envelopes, four LFOs, four macros and a 24-slot mod matrix.
- **Effects:** an effects rack (distortion, chorus, phaser, flanger, EQ, compressor, delay, reverb).
- **Presets:** 75 factory presets.

Read [the Kiwibird guide](docs/WAVETABLE.md). The downloads are `Kiwibird-macOS.zip`, `Kiwibird-Windows.zip` and `Kiwibird-Linux.tar.gz`,
next to Skweepy Cheep's.

## Bittern, the mono bass synth

This project also builds **Bittern**, a third plug-in: a monophonic bass synth for drops. It plays from a keyboard, a piano roll or a
wind controller.
- **Twelve envelopes you draw by hand** move the pitch, the level, the tone and three frequency bands in time with the song. Each has
  a shape library, Warp, Loop, attack, release, rate, drift and amount.
- **Four modifiers** (depth, offset, smooth, contrast) reshape all twelve at once.
- **32 engines and 999 seeds:** an engine is a kind of bass; a seed is a variation of it.
- **Pitch impact, pitch drop, octave jump and glide** with separate rise and fall times.
- **Wavetable only:** Advanced opens the wavetable synth under the hood (16 tables, up to 4 voices, a sub) with a 12-type filter,
  LFO, ring mod, distortion and flanger.
- **300 factory presets** in thirteen groups: Bass, 808 + Sub, Reese, Wobble, Growl, Riddim, Neuro, Talk, Pluck, Stab, Sequence, FX
  and the 32 Classic ones from before (moved onto the wavetable). The checks make sure no two sound alike.

Read [the Bittern guide](docs/BITTERN.md). The downloads are `Bittern-macOS.zip`, `Bittern-Windows.zip` and `Bittern-Linux.tar.gz`.

## Mockingbird, the two-sound hybrid synth

This project also builds **Mockingbird**, a fourth plug-in: it makes one sound out of two.
- **Each sound is taken apart** into an attack sample, its cycles (the recording cut at every repeat of its wave), a pitch curve and an
  amp curve.
- **The cycles are morphed** into one new wave whose harmonics lie between the two sounds'. You also choose, part by part, how much of each sound's pitch curve, amp curve and attack to use.
- At half-way you hear one in-between sound, not the two played together. Layer, Alternate and Splice are there as other ways to combine the cycles.
- **Blend:** one slider from A to B for every part, moved over the length of each note, by velocity, across the keyboard, or by hand on an
  XY pad (X: timbre, Y: movement). Advanced keeps the per-part control. Files are analysed in the background, so loading never stutters.
- **Sounds:** six built in, or drop in your own recordings. 20 factory presets, 16 voices.

Read [the Mockingbird guide](docs/MOCKINGBIRD.md). The downloads are `Mockingbird-macOS.zip`, `Mockingbird-Windows.zip` and
`Mockingbird-Linux.tar.gz`.

## Woodpecker, the stutter effect

This project also builds **Woodpecker**, a fifth plug-in and the first effect: a beat repeater.
- **Two large knobs:** STUTTER is how long the repeated piece is (1/64 to 1 bar), REFRESH is how often a new piece is grabbed.
- **Four moves** over each refresh: roll (faster or slower), pitch (climbing or falling), reverse and tape stop.
- **24 small effects** in eight rows of three, from Gate and Sidechain to Reverb and Limiter. Each has an Advanced tab: a control
  of its own, plus mix, trim, a tempo-synced motion LFO and a build across each refresh.
- **Three ways to trigger it:** always, while a key is held, or with each key as a stutter length.
- **A words box** that sets the controls from plain words, a die, MIDI learn and 54 factory presets.

Read [the Woodpecker guide](docs/WOODPECKER.md). The downloads are `Woodpecker-macOS.zip`, `Woodpecker-Windows.zip` and
`Woodpecker-Linux.tar.gz`.

## Magpipes, the bass house wavetable synth

This project also builds **Magpipes**, a sixth plug-in: a polyphonic wavetable synth for bass house, with its feature set modelled on
Massive X's.
- **Eight wavetable oscillators** with ten ways to read a table, **two phase modulators**, **two noise sources** (twelve types), **three
  inserts** (eleven types), a **filter** with nine types, its own FM input and **feedback**, in one of six routings or patched freely
  on a grid (modulators can be patched in as audio).
- **Eight modulators** (envelopes, exciters, LFOs, Switcher LFOs), **three performers** (drawn step patterns, switched from the keys),
  **four trackers**, **sixteen macros** and a 32-row matrix.
- **Three effects**, unison up to eight voices with chords, MPE, and breath from a NuRAD with nothing to set up.
- **300 thick, layered factory presets** in twenty families: organ basses, Reeses, donks, wobbles, talk basses, growls, stabs, garage keys, leads,
  pads and more.
- **Everything on one screen**: a tile for each part, and a pop-up with all of its controls. Undo and redo. The window is a flying
  saucer from an old science-fiction film, with the waves drawn in its glass dome.

Read [the Magpipes guide](docs/MAGPIPES.md). The downloads are `Magpipes-macOS.zip`, `Magpipes-Windows.zip` and `Magpipes-Linux.tar.gz`.

## Songbird, voice to MIDI

This project also builds **Songbird**, a seventh plug-in: sing, hum or beatbox into a microphone and it plays your instruments, in the
spirit of Dubler 2.
- **Pitch to notes** in about 20-30 ms, locked to a key and scale (fifteen scales, or let it find the key from your singing), with
  stickiness so a wobbly voice holds its note, octave and transpose, legato or retrigger, and accents from how hard you sing.
- **Chords from one voice** (fourteen chord types and four voicings), and **pitch bend** that follows your voice between notes.
- **Eight trigger pads** for beatboxing: kick, snare and hat work straight away; teach any pad your own sound with five examples.
  Hum the bass and beatbox the drums at once.
- **Four controllers** from your voice: loudness, brightness, vowel, pitch or noise, to any CC.
- A simple **built-in sound** and drum kit, so you hear something with nothing else set up, and 21 ready-made setups.
- **Voice memos to MIDI**: open or drop a recording (M4A, WAV, MP3, AIFF, FLAC) and get a MIDI clip in your key, tuning
  corrected, with a tempo and grid; save it or drag it into your DAW.
- The standalone app makes a **"Songbird" MIDI port** on Mac and Linux, so any track in Ableton can play from your voice.

Read [the Songbird guide](docs/SONGBIRD.md). The downloads are `Songbird-macOS.zip`, `Songbird-Windows.zip` and `Songbird-Linux.tar.gz`.

## Lyrebird, the effect rack

**Lyrebird** is the second effect: a rack of eight slots in a chain, each holding any of **62 effects** or **31 defects**.
- **Effects** in ten groups: filters and EQ, dynamics (compressor, limiter, gate, multiband, pump...), drive (saturation to bitcrusher),
  modulation (chorus, flanger, phaser, rotary, frequency shifter...), seven delays, seven reverbs (shimmer, gated, reverse...), pitch,
  stereo tools and a granular cloud.
- **Defects**: broken gear as effects. Chewed tape, a warped or scratched record, worn VHS, a skipping CD, a corrupt file, a laptop that
  can't keep up, low-bitrate streams, Bluetooth out of range, a dying battery, a loose cable, ground hum, a blown speaker, mic feedback,
  a kicked spring reverb, water damage, a dropped call, a broken radio, a walkie-talkie and more.
- Drag a slot's grip to reorder the chain; every slot has its own switch and mix, and its six knobs change with what it holds.
- 83 factory presets, a die for random effects and **WRECK** for random defects, MIDI learn and the LUFS controls.

Read [the Lyrebird guide](docs/LYREBIRD.md) for every effect and defect. The downloads are `Lyrebird-macOS.zip`,
`Lyrebird-Windows.zip` and `Lyrebird-Linux.tar.gz`.

## Nightjar, the FM synth

**Nightjar** is an FM synth with the features of the big 8-operator FM synths.
- Six FM operators, a saturator/noise operator and a filter operator, all in one 8 x 8 matrix with feedback on the diagonal.
- 32 waves, ratios or fixed frequencies, and key and velocity scaling for every operator.
- Ten 8-point envelopes with loops, two LFOs and a 12-slot mod matrix.
- A 16-step arpeggiator, morphing between four stored sounds on an X/Y pad, and four Lyrebird effect slots.
- DX7 import: drop a `.syx` bank or single voice on it, and all 32 DX7 algorithms play.
- 145 levelled factory presets, an Easy page of eight macros, and the LUFS controls.

Read [the Nightjar guide](docs/NIGHTJAR.md). The downloads are `Nightjar-macOS.zip`, `Nightjar-Windows.zip` and
`Nightjar-Linux.tar.gz`.

## Loudness (LUFS) in every plug-in

Every plug-in has the same LUFS pill in its top bar: it shows the short-term loudness and opens a panel with a
BS.1770 / EBU R128 meter (momentary, short-term, integrated, true peak), AUTO LEVEL to a target loudness, output trim
and a true-peak limiter. The settings stay put when you change presets. Read [the loudness guide](docs/LOUDNESS.md).

## The look

All nine plug-ins have one look, for the night: black glass, soft light, round dials with a lit arc and pill-shaped buttons. Each
keeps its own colour: gold for Skweepy Cheep (under a night sky), kiwi green for Kiwibird, neon purple with white controls for
Bittern, amber and blue for Mockingbird, forest green and grains for Woodpecker, a chrome flying saucer in deep space for Magpipes,
canary yellow on deep blue for Songbird, copper on brown-black for Lyrebird (its defects glow rust red), and amber on indigo for Nightjar.

## Guides

- [Using it in Ableton Live](docs/ABLETON.md): install, set up, troubleshoot.
- [How it reads the NuRAD](docs/NURAD.md): what each NuRAD control does in every plug-in, and why no setup is needed.
- [Kiwibird](docs/WAVETABLE.md): the wavetable synth.
- [Bittern](docs/BITTERN.md): the mono bass synth.
- [Mockingbird](docs/MOCKINGBIRD.md): the two-sound hybrid synth.
- [Woodpecker](docs/WOODPECKER.md): the stutter effect.
- [Magpipes](docs/MAGPIPES.md): the bass house wavetable synth.
- [Songbird](docs/SONGBIRD.md): voice to MIDI.
- [Lyrebird](docs/LYREBIRD.md): the effect rack, with every effect and defect listed.
- [Nightjar](docs/NIGHTJAR.md): the FM synth, with DX7 import.
- [MAP](docs/MAPPING.md): connect a controller, an LFO or an envelope to any control, in every plug-in.
- [Loudness](docs/LOUDNESS.md): the LUFS meter, auto level and limiter in every plug-in.
- [The error log](docs/ERROR-LOG.md): what every plug-in records for debugging, where the file is, and how to open it.

## Getting the plug-in

Every push builds it on GitHub for macOS (universal: Apple silicon and Intel), Windows and Linux.
Open the repository's **Actions** tab, pick the latest green **Skweepy Cheep** run and download
`SkweepyCheep-macOS.zip` (or `SkweepyCheep-Windows.zip`) from the Artifacts list at the bottom.
The [Ableton guide](docs/ABLETON.md) covers installing it.

Presets are stored per user:

| | |
|---|---|
| macOS | `~/Library/Audio/Presets/Skweepy/Skweepy Cheep/` |
| Windows | `Documents\VST3 Presets\Skweepy\Skweepy Cheep\` |
| Linux | `~/.config/Skweepy/Skweepy Cheep/Presets/` |

Each preset is one `.skweepy` file that contains everything, including the three drawn waves and
the macro mappings, so presets can be copied between computers.

## Building it yourself

Needs CMake 3.22+ and a C++17 compiler (Xcode, Visual Studio 2022, or GCC/Clang). JUCE 8.0.4 is
downloaded automatically.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

The plug-in ends up in `build/SkweepyCheep_artefacts/Release/VST3/`, the app in `Standalone/`.
An Audio Unit can be added on macOS with `-DSKWEEPY_AU=ON`; for Ableton Live use the VST3.
On Linux install the JUCE dependencies first: `libasound2-dev libx11-dev libxext-dev libxrandr-dev
libxinerama-dev libxcursor-dev libfreetype6-dev libfontconfig1-dev libgl1-mesa-dev`.

## Selling it

JUCE is made for commercial plug-ins. To sell Skweepy Cheep closed-source, get a JUCE commercial
licence: there is a free tier for individuals and small companies below a yearly revenue limit,
and paid tiers above it (current terms at juce.com). The alternative is publishing the source under
the AGPLv3. Steinberg's VST3 SDK terms also apply to VST3 builds; check them for the SDK version
JUCE bundles.

For a smooth Mac install, sign and notarise the release with an Apple Developer ID so buyers don't
need the quarantine step described in the Ableton guide.

## How the code is organised

```
Source/
  dsp/            the sound engine, plain C++ with no framework (unit-tested on its own)
    SynthEngine.h   the voice: oscillators -> filter -> amp -> flanger -> delay
    Filters.h       ladder and state-variable filters      Adsr.h      the amp envelope
    Envelope.h      the grid (breakpoint) envelopes: shapes, sustain, loops, tempo sync
    Wavetable.h     band-limited table from a drawn wave    WaveFromSample.h  one cycle from a recording
  wt/WtLibrary.h    the 16 built-in wavetables (shared with Kiwibird)
    Effects.h       flanger, delay, 2x decimator, limiter
  midi/MidiRouter.h NuRAD-aware MIDI: breath detection, slurs, glide, pitch bend, MPE
  Parameters.*      every parameter: id, range, default, display text
  PluginProcessor.* ties it together: parameters, macros, the shape library, saved state
  PresetManager.*   preset files and the A/B slots       FactoryPresets.h  built-in sounds
  EditorHost.h      the small interface the editor talks to
  ui/               the editor (celestial face, wavetable and wave windows, shapes, sound page, scope, keyboard, presets, macros)
  StandaloneApp.cpp standalone app that opens MIDI devices by itself
  lyre/             Lyrebird: LyreDsp.h (building blocks), LyreUnits.h (the catalogue of effects and defects), LyreSlot.h (one slot),
                    LyreEngine.h (the rack), parameters, presets, processor and ui/ (plain C++ up to the engine)
Tests/            EngineTest, MidiRouterTest (simulated NuRAD data), LyreTest (every effect and defect)
Tools/            PluginCheck (end-to-end test + audio demos), Snapshot (editor to PNG), UiPreview
```
