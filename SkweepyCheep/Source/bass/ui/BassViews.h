// Bittern: the editor's own views - the envelope display and its module, the core view, the crossover, the square filter editor, the
// wave view, the meters - and the sections the pages under the hood are built from. Included by BassEditor.cpp only.
#pragma once

#include <complex>

#include "BitternLook.h"
#include "../BassProcessor.h"
#include "../../ui/MapPanel.h"

namespace skweepy::bass::ui
{
using namespace juce;

struct Ticking
{
    virtual ~Ticking() = default;
    virtual void tick() = 0;                               // 30 times a second, from the editor's timer
};

// a component that owns what is put in it, and passes the tick on to those that want it
template <class Base>
class Owning : public Base, public Ticking
{
public:
    using Base::Base;
    template <typename T, typename... Args>
    T& make (Args&&... args)
    {
        auto* c = new T (std::forward<Args> (args)...);
        owned.add (c);
        this->addAndMakeVisible (c);
        if (auto* t = dynamic_cast<Ticking*> (c)) tickers.push_back (t);
        return *c;
    }
    void tick() override                                   { for (auto* t : tickers) t->tick(); }
private:
    std::vector<Ticking*> tickers;
    OwnedArray<Component> owned;
};
using Sheet = Owning<Component>;
using Panel = Owning<Group>;

inline bool differs (float a, float b, float by = 1.0e-4f)  { return std::abs (a - b) > by; }

// ---- MAP ---------------------------------------------------------------------------------------------------------------------------
// With the MAP panel open: takes hold of a parameter and lets go, so the panel picks it. Nothing moves. False: the panel is closed.
inline bool pickForMap (BassProcessor& p, const String& id)
{
    if (! p.modMap.isPicking()) return false;
    if (auto* q = p.apvts.getParameter (id)) { q->beginChangeGesture();  q->endChangeGesture(); }
    return true;
}

// Every knob inside a component names its parameter, so a modulator dropped on it finds its target with nothing moved: not even
// by the last bit of a value that its own scale cannot give back exactly.
inline void nameKnobsForMap (Component& in)
{
    for (auto* c : in.getChildren())
    {
        if (auto* k = dynamic_cast<Knob*> (c)) skweepy::ui::setMapParam (k->slider, k->paramId());
        nameKnobsForMap (*c);
    }
}

// A part of a picture that stands for one parameter while the MAP panel is open: a modulator can be dropped on it, and a click
// picks it (the parameter is held while the mouse is down; nothing moves). With the panel closed the mouse goes straight through
// to the picture under it.
class MapSpot final : public Component
{
public:
    MapSpot (BassProcessor& p, const String& id) : proc (p), param (p.apvts.getParameter (id))   { skweepy::ui::setMapParam (*this, id); }
    ~MapSpot() override                                    { letGo(); }
    std::function<bool()> when;                            // if set: the spot is only there while this is true (a loop marker)
    bool hitTest (int, int) override                       { return proc.modMap.isPicking() && (when == nullptr || when()); }
    void mouseDown (const MouseEvent&) override            { if (param != nullptr && ! held) { held = true;  param->beginChangeGesture(); } }
    void mouseUp (const MouseEvent&) override              { letGo(); }
private:
    void letGo()                                           { if (held) { held = false;  param->endChangeGesture(); } }
    BassProcessor& proc;
    RangedAudioParameter* param = nullptr;
    bool held = false;
};

// ====================================================================================================================================
// One envelope, drawn. Drag to draw it; with Warp on, a drag bends the whole shape; with Loop on, the two markers at the bottom set
// where it loops. The filled shape is what plays (the modifiers included); the thin line is what was drawn.
// For MAP the display stands for the envelope's amount, and each loop marker for its own parameter. With the MAP panel open a
// click picks one of them and draws nothing: a drawn shape is not a parameter, so the panel could not put it back.
class EnvDisplay final : public Component, public Ticking, public SettableTooltipClient
{
public:
    EnvDisplay (BassProcessor& p, int envIndex)
        : proc (p), state (p.apvts), env (envIndex), startSpot (p, envId (envIndex, "ls")), endSpot (p, envId (envIndex, "le"))
    {
        loopOn = state.getParameter (envId (env, "loop"));
        loopStart = dynamic_cast<RangedAudioParameter*> (state.getParameter (envId (env, "ls")));
        loopEnd = dynamic_cast<RangedAudioParameter*> (state.getParameter (envId (env, "le")));
        shape = proc.getShape (env);
        modifyShape (shape, shown, mods);
        setTooltip ("Draw the envelope with the mouse. WARP: a drag bends the whole shape. LOOP: drag the two markers at the bottom.");
        skweepy::ui::setMapParam (*this, envId (env, "amt"));
        for (auto* s : { &startSpot, &endSpot })
        {
            s->when = [this] { return loopOn != nullptr && loopOn->getValue() > 0.5f; };      // the markers are only there with Loop on
            addAndMakeVisible (*s);
        }
    }

    bool warpMode = false;
    std::function<void()> onChange;                        // the shape was drawn on

    // ---- what the mouse does (0..1 across, 0..1 up) ----
    void beginStroke (Point<float> n)
    {
        shape = proc.getShape (env);                       // as it is now (a preset or the library may just have changed it)
        start = shape;
        last = n;
        from = { n.x, readShape (start, (double) n.x) };
        if (! warpMode) { plot (n, n);  commit(); }
    }
    void strokeTo (Point<float> n)
    {
        if (warpMode) shape = warpShape (start, from.x, from.y, n.x, n.y);
        else          plot (last, n);
        last = n;
        commit();
    }
    void moveMarker (bool end, float x)
    {
        auto* p = end ? loopEnd : loopStart;
        auto* other = end ? loopStart : loopEnd;
        if (p == nullptr || other == nullptr) return;
        const float o = other->convertFrom0to1 (other->getValue());
        const float v = jlimit (0.0f, 1.0f, end ? jmax (x, o + 0.02f) : jmin (x, o - 0.02f));
        p->setValueNotifyingHost (p->convertTo0to1 (v));
        placeSpots();
    }
    void resized() override                                { placeSpots(); }

