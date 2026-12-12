#include "KiwiLook.h"

using namespace juce;

namespace skweepy::wt
{

Font kiwi::font (float height, bool bold)
{
    return Font (FontOptions (height, bold ? Font::bold : Font::plain));
}

Font kiwi::caps (float height)
{
    return font (height, true).withExtraKerningFactor (0.08f);
}

KiwiLookAndFeel::KiwiLookAndFeel()
{
    using namespace kiwi;
    setColourScheme ({ bg, panel, bgDeep, outline, text, green, bgDeep, green, text });

    setColour (ResizableWindow::backgroundColourId, bg);
    setColour (Label::textColourId, text);
    setColour (Slider::rotarySliderFillColourId, green);
    setColour (Slider::rotarySliderOutlineColourId, bgDeep);
    setColour (Slider::thumbColourId, text);
    setColour (Slider::trackColourId, green);
    setColour (Slider::backgroundColourId, bgDeep);
    setColour (ToggleButton::tickColourId, green);
    setColour (ToggleButton::textColourId, text);
    setColour (TextButton::buttonColourId, panelHi);
    setColour (TextButton::buttonOnColourId, green);
    setColour (TextButton::textColourOffId, text);
    setColour (TextButton::textColourOnId, bgDeep);
    setColour (ComboBox::backgroundColourId, bgDeep);
    setColour (ComboBox::outlineColourId, outline);
    setColour (ComboBox::textColourId, text);
    setColour (ComboBox::arrowColourId, green);
    setColour (PopupMenu::backgroundColourId, Colour (0xff14161b));
    setColour (PopupMenu::textColourId, text);
    setColour (PopupMenu::headerTextColourId, green);
    setColour (PopupMenu::highlightedBackgroundColourId, greenDark);
    setColour (PopupMenu::highlightedTextColourId, Colours::white);
    setColour (TooltipWindow::backgroundColourId, Colour (0xf514161b));
    setColour (TooltipWindow::textColourId, text);
    setColour (TooltipWindow::outlineColourId, green.withAlpha (0.6f));
    setColour (TextEditor::backgroundColourId, bgDeep);
    setColour (TextEditor::textColourId, text);
    setColour (TextEditor::outlineColourId, outline);
    setColour (TextEditor::focusedOutlineColourId, green);
    setColour (TextEditor::highlightColourId, greenDark);
    setColour (AlertWindow::backgroundColourId, panel);
    setColour (AlertWindow::textColourId, text);
    setColour (AlertWindow::outlineColourId, green);
    setColour (ScrollBar::thumbColourId, outline);
    setColour (MidiKeyboardComponent::keyDownOverlayColourId, green.withAlpha (0.75f));
    setColour (MidiKeyboardComponent::mouseOverKeyOverlayColourId, green.withAlpha (0.25f));
    setColour (MidiKeyboardComponent::whiteNoteColourId, bgDeep);
    setColour (MidiKeyboardComponent::blackNoteColourId, Colours::black);
    setColour (MidiKeyboardComponent::keySeparatorLineColourId, Colours::black);
    setColour (MidiKeyboardComponent::shadowColourId, Colours::transparentBlack);
    setColour (MidiKeyboardComponent::upDownButtonBackgroundColourId, panel);
    setColour (MidiKeyboardComponent::upDownButtonArrowColourId, green);
    setColour (MidiKeyboardComponent::textLabelColourId, textFaint);
}

// ---- knobs ------------------------------------------------------------------------------------------------------------------
// a graphite cap in a black bezel; round it, an arc that lights up in the control's own colour
void KiwiLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider& s)
{
    const auto accent = s.findColour (Slider::rotarySliderFillColourId);
    const double lo = s.getMinimum(), hi = s.getMaximum();
    const float origin = lo < 0.0 && hi > 0.0 ? (float) s.valueToProportionOfLength (0.0) : 0.0f;      // a control that goes both ways lights from the middle
    sleek::dial (g, Rectangle<float> ((float) x, (float) y, (float) w, (float) h), pos, a0, a1, sleek::graphite (accent),
                 s.isEnabled(), s.isMouseOverOrDragging() && s.isEnabled(), false, origin);
}

