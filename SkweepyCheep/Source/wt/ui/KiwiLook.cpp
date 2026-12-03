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
    setColour (PopupMenu::backgroundColourId, Colour (0xff1f262e));
    setColour (PopupMenu::textColourId, text);
    setColour (PopupMenu::headerTextColourId, green);
    setColour (PopupMenu::highlightedBackgroundColourId, greenDark);
    setColour (PopupMenu::highlightedTextColourId, Colours::white);
    setColour (TooltipWindow::backgroundColourId, Colour (0xf0101418));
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
    setColour (MidiKeyboardComponent::whiteNoteColourId, Colour (0xffe9edf0));
    setColour (MidiKeyboardComponent::blackNoteColourId, Colour (0xff161b20));
    setColour (MidiKeyboardComponent::keySeparatorLineColourId, Colour (0xff9aa5af));
    setColour (MidiKeyboardComponent::shadowColourId, Colours::black.withAlpha (0.35f));
    setColour (MidiKeyboardComponent::upDownButtonBackgroundColourId, panel);
    setColour (MidiKeyboardComponent::upDownButtonArrowColourId, green);
    setColour (MidiKeyboardComponent::textLabelColourId, textFaint);
}

// ---- knobs ------------------------------------------------------------------------------------------------------------------
void KiwiLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider& s)
{
    const auto accent = s.findColour (Slider::rotarySliderFillColourId);
    const auto r = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.0f);
    const float radius = jmin (r.getWidth(), r.getHeight()) * 0.5f;
    const auto c = r.getCentre();
    const float track = jmax (2.5f, radius * 0.16f);
    const float arcR = radius - track * 0.5f;
    const bool enabled = s.isEnabled();

    // the track
    Path bgArc;
    bgArc.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, a0, a1, true);
    g.setColour (kiwi::bgDeep);
    g.strokePath (bgArc, PathStrokeType (track, PathStrokeType::curved, PathStrokeType::rounded));

    // the value arc: from the start, or from the centre for a bipolar range
    const double lo = s.getMinimum(), hi = s.getMaximum();
    float from = a0;
    if (lo < 0.0 && hi > 0.0)
        from = a0 + (float) s.valueToProportionOfLength (0.0) * (a1 - a0);
    const float to = a0 + pos * (a1 - a0);
    if (std::abs (to - from) > 0.001f)
    {
        Path arc;
        arc.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, jmin (from, to), jmax (from, to), true);
        g.setColour (enabled ? accent : kiwi::textFaint);
        g.strokePath (arc, PathStrokeType (track, PathStrokeType::curved, PathStrokeType::rounded));
    }

    // the cap
    const float capR = arcR - track * 0.5f - 2.0f;
    g.setGradientFill (ColourGradient (Colour (0xff3a4652), c.x, c.y - capR, Colour (0xff222a32), c.x, c.y + capR, false));
    g.fillEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f);
    g.setColour (Colours::black.withAlpha (0.45f));
    g.drawEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f, 1.0f);

    // the pointer
    Path p;
    p.addRoundedRectangle (-1.25f, -capR + 1.5f, 2.5f, capR * 0.62f, 1.2f);
    g.setColour (enabled ? kiwi::text : kiwi::textDim);
    g.fillPath (p, AffineTransform::rotation (to).translated (c));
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
    const auto bar = r.withSizeKeepingCentre (r.getWidth(), jmin (8.0f, r.getHeight())).reduced (1.0f, 0.0f);
    g.setColour (kiwi::bgDeep);
    g.fillRoundedRectangle (bar, 3.0f);

    const double lo = s.getMinimum(), hi = s.getMaximum();
    float zeroX = bar.getX();
    if (lo < 0.0 && hi > 0.0)
        zeroX = bar.getX() + (float) s.valueToProportionOfLength (0.0) * bar.getWidth();
    const float px = jlimit (bar.getX(), bar.getRight(), pos);
    g.setColour (s.isEnabled() ? accent : kiwi::textFaint);
    g.fillRoundedRectangle (Rectangle<float> (jmin (zeroX, px), bar.getY(), std::abs (px - zeroX), bar.getHeight()), 3.0f);
    if (lo < 0.0 && hi > 0.0)
    {
        g.setColour (kiwi::textFaint);
        g.fillRect (zeroX - 0.5f, bar.getY() - 2.0f, 1.0f, bar.getHeight() + 4.0f);
    }
    g.setColour (kiwi::text);
    g.fillRoundedRectangle (Rectangle<float> (px - 2.5f, r.getCentreY() - 7.0f, 5.0f, 14.0f), 2.0f);
}