    void tick() override
    {
        const auto st = proc.getStatus();
        const Modifiers m { paramValue (state, "mod_depth"), paramValue (state, "mod_offset"), paramValue (state, "mod_smooth"), paramValue (state, "mod_contrast") };
        bool reshape = false;
        if (! dragging)
        {
            const Shape now = proc.getShape (env);
            if (now != shape) { shape = now;  reshape = true; }
        }
        if (! (m == mods)) { mods = m;  reshape = true; }
        if (reshape) modifyShape (shape, shown, mods);
        const float pos = st.envPos[(size_t) env];
        const bool loop = loopOn != nullptr && loopOn->getValue() > 0.5f;
        const float ls = loopStart != nullptr ? loopStart->getValue() : 0.0f, le = loopEnd != nullptr ? loopEnd->getValue() : 1.0f;
        const bool live = active();
        if (reshape || differs (pos, drawnPos) || loop != drawnLoop || differs (ls, drawnLs) || differs (le, drawnLe) || live != drawnLive)
        {
            drawnPos = pos;  drawnLoop = loop;  drawnLs = ls;  drawnLe = le;  drawnLive = live;
            placeSpots();
            repaint();
        }
    }

    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        const auto full = getLocalBounds().toFloat();
        const auto b = plotArea();
        drawScreen (g, pal, full, 9.0f);
        g.setColour (pal.displayGrid);
        for (int i = 1; i < 8; ++i)
            if (i % 2 == 0 || b.getWidth() > 300.0f) g.fillRect (b.getX() + b.getWidth() * (float) i / 8.0f, b.getY(), i % 2 == 0 ? 1.0f : 0.5f, b.getHeight());
        g.fillRect (b.getX(), b.getCentreY(), b.getWidth(), 0.5f);

        const float alpha = drawnLive ? 1.0f : 0.4f;
        auto xAt = [&] (int i) { return b.getX() + b.getWidth() * (float) i / (float) (shapePoints - 1); };
        auto yAt = [&] (float v) { return b.getBottom() - b.getHeight() * jlimit (0.0f, 1.0f, v); };
        Path line, fill;
        fill.startNewSubPath (b.getX(), b.getBottom());
        for (int i = 0; i < shapePoints; ++i)
        {
            const float x = xAt (i), y = yAt (shown[(size_t) i]);
            if (i == 0) line.startNewSubPath (x, y); else line.lineTo (x, y);
            fill.lineTo (x, y);
        }
        fill.lineTo (b.getRight(), b.getBottom());
        fill.closeSubPath();
        if (drawnLoop)                                                       // outside the loop: dimmer
        {
            g.setColour (pal.fill.withMultipliedAlpha (alpha * 0.45f));
            g.fillPath (fill);
            g.saveState();
            g.reduceClipRegion (Rectangle<float> (b.getX() + b.getWidth() * drawnLs, full.getY(), b.getWidth() * (drawnLe - drawnLs), full.getHeight()).toNearestInt());
            g.setColour (pal.fill.withMultipliedAlpha (alpha));
            g.fillPath (fill);
            g.restoreState();
        }
        else
        {
            g.setColour (pal.fill.withMultipliedAlpha (alpha));
            g.fillPath (fill);
        }
        if (! mods.neutral())                                                // what was drawn, before the modifiers
        {
            Path raw;
            for (int i = 0; i < shapePoints; ++i)
            {
                const float x = xAt (i), y = yAt (shape[(size_t) i]);
                if (i == 0) raw.startNewSubPath (x, y); else raw.lineTo (x, y);
            }
            g.setColour (pal.line.withMultipliedAlpha (0.38f * alpha));
            g.strokePath (raw, PathStrokeType (1.0f));
        }
        drawStroke (g, pal, line, pal.line, 1.8f, alpha);

        if (drawnLoop)
            for (float m : { drawnLs, drawnLe })
            {
                const float x = b.getX() + b.getWidth() * m;
                g.setColour (pal.line.withAlpha (0.85f));
                g.fillRect (x - 0.75f, b.getY(), 1.5f, b.getHeight());
                Path handle;
                handle.addTriangle (x - 6.0f, full.getBottom() - 1.0f, x + 6.0f, full.getBottom() - 1.0f, x, full.getBottom() - 11.0f);
                g.setColour (Colours::white);
                g.fillPath (handle);
                g.setColour (Colours::black);
                g.strokePath (handle, PathStrokeType (1.0f));
            }
        if (drawnPos >= 0.0f)                                                // where the envelope is, while a note plays
        {
            const float x = b.getX() + b.getWidth() * jlimit (0.0f, 1.0f, drawnPos);
            const float y = yAt (readShape (shown, (double) drawnPos));
            g.setColour (Colours::white.withAlpha (0.9f));
            g.fillRect (x - 0.75f, b.getY(), 1.5f, b.getHeight());
            g.fillEllipse (x - 3.5f, y - 3.5f, 7.0f, 7.0f);
        }
        if (warpMode)
        {
            g.setColour (pal.line.withAlpha (0.8f));
            g.setFont (titleFont (pal, 9.5f * (pal.flat ? 1.2f : 1.0f)));
            g.drawText ("WARP", full.reduced (7.0f, 4.0f), Justification::topRight);
        }
        drawScreenEdge (g, pal, full, 9.0f);
    }

