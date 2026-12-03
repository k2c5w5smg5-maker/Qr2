// Kiwibird: the editor. A header (preset browser, master, quality, meter), four pages (OSC, MOD, FX, GLOBAL) and a keyboard.
// Everything is laid out at one base size and scaled as a whole, so the window resizes freely at a fixed aspect ratio.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include <array>
#include <memory>
#include <vector>

#include "KiwiDisplays.h"
#include "KiwiLook.h"
#include "KiwiWidgets.h"

namespace skweepy::wt
{
class WtProcessor;

class WtEditor final : public juce::AudioProcessorEditor, private juce::Timer, private juce::ChangeListener
{
public:
    explicit WtEditor (WtProcessor&);
    ~WtEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    void showPage (int index);                    // 0 OSC, 1 MOD, 2 FX, 3 GLOBAL
    int getPage() const                           { return page; }

    static constexpr int baseWidth = 1220, baseHeight = 840;

private:
    class Content;
    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    WtProcessor& proc;
    KiwiLookAndFeel look;
    std::unique_ptr<Content> content;
    std::unique_ptr<juce::TooltipWindow> tips;
    int page = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WtEditor)
};

} // namespace skweepy::wt
