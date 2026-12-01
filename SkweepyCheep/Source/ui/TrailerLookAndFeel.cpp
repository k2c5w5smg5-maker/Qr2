#include "TrailerLookAndFeel.h"

using namespace juce;

namespace skweepy::ui
{

Colour palette::macro (int index)
{
    static const Colour colours[] = { Colour (0xffd9326b), Colour (0xff7a4df5), Colour (0xff23975a), Colour (0xff177fd6) };
    return colours[jlimit (0, 3, index)];
}

Font font (float height, bool bold)
{
    return Font (FontOptions (height, bold ? Font::bold : Font::plain));
}

Font capsFont (float height)
{
    return font (height, true).withExtraKerningFactor (0.1f);
}

//==============================================================================
namespace art
{

void drawRivet (Graphics& g, Point<float> p, float r)
{
    g.setColour (Colours::black.withAlpha (0.30f));
    g.fillEllipse (p.x - r + 0.4f, p.y - r + 0.8f, r * 2.0f, r * 2.0f);

    g.setGradientFill (ColourGradient (Colour (0xfffbfcfd), p.x - r * 0.5f, p.y - r * 0.6f,
                                       Colour (0xff76828d), p.x + r, p.y + r, true));
    g.fillEllipse (p.x - r, p.y - r, r * 2.0f, r * 2.0f);
}

void drawRivetLine (Graphics& g, Point<float> from, Point<float> to, float spacing)
{
    const float length = from.getDistanceFrom (to);
    const int count = jmax (1, roundToInt (length / spacing));

    for (int i = 0; i <= count; ++i)
        drawRivet (g, from + (to - from) * ((float) i / (float) count));
}

void drawRivetsAlongPath (Graphics& g, const Path& path, float spacing)
{
    PathFlatteningIterator it (path, AffineTransform(), 0.5f);
    float carried = spacing * 0.5f;

    while (it.next())
    {
        const Point<float> a (it.x1, it.y1), b (it.x2, it.y2);
        const float len = a.getDistanceFrom (b);

        if (len <= 0.0f)
            continue;

        float pos = spacing - carried;

        while (pos <= len)
        {
            drawRivet (g, a + (b - a) * (pos / len));
            pos += spacing;
        }

        carried = len - (pos - spacing);
    }
}

void fillChrome (Graphics& g, Rectangle<float> r, float corner)
{
    ColourGradient chrome (Colour (0xfffdfefe), r.getX(), r.getY(), Colour (0xff89949e), r.getX(), r.getBottom(), false);
    chrome.addColour (0.42, Colour (0xffd3dadf));
    chrome.addColour (0.55, Colour (0xff8d98a2));
    chrome.addColour (0.80, Colour (0xffc6cdd3));
    g.setGradientFill (chrome);
    g.fillRoundedRectangle (r, corner);
    g.setColour (Colour (0xff2c353d).withAlpha (0.75f));
    g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.0f);
}

void drawGlass (Graphics& g, Rectangle<float> r, float corner, float frame)
{
    g.setColour (Colours::black.withAlpha (0.22f));
    g.fillRoundedRectangle (r.translated (0.0f, 1.5f), corner);

    fillChrome (g, r, corner);

    const auto inner = r.reduced (frame);
    const float innerCorner = jmax (1.0f, corner - frame);
    g.setColour (Colour (0xff04080b));
    g.fillRoundedRectangle (inner, innerCorner);

    const auto glass = inner.reduced (1.0f);
    const float glassCorner = jmax (1.0f, innerCorner - 1.0f);
    g.setGradientFill (ColourGradient (palette::glassTop, glass.getX(), glass.getY(),
                                       palette::glassBottom, glass.getX(), glass.getBottom(), false));
    g.fillRoundedRectangle (glass, glassCorner);

    Graphics::ScopedSaveState state (g);
    Path clip;
    clip.addRoundedRectangle (glass, glassCorner);
    g.reduceClipRegion (clip);

    // a faint diagonal sheen and the shadow of the frame, so it reads as glass rather than a black box
    Path sheen;
    const float w = glass.getWidth();
    sheen.addQuadrilateral (glass.getX() + w * 0.06f, glass.getY(), glass.getX() + jmin (w * 0.20f, w * 0.06f + 90.0f), glass.getY(),
                            glass.getX() + jmin (w * 0.20f, w * 0.06f + 90.0f) - glass.getHeight() * 0.5f, glass.getBottom(),
                            glass.getX() + w * 0.06f - glass.getHeight() * 0.5f, glass.getBottom());
    g.setColour (Colours::white.withAlpha (0.035f));
    g.fillPath (sheen);

    const float shade = jmin (9.0f, glass.getHeight() * 0.3f);
    g.setGradientFill (ColourGradient (Colours::black.withAlpha (0.5f), 0.0f, glass.getY(),
                                       Colours::transparentBlack, 0.0f, glass.getY() + shade, false));
    g.fillRect (glass.withHeight (shade));
}

void drawMetalPlate (Graphics& g, Rectangle<float> r, float corner, const PlateState& s)
{
    if (s.lit)
    {
        g.setColour (s.litColour.withAlpha (0.28f));
        g.fillRoundedRectangle (r.expanded (2.5f), corner + 2.5f);
    }

    g.setColour (Colours::black.withAlpha (0.25f));
    g.fillRoundedRectangle (r.translated (0.0f, s.down ? 0.5f : 1.4f), corner);

    Colour top (0xfffafbfc), bottom (0xffc3cbd2);

    if (s.lit)
    {
        top = s.litColour.interpolatedWith (Colours::white, 0.45f);
        bottom = s.litColour;
    }

    if (s.down)
        std::swap (top, bottom);
    else if (s.over)
    {
        top = top.brighter (0.2f);
        bottom = bottom.brighter (0.25f);
    }

    g.setGradientFill (ColourGradient (top, r.getX(), r.getY(), bottom, r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, corner);

    g.setColour (Colours::white.withAlpha (s.down ? 0.15f : 0.6f));
    g.drawRoundedRectangle (r.reduced (1.5f), jmax (1.0f, corner - 1.0f), 1.0f);
    g.setColour ((s.lit ? s.litColour.darker (0.75f) : Colour (0xff4a555f)).withAlpha (0.95f));
    g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.0f);
}

void drawLamp (Graphics& g, Rectangle<float> r, Colour colour, bool on)
{
    const auto c = r.getCentre();
    const float radius = jmin (r.getWidth(), r.getHeight()) * 0.5f;
    const auto bezel = Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (c);

    if (on)
    {
        g.setGradientFill (ColourGradient (colour.withAlpha (0.55f), c.x, c.y,
                                           colour.withAlpha (0.0f), c.x + radius * 1.9f, c.y, true));
        g.fillEllipse (bezel.expanded (radius * 0.9f));
    }

    g.setColour (Colours::black.withAlpha (0.3f));
    g.fillEllipse (bezel.translated (0.0f, 1.0f));
    g.setGradientFill (ColourGradient (Colour (0xfffdfefe), c.x, bezel.getY(), Colour (0xff6d7882), c.x, bezel.getBottom(), false));
    g.fillEllipse (bezel);
    g.setColour (Colour (0xff2a323a).withAlpha (0.8f));
    g.drawEllipse (bezel.reduced (0.5f), 1.0f);

    const auto lens = bezel.reduced (radius * 0.24f);
    const float lr = lens.getWidth() * 0.5f;

    if (on)
    {
        ColourGradient glow (Colour (0xfffff7dc), c.x - lr * 0.25f, c.y - lr * 0.3f, colour.darker (0.25f), c.x + lr, c.y + lr, true);
        glow.addColour (0.45, colour);
        g.setGradientFill (glow);
    }
    else
    {
        const auto dark = colour.withMultipliedSaturation (0.55f);
        g.setGradientFill (ColourGradient (dark.darker (1.4f), c.x - lr * 0.3f, c.y - lr * 0.4f, dark.darker (3.2f), c.x + lr, c.y + lr, true));
    }

    g.fillEllipse (lens);
    g.setColour (Colours::black.withAlpha (0.55f));
    g.drawEllipse (lens, 0.8f);
    g.setColour (Colours::white.withAlpha (on ? 0.75f : 0.3f));
    g.fillEllipse (c.x - lr * 0.55f, c.y - lr * 0.62f, lr * 0.5f, lr * 0.36f);
}

void drawStampedText (Graphics& g, const String& text, Rectangle<float> area, Justification just, const Font& f, Colour colour)
{
    g.setFont (f);
    g.setColour (Colours::white.withAlpha (0.55f));
    g.drawText (text, area.translated (0.0f, 1.0f), just, false);
    g.setColour (colour);
    g.drawText (text, area, just, false);
}

void strokeGlow (Graphics& g, const Path& path, Colour colour, float thickness)
{
    const auto joint = PathStrokeType::curved;
    const auto cap = PathStrokeType::rounded;
    g.setColour (colour.withAlpha (0.07f));
    g.strokePath (path, PathStrokeType (thickness * 5.0f, joint, cap));
    g.setColour (colour.withAlpha (0.16f));
    g.strokePath (path, PathStrokeType (thickness * 2.8f, joint, cap));
    g.setColour (colour.interpolatedWith (Colours::white, 0.25f));
    g.strokePath (path, PathStrokeType (thickness, joint, cap));
}

float knobTrackRadius (Rectangle<float> area)
{
    return jmin (area.getWidth(), area.getHeight()) * 0.5f - 3.5f;
}

float knobAngle (float value01)
{
    return MathConstants<float>::pi * (1.25f + 1.5f * jlimit (0.0f, 1.0f, value01));
}

void strokeKnobArc (Graphics& g, Point<float> centre, float radius, float from01, float to01, Colour colour, float thickness)
{
    const float a = knobAngle (jmin (from01, to01)), b = knobAngle (jmax (from01, to01));

    if (b - a < 0.002f)
        return;

    Path arc;
    arc.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, a, b, true);
    g.setColour (colour);
    g.strokePath (arc, PathStrokeType (thickness, PathStrokeType::curved, PathStrokeType::rounded));
}

