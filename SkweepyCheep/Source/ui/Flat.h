// A second look for a plug-in that wants it: flat and technical. A matte ground, hairlines, plain discs for dials with a tick,
// small squared buttons, thin slider lines with a small upright handle, and small spaced capitals in a typewriter face.
// Only drawing, as in Sleek.h, and with the same colours (a sleek::Tone).
#pragma once

#include "Sleek.h"

namespace skweepy::flat
{
using sleek::Tone;

inline juce::Font mono (float h, bool bold = false)
{
    return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), h, bold ? juce::Font::bold : juce::Font::plain));
}
inline juce::Font caps (float h, float kerning = 0.08f)     { return mono (h).withExtraKerningFactor (kerning); }

// ---- the window: one matte colour, a hairline round it ---------------------------------------------------------------------------------
inline void window (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour ground, juce::Colour accent)
{
    g.setColour (ground);
    g.fillRect (r);
    g.setColour (accent.withAlpha (0.55f));
    g.drawRect (r, 1.0f);
}

// ---- a rule: a hairline across the window ------------------------------------------------------------------------------------------------
inline void rule (juce::Graphics& g, float x, float y, float w, juce::Colour c)
{
    g.setColour (c);
    g.fillRect (x, y, w, 1.0f);
}

// ---- a card: a panel marked only by a hairline ------------------------------------------------------------------------------------------
inline void card (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour accent, float corner = 6.0f)
{
    g.setColour (juce::Colour (0x0affffff));
    g.fillRoundedRectangle (r, corner);
    g.setColour (accent.withAlpha (0.38f));
    g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.0f);
}

// ---- a screen: a flat dark panel; its edge is one crisp line ---------------------------------------------------------------------------
inline void screen (juce::Graphics& g, juce::Rectangle<float> r, float corner, juce::Colour fill)
{
    g.setColour (fill);
    g.fillRoundedRectangle (r, juce::jmin (corner, 6.0f));
}
inline void screenEdge (juce::Graphics& g, juce::Rectangle<float> r, float corner, juce::Colour accent)
{
    g.setColour (accent.withAlpha (0.85f));
    g.drawRoundedRectangle (r.reduced (0.5f), juce::jmin (corner, 6.0f), 1.0f);
}

// ---- a drawn line: crisp, no glow --------------------------------------------------------------------------------------------------------
inline void stroke (juce::Graphics& g, const juce::Path& p, juce::Colour c, float thickness, float alpha = 1.0f)
{
    g.setColour (c.withMultipliedAlpha (alpha));
    g.strokePath (p, juce::PathStrokeType (juce::jmax (1.2f, thickness * 0.8f), juce::PathStrokeType::mitered, juce::PathStrokeType::butt));
}

// ---- a dial: a plain disc in a thin trim, a tick for where it points; round it a hairline that is lit as far as the value -------------
inline void dial (juce::Graphics& g, juce::Rectangle<float> area, float pos, float startAngle, float endAngle, const Tone& t, bool enabled, bool hot,
                  float origin = 0.0f)
{
    const float d = juce::jmin (area.getWidth(), area.getHeight());
    const auto c = area.getCentre();
    const float alpha = enabled ? 1.0f : 0.4f;
    const float ra = d * 0.5f - 1.5f;                                           // the hairline round the disc
    const float rc = ra - juce::jmax (3.0f, d * 0.09f);                         // the disc
    const float angle = startAngle + juce::jlimit (0.0f, 1.0f, pos) * (endAngle - startAngle);
    const auto type = [] (float w) { return juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::butt); };

    juce::Path track;
    track.addCentredArc (c.x, c.y, ra, ra, 0.0f, startAngle, endAngle, true);
    g.setColour (juce::Colours::white.withAlpha (0.20f * alpha));
    g.strokePath (track, type (1.0f));
    if (std::abs (pos - origin) > 0.002f)
    {
        const float from = startAngle + juce::jlimit (0.0f, 1.0f, origin) * (endAngle - startAngle);
        juce::Path lit;
        lit.addCentredArc (c.x, c.y, ra, ra, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle), true);
        g.setColour ((hot ? t.accent.brighter (0.4f) : t.accent).withAlpha (alpha));
        g.strokePath (lit, type (juce::jlimit (1.6f, 2.6f, d * 0.045f)));
    }
    g.setColour ((hot ? t.capTop : t.capTop.interpolatedWith (t.capBottom, 0.35f)).withMultipliedAlpha (alpha));
    g.fillEllipse (c.x - rc, c.y - rc, rc * 2.0f, rc * 2.0f);
    g.setColour (t.bezel.withMultipliedAlpha (alpha));
    g.drawEllipse (c.x - rc + 0.6f, c.y - rc + 0.6f, rc * 2.0f - 1.2f, rc * 2.0f - 1.2f, juce::jlimit (1.2f, 2.0f, d * 0.035f));

    juce::Path tick;
    tick.startNewSubPath (c.x + rc * 0.46f * std::sin (angle), c.y - rc * 0.46f * std::cos (angle));
    tick.lineTo (c.x + rc * 0.86f * std::sin (angle), c.y - rc * 0.86f * std::cos (angle));
    g.setColour (t.capInk.withMultipliedAlpha (alpha));
    g.strokePath (tick, type (juce::jlimit (1.4f, 2.4f, d * 0.04f)));
}