    void mouseDown (const MouseEvent& e) override
    {
        const auto n = norm (e.position);
        grabbed = -1;
        if (proc.modMap.isPicking())                       // MAP is open: the click picks the envelope's amount
        {
            picked = state.getParameter (envId (env, "amt"));
            if (picked != nullptr) picked->beginChangeGesture();
            return;
        }
        if (drawnLoop && e.position.y > (float) getHeight() - 16.0f)
        {
            const float reach = 10.0f / jmax (1.0f, plotArea().getWidth());
            const float ds = std::abs (n.x - drawnLs), de = std::abs (n.x - drawnLe);
            if (jmin (ds, de) < reach) grabbed = ds <= de ? 0 : 1;
        }
        if (grabbed >= 0)
        {
            if (auto* p = grabbed == 1 ? loopEnd : loopStart) p->beginChangeGesture();
            moveMarker (grabbed == 1, n.x);
            return;
        }
        dragging = true;
        beginStroke (n);
    }
    void mouseDrag (const MouseEvent& e) override
    {
        if (grabbed >= 0) moveMarker (grabbed == 1, norm (e.position).x);
        else if (dragging) strokeTo (norm (e.position));
    }
    void mouseUp (const MouseEvent&) override
    {
        if (grabbed >= 0) if (auto* p = grabbed == 1 ? loopEnd : loopStart) p->endChangeGesture();
        if (picked != nullptr) picked->endChangeGesture();
        picked = nullptr;
        grabbed = -1;
        dragging = false;
    }

private:
    // the two loop markers' handles, for MAP: where they are now
    void placeSpots()
    {
        const auto b = plotArea();
        const float ls = loopStart != nullptr ? loopStart->getValue() : 0.0f, le = loopEnd != nullptr ? loopEnd->getValue() : 1.0f;
        startSpot.setBounds (roundToInt (b.getX() + b.getWidth() * ls) - 8, getHeight() - 16, 16, 16);
        endSpot.setBounds (roundToInt (b.getX() + b.getWidth() * le) - 8, getHeight() - 16, 16, 16);
    }
    Rectangle<float> plotArea() const                      { return getLocalBounds().toFloat().reduced (5.0f, 6.0f); }
    Point<float> norm (Point<float> p) const
    {
        const auto b = plotArea();
        return { jlimit (0.0f, 1.0f, (p.x - b.getX()) / jmax (1.0f, b.getWidth())), jlimit (0.0f, 1.0f, (b.getBottom() - p.y) / jmax (1.0f, b.getHeight())) };
    }
    static int indexAt (float x)                           { return jlimit (0, shapePoints - 1, roundToInt (x * (float) (shapePoints - 1))); }
    void plot (Point<float> a, Point<float> b)
    {
        const int ia = indexAt (a.x), ib = indexAt (b.x);
        for (int i = jmin (ia, ib); i <= jmax (ia, ib); ++i)
        {
            const float t = ia == ib ? 1.0f : (float) (i - ia) / (float) (ib - ia);
            shape[(size_t) i] = jlimit (0.0f, 1.0f, a.y + (b.y - a.y) * t);
        }
    }
    void commit()
    {
        proc.setShape (env, shape);
        modifyShape (shape, shown, mods);
        repaint();
        if (onChange) onChange();
    }
    bool active() const
    {
        if (std::abs (paramValue (state, envId (env, "amt"))) > 1.0e-4f) return true;
        return env == envPitchImpact && paramValue (state, "pi_abs") > 0.5f;
    }

    BassProcessor& proc;
    APVTS& state;
    const int env;
    RangedAudioParameter* loopOn = nullptr;
    RangedAudioParameter* loopStart = nullptr;
    RangedAudioParameter* loopEnd = nullptr;
    RangedAudioParameter* picked = nullptr;                // held for MAP while the mouse is down
    MapSpot startSpot, endSpot;
    Shape shape {}, shown {}, start {};
    Modifiers mods;
    Point<float> from, last;
    bool dragging = false, drawnLoop = false, drawnLive = true;
    int grabbed = -1;
    float drawnPos = -1.0f, drawnLs = 0.5f, drawnLe = 1.0f;
};

// ====================================================================================================================================
// An envelope with everything that belongs to it: the display, the shape library, Warp and Loop, and its five knobs.
class EnvModule final : public Panel
{
public:
    enum Layout { wide, compact, side };      // knobs under the display; the same with the tools on their own row; knobs beside it

    EnvModule (BassProcessor& p, int envIndex, Layout l)
        : Panel (envName (envIndex)), proc (p), env (envIndex), layout (l),
          display (make<EnvDisplay> (p, envIndex)), library (make<Stepper>()), warp (make<TextButton> ("WARP")),
          loop (make<ParamButton> (p.apvts, envId (envIndex, "loop"), "LOOP"))
    {
        auto& a = proc.apvts;
        const bool pitch = isPitchEnv (env);
        titleHeight = layout == compact ? 26 : 28;
        titleSize = layout == compact ? 13.5f : 15.0f;
        knobs.push_back (&make<Knob> (a, envId (env, "att"), "attack"));
        knobs.push_back (&make<Knob> (a, envId (env, "rel"), "release"));
        auto& speed = make<Knob> (a, envSpeedId (env), pitch ? "time" : "rate");
        if (! pitch)
            speed.valueText = [this]
            {
                const float v = paramValue (proc.apvts, envSpeedId (env));
                return paramValue (proc.apvts, "ev_sync") > 0.5f ? String (syncRateName (nearestSyncRate (v))) : String (v, 2) + " Hz";
            };
        knobs.push_back (&speed);
        knobs.push_back (&make<Knob> (a, envId (env, "drift"), "drift"));
        knobs.push_back (&make<Knob> (a, envId (env, "amt"), pitch ? "pitch" : "amount"));
        knobs[0]->setTooltip ("Attack: how long the envelope takes to come in when a note starts");
        knobs[1]->setTooltip ("Release: how long it takes to let go when the note ends");
        knobs[2]->setTooltip (pitch ? "How long the envelope lasts" : "How fast the envelope plays: a note length when SYNC is on, times a second when it is off");
        knobs[3]->setTooltip ("Drift: each note plays the envelope a little differently");
        knobs[4]->setTooltip (pitch ? "How far the pitch moves, in semitones" : "How much this envelope does. At zero it is off.");

        warp.setClickingTogglesState (true);
        skweepy::ui::setMapParam (warp, {});               // MAP: Warp is a way of drawing, not a parameter: it is left alone
        warp.setTooltip ("Warp: a drag on the display bends the whole shape instead of drawing");
        warp.onClick = [this] { display.warpMode = warp.getToggleState();  display.repaint(); };
        display.onChange = [this] { refresh(); };
        loop.setTooltip ("Loop: the part between the two markers repeats while the note is held");
        library.setTooltip ("The shape library: step through it with the arrows, or click for the list");
        library.onStep = [this] (int d) { step (d); };
        library.onOpen = [this]
        {
            PopupMenu m;
            const int now = proc.getShapeLibraryIndex (env);
            for (int i = 0; i < numLibraryShapes; ++i) m.addItem (i + 1, libraryShapeName (i), true, i == now);
            m.showMenuAsync (PopupMenu::Options().withTargetComponent (library), [this] (int r) { if (r > 0) { proc.setLibraryShape (env, r - 1);  refresh(); } });
        };
        refresh();
    }

    void step (int delta)
    {
        const int i = proc.getShapeLibraryIndex (env), n = numLibraryShapes;
        proc.setLibraryShape (env, i < 0 ? (delta > 0 ? 0 : n - 1) : (i + delta + n) % n);
        refresh();
    }
    String shapeName() const
    {
        const int i = proc.getShapeLibraryIndex (env);
        return i < 0 ? String ("Drawn") : String (libraryShapeName (i));
    }
    void setExtra (Component& c, int width)                { extra = &c;  extraWidth = width;  resized(); }    // sits at the right of the title
    void tick() override                                   { Panel::tick();  refresh(); }

