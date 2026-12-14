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
            const bool bip = whole (s, pid::mod (k, "bipolar")) != 0;
            Path p;
            for (int i = 0; i <= 200; ++i)
            {
                const float u = (float) i / 200.0f, w = lfoShapeAt (shape, std::fmod (u * 2.0f + v ("phase"), 1.0f));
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

class OscPage final : public Page
{
public:
    explicit OscPage (StarProcessor& p) : Page (p)
    {
        for (int k = 0; k < numWt; ++k)
        {
            auto& O = osc[(size_t) k];
            O.box = &group (*this, "OSCILLATOR " + String (k + 1));
            O.pic = own (new TablePic (p, k));  O.box->addAndMakeVisible (O.pic);
            O.on = &button (*O.box, pid::osc (k, "on"), "OFF", "ON");
            O.table = &choice (*O.box, pid::osc (k, "table"), "wavetable");
            O.mode = &choice (*O.box, pid::osc (k, "mode"), "mode");
            O.pos = &knob (*O.box, pid::osc (k, "pos"), "position", "Where in the table it reads: the waves morph from first to last");
            O.a = &knob (*O.box, pid::osc (k, "a"), "control 1");
            O.b = &knob (*O.box, pid::osc (k, "b"), "control 2");
            O.level = &knob (*O.box, pid::osc (k, "level"), "level");
            O.pan = &knob (*O.box, pid::osc (k, "pan"), "pan");
            O.oct = &knob (*O.box, pid::osc (k, "oct"), "octave");
            O.semi = &knob (*O.box, pid::osc (k, "semi"), "semi");
            O.fine = &knob (*O.box, pid::osc (k, "fine"), "fine");
            O.pm1 = &knob (*O.box, pid::osc (k, "pm1"), "pm 1", "How much phase modulator 1 bends this wave");
            O.pm2 = &knob (*O.box, pid::osc (k, "pm2"), "pm 2", "How much phase modulator 2 bends this wave");
            O.aux = &knob (*O.box, pid::osc (k, "aux"), "aux", "How much the aux source bends this wave's phase");
            O.auxSrc = &choice (*O.box, pid::osc (k, "auxsrc"), "aux from");
            O.key = &button (*O.box, pid::osc (k, "key"), "FIXED", "KEYS");
            O.free = &button (*O.box, pid::osc (k, "free"), "RESET", "FREE");
            O.uni = &button (*O.box, pid::osc (k, "uni"), "SOLO", "UNISON");
            O.uni->setTooltip ("UNISON: the unison voices play this oscillator. SOLO: one voice in the middle (a solid sub under a wide layer)");
            O.phase = &knob (*O.box, pid::osc (k, "phase"), "phase");
            O.load = own (new TextButton ("LOAD"));
            O.load->setTooltip ("Load your own wavetable from a .wav file (frames of 2048 samples)");
            O.load->onClick = [this, k] { loadTable (k); };
            O.box->addAndMakeVisible (O.load);
        }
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
        }
    }

    void resized() override
    {
        const int leftW = 828;
        for (int k = 0; k < numWt; ++k)
        {
            auto& O = osc[(size_t) k];
            O.box->setBounds (0, k * 196, leftW, 190);
            auto b = O.box->body();
            O.pic->setBounds (b.removeFromLeft (190));
            b.removeFromLeft (8);
            auto r1 = b.removeFromTop (b.getHeight() / 2);
            lay (r1, { { O.on, 54 }, { O.uni, 66 }, { O.table, 196 }, { O.mode, 112 }, { O.pos, 0 }, { O.a, 0 }, { O.b, 0 }, { O.level, 0 }, { O.pan, 0 } });
            lay (b, { { O.oct, 0 }, { O.semi, 0 }, { O.fine, 0 }, { O.pm1, 0 }, { O.pm2, 0 }, { O.aux, 0 }, { O.auxSrc, 96 }, { O.key, 52 }, { O.free, 52 }, { O.phase, 0 }, { O.load, 52 } });
            for (auto* c : { (Component*) O.on, (Component*) O.uni, (Component*) O.key, (Component*) O.free, (Component*) O.load })
                c->setBounds (c->getBounds().withSizeKeepingCentre (c->getWidth(), 30));
        }
        pmBox->setBounds (leftW + 8, 0, getWidth() - leftW - 8, 190);
        noiseBox->setBounds (leftW + 8, 196, getWidth() - leftW - 8, 190);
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
            lay (nb.removeFromTop (nb.getHeight() / (numNoise - k)), { { N.name, 62 }, { N.on, 52 }, { N.type, 104 }, { N.color, 0 }, { N.level, 0 } });
            N.on->setBounds (N.on->getBounds().withSizeKeepingCentre (52, 30));
        }
    }

    void tick() override
    {
        for (int k = 0; k < numWt; ++k)
        {
            auto& O = osc[(size_t) k];
            const int mode = whole (state, pid::osc (k, "mode"));
            O.a->setLabel (String (oscModeLabel (mode, 0)).toLowerCase());
            O.b->setLabel (String (oscModeLabel (mode, 1)).toLowerCase());
            O.pic->repaint();
        }
    }

