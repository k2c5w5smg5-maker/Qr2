# Lyrebird, the effect rack

Lyrebird is an effect: put it after a synth, on a drum bus, a vocal or a whole mix. It is a rack of **eight slots in a chain**. Any
slot can hold any of **62 effects** (the usual studio set and more) or **31 defects**: the sounds of broken gear, made into effects you
can play with. The lyrebird copies every sound it hears, camera shutters and chainsaws included; this one copies broken things too.

![The Lyrebird window](screens/lyrebird.png)

## The rack

The sound goes in at slot 1, down through the slots and out after slot 8. On the left, each slot shows:

| Part | What it does |
|---|---|
| **grip** (the dots and the number) | Drag it up or down to move the slot. The slots in between close up. |
| **the name button** | What the slot holds. Click it for the menu: Empty, then every effect and every defect, by group. |
| **ON** | Switches that slot on and off, without a click. Off, the sound passes it untouched. |
| **mix** | That slot's effect against the sound coming into it. |
| the meter | How hard the slot is working right now. |

Click a slot to open it on the right: its name, what it does and its six knobs. The knobs change their names and units with what the
slot holds (Hz, ms, dB, semitones, note lengths). Under them:

- **CHANGE** puts another effect or defect in the slot; **CLEAR** empties it; **COPY TO...** copies the slot, settings and all, into
  another slot.
- **slot mix** and **ON** are the same as on the slot's row.
- **The whole rack**: **ON** (bypass), **input** (more drives the drive effects and the defects harder), **mix** (the whole rack against
  the untouched sound) and **output**.

Along the top: the presets (arrows, or click the name for the menu by group), **SAVE**, the **die** (a new rack of effects, by chance),
**WRECK** (a new rack of defects, by chance), the **LUFS** button (see [Loudness](LOUDNESS.md)), the tempo it is following, **LEARN**
(MIDI learn: press it, move a control, then move a knob on your controller) and the level meters in and out.

A few things are done for you:

- Changing what a slot holds fades the old one out and the new one in, so you can change slots while the song plays.
- Delays, reverbs, choruses and the like keep the dry sound inside, so their mix can stay at 100 %; lower it for less.
- The timed effects (delays, tremolo, wah, auto-pan and others) have a **Sync** knob: Free, or a note length at the song's tempo.
- Nothing runs away: every feedback path has a ceiling, and a slot that ever went wrong would reset itself rather than make a noise.

## Wind controllers (NuRAD, EWI)

Lyrebird is an effect, so a wind controller does not play it. What it does is read the player's gestures, with nothing to set up, and
offer them in **MAP** as four modulators beside Input Level:

| Modulator | What it follows | Range |
|---|---|---|
| **Breath** | The breath, on whichever controller the instrument sends it: CC 2 at once; CC 11, CC 7, CC 20 or aftertouch after two tongued notes. Smoothed, so the steps are not heard. | 0 to 1 |
| **Lip** | The lip sensor (CC 1, or CC 4 on older firmware). | 0 to 1 |
| **Bite** | How hard the mouthpiece is bitten (CC 65 on + CC 5). 0 when it is let go. | 0 to 1 |
| **Bend** | The pitch wheel: on a NuRAD the thumb pads and the vibrato lever. | -1 to +1 |

Open MAP, drag one onto any control, and set how far it moves it. Breath onto a filter's cutoff opens it as you blow harder; Lip onto a chorus's depth makes it swim with the lip. Nothing moves until you route something: wind data
with no route leaves the sound the same, sample for sample. The routes are saved with the project.

The instrument's MIDI has to reach the effect. Put Lyrebird on the synth's own track where the host passes MIDI on to effects, or send
the wind controller's MIDI track to it (in Ableton Live: make a MIDI track, set its **MIDI To** to the track Lyrebird is on, and choose Lyrebird in the box under it).

## Presets

