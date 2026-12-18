#include "NjEditor.h"

#include "../NjProcessor.h"
#include "../../ui/LoudnessPanel.h"
#include "../../ui/MapPanel.h"

using namespace juce;

namespace skweepy::nj
{
using namespace skweepy::bass::ui;

namespace
{

String dot()                                               { return String::fromUTF8 ("  \xc2\xb7  "); }
using APVTS = AudioProcessorValueTreeState;

// drags a parameter as one gesture
struct Drag
{
    APVTS& st;  String id;  RangedAudioParameter* p = nullptr;
    Drag (APVTS& s, const String& paramId) : st (s), id (paramId), p (dynamic_cast<RangedAudioParameter*> (s.getParameter (paramId)))  { if (p) p->beginChangeGesture(); }
    ~Drag()                                                { if (p) p->endChangeGesture(); }
    void set (float real)                                  { if (p) p->setValueNotifyingHost (p->convertTo0to1 (real)); }
};

// ---- MAP -----------------------------------------------------------------------------------------------------------------------------
// Every knob, slider, menu and switch names its parameter where it is made. A modulator dropped on it then finds its target with
// nothing moved: no switch is flipped and no knob is nudged to find out.
Component& mapTarget (Knob& k)                             { return k.slider; }
Component& mapTarget (LineSlider& s)                       { return s.slider; }
Component& mapTarget (Choice& c)                           { return c.box; }
Component& mapTarget (ParamButton& b)                      { return b; }
template <typename Control, typename... More>
std::unique_ptr<Control> mapped (APVTS& st, const String& paramId, More&&... more)
{
    auto c = std::make_unique<Control> (st, paramId, std::forward<More> (more)...);
    skweepy::ui::setMapParam (mapTarget (*c), paramId);
    return c;
}

// A part of a picture that stands for one parameter while the MAP panel is open: a square of the matrix, a point of an envelope,
// a key of the key curve. A modulator can be dropped on it, and a click picks it: the parameter is held while the mouse is down
// and nothing moves. With the panel closed the mouse goes straight through to the picture under it.
class MapSpot final : public Component, public SettableTooltipClient
{
public:
    explicit MapSpot (NjProcessor& p, const String& paramId = {}) : proc (p)   { setParam (paramId); }
    ~MapSpot() override                                    { letGo(); }
    void setParam (const String& paramId)
    {
        if (paramId == id && getProperties().contains (skweepy::ui::mapParamProperty)) return;
        letGo();
        id = paramId;
        param = proc.apvts.getParameter (id);
        skweepy::ui::setMapParam (*this, id);
        setTooltip (param != nullptr ? param->getName (64) : String());
    }
    bool hitTest (int, int) override                       { return proc.modMap.isPicking(); }
    void mouseDown (const MouseEvent&) override            { if (param != nullptr && ! held) { held = true;  param->beginChangeGesture(); } }
    void mouseUp (const MouseEvent&) override              { letGo(); }
private:
    void letGo()                                           { if (held) { held = false;  param->endChangeGesture(); } }
    NjProcessor& proc;
    String id;
    RangedAudioParameter* param = nullptr;
    bool held = false;
};

class LevelBar final : public Component
{
public:
    void set (float level)                                 { const float v = jlimit (0.0f, 1.0f, level);  if (std::abs (v - shown) > 0.004f) { shown = v;  repaint(); } }
    void paint (Graphics& g) override
    {
        const float frac = jlimit (0.0f, 1.0f, (Decibels::gainToDecibels (shown, -60.0f) + 60.0f) / 60.0f);
        sleek::meter (g, getLocalBounds().toFloat(), frac, shown > 0.98f ? Colours::red : palOf (*this).accent);
    }
private:
    float shown = 0.0f;
};

// a row of buttons where one is chosen (not tied to a parameter)
class Tabs final : public Component
{
public:
    Tabs (const StringArray& names, int corner = 0) : edges (corner)
    {
        for (auto& n : names)
        {
            auto* b = buttons.add (new TextButton (n));
            b->setClickingTogglesState (false);
            b->onClick = [this, i = buttons.size() - 1] { choose (i);  if (onChange) onChange (i); };
            addAndMakeVisible (b);
        }
        choose (0);
    }
    std::function<void (int)> onChange;
    void choose (int i)                                    { current = i;  for (int k = 0; k < buttons.size(); ++k) buttons[k]->setToggleState (k == i, dontSendNotification); }
    int chosen() const                                     { return current; }
    void setTooltip (int i, const String& t)               { buttons[i]->setTooltip (t); }
    void resized() override
    {
        const int n = buttons.size(), gap = 4, w = (getWidth() - gap * (n - 1)) / jmax (1, n);
        for (int i = 0; i < n; ++i) buttons[i]->setBounds (i * (w + gap), 0, i == n - 1 ? getWidth() - i * (w + gap) : w, getHeight());
    }
private:
    OwnedArray<TextButton> buttons;
    int current = 0, edges;
};

// ---- the matrix ----------------------------------------------------------------------------------------------------------------------
class MatrixView final : public Component, public SettableTooltipClient
{
public:
    MatrixView (NjProcessor& p) : proc (p)
    {
        setTooltip ("Drag a square up or down: how much the operator on the left modulates the one on top. The diagonal is feedback; "
                    "the last column is what each operator sends to the output. Double-click to switch a square off or to half.");
        for (int i = 0; i < n; ++i)                              // MAP: each square is its own parameter
            for (int j = 0; j <= n; ++j) addAndMakeVisible (spots.add (new MapSpot (p, idAt (i, j))));
    }
    static constexpr int n = numOps;
    void resized() override
    {
        const auto r = grid();
        const float cw = r.getWidth() / (float) (n + 1), ch = r.getHeight() / (float) n;
        for (int i = 0; i < n; ++i)
            for (int j = 0; j <= n; ++j)
                spots[i * (n + 1) + j]->setBounds (Rectangle<float> (r.getX() + j * cw, r.getY() + i * ch, cw, ch).reduced (3.0f).toNearestInt());
    }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        auto r = grid();
        const float cw = r.getWidth() / (float) (n + 1), ch = r.getHeight() / (float) n;
        g.setFont (spaced (12.0f, 0.12f));
        for (int j = 0; j <= n; ++j)
        {
            g.setColour (j == n ? pal.accent : pal.label);
            g.drawText (j == n ? String ("OUT") : String (opName (j)), Rectangle<float> (r.getX() + j * cw, r.getY() - 22.0f, cw, 20.0f), Justification::centred);
        }
        for (int i = 0; i < n; ++i)
        {
            const bool on = paramValue (proc.apvts, opPrefix (i) + "_on") > 0.5f;
            g.setColour (on ? pal.title : pal.label.withAlpha (0.35f));
            g.drawText (opName (i), Rectangle<float> (r.getX() - 30.0f, r.getY() + i * ch, 26.0f, ch), Justification::centredRight);
            // how loud this operator is right now
            const float lv = jlimit (0.0f, 1.0f, proc.opLevel (i));
            g.setColour (pal.accent.withAlpha (0.25f + 0.75f * lv));
            g.fillEllipse (r.getX() - 44.0f, r.getY() + i * ch + ch * 0.5f - 3.0f, 6.0f, 6.0f);
            for (int j = 0; j <= n; ++j)
            {
                auto cell = Rectangle<float> (r.getX() + j * cw, r.getY() + i * ch, cw, ch).reduced (3.0f);
                const float v = jlimit (0.0f, 1.0f, paramValue (proc.apvts, idAt (i, j)));
                g.setColour (Colours::black.withAlpha (0.45f));
                g.fillRoundedRectangle (cell, 5.0f);
                const auto tint = j == n ? pal.accent : (i == j ? Colour (0xff8fb8ff) : pal.line);
                if (v > 0.0005f)
                {
                    g.setColour (tint.withAlpha (on ? 0.25f + 0.7f * v : 0.15f));
                    g.fillRoundedRectangle (cell.withTrimmedTop (cell.getHeight() * (1.0f - v)), 5.0f);
                    g.setColour (pal.title.withAlpha (on ? 1.0f : 0.4f));
                    g.setFont (thin (12.0f));
                    g.drawText (String (roundToInt (v * 100.0f)), cell, Justification::centred);
                }
                g.setColour (i == j ? Colour (0x558fb8ff) : Colours::white.withAlpha (0.07f));
                g.drawRoundedRectangle (cell, 5.0f, 1.0f);
            }
        }
        g.setColour (pal.label.withAlpha (0.6f));
        g.setFont (spaced (10.0f, 0.16f));
        g.drawText ("FROM", Rectangle<float> (r.getX() - 50.0f, r.getBottom() + 4.0f, 50.0f, 14.0f), Justification::centredRight);
        g.drawText ("TO", Rectangle<float> (r.getX(), r.getY() - 38.0f, 40.0f, 14.0f), Justification::centredLeft);
    }
    void mouseDown (const MouseEvent& e) override
    {
        const auto c = cellAt (e.position);
        if (c.x < 0) return;
        drag = std::make_unique<Drag> (proc.apvts, idAt (c.y, c.x));
        startValue = paramValue (proc.apvts, drag->id);
        startY = e.position.y;
    }
    void mouseDrag (const MouseEvent& e) override
    {
        if (drag == nullptr) return;
        const float fine = e.mods.isShiftDown() ? 0.2f : 1.0f;
        drag->set (jlimit (0.0f, 1.0f, startValue + (startY - e.position.y) / 160.0f * fine));
        repaint();
    }
    void mouseUp (const MouseEvent&) override              { drag.reset(); }
    void mouseDoubleClick (const MouseEvent& e) override
    {
        const auto c = cellAt (e.position);
        if (c.x < 0) return;
        const String id = idAt (c.y, c.x);
        setParamValue (proc.apvts, id, paramValue (proc.apvts, id) > 0.001f ? 0.0f : 0.5f);
        repaint();
    }
    void mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w) override
    {
        const auto c = cellAt (e.position);
        if (c.x < 0) return;
        const String id = idAt (c.y, c.x);
        setParamValue (proc.apvts, id, jlimit (0.0f, 1.0f, paramValue (proc.apvts, id) + w.deltaY * 0.1f));
        repaint();
    }
private:
    static String idAt (int from, int to)                  { return to == n ? opPrefix (from) + "_out" : matrixId (from, to); }
    Rectangle<float> grid() const                          { return getLocalBounds().toFloat().withTrimmedLeft (56.0f).withTrimmedTop (42.0f).withTrimmedBottom (22.0f).withTrimmedRight (6.0f); }
    Point<int> cellAt (Point<float> p) const
    {
        const auto r = grid();
        if (! r.contains (p)) return { -1, -1 };
        return { jlimit (0, n, (int) ((p.x - r.getX()) / (r.getWidth() / (n + 1)))), jlimit (0, n - 1, (int) ((p.y - r.getY()) / (r.getHeight() / n))) };
    }
    NjProcessor& proc;
    std::unique_ptr<Drag> drag;
    float startValue = 0.0f, startY = 0.0f;
    OwnedArray<MapSpot> spots;
};

