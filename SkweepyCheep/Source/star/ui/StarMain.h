// Magpipes: the main screen. A tile for each part of the synth, with the few controls played most and a way into that part's
// pop-up panel; and the control deck with the sixteen macros.
// Nothing uses this file since the new frame (StarTopRow.h, StarNav.h, StarEditorHost.h, StarMacroStrip.h) took its place. It is
// left in the tree for now; the last package takes it out.
#pragma once

#include "StarUiBase.h"

namespace skweepy::star::gui
{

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
            std::vector<ArcKnob*> ks;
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
    std::vector<ArcKnob*> insP1;
    ArcKnob* filThird = nullptr;
    EnvPic* ampPic = nullptr;
    MatrixCount* matrixCount = nullptr;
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
    std::vector<ArcKnob*> macros;
};

} // namespace skweepy::star::gui
