#include "StutParameters.h"
#include "../LoudnessControl.h"

using namespace juce;

namespace skweepy::stut
{

const StringArray& triggerNames()     { static const StringArray n { "Always", "Hold a Key", "Keys" }; return n; }
String moduleParam (int module, const char* suffix)   { return String (moduleInfo (module).id) + "_" + suffix; }

namespace
{
    using Layout = AudioProcessorValueTreeState::ParameterLayout;
    using Fmt = std::function<String (float, int)>;
    const NormalisableRange<float> unit (0.0f, 1.0f);
    NormalisableRange<float> skewed (float lo, float hi, float mid)   { NormalisableRange<float> r (lo, hi); r.setSkewForCentre (mid); return r; }

    String percent (float v, int)       { return String (roundToInt (v * 100.0f)) + " %"; }
    String signedPercent (float v, int) { const int n = roundToInt (v * 100.0f); return n == 0 ? String ("Off") : (n > 0 ? "Faster " : "Slower ") + String (std::abs (n)) + " %"; }
    String millis (float v, int)        { return v < 10.0f ? String (v, 1) + " ms" : v < 1000.0f ? String (roundToInt (v)) + " ms" : String (v / 1000.0f, 2) + " s"; }
    String semis (float v, int)         { return (v > 0.0f ? "+" : "") + String (v, 1) + " st"; }
    String decibels (float v, int)      { return (v > 0.0f ? "+" : "") + String (v, 1) + " dB"; }
    String bipolarPercent (float v, int) { const int n = roundToInt (v * 100.0f); return n == 0 ? String ("Off") : (n > 0 ? "Up " : "Down ") + String (std::abs (n)) + " %"; }
    String stopText (float v, int)      { return v < 0.005f ? String ("Off") : "Last " + String (roundToInt (v * 100.0f)) + " %"; }

    void addF (Layout& l, const String& id, const String& name, NormalisableRange<float> r, float def, Fmt fmt)
    {
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def, AudioParameterFloatAttributes().withStringFromValueFunction (std::move (fmt))));
    }
    void addB (Layout& l, const String& id, const String& name, bool def)   { l.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); }
}

Layout createLayout()
{
    Layout l;
    StringArray stutters, refreshes;
    for (int i = 0; i < numStutterDivs; ++i) stutters.add (stutterName (i));
    for (int i = 0; i < numRefreshDivs; ++i) refreshes.add (refreshName (i));

    addB (l, "on", "On", true);
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "trigger", 1 }, "Trigger", triggerNames(), 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "stutter", 1 }, "Stutter", stutters, 4));
    addF (l, "stutter_ms", "Stutter (ms)", skewed (5.0f, 2000.0f, 120.0f), 120.0f, millis);
    addB (l, "stutter_sync", "Stutter Sync", true);
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "refresh", 1 }, "Refresh", refreshes, 3));
    addF (l, "refresh_ms", "Refresh (ms)", skewed (20.0f, 8000.0f, 800.0f), 1000.0f, millis);
    addB (l, "refresh_sync", "Refresh Sync", true);
    addF (l, "depth", "Depth", unit, 1.0f, percent);
    addB (l, "freeze", "Freeze", false);
    addF (l, "swing", "Swing", unit, 0.0f, percent);
    addF (l, "roll", "Roll", NormalisableRange<float> (-1.0f, 1.0f), 0.0f, signedPercent);
    addF (l, "pitch", "Pitch", NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f, semis);
    addF (l, "reverse", "Reverse", unit, 0.0f, percent);
    addF (l, "stop", "Tape Stop", unit, 0.0f, stopText);
    addF (l, "mix", "Mix", unit, 1.0f, percent);
    addF (l, "volume", "Volume", NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f, decibels);

    for (int m = 0; m < numModules; ++m)
    {
        const auto& info = moduleInfo (m);
        const String name = String (info.name).toLowerCase().replaceSection (0, 1, String (info.name).substring (0, 1));
        addB (l, moduleParam (m, "on"), name, false);
        addF (l, moduleParam (m, "amt"), name + " Amount", unit, 0.5f, percent);
        addF (l, moduleParam (m, "x"), name + " " + String (info.second).toLowerCase(), unit, info.secondDefault, percent);
    }
    // each effect's Advanced tab (added after the first release: the defaults leave every effect as it was)
    StringArray rates;
    for (int i = 0; i < numMotionRates; ++i) rates.add (motionName (i));
    for (int m = 0; m < numModules; ++m)
    {
        const auto& info = moduleInfo (m);
        const String name = String (info.name).toLowerCase().replaceSection (0, 1, String (info.name).substring (0, 1));
        addF (l, moduleParam (m, "y"), name + " " + String (moduleThird (m).name).toLowerCase(), unit, moduleThird (m).def, percent);
        addF (l, moduleParam (m, "mix"), name + " Mix", unit, 1.0f, percent);
        addF (l, moduleParam (m, "trim"), name + " Trim", NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f, decibels);
        addF (l, moduleParam (m, "lfo"), name + " Motion", unit, 0.0f, percent);
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { moduleParam (m, "lforate"), 1 }, name + " Motion Rate", rates, 2));
        addF (l, moduleParam (m, "build"), name + " Build", NormalisableRange<float> (-1.0f, 1.0f), 0.0f, bipolarPercent);
    }
    skweepy::LoudnessControl::addParameters (l);      // lufs_...: the player's loudness settings, the same in every plug-in
    return l;
}

