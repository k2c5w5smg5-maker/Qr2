#include "StarEditor.h"

#include "../StarProcessor.h"
#include "../../ui/LoudnessPanel.h"

#include <map>

using namespace juce;

namespace skweepy::star
{
using namespace skweepy::bass::ui;

namespace
{

// ---- small helpers -------------------------------------------------------------------------------------------------------------------
// lays components left to right across r: a width above zero is fixed, zero shares what is left equally
void lay (Rectangle<int> r, std::initializer_list<std::pair<Component*, int>> items, int gap = 4)
{
    int fixed = 0, flexible = 0;
    for (const auto& it : items) { if (it.second > 0) fixed += it.second; else ++flexible; }
    const int room = r.getWidth() - fixed - gap * ((int) items.size() - 1);
    const int share = flexible > 0 ? jmax (10, room / flexible) : 0;
    for (const auto& it : items)
    {
        const int w = it.second > 0 ? it.second : share;
        if (it.first != nullptr) it.first->setBounds (r.removeFromLeft (w));
        else r.removeFromLeft (w);
        r.removeFromLeft (gap);
    }
}

float real (APVTS& s, const String& id)                 { return paramValue (s, id); }
int whole (APVTS& s, const String& id)                  { return roundToInt (paramValue (s, id)); }

// a page: owns its controls and remembers which parameter each one is tied to
class Page : public Component
{
public:
    explicit Page (StarProcessor& p) : proc (p), state (p.apvts)  {}
    StarProcessor& proc;
    APVTS& state;
    OwnedArray<Component> owned;
    StringArray ids;
    template <class T> T* own (T* c)    { owned.add (c);  return c; }

    Group& group (Component& parent, const String& title)
    {
        auto* g = own (new Group (title));
        parent.addAndMakeVisible (g);
        return *g;
    }
    Knob& knob (Component& parent, const String& id, const String& label, const String& tip = {})
    {
        auto* k = own (new Knob (state, id, label));
        if (tip.isNotEmpty()) k->setTooltip (tip);
        parent.addAndMakeVisible (k);  ids.add (id);
        return *k;
    }
    Choice& choice (Component& parent, const String& id, const String& label)
    {
        auto* c = own (new Choice (state, id, label));
        parent.addAndMakeVisible (c);  ids.add (id);
        return *c;
    }
    ParamButton& button (Component& parent, const String& id, const String& off, const String& on = {})
    {
        auto* b = own (new ParamButton (state, id, off, on));
        parent.addAndMakeVisible (b);  ids.add (id);
        return *b;
    }
    Title& title (Component& parent, const String& text, float size = 12.0f)
    {
        auto* t = own (new Title (text, size));
        parent.addAndMakeVisible (t);
        return *t;
    }
    virtual void tick() {}
};

// a phosphor trace with its glow
void trace (Graphics& g, const Path& p, Colour c, float thickness, float alpha = 1.0f)   { sleek::glowStroke (g, p, c, thickness, alpha); }

// ---- the dome's screen: both oscillators' waves, as an old oscilloscope draws them --------------------------------------------------
class DomeScope final : public Component
{
public:
    explicit DomeScope (StarProcessor& p) : proc (p)  { setInterceptsMouseClicks (false, false); }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        auto r = getLocalBounds().toFloat();
        // the graticule: rings and a cross, as on a round tube
        const auto c = r.getCentre();
        g.setColour (pal.displayGrid);
        for (int i = 1; i <= 3; ++i)
        {
            const float rx = r.getWidth() * 0.5f * (float) i / 3.0f, ry = r.getHeight() * 0.5f * (float) i / 3.0f;
            g.drawEllipse (c.x - rx, c.y - ry, rx * 2.0f, ry * 2.0f, 0.8f);
        }
        g.drawHorizontalLine (roundToInt (c.y), r.getX(), r.getRight());
        g.drawVerticalLine (roundToInt (c.x), r.getY(), r.getBottom());

        const auto st = proc.getStatus();
        const float swell = 0.55f + 0.45f * jlimit (0.0f, 1.0f, st.level * 3.0f);
        for (int k = numWt - 1; k >= 0; --k)
        {
            if (whole (proc.apvts, pid::osc (k, "on")) == 0) continue;
            const auto* t = proc.getDisplayTable (k);
            if (t == nullptr || t->empty()) continue;
            const int frame = jlimit (0, t->numFrames - 1, roundToInt (real (proc.apvts, pid::osc (k, "pos")) * (float) (t->numFrames - 1)));
            const float* d = t->data (frame, 2);
            const int n = wt::mipSize (2);
            Path p;
            const float amp = r.getHeight() * 0.36f * (k == 0 ? 1.0f : 0.8f);
            for (int i = 0; i <= n; ++i)
            {
                const float x = r.getX() + r.getWidth() * (float) i / (float) n;
                const float y = c.y - amp * jlimit (-1.2f, 1.2f, d[i % n]);
                if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
            }
            trace (g, p, k == 0 ? pal.line : runningLight().withSaturation (0.5f), k == 0 ? 1.8f : 1.3f, (k == 0 ? 1.0f : 0.75f) * swell);
        }
    }
private:
    StarProcessor& proc;
};

// ---- one oscillator's table: frames stacked back to front, the one playing lit ------------------------------------------------------
class TablePic final : public Component
{
public:
    TablePic (StarProcessor& p, int oscIndex) : proc (p), osc (oscIndex)  {}
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        auto r = getLocalBounds().toFloat();
        drawScreen (g, pal, r, 10.0f);
        const auto* t = proc.getDisplayTable (osc);
        auto inner = r.reduced (10.0f, 8.0f);
        auto foot = inner.removeFromBottom (14.0f);
        if (t != nullptr && ! t->empty())
        {
            const int n = wt::mipSize (3), frames = t->numFrames;
            const int shown = jmin (12, frames);
            const int now = jlimit (0, frames - 1, roundToInt (real (proc.apvts, pid::osc (osc, "pos")) * (float) (frames - 1)));
            const float depthX = inner.getWidth() * 0.18f, depthY = inner.getHeight() * 0.32f;
            const float w = inner.getWidth() - depthX, h = inner.getHeight() - depthY;
            auto drawFrame = [&] (int f, float u, Colour col, float th)
            {
                const float* d = t->data (f, 3);
                const float x0 = inner.getX() + depthX * (1.0f - u), y0 = inner.getY() + depthY * u + h * 0.5f;
                Path p;
                for (int i = 0; i <= n; ++i)
                {
                    const float x = x0 + w * (float) i / (float) n, y = y0 - h * 0.42f * jlimit (-1.2f, 1.2f, d[i % n]);
                    if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
                }
                g.setColour (col);
                g.strokePath (p, PathStrokeType (th));
            };
            for (int s = 0; s < shown; ++s)
            {
                const int f = shown > 1 ? roundToInt ((float) s * (float) (frames - 1) / (float) (shown - 1)) : 0;
                drawFrame (f, (float) s / (float) jmax (1, shown - 1), pal.line.withAlpha (0.16f), 1.0f);
            }
            const float u = frames > 1 ? (float) now / (float) (frames - 1) : 0.0f;
            const float* d = t->data (now, 3);
            Path p;
            const float x0 = inner.getX() + depthX * (1.0f - u), y0 = inner.getY() + depthY * u + h * 0.5f;
            for (int i = 0; i <= n; ++i)
            {
                const float x = x0 + w * (float) i / (float) n, y = y0 - h * 0.42f * jlimit (-1.2f, 1.2f, d[i % n]);
                if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
            }
            trace (g, p, pal.line, 1.6f);
            ignoreUnused (drawFrame);
        }
        g.setColour (pal.line.withAlpha (0.8f));
        g.setFont (spaced (10.5f, 0.1f));
        const String name = proc.getUserWavetableName (osc).isNotEmpty() && whole (proc.apvts, pid::osc (osc, "table")) == Tables::userIndex()
                                ? proc.getUserWavetableName (osc) : (t != nullptr ? String (t->name) : String());
        g.drawFittedText (name.toUpperCase(), foot.toNearestInt(), Justification::centredLeft, 1, 0.7f);
        sleek::screenEdge (g, r, 10.0f, pal.accent);
    }
private:
    StarProcessor& proc;
    int osc;
};

// ---- a level bar --------------------------------------------------------------------------------------------------------------------
class Bar final : public Component
{
public:
    explicit Bar (Colour c = {}) : colour (c)  { setInterceptsMouseClicks (false, false); }
    void set (float v)                                     { v = jlimit (0.0f, 1.0f, v);  if (std::abs (v - value) > 0.003f) { value = v;  repaint(); } }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        sleek::meter (g, getLocalBounds().toFloat(), value, colour.isTransparent() ? pal.accent : colour);
    }
private:
    Colour colour;
    float value = 0.0f;
};

// ---- an envelope's shape (amp envelope, and the modulators that are envelopes) ------------------------------------------------------
Path envelopePath (Rectangle<float> r, float delay, float attack, float hold, float decay, float sustain, float release, float curve)
{
    const auto len = [] (float ms) { return std::sqrt (jmax (0.0f, ms)) + 2.0f; };     // a square-root time axis: short and long both readable
    const float parts[] = { delay > 0.0f ? len (delay) : 0.0f, len (attack), hold > 0.0f ? len (hold) : 0.0f, len (decay), 14.0f, len (release) };
    float total = 0.0f;
    for (float p : parts) total += p;
    const float sx = r.getWidth() / total;
    const float bend = jmap (curve, 0.0f, 1.0f, 2.5f, 0.4f);
    float x = r.getX();
    Path p;
    p.startNewSubPath (x, r.getBottom());
    x += parts[0] * sx;  p.lineTo (x, r.getBottom());
    const auto seg = [&] (float x0, float y0, float x1, float y1, bool rise)
    {
        for (int i = 1; i <= 16; ++i)
        {
            const float u = (float) i / 16.0f, s = rise ? 1.0f - std::pow (1.0f - u, bend) : std::pow (u, 1.0f / bend);
            p.lineTo (x0 + (x1 - x0) * u, y0 + (y1 - y0) * s);
        }
    };
    const float top = r.getY(), sus = r.getBottom() - sustain * r.getHeight();
    seg (x, r.getBottom(), x + parts[1] * sx, top, true);  x += parts[1] * sx;
    x += parts[2] * sx;  p.lineTo (x, top);
    seg (x, top, x + parts[3] * sx, sus, false);  x += parts[3] * sx;
    x += parts[4] * sx;  p.lineTo (x, sus);
    seg (x, sus, x + parts[5] * sx, r.getBottom(), false);
    return p;
}

class EnvPic final : public Component
{
public:
    EnvPic (APVTS& s, String prefixAmp) : state (s), prefix (std::move (prefixAmp))  {}
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        auto r = getLocalBounds().toFloat();
        drawScreen (g, pal, r, 8.0f);
        const auto v = [this] (const char* w) { return real (state, prefix + w); };
        const auto p = envelopePath (r.reduced (10.0f, 8.0f), 0.0f, v ("attack"), v ("hold"), v ("decay"), v ("sustain"), v ("release"), v ("curve"));
        trace (g, p, pal.line, 1.5f);
        sleek::screenEdge (g, r, 8.0f, pal.accent);
    }
private:
    APVTS& state;
    String prefix;
};

// ---- a modulator: its envelope or its wave, and a dot where it is now ---------------------------------------------------------------
float lfoShapeAt (int shape, float u)
{
    switch (shape)
    {
        case 0: return std::sin (MathConstants<float>::twoPi * u);
        case 1: return u < 0.25f ? 4.0f * u : u < 0.75f ? 2.0f - 4.0f * u : 4.0f * u - 4.0f;
        case 2: return 2.0f * u - 1.0f;
        case 3: return 1.0f - 2.0f * u;
        case 4: return u < 0.5f ? 1.0f : -1.0f;
        case 5: { const int step = (int) (u * 8.0f);  return std::sin ((float) step * 12.9898f) * 0.9f; }
        default: { const float x = u * 8.0f;  const int i = (int) x;  const float f = x - (float) i;
                   const float a = std::sin ((float) i * 12.9898f) * 0.9f, b = std::sin ((float) (i + 1) * 12.9898f) * 0.9f;
                   return a + (b - a) * (0.5f - 0.5f * std::cos (MathConstants<float>::pi * f)); }
    }
}

