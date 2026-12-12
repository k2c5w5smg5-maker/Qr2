// The night look all the Skweepy plug-ins share: black glass, soft light, round dials with a lit arc, pill buttons.
// Only drawing: every plug-in keeps its own colours (a Tone) and hands them to these.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_utils/juce_audio_utils.h>

namespace skweepy::sleek
{

struct Tone
{
    juce::Colour accent;                 // the light: arcs, lit buttons, glows
    juce::Colour capTop, capBottom;      // a dial's cap or an unlit button, top to bottom
    juce::Colour capInk;                 // what is written or drawn on a cap
    juce::Colour bezel;                  // the ring round a cap, the trim of a button
};

// a dark cap with white writing: for the plug-ins whose controls are not white
inline Tone graphite (juce::Colour accent)
{
    return { accent, juce::Colour (0xff3a3944), juce::Colour (0xff1b1a22), juce::Colour (0xfff1f0f6), juce::Colour (0xff050507) };
}

// ---- the window: near black, with light coming over the top edge ----------------------------------------------------------------------
inline void window (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour accent,
                    juce::Colour top = juce::Colour (0xff0e0c13), juce::Colour bottom = juce::Colour (0xff040406))
{
    g.setGradientFill (juce::ColourGradient (top, r.getX(), r.getY(), bottom, r.getX(), r.getBottom(), false));
    g.fillRect (r);
    g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.20f), r.getCentreX(), r.getY() - r.getHeight() * 0.35f,
                                             accent.withAlpha (0.0f), r.getCentreX(), r.getY() + r.getHeight() * 0.45f, true));
    g.fillRect (r);
    g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.07f), r.getCentreX(), r.getBottom() + r.getHeight() * 0.5f,
                                             accent.withAlpha (0.0f), r.getCentreX(), r.getBottom() - r.getHeight() * 0.25f, true));
    g.fillRect (r);
}

// ---- grain: a fine speckle laid over a window, so black glass reads as a matte, grained surface. Made once, then tiled. -------------
inline juce::Image makeGrain (int size = 192, juce::int64 seed = 7)
{
    juce::Image image (juce::Image::ARGB, size, size, true);
    juce::Random r (seed);
    juce::Image::BitmapData data (image, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x)
        {
            const float v = r.nextFloat();
            if (v > 0.80f)      data.setPixelColour (x, y, juce::Colours::white.withAlpha (0.05f + 0.20f * r.nextFloat()));
            else if (v < 0.10f) data.setPixelColour (x, y, juce::Colours::black.withAlpha (0.25f + 0.30f * r.nextFloat()));
        }
    return image;
}
inline void grain (juce::Graphics& g, juce::Rectangle<float> r, const juce::Image& tile, float opacity = 0.55f)
{
    if (tile.isNull()) return;
    g.setTiledImageFill (tile, 0, 0, opacity);
    g.fillRect (r);
}

// ---- a card: a sheet of dark glass that groups things; its edge catches the light at the top ---------------------------------------
inline void card (juce::Graphics& g, juce::Rectangle<float> r, float corner = 14.0f)
{
    g.setColour (juce::Colour (0x38000000));
    g.fillRoundedRectangle (r.translated (0.0f, 2.0f), corner);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0x17ffffff), r.getX(), r.getY(), juce::Colour (0x08ffffff), r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, corner);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0x3affffff), r.getX(), r.getY(), juce::Colour (0x0affffff), r.getX(), r.getY() + juce::jmin (r.getHeight(), 60.0f), false));
    g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.0f);
}