    void resized() override
    {
        auto r = getLocalBounds().reduced (10, 0).withTrimmedBottom (8);
        auto head = r.removeFromTop (titleHeight).reduced (0, 3);
        auto placeTools = [this] (Rectangle<int> row)
        {
            loop.setBounds (row.removeFromRight (50));
            row.removeFromRight (4);
            warp.setBounds (row.removeFromRight (54));
            row.removeFromRight (6);
            library.setBounds (row.removeFromRight (jmin (190, row.getWidth())));
        };
        if (extra != nullptr) { extra->setBounds (head.removeFromRight (extraWidth));  head.removeFromRight (6); }
        if (layout != compact) placeTools (head.withTrimmedLeft (jmin (190, head.getWidth() / 3)));

        const int n = (int) knobs.size();
        if (layout == side)
        {
            auto ks = r.removeFromRight (n * 60);
            r.removeFromRight (8);
            display.setBounds (r);
            ks = ks.withSizeKeepingCentre (ks.getWidth(), jmin (78, ks.getHeight()));
            for (int i = 0; i < n; ++i) knobs[(size_t) i]->setBounds (ks.removeFromLeft (60).reduced (2, 0));
            return;
        }
        auto ks = r.removeFromBottom (layout == compact ? 58 : 66);
        r.removeFromBottom (4);
        if (layout == compact) { placeTools (r.removeFromBottom (24));  r.removeFromBottom (4); }
        display.setBounds (r);
        const int w = jmin (layout == compact ? 60 : 92, ks.getWidth() / n);
        ks = ks.withSizeKeepingCentre (w * n, ks.getHeight());
        for (int i = 0; i < n; ++i) knobs[(size_t) i]->setBounds (ks.removeFromLeft (w).reduced (2, 0));
    }

    BassProcessor& proc;
    const int env;
    const Layout layout;
    EnvDisplay& display;
    Stepper& library;
    TextButton& warp;
    ParamButton& loop;
    std::vector<Knob*> knobs;

private:
    void refresh()                                         { library.setText (shapeName().toUpperCase()); }
    Component* extra = nullptr;
    int extraWidth = 0;
};

// ====================================================================================================================================
// The core: a picture of the seed. Every seed is its own figure; it swells with the level while a note plays.
class CoreView final : public Component, public Ticking, public SettableTooltipClient
{
public:
    explicit CoreView (BassProcessor& p) : proc (p)        { setTooltip ("The core: every seed has its own figure. It moves when CORE MUTATE moves the seed."); }
    void tick() override
    {
        const auto st = proc.getStatus();
        const float level = jlimit (0.0f, 1.0f, std::sqrt (st.level) * 1.3f);
        shownLevel = jmax (level, shownLevel * 0.88f);
        const float s = st.note >= 0 ? st.seed : paramValue (proc.apvts, "seed");
        if (differs (s, seed, 0.002f) || differs (shownLevel, drawnLevel, 0.01f)) { seed = s;  drawnLevel = shownLevel;  repaint(); }
    }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        const auto full = getLocalBounds().toFloat();
        drawScreen (g, pal, full, 9.0f);
        float m[numMutations];
        mutationVector (seed, 0, m);
        const auto c = full.getCentre();
        const float radius = jmin (full.getWidth(), full.getHeight()) * 0.5f - 8.0f;
        const float pi2 = MathConstants<float>::twoPi;
        for (int ring = 0; ring < 4; ++ring)
        {
            const int dots = 20 + ring * 10;
            const float base = radius * (0.24f + 0.2f * (float) ring) * (1.0f + 0.14f * drawnLevel);
            for (int i = 0; i < dots; ++i)
            {
                const float a = pi2 * (float) i / (float) dots;
                float wave = 0.0f;
                for (int h = 0; h < 3; ++h) wave += m[(ring * 3 + h) % numMutations] * std::sin ((float) (h + 2 + ring) * a + 6.0f * m[(ring + h + 4) % numMutations]);
                const float rr = jlimit (2.0f, radius, base * (1.0f + 0.22f * wave));
                const float size = 2.0f + 1.6f * drawnLevel + 1.2f * std::abs (wave);
                g.setColour (pal.line.withAlpha (jlimit (0.45f, 1.0f, 0.85f + 0.3f * drawnLevel - 0.12f * (float) ring)));
                g.fillEllipse (c.x + rr * std::cos (a) - size * 0.5f, c.y + rr * std::sin (a) - size * 0.5f, size, size);
            }
        }
        drawScreenEdge (g, pal, full, 9.0f);
    }
private:
    BassProcessor& proc;
    float seed = 0.0f, shownLevel = 0.0f, drawnLevel = 0.0f;
};

