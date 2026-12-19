// Magpipes: the modulator cards of the lower editor, and the trackers' cards.
// A modulator tab of the strip shows a group of three cards side by side: the amp envelope with Mod 1 and Mod 2, then Mod 3 to 5,
// then Mod 6 to 8. Each card is drawn for its kind. An envelope (or an exciter) shows two rows of knobs, its trigger switches and
// its curve, whose points can be dragged. An LFO shows its rate and timing at the left, its shape and a live trace of what it
// puts out in the middle, and its level and polarity at the right.
// While the MAP panel is open, a card shows every control of its modulator in a small grid, the other kind's too, so a source can
// be dropped on any of them.
// A control is made only when its parameter exists: the card fills in as the engine gains parameters.
// A tracker tab shows the four trackers, each with its input and a curve of five points that can be dragged.
#pragma once

#include "StarUiBase.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>

namespace skweepy::star::gui
{

// ---- an envelope's curve, with points to drag ------------------------------------------------------------------------------------------
// The time axis is a square root, so short and long stages are both readable. Each point moves the stage that ends there: the
// first the delay, the peak the attack (and the peak level, when the engine has one), the next the hold, the sustain point the decay
// and the sustain level, the last the release. While a point is held the scale stays as it was, so the point follows the mouse.
class EnvCurve final : public Component
{
public:
    enum PointId { ptDelay = 0, ptPeak, ptHold, ptSustain, ptHold2, ptRelease, numPoints };

    EnvCurve (StarProcessor& p, int modIndex) : proc (p), k (modIndex)   { setMouseCursor (MouseCursor::CrosshairCursor); }
    ~EnvCurve() override                                   { letGo(); }
    Colour colour = hue::envelope();

    // the parameter id of one of the envelope's settings
    String idOf (const char* what) const                   { return k < 0 ? pid::amp (what) : pid::mod (k, what); }
    bool has (const char* what) const                      { return proc.apvts.getParameter (idOf (what)) != nullptr; }
    bool exciter() const                                   { return k >= 0 && whole (proc.apvts, pid::mod (k, "type")) == mtExciter; }

    // where a point lies now, in this component (nothing: that point is not there)
    std::optional<Point<float>> pointAt (int which) const
    {
        const auto s = shape();
        if (! isPositiveAndBelow (which, (int) numPoints) || ! s.live[(size_t) which]) return {};
        return s.at[(size_t) which];
    }
    // what the mouse does, also used by the check tool: take hold of a point, move it, let go
    bool grab (int which)
    {
        letGo();
        const auto s = shape();
        if (! isPositiveAndBelow (which, (int) numPoints) || ! s.live[(size_t) which]) return false;
        held = which;
        heldScale = s.sx;
        heldStart = s.start[(size_t) which];
        for (auto* prm : { timeParam (which), levelParam (which) })
            if (prm != nullptr) prm->beginChangeGesture();
        repaint();
        return true;
    }
    void dragTo (Point<float> to)
    {
        if (held < 0) return;
        const auto area = plot();
        if (auto* prm = timeParam (held))
        {
            const float len = jmax (0.0f, (to.x - heldStart) / jmax (1.0e-4f, heldScale));
            const bool soft = held == ptDelay || held == ptHold || held == ptHold2;
            const float ms = soft ? len * len : (len < 2.0f ? 0.0f : (len - 2.0f) * (len - 2.0f));
            prm->setValueNotifyingHost (prm->convertTo0to1 (ms));
        }
        if (auto* prm = levelParam (held))                 // the peak and the sustain are levels on the same scale
            prm->setValueNotifyingHost (prm->convertTo0to1 (jlimit (0.0f, 1.0f, (area.getBottom() - to.y) / jmax (1.0f, area.getHeight()))));
        repaint();
    }
    void letGo()
    {
        if (held < 0) return;
        for (auto* prm : { timeParam (held), levelParam (held) })
            if (prm != nullptr) prm->endChangeGesture();
        held = -1;
        repaint();
    }
    Rectangle<float> plot() const                          { return getLocalBounds().toFloat().reduced (14.0f, 10.0f).withTrimmedTop (14.0f); }

    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        const auto r = getLocalBounds().toFloat();
        drawScreen (g, pal, r, 8.0f);
        const auto area = plot();
        const auto s = shape();
        g.setColour (pal.displayGrid);
        for (int i = 1; i < 4; ++i) g.drawHorizontalLine (roundToInt (area.getY() + area.getHeight() * (float) i / 4.0f), area.getX(), area.getRight());
        for (int i = 0; i < (int) numPoints; ++i)
            if (s.live[(size_t) i]) g.drawVerticalLine (roundToInt (s.at[(size_t) i].x), area.getY(), area.getBottom());

        Graphics::ScopedSaveState keep (g);
        g.reduceClipRegion (r.reduced (2.0f).toNearestInt());          // a point held far out drags the curve past the edge for a moment
        Path fill (s.line);
        fill.lineTo (s.end.x, area.getBottom());
        fill.lineTo (area.getX(), area.getBottom());
        fill.closeSubPath();
        g.setGradientFill (ColourGradient (colour.withAlpha (0.34f), 0.0f, area.getY(), colour.withAlpha (0.03f), 0.0f, area.getBottom(), false));
        g.fillPath (fill);
        sleek::glowStroke (g, s.line, colour, 1.7f);

        // the points: the one under the mouse or held is lit white
        g.setColour (colour.withAlpha (0.8f));
        g.fillEllipse (Rectangle<float> (6.0f, 6.0f).withCentre ({ area.getX(), area.getBottom() }));
        for (int i = 0; i < (int) numPoints; ++i)
        {
            if (! s.live[(size_t) i]) continue;
            const bool hot = i == held || (held < 0 && i == hover);
            const auto c = s.at[(size_t) i];
            g.setColour (Colours::black.withAlpha (0.6f));
            g.fillEllipse (Rectangle<float> (12.0f, 12.0f).withCentre (c));
            g.setColour (hot ? Colours::white : colour);
            g.fillEllipse (Rectangle<float> (hot ? 9.0f : 7.5f, hot ? 9.0f : 7.5f).withCentre (c));
        }

