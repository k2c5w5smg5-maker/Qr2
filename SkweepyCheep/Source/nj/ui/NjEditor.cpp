#include "NjEditor.h"

#include "../NjProcessor.h"
#include "../../ui/LoudnessPanel.h"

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
    }
    static constexpr int n = numOps;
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
};

// ---- an envelope, drawn and dragged --------------------------------------------------------------------------------------------------
class EnvView final : public Component, public SettableTooltipClient
{
public:
    explicit EnvView (NjProcessor& p) : proc (p)
    {
        setTooltip ("Drag a point: left and right for its time, up and down for its level. Drag the middle of a line up or down to curve it. "
                    "The ring marks the sustain point; the dashed line, the loop.");
    }
    void setEnv (int e)                                    { env = e;  repaint(); }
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
        g.drawText (String (totalMs() >= 1000.0f ? String (totalMs() / 1000.0f, 2) + " s" : String (roundToInt (totalMs())) + " ms"), area.removeFromBottom (14).toNearestInt(), Justification::bottomRight);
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
};

// ---- the morph pad ---------------------------------------------------------------------------------------------------------------------
class MorphPad final : public Component, public SettableTooltipClient
{
public:
    explicit MorphPad (NjProcessor& p) : proc (p)
    {
        setTooltip ("Morph: store four sounds at the corners (the buttons), switch MORPH on, then drag here to move between them.");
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
        dx = std::make_unique<Drag> (proc.apvts, "morph_x");  dy = std::make_unique<Drag> (proc.apvts, "morph_y");
        mouseDrag (e);
    }
    void mouseDrag (const MouseEvent& e) override
    {
        const auto a = getLocalBounds().toFloat().reduced (18.0f);
        if (dx) dx->set (jlimit (0.0f, 1.0f, (e.position.x - a.getX()) / a.getWidth()));
        if (dy) dy->set (jlimit (0.0f, 1.0f, (e.position.y - a.getY()) / a.getHeight()));
        repaint();
    }
    void mouseUp (const MouseEvent&) override               { dx.reset();  dy.reset(); }
private:
    NjProcessor& proc;
    std::unique_ptr<Drag> dx, dy;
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
          matrix (p), envView (p), morph (p), keys (p.keyboard, MidiKeyboardComponent::horizontalKeyboard),
          loudness (*this, p.loudness, palOf (ed).accent.brighter (0.4f))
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
                              (Component*) &voices, (Component*) &outBar, (Component*) &message, (Component*) &pages, (Component*) &keys, (Component*) &loudness })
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
        for (int i = 0; i < 8; ++i) { auto& k = add (easy, std::make_unique<Knob> (st, easyIds[i], easyNames[i]));  k.setTooltip (easyTips[i]); }
        add (easy, std::make_unique<Knob> (st, "volume", "volume"));
        morphOn = std::make_unique<ParamButton> (st, "morph_on", "MORPH OFF", "MORPH ON");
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

        // ---- MATRIX ----
        matrixPage.push_back (&matrix);
        addChildComponent (matrix);
        algoButton.setButtonText ("ALGORITHMS");
        algoButton.setTooltip ("Set the matrix to one of the DX7's 32 algorithms (operators A-F)");
        algoButton.onClick = [this] { algoMenu(); };
        clearMatrix.setButtonText ("CLEAR");
        clearMatrix.setTooltip ("Every square to zero");
        clearMatrix.onClick = [this] { for (int a = 0; a < numOps; ++a) for (int b = 0; b < numOps; ++b) setParamValue (proc.apvts, matrixId (a, b), 0.0f);  matrix.repaint(); };
        for (int k = 0; k < numOps; ++k)
        {
            auto b = std::make_unique<ParamButton> (st, opPrefix (k) + "_on", opName (k), opName (k));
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
                set.push_back (own (std::make_unique<Choice> (st, p + "_wave", "wave")));
                for (auto [id, name, tip] : { std::tuple { "_ratio", "ratio", "The frequency as a multiple of the note's" }, { "_cents", "fine", "Fine tuning, cents" },
                                              { "_offset", "offset", "Hertz added: beats against the others" }, { "_hz", "fixed hz", "Its frequency when FIXED is on" },
                                              { "_out", "output", "What it sends to the output" }, { "_pan", "pan", "Where it sits, left to right" },
                                              { "_vel", "velocity", "How much playing harder makes it louder" }, { "_rate", "rate scale", "Higher notes, faster envelope" },
                                              { "_ksl", "key low", "Louder (+) or softer (-) below the break key" }, { "_ksr", "key high", "Louder (+) or softer (-) above the break key" },
                                              { "_kbreak", "break key", "The key the key scaling turns around" } })
                {
                    auto knob = std::make_unique<Knob> (st, p + id, name);
                    knob->setTooltip (tip);
                    set.push_back (own (std::move (knob)));
                }
                auto fixed = std::make_unique<ParamButton> (st, p + "_fixed", "RATIO", "FIXED HZ");
                fixed->setTooltip ("Ratio: follows the keys. Fixed: always the same pitch (drums, formants)");
                set.push_back (own (std::move (fixed)));
            }
            else if (k == opX)
            {
                for (auto [id, name, tip] : { std::tuple { "x_drive", "drive", "How hard X saturates what goes into it" }, { "x_asym", "asymmetry", "Lopsided: even harmonics" },
                                              { "x_noise", "noise", "Noise mixed in" }, { "x_ncut", "noise tone", "The noise filter's frequency" },
                                              { "x_nres", "noise peak", "The noise filter's resonance" }, { "x_out", "output", "What X sends to the output" }, { "x_pan", "pan", "Where X sits" } })
                {
                    auto knob = std::make_unique<Knob> (st, id, name);
                    knob->setTooltip (tip);
                    set.push_back (own (std::move (knob)));
                }
            }
            else
            {
                set.push_back (own (std::make_unique<Choice> (st, "z_type1", "filter 1")));
                set.push_back (own (std::make_unique<Choice> (st, "z_type2", "filter 2")));
                set.push_back (own (std::make_unique<Choice> (st, "z_route", "routing")));
                for (auto [id, name, tip] : { std::tuple { "z_cut1", "cutoff 1", "Filter 1's frequency" }, { "z_res1", "peak 1", "Filter 1's resonance" },
                                              { "z_cut2", "cutoff 2", "Filter 2's frequency" }, { "z_res2", "peak 2", "Filter 2's resonance" },
                                              { "z_key", "key track", "The cutoffs follow the keys" }, { "z_env", "envelope", "Z's own envelope moves the cutoffs, in octaves" },
                                              { "z_out", "output", "What Z sends to the output" }, { "z_pan", "pan", "Where Z sits" } })
                {
                    auto knob = std::make_unique<Knob> (st, id, name);
                    knob->setTooltip (tip);
                    set.push_back (own (std::move (knob)));
                }
            }
            auto on = std::make_unique<ParamButton> (st, p + "_on", "OFF", "ON");
            on->setTooltip ("Switches this operator on and off");
            set.push_back (own (std::move (on)));
        }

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
            for (auto [id, name, tip] : { std::tuple { "_points", "points", "How many points: 2 to 8" }, { "_sus", "sustain at", "The point it holds while the key is down" },
                                          { "_loop", "loop from", "Off, or the point it loops back to while held" } })
            {
                auto knob = std::make_unique<Knob> (st, p + id, name);
                knob->setTooltip (tip);
                set.push_back (own (std::move (knob)));
            }
            if (e == envPitch) set.push_back (own (std::make_unique<Knob> (st, "ep_range", "range")));
        }

        // ---- MOD ----
        for (int l = 0; l < numLfos; ++l)
        {
            const String p = "lfo" + String (l + 1);
            modPage.push_back (own (std::make_unique<Choice> (st, p + "_wave", "LFO " + String (l + 1))));
            modPage.push_back (own (std::make_unique<Knob> (st, p + "_rate", "rate")));
            modPage.push_back (own (std::make_unique<ParamButton> (st, p + "_sync", "FREE", "SYNC")));
            modPage.push_back (own (std::make_unique<Choice> (st, p + "_div", "sync rate")));
            modPage.push_back (own (std::make_unique<Knob> (st, p + "_delay", "delay")));
            modPage.push_back (own (std::make_unique<Knob> (st, p + "_fade", "fade in")));
            modPage.push_back (own (std::make_unique<ParamButton> (st, p + "_retrig", "FREE RUN", "RETRIG")));
        }
        for (int m = 0; m < numModSlots; ++m)
        {
            const String p = "mod" + String (m + 1);
            modPage.push_back (own (std::make_unique<Choice> (st, p + "_src", String (m + 1))));
            modPage.push_back (own (std::make_unique<Choice> (st, p + "_dst", "")));
            auto amt = std::make_unique<LineSlider> (st, p + "_amt", "amount");
            amt->labelWidth = 0;
            modPage.push_back (own (std::move (amt)));
        }

        // ---- ARP ----
        arpPage.push_back (own (std::make_unique<ParamButton> (st, "arp_on", "ARP OFF", "ARP ON")));
        arpPage.push_back (own (std::make_unique<ParamButton> (st, "arp_latch", "LATCH OFF", "LATCH ON")));
        arpPage.push_back (own (std::make_unique<Choice> (st, "arp_mode", "mode")));
        arpPage.push_back (own (std::make_unique<Choice> (st, "arp_div", "rate")));
        for (auto [id, name] : { std::pair { "arp_oct", "octaves" }, { "arp_steps", "steps" }, { "arp_gate", "gate" }, { "arp_swing", "swing" } })
            arpPage.push_back (own (std::make_unique<Knob> (st, id, name)));
        for (int i = 0; i < arpSteps; ++i)
        {
            const String p = "arp_s" + String (i + 1);
            auto& col = steps[(size_t) i];
            col.on = own (std::make_unique<ParamButton> (st, p + "_on", String (i + 1), String (i + 1)));
            col.vel = own (std::make_unique<LineSlider> (st, p + "_vel", "", true));
            col.tr = own (std::make_unique<Knob> (st, p + "_tr", ""));
            col.tie = own (std::make_unique<ParamButton> (st, p + "_tie", "-", "TIE"));
            for (Component* c : std::initializer_list<Component*> { col.on, col.vel, col.tr, col.tie }) arpPage.push_back (c);
        }

        // ---- EFFECTS ----
        fxPage.push_back (own (std::make_unique<ParamButton> (st, "fx_on", "EFFECTS OFF", "EFFECTS ON")));
        for (int f = 0; f < numFx; ++f)
        {
            auto& s = fx[(size_t) f];
            s.type = std::make_unique<TextButton> ("Empty");
            s.type->setTooltip ("What this effect slot holds: click for all of Lyrebird's effects and defects");
            s.type->onClick = [this, f] { fxTypeMenu (f); };
            addChildComponent (*s.type);
            fxPage.push_back (s.type.get());
            s.on = own (std::make_unique<ParamButton> (st, "fx" + String (f + 1) + "_on", "OFF", "ON"));
            s.mix = own (std::make_unique<Knob> (st, "fx" + String (f + 1) + "_mix", "mix"));
            fxPage.push_back (s.on);  fxPage.push_back (s.mix);
            for (int k = 0; k < lyre::numKnobs; ++k)
            {
                auto knob = std::make_unique<Knob> (st, fxKnobId (f, k), "");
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
        voicePage.push_back (own (std::make_unique<Choice> (st, "vmode", "voice mode")));
        for (auto [id, name, tip] : { std::tuple { "poly", "polyphony", "How many notes at once" }, { "unison", "unison", "Voices per note" },
                                      { "uni_detune", "detune", "How far the unison voices spread in pitch" }, { "uni_spread", "width", "How far they spread left and right" },
                                      { "glide", "glide", "Slides from one note to the next" }, { "drift", "drift", "A slow analog wander in pitch" },
                                      { "bend", "bend range", "Semitones for the pitch wheel" }, { "tune", "tune", "Fine tuning, cents" },
                                      { "transpose", "transpose", "Semitones" }, { "velcurve", "vel curve", "Softer or harder response to velocity" },
                                      { "volume", "volume", "Output level" } })
        {
            auto knob = std::make_unique<Knob> (st, id, name);
            knob->setTooltip (tip);
            voicePage.push_back (own (std::move (knob)));
        }

        showPage (jlimit (0, pageNames().size() - 1, (int) proc.apvts.state.getProperty ("page", 0)));
        selectOp (jlimit (0, numOps - 1, (int) proc.apvts.state.getProperty ("op", 0)));
        selectEnv (0);
        tick();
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
    void selectOp (int k)                                  { op = k;  opTabs.choose (k);  showPageKeepSelections(); }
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
        }
        if (page == 6) refreshFx (false);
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
                g.drawText ("EFFECT " + String (f + 1), fxRows[(size_t) f].reduced (14, 6).withHeight (14), Justification::centredLeft);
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
        loudness.setBounds (x, 16, voices.getX() - 8 - x, 28);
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
            const int kw = r.getWidth() / 4, kh = 120;
            for (int i = 0; i < 9; ++i)
            {
                auto cell = i < 8 ? Rectangle<int> (r.getX() + (i % 4) * kw, r.getY() + (i / 4) * kh, kw, kh) : Rectangle<int> (r.getX(), r.getY() + 2 * kh + 10, kw, kh);
                easy[(size_t) i]->setBounds (cell.reduced (14, 6));
            }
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
                const int kh = jmin (130, side.getHeight() / 4);        // the same size for every knob
                for (auto* c : envSets[(size_t) e]) c->setBounds (s.removeFromTop (kh).reduced (10, 4));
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
            r.removeFromTop (30);
            stepArea = r;
            const int cw = r.getWidth() / arpSteps;
            for (int i = 0; i < arpSteps; ++i)
            {
                auto col = Rectangle<int> (r.getX() + i * cw, r.getY(), cw, r.getHeight()).reduced (4, 0);
                steps[(size_t) i].on->setBounds (col.removeFromTop (30));
                col.removeFromTop (6);
                steps[(size_t) i].tie->setBounds (col.removeFromBottom (26));
                col.removeFromBottom (4);
                steps[(size_t) i].tr->setBounds (col.removeFromBottom (56));
                steps[(size_t) i].vel->setBounds (col.reduced (cw / 4 - 2, 2));
            }
        }
        // EFFECTS
        {
            auto r = body.reduced (20, 18);
            fxPage[0]->setBounds (r.removeFromTop (34).removeFromLeft (160));
            r.removeFromTop (10);
            const int rh = r.getHeight() / numFx;
            for (int f = 0; f < numFx; ++f)
            {
                auto row = Rectangle<int> (r.getX(), r.getY() + f * rh, r.getWidth(), rh).reduced (0, 4);
                fxRows[(size_t) f] = row;
                auto in = row.reduced (14, 8).withTrimmedTop (14);
                auto& s = fx[(size_t) f];
                s.type->setBounds (in.removeFromLeft (220).withSizeKeepingCentre (220, 32));
                in.removeFromLeft (10);
                s.on->setBounds (in.removeFromLeft (64).withSizeKeepingCentre (64, 30));
                in.removeFromLeft (10);
                s.mix->setBounds (in.removeFromLeft (90));
                in.removeFromLeft (10);
                const int kw = in.getWidth() / lyre::numKnobs;
                for (int k = 0; k < lyre::numKnobs; ++k) s.knob[(size_t) k]->setBounds (in.removeFromLeft (kw).reduced (6, 0));
            }
        }
        // VOICE
        {
            auto r = body.reduced (20, 18).withTrimmedTop (10);
            voicePage[0]->setBounds (r.removeFromTop (54).removeFromLeft (220));
            r.removeFromTop (16);
            const int kw = r.getWidth() / 6, kh = jmin (130, r.getHeight() / 2);
            for (size_t i = 1; i < voicePage.size(); ++i)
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
            for (auto& [id, value] : v) setParamValue (proc.apvts, id, value);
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
                if (res.failed()) AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Nightjar", res.getErrorMessage());
            }
        }), true);
    }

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
    Rectangle<int> body, easyArea, morphArea, opInfo, lfoArea, slotArea, stepArea;
    std::unique_ptr<FileChooser> chooser;
    String lastMessage;
    int page = 0, op = 0, env = 0, shownStep = -1;
    int64 randomCount = 0;
    skweepy::ui::LoudnessButton loudness;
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
void NjEditor::timerCallback()                         { content->tick(); }
void NjEditor::changeListenerCallback (ChangeBroadcaster*)   { content->tick();  content->repaint(); }

} // namespace skweepy::nj
