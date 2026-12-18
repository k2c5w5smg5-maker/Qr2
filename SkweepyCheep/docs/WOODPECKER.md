# Woodpecker, the stutter effect

Woodpecker is an effect: put it after a synth, a drum bus or a whole mix. It grabs a short piece of whatever is playing and repeats
it in time with the song. It is built along the lines of a beat repeater with two large knobs and a rack of small effects.
The same repeater is built into Bittern, on its STUTTER page (see [the Bittern guide](BITTERN.md#the-stutter-page)).

![The Woodpecker window](screens/woodpecker.png)

## How it works

Two lengths decide everything:

- **STUTTER** is how long the repeated piece is: 1/64 up to 1 bar, with triplets and dotted lengths (13 in all).
- **REFRESH** is how often a new piece is grabbed: 1/16 up to 4 bars.

With STUTTER at 1/16 and REFRESH at 1/2, you hear the first 1/16 of every half bar eight times over. The first pass is the live
sound; the passes after it are the copy. Every join is crossfaded, so there are no clicks.

Each knob has a **SYNC** button. With SYNC on, the length is a note length at the song's tempo and the repeats lock to the bar. With
SYNC off, it is a time in milliseconds (5 ms to 2 s for STUTTER, 20 ms to 8 s for REFRESH).

## The main controls

| Control | What it does |
|---|---|
| **ON** | Switches the repeats on and off, without a click. The 24 effects keep working. |
| **FREEZE** | Stops grabbing: the piece it holds repeats until you let go. |
| **depth** | How much of each repeat is the copy. At zero only the effects are heard. |
| **swing** | Makes every second repeat late. |
| **mix** | Processed sound against the untouched sound. |
| **volume** | Output level. |

## The moves

A move changes the repeats over the course of one refresh.

| Move | What it does |
|---|---|
| **roll** | To the right the repeats get faster (each step halves the length); to the left they get slower. |
| **pitch** | The repeats climb or fall, a step at a time, to this many semitones by the end (up to 24 either way). |
| **reverse** | The chance that a repeat plays backwards. At 100 % they all do. |
| **tape stop** | The last part of each refresh slows to a halt like a tape machine being switched off. |

## The picture

The screen at the top left shows one refresh, left to right. Each block is one pass, drawn as grains: the taller the cloud of grains,
the louder the sound there. Blocks step up or down when **pitch** is set, get narrower when **roll** is set, and fade out under the
wedge of the **tape stop**. The red line is where it is now. The text at the top says what it is doing: LISTENING, REPEAT 3, FROZEN,
WAITING FOR A KEY, EFFECTS ONLY or OFF.

## The 24 effects

Eight rows of three. Each has a switch, an **amount** knob, one more knob and an **ADVANCED** button (see below).

| | | |
|---|---|---|
| **Gate** (shape) | **Sidechain** (rate) | **Fade** (in/out) |
| **Lo pass** (res) | **Hi pass** (res) | **Phone** (tune) |
| **Saturate** (bias) | **Distort** (fold) | **Excite** (tune) |
| **Bitcrush** (smooth) | **Lo-fi** (smooth) | **Vinyl** (dust) |
| **Vibrato** (rate) | **Tremolo** (rate) | **Tape** (wow) |
| **Chorus** (rate) | **Flanger** (feed) | **Phaser** (rate) |
| **De-ess** (tune) | **Delay** (time) | **Reverb** (size) |
| **Spread** (mono) | **Comp** (rel) | **Limiter** (rel) |

Gate, Sidechain, Fade and Tremolo follow the stutter length, so they stay in time with the repeats. The limiter never lets the output
past just under full scale.

### Each effect's Advanced tab

Every effect tile has an **ADVANCED** button. It opens that effect's pop-up, which has two tabs:
- **MAIN**: the tile's switch and two knobs, larger, with what they do.
- **ADVANCED**: six more controls. The ADVANCED button on the tile lights up when any of them has been moved.

| Control | What it does |
|---|---|
| *its own control* | One more control that only this effect has (see the table below). |
| **mix** | How much of this effect is heard against the sound going into it. |
| **trim** | This effect's own output level, -12 to +12 dB. |
| **motion** | The amount swings up and down with an LFO in time with the song. |
| **motion rate** | How long one swing takes: 4 bars down to 1/16. |
| **build** | The amount climbs (right) or falls (left) across each refresh, then starts again. |

Each effect's own control:

| Effect | Control | What it does |
|---|---|---|
| **Gate** | smooth | How softly the gate opens and closes: left snaps, right glides. |
| **Sidechain** | curve | The pump's shape: left comes back slowly, right snaps back. |
| **Fade** | curve | The fade's shape: left is quick at first, right is slow at first. |
| **Lo pass** | drive | Pushes the sound into the filter, for a growl at the peak. |
| **Hi pass** | drive | Pushes the sound into the filter, for a growl at the peak. |
| **Phone** | width | How wide the band is: left a tin can, right a radio. |
| **Saturate** | tone | Takes the fizz off the top: left darker. |
| **Distort** | tone | Takes the fizz off the top: left darker. |
| **Excite** | drive | How hard the new harmonics are driven. |
| **Bitcrush** | dither | A little noise before the bits are cut: smoother, hissier. |
| **Lo-fi** | jitter | The sample clock wavers, like a worn-out sampler. |
| **Vinyl** | rumble | The low rumble of the turntable's motor. |
| **Vibrato** | shape | Sine (left) to triangle (right). |
| **Tremolo** | shape | Smooth (left) to a hard on-off chop (right). |
| **Tape** | hiss | How much tape hiss. |
| **Chorus** | depth | How far the copies drift. |
| **Flanger** | rate | How often it sweeps: 4 bars, 2 bars, 1 bar, 1/2 or 1/4. |
| **Phaser** | feed | Feedback: how sharp the notches are. |
| **De-ess** | speed | How quickly it lets go after a harsh sound. |
| **Delay** | feed | How long the echoes last. |
| **Reverb** | damp | How dark the room is: left bright tiles, right heavy curtains. |
| **Spread** | delay | The delay that makes the width: short is tight, long is wide. |
| **Comp** | ratio | How hard it holds the level down: 2:1 (left) up to a brick wall (right). |
| **Limiter** | ceiling | How high the ceiling is: from -12 dB (left) up to just under full scale (right). |

Every Advanced control starts where it leaves the effect sounding as it did before the tab existed, so older sessions and presets
sound the same. Close the pop-up with the **x**, **Esc** or a click outside it.

![An effect's Advanced tab](screens/woodpecker-advanced.png)

## How it is triggered

Three buttons at the bottom left:

- **ALWAYS:** it repeats all the time, locked to the song.
- **HOLD A KEY:** it repeats only while a key is held, starting the moment the key goes down.
- **KEYS:** each key is a stutter length, so you can play the stutters like an instrument:

| Key | Length | Key | Length |
|---|---|---|---|
| C | 1 bar | F# | 1/16 dotted |
| C# | 1/2 | G | 1/8 triplet |
| D | 1/4 | G# | 1/16 |
| D# | 1/8 dotted | A | 1/16 triplet |
| E | 1/4 triplet | A# | 1/32 |
| F | 1/8 | B | 1/32 triplet |

For the two key modes, send MIDI to the effect. In Ableton Live: make a MIDI track, set its **MIDI To** to the track Woodpecker is
on, and choose Woodpecker in the box under it. The small keyboard in the window does the same with the mouse.

## Wind controllers (NuRAD, EWI)

Woodpecker is an effect, so a wind controller does not play it. What it does is read the player's gestures, with nothing to set up, and
offer them in **MAP** as four modulators beside Input Level:

| Modulator | What it follows | Range |
|---|---|---|
| **Breath** | The breath, on whichever controller the instrument sends it: CC 2 at once; CC 11, CC 7, CC 20 or aftertouch after two tongued notes. Smoothed, so the steps are not heard. | 0 to 1 |
| **Lip** | The lip sensor (CC 1, or CC 4 on older firmware). | 0 to 1 |
| **Bite** | How hard the mouthpiece is bitten (CC 65 on + CC 5). 0 when it is let go. | 0 to 1 |
| **Bend** | The pitch wheel: on a NuRAD the thumb pads and the vibrato lever. | -1 to +1 |

Open MAP, drag one onto any control, and set how far it moves it. Breath onto **Mix** makes the stutter come in as you blow harder; Bite onto **Depth** digs it in when you bite. Nothing moves until you route something: wind data
with no route leaves the sound the same, sample for sample. The routes are saved with the project.

The instrument's MIDI has to reach the effect. Put Woodpecker on the synth's own track where the host passes MIDI on to effects, or send
the wind controller's MIDI track to it (in Ableton Live: **MIDI To**, as above). The notes still trigger the stutter in the two key modes.

## The words box

Type what you want and press **GO** (or Return): for example `fast dark roll with tape stop and echo`. Woodpecker looks each word up
in a list of about a hundred it knows (speeds, moves and effects) and sets the controls to match, starting from a clean setting. It
tells you which words it understood. This is a plain word list, not artificial intelligence: words it does not know are ignored.

## Presets, the die and MIDI learn

- **54 factory presets** in nine groups: Rolls, Glitch, Stops, Gates, Lo-fi, Space, Wide, Loud and Keys. The arrows step through
  them; a click on the name opens the list. **SAVE** keeps your own.
- **The die** makes a random setting that always repeats (the stutter is shorter than the refresh) with one to four effects on.
- **LEARN:** press it, move a control on the screen, then move a knob on your MIDI controller. That knob now moves that control. The
  links are kept with the project and stay when you change preset. Once something is learned, LEARN opens a short menu: learn
  another, or forget them all.

## The look

Black glass with forest green light and cream controls, for the night. The theme is grains: the window has a fine grain, the arc
round every dial is a ring of grains that light up, and the picture draws the sound as grains.

## Installing

Woodpecker is a VST3 (and an Audio Unit on a Mac). It has no standalone app, because an effect needs a sound going in.

- **Mac:** unzip `Woodpecker-macOS.zip` and double-click **Install Woodpecker.command**.
- **Windows:** unzip `Woodpecker-Windows.zip` and copy `Woodpecker.vst3` into `C:\Program Files\Common Files\VST3`.
- **Linux:** unpack `Woodpecker-Linux.tar.gz` and copy `Woodpecker.vst3` into `~/.vst3`.

Then rescan plug-ins in your host. In Ableton Live it appears under Plug-Ins > VST3 > Skweepy > Woodpecker, as an audio effect.

## Under the hood

- Two capture buffers of 6.5 seconds each, used in turn, so a new piece can be grabbed while the old one is still fading out.
- Two read heads with a raised-cosine crossfade of at most 2 ms at every join.
- Pitch is read with four-point interpolation. The saturator and the distortion are anti-aliased.
- The tape stop is its own stage after the repeats: a delay line whose speed runs down to zero.
- 89 parameters, all automatable. It adds no latency.

## Loudness

The LUFS pill in the top bar opens the loudness meter, AUTO LEVEL, output trim and true-peak limiter. They are the same in every Skweepy plug-in and stay put when you change presets: see [the loudness guide](LOUDNESS.md).