// ====================================================================================================================================
// The crossover: where the sound is cut into lows, the middle (which the band filter works on) and highs. The two lines are the
// crossover frequencies as they are for the note that plays; drag them to move the fixed frequencies.
// For MAP each line has its side of the picture: a modulator dropped there, or a click with the MAP panel open, goes to that line's
// fixed frequency (the same side a drag would take hold of).
class CrossoverView final : public Component, public Ticking, public SettableTooltipClient
{
public:
    explicit CrossoverView (BassProcessor& p) : proc (p), lowSide (p, "x_lfreq"), highSide (p, "x_hfreq")
    {
        low = dynamic_cast<RangedAudioParameter*> (p.apvts.getParameter ("x_lfreq"));
        high = dynamic_cast<RangedAudioParameter*> (p.apvts.getParameter ("x_hfreq"));
        setTooltip ("The three bands. The lines follow the note by the two ratios, or stay at the two frequencies, as MIX is set. Drag a line to move its frequency.");
        addAndMakeVisible (lowSide);
        addAndMakeVisible (highSide);
    }
    void tick() override
    {
        const auto st = proc.getStatus();
        if (differs (st.lowHz, lowHz, 0.5f) || differs (st.highHz, highHz, 2.0f)) { lowHz = st.lowHz;  highHz = st.highHz;  placeSides();  repaint(); }
    }
    void resized() override                                { placeSides(); }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        const auto full = getLocalBounds().toFloat();
        const auto b = area();
        drawScreen (g, pal, full, 9.0f);
        g.setFont (labelFont (pal, 10.0f));
        for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
        {
            const float x = xFor (f);
            g.setColour (pal.displayGrid);
            g.fillRect (x, b.getY(), 0.5f, b.getHeight());
            g.setColour (pal.line.withAlpha (0.55f));
            g.drawText (f >= 1000.0 ? String ((int) (f / 1000.0)) + "k" : String ((int) f), Rectangle<float> (x - 16.0f, b.getBottom() + 1.0f, 32.0f, 11.0f), Justification::centred);
        }
        const double fl = jlimit (20.0, 20000.0, (double) lowHz), fh = jlimit (fl, 20000.0, (double) highHz);
        auto band = [&] (int which, double f)
        {
            const double lo = 1.0 / (1.0 + std::pow (f / fl, 4.0)), hi = std::pow (f / fh, 4.0) / (1.0 + std::pow (f / fh, 4.0));
            return which == 0 ? lo : which == 2 ? (1.0 - lo) * hi : (1.0 - lo) * (1.0 - hi);
        };
        static const char* names[] { "LOW", "MID", "HIGH" };
        for (int which = 0; which < 3; ++which)
        {
            Path p;
            p.startNewSubPath (b.getX(), b.getBottom());
            for (int i = 0; i <= 120; ++i)
            {
                const double f = 20.0 * std::pow (1000.0, (double) i / 120.0);
                p.lineTo (b.getX() + b.getWidth() * (float) i / 120.0f, b.getBottom() - b.getHeight() * 0.86f * (float) band (which, f));
            }
            p.lineTo (b.getRight(), b.getBottom());
            p.closeSubPath();
            g.setColour (pal.fill.withMultipliedAlpha (which == 1 ? 1.0f : 0.6f));
            g.fillPath (p);
            g.setColour (pal.line.withAlpha (0.8f));
            g.strokePath (p, PathStrokeType (1.2f));
            const float x0 = which == 0 ? b.getX() : xFor (which == 1 ? fl : fh), x1 = which == 0 ? xFor (fl) : which == 1 ? xFor (fh) : b.getRight();
            g.setColour (pal.line);
            g.setFont (titleFont (pal, 10.5f * (pal.flat ? 1.2f : 1.0f)));
            g.drawText (names[which], Rectangle<float> (x0, b.getY() + 2.0f, jmax (10.0f, x1 - x0), 12.0f), Justification::centred);
        }
        for (double f : { fl, fh })
        {
            const float x = xFor (f);
            g.setColour (Colours::white);
            g.fillRect (x - 1.0f, b.getY(), 2.0f, b.getHeight());
            g.setFont (labelFont (pal, 10.5f));
            const String t = f >= 1000.0 ? String (f / 1000.0, 2) + " kHz" : String (roundToInt (f)) + " Hz";
            g.drawText (t, Rectangle<float> (x + 4.0f, b.getBottom() - 14.0f, 70.0f, 12.0f), Justification::centredLeft);
        }
        drawScreenEdge (g, pal, full, 9.0f);
    }
    void mouseDown (const MouseEvent& e) override
    {
        const float dl = std::abs (e.position.x - xFor (lowHz)), dh = std::abs (e.position.x - xFor (highHz));
        grabbed = dl <= dh ? low : high;
        if (grabbed != nullptr) { grabbed->beginChangeGesture();  mouseDrag (e); }
    }
    void mouseDrag (const MouseEvent& e) override
    {
        if (grabbed == nullptr) return;
        const auto b = area();
        const double f = 20.0 * std::pow (1000.0, (double) jlimit (0.0f, 1.0f, (e.position.x - b.getX()) / b.getWidth()));
        grabbed->setValueNotifyingHost (grabbed->convertTo0to1 ((float) f));
    }
    void mouseUp (const MouseEvent&) override              { if (grabbed != nullptr) grabbed->endChangeGesture();  grabbed = nullptr; }
private:
    void placeSides()                                      // the picture is shared out half way between the two lines
    {
        const int mid = jlimit (0, getWidth(), roundToInt ((xFor (lowHz) + xFor (highHz)) * 0.5f));
        lowSide.setBounds (0, 0, mid, getHeight());
        highSide.setBounds (mid, 0, getWidth() - mid, getHeight());
    }
    Rectangle<float> area() const                          { return getLocalBounds().toFloat().reduced (6.0f, 5.0f).withTrimmedBottom (11.0f); }
    float xFor (double f) const
    {
        const auto b = area();
        return b.getX() + b.getWidth() * (float) (std::log (jlimit (20.0, 20000.0, f) / 20.0) / std::log (1000.0));
    }
    BassProcessor& proc;
    RangedAudioParameter* low = nullptr;
    RangedAudioParameter* high = nullptr;
    RangedAudioParameter* grabbed = nullptr;
    MapSpot lowSide, highSide;
    float lowHz = 150.0f, highHz = 1200.0f;
};

// ====================================================================================================================================
// The filter's response, worked out from the same structures the engine runs (s normalised to the cutoff).
inline double filterMagnitude (int type, double f, double fc, double res)
{
    using C = std::complex<double>;
    const C s (0.0, f / fc), one (1.0, 0.0);
    const double k = 2.0 - 1.94 * res;                       // the state-variable filters' damping
    const double lk = 3.9 * res;                             // the ladder's feedback
    auto svfDen = [&] (double kk) { return s * s + kk * s + one; };
    C h;
    switch (type)
    {
        case 0:  h = (1.0 + 0.35 * lk) / (std::pow (one + s, 4) + lk); break;
        case 1:  h = (1.0 + 0.35 * lk) * (one + s) * (one + s) / (std::pow (one + s, 4) + lk); break;
        case 2:  h = one / svfDen (k) / svfDen (1.41); break;
        case 3:  h = one / svfDen (k); break;
        case 4:  h = s * s / svfDen (k) * s * s / svfDen (1.41); break;
        case 5:  h = s * s / svfDen (k); break;
        case 6:  h = k * s / svfDen (k); break;
        case 7:  h = k * s / svfDen (k) * s / svfDen (1.0); break;
        case 8:  h = (s * s + one) / svfDen (k); break;
        case 9:
        case 10:
        {
            const double g = (type == 9 ? 1.0 : -1.0) * (0.2 + 0.78 * res);
            const C z = std::exp (C (0.0, -MathConstants<double>::twoPi * f / fc));
            h = (1.0 - 0.5 * res) / (one - g * z);
            break;
        }
        default:                                             // vowel: three formants that move together with the cutoff
        {
            const double kv = 0.35 - 0.25 * res;
            static const double at[] { 1.0, 2.2, 3.5 }, gain[] { 1.0, 0.55, 0.3 };
            for (int i = 0; i < 3; ++i)
            {
                const C si (0.0, f / (fc * at[i]));
                h += gain[i] * kv * si / (si * si + kv * si + one);
            }
            break;
        }
    }
    return std::abs (h);
}

