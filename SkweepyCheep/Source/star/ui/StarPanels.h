// Magpipes: the eleven panels. Each holds every control of one part of the synth: the oscillators, the phase modulators
// and noise, the inserts, the filter, the amp envelope, the routing, the modulators, the performers and trackers, the matrix,
// the effects and the voices.
// Four of them have their home in the frame's lower editor (StarEditorHost.h) and are laid out for it, 1264 by 300: the
// routing, the performers and trackers, the matrix and the voices. The other seven open on a card over the dimmed screen
// (StarEditor.cpp): six from a section's "..." button, and the modulators' panel from a modulator card's "..." button (the
// lower editor shows the modulators as cards, StarModCard.h).
#pragma once

#include "StarUiBase.h"

namespace skweepy::star::gui
{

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
        pic->setBounds (r.removeFromLeft (jmin (300, getWidth() / 4)));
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
            skweepy::ui::setMapParam (*b, {});                                     // MAP: it shows a modulator's panel, it is no parameter
            b->onClick = [this, k] { select (k);  if (onPick) onPick (k); };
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
    std::function<void (int)> onPick;                      // one of the page's own switches chose a modulator
    void select (int k)
    {
        selected = jlimit (0, numMod - 1, k);
        for (int i = 0; i < numMod; ++i) { panels[(size_t) i]->setVisible (i == selected);  pick[(size_t) i]->setToggleState (i == selected, dontSendNotification); }
        panelBox->title = "MODULATOR " + String (selected + 1) + String::fromUTF8 ("   \xc2\xb7   ROUTE IT ON THE MATRIX");
        panelBox->repaint();
    }
    int selectedModulator() const                          { return selected; }
    void resized() override
    {
        listBox->setBounds (0, 0, 132, getHeight());
        panelBox->setBounds (138, 0, getWidth() - 138, getHeight());
        auto lb = listBox->body();
        const int h = lb.getHeight() / numMod;
        for (int k = 0; k < numMod; ++k)
        {
            auto cell = lb.removeFromTop (h).reduced (0, 2);
            bars[(size_t) k]->setBounds (cell.removeFromRight (9));
            cell.removeFromRight (5);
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
            skweepy::ui::setMapParam (*b, pid::perf (k, "pattern"));               // MAP: the twelve buttons are one parameter, the pattern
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
        auto top = r.removeFromTop (26);
        patTitle->setBounds (top.removeFromLeft (70));
        const int bw = top.getWidth() / perfPatterns;
        for (auto* b : patterns) b->setBounds (top.removeFromLeft (bw).reduced (2, 1));
        r.removeFromTop (4);
        auto bottom = r.removeFromBottom (68);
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
            skweepy::ui::setMapParam (*b, {});                                     // MAP: it shows a performer's panel, it is no parameter
            b->onClick = [this, k] { select (k);  if (onPick) onPick (k); };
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
            T.pic = own (new TrackPic (state, k));
            trackBox->addChildComponent (T.pic);
        }
        select (0);
    }
    std::function<void (int)> onPick;                      // one of the page's own switches chose a performer
    void select (int k)
    {
        selected = jlimit (0, numPerf - 1, k);
        for (int i = 0; i < numPerf; ++i) { panels[(size_t) i]->setVisible (i == selected);  pick[(size_t) i]->setToggleState (i == selected, dontSendNotification); }
        showTrackers (-1);
    }
    // The page has two faces. With a performer chosen: that performer large, the four trackers small beside it. With a
    // tracker chosen (0 to 3; -1: none): the four trackers side by side over the whole page, each with its curve.
    void showTrackers (int tracker)
    {
        const int was = wideTracker;
        wideTracker = jlimit (-1, numTrack - 1, tracker);
        perfBox->setVisible (wideTracker < 0);
        trackBox->title = wideTracker < 0 ? String ("TRACKERS") : String::fromUTF8 ("TRACKERS   \xc2\xb7   EACH BENDS ITS INPUT THROUGH FIVE POINTS: THE OUTPUT AT 0, 25, 50, 75 AND 100 %");
        for (int k = 0; k < numTrack; ++k)
        {
            track[(size_t) k].pic->setVisible (wideTracker >= 0);
            track[(size_t) k].pic->lit = k == wideTracker;
            track[(size_t) k].name->setText (wideTracker >= 0 ? "TRACKER " + String (k + 1) : "T" + String (k + 1));
            track[(size_t) k].name->dim = wideTracker >= 0 && k != wideTracker;
        }
        if ((was < 0) != (wideTracker < 0)) resized();
        repaint();
    }
    PerfPanel& panel (int k)                               { return *panels[(size_t) jlimit (0, numPerf - 1, k)]; }
    int selectedPerformer() const                          { return selected; }
    int shownTracker() const                               { return wideTracker; }
    void resized() override
    {
        if (wideTracker >= 0)                              // the trackers alone: four cards side by side
        {
            trackBox->setBounds (getLocalBounds());
            auto t = trackBox->body();
            const int gap = 14, w = (t.getWidth() - gap * (numTrack - 1)) / numTrack;
            for (int k = 0; k < numTrack; ++k)
            {
                auto& T = track[(size_t) k];
                auto cell = Rectangle<int> (t.getX() + k * (w + gap), t.getY(), w, t.getHeight());
                auto top = cell.removeFromTop (54);
                T.name->setBounds (top.removeFromLeft (96));
                T.src->setBounds (top.removeFromRight (150).withSizeKeepingCentre (150, 52));
                auto knobs = cell.removeFromBottom (86);
                const int kw = knobs.getWidth() / trackPoints;
                for (auto* kn : T.points) kn->setBounds (knobs.removeFromLeft (kw));
                T.pic->setBounds (cell.reduced (kw / 2 - 12, 2));    // the curve's five points stand over the five knobs
            }
            return;
        }
        perfBox->setBounds (0, 0, 820, getHeight());
        trackBox->setBounds (826, 0, getWidth() - 826, getHeight());
        auto b = perfBox->body();
        auto top = b.removeFromTop (44);
        remote->setBounds (top.removeFromRight (150));
        for (auto* p : pick) p->setBounds (top.removeFromLeft (150).withSizeKeepingCentre (144, 28));
        b.removeFromTop (2);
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
    void tick() override
    {
        if (wideTracker < 0) panels[(size_t) selected]->tick();
        else for (auto& T : track) T.pic->repaint();
    }
private:
    struct Track { Title* name = nullptr;  Choice* src = nullptr;  std::vector<ArcKnob*> points;  TrackPic* pic = nullptr; };
    Group *perfBox = nullptr, *trackBox = nullptr;
    std::vector<TextButton*> pick;
    std::vector<PerfPanel*> panels;
    Choice* remote = nullptr;
    std::array<Track, numTrack> track;
    int selected = 0, wideTracker = -1;
};

// the matrix: thirty-two rows of source, amount, destination and what scales it
class MatrixPage final : public Page
{
public:
    explicit MatrixPage (StarProcessor& p) : Page (p)
    {
        box = &group (*this, String::fromUTF8 ("MODULATION MATRIX   \xc2\xb7   SOURCE  >  AMOUNT  >  DESTINATION,  SCALED BY"));
        box->titleHeight = 24;  box->titleSize = 12.5f;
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
        auto b = box->body().withTrimmedBottom (-4);
        const int cols = 3, gap = 14;                                               // three columns of eleven rows
        const int colW = (b.getWidth() - gap * (cols - 1)) / cols;
        const int rowsPerCol = (numSlots + cols - 1) / cols;
        const int h = b.getHeight() / rowsPerCol;
        for (int s = 0; s < numSlots; ++s)
        {
            auto& r = rows[(size_t) s];
            auto row = Rectangle<int> (b.getX() + (s / rowsPerCol) * (colW + gap), b.getY() + (s % rowsPerCol) * h, colW, h).reduced (0, 1);
            lay (row, { { r.num, 18 }, { r.src, 98 }, { r.amt, 0 }, { r.dst, 126 }, { r.via, 92 } }, 3);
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
        interp = &button (*this, pid::osc (k, "interp"), "STEPS", "BLEND");
        interp->setTooltip ("BLEND: the waves blend smoothly between the table's frames. STEPS: the nearest frame only");
        strongly = &button (*this, pid::osc (k, "strong"), "NORMAL", "STRONG");
        strongly->setTooltip ("STRONG: the mode's first control reaches twice as far");
        filter = &knob (*this, pid::osc (k, "filter"), "filter", "The oscillator's own tone: to the left it dulls, to the right it thins");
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
        lay (r.removeFromTop (h), { { on, 56 }, { table, 0 }, { mode, 130 }, { auxSrc, 120 }, { interp, 72 }, { strongly, 78 }, { load, 64 } });
        lay (r.removeFromTop (h), { { pos, 0 }, { a, 0 }, { b, 0 }, { filter, 0 }, { level, 0 }, { pan, 0 }, { pm1, 0 }, { pm2, 0 }, { aux, 0 } });
        lay (r, { { oct, 0 }, { semi, 0 }, { fine, 0 }, { phase, 0 }, { key, 74 }, { free, 74 }, { uni, 80 }, { rev, 92 }, { inv, 92 } });
        for (auto* c : { (Component*) on, (Component*) uni, (Component*) key, (Component*) free, (Component*) load, (Component*) rev, (Component*) inv, (Component*) interp, (Component*) strongly })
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
            if (res.failed()) { proc.loudness.log.showError ("Magpipes", res.getErrorMessage());  return; }
            setParamValue (state, pid::osc (k, "table"), (float) Tables::userIndex());
            pic->repaint();
        });
    }
    int k;
    TablePic* pic = nullptr;
    ParamButton *on = nullptr, *uni = nullptr, *key = nullptr, *free = nullptr, *rev = nullptr, *inv = nullptr, *interp = nullptr, *strongly = nullptr;
    Choice *table = nullptr, *mode = nullptr, *auxSrc = nullptr;
    ArcKnob *pos = nullptr, *a = nullptr, *b = nullptr, *level = nullptr, *pan = nullptr, *oct = nullptr, *semi = nullptr, *fine = nullptr, *pm1 = nullptr, *pm2 = nullptr,
         *aux = nullptr, *phase = nullptr, *filter = nullptr;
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
            skweepy::ui::setMapParam (*b, {});                                     // MAP: it shows an oscillator's panel, it is no parameter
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
            P.shape = &choice (*pmBox, pid::pm (k, "shape"), "shape");
        }
        auxLevel = &knob (*pmBox, "aux_level", "aux level", "How strongly the aux source bends the oscillators, before each one's own aux depth");
        for (int k = 0; k < numNoise; ++k)
        {
            auto& N = noise[(size_t) k];
            N.name = &title (*noiseBox, "NOISE " + String (k + 1));
            N.on = &button (*noiseBox, pid::noise (k, "on"), "OFF", "ON");
            N.type = &choice (*noiseBox, pid::noise (k, "type"), "type");
            N.color = &knob (*noiseBox, pid::noise (k, "color"), "colour");
            N.level = &knob (*noiseBox, pid::noise (k, "level"), "level");
            N.key = &knob (*noiseBox, pid::noise (k, "key"), "keys", "How far the colour follows the note: brighter up the keyboard (or, below the middle, darker)");
            N.pitch = &knob (*noiseBox, pid::noise (k, "pitch"), "pitch", "How fast the generator runs, in semitones up or down");
            N.track = &button (*noiseBox, pid::noise (k, "track"), "PITCH: FIXED", "PITCH: KEYS");
            N.track->setTooltip ("PITCH: KEYS: the noise's pitch follows the note");
            N.vol = &knob (*noiseBox, pid::noise (k, "vol"), "volume", "The noise's volume after everything else, in dB (0 dB: as it is). With the type Recorded: the air's volume");
            N.low = &knob (*noiseBox, pid::noise (k, "low"), "low air",
                           "Type Recorded only: the air under the lowest notes (up to twice the recording's pitch), down or up in dB. 0 dB: as recorded");
        }
    }
    void resized() override
    {
        auto r = getLocalBounds();
        pmBox->setBounds (r.removeFromLeft (r.getWidth() * 2 / 5));
        r.removeFromLeft (10);
        noiseBox->setBounds (r);
        auto pb = pmBox->body();
        auxLevel->setBounds (pb.removeFromRight (64).withSizeKeepingCentre (64, jmin (pb.getHeight(), 96)));
        for (int k = 0; k < numPm; ++k)
        {
            auto& P = pm[(size_t) k];
            lay (pb.removeFromTop (pb.getHeight() / (numPm - k)), { { P.name, 40 }, { P.ratio, 0 }, { P.fine, 0 }, { P.level, 0 }, { P.shape, 84 }, { P.fixed, 60 } });
            P.fixed->setBounds (P.fixed->getBounds().withSizeKeepingCentre (60, 30));
            P.shape->setBounds (P.shape->getBounds().withSizeKeepingCentre (84, jmin (P.shape->getHeight(), 54)));
        }
        auto nb = noiseBox->body();
        for (int k = 0; k < numNoise; ++k)
        {
            auto& N = noise[(size_t) k];
            lay (nb.removeFromTop (nb.getHeight() / (numNoise - k)), { { N.name, 58 }, { N.on, 48 }, { N.type, 110 }, { N.color, 0 }, { N.level, 0 }, { N.key, 0 }, { N.pitch, 0 }, { N.vol, 0 }, { N.low, 0 }, { N.track, 96 } });
            N.on->setBounds (N.on->getBounds().withSizeKeepingCentre (48, 30));
            N.track->setBounds (N.track->getBounds().withSizeKeepingCentre (96, 30));
            N.type->setBounds (N.type->getBounds().withSizeKeepingCentre (110, 54));
        }
    }
