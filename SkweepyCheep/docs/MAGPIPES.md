# Magpipes

Magpipes is a polyphonic wavetable synth for bass house: organ basses, Reeses, donks, wobbles, talking basses, growls, stabs, garage keys,
leads and pads. It plays from a keyboard, a piano roll, MPE controllers or a wind controller such as the NuRAD.

Its feature set is modelled on Native Instruments' Massive X, and goes past it in places: **eight** wavetable oscillators with ten ways
to read a table, two phase modulators, two noise sources, three insert slots, a filter with nine types and its own FM input, feedback,
free routing on a patch grid (modulators can be patched in as audio), Switcher LFOs, performers, trackers and sixteen macros. Magpipes is
not a copy of it. It has its own wavetables, presets and screen.

Everything is on **one screen**. Each part of the synth has a tile with its main controls; click the tile's name, its picture or its
**•••** button and a pop-up opens with every control of that part. **Esc**, the **×** or a click outside closes it. The window is a
flying saucer from an old science-fiction film, seen from the side: a chrome band with running lights that chase while notes play, and a
glass dome where the oscillators' waves are drawn in phosphor green. There is only a night look.

![The Magpipes window](screens/magpipes.png)

## The top band

- **Preset** (left): click the name for the menu (twenty families of fifteen, Init, your presets, Save as, Delete). The arrows step
  through them. **SAVE** keeps the setting as one of your presets; **INIT** starts again from a plain saw.
- **UNDO / REDO**: take back the last change (a whole knob drag is one change), or put it back.
- **The dome**: the oscillators' waves as they are now.
- **Right**: the **LUFS** loudness pill, the level lamps, how many voices are playing and the **master** knob.

## The main screen and its pop-ups

| Tile on the main screen | What it shows | Its pop-up |
| --- | --- | --- |
| **OSC 1 to OSC 8** | on/off, the wave now, position, level | **Oscillators** (opens on that oscillator) |
| **PM + NOISE** | PM 1 and 2 ratio, noise 1 and 2 level | **Phase modulators and noise** |
| **INSERT A, B, C** | type, first control, mix | **Inserts** |
| **FILTER** | type, cutoff, resonance, third control | **Filter** |
| **AMP** | the envelope's shape, A D S R | **Amp envelope** |
| **ROUTING** | signal flow, feedback | **Routing** (with the patch grid) |
| **MODULATORS** | eight buttons with lamps that move with each modulator | **Modulators** (opens on that modulator) |
| **PERFORMERS** | the three patterns, the step playing lit | **Performers and trackers** (opens on that performer) |
| **MATRIX** | how many of the 32 rows are in use | **Modulation matrix** |
| **FX X, Y, Z** | type, mix | **Effects** |
| **VOICES** | voice mode, unison, detune, glide | **Voices, unison and NuRAD** |

The sixteen macros and the keyboard stay under the tiles.

### Oscillators
Eight oscillators, chosen along the top of the pop-up (a dot marks the ones switched on). Each one has the same controls:
- **On**, **wavetable** and **mode**. The table is drawn with its frames stacked from front to back, and the frame being played is lit.
  - **Tables**: all of Kiwibird's, twelve made for bass house (Donk, Organ Bass, FM Growl, Rubber, Square Stack, Hollow Pipe, Metal Bass,
    Talk Bass, Acid Saw, Sub Blend, Jacking Stab, Garage Bell), or your own: **LOAD** reads a .wav whose frames are 2048 samples each.
  - **The ten modes**: Standard, Bend, Mirror, Sync, Wrap, Formant, Fracture, Beast, Random and Jitter. Each has two controls; their
    names change with the mode (Skew and Soften, Ratio and Window, Drive and Flavour, ...).
- **Position** moves through the table; **level** and **pan** set its share of the sound.
- **Octave, semi and fine** tune it. **KEYS** follows the keyboard; **FIXED** stays on one pitch.
- **pm 1, pm 2 and aux** set how much phase modulator 1, phase modulator 2 and the **aux from** source bend the wave. The aux source
  can be any other oscillator, either noise, an insert, the filter, the voice output or a modulator patched in as audio.
- **Phase** is where each note starts. **FREE** lets the oscillator run on instead.
- **UNISON / SOLO**: whether the unison voices play this oscillator. SOLO keeps it as one voice in the middle, so a bass can have a
  wide detuned top over a solid mono sub.
- **BACKWARD** reads the wave backwards; **INVERTED** turns it upside down (against another oscillator it cancels where it used to add).