void drawKnob (Graphics& g, const KnobSpec& k)
{
    const auto c = k.area.getCentre();
    const float trackR = knobTrackRadius (k.area);
    const float capR = trackR - 4.2f;

    if (capR < 4.0f)
        return;

    // engraved track, then the lit part of it
    strokeKnobArc (g, c.translated (0.0f, 0.8f), trackR, 0.0f, 1.0f, Colours::white.withAlpha (0.45f), 3.6f);
    strokeKnobArc (g, c, trackR, 0.0f, 1.0f, palette::groove.withAlpha (0.78f), 3.6f);
    strokeKnobArc (g, c, trackR, k.arcFrom, k.value, k.accent, 2.4f);

    const auto cap = Rectangle<float> (capR * 2.0f, capR * 2.0f).withCentre (c);
    g.setColour (Colours::black.withAlpha (0.30f));
    g.fillEllipse (cap.translated (0.0f, 2.0f).expanded (0.5f));

    // chrome skirt
    g.setGradientFill (ColourGradient (Colour (0xffffffff), c.x, cap.getY(), Colour (0xff59646e), c.x, cap.getBottom(), false));
    g.fillEllipse (cap);

    const float topR = capR - (k.chrome ? 2.2f : 1.6f);
    const auto top = Rectangle<float> (topR * 2.0f, topR * 2.0f).withCentre (c);

    if (k.chrome)
    {
        ColourGradient metal (Colour (0xfff9fbfc), c.x, top.getY(), Colour (0xffd7dde2), c.x, top.getBottom(), false);
        metal.addColour (0.48, Colour (0xffb9c2c9));
        metal.addColour (0.56, Colour (0xff8a959f));
        g.setGradientFill (metal);
        g.fillEllipse (top);
        g.setColour (Colour (0xff39434c).withAlpha (0.7f));
        g.drawEllipse (top, 0.9f);

        const auto dish = top.reduced (topR * 0.24f);
        g.setGradientFill (ColourGradient (Colour (0xffaeb8c0), c.x, dish.getY(), Colour (0xfff4f6f8), c.x, dish.getBottom(), false));
        g.fillEllipse (dish);
        g.setColour (Colours::white.withAlpha (0.7f));
        g.drawEllipse (dish.translated (0.0f, 0.8f), 0.8f);
        g.setColour (Colour (0xff4b5660).withAlpha (0.55f));
        g.drawEllipse (dish, 0.8f);
    }
    else
    {
        g.setGradientFill (ColourGradient (Colour (0xff596069), c.x - topR * 0.4f, c.y - topR * 0.55f,
                                           Colour (0xff0e1012), c.x + topR * 0.4f, c.y + topR, true));
        g.fillEllipse (top);
        g.setColour (Colours::black.withAlpha (0.8f));
        g.drawEllipse (top, 0.8f);

        Path shine;
        shine.addCentredArc (c.x, c.y, topR - 1.2f, topR - 1.2f, 0.0f,
                             -MathConstants<float>::pi * 0.42f, MathConstants<float>::pi * 0.12f, true);
        g.setColour (Colours::white.withAlpha (0.22f));
        g.strokePath (shine, PathStrokeType (1.1f, PathStrokeType::curved, PathStrokeType::rounded));
    }

    const bool hasDot = ! k.capDot.isTransparent();

    if (hasDot)
    {
        const float dotR = topR * 0.5f;
        const auto dot = Rectangle<float> (dotR * 2.0f, dotR * 2.0f).withCentre (c);
        g.setColour (k.capDot);
        g.fillEllipse (dot);
        g.setColour (Colours::white.withAlpha (0.35f));
        g.drawEllipse (dot.reduced (0.5f), 0.8f);

        if (k.capText.isNotEmpty())
        {
            g.setColour (Colours::white);
            g.setFont (font (jmax (11.0f, dotR * 1.25f), true));
            g.drawText (k.capText, dot.expanded (2.0f), Justification::centred, false);
        }
    }

    // pointer
    const float angle = knobAngle (k.value);
    const Point<float> dir (std::sin (angle), -std::cos (angle));
    const float inner = topR * (hasDot ? 0.62f : 0.28f), outer = topR * 0.93f;
    g.setColour (k.chrome ? palette::ink : Colour (0xfffffbf0));
    g.drawLine (Line<float> (c + dir * inner, c + dir * outer), jmax (2.0f, topR * 0.16f));
}

} // namespace art