        // where a modulator's output is now: a lamp at the right edge, while a note sounds
        if (k >= 0 && proc.getStatus().voices > 0)
        {
            const float now = jlimit (0.0f, 1.0f, std::abs (proc.getStatus().mod[(size_t) k]));
            const float y = area.getBottom() - now * area.getHeight();
            g.setColour (runningLight().withAlpha (0.3f));
            g.fillEllipse (r.getRight() - 13.0f, y - 6.0f, 12.0f, 12.0f);
            g.setColour (runningLight());
            g.fillEllipse (r.getRight() - 10.0f, y - 3.0f, 6.0f, 6.0f);
        }

        // what a point sets, while it is held or under the mouse; a word of help otherwise
        const int shown = held >= 0 ? held : hover;
        auto top = r.reduced (10.0f, 3.0f).removeFromTop (12.0f).toNearestInt();
        g.setFont (spaced (8.5f, 0.08f));
        if (shown >= 0)
        {
            String text;
            const auto part = [this, &text] (const char* what, const char* name)
            {
                if (! has (what)) return;
                text << (text.isEmpty() ? "" : "   ") << name << " " << paramText (proc.apvts, idOf (what));
            };
            if (shown == ptDelay)   part ("delay", "DELAY");
            if (shown == ptPeak)    { part ("attack", "ATTACK");  part ("peak", "PEAK"); }
            if (shown == ptHold)    part ("hold", "HOLD");
            if (shown == ptSustain) { part ("decay", "DECAY");  if (! exciter()) part ("sustain", "SUSTAIN"); }
            if (shown == ptHold2)   part ("hold2", "HOLD 2");
            if (shown == ptRelease) part ("release", "RELEASE");
            g.setColour (Colours::white.withAlpha (0.9f));
            g.drawFittedText (text, top, Justification::centredRight, 1, 0.7f);
        }
        else
        {
            g.setColour (pal.label.withMultipliedAlpha (0.45f));
            g.drawFittedText (exciter() ? "ONE SHOT: NO SUSTAIN" : "DRAG THE POINTS", top, Justification::centredRight, 1, 0.7f);
        }
        sleek::screenEdge (g, r, 8.0f, colour);
    }

    void mouseMove (const MouseEvent& e) override          { setHover (hit (e.position)); }
    void mouseExit (const MouseEvent&) override            { setHover (-1); }
    void mouseDown (const MouseEvent& e) override          { const int i = hit (e.position);  if (i >= 0) grab (i); }
    void mouseDrag (const MouseEvent& e) override          { dragTo (e.position); }
    void mouseUp (const MouseEvent&) override              { letGo(); }
    void mouseDoubleClick (const MouseEvent& e) override   // a double-click puts a point's settings back where they start
    {
        const int i = hit (e.position);
        for (auto* prm : { timeParam (i), levelParam (i) })
            if (prm != nullptr) { prm->beginChangeGesture();  prm->setValueNotifyingHost (prm->getDefaultValue());  prm->endChangeGesture(); }
        repaint();
    }

private:
    struct Shape
    {
        std::array<Point<float>, numPoints> at {};
        std::array<bool, numPoints> live {};
        std::array<float, numPoints> start {};             // where the stage that a point ends begins, on the x axis
        float sx = 1.0f;                                   // pixels per unit of the square-root time axis
        Point<float> end;
        Path line;
    };
    RangedAudioParameter* param (const char* what) const   { return dynamic_cast<RangedAudioParameter*> (proc.apvts.getParameter (idOf (what))); }
    float real (const char* what) const                    { return has (what) ? paramValue (proc.apvts, idOf (what)) : 0.0f; }
    float peakLevel() const                                { return has ("peak") ? jlimit (0.0f, 1.0f, real ("peak")) : 1.0f; }
    // the time a point sets, and the level it sets (nullptr: none)
    RangedAudioParameter* timeParam (int which) const
    {
        static const char* what[] = { "delay", "attack", "hold", "decay", "hold2", "release" };
        return isPositiveAndBelow (which, (int) numPoints) ? param (what[which]) : nullptr;
    }
    RangedAudioParameter* levelParam (int which) const
    {
        if (which == ptPeak) return param ("peak");
        if (which == ptSustain && ! exciter()) return param ("sustain");
        return nullptr;
    }
    Shape shape() const
    {
        Shape s;
        const auto area = plot();
        const auto soft = [] (float ms) { return std::sqrt (jmax (0.0f, ms)); };          // stages that may take no time at all
        const auto hard = [] (float ms) { return std::sqrt (jmax (0.0f, ms)) + 2.0f; };   // stages that always take a little room
        const float dl = soft (real ("delay")), at = hard (real ("attack")), hd = soft (real ("hold")), dc = hard (real ("decay"));
        const float plateau = 14.0f, h2 = soft (real ("hold2")), rl = hard (real ("release"));
        const float total = dl + at + hd + dc + plateau + h2 + rl;
        s.sx = held >= 0 && heldScale > 0.0f ? heldScale : area.getWidth() / jmax (1.0f, total);
        const bool ex = exciter();
        const float curve = ex ? jmin (1.0f, real ("curve") + 0.3f) : real ("curve");       // as the engine bends an exciter
        const float bendD = jmap (curve, 0.0f, 1.0f, 2.5f, 0.4f);
        const float bendA = jmap (jlimit (0.0f, 1.0f, curve + real ("ashape")), 0.0f, 1.0f, 2.5f, 0.4f);   // the attack's shape is an offset from the curve
        const float bottom = area.getBottom(), top = bottom - peakLevel() * area.getHeight();
        const float sus = bottom - (ex ? 0.0f : jlimit (0.0f, 1.0f, real ("sustain"))) * area.getHeight();

        const float x = area.getX();
        s.line.startNewSubPath (x, bottom);
        const auto seg = [&s] (Point<float> a, Point<float> b, float bend, bool rise)
        {
            for (int i = 1; i <= 20; ++i)
            {
                const float u = (float) i / 20.0f, f = rise ? 1.0f - std::pow (1.0f - u, bend) : std::pow (u, 1.0f / bend);
                s.line.lineTo (a.x + (b.x - a.x) * u, a.y + (b.y - a.y) * f);
            }
        };
        const auto put = [&s] (int which, float startX, Point<float> p, bool live) { s.start[(size_t) which] = startX;  s.at[(size_t) which] = p;  s.live[(size_t) which] = live; };
        const Point<float> a0 (x + dl * s.sx, bottom);
        put (ptDelay, x, a0, has ("delay"));
        s.line.lineTo (a0);
        const Point<float> pk (a0.x + at * s.sx, top);
        put (ptPeak, a0.x, pk, true);
        seg (a0, pk, bendA, true);
        const Point<float> hEnd (pk.x + hd * s.sx, top);
        put (ptHold, pk.x, hEnd, has ("hold"));
        s.line.lineTo (hEnd);
        const Point<float> sp (hEnd.x + dc * s.sx, sus);
        put (ptSustain, hEnd.x, sp, true);
        seg (hEnd, sp, bendD, false);
        const Point<float> plateauEnd (sp.x + plateau * s.sx, sus);
        s.line.lineTo (plateauEnd);
        const Point<float> h2End (plateauEnd.x + h2 * s.sx, sus);
        put (ptHold2, plateauEnd.x, h2End, has ("hold2"));
        s.line.lineTo (h2End);
        const Point<float> rEnd (h2End.x + rl * s.sx, bottom);
        put (ptRelease, h2End.x, rEnd, true);
        seg (h2End, rEnd, bendD, false);
        s.end = rEnd;
        return s;
    }
    // the point under the mouse: the nearest within reach; where two lie on each other, the one that matters more
    int hit (Point<float> p) const
    {
        const auto s = shape();
        int best = -1;
        float bestD = 13.0f;
        for (int i : { (int) ptPeak, (int) ptSustain, (int) ptRelease, (int) ptDelay, (int) ptHold2, (int) ptHold })
        {
            if (! s.live[(size_t) i]) continue;
            const float d = s.at[(size_t) i].getDistanceFrom (p);
            if (d < bestD - 0.5f) { best = i;  bestD = d; }
        }
        return best;
    }
    void setHover (int i)                                  { if (i != hover) { hover = i;  setMouseCursor (i >= 0 ? MouseCursor::DraggingHandCursor : MouseCursor::CrosshairCursor);  repaint(); } }