private:
    void loadTable (int k)
    {
        chooser = std::make_unique<FileChooser> ("Load a wavetable", File(), "*.wav");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this, k] (const FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (! f.existsAsFile()) return;
            const auto r = proc.loadUserWavetable (k, f);
            if (r.failed()) { AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Magpipes", r.getErrorMessage());  return; }
            setParamValue (state, pid::osc (k, "table"), (float) Tables::userIndex());
            osc[(size_t) k].pic->repaint();
        });
    }

    struct Osc { Group* box = nullptr;  TablePic* pic = nullptr;  ParamButton *on = nullptr, *key = nullptr, *free = nullptr, *uni = nullptr;  Choice *table = nullptr, *mode = nullptr, *auxSrc = nullptr;
                 Knob *pos = nullptr, *a = nullptr, *b = nullptr, *level = nullptr, *pan = nullptr, *oct = nullptr, *semi = nullptr, *fine = nullptr, *pm1 = nullptr, *pm2 = nullptr,
                      *aux = nullptr, *phase = nullptr;  TextButton* load = nullptr; };
    struct Pm { Title* name = nullptr;  Knob *ratio = nullptr, *fine = nullptr, *level = nullptr;  ParamButton* fixed = nullptr; };
    struct Noise { Title* name = nullptr;  ParamButton* on = nullptr;  Choice* type = nullptr;  Knob *color = nullptr, *level = nullptr; };
    std::array<Osc, numWt> osc;
    std::array<Pm, numPm> pm;
    std::array<Noise, numNoise> noise;
    Group *pmBox = nullptr, *noiseBox = nullptr;
    std::unique_ptr<FileChooser> chooser;
};

class ShapePage final : public Page
{
public:
    explicit ShapePage (StarProcessor& p) : Page (p)
    {
        for (int k = 0; k < numIns; ++k)
        {
            auto& I = ins[(size_t) k];
            I.box = &group (*this, String ("INSERT ") + (char) ('A' + k));
            I.type = &choice (*I.box, pid::ins (k, "type"), "type");
            I.key = &button (*I.box, pid::ins (k, "key"), "FIXED", "KEYS");
            I.p1 = &knob (*I.box, pid::ins (k, "p1"), "control 1");
            I.p2 = &knob (*I.box, pid::ins (k, "p2"), "control 2");
            I.mix = &knob (*I.box, pid::ins (k, "mix"), "mix");
        }
        filBox = &group (*this, "FILTER");
        filOn = &button (*filBox, pid::fil ("on"), "OFF", "ON");
        filType = &choice (*filBox, pid::fil ("type"), "type");
        filMode = &knob (*filBox, pid::fil ("mode"), "mode");
        filMode->valueText = [this] { return String (filModeName (whole (state, pid::fil ("type")), whole (state, pid::fil ("mode")))); };
        cutoff = &knob (*filBox, pid::fil ("cutoff"), "cutoff");
        res = &knob (*filBox, pid::fil ("res"), "resonance");
        third = &knob (*filBox, pid::fil ("third"), "drive");
        filMix = &knob (*filBox, pid::fil ("mix"), "mix");
        filKey = &knob (*filBox, pid::fil ("key"), "keys");
        filGain = &knob (*filBox, pid::fil ("gain"), "gain");

        routeBox = &group (*this, "ROUTING");
        route = &choice (*routeBox, "route", "signal flow");
        feedback = &knob (*routeBox, "feedback", "feedback", "Sends some of the voice back into the inserts: growl and scream");
        fbTap = &choice (*routeBox, "fbtap", "feedback from");

        ampBox = &group (*this, "AMP");
        ampPic = own (new EnvPic (state, "amp_"));  ampBox->addAndMakeVisible (ampPic);
        for (auto [w, label] : { std::pair<const char*, const char*> { "attack", "attack" }, { "hold", "hold" }, { "decay", "decay" }, { "sustain", "sustain" },
                                 { "release", "release" }, { "curve", "curve" }, { "vel", "velocity" } })
            amp.push_back (&knob (*ampBox, pid::amp (w), label));
    }

