# Magpipes

Magpipes is a polyphonic wavetable synth for bass house. It makes organ basses, Reeses, donks, wobbles, talking basses, growls,
stabs, garage keys, leads and pads. Play it from a keyboard, a piano roll, an MPE controller or a wind controller such as the NuRAD.

It has eight wavetable oscillators with ten ways to read a table, two phase modulators, two noise sources, three inserts, a filter
with nine types, feedback, and free routing on a patch grid. Eight modulators, three step performers, four trackers and sixteen
macros move it. A pad with four corners and an animator move the macros. Vary makes variations of a sound, and From Audio makes
sounds from a recording.

The window is a flying saucer from an old science-fiction film, seen from the side: a chrome band with running lights that chase
while notes play, over deep space. There is only a night look.

![The Magpipes window](screens/magpipes.png)

## How the screen is laid out

From top to bottom:

1. **The header**: the presets, undo, the window size, the side panel, the loudness and the output.
2. **The top row**: seven sections in the order the sound runs through them. Pitch, oscillators, noise, filter, inserts, amp,
   effects.
3. **The tab strip**: twenty tabs. Each one chooses what the editor under it shows.
4. **The editor**: the voices, the routing, the modulators, the performers, the trackers, the random values or the matrix.
5. **The macro strip**: the hands (bend, wheel, pressure), the animator switch and the sixteen macros.
6. **The pattern keys**: twelve keys that choose the performers' pattern.
7. **The keyboard**. Middle C (MIDI note 60) is C3.

Each section has a **•••** button. It opens every control of that part on a card over the dimmed screen. **Esc**, the **×** or a
click outside closes the card.

The **?** on the header writes a short label over each part of the screen. Click anywhere to close the labels.

![The help labels](screens/magpipes-help.png)

## The header

Left to right:

- **•••** (menu): Init, your presets, zoom, help, MAP, the error log and about.
- **The scope**: the sound's wave as it plays.
- **PLAY** and **BROWSE**: the play view and the browse view (see below). Click again to go back to editing.
- **The arrows and the name**: the arrows step through the presets. A click on the name opens the browse view. A star after the name
  (`*`) means you have changed the sound since it loaded.
- **SAVE** keeps the sound as one of your presets. **INIT** starts again from a plain saw.
- **UNDO** takes back the last change. A whole knob drag is one change. The small arrow beside it lists the recent steps by name:
  choose one to take it back, with every step after it. **REDO** puts a step back.
- **100 %**: the window size, from 60 to 200 %. Dragging the window's corner works too.
- **?**: the help labels.
- **Three icons**: Vary (opens the side panel on its Vary tab), a die (makes four new variations and plays the first; UNDO takes it
  back), and the side panel switch.

