// Bittern: the editor. A header (presets, master, meters), three synth pages (Analog, Wavetable, FM) with their power switches and the
// playing controls beside the tabs, and a keyboard. Each page: oscillators and amp envelope on the left, a large square filter editor
// in the middle, the effects (LFO, ring mod, distortion, flanger) on the right. Laid out at one size and scaled as a whole.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include <array>
#include <memory>
#include <vector>

#include "../../wt/ui/KiwiLook.h"
#include "../../wt/ui/KiwiWidgets.h"

namespace skweepy::bass
{
class BassProcessor;

class BassEditor final : public juce::AudioProcessorEditor, private juce::Timer, private juce::ChangeListener
{
public:
    explicit BassEditor (BassProcessor&);
    ~BassEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    void showPage (int index);                     // 0 Analog, 1 Wavetable, 2 FM
    int getPage() const                            { return page; }

    static constexpr int baseWidth = 1240, baseHeight = 964;

private:
    class Content;
    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    BassProcessor& proc;
    wt::KiwiLookAndFeel look;
    std::unique_ptr<Content> content;
    std::unique_ptr<juce::TooltipWindow> tips;
    int page = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BassEditor)
};

} // namespace skweepy::bass
