// Magpipes: the play view. PLAY on the header puts it where the top row, the strip and the lower editor are (the macros, the
// pattern keys and the keyboard stay below it). It is made for playing, not for building a sound:
//   PRESETS      at the left, the list of presets (the browse view's list, narrow, with its search and filters)
//   THE PAD      in the middle. Drag the point. The pad has four corners; each corner holds a value for every macro. A macro that
//                is linked to the pad (the dot over its knob is lit) is heard at the blend of its four corner values for where the
//                point is. The frame at a corner stores the macro knobs as they stand into that corner; the die gives the linked
//                macros random values in that corner. The point leaves a trail where it went. X and Y also have a fader each,
//                at the pad's foot and at its left, which a modulator can be dragged onto.
//   ANIMATOR     at the right: moves the point round one of twelve shapes, at a speed or in bars, forward, backward or back and
//                forth; Follow runs on, Retrigger starts again at each note, Freeze stands still. The lock keeps the animator as
//                it is when a preset loads.
//   CORNERS      under the animator: what each corner holds, and how much of each corner is heard now.
//   MACROS       under the pad: eight macros at a time, big, with their names, and the link dot over each one. The switch at
//                their left shows Macro 1 to 8 or Macro 9 to 16; a small light on it says a macro on that page is linked.
// The pad and the animator are worked out in the processor (StarAnimator.h): the macro parameters themselves are never written.
// Corner 1 is the pad's bottom left (x 0, y 0), corner 2 the bottom right, corner 3 the top left and corner 4 the top right.
#pragma once

#include "StarUiBase.h"
#include "StarKnob.h"
#include "StarMacroStrip.h"
#include "StarBrowser.h"

namespace skweepy::star::gui
{

// ---- a choice parameter drawn as cells side by side (or in a grid): a click on a cell chooses it ---------------------------------------
// It is a slider underneath (as ModeStepper is), so the MAP finds its parameter by moving it a step and back. It is never dragged.
class PickSlider : public Slider
{
public:
    PickSlider (APVTS& s, const String& paramId, int columnsAcross, int rowsDown)
        : columns (jmax (1, columnsAcross)), rows (jmax (1, rowsDown)), prm (dynamic_cast<RangedAudioParameter*> (s.getParameter (paramId)))
    {
        setSliderStyle (Slider::LinearHorizontal);
        setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
        if (prm != nullptr)
        {
            const auto& r = prm->getNormalisableRange();
            setRange (r.start, r.end, 1.0);
            attachment = std::make_unique<ParameterAttachment> (*prm, [this] (float v) { setValue (v, dontSendNotification);  repaint(); });
            attachment->sendInitialUpdate();
        }
        else setEnabled (false);
        setMouseCursor (MouseCursor::PointingHandCursor);
    }
    int count() const                                      { return columns * rows; }
    int index() const                                      { return roundToInt (getValue()); }
    // as a click on cell i does
    void choose (int i)                                    { if (attachment != nullptr) attachment->setValueAsCompleteGesture ((float) jlimit (0, count() - 1, i)); }
    Rectangle<float> cellArea (int i) const
    {
        const auto r = getLocalBounds().toFloat();
        const float w = r.getWidth() / (float) columns, h = r.getHeight() / (float) rows;
        return { (float) (i % columns) * w, (float) (i / columns) * h, w, h };
    }
    int cellAt (Point<float> at) const
    {
        for (int i = 0; i < count(); ++i) if (cellArea (i).contains (at)) return i;
        return -1;
    }
    // the value set from outside (the MAP finding its parameter): it goes to the parameter
    void valueChanged() override                           { if (attachment != nullptr) attachment->setValueAsCompleteGesture ((float) getValue()); }
    void paint (Graphics& g) override
    {
        for (int i = 0; i < count(); ++i) paintCell (g, cellArea (i), i, i == index(), i == hover && isEnabled());
    }
    void mouseMove (const MouseEvent& e) override          { const int h = cellAt (e.position);  if (h != hover) { hover = h;  repaint(); } }
    void mouseExit (const MouseEvent&) override            { if (hover >= 0) { hover = -1;  repaint(); } }
    void mouseDown (const MouseEvent&) override            {}
    void mouseDrag (const MouseEvent&) override            {}
    void mouseDoubleClick (const MouseEvent&) override     {}
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails&) override {}
    void mouseUp (const MouseEvent& e) override
    {
        if (! e.mouseWasClicked() || e.mods.isPopupMenu() || ! isEnabled()) return;
        const int i = cellAt (e.position);
        if (i >= 0) choose (i);
    }
protected:
    virtual void paintCell (Graphics&, Rectangle<float> cell, int i, bool on, bool hot) = 0;
    // the usual cell: a dark key, lit in the accent when it is the one chosen
    void paintKey (Graphics& g, Rectangle<float> r, bool on, bool hot, float corner = 5.0f)
    {
        const auto& pal = palOf (*this);
        g.setColour (on ? pal.accent.withAlpha (0.20f) : Colour (0xff050709).withAlpha (hot ? 0.95f : 0.8f));
        g.fillRoundedRectangle (r, corner);
        g.setColour (on ? pal.accent : Colours::white.withAlpha (hot ? 0.30f : 0.12f));
        g.drawRoundedRectangle (r.reduced (0.5f), corner, on ? 1.3f : 1.0f);
    }
    const int columns, rows;
private:
    RangedAudioParameter* prm = nullptr;
    std::unique_ptr<ParameterAttachment> attachment;
    int hover = -1;
};

