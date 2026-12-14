# Magpipes

Magpipes is a polyphonic wavetable synth for bass house: organ basses, Reeses, donks, wobbles, talking basses, growls, stabs, garage keys,
leads and pads. It plays from a keyboard, a piano roll, MPE controllers or a wind controller such as the NuRAD.

Its feature set is modelled on Native Instruments' Massive X: two wavetable oscillators with ten ways to read a table, two phase
modulators, noise, three insert slots, a filter with nine types, feedback, performers, trackers and sixteen macros. Magpipes is not a copy
of it. It has its own wavetables, presets and screen. The signal routing is chosen from six preset layouts, not patched freely.

The window is a flying saucer from an old science-fiction film. A chrome hull carries a ring of running lights, which chase while notes
play and glow with the level. The oscillators' waves are drawn in phosphor green inside the glass dome. Below the saucer are six pages,
the sixteen macros and a keyboard. There is only a night look.

![The Magpipes window](screens/magpipes.png)

## On the hull

- **Preset** (left): click the name for the menu (twenty families of fifteen, Init, your presets, Save as, Delete). The arrows step
  through them. **SAVE** keeps the setting as one of your presets; **INIT** starts again from a plain saw.
- **The dome**: oscillator 1's wave in green and oscillator 2's in amber, as they are now (table and position).
- **Output** (right): the level lamps, how many voices are playing and the **master** knob.

## The six pages

### Oscillators
- **Oscillator 1 and 2**: switch, **wavetable** and **mode**. Each table is drawn with its frames stacked from front to back, and the
  frame being played is lit.
  - **Tables**: all of Kiwibird's, twelve made for bass house (Donk, Organ Bass, FM Growl, Rubber, Square Stack, Hollow Pipe, Metal Bass,
    Talk Bass, Acid Saw, Sub Blend, Jacking Stab, Garage Bell), or your own: **LOAD** reads a .wav whose frames are 2048 samples each.
  - **The ten modes**: Standard, Bend, Mirror, Sync, Wrap, Formant, Fracture, Beast, Random and Jitter. Each has two controls; their
    names change with the mode (Skew and Soften, Ratio and Window, Drive and Flavour, ...).
  - **Position** moves through the table; **level** and **pan** set its share of the sound.
  - **Octave, semi and fine** tune it. **KEYS** follows the keyboard; **FIXED** stays on one pitch.
  - **pm 1, pm 2 and aux** set how much phase modulator 1, phase modulator 2 and the **aux from** source bend the wave. The aux source
    can be the other oscillator, noise, an insert, the filter or the voice output.
  - **Phase** is where each note starts. **FREE** lets the oscillator run on instead.
  - **UNISON / SOLO**: whether the unison voices play this oscillator. SOLO keeps it as one voice in the middle, so a bass can have a
    wide detuned top over a solid mono sub.
- **Phase modulators 1 and 2**: sines that bend the oscillators' phase, for FM-like bite. **Ratio** to the note, **fine**, **level**,
  and **FIXED** for a pitch that ignores the keys.
- **Noise 1 and 2**: twelve types (White, Pink, Brown, Violet, Digital, Crackle, Metal, Wind, Hiss, Rumble, Static, Geiger), each with
  colour and level. All types are levelled to sound equally loud.

### Shape
- **Inserts A, B and C**: Oscillator, Phase Mod, Bit Crusher, Distortion, Wavefolder, Freq Shifter, Ring Mod, Sample & Hold, Track
  Delay, Utility and Anima. Each has two controls (their names change with the type) and a mix. **KEYS** makes a pitched insert follow
  the note.
- **Filter**: nine types (Ladder, Mono Ladder, Comb, Creak, Vowel, Scanner, SVF, SVF Parallel, SVF Serial), each with up to six modes.
  The controls are cutoff, resonance, a third control (drive, damping, spread, throat or scan, depending on the type), mix, key
  tracking and gain.
- **Routing**: the signal flow, one of six:
  - A > B > Filter > C
  - A > B > C > Filter
  - Filter > A > B > C
  - Osc 1 > A, Osc 2 > B, > Filter > C
  - A | B | Filter, > C
  - Osc 1 > A > Filter, Osc 2 > B, > C

  **Feedback** sends some of the voice back into the inserts, for growls and screams; **feedback from** chooses where it is taken.
- **Amp**: attack, hold, decay, sustain, release, curve and velocity, with its shape drawn above.

### Motion
Eight modulators, chosen on the left; each lamp shows how far its modulator is moving now. A modulator can be one of:
- **Envelope**: delay, attack, hold, decay, sustain, release, curve and velocity, played **ONCE** or on a **LOOP**.
- **Exciter**: an envelope with no sustain, for plucks and hits.
- **LFO**: sine, triangle, two saws, square, random or smooth random. Its rate is free or synced to the song. It has phase, fade in,
  jitter and smooth.
- **Random LFO**: smooth wandering.

**RETRIG** restarts it on each note, **BIPOLAR** swings it both ways and **GLOBAL** shares one modulator across every note (VOICE gives
each note its own). Modulators do nothing until they are routed on the matrix page.

### Perform
- **Performers 1 to 3**: step modulators synced to the song, sixteen steps each and twelve patterns per performer.
  - **Drawing**: drag the bars to draw; right-click a step to make it ramp into the next.
  - **Settings**: step length (1/32 to a bar), what starts it (song, note or free), number of steps, smooth, swing and bipolar.
  - **Pattern keys**: choose an octave (C-1 to C2) whose twelve keys switch every performer's pattern while you play. Those keys do not
    sound.

  ![The Perform page](screens/magpipes-perform.png)

- **Trackers 1 to 4**: turn an input (key, velocity, mod wheel, aftertouch, breath, pitch bend, random or macros 1 to 4) into a
  five-point curve, for example "the higher the note, the darker" or "breath opens the filter only near the top".

### Matrix
Thirty-two rows. Each row has a source, an amount (left of the middle turns it upside down), a destination and a source that scales
it.
- **Sources**: the amp envelope, the eight modulators, three performers, four trackers, sixteen macros, velocity, key, mod wheel, pitch
  bend, aftertouch, breath, and two random values per note.
- **Destinations**: almost every control: pitch, each oscillator's pitch, position, mode controls, level, pan and PM depths, the phase
  modulators, noise, the inserts, the filter, amp, pan, feedback, unison, the effects and the modulators' rates.

### FX & Voice
- **FX X, Y and Z**: Dimension, Equalizer, Flanger, Nonlinear Lab, Phaser, Quad Chorus, Reverb, Stereo Delay and Stereo Expander, each
  with three controls and a mix. **FX order** runs them in a chain or side by side.
- **Voices**:
  - **Voice mode**: poly, mono or legato, with up to sixteen voices.
  - **Glide**: on slurs only, or **ALWAYS**.
  - **Unison**: up to eight voices with detune, spread and blend. **Unison chord** turns the unison voices into octaves, fifths or a
    chord (major, minor, sevenths, ninths, fourths).
  - **Bend range** and a **pitch** offset.
- **NuRAD and breath**: see below.

## The control deck: sixteen macros

Sixteen knobs that are always visible. A macro does nothing until it is routed on the matrix page.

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