// ---- an envelope, drawn and dragged --------------------------------------------------------------------------------------------------
class EnvView final : public Component, public SettableTooltipClient
{
public:
    explicit EnvView (NjProcessor& p) : proc (p)
    {
        setTooltip ("Drag a point: left and right for its time, up and down for its level. Drag the middle of a line up or down to curve it. "
                    "Double-click an empty spot to add a point there (up to 16); double-click a point to take it out. "
                    "The ring marks the sustain point; the dashed line, the loop.");
        // the points lie over the lines. Where two points, or two short strips, share a spot the earlier one is in front (as for a click)
        for (int i = 1; i < envPoints; ++i) addChildComponent (curveSpots.add (new MapSpot (p)));
        for (int i = 1; i < envPoints; ++i) addChildComponent (timeSpots.insert (0, new MapSpot (p)));
        for (int i = 0; i < envPoints; ++i) addChildComponent (levelSpots.insert (0, new MapSpot (p)));
        placeSpots();
    }
    void setEnv (int e)                                    { env = e;  placeSpots();  repaint(); }
    void resized() override                                { placeSpots(); }
    // MAP: with the panel open each point stands for its level, the line up to it for its curve, and the strip under that line
    // (below the picture, and never narrower than a point) for its time. They follow the envelope as it changes: the editor's
    // timer calls this while the panel is open.
    void placeSpots()
    {
        const auto a = plot().toNearestInt();
        const int np = getWidth() > 40 && getHeight() > 40 ? points() : 0;      // (no size yet: nothing to stand on)
        const String p = envPrefix (env);
        std::array<Point<float>, envPoints> at;
        float ms = 0.0f;
        const float perPixel = np > 0 ? msPerPixel() : 1.0f;
        for (int i = 0; i < np; ++i)
        {
            if (i > 0) ms += val ("_t" + String (i));
            at[(size_t) i] = { plot().getX() + ms / perPixel, levelY (val ("_l" + String (i))) };
        }
        for (int i = 0; i < envPoints; ++i)
        {
            auto& level = *levelSpots[i];
            level.setParam (p + "_l" + String (i));
            level.setVisible (i < np);
            if (i < np) level.setBounds (Rectangle<int> (24, 24).withCentre (at[(size_t) i].roundToInt()).getIntersection ({ 0, 0, getWidth(), a.getBottom() }));
            if (i == 0) continue;
            auto& curve = *curveSpots[i - 1];
            auto& time = *timeSpots[i - 1];
            curve.setParam (p + "_c" + String (i));
            time.setParam (p + "_t" + String (i));
            const int x0 = i < np ? roundToInt (at[(size_t) i - 1].x) : 0, x1 = i < np ? roundToInt (at[(size_t) i].x) : 0;
            curve.setVisible (x1 > x0);
            time.setVisible (i < np);                           // (a time of nothing still has its strip: an attack to bring in)
            if (x1 > x0) curve.setBounds (x0, 0, x1 - x0, a.getBottom());
            if (i < np)
            {
                const auto strip = Rectangle<int> (x0, a.getBottom(), x1 - x0, getHeight() - a.getBottom());
                time.setBounds (strip.withSizeKeepingCentre (jmax (24, strip.getWidth()), strip.getHeight()).getIntersection (getLocalBounds()));
            }
        }
    }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        auto area = plot();
        drawScreen (g, pal, getLocalBounds().toFloat(), 10.0f);
        g.setColour (pal.displayGrid);
        for (int i = 1; i < 4; ++i) g.drawHorizontalLine ((int) (area.getY() + area.getHeight() * i / 4.0f), area.getX(), area.getRight());
        if (bipolar()) { g.setColour (pal.displayGrid.withMultipliedAlpha (2.0f));  g.drawHorizontalLine ((int) area.getCentreY(), area.getX(), area.getRight()); }
        const int np = points();
        Path p;
        std::vector<Point<float>> pts;
        for (int i = 0; i < np; ++i) pts.push_back (pointPos (i));
        p.startNewSubPath (pts[0]);
        for (int i = 1; i < np; ++i)
        {
            const float c = val ("_c" + String (i));
            for (int s = 1; s <= 24; ++s)
            {
                const float x = s / 24.0f, k = c * 6.0f;
                const float y = std::abs (c) < 0.01f ? x : (1.0f - std::exp (-k * x)) / (1.0f - std::exp (-k));
                p.lineTo (pts[(size_t) i - 1].x + (pts[(size_t) i].x - pts[(size_t) i - 1].x) * x, pts[(size_t) i - 1].y + (pts[(size_t) i].y - pts[(size_t) i - 1].y) * y);
            }
        }
        Path fill (p);
        fill.lineTo (pts.back().x, levelY (0.0f));  fill.lineTo (pts[0].x, levelY (0.0f));  fill.closeSubPath();
        g.setColour (pal.fill);
        g.fillPath (fill);
        drawStroke (g, pal, p, pal.line, 2.0f);
        const int sus = roundToInt (val ("_sus")), loop = roundToInt (val ("_loop"));
        if (loop >= 0 && loop < np)
        {
            g.setColour (pal.accent.withAlpha (0.6f));
            const float dashes[] = { 4.0f, 4.0f };
            g.drawDashedLine (Line<float> (pts[(size_t) loop].x, area.getY(), pts[(size_t) loop].x, area.getBottom()), dashes, 2, 1.0f);
        }
        for (int i = 0; i < np; ++i)
        {
            g.setColour (i == hover ? pal.accent : pal.title);
            g.fillEllipse (Rectangle<float> (9.0f, 9.0f).withCentre (pts[(size_t) i]));
            if (i == sus) { g.setColour (pal.accent);  g.drawEllipse (Rectangle<float> (17.0f, 17.0f).withCentre (pts[(size_t) i]), 1.6f); }
        }
        g.setColour (pal.label.withAlpha (0.7f));
        g.setFont (thin (12.0f));
        const String total = totalMs() >= 1000.0f ? String (totalMs() / 1000.0f, 2) + " s" : String (roundToInt (totalMs())) + " ms";
        g.drawText (String (np) + " points" + dot() + total + (val ("_sync") > 0.5f ? dot() + "TEMPO SYNC: AS AT 120 BPM" : String()),
                    area.removeFromBottom (14).toNearestInt(), Justification::bottomRight);
    }
    void mouseDoubleClick (const MouseEvent& e) override
    {
        mouseUp (e);
        if (proc.modMap.isPicking()) return;                    // MAP: a new point moves many parameters at once; the panel could put back only one
        if (const int i = nearest (e.position); i > 0) proc.removeEnvPoint (env, i);
        else if (i < 0)
        {
            const auto area = plot();
            const float lo = bipolar() ? -1.0f : 0.0f;
            proc.insertEnvPoint (env, jmax (0.0f, (e.position.x - area.getX()) * msPerPixel()), jlimit (lo, 1.0f, lo + (1.0f - lo) * (area.getBottom() - e.position.y) / area.getHeight()));
        }
        repaint();
    }
    void mouseMove (const MouseEvent& e) override          { const int h = nearest (e.position);  if (h != hover) { hover = h;  repaint(); } }
    void mouseExit (const MouseEvent&) override             { hover = -1;  repaint(); }
    void mouseDown (const MouseEvent& e) override
    {
        dragPoint = nearest (e.position);
        dragCurve = -1;
        if (dragPoint < 0)
        {
            const int np = points();
            for (int i = 1; i < np; ++i)
                if (e.position.x > pointPos (i - 1).x && e.position.x < pointPos (i).x) dragCurve = i;
            if (dragCurve > 0) { curveDrag = std::make_unique<Drag> (proc.apvts, envPrefix (env) + "_c" + String (dragCurve));  startCurve = val ("_c" + String (dragCurve));  startY = e.position.y; }
            return;
        }
        if (dragPoint > 0) timeDrag = std::make_unique<Drag> (proc.apvts, envPrefix (env) + "_t" + String (dragPoint));
        levelDrag = std::make_unique<Drag> (proc.apvts, envPrefix (env) + "_l" + String (dragPoint));
        scaleMs = msPerPixel();
    }
    void mouseDrag (const MouseEvent& e) override
    {
        if (curveDrag != nullptr) { curveDrag->set (jlimit (-1.0f, 1.0f, startCurve + (startY - e.position.y) / 80.0f));  repaint();  return; }
        if (dragPoint < 0) return;
        const auto area = plot();
        const float lo = bipolar() ? -1.0f : 0.0f;
        levelDrag->set (jlimit (lo, 1.0f, lo + (1.0f - lo) * (area.getBottom() - e.position.y) / area.getHeight()));
        if (timeDrag != nullptr)
        {
            const float before = startOf (dragPoint - 1);
            timeDrag->set (jlimit (0.0f, 20000.0f, (e.position.x - area.getX()) * scaleMs - before));
        }
        repaint();
    }
    void mouseUp (const MouseEvent&) override               { timeDrag.reset();  levelDrag.reset();  curveDrag.reset();  dragPoint = -1; }
private:
    float val (const String& suffix) const                  { return paramValue (proc.apvts, envPrefix (env) + suffix); }
    bool bipolar() const                                    { return env == envPitch; }
    int points() const                                      { return jlimit (2, envPoints, roundToInt (val ("_points"))); }
    Rectangle<float> plot() const                           { return getLocalBounds().toFloat().reduced (16.0f, 18.0f); }
    float levelY (float l) const                            { const auto a = plot();  const float lo = bipolar() ? -1.0f : 0.0f;  return a.getBottom() - (l - lo) / (1.0f - lo) * a.getHeight(); }
    float startOf (int i) const                             { float t = 0;  for (int k = 1; k <= i; ++k) t += val ("_t" + String (k));  return t; }
    float totalMs() const                                   { return startOf (points() - 1); }
    float msPerPixel() const                                { return jmax (400.0f, totalMs() * 1.25f) / plot().getWidth(); }
    Point<float> pointPos (int i) const                     { return { plot().getX() + startOf (i) / msPerPixel(), levelY (val ("_l" + String (i))) }; }
    int nearest (Point<float> p) const
    {
        int best = -1;  float d = 12.0f;
        for (int i = 0; i < points(); ++i) if (const float k = pointPos (i).getDistanceFrom (p); k < d) { d = k;  best = i; }
        return best;
    }
    NjProcessor& proc;
    int env = 0, hover = -1, dragPoint = -1, dragCurve = -1;
    float scaleMs = 1.0f, startCurve = 0.0f, startY = 0.0f;
    std::unique_ptr<Drag> timeDrag, levelDrag, curveDrag;
    OwnedArray<MapSpot> curveSpots, timeSpots, levelSpots;
};

