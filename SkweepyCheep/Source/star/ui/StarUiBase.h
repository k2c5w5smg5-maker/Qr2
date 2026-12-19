// Magpipes: what every part of the editor is built from. A sheet owns its controls and knows which parameter each one is tied
// to; a page is a sheet of the synth itself. Then the small helpers and the pictures: the dome's scope, an oscillator's table and
// its wave, a level bar, the envelope and modulator curves, a performer's steps, the count of matrix routes.
// StarKnob.h (the knobs with their modulation arcs, included at the end), StarPanels.h (the panels), StarTopRow.h, StarNav.h,
// StarEditorHost.h and StarMacroStrip.h (the frame), StarMore.h (the MORE panel) and StarEditor.cpp build on this.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include <array>
#include <functional>
#include <memory>
#include <tuple>
#include <utility>
#include <vector>

#include "StarEditor.h"
#include "../StarProcessor.h"
#include "../../ui/MapPanel.h"

namespace skweepy::star::gui
{
using namespace juce;
using namespace skweepy::bass::ui;

// ---- small helpers -------------------------------------------------------------------------------------------------------------------
// lays components left to right across r: a width above zero is fixed, zero shares what is left equally
inline void lay (Rectangle<int> r, std::initializer_list<std::pair<Component*, int>> items, int gap = 4)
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

inline float real (APVTS& s, const String& id)                 { return paramValue (s, id); }
inline int whole (APVTS& s, const String& id)                  { return roundToInt (paramValue (s, id)); }

// every control a sheet makes carries its parameter's id, so a part of the screen can say which of its controls holds a parameter
inline const Identifier tiedParamProperty { "magpipesParam" };
inline void tagParam (Component& c, const String& id)       { c.getProperties().set (tiedParamProperty, id); }
inline String taggedParam (const Component& c)              { return c.getProperties()[tiedParamProperty].toString(); }

// a sheet: owns its controls and remembers which parameter each one is tied to
// The sheet itself, and the cards on it, let the mouse through where there is no control. So a MAP modulator held over a gap
// between two knobs is over nothing, and is not taken to be meant for some switch near by.
class Sheet : public Component
{
public:
    explicit Sheet (APVTS& s) : state (s)  { setInterceptsMouseClicks (false, true); }
    APVTS& state;
    OwnedArray<Component> owned;
    StringArray ids;
    template <class T> T* own (T* c)    { owned.add (c);  return c; }

