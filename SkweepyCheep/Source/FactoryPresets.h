// The built-in sounds. Anything a preset does not mention stays at its Init value.
#pragma once

#include <cmath>
#include <utility>
#include <vector>

#include "EditorHost.h"
#include "Parameters.h"

namespace skweepy
{

struct FactoryPreset
{
    const char* name;
    std::vector<std::pair<const char*, float>> values;     // parameter id -> value in real units (menus: item index)
    int drawnWave = 0;                                      // which shape to put in the wave editor (see factoryWave)
    std::vector<EditorHost::MacroMapping> macros;
};

// 0 = sine, 1 = drawbar-organ mix, 2 = hollow / formant shape
inline EditorHost::WaveShape factoryWave (int which)
{
    EditorHost::WaveShape shape {};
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
    };
    return presets;
}

} // namespace skweepy
