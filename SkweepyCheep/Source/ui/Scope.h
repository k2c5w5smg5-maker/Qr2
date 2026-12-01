// Live oscilloscope of the output, behind the second panoramic window.
#pragma once

#include "Controls.h"

namespace skweepy::ui
{

class Scope : public juce::Component,
              public juce::SettableTooltipClient
{
public:
    explicit Scope (EditorHost&);

    void refresh();                           // ~30 Hz: fetches the newest output and repaints unless still silent
    void paint (juce::Graphics&) override;

private:
    EditorHost& host;
    std::array<float, 512> samples {};
    int numSamples = 0;
    bool silent = true, shownSilent = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Scope)
};

} // namespace skweepy::ui
