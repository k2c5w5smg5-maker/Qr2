// Kiwibird: the editor's building blocks: knobs, switches and menus bound to parameters, titled panels, a few layout helpers.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <memory>
#include <vector>

#include "KiwiLook.h"

namespace skweepy::wt
{

using APVTS = juce::AudioProcessorValueTreeState;

// something the editor's timer wakes ~30 times a second while it is on screen (it repaints only when what it shows changed)
struct Animated
{
    virtual ~Animated() = default;
    virtual void tick() = 0;
};

// a rotary knob bound to a parameter. Its name sits under it; while the mouse is over it (or it is dragged) the value is shown
// instead. Double-click resets it; the tooltip is the parameter's full name.
class Knob final : public juce::Component
{
public:
    Knob (APVTS&, const juce::String& paramId, const juce::String& label, juce::Colour accent = kiwi::green);
    ~Knob() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    juce::Slider slider;
    static constexpr int labelHeight = 14;

private:
    juce::String label;
    std::unique_ptr<APVTS::SliderAttachment> attachment;
    bool hovered = false, dragging = false;
};

// a horizontal bar slider bound to a parameter (the mod matrix amounts), its value written on it
class BarSlider final : public juce::Slider
{
public:
    BarSlider (APVTS&, const juce::String& paramId, juce::Colour accent = kiwi::green);
    ~BarSlider() override;
    void paint (juce::Graphics&) override;

private:
    std::unique_ptr<APVTS::SliderAttachment> attachment;
};

// a switch bound to a bool parameter: style "power" (a round power button, text beside it) or "pill" (text in a lit pill)
class Toggle final : public juce::ToggleButton
{
public:
    Toggle (APVTS&, const juce::String& paramId, const juce::String& text, const char* style = "pill", juce::Colour accent = kiwi::green);
    ~Toggle() override;

private:
    std::unique_ptr<APVTS::ButtonAttachment> attachment;
};

// a menu bound to a choice parameter, with an optional caption above it
class Choice final : public juce::Component
{
public:
    Choice (APVTS&, const juce::String& paramId, const juce::String& caption = {}, juce::Colour accent = kiwi::green);
    ~Choice() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    juce::ComboBox box;
    static constexpr int captionHeight = 14;

private:
    juce::String caption;
    std::unique_ptr<APVTS::ComboBoxAttachment> attachment;
};

// a rounded panel with a title strip along the top
class Panel : public juce::Component
{
public:
    Panel (const juce::String& title, juce::Colour accent);
    void paint (juce::Graphics&) override;

    static constexpr int headerHeight = 26;
    juce::Rectangle<int> headerArea() const       { return getLocalBounds().removeFromTop (headerHeight).reduced (8, 0); }
    juce::Rectangle<int> bodyArea() const         { return getLocalBounds().withTrimmedTop (headerHeight).reduced (8, 6); }

    juce::String title;
    juce::Colour accent;
    int titleIndent = 0;          // room left of the title for a power switch in the header
};

// ---- layout ------------------------------------------------------------------------------------------------------------------
// lays the components out side by side in equal widths with a gap between them
void layoutRow (juce::Rectangle<int> area, const std::vector<juce::Component*>& items, int gap = 4);

// draws a value's text the way the knobs show it (for displays that want the parameter's own units)
juce::String paramText (APVTS&, const juce::String& paramId);
float paramValue (APVTS&, const juce::String& paramId);

} // namespace skweepy::wt
