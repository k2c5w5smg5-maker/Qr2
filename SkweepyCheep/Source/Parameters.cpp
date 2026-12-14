#include "Parameters.h"
#include "LoudnessControl.h"

#include "wt/WtLibrary.h"

using namespace juce;

namespace skweepy
{

const StringArray& waveNames()         { static const StringArray n { "Sine", "Triangle", "Saw", "Square", "Custom" }; return n; }
const StringArray& wavetableNames()    { static const StringArray n = [] { StringArray a; for (auto& t : wt::Library::names()) a.add (String (t)); return a; }(); return n; }
const StringArray& filterTypeNames()   { static const StringArray n { "Ladder 24 dB", "Low-pass 12 dB", "Band-pass", "High-pass", "Notch", "Vowel" }; return n; }
const StringArray& breathSourceNames() { static const StringArray n { "Auto", "CC2 Breath", "CC11 Expression", "CC7 Volume", "CC1 Mod Wheel", "CC74 Brightness", "Aftertouch", "CC20 (UNO)" }; return n; }
const StringArray& dynamicsNames()     { static const StringArray n { "Auto", "Breath", "Velocity" }; return n; }
const StringArray& mpeModeNames()      { static const StringArray n { "Auto", "Off", "On" }; return n; }
const StringArray& glideModeNames()    { static const StringArray n { "Controller", "Legato", "Always" }; return n; }
const StringArray& lfoShapeNames()     { static const StringArray n { "Sine", "Triangle", "Saw Down", "Saw Up", "Square", "Random" }; return n; }
const StringArray& lfoSyncNames()      { static const StringArray n { "Free", "2 Bars", "1 Bar", "1/2", "1/4", "1/8", "1/8 T", "1/16", "1/16 T", "1/32" }; return n; }

String oscParam (int oscIndex, const char* suffix)   { return "osc" + String (oscIndex + 1) + suffix; }

String macroParam (int macroIndex)                  { return "macro" + String (macroIndex + 1); }

String envParam (int oscIndex, int envIndex, const char* suffix)
{
    return "osc" + String (oscIndex + 1) + "Env" + String (envIndex + 1) + suffix;
}

bool isLegacyEnvelopeParam (const String& paramId)
{
    return paramId == "fltAttack" || paramId == "fltDecay" || paramId == "fltSustain" || paramId == "fltRelease"
        || paramId == "fltEnvAmount" || paramId == "osc1Sweep";
}

const StringArray& envTargetNames()
{
    static const StringArray names { "Off", "Cutoff", "Resonance", "Pitch", "Level", "Growl", "Position" };
    return names;
}

namespace
{
    using Layout = AudioProcessorValueTreeState::ParameterLayout;
    using TextFn = std::function<String (float, int)>;

    NormalisableRange<float> skewed (float lo, float hi, float centre)
    {
        NormalisableRange<float> r (lo, hi);
        r.setSkewForCentre (centre);
        return r;
    }

    String percent (float v, int)      { return String (roundToInt (v * 100.0f)) + " %"; }
    String signedPercent (float v, int){ const int p = roundToInt (v * 100.0f); return (p > 0 ? "+" : "") + String (p) + " %"; }
    String semitones (float v, int)    { const int s = roundToInt (v); return (s > 0 ? "+" : "") + String (s) + " st"; }
    String plainSemitones (float v, int) { return String (roundToInt (v)) + " st"; }
    String cents (float v, int)        { return String (v, 1) + " ct"; }
    String octaves (float v, int)      { const int o = roundToInt (v); return (o > 0 ? "+" : "") + String (o) + " oct"; }
    String hertz (float v, int)        { return v >= 1000.0f ? String (v / 1000.0f, 2) + " kHz" : (v >= 100.0f ? String (roundToInt (v)) : String (v, 1)) + " Hz"; }
    String rateHz (float v, int)       { return String (v, 2) + " Hz"; }
    String ratio (float v, int)        { return String (v, 1) + " : 1"; }
    String decibels (float v, int)     { return String (v, 1) + " dB"; }
    String curve (float v, int)        { return String (v, 2); }
    String millis (float v, int)
    {
        if (v >= 1000.0f) return String (v / 1000.0f, 2) + " s";
        return (v >= 100.0f ? String (roundToInt (v)) : String (v, 1)) + " ms";
    }

    void addFloat (Layout& l, const String& paramId, const String& name, NormalisableRange<float> range, float def, TextFn text)
    {
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { paramId, 1 }, name, range, def,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction (std::move (text))));
    }

    void addChoice (Layout& l, const char* paramId, const String& name, const StringArray& choices, int def)
    {
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { paramId, 1 }, name, choices, def));
    }

    void addBool (Layout& l, const char* paramId, const String& name, bool def)
    {
        l.add (std::make_unique<AudioParameterBool> (ParameterID { paramId, 1 }, name, def));
    }
}