// the path of one of the animator's twelve shapes, drawn in r (y up, as on the pad)
inline Path animShapePath (int shape, Rectangle<float> r, int points = 240)
{
    Path p;
    for (int i = 0; i <= points; ++i)
    {
        const auto at = anim::curvePoint (shape, (double) i / (double) points);
        const Point<float> q (r.getX() + at.x * r.getWidth(), r.getBottom() - at.y * r.getHeight());
        if (i == 0) p.startNewSubPath (q); else p.lineTo (q);
    }
    p.closeSubPath();
    return p;
}

// ---- the twelve shapes, four across and three down (anim_shape) ----------------------------------------------------------------------------
class ShapeGrid final : public PickSlider
{
public:
    explicit ShapeGrid (APVTS& s) : PickSlider (s, "anim_shape", 4, 3)    {}
    String getTooltip() override
    {
        const auto at = getMouseXYRelative().toFloat();
        const int i = cellAt (at);
        return "The shape the animator moves the point along" + (i >= 0 ? ": " + String (anim::shapeNames()[(size_t) i]) : String());
    }
protected:
    void paintCell (Graphics& g, Rectangle<float> cell, int i, bool on, bool hot) override
    {
        const auto& pal = palOf (*this);
        const auto r = cell.reduced (3.0f);
        paintKey (g, r, on, hot, 6.0f);
        const auto path = animShapePath (i, r.reduced (r.getWidth() * 0.2f));
        g.setColour ((on ? pal.accent : pal.line).withAlpha (on ? 1.0f : hot ? 0.85f : 0.55f));
        g.strokePath (path, PathStrokeType (on ? 1.6f : 1.2f, PathStrokeType::curved, PathStrokeType::rounded));
    }
};

// ---- Follow / Retrigger / Freeze (anim_mode) -------------------------------------------------------------------------------------------------
class ModeSwitch final : public PickSlider
{
public:
    explicit ModeSwitch (APVTS& s) : PickSlider (s, "anim_mode", anim::numModes, 1)
    {
        setTooltip ("Follow: runs on (and keeps to the song's bars when synced). Retrigger: starts again at each note. Freeze: stands still");
    }
protected:
    void paintCell (Graphics& g, Rectangle<float> cell, int i, bool on, bool hot) override
    {
        const auto& pal = palOf (*this);
        const auto r = cell.reduced (1.5f, 0.0f);
        paintKey (g, r, on, hot, 4.0f);
        g.setColour (on ? pal.accent : pal.label.withMultipliedAlpha (hot ? 0.95f : 0.7f));
        g.setFont (spaced (9.5f, 0.12f));
        g.drawFittedText (String (anim::modeNames()[(size_t) i]).toUpperCase(), r.toNearestInt(), Justification::centred, 1, 0.7f);
    }
};

// ---- Forward / Backward / Back and Forth (anim_dir), drawn as arrows ---------------------------------------------------------------------------
class DirectionSwitch final : public PickSlider
{
public:
    explicit DirectionSwitch (APVTS& s) : PickSlider (s, "anim_dir", anim::numDirections, 1)
    {
        setTooltip ("Which way the point goes round the shape: forward, backward, or forward one lap and back the next");
    }
protected:
    void paintCell (Graphics& g, Rectangle<float> cell, int i, bool on, bool hot) override
    {
        const auto& pal = palOf (*this);
        const auto r = cell.reduced (1.5f, 0.0f);
        paintKey (g, r, on, hot, 4.0f);
        g.setColour (on ? pal.accent : pal.label.withMultipliedAlpha (hot ? 0.95f : 0.65f));
        const auto c = r.getCentre();
        const float w = jmin (r.getWidth() * 0.32f, 12.0f), h = 3.2f;
        const auto arrow = [&g] (float x0, float x1, float y, float head)
        {
            Path p;
            p.startNewSubPath (x0, y);  p.lineTo (x1, y);
            const float d = x1 > x0 ? 1.0f : -1.0f;
            p.startNewSubPath (x1 - d * head, y - head);  p.lineTo (x1, y);  p.lineTo (x1 - d * head, y + head);
            g.strokePath (p, PathStrokeType (1.4f, PathStrokeType::curved, PathStrokeType::rounded));
        };
        if (i == anim::dirForward)       arrow (c.x - w, c.x + w, c.y, h);
        else if (i == anim::dirBackward) arrow (c.x + w, c.x - w, c.y, h);
        else                             { arrow (c.x - w, c.x + w, c.y - 3.0f, 2.6f);  arrow (c.x + w, c.x - w, c.y + 3.0f, 2.6f); }
    }
};