    Group& group (Component& parent, const String& title)
    {
        auto* g = own (new Group (title));
        g->setInterceptsMouseClicks (false, true);
        parent.addAndMakeVisible (g);
        return *g;
    }
    Knob& knob (Component& parent, const String& id, const String& label, const String& tip = {})
    {
        auto* k = own (new Knob (state, id, label));
        if (tip.isNotEmpty()) k->setTooltip (tip);
        tagParam (*k, id);
        parent.addAndMakeVisible (k);  ids.add (id);
        return *k;
    }
    Choice& choice (Component& parent, const String& id, const String& label)
    {
        auto* c = own (new Choice (state, id, label));
        tagParam (*c, id);
        parent.addAndMakeVisible (c);  ids.add (id);
        return *c;
    }
    ParamButton& button (Component& parent, const String& id, const String& off, const String& on = {})
    {
        auto* b = own (new ParamButton (state, id, off, on));
        tagParam (*b, id);
        parent.addAndMakeVisible (b);  ids.add (id);
        return *b;
    }
    Title& title (Component& parent, const String& text, float size = 12.0f)
    {
        auto* t = own (new Title (text, size));
        parent.addAndMakeVisible (t);
        return *t;
    }
    // a control of another kind that is tied to a parameter: the sheet owns it and remembers the parameter
    template <class T> T& tied (Component& parent, T* control, const String& id)
    {
        own (control);
        tagParam (*control, id);
        parent.addAndMakeVisible (control);
        ids.add (id);
        return *control;
    }
    // the control on this sheet (or on a sheet inside it) that holds a parameter and is showing, or null
    Component* shownControlFor (const String& id) const      { return findShown (*this, id); }
    virtual void tick() {}
private:
    static Component* findShown (const Component& in, const String& id)
    {
        for (auto* c : in.getChildren())
        {
            if (! c->isVisible()) continue;
            if (taggedParam (*c) == id) return c;
            if (auto* deeper = findShown (*c, id)) return deeper;
        }
        return nullptr;
    }
};

class ArcKnob;
class ArcFader;

// a page: a sheet of Magpipes' own controls, with the processor at hand for what it draws. Its knobs and faders show the
// modulation that moves them, and take a modulator dropped on them (StarKnob.h).
class Page : public Sheet
{
public:
    explicit Page (StarProcessor& p) : Sheet (p.apvts), proc (p)  {}
    StarProcessor& proc;
    ArcKnob& knob (Component& parent, const String& id, const String& label, const String& tip = {});
    ArcFader& fader (Component& parent, const String& id, const String& label, bool vertical = true);
};

// ---- a colour for each kind of modulation source: the tabs, the cards and the curves use it ----------------------------------------
namespace hue
{
    inline Colour envelope()                               { return Colour (0xff4db8ff); }
    inline Colour lfo()                                    { return Colour (0xff3dffb0); }
    inline Colour exciter()                                { return Colour (0xff7de3ff); }
    inline Colour performer()                              { return Colour (0xffffb347); }
    inline Colour tracker()                                { return Colour (0xffffe066); }
    inline Colour random()                                 { return Colour (0xffff6f91); }
    inline Colour macro()                                  { return Colour (0xffb08cff); }
    inline Colour keys()                                   { return Colour (0xfff2f5f8); }      // bend, wheel, pressure, velocity, key, breath
    inline Colour plain()                                  { return Colour (0xffc9d3dc); }      // a tab that is no source (voices, routing, matrix)
    // a modulator's colour, from its kind (modTypeNames() order)
    inline Colour ofModType (int type)                     { return type == mtEnv ? envelope() : type == mtExciter ? exciter() : lfo(); }
}
// a modulator's kind, short, as its tab names it: "Env", "Exc", "LFO", "Rnd", "Sw"
inline String shortModType (int type)
{
    static const char* n[] = { "Env", "Exc", "LFO", "Rnd", "Sw" };
    return n[jlimit (0, numModTypes - 1, type)];
}

// a menu that is a parameter, with no caption: the box fills its bounds
class ParamMenu final : public ComboBox
{
public:
    ParamMenu (APVTS& s, const String& paramId)
    {
        if (auto* c = dynamic_cast<AudioParameterChoice*> (s.getParameter (paramId)))
        {
            addItemList (c->choices, 1);
            attachment = std::make_unique<ParameterAttachment> (*c, [this] (float v) { setSelectedItemIndex (roundToInt (v), dontSendNotification); });
            attachment->sendInitialUpdate();
        }
        onChange = [this] { if (attachment != nullptr) attachment->setValueAsCompleteGesture ((float) getSelectedItemIndex()); };
    }
private:
    std::unique_ptr<ParameterAttachment> attachment;
};

// a mode chosen with arrows: the previous and next arrows at its ends, the mode's name between them, and a click on the name for
// the whole list. It suits a whole-number or choice parameter whose meaning depends on something else (an insert's modes are
// those of its type). It is a slider underneath, so MAP finds its parameter as it finds any slider's; it is not dragged.
class ModeStepper final : public Slider
{
public:
    ModeStepper (APVTS& s, const String& paramId) : prm (dynamic_cast<RangedAudioParameter*> (s.getParameter (paramId)))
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
    std::function<int()> count;                            // how many modes there are now (when not set: the parameter's whole range)
    std::function<String (int)> nameOf;                    // a mode's name (when not set: the parameter's own text)
    int index() const                                      { return roundToInt (getValue()); }
    int modes() const
    {
        if (count) return jmax (1, count());
        return jmax (1, roundToInt (getMaximum() - getMinimum()) + 1);
    }
    String shownName() const                               { return nameOf ? nameOf (index()) : (prm != nullptr ? prm->getCurrentValueAsText() : String()); }
    // a step back or on, round the list (an arrow clicked)
    void step (int by)
    {
        const int n = modes();
        if (n > 1) choose (((index() + by) % n + n) % n);
    }
    void choose (int mode)                                 { if (attachment != nullptr) attachment->setValueAsCompleteGesture ((float) jlimit (0, modes() - 1, mode)); }
    // draws again when what it shows has changed (the count follows another parameter)
    void refresh()                                         { const auto t = shownName() + "/" + String (modes());  if (t != seen) { seen = t;  repaint(); } }
    // the value set from outside (MAP finding its parameter): it goes to the parameter
    void valueChanged() override                           { if (attachment != nullptr) attachment->setValueAsCompleteGesture ((float) getValue()); }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        const bool many = modes() > 1, hot = isMouseOver (true) && many;
        g.setColour (Colour (0xff050407));
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (pal.accent.withAlpha (hot ? 0.85f : 0.32f));
        g.drawRoundedRectangle (r, 5.0f, hot ? 1.3f : 1.0f);
        auto in = getLocalBounds();
        const int aw = arrowWidth();
        const auto left = in.removeFromLeft (aw).toFloat(), right = in.removeFromRight (aw).toFloat();
        if (many)
        {
            const auto chevron = [&g] (Rectangle<float> a, float dir)
            {
                const auto c = a.getCentre();
                Path p;
                p.startNewSubPath (c.x + 1.8f * dir, c.y - 3.2f);  p.lineTo (c.x - 1.8f * dir, c.y);  p.lineTo (c.x + 1.8f * dir, c.y + 3.2f);
                g.strokePath (p, PathStrokeType (1.4f, PathStrokeType::curved, PathStrokeType::rounded));
            };
            g.setColour (pal.line.withAlpha (0.8f));
            chevron (left, 1.0f);
            chevron (right, -1.0f);
        }
        g.setColour (many ? pal.line : pal.label.withMultipliedAlpha (0.5f));
        g.setFont (spaced (jmin (10.5f, (float) getHeight() * 0.56f), 0.05f));
        g.drawFittedText (shownName(), in, Justification::centred, 1, 0.65f);
    }
    void mouseEnter (const MouseEvent&) override           { repaint(); }
    void mouseExit (const MouseEvent&) override            { repaint(); }
    void mouseDown (const MouseEvent&) override            {}
    void mouseDrag (const MouseEvent&) override            {}
    void mouseDoubleClick (const MouseEvent&) override     {}
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails&) override {}
    void mouseUp (const MouseEvent& e) override
    {
        if (! e.mouseWasClicked() || modes() <= 1 || ! isEnabled()) return;
        if (e.x < arrowWidth()) step (-1);
        else if (e.x >= getWidth() - arrowWidth()) step (1);
        else
        {
            PopupMenu m;
            for (int i = 0; i < modes(); ++i) m.addItem (i + 1, nameOf ? nameOf (i) : String (i), true, i == index());
            SafePointer<ModeStepper> safe (this);
            m.showMenuAsync (PopupMenu::Options().withTargetComponent (this), [safe] (int r) { if (safe != nullptr && r > 0) safe->choose (r - 1); });
        }
    }
