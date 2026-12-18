# Mockingbird

Mockingbird makes one sound out of two. It takes each sound apart into four things, then **Blend** moves every note from sound A to
sound B: with one slider, over the length of the note, by how hard you play, across the keyboard, or by hand on an XY pad.
**Advanced** lets you choose, part by part, which sound each one comes from.

![The Mockingbird window](screens/mockingbird.png)

## What a sound is taken apart into

When a sound goes into slot A or B, Mockingbird works on the recording itself (the waveform, sample by sample):

1. **The attack sample.** The start of the note, before it settles into a steady repeating wave: the pluck, the chiff, the click. It is
   kept as a short piece of the recording. The display shades it red.
2. **The cycles.** After the attack, the recording is cut at every repeat of its wave. Each cycle is stored at one common length, lined
   up with the others, so a note can be played at any pitch by reading the cycles faster or slower.
3. **The pitch curve.** How long each cycle was in the recording, which is the note's pitch over time: glides, drift, vibrato.
   The white line in the display.
4. **The amp curve.** How loud each cycle was: the swell, the decay, the tremolo. The coloured line in the display.

The two sounds are morphed, not layered. Every cycle of each sound is measured as a set of harmonics, and the note you hear is one new
wave whose harmonics lie between the two sounds' harmonics, played with a pitch curve and an amp curve that lie between theirs.

## Blend

The **Blend** panel is where a hybrid is usually made.

- **Blend:** one slider from A to B for every part at once (cycles, pitch curve, amp curve, attack). The A and B buttons jump to the ends.
- **Over Time:** each note travels while it is held. **Amount** is how far (to the right towards B, to the left back towards A),
  **Time** how long the trip takes (20 ms to 20 s), **Curve** its shape (early: moves fast then settles; late: waits, then moves).
- **Velocity:** harder notes start further towards B (a negative amount: towards A).
- **Note Range:** from the **Low** note to the **High** note the blend moves by **Amount**, so low notes can be A and high notes B.
- **XY pad:** left to right moves the **timbre** (the cycles and the attack) from A to B; bottom to top moves the **movement** (the pitch
  curve and the amp curve). It is two automatable parameters, XY Pad X and XY Pad Y. The ring shows where the newest note actually is
  after all the moves. Double-click to go back to A.
- **Moves reach:** Cycles, Pitch, Amp and Attack switch which parts the moves (time, velocity, note range and the XY pad) change. With
  Cycles off, for example, a note keeps its waveform while its pitch and loudness shape travel from A to B.

All of these add up for each note on its own, so a chord can have every note at a different place between A and B. Changes are smoothed
(about 12 ms), so moving any of them while a note plays does not click.

**Advanced** switches the Blend slider off and uses the per-part rows below instead. The moves still apply on top.

## Advanced: one blend per part

The **Advanced** panel has one row for each part. Each row slides from A to B; the A and B buttons jump to either end. It is greyed out
until Advanced is on. Projects and presets saved before Blend existed open with Advanced on, so they sound as they did.

- **Cycles:** whose waveform is played.
- **Pitch curve:** whose glides and vibrato the note follows.
- **Amp curve:** whose loudness shape the note has.
- **Attack:** whose attack sample starts the note.

For example, with Organ in A and Voice in B: Cycles on A and both curves on B gives an organ tone that swells and wavers like a singer.

With Cycles between A and B, **Cycle hybrid** chooses how the two waveforms are combined:

- **Morph** (the default): one new wave is made for every cycle. Each of its harmonics lies between A's and B's: the level moves on a
  decibel scale and the phase turns the short way round. At half-way you hear a single sound that is neither A nor B, not the two together.
- **Layer:** both cycles are played at once, crossfaded.
- **Alternate:** whole cycles are played, some from A and some from B. At the half-way point every other cycle is B's, which adds a tone
  an octave below the note.
- **Splice:** every cycle is A's front joined to B's back. The slider moves the join.

The display beside the rows shows the cycle being played.

## The other controls

**Curves and attack**