// ---- the morph pad ---------------------------------------------------------------------------------------------------------------------
class MorphPad final : public Component, public SettableTooltipClient
{
public:
    explicit MorphPad (NjProcessor& p) : proc (p)
    {
        setTooltip ("Morph: store four sounds at the corners (the buttons), switch MORPH on, then drag here to move between them.");
        // MAP: the pad stands for its left-to-right, and the strip down each side for its up-and-down
        skweepy::ui::setMapParam (*this, "morph_x");
        for (auto* s : { &upDownLeft, &upDownRight }) addAndMakeVisible (*s);
    }
    void resized() override
    {
        upDownLeft.setBounds (0, 30, 18, getHeight() - 60);
        upDownRight.setBounds (getWidth() - 18, 30, 18, getHeight() - 60);
    }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        auto r = getLocalBounds().toFloat();
        drawScreen (g, pal, r, 12.0f);
        auto a = r.reduced (18.0f);
        g.setColour (pal.displayGrid);
        for (int i = 1; i < 4; ++i)
        {
            g.drawVerticalLine ((int) (a.getX() + a.getWidth() * i / 4.0f), a.getY(), a.getBottom());
            g.drawHorizontalLine ((int) (a.getY() + a.getHeight() * i / 4.0f), a.getX(), a.getRight());
        }
        const bool on = paramValue (proc.apvts, "morph_on") > 0.5f;
        const char* names[4] = { "A", "B", "C", "D" };
        const Point<float> cs[4] = { a.getTopLeft(), a.getTopRight(), a.getBottomLeft(), a.getBottomRight() };
        for (int c = 0; c < 4; ++c)
        {
            const bool stored = proc.cornerStored (c);
            g.setColour (stored ? pal.accent : pal.label.withAlpha (0.3f));
            g.fillEllipse (Rectangle<float> (22.0f, 22.0f).withCentre (cs[c]));
            g.setColour (pal.ink);
            g.setFont (strong (13.0f));
            g.drawText (names[c], Rectangle<float> (22.0f, 22.0f).withCentre (cs[c]), Justification::centred);
        }
        const auto pos = on ? proc.morphPosition() : Point<float> (paramValue (proc.apvts, "morph_x"), paramValue (proc.apvts, "morph_y"));
        const Point<float> dotAt (a.getX() + pos.x * a.getWidth(), a.getY() + pos.y * a.getHeight());
        g.setColour ((on ? pal.accent : pal.label).withAlpha (0.25f));
        g.fillEllipse (Rectangle<float> (40.0f, 40.0f).withCentre (dotAt));
        g.setColour (on ? pal.accent : pal.label);
        g.fillEllipse (Rectangle<float> (16.0f, 16.0f).withCentre (dotAt));
        if (! on)
        {
            g.setColour (pal.label.withAlpha (0.7f));
            g.setFont (thin (14.0f));
            g.drawText ("MORPH is off", a.toNearestInt(), Justification::centredBottom);
        }
    }
    void mouseDown (const MouseEvent& e) override
    {
        dx = std::make_unique<Drag> (proc.apvts, "morph_x");
        if (proc.modMap.isPicking()) return;                    // MAP: a click picks the pad's left-to-right, and nothing moves
        dy = std::make_unique<Drag> (proc.apvts, "morph_y");
        mouseDrag (e);
    }
    void mouseDrag (const MouseEvent& e) override
    {
        if (dx == nullptr || dy == nullptr) return;
        const auto a = getLocalBounds().toFloat().reduced (18.0f);
        dx->set (jlimit (0.0f, 1.0f, (e.position.x - a.getX()) / a.getWidth()));
        dy->set (jlimit (0.0f, 1.0f, (e.position.y - a.getY()) / a.getHeight()));
        repaint();
    }
    void mouseUp (const MouseEvent&) override               { dx.reset();  dy.reset(); }
private:
    NjProcessor& proc;
    std::unique_ptr<Drag> dx, dy;
    MapSpot upDownLeft { proc, "morph_y" }, upDownRight { proc, "morph_y" };
};

// ---- an operator's key-level curve: a level in dB at seven keys, drawn and dragged -------------------------------------------------------
class KeyCurveView final : public Component, public SettableTooltipClient
{
public:
    explicit KeyCurveView (NjProcessor& p) : proc (p)
    {
        setTooltip ("The key curve: how much louder or softer the operator is across the keyboard, in dB, on top of the key scaling. "
                    "Drag a point up or down (shift: finer); double-click it back to 0 dB. The faint line is the curve with the key scaling added.");
        for (int i = 0; i < numKeyPoints; ++i) addAndMakeVisible (spots.add (new MapSpot (p, keyCurveId (0, i))));
    }
    void setOp (int k)                                     { op = k;  for (int i = 0; i < numKeyPoints; ++i) spots[i]->setParam (keyCurveId (op, i));  repaint(); }
    void resized() override                                // MAP: each point owns the keys nearest to it, top to bottom
    {
        for (int i = 0; i < numKeyPoints; ++i)
        {
            const float x = xOfKey ((float) keyCurveKeys[(size_t) i]);
            const int lo = i == 0 ? 0 : roundToInt ((xOfKey ((float) keyCurveKeys[(size_t) i - 1]) + x) * 0.5f);
            const int hi = i == numKeyPoints - 1 ? getWidth() : roundToInt ((x + xOfKey ((float) keyCurveKeys[(size_t) i + 1])) * 0.5f);
            spots[i]->setBounds (lo, 0, hi - lo, getHeight());
        }
    }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        drawScreen (g, pal, getLocalBounds().toFloat(), 8.0f);
        const auto a = plot();
        g.setFont (thin (10.0f));
        for (float db : { -24.0f, -12.0f, 0.0f, 6.0f })
        {
            g.setColour (std::abs (db) < 0.01f ? pal.displayGrid.withMultipliedAlpha (2.5f) : pal.displayGrid);
            g.drawHorizontalLine ((int) yOf (db), a.getX(), a.getRight());
            g.setColour (pal.label.withAlpha (0.5f));
            g.drawText (String ((int) db), Rectangle<float> (a.getX() - 30.0f, yOf (db) - 6.0f, 26.0f, 12.0f), Justification::centredRight);
        }
        // the key scaling below and above the break key, plus the curve: what a note at each key really gets
        if (op < numFm)
        {
            const String p = opPrefix (op);
            const float kl = paramValue (proc.apvts, p + "_ksl"), kr = paramValue (proc.apvts, p + "_ksr"), brk = paramValue (proc.apvts, p + "_kbreak");
            Path total;
            for (int key = keyCurveKeys.front(); key <= keyCurveKeys.back(); ++key)
            {
                const float oct = ((float) key - brk) / 12.0f;
                const float db = (oct < 0 ? -oct * kl : oct * kr) * 12.0f + curveAt ((float) key);
                const Point<float> pt (xOfKey ((float) key), yOf (jlimit (keyCurveLo, keyCurveHi, db)));
                if (key == keyCurveKeys.front()) total.startNewSubPath (pt); else total.lineTo (pt);
            }
            g.setColour (pal.line.withAlpha (0.3f));
            g.strokePath (total, PathStrokeType (1.2f));
        }
        Path p;
        for (int i = 0; i < numKeyPoints; ++i) { const auto pt = pointPos (i);  if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt); }
        drawStroke (g, pal, p, pal.accent, 2.0f);
        for (int i = 0; i < numKeyPoints; ++i)
        {
            const auto pt = pointPos (i);
            g.setColour (i == hover ? pal.accent : pal.title);
            g.fillEllipse (Rectangle<float> (8.0f, 8.0f).withCentre (pt));
            g.setColour (pal.label.withAlpha (0.6f));
            g.drawText (MidiMessage::getMidiNoteName (keyCurveKeys[(size_t) i], true, true, 3), Rectangle<float> (pt.x - 16.0f, a.getBottom() + 1.0f, 32.0f, 12.0f), Justification::centred);
        }
        g.setColour (pal.label.withAlpha (0.7f));
        g.drawText ("KEY CURVE", a.toNearestInt().removeFromTop (12), Justification::topLeft);
    }
    void mouseMove (const MouseEvent& e) override          { const int h = nearest (e.position.x);  if (h != hover) { hover = h;  repaint(); } }
    void mouseExit (const MouseEvent&) override             { hover = -1;  repaint(); }
    void mouseDown (const MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) return;
        point = nearest (e.position.x);
        drag = std::make_unique<Drag> (proc.apvts, keyCurveId (op, point));
        startDb = curveAt ((float) keyCurveKeys[(size_t) point]);
        startY = e.position.y;
    }
    void mouseDrag (const MouseEvent& e) override
    {
        if (drag == nullptr) return;
        const float perPixel = (keyCurveHi - keyCurveLo) / plot().getHeight() * (e.mods.isShiftDown() ? 0.2f : 1.0f);
        drag->set (jlimit (keyCurveLo, keyCurveHi, startDb + (startY - e.position.y) * perPixel));
        repaint();
    }
    void mouseUp (const MouseEvent&) override               { drag.reset(); }
    void mouseDoubleClick (const MouseEvent& e) override    { drag.reset();  setParamValue (proc.apvts, keyCurveId (op, nearest (e.position.x)), 0.0f);  repaint(); }
private:
    Rectangle<float> plot() const                           { return getLocalBounds().toFloat().withTrimmedLeft (34.0f).withTrimmedRight (12.0f).withTrimmedTop (8.0f).withTrimmedBottom (16.0f); }
    float yOf (float db) const                              { const auto a = plot();  return a.getBottom() - (db - keyCurveLo) / (keyCurveHi - keyCurveLo) * a.getHeight(); }
    float xOfKey (float key) const                          { const auto a = plot();  return a.getX() + (key - keyCurveKeys.front()) / (float) (keyCurveKeys.back() - keyCurveKeys.front()) * a.getWidth(); }
    float curveAt (float key) const
    {
        std::array<float, numKeyPoints> c {};
        for (int i = 0; i < numKeyPoints; ++i) c[(size_t) i] = paramValue (proc.apvts, keyCurveId (op, i));
        return keyCurveDb (c, key);
    }
    Point<float> pointPos (int i) const                     { return { xOfKey ((float) keyCurveKeys[(size_t) i]), yOf (paramValue (proc.apvts, keyCurveId (op, i))) }; }
    int nearest (float x) const
    {
        int best = 0;
        for (int i = 1; i < numKeyPoints; ++i) if (std::abs (pointPos (i).x - x) < std::abs (pointPos (best).x - x)) best = i;
        return best;
    }
    NjProcessor& proc;
    int op = 0, hover = -1, point = 0;
    float startDb = 0.0f, startY = 0.0f;
    std::unique_ptr<Drag> drag;
    OwnedArray<MapSpot> spots;
};

// ---- the output: a scope, or its spectrum (click to switch) -------------------------------------------------------------------------------
class OutputView final : public Component, public SettableTooltipClient
{
public:
    explicit OutputView (NjProcessor& p) : proc (p)
    {
        setTooltip ("What comes out: click to switch between the scope and the spectrum");
        smoothed.assign (fftSize / 2, -120.0f);
    }
    bool spectrum = true;
    bool hasData() const                                    { return got > 0; }
    void refresh()                                          // the editor's timer
    {
        const uint32_t now = proc.outputTap().count();
        if (now == lastCount && got > 0) { decay();  return; }
        lastCount = now;
        got = proc.outputTap().latest (samples.data(), fftSize);
        spectrumDb (samples.data(), fftSize, bins);
        for (size_t k = 0; k < bins.size(); ++k) smoothed[k] = jmax (bins[k], smoothed[k] - 2.5f);
        repaint();
    }
    void mouseUp (const MouseEvent& e) override             { if (! e.mods.isPopupMenu() && e.mouseWasClicked()) { spectrum = ! spectrum;  proc.apvts.state.setProperty ("display", spectrum ? 1 : 0, nullptr);  repaint(); } }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        drawScreen (g, pal, getLocalBounds().toFloat(), 8.0f);
        const auto a = getLocalBounds().toFloat().reduced (10.0f, 8.0f).withTrimmedBottom (10.0f);
        g.setFont (thin (10.0f));
        g.setColour (pal.label.withAlpha (0.7f));
        g.drawText (spectrum ? "SPECTRUM" : "SCOPE", a.toNearestInt().removeFromTop (12), Justification::topLeft);
        Path p;
        if (spectrum)
        {
            const double rate = proc.getSampleRate() > 0.0 ? proc.getSampleRate() : 48000.0;
            const float lo = 30.0f, hi = 20000.0f, floorDb = -96.0f;
            auto xOf = [&] (float hz) { return a.getX() + std::log (hz / lo) / std::log (hi / lo) * a.getWidth(); };
            auto yOf = [&] (float db) { return a.getBottom() - jlimit (0.0f, 1.0f, (db - floorDb) / -floorDb) * a.getHeight(); };
            g.setColour (pal.displayGrid);
            for (float hz : { 100.0f, 1000.0f, 10000.0f })
            {
                g.drawVerticalLine ((int) xOf (hz), a.getY(), a.getBottom());
                g.drawText (hz >= 1000.0f ? String ((int) (hz / 1000.0f)) + "k" : String ((int) hz), Rectangle<float> (xOf (hz) + 2.0f, a.getBottom(), 30.0f, 10.0f), Justification::centredLeft);
            }
            for (float db : { -24.0f, -48.0f, -72.0f }) g.drawHorizontalLine ((int) yOf (db), a.getX(), a.getRight());
            bool started = false;
            for (int px = 0; px < (int) a.getWidth(); px += 2)       // the loudest bin under each pair of pixels
            {
                const float f0 = lo * std::pow (hi / lo, (float) px / a.getWidth()), f1 = lo * std::pow (hi / lo, (float) (px + 2) / a.getWidth());
                const int k0 = jlimit (1, (int) smoothed.size() - 1, (int) (f0 * fftSize / rate)), k1 = jlimit (k0, (int) smoothed.size() - 1, (int) (f1 * fftSize / rate));
                float db = floorDb;
                for (int k = k0; k <= k1; ++k) db = jmax (db, smoothed[(size_t) k]);
                const Point<float> pt (a.getX() + (float) px, yOf (db));
                if (! started) { p.startNewSubPath (pt);  started = true; } else p.lineTo (pt);
            }
            Path fill (p);
            fill.lineTo (a.getRight(), a.getBottom());  fill.lineTo (a.getX(), a.getBottom());  fill.closeSubPath();
            g.setColour (pal.fill);
            g.fillPath (fill);
        }
        else
        {
            g.setColour (pal.displayGrid);
            g.drawHorizontalLine ((int) a.getCentreY(), a.getX(), a.getRight());
            int start = fftSize / 2;                                 // a rising zero crossing, so a steady note stands still
            for (int i = fftSize / 2; i > 1; --i) if (samples[(size_t) i - 1] <= 0.0f && samples[(size_t) i] > 0.0f) { start = i;  break; }
            const int shown = jmin (fftSize - start, 1024);
            float peak = 0.05f;
            for (int i = 0; i < shown; ++i) peak = jmax (peak, std::abs (samples[(size_t) (start + i)]));
            for (int i = 0; i < shown; ++i)
            {
                const Point<float> pt (a.getX() + a.getWidth() * (float) i / (float) jmax (1, shown - 1), a.getCentreY() - samples[(size_t) (start + i)] / peak * a.getHeight() * 0.45f);
                if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
            }
        }
        drawStroke (g, pal, p, pal.line, 1.4f);
    }
