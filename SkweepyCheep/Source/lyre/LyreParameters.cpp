#include "LyreParameters.h"
#include "../LoudnessControl.h"

using namespace juce;

namespace skweepy::lyre
{

String slotParam (int slot, const char* what)    { return "s" + String (slot + 1) + "_" + what; }
String knobParam (int slot, int knob)            { return "s" + String (slot + 1) + "_" + String::charToString ((juce_wchar) ('a' + knob)); }

StringArray typeNames()
{
    StringArray names;
    for (int t = 0; t < numTypes; ++t) names.add (unitInfo (t).name);
    return names;
}

namespace
{
    using Layout = AudioProcessorValueTreeState::ParameterLayout;
    String percent (float v, int)    { return String (roundToInt (v * 100.0f)) + " %"; }
    String decibels (float v, int)   { return (v > 0.0f ? "+" : "") + String (v, 1) + " dB"; }
}

Layout createLayout()
{
    Layout l;
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "on", 1 }, "On", true));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "input", 1 }, "Input", NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (decibels)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "output", 1 }, "Output", NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (decibels)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "mix", 1 }, "Mix", NormalisableRange<float> (0.0f, 1.0f), 1.0f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (percent)));
    const auto names = typeNames();
    for (int s = 0; s < numSlots; ++s)
    {
        const String n = "Slot " + String (s + 1);
        auto type = std::make_unique<AudioParameterChoice> (ParameterID { slotParam (s, "type"), 1 }, n + " Type", names, 0);
        auto* typePtr = type.get();
        l.add (std::move (type));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { slotParam (s, "on"), 1 }, n + " On", true));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { slotParam (s, "mix"), 1 }, n + " Mix", NormalisableRange<float> (0.0f, 1.0f), 1.0f,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction (percent)));
        for (int k = 0; k < numKnobs; ++k)
        {
            // what a knob shows depends on what the slot holds: "1.2 kHz" on a filter's cutoff, "+12 st" on a pitch shifter
            auto text = [typePtr, k] (float v, int) -> String
            {
                const auto& spec = unitInfo (typePtr->getIndex()).k[k];
                if (spec.kind == Kind::none) return "-";
                return String (knobText (spec, v));
            };
            l.add (std::make_unique<AudioParameterFloat> (ParameterID { knobParam (s, k), 1 }, n + " Knob " + String::charToString ((juce_wchar) ('A' + k)),
                                                          NormalisableRange<float> (0.0f, 1.0f), 0.5f, AudioParameterFloatAttributes().withStringFromValueFunction (text)));
        }
    }
    skweepy::LoudnessControl::addParameters (l);      // lufs_...: the player's loudness settings, the same in every plug-in
    return l;
}

Binding::Binding (AudioProcessorValueTreeState& st)
{
    auto g = [&st] (const String& id) { auto* a = st.getRawParameterValue (id); jassert (a != nullptr); return a; };
    on = g ("on");  input = g ("input");  output = g ("output");  mix = g ("mix");
    for (int s = 0; s < numSlots; ++s)
    {
        auto& sl = slots[(size_t) s];
        sl.type = g (slotParam (s, "type"));  sl.on = g (slotParam (s, "on"));  sl.mix = g (slotParam (s, "mix"));
        for (int k = 0; k < numKnobs; ++k) sl.knob[(size_t) k] = g (knobParam (s, k));
    }
}

void Binding::read (RackSettings& r) const
{
    r.on = on->load() > 0.5f;  r.inputDb = input->load();  r.outputDb = output->load();  r.mix = mix->load();
    for (int s = 0; s < numSlots; ++s)
    {
        const auto& sl = slots[(size_t) s];  auto& o = r.slot[(size_t) s];
        o.type = roundToInt (sl.type->load());  o.on = sl.on->load() > 0.5f;  o.mix = sl.mix->load();
        for (int k = 0; k < numKnobs; ++k) o.knob[(size_t) k] = sl.knob[(size_t) k]->load();
    }
}

} // namespace skweepy::lyre