In the split layouts, the odd oscillators (1, 3, 5, 7) take the first path and the even ones (2, 4, 6, 8) the second.

![The oscillators pop-up](screens/magpipes-oscillators.png)

### Phase modulators and noise
- **Phase modulators 1 and 2**: sines that bend the oscillators' phase, for FM-like bite. **Ratio** to the note, **fine**, **level**,
  and **FIXED** for a pitch that ignores the keys.
- **Noise 1 and 2**: twelve types (White, Pink, Brown, Violet, Digital, Crackle, Metal, Wind, Hiss, Rumble, Static, Geiger), each with
  colour, level and **keys**: how far the colour follows the note (brighter up the keyboard, or darker below the middle).

### Inserts
Three slots: Oscillator, Phase Mod, Bit Crusher, Distortion, Wavefolder, Freq Shifter, Ring Mod, Sample & Hold, Track Delay, Utility and
Anima. Each has two controls (their names change with the type) and a mix. **KEYS** makes a pitched insert follow the note.

### Filter
Nine types (Ladder, Mono Ladder, Comb, Creak, Vowel, Scanner, SVF, SVF Parallel, SVF Serial), each with up to six modes. The controls are
cutoff, resonance, a third control (drive, damping, spread, throat or scan, depending on the type), mix, key tracking, gain and **fm**:
the cutoff swings at audio rate from the **fm from** source (any oscillator, noise, insert or a modulator as audio), for growls, buzz and
metal.

### Amp envelope
Attack, hold, decay, sustain, release, curve, velocity and **pan**, with its shape drawn above.

### Routing
- **Signal flow**, one of seven:
  - A > B > Filter > C
  - A > B > C > Filter
  - Filter > A > B > C
  - Odd oscillators > A, even > B, > Filter > C
  - A | B | Filter, > C
  - Odd oscillators > A > Filter, even > B, > C
  - **Custom**: patch it yourself on the grid.
- **The patch grid** (used when the flow is Custom): the outputs run across (the eight oscillators, both noises, the three inserts, the
  filter, the feedback and two modulators as audio), the inputs down (insert A, B, C, the filter, the feedback send and the output). Click
  a cell to connect or disconnect. It starts as A > B > Filter > C with the feedback taken after the filter, so switching to Custom
  changes nothing until you patch.
- **Feedback** sends some of the voice back to the start, for growls and screams. **Feedback from** chooses where it is taken; **LOW
  CUT** takes the lows out of the loop so a bass does not swamp it.
- **Mod audio 1 and 2**: any modulation source (an envelope, an LFO at audio rate, a performer, breath, ...) turned into a signal you
  can patch on the grid: an envelope into a comb filter for a pluck, an LFO into an insert, and so on.

![The routing pop-up](screens/magpipes-routing.png)

### Modulators
Eight modulators, chosen on the left; each lamp shows how far its modulator is moving now. A modulator can be one of:
- **Envelope**: delay, attack, hold, decay, sustain, release, curve and velocity, played **ONCE** or on a **LOOP**.
- **Exciter**: an envelope with no sustain, for plucks and hits.
- **LFO**: sine, triangle, two saws, square, random or smooth random. Its rate is free or synced to the song. It has phase, fade in,
  jitter and smooth.
- **Random LFO**: smooth wandering.
- **Switcher LFO**: two shapes. **Switch every** changes from one to the other every so many cycles; at 0 it blends them with **morph**.

**RETRIG** restarts it on each note, **BIPOLAR** swings it both ways and **GLOBAL** shares one modulator across every note (VOICE gives
each note its own). Modulators do nothing until they are routed on the matrix (or patched in as audio).

### Performers and trackers
- **Performers 1 to 3**: step modulators synced to the song, sixteen steps each and twelve patterns per performer.
  - **Drawing**: drag the bars to draw; right-click a step to make it ramp into the next.
  - **Settings**: step length (1/32 to a bar), what starts it (song, note or free), number of steps, smooth, swing and bipolar.
  - **Pattern keys**: choose an octave (C-1 to C2) whose twelve keys switch every performer's pattern while you play. Those keys do not
    sound.

  ![The performers pop-up](screens/magpipes-perform.png)

- **Trackers 1 to 4**: turn an input (key, velocity, mod wheel, aftertouch, breath, pitch bend, random or macros 1 to 4) into a
  five-point curve, for example "the higher the note, the darker" or "breath opens the filter only near the top".