class ModPic final : public Component
{
public:
    ModPic (StarProcessor& p, int slot) : proc (p), k (slot)  {}
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        auto r = getLocalBounds().toFloat();
        drawScreen (g, pal, r, 10.0f);
        auto inner = r.reduced (14.0f, 14.0f);
        auto& s = proc.apvts;
        const int type = whole (s, pid::mod (k, "type"));
        const auto v = [&] (const char* w) { return real (s, pid::mod (k, w)); };
        g.setColour (pal.displayGrid);
        g.drawHorizontalLine (roundToInt (inner.getCentreY()), inner.getX(), inner.getRight());
        if (type == mtEnv || type == mtExciter)
        {
            const auto p = envelopePath (inner, v ("delay"), v ("attack"), v ("hold"), v ("decay"), type == mtExciter ? 0.0f : v ("sustain"), v ("release"), v ("curve"));
            trace (g, p, pal.line, 1.7f);
        }
        else
        {
            const int shape = type == mtRandom ? 6 : whole (s, pid::mod (k, "shape"));
            const int shape2 = whole (s, pid::mod (k, "shape2")), every = whole (s, pid::mod (k, "every"));
            const bool bip = whole (s, pid::mod (k, "bipolar")) != 0;
            Path p;
            for (int i = 0; i <= 200; ++i)
            {
                const float u = (float) i / 200.0f, at = u * 2.0f + v ("phase"), ph = std::fmod (at, 1.0f);
                float w = lfoShapeAt (shape, ph);
                if (type == mtSwitcher)                     // the switcher: the two shapes in turn, or blended
                {
                    const float w2 = lfoShapeAt (shape2, ph);
                    w = every > 0 ? (((int) at & 1) == 0 ? w : w2) : w + (w2 - w) * v ("morph");
                }
                const float y = bip ? inner.getCentreY() - w * inner.getHeight() * 0.45f : inner.getBottom() - (w * 0.5f + 0.5f) * inner.getHeight();
                if (i == 0) p.startNewSubPath (inner.getX() + u * inner.getWidth(), y); else p.lineTo (inner.getX() + u * inner.getWidth(), y);
            }
            trace (g, p, pal.line, 1.7f);
        }
        // where it is now: a lamp on the right edge, as high as the modulator's value
        const float now = jlimit (-1.0f, 1.0f, proc.getStatus().mod[(size_t) k]);
        const float y = inner.getCentreY() - now * inner.getHeight() * 0.5f;
        g.setColour (runningLight().withAlpha (0.3f));
        g.fillEllipse (inner.getRight() - 4.0f, y - 7.0f, 14.0f, 14.0f);
        g.setColour (runningLight());
        g.fillEllipse (inner.getRight() + 0.0f, y - 3.0f, 6.0f, 6.0f);
        g.setColour (pal.line.withAlpha (0.8f));
        g.setFont (spaced (11.0f, 0.15f));
        g.drawText (String (modTypeNames()[(size_t) jlimit (0, numModTypes - 1, type)]).toUpperCase(), r.reduced (12.0f, 6.0f).removeFromBottom (16.0f), Justification::centredLeft);
        sleek::screenEdge (g, r, 10.0f, pal.accent);
    }
private:
    StarProcessor& proc;
    int k;
};

// ---- a performer's sixteen steps: drag a bar to set it; right-click a step to make it ramp into the next ------------------------------
class StepEditor final : public Component
{
public:
    StepEditor (StarProcessor& p, int performer) : proc (p), perf (performer)  {}
    int pattern() const                                    { return jlimit (0, perfPatterns - 1, whole (proc.apvts, pid::perf (perf, "pattern")) - 1); }
    void setStep (int step, float value)
    {
        step = jlimit (0, perfSteps - 1, step);
        proc.setPerfStep (perf, pattern(), step, jlimit (0.0f, 1.0f, value), proc.getPerfSlope (perf, pattern(), step));
        repaint();
    }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        auto r = getLocalBounds().toFloat();
        drawScreen (g, pal, r, 10.0f);
        auto inner = barArea();
        const int steps = whole (proc.apvts, pid::perf (perf, "steps"));
        const bool bip = whole (proc.apvts, pid::perf (perf, "bipolar")) != 0;
        const auto st = proc.getStatus();
        const bool on = whole (proc.apvts, pid::perf (perf, "on")) != 0;
        const float cw = inner.getWidth() / (float) perfSteps;
        if (bip)
        {
            g.setColour (pal.displayGrid);
            g.drawHorizontalLine (roundToInt (inner.getCentreY()), inner.getX(), inner.getRight());
        }
        Path ramp;
        for (int i = 0; i < perfSteps; ++i)
        {
            const float v = proc.getPerfValue (perf, pattern(), i), slope = proc.getPerfSlope (perf, pattern(), i);
            auto cell = Rectangle<float> (inner.getX() + cw * (float) i, inner.getY(), cw, inner.getHeight()).reduced (3.0f, 0.0f);
            const bool used = i < steps;
            const bool now = on && st.pattern[(size_t) perf] == pattern() && st.step[(size_t) perf] == i;
            const float base = bip ? cell.getCentreY() : cell.getBottom();
            const float top = cell.getBottom() - v * cell.getHeight();
            auto bar = Rectangle<float>::leftTopRightBottom (cell.getX(), jmin (base, top), cell.getRight(), jmax (base, top));
            g.setColour ((now ? runningLight() : pal.accent).withAlpha (used ? (now ? 0.85f : 0.5f) : 0.12f));
            g.fillRoundedRectangle (bar, 3.0f);
            g.setColour (pal.line.withAlpha (used ? 0.9f : 0.25f));
            g.fillRect (cell.getX(), top - 1.0f, cell.getWidth(), 2.0f);
            if (slope > 0.5f && used)
            {
                const float nv = proc.getPerfValue (perf, pattern(), (i + 1) % jmax (1, steps));
                ramp.startNewSubPath (cell.getCentreX(), top);
                ramp.lineTo (cell.getCentreX() + cw, cell.getBottom() - nv * cell.getHeight());
            }
        }
        if (! ramp.isEmpty()) trace (g, ramp, runningLight(), 1.4f, 0.9f);
        g.setColour (pal.line.withAlpha (0.75f));
        g.setFont (spaced (10.5f, 0.12f));
        g.drawText ("PATTERN " + String (pattern() + 1) + String::fromUTF8 ("   \xc2\xb7   DRAG TO DRAW, RIGHT-CLICK FOR A RAMP"), r.reduced (14.0f, 6.0f).removeFromTop (13.0f), Justification::centredRight);
        sleek::screenEdge (g, r, 10.0f, pal.accent);
    }
    void mouseDown (const MouseEvent& e) override
    {
        const int i = stepAt (e.position.x);
        if (e.mods.isPopupMenu())
        {
            const float s = proc.getPerfSlope (perf, pattern(), i);
            proc.setPerfStep (perf, pattern(), i, proc.getPerfValue (perf, pattern(), i), s > 0.5f ? 0.0f : 1.0f);
            repaint();
            return;
        }
        mouseDrag (e);
    }
    void mouseDrag (const MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) return;
        auto inner = barArea();
        setStep (stepAt (e.position.x), (inner.getBottom() - e.position.y) / inner.getHeight());
    }
private:
    Rectangle<float> barArea() const                     { return getLocalBounds().toFloat().reduced (12.0f, 10.0f).withTrimmedTop (14.0f); }
    int stepAt (float x) const
    {
        auto inner = barArea();
        return jlimit (0, perfSteps - 1, (int) ((x - inner.getX()) / (inner.getWidth() / (float) perfSteps)));
    }
    StarProcessor& proc;
    int perf;
};

// =====================================================================================================================================
// the pages
// =====================================================================================================================================

// a modulator's own panel: its picture, then its envelope controls and its LFO controls
class ModPanel final : public Page
{
public:
    ModPanel (StarProcessor& p, int slot) : Page (p), k (slot)
    {
        pic = own (new ModPic (p, k));  addAndMakeVisible (pic);
        envTitle = &title (*this, "ENVELOPE");
        lfoTitle = &title (*this, "LFO");
        env = { &choice (*this, pid::mod (k, "type"), "type"), &knob (*this, pid::mod (k, "delay"), "delay"), &knob (*this, pid::mod (k, "attack"), "attack"),
                &knob (*this, pid::mod (k, "hold"), "hold"), &knob (*this, pid::mod (k, "decay"), "decay"), &knob (*this, pid::mod (k, "sustain"), "sustain"),
                &knob (*this, pid::mod (k, "release"), "release"), &knob (*this, pid::mod (k, "curve"), "curve"), &knob (*this, pid::mod (k, "vel"), "velocity"),
                &button (*this, pid::mod (k, "loop"), "ONCE", "LOOP") };
        lfo = { &choice (*this, pid::mod (k, "shape"), "shape"), &knob (*this, pid::mod (k, "rate"), "rate"), &choice (*this, pid::mod (k, "sync"), "sync"),
                &knob (*this, pid::mod (k, "phase"), "phase"), &knob (*this, pid::mod (k, "fade"), "fade in"), &knob (*this, pid::mod (k, "jitter"), "jitter"),
                &knob (*this, pid::mod (k, "smooth"), "smooth"), &button (*this, pid::mod (k, "retrig"), "FREE", "RETRIG"),
                &button (*this, pid::mod (k, "bipolar"), "UNIPOLAR", "BIPOLAR"), &button (*this, pid::mod (k, "global"), "VOICE", "GLOBAL") };
        swTitle = &title (*this, "SWITCHER LFO");
        sw = { &choice (*this, pid::mod (k, "shape2"), "second shape"),
               &knob (*this, pid::mod (k, "morph"), "morph", "Switcher LFO: blends the first shape into the second (when it does not switch)"),
               &knob (*this, pid::mod (k, "every"), "switch every", "Switcher LFO: changes shape every so many cycles (0: blend with morph instead)") };
    }
    void resized() override
    {
        auto r = getLocalBounds();
        pic->setBounds (r.removeFromLeft (300));
        r.removeFromLeft (12);
        const auto row = [] (Rectangle<int> a, const std::vector<Component*>& cs)
        {
            int menus = 0;
            for (auto* c : cs) if (dynamic_cast<Choice*> (c) != nullptr) ++menus;
            const int menuW = 112, w = (a.getWidth() - menus * menuW) / jmax (1, (int) cs.size() - menus);
            for (auto* c : cs)
            {
                const bool menu = dynamic_cast<Choice*> (c) != nullptr;
                auto cell = a.removeFromLeft (menu ? menuW : w);
                if (dynamic_cast<ParamButton*> (c) != nullptr) cell = cell.withSizeKeepingCentre (cell.getWidth() - 6, 30);
                else if (menu) cell = cell.withSizeKeepingCentre (cell.getWidth() - 4, 52);
                else cell = cell.withSizeKeepingCentre (cell.getWidth(), jmin (cell.getHeight(), 92));
                c->setBounds (cell);
            }
        };
        const int rowH = (r.getHeight() - 54) / 3;
        envTitle->setBounds (r.removeFromTop (18));
        row (r.removeFromTop (rowH), env);
        lfoTitle->setBounds (r.removeFromTop (18));
        row (r.removeFromTop (rowH), lfo);
        swTitle->setBounds (r.removeFromTop (18));
        auto sr = r.removeFromLeft (r.getWidth() * 4 / 10);
        row (sr, sw);
    }
    void tick() override                                   { pic->repaint(); }
private:
    int k;
    ModPic* pic = nullptr;
    Title *envTitle = nullptr, *lfoTitle = nullptr, *swTitle = nullptr;
    std::vector<Component*> env, lfo, sw;
};