//==============================================================================
namespace
{
    Rectangle<float> plateBounds (const Component& c)
    {
        const float insetY = (float) (int) c.getProperties().getWithDefault (props::insetY, 0);
        return c.getLocalBounds().toFloat().reduced (1.5f, 1.5f + insetY);
    }

    Font tooltipFont()                     { return font (13.5f); }

    TextLayout layoutTooltip (const String& text)
    {
        AttributedString s;
        s.setJustification (Justification::centredLeft);
        s.append (text, tooltipFont(), palette::glassText);
        TextLayout layout;
        layout.createLayout (s, 290.0f);
        return layout;
    }
}

TrailerLookAndFeel::TrailerLookAndFeel()
    : LookAndFeel_V4 (getDarkColourScheme())
{
    setColour (PopupMenu::backgroundColourId, Colour (0xff18222b));
    setColour (PopupMenu::textColourId, palette::glassText);
    setColour (PopupMenu::highlightedBackgroundColourId, palette::amber);
    setColour (PopupMenu::highlightedTextColourId, palette::ink);
    setColour (ComboBox::textColourId, palette::ink);
    setColour (ComboBox::arrowColourId, palette::ink);
    setColour (Label::textColourId, palette::ink);
    setColour (TextButton::buttonOnColourId, palette::amber);
    setColour (TextButton::textColourOffId, palette::ink);
    setColour (TextButton::textColourOnId, palette::ink);
    setColour (TooltipWindow::backgroundColourId, Colour (0xff18222b));
    setColour (TooltipWindow::textColourId, palette::glassText);
    setColour (AlertWindow::backgroundColourId, Colour (0xff1c2730));
    setColour (AlertWindow::textColourId, palette::glassText);
    setColour (AlertWindow::outlineColourId, Colour (0xff8a959f));
    setColour (TextEditor::backgroundColourId, Colour (0xff0b151c));
    setColour (TextEditor::textColourId, palette::glassText);
    setColour (TextEditor::highlightColourId, palette::amber.withAlpha (0.45f));
    setColour (TextEditor::outlineColourId, Colour (0xff60707c));
    setColour (TextEditor::focusedOutlineColourId, palette::amber);
    setColour (CaretComponent::caretColourId, palette::amber);
}