    StarProcessor& proc;
    int k;                                                 // the modulator, or -1 for the amp envelope
    int held = -1, hover = -1;
    float heldScale = 0.0f, heldStart = 0.0f;
};

// ---- a live trace of what a modulator puts out, the newest at the right ------------------------------------------------------------------
// Behind it, faint, the shape it is set to. Only what was played is drawn: a pause while no note sounds leaves a gap.
class TraceView final : public Component
{
public:
    static constexpr int length = 150;                     // five seconds at the editor's thirty frames a second
    TraceView (StarProcessor& p, int modIndex) : proc (p), k (modIndex)   { setInterceptsMouseClicks (false, false);  values.fill (std::numeric_limits<float>::quiet_NaN()); }
    Colour colour = hue::lfo();
    void push (float v, bool played)
    {
        values[(size_t) head] = played ? v : std::numeric_limits<float>::quiet_NaN();
        head = (head + 1) % length;
    }
    // what was played, oldest first (for the check tool)
    std::vector<float> played() const
    {
        std::vector<float> v;
        for (int i = 0; i < length; ++i)
            if (const float x = values[(size_t) ((head + i) % length)]; ! std::isnan (x)) v.push_back (x);
        return v;
    }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        const auto r = getLocalBounds().toFloat();
        drawScreen (g, pal, r, 8.0f);
        const auto area = r.reduced (10.0f, 8.0f).withTrimmedTop (10.0f);
        auto& s = proc.apvts;
        const bool bip = whole (s, pid::mod (k, "bipolar")) != 0;
        const auto yOf = [&] (float v) { return bip ? area.getCentreY() - jlimit (-1.0f, 1.0f, v) * area.getHeight() * 0.5f
                                                    : area.getBottom() - jlimit (0.0f, 1.0f, v) * area.getHeight(); };
        g.setColour (pal.displayGrid);
        for (int i = 1; i < 6; ++i) g.drawVerticalLine (roundToInt (area.getX() + area.getWidth() * (float) i / 6.0f), area.getY(), area.getBottom());
        g.drawHorizontalLine (roundToInt (yOf (0.0f)), area.getX(), area.getRight());

        // the shape it is set to: two cycles, faint
        const int type = whole (s, pid::mod (k, "type"));
        const int shape = type == mtRandom ? (real (s, pid::mod (k, "smooth")) < 0.5f ? 5 : 6) : whole (s, pid::mod (k, "shape"));
        const int shape2 = whole (s, pid::mod (k, "shape2")), every = whole (s, pid::mod (k, "every"));
        Path wave;
        for (int i = 0; i <= 160; ++i)
        {
            const float u = (float) i / 160.0f, at = u * 2.0f + real (s, pid::mod (k, "phase")), ph = std::fmod (at, 1.0f);
            float w = lfoShapeAt (shape, ph);
            if (type == mtSwitcher)
            {
                const float w2 = lfoShapeAt (shape2, ph);
                w = every > 0 ? (((int) at & 1) == 0 ? w : w2) : w + (w2 - w) * real (s, pid::mod (k, "morph"));
            }
            const float v = bip ? w : w * 0.5f + 0.5f;
            if (i == 0) wave.startNewSubPath (area.getX() + u * area.getWidth(), yOf (v)); else wave.lineTo (area.getX() + u * area.getWidth(), yOf (v));
        }
        g.setColour (colour.withAlpha (0.24f));
        g.strokePath (wave, PathStrokeType (1.2f));