// ---- a small round button with a drawn sign: store into a corner, or roll the die for it. Not a switch: the MAP leaves it alone -------------
class CornerButton final : public Button
{
public:
    enum Sign { store, dice };
    CornerButton (Sign s, int cornerIndex) : Button (s == store ? "store" : "dice"), sign (s), corner (cornerIndex)
    {
        setTooltip (s == store ? "Store: the macro knobs as they stand now go into corner " + String (corner + 1)
                               : "Die: random values for the linked macros in corner " + String (corner + 1));
    }
    const Sign sign;
    const int corner;
    void paintButton (Graphics& g, bool over, bool down) override
    {
        const auto& pal = palOf (*this);
        const auto r = getLocalBounds().toFloat().reduced (1.0f);
        const auto ink = (sign == store ? runningLight() : pal.accent).withAlpha (over ? 1.0f : 0.7f);
        g.setColour (Colours::black.withAlpha (down ? 0.8f : 0.55f));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (over ? ink.withAlpha (0.25f) : Colours::white.withAlpha (0.06f));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (ink);
        const auto in = r.reduced (r.getWidth() * 0.24f);
        if (sign == store)                                 // four corner marks round a dot: "take it here"
        {
            const float l = in.getWidth() * 0.34f;
            Path p;
            for (auto [x, y, dx, dy] : { std::tuple<float, float, float, float> { in.getX(), in.getY(), 1.0f, 1.0f }, { in.getRight(), in.getY(), -1.0f, 1.0f },
                                         { in.getX(), in.getBottom(), 1.0f, -1.0f }, { in.getRight(), in.getBottom(), -1.0f, -1.0f } })
            {
                p.startNewSubPath (x, y + dy * l);  p.lineTo (x, y);  p.lineTo (x + dx * l, y);
            }
            g.strokePath (p, PathStrokeType (1.3f, PathStrokeType::curved, PathStrokeType::rounded));
            g.fillEllipse (Rectangle<float> (3.0f, 3.0f).withCentre (in.getCentre()));
        }
        else                                               // a die showing five
        {
            g.drawRoundedRectangle (in, 2.0f, 1.2f);
            const float u = in.getWidth() * 0.27f;
            for (auto d : { Point<float> (-1.0f, -1.0f), Point<float> (1.0f, 1.0f), Point<float> (0.0f, 0.0f), Point<float> (-1.0f, 1.0f), Point<float> (1.0f, -1.0f) })
                g.fillEllipse (Rectangle<float> (2.2f, 2.2f).withCentre (in.getCentre() + d * u));
        }
    }
};

// ---- the dot over a big macro: lit when that macro is linked to the pad. A click links or unlinks it. Not a switch for the MAP --------------
class LinkDot final : public Button
{
public:
    explicit LinkDot (int macroIndex) : Button ("link"), macro (macroIndex)
    {
        setTooltip ("Link Macro " + String (macro + 1) + " to the pad: it is then heard at the blend of the four corners for where the point is");
    }
    const int macro;
    void paintButton (Graphics& g, bool over, bool down) override
    {
        const bool on = getToggleState();
        const auto c = hue::macro();
        const float d = jmin ((float) getWidth(), (float) getHeight()) - 2.0f;
        const auto r = Rectangle<float> (d, d).withCentre (getLocalBounds().toFloat().getCentre());
        if (on)
        {
            g.setColour (c.withAlpha (0.28f));
            g.fillEllipse (r.expanded (2.0f));
        }
        g.setColour (Colours::black.withAlpha (0.6f));
        g.fillEllipse (r);
        g.setColour (on ? c : Colours::white.withAlpha (over ? 0.5f : 0.25f));
        g.drawEllipse (r.reduced (0.7f), 1.3f);
        if (on || over) g.setColour (on ? c : c.withAlpha (0.35f));
        if (on || over) g.fillEllipse (r.reduced (d * (down ? 0.36f : 0.3f)));
    }
};

// ---- the switch beside the big macros: "1-8" or "9-16". Lit when its page shows; a small light when a macro on it is linked.
// It only chooses what the screen shows, so it does not toggle by itself (the MAP leaves it alone) ---------------------------------------------
class MacroPageButton final : public Button
{
public:
    explicit MacroPageButton (int pageIndex, int perPage) : Button ("page"), page (pageIndex), first (pageIndex * perPage), count (perPage)
    {
        setTooltip ("Show Macro " + String (first + 1) + " to " + String (first + count) + " here, with their link dots");
    }
    const int page, first, count;
    bool anyLinked = false;
    void paintButton (Graphics& g, bool over, bool down) override
    {
        const auto& pal = palOf (*this);
        const bool on = getToggleState();
        const auto r = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (on ? pal.accent.withAlpha (0.20f) : Colour (0xff050709).withAlpha (over ? 0.95f : 0.8f));
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (on ? pal.accent : Colours::white.withAlpha (over || down ? 0.30f : 0.12f));
        g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, on ? 1.3f : 1.0f);
        g.setColour (on ? pal.accent : pal.label.withMultipliedAlpha (over ? 0.95f : 0.7f));
        g.setFont (spaced (9.5f, 0.08f));
        g.drawFittedText (String (first + 1) + "-" + String (first + count), r.toNearestInt().withTrimmedBottom (6), Justification::centred, 1, 0.7f);
        if (anyLinked)
        {
            g.setColour (hue::macro());
            g.fillEllipse (Rectangle<float> (5.0f, 5.0f).withCentre ({ r.getCentreX(), r.getBottom() - 6.0f }));
        }
    }
};

// ---- the pad ----------------------------------------------------------------------------------------------------------------------------------
// The square in the middle is where the point is dragged (xy_x across, xy_y up). Round it a margin holds each corner's number, its
// store frame and its die, and the X and Y faders. The bright point is where the pad is heard (the animator's point while it runs);
// a ring marks where xy_x and xy_y stand when the two are apart. The trail is where the heard point has been over the last second.
class XYPad final : public Component, public SettableTooltipClient
{
public:
    static constexpr int margin = 40, trailLength = 30;

    explicit XYPad (StarProcessor& p) : proc (p)
    {
        for (auto [att, id, v] : { std::tuple<std::unique_ptr<ParameterAttachment>*, const char*, float*> { &xAtt, "xy_x", &knobX }, { &yAtt, "xy_y", &knobY } })
            if (auto* prm = p.apvts.getParameter (id))
            {
                auto* value = v;
                *att = std::make_unique<ParameterAttachment> (*prm, [this, value] (float x) { *value = x;  repaint(); });
                (*att)->sendInitialUpdate();
            }
        for (int c = 0; c < anim::numCorners; ++c)
        {
            stores[(size_t) c] = std::make_unique<CornerButton> (CornerButton::store, c);
            dice[(size_t) c] = std::make_unique<CornerButton> (CornerButton::dice, c);
            stores[(size_t) c]->onClick = [this, c] { proc.storePadCorner (c);  repaint(); };
            dice[(size_t) c]->onClick = [this, c] { proc.randomPadCorner (c, random);  repaint(); };
            addAndMakeVisible (*stores[(size_t) c]);
            addAndMakeVisible (*dice[(size_t) c]);
        }
        setTooltip ("The pad: drag the point. The macros linked to the pad (lit dot over the knob) move with it, between what the four corners hold");
        setMouseCursor (MouseCursor::CrosshairCursor);
        const auto st = p.getStatus();
        heard = { st.padX, st.padY };
        trail.assign ((size_t) trailLength, heard);
    }
    ~XYPad() override                                      { if (held) letGo(); }