void KiwiLookAndFeel::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float, Slider::SliderStyle style, Slider& s)
{
    if (style != Slider::LinearHorizontal)
    {
        LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, pos, 0.0f, 0.0f, style, s);
        return;
    }
    const auto accent = s.findColour (Slider::trackColourId);
    auto r = Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const auto bar = r.withSizeKeepingCentre (r.getWidth(), jmin (6.0f, r.getHeight())).reduced (1.0f, 0.0f);
    g.setColour (Colours::white.withAlpha (0.10f));
    g.fillRoundedRectangle (bar, 3.0f);

    const double lo = s.getMinimum(), hi = s.getMaximum();
    float zeroX = bar.getX();
    if (lo < 0.0 && hi > 0.0)
        zeroX = bar.getX() + (float) s.valueToProportionOfLength (0.0) * bar.getWidth();
    const float px = jlimit (bar.getX(), bar.getRight(), pos);
    const auto lit = Rectangle<float> (jmin (zeroX, px), bar.getY(), std::abs (px - zeroX), bar.getHeight());
    g.setColour ((s.isEnabled() ? accent : kiwi::textFaint).withAlpha (0.22f));
    g.fillRoundedRectangle (lit.expanded (0.0f, 2.0f), 5.0f);
    g.setColour (s.isEnabled() ? accent : kiwi::textFaint);
    g.fillRoundedRectangle (lit, 3.0f);
    if (lo < 0.0 && hi > 0.0)
    {
        g.setColour (kiwi::textFaint);
        g.fillRect (zeroX - 0.5f, bar.getY() - 2.0f, 1.0f, bar.getHeight() + 4.0f);
    }
    const auto tone = sleek::graphite (accent);
    const auto thumb = Rectangle<float> (px - 3.5f, r.getCentreY() - 8.0f, 7.0f, 16.0f);
    g.setColour (Colours::black.withAlpha (0.5f));
    g.fillRoundedRectangle (thumb.translated (0.0f, 1.5f), 3.5f);
    g.setGradientFill (ColourGradient (Colour (0xfff4f4f8), thumb.getX(), thumb.getY(), Colour (0xffb9bac6), thumb.getX(), thumb.getBottom(), false));
    g.fillRoundedRectangle (thumb, 3.5f);
    g.setColour (tone.bezel);
    g.drawRoundedRectangle (thumb, 3.5f, 1.0f);
}

// ---- buttons ----------------------------------------------------------------------------------------------------------------
void KiwiLookAndFeel::drawToggleButton (Graphics& g, ToggleButton& b, bool highlighted, bool down)
{
    const auto accent = b.findColour (ToggleButton::tickColourId);
    const bool on = b.getToggleState();
    const auto style = b.getProperties()[kiwi::styleId].toString();
    auto r = b.getLocalBounds().toFloat();

    if (style == "power")        // a round power switch that lights up, the text (if any) beside it
    {
        const float d = jmin (r.getHeight(), 16.0f);
        auto dot = r.removeFromLeft (d).withSizeKeepingCentre (d, d).reduced (1.0f);
        if (on)
        {
            g.setColour (accent.withAlpha (0.28f));
            g.fillEllipse (dot.expanded (2.0f));
            g.setGradientFill (ColourGradient (accent.brighter (0.35f), dot.getX(), dot.getY(), accent.darker (0.15f), dot.getX(), dot.getBottom(), false));
        }
        else g.setGradientFill (ColourGradient (Colour (0xff2c2e37), dot.getX(), dot.getY(), Colour (0xff121318), dot.getX(), dot.getBottom(), false));
        g.fillEllipse (dot);
        g.setColour (on ? Colours::white.withAlpha (0.5f) : (highlighted ? kiwi::textDim : Colours::black));
        g.drawEllipse (dot, 1.0f);
        // the power glyph
        const auto c = dot.getCentre();
        const float pr = dot.getWidth() * 0.26f;
        Path p;
        p.addCentredArc (c.x, c.y, pr, pr, 0.0f, 0.65f, MathConstants<float>::twoPi - 0.65f, true);
        p.startNewSubPath (c.x, c.y - pr - 1.0f);
        p.lineTo (c.x, c.y - 0.5f);
        g.setColour (on ? kiwi::bgDeep : kiwi::textDim);
        g.strokePath (p, PathStrokeType (1.4f, PathStrokeType::curved, PathStrokeType::rounded));
        if (b.getButtonText().isNotEmpty())
        {
            g.setColour (on ? kiwi::text : kiwi::textDim);
            g.setFont (kiwi::caps (11.5f));
            g.drawFittedText (b.getButtonText(), r.withTrimmedLeft (5.0f).toNearestInt(), Justification::centredLeft, 1);
        }
        return;
    }

    // a pill with the text inside: it fills with light when on
    sleek::pill (g, r.expanded (1.0f), sleek::graphite (accent), on, highlighted && b.isEnabled(), down, b.isEnabled() ? 1.0f : 0.45f, 0, 9.0f);
    g.setColour (on ? kiwi::bgDeep : (b.isEnabled() ? kiwi::textDim : kiwi::textFaint));
    g.setFont (kiwi::caps (jmin (11.5f, r.getHeight() * 0.62f)));
    g.drawFittedText (b.getButtonText(), r.toNearestInt().reduced (2, 0), Justification::centred, 1);
}

void KiwiLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool highlighted, bool down)
{
    const bool on = b.getToggleState();
    auto r = b.getLocalBounds().toFloat();
    const auto accent = b.findColour (TextButton::buttonOnColourId);
    const bool tab = b.getProperties()[kiwi::styleId].toString() == "tab";
    if (tab)                     // a tab: a sheet of glass, and under the one that is open a line of light
    {
        r = r.reduced (0.5f);
        if (on || highlighted)
        {
            g.setColour (Colours::white.withAlpha (on ? 0.07f : 0.035f));
            g.fillRoundedRectangle (r, 10.0f);
        }
        if (on)
        {
            const auto line = r.removeFromBottom (3.0f).reduced (14.0f, 0.0f);
            g.setColour (accent.withAlpha (0.25f));
            g.fillRoundedRectangle (line.expanded (2.0f, 2.0f), 3.0f);
            g.setColour (accent);
            g.fillRoundedRectangle (line, 1.5f);
        }
        return;
    }
    sleek::pill (g, r.expanded (1.0f), sleek::graphite (accent), on, highlighted && b.isEnabled(), down, b.isEnabled() ? 1.0f : 0.45f, b.getConnectedEdgeFlags(), 10.0f);
}

void KiwiLookAndFeel::drawButtonText (Graphics& g, TextButton& b, bool highlighted, bool)
{
    const bool tab = b.getProperties()[kiwi::styleId].toString() == "tab";
    const bool on = b.getToggleState();
    if (tab)
        g.setColour (on ? kiwi::text : (highlighted ? kiwi::text.withAlpha (0.8f) : kiwi::textDim));
    else
        g.setColour (b.findColour (on ? TextButton::textColourOnId : TextButton::textColourOffId).withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.5f));
    g.setFont (getTextButtonFont (b, b.getHeight()));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (4, 0), Justification::centred, 1);
}

Font KiwiLookAndFeel::getTextButtonFont (TextButton& b, int h)
{
    if (b.getProperties()[kiwi::styleId].toString() == "tab")
        return kiwi::caps (jmin (14.0f, (float) h * 0.5f));
    return kiwi::caps (jmin (12.0f, (float) h * 0.55f));
}

// ---- menus ------------------------------------------------------------------------------------------------------------------
void KiwiLookAndFeel::drawComboBox (Graphics& g, int w, int h, bool down, int, int, int, int, ComboBox& box)
{
    const auto r = Rectangle<float> (0.0f, 0.0f, (float) w, (float) h);
    const auto arrowColour = box.findColour (ComboBox::arrowColourId);
    sleek::pill (g, r.expanded (1.0f), sleek::graphite (arrowColour), false, box.isMouseOver (true) && box.isEnabled(), down, box.isEnabled() ? 1.0f : 0.45f, 0, 9.0f);

    const float ax = (float) w - 13.0f, ay = (float) h * 0.5f;
    Path arrow;                                                             // a chevron
    arrow.startNewSubPath (ax - 4.0f, ay - 2.0f);  arrow.lineTo (ax, ay + 2.2f);  arrow.lineTo (ax + 4.0f, ay - 2.0f);
    g.setColour (arrowColour.withAlpha (box.isEnabled() ? 1.0f : 0.4f));
    g.strokePath (arrow, PathStrokeType (1.6f, PathStrokeType::curved, PathStrokeType::rounded));
}

Font KiwiLookAndFeel::getComboBoxFont (ComboBox& box)
{
    return kiwi::font (jmin (13.0f, (float) box.getHeight() * 0.6f));
}

void KiwiLookAndFeel::positionComboBoxText (ComboBox& box, Label& label)
{
    label.setBounds (6, 0, box.getWidth() - 26, box.getHeight());
    label.setFont (getComboBoxFont (box));
    label.setMinimumHorizontalScale (0.8f);
}

void KiwiLookAndFeel::drawPopupMenuBackground (Graphics& g, int w, int h)
{
    g.fillAll (findColour (PopupMenu::backgroundColourId));
    g.setColour (Colours::white.withAlpha (0.14f));
    g.drawRect (0, 0, w, h);
}

Font KiwiLookAndFeel::getPopupMenuFont()
{
    return kiwi::font (14.0f);
}

// ---- tooltips ---------------------------------------------------------------------------------------------------------------
void KiwiLookAndFeel::drawTooltip (Graphics& g, const String& text, int w, int h)
{
    auto r = Rectangle<float> (0.0f, 0.0f, (float) w, (float) h);
    g.setColour (findColour (TooltipWindow::backgroundColourId));
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (findColour (TooltipWindow::outlineColourId));
    g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);
    g.setColour (findColour (TooltipWindow::textColourId));
    g.setFont (kiwi::font (13.0f));
    g.drawFittedText (text, Rectangle<int> (0, 0, w, h).reduced (8, 3), Justification::centredLeft, 3);
}

Rectangle<int> KiwiLookAndFeel::getTooltipBounds (const String& tipText, Point<int> screenPos, Rectangle<int> parentArea)
{
    const int w = jmin (360, GlyphArrangement::getStringWidthInt (kiwi::font (13.0f), tipText) + 18);
    const int h = 24;
    return Rectangle<int> (screenPos.x > parentArea.getCentreX() ? screenPos.x - (w + 12) : screenPos.x + 24,
                           screenPos.y > parentArea.getCentreY() ? screenPos.y - (h + 6) : screenPos.y + 6, w, h)
        .constrainedWithin (parentArea);
}

} // namespace skweepy::wt