class MotionPage final : public Page
{
public:
    explicit MotionPage (StarProcessor& p) : Page (p)
    {
        listBox = &group (*this, "MODULATORS");
        panelBox = &group (*this, "MODULATOR 1");
        for (int k = 0; k < numMod; ++k)
        {
            auto* b = own (new TextButton ("MOD " + String (k + 1)));
            b->setRadioGroupId (771);
            b->setClickingTogglesState (true);
            b->onClick = [this, k] { select (k); };
            listBox->addAndMakeVisible (b);
            pick.push_back (b);
            auto* bar = own (new Bar (runningLight()));
            listBox->addAndMakeVisible (bar);
            bars.push_back (bar);
            auto* panel = own (new ModPanel (p, k));
            panelBox->addChildComponent (panel);
            panels.push_back (panel);
            ids.addArray (panel->ids);
        }
        select (0);
    }
    void select (int k)
    {
        selected = jlimit (0, numMod - 1, k);
        for (int i = 0; i < numMod; ++i) { panels[(size_t) i]->setVisible (i == selected);  pick[(size_t) i]->setToggleState (i == selected, dontSendNotification); }
        panelBox->title = "MODULATOR " + String (selected + 1) + String::fromUTF8 ("   \xc2\xb7   ROUTE IT ON THE MATRIX");
        panelBox->repaint();
    }
    void resized() override
    {
        listBox->setBounds (0, 0, 200, getHeight());
        panelBox->setBounds (208, 0, getWidth() - 208, getHeight());
        auto lb = listBox->body();
        const int h = lb.getHeight() / numMod;
        for (int k = 0; k < numMod; ++k)
        {
            auto cell = lb.removeFromTop (h).reduced (0, 3);
            bars[(size_t) k]->setBounds (cell.removeFromRight (10));
            cell.removeFromRight (6);
            pick[(size_t) k]->setBounds (cell);
        }
        for (auto* pn : panels) pn->setBounds (panelBox->body());
    }
    void tick() override
    {
        const auto st = proc.getStatus();
        for (int k = 0; k < numMod; ++k) bars[(size_t) k]->set (std::abs (st.mod[(size_t) k]));
        panels[(size_t) selected]->tick();
    }
private:
    Group *listBox = nullptr, *panelBox = nullptr;
    std::vector<TextButton*> pick;
    std::vector<Bar*> bars;
    std::vector<ModPanel*> panels;
    int selected = 0;
};

class PerfPanel final : public Page
{
public:
    PerfPanel (StarProcessor& p, int performer) : Page (p), k (performer)
    {
        steps = own (new StepEditor (p, k));  addAndMakeVisible (steps);
        patTitle = &title (*this, "PATTERN");
        for (int i = 0; i < perfPatterns; ++i)
        {
            auto* b = own (new TextButton (String (i + 1)));
            b->setTooltip ("Draw and play pattern " + String (i + 1) + " (the pattern keys can choose it too)");
            b->onClick = [this, i] { setParamValue (state, pid::perf (k, "pattern"), (float) (i + 1));  steps->repaint(); };
            addAndMakeVisible (b);
            patterns.push_back (b);
        }
        ctl = { &button (*this, pid::perf (k, "on"), "OFF", "ON"), &choice (*this, pid::perf (k, "rate"), "step length"), &choice (*this, pid::perf (k, "trig"), "starts with"),
                &knob (*this, pid::perf (k, "steps"), "steps"), &knob (*this, pid::perf (k, "smooth"), "smooth"), &knob (*this, pid::perf (k, "swing"), "swing"),
                &button (*this, pid::perf (k, "bipolar"), "UNIPOLAR", "BIPOLAR") };
        ids.add (pid::perf (k, "pattern"));
    }
    void resized() override
    {
        auto r = getLocalBounds();
        auto top = r.removeFromTop (30);
        patTitle->setBounds (top.removeFromLeft (70));
        const int bw = top.getWidth() / perfPatterns;
        for (auto* b : patterns) b->setBounds (top.removeFromLeft (bw).reduced (2, 1));
        r.removeFromTop (6);
        auto bottom = r.removeFromBottom (74);
        steps->setBounds (r);
        lay (bottom, { { ctl[0], 56 }, { ctl[1], 110 }, { ctl[2], 110 }, { ctl[3], 0 }, { ctl[4], 0 }, { ctl[5], 0 }, { ctl[6], 96 } });
        for (auto* c : { ctl[0], ctl[6] }) c->setBounds (c->getBounds().withSizeKeepingCentre (c->getWidth(), 30));
    }
    void tick() override
    {
        const int now = whole (state, pid::perf (k, "pattern")) - 1;
        for (int i = 0; i < perfPatterns; ++i) patterns[(size_t) i]->setToggleState (i == now, dontSendNotification);
        steps->repaint();
    }
    StepEditor* steps = nullptr;
private:
    int k;
    Title* patTitle = nullptr;
    std::vector<TextButton*> patterns;
    std::vector<Component*> ctl;
};

class PerformPage final : public Page
{
public:
    explicit PerformPage (StarProcessor& p) : Page (p)
    {
        perfBox = &group (*this, "PERFORMERS");
        trackBox = &group (*this, "TRACKERS");
        for (int k = 0; k < numPerf; ++k)
        {
            auto* b = own (new TextButton ("PERFORMER " + String (k + 1)));
            b->setRadioGroupId (772);
            b->setClickingTogglesState (true);
            b->onClick = [this, k] { select (k); };
            perfBox->addAndMakeVisible (b);
            pick.push_back (b);
            auto* panel = own (new PerfPanel (p, k));
            perfBox->addChildComponent (panel);
            panels.push_back (panel);
            ids.addArray (panel->ids);
        }
        remote = &choice (*perfBox, "remote", "pattern keys");
        for (int k = 0; k < numTrack; ++k)
        {
            auto& T = track[(size_t) k];
            T.name = &title (*trackBox, "T" + String (k + 1));
            T.src = &choice (*trackBox, pid::track (k, "src"), "input");
            for (int j = 0; j < trackPoints; ++j)
                T.points.push_back (&knob (*trackBox, pid::track (k, ("p" + String (j + 1)).toRawUTF8()), j == 0 ? "low" : j == trackPoints - 1 ? "high" : String (j + 1),
                                           "Tracker " + String (k + 1) + ": the output where the input is " + String (j * 25) + " %"));
        }
        select (0);
    }
    void select (int k)
    {
        selected = jlimit (0, numPerf - 1, k);
        for (int i = 0; i < numPerf; ++i) { panels[(size_t) i]->setVisible (i == selected);  pick[(size_t) i]->setToggleState (i == selected, dontSendNotification); }
    }
    PerfPanel& panel (int k)                               { return *panels[(size_t) jlimit (0, numPerf - 1, k)]; }
    int selectedPerformer() const                          { return selected; }
    void resized() override
    {
        perfBox->setBounds (0, 0, 820, getHeight());
        trackBox->setBounds (828, 0, getWidth() - 828, getHeight());
        auto b = perfBox->body();
        auto top = b.removeFromTop (50);
        remote->setBounds (top.removeFromRight (150));
        for (auto* p : pick) p->setBounds (top.removeFromLeft (150).withSizeKeepingCentre (144, 30));
        b.removeFromTop (6);
        for (auto* pn : panels) pn->setBounds (b);
        auto t = trackBox->body();
        const int h = t.getHeight() / numTrack;
        for (int k = 0; k < numTrack; ++k)
        {
            auto& T = track[(size_t) k];
            auto row = t.removeFromTop (h);
            T.name->setBounds (row.removeFromLeft (26));
            T.src->setBounds (row.removeFromLeft (112).withSizeKeepingCentre (112, 52));
            const int kw = row.getWidth() / trackPoints;
            for (auto* kn : T.points) kn->setBounds (row.removeFromLeft (kw));
        }
    }
    void tick() override                                   { panels[(size_t) selected]->tick(); }
private:
    struct Track { Title* name = nullptr;  Choice* src = nullptr;  std::vector<Knob*> points; };
    Group *perfBox = nullptr, *trackBox = nullptr;
    std::vector<TextButton*> pick;
    std::vector<PerfPanel*> panels;
    Choice* remote = nullptr;
    std::array<Track, numTrack> track;
    int selected = 0;
};

// the matrix: thirty-two rows of source, amount, destination and what scales it
class MatrixPage final : public Page
{
public:
    explicit MatrixPage (StarProcessor& p) : Page (p)
    {
        box = &group (*this, String::fromUTF8 ("MODULATION MATRIX   \xc2\xb7   SOURCE  >  AMOUNT  >  DESTINATION,  SCALED BY"));
        for (int s = 0; s < numSlots; ++s)
        {
            Row r;
            r.num = &title (*box, String (s + 1).paddedLeft ('0', 2), 11.0f);
            r.src = combo (pid::slot (s, "src"));
            r.dst = combo (pid::slot (s, "dst"));
            r.via = combo (pid::slot (s, "via"));
            r.amt = own (new Slider (Slider::LinearHorizontal, Slider::NoTextBox));
            r.amt->setTooltip ("Amount: left of the middle turns it upside down");
            box->addAndMakeVisible (r.amt);
            sliders.add (new APVTS::SliderAttachment (state, pid::slot (s, "amt"), *r.amt));
            ids.add (pid::slot (s, "amt"));
            rows.push_back (r);
        }
    }
    void resized() override
    {
        box->setBounds (getLocalBounds());
        auto b = box->body();
        const int colW = (b.getWidth() - 16) / 2;
        const int rowsPerCol = numSlots / 2;
        const int h = b.getHeight() / rowsPerCol;
        for (int s = 0; s < numSlots; ++s)
        {
            auto& r = rows[(size_t) s];
            auto row = Rectangle<int> (b.getX() + (s / rowsPerCol) * (colW + 16), b.getY() + (s % rowsPerCol) * h, colW, h).reduced (0, 1);
            lay (row, { { r.num, 24 }, { r.src, 150 }, { r.amt, 0 }, { r.dst, 190 }, { r.via, 120 } });
        }
    }
private:
    ComboBox* combo (const String& id)
    {
        auto* c = own (new ComboBox());
        if (auto* ch = dynamic_cast<AudioParameterChoice*> (state.getParameter (id))) c->addItemList (ch->choices, 1);
        box->addAndMakeVisible (c);
        combos.add (new APVTS::ComboBoxAttachment (state, id, *c));
        ids.add (id);
        return c;
    }
    struct Row { Title* num = nullptr;  ComboBox *src = nullptr, *dst = nullptr, *via = nullptr;  Slider* amt = nullptr; };
    Group* box = nullptr;
    std::vector<Row> rows;
    OwnedArray<APVTS::ComboBoxAttachment> combos;
    OwnedArray<APVTS::SliderAttachment> sliders;
};

// the control deck: the sixteen macros, always in reach
class Deck final : public Page
{
public:
    explicit Deck (StarProcessor& p) : Page (p)
    {
        box = &group (*this, String::fromUTF8 ("CONTROL DECK   \xc2\xb7   MACROS"));
        for (int k = 0; k < numMacro; ++k)
            macros.push_back (&knob (*box, pid::macro (k), "macro " + String (k + 1), "Macro " + String (k + 1) + ": route it on the matrix page (most presets use 1 to 4)"));
    }
    void resized() override
    {
        box->setBounds (getLocalBounds());
        auto b = box->body();
        const int kw = b.getWidth() / numMacro;
        for (auto* k : macros) k->setBounds (b.removeFromLeft (kw).reduced (2, 0));
    }
private:
    Group* box = nullptr;
    std::vector<Knob*> macros;
};