        // what it put out
        Path live;
        bool pen = false, any = false;
        float lastY = 0.0f;
        for (int i = 0; i < length; ++i)
        {
            const float v = values[(size_t) ((head + i) % length)];
            const float x = area.getX() + area.getWidth() * (float) i / (float) (length - 1);
            if (std::isnan (v)) { pen = false;  continue; }
            lastY = yOf (v);
            if (pen) live.lineTo (x, lastY); else live.startNewSubPath (x, lastY);
            pen = any = true;
        }
        if (any)
        {
            sleek::glowStroke (g, live, colour, 1.6f);
            if (pen)
            {
                g.setColour (runningLight());
                g.fillEllipse (Rectangle<float> (6.0f, 6.0f).withCentre ({ area.getRight(), lastY }));
            }
        }
        g.setColour (pal.label.withMultipliedAlpha (0.5f));
        g.setFont (spaced (8.5f, 0.1f));
        const auto top = r.reduced (10.0f, 4.0f).removeFromTop (11.0f);
        g.drawText (any ? "OUTPUT" : "OUTPUT: PLAY A NOTE", top, Justification::centredLeft);
        g.drawText (bip ? "BIPOLAR" : "UNIPOLAR", top, Justification::centredRight);
        sleek::screenEdge (g, r, 8.0f, colour);
    }
private:
    StarProcessor& proc;
    int k;
    std::array<float, length> values {};
    int head = 0;
};

// ---- one modulator's card -------------------------------------------------------------------------------------------------------------
// Slot 0 is the amp envelope; slots 1 to 8 are Mod 1 to Mod 8.
class ModCard final : public Page
{
public:
    enum Face { faceEnv = 0, faceLfo, faceAll };
    static constexpr int titleH = 30;

    ModCard (StarProcessor& p, int slotIndex) : Page (p), slot (slotIndex), k (slotIndex - 1)
    {
        if (k >= 0)
        {
            kind = &tied (*this, new ParamMenu (state, idOf ("type")), idOf ("type"));
            kind->setTooltip ("What this modulator is: an envelope, a one-shot exciter, or one of three LFOs");
        }
        more.setButtonText (String::fromUTF8 ("\xe2\x80\xa2\xe2\x80\xa2\xe2\x80\xa2"));
        more.setTooltip (k < 0 ? "Open the amp envelope on a card of its own" : "Open every control of the eight modulators on one card");
        more.onClick = [this] { if (onMore) onMore (slot); };
        addAndMakeVisible (more);
        curve = own (new EnvCurve (p, k));
        addAndMakeVisible (curve);
        if (k >= 0)
        {
            trace = own (new TraceView (p, k));
            addChildComponent (trace);
        }

        // the envelope's controls (the amp envelope has these alone, and pan)
        const bool twoShapes = has ("ashape");
        make ("ashape", "shape A", "How the attack bends: straight, or fast then slow");
        make ("peak", "peak", "How high the attack climbs");
        make ("curve", twoShapes ? "shape D" : "curve", twoShapes ? "How the decay and release bend" : "How the stages bend: straight lines, or fast then slow");
        make ("sustain", "sustain", "The level it holds while the key is down");
        make ("vel", "velocity", k < 0 ? "How much a harder key makes a louder note" : "How much a harder key makes it go further");
        make ("level", "level", "How far it goes, before the amounts it is routed with");
        make ("delay", "delay", "How long it waits before it starts");
        make ("attack", "attack", "How long it takes to rise to its peak");
        make ("hold", "hold", "How long it stays at its peak before it falls");
        make ("decay", "decay", "How long it takes to fall to the sustain level");
        make ("hold2", "hold 2", "How long it stays at the sustain level after the key is let go");
        make ("release", "release", "How long it takes to fall to nothing once the key is let go");
        if (k < 0) make ("pan", "pan", "Where the voice sits, left to right");
        else
        {
            make ("trig", "trigger", "What starts it, and whether it starts again by itself");
            make ("loop", "LOOP", "ONCE: it runs through its stages once. LOOP: it starts again when it reaches the sustain point", "ONCE", "LOOP");
            make ("reset", "RESET", "On: each note starts it from zero. Off: it goes on from where it is");
            make ("noteoff", "NOTE OFF", "On: it starts when the key is let go");
            make ("global", "MONO", "POLY: each note has its own. MONO: one for all notes, shared", "POLY", "MONO");

            // the LFO's controls
            make ("sync", "sync", "Free in Hz, or tied to the tempo");
            make ("rate", "rate", "How fast it moves");
            make ("once", "ONCE", "LOOPS: it repeats. ONCE: it runs one cycle and stops", "LOOPS", "ONCE");
            make ("retrig", "RETRIG", "FREE: it runs on by itself. RETRIG: each note starts it from its phase", "FREE", "RETRIG");
            make ("shape", "shape", "The wave");
            make ("smooth", "shape", "From hard steps to a smooth wander");
            make ("shape2", "shape 2", "The second wave the switcher turns to");
            make ("morph", "morph", "Blends the first wave into the second (when it does not switch)");
            make ("every", "every", "Changes wave every so many cycles (0: blend with morph instead)");
            make ("phase", "phase", "Where in its cycle it starts");
            make ("fast", "FAST", "A new value every control period, for a noise-like wobble");
            make ("ajitter", "amp jitter", "How much each step's height wanders");
            make ("jitter", "freq jitter", "How much its speed wanders");
            make ("thresh", "threshold", "Values under it are held back");
            make ("bipolar", "BIPOLAR", "BIPOLAR: it swings both ways. UNIPOLAR: from nothing up", "UNIPOLAR", "BIPOLAR");
            make ("ldelay", "delay", "How long it waits after a note before it starts");
            make ("fall", "fall", "How long it takes to fade out");
            make ("fade", "rise", "How long it takes to fade in after a note starts");
        }
        refresh (true);
    }

    const int slot;
    std::function<void (int)> onMore;                      // asked for the full panel: the slot
    String idOf (const char* what) const                   { return k < 0 ? pid::amp (what) : pid::mod (k, what); }
    int face() const                                       { return shownFace; }
    EnvCurve& envelope()                                   { return *curve; }
    TraceView* liveTrace()                                 { return trace; }
    Colour colour() const                                  { return k < 0 ? hue::envelope() : hue::ofModType (whole (state, idOf ("type"))); }
    String heading() const                                 { return k < 0 ? String ("AMP ENVELOPE") : "MODULATOR " + String (k + 1); }