Font TrailerLookAndFeel::getTextButtonFont (TextButton&, int buttonHeight)
{
    return font (jlimit (11.5f, 13.5f, (float) buttonHeight * 0.42f), true);
}

void TrailerLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool highlighted, bool down)
{
    art::PlateState s;
    s.down = down;
    s.over = highlighted;
    s.lit = b.getToggleState();
    s.litColour = b.findColour (TextButton::buttonOnColourId);

    Graphics::ScopedSaveState state (g);

    if (! b.isEnabled())
        g.setOpacity (0.45f);

    art::drawMetalPlate (g, plateBounds (b), 5.0f, s);
}

void TrailerLookAndFeel::drawButtonText (Graphics& g, TextButton& b, bool, bool down)
{
    const auto area = plateBounds (b).translated (0.0f, down ? 0.8f : 0.0f);
    const bool lit = b.getToggleState();
    const auto litColour = b.findColour (TextButton::buttonOnColourId);
    const auto colour = (lit && litColour.getPerceivedBrightness() < 0.62f ? Colours::white : palette::ink)
                            .withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.4f);
    const auto glyph = b.getProperties()[props::glyph].toString();

    g.setColour (colour);

    if (glyph.isNotEmpty())
    {
        const auto c = area.getCentre();
        const float s = jmin (area.getWidth(), area.getHeight()) * 0.2f;
        Path p;

        if (glyph == "close")
        {
            p.startNewSubPath (c.x - s, c.y - s);   p.lineTo (c.x + s, c.y + s);
            p.startNewSubPath (c.x + s, c.y - s);   p.lineTo (c.x - s, c.y + s);
            g.strokePath (p, PathStrokeType (2.2f, PathStrokeType::curved, PathStrokeType::rounded));
        }
        else if (glyph == "load")
        {
            // a small waveform with an arrow dropping into it: "make the wave from a sound file"
            const float w = s * 2.2f;
            p.startNewSubPath (c.x, c.y - s * 1.9f);
            p.lineTo (c.x, c.y - s * 0.2f);
            p.startNewSubPath (c.x - s * 0.7f, c.y - s * 0.9f);
            p.lineTo (c.x, c.y - s * 0.2f);
            p.lineTo (c.x + s * 0.7f, c.y - s * 0.9f);
            p.startNewSubPath (c.x - w, c.y + s * 1.1f);
            p.cubicTo (c.x - w * 0.5f, c.y + s * 0.1f, c.x - w * 0.2f, c.y + s * 0.1f, c.x, c.y + s * 1.1f);
            p.cubicTo (c.x + w * 0.2f, c.y + s * 2.1f, c.x + w * 0.5f, c.y + s * 2.1f, c.x + w, c.y + s * 1.1f);
            g.strokePath (p, PathStrokeType (1.7f, PathStrokeType::curved, PathStrokeType::rounded));
        }
        else if (glyph == "smooth")
        {
            // a jagged line becoming a smooth one
            const float w = s * 2.2f, h = s * 0.9f;
            p.startNewSubPath (c.x - w, c.y + h);
            p.lineTo (c.x - w * 0.6f, c.y - h);
            p.lineTo (c.x - w * 0.2f, c.y + h);
            p.cubicTo (c.x + w * 0.15f, c.y - h * 1.6f, c.x + w * 0.6f, c.y - h * 1.6f, c.x + w, c.y + h * 0.2f);
            g.strokePath (p, PathStrokeType (1.8f, PathStrokeType::curved, PathStrokeType::rounded));
        }
        else
        {
            const float dir = glyph == "prev" ? -1.0f : 1.0f;
            p.addTriangle (c.x - dir * s * 0.8f, c.y - s * 1.2f, c.x - dir * s * 0.8f, c.y + s * 1.2f, c.x + dir * s * 1.1f, c.y);
            g.fillPath (p);
        }

        return;
    }

    g.setFont (getTextButtonFont (b, roundToInt (area.getHeight())));
    g.drawFittedText (b.getButtonText(), area.reduced (4.0f, 1.0f).toNearestInt(), Justification::centred, 1, 0.8f);
}

