# Bittern

Bittern is Skweepy's **monophonic bass synth**. It is built for drops: one note at a time, with twelve envelopes you draw by hand that
move its pitch, level, tone and three frequency bands in time with the song, and Woodpecker's stutter built in. It plays from a keyboard, a piano roll or a wind controller
(NuRAD, EWI). It comes as a VST3 and a standalone app, for macOS, Windows and Linux.

- [Installing](#installing)
- [The window](#the-window)
- [Envelopes](#envelopes)
- [Modifiers](#modifiers)
- [The Oscillator page](#the-oscillator-page)
- [The Filters page](#the-filters-page)
- [The Stutter page](#the-stutter-page)
- [Advanced: under the hood](#advanced-under-the-hood)
- [Playing it from a wind controller](#playing-it-from-a-wind-controller)
- [Presets](#presets)
- [Dragging a note out](#dragging-a-note-out)
- [Older projects](#older-projects)
- [What it does not do](#what-it-does-not-do)
- [Checks](#checks)

## Installing

Download `Bittern-macOS.zip` (or the Windows or Linux one) from the latest build, and follow `READ-ME-FIRST.txt` inside it. On a Mac:
1. Double-click **Install Bittern.command**.
2. In Ableton Live, turn on *Use VST3 Plug-In System Folders* and click Rescan.

Bittern is under *Plug-Ins > VST3 > Skweepy > Bittern*.

## The window

Bittern has one look, for the night, and it is flat and technical: one matte near-black ground, sections ruled off with neon purple
hairlines, small monospaced capitals, and white controls in a black trim. A dial is a plain white disc with its name above it and its
value in a box below; round it is an arc that lights up as far as its value. Sliders are a hairline with a small upright handle. The window resizes by its corner.

Along the top:
- **Presets:** the arrows step through them, the name opens the list, **SAVE** stores your own.
- **LUFS** and **KICK ROOM:** the loudness controls (see [Loudness](#loudness)) and the room for the kick (see [Kick Room](#kick-room)).
- **bend**, **velocity** and **gain:** the pitch-bend range, how much key velocity changes the level, and the output level.
- Two meters: the output level and the breath.
- **DRAG NOTE** (see [Dragging a note out](#dragging-a-note-out)).

Under that:
- The page buttons: **OSCILLATOR**, **FILTERS** and **STUTTER**. **ADVANCED** opens two more: **WAVETABLE** and **PLAY**.
- The **MODIFIERS** strip.

A keyboard runs along the bottom. Hold the mouse over any control for a line about what it does; a knob shows its value while the
mouse is on it. Bittern remembers the page, the look and whether Advanced is open, in the project too.

## Envelopes

There are twelve envelopes. Every one has the same parts:

- **The display.** Drag the mouse across it to draw the shape. The filled shape is what plays. A white line runs across it while a
  note sounds.
- **The shape library** (the arrows and the name beside them). There are 24 shapes: Full, Decay, Fast Decay, Line Down, Pluck, Swell,
  Line Up, Hump, Dip, Saw x2, Saw x4, Saw x8, Wave x2, Wave x4, Gate x4, Steps Down, Steps Up, Bounce, Zap, Thump, Hold and Fall,
  Random Steps, Triplet Pump and Off. Click the name for the whole list. Once you draw on a shape the name reads **DRAWN**.
- **WARP.** With Warp on, a drag bends the whole shape: the point under the mouse goes where you drag it and the rest stretches with it.
  The two ends stay put.
- **LOOP.** With Loop on, the part between the two markers repeats for as long as the note is held. Drag the markers at the bottom of
  the display.
- **attack** and **release:** how long the envelope takes to come in when a note starts and to let go when it ends.
- **rate** (or **time** on the two pitch envelopes): how fast the shape plays. With **SYNC** on (in the Modifiers strip) the rate is a
  note length, from 8 bars to 1/32 with triplets, at the song's tempo. With it off (the button reads **FREE**) it is in times a second.
  The pitch envelopes are always in milliseconds.
- **drift:** each note plays the envelope a little differently.
- **amount** (or **pitch**): how much the envelope does. At zero the envelope is off and drawn dim.

## Modifiers

Four knobs reshape all twelve envelopes at once. The display shows the result filled in and what you drew as a thin line.

- **depth:** cuts each envelope into pieces and moves them up and down. The further it is turned, the more pieces.
- **offset:** slides that pattern along the envelopes.
- **smooth:** rounds the corners.
- **contrast:** pushes the low parts lower and the high parts higher.

## The Oscillator page

**CORE**
- **The engine.** There are 32: Sub Sine, Round Saw, Square Hollow, Reese, Acid, Growl, Talker, FM Thump, FM Metal, Glass Table, Vowel,
  Fold, Digital Grit, Organ Sub, Pluck, 808, Donk, Wobble Core, Stack, Noise Bass, Pulse Table, Harmonic, Tilt, Choir, Odd Even,
  Phase Grit, Resonant, Stairs, FM Growl, FM Bell, Pulse Wide and Saw Stack. Each one sets up the wavetable synth under the hood
  (its table, position, voices, filter and distortion). The ones named after analog or FM sounds use the nearest wavetables:
  Basic Shapes and Pulse Width for the analog shapes, Digital FM, Glass and Bass Growl for the FM ones.
  If you change something under the hood yourself, the engine reads **Custom**.
- **The seed.** Seed 000 is the engine as it is. Every other number (up to 999) is one fixed variation of it. The die picks one at
  random; a click on the number goes back to 000.
- **width:** spreads the highs to the sides. The lows stay in the middle.
- **The picture** shows the seed. Every seed has its own figure.

**PITCH IMPACT:** the pitch jump at the start of a note. **RELATIVE**: the note starts that many semitones off and lands on its pitch.
**ABSOLUTE**: every note starts from the same pitch, whichever key is played.

**PITCH:** **GATE** lets the two pitch envelopes go when the key does. **HOLD** keeps them for the set time, however short the note.

**PITCH DROP:** the pitch falling away over the note.

**PITCH GLIDE**
- **octave:** jumps the whole sound an octave down or up, over its own **rise** and **fall** times.
- **glide:** off, on every note (*ALWAYS*) or only when notes overlap (*LEGATO*), with one time for going up (**rise**) and one for
  going down (**fall**).
- **mix:** how much of the pitch glides. At 0 the note jumps; at 100 % it slides all the way.

**The four core envelopes**
- **CORE GAIN:** the level of the sound.
- **CORE MUTATE:** moves the seed over the note, so the tone changes smoothly from one variation to the next.
- **COLOUR:** the engine's own tone control (the wavetable position).
- **BOTTOM:** the level of the sub.

## The Filters page

**CROSSOVER** cuts the sound into three bands: lows, the middle and highs.
- **low ratio** and **high ratio:** the two crossover points as multiples of the note being played.
- **low freq** and **high freq:** the same two points as fixed frequencies.
- **ratio / fixed:** which of the two is used. At 0 the bands follow the note; at 100 % they stay at the fixed frequencies.
- **resonance:** the resonance of the band filter.
- **The picture** shows the three bands and where the two crossover points are now. Drag a line to move its fixed frequency.

**IMPACT**
- **colour:** how much the three impact envelopes also brighten the tone at the start of the note.
- **output:** the level of the high and low impact bursts.

**The six band envelopes**

| | Impact (at the start of the note) | Body (over the note) |
|---|---|---|
| **FILTER** | opens the band filter | the band filter over the note |
| **HIGH** | a burst of highs | the level of the highs |
| **LOW** | a thump of lows | the level of the lows |

The band filter is a low-pass on everything above the lows. The lows always pass, so the bottom stays solid however far it closes.

## The Stutter page

![The Stutter page](screens/bittern-stutter.png)

Woodpecker's stutter is built into Bittern, after the synth and before the Kick Room. It grabs a short piece of the bass and
repeats it in time with the song. It starts off, and switched off it does nothing at all to the sound, so older projects and presets
sound as they did. It belongs to the sound: presets set it, and **Init** leaves it off.

**STUTTER**
- **ON** switches it on and off, without a click.
- **FREEZE** stops grabbing: the piece it holds repeats until you let go.
- **follows:** **BEAT** locks the repeats to the song's bars (with no host playing, they run from when the stutter starts).
  **NOTE** starts them again with every note, and only while the note is held.
- **stutter:** how long the repeated piece is, 1/64 up to 1 bar, with triplets and dotted lengths.
- **refresh:** how often a new piece is grabbed, 1/16 up to 4 bars.

With stutter at 1/16 and refresh at 1/2, you hear the first 1/16 of every half bar eight times over. The first pass is the live
bass; the passes after it are the copy.

**PATTERN** shows one refresh, left to right. Each block is one repeat; the first, outlined, is the live sound. Blocks step up or
down with **pitch**, get narrower with **roll**, are cut short by **gate**, carry a backwards mark with **reverse**, and die away
under the **tape stop**. The white line is where it is now. The text at the top says what it is doing: OFF, READY, WAITING FOR A
NOTE, LIVE, REPEAT 3 or FROZEN.

**MOVES** change the repeats over the course of one refresh:
- **roll:** to the right the repeats get faster (each step halves them); to the left, slower.
- **pitch:** the repeats climb or fall, a step at a time, to this many semitones by the end (up to 24 either way).
- **reverse:** the chance that a repeat plays backwards.
- **tape stop:** the last part of each refresh slows to a halt, like a tape machine switched off.

**SOUND**
- **depth:** how much of each repeat is the copy.
- **swing:** makes every second repeat late.
- **gate:** cuts the end off every repeat; further right, shorter and choppier.
- **mix:** the stuttered bass against the plain bass.

The **Stutter** preset group uses it (see [Presets](#presets)). Woodpecker itself, the effect plug-in, has the same repeater with
24 effects on top: see [the Woodpecker guide](WOODPECKER.md).

## Advanced: under the hood

Bittern is a **wavetable** bass synth. **ADVANCED** opens the synth every engine is made of, on the **WAVETABLE** page: Kiwibird's
16 wavetables, up to 4 detuned voices, a position envelope and a sine sub.

The page has three columns:
- **Left:** a picture of one cycle of the wave, the synth's own controls, *Level and Tuning* (with the synth's **ON** switch) and the
  *Amp Envelope*.
- **Middle:** the filter, with its large square editor.
- **Right:** the LFO, the ring modulator, the distortion and the flanger.

The **PLAY** page holds:
- **Dynamics:** what the level follows (*Auto*, *Breath* or *Velocity*), where breath comes from, the breath curve and the velocity
  sensitivity.
- **Pitch:** the octave of the whole instrument, the bend range, the mod-wheel vibrato and the glide.
- **Wobble:** four knobs (rate, filter, morph, grit) that move the synth in time with the song. The engines leave them at
  zero, because the envelopes do the moving; the Classic presets use them.
- **Envelopes and output:** SYNC, the band resonance, the impact colour and output, the width and the gain.

### The filter and its editor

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

### Wave Sweep: the filter envelope sweeps the wave

The **Wave Sweep** knob routes the filter envelope into the wave itself: the wavetable position moves through the frames along
with the filter.

How it behaves:
- Positive values sweep forwards as the envelope rises; negative values sweep backwards.
- The knob appears both on the oscillator panel and under the filter.
- The wave picture shows where it lands at the envelope's peak.
- With a slow attack and the breath on the filter, it becomes a breath-shaped wave morph.

### Effects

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

A soft limiter on the output keeps the synth at full tilt under 0 dBFS.

Projects and presets made when Bittern had three synths (analog, wavetable and FM) still open: their analog or FM settings are
turned into the nearest wavetable sound (the shape becomes a Basic Shapes or Pulse Width position, a second detuned oscillator becomes
detuned voices, an FM depth becomes a position on the Digital FM, Glass or Bass Growl table). They are close, not identical.

## Playing it from a wind controller

No setup is needed. Bittern reads your controller the same way Skweepy Cheep does (see [the NuRAD guide](NURAD.md)):

- **Breath.** Breath is found automatically on CC2, CC11, CC7, aftertouch, and the others in the *breath from* menu (on the PLAY page).
  Then it sets the level and opens each synth's filter. The breath meter at the top moves once it arrives. Pick a source in
  *breath from* only to force one. That setting stays when you change presets.
- **Dynamics** (*follows*, on the PLAY page). *Auto* uses breath when there is breath and key velocity when there isn't, so a keyboard
  plays it too. *Breath* or *Velocity* forces one of them.
- **breath curve** shapes the breath response. Below 1 is easier to open up; above 1 needs more air.
- **Mono, last-note priority.** A new key takes over; releasing it goes back to a key still held.
- A wind controller's glide or portamento controller overrides the glide time.

With an MPE controller such as a LinnStrument, Bittern plays the newest note, with that note's own bend, pressure and slide.

## Presets

Bittern opens on **Low Rider**. There are 312 factory presets in fourteen groups. The name opens the list, and each group is its own
submenu:

| Group | Presets | What they are |
|---|---|---|
| **Bass** | 27 | round, plain basses for most songs: Low Rider, Warm Saw, Velvet Low, Rubber Band, Night Drive |
| **808 + Sub** | 26 | 808s with glide, clean subs, kick-subs and drops: Boom Sub, Trap Glide, Drill Slide, Fat 808, Kick Sub |
| **Reese** | 22 | detuned, slowly tearing basses: Classic Reese, Wide Reese, Torn Reese, Rolling Reese, Reese Pump |
| **Wobble** | 26 | wobbles from 1/2 notes to 1/32 notes, straight, triplet and dotted: Quarter Wob, Triplet Wob, Dotted Wob |
| **Growl** | 30 | chewing and talking growls: Bear Growl, Chain Saw, Iron Jaw, Monster, Howler |
| **Riddim** | 22 | gated, hollow, half-time basses: Riddim One, Hollow Riddim, Triplet Riddim, Dub Riddim |
| **Neuro** | 22 | moving, mutating basses with the modifiers up: Neuro Spine, Synapse, Cortex, Overclock, Neon Grid |
| **Talk** | 20 | vowels and formants: Yoi Yoi, Wah Wah, Ooh Aah, Chatter, Talk Box, Formant Rise |
| **Pluck** | 23 | short notes for basslines: Funk Pluck, Glass Pick, Bell Bass, Thumb Bass, Sync Pick |
| **Stab** | 18 | single hits: Donk Hit, Hoover Stab, Rave Stab, Brass Hit, Choir Stab |
| **Sequence** | 18 | gates, pumps and stutters in time with the song: Trance Gate, Pump Bass, Ratchet, Morse, Sidechain Reese |
| **FX** | 14 | dives, risers and zaps: Laser Drop, Air Raid, Siren, Power Down, Tape Stop Bass |
| **Stutter** | 12 | the built-in stutter: Stutter Sub, Roll Up, Pitch Climb, Tape Brake, Backspin, Note Chop, Ratchet Dive |
| **Classic** | 32 | the presets from before the envelopes (Big Wobble, Moog Low, DX Bass and the rest). Those made on the analog or FM synth now play on the nearest wavetable. |

Each preset is an engine, a set of envelope moves at a rate, a seed and a level. Change the engine and the movement stays; change a
rate and the engine stays. The checks make sure no two presets sound alike.

**Init** is at the top of the list: every envelope off, the synths as they start.

**SAVE** stores your own presets as `.bittern` files, with the drawn shapes in them:
- macOS: `~/Library/Audio/Presets/Skweepy/Bittern`
- Windows: `Documents/VST3 Presets/Skweepy/Bittern`
- Linux: `~/.config/Skweepy/Bittern/Presets`

The preset list loads them and can delete them.

## Dragging a note out

Drag the **DRAG NOTE** tile at the top right into a track or a sampler. It is the last note you played, one bar long at the song's
tempo, as a 48 kHz, 24-bit WAV file.

## Older projects

A project or preset saved before the envelopes existed loads with every envelope off and sounds as it did.

## What it does not do

- It plays one note at a time. There are no chords.
- The filter's key tracking is one knob per synth (on the Advanced pages), not a curve you draw.

## Checks

`skweepy_bass_check` runs with the tests (`ctest`). It checks that:
- every factory preset plays at a sensible level without clipping, and five of the Classic presets are compared sample for sample
  with how they played before;
- each of the twelve envelopes does its job, with attack, release, loop, sync, drift and the modifiers;
- the seed repeats, the 32 engines play at a similar level, and the three bands add back to the whole;
- all 312 presets have their own names and settings, and no two sound alike: each preset's spectrum over time, width and
  movement (wobbles, gates, rolls) is compared with every other preset's;
- breath, legato and last-note priority work;
- project state, drawn shapes and user presets save and load;
- the editor draws every page in the night look, and drawing, warping, the library and the loop markers work.
- the Kick Room's EQ cuts as its curve says, the duck follows a sidechain kick or the beat, it hears where the kick punches,
  a full duck of the lows leaves the top alone, and its settings stay put across presets and save with the project.
- the stutter: off, it changes not one sample; on, a piece is grabbed and repeats, a new one is grabbed at the next refresh, the
  repeats lock to the host's bars or start with each note, roll, tape stop and gate each change them, switching it off mid-note does
  not click, it saves with the project, and a project saved before it existed opens with it off.

`skweepy_bass_check --render score.txt out.wav` plays a score. It uses the same format as Kiwibird's.

## Loudness

The LUFS pill in the top bar opens the loudness meter, AUTO LEVEL, output trim and true-peak limiter. They are the same in every Skweepy plug-in and stay put when you change presets: see [the loudness guide](LOUDNESS.md).

## Kick Room

![The Kick Room panel](screens/bittern-kick-room.png)

An 808 and a kick fight between about 40 and 120 Hz. The **KICK ROOM** pill in the top bar opens a panel that makes the 808 step
aside, as the usual 808-vs-kick EQ cheat sheet says: the 808 keeps its sub (40 to 60 Hz), the kick gets its punch (60 to 120 Hz),
and neither one keeps the mud (200 to 500 Hz).

- **ON** turns it on. It starts off, so older projects and presets sound as they did.
- **PUNCH** is where the kick punches (50 to 130 Hz). With **FOLLOW** on and a kick on the sidechain, Bittern listens to the kick
  and moves the dip there itself; the white dot on the curve is where it heard it.
- **PUNCH DIP** cuts the 808 at the punch (5 dB is the cheat sheet's amount). **MUD CUT** cuts it at 300 Hz.
- **DUCK ON** chooses what pulls the 808 down: **Sidechain kick** (the kick on Bittern's "Kick" sidechain input), **Every beat**
  (the host's tempo, or 120 BPM with no host), or **Off**. The slider is how far down (100 % is silence) and **RELEASE** how fast it comes back.
- **LOWS ONLY** ducks only what is under 150 Hz, so the 808's growl and top keep going through the kick.

The curve is drawn over the cheat sheet's zones (808, kick punch, the clash and the mud), and the bar under it shows the duck as it
happens. Like the loudness settings, the Kick Room belongs to the track, so changing presets leaves it alone.

To feed it a kick: in Ableton Live, choose Bittern's track in the kick track's "Audio To", or open Bittern's sidechain and pick the
kick track; in Logic, choose the kick in the plug-in's Side Chain menu; in other hosts, route the kick to Bittern's sidechain input.

