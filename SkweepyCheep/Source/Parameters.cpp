#include "Parameters.h"

using namespace juce;

namespace skweepy
{

const StringArray& waveNames()         { static const StringArray n { "Sine", "Triangle", "Saw", "Square", "Custom" }; return n; }
const StringArray& samplerWaveNames()  { static const StringArray n { "Sine", "Triangle", "Saw", "Square", "Custom", "Sample" }; return n; }
const StringArray& filterTypeNames()   { static const StringArray n { "Ladder 24 dB", "Low-pass 12 dB", "Band-pass", "High-pass", "Notch", "Vowel" }; return n; }
const StringArray& breathSourceNames() { static const StringArray n { "Auto", "CC2 Breath", "CC11 Expression", "CC7 Volume", "CC1 Mod Wheel", "CC74 Brightness", "Aftertouch", "CC20 (UNO)" }; return n; }
const StringArray& dynamicsNames()     { static const StringArray n { "Auto", "Breath", "Velocity" }; return n; }
const StringArray& mpeModeNames()      { static const StringArray n { "Auto", "Off", "On" }; return n; }
const StringArray& glideModeNames()    { static const StringArray n { "Controller", "Legato", "Always" }; return n; }
const StringArray& lfoShapeNames()     { static const StringArray n { "Sine", "Triangle", "Saw Down", "Saw Up", "Square", "Random" }; return n; }
const StringArray& lfoSyncNames()      { static const StringArray n { "Free", "2 Bars", "1 Bar", "1/2", "1/4", "1/8", "1/8 T", "1/16", "1/16 T", "1/32" }; return n; }

String oscParam (int oscIndex, const char* suffix)   { return "osc" + String (oscIndex + 1) + suffix; }

String opParam (int op, const char* suffix)     { return "op" + String::charToString ((juce_wchar) ('A' + op)) + suffix; }
String fmMatrixParam (int from, int to)        { return "fm" + String::charToString ((juce_wchar) ('A' + from)) + String::charToString ((juce_wchar) ('A' + to)); }
String macroParam (int macroIndex)                  { return "macro" + String (macroIndex + 1); }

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
    String noteName (float v, int)     { return MidiMessage::getMidiNoteName (roundToInt (v), true, true, 4); }
    String signedPercent (float v, int){ const int p = roundToInt (v * 100.0f); return (p > 0 ? "+" : "") + String (p) + " %"; }
    String semitones (float v, int)    { const int s = roundToInt (v); return (s > 0 ? "+" : "") + String (s) + " st"; }
    String plainSemitones (float v, int) { return String (roundToInt (v)) + " st"; }
    String cents (float v, int)        { return String (v, 1) + " ct"; }
    String octaves (float v, int)      { const int o = roundToInt (v); return (o > 0 ? "+" : "") + String (o) + " oct"; }
    String hertz (float v, int)        { return v >= 1000.0f ? String (v / 1000.0f, 2) + " kHz" : (v >= 100.0f ? String (roundToInt (v)) : String (v, 1)) + " Hz"; }
    String rateHz (float v, int)       { return String (v, 2) + " Hz"; }
    String ratio (float v, int)        { return String (v, 1) + " : 1"; }
    String perSecond (float v, int)    { return String (v, v < 10.0f ? 1 : 0) + " /s"; }
    String timesSpeed (float v, int)   { return std::abs (v) < 0.005f ? String ("frozen") : String (v, 2) + " x"; }
    String decibels (float v, int)     { return String (v, 1) + " dB"; }
    String curve (float v, int)        { return String (v, 2); }
    String millis (float v, int)
    {
        if (v >= 1000.0f) return String (v / 1000.0f, 2) + " s";
        return (v >= 100.0f ? String (roundToInt (v)) : String (v, 1)) + " ms";
    }

    void addFloat (Layout& l, const char* paramId, const String& name, NormalisableRange<float> range, float def, TextFn text)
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

