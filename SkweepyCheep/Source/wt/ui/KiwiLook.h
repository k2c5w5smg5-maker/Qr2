// Kiwibird: the editor's colours, fonts and LookAndFeel (Mockingbird wears it too). One look, for the night: black glass,
// graphite controls, kiwi green light and a warm amber second light. The shapes are drawn by the shared ui/Sleek.h.
#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

#include "../../ui/Sleek.h"

namespace skweepy::wt
{

namespace kiwi
{
    // the palette
    inline const juce::Colour bg        { 0xff07080b };   // the window
    inline const juce::Colour bgDeep    { 0xff030406 };   // displays, fields
    inline const juce::Colour panel     { 0xff15171c };   // panels
    inline const juce::Colour panelHi   { 0xff22252d };   // raised things
    inline const juce::Colour outline   { 0xff2c3039 };
    inline const juce::Colour text      { 0xffeaeef4 };
    inline const juce::Colour textDim   { 0xff939bab };
    inline const juce::Colour textFaint { 0xff5c6472 };
    inline const juce::Colour green     { 0xff9bd84f };   // kiwi green (the main accent)
    inline const juce::Colour greenDark { 0xff4e7a26 };
    inline const juce::Colour amber     { 0xffffb74d };   // the warm accent (filters, envelopes, effects)
    inline const juce::Colour coral     { 0xffff8a65 };
    inline const juce::Colour sky       { 0xff64b5f6 };   // LFOs
    inline const juce::Colour violet    { 0xffb39ddb };   // macros
    inline const juce::Colour seed      { 0xff1e140c };   // kiwi seeds, for the logo

    juce::Font font (float height, bool bold = false);
    juce::Font caps (float height);                   // bold, a little letter spacing: panel titles and labels

    // the property a component's style is stored in (see Toggle)
    inline const juce::Identifier styleId { "kiwiStyle" };
    inline const juce::Identifier accentId { "kiwiAccent" };
}

class KiwiLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    KiwiLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float startAngle, float endAngle, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos, juce::Slider::SliderStyle, juce::Slider&) override;

    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;

    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;

    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
    juce::Font getPopupMenuFont() override;

    void drawTooltip (juce::Graphics&, const juce::String& text, int w, int h) override;
    juce::Rectangle<int> getTooltipBounds (const juce::String& tipText, juce::Point<int> screenPos, juce::Rectangle<int> parentArea) override;
};

} // namespace skweepy::wt