    // the square the point lives in
    Rectangle<float> plane() const                         { return getLocalBounds().toFloat().reduced ((float) margin); }
    // where a corner lies on the screen (0: bottom left, 1: bottom right, 2: top left, 3: top right)
    Point<float> cornerPoint (int c) const
    {
        const auto r = plane();
        return { (c % 2) == 0 ? r.getX() : r.getRight(), c < 2 ? r.getBottom() : r.getY() };
    }
    Point<float> toScreen (Point<float> v) const           { const auto r = plane();  return { r.getX() + v.x * r.getWidth(), r.getBottom() - v.y * r.getHeight() }; }
    Point<float> fromScreen (Point<float> s) const
    {
        const auto r = plane();
        return { jlimit (0.0f, 1.0f, (s.x - r.getX()) / r.getWidth()), jlimit (0.0f, 1.0f, (r.getBottom() - s.y) / r.getHeight()) };
    }

    // as if the point were dragged there and let go: one gesture for each of xy_x and xy_y
    void moveTo (float x, float y)
    {
        grab();
        drag ({ x, y });
        letGo();
    }
    // what the pad shows: where it is heard, the trail (oldest first), where xy_x and xy_y stand
    Point<float> heardPoint() const                        { return heard; }
    std::vector<Point<float>> trailPoints() const
    {
        std::vector<Point<float>> out;
        for (int i = 0; i < trailLength; ++i) out.push_back (trail[(size_t) ((head + i) % trailLength)]);
        return out;
    }
    Point<float> knobPoint() const                         { return { knobX, knobY }; }
    CornerButton* storeButton (int c) const                { return isPositiveAndBelow (c, anim::numCorners) ? stores[(size_t) c].get() : nullptr; }
    CornerButton* diceButton (int c) const                 { return isPositiveAndBelow (c, anim::numCorners) ? dice[(size_t) c].get() : nullptr; }

    // once a frame: where the pad was heard in the last block goes on the trail
    void tick()
    {
        const auto st = proc.getStatus();
        const Point<float> now (st.padX, st.padY);
        const bool still = trailIsStill() && now == heard;
        heard = now;
        trail[(size_t) head] = now;
        head = (head + 1) % trailLength;
        const int shape = whole (proc.apvts, "anim_shape");
        if (! still || st.animating != animating || shape != shownShape || proc.getPadLinks() != shownLinks)
        {
            animating = st.animating;  shownShape = shape;  shownLinks = proc.getPadLinks();
            repaint();
        }
    }

