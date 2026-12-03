// The popup that lists what a macro controls (a depth slider and an unmap button per target).
#pragma once

#include "Controls.h"

namespace skweepy::ui
{

//==============================================================================
// Covers the editor while open; a click outside the list closes it.
class MacroTargetsPopup : public juce::Component
{
public:
    explicit MacroTargetsPopup (UiContext&);
    ~MacroTargetsPopup() override;

    void open (int macro, juce::Rectangle<int> anchor);     // anchor in this component's coordinates
    void close();
    void refresh();                                         // the mappings changed
    bool isOpen() const noexcept                            { return isVisible(); }

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    struct Row;

    void rebuild();
    void layoutPanel();

    UiContext& context;
    int macro = 0;
    juce::Rectangle<int> anchor, panel;
    juce::TextButton closeButton;
    std::vector<std::unique_ptr<Row>> rows;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MacroTargetsPopup)
};

} // namespace skweepy::ui
