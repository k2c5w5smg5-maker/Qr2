// Magpipes: the lower editor of the frame. It shows the part of the synth that the navigation strip (StarNav.h) has chosen:
// the voices, the routing, a group of three modulator cards (the amp envelope with Mod 1 and 2, Mod 3 to 5, or Mod 6 to 8), the
// performers, the four trackers, the two random values or the matrix.
// The panels for the voices, the routing, the performers and the matrix are the editor's own (StarPanels.h): the host only holds
// them and shows one at a time. The modulator cards and the trackers' cards (StarModCard.h) and the random values' card are made here.
#pragma once

#include "StarPanels.h"
#include "StarNav.h"
#include "StarModCard.h"

namespace skweepy::star::gui
{

// ---- the two random values: each note draws a new one and keeps it. Where they are used is listed from the matrix ---------------------
class RandomCard final : public Page
{
public:
    explicit RandomCard (StarProcessor& p) : Page (p)
    {
        head = &title (*this, String::fromUTF8 ("RANDOM 1 AND 2   \xc2\xb7   A NEW VALUE FOR EVERY NOTE"), 12.5f);
        help = own (new Note ("Each note that starts draws two new values between -1 and +1 and keeps them until it ends. Two notes of one chord get "
                              "different values: a little life in level, pitch, cutoff or position. Use them as a source on the Matrix tab, "
                              "or as a tracker's input (Random) to bend them through a curve.", 13.0f));
        addAndMakeVisible (help);
    }
    void paint (Graphics& g) override
    {
        const auto& pal = palOf (*this);
        sleek::card (g, getLocalBounds().toFloat(), 10.0f);
        for (int i = 0; i < 2; ++i)
        {
            const auto box = column (i);
            drawScreen (g, pal, box.toFloat(), 8.0f);
            auto in = box.reduced (16, 12);
            auto side = in.removeFromLeft (96);
            drawDie (g, pal, Rectangle<float> (58.0f, 58.0f).withCentre (side.getCentre().toFloat().translated (0.0f, -8.0f)), i);
            g.setColour (pal.title);
            g.setFont (titleFont (pal, 12.0f));
            g.drawText ("RANDOM " + String (i + 1), side.removeFromBottom (18), Justification::centred);
            in.removeFromLeft (14);
            g.setColour (pal.label.withMultipliedAlpha (0.7f));
            g.setFont (spaced (9.0f, 0.12f));
            g.drawText ("WHERE THIS SOUND USES IT", in.removeFromTop (16), Justification::centredLeft);
            in.removeFromTop (4);
            const auto& lines = uses[(size_t) i];
            g.setFont (thin (13.0f));
            if (lines.isEmpty())
            {
                g.setColour (pal.label.withMultipliedAlpha (0.55f));
                g.drawFittedText ("Nowhere yet. On the Matrix tab, choose Random " + String (i + 1) + " as a row's source.", in.removeFromTop (40), Justification::topLeft, 2);
            }
            const int room = jmax (1, in.getHeight() / 20);
            for (int l = 0; l < jmin (lines.size(), room); ++l)
            {
                g.setColour (pal.line);
                g.drawFittedText (lines[l], in.removeFromTop (20), Justification::centredLeft, 1, 0.8f);
            }
            if (lines.size() > room)
            {
                g.setColour (pal.label.withMultipliedAlpha (0.6f));
                g.drawText ("and " + String (lines.size() - room) + " more on the Matrix tab", in.removeFromTop (20), Justification::centredLeft);
            }
            sleek::screenEdge (g, box.toFloat(), 8.0f, hue::random());
        }
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (14, 8);
        head->setBounds (r.removeFromTop (22));
        help->setBounds (r.withTrimmedTop (r.getHeight() - 62).reduced (4, 0));
    }
    // the matrix rows that use each value, written out
    void tick() override
    {
        std::array<StringArray, 2> now;
        const auto& dests = destNames();
        for (int s = 0; s < numSlots; ++s)
        {
            const int src = whole (state, pid::slot (s, "src")), dst = whole (state, pid::slot (s, "dst"));
            if ((src != sRandom1 && src != sRandom2) || dst == dNone) continue;
            now[(size_t) (src - sRandom1)].add ("Row " + String (s + 1) + ":  " + String (dests[(size_t) jlimit (0, (int) dests.size() - 1, dst)]) + "  "
                                                + paramText (state, pid::slot (s, "amt")));
        }
        if (now != uses) { uses = now;  repaint(); }
    }
private:
    Rectangle<int> column (int i) const
    {
        auto r = getLocalBounds().reduced (14, 8).withTrimmedTop (32).withTrimmedBottom (72);
        const int w = (r.getWidth() - 16) / 2;
        return { r.getX() + i * (w + 16), r.getY(), w, r.getHeight() };
    }
    static void drawDie (Graphics& g, const Palette& pal, Rectangle<float> r, int which)
    {
        g.setColour (hue::random().withAlpha (0.12f));
        g.fillRoundedRectangle (r, 10.0f);
        g.setColour (hue::random().withAlpha (0.7f));
        g.drawRoundedRectangle (r.reduced (0.6f), 10.0f, 1.4f);
        const auto c = r.getCentre();
        const float u = r.getWidth() * 0.24f, d = r.getWidth() * 0.15f;
        std::vector<Point<float>> dots;
        if (which == 0) dots = { { 0.0f, 0.0f } };
        else            dots = { { -1.0f, -1.0f }, { 1.0f, 1.0f } };
        g.setColour (pal.line);
        for (auto p : dots) g.fillEllipse (Rectangle<float> (d, d).withCentre (c + p * u));
    }
    Title* head = nullptr;
    Note* help = nullptr;
    std::array<StringArray, 2> uses;
};

// ---- the host -------------------------------------------------------------------------------------------------------------------------
class EditorHost final : public Component
{
public:
    // The panels come from the editor, which owns them; the host owns the cards it makes.
    EditorHost (StarProcessor& p, Sheet& voicePanel, Sheet& routingPanel, PerformPage& performPage, Sheet& matrixPage)
        : voice (voicePanel), routing (routingPanel), perform (performPage), matrix (matrixPage), mods (p), tracks (p), random (p)
    {
        setInterceptsMouseClicks (false, true);
        for (Component* c : all()) addChildComponent (c);
        show (NavStrip::tabAmpEnv);
    }