private:
    static constexpr int fftSize = 2048;
    void decay()                                            { bool any = false;  for (auto& v : smoothed) if (v > -120.0f) { v -= 2.5f;  any = true; }  if (any) repaint(); }
    NjProcessor& proc;
    std::array<float, fftSize> samples {};
    std::vector<float> bins, smoothed;
    uint32_t lastCount = 0;
    int got = 0;
};

// the menu of Lyrebird's units for an effect slot
PopupMenu fxMenu (int current)
{
    PopupMenu m;
    m.addItem (1, "Empty", true, current == lyre::tEmpty);
    int nGroups = 0;
    const auto* groups = lyre::groupNames (nGroups);
    for (int pass = 0; pass < 2; ++pass)
    {
        m.addSectionHeader (pass == 0 ? "EFFECTS" : "DEFECTS");
        for (int gi = 0; gi < nGroups; ++gi)
        {
            PopupMenu sub;
            bool any = false, holds = false;
            for (int t = 1; t < lyre::numTypes; ++t)
            {
                const auto& info = lyre::unitInfo (t);
                if (info.defect != (pass == 1) || String (info.group) != groups[gi]) continue;
                sub.addItem (t + 1, info.name, true, t == current);
                any = true;  holds = holds || t == current;
            }
            if (any) m.addSubMenu (groups[gi], sub, true, nullptr, holds);
        }
    }
    return m;
}

} // namespace