    void setSelected (bool s)                              { if (s != selected) { selected = s;  repaint(); } }
    // follows the kind and the MAP panel: shows the face that fits
    void refresh (bool force = false)
    {
        int f = faceEnv, type = mtEnv;
        if (k >= 0)
        {
            type = whole (state, idOf ("type"));
            f = proc.modMap.isPicking() ? faceAll : (type == mtEnv || type == mtExciter ? faceEnv : faceLfo);
        }
        if (force || f != shownFace || type != shownType)
        {
            shownFace = f;
            shownType = type;
            curve->colour = colour();
            if (trace != nullptr) trace->colour = colour();
            resized();
            repaint();
        }
    }
    void tick() override
    {
        refresh();
        if (trace != nullptr)
        {
            const auto st = proc.getStatus();
            trace->push (st.mod[(size_t) k], st.voices > 0 || whole (state, idOf ("global")) != 0);
            if (trace->isVisible()) trace->repaint();
        }
        if (curve->isVisible()) curve->repaint();
    }

    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        const auto r = getLocalBounds().toFloat();
        sleek::card (g, r, 10.0f);
        const auto c = colour();
        if (selected)
        {
            g.setColour (c.withAlpha (0.45f));
            g.drawRoundedRectangle (r.reduced (0.5f), 10.0f, 1.2f);
            g.setColour (c);
            g.fillRoundedRectangle (r.getX() + 14.0f, 1.0f, 46.0f, 2.5f, 1.2f);
        }
        auto head = getLocalBounds().removeFromTop (titleH).reduced (12, 0);
        g.setColour (c);
        g.fillEllipse (Rectangle<float> (7.0f, 7.0f).withCentre ({ (float) head.getX() + 3.5f, (float) head.getCentreY() }));
        head.removeFromLeft (14);
        g.setColour (pal.title);
        g.setFont (titleFont (pal, 11.5f));
        g.drawText (heading(), head, Justification::centredLeft);
        g.setFont (spaced (8.5f, 0.1f));
        if (shownFace == faceAll)
        {
            g.setColour (c.withAlpha (0.85f));
            g.drawFittedText ("MAP: ALL", head.withTrimmedLeft (250).withTrimmedRight (34), Justification::centred, 1, 0.7f);
        }
        if (k < 0)
        {
            g.setColour (pal.label.withMultipliedAlpha (0.55f));
            g.drawFittedText ("EVERY NOTE'S LOUDNESS", head.withTrimmedLeft (114).withTrimmedRight (34), Justification::centredLeft, 1, 0.7f);
        }
    }
    void resized() override
    {
        more.setBounds (getWidth() - 36, 6, 27, 17);
        if (kind != nullptr) kind->setBounds (128, 5, 132, 20);
        for (auto& c : ctl) c.control->setVisible (false);
        curve->setVisible (false);
        if (trace != nullptr) trace->setVisible (false);
        auto body = getLocalBounds().reduced (8, 0).withTrimmedTop (titleH + 2).withTrimmedBottom (8);
        if (shownFace == faceEnv) layoutEnvelope (body);
        else if (shownFace == faceLfo) layoutLfo (body);
        else layoutAll (body);
    }

