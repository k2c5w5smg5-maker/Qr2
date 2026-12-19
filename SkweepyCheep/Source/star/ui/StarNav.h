// Magpipes: the navigation strip of the frame. Twenty tabs in one row under the top row: the voices, the routing, the amp
// envelope and the eight modulators, the three performers, the four trackers, the two per-note random values and the matrix.
// A click on a tab shows that part in the lower editor (StarEditorHost.h).
// The tabs are plain here: a small word that says what the part is set to, its name, and a bar that moves with it.
#pragma once

#include "StarUiBase.h"

namespace skweepy::star::gui
{

// one tab: a word, a name, a small bar, and a line under it when its part is shown. It is not a parameter.
class NavTab final : public Component, public SettableTooltipClient
{
public:
    explicit NavTab (const String& nameOnIt) : name (nameOnIt)   { setMouseCursor (MouseCursor::PointingHandCursor); }
    const String name;
    std::function<void()> onClick;
    void setWord (const String& w)                         { if (w != word) { word = w;  repaint(); } }
    void setLevel (float v)                                { v = jlimit (0.0f, 1.0f, v);  if (std::abs (v - level) > 0.004f) { level = v;  repaint(); } }
    void setShown (bool s)                                 { if (s != shown) { shown = s;  repaint(); } }
    void setHasBar (bool b)                                { hasBar = b; }
    bool isShown() const                                   { return shown; }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        const auto r = getLocalBounds().toFloat().reduced (1.5f, 4.0f);
        const bool hot = isMouseOver();
        g.setColour (shown ? pal.accent.withAlpha (0.14f) : Colours::white.withAlpha (hot ? 0.08f : 0.035f));
        g.fillRoundedRectangle (r, 7.0f);
        if (shown)
        {
            g.setColour (pal.accent.withAlpha (0.55f));
            g.drawRoundedRectangle (r.reduced (0.5f), 7.0f, 1.0f);
        }
        auto in = r.toNearestInt().reduced (3, 0);
        g.setColour (pal.label.withMultipliedAlpha (shown ? 0.9f : 0.55f));
        g.setFont (spaced (8.5f, 0.1f));
        g.drawFittedText (word, in.withY (roundToInt (r.getY()) + 6).withHeight (11), Justification::centred, 1, 0.7f);
        g.setColour (shown ? pal.line : (hot ? Colours::white : pal.title.withMultipliedAlpha (0.85f)));
        g.setFont (thin (13.5f));
        g.drawFittedText (name, in.withY (roundToInt (r.getY()) + 19).withHeight (18), Justification::centred, 1, 0.75f);
        if (hasBar)                                        // how far the part is out now
        {
            const auto slot = Rectangle<float> (r.getX() + 9.0f, r.getY() + 41.0f, r.getWidth() - 18.0f, 3.0f);
            g.setColour (Colours::white.withAlpha (0.10f));
            g.fillRoundedRectangle (slot, 1.5f);
            if (level > 0.004f)
            {
                g.setColour (runningLight());
                g.fillRoundedRectangle (slot.withWidth (jmax (3.0f, slot.getWidth() * level)), 1.5f);
            }
        }
        if (shown)                                         // the line under the tab whose part is shown
        {
            g.setColour (pal.accent);
            g.fillRoundedRectangle (r.getX() + 6.0f, r.getBottom() - 4.5f, r.getWidth() - 12.0f, 3.0f, 1.5f);
        }
    }
    void mouseEnter (const MouseEvent&) override           { repaint(); }
    void mouseExit (const MouseEvent&) override            { repaint(); }
    void mouseUp (const MouseEvent& e) override            { if (e.mouseWasClicked() && onClick) onClick(); }
private:
    String word;
    float level = 0.0f;
    bool shown = false, hasBar = false;
};

class NavStrip final : public Component
{
public:
    // the tabs, left to right
    enum { tabVoice = 0, tabRouting, tabAmpEnv, tabMod1, tabPerf1 = tabMod1 + numMod, tabTrack1 = tabPerf1 + numPerf, tabRandom = tabTrack1 + numTrack, tabMatrix, numTabs };

