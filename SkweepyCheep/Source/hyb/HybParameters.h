// Mockingbird: the parameters.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "HybEngine.h"

namespace skweepy::hyb
{

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
const juce::StringArray& cycleModeNames();
const juce::StringArray& loopModeNames();
const juce::StringArray& wobbleRateNames();
float wobbleCyclesPerBeat (int rateIndex);

// reads the parameters into the engine's Params (cheap: called once a block)
class Binding
{
public:
    explicit Binding (juce::AudioProcessorValueTreeState&);
    void read (Params&) const;
    bool breathUsed() const                          { return breath->load() < 0.5f; }

private:
    using A = std::atomic<float>*;
    A cycMix, cycMode, pitchMix, pitchAmt, ampMix, ampAmt, atkMix, atkLevel, atkTrack, speed, loopStart, loopMode,
      fadeIn, release, glide, mono, bend, vibrato, breath, master,
      octave, sub, thick, drift, drive, cutoff, reso, wobRate, wobFilter, wobMorph, wobGrit;
};

} // namespace skweepy::hyb
