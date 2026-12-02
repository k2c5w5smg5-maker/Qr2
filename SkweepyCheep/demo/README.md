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

## Skweepy Anthem

`Skweepy Anthem.mp3` is modern top-40 EDM (`anthem_compose.py`, `anthem_mix.py`): a supersaw drop, future plucks and a
four-to-the-floor build, all from Skweepy Cheep.

## Skweepy Trap (three versions)

- `Skweepy Trap.mp3`: hip hop / trap at 144 BPM half-time in C minor (`trap_compose.py`, `trap_mix.py`): a gliding 808,
  FM piano and bells, a breath-driven FM lead and a choir in the sampler.
- `Skweepy Trap Slow.mp3`: the same at 120 BPM with a louder 808, a deep reese bass under it and a deep "ooh-aah" vocal
  synth (saw and sub through the Vowel filter) (`trap_slow_compose.py`, `trap_slow_mix.py`).
- `Skweepy Trap Dark.mp3`: the slow version made darker: Phrygian chords (Cm, Db, Ab, G), a low drone, bells, choir and
  vocal synth an octave or two lower, darker FM timbres and a darker master (`trap_dark_compose.py`, `trap_dark_mix.py`).

## Skweepy Country

`Skweepy Country.mp3` is country at 112 BPM in G (`country_compose.py`, `country_mix.py`). Every instrument is a real
recording played through Skweepy's sampler (the tongue), loading one recording per note (nearest pitch, dynamic layer, a
fresh take): two acoustic guitars strummed string by string, a solo-violin fiddle, an electric guitar played as a pedal
steel (volume swells from the amp envelope, bar slides from the glide) and as the lead, an upright bass and an upright
piano. The fiddle is glitched by the tongue itself: stutters, granular freezes, pitch jumps and a tape stop.
Recordings: Karoryfer "Shinyguitar" (CC0) and VSCO 2 Community Edition (CC0; its upright piano by Ivy Audio).

## Skweepy 90s

`Skweepy 90s.mp3` is pumping 90s house at 124 BPM in A minor (`nineties_compose.py`, `nineties_mix.py`). Each role
(organ riff, piano chords, bass, strings, stabs, hook, acid, riser) is a factory preset picked at random:
House Organ, DX7 E.Piano, FM House Bass, Seventies Strings, Brass Stab, Trance Lead (Future Pluck in the last drop),
Acid 303 and Noise Riser, with choir chops in the sampler and a heavy sidechain pump.

## Skweepy Flip

`Skweepy Flip.mp3` is twelve different songs in two minutes, one every ten seconds, cut hard into each other like turning
a radio dial (`flip_compose.py`, `flip_mix.py`, `presets.py`): 70s disco, modern trap, 80s synth-pop, 90s jungle, 70s funk,
modern dubstep, 80s electro, 90s house, a 70s prog waltz, modern future bass, 90s G-funk and 80s synthwave. Each song has
its own tempo, key and four to eight factory presets, 59 in all; in the electro song the drums are factory presets too
(Kick Drum, Snare, Hand Clap, Hi-Hat, Cowbell). Four of the songs are four-on-the-floor. Every score sets Octave to 0 and
writes notes at the pitch they sound, each song is mixed to the same loudness, and each cut fades in 3 ms.

## Skweepy Grit

`Skweepy Grit.mp3` is gritty dubstep at 140 BPM in A minor (`grit_compose.py`, `grit_mix.py`, `presets.py`). The two drops
are call and response between 17 growl presets (FM Growl, Vowel Yoi, Neuro Bass, FM Talk, Scream Wah, Gargle, Robot Step,
Machine Code, Vowel Wobble, Wub Bass, Triplet Chatter, Yoi Talk Bass, FM Wobble, Gated Reese, Grit Flange, Rise Wobble,
Deep Wobble), a different one almost every slot, each with its Grit turned up; their tempo-synced LFOs change speed inside
the notes. Screeches, a screaming lead and beeps answer on top, and the intro and break use Dark Drone, Church Bell,
Music Box, Ghost Pad, Singing Bowl, Deep Vocal Synth and Sub Wobble. The bass is kept between 75 and 200 Hz: the sine sub
doubles each growl at 78-196 Hz, the kick's weight is at 90 Hz, and the mix is cut below 62 Hz.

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
