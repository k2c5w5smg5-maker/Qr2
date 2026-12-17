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
| **VOICE** | Poly, mono or legato; up to 32 voices; unison with detune and stereo width; glide, analog drift, bend range, tune, transpose, velocity curve, volume. |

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
sample-accurate, plus any CC you map with MIDI learn.

## Tuning

There is a master **tune** (plus or minus 100 cents) and **transpose** on the VOICE page, and per-operator fine tune and Hz
offset. There are no microtuning scales (no .scl / .tun files, no per-note tuning table).

## Compatibility

Everything the first version had keeps its parameter id and its place in the parameter table; the new parameters
(envelope points 8-15 and each envelope's sync switch, the key curves, arp steps 17-32, effect slots 5-8) come at the end,
and all of them start at "no change". Presets, songs and DX7 imports from before sound the same, and morph corners stored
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
- state (including morph corners from the older, shorter table), user presets and every editor page.

`--render score.txt out.wav` plays a score through it, `--levels` measures every preset and `--png` draws the editor.