// The big square filter editor. Across: the cutoff (20 Hz - 20 kHz). Up: the resonance. The curve is the filter's response; the
// bright line is where the cutoff is right now (envelope, breath, LFO and key tracking included) while a note plays.
// For MAP the picture stands for the cutoff, and each of the three readings at its top (Cutoff, Res, Drive) for its own parameter.
// With the MAP panel open a click picks one of them and moves nothing.
class FilterEditor final : public Component, public Ticking, public SettableTooltipClient
{
public:
    FilterEditor (BassProcessor& p, int synth)
        : state (p.apvts), proc (p), k (synth), spots { { { p, bid (synth, "cut") }, { p, bid (synth, "res") }, { p, bid (synth, "drive") } } }
    {
        skweepy::ui::setMapParam (*this, bid (k, "cut"));
        for (auto& s : spots) addAndMakeVisible (s);
        cut = dynamic_cast<RangedAudioParameter*> (state.getParameter (bid (k, "cut")));
        res = dynamic_cast<RangedAudioParameter*> (state.getParameter (bid (k, "res")));
        drive = dynamic_cast<RangedAudioParameter*> (state.getParameter (bid (k, "drive")));
        type = dynamic_cast<RangedAudioParameter*> (state.getParameter (bid (k, "ftype")));
        setTooltip ("Drag: cutoff (across) and resonance (up). Mouse wheel: filter drive. Double-click: reset.");
        setRepaintsOnMouseActivity (true);
    }
    std::function<void()> onUser;

    void tick() override
    {
        const std::array<float, 5> now { cut->getValue(), res->getValue(), drive->getValue(), type->getValue(), proc.getStatus().cutoff[(size_t) k] };
        if (now != last) { last = now;  repaint(); }
    }

    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        const auto full = getLocalBounds().toFloat();
        const auto b = plotArea();
        drawScreen (g, pal, full, 10.0f);
        g.setFont (labelFont (pal, 10.5f));
        for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
        {
            const float x = xFor (f);
            g.setColour (pal.displayGrid);
            g.fillRect (x, b.getY(), 0.5f, b.getHeight());
            g.setColour (pal.line.withAlpha (0.55f));
            g.drawText (f >= 1000.0 ? String ((int) (f / 1000.0)) + "k" : String ((int) f), Rectangle<float> (x - 20, b.getBottom() + 2, 40, 14), Justification::centred);
        }
        for (double db = -36.0; db <= 24.0; db += 12.0)
        {
            const float y = yForDb (db);
            g.setColour (pal.displayGrid.withMultipliedAlpha (std::abs (db) < 0.1 ? 2.0f : 1.0f));
            g.fillRect (b.getX(), y, b.getWidth(), 0.5f);
            g.setColour (pal.line.withAlpha (0.55f));
            if (db < 20.0) g.drawText ((db > 0 ? "+" : "") + String ((int) db), Rectangle<float> (b.getX() + 3, y - 13, 30, 12), Justification::centredLeft);
        }

        const int t = currentType();
        const double fc = cutHz(), r = resValue();
        Path curve, fill;
        const int n = 240;
        for (int i = 0; i <= n; ++i)
        {
            const float x = b.getX() + b.getWidth() * (float) i / (float) n;
            const double f = 20.0 * std::pow (1000.0, (double) i / (double) n);
            const double db = 20.0 * std::log10 (std::max (1.0e-6, filterMagnitude (t, f, fc, r)));
            const float y = jlimit (b.getY(), b.getBottom(), yForDb (db));
            if (i == 0) { curve.startNewSubPath (x, y);  fill.startNewSubPath (x, b.getBottom()); }
            fill.lineTo (x, y);
            curve.lineTo (x, y);
        }
        fill.lineTo (b.getRight(), b.getBottom());
        fill.closeSubPath();
        g.setColour (pal.fill);
        g.fillPath (fill);
        drawStroke (g, pal, curve, pal.line, 2.0f);

        const float live = proc.getStatus().cutoff[(size_t) k];             // where the cutoff is now, while a note plays
        if (live > 0.0f)
        {
            const float x = xFor (live);
            g.setColour (Colours::white.withAlpha (0.8f));
            g.fillRect (x - 0.8f, b.getY(), 1.6f, b.getHeight());
            g.setFont (titleFont (pal, 9.0f * (pal.flat ? 1.2f : 1.0f)));
            g.drawText ("NOW", Rectangle<float> (x + 3, b.getY() + 2, 40, 12), Justification::centredLeft);
        }

        const auto h = handlePos();                                          // the handle: cutoff across, resonance up
        g.setColour (Colours::white.withAlpha (isMouseOverOrDragging() ? 0.35f : 0.2f));
        g.fillEllipse (Rectangle<float> (30, 30).withCentre (h));
        g.setColour (Colours::white);
        g.fillEllipse (Rectangle<float> (15, 15).withCentre (h));
        g.setColour (Colours::black);
        g.drawEllipse (Rectangle<float> (15, 15).withCentre (h), 1.6f);
        g.fillEllipse (Rectangle<float> (5, 5).withCentre (h));

