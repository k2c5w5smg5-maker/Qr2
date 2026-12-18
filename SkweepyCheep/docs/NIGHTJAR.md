# Nightjar, the FM synth

Nightjar is an FM synth with the features of the big 8-operator FM synths. Six FM operators (A to F), a saturator and noise
operator (X) and a filter operator (Z) all sit in one 8 x 8 matrix: any operator can modulate any other, itself included.
It loads DX7 patches, morphs between four stored sounds, and has a 32-step arpeggiator, eight effect slots, envelopes of up
to 16 points that can follow the tempo, key-level curves, MIDI learn for every knob, a scope and spectrum, and mutate and
per-section randomise.
(Nightjar is a placeholder name.)

## The pages

| Page | What it does |
|---|---|
| **EASY** | Eight macros that change every operator at once: brightness, feedback, attack, decay, release, detune, noise, filter. Plus volume, the **morph pad**, the **scope / spectrum** of the output (click it to switch), and **chance** (see below). |
| **MATRIX** | The 8 x 8 grid. A row is the operator that sends; a column is the one it modulates. The diagonal is feedback. The **OUT** column is how loud each operator is in the output. Drag a cell up or down to set it, double-click to clear it, or scroll over it. **ALGORITHMS** sets up any of the 32 DX7 algorithms; **CLEAR** empties the grid. The buttons on the right switch operators on and off. |
| **OPERATORS** | One operator at a time. FM operators: wave (32 shapes), ratio (0 to 40) or a fixed frequency, fine tune, offset in Hz, velocity, key scaling below and above a break key, rate scaling, output and pan. Every operator also has a **key curve** (see below). **X**: drive, asymmetry, noise with its own cutoff and resonance. **Z**: two filters (low pass 12/24, high pass 12/24, band, notch), in series or in parallel, with key tracking and an envelope amount. |
| **ENVELOPES** | Ten envelopes: one per operator, plus pitch and a free mod envelope. Each has up to 16 points. Drag the points; drag a line to bend its curve; double-click an empty spot to add a point there, double-click a point to take it out (the points after it keep their times, and the sustain and loop points move along). Choose the point it holds at while the key is down, and an optional loop. **TEMPO SYNC** (per envelope) makes its times follow the host's tempo: they are read as written at 120 BPM, so at 60 BPM they take twice as long. |
| **MOD** | Two LFOs (7 waves, free or synced to the host, delay, fade in, retrigger) and 12 mod slots. Sources: LFOs, mod envelope, mod wheel, aftertouch, breath (CC 2), expression (CC 11), velocity, key, random and the pitch envelope. Destinations include pitch, volume, pan, each operator's level and pitch, the Z filters, brightness, feedback, noise, the LFO rates and the morph position. |
| **ARP** | Up, down, up and down, down and up, random, as played, chords. 1 to 4 octaves, 12 rates, gate, swing and latch. Up to 32 steps (the **steps** knob), shown in two rows of 16, each with on/off, velocity, transpose and tie. |
| **EFFECTS** | Eight slots in two columns (1-4 on the left, 5-8 on the right; they play in that order), each holding any Lyrebird effect or defect, with its own switch, mix and knobs. |
| **VOICE** | Poly, mono or legato; up to 32 voices; unison with detune and stereo width; glide, analog drift, bend range, tune, transpose, velocity curve, volume. Also the **wind controller** menu and the **breath bright** knob (see below). |

The top bar has the preset browser, **SAVE**, the **die** (a random sound), **DX7**, the LUFS controls and the voice count.
The keyboard along the bottom plays the synth.

## Key curves