private:
    struct Ctl { const char* what;  Component* control; };

    bool has (const char* what) const                      { return state.getParameter (idOf (what)) != nullptr; }
    Component* get (const char* what) const
    {
        for (const auto& c : ctl) if (String (c.what) == what) return c.control;
        return nullptr;
    }
    // the controls of these settings that exist, in this order
    std::vector<Component*> some (std::initializer_list<const char*> whats) const
    {
        std::vector<Component*> v;
        for (const char* w : whats) if (auto* c = get (w)) v.push_back (c);
        return v;
    }
    static void drop (std::vector<Component*>& v, Component* c)   { v.erase (std::remove (v.begin(), v.end(), c), v.end()); }
    // a control of the kind its parameter wants: a menu, a switch or a knob (nothing when the parameter does not exist)
    void make (const char* what, const String& label, const String& tip, const String& off = {}, const String& on = {})
    {
        const auto id = idOf (what);
        auto* prm = state.getParameter (id);
        if (prm == nullptr) return;
        Component* c = nullptr;
        if (dynamic_cast<AudioParameterChoice*> (prm) != nullptr)
        {
            auto& ch = choice (*this, id, label);
            ch.box.setTooltip (tip);
            c = &ch;
        }
        else if (dynamic_cast<AudioParameterBool*> (prm) != nullptr)
        {
            auto& b = button (*this, id, off.isNotEmpty() ? off : label, on.isNotEmpty() ? on : label);
            b.setTooltip (tip);
            c = &b;
        }
        else c = &knob (*this, id, label, tip);
        ctl.push_back ({ what, c });
    }

    static bool isKnob (Component* c)                      { return dynamic_cast<ArcKnob*> (c) != nullptr; }
    static bool isMenu (Component* c)                      { return dynamic_cast<Choice*> (c) != nullptr; }
    static void show (Component* c, Rectangle<int> r)      { c->setBounds (r);  c->setVisible (true); }

    // a row of controls, centred: knobs and switches take one share, menus a share and a half
    static void row (Rectangle<int> r, const std::vector<Component*>& cs, int widest = 68)
    {
        if (cs.empty()) return;
        float shares = 0.0f;
        for (auto* c : cs) shares += isMenu (c) ? 1.5f : 1.0f;
        const float unit = jmin ((float) widest, (float) r.getWidth() / shares);
        float x = (float) r.getCentreX() - unit * shares * 0.5f;
        for (auto* c : cs)
        {
            const float w = unit * (isMenu (c) ? 1.5f : 1.0f);
            const auto cell = Rectangle<int> (roundToInt (x), r.getY(), roundToInt (w), r.getHeight());
            if (isKnob (c))      show (c, cell.withSizeKeepingCentre (cell.getWidth(), jmin (cell.getHeight(), 72)));
            else if (isMenu (c)) show (c, cell.withSizeKeepingCentre (cell.getWidth() - 4, jmin (cell.getHeight(), 46)));
            else                 show (c, cell.withSizeKeepingCentre (jmin (cell.getWidth() - 6, 84), 24));
            x += w;
        }
    }
    // a column of controls, top to bottom, spread over the height: switches 24 high, menus 46, knobs share the rest
    static void column (Rectangle<int> r, const std::vector<Component*>& cs)
    {
        if (cs.empty()) return;
        int fixed = 0, knobs = 0;
        for (auto* c : cs) { if (isKnob (c)) ++knobs; else fixed += isMenu (c) ? 46 : 24; }
        const int minGap = 4, n = (int) cs.size();
        const int knobH = knobs > 0 ? jlimit (40, 72, (r.getHeight() - fixed - minGap * (n - 1)) / knobs) : 0;
        const int used = fixed + knobH * knobs;
        const int gap = n > 1 ? jlimit (minGap, 18, (r.getHeight() - used) / (n - 1)) : 0;
        int y = r.getY();
        for (auto* c : cs)
        {
            const int h = isKnob (c) ? knobH : isMenu (c) ? 46 : 24;
            show (c, Rectangle<int> (r.getX(), y, r.getWidth(), h).withSizeKeepingCentre (isKnob (c) || isMenu (c) ? r.getWidth() : r.getWidth() - 4, h));
            y += h + gap;
        }
    }

    // an envelope: two rows of knobs; under them the trigger switches at the left and the curve
    void layoutEnvelope (Rectangle<int> body)
    {
        const bool ex = k >= 0 && shownType == mtExciter;
        auto first = some ({ "ashape", "peak", "curve", "sustain", "vel", "level" });
        if (ex) drop (first, get ("sustain"));                                  // an exciter has no sustain
        row (body.removeFromTop (72), first);
        body.removeFromTop (2);
        row (body.removeFromTop (72), some ({ "delay", "attack", "hold", "decay", "hold2", "release" }));
        body.removeFromTop (6);
        std::vector<Component*> side;
        if (k < 0) side = some ({ "pan" });
        else
        {
            side = some ({ "trig", "loop", "reset", "noteoff" });
            if (ex) { drop (side, get ("loop"));  drop (side, get ("trig")); }      // nor does it loop: it always runs once
            if (has ("noteoff")) if (auto* mono = get ("global")) side.push_back (mono);     // shared envelopes come with the trigger choices
        }
        if (! side.empty())
        {
            auto left = body.removeFromLeft (k < 0 ? 96 : 128);
            if (side.size() == 1 && isKnob (side[0])) row (left.removeFromTop (76), side);
            else
            {
                // the trigger menu across the top, the switches two by two under it
                int n = 0;
                for (auto* c : side)
                {
                    if (isMenu (c)) { show (c, left.removeFromTop (42));  left.removeFromTop (2);  continue; }
                    const int w = left.getWidth() / 2;
                    show (c, Rectangle<int> (left.getX() + (n % 2) * w, left.getY() + (n / 2) * 28, w, 28).reduced (2, 3));
                    ++n;
                }
            }
            body.removeFromLeft (8);
        }
        show (curve, body);
    }
    // an LFO: rate and timing at the left, the shape and the live trace in the middle, level and polarity at the right
    void layoutLfo (Rectangle<int> body)
    {
        column (body.removeFromLeft (86), some ({ "sync", "rate", "once", "retrig", "global" }));
        body.removeFromLeft (8);
        column (body.removeFromRight (86), some ({ "level", "bipolar", "ldelay", "fall", "fade" }));
        body.removeFromRight (8);
        std::vector<Component*> top, under;
        if (shownType == mtRandom)        { top = some ({ "smooth", "phase", "fast" });  under = some ({ "ajitter", "jitter", "thresh" }); }
        else if (shownType == mtSwitcher) { top = some ({ "shape", "shape2", "phase" });  under = some ({ "morph", "every", "fast", "ajitter", "thresh" }); }
        else                              { top = some ({ "shape", "phase", "fast" });  under = some ({ "ajitter", "thresh" }); }
        row (body.removeFromTop (68), top, 76);
        if (! under.empty()) { body.removeFromTop (2);  row (body.removeFromTop (64), under); }
        body.removeFromTop (6);
        show (trace, body);
    }
    // every control in a small grid: the MAP panel is open, and any of them can take a drop
    void layoutAll (Rectangle<int> body)
    {
        std::vector<Component*> all;
        for (auto& c : ctl) all.push_back (c.control);
        const auto widthOf = [] (Component* c) { return isKnob (c) ? 1 : 2; };       // a menu or a switch takes two cells, so its words fit
        const auto rowsFor = [&] (int cols)
        {
            int rows = 1, used = 0;
            for (auto* c : all)
            {
                if (used + widthOf (c) > cols) { ++rows;  used = 0; }
                used += widthOf (c);
            }
            return rows;
        };
        int cols = 6;
        while (cols < 10 && body.getHeight() / rowsFor (cols) < 50) ++cols;
        const int rows = rowsFor (cols);
        const int cw = body.getWidth() / cols, rh = jmin (68, body.getHeight() / rows);
        int used = 0, line = 0;
        for (auto* c : all)
        {
            const int w = widthOf (c);
            if (used + w > cols) { ++line;  used = 0; }
            const auto cell = Rectangle<int> (body.getX() + used * cw, body.getY() + line * rh, w * cw, rh);
            if (isKnob (c))      show (c, cell.reduced (1, 0));
            else if (isMenu (c)) show (c, cell.withSizeKeepingCentre (cell.getWidth() - 6, jmin (rh, 46)));
            else                 show (c, cell.withSizeKeepingCentre (cell.getWidth() - 8, 22));
            used += w;
        }
    }

    const int k;                                           // the modulator, or -1 for the amp envelope
    ParamMenu* kind = nullptr;
    TextButton more;
    EnvCurve* curve = nullptr;
    TraceView* trace = nullptr;
    std::vector<Ctl> ctl;
    int shownFace = -1, shownType = -1;
    bool selected = false;
};