private:
    struct Pm { Title* name = nullptr;  ArcKnob *ratio = nullptr, *fine = nullptr, *level = nullptr;  ParamButton* fixed = nullptr;  Choice* shape = nullptr; };
    struct Noise { Title* name = nullptr;  ParamButton* on = nullptr, *track = nullptr;  Choice* type = nullptr;  ArcKnob *color = nullptr, *level = nullptr, *key = nullptr, *pitch = nullptr, *vol = nullptr, *low = nullptr; };
    std::array<Pm, numPm> pm;
    ArcKnob* auxLevel = nullptr;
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
            I.mode = &tied (*I.box, new ModeStepper (state, pid::ins (k, "mode")), pid::ins (k, "mode"));
            I.mode->count = [this, k] { return insModeCount (whole (state, pid::ins (k, "type"))); };
            I.mode->nameOf = [this, k] (int m) { return String (insModeName (whole (state, pid::ins (k, "type")), m)); };
            I.mode->setTooltip ("Its mode: a choice inside its type");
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
            lay (b.removeFromTop (54), { { I.type, 0 }, { I.mode, 96 }, { I.key, 62 } });
            I.key->setBounds (I.key->getBounds().withSizeKeepingCentre (62, 30));
            I.mode->setBounds (I.mode->getBounds().withSizeKeepingCentre (96, 24).translated (0, -4));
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
            I.mode->refresh();
        }
    }
