# Kiwibird

Kiwibird is Skweepy's wavetable synthesizer (VST3 and a standalone app, for macOS, Windows and Linux). It has three wavetable
oscillators, plus an extra **mono bass oscillator** that only plays the bass note. That keeps the low end tight under big chords.

- [Installing](#installing)
- [The sound, in signal order](#the-sound-in-signal-order)
- [The editor](#the-editor)
- [Your own wavetables](#your-own-wavetables)
- [Modulation](#modulation)
- [Effects](#effects)
- [Presets](#presets)
- [Wind controllers and MPE](#wind-controllers-and-mpe)
- [CPU and quality](#cpu-and-quality)

## Installing

Download `Kiwibird-macOS.zip` (or the Windows / Linux one) from the latest build and follow `READ-ME-FIRST.txt` inside it.
On a Mac, double-click **Install Kiwibird.command**, then in Ableton Live turn on *Use VST3 Plug-In System Folders* and Rescan. Kiwibird is under
*Plug-Ins > VST3 > Skweepy > Kiwibird*. Kiwibird used to be called "Skweepy Wavetable". The installer removes that old copy, and projects
that used it open with Kiwibird.

## The sound, in signal order

```
 Osc A ─┐
 Osc B ─┼─ Filter 1 ─┐                                     ┌─ Distortion → Chorus → Phaser → Flanger → EQ → Compressor → Delay → Reverb → out
 Osc C ─┤            ├─ (parallel, or Filter 1 → Filter 2) ┤
 Noise ─┴─ Filter 2 ─┘                                     │
 Bass oscillator (mono, the lowest/last note) ─────────────┘
```

**Oscillators A, B, C.** Each one plays a wavetable: a stack of single-cycle waves (frames). *Position* scans through the frames.
- **Tables.** There are 16 built-in tables: Basic Shapes, Pulse Width, Harmonic Sweep, Spectral Tilt, Vowels, Choir, Digital FM, Drawbar Organ, Glass,
  Hard Sync, Wavefold, Stairs, Odd to Even, Random Phase, Bass Growl and Resonant Sweep. **User Wavetable** plays one you loaded (see below).
- **Two warps per oscillator.** They reshape the wave as it plays:
  - shape warps: Bend +/−/±, Asym +/−, PWM, Sync, Mirror, Flip, Quantize, Fold, FM (self);
  - cross-modulation warps: FM, AM and RM from the previous oscillator (A takes C, B takes A, C takes B). An oscillator still runs as a
    modulator at a very low level, but not at level 0.
- **Unison.** Up to 16 voices, with detune, blend (centre against side voices) and stereo spread.
- **Also:** octave, semitone, fine, pan, start phase and phase randomness.

**Noise.** White, pink or brown, with level and pan.

**Bass oscillator.** A monophonic oscillator that follows one note of whatever you play (the last note, or the lowest).
- **Shapes:** Sine, Triangle, Saw, Square, Pulse 25%, Sine + Octave, Reese.
- **Controls:** octave (−1 by default: it sounds an octave under the keys), its own glide, drive, tone, attack and release.
- **Lowest frequency.** A floor: notes below it fold up an octave.

**Filters 1 and 2.**
- **Types:** Ladder LP 24, Low-pass 12/24/6, High-pass 12/24/6, Band-pass 12/24, Notch, Peak, Vowel, Comb + and Comb −.
- **Controls:** cutoff, resonance, drive, mix and key tracking.
- **Routing.** Each filter takes any of A, B, C and noise. Run the two filters in parallel, or in series with *Filters in Series*.

**Voices.**
- Poly (up to 16 voices), Mono or Legato.
- Glide: Off, Always, or Legato only.
- Bend range up to 24 semitones, and velocity sensitivity.

## The editor

The window resizes freely (drag the corner) and keeps its shape.

- **Header.**
  - The preset browser: arrows, plus a menu with Init, the factory presets, your presets, *Save as…* and *Delete*. A `*` after the name means the sound has been edited.
  - Save, master volume, the quality switch and a level meter.
- **OSC page.** Everything that makes the sound:
  - the three oscillators, each with a picture of its wavetable (the current frame highlighted) and a **Load…** button for your own tables;
  - noise and the bass oscillator;
  - the two filters with a picture of the response, the A / B / C / N source buttons and the *Serial* switch;
  - the envelopes and the LFOs (the 1–4 tabs pick which one you're editing), with pictures of their shapes;
  - the four macro knobs.
- **MOD page.** The 24-slot modulation matrix, in two columns.
- **FX page.** The effects, in signal order, each with an on switch and, where it helps, a picture (distortion curve, EQ curve, compressor curve).
- **GLOBAL page.** Voicing (voices, voice mode, glide, bend range, velocity, tune, mod wheel, quality), the Wind controller box
  (see [Wind controllers and MPE](#wind-controllers-and-mpe)) and About.
- **The keyboard** along the bottom (C1 upwards) plays the synth with the mouse.

Double-click any knob to reset it. Hover over a control to see its full name. Every control can be automated from the DAW.

## Your own wavetables

Click **Load…** on an oscillator and pick a `.wav`, `.aif` or `.flac` file. Kiwibird reads it in one of two ways:

- **A multi-frame wavetable.** It is cut into frames of 2048 samples, the size Serum and most wavetable packs use, up to 256 frames.
  Position scans through them.
- **One single cycle of any length.** A file that doesn't divide into 2048-sample frames and is at most 4096 samples long is
  taken as one cycle and stretched to 2048 samples.

Each frame is band-limited when it is loaded, so high notes don't alias, and frames are level-matched.

Loading a table selects **User Wavetable** in that oscillator's table menu. Kiwibird keeps the table itself, not just its file name, inside the
DAW project and inside your saved presets. Moving or deleting the original file loses nothing.

## Modulation

Four **envelopes**:
- Stages: delay, attack, hold, decay, sustain, release.
- Envelope 1 is the amplitude; the other three are free to use.

Four **LFOs**:
- Shapes: Sine, Triangle, Saw Up, Saw Down, Square, Random, Smooth Random.
- Free rate in Hz, or synced from 8 bars to 1/32 (triplets and dotted values included).
- Modes:
  - *Free*: keeps running across notes, locked to the song position when the DAW plays;
  - *Retrigger*: restarts with each note;
  - *One-shot*: runs once.
- Rise, smoothing, start phase, and unipolar or bipolar.

**Macros 1 to 4** are knobs to map anything to; the DAW can automate them.

The **matrix** has 24 slots. Each slot has a source, a destination, an amount (±), a bipolar switch and an optional **aux** source that scales it
(for example "LFO 1 → Osc A Position, scaled by the mod wheel").
- **Sources:** the envelopes, the LFOs, the macros, velocity, key, mod wheel, pitch bend, aftertouch and random (per note).
- **Destinations:**
  - master volume and pitch;
  - for each oscillator: level, pan, pitch, fine, position, both warps, detune, blend and spread;
  - noise level;
  - for each filter: cutoff, resonance, drive and mix;
  - LFO rates;
  - bass level, pitch and drive.

## Effects

Every effect has an on switch and fades in and out without clicks. An effect that is off costs no CPU.

| Effect | Controls |
|---|---|
| Distortion | Type: Tube, Soft Clip, Hard Clip, Diode, Fold, Bit Crush, Downsample. Drive, tone (a low-pass after it), mix. Level is roughly compensated as drive goes up |
| Chorus | Rate, depth, delay (2–30 ms), mix. Three voices, stereo |
| Phaser | Rate, depth, centre frequency, feedback, mix. Six stages, stereo |
| Flanger | Rate, depth, feedback (±), mix |
| EQ | Low shelf (gain, frequency), a mid bell (gain, frequency, width), high shelf (gain, frequency) |
| Compressor | Threshold, ratio, attack, release, makeup. **Multiband** squeezes three bands (below 200 Hz, 200 Hz–2.5 kHz, above) separately, for the dense "OTT" sound |
| Delay | Ping-pong. Time in ms, or synced (1/32 to 1/2, triplets and dotted), feedback, mix |
| Reverb | Amount, size, damping, width |

## Presets

Kiwibird comes with 148 factory presets:

- **Bass:** Reese Wobble, Growl Bass, Sub Pressure, Acid Square, Digital Grind, Fold Bass, Rubber Bass.
- **Leads:** Sync Lead, Super Saw, Pulse Lead, Vocal Lead, Fold Screamer, Digital Pluck Lead.
- **Pads:** Glass Pad, Choir Pad, Evolving, Warm Strings, Dark Drone.
- **Keys and plucks:** Drawbar Organ, FM Bell, Pluck Sweep, Digital Keys, Glass Marimba.
- **Textures:** Wobble Texture, Sweeper, Rhythmic Gate, Organ and Bass, Rave Stab.
- **EDM:** Festival Supersaw, Big Room Pluck, Hoover Lead, Pumping Chords, Drop Growl, Sub Drop, and a kit (Wavetable Kick, Wavetable Clap, Wavetable Hat, Noise Riser).
- **Dubstep:** Yoi Bass, Robot Talk, Tearout Wobble, Metal Grinder, Machine Gun, Screech, Iron Lead, Metal Stab, and a kit (Dubstep Kick, Dubstep Snare, Metal Hat, Drop Impact).
- **Modern house:** Modern Kick, Modern Clap, Modern Hat, Modern Bass, Glass Pluck, Silk Chords.
- **Party electro:** Party Lead (a gliding mono lead; Macro 1 closes its filter), Dirty Electro Bass, Party Stab, Stomp Kick, Party Clap, Open Hat, Hey Stab, Party Siren.
- **The celestial set** (59 sounds for slow, wide, late-night tracks; no drums):
  - *Basses:* Velvet Sub, Halo Wobble, Liquid Growl, Purr Bass, Neuro Silk, Glide 808, Formant Yawn, Stair Stepper, Sync Snarl, Deep Pulse.
  - *Leads:* Starlight Lead, Silk Whistle, Siren Angel, Neon Sync, Crystal Saw, Talk Lead, Fold Flute, Odd Lead, Laser Harp, Square Glide.
  - *Pads:* Heaven Pad, Aurora, Angel Breath, Velvet Strings, Glass Cathedral, Night Drone, Vox Cloud, Organ Halo, Tilt Swell, Comb Mist, Silver Lining, Warm Blanket,
    Pulse Tide, Breathing Pad, Digital Dawn, Starfield.
  - *Plucks, bells and keys:* Moon Bell, Star Pluck, Silk Keys, Kalimba Sky, Harp Glint, Music Box, Digi Mallet, Vibra Glass, Pizz Pop, Comb Pluck, Gamelan, Sitar, Melodica.
  - *Stabs, voices and effects:* Choir Stab, Ooh Chop, Rave Angel, Reverse Swell, Sparkle Arp, Sky Riser (Macro 1 raises it), Downlifter, Glitch Bits, Wub Stab, Shimmer Hit.
- **The glitch hop set** (16 sounds for slow, half-time bass music):
  - *Basses:* Sine Grit Flip (a mono sine that flips into a gritty square every eighth note, with a very soft wobble), Square Shadow (a sine with a square swelling in on a dotted eighth). Both have a 12-semitone bend range for dives, and Macro 1 opens them up.
  - *Leads:* Hollow Whistle, Ribbon Sync.
  - *Pads:* Fog Choir, Tidal Pad, Moss Strings.
  - *Bell, plucks and chirps:* Rain Bell, Hex Pluck, Water Drop, Bit Scatter.
  - *Effects:* Vapor Riser (Macro 1 raises it), Inhale Swell, Exhale Drop, Prism Hit.
- **Electro house / pop:** Kiwi Arp, Rolling Bass, Sky Chords, Laser Zap, Vocal Chop.
- **The effects rack at work:** OTT Growl (multiband compression and tube drive), Phased Pad, Chorus Keys, Crushed Lead.

The basses are built to sit in 75–200 Hz: play them around F3 to A3, and the bass oscillator adds the octave below.

Your presets are `.skwt` files in:
- macOS: `~/Library/Audio/Presets/Skweepy/Kiwibird`
- Windows: `Documents\VST3 Presets\Skweepy\Kiwibird`
- Linux: `~/.config/Skweepy/Kiwibird/Presets`

Changing presets keeps your **Quality** setting and your **Wind controller** setting.

## Wind controllers and MPE

No setup is needed for a NuRAD, an EWI, a LinnStrument or any other MPE controller.

### A NuRAD or an EWI: plug in and play

Plug in a factory-default NuRAD, load any preset and blow. Kiwibird finds the breath by itself. From then on it plays the
instrument's line as **one legato voice**, whatever voice mode the preset has. Unison, the effects and the modulation matrix
work as the preset set them. [Skweepy Cheep and the NuRAD](NURAD.md) says exactly what a NuRAD sends.

| On the NuRAD | What it sends (factory settings) | What Kiwibird does |
|---|---|---|
| Blowing | Breath as CC 2, every 6 ms. It starts rising about 20 ms before the note-on. | Loudness. No breath = silence. It is smoothed (8 ms), so the 127 steps are not heard. It also opens every low-pass filter that is on: see **Breath bright** below. |
| Starting a note | Note-on; the velocity is taken from the breath. | A tongued note starts the voice, with its envelopes and LFOs. The velocity counts as it does from a keyboard (the Velocity knob). |
| Slurring to another fingering | The new note-on first, the old note-off 2 ms later. | The pitch changes. The envelopes and LFOs carry on, so there is no new attack. |
| Stopping the breath | Note-off; CC 2 falls to 0. | The voice is released. |
| Thumb pitch-bend pads, thumb lever | Pitch bend. | Bends the note. **Bend range** is ±2 semitones by default, the range the NuRAD assumes. |
| Biting the mouthpiece | Glide: CC 65 = 127, then CC 5 = bite pressure. | Slurs glide while you bite. Harder = longer, up to the preset's **Glide time**. Where Glide time is 0, up to 250 ms. No bite = no glide. |
| Lip sensor | CC 1 (CC 4 on older firmware). | Vibrato: 5.5 Hz, up to 35 cents each way at full lip. It also moves whatever the preset connected to the Mod Wheel. |
| Menu changes, panic | CC 7 = 100 and CC 11 = 127; CC 123. | CC 7 and CC 11 change nothing, unless one of them is your breath. CC 123 stops the note. |
| Patch buttons | Program change. | Ignored. |

More to know:

- **The Wind controller setting** is on the GLOBAL page, in the Wind controller box. It is yours, not the preset's: it stays when
  you change presets, and it is saved with the project.
  - **Auto** (the default): everything in the table switches on when breath is found. A keyboard, a piano roll or an MPE
    controller never sends breath, so for them nothing changes.
  - **Off**: never follow the breath. Notes play as from a keyboard. Use it to play keys after a wind controller in the same
    session: once breath has been found, Auto keeps waiting for it.
  - **On**: always a wind instrument. Kiwibird is silent until you blow, even before any breath has arrived.
  - The line under the menu says which way Kiwibird is playing now.
- **Breath bright** (next to it, 50 % by default) sets how far the breath moves the low-pass filters (Ladder LP 24 and
  Low-pass 6/12/24). At 100 % the cutoff moves four octaves between no breath and full breath. At three-quarter breath the
  filter is where the preset put it: softer is darker, harder is a little brighter. 0 % = the breath is loudness only. A sound
  with no low-pass filter switched on is not changed.
- **A preset that glides by itself** (Glide: Always or Legato only) glides its slurs by its own Glide time, with or without the bite.
- **The bass oscillator** follows the same line: one bass note that moves with each slur, glides with a bitten slur, and takes
  its loudness from the breath.
- **Breath on another controller.** CC 2 is used the moment it is seen. Breath sent as CC 11, CC 7, CC 20 or channel aftertouch
  is found after two tongued notes; the first of them plays by its velocity. The 14-bit breath settings are understood.
- **Chords from the NuRAD** (its Poly Play and rotator modes): Kiwibird plays the melody note, the last one sent.
- **Very short sounds** (the hats and claps of the drum kits above all) come out softer than from a keyboard. Their whole length falls
  inside the first rise of the breath.
- The sustain pedal does nothing to the wind line.

### MPE controllers and keyboards

- **LinnStrument and other MPE controllers:** MPE switches on when the controller announces it, or when notes arrive on several
  channels at once. Every note then has its own pitch bend (48 semitones unless the controller says otherwise), its own
  pressure for loudness, and its own slide (CC 74). Pressure also feeds the Aftertouch modulation source and slide the Mod Wheel source, per note. A chord can have one finger sliding while the others stay still.
- **A plain keyboard** plays by velocity, as before.

## CPU and quality

The oscillators read four samples at once (SSE on Intel, NEON on Apple silicon). Modulation is worked out every 16 samples, not every sample.
- **Quality, Normal (1×).** The default, and plenty for almost everything.
- **Quality, High (2×).** Runs the voices at twice the sample rate. Hard warps (Sync, Fold, FM) and screaming filters at high notes alias
  less, for about twice the CPU.

As a guide, a heavy patch (three oscillators with 7-voice unison and two filters) holding an 8-note chord takes about a sixth of one core at 1×.

## Loudness

The LUFS pill in the top bar opens the loudness meter, AUTO LEVEL, output trim and true-peak limiter. They are the same in every Skweepy plug-in and stay put when you change presets: see [the loudness guide](LOUDNESS.md).