// ---- a screen: where a curve or a wave is shown. Black glass set into the card, with a thin lit rim ---------------------------------
inline void screen (juce::Graphics& g, juce::Rectangle<float> r, float corner, juce::Colour accent)
{
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff060509), r.getX(), r.getY(),
                                             juce::Colour (0xff0b0a10).interpolatedWith (accent, 0.16f), r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, corner);
}
inline void screenEdge (juce::Graphics& g, juce::Rectangle<float> r, float corner, juce::Colour accent)
{
    g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.75f), r.getX(), r.getY(), accent.withAlpha (0.22f), r.getX(), r.getBottom(), false));
    g.drawRoundedRectangle (r.reduced (0.6f), corner, 1.2f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0x12ffffff), r.getX(), r.getY(), juce::Colour (0x00ffffff), r.getX(), r.getY() + r.getHeight() * 0.4f, false));
    g.fillRoundedRectangle (r.reduced (1.5f), juce::jmax (1.0f, corner - 1.5f));          // the glass's sheen
}

// ---- a line of light: the stroke, and a soft glow round it -----------------------------------------------------------------------------
inline void glowStroke (juce::Graphics& g, const juce::Path& p, juce::Colour c, float thickness, float alpha = 1.0f)
{
    const auto type = [] (float t) { return juce::PathStrokeType (t, juce::PathStrokeType::curved, juce::PathStrokeType::rounded); };
    g.setColour (c.withMultipliedAlpha (0.10f * alpha));  g.strokePath (p, type (thickness * 4.5f));
    g.setColour (c.withMultipliedAlpha (0.22f * alpha));  g.strokePath (p, type (thickness * 2.4f));
    g.setColour (c.withMultipliedAlpha (alpha));          g.strokePath (p, type (thickness));
}

// ---- a dial: a cap in a black bezel, and round it an arc that lights up as far as the value ------------------------------------------
// (grains: the arc is a ring of small grains that light up one by one, for the plug-in whose theme is grains.
//  origin: where along the travel the light starts - 0 for most, the middle for a control that goes both ways.)
inline void dial (juce::Graphics& g, juce::Rectangle<float> area, float pos, float startAngle, float endAngle, const Tone& t, bool enabled, bool hot,
                  bool grains = false, float origin = 0.0f)
{
    const float d = juce::jmin (area.getWidth(), area.getHeight());
    const auto c = area.getCentre();
    const float alpha = enabled ? 1.0f : 0.4f;
    const float th = juce::jlimit (1.8f, 4.5f, d * 0.058f);                    // how thick the arc is
    const float ra = d * 0.5f - th * 1.25f - 0.5f;                              // the arc's radius: room is left for its glow
    const float rc = ra - th * 0.5f - juce::jmax (2.2f, d * 0.07f);             // the bezel's radius
    const float ri = rc - juce::jmax (1.1f, d * 0.032f);                        // the cap's radius
    const float angle = startAngle + juce::jlimit (0.0f, 1.0f, pos) * (endAngle - startAngle);
    const auto stroke = [] (float w) { return juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded); };

    if (grains)
    {
        const float grain = th * 0.62f;
        const int count = juce::jlimit (7, 40, (int) ((endAngle - startAngle) * ra / (grain * 3.1f)));
        for (int i = 0; i < count; ++i)
        {
            const float u = (float) i / (float) (count - 1), a = startAngle + u * (endAngle - startAngle);
            const float x = c.x + ra * std::sin (a), y = c.y - ra * std::cos (a);
            const bool lit = pos > 0.002f && u <= pos + 0.5f / (float) count;
            if (lit)
            {
                g.setColour (t.accent.withAlpha ((hot ? 0.34f : 0.24f) * alpha));
                g.fillEllipse (x - grain * 2.1f, y - grain * 2.1f, grain * 4.2f, grain * 4.2f);
                g.setColour ((hot ? t.accent.brighter (0.6f) : t.accent.brighter (0.25f)).withAlpha (alpha));
            }
            else g.setColour (juce::Colours::white.withAlpha (0.16f * alpha));
            g.fillEllipse (x - grain, y - grain, grain * 2.0f, grain * 2.0f);
        }
    }
    else
    {
        juce::Path track;
        track.addCentredArc (c.x, c.y, ra, ra, 0.0f, startAngle, endAngle, true);
        g.setColour (juce::Colours::white.withAlpha (0.11f * alpha));
        g.strokePath (track, stroke (th));
    }
    if (! grains && std::abs (pos - origin) > 0.002f)
    {
        const float from = startAngle + juce::jlimit (0.0f, 1.0f, origin) * (endAngle - startAngle);
        juce::Path lit;
        lit.addCentredArc (c.x, c.y, ra, ra, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle), true);
        g.setColour (t.accent.withAlpha ((hot ? 0.30f : 0.20f) * alpha));
        g.strokePath (lit, stroke (th * 2.5f));
        g.setColour ((hot ? t.accent.brighter (0.45f) : t.accent.brighter (0.12f)).withAlpha (alpha));
        g.strokePath (lit, stroke (th));
    }

    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.60f * alpha), c.x, c.y + rc * 0.30f,
                                             juce::Colours::transparentBlack, c.x, c.y + rc * 1.42f, true));
    g.fillEllipse (c.x - rc * 1.2f, c.y - rc * 0.9f, rc * 2.4f, rc * 2.4f);        // the cap's shadow, falling a little below it
    g.setColour (t.bezel.withMultipliedAlpha (alpha));
    g.fillEllipse (c.x - rc, c.y - rc, rc * 2.0f, rc * 2.0f);
    g.setGradientFill (juce::ColourGradient ((hot ? t.capTop.brighter (0.2f) : t.capTop).withMultipliedAlpha (alpha), c.x, c.y - ri,
                                             t.capBottom.withMultipliedAlpha (alpha), c.x, c.y + ri, false));
    g.fillEllipse (c.x - ri, c.y - ri, ri * 2.0f, ri * 2.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.55f * alpha), c.x, c.y - ri, juce::Colours::transparentWhite, c.x, c.y + ri * 0.2f, false));
    g.drawEllipse (c.x - ri + 0.5f, c.y - ri + 0.5f, ri * 2.0f - 1.0f, ri * 2.0f - 1.0f, 1.0f);

    juce::Path pointer;
    pointer.startNewSubPath (c.x + ri * 0.36f * std::sin (angle), c.y - ri * 0.36f * std::cos (angle));
    pointer.lineTo (c.x + ri * 0.84f * std::sin (angle), c.y - ri * 0.84f * std::cos (angle));
    g.setColour (t.capInk.withMultipliedAlpha (alpha));
    g.strokePath (pointer, stroke (juce::jlimit (1.6f, 3.4f, d * 0.052f)));
}

