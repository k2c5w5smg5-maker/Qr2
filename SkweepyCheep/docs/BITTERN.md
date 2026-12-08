# Bittern

Bittern is Skweepy's **monophonic bass synth for wind controllers** like the NuRAD and the EWI. It comes as a VST3 and a standalone app, for
macOS, Windows and Linux. It has three bass synths, each on its own screen:

| Screen | Synth | What it is |
|---|---|---|
| **Analog** | a virtual-analog bass | One oscillator morphs sine > triangle > saw > square. There is a second oscillator, a sub (sine or square, one or two octaves down) and noise. |
| **Wavetable** | a wavetable bass | Kiwibird's 16 wavetables, up to 4 detuned voices, a position envelope and a sine sub. |
| **FM** | an FM bass | Three sine operators in four algorithms, a depth envelope, feedback and a sine sub. |

All three are monophonic. Each synth has its own copy of everything below: Wave Sweep, a filter with 12 types and a large filter editor,
filter and amp envelopes, an LFO, a ring modulator, distortion and a flanger. The power switch beside each tab turns that synth on. More
than one can play at once, for a layered bass.

- [Installing](#installing)
- [Playing it from a wind controller](#playing-it-from-a-wind-controller)
- [The screens](#the-screens)
- [The filter and its editor](#the-filter-and-its-editor)
- [Wave Sweep: the filter envelope sweeps the wave](#wave-sweep-the-filter-envelope-sweeps-the-wave)
- [Effects](#effects)
- [Presets](#presets)

## Installing

Download `Bittern-macOS.zip` (or the Windows or Linux one) from the latest build, and follow `READ-ME-FIRST.txt` inside it. On a Mac:
1. Double-click **Install Bittern.command**.
2. In Ableton Live, turn on *Use VST3 Plug-In System Folders* and click Rescan.

Bittern is under *Plug-Ins > VST3 > Skweepy > Bittern*.

## Playing it from a wind controller

No setup is needed. Bittern reads your controller the same way Skweepy Cheep does (see [the NuRAD guide](NURAD.md)):

- **Breath.** Breath is found automatically on CC2, CC11, CC7, aftertouch, and the others in the *Breath In* menu. Then it sets the level and
  opens the filter (each synth's *Breath* knob on the filter sets how far). The header shows **BREATH FOUND** once it arrives. Pick a source
  in *Breath In* only to force one. That setting stays when you change presets.
- **Dynamics.**
  - *Auto* uses breath when there is breath and key velocity when there isn't, so a keyboard plays it too.
  - *Breath* or *Velocity* forces one of them.
- **Curve** shapes the breath response. Below 1 is easier to open up; above 1 needs more air.
- **Glide.**
  - *Legato* (the default) glides only between slurred notes; *Always* glides on every note.
  - The *Glide* knob sets the time.
  - A wind controller's glide or portamento controller overrides the time.
- **Mono, last-note priority.** A new key takes over without retriggering the envelopes while you are still blowing. Releasing it goes back to
  a key still held.
- **Bend** sets the pitch-bend range. **Vibrato** sets how deep the mod wheel (CC1) vibrato goes.
- **Octave** (in the header) shifts the whole instrument, for a controller that sits high.

With an MPE controller such as a LinnStrument, Bittern plays the newest note, with that note's own bend, pressure and slide.

## The screens

Each screen has three columns.

**Left: the oscillators.**
- A picture of one cycle of the wave. It is dim as set, and bright where Wave Sweep takes it.
- The synth's own controls:
  - *Analog:* Shape, Width (pulse width), Noise, Osc 2 (wave, level, semitones, detune), Sub (level, wave, octave).
  - *Wavetable:* Table, Position, Pos Env with its attack and decay, Voices and Detune, Sub.
  - *FM:*
    - Algorithm: *Stack 2>1>C*, *Pair 1+2>C*, *Twin 1>C + 2* or *Growl 1>C fb*.
    - Carrier ratio; both operators' ratio and depth; Feedback; Sub.
    - The depth envelope (amount, attack, decay, sustain, release).
- *Level & Tuning:* level, octave, semitones, fine.
- *Amp Envelope:* attack, decay, sustain, release.

**Middle: the filter.** The large square filter editor sits above the filter type menu and the filter's knobs (see below).

**Right: the effects.** LFO, ring mod, distortion and flanger.

## The filter and its editor

There are **12 filter types**:

| | | |
|---|---|---|
| Ladder LP 24 (the classic, warm, self-oscillating ladder) | Ladder LP 12 | Low-pass 24 |
| Low-pass 12 | High-pass 24 | High-pass 12 |
| Band-pass 12 | Band-pass 24 | Notch |
| Comb + (tuned to the cutoff) | Comb − (hollow, an octave down) | Vowel (three formants) |

**The editor** is the big square. It shows:
- the filter's response curve for the type you chose: frequency across, level up;
- a handle you drag. Across sets the **cutoff** and up sets the **resonance**.

To edit:
- The **mouse wheel** sets the filter **drive**.
- **Double-click** resets cutoff, resonance and drive.

While a note plays, a white **NOW** line shows where the cutoff actually is. That includes the envelope, breath, LFO and key tracking.

The knobs under the square:
- **Drive.**
- **Env Amount**: how far the filter envelope moves the cutoff, up to ±6 octaves.
- **Key Track.**
- **Breath**: how far breath opens the filter.
- The filter envelope: **Attack**, **Decay**, **Sustain**, **Release**.
- **Wave Sweep** (below).

## Wave Sweep: the filter envelope sweeps the wave

Each synth's **Wave Sweep** knob routes the filter envelope into the wave itself, so the wave changes along with the filter.

| Synth | What the filter envelope sweeps |
|---|---|
| Analog | the oscillator's shape: sine > triangle > saw > square, and the pulse width |
| Wavetable | the wavetable position, through the frames |
| FM | the operators' depth (the FM index), so the tone gets brighter and more metallic |

How it behaves:
- Positive values sweep forwards as the envelope rises; negative values sweep backwards.
- The knob appears both on the oscillator panel and under the filter.
- The wave picture shows where it lands at the envelope's peak.
- With a slow attack and the breath on the filter, it becomes a breath-shaped wave morph.

## Effects

Every synth has its own effects. They run in this order after the oscillators:

ring mod > filter > amp > distortion > flanger

- **LFO**
  - Shapes: sine, triangle, saw up and down, square, sample & hold, and smooth random.
  - Rate: free (Hz), or synced to the host tempo from 2 bars down to 1/32, with dotted and triplet values.
  - *Retrigger* restarts it with each new note.
  - It can modulate four things at once: **Pitch** (up to 12 semitones), **Cutoff**, **Wave** (the same target as Wave Sweep) and **Volume**.
- **Ring Mod**
  - *Follow Note*: the carrier is a ratio of the note.
  - *Fixed Hz*: the carrier stays at a set frequency.
  - Mix.
  - It comes before the filter, so the filter can tame it.
- **Distortion**
  - Types: Tube, Hard Clip, Fold and Bit Crush.
  - Drive, Tone (a low-pass after it) and Mix.
- **Flanger**: stereo, with rate, depth, feedback and mix.

A soft limiter on the output keeps three synths at full tilt under 0 dBFS.

## The wobble

Four green knobs under the tabs move all three synths together, in time with the song (120 BPM when there is no host tempo).
The wobble starts at its top on the first note of a phrase.

- **Rate:** how fast it goes round, in note lengths from a whole bar to 1/32, with triplets.
- **Filter:** how far it closes the filter each time round, up to five and a half octaves.
- **Morph:** how far it swings the wave: the analog shape, the wavetable position, the FM depth.
- **Grit:** how hard the wave is folded over at the top of each wobble. The lows go round the fold, so the bottom stays solid.

With Filter, Morph and Grit all down the sound holds still. Out of the box Bittern opens as **Big Wobble**: two detuned saws, a
strong sub, filter drive and an eighth-note wobble. Projects and presets saved before the wobble existed load with it off.

## Presets

There are 32 factory presets:

- **Wobble:** Big Wobble, Talking Wobble, Growl Chew, FM Yoi, Reese Tide, Grit Pump, Triplet Womp, Stack Wobble.
- **Analog:** Moog Low, Wind Bass, Acid Squelch, Morph Sweep, Ring Thump, Flanged Pulse, Comb Pluck Bass, Fuzz Saw.
- **Wavetable:** Growl Sweep, Vowel Wah, Fold Wobble, Sync Pluck, Reese Table, Stair Crush, Organ Bass, Glass Ring.
- **FM:** DX Bass, Slap FM, FM Growl, Tine Sub, Metal Wobble, Breath FM.
- **Layered** (more than one synth at once): Triple Stack, Analog + Growl.

Loading a preset turns to the screen of the synth it plays.

**Save** stores your own presets as `.bittern` files:
- macOS: `~/Library/Audio/Presets/Skweepy/Bittern`
- Windows: `Documents/VST3 Presets/Skweepy/Bittern`
- Linux: `~/.config/Skweepy/Bittern/Presets`

The preset menu loads them and can delete them.

## Checks

`skweepy_bass_check` runs with the tests (`ctest`). It checks that:
- every factory preset plays at a sensible level without clipping;
- all 12 filter types play on all three synths;
- Wave Sweep brightens the wave on each synth;
- breath, legato and last-note priority work;
- the effects work on each synth;
- project state and user presets save and load;
- the editor draws all three screens.

`skweepy_bass_check --render score.txt out.wav` plays a score. It uses the same format as Kiwibird's.
