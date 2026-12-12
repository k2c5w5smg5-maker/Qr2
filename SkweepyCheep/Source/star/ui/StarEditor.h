// Starling: the window. (Placeholder until the UFO screen is in: a plain list of every control.)
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace skweepy::star
{
class StarProcessor;

class StarEditor final : public juce::AudioProcessorEditor
{
public:
    explicit StarEditor (StarProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void showPage (int) {}

private:
    StarProcessor& proc;
    juce::GenericAudioProcessorEditor generic;
};
} // namespace skweepy::star