// ---- a pill: a button or a menu. Unlit it is a cap; lit, it is filled with the light -------------------------------------------------
inline juce::Path pillPath (juce::Rectangle<float> r, float corner, int connectedEdges = 0)
{
    juce::Path p;
    const bool l = (connectedEdges & juce::Button::ConnectedOnLeft) == 0, rt = (connectedEdges & juce::Button::ConnectedOnRight) == 0;
    p.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), corner, corner, l, rt, l, rt);
    return p;
}
inline void pill (juce::Graphics& g, juce::Rectangle<float> bounds, const Tone& t, bool on, bool hot, bool down, float alpha = 1.0f,
                  int connectedEdges = 0, float maxCorner = 13.0f)
{
    const auto r = bounds.reduced (2.0f);
    const float corner = juce::jmin (maxCorner, r.getHeight() * 0.5f);
    const auto p = pillPath (r, corner, connectedEdges);
    if (on)
    {
        g.setColour (t.accent.withAlpha (0.20f * alpha));
        g.fillPath (pillPath (r.expanded (2.0f), corner + 2.0f, connectedEdges));
        g.setGradientFill (juce::ColourGradient (t.accent.brighter (hot ? 0.45f : 0.28f).withMultipliedAlpha (alpha), r.getX(), r.getY(),
                                                 t.accent.darker (0.22f).withMultipliedAlpha (alpha), r.getX(), r.getBottom(), false));
        g.fillPath (p);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.30f * alpha), r.getX(), r.getY(), juce::Colours::transparentWhite, r.getX(), r.getCentreY(), false));
        g.fillPath (p);
        g.setColour (juce::Colours::white.withAlpha (0.45f * alpha));
        g.strokePath (p, juce::PathStrokeType (1.0f));
    }
    else
    {
        g.setColour (juce::Colours::black.withAlpha (0.45f * alpha));
        g.fillPath (pillPath (r.translated (0.0f, 1.5f), corner, connectedEdges));
        g.setGradientFill (juce::ColourGradient ((hot ? t.capTop.brighter (0.25f) : t.capTop).withMultipliedAlpha (alpha), r.getX(), r.getY(),
                                                 t.capBottom.withMultipliedAlpha (alpha), r.getX(), r.getBottom(), false));
        g.fillPath (p);
        g.setColour ((hot ? t.accent : t.bezel).withMultipliedAlpha (alpha));
        g.strokePath (p, juce::PathStrokeType (hot ? 1.4f : 1.1f));
    }
    if (down)
    {
        g.setColour (juce::Colours::black.withAlpha (0.20f));
        g.fillPath (p);
    }
}