// ---- the three cards of a group, side by side ------------------------------------------------------------------------------------------
class ModGroupPanel final : public Page
{
public:
    static constexpr int numCards = 1 + numMod, perGroup = 3, gap = 5;
    explicit ModGroupPanel (StarProcessor& p) : Page (p)
    {
        for (int s = 0; s < numCards; ++s)
        {
            auto* c = own (new ModCard (p, s));
            c->onMore = [this] (int slot) { if (onMore) onMore (slot); };
            addChildComponent (c);
            cards.push_back (c);
            ids.addArray (c->ids);
        }
        show (0);
    }
    std::function<void (int)> onMore;                      // a card asked for its full panel: its slot
    // shows the group that holds this slot (0: the amp envelope, 1 to 8: Mod 1 to 8), and marks that card
    void show (int slot)
    {
        selectedSlot = jlimit (0, numCards - 1, slot);
        group = selectedSlot / perGroup;
        for (int s = 0; s < numCards; ++s)
        {
            cards[(size_t) s]->setVisible (s / perGroup == group);
            cards[(size_t) s]->setSelected (s == selectedSlot);
            if (s / perGroup == group) cards[(size_t) s]->refresh();
        }
    }
    int shownGroup() const                                 { return group; }
    int selected() const                                   { return selectedSlot; }
    ModCard& card (int slot)                               { return *cards[(size_t) jlimit (0, numCards - 1, slot)]; }
    void resized() override
    {
        const int w = (getWidth() - gap * (perGroup - 1)) / perGroup;
        for (int s = 0; s < numCards; ++s) cards[(size_t) s]->setBounds ((s % perGroup) * (w + gap), 0, w, getHeight());
    }
    void tick() override                                   { for (auto* c : cards) c->tick(); }      // the hidden cards too: their traces keep running
private:
    std::vector<ModCard*> cards;
    int group = 0, selectedSlot = 0;
};

// ---- a tracker's curve: five points, the output for an input of 0, 25, 50, 75 and 100 %; drag a point up or down -------------------------
class TrackCurve final : public Component
{
public:
    TrackCurve (APVTS& s, int tracker) : state (s), k (tracker)   { setMouseCursor (MouseCursor::CrosshairCursor); }
    ~TrackCurve() override                                 { letGo(); }
    bool lit = false;
    Rectangle<float> plot() const                          { return getLocalBounds().toFloat().reduced (16.0f, 12.0f).withTrimmedTop (6.0f).withTrimmedBottom (6.0f); }
    Point<float> pointAt (int j) const
    {
        const auto a = plot();
        return { a.getX() + a.getWidth() * (float) j / (float) (trackPoints - 1), a.getBottom() - value (j) * a.getHeight() };
    }
    // what the mouse does, also used by the check tool
    bool grab (int j)
    {
        letGo();
        if (! isPositiveAndBelow (j, trackPoints) || param (j) == nullptr) return false;
        held = j;
        param (j)->beginChangeGesture();
        repaint();
        return true;
    }
    void dragTo (float y)
    {
        if (held < 0) return;
        const auto a = plot();
        param (held)->setValueNotifyingHost (jlimit (0.0f, 1.0f, (a.getBottom() - y) / jmax (1.0f, a.getHeight())));
        repaint();
    }
    void letGo()                                           { if (held >= 0) { param (held)->endChangeGesture();  held = -1;  repaint(); } }

    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        const auto r = getLocalBounds().toFloat();
        const auto col = hue::tracker();
        drawScreen (g, pal, r, 8.0f);
        const auto a = plot();
        g.setColour (pal.displayGrid);
        for (int j = 0; j < trackPoints; ++j) g.drawVerticalLine (roundToInt (pointAt (j).x), a.getY(), a.getBottom());
        for (int i = 0; i <= 4; ++i) g.drawHorizontalLine (roundToInt (a.getY() + a.getHeight() * (float) i / 4.0f), a.getX(), a.getRight());
        Path line;
        for (int j = 0; j < trackPoints; ++j)
            if (j == 0) line.startNewSubPath (pointAt (j)); else line.lineTo (pointAt (j));
        Path fill (line);
        fill.lineTo (a.getRight(), a.getBottom());
        fill.lineTo (a.getX(), a.getBottom());
        fill.closeSubPath();
        g.setGradientFill (ColourGradient (col.withAlpha (lit ? 0.3f : 0.18f), 0.0f, a.getY(), col.withAlpha (0.02f), 0.0f, a.getBottom(), false));
        g.fillPath (fill);
        sleek::glowStroke (g, line, col, 1.6f, lit ? 1.0f : 0.75f);
        for (int j = 0; j < trackPoints; ++j)
        {
            const bool hot = j == held || (held < 0 && j == hover);
            g.setColour (Colours::black.withAlpha (0.6f));
            g.fillEllipse (Rectangle<float> (12.0f, 12.0f).withCentre (pointAt (j)));
            g.setColour (hot ? Colours::white : col);
            g.fillEllipse (Rectangle<float> (hot ? 9.0f : 7.5f, hot ? 9.0f : 7.5f).withCentre (pointAt (j)));
        }
        g.setFont (spaced (8.5f, 0.1f));
        const int shown = held >= 0 ? held : hover;
        const auto top = r.reduced (10.0f, 3.0f).removeFromTop (11.0f).toNearestInt();
        if (shown >= 0)
        {
            g.setColour (Colours::white.withAlpha (0.9f));
            g.drawText ("IN " + String (shown * 25) + " %   OUT " + String (roundToInt (value (shown) * 100.0f)) + " %", top, Justification::centredRight);
        }
        else
        {
            g.setColour (pal.label.withMultipliedAlpha (0.5f));
            g.drawText ("OUTPUT", top, Justification::centredLeft);
            g.drawText ("DRAG THE POINTS", top, Justification::centredRight);
        }
        g.setColour (pal.label.withMultipliedAlpha (0.5f));
        g.drawText ("INPUT", r.reduced (12.0f, 2.0f).removeFromBottom (10.0f).toNearestInt(), Justification::centredRight);
        sleek::screenEdge (g, r, 8.0f, lit ? col : col.withMultipliedAlpha (0.45f));
    }
    void mouseMove (const MouseEvent& e) override          { setHover (hit (e.position)); }
    void mouseExit (const MouseEvent&) override            { setHover (-1); }
    void mouseDown (const MouseEvent& e) override          { const int j = hit (e.position);  if (j >= 0) { grab (j);  dragTo (e.position.y); } }
    void mouseDrag (const MouseEvent& e) override          { dragTo (e.position.y); }
    void mouseUp (const MouseEvent&) override              { letGo(); }