// ---- the pop-up panels: each holds every control of one part of the synth --------------------------------------------------------------
// one wavetable oscillator
class OscPanel final : public Page
{
public:
    OscPanel (StarProcessor& p, int index) : Page (p), k (index)
    {
        pic = own (new TablePic (p, k));  addAndMakeVisible (pic);
        on = &button (*this, pid::osc (k, "on"), "OFF", "ON");
        uni = &button (*this, pid::osc (k, "uni"), "SOLO", "UNISON");
        uni->setTooltip ("UNISON: the unison voices play this oscillator. SOLO: one voice in the middle (a solid sub under a wide layer)");
        table = &choice (*this, pid::osc (k, "table"), "wavetable");
        mode = &choice (*this, pid::osc (k, "mode"), "mode");
        pos = &knob (*this, pid::osc (k, "pos"), "position", "Where in the table it reads: the waves morph from first to last");
        a = &knob (*this, pid::osc (k, "a"), "control 1");
        b = &knob (*this, pid::osc (k, "b"), "control 2");
        level = &knob (*this, pid::osc (k, "level"), "level");
        pan = &knob (*this, pid::osc (k, "pan"), "pan");
        oct = &knob (*this, pid::osc (k, "oct"), "octave");
        semi = &knob (*this, pid::osc (k, "semi"), "semi");
        fine = &knob (*this, pid::osc (k, "fine"), "fine");
        pm1 = &knob (*this, pid::osc (k, "pm1"), "pm 1", "How much phase modulator 1 bends this wave");
        pm2 = &knob (*this, pid::osc (k, "pm2"), "pm 2", "How much phase modulator 2 bends this wave");
        aux = &knob (*this, pid::osc (k, "aux"), "aux", "How much the aux source bends this wave's phase");
        auxSrc = &choice (*this, pid::osc (k, "auxsrc"), "aux from");
        key = &button (*this, pid::osc (k, "key"), "FIXED", "KEYS");
        key->setTooltip ("KEYS: follows the keyboard. FIXED: always the same pitch");
        free = &button (*this, pid::osc (k, "free"), "RESET", "FREE");
        free->setTooltip ("RESET: each note starts the wave at its start phase. FREE: the wave keeps running");
        phase = &knob (*this, pid::osc (k, "phase"), "phase");
        rev = &button (*this, pid::osc (k, "rev"), "FORWARD", "BACKWARD");
        rev->setTooltip ("Read the wave backwards");
        inv = &button (*this, pid::osc (k, "inv"), "UPRIGHT", "INVERTED");
        inv->setTooltip ("Turn the wave upside down: against another oscillator it cancels where it used to add");
        load = own (new TextButton ("LOAD"));
        load->setTooltip ("Load your own wavetable from a .wav file (frames of 2048 samples)");
        load->onClick = [this] { loadTable(); };
        addAndMakeVisible (load);
    }
    void resized() override
    {
        auto r = getLocalBounds();
        pic->setBounds (r.removeFromLeft (200));
        r.removeFromLeft (10);
        const int h = r.getHeight() / 3;
        lay (r.removeFromTop (h), { { on, 56 }, { table, 0 }, { mode, 130 }, { auxSrc, 120 }, { load, 64 } });
        lay (r.removeFromTop (h), { { pos, 0 }, { a, 0 }, { b, 0 }, { level, 0 }, { pan, 0 }, { pm1, 0 }, { pm2, 0 }, { aux, 0 } });
        lay (r, { { oct, 0 }, { semi, 0 }, { fine, 0 }, { phase, 0 }, { key, 74 }, { free, 74 }, { uni, 80 }, { rev, 92 }, { inv, 92 } });
        for (auto* c : { (Component*) on, (Component*) uni, (Component*) key, (Component*) free, (Component*) load, (Component*) rev, (Component*) inv })
            c->setBounds (c->getBounds().withSizeKeepingCentre (c->getWidth(), 30));
        for (auto* c : { (Component*) table, (Component*) mode, (Component*) auxSrc })
            c->setBounds (c->getBounds().withSizeKeepingCentre (c->getWidth(), jmin (c->getHeight(), 54)));
    }
    void tick() override
    {
        const int m = whole (state, pid::osc (k, "mode"));
        a->setLabel (String (oscModeLabel (m, 0)).toLowerCase());
        b->setLabel (String (oscModeLabel (m, 1)).toLowerCase());
        pic->repaint();
    }
private:
    void loadTable()
    {
        chooser = std::make_unique<FileChooser> ("Load a wavetable", File(), "*.wav");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (! f.existsAsFile()) return;
            const auto res = proc.loadUserWavetable (k, f);
            if (res.failed()) { AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Magpipes", res.getErrorMessage());  return; }
            setParamValue (state, pid::osc (k, "table"), (float) Tables::userIndex());
            pic->repaint();
        });
    }
    int k;
    TablePic* pic = nullptr;
    ParamButton *on = nullptr, *uni = nullptr, *key = nullptr, *free = nullptr, *rev = nullptr, *inv = nullptr;
    Choice *table = nullptr, *mode = nullptr, *auxSrc = nullptr;
    Knob *pos = nullptr, *a = nullptr, *b = nullptr, *level = nullptr, *pan = nullptr, *oct = nullptr, *semi = nullptr, *fine = nullptr, *pm1 = nullptr, *pm2 = nullptr,
         *aux = nullptr, *phase = nullptr;
    TextButton* load = nullptr;
    std::unique_ptr<FileChooser> chooser;
};

// all eight oscillators, one at a time, chosen along the top
class OscPopup final : public Page
{
public:
    explicit OscPopup (StarProcessor& p) : Page (p)
    {
        for (int k = 0; k < numWt; ++k)
        {
            auto* b = own (new TextButton ("OSC " + String (k + 1)));
            b->setRadioGroupId (781);
            b->setClickingTogglesState (true);
            b->onClick = [this, k] { select (k); };
            addAndMakeVisible (b);
            pick.push_back (b);
            auto* panel = own (new OscPanel (p, k));
            addChildComponent (panel);
            panels.push_back (panel);
            ids.addArray (panel->ids);
        }
        select (0);
    }
    void select (int k)
    {
        selected = jlimit (0, numWt - 1, k);
        for (int i = 0; i < numWt; ++i) { panels[(size_t) i]->setVisible (i == selected);  pick[(size_t) i]->setToggleState (i == selected, dontSendNotification); }
        panels[(size_t) selected]->tick();
    }
    void resized() override
    {
        auto r = getLocalBounds();
        auto top = r.removeFromTop (32);
        const int bw = top.getWidth() / numWt;
        for (auto* b : pick) b->setBounds (top.removeFromLeft (bw).reduced (3, 1));
        r.removeFromTop (10);
        for (auto* pn : panels) pn->setBounds (r);
    }
    void tick() override
    {
        for (int k = 0; k < numWt; ++k) pick[(size_t) k]->setButtonText ("OSC " + String (k + 1) + (whole (state, pid::osc (k, "on")) != 0 ? String::fromUTF8 ("  \xe2\x97\x8f") : String()));
        panels[(size_t) selected]->tick();
    }
private:
    std::vector<TextButton*> pick;
    std::vector<OscPanel*> panels;
    int selected = 0;
};

// the two phase modulators and the two noises
class PmNoisePanel final : public Page
{
public:
    explicit PmNoisePanel (StarProcessor& p) : Page (p)
    {
        pmBox = &group (*this, "PHASE MODULATORS");
        noiseBox = &group (*this, "NOISE");
        for (int k = 0; k < numPm; ++k)
        {
            auto& P = pm[(size_t) k];
            P.name = &title (*pmBox, "PM " + String (k + 1));
            P.ratio = &knob (*pmBox, pid::pm (k, "ratio"), "ratio");
            P.fine = &knob (*pmBox, pid::pm (k, "fine"), "fine");
            P.level = &knob (*pmBox, pid::pm (k, "level"), "level");
            P.fixed = &button (*pmBox, pid::pm (k, "fixed"), "KEYS", "FIXED");
        }
        for (int k = 0; k < numNoise; ++k)
        {
            auto& N = noise[(size_t) k];
            N.name = &title (*noiseBox, "NOISE " + String (k + 1));
            N.on = &button (*noiseBox, pid::noise (k, "on"), "OFF", "ON");
            N.type = &choice (*noiseBox, pid::noise (k, "type"), "type");
            N.color = &knob (*noiseBox, pid::noise (k, "color"), "colour");
            N.level = &knob (*noiseBox, pid::noise (k, "level"), "level");
            N.key = &knob (*noiseBox, pid::noise (k, "key"), "keys", "How far the colour follows the note: brighter up the keyboard (or, below the middle, darker)");
        }
    }
    void resized() override
    {
        auto r = getLocalBounds();
        pmBox->setBounds (r.removeFromLeft (r.getWidth() * 2 / 5));
        r.removeFromLeft (10);
        noiseBox->setBounds (r);
        auto pb = pmBox->body();
        for (int k = 0; k < numPm; ++k)
        {
            auto& P = pm[(size_t) k];
            lay (pb.removeFromTop (pb.getHeight() / (numPm - k)), { { P.name, 50 }, { P.ratio, 0 }, { P.fine, 0 }, { P.level, 0 }, { P.fixed, 70 } });
            P.fixed->setBounds (P.fixed->getBounds().withSizeKeepingCentre (70, 30));
        }
        auto nb = noiseBox->body();
        for (int k = 0; k < numNoise; ++k)
        {
            auto& N = noise[(size_t) k];
            lay (nb.removeFromTop (nb.getHeight() / (numNoise - k)), { { N.name, 66 }, { N.on, 52 }, { N.type, 120 }, { N.color, 0 }, { N.level, 0 }, { N.key, 0 } });
            N.on->setBounds (N.on->getBounds().withSizeKeepingCentre (52, 30));
            N.type->setBounds (N.type->getBounds().withSizeKeepingCentre (120, 54));
        }
    }
private:
    struct Pm { Title* name = nullptr;  Knob *ratio = nullptr, *fine = nullptr, *level = nullptr;  ParamButton* fixed = nullptr; };
    struct Noise { Title* name = nullptr;  ParamButton* on = nullptr;  Choice* type = nullptr;  Knob *color = nullptr, *level = nullptr, *key = nullptr; };
    std::array<Pm, numPm> pm;
    std::array<Noise, numNoise> noise;
    Group *pmBox = nullptr, *noiseBox = nullptr;
};

// the three insert slots
class InsertsPanel final : public Page
{
public:
    explicit InsertsPanel (StarProcessor& p) : Page (p)
    {
        for (int k = 0; k < numIns; ++k)
        {
            auto& I = ins[(size_t) k];
            I.box = &group (*this, String ("INSERT ") + (char) ('A' + k));
            I.type = &choice (*I.box, pid::ins (k, "type"), "type");
            I.key = &button (*I.box, pid::ins (k, "key"), "FIXED", "KEYS");
            I.key->setTooltip ("KEYS: an oscillator or delay insert follows the note");
            I.p1 = &knob (*I.box, pid::ins (k, "p1"), "control 1");
            I.p2 = &knob (*I.box, pid::ins (k, "p2"), "control 2");
            I.mix = &knob (*I.box, pid::ins (k, "mix"), "mix");
        }
    }
    void resized() override
    {
        const int gap = 10, iw = (getWidth() - 2 * gap) / 3;
        for (int k = 0; k < numIns; ++k)
        {
            auto& I = ins[(size_t) k];
            I.box->setBounds (k * (iw + gap), 0, iw, getHeight());
            auto b = I.box->body();
            lay (b.removeFromTop (54), { { I.type, 0 }, { I.key, 70 } });
            I.key->setBounds (I.key->getBounds().withSizeKeepingCentre (70, 30));
            lay (b.reduced (8, 0), { { I.p1, 0 }, { I.p2, 0 }, { I.mix, 0 } }, 12);
        }
    }
    void tick() override
    {
        for (int k = 0; k < numIns; ++k)
        {
            auto& I = ins[(size_t) k];
            const int t = whole (state, pid::ins (k, "type"));
            I.p1->setLabel (t == itOff ? String ("control 1") : String (insLabel (t, 0)).toLowerCase());
            I.p2->setLabel (t == itOff ? String ("control 2") : String (insLabel (t, 1)).toLowerCase());
        }
    }
private:
    struct Ins { Group* box = nullptr;  Choice* type = nullptr;  ParamButton* key = nullptr;  Knob *p1 = nullptr, *p2 = nullptr, *mix = nullptr; };
    std::array<Ins, numIns> ins;
};

// the filter
class FilterPanel final : public Page
{
public:
    explicit FilterPanel (StarProcessor& p) : Page (p)
    {
        on = &button (*this, pid::fil ("on"), "OFF", "ON");
        type = &choice (*this, pid::fil ("type"), "type");
        fmSrc = &choice (*this, pid::fil ("fmsrc"), "fm from");
        mode = &knob (*this, pid::fil ("mode"), "mode");
        mode->valueText = [this] { return String (filModeName (whole (state, pid::fil ("type")), whole (state, pid::fil ("mode")))); };
        cutoff = &knob (*this, pid::fil ("cutoff"), "cutoff");
        res = &knob (*this, pid::fil ("res"), "resonance");
        third = &knob (*this, pid::fil ("third"), "drive");
        mix = &knob (*this, pid::fil ("mix"), "mix");
        key = &knob (*this, pid::fil ("key"), "keys");
        gain = &knob (*this, pid::fil ("gain"), "gain");
        fm = &knob (*this, pid::fil ("fm"), "fm", "Swings the cutoff at audio rate from the FM source: growls, buzzes and metal");
    }
    void resized() override
    {
        auto r = getLocalBounds();
        lay (r.removeFromTop (60), { { on, 56 }, { type, 220 }, { nullptr, 0 }, { fmSrc, 160 } });
        on->setBounds (on->getBounds().withSizeKeepingCentre (56, 30));
        r.removeFromTop (8);
        lay (r, { { mode, 0 }, { cutoff, 0 }, { res, 0 }, { third, 0 }, { mix, 0 }, { key, 0 }, { gain, 0 }, { fm, 0 } });
    }
    void tick() override                                   { third->setLabel (String (filThirdLabel (whole (state, pid::fil ("type")))).toLowerCase()); }
private:
    ParamButton* on = nullptr;
    Choice *type = nullptr, *fmSrc = nullptr;
    Knob *mode = nullptr, *cutoff = nullptr, *res = nullptr, *third = nullptr, *mix = nullptr, *key = nullptr, *gain = nullptr, *fm = nullptr;
};