// ---- a line slider: a groove, lit as far as the thumb, and a small cap --------------------------------------------------------------
inline void lineSlider (juce::Graphics& g, juce::Rectangle<float> area, float pos, bool vertical, const Tone& t, bool enabled, bool hot)
{
    const float alpha = enabled ? 1.0f : 0.4f;
    const float th = 3.0f, r = juce::jmin (7.5f, 0.5f * (vertical ? area.getWidth() : area.getHeight()) - 1.0f);
    const auto groove = vertical ? juce::Rectangle<float> (area.getCentreX() - th * 0.5f, area.getY(), th, area.getHeight())
                                 : juce::Rectangle<float> (area.getX(), area.getCentreY() - th * 0.5f, area.getWidth(), th);
    g.setColour (juce::Colours::white.withAlpha (0.12f * alpha));
    g.fillRoundedRectangle (groove, th * 0.5f);
    const auto lit = vertical ? groove.withTop (pos) : groove.withRight (pos);
    g.setColour (t.accent.withAlpha (0.22f * alpha));
    g.fillRoundedRectangle (lit.expanded (vertical ? 2.0f : 0.0f, vertical ? 0.0f : 2.0f), th * 0.5f + 2.0f);
    g.setColour ((hot ? t.accent.brighter (0.4f) : t.accent).withAlpha (alpha));
    g.fillRoundedRectangle (lit, th * 0.5f);
    const auto c = vertical ? juce::Point<float> (area.getCentreX(), pos) : juce::Point<float> (pos, area.getCentreY());
    g.setColour (juce::Colours::black.withAlpha (0.5f * alpha));
    g.fillEllipse (c.x - r, c.y - r + 1.5f, r * 2.0f, r * 2.0f);
    g.setColour (t.bezel.withMultipliedAlpha (alpha));
    g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
    g.setGradientFill (juce::ColourGradient (t.capTop.withMultipliedAlpha (alpha), c.x, c.y - r, t.capBottom.withMultipliedAlpha (alpha), c.x, c.y + r, false));
    g.fillEllipse (c.x - r + 1.2f, c.y - r + 1.2f, r * 2.0f - 2.4f, r * 2.0f - 2.4f);
}

// ---- a level meter: a dark slot that fills with light ---------------------------------------------------------------------------------
inline void meter (juce::Graphics& g, juce::Rectangle<float> r, float fraction, juce::Colour colour)
{
    g.setColour (juce::Colour (0xff050407));
    g.fillRoundedRectangle (r, r.getWidth() * 0.5f);
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.drawRoundedRectangle (r.reduced (0.5f), r.getWidth() * 0.5f, 1.0f);
    const auto in = r.reduced (2.0f);
    const auto bar = in.withTrimmedTop (in.getHeight() * (1.0f - juce::jlimit (0.0f, 1.0f, fraction)));
    if (bar.getHeight() > 0.5f)
    {
        g.setGradientFill (juce::ColourGradient (colour.brighter (0.5f), bar.getX(), in.getY(), colour, bar.getX(), in.getBottom(), false));
        g.fillRoundedRectangle (bar, juce::jmin (bar.getWidth(), bar.getHeight()) * 0.5f);
    }
}

