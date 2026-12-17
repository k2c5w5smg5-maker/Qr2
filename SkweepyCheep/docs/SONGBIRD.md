# Songbird

Songbird turns your voice into MIDI. Sing or hum a melody and it plays notes; beatbox and it plays drums; do both at once and the hum
plays the bass while the beatbox plays the kit. It works like Dubler 2, rebuilt from scratch.

![Songbird](screens/songbird.png)

## Getting it into Ableton Live

There are two ways. The standalone app is the easiest.

**The standalone app (Mac and Linux).**
1. Open the Songbird app and pick your microphone in its Settings.
2. The app makes a MIDI port called **Songbird**. In Live open Settings > Link, Tempo & MIDI and turn **Track** on for the Songbird input.
3. On any instrument track set **MIDI From** to Songbird, then arm the track or set Monitor to In.

On Windows an app can't make its own MIDI port. Install the free loopMIDI, make a port, and pick it as Songbird's MIDI output in the
app's Settings. Then choose that port as the instrument track's MIDI From.

**The VST3 inside Live.**
1. Put Songbird on an audio track whose input is your microphone, with Monitor set to In.
2. On an instrument track set MIDI From to that audio track and pick **Songbird** in the box under it.

Songbird also has a simple sound of its own (SOUND & SETUP page), so you hear something before anything else is set up. Turn it off when
your real instrument is playing.

The header shows how long a sung note takes to become MIDI (about 28 ms) and where the MIDI is going.

## The modes

- **Pitch**: your voice plays notes.
- **Triggers**: your voice plays the eight pads.
- **Pitch + Triggers**: a pitched hum plays notes on the note channel; an unpitched sound (a kick, snare or hat) plays a pad on the drum
  channel.

## PLAY

- **Key and Scale**: notes snap to the key. Fifteen scales, from Chromatic to Bebop Dominant. **FIND KEY** listens to about eight
  seconds of singing and picks the key and scale for you.
- **Stickiness**: how far past the half-way point between two notes your voice has to go before the note changes. Higher holds a wobbly
  voice on its note; lower follows small moves.
- **Octave** and **Transpose**: move everything you play.
- **Note Speed**: how long a pitch must hold before a note starts. **Release**: how long after you stop before the note ends.
- **Tracking**: how clearly pitched a sound has to be. Loose catches breathy singing; strict ignores noise.
- **Legato**: on, a new note slides from the last without a new attack; off, each note is struck again.
- **Accents**: a sudden push in your voice strikes the note again.
- **Vel Follows** and **Velocity**: how much the velocity follows how loud you sing, and the velocity when it doesn't.
- **Lowest** and **Highest**: the range of notes it listens for. Narrow it to your voice for the steadiest tracking.
- **Threshold** and **Input**: how loud you must be before it listens, and the input level. **CALIBRATE** listens to two seconds of the
  room (stay quiet) and sets the threshold just above the noise.

## CHORDS & BEND

- **Chord**: play a chord from each sung note. Scale Triads, Scale 7ths and Scale Add 9 build the chord from the key, so it always
  fits; the rest (Power, Octaves, Major, Minor, Sus, 7ths, Minor 9) are fixed shapes.
- **Voicing**: your note on top, at the bottom, voice-led (moves as little as possible between chords) or open.
- **Chord Octave** and **Bass Note**: move the chord, and add the root an octave below.
- **Bend**: send pitch bend so the instrument follows your voice between the notes. **Range** must match the instrument's bend range.

## TRIGGERS

![Triggers](screens/songbird-triggers.png)

Eight pads, each with its own note (General MIDI drums by default, channel 10).
- **Kick, Snare and Hat** work without training: a low thump plays the kick, a "k" or "psh" the snare, a "ts" the hat.
- **Training**: press **TRAIN** on a pad and make your sound five times. The pad then answers that sound. Training a built-in pad
  replaces its built-in rule. **CLEAR** forgets what it learned. Trained sounds are saved with your Live set and with user setups.
- **Sensitivity**: how sure Songbird must be before it plays a pad, and how sharp a sound has to start.
- **Speed**: Fast (about 11 ms), Normal (about 21 ms) or Careful (about 43 ms). Careful tells similar sounds apart better.

## CONTROLLERS

Four controller slots, each with a source, a CC number, a low and high value, smoothing and a curve.
- **Loudness**, **Brightness** (dark "oo" to bright "ee"), **Vowel**, **Pitch** (how high within your range) and **Noise** (how
  breathy).
- By default loudness goes to CC 2 (breath) and brightness to CC 74 (filter cutoff), so a breath-controlled patch or a filter
  follows your voice.

## SOUND & SETUP

- The built-in sound (Sine, Soft Saw, Square, Pluck, Pad or Bass) and drum kit, their levels, and how much of your own voice to hear.
- The MIDI channels for notes and for pads.
- **PANIC** in the header stops every note.

## From a recording (voice memos)

Songbird can also turn a recording into MIDI: a phone voice memo, a hummed idea, a sung take from your DAW.
- Press **OPEN RECORDING...** (top right) or drop the file anywhere on Songbird. It reads **M4A** (iPhone Voice Memos), WAV, AIFF,
  MP3, FLAC and OGG, up to 20 minutes. On Mac every format opens directly. On Windows and Linux, M4A needs
  [ffmpeg](https://ffmpeg.org) installed (Songbird finds it on the PATH or in Homebrew's folders); the other formats open directly.
- Songbird finds your notes the same way it does live, using the **Play** page's key and scale, octave, transpose, stickiness,
  tracking, range and threshold. Set those first (or press **FIND KEY** while singing along) and open the file again to redo it.
- It works out how far off concert pitch you sang (a phone memo is often a little sharp or flat) and corrects for it. The panel shows
  how many cents it moved you.
- Short scoops and fall-offs at the start and end of a note are folded into the note, and a repeated note sung twice stays two notes.
- The panel shows the notes in a small piano roll. Choose the **tempo** (it starts at your song's tempo) and a **grid**:
  *As sung* keeps your timing; 1/8, 1/16, 1/8 triplets or 1/32 snap the notes.
- **SAVE MIDI...** writes a .mid file. **DRAG MIDI OUT** drags the clip straight onto a track in Ableton or any DAW.
  **LISTEN AGAIN** redoes the notes after you change a setting.

## Setups

21 ready-made setups in four groups: Pitch, Horn, Chords and Triggers (for example Chord Singer, Beatbox Kit and Beatbox + Bass Hum).
SAVE keeps your own, trained pads included.

## Loudness

The LUFS pill in the top bar opens the loudness meter, AUTO LEVEL, output trim and true-peak limiter. They are the same in every Skweepy plug-in and stay put when you change presets: see [the loudness guide](LOUDNESS.md).
