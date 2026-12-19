// Magpipes: the navigation strip of the frame. Twenty tabs in one row under the top row: the voices, the routing, the amp
// envelope and the eight modulators, the three performers, the four trackers, the two per-note random values and the matrix.
// A click on a tab shows that part in the lower editor (StarEditorHost.h).
// Each tab has a small live picture of its part on top and its name under it, both in the colour of its kind (hue:: in
// StarUiBase.h). A modulator's tab is named for its kind: "Env 3", "LFO 5", "Rnd 6", "Sw 7", "Exc 2". The modulator tabs come in
// three groups of three (the amp envelope with Mod 1 and 2, Mod 3 to 5, Mod 6 to 8); the group the lower editor shows is lit.
// A tab that is a modulation source carries a handle (a small ring with a dot) at its top left: drag the tab onto a knob to give
// the knob an arc (StarKnob.h), or click the handle to arm the source and then click knobs. A source that reaches nothing yet
// shows the handle large, in place of its picture. The Random tab has two handles, Random 1 at the left and Random 2 at the right.
#pragma once

#include "StarUiBase.h"

namespace skweepy::star::gui
{

// one tab: a picture, a caption, and a line under it when its part is shown. It is not a parameter.
class NavTab final : public Component, public SettableTooltipClient
{
public:
    explicit NavTab (const String& nameOnIt) : name (nameOnIt), caption (nameOnIt)   { setMouseCursor (MouseCursor::PointingHandCursor); }
    const String name;                                     // what the tab stands for ("Mod 3"); the caption says what it is now ("LFO 3")
    std::function<void()> onClick;
    // the modulation source the tab is (matrix numbering), and a second one at its right (Random 2); 0: none
    int source = 0, source2 = 0;
    std::function<void (int)> onArm;                       // a handle was clicked: arm that source (again: put it down)
    // what the strip tells the tab each frame: does its source reach anything, which source is armed
    void setReach (bool reachesSomething, int armedNow)
    {
        if (reachesSomething != reaches || armedNow != armed) { reaches = reachesSomething;  armed = armedNow;  repaint(); }
    }
    bool showsBigHandle() const                            { return source > 0 && source2 == 0 && ! reaches && ! alwaysUsed; }
    bool alwaysUsed = false;                               // the amp envelope: it shapes every note, routed or not
    // where each handle is (which: 0 the first source, 1 the second). A source that reaches nothing also shows the handle large in
    // place of its picture; that one is only a sign, the small one is what a click arms.
    Rectangle<float> handleArea (int which) const
    {
        return which == 0 ? Rectangle<float> (3.0f, 3.0f, 11.0f, 11.0f) : Rectangle<float> ((float) getWidth() - 14.0f, 3.0f, 11.0f, 11.0f);
    }
    // the source a point is on: a handle's own, else the tab's (0: none)
    int sourceAt (Point<float> at, bool* onHandle = nullptr) const
    {
        const auto hit = [&] (int which) { return handleArea (which).expanded (3.0f).contains (at); };
        const int s = source2 > 0 && hit (1) ? source2 : source;
        if (onHandle != nullptr) *onHandle = (source > 0 && hit (0)) || (source2 > 0 && hit (1));
        return s;
    }
    std::function<void (Graphics&, Rectangle<float>, Colour)> drawPicture;   // the small live picture
    void setCaption (const String& c)                      { if (c != caption) { caption = c;  repaint(); } }
    const String& getCaption() const                       { return caption; }
    void setColour (Colour c)                              { if (c != colour) { colour = c;  repaint(); } }
    Colour getColour() const                               { return colour; }
    void setShown (bool s)                                 { if (s != shown) { shown = s;  repaint(); } }
    bool isShown() const                                   { return shown; }
    Rectangle<float> pictureArea() const                   { return getLocalBounds().toFloat().reduced (8.0f, 0.0f).withY (9.0f).withHeight (25.0f); }
    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1.5f, 4.0f);
        const bool hot = isMouseOver();
        if (shown || hot)
        {
            g.setColour (shown ? colour.withAlpha (0.10f) : Colours::white.withAlpha (0.05f));
            g.fillRoundedRectangle (r, 7.0f);
        }
        if (drawPicture && ! showsBigHandle())
        {
            Graphics::ScopedSaveState keep (g);
            g.reduceClipRegion (pictureArea().expanded (2.0f).toNearestInt());
            drawPicture (g, pictureArea(), colour.withMultipliedAlpha (shown || hot ? 1.0f : 0.8f));
        }
        if (showsBigHandle()) drawHandle (g, pictureArea().withSizeKeepingCentre (20.0f, 20.0f), colour.withMultipliedAlpha (shown || hot ? 0.9f : 0.6f), false);
        if (source > 0)  drawHandle (g, handleArea (0), colour, armed == source);
        if (source2 > 0) drawHandle (g, handleArea (1), colour, armed == source2);
        g.setColour (shown ? colour.brighter (0.25f) : (hot ? colour.brighter (0.2f) : colour.withMultipliedAlpha (0.85f)));
        g.setFont (thin (13.0f));
        g.drawFittedText (caption, getLocalBounds().reduced (3, 0).withY (37).withHeight (17), Justification::centred, 1, 0.75f);
        if (shown)                                         // the line under the tab whose part is shown
        {
            g.setColour (colour);
            g.fillRoundedRectangle (r.getX() + 6.0f, r.getBottom() - 4.0f, r.getWidth() - 12.0f, 3.0f, 1.5f);
        }
    }
    void mouseEnter (const MouseEvent&) override           { repaint(); }
    void mouseExit (const MouseEvent&) override            { repaint(); }
    void mouseDown (const MouseEvent&) override            { dragging = false; }
    // dragged a little way: the tab's source goes with the pointer, to be dropped on a knob
    void mouseDrag (const MouseEvent& e) override
    {
        const int s = sourceAt (e.mouseDownPosition);
        if (dragging || s <= 0 || e.getDistanceFromDragStart() < 5) return;
        if (auto* box = DragAndDropContainer::findParentDragContainerFor (this))
        {
            dragging = true;
            box->startDragging (dragTextFor (s), this, ScaledImage (dragPicture (s)), false);
        }
    }
    void mouseUp (const MouseEvent& e) override
    {
        if (! e.mouseWasClicked() || dragging) return;
        bool onHandle = false;
        const int s = sourceAt (e.mouseDownPosition, &onHandle);
        if (onHandle && s > 0 && onArm) onArm (s);
        else if (onClick) onClick();
    }