    // shows the part a tab stands for
    void show (int tab)
    {
        shown = jlimit (0, NavStrip::numTabs - 1, tab);
        if (NavStrip::isModTab (shown)) mods.show (NavStrip::slotOf (shown));
        if (shown >= NavStrip::tabPerf1 && shown < NavStrip::tabPerf1 + numPerf) perform.select (shown - NavStrip::tabPerf1);
        if (shown >= NavStrip::tabTrack1 && shown < NavStrip::tabTrack1 + numTrack)
        {
            perform.showTrackers (shown - NavStrip::tabTrack1);              // the performers' page remembers it, for the page hooks
            tracks.select (shown - NavStrip::tabTrack1);
        }
        auto* want = panelFor (shown);
        for (Component* c : all()) c->setVisible (c == want);
        repaint();
        if (auto* sheet = dynamic_cast<Sheet*> (want)) sheet->tick();
    }
    int shownTab() const                                   { return shown; }
    // the panel a tab shows
    Component* panelFor (int tab)
    {
        if (tab == NavStrip::tabVoice) return &voice;
        if (tab == NavStrip::tabRouting) return &routing;
        if (NavStrip::isModTab (tab)) return &mods;
        if (tab >= NavStrip::tabPerf1 && tab < NavStrip::tabTrack1) return &perform;
        if (tab >= NavStrip::tabTrack1 && tab < NavStrip::tabRandom) return &tracks;
        if (tab == NavStrip::tabRandom) return &random;
        if (tab == NavStrip::tabMatrix) return &matrix;
        return nullptr;
    }
    Component* shownPanel()                                { return panelFor (shown); }
    ModGroupPanel& modCards()                              { return mods; }
    TrackPanel& trackCards()                               { return tracks; }
    // the parameters of the cards the host makes itself (the editor counts its panels' own)
    StringArray ids() const
    {
        StringArray s;
        s.addArray (mods.ids);
        s.addArray (tracks.ids);
        s.addArray (random.ids);
        return s;
    }
    void tick()                                            { if (auto* sheet = dynamic_cast<Sheet*> (shownPanel())) sheet->tick(); }
    void paint (Graphics& g) override                      { if (routing.isVisible()) sleek::card (g, getLocalBounds().toFloat(), 10.0f); }   // the routing panel has no card of its own
    void resized() override
    {
        for (Component* c : all()) c->setBounds (getLocalBounds());
        routing.setBounds (getLocalBounds().reduced (12, 10));
    }
private:
    std::array<Component*, 7> all()                        { return { &voice, &routing, &mods, &perform, &tracks, &random, &matrix }; }
    Sheet& voice;
    Sheet& routing;
    PerformPage& perform;
    Sheet& matrix;
    ModGroupPanel mods;
    TrackPanel tracks;
    RandomCard random;
    int shown = 0;
};

} // namespace skweepy::star::gui