// =================================================================================================================================
class NjEditor::Content final : public Component
{
public:
    Content (NjEditor& ed, NjProcessor& p)
        : editor (ed), proc (p), grainTile (sleek::makeGrain()),
          pages (pageNames()), opTabs ({ "A", "B", "C", "D", "E", "F", "X", "Z" }), envTabs ({ "A", "B", "C", "D", "E", "F", "X", "Z", "PITCH", "MOD" }),
          matrix (p), envView (p), morph (p), keyCurve (p), output (p), keys (p.keyboard, MidiKeyboardComponent::horizontalKeyboard),
          loudness (*this, p.loudness, palOf (ed).accent.brighter (0.4f)), mapButton (*this, p.modMap, palOf (ed).accent.brighter (0.4f))
    {
        auto& st = p.apvts;
        // ---- the bar ----
        preset.arrowWidth = 30;
        preset.setTooltip ("Choose a preset");
        preset.onStep = [this] (int d) { proc.loadAdjacentPreset (d); };
        preset.onOpen = [this] { presetMenu(); };
        saveButton.setButtonText ("SAVE");
        saveButton.setTooltip ("Save this sound as one of your presets");
        saveButton.onClick = [this] { askToSave(); };
        dice.setTooltip ("A new sound, by chance");
        dice.onClick = [this] { random(); };
        dxButton.setButtonText ("DX7");
        dxButton.setTooltip ("Open a DX7 patch file (.syx: a bank of 32 voices or a single voice). You can also drop one on the window.");
        dxButton.onClick = [this] { dxMenu(); };
        for (Component* c : { (Component*) &title, (Component*) &preset, (Component*) &saveButton, (Component*) &dice, (Component*) &dxButton,
                              (Component*) &voices, (Component*) &outBar, (Component*) &message, (Component*) &pages, (Component*) &keys, (Component*) &loudness,
                              (Component*) &mapButton })
            addAndMakeVisible (c);
        keys.setAvailableRange (24, 107);
        keys.setLowestVisibleKey (24);
        keys.setColour (MidiKeyboardComponent::whiteNoteColourId, Colour (0xffe6e8ef));
        keys.setColour (MidiKeyboardComponent::blackNoteColourId, Colour (0xff15161c));
        keys.setColour (MidiKeyboardComponent::keySeparatorLineColourId, Colour (0xff9a9cab));
        keys.setColour (MidiKeyboardComponent::keyDownOverlayColourId, Colour (0xffe0a040));
        keys.setColour (MidiKeyboardComponent::mouseOverKeyOverlayColourId, Colour (0x40e0a040));
        keys.setColour (MidiKeyboardComponent::textLabelColourId, Colour (0xff50525e));
        keys.setColour (MidiKeyboardComponent::shadowColourId, Colour (0x30000000));
        pages.onChange = [this] (int i) { showPage (i); };

        // ---- EASY ----
        const char* easyIds[] = { "easy_bright", "easy_fb", "easy_attack", "easy_decay", "easy_release", "easy_detune", "easy_noise", "easy_filter" };
        const char* easyNames[] = { "brightness", "feedback", "attack", "decay", "release", "detune", "noise", "filter" };
        const char* easyTips[] = { "How hard every modulator hits: duller to brighter", "Every operator's feedback, less to more", "Every attack time, shorter to longer",
                                   "Every decay time", "Every release time", "Pulls the operators apart in pitch, a few hertz", "The X operator's noise, less to more", "Moves the Z filters down or up, in octaves" };
        for (int i = 0; i < 8; ++i) { auto& k = add (easy, mapped<Knob> (st, easyIds[i], easyNames[i]));  k.setTooltip (easyTips[i]); }
        add (easy, mapped<Knob> (st, "volume", "volume"));
        morphOn = mapped<ParamButton> (st, "morph_on", "MORPH OFF", "MORPH ON");
        morphOn->setTooltip ("Switches the morph on: the sound moves between the four stored corners as you drag the pad");
        easy.push_back (morphOn.get());
        addChildComponent (*morphOn);
        easy.push_back (&morph);
        addChildComponent (morph);
        const char* cornerNames[4] = { "STORE A", "STORE B", "STORE C", "STORE D" };
        for (int c = 0; c < 4; ++c)
        {
            auto* b = corners.add (new TextButton (cornerNames[c]));
            b->setTooltip ("Keep the sound as it is now at this corner of the pad");
            b->onClick = [this, c] { proc.storeCorner (c);  morph.repaint(); };
            easy.push_back (b);
            addChildComponent (b);
        }
        clearCorners.setButtonText ("CLEAR ALL");
        clearCorners.onClick = [this] { proc.clearCorners();  morph.repaint(); };
        easy.push_back (&clearCorners);
        addChildComponent (clearCorners);
        output.spectrum = (int) proc.apvts.state.getProperty ("display", 1) != 0;
        easy.push_back (&output);
        addChildComponent (output);
        // chance: the whole sound nudged by an amount, or one section made again
        mutateButton.setButtonText ("MUTATE");
        mutateButton.setTooltip ("Nudge every knob of the sound by up to the amount beside it (it stays playable)");
        mutateButton.onClick = [this] { mutate(); };
        mutateAmount.setSliderStyle (Slider::LinearHorizontal);
        mutateAmount.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
        mutateAmount.setRange (0.0, 1.0);
        mutateAmount.setValue ((double) proc.apvts.state.getProperty ("mutate", 0.25), dontSendNotification);
        mutateAmount.setDoubleClickReturnValue (true, 0.25);
        mutateAmount.setTooltip ("How far MUTATE goes: a touch to a lot");
        mutateAmount.onValueChange = [this] { proc.apvts.state.setProperty ("mutate", mutateAmount.getValue(), nullptr);  repaint (chanceArea); };
        skweepy::ui::setMapParam (mutateAmount, {});            // MAP: how far MUTATE goes is not a parameter: it is left alone
        for (Component* c : { (Component*) &mutateButton, (Component*) &mutateAmount }) { easy.push_back (c);  addChildComponent (c); }
        const auto sections = NjProcessor::sectionNames();
        for (int i = 0; i < sections.size(); ++i)
        {
            auto* b = sectionButtons.add (new TextButton (sections[i].toUpperCase()));
            b->setTooltip ("Make the " + sections[i].toLowerCase() + " again by chance, and leave the rest of the sound alone");
            b->onClick = [this, i] { randomiseSection (i); };
            easy.push_back (b);
            addChildComponent (b);
        }

        // ---- MATRIX ----
        matrixPage.push_back (&matrix);
        addChildComponent (matrix);
        algoButton.setButtonText ("ALGORITHMS");
        algoButton.setTooltip ("Set the matrix to one of the DX7's 32 algorithms (operators A-F)");
        algoButton.onClick = [this] { algoMenu(); };
        clearMatrix.setButtonText ("CLEAR");
        clearMatrix.setTooltip ("Every square to zero");
        clearMatrix.onClick = [this] { for (int a = 0; a < numOps; ++a) for (int b = 0; b < numOps; ++b) setOneOfMany (matrixId (a, b), 0.0f);  matrix.repaint(); };
        for (int k = 0; k < numOps; ++k)
        {
            auto b = mapped<ParamButton> (st, opPrefix (k) + "_on", opName (k), opName (k));
            b->setTooltip (String ("Switches operator ") + opName (k) + " on and off");
            matrixPage.push_back (b.get());
            addChildComponent (*b);
            opOn.push_back (std::move (b));
        }
        for (Component* c : { (Component*) &algoButton, (Component*) &clearMatrix }) { matrixPage.push_back (c);  addChildComponent (c); }

        // ---- OPERATORS ----
        addChildComponent (opTabs);
        opPage.push_back (&opTabs);
        opTabs.onChange = [this] (int i) { selectOp (i);  editor.proc.apvts.state.setProperty ("op", i, nullptr); };
        for (int k = 0; k < numOps; ++k)
        {
            auto& set = opSets[(size_t) k];
            const String p = opPrefix (k);
            if (k < numFm)
            {
                set.push_back (own (mapped<Choice> (st, p + "_wave", "wave")));
                for (auto [id, name, tip] : { std::tuple { "_ratio", "ratio", "The frequency as a multiple of the note's" }, { "_cents", "fine", "Fine tuning, cents" },
                                              { "_offset", "offset", "Hertz added: beats against the others" }, { "_hz", "fixed hz", "Its frequency when FIXED is on" },
                                              { "_out", "output", "What it sends to the output" }, { "_pan", "pan", "Where it sits, left to right" },
                                              { "_vel", "velocity", "How much playing harder makes it louder" }, { "_rate", "rate scale", "Higher notes, faster envelope" },
                                              { "_ksl", "key low", "Louder (+) or softer (-) below the break key" }, { "_ksr", "key high", "Louder (+) or softer (-) above the break key" },
                                              { "_kbreak", "break key", "The key the key scaling turns around" } })
                {
                    auto knob = mapped<Knob> (st, p + id, name);
                    knob->setTooltip (tip);
                    set.push_back (own (std::move (knob)));
                }
                auto fixed = mapped<ParamButton> (st, p + "_fixed", "RATIO", "FIXED HZ");
                fixed->setTooltip ("Ratio: follows the keys. Fixed: always the same pitch (drums, formants)");
                set.push_back (own (std::move (fixed)));
            }
            else if (k == opX)
            {
                for (auto [id, name, tip] : { std::tuple { "x_drive", "drive", "How hard X saturates what goes into it" }, { "x_asym", "asymmetry", "Lopsided: even harmonics" },
                                              { "x_noise", "noise", "Noise mixed in" }, { "x_ncut", "noise tone", "The noise filter's frequency" },
                                              { "x_nres", "noise peak", "The noise filter's resonance" }, { "x_out", "output", "What X sends to the output" }, { "x_pan", "pan", "Where X sits" } })
                {
                    auto knob = mapped<Knob> (st, id, name);
                    knob->setTooltip (tip);
                    set.push_back (own (std::move (knob)));
                }
            }
            else
            {
                set.push_back (own (mapped<Choice> (st, "z_type1", "filter 1")));
                set.push_back (own (mapped<Choice> (st, "z_type2", "filter 2")));
                set.push_back (own (mapped<Choice> (st, "z_route", "routing")));
                for (auto [id, name, tip] : { std::tuple { "z_cut1", "cutoff 1", "Filter 1's frequency" }, { "z_res1", "peak 1", "Filter 1's resonance" },
                                              { "z_cut2", "cutoff 2", "Filter 2's frequency" }, { "z_res2", "peak 2", "Filter 2's resonance" },
                                              { "z_key", "key track", "The cutoffs follow the keys" }, { "z_env", "envelope", "Z's own envelope moves the cutoffs, in octaves" },
                                              { "z_out", "output", "What Z sends to the output" }, { "z_pan", "pan", "Where Z sits" } })
                {
                    auto knob = mapped<Knob> (st, id, name);
                    knob->setTooltip (tip);
                    set.push_back (own (std::move (knob)));
                }
            }
            auto on = mapped<ParamButton> (st, p + "_on", "OFF", "ON");
            on->setTooltip ("Switches this operator on and off");
            set.push_back (own (std::move (on)));
        }
        opPage.push_back (&keyCurve);
        addChildComponent (keyCurve);

        // ---- ENVELOPES ----
        addChildComponent (envTabs);
        envPage.push_back (&envTabs);
        envTabs.onChange = [this] (int i) { selectEnv (i); };
        addChildComponent (envView);
        envPage.push_back (&envView);
        for (int e = 0; e < numEnvs; ++e)
        {
            auto& set = envSets[(size_t) e];
            const String p = envPrefix (e);
            for (auto [id, name, tip] : { std::tuple { "_points", "points", "How many points: 2 to 16" }, { "_sus", "sustain at", "The point it holds while the key is down" },
                                          { "_loop", "loop from", "Off, or the point it loops back to while held" } })
            {
                auto knob = mapped<Knob> (st, p + id, name);
                knob->setTooltip (tip);
                set.push_back (own (std::move (knob)));
            }
            if (e == envPitch) set.push_back (own (mapped<Knob> (st, "ep_range", "range")));
            auto sync = mapped<ParamButton> (st, p + "_sync", "TIME: MS", "TEMPO SYNC");
            sync->setTooltip ("Tempo sync: the times follow the host's tempo, as if written at 120 BPM (twice as long at 60 BPM)");
            set.push_back (own (std::move (sync)));
        }

        // ---- MOD ----
        for (int l = 0; l < numLfos; ++l)
        {
            const String p = "lfo" + String (l + 1);
            modPage.push_back (own (mapped<Choice> (st, p + "_wave", "LFO " + String (l + 1))));
            modPage.push_back (own (mapped<Knob> (st, p + "_rate", "rate")));
            modPage.push_back (own (mapped<ParamButton> (st, p + "_sync", "FREE", "SYNC")));
            modPage.push_back (own (mapped<Choice> (st, p + "_div", "sync rate")));
            modPage.push_back (own (mapped<Knob> (st, p + "_delay", "delay")));
            modPage.push_back (own (mapped<Knob> (st, p + "_fade", "fade in")));
            modPage.push_back (own (mapped<ParamButton> (st, p + "_retrig", "FREE RUN", "RETRIG")));
        }
        for (int m = 0; m < numModSlots; ++m)
        {
            const String p = "mod" + String (m + 1);
            modPage.push_back (own (mapped<Choice> (st, p + "_src", String (m + 1))));
            modPage.push_back (own (mapped<Choice> (st, p + "_dst", "")));
            auto amt = mapped<LineSlider> (st, p + "_amt", "amount");
            amt->labelWidth = 0;
            learnIds[amt.get()] = p + "_amt";
            modPage.push_back (own (std::move (amt)));
        }

        // ---- ARP ----
        arpPage.push_back (own (mapped<ParamButton> (st, "arp_on", "ARP OFF", "ARP ON")));
        arpPage.push_back (own (mapped<ParamButton> (st, "arp_latch", "LATCH OFF", "LATCH ON")));
        arpPage.push_back (own (mapped<Choice> (st, "arp_mode", "mode")));
        arpPage.push_back (own (mapped<Choice> (st, "arp_div", "rate")));
        for (auto [id, name] : { std::pair { "arp_oct", "octaves" }, { "arp_steps", "steps" }, { "arp_gate", "gate" }, { "arp_swing", "swing" } })
            arpPage.push_back (own (mapped<Knob> (st, id, name)));
        for (int i = 0; i < arpSteps; ++i)
        {
            const String p = "arp_s" + String (i + 1);
            auto& col = steps[(size_t) i];
            col.on = own (mapped<ParamButton> (st, p + "_on", String (i + 1), String (i + 1)));
            col.vel = own (mapped<LineSlider> (st, p + "_vel", "", true));
            learnIds[col.vel] = p + "_vel";
            col.tr = own (mapped<Knob> (st, p + "_tr", ""));
            col.tie = own (mapped<ParamButton> (st, p + "_tie", "-", "TIE"));
            for (Component* c : std::initializer_list<Component*> { col.on, col.vel, col.tr, col.tie }) arpPage.push_back (c);
        }

        // ---- EFFECTS ----
        fxPage.push_back (own (mapped<ParamButton> (st, "fx_on", "EFFECTS OFF", "EFFECTS ON")));
        for (int f = 0; f < numFx; ++f)
        {
            auto& s = fx[(size_t) f];
            s.type = std::make_unique<TextButton> ("Empty");
            s.type->setTooltip ("What this effect slot holds: click for all of Lyrebird's effects and defects");
            // MAP: the slot's name stands for what the slot holds. With the MAP panel open a click only picks it: a new effect
            // sets all the slot's knobs, which the panel could not put back.
            skweepy::ui::setMapParam (*s.type, "fx" + String (f + 1) + "_type");
            s.type->onClick = [this, f] { if (! pickForMap ("fx" + String (f + 1) + "_type")) fxTypeMenu (f); };
            addChildComponent (*s.type);
            fxPage.push_back (s.type.get());
            s.on = own (mapped<ParamButton> (st, "fx" + String (f + 1) + "_on", "OFF", "ON"));
            s.mix = own (mapped<Knob> (st, "fx" + String (f + 1) + "_mix", "mix"));
            fxPage.push_back (s.on);  fxPage.push_back (s.mix);
            for (int k = 0; k < lyre::numKnobs; ++k)
            {
                auto knob = mapped<Knob> (st, fxKnobId (f, k), "");
                knob->valueText = [this, f, k]
                {
                    const auto& spec = lyre::unitInfo (fxType (f)).k[k];
                    return spec.kind == lyre::Kind::none ? String ("-") : String (lyre::knobText (spec, paramValue (proc.apvts, fxKnobId (f, k))));
                };
                s.knob[(size_t) k] = own (std::move (knob));
                fxPage.push_back (s.knob[(size_t) k]);
            }
        }

        // ---- VOICE ----
        voicePage.push_back (own (mapped<Choice> (st, "vmode", "voice mode")));
        for (auto [id, name, tip] : { std::tuple { "poly", "polyphony", "How many notes at once" }, { "unison", "unison", "Voices per note" },
                                      { "uni_detune", "detune", "How far the unison voices spread in pitch" }, { "uni_spread", "width", "How far they spread left and right" },
                                      { "glide", "glide", "Slides from one note to the next" }, { "drift", "drift", "A slow analog wander in pitch" },
                                      { "bend", "bend range", "Semitones for the pitch wheel" }, { "tune", "tune", "Fine tuning, cents" },
                                      { "transpose", "transpose", "Semitones" }, { "velcurve", "vel curve", "Softer or harder response to velocity" },
                                      { "volume", "volume", "Output level" },
                                      { "wind_bright", "breath bright", "Wind controller: how much a soft breath darkens the sound (0: breath is loudness only)" } })
        {
            auto knob = mapped<Knob> (st, id, name);
            knob->setTooltip (tip);
            voicePage.push_back (own (std::move (knob)));
        }
        // the wind controller switch: last in the list, and beside the voice mode on the page
        {
            auto wind = mapped<Choice> (st, "wind", "wind controller");
            wind->box.setTooltip ("A NuRAD or EWI plays with nothing to set up. Auto: when its breath is found, breath is the loudness and the line is one "
                                  "legato voice. Off: it plays like a keyboard. On: always, silent until breath arrives.");
            voicePage.push_back (own (std::move (wind)));
        }

        addMouseListener (&learnClicks, true);                      // a right-click on any knob or slider: MIDI learn
        showPage (jlimit (0, pageNames().size() - 1, (int) proc.apvts.state.getProperty ("page", 0)));
        selectOp (jlimit (0, numOps - 1, (int) proc.apvts.state.getProperty ("op", 0)));
        selectEnv (0);
        tick();
    }

    ~Content() override                                    { closing = true; }