//==============================================================================
namespace
{
    Font comboCaptionFont()               { return font (11.0f, true).withExtraKerningFactor (0.06f); }

    int comboCaptionWidth (const ComboBox& box)
    {
        const auto caption = box.getProperties()[props::caption].toString();
        return caption.isEmpty() ? 0 : GlyphArrangement::getStringWidthInt (comboCaptionFont(), caption) + 5;
    }
}

void TrailerLookAndFeel::drawComboBox (Graphics& g, int, int, bool isButtonDown, int, int, int, int, ComboBox& box)
{
    const auto r = plateBounds (box);
    art::PlateState s;
    s.down = isButtonDown;
    s.over = box.isMouseOver (true);
    art::drawMetalPlate (g, r, 5.0f, s);

    const auto caption = box.getProperties()[props::caption].toString();

    if (caption.isNotEmpty())
    {
        const float w = (float) comboCaptionWidth (box);
        g.setColour (palette::inkSoft);
        g.setFont (comboCaptionFont());
        g.drawText (caption, r.withWidth (w + 8.0f).withTrimmedLeft (7.0f), Justification::centredLeft, false);
        g.setColour (palette::ink.withAlpha (0.22f));
        g.fillRect (r.getX() + w + 6.5f, r.getY() + 5.0f, 1.0f, r.getHeight() - 10.0f);
    }

    const float ax = r.getRight() - 11.0f, ay = r.getCentreY();
    Path arrow;
    arrow.startNewSubPath (ax - 4.0f, ay - 2.0f);
    arrow.lineTo (ax, ay + 2.5f);
    arrow.lineTo (ax + 4.0f, ay - 2.0f);
    g.setColour (palette::ink.withAlpha (box.isEnabled() ? 0.9f : 0.3f));
    g.strokePath (arrow, PathStrokeType (1.8f, PathStrokeType::curved, PathStrokeType::rounded));
}