private:
    struct Ins { Group* box = nullptr;  Choice* type = nullptr;  ParamButton* key = nullptr;  ModeStepper* mode = nullptr;  ArcKnob *p1 = nullptr, *p2 = nullptr, *mix = nullptr; };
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
    ArcKnob *mode = nullptr, *cutoff = nullptr, *res = nullptr, *third = nullptr, *mix = nullptr, *key = nullptr, *gain = nullptr, *fm = nullptr;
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
    std::vector<ArcKnob*> amp;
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
        // MAP: a row of the grid is one parameter (the outputs wired into that input). Each row names it, so a modulator can
        // be dropped on the row.
        for (int d = 0; d < numRouteDsts; ++d)
        {
            auto* row = rows.add (new RowTarget());
            skweepy::ui::setMapParam (*row, pid::routeIn (d));
            addAndMakeVisible (row);
        }
    }
    int mask (int d) const                                 { return whole (state, pid::routeIn (d)); }
    // how much room the names take: at the left for the rows', on top for the columns'
    void setNameRoom (int atLeft, int onTop)               { left = atLeft;  top = onTop;  resized();  repaint(); }
    // where a cell is: the wire from output `src` into input `d`
    Rectangle<int> cellBounds (int d, int src) const
    {
        const auto cell = cells();
        return { cell.getX() + src * cell.getWidth(), cell.getY() + d * cell.getHeight(), cell.getWidth(), cell.getHeight() };
    }
    void resized() override
    {
        const auto cell = cells();
        for (int d = 0; d < rows.size(); ++d)
            rows[d]->setBounds (0, cell.getY() + d * cell.getHeight(), cell.getX() + numRouteSrcs * cell.getWidth(), cell.getHeight());
    }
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
    // a row as the MAP sees it: it lies over the row's name and cells, draws nothing, and hands a click on to the grid
    struct RowTarget final : Component
    {
        void mouseDown (const MouseEvent& e) override       { if (auto* grid = getParentComponent()) grid->mouseDown (e.getEventRelativeTo (grid)); }
    };
    Rectangle<int> cells() const
    {
        const int cw = (getWidth() - left) / numRouteSrcs, ch = (getHeight() - top) / numRouteDsts;
        return { left, top, cw, ch };
    }
    int left = 92, top = 86;                               // the room for the rows' names and for the columns' names
    APVTS& state;
    OwnedArray<ParameterAttachment> attach;
    std::vector<RangedAudioParameter*> params;
    OwnedArray<RowTarget> rows;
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
        note = own (new Note());
        addAndMakeVisible (note);
        grid = own (new PatchGrid (state));
        grid->setNameRoom (84, 74);
        addAndMakeVisible (grid);
        for (int d = 0; d < numRouteDsts; ++d) ids.add (pid::routeIn (d));
    }
    void resized() override
    {
        auto r = getLocalBounds();
        auto col = r.removeFromLeft (264);                                         // the controls, in a column at the left
        r.removeFromLeft (14);
        grid->setBounds (r);                                                       // the grid has the rest
        route->setBounds (col.removeFromTop (52));
        col.removeFromTop (2);
        auto fb = col.removeFromTop (78);
        feedback->setBounds (fb.removeFromLeft (80));
        fb.removeFromLeft (4);
        fbTap->setBounds (fb.removeFromTop (50));
        fbHp->setBounds (fb.withSizeKeepingCentre (fb.getWidth() - 8, 24));
        col.removeFromTop (2);
        auto mods = col.removeFromTop (52);
        modA->setBounds (mods.removeFromLeft (mods.getWidth() / 2));
        modB->setBounds (mods);
        col.removeFromTop (4);
        note->setBounds (col.reduced (4, 0));
    }
    void tick() override
    {
        const bool custom = whole (state, "route") == rCustom;
        grid->setAlpha (custom ? 1.0f : 0.45f);
        note->setText (custom ? "Custom: click a cell to wire an output (across) into an input (down). Feedback here is what the feedback row takes."
                              : "The grid is used when the signal flow is Custom (it starts as A > B > Filter > C). Odd oscillators take the first path of a split layout.");
        grid->repaint();
    }
    PatchGrid& patch()                                     { return *grid; }