// Defaults here ARE the "Init" patch: one plain sine, filter and effects off.
Layout createParameterLayout()
{
    Layout l;
    const NormalisableRange<float> unit (0.0f, 1.0f);

    // Oscillator 1 (the tongue) is the wavetable synth, switched off in Init. Oscillator 2 (the left angel) is the plain
    // sine of the Init sound; oscillator 3 (the right angel) is ready-made but switched off.
    struct OscDefault { bool on; int wave; float level, semis; };
    const OscDefault oscDefaults[numOscillators] = { { false, 0, 1.0f, 0.0f }, { true, 0, 1.0f, 0.0f }, { false, 3, 0.7f, -12.0f } };
    for (int i = 0; i < numOscillators; ++i)
    {
        const String n = "Osc " + String (i + 1) + " ";
        const auto& d = oscDefaults[i];
        l.add (std::make_unique<AudioParameterBool>   (ParameterID { oscParam (i, "On"), 1 },   n + "On", d.on));
        if (i == 0)      // the wavetable synth: a table, the position through it, and up to four detuned voices
        {
            l.add (std::make_unique<AudioParameterChoice> (ParameterID { id::osc1Table, 1 }, n + "Wavetable", wavetableNames(), 0));
            addFloat (l, id::osc1Position, n + "Position", unit, 0.0f, percent);
            l.add (std::make_unique<AudioParameterInt> (ParameterID { id::osc1Voices, 1 }, n + "Voices", 1, 4, 1));
        }
        else
            l.add (std::make_unique<AudioParameterChoice> (ParameterID { oscParam (i, "Wave"), 1 }, n + "Wave", waveNames(), d.wave));
        l.add (std::make_unique<AudioParameterFloat>  (ParameterID { oscParam (i, "Level"), 1 }, n + "Level", unit, d.level,
                                                       AudioParameterFloatAttributes().withStringFromValueFunction (percent)));
        l.add (std::make_unique<AudioParameterFloat>  (ParameterID { oscParam (i, "Semis"), 1 }, n + "Pitch", NormalisableRange<float> (-24.0f, 24.0f, 1.0f), d.semis,
                                                       AudioParameterFloatAttributes().withStringFromValueFunction (semitones)));
        l.add (std::make_unique<AudioParameterFloat>  (ParameterID { oscParam (i, "Detune"), 1 }, n + "Fine", NormalisableRange<float> (-50.0f, 50.0f), 0.0f,
                                                       AudioParameterFloatAttributes().withStringFromValueFunction (cents)));
        // Spread: the angels' detuned twin, or the spread of the wavetable synth's voices
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { oscParam (i, "Spread"), 1 }, n + "Spread", NormalisableRange<float> (0.0f, 50.0f),
                                                      i == 0 ? 12.0f : 0.0f, AudioParameterFloatAttributes().withStringFromValueFunction (cents)));
    }
    addFloat  (l, id::pulseWidth, "Pulse Width",   { 0.05f, 0.95f }, 0.5f, percent);
    addFloat  (l, id::noiseLevel, "Noise Level",   unit, 0.0f, percent);
    addFloat  (l, id::octave,     "Octave",        { -3.0f, 3.0f, 1.0f }, 0.0f, octaves);

    addBool   (l, id::filterOn,   "Filter On",     false);
    addChoice (l, id::filterType, "Filter Type",   filterTypeNames(), 0);
    addFloat  (l, id::cutoff,     "Cutoff",        skewed (20.0f, 18000.0f, 1000.0f), 1200.0f, hertz);
    addFloat  (l, id::resonance,  "Resonance",     unit, 0.2f, percent);
    addFloat  (l, id::drive,      "Filter Drive",  unit, 0.15f, percent);
    addFloat  (l, id::keyTrack,   "Key Tracking",  unit, 0.5f, percent);
    addFloat  (l, id::breathCutoff, "Breath to Cutoff", unit, 0.4f, percent);

    // each oscillator's four grid envelopes: what each moves and how far (the shapes are sound content, not parameters).
    // The defaults offer one of each kind, all at 0: Cutoff, Pitch, Growl, then Position (the tongue) or Level (the angels).
    for (int i = 0; i < numOscillators; ++i)
        for (int e = 0; e < numEnvelopes; ++e)
        {
            const String n = "Osc " + String (i + 1) + " Env " + String (e + 1) + " ";
            const int def[] = { 1, 3, 5, i == 0 ? 6 : 4 };
            l.add (std::make_unique<AudioParameterChoice> (ParameterID { envParam (i, e, "Target"), 1 }, n + "Target", envTargetNames(), def[e]));
            addFloat (l, envParam (i, e, "Amount"), n + "Amount", { -1.0f, 1.0f }, 0.0f, signedPercent);
        }

    addFloat  (l, id::ampAttack,  "Amp Attack",     skewed (0.5f, 5000.0f, 100.0f), 3.0f, millis);
    addFloat  (l, id::ampDecay,   "Amp Decay",      skewed (2.0f, 10000.0f, 400.0f), 200.0f, millis);
    addFloat  (l, id::ampSustain, "Amp Sustain",    unit, 1.0f, percent);
    addFloat  (l, id::ampRelease, "Amp Release",    skewed (2.0f, 10000.0f, 400.0f), 80.0f, millis);

    addChoice (l, id::breathSource, "Breath Source", breathSourceNames(), 0);
    addChoice (l, id::dynamics,     "Dynamics",      dynamicsNames(), 0);
    addFloat  (l, id::breathCurve,  "Breath Curve",  skewed (0.3f, 3.0f, 1.0f), 1.0f, curve);
    addFloat  (l, id::breathSmooth, "Breath Smoothing", skewed (1.0f, 60.0f, 12.0f), 3.0f, millis);   // 3 ms: breath is heard within 3 ms
    addChoice (l, id::mpeMode,      "MPE",           mpeModeNames(), 0);
    addFloat  (l, id::mpeBendRange, "MPE Note Bend Range", { 1.0f, 96.0f, 1.0f }, 48.0f, plainSemitones);

    addChoice (l, id::glideMode,  "Glide Mode",     glideModeNames(), 0);
    addFloat  (l, id::glide,      "Glide Time",     skewed (0.0f, 2000.0f, 200.0f), 250.0f, millis);
    addFloat  (l, id::bendRange,  "Bend Range",     { 0.0f, 24.0f, 1.0f }, 2.0f, plainSemitones);
    addFloat  (l, id::vibRate,    "Vibrato Rate",   { 0.5f, 12.0f }, 5.5f, rateHz);
    addFloat  (l, id::vibDepth,   "Vibrato Depth",  { 0.0f, 100.0f }, 35.0f, cents);

    addBool   (l, id::lfoOn,        "LFO On",         false);
    addChoice (l, id::lfoShape,     "LFO Shape",      lfoShapeNames(), 0);
    addFloat  (l, id::lfoRate,      "LFO Rate",       skewed (0.05f, 20.0f, 2.0f), 2.0f, rateHz);
    addChoice (l, id::lfoSync,      "LFO Sync",       lfoSyncNames(), 0);
    addBool   (l, id::lfoRetrigger, "LFO Retrigger",  false);
    addFloat  (l, id::lfoToCutoff,  "LFO to Cutoff",  { -1.0f, 1.0f }, 0.0f, signedPercent);
    addFloat  (l, id::lfoToPitch,   "LFO to Pitch",   { -1.0f, 1.0f }, 0.0f, signedPercent);
    addFloat  (l, id::lfoToAmp,     "LFO to Volume",  unit, 0.0f, percent);
    addFloat  (l, id::lfoToPw,      "LFO to Pulse Width", unit, 0.0f, percent);
    addFloat  (l, id::lfoToFm,      "LFO to Growl",   { -1.0f, 1.0f }, 0.0f, signedPercent);

    addFloat  (l, id::fmAmount,     "Growl",          unit, 0.0f, percent);
    addFloat  (l, id::fmRatio,      "Growl Ratio",    { 0.5f, 8.0f, 0.5f }, 2.0f, ratio);
    addFloat  (l, id::grit,         "Grit",           unit, 0.0f, percent);

    addFloat  (l, id::lfoDelay,     "LFO Delay",      skewed (0.0f, 3000.0f, 400.0f), 0.0f, millis);

    // polyphony (the tongue and angel II play every held key) and the mod wheel
    addBool   (l, id::poly,         "Poly",           true);
    addFloat  (l, id::modWheel,     "Mod Wheel",      unit, 0.0f, percent);
    addFloat  (l, id::modToLfo,     "Wheel to LFO",   unit, 0.0f, percent);
    addFloat  (l, id::modToCutoff,  "Wheel to Cutoff", { -1.0f, 1.0f }, 0.0f, signedPercent);
    addFloat  (l, id::modToFm,      "Wheel to Growl", unit, 0.0f, percent);


    addBool   (l, id::flangerOn,       "Flanger On",       false);
    addFloat  (l, id::flangerRate,     "Flanger Rate",     skewed (0.05f, 8.0f, 0.8f), 0.35f, rateHz);
    addFloat  (l, id::flangerDepth,    "Flanger Depth",    unit, 0.6f, percent);
    addFloat  (l, id::flangerFeedback, "Flanger Feedback", { -0.95f, 0.95f }, 0.5f, signedPercent);
    addFloat  (l, id::flangerMix,      "Flanger Mix",      unit, 0.5f, percent);

    addBool   (l, id::delayOn,       "Delay On",       false);
    addFloat  (l, id::delayTime,     "Delay Time",     skewed (20.0f, 1500.0f, 350.0f), 350.0f, millis);
    addFloat  (l, id::delayFeedback, "Delay Feedback", { 0.0f, 0.95f }, 0.35f, percent);
    addFloat  (l, id::delayMix,      "Delay Mix",      unit, 0.3f, percent);

    addFloat  (l, id::reverb,     "Reverb",         unit, 0.0f, percent);
    addFloat  (l, id::gain,       "Master Volume",         { -36.0f, 6.0f }, -6.0f, decibels);

    for (int i = 0; i < numMacros; ++i)
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { macroParam (i), 1 }, "Macro " + String (i + 1), unit, 0.0f,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction (percent)));

    skweepy::LoudnessControl::addParameters (l);      // lufs_...: the player's loudness settings, the same in every plug-in
    return l;
}

} // namespace skweepy
