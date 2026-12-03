// The built-in sounds. Anything a preset does not mention stays at its Init value.
#pragma once

#include <cmath>
#include <utility>
#include <vector>

#include "EditorHost.h"
#include "FactoryWaves.h"
#include "Parameters.h"

namespace skweepy
{

struct FactoryPreset
{
    const char* name;
    std::vector<std::pair<const char*, float>> values;     // parameter id -> value in real units (menus: item index)
    int drawnWave = 0;                                      // which shape to put in the wave editors (see factoryWave)
    std::vector<EditorHost::MacroMapping> macros;
    int drawnWaveOsc3 = -1;                                 // a different shape for oscillator 3 (-1: the same)
};

// Drawn grid envelopes of the factory presets (by preset name; osc 0..2, envelope 0..3, the shape as text: see
// SkweepyProcessor::encodeEnvelope). The envelopes a preset does not draw come from its filter envelope (fltAttack ...
// fltEnvAmount, osc1Sweep), as for a sound saved before the grid envelopes.
struct FactoryEnvelope { const char* preset; int osc, env; const char* shape; };
inline const std::vector<FactoryEnvelope>& factoryEnvelopes();

// 0 = sine, 1 = drawbar-organ mix, 2 = hollow / formant shape, 3 and up = extraWaves (FactoryWaves.h)
inline EditorHost::WaveShape factoryWave (int which)
{
    EditorHost::WaveShape shape {};
    if (which >= 3 && which < 3 + numExtraWaves)
    {
        for (int i = 0; i < EditorHost::numWavePoints; ++i)
            shape[(size_t) i] = 0.95f * extraWaves[which - 3][i * 128 / EditorHost::numWavePoints];
        return shape;
    }
    const float twoPi = 6.2831853f;
    for (int i = 0; i < EditorHost::numWavePoints; ++i)
    {
        const float t = twoPi * (float) i / (float) EditorHost::numWavePoints;
        float v = std::sin (t);
        if (which == 1) v = 0.50f * std::sin (t) + 0.30f * std::sin (2.0f * t) + 0.22f * std::sin (3.0f * t)
                          + 0.14f * std::sin (4.0f * t) + 0.10f * std::sin (6.0f * t) + 0.06f * std::sin (8.0f * t);
        if (which == 2) v = 0.55f * std::sin (t) - 0.35f * std::sin (3.0f * t) + 0.25f * std::sin (5.0f * t) + 0.12f * std::sin (7.0f * t);
        shape[(size_t) i] = v;
    }
    float peak = 0.0f;
    for (float v : shape) peak = std::max (peak, std::abs (v));
    for (float& v : shape) v *= 0.95f / peak;
    return shape;
}

inline const std::vector<FactoryPreset>& factoryPresets()
{
    // Oscillator 1 (the tongue) is the wavetable synth: osc1Table picks the table (0 Basic Shapes, 2 Harmonic Sweep, 3 Spectral Tilt,
    // 6 Digital FM, 7 Drawbar Organ, 8 Glass, 14 Bass Growl ...), osc1Position the frame, osc1Sweep lets the filter envelope move it,
    // osc1Voices (1-4) stacks voices osc1Spread cents apart. The angels (oscillators 2 and 3) play a wave; Spread adds a detuned twin.
    // wave menu: 0 Sine, 1 Triangle, 2 Saw, 3 Square, 4 Custom
    // filter menu: 0 Ladder 24 dB, 1 Low-pass 12 dB, 2 Band-pass, 3 High-pass, 4 Notch, 5 Vowel
    // LFO shape: 0 Sine, 1 Triangle, 2 Saw Down, 3 Saw Up, 4 Square, 5 Random; LFO sync: 0 Free, 1 2 Bars, 2 1 Bar, 3 1/2, 4 1/4, 5 1/8, 6 1/8 T, 7 1/16, 8 1/16 T, 9 1/32
    // glide menu: 0 Controller, 1 Legato, 2 Always
    static const std::vector<FactoryPreset> presets
    {
        { "Bassist",       // the classic three-oscillator ladder-filter bass; breath opens the filter
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 4.0f }, { "osc2Spread", 8.0f },
            { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.6f }, { "osc3Semis", -12 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "octave", -2 }, { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 110 }, { "resonance", 0.28f }, { "drive", 0.45f },
            { "keyTrack", 0.35f }, { "breathCutoff", 0.5f }, { "fltEnvAmount", 0.4f }, { "fltAttack", 1 }, { "fltDecay", 220 },
            { "fltSustain", 0.15f }, { "fltRelease", 120 }, { "ampAttack", 2 }, { "ampDecay", 300 }, { "ampSustain", 1 }, { "ampRelease", 60 },
            { "glide", 120 } },
          0, { { 0, "cutoff", 0.35f }, { 0, "resonance", 0.3f }, { 1, "drive", 0.5f } } },
        { "Bassist Pluck", // same family, short filter envelope for tongued lines
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.7f }, { "osc3Semis", -12 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "octave", -2 }, { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 90 }, { "resonance", 0.35f }, { "drive", 0.5f },
            { "keyTrack", 0.3f }, { "breathCutoff", 0.3f }, { "fltEnvAmount", 0.7f }, { "fltAttack", 1 }, { "fltDecay", 140 }, { "fltSustain", 0 },
            { "fltRelease", 100 }, { "ampAttack", 1 }, { "ampDecay", 400 }, { "ampSustain", 0.6f }, { "ampRelease", 70 } },
          0, { { 0, "fltEnvAmount", 0.3f }, { 0, "fltDecay", 0.25f } } },
        { "Deep Sub",
          { { "osc2On", 1 }, { "osc2Wave", 0 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 1 }, { "osc3Level", 0.5f }, { "osc3Semis", -12 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "octave", -2 }, { "ampAttack", 6 }, { "ampRelease", 120 } },
          0, {} },
        { "Rubber Band",
          { { "osc2On", 1 }, { "osc2Wave", 3 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 0 }, { "pulseWidth", 0.42f }, { "octave", -1 }, { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 180 },
            { "resonance", 0.62f }, { "drive", 0.3f }, { "breathCutoff", 0.35f }, { "fltEnvAmount", 0.55f }, { "fltDecay", 160 }, { "fltSustain", 0 },
            { "glideMode", 1 }, { "poly", 0 }, { "glide", 60 } },
          0, { { 0, "resonance", 0.3f } } },
        { "Skweep Lead",   // resonant sweep that follows the breath
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.4f }, { "osc3Semis", 12 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 400 }, { "resonance", 0.72f }, { "drive", 0.3f }, { "breathCutoff", 0.45f },
            { "fltEnvAmount", 0.3f }, { "fltDecay", 400 }, { "keyTrack", 0.7f }, { "glideMode", 1 }, { "poly", 0 }, { "glide", 90 }, { "delayOn", 1 },
            { "delayTime", 330 }, { "delayFeedback", 0.3f }, { "delayMix", 0.22f }, { "reverb", 0.15f } },
          0, { { 0, "cutoff", 0.4f }, { 1, "delayMix", 0.5f } } },
        { "Breath Lead",
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 2 }, { "osc3Level", 0.6f }, { "osc3Semis", 0 }, { "osc3Detune", -7.0f }, { "osc3Spread", 0.0f },
            { "noiseLevel", 0.12f }, { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 500 }, { "resonance", 0.2f }, { "breathCutoff", 0.6f },
            { "keyTrack", 0.6f }, { "delayOn", 1 }, { "delayTime", 380 }, { "delayFeedback", 0.3f }, { "delayMix", 0.2f }, { "reverb", 0.25f } },
          0, {} },
        { "Hollow Reed",
          { { "osc2On", 1 }, { "osc2Wave", 3 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 0 }, { "pulseWidth", 0.28f }, { "noiseLevel", 0.08f }, { "filterOn", 1 }, { "filterType", 2 }, { "cutoff", 900 },
            { "resonance", 0.35f }, { "breathCutoff", 0.25f }, { "keyTrack", 0.8f }, { "ampAttack", 12 }, { "reverb", 0.2f } },
          0, {} },
        { "Jet Stream",    // flanger showcase
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 2 }, { "osc3Level", 0.8f }, { "osc3Semis", 0 }, { "osc3Detune", 12.0f }, { "osc3Spread", 0.0f },
            { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 1500 }, { "resonance", 0.15f }, { "breathCutoff", 0.35f }, { "flangerOn", 1 },
            { "flangerRate", 0.2f }, { "flangerDepth", 0.8f }, { "flangerFeedback", 0.7f }, { "flangerMix", 0.5f }, { "reverb", 0.3f } },
          0, { { 0, "flangerRate", 0.4f }, { 1, "flangerFeedback", 0.25f } } },
        { "Drawn Organ",   // uses the wave editor: open it and redraw the wave
          { { "osc2On", 1 }, { "osc2Wave", 4 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 4 }, { "osc3Level", 0.4f }, { "osc3Semis", 12 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "ampAttack", 8 }, { "ampRelease", 120 }, { "reverb", 0.25f } },
          1, {} },
        { "Random Flange", // a randomly rolled patch (triangle, saw a fifth up, square sub, resonant ladder) through the flanger
          { { "osc2On", 1 }, { "osc2Wave", 1 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 2 }, { "osc3Level", 0.4f }, { "osc3Semis", 7 }, { "osc3Detune", 13.0f }, { "osc3Spread", 0.0f },
            { "pulseWidth", 0.2f }, { "noiseLevel", 0.05f }, { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 800 }, { "resonance", 0.49f },
            { "breathCutoff", 0.35f }, { "fltEnvAmount", 0.38f }, { "fltDecay", 501 }, { "ampAttack", 23 }, { "ampRelease", 238 }, { "glideMode", 1 }, { "poly", 0 },
            { "glide", 115 }, { "flangerOn", 1 }, { "flangerRate", 0.44f }, { "flangerDepth", 0.75f }, { "flangerFeedback", 0.48f },
            { "flangerMix", 0.5f }, { "reverb", 0.29f } },
          0, { { 0, "flangerRate", 0.4f }, { 1, "cutoff", 0.4f } } },
        { "Grit Flange",   // gritty: hard-detuned saws and a square sub, the ladder overdriven, noise for grain, a slow metallic flanger
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", -11.0f }, { "osc2Spread", 22.0f },
            { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.6f }, { "osc3Semis", -12 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "pulseWidth", 0.3f }, { "noiseLevel", 0.14f }, { "octave", -1 }, { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 650 },
            { "resonance", 0.55f }, { "drive", 1.0f }, { "keyTrack", 0.4f }, { "breathCutoff", 0.45f }, { "fltEnvAmount", 0.35f }, { "fltAttack", 1 },
            { "fltDecay", 260 }, { "fltSustain", 0.3f }, { "ampAttack", 3 }, { "ampRelease", 120 }, { "glideMode", 1 }, { "poly", 0 }, { "glide", 70 },
            { "flangerOn", 1 }, { "flangerRate", 0.12f }, { "flangerDepth", 0.9f }, { "flangerFeedback", 0.8f }, { "flangerMix", 0.55f },
            { "reverb", 0.12f } },
          0, { { 0, "drive", 0.0f }, { 0, "resonance", 0.3f }, { 1, "flangerFeedback", 0.15f } } },
        // ---- wobbles, growls, FM and the sounds of the demo track (the growls use the FM operator, the Vowel filter and Grit) ----
        { "Wub Bass",   // the classic slow wobble: a ladder filter swept by the LFO on quarter notes
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.6f }, { "osc3Semis", 0 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 190 }, { "resonance", 0.45f }, { "drive", 0.55f }, { "keyTrack", 0.3f },
            { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoSync", 4 }, { "lfoToCutoff", 0.72f }, { "fmRatio", 2 }, { "ampAttack", 2 }, { "ampDecay", 200 },
            { "ampSustain", 1 }, { "ampRelease", 60 }, { "glideMode", 1 }, { "poly", 0 }, { "glide", 25 }, { "flangerOn", 1 }, { "flangerRate", 0.18f },
            { "flangerDepth", 0.5f }, { "flangerFeedback", 0.45f }, { "flangerMix", 0.2f }, { "fmAmount", 0.0f }, { "grit", 0.0f }, { "octave", -2 },
            { "breathCutoff", 0.15f } },
          0, {} },
        { "Vowel Yoi",   // the vowel filter says yoi on every beat; a little FM and grit
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.6f }, { "osc3Semis", 0 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "filterOn", 1 }, { "filterType", 5 }, { "cutoff", 800 }, { "resonance", 0.55f }, { "drive", 0.55f }, { "keyTrack", 0.3f },
            { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoSync", 4 }, { "lfoToCutoff", 0.4f }, { "fmRatio", 2 }, { "ampAttack", 2 }, { "ampDecay", 200 },
            { "ampSustain", 1 }, { "ampRelease", 60 }, { "glideMode", 1 }, { "poly", 0 }, { "glide", 25 }, { "flangerOn", 1 }, { "flangerRate", 0.18f },
            { "flangerDepth", 0.5f }, { "flangerFeedback", 0.45f }, { "flangerMix", 0.2f }, { "fmAmount", 0.2f }, { "grit", 0.25f }, { "octave", -2 },
            { "breathCutoff", 0.15f } },
          0, {} },
        { "Triplet Chatter",   // eighth-note-triplet wobble
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.6f }, { "osc3Semis", 0 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 220 }, { "resonance", 0.5f }, { "drive", 0.55f }, { "keyTrack", 0.3f }, { "lfoOn", 1 },
            { "lfoShape", 0 }, { "lfoSync", 6 }, { "lfoToCutoff", 0.68f }, { "fmRatio", 2 }, { "ampAttack", 2 }, { "ampDecay", 200 },
            { "ampSustain", 1 }, { "ampRelease", 60 }, { "glideMode", 1 }, { "poly", 0 }, { "glide", 25 }, { "flangerOn", 1 }, { "flangerRate", 0.18f },
            { "flangerDepth", 0.5f }, { "flangerFeedback", 0.45f }, { "flangerMix", 0.2f }, { "fmAmount", 0.0f }, { "grit", 0.1f }, { "octave", -2 },
            { "breathCutoff", 0.15f } },
          0, {} },
        { "Rise Wobble",   // a rising saw LFO: every half note sweeps up
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.6f }, { "osc3Semis", 0 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 260 }, { "resonance", 0.5f }, { "drive", 0.55f }, { "keyTrack", 0.3f }, { "lfoOn", 1 },
            { "lfoShape", 3 }, { "lfoSync", 3 }, { "lfoToCutoff", 0.7f }, { "fmRatio", 2 }, { "ampAttack", 2 }, { "ampDecay", 200 },
            { "ampSustain", 1 }, { "ampRelease", 60 }, { "glideMode", 1 }, { "poly", 0 }, { "glide", 25 }, { "flangerOn", 1 }, { "flangerRate", 0.18f },
            { "flangerDepth", 0.5f }, { "flangerFeedback", 0.45f }, { "flangerMix", 0.2f }, { "fmAmount", 0.0f }, { "grit", 0.1f }, { "octave", -2 },
            { "breathCutoff", 0.15f } },
          0, {} },
        { "Deep Wobble",   // an octave down, slow half-note wobble
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.6f }, { "osc3Semis", 0 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 120 }, { "resonance", 0.4f }, { "drive", 0.55f }, { "keyTrack", 0.3f }, { "lfoOn", 1 },
            { "lfoShape", 0 }, { "lfoSync", 3 }, { "lfoToCutoff", 0.6f }, { "fmRatio", 2 }, { "ampAttack", 2 }, { "ampDecay", 200 },
            { "ampSustain", 1 }, { "ampRelease", 60 }, { "glideMode", 1 }, { "poly", 0 }, { "glide", 25 }, { "flangerOn", 1 }, { "flangerRate", 0.18f },
            { "flangerDepth", 0.5f }, { "flangerFeedback", 0.45f }, { "flangerMix", 0.2f }, { "fmAmount", 0.0f }, { "grit", 0.0f }, { "octave", -3 },
            { "breathCutoff", 0.15f } },
          0, {} },
        { "Deep Yoi",   // an octave down through the vowel filter
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.6f }, { "osc3Semis", 0 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "filterOn", 1 }, { "filterType", 5 }, { "cutoff", 600 }, { "resonance", 0.5f }, { "drive", 0.55f }, { "keyTrack", 0.3f }, { "lfoOn", 1 },
            { "lfoShape", 1 }, { "lfoSync", 4 }, { "lfoToCutoff", 0.35f }, { "fmRatio", 2 }, { "ampAttack", 2 }, { "ampDecay", 200 },
            { "ampSustain", 1 }, { "ampRelease", 60 }, { "glideMode", 1 }, { "poly", 0 }, { "glide", 25 }, { "flangerOn", 1 }, { "flangerRate", 0.18f },
            { "flangerDepth", 0.5f }, { "flangerFeedback", 0.45f }, { "flangerMix", 0.2f }, { "fmAmount", 0.1f }, { "grit", 0.15f }, { "octave", -3 },
            { "breathCutoff", 0.15f } },
          0, {} },
        { "Scream Wah",   // an octave up through the band-pass: a screaming wah
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.6f }, { "osc3Semis", 0 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "filterOn", 1 }, { "filterType", 2 }, { "cutoff", 900 }, { "resonance", 0.65f }, { "drive", 0.55f }, { "keyTrack", 0.3f },
            { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoSync", 5 }, { "lfoToCutoff", 0.45f }, { "fmRatio", 2 }, { "ampAttack", 2 }, { "ampDecay", 200 },
            { "ampSustain", 1 }, { "ampRelease", 60 }, { "glideMode", 1 }, { "poly", 0 }, { "glide", 25 }, { "flangerOn", 1 }, { "flangerRate", 0.18f },
            { "flangerDepth", 0.5f }, { "flangerFeedback", 0.45f }, { "flangerMix", 0.2f }, { "fmAmount", 0.0f }, { "grit", 0.2f }, { "octave", -1 },
            { "breathCutoff", 0.15f } },
          0, {} },
        { "Robot Step",   // a square LFO steps the filter open and shut
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.6f }, { "osc3Semis", 0 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 240 }, { "resonance", 0.55f }, { "drive", 0.55f }, { "keyTrack", 0.3f },
            { "lfoOn", 1 }, { "lfoShape", 4 }, { "lfoSync", 5 }, { "lfoToCutoff", 0.6f }, { "fmRatio", 2 }, { "ampAttack", 2 }, { "ampDecay", 200 },
            { "ampSustain", 1 }, { "ampRelease", 60 }, { "glideMode", 1 }, { "poly", 0 }, { "glide", 25 }, { "flangerOn", 1 }, { "flangerRate", 0.18f },
            { "flangerDepth", 0.5f }, { "flangerFeedback", 0.45f }, { "flangerMix", 0.2f }, { "fmAmount", 0.0f }, { "grit", 0.0f }, { "octave", -2 },
            { "breathCutoff", 0.15f } },
          0, {} },
        { "Gargle",   // a resonant low-pass wobbling in eighths
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.6f }, { "osc3Semis", 0 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 260 }, { "resonance", 0.7f }, { "drive", 0.55f }, { "keyTrack", 0.3f }, { "lfoOn", 1 },
            { "lfoShape", 1 }, { "lfoSync", 5 }, { "lfoToCutoff", 0.62f }, { "fmRatio", 2 }, { "ampAttack", 2 }, { "ampDecay", 200 },
            { "ampSustain", 1 }, { "ampRelease", 60 }, { "glideMode", 1 }, { "poly", 0 }, { "glide", 25 }, { "flangerOn", 1 }, { "flangerRate", 0.18f },
            { "flangerDepth", 0.5f }, { "flangerFeedback", 0.45f }, { "flangerMix", 0.2f }, { "fmAmount", 0.0f }, { "grit", 0.1f }, { "octave", -2 },
            { "breathCutoff", 0.15f } },
          0, {} },
        { "Machine Code",   // a random LFO on sixteenths: computer chatter
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.6f }, { "osc3Semis", 0 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 300 }, { "resonance", 0.55f }, { "drive", 0.55f }, { "keyTrack", 0.3f },
            { "lfoOn", 1 }, { "lfoShape", 5 }, { "lfoSync", 7 }, { "lfoToCutoff", 0.55f }, { "fmRatio", 2 }, { "ampAttack", 2 }, { "ampDecay", 200 },
            { "ampSustain", 1 }, { "ampRelease", 60 }, { "glideMode", 1 }, { "poly", 0 }, { "glide", 25 }, { "flangerOn", 1 }, { "flangerRate", 0.18f },
            { "flangerDepth", 0.5f }, { "flangerFeedback", 0.45f }, { "flangerMix", 0.2f }, { "fmAmount", 0.0f }, { "grit", 0.15f }, { "octave", -2 },
            { "breathCutoff", 0.15f } },
          0, {} },
        { "Vowel Wobble",   // FM into the vowel filter, the mouth opening on each beat
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.6f }, { "osc3Semis", 0 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "filterOn", 1 }, { "filterType", 5 }, { "cutoff", 750 }, { "resonance", 0.6f }, { "drive", 0.55f }, { "keyTrack", 0.3f }, { "lfoOn", 1 },
            { "lfoShape", 0 }, { "lfoSync", 4 }, { "lfoToCutoff", 0.45f }, { "fmRatio", 2 }, { "ampAttack", 2 }, { "ampDecay", 200 },
            { "ampSustain", 1 }, { "ampRelease", 60 }, { "glideMode", 1 }, { "poly", 0 }, { "glide", 25 }, { "flangerOn", 1 }, { "flangerRate", 0.18f },
            { "flangerDepth", 0.5f }, { "flangerFeedback", 0.45f }, { "flangerMix", 0.2f }, { "fmAmount", 0.3f }, { "grit", 0.2f }, { "octave", -2 },
            { "breathCutoff", 0.15f } },
          0, {} },
        { "FM Talk",   // heavier FM, the mouth moving in eighths
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.6f }, { "osc3Semis", 0 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "filterOn", 1 }, { "filterType", 5 }, { "cutoff", 900 }, { "resonance", 0.5f }, { "drive", 0.55f }, { "keyTrack", 0.3f }, { "lfoOn", 1 },
            { "lfoShape", 1 }, { "lfoSync", 5 }, { "lfoToCutoff", 0.4f }, { "fmRatio", 2 }, { "ampAttack", 2 }, { "ampDecay", 200 },
            { "ampSustain", 1 }, { "ampRelease", 60 }, { "glideMode", 1 }, { "poly", 0 }, { "glide", 25 }, { "flangerOn", 1 }, { "flangerRate", 0.18f },
            { "flangerDepth", 0.5f }, { "flangerFeedback", 0.45f }, { "flangerMix", 0.2f }, { "fmAmount", 0.5f }, { "grit", 0.3f }, { "octave", -2 },
            { "breathCutoff", 0.15f } },
          0, {} },
        { "FM Growl",   // saw and square with FM through the vowel filter, grit on: play short notes to stutter it
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.6f }, { "osc3Semis", 0 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "fmAmount", 0.45f }, { "fmRatio", 2 }, { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoSync", 5 }, { "lfoToFm", 0.3f }, { "lfoToCutoff", 0.4f },
            { "filterOn", 1 }, { "filterType", 5 }, { "cutoff", 700 }, { "resonance", 0.6f }, { "drive", 0.5f }, { "keyTrack", 0.2f },
            { "grit", 0.6f }, { "ampAttack", 1 }, { "ampDecay", 200 }, { "ampSustain", 1 }, { "ampRelease", 35 }, { "flangerOn", 1 },
            { "flangerRate", 0.22f }, { "flangerDepth", 0.6f }, { "flangerFeedback", 0.7f }, { "flangerMix", 0.3f }, { "octave", -2 },
            { "breathCutoff", 0.15f } },
          0, {} },
        { "FM Wobble",   // two sines; the LFO wobbles the FM amount
          { { "osc2On", 1 }, { "osc2Wave", 0 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 0 }, { "osc3Level", 0.5f }, { "osc3Semis", -12 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "fmAmount", 0.12f }, { "fmRatio", 1 }, { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoSync", 4 }, { "lfoToFm", 0.6f }, { "filterOn", 1 },
            { "filterType", 1 }, { "cutoff", 2600 }, { "resonance", 0.2f }, { "keyTrack", 0.3f }, { "grit", 0.15f }, { "ampAttack", 3 },
            { "ampDecay", 200 }, { "ampSustain", 1 }, { "ampRelease", 70 }, { "glideMode", 1 }, { "poly", 0 }, { "glide", 30 }, { "flangerOn", 1 },
            { "flangerRate", 0.15f }, { "flangerDepth", 0.4f }, { "flangerFeedback", 0.3f }, { "flangerMix", 0.2f }, { "octave", -1 } },
          0, {} },
        { "FM Bell",   // a metallic bell from the Growl at 3.5 : 1
          { { "osc2On", 1 }, { "osc2Wave", 0 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 0 }, { "osc3Level", 0.3f }, { "osc3Semis", 12 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "fmAmount", 0.55f }, { "fmRatio", 3.5f }, { "ampAttack", 1 }, { "ampDecay", 520 }, { "ampSustain", 0.0f }, { "ampRelease", 420 },
            { "delayOn", 1 }, { "delayTime", 409.1f }, { "delayFeedback", 0.4f }, { "delayMix", 0.25f }, { "reverb", 0.3f }, { "octave", 1 } },
          0, {} },
        { "FM Keys",   // an electric-piano-like FM tone
          { { "osc2On", 1 }, { "osc2Wave", 0 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 0 }, { "osc3Level", 0.2f }, { "osc3Semis", 12 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "fmAmount", 0.3f }, { "fmRatio", 1 }, { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoRate", 4.5f }, { "lfoToAmp", 0.15f }, { "ampAttack", 2 },
            { "ampDecay", 700 }, { "ampSustain", 0.2f }, { "ampRelease", 300 }, { "reverb", 0.35f }, { "delayOn", 1 }, { "delayTime", 409.1f },
            { "delayFeedback", 0.3f }, { "delayMix", 0.18f }, { "octave", 0 } },
          0, {} },
        { "FM Brass",   // a brassy FM lead
          { { "osc2On", 1 }, { "osc2Wave", 0 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 2 }, { "osc3Level", 0.45f }, { "osc3Semis", 0 }, { "osc3Detune", 7.0f }, { "osc3Spread", 0.0f },
            { "fmAmount", 0.5f }, { "fmRatio", 1 }, { "grit", 0.25f }, { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 1500 },
            { "resonance", 0.2f }, { "keyTrack", 0.5f }, { "fltEnvAmount", 0.4f }, { "fltAttack", 40 }, { "fltDecay", 300 }, { "fltSustain", 0.6f },
            { "ampAttack", 12 }, { "ampDecay", 300 }, { "ampSustain", 0.9f }, { "ampRelease", 120 }, { "glideMode", 1 }, { "poly", 0 }, { "glide", 25 },
            { "reverb", 0.25f }, { "delayOn", 1 }, { "delayTime", 409.1f }, { "delayFeedback", 0.25f }, { "delayMix", 0.14f }, { "octave", 0 },
            { "breathCutoff", 0.3f } },
          0, {} },
        { "FM Lead",   // a bright, glassy FM lead
          { { "osc2On", 1 }, { "osc2Wave", 0 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.2f }, { "osc3Semis", 12 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "fmAmount", 0.75f }, { "fmRatio", 2 }, { "lfoOn", 1 }, { "lfoShape", 1 }, { "lfoSync", 3 }, { "lfoToFm", 0.2f }, { "ampAttack", 2 },
            { "ampDecay", 250 }, { "ampSustain", 0.7f }, { "ampRelease", 100 }, { "delayOn", 1 }, { "delayTime", 409.1f }, { "delayFeedback", 0.3f },
            { "delayMix", 0.2f }, { "reverb", 0.2f }, { "octave", 0 } },
          0, {} },
        { "Robot Talk Lead",   // a talking band-pass lead with glide, flanger and echo
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.6f }, { "osc3Semis", 0 }, { "osc3Detune", 6.0f }, { "osc3Spread", 0.0f },
            { "filterOn", 1 }, { "filterType", 2 }, { "cutoff", 900 }, { "resonance", 0.55f }, { "keyTrack", 0.6f }, { "drive", 0.35f },
            { "fltEnvAmount", 0.25f }, { "fltAttack", 30 }, { "fltDecay", 250 }, { "fltSustain", 0.4f }, { "lfoOn", 1 }, { "lfoShape", 1 },
            { "lfoSync", 3 }, { "lfoToCutoff", 0.18f }, { "ampAttack", 3 }, { "ampDecay", 300 }, { "ampSustain", 0.8f }, { "ampRelease", 90 },
            { "glideMode", 1 }, { "poly", 0 }, { "glide", 35 }, { "flangerOn", 1 }, { "flangerRate", 0.2f }, { "flangerDepth", 0.4f }, { "flangerFeedback", 0.3f },
            { "flangerMix", 0.2f }, { "delayOn", 1 }, { "delayTime", 409.1f }, { "delayFeedback", 0.28f }, { "delayMix", 0.16f }, { "reverb", 0.18f },
            { "octave", 0 }, { "breathCutoff", 0.2f } },
          0, {} },
        { "French House Bass",   // a funky filtered pluck bass
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.5f }, { "osc3Semis", -12 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 330 }, { "resonance", 0.35f }, { "drive", 0.5f }, { "keyTrack", 0.4f },
            { "fltEnvAmount", 0.42f }, { "fltAttack", 1 }, { "fltDecay", 180 }, { "fltSustain", 0.22f }, { "ampAttack", 1 }, { "ampDecay", 300 },
            { "ampSustain", 0.7f }, { "ampRelease", 60 }, { "glideMode", 1 }, { "poly", 0 }, { "glide", 25 }, { "octave", -2 }, { "breathCutoff", 0.25f } },
          0, {} },
        { "Sine Wobble",   // a low sine whose volume wobbles on quarter notes
          { { "osc2On", 1 }, { "osc2Wave", 0 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 0 }, { "osc3Level", 0.3f }, { "osc3Semis", 12 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoSync", 4 }, { "lfoToAmp", 0.85f }, { "lfoToPitch", 0.02f }, { "ampAttack", 8 },
            { "ampDecay", 200 }, { "ampSustain", 1 }, { "ampRelease", 120 }, { "glideMode", 1 }, { "poly", 0 }, { "glide", 40 }, { "octave", -2 } },
          0, {} },
        { "Yoi Talk Bass",   // a band-pass bass that says yoi with its filter envelope
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.7f }, { "osc3Semis", 0 }, { "osc3Detune", 8.0f }, { "osc3Spread", 0.0f },
            { "filterOn", 1 }, { "filterType", 2 }, { "cutoff", 330 }, { "resonance", 0.68f }, { "drive", 0.55f }, { "keyTrack", 0.35f },
            { "fltEnvAmount", 0.45f }, { "fltAttack", 90 }, { "fltDecay", 260 }, { "fltSustain", 0.25f }, { "ampAttack", 2 }, { "ampDecay", 250 },
            { "ampSustain", 0.85f }, { "ampRelease", 70 }, { "glideMode", 1 }, { "poly", 0 }, { "glide", 60 }, { "flangerOn", 1 }, { "flangerRate", 0.3f },
            { "flangerDepth", 0.55f }, { "flangerFeedback", 0.6f }, { "flangerMix", 0.25f }, { "octave", -2 }, { "breathCutoff", 0.15f } },
          0, {} },
        { "Metal Screech",   // a narrow pulse through a ringing band-pass and a heavy flanger
          { { "osc2On", 1 }, { "osc2Wave", 3 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 2 }, { "osc3Level", 0.5f }, { "osc3Semis", 12 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "pulseWidth", 0.2f }, { "filterOn", 1 }, { "filterType", 2 }, { "cutoff", 1700 }, { "resonance", 0.78f }, { "drive", 0.4f },
            { "keyTrack", 0.4f }, { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoSync", 4 }, { "lfoToPw", 0.6f }, { "lfoToCutoff", 0.22f },
            { "ampAttack", 1 }, { "ampDecay", 200 }, { "ampSustain", 0.9f }, { "ampRelease", 50 }, { "glideMode", 1 }, { "poly", 0 }, { "glide", 90 },
            { "flangerOn", 1 }, { "flangerRate", 0.4f }, { "flangerDepth", 0.8f }, { "flangerFeedback", 0.88f }, { "flangerMix", 0.5f },
            { "octave", -1 }, { "breathCutoff", 0.1f } },
          0, {} },
        { "Laser Zap",   // every note dives in pitch: pew
          { { "osc2On", 1 }, { "osc2Wave", 3 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 0 }, { "osc3Level", 0.7f }, { "osc3Semis", 0 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 3200 }, { "resonance", 0.3f }, { "keyTrack", 0.3f }, { "lfoOn", 1 }, { "lfoShape", 2 },
            { "lfoSync", 0 }, { "lfoRate", 7 }, { "lfoRetrigger", 1 }, { "lfoToPitch", 0.6f }, { "ampAttack", 1 }, { "ampDecay", 120 },
            { "ampSustain", 0.5f }, { "ampRelease", 40 }, { "delayOn", 1 }, { "delayTime", 272.7f }, { "delayFeedback", 0.3f }, { "delayMix", 0.2f },
            { "octave", 0 } },
          0, {} },
        { "Gated Reese",   // three detuned saws chopped by a square LFO
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 12.5f }, { "osc2Spread", 25.0f },
            { "osc3On", 1 }, { "osc3Wave", 2 }, { "osc3Level", 0.8f }, { "osc3Semis", -12 }, { "osc3Detune", -18.0f }, { "osc3Spread", 0.0f },
            { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 420 }, { "resonance", 0.5f }, { "drive", 0.45f }, { "keyTrack", 0.3f }, { "lfoOn", 1 },
            { "lfoShape", 4 }, { "lfoSync", 5 }, { "lfoToAmp", 1.0f }, { "lfoToCutoff", 0.3f }, { "ampAttack", 6 }, { "ampDecay", 300 },
            { "ampSustain", 1 }, { "ampRelease", 90 }, { "flangerOn", 1 }, { "flangerRate", 0.12f }, { "flangerDepth", 0.7f },
            { "flangerFeedback", 0.6f }, { "flangerMix", 0.4f }, { "octave", -2 }, { "breathCutoff", 0.15f } },
          0, {} },
        { "String Section",   // three detuned saws with a slow bow attack
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 4.5f }, { "osc2Spread", 9.0f },
            { "osc3On", 1 }, { "osc3Wave", 2 }, { "osc3Level", 0.9f }, { "osc3Semis", -12 }, { "osc3Detune", -9.0f }, { "osc3Spread", 0.0f },
            { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 2200 }, { "resonance", 0.1f }, { "keyTrack", 0.4f }, { "fltEnvAmount", 0.15f },
            { "fltAttack", 300 }, { "fltDecay", 900 }, { "fltSustain", 0.7f }, { "ampAttack", 220 }, { "ampDecay", 900 }, { "ampSustain", 0.9f },
            { "ampRelease", 700 }, { "flangerOn", 1 }, { "flangerRate", 0.1f }, { "flangerDepth", 0.8f }, { "flangerFeedback", 0.2f },
            { "flangerMix", 0.45f }, { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoRate", 5.2f }, { "lfoToPitch", 0.01f }, { "reverb", 0.35f },
            { "octave", 0 }, { "breathCutoff", 0.25f } },
          0, {} },
        { "Staccato Strings",   // short bowed stabs
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 4.5f }, { "osc2Spread", 9.0f },
            { "osc3On", 1 }, { "osc3Wave", 2 }, { "osc3Level", 0.9f }, { "osc3Semis", -12 }, { "osc3Detune", -9.0f }, { "osc3Spread", 0.0f },
            { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 2200 }, { "resonance", 0.1f }, { "keyTrack", 0.4f }, { "fltEnvAmount", 0.4f },
            { "fltAttack", 1 }, { "fltDecay", 100 }, { "fltSustain", 0.0f }, { "ampAttack", 4 }, { "ampDecay", 110 }, { "ampSustain", 0.0f },
            { "ampRelease", 50 }, { "flangerOn", 1 }, { "flangerRate", 0.1f }, { "flangerDepth", 0.8f }, { "flangerFeedback", 0.2f },
            { "flangerMix", 0.3f }, { "lfoOn", 0 }, { "lfoShape", 0 }, { "lfoRate", 5.2f }, { "lfoToPitch", 0.01f }, { "reverb", 0.2f },
            { "octave", 0 }, { "breathCutoff", 0.2f } },
          0, {} },
        { "Brass Stab",   // a filtered saw brass with a swell
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 3.5f }, { "osc2Spread", 7.0f },
            { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.35f }, { "osc3Semis", -12 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "pulseWidth", 0.35f }, { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 700 }, { "resonance", 0.2f }, { "drive", 0.3f },
            { "keyTrack", 0.5f }, { "fltEnvAmount", 0.55f }, { "fltAttack", 70 }, { "fltDecay", 350 }, { "fltSustain", 0.45f }, { "ampAttack", 22 },
            { "ampDecay", 300 }, { "ampSustain", 0.85f }, { "ampRelease", 160 }, { "glideMode", 1 }, { "poly", 0 }, { "glide", 20 }, { "reverb", 0.3f },
            { "octave", 0 }, { "breathCutoff", 0.3f } },
          0, {} },
        { "Timpani",   // a pitched drum hit with a short fall
          { { "osc2On", 1 }, { "osc2Wave", 0 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 1 }, { "osc3Level", 0.25f }, { "osc3Semis", 12 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "noiseLevel", 0.06f }, { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 900 }, { "resonance", 0.1f }, { "keyTrack", 0.5f },
            { "ampAttack", 1 }, { "ampDecay", 900 }, { "ampSustain", 0 }, { "ampRelease", 250 }, { "glideMode", 2 }, { "poly", 0 }, { "glide", 70 },
            { "reverb", 0.35f }, { "octave", -2 } },
          0, {} },
        { "Harp",   // a plucked triangle with echo
          { { "osc2On", 1 }, { "osc2Wave", 1 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 0 }, { "osc3Level", 0.35f }, { "osc3Semis", 12 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "ampAttack", 1 }, { "ampDecay", 380 }, { "ampSustain", 0 }, { "ampRelease", 300 }, { "delayOn", 1 }, { "delayTime", 409.1f },
            { "delayFeedback", 0.4f }, { "delayMix", 0.3f }, { "reverb", 0.4f }, { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 3500 },
            { "resonance", 0.1f }, { "keyTrack", 0.5f }, { "octave", 0 }, { "breathCutoff", 0.2f } },
          0, {} },
        { "8-Bit Chip",   // a thin pulse with pulse-width warble
          { { "osc2On", 1 }, { "osc2Wave", 3 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.35f }, { "osc3Semis", 12 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "pulseWidth", 0.25f }, { "lfoOn", 1 }, { "lfoShape", 1 }, { "lfoSync", 0 }, { "lfoRate", 5.0f }, { "lfoToPw", 0.5f }, { "filterOn", 0 },
            { "ampAttack", 1 }, { "ampDecay", 90 }, { "ampSustain", 0.4f }, { "ampRelease", 30 }, { "reverb", 0.05f }, { "octave", 0 } },
          0, {} },
        { "Console 16",   // a 16-bit-console style arp tone
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 1 }, { "osc3Level", 0.4f }, { "osc3Semis", 12 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 5200 }, { "resonance", 0.2f }, { "ampAttack", 2 }, { "ampDecay", 300 },
            { "ampSustain", 0.4f }, { "ampRelease", 120 }, { "delayOn", 1 }, { "delayTime", 409.1f }, { "delayFeedback", 0.35f },
            { "delayMix", 0.25f }, { "reverb", 0.2f }, { "octave", 0 }, { "breathCutoff", 0.2f } },
          0, {} },
        { "Noise Riser",   // filtered noise: sweep the cutoff up for a riser
          { { "osc2On", 0 }, { "osc3On", 0 }, { "noiseLevel", 1 }, { "filterOn", 1 }, { "filterType", 3 }, { "cutoff", 150 }, { "resonance", 0.35f },
            { "keyTrack", 0 }, { "ampAttack", 300 }, { "ampDecay", 100 }, { "ampSustain", 1 }, { "ampRelease", 200 }, { "reverb", 0.3f },
            { "flangerOn", 1 }, { "flangerRate", 0.25f }, { "flangerDepth", 0.8f }, { "flangerFeedback", 0.6f }, { "flangerMix", 0.35f },
            { "octave", 0 }, { "breathCutoff", 0.0f } },
          0, {} },
        { "Beep",   // a tiny blip with echo
          { { "osc2On", 1 }, { "osc2Wave", 0 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.25f }, { "osc3Semis", 12 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "ampAttack", 1 }, { "ampDecay", 70 }, { "ampSustain", 0.0f }, { "ampRelease", 40 }, { "delayOn", 1 }, { "delayTime", 409.1f },
            { "delayFeedback", 0.35f }, { "delayMix", 0.3f }, { "reverb", 0.15f }, { "octave", 1 } },
          0, {} },
        { "Glass Bell",   // sines an octave and a twelfth apart
          { { "osc2On", 1 }, { "osc2Wave", 0 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 1 }, { "osc3Level", 0.5f }, { "osc3Semis", 12 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "ampAttack", 1 }, { "ampDecay", 450 }, { "ampSustain", 0.08f }, { "ampRelease", 350 }, { "delayOn", 1 }, { "delayTime", 409.1f },
            { "delayFeedback", 0.35f }, { "delayMix", 0.22f }, { "reverb", 0.35f }, { "octave", 0 } },
          0, {} },
        { "Sub Wobble",   // a sine sub whose LFO wobbles volume and filter on quarter notes
          { { "osc2On", 1 }, { "osc2Wave", 0 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 1 }, { "osc3Level", 0.3f }, { "osc3Semis", 0 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 160 }, { "resonance", 0.15f }, { "drive", 0.05f }, { "keyTrack", 0.5f },
            { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoSync", 4 }, { "lfoToAmp", 0.65f }, { "lfoToCutoff", 0.5f }, { "ampAttack", 4 },
            { "ampDecay", 200 }, { "ampSustain", 1 }, { "ampRelease", 60 }, { "glideMode", 1 }, { "poly", 0 }, { "glide", 30 }, { "octave", -3 },
            { "breathCutoff", 0.0f } },
          0, {} },

        // ---- the angels in FM mode (operators A/B on oscillator 2, C/D on oscillator 3) ----
        { "FM Piano",   // the tongue's wavetable: a house piano, a tine on the right angel; play harder for a brighter attack
          { { "osc1On", 1 }, { "osc1Table", 3 }, { "osc1Position", 0 }, { "osc1Sweep", 0.277f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 1 }, { "osc3Level", 0.5f }, { "osc3Detune", 5 }, { "lfoOn", 1 }, { "lfoShape", 0 },
            { "lfoRate", 4.6f }, { "lfoToAmp", 0.12f }, { "reverb", 0.3f }, { "octave", 0 }, { "fltAttack", 1 }, { "fltDecay", 500 },
            { "fltSustain", 0.15f }, { "fltRelease", 180 }, { "osc3Wave", 1 }, { "osc3Semis", 12 }, { "ampAttack", 2 }, { "ampDecay", 900 },
            { "ampSustain", 0.2f }, { "ampRelease", 180 } },
          0, {} },

        { "FM House Bass",   // a round, punchy FM-style bass (the tongue's wavetable and a sine)
          { { "osc1On", 1 }, { "osc1Table", 3 }, { "osc1Position", 0.043f }, { "osc1Sweep", 0.489f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 1 }, { "osc3Wave", 0 }, { "osc3Level", 0.6f }, { "osc3Semis", 0 }, { "filterOn", 1 },
            { "filterType", 1 }, { "cutoff", 900 }, { "resonance", 0.1f }, { "breathCutoff", 0 }, { "keyTrack", 0.3f }, { "glideMode", 1 },
            { "poly", 0 }, { "glide", 30 }, { "octave", -2 }, { "ampAttack", 3 }, { "ampDecay", 500 }, { "ampSustain", 0.5f }, { "ampRelease", 90 } },
          0, {} },

        { "FM Wind Lead",   // made for breath: blowing harder brightens it ; vibrato fades in
          { { "osc1On", 1 }, { "osc1Table", 3 }, { "osc1Position", 0.308f }, { "osc1Voices", 1 }, { "osc1Spread", 12 }, { "osc1Level", 1 },
            { "osc2On", 0 }, { "osc3On", 1 }, { "osc3Level", 0.3f }, { "osc3Semis", 12 }, { "noiseLevel", 0.025f }, { "lfoOn", 1 },
            { "lfoShape", 0 }, { "lfoRate", 5.3f }, { "lfoToPitch", 0.012f }, { "lfoDelay", 350 }, { "filterOn", 1 }, { "filterType", 1 },
            { "cutoff", 1800 }, { "resonance", 0.1f }, { "breathCutoff", 0.35f }, { "keyTrack", 0.5f }, { "ampAttack", 20 }, { "ampDecay", 300 },
            { "ampSustain", 1 }, { "ampRelease", 180 }, { "glideMode", 1 }, { "poly", 0 }, { "glide", 45 }, { "reverb", 0.32f }, { "delayOn", 1 },
            { "delayTime", 368.9f }, { "delayFeedback", 0.3f }, { "delayMix", 0.14f }, { "breathSmooth", 3 }, { "octave", 1 }, { "osc3Wave", 0 } },
          0, {} },

        { "FM Strings",   // a bright, saw-like wavetable and a detuned angel, slow bow, delayed vibrato
          { { "osc1On", 1 }, { "osc1Table", 3 }, { "osc1Position", 0.265f }, { "osc1Sweep", 0.113f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc1Detune", -8 }, { "osc2On", 0 }, { "osc3On", 1 }, { "osc3Level", 1 }, { "osc3Detune", 9 }, { "lfoOn", 1 },
            { "lfoShape", 0 }, { "lfoRate", 5 }, { "lfoToPitch", 0.008f }, { "lfoDelay", 450 }, { "filterOn", 1 }, { "filterType", 1 },
            { "cutoff", 2600 }, { "resonance", 0.1f }, { "breathCutoff", 0 }, { "keyTrack", 0.4f }, { "ampAttack", 200 }, { "ampDecay", 600 },
            { "ampSustain", 1 }, { "ampRelease", 700 }, { "reverb", 0.4f }, { "octave", 0 }, { "osc3Wave", 1 } },
          0, {} },

        { "FM Chime",   // a bell from the Glass wavetable, ringing out
          { { "osc1On", 1 }, { "osc1Table", 8 }, { "osc1Position", 0 }, { "osc1Sweep", 0.515f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 1 }, { "osc3Level", 0.3f }, { "osc3Semis", 12 }, { "reverb", 0.4f }, { "delayOn", 1 },
            { "delayTime", 368.9f }, { "delayFeedback", 0.42f }, { "delayMix", 0.28f }, { "octave", 1 }, { "fltAttack", 1 }, { "fltDecay", 900 },
            { "fltSustain", 0 }, { "fltRelease", 600 }, { "osc3Wave", 1 }, { "ampAttack", 1 }, { "ampDecay", 1600 }, { "ampSustain", 0 },
            { "ampRelease", 900 } },
          0, {} },

        { "FM Ukulele",   // a short pluck: a bright edge that dies in a blink
          { { "osc1On", 1 }, { "osc1Table", 2 }, { "osc1Position", 0.021f }, { "osc1Sweep", 0.499f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 1 }, { "osc3Level", 0.35f }, { "osc3Semis", 12 }, { "filterOn", 1 },
            { "filterType", 1 }, { "cutoff", 5200 }, { "resonance", 0.12f }, { "breathCutoff", 0 }, { "keyTrack", 0.4f }, { "reverb", 0.22f },
            { "octave", 1 }, { "osc3Wave", 1 }, { "ampAttack", 1 }, { "ampDecay", 520 }, { "ampSustain", 0 }, { "ampRelease", 160 } },
          0, {} },

        // ---- new drawn waves (FactoryWaves.h) and FM percussion ----
        { "House Organ",   // drawn drawbar waves: 8 ft + harmonics on the left angel, a 4 ft wave on the right; rotary wobble
          { { "osc2On", 1 }, { "osc2Wave", 4 }, { "osc2Level", 1.0f }, { "osc3On", 1 }, { "osc3Wave", 4 }, { "osc3Level", 0.45f }, { "osc3Semis", 0 },
            { "noiseLevel", 0.015f }, { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 6500 }, { "resonance", 0.1f }, { "breathCutoff", 0 },
            { "keyTrack", 0.2f }, { "ampAttack", 1.5f }, { "ampDecay", 180 }, { "ampSustain", 0.75f }, { "ampRelease", 70 }, { "lfoOn", 1 },
            { "lfoShape", 0 }, { "lfoRate", 6.4f }, { "lfoToPitch", 0.004f }, { "lfoToAmp", 0.08f }, { "flangerOn", 1 }, { "flangerRate", 0.9f },
            { "flangerDepth", 0.35f }, { "flangerFeedback", 0.1f }, { "flangerMix", 0.25f }, { "reverb", 0.18f }, { "octave", 0 } },
          3, {}, 5 },

        { "Gospel Organ",   // a rounder drawn organ wave, slower rotary
          { { "osc2On", 1 }, { "osc2Wave", 4 }, { "osc2Level", 1.0f }, { "osc3On", 1 }, { "osc3Wave", 4 }, { "osc3Level", 0.45f }, { "osc3Semis", 0 },
            { "noiseLevel", 0.015f }, { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 6500 }, { "resonance", 0.1f }, { "breathCutoff", 0 },
            { "keyTrack", 0.2f }, { "ampAttack", 1.5f }, { "ampDecay", 180 }, { "ampSustain", 0.75f }, { "ampRelease", 70 }, { "lfoOn", 1 },
            { "lfoShape", 0 }, { "lfoRate", 5.0f }, { "lfoToPitch", 0.004f }, { "lfoToAmp", 0.08f }, { "flangerOn", 1 }, { "flangerRate", 0.6f },
            { "flangerDepth", 0.35f }, { "flangerFeedback", 0.1f }, { "flangerMix", 0.25f }, { "reverb", 0.18f }, { "octave", 0 } },
          4, {}, 4 },

        { "Reese Bass",   // two wide-spread saws through a slowly breathing ladder filter; slides on overlapping notes
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Spread", 28 }, { "osc3On", 1 }, { "osc3Wave", 2 }, { "osc3Level", 0.8f },
            { "osc3Semis", 0 }, { "osc3Spread", 20 }, { "osc3Detune", -6 }, { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 520 },
            { "resonance", 0.25f }, { "drive", 0.5f }, { "keyTrack", 0.4f }, { "breathCutoff", 0 }, { "fltEnvAmount", 0.2f }, { "fltDecay", 300 },
            { "fltSustain", 0.6f }, { "lfoOn", 1 }, { "lfoShape", 1 }, { "lfoSync", 2 }, { "lfoToCutoff", 0.22f }, { "grit", 0.2f },
            { "ampAttack", 4 }, { "ampDecay", 300 }, { "ampSustain", 1 }, { "ampRelease", 80 }, { "glideMode", 1 }, { "poly", 0 }, { "glide", 55 },
            { "flangerOn", 1 }, { "flangerRate", 0.15f }, { "flangerDepth", 0.6f }, { "flangerFeedback", 0.5f }, { "flangerMix", 0.3f },
            { "octave", -1 } },
          0, {}, 0 },

        { "Sharkfin Pluck",   // a drawn sharkfin wave with a glass wave an octave up, plucked, with echo
          { { "osc2On", 1 }, { "osc2Wave", 4 }, { "osc2Level", 1.0f }, { "osc3On", 1 }, { "osc3Wave", 4 }, { "osc3Semis", 12 }, { "osc3Level", 0.35f },
            { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 2400 }, { "resonance", 0.3f }, { "keyTrack", 0.5f }, { "breathCutoff", 0 },
            { "fltEnvAmount", 0.4f }, { "fltDecay", 180 }, { "fltSustain", 0.2f }, { "ampAttack", 1 }, { "ampDecay", 260 }, { "ampSustain", 0.3f },
            { "ampRelease", 120 }, { "delayOn", 1 }, { "delayTime", 362.9f }, { "delayFeedback", 0.35f }, { "delayMix", 0.22f }, { "reverb", 0.25f },
            { "glideMode", 1 }, { "poly", 0 }, { "glide", 20 }, { "octave", 0 } },
          6, {}, 10 },

        { "Stair Step",   // a stepped, bit-reduced sine: an 8-bit-ish lead
          { { "osc2On", 1 }, { "osc2Wave", 4 }, { "osc2Level", 1.0f }, { "osc3On", 1 }, { "osc3Wave", 4 }, { "osc3Semis", 12 }, { "osc3Level", 0.25f },
            { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 6000 }, { "resonance", 0.3f }, { "keyTrack", 0.5f }, { "breathCutoff", 0 },
            { "fltEnvAmount", 0.1f }, { "fltDecay", 180 }, { "fltSustain", 0.2f }, { "ampAttack", 1 }, { "ampDecay", 600 }, { "ampSustain", 0.7f },
            { "ampRelease", 120 }, { "delayOn", 1 }, { "delayTime", 362.9f }, { "delayFeedback", 0.35f }, { "delayMix", 0.22f }, { "reverb", 0.25f },
            { "glideMode", 1 }, { "poly", 0 }, { "glide", 20 }, { "octave", 0 } },
          7, {}, 7 },

        { "Formant Pad",   // a drawn "ah" formant wave, slow and wide
          { { "osc2On", 1 }, { "osc2Wave", 4 }, { "osc2Level", 1.0f }, { "osc3On", 1 }, { "osc3Wave", 4 }, { "osc3Level", 0.45f }, { "osc3Semis", 0 },
            { "noiseLevel", 0.015f }, { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 6500 }, { "resonance", 0.1f }, { "breathCutoff", 0 },
            { "keyTrack", 0.2f }, { "ampAttack", 400 }, { "ampDecay", 800 }, { "ampSustain", 0.9f }, { "ampRelease", 900 }, { "lfoOn", 1 },
            { "lfoShape", 0 }, { "lfoRate", 0.3f }, { "lfoToPitch", 0.004f }, { "lfoToAmp", 0.05f }, { "flangerOn", 1 }, { "flangerRate", 0.9f },
            { "flangerDepth", 0.35f }, { "flangerFeedback", 0.1f }, { "flangerMix", 0.35f }, { "reverb", 0.4f }, { "osc2Spread", 14 }, { "octave", 0 } },
          9, {}, 9 },

        { "Bounce Pluck",   // a drawn decaying-burst wave: rubbery plucks
          { { "osc2On", 1 }, { "osc2Wave", 4 }, { "osc2Level", 1.0f }, { "osc3On", 1 }, { "osc3Wave", 4 }, { "osc3Semis", 12 }, { "osc3Level", 0.35f },
            { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 3500 }, { "resonance", 0.3f }, { "keyTrack", 0.5f }, { "breathCutoff", 0 },
            { "fltEnvAmount", 0.4f }, { "fltDecay", 180 }, { "fltSustain", 0.2f }, { "ampAttack", 1 }, { "ampDecay", 200 }, { "ampSustain", 0.1f },
            { "ampRelease", 120 }, { "delayOn", 1 }, { "delayTime", 362.9f }, { "delayFeedback", 0.35f }, { "delayMix", 0.22f }, { "reverb", 0.25f },
            { "glideMode", 1 }, { "poly", 0 }, { "glide", 20 }, { "octave", 0 } },
          11, {}, 8 },

        { "Hollow Pulse Bass",   // a drawn hollow pulse wave as a bass
          { { "osc2On", 1 }, { "osc2Wave", 4 }, { "osc2Level", 1.0f }, { "osc2Spread", 6 }, { "osc3On", 1 }, { "osc3Wave", 4 }, { "osc3Level", 0.8f },
            { "osc3Semis", 0 }, { "osc3Spread", 0 }, { "osc3Detune", -6 }, { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 900 },
            { "resonance", 0.25f }, { "drive", 0.5f }, { "keyTrack", 0.4f }, { "breathCutoff", 0 }, { "fltEnvAmount", 0.2f }, { "fltDecay", 300 },
            { "fltSustain", 0.6f }, { "lfoOn", 1 }, { "lfoShape", 1 }, { "lfoSync", 2 }, { "lfoToCutoff", 0.0f }, { "grit", 0.1f }, { "ampAttack", 4 },
            { "ampDecay", 300 }, { "ampSustain", 1 }, { "ampRelease", 80 }, { "glideMode", 1 }, { "poly", 0 }, { "glide", 55 }, { "flangerOn", 1 },
            { "flangerRate", 0.15f }, { "flangerDepth", 0.6f }, { "flangerFeedback", 0.5f }, { "flangerMix", 0.3f }, { "octave", -1 } },
          12, {}, 8 },

        { "FM Hat",   // a metallic Glass wavetable and noise: a closed hi-hat
          { { "osc1On", 1 }, { "osc1Table", 8 }, { "osc1Position", 0 }, { "osc1Sweep", 1 }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 0 }, { "filterOn", 1 }, { "filterType", 3 }, { "cutoff", 6000 }, { "resonance", 0.1f },
            { "keyTrack", 0 }, { "breathCutoff", 0 }, { "octave", 0 }, { "ampAttack", 0.5f }, { "ampDecay", 60 }, { "ampSustain", 0 },
            { "ampRelease", 30 } },
          0, {}, 0 },

        { "FM Snare",   // a wavetable body plus noise: a snare
          { { "osc1On", 1 }, { "osc1Table", 8 }, { "osc1Position", 0 }, { "osc1Sweep", 0.625f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 0.8f }, { "osc2On", 0 }, { "osc3On", 1 }, { "osc3Level", 1 }, { "reverb", 0.15f }, { "octave", 0 }, { "fltAttack", 0.5f },
            { "fltDecay", 60 }, { "fltSustain", 0 }, { "fltRelease", 40 }, { "osc3Wave", 1 }, { "ampAttack", 0.5f }, { "ampDecay", 200 },
            { "ampSustain", 0 }, { "ampRelease", 50 } },
          0, {}, 0 },

        // ---- world instruments, hand drums, horns and popular synths ----
        { "Gamelan Bonang",   // bronze kettle gongs: inharmonic FM (1 : 1.414) with a slow beat between the two angels (ombak)
          { { "osc1On", 1 }, { "osc1Table", 8 }, { "osc1Position", 0 }, { "osc1Sweep", 0.554f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 1 }, { "osc3Level", 0.8f }, { "osc3Detune", 9 }, { "reverb", 0.35f }, { "octave", 1 },
            { "fltAttack", 0.5f }, { "fltDecay", 600 }, { "fltSustain", 0 }, { "fltRelease", 400 }, { "osc3Wave", 1 }, { "ampAttack", 1 },
            { "ampDecay", 2000 }, { "ampSustain", 0 }, { "ampRelease", 900 } },
          0, {} },

        { "Gamelan Gong",   // a big hanging gong: low, inharmonic, very long, with a slow throb
          { { "osc1On", 1 }, { "osc1Table", 8 }, { "osc1Position", 0 }, { "osc1Sweep", 0.49f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 1 }, { "osc3Level", 0.7f }, { "osc3Detune", 5 }, { "lfoOn", 1 }, { "lfoShape", 0 },
            { "lfoRate", 2.6f }, { "lfoToAmp", 0.25f }, { "reverb", 0.4f }, { "octave", -1 }, { "fltAttack", 2 }, { "fltDecay", 2500 },
            { "fltSustain", 0 }, { "fltRelease", 2000 }, { "osc3Wave", 1 }, { "osc3Semis", -12 }, { "ampAttack", 4 }, { "ampDecay", 6000 },
            { "ampSustain", 0 }, { "ampRelease", 3000 } },
          0, {} },

        { "Gamelan Saron",   // a bright metal-bar xylophone: hard mallet, short ring
          { { "osc1On", 1 }, { "osc1Table", 8 }, { "osc1Position", 0 }, { "osc1Sweep", 0.704f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 0 }, { "osc3Level", 0.6f }, { "reverb", 0.3f }, { "octave", 1 }, { "fltAttack", 0.5f },
            { "fltDecay", 120 }, { "fltSustain", 0 }, { "fltRelease", 100 }, { "ampAttack", 0.5f }, { "ampDecay", 1000 }, { "ampSustain", 0 },
            { "ampRelease", 500 } },
          0, {} },

        { "Sitar",   // a buzzing plucked string: a bright wavetable and a band-pass "jawari" sweep, sympathetic strings an octave up, meend slides
          { { "osc1On", 1 }, { "osc1Table", 3 }, { "osc1Position", 0.043f }, { "osc1Sweep", 0.389f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 1 }, { "osc3Level", 0.5f }, { "filterOn", 1 }, { "filterType", 2 }, { "cutoff", 1900 },
            { "resonance", 0.55f }, { "keyTrack", 0.6f }, { "breathCutoff", 0.2f }, { "fltEnvAmount", 0.35f }, { "fltAttack", 1 },
            { "fltDecay", 500 }, { "fltSustain", 0.3f }, { "grit", 0.15f }, { "glideMode", 1 }, { "poly", 0 }, { "glide", 180 }, { "lfoOn", 1 },
            { "lfoShape", 0 }, { "lfoRate", 5.5f }, { "lfoToPitch", 0.01f }, { "lfoDelay", 600 }, { "reverb", 0.3f }, { "octave", 0 },
            { "osc3Wave", 0 }, { "osc3Semis", 12 }, { "ampAttack", 0.5f }, { "ampDecay", 2400 }, { "ampSustain", 0.03f }, { "ampRelease", 600 }, { "gain", 3 } },
          0, {} },

        { "Koto",   // a plucked Japanese zither: bright pick, quick decay, a little bend
          { { "osc1On", 1 }, { "osc1Table", 2 }, { "osc1Position", 0 }, { "osc1Sweep", 0.625f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 0 }, { "osc3Level", 0.6f }, { "glideMode", 1 }, { "poly", 0 }, { "glide", 90 },
            { "reverb", 0.3f }, { "octave", 0 }, { "fltAttack", 0.5f }, { "fltDecay", 90 }, { "fltSustain", 0 }, { "fltRelease", 80 },
            { "ampAttack", 0.5f }, { "ampDecay", 1200 }, { "ampSustain", 0 }, { "ampRelease", 400 } },
          0, {} },

        { "Kalimba",   // a thumb piano: soft tine with a woody knock
          { { "osc1On", 1 }, { "osc1Table", 8 }, { "osc1Position", 0 }, { "osc1Sweep", 0.49f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 0 }, { "osc3Level", 0.6f }, { "reverb", 0.35f }, { "delayOn", 1 },
            { "delayTime", 312.5f }, { "delayFeedback", 0.25f }, { "delayMix", 0.15f }, { "octave", 1 }, { "fltAttack", 0.5f }, { "fltDecay", 40 },
            { "fltSustain", 0 }, { "fltRelease", 40 }, { "ampAttack", 0.5f }, { "ampDecay", 900 }, { "ampSustain", 0 }, { "ampRelease", 500 } },
          0, {} },

        { "Steel Drum",   // a Caribbean pan: two pitched bodies a fifth and an octave apart
          { { "osc1On", 1 }, { "osc1Table", 6 }, { "osc1Position", 0 }, { "osc1Sweep", 0.21f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 1 }, { "osc3Level", 0.6f }, { "reverb", 0.3f }, { "octave", 1 }, { "fltAttack", 0.5f },
            { "fltDecay", 200 }, { "fltSustain", 0 }, { "fltRelease", 150 }, { "osc3Wave", 1 }, { "osc3Semis", 19 }, { "ampAttack", 0.5f },
            { "ampDecay", 1000 }, { "ampSustain", 0 }, { "ampRelease", 400 } },
          0, {} },

        { "Tabla",   // a tuned hand drum: ringing pitch with a bright stroke; play two notes legato for the bayan swoop
          { { "osc1On", 1 }, { "osc1Table", 8 }, { "osc1Position", 0 }, { "osc1Sweep", 0.554f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 1 }, { "osc3Level", 0.5f }, { "glideMode", 1 }, { "poly", 0 }, { "glide", 140 },
            { "reverb", 0.2f }, { "octave", 0 }, { "fltAttack", 0.5f }, { "fltDecay", 60 }, { "fltSustain", 0 }, { "fltRelease", 40 },
            { "osc3Wave", 1 }, { "ampAttack", 0.5f }, { "ampDecay", 500 }, { "ampSustain", 0 }, { "ampRelease", 200 } },
          0, {} },

        { "Conga",   // a conga: a round open tone with a slap on top
          { { "osc1On", 1 }, { "osc1Table", 8 }, { "osc1Position", 0 }, { "osc1Sweep", 0.625f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 0 }, { "osc3Level", 0.6f }, { "noiseLevel", 0.08f }, { "reverb", 0.15f },
            { "octave", -1 }, { "fltAttack", 0.5f }, { "fltDecay", 25 }, { "fltSustain", 0 }, { "fltRelease", 20 }, { "ampAttack", 0.5f },
            { "ampDecay", 300 }, { "ampSustain", 0 }, { "ampRelease", 120 } },
          0, {} },

        { "Djembe",   // a djembe: deep bass tone and a cracking slap (play high notes for slaps)
          { { "osc1On", 1 }, { "osc1Table", 8 }, { "osc1Position", 0 }, { "osc1Sweep", 0.764f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 0 }, { "osc3Level", 0.6f }, { "noiseLevel", 0.15f }, { "reverb", 0.15f },
            { "octave", -1 }, { "fltAttack", 0.5f }, { "fltDecay", 20 }, { "fltSustain", 0 }, { "fltRelease", 20 }, { "ampAttack", 0.5f },
            { "ampDecay", 240 }, { "ampSustain", 0 }, { "ampRelease", 100 } },
          0, {} },

        { "Frame Drum",   // a large frame drum: low thump with a skin buzz
          { { "osc1On", 1 }, { "osc1Table", 8 }, { "osc1Position", 0 }, { "osc1Sweep", 0.49f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 0 }, { "osc3Level", 0.6f }, { "noiseLevel", 0.05f }, { "glideMode", 2 }, { "poly", 0 },
            { "glide", 60 }, { "reverb", 0.25f }, { "octave", -2 }, { "fltAttack", 0.5f }, { "fltDecay", 80 }, { "fltSustain", 0 },
            { "fltRelease", 60 }, { "ampAttack", 0.5f }, { "ampDecay", 550 }, { "ampSustain", 0 }, { "ampRelease", 200 } },
          0, {} },

        { "Brass Section",   // a bright FM brass section; blow harder for more bite
          { { "osc1On", 1 }, { "osc1Table", 3 }, { "osc1Position", 0.437f }, { "osc1Voices", 1 }, { "osc1Spread", 12 }, { "osc1Level", 1 },
            { "osc2On", 0 }, { "osc3On", 1 }, { "osc3Level", 0.8f }, { "osc3Detune", 8 }, { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoRate", 5 },
            { "lfoToPitch", 0.006f }, { "lfoDelay", 300 }, { "glideMode", 1 }, { "poly", 0 }, { "glide", 25 }, { "reverb", 0.25f }, { "delayOn", 1 },
            { "delayTime", 312.5f }, { "delayFeedback", 0.2f }, { "delayMix", 0.1f }, { "octave", 0 }, { "osc3Wave", 1 } },
          0, {} },

        { "French Horn",   // a round, distant horn: gentle modulator, slow swell
          { { "osc1On", 1 }, { "osc1Table", 3 }, { "osc1Position", 0.202f }, { "osc1Voices", 1 }, { "osc1Spread", 12 }, { "osc1Level", 1 },
            { "osc2On", 0 }, { "osc3On", 1 }, { "osc3Level", 0.6f }, { "osc3Detune", 6 }, { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoRate", 5 },
            { "lfoToPitch", 0.006f }, { "lfoDelay", 300 }, { "glideMode", 1 }, { "poly", 0 }, { "glide", 40 }, { "reverb", 0.4f }, { "delayOn", 1 },
            { "delayTime", 312.5f }, { "delayFeedback", 0.2f }, { "delayMix", 0.1f }, { "octave", -1 }, { "osc3Wave", 0 } },
          0, {} },

        { "Saxophone",   // a breathy alto sax: FM reed with feedback, the Vowel filter following breath
          { { "osc1On", 1 }, { "osc1Table", 3 }, { "osc1Position", 0.506f }, { "osc1Voices", 1 }, { "osc1Spread", 12 }, { "osc1Level", 1 },
            { "osc2On", 0 }, { "osc3On", 0 }, { "osc3Level", 0.6f }, { "noiseLevel", 0.05f }, { "filterOn", 1 }, { "filterType", 5 },
            { "cutoff", 700 }, { "resonance", 0.4f }, { "keyTrack", 0.5f }, { "breathCutoff", 0.45f }, { "grit", 0.15f }, { "lfoOn", 1 },
            { "lfoShape", 0 }, { "lfoRate", 5.2f }, { "lfoToPitch", 0.01f }, { "lfoDelay", 300 }, { "glideMode", 1 }, { "poly", 0 }, { "glide", 40 },
            { "ampAttack", 20 }, { "ampSustain", 1 }, { "ampRelease", 120 }, { "reverb", 0.25f }, { "octave", 0 } },
          0, {} },

        { "Trombone",   // a slidey trombone: long glide between legato notes
          { { "osc1On", 1 }, { "osc1Table", 3 }, { "osc1Position", 0.325f }, { "osc1Voices", 1 }, { "osc1Spread", 12 }, { "osc1Level", 1 },
            { "osc2On", 0 }, { "osc3On", 1 }, { "osc3Level", 0.6f }, { "osc3Detune", 6 }, { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoRate", 5 },
            { "lfoToPitch", 0.006f }, { "lfoDelay", 300 }, { "glideMode", 1 }, { "poly", 0 }, { "glide", 160 }, { "reverb", 0.25f },
            { "delayOn", 1 }, { "delayTime", 312.5f }, { "delayFeedback", 0.2f }, { "delayMix", 0.1f }, { "octave", -1 }, { "osc3Wave", 1 } },
          0, {} },

        { "Juno Pad",   // a warm 80s polysynth pad: spread saws, slow filter, chorus-like flanger
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Spread", 18 }, { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.5f }, { "osc3Spread", 10 },
            { "pulseWidth", 0.4f }, { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 1800 }, { "resonance", 0.15f }, { "keyTrack", 0.4f },
            { "breathCutoff", 0.2f }, { "lfoOn", 1 }, { "lfoShape", 1 }, { "lfoRate", 0.6f }, { "lfoToPw", 0.4f }, { "ampAttack", 350 },
            { "ampDecay", 800 }, { "ampSustain", 0.9f }, { "ampRelease", 800 }, { "flangerOn", 1 }, { "flangerRate", 0.5f }, { "flangerDepth", 0.5f },
            { "flangerFeedback", 0.1f }, { "flangerMix", 0.45f }, { "reverb", 0.35f }, { "octave", 0 } },
          0, {} },

        { "Hoover",   // the 90s rave hoover: detuned saws diving in pitch, through a resonant filter
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Spread", 40 }, { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Semis", -12 }, { "osc3Level", 0.7f },
            { "osc3Spread", 20 }, { "pulseWidth", 0.2f }, { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 2200 }, { "resonance", 0.3f },
            { "drive", 0.4f }, { "keyTrack", 0.3f }, { "breathCutoff", 0.2f }, { "glideMode", 2 }, { "poly", 0 }, { "glide", 180 }, { "lfoOn", 1 }, { "lfoShape", 3 },
            { "lfoRate", 6.5f }, { "lfoToPw", 0.5f }, { "ampAttack", 8 }, { "ampRelease", 200 }, { "flangerOn", 1 }, { "flangerRate", 0.3f },
            { "flangerDepth", 0.8f }, { "flangerFeedback", 0.6f }, { "flangerMix", 0.5f }, { "reverb", 0.2f }, { "octave", 0 } },
          0, {} },

        { "Acid 303",   // squelchy acid bass: a resonant ladder snapping shut; slide by overlapping notes
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc3On", 0 }, { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 260 }, { "resonance", 0.82f },
            { "drive", 0.5f }, { "keyTrack", 0.3f }, { "breathCutoff", 0.35f }, { "fltEnvAmount", 0.6f }, { "fltAttack", 1 }, { "fltDecay", 180 },
            { "fltSustain", 0.0f }, { "ampAttack", 1 }, { "ampDecay", 300 }, { "ampSustain", 0.8f }, { "ampRelease", 40 }, { "glideMode", 1 }, { "poly", 0 },
            { "glide", 60 }, { "grit", 0.2f }, { "delayOn", 1 }, { "delayTime", 312.5f }, { "delayFeedback", 0.3f }, { "delayMix", 0.15f },
            { "octave", -1 } },
          0, {} },

        { "Moog Lead",   // a fat mono lead: saw and square through the ladder, glide on slurs
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.6f }, { "osc3Detune", 7 }, { "filterOn", 1 },
            { "filterType", 0 }, { "cutoff", 900 }, { "resonance", 0.35f }, { "drive", 0.45f }, { "keyTrack", 0.5f }, { "breathCutoff", 0.45f },
            { "fltEnvAmount", 0.3f }, { "fltDecay", 400 }, { "fltSustain", 0.5f }, { "glideMode", 1 }, { "poly", 0 }, { "glide", 70 }, { "lfoOn", 1 },
            { "lfoShape", 0 }, { "lfoRate", 5.5f }, { "lfoToPitch", 0.01f }, { "lfoDelay", 400 }, { "ampAttack", 3 }, { "ampRelease", 120 },
            { "delayOn", 1 }, { "delayTime", 312.5f }, { "delayFeedback", 0.25f }, { "delayMix", 0.12f }, { "octave", 0 } },
          0, {} },

        { "DX7 E.Piano",   // the classic 80s FM electric piano: a soft body and a bell-like tine that fades fast
          { { "osc1On", 1 }, { "osc1Table", 3 }, { "osc1Position", 0 }, { "osc1Sweep", 0.246f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 1 }, { "osc3Level", 0.6f }, { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoRate", 4.8f },
            { "lfoToAmp", 0.15f }, { "flangerOn", 1 }, { "flangerRate", 0.4f }, { "flangerDepth", 0.3f }, { "flangerFeedback", 0 },
            { "flangerMix", 0.3f }, { "reverb", 0.25f }, { "octave", 0 }, { "fltAttack", 0.5f }, { "fltDecay", 1200 }, { "fltSustain", 0.1f },
            { "fltRelease", 400 }, { "osc3Wave", 1 }, { "ampAttack", 0.5f }, { "ampDecay", 2600 }, { "ampSustain", 0.01f }, { "ampRelease", 500 } },
          0, {} },

        { "Supersaw Lead",   // the modern EDM supersaw: wide, bright, an octave stacked
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Spread", 22 }, { "osc3On", 1 }, { "osc3Wave", 2 }, { "osc3Level", 0.8f },
            { "osc3Spread", 14 }, { "osc3Semis", 12 }, { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 7000 }, { "resonance", 0.12f },
            { "keyTrack", 0.3f }, { "breathCutoff", 0.2f }, { "fltEnvAmount", 0.15f }, { "fltDecay", 400 }, { "fltSustain", 0.7f }, { "ampAttack", 3 },
            { "ampDecay", 300 }, { "ampSustain", 0.9f }, { "ampRelease", 200 }, { "reverb", 0.3f }, { "flangerOn", 0 }, { "octave", 0 } },
          0, {} },

        { "Future Pluck",   // a modern pluck with a dotted-eighth echo
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Spread", 10 }, { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Semis", 12 }, { "osc3Level", 0.4f },
            { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 900 }, { "resonance", 0.3f }, { "keyTrack", 0.5f }, { "breathCutoff", 0.2f },
            { "fltEnvAmount", 0.6f }, { "fltAttack", 1 }, { "fltDecay", 170 }, { "fltSustain", 0.0f }, { "ampAttack", 1 }, { "ampDecay", 320 },
            { "ampSustain", 0.0f }, { "ampRelease", 160 }, { "delayOn", 1 }, { "delayTime", 312.5f }, { "delayFeedback", 0.35f },
            { "delayMix", 0.22f }, { "reverb", 0.28f }, { "octave", 0 } },
          0, {} },

        { "Trap 808",   // a gliding 808: a sine with grit; overlap notes to slide
          { { "osc2On", 1 }, { "osc2Wave", 0 }, { "osc2Level", 1.0f }, { "osc3On", 1 }, { "osc3Wave", 1 }, { "osc3Level", 0.15f }, { "grit", 0.35f },
            { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 1400 }, { "resonance", 0.1f }, { "keyTrack", 0.2f }, { "breathCutoff", 0 },
            { "ampAttack", 1 }, { "ampDecay", 1400 }, { "ampSustain", 0.55f }, { "ampRelease", 220 }, { "glideMode", 1 }, { "poly", 0 }, { "glide", 90 },
            { "octave", -1 } },
          0, {} },

        { "PWM Strings",   // string-machine strings: two pulses with their widths swept by the LFO
          { { "osc2On", 1 }, { "osc2Wave", 3 }, { "osc2Spread", 12 }, { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Semis", 12 }, { "osc3Level", 0.5f },
            { "pulseWidth", 0.5f }, { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 3200 }, { "resonance", 0.1f }, { "keyTrack", 0.4f },
            { "breathCutoff", 0.25f }, { "lfoOn", 1 }, { "lfoShape", 1 }, { "lfoRate", 0.8f }, { "lfoToPw", 0.8f }, { "ampAttack", 250 },
            { "ampDecay", 600 }, { "ampSustain", 0.9f }, { "ampRelease", 600 }, { "flangerOn", 1 }, { "flangerRate", 0.3f }, { "flangerDepth", 0.6f },
            { "flangerFeedback", 0.2f }, { "flangerMix", 0.4f }, { "reverb", 0.35f }, { "octave", 0 } },
          0, {} },

        // ---- 100 more: basses, leads, keys, pads, plucked strings, winds, brass, drums, bells and classic synths ----
        { "Rubber Bass",   // a bouncy square bass with a quick filter snap
          { { "osc2On", 1 }, { "osc2Wave", 3 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 0 }, { "osc3Semis", -12 }, { "osc3Level", 0.7f },
            { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 300 }, { "resonance", 0.45f }, { "keyTrack", 0.3f }, { "breathCutoff", 0.2f },
            { "drive", 0.3f }, { "fltEnvAmount", 0.5f }, { "fltAttack", 1 }, { "fltDecay", 140 }, { "fltSustain", 0 }, { "ampAttack", 1 },
            { "ampDecay", 300 }, { "ampSustain", 0.6f }, { "ampRelease", 60 }, { "glideMode", 1 }, { "poly", 0 }, { "glide", 30 }, { "octave", -1 } },
          0, {} },

        { "Wobble Sub",   // a sub wobble locked to 1/8 notes
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 0 }, { "osc3Semis", -12 }, { "osc3Level", 0.9f },
            { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 220 }, { "resonance", 0.5f }, { "keyTrack", 0.2f }, { "breathCutoff", 0 },
            { "drive", 0.4f }, { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoRate", 2 }, { "lfoSync", 5 }, { "lfoDelay", 0 }, { "lfoRetrigger", 0 },
            { "lfoToCutoff", 0.45f }, { "ampAttack", 2 }, { "ampDecay", 300 }, { "ampSustain", 1 }, { "ampRelease", 120 }, { "grit", 0.25f },
            { "octave", -1 } },
          0, {} },

        { "Neuro Bass",   // a neurofunk bass: FM feedback, grit and a notch sweeping on the beat
          { { "osc1On", 1 }, { "osc1Table", 3 }, { "osc1Position", 0.375f }, { "osc1Sweep", 0.25f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 1 }, { "osc3Level", 0.7f }, { "filterOn", 1 }, { "filterType", 4 }, { "cutoff", 900 },
            { "resonance", 0.6f }, { "keyTrack", 0.3f }, { "breathCutoff", 0.2f }, { "drive", 0 }, { "lfoOn", 1 }, { "lfoShape", 1 },
            { "lfoRate", 2 }, { "lfoSync", 4 }, { "lfoDelay", 0 }, { "lfoRetrigger", 0 }, { "lfoToCutoff", 0.5f }, { "grit", 0.55f },
            { "octave", -1 }, { "osc3Wave", 1 }, { "osc3Semis", -12 }, { "ampAttack", 1 }, { "ampDecay", 400 }, { "ampSustain", 0.8f },
            { "ampRelease", 80 } },
          0, {} },

        { "Funk Slap Bass",   // a slap bass: a bright FM pop on each note
          { { "osc1On", 1 }, { "osc1Table", 3 }, { "osc1Position", 0 }, { "osc1Sweep", 0.654f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 0 }, { "osc3Level", 0.6f }, { "octave", -1 }, { "fltAttack", 0.5f }, { "fltDecay", 80 },
            { "fltSustain", 0.05f }, { "fltRelease", 60 }, { "ampAttack", 0.5f }, { "ampDecay", 600 }, { "ampSustain", 0.09f },
            { "ampRelease", 100 } },
          0, {} },

        { "Fretless",   // a singing fretless bass: triangle and sine, slides between legato notes
          { { "osc2On", 1 }, { "osc2Wave", 1 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 0 }, { "osc3Semis", 0 }, { "osc3Level", 0.5f },
            { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 700 }, { "resonance", 0.2f }, { "keyTrack", 0.4f }, { "breathCutoff", 0.4f },
            { "drive", 0 }, { "ampAttack", 10 }, { "ampDecay", 500 }, { "ampSustain", 0.8f }, { "ampRelease", 150 }, { "lfoOn", 1 },
            { "lfoShape", 0 }, { "lfoRate", 5 }, { "lfoSync", 0 }, { "lfoDelay", 400 }, { "lfoRetrigger", 0 }, { "lfoToPitch", 0.008f },
            { "glideMode", 1 }, { "poly", 0 }, { "glide", 120 }, { "octave", -1 } },
          0, {} },

        { "Synth Pop Bass",   // an 80s octave-jumping bass: saw and square, short and punchy
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Semis", -12 }, { "osc3Level", 0.6f },
            { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 600 }, { "resonance", 0.3f }, { "keyTrack", 0.4f }, { "breathCutoff", 0.2f },
            { "drive", 0 }, { "fltEnvAmount", 0.4f }, { "fltAttack", 1 }, { "fltDecay", 120 }, { "fltSustain", 0 }, { "ampAttack", 1 },
            { "ampDecay", 180 }, { "ampSustain", 0.4f }, { "ampRelease", 40 }, { "octave", -1 } },
          0, {} },

        { "Donk Bass",   // the hard-house "donk": a hollow FM thunk
          { { "osc1On", 1 }, { "osc1Table", 8 }, { "osc1Position", 0 }, { "osc1Sweep", 0.79f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 0 }, { "osc3Level", 0.6f }, { "grit", 0.2f }, { "octave", -1 }, { "fltAttack", 0.5f },
            { "fltDecay", 60 }, { "fltSustain", 0 }, { "fltRelease", 40 }, { "ampAttack", 0.5f }, { "ampDecay", 230 }, { "ampSustain", 0 },
            { "ampRelease", 60 } },
          0, {} },

        { "Deep Reese",   // the slow trap reese: a spread saw over a sub, the ladder breathing in 1/2 notes
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 0 }, { "osc3Semis", -12 }, { "osc3Level", 0.9f },
            { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 260 }, { "resonance", 0.2f }, { "keyTrack", 0.2f }, { "breathCutoff", 0 },
            { "drive", 0.35f }, { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoRate", 1 }, { "lfoSync", 3 }, { "lfoDelay", 0 }, { "lfoRetrigger", 0 },
            { "lfoToCutoff", 0.18f }, { "ampAttack", 8 }, { "ampDecay", 400 }, { "ampSustain", 1 }, { "ampRelease", 200 }, { "osc2Spread", 14 },
            { "grit", 0.2f }, { "glideMode", 1 }, { "poly", 0 }, { "glide", 60 }, { "octave", -1 } },
          0, {} },

        { "Garage Bass",   // a UK garage organ-bass: a drawbar wave with a short body
          { { "osc2On", 1 }, { "osc2Wave", 4 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 0 }, { "osc3Semis", -12 }, { "osc3Level", 0.5f },
            { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 1200 }, { "resonance", 0.2f }, { "keyTrack", 0.4f }, { "breathCutoff", 0.3f },
            { "drive", 0 }, { "ampAttack", 1 }, { "ampDecay", 250 }, { "ampSustain", 0.5f }, { "ampRelease", 60 }, { "octave", -1 } },
          1, {} },

        { "Drill Slide",   // a UK drill 808: sliding on every note, with a growl
          { { "osc2On", 1 }, { "osc2Wave", 0 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 1 }, { "osc3Semis", 0 }, { "osc3Level", 0.2f },
            { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 1600 }, { "resonance", 0.1f }, { "keyTrack", 0.2f }, { "breathCutoff", 0 },
            { "drive", 0 }, { "ampAttack", 1 }, { "ampDecay", 1500 }, { "ampSustain", 0.6f }, { "ampRelease", 250 }, { "grit", 0.45f },
            { "glideMode", 2 }, { "poly", 0 }, { "glide", 130 }, { "octave", -1 } },
          0, {} },

        { "Deep Vocal Synth",   // a deep "ooh-aah" voice: saw and sub through the Vowel filter; breath opens the mouth
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Semis", -12 }, { "osc3Level", 0.6f },
            { "filterOn", 1 }, { "filterType", 5 }, { "cutoff", 600 }, { "resonance", 0.68f }, { "keyTrack", 0 }, { "breathCutoff", 0.5f },
            { "drive", 0.3f }, { "ampAttack", 60 }, { "ampDecay", 300 }, { "ampSustain", 1 }, { "ampRelease", 260 }, { "lfoOn", 1 },
            { "lfoShape", 0 }, { "lfoRate", 4.8f }, { "lfoSync", 0 }, { "lfoDelay", 450 }, { "lfoRetrigger", 0 }, { "lfoToPitch", 0.014f },
            { "flangerOn", 1 }, { "flangerRate", 0.18f }, { "flangerDepth", 0.4f }, { "flangerFeedback", 0.25f }, { "flangerMix", 0.2f },
            { "delayOn", 1 }, { "delayTime", 375 }, { "delayFeedback", 0.28f }, { "delayMix", 0.14f }, { "reverb", 0.38f }, { "osc2Spread", 5 },
            { "pulseWidth", 0.35f }, { "noiseLevel", 0.04f }, { "glideMode", 1 }, { "poly", 0 }, { "glide", 90 }, { "octave", -1 } },
          0, {} },

        { "Chiptune Square",   // an 8-bit square lead with a fast arpeggio-style vibrato
          { { "osc2On", 1 }, { "osc2Wave", 3 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Semis", 12 }, { "osc3Level", 0.3f },
            { "ampAttack", 1 }, { "ampDecay", 100 }, { "ampSustain", 0.8f }, { "ampRelease", 40 }, { "lfoOn", 1 }, { "lfoShape", 4 },
            { "lfoRate", 12 }, { "lfoSync", 0 }, { "lfoDelay", 150 }, { "lfoRetrigger", 0 }, { "lfoToPitch", 0.02f }, { "pulseWidth", 0.25f },
            { "octave", 1 } },
          0, {} },

        { "Whistle",   // a pure whistled tune: sine, air and a late vibrato
          { { "osc2On", 1 }, { "osc2Wave", 0 }, { "osc2Level", 1 }, { "osc3On", 0 }, { "ampAttack", 30 }, { "ampDecay", 200 }, { "ampSustain", 1 },
            { "ampRelease", 100 }, { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoRate", 5.5f }, { "lfoSync", 0 }, { "lfoDelay", 300 },
            { "lfoRetrigger", 0 }, { "lfoToPitch", 0.012f }, { "noiseLevel", 0.03f }, { "reverb", 0.3f }, { "glideMode", 1 }, { "poly", 0 },
            { "glide", 50 }, { "octave", 1 } },
          0, {} },

        { "Screamer",   // a screaming distorted lead: resonant ladder, lots of grit
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 2 }, { "osc3Semis", 7 }, { "osc3Level", 0.5f },
            { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 1400 }, { "resonance", 0.7f }, { "keyTrack", 0.5f }, { "breathCutoff", 0.5f },
            { "drive", 0.6f }, { "ampAttack", 2 }, { "ampDecay", 300 }, { "ampSustain", 1 }, { "ampRelease", 120 }, { "grit", 0.7f },
            { "glideMode", 1 }, { "poly", 0 }, { "glide", 40 }, { "delayOn", 1 }, { "delayTime", 375 }, { "delayFeedback", 0.2f },
            { "delayMix", 0.1f }, { "octave", 0 } },
          0, {} },

        { "Sync Lead",   // a hard-edged FM lead that sounds like oscillator sync; breath sweeps the edge
          { { "osc1On", 1 }, { "osc1Table", 8 }, { "osc1Position", 0 }, { "osc1Sweep", 0.719f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 0 }, { "osc3Level", 0.6f }, { "ampAttack", 2 }, { "ampDecay", 300 },
            { "ampSustain", 1 }, { "ampRelease", 100 }, { "glideMode", 1 }, { "poly", 0 }, { "glide", 30 }, { "octave", 0 }, { "fltAttack", 2 },
            { "fltDecay", 300 }, { "fltSustain", 0.7f }, { "fltRelease", 100 } },
          0, {} },

        { "G-Funk Whine",   // the West Coast portamento sine lead
          { { "osc2On", 1 }, { "osc2Wave", 0 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 1 }, { "osc3Semis", 12 }, { "osc3Level", 0.15f },
            { "ampAttack", 15 }, { "ampDecay", 200 }, { "ampSustain", 1 }, { "ampRelease", 200 }, { "lfoOn", 1 }, { "lfoShape", 0 },
            { "lfoRate", 5.8f }, { "lfoSync", 0 }, { "lfoDelay", 200 }, { "lfoRetrigger", 0 }, { "lfoToPitch", 0.018f }, { "glideMode", 2 },
            { "poly", 0 }, { "glide", 110 }, { "reverb", 0.25f }, { "octave", 1 } },
          0, {} },

        { "Theremin",   // a theremin: wide vibrato and slow glides
          { { "osc2On", 1 }, { "osc2Wave", 0 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 1 }, { "osc3Semis", 0 }, { "osc3Level", 0.1f },
            { "ampAttack", 120 }, { "ampDecay", 200 }, { "ampSustain", 1 }, { "ampRelease", 300 }, { "lfoOn", 1 }, { "lfoShape", 0 },
            { "lfoRate", 6.2f }, { "lfoSync", 0 }, { "lfoDelay", 100 }, { "lfoRetrigger", 0 }, { "lfoToPitch", 0.03f }, { "glideMode", 2 },
            { "poly", 0 }, { "glide", 250 }, { "reverb", 0.4f }, { "octave", 1 } },
          0, {} },

        { "Trance Lead",   // a bright trance lead: stacked saws an octave apart, long echo
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 2 }, { "osc3Semis", 12 }, { "osc3Level", 0.5f },
            { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 5000 }, { "resonance", 0.15f }, { "keyTrack", 0.4f }, { "breathCutoff", 0.2f },
            { "drive", 0 }, { "ampAttack", 3 }, { "ampDecay", 400 }, { "ampSustain", 0.9f }, { "ampRelease", 300 }, { "delayOn", 1 },
            { "delayTime", 375 }, { "delayFeedback", 0.45f }, { "delayMix", 0.25f }, { "reverb", 0.35f }, { "osc2Spread", 20 }, { "osc3Spread", 15 },
            { "octave", 0 } },
          0, {} },

        { "Talkbox Lead",   // a talkbox: breath moves the mouth from "oo" to "ee"
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Semis", 0 }, { "osc3Level", 0.5f },
            { "filterOn", 1 }, { "filterType", 5 }, { "cutoff", 500 }, { "resonance", 0.6f }, { "keyTrack", 0 }, { "breathCutoff", 0.9f },
            { "drive", 0.2f }, { "ampAttack", 10 }, { "ampDecay", 300 }, { "ampSustain", 1 }, { "ampRelease", 120 }, { "glideMode", 1 },
            { "poly", 0 }, { "glide", 40 }, { "reverb", 0.2f }, { "octave", 0 } },
          0, {} },

        { "Laser Lead",   // a sci-fi lead whose pitch zaps down at the start of every note
          { { "osc2On", 1 }, { "osc2Wave", 3 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 2 }, { "osc3Semis", 0 }, { "osc3Level", 0.4f },
            { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 3000 }, { "resonance", 0.3f }, { "keyTrack", 0.4f }, { "breathCutoff", 0.3f },
            { "drive", 0 }, { "ampAttack", 1 }, { "ampDecay", 300 }, { "ampSustain", 0.8f }, { "ampRelease", 100 }, { "lfoOn", 1 },
            { "lfoShape", 2 }, { "lfoRate", 6 }, { "lfoSync", 0 }, { "lfoDelay", 0 }, { "lfoRetrigger", 1 }, { "lfoToPitch", 0.5f },
            { "delayOn", 1 }, { "delayTime", 375 }, { "delayFeedback", 0.4f }, { "delayMix", 0.2f }, { "octave", 0 } },
          0, {} },

        { "Rhodes Mk1",   // a Rhodes electric piano: warm body, a soft bark when hit hard
          { { "osc1On", 1 }, { "osc1Table", 3 }, { "osc1Position", 0 }, { "osc1Sweep", 0.216f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 1 }, { "osc3Level", 0.5f }, { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoRate", 4.5f },
            { "lfoSync", 0 }, { "lfoDelay", 0 }, { "lfoRetrigger", 0 }, { "lfoToAmp", 0.2f }, { "reverb", 0.25f }, { "octave", 0 },
            { "fltAttack", 0.5f }, { "fltDecay", 900 }, { "fltSustain", 0.1f }, { "fltRelease", 300 }, { "osc3Wave", 1 }, { "ampAttack", 0.5f },
            { "ampDecay", 3000 }, { "ampSustain", 0.022f }, { "ampRelease", 400 } },
          0, {} },

        { "Wurly",   // a Wurlitzer: reedy and a little driven
          { { "osc1On", 1 }, { "osc1Table", 3 }, { "osc1Position", 0 }, { "osc1Sweep", 0.398f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 1 }, { "osc3Level", 0.3f }, { "grit", 0.25f }, { "reverb", 0.2f }, { "octave", 0 },
            { "fltAttack", 0.5f }, { "fltDecay", 400 }, { "fltSustain", 0.2f }, { "fltRelease", 200 }, { "osc3Wave", 0 }, { "osc3Semis", 19 },
            { "ampAttack", 0.5f }, { "ampDecay", 2000 }, { "ampSustain", 0.04f }, { "ampRelease", 300 } },
          0, {} },

        { "Clavinet",   // a funky clavinet: bright, plucky, band-passed
          { { "osc1On", 1 }, { "osc1Table", 2 }, { "osc1Position", 0.085f }, { "osc1Sweep", 0.765f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 0 }, { "osc3Level", 0.6f }, { "filterOn", 1 }, { "filterType", 3 }, { "cutoff", 220 },
            { "resonance", 0.2f }, { "keyTrack", 0 }, { "breathCutoff", 0 }, { "drive", 0 }, { "gain", 0 }, { "octave", 0 }, { "ampAttack", 0.5f },
            { "ampDecay", 500 }, { "ampSustain", 0.01f }, { "ampRelease", 60 } },
          0, {} },

        { "Toy Piano",   // a tinny toy piano: inharmonic and short
          { { "osc1On", 1 }, { "osc1Table", 8 }, { "osc1Position", 0 }, { "osc1Sweep", 0.434f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 0 }, { "osc3Level", 0.6f }, { "reverb", 0.25f }, { "octave", 1 }, { "fltAttack", 0.5f },
            { "fltDecay", 300 }, { "fltSustain", 0 }, { "fltRelease", 200 }, { "ampAttack", 0.5f }, { "ampDecay", 700 }, { "ampSustain", 0 },
            { "ampRelease", 300 } },
          0, {} },

        { "Celesta",   // a celesta: a soft, high bell-piano
          { { "osc1On", 1 }, { "osc1Table", 8 }, { "osc1Position", 0 }, { "osc1Sweep", 0.344f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 1 }, { "osc3Level", 0.6f }, { "reverb", 0.4f }, { "octave", 1 }, { "fltAttack", 0.5f },
            { "fltDecay", 400 }, { "fltSustain", 0 }, { "fltRelease", 300 }, { "osc3Wave", 0 }, { "osc3Semis", 12 }, { "ampAttack", 0.5f },
            { "ampDecay", 1500 }, { "ampSustain", 0 }, { "ampRelease", 600 } },
          0, {} },

        { "Vibraphone",   // a vibraphone with the motor on: tremolo on a ringing bar
          { { "osc1On", 1 }, { "osc1Table", 8 }, { "osc1Position", 0 }, { "osc1Sweep", 0.385f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 0 }, { "osc3Level", 0.6f }, { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoRate", 5.5f },
            { "lfoSync", 0 }, { "lfoDelay", 0 }, { "lfoRetrigger", 0 }, { "lfoToAmp", 0.4f }, { "reverb", 0.35f }, { "octave", 0 },
            { "fltAttack", 0.5f }, { "fltDecay", 200 }, { "fltSustain", 0 }, { "fltRelease", 200 }, { "ampAttack", 0.5f }, { "ampDecay", 4000 },
            { "ampSustain", 0 }, { "ampRelease", 1500 } },
          0, {} },

        { "Marimba",   // a wooden marimba: deep, round and quick
          { { "osc1On", 1 }, { "osc1Table", 8 }, { "osc1Position", 0 }, { "osc1Sweep", 0.49f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 1 }, { "osc3Level", 0.6f }, { "reverb", 0.2f }, { "octave", 0 }, { "fltAttack", 0.5f },
            { "fltDecay", 50 }, { "fltSustain", 0 }, { "fltRelease", 30 }, { "osc3Wave", 0 }, { "osc3Semis", 24 }, { "ampAttack", 0.5f },
            { "ampDecay", 600 }, { "ampSustain", 0 }, { "ampRelease", 200 } },
          0, {} },

        { "Harpsichord",   // a harpsichord: two bright plucked registers, an octave apart
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Semis", 12 }, { "osc3Level", 0.4f },
            { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 3500 }, { "resonance", 0.2f }, { "keyTrack", 0.6f }, { "breathCutoff", 0.2f },
            { "drive", 0 }, { "fltEnvAmount", 0.3f }, { "fltAttack", 1 }, { "fltDecay", 300 }, { "fltSustain", 0 }, { "ampAttack", 0.5f },
            { "ampDecay", 1500 }, { "ampSustain", 0 }, { "ampRelease", 250 }, { "pulseWidth", 0.2f }, { "reverb", 0.25f }, { "octave", 0 } },
          0, {} },

        { "Music Box",   // a wind-up music box: tiny tines and echo
          { { "osc1On", 1 }, { "osc1Table", 8 }, { "osc1Position", 0 }, { "osc1Sweep", 0.385f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 0 }, { "osc3Level", 0.6f }, { "delayOn", 1 }, { "delayTime", 375 },
            { "delayFeedback", 0.3f }, { "delayMix", 0.2f }, { "reverb", 0.4f }, { "octave", 2 }, { "fltAttack", 0.5f }, { "fltDecay", 150 },
            { "fltSustain", 0 }, { "fltRelease", 100 }, { "ampAttack", 0.5f }, { "ampDecay", 1200 }, { "ampSustain", 0 }, { "ampRelease", 900 } },
          0, {} },

        { "Tubular Bells",   // orchestral chimes: clangorous and long
          { { "osc1On", 1 }, { "osc1Table", 8 }, { "osc1Position", 0 }, { "osc1Sweep", 0.49f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 1 }, { "osc3Level", 0.5f }, { "reverb", 0.45f }, { "octave", 0 }, { "fltAttack", 0.5f },
            { "fltDecay", 2000 }, { "fltSustain", 0 }, { "fltRelease", 1500 }, { "osc3Wave", 0 }, { "osc3Semis", 18 }, { "ampAttack", 0.5f },
            { "ampDecay", 6000 }, { "ampSustain", 0 }, { "ampRelease", 3000 } },
          0, {} },

        { "Glass Pad",   // a glassy pad from the Glass wave, slow and shimmering
          { { "osc2On", 1 }, { "osc2Wave", 4 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 4 }, { "osc3Semis", 12 }, { "osc3Level", 0.4f },
            { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 4000 }, { "resonance", 0.1f }, { "keyTrack", 0.3f }, { "breathCutoff", 0.2f },
            { "drive", 0 }, { "ampAttack", 800 }, { "ampDecay", 1000 }, { "ampSustain", 0.9f }, { "ampRelease", 1500 }, { "flangerOn", 1 },
            { "flangerRate", 0.1f }, { "flangerDepth", 0.5f }, { "flangerFeedback", 0.3f }, { "flangerMix", 0.3f }, { "reverb", 0.5f },
            { "osc2Spread", 10 }, { "octave", 0 } },
          10, {} },

        { "Dark Drone",   // a low drone: detuned saws under a slowly moving notch
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 2 }, { "osc3Semis", -12 }, { "osc3Level", 0.8f },
            { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 400 }, { "resonance", 0.3f }, { "keyTrack", 0.1f }, { "breathCutoff", 0.1f },
            { "drive", 0.2f }, { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoRate", 0.07f }, { "lfoSync", 0 }, { "lfoDelay", 0 }, { "lfoRetrigger", 0 },
            { "lfoToCutoff", 0.3f }, { "ampAttack", 2000 }, { "ampDecay", 1000 }, { "ampSustain", 1 }, { "ampRelease", 3000 }, { "osc2Spread", 25 },
            { "osc3Spread", 25 }, { "reverb", 0.5f }, { "octave", -1 } },
          0, {} },

        { "Choir Ooh",   // a synth choir singing "ooh", with slow vibrato
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 2 }, { "osc3Semis", 0 }, { "osc3Level", 0.8f },
            { "filterOn", 1 }, { "filterType", 5 }, { "cutoff", 300 }, { "resonance", 0.55f }, { "keyTrack", 0 }, { "breathCutoff", 0.3f },
            { "drive", 0 }, { "ampAttack", 400 }, { "ampDecay", 600 }, { "ampSustain", 1 }, { "ampRelease", 900 }, { "lfoOn", 1 }, { "lfoShape", 0 },
            { "lfoRate", 4.5f }, { "lfoSync", 0 }, { "lfoDelay", 500 }, { "lfoRetrigger", 0 }, { "lfoToPitch", 0.008f }, { "osc2Spread", 15 },
            { "osc3Spread", 12 }, { "osc3Detune", 8 }, { "reverb", 0.5f }, { "octave", 0 } },
          0, {} },

        { "Evolving Sweep",   // a pad whose filter breathes over two bars
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Semis", 7 }, { "osc3Level", 0.5f },
            { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 600 }, { "resonance", 0.45f }, { "keyTrack", 0.3f }, { "breathCutoff", 0.2f },
            { "drive", 0 }, { "lfoOn", 1 }, { "lfoShape", 1 }, { "lfoRate", 1 }, { "lfoSync", 1 }, { "lfoDelay", 0 }, { "lfoRetrigger", 0 },
            { "lfoToCutoff", 0.6f }, { "ampAttack", 500 }, { "ampDecay", 1000 }, { "ampSustain", 1 }, { "ampRelease", 1500 }, { "osc2Spread", 12 },
            { "reverb", 0.45f }, { "octave", 0 } },
          0, {} },

        { "Ice Field",   // a cold, airy pad: thin pulses and high-passed noise
          { { "osc2On", 1 }, { "osc2Wave", 3 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 1 }, { "osc3Semis", 19 }, { "osc3Level", 0.3f },
            { "filterOn", 1 }, { "filterType", 3 }, { "cutoff", 700 }, { "resonance", 0.3f }, { "keyTrack", 0.3f }, { "breathCutoff", 0.2f },
            { "drive", 0 }, { "ampAttack", 1200 }, { "ampDecay", 800 }, { "ampSustain", 1 }, { "ampRelease", 2000 }, { "lfoOn", 1 },
            { "lfoShape", 0 }, { "lfoRate", 0.3f }, { "lfoSync", 0 }, { "lfoDelay", 0 }, { "lfoRetrigger", 0 }, { "lfoToPw", 0.5f },
            { "noiseLevel", 0.1f }, { "pulseWidth", 0.15f }, { "flangerOn", 1 }, { "flangerRate", 0.07f }, { "flangerDepth", 0.7f },
            { "flangerFeedback", 0.4f }, { "flangerMix", 0.4f }, { "reverb", 0.55f }, { "octave", 1 } },
          0, {} },

        { "Warm Analog",   // a warm, round analogue pad
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 1 }, { "osc3Semis", -12 }, { "osc3Level", 0.5f },
            { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 1100 }, { "resonance", 0.15f }, { "keyTrack", 0.4f }, { "breathCutoff", 0.2f },
            { "drive", 0 }, { "ampAttack", 600 }, { "ampDecay", 800 }, { "ampSustain", 0.9f }, { "ampRelease", 1200 }, { "osc2Spread", 16 },
            { "lfoOn", 1 }, { "lfoShape", 1 }, { "lfoRate", 0.2f }, { "lfoSync", 0 }, { "lfoDelay", 0 }, { "lfoRetrigger", 0 },
            { "lfoToPitch", 0.003f }, { "reverb", 0.4f }, { "octave", 0 } },
          0, {} },

        { "Ghost Pad",   // a haunted whisper: breathy band-passed noise that follows the note
          { { "osc2On", 1 }, { "osc2Wave", 0 }, { "osc2Level", 0.15f }, { "osc3On", 0 }, { "filterOn", 1 }, { "filterType", 2 }, { "cutoff", 800 },
            { "resonance", 0.7f }, { "keyTrack", 1 }, { "breathCutoff", 0.3f }, { "drive", 0 }, { "ampAttack", 900 }, { "ampDecay", 800 },
            { "ampSustain", 1 }, { "ampRelease", 1800 }, { "noiseLevel", 1 }, { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoRate", 0.25f },
            { "lfoSync", 0 }, { "lfoDelay", 0 }, { "lfoRetrigger", 0 }, { "lfoToCutoff", 0.2f }, { "reverb", 0.6f }, { "octave", 0 } },
          0, {} },

        { "Seventies Strings",   // a 70s string ensemble: thick, chorused, a soft attack
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 2 }, { "osc3Semis", 12 }, { "osc3Level", 0.5f },
            { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 2800 }, { "resonance", 0.1f }, { "keyTrack", 0.4f }, { "breathCutoff", 0.2f },
            { "drive", 0 }, { "ampAttack", 300 }, { "ampDecay", 600 }, { "ampSustain", 0.9f }, { "ampRelease", 700 }, { "osc2Spread", 22 },
            { "osc3Spread", 18 }, { "flangerOn", 1 }, { "flangerRate", 0.6f }, { "flangerDepth", 0.6f }, { "flangerFeedback", 0 },
            { "flangerMix", 0.5f }, { "reverb", 0.35f }, { "octave", 0 } },
          0, {} },

        { "Space Pad",   // a slow sci-fi pad with a random filter drift and a long echo
          { { "osc2On", 1 }, { "osc2Wave", 1 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 2 }, { "osc3Semis", 7 }, { "osc3Level", 0.4f },
            { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 1500 }, { "resonance", 0.4f }, { "keyTrack", 0.3f }, { "breathCutoff", 0.2f },
            { "drive", 0 }, { "lfoOn", 1 }, { "lfoShape", 5 }, { "lfoRate", 0.5f }, { "lfoSync", 0 }, { "lfoDelay", 0 }, { "lfoRetrigger", 0 },
            { "lfoToCutoff", 0.35f }, { "ampAttack", 1500 }, { "ampDecay", 1000 }, { "ampSustain", 1 }, { "ampRelease", 2500 }, { "delayOn", 1 },
            { "delayTime", 500 }, { "delayFeedback", 0.55f }, { "delayMix", 0.3f }, { "reverb", 0.6f }, { "octave", 0 } },
          0, {} },

        { "Hollow Pad",   // a hollow, woody pad from the Hollow Pulse wave
          { { "osc2On", 1 }, { "osc2Wave", 4 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 0 }, { "osc3Semis", -12 }, { "osc3Level", 0.4f },
            { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 2200 }, { "resonance", 0.2f }, { "keyTrack", 0.3f }, { "breathCutoff", 0.3f },
            { "drive", 0 }, { "ampAttack", 500 }, { "ampDecay", 700 }, { "ampSustain", 0.9f }, { "ampRelease", 1000 }, { "osc2Spread", 10 },
            { "reverb", 0.45f }, { "octave", 0 } },
          12, {} },

        { "Concert Harp",   // a concert harp: soft pluck, long ring
          { { "osc1On", 1 }, { "osc1Table", 6 }, { "osc1Position", 0 }, { "osc1Sweep", 0.154f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 0 }, { "osc3Level", 0.6f }, { "reverb", 0.4f }, { "octave", 0 }, { "fltAttack", 0.5f },
            { "fltDecay", 300 }, { "fltSustain", 0 }, { "fltRelease", 200 }, { "ampAttack", 0.5f }, { "ampDecay", 2500 }, { "ampSustain", 0 },
            { "ampRelease", 1200 } },
          0, {} },

        { "Pizzicato",   // plucked orchestral strings: short and woody
          { { "osc1On", 1 }, { "osc1Table", 3 }, { "osc1Position", 0 }, { "osc1Sweep", 0.384f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 0 }, { "osc3Level", 0.6f }, { "reverb", 0.35f }, { "octave", 0 }, { "fltAttack", 0.5f },
            { "fltDecay", 60 }, { "fltSustain", 0 }, { "fltRelease", 40 }, { "ampAttack", 0.5f }, { "ampDecay", 260 }, { "ampSustain", 0 },
            { "ampRelease", 120 }, { "gain", 3 } },
          0, {} },

        { "Banjo",   // a banjo: bright twang with a metallic edge
          { { "osc1On", 1 }, { "osc1Table", 8 }, { "osc1Position", 0 }, { "osc1Sweep", 0.625f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 1 }, { "osc3Level", 0.6f }, { "filterOn", 1 }, { "filterType", 3 }, { "cutoff", 250 },
            { "resonance", 0.1f }, { "keyTrack", 0 }, { "breathCutoff", 0 }, { "drive", 0 }, { "octave", 0 }, { "osc3Wave", 0 }, { "osc3Semis", 12 },
            { "ampAttack", 0.5f }, { "ampDecay", 700 }, { "ampSustain", 0 }, { "ampRelease", 200 } },
          0, {} },

        { "Shamisen",   // a shamisen: a snappy pluck with buzz
          { { "osc1On", 1 }, { "osc1Table", 3 }, { "osc1Position", 0 }, { "osc1Sweep", 0.78f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 0 }, { "osc3Level", 0.6f }, { "glideMode", 1 }, { "poly", 0 }, { "glide", 70 },
            { "octave", 0 }, { "fltAttack", 0.5f }, { "fltDecay", 120 }, { "fltSustain", 0 }, { "fltRelease", 80 }, { "ampAttack", 0.5f },
            { "ampDecay", 900 }, { "ampSustain", 0 }, { "ampRelease", 200 } },
          0, {} },

        { "Guzheng",   // a Chinese zither: bright pluck, bends between legato notes, deep vibrato
          { { "osc1On", 1 }, { "osc1Table", 6 }, { "osc1Position", 0 }, { "osc1Sweep", 0.21f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 0 }, { "osc3Level", 0.6f }, { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoRate", 5.5f },
            { "lfoSync", 0 }, { "lfoDelay", 350 }, { "lfoRetrigger", 0 }, { "lfoToPitch", 0.02f }, { "glideMode", 1 }, { "poly", 0 },
            { "glide", 150 }, { "reverb", 0.35f }, { "octave", 0 }, { "fltAttack", 0.5f }, { "fltDecay", 250 }, { "fltSustain", 0 },
            { "fltRelease", 150 }, { "ampAttack", 0.5f }, { "ampDecay", 1800 }, { "ampSustain", 0.003f }, { "ampRelease", 500 } },
          0, {} },

        { "Oud",   // an oud: dark, round, woody
          { { "osc1On", 1 }, { "osc1Table", 3 }, { "osc1Position", 0 }, { "osc1Sweep", 0.486f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 1 }, { "osc3Level", 0.6f }, { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 2200 },
            { "resonance", 0.2f }, { "keyTrack", 0.4f }, { "breathCutoff", 0.2f }, { "drive", 0 }, { "glideMode", 1 }, { "poly", 0 },
            { "glide", 90 }, { "octave", 0 }, { "osc3Wave", 0 }, { "ampAttack", 0.5f }, { "ampDecay", 1200 }, { "ampSustain", 0 },
            { "ampRelease", 300 } },
          0, {} },

        { "Bouzouki",   // a bouzouki: doubled metal strings an octave apart
          { { "osc1On", 1 }, { "osc1Table", 2 }, { "osc1Position", 0 }, { "osc1Sweep", 0.52f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 1 }, { "osc3Level", 0.5f }, { "osc3Detune", 6 }, { "octave", 0 }, { "fltAttack", 0.5f },
            { "fltDecay", 150 }, { "fltSustain", 0 }, { "fltRelease", 100 }, { "osc3Wave", 1 }, { "osc3Semis", 12 }, { "ampAttack", 0.5f },
            { "ampDecay", 1100 }, { "ampSustain", 0 }, { "ampRelease", 300 } },
          0, {} },

        { "Steel Guitar",   // an acoustic steel-string guitar: a bright pick and a body
          { { "osc1On", 1 }, { "osc1Table", 6 }, { "osc1Position", 0 }, { "osc1Sweep", 0.248f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 1 }, { "osc3Level", 0.6f }, { "reverb", 0.25f }, { "octave", 0 }, { "fltAttack", 0.5f },
            { "fltDecay", 200 }, { "fltSustain", 0 }, { "fltRelease", 150 }, { "osc3Wave", 0 }, { "ampAttack", 0.5f }, { "ampDecay", 2000 },
            { "ampSustain", 0 }, { "ampRelease", 400 } },
          0, {} },

        { "Nylon Guitar",   // a classical nylon guitar: soft and warm
          { { "osc1On", 1 }, { "osc1Table", 3 }, { "osc1Position", 0 }, { "osc1Sweep", 0.216f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 0 }, { "osc3Level", 0.6f }, { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 2500 },
            { "resonance", 0.1f }, { "keyTrack", 0.5f }, { "breathCutoff", 0.3f }, { "drive", 0 }, { "reverb", 0.3f }, { "octave", 0 },
            { "ampAttack", 0.5f }, { "ampDecay", 1600 }, { "ampSustain", 0 }, { "ampRelease", 400 } },
          0, {} },

        { "Siren",   // a wailing siren: a square whose pitch rises and falls
          { { "osc2On", 1 }, { "osc2Wave", 3 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Semis", 7 }, { "osc3Level", 0.4f },
            { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 2500 }, { "resonance", 0.2f }, { "keyTrack", 0.4f }, { "breathCutoff", 0.2f },
            { "drive", 0 }, { "ampAttack", 20 }, { "ampDecay", 300 }, { "ampSustain", 1 }, { "ampRelease", 300 }, { "lfoOn", 1 }, { "lfoShape", 1 },
            { "lfoRate", 0.6f }, { "lfoSync", 0 }, { "lfoDelay", 0 }, { "lfoRetrigger", 0 }, { "lfoToPitch", 0.35f }, { "pulseWidth", 0.4f },
            { "reverb", 0.35f }, { "octave", 0 } },
          0, {} },

        { "Shakuhachi",   // a breathy bamboo flute with a chiff
          { { "osc2On", 1 }, { "osc2Wave", 0 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 1 }, { "osc3Semis", 12 }, { "osc3Level", 0.1f },
            { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 1800 }, { "resonance", 0.2f }, { "keyTrack", 0.5f }, { "breathCutoff", 0.6f },
            { "drive", 0 }, { "ampAttack", 60 }, { "ampDecay", 300 }, { "ampSustain", 1 }, { "ampRelease", 200 }, { "noiseLevel", 0.12f },
            { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoRate", 4.5f }, { "lfoSync", 0 }, { "lfoDelay", 500 }, { "lfoRetrigger", 0 },
            { "lfoToPitch", 0.015f }, { "glideMode", 1 }, { "poly", 0 }, { "glide", 80 }, { "reverb", 0.45f }, { "octave", 0 } },
          0, {} },

        { "Pan Flute",   // a pan flute: airy with a soft attack
          { { "osc2On", 1 }, { "osc2Wave", 0 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 0 }, { "osc3Semis", 12 }, { "osc3Level", 0.08f },
            { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 2500 }, { "resonance", 0.1f }, { "keyTrack", 0.5f }, { "breathCutoff", 0.5f },
            { "drive", 0 }, { "ampAttack", 40 }, { "ampDecay", 200 }, { "ampSustain", 1 }, { "ampRelease", 250 }, { "noiseLevel", 0.15f },
            { "reverb", 0.45f }, { "octave", 1 } },
          0, {} },

        { "Bansuri",   // an Indian bamboo flute: warm, with meend glides and delayed vibrato
          { { "osc2On", 1 }, { "osc2Wave", 0 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 1 }, { "osc3Semis", 0 }, { "osc3Level", 0.2f },
            { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 2000 }, { "resonance", 0.1f }, { "keyTrack", 0.5f }, { "breathCutoff", 0.6f },
            { "drive", 0 }, { "ampAttack", 50 }, { "ampDecay", 300 }, { "ampSustain", 1 }, { "ampRelease", 200 }, { "noiseLevel", 0.07f },
            { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoRate", 5 }, { "lfoSync", 0 }, { "lfoDelay", 600 }, { "lfoRetrigger", 0 },
            { "lfoToPitch", 0.012f }, { "glideMode", 1 }, { "poly", 0 }, { "glide", 140 }, { "reverb", 0.4f }, { "octave", 0 } },
          0, {} },

        { "Ocarina",   // an ocarina: a round, pure clay whistle
          { { "osc2On", 1 }, { "osc2Wave", 0 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 1 }, { "osc3Semis", 0 }, { "osc3Level", 0.12f },
            { "ampAttack", 25 }, { "ampDecay", 200 }, { "ampSustain", 1 }, { "ampRelease", 120 }, { "noiseLevel", 0.03f }, { "lfoOn", 1 },
            { "lfoShape", 0 }, { "lfoRate", 5 }, { "lfoSync", 0 }, { "lfoDelay", 400 }, { "lfoRetrigger", 0 }, { "lfoToPitch", 0.007f },
            { "reverb", 0.3f }, { "octave", 1 } },
          0, {} },

        { "Clarinet",   // a clarinet: hollow square tone, breath opens it
          { { "osc2On", 1 }, { "osc2Wave", 3 }, { "osc2Level", 1 }, { "osc3On", 0 }, { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 900 },
            { "resonance", 0.15f }, { "keyTrack", 0.5f }, { "breathCutoff", 0.7f }, { "drive", 0 }, { "ampAttack", 30 }, { "ampDecay", 300 },
            { "ampSustain", 1 }, { "ampRelease", 120 }, { "pulseWidth", 0.5f }, { "noiseLevel", 0.02f }, { "glideMode", 1 }, { "poly", 0 },
            { "glide", 30 }, { "reverb", 0.3f }, { "octave", 0 } },
          0, {} },

        { "Oboe",   // an oboe: nasal and reedy
          { { "osc1On", 1 }, { "osc1Table", 2 }, { "osc1Position", 0.38f }, { "osc1Voices", 1 }, { "osc1Spread", 12 }, { "osc1Level", 1 },
            { "osc2On", 0 }, { "osc3On", 1 }, { "osc3Level", 0.5f }, { "filterOn", 1 }, { "filterType", 2 }, { "cutoff", 1300 },
            { "resonance", 0.3f }, { "keyTrack", 0.6f }, { "breathCutoff", 0.4f }, { "drive", 0 }, { "ampAttack", 30 }, { "ampDecay", 300 },
            { "ampSustain", 1 }, { "ampRelease", 120 }, { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoRate", 5.2f }, { "lfoSync", 0 },
            { "lfoDelay", 400 }, { "lfoRetrigger", 0 }, { "lfoToPitch", 0.008f }, { "octave", 0 }, { "osc3Wave", 1 } },
          0, {} },

        { "Bassoon",   // a bassoon: low, buzzy, a little comic
          { { "osc1On", 1 }, { "osc1Table", 3 }, { "osc1Position", 0.458f }, { "osc1Voices", 1 }, { "osc1Spread", 12 }, { "osc1Level", 1 },
            { "osc2On", 0 }, { "osc3On", 0 }, { "osc3Level", 0.6f }, { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 900 },
            { "resonance", 0.3f }, { "keyTrack", 0.5f }, { "breathCutoff", 0.5f }, { "drive", 0 }, { "ampAttack", 30 }, { "ampDecay", 300 },
            { "ampSustain", 1 }, { "ampRelease", 120 }, { "octave", -1 } },
          0, {} },

        { "Harmonica",   // a blues harmonica: reedy, with a breath-driven wah
          { { "osc2On", 1 }, { "osc2Wave", 3 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 2 }, { "osc3Semis", 0 }, { "osc3Level", 0.4f },
            { "filterOn", 1 }, { "filterType", 2 }, { "cutoff", 1000 }, { "resonance", 0.45f }, { "keyTrack", 0.4f }, { "breathCutoff", 0.8f },
            { "drive", 0 }, { "ampAttack", 20 }, { "ampDecay", 200 }, { "ampSustain", 1 }, { "ampRelease", 100 }, { "pulseWidth", 0.3f },
            { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoRate", 5.5f }, { "lfoSync", 0 }, { "lfoDelay", 300 }, { "lfoRetrigger", 0 },
            { "lfoToAmp", 0.2f }, { "glideMode", 1 }, { "poly", 0 }, { "glide", 60 }, { "reverb", 0.2f }, { "octave", 0 } },
          0, {} },

        { "Accordion",   // an accordion: three detuned reeds
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Semis", 12 }, { "osc3Level", 0.5f },
            { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 2600 }, { "resonance", 0.2f }, { "keyTrack", 0.4f }, { "breathCutoff", 0.4f },
            { "drive", 0 }, { "ampAttack", 30 }, { "ampDecay", 300 }, { "ampSustain", 1 }, { "ampRelease", 120 }, { "osc2Detune", -12 },
            { "osc3Detune", 14 }, { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoRate", 6 }, { "lfoSync", 0 }, { "lfoDelay", 0 }, { "lfoRetrigger", 0 },
            { "lfoToAmp", 0.12f }, { "pulseWidth", 0.4f }, { "octave", 0 } },
          0, {} },

        { "Bagpipe",   // a bagpipe: a nasal chanter over a drone two octaves down
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 2 }, { "osc3Semis", -24 }, { "osc3Level", 0.45f },
            { "filterOn", 1 }, { "filterType", 2 }, { "cutoff", 1500 }, { "resonance", 0.4f }, { "keyTrack", 0.6f }, { "breathCutoff", 0.2f },
            { "drive", 0 }, { "ampAttack", 60 }, { "ampDecay", 300 }, { "ampSustain", 1 }, { "ampRelease", 150 }, { "grit", 0.25f },
            { "osc3Detune", 3 }, { "octave", 0 } },
          0, {} },

        { "Muted Trumpet",   // a harmon-muted trumpet: thin, buzzy and intimate
          { { "osc1On", 1 }, { "osc1Table", 3 }, { "osc1Position", 0.54f }, { "osc1Voices", 1 }, { "osc1Spread", 12 }, { "osc1Level", 1 },
            { "osc2On", 0 }, { "osc3On", 0 }, { "osc3Level", 0.6f }, { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 2200 },
            { "resonance", 0.35f }, { "keyTrack", 0.5f }, { "breathCutoff", 0.4f }, { "drive", 0 }, { "ampAttack", 20 }, { "ampDecay", 300 },
            { "ampSustain", 1 }, { "ampRelease", 100 }, { "gain", -2 }, { "reverb", 0.3f }, { "octave", 0 } },
          0, {} },

        { "Flugelhorn",   // a flugelhorn: mellow and dark
          { { "osc1On", 1 }, { "osc1Table", 3 }, { "osc1Position", 0.188f }, { "osc1Voices", 1 }, { "osc1Spread", 12 }, { "osc1Level", 1 },
            { "osc2On", 0 }, { "osc3On", 0 }, { "osc3Level", 0.6f }, { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 1400 },
            { "resonance", 0.1f }, { "keyTrack", 0.4f }, { "breathCutoff", 0.4f }, { "drive", 0 }, { "ampAttack", 40 }, { "ampDecay", 300 },
            { "ampSustain", 1 }, { "ampRelease", 150 }, { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoRate", 5 }, { "lfoSync", 0 }, { "lfoDelay", 500 },
            { "lfoRetrigger", 0 }, { "lfoToPitch", 0.006f }, { "reverb", 0.35f }, { "octave", 0 } },
          0, {} },

        { "Tuba",   // a tuba: big, low and round
          { { "osc1On", 1 }, { "osc1Table", 3 }, { "osc1Position", 0.294f }, { "osc1Voices", 1 }, { "osc1Spread", 12 }, { "osc1Level", 1 },
            { "osc2On", 0 }, { "osc3On", 0 }, { "osc3Level", 0.6f }, { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 700 },
            { "resonance", 0.1f }, { "keyTrack", 0.4f }, { "breathCutoff", 0.5f }, { "drive", 0 }, { "ampAttack", 40 }, { "ampDecay", 300 },
            { "ampSustain", 1 }, { "ampRelease", 120 }, { "octave", -2 } },
          0, {} },

        { "Synth Brass",   // a classic analogue brass: saws with a swelling filter
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 2 }, { "osc3Semis", 0 }, { "osc3Level", 0.8f },
            { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 800 }, { "resonance", 0.2f }, { "keyTrack", 0.4f }, { "breathCutoff", 0.4f },
            { "drive", 0 }, { "fltEnvAmount", 0.45f }, { "fltAttack", 60 }, { "fltDecay", 300 }, { "fltSustain", 0.4f }, { "ampAttack", 40 },
            { "ampDecay", 400 }, { "ampSustain", 0.9f }, { "ampRelease", 200 }, { "osc2Spread", 10 }, { "osc3Detune", 7 }, { "reverb", 0.25f },
            { "octave", 0 } },
          0, {} },

        { "House Brass Hit",   // a short house brass hit
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Semis", 12 }, { "osc3Level", 0.4f },
            { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 1500 }, { "resonance", 0.25f }, { "keyTrack", 0.4f }, { "breathCutoff", 0.2f },
            { "drive", 0 }, { "fltEnvAmount", 0.5f }, { "fltAttack", 1 }, { "fltDecay", 150 }, { "fltSustain", 0 }, { "ampAttack", 2 },
            { "ampDecay", 250 }, { "ampSustain", 0 }, { "ampRelease", 120 }, { "osc2Spread", 15 }, { "reverb", 0.25f }, { "octave", 0 } },
          0, {} },

        { "Didgeridoo",   // a didgeridoo: a low drone with a mouth moving through vowels
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 0 }, { "osc3Semis", -12 }, { "osc3Level", 0.6f },
            { "filterOn", 1 }, { "filterType", 5 }, { "cutoff", 300 }, { "resonance", 0.7f }, { "keyTrack", 0 }, { "breathCutoff", 0.6f },
            { "drive", 0.3f }, { "lfoOn", 1 }, { "lfoShape", 1 }, { "lfoRate", 1.8f }, { "lfoSync", 0 }, { "lfoDelay", 0 }, { "lfoRetrigger", 0 },
            { "lfoToCutoff", 0.4f }, { "ampAttack", 60 }, { "ampDecay", 300 }, { "ampSustain", 1 }, { "ampRelease", 200 }, { "grit", 0.2f },
            { "octave", -2 } },
          0, {} },

        { "Alphorn",   // an alphorn: long, soft and outdoorsy
          { { "osc1On", 1 }, { "osc1Table", 3 }, { "osc1Position", 0.15f }, { "osc1Voices", 1 }, { "osc1Spread", 12 }, { "osc1Level", 1 },
            { "osc2On", 0 }, { "osc3On", 0 }, { "osc3Level", 0.6f }, { "ampAttack", 100 }, { "ampDecay", 300 }, { "ampSustain", 1 },
            { "ampRelease", 300 }, { "reverb", 0.6f }, { "delayOn", 1 }, { "delayTime", 600 }, { "delayFeedback", 0.3f }, { "delayMix", 0.15f },
            { "octave", -1 } },
          0, {} },

        { "Sci-Fi Computer",   // a 70s computer: random beeps, each note a new pitch
          { { "osc2On", 1 }, { "osc2Wave", 3 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 0 }, { "osc3Semis", 12 }, { "osc3Level", 0.3f },
            { "ampAttack", 1 }, { "ampDecay", 100 }, { "ampSustain", 1 }, { "ampRelease", 40 }, { "lfoOn", 1 }, { "lfoShape", 5 }, { "lfoRate", 9 },
            { "lfoSync", 0 }, { "lfoDelay", 0 }, { "lfoRetrigger", 0 }, { "lfoToPitch", 0.4f }, { "pulseWidth", 0.3f }, { "delayOn", 1 },
            { "delayTime", 125 }, { "delayFeedback", 0.3f }, { "delayMix", 0.2f }, { "octave", 1 } },
          0, {} },

        { "Kazoo",   // a kazoo: buzzy and silly
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Semis", 0 }, { "osc3Level", 0.5f },
            { "filterOn", 1 }, { "filterType", 5 }, { "cutoff", 1300 }, { "resonance", 0.6f }, { "keyTrack", 0.4f }, { "breathCutoff", 0.3f },
            { "drive", 0 }, { "ampAttack", 15 }, { "ampDecay", 200 }, { "ampSustain", 1 }, { "ampRelease", 80 }, { "grit", 0.35f }, { "lfoOn", 1 },
            { "lfoShape", 0 }, { "lfoRate", 6 }, { "lfoSync", 0 }, { "lfoDelay", 200 }, { "lfoRetrigger", 0 }, { "lfoToPitch", 0.01f },
            { "octave", 0 } },
          0, {} },

        { "Sousaphone",   // a marching sousaphone: punchy low brass
          { { "osc1On", 1 }, { "osc1Table", 3 }, { "osc1Position", 0.292f }, { "osc1Sweep", 0.194f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 0 }, { "osc3Level", 0.6f }, { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 900 },
            { "resonance", 0.1f }, { "keyTrack", 0.4f }, { "breathCutoff", 0.5f }, { "drive", 0 }, { "octave", -2 }, { "ampAttack", 15 },
            { "ampDecay", 300 }, { "ampSustain", 0.64f }, { "ampRelease", 100 } },
          0, {} },

        { "Kick Drum",   // an electronic kick: a sine whose pitch drops fast
          { { "osc2On", 1 }, { "osc2Wave", 0 }, { "osc2Level", 1 }, { "osc3On", 0 }, { "ampAttack", 0.5f }, { "ampDecay", 300 }, { "ampSustain", 0 },
            { "ampRelease", 80 }, { "lfoOn", 1 }, { "lfoShape", 2 }, { "lfoRate", 4 }, { "lfoSync", 0 }, { "lfoDelay", 0 }, { "lfoRetrigger", 1 },
            { "lfoToPitch", 0.8f }, { "grit", 0.2f }, { "octave", -2 } },
          0, {} },

        { "Snare",   // a synth snare: a tone plus a burst of noise
          { { "osc2On", 1 }, { "osc2Wave", 1 }, { "osc2Level", 1 }, { "osc3On", 0 }, { "filterOn", 1 }, { "filterType", 3 }, { "cutoff", 180 },
            { "resonance", 0.1f }, { "keyTrack", 0 }, { "breathCutoff", 0 }, { "drive", 0 }, { "ampAttack", 0.5f }, { "ampDecay", 180 },
            { "ampSustain", 0 }, { "ampRelease", 80 }, { "noiseLevel", 0.9f }, { "lfoOn", 1 }, { "lfoShape", 2 }, { "lfoRate", 8 }, { "lfoSync", 0 },
            { "lfoDelay", 0 }, { "lfoRetrigger", 1 }, { "lfoToPitch", 0.3f }, { "octave", 0 } },
          0, {} },

        { "Hi-Hat",   // a closed hi-hat: metallic noise, very short
          { { "osc1On", 1 }, { "osc1Table", 8 }, { "osc1Position", 0 }, { "osc1Sweep", 1 }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 0 }, { "osc3Level", 0.6f }, { "filterOn", 1 }, { "filterType", 3 }, { "cutoff", 5000 },
            { "resonance", 0.2f }, { "keyTrack", 0 }, { "breathCutoff", 0 }, { "drive", 0 }, { "noiseLevel", 1 }, { "gain", 6 }, { "octave", 2 },
            { "ampAttack", 0.5f }, { "ampDecay", 90 }, { "ampSustain", 0 }, { "ampRelease", 30 } },
          0, {} },

        { "Hand Clap",   // a clap: band-passed noise in a few quick bursts
          { { "osc2On", 0 }, { "osc3On", 0 }, { "filterOn", 1 }, { "filterType", 2 }, { "cutoff", 1300 }, { "resonance", 0.2f }, { "keyTrack", 0 },
            { "breathCutoff", 0 }, { "drive", 0 }, { "ampAttack", 0.5f }, { "ampDecay", 200 }, { "ampSustain", 0 }, { "ampRelease", 120 },
            { "noiseLevel", 1 }, { "gain", 6 }, { "lfoOn", 1 }, { "lfoShape", 4 }, { "lfoRate", 60 }, { "lfoSync", 0 }, { "lfoDelay", 0 },
            { "lfoRetrigger", 1 }, { "lfoToAmp", 0.5f }, { "reverb", 0.3f }, { "octave", 0 } },
          0, {} },

        { "Cowbell",   // the 808 cowbell: two fixed square-ish tones
          { { "osc1On", 1 }, { "osc1Table", 8 }, { "osc1Position", 0 }, { "osc1Sweep", 0.49f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 1 }, { "osc3Level", 0.8f }, { "filterOn", 1 }, { "filterType", 2 }, { "cutoff", 900 },
            { "resonance", 0.3f }, { "keyTrack", 0 }, { "breathCutoff", 0 }, { "drive", 0 }, { "octave", 0 }, { "osc3Wave", 0 },
            { "ampAttack", 0.5f }, { "ampDecay", 300 }, { "ampSustain", 0 }, { "ampRelease", 100 }, { "gain", 4 } },
          0, {} },

        { "Woodblock",   // a woodblock: a dry, pitched knock
          { { "osc1On", 1 }, { "osc1Table", 8 }, { "osc1Position", 0 }, { "osc1Sweep", 0.625f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 0 }, { "osc3Level", 0.6f }, { "octave", 1 }, { "fltAttack", 0.5f }, { "fltDecay", 30 },
            { "fltSustain", 0 }, { "fltRelease", 20 }, { "ampAttack", 0.5f }, { "ampDecay", 90 }, { "ampSustain", 0 }, { "ampRelease", 40 } },
          0, {} },

        { "Timbale",   // a timbale: a metallic shell ring
          { { "osc1On", 1 }, { "osc1Table", 8 }, { "osc1Position", 0 }, { "osc1Sweep", 0.625f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 0 }, { "osc3Level", 0.6f }, { "noiseLevel", 0.1f }, { "reverb", 0.25f },
            { "octave", 0 }, { "fltAttack", 0.5f }, { "fltDecay", 100 }, { "fltSustain", 0 }, { "fltRelease", 60 }, { "ampAttack", 0.5f },
            { "ampDecay", 400 }, { "ampSustain", 0 }, { "ampRelease", 200 } },
          0, {} },

        { "Cajon",   // a cajon: a woody box thump with a snare buzz
          { { "osc2On", 1 }, { "osc2Wave", 0 }, { "osc2Level", 1 }, { "osc3On", 0 }, { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 1800 },
            { "resonance", 0.2f }, { "keyTrack", 0 }, { "breathCutoff", 0 }, { "drive", 0 }, { "ampAttack", 0.5f }, { "ampDecay", 180 },
            { "ampSustain", 0 }, { "ampRelease", 80 }, { "noiseLevel", 0.35f }, { "lfoOn", 1 }, { "lfoShape", 2 }, { "lfoRate", 6 },
            { "lfoSync", 0 }, { "lfoDelay", 0 }, { "lfoRetrigger", 1 }, { "lfoToPitch", 0.35f }, { "octave", -1 } },
          0, {} },

        { "Udu",   // an udu clay pot: a hollow "bloop" that bends down
          { { "osc2On", 1 }, { "osc2Wave", 0 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 1 }, { "osc3Semis", 12 }, { "osc3Level", 0.1f },
            { "ampAttack", 0.5f }, { "ampDecay", 350 }, { "ampSustain", 0 }, { "ampRelease", 150 }, { "lfoOn", 1 }, { "lfoShape", 2 },
            { "lfoRate", 3 }, { "lfoSync", 0 }, { "lfoDelay", 0 }, { "lfoRetrigger", 1 }, { "lfoToPitch", 0.25f }, { "filterOn", 1 },
            { "filterType", 1 }, { "cutoff", 900 }, { "resonance", 0.5f }, { "keyTrack", 0.3f }, { "breathCutoff", 0 }, { "drive", 0 },
            { "reverb", 0.3f }, { "octave", -1 } },
          0, {} },

        { "Taiko",   // a taiko drum: huge, low, with a hall
          { { "osc2On", 1 }, { "osc2Wave", 0 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 1 }, { "osc3Semis", 0 }, { "osc3Level", 0.3f },
            { "ampAttack", 0.5f }, { "ampDecay", 900 }, { "ampSustain", 0 }, { "ampRelease", 400 }, { "lfoOn", 1 }, { "lfoShape", 2 },
            { "lfoRate", 1.2f }, { "lfoSync", 0 }, { "lfoDelay", 0 }, { "lfoRetrigger", 1 }, { "lfoToPitch", 0.35f }, { "noiseLevel", 0.15f },
            { "grit", 0.3f }, { "reverb", 0.5f }, { "octave", -2 } },
          0, {} },

        { "Singing Bowl",   // a Tibetan singing bowl: two close partials beating slowly
          { { "osc1On", 1 }, { "osc1Table", 8 }, { "osc1Position", 0 }, { "osc1Sweep", 0.344f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 1 }, { "osc3Level", 0.9f }, { "osc3Detune", 4 }, { "reverb", 0.5f }, { "octave", 0 },
            { "fltAttack", 5 }, { "fltDecay", 3000 }, { "fltSustain", 0 }, { "fltRelease", 2000 }, { "osc3Wave", 0 }, { "ampAttack", 5 },
            { "ampDecay", 8000 }, { "ampSustain", 0 }, { "ampRelease", 4000 } },
          0, {} },

        { "Church Bell",   // a big church bell: a low strike with a minor-third hum
          { { "osc1On", 1 }, { "osc1Table", 8 }, { "osc1Position", 0 }, { "osc1Sweep", 0.625f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 1 }, { "osc3Level", 0.7f }, { "reverb", 0.55f }, { "octave", -1 },
            { "fltAttack", 0.5f }, { "fltDecay", 2500 }, { "fltSustain", 0 }, { "fltRelease", 2000 }, { "osc3Wave", 1 }, { "osc3Semis", -12 },
            { "ampAttack", 0.5f }, { "ampDecay", 7000 }, { "ampSustain", 0 }, { "ampRelease", 4000 } },
          0, {} },

        { "Glockenspiel",   // a glockenspiel: high, pure and bright
          { { "osc1On", 1 }, { "osc1Table", 8 }, { "osc1Position", 0 }, { "osc1Sweep", 0.344f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 0 }, { "osc3Level", 0.6f }, { "reverb", 0.35f }, { "octave", 2 }, { "fltAttack", 0.5f },
            { "fltDecay", 200 }, { "fltSustain", 0 }, { "fltRelease", 100 }, { "ampAttack", 0.5f }, { "ampDecay", 1500 }, { "ampSustain", 0 },
            { "ampRelease", 800 } },
          0, {} },

        { "Crotales",   // crotales: tiny antique cymbals, glassy and long
          { { "osc1On", 1 }, { "osc1Table", 8 }, { "osc1Position", 0 }, { "osc1Sweep", 0.434f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 0 }, { "osc3Level", 0.6f }, { "reverb", 0.45f }, { "octave", 2 }, { "fltAttack", 0.5f },
            { "fltDecay", 900 }, { "fltSustain", 0 }, { "fltRelease", 900 }, { "ampAttack", 0.5f }, { "ampDecay", 4000 }, { "ampSustain", 0 },
            { "ampRelease", 2500 } },
          0, {} },

        { "Gamelan Gender",   // a gender metallophone: soft mallets, long bronze shimmer
          { { "osc1On", 1 }, { "osc1Table", 8 }, { "osc1Position", 0 }, { "osc1Sweep", 0.385f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 1 }, { "osc3Level", 0.8f }, { "osc3Detune", 6 }, { "reverb", 0.4f }, { "octave", 1 },
            { "fltAttack", 1 }, { "fltDecay", 800 }, { "fltSustain", 0 }, { "fltRelease", 600 }, { "osc3Wave", 0 }, { "ampAttack", 1 },
            { "ampDecay", 3500 }, { "ampSustain", 0 }, { "ampRelease", 2000 } },
          0, {} },

        { "Anvil",   // an anvil: a hard, clanging strike
          { { "osc1On", 1 }, { "osc1Table", 8 }, { "osc1Position", 0 }, { "osc1Sweep", 0.79f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 1 }, { "osc3Level", 0.6f }, { "octave", 1 }, { "fltAttack", 0.5f }, { "fltDecay", 300 },
            { "fltSustain", 0 }, { "fltRelease", 200 }, { "osc3Wave", 1 }, { "osc3Semis", 28 }, { "ampAttack", 0.5f }, { "ampDecay", 1000 },
            { "ampSustain", 0 }, { "ampRelease", 600 } },
          0, {} },

        { "Wind Chimes",   // wind chimes: random shimmering pitch around each note
          { { "osc1On", 1 }, { "osc1Table", 2 }, { "osc1Position", 0 }, { "osc1Sweep", 0.38f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 0 }, { "osc3Level", 0.6f }, { "lfoOn", 1 }, { "lfoShape", 5 }, { "lfoRate", 7 },
            { "lfoSync", 0 }, { "lfoDelay", 0 }, { "lfoRetrigger", 0 }, { "lfoToPitch", 0.15f }, { "reverb", 0.6f }, { "octave", 2 },
            { "fltAttack", 0.5f }, { "fltDecay", 400 }, { "fltSustain", 0 }, { "fltRelease", 300 }, { "ampAttack", 0.5f }, { "ampDecay", 2000 },
            { "ampSustain", 0 }, { "ampRelease", 1500 } },
          0, {} },

        { "Handpan",   // a handpan (hang): a soft, round steel tone with an octave overtone
          { { "osc1On", 1 }, { "osc1Table", 6 }, { "osc1Position", 0 }, { "osc1Sweep", 0.069f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 1 }, { "osc3Level", 0.5f }, { "reverb", 0.4f }, { "octave", 0 }, { "fltAttack", 2 },
            { "fltDecay", 300 }, { "fltSustain", 0 }, { "fltRelease", 300 }, { "osc3Wave", 1 }, { "osc3Semis", 12 }, { "ampAttack", 2 },
            { "ampDecay", 2500 }, { "ampSustain", 0 }, { "ampRelease", 1500 } },
          0, {} },

        { "Mbira",   // an mbira: buzzing metal tines
          { { "osc1On", 1 }, { "osc1Table", 8 }, { "osc1Position", 0 }, { "osc1Sweep", 0.505f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 0 }, { "osc3Level", 0.6f }, { "noiseLevel", 0.03f }, { "reverb", 0.3f },
            { "octave", 0 }, { "fltAttack", 0.5f }, { "fltDecay", 80 }, { "fltSustain", 0 }, { "fltRelease", 60 }, { "ampAttack", 0.5f },
            { "ampDecay", 1200 }, { "ampSustain", 0 }, { "ampRelease", 600 } },
          0, {} },

        { "UFO Wobble",   // a flying-saucer warble: a sine with a fast LFO on pitch
          { { "osc2On", 1 }, { "osc2Wave", 0 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 1 }, { "osc3Semis", 7 }, { "osc3Level", 0.3f },
            { "ampAttack", 200 }, { "ampDecay", 400 }, { "ampSustain", 1 }, { "ampRelease", 600 }, { "lfoOn", 1 }, { "lfoShape", 0 },
            { "lfoRate", 7 }, { "lfoSync", 0 }, { "lfoDelay", 0 }, { "lfoRetrigger", 0 }, { "lfoToPitch", 0.25f }, { "flangerOn", 1 },
            { "flangerRate", 0.3f }, { "flangerDepth", 0.6f }, { "flangerFeedback", 0.6f }, { "flangerMix", 0.4f }, { "reverb", 0.5f },
            { "octave", 1 } },
          0, {} },

        { "Prophet Sync",   // a Prophet-style sweeping lead: the FM edge follows the LFO
          { { "osc1On", 1 }, { "osc1Table", 2 }, { "osc1Position", 0.52f }, { "osc1Voices", 1 }, { "osc1Spread", 12 }, { "osc1Level", 1 },
            { "osc2On", 0 }, { "osc3On", 0 }, { "osc3Level", 0.6f }, { "ampAttack", 2 }, { "ampDecay", 300 }, { "ampSustain", 1 },
            { "ampRelease", 150 }, { "lfoOn", 1 }, { "lfoShape", 1 }, { "lfoRate", 0.5f }, { "lfoSync", 0 }, { "lfoDelay", 0 },
            { "lfoRetrigger", 0 }, { "lfoToFm", 0.6f }, { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 3000 }, { "resonance", 0.2f },
            { "keyTrack", 0.4f }, { "breathCutoff", 0.3f }, { "drive", 0 }, { "octave", 0 } },
          0, {} },

        { "Jump Brass",   // the 80s OB-style brass-synth chord hit
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 2 }, { "osc3Semis", 0 }, { "osc3Level", 0.9f },
            { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 1200 }, { "resonance", 0.15f }, { "keyTrack", 0.4f }, { "breathCutoff", 0.3f },
            { "drive", 0 }, { "fltEnvAmount", 0.35f }, { "fltAttack", 10 }, { "fltDecay", 400 }, { "fltSustain", 0.5f }, { "ampAttack", 10 },
            { "ampDecay", 500 }, { "ampSustain", 0.85f }, { "ampRelease", 300 }, { "osc2Spread", 20 }, { "osc3Detune", 10 }, { "reverb", 0.3f },
            { "octave", 0 } },
          0, {} },

        { "Minimoog Bass",   // a fat three-oscillator ladder bass
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Semis", -12 }, { "osc3Level", 0.8f },
            { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 450 }, { "resonance", 0.35f }, { "keyTrack", 0.4f }, { "breathCutoff", 0.3f },
            { "drive", 0.5f }, { "fltEnvAmount", 0.35f }, { "fltAttack", 1 }, { "fltDecay", 250 }, { "fltSustain", 0.2f }, { "ampAttack", 2 },
            { "ampDecay", 400 }, { "ampSustain", 0.8f }, { "ampRelease", 80 }, { "osc3Detune", 6 }, { "glideMode", 1 }, { "poly", 0 },
            { "glide", 50 }, { "octave", -1 } },
          0, {} },

        { "M1 House Organ",   // the 90s house organ from the House Organ wave
          { { "osc2On", 1 }, { "osc2Wave", 4 }, { "osc2Level", 1 }, { "osc3On", 0 }, { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 4000 },
            { "resonance", 0.1f }, { "keyTrack", 0.4f }, { "breathCutoff", 0.2f }, { "drive", 0 }, { "ampAttack", 1 }, { "ampDecay", 300 },
            { "ampSustain", 0.7f }, { "ampRelease", 120 }, { "reverb", 0.3f }, { "octave", 0 } },
          3, {} },

        { "Solina",   // a Solina string machine: thin, buzzy and chorused
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Semis", 12 }, { "osc3Level", 0.3f },
            { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 3800 }, { "resonance", 0.05f }, { "keyTrack", 0.4f }, { "breathCutoff", 0.2f },
            { "drive", 0 }, { "ampAttack", 150 }, { "ampDecay", 600 }, { "ampSustain", 1 }, { "ampRelease", 600 }, { "flangerOn", 1 },
            { "flangerRate", 0.8f }, { "flangerDepth", 0.7f }, { "flangerFeedback", 0.1f }, { "flangerMix", 0.55f }, { "reverb", 0.4f },
            { "octave", 0 } },
          0, {} },

        { "Wasp Buzz",   // a buzzy little monosynth: square through a band-pass
          { { "osc2On", 1 }, { "osc2Wave", 3 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 2 }, { "osc3Semis", 0 }, { "osc3Level", 0.6f },
            { "filterOn", 1 }, { "filterType", 2 }, { "cutoff", 1200 }, { "resonance", 0.55f }, { "keyTrack", 0.5f }, { "breathCutoff", 0.4f },
            { "drive", 0.4f }, { "fltEnvAmount", 0.4f }, { "fltAttack", 1 }, { "fltDecay", 200 }, { "fltSustain", 0.3f }, { "ampAttack", 1 },
            { "ampDecay", 300 }, { "ampSustain", 0.8f }, { "ampRelease", 80 }, { "pulseWidth", 0.2f }, { "grit", 0.3f }, { "octave", 0 } },
          0, {} },

        { "CZ Phase Lead",   // a Casio CZ-style phase-distortion lead from the Sharkfin wave
          { { "osc2On", 1 }, { "osc2Wave", 4 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 4 }, { "osc3Semis", 12 }, { "osc3Level", 0.3f },
            { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 2800 }, { "resonance", 0.25f }, { "keyTrack", 0.5f }, { "breathCutoff", 0.5f },
            { "drive", 0 }, { "ampAttack", 3 }, { "ampDecay", 300 }, { "ampSustain", 1 }, { "ampRelease", 150 }, { "lfoOn", 1 }, { "lfoShape", 0 },
            { "lfoRate", 5 }, { "lfoSync", 0 }, { "lfoDelay", 400 }, { "lfoRetrigger", 0 }, { "lfoToPitch", 0.01f }, { "octave", 0 } },
          6, {} },

        { "PPG Wave",   // a PPG-style wavetable pad: the Stairs wave with a sweeping filter
          { { "osc2On", 1 }, { "osc2Wave", 4 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 4 }, { "osc3Semis", 7 }, { "osc3Level", 0.5f },
            { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 900 }, { "resonance", 0.5f }, { "keyTrack", 0.3f }, { "breathCutoff", 0.3f },
            { "drive", 0 }, { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoRate", 0.3f }, { "lfoSync", 0 }, { "lfoDelay", 0 }, { "lfoRetrigger", 0 },
            { "lfoToCutoff", 0.4f }, { "ampAttack", 300 }, { "ampDecay", 500 }, { "ampSustain", 1 }, { "ampRelease", 900 }, { "reverb", 0.45f },
            { "octave", 0 } },
          7, {}, 10 },

        { "Tape Flute",   // a Mellotron flute: wobbly tape, breathy, with a fixed 8-second feel
          { { "osc2On", 1 }, { "osc2Wave", 0 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 1 }, { "osc3Semis", 12 }, { "osc3Level", 0.15f },
            { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 3000 }, { "resonance", 0.1f }, { "keyTrack", 0.4f }, { "breathCutoff", 0.2f },
            { "drive", 0 }, { "ampAttack", 80 }, { "ampDecay", 400 }, { "ampSustain", 1 }, { "ampRelease", 300 }, { "noiseLevel", 0.08f },
            { "lfoOn", 1 }, { "lfoShape", 5 }, { "lfoRate", 1.5f }, { "lfoSync", 0 }, { "lfoDelay", 0 }, { "lfoRetrigger", 0 },
            { "lfoToPitch", 0.015f }, { "reverb", 0.35f }, { "octave", 0 } },
          0, {} },

        { "Stylophone",   // a stylophone: a buzzy, cheap pocket synth
          { { "osc2On", 1 }, { "osc2Wave", 3 }, { "osc2Level", 1 }, { "osc3On", 0 }, { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 2000 },
            { "resonance", 0.3f }, { "keyTrack", 0.6f }, { "breathCutoff", 0 }, { "drive", 0 }, { "ampAttack", 1 }, { "ampDecay", 100 },
            { "ampSustain", 1 }, { "ampRelease", 30 }, { "pulseWidth", 0.12f }, { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoRate", 6 },
            { "lfoSync", 0 }, { "lfoDelay", 0 }, { "lfoRetrigger", 0 }, { "lfoToPitch", 0.008f }, { "octave", 1 } },
          0, {} },

        // ---- a fusion band: wind-synth lead, lead guitar, fingered bass and the rest of the drum kit ----
        { "EWI Lead",   // the wind-synth lead: saw and pulse through the ladder, breath opens the tone; slur for legato, vibrato comes in on long notes
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Semis", 0 }, { "osc3Level", 0.5f },
            { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 850 }, { "resonance", 0.25f }, { "keyTrack", 0.5f }, { "breathCutoff", 0.62f },
            { "drive", 0.2f }, { "ampAttack", 8 }, { "ampDecay", 300 }, { "ampSustain", 1 }, { "ampRelease", 90 }, { "lfoOn", 1 }, { "lfoShape", 0 },
            { "lfoRate", 5.6f }, { "lfoSync", 0 }, { "lfoDelay", 280 }, { "lfoRetrigger", 0 }, { "lfoToPitch", 0.012f }, { "pulseWidth", 0.35f },
            { "osc2Spread", 6 }, { "glideMode", 1 }, { "glide", 35 }, { "poly", 0 }, { "delayOn", 1 }, { "delayTime", 400 },
            { "delayFeedback", 0.22f }, { "delayMix", 0.12f }, { "reverb", 0.22f }, { "octave", 0 } },
          0, {} },

        { "Fusion Guitar",   // an overdriven lead guitar: FM string into grit; overlap notes to bend or hammer on
          { { "osc1On", 1 }, { "osc1Table", 3 }, { "osc1Position", 0.175f }, { "osc1Sweep", 0.263f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 1 }, { "osc3Level", 0.5f }, { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 3200 },
            { "resonance", 0.3f }, { "keyTrack", 0.5f }, { "breathCutoff", 0.2f }, { "drive", 0.5f }, { "lfoOn", 1 }, { "lfoShape", 0 },
            { "lfoRate", 5.5f }, { "lfoSync", 0 }, { "lfoDelay", 350 }, { "lfoRetrigger", 0 }, { "lfoToPitch", 0.012f }, { "grit", 0.6f },
            { "glideMode", 1 }, { "glide", 60 }, { "poly", 0 }, { "delayOn", 1 }, { "delayTime", 400 }, { "delayFeedback", 0.25f },
            { "delayMix", 0.14f }, { "reverb", 0.2f }, { "octave", 0 }, { "osc3Wave", 1 }, { "osc3Semis", 12 }, { "ampAttack", 1 },
            { "ampDecay", 2500 }, { "ampSustain", 0.36f }, { "ampRelease", 150 } },
          0, {} },

        { "Fingered Bass",   // a fingered electric bass: round FM pluck over a sine, short and even
          { { "osc1On", 1 }, { "osc1Table", 3 }, { "osc1Position", 0.034f }, { "osc1Sweep", 0.389f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 1 }, { "osc3Level", 0.4f }, { "osc3Wave", 0 }, { "osc3Semis", 0 }, { "filterOn", 1 },
            { "filterType", 1 }, { "cutoff", 1400 }, { "resonance", 0.1f }, { "keyTrack", 0.3f }, { "breathCutoff", 0.2f }, { "drive", 0 },
            { "octave", -1 }, { "ampAttack", 2 }, { "ampDecay", 1200 }, { "ampSustain", 0.122f }, { "ampRelease", 90 } },
          0, {} },

        { "Open Hi-Hat",   // an open hi-hat: the Hi-Hat preset left to ring
          { { "osc1On", 1 }, { "osc1Table", 8 }, { "osc1Position", 0 }, { "osc1Sweep", 1 }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 0 }, { "osc3Level", 0.6f }, { "filterOn", 1 }, { "filterType", 3 }, { "cutoff", 5000 },
            { "resonance", 0.2f }, { "keyTrack", 0 }, { "breathCutoff", 0 }, { "drive", 0 }, { "noiseLevel", 1 }, { "gain", 6 }, { "octave", 2 },
            { "ampAttack", 0.5f }, { "ampDecay", 380 }, { "ampSustain", 0 }, { "ampRelease", 200 } },
          0, {} },

        { "Ride Cymbal",   // a ride cymbal: a metallic ping from fixed-frequency FM, with a wash of noise
          { { "osc1On", 1 }, { "osc1Table", 8 }, { "osc1Position", 0 }, { "osc1Sweep", 0.985f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 1 }, { "osc3Level", 0.6f }, { "filterOn", 1 }, { "filterType", 3 }, { "cutoff", 3000 },
            { "resonance", 0.1f }, { "keyTrack", 0 }, { "breathCutoff", 0 }, { "drive", 0 }, { "noiseLevel", 0.25f }, { "gain", 6 }, { "octave", 2 },
            { "osc3Wave", 1 }, { "ampAttack", 0.5f }, { "ampDecay", 1000 }, { "ampSustain", 0 }, { "ampRelease", 600 } },
          0, {} },

        { "Crash Cymbal",   // a crash cymbal: bright noise and clangorous FM, a long tail
          { { "osc1On", 1 }, { "osc1Table", 8 }, { "osc1Position", 0 }, { "osc1Sweep", 1 }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 1 }, { "osc3Level", 0.6f }, { "filterOn", 1 }, { "filterType", 3 }, { "cutoff", 2500 },
            { "resonance", 0.1f }, { "keyTrack", 0 }, { "breathCutoff", 0 }, { "drive", 0 }, { "noiseLevel", 1 }, { "gain", 6 }, { "octave", 2 },
            { "osc3Wave", 1 }, { "ampAttack", 0.5f }, { "ampDecay", 1800 }, { "ampSustain", 0 }, { "ampRelease", 1200 } },
          0, {} },

        { "Tom Drum",   // a tom: a sine that dips in pitch, tuned by the note you play (low, mid and high toms from one preset)
          { { "osc2On", 1 }, { "osc2Wave", 0 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 1 }, { "osc3Semis", 0 }, { "osc3Level", 0.2f },
            { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 2500 }, { "resonance", 0.1f }, { "keyTrack", 0.3f }, { "breathCutoff", 0 },
            { "drive", 0 }, { "ampAttack", 0.5f }, { "ampDecay", 320 }, { "ampSustain", 0 }, { "ampRelease", 120 }, { "lfoOn", 1 },
            { "lfoShape", 2 }, { "lfoRate", 3.2f }, { "lfoSync", 0 }, { "lfoDelay", 0 }, { "lfoRetrigger", 1 }, { "lfoToPitch", 0.3f },
            { "noiseLevel", 0.08f }, { "grit", 0.15f }, { "octave", -1 } },
          0, {} },

        // ---- sounds built for the score demo: a solo voice, a wobbling trumpet lead and a punchy brass ----
        { "Sax Solo",   // a breathy saxophone-style solo voice: late vibrato, a soft attack, polyphonic so two-note lines work; blow harder for more bite
          { { "osc1On", 1 }, { "osc1Table", 3 }, { "osc1Position", 0.506f }, { "osc1Voices", 1 }, { "osc1Spread", 12 }, { "osc1Level", 1 },
            { "osc2On", 0 }, { "osc3On", 0 }, { "osc3Level", 0.6f }, { "noiseLevel", 0.05f }, { "filterOn", 1 }, { "filterType", 5 },
            { "cutoff", 1500 }, { "resonance", 0.35f }, { "keyTrack", 0.5f }, { "breathCutoff", 0.5f }, { "grit", 0.15f }, { "lfoOn", 1 },
            { "lfoShape", 0 }, { "lfoRate", 5.4f }, { "lfoToPitch", 0.014f }, { "lfoDelay", 350 }, { "glideMode", 0 }, { "poly", 1 },
            { "glide", 40 }, { "ampAttack", 18 }, { "ampSustain", 1 }, { "ampRelease", 140 }, { "reverb", 0.18f }, { "octave", 0 }, { "lfoSync", 0 },
            { "lfoRetrigger", 1 }, { "lfoToAmp", 0.06f }, { "lfoToCutoff", 0.12f }, { "drive", 0.1f } },
          0, {} },

        { "Trumpet Wobble Lead",   // two different synths in unison (a brassy wavetable on the tongue, a detuned analogue saw on angel III), a slow quarter-note wobble, and a light touch of reverb
          { { "osc1On", 1 }, { "osc1Table", 3 }, { "osc1Position", 0.54f }, { "osc1Voices", 1 }, { "osc1Spread", 12 }, { "osc1Level", 1 },
            { "osc2On", 0 }, { "osc3On", 1 }, { "osc3Level", 0.55f }, { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 3600 },
            { "resonance", 0.25f }, { "keyTrack", 0.5f }, { "breathCutoff", 0.25f }, { "drive", 0.15f }, { "ampAttack", 6 }, { "ampDecay", 300 },
            { "ampSustain", 1 }, { "ampRelease", 100 }, { "reverb", 0.04f }, { "octave", 0 }, { "poly", 0 }, { "lfoOn", 1 }, { "lfoShape", 0 },
            { "lfoSync", 4 }, { "lfoRetrigger", 0 }, { "lfoToPitch", 0.012f }, { "lfoToCutoff", 0.5f }, { "lfoToAmp", 0.12f }, { "grit", 0.05f },
            { "osc3Wave", 2 }, { "osc3Semis", 0 }, { "osc3Detune", 7 }, { "osc3Spread", 12 } },
          0, {} },

        { "Punchy Brass",   // a brass section with a hard attack and a quick filter snap, for stabs and chords
          { { "osc1On", 1 }, { "osc1Table", 3 }, { "osc1Position", 0.437f }, { "osc1Voices", 1 }, { "osc1Spread", 12 }, { "osc1Level", 1 },
            { "osc2On", 0 }, { "osc3On", 1 }, { "osc3Level", 0.8f }, { "osc3Detune", 8 }, { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoRate", 5 },
            { "lfoToPitch", 0.006f }, { "lfoDelay", 300 }, { "glideMode", 0 }, { "poly", 1 }, { "glide", 25 }, { "reverb", 0.25f }, { "delayOn", 1 },
            { "delayTime", 312.5f }, { "delayFeedback", 0.2f }, { "delayMix", 0.1f }, { "octave", 0 }, { "ampAttack", 3 }, { "fltAttack", 1 },
            { "fltEnvAmount", 0.5f }, { "fltDecay", 120 }, { "osc3Wave", 1 } },
          0, {} },
        // ---- built for the electro-house demo with Kiwibird ----
        { "Cheep Supersaw",   // two wide detuned saws an octave apart, polyphonic: the drop lead and big chords
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1 }, { "osc2Detune", 14 }, { "osc2Spread", 22 }, { "osc3On", 1 }, { "osc3Wave", 2 },
            { "osc3Level", 0.5f }, { "osc3Semis", 12 }, { "osc3Detune", 10 }, { "osc3Spread", 18 }, { "filterOn", 1 }, { "filterType", 1 },
            { "cutoff", 6500 }, { "resonance", 0.15f }, { "keyTrack", 0.3f }, { "breathCutoff", 0 }, { "drive", 0.1f }, { "ampAttack", 3 },
            { "ampDecay", 400 }, { "ampSustain", 0.85f }, { "ampRelease", 220 }, { "poly", 1 }, { "lfoOn", 0 }, { "reverb", 0.15f },
            { "delayOn", 1 }, { "delayTime", 351.6f }, { "delayFeedback", 0.25f }, { "delayMix", 0.12f }, { "octave", 0 } },
          0, { { 0, "cutoff", 0.4f } } },
        { "Cheep Acid",       // a squelchy mono line: resonant ladder filter, a quick filter envelope, slides between tied notes
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1 }, { "osc2Detune", 0 }, { "osc2Spread", 0 }, { "osc3On", 1 }, { "osc3Wave", 3 },
            { "osc3Level", 0.35f }, { "osc3Semis", 0 }, { "osc3Detune", 0 }, { "osc3Spread", 0 }, { "filterOn", 1 }, { "filterType", 0 },
            { "cutoff", 420 }, { "resonance", 0.72f }, { "keyTrack", 0.4f }, { "breathCutoff", 0 }, { "drive", 0.55f }, { "fltEnvAmount", 0.65f },
            { "fltAttack", 1 }, { "fltDecay", 160 }, { "fltSustain", 0.05f }, { "fltRelease", 80 }, { "ampAttack", 1 }, { "ampDecay", 300 },
            { "ampSustain", 0.8f }, { "ampRelease", 60 }, { "poly", 0 }, { "glideMode", 1 }, { "glide", 55 }, { "lfoOn", 0 }, { "reverb", 0.05f },
            { "delayOn", 1 }, { "delayTime", 351.6f }, { "delayFeedback", 0.3f }, { "delayMix", 0.15f }, { "octave", 0 } },
          0, { { 0, "cutoff", 0.5f }, { 1, "resonance", 0.3f } } },
        { "Cheep Stab",       // a short, bright chord stab with a filter snap
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1 }, { "osc2Detune", 9 }, { "osc2Spread", 14 }, { "osc3On", 1 }, { "osc3Wave", 3 },
            { "osc3Level", 0.45f }, { "osc3Semis", 12 }, { "osc3Detune", 0 }, { "osc3Spread", 0 }, { "filterOn", 1 }, { "filterType", 1 },
            { "cutoff", 900 }, { "resonance", 0.3f }, { "keyTrack", 0.3f }, { "breathCutoff", 0 }, { "drive", 0.2f }, { "fltEnvAmount", 0.6f },
            { "fltAttack", 1 }, { "fltDecay", 180 }, { "fltSustain", 0.1f }, { "fltRelease", 120 }, { "ampAttack", 1 }, { "ampDecay", 260 },
            { "ampSustain", 0 }, { "ampRelease", 140 }, { "poly", 1 }, { "lfoOn", 0 }, { "reverb", 0.2f }, { "delayOn", 1 }, { "delayTime", 351.6f },
            { "delayFeedback", 0.2f }, { "delayMix", 0.1f }, { "octave", 0 } },
          0, {} },
        { "Cheep Pop Pluck",  // a soft, bright pop pluck for verse chords: a saw and a triangle an octave up, a gentle filter snap
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 0.8f }, { "osc2Detune", 6 }, { "osc2Spread", 10 }, { "osc3On", 1 }, { "osc3Wave", 1 },
            { "osc3Level", 0.6f }, { "osc3Semis", 12 }, { "osc3Detune", 0 }, { "osc3Spread", 0 }, { "filterOn", 1 }, { "filterType", 1 },
            { "cutoff", 1400 }, { "resonance", 0.2f }, { "keyTrack", 0.4f }, { "breathCutoff", 0 }, { "drive", 0.05f }, { "fltEnvAmount", 0.45f },
            { "fltAttack", 1 }, { "fltDecay", 300 }, { "fltSustain", 0.1f }, { "fltRelease", 200 }, { "ampAttack", 1 }, { "ampDecay", 650 },
            { "ampSustain", 0.1f }, { "ampRelease", 260 }, { "poly", 1 }, { "lfoOn", 0 }, { "reverb", 0.22f }, { "delayOn", 1 },
            { "delayTime", 362.9f }, { "delayFeedback", 0.25f }, { "delayMix", 0.14f }, { "octave", 0 } },
          0, {} },
        { "Dew Keys",   // glassy FM electric keys for half-time chords: a 3.5x tine that rings and fades, a slow tremolo
          { { "osc1On", 1 }, { "osc1Table", 3 }, { "osc1Position", 0 }, { "osc1Sweep", 0.116f }, { "osc1Voices", 1 }, { "osc1Spread", 12 },
            { "osc1Level", 1 }, { "osc2On", 0 }, { "osc3On", 1 }, { "osc3Level", 0.5f }, { "osc3Detune", 5 }, { "lfoOn", 1 }, { "lfoShape", 0 },
            { "lfoRate", 3.2f }, { "lfoToAmp", 0.08f }, { "reverb", 0.35f }, { "octave", 0 }, { "fltAttack", 1 }, { "fltDecay", 500 },
            { "fltSustain", 0.15f }, { "fltRelease", 180 }, { "osc3Wave", 1 }, { "osc3Semis", 22 }, { "ampAttack", 2 }, { "ampDecay", 1500 },
            { "ampSustain", 0 }, { "ampRelease", 180 } },
          0, {} },
        { "Spark Chirp",   // a short sci-fi chirp: a sine that zaps two octaves down in a blink, with a dotted echo
          { { "osc2On", 1 }, { "osc2Wave", 0 }, { "osc2Level", 1 }, { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Semis", 12 }, { "osc3Level", 0.25f },
            { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 5200 }, { "resonance", 0.4f }, { "keyTrack", 0.4f }, { "breathCutoff", 0.3f },
            { "drive", 0 }, { "ampAttack", 1 }, { "ampDecay", 110 }, { "ampSustain", 0 }, { "ampRelease", 70 }, { "lfoOn", 1 }, { "lfoShape", 3 },
            { "lfoRate", 14 }, { "lfoSync", 0 }, { "lfoDelay", 0 }, { "lfoRetrigger", 1 }, { "lfoToPitch", 0.8f }, { "delayOn", 1 },
            { "delayTime", 500 }, { "delayFeedback", 0.45f }, { "delayMix", 0.25f }, { "octave", 0 } },
          0, {} },

        // ---- the grid envelopes (their shapes: factoryEnvelopes below) ----
        { "Stutter Saw",   // a saw chopped into sixteenths against a square gated in eighth-note triplets: hold a note
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1 }, { "osc2Spread", 8 }, { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Semis", -12 },
            { "osc3Level", 0.6f }, { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 700 }, { "resonance", 0.35f }, { "drive", 0.3f },
            { "keyTrack", 0.5f }, { "breathCutoff", 0.4f }, { "osc2Env1Target", 4 }, { "osc2Env1Amount", 1 }, { "osc2Env2Target", 1 },
            { "osc2Env2Amount", 0.45f }, { "osc3Env1Target", 4 }, { "osc3Env1Amount", 1 }, { "ampAttack", 2 }, { "ampSustain", 1 },
            { "ampRelease", 120 }, { "delayOn", 1 }, { "delayTime", 375 }, { "delayFeedback", 0.3f }, { "delayMix", 0.2f }, { "octave", 0 } },
          0, {} },
        { "Table Wobble",   // the tongue's Bass Growl table rocked back and forth in eighth notes, its filter riding along
          { { "osc1On", 1 }, { "osc1Table", 14 }, { "osc1Position", 0.1f }, { "osc1Voices", 3 }, { "osc1Spread", 14 }, { "osc1Level", 1 },
            { "osc2On", 0 }, { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 260 }, { "resonance", 0.4f }, { "drive", 0.4f },
            { "keyTrack", 0.3f }, { "breathCutoff", 0.2f }, { "osc1Env1Target", 6 }, { "osc1Env1Amount", 0.75f }, { "osc1Env2Target", 1 },
            { "osc1Env2Amount", 0.55f }, { "grit", 0.2f }, { "ampAttack", 3 }, { "ampSustain", 1 }, { "ampRelease", 90 }, { "poly", 0 },
            { "octave", -1 } },
          0, {} },
        { "Drop Growl",   // every note dives an octave as it starts, then the growl swells in while you hold it
          { { "osc1On", 1 }, { "osc1Table", 6 }, { "osc1Position", 0.3f }, { "osc1Voices", 2 }, { "osc1Spread", 10 }, { "osc1Level", 1 },
            { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 0.55f }, { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 900 },
            { "resonance", 0.3f }, { "drive", 0.35f }, { "keyTrack", 0.5f }, { "osc1Env1Target", 3 }, { "osc1Env1Amount", 0.5f },
            { "osc2Env1Target", 3 }, { "osc2Env1Amount", 0.5f }, { "osc1Env3Target", 5 }, { "osc1Env3Amount", 0.55f }, { "osc2Env3Target", 5 },
            { "osc2Env3Amount", 0.4f }, { "fmRatio", 1 }, { "ampAttack", 2 }, { "ampSustain", 1 }, { "ampRelease", 150 }, { "poly", 0 },
            { "reverb", 0.15f }, { "octave", -1 } },
          0, {} },
    };
    return presets;
}