Font TrailerLookAndFeel::getComboBoxFont (ComboBox&)
{
    return font (12.5f, true);
}

void TrailerLookAndFeel::positionComboBoxText (ComboBox& box, Label& label)
{
    const int caption = comboCaptionWidth (box);
    const int left = caption > 0 ? caption + 11 : 7;
    label.setBounds (left, 1, box.getWidth() - left - 19, box.getHeight() - 2);
    label.setBorderSize ({ 1, 1, 1, 1 });
    label.setFont (getComboBoxFont (box));
    label.setMinimumHorizontalScale (0.7f);
}

//==============================================================================
Font TrailerLookAndFeel::getPopupMenuFont()
{
    return font (14.0f);
}

void TrailerLookAndFeel::drawPopupMenuBackground (Graphics& g, int width, int height)
{
    g.fillAll (findColour (PopupMenu::backgroundColourId));
    g.setColour (Colour (0xff8a959f).withAlpha (0.8f));
    g.drawRect (0, 0, width, height, 1);
}

void TrailerLookAndFeel::drawPopupMenuItem (Graphics& g, const Rectangle<int>& area,
                                            bool isSeparator, bool isActive, bool isHighlighted, bool isTicked, bool hasSubMenu,
                                            const String& text, const String&, const Drawable*, const Colour* textColour)
{
    if (isSeparator)
    {
        g.setColour (palette::glassTextDim.withAlpha (0.35f));
        g.fillRect (area.reduced (10, 0).withSizeKeepingCentre (area.getWidth() - 20, 1));
        return;
    }

    auto r = area.reduced (3, 1);
    auto colour = textColour != nullptr ? *textColour : findColour (PopupMenu::textColourId);

    if (isHighlighted && isActive)
    {
        g.setColour (findColour (PopupMenu::highlightedBackgroundColourId));
        g.fillRoundedRectangle (r.toFloat(), 4.0f);
        colour = findColour (PopupMenu::highlightedTextColourId);
    }

    if (! isActive)
        colour = colour.withMultipliedAlpha (0.4f);

    g.setColour (colour);

    if (isTicked)
    {
        const auto dot = Rectangle<float> (7.0f, 7.0f).withCentre ({ (float) r.getX() + 12.0f, (float) r.getCentreY() });
        g.setColour (isHighlighted ? colour : palette::amber);
        g.fillEllipse (dot);
        g.setColour (colour);
    }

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

void TrailerLookAndFeel::getIdealPopupMenuItemSize (const String& text, bool isSeparator, int, int& idealWidth, int& idealHeight)
{
    if (isSeparator)
    {
        idealWidth = 50;
        idealHeight = 9;
        return;
    }

    idealHeight = 32;   // finger-sized rows
    idealWidth = GlyphArrangement::getStringWidthInt (getPopupMenuFont(), text) + 60;
}

//==============================================================================
void TrailerLookAndFeel::drawLinearSlider (Graphics& g, int x, int y, int width, int height,
                                           float sliderPos, float, float, Slider::SliderStyle, Slider& slider)
{
    // horizontal bipolar "depth" slider drawn on dark glass
    const auto area = Rectangle<int> (x, y, width, height).toFloat();
    const auto track = area.withSizeKeepingCentre (area.getWidth(), 5.0f);
    const auto accent = slider.findColour (Slider::trackColourId);
    const float centreX = track.getCentreX();

    g.setColour (Colours::black.withAlpha (0.55f));
    g.fillRoundedRectangle (track, 2.5f);
    g.setColour (palette::glassTextDim.withAlpha (0.35f));
    g.drawRoundedRectangle (track, 2.5f, 1.0f);

    g.setColour (accent);
    g.fillRoundedRectangle (Rectangle<float>::leftTopRightBottom (jmin (centreX, sliderPos), track.getY(),
                                                                  jmax (centreX, sliderPos), track.getBottom()), 2.5f);
    g.setColour (palette::glassText.withAlpha (0.7f));
    g.fillRect (centreX - 0.5f, track.getY() - 4.0f, 1.0f, track.getHeight() + 8.0f);

    const auto thumb = Rectangle<float> (18.0f, 18.0f).withCentre ({ sliderPos, track.getCentreY() });
    g.setColour (Colours::black.withAlpha (0.4f));
    g.fillEllipse (thumb.translated (0.0f, 1.5f));
    g.setGradientFill (ColourGradient (Colour (0xffffffff), thumb.getX(), thumb.getY(), Colour (0xff8f9aa4), thumb.getX(), thumb.getBottom(), false));
    g.fillEllipse (thumb);
    g.setColour (accent);
    g.fillEllipse (thumb.reduced (5.5f));
}

void TrailerLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int width, int height,
                                           float sliderPosProportional, float, float, Slider&)
{
    art::KnobSpec k;
    k.area = Rectangle<int> (x, y, width, height).toFloat();
    k.value = sliderPosProportional;
    art::drawKnob (g, k);
}

