#include "CelestialLookAndFeel.h"

using namespace juce;

namespace skweepy::ui::celestial
{

namespace
{
    Rectangle<float> plateBounds (const Component& c)
    {
        const float insetY = (float) (int) c.getProperties().getWithDefault (ui::props::insetY, 0);
        return c.getLocalBounds().toFloat().reduced (1.5f, 1.5f + insetY);
    }

    Font tooltipFont()                     { return serif (14.0f); }

    TextLayout layoutTooltip (const String& text)
    {
        AttributedString s;
        s.setJustification (Justification::centredLeft);
        s.append (text, tooltipFont(), colour::ivory);
        TextLayout layout;
        layout.createLayout (s, 300.0f);
        return layout;
    }

    const Colour menuBackground { 0xf2120e22 };
}

CelestialLookAndFeel::CelestialLookAndFeel()
    : LookAndFeel_V4 (getDarkColourScheme())
{
    setColour (PopupMenu::backgroundColourId, menuBackground);
    setColour (PopupMenu::textColourId, colour::ivory);
    setColour (PopupMenu::highlightedBackgroundColourId, colour::gold);
    setColour (PopupMenu::highlightedTextColourId, colour::night);
    setColour (ComboBox::textColourId, colour::goldLight);
    setColour (ComboBox::arrowColourId, colour::gold);
    setColour (Label::textColourId, colour::ivory);
    setColour (TextButton::buttonOnColourId, colour::gold);
    setColour (TextButton::textColourOffId, colour::goldLight);
    setColour (TextButton::textColourOnId, colour::night);
    setColour (TooltipWindow::backgroundColourId, menuBackground);
    setColour (TooltipWindow::textColourId, colour::ivory);
    setColour (AlertWindow::backgroundColourId, Colour (0xff15102a));
    setColour (AlertWindow::textColourId, colour::ivory);
    setColour (AlertWindow::outlineColourId, colour::goldDeep);
    setColour (TextEditor::backgroundColourId, Colour (0xff0a0816));
    setColour (TextEditor::textColourId, colour::ivory);
    setColour (TextEditor::highlightColourId, colour::gold.withAlpha (0.4f));
    setColour (TextEditor::outlineColourId, colour::goldDeep);
    setColour (TextEditor::focusedOutlineColourId, colour::gold);
    setColour (CaretComponent::caretColourId, colour::gold);
}

Font CelestialLookAndFeel::getTextButtonFont (TextButton&, int buttonHeight)
{
    return caps (jlimit (11.0f, 13.0f, (float) buttonHeight * 0.4f), 0.08f);
}

void CelestialLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool highlighted, bool down)
{
    auto r = plateBounds (b);
    const bool lit = b.getToggleState();
    const bool round = (bool) b.getProperties().getWithDefault (props::round, false);

    if (round)
        r = r.withSizeKeepingCentre (jmin (r.getWidth(), r.getHeight()), jmin (r.getWidth(), r.getHeight()));

    const float corner = round ? r.getHeight() * 0.5f : jmin (r.getHeight() * 0.5f, 9.0f);

    Graphics::ScopedSaveState state (g);

    if (! b.isEnabled())
        g.setOpacity (0.4f);

    if (lit)
    {
        g.setColour (colour::gold.withAlpha (0.25f));
        g.fillRoundedRectangle (r.expanded (2.5f), corner + 2.5f);
        ColourGradient fill (colour::goldLight, 0.0f, r.getY(), colour::goldDeep, 0.0f, r.getBottom(), false);
        fill.addColour (0.5, colour::gold);
        g.setGradientFill (fill);
        g.fillRoundedRectangle (r, corner);
        g.setColour (Colours::white.withAlpha (0.5f));
        g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.0f);
        return;
    }

    g.setColour (Colours::black.withAlpha (down ? 0.55f : (highlighted ? 0.32f : 0.4f)));
    g.fillRoundedRectangle (r, corner);
    g.setColour (colour::gold.withAlpha (highlighted ? 0.12f : 0.05f));
    g.fillRoundedRectangle (r.reduced (1.0f), corner);
    g.setColour (colour::gold.withAlpha (highlighted ? 0.95f : 0.6f));
    g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.0f);
}

void CelestialLookAndFeel::drawButtonText (Graphics& g, TextButton& b, bool highlighted, bool down)
{
    auto area = plateBounds (b).translated (0.0f, down ? 0.8f : 0.0f);
    const bool lit = b.getToggleState();
    const auto colourToUse = (lit ? colour::night : (highlighted ? colour::goldLight : colour::gold)).withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.4f);
    const auto glyph = b.getProperties()[ui::props::glyph].toString();

    if (glyph.isNotEmpty())
    {
        if ((bool) b.getProperties().getWithDefault (props::round, false))
            area = area.withSizeKeepingCentre (jmin (area.getWidth(), area.getHeight()), jmin (area.getWidth(), area.getHeight()));

        drawGlyph (g, glyph, area, colourToUse);
        return;
    }

    g.setColour (colourToUse);
    g.setFont (getTextButtonFont (b, roundToInt (area.getHeight())));
    g.drawFittedText (b.getButtonText(), area.reduced (4.0f, 1.0f).toNearestInt(), Justification::centred, 1, 0.8f);
}

