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

**Mode** (0 to 3) picks a choice inside three of the types. Mode 0 is how the type always sounded. The other types ignore it.
- **Phase Mod**: what moves the phase of what. 0 *Into Sine*: the sound moves the phase of the insert's own sine (Pitch sets the sine).
  1 *By PM 1*, 2 *By PM 2*, 3 *By Aux*: the sound itself is read a moment late, and how late follows phase modulator 1, phase modulator 2
  or the aux source (whatever oscillator 1's **aux from** is set to). **Depth** sets how far, up to 1 ms either way. Pitch does nothing here.
- **Distortion**: four families of four shapes. **Type** walks through the shapes of the family. 0 *Classic* (soft, hard, tube,
  rectified fold), 1 *Warm* (gentle, cubic, leaning to one side, diode), 2 *Digital* (sine, nine steps, wrapped round, nearly square),
  3 *Fuzz* (quiet parts cut out, clipped harder below, a bite that grows with the level, folded and clipped).
- **Wavefolder**: the shape of the fold. 0 *Sine*, 1 *Triangle*, 2 *Wrap* (past the top it jumps to the bottom: harsh),
  3 *One Side* (the top folds over, the bottom only rounds off).

### Filter
Nine types (Ladder, Mono Ladder, Comb, Creak, Vowel, Scanner, SVF, SVF Parallel, SVF Serial), each with up to six modes. The controls are
cutoff, resonance, a third control (drive, damping, spread, throat or scan, depending on the type), mix, key tracking, gain and **fm**:
the cutoff swings at audio rate from the **fm from** source (any oscillator, noise, insert or a modulator as audio), for growls, buzz and
metal.

### Amp envelope
Attack, hold, decay, sustain, release, curve, velocity and **pan**, with its shape drawn above. Also:
- **Level**: the loudness after the envelope.
- **Delay**: a wait before the attack starts.
- **Peak**: how high the attack climbs. The decay falls from there to the sustain.
- **Attack shape**: the attack's own curve, as an offset from **curve** (which then shapes the decay and the release).
- **Hold 2**: after the key is let go, the envelope goes on as if it were still held for this long, then releases.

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
- An envelope also has **peak**, **attack shape** and **hold 2** (as on the amp envelope) and a **level** that scales what it gives (this
  works on every kind of modulator). **Trigger**: **Gate** holds at the sustain while the key is down; **One Shot** runs to the end of the
  decay, holds for hold 2 and lets go by itself; **Loop** starts the attack again and again while the key is down. **RESET** off makes a
  new note go on from where the envelope is, in place of from zero. **NOTE OFF** makes it wait at zero and start when the key is let go.
  With **GLOBAL** on, one envelope serves all notes: every new note starts it again, and it lets go when no key is held.
- **LFO**: sine, triangle, two saws, square, random or smooth random. Its rate is free or synced to the song. It has a phase and a
  rise (fade in).
- **Random LFO**: a new random value every cycle. **Shape** (smooth) takes it from hard steps to a smooth wander, and **freq jitter**
  makes its steps uneven in length. These two work on the Random LFO only: the plain LFO and the Switcher LFO ignore them.
- **Switcher LFO**: two shapes. **Switch every** changes from one to the other every so many cycles; at 0 it blends them with **morph**.
- All three LFOs also have:
  - **Level**: how far it goes, before the amounts it is routed with.
  - **Amp jitter**: each cycle comes out a little lower, by chance (at 100 % a cycle can be anywhere from full height to nothing).
  - **Threshold**: values nearer zero than this give zero; the rest is stretched so the LFO still reaches its full swing. On a
    unipolar LFO that is the bottom part of the wave, on a bipolar one the part around the middle.
  - **Delay**: it gives zero this long after it starts, then begins from its phase. **Rise** then fades it in, and **fall** fades it out
    again to zero (fall 0: it stays).
  - **ONCE**: it runs one cycle and stays where that cycle ends (LOOPS: it repeats).
  - **FAST**: a new random value every control period, whatever the rate, for a noise-like wobble. That is 1/8 of the sample rate
    (6000 values a second at 48 kHz), so it roughens a sound but is not full audio-rate noise.
  - Delay, rise, fall and ONCE start again whenever the phase does: on each note with **RETRIG** on, or, for a shared LFO, on the
    first note after silence.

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

Each slot also has a **Mode** (0 to 3) and a **Control 4** and **Control 5**. Only Reverb and Stereo Delay use them. Their defaults
(mode 0, Control 4 at 50 %, Control 5 at 0) leave a sound as it always was.
- **Reverb**: Mode is the character. 0 *Room* (a small room, stretched by Size), 1 *Hall* (longer, softer at the start), 2 *Plate*
  (short, dense and bright), 3 *Cloud* (the attack smeared into a slow swell). Control 4 is **Decay**: at 50 % the tail is as long as
  Size makes it; each 25 % from there doubles or halves it, with the size kept. Control 5 is **Early**: a few first echoes off the walls,
  before the tail starts.
- **Stereo Delay**: Mode 0 *Ping-Pong* (as before: synced to the tempo, the echo crosses from side to side), 1 *Ping-Pong Free*,
  2 *Straight* (each side echoes itself), 3 *Straight Free*. The two Free modes take their time from Control 4, **Free Time**, not
  from the tempo: 10 ms at 0, about 140 ms at 50 %, 2 s at 100 %. Control 5 is **Spread**: the right side's echo comes later, up to half
  as long again.

### Voices, unison and NuRAD
- **Voice mode**: poly, mono or legato, with up to sixteen voices.
- **Glide**: on slurs only, or **ALWAYS**.
- **Unison**: up to eight voices with **detune**, **spread** (left to right) and **blend**.
  - **Position** spreads the unison voices across the wavetable, so each reads a different wave: wider and moving.
  - **Phase** sets how far apart their cycles start (low: a harder, phasey attack).
  - **DETUNE: WIDE** lets the detune reach an octave in place of half a semitone.
  - **Unison chord** turns the unison voices into octaves, fifths or a chord (major, minor, sevenths, ninths, fourths).
- **Bend range** and a **pitch** offset.
- **NuRAD · breath**: the **wind controller** setting (Auto, Off, On), **breath > level**, **breath > bright**, **lip > vibrato** and
  **smoothing**. See [Wind controllers, the NuRAD and MPE](#wind-controllers-the-nurad-and-mpe) below.

## The control deck: sixteen macros

Sixteen knobs that are always visible. A macro does nothing until it is routed on the matrix.

In every factory preset:
- the mod wheel and macro 1 move the cutoff;
- macro 2 moves oscillator 1's position;
- macro 3 moves its first mode control;
- macro 4 moves FX X's mix;
- aftertouch and breath open the filter.

Each macro and the mod wheel has a name. A factory preset names them after what they move (Cutoff, Position, Shape, and the
effect on FX X or "FX Mix"); a macro that moves nothing is "Macro N". Your names (one line, up to 16 characters) are saved with
your presets and with the project.

## The pad and the animator

The pad blends four snapshots of the macros. Each corner holds a value for all sixteen macros. Corner 1 is at the bottom left
(0, 0), corner 2 at the bottom right, corner 3 at the top left and corner 4 at the top right.

- Link a macro to the pad and it is heard at the blend of its four corner values for where the pad stands. In the middle you
  hear the mean of the four. A macro that is not linked is heard at its knob, as before.
- The pad never turns the macro knobs. It moves the values the sound hears, like a MAP route, so the host records no
  automation and UNDO is not filled up. A MAP route onto a linked macro adds its swing on top of the blend.
- Store puts the sixteen macro knobs, as they stand, into a corner. The die gives random values to the linked macros in that
  corner.
- The corners and the links belong to the sound: they are saved in your presets and in the project. A factory preset and Init
  have none. UNDO does not bring them back.
- The pad's position is two parameters, Pad X and Pad Y, so a host or a controller can move it.

The animator moves the pad round one of twelve closed paths: Square, Circle, Triangle, Line, S, Zigzag, Figure Eight, Weave,
Four Petals, Two Rings, Six Petals and Eight Petals. While it runs, Pad X and Pad Y are not used.
- Speed: one lap in 50 seconds up to four laps a second. Sync sets one lap to a number of bars instead (1/4 bar to 32 bars);
  while the host plays, a synced lap keeps to the song's bars.
- Direction: Forward, Backward, or Back and Forth (one lap forward, the next one back).
- Mode: Follow runs on; Retrigger starts the path again at each new note; Freeze stops the pad where it is.
- Lock keeps the animator's settings when you load another preset. The corners and links still come from the preset.

With the animator off and no macro linked, a sound is exactly as it was.

## Vary: variations and character

Vary makes new sounds close to the one you have. It lives in the side panel's Vary tab.

- New variations takes the sound as it stands as the original and makes four variations of it. Nothing changes until you
  press one of the four buttons. Each press is one step of UNDO, and so is going back to the original.
- Amount sets how far each control moves. Diversity sets how different the four are from each other: at 0 they are the
  same sound, at full each one goes its own way. The same seed, amount and diversity always give the same four.
- Tick boxes choose what may change: oscillators (position, mode controls, their own filters, pan, fine tune and level,
  phase-mod depth, now and then another wavetable, noise, unison), filter (cutoff, resonance, key tracking, drive, the
  inserts in use), modulation (the envelopes, free-running LFO rates, the depth of matrix rows in use) and effects (the mix
  and main controls of each effect that is on).
- Each control moves only a little, inside a range that stays musical. Vary never touches the master level, voices, glide,
  pitch and bend, the wind controller settings, the macros, the performers, the trackers, the routing, the pad or the
  animator, and never the pad's corners and links or the loudness settings.
- Keep makes the sound as it stands the new original. The next variations start from it.

The six character knobs each make one fixed move, from -1 to +1. At 0 they change nothing, and putting a knob back gives
back the sound exactly.

- Brightness: the filter cutoff (up to 3 octaves either way) and each oscillator's own low-pass filter.
- Thin: a low cut on each oscillator, fewer and less detuned unison voices, quieter sub oscillators. Below 0 the subs get
  louder, and a sound with no sub gets a round one an octave down.
- Haze: noise and reverb. A quiet hiss comes in if there is no noise, and a reverb goes into a free effect slot if there
  is none.
- Wobble: how far the LFOs move the wavetable position and the cutoff. If nothing moves them yet, an LFO is put on them.
- Bloom: a slower attack, a longer release and a bigger, longer reverb.
- Complexity: up to two more oscillators (an octave up, then a fifth above that), deeper phase modulation and deeper
  modulation. Below 0 the other oscillators fade and the modulation gets shallower.

If you turn another knob, the next character move starts from the sound as it then is, so nothing jumps. Loading a preset
puts the knobs back to 0 and drops the four variations.

## From Audio: sounds from a recording

From Audio turns a short recording into four Magpipes sounds. It lives in the side panel's From Audio tab. Use one note:
a bass hit, a stab, a pluck, a pad or a sung vowel. It reads WAV, AIFF, FLAC, MP3 and Ogg.

- Choose up to 4 seconds of the file. The start and end stay inside the file; if you ask for more than 4 seconds, the end
  moves in.
- Make sounds measures the part you chose: its pitch, how fast it gets loud and how it fades, its average spectrum, where
  its brightness sits and how it moves (a filter sweep), how noisy it is, odd against even harmonics, how fast and how
  deep it wobbles, and how wide it is.
- The same things were measured once for every factory preset, playing C3. The presets nearest to your recording are the
  starting points. Tone is compared as if both played the same note.
- Then a few controls are fitted: the amp envelope, the brightness, the noise and the wobble, first straight from the
  numbers, then by a short search that renders the sound and keeps each change that brings it closer.
- Match to Imagine: at Match you get the fit and nothing else. Towards Imagine less of the fit is kept and more of Vary's
  variation is added on top.
- Diversity: at 0 all four start from the nearest preset. Higher, they start further down the list (at full: the 1st,
  3rd, 5th and 7th nearest) and their variations differ more.
- The same file, part, settings and seed always give the same four sounds.
- It works in the background, with a progress bar and a cancel. The sound you hear does not change until you press one
  of the four buttons. Each press is one step of UNDO.
- A sound from audio never changes the master level, voices, macros, wind controller settings, bend range, loudness
  settings, the pad or the animator. Your MAP routes, the performers' drawn patterns and your own wavetables stay too.
- Each of the four sounds at the recording's pitch on a key of its own (a bass preset may sit an octave under the key),
  and that key comes with it.
- If nothing can be made, it says why: the part is too short (under 0.05 s), there is nothing to hear, the file cannot be
  read, or the stored preset measurements are out of date.

What it does not do: separate a mix into parts, follow chords or several notes, rebuild the recording's own effects, or
copy its tone sample for sample. The four sounds are factory presets moved towards the recording. They share its pitch,
its loudness shape and its brightness, not its exact tone.

When the factory presets or the engine's sound change, measure the presets again:
`skweepy_magpipes_check --features Source/star/StarPresetFeatures.h`. The check tool fails until you do.

## MAP routes from Magpipes' own sources

In the MAP panel every matrix source can be dragged onto a control: the amp envelope, the modulators, performers, trackers,
macros, velocity, key, wheels, aftertouch, breath and the two random values. Such a route moves the value the sound hears, not
the knob, and it runs one block behind the sound. A per-note source is taken from the newest note.

These routes belong to the sound, like the matrix: they are saved in your presets and in the project, and loading any preset
replaces them with that preset's own (a factory preset has none). Controller routes (MIDI learn) and routes from LFO A and
LFO B belong to the project: a preset load leaves them alone. UNDO does not bring back the routes a preset load replaced.

## Wind controllers, the NuRAD and MPE

Plug in a factory-default NuRAD (or an EWI), load any preset and play. There is nothing to set up on either side.

### Plug in and play

| On the NuRAD | What it sends (factory settings) | What Magpipes does |
|---|---|---|
| Blowing | Breath as **CC 2**, every 6 ms, rising from about 20 ms before the note. | Loudness. No breath = silence. It is smoothed (**smoothing**, 12 ms) so the 127 steps are not heard. It also opens the filter: by the preset's own Breath > Cutoff row where it has one (every factory preset does), by **breath > bright** where it has none. |
| Starting a note | Note-on, with the velocity taken from the breath. | Starts the note and its envelopes. Velocity does what the preset does with it. |
| Slurring to another fingering | The new note-on first, the old note-off 2 ms later. | One voice changes pitch. Nothing starts again. This holds in every **voice mode**, Poly included. |
| Stopping the breath | Note-off. | The note is released. |
| Thumb bend pads and lever | Pitch bend. | **Bend range**, +/-2 semitones by default. |
| Biting the mouthpiece | CC 65 = 127, then CC 5 = how hard. | Slurs glide while you bite. Harder = longer, up to 250 ms. No bite = no glide. A preset with a **glide** time of its own glides on every slur, with that time. |
| Lip sensor | CC 1 (CC 4 on older firmware). | Vibrato: 5.5 Hz, up to +/-35 cents at full lip (**lip > vibrato**). CC 1 is also the mod wheel, which opens the filter in every factory preset. |
| Panic | CC 123, then a note-off for every note. | Everything stops. |
| Menu actions | CC 7 = 100 and CC 11 = 127. | Nothing, unless one of them is your breath controller. |
| Patch buttons | Program change. | Nothing. |

The NuRAD plays one line, so Magpipes plays it on one voice. Unison, the unison chord, the modulators and the effects work as the
preset has them. With the NuRAD at its factory settings the middle octave plays MIDI notes 58 to 74. For a bass preset turn **pitch**
down by 12 or 24, or use the NuRAD's octave rollers.

### The controls

They are in the **Voices, unison and NuRAD** pop-up (the **•••** button of the VOICES block), in the box **NURAD · BREATH**.

- **Wind controller**: **Auto**, **Off** or **On**.
  - **Auto** (the default) switches all of the above on when breath is found. It stays off for a keyboard, a piano roll and an MPE
    controller: for them nothing is different from before.
  - **Off**: breath is not looked for. A NuRAD then plays like a keyboard.
  - **On**: always one breath-played voice. It is silent until breath arrives.
  - Loading a factory preset puts it back to **Auto**. Your own presets keep what you saved.
- **Breath > level**: how much the breath is the loudness (100 %: all of it).
- **Breath > bright**: how far the breath opens the filter, for sounds that do not route breath to the filter themselves.
  - At 50 % (the default) the filter is two octaves lower at no breath and where the sound has it at full breath. At 0 the breath
    leaves the filter alone.
  - A sound with a matrix row from **Breath** to **Filter Cutoff** (any amount but zero) keeps exactly its own amount. The knob
    does nothing for it. Every factory preset has such a row, so the factory presets are not changed by this knob. Set their
    amount in the **Modulation matrix**.
  - It works when the filter is on. A comb filter and a high-pass are left alone.
- **Lip > vibrato**: the depth at full lip, 0 to 100 cents. At 0 the lip is only the mod wheel.
- **Smoothing**: takes the steps out of the breath data.
- The line under the knobs says whether a wind controller is being heard. The bar beside them shows the breath.

Breath is also a matrix source and a tracker input, for anything else you want it to move.

### If your NuRAD is not at factory settings

- Breath sent as CC 11, CC 7, CC 20 or channel aftertouch is found after two tongued notes in a row. Until then notes play as keys do.
- The 14-bit breath settings are understood.
- The NuRAD's poly modes send several notes at once. Magpipes plays the newest one. Use **unison chord** for parallel intervals.

### MPE

An MPE controller is not treated as a wind controller. Each note keeps its own voice, pitch bend and pressure.

See [How it reads the NuRAD](NURAD.md) for what the NuRAD sends and how the breath is found.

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