Binding::Binding (AudioProcessorValueTreeState& s)
{
    auto g = [&s] (const String& id) { auto* a = s.getRawParameterValue (id); jassert (a != nullptr); return a; };
    on = g ("on"); trigger = g ("trigger"); stutter = g ("stutter"); stutterMs = g ("stutter_ms"); stutterSync = g ("stutter_sync");
    refresh = g ("refresh"); refreshMs = g ("refresh_ms"); refreshSync = g ("refresh_sync"); depth = g ("depth"); freeze = g ("freeze");
    swing = g ("swing"); roll = g ("roll"); pitch = g ("pitch"); reverse = g ("reverse"); stop = g ("stop"); mix = g ("mix"); volume = g ("volume");
    for (int m = 0; m < numModules; ++m)
    {
        modOn[(size_t) m] = g (moduleParam (m, "on"));  amt[(size_t) m] = g (moduleParam (m, "amt"));  tone[(size_t) m] = g (moduleParam (m, "x"));
        third[(size_t) m] = g (moduleParam (m, "y"));  wetMix[(size_t) m] = g (moduleParam (m, "mix"));  trim[(size_t) m] = g (moduleParam (m, "trim"));
        motion[(size_t) m] = g (moduleParam (m, "lfo"));  motionRate[(size_t) m] = g (moduleParam (m, "lforate"));  build[(size_t) m] = g (moduleParam (m, "build"));
    }
}

void Binding::read (Params& p) const
{
    p.on = on->load() > 0.5f;  p.trigger = roundToInt (trigger->load());
    p.stutterSync = stutterSync->load() > 0.5f;  p.stutterDiv = roundToInt (stutter->load());  p.stutterMs = stutterMs->load();
    p.refreshSync = refreshSync->load() > 0.5f;  p.refreshDiv = roundToInt (refresh->load());  p.refreshMs = refreshMs->load();
    p.depth = depth->load();  p.freeze = freeze->load() > 0.5f;  p.swing = swing->load();
    p.roll = roll->load();  p.pitch = pitch->load();  p.reverse = reverse->load();  p.stop = stop->load();
    p.mix = mix->load();  p.volumeDb = volume->load();
    for (int m = 0; m < numModules; ++m)
    {
        p.modOn[(size_t) m] = modOn[(size_t) m]->load() > 0.5f;  p.amt[(size_t) m] = amt[(size_t) m]->load();  p.tone[(size_t) m] = tone[(size_t) m]->load();
        p.third[(size_t) m] = third[(size_t) m]->load();  p.wetMix[(size_t) m] = wetMix[(size_t) m]->load();  p.trimDb[(size_t) m] = trim[(size_t) m]->load();
        p.motion[(size_t) m] = motion[(size_t) m]->load();  p.motionRate[(size_t) m] = roundToInt (motionRate[(size_t) m]->load());  p.build[(size_t) m] = build[(size_t) m]->load();
    }
}

} // namespace skweepy::stut