private:
    // what goes with the pointer: the handle and the caption, in the tab's colour
    Image dragPicture (int s) const
    {
        Image im (Image::ARGB, 86, 24, true);
        Graphics g (im);
        g.setColour (Colour (0xe00a0f14));
        g.fillRoundedRectangle (0.5f, 0.5f, 85.0f, 23.0f, 11.5f);
        g.setColour (colour);
        g.drawRoundedRectangle (0.5f, 0.5f, 85.0f, 23.0f, 11.5f, 1.2f);
        drawHandle (g, { 5.0f, 5.0f, 14.0f, 14.0f }, colour, true);
        g.setFont (thin (12.5f));
        g.drawFittedText (s == source2 ? name.upToFirstOccurrenceOf (" ", false, false) + " 2" : caption, { 24, 0, 58, 24 }, Justification::centredLeft, 1, 0.7f);
        return im;
    }
    String caption;
    Colour colour { hue::plain() };
    bool shown = false, reaches = true, dragging = false;
    int armed = 0;
};

class NavStrip final : public Component
{
public:
    // the tabs, left to right
    enum { tabVoice = 0, tabRouting, tabAmpEnv, tabMod1, tabPerf1 = tabMod1 + numMod, tabTrack1 = tabPerf1 + numPerf, tabRandom = tabTrack1 + numTrack, tabMatrix, numTabs };
    // the amp envelope and the eight modulators: slot 0 is the amp envelope, slots 1 to 8 Mod 1 to 8; three slots make a group
    static bool isModTab (int tab)                         { return tab >= tabAmpEnv && tab < tabPerf1; }
    static int slotOf (int tab)                            { return tab - tabAmpEnv; }