// the amp envelope
class AmpPanel final : public Page
{
public:
    explicit AmpPanel (StarProcessor& p) : Page (p)
    {
        pic = own (new EnvPic (state, "amp_"));  addAndMakeVisible (pic);
        for (auto [w, label] : { std::pair<const char*, const char*> { "attack", "attack" }, { "hold", "hold" }, { "decay", "decay" }, { "sustain", "sustain" },
                                 { "release", "release" }, { "curve", "curve" }, { "vel", "velocity" }, { "pan", "pan" } })
            amp.push_back (&knob (*this, pid::amp (w), label));
    }
    void resized() override
    {
        auto r = getLocalBounds();
        pic->setBounds (r.removeFromTop (r.getHeight() - 96));
        r.removeFromTop (6);
        const int kw = r.getWidth() / (int) amp.size();
        for (auto* k : amp) k->setBounds (r.removeFromLeft (kw));
    }
    void tick() override                                   { pic->repaint(); }
private:
    EnvPic* pic = nullptr;
    std::vector<Knob*> amp;
};

// the custom routing: a grid of outputs (across) into inputs (down); a lit cell is a wire
class PatchGrid final : public Component
{
public:
    explicit PatchGrid (APVTS& s) : state (s)
    {
        for (int d = 0; d < numRouteDsts; ++d)
            if (auto* p = s.getParameter (pid::routeIn (d)))
            {
                attach.add (new ParameterAttachment (*p, [this] (float) { repaint(); }));
                params.push_back (dynamic_cast<RangedAudioParameter*> (p));
            }
    }
    int mask (int d) const                                 { return whole (state, pid::routeIn (d)); }
    void toggle (int d, int src)
    {
        if (! isPositiveAndBelow (d, (int) attach.size())) return;
        attach[d]->setValueAsCompleteGesture ((float) (mask (d) ^ (1 << src)));
    }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        const auto cell = cells();
        g.setFont (spaced (10.0f, 0.05f));
        for (int s = 0; s < numRouteSrcs; ++s)
        {
            g.setColour (pal.label);
            auto r = Rectangle<float> ((float) (cell.getX() + s * cell.getWidth()), 0.0f, (float) cell.getWidth(), (float) cell.getY() - 4.0f);
            g.saveState();
            g.addTransform (AffineTransform::rotation (-MathConstants<float>::halfPi, r.getCentreX(), r.getCentreY()));
            g.drawFittedText (String (routeSrcNames()[(size_t) s]).toUpperCase(), Rectangle<float> (r.getCentreX() - r.getHeight() * 0.5f, r.getCentreY() - 7.0f, r.getHeight(), 14.0f).toNearestInt(),
                              Justification::centredLeft, 1, 0.7f);
            g.restoreState();
        }
        for (int d = 0; d < numRouteDsts; ++d)
        {
            g.setColour (pal.label);
            g.drawFittedText (String (routeDstNames()[(size_t) d]).toUpperCase(), Rectangle<int> (0, cell.getY() + d * cell.getHeight(), cell.getX() - 8, cell.getHeight()),
                              Justification::centredRight, 1, 0.7f);
            const int m = mask (d);
            for (int s = 0; s < numRouteSrcs; ++s)
            {
                auto r = Rectangle<float> ((float) (cell.getX() + s * cell.getWidth()), (float) (cell.getY() + d * cell.getHeight()), (float) cell.getWidth(), (float) cell.getHeight()).reduced (3.0f);
                const bool on = (m >> s & 1) != 0, self = (d < 4 && s == rsInsA + d);
                g.setColour (self ? pal.displayGrid.withAlpha (0.08f) : on ? pal.accent : pal.displayGrid);
                g.fillRoundedRectangle (r, 4.0f);
                if (on && ! self) { g.setColour (pal.accent.withAlpha (0.35f));  g.drawRoundedRectangle (r.expanded (2.0f), 5.0f, 2.0f); }
            }
        }
    }
    void mouseDown (const MouseEvent& e) override
    {
        const auto cell = cells();
        const int s = (e.x - cell.getX()) / jmax (1, cell.getWidth()), d = (e.y - cell.getY()) / jmax (1, cell.getHeight());
        if (e.x < cell.getX() || e.y < cell.getY() || ! isPositiveAndBelow (s, (int) numRouteSrcs) || ! isPositiveAndBelow (d, (int) numRouteDsts)) return;
        if (d < 4 && s == rsInsA + d) return;                                     // a box into itself: not a wire
        toggle (d, s);
    }
private:
    Rectangle<int> cells() const
    {
        const int left = 92, top = 86;
        const int cw = (getWidth() - left) / numRouteSrcs, ch = (getHeight() - top) / numRouteDsts;
        return { left, top, cw, ch };
    }
    APVTS& state;
    OwnedArray<ParameterAttachment> attach;
    std::vector<RangedAudioParameter*> params;
};

class RoutingPanel final : public Page
{
public:
    explicit RoutingPanel (StarProcessor& p) : Page (p)
    {
        route = &choice (*this, "route", "signal flow");
        feedback = &knob (*this, "feedback", "feedback", "Sends some of the voice back into the start: growl and scream");
        fbTap = &choice (*this, "fbtap", "feedback from");
        fbHp = &button (*this, "fbhp", "FULL", "LOW CUT");
        fbHp->setTooltip ("LOW CUT: the feedback loses its lows, so a bass does not swamp the loop");
        modA = &choice (*this, pid::modAudio (0), "mod audio 1");
        modB = &choice (*this, pid::modAudio (1), "mod audio 2");
        note = &title (*this, "", 11.0f);
        grid = own (new PatchGrid (state));
        addAndMakeVisible (grid);
        for (int d = 0; d < numRouteDsts; ++d) ids.add (pid::routeIn (d));
    }
    void resized() override
    {
        auto r = getLocalBounds();
        auto top = r.removeFromTop (92);
        lay (top, { { route, 300 }, { feedback, 90 }, { fbTap, 150 }, { fbHp, 90 }, { modA, 150 }, { modB, 150 } }, 10);
        fbHp->setBounds (fbHp->getBounds().withSizeKeepingCentre (90, 30));
        for (auto* c : { (Component*) route, (Component*) fbTap, (Component*) modA, (Component*) modB }) c->setBounds (c->getBounds().withSizeKeepingCentre (c->getWidth(), 54));
        note->setBounds (r.removeFromTop (20));
        r.removeFromTop (4);
        grid->setBounds (r);
    }
    void tick() override
    {
        const bool custom = whole (state, "route") == rCustom;
        grid->setAlpha (custom ? 1.0f : 0.45f);
        note->setText (custom ? "CUSTOM: CLICK A CELL TO WIRE AN OUTPUT (ACROSS) INTO AN INPUT (DOWN). FEEDBACK HERE IS WHAT THE FEEDBACK ROW TAKES."
                              : "THE GRID IS USED WHEN THE SIGNAL FLOW IS CUSTOM (IT STARTS AS A > B > FILTER > C). ODD OSCILLATORS TAKE THE FIRST PATH OF A SPLIT LAYOUT.");
        grid->repaint();
    }
private:
    Choice *route = nullptr, *fbTap = nullptr, *modA = nullptr, *modB = nullptr;
    Knob* feedback = nullptr;
    ParamButton* fbHp = nullptr;
    Title* note = nullptr;
    PatchGrid* grid = nullptr;
};

// the three stereo effects
class FxPanel final : public Page
{
public:
    explicit FxPanel (StarProcessor& p) : Page (p)
    {
        for (int k = 0; k < numFx; ++k)
        {
            auto& F = fx[(size_t) k];
            F.box = &group (*this, String ("FX ") + (char) ('X' + k));
            F.type = &choice (*F.box, pid::fx (k, "type"), "type");
            F.p[0] = &knob (*F.box, pid::fx (k, "p1"), "control 1");
            F.p[1] = &knob (*F.box, pid::fx (k, "p2"), "control 2");
            F.p[2] = &knob (*F.box, pid::fx (k, "p3"), "control 3");
            F.mix = &knob (*F.box, pid::fx (k, "mix"), "mix");
        }
        fxRoute = &choice (*this, "fxroute", "fx order");
    }
    void resized() override
    {
        auto r = getLocalBounds();
        fxRoute->setBounds (r.removeFromTop (58).removeFromLeft (220));
        r.removeFromTop (6);
        const int gap = 10, fw = (r.getWidth() - 2 * gap) / 3;
        for (int k = 0; k < numFx; ++k)
        {
            auto& F = fx[(size_t) k];
            F.box->setBounds (r.getX() + k * (fw + gap), r.getY(), fw, r.getHeight());
            auto b = F.box->body();
            F.type->setBounds (b.removeFromTop (54));
            lay (b, { { F.p[0], 0 }, { F.p[1], 0 }, { F.p[2], 0 }, { F.mix, 0 } });
        }
    }
    void tick() override
    {
        for (int k = 0; k < numFx; ++k)
        {
            const int t = whole (state, pid::fx (k, "type"));
            for (int j = 0; j < 3; ++j) fx[(size_t) k].p[(size_t) j]->setLabel (t == fxOff ? "control " + String (j + 1) : String (fxLabel (t, j)).toLowerCase());
        }
    }
private:
    struct Fx { Group* box = nullptr;  Choice* type = nullptr;  std::array<Knob*, 3> p {};  Knob* mix = nullptr; };
    std::array<Fx, numFx> fx;
    Choice* fxRoute = nullptr;
};

// voices, unison and the wind controller
class VoicePanel final : public Page
{
public:
    explicit VoicePanel (StarProcessor& p) : Page (p)
    {
        voiceBox = &group (*this, "VOICES AND UNISON");
        vmode = &choice (*voiceBox, "vmode", "voice mode");
        harmony = &choice (*voiceBox, "harmony", "unison chord");
        glideAlways = &button (*voiceBox, "glidealways", "GLIDE: LEGATO", "GLIDE: ALWAYS");
        wide = &button (*voiceBox, "uniwide", "DETUNE: FINE", "DETUNE: WIDE");
        wide->setTooltip ("WIDE: the unison detune reaches an octave in place of half a semitone");
        for (auto [id, label, tip] : { std::tuple<const char*, const char*, const char*> { "voices", "voices", "" }, { "glide", "glide", "" }, { "unison", "unison", "How many voices each note stacks" },
                                       { "unidetune", "detune", "" }, { "unispread", "spread", "How far apart left to right" }, { "uniblend", "blend", "The outer voices' level" },
                                       { "unipos", "position", "The unison voices read the wavetable at different places: a wider, moving sound" },
                                       { "uniphase", "phase", "How far apart the unison voices' cycles start (low: a harder, phasey attack)" },
                                       { "bendrange", "bend range", "" }, { "pitch", "pitch", "" } })
            voice.push_back (&knob (*voiceBox, id, label, tip));
        windBox = &group (*this, String::fromUTF8 ("NURAD  \xc2\xb7  BREATH"));
        wind = &choice (*windBox, "wind", "wind controller");
        breathLevel = &knob (*windBox, "breathlevel", "breath > level", "How much your breath sets the loudness (CC2)");
        breathSmooth = &knob (*windBox, "breathsmooth", "smoothing");
        breathBar = own (new Bar (runningLight()));
        windBox->addAndMakeVisible (breathBar);
        windLamp = &title (*windBox, "WIND: AUTO", 11.0f);
    }
    void resized() override
    {
        auto r = getLocalBounds();
        windBox->setBounds (r.removeFromRight (300));
        r.removeFromRight (10);
        voiceBox->setBounds (r);
        auto vb = voiceBox->body();
        lay (vb.removeFromTop (58), { { vmode, 150 }, { harmony, 150 }, { nullptr, 0 }, { wide, 140 }, { glideAlways, 150 } });
        for (auto* c : { (Component*) glideAlways, (Component*) wide }) c->setBounds (c->getBounds().withSizeKeepingCentre (c->getWidth(), 30));
        const int kw = vb.getWidth() / (int) voice.size();
        for (auto* k : voice) k->setBounds (vb.removeFromLeft (kw));
        auto wb = windBox->body();
        wind->setBounds (wb.removeFromTop (58));
        breathBar->setBounds (wb.removeFromRight (12).reduced (0, 4));
        wb.removeFromRight (6);
        windLamp->setBounds (wb.removeFromBottom (16));
        lay (wb, { { breathLevel, 0 }, { breathSmooth, 0 } });
    }
    void tick() override
    {
        const auto st = proc.getStatus();
        breathBar->set (st.breath);
        windLamp->setText (st.wind ? "WIND CONTROLLER: PLAYING" : "WIND CONTROLLER: NOT HEARD");
    }
private:
    Group *voiceBox = nullptr, *windBox = nullptr;
    Choice *vmode = nullptr, *harmony = nullptr, *wind = nullptr;
    ParamButton *glideAlways = nullptr, *wide = nullptr;
    std::vector<Knob*> voice;
    Knob *breathLevel = nullptr, *breathSmooth = nullptr;
    Bar* breathBar = nullptr;
    Title* windLamp = nullptr;
};

