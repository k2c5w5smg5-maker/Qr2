// Woodpecker: the parameters.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "StutEngine.h"

namespace skweepy::stut
{

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
const juce::StringArray& triggerNames();
juce::String moduleParam (int module, const char* suffix);        // "gate_on", "gate_amt", "gate_x"

// reads the parameters into the engine's Params (cheap: called once a block)
class Binding
{
public:
    explicit Binding (juce::AudioProcessorValueTreeState&);
    void read (Params&) const;

private:
    using A = std::atomic<float>*;
    A on, trigger, stutter, stutterMs, stutterSync, refresh, refreshMs, refreshSync, depth, freeze, swing, roll, pitch, reverse, stop, mix, volume;
    std::array<A, numModules> modOn {}, amt {}, tone {};
};

} // namespace skweepy::stut
