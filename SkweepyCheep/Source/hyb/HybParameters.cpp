#include "HybParameters.h"
#include "../LoudnessControl.h"

using namespace juce;

namespace skweepy::hyb
{

const StringArray& cycleModeNames()   { static const StringArray n { "Layer", "Alternate", "Splice", "Morph" }; return n; }
const StringArray& loopModeNames()    { static const StringArray n { "Off", "Forward", "Back and Forth" }; return n; }

namespace
{
    using Layout = AudioProcessorValueTreeState::ParameterLayout;
    using Fmt = std::function<String (float, int)>;
    const NormalisableRange<float> unit (0.0f, 1.0f);
    NormalisableRange<float> skewed (float lo, float hi, float mid)   { NormalisableRange<float> r (lo, hi); r.setSkewForCentre (mid); return r; }

    String percent (float v, int)       { return String (roundToInt (v * 100.0f)) + " %"; }
    String aToB (float v, int)          { return v < 0.005f ? String ("A") : v > 0.995f ? String ("B") : "A " + String (roundToInt ((1.0f - v) * 100.0f)) + " : " + String (roundToInt (v * 100.0f)) + " B"; }
    String millis (float v, int)        { return v < 10.0f ? String (v, 1) + " ms" : v < 1000.0f ? String (roundToInt (v)) + " ms" : String (v / 1000.0f, 2) + " s"; }
    String times (float v, int)         { return String (v, 2) + " x"; }
    String semis (float v, int)         { return String (v, 1) + " st"; }
    String decibels (float v, int)      { return v <= 0.0001f ? String ("-inf dB") : String (Decibels::gainToDecibels (v), 1) + " dB"; }

    void addF (Layout& l, const char* id, const char* name, NormalisableRange<float> r, float def, Fmt fmt)
    {
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def, AudioParameterFloatAttributes().withStringFromValueFunction (std::move (fmt))));
    }
}

Layout createLayout()
{
    Layout l;
    addF (l, "cyc_mix", "Cycles A to B", unit, 0.0f, aToB);
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "cyc_mode", 1 }, "Cycle Hybrid", cycleModeNames(), 3));
    addF (l, "pitch_mix", "Pitch Curve A to B", unit, 0.0f, aToB);
    addF (l, "pitch_amt", "Pitch Curve Amount", NormalisableRange<float> (0.0f, 2.0f), 1.0f, percent);
    addF (l, "amp_mix", "Amp Curve A to B", unit, 0.0f, aToB);
    addF (l, "amp_amt", "Amp Curve Amount", unit, 1.0f, percent);
    addF (l, "atk_mix", "Attack A to B", unit, 0.0f, aToB);
    addF (l, "atk_level", "Attack Level", NormalisableRange<float> (0.0f, 2.0f), 1.0f, percent);
    addF (l, "atk_track", "Attack Follows Key", unit, 1.0f, percent);
    addF (l, "speed", "Speed", skewed (0.25f, 4.0f, 1.0f), 1.0f, times);
    addF (l, "loop_start", "Loop Start", unit, 0.5f, percent);
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "loop_mode", 1 }, "Loop", loopModeNames(), 2));
    addF (l, "fade_in", "Fade In", skewed (0.0f, 2000.0f, 150.0f), 0.0f, millis);
    addF (l, "release", "Release", skewed (5.0f, 4000.0f, 300.0f), 180.0f, millis);
    addF (l, "glide", "Glide", skewed (0.0f, 1000.0f, 120.0f), 60.0f, millis);
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "mono", 1 }, "Mono", false));
    addF (l, "bend", "Bend Range", NormalisableRange<float> (0.0f, 24.0f, 1.0f), 2.0f, semis);
    addF (l, "vibrato", "Mod Wheel Vibrato", NormalisableRange<float> (0.0f, 2.0f), 0.3f, semis);
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "breath", 1 }, "Breath", StringArray { "Auto", "Off" }, 0));
    addF (l, "master", "Volume", NormalisableRange<float> (0.0f, 1.5f), 0.4f, decibels);
    skweepy::LoudnessControl::addParameters (l);      // lufs_...: the player's loudness settings, the same in every plug-in
    return l;
}

Binding::Binding (AudioProcessorValueTreeState& s)
{
    auto g = [&s] (const char* id) { auto* a = s.getRawParameterValue (id); jassert (a != nullptr); return a; };
    cycMix = g ("cyc_mix"); cycMode = g ("cyc_mode"); pitchMix = g ("pitch_mix"); pitchAmt = g ("pitch_amt"); ampMix = g ("amp_mix"); ampAmt = g ("amp_amt");
    atkMix = g ("atk_mix"); atkLevel = g ("atk_level"); atkTrack = g ("atk_track"); speed = g ("speed"); loopStart = g ("loop_start"); loopMode = g ("loop_mode");
    fadeIn = g ("fade_in"); release = g ("release"); glide = g ("glide"); mono = g ("mono"); bend = g ("bend"); vibrato = g ("vibrato"); breath = g ("breath");
    master = g ("master");
}

void Binding::read (Params& p) const
{
    p.cycMix = cycMix->load(); p.cycMode = roundToInt (cycMode->load()); p.pitchMix = pitchMix->load(); p.pitchAmount = pitchAmt->load();
    p.ampMix = ampMix->load(); p.ampAmount = ampAmt->load(); p.atkMix = atkMix->load(); p.attackLevel = atkLevel->load(); p.attackTrack = atkTrack->load();
    p.speed = speed->load(); p.loopStart = loopStart->load(); p.loopMode = roundToInt (loopMode->load());
    p.fadeInMs = fadeIn->load(); p.releaseMs = release->load(); p.glideMs = glide->load(); p.mono = mono->load() > 0.5f;
    p.bendRange = bend->load(); p.vibrato = vibrato->load(); p.gain = master->load();
}

} // namespace skweepy::hyb