### Modulation matrix
Thirty-two rows. Each row has a source, an amount (left of the middle turns it upside down), a destination and a source that scales
it.
- **Sources**: the amp envelope, the eight modulators, three performers, four trackers, sixteen macros, velocity, key, mod wheel, pitch
  bend, aftertouch, breath, and two random values per note.
- **Destinations**: almost every control: pitch, every oscillator's pitch, position, mode controls, level, pan and PM depths, the phase
  modulators, noise, the inserts, the filter (including its FM), amp, pan, feedback, unison (including the position spread), the effects
  and the modulators' rates.

### Effects
FX X, Y and Z: Dimension, Equalizer, Flanger, Nonlinear Lab, Phaser, Quad Chorus, Reverb, Stereo Delay and Stereo Expander, each with
three controls and a mix. **FX order** runs them in a chain or side by side.

### Voices, unison and NuRAD
- **Voice mode**: poly, mono or legato, with up to sixteen voices.
- **Glide**: on slurs only, or **ALWAYS**.
- **Unison**: up to eight voices with **detune**, **spread** (left to right) and **blend**.
  - **Position** spreads the unison voices across the wavetable, so each reads a different wave: wider and moving.
  - **Phase** sets how far apart their cycles start (low: a harder, phasey attack).
  - **DETUNE: WIDE** lets the detune reach an octave in place of half a semitone.
  - **Unison chord** turns the unison voices into octaves, fifths or a chord (major, minor, sevenths, ninths, fourths).
- **Bend range** and a **pitch** offset.
- **NuRAD and breath**: see below.

## The control deck: sixteen macros

Sixteen knobs that are always visible. A macro does nothing until it is routed on the matrix.

In every factory preset:
- the mod wheel and macro 1 move the cutoff;
- macro 2 moves oscillator 1's position;
- macro 3 moves its first mode control;
- macro 4 moves FX X's mix;
- aftertouch and breath open the filter.

## Wind controllers, the NuRAD and MPE

Magpipes reads a wind controller the way the other Skweepy synths do, so a NuRAD needs no setup:

- **Breath** (CC 2, or CC 11) sets the loudness of every note while it is held. **Breath > level** sets how much; **smoothing** takes
  the steps out of the controller's stream. Breath is also a matrix source and a tracker input.
- **Wind controller: Auto** switches this on when breath arrives and stays off for a keyboard; **On** and **Off** force it either way.
  The line under the knobs says whether breath is being heard.
- **Slurs**: the NuRAD sends the new note before releasing the old one. In legato mode that is played as one note changing pitch,
  with glide if it is set.
- **Bend pads and lever**: pitch bend, scaled by **bend range**.
- **Lip sensor**: CC 1, the mod wheel source. It moves the cutoff in every factory preset.
- **MPE**: each note's own pitch bend and pressure are kept per voice.

See [How it reads the NuRAD](NURAD.md) for what the NuRAD sends.

## The presets

300 factory presets in twenty families of fifteen:

| Group | Families |
|---|---|
| Bass | Organ Bass, Reese, Donk, Wobble, Talk Bass, Acid, FM Bass, Sub, Square Stack, Rubber, Metal, Growl, Formant |
| Other | Stab, Garage Keys, Pluck, Sync Lead, Pipe Lead, Pad, FX |

Every preset is thick and layered:
- **Basses**: a wide detuned unison top (three to five voices) over a solid mono sub, either the second oscillator set to SOLO or the
  Oscillator insert playing a sine an octave down. The low end stays tight in mono.
- **Leads**: five to seven unison voices spread wide, a second layer an octave below, and Dimension for width.
- **Pads**: seven or eight voices, wide and detuned, with Dimension.
- **Keys, plucks and stabs**: unison, a second oscillator layer and Dimension. Stabs keep their unison voices as the chord.

Each was rendered playing a bass-house riff and levelled to its family's loudness. The check tool plays every one of them on each
build: each must sound, stay clean and not clip.

## Install

The downloads are `Magpipes-macOS.zip`, `Magpipes-Windows.zip` and `Magpipes-Linux.tar.gz`. On a Mac run `Install Magpipes.command`; in
Ableton Live it appears under Plug-Ins > VST3 > Skweepy > Magpipes. See [Using it in Ableton Live](ABLETON.md).

## Loudness

The LUFS pill in the top bar opens the loudness meter, AUTO LEVEL, output trim and true-peak limiter. They are the same in every Skweepy plug-in and stay put when you change presets: see [the loudness guide](LOUDNESS.md).