inline const std::vector<FactoryEnvelope>& factoryEnvelopes()
{
    // "1;sync;sustain;loop;time:level:curve,..." (times in seconds, or quarter notes when synced)
    static const char* const stutter16 = "1;1;3;0;0:1:0,0.12:1:0,0.125:0:0,0.25:0:0";
    static const char* const gate8T    = "1;1;3;0;0:1:0,0.22:1:0,0.2333:0:0,0.33333:0:0";
    static const char* const wobble8   = "1;1;2;0;0:0:0,0.25:1:-0.4,0.5:0:0.4";
    static const char* const pluck     = "1;0;-1;-1;0:0:0,0.002:1:0,0.35:0:0.6";
    static const char* const drop      = "1;0;-1;-1;0:1:0,0.12:1:0,0.7:0:0.5";
    static const char* const swell     = "1;0;2;-1;0:0:0,1.2:1:-0.3,1.5:0.85:0,2.3:0:0.4";
    static const std::vector<FactoryEnvelope> envelopes {
        { "Stutter Saw", 1, 0, stutter16 }, { "Stutter Saw", 1, 1, pluck }, { "Stutter Saw", 2, 0, gate8T },
        { "Table Wobble", 0, 0, wobble8 }, { "Table Wobble", 0, 1, wobble8 },
        { "Drop Growl", 0, 0, drop }, { "Drop Growl", 1, 0, drop }, { "Drop Growl", 0, 2, swell }, { "Drop Growl", 1, 2, swell },
    };
    return envelopes;
}

} // namespace skweepy
