# Mockingbird

Mockingbird makes one sound out of two. It takes each sound apart into four things and lets you choose, part by part, which sound each
one comes from.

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

## Making a hybrid

The **Hybrid** panel has one row for each part. Each row slides from A to B; the A and B buttons jump to either end.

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
- **Breath:** on Auto, breath from a wind controller sets the level as soon as it is seen. Off ignores it.

It plays eight notes at once. Mono plays one, and held notes slide without a new attack.

## Wind controllers and MPE

No setup is needed for a NuRAD, an EWI, a LinnStrument or any other MPE controller.

- **NuRAD and EWI:** the breath is found by itself (CC 2, 11, 7, 20 or aftertouch) and sets the loudness of every note. With no
  breath there is no sound. The pitch bend and the lip sensor (as the mod wheel) work as they do on Skweepy Cheep.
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

Six sounds are built in: Pluck, Bowed, Flute, Voice, Brass and Organ. There are 14 factory presets.

## Install

The downloads are `Mockingbird-macOS.zip`, `Mockingbird-Windows.zip` and `Mockingbird-Linux.tar.gz`. Install it the same way as
Skweepy Cheep: see [Using it in Ableton Live](ABLETON.md). In Live it is under Plug-Ins > VST3 > Skweepy > Mockingbird.

## Loudness

The LUFS pill in the top bar opens the loudness meter, AUTO LEVEL, output trim and true-peak limiter. They are the same in every Skweepy plug-in and stay put when you change presets: see [the loudness guide](LOUDNESS.md).