    explicit NavStrip (StarProcessor& p) : proc (p)
    {
        const auto add = [this] (const String& name, const String& tip)
        {
            auto* t = tabs.add (new NavTab (name));
            const int index = tabs.size() - 1;
            t->setTooltip (tip);
            t->onClick = [this, index] { if (onPick) onPick (index); };
            addAndMakeVisible (t);
            return t;
        };
        add ("Voice", "Voices, unison, glide and the wind controller")->drawPicture = [this] (Graphics& g, Rectangle<float> r, Colour c) { drawVoices (g, r, c); };
        add ("Routing", "The signal flow, the feedback and the custom patch grid")->drawPicture = [this] (Graphics& g, Rectangle<float> r, Colour c) { drawRouting (g, r, c); };
        add ("Amp Env", "The amp envelope: every note's loudness over time")->drawPicture = [this] (Graphics& g, Rectangle<float> r, Colour c) { drawEnvelope (g, r, c, -1); };
        for (int k = 0; k < numMod; ++k)
            add ("Mod " + String (k + 1), "Modulator " + String (k + 1) + ": an envelope or an LFO (route it on the Matrix tab)")->drawPicture
                = [this, k] (Graphics& g, Rectangle<float> r, Colour c) { drawModulator (g, r, c, k); };
        for (int k = 0; k < numPerf; ++k)
            add ("Perf " + String (k + 1), "Performer " + String (k + 1) + ": sixteen steps you draw, twelve patterns")->drawPicture
                = [this, k] (Graphics& g, Rectangle<float> r, Colour c) { drawPerformer (g, r, c, k); };
        for (int k = 0; k < numTrack; ++k)
            add ("Track " + String (k + 1), "Tracker " + String (k + 1) + ": bends a source through a curve of five points")->drawPicture
                = [this, k] (Graphics& g, Rectangle<float> r, Colour c) { drawTracker (g, r, c, k); };
        add ("Random", "Random 1 and 2: a new value for every note")->drawPicture = [] (Graphics& g, Rectangle<float> r, Colour c) { drawRandom (g, r, c); };
        add ("Matrix", "The modulation matrix: what moves what, in thirty-two rows")->drawPicture = [this] (Graphics& g, Rectangle<float> r, Colour c) { drawMatrix (g, r, c); };
        jassert (tabs.size() == numTabs);
        tabs[tabAmpEnv]->setColour (hue::envelope());
        for (int k = 0; k < numPerf; ++k) tabs[tabPerf1 + k]->setColour (hue::performer());
        for (int k = 0; k < numTrack; ++k) { tabs[tabTrack1 + k]->setColour (hue::tracker());  tabs[tabTrack1 + k]->setCaption ("Trk " + String (k + 1)); }
        tabs[tabRandom]->setColour (hue::random());
        // the tabs that are modulation sources, and what each one's handle carries
        tabs[tabAmpEnv]->source = sAmpEnv;  tabs[tabAmpEnv]->alwaysUsed = true;
        for (int k = 0; k < numMod; ++k)   tabs[tabMod1 + k]->source = sMod1 + k;
        for (int k = 0; k < numPerf; ++k)  tabs[tabPerf1 + k]->source = sPerf1 + k;
        for (int k = 0; k < numTrack; ++k) tabs[tabTrack1 + k]->source = sTrack1 + k;
        tabs[tabRandom]->source = sRandom1;  tabs[tabRandom]->source2 = sRandom2;
        for (auto* t : tabs) t->onArm = [this] (int s) { if (onArm) onArm (s); };
        select (tabAmpEnv);
        tick();
    }
    std::function<void (int)> onPick;                      // a tab was clicked
    std::function<void (int)> onArm;                       // a tab's handle was clicked: the source to arm
    int count() const                                      { return tabs.size(); }
    String tabName (int i) const                           { return isPositiveAndBelow (i, tabs.size()) ? tabs[i]->name : String(); }
    String tabCaption (int i) const                        { return isPositiveAndBelow (i, tabs.size()) ? tabs[i]->getCaption() : String(); }
    Colour tabColour (int i) const                         { return isPositiveAndBelow (i, tabs.size()) ? tabs[i]->getColour() : Colour(); }
    int selected() const                                   { return shown; }
    NavTab* tab (int i) const                              { return tabs[i]; }
    void select (int i)
    {
        shown = jlimit (0, tabs.size() - 1, i);
        for (int t = 0; t < tabs.size(); ++t) tabs[t]->setShown (t == shown);
        repaint();
    }

    // the width of each tab, and where a wider gap parts two groups of tabs
    static int widthOf (int i)
    {
        return i == tabVoice ? 56 : i == tabRouting ? 60 : i < tabPerf1 ? 68 : i < tabTrack1 ? 60 : i < tabRandom ? 48 : i == tabRandom ? 52 : 56;
    }
    static bool gapBefore (int i)
    {
        return i == tabAmpEnv || i == tabMod1 + 2 || i == tabMod1 + 5 || i == tabPerf1 || i == tabTrack1 || i == tabRandom || i == tabMatrix;
    }
    static constexpr int groupGap = 8;