private:
    int arrowWidth() const                                 { return jlimit (8, 14, getWidth() / 5); }
    RangedAudioParameter* prm = nullptr;
    std::unique_ptr<ParameterAttachment> attachment;
    String seen;
};

// a phosphor trace with its glow
inline void trace (Graphics& g, const Path& p, Colour c, float thickness, float alpha = 1.0f)   { sleek::glowStroke (g, p, c, thickness, alpha); }

// a few lines of plain words on the window: what a part does, or what to do next
class Note final : public Component
{
public:
    explicit Note (const String& t = {}, float size = 11.5f, Justification j = Justification::topLeft) : text (t), height (size), just (j)   { setInterceptsMouseClicks (false, false); }
    void setText (const String& t)                         { if (t != text) { text = t;  repaint(); } }
    void paint (Graphics& g) override
    {
        g.setColour (palOf (*this).label.withMultipliedAlpha (0.75f));
        g.setFont (thin (height));
        g.drawFittedText (text, getLocalBounds(), just, jmax (1, (int) ((float) getHeight() / (height + 2.0f))), 0.85f);
    }
private:
    String text;  float height;  Justification just;
};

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
inline Path envelopePath (Rectangle<float> r, float delay, float attack, float hold, float decay, float sustain, float release, float curve)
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
inline float lfoShapeAt (int shape, float u)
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
// The steps are drawn; they are not parameters. For MAP the display stands for the pattern it shows: a modulator can be dropped
// on it, and with the MAP panel open a click picks the pattern and draws nothing (the panel could not put a drawn step back).
class StepEditor final : public Component
{
public:
    StepEditor (StarProcessor& p, int performer) : proc (p), perf (performer)   { skweepy::ui::setMapParam (*this, pid::perf (perf, "pattern")); }
    ~StepEditor() override                                 { letGo(); }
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
        g.drawText ("PATTERN " + String (pattern() + 1) + String::fromUTF8 ("   \xc2\xb7   ") + (proc.modMap.isPicking() ? "MAP IS OPEN: A CLICK PICKS THE PATTERN" : "DRAG TO DRAW, RIGHT-CLICK FOR A RAMP"),
                    r.reduced (14.0f, 6.0f).removeFromTop (13.0f), Justification::centredRight);
        sleek::screenEdge (g, r, 10.0f, pal.accent);
    }
    void mouseDown (const MouseEvent& e) override
    {
        if (proc.modMap.isPicking())                       // MAP is open: the click takes hold of the pattern, and nothing is drawn
        {
            letGo();
            held = proc.apvts.getParameter (pid::perf (perf, "pattern"));
            if (held != nullptr) held->beginChangeGesture();
            return;
        }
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
        if (held != nullptr || e.mods.isPopupMenu()) return;
        auto inner = barArea();
        setStep (stepAt (e.position.x), (inner.getBottom() - e.position.y) / inner.getHeight());
    }
    void mouseUp (const MouseEvent&) override              { letGo(); }