        g.setColour (pal.line);
        g.setFont (titleFont (pal, 12.5f * (pal.flat ? 1.2f : 1.0f)));
        g.drawText (String (filterTypeNames()[(size_t) t]).toUpperCase(), Rectangle<float> (b.getX() + 8, b.getY() + 6, 260, 16), Justification::centredLeft);
        g.setColour (pal.line.withAlpha (0.75f));
        g.setFont (labelFont (pal, 12.0f));
        static const char* names[] { "Cutoff ", "Res ", "Drive " };
        static const char* ids[] { "cut", "res", "drive" };
        for (int i = 0; i < 3; ++i) g.drawText (names[i] + paramText (state, bid (k, ids[i])), readingArea (i), Justification::centredLeft);
        drawScreenEdge (g, pal, full, 10.0f);
    }
    void resized() override
    {
        for (int i = 0; i < 3; ++i) spots[(size_t) i].setBounds (readingArea (i).toNearestInt().expanded (0, 3));
    }

    void mouseDown (const MouseEvent& e) override
    {
        if (proc.modMap.isPicking())                       // MAP is open: the click picks the cutoff
        {
            picked = true;
            cut->beginChangeGesture();
            return;
        }
        cut->beginChangeGesture();  res->beginChangeGesture();
        dragging = true;
        setFrom (e.position);
        if (onUser) onUser();
    }
    void mouseDrag (const MouseEvent& e) override           { if (dragging) setFrom (e.position); }
    void mouseUp (const MouseEvent&) override
    {
        if (picked) { picked = false;  cut->endChangeGesture(); }
        if (! dragging) return;
        dragging = false;
        cut->endChangeGesture();  res->endChangeGesture();
    }
    void mouseDoubleClick (const MouseEvent&) override
    {
        if (proc.modMap.isPicking()) return;
        for (auto* p : { cut, res, drive }) { p->beginChangeGesture();  p->setValueNotifyingHost (p->getDefaultValue());  p->endChangeGesture(); }
        if (onUser) onUser();
    }
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w) override
    {
        drive->beginChangeGesture();
        drive->setValueNotifyingHost (jlimit (0.0f, 1.0f, drive->getValue() + (w.deltaY + w.deltaX) * 0.25f));
        drive->endChangeGesture();
        if (onUser) onUser();
    }

private:
    Rectangle<float> plotArea() const                      { return getLocalBounds().toFloat().reduced (10.0f, 10.0f).withTrimmedBottom (14.0f); }
    Rectangle<float> readingArea (int i) const             // the three readings under the filter's name, side by side
    {
        const auto b = plotArea();
        const float w = jmin (112.0f, (b.getWidth() - 16.0f) / 3.0f);
        return { b.getX() + 8.0f + w * (float) i, b.getY() + 22.0f, w, 14.0f };
    }
    float xFor (double f) const
    {
        const auto b = plotArea();
        return b.getX() + b.getWidth() * (float) (std::log (jlimit (20.0, 20000.0, f) / 20.0) / std::log (1000.0));
    }
    float yForDb (double db) const
    {
        const auto b = plotArea();
        return b.getY() + b.getHeight() * (float) ((24.0 - db) / 60.0);
    }
    int currentType() const                                { return jlimit (0, 11, (int) std::lround (paramValue (state, bid (k, "ftype")))); }
    double cutHz() const                                   { return (double) paramValue (state, bid (k, "cut")); }
    double resValue() const                                { return (double) paramValue (state, bid (k, "res")); }
    Point<float> handlePos() const
    {
        const auto b = plotArea().reduced (6.0f);
        return { xFor (cutHz()), b.getBottom() - b.getHeight() * (float) resValue() };
    }
    void setFrom (Point<float> p)
    {
        const auto b = plotArea();
        const auto inner = b.reduced (6.0f);
        const double f = 20.0 * std::pow (1000.0, (double) jlimit (0.0f, 1.0f, (p.x - b.getX()) / b.getWidth()));
        cut->setValueNotifyingHost (cut->convertTo0to1 ((float) f));
        res->setValueNotifyingHost (res->convertTo0to1 (jlimit (0.0f, 1.0f, (inner.getBottom() - p.y) / inner.getHeight())));
    }

    APVTS& state;
    BassProcessor& proc;
    const int k;
    RangedAudioParameter* cut = nullptr;
    RangedAudioParameter* res = nullptr;
    RangedAudioParameter* drive = nullptr;
    RangedAudioParameter* type = nullptr;
    std::array<float, 5> last {};
    std::array<MapSpot, 3> spots;
    bool dragging = false, picked = false;
};

// ====================================================================================================================================
// One cycle of the synth's wave as it is set (dim), and where the filter envelope's Wave Sweep takes it at the envelope's top (bright).
class WaveView final : public Component, public Ticking, public SettableTooltipClient
{
public:
    WaveView (APVTS& s, int synth) : state (s), k (synth)
    {
        setTooltip ("The wave (dim) and where the filter envelope's Wave Sweep takes it (bright)");
        for (const char* id : { "sweep", "table", "pos" })
            if (auto* p = state.getParameter (bid (k, id))) watched.push_back (p);
    }
    void tick() override
    {
        std::vector<float> now;
        for (auto* p : watched) now.push_back (p->getValue());
        if (now != last) { last = now;  repaint(); }
    }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        const auto b = getLocalBounds().toFloat();
        drawScreen (g, pal, b, 9.0f);
        g.setColour (pal.displayGrid);
        g.fillRect (b.getX() + 4, b.getCentreY(), b.getWidth() - 8, 0.5f);
        const float sweep = v ("sweep");
        const bool swept = std::abs (sweep) > 0.001f;
        drawCycle (g, 0.0f, pal.line.withMultipliedAlpha (swept ? 0.4f : 1.0f), swept ? 1.3f : 1.9f);
        if (swept) drawCycle (g, sweep, pal.line, 1.9f);
        g.setColour (pal.line.withAlpha (0.7f));
        g.setFont (titleFont (pal, 9.0f * (pal.flat ? 1.2f : 1.0f)));
        g.drawText (swept ? "WAVE SWEEP " + paramText (state, bid (k, "sweep")) : String ("WAVE SWEEP OFF"), b.reduced (7, 4), Justification::topRight);
        drawScreenEdge (g, pal, b, 9.0f);
    }

private:
    float v (const char* id) const                         { return state.getParameter (bid (k, id)) != nullptr ? paramValue (state, bid (k, id)) : 0.0f; }
    float sample (float t, float timbre) const
    {
        const auto& table = wt::Library::get().table ((int) std::lround (v ("table")));
        return table.read (table.pick (jlimit (0.0f, 1.0f, v ("pos") + timbre)), wt::toPhase ((double) t), 0);
    }
    void drawCycle (Graphics& g, float timbre, Colour c, float thickness)
    {
        const auto b = getLocalBounds().toFloat().reduced (7.0f, 9.0f);
        Path p;
        const int n = 160;
        std::vector<float> ys ((size_t) n + 1);
        float peak = 1.0e-3f;
        for (int i = 0; i <= n; ++i) { ys[(size_t) i] = sample ((float) i / (float) n, timbre);  peak = std::max (peak, std::abs (ys[(size_t) i])); }
        for (int i = 0; i <= n; ++i)
        {
            const float x = b.getX() + b.getWidth() * (float) i / (float) n;
            const float y = b.getCentreY() - b.getHeight() * 0.5f * ys[(size_t) i] / peak;
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        g.setColour (c);
        g.strokePath (p, PathStrokeType (thickness, PathStrokeType::curved, PathStrokeType::rounded));
    }

    APVTS& state;
    const int k;
    std::vector<RangedAudioParameter*> watched;
    std::vector<float> last;
};