83 factory presets in eight groups: **Mix Tools** (Vocal Chain, Drum Bus Glue, Master Polish, Kick Pump 1/4...), **Space** (rooms,
halls, plates, Angel Shimmer, 80s Gated Snare, dub and tape echoes...), **Movement** (chorus, flanger, phaser, rotary, wah, talking
vowels...), **Drive**, **Pitch** (octaves, harmonies, Chipmunk, Monster Voice, Frozen Pad...), **Lo-Fi** (Dusty Record, Old Cassette,
VHS Memories, Lo-Fi Hip Hop...), **Broken** (one defect each: Skipping CD, Laptop Can't Keep Up, Bluetooth Out Of Range, Flat Battery,
Mic Feedback...) and **Destroyed** (several defects stacked: Found In A Skip, Last Voicemail, Dead Walkman, Haunted Radio, Glitch
Machine...). Your own presets are saved as `.lyrebird` files in your Skweepy/Lyrebird folder.

## The effects (62)

### Filter & EQ

| Effect | What it does | Knobs |
|---|---|---|
| **EQ** | A low shelf, a sweepable middle band and a high shelf. | Low, Low Freq, Mid, Mid Freq, Mid Q, High |
| **Low Pass** | Takes the top off. Resonance adds a peak at the corner; the LFO sweeps it. | Cutoff, Resonance, Slope, Drive, LFO Rate, LFO Depth |
| **High Pass** | Takes the bottom off. Resonance adds a peak at the corner; the LFO sweeps it. | Cutoff, Resonance, Slope, Drive, LFO Rate, LFO Depth |
| **Band Pass** | Keeps one band and takes away everything above and below it. | Cutoff, Resonance, Slope, Drive, LFO Rate, LFO Depth |
| **Notch** | Cuts a narrow hole in the sound. Sweep it with the LFO for a phaser-like move. | Cutoff, Resonance, Slope, Drive, LFO Rate, LFO Depth |
| **Comb Filter** | A very short echo tuned to a note: metallic, hollow, ringing. | Freq, Feedback, Damp, Type, LFO Rate, LFO Depth |
| **Formant** | Makes the sound speak vowels. VOWEL goes A, E, I, O, U from left to right. | Vowel, Shift, Resonance, LFO Rate, LFO Depth, Drive |
| **Auto-Wah** | A filter that opens the harder you play. | Sensitivity, Low, High, Resonance, Attack, Release |
| **Wah** | A wah pedal rocked by an LFO. | Rate, Sync, Low, High, Resonance, Shape |
| **Tilt EQ** | One knob from dark to bright, turning about the centre; plus air and bass. | Tilt, Center, Air, Bass |
| **Exciter** | Makes new harmonics above a frequency: brighter without just turning the treble up. | Amount, Freq, Drive, Mode |
| **Bass Enhancer** | Fatter bass: harmonics you hear on small speakers and a sub an octave down. | Amount, Freq, Harmonics, Sub |

### Dynamics

| Effect | What it does | Knobs |
|---|---|---|
| **Compressor** | Evens the level out: turns down what goes over the threshold. | Threshold, Ratio, Attack, Release, Knee, Makeup |
| **Limiter** | Nothing gets past the ceiling. DRIVE pushes the sound into it. | Ceiling, Release, Drive |
| **Gate** | Closes when the sound falls below the threshold. | Threshold, Attack, Hold, Release, Range |
| **Expander** | A gentle gate: below the threshold the quiet parts get quieter. | Threshold, Ratio, Attack, Release |
| **Transient Shaper** | More or less punch at the start of each hit, more or less ring after it. | Attack, Sustain, Speed, Output |
| **De-Esser** | Holds harsh S sounds down when they jump out. LISTEN plays only what it takes away. | Freq, Threshold, Range, Listen |
| **Multiband** | Three bands, each squashed from above and lifted from below: dense and loud. | Depth, Low, Mid, High, Low X, High X |
| **Pump** | Ducks the level on the beat, as if a kick were pushing it down. | Rate, Depth, Curve, Release, Offset |

### Drive