// ---- buttons ----------------------------------------------------------------------------------------------------------------
void KiwiLookAndFeel::drawToggleButton (Graphics& g, ToggleButton& b, bool highlighted, bool)
{
    const auto accent = b.findColour (ToggleButton::tickColourId);
    const bool on = b.getToggleState();
    const auto style = b.getProperties()[kiwi::styleId].toString();
    auto r = b.getLocalBounds().toFloat();

    if (style == "power")        // a round power switch, the text (if any) beside it
    {
        const float d = jmin (r.getHeight(), 16.0f);
        auto dot = r.removeFromLeft (d).withSizeKeepingCentre (d, d).reduced (1.0f);
        if (on)
        {
            g.setColour (accent.withAlpha (0.25f));
            g.fillEllipse (dot.expanded (1.5f));
        }
        g.setColour (on ? accent : kiwi::bgDeep);
        g.fillEllipse (dot);
        g.setColour (on ? accent.brighter (0.3f) : (highlighted ? kiwi::textDim : kiwi::outline));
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

    // a pill with the text inside: filled with the accent when on
    r = r.reduced (0.5f);
    const float corner = jmin (5.0f, r.getHeight() * 0.5f);
    g.setColour (on ? accent : (highlighted ? kiwi::panelHi.brighter (0.08f) : kiwi::bgDeep));
    g.fillRoundedRectangle (r, corner);
    g.setColour (on ? accent.brighter (0.2f) : kiwi::outline);
    g.drawRoundedRectangle (r, corner, 1.0f);
    g.setColour (on ? kiwi::bgDeep : (b.isEnabled() ? kiwi::textDim : kiwi::textFaint));
    g.setFont (kiwi::caps (jmin (11.5f, r.getHeight() * 0.62f)));
    g.drawFittedText (b.getButtonText(), r.toNearestInt().reduced (2, 0), Justification::centred, 1);
}

void KiwiLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool highlighted, bool down)
{
    const bool on = b.getToggleState();
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const auto accent = b.findColour (TextButton::buttonOnColourId);
    const bool tab = b.getProperties()[kiwi::styleId].toString() == "tab";
    if (tab)
    {
        if (on)
        {
            g.setColour (kiwi::panel);
            g.fillRoundedRectangle (r, 4.0f);
            g.setColour (accent);
            g.fillRoundedRectangle (r.removeFromBottom (3.0f).reduced (10.0f, 0.0f), 1.5f);
        }
        else if (highlighted)
        {
            g.setColour (kiwi::panel.withAlpha (0.5f));
            g.fillRoundedRectangle (r, 4.0f);
        }
        return;
    }
    Colour fill = on ? accent : kiwi::panelHi;
    if (down) fill = fill.brighter (0.15f);
    else if (highlighted) fill = fill.brighter (0.07f);
    g.setColour (fill);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (on ? accent.brighter (0.2f) : kiwi::outline);
    g.drawRoundedRectangle (r, 4.0f, 1.0f);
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
void KiwiLookAndFeel::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& box)
{
    auto r = Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (0.5f);
    g.setColour (box.findColour (ComboBox::backgroundColourId));
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (box.hasKeyboardFocus (false) || box.isMouseOver (true) ? kiwi::textFaint : box.findColour (ComboBox::outlineColourId));
    g.drawRoundedRectangle (r, 4.0f, 1.0f);

    const float ax = (float) w - 11.0f, ay = (float) h * 0.5f;
    Path arrow;
    arrow.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
    g.setColour (box.findColour (ComboBox::arrowColourId).withAlpha (box.isEnabled() ? 1.0f : 0.4f));
    g.fillPath (arrow);
}

Font KiwiLookAndFeel::getComboBoxFont (ComboBox& box)
{
    return kiwi::font (jmin (13.0f, (float) box.getHeight() * 0.6f));
}

void KiwiLookAndFeel::positionComboBoxText (ComboBox& box, Label& label)
{
    label.setBounds (2, 0, box.getWidth() - 20, box.getHeight());
    label.setFont (getComboBoxFont (box));
    label.setMinimumHorizontalScale (0.8f);
}

void KiwiLookAndFeel::drawPopupMenuBackground (Graphics& g, int w, int h)
{
    g.fillAll (findColour (PopupMenu::backgroundColourId));
    g.setColour (kiwi::outline);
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
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (findColour (TooltipWindow::outlineColourId));
    g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);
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