    // Oscillator 1 is the sampler (the eye): off until a recording is loaded. Oscillator 2 (the left angel) is the plain
    // sine of the Init sound; oscillator 3 (the right angel) is ready-made but switched off.
    struct OscDefault { bool on; int wave; float level, semis; };
    const OscDefault oscDefaults[numOscillators] = { { false, 5, 1.0f, 0.0f }, { true, 0, 1.0f, 0.0f }, { false, 3, 0.7f, -12.0f } };
    for (int i = 0; i < numOscillators; ++i)
    {
        const String n = "Osc " + String (i + 1) + " ";
        const auto& d = oscDefaults[i];
        l.add (std::make_unique<AudioParameterBool>   (ParameterID { oscParam (i, "On"), 1 },   n + "On", d.on));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { oscParam (i, "Wave"), 1 }, n + "Wave", i == 0 ? samplerWaveNames() : waveNames(), d.wave));
        l.add (std::make_unique<AudioParameterFloat>  (ParameterID { oscParam (i, "Level"), 1 }, n + "Level", unit, d.level,
                                                       AudioParameterFloatAttributes().withStringFromValueFunction (percent)));
        l.add (std::make_unique<AudioParameterFloat>  (ParameterID { oscParam (i, "Semis"), 1 }, n + "Pitch", NormalisableRange<float> (-24.0f, 24.0f, 1.0f), d.semis,
                                                       AudioParameterFloatAttributes().withStringFromValueFunction (semitones)));
        l.add (std::make_unique<AudioParameterFloat>  (ParameterID { oscParam (i, "Detune"), 1 }, n + "Fine", NormalisableRange<float> (-50.0f, 50.0f), 0.0f,
                                                       AudioParameterFloatAttributes().withStringFromValueFunction (cents)));
        if (i > 0)      // the angels: a detuned twin for width, and the switch between subtractive and FM (operators A/B or C/D)
        {
            l.add (std::make_unique<AudioParameterFloat> (ParameterID { oscParam (i, "Spread"), 1 }, n + "Spread", NormalisableRange<float> (0.0f, 50.0f), 0.0f,
                                                          AudioParameterFloatAttributes().withStringFromValueFunction (cents)));
            l.add (std::make_unique<AudioParameterBool>  (ParameterID { oscParam (i, "Fm"), 1 }, n + "FM", false));
        }
    }
    addFloat  (l, id::pulseWidth, "Pulse Width",   { 0.05f, 0.95f }, 0.5f, percent);
    addFloat  (l, id::noiseLevel, "Noise Level",   unit, 0.0f, percent);
    addFloat  (l, id::octave,     "Octave",        { -3.0f, 3.0f, 1.0f }, 0.0f, octaves);

    addFloat  (l, id::sampleRoot,  "Sample Root Note", { 12.0f, 108.0f, 1.0f }, 60.0f, noteName);
    addBool   (l, id::sampleLoop,  "Sample Loop",  true);
    addFloat  (l, id::sampleStart, "Sample Start", unit, 0.0f, percent);
    addFloat  (l, id::sampleEnd,   "Sample End",   unit, 1.0f, percent);


    addBool   (l, id::filterOn,   "Filter On",     false);
    addChoice (l, id::filterType, "Filter Type",   filterTypeNames(), 0);
    addFloat  (l, id::cutoff,     "Cutoff",        skewed (20.0f, 18000.0f, 1000.0f), 1200.0f, hertz);
    addFloat  (l, id::resonance,  "Resonance",     unit, 0.2f, percent);
    addFloat  (l, id::drive,      "Filter Drive",  unit, 0.15f, percent);
    addFloat  (l, id::keyTrack,   "Key Tracking",  unit, 0.5f, percent);
    addFloat  (l, id::breathCutoff, "Breath to Cutoff", unit, 0.4f, percent);
    addFloat  (l, id::fltEnvAmount, "Filter Env Amount", unit, 0.0f, percent);

    addFloat  (l, id::fltAttack,  "Filter Attack",  skewed (0.5f, 5000.0f, 100.0f), 2.0f, millis);
    addFloat  (l, id::fltDecay,   "Filter Decay",   skewed (2.0f, 10000.0f, 400.0f), 250.0f, millis);
    addFloat  (l, id::fltSustain, "Filter Sustain", unit, 0.0f, percent);
    addFloat  (l, id::fltRelease, "Filter Release", skewed (2.0f, 10000.0f, 400.0f), 150.0f, millis);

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
    addFloat  (l, id::lfoToFm,      "LFO to FM",      { -1.0f, 1.0f }, 0.0f, signedPercent);

    addFloat  (l, id::fmAmount,     "FM Amount",      unit, 0.0f, percent);
    addFloat  (l, id::fmRatio,      "FM Ratio",       { 0.5f, 8.0f, 0.5f }, 2.0f, ratio);
    addFloat  (l, id::grit,         "Grit",           unit, 0.0f, percent);

    // the four-operator FM bank
    addFloat  (l, id::lfoDelay,     "LFO Delay",      skewed (0.0f, 3000.0f, 400.0f), 0.0f, millis);

    // polyphony (angel II and the tongue play every held key) and the mod wheel
    addBool   (l, id::poly,         "Poly",           true);
    addFloat  (l, id::modWheel,     "Mod Wheel",      unit, 0.0f, percent);
    addFloat  (l, id::modToLfo,     "Wheel to LFO",   unit, 0.0f, percent);
    addFloat  (l, id::modToCutoff,  "Wheel to Cutoff", { -1.0f, 1.0f }, 0.0f, signedPercent);
    addFloat  (l, id::modToFm,      "Wheel to FM",    unit, 0.0f, percent);

    addBool   (l, id::grainOn,      "Grains On",      false);
    addFloat  (l, id::grainSize,    "Grain Size",     skewed (5.0f, 500.0f, 80.0f), 80.0f, millis);
    addFloat  (l, id::grainDensity, "Grain Density",  skewed (1.0f, 150.0f, 30.0f), 30.0f, perSecond);
    addFloat  (l, id::grainSpray,   "Grain Spray",    unit, 0.2f, percent);
    addFloat  (l, id::grainPitch,   "Grain Pitch",    { 0.0f, 24.0f }, 0.0f, plainSemitones);
    addFloat  (l, id::grainScan,    "Grain Scan",     { -2.0f, 2.0f }, 1.0f, timesSpeed);
    for (int i = 0; i < numFmOperators; ++i)
    {
        const String n = "FM " + String::charToString ((juce_wchar) ('A' + i)) + " ";
        const auto add = [&l, i, &n] (const char* suffix, const String& name, NormalisableRange<float> range, float def, String (*text) (float, int))
        {
            l.add (std::make_unique<AudioParameterFloat> (ParameterID { opParam (i, suffix), 1 }, n + name, range, def,
                                                          AudioParameterFloatAttributes().withStringFromValueFunction (text)));
        };
        add ("Ratio",   "Ratio",    NormalisableRange<float> (0.0f, 16.0f, 0.01f), 1.0f, ratio);
        add ("Offset",  "Offset",   skewed (0.0f, 4000.0f, 300.0f), 0.0f, hertz);
        add ("Out",     "Output",   unit, i % 2 == 0 ? 1.0f : 0.0f, percent);        // A and C are the carriers to begin with
        add ("Attack",  "Attack",   skewed (0.5f, 5000.0f, 100.0f), 2.0f, millis);
        add ("Decay",   "Decay",    skewed (2.0f, 10000.0f, 400.0f), 300.0f, millis);
        add ("Sustain", "Sustain",  unit, 1.0f, percent);
        add ("Release", "Release",  skewed (2.0f, 10000.0f, 400.0f), 120.0f, millis);
        add ("Breath",  "Breath",   unit, 0.0f, percent);
        add ("Key",     "Key Scaling", NormalisableRange<float> (-1.0f, 1.0f), 0.0f, signedPercent);
    }
    for (int from = 0; from < numFmOperators; ++from)
        for (int to = 0; to < numFmOperators; ++to)
        {
            const String a = String::charToString ((juce_wchar) ('A' + from)), b = String::charToString ((juce_wchar) ('A' + to));
            l.add (std::make_unique<AudioParameterFloat> (ParameterID { fmMatrixParam (from, to), 1 },
                                                          from == to ? "FM " + a + " Feedback" : "FM " + a + " > " + b, unit, 0.0f,
                                                          AudioParameterFloatAttributes().withStringFromValueFunction (percent)));
        }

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

    return l;
}

} // namespace skweepy
