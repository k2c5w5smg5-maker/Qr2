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
    String signedPercent (float v, int) { const int p = roundToInt (v * 100.0f); return (p > 0 ? "+" : "") + String (p) + " % to " + (p >= 0 ? "B" : "A"); }
    String curveText (float v, int)     { return std::abs (v) < 0.02f ? String ("straight") : v < 0.0f ? "early " + String (roundToInt (-v * 100.0f)) + " %" : "late " + String (roundToInt (v * 100.0f)) + " %"; }
    String noteName (float v, int)      { return MidiMessage::getMidiNoteName (roundToInt (v), true, true, 3); }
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
    // a wind controller (NuRAD, EWI). Auto: used as soon as its breath is found. Off: never. On: expected, so silent until the breath comes.
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "breath", 1 }, "Breath", StringArray { "Auto", "Off", "On" }, 0));
    addF (l, "master", "Volume", NormalisableRange<float> (0.0f, 1.5f), 0.4f, decibels);
    // ---- Blend
    addF (l, "blend", "Blend A to B", unit, 0.0f, aToB);
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "blend_adv", 1 }, "Blend Advanced (per part)", false));
    addF (l, "xy_x", "XY Pad X (Timbre)", unit, 0.0f, percent);
    addF (l, "xy_y", "XY Pad Y (Movement)", unit, 0.0f, percent);
    addF (l, "time_amt", "Blend over Time", NormalisableRange<float> (-1.0f, 1.0f), 0.0f, signedPercent);
    addF (l, "time_len", "Blend Time", skewed (20.0f, 20000.0f, 1500.0f), 1500.0f, millis);
    addF (l, "time_curve", "Blend Time Curve", NormalisableRange<float> (-1.0f, 1.0f), 0.0f, curveText);
    addF (l, "vel_amt", "Blend over Velocity", NormalisableRange<float> (-1.0f, 1.0f), 0.0f, signedPercent);
    addF (l, "key_amt", "Blend over Note Range", NormalisableRange<float> (-1.0f, 1.0f), 0.0f, signedPercent);
    addF (l, "key_lo", "Note Range Low", NormalisableRange<float> (0.0f, 127.0f, 1.0f), 36.0f, noteName);
    addF (l, "key_hi", "Note Range High", NormalisableRange<float> (0.0f, 127.0f, 1.0f), 96.0f, noteName);
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "mod_cyc", 1 }, "Moves Reach Cycles", true));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "mod_pitch", 1 }, "Moves Reach Pitch Curve", true));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "mod_amp", 1 }, "Moves Reach Amp Curve", true));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "mod_atk", 1 }, "Moves Reach Attack", true));
    skweepy::LoudnessControl::addParameters (l);      // lufs_...: the player's loudness settings, the same in every plug-in
    // ---- added later: always at the very end, so nothing before it moves
    addF (l, "breath_bright", "Breath Brightness", unit, 0.5f, percent);   // a wind controller only: a softer breath is a darker tone
    return l;
}

Binding::Binding (AudioProcessorValueTreeState& s)
{
    auto g = [&s] (const char* id) { auto* a = skweepy::map::raw (s, id); jassert (a != nullptr); return a; };
    cycMix = g ("cyc_mix"); cycMode = g ("cyc_mode"); pitchMix = g ("pitch_mix"); pitchAmt = g ("pitch_amt"); ampMix = g ("amp_mix"); ampAmt = g ("amp_amt");
    atkMix = g ("atk_mix"); atkLevel = g ("atk_level"); atkTrack = g ("atk_track"); speed = g ("speed"); loopStart = g ("loop_start"); loopMode = g ("loop_mode");
    fadeIn = g ("fade_in"); release = g ("release"); glide = g ("glide"); mono = g ("mono"); bend = g ("bend"); vibrato = g ("vibrato"); breath = g ("breath");
    master = g ("master");
    blend = g ("blend"); blendAdv = g ("blend_adv"); xyX = g ("xy_x"); xyY = g ("xy_y"); timeAmt = g ("time_amt"); timeLen = g ("time_len");
    timeCurve = g ("time_curve"); velAmt = g ("vel_amt"); keyAmt = g ("key_amt"); keyLo = g ("key_lo"); keyHi = g ("key_hi");
    modCyc = g ("mod_cyc"); modPitch = g ("mod_pitch"); modAmp = g ("mod_amp"); modAtk = g ("mod_atk");
    breathBright = g ("breath_bright");
}

void Binding::read (Params& p) const
{
    p.cycMix = cycMix->load(); p.cycMode = roundToInt (cycMode->load()); p.pitchMix = pitchMix->load(); p.pitchAmount = pitchAmt->load();
    p.ampMix = ampMix->load(); p.ampAmount = ampAmt->load(); p.atkMix = atkMix->load(); p.attackLevel = atkLevel->load(); p.attackTrack = atkTrack->load();
    p.speed = speed->load(); p.loopStart = loopStart->load(); p.loopMode = roundToInt (loopMode->load());
    p.fadeInMs = fadeIn->load(); p.releaseMs = release->load(); p.glideMs = glide->load(); p.mono = mono->load() > 0.5f;
    p.bendRange = bend->load(); p.vibrato = vibrato->load(); p.gain = master->load();
    p.blend = blend->load(); p.advanced = blendAdv->load() > 0.5f; p.xyX = xyX->load(); p.xyY = xyY->load();
    p.timeAmt = timeAmt->load(); p.timeMs = timeLen->load(); p.timeCurve = timeCurve->load(); p.velAmt = velAmt->load();
    p.keyAmt = keyAmt->load(); p.keyLo = roundToInt (keyLo->load()); p.keyHi = roundToInt (keyHi->load());
    if (p.keyHi < p.keyLo) std::swap (p.keyLo, p.keyHi);
    p.modCyc = modCyc->load() > 0.5f; p.modPitch = modPitch->load() > 0.5f; p.modAmp = modAmp->load() > 0.5f; p.modAtk = modAtk->load() > 0.5f;
    p.breathBright = breathBright->load();
}

} // namespace skweepy::hyb