    void resized() override
    {
        const int w = getWidth(), gap = 8;
        const int iw = (w - 2 * gap) / 3;
        for (int k = 0; k < numIns; ++k)
        {
            auto& I = ins[(size_t) k];
            I.box->setBounds (k * (iw + gap), 0, iw, 190);
            auto b = I.box->body();
            lay (b.removeFromTop (48), { { I.type, 0 }, { I.key, 70 } });
            I.key->setBounds (I.key->getBounds().withSizeKeepingCentre (70, 30));
            lay (b.reduced (10, 0), { { I.p1, 0 }, { I.p2, 0 }, { I.mix, 0 } }, 12);
        }
        filBox->setBounds (0, 196, 556, 190);
        auto fb = filBox->body();
        lay (fb.removeFromTop (48), { { filOn, 54 }, { filType, 0 } });
        filOn->setBounds (filOn->getBounds().withSizeKeepingCentre (54, 30));
        lay (fb, { { filMode, 0 }, { cutoff, 0 }, { res, 0 }, { third, 0 }, { filMix, 0 }, { filKey, 0 }, { filGain, 0 } });
        routeBox->setBounds (556 + gap, 196, 292, 190);
        auto rb = routeBox->body();
        route->setBounds (rb.removeFromTop (48));
        lay (rb, { { feedback, 96 }, { fbTap, 0 } });
        fbTap->setBounds (fbTap->getBounds().withSizeKeepingCentre (fbTap->getWidth(), 48));
        ampBox->setBounds (556 + gap + 292 + gap, 196, w - (556 + gap + 292 + gap), 190);
        auto ab = ampBox->body();
        ampPic->setBounds (ab.removeFromTop (52));
        ab.removeFromTop (4);
        auto ar = ab;
        const int kw = ar.getWidth() / (int) amp.size();
        for (auto* k : amp) k->setBounds (ar.removeFromLeft (kw));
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
        third->setLabel (String (filThirdLabel (whole (state, pid::fil ("type")))).toLowerCase());
        ampPic->repaint();
    }

private:
    struct Ins { Group* box = nullptr;  Choice* type = nullptr;  ParamButton* key = nullptr;  Knob *p1 = nullptr, *p2 = nullptr, *mix = nullptr; };
    std::array<Ins, numIns> ins;
    Group *filBox = nullptr, *routeBox = nullptr, *ampBox = nullptr;
    ParamButton* filOn = nullptr;
    Choice *filType = nullptr, *route = nullptr, *fbTap = nullptr;
    Knob *filMode = nullptr, *cutoff = nullptr, *res = nullptr, *third = nullptr, *filMix = nullptr, *filKey = nullptr, *filGain = nullptr, *feedback = nullptr;
    EnvPic* ampPic = nullptr;
    std::vector<Knob*> amp;
};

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
        envTitle->setBounds (r.removeFromTop (18));
        row (r.removeFromTop (r.getHeight() / 2 - 9), env);
        lfoTitle->setBounds (r.removeFromTop (18));
        row (r, lfo);
    }
    void tick() override                                   { pic->repaint(); }
private:
    int k;
    ModPic* pic = nullptr;
    Title *envTitle = nullptr, *lfoTitle = nullptr;
    std::vector<Component*> env, lfo;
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
        panelBox->title = "MODULATOR " + String (selected + 1) + String::fromUTF8 ("   \xc2\xb7   ROUTE IT ON THE MATRIX PAGE");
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

