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
    // wave menu: 0 Sine, 1 Triangle, 2 Saw, 3 Square, 4 Custom
    // filter menu: 0 Ladder 24 dB, 1 Low-pass 12 dB, 2 Band-pass, 3 High-pass, 4 Notch
    // glide menu: 0 Controller, 1 Legato, 2 Always
    static const std::vector<FactoryPreset> presets
    {
        { "Bassist",       // the classic three-oscillator ladder-filter bass; breath opens the filter
          { { "osc1Wave", 2 }, { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 0.8f }, { "osc2Detune", 8 },
            { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.6f }, { "osc3Semis", -12 }, { "octave", -2 },
            { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 110 }, { "resonance", 0.28f }, { "drive", 0.45f },
            { "keyTrack", 0.35f }, { "breathCutoff", 0.5f }, { "fltEnvAmount", 0.4f },
            { "fltAttack", 1 }, { "fltDecay", 220 }, { "fltSustain", 0.15f }, { "fltRelease", 120 },
            { "ampAttack", 2 }, { "ampDecay", 300 }, { "ampSustain", 1 }, { "ampRelease", 60 }, { "glide", 120 } },
          0,
          { { 0, "cutoff", 0.35f }, { 0, "resonance", 0.3f }, { 1, "drive", 0.5f } } },

        { "Bassist Pluck", // same family, short filter envelope for tongued lines
          { { "osc1Wave", 2 }, { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.7f }, { "osc3Semis", -12 }, { "octave", -2 },
            { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 90 }, { "resonance", 0.35f }, { "drive", 0.5f },
            { "keyTrack", 0.3f }, { "breathCutoff", 0.3f }, { "fltEnvAmount", 0.7f },
            { "fltAttack", 1 }, { "fltDecay", 140 }, { "fltSustain", 0 }, { "fltRelease", 100 },
            { "ampAttack", 1 }, { "ampDecay", 400 }, { "ampSustain", 0.6f }, { "ampRelease", 70 } },
          0,
          { { 0, "fltEnvAmount", 0.3f }, { 0, "fltDecay", 0.25f } } },

        { "Deep Sub",
          { { "osc1Wave", 0 }, { "osc3On", 1 }, { "osc3Wave", 1 }, { "osc3Level", 0.5f }, { "osc3Semis", -12 }, { "octave", -2 },
            { "ampAttack", 6 }, { "ampRelease", 120 } },
          0, {} },

        { "Rubber Band",
          { { "osc1Wave", 3 }, { "pulseWidth", 0.42f }, { "octave", -1 },
            { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 180 }, { "resonance", 0.62f }, { "drive", 0.3f },
            { "breathCutoff", 0.35f }, { "fltEnvAmount", 0.55f }, { "fltDecay", 160 }, { "fltSustain", 0 },
            { "glideMode", 1 }, { "glide", 60 } },
          0,
          { { 0, "resonance", 0.3f } } },

        { "Skweep Lead",   // resonant sweep that follows the breath
          { { "osc1Wave", 2 }, { "osc2On", 1 }, { "osc2Wave", 3 }, { "osc2Level", 0.4f }, { "osc2Semis", 12 },
            { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 400 }, { "resonance", 0.72f }, { "drive", 0.3f },
            { "breathCutoff", 0.45f }, { "fltEnvAmount", 0.3f }, { "fltDecay", 400 }, { "keyTrack", 0.7f },
            { "glideMode", 1 }, { "glide", 90 },
            { "delayOn", 1 }, { "delayTime", 330 }, { "delayFeedback", 0.3f }, { "delayMix", 0.22f }, { "reverb", 0.15f } },
          0,
          { { 0, "cutoff", 0.4f }, { 1, "delayMix", 0.5f } } },

        { "Breath Lead",
          { { "osc1Wave", 2 }, { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 0.6f }, { "osc2Detune", -7 }, { "noiseLevel", 0.12f },
            { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 500 }, { "resonance", 0.2f }, { "breathCutoff", 0.6f }, { "keyTrack", 0.6f },
            { "delayOn", 1 }, { "delayTime", 380 }, { "delayFeedback", 0.3f }, { "delayMix", 0.2f }, { "reverb", 0.25f } },
          0, {} },

        { "Hollow Reed",
          { { "osc1Wave", 3 }, { "pulseWidth", 0.28f }, { "noiseLevel", 0.08f },
            { "filterOn", 1 }, { "filterType", 2 }, { "cutoff", 900 }, { "resonance", 0.35f }, { "breathCutoff", 0.25f }, { "keyTrack", 0.8f },
            { "ampAttack", 12 }, { "reverb", 0.2f } },
          0, {} },

        { "Jet Stream",    // flanger showcase
          { { "osc1Wave", 2 }, { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 0.8f }, { "osc2Detune", 12 },
            { "filterOn", 1 }, { "filterType", 1 }, { "cutoff", 1500 }, { "resonance", 0.15f }, { "breathCutoff", 0.35f },
            { "flangerOn", 1 }, { "flangerRate", 0.2f }, { "flangerDepth", 0.8f }, { "flangerFeedback", 0.7f }, { "flangerMix", 0.5f },
            { "reverb", 0.3f } },
          0,
          { { 0, "flangerRate", 0.4f }, { 1, "flangerFeedback", 0.25f } } },

        { "Drawn Organ",   // uses the wave editor: open it and redraw the wave
          { { "osc1Wave", 4 }, { "osc2On", 1 }, { "osc2Wave", 4 }, { "osc2Level", 0.4f }, { "osc2Semis", 12 },
            { "ampAttack", 8 }, { "ampRelease", 120 }, { "reverb", 0.25f } },
          1, {} },

        { "Random Flange", // a randomly rolled patch (triangle, saw a fifth up, square sub, resonant ladder) through the flanger
          { { "osc1Wave", 1 }, { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 0.4f }, { "osc2Semis", 7 }, { "osc2Detune", 13 },
            { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.37f }, { "osc3Semis", -12 }, { "pulseWidth", 0.2f }, { "noiseLevel", 0.05f },
            { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 800 }, { "resonance", 0.49f }, { "breathCutoff", 0.35f },
            { "fltEnvAmount", 0.38f }, { "fltDecay", 501 }, { "ampAttack", 23 }, { "ampRelease", 238 },
            { "glideMode", 1 }, { "glide", 115 },
            { "flangerOn", 1 }, { "flangerRate", 0.44f }, { "flangerDepth", 0.75f }, { "flangerFeedback", 0.48f }, { "flangerMix", 0.5f },
            { "reverb", 0.29f } },
          0,
          { { 0, "flangerRate", 0.4f }, { 1, "cutoff", 0.4f } } },

        { "Grit Flange",   // gritty: hard-detuned saws and a square sub, the ladder overdriven, noise for grain, a slow metallic flanger
          { { "osc1Wave", 2 }, { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 0.85f }, { "osc2Detune", -22 },
            { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.6f }, { "osc3Semis", -12 }, { "pulseWidth", 0.3f },
            { "noiseLevel", 0.14f }, { "octave", -1 },
            { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 650 }, { "resonance", 0.55f }, { "drive", 1.0f },
            { "keyTrack", 0.4f }, { "breathCutoff", 0.45f }, { "fltEnvAmount", 0.35f },
            { "fltAttack", 1 }, { "fltDecay", 260 }, { "fltSustain", 0.3f },
            { "ampAttack", 3 }, { "ampRelease", 120 }, { "glideMode", 1 }, { "glide", 70 },
            { "flangerOn", 1 }, { "flangerRate", 0.12f }, { "flangerDepth", 0.9f }, { "flangerFeedback", 0.8f }, { "flangerMix", 0.55f },
            { "reverb", 0.12f } },
          0,
          { { 0, "drive", 0.0f }, { 0, "resonance", 0.3f }, { 1, "flangerFeedback", 0.15f } } },
    };
    return presets;
}

} // namespace skweepy