private:
    Choice *route = nullptr, *fbTap = nullptr, *modA = nullptr, *modB = nullptr;
    ArcKnob* feedback = nullptr;
    ParamButton* fbHp = nullptr;
    Note* note = nullptr;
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
            F.p[3] = &knob (*F.box, pid::fx (k, "p4"), "control 4");
            F.p[4] = &knob (*F.box, pid::fx (k, "p5"), "control 5");
            F.mix = &knob (*F.box, pid::fx (k, "mix"), "mix");
            F.send = &knob (*F.box, pid::fx (k, "send"), "send", "How much of the sound goes into the reverb or the delay (the return sets how much comes back)");
            F.mode = &tied (*F.box, new ModeStepper (state, pid::fx (k, "mode")), pid::fx (k, "mode"));
            F.mode->count = [this, k] { return fxModeCount (whole (state, pid::fx (k, "type"))); };
            F.mode->nameOf = [this, k] (int m) { return String (fxModeName (whole (state, pid::fx (k, "type")), m)); };
            F.mode->setTooltip ("Its mode: a choice inside its type");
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
            lay (b.removeFromTop (54), { { F.type, 0 }, { F.mode, 120 } });
            F.mode->setBounds (F.mode->getBounds().withSizeKeepingCentre (120, 24).translated (0, -4));
            lay (b, { { F.p[0], 0 }, { F.p[1], 0 }, { F.p[2], 0 }, { F.p[3], 0 }, { F.p[4], 0 }, { F.send, 0 }, { F.mix, 0 } }, 2);
        }
    }
    void tick() override
    {
        for (int k = 0; k < numFx; ++k)
        {
            const int t = whole (state, pid::fx (k, "type"));
            for (int j = 0; j < 5; ++j)
            {
                const String name (fxLabel (t, j));
                fx[(size_t) k].p[(size_t) j]->setLabel (t == fxOff ? "control " + String (j + 1) : name == "-" ? String ("not used") : name.toLowerCase());
            }
            fx[(size_t) k].mix->setLabel (String (fxMixLabel (t)).toLowerCase());
            fx[(size_t) k].send->setLabel (t == fxOff || fxHasSend (t) ? String ("send") : String ("not used"));
            fx[(size_t) k].send->setAlpha (t == fxOff || fxHasSend (t) ? 1.0f : 0.45f);   // greyed out: only the reverb and the delay use it
            fx[(size_t) k].mode->refresh();
        }
    }