class FxPage final : public Page
{
public:
    explicit FxPage (StarProcessor& p) : Page (p)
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
        voiceBox = &group (*this, "VOICES");
        vmode = &choice (*voiceBox, "vmode", "voice mode");
        harmony = &choice (*voiceBox, "harmony", "unison chord");
        glideAlways = &button (*voiceBox, "glidealways", "GLIDE: LEGATO", "GLIDE: ALWAYS");
        for (auto [id, label] : { std::pair<const char*, const char*> { "voices", "voices" }, { "glide", "glide" }, { "unison", "unison" }, { "unidetune", "detune" },
                                  { "unispread", "spread" }, { "uniblend", "blend" }, { "bendrange", "bend range" }, { "pitch", "pitch" } })
            voice.push_back (&knob (*voiceBox, id, label));
        windBox = &group (*this, String::fromUTF8 ("NURAD  \xc2\xb7  BREATH"));
        wind = &choice (*windBox, "wind", "wind controller");
        breathLevel = &knob (*windBox, "breathlevel", "breath > level", "How much your breath sets the loudness (CC2)");
        breathSmooth = &knob (*windBox, "breathsmooth", "smoothing");
        breathBar = own (new Bar (runningLight()));
        windBox->addAndMakeVisible (breathBar);
        windLamp = &title (*windBox, "WIND: AUTO", 11.0f);
        outBox = &group (*this, "OUTPUT");
        fxRoute = &choice (*outBox, "fxroute", "fx order");
        outBar = own (new Bar());
        outBox->addAndMakeVisible (outBar);
    }
    void resized() override
    {
        const int w = getWidth(), gap = 8, fw = (w - 2 * gap) / 3;
        for (int k = 0; k < numFx; ++k)
        {
            auto& F = fx[(size_t) k];
            F.box->setBounds (k * (fw + gap), 0, fw, 190);
            auto b = F.box->body();
            F.type->setBounds (b.removeFromTop (48));
            lay (b, { { F.p[0], 0 }, { F.p[1], 0 }, { F.p[2], 0 }, { F.mix, 0 } });
        }
        voiceBox->setBounds (0, 196, 700, 190);
        auto vb = voiceBox->body();
        lay (vb.removeFromTop (48), { { vmode, 150 }, { harmony, 150 }, { nullptr, 0 }, { glideAlways, 150 } });
        glideAlways->setBounds (glideAlways->getBounds().withSizeKeepingCentre (150, 30));
        const int kw = vb.getWidth() / (int) voice.size();
        for (auto* k : voice) k->setBounds (vb.removeFromLeft (kw));
        windBox->setBounds (700 + gap, 196, 300, 190);
        auto wb = windBox->body();
        wind->setBounds (wb.removeFromTop (48));
        breathBar->setBounds (wb.removeFromRight (12).reduced (0, 4));
        wb.removeFromRight (6);
        windLamp->setBounds (wb.removeFromBottom (16));
        lay (wb, { { breathLevel, 0 }, { breathSmooth, 0 } });
        outBox->setBounds (700 + gap + 300 + gap, 196, w - (700 + gap + 300 + gap), 190);
        auto ob = outBox->body();
        fxRoute->setBounds (ob.removeFromTop (48));
        outBar->setBounds (ob.withSizeKeepingCentre (16, ob.getHeight() - 10));
    }
    void tick() override
    {
        for (int k = 0; k < numFx; ++k)
        {
            const int t = whole (state, pid::fx (k, "type"));
            for (int j = 0; j < 3; ++j) fx[(size_t) k].p[(size_t) j]->setLabel (t == fxOff ? "control " + String (j + 1) : String (fxLabel (t, j)).toLowerCase());
        }
        const auto st = proc.getStatus();
        breathBar->set (st.breath);
        outBar->set (st.level * 2.0f);
        windLamp->setText (st.wind ? "WIND CONTROLLER: PLAYING" : "WIND CONTROLLER: NOT HEARD");
    }
private:
    struct Fx { Group* box = nullptr;  Choice* type = nullptr;  std::array<Knob*, 3> p {};  Knob* mix = nullptr; };
    std::array<Fx, numFx> fx;
    Group *voiceBox = nullptr, *windBox = nullptr, *outBox = nullptr;
    Choice *vmode = nullptr, *harmony = nullptr, *wind = nullptr, *fxRoute = nullptr;
    ParamButton* glideAlways = nullptr;
    std::vector<Knob*> voice;
    Knob *breathLevel = nullptr, *breathSmooth = nullptr;
    Bar *breathBar = nullptr, *outBar = nullptr;
    Title* windLamp = nullptr;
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

} // namespace

// =====================================================================================================================================
// the saucer and everything on it
// =====================================================================================================================================

