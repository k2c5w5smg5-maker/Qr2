// The sound-design page: the controls that do not fit on either face. It covers the LFO, the tone
// tools (Grit, the oscillators' simple FM, each angel's Spread) and the four-operator FM bank
// (operators A-D with their envelopes, breath and key scaling, and the 4 x 4 modulation matrix).
// Both faces show the same page; each supplies its own knobs, switches, menus and background (a Kit),
// so the page looks at home in the celestial view and in the trailer.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <vector>

namespace skweepy::ui
{

class SoundDesignPage : public juce::Component
{
public:
    struct Kit
    {
        // a knob bound to paramId; `size` is the knob's own diameter in design pixels
        std::function<std::unique_ptr<juce::Component> (const juce::String& paramId, const juce::String& name,
                                                         const juce::String& tooltip, int size)> knob;
        // an on/off switch bound to a bool parameter
        std::function<std::unique_ptr<juce::Component> (const juce::String& paramId, const juce::String& name,
                                                         const juce::String& tooltip)> toggle;
        // a menu bound to a choice parameter
        std::function<std::unique_ptr<juce::Component> (const juce::String& paramId, const juce::String& tooltip)> menu;
        // the page's panel, the section titles and the small row labels
        std::function<void (juce::Graphics&, juce::Rectangle<float>)> background;
        std::function<void (juce::Graphics&, const juce::String&, juce::Rectangle<float>, bool heading)> label;
        // knob height for a knob size (the name and value text included)
        std::function<int (int size)> knobHeight;
    };

    explicit SoundDesignPage (Kit);
    ~SoundDesignPage() override;

    // every knob on the page, so a face can show macro marks on them
    const std::vector<juce::Component*>& getKnobs() const noexcept   { return knobs; }

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int designWidth = 1220, designHeight = 430;

private:
    Kit kit;
    std::vector<std::unique_ptr<juce::Component>> owned;
    std::vector<juce::Component*> knobs;

    struct Placed { juce::Component* c; juce::Rectangle<int> r; };
    std::vector<Placed> placed;
    struct Label { juce::String text; juce::Rectangle<float> r; bool heading; };
    std::vector<Label> labels;

    juce::Component* add (std::unique_ptr<juce::Component>, juce::Rectangle<int>);
    void build();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SoundDesignPage)
};

} // namespace skweepy::ui