    void resized() override
    {
        const int b = 18;
        for (int c = 0; c < anim::numCorners; ++c)                         // the store frame along the corner's edge, the die beside the number
        {
            const auto k = cornerPoint (c).toInt();
            const bool right = (c % 2) == 1, top = c >= 2;
            const int sx = right ? k.x - b - 4 : k.x + 4;
            const int sy = top ? k.y - margin + 2 : k.y + margin - b - 2;
            stores[(size_t) c]->setBounds (sx, sy, b, b);
            const int dx = right ? k.x + margin - b - 2 : k.x - margin + 2;
            const int dy = top ? k.y + 4 : k.y - b - 4;
            dice[(size_t) c]->setBounds (dx, dy, b, b);
        }
    }

    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        const auto r = plane();
        drawScreen (g, pal, r, 8.0f);
        const auto hp = toScreen (heard);
        // the grid of dots, brighter near the point
        const int n = 17;
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j)
            {
                const Point<float> d (r.getX() + r.getWidth() * ((float) i + 0.5f) / (float) n, r.getY() + r.getHeight() * ((float) j + 0.5f) / (float) n);
                const float near = jmax (0.0f, 1.0f - d.getDistanceFrom (hp) / (r.getWidth() * 0.16f));
                g.setColour ((near > 0.0f ? pal.accent : Colours::white).withAlpha (0.17f + 0.55f * near));
                const float s = 1.6f + 1.2f * near;
                g.fillEllipse (Rectangle<float> (s, s).withCentre (d));
            }
        // the cross through the middle
        g.setColour (Colours::white.withAlpha (0.05f));
        g.fillRect (r.getCentreX() - 0.5f, r.getY() + 6.0f, 1.0f, r.getHeight() - 12.0f);
        g.fillRect (r.getX() + 6.0f, r.getCentreY() - 0.5f, r.getWidth() - 12.0f, 1.0f);
        // the animator's shape, faint while it is off
        const auto shapeArea = r.reduced (2.0f);
        g.setColour (pal.line.withAlpha (animating ? 0.42f : 0.13f));
        g.strokePath (animShapePath (shownShape, shapeArea), PathStrokeType (animating ? 1.3f : 1.0f));
        // the corners: their numbers, and a glow for how much of each is heard now
        for (int c = 0; c < anim::numCorners; ++c)
        {
            const auto k = cornerPoint (c);
            const float w = cornerWeight (c, heard);
            if (shownLinks != 0 && w > 0.01f)
            {
                ColourGradient glow (runningLight().withAlpha (0.22f * w), k, runningLight().withAlpha (0.0f), k.translated (r.getWidth() * 0.4f, 0.0f), true);
                g.setGradientFill (glow);
                g.fillEllipse (Rectangle<float> (r.getWidth() * 0.8f, r.getWidth() * 0.8f).withCentre (k));
            }
            const bool right = (c % 2) == 1, top = c >= 2;
            const auto num = Rectangle<float> (right ? k.x + 2.0f : k.x - (float) margin + 2.0f, top ? k.y - (float) margin + 2.0f : k.y + 2.0f, (float) margin - 4.0f, (float) margin - 4.0f);
            g.setColour (runningLight().withAlpha (0.35f + 0.65f * (shownLinks != 0 ? w : 0.0f)));
            g.setFont (strong (15.0f));
            g.drawText (String (c + 1), num, Justification::centred);
        }
        g.setColour (Colours::white.withAlpha (0.10f));
        g.drawRoundedRectangle (r.expanded (0.5f), 8.0f, 1.0f);
        // where xy_x and xy_y stand, when that is not where the pad is heard
        const auto kp = toScreen ({ knobX, knobY });
        if (kp.getDistanceFrom (hp) > 3.0f)
        {
            g.setColour (pal.label.withMultipliedAlpha (0.55f));
            g.drawEllipse (Rectangle<float> (12.0f, 12.0f).withCentre (kp), 1.2f);
        }
        // the trail, fading toward its oldest end
        for (int i = 1; i < trailLength; ++i)
        {
            const auto a = toScreen (trail[(size_t) ((head + i - 1) % trailLength)]), b = toScreen (trail[(size_t) ((head + i) % trailLength)]);
            if (a == b) continue;
            const float age = (float) i / (float) trailLength;
            g.setColour (pal.accent.withAlpha (0.08f + 0.6f * age * age));
            g.drawLine ({ a, b }, 1.0f + 3.5f * age);
        }
        // the point
        g.setColour (pal.accent.withAlpha (0.16f));
        g.fillEllipse (Rectangle<float> (30.0f, 30.0f).withCentre (hp));
        g.setColour (pal.accent.withAlpha (0.45f));
        g.drawEllipse (Rectangle<float> (18.0f, 18.0f).withCentre (hp), 1.4f);
        g.setColour (Colours::white);
        g.fillEllipse (Rectangle<float> (8.0f, 8.0f).withCentre (hp));
        if (shownLinks == 0)                                                   // a word on what the pad needs
        {
            g.setColour (pal.label.withMultipliedAlpha (0.45f));
            g.setFont (thin (12.5f));
            g.drawFittedText ("Link a macro (the dot over its knob) and the pad moves it", r.withTrimmedTop (r.getHeight() - 30.0f).toNearestInt(), Justification::centred, 1, 0.8f);
        }
    }

    void mouseDown (const MouseEvent& e) override
    {
        if (! plane().expanded (8.0f).contains (e.position) || e.mods.isPopupMenu()) return;
        grab();
        drag (fromScreen (e.position));
    }
    void mouseDrag (const MouseEvent& e) override          { if (held) drag (fromScreen (e.position)); }
    void mouseUp (const MouseEvent&) override              { if (held) letGo(); }

    static float cornerWeight (int c, Point<float> at)
    {
        const float x = at.x, y = at.y;
        switch (c)
        {
            case 0:  return (1.0f - x) * (1.0f - y);
            case 1:  return x * (1.0f - y);
            case 2:  return (1.0f - x) * y;
            default: return x * y;
        }
    }

private:
    bool trailIsStill() const
    {
        for (const auto& q : trail) if (q != trail[0]) return false;
        return true;
    }
    void grab()
    {
        if (held) return;
        held = true;
        if (xAtt != nullptr) xAtt->beginGesture();
        if (yAtt != nullptr) yAtt->beginGesture();
    }
    void drag (Point<float> v)
    {
        if (xAtt != nullptr) xAtt->setValueAsPartOfGesture (jlimit (0.0f, 1.0f, v.x));
        if (yAtt != nullptr) yAtt->setValueAsPartOfGesture (jlimit (0.0f, 1.0f, v.y));
    }
    void letGo()
    {
        if (! held) return;
        held = false;
        if (xAtt != nullptr) xAtt->endGesture();
        if (yAtt != nullptr) yAtt->endGesture();
    }

    StarProcessor& proc;
    std::unique_ptr<ParameterAttachment> xAtt, yAtt;
    std::array<std::unique_ptr<CornerButton>, anim::numCorners> stores, dice;
    Random random;
    float knobX = 0.0f, knobY = 0.0f;
    Point<float> heard;
    std::vector<Point<float>> trail;
    int head = 0, shownShape = 0;
    uint32 shownLinks = 0;
    bool animating = false, held = false;
};