// ====================================================================================================================================
// a live bar: the output level or the breath
class Meter final : public Component, public Ticking, public SettableTooltipClient
{
public:
    Meter (BassProcessor& p, bool breathMeter) : proc (p), breath (breathMeter)   { setTooltip (breath ? "Breath" : "Output level"); }
    void tick() override
    {
        const auto st = proc.getStatus();
        const float v = breath ? st.breath : jlimit (0.0f, 1.0f, std::sqrt (st.level) * 1.2f);
        shown = std::max (v, shown * 0.85f);
        if (differs (shown, drawn, 0.004f)) { drawn = shown;  repaint(); }
    }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        const auto b = getLocalBounds().toFloat();
        drawMeter (g, pal, b, drawn, breath ? pal.line.withAlpha (0.65f) : pal.accent);
    }
private:
    BassProcessor& proc;
    const bool breath;
    float shown = 0.0f, drawn = 0.0f;
};

// the last note, to drag out: into a track, or into a sampler
class ExportTile final : public Component, public SettableTooltipClient
{
public:
    explicit ExportTile (BassProcessor& p) : proc (p)
    {
        setTooltip ("Drag this into a track or a sampler: the last note you played, as a WAV file (one bar long)");
        setMouseCursor (MouseCursor::DraggingHandCursor);
        setRepaintsOnMouseActivity (true);
    }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        const auto r = getLocalBounds().toFloat().reduced (2.0f);
        drawPill (g, pal, getLocalBounds().toFloat(), false, isMouseOver(), false, 1.0f, 0, 11.0f);
        Path wave;                                                          // a little wave, so it reads as sound
        const auto w = r.reduced (9.0f, 6.0f).removeFromTop (r.getHeight() * 0.42f);
        for (int i = 0; i <= 40; ++i)
        {
            const float t = (float) i / 40.0f;
            const float y = w.getCentreY() - w.getHeight() * 0.5f * std::sin (t * 19.0f) * (1.0f - t);
            if (i == 0) wave.startNewSubPath (w.getX(), y); else wave.lineTo (w.getX() + w.getWidth() * t, y);
        }
        g.setColour (pal.accent);
        g.strokePath (wave, PathStrokeType (1.6f));
        g.setColour (pal.ink);
        g.setFont (titleFont (pal, 9.5f * (pal.flat ? 1.2f : 1.0f)));
        g.drawText ("DRAG NOTE", r.withTrimmedTop (r.getHeight() * 0.52f), Justification::centred);
    }
    void mouseDrag (const MouseEvent& e) override
    {
        if (started || e.getDistanceFromDragStart() < 6) return;
        started = true;
        const File f = proc.exportLastNote();
        if (f.existsAsFile()) DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
    }
    void mouseUp (const MouseEvent&) override              { started = false; }
private:
    BassProcessor& proc;
    bool started = false;
};

// ====================================================================================================================================
// A section of a page under the hood: a title and a grid of controls, each made from its parameter (a knob, a menu or a switch).
class Section final : public Panel
{
public:
    Section (BassProcessor& p, const String& name, int cols, int rowH = 72) : Panel (name), proc (p), columns (cols), rowHeight (rowH)   {}

    Section& add (const String& id, const String& label, int span = 0)
    {
        auto& a = proc.apvts;
        auto* param = a.getParameter (id);
        if (param == nullptr) return *this;
        if (dynamic_cast<AudioParameterChoice*> (param) != nullptr)
        {
            auto& c = make<Choice> (a, id, label);
            c.onUser = [this] { if (onEdit) onEdit(); };
            cells.push_back ({ &c, span > 0 ? span : 2, false });
        }
        else if (dynamic_cast<AudioParameterBool*> (param) != nullptr)
        {
            auto& b = make<ParamButton> (a, id, label);
            b.onUser = [this] { if (onEdit) onEdit(); };
            cells.push_back ({ &b, span > 0 ? span : 1, true });
        }
        else
        {
            auto& k = make<Knob> (a, id, label);
            k.onGesture = [this] { if (onEdit) onEdit(); };
            cells.push_back ({ &k, span > 0 ? span : 1, false });
        }
        return *this;
    }
    void setTop (Component& c, int height)                 { top = &c;  topHeight = height; }      // something over the grid; made with make<>()
    int rows() const
    {
        int n = 0, used = 0;
        for (const auto& c : cells) { if (used + c.span > columns) { ++n;  used = 0; }  used += c.span; }
        return n + (used > 0 ? 1 : 0);
    }
    int heightNeeded() const                               { return titleHeight + (top != nullptr ? topHeight + 6 : 0) + rows() * rowHeight + 8; }
    std::function<void()> onEdit;                          // the user changed something in here

    void resized() override
    {
        auto r = body();
        if (top != nullptr) { top->setBounds (r.removeFromTop (topHeight));  r.removeFromTop (6); }
        const float cw = (float) r.getWidth() / (float) columns;
        int used = 0, row = 0;
        for (const auto& c : cells)
        {
            if (used + c.span > columns) { ++row;  used = 0; }
            auto cell = Rectangle<float> ((float) r.getX() + cw * (float) used, (float) (r.getY() + row * rowHeight), cw * (float) c.span, (float) rowHeight).toNearestInt().reduced (2, 1);
            if (c.button) cell = cell.withSizeKeepingCentre (jmin (cell.getWidth(), 84), 28).translated (0, -6);
            c.component->setBounds (cell);
            used += c.span;
        }
    }
private:
    struct Cell { Component* component;  int span;  bool button; };
    BassProcessor& proc;
    const int columns, rowHeight;
    std::vector<Cell> cells;
    Component* top = nullptr;
    int topHeight = 0;
};

} // namespace skweepy::bass::ui
