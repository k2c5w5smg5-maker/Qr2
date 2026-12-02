// Skweepy Wavetable: the editor (a first version; the full layout follows).
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace skweepy::wt
{
class WtProcessor;

class WtEditor final : public juce::GenericAudioProcessorEditor
{
public:
    explicit WtEditor (WtProcessor&);
};
}
