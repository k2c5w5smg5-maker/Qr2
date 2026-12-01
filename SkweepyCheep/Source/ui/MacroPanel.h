// The four macro knobs with their "Map" buttons and mapped-count chips, plus the popup that lists
// what a macro controls (depth slider and unmap button per target).
#pragma once

#include "Controls.h"

namespace skweepy::ui
{

class MacroPanel : public juce::Component
{
public:
    explicit MacroPanel (UiContext&);
    ~MacroPanel() override;

    void refresh();                                         // counts and map-mode lights
    juce::Rectangle<int> getChipBounds (int macro) const;   // in this panel's coordinates

    std::function<void (int macro)> onShowTargets;

    void resized() override;

private:
    class CountChip;
    class TargetList;
    struct Column;

    UiContext& context;
    std::vector<std::unique_ptr<Column>> columns;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MacroPanel)
};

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