// ---- the main screen ------------------------------------------------------------------------------------------------------------------
// a tile: a card with a title; its title, its picture or its ••• button opens the pop-up with everything in that part
class Tile final : public Group
{
public:
    Tile (const String& t, std::function<void()> open) : Group (t), onOpen (std::move (open))
    {
        titleHeight = 26;  titleSize = 12.5f;
        more.setButtonText (String::fromUTF8 ("\xe2\x80\xa2\xe2\x80\xa2\xe2\x80\xa2"));
        more.setTooltip ("Open every control of " + t.toLowerCase());
        more.onClick = [this] { if (onOpen) onOpen(); };
        addAndMakeVisible (more);
        setMouseCursor (MouseCursor::PointingHandCursor);
    }
    void resized() override                                { more.setBounds (getWidth() - 40, 4, 32, 19);  if (layout) layout (body()); }
    void mouseUp (const MouseEvent& e) override            { if (e.mouseWasClicked() && e.y < titleHeight && onOpen) onOpen(); }
    std::function<void()> onOpen;
    std::function<void (Rectangle<int>)> layout;
    TextButton more;
};

// a small picture that opens a pop-up when clicked
class Clicky : public Component, public SettableTooltipClient
{
public:
    std::function<void()> onClick;
    Clicky()                                               { setMouseCursor (MouseCursor::PointingHandCursor); }
    void mouseUp (const MouseEvent& e) override            { if (e.mouseWasClicked() && onClick) onClick(); }
};

// an oscillator's wave as it is now (its table, at its position), dim when the oscillator is off
class MiniWave final : public Clicky
{
public:
    MiniWave (StarProcessor& p, int index) : proc (p), k (index)  {}
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        auto r = getLocalBounds().toFloat();
        drawScreen (g, pal, r, 6.0f);
        const bool on = whole (proc.apvts, pid::osc (k, "on")) != 0;
        const auto* t = proc.getDisplayTable (k);
        auto inner = r.reduced (6.0f, 5.0f);
        auto foot = inner.removeFromBottom (12.0f);
        if (t != nullptr && ! t->empty())
        {
            const int frame = jlimit (0, t->numFrames - 1, roundToInt (real (proc.apvts, pid::osc (k, "pos")) * (float) (t->numFrames - 1)));
            const float* d = t->data (frame, 3);
            const int n = wt::mipSize (3);
            Path p;
            for (int i = 0; i <= n; ++i)
            {
                const float x = inner.getX() + inner.getWidth() * (float) i / (float) n, y = inner.getCentreY() - inner.getHeight() * 0.42f * jlimit (-1.2f, 1.2f, d[i % n]);
                if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
            }
            trace (g, p, pal.line, 1.3f, on ? 1.0f : 0.22f);
        }
        g.setColour (pal.line.withAlpha (on ? 0.85f : 0.35f));
        g.setFont (spaced (9.0f, 0.06f));
        const String name = whole (proc.apvts, pid::osc (k, "table")) == Tables::userIndex() && proc.getUserWavetableName (k).isNotEmpty()
                                ? proc.getUserWavetableName (k) : (t != nullptr ? String (t->name) : String());
        g.drawFittedText (name.toUpperCase(), foot.toNearestInt(), Justification::centred, 1, 0.6f);
    }
private:
    StarProcessor& proc;
    int k;
};

// a performer's pattern, small, with the step it is on lit
class MiniSteps final : public Clicky
{
public:
    MiniSteps (StarProcessor& p, int index) : proc (p), k (index)  {}
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        auto r = getLocalBounds().toFloat();
        drawScreen (g, pal, r, 5.0f);
        const bool on = whole (proc.apvts, pid::perf (k, "on")) != 0;
        const auto st = proc.getStatus();
        const int pat = jlimit (0, perfPatterns - 1, st.pattern[(size_t) k]);
        const int n = jlimit (1, perfSteps, whole (proc.apvts, pid::perf (k, "steps")));
        auto inner = r.reduced (5.0f, 4.0f);
        const float w = inner.getWidth() / (float) perfSteps;
        for (int s = 0; s < perfSteps; ++s)
        {
            const float v = proc.getPerfValue (k, pat, s);
            const bool lit = on && s == st.step[(size_t) k];
            g.setColour ((lit ? runningLight() : pal.line).withAlpha (s >= n ? 0.12f : on ? (lit ? 1.0f : 0.6f) : 0.25f));
            g.fillRect (inner.getX() + (float) s * w + 1.0f, inner.getBottom() - jmax (1.5f, v * inner.getHeight()), w - 2.0f, jmax (1.5f, v * inner.getHeight()));
        }
        g.setColour (pal.label.withAlpha (on ? 0.9f : 0.45f));
        g.setFont (spaced (9.0f, 0.06f));
        g.drawText (String (k + 1), r.reduced (6.0f, 3.0f), Justification::topLeft);
    }
private:
    StarProcessor& proc;
    int k;
};

// how many matrix rows are in use
class MatrixCount final : public Clicky
{
public:
    explicit MatrixCount (APVTS& s) : state (s)  {}
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        int n = 0;
        for (int i = 0; i < numSlots; ++i)
            if (whole (state, pid::slot (i, "src")) != 0 && whole (state, pid::slot (i, "dst")) != 0 && std::abs (real (state, pid::slot (i, "amt"))) > 1.0e-4f) ++n;
        auto r = getLocalBounds().toFloat();
        drawScreen (g, pal, r, 6.0f);
        g.setColour (pal.line);
        g.setFont (spaced (30.0f, 0.05f));
        g.drawText (String (n), r.withTrimmedBottom (r.getHeight() * 0.35f), Justification::centred);
        g.setColour (pal.label);
        g.setFont (spaced (9.5f, 0.1f));
        g.drawText (n == 1 ? "ROUTE OF 32" : "ROUTES OF 32", r.withTrimmedTop (r.getHeight() * 0.6f), Justification::centred);
    }
private:
    APVTS& state;
};

class MainScreen final : public Page
{
public:
    // which pop-up each part opens
    enum { popOsc = 0, popPmNoise, popInserts, popFilter, popAmp, popRouting, popMods, popPerform, popMatrix, popFx, popVoice, numPops };
    std::function<void (int pop, int item)> open;

    explicit MainScreen (StarProcessor& p) : Page (p)
    {
        for (int k = 0; k < numWt; ++k)                                           // the eight oscillators
        {
            auto* t = tile ("OSC " + String (k + 1), popOsc, k);
            auto* on = &button (*t, pid::osc (k, "on"), "OFF", "ON");
            auto* wave = own (new MiniWave (p, k));  t->addAndMakeVisible (wave);
            wave->onClick = [this, k] { if (open) open (popOsc, k); };
            wave->setTooltip ("Oscillator " + String (k + 1) + ": click for its table, mode, pitch and the rest");
            auto* pos = &knob (*t, pid::osc (k, "pos"), "position");
            auto* lvl = &knob (*t, pid::osc (k, "level"), "level");
            t->layout = [on, wave, pos, lvl] (Rectangle<int> b)
            {
                on->setBounds (b.getRight() - 80, b.getY() - 22, 44, 19);
                wave->setBounds (b.removeFromTop (60));
                b.removeFromTop (4);
                lay (b, { { pos, 0 }, { lvl, 0 } });
            };
            waves.push_back (wave);
        }
        {   // phase modulators and noise
            auto* t = tile ("PM + NOISE", popPmNoise);
            auto* a = &knob (*t, pid::pm (0, "ratio"), "pm 1 ratio");
            auto* b = &knob (*t, pid::pm (1, "ratio"), "pm 2 ratio");
            auto* c = &knob (*t, pid::noise (0, "level"), "noise 1");
            auto* d = &knob (*t, pid::noise (1, "level"), "noise 2");
            t->layout = [a, b, c, d] (Rectangle<int> r)
            {
                auto top = r.removeFromTop (r.getHeight() / 2);
                lay (top, { { a, 0 }, { b, 0 } });
                lay (r, { { c, 0 }, { d, 0 } });
            };
        }
        for (int k = 0; k < numIns; ++k)                                          // the inserts
        {
            auto* t = tile (String ("INSERT ") + (char) ('A' + k), popInserts);
            auto* type = &choice (*t, pid::ins (k, "type"), "type");
            auto* p1 = &knob (*t, pid::ins (k, "p1"), "control 1");
            auto* mix = &knob (*t, pid::ins (k, "mix"), "mix");
            insP1.push_back (p1);
            t->layout = [type, p1, mix] (Rectangle<int> r) { type->setBounds (r.removeFromTop (52));  r.removeFromTop (4);  lay (r, { { p1, 0 }, { mix, 0 } }); };
        }
        {   // the filter
            auto* t = tile ("FILTER", popFilter);
            auto* type = &choice (*t, pid::fil ("type"), "type");
            auto* cut = &knob (*t, pid::fil ("cutoff"), "cutoff");
            auto* res = &knob (*t, pid::fil ("res"), "resonance");
            filThird = &knob (*t, pid::fil ("third"), "drive");
            auto* third = filThird;
            t->layout = [type, cut, res, third] (Rectangle<int> r) { type->setBounds (r.removeFromTop (52));  r.removeFromTop (4);  lay (r, { { cut, 0 }, { res, 0 }, { third, 0 } }); };
        }
        {   // the amp
            auto* t = tile ("AMP", popAmp);
            ampPic = own (new EnvPic (state, "amp_"));  t->addAndMakeVisible (ampPic);
            auto* pic = ampPic;
            std::vector<Knob*> ks;
            for (auto [w, label] : { std::pair<const char*, const char*> { "attack", "att" }, { "decay", "dec" }, { "sustain", "sus" }, { "release", "rel" } })
                ks.push_back (&knob (*t, pid::amp (w), label));
            t->layout = [pic, ks] (Rectangle<int> r)
            {
                pic->setBounds (r.removeFromTop (56));
                r.removeFromTop (4);
                const int kw = r.getWidth() / (int) ks.size();
                for (auto* k : ks) k->setBounds (r.removeFromLeft (kw));
            };
        }
        {   // the routing
            auto* t = tile ("ROUTING", popRouting);
            auto* route = &choice (*t, "route", "signal flow");
            auto* fb = &knob (*t, "feedback", "feedback");
            t->layout = [route, fb] (Rectangle<int> r) { route->setBounds (r.removeFromTop (52));  r.removeFromTop (4);  fb->setBounds (r); };
        }
        {   // the modulators: one button each, lit as it moves
            auto* t = tile ("MODULATORS", popMods);
            for (int k = 0; k < numMod; ++k)
            {
                auto* b = own (new TextButton());
                b->onClick = [this, k] { if (open) open (popMods, k); };
                b->setTooltip ("Modulator " + String (k + 1) + ": click to set it up (route it on the matrix)");
                t->addAndMakeVisible (b);
                modButtons.push_back (b);
                auto* bar = own (new Bar (runningLight()));
                t->addAndMakeVisible (bar);
                modBars.push_back (bar);
            }
            t->layout = [this] (Rectangle<int> r)
            {
                const int cols = 4, w = r.getWidth() / cols, h = r.getHeight() / 2;
                for (int k = 0; k < numMod; ++k)
                {
                    auto cell = Rectangle<int> (r.getX() + (k % cols) * w, r.getY() + (k / cols) * h, w, h).reduced (3, 6);
                    modBars[(size_t) k]->setBounds (cell.removeFromBottom (6));
                    cell.removeFromBottom (3);
                    modButtons[(size_t) k]->setBounds (cell);
                }
            };
        }
        {   // the performers
            auto* t = tile ("PERFORMERS", popPerform);
            std::vector<MiniSteps*> ms;
            for (int k = 0; k < numPerf; ++k)
            {
                auto* m = own (new MiniSteps (p, k));
                m->onClick = [this, k] { if (open) open (popPerform, k); };
                m->setTooltip ("Performer " + String (k + 1) + ": click to draw its steps (and set the trackers)");
                t->addAndMakeVisible (m);
                ms.push_back (m);
                steps.push_back (m);
            }
            t->layout = [ms] (Rectangle<int> r)
            {
                const int h = r.getHeight() / numPerf;
                for (auto* m : ms) m->setBounds (r.removeFromTop (h).reduced (0, 3));
            };
        }
        {   // the matrix
            auto* t = tile ("MATRIX", popMatrix);
            matrixCount = own (new MatrixCount (state));
            matrixCount->onClick = [this] { if (open) open (popMatrix, 0); };
            matrixCount->setTooltip ("The modulation matrix: what moves what");
            t->addAndMakeVisible (matrixCount);
            auto* mc = matrixCount;
            t->layout = [mc] (Rectangle<int> r) { mc->setBounds (r.reduced (0, 4)); };
        }
        for (int k = 0; k < numFx; ++k)                                           // the effects
        {
            auto* t = tile (String ("FX ") + (char) ('X' + k), popFx);
            auto* type = &choice (*t, pid::fx (k, "type"), "type");
            auto* mix = &knob (*t, pid::fx (k, "mix"), "mix");
            t->layout = [type, mix] (Rectangle<int> r) { type->setBounds (r.removeFromTop (52));  r.removeFromTop (4);  mix->setBounds (r); };
        }
        {   // the voices
            auto* t = tile ("VOICES", popVoice);
            auto* uni = &knob (*t, "unison", "unison");
            auto* det = &knob (*t, "unidetune", "detune");
            auto* glide = &knob (*t, "glide", "glide");
            auto* vm = &choice (*t, "vmode", "mode");
            t->layout = [uni, det, glide, vm] (Rectangle<int> r)
            {
                vm->setBounds (r.removeFromTop (52));
                r.removeFromTop (4);
                lay (r, { { uni, 0 }, { det, 0 }, { glide, 0 } });
            };
        }
    }

