# Demo tracks

## Skweepy Drop

`Skweepy Drop.mp3` is a 1:15 demo at 110 BPM in F minor. Every synthesized sound in it is Skweepy Cheep,
rendered through the plug-in itself. The synth palette changes every 15 seconds (five 7-bar sections).

## Skweepy Dawn

`Skweepy Dawn.mp3` is 1:19 of warm deep house at 122 BPM in D major (`dawn_compose.py`, `dawn_mix.py`). Both angels play FM
throughout (FM piano stabs, FM bass, FM strings, FM bells); the lead is an FM wind voice played with breath
(CC 2 swells, delayed vibrato), as a NuRAD would; the sampler plays a real flute.

## Skweepy Everything

`Skweepy Everything.mp3` is the random showcase (`everything_compose.py`, `everything_mix.py`): every two bars a seeded dice
roll picks the instruments for the two melody parts, the bass style, the chords, the arp and the octaves. The drums drop out
for about ten seconds in the middle.

## Skweepy Pump

`Skweepy Pump.mp3` is simple, pumping French house at 118 BPM (`pump_compose.py`, `pump_mix.py`): no kick for the first
45 seconds (a ghost sidechain pumps everything anyway), a robot vocoder voice made with the Vowel filter, then the kick and an
overdriven electric guitar riff that plays the melody, all made in Skweepy.

## How they were made


- `compose.py` writes one score per part (notes, the patch for each sound, timed parameter changes).
- Each score is rendered through the plug-in: `skweepy_plugin_check --render <part>.score <part>.wav`.
- `mix.py` sequences the drums, balances the stems, adds the sidechain pump, the filter sweeps, the
  whole-beat stutters, granular layers and bit-crushing, and masters to about -9 LUFS, -1 dBTP.

Recordings (all CC0 / public domain; not stored in this repository):

- Violin section and flute: VSCO 2 Community Edition (github.com/sgossner/VSCO-2-CE), played through
  Skweepy's sampler.
- Guitar, choir and all drums: the Sonic Pi sample set (github.com/sonic-pi-net/sonic-pi, etc/samples),
  originally from freesound.org. The guitar and choir are played through Skweepy's sampler too.

The scripts expect those samples and a Python with numpy, scipy and pyloudnorm; the paths inside them
point at the folder layout they were written in and need adjusting to re-run.