private:
    struct Fx { Group* box = nullptr;  Choice* type = nullptr;  ModeStepper* mode = nullptr;  std::array<ArcKnob*, 5> p {};  ArcKnob* mix = nullptr;  ArcKnob* send = nullptr; };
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
        glideOn = &button (*voiceBox, "glideon", "GLIDE: OFF", "GLIDE: ON");
        wide = &button (*voiceBox, "uniwide", "DETUNE: FINE", "DETUNE: WIDE");
        wide->setTooltip ("WIDE: the unison detune reaches an octave in place of half a semitone");
        for (auto [id, label, tip] : { std::tuple<const char*, const char*, const char*> { "voices", "voices", "" }, { "glide", "glide", "" }, { "unison", "unison", "How many voices each note stacks" },
                                       { "unidetune", "detune", "" }, { "unispread", "spread", "How far apart left to right" }, { "uniblend", "blend", "The outer voices' level" },
                                       { "unipos", "position", "The unison voices read the wavetable at different places: a wider, moving sound" },
                                       { "uniphase", "phase", "How far apart the unison voices' cycles start (low: a harder, phasey attack)" },
                                       { "bendrange", "bend range", "" }, { "pitch", "pitch", "" }, { "pitchfine", "pitch fine", "Fine tuning of the whole sound, in cents" } })
            voice.push_back (&knob (*voiceBox, id, label, tip));
        windBox = &group (*this, String::fromUTF8 ("NURAD  \xc2\xb7  BREATH"));
        wind = &choice (*windBox, "wind", "wind controller");
        wind->box.setTooltip ("Auto: a NuRAD or EWI is noticed by its breath, and its line is then played as one legato voice. Off: never. On: always");
        breathLevel = &knob (*windBox, "breathlevel", "breath > level", "How much your breath sets the loudness (CC2)");
        breathBright = &knob (*windBox, "breathbright", "breath > bright", "How far your breath opens the filter while a wind controller plays (100 %: four octaves). For sounds that do not send Breath to the filter cutoff in the matrix themselves: one that does keeps its own amount");
        lipVibrato = &knob (*windBox, "lipvib", "lip > vibrato", "The vibrato at full lip pressure while a wind controller plays (CC1), on top of what the preset does with the mod wheel");
        breathSmooth = &knob (*windBox, "breathsmooth", "smoothing", "Irons out the steps of the breath data");
        breathBar = own (new Bar (runningLight()));
        windBox->addAndMakeVisible (breathBar);
        windLamp = &title (*windBox, "WIND: AUTO", 11.0f);
    }
    void resized() override
    {
        auto r = getLocalBounds();
        windBox->setBounds (r.removeFromRight (400));
        r.removeFromRight (10);
        voiceBox->setBounds (r);
        auto vb = voiceBox->body();
        lay (vb.removeFromTop (58), { { vmode, 150 }, { harmony, 150 }, { nullptr, 0 }, { wide, 140 }, { glideOn, 120 }, { glideAlways, 150 } });
        for (auto* c : { (Component*) glideAlways, (Component*) wide, (Component*) glideOn }) c->setBounds (c->getBounds().withSizeKeepingCentre (c->getWidth(), 30));
        const int perRow = vb.getHeight() >= 190 ? ((int) voice.size() + 1) / 2 : (int) voice.size();      // two rows when there is room for them
        const int rows = ((int) voice.size() + perRow - 1) / perRow, kw = vb.getWidth() / perRow, kh = vb.getHeight() / rows;
        for (int i = 0; i < (int) voice.size(); ++i)
            voice[(size_t) i]->setBounds (Rectangle<int> (vb.getX() + (i % perRow) * kw, vb.getY() + (i / perRow) * kh, kw, kh).withSizeKeepingCentre (kw, jmin (kh, 112)));
        auto wb = windBox->body();
        wind->setBounds (wb.removeFromTop (58));
        breathBar->setBounds (wb.removeFromRight (12).reduced (0, 4));
        wb.removeFromRight (6);
        windLamp->setBounds (wb.removeFromBottom (16));
        if (wb.getHeight() >= 150)                                                  // two by two when there is room
        {
            const int cw = wb.getWidth() / 2, ch = wb.getHeight() / 2;
            int i = 0;
            for (auto* k : { breathLevel, breathBright, lipVibrato, breathSmooth }) { k->setBounds (wb.getX() + (i % 2) * cw, wb.getY() + (i / 2) * ch, cw, ch);  ++i; }
        }
        else lay (wb, { { breathLevel, 0 }, { breathBright, 0 }, { lipVibrato, 0 }, { breathSmooth, 0 } });
        for (auto* k : { breathLevel, breathBright, lipVibrato, breathSmooth }) k->setBounds (k->getBounds().withSizeKeepingCentre (k->getWidth(), jmin (k->getHeight(), 112)));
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
    ParamButton *glideAlways = nullptr, *wide = nullptr, *glideOn = nullptr;
    std::vector<ArcKnob*> voice;
    ArcKnob *breathLevel = nullptr, *breathBright = nullptr, *lipVibrato = nullptr, *breathSmooth = nullptr;
    Bar* breathBar = nullptr;
    Title* windLamp = nullptr;
};

} // namespace skweepy::star::gui