The project remembers how you left the screen. When you open the window again it shows the same view (edit, browse or play), the
same oscillator view (PAIR, TABLE or ALL), the same tab, the same page of big macros on the play view, and the side panel open or
closed. The zoom is kept too. None of this is part of the sound: presets do not save it, and loading a preset does not change it.
- **The voice lamps**: how many voices play now.
- **LUFS**: the loudness meter. See [Loudness](#loudness).
- **MAP**: connect a controller or a modulator to any control. See [MAP](#map).
- **The output knob**: the master level.

## The top row

### Pitch

- **SEMIS** moves the whole sound in semitones. **fine** tunes it in cents.
- **BEND**: how far the pitch wheel bends, in semitones.
- **GLIDE** on or off, its **time**, and **LEGATO** (only slurred notes glide) or **ALWAYS**.
- The **•••** opens the voices: voice mode, unison, glide and the wind controller.

### Oscillators

Eight oscillators share a section drawn for two. Along its top are eight numbered badges and a switch of three views.

- A lit badge is an oscillator that is on. A ring marks the two on the decks. Right-click a badge to turn it on or off.
- **PAIR**: two decks side by side. The left deck holds an odd oscillator (1, 3, 5, 7), the right deck an even one. That is how the
  split signal flows divide them. Click badge 5 and oscillator 5 goes on the left deck.
- **TABLE**: one oscillator's frames stacked back to front. The frame being played is lit. It has its Position and Level faders and a
  tab for each oscillator.
- **ALL**: eight narrow strips. Each one shows an oscillator's switch, wave, Position and Level.

![The table view of the oscillators](screens/magpipes-oscillators.png)

Each oscillator on a deck has:

- **On**, its **wavetable**, and its **mode** (the arrows step through the ten modes; a click on the name lists them).
  - **Tables**: Kiwibird's tables, twelve made for bass house (Donk, Organ Bass, FM Growl, Rubber, Square Stack, Hollow Pipe, Metal
    Bass, Talk Bass, Acid Saw, Sub Blend, Jacking Stab, Garage Bell), or your own. **LOAD** on its card reads a .wav whose frames are
    2048 samples each.
  - **The ten modes**: Standard, Bend, Mirror, Sync, Wrap, Formant, Fracture, Beast, Random and Jitter. Each has two controls. Their
    names change with the mode (Skew and Soften, Ratio and Window, Drive and Flavour, ...).
- **position**: where in the table it reads. The wave it reads now is drawn in the knob's cap.
- **level**, and **OCT**, **SEMI** and **FINE** (drag the numbers).
- **KEYS** follows the keyboard. **FIXED** stays on one pitch.
- **filter**: the oscillator's own tone. To the left it dulls, to the right it thins. In the middle it does nothing.
- **PM 1**, **AUX** and **PM 2**: how far phase modulator 1, the aux source and phase modulator 2 bend this wave. Drag for the depth,
  click to turn it off or on. Right-click AUX to choose its source: any other oscillator, either noise, an insert, the filter, the
  voice output or a modulator patched in as audio.
- Four small switches:
  - **FORWARD / BACKWARD** reads the wave forwards or backwards.
  - **POLARITY + / −** turns the wave upside down. Against another oscillator it cancels where it used to add.
  - **BLEND**: lit, the waves blend smoothly between frames. Dark, it plays the nearest frame only, so the sound steps as the
    position moves.
  - **STRONG**: the mode's first control reaches twice as far.

Under the views, whichever is shown, lie the two phase modulators and the overall **aux** amount.

- **Phase modulators 1 and 2** bend the oscillators' phase, for FM-like bite. Each has a **ratio** to the note, **fine**, a depth
  (**pm 1**, **pm 2**), **KEYS** or **FIXED**, and a shape: **SINE** or triangle.
- **aux** sets how strongly the aux source bends the oscillators, before each one's own AUX depth.

The **•••** opens every control of the oscillator shown last. That adds pan, the start phase (**RESET**, or **FREE** to run on),
**UNISON / SOLO** and **LOAD**. **SOLO** keeps an oscillator out of the unison, as one voice in the middle: a wide detuned top over a
solid mono sub.

### Noise

Two noises, **1** and **2**. Each has a switch, a **level** fader and a type: White, Pink, Brown, Violet, Digital, Crackle, Metal,
Wind, Hiss, Rumble, Static, Geiger or Recorded.

- **Recorded** plays the air that MAKE WAVETABLE's Full took from a recording (see From Audio). It goes on for as long as the note
  is held, however long: after playing through once it carries on as short stretches taken from random places in it, each
  crossfaded into the next, so it never runs out and never repeats. **pitch** (and KEYS) play it
  faster or slower, like a tape. **colour** darkens it from the right (fully right, it is as recorded). With no recording it is
  silent. The air is saved with the sound, in your presets and the project.

- **volume**: the noise's volume after everything else, from -48 dB (off) to +12 dB. 0 dB leaves it as it is. With the type
  Recorded it is the air's volume.
- **low air** (type Recorded only): the air under the lowest notes, from -24 to +12 dB. That is the part of the recording's air up to
  twice its pitch, which sits under the tone's loudest harmonics. 0 dB: as recorded.
- **pitch**: how fast the generator runs, up to 24 semitones either way.
- **KEYS / FIXED**: the pitch follows the note, or stays the same.
- **colour**: darker to the left, brighter to the right.

The **•••** also shows **keys** for the colour: brighter up the keyboard, or darker below the middle.

### Filter

Nine types: Ladder, Mono Ladder, Comb, Creak, Vowel, Scanner, SVF, SVF Parallel and SVF Serial. Each has up to six modes; the arrows
under the picture step through them. The picture draws the filter's response as it is now.

The knobs are **cutoff**, **resonance**, **keys** (how far the cutoff follows the note), **gain**, **fm**, a third control (drive,
damping, spread, throat or scan, by type) and **mix**. **fm** swings the cutoff at audio rate from the FM source, for growls, buzz and
metal. Choose the source on the card the **•••** opens.

### Inserts

Three slots, **A**, **B** and **C**, as tabs. The tab says what is in each slot. The section shows the chosen slot.

The types: Oscillator, Phase Mod, Bit Crusher, Distortion, Wavefolder, Freq Shifter, Ring Mod, Sample & Hold, Track Delay, Utility and
Anima. Each has two controls (their names change with the type) and a **mix**. **KEYS** makes a pitched insert follow the note.

Three types have a **mode** under the type menu. The first mode is how the type always sounded.

- **Phase Mod**: what moves the phase of what. *Into Sine*: the sound moves the phase of the insert's own sine (Pitch sets the sine).
  *By PM 1*, *By PM 2* and *By Aux*: the sound itself is read a moment late, and how late follows phase modulator 1, phase modulator 2
  or the aux source. **Depth** sets how far, up to 1 ms either way. Pitch does nothing in these three.
- **Distortion**: four families of four shapes. **Type** walks through the shapes of the family. *Classic* (soft, hard, tube,
  rectified fold), *Warm* (gentle, cubic, leaning to one side, diode), *Digital* (sine, nine steps, wrapped round, nearly square),
  *Fuzz* (quiet parts cut out, clipped harder below, a bite that grows with the level, folded and clipped).
- **Wavefolder**: the shape of the fold. *Sine*, *Triangle*, *Wrap* (past the top it jumps to the bottom: harsh), *One Side* (the top
  folds over, the bottom only rounds off).

### Amp

**velocity** (how much a harder key makes a louder note), **pan** and **feedback**. Feedback sends some of the voice back to the start,
for growls and screams. **FULL / LOW CUT**: with LOW CUT the loop loses its lows, so a bass does not swamp it.

The **•••** opens the amp envelope on one large card. The **Amp Env** tab shows it too.

### Effects

Three slots, **X**, **Y** and **Z**, as tabs. Each holds one of: Dimension, Equalizer, Flanger, Nonlinear Lab, Phaser, Quad Chorus,
Reverb, Stereo Delay, Stereo Expander or Stereo Ring. Each has three controls and a **mix**. **ORDER** runs them one after another or
side by side.

The reverb and the delay add their sound to the dry sound, which always passes at full level. For these two the mix is called
**return**: how much of the effect comes back. They also have a **send**: how much of the sound goes into the effect. Send starts at
100 %, which is how the effect always sounded. At 0 nothing new goes in, and a tail that is ringing dies away. Turn the send down to
keep the attack of a note out of a long reverb, or move it with a macro or a modulator to throw single notes into the delay. Each send
is also a matrix destination (**FX X Send**, **FX Y Send**, **FX Z Send**). A modulator dropped on the send knob makes a matrix row,
like one dropped on the mix. The other types blend the dry and the effect sound with their mix, and have no send. The effects card
(**•••**) shows the send of all three slots.

Two types have modes and two more controls:

- **Reverb**: the mode is the character. *Room* (a small room, stretched by Size), *Hall* (longer, softer at the start), *Plate*
  (short, dense and bright), *Cloud* (the attack smeared into a slow swell). **decay**: at 50 % the tail is as long as Size makes it;
  each 25 % from there doubles or halves it. **early**: a few first echoes off the walls, before the tail.
- **Stereo Delay**: *Ping-Pong* (synced to the tempo, the echo crosses from side to side), *Ping-Pong Free*, *Straight* (each side
  echoes itself) and *Straight Free*. The Free modes take their time from **Free Time**, not the tempo: 10 ms at 0, about 140 ms at
  50 %, 2 s at 100 %. **Spread** makes the right side's echo come later, up to half as long again.

**Stereo Ring** multiplies the sound by a tone of its own. **Freq** sets that tone, from 10 Hz (a fast tremolo) up to 4 kHz (metal and
clang). **Spread** sets the right side's tone higher, up to half an octave, so the two sides move apart. **Shape** takes the tone from a
sine to nearly a square, which is harsher. Use the mix to blend it in.

## The tab strip and the modulator cards

Twenty tabs, left to right:

- **Voice**: voice mode, unison, glide, bend and the wind controller.
- **Routing**: the signal flow, feedback and the patch grid.
- **Amp Env**, then the eight modulators, in three groups of three cards: the amp envelope with Mod 1 and 2, Mod 3 to 5, and Mod 6
  to 8. A modulator's tab is named for its kind: "Env 3", "LFO 5", "Rnd 6", "Sw 7", "Exc 2".
- **Perf 1** to **Perf 3**: the performers. **Trk 1** to **Trk 4**: the trackers.
- **Random**: the two random values each note draws, and where they are used.
- **Matrix**: the 32-row modulation matrix.

Each tab shows a small live picture of its part, in the colour of its kind. Envelopes are blue, LFOs green, exciters pale blue,
performers orange, trackers yellow, the random values pink and the macros violet.

### Voices and routing

![The routing tab](screens/magpipes-routing.png)

- **Voice mode**: poly, mono or legato, with up to sixteen voices. **Glide**: on slurs only, or always.
- **Unison**: up to eight voices with **detune**, **spread** (left to right) and **blend**.
  - **Position** spreads the unison voices across the wavetable, so each reads a different wave.
  - **Phase** sets how far apart their cycles start. Low gives a harder, phasey attack.
  - **DETUNE: WIDE** lets the detune reach an octave in place of half a semitone.
  - **Unison chord** turns the unison voices into octaves, fifths or a chord.
- **Signal flow**, one of seven: A > B > Filter > C; A > B > C > Filter; Filter > A > B > C; odd oscillators > A, even > B, > Filter >
  C; A | B | Filter, > C; odd oscillators > A > Filter, even > B, > C; or **Custom**.
- **The patch grid** is used when the flow is Custom. The outputs run across (eight oscillators, two noises, three inserts, the filter,
  the feedback and two modulators as audio). The inputs run down (insert A, B, C, the filter, the feedback send and the output). Click
  a cell to connect or disconnect it. It starts as A > B > Filter > C, so switching to Custom changes nothing until you patch.
- **Feedback from** chooses where the feedback is taken.
- **Mod audio 1 and 2** turn any modulation source into a signal you can patch on the grid. For example, an envelope into a comb filter
  for a pluck.

### Envelopes

An envelope card has two rows of knobs, its trigger switches and its curve. Drag the curve's points to change the stages.

- **delay**, **attack**, **hold**, **decay**, **sustain**, **release**, **velocity** and **level** (how far it reaches).
- **peak**: how high the attack climbs. The decay falls from there to the sustain.
- **shape A** bends the attack. **shape D** bends the decay and release.
- **hold 2**: after the key is let go, it goes on as if held for this long, then releases.
- **Trigger**: **Gate** holds at the sustain while the key is down. **One Shot** runs to the end of the decay, holds for hold 2 and lets
  go by itself. **Loop** starts the attack again and again while the key is down.
- **ONCE / LOOP**: it runs through its stages once, or starts again when it reaches the sustain point.
- **RESET** off: a new note goes on from where the envelope is. **NOTE OFF**: it waits at zero and starts when the key is let go.
- **POLY / MONO**: each note has its own, or one serves all notes.
- An **Exciter** is an envelope with no sustain, for plucks and hits.
- The amp envelope also has **pan**.

### LFOs

An LFO card shows its rate and timing at the left, its shape and a live trace in the middle, and its level and polarity at the right.
A modulator can be an **LFO**, a **Random LFO** or a **Switcher LFO**.

- **LFO**: sine, triangle, two saws, square, random or smooth random. The rate is free or synced to the song (**sync**).
- **Random LFO**: a new random value every cycle. **shape** takes it from hard steps to a smooth wander. **freq jitter** makes its
  steps uneven in length. These two work on the Random LFO only.
- **Switcher LFO**: two shapes. **every** switches from one to the other every so many cycles. At 0 it blends them with **morph**.
- All three also have:
  - **phase**: where each cycle starts. **RETRIG** restarts it on each note. **BIPOLAR** swings it both ways.
  - **level**: how far it goes, before the amounts it is routed with.
  - **amp jitter**: each cycle comes out a little lower, by chance.
  - **threshold**: values nearer zero than this give zero. The rest is stretched to the full swing.
  - **delay**: it gives zero this long after it starts. **rise** then fades it in, and **fall** fades it out again (fall 0: it stays).
  - **ONCE**: it runs one cycle and stays where that cycle ends.
  - **FAST**: a new random value every control step (1/8 of the sample rate), whatever the rate. That roughens a sound. It is not
    full audio-rate noise.

The card's **•••** opens every control of that modulator.

### Performers and trackers

![The performers tab](screens/magpipes-perform.png)

- **Performers 1 to 3**: step modulators synced to the song. Each has sixteen steps and twelve patterns.
  - Drag the bars to draw. Right-click a step to make it ramp into the next.
  - **step length** (1/32 to a bar), **starts with** (song, note or free), **steps**, **smooth**, **swing**, and **UNIPOLAR** or
    **BIPOLAR**.
- **Trackers 1 to 4** turn an input (key, velocity, mod wheel, aftertouch, breath, pitch bend, random or macros 1 to 4) into a
  five-point curve. For example: "the higher the note, the darker".

### Matrix

Thirty-two rows. Each row has a source, an amount (left of the middle turns it upside down), a destination, and a second source that
scales it (**via**).

- **Sources**: the amp envelope, the eight modulators, three performers, four trackers, sixteen macros, velocity, key, mod wheel, pitch
  bend, aftertouch, breath and the two random values.
- **Destinations**: almost every control. Pitch, every oscillator's pitch, position, mode controls, level, pan, filter and PM depths,
  the phase modulators, noise, the inserts, the filter, amp, feedback, unison, the effects, the effects' sends and the modulators' rates.
- New destinations are added at the end of the list, so a saved row keeps its meaning. The three sends are the last three.

## Drag to assign, and the arcs

![Arcs on the knobs](screens/magpipes-arcs.png)

Every tab that is a modulation source has a handle at its top left: a small ring with a dot. So do the hands and the macro numbers on
the macro strip.

| Do this | What happens |
|---|---|
| Drag a tab (or a macro number) onto a knob | The knob gets an arc, 25 % of its travel to start with. |
| Drag on an arc (the ring round a dial) | Sets how far it reaches, down through zero to the other side. |
| Right-click an arc | Remove it, turn it round, type an exact amount, scale it by a second source, and more. |
| Click a handle | Arms that source. Its arcs go bright and the others dim. A click on any knob connects it there. Click the handle again to put it down. |

Each arc is drawn in its source's colour, from where the knob stands to where the source takes it at full swing. A small dot rides the
arc: where the newest note's value is now. The line at the foot of the screen says what the arc does.

- A **solid** arc is a per-voice route: a row of the matrix. Each note moves on its own.
- A **dashed** arc is a whole-synth route in the MAP. It is used for a knob that has no matrix destination.

A source that reaches nothing yet shows its handle large, in place of its picture.

## The macro strip

Left to right:

- **PB**, **MW** and **AT**: the pitch wheel, the mod wheel (with its name under it) and the pressure, each as a small bar.
- **VEL**, **KEY** and **BR**: the newest note's velocity and key, and a wind controller's breath.
- **ANIMATOR**: the animator's switch, its lock, and a small square with the pad's point.
- **1 to 16**: the sixteen macros. Each has a number, a knob and a name.

Every hand, chip and macro number is a source: drag it onto a knob. A macro's number is lit when the macro moves something, and dim
when it does not. Double-click a macro's name, or the mod wheel's name, to rename it. A name is one line of up to 16 characters. The
names belong to the sound: they are saved with your presets and the project.

## The pattern keys

Twelve keys under the macro strip choose the pattern the performers play. The pattern playing now is lit, with a mark.

- **ALL 1 2 3** says which performers a key sets: all three, or one.
- The menu beside it chooses an octave of real keys (C-1 to C2) that does the same while you play. Those keys do not sound.

## The play view

![The play view](screens/magpipes-play.png)

**PLAY** puts the play view where the top row, the tabs and the editor were. The macros, pattern keys and keyboard stay below.

- **PRESETS**, at the left: the preset list, with its search and filters.
- **THE PAD**, in the middle. Drag the point. The point leaves a trail. X and Y also have a fader each, which a modulator can be
  dragged onto.
- **The macros under the pad**: eight at a time, big. The switch at their left shows **1-8** or **9-16**. The dot over a macro links it
  to the pad, so all sixteen macros can be linked. A small light on the switch means a macro on that page is linked.
- **ANIMATOR**, at the right.
- **CORNERS**, under the animator: what each corner holds, and how much of each corner you hear now.

### The pad

The pad blends four snapshots of the macros. Each corner holds a value for all sixteen macros. Corner 1 is at the bottom left,
corner 2 at the bottom right, corner 3 at the top left and corner 4 at the top right.

- A linked macro is heard at the blend of its four corner values, for where the point stands. In the middle you hear the mean of the
  four. A macro that is not linked is heard at its knob.
- The pad never turns the macro knobs. It moves the values the sound hears, so the host records no automation and UNDO is not filled
  up. A MAP route onto a linked macro adds its swing on top.
- The frame icon at a corner stores the sixteen macro knobs, as they stand, into that corner. The die gives the linked macros random
  values in that corner, on both pages.
- The corners and links belong to the sound. They are saved with your presets and the project. Init has none. UNDO does not bring them
  back.
- The pad's position is two parameters, **Pad X** and **Pad Y**, so a host or a controller can move it.

### The animator

The animator moves the point round one of twelve closed paths: Square, Circle, Triangle, Line, S, Zigzag, Figure Eight, Weave, Four
Petals, Two Rings, Six Petals and Eight Petals. While it runs, Pad X and Pad Y are not used.

- **SPEED**: one lap in 50 seconds up to four laps a second. **Sync** sets one lap to a number of bars instead (1/4 bar to 32 bars).
  While the host plays, a synced lap keeps to the song's bars.
- **Direction**: forward, backward, or back and forth.
- **FOLLOW** runs on. **RETRIGGER** starts the path again at each new note. **FREEZE** stops the point where it is.
- **The lock** keeps the animator's settings when you load another preset. The corners and links still come from the preset.

With the animator off and no macro linked, a sound is exactly as it was.

## The browse view

![The browse view](screens/magpipes-browse.png)

**BROWSE**, or a click on the preset's name, opens the browse view.

- **CATEGORIES**, at the left: all presets, then the families of the factory presets and the kinds in each.
- **PRESETS**, in the middle: a search box, and filters for **ALL**, **FACTORY** or **YOURS**, and **STARRED**. Click a row to load
  it. Click its star to keep it in the starred list. The stars are kept in `Favourites.txt`, in the folder where your presets go, so
  they are the same in every project.
- **THIS SOUND**, at the right: the loaded sound's name, its star, its sixteen macro names and the mod wheel's name. Under it you save,
  rename and delete your own presets.

## The side panel: Vary and From Audio

The side panel opens at the right. The window grows from 1280 to 1560 wide. The panel has two tabs, **VARY** and **FROM AUDIO**, with
the six character knobs under both.

### Vary: variations

![The Vary tab](screens/magpipes-vary.png)

Vary makes new sounds close to the one you have.

- **NEW VARIATIONS** takes the sound as it stands as the original and makes four variations. Nothing changes until you press one of the
  four buttons. Each press is one step of UNDO. **ORIGINAL** goes back.
- **Amount** sets how far each control moves. **Diversity** sets how different the four are from each other. At 0 they are the same
  sound.
- **OSC**, **FILTER**, **MOD** and **FX** choose what may change: the oscillators (position, mode controls, their own filters, pan, fine
  tune, level, PM depth, now and then another wavetable, noise, unison), the filter and the inserts in use, the modulation (the
  envelopes, free LFO rates, the depth of matrix rows in use) and the effects that are on.
- Each control moves only a little, inside a range that stays musical. Vary never touches the master level, voices, glide, pitch and
  bend, the wind controller settings, the macros, the performers, the trackers, the routing, the pad, the animator or the loudness
  settings.
- A list says what the variation that plays changes.
- **KEEP** makes the sound as it stands the new original.
- The same amount, diversity and switches give the same four from the same sound.

### The character knobs

Six knobs, from −100 to +100 %. Each makes one fixed move. At 0 they change nothing, and putting a knob back gives back the sound
exactly. A double-click puts one back to the middle.

- **Brightness**: the filter cutoff (up to 3 octaves either way) and each oscillator's own filter.
- **Thin**: a low cut on each oscillator, fewer and less detuned unison voices, quieter subs. Below 0 the subs get louder, and a sound
  with no sub gets a round one an octave down.
- **Haze**: noise and reverb. A quiet hiss comes in if there is no noise, and a reverb goes into a free effect slot if there is none.
- **Wobble**: how far the LFOs move the wavetable position and the cutoff. If nothing moves them yet, an LFO is put on them.
- **Bloom**: a slower attack, a longer release and a bigger, longer reverb.
- **Complexity**: up to two more oscillators (an octave up, then a fifth above that), deeper phase modulation and deeper modulation.
  Below 0 the other oscillators fade and the modulation gets shallower.

**RESET** puts all six back and the sound with them. **KEEP** puts the knobs back to the middle and keeps the sound as it is. Loading a
preset puts the knobs back to 0.

### From Audio: sounds from a recording

![The From Audio tab](screens/magpipes-from-audio.png)

From Audio turns a short recording into four Magpipes sounds, or into a wavetable. Use one note: a bass hit, a stab, a pluck, a pad
or a sung vowel. It reads WAV, AIFF, FLAC, MP3 and Ogg. Load a file, or drop one on the tab.

- Choose up to 4 seconds of the file on the waveform.
- **Play** plays the chosen part through Magpipes' own output, in the standalone app and in a host alike. The square button stops it.
  It plays at the host's sample rate. It also stops at its end, when the host's transport starts or stops, and when you load a preset
  or a project. It is never saved.
- The preview plays as loud as the synth. Before it plays, the part is measured (integrated LUFS over the whole part). If the synth
  has been sounding over the last 3 seconds (louder than -50 LUFS), the preview is matched to the synth's loudness then. If the
  synth is quiet, it is matched to the loudness target in the LUFS panel (-14 LUFS unless you changed it). It keeps that level to
  its end. A quiet file and a loud file sound about equally loud.
- Its own peaks never go past -1 dBFS. A limiter takes off up to 6 dB from them. A part that would need more (mostly clicks and
  little else) is turned down as a whole, so it plays quieter.
- The synth and the preview together never go past the output ceiling: the limiter's ceiling while the limiter is on, else -1 dBFS.
  Where the sum would, only the preview is turned down, at once, and it comes back up over 150 ms. The synth is never touched. (If
  the synth alone is already over -1 dBFS with the limiter off, the preview only may not make it louder.)
- The small knob beside the square button is the preview's **level**: -24 to +6 dB, 0 dB is matched. Double-click it for 0 dB. Above
  0 dB it only goes as far as the peaks allow. It is saved with the project, not with presets.
- The LUFS meter shows the preview while it plays. The preview is added after the loudness stage, so AUTO LEVEL, trim and the limiter
  act on the synth alone and do the same to it with or without a preview.
- **Use** chooses what MAKE SOUNDS, MAKE WAVETABLE and Play work from: **Whole** (the part as it is), **Tone** (only its steady
  harmonics) or **Hits** (only its clicks, plucks and the noise of its attack). Tone and Hits add up to the whole part.
- **MAKE SOUNDS** measures the part you chose: its pitch, how fast it gets loud and how it fades, its spectrum, where its brightness
  sits and how it moves, how noisy it is, odd against even harmonics, how it wobbles, and how wide it is.
- The same things were measured once for every factory preset. The presets nearest to your recording are the starting points. Then a
  few controls are fitted: the amp envelope, the brightness, the noise and the wobble.
- From **Hits**, the search counts the attack, the loudness shape and the noise more, and the pitch and the harmonics less. It does
  not add an exciter of its own.
- **Match to Imagine**: at Match you get the fit and nothing else. Towards Imagine, more of Vary's variation is added on top.
- **Variant diversity**: at 0 all four start from the nearest preset. Higher, they start further down the list and differ more.
- The line under the button gives the pitch it heard and the nearest presets.
- It works in the background. The sound you hear does not change until you press one of the four buttons. Each press is one step of
  UNDO.
- Each sound plays at the recording's pitch on a key of its own; the panel says which key to play. A bass preset may sit an octave under
  the key.
- It never changes the master level, voices, macros, wind controller settings, bend range, loudness settings, the pad or the animator.
- If nothing can be made, it says why: the part is too short, there is nothing to hear, the file cannot be read, or the stored preset
  measurements are out of date.

**MAKE WAVETABLE** makes a wavetable from the chosen part (or its tone or hits) and puts it into the oscillator chosen beside it (Osc 1
at first). That oscillator's Wavetable is set to User Wavetable. **Detail** says what else it sets up.

- **Full** (the default) builds a whole sound around the table, so it sounds like the recording, not a thin copy of it:
  - The table gets up to 128 frames, one cycle each. More of them sit in the attack, where the sound changes fastest.
  - A one-shot mod envelope sweeps Position through the frames over the held note, in the recording's own time. Then it rests on the
    last frame.
  - The recording minus its harmonics is its air: breath, noise and the attack's click.
    - When the air goes on under the held note (a breath, a bow, a reed), a noise of the type **Recorded** plays the recording's own
      air, and keeps it going for as long as you blow or hold the key, without repeating. Its formants and rattles stay as recorded.
    - When the air is mostly the attack (a pluck, a hit), a noise kind shaped to its spectrum plays it, and a mod envelope gives it
      the attack's short burst.
  - The amp envelope follows the recording's loudness: its attack, decay, sustain and release.
  - When the tone comes in slower than the air, a mod envelope gives the oscillator its own attack.
  - A clear vibrato gets an LFO on the pitch at the same rate and depth. When it starts late or grows in, the LFO gets the same
    delay and fade. When it speeds up or slows down through the note, a slow mod envelope moves the LFO's rate from its early speed
    to its late speed, at the same time as in the recording.
  - A note that slides in from below or above (a scoop) gets a one-shot mod envelope on the pitch with the same size and speed.
  - A note whose pitch drifts while it is held gets a slow mod envelope on the pitch that starts and ends where the drift does.
  - A wide recording gets two unison voices.
  - The oscillator's level and the noise's level are set so the tone and the air each come out as loud as in the recording.
  - The rest of the sound starts from INIT: the other oscillators, the other noise and the filter are off, and the effects and the
    matrix are as INIT has them. It never changes the master level, voices, macros, wind settings, loudness settings, the pad or the
    animator. It leaves alone the mods that MAP routes from.
  - It is one step of UNDO, the table included. The line under the button says what it set up, for example "Osc 1 plays it, swept by
    Mod 1. Air: Noise 1 plays the recording's own air."
- **Clean** makes the table alone, as before: up to 64 cycles, spread from the start to where the sound has faded 30 dB. Nothing else
  changes. It warns when the oscillator is off.
- Each cycle is read at the pitch heard at that moment, drawn at the table's frame length, and turned so the frames line up. It has no
  DC, and every frame is brought up to full level.
- It works in the background, in a second or so.
- The table, the air and everything Full set up are saved with the project and with your presets.
- UNDO takes the table and the air back too: the oscillator gets the wavetable it had before. REDO brings the made ones back.
- **AIR** and **LOW AIR**, under MAKE WAVETABLE, turn the made air wherever it plays: the noise that Full, or the made sound you are
  hearing, put it on. AIR is that noise's volume (0 dB: as loud as in the recording). LOW AIR turns the air under the lowest notes
  down or up; it works on the recording's own air (type Recorded), and is greyed out for a noise kind. Both are that noise's
  **volume** and **low air**, so they are saved with the sound, can be automated, and each turn is one step of UNDO.
- To tell the air from the tone under the lowest notes, Full looks between the harmonics with a fine spectrum (16 cycles at a
  time, with very little leakage from the loud harmonics beside it) and fills each harmonic's place from the air either side.
- A part with no steady pitch (a noise, a drum, a chord) or one that is too short gives a message, and the oscillator keeps what it had.
- **Keep my wavetable** (on at first): when you load one of the four made sounds after making a wavetable from the same file, that
  sound keeps your table on its oscillator. With Full it also keeps the sweep, the air and the vibrato, where the sound has a free
  noise, mods and slots. The table is tuned to the key that sound plays on. Turn the switch off and a made sound brings its own
  wavetable. A table from another file, or one you replaced since, is not kept. The switch and the made table are saved with the
  project, so after you reopen it the made sounds still keep your table.

What it does not do:

- The four sounds are factory presets moved towards the recording. They share its pitch, its loudness shape and its brightness, not
  its exact tone. For its exact tone, make a wavetable.
- The recording's air is up to 4 seconds of it. A held note goes on with stretches of that, so a breath that changes over a long
  time (gets rougher, say) stays as it was in those 4 seconds. Right at each harmonic the air
  cannot be heard apart from the tone, so it is filled in from the air on either side; a narrow whistle exactly on a harmonic is lost.
- Pitch moves come back as one vibrato (with its delay, fade and one change of speed), one scoop and one drift. A vibrato that
  speeds up and then slows down again comes back as its early and late speeds only, and a melody of several notes does not come back.
- Full plays the recording's timeline on every note. A short key press cuts the sweep and the envelopes short, and a long one rests
  on the last frame.
- Tone and Hits split one recording by how steady it is. It does not separate a mix into instruments, follow chords or several notes,
  or rebuild the recording's own effects.

When the factory presets or the engine's sound change, measure the presets again:
`skweepy_magpipes_check --features Source/star/StarPresetFeatures.h`. The check tool fails until you do.

## MAP

![The MAP panel](screens/magpipes-map.png)

**MAP** on the header opens the MAP panel. Click any knob, slider or button to give it to a controller (MIDI learn). Or drag a
modulator from the panel onto a control.

- Every matrix source is in the panel: the amp envelope, the modulators, performers, trackers, macros, velocity, key, wheels,
  aftertouch, breath and the two random values. Two more, **LFO A** and **LFO B**, are the MAP's own LFOs.
- A MAP route moves the value the sound hears, not the knob. It runs one block behind the sound. A per-note source is taken from the
  newest note.
- While MAP is open, each modulator card shows every one of its controls in a small grid, so a source can be dropped on any of them.
- Routes from Magpipes' own sources belong to the sound. They are saved with your presets and the project, and a preset load replaces
  them with that preset's own. Controller routes and routes from LFO A and LFO B belong to the project: a preset load leaves them
  alone.

See [the mapping guide](MAPPING.md) for the rest of MAP.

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
preset has them. With the NuRAD at its factory settings the middle octave plays MIDI notes 58 to 74. For a bass preset turn **SEMIS**
down by 12 or 24, or use the NuRAD's octave rollers.

### The controls

They are on the **Voice** tab (or the Pitch section's **•••**), in the box **NURAD · BREATH**.

- **Wind controller**: **Auto**, **Off** or **On**.
  - **Auto** (the default) switches all of the above on when breath is found. It stays off for a keyboard, a piano roll and an MPE
    controller: for them nothing is different.
  - **Off**: breath is not looked for. A NuRAD then plays like a keyboard.
  - **On**: always one breath-played voice. It is silent until breath arrives.
  - Loading a factory preset puts it back to **Auto**. Your own presets keep what you saved.
- **Breath > level**: how much the breath is the loudness (100 %: all of it).
- **Breath > bright**: how far the breath opens the filter, for sounds that do not route breath to the filter themselves.
  - At 50 % (the default) the filter is two octaves lower at no breath and where the sound has it at full breath. At 0 the breath
    leaves the filter alone.
  - A sound with a matrix row from **Breath** to **Filter Cutoff** keeps exactly its own amount, and the knob does nothing for it.
    Every factory preset has such a row. Set its amount on the **Matrix** tab.
  - It works when the filter is on. A comb filter and a high-pass are left alone.
- **Lip > vibrato**: the depth at full lip, 0 to 100 cents. At 0 the lip is only the mod wheel.
- **Smoothing**: takes the steps out of the breath data.
- The line under the knobs says whether a wind controller is being heard. The bar beside them, and **BR** on the macro strip, show the
  breath.

Breath is also a matrix source and a tracker input, for anything else you want it to move.

### If your NuRAD is not at factory settings

- Breath sent as CC 11, CC 7, CC 20 or channel aftertouch is found after two tongued notes in a row. Until then notes play as keys do.
- The 14-bit breath settings are understood.
- The NuRAD's poly modes send several notes at once. Magpipes plays the newest one. Use **unison chord** for parallel intervals.

### MPE

An MPE controller is not treated as a wind controller. Each note keeps its own voice, pitch bend and pressure.

See [How it reads the NuRAD](NURAD.md) for what the NuRAD sends and how the breath is found.

## The factory presets

300 factory presets in twenty families of fifteen:

| Group | Families |
|---|---|
| Bass | Organ Bass, Reese, Donk, Wobble, Talk Bass, Acid, FM Bass, Sub, Square Stack, Rubber, Metal, Growl, Formant |
| Other | Stab, Garage Keys, Pluck, Sync Lead, Pipe Lead, Pad, FX |

Every preset is thick and layered:

- **Basses**: a wide detuned unison top (three to five voices) over a solid mono sub. The low end stays tight in mono.
- **Leads**: five to seven unison voices spread wide, a second layer an octave below, and Dimension for width.
- **Pads**: seven or eight voices, wide and detuned, with Dimension.
- **Keys, plucks and stabs**: unison, a second oscillator layer and Dimension. Stabs keep their unison voices as the chord.

In every factory preset the mod wheel moves the cutoff, and aftertouch and breath open the filter.

**Four named macros.** Every preset has four macros that do something musical, named for what they do. They load at 0, so the preset
sounds as it was made; turn them up to hear them. Each family has its own four. Some examples:

| Family | Macro 1 | Macro 2 | Macro 3 | Macro 4 |
|---|---|---|---|---|
| Organ Bass | Cutoff | Drawbars | Drive | Space |
| Reese | Cutoff | Detune | Drive | Movement |
| Wobble | Cutoff | Wobble | Growl | Drive |
| Talk Bass | Vowel | Throat | Talk | Drive |
| Acid | Cutoff | Resonance | Squelch | Drive |
| Metal | Cutoff | Ring | Clang | Fracture |
| Garage Keys | Cutoff | Soft | Chorus | Space |
| Sync Lead | Sync | Bright | Vibrato | Space |
| Pipe Lead | Tone | Air | Vibrato | Flutter |
| Pad | Bright | Motion | Air | Space |

- A **Space** macro brings in a reverb that waits in a free effect slot at mix 0, with a character that suits the family.
- **Vibrato** and **Flutter** on the leads use an LFO with a delay, so they come in after the note starts. Flutter also falls away.
- **Motion** on the pads starts a looping envelope.
- **Soft**, **Bright** and **Air** use the oscillators' own filters.

**The pad.** On every pad and lead, macros 1 and 2 are linked to the pad. Corner 1 is where the sound loads. Corner 2 opens macro 1;
corner 3 opens macro 2; corner 4 opens both. While a macro is linked, the pad moves it and its knob is not heard. To use the knob,
turn the link dot over it off in the play view. The pads also have an animator shape ready: switch the animator on to move them.

Each preset was rendered playing a bass-house riff and levelled to its family's loudness. The check tool plays every one of them on
each build: each must sound, stay clean and not clip. It also checks that each macro, turned up, changes the sound.

## Install

The downloads are `Magpipes-macOS.zip`, `Magpipes-Windows.zip` and `Magpipes-Linux.tar.gz`. On a Mac run `Install Magpipes.command`; in
Ableton Live it appears under Plug-Ins > VST3 > Skweepy > Magpipes. See [Using it in Ableton Live](ABLETON.md).

## Loudness

The LUFS pill on the header opens the loudness meter, AUTO LEVEL, output trim and true-peak limiter. They are the same in every Skweepy
plug-in and stay put when you change presets: see [the loudness guide](LOUDNESS.md).
