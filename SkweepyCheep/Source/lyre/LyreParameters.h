// Lyrebird: the parameters. For each of the 8 slots: what it holds (type), on, mix and six knobs A-F whose meaning
// follows the type; then the rack's on, input, output and mix, and the shared loudness settings.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "LyreEngine.h"

namespace skweepy::lyre
{

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
juce::String slotParam (int slot, const char* what);            // "s1_type", "s1_on", "s1_mix", "s1_a" ... "s1_f"
juce::String knobParam (int slot, int knob);                     // "s1_a" ... "s1_f"
juce::StringArray typeNames();                                   // in the catalogue's order

// reads the parameters into the rack's settings (cheap: called once a block)
class Binding
{
public:
    explicit Binding (juce::AudioProcessorValueTreeState&);
    void read (RackSettings&) const;

private:
    using A = std::atomic<float>*;
    A on, input, output, mix;
    struct Slot { A type, on, mix;  std::array<A, numKnobs> knob {}; };
    std::array<Slot, numSlots> slots {};
};

} // namespace skweepy::lyre