// ---- what each corner holds: a row of sixteen bars per corner (the linked macros bright), and how much of the corner is heard now ------------
class CornerChart final : public Component
{
public:
    explicit CornerChart (StarProcessor& p) : proc (p)    { setInterceptsMouseClicks (false, false); }
    void tick()
    {
        const auto at = proc.getPadPosition();
        const Point<float> now (at.x, at.y);
        if (proc.getPadRevision() != seenRevision || now.getDistanceFrom (seenAt) > 0.002f)
        {
            seenRevision = proc.getPadRevision();  seenAt = now;
            repaint();
        }
    }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        sleek::card (g, getLocalBounds().toFloat(), 10.0f);
        g.setColour (pal.title);
        g.setFont (titleFont (pal, 11.5f));
        g.drawText ("CORNERS", Rectangle<int> (12, 4, 120, 20), Justification::centredLeft);
        g.setColour (pal.label.withMultipliedAlpha (0.6f));
        g.setFont (spaced (8.5f, 0.1f));
        g.drawText ("HEARD", Rectangle<int> (getWidth() - 60, 4, 48, 20), Justification::centredRight);
        const auto links = proc.getPadLinks();
        auto area = getLocalBounds().reduced (12, 0).withTrimmedTop (28).withTrimmedBottom (10);
        const int rowH = area.getHeight() / anim::numCorners;
        const auto at = proc.getPadPosition();
        // corners listed top first, as they lie on the pad: 3 4 over 1 2
        for (int row = 0; row < anim::numCorners; ++row)
        {
            const int c = row < 2 ? row + 2 : row - 2;
            auto line = area.removeFromTop (rowH).reduced (0, 3);
            g.setColour (runningLight());
            g.setFont (strong (12.0f));
            g.drawText (String (c + 1), line.removeFromLeft (18), Justification::centredLeft);
            auto meter = line.removeFromRight (48).toFloat().withSizeKeepingCentre (44.0f, 6.0f);
            line.removeFromRight (8);
            const auto screen = line.toFloat();
            drawScreen (g, pal, screen, 3.0f);
            const float w = (screen.getWidth() - 4.0f) / (float) numMacro;
            for (int m = 0; m < numMacro; ++m)
            {
                const float v = proc.getPadCorner (c, m);
                const bool linked = (links & (1u << m)) != 0;
                const float h = jmax (1.0f, v * (screen.getHeight() - 4.0f));
                g.setColour (linked ? hue::macro() : Colours::white.withAlpha (0.16f));
                g.fillRect (screen.getX() + 2.0f + (float) m * w + 1.0f, screen.getBottom() - 2.0f - h, jmax (1.0f, w - 2.0f), h);
            }
            const float weight = XYPad::cornerWeight (c, { at.x, at.y });
            g.setColour (Colours::white.withAlpha (0.08f));
            g.fillRoundedRectangle (meter, 3.0f);
            g.setColour (runningLight().withAlpha (links != 0 ? 0.9f : 0.35f));
            g.fillRoundedRectangle (meter.withWidth (jmax (2.0f, meter.getWidth() * weight)), 3.0f);
        }
    }
private:
    StarProcessor& proc;
    int seenRevision = -1;
    Point<float> seenAt { -1.0f, -1.0f };
};

// ---- the animator's card: its controls are made by the play view (so it knows their parameters); the card draws round them ----------------
class AnimatorPanel final : public Component
{
public:
    explicit AnimatorPanel (StarProcessor& p) : proc (p)  { setInterceptsMouseClicks (false, true); }
    // where each part lies (300 x 420)
    static Rectangle<int> powerArea()                      { return { 12, 8, 28, 28 }; }
    static Rectangle<int> lockArea()                       { return { 268, 12, 20, 20 }; }
    static Rectangle<int> shapesArea()                     { return { 12, 44, 276, 204 }; }
    static Rectangle<int> syncArea()                       { return { 12, 280, 160, 24 }; }
    static Rectangle<int> directionArea()                  { return { 180, 280, 108, 24 }; }
    static Rectangle<int> modeArea()                       { return { 12, 314, 276, 26 }; }
    static Rectangle<int> speedArea()                      { return { 12, 350, 276, 28 }; }
    void tick()
    {
        const auto t = lapText();
        if (t != shownLap) { shownLap = t;  repaint(); }
    }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        sleek::card (g, getLocalBounds().toFloat(), 10.0f);
        g.setColour (pal.title);
        g.setFont (titleFont (pal, 13.0f));
        g.drawText ("ANIMATOR", Rectangle<int> (46, 8, 180, 28), Justification::centredLeft);
        g.setColour (pal.label.withMultipliedAlpha (0.75f));
        g.setFont (spaced (8.5f, 0.12f));
        g.drawText ("PLAYBACK", Rectangle<int> (12, 258, 120, 16), Justification::centredLeft);
        const auto sp = speedArea();
        g.drawText ("SLOW", Rectangle<int> (sp.getX() + 50, sp.getBottom() + 1, 60, 12), Justification::centredLeft);
        g.drawText ("FAST", Rectangle<int> (sp.getRight() - 60, sp.getBottom() + 1, 60, 12), Justification::centredRight);
        g.setColour (pal.label.withMultipliedAlpha (0.6f));
        g.setFont (thin (12.0f));
        g.drawFittedText (shownLap, Rectangle<int> (12, getHeight() - 24, getWidth() - 24, 16), Justification::centredLeft, 1, 0.8f);
    }
    // how long one lap of the shape takes, in words
    String lapText() const
    {
        const int sync = whole (proc.apvts, "anim_sync");
        const int dir = whole (proc.apvts, "anim_dir");
        String t;
        if (sync > 0) t = "One lap in " + String (anim::syncNames()[(size_t) jlimit (0, anim::numSyncs - 1, sync)]).toLowerCase() + ", with the song's tempo";
        else
        {
            const float seconds = 1.0f / anim::lapsPerSecond (real (proc.apvts, "anim_speed"));
            t = "One lap in " + (seconds < 10.0f ? String (seconds, 1) : String (roundToInt (seconds))) + " s";
        }
        if (dir == anim::dirBackAndForth) t << ", then back";
        return t;
    }
private:
    StarProcessor& proc;
    String shownLap;
};

// ---- the play view ----------------------------------------------------------------------------------------------------------------------------
class PlayView final : public Page
{
public:
    static constexpr int numBig = 8;                       // the big macros under the pad, at a time: Macro 1 to 8, or 9 to 16
    static constexpr int numPages = (int) numMacro / numBig;

