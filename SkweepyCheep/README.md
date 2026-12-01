# Skweepy Cheep

A breath-driven synthesizer plug-in (VST3, plus a standalone app) made for the Berglund NuRAD
wind controller. Plug the NuRAD in and play: breath, slurs, the bend pads, the vibrato lever,
bite-sensor glide and the lip sensor all work with factory settings and nothing to map. It also
plays from a MIDI keyboard, MPE controllers, the on-screen keyboard (mouse or touch) and the
computer keys.

- **Sound**: three oscillators, each with an on/off switch. Oscillators 2 and 3 have their own wave
  editor (sine, triangle, saw, square, or a custom wave you draw yourself or make by dropping a
  recording of up to a minute onto the oscillator). Oscillator 1 can also be a **sampler**: drop a
  recording of up to a minute onto it, then slide its start and end markers (even while you play)
  to choose the part that sounds; it plays at the pitch of the note, once or looped. Noise, a switchable filter
  (24 dB ladder, 12 dB low-pass, band-pass, high-pass, notch), amp and filter ADSR envelopes,
  flanger, delay, reverb, master volume.
- **Init is a plain sine.** The classic ladder-filter bass is the factory preset **Bassist**.
- **Presets**: save your own, step through them, and compare two sounds with the A and B buttons.
- **Macros**: four macro knobs; click Map, then click any knob to assign it. Each macro lists what it
  moves; mapped knobs carry a coloured badge, and clicking the badge unmaps it.
- **See the sound**: every oscillator shows its wave and you draw on it to change it; a live
  oscilloscope shows the output.

![Skweepy Cheep](docs/screenshot.png)

## Guides

- [Using it in Ableton Live](docs/ABLETON.md): install, set up, troubleshoot.
- [How it reads the NuRAD](docs/NURAD.md): what each NuRAD control does, and why no setup is needed.

## Getting the plug-in

Every push builds it on GitHub for macOS (universal: Apple silicon and Intel), Windows and Linux.
Open the repository's **Actions** tab, pick the latest green **Skweepy Cheep** run and download
`SkweepyCheep-macOS.zip` (or `SkweepyCheep-Windows.zip`) from the Artifacts list at the bottom.
The [Ableton guide](docs/ABLETON.md) covers installing it.

Presets are stored per user:

| | |
|---|---|
| macOS | `~/Library/Audio/Presets/Skweepy/Skweepy Cheep/` |
| Windows | `Documents\VST3 Presets\Skweepy\Skweepy Cheep\` |
| Linux | `~/.config/Skweepy/Skweepy Cheep/Presets/` |

Each preset is one `.skweepy` file that contains everything, including the three drawn waves and
the macro mappings, so presets can be copied between computers.

## Building it yourself

Needs CMake 3.22+ and a C++17 compiler (Xcode, Visual Studio 2022, or GCC/Clang). JUCE 8.0.4 is
downloaded automatically.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

The plug-in ends up in `build/SkweepyCheep_artefacts/Release/VST3/`, the app in `Standalone/`.
An Audio Unit can be added on macOS with `-DSKWEEPY_AU=ON`; for Ableton Live use the VST3.
On Linux install the JUCE dependencies first: `libasound2-dev libx11-dev libxext-dev libxrandr-dev
libxinerama-dev libxcursor-dev libfreetype6-dev libfontconfig1-dev libgl1-mesa-dev`.

## Selling it

JUCE is made for commercial plug-ins. To sell Skweepy Cheep closed-source, get a JUCE commercial
licence: there is a free tier for individuals and small companies below a yearly revenue limit,
and paid tiers above it (current terms at juce.com). The alternative is publishing the source under
the AGPLv3. Steinberg's VST3 SDK terms also apply to VST3 builds; check them for the SDK version
JUCE bundles.

For a smooth Mac install, sign and notarise the release with an Apple Developer ID so buyers don't
need the quarantine step described in the Ableton guide.

## How the code is organised

```
Source/
  dsp/            the sound engine, plain C++ with no framework (unit-tested on its own)
    SynthEngine.h   the voice: oscillators -> filter -> amp -> flanger -> delay
    Filters.h       ladder and state-variable filters      Adsr.h      envelopes
    Wavetable.h     band-limited table from a drawn wave    WaveFromSample.h  one cycle from a recording
    Effects.h       flanger, delay, 2x decimator, limiter
  midi/MidiRouter.h NuRAD-aware MIDI: breath detection, slurs, glide, pitch bend, MPE
  Parameters.*      every parameter: id, range, default, display text
  PluginProcessor.* ties it together: parameters, macros, waves from recordings, saved state
  PresetManager.*   preset files and the A/B slots       FactoryPresets.h  built-in sounds
  EditorHost.h      the small interface the editor talks to
  ui/               the editor (trailer look, knobs, per-oscillator wave editors, scope, keyboard, presets, macros)
  StandaloneApp.cpp standalone app that opens MIDI devices by itself
Tests/            EngineTest, MidiRouterTest (simulated NuRAD data)
Tools/            PluginCheck (end-to-end test + audio demos), Snapshot (editor to PNG), UiPreview
```