class StarEditor::Content final : public Component
{
public:
    Content (StarEditor& ed, StarProcessor& p)
        : editor (ed), proc (p), scope (p), deck (p), master (p.apvts, "master", "master"),
          keyboard (p.keyboardState, MidiKeyboardComponent::horizontalKeyboard), loudness (*this, p.loudness, ufoPalette().accent)
    {
        addAndMakeVisible (loudness);
        pages.push_back (std::make_unique<OscPage> (p));
        pages.push_back (std::make_unique<ShapePage> (p));
        pages.push_back (std::make_unique<MotionPage> (p));
        pages.push_back (std::make_unique<PerformPage> (p));
        pages.push_back (std::make_unique<MatrixPage> (p));
        pages.push_back (std::make_unique<FxPage> (p));
        for (int i = 0; i < (int) pages.size(); ++i)
        {
            addChildComponent (*pages[(size_t) i]);
            auto* b = tabs.add (new TextButton (pageNames()[i]));
            b->setRadioGroupId (770);
            b->setClickingTogglesState (true);
            b->onClick = [this, i] { show (i); };
            addAndMakeVisible (b);
        }

        preset.arrowWidth = 30;
        preset.setTooltip ("Choose a preset: 300 for bass house, in twenty families");
        preset.prev.setTooltip ("Previous preset");
        preset.next.setTooltip ("Next preset");
        preset.onStep = [this] (int d) { proc.loadAdjacentPreset (d); };
        preset.onOpen = [this] { presetMenu(); };
        saveButton.setButtonText ("SAVE");
        saveButton.setTooltip ("Save the setting as one of your presets");
        saveButton.onClick = [this] { askToSave(); };
        initButton.setButtonText ("INIT");
        initButton.setTooltip ("Start from a plain saw");
        initButton.onClick = [this] { proc.initPatch(); };
        master.setTooltip ("Output level");
        keyboard.accent = palOf (ed).accent;
        keyboard.setAvailableRange (24, 96);
        keyboard.setScrollButtonsVisible (false);
        for (Component* c : { (Component*) &scope, (Component*) &preset, (Component*) &saveButton, (Component*) &initButton, (Component*) &master,
                              (Component*) &deck, (Component*) &keyboard })
            addAndMakeVisible (c);
        show (0);
        tick();
    }

    void show (int page)
    {
        current = jlimit (0, (int) pages.size() - 1, page);
        for (int i = 0; i < (int) pages.size(); ++i)
        {
            pages[(size_t) i]->setVisible (i == current);
            tabs[i]->setToggleState (i == current, dontSendNotification);
        }
        pages[(size_t) current]->tick();
    }
    int page() const                                       { return current; }
    MotionPage& motion()                                   { return *dynamic_cast<MotionPage*> (pages[2].get()); }
    PerformPage& perform()                                 { return *dynamic_cast<PerformPage*> (pages[3].get()); }
    String presetText() const                              { return preset.getText(); }
    StringArray allIds() const
    {
        StringArray s;
        for (const auto& pg : pages) s.addArray (pg->ids);
        s.addArray (deck.ids);
        s.add ("master");
        for (const char* id : { "lufs_auto", "lufs_target", "lufs_speed", "lufs_boost", "lufs_trim", "lufs_limit", "lufs_ceiling" }) s.add (id);   // behind the LUFS pill
        return s;
    }

    void tick()
    {
        const auto name = proc.getCurrentPresetName() + (proc.isModified() ? " *" : "");
        if (preset.getText() != name) preset.setText (name);
        pages[(size_t) current]->tick();
        const auto st = proc.getStatus();
        glow = glow * 0.8f + 0.2f * jlimit (0.0f, 1.0f, st.level * 3.0f);
        voices = st.voices;
        ++frame;
        scope.repaint();
        repaint (hullArea.toNearestInt().expanded (4));
    }

    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        g.fillAll (pal.bgBottom);
        if (stars.isNull() || stars.getWidth() != getWidth()) makeStars();
        g.drawImageAt (stars, 0, 0);

        // the tractor beam: a pale cone from the saucer's belly over the pages
        {
            const float cx = (float) getWidth() * 0.5f, top = hullArea.getBottom() - 8.0f, bottom = (float) getHeight();
            Path beam;
            beam.startNewSubPath (cx - 90.0f, top);
            beam.lineTo (cx + 90.0f, top);
            beam.lineTo (cx + 520.0f, bottom);
            beam.lineTo (cx - 520.0f, bottom);
            beam.closeSubPath();
            g.setGradientFill (ColourGradient (pal.accent.withAlpha (0.10f + 0.08f * glow), cx, top, pal.accent.withAlpha (0.0f), cx, bottom * 0.85f, false));
            g.fillPath (beam);
        }