    // the captions and colours follow the modulators' kinds; the pictures move with what plays
    void tick()
    {
        for (int k = 0; k < numMod; ++k)
        {
            const int type = jlimit (0, numModTypes - 1, whole (proc.apvts, pid::mod (k, "type")));
            tabs[tabMod1 + k]->setCaption (shortModType (type) + " " + String (k + 1));
            tabs[tabMod1 + k]->setColour (hue::ofModType (type));
        }
        for (auto* t : tabs) t->repaint (t->pictureArea().expanded (3.0f).toNearestInt());      // small areas: cheap to draw each frame
        if (auto* h = findParentComponentOfClass<ArcHost>())                    // the handles: does each source reach anything, which is armed
            for (auto* t : tabs)
                if (t->source > 0) t->setReach (h->book.uses (t->source) || (t->source2 > 0 && h->book.uses (t->source2)), h->armedSource());
    }
    // the tab a source belongs to, or -1
    int tabOfSource (int s) const
    {
        for (int i = 0; i < tabs.size(); ++i) if (s > 0 && (tabs[i]->source == s || tabs[i]->source2 == s)) return i;
        return -1;
    }

    void paint (Graphics& g) override
    {
        sleek::card (g, getLocalBounds().toFloat(), 10.0f);
        if (isModTab (shown))                              // the group of three the lower editor shows
        {
            const int first = tabAmpEnv + slotOf (shown) / 3 * 3;
            const auto box = tabs[first]->getBounds().getUnion (tabs[first + 2]->getBounds()).toFloat().reduced (0.5f, 3.0f);
            g.setColour (Colours::white.withAlpha (0.045f));
            g.fillRoundedRectangle (box, 8.0f);
            g.setColour (Colours::white.withAlpha (0.12f));
            g.drawRoundedRectangle (box, 8.0f, 1.0f);
        }
        g.setColour (Colours::white.withAlpha (0.07f));
        for (int i = 1; i < tabs.size(); ++i)                                    // a hairline where one group of tabs ends
            if (gapBefore (i)) g.fillRect (tabs[i]->getX() - groupGap / 2, 14, 1, getHeight() - 28);
    }
    void resized() override
    {
        int x = 0;
        for (int i = 0; i < tabs.size(); ++i)
        {
            if (gapBefore (i)) x += groupGap;
            tabs[i]->setBounds (x, 0, widthOf (i), getHeight());
            x += widthOf (i);
        }
    }

private:
    // ---- the pictures -------------------------------------------------------------------------------------------------------------------
    // the voice mode: a chord of three lines, one line, or one line tied over
    void drawVoices (Graphics& g, Rectangle<float> r, Colour c) const
    {
        const int mode = jlimit (0, 2, whole (proc.apvts, "vmode"));
        const auto in = r.withSizeKeepingCentre (26.0f, 18.0f);
        g.setColour (c);
        if (mode == 0)
            for (int i = 0; i < 3; ++i) g.fillRoundedRectangle (in.getX() + (float) i * 3.0f, in.getY() + 2.0f + (float) i * 6.0f, 18.0f, 3.0f, 1.5f);
        else
        {
            g.fillRoundedRectangle (in.getX(), in.getCentreY() + 3.0f, in.getWidth(), 3.0f, 1.5f);
            if (mode == 2)
            {
                Path tie;
                tie.startNewSubPath (in.getX() + 2.0f, in.getCentreY());
                tie.quadraticTo (in.getCentreX(), in.getY() - 2.0f, in.getRight() - 2.0f, in.getCentreY());
                g.strokePath (tie, PathStrokeType (1.4f, PathStrokeType::curved, PathStrokeType::rounded));
            }
        }
        const int voices = proc.getStatus().voices;
        for (int i = 0; i < jmin (8, voices); ++i)                               // a lamp for each voice that sounds
        {
            g.setColour (runningLight());
            g.fillEllipse (r.getRight() - 5.0f, r.getBottom() - 4.0f - (float) i * 3.2f, 2.6f, 2.6f);
        }
    }
    // the signal flow: two boxes into one, or a little grid for the custom layout
    void drawRouting (Graphics& g, Rectangle<float> r, Colour c) const
    {
        const int route = whole (proc.apvts, "route");
        const auto in = r.withSizeKeepingCentre (34.0f, 20.0f);
        g.setColour (c);
        if (route == rCustom)
        {
            for (int y = 0; y < 3; ++y)
                for (int x = 0; x < 4; ++x)
                    g.fillRect (in.getX() + 4.0f + (float) x * 7.5f, in.getY() + 2.0f + (float) y * 6.5f, 3.5f, 3.5f);
            return;
        }
        const auto box = [&g] (float x, float y) { g.drawRoundedRectangle (x, y, 8.0f, 7.0f, 1.5f, 1.2f); };
        box (in.getX(), in.getY() + 1.0f);
        box (in.getX(), in.getBottom() - 8.0f);
        box (in.getRight() - 8.0f, in.getCentreY() - 3.5f);
        Path wire;
        wire.startNewSubPath (in.getX() + 8.0f, in.getY() + 4.5f);
        wire.lineTo (in.getRight() - 8.0f, in.getCentreY());
        wire.startNewSubPath (in.getX() + 8.0f, in.getBottom() - 4.5f);
        wire.lineTo (in.getRight() - 8.0f, in.getCentreY());
        g.strokePath (wire, PathStrokeType (1.1f));
        g.setFont (strong (8.0f));
        g.drawText (String (route + 1), in.withTrimmedLeft (12.0f).withWidth (10.0f).withTrimmedTop (12.0f), Justification::centred);
    }
    // an envelope's shape: the amp envelope (-1) or a modulator
    void drawEnvelope (Graphics& g, Rectangle<float> r, Colour c, int k) const
    {
        auto& s = proc.apvts;
        const auto v = [&] (const char* w) { return real (s, k < 0 ? pid::amp (w) : pid::mod (k, w)); };
        const bool ex = k >= 0 && whole (s, pid::mod (k, "type")) == mtExciter;
        const auto p = envelopePath (r.reduced (1.0f, 2.0f), k < 0 ? 0.0f : v ("delay"), v ("attack"), v ("hold"), v ("decay"), ex ? 0.0f : v ("sustain"), v ("release"), v ("curve"));
        Path fill (p);
        fill.lineTo (r.getRight(), r.getBottom() - 2.0f);
        fill.closeSubPath();
        g.setColour (c.withAlpha (0.18f));
        g.fillPath (fill);
        g.setColour (c);
        g.strokePath (p, PathStrokeType (1.4f, PathStrokeType::curved, PathStrokeType::rounded));
    }
    // a modulator: its envelope or two cycles of its wave, and a lamp at the right as high as it is now
    void drawModulator (Graphics& g, Rectangle<float> r, Colour c, int k) const
    {
        auto& s = proc.apvts;
        const int type = whole (s, pid::mod (k, "type"));
        if (type == mtEnv || type == mtExciter) drawEnvelope (g, r.withTrimmedRight (6.0f), c, k);
        else
        {
            const int shape = type == mtRandom ? (real (s, pid::mod (k, "smooth")) < 0.5f ? 5 : 6) : whole (s, pid::mod (k, "shape"));
            const int shape2 = whole (s, pid::mod (k, "shape2")), every = whole (s, pid::mod (k, "every"));
            const auto in = r.reduced (1.0f, 3.0f).withTrimmedRight (6.0f);
            Path p;
            for (int i = 0; i <= 60; ++i)
            {
                const float u = (float) i / 60.0f, at = u * 2.0f + real (s, pid::mod (k, "phase")), ph = std::fmod (at, 1.0f);
                float w = lfoShapeAt (shape, ph);
                if (type == mtSwitcher) { const float w2 = lfoShapeAt (shape2, ph);  w = every > 0 ? (((int) at & 1) == 0 ? w : w2) : w + (w2 - w) * real (s, pid::mod (k, "morph")); }
                const float x = in.getX() + u * in.getWidth(), y = in.getCentreY() - w * in.getHeight() * 0.5f;
                if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
            }
            Path fill (p);
            fill.lineTo (in.getRight(), in.getBottom());
            fill.lineTo (in.getX(), in.getBottom());
            fill.closeSubPath();
            g.setColour (c.withAlpha (0.16f));
            g.fillPath (fill);
            g.setColour (c);
            g.strokePath (p, PathStrokeType (1.3f, PathStrokeType::curved, PathStrokeType::rounded));
        }
        const auto st = proc.getStatus();
        const float now = jlimit (-1.0f, 1.0f, st.mod[(size_t) k]);
        const bool bip = type != mtEnv && type != mtExciter && whole (s, pid::mod (k, "bipolar")) != 0;
        const float y = bip ? r.getCentreY() - now * r.getHeight() * 0.45f : r.getBottom() - 2.0f - std::abs (now) * (r.getHeight() - 4.0f);
        g.setColour (Colours::white.withAlpha (0.12f));
        g.fillRect (r.getRight() - 2.5f, r.getY() + 1.0f, 1.0f, r.getHeight() - 2.0f);
        g.setColour (st.voices > 0 ? runningLight() : Colours::white.withAlpha (0.3f));
        g.fillEllipse (r.getRight() - 5.0f, y - 2.5f, 5.0f, 5.0f);
    }
    // a performer's pattern, the step it is on lit
    void drawPerformer (Graphics& g, Rectangle<float> r, Colour c, int k) const
    {
        const bool on = whole (proc.apvts, pid::perf (k, "on")) != 0;
        const auto st = proc.getStatus();
        const int pat = jlimit (0, perfPatterns - 1, st.pattern[(size_t) k]);
        const int n = jlimit (1, perfSteps, whole (proc.apvts, pid::perf (k, "steps")));
        const auto in = r.reduced (0.0f, 2.0f);
        const float w = in.getWidth() / (float) perfSteps;
        for (int i = 0; i < perfSteps; ++i)
        {
            const float v = jmax (0.08f, proc.getPerfValue (k, pat, i));
            const bool lit = on && i == st.step[(size_t) k];
            g.setColour ((lit ? Colours::white : c).withAlpha (i >= n ? 0.15f : on ? (lit ? 1.0f : 0.75f) : 0.35f));
            g.fillRect (in.getX() + (float) i * w + 0.5f, in.getBottom() - v * in.getHeight(), jmax (1.0f, w - 1.0f), v * in.getHeight());
        }
    }
    // a tracker's five points, joined
    void drawTracker (Graphics& g, Rectangle<float> r, Colour c, int k) const
    {
        const auto in = r.reduced (3.0f, 3.0f);
        Path p;
        for (int j = 0; j < trackPoints; ++j)
        {
            const float v = real (proc.apvts, pid::track (k, ("p" + String (j + 1)).toRawUTF8()));
            const Point<float> at (in.getX() + in.getWidth() * (float) j / (float) (trackPoints - 1), in.getBottom() - v * in.getHeight());
            if (j == 0) p.startNewSubPath (at); else p.lineTo (at);
            g.setColour (c);
            g.fillEllipse (Rectangle<float> (3.6f, 3.6f).withCentre (at));
        }
        g.strokePath (p, PathStrokeType (1.2f));
    }
    // two dice: one dot and two dots
    static void drawRandom (Graphics& g, Rectangle<float> r, Colour c)
    {
        for (int i = 0; i < 2; ++i)
        {
            const auto die = Rectangle<float> (15.0f, 15.0f).withCentre ({ r.getCentreX() + (i == 0 ? -9.5f : 9.5f), r.getCentreY() + (i == 0 ? 2.0f : -2.0f) });
            g.setColour (c.withAlpha (0.16f));
            g.fillRoundedRectangle (die, 3.5f);
            g.setColour (c);
            g.drawRoundedRectangle (die.reduced (0.5f), 3.5f, 1.1f);
            if (i == 0) g.fillEllipse (Rectangle<float> (3.4f, 3.4f).withCentre (die.getCentre()));
            else for (auto d : { Point<float> (-3.2f, -3.2f), Point<float> (3.2f, 3.2f) }) g.fillEllipse (Rectangle<float> (3.4f, 3.4f).withCentre (die.getCentre() + d));
        }
    }
    // the thirty-two rows of the matrix as dots, the rows in use lit
    void drawMatrix (Graphics& g, Rectangle<float> r, Colour c) const
    {
        const auto in = r.withSizeKeepingCentre (38.0f, 20.0f);
        for (int i = 0; i < numSlots; ++i)
        {
            const bool used = whole (proc.apvts, pid::slot (i, "src")) != 0 && whole (proc.apvts, pid::slot (i, "dst")) != 0 && std::abs (real (proc.apvts, pid::slot (i, "amt"))) > 1.0e-4f;
            const float x = in.getX() + (float) (i % 8) * 5.0f + 1.0f, y = in.getY() + (float) (i / 8) * 5.0f + 1.0f;
            g.setColour (used ? hue::lfo() : c.withAlpha (0.25f));
            g.fillEllipse (x, y, 3.2f, 3.2f);
        }
    }

    StarProcessor& proc;
    OwnedArray<NavTab> tabs;
    int shown = 0;
};

} // namespace skweepy::star::gui