| Effect | What it does | Knobs |
|---|---|---|
| **Saturation** | Warm, round overdrive. BIAS makes it lopsided for even, tube-like harmonics. | Drive, Bias, Tone, Character, Output |
| **Overdrive** | A pedal overdrive: a push in the middle, then soft clipping. | Drive, Tone, Level, Mid Push |
| **Distortion** | Hard distortion, four ways of clipping. | Drive, Tone, Level, Clip, Low Cut |
| **Fuzz** | A fuzz box: square and spitting, with a gate and an octave-up mode. | Fuzz, Gate, Tone, Octave, Level |
| **Wavefolder** | Folds the wave back on itself: bright, metallic, synth-like. | Fold, Bias, Shape, Level |
| **Bitcrusher** | Fewer bits: 16 down to 1. | Bits, Dither, Input, Smooth |
| **Downsampler** | A lower sample rate: aliasing, old samplers, video games. | Rate, Smooth, Jitter, Filter |
| **Ring Mod** | Multiplies the sound by a tone: bells, robots, clangs. | Freq, Shape, LFO Rate, LFO Depth, Stereo |
| **Rectifier** | Flips the bottom half of the wave up: an octave up, buzzy and hollow. | Amount, Mode, Tone, Level |
| **Tape** | A tape machine: soft saturation, a head bump, a rolled-off top, wow, flutter and hiss. | Drive, Wow, Flutter, Hiss, Top, Head Bump |

### Modulation

| Effect | What it does | Knobs |
|---|---|---|
| **Chorus** | Doubles the sound with slowly moving copies. | Rate, Depth, Voices, Delay, Feedback, Width |
| **Ensemble** | Three choruses at once, like an old string machine. | Rate, Depth, Shimmer, Width |
| **Flanger** | A jet sweep. FEEDBACK makes it sharper. | Rate, Sync, Depth, Feedback, Delay, Stereo |
| **Phaser** | Moving notches. More stages, more notches. | Rate, Sync, Depth, Stages, Feedback, Center |
| **Tremolo** | Wobbles the level. | Rate, Sync, Depth, Shape, Stereo |
| **Vibrato** | Wobbles the pitch. | Rate, Sync, Depth, Shape, Stereo |
| **Auto-Pan** | Moves the sound from side to side. | Rate, Sync, Depth, Shape |
| **Rotary** | A spinning-horn organ speaker: slow, fast, and the speed-up between. | Speed, Accel, Horn/Drum, Drive, Spread, Mic Distance |
| **Frequency Shifter** | Moves every frequency up or down by the same number of hertz: inharmonic, barber-pole. | Shift, Fine, Feedback, Stereo, LFO Rate, LFO Depth |

### Delay

| Effect | What it does | Knobs |
|---|---|---|
| **Stereo Delay** | Two echoes, one per side, each with its own time. | Time L, Sync L, Time R, Sync R, Feedback, Tone |
| **Ping-Pong** | Echoes that bounce from left to right. | Time, Sync, Feedback, Tone, Width, Low Cut |
| **Tape Delay** | An echo machine: each repeat darker, dirtier and a little wobbly. | Time, Sync, Feedback, Wow, Saturation, Age |
| **Multi-Tap** | Several echoes at once in a rhythm, spread across the stereo field. | Time, Sync, Taps, Pattern, Feedback, Spread |
| **Reverse Delay** | Echoes that play backwards. | Time, Sync, Feedback, Tone, Width |
| **Slapback** | One short, quick echo: rockabilly vocals, old records. | Time, Feedback, Tone, Width, Drive |
| **Dub Delay** | A dub echo: a band-pass filter in the loop that moves, and grit that builds. | Time, Sync, Feedback, Filter, Sweep, Drive |

### Reverb

