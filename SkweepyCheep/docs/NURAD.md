# Skweepy Cheep and the NuRAD

Skweepy Cheep is set up so that a factory-default Berglund NuRAD plays it expressively with
nothing to configure on either side. This page explains what the NuRAD sends and what the
synth does with it.

Everything in the "what the NuRAD sends" column was read from Berglund's official firmware
source (`github.com/berglundinst/NuEVI`, firmware 1.6.8, shared by NuEVI and NuRAD) and the
NuEVI/NuRAD user guide v1.6.1. File and setting names are given so they can be checked.

## Plug in and play

| On the NuRAD | What it sends (factory settings) | What Skweepy Cheep does |
|---|---|---|
| Blowing | Breath as **CC 2**, 0-127, sent on change at most every 6 ms (`BRTH CC A = BR`, `BR INTERV = 6`). It starts rising about 20 ms *before* the note-on. | Loudness, and brightness when the filter is on. Smoothed (Breath > Smooth, 8 ms) so the 127 steps are not heard. No breath = silence. |
| Starting a note | Note-on on MIDI channel 1 after the breath threshold is crossed; velocity is taken from the breath (`VELOCITY = DYN`). | Starts the note and the two envelopes. The synth listens on every channel, so changing `MIDI CH` on the NuRAD needs no change here. |
| Slurring to another fingering | The **new note-on first, then the old note-off 2 ms later**. Note-off is always sent as note-on with velocity 0. | Treated as a slur: the pitch changes, the envelopes are not retriggered. This is also the moment glide happens. |
| Stopping the breath | Note-off; CC 2 falls to 0. | Note ends. |
| Thumb pitch-bend pads | 14-bit pitch bend, full range (`PITCHBEND = 1/1`). | **Bend Range** defaults to +/-2 semitones, the range the firmware itself assumes. |
| Thumb lever | Vibrato, mixed into the pitch-bend stream (`LEVER CTL = VIB`, depth 4 = 20 % of the bend range). | Arrives as pitch bend: about +/-40 cents at the default bend range. If you raise Bend Range the lever vibrato gets wider too; use the NuRAD's `PITCHBEND` divider to compensate. |
| Biting the mouthpiece | Glide: CC 65 = 127 then CC 5 = bite pressure; on release CC 5 = 0 then CC 65 = 0 (`BITE CTL = GLD`, `GLIDE MOD = SW`). | With **Glide Mode = Controller** (the default) slurs glide while you bite. Harder bite = longer glide, up to the **Glide** knob's time. No bite = no glide. Glide modes that send only CC 5 or only CC 65 work too. |
| Lip sensor | CC 1, values 1-127 while touched, 0 when released (`EXCT CC A = MW`). Older firmware and the printed guide use CC 4. | Vibrato depth (rate and maximum depth are in the Pitch section). Both CC 1 and CC 4 are accepted. |
| Mod key (factory: `PBD`) | Nothing: it halves the bend and vibrato depth inside the NuRAD. | Nothing to do. |
| Patch buttons | Program change. | Ignored. |
| Menu changes, panic | CC 7 = 100 and CC 11 = 127 after some menu actions; CC 123 plus note-offs for all 128 notes on panic. | CC 7 / CC 11 are ignored unless you made one of them the breath source. CC 123 stops the note. |

### Where the notes land

With factory `TRANSPOSE` and `OCTAVE`, the middle octave-roller position plays MIDI notes 58-74
(low C, with all six fingers down plus the right-hand pinky low-C key, is note 60; the "C" with
only the left-hand middle finger is note 72). The Init sound and most presets play at that pitch. The bass presets (**Bassist**,
**Bassist Pluck**, **Deep Sub**) set the **Octave** knob to -2, so the same fingerings sound two
octaves lower without touching the rollers.

## If your NuRAD is not at factory settings

**Breath Source = Auto** (the default) finds the breath data by itself:

- CC 2 is used the moment it is seen.
- If you have set the NuRAD to send breath as CC 11, CC 7, CC 20 or channel aftertouch instead, the
  synth recognises it after two tongued notes in a row. It looks for data that is moving and above
  zero right around each new note (just before it, or just after it when the NuRAD's velocity is
  fixed), which is what a breath sensor does and what a pedal, wheel or keyboard aftertouch does
  not. If three notes in a row then come with no such data, it stops treating that controller as
  breath. Choosing **Auto** again in the Breath Source menu makes it listen afresh.
- Breath on CC 1 or CC 74 (`MW`, `CF`) has to be picked by hand in the Breath Source menu,
  because those numbers are normally the lip sensor or a brightness control. The UNO setting
  (CC 20) is detected automatically and can also be picked by hand.
- The 14-bit "hi-res" breath settings (`BR+`, `EX+`, `VL+`, `MW+`) are understood: the extra
  fine byte on CC n + 32 is combined with the coarse one.
- `BRTH CC B` (a second breath CC) is ignored, unless it is set to 2, 7, 11 or 20, in which case it
  can be detected as the breath like any other.

**Dynamics = Auto** means a note follows breath whenever breath data is arriving, and falls back
to note velocity when it is not. That is why the on-screen keyboard, the computer keys and an
ordinary MIDI keyboard also work with no setup.

## MPE