    // ---- MAP ----
    // With the MAP panel open: takes hold of a parameter and lets go, so the panel picks it. Nothing moves. False: the panel is closed.
    bool pickForMap (const String& id)
    {
        if (! proc.modMap.isPicking()) return false;
        if (auto* q = proc.apvts.getParameter (id)) { q->beginChangeGesture();  q->endChangeGesture(); }
        return true;
    }
    // Sets one parameter of many that change together (CLEAR, an algorithm). With the MAP panel open it is set with no gesture
    // round it: the panel would take the last one for a pick and put that one back.
    void setOneOfMany (const String& id, float real)
    {
        if (! proc.modMap.isPicking()) { setParamValue (proc.apvts, id, real);  return; }
        if (auto* q = dynamic_cast<RangedAudioParameter*> (proc.apvts.getParameter (id))) q->setValueNotifyingHost (q->convertTo0to1 (real));
    }
    // The MAP card stays in front of the loudness card, which opens in the same place: its title bar can always be reached, to
    // drag it off the control the player wants.
    void childrenChanged() override
    {
        auto* card = closing ? nullptr : mapButton.getPanel();
        if (card == nullptr || card->getParentComponent() != this) return;
        for (int i = getIndexOfChildComponent (card) + 1; i < getNumChildComponents(); ++i)
            if (dynamic_cast<skweepy::ui::LoudnessPanel*> (getChildComponent (i)) != nullptr) { card->toFront (false);  return; }
    }

    // ---- pages ----
    void showPage (int i)
    {
        page = i;
        pages.choose (i);
        proc.apvts.state.setProperty ("page", i, nullptr);
        std::vector<Component*>* all[] = { &easy, &matrixPage, &opPage, &envPage, &modPage, &arpPage, &fxPage, &voicePage };
        for (int k = 0; k < 8; ++k) for (auto* c : *all[k]) c->setVisible (k == i);
        for (int k = 0; k < numOps; ++k) for (auto* c : opSets[(size_t) k]) c->setVisible (i == 2 && k == op);
        for (int k = 0; k < numEnvs; ++k) for (auto* c : envSets[(size_t) k]) c->setVisible (i == 3 && k == env);
        if (i == 6) refreshFx (true);
        resized();
        repaint();
    }
    void selectOp (int k)                                  { op = k;  opTabs.choose (k);  keyCurve.setOp (k);  showPageKeepSelections(); }
    void selectEnv (int e)                                 { env = e;  envTabs.choose (e);  envView.setEnv (e);  showPageKeepSelections(); }
    void showPageKeepSelections()
    {
        for (int k = 0; k < numOps; ++k) for (auto* c : opSets[(size_t) k]) c->setVisible (page == 2 && k == op);
        for (int k = 0; k < numEnvs; ++k) for (auto* c : envSets[(size_t) k]) c->setVisible (page == 3 && k == env);
        resized();
        repaint();
    }

    void tick()
    {
        outBar.set (proc.outputLevel());
        const int v = proc.activeVoices();
        voices.setText (String (v) + (v == 1 ? " voice" : " voices"));
        preset.setText (proc.getCurrentPresetName() + (proc.isModified() ? " *" : ""));
        if (page == 1) matrix.repaint();
        if (page == 0) morph.repaint();
        if (page == 5)
        {
            const int s = proc.arpStep();
            if (s != shownStep) { shownStep = s;  repaint(); }
            const int count = roundToInt (paramValue (proc.apvts, "arp_steps"));   // the steps past the count are dimmed
            for (int i = 0; i < arpSteps; ++i)
                for (Component* c : std::initializer_list<Component*> { steps[(size_t) i].on, steps[(size_t) i].vel, steps[(size_t) i].tr, steps[(size_t) i].tie })
                    c->setAlpha (i < count ? 1.0f : 0.35f);
        }
        if (page == 6) refreshFx (false);
        if (page == 0) output.refresh();
        if (page == 2) keyCurve.repaint();
        if (page == 3 && proc.modMap.isPicking()) envView.placeSpots();    // MAP: the points to drop on follow the envelope
        if (const int cc = proc.takeLearnt(); cc >= 0)
            if (const int index = proc.paramForCc (cc); index >= 0) say ("MIDI: CC " + String (cc) + " now moves " + paramDefs()[(size_t) index].name);
    }

    // ---- MIDI learn: right-click a knob or a slider ----
    String learnIdFor (Component* c) const
    {
        for (; c != nullptr && c != this; c = c->getParentComponent())
        {
            if (auto* k = dynamic_cast<Knob*> (c)) return paramIndex (k->paramId()) >= 0 ? k->paramId() : String();
            if (auto it = learnIds.find (c); it != learnIds.end()) return it->second;
        }
        return {};
    }
    void learnMenu (const String& id)
    {
        const int index = paramIndex (id);
        if (index < 0) return;
        const int cc = proc.ccForParam (index);
        const bool waiting = proc.midiLearnTarget() == index;
        PopupMenu m;
        m.addSectionHeader (paramDefs()[(size_t) index].name + (cc >= 0 ? "  (CC " + String (cc) + ")" : String()));
        m.addItem (1, waiting ? "Stop waiting for a controller" : "MIDI Learn");
        m.addItem (2, cc >= 0 ? "Forget MIDI (CC " + String (cc) + ")" : "Forget MIDI", cc >= 0);
        m.showMenuAsync (PopupMenu::Options(), [this, id] (int r) { learnChoice (id, r); });
    }
    void learnChoice (const String& id, int choice)       // 1: learn (or stop waiting), 2: forget
    {
        const int index = paramIndex (id);
        if (index < 0) return;
        const auto& name = paramDefs()[(size_t) index].name;
        if (choice == 1 && proc.midiLearnTarget() == index) { proc.startMidiLearn (-1);  say ("MIDI learn stopped"); }
        else if (choice == 1)
        {
            proc.modMap.startLearn (-1);                       // (the MAP panel, if it is open and has this knob picked, stops waiting: one controller, one mapping)
            proc.startMidiLearn (index);
            say ("MIDI learn: move a controller (a knob or fader on your keyboard) for " + name);
        }
        else if (choice == 2) { proc.forgetMidi (index);  say (name + " no longer follows MIDI"); }
    }
    struct LearnClicks final : public MouseListener
    {
        explicit LearnClicks (Content& c) : owner (c) {}
        void mouseDown (const MouseEvent& e) override
        {
            if (! e.mods.isPopupMenu()) return;
            const auto id = owner.learnIdFor (e.originalComponent);
            if (id.isEmpty()) return;
            restoreId = id;  restoreValue = paramValue (owner.proc.apvts, id);   // the slider took the right-click as the start of a drag
            owner.learnMenu (id);
        }
        void mouseUp (const MouseEvent& e) override
        {
            if (! e.mods.isPopupMenu() || restoreId.isEmpty()) return;
            if (std::abs (paramValue (owner.proc.apvts, restoreId) - restoreValue) > 1.0e-6f) setParamValue (owner.proc.apvts, restoreId, restoreValue);
            restoreId = {};
        }
        Content& owner;
        String restoreId;
        float restoreValue = 0.0f;
    };

    // ---- chance ----
    void mutate()
    {
        proc.mutate ((float) mutateAmount.getValue(), ++randomCount * 104729 + (int64) Time::getMillisecondCounter());
        say ("Mutated by " + String (roundToInt (mutateAmount.getValue() * 100.0)) + " %");
    }
    void randomiseSection (int i)
    {
        proc.randomiseSection (i, ++randomCount * 7919 + (int64) Time::getMillisecondCounter());
        say ("New by chance: " + NjProcessor::sectionNames()[i].toLowerCase());
    }
    bool outputHasData() const                             { return output.hasData(); }
    void setMutateAmount (float a)                         { mutateAmount.setValue (a, sendNotificationSync); }
    bool offersMidiLearn (const String& id)
    {
        std::function<bool (Component&)> walk = [&] (Component& c)
        {
            if (&c != this && learnIdFor (&c) == id) return true;
            for (auto* child : c.getChildren()) if (walk (*child)) return true;
            return false;
        };
        return walk (*this);
    }

    void random()                                          { proc.randomise (++randomCount * 7919 + (int64) Time::getMillisecondCounter()); }
    String presetText() const                              { return preset.getText(); }
    String messageText() const                             { return lastMessage; }
    void say (const String& t)                             { lastMessage = t;  message.setText (t); }
    int shown() const                                      { return page; }