| Effect | What it does | Knobs |
|---|---|---|
| **Room** | A small to medium room. | Size, Decay, Damp, Pre-delay, Width, Mod |
| **Hall** | A concert hall: big, smooth and long. | Size, Decay, Damp, Pre-delay, Width, Mod |
| **Plate** | A metal plate: bright, dense, at once, the classic vocal and snare sound. | Size, Decay, Damp, Pre-delay, Width, Mod |
| **Spring** | A guitar-amp spring tank: a boing on every hit, and a dripping tail. | Decay, Tension, Boing, Tone, Springs, Drip |
| **Shimmer** | A huge reverb whose tail keeps rising an octave: angelic. | Size, Decay, Shimmer, Pitch, Damp, Mod |
| **Gated Reverb** | A big reverb cut off short: the 80s drum sound. | Size, Gate, Threshold, Damp, Pre-delay, Width |
| **Reverse Reverb** | A reverb tail played backwards: it swells up into each sound. | Length, Size, Decay, Damp, Width |

### Pitch

| Effect | What it does | Knobs |
|---|---|---|
| **Pitch Shift** | Moves the pitch up or down without changing the speed. | Semitones, Fine, Window, Feedback, Delay, Stereo |
| **Octaver** | Adds one and two octaves below, and one above, the way an analog octave pedal does. | Sub 1, Sub 2, Up, Tracking, Tone |
| **Harmonizer** | Two more voices at set intervals: instant harmony. | Voice 1, Voice 2, Level 1, Level 2, Spread, Delay |
| **Doubler** | A second take, slightly out of tune and late, one either side. | Detune, Delay, Width, Voices |

### Stereo & Utility

| Effect | What it does | Knobs |
|---|---|---|
| **Widener** | Wider (or narrower) stereo, with the bass kept in the middle. | Width, Bass Mono, Haas, Side Air |
| **Mid/Side** | The middle and the sides, each turned up or down and shaped on its own. | Mid, Side, Side Low Cut, Side High, Mid Low |
| **Haas** | Delays one side a few milliseconds: a mono sound becomes wide. | Delay, Side, Low Cut |
| **Utility** | Gain, pan, width, phase flip, mono, swap and a DC cut. | Gain, Pan, Width, Phase, Channels, DC Cut |

### Texture

| Effect | What it does | Knobs |
|---|---|---|
| **Granular** | Cuts the sound into tiny grains and scatters them: clouds, freezes, shimmering pads. | Grain, Density, Pitch, Spray, Freeze, Reverse |

## The defects (31)

### Tape & Vinyl

| Defect | What it does | Knobs |
|---|---|---|
| **Chewed Tape** | A cassette the player tried to eat: stretched, crinkled, wobbling and dropping out. | Chew, Wow, Flutter, Dropouts, Crinkle, Top |
| **Warped Vinyl** | A record left in the sun: the pitch rolls once a turn, with dust, crackle and rumble. | Warp, Speed, Dust, Crackle, Rumble, Wear |
| **Scratched Record** | A scratch across the grooves: a click every turn, and with STUCK, a locked groove. | Scratch, Speed, Stuck, Noise, Tone, Wear |
| **Worn VHS** | A tape rented a hundred times: dull, squashed, hissing, losing tracking. | Wear, Tracking, Hiss, Head Buzz, Wow, Squash |
| **Answering Machine** | A message on a micro-cassette: narrow, squashed, a little fast or slow. | Wear, Speed, Hiss, Squash, Wow, Band |
| **Brownout** | The power sags: the motor slows the sound down, then it spins back up. | Brownouts, Depth, Fall, Recovery, Hum, Dim |

### Digital

| Defect | What it does | Knobs |
|---|---|---|
| **Skipping CD** | A scratched CD: it sticks, repeats a little piece, jumps on. | Skips, Length, Stick, Errors, Jumps, Digital |
| **Data Corruption** | A damaged file: flipped bits, blocks swapped, reversed, zeroed or turned to noise. | Corruption, Bit Flips, Block, Repeats, Noise, Reverse |
| **Buffer Underrun** | A computer that cannot keep up: the last buffer buzzes round, clicks, crackles. | Underruns, Buffer, Repeat, Clicks, Spikes |
| **Low Bitrate** | An MP3 squeezed too hard: no top, swirling holes in the sound, a smeared stereo. | Bitrate, Swirl, Stereo, Warble |
| **Bad Stream** | Streaming on bad Wi-Fi: it stalls to buffer, drops in quality, chirps back in. | Buffering, Stall, Quality Drops, Chirps |
| **Glitchy Bluetooth** | Headphones too far from the phone: packets lost, metallic patches, a GSM buzz. | Distance, Interference, Buzz, Codec, Chirps |
| **Clock Jitter** | Two machines that disagree on the time: a smeared, gritty sound that slips now and then. | Jitter, Slips, Drift, Speed |
| **Circuit Bent** | A toy with its wires crossed: the pitch and the sample rate jump, bits go missing. | Bend, Chaos, Rate, Alias, Octaves, Bits |