//==============================================================================
Rectangle<int> TrailerLookAndFeel::getTooltipBounds (const String& tipText, Point<int> screenPos, Rectangle<int> parentArea)
{
    const auto layout = layoutTooltip (tipText);
    const int w = (int) std::ceil (layout.getWidth()) + 22;
    const int h = (int) std::ceil (layout.getHeight()) + 14;

    return Rectangle<int> (screenPos.x > parentArea.getCentreX() ? screenPos.x - (w + 12) : screenPos.x + 22,
                           screenPos.y > parentArea.getCentreY() ? screenPos.y - (h + 8) : screenPos.y + 10,
                           w, h).constrainedWithin (parentArea);
}

void TrailerLookAndFeel::drawTooltip (Graphics& g, const String& text, int width, int height)
{
    const auto bounds = Rectangle<int> (width, height).toFloat();
    g.fillAll (findColour (TooltipWindow::backgroundColourId));
    g.setColour (palette::amber.withAlpha (0.8f));
    g.fillRect (bounds.withWidth (3.0f));
    g.setColour (Colour (0xff8a959f).withAlpha (0.8f));
    g.drawRect (bounds, 1.0f);

    layoutTooltip (text).draw (g, bounds.reduced (11.0f, 7.0f));
}

void TrailerLookAndFeel::drawCornerResizer (Graphics& g, int w, int h, bool isMouseOver, bool isMouseDragging)
{
    g.setColour (Colours::white.withAlpha (isMouseOver || isMouseDragging ? 0.8f : 0.45f));

    for (int i = 1; i <= 3; ++i)
    {
        const float o = (float) i * 4.0f;
        g.drawLine ((float) w - o, (float) h - 1.0f, (float) w - 1.0f, (float) h - o, 1.2f);
    }
}

Font TrailerLookAndFeel::getAlertWindowTitleFont()     { return font (17.0f, true); }
Font TrailerLookAndFeel::getAlertWindowMessageFont()   { return font (14.5f); }
Font TrailerLookAndFeel::getAlertWindowFont()          { return font (14.0f); }

} // namespace skweepy::ui