- **Pitch Amt:** how strongly the pitch curve is followed (0 % is a steady pitch, 200 % doubles every glide and vibrato).
- **Amp Amt:** how strongly the amp curve is followed (0 % is a steady level).
- **Atk Level:** the attack sample's volume. At 0 % the note starts straight on the cycles.
- **Atk Key:** whether the attack sample is transposed with the key (100 %) or always plays at its recorded pitch (0 %).

**Play**

- **Speed:** how fast the note moves through its cycles and curves.
- **Loop** and **Loop From:** what a held note does at the end of the cycles: stop (Off), jump back (Forward) or turn round
  (Back and Forth). Loop From is where the loop begins.
- **Fade In, Release, Glide, Mono, Bend, Vibrato** (the mod wheel's vibrato depth).
- **Breath:** the wind controller setting. **Auto** (the default): a wind controller plays as one breath-led line from the moment
  its breath is seen, and a keyboard plays as always. **Off:** breath is ignored, and a wind controller plays like a keyboard.
  **On:** breath is expected, so nothing sounds until it comes.
- **Bright:** with a wind controller, how much a softer breath darkens the tone (0 %: not at all). It does nothing for a keyboard.

Breath and Bright are your settings, not the preset's: loading a preset does not move them.

It plays sixteen notes at once. Mono plays one, and held notes slide without a new attack. A wind controller always plays one.

## Wind controllers and MPE

No setup is needed for a NuRAD, an EWI, a LinnStrument or any other MPE controller.

### A NuRAD or an EWI, out of the box

Plug in a NuRAD at its factory settings, load any preset and play. There is nothing to set up on either side.
[The NuRAD page](NURAD.md) lists what the instrument sends; this is what Mockingbird does with it.

| On the NuRAD | What Mockingbird does |
|---|---|
| Blowing (CC 2) | The loudness of the note, smoothed over about 12 ms so the 127 steps are not heard. No breath is silence. It is also the brightness: a softer breath is a darker tone. **Bright** sets how much. At full breath the preset's tone is untouched. |
| Starting a note | The note starts: its attack sample, then the cycles from their beginning. The loudness is the breath's. The velocity still does what it does from a keyboard (Blend over Velocity). |
| Slurring to another fingering | One line is one voice, on every preset, whatever the **Mono** switch says. A slur moves the pitch of the sounding note and starts nothing again: no second attack, and the note keeps its place in the two sounds. |
| Stopping the breath | The note is released. |
| Biting the mouthpiece (CC 65 and CC 5) | Slurs glide while you bite. Harder is longer: up to a quarter of a second, or up to the **Glide** knob when that is set longer. No bite, no glide, unless the preset glides by itself (Mono on, with a Glide time). |
| Lip sensor (CC 1; CC 4 on older firmware) | Vibrato depth: 5.5 Hz, 35 cents each way at full lip. If the **Vibrato** knob is set deeper than 35 cents, the knob is the depth at full lip. |
| Thumb pads and lever (pitch bend) | **Bend** is 2 semitones out of the box, the range the NuRAD assumes. |
| Panic (CC 123) | Stops the note. |
| Menu actions (CC 7 = 100, CC 11 = 127) | Nothing, unless one of them is your breath. |

- **Where the setting is:** the **Breath** menu in the Play panel: Auto, Off, On. On Auto all of the above switches on by itself when
  breath is found, and stays off for a keyboard, a piano roll or an MPE controller.
- **Breath on another controller:** if your NuRAD sends its breath as CC 11, CC 7, CC 20 or aftertouch, it is found after two tongued
  notes. The first of them plays like a keyboard note. 14-bit breath is understood.
- **The brightness:** Mockingbird has no filter, so the wind voice has a gentle one of its own (12 dB per octave, no resonance). It is
  wide open at full breath and closes as the breath gets softer, never below the note's third harmonic. With Bright at 50 % a soft
  breath brings it down to about 2 kHz. A keyboard note does not pass through it.
- **A keyboard with a breath controller** (CC 2) is heard as a wind instrument too, so it plays one line. For chords set Breath to Off;
  the breath is then ignored.

### MPE and keyboards

- **LinnStrument and other MPE controllers:** MPE switches on when the controller announces it, or when notes arrive on several
  channels at once. Every note then has its own pitch bend (48 semitones unless the controller says otherwise) and its own
  pressure for loudness. A chord can have one finger sliding while the others stay still.
- **A plain keyboard** plays by velocity, as before.

## Using your own sounds

Click **Load file...** on a sound, or drop an audio file on it (WAV, AIFF, FLAC, OGG or MP3). Drop two files at once to fill A and B.

- Use a recording of **one held note**, with its start. Up to 8 seconds are used.
- Chords, drum loops and noise have no single repeating wave. Mockingbird still loads them, in equal slices, and the display says
  "no steady pitch".
- A loaded recording is saved inside your project and inside your presets, so they open on another computer.
- A file is analysed **in the background**: the sound button says "analysing..." and the old sound keeps playing until the new one is
  ready, so loading never makes the audio stutter. (When a project opens, its sounds are analysed straight away, so an offline bounce
  starts with the right sound.)
- If nothing in a file can be cut into cycles (silence, a single click), Mockingbird says so and keeps the sound you had.

Six sounds are built in: Pluck, Bowed, Flute, Voice, Brass and Organ. There are 20 factory presets: 14 per-part hybrids (Advanced) and
6 Blend presets (Voice Becomes Brass, Touch Pluck to Bow, Flute Low Brass High, Organ Breathes Voice, Timbre Here Motion There,
Fade Back to A).

## Things to try

| Sounds | Try | What you should hear |
|---|---|---|
| Your voice (A) + a synth (B) | Over Time, Amount 100 %, Time 2 s | Every note starts as your "ah" and turns into the synth |
| Guitar (A) + flute (B) | Velocity 100 % | Soft notes pluck like the guitar, hard notes breathe like the flute |
| Bass (A) + bell (B) | Note Range 100 %, Low C2, High C5 | The bottom of the keyboard is the bass, the top the bell |
| Any two | XY pad: drag right, then up | Right: the waveform changes, the movement stays. Up: the vibrato and swell change, the tone stays |
| Bowed (A) + Voice (B) | Over Time 100 %, Moves reach: Cycles off | The bow's tone keeps playing while the vibrato and swell become the singer's |
| Any two | Blend 0 % to 100 % while holding a chord | One smooth change, no clicks or zipper noise |
| Any preset | Hold 16 notes | All sound; the window shows no dropouts |
| Any preset, on a NuRAD | Tongue a note, slur up a fifth, then bite and slur back | One voice: the slur has no new attack, and the bitten one glides |

## Limits

- **Noisy or unpitched sounds** (breath noise, cymbals, chords) have no single repeating wave. They load in equal slices and the display
  says "no steady pitch"; blending with them works but sounds grainy rather than smooth.
- **Very short sounds** (under about 6 ms) are refused with a message; the previous sound stays.
- **Silence or hiss around the note** (a note bounced from a project, with seconds of nothing after it) is left out: only the
  sounding part is cut into cycles, and a stretch with no pitch of its own keeps the pitch the note had, so it cannot detune the
  pitch curve.
- **Only the first 8 seconds** of a recording are used, and recordings above 48 kHz are halved (the cycles do not need more).
- **Strong vibrato or pitch slides** in a recording are kept as its pitch curve, so set Pitch Amt to 0 % if you want only its tone.
- Sixteen loud notes at once add up: turn the Volume down for big chords (the output bends over smoothly instead of clipping hard).

## Install

The downloads are `Mockingbird-macOS.zip`, `Mockingbird-Windows.zip` and `Mockingbird-Linux.tar.gz`. Install it the same way as
Skweepy Cheep: see [Using it in Ableton Live](ABLETON.md). In Live it is under Plug-Ins > VST3 > Skweepy > Mockingbird.

## Loudness

The LUFS pill in the top bar opens the loudness meter, AUTO LEVEL, output trim and true-peak limiter. They are the same in every Skweepy plug-in and stay put when you change presets: see [the loudness guide](LOUDNESS.md).