Each operator (A to F, X and Z) has a level curve across the keyboard: a level in dB at every C from C0 to C6 (keys 24 to 96,
named as on Nightjar's keyboard, where middle C is C3), -30 to +12 dB and all 0 to start with, with straight lines between
and flat beyond the ends. It comes on top of the DX7-style
break-point scaling (key low / key high around the break key). Drag a point up or down on the operator page (shift for
finer steps), double-click it back to 0 dB; the faint line shows the curve with the key scaling added. A modulator turned
down at the top of the keyboard keeps high notes from going harsh; a carrier turned up at the bottom fattens the bass.

## Chance: mutate and randomise one section

The die in the bar makes a whole new sound. On the EASY page:
- **MUTATE** nudges every knob of the sound by up to the amount on the slider beside it (a touch to a lot). Times and
  frequencies move by a factor (up to four times either way at 100 %), ratios step to a neighbour (half, double, one up or
  down) so the sound stays in tune with itself, and what is off (a matrix route, a mod amount) mostly stays off. Volume,
  tuning, bend range, glide, polyphony and voice mode are left alone.
- **OPERATORS**, **MATRIX**, **ENVELOPES**, **FILTERS, X AND Z**, **LFOS AND MOD**, **EFFECTS** each make just that part
  again by chance and leave the rest as it is. The matrix gets a DX7 algorithm (the new carriers share out the old output
  level, or go out through X or Z if the old sound did); the envelopes get one character for the whole sound (percussive,
  keys, pad or organ); the effects get one to three units ending in a space.

Either way the result is checked so it still plays: something reaches the output, the carriers' envelopes open and do not
die instantly, feedback stays below the screaming point, and no mod slot can pull the volume or a level down to nothing.

## MIDI learn

Right-click any knob or slider and choose **MIDI Learn**, then move a knob or fader on your controller: that CC now moves
the parameter (the message line says which). **Forget MIDI** on the same menu drops it. A parameter answers to one CC at a
time; learning a CC that already had a parameter moves it over. A mapped CC takes over from its usual job (so mapping CC 1
means the mod wheel no longer feeds the mod matrix). The map is saved with your song.
On the audio thread it is all lock-free: the CC moves the sound in the same block, and the parameter (what the host and
the editor see) follows a moment later from the message thread.

## Wind controllers (NuRAD, EWI)

Plug in a factory-default Berglund NuRAD (or an EWI), load any preset and play. There is nothing to set up on either side.
[NURAD.md](NURAD.md) lists what a NuRAD sends. This is what Nightjar does with it:

| On the NuRAD | What Nightjar does |
|---|---|
| Blowing (CC 2) | Breath is the loudness of the note. No breath is silence. It is smoothed over 8 ms, so the 127 steps are not heard. A softer breath is also a darker sound: less FM and less feedback, and Z's low-pass and band filters close further. At full breath the sound is as the preset has it. **breath bright** sets how much (50 % to start with; 0 = loudness only). |
| Starting a note | A tongued note starts the note with the preset's own attack. Its velocity does what the preset does with velocity. |
| Slurring to another fingering | The line is **one legato voice** (with its unison voices), whatever the preset's voice mode. A slur moves the pitch and does not restart the envelopes. |
| Stopping the breath | The note is released. |
| Biting the mouthpiece (CC 65 + CC 5) | Slurs glide while you bite. Harder is longer, up to 250 ms. With no bite there is no glide. A preset with a **glide** time of its own glides every slur over that time instead, bitten or not. |
| Lip sensor (CC 1, or CC 4 on older firmware) | Vibrato: 5.5 Hz, up to 35 cents each way at full lip. CC 1 is still the mod wheel too, so a preset that uses the wheel hears it as well. |
| Thumb pads and vibrato lever | Pitch bend. **bend range** starts at 2 semitones, the range the NuRAD assumes. |
| Panic (CC 123) | Stops everything. |
| CC 7 = 100 and CC 11 = 127 after a menu | Ignored. While a wind controller plays, CC 11 no longer feeds the mod matrix's Expression source. |

Things to know:

- The breath is found by itself. CC 2 is taken the moment it is seen. Breath on CC 11, CC 7, CC 20 or channel aftertouch is
  found after two tongued notes. The 14-bit breath settings are understood.
- The mod matrix's **Breath (CC 2)** source carries the breath that was found, whichever controller it is on, smoothed. The
  presets that already use it (Solo Trumpet, Breath Flute, Clarinet) still do.
- **With the arpeggiator on**, the note you finger is the arpeggiator's held note, as a held key is. A slur changes the note
  it plays, the steps attack as the pattern says, and breath is still the loudness. Stopping the breath stops it.
- The effects come after the breath, so a reverb or delay tail rings on when you stop blowing.
- The sustain pedal still holds notes. Held notes pile up under the one breath.

The **wind controller** menu on the VOICE page:

- **Auto** (the default): all of the above switches on when breath is found. A keyboard, a piano roll or an MPE controller
  plays exactly as before.
- **Off**: a wind controller plays like a keyboard. Notes sound without breath, and CC 2 only feeds the mod matrix.
- **On**: a wind controller is expected. Nightjar is silent until breath arrives.

The menu is the player's setting, not the preset's: loading a preset leaves it alone. It is saved with your song.

Once a wind controller has played, Auto keeps listening for its breath. To play the same Nightjar from a keyboard after
that, choose **Off**. Do the same if Auto ever takes a keyboard for a wind controller: this can happen when an expression
pedal or channel aftertouch moves right at the start of two notes in a row.

A CC you gave to a knob with MIDI learn is that knob's alone. If you learn CC 2 to a knob, it is no longer the breath.

## Morph

1. Make a sound and click **STORE A**. Make another sound and click **STORE B**; do the same for C and D.
2. Switch **MORPH ON** and drag the dot. Every knob blends between the four corners.

Morph X and Y are automatable, and they are also mod destinations, so an LFO or the mod wheel can move between the four sounds.
The corners are saved with your song.

## DX7 patches

Drag a `.syx` file onto Nightjar, or click **DX7** and open one. It reads 32-voice banks (4104 bytes) and single voices
(163 bytes). For each voice it brings over:
- the algorithm, feedback, ratios and fixed frequencies, detune and output levels;
- the four-rate, four-level envelopes, key scaling and velocity;
- the pitch envelope, the LFO with its pitch and amp depth, and transpose.

Pick the voices from the DX7 menu. Each loads as an ordinary Nightjar patch, so you can save it as a preset.

## Presets

145 factory presets in 13 groups: keys, organ, bells, mallets, bass, brass, winds, strings, pads, leads, plucks, FX and drums.
Many come in Wide, Fat and Lo-Fi versions. The presets are levelled to about the same loudness. User presets are saved as
`.nightjar` files: on a Mac in `~/Library/Audio/Presets/Skweepy/Nightjar`, on Windows in
`Documents/VST3 Presets/Skweepy/Nightjar`.

## MIDI

Notes, pitch bend, channel aftertouch, mod wheel (CC 1), breath (CC 2), expression (CC 11) and sustain pedal (CC 64), all
sample-accurate, plus any CC you map with MIDI learn. A wind controller is played as one line with breath for loudness: see
"Wind controllers" above. Nightjar has no MPE: every note takes the same bend and pressure.

## Tuning

There is a master **tune** (plus or minus 100 cents) and **transpose** on the VOICE page, and per-operator fine tune and Hz
offset. There are no microtuning scales (no .scl / .tun files, no per-note tuning table).

## Compatibility

Everything the first version had keeps its parameter id and its place in the parameter table; the new parameters
(envelope points 8-15 and each envelope's sync switch, the key curves, arp steps 17-32, effect slots 5-8, and last the wind
controller menu and breath bright) come at the end, and all of them start at "no change". Presets, songs and DX7 imports from before sound the same, and morph corners stored
by an older version still load. Hosts that automate the envelope point counts or the arp step count by their 0-1 value will
see them rescaled, because those ranges grew (to 16 and 32).

## Checks

`skweepy_nightjar_check` runs the plug-in headlessly. It checks:
- the matrix, X and Z, envelopes, the LFO, unison, mono, the arpeggiator, morph and effects;
- 16-point envelopes (and adding and removing points), tempo sync, key curves, all 32 arp steps and all 8 effect slots;
- MIDI learn (mapping, the CC moving the sound and the parameter, forget, and the map saved with the song);
- mutate and every section randomised on several presets (still playing at a sane level, and only that section changing);
- the output tap filling and the spectrum of A4 peaking at 440 Hz;
- DX7 single-voice and bank import, all 32 algorithms, and every factory preset;
- state (including morph corners from the older, shorter table), user presets and every editor page;
- a wind controller, with a made-up NuRAD stream through `processBlock` (the "---- NuRAD" part): breath found and followed,
  silence with no breath, attack and slur, one voice in every voice mode, the bite's glide, the lip's vibrato, pitch bend,
  CC 123, CC 7 and CC 11 left alone, breath on CC 11, the Breath mod source, breath brightness, the arpeggiator, Wind
  Off / On, MIDI learn beside it, phrases by chance, and 15 presets of every kind.

`--render score.txt out.wav` plays a score through it, `--levels` measures every preset and `--png` draws the editor.
`--keys out.f32` plays a keyboard phrase through Init and every factory preset and writes the raw samples. Run it on two
builds and compare the files: a keyboard must sound the same, bit for bit, whatever was added for wind controllers.