    void importDx7 (const File& f)
    {
        const auto err = proc.importDx7 (f);
        if (err.isNotEmpty()) say (err);
        else say ("DX7: " + String ((int) proc.getDx7Bank().size()) + " voices from " + f.getFileName() + ": pick them from the DX7 menu");
    }

    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        sleek::window (g, getLocalBounds().toFloat(), pal.accent, pal.bgTop, pal.bgBottom);
        sleek::grain (g, getLocalBounds().toFloat(), grainTile, 0.3f);
        sleek::card (g, body.toFloat());
        g.setFont (spaced (11.0f, 0.2f));
        auto label = [&] (Rectangle<int> r, const String& t) { g.setColour (pal.label.withAlpha (0.65f));  g.drawText (t, r.withHeight (14), Justification::centredLeft); };
        if (page == 0)
        {
            label (easyArea.translated (0, -2), "THE EASY PAGE" + dot() + "EVERY OPERATOR AT ONCE");
            label (morphArea.translated (0, -2), "MORPH" + dot() + "FOUR SOUNDS, ONE PAD");
            label (chanceArea.translated (0, -2), "CHANCE" + dot() + "MUTATE " + String (roundToInt (mutateAmount.getValue() * 100.0)) + " %" + dot() + "OR MAKE ONE SECTION AGAIN");
        }
        if (page == 2)
        {
            const String what = op < numFm ? "AN FM OPERATOR: A SINE (OR ANOTHER WAVE) THAT THE OTHERS CAN PUSH AROUND"
                                           : op == opX ? "X: SATURATES WHATEVER THE MATRIX SENDS IT, AND MAKES NOISE" : "Z: TWO FILTERS FOR WHATEVER THE MATRIX SENDS IT";
            label (opInfo, String ("OPERATOR ") + opName (op) + dot() + what);
        }
        if (page == 4)
        {
            label (lfoArea.translated (0, -2), "LFOS");
            label (slotArea.translated (0, -2), "MODULATION" + dot() + "SOURCE, DESTINATION, AMOUNT");
        }
        if (page == 5)
        {
            label (stepArea.translated (0, -18), "THE PATTERN" + dot() + "ON, VELOCITY, TRANSPOSE, TIE");
            if (shownStep >= 0 && shownStep < arpSteps)
            {
                const auto r = steps[(size_t) shownStep].on->getBounds().expanded (3).toFloat();
                g.setColour (pal.accent);
                g.drawRoundedRectangle (r, 6.0f, 2.0f);
            }
        }
        if (page == 6)
            for (int f = 0; f < numFx; ++f)
            {
                g.setColour (Colours::black.withAlpha (0.3f));
                g.fillRoundedRectangle (fxRows[(size_t) f].toFloat(), 10.0f);
                g.setColour (pal.label.withAlpha (0.6f));
                g.drawText ("EFFECT " + String (f + 1), fxRows[(size_t) f].reduced (12, 6).withHeight (28), Justification::centredLeft);
            }
    }

    void resized() override
    {
        const int w = getWidth();
        int x = 16;
        auto place = [&x] (Component& c, int width, int y = 12, int h = 36) { c.setBounds (x, y, width, h);  x += width + 8; };
        place (title, 190);
        place (preset, 320);
        place (saveButton, 64);
        place (dice, 38);
        place (dxButton, 64);
        outBar.setBounds (w - 12 - 10, 10, 10, 40);
        voices.setBounds (w - 30 - 100, 12, 100, 36);
        mapButton.setBounds (voices.getX() - 8 - 52, 16, 52, 28);
        loudness.setBounds (x, 16, mapButton.getX() - 6 - x, 28);
        message.setBounds (16, 54, w - 32, 18);
        pages.setBounds (16, 76, w - 32, 32);
        keys.setBounds (12, baseHeight - 12 - 70, w - 24, 70);
        keys.setKeyWidth ((float) keys.getWidth() / 49.0f);       // 84 keys (C1 to C8) fill the width: 49 white keys
        body = { 12, 116, w - 24, keys.getY() - 8 - 116 };
        auto b = body.reduced (20, 18);

        // EASY: macros on the left, the morph pad on the right
        easyArea = b.removeFromLeft (b.getWidth() * 55 / 100).withTrimmedTop (16);
        b.removeFromLeft (24);
        morphArea = b.withTrimmedTop (16);
        {
            auto r = easyArea;
            const int kw = r.getWidth() / 4, kh = 112;
            for (int i = 0; i < 9; ++i)
            {
                auto cell = i < 8 ? Rectangle<int> (r.getX() + (i % 4) * kw, r.getY() + (i / 4) * kh, kw, kh) : Rectangle<int> (r.getX(), r.getY() + 2 * kh + 6, kw, kh);
                easy[(size_t) i]->setBounds (cell.reduced (14, 6));
            }
            // the scope / spectrum beside the volume knob, and chance under them
            chanceArea = r.withTop (r.getBottom() - 88);
            output.setBounds (Rectangle<int> (r.getX() + kw, r.getY() + 2 * kh + 8, r.getWidth() - kw, chanceArea.getY() - 22 - (r.getY() + 2 * kh + 8)).reduced (8, 0));
            auto ch = chanceArea.withTrimmedTop (18);
            auto row1 = ch.removeFromTop (32);
            mutateButton.setBounds (row1.removeFromLeft (110));
            row1.removeFromLeft (10);
            mutateAmount.setBounds (row1.removeFromLeft (jmin (240, row1.getWidth())));
            ch.removeFromTop (6);
            const int ns = sectionButtons.size(), sw = (ch.getWidth() - 4 * (ns - 1)) / ns;
            for (int i = 0; i < ns; ++i) sectionButtons[i]->setBounds (ch.getX() + i * (sw + 4), ch.getY(), i == ns - 1 ? ch.getRight() - (ch.getX() + i * (sw + 4)) : sw, 32);
            auto m = morphArea;
            auto buttons = m.removeFromBottom (34);
            morphOn->setBounds (buttons.removeFromLeft (120));
            buttons.removeFromLeft (8);
            const int bw = (buttons.getWidth() - 5 * 6) / 5;
            for (int c = 0; c < 4; ++c) { corners[c]->setBounds (buttons.removeFromLeft (bw));  buttons.removeFromLeft (6); }
            clearCorners.setBounds (buttons);
            m.removeFromBottom (10);
            m.removeFromTop (20);                                   // room for the label above the pad
            const int side = jmin (m.getWidth(), m.getHeight());
            morph.setBounds (m.withSizeKeepingCentre (side, side));
        }
        // MATRIX
        {
            auto r = body.reduced (20, 18);
            auto right = r.removeFromRight (190);
            matrix.setBounds (r.withSizeKeepingCentre (jmin (r.getWidth(), r.getHeight() * 9 / 8 + 60), r.getHeight()));
            algoButton.setBounds (right.removeFromTop (36));
            right.removeFromTop (8);
            clearMatrix.setBounds (right.removeFromTop (36));
            right.removeFromTop (20);
            const int bh = jmin (36, (right.getHeight() - 7 * 6) / 8);
            for (int k = 0; k < numOps; ++k) { opOn[(size_t) k]->setBounds (right.removeFromTop (bh));  right.removeFromTop (6); }
        }
        // OPERATORS
        {
            auto r = body.reduced (20, 18);
            opTabs.setBounds (r.removeFromTop (34));
            r.removeFromTop (8);
            opInfo = r.removeFromTop (18);
            r.removeFromTop (10);
            for (int k = 0; k < numOps; ++k)
            {
                auto& set = opSets[(size_t) k];
                const int cols = 6, kw = r.getWidth() / cols, kh = jmin (130, r.getHeight() / 3);
                int slot = 0;
                for (auto* c : set)
                {
                    if (dynamic_cast<ParamButton*> (c) != nullptr) continue;
                    const auto cell = Rectangle<int> (r.getX() + (slot % cols) * kw, r.getY() + (slot / cols) * kh, kw, kh);
                    c->setBounds (dynamic_cast<Choice*> (c) != nullptr ? cell.withSizeKeepingCentre (kw - 20, 54) : cell.reduced (16, 6));
                    ++slot;
                }
                int bx = r.getX();
                for (auto* c : set)
                    if (dynamic_cast<ParamButton*> (c) != nullptr) { c->setBounds (bx + 16, r.getBottom() - 40, 130, 36);  bx += 146; }
            }
            // the key curve: right of the buttons, under the knobs
            const int kh = jmin (130, r.getHeight() / 3);
            keyCurve.setBounds (Rectangle<int> (r.getX() + r.getWidth() / 3, r.getY() + 2 * kh + 6, r.getWidth() * 2 / 3 - 16, r.getHeight() - 2 * kh - 6));
        }
        // ENVELOPES
        {
            auto r = body.reduced (20, 18);
            envTabs.setBounds (r.removeFromTop (34));
            r.removeFromTop (12);
            auto side = r.removeFromRight (130);
            envView.setBounds (r);
            for (int e = 0; e < numEnvs; ++e)
            {
                auto s = side;
                const int kh = jmin (130, (side.getHeight() - 44) / 4);  // the same size for every knob, and room for the sync switch
                for (auto* c : envSets[(size_t) e])
                    c->setBounds (dynamic_cast<ParamButton*> (c) != nullptr ? s.removeFromTop (44).reduced (6, 5) : s.removeFromTop (kh).reduced (10, 4));
            }
        }
        // MOD
        {
            auto r = body.reduced (20, 18).withTrimmedTop (14);
            lfoArea = r.removeFromLeft (r.getWidth() * 42 / 100);
            r.removeFromLeft (20);
            slotArea = r;
            auto l = lfoArea.withTrimmedTop (16);
            const int half = l.getHeight() / 2;
            for (int k = 0; k < numLfos; ++k)
            {
                auto box = Rectangle<int> (l.getX(), l.getY() + k * half, l.getWidth(), half - 10);
                auto top = box.removeFromTop (54);
                modPage[(size_t) (k * 7 + 0)]->setBounds (top.removeFromLeft (box.getWidth() / 2 - 6));
                top.removeFromLeft (12);
                modPage[(size_t) (k * 7 + 3)]->setBounds (top);
                auto row = box.reduced (0, 4);
                const int kw = row.getWidth() / 4;
                modPage[(size_t) (k * 7 + 1)]->setBounds (row.removeFromLeft (kw).reduced (8, 0));
                modPage[(size_t) (k * 7 + 4)]->setBounds (row.removeFromLeft (kw).reduced (8, 0));
                modPage[(size_t) (k * 7 + 5)]->setBounds (row.removeFromLeft (kw).reduced (8, 0));
                auto btns = row.reduced (4, 0);
                modPage[(size_t) (k * 7 + 2)]->setBounds (btns.removeFromTop (btns.getHeight() / 2).withSizeKeepingCentre (btns.getWidth(), 32));
                modPage[(size_t) (k * 7 + 6)]->setBounds (btns.withSizeKeepingCentre (btns.getWidth(), 32));
            }
            auto s = slotArea.withTrimmedTop (18);
            const int rh = s.getHeight() / numModSlots;
            for (int m = 0; m < numModSlots; ++m)
            {
                auto row = Rectangle<int> (s.getX(), s.getY() + m * rh, s.getWidth(), rh).reduced (0, 2);
                const size_t base = (size_t) (numLfos * 7 + m * 3);
                modPage[base]->setBounds (row.removeFromLeft (row.getWidth() * 34 / 100));
                row.removeFromLeft (8);
                modPage[base + 1]->setBounds (row.removeFromLeft (row.getWidth() * 55 / 100));
                row.removeFromLeft (8);
                modPage[base + 2]->setBounds (row);
            }
        }
        // ARP
        {
            auto r = body.reduced (20, 18);
            auto top = r.removeFromTop (120);
            arpPage[0]->setBounds (top.getX(), top.getY() + 6, 120, 36);
            arpPage[1]->setBounds (top.getX(), top.getY() + 50, 120, 36);
            auto t = top.withTrimmedLeft (140);
            arpPage[2]->setBounds (t.removeFromLeft (180).withSizeKeepingCentre (180, 54));
            t.removeFromLeft (12);
            arpPage[3]->setBounds (t.removeFromLeft (150).withSizeKeepingCentre (150, 54));
            t.removeFromLeft (12);
            for (int i = 4; i < 8; ++i) arpPage[(size_t) i]->setBounds (t.removeFromLeft (110).reduced (8, 0));
            r.removeFromTop (24);
            stepArea = r;
            const int perRow = arpSteps / 2, cw = r.getWidth() / perRow, rh = r.getHeight() / 2;   // two rows of sixteen
            for (int i = 0; i < arpSteps; ++i)
            {
                auto col = Rectangle<int> (r.getX() + (i % perRow) * cw, r.getY() + (i / perRow) * rh, cw, rh - 10).reduced (4, 0);
                steps[(size_t) i].on->setBounds (col.removeFromTop (26));
                col.removeFromTop (4);
                steps[(size_t) i].tie->setBounds (col.removeFromBottom (22));
                col.removeFromBottom (2);
                steps[(size_t) i].tr->setBounds (col.removeFromBottom (46));
                steps[(size_t) i].vel->setBounds (col.reduced (cw / 4 - 2, 0));
            }
        }
        // EFFECTS
        {
            auto r = body.reduced (20, 18);
            fxPage[0]->setBounds (r.removeFromTop (34).removeFromLeft (160));
            r.removeFromTop (8);
            const int rows = numFx / 2, rh = r.getHeight() / rows, cw = (r.getWidth() - 12) / 2;   // two columns of four, in the order they play
            for (int f = 0; f < numFx; ++f)
            {
                auto row = Rectangle<int> (r.getX() + (f / rows) * (cw + 12), r.getY() + (f % rows) * rh, cw, rh).reduced (0, 3);
                fxRows[(size_t) f] = row;
                auto in = row.reduced (12, 6);
                auto& s = fx[(size_t) f];
                auto top = in.removeFromTop (28);
                top.removeFromLeft (76);                                 // the slot's name
                s.type->setBounds (top.removeFromLeft (200));
                top.removeFromLeft (8);
                s.on->setBounds (top.removeFromLeft (56));
                in.removeFromTop (4);
                const int kw = in.getWidth() / (lyre::numKnobs + 1);
                s.mix->setBounds (in.removeFromLeft (kw).reduced (4, 0));
                for (int k = 0; k < lyre::numKnobs; ++k) s.knob[(size_t) k]->setBounds (in.removeFromLeft (kw).reduced (4, 0));
            }
        }
        // VOICE
        {
            auto r = body.reduced (20, 18).withTrimmedTop (10);
            auto top = r.removeFromTop (54);
            voicePage[0]->setBounds (top.removeFromLeft (220));
            top.removeFromLeft (20);
            voicePage.back()->setBounds (top.removeFromLeft (220));                 // the wind controller switch
            r.removeFromTop (16);
            const int kw = r.getWidth() / 6, kh = jmin (130, r.getHeight() / 2);
            for (size_t i = 1; i + 1 < voicePage.size(); ++i)
                voicePage[i]->setBounds (Rectangle<int> (r.getX() + (int) ((i - 1) % 6) * kw, r.getY() + (int) ((i - 1) / 6) * kh, kw, kh).reduced (16, 6));
        }
    }

    int countControls() const
    {
        int n = 0;
        std::function<void (const Component&)> walk = [&] (const Component& c)
        {
            if (c.isVisible() && (dynamic_cast<const Slider*> (&c) != nullptr || dynamic_cast<const Button*> (&c) != nullptr || dynamic_cast<const ComboBox*> (&c) != nullptr)) ++n;
            for (auto* child : c.getChildren()) if (child->isVisible()) walk (*child);
        };
        walk (*this);
        return n;
    }