    explicit NavStrip (StarProcessor& p) : proc (p)
    {
        const auto add = [this] (const String& name, const String& tip, bool bar = false)
        {
            auto* t = tabs.add (new NavTab (name));
            const int index = tabs.size() - 1;
            t->setTooltip (tip);
            t->setHasBar (bar);
            t->onClick = [this, index] { if (onPick) onPick (index); };
            addAndMakeVisible (t);
        };
        add ("Voice", "Voices, unison, glide and the wind controller");
        add ("Routing", "The signal flow, the feedback and the custom patch grid");
        add ("Amp Env", "The amp envelope: every note's loudness over time");
        for (int k = 0; k < numMod; ++k) add ("Mod " + String (k + 1), "Modulator " + String (k + 1) + ": an envelope or an LFO (route it on the Matrix tab)", true);
        for (int k = 0; k < numPerf; ++k) add ("Perf " + String (k + 1), "Performer " + String (k + 1) + ": sixteen steps you draw, twelve patterns", true);
        for (int k = 0; k < numTrack; ++k) add ("Track " + String (k + 1), "Tracker " + String (k + 1) + ": bends a source through a curve of five points");
        add ("Random", "Random 1 and 2: a new value for every note");
        add ("Matrix", "The modulation matrix: what moves what, in thirty-two rows");
        jassert (tabs.size() == numTabs);
        select (tabAmpEnv);
        tick();
    }
    std::function<void (int)> onPick;                      // a tab was clicked
    int count() const                                      { return tabs.size(); }
    String tabName (int i) const                           { return isPositiveAndBelow (i, tabs.size()) ? tabs[i]->name : String(); }
    int selected() const                                   { return shown; }
    NavTab* tab (int i) const                              { return tabs[i]; }
    void select (int i)
    {
        shown = jlimit (0, tabs.size() - 1, i);
        for (int t = 0; t < tabs.size(); ++t) tabs[t]->setShown (t == shown);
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

    void tick()
    {
        auto& s = proc.apvts;
        const auto st = proc.getStatus();
        static const char* voiceMode[] = { "POLY", "MONO", "LEGATO" };
        tabs[tabVoice]->setWord (voiceMode[jlimit (0, 2, whole (s, "vmode"))]);
        tabs[tabRouting]->setWord (whole (s, "route") == rCustom ? "CUSTOM" : "FLOW " + String (whole (s, "route") + 1));
        tabs[tabAmpEnv]->setWord ("ENV");
        static const char* kind[] = { "ENV", "EXCITER", "LFO", "RANDOM", "SWITCH" };
        for (int k = 0; k < numMod; ++k)
        {
            tabs[tabMod1 + k]->setWord (kind[jlimit (0, numModTypes - 1, whole (s, pid::mod (k, "type")))]);
            tabs[tabMod1 + k]->setLevel (std::abs (st.mod[(size_t) k]));
        }
        for (int k = 0; k < numPerf; ++k)
        {
            const bool on = whole (s, pid::perf (k, "on")) != 0;
            const int steps = jlimit (1, perfSteps, whole (s, pid::perf (k, "steps")));
            tabs[tabPerf1 + k]->setWord (on ? "PAT " + String (st.pattern[(size_t) k] + 1) : String ("OFF"));
            tabs[tabPerf1 + k]->setLevel (on ? (float) (st.step[(size_t) k] + 1) / (float) steps : 0.0f);
        }
        static const char* input[] = { "KEY", "VEL", "WHEEL", "AT", "BREATH", "BEND", "RND", "MAC 1", "MAC 2", "MAC 3", "MAC 4" };   // trackSrcNames(), short
        for (int k = 0; k < numTrack; ++k)
            tabs[tabTrack1 + k]->setWord (input[jlimit (0, 10, whole (s, pid::track (k, "src")))]);
        tabs[tabRandom]->setWord ("PER NOTE");
        int routes = 0;
        for (int i = 0; i < numSlots; ++i)
            if (whole (s, pid::slot (i, "src")) != 0 && whole (s, pid::slot (i, "dst")) != 0 && std::abs (real (s, pid::slot (i, "amt"))) > 1.0e-4f) ++routes;
        tabs[tabMatrix]->setWord (String (routes) + (routes == 1 ? " ROUTE" : " ROUTES"));
    }

    void paint (Graphics& g) override
    {
        sleek::card (g, getLocalBounds().toFloat(), 10.0f);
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
    StarProcessor& proc;
    OwnedArray<NavTab> tabs;
    int shown = 0;
};

} // namespace skweepy::star::gui
