// Mockingbird: the editor. A header (presets, volume, level), the two sounds side by side (each shown taken apart: the attack sample,
// the cycles' pitch curve and amp curve), Blend (one A-to-B blend moved by time, velocity, the keyboard and an XY pad), the
// Advanced per-part controls (which sound each of the four parts comes from), and a keyboard.
// Audio files can be dropped on either sound. Laid out at one size and scaled as a whole.
// The MAP pill in the header opens the map panel: click a control to pick it, or drag a modulator onto it. While it is open
// the XY pad is two targets (Movement above, Timbre below), because it drives two parameters.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include <memory>

#include "../../wt/ui/KiwiLook.h"
#include "../../wt/ui/KiwiWidgets.h"

namespace skweepy::hyb
{
class HybProcessor;

class HybEditor final : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer, private juce::ChangeListener
{
public:
    explicit HybEditor (HybProcessor&);
    ~HybEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void fileDragMove (const juce::StringArray&, int x, int y) override;
    void fileDragExit (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int x, int y) override;

    static constexpr int baseWidth = 1100, baseHeight = 920;

private:
    class Content;
    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    HybProcessor& proc;
    wt::KiwiLookAndFeel look;
    std::unique_ptr<Content> content;
    std::unique_ptr<juce::TooltipWindow> tips;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HybEditor)
};

} // namespace skweepy::hyb
