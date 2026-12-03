// Single source of truth for every automatable parameter: IDs, ranges, defaults, display text.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace skweepy
{

namespace id
{
    #define SKWEEPY_PARAM(name) inline constexpr const char* name = #name;

    // three oscillators, each with its own on/off switch
    SKWEEPY_PARAM (osc1On)   SKWEEPY_PARAM (osc1Level)  SKWEEPY_PARAM (osc1Semis)   SKWEEPY_PARAM (osc1Detune)  SKWEEPY_PARAM (osc1Spread)
    // oscillator 1 is a wavetable synth (Kiwibird's tables): table, position and up to four voices, spread apart by osc1Spread
    SKWEEPY_PARAM (osc1Table) SKWEEPY_PARAM (osc1Position) SKWEEPY_PARAM (osc1Voices)
    SKWEEPY_PARAM (osc2On)   SKWEEPY_PARAM (osc2Wave)   SKWEEPY_PARAM (osc2Level)   SKWEEPY_PARAM (osc2Semis)   SKWEEPY_PARAM (osc2Detune)
    SKWEEPY_PARAM (osc3On)   SKWEEPY_PARAM (osc3Wave)   SKWEEPY_PARAM (osc3Level)   SKWEEPY_PARAM (osc3Semis)   SKWEEPY_PARAM (osc3Detune)
    SKWEEPY_PARAM (pulseWidth)    SKWEEPY_PARAM (noiseLevel)   SKWEEPY_PARAM (octave)
    // filter
    SKWEEPY_PARAM (filterOn)      SKWEEPY_PARAM (filterType)   SKWEEPY_PARAM (cutoff)
    SKWEEPY_PARAM (resonance)     SKWEEPY_PARAM (drive)        SKWEEPY_PARAM (keyTrack)
    SKWEEPY_PARAM (breathCutoff)
    // the amp envelope (each oscillator's four grid envelopes: envParam below)
    SKWEEPY_PARAM (ampAttack)     SKWEEPY_PARAM (ampDecay)     SKWEEPY_PARAM (ampSustain)   SKWEEPY_PARAM (ampRelease)
    // breath / controller
    SKWEEPY_PARAM (breathSource)  SKWEEPY_PARAM (dynamics)     SKWEEPY_PARAM (breathCurve)  SKWEEPY_PARAM (breathSmooth)
    SKWEEPY_PARAM (mpeMode)       SKWEEPY_PARAM (mpeBendRange)
    // pitch
    SKWEEPY_PARAM (glideMode)     SKWEEPY_PARAM (glide)        SKWEEPY_PARAM (bendRange)
    SKWEEPY_PARAM (vibRate)       SKWEEPY_PARAM (vibDepth)
    // the LFO (wobble)
    SKWEEPY_PARAM (lfoOn)         SKWEEPY_PARAM (lfoShape)     SKWEEPY_PARAM (lfoRate)      SKWEEPY_PARAM (lfoSync)
    SKWEEPY_PARAM (lfoRetrigger)  SKWEEPY_PARAM (lfoToCutoff)  SKWEEPY_PARAM (lfoToPitch)   SKWEEPY_PARAM (lfoToAmp)
    SKWEEPY_PARAM (lfoToPw)       SKWEEPY_PARAM (lfoToFm)
    // growl tools: fmAmount is the Growl knob (a sine phase-modulating every oscillator), fmRatio its pitch, and grit
    SKWEEPY_PARAM (fmAmount)      SKWEEPY_PARAM (fmRatio)      SKWEEPY_PARAM (grit)
    SKWEEPY_PARAM (lfoDelay)
    // polyphony and the mod wheel
    SKWEEPY_PARAM (poly)          SKWEEPY_PARAM (modWheel)     SKWEEPY_PARAM (modToLfo)     SKWEEPY_PARAM (modToCutoff)
    SKWEEPY_PARAM (modToFm)
    // effects
    SKWEEPY_PARAM (flangerOn)     SKWEEPY_PARAM (flangerRate)  SKWEEPY_PARAM (flangerDepth)
    SKWEEPY_PARAM (flangerFeedback) SKWEEPY_PARAM (flangerMix)
    SKWEEPY_PARAM (delayOn)       SKWEEPY_PARAM (delayTime)    SKWEEPY_PARAM (delayFeedback) SKWEEPY_PARAM (delayMix)
    SKWEEPY_PARAM (reverb)        SKWEEPY_PARAM (gain)
    // macros (each can be mapped to any number of knobs)
    SKWEEPY_PARAM (macro1)        SKWEEPY_PARAM (macro2)       SKWEEPY_PARAM (macro3)       SKWEEPY_PARAM (macro4)

    #undef SKWEEPY_PARAM
}

// Choice lists. The index of each entry is what the engine sees, so only ever append.
const juce::StringArray& waveNames();          // Sine, Triangle, Saw, Square, Custom (drawn, or made from a sample): oscillators 2 and 3 (the angels)
const juce::StringArray& wavetableNames();     // Kiwibird's tables: oscillator 1, the tongue
const juce::StringArray& filterTypeNames();    // Ladder 24 dB, Low-pass 12 dB, Band-pass, High-pass, Notch, Vowel
const juce::StringArray& breathSourceNames();  // Auto, CC2 Breath, CC11 Expression, CC7 Volume, CC1 Mod Wheel, CC74 Brightness, Aftertouch, CC20 (UNO)
const juce::StringArray& dynamicsNames();      // Auto, Breath, Velocity
const juce::StringArray& mpeModeNames();       // Auto, Off, On
const juce::StringArray& lfoShapeNames();      // Sine, Triangle, Saw Down, Saw Up, Square, Random
const juce::StringArray& lfoSyncNames();       // Free, 2 Bars, 1 Bar, 1/2, 1/4, 1/8, 1/8 T, 1/16, 1/16 T, 1/32
const juce::StringArray& glideModeNames();     // Controller (bite / CC5+CC65), Legato, Always
const juce::StringArray& envTargetNames();     // Off, Cutoff, Resonance, Pitch, Level, Growl, Position (see EnvTarget)

inline constexpr int numOscillators = 3;
inline constexpr int numMacros = 4;

// Parameter id helpers for the numbered groups: oscParam (2, "Wave") == "osc2Wave", macroParam (0) == "macro1".
juce::String oscParam (int oscIndex, const char* suffix);

juce::String macroParam (int macroIndex);

// Each oscillator's four grid envelopes: envParam (1, 0, "Amount") == "osc2Env1Amount". Suffixes: "Target", "Amount".
inline constexpr int numEnvelopes = 4;
juce::String envParam (int oscIndex, int envIndex, const char* suffix);

// Parameters of older versions that a sound may still carry; they are turned into envelopes when it loads.
bool isLegacyEnvelopeParam (const juce::String& paramId);   // fltAttack, fltDecay, fltSustain, fltRelease, fltEnvAmount, osc1Sweep

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

} // namespace skweepy
