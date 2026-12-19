// Magpipes: the lower editor of the frame. It shows the part of the synth that the navigation strip (StarNav.h) has chosen:
// the voices, the routing, the amp envelope, one modulator, the performers, the trackers, the two random values or the matrix.
// The panels for the voices, the routing, the modulators, the performers and trackers and the matrix are the editor's own
// (StarPanels.h): the host only holds them and shows one at a time. The amp envelope's card and the random values' card are
// made here.
// Later packages put their cards in here: three modulator cards side by side and the trackers' curves (B2).
#pragma once

#include "StarPanels.h"
#include "StarNav.h"

namespace skweepy::star::gui
{

// ---- the amp envelope, as the lower editor shows it: the curve at the left, its controls in two rows at the right ---------------------
class AmpEnvCard final : public Page
{
public:
    explicit AmpEnvCard (StarProcessor& p) : Page (p)
    {
        pic = own (new EnvPic (state, "amp_"));
        addAndMakeVisible (pic);
        head = &title (*this, String::fromUTF8 ("AMP ENVELOPE   \xc2\xb7   EVERY NOTE'S LOUDNESS OVER TIME"), 12.5f);
        for (auto [w, label, tip] : { std::tuple<const char*, const char*, const char*> { "attack", "attack", "How long a note takes to reach full level" },
                                      { "hold", "hold", "How long it stays at full level before it falls" },
                                      { "decay", "decay", "How long it takes to fall to the sustain level" },
                                      { "sustain", "sustain", "The level it holds while the key is down" },
                                      { "release", "release", "How long it takes to fade once the key is let go" },
                                      { "curve", "curve", "How the stages bend: straight lines or fast-then-slow" },
                                      { "vel", "velocity", "How much a harder key makes a louder note" },
                                      { "pan", "pan", "Where the voice sits, left to right" } })
            knobs.push_back (&knob (*this, pid::amp (w), label, tip));
    }
    void paint (Graphics& g) override                      { sleek::card (g, getLocalBounds().toFloat(), 10.0f); }
    void resized() override
    {
        auto r = getLocalBounds().reduced (12, 8);
        head->setBounds (r.removeFromTop (22));
        r.removeFromTop (6);
        pic->setBounds (r.removeFromLeft (r.getWidth() * 46 / 100));
        r.removeFromLeft (18);
        const int rowH = r.getHeight() / 2, kw = r.getWidth() / 4;
        for (int i = 0; i < (int) knobs.size(); ++i)
            knobs[(size_t) i]->setBounds (Rectangle<int> (r.getX() + (i % 4) * kw, r.getY() + (i / 4) * rowH, kw, rowH).withSizeKeepingCentre (kw, jmin (rowH, 104)));
    }
    void tick() override                                   { pic->repaint(); }
private:
    EnvPic* pic = nullptr;
    Title* head = nullptr;
    std::vector<Knob*> knobs;
};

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
            sleek::screenEdge (g, box.toFloat(), 8.0f, pal.accent);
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
        g.setColour (pal.accent.withAlpha (0.12f));
        g.fillRoundedRectangle (r, 10.0f);
        g.setColour (pal.accent.withAlpha (0.7f));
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
    // The panels come from the editor, which owns them; the host owns the two cards it makes.
    EditorHost (StarProcessor& p, Sheet& voicePanel, Sheet& routingPanel, MotionPage& motionPage, PerformPage& performPage, Sheet& matrixPage)
        : voice (voicePanel), routing (routingPanel), motion (motionPage), perform (performPage), matrix (matrixPage), amp (p), random (p)
    {
        setInterceptsMouseClicks (false, true);
        for (Component* c : all()) addChildComponent (c);
        show (NavStrip::tabAmpEnv);
    }

    // shows the part a tab stands for
    void show (int tab)
    {
        shown = jlimit (0, NavStrip::numTabs - 1, tab);
        if (shown >= NavStrip::tabMod1 && shown < NavStrip::tabMod1 + numMod) motion.select (shown - NavStrip::tabMod1);
        if (shown >= NavStrip::tabPerf1 && shown < NavStrip::tabPerf1 + numPerf) perform.select (shown - NavStrip::tabPerf1);
        if (shown >= NavStrip::tabTrack1 && shown < NavStrip::tabTrack1 + numTrack) perform.showTrackers (shown - NavStrip::tabTrack1);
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
        if (tab == NavStrip::tabAmpEnv) return &amp;
        if (tab >= NavStrip::tabMod1 && tab < NavStrip::tabPerf1) return &motion;
        if (tab >= NavStrip::tabPerf1 && tab < NavStrip::tabRandom) return &perform;
        if (tab == NavStrip::tabRandom) return &random;
        if (tab == NavStrip::tabMatrix) return &matrix;
        return nullptr;
    }
    Component* shownPanel()                                { return panelFor (shown); }
    // the parameters of the cards the host makes itself (the editor counts its panels' own)
    StringArray ids() const
    {
        StringArray s;
        s.addArray (amp.ids);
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
    std::array<Component*, 7> all()                        { return { &voice, &routing, &amp, &motion, &perform, &random, &matrix }; }
    Sheet& voice;
    Sheet& routing;
    MotionPage& motion;
    PerformPage& perform;
    Sheet& matrix;
    AmpEnvCard amp;
    RandomCard random;
    int shown = 0;
};

} // namespace skweepy::star::gui