private:
    template <typename T> T* own (std::unique_ptr<T> c)
    {
        T* raw = c.get();
        addChildComponent (*raw);
        owned.push_back (std::move (c));
        return raw;
    }
    template <typename T> T& add (std::vector<Component*>& page_, std::unique_ptr<T> c)
    {
        T* raw = own (std::move (c));
        page_.push_back (raw);
        return *raw;
    }
    int fxType (int f) const                               { return jlimit (0, lyre::numTypes - 1, roundToInt (paramValue (proc.apvts, "fx" + String (f + 1) + "_type"))); }
    void refreshFx (bool force)
    {
        for (int f = 0; f < numFx; ++f)
        {
            const int t = fxType (f);
            auto& s = fx[(size_t) f];
            if (! force && t == s.shown) continue;
            s.shown = t;
            const auto& info = lyre::unitInfo (t);
            s.type->setButtonText (t == lyre::tEmpty ? String ("+  add an effect") : String (info.name));
            const bool full = t != lyre::tEmpty && page == 6;
            s.on->setVisible (full);  s.mix->setVisible (full);
            for (int k = 0; k < lyre::numKnobs; ++k)
            {
                s.knob[(size_t) k]->setLabel (String (info.k[k].name).toLowerCase());
                s.knob[(size_t) k]->setVisible (full && info.k[k].kind != lyre::Kind::none);
            }
        }
    }
    void fxTypeMenu (int f)
    {
        fxMenu (fxType (f)).showMenuAsync (PopupMenu::Options().withTargetComponent (*fx[(size_t) f].type), [this, f] (int r)
        {
            if (r <= 0) return;
            const int t = r - 1;
            const String p = "fx" + String (f + 1);
            setParamValue (proc.apvts, p + "_type", (float) t);
            setParamValue (proc.apvts, p + "_on", 1.0f);
            const auto& info = lyre::unitInfo (t);
            for (int k = 0; k < lyre::numKnobs; ++k)
                setParamValue (proc.apvts, fxKnobId (f, k), info.k[k].kind == lyre::Kind::none ? 0.5f : lyre::knobNorm (info.k[k], info.k[k].def));
            refreshFx (true);
        });
    }
    void algoMenu()
    {
        PopupMenu m;
        for (int a = 1; a <= 32; ++a)
        {
            const auto alg = dxAlgorithm (a);
            String carriers;
            for (int i = 0; i < numFm; ++i) if (isCarrier (alg, i)) carriers << opName (i);
            m.addItem (a, "Algorithm " + String (a) + "   (carriers " + carriers + ")");
        }
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (algoButton), [this] (int r)
        {
            if (r <= 0) return;
            ValueList v;
            addAlgorithm (v, r, 0.45f, 0.7f, 0.2f);
            for (auto& [id, value] : v) setOneOfMany (id, value);
            say ("The matrix is now DX7 algorithm " + String (r));
            matrix.repaint();
        });
    }
    void dxMenu()
    {
        const auto& bank = proc.getDx7Bank();
        if (bank.empty()) { openDx7();  return; }
        PopupMenu m;
        m.addItem (1, "Open a .syx file...");
        m.addSeparator();
        for (int i = 0; i < (int) bank.size(); ++i) m.addItem (100 + i, String (i + 1) + "  " + bank[(size_t) i].name, true, proc.getCurrentPresetName() == bank[(size_t) i].name);
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (dxButton), [this] (int r)
        {
            if (r == 1) openDx7();
            else if (r >= 100) proc.loadDx7Voice (r - 100);
        });
    }
    void openDx7()
    {
        chooser = std::make_unique<FileChooser> ("Open a DX7 patch file", File(), "*.syx;*.SYX");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (f.existsAsFile()) importDx7 (f);
        });
    }
    void presetMenu()
    {
        PopupMenu m, user;
        m.addItem (1, "Init", true, proc.getCurrentPresetName() == "Init");
        const auto& fp = proc.getFactoryPresets();
        StringArray cats;
        for (const auto& f : fp) cats.addIfNotAlreadyThere (f.category);
        for (const auto& c : cats)
        {
            PopupMenu group;
            for (int i = 0; i < (int) fp.size(); ++i)
                if (fp[(size_t) i].category == c) group.addItem (100 + i, fp[(size_t) i].name, true, proc.getCurrentPresetName() == fp[(size_t) i].name);
            m.addSubMenu (c, group);
        }
        const auto names = proc.getUserPresetNames();
        for (int i = 0; i < names.size(); ++i) user.addItem (10000 + i, names[i], true, proc.getCurrentPresetName() == names[i]);
        if (names.isEmpty()) user.addItem (-1, "(none saved yet)", false);
        m.addSeparator();
        m.addSubMenu ("Your presets", user);
        m.addItem (2, "Save as...");
        m.addItem (3, "Delete \"" + proc.getCurrentPresetName() + "\"", names.contains (proc.getCurrentPresetName()));
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (preset), [this, names] (int r)
        {
            if (r == 1) proc.initPatch();
            else if (r == 2) askToSave();
            else if (r == 3) proc.deleteUserPreset (proc.getCurrentPresetName());
            else if (r >= 10000) proc.loadUserPreset (names[r - 10000]);
            else if (r >= 100) proc.loadFactoryPreset (r - 100);
        });
    }
    void askToSave()
    {
        auto* w = new AlertWindow ("Save preset", "Name your sound:", MessageBoxIconType::NoIcon, this);
        w->addTextEditor ("name", proc.getCurrentPresetName() == "Init" ? String ("My Sound") : proc.getCurrentPresetName());
        w->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
        w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
        w->enterModalState (true, ModalCallbackFunction::create ([this, w] (int r)
        {
            if (r == 1)
            {
                const auto res = proc.saveUserPreset (w->getTextEditorContents ("name"));
                if (res.failed()) proc.loudness.log.showError ("Nightjar", res.getErrorMessage());
            }
        }), true);
    }

    bool closing = false;                                       // the window is being taken down: the pills are no longer asked anything
    NjEditor& editor;
    NjProcessor& proc;
    Image grainTile;
    Title title { "NIGHTJAR", 25.0f }, voices { "0 voices", 13.0f, Justification::centredRight }, message { "", 12.0f };
    Stepper preset;
    SignButton dice { SignButton::die };
    TextButton saveButton, dxButton, algoButton, clearMatrix, clearCorners;
    LevelBar outBar;
    Tabs pages, opTabs, envTabs;
    MatrixView matrix;
    EnvView envView;
    MorphPad morph;
    KeyCurveView keyCurve;
    OutputView output;
    TextButton mutateButton;
    Slider mutateAmount;
    OwnedArray<TextButton> sectionButtons;
    std::map<const Component*, String> learnIds;               // sliders that are not Knobs, and their parameters
    LearnClicks learnClicks { *this };
    MidiKeyboardComponent keys;
    std::unique_ptr<ParamButton> morphOn;
    OwnedArray<TextButton> corners;
    std::vector<std::unique_ptr<ParamButton>> opOn;
    std::vector<std::unique_ptr<Component>> owned;
    std::vector<Component*> easy, matrixPage, opPage, envPage, modPage, arpPage, fxPage, voicePage;
    std::array<std::vector<Component*>, numOps> opSets;
    std::array<std::vector<Component*>, numEnvs> envSets;
    struct StepColumn { ParamButton* on = nullptr;  LineSlider* vel = nullptr;  Knob* tr = nullptr;  ParamButton* tie = nullptr; };
    std::array<StepColumn, arpSteps> steps;
    struct FxSlot { std::unique_ptr<TextButton> type;  ParamButton* on = nullptr;  Knob* mix = nullptr;  std::array<Knob*, lyre::numKnobs> knob {};  int shown = -2; };
    std::array<FxSlot, numFx> fx;
    std::array<Rectangle<int>, numFx> fxRows;
    Rectangle<int> body, easyArea, morphArea, chanceArea, opInfo, lfoArea, slotArea, stepArea;
    std::unique_ptr<FileChooser> chooser;
    String lastMessage;
    int page = 0, op = 0, env = 0, shownStep = -1;
    int64 randomCount = 0;
    skweepy::ui::LoudnessButton loudness;
    skweepy::ui::MapButton mapButton;
};

// =================================================================================================================================
StringArray NjEditor::pageNames()                      { return { "EASY", "MATRIX", "OPERATORS", "ENVELOPES", "MOD", "ARP", "EFFECTS", "VOICE" }; }

NjEditor::NjEditor (NjProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&look);
    content = std::make_unique<Content> (*this, p);
    addAndMakeVisible (*content);
    tips = std::make_unique<TooltipWindow> (this, 700);
    setResizable (true, true);
    setResizeLimits (baseWidth * 6 / 10, baseHeight * 6 / 10, baseWidth * 2, baseHeight * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) baseWidth / baseHeight);
    setSize (baseWidth, baseHeight);
    proc.getPresetBroadcaster().addChangeListener (this);
    startTimerHz (30);
}

NjEditor::~NjEditor()
{
    stopTimer();
    proc.getPresetBroadcaster().removeChangeListener (this);
    tips.reset();
    content.reset();
    setLookAndFeel (nullptr);
}

void NjEditor::paint (Graphics& g)        { g.fillAll (look.pal.bgBottom); }
void NjEditor::resized()
{
    const float s = (float) getWidth() / (float) baseWidth;
    content->setTransform (AffineTransform::scale (s));
    content->setBounds (0, 0, baseWidth, baseHeight);
}

bool NjEditor::isInterestedInFileDrag (const StringArray& files)
{
    for (auto& f : files) if (f.endsWithIgnoreCase (".syx")) return true;
    return false;
}
void NjEditor::filesDropped (const StringArray& files, int, int)
{
    for (auto& f : files) if (f.endsWithIgnoreCase (".syx")) { content->importDx7 (File (f));  return; }
}

void NjEditor::showPage (int page)                     { content->showPage (jlimit (0, pageNames().size() - 1, page)); }
int NjEditor::shownPage() const                        { return content->shown(); }
void NjEditor::selectOperator (int op)                 { content->selectOp (jlimit (0, numOps - 1, op)); }
void NjEditor::selectEnvelope (int env)                { content->selectEnv (jlimit (0, numEnvs - 1, env)); }
void NjEditor::clickRandom()                           { content->random();  content->tick(); }
String NjEditor::shownPresetName() const               { return content->presetText(); }
String NjEditor::shownMessage() const                  { return content->messageText(); }
int NjEditor::countControls() const                    { return content->countControls(); }
void NjEditor::refreshForTests()                       { content->tick(); }
void NjEditor::clickMutate (float amount)              { content->setMutateAmount (amount);  content->mutate(); }
void NjEditor::clickSection (int section)              { content->randomiseSection (jlimit (0, NjProcessor::numSections - 1, section)); }
bool NjEditor::offersMidiLearn (const String& id)      { return content->offersMidiLearn (id); }
void NjEditor::chooseFromLearnMenu (const String& id, int choice)   { content->learnChoice (id, choice); }
bool NjEditor::outputViewHasData() const               { return content->outputHasData(); }
void NjEditor::timerCallback()                         { content->tick(); }
void NjEditor::changeListenerCallback (ChangeBroadcaster*)   { content->tick();  content->repaint(); }

} // namespace skweepy::nj