        drawSaucer (g, pal);
    }

    void resized() override
    {
        const int w = getWidth();
        hullArea = { 30.0f, 116.0f, (float) w - 60.0f, 124.0f };
        domeArea = { (float) w * 0.5f - 250.0f, 8.0f, 500.0f, 144.0f };
        scope.setBounds ((int) ((float) w * 0.5f) - 150, 42, 300, 92);
        preset.setBounds (120, 144, 330, 34);
        saveButton.setBounds (190, 202, 90, 28);
        initButton.setBounds (290, 202, 90, 28);
        loudness.setBounds (w - 380, 202, 120, 28);                 // across the hull from SAVE and INIT
        master.setBounds (w - 214, 140, 80, 84);

        const int tabY = 252, tabW = 168, tabGap = 10;
        const int tabsW = (int) pages.size() * tabW + ((int) pages.size() - 1) * tabGap;
        for (int i = 0; i < tabs.size(); ++i) tabs[i]->setBounds ((w - tabsW) / 2 + i * (tabW + tabGap), tabY, tabW, 32);
        const auto area = Rectangle<int> (16, 294, w - 32, 386);
        for (auto& pg : pages) pg->setBounds (area);
        deck.setBounds (16, 688, w - 32, 110);
        keyboard.setBounds (16, 806, w - 32, baseHeight - 806 - 12);
        keyboard.setKeyWidth ((float) (w - 32) / 42.0f);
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
        // a faint band of the galaxy across the top, and a few hundred stars, the same every time
        g.setGradientFill (ColourGradient (Colour (0x142a4a6a), (float) getWidth() * 0.2f, 0.0f, Colour (0x00000000), (float) getWidth() * 0.2f, 260.0f, true));
        g.fillRect (getLocalBounds());
        Random r (1957);
        for (int i = 0; i < 420; ++i)
        {
            const float x = r.nextFloat() * (float) getWidth(), y = r.nextFloat() * (float) getHeight();
            const float s = r.nextFloat() < 0.92f ? 1.0f : 2.0f;
            const float a = 0.15f + 0.6f * r.nextFloat() * (y < 280.0f ? 1.0f : 0.5f);
            g.setColour ((r.nextFloat() < 0.2f ? Colour (0xffcfe6ff) : Colours::white).withAlpha (a));
            g.fillEllipse (x, y, s, s);
            if (s > 1.5f && a > 0.5f)
            {
                g.setColour (Colours::white.withAlpha (a * 0.25f));
                g.drawLine (x - 3.0f, y + 1.0f, x + 5.0f, y + 1.0f, 0.6f);
                g.drawLine (x + 1.0f, y - 3.0f, x + 1.0f, y + 5.0f, 0.6f);
            }
        }
    }

    // the saucer: a chrome hull (a wide, flat ellipse), a band of running lights round its middle, a glass dome on top
    void drawSaucer (Graphics& g, const Palette& pal)
    {
        const auto h = hullArea;
        const float cx = h.getCentreX();

        // shadow and the underside glow
        g.setColour (Colours::black.withAlpha (0.55f));
        g.fillEllipse (h.translated (0.0f, 10.0f));
        g.setGradientFill (ColourGradient (pal.accent.withAlpha (0.25f * (0.4f + glow)), cx, h.getBottom(), pal.accent.withAlpha (0.0f), cx + 220.0f, h.getBottom() + 30.0f, true));
        g.fillEllipse (cx - 240.0f, h.getBottom() - 28.0f, 480.0f, 56.0f);

        // the dome: dark green glass, lit from inside
        const auto d = domeArea;
        Path dome;
        dome.addCentredArc (d.getCentreX(), h.getY() + 34.0f, d.getWidth() * 0.5f, d.getHeight() - 6.0f, 0.0f, -MathConstants<float>::halfPi, MathConstants<float>::halfPi, true);
        dome.closeSubPath();
        g.setGradientFill (ColourGradient (Colour (0xff0d2a22).interpolatedWith (pal.accent, 0.12f * glow), d.getCentreX(), d.getY() + 40.0f,
                                           Colour (0xff020806), d.getCentreX(), h.getY() + 34.0f, false));
        g.fillPath (dome);
        g.setGradientFill (ColourGradient (pal.accent.withAlpha (0.10f + 0.20f * glow), d.getCentreX(), h.getY() + 10.0f, pal.accent.withAlpha (0.0f), d.getCentreX(), d.getY(), true));
        g.fillPath (dome);
        // the glass: a rim, and a sheen across the upper left
        g.setColour (Colour (0xffcfe9e0).withAlpha (0.55f));
        g.strokePath (dome, PathStrokeType (2.0f));
        Path sheen;
        sheen.addCentredArc (d.getCentreX(), h.getY() + 34.0f, d.getWidth() * 0.5f - 18.0f, d.getHeight() - 26.0f, 0.0f, -1.25f, -0.55f, true);
        g.setColour (Colours::white.withAlpha (0.18f));
        g.strokePath (sheen, PathStrokeType (7.0f, PathStrokeType::curved, PathStrokeType::rounded));
        // the dome's ribs, as on a 1950s saucer
        g.setColour (Colour (0xffbcd4cc).withAlpha (0.16f));
        for (float a : { -0.9f, -0.45f, 0.0f, 0.45f, 0.9f })
        {
            Path rib;
            rib.addCentredArc (d.getCentreX(), h.getY() + 34.0f, d.getWidth() * 0.5f * std::abs (std::sin (a)) + 1.0f, d.getHeight() - 6.0f, 0.0f,
                               a < 0.0f ? -MathConstants<float>::halfPi : 0.0f, a < 0.0f ? 0.0f : MathConstants<float>::halfPi, true);
            g.strokePath (rib, PathStrokeType (1.0f));
        }

        // the hull: chrome, bright along the upper slope, dark beneath, a polished band at the rim
        Path hull;
        hull.addEllipse (h);
        ColourGradient chrome (Colour (0xff2c333b), cx, h.getY(), Colour (0xff0b0e12), cx, h.getBottom(), false);
        chrome.addColour (0.18, Colour (0xff9aa6b2));
        chrome.addColour (0.34, Colour (0xffe8eef4));
        chrome.addColour (0.46, Colour (0xff6c7783));
        chrome.addColour (0.50, Colour (0xff1c2229));
        chrome.addColour (0.56, Colour (0xff8a96a2));
        chrome.addColour (0.72, Colour (0xff3a434c));
        g.setGradientFill (chrome);
        g.fillPath (hull);
        // the dome sits in a collar
        g.setGradientFill (ColourGradient (Colour (0xffe6ecf2), cx, h.getY() + 22.0f, Colour (0xff59636e), cx, h.getY() + 46.0f, false));
        g.fillEllipse (d.getCentreX() - d.getWidth() * 0.5f - 14.0f, h.getY() + 22.0f, d.getWidth() + 28.0f, 26.0f);
        g.setColour (Colours::black.withAlpha (0.6f));
        g.drawEllipse (d.getCentreX() - d.getWidth() * 0.5f - 14.0f, h.getY() + 22.0f, d.getWidth() + 28.0f, 26.0f, 1.2f);
        // panel lines radiating on the hull
        g.setColour (Colours::black.withAlpha (0.22f));
        for (int i = -7; i <= 7; ++i)
        {
            if (i == 0) continue;
            const float u = (float) i / 8.0f;
            g.drawLine (cx + u * h.getWidth() * 0.2f, h.getY() + 26.0f, cx + u * h.getWidth() * 0.48f, h.getCentreY(), 0.8f);
        }
        g.setColour (Colours::black.withAlpha (0.85f));
        g.strokePath (hull, PathStrokeType (1.5f));

        // the band of running lights round the middle: they chase while notes play and glow with the level
        const int lights = 30;
        const float lit = (float) (frame % 60) / 60.0f;
        for (int i = 0; i < lights; ++i)
        {
            const float u = ((float) i + 0.5f) / (float) lights;
            const float ang = MathConstants<float>::pi * (u - 0.5f) * 0.92f;
            const float x = cx + std::sin (ang) * h.getWidth() * 0.49f, y = h.getCentreY() + 4.0f + std::cos (ang) * 6.0f;
            float on = 0.25f;
            if (voices > 0)
            {
                const float dist = std::abs (u - lit);
                on = 0.35f + 0.65f * jmax (0.0f, 1.0f - jmin (dist, 1.0f - dist) * 6.0f) * (0.4f + 0.6f * glow);
            }
            const auto col = (i % 5 == 2) ? pal.accent : runningLight();
            g.setColour (col.withAlpha (0.25f * on));
            g.fillEllipse (x - 9.0f, y - 6.0f, 18.0f, 12.0f);
            g.setColour (Colours::black);
            g.fillEllipse (x - 5.0f, y - 3.5f, 10.0f, 7.0f);
            g.setColour (col.withAlpha (0.35f + 0.65f * on));
            g.fillEllipse (x - 3.8f, y - 2.4f, 7.6f, 4.8f);
        }

        // the name on the hull's front, and small labels by the controls
        g.setColour (Colours::black.withAlpha (0.55f));
        g.setFont (spaced (27.0f, 0.55f).boldened());
        g.drawText ("MAGPIPES", Rectangle<float> (cx - 200.0f, h.getBottom() - 46.0f, 400.0f, 30.0f).translated (0.0f, 1.5f), Justification::centred);
        g.setColour (Colour (0xfff3f7fb));
        g.drawText ("MAGPIPES", Rectangle<float> (cx - 200.0f, h.getBottom() - 46.0f, 400.0f, 30.0f), Justification::centred);
        g.setFont (spaced (9.5f, 0.3f));
        g.setColour (Colour (0xffc9d4de).withAlpha (0.85f));
        g.drawText (String::fromUTF8 ("SKWEEPY  \xc2\xb7  WAVETABLE SYNTH FOR BASS HOUSE  \xc2\xb7  NURAD READY"), Rectangle<float> (cx - 260.0f, h.getBottom() - 20.0f, 520.0f, 12.0f), Justification::centred);
        g.setColour (Colour (0xff0b1014).withAlpha (0.75f));
        g.setFont (spaced (10.0f, 0.25f));
        g.drawText ("PRESET", Rectangle<float> (120.0f, 130.0f, 330.0f, 12.0f), Justification::centred);
        g.drawText ("OUTPUT", Rectangle<float> ((float) getWidth() - 322.0f, 156.0f, 110.0f, 12.0f), Justification::centredLeft);
        // the output lamps on the right of the hull
        for (int i = 0; i < 8; ++i)
        {
            const bool onLamp = glow * 8.0f > (float) i + 0.3f;
            const float x = (float) getWidth() - 320.0f + (float) i * 13.0f, y = 172.0f;
            g.setColour (Colours::black);
            g.fillEllipse (x - 1.0f, y - 1.0f, 10.0f, 10.0f);
            g.setColour ((i < 6 ? pal.accent : runningLight()).withAlpha (onLamp ? 1.0f : 0.18f));
            g.fillEllipse (x + 0.5f, y + 0.5f, 7.0f, 7.0f);
        }
        g.setColour (Colour (0xff0b1014).withAlpha (0.8f));
        g.setFont (spaced (10.0f, 0.2f));
        g.drawText (String (voices) + (voices == 1 ? " VOICE" : " VOICES"), Rectangle<float> ((float) getWidth() - 322.0f, 186.0f, 110.0f, 14.0f), Justification::centredLeft);
    }

    StarEditor& editor;
    StarProcessor& proc;
    DomeScope scope;
    std::vector<std::unique_ptr<Page>> pages;
    OwnedArray<TextButton> tabs;
    Deck deck;
    Knob master;
    Stepper preset;
    TextButton saveButton, initButton;
    sleek::Keyboard keyboard;
    skweepy::ui::LoudnessButton loudness;
    Image stars;
    Rectangle<float> hullArea, domeArea;
    float glow = 0.0f;
    int voices = 0, current = 0;
    int64 frame = 0;
};

// =====================================================================================================================================

const StringArray& StarEditor::pageNames()
{
    static const StringArray n { "OSCILLATORS", "SHAPE", "MOTION", "PERFORM", "MATRIX", "FX & VOICE" };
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

void StarEditor::showPage (int page)                  { content->show (page); }
int StarEditor::currentPage() const                   { return content->page(); }
String StarEditor::shownPresetName() const            { return content->presetText(); }
StringArray StarEditor::controlledParameters() const  { return content->allIds(); }
int StarEditor::countControls() const                 { return content->allIds().size(); }
void StarEditor::selectModulator (int slot)           { content->show (2);  content->motion().select (slot); }
void StarEditor::selectPerformer (int perf)           { content->show (3);  content->perform().select (perf); }
void StarEditor::drawStep (int step, float value)
{
    auto& pp = content->perform();
    if (auto* se = pp.panel (pp.selectedPerformer()).steps) se->setStep (step, value);
}
void StarEditor::refreshForTests()                    { content->tick(); }

} // namespace skweepy::star