//==============================================================================
void CelestialLookAndFeel::drawComboBox (Graphics& g, int, int, bool isButtonDown, int, int, int, int, ComboBox& box)
{
    const auto r = plateBounds (box);
    const bool over = box.isMouseOver (true);
    const float corner = jmin (r.getHeight() * 0.5f, 9.0f);

    g.setColour (Colours::black.withAlpha (isButtonDown ? 0.6f : 0.45f));
    g.fillRoundedRectangle (r, corner);
    g.setColour (colour::gold.withAlpha (over ? 0.1f : 0.05f));
    g.fillRoundedRectangle (r.reduced (1.0f), corner);
    g.setColour (colour::gold.withAlpha (over ? 0.95f : 0.62f));
    g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.0f);

    const float ax = r.getRight() - 12.0f, ay = r.getCentreY();
    Path arrow;
    arrow.startNewSubPath (ax - 4.0f, ay - 2.0f);
    arrow.lineTo (ax, ay + 2.5f);
    arrow.lineTo (ax + 4.0f, ay - 2.0f);
    g.setColour (colour::gold.withAlpha (box.isEnabled() ? 0.95f : 0.35f));
    g.strokePath (arrow, PathStrokeType (1.5f, PathStrokeType::curved, PathStrokeType::rounded));
}

Font CelestialLookAndFeel::getComboBoxFont (ComboBox&)
{
    return serif (14.0f, true);
}

void CelestialLookAndFeel::positionComboBoxText (ComboBox& box, Label& label)
{
    label.setBounds (8, 1, box.getWidth() - 8 - 22, box.getHeight() - 2);
    label.setBorderSize ({ 1, 1, 1, 1 });
    label.setFont (getComboBoxFont (box));
    label.setJustificationType (Justification::centredLeft);
    label.setMinimumHorizontalScale (0.7f);
}

//==============================================================================
Font CelestialLookAndFeel::getPopupMenuFont()
{
    return serif (15.0f);
}

void CelestialLookAndFeel::drawPopupMenuBackground (Graphics& g, int width, int height)
{
    g.fillAll (findColour (PopupMenu::backgroundColourId));
    g.setColour (colour::goldDeep.withAlpha (0.9f));
    g.drawRect (0, 0, width, height, 1);
}

void CelestialLookAndFeel::drawPopupMenuItem (Graphics& g, const Rectangle<int>& area,
                                              bool isSeparator, bool isActive, bool isHighlighted, bool isTicked, bool hasSubMenu,
                                              const String& text, const String&, const Drawable*, const Colour* textColour)
{
    if (isSeparator)
    {
        g.setColour (colour::gold.withAlpha (0.3f));
        g.fillRect (area.reduced (10, 0).withSizeKeepingCentre (area.getWidth() - 20, 1));
        return;
    }

    auto r = area.reduced (3, 1);
    auto c = textColour != nullptr ? *textColour : findColour (PopupMenu::textColourId);

    if (isHighlighted && isActive)
    {
        g.setGradientFill (ColourGradient (colour::goldLight, 0.0f, (float) r.getY(), colour::goldDeep, 0.0f, (float) r.getBottom(), false));
        g.fillRoundedRectangle (r.toFloat(), 4.0f);
        c = findColour (PopupMenu::highlightedTextColourId);
    }

    if (! isActive)
        c = c.withMultipliedAlpha (0.4f);

    if (isTicked)
        drawSparkle (g, { (float) r.getX() + 12.0f, (float) r.getCentreY() }, 5.0f, isHighlighted ? c : colour::gold);

    g.setColour (c);
    g.setFont (getPopupMenuFont());
    g.drawFittedText (text, r.withTrimmedLeft (24).withTrimmedRight (hasSubMenu ? 18 : 8), Justification::centredLeft, 1, 0.85f);

    if (hasSubMenu)
    {
        const float x = (float) r.getRight() - 12.0f, y = (float) r.getCentreY();
        Path p;
        p.addTriangle (x - 3.0f, y - 5.0f, x - 3.0f, y + 5.0f, x + 3.0f, y);
        g.fillPath (p);
    }
}

void CelestialLookAndFeel::getIdealPopupMenuItemSize (const String& text, bool isSeparator, int, int& idealWidth, int& idealHeight)
{
    if (isSeparator)
    {
        idealWidth = 50;
        idealHeight = 9;
        return;
    }

    idealHeight = 32;
    idealWidth = GlyphArrangement::getStringWidthInt (getPopupMenuFont(), text) + 60;
}

//==============================================================================
Rectangle<int> CelestialLookAndFeel::getTooltipBounds (const String& tipText, Point<int> screenPos, Rectangle<int> parentArea)
{
    const auto layout = layoutTooltip (tipText);
    const int w = (int) std::ceil (layout.getWidth()) + 26;
    const int h = (int) std::ceil (layout.getHeight()) + 16;

    return Rectangle<int> (screenPos.x > parentArea.getCentreX() ? screenPos.x - (w + 12) : screenPos.x + 22,
                           screenPos.y > parentArea.getCentreY() ? screenPos.y - (h + 8) : screenPos.y + 10,
                           w, h).constrainedWithin (parentArea);
}

void CelestialLookAndFeel::drawTooltip (Graphics& g, const String& text, int width, int height)
{
    const auto bounds = Rectangle<int> (width, height).toFloat();
    g.fillAll (findColour (TooltipWindow::backgroundColourId));
    g.setGradientFill (ColourGradient (colour::goldLight, 0.0f, 0.0f, colour::goldDeep, 0.0f, bounds.getBottom(), false));
    g.fillRect (bounds.withWidth (2.0f).translated (6.0f, 0.0f).reduced (0.0f, 6.0f));
    g.setColour (colour::goldDeep.withAlpha (0.9f));
    g.drawRect (bounds, 1.0f);

    layoutTooltip (text).draw (g, bounds.reduced (13.0f, 8.0f).withTrimmedLeft (3.0f));
}

Font CelestialLookAndFeel::getAlertWindowTitleFont()     { return serif (18.0f, true); }
Font CelestialLookAndFeel::getAlertWindowMessageFont()   { return serif (15.0f); }
Font CelestialLookAndFeel::getAlertWindowFont()          { return serif (14.5f); }

} // namespace skweepy::ui::celestial