// ---- the keyboard: keys of dim pearl that the light falls across, black keys of glass, a played key lit in the accent ------------
class Keyboard final : public juce::MidiKeyboardComponent
{
public:
    Keyboard (juce::MidiKeyboardState& s, Orientation o) : juce::MidiKeyboardComponent (s, o)  {}
    juce::Colour accent { 0xffb026ff };
    bool flat = false;                   // plain keys: white in a black hairline, black keys of one colour

    void drawWhiteNote (int note, juce::Graphics& g, juce::Rectangle<float> area, bool isDown, bool isOver, juce::Colour, juce::Colour text) override
    {
        const auto key = area.reduced (0.6f, 0.0f).withTrimmedBottom (1.0f);
        if (flat)
        {
            g.setColour (isDown ? accent : (isOver ? juce::Colour (0xffe9dcf7) : juce::Colours::white));
            g.fillRect (area);
            g.setColour (juce::Colours::black);
            g.fillRect (area.getX(), area.getY(), 1.0f, area.getHeight());
            const auto name = getWhiteNoteText (note);
            if (name.isNotEmpty())
            {
                g.setColour (isDown ? juce::Colours::white : juce::Colours::black);
                g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), juce::jmin (9.5f, area.getWidth() * 0.5f), juce::Font::plain)));
                g.drawText (name, area.withTrimmedBottom (3.0f).withTrimmedLeft (3.0f), juce::Justification::bottomLeft, false);
            }
            return;
        }
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a4757), area.getX(), area.getY(), juce::Colour (0xffd2cfde), area.getX(), area.getY() + area.getHeight() * 0.85f, false));
        g.fillRoundedRectangle (key, 3.0f);
        g.fillRect (key.withHeight (4.0f));
        if (isDown || isOver)
        {
            g.setGradientFill (juce::ColourGradient (accent.withAlpha (isDown ? 0.55f : 0.16f), area.getX(), area.getY(),
                                                     accent.withAlpha (isDown ? 0.95f : 0.30f), area.getX(), area.getBottom(), false));
            g.fillRoundedRectangle (key, 3.0f);
        }
        const auto label = getWhiteNoteText (note);
        if (label.isNotEmpty())
        {
            g.setColour (isDown ? juce::Colours::white : text);
            g.setFont (juce::Font (juce::FontOptions (juce::jmin (11.0f, area.getWidth() * 0.6f))));
            g.drawText (label, area.withTrimmedBottom (3.0f).withTrimmedLeft (2.0f), juce::Justification::bottomLeft, false);
        }
    }
    void drawBlackNote (int, juce::Graphics& g, juce::Rectangle<float> area, bool isDown, bool isOver, juce::Colour) override
    {
        const auto key = area.reduced (0.5f, 0.0f);
        if (flat)
        {
            g.setColour (juce::Colours::black);
            g.fillRect (key);
            g.setColour (isDown ? accent : (isOver ? accent.withAlpha (0.5f) : juce::Colour (0xff1c1524)));
            g.fillRect (key.reduced (1.5f, 0.0f).withTrimmedBottom (1.5f));
            return;
        }
        g.setColour (juce::Colour (0xff030304));
        g.fillRoundedRectangle (key, 2.5f);
        g.fillRect (key.withHeight (3.0f));
        const auto face = key.reduced (1.6f, 0.0f).withTrimmedBottom (isDown ? 2.0f : 5.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff17161d), face.getX(), face.getY(), juce::Colour (0xff3b3946), face.getX(), face.getBottom(), false));
        g.fillRoundedRectangle (face, 2.0f);
        if (isDown || isOver)
        {
            g.setColour (accent.withAlpha (isDown ? 0.9f : 0.3f));
            g.fillRoundedRectangle (face, 2.0f);
        }
    }
};

} // namespace skweepy::sleek
