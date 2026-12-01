// Palette, fonts, shared drawing helpers and the JUCE look-and-feel for the trailer UI.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace skweepy::ui
{

// Everything is laid out and drawn in these "design" coordinates; the editor scales the lot.
namespace design
{
    inline constexpr int width  = 1240;
    inline constexpr int height = 976;

    // the trailer shell
    inline constexpr float lowerShift = 96.0f;     // extra height given to the oscillator rows; everything below moves down
    inline constexpr float bodyL = 56.0f, bodyR = 1222.0f, bodyT = 12.0f, bodyB = 745.0f + lowerShift;
    inline constexpr float capTopRadius = 170.0f, capFrontBottomRadius = 100.0f, capRearBottomRadius = 80.0f;
    inline constexpr float wheelX = 700.0f, wheelY = 750.0f + lowerShift, wheelRadius = 42.0f, archRadius = 51.0f;
    inline constexpr float groundY = 792.0f + lowerShift;
}

namespace palette
{
    inline const juce::Colour ink          { 0xff18212a };   // engraved text on aluminium
    inline const juce::Colour inkSoft      { 0xff44505b };
    inline const juce::Colour amber        { 0xffffb238 };   // lit lamps, text and glow on glass
    inline const juce::Colour amberDeep    { 0xfff08a00 };   // value arcs on aluminium
    inline const juce::Colour teal         { 0xff48ecd8 };   // waveform glow
    inline const juce::Colour glassTop     { 0xff12252f };
    inline const juce::Colour glassBottom  { 0xff07141b };
    inline const juce::Colour glassText    { 0xffdcf2f4 };
    inline const juce::Colour glassTextDim { 0xff8fb0b8 };
    inline const juce::Colour groove       { 0xff1f2830 };
    inline const juce::Colour danger       { 0xffff6b5e };

    juce::Colour macro (int index);                           // four distinct macro colours
}

juce::Font font (float height, bool bold = false);
juce::Font capsFont (float height);                           // bold and letter-spaced, for stamped titles

namespace art
{
    void drawRivet (juce::Graphics&, juce::Point<float> centre, float radius = 1.7f);
    void drawRivetLine (juce::Graphics&, juce::Point<float> from, juce::Point<float> to, float spacing = 18.0f);
    void drawRivetsAlongPath (juce::Graphics&, const juce::Path&, float spacing = 18.0f);

    void fillChrome (juce::Graphics&, juce::Rectangle<float>, float corner);
    void drawGlass (juce::Graphics&, juce::Rectangle<float>, float corner, float frame = 3.0f);

    struct PlateState { bool down = false, over = false, lit = false; juce::Colour litColour; };
    void drawMetalPlate (juce::Graphics&, juce::Rectangle<float>, float corner, const PlateState&);

    void drawLamp (juce::Graphics&, juce::Rectangle<float>, juce::Colour, bool on);
    void drawStampedText (juce::Graphics&, const juce::String&, juce::Rectangle<float>, juce::Justification,
                          const juce::Font&, juce::Colour = palette::ink);
    void strokeGlow (juce::Graphics&, const juce::Path&, juce::Colour, float thickness = 1.8f);

    struct KnobSpec
    {
        juce::Rectangle<float> area;                          // the knob is centred in this
        float value = 0.0f;                                   // 0..1 pointer position
        float arcFrom = 0.0f;                                 // 0..1 where the value arc starts (0.5 for bipolar knobs)
        juce::Colour accent { palette::amberDeep };
        bool chrome = false;
        juce::Colour capDot;                                  // transparent = plain cap; macro knobs carry their colour
        juce::String capText;
    };
    float knobTrackRadius (juce::Rectangle<float> area);
    float knobAngle (float value01);
    void drawKnob (juce::Graphics&, const KnobSpec&);
    void strokeKnobArc (juce::Graphics&, juce::Point<float> centre, float radius, float from01, float to01,
                        juce::Colour, float thickness);
}

//==============================================================================
class TrailerLookAndFeel : public juce::LookAndFeel_V4
{
public:
    TrailerLookAndFeel();

    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;

    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;

    juce::Font getPopupMenuFont() override;
    void drawPopupMenuBackground (juce::Graphics&, int width, int height) override;
    void drawPopupMenuItem (juce::Graphics&, const juce::Rectangle<int>& area,
                            bool isSeparator, bool isActive, bool isHighlighted, bool isTicked, bool hasSubMenu,
                            const juce::String& text, const juce::String& shortcutKeyText,
                            const juce::Drawable* icon, const juce::Colour* textColour) override;
    void getIdealPopupMenuItemSize (const juce::String& text, bool isSeparator, int standardMenuItemHeight,
                                    int& idealWidth, int& idealHeight) override;

    void drawLinearSlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float minSliderPos, float maxSliderPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPosProportional, float rotaryStartAngle, float rotaryEndAngle, juce::Slider&) override;

    juce::Rectangle<int> getTooltipBounds (const juce::String& tipText, juce::Point<int> screenPos,
                                           juce::Rectangle<int> parentArea) override;
    void drawTooltip (juce::Graphics&, const juce::String& text, int width, int height) override;

    void drawCornerResizer (juce::Graphics&, int w, int h, bool isMouseOver, bool isMouseDragging) override;

    juce::Font getAlertWindowTitleFont() override;
    juce::Font getAlertWindowMessageFont() override;
    juce::Font getAlertWindowFont() override;
};

// Component property names understood by the look-and-feel.
namespace props
{
    inline const juce::Identifier insetY  { "insetY" };       // draw the plate this much smaller than the hit area
    inline const juce::Identifier caption { "caption" };      // small prefix inside a combo box plate
    inline const juce::Identifier glyph   { "glyph" };        // "prev", "next", "close": draw an icon instead of text
}

} // namespace skweepy::ui