### Electrical

| Defect | What it does | Knobs |
|---|---|---|
| **Dying Battery** | A pedal on a flat battery: starved, sagging, sputtering out between notes. | Charge, Sag, Sputter, Tone, Level |
| **Bad Cable** | A loose jack: crackles, cut-outs, hum, and now and then one side gone. | Looseness, Crackle, Cut-outs, Hum, One Side |
| **Ground Loop** | Mains hum and buzz leaking in. | Hum, Mains, Buzz, Harmonics, Follow, Wobble |
| **Fried Capacitor** | A failing power supply: a high whine, motorboating, crackle, the bass leaking away. | Whine, Motorboat, Boat Rate, Crackle, Leak |
| **Failing Tube** | A valve on its way out: it rings when knocked, crackles, fades and fuzzes. | Fail, Ring, Ring Tone, Crackle, Fade, Drive |
| **Overheated Amp** | An amp that runs too hot: it sags, squashes, distorts more and more, then cuts out to cool. | Heat, Sag, Protection, Drive |
| **Scratchy Pot** | A dirty knob: crackles and jumps as it turns by itself. | Scratch, Wander, Rate, Pot |
| **Crosstalk** | Signals bleeding between wires, and a faint far-off radio voice. | Bleed, Delay, Ghost Radio, Ghost Tone, Hum |

### Speakers & Mics

| Defect | What it does | Knobs |
|---|---|---|
| **Blown Speaker** | A torn cone: farting, rattling bass and holes in the middle. | Damage, Rattle, Size, Tone, Holes |
| **Busted Mic** | A dropped microphone: boomy up close, handling thumps, popping, cutting out. | Damage, Handling, Pops, Proximity, Cut-outs |
| **Tiny Speaker** | A phone or laptop speaker: no bass, a honky peak, rattle when it is loud. | Size, Rattle, Volume, Resonance |
| **Feedback Howl** | A microphone too near its speaker: a howl that builds and rings. | Gain, Freq, Ring, Room, Wander |
| **Crashing Spring** | A kicked spring-reverb amp: loud hits set off a crashing boing. | Kick, Threshold, Decay, Tone |
| **Water Damage** | A speaker full of water: muffled, gurgling, bubbling. | Depth, Bubbles, Gurgle, Murk |

### Radio & Phone

| Defect | What it does | Knobs |
|---|---|---|
| **Dropped Call** | A bad phone line: narrow, crunchy, robotic, words lost to packet loss. | Signal, Packet Loss, Robot, Line, Noise, Squash |
| **Broken Radio** | A radio off its station: static, whistles, fading, the voice shifted and smeared. | Tuning, Static, Whistle, Fading, Band, Drift |
| **Walkie-Talkie** | A two-way radio: narrow and clipped, with a burst of squelch after every phrase. | Squelch, Static, Clip, Band, Beep |

## Checks

`skweepy_LyreTest` checks the engine by numbers: every effect and defect, as it comes, pushed both ways and at random settings,
stays finite and in bounds; each one is heard; the filters, EQ, limiter, gate, delay, reverb, pitch shift, drive and tremolo do what
they say; empty, switched-off and 0 % mix slots leave the sound exactly as it was; changing a slot's type makes no click; and 40 racks
of eight random slots all play. `skweepy_lyre_check` runs the real plug-in: every preset, moving, copying and clearing slots, the
order of the slots being heard, random racks, MIDI learn, saved projects (which sound the same, sample for sample), user presets, the
editor and the loudness controls.