private:
    RangedAudioParameter* param (int j) const              { return dynamic_cast<RangedAudioParameter*> (state.getParameter (pid::track (k, ("p" + String (j + 1)).toRawUTF8()))); }
    float value (int j) const                              { auto* p = param (j);  return p != nullptr ? p->getValue() : 0.0f; }
    // the point under the mouse: the column nearest to it, if the mouse is near enough across
    int hit (Point<float> p) const
    {
        const auto a = plot();
        const float step = a.getWidth() / (float) (trackPoints - 1);
        const int j = roundToInt ((p.x - a.getX()) / step);
        return isPositiveAndBelow (j, trackPoints) && std::abs (p.x - pointAt (j).x) < jmin (16.0f, step * 0.5f) ? j : -1;
    }
    void setHover (int j)                                  { if (j != hover) { hover = j;  setMouseCursor (j >= 0 ? MouseCursor::UpDownResizeCursor : MouseCursor::CrosshairCursor);  repaint(); } }
    APVTS& state;
    int k, held = -1, hover = -1;
};

// ---- one tracker's card: its input, its curve, and a knob under each point --------------------------------------------------------------
class TrackCard final : public Page
{
public:
    TrackCard (StarProcessor& p, int tracker) : Page (p), k (tracker)
    {
        src = &tied (*this, new ParamMenu (state, pid::track (k, "src")), pid::track (k, "src"));
        src->setTooltip ("Tracker " + String (k + 1) + ": the input it bends through its curve");
        curve = own (new TrackCurve (state, k));
        addAndMakeVisible (curve);
        for (int j = 0; j < trackPoints; ++j)
            points.push_back (&knob (*this, pid::track (k, ("p" + String (j + 1)).toRawUTF8()), String (j * 25) + " %",
                                     "Tracker " + String (k + 1) + ": the output where the input is " + String (j * 25) + " %"));
    }
    TrackCurve& shape()                                    { return *curve; }
    void setLit (bool on)                                  { if (on != curve->lit) { curve->lit = on;  repaint();  curve->repaint(); } }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        const auto r = getLocalBounds().toFloat();
        sleek::card (g, r, 10.0f);
        if (curve->lit)
        {
            g.setColour (hue::tracker().withAlpha (0.45f));
            g.drawRoundedRectangle (r.reduced (0.5f), 10.0f, 1.2f);
            g.setColour (hue::tracker());
            g.fillRoundedRectangle (r.getX() + 14.0f, 1.0f, 46.0f, 2.5f, 1.2f);
        }
        auto head = getLocalBounds().removeFromTop (ModCard::titleH).reduced (12, 0);
        g.setColour (hue::tracker());
        g.fillEllipse (Rectangle<float> (7.0f, 7.0f).withCentre ({ (float) head.getX() + 3.5f, (float) head.getCentreY() }));
        g.setColour (pal.title);
        g.setFont (titleFont (pal, 11.5f));
        g.drawText ("TRACKER " + String (k + 1), head.withTrimmedLeft (14), Justification::centredLeft);
    }
    void resized() override
    {
        src->setBounds (getWidth() - 152, 5, 140, 20);
        auto r = getLocalBounds().reduced (10, 0).withTrimmedTop (ModCard::titleH + 2).withTrimmedBottom (6);
        auto knobs = r.removeFromBottom (68);
        r.removeFromBottom (4);
        curve->setBounds (r);
        // a knob under each point of the curve
        const auto a = curve->plot();
        const float step = a.getWidth() / (float) (trackPoints - 1);
        const int kw = jmin (58, roundToInt (step));
        for (int j = 0; j < trackPoints; ++j)
        {
            const int cx = r.getX() + roundToInt (a.getX() + step * (float) j);
            points[(size_t) j]->setBounds (Rectangle<int> (kw, knobs.getHeight()).withCentre ({ cx, knobs.getCentreY() })
                                               .constrainedWithin (getLocalBounds().reduced (3, 0)));
        }
    }
    void tick() override                                   { curve->repaint(); }
private:
    int k;
    ParamMenu* src = nullptr;
    TrackCurve* curve = nullptr;
    std::vector<ArcKnob*> points;
};

// ---- the four trackers side by side ----------------------------------------------------------------------------------------------------
class TrackPanel final : public Page
{
public:
    static constexpr int gap = 4;
    explicit TrackPanel (StarProcessor& p) : Page (p)
    {
        for (int k = 0; k < numTrack; ++k)
        {
            auto* c = own (new TrackCard (p, k));
            addAndMakeVisible (c);
            cards.push_back (c);
            ids.addArray (c->ids);
        }
        select (0);
    }
    void select (int tracker)                              { lit = jlimit (0, numTrack - 1, tracker);  for (int k = 0; k < numTrack; ++k) cards[(size_t) k]->setLit (k == lit); }
    int selected() const                                   { return lit; }
    TrackCard& card (int k)                                { return *cards[(size_t) jlimit (0, numTrack - 1, k)]; }
    void resized() override
    {
        const int w = (getWidth() - gap * (numTrack - 1)) / numTrack;
        for (int k = 0; k < numTrack; ++k) cards[(size_t) k]->setBounds (k * (w + gap), 0, k == numTrack - 1 ? getWidth() - k * (w + gap) : w, getHeight());
    }
    void tick() override                                   { for (auto* c : cards) c->tick(); }
private:
    std::vector<TrackCard*> cards;
    int lit = 0;
};

} // namespace skweepy::star::gui