    void resized() override
    {
        const int gap = 8, w = getWidth(), rowH = (getHeight() - 2 * gap) / 3;
        // row 1: the eight oscillators
        {
            const int tw = (w - (numWt - 1) * gap) / numWt;
            for (int k = 0; k < numWt; ++k) tiles[(size_t) k]->setBounds (k * (tw + gap), 0, tw, rowH);
        }
        // row 2: PM + noise, inserts A B C, filter, amp, routing
        placeRow (rowH + gap, rowH, numWt, { 176, 150, 150, 150, 236, 190, 0 });
        // row 3: modulators, performers, matrix, FX X Y Z, voices
        placeRow (2 * (rowH + gap), rowH, numWt + 7, { 270, 190, 120, 140, 140, 140, 0 });
    }

    void tick() override
    {
        const auto st = proc.getStatus();
        for (int k = 0; k < numMod; ++k)
        {
            const int type = whole (state, pid::mod (k, "type"));
            static const char* shortName[] = { "ENV", "EXC", "LFO", "RND", "SWT" };
            modButtons[(size_t) k]->setButtonText (String (k + 1) + "  " + shortName[jlimit (0, numModTypes - 1, type)]);
            modBars[(size_t) k]->set (std::abs (st.mod[(size_t) k]));
        }
        for (int k = 0; k < numIns; ++k)
        {
            const int t = whole (state, pid::ins (k, "type"));
            insP1[(size_t) k]->setLabel (t == itOff ? String ("control 1") : String (insLabel (t, 0)).toLowerCase());
        }
        filThird->setLabel (String (filThirdLabel (whole (state, pid::fil ("type")))).toLowerCase());
        for (auto* wv : waves) wv->repaint();
        for (auto* s : steps) s->repaint();
        ampPic->repaint();
        matrixCount->repaint();
    }

private:
    Tile* tile (const String& name, int pop, int item = 0)
    {
        auto* t = own (new Tile (name, [this, pop, item] { if (open) open (pop, item); }));
        addAndMakeVisible (t);
        tiles.push_back (t);
        return t;
    }
    void placeRow (int y, int h, int first, std::initializer_list<int> widths)
    {
        const int gap = 8;
        int fixed = 0, flex = 0;
        for (int wd : widths) { if (wd > 0) fixed += wd; else ++flex; }
        const int share = flex > 0 ? (getWidth() - fixed - gap * ((int) widths.size() - 1)) / flex : 0;
        int x = 0, i = first;
        for (int wd : widths)
        {
            const int ww = wd > 0 ? wd : share;
            tiles[(size_t) i++]->setBounds (x, y, ww, h);
            x += ww + gap;
        }
    }
    std::vector<Tile*> tiles;
    std::vector<MiniWave*> waves;
    std::vector<MiniSteps*> steps;
    std::vector<TextButton*> modButtons;
    std::vector<Bar*> modBars;
    std::vector<Knob*> insP1;
    Knob* filThird = nullptr;
    EnvPic* ampPic = nullptr;
    MatrixCount* matrixCount = nullptr;
};

// ---- the pop-up: the window dims, and a card in the middle holds one part's controls; a click outside it or Esc closes it ---------
class Overlay final : public Component
{
public:
    Overlay()
    {
        setWantsKeyboardFocus (true);
        close.setButtonText (String::fromUTF8 ("\xc3\x97"));
        close.setTooltip ("Close (Esc)");
        close.onClick = [this] { if (onClose) onClose(); };
        addAndMakeVisible (close);
    }
    void show (Component* panel, const String& t, Rectangle<int> card)
    {
        if (current != nullptr) current->setVisible (false);
        current = panel;  title = t;  frame = card;
        close.setBounds (frame.getRight() - 46, frame.getY() + 8, 34, 26);
        if (current != nullptr) { current->setBounds (frame.reduced (18, 0).withTrimmedTop (44).withTrimmedBottom (16));  current->setVisible (true); }
        setVisible (true);
        toFront (true);
        grabKeyboardFocus();
        repaint();
    }
    void hide()                                            { if (current != nullptr) current->setVisible (false);  current = nullptr;  setVisible (false); }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        g.fillAll (Colours::black.withAlpha (0.62f));
        auto f = frame.toFloat();
        g.setColour (pal.accent.withAlpha (0.18f));
        g.drawRoundedRectangle (f.expanded (3.0f), 14.0f, 4.0f);
        g.setColour (pal.bgTop.brighter (0.06f));
        g.fillRoundedRectangle (f, 12.0f);
        g.setColour (pal.accent.withAlpha (0.55f));
        g.drawRoundedRectangle (f, 12.0f, 1.2f);
        g.setColour (pal.title);
        g.setFont (titleFont (pal, 17.0f));
        g.drawText (title, frame.reduced (20, 0).removeFromTop (44), Justification::centredLeft);
    }
    void mouseDown (const MouseEvent& e) override          { if (! frame.contains (e.getPosition()) && onClose) onClose(); }
    bool keyPressed (const KeyPress& k) override           { if (k == KeyPress::escapeKey && onClose) { onClose();  return true; } return false; }
    std::function<void()> onClose;
    TextButton close;
private:
    Component* current = nullptr;
    String title;
    Rectangle<int> frame;
};

} // namespace

// =====================================================================================================================================
// the saucer, the main screen and the pop-ups
// =====================================================================================================================================

class StarEditor::Content final : public Component
{
public:
    // the pop-ups, in the order the check tool and showPage() number them, with each card's size
    struct PopInfo { const char* name;  int w, h; };
    static const PopInfo& popInfo (int i)
    {
        static const PopInfo info[] = { { "OSCILLATORS", 1080, 350 }, { "PHASE MODULATORS AND NOISE", 1000, 320 }, { "INSERTS", 1000, 320 }, { "FILTER", 1000, 270 },
                                        { "AMP ENVELOPE", 900, 340 }, { "ROUTING", 1120, 580 }, { "MODULATORS", 1240, 560 }, { "PERFORMERS AND TRACKERS", 1240, 460 },
                                        { "MODULATION MATRIX", 1240, 580 }, { "EFFECTS", 1100, 340 }, { "VOICES, UNISON AND NURAD", 1240, 320 } };
        return info[jlimit (0, MainScreen::numPops - 1, i)];
    }

    Content (StarEditor& ed, StarProcessor& p)
        : editor (ed), proc (p), scope (p), screen (p), deck (p), master (p.apvts, "master", "master"),
          keyboard (p.keyboardState, MidiKeyboardComponent::horizontalKeyboard), loudness (*this, p.loudness, ufoPalette().accent)
    {
        addAndMakeVisible (loudness);
        addAndMakeVisible (screen);
        screen.open = [this] (int pop, int item) { open (pop, item); };

        pops.push_back (std::make_unique<OscPopup> (p));
        pops.push_back (std::make_unique<PmNoisePanel> (p));
        pops.push_back (std::make_unique<InsertsPanel> (p));
        pops.push_back (std::make_unique<FilterPanel> (p));
        pops.push_back (std::make_unique<AmpPanel> (p));
        pops.push_back (std::make_unique<RoutingPanel> (p));
        pops.push_back (std::make_unique<MotionPage> (p));
        pops.push_back (std::make_unique<PerformPage> (p));
        pops.push_back (std::make_unique<MatrixPage> (p));
        pops.push_back (std::make_unique<FxPanel> (p));
        pops.push_back (std::make_unique<VoicePanel> (p));
        for (auto& pg : pops) overlay.addChildComponent (*pg);
        overlay.onClose = [this] { close(); };
        addChildComponent (overlay);

        preset.arrowWidth = 30;
        preset.setTooltip ("Choose a preset: 300 for bass house, in twenty families");
        preset.prev.setTooltip ("Previous preset");
        preset.next.setTooltip ("Next preset");
        preset.onStep = [this] (int d) { proc.loadAdjacentPreset (d); };
        preset.onOpen = [this] { presetMenu(); };
        const auto setup = [this] (TextButton& b, const char* text, const char* tip, std::function<void()> f)
        {
            b.setButtonText (text);  b.setTooltip (tip);  b.onClick = std::move (f);
            addAndMakeVisible (b);
        };
        setup (saveButton, "SAVE", "Save the setting as one of your presets", [this] { askToSave(); });
        setup (initButton, "INIT", "Start from a plain saw", [this] { proc.initPatch(); });
        setup (undoButton, "UNDO", "Take back the last change", [this] { proc.undoManager.undo(); });
        setup (redoButton, "REDO", "Put back what UNDO took back", [this] { proc.undoManager.redo(); });
        master.setTooltip ("Output level");
        keyboard.accent = palOf (ed).accent;
        keyboard.setAvailableRange (24, 96);
        keyboard.setScrollButtonsVisible (false);
        for (Component* c : { (Component*) &scope, (Component*) &preset, (Component*) &master, (Component*) &deck, (Component*) &keyboard })
            addAndMakeVisible (c);
        overlay.toFront (false);
        tick();
    }

    void open (int pop, int item = 0)
    {
        if (pop < 0 || pop >= (int) pops.size()) { close();  return; }
        if (pop == MainScreen::popOsc)     dynamic_cast<OscPopup&> (*pops[(size_t) pop]).select (item);
        if (pop == MainScreen::popMods)    dynamic_cast<MotionPage&> (*pops[(size_t) pop]).select (item);
        if (pop == MainScreen::popPerform) dynamic_cast<PerformPage&> (*pops[(size_t) pop]).select (item);
        current = pop;
        const auto& in = popInfo (pop);
        const auto card = Rectangle<int> (in.w, in.h).withCentre ({ getWidth() / 2, jmax (in.h / 2 + 16, getHeight() / 2 - 20) });
        overlay.setBounds (getLocalBounds());
        overlay.show (pops[(size_t) pop].get(), in.name, card);
        pops[(size_t) pop]->tick();
    }
    void close()                                           { overlay.hide();  current = -1; }
    int page() const                                       { return current; }
    MotionPage& motion()                                   { return dynamic_cast<MotionPage&> (*pops[MainScreen::popMods]); }
    PerformPage& perform()                                 { return dynamic_cast<PerformPage&> (*pops[MainScreen::popPerform]); }
    String presetText() const                              { return preset.getText(); }
    StringArray allIds() const
    {
        StringArray s;
        s.addArray (screen.ids);
        for (const auto& pg : pops) s.addArray (pg->ids);
        s.addArray (deck.ids);
        s.add ("master");
        for (const char* id : { "lufs_auto", "lufs_target", "lufs_speed", "lufs_boost", "lufs_trim", "lufs_limit", "lufs_ceiling" }) s.add (id);   // behind the LUFS pill
        s.removeDuplicates (false);
        return s;
    }

