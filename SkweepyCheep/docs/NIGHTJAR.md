# Nightjar, the FM synth

Nightjar is an FM synth with the features of the big 8-operator FM synths. Six FM operators (A to F), a saturator and noise
operator (X) and a filter operator (Z) all sit in one 8 x 8 matrix: any operator can modulate any other, itself included.
It loads DX7 patches, morphs between four stored sounds, and has a 16-step arpeggiator and four effect slots.
(Nightjar is a placeholder name.)

## The pages

| Page | What it does |
|---|---|
| **EASY** | Eight macros that change every operator at once: brightness, feedback, attack, decay, release, detune, noise, filter. Plus volume and the **morph pad**. |
| **MATRIX** | The 8 x 8 grid. A row is the operator that sends; a column is the one it modulates. The diagonal is feedback. The **OUT** column is how loud each operator is in the output. Drag a cell up or down to set it, double-click to clear it, or scroll over it. **ALGORITHMS** sets up any of the 32 DX7 algorithms; **CLEAR** empties the grid. The buttons on the right switch operators on and off. |
| **OPERATORS** | One operator at a time. FM operators: wave (32 shapes), ratio (0 to 40) or a fixed frequency, fine tune, offset in Hz, velocity, key scaling below and above a break key, rate scaling, output and pan. **X**: drive, asymmetry, noise with its own cutoff and resonance. **Z**: two filters (low pass 12/24, high pass 12/24, band, notch), in series or in parallel, with key tracking and an envelope amount. |
| **ENVELOPES** | Ten envelopes: one per operator, plus pitch and a free mod envelope. Each has up to 8 points. Drag the points; drag a line to bend its curve. Choose the point it holds at while the key is down, and an optional loop. |
| **MOD** | Two LFOs (7 waves, free or synced to the host, delay, fade in, retrigger) and 12 mod slots. Sources: LFOs, mod envelope, mod wheel, aftertouch, breath (CC 2), expression (CC 11), velocity, key, random and the pitch envelope. Destinations include pitch, volume, pan, each operator's level and pitch, the Z filters, brightness, feedback, noise, the LFO rates and the morph position. |
| **ARP** | Up, down, up and down, down and up, random, as played, chords. 1 to 4 octaves, 12 rates, gate, swing and latch. 16 steps, each with on/off, velocity, transpose and tie. |
| **EFFECTS** | Four slots, each holding any Lyrebird effect or defect, with its own switch, mix and knobs. |
| **VOICE** | Poly, mono or legato; up to 32 voices; unison with detune and stereo width; glide, analog drift, bend range, tune, transpose, velocity curve, volume. |

The top bar has the preset browser, **SAVE**, the **die** (a random sound), **DX7**, the LUFS controls and the voice count.
The keyboard along the bottom plays the synth.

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
sample-accurate.

## Checks

`skweepy_nightjar_check` runs the plug-in headlessly. It checks:
- the matrix, X and Z, envelopes, the LFO, unison, mono, the arpeggiator, morph and effects;
- DX7 single-voice and bank import, all 32 algorithms, and every factory preset;
- state, user presets and every editor page.

`--render score.txt out.wav` plays a score through it, `--levels` measures every preset and `--png` draws the editor.
