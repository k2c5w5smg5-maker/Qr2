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
    // Oscillator 1 is the sampler; presets here use the two angels (oscillators 2 and 3). Spread adds a detuned twin.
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
            { "glideMode", 1 }, { "glide", 60 } },
          0, { { 0, "resonance", 0.3f } } },
        { "Skweep Lead",   // resonant sweep that follows the breath
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.4f }, { "osc3Semis", 12 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 400 }, { "resonance", 0.72f }, { "drive", 0.3f }, { "breathCutoff", 0.45f },
            { "fltEnvAmount", 0.3f }, { "fltDecay", 400 }, { "keyTrack", 0.7f }, { "glideMode", 1 }, { "glide", 90 }, { "delayOn", 1 },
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
            { "breathCutoff", 0.35f }, { "fltEnvAmount", 0.38f }, { "fltDecay", 501 }, { "ampAttack", 23 }, { "ampRelease", 238 }, { "glideMode", 1 },
            { "glide", 115 }, { "flangerOn", 1 }, { "flangerRate", 0.44f }, { "flangerDepth", 0.75f }, { "flangerFeedback", 0.48f },
            { "flangerMix", 0.5f }, { "reverb", 0.29f } },
          0, { { 0, "flangerRate", 0.4f }, { 1, "cutoff", 0.4f } } },
        { "Grit Flange",   // gritty: hard-detuned saws and a square sub, the ladder overdriven, noise for grain, a slow metallic flanger
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", -11.0f }, { "osc2Spread", 22.0f },
            { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.6f }, { "osc3Semis", -12 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "pulseWidth", 0.3f }, { "noiseLevel", 0.14f }, { "octave", -1 }, { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 650 },
            { "resonance", 0.55f }, { "drive", 1.0f }, { "keyTrack", 0.4f }, { "breathCutoff", 0.45f }, { "fltEnvAmount", 0.35f }, { "fltAttack", 1 },
            { "fltDecay", 260 }, { "fltSustain", 0.3f }, { "ampAttack", 3 }, { "ampRelease", 120 }, { "glideMode", 1 }, { "glide", 70 },
            { "flangerOn", 1 }, { "flangerRate", 0.12f }, { "flangerDepth", 0.9f }, { "flangerFeedback", 0.8f }, { "flangerMix", 0.55f },
            { "reverb", 0.12f } },
          0, { { 0, "drive", 0.0f }, { 0, "resonance", 0.3f }, { 1, "flangerFeedback", 0.15f } } },
        // ---- wobbles, growls, FM and the sounds of the demo track (the growls use the FM operator, the Vowel filter and Grit) ----
        { "Wub Bass",   // the classic slow wobble: a ladder filter swept by the LFO on quarter notes
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.6f }, { "osc3Semis", 0 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 190 }, { "resonance", 0.45f }, { "drive", 0.55f }, { "keyTrack", 0.3f },
            { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoSync", 4 }, { "lfoToCutoff", 0.72f }, { "fmRatio", 2 }, { "ampAttack", 2 }, { "ampDecay", 200 },
            { "ampSustain", 1 }, { "ampRelease", 60 }, { "glideMode", 1 }, { "glide", 25 }, { "flangerOn", 1 }, { "flangerRate", 0.18f },
            { "flangerDepth", 0.5f }, { "flangerFeedback", 0.45f }, { "flangerMix", 0.2f }, { "fmAmount", 0.0f }, { "grit", 0.0f }, { "octave", -2 },
            { "breathCutoff", 0.15f } },
          0, {} },
        { "Vowel Yoi",   // the vowel filter says yoi on every beat; a little FM and grit
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.6f }, { "osc3Semis", 0 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "filterOn", 1 }, { "filterType", 5 }, { "cutoff", 800 }, { "resonance", 0.55f }, { "drive", 0.55f }, { "keyTrack", 0.3f },
            { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoSync", 4 }, { "lfoToCutoff", 0.4f }, { "fmRatio", 2 }, { "ampAttack", 2 }, { "ampDecay", 200 },
            { "ampSustain", 1 }, { "ampRelease", 60 }, { "glideMode", 1 }, { "glide", 25 }, { "flangerOn", 1 }, { "flangerRate", 0.18f },
            { "flangerDepth", 0.5f }, { "flangerFeedback", 0.45f }, { "flangerMix", 0.2f }, { "fmAmount", 0.2f }, { "grit", 0.25f }, { "octave", -2 },
            { "breathCutoff", 0.15f } },
          0, {} },
        { "Triplet Chatter",   // eighth-note-triplet wobble
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.6f }, { "osc3Semis", 0 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 220 }, { "resonance", 0.5f }, { "drive", 0.55f }, { "keyTrack", 0.3f }, { "lfoOn", 1 },
            { "lfoShape", 0 }, { "lfoSync", 6 }, { "lfoToCutoff", 0.68f }, { "fmRatio", 2 }, { "ampAttack", 2 }, { "ampDecay", 200 },
            { "ampSustain", 1 }, { "ampRelease", 60 }, { "glideMode", 1 }, { "glide", 25 }, { "flangerOn", 1 }, { "flangerRate", 0.18f },
            { "flangerDepth", 0.5f }, { "flangerFeedback", 0.45f }, { "flangerMix", 0.2f }, { "fmAmount", 0.0f }, { "grit", 0.1f }, { "octave", -2 },
            { "breathCutoff", 0.15f } },
          0, {} },
        { "Rise Wobble",   // a rising saw LFO: every half note sweeps up
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.6f }, { "osc3Semis", 0 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 260 }, { "resonance", 0.5f }, { "drive", 0.55f }, { "keyTrack", 0.3f }, { "lfoOn", 1 },
            { "lfoShape", 3 }, { "lfoSync", 3 }, { "lfoToCutoff", 0.7f }, { "fmRatio", 2 }, { "ampAttack", 2 }, { "ampDecay", 200 },
            { "ampSustain", 1 }, { "ampRelease", 60 }, { "glideMode", 1 }, { "glide", 25 }, { "flangerOn", 1 }, { "flangerRate", 0.18f },
            { "flangerDepth", 0.5f }, { "flangerFeedback", 0.45f }, { "flangerMix", 0.2f }, { "fmAmount", 0.0f }, { "grit", 0.1f }, { "octave", -2 },
            { "breathCutoff", 0.15f } },
          0, {} },
        { "Deep Wobble",   // an octave down, slow half-note wobble
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.6f }, { "osc3Semis", 0 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 120 }, { "resonance", 0.4f }, { "drive", 0.55f }, { "keyTrack", 0.3f }, { "lfoOn", 1 },
            { "lfoShape", 0 }, { "lfoSync", 3 }, { "lfoToCutoff", 0.6f }, { "fmRatio", 2 }, { "ampAttack", 2 }, { "ampDecay", 200 },
            { "ampSustain", 1 }, { "ampRelease", 60 }, { "glideMode", 1 }, { "glide", 25 }, { "flangerOn", 1 }, { "flangerRate", 0.18f },
            { "flangerDepth", 0.5f }, { "flangerFeedback", 0.45f }, { "flangerMix", 0.2f }, { "fmAmount", 0.0f }, { "grit", 0.0f }, { "octave", -3 },
            { "breathCutoff", 0.15f } },
          0, {} },
        { "Deep Yoi",   // an octave down through the vowel filter
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.6f }, { "osc3Semis", 0 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "filterOn", 1 }, { "filterType", 5 }, { "cutoff", 600 }, { "resonance", 0.5f }, { "drive", 0.55f }, { "keyTrack", 0.3f }, { "lfoOn", 1 },
            { "lfoShape", 1 }, { "lfoSync", 4 }, { "lfoToCutoff", 0.35f }, { "fmRatio", 2 }, { "ampAttack", 2 }, { "ampDecay", 200 },
            { "ampSustain", 1 }, { "ampRelease", 60 }, { "glideMode", 1 }, { "glide", 25 }, { "flangerOn", 1 }, { "flangerRate", 0.18f },
            { "flangerDepth", 0.5f }, { "flangerFeedback", 0.45f }, { "flangerMix", 0.2f }, { "fmAmount", 0.1f }, { "grit", 0.15f }, { "octave", -3 },
            { "breathCutoff", 0.15f } },
          0, {} },
        { "Scream Wah",   // an octave up through the band-pass: a screaming wah
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.6f }, { "osc3Semis", 0 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "filterOn", 1 }, { "filterType", 2 }, { "cutoff", 900 }, { "resonance", 0.65f }, { "drive", 0.55f }, { "keyTrack", 0.3f },
            { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoSync", 5 }, { "lfoToCutoff", 0.45f }, { "fmRatio", 2 }, { "ampAttack", 2 }, { "ampDecay", 200 },
            { "ampSustain", 1 }, { "ampRelease", 60 }, { "glideMode", 1 }, { "glide", 25 }, { "flangerOn", 1 }, { "flangerRate", 0.18f },
            { "flangerDepth", 0.5f }, { "flangerFeedback", 0.45f }, { "flangerMix", 0.2f }, { "fmAmount", 0.0f }, { "grit", 0.2f }, { "octave", -1 },
            { "breathCutoff", 0.15f } },
          0, {} },
        { "Robot Step",   // a square LFO steps the filter open and shut
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.6f }, { "osc3Semis", 0 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 240 }, { "resonance", 0.55f }, { "drive", 0.55f }, { "keyTrack", 0.3f },
            { "lfoOn", 1 }, { "lfoShape", 4 }, { "lfoSync", 5 }, { "lfoToCutoff", 0.6f }, { "fmRatio", 2 }, { "ampAttack", 2 }, { "ampDecay", 200 },
            { "ampSustain", 1 }, { "ampRelease", 60 }, { "glideMode", 1 }, { "glide", 25 }, { "flangerOn", 1 }, { "flangerRate", 0.18f },
            { "flangerDepth", 0.5f }, { "flangerFeedback", 0.45f }, { "flangerMix", 0.2f }, { "fmAmount", 0.0f }, { "grit", 0.0f }, { "octave", -2 },
            { "breathCutoff", 0.15f } },
          0, {} },
        { "Gargle",   // a resonant low-pass wobbling in eighths
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.6f }, { "osc3Semis", 0 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 260 }, { "resonance", 0.7f }, { "drive", 0.55f }, { "keyTrack", 0.3f }, { "lfoOn", 1 },
            { "lfoShape", 1 }, { "lfoSync", 5 }, { "lfoToCutoff", 0.62f }, { "fmRatio", 2 }, { "ampAttack", 2 }, { "ampDecay", 200 },
            { "ampSustain", 1 }, { "ampRelease", 60 }, { "glideMode", 1 }, { "glide", 25 }, { "flangerOn", 1 }, { "flangerRate", 0.18f },
            { "flangerDepth", 0.5f }, { "flangerFeedback", 0.45f }, { "flangerMix", 0.2f }, { "fmAmount", 0.0f }, { "grit", 0.1f }, { "octave", -2 },
            { "breathCutoff", 0.15f } },
          0, {} },
        { "Machine Code",   // a random LFO on sixteenths: computer chatter
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.6f }, { "osc3Semis", 0 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 300 }, { "resonance", 0.55f }, { "drive", 0.55f }, { "keyTrack", 0.3f },
            { "lfoOn", 1 }, { "lfoShape", 5 }, { "lfoSync", 7 }, { "lfoToCutoff", 0.55f }, { "fmRatio", 2 }, { "ampAttack", 2 }, { "ampDecay", 200 },
            { "ampSustain", 1 }, { "ampRelease", 60 }, { "glideMode", 1 }, { "glide", 25 }, { "flangerOn", 1 }, { "flangerRate", 0.18f },
            { "flangerDepth", 0.5f }, { "flangerFeedback", 0.45f }, { "flangerMix", 0.2f }, { "fmAmount", 0.0f }, { "grit", 0.15f }, { "octave", -2 },
            { "breathCutoff", 0.15f } },
          0, {} },
        { "Vowel Wobble",   // FM into the vowel filter, the mouth opening on each beat
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.6f }, { "osc3Semis", 0 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "filterOn", 1 }, { "filterType", 5 }, { "cutoff", 750 }, { "resonance", 0.6f }, { "drive", 0.55f }, { "keyTrack", 0.3f }, { "lfoOn", 1 },
            { "lfoShape", 0 }, { "lfoSync", 4 }, { "lfoToCutoff", 0.45f }, { "fmRatio", 2 }, { "ampAttack", 2 }, { "ampDecay", 200 },
            { "ampSustain", 1 }, { "ampRelease", 60 }, { "glideMode", 1 }, { "glide", 25 }, { "flangerOn", 1 }, { "flangerRate", 0.18f },
            { "flangerDepth", 0.5f }, { "flangerFeedback", 0.45f }, { "flangerMix", 0.2f }, { "fmAmount", 0.3f }, { "grit", 0.2f }, { "octave", -2 },
            { "breathCutoff", 0.15f } },
          0, {} },
        { "FM Talk",   // heavier FM, the mouth moving in eighths
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.6f }, { "osc3Semis", 0 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "filterOn", 1 }, { "filterType", 5 }, { "cutoff", 900 }, { "resonance", 0.5f }, { "drive", 0.55f }, { "keyTrack", 0.3f }, { "lfoOn", 1 },
            { "lfoShape", 1 }, { "lfoSync", 5 }, { "lfoToCutoff", 0.4f }, { "fmRatio", 2 }, { "ampAttack", 2 }, { "ampDecay", 200 },
            { "ampSustain", 1 }, { "ampRelease", 60 }, { "glideMode", 1 }, { "glide", 25 }, { "flangerOn", 1 }, { "flangerRate", 0.18f },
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
            { "ampDecay", 200 }, { "ampSustain", 1 }, { "ampRelease", 70 }, { "glideMode", 1 }, { "glide", 30 }, { "flangerOn", 1 },
            { "flangerRate", 0.15f }, { "flangerDepth", 0.4f }, { "flangerFeedback", 0.3f }, { "flangerMix", 0.2f }, { "octave", -1 } },
          0, {} },
        { "FM Bell",   // a metallic bell from the FM operator at 3.5 : 1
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
            { "ampAttack", 12 }, { "ampDecay", 300 }, { "ampSustain", 0.9f }, { "ampRelease", 120 }, { "glideMode", 1 }, { "glide", 25 },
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
            { "glideMode", 1 }, { "glide", 35 }, { "flangerOn", 1 }, { "flangerRate", 0.2f }, { "flangerDepth", 0.4f }, { "flangerFeedback", 0.3f },
            { "flangerMix", 0.2f }, { "delayOn", 1 }, { "delayTime", 409.1f }, { "delayFeedback", 0.28f }, { "delayMix", 0.16f }, { "reverb", 0.18f },
            { "octave", 0 }, { "breathCutoff", 0.2f } },
          0, {} },
        { "French House Bass",   // a funky filtered pluck bass
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.5f }, { "osc3Semis", -12 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 330 }, { "resonance", 0.35f }, { "drive", 0.5f }, { "keyTrack", 0.4f },
            { "fltEnvAmount", 0.42f }, { "fltAttack", 1 }, { "fltDecay", 180 }, { "fltSustain", 0.22f }, { "ampAttack", 1 }, { "ampDecay", 300 },
            { "ampSustain", 0.7f }, { "ampRelease", 60 }, { "glideMode", 1 }, { "glide", 25 }, { "octave", -2 }, { "breathCutoff", 0.25f } },
          0, {} },
        { "Sine Wobble",   // a low sine whose volume wobbles on quarter notes
          { { "osc2On", 1 }, { "osc2Wave", 0 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 0 }, { "osc3Level", 0.3f }, { "osc3Semis", 12 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoSync", 4 }, { "lfoToAmp", 0.85f }, { "lfoToPitch", 0.02f }, { "ampAttack", 8 },
            { "ampDecay", 200 }, { "ampSustain", 1 }, { "ampRelease", 120 }, { "glideMode", 1 }, { "glide", 40 }, { "octave", -2 } },
          0, {} },
        { "Yoi Talk Bass",   // a band-pass bass that says yoi with its filter envelope
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.7f }, { "osc3Semis", 0 }, { "osc3Detune", 8.0f }, { "osc3Spread", 0.0f },
            { "filterOn", 1 }, { "filterType", 2 }, { "cutoff", 330 }, { "resonance", 0.68f }, { "drive", 0.55f }, { "keyTrack", 0.35f },
            { "fltEnvAmount", 0.45f }, { "fltAttack", 90 }, { "fltDecay", 260 }, { "fltSustain", 0.25f }, { "ampAttack", 2 }, { "ampDecay", 250 },
            { "ampSustain", 0.85f }, { "ampRelease", 70 }, { "glideMode", 1 }, { "glide", 60 }, { "flangerOn", 1 }, { "flangerRate", 0.3f },
            { "flangerDepth", 0.55f }, { "flangerFeedback", 0.6f }, { "flangerMix", 0.25f }, { "octave", -2 }, { "breathCutoff", 0.15f } },
          0, {} },
        { "Metal Screech",   // a narrow pulse through a ringing band-pass and a heavy flanger
          { { "osc2On", 1 }, { "osc2Wave", 3 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 2 }, { "osc3Level", 0.5f }, { "osc3Semis", 12 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "pulseWidth", 0.2f }, { "filterOn", 1 }, { "filterType", 2 }, { "cutoff", 1700 }, { "resonance", 0.78f }, { "drive", 0.4f },
            { "keyTrack", 0.4f }, { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoSync", 4 }, { "lfoToPw", 0.6f }, { "lfoToCutoff", 0.22f },
            { "ampAttack", 1 }, { "ampDecay", 200 }, { "ampSustain", 0.9f }, { "ampRelease", 50 }, { "glideMode", 1 }, { "glide", 90 },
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
            { "ampDecay", 300 }, { "ampSustain", 0.85f }, { "ampRelease", 160 }, { "glideMode", 1 }, { "glide", 20 }, { "reverb", 0.3f },
            { "octave", 0 }, { "breathCutoff", 0.3f } },
          0, {} },
        { "Timpani",   // a pitched drum hit with a short fall
          { { "osc2On", 1 }, { "osc2Wave", 0 }, { "osc2Level", 1.0f }, { "osc2Semis", 0 }, { "osc2Detune", 0.0f }, { "osc2Spread", 0.0f },
            { "osc3On", 1 }, { "osc3Wave", 1 }, { "osc3Level", 0.25f }, { "osc3Semis", 12 }, { "osc3Detune", 0.0f }, { "osc3Spread", 0.0f },
            { "noiseLevel", 0.06f }, { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 900 }, { "resonance", 0.1f }, { "keyTrack", 0.5f },
            { "ampAttack", 1 }, { "ampDecay", 900 }, { "ampSustain", 0 }, { "ampRelease", 250 }, { "glideMode", 2 }, { "glide", 70 },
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
            { "ampDecay", 200 }, { "ampSustain", 1 }, { "ampRelease", 60 }, { "glideMode", 1 }, { "glide", 30 }, { "octave", -3 },
            { "breathCutoff", 0.0f } },
          0, {} },

        // ---- the angels in FM mode (operators A/B on oscillator 2, C/D on oscillator 3) ----
        { "FM Piano",   // both angels in FM: a house piano, a tine on the right angel; play harder for a brighter attack
          { { "osc2On", 1 }, { "osc2Fm", 1 }, { "osc2Level", 1.0f }, { "osc3On", 1 }, { "osc3Fm", 1 }, { "osc3Level", 0.5f }, { "osc3Detune", 5 },
            { "opARatio", 1 }, { "opAOut", 1 }, { "opAAttack", 2 }, { "opADecay", 900 }, { "opASustain", 0.2f }, { "opARelease", 180 },
            { "opBRatio", 1 }, { "opBOut", 0 }, { "opBAttack", 1 }, { "opBDecay", 500 }, { "opBSustain", 0.15f }, { "opBRelease", 180 },
            { "opBBreath", 0.6f }, { "opBKey", -0.3f }, { "opCRatio", 2 }, { "opCOut", 0.6f }, { "opCAttack", 2 }, { "opCDecay", 700 },
            { "opCSustain", 0.15f }, { "opCRelease", 180 }, { "opDRatio", 14 }, { "opDOut", 0 }, { "opDAttack", 1 }, { "opDDecay", 110 },
            { "opDSustain", 0 }, { "opDRelease", 80 }, { "opDBreath", 0.8f }, { "opDKey", -0.4f }, { "fmBA", 0.34f }, { "fmDC", 0.24f },
            { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoRate", 4.6f }, { "lfoToAmp", 0.12f }, { "ampAttack", 2 }, { "ampDecay", 400 },
            { "ampSustain", 1 }, { "ampRelease", 300 }, { "reverb", 0.3f }, { "octave", 0 } },
          0, {} },

        { "FM House Bass",   // a round, punchy FM bass (one operator pair and a sine)
          { { "osc2On", 1 }, { "osc2Fm", 1 }, { "osc2Level", 1.0f }, { "osc3On", 1 }, { "osc3Wave", 0 }, { "osc3Level", 0.6f }, { "osc3Semis", 0 },
            { "opARatio", 1 }, { "opAOut", 1 }, { "opAAttack", 2 }, { "opADecay", 500 }, { "opASustain", 0.5f }, { "opARelease", 90 },
            { "opBRatio", 1 }, { "opBOut", 0 }, { "opBAttack", 1 }, { "opBDecay", 140 }, { "opBSustain", 0.08f }, { "opBRelease", 80 },
            { "opBBreath", 0.5f }, { "fmBA", 0.46f }, { "fmBB", 0.2f }, { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 900 },
            { "resonance", 0.1f }, { "breathCutoff", 0 }, { "keyTrack", 0.3f }, { "ampAttack", 3 }, { "ampRelease", 120 }, { "glideMode", 1 },
            { "glide", 30 }, { "octave", -2 } },
          0, {} },

        { "FM Wind Lead",   // made for breath: blowing harder brightens it (operator B follows the breath); vibrato fades in
          { { "osc2On", 1 }, { "osc2Fm", 1 }, { "osc2Level", 1.0f }, { "osc3On", 1 }, { "osc3Fm", 1 }, { "osc3Level", 0.3f }, { "osc3Semis", 12 },
            { "noiseLevel", 0.025f }, { "opARatio", 1 }, { "opAOut", 1 }, { "opAAttack", 25 }, { "opADecay", 400 }, { "opASustain", 1 },
            { "opARelease", 180 }, { "opBRatio", 1 }, { "opBOut", 0 }, { "opBAttack", 40 }, { "opBDecay", 500 }, { "opBSustain", 0.8f },
            { "opBRelease", 180 }, { "opBBreath", 0.9f }, { "opBKey", -0.2f }, { "opCRatio", 1 }, { "opCOut", 1 }, { "opCAttack", 40 },
            { "opCDecay", 400 }, { "opCSustain", 1 }, { "opCRelease", 200 }, { "opDRatio", 3 }, { "opDOut", 0 }, { "opDAttack", 10 },
            { "opDDecay", 300 }, { "opDSustain", 0.5f }, { "opDRelease", 150 }, { "opDBreath", 1.0f }, { "fmBA", 0.33f }, { "fmBB", 0.28f },
            { "fmDC", 0.18f }, { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoRate", 5.3f }, { "lfoToPitch", 0.012f }, { "lfoDelay", 350 },
            { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 1800 }, { "resonance", 0.1f }, { "breathCutoff", 0.35f }, { "keyTrack", 0.5f },
            { "ampAttack", 20 }, { "ampDecay", 300 }, { "ampSustain", 1 }, { "ampRelease", 180 }, { "glideMode", 1 }, { "glide", 45 },
            { "reverb", 0.32f }, { "delayOn", 1 }, { "delayTime", 368.9f }, { "delayFeedback", 0.3f }, { "delayMix", 0.14f }, { "breathSmooth", 14 },
            { "octave", 1 } },
          0, {} },

        { "FM Strings",   // two detuned FM pairs with feedback (saw-like), slow bow, delayed vibrato
          { { "osc2On", 1 }, { "osc2Fm", 1 }, { "osc2Level", 1.0f }, { "osc2Detune", -8 }, { "osc3On", 1 }, { "osc3Fm", 1 }, { "osc3Level", 1.0f },
            { "osc3Detune", 9 }, { "opARatio", 1 }, { "opAOut", 1 }, { "opAAttack", 280 }, { "opADecay", 900 }, { "opASustain", 0.9f },
            { "opARelease", 700 }, { "opBRatio", 1 }, { "opBOut", 0 }, { "opBAttack", 350 }, { "opBDecay", 1200 }, { "opBSustain", 0.7f },
            { "opBRelease", 600 }, { "opBKey", -0.25f }, { "opCRatio", 1 }, { "opCOut", 1 }, { "opCAttack", 320 }, { "opCDecay", 900 },
            { "opCSustain", 0.9f }, { "opCRelease", 700 }, { "opDRatio", 2 }, { "opDOut", 0 }, { "opDAttack", 400 }, { "opDDecay", 1200 },
            { "opDSustain", 0.6f }, { "opDRelease", 600 }, { "opDKey", -0.3f }, { "fmBA", 0.3f }, { "fmBB", 0.52f }, { "fmDC", 0.24f },
            { "fmDD", 0.45f }, { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoRate", 5.0f }, { "lfoToPitch", 0.008f }, { "lfoDelay", 450 },
            { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 2600 }, { "resonance", 0.1f }, { "breathCutoff", 0 }, { "keyTrack", 0.4f },
            { "ampAttack", 200 }, { "ampDecay", 600 }, { "ampSustain", 1 }, { "ampRelease", 700 }, { "reverb", 0.4f }, { "octave", 0 } },
          0, {} },

        { "FM Chime",   // an FM bell: 3.5 : 1 and 5 : 1 modulators that ring out
          { { "osc2On", 1 }, { "osc2Fm", 1 }, { "osc2Level", 1.0f }, { "osc3On", 1 }, { "osc3Fm", 1 }, { "osc3Level", 0.3f }, { "osc3Semis", 12 },
            { "opARatio", 1 }, { "opAOut", 1 }, { "opAAttack", 1 }, { "opADecay", 1600 }, { "opASustain", 0 }, { "opARelease", 900 },
            { "opBRatio", 3.5f }, { "opBOut", 0 }, { "opBAttack", 1 }, { "opBDecay", 900 }, { "opBSustain", 0 }, { "opBRelease", 600 },
            { "opBBreath", 0.5f }, { "opCRatio", 1 }, { "opCOut", 1 }, { "opCAttack", 1 }, { "opCDecay", 900 }, { "opCSustain", 0 },
            { "opCRelease", 600 }, { "opDRatio", 5.01f }, { "opDOut", 0 }, { "opDAttack", 1 }, { "opDDecay", 300 }, { "opDSustain", 0 },
            { "opDRelease", 200 }, { "fmBA", 0.42f }, { "fmDC", 0.3f }, { "ampAttack", 1 }, { "ampDecay", 400 }, { "ampSustain", 1 },
            { "ampRelease", 900 }, { "reverb", 0.4f }, { "delayOn", 1 }, { "delayTime", 368.9f }, { "delayFeedback", 0.42f }, { "delayMix", 0.28f },
            { "octave", 1 } },
          0, {} },

        { "FM Ukulele",   // a short FM pluck: a bright modulator that dies in a blink
          { { "osc2On", 1 }, { "osc2Fm", 1 }, { "osc2Level", 1.0f }, { "osc3On", 1 }, { "osc3Fm", 1 }, { "osc3Level", 0.35f }, { "osc3Semis", 12 },
            { "opARatio", 1 }, { "opAOut", 1 }, { "opAAttack", 1 }, { "opADecay", 520 }, { "opASustain", 0 }, { "opARelease", 180 }, { "opBRatio", 3 },
            { "opBOut", 0 }, { "opBAttack", 1 }, { "opBDecay", 70 }, { "opBSustain", 0.04f }, { "opBRelease", 60 }, { "opBBreath", 0.6f },
            { "opBKey", -0.3f }, { "opCRatio", 1 }, { "opCOut", 1 }, { "opCAttack", 1 }, { "opCDecay", 260 }, { "opCSustain", 0 },
            { "opCRelease", 120 }, { "opDRatio", 4 }, { "opDOut", 0 }, { "opDAttack", 1 }, { "opDDecay", 40 }, { "opDSustain", 0 },
            { "opDRelease", 40 }, { "opDBreath", 0.7f }, { "fmBA", 0.4f }, { "fmDC", 0.3f }, { "filterOn", 1 }, { "filterType", 1 },
            { "cutoff", 5200 }, { "resonance", 0.12f }, { "breathCutoff", 0 }, { "keyTrack", 0.4f }, { "ampAttack", 1 }, { "ampDecay", 400 },
            { "ampSustain", 1 }, { "ampRelease", 160 }, { "reverb", 0.22f }, { "octave", 1 } },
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
            { "ampAttack", 4 }, { "ampDecay", 300 }, { "ampSustain", 1 }, { "ampRelease", 80 }, { "glideMode", 1 }, { "glide", 55 },
            { "flangerOn", 1 }, { "flangerRate", 0.15f }, { "flangerDepth", 0.6f }, { "flangerFeedback", 0.5f }, { "flangerMix", 0.3f },
            { "octave", -1 } },
          0, {}, 0 },

        { "Sharkfin Pluck",   // a drawn sharkfin wave with a glass wave an octave up, plucked, with echo
          { { "osc2On", 1 }, { "osc2Wave", 4 }, { "osc2Level", 1.0f }, { "osc3On", 1 }, { "osc3Wave", 4 }, { "osc3Semis", 12 }, { "osc3Level", 0.35f },
            { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 2400 }, { "resonance", 0.3f }, { "keyTrack", 0.5f }, { "breathCutoff", 0 },
            { "fltEnvAmount", 0.4f }, { "fltDecay", 180 }, { "fltSustain", 0.2f }, { "ampAttack", 1 }, { "ampDecay", 260 }, { "ampSustain", 0.3f },
            { "ampRelease", 120 }, { "delayOn", 1 }, { "delayTime", 362.9f }, { "delayFeedback", 0.35f }, { "delayMix", 0.22f }, { "reverb", 0.25f },
            { "glideMode", 1 }, { "glide", 20 }, { "octave", 0 } },
          6, {}, 10 },

        { "Stair Step",   // a stepped, bit-reduced sine: an 8-bit-ish lead
          { { "osc2On", 1 }, { "osc2Wave", 4 }, { "osc2Level", 1.0f }, { "osc3On", 1 }, { "osc3Wave", 4 }, { "osc3Semis", 12 }, { "osc3Level", 0.25f },
            { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 6000 }, { "resonance", 0.3f }, { "keyTrack", 0.5f }, { "breathCutoff", 0 },
            { "fltEnvAmount", 0.1f }, { "fltDecay", 180 }, { "fltSustain", 0.2f }, { "ampAttack", 1 }, { "ampDecay", 600 }, { "ampSustain", 0.7f },
            { "ampRelease", 120 }, { "delayOn", 1 }, { "delayTime", 362.9f }, { "delayFeedback", 0.35f }, { "delayMix", 0.22f }, { "reverb", 0.25f },
            { "glideMode", 1 }, { "glide", 20 }, { "octave", 0 } },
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
            { "glideMode", 1 }, { "glide", 20 }, { "octave", 0 } },
          11, {}, 8 },

        { "Hollow Pulse Bass",   // a drawn hollow pulse wave as a bass
          { { "osc2On", 1 }, { "osc2Wave", 4 }, { "osc2Level", 1.0f }, { "osc2Spread", 6 }, { "osc3On", 1 }, { "osc3Wave", 4 }, { "osc3Level", 0.8f },
            { "osc3Semis", 0 }, { "osc3Spread", 0 }, { "osc3Detune", -6 }, { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 900 },
            { "resonance", 0.25f }, { "drive", 0.5f }, { "keyTrack", 0.4f }, { "breathCutoff", 0 }, { "fltEnvAmount", 0.2f }, { "fltDecay", 300 },
            { "fltSustain", 0.6f }, { "lfoOn", 1 }, { "lfoShape", 1 }, { "lfoSync", 2 }, { "lfoToCutoff", 0.0f }, { "grit", 0.1f }, { "ampAttack", 4 },
            { "ampDecay", 300 }, { "ampSustain", 1 }, { "ampRelease", 80 }, { "glideMode", 1 }, { "glide", 55 }, { "flangerOn", 1 },
            { "flangerRate", 0.15f }, { "flangerDepth", 0.6f }, { "flangerFeedback", 0.5f }, { "flangerMix", 0.3f }, { "octave", -1 } },
          12, {}, 8 },

        { "FM Hat",   // a fixed-frequency FM operator driven into noise by feedback: a closed hi-hat
          { { "osc2On", 1 }, { "osc2Fm", 1 }, { "osc2Level", 1.0f }, { "osc3On", 0 }, { "opARatio", 0 }, { "opAOffset", 7000 }, { "opAOut", 1 },
            { "opAAttack", 0.5f }, { "opADecay", 45 }, { "opASustain", 0 }, { "opARelease", 30 }, { "opBRatio", 0 }, { "opBOffset", 11300 },
            { "opBOut", 0 }, { "opBAttack", 0.5f }, { "opBDecay", 45 }, { "opBSustain", 0 }, { "opBRelease", 30 }, { "fmBA", 0.9f }, { "fmAA", 0.95f },
            { "filterOn", 1 }, { "filterType", 3 }, { "cutoff", 6000 }, { "resonance", 0.1f }, { "keyTrack", 0 }, { "breathCutoff", 0 },
            { "ampAttack", 0.5f }, { "ampDecay", 60 }, { "ampSustain", 0 }, { "ampRelease", 30 }, { "octave", 0 } },
          0, {}, 0 },

        { "FM Snare",   // an FM body plus a noisy operator pair: a snare
          { { "osc2On", 1 }, { "osc2Fm", 1 }, { "osc2Level", 0.8f }, { "osc3On", 1 }, { "osc3Fm", 1 }, { "osc3Level", 1.0f }, { "opARatio", 0 },
            { "opAOffset", 190 }, { "opAOut", 1 }, { "opAAttack", 0.5f }, { "opADecay", 110 }, { "opASustain", 0 }, { "opARelease", 50 },
            { "opBRatio", 0 }, { "opBOffset", 310 }, { "opBOut", 0 }, { "opBAttack", 0.5f }, { "opBDecay", 60 }, { "opBSustain", 0 },
            { "opBRelease", 40 }, { "opCRatio", 0 }, { "opCOffset", 2600 }, { "opCOut", 1 }, { "opCAttack", 0.5f }, { "opCDecay", 170 },
            { "opCSustain", 0 }, { "opCRelease", 80 }, { "opDRatio", 0 }, { "opDOffset", 4900 }, { "opDOut", 0 }, { "opDAttack", 0.5f },
            { "opDDecay", 170 }, { "opDSustain", 0 }, { "opDRelease", 80 }, { "fmBA", 0.5f }, { "fmDC", 0.95f }, { "fmCC", 0.9f },
            { "ampAttack", 0.5f }, { "ampDecay", 200 }, { "ampSustain", 0 }, { "ampRelease", 80 }, { "reverb", 0.15f }, { "octave", 0 } },
          0, {}, 0 },

        // ---- world instruments, hand drums, horns and popular synths ----
        { "Gamelan Bonang",   // bronze kettle gongs: inharmonic FM (1 : 1.414) with a slow beat between the two angels (ombak)
          { { "osc2On", 1 }, { "osc2Fm", 1 }, { "osc2Level", 1.0f }, { "osc3On", 1 }, { "osc3Fm", 1 }, { "osc3Level", 0.8f }, { "opARatio", 1 },
            { "opAOut", 1 }, { "opAAttack", 0.5f }, { "opADecay", 1800 }, { "opASustain", 0 }, { "opARelease", 900 }, { "opBRatio", 1.41f },
            { "opBOut", 0 }, { "opBAttack", 0.5f }, { "opBDecay", 600 }, { "opBSustain", 0 }, { "opBRelease", 400 }, { "opBBreath", 0.5f },
            { "opCRatio", 1 }, { "opCOut", 1 }, { "opCAttack", 0.5f }, { "opCDecay", 1600 }, { "opCSustain", 0 }, { "opCRelease", 900 },
            { "opDRatio", 2.76f }, { "opDOut", 0 }, { "opDAttack", 0.5f }, { "opDDecay", 300 }, { "opDSustain", 0 }, { "opDRelease", 300 },
            { "fmBA", 0.45f }, { "fmDC", 0.35f }, { "osc3Detune", 9 }, { "ampAttack", 1 }, { "ampDecay", 2000 }, { "ampSustain", 0 },
            { "ampRelease", 900 }, { "reverb", 0.35f }, { "octave", 1 } },
          0, {} },

        { "Gamelan Gong",   // a big hanging gong: low, inharmonic, very long, with a slow throb
          { { "osc2On", 1 }, { "osc2Fm", 1 }, { "osc2Level", 1.0f }, { "osc3On", 1 }, { "osc3Fm", 1 }, { "osc3Level", 0.7f }, { "opARatio", 1 },
            { "opAOut", 1 }, { "opAAttack", 4 }, { "opADecay", 6000 }, { "opASustain", 0 }, { "opARelease", 3000 }, { "opBRatio", 1.48f },
            { "opBOut", 0 }, { "opBAttack", 2 }, { "opBDecay", 2500 }, { "opBSustain", 0 }, { "opBRelease", 2000 }, { "opBBreath", 0.6f },
            { "opCRatio", 0.5f }, { "opCOut", 0.6f }, { "opCAttack", 6 }, { "opCDecay", 7000 }, { "opCSustain", 0 }, { "opCRelease", 3000 },
            { "opDRatio", 2.2f }, { "opDOut", 0 }, { "opDAttack", 2 }, { "opDDecay", 900 }, { "opDSustain", 0 }, { "opDRelease", 800 },
            { "fmBA", 0.4f }, { "fmDC", 0.3f }, { "osc3Detune", 5 }, { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoRate", 2.6f }, { "lfoToAmp", 0.25f },
            { "ampAttack", 4 }, { "ampDecay", 6000 }, { "ampSustain", 0 }, { "ampRelease", 3000 }, { "reverb", 0.4f }, { "octave", -1 } },
          0, {} },

        { "Gamelan Saron",   // a bright metal-bar xylophone: hard mallet, short ring
          { { "osc2On", 1 }, { "osc2Fm", 1 }, { "osc2Level", 1.0f }, { "osc3On", 0 }, { "osc3Fm", 1 }, { "osc3Level", 0.6f }, { "opARatio", 1 },
            { "opAOut", 1 }, { "opAAttack", 0.5f }, { "opADecay", 900 }, { "opASustain", 0 }, { "opARelease", 500 }, { "opBRatio", 3.93f },
            { "opBOut", 0 }, { "opBAttack", 0.5f }, { "opBDecay", 120 }, { "opBSustain", 0 }, { "opBRelease", 100 }, { "opBBreath", 0.7f },
            { "fmBA", 0.55f }, { "ampAttack", 0.5f }, { "ampDecay", 1000 }, { "ampSustain", 0 }, { "ampRelease", 500 }, { "reverb", 0.3f },
            { "octave", 1 } },
          0, {} },

        { "Sitar",   // a buzzing plucked string: operator feedback and a band-pass "jawari" sweep, sympathetic strings an octave up, meend slides
          { { "osc2On", 1 }, { "osc2Fm", 1 }, { "osc2Level", 1.0f }, { "osc3On", 1 }, { "osc3Fm", 1 }, { "osc3Level", 0.5f }, { "opARatio", 1 },
            { "opAOut", 1 }, { "opAAttack", 0.5f }, { "opADecay", 2400 }, { "opASustain", 0.15f }, { "opARelease", 600 }, { "opBRatio", 2 },
            { "opBOut", 0 }, { "opBAttack", 0.5f }, { "opBDecay", 350 }, { "opBSustain", 0.1f }, { "opBRelease", 300 }, { "opBBreath", 0.6f },
            { "opCRatio", 2 }, { "opCOut", 0.35f }, { "opCAttack", 40 }, { "opCDecay", 3000 }, { "opCSustain", 0.2f }, { "opCRelease", 1200 },
            { "opDRatio", 3 }, { "opDOut", 0 }, { "opDAttack", 1 }, { "opDDecay", 800 }, { "opDSustain", 0 }, { "opDRelease", 600 }, { "fmBA", 0.42f },
            { "fmAA", 0.55f }, { "fmDC", 0.2f }, { "filterOn", 1 }, { "filterType", 2 }, { "cutoff", 1900 }, { "resonance", 0.55f },
            { "keyTrack", 0.6f }, { "breathCutoff", 0.2f }, { "fltEnvAmount", 0.35f }, { "fltAttack", 1 }, { "fltDecay", 500 }, { "fltSustain", 0.3f },
            { "grit", 0.15f }, { "ampAttack", 0.5f }, { "ampDecay", 2500 }, { "ampSustain", 0.2f }, { "ampRelease", 700 }, { "glideMode", 1 },
            { "glide", 180 }, { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoRate", 5.5f }, { "lfoToPitch", 0.01f }, { "lfoDelay", 600 }, { "reverb", 0.3f },
            { "octave", 0 } },
          0, {} },

        { "Koto",   // a plucked Japanese zither: bright pick, quick decay, a little bend
          { { "osc2On", 1 }, { "osc2Fm", 1 }, { "osc2Level", 1.0f }, { "osc3On", 0 }, { "osc3Fm", 1 }, { "osc3Level", 0.6f }, { "opARatio", 1 },
            { "opAOut", 1 }, { "opAAttack", 0.5f }, { "opADecay", 1100 }, { "opASustain", 0 }, { "opARelease", 400 }, { "opBRatio", 3 },
            { "opBOut", 0 }, { "opBAttack", 0.5f }, { "opBDecay", 90 }, { "opBSustain", 0 }, { "opBRelease", 80 }, { "opBBreath", 0.7f },
            { "opBKey", -0.3f }, { "fmBA", 0.45f }, { "fmAA", 0.2f }, { "ampAttack", 0.5f }, { "ampDecay", 1200 }, { "ampSustain", 0 },
            { "ampRelease", 400 }, { "glideMode", 1 }, { "glide", 90 }, { "reverb", 0.3f }, { "octave", 0 } },
          0, {} },

        { "Kalimba",   // a thumb piano: soft tine with a woody knock
          { { "osc2On", 1 }, { "osc2Fm", 1 }, { "osc2Level", 1.0f }, { "osc3On", 0 }, { "osc3Fm", 1 }, { "osc3Level", 0.6f }, { "opARatio", 1 },
            { "opAOut", 1 }, { "opAAttack", 0.5f }, { "opADecay", 800 }, { "opASustain", 0 }, { "opARelease", 500 }, { "opBRatio", 5.4f },
            { "opBOut", 0 }, { "opBAttack", 0.5f }, { "opBDecay", 40 }, { "opBSustain", 0 }, { "opBRelease", 40 }, { "opBBreath", 0.6f },
            { "fmBA", 0.4f }, { "ampAttack", 0.5f }, { "ampDecay", 900 }, { "ampSustain", 0 }, { "ampRelease", 500 }, { "reverb", 0.35f },
            { "delayOn", 1 }, { "delayTime", 312.5f }, { "delayFeedback", 0.25f }, { "delayMix", 0.15f }, { "octave", 1 } },
          0, {} },

        { "Steel Drum",   // a Caribbean pan: two pitched bodies a fifth and an octave apart
          { { "osc2On", 1 }, { "osc2Fm", 1 }, { "osc2Level", 1.0f }, { "osc3On", 1 }, { "osc3Fm", 1 }, { "osc3Level", 0.6f }, { "opARatio", 1 },
            { "opAOut", 1 }, { "opAAttack", 0.5f }, { "opADecay", 900 }, { "opASustain", 0 }, { "opARelease", 400 }, { "opBRatio", 2 },
            { "opBOut", 0 }, { "opBAttack", 0.5f }, { "opBDecay", 200 }, { "opBSustain", 0 }, { "opBRelease", 150 }, { "opBBreath", 0.6f },
            { "opCRatio", 3 }, { "opCOut", 0.35f }, { "opCAttack", 0.5f }, { "opCDecay", 500 }, { "opCSustain", 0 }, { "opCRelease", 300 },
            { "opDRatio", 4.2f }, { "opDOut", 0 }, { "opDAttack", 0.5f }, { "opDDecay", 120 }, { "opDSustain", 0 }, { "opDRelease", 100 },
            { "fmBA", 0.35f }, { "fmDC", 0.25f }, { "ampAttack", 0.5f }, { "ampDecay", 1000 }, { "ampSustain", 0 }, { "ampRelease", 400 },
            { "reverb", 0.3f }, { "octave", 1 } },
          0, {} },

        { "Tabla",   // a tuned hand drum: ringing pitch with a bright stroke; play two notes legato for the bayan swoop
          { { "osc2On", 1 }, { "osc2Fm", 1 }, { "osc2Level", 1.0f }, { "osc3On", 1 }, { "osc3Fm", 1 }, { "osc3Level", 0.5f }, { "opARatio", 1 },
            { "opAOut", 1 }, { "opAAttack", 0.5f }, { "opADecay", 450 }, { "opASustain", 0 }, { "opARelease", 200 }, { "opBRatio", 1.5f },
            { "opBOut", 0 }, { "opBAttack", 0.5f }, { "opBDecay", 60 }, { "opBSustain", 0 }, { "opBRelease", 40 }, { "opBBreath", 0.8f },
            { "opCRatio", 0 }, { "opCOffset", 180 }, { "opCOut", 0.5f }, { "opCAttack", 0.5f }, { "opCDecay", 160 }, { "opCSustain", 0 },
            { "opCRelease", 100 }, { "opDRatio", 0 }, { "opDOffset", 900 }, { "opDOut", 0 }, { "opDAttack", 0.5f }, { "opDDecay", 30 },
            { "opDSustain", 0 }, { "opDRelease", 20 }, { "fmBA", 0.45f }, { "fmDC", 0.6f }, { "ampAttack", 0.5f }, { "ampDecay", 500 },
            { "ampSustain", 0 }, { "ampRelease", 200 }, { "glideMode", 1 }, { "glide", 140 }, { "reverb", 0.2f }, { "octave", 0 } },
          0, {} },

        { "Conga",   // a conga: a round open tone with a slap on top
          { { "osc2On", 1 }, { "osc2Fm", 1 }, { "osc2Level", 1.0f }, { "osc3On", 0 }, { "osc3Fm", 1 }, { "osc3Level", 0.6f }, { "opARatio", 1 },
            { "opAOut", 1 }, { "opAAttack", 0.5f }, { "opADecay", 280 }, { "opASustain", 0 }, { "opARelease", 120 }, { "opBRatio", 1.6f },
            { "opBOut", 0 }, { "opBAttack", 0.5f }, { "opBDecay", 25 }, { "opBSustain", 0 }, { "opBRelease", 20 }, { "opBBreath", 0.9f },
            { "fmBA", 0.5f }, { "noiseLevel", 0.08f }, { "ampAttack", 0.5f }, { "ampDecay", 300 }, { "ampSustain", 0 }, { "ampRelease", 120 },
            { "reverb", 0.15f }, { "octave", -1 } },
          0, {} },

        { "Djembe",   // a djembe: deep bass tone and a cracking slap (play high notes for slaps)
          { { "osc2On", 1 }, { "osc2Fm", 1 }, { "osc2Level", 1.0f }, { "osc3On", 0 }, { "osc3Fm", 1 }, { "osc3Level", 0.6f }, { "opARatio", 1 },
            { "opAOut", 1 }, { "opAAttack", 0.5f }, { "opADecay", 220 }, { "opASustain", 0 }, { "opARelease", 100 }, { "opBRatio", 2.3f },
            { "opBOut", 0 }, { "opBAttack", 0.5f }, { "opBDecay", 20 }, { "opBSustain", 0 }, { "opBRelease", 20 }, { "opBBreath", 0.9f },
            { "opBKey", 0.5f }, { "fmBA", 0.55f }, { "fmBB", 0.4f }, { "noiseLevel", 0.15f }, { "ampAttack", 0.5f }, { "ampDecay", 240 },
            { "ampSustain", 0 }, { "ampRelease", 100 }, { "reverb", 0.15f }, { "octave", -1 } },
          0, {} },

        { "Frame Drum",   // a large frame drum: low thump with a skin buzz
          { { "osc2On", 1 }, { "osc2Fm", 1 }, { "osc2Level", 1.0f }, { "osc3On", 0 }, { "osc3Fm", 1 }, { "osc3Level", 0.6f }, { "opARatio", 1 },
            { "opAOut", 1 }, { "opAAttack", 0.5f }, { "opADecay", 500 }, { "opASustain", 0 }, { "opARelease", 200 }, { "opBRatio", 1.13f },
            { "opBOut", 0 }, { "opBAttack", 0.5f }, { "opBDecay", 80 }, { "opBSustain", 0 }, { "opBRelease", 60 }, { "opBBreath", 0.8f },
            { "fmBA", 0.4f }, { "noiseLevel", 0.05f }, { "ampAttack", 0.5f }, { "ampDecay", 550 }, { "ampSustain", 0 }, { "ampRelease", 200 },
            { "glideMode", 2 }, { "glide", 60 }, { "reverb", 0.25f }, { "octave", -2 } },
          0, {} },

        { "Brass Section",   // a bright FM brass section; blow harder for more bite
          { { "osc2On", 1 }, { "osc2Fm", 1 }, { "osc2Level", 1.0f }, { "osc3On", 1 }, { "osc3Fm", 1 }, { "osc3Level", 0.8f }, { "osc3Detune", 8 },
            { "opARatio", 1 }, { "opAOut", 1 }, { "opAAttack", 30 }, { "opADecay", 500 }, { "opASustain", 1 }, { "opARelease", 140 },
            { "opBRatio", 1 }, { "opBOut", 0 }, { "opBAttack", 60 }, { "opBDecay", 500 }, { "opBSustain", 0.85f }, { "opBRelease", 140 },
            { "opBBreath", 0.9f }, { "opBKey", -0.25f }, { "opCRatio", 1 }, { "opCOut", 1 }, { "opCAttack", 35 }, { "opCDecay", 500 },
            { "opCSustain", 1 }, { "opCRelease", 140 }, { "opDRatio", 2 }, { "opDOut", 0 }, { "opDAttack", 50 }, { "opDDecay", 400 },
            { "opDSustain", 0.7f }, { "opDRelease", 140 }, { "opDBreath", 1.0f }, { "opDKey", -0.3f }, { "fmBA", 0.42f }, { "fmBB", 0.15f },
            { "fmDC", 0.3f }, { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoRate", 5.0f }, { "lfoToPitch", 0.006f }, { "lfoDelay", 300 },
            { "glideMode", 1 }, { "glide", 25 }, { "reverb", 0.25f }, { "delayOn", 1 }, { "delayTime", 312.5f }, { "delayFeedback", 0.2f },
            { "delayMix", 0.1f }, { "octave", 0 } },
          0, {} },

        { "French Horn",   // a round, distant horn: gentle modulator, slow swell
          { { "osc2On", 1 }, { "osc2Fm", 1 }, { "osc2Level", 1.0f }, { "osc3On", 1 }, { "osc3Fm", 1 }, { "osc3Level", 0.6f }, { "osc3Detune", 6 },
            { "opARatio", 1 }, { "opAOut", 1 }, { "opAAttack", 80 }, { "opADecay", 500 }, { "opASustain", 1 }, { "opARelease", 140 },
            { "opBRatio", 1 }, { "opBOut", 0 }, { "opBAttack", 140 }, { "opBDecay", 500 }, { "opBSustain", 0.85f }, { "opBRelease", 140 },
            { "opBBreath", 0.9f }, { "opBKey", -0.25f }, { "opCRatio", 1 }, { "opCOut", 1 }, { "opCAttack", 35 }, { "opCDecay", 500 },
            { "opCSustain", 1 }, { "opCRelease", 140 }, { "opDRatio", 2 }, { "opDOut", 0 }, { "opDAttack", 50 }, { "opDDecay", 400 },
            { "opDSustain", 0.7f }, { "opDRelease", 140 }, { "opDBreath", 1.0f }, { "opDKey", -0.3f }, { "fmBA", 0.28f }, { "fmBB", 0.15f },
            { "fmDC", 0.18f }, { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoRate", 5.0f }, { "lfoToPitch", 0.006f }, { "lfoDelay", 300 },
            { "glideMode", 1 }, { "glide", 40 }, { "reverb", 0.4f }, { "delayOn", 1 }, { "delayTime", 312.5f }, { "delayFeedback", 0.2f },
            { "delayMix", 0.1f }, { "octave", -1 } },
          0, {} },

        { "Saxophone",   // a breathy alto sax: FM reed with feedback, the Vowel filter following breath
          { { "osc2On", 1 }, { "osc2Fm", 1 }, { "osc2Level", 1.0f }, { "osc3On", 0 }, { "osc3Fm", 1 }, { "osc3Level", 0.6f }, { "opARatio", 1 },
            { "opAOut", 1 }, { "opAAttack", 25 }, { "opADecay", 400 }, { "opASustain", 1 }, { "opARelease", 120 }, { "opBRatio", 1 }, { "opBOut", 0 },
            { "opBAttack", 40 }, { "opBDecay", 400 }, { "opBSustain", 0.8f }, { "opBRelease", 120 }, { "opBBreath", 1.0f }, { "opBKey", -0.2f },
            { "fmBA", 0.4f }, { "fmBB", 0.45f }, { "noiseLevel", 0.05f }, { "filterOn", 1 }, { "filterType", 5 }, { "cutoff", 700 },
            { "resonance", 0.4f }, { "keyTrack", 0.5f }, { "breathCutoff", 0.45f }, { "grit", 0.15f }, { "lfoOn", 1 }, { "lfoShape", 0 },
            { "lfoRate", 5.2f }, { "lfoToPitch", 0.01f }, { "lfoDelay", 300 }, { "glideMode", 1 }, { "glide", 40 }, { "ampAttack", 20 },
            { "ampSustain", 1 }, { "ampRelease", 120 }, { "reverb", 0.25f }, { "octave", 0 } },
          0, {} },

        { "Trombone",   // a slidey trombone: long glide between legato notes
          { { "osc2On", 1 }, { "osc2Fm", 1 }, { "osc2Level", 1.0f }, { "osc3On", 1 }, { "osc3Fm", 1 }, { "osc3Level", 0.6f }, { "osc3Detune", 6 },
            { "opARatio", 1 }, { "opAOut", 1 }, { "opAAttack", 30 }, { "opADecay", 500 }, { "opASustain", 1 }, { "opARelease", 140 },
            { "opBRatio", 1 }, { "opBOut", 0 }, { "opBAttack", 60 }, { "opBDecay", 500 }, { "opBSustain", 0.85f }, { "opBRelease", 140 },
            { "opBBreath", 0.9f }, { "opBKey", -0.25f }, { "opCRatio", 1 }, { "opCOut", 1 }, { "opCAttack", 35 }, { "opCDecay", 500 },
            { "opCSustain", 1 }, { "opCRelease", 140 }, { "opDRatio", 2 }, { "opDOut", 0 }, { "opDAttack", 50 }, { "opDDecay", 400 },
            { "opDSustain", 0.7f }, { "opDRelease", 140 }, { "opDBreath", 1.0f }, { "opDKey", -0.3f }, { "fmBA", 0.36f }, { "fmBB", 0.15f },
            { "fmDC", 0.3f }, { "lfoOn", 1 }, { "lfoShape", 0 }, { "lfoRate", 5.0f }, { "lfoToPitch", 0.006f }, { "lfoDelay", 300 },
            { "glideMode", 1 }, { "glide", 160 }, { "reverb", 0.25f }, { "delayOn", 1 }, { "delayTime", 312.5f }, { "delayFeedback", 0.2f },
            { "delayMix", 0.1f }, { "octave", -1 } },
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
            { "drive", 0.4f }, { "keyTrack", 0.3f }, { "breathCutoff", 0.2f }, { "glideMode", 2 }, { "glide", 180 }, { "lfoOn", 1 }, { "lfoShape", 3 },
            { "lfoRate", 6.5f }, { "lfoToPw", 0.5f }, { "ampAttack", 8 }, { "ampRelease", 200 }, { "flangerOn", 1 }, { "flangerRate", 0.3f },
            { "flangerDepth", 0.8f }, { "flangerFeedback", 0.6f }, { "flangerMix", 0.5f }, { "reverb", 0.2f }, { "octave", 0 } },
          0, {} },

        { "Acid 303",   // squelchy acid bass: a resonant ladder snapping shut; slide by overlapping notes
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc3On", 0 }, { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 260 }, { "resonance", 0.82f },
            { "drive", 0.5f }, { "keyTrack", 0.3f }, { "breathCutoff", 0.35f }, { "fltEnvAmount", 0.6f }, { "fltAttack", 1 }, { "fltDecay", 180 },
            { "fltSustain", 0.0f }, { "ampAttack", 1 }, { "ampDecay", 300 }, { "ampSustain", 0.8f }, { "ampRelease", 40 }, { "glideMode", 1 },
            { "glide", 60 }, { "grit", 0.2f }, { "delayOn", 1 }, { "delayTime", 312.5f }, { "delayFeedback", 0.3f }, { "delayMix", 0.15f },
            { "octave", -1 } },
          0, {} },

        { "Moog Lead",   // a fat mono lead: saw and square through the ladder, glide on slurs
          { { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.6f }, { "osc3Detune", 7 }, { "filterOn", 1 },
            { "filterType", 0 }, { "cutoff", 900 }, { "resonance", 0.35f }, { "drive", 0.45f }, { "keyTrack", 0.5f }, { "breathCutoff", 0.45f },
            { "fltEnvAmount", 0.3f }, { "fltDecay", 400 }, { "fltSustain", 0.5f }, { "glideMode", 1 }, { "glide", 70 }, { "lfoOn", 1 },
            { "lfoShape", 0 }, { "lfoRate", 5.5f }, { "lfoToPitch", 0.01f }, { "lfoDelay", 400 }, { "ampAttack", 3 }, { "ampRelease", 120 },
            { "delayOn", 1 }, { "delayTime", 312.5f }, { "delayFeedback", 0.25f }, { "delayMix", 0.12f }, { "octave", 0 } },
          0, {} },

        { "DX7 E.Piano",   // the classic 80s FM electric piano: a soft body and a bell-like tine that fades fast
          { { "osc2On", 1 }, { "osc2Fm", 1 }, { "osc2Level", 1.0f }, { "osc3On", 1 }, { "osc3Fm", 1 }, { "osc3Level", 0.6f }, { "opARatio", 1 },
            { "opAOut", 1 }, { "opAAttack", 0.5f }, { "opADecay", 2600 }, { "opASustain", 0.1f }, { "opARelease", 500 }, { "opBRatio", 1 },
            { "opBOut", 0 }, { "opBAttack", 0.5f }, { "opBDecay", 1200 }, { "opBSustain", 0.1f }, { "opBRelease", 400 }, { "opBBreath", 0.6f },
            { "opBKey", -0.3f }, { "opCRatio", 1 }, { "opCOut", 0.6f }, { "opCAttack", 0.5f }, { "opCDecay", 900 }, { "opCSustain", 0 },
            { "opCRelease", 300 }, { "opDRatio", 14 }, { "opDOut", 0 }, { "opDAttack", 0.5f }, { "opDDecay", 90 }, { "opDSustain", 0 },
            { "opDRelease", 60 }, { "opDBreath", 0.8f }, { "opDKey", -0.5f }, { "fmBA", 0.32f }, { "fmDC", 0.38f }, { "lfoOn", 1 }, { "lfoShape", 0 },
            { "lfoRate", 4.8f }, { "lfoToAmp", 0.15f }, { "ampAttack", 0.5f }, { "ampDecay", 2600 }, { "ampSustain", 0.1f }, { "ampRelease", 500 },
            { "flangerOn", 1 }, { "flangerRate", 0.4f }, { "flangerDepth", 0.3f }, { "flangerFeedback", 0.0f }, { "flangerMix", 0.3f },
            { "reverb", 0.25f }, { "octave", 0 } },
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
            { "ampAttack", 1 }, { "ampDecay", 1400 }, { "ampSustain", 0.55f }, { "ampRelease", 220 }, { "glideMode", 1 }, { "glide", 90 },
            { "octave", -1 } },
          0, {} },

        { "PWM Strings",   // string-machine strings: two pulses with their widths swept by the LFO
          { { "osc2On", 1 }, { "osc2Wave", 3 }, { "osc2Spread", 12 }, { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Semis", 12 }, { "osc3Level", 0.5f },
            { "pulseWidth", 0.5f }, { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 3200 }, { "resonance", 0.1f }, { "keyTrack", 0.4f },
            { "breathCutoff", 0.25f }, { "lfoOn", 1 }, { "lfoShape", 1 }, { "lfoRate", 0.8f }, { "lfoToPw", 0.8f }, { "ampAttack", 250 },
            { "ampDecay", 600 }, { "ampSustain", 0.9f }, { "ampRelease", 600 }, { "flangerOn", 1 }, { "flangerRate", 0.3f }, { "flangerDepth", 0.6f },
            { "flangerFeedback", 0.2f }, { "flangerMix", 0.4f }, { "reverb", 0.35f }, { "octave", 0 } },
          0, {} },
    };
    return presets;
}

} // namespace skweepy