    void tick()
    {
        const auto name = proc.getCurrentPresetName() + (proc.isModified() ? " *" : "");
        if (preset.getText() != name) preset.setText (name);
        if (! ModifierKeys::currentModifiers.isAnyMouseButtonDown()) proc.undoManager.beginNewTransaction();   // one drag, one undo
        undoButton.setEnabled (proc.undoManager.canUndo());
        redoButton.setEnabled (proc.undoManager.canRedo());
        screen.tick();
        if (current >= 0) pops[(size_t) current]->tick();
        const auto st = proc.getStatus();
        glow = glow * 0.8f + 0.2f * jlimit (0.0f, 1.0f, st.level * 3.0f);
        voices = st.voices;
        ++frame;
        scope.repaint();
        repaint (Rectangle<int> (0, 0, getWidth(), 116));
    }

    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        g.fillAll (pal.bgBottom);
        if (stars.isNull() || stars.getWidth() != getWidth()) makeStars();
        g.drawImageAt (stars, 0, 0);
        drawSaucer (g, pal);
    }

    void resized() override
    {
        const int w = getWidth(), cx = w / 2;
        hull = { 16.0f, 46.0f, (float) w - 32.0f, 64.0f };
        scope.setBounds (cx - 100, 8, 200, 36);
        preset.setBounds (70, 52, 316, 26);
        const int bw = 74;
        for (auto [b, i] : { std::pair<TextButton*, int> { &saveButton, 0 }, { &initButton, 1 }, { &undoButton, 2 }, { &redoButton, 3 } })
            b->setBounds (70 + i * (bw + 6), 82, bw, 22);
        loudness.setBounds (w - 400, 82, 120, 22);
        master.setBounds (w - 140, 42, 76, 70);
        screen.setBounds (16, 120, w - 32, 548);
        deck.setBounds (16, 674, w - 32, 108);
        keyboard.setBounds (16, 788, w - 32, baseHeight - 788 - 10);
        keyboard.setKeyWidth ((float) (w - 32) / 42.0f);
        overlay.setBounds (getLocalBounds());
        if (current >= 0) open (current);
    }

    void presetMenu()
    {
        PopupMenu m, user;
        m.addItem (1, "Init", true, proc.getCurrentPresetName() == "Init");
        const auto& fp = proc.getFactoryPresets();
        StringArray cats;
        for (const auto& f : fp) cats.addIfNotAlreadyThere (f.category);
        for (const auto& cat : cats)
        {
            PopupMenu group;
            for (int i = 0; i < (int) fp.size(); ++i)
                if (String (fp[(size_t) i].category) == cat) group.addItem (100 + i, fp[(size_t) i].name, true, proc.getCurrentPresetName() == String (fp[(size_t) i].name));
            m.addSubMenu (cat, group);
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
        auto* w = new AlertWindow ("Save preset", "Name your setting:", MessageBoxIconType::NoIcon, this);
        w->addTextEditor ("name", proc.getCurrentPresetName() == "Init" ? String ("My Bass") : proc.getCurrentPresetName());
        w->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
        w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
        w->enterModalState (true, ModalCallbackFunction::create ([this, w] (int r)
        {
            if (r == 1)
            {
                const auto res = proc.saveUserPreset (w->getTextEditorContents ("name"));
                if (res.failed()) AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Magpipes", res.getErrorMessage());
            }
        }), true);
    }

private:
    void makeStars()
    {
        stars = Image (Image::ARGB, jmax (1, getWidth()), jmax (1, getHeight()), true);
        Graphics g (stars);
        const auto& pal = palOf (*this);
        g.setGradientFill (ColourGradient (pal.bgTop, 0.0f, 0.0f, pal.bgBottom, 0.0f, (float) getHeight(), false));
        g.fillAll();
        Random r (1957);
        for (int i = 0; i < 260; ++i)
        {
            const float x = r.nextFloat() * (float) getWidth(), y = r.nextFloat() * (float) getHeight();
            const float s = r.nextFloat() < 0.94f ? 1.0f : 1.8f;
            const float a = 0.08f + 0.35f * r.nextFloat() * (y < 120.0f ? 1.6f : 0.6f);
            g.setColour ((r.nextFloat() < 0.2f ? Colour (0xffcfe6ff) : Colours::white).withAlpha (jmin (1.0f, a)));
            g.fillEllipse (x, y, s, s);
        }
    }

    // the saucer, seen from the side: a chrome band with running lights along its rim and a glass dome on top
    void drawSaucer (Graphics& g, const Palette& pal)
    {
        const auto h = hull;
        const float cx = h.getCentreX();

        // the dome: dark green glass, lit from inside, sitting on a collar
        const float domeBase = h.getY() + 10.0f, domeRx = 150.0f, domeRy = 52.0f;
        Path dome;
        dome.addCentredArc (cx, domeBase, domeRx, domeRy, 0.0f, -MathConstants<float>::halfPi, MathConstants<float>::halfPi, true);
        dome.closeSubPath();
        g.setGradientFill (ColourGradient (Colour (0xff0d2a22).interpolatedWith (pal.accent, 0.12f * glow), cx, domeBase - domeRy, Colour (0xff020806), cx, domeBase, false));
        g.fillPath (dome);
        g.setColour (Colour (0xffcfe9e0).withAlpha (0.5f));
        g.strokePath (dome, PathStrokeType (1.6f));
        Path sheen;
        sheen.addCentredArc (cx, domeBase, domeRx - 14.0f, domeRy - 12.0f, 0.0f, -1.25f, -0.6f, true);
        g.setColour (Colours::white.withAlpha (0.16f));
        g.strokePath (sheen, PathStrokeType (5.0f, PathStrokeType::curved, PathStrokeType::rounded));

        // the band: chrome, bright along the top, dark beneath
        Path band;
        band.addRoundedRectangle (h, h.getHeight() * 0.5f);
        ColourGradient chrome (Colour (0xff2c333b), cx, h.getY(), Colour (0xff0b0e12), cx, h.getBottom(), false);
        chrome.addColour (0.10, Colour (0xff9aa6b2));
        chrome.addColour (0.24, Colour (0xffdfe6ed));
        chrome.addColour (0.42, Colour (0xff6c7783));
        chrome.addColour (0.70, Colour (0xff2a3139));
        chrome.addColour (0.86, Colour (0xff59636e));
        g.setGradientFill (chrome);
        g.fillPath (band);
        g.setColour (Colours::black.withAlpha (0.85f));
        g.strokePath (band, PathStrokeType (1.4f));
        // the collar under the dome
        g.setGradientFill (ColourGradient (Colour (0xffe6ecf2), cx, domeBase - 4.0f, Colour (0xff59636e), cx, domeBase + 12.0f, false));
        g.fillEllipse (cx - domeRx - 12.0f, domeBase - 6.0f, (domeRx + 12.0f) * 2.0f, 16.0f);
        g.setColour (Colours::black.withAlpha (0.6f));
        g.drawEllipse (cx - domeRx - 12.0f, domeBase - 6.0f, (domeRx + 12.0f) * 2.0f, 16.0f, 1.0f);

        // the running lights along the rim: they chase while notes play and glow with the level
        const int lights = 44;
        const float lit = (float) (frame % 60) / 60.0f, y = h.getBottom() - 5.0f;
        for (int i = 0; i < lights; ++i)
        {
            const float u = ((float) i + 0.5f) / (float) lights;
            const float x = h.getX() + 30.0f + u * (h.getWidth() - 60.0f);
            float on = 0.25f;
            if (voices > 0)
            {
                const float dist = std::abs (u - lit);
                on = 0.35f + 0.65f * jmax (0.0f, 1.0f - jmin (dist, 1.0f - dist) * 8.0f) * (0.4f + 0.6f * glow);
            }
            const auto col = (i % 5 == 2) ? pal.accent : runningLight();
            g.setColour (col.withAlpha (0.25f * on));
            g.fillEllipse (x - 6.0f, y - 3.5f, 12.0f, 7.0f);
            g.setColour (col.withAlpha (0.35f + 0.65f * on));
            g.fillEllipse (x - 2.6f, y - 1.6f, 5.2f, 3.2f);
        }

        // the name, under the dome
        const auto nameBox = Rectangle<float> (cx - 180.0f, domeBase + 12.0f, 360.0f, 24.0f);
        g.setFont (spaced (21.0f, 0.55f).boldened());
        g.setColour (Colours::black.withAlpha (0.55f));
        g.drawText ("MAGPIPES", nameBox.translated (0.0f, 1.5f), Justification::centred);
        g.setColour (Colour (0xfff3f7fb));
        g.drawText ("MAGPIPES", nameBox, Justification::centred);
        g.setFont (spaced (8.5f, 0.3f));
        g.setColour (Colour (0xff0b1014).withAlpha (0.7f));
        g.drawText (String::fromUTF8 ("8 WAVETABLE OSCILLATORS  \xc2\xb7  BASS HOUSE  \xc2\xb7  NURAD READY"), Rectangle<float> (cx - 220.0f, domeBase + 36.0f, 440.0f, 11.0f), Justification::centred);

        // the output lamps and voice count on the right
        for (int i = 0; i < 8; ++i)
        {
            const bool onLamp = glow * 8.0f > (float) i + 0.3f;
            const float x = (float) getWidth() - 270.0f + (float) i * 12.0f, ly = 58.0f;
            g.setColour (Colours::black);
            g.fillEllipse (x - 1.0f, ly - 1.0f, 9.0f, 9.0f);
            g.setColour ((i < 6 ? pal.accent : runningLight()).withAlpha (onLamp ? 1.0f : 0.18f));
            g.fillEllipse (x + 0.5f, ly + 0.5f, 6.0f, 6.0f);
        }
        g.setColour (Colour (0xff0b1014).withAlpha (0.8f));
        g.setFont (spaced (9.5f, 0.2f));
        g.drawText (String (voices) + (voices == 1 ? " VOICE" : " VOICES"), Rectangle<float> ((float) getWidth() - 270.0f, 68.0f, 100.0f, 12.0f), Justification::centredLeft);
    }

    StarEditor& editor;
    StarProcessor& proc;
    DomeScope scope;
    MainScreen screen;
    std::vector<std::unique_ptr<Page>> pops;
    Overlay overlay;
    Deck deck;
    Knob master;
    Stepper preset;
    TextButton saveButton, initButton, undoButton, redoButton;
    sleek::Keyboard keyboard;
    skweepy::ui::LoudnessButton loudness;
    Image stars;
    Rectangle<float> hull;
    float glow = 0.0f;
    int voices = 0, current = -1;
    int64 frame = 0;
};

// =====================================================================================================================================

const StringArray& StarEditor::pageNames()
{
    static const StringArray n = []
    {
        StringArray s;
        for (int i = 0; i < 11; ++i) s.add (Content::popInfo (i).name);
        return s;
    }();
    return n;
}

StarEditor::StarEditor (StarProcessor& p) : AudioProcessorEditor (p), proc (p)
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
    proc.getWavetableBroadcaster().addChangeListener (this);
    startTimerHz (30);
}

StarEditor::~StarEditor()
{
    stopTimer();
    proc.getPresetBroadcaster().removeChangeListener (this);
    proc.getWavetableBroadcaster().removeChangeListener (this);
    tips.reset();
    content.reset();
    setLookAndFeel (nullptr);
}

void StarEditor::paint (Graphics& g)                  { g.fillAll (look.pal.bgBottom); }

void StarEditor::resized()
{
    const float s = (float) getWidth() / (float) baseWidth;
    content->setTransform (AffineTransform::scale (s));
    content->setBounds (0, 0, baseWidth, baseHeight);
}

void StarEditor::timerCallback()                      { content->tick(); }
void StarEditor::changeListenerCallback (ChangeBroadcaster*)   { content->tick();  content->repaint(); }

void StarEditor::showPage (int page)                  { content->open (page); }
int StarEditor::currentPage() const                   { return content->page(); }
String StarEditor::shownPresetName() const            { return content->presetText(); }
StringArray StarEditor::controlledParameters() const  { return content->allIds(); }
int StarEditor::countControls() const                 { return content->allIds().size(); }
void StarEditor::selectModulator (int slot)           { content->open (MainScreen::popMods, slot); }
void StarEditor::selectPerformer (int perf)           { content->open (MainScreen::popPerform, perf); }
void StarEditor::drawStep (int step, float value)
{
    auto& pp = content->perform();
    if (auto* se = pp.panel (pp.selectedPerformer()).steps) se->setStep (step, value);
}
void StarEditor::refreshForTests()                    { content->tick(); }

} // namespace skweepy::star