private:
    void letGo()                                           { if (held != nullptr) held->endChangeGesture();  held = nullptr; }
    Rectangle<float> barArea() const                     { return getLocalBounds().toFloat().reduced (12.0f, 10.0f).withTrimmedTop (14.0f); }
    int stepAt (float x) const
    {
        auto inner = barArea();
        return jlimit (0, perfSteps - 1, (int) ((x - inner.getX()) / (inner.getWidth() / (float) perfSteps)));
    }
    StarProcessor& proc;
    int perf;
    RangedAudioParameter* held = nullptr;                  // the pattern, held for MAP while the mouse is down
};

// ---- a tracker's curve: five points, the output for an input of 0, 25, 50, 75 and 100 % -------------------------------------------------
class TrackPic final : public Component
{
public:
    TrackPic (APVTS& s, int tracker) : state (s), k (tracker)  { setInterceptsMouseClicks (false, false); }
    bool lit = false;                                      // the tracker whose tab is chosen
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        auto r = getLocalBounds().toFloat();
        drawScreen (g, pal, r, 8.0f);
        auto inner = r.reduced (12.0f, 10.0f);
        g.setColour (pal.displayGrid);
        for (int j = 0; j < trackPoints; ++j)
        {
            const float x = inner.getX() + inner.getWidth() * (float) j / (float) (trackPoints - 1);
            g.drawVerticalLine (roundToInt (x), inner.getY(), inner.getBottom());
        }
        g.drawHorizontalLine (roundToInt (inner.getBottom()), inner.getX(), inner.getRight());
        Path p;
        std::array<Point<float>, trackPoints> at;
        for (int j = 0; j < trackPoints; ++j)
        {
            const float v = real (state, pid::track (k, ("p" + String (j + 1)).toRawUTF8()));
            at[(size_t) j] = { inner.getX() + inner.getWidth() * (float) j / (float) (trackPoints - 1), inner.getBottom() - v * inner.getHeight() };
            if (j == 0) p.startNewSubPath (at[0]); else p.lineTo (at[(size_t) j]);
        }
        trace (g, p, pal.line, 1.6f, lit ? 1.0f : 0.7f);
        g.setColour (lit ? runningLight() : pal.line);
        for (const auto& q : at) g.fillEllipse (q.x - 3.0f, q.y - 3.0f, 6.0f, 6.0f);
        sleek::screenEdge (g, r, 8.0f, lit ? runningLight() : pal.accent);
    }
private:
    APVTS& state;
    int k;
};

// ---- the small pictures ----------------------------------------------------------------------------------------------------------------
// a small picture that does something when clicked
class Clicky : public Component, public SettableTooltipClient
{
public:
    std::function<void()> onClick;
    Clicky()                                               { setMouseCursor (MouseCursor::PointingHandCursor); }
    void mouseUp (const MouseEvent& e) override            { if (e.mouseWasClicked() && onClick) onClick(); }
};

// an oscillator's wave as it is now (its table, at its position), as a path across r; empty when there is no table
inline Path oscWavePath (StarProcessor& proc, int k, Rectangle<float> r, float height = 0.42f)
{
    Path p;
    const auto* t = proc.getDisplayTable (k);
    if (t == nullptr || t->empty()) return p;
    const int frame = jlimit (0, t->numFrames - 1, roundToInt (real (proc.apvts, pid::osc (k, "pos")) * (float) (t->numFrames - 1)));
    const float* d = t->data (frame, 3);
    const int n = wt::mipSize (3);
    for (int i = 0; i <= n; ++i)
    {
        const float x = r.getX() + r.getWidth() * (float) i / (float) n, y = r.getCentreY() - r.getHeight() * height * jlimit (-1.2f, 1.2f, d[i % n]);
        if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
    return p;
}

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

} // namespace skweepy::star::gui

#include "StarKnob.h"                                      // the knobs with arcs, which a page makes