    PlayView (StarProcessor& p, PresetCatalog& presets) : Page (p), catalog (presets), list (presets), pad (p), animator (p), corners (p)
    {
        setInterceptsMouseClicks (false, true);
        list.setCompact (true);
        addAndMakeVisible (list);
        addAndMakeVisible (pad);
        addAndMakeVisible (animator);
        addAndMakeVisible (corners);
        addAndMakeVisible (macroArea);
        macroArea.setInterceptsMouseClicks (false, true);

        // the pad's two faders: X at its foot, Y at its left
        padX = &fader (pad, "xy_x", "X", false);
        padX->labelWidth = 18;
        padX->setTooltip ("Pad X: where the point is, left to right");
        padY = &fader (pad, "xy_y", "Y", true);
        padY->setTooltip ("Pad Y: where the point is, bottom to top");

        // the animator
        animOn = &tied (animator, new IconToggle (state, "anim_on", IconToggle::power), "anim_on");
        animOn->setTooltip ("The animator: moves the pad's point along the shape, so the macros linked to the pad move with it");
        animLock = &tied (animator, new IconToggle (state, "anim_lock", IconToggle::lock), "anim_lock");
        animLock->setTooltip ("Lock: a preset that loads leaves the animator as it is");
        shapes = &tied (animator, new ShapeGrid (state), "anim_shape");
        sync = &tied (animator, new ModeStepper (state, "anim_sync"), "anim_sync");
        sync->setTooltip ("Sync: Free uses the speed below; the rest give one lap of the shape a number of bars of the song");
        direction = &tied (animator, new DirectionSwitch (state), "anim_dir");
        mode = &tied (animator, new ModeSwitch (state), "anim_mode");
        speed = &fader (animator, "anim_speed", "SPEED", false);
        speed->labelWidth = 50;
        speed->setTooltip ("How fast the point goes round, from one lap in 50 s to four laps a second (when Sync is Free)");

        // the sixteen big macros, each with its link dot, eight at a time; the switch at their left chooses which eight
        for (int pg = 0; pg < numPages; ++pg)
        {
            auto* b = own (new MacroPageButton (pg, numBig));
            b->onClick = [this, pg] { showMacroPage (pg); };
            macroArea.addAndMakeVisible (b);
            pageButtons.push_back (b);
        }
        for (int k = 0; k < (int) numMacro; ++k)
        {
            auto& kn = knob (macroArea, pid::macro (k), proc.getMacroName (k));
            kn.setTooltip ("Macro " + String (k + 1) + ". When its dot is lit it follows the pad, and the knob is where it stands when the dot is put out");
            auto* dot = own (new LinkDot (k));
            dot->onClick = [this, k] { toggleLink (k); };
            macroArea.addAndMakeVisible (dot);
            bigKnobs.push_back (&kn);
            dots.push_back (dot);
        }
        showMacroPage (0);
        namesSeen = proc.getNamesRevision();
        tick();
    }

    // ---- what the play view is made of (the check tool reaches them here)
    PresetCatalog& catalog;
    PresetList list;
    XYPad pad;
    AnimatorPanel animator;
    CornerChart corners;
    ArcFader* padX = nullptr;
    ArcFader* padY = nullptr;
    IconToggle* animOn = nullptr;
    IconToggle* animLock = nullptr;
    ShapeGrid* shapes = nullptr;
    ModeStepper* sync = nullptr;
    DirectionSwitch* direction = nullptr;
    ModeSwitch* mode = nullptr;
    ArcFader* speed = nullptr;
    // macro k's big knob and its dot, 0..15 (only the shown page's eight are on the screen)
    ArcKnob* macroKnob (int k) const                       { return isPositiveAndBelow (k, (int) numMacro) ? bigKnobs[(size_t) k] : nullptr; }
    LinkDot* linkDot (int k) const                         { return isPositiveAndBelow (k, (int) numMacro) ? dots[(size_t) k] : nullptr; }
    MacroPageButton* pageButton (int pg) const             { return isPositiveAndBelow (pg, numPages) ? pageButtons[(size_t) pg] : nullptr; }
    // which eight big macros show: page 0 is Macro 1 to 8, page 1 Macro 9 to 16
    int macroPage() const                                  { return page; }
    void showMacroPage (int pg)
    {
        page = jlimit (0, numPages - 1, pg);
        for (int k = 0; k < (int) numMacro; ++k)
        {
            const bool here = k / numBig == page;
            bigKnobs[(size_t) k]->setVisible (here);
            dots[(size_t) k]->setVisible (here);
        }
        for (auto* b : pageButtons) b->setToggleState (b->page == page, dontSendNotification);
        if (macroArea.getWidth() > 0) resized();
        repaint();
    }

    // a click on a macro's dot. Linking it first sets all four corners to where its knob stands, so the sound does not jump;
    // the player then stores or rolls corners to make the pad move it.
    void toggleLink (int k)
    {
        if (! isPositiveAndBelow (k, (int) numMacro)) return;
        const bool on = ! proc.isPadLinked (k);
        if (on)
        {
            const float v = real (state, pid::macro (k));
            for (int c = 0; c < anim::numCorners; ++c) proc.setPadCorner (c, k, v);
        }
        proc.setPadLinked (k, on);
        showLinks();
        pad.repaint();
        corners.repaint();
    }

    // the view has just been opened: the list reads your presets and the stars again, and shows the loaded one
    void opened()
    {
        if (catalog.outOfDate()) catalog.rebuild();
        list.refresh();
        list.markCurrent (true);
        tick();
    }