The NuRAD is a single-channel controller and does not send MPE; leave it that way. Skweepy
Cheep's MPE support is for MPE controllers and hosts:

- **MPE = Auto** (default) switches MPE on when an MPE Configuration Message arrives (in whatever
  order its parts come), or when overlapping notes turn up on different member channels, as they
  do from an MPE controller. A NuRAD never triggers it, even if its channel is changed between
  phrases, because it never holds two notes on two channels at once.
- In MPE, pitch bend on the note's own channel uses **MPE Bend** (48 semitones by default, or
  whatever range the controller announces), the manager channel's bend uses **Bend Range**,
  per-note pressure acts as breath, and slide (CC 74) brightens the filter.
- With **Poly** on, every key has its own voice with its own bend and pressure, so one finger can slide while the rest of a
  chord stays still. With Poly off the newest note sounds.
- **Kiwibird**, **Mockingbird** and **Magpipes** read MPE the same way, with a voice per note. **Bittern** has one
  voice: in MPE the newest note sounds, with its own bend, pressure and slide. **Nightjar** has no MPE.

## The other plug-ins

Every plug-in in the set reads a factory-default NuRAD with nothing to set up. The synths find the breath the same way Skweepy Cheep
does and play the instrument's line as **one legato voice**, whatever voice mode the preset has: a tongued note starts it, a slur
moves the pitch without a new attack, the breath stopping lets it go. Pitch bend is 2 semitones and CC 123 stops everything in all
of them. CC 7 and CC 11 after a menu action change nothing unless one of them is the breath.

| Plug-in | Breath | Bite | Lip | Where the setting is |
|---|---|---|---|---|
| **Skweepy Cheep** | Loudness and brightness | Glide on slurs | Vibrato | Breath Source: Auto |
| **Bittern** | Loudness and brightness | Glide on slurs | Vibrato | Breath Source: Auto |
| **Kiwibird** | Loudness, and it opens the low-pass filters that are on (Breath bright, 50 %). The bass oscillator follows the line. | Slurs glide up to the Glide time, or 250 ms where that is 0 | Vibrato, 5.5 Hz, up to 35 cents each way, on top of the Mod Wheel source | GLOBAL page > Wind controller: Auto / Off / On. Kept across presets. |
| **Mockingbird** | Loudness, and a gentle low-pass of its own that is wide open at full breath (Bright, 50 %) | Slurs glide up to 250 ms, or the Glide knob if that is longer | Vibrato, 5.5 Hz, 35 cents each way | Play panel > Breath: Auto / Off / On |
| **Magpipes** | Loudness. Brightness comes from the preset's own Breath > Cutoff row (every factory preset has one); a sound without one gets Breath > bright, 2 octaves by default. | Slurs glide up to 250 ms, or the preset's own Glide time | Vibrato, 5.5 Hz, up to 35 cents each way (Lip > vibrato) | Voices, unison and NuRAD pop-up > Wind controller: Auto / Off / On |
| **Nightjar** | Loudness and brightness: less FM and feedback, and Z's filters close (breath bright, 50 %). With the arpeggiator on, the fingered note is its held note. | Slurs glide up to 250 ms; a preset's own glide time wins | Vibrato, 5.5 Hz, up to 35 cents each way | VOICE page > wind controller: Auto / Off / On. Kept across presets. |
| **Woodpecker**, **Lyrebird** | Effects: nothing changes by itself. Breath, Lip, Bite and Bend are modulators in MAP, ready to drag onto any control. | In MAP | In MAP | MAP |
| **Songbird** | Not a sound maker: it turns a voice into MIDI, and sends its loudness as breath (CC 2) so it drives these synths the way a NuRAD does. | | | |

**Auto** means the wind behaviour switches on when breath is found and stays off for a keyboard, a piano roll or an MPE controller.
**Off** plays the same notes as a keyboard would. **On** expects breath from the start, so the synth is silent until you blow.

Two things to know about Auto in the synths with many voices:

- Once breath has been seen, it stays found, and no breath means silence. To play the same synth from a keyboard afterwards, set the
  wind setting to **Off**.
- A keyboard that sends CC 2, or an expression pedal or aftertouch that moves right as two notes in a row begin, is heard as a wind
  controller, and chords become one line. **Off** gives the chords back.

## Things the NuRAD can do that a one-voice synth cannot

- **Poly Play / rotator / parallel chords / sub-octave doubling** (`POLY MODE`, off at factory):
  the NuRAD sends several notes at once. Skweepy Cheep plays the melody note (at the factory
  `PRIORITY` setting it is the last one sent, and the newest note wins). In these modes the
  NuRAD sends the old notes' note-offs and the new notes at the same instant; that is treated as a
  slur, so notes do not re-attack. Use oscillators 2 and 3 with the Pitch knobs for
  parallel intervals instead.
- **Slur sustain / sostenuto** (CC 64 / CC 66) are ignored.
- **Gate Hold** works as intended: the note stays on and only breath shapes it.

## Recommended NuRAD settings

None are required. If you have changed things and want the behaviour described above back:
`BRTH CC A = BR`, `BREATH AT = OFF`, `VELOCITY = DYN`, `PITCHBEND = 1/1`, `BITE CTL = GLD`,
`GLIDE MOD = SW`, `LEVER CTL = VIB`, `EXCT CC A = MW`, `POLY MODE = OFF`.