// ---- a button or a menu: a small squared plate. Off it is the cap's colour in a trim; on, it is filled with the accent -----------------
inline juce::Path platePath (juce::Rectangle<float> r, float corner, int connectedEdges = 0)
{
    juce::Path p;
    const bool l = (connectedEdges & juce::Button::ConnectedOnLeft) == 0, rt = (connectedEdges & juce::Button::ConnectedOnRight) == 0;
    p.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), corner, corner, l, rt, l, rt);
    return p;
}
inline void plate (juce::Graphics& g, juce::Rectangle<float> bounds, const Tone& t, bool on, bool hot, bool down, float alpha = 1.0f, int connectedEdges = 0)
{
    const auto r = bounds.reduced (2.0f);
    const auto p = platePath (r, juce::jmin (4.0f, r.getHeight() * 0.5f), connectedEdges);
    g.setColour ((on ? (hot ? t.accent.brighter (0.25f) : t.accent) : (hot ? t.capTop : t.capTop.interpolatedWith (t.capBottom, 0.3f))).withMultipliedAlpha (alpha));
    g.fillPath (p);
    g.setColour ((on ? juce::Colours::white : (hot ? t.accent : t.bezel)).withMultipliedAlpha (alpha));
    g.strokePath (p, juce::PathStrokeType (on ? 1.0f : 1.3f));
    if (down)
    {
        g.setColour (juce::Colours::black.withAlpha (0.22f));
        g.fillPath (p);
    }
}

// ---- a line slider: a hairline, lit as far as a small upright handle --------------------------------------------------------------------
inline void lineSlider (juce::Graphics& g, juce::Rectangle<float> area, float pos, bool vertical, const Tone& t, bool enabled, bool hot)
{
    const float alpha = enabled ? 1.0f : 0.4f;
    const auto groove = vertical ? juce::Rectangle<float> (area.getCentreX() - 0.5f, area.getY(), 1.0f, area.getHeight())
                                 : juce::Rectangle<float> (area.getX(), area.getCentreY() - 0.5f, area.getWidth(), 1.0f);
    g.setColour (juce::Colours::white.withAlpha (0.30f * alpha));
    g.fillRect (groove);
    const auto lit = vertical ? groove.withTop (pos).expanded (0.5f, 0.0f) : groove.withRight (pos).expanded (0.0f, 0.5f);
    g.setColour ((hot ? t.accent.brighter (0.4f) : t.accent).withAlpha (alpha));
    g.fillRect (lit);
    const float lw = 7.0f, lh = juce::jmin (16.0f, (vertical ? area.getWidth() : area.getHeight()) - 2.0f);
    const auto handle = vertical ? juce::Rectangle<float> (lh, lw).withCentre ({ area.getCentreX(), pos })
                                 : juce::Rectangle<float> (lw, lh).withCentre ({ pos, area.getCentreY() });
    g.setColour (t.capTop.withMultipliedAlpha (alpha));
    g.fillRoundedRectangle (handle, 3.0f);
    g.setColour ((hot ? t.accent : t.bezel).withMultipliedAlpha (alpha));
    g.drawRoundedRectangle (handle, 3.0f, 1.3f);
}

// ---- a level meter: a slot marked by a hairline that fills with flat colour ------------------------------------------------------------
inline void meter (juce::Graphics& g, juce::Rectangle<float> r, float fraction, juce::Colour colour)
{
    g.setColour (juce::Colour (0xff050407));
    g.fillRoundedRectangle (r, 2.0f);
    g.setColour (juce::Colours::white.withAlpha (0.28f));
    g.drawRoundedRectangle (r.reduced (0.5f), 2.0f, 1.0f);
    const auto in = r.reduced (2.0f);
    const auto bar = in.withTrimmedTop (in.getHeight() * (1.0f - juce::jlimit (0.0f, 1.0f, fraction)));
    if (bar.getHeight() > 0.5f)
    {
        g.setColour (colour);
        g.fillRect (bar);
    }
}

// ---- a small box with a value written in it (under a dial) ------------------------------------------------------------------------------
inline void valueBox (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, juce::Colour ink, juce::Colour edge)
{
    g.setColour (edge);
    g.drawRoundedRectangle (r.reduced (0.5f), 3.5f, 1.0f);
    g.setColour (ink);
    g.setFont (caps (juce::jmin (10.0f, r.getHeight() - 2.5f), 0.02f));
    g.drawFittedText (text, r.toNearestInt().reduced (3, 0), juce::Justification::centred, 1, 0.7f);
}

} // namespace skweepy::flat