    void tick() override
    {
        if (++frames % 30 == 0 && catalog.outOfDate()) { catalog.rebuild();  list.refresh(); }
        list.tick();
        pad.tick();
        animator.tick();
        corners.tick();
        showLinks();
        if (proc.getNamesRevision() != namesSeen)
        {
            namesSeen = proc.getNamesRevision();
            for (int k = 0; k < (int) numMacro; ++k) bigKnobs[(size_t) k]->setLabel (proc.getMacroName (k));
        }
        const auto st = proc.getStatus();
        bool changed = false;
        for (int k = 0; k < (int) numMacro; ++k)
            if (std::abs (st.macroHeard[(size_t) k] - heardNow[(size_t) k]) > 0.003f) { heardNow[(size_t) k] = st.macroHeard[(size_t) k];  changed = true; }
        if (changed) repaint (macroArea.getBounds());
        const bool free = whole (state, "anim_sync") == 0;
        speed->setAlpha (free ? 1.0f : 0.45f);
    }

    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        sleek::card (g, padCard.toFloat(), 12.0f);
        g.setColour (pal.title);
        g.setFont (titleFont (pal, 13.0f));
        g.drawText ("PAD", padCard.withHeight (26).withTrimmedLeft (14).translated (0, 4), Justification::centredLeft);
        g.setColour (pal.label.withMultipliedAlpha (0.55f));
        g.setFont (thin (12.0f));
        int linked = 0;
        for (int k = 0; k < (int) numMacro; ++k) if (proc.isPadLinked (k)) ++linked;
        g.drawText (linked == 0 ? String ("no macro linked") : String (linked) + (linked == 1 ? " macro linked" : " macros linked"),
                    padCard.withHeight (26).withTrimmedRight (14).translated (0, 4), Justification::centredRight);
        // under each big macro: the value it is heard at (its knob, the MAP, the pad)
        const auto area = macroArea.getBounds();
        sleek::card (g, area.toFloat().expanded (8.0f, 6.0f), 12.0f);
        for (int k = page * numBig; k < (page + 1) * numBig; ++k)
        {
            const auto kb = bigKnobs[(size_t) k]->getBounds().translated (area.getX(), area.getY());
            const auto slot = Rectangle<float> ((float) kb.getX() + 10.0f, (float) kb.getBottom() + 3.0f, (float) kb.getWidth() - 20.0f, 2.0f);
            g.setColour (Colours::white.withAlpha (0.08f));
            g.fillRoundedRectangle (slot, 1.0f);
            const float heard = jlimit (0.0f, 1.0f, heardNow[(size_t) k]);
            g.setColour (hue::macro().withAlpha (proc.isPadLinked (k) ? 0.95f : 0.6f));
            if (heard > 0.004f) g.fillRoundedRectangle (slot.withWidth (jmax (2.0f, slot.getWidth() * heard)), 1.0f);
        }
    }

    void resized() override
    {
        // at 1264 x 676 (the view lies at 8, 48 in the window): the list 16, 16, 300, 640; the pad 392, 36, 480, 480;
        // the animator 932, 36, 300, 420; the corners under it; the big macros 372, 542, 520, 110
        list.setBounds (16, 16, 300, 640);
        padCard = { 376, 6, 512, 516 };
        pad.setBounds (392, 36, 480, 480);
        animator.setBounds (932, 36, 300, 420);
        corners.setBounds (932, 464, 300, 192);
        macroArea.setBounds (372, 542, 520, 110);

        const int m = XYPad::margin;
        padX->setBounds (m + 26, 480 - m + 4, 480 - 2 * m - 52, 30);
        padY->setBounds (4, m + 26, 32, 480 - 2 * m - 52);

        animOn->setBounds (AnimatorPanel::powerArea());
        animLock->setBounds (AnimatorPanel::lockArea());
        shapes->setBounds (AnimatorPanel::shapesArea());
        sync->setBounds (AnimatorPanel::syncArea());
        direction->setBounds (AnimatorPanel::directionArea());
        mode->setBounds (AnimatorPanel::modeArea());
        speed->setBounds (AnimatorPanel::speedArea());

        // the page switch at the left, then the shown eight
        const int switchW = 40, left = switchW + 6, cell = (macroArea.getWidth() - left) / numBig;
        for (int pg = 0; pg < numPages; ++pg) pageButtons[(size_t) pg]->setBounds (0, 14 + pg * 42, switchW, 38);
        for (int k = 0; k < (int) numMacro; ++k)
        {
            const int i = k % numBig;
            dots[(size_t) k]->setBounds (left + i * cell + cell / 2 - 8, 0, 16, 16);
            bigKnobs[(size_t) k]->setBounds (left + i * cell + 2, 18, cell - 4, 84);
        }
    }

private:
    void showLinks()
    {
        for (auto* d : dots)
        {
            const bool on = proc.isPadLinked (d->macro);
            if (d->getToggleState() != on) { d->setToggleState (on, dontSendNotification);  repaint (padCard);  corners.repaint(); }
        }
        for (auto* b : pageButtons)
        {
            bool any = false;
            for (int k = b->first; k < b->first + b->count; ++k) any = any || proc.isPadLinked (k);
            if (any != b->anyLinked) { b->anyLinked = any;  b->repaint(); }
        }
    }

    Component macroArea;
    Rectangle<int> padCard;
    std::vector<ArcKnob*> bigKnobs;
    std::vector<LinkDot*> dots;
    std::vector<MacroPageButton*> pageButtons;
    std::array<float, numMacro> heardNow {};
    int namesSeen = -1, frames = 0, page = 0;
};

} // namespace skweepy::star::gui
