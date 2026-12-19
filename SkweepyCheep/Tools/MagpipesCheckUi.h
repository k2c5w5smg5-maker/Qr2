// The Magpipes check tool: the checks of the editor. The frame and its cards, every parameter within reach, the MAP on the
// screen, the MORE panel, and the frame's own checks (B1). Track B (the screen) adds its checks here. The sound's checks are in MagpipesCheckEngine.h.
#pragma once

#include "MagpipesCheckBase.h"
#include "MapUiCheck.h"
#include "ui/LoudnessPanel.h"
#include "ui/MapPanel.h"
#include "star/ui/StarEditor.h"
#include "star/ui/StarMore.h"
#include "star/ui/StarKnob.h"
#include "star/ui/StarTopRow.h"
#include "star/ui/StarMacroStrip.h"
#include "star/ui/StarBrowser.h"
#include "star/ui/StarPlayView.h"
#include "star/ui/StarHeaderExtras.h"
#include "star/ui/StarSidePanel.h"

#include <set>

namespace magcheck
{

// the editor: the saucer, one screen, its pop-ups, every parameter within reach
inline void editorChecks()
{
    {   // the editor: the saucer, one screen, its pop-ups, every parameter within reach
        StarProcessor p;
        p.loadFactoryPreset (3);
        std::unique_ptr<AudioProcessorEditor> base (p.createEditor());
        auto* ed = dynamic_cast<StarEditor*> (base.get());
        check (ed != nullptr && ed->getWidth() == StarEditor::baseWidth && ed->getHeight() == StarEditor::baseHeight, "the editor opens at its size");
        if (ed != nullptr)
        {
            bool pagesOk = true;
            for (int i = 0; i < StarEditor::pageNames().size(); ++i) { ed->showPage (i);  ed->refreshForTests();  pagesOk = pagesOk && ed->currentPage() == i; }
            check (pagesOk && StarEditor::pageNames().size() == 11, "one screen and eleven pop-ups, each can be opened");
            ed->showPage (-1);
            check (ed->currentPage() == -1, "a pop-up closes back to the main screen");
            const auto shown = ed->controlledParameters();
            StringArray missing;
            for (auto* prm : p.getParameters())
                if (auto* w = dynamic_cast<AudioProcessorParameterWithID*> (prm); w != nullptr && ! shown.contains (w->paramID)) missing.add (w->paramID);
            if (missing.size() > 0) std::cout << "      not on any page: " << missing.joinIntoString (", ") << std::endl;
            check (missing.isEmpty(), "every parameter has a control on a page (" + String (shown.size()) + " controls)");
            ed->refreshForTests();
            check (ed->shownPresetName() == String (p.getFactoryPresets()[3].name), "the hull shows the preset's name");
            ed->selectPerformer (1);
            const int pat = roundToInt (p.apvts.getRawParameterValue (pid::perf (1, "pattern"))->load()) - 1;
            ed->drawStep (5, 0.25f);
            check (std::abs (p.getPerfValue (1, pat, 5) - 0.25f) < 1.0e-4f, "drawing a performer step sets it");
            ed->selectModulator (6);
            check (ed->currentPage() == 6, "choosing a modulator opens the modulators pop-up");
            ed->setSize (StarEditor::baseWidth / 2 * 3 / 2, StarEditor::baseHeight / 2 * 3 / 2);
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 0.5f);
            check (img.isValid(), "draws at another size");
        }
    }
}

// the MAP on the screen: the shared checks, then Magpipes' own pop-ups and controls
inline void mapScreenChecks()
{
    {   // MAP on the screen: the pill, the panel, picking a control, dragging a modulator onto one
        StarProcessor p;
        std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
        mapcheck::checkMapUi (*ed, p.modMap, check);
    }
    {   // MAP on the screen, Magpipes' own: the pop-ups, the controls that are not sliders, menus or switches, and every parameter
        using skweepy::ui::MapButton;
        using skweepy::ui::mapParamProperty;
        std::cout << "---- mapping, on Magpipes' screen and in its pop-ups" << std::endl;
        StarProcessor p;
        std::unique_ptr<AudioProcessorEditor> base (p.createEditor());
        auto* ed = dynamic_cast<StarEditor*> (base.get());
        auto& m = p.modMap;
        auto* pill = ed != nullptr ? MapButton::findIn (*ed) : nullptr;
        check (pill != nullptr, "Magpipes' editor has the MAP pill");
        if (pill != nullptr)
        {
            const int lfoA = m.numOwnSources(), lfoB = lfoA + 1;
            const auto say = [] (const String& s) { std::cout << "      " << s << std::endl; };
            const auto modRoute = [&m] (int source, int param)
            {
                for (int r = 0; r < skweepy::map::maxRoutes; ++r)
                    if (m.route (r).kind == skweepy::map::mod && m.route (r).source == source && m.route (r).param == param) return r;
                return -1;
            };

            // ---- the controls that name their parameter: every name is a real parameter
            std::vector<Component*> everything;
            mapcheck::screen::collect (*ed, everything, nullptr);
            int named = 0, noParameter = 0;
            StringArray namedIds, unknown;
            for (auto* c : everything)
                if (c->getProperties().contains (mapParamProperty))
                {
                    const auto id = c->getProperties()[mapParamProperty].toString();
                    if (id.isEmpty()) { ++noParameter;  continue; }
                    ++named;
                    namedIds.addIfNotAlreadyThere (id);
                    if (m.indexOf (id) < 0) unknown.addIfNotAlreadyThere (id);
                }
            StringArray wanted;
            for (int k = 0; k < numPerf; ++k) wanted.add (pid::perf (k, "pattern"));
            for (int d = 0; d < numRouteDsts; ++d) wanted.add (pid::routeIn (d));
            bool allWanted = true;
            for (const auto& id : wanted) allWanted = allWanted && namedIds.contains (id);
            say (String (named) + " controls name their parameter (" + String (namedIds.size()) + " parameters: " + namedIds.joinIntoString (" ") + "); "
                 + String (noParameter) + " switches say they are no parameter's (they choose which oscillator, modulator or performer is shown)");
            if (! unknown.isEmpty()) say ("^ not parameters: " + unknown.joinIntoString (" "));
            check (unknown.isEmpty() && named == numPerf * perfPatterns + numPerf + numRouteDsts && allWanted && namedIds.size() == wanted.size(),
                   "every control that names its parameter names a real one: the performers' pattern buttons (" + String (numPerf * perfPatterns)
                       + "), their step displays (" + String ((int) numPerf) + ") and the rows of the patch grid (" + String ((int) numRouteDsts) + ")");
            check (noParameter == numWt + numMod + numPerf, "the switches that only choose what is shown are marked, so a drop never flips one (" + String (noParameter) + ")");

            // ---- the panel and a pop-up, open together
            pill->mouseUp (mapcheck::screen::click (*pill));
            auto* panel = pill->getPanel();
            check (panel != nullptr, "the pill opens the panel");
            if (panel != nullptr)
            {
                auto* host = panel->getParentComponent();
                const auto onTop = [&] { return pill->getPanel() != nullptr && host->getIndexOfChildComponent (pill->getPanel()) == host->getNumChildComponents() - 1; };
                const auto pillInReach = [&] { return host->getComponentAt (host->getLocalPoint (pill, pill->getLocalBounds().getCentre())) == pill; };
                const auto shown = [&] (Component& c)
                {
                    for (auto* q = &c; q != nullptr && q != ed; q = q->getParentComponent()) if (! q->isVisible()) return false;
                    return true;
                };
                const auto clear = [&] (Point<int> at)                           // the card is moved out of the way, as the player would
                {
                    if (panel->getBounds().contains (at))
                        panel->moveTo ({ at.x > host->getWidth() / 2 ? 4 : host->getWidth(), at.y > host->getHeight() / 2 ? 4 : host->getHeight() });
                };
                const auto centreOf = [&] (Component& c) { return host->getLocalPoint (&c, c.getLocalBounds().getCentre()); };

                // Every control on the screen as it is now: a modulator is dropped on its centre. Gives what each drop connected.
                struct Spot { Component* control;  Point<int> at;  int param; };
                std::vector<bool> reached ((size_t) m.numParams(), false);
                int drops = 0, deaf = 0;
                const auto dropOnAll = [&]
                {
                    std::vector<Component*> all;
                    mapcheck::screen::collect (*ed, all, panel);
                    std::vector<Spot> spots;
                    for (auto* c : all)
                    {
                        const bool control = c->getProperties().contains (mapParamProperty) || dynamic_cast<Slider*> (c) != nullptr
                                             || dynamic_cast<ComboBox*> (c) != nullptr || dynamic_cast<Button*> (c) != nullptr;
                        if (! control || ! shown (*c)) continue;
                        const auto at = centreOf (*c);
                        if (! host->getLocalBounds().contains (at)) continue;
                        clear (at);
                        if (panel->controlAt (at) != c) continue;                // something lies over it (a pop-up over the main screen), or it is no parameter's
                        const int r = panel->dropAt (lfoB, at);
                        if (r < 0) { ++deaf;  continue; }                        // a button that is not a parameter (SAVE, the pop-up's close button)
                        const int param = m.route (r).param;
                        m.removeRoute (r);
                        reached[(size_t) param] = true;
                        ++drops;
                        spots.push_back ({ c, at, param });
                    }
                    if (panel->litSource() >= 0) panel->clickSource (panel->litSource());
                    panel->tick();
                    return spots;
                };
                const auto spotFor = [] (const std::vector<Spot>& spots, int param) -> const Spot*
                {
                    for (const auto& s : spots) if (s.param == param) return &s;
                    return nullptr;
                };
                std::vector<float> before;
                for (int i = 0; i < m.numParams(); ++i) before.push_back (m.param (i)->getValue());

                // the filter's pop-up, opened with the panel already open
                ed->showPage (3);
                check (ed->currentPage() == 3 && pill->isOpen() && onTop() && pillInReach(),
                       "a pop-up opened while the MAP panel is open leaves the panel open and on top of it, and the pill in reach");
                const int cutoff = m.indexOf (pid::fil ("cutoff")), filterOn = m.indexOf (pid::fil ("on")), filterType = m.indexOf (pid::fil ("type"));
                {
                    const auto spots = dropOnAll();
                    const auto* knob = spotFor (spots, cutoff);
                    const auto* button = spotFor (spots, filterOn);
                    const auto* menu = spotFor (spots, filterType);
                    say ("the filter's pop-up with the panel open: " + String ((int) spots.size()) + " of its controls take a drop");
                    check (knob != nullptr && button != nullptr && menu != nullptr && dynamic_cast<Slider*> (knob->control) != nullptr,
                           "a knob, a menu and an on/off button inside a pop-up each take a drop (cutoff, type, on)");
                    if (knob != nullptr)
                    {
                        clear (knob->at);
                        panel->dragTo (lfoA, knob->at);
                        const bool outlined = panel->isDragging() && panel->outlined() == host->getLocalArea (knob->control, knob->control->getLocalBounds());
                        const float was = m.param (cutoff)->getValue();
                        const int r = panel->dropAt (lfoA, knob->at);
                        check (outlined && r >= 0 && r == modRoute (lfoA, cutoff) && ! panel->isDragging() && mapcheck::screen::same (m.param (cutoff)->getValue(), was),
                               "LFO A dragged over the cutoff knob in the pop-up outlines it; let go, it is connected and the knob has not moved");
                        // the name under a knob belongs to the knob
                        auto* frame = knob->control->getParentComponent();
                        const auto name = host->getLocalPoint (frame, Point<int> (frame->getWidth() / 2, frame->getHeight() - 3));
                        clear (name);
                        check (! knob->control->getBounds().contains (Point<int> (frame->getWidth() / 2, frame->getHeight() - 3)) && panel->controlAt (name) == knob->control,
                               "a drop on the name under a knob finds the knob");
                        // where the pop-up has no control (the gap beside a knob, the card's title, the dimmed screen) a modulator is over nothing
                        auto* page = frame->getParentComponent();
                        const Point<int> nowhere[] = { host->getLocalPoint (page, Point<int> (frame->getX() - 2, frame->getBounds().getCentreY())),
                                                       host->getLocalPoint (page, Point<int> (120, -22)),
                                                       Point<int> (host->getWidth() / 2, host->getHeight() - 6) };
                        const int routesWere = m.numRoutes();
                        bool nothing = true;
                        for (const auto at : nowhere)
                        {
                            clear (at);
                            panel->dragTo (lfoB, at);
                            nothing = nothing && panel->isDragging() && panel->outlined().isEmpty() && panel->controlAt (at) == nullptr;
                            nothing = nothing && panel->dropAt (lfoB, at) < 0 && m.numRoutes() == routesWere;
                            if (panel->litSource() >= 0) panel->clickSource (panel->litSource());
                        }
                        check (nothing, "held over a gap between the pop-up's knobs, over the card's title or over the dimmed screen, a modulator outlines nothing, and a drop there connects nothing");
                    }
                    if (menu != nullptr)
                    {
                        auto* frame = menu->control->getParentComponent();                 // the menu with its caption under it
                        const auto caption = host->getLocalPoint (frame, Point<int> (frame->getWidth() / 2, frame->getHeight() - 3));
                        clear (caption);
                        check (! menu->control->getBounds().contains (Point<int> (frame->getWidth() / 2, frame->getHeight() - 3)) && panel->controlAt (caption) == menu->control,
                               "a drop on a menu's caption finds the menu");
                    }
                }
                // the pill works over the dimmed screen: it closes the panel and opens it again, and the pop-up stays
                pill->mouseUp (mapcheck::screen::click (*pill));
                const bool closed = ! pill->isOpen() && ed->currentPage() == 3;
                pill->mouseUp (mapcheck::screen::click (*pill));
                panel = pill->getPanel();
                check (closed && panel != nullptr && ed->currentPage() == 3 && onTop() && m.isPicking(),
                       "with a pop-up open the pill still closes and opens the MAP panel, and the pop-up stays open");
                if (panel != nullptr)
                {
                    // ---- the controls of Magpipes' own kind: a performer's pattern buttons and step display, and the rows of the patch grid
                    m.clear();
                    panel->tick();
                    mapcheck::screen::Witness witness;
                    for (auto* q : p.getParameters()) q->addListener (&witness);

                    ed->selectPerformer (1);
                    const int pattern = m.indexOf (pid::perf (1, "pattern"));
                    {
                        const auto spots = dropOnAll();
                        Button* seven = nullptr;
                        for (const auto& s : spots)
                            if (auto* b = dynamic_cast<Button*> (s.control); b != nullptr && s.param == pattern && b->getButtonText() == "7") seven = b;
                        check (seven != nullptr && onTop(), "performer 2's pattern buttons are on the screen, and the MAP panel is still on top");
                        if (seven != nullptr)
                        {
                            const auto at = centreOf (*seven);
                            clear (at);
                            const float was = m.param (pattern)->getValue();
                            witness.reset();
                            const int r = panel->dropAt (lfoA, at);
                            check (r >= 0 && r == modRoute (lfoA, pattern) && witness.changed.empty() && witness.begins == 0,
                                   "LFO A dropped on a pattern button is connected to that performer's pattern, and nothing is moved to find it");
                            // pressed, with the panel open: the pattern is picked, and gets its value back
                            witness.reset();
                            seven->onClick();
                            const bool moved = ! mapcheck::screen::same (m.param (pattern)->getValue(), was);
                            const bool oneGesture = witness.begins == 1 && witness.ends == 1;
                            panel->tick();
                            const bool picked = panel->pickedParam() == pattern;
                            panel->tick();
                            say ("pressed pattern button 7; the panel says: \"" + panel->statusText() + "\"");
                            check (moved && picked && oneGesture && mapcheck::screen::same (m.param (pattern)->getValue(), was),
                                   "a pattern button pressed with the panel open picks the pattern (inside a gesture), and the pattern is put back");
                        }

                        // the step display under the buttons: its steps are drawn, not parameters, so for the MAP it stands for the pattern
                        Component* stepDisplay = nullptr;
                        for (const auto& s : spots)
                            if (s.param == pattern && dynamic_cast<Button*> (s.control) == nullptr) stepDisplay = s.control;
                        check (stepDisplay != nullptr, "performer 2's step display is on the screen and names the pattern");
                        if (stepDisplay != nullptr)
                        {
                            m.clear();
                            panel->tick();
                            const auto at = centreOf (*stepDisplay);
                            clear (at);
                            const auto drawn = [&p]
                            {
                                std::vector<float> v;
                                for (int pat = 0; pat < perfPatterns; ++pat)
                                    for (int i = 0; i < perfSteps; ++i) { v.push_back (p.getPerfValue (1, pat, i));  v.push_back (p.getPerfSlope (1, pat, i)); }
                                return v;
                            };
                            const auto stepsWere = drawn();
                            const float was = m.param (pattern)->getValue();
                            witness.reset();
                            panel->dragTo (lfoB, at);
                            const bool outlined = panel->outlined() == host->getLocalArea (stepDisplay, stepDisplay->getLocalBounds());
                            const int r = panel->dropAt (lfoB, at);
                            check (outlined && r >= 0 && r == modRoute (lfoB, pattern) && witness.changed.empty() && witness.begins == 0 && drawn() == stepsWere,
                                   "LFO B dropped on the step display is connected to that performer's pattern, with nothing moved and nothing drawn");
                            // pressed and dragged with the panel open: the pattern is held and picked, no step is drawn, and it is let go
                            const auto local = stepDisplay->getLocalBounds().getCentre().toFloat(), further = local.translated (40.0f, -30.0f);
                            witness.reset();
                            stepDisplay->mouseDown (mapcheck::screen::mouse (*stepDisplay, local, local, false));
                            const bool heldNow = witness.begins == 1 && witness.ends == 0 && m.isHeld (pattern);
                            stepDisplay->mouseDrag (mapcheck::screen::mouse (*stepDisplay, further, local, true));
                            panel->tick();
                            const bool picked = panel->pickedParam() == pattern;
                            stepDisplay->mouseUp (mapcheck::screen::mouse (*stepDisplay, further, local, true));
                            const bool letGo = witness.begins == 1 && witness.ends == 1 && ! m.isHeld (pattern);
                            panel->tick();
                            say ("pressed the step display; the panel says: \"" + panel->statusText() + "\"");
                            check (heldNow && picked && letGo && witness.changed.empty() && drawn() == stepsWere && mapcheck::screen::same (m.param (pattern)->getValue(), was),
                                   "the step display pressed with the panel open picks the pattern (a gesture, open while the mouse is down), and no step is drawn");
                        }
                    }

                    ed->showPage (5);                                            // routing: the patch grid
                    {
                        const int intoFilter = m.indexOf (pid::routeIn (rdFilter)), intoOut = m.indexOf (pid::routeIn (rdOut));
                        const auto cell = [&] (int dst, int src) { return host->getLocalPoint (ed, ed->patchCell (dst, src).getCentre()); };
                        const auto a = cell (rdFilter, rsOsc1), b = cell (rdOut, rsNoise1);
                        clear (a);
                        auto* row = panel->controlAt (a);
                        witness.reset();
                        panel->dragTo (lfoA, a);
                        const bool outlined = row != nullptr && panel->outlined() == host->getLocalArea (row, row->getLocalBounds());
                        const int r1 = panel->dropAt (lfoA, a);
                        clear (b);
                        const int r2 = panel->dropAt (lfoB, b);
                        check (row != nullptr && outlined && r1 >= 0 && r1 == modRoute (lfoA, intoFilter) && r2 >= 0 && r2 == modRoute (lfoB, intoOut) && r1 != r2
                                   && witness.changed.empty() && witness.begins == 0,
                               "a modulator dropped on a row of the patch grid is connected to that row's parameter (the filter's inputs, the output's inputs), with nothing moved");
                        if (row != nullptr)
                        {
                            // a cell clicked with the panel open: the wire is made, the row is picked, and the wire is taken back
                            const float was = m.param (intoFilter)->getValue();
                            const int maskWas = roundToInt (p.apvts.getRawParameterValue (pid::routeIn (rdFilter))->load());
                            const auto local = row->getLocalPoint (host, a).toFloat();
                            witness.reset();
                            row->mouseDown (mapcheck::screen::mouse (*row, local, local, false));
                            const int maskNow = roundToInt (p.apvts.getRawParameterValue (pid::routeIn (rdFilter))->load());
                            const bool oneGesture = witness.begins == 1 && witness.ends == 1;
                            panel->tick();
                            const bool picked = panel->pickedParam() == intoFilter;
                            panel->tick();
                            say ("clicked the cell oscillator 1 > filter; the panel says: \"" + panel->statusText() + "\"");
                            check (maskNow == (maskWas ^ (1 << rsOsc1)) && picked && oneGesture && mapcheck::screen::same (m.param (intoFilter)->getValue(), was)
                                       && roundToInt (p.apvts.getRawParameterValue (pid::routeIn (rdFilter))->load()) == maskWas,
                                   "a cell of the patch grid clicked with the panel open picks its row (inside a gesture), and the wire is put back");

                            // a row's own centre, and the row's name at its left, take a drop as well
                            m.clear();
                            panel->tick();
                            const auto middle = centreOf (*row), name = host->getLocalPoint (row, Point<int> (30, row->getHeight() / 2));
                            clear (middle);
                            witness.reset();
                            const int r3 = panel->dropAt (lfoA, middle);
                            clear (name);
                            const int r4 = panel->dropAt (lfoB, name);
                            check (r3 >= 0 && r3 == modRoute (lfoA, intoFilter) && r4 >= 0 && r4 == modRoute (lfoB, intoFilter) && witness.changed.empty() && witness.begins == 0,
                                   "a drop on the middle of a row of the patch grid, or on the row's name, finds that row's parameter");
                        }
                    }
                    for (auto* q : p.getParameters()) q->removeListener (&witness);
                    m.clear();
                    panel->tick();

                    // ---- every parameter: is there a control somewhere that a dropped modulator reaches?
                    std::fill (reached.begin(), reached.end(), false);
                    drops = deaf = 0;
                    int places = 0;
                    const auto visit = [&] (const String& where)
                    {
                        const int had = drops;
                        dropOnAll();
                        ++places;
                        if (where.isNotEmpty()) say (where + ": " + String (drops - had) + " controls take a drop");
                    };
                    ed->showPage (-1);                         visit ("the main screen");
                    for (int k = 0; k < numWt; ++k)          { ed->selectOscillator (k);  visit (k == 0 ? String ("oscillator 1's pop-up (and the same for the other seven)") : String()); }
                    for (int page = 1; page <= 5; ++page)    { ed->showPage (page);  visit (StarEditor::pageNames()[page].toLowerCase()); }
                    for (int k = 0; k < numMod; ++k)         { ed->selectModulator (k);  visit (k == 0 ? String ("modulator 1's pop-up (and the same for the other seven)") : String()); }
                    for (int k = 0; k < numPerf; ++k)        { ed->selectPerformer (k);  visit (k == 0 ? String ("performer 1's pop-up, with the trackers (and the same for the other two)") : String()); }
                    for (int page = 8; page <= 10; ++page)   { ed->showPage (page);  visit (StarEditor::pageNames()[page].toLowerCase()); }
                    for (int page = StarEditor::pageNames().size(); page < ed->pageCount(); ++page)      // the MORE sheets: none today
                        { ed->showPage (page);  visit ("MORE sheet " + String (page - StarEditor::pageNames().size() + 1)); }
                    ed->setView (StarEditor::viewPlay);      visit ("the play view (the pad, the animator, the big macros)");
                    ed->setView (StarEditor::viewEdit);
                    ed->showPage (-1);
                    skweepy::ui::LoudnessButton::openAllIn (*ed);
                    visit ("the main screen with the loudness panel open");
                    check (pill->isOpen() && pill->getPanel() == panel && ed->currentPage() == -1, "closing the pop-ups leaves the MAP panel open");

                    StringArray none;
                    int have = 0;
                    for (int i = 0; i < m.numParams(); ++i) { if (reached[(size_t) i]) ++have; else none.add (m.paramId (i)); }
                    say (String (have) + " of " + String (m.numParams()) + " parameters have a control a drop reaches (" + String (drops) + " drops made over " + String (places)
                         + " screens; " + String (deaf) + " buttons that are no parameter's took none)");
                    if (! none.isEmpty()) say ("^ no control takes a drop for: " + none.joinIntoString (" "));
                    check (none.isEmpty() && have == m.numParams(), "every parameter has a control that a dropped modulator reaches (" + String (have) + " of " + String (m.numParams()) + ")");

                    int off = 0;
                    for (int i = 0; i < m.numParams(); ++i) if (std::abs (m.param (i)->getValue() - before[(size_t) i]) > 1.0e-6f) { ++off;  if (off <= 6) say ("^ moved: " + m.paramId (i)); }
                    check (off == 0 && m.numRoutes() == 0, "after all those drops every parameter is where it was (" + String (off) + " differ)");
                }
                pill->close();
                check (! m.isPicking(), "closing the panel gives the controls back");
                {   // and the step display draws again
                    ed->selectPerformer (1);
                    Component* stepDisplay = nullptr;
                    for (auto* c : everything)
                        if (c->getProperties()[mapParamProperty].toString() == pid::perf (1, "pattern") && dynamic_cast<Button*> (c) == nullptr) stepDisplay = c;
                    const int shownPattern = roundToInt (p.apvts.getRawParameterValue (pid::perf (1, "pattern"))->load()) - 1;
                    bool draws = false;
                    if (stepDisplay != nullptr)
                    {
                        mapcheck::screen::Witness witness;
                        for (auto* q : p.getParameters()) q->addListener (&witness);
                        const float stepWas = p.getPerfValue (1, shownPattern, 8);
                        const auto local = Point<float> ((float) stepDisplay->getWidth() * 8.5f / (float) perfSteps, (float) stepDisplay->getHeight() * (stepWas > 0.5f ? 0.8f : 0.3f));
                        stepDisplay->mouseDown (mapcheck::screen::mouse (*stepDisplay, local, local, false));
                        stepDisplay->mouseUp (mapcheck::screen::mouse (*stepDisplay, local, local, false));
                        draws = std::abs (p.getPerfValue (1, shownPattern, 8) - stepWas) > 0.05f && witness.begins == 0 && witness.changed.empty();
                        p.setPerfStep (1, shownPattern, 8, stepWas, p.getPerfSlope (1, shownPattern, 8));
                        for (auto* q : p.getParameters()) q->removeListener (&witness);
                    }
                    ed->showPage (-1);
                    check (draws, "with the MAP panel closed a click on the step display draws a step, as it always did");
                }
            }
            m.clear();
        }
    }
}

// ---- B1: the new frame ---------------------------------------------------------------------------------------------------------------
// The chrome band, the top row of seven sections, the strip of twenty tabs, the lower editor, the macros, the pattern keys and the
// keyboard. SKWEEPY_B1_SHOTS=folder writes a picture of every tab and of every card into that folder.
inline void frameChecks()
{
    using mapcheck::screen::Witness;
    std::cout << "---- B1: the new frame" << std::endl;
    const auto say = [] (const String& s) { std::cout << "      " << s << std::endl; };
    StarProcessor p;
    p.loadFactoryPreset (3);

    // ---- building the editor writes nothing
    std::vector<float> before;
    for (auto* q : p.getParameters()) before.push_back (q->getValue());
    Witness witness;
    for (auto* q : p.getParameters()) q->addListener (&witness);
    std::unique_ptr<AudioProcessorEditor> base (p.createEditor());
    auto* ed = dynamic_cast<StarEditor*> (base.get());
    check (ed != nullptr, "the frame: Magpipes' editor opens");
    if (ed == nullptr) return;
    ed->refreshForTests();
    int moved = 0;
    StringArray movedIds;
    for (int i = 0; i < p.getParameters().size(); ++i)
        if (! mapcheck::screen::same (p.getParameters()[i]->getValue(), before[(size_t) i]))
        {
            ++moved;
            if (auto* w = dynamic_cast<AudioProcessorParameterWithID*> (p.getParameters()[i])) movedIds.add (w->paramID);
        }
    if (moved > 0) say ("^ written: " + movedIds.joinIntoString (" "));
    check (moved == 0 && witness.changed.empty() && witness.begins == 0 && witness.ends == 0,
           "building the editor and its first refresh write nothing to any parameter (" + String (p.getParameters().size()) + " compared, " + String (moved) + " differ)");
    for (auto* q : p.getParameters()) q->removeListener (&witness);

    // ---- the parts of the frame: where they lie
    const StringArray parts { "header", "top row", "strip", "lower editor", "macros", "pattern keys", "keyboard" };
    bool apart = true;
    for (int i = 0; i < parts.size(); ++i)
    {
        const auto a = ed->frameArea (parts[i]);
        apart = apart && ! a.isEmpty() && Rectangle<int> (StarEditor::baseWidth, StarEditor::baseHeight).contains (a);
        for (int j = 0; j < i; ++j) apart = apart && ! a.intersects (ed->frameArea (parts[j]));
        if (i > 0) apart = apart && a.getY() >= ed->frameArea (parts[i - 1]).getBottom();          // top to bottom, in this order
    }
    check (apart, "the header, top row, strip, lower editor, macros, pattern keys and keyboard lie inside the window, top to bottom, none over another");

    // ---- the top row: seven sections in the reference's order, and nothing sticks out of its section
    const StringArray wanted { "PITCH", "OSCILLATORS", "NOISE", "FILTER", "INSERTS", "AMP", "EFFECTS" };
    const auto names = ed->sectionNames();
    say ("the top row, left to right: " + names.joinIntoString (", "));
    check (names == wanted, "the top row holds seven sections in this order: " + wanted.joinIntoString (", "));
    {
        // every control on the screen as it opens lies inside the card that holds it, and inside the window
        std::vector<Component*> all;
        mapcheck::screen::collect (*ed, all, nullptr);
        const auto shown = [&] (Component& c)
        {
            for (auto* q = &c; q != nullptr && q != ed; q = q->getParentComponent()) if (! q->isVisible()) return false;
            return true;
        };
        int controls = 0, outside = 0;
        StringArray where;
        for (auto* c : all)
        {
            const bool control = dynamic_cast<Slider*> (c) != nullptr || dynamic_cast<ComboBox*> (c) != nullptr || dynamic_cast<Button*> (c) != nullptr
                                 || dynamic_cast<skweepy::bass::ui::Knob*> (c) != nullptr || dynamic_cast<gui::ArcControl*> (c) != nullptr;
            if (! control || ! shown (*c) || c->getParentComponent() == nullptr) continue;
            ++controls;
            const auto inWindow = ed->getLocalArea (c, c->getLocalBounds());
            if (! c->getParentComponent()->getLocalBounds().contains (c->getBounds()) || ! ed->getLocalBounds().contains (inWindow))
            {
                ++outside;
                if (where.size() < 6) where.add (inWindow.toString());
            }
        }
        if (outside > 0) say ("^ sticking out: " + where.joinIntoString ("; "));
        check (controls > 150 && outside == 0, "every control on the screen as it opens lies inside the card that holds it and inside the window (" + String (controls) + " controls)");
    }

    // ---- the strip: twenty tabs, and each shows its part in the lower editor
    StringArray tabNames;
    for (int t = 0; t < ed->tabCount(); ++t) tabNames.add (ed->tabName (t));
    say ("the strip: " + tabNames.joinIntoString (" | "));
    check (ed->tabCount() == 20 && tabNames[0] == "Voice" && tabNames[1] == "Routing" && tabNames[2] == "Amp Env" && tabNames[3] == "Mod 1" && tabNames[10] == "Mod 8"
               && tabNames[11] == "Perf 1" && tabNames[14] == "Track 1" && tabNames[18] == "Random" && tabNames[19] == "Matrix",
           "the strip has twenty tabs: Voice, Routing, Amp Env, Mod 1 to 8, Perf 1 to 3, Track 1 to 4, Random, Matrix");
    {
        const auto lower = ed->frameArea ("lower editor");
        const int pageOf[20] = { 10, 5, 4, 6, 6, 6, 6, 6, 6, 6, 6, 7, 7, 7, 7, 7, 7, 7, 6, 8 };
        bool each = true;
        StringArray bad;
        std::set<Component*> panels;
        for (int t = 0; t < ed->tabCount(); ++t)
        {
            ed->selectTab (t);
            ed->refreshForTests();
            auto* panel = ed->shownTabPanel();
            bool ok = panel != nullptr && ed->shownTab() == t && ed->currentPage() == pageOf[t];
            if (ok)
            {
                for (auto* q = panel; q != nullptr && q != ed; q = q->getParentComponent()) ok = ok && q->isVisible();
                const auto at = ed->getLocalArea (panel, panel->getLocalBounds());
                int visibleChildren = 0;
                for (auto* c : panel->getChildren()) if (c->isVisible() && ! c->getBounds().isEmpty()) ++visibleChildren;
                ok = ok && ! at.isEmpty() && lower.contains (at) && at.getWidth() >= lower.getWidth() - 30 && visibleChildren > 0;
                panels.insert (panel);
            }
            if (! ok) { each = false;  bad.add (tabNames[t]); }
        }
        if (! bad.isEmpty()) say ("^ no panel shown for: " + bad.joinIntoString (", "));
        say (String ((int) panels.size()) + " different panels behind the twenty tabs");
        check (each && panels.size() == 7, "every tab shows its panel, filling the lower editor, and the page it stands for (voices, routing, amp envelope, modulators, performers, random values, matrix)");

        // the modulator tabs choose the modulator, the performer and tracker tabs theirs
        ed->selectTab (3 + 4);
        const bool mod5 = ed->currentPage() == 6;
        ed->selectModulator (6);
        const bool mod7 = ed->shownTab() == 3 + 6 && ed->currentPage() == 6;
        ed->selectPerformer (2);
        const bool perf3 = ed->shownTab() == 11 + 2 && ed->currentPage() == 7;
        ed->showPage (3);
        const bool card = ed->currentPage() == 3;
        ed->selectTab (1);
        const bool cardGone = ed->currentPage() == 5;
        ed->showPage (-1);
        const bool start = ed->currentPage() == -1 && ed->shownTab() == 2;
        ed->showPage (8);
        const bool matrixTab = ed->shownTab() == 19 && ed->currentPage() == 8;
        ed->showPage (-1);
        check (mod5 && mod7 && perf3 && card && cardGone && start && matrixTab,
               "the hooks keep their meaning: selectModulator (6) shows Mod 7, selectPerformer (2) Perf 3, showPage (8) the Matrix tab; a tab closes the card; showPage (-1) puts back the Amp Env tab");
    }

    // ---- every parameter has a control that a MAP drop reaches: on the frame itself, then with the six cards that open from "..."
    {
        using skweepy::ui::MapButton;
        using skweepy::ui::mapParamProperty;
        auto& m = p.modMap;
        auto* pill = MapButton::findIn (*ed);
        if (pill != nullptr) pill->mouseUp (mapcheck::screen::click (*pill));
        auto* panel = pill != nullptr ? pill->getPanel() : nullptr;
        check (panel != nullptr, "the frame has the MAP pill, and it opens the panel");
        if (panel != nullptr)
        {
            auto* host = panel->getParentComponent();
            const int lfoB = m.numOwnSources() + 1;
            std::vector<float> was;
            for (int i = 0; i < m.numParams(); ++i) was.push_back (m.param (i)->getValue());
            std::vector<bool> reached ((size_t) m.numParams(), false);
            const auto shown = [&] (Component& c)
            {
                for (auto* q = &c; q != nullptr && q != ed; q = q->getParentComponent()) if (! q->isVisible()) return false;
                return true;
            };
            const auto dropOnAll = [&]
            {
                std::vector<Component*> all;
                mapcheck::screen::collect (*ed, all, panel);
                for (auto* c : all)
                {
                    const bool control = c->getProperties().contains (mapParamProperty) || dynamic_cast<Slider*> (c) != nullptr
                                         || dynamic_cast<ComboBox*> (c) != nullptr || dynamic_cast<Button*> (c) != nullptr;
                    if (! control || ! shown (*c)) continue;
                    const auto at = host->getLocalPoint (c, c->getLocalBounds().getCentre());
                    if (! host->getLocalBounds().contains (at)) continue;
                    if (panel->getBounds().contains (at))
                        panel->moveTo ({ at.x > host->getWidth() / 2 ? 4 : host->getWidth(), at.y > host->getHeight() / 2 ? 4 : host->getHeight() });
                    if (panel->controlAt (at) != c) continue;
                    const int r = panel->dropAt (lfoB, at);
                    if (r < 0) continue;
                    reached[(size_t) m.route (r).param] = true;
                    m.removeRoute (r);
                }
                if (panel->litSource() >= 0) panel->clickSource (panel->litSource());
                panel->tick();
            };
            const auto count = [&] { return (int) std::count (reached.begin(), reached.end(), true); };
            ed->showPage (-1);
            dropOnAll();
            const int onStart = count();
            for (int t = 0; t < ed->tabCount(); ++t) { ed->selectTab (t);  dropOnAll(); }
            const int onFrame = count();
            for (int k = 0; k < numWt; ++k) { ed->selectOscillator (k);  dropOnAll(); }
            for (int page : { 1, 2, 3, 4, 9 }) { ed->showPage (page);  dropOnAll(); }
            for (int page = StarEditor::pageNames().size(); page < ed->pageCount(); ++page) { ed->showPage (page);  dropOnAll(); }   // the MORE sheets, if any
            ed->setView (StarEditor::viewPlay);                                     // the play view: the pad, the animator, the big macros
            dropOnAll();
            ed->setView (StarEditor::viewEdit);
            ed->showPage (-1);
            skweepy::ui::LoudnessButton::openAllIn (*ed);                          // the loudness controls are behind the LUFS pill
            dropOnAll();
            std::vector<skweepy::ui::LoudnessButton*> lufs;
            mapcheck::screen::collect (*ed, lufs, nullptr);
            for (auto* b : lufs) b->close();
            StringArray none;
            for (int i = 0; i < m.numParams(); ++i) if (! reached[(size_t) i]) none.add (m.paramId (i));
            say (String (onStart) + " parameters take a drop on the screen as it opens, " + String (onFrame) + " on the frame with its twenty tabs, "
                 + String (count()) + " of " + String (m.numParams()) + " with the cards that open from the sections' \"...\" buttons, the MORE sheets, the play view and the loudness panel");
            if (! none.isEmpty()) say ("^ no control takes a drop for: " + none.joinIntoString (" "));
            int off = 0;
            for (int i = 0; i < m.numParams(); ++i) if (std::abs (m.param (i)->getValue() - was[(size_t) i]) > 1.0e-6f) ++off;
            check (none.isEmpty() && onFrame > onStart && m.numRoutes() == 0 && off == 0,
                   "every parameter has a control that a MAP drop reaches on the frame, on a section's card, on a MORE sheet, in the play view or behind the LUFS pill, and every parameter is where it was afterwards");
            pill->close();
        }
        m.clear();
    }

    // ---- the window is scaled from its height, and pictures are written at 1x and 0.5x
    {
        ed->setSize (StarEditor::baseWidth * 3 / 4, StarEditor::baseHeight * 3 / 4);
        auto* panel = ed->shownTabPanel();
        const auto at = ed->getLocalArea (panel, panel->getLocalBounds());
        const auto want = ed->frameArea ("lower editor").toFloat() * 0.75f;
        check (std::abs ((float) at.getY() - want.getY()) <= 1.5f && std::abs ((float) at.getHeight() - want.getHeight()) <= 1.5f && std::abs ((float) at.getWidth() - want.getWidth()) <= 1.5f,
               "at three quarters of the height the whole frame is drawn at three quarters of its size (the lower editor at " + at.toString() + ")");
        ed->setSize (StarEditor::baseWidth, StarEditor::baseHeight);
    }
    {
        const char* env = std::getenv ("SKWEEPY_B1_SHOTS");
        const auto folder = env != nullptr ? File (String (env)) : File::getSpecialLocation (File::tempDirectory).getChildFile ("skweepy_magpipes_b1_" + String (Time::getMillisecondCounter()));
        folder.createDirectory();
        const auto write = [&folder] (Component& c, const String& name, float scale)
        {
            auto image = c.createComponentSnapshot (c.getLocalBounds(), true, scale);
            const auto file = folder.getChildFile (name);
            file.deleteFile();
            bool ok = image.isValid();
            {
                FileOutputStream out (file);
                PNGImageFormat png;
                ok = ok && out.openedOk() && png.writeImageToStream (image, out);
            }
            ok = ok && file.getSize() > 1000;
            if (ok)
                if (auto back = ImageFileFormat::loadFrom (file); ! back.isValid() || back.getWidth() != image.getWidth() || back.getHeight() != image.getHeight()) ok = false;
            return ok;
        };
        ed->showPage (-1);
        ed->refreshForTests();
        const bool full = write (*ed, "frame_1x.png", 1.0f), half = write (*ed, "frame_half.png", 0.5f);
        check (full && half, "pictures of the frame are written at 1x (1280 x 900) and at 0.5x (640 x 450) without error");
        if (env != nullptr)                                                        // every tab and every card, to look at
        {
            bool all = true;
            for (int t = 0; t < ed->tabCount(); ++t)
            {
                ed->selectTab (t);
                ed->refreshForTests();
                all = write (*ed, "tab_" + String (t).paddedLeft ('0', 2) + "_" + tabNames[t].replaceCharacter (' ', '_') + ".png", 1.0f) && all;
            }
            for (int page : { 0, 1, 2, 3, 4, 9 })
            {
                ed->showPage (page);
                ed->refreshForTests();
                all = write (*ed, "card_" + String (page).paddedLeft ('0', 2) + ".png", 1.0f) && all;
            }
            ed->showPage (-1);
            say ("pictures of every tab and card in " + folder.getFullPathName() + (all ? "" : " (some failed)"));
        }
        else folder.deleteRecursively();
    }
}

// ---- B2: the modulator cards ---------------------------------------------------------------------------------------------------------
// The modulator tabs show three cards at a time, each drawn for its kind; an envelope's curve has points to drag; an LFO's card has a
// live trace; the tabs are named and coloured for their kind; the trackers' tab shows four cards with curves to drag.
// SKWEEPY_B2_SHOTS=folder writes pictures of the cards into that folder.
inline void modCardChecks()
{
    using mapcheck::screen::Witness;
    std::cout << "---- B2: the modulator cards" << std::endl;
    const auto say = [] (const String& s) { std::cout << "      " << s << std::endl; };
    StarProcessor p;
    std::unique_ptr<AudioProcessorEditor> base (p.createEditor());
    auto* ed = dynamic_cast<StarEditor*> (base.get());
    check (ed != nullptr, "the modulator cards: Magpipes' editor opens");
    if (ed == nullptr) return;
    ed->refreshForTests();
    const auto showing = [ed] (Component* c)
    {
        if (c == nullptr) return false;
        for (auto* q = c; q != nullptr && q != ed; q = q->getParentComponent()) if (! q->isVisible()) return false;
        return true;
    };
    constexpr int ampTab = 2, slots = 1 + numMod;               // tab 2 is the amp envelope (slot 0), tabs 3 to 10 are Mod 1 to 8
    constexpr int ptPeak = 1, ptSustain = 3;                    // points of an envelope's curve (StarEditor::dragCurvePoint)

    // ---- choosing tab k shows group k / 3: its three cards side by side in the lower editor, the other six hidden
    {
        const auto lower = ed->frameArea ("lower editor");
        bool each = true;
        StringArray bad;
        for (int slot = 0; slot < slots; ++slot)
        {
            ed->selectTab (ampTab + slot);
            ed->refreshForTests();
            const int group = slot / 3;
            bool ok = ed->shownModGroup() == group && ed->shownTab() == ampTab + slot;
            Rectangle<int> last;
            for (int s = 0; s < slots; ++s)
            {
                auto* card = ed->modCard (s);
                const bool inGroup = s / 3 == group;
                ok = ok && card != nullptr && showing (card) == inGroup;
                if (card == nullptr || ! inGroup) continue;
                const auto at = ed->getLocalArea (card, card->getLocalBounds());
                ok = ok && lower.contains (at) && at.getWidth() >= 400 && at.getHeight() >= lower.getHeight() - 2 && (last.isEmpty() || at.getX() >= last.getRight());
                last = at;
            }
            if (! ok) { each = false;  bad.add ("tab " + String (ampTab + slot)); }
        }
        if (! bad.isEmpty()) say ("^ wrong group for: " + bad.joinIntoString (", "));
        ed->selectModulator (6);
        const bool hook = ed->shownModGroup() == 2 && ed->currentPage() == 6;
        ed->selectTab (0);
        const bool none = ed->shownModGroup() == -1;
        check (each && hook && none, "choosing the amp envelope or a modulator's tab (slot k) shows group k / 3: those three cards side by side across the lower editor, the other six hidden");
    }

    // ---- a tab is named and coloured for its modulator's kind
    {
        const StringArray want { "Env 2", "Exc 2", "LFO 2", "Rnd 2", "Sw 2" };
        StringArray got;
        std::set<uint32> colours;
        for (int type = 0; type < numModTypes; ++type)
        {
            setParam (p, pid::mod (1, "type"), (float) type);
            ed->refreshForTests();
            got.add (ed->tabCaption (4));
            colours.insert (ed->tabColour (4).getARGB());
        }
        say ("Mod 2's tab, for each kind: " + got.joinIntoString (", "));
        check (got == want && ed->tabName (4) == "Mod 2", "the tab's name follows mod2_type (Env, Exc, LFO, Rnd, Sw), and the tab still stands for Mod 2");
        check (colours.size() == 3 && ed->tabColour (ampTab) == ed->tabColour (3) && ed->tabColour (11) != ed->tabColour (14) && ed->tabColour (14) != ed->tabColour (18),
               "a colour per kind: envelopes, the exciter and the LFOs differ; the amp envelope wears the envelopes' colour; performers, trackers and the random values have their own");
    }

    // ---- a card is drawn for its kind; with the MAP panel open it shows every control
    {
        ed->selectTab (3);
        int faces[numModTypes] {};
        for (int type = 0; type < numModTypes; ++type)
        {
            setParam (p, pid::mod (0, "type"), (float) type);
            ed->refreshForTests();
            faces[type] = ed->modCardFace (1);
        }
        check (faces[mtEnv] == 0 && faces[mtExciter] == 0 && faces[mtLfo] == 1 && faces[mtRandom] == 1 && faces[mtSwitcher] == 1 && ed->modCardFace (0) == 0,
               "a card shows the envelope's face for an envelope or an exciter, the LFO's face for the three LFOs; the amp envelope's card is an envelope");
        setParam (p, pid::mod (0, "type"), (float) mtEnv);
        auto* pill = skweepy::ui::MapButton::findIn (*ed);
        if (pill != nullptr) pill->mouseUp (mapcheck::screen::click (*pill));
        ed->refreshForTests();
        const bool all = ed->modCardFace (1) == 2 && ed->modCardFace (2) == 2 && ed->modCardFace (0) == 0;
        // every Mod 1 parameter has a control showing on its card
        std::set<String> onCard;
        std::vector<Component*> inside;
        mapcheck::screen::collect (*ed->modCard (1), inside, nullptr);
        for (auto* c : inside)
        {
            if (! showing (c)) continue;
            if (auto* k = dynamic_cast<skweepy::bass::ui::Knob*> (c)) onCard.insert (k->paramId());
            if (auto* k = dynamic_cast<gui::ArcKnob*> (c)) onCard.insert (k->paramId());           // the cards' knobs carry arcs (B3)
        }
        int menusAndSwitches = 0;
        for (auto* c : inside) if (showing (c) && (dynamic_cast<ComboBox*> (c) != nullptr || dynamic_cast<ToggleButton*> (c) != nullptr || (dynamic_cast<TextButton*> (c) != nullptr && dynamic_cast<TextButton*> (c)->getClickingTogglesState()))) ++menusAndSwitches;
        int mod1 = 0, mod1Knobs = 0;
        for (auto* prm : p.getParameters())
            if (auto* w = dynamic_cast<RangedAudioParameter*> (prm); w != nullptr && w->paramID.startsWith ("mod1_"))
            {
                ++mod1;
                if (dynamic_cast<AudioParameterChoice*> (w) == nullptr && dynamic_cast<AudioParameterBool*> (w) == nullptr) { ++mod1Knobs;  if (onCard.count (w->paramID) == 0) say ("^ no knob showing for " + w->paramID); }
            }
        const bool everyOne = (int) onCard.size() == mod1Knobs && (int) onCard.size() + menusAndSwitches == mod1;
        if (pill != nullptr) pill->close();
        ed->refreshForTests();
        check (pill != nullptr && all && everyOne && ed->modCardFace (1) == 0,
               "with the MAP panel open the modulator cards show every control of their modulator (" + String (mod1) + " for Mod 1, the other kind's too), and go back when it closes");
    }

    // ---- dragging a point of the curve sets attack and sustain
    {
        Witness witness;
        for (auto* q : p.getParameters()) q->addListener (&witness);
        setParam (p, pid::mod (0, "type"), (float) mtEnv);
        setParam (p, pid::mod (0, "attack"), 10.0f);
        setParam (p, pid::mod (0, "sustain"), 0.6f);
        ed->selectTab (3);
        ed->refreshForTests();
        witness.reset();
        const bool grabbed = ed->dragCurvePoint (1, ptPeak, 0.45f, 1.0f);
        const float attackFar = getParam (p, pid::mod (0, "attack"));
        const bool back = ed->dragCurvePoint (1, ptPeak, 0.02f, 1.0f);
        const float attackNear = getParam (p, pid::mod (0, "attack"));
        const bool sus = ed->dragCurvePoint (1, ptSustain, 0.6f, 0.25f);
        const float sustain = getParam (p, pid::mod (0, "sustain"));
        say ("Mod 1's peak dragged to 45 % across: attack " + String (attackFar, 1) + " ms; to 2 %: " + String (attackNear, 1) + " ms; the sustain point to a quarter: sustain " + String (sustain, 3));
        check (grabbed && back && sus && attackFar > 200.0f && attackNear < attackFar * 0.5f && std::abs (sustain - 0.25f) < 0.02f && witness.begins == witness.ends && witness.begins >= 3,
               "dragging Mod 1's curve: the peak point sets the attack (further right, longer), the sustain point the sustain level, each drag one gesture");
        // the amp envelope's card, the same
        ed->selectTab (ampTab);
        ed->refreshForTests();
        setParam (p, pid::amp ("attack"), 5.0f);
        const bool ampPeak = ed->dragCurvePoint (0, ptPeak, 0.35f, 1.0f);
        const bool ampSus = ed->dragCurvePoint (0, ptSustain, 0.55f, 0.5f);
        check (ampPeak && ampSus && getParam (p, pid::amp ("attack")) > 100.0f && std::abs (getParam (p, pid::amp ("sustain")) - 0.5f) < 0.02f,
               "and the amp envelope's curve: attack " + String (getParam (p, pid::amp ("attack")), 1) + " ms, sustain " + String (getParam (p, pid::amp ("sustain")), 3));
        // a hidden curve, an LFO's card, an exciter's sustain: nothing to drag
        const float was = getParam (p, pid::mod (5, "attack"));
        const bool hidden = ! ed->dragCurvePoint (6, ptPeak, 0.5f, 1.0f) && mapcheck::screen::same (getParam (p, pid::mod (5, "attack")), was);
        setParam (p, pid::mod (0, "type"), (float) mtLfo);
        ed->selectTab (3);
        ed->refreshForTests();
        const bool lfo = ! ed->dragCurvePoint (1, ptPeak, 0.5f, 1.0f);
        setParam (p, pid::mod (0, "type"), (float) mtExciter);
        ed->refreshForTests();
        const float susWas = getParam (p, pid::mod (0, "sustain"));
        const bool ex = ed->dragCurvePoint (1, ptSustain, 0.6f, 0.9f) && mapcheck::screen::same (getParam (p, pid::mod (0, "sustain")), susWas);
        setParam (p, pid::mod (0, "type"), (float) mtEnv);
        check (hidden && lfo && ex, "a curve that is not on the screen cannot be dragged, an LFO's card has none, and an exciter's sustain point sets only the decay");
        for (auto* q : p.getParameters()) q->removeListener (&witness);
    }

    // ---- an LFO's card shows what it puts out, live
    {
        setParam (p, pid::mod (4, "type"), (float) mtLfo);
        setParam (p, pid::mod (4, "rate"), 3.0f);
        ed->selectTab (3 + 4);
        ed->refreshForTests();
        const auto before = ed->modTrace (5);
        Player t (p);
        t.on (48);
        for (int frame = 0; frame < 45; ++frame) { t.run (1.0 / 30.0);  ed->refreshForTests(); }
        const auto trace = ed->modTrace (5);
        float lo = 1.0f, hi = -1.0f;
        for (float v : trace) { lo = jmin (lo, v);  hi = jmax (hi, v); }
        say ("Mod 5's trace after a second and a half of a held note: " + String ((int) trace.size()) + " values from " + String (lo, 2) + " to " + String (hi, 2));
        check (before.empty() && trace.size() >= 40 && hi - lo > 0.8f && ed->modCardFace (5) == 1, "an LFO's card traces what it puts out while a note plays (nothing before), swinging as the LFO swings");
        t.off (48);
        t.run (0.5);
    }

    // ---- the trackers' tab: four cards, a point dragged sets that point
    {
        ed->selectTab (15);
        ed->refreshForTests();
        bool four = true;
        Rectangle<int> last;
        for (int k = 0; k < numTrack; ++k)
        {
            auto* c = ed->trackCard (k);
            four = four && showing (c);
            if (c == nullptr) continue;
            const auto at = ed->getLocalArea (c, c->getLocalBounds());
            four = four && ed->frameArea ("lower editor").contains (at) && (last.isEmpty() || at.getX() >= last.getRight());
            last = at;
        }
        const bool dragged = ed->dragTrackPoint (1, 2, 0.8f);
        const float v = getParam (p, pid::track (1, "p3"));
        ed->selectTab (3);
        const bool hidden = ! ed->dragTrackPoint (1, 2, 0.1f) && std::abs (getParam (p, pid::track (1, "p3")) - v) < 1.0e-6f;
        check (four && dragged && std::abs (v - 0.8f) < 0.01f && hidden, "a tracker's tab shows the four trackers side by side; dragging tracker 2's middle point to 80 % sets trk2_p3 (" + String (v, 3) + ")");
    }

    // ---- a modulator card's "..." opens every control of the modulators on the card over the screen, that modulator chosen
    const auto moreOf = [] (Component* card) -> TextButton*
    {
        std::vector<TextButton*> buttons;
        if (card != nullptr) mapcheck::screen::collect (*card, buttons, nullptr);
        for (auto* b : buttons) if (b->getButtonText() == String::fromUTF8 ("\xe2\x80\xa2\xe2\x80\xa2\xe2\x80\xa2") && ! b->getClickingTogglesState()) return b;
        return nullptr;
    };
    {
        ed->selectTab (3 + 3);                                  // Mod 4: the second group
        auto* more = moreOf (ed->modCard (4));
        if (more != nullptr) more->onClick();
        const bool opened = more != nullptr && ed->currentPage() == 6 && ed->shownTab() == 3 + 3;
        // the panel's own switch for Mod 8 shows Mod 8's group below it, and the card stays open
        std::vector<TextButton*> buttons;
        mapcheck::screen::collect (*ed, buttons, nullptr);
        TextButton* eight = nullptr;
        for (auto* b : buttons) if (b->getButtonText() == "MOD 8" && showing (b)) eight = b;
        if (eight != nullptr) eight->onClick();
        const bool followed = eight != nullptr && ed->currentPage() == 6 && ed->shownTab() == 3 + 7 && ed->shownModGroup() == 2;
        auto* ampMore = moreOf (ed->modCard (0));
        ed->selectTab (ampTab);
        if (ampMore != nullptr) ampMore->onClick();
        const bool amp = ampMore != nullptr && ed->currentPage() == 4;
        ed->showPage (-1);
        check (opened && followed && amp && ed->currentPage() == -1,
               "a modulator card's \"...\" opens every control of the modulators on a card over the screen (its MOD switches move the strip below), the amp envelope's opens the amp envelope's card");
    }

    // ---- pictures, to look at
    if (const char* env = std::getenv ("SKWEEPY_B2_SHOTS"))
    {
        const File folder { String (env) };
        folder.createDirectory();
        const auto write = [&folder, ed] (const String& name)
        {
            ed->refreshForTests();
            auto image = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            const auto file = folder.getChildFile (name);
            file.deleteFile();
            FileOutputStream out (file);
            PNGImageFormat png;
            return out.openedOk() && png.writeImageToStream (image, out);
        };
        bool ok = true;
        // Mod 3 to 5: an exciter, a random LFO and a switcher, with a note playing
        setParam (p, pid::mod (2, "type"), (float) mtExciter);
        setParam (p, pid::mod (3, "type"), (float) mtRandom);
        setParam (p, pid::mod (3, "rate"), 6.0f);
        setParam (p, pid::mod (3, "smooth"), 0.3f);
        setParam (p, pid::mod (4, "type"), (float) mtSwitcher);
        setParam (p, pid::mod (4, "rate"), 1.5f);
        setParam (p, pid::mod (4, "every"), 1.0f);
        setParam (p, pid::mod (1, "type"), (float) mtLfo);
        setParam (p, pid::mod (1, "shape"), 1.0f);
        ed->selectTab (5);
        Player t (p);
        t.on (48);
        for (int frame = 0; frame < 120; ++frame) { t.run (1.0 / 30.0);  ed->refreshForTests(); }
        ok = write ("group2_kinds.png") && ok;
        ed->selectTab (4);
        ok = write ("group1_playing.png") && ok;
        ed->selectTab (8);
        ok = write ("group3.png") && ok;
        auto* pill = skweepy::ui::MapButton::findIn (*ed);
        if (pill != nullptr) pill->mouseUp (mapcheck::screen::click (*pill));
        ed->selectTab (5);
        ok = write ("group2_map_open.png") && ok;
        if (pill != nullptr) pill->close();
        ed->selectTab (16);
        ok = write ("trackers.png") && ok;
        ed->selectTab (3 + 3);
        if (auto* more = moreOf (ed->modCard (4))) more->onClick();
        ok = write ("modulators_full_panel.png") && ok;
        ed->showPage (-1);
        t.off (48);
        t.run (0.3);
        say ("pictures of the cards in " + folder.getFullPathName() + (ok ? "" : " (some failed)"));
    }
}

// ---- the MORE panel ------------------------------------------------------------------------------------------------------------------
// A made-up plug-in: two parameters that a page claims, then new ones of every kind that no page knows, as a later version of
// the engine might add them. `extra` adds that many plain values after them.
struct MadeUp final : AudioProcessor
{
    explicit MadeUp (int extra = 0) : state (*this, nullptr, "made_up", layout (extra))  {}
    static AudioProcessorValueTreeState::ParameterLayout layout (int extra)
    {
        AudioProcessorValueTreeState::ParameterLayout l;
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "known_level", 1 }, "Known Level", NormalisableRange<float> (0.0f, 1.0f), 0.5f));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { "known_type", 1 }, "Known Type", StringArray { "One", "Two" }, 0));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "new_amount", 1 }, "New Amount", NormalisableRange<float> (0.0f, 1.0f), 0.25f));
        l.add (std::make_unique<AudioParameterInt> (ParameterID { "new_steps", 1 }, "New Steps", 1, 16, 4));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { "new_shape", 1 }, "New Shape", StringArray { "Sine", "Triangle", "Square" }, 0));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { "new_on", 1 }, "New On", false));
        for (int i = 0; i < extra; ++i)
            l.add (std::make_unique<AudioParameterFloat> (ParameterID { "extra_" + String (i + 1), 1 }, "Extra " + String (i + 1), NormalisableRange<float> (0.0f, 1.0f), 0.0f));
        return l;
    }
    const String getName() const override                  { return "Made Up"; }
    void prepareToPlay (double, int) override              {}
    void releaseResources() override                       {}
    using AudioProcessor::processBlock;
    void processBlock (AudioBuffer<float>&, MidiBuffer&) override {}
    double getTailLengthSeconds() const override           { return 0.0; }
    bool acceptsMidi() const override                      { return false; }
    bool producesMidi() const override                     { return false; }
    AudioProcessorEditor* createEditor() override          { return nullptr; }
    bool hasEditor() const override                        { return false; }
    int getNumPrograms() override                          { return 1; }
    int getCurrentProgram() override                       { return 0; }
    void setCurrentProgram (int) override                  {}
    const String getProgramName (int) override             { return {}; }
    void changeProgramName (int, const String&) override   {}
    void getStateInformation (MemoryBlock&) override       {}
    void setStateInformation (const void*, int) override   {}
    AudioProcessorValueTreeState state;
};

// The MORE panel makes a control for every parameter that no page claims. Today there is none; these checks show that it
// works for the day there is one: on a made-up plug-in first, then in Magpipes' own editor with a few parameters disowned.
inline void moreChecks()
{
    using gui::MoreKind;
    using gui::MorePanel;
    std::cout << "---- the MORE panel: a control for a parameter that no page claims" << std::endl;
    const auto say = [] (const String& s) { std::cout << "      " << s << std::endl; };
    const auto value = [] (AudioProcessorValueTreeState& s, const String& id) { auto* p = s.getParameter (id);  return p->convertFrom0to1 (p->getValue()); };
    // a control is moved the way the mouse would move it; gives true if it was of the kind asked for
    const auto move = [] (Component* c, MoreKind kind)
    {
        if (kind == MoreKind::menu)
        {
            auto* m = dynamic_cast<skweepy::bass::ui::Choice*> (c);
            if (m != nullptr) m->box.setSelectedItemIndex (m->box.getNumItems() - 1, sendNotificationSync);
            return m != nullptr;
        }
        if (kind == MoreKind::toggle)
        {
            auto* b = dynamic_cast<skweepy::bass::ui::ParamButton*> (c);
            if (b != nullptr) b->setToggleState (! b->getToggleState(), sendNotificationSync);
            return b != nullptr;
        }
        auto* k = dynamic_cast<skweepy::bass::ui::Knob*> (c);
        if (k != nullptr) k->slider.setValue (k->slider.getMaximum(), sendNotificationSync);
        return k != nullptr;
    };
    // every control inside the sheet, and none over another
    const auto laidOut = [] (MorePanel& sheet)
    {
        bool ok = true;
        for (int i = 0; i < sheet.numCells(); ++i)
        {
            const auto a = sheet.control (i)->getBounds();
            ok = ok && ! a.isEmpty() && sheet.getLocalBounds().contains (a);
            for (int j = 0; j < i; ++j) ok = ok && ! a.intersects (sheet.control (j)->getBounds());
        }
        return ok;
    };

    {   // the table, on the made-up plug-in
        MadeUp made;
        const auto open = gui::unclaimedParameters (made, { "known_level", "known_type" });
        const auto all = gui::unclaimedParameters (made, {});
        StringArray every;
        for (auto* q : made.getParameters()) every.add (dynamic_cast<AudioProcessorParameterWithID*> (q)->paramID);
        say ("a made-up plug-in with " + String (every.size()) + " parameters, two of them claimed; not claimed: " + open.joinIntoString (" "));
        check (open == StringArray { "new_amount", "new_steps", "new_shape", "new_on" } && all == every && gui::unclaimedParameters (made, every).isEmpty(),
               "the MORE table lists the parameters that no page claims, in the plug-in's order, and none when every one is claimed");

        auto ids = open;
        ids.add ("no_such_parameter");
        const auto rows = gui::moreRows (made.state, ids);
        check (rows.size() == 4 && rows[0].kind == MoreKind::knob && rows[1].kind == MoreKind::knob && rows[2].kind == MoreKind::menu && rows[3].kind == MoreKind::toggle
                   && rows[0].id == "new_amount" && rows[0].label == "new amount" && rows[3].id == "new_on",
               "a value and a whole number get a knob, a list of choices a menu and an on/off a switch; an id that is no parameter gets nothing");

        MorePanel sheet (made.state, rows, 0, MorePanel::sheetsFor ((int) rows.size()));
        sheet.setBounds (sheet.wanted());
        bool kinds = sheet.numCells() == 4 && sheet.ids == open;
        for (int i = 0; i < sheet.numCells() && kinds; ++i) kinds = sheet.kindOf (i) == rows[(size_t) i].kind;
        const bool placed = laidOut (sheet);
        bool moved = kinds;
        if (kinds)
        {
            for (int i = 0; i < 4; ++i) moved = moved && move (sheet.control (i), sheet.kindOf (i));
            moved = moved && std::abs (value (made.state, "new_amount") - 1.0f) < 1.0e-6f && roundToInt (value (made.state, "new_steps")) == 16
                          && roundToInt (value (made.state, "new_shape")) == 2 && value (made.state, "new_on") > 0.5f
                          && std::abs (value (made.state, "known_level") - 0.5f) < 1.0e-6f;
        }
        say ("its sheet: " + String (sheet.numCells()) + " controls in " + String (sheet.getWidth()) + " x " + String (sheet.getHeight())
             + "; turned up: new_amount " + String (value (made.state, "new_amount"), 2) + ", new_steps " + String (roundToInt (value (made.state, "new_steps")))
             + ", new_shape " + String (roundToInt (value (made.state, "new_shape"))) + ", new_on " + String (value (made.state, "new_on") > 0.5f ? 1 : 0));
        check (kinds && placed && moved, "a MORE sheet made for four made-up parameters has two knobs, a menu and a switch, laid out apart, and each one moves its parameter");
    }

    {   // many parameters: several sheets
        MadeUp made (116);                                                           // 4 + 116 = 120 that no page claims
        const auto rows = gui::moreRows (made.state, gui::unclaimedParameters (made, { "known_level", "known_type" }));
        const int sheets = MorePanel::sheetsFor ((int) rows.size());
        StringArray held;
        std::vector<int> counts;
        bool fit = true;
        for (int i = 0; i < sheets; ++i)
        {
            MorePanel sheet (made.state, rows, i, sheets);
            sheet.setBounds (sheet.wanted());
            counts.push_back (sheet.numCells());
            held.addArray (sheet.ids);
            // the card around a sheet adds 36 by 60; the whole of it has to fit the window with room to spare
            fit = fit && laidOut (sheet) && sheet.getWidth() + 36 <= StarEditor::baseWidth - 32 && sheet.getHeight() + 60 <= StarEditor::baseHeight - 200;
        }
        bool whole = held.size() == (int) rows.size();
        for (size_t i = 0; i < rows.size() && whole; ++i) whole = held[(int) i] == rows[i].id;
        check (rows.size() == 120 && sheets == 3 && counts == std::vector<int> { 50, 50, 20 } && whole && fit && MorePanel::sheetsFor (0) == 0 && MorePanel::sheetsFor (50) == 1
                   && MorePanel::sheetsFor (51) == 2,
               "120 parameters make three sheets of 50, 50 and 20 controls, every parameter on one of them, and each sheet fits the window");
    }

    {   // Magpipes' own editor
        StarProcessor p;
        std::unique_ptr<AudioProcessorEditor> base (p.createEditor());
        auto* ed = dynamic_cast<StarEditor*> (base.get());
        check (ed != nullptr, "Magpipes' editor opens for the MORE checks");
        if (ed == nullptr) return;
        const int pages = StarEditor::pageNames().size();
        const auto moreButton = [&]() -> TextButton*
        {
            std::vector<TextButton*> all;
            mapcheck::screen::collect (*ed, all, nullptr);
            for (auto* b : all) if (b->getButtonText() == "MORE") return b;
            return nullptr;
        };
        const auto sheetsIn = [&]                                                  // the MORE sheets, in the order of their pages
        {
            std::vector<MorePanel*> all;
            mapcheck::screen::collect (*ed, all, nullptr);
            return all;
        };
        const auto shown = [&] (Component& c)
        {
            for (auto* q = &c; q != nullptr && q != ed; q = q->getParentComponent()) if (! q->isVisible()) return false;
            return true;
        };
        // MORE is as it should be for a list of parameters: they are on its sheets and no others are, there are just the
        // sheets they need, and the MORE button is there when a sheet is and not otherwise
        const auto inOrder = [&] (const StringArray& wanted)
        {
            const auto sheets = sheetsIn();
            const int needed = MorePanel::sheetsFor (wanted.size());
            auto* button = moreButton();
            int controls = 0;
            for (auto* sh : sheets) controls += sh->numCells();
            return ed->moreParameters() == wanted && ed->pageCount() == pages + needed && (int) sheets.size() == needed && controls == wanted.size()
                   && (button != nullptr) == (needed > 0) && (button == nullptr || shown (*button));
        };

        // as the editor comes: the parameters that the pages do not claim, and nothing else
        const int controlsWere = ed->countControls();
        const auto unplaced = gui::unclaimedParameters (p, ed->pageParameters());
        say (String (ed->pageParameters().size()) + " parameters have their place on the pages; with no place of their own, on the MORE sheets: "
             + (unplaced.isEmpty() ? String ("none, so there is no MORE sheet and no MORE button") : String (unplaced.size()) + " (" + unplaced.joinIntoString (" ") + ")"));
        ed->showPage (pages);
        const bool firstSheet = ed->currentPage() == (unplaced.isEmpty() ? -1 : pages);
        ed->showPage (-1);
        check (inOrder (unplaced) && firstSheet && controlsWere == ed->pageParameters().size() + unplaced.size(),
               "the MORE sheets hold the parameters that have no place on a page, and no others; with none of those there is no sheet and no MORE button");

        // four parameters, one of each kind, as if no page had a control for them
        const StringArray disowned { pid::fil ("cutoff"), "unison", pid::osc (1, "table"), pid::osc (2, "on") };
        auto pretended = ed->pageParameters();
        for (const auto& id : disowned) pretended.removeString (id);
        const auto wanted = gui::unclaimedParameters (p, pretended);                  // those four, and any that had no place before
        ed->pretendUnclaimedForTests (disowned);
        ed->refreshForTests();
        const auto sheets = sheetsIn();
        struct Spot { MorePanel* sheet = nullptr;  int page = -1, cell = -1; };
        const auto spotOf = [&] (const String& id)
        {
            Spot at;
            for (size_t s = 0; s < sheets.size(); ++s)
                for (int i = 0; i < sheets[s]->numCells(); ++i)
                    if (sheets[s]->ids[i] == id) at = { sheets[s], pages + (int) s, i };
            return at;
        };
        bool listed = wanted.size() == unplaced.size() + disowned.size();
        int knobs = 0, menus = 0, switches = 0;
        for (const auto& id : disowned)
        {
            const auto at = spotOf (id);
            listed = listed && at.sheet != nullptr;
            if (at.sheet != nullptr) { const auto k = at.sheet->kindOf (at.cell);  (k == MoreKind::knob ? knobs : k == MoreKind::menu ? menus : switches)++; }
        }
        auto* button = moreButton();
        say ("disowned: " + disowned.joinIntoString (" ") + "; on the MORE sheets now: " + ed->moreParameters().joinIntoString (" "));
        check (listed && inOrder (wanted) && button != nullptr && ed->currentPage() == -1 && knobs == 2 && menus == 1 && switches == 1
                   && ed->getLocalBounds().contains (ed->getLocalArea (button, button->getLocalBounds())),
               "a parameter that no page claims gets a control on a MORE sheet (a knob, a menu or a switch, by its kind), and a MORE button shows on the hull");
        if (listed && button != nullptr)
        {
            button->onClick();
            ed->refreshForTests();
            bool opens = ed->currentPage() == pages && shown (*sheets[0]);
            for (size_t s = 0; s < sheets.size(); ++s)                              // every sheet opens as a pop-up of its own, inside the window
            {
                ed->showPage (pages + (int) s);
                opens = opens && ed->currentPage() == pages + (int) s && shown (*sheets[s]) && laidOut (*sheets[s])
                              && ed->getLocalBounds().contains (ed->getLocalArea (sheets[s], sheets[s]->getLocalBounds()));
                for (size_t other = 0; other < sheets.size(); ++other) opens = opens && (other == s || ! shown (*sheets[other]));
            }
            check (opens, "the MORE button opens the first sheet as one more pop-up, and every sheet opens with its controls laid out inside the window");

            bool moved = true;
            for (const auto& id : disowned)
            {
                const auto at = spotOf (id);
                ed->showPage (at.page);
                moved = moved && shown (*at.sheet->control (at.cell)) && move (at.sheet->control (at.cell), at.sheet->kindOf (at.cell));
            }
            const auto raw = [&p] (const String& id) { return p.apvts.getRawParameterValue (id)->load(); };
            moved = moved && raw (pid::fil ("cutoff")) > 19000.0f && roundToInt (raw ("unison")) == roundToInt (p.apvts.getParameterRange ("unison").end)
                          && roundToInt (raw (pid::osc (1, "table"))) == roundToInt (p.apvts.getParameterRange (pid::osc (1, "table")).end) && raw (pid::osc (2, "on")) > 0.5f;
            const auto have = ed->controlledParameters();
            StringArray missing;
            for (auto* prm : p.getParameters())
                if (auto* w = dynamic_cast<AudioProcessorParameterWithID*> (prm); w != nullptr && ! have.contains (w->paramID)) missing.add (w->paramID);
            say ("moved on the MORE sheet: cutoff " + String (raw (pid::fil ("cutoff")), 0) + " Hz, unison " + String (roundToInt (raw ("unison")))
                 + ", oscillator 2 table " + String (roundToInt (raw (pid::osc (1, "table")))) + ", oscillator 3 " + (raw (pid::osc (2, "on")) > 0.5f ? "on" : "off"));
            check (moved && missing.isEmpty() && ed->countControls() == controlsWere,
                   "each control on the MORE sheet moves its parameter, and every parameter still has a control (" + String (ed->countControls()) + ")");

            // the MAP reaches a MORE control like any other: a modulator dropped on the knob is connected to its parameter
            auto& m = p.modMap;
            int route = -1;
            const auto cutoff = spotOf (pid::fil ("cutoff"));
            ed->showPage (cutoff.page);
            auto* knob = cutoff.sheet->control (cutoff.cell);
            if (auto* pill = skweepy::ui::MapButton::findIn (*ed))
            {
                pill->mouseUp (mapcheck::screen::click (*pill));
                if (auto* panel = pill->getPanel())
                {
                    auto* host = panel->getParentComponent();
                    const auto at = host->getLocalPoint (knob, knob->getLocalBounds().getCentre());
                    if (panel->getBounds().contains (at)) panel->moveTo ({ at.x > host->getWidth() / 2 ? 4 : host->getWidth(), at.y > host->getHeight() / 2 ? 4 : host->getHeight() });
                    route = panel->dropAt (m.numOwnSources(), at);
                }
                pill->close();
            }
            check (route >= 0 && m.route (route).param == m.indexOf (pid::fil ("cutoff")) && ed->currentPage() == cutoff.page,
                   "a MAP modulator dropped on a MORE knob is connected to that knob's parameter");
            m.clear();

            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 0.5f);
            check (img.isValid(), "the editor draws with the MORE sheet open");
        }

        // and when the pages claim them again, MORE is as it was
        ed->pretendUnclaimedForTests ({});
        ed->refreshForTests();
        check (inOrder (unplaced) && ed->currentPage() == -1 && ed->countControls() == controlsWere,
               "when the pages claim those parameters again MORE is as it was before, and the main screen shows");
    }
}

// ---- B3: arcs on the knobs, and dragging a modulator onto one ---------------------------------------------------------------------------
// The table that says which engine a drop goes to (StarAssign.h), drops through the editor (assign: as if a tab were dropped on
// the control), the arcs' depth, menu and armed click. SKWEEPY_B3_SHOTS=folder writes pictures of arcs on several knobs.
namespace arcs
{
    // how bright a sound is over time: the level of its slope against its level, in windows of `win` samples
    inline std::vector<float> brightness (const AudioBuffer<float>& b, double from, int win = 1024)
    {
        std::vector<float> v;
        const float* x = b.getReadPointer (0);
        for (int s = roundToInt (from * sr); s + win <= b.getNumSamples(); s += win)
        {
            double e = 0.0, d = 0.0;
            for (int i = s + 1; i < s + win; ++i) { e += (double) x[i] * x[i];  const double q = (double) x[i] - x[i - 1];  d += q * q; }
            v.push_back (e > 1.0e-12 ? (float) std::sqrt (d / e) : 0.0f);
        }
        return v;
    }
    inline float spread (const std::vector<float>& v)
    {
        float lo = 1.0e9f, hi = 0.0f;
        for (auto x : v) { lo = jmin (lo, x);  hi = jmax (hi, x); }
        return lo > 0.0f ? hi / lo : 0.0f;
    }
    inline int rowsWith (StarProcessor& p, int source, int dest)
    {
        int n = 0;
        for (int i = 0; i < numSlots; ++i) if (roundToInt (getParam (p, pid::slot (i, "src"))) == source && roundToInt (getParam (p, pid::slot (i, "dst"))) == dest) ++n;
        return n;
    }
    inline int rowsUsed (StarProcessor& p)
    {
        int n = 0;
        for (int i = 0; i < numSlots; ++i) if (roundToInt (getParam (p, pid::slot (i, "src"))) != 0 && roundToInt (getParam (p, pid::slot (i, "dst"))) != 0) ++n;
        return n;
    }
    inline std::vector<float> matrixValues (StarProcessor& p)
    {
        std::vector<float> v;
        for (int i = 0; i < numSlots; ++i) for (const char* w : { "src", "dst", "amt", "via" }) v.push_back (getParam (p, pid::slot (i, w)));
        return v;
    }
    inline int mapRoute (StarProcessor& p, int mapSource, const String& id)
    {
        const int param = p.modMap.indexOf (id);
        for (int r = 0; r < skweepy::map::maxRoutes; ++r)
            if (p.modMap.route (r).kind == skweepy::map::mod && p.modMap.route (r).source == mapSource && p.modMap.route (r).param == param) return r;
        return -1;
    }
    inline int mapRoutesOn (StarProcessor& p, const String& id)
    {
        int n = 0;
        const int param = p.modMap.indexOf (id);
        for (int r = 0; r < skweepy::map::maxRoutes; ++r) if (p.modMap.route (r).kind != skweepy::map::none && p.modMap.route (r).param == param) ++n;
        return n;
    }
}

inline void assignChecks()
{
    std::cout << "---- B3: arcs on the knobs, and dragging a modulator onto one" << std::endl;
    const auto say = [] (const String& s) { std::cout << "      " << s << std::endl; };
    constexpr int lfo5 = sMod1 + 4;                            // Mod 5, made an LFO below

    // ---- the table: every destination has a knob, and travelOf moves each by destScale in the parameter's own units
    {
        StarProcessor p;
        std::vector<int> knobs ((size_t) numDests, 0);
        StringArray wrong, unknown;
        int mapped = 0;
        for (const auto& [id, t] : assign::targets())
        {
            auto* prm = dynamic_cast<RangedAudioParameter*> (p.apvts.getParameter (String (id)));
            if (prm == nullptr) { unknown.add (String (id));  continue; }
            if (t.dest <= dNone || t.dest >= numDests) { wrong.add (String (id) + " (no destination)");  continue; }
            ++knobs[(size_t) t.dest];
            ++mapped;
            if (assign::destOfParam (id) != t.dest) wrong.add (String (id) + " (destOfParam)");
            // a base value inside the range, away from zero (the cutoff, a rate, a ratio and the level multiply)
            const auto& r = prm->getNormalisableRange();
            const float base = jmax (r.convertFrom0to1 (0.4f), r.start + 0.1f * (r.end - r.start), 0.05f);
            const float amt = 0.1f, scale = destScale (t.dest), to = assign::travelOf (t.dest, t.way, amt, base);
            float sum = 0.0f;                                      // what the engine adds, worked back from where the knob would stand
            switch (t.way)
            {
                case assign::wayAdd:          sum = to - base;  break;
                case assign::wayOctaves:      sum = (to - base) * 12.0f;  break;
                case assign::wayTimesOctaves: sum = std::log2 (to / base);  break;
                case assign::wayTimesSemis:   sum = 12.0f * std::log2 (to / base);  break;
                case assign::wayGain:         sum = to / base - 1.0f;  break;
            }
            const float back = assign::amountForTravel (t.dest, t.way, base, to);
            bool ok = std::abs (sum - amt * scale) < 1.0e-3f * jmax (1.0f, scale) && std::abs (assign::travelOf (t.dest, t.way, 0.0f, base) - base) < 1.0e-6f
                      && std::abs (back - amt) < 1.0e-4f;
            // and the units agree: semitones for a pitch, cents for fine tuning, Hz where the engine multiplies by octaves
            const auto unit = prm->getText (prm->getValue(), 32);
            if (t.way == assign::wayAdd && scale == 24.0f && dynamic_cast<AudioParameterFloat*> (prm) != nullptr) ok = ok && unit.endsWith ("st");
            if (t.way == assign::wayAdd && scale == 100.0f) ok = ok && unit.endsWith ("ct");
            if (t.way == assign::wayTimesOctaves) ok = ok && unit.endsWithIgnoreCase ("Hz");
            if (t.way == assign::wayAdd && scale == 1.0f) ok = ok && unit.endsWith ("%");
            if (! ok) wrong.add (String (id));
        }
        StringArray bare;
        for (int d = dNone + 1; d < numDests; ++d) if (knobs[(size_t) d] == 0) bare.add (String (destNames()[(size_t) d]));
        int dests = 0;
        for (auto* q : p.getParameters())
            if (auto* w = dynamic_cast<AudioProcessorParameterWithID*> (q); w != nullptr && assign::destOfParam (w->paramID.toStdString()) != dNone) ++dests;
        say (String (mapped) + " parameters have a matrix destination (" + String (numDests - 1) + " destinations)");
        if (! bare.isEmpty()) say ("^ no knob reaches: " + bare.joinIntoString (", "));
        if (! wrong.isEmpty() || ! unknown.isEmpty()) say ("^ wrong: " + wrong.joinIntoString (", ") + (unknown.isEmpty() ? String() : "; not parameters: " + unknown.joinIntoString (", ")));
        check (bare.isEmpty() && wrong.isEmpty() && unknown.isEmpty() && dests == mapped && assign::destOfParam ("amp_attack") == dNone && assign::destOfParam ("fil_type") == dNone,
               "destOfParam reaches every matrix destination from a real knob, and travelOf moves each by destScale in the knob's own units "
               "(semitones, cents, octaves of Hz, 0..1), and amountForTravel brings it back");
    }

    StarProcessor p;
    std::unique_ptr<AudioProcessorEditor> base (p.createEditor());
    auto* ed = dynamic_cast<StarEditor*> (base.get());
    check (ed != nullptr, "arcs: Magpipes' editor opens");
    if (ed == nullptr) return;
    setParam (p, pid::mod (4, "type"), (float) mtLfo);
    setParam (p, pid::mod (4, "rate"), 4.0f);
    setParam (p, pid::fil ("cutoff"), 400.0f);
    setParam (p, pid::fil ("res"), 0.1f);
    ed->refreshForTests();

    // ---- LFO 5 dropped on the cutoff knob: one matrix row, and a note's brightness moves
    const auto listen = [&p]
    {
        Player t (p);
        t.on (48, 110);  t.run (1.6);
        return arcs::spread (arcs::brightness (t.out, 0.3));
    };
    const float still = listen();
    const int usedBefore = arcs::rowsUsed (p);
    auto* cutoffKnob = dynamic_cast<gui::ArcKnob*> (ed->controlFor (pid::fil ("cutoff")));
    const int first = ed->assign (lfo5, pid::fil ("cutoff"));
    ed->refreshForTests();
    int row = -1;
    for (int i = 0; i < numSlots; ++i) if (roundToInt (getParam (p, pid::slot (i, "src"))) == lfo5) row = i;
    const float amount = row >= 0 ? getParam (p, pid::slot (row, "amt")) : 0.0f;
    const float moving = listen();
    say ("LFO 5 on the cutoff (400 Hz): matrix row " + String (row + 1) + ", amount " + String (amount, 3) + " (" + String (amount * destScale (dCutoff), 2)
         + " octaves); the note's brightness swings " + String (still, 2) + "x without it, " + String (moving, 2) + "x with it");
    check (cutoffKnob != nullptr && first == gui::assignPerVoice && arcs::rowsWith (p, lfo5, dCutoff) == 1 && arcs::rowsUsed (p) == usedBefore + 1
               && amount > 0.05f && amount <= 1.0f && ed->assignmentsOn (pid::fil ("cutoff")) == 1 && arcs::mapRoutesOn (p, pid::fil ("cutoff")) == 0,
           "assign (LFO 5, \"fil_cutoff\"), dropped on the cutoff knob, writes one matrix row (LFO 5 to Filter Cutoff) and the knob shows one arc");
    check (moving > 1.3f && moving > still * 1.2f, "and a rendered note's brightness then moves with the LFO");
    {   // the starting depth: 25 % of the knob's travel
        auto* prm = gui::rangedParam (p, pid::fil ("cutoff"));
        const auto on = gui::arcsOn (p, pid::fil ("cutoff"));
        const float reach = on.size() == 1 ? gui::arcEnd (*prm, pid::fil ("cutoff"), on[0]) - prm->getValue() : 0.0f;
        check (std::abs (reach - 0.25f) < 0.01f, "the new arc starts at +25 % of the knob's travel (" + String (reach * 100.0f, 1) + " %)");
    }

    // ---- a second drop reuses the row (and keeps the depth the player gave it)
    setParam (p, pid::slot (row, "amt"), 0.5f);
    const int again = ed->assign (lfo5, pid::fil ("cutoff"));
    check (again == gui::assignPerVoice && arcs::rowsWith (p, lfo5, dCutoff) == 1 && arcs::rowsUsed (p) == usedBefore + 1 && std::abs (getParam (p, pid::slot (row, "amt")) - 0.5f) < 1.0e-4f,
           "a second drop of LFO 5 on the cutoff reuses its row: still one row, with the depth it had");

    // ---- a knob with no matrix destination gets a whole-synth route in the MAP
    const int rowsNow = arcs::rowsUsed (p);
    ed->selectTab (2);                                         // the amp envelope's card: its attack knob is on the screen
    ed->refreshForTests();
    const bool attackShown = dynamic_cast<gui::ArcKnob*> (ed->controlFor (pid::amp ("attack"))) != nullptr;
    const int wholeSynth = ed->assign (lfo5, pid::amp ("attack"));
    const int r = arcs::mapRoute (p, lfo5 - 1, pid::amp ("attack"));
    check (attackShown && wholeSynth == gui::assignWholeSynth && r >= 0 && std::abs (p.modMap.route (jmax (0, r)).amount - 0.25f) < 1.0e-5f && arcs::rowsUsed (p) == rowsNow
               && ed->assignmentsOn (pid::amp ("attack")) == 1,
           "assign (LFO 5, \"amp_attack\") makes a MAP route (LFO 5 to Amp Attack, 25 %) and no matrix row: the attack has no matrix destination");

    // ---- a drop on a menu or a switch is refused
    {
        const auto before = arcs::matrixValues (p);
        const int menu = ed->assign (lfo5, pid::fil ("type")), onOff = ed->assign (lfo5, pid::osc (0, "on"));
        const auto said = ed->assignMessage();
        check (menu == gui::assignRefused && onOff == gui::assignRefused && arcs::matrixValues (p) == before && arcs::mapRoutesOn (p, pid::fil ("type")) == 0
                   && arcs::mapRoutesOn (p, pid::osc (0, "on")) == 0 && said.contains ("menu or a switch"),
               "a drop on a menu (filter type) or a switch (oscillator 1 on) is refused, nothing is written, and the screen says why");
    }

    // ---- dragging the arc sets the depth; the menu turns it round and removes it
    if (cutoffKnob != nullptr)
    {
        setParam (p, pid::slot (row, "amt"), 0.2f);
        ed->refreshForTests();
        const bool dragged = cutoffKnob->dragArcForTests (0, 40.0f);
        const float up = getParam (p, pid::slot (row, "amt"));
        cutoffKnob->dragArcForTests (0, -200.0f);
        const float down = getParam (p, pid::slot (row, "amt"));
        check (dragged && up > 0.25f && up < 0.5f && down < 0.0f, "dragging the cutoff's arc up deepens it (0.20 to " + String (up, 3) + "), and down through zero turns it round (" + String (down, 3) + ")");
        auto on = gui::arcsOn (p, pid::fil ("cutoff"));
        if (! on.empty()) cutoffKnob->menuAction (on[0], gui::ArcControl::itemInvert);
        const float turned = getParam (p, pid::slot (row, "amt"));
        on = gui::arcsOn (p, pid::fil ("cutoff"));
        if (! on.empty()) cutoffKnob->menuAction (on[0], gui::ArcControl::itemVia0 + sVelocity);
        const bool via = roundToInt (getParam (p, pid::slot (row, "via"))) == sVelocity;
        on = gui::arcsOn (p, pid::fil ("cutoff"));
        if (! on.empty()) cutoffKnob->menuAction (on[0], gui::ArcControl::itemRemove);
        check (std::abs (turned + down) < 1.0e-4f && via && arcs::rowsWith (p, lfo5, dCutoff) == 0 && arcs::rowsUsed (p) == usedBefore,
               "the arc's menu turns it round, scales it by a second source (Velocity) and removes it (the row is free again)");
    }
    if (auto* attack = dynamic_cast<gui::ArcKnob*> (ed->controlFor (pid::amp ("attack"))); attack != nullptr && r >= 0)
    {
        attack->dragArcForTests (0, 20.0f);
        const float deeper = p.modMap.route (r).amount;
        attack->menuAction (gui::arcsOn (p, pid::amp ("attack"))[0], gui::ArcControl::itemRemove);
        check (deeper > 0.3f && deeper < 0.4f && arcs::mapRoute (p, lfo5 - 1, pid::amp ("attack")) < 0, "a whole-synth arc drags (25 % to " + String (deeper * 100.0f, 1) + " %) and its menu removes the MAP route");
    }

    // ---- armed: click a tab's handle, then click knobs
    {
        ed->armSource (lfo5);
        const bool armedOk = ed->armedSource() == lfo5 && ed->assignMessage().contains ("LFO 5");
        const bool clicked = ed->clickControl (pid::fil ("res"));
        const int resRows = arcs::rowsWith (p, lfo5, dRes);
        ed->armSource (lfo5);                                  // its handle again: put down
        const bool down = ed->armedSource() == 0;
        const int before = arcs::rowsUsed (p);
        ed->clickControl (pid::fil ("mix"));                   // nothing armed: a click is only a click
        check (armedOk && clicked && resRows == 1 && down && arcs::rowsUsed (p) == before && arcs::rowsWith (p, lfo5, dFilMix) == 0,
               "clicking LFO 5's handle arms it; a click on the resonance knob then connects it (one row); clicking the handle again puts it down, and a click is only a click");
    }

    // ---- the dot: the newest note's value rides the arc
    if (auto* res = dynamic_cast<gui::ArcKnob*> (ed->controlFor (pid::fil ("res"))))
    {
        auto* prm = gui::rangedParam (p, pid::fil ("res"));
        Player t (p);
        t.on (48);
        float most = 0.0f;
        for (int i = 0; i < 20; ++i) { t.run (0.025);  most = jmax (most, std::abs (res->dotForTests() - prm->getValue())); }
        t.off (48);
        check (most > 0.05f, "while a note plays the resonance knob's dot moves along its arc with LFO 5 (" + String (most * 100.0f, 1) + " % of its travel at most)");
    }

    // ---- the 33rd per-voice drop is refused
    {
        std::set<int> taken;
        for (int i = 0; i < numSlots; ++i) if (roundToInt (getParam (p, pid::slot (i, "src"))) == lfo5) taken.insert (roundToInt (getParam (p, pid::slot (i, "dst"))));
        StringArray spare;
        for (auto* q : p.getParameters())
            if (auto* w = dynamic_cast<AudioProcessorParameterWithID*> (q))
            {
                const int d = assign::destOfParam (w->paramID.toStdString());
                if (d != dNone && taken.insert (d).second) spare.add (w->paramID);
            }
        int i = 0;
        while (arcs::rowsUsed (p) < numSlots && i < spare.size()) ed->assign (lfo5, spare[i++]);
        const auto full = arcs::matrixValues (p);
        const int last = i < spare.size() ? ed->assign (lfo5, spare[i]) : -1;
        say ("rows filled by dropping LFO 5 on " + String (i) + " more knobs; the next drop, on " + spare[i] + ": " + ed->assignMessage());
        check (arcs::rowsUsed (p) == numSlots && last == gui::assignRefused && arcs::matrixValues (p) == full && ed->assignMessage().contains ("32"),
               "with all 32 rows in use the 33rd per-voice drop is refused, nothing changes, and the screen says the rows are full");
        // a knob for the whole synth still takes one: the MAP is another engine
        check (ed->assign (lfo5, pid::amp ("decay")) == gui::assignWholeSynth, "with the matrix full a knob without a destination still takes a whole-synth route");
    }

    // ---- pictures, to look at
    if (const char* env = std::getenv ("SKWEEPY_B3_SHOTS"))
    {
        const File folder { String (env) };
        folder.createDirectory();
        StarProcessor q;
        q.loadFactoryPreset (5);
        std::unique_ptr<AudioProcessorEditor> other (q.createEditor());
        auto* e2 = dynamic_cast<StarEditor*> (other.get());
        const auto write = [&folder] (StarEditor* e, const String& name, Rectangle<int> area = {}, float scale = 1.0f)
        {
            e->refreshForTests();
            auto image = e->createComponentSnapshot (area.isEmpty() ? e->getLocalBounds() : area, true, scale);
            const auto file = folder.getChildFile (name);
            file.deleteFile();
            FileOutputStream out (file);
            PNGImageFormat png;
            return out.openedOk() && png.writeImageToStream (image, out);
        };
        bool ok = e2 != nullptr;
        if (e2 != nullptr)
        {
            setParam (q, pid::mod (4, "type"), (float) mtLfo);
            setParam (q, pid::mod (4, "rate"), 1.3f);
            setParam (q, pid::mod (2, "type"), (float) mtRandom);
            setParam (q, pid::mod (2, "rate"), 5.0f);
            e2->assign (lfo5, pid::fil ("cutoff"), 0.35f);
            e2->assign (sMod1 + 0, pid::fil ("cutoff"), -0.2f);
            e2->assign (sPerf1, pid::fil ("cutoff"), 0.12f);
            e2->assign (sMacro1, pid::fil ("cutoff"), 0.1f);
            e2->assign (sMod1 + 2, pid::fil ("res"), 0.3f);
            e2->assign (lfo5, pid::osc (0, "pos"), 0.25f);
            e2->assign (sMod1 + 1, pid::osc (1, "pos"), -0.3f);
            e2->assign (sTrack1, pid::osc (0, "level"), -0.4f);
            e2->assign (sVelocity, pid::amp ("pan"), 0.5f);
            e2->assign (sMod1 + 2, pid::noise (0, "level"), 0.4f);
            e2->assign (lfo5, "glide", 0.3f);
            e2->assign (sMod1 + 2, pid::amp ("attack"), 0.3f);
            e2->assign (lfo5, pid::amp ("release"), -0.25f);
            e2->assign (sModWheel, pid::fx (0, "mix"), 0.3f);
            e2->assign (sMod1 + 2, pid::mod (4, "rate"), 0.2f);
            e2->assign (sMacro1 + 1, pid::mod (4, "level"), -0.3f);
            e2->assign (sAmpEnv, pid::mod (2, "rate"), 0.25f);
            Player t (q);
            t.on (48);  t.on (55);
            for (int frame = 0; frame < 25; ++frame) { t.run (1.0 / 30.0);  e2->refreshForTests(); }
            ok = write (e2, "arcs_frame.png") && ok;
            ok = write (e2, "arcs_filter_2x.png", e2->frameArea ("top row").withTrimmedLeft (580).withWidth (440), 2.0f) && ok;
            e2->armSource (lfo5);
            ok = write (e2, "armed_lfo5.png") && ok;
            e2->armSource (lfo5);
            e2->selectTab (3 + 4);                             // Mod 3 to 5: arcs on the cards' knobs too
            ok = write (e2, "arcs_mod_cards.png") && ok;
            t.off (48);  t.off (55);
        }
        say ("pictures of arcs in " + folder.getFullPathName() + (ok ? "" : " (some failed)"));
    }
}

// ---- B4: the oscillator section in full ---------------------------------------------------------------------------------------------------
// The section's three views (PAIR, TABLE, ALL), the eight badges (badge 5 puts oscillator 5 on the left deck), every oscillator
// parameter within reach, the sub-options and Bend's three-way side switch, the PM buttons, the filter's response picture, and the
// controls that had no place of their own before (oscillator, PM, noise, pitch, insert and effect controls) each on its section,
// where a MAP drop and a dragged modulator reach it. SKWEEPY_B4_SHOTS=folder writes pictures of each view into that folder.
inline void oscSectionChecks()
{
    std::cout << "---- B4: the oscillator section in full" << std::endl;
    const auto say = [] (const String& s) { std::cout << "      " << s << std::endl; };
    StarProcessor p;
    p.loadFactoryPreset (3);
    std::unique_ptr<AudioProcessorEditor> base (p.createEditor());
    auto* ed = dynamic_cast<StarEditor*> (base.get());
    std::vector<gui::TopRow*> rows;
    if (ed != nullptr) mapcheck::screen::collect (*ed, rows, nullptr);
    check (ed != nullptr && rows.size() == 1, "B4: the editor opens with its top row");
    if (ed == nullptr || rows.size() != 1) return;
    ed->refreshForTests();
    auto& top = *rows[0];
    auto& osc = top.osc;
    const auto shown = [ed] (Component& c)
    {
        for (auto* q = &c; q != nullptr && q != ed; q = q->getParentComponent()) if (! q->isVisible()) return false;
        return true;
    };
    const auto areaOf = [ed] (Component& c) { return ed->getLocalArea (&c, c.getLocalBounds()); };
    const auto refresh = [&] { top.tick();  ed->refreshForTests(); };
    // which oscillators the section shows a control of this kind for (its id without the "oN_")
    const auto showing = [&] (const char* what)
    {
        Array<int> ks;
        for (int k = 0; k < numWt; ++k) if (auto* c = osc.shownControlFor (pid::osc (k, what)); c != nullptr && shown (*c)) ks.add (k);
        return ks;
    };
    const auto names = [] (const Array<int>& ks) { StringArray s;  for (int k : ks) s.add (String (k + 1));  return "{" + s.joinIntoString (" ") + "}"; };

    // ---- as it opens: the PAIR view, oscillators 1 and 2 on the decks
    check (osc.view() == gui::OscSection::viewPair && osc.onDeck (0) == 0 && osc.onDeck (1) == 1 && showing ("pos") == Array<int> { 0, 1 },
           "the oscillator section opens in the PAIR view with oscillators 1 and 2 on the decks (positions shown for " + names (showing ("pos")) + ")");

    // ---- badge 5, clicked as the mouse would, puts oscillator 5 on the left deck; badge 6 puts 6 on the right
    {
        std::vector<gui::OscBadges*> badges;
        mapcheck::screen::collect (osc, badges, nullptr);
        bool five = false, six = false;
        if (badges.size() == 1)
        {
            auto& b = *badges[0];
            const auto clickBadge = [&b] (int k)
            {
                const Point<float> at ((float) b.getWidth() * ((float) k + 0.5f) / (float) numWt, (float) b.getHeight() * 0.5f);
                b.mouseUp (mapcheck::screen::mouse (b, at, at, false));
            };
            const float middle = (float) areaOf (osc).getCentreX();
            const auto side = [&] (int k) { auto* c = osc.shownControlFor (pid::osc (k, "pos"));  return c == nullptr ? 0 : (float) areaOf (*c).getCentreX() < middle ? -1 : 1; };
            clickBadge (4);
            refresh();
            five = osc.onDeck (0) == 4 && osc.onDeck (1) == 1 && showing ("pos") == Array<int> { 1, 4 } && side (4) == -1 && side (1) == 1;
            say ("after badge 5: decks " + String (osc.onDeck (0) + 1) + " | " + String (osc.onDeck (1) + 1) + ", positions shown for " + names (showing ("pos")));
            clickBadge (5);
            refresh();
            six = osc.onDeck (0) == 4 && osc.onDeck (1) == 5 && showing ("pos") == Array<int> { 4, 5 } && side (4) == -1 && side (5) == 1;
        }
        check (five, "badge 5 puts oscillator 5 on the left deck (oscillator 2 stays on the right)");
        check (six, "badge 6 then puts oscillator 6 on the right deck, and 5 stays on the left");
    }

    // ---- the views: each shows the right controls
    const StringArray onDeck { "on", "table", "oct", "semi", "fine", "key", "pos", "level", "pm1", "aux", "pm2", "mode", "rev", "inv", "interp", "strong", "a", "b", "filter" };
    {
        osc.put (2);  osc.put (3);
        osc.setView (gui::OscSection::viewPair);
        refresh();
        StringArray missing;
        for (int k : { 2, 3 }) for (const auto& w : onDeck) if (auto* c = osc.shownControlFor (pid::osc (k, w.toRawUTF8())); c == nullptr || ! shown (*c)) missing.add (pid::osc (k, w.toRawUTF8()));
        std::vector<gui::TablePic*> pics;
        mapcheck::screen::collect (osc, pics, nullptr);
        int picsShown = 0;
        for (auto* q : pics) if (shown (*q)) ++picsShown;
        if (! missing.isEmpty()) say ("^ not on the decks: " + missing.joinIntoString (" "));
        check (missing.isEmpty() && showing ("pos") == Array<int> { 2, 3 } && showing ("level") == Array<int> { 2, 3 } && picsShown == 0
                   && dynamic_cast<gui::ArcKnob*> (osc.shownControlFor (pid::osc (2, "pos"))) != nullptr && dynamic_cast<gui::ArcFader*> (osc.shownControlFor (pid::osc (2, "level"))) != nullptr,
               "PAIR: the two decks show their oscillators' " + String (onDeck.size()) + " controls each (a Position knob, a Level fader, the PM buttons, the mode and its sub-options), and no other oscillator's");

        // the views are chosen with the switch in the header, clicked as the mouse would
        std::vector<gui::ViewSwitch*> switches;
        mapcheck::screen::collect (osc, switches, nullptr);
        bool switched = false;
        if (switches.size() == 1)
        {
            auto& vs = *switches[0];
            const Point<float> at ((float) vs.getWidth() * 1.5f / 3.0f, (float) vs.getHeight() * 0.5f);
            vs.mouseUp (mapcheck::screen::mouse (vs, at, at, false));
            switched = osc.view() == gui::OscSection::viewTable;
        }
        refresh();
        pics.clear();
        mapcheck::screen::collect (osc, pics, nullptr);
        picsShown = 0;
        for (auto* q : pics) if (shown (*q)) ++picsShown;
        const bool tableOk = switched && osc.tableShows() == 3 && picsShown == 1 && showing ("pos") == Array<int> { 3 } && showing ("level") == Array<int> { 3 }
                             && dynamic_cast<gui::ArcFader*> (osc.shownControlFor (pid::osc (3, "pos"))) != nullptr && showing ("a").isEmpty() && showing ("mode") == Array<int> { 3 };
        say ("TABLE: frames of oscillator " + String (osc.tableShows() + 1) + ", position faders shown for " + names (showing ("pos")));
        check (tableOk, "TABLE (chosen with the header's switch): one oscillator's stacked frames, its Position and Level as faders, and no deck");
        osc.put (6);
        refresh();
        check (osc.tableShows() == 6 && showing ("pos") == Array<int> { 6 } && osc.onDeck (0) == 6, "TABLE: a badge shows that oscillator's table (badge 7: oscillator 7, which is also put on the left deck)");

        osc.setView (gui::OscSection::viewAll);
        refresh();
        Array<int> every;
        for (int k = 0; k < numWt; ++k) every.add (k);
        pics.clear();
        mapcheck::screen::collect (osc, pics, nullptr);
        picsShown = 0;
        for (auto* q : pics) if (shown (*q)) ++picsShown;
        std::vector<gui::MiniWave*> waves;
        mapcheck::screen::collect (osc, waves, nullptr);
        int wavesShown = 0;
        for (auto* q : waves) if (shown (*q)) ++wavesShown;
        check (showing ("pos") == every && showing ("level") == every && showing ("on") == every && showing ("a").isEmpty() && picsShown == 0 && wavesShown == numWt,
               "ALL: eight strips, each with its on switch, its wave, Position and Level, and nothing of the decks");
        bool backToPair = false;
        for (auto* w : waves)
            if (shown (*w) && osc.shownControlFor (pid::osc (4, "pos")) != nullptr && areaOf (*w).getCentreX() == areaOf (*osc.shownControlFor (pid::osc (4, "pos"))).getCentreX())
            {
                w->onClick();
                refresh();
                backToPair = osc.view() == gui::OscSection::viewPair && osc.onDeck (0) == 4 && showing ("pos").contains (4);
            }
        check (backToPair, "ALL: a click on oscillator 5's wave goes back to the decks with oscillator 5 on the left one");
    }

    // ---- nothing overlaps and nothing sticks out, in each view and across the top row
    {
        const auto leaves = [&] (Component& in)
        {
            std::vector<Component*> all, out;
            mapcheck::screen::collect (in, all, nullptr);
            for (auto* c : all)
            {
                const bool control = dynamic_cast<Slider*> (c) != nullptr || dynamic_cast<ComboBox*> (c) != nullptr || dynamic_cast<Button*> (c) != nullptr
                                     || dynamic_cast<gui::ArcControl*> (c) != nullptr || dynamic_cast<gui::ModeStepper*> (c) != nullptr || dynamic_cast<gui::PlaceSwitch*> (c) != nullptr
                                     || dynamic_cast<gui::ShapeToggle*> (c) != nullptr || dynamic_cast<gui::TablePic*> (c) != nullptr || dynamic_cast<gui::MiniWave*> (c) != nullptr
                                     || dynamic_cast<gui::FilterPic*> (c) != nullptr || dynamic_cast<gui::SlotTabs*> (c) != nullptr || dynamic_cast<gui::OscBadges*> (c) != nullptr
                                     || dynamic_cast<gui::ViewSwitch*> (c) != nullptr;
                auto* parent = c->getParentComponent();
                const bool inner = parent != nullptr && (dynamic_cast<gui::ArcControl*> (parent) != nullptr || dynamic_cast<skweepy::bass::ui::Choice*> (parent) != nullptr);
                if (control && ! inner && shown (*c)) out.push_back (c);
            }
            return out;
        };
        const auto tidy = [&] (gui::SectionCard& sec, StringArray& bad)
        {
            const auto cs = leaves (sec);
            const auto card = areaOf (sec);
            for (size_t i = 0; i < cs.size(); ++i)
            {
                const auto a = areaOf (*cs[i]);
                if (! card.contains (a) || ! cs[i]->getParentComponent()->getLocalBounds().contains (cs[i]->getBounds())) bad.add (sec.name + " sticks out: " + a.toString());
                for (size_t j = 0; j < i; ++j)
                    if (a.intersects (areaOf (*cs[j]))) bad.add (sec.name + ": " + a.toString() + " over " + areaOf (*cs[j]).toString());
            }
            return (int) cs.size();
        };
        StringArray bad;
        int counted = 0;
        setParam (p, pid::osc (4, "mode"), (float) omBend);                       // the side switch shows too
        for (int v = 0; v < gui::OscSection::numViews; ++v)
        {
            osc.setView (v);
            refresh();
            counted += tidy (osc, bad);
        }
        osc.setView (gui::OscSection::viewPair);
        setParam (p, pid::fx (0, "type"), (float) fxReverb);                      // all five effect controls show
        refresh();
        for (auto* sec : top.sections()) counted += tidy (*sec, bad);
        if (! bad.isEmpty()) say ("^ " + bad.joinIntoString ("; ").substring (0, 600));
        check (bad.isEmpty() && counted > 200, "in each of the three views, and in every section of the top row, every control lies inside its card and none lies over another ("
                                                   + String (counted) + " controls looked at)");
    }

    // ---- every oscillator parameter is within reach: on the section (in the PAIR view, with that oscillator on its deck), or for the
    // few that have no room there (pan, start phase, free running, unison, the aux source as a list) on the full panel the "..." opens
    {
        const StringArray panelOnly { "pan", "phase", "free", "uni", "auxsrc" };
        StringArray lost, onSection;
        int ids = 0;
        osc.setView (gui::OscSection::viewPair);
        const auto pages = ed->pageParameters(), more = ed->moreParameters();
        for (int k = 0; k < numWt; ++k)
        {
            osc.put (k);
            refresh();
            const String prefix = "o" + String (k + 1) + "_";
            for (auto* prm : p.getParameters())
            {
                auto* w = dynamic_cast<AudioProcessorParameterWithID*> (prm);
                if (w == nullptr || ! w->paramID.startsWith (prefix)) continue;
                ++ids;
                const auto what = w->paramID.fromFirstOccurrenceOf ("_", false, false);
                auto* c = osc.shownControlFor (w->paramID);
                const bool here = c != nullptr && shown (*c);
                if (here && k == 0) onSection.add (what);
                if (more.contains (w->paramID) || ! pages.contains (w->paramID) || (! here && ! panelOnly.contains (what))) lost.add (w->paramID);
            }
        }
        say (String (ids) + " oscillator parameters; on each deck: " + onSection.joinIntoString (" ") + "; on the full panel only: " + panelOnly.joinIntoString (" "));
        if (! lost.isEmpty()) say ("^ out of reach: " + lost.joinIntoString (" "));
        check (lost.isEmpty() && ids == numWt * 24, "all " + String (ids) + " oN_ parameters are reachable: each on its oscillator's deck, the five with no room there on the oscillators' full panel, none on MORE");
    }

    // ---- the sub-options, Bend's side switch and the PM buttons do what they say
    {
        osc.put (4);
        osc.setView (gui::OscSection::viewPair);
        setParam (p, pid::osc (4, "mode"), (float) omStandard);
        refresh();
        std::vector<gui::PlaceSwitch*> sides;
        mapcheck::screen::collect (osc.deck (4), sides, nullptr);
        const bool hiddenWhenStandard = sides.size() == 1 && ! shown (*sides[0]);
        setParam (p, pid::osc (4, "mode"), (float) omBend);
        refresh();
        bool sideOk = hiddenWhenStandard && shown (*sides[0]);
        if (sideOk)
        {
            auto& sw = *sides[0];
            const auto clickPlace = [&sw] (int i)
            {
                const Point<float> at ((float) sw.getWidth() * ((float) i + 0.5f) / 3.0f, (float) sw.getHeight() * 0.5f);
                sw.mouseUp (mapcheck::screen::mouse (sw, at, at, false));
            };
            clickPlace (2);  const float early = getParam (p, pid::osc (4, "b"));  const int litEarly = sw.selected();
            clickPlace (0);  const float late = getParam (p, pid::osc (4, "b"));
            clickPlace (1);  const float both = getParam (p, pid::osc (4, "b"));  const int litBoth = sw.selected();
            setParam (p, pid::osc (4, "b"), 0.7f);
            const int between = sw.selected();
            say ("Bend's side switch: EARLY sets o5_b to " + String (early, 2) + ", LATE " + String (late, 2) + ", BOTH " + String (both, 2) + "; at 0.70 none is lit");
            sideOk = std::abs (early - 1.0f) < 1.0e-4f && std::abs (late) < 1.0e-4f && std::abs (both - 0.5f) < 1.0e-4f && litEarly == 2 && litBoth == 1 && between == -1;
        }
        check (sideOk, "the three-way side switch shows only in Bend mode, and LATE / BOTH / EARLY set o5_b to 0, 0.5 and 1 (a value between them lights none)");

        // the sub-options are switches tied to their parameters
        bool subs = true;
        for (const char* w : { "rev", "inv", "interp", "strong", "key" })
        {
            auto* b = dynamic_cast<Button*> (osc.shownControlFor (pid::osc (4, w)));
            const float was = getParam (p, pid::osc (4, w));
            if (b == nullptr) { subs = false;  continue; }
            b->setToggleState (! b->getToggleState(), sendNotificationSync);          // what a click on a switch does
            const float now = getParam (p, pid::osc (4, w));
            subs = subs && std::abs (now - (1.0f - was)) < 1.0e-4f;
            setParam (p, pid::osc (4, w), was);
        }
        check (subs, "the sub-options FORWARD, POLARITY, BLEND, STRONG and KEYS are switches on the deck, and a click flips o5_rev, o5_inv, o5_interp, o5_strong and o5_key");

        // a PM button: a click turns its depth off, the next brings it back
        auto* pill = dynamic_cast<gui::DepthPill*> (osc.shownControlFor (pid::osc (4, "pm1")));
        bool pmOk = pill != nullptr;
        if (pmOk)
        {
            setParam (p, pid::osc (4, "pm1"), 0.35f);
            const Point<float> mid = pill->getLocalBounds().getCentre().toFloat();
            pill->mouseDown (mapcheck::screen::mouse (*pill, mid, mid, false));
            pill->mouseUp (mapcheck::screen::mouse (*pill, mid, mid, false));
            const float off = getParam (p, pid::osc (4, "pm1"));
            pill->mouseDown (mapcheck::screen::mouse (*pill, mid, mid, false));
            pill->mouseUp (mapcheck::screen::mouse (*pill, mid, mid, false));
            const float back = getParam (p, pid::osc (4, "pm1"));
            say ("PM 1 button at 35 %: a click gives " + String (roundToInt (off * 100.0f)) + " %, the next " + String (roundToInt (back * 100.0f)) + " %");
            pmOk = off < 1.0e-4f && std::abs (back - 0.35f) < 0.01f;
        }
        check (pmOk, "a PM button is also its depth: a click turns it off, the next click brings back the depth it had");

        // the mode's arrows step through the modes
        auto* stepper = dynamic_cast<gui::ModeStepper*> (osc.shownControlFor (pid::osc (4, "mode")));
        bool arrows = stepper != nullptr;
        if (arrows)
        {
            const auto clickAt = [stepper] (float x) { const Point<float> at (x, (float) stepper->getHeight() * 0.5f);  stepper->mouseUp (mapcheck::screen::mouse (*stepper, at, at, false)); };
            setParam (p, pid::osc (4, "mode"), (float) omBend);
            clickAt ((float) stepper->getWidth() - 3.0f);
            const int next = roundToInt (getParam (p, pid::osc (4, "mode")));
            clickAt (3.0f);  clickAt (3.0f);
            const int back = roundToInt (getParam (p, pid::osc (4, "mode")));
            clickAt (3.0f);
            const int wrapped = roundToInt (getParam (p, pid::osc (4, "mode")));
            arrows = next == omMirror && back == omStandard && wrapped == numOscModes - 1;
            setParam (p, pid::osc (4, "mode"), (float) omStandard);
        }
        check (arrows, "the mode's arrows step to the next and the previous mode, round the list");
    }

    // ---- the filter's response picture follows the type, the mode, the cutoff and the resonance
    {
        using gui::filterpic::responseDb;
        const float lpLow = responseDb (ftSvf, 0, 1000.0f, 0.1f, 0.0f, 100.0f), lpHigh = responseDb (ftSvf, 0, 1000.0f, 0.1f, 0.0f, 10000.0f);
        const float hpLow = responseDb (ftSvf, 3, 1000.0f, 0.1f, 0.0f, 100.0f), hpHigh = responseDb (ftSvf, 3, 1000.0f, 0.1f, 0.0f, 10000.0f);
        const float lp12 = responseDb (ftLadder, 2, 1000.0f, 0.1f, 0.0f, 4000.0f), lp24 = responseDb (ftLadder, 0, 1000.0f, 0.1f, 0.0f, 4000.0f);
        const float flat = responseDb (ftSvf, 0, 1000.0f, 0.0f, 0.0f, 1000.0f), peak = responseDb (ftSvf, 0, 1000.0f, 0.9f, 0.0f, 1000.0f);
        const float moved = responseDb (ftSvf, 0, 4000.0f, 0.1f, 0.0f, 3000.0f);
        std::vector<gui::FilterPic*> pics;
        mapcheck::screen::collect (top.filter, pics, nullptr);
        say ("response: LP 12 at 1 kHz gives " + String (lpLow, 1) + " dB at 100 Hz and " + String (lpHigh, 1) + " dB at 10 kHz; HP 12 " + String (hpLow, 1) + " / " + String (hpHigh, 1)
             + " dB; at 4 kHz LP 12 " + String (lp12, 1) + " dB, LP 24 " + String (lp24, 1) + " dB; at the cutoff " + String (flat, 1) + " dB, " + String (peak, 1) + " dB with resonance 90 %");
        check (pics.size() == 1 && shown (*pics[0]) && lpLow > -1.0f && lpHigh < -30.0f && hpLow < -30.0f && hpHigh > -1.0f && lp24 < lp12 - 6.0f && peak > flat + 6.0f && moved > -3.0f,
               "the filter section shows a response picture drawn from the type, mode, cutoff and resonance (low pass and high pass mirror, 24 dB falls faster than 12, resonance peaks)");
    }

    // ---- short names for every insert and effect type, and for a type added later
    {
        bool named = gui::fxShortName (numFxTypes).isNotEmpty() && gui::insShortName (numInsTypes).isNotEmpty() && gui::fxShortName (-1) == "Off";
        for (int t = 0; t < numFxTypes; ++t) named = named && gui::fxShortName (t).isNotEmpty();
        for (int t = 0; t < numInsTypes; ++t) named = named && gui::insShortName (t).isNotEmpty();
        check (named, "every insert and effect type has a short name for its tab, and a type outside the table gets one too (a new type cannot break the screen)");
    }

    // ---- the controls that had no place: each on its section, where a MAP drop and a dragged modulator reach it
    {
        StringArray homed;
        std::vector<std::pair<String, gui::SectionCard*>> where;
        for (int k = 0; k < numWt; ++k) for (const char* w : { "interp", "filter", "strong" }) where.push_back ({ pid::osc (k, w), &top.osc });
        for (int k = 0; k < numPm; ++k) where.push_back ({ pid::pm (k, "shape"), &top.osc });
        where.push_back ({ "aux_level", &top.osc });
        for (int k = 0; k < numNoise; ++k) for (const char* w : { "pitch", "track" }) where.push_back ({ pid::noise (k, w), &top.noise });
        where.push_back ({ "pitchfine", &top.pitch });
        where.push_back ({ "glideon", &top.pitch });
        for (int k = 0; k < numIns; ++k) where.push_back ({ pid::ins (k, "mode"), &top.inserts });
        for (int k = 0; k < numFx; ++k) for (const char* w : { "mode", "p4", "p5" }) where.push_back ({ pid::fx (k, w), &top.fx });

        auto& m = p.modMap;
        m.clear();
        using skweepy::ui::MapButton;
        auto* mapPill = MapButton::findIn (*ed);
        osc.setView (gui::OscSection::viewPair);
        // shows the slot or oscillator a parameter belongs to
        const auto bring = [&] (const String& id)
        {
            const int n = id.retainCharacters ("12345678").getIntValue();
            if (id.startsWith ("o") && n >= 1) osc.put (n - 1);
            for (int k = 0; k < numIns; ++k) if (id.startsWith (String ("ins") + (char) ('A' + k))) { top.inserts.select (k);  setParam (p, pid::ins (k, "type"), (float) itFold); }
            for (int k = 0; k < numFx; ++k) if (id.startsWith (String ("fx") + (char) ('X' + k))) { top.fx.select (k);  setParam (p, pid::fx (k, "type"), (float) fxReverb); }
            refresh();
        };
        // what a MAP drop at a control's middle lands on: the slider of a knob or fader, the box of a menu, else the control itself
        const auto target = [] (Component* c) -> Component*
        {
            if (auto* k = dynamic_cast<gui::ArcKnob*> (c)) return &k->slider;
            if (auto* f = dynamic_cast<gui::ArcFader*> (c)) return &f->slider;
            if (auto* ch = dynamic_cast<skweepy::bass::ui::Choice*> (c)) return &ch->box;
            return c;
        };
        StringArray notHome, mapMissed, dragMissed;
        int knobs = 0, dragged = 0;
        std::vector<float> was;
        for (auto* q : p.getParameters()) was.push_back (q->getValue());
        for (const auto& [id, sec] : where)
        {
            bring (id);
            auto* c = sec->shownControlFor (id);
            if (c == nullptr || ! shown (*c) || ! areaOf (*sec).contains (areaOf (*c)) || ed->moreParameters().contains (id)) { notHome.add (id);  continue; }
            homed.add (id);
            // a MAP drop on it, as the MAP panel's drag would land
            bool mapped = false;
            if (mapPill != nullptr)
            {
                if (! mapPill->isOpen()) mapPill->mouseUp (mapcheck::screen::click (*mapPill));
                if (auto* panel = mapPill->getPanel())
                {
                    auto* host = panel->getParentComponent();
                    const auto at = host->getLocalPoint (c, c->getLocalBounds().getCentre());
                    if (panel->getBounds().contains (at))
                        panel->moveTo ({ at.x > host->getWidth() / 2 ? 4 : host->getWidth(), at.y > host->getHeight() / 2 ? 4 : host->getHeight() });
                    if (panel->controlAt (at) == target (c))
                    {
                        const int r = panel->dropAt (m.numOwnSources() + 1, at);
                        mapped = r >= 0 && m.route (r).param == m.indexOf (id);
                        if (r >= 0) m.removeRoute (r);
                    }
                    if (panel->litSource() >= 0) panel->clickSource (panel->litSource());
                }
            }
            if (! mapped) mapMissed.add (id);
            // a modulator dragged onto a knob or a fader (drag to assign): it lands on this control and is connected
            if (auto* arc = dynamic_cast<gui::ArcControl*> (c))
            {
                ++knobs;
                const int before = ed->assignmentsOn (id);
                const bool lands = ed->controlFor (id) == arc;
                const int r = ed->assign (sMod1 + 4, id);
                if (lands && r != gui::assignRefused && ed->assignmentsOn (id) == before + 1) ++dragged; else dragMissed.add (id);
                for (const auto& a : gui::arcsOn (p, id)) gui::removeArc (p, a);
            }
        }
        if (mapPill != nullptr) mapPill->close();
        m.clear();
        say (String (homed.size()) + " controls that had no place of their own before are on their sections now; " + String (knobs) + " of them knobs that take a dragged modulator");
        if (! notHome.isEmpty()) say ("^ not on their section: " + notHome.joinIntoString (" "));
        if (! mapMissed.isEmpty()) say ("^ no MAP drop reaches: " + mapMissed.joinIntoString (" "));
        if (! dragMissed.isEmpty()) say ("^ no dragged modulator reaches: " + dragMissed.joinIntoString (" "));
        bool offMore = true;
        for (const auto& id : homed) offMore = offMore && ! ed->moreParameters().contains (id);
        check (notHome.isEmpty() && (int) where.size() == homed.size() && offMore,
               "each of the " + String ((int) where.size()) + " re-homed controls (oscillator blend, filter and strong; PM shapes and aux level; noise pitch and key switch; pitch fine and glide on; insert and effect modes; effect controls 4 and 5) is on its section, not on MORE");
        check (mapMissed.isEmpty(), "a MAP drop on each of them, on its section, connects its parameter");
        check (dragMissed.isEmpty() && knobs == 8 + 1 + 2 + 1 + 6, "a modulator dragged onto each of the " + String (knobs) + " new knobs on the sections is connected there (" + String (dragged) + " connected)");
    }

    // ---- pictures, to look at
    if (const char* env = std::getenv ("SKWEEPY_B4_SHOTS"))
    {
        const File folder { String (env) };
        folder.createDirectory();
        const auto write = [&folder, ed] (const String& name, Rectangle<int> area, float scale)
        {
            ed->refreshForTests();
            auto image = ed->createComponentSnapshot (area, true, scale);
            const auto file = folder.getChildFile (name);
            file.deleteFile();
            FileOutputStream out (file);
            PNGImageFormat png;
            return out.openedOk() && png.writeImageToStream (image, out);
        };
        const auto row = ed->frameArea ("top row");
        setParam (p, pid::osc (4, "mode"), (float) omBend);
        setParam (p, pid::osc (4, "on"), 1.0f);
        setParam (p, pid::osc (1, "on"), 1.0f);
        osc.put (1);  osc.put (4);
        osc.setView (gui::OscSection::viewPair);
        setParam (p, pid::ins (0, "type"), (float) itFold);
        setParam (p, pid::fx (0, "type"), (float) fxReverb);
        top.inserts.select (0);
        top.fx.select (0);
        refresh();
        bool ok = write ("b4_pair_frame.png", ed->getLocalBounds(), 1.0f);
        ok = write ("b4_pair_toprow_2x.png", row, 2.0f) && ok;
        osc.setView (gui::OscSection::viewTable);
        ok = write ("b4_table_frame.png", ed->getLocalBounds(), 1.0f) && ok;
        ok = write ("b4_table_osc_2x.png", row.withWidth (580), 2.0f) && ok;
        osc.setView (gui::OscSection::viewAll);
        ok = write ("b4_all_frame.png", ed->getLocalBounds(), 1.0f) && ok;
        ok = write ("b4_all_osc_2x.png", row.withWidth (580), 2.0f) && ok;
        osc.setView (gui::OscSection::viewPair);
        setParam (p, pid::fx (0, "type"), (float) fxDelay);
        setParam (p, pid::fil ("type"), (float) ftComb);
        ok = write ("b4_right_2x.png", row.withTrimmedLeft (572), 2.0f) && ok;
        say ("pictures of the three views in " + folder.getFullPathName() + (ok ? "" : " (some failed)"));
    }
}

// B6: the browse view and the preset list. Everything it writes (your presets, the stars) goes into a folder of its own in the
// temporary folder, never into the real user's folder.
inline void browserChecks()
{
    std::cout << "---- B6: the browse view and the preset list" << std::endl;
    const auto say = [] (const String& s) { std::cout << "      " << s << std::endl; };
    const auto temp = File::getSpecialLocation (File::tempDirectory).getChildFile ("skweepy_magpipes_browse_" + String (Time::getMillisecondCounter()));
    temp.deleteRecursively();
    temp.createDirectory();
    const auto open = [] (StarProcessor& proc, std::unique_ptr<AudioProcessorEditor>& base) -> std::pair<StarEditor*, gui::PresetBrowser*>
    {
        base.reset (proc.createEditor());
        auto* e = dynamic_cast<StarEditor*> (base.get());
        std::vector<gui::PresetBrowser*> found;
        if (e != nullptr) mapcheck::screen::collect (*e, found, nullptr);
        if (e != nullptr) e->refreshForTests();
        return { e, found.size() == 1 ? found[0] : nullptr };
    };
    const auto shown = [] (Component& c, Component* top)
    {
        for (auto* q = &c; q != nullptr && q != top; q = q->getParentComponent()) if (! q->isVisible()) return false;
        return true;
    };

    StarProcessor p;
    p.setUserPresetFolder (temp);
    p.loadFactoryPreset (3);
    const int factoryCount = (int) p.getFactoryPresets().size();
    std::unique_ptr<AudioProcessorEditor> base;
    StarEditor* ed = nullptr;
    gui::PresetBrowser* br = nullptr;
    std::tie (ed, br) = open (p, base);
    check (ed != nullptr && br != nullptr, "B6: the editor holds one browse view");
    if (ed == nullptr || br == nullptr) { temp.deleteRecursively();  return; }
    auto& list = br->list;
    auto& cats = br->categories;
    auto& details = br->details;
    std::vector<gui::TopRow*> rows;
    mapcheck::screen::collect (*ed, rows, nullptr);

    // ---- it opens on EDIT; BROWSE and the preset's name open the browse view in place of the top row, the strip and the lower editor
    check (ed->currentView() == StarEditor::viewEdit && ! shown (*br, ed) && rows.size() == 1 && shown (*rows[0], ed),
           "the editor opens on the edit view, the browse view hidden");
    TextButton* browse = nullptr;
    skweepy::bass::ui::Stepper* stepper = nullptr;
    {
        std::vector<TextButton*> buttons;
        mapcheck::screen::collect (*ed, buttons, br);
        for (auto* b : buttons) if (b->getButtonText() == "BROWSE") browse = b;
        std::vector<skweepy::bass::ui::Stepper*> steppers;
        mapcheck::screen::collect (*ed, steppers, br);
        if (! steppers.empty()) stepper = steppers[0];
    }
    const auto header = ed->frameArea ("header");
    check (browse != nullptr && shown (*browse, ed) && header.contains (ed->getLocalArea (browse, browse->getLocalBounds())),
           "a BROWSE button lies on the header");
    if (browse != nullptr) browse->onClick();
    ed->refreshForTests();
    const auto area = ed->getLocalArea (br, br->getLocalBounds());
    bool frameOk = ed->currentView() == StarEditor::viewBrowse && shown (*br, ed) && area == Rectangle<int> (8, 48, 1264, 676) && area == ed->frameArea ("browse")
                   && ! shown (*rows[0], ed) && (ed->shownTabPanel() == nullptr || ! shown (*ed->shownTabPanel(), ed));
    say ("the browse view lies at " + area.toString() + "; categories " + ed->getLocalArea (&cats, cats.getLocalBounds()).toString()
         + ", list " + ed->getLocalArea (&list, list.getLocalBounds()).toString() + ", details " + ed->getLocalArea (&details, details.getLocalBounds()).toString());
    {
        std::vector<Component*> all;
        mapcheck::screen::collect (*ed, all, nullptr);
        int keptBelow = 0;
        for (auto* c : all)
            if (shown (*c, ed) && c->getParentComponent() == br->getParentComponent())
            {
                const auto r = ed->getLocalArea (c, c->getLocalBounds());
                if (r.getY() >= ed->frameArea ("macros").getY() - 1) ++keptBelow;
            }
        frameOk = frameOk && keptBelow >= 3;
    }
    check (frameOk, "BROWSE shows the browse view at 8, 48, 1264, 676 in place of the top row, strip and lower editor; the macros, pattern keys and keyboard stay");
    {
        // every control of the browse view lies inside what holds it, and inside the view
        std::vector<Component*> all;
        mapcheck::screen::collect (*br, all, nullptr);
        int controls = 0, outside = 0;
        for (auto* c : all)
        {
            if (! shown (*c, ed) || c->getParentComponent() == nullptr) continue;
            if (dynamic_cast<Button*> (c) == nullptr && dynamic_cast<TextEditor*> (c) == nullptr && dynamic_cast<ListBox*> (c) == nullptr) continue;
            ++controls;
            if (! c->getParentComponent()->getLocalBounds().contains (c->getBounds()) || ! area.contains (ed->getLocalArea (c, c->getLocalBounds()))) ++outside;
        }
        check (controls >= 9 && outside == 0, "every control of the browse view lies inside its card and inside the view (" + String (controls) + " controls)");
    }
    if (browse != nullptr) browse->onClick();
    check (ed->currentView() == StarEditor::viewEdit && ! shown (*br, ed) && shown (*rows[0], ed), "a second click on BROWSE goes back to the edit view");
    if (stepper != nullptr) stepper->name.onClick();
    check (stepper != nullptr && ed->currentView() == StarEditor::viewBrowse && shown (*br, ed), "a click on the preset's name opens the browse view too");
    ed->selectTab (5);
    check (ed->currentView() == StarEditor::viewEdit && ! shown (*br, ed) && ed->shownTab() == 5, "choosing a tab of the strip goes back to the edit view");
    ed->setView (StarEditor::viewBrowse);

    // ---- the list: every factory preset at first; "bass" in the search narrows it
    check (list.rows() == factoryCount && cats.items().size() > 20, "the list shows all " + String (list.rows()) + " presets at first, and " + String ((int) cats.items().size()) + " categories");
    list.setSearch ("bass");
    {
        bool every = list.rows() > 0;
        for (int r = 0; r < list.rows(); ++r) every = every && (list.entry (r).name.containsIgnoreCase ("bass") || list.entry (r).category.containsIgnoreCase ("bass"));
        say ("\"bass\" leaves " + String (list.rows()) + " of " + String (factoryCount));
        check (every && list.rows() < factoryCount, "\"bass\" in the search narrows the list (" + String (list.rows()) + " left), and each preset left has bass in its name or category");
    }
    list.setSearch ("glass bass");
    const int glass = list.rows();
    list.setSearch ("qqzzx");
    const int none = list.rows();
    list.setSearch ({});
    check (glass >= 1 && glass < 10 && none == 0 && list.rows() == factoryCount, "two words must both be found (\"glass bass\": " + String (glass) + "); a word in no preset empties the list; an empty search shows all again");

    // ---- the categories, clicked as the mouse would
    const auto pickIn = [] (gui::CategoryList& in, const String& key)
    {
        for (int i = 0; i < (int) in.items().size(); ++i)
            if (in.items()[(size_t) i].key == key)
            {
                const auto at = in.rowBounds (i).getCentre().toFloat();
                in.mouseUp (mapcheck::screen::mouse (in, at, at, false));
                return true;
            }
        return false;
    };
    const auto pickCategory = [&] (const String& key) { return pickIn (br->categories, key); };
    {
        bool reese = pickCategory ("Bass / Reese") && list.rows() == 15;
        for (int r = 0; r < list.rows(); ++r) reese = reese && list.entry (r).category == "Bass / Reese";
        bool lead = pickCategory ("Lead") && list.rows() == 30;
        for (int r = 0; r < list.rows(); ++r) lead = lead && list.entry (r).family() == "Lead";
        list.setSearch ("sync");
        const bool both = list.rows() == 15;                   // the family and the search together
        list.setSearch ({});
        const bool all = pickCategory ({}) && list.rows() == factoryCount;
        check (reese && lead && both && all, "a kind (Reese: 15) and a family (Lead: 30) narrow the list; with the search \"sync\" Lead leaves 15; All presets shows every one again");
    }

    // ---- choosing a row loads it, and the header's name follows
    {
        list.setSearch ("reese");
        const int row = jmin (3, list.rows() - 1);
        const auto chosen = list.entry (row);
        list.rowClicked (row, false);
        ed->refreshForTests();
        const auto& fp = p.getFactoryPresets()[(size_t) jmax (0, chosen.factory)];
        bool same = true;
        for (const auto& [id, v] : fp.values)
            if (auto* q = p.apvts.getParameter (id)) same = same && std::abs (q->convertFrom0to1 (q->getValue()) - q->convertFrom0to1 (q->convertTo0to1 (v))) < 1.0e-3f * jmax (1.0f, std::abs (v));
        say ("chose \"" + chosen.name + "\"; the header says \"" + ed->shownPresetName() + "\"");
        check (! chosen.isUser() && p.getCurrentPresetName() == chosen.name && ed->shownPresetName() == chosen.name && same && list.list.getSelectedRow() == row,
               "choosing a row loads that preset (its values are the parameters'), shownPresetName() follows, and the row is marked");
        p.loadAdjacentPreset (1);
        ed->refreshForTests();
        const int cur = br->catalog.current();
        check (cur >= 0 && list.list.getSelectedRow() == list.rowOf (cur) && ed->shownPresetName() == p.getCurrentPresetName(), "the next-preset arrow moves the mark in the list along");
        list.setSearch ({});
    }

    // ---- a star: its file is in the temporary folder, and it survives closing and opening the editor, and a new instance
    String starredName;
    {
        const int row = 7;
        starredName = list.entry (row).name;
        list.rowClicked (row, true);
        const auto file = br->catalog.favouritesFile();
        const bool onNow = br->catalog.starred (list.entry (row)) && file.existsAsFile() && file.getParentDirectory() == temp
                           && file.loadFileAsString().contains ("factory: " + starredName) && p.getCurrentPresetName() != starredName;
        check (onNow, "a click on a row's star stars it without loading it, and writes " + file.getFileName() + " in the presets folder (here a temporary one)");
        list.starredButton.onClick();
        check (list.rows() == 1 && list.entry (0).name == starredName, "STARRED shows only the starred preset");
        list.starredButton.onClick();
    }
    std::tie (ed, br) = open (p, base);                         // the editor closed and opened again
    bool survives = br != nullptr && br->catalog.starCount() == 1;
    if (br != nullptr)
    {
        br->list.starredButton.onClick();
        survives = survives && br->list.rows() == 1 && br->list.entry (0).name == starredName;
        br->list.starredButton.onClick();
    }
    {
        StarProcessor q;
        q.setUserPresetFolder (temp);
        std::unique_ptr<AudioProcessorEditor> other;
        StarEditor* e2 = nullptr;
        gui::PresetBrowser* b2 = nullptr;
        std::tie (e2, b2) = open (q, other);
        survives = survives && e2 != nullptr && b2 != nullptr && b2->catalog.starCount() == 1 && b2->catalog.starred (b2->catalog.all()[(size_t) b2->catalog.find (starredName, false)]);
    }
    check (survives, "the star survives closing and opening the editor, and a new Magpipes with the same presets folder sees it");
    if (ed == nullptr || br == nullptr) { temp.deleteRecursively();  return; }
    ed->setView (StarEditor::viewBrowse);

    // ---- your presets: save, the YOURS filter, rename (the star goes along), delete (asks first)
    {
        auto& l = br->list;
        auto& d = br->details;
        setParam (p, "fil_cutoff", 777.0f);
        const auto saved = d.saveAs ("B6 First");
        ed->refreshForTests();
        const bool savedOk = saved.wasOk() && p.getUserPresetNames() == StringArray { "B6 First" } && temp.getNumberOfChildFiles (File::findFiles) == 2
                             && ed->shownPresetName() == "B6 First";
        l.sourceButtons[2].onClick();
        const bool yours = l.rows() == 1 && l.entry (0).name == "B6 First" && l.entry (0).isUser();
        l.sourceButtons[1].onClick();
        const bool factory = l.rows() == factoryCount;
        l.sourceButtons[0].onClick();
        const bool all = l.rows() == factoryCount + 1;
        check (savedOk && yours && factory && all, "SAVE writes one of your presets in the folder and the header shows its name; YOURS shows only it, FACTORY only the "
               + String (factoryCount) + " factory presets, ALL both");
        l.sourceButtons[2].onClick();
        l.rowClicked (0, true);                                // a star on it
        p.loadFactoryPreset (0);
        l.rowClicked (0, false);                               // and load it again from the list
        ed->refreshForTests();
        const bool loadedAgain = p.getCurrentPresetName() == "B6 First" && std::abs (getParam (p, "fil_cutoff") - 777.0f) < 1.0f;
        const auto renamed = d.renameTo ("B6 Second");
        ed->refreshForTests();
        const bool renameOk = renamed.wasOk() && p.getUserPresetNames() == StringArray { "B6 Second" } && l.rows() == 1 && l.entry (0).name == "B6 Second"
                              && ed->shownPresetName() == "B6 Second" && br->catalog.starred (l.entry (0))
                              && br->catalog.favouritesFile().loadFileAsString().contains ("yours: B6 Second") && ! br->catalog.favouritesFile().loadFileAsString().contains ("B6 First");
        say ("after RENAME: your presets " + p.getUserPresetNames().joinIntoString (", ") + "; the header says \"" + ed->shownPresetName() + "\"");
        check (loadedAgain && renameOk, "your preset loads from the list; RENAME gives it the new name in the folder, the list and the header, and its star goes along");
        const bool refused = d.renameTo ("").failed() && p.getUserPresetNames() == StringArray { "B6 Second" };
        d.deleteButton.onClick();                              // the first click only asks
        const bool asked = p.getUserPresetNames().size() == 1 && d.deleteButton.getButtonText() == "SURE?";
        d.deleteButton.onClick();
        ed->refreshForTests();
        const bool gone = p.getUserPresetNames().isEmpty() && l.rows() == 0 && br->catalog.starCount() == 1
                          && ! br->catalog.favouritesFile().loadFileAsString().contains ("B6 Second") && br->catalog.favouritesFile().loadFileAsString().contains ("factory: " + starredName);
        check (refused && asked && gone, "an empty name is refused; DELETE asks first (SURE?), then deletes the file and its star; the factory star stays");
        l.sourceButtons[0].onClick();
        d.saveAs ("B6 Third");
        const bool factoryKept = d.renameTo ("x").wasOk() && p.getUserPresetNames() == StringArray { "x" };
        p.loadFactoryPreset (2);
        ed->refreshForTests();
        check (factoryKept && ! d.renameButton.isEnabled() && ! d.deleteButton.isEnabled() && d.renameTo ("y").failed() && d.deleteLoaded().failed()
                   && p.getUserPresetNames() == StringArray { "x" },
               "a factory preset cannot be renamed or deleted (the buttons are off)");
    }

    // ---- pictures, to look at
    if (const char* env = std::getenv ("SKWEEPY_B6_SHOTS"))
    {
        const File folder { String (env) };
        folder.createDirectory();
        const auto write = [&folder, ed] (const String& name, float scale)
        {
            ed->refreshForTests();
            auto image = ed->createComponentSnapshot (ed->getLocalBounds(), true, scale);
            const auto file = folder.getChildFile (name);
            file.deleteFile();
            FileOutputStream out (file);
            PNGImageFormat png;
            return out.openedOk() && png.writeImageToStream (image, out);
        };
        auto& l = br->list;
        br->catalog.remove ("x");
        br->details.saveAs ("My Night Bass");
        br->catalog.setStarred (br->catalog.all()[(size_t) br->catalog.find ("My Night Bass", true)], true);
        for (int i : { 0, 4, 17, 40 }) br->catalog.setStarred (br->catalog.all()[(size_t) i], true);
        p.loadFactoryPreset (17);
        br->refreshAll();
        bool ok = write ("b6_browse_all.png", 1.0f);
        pickCategory ("Bass / Reese");
        ok = write ("b6_browse_reese.png", 1.0f) && ok;
        pickCategory ({});
        l.setSearch ("bass");
        ok = write ("b6_browse_search_bass.png", 1.0f) && ok;
        l.setSearch ({});
        l.starredButton.onClick();
        ok = write ("b6_browse_starred.png", 1.0f) && ok;
        l.starredButton.onClick();
        l.sourceButtons[2].onClick();
        ok = write ("b6_browse_yours.png", 1.0f) && ok;
        l.sourceButtons[0].onClick();
        ok = write ("b6_browse_half.png", 0.5f) && ok;
        ed->setView (StarEditor::viewEdit);
        ok = write ("b6_edit_header.png", 1.0f) && ok;
        say ("pictures of the browse view in " + folder.getFullPathName() + (ok ? "" : " (some failed)"));
    }
    base.reset();
    temp.deleteRecursively();
}


// ---- B5: the macro strip in full ---------------------------------------------------------------------------------------------------
// The macros' names (shown, and renamed by a double-click), the used-macro lamps, the hands and macro numbers dragged onto knobs,
// the animator's switch and lock, and the pattern keys with the mark on the pattern that plays.
// SKWEEPY_B5_SHOTS=folder writes pictures of the frame and the strip into that folder.
inline void macroStripChecks()
{
    std::cout << "---- B5: the macro strip" << std::endl;
    const auto say = [] (const String& s) { std::cout << "      " << s << std::endl; };
    using mapcheck::screen::mouse;
    StarProcessor p;
    p.loadFactoryPreset (3);
    std::unique_ptr<AudioProcessorEditor> base (p.createEditor());
    auto* ed = dynamic_cast<StarEditor*> (base.get());
    std::vector<gui::MacroStrip*> strips;
    std::vector<gui::PatternRow*> rows;
    if (ed != nullptr) { mapcheck::screen::collect (*ed, strips, nullptr);  mapcheck::screen::collect (*ed, rows, nullptr); }
    check (ed != nullptr && strips.size() == 1 && rows.size() == 1, "the macro strip: the editor opens with one macro strip and one row of pattern keys");
    if (ed == nullptr || strips.size() != 1 || rows.size() != 1) return;
    auto& strip = *strips[0];
    auto& row = *rows[0];
    const auto refresh = [&] { ed->refreshForTests();  ed->refreshForTests(); };
    refresh();

    // ---- the names: a factory preset's default names are on the strip
    {
        StringArray names;
        bool same = strip.shownName (gui::MacroStrip::wheelName) == p.getWheelName();
        int named = 0;
        for (int k = 0; k < numMacro; ++k)
        {
            same = same && strip.shownName (k) == p.getMacroName (k);
            if (p.getMacroName (k) != StarProcessor::defaultMacroName (k)) ++named;
            if (k < 4) names.add (strip.shownName (k));
        }
        say (String (p.getFactoryPresets()[3].name) + ": the strip shows " + names.joinIntoString (", ") + ", ... and \"" + strip.shownName (gui::MacroStrip::wheelName) + "\" under the mod wheel");
        check (same && named >= 1, "the strip shows a factory preset's default names under the sixteen macros and the mod wheel (" + String (named) + " named for what they move)");
        p.loadFactoryPreset (7);
        refresh();
        bool follows = strip.shownName (gui::MacroStrip::wheelName) == p.getWheelName();
        for (int k = 0; k < numMacro; ++k) follows = follows && strip.shownName (k) == p.getMacroName (k);
        check (follows, "loading another preset puts its names on the strip");
    }

    // ---- renaming: a double-click on the name opens it for typing; what is typed is the stored name
    {
        auto* knob3 = strip.macroKnob (2);
        bool opened = false;
        if (knob3 != nullptr)
        {
            const Point<float> onName ((float) knob3->getWidth() * 0.5f, (float) knob3->getHeight() - 5.0f);
            strip.mouseDoubleClick (mouse (*knob3, onName, onName, false));
            opened = strip.renamingNow() == 2 && strip.nameEditor().getCurrentTextEditor() != nullptr
                     && strip.nameEditor().getCurrentTextEditor()->getText() == p.getMacroName (2);
        }
        check (opened, "a double-click on Macro 3's name opens it for typing, with its name in it");
        const auto type = [&] (const String& text)
        {
            if (auto* te = strip.nameEditor().getCurrentTextEditor()) te->setText (text, true);
            if (strip.nameEditor().isBeingEdited()) strip.nameEditor().hideEditor (false);           // return
        };
        type ("Wobble");
        refresh();
        check (p.getMacroName (2) == "Wobble" && strip.shownName (2) == "Wobble" && strip.renamingNow() < 0,
               "renaming sets the stored name: \"Wobble\" typed under Macro 3 is the processor's name for it, and the strip shows it");
        strip.startRename (2);
        if (auto* te = strip.nameEditor().getCurrentTextEditor()) te->setText ("Something else", false);
        strip.nameEditor().hideEditor (true);                                                         // escape
        check (p.getMacroName (2) == "Wobble", "escape leaves the name as it was");
        strip.startRename (5);
        type ("A name much longer than sixteen");
        check (p.getMacroName (5).length() <= StarProcessor::maxNameLength && p.getMacroName (5).startsWith ("A name"),
               "a long name is kept to " + String (StarProcessor::maxNameLength) + " characters (\"" + p.getMacroName (5) + "\")");
        bool wheelOpened = false;
        if (auto* w = strip.chipFor (sModWheel))
        {
            const auto at = w->nameArea().getCentre().toFloat();
            w->mouseDoubleClick (mouse (*w, at, at, false));
            wheelOpened = strip.renamingNow() == gui::MacroStrip::wheelName;
        }
        type ("Vibrato");
        refresh();
        check (wheelOpened && p.getWheelName() == "Vibrato" && strip.shownName (gui::MacroStrip::wheelName) == "Vibrato",
               "a double-click on the mod wheel's name renames the wheel (\"Vibrato\")");
    }

    // ---- the pattern keys: key 7 sets perfN_pattern to 7, and the playing pattern is lit
    auto& keys = row.patternKeys();
    {
        const auto clickKey = [&] (int i) { const auto at = keys.keyArea (i).getCentre().toFloat();  keys.mouseUp (mouse (keys, at, at, false)); };
        clickKey (6);
        bool all7 = true;
        for (int k = 0; k < numPerf; ++k) all7 = all7 && roundToInt (getParam (p, pid::perf (k, "pattern"))) == 7;
        Player t (p);
        t.run (0.1);
        refresh();
        check (all7 && keys.lit == 6, "key 7 sets perfN_pattern to 7 for all three performers, and once a block has played key 7 is lit (the pattern that plays)");
        auto& chooser = row.keysChooser();
        const auto at = chooser.optionArea (2).getCentre().toFloat();
        chooser.mouseUp (mouse (chooser, at, at, false));                                              // "2": performer 2 only
        clickKey (2);
        t.run (0.1);
        refresh();
        const bool onlyTwo = roundToInt (getParam (p, pid::perf (1, "pattern"))) == 3 && roundToInt (getParam (p, pid::perf (0, "pattern"))) == 7
                             && roundToInt (getParam (p, pid::perf (2, "pattern"))) == 7;
        check (keys.getTarget() == 1 && onlyTwo && keys.lit == 2, "with \"2\" chosen, key 3 sends performer 2 alone to pattern 3, and the lit key follows performer 2");
        const auto all = chooser.optionArea (0).getCentre().toFloat();
        chooser.mouseUp (mouse (chooser, all, all, false));
        check (keys.getTarget() == -1, "\"ALL\" makes the keys set all three again");
    }

    // ---- the animator's switch and lock
    {
        auto* sw = strip.animatorSwitch();
        auto* lock = strip.animatorLock();
        bool flips = sw != nullptr && lock != nullptr && getParam (p, "anim_on") < 0.5f;
        if (flips)
        {
            sw->setToggleState (true, sendNotificationSync);                                         // as a click does
            flips = getParam (p, "anim_on") > 0.5f;
            sw->setToggleState (false, sendNotificationSync);
            flips = flips && getParam (p, "anim_on") < 0.5f;
            setParam (p, "anim_on", 1.0f);
            flips = flips && sw->getToggleState();
            setParam (p, "anim_on", 0.0f);
            flips = flips && ! sw->getToggleState();
            lock->setToggleState (! lock->getToggleState(), sendNotificationSync);
            flips = flips && getParam (p, "anim_lock") > 0.5f;
            lock->setToggleState (false, sendNotificationSync);
        }
        check (flips, "the animator switch flips anim_on (and shows it when the host changes it); the lock beside it flips anim_lock");
        Player t (p);
        setParam (p, "anim_on", 1.0f);
        t.run (0.2);
        refresh();
        setParam (p, "anim_on", 0.0f);
        check (p.getStatus().animating, "with the switch on, the processor says the animator runs");
    }

    // ---- the lamps: a macro is lit when a matrix row or a MAP route reads it, and dim when nothing does
    p.initPatch();
    refresh();
    {
        int k = -1;
        for (int i = 4; i < numMacro && k < 0; ++i) if (! strip.isMacroLit (i)) k = i;
        const int src = sMacro1 + jmax (0, k);
        const int r = gui::firstFreeRow (p);
        bool ok = k >= 0 && r >= 0;
        if (ok)
        {
            setParam (p, pid::slot (r, "src"), (float) src);
            setParam (p, pid::slot (r, "dst"), (float) dCutoff);
            refresh();
            const bool byRow = strip.isMacroLit (k);
            setParam (p, pid::slot (r, "src"), (float) sMod1);
            setParam (p, pid::slot (r, "via"), (float) src);
            refresh();
            const bool byVia = strip.isMacroLit (k);
            for (const char* w : { "src", "dst", "via" }) setParam (p, pid::slot (r, w), 0.0f);
            refresh();
            const bool offAgain = ! strip.isMacroLit (k);
            const int route = p.modMap.addModRoute (src - 1, p.modMap.indexOf ("amp_attack"), 0.3f);
            refresh();
            const bool byRoute = route >= 0 && strip.isMacroLit (k);
            if (route >= 0) p.modMap.removeRoute (route);
            refresh();
            const bool offAtLast = ! strip.isMacroLit (k);
            say ("Macro " + String (k + 1) + ": dim; a matrix row reads it: " + (byRow ? "lit" : "dim") + "; it scales a row: " + (byVia ? "lit" : "dim")
                 + "; the row cleared: " + (offAgain ? "dim" : "lit") + "; a MAP route reads it: " + (byRoute ? "lit" : "dim") + "; the route removed: " + (offAtLast ? "dim" : "lit"));
            ok = byRow && byVia && offAgain && byRoute && offAtLast;
        }
        check (ok, "a macro's number is lit when a matrix row reads it (as its source or its \"scaled by\") or a MAP route reads it, and dim when nothing does");
    }

    // ---- dragging: Macro 3 onto a knob assigns it; the hands and the notes' chips do the same
    {
        auto* cutoff = dynamic_cast<gui::ArcControl*> (ed->controlFor (pid::fil ("cutoff")));
        auto* badge = strip.badge (2);
        const int macro3 = sMacro1 + 2;
        bool ok = cutoff != nullptr && badge != nullptr && badge->dragDescription() == gui::dragTextFor (macro3) && ! strip.isMacroLit (2);
        const auto dropOn = [&] (gui::ArcControl& target, gui::SourceChip& chip)
        {
            DragAndDropTarget::SourceDetails d (chip.dragDescription(), &chip, target.getLocalBounds().getCentre());
            if (! target.isInterestedInDragSource (d)) return false;
            target.itemDragEnter (d);
            target.itemDropped (d);
            return true;
        };
        if (ok)
        {
            ok = dropOn (*cutoff, *badge);
            refresh();
            ok = ok && gui::matrixRowWith (p, macro3, dCutoff) >= 0 && strip.isMacroLit (2) && ed->assignmentsOn (pid::fil ("cutoff")) >= 1;
        }
        check (ok, "dragging Macro 3's number onto the cutoff knob assigns it: a matrix row Macro 3 to Filter Cutoff, and its number lights");
        // a knob with no matrix destination: a whole-synth route
        std::vector<gui::ArcControl*> all;
        mapcheck::screen::collect (*ed, all, nullptr);
        gui::ArcControl* plain = nullptr;
        for (auto* c : all)
        {
            bool shown = true;
            for (Component* q = c; q != nullptr && q != ed; q = q->getParentComponent()) shown = shown && q->isVisible();
            if (shown && gui::routeKindFor (p, c->paramId()) == gui::assignWholeSynth && ! c->paramId().startsWith ("macro")) { plain = c;  break; }
        }
        bool whole = false;
        if (plain != nullptr && badge != nullptr)
        {
            const int param = p.modMap.indexOf (plain->paramId());
            const bool dropped = dropOn (*plain, *badge);
            int found = -1;
            for (int r = 0; r < skweepy::map::maxRoutes; ++r)
                if (p.modMap.route (r).kind == skweepy::map::mod && p.modMap.route (r).param == param && p.modMap.route (r).source == macro3 - 1) found = r;
            whole = dropped && found >= 0;
            if (found >= 0) p.modMap.removeRoute (found);
        }
        check (whole, "and dropped on a knob with no matrix destination (" + (plain != nullptr ? plain->paramId() : String ("none")) + ") it makes a MAP route from Macro 3");
        // the hands and the chips
        StringArray done, failed;
        for (int s : { (int) sBend, (int) sModWheel, (int) sAftertouch, (int) sBreath, (int) sVelocity, (int) sKey })
        {
            auto* chip = strip.chipFor (s);
            const bool good = chip != nullptr && cutoff != nullptr && chip->dragDescription() == gui::dragTextFor (s) && dropOn (*cutoff, *chip) && gui::matrixRowWith (p, s, dCutoff) >= 0;
            (good ? done : failed).add (String (sourceNames()[(size_t) s]));
        }
        refresh();
        bool litNow = true;
        for (int s : { (int) sBend, (int) sModWheel, (int) sAftertouch, (int) sBreath }) litNow = litNow && strip.isUsed (s) && strip.chipFor (s)->isUsed();
        if (! failed.isEmpty()) say ("^ not connected: " + failed.joinIntoString (", "));
        check (failed.isEmpty() && litNow, "pitch bend, mod wheel, aftertouch, breath, velocity and key each drag onto a knob the same way, and their handles then show they are used");
        // a click on a number arms the macro; a second click puts it down; a click on the wheel's name does not arm the wheel
        bool arms = false;
        if (badge != nullptr)
        {
            const auto c = badge->getLocalBounds().getCentre().toFloat();
            badge->mouseUp (mouse (*badge, c, c, false));
            arms = ed->armedSource() == macro3;
            badge->mouseUp (mouse (*badge, c, c, false));
            arms = arms && ed->armedSource() == 0;
        }
        if (auto* w = strip.chipFor (sModWheel))
        {
            const auto n = w->nameArea().getCentre().toFloat();
            w->mouseUp (mouse (*w, n, n, false));
            arms = arms && ed->armedSource() == 0;
        }
        check (arms, "a click on Macro 3's number arms it and a second click puts it down; a click on the wheel's name does not arm the wheel");
    }

    // ---- pictures
    if (const char* env = std::getenv ("SKWEEPY_B5_SHOTS"))
    {
        const File folder (String { env });
        folder.createDirectory();
        const auto write = [&] (const String& name, Rectangle<int> area, float scale)
        {
            auto image = ed->createComponentSnapshot (area, true, scale);
            const auto file = folder.getChildFile (name);
            file.deleteFile();
            FileOutputStream out (file);
            PNGImageFormat png;
            return out.openedOk() && png.writeImageToStream (image, out);
        };
        p.loadFactoryPreset (3);
        p.setMacroName (4, "Space");
        Player t (p);
        t.on (48, 100);
        t.cc (1, 80);
        t.run (0.3);
        refresh();
        bool ok = write ("b5_frame.png", ed->getLocalBounds(), 1.0f);
        ok = write ("b5_strip_2x.png", ed->frameArea ("macros").getUnion (ed->frameArea ("pattern keys")), 2.0f) && ok;
        ed->armSource (sMacro1 + 1);
        refresh();
        ok = write ("b5_armed_frame.png", ed->getLocalBounds(), 1.0f) && ok;
        ed->armSource (0);
        say ("pictures of the strip in " + folder.getFullPathName() + (ok ? "" : " (some failed)"));
    }
}

// ---- B10: the header's extras ----------------------------------------------------------------------------------------------------------
// The zoom menu (the window at a percentage of 1280 x 900, kept with the project), the help layer (labels over the main parts), the
// undo list (the recent steps by name; choosing one takes it back with every step after it) and the main menu.
// SKWEEPY_B10_SHOTS=folder writes pictures of the header, the help layer and the zoomed window into that folder.
namespace b10
{
    struct Entry { String text;  bool enabled = true, ticked = false, header = false, sub = false;  std::function<void()> action;  bool found = true; };
    // a menu's items, separators left out (deep: the items of its submenus too, after their own entry)
    inline std::vector<Entry> items (const PopupMenu& m, bool deep = false)
    {
        std::vector<Entry> v;
        for (PopupMenu::MenuItemIterator it (m, deep); it.next();)
        {
            const auto& i = it.getItem();
            if (i.isSeparator) continue;
            v.push_back ({ i.text, i.isEnabled, i.isTicked, i.isSectionHeader, i.subMenu != nullptr, i.action });
        }
        return v;
    }
    inline Entry find (const std::vector<Entry>& v, const String& text)        // a copy (found false: there is none)
    {
        for (const auto& e : v) if (e.text == text) return e;
        Entry none;
        none.found = false;
        return none;
    }
    // runs the item with this text, as a click on it would; false when there is none, or it is off
    inline bool run (const PopupMenu& m, const String& text)
    {
        const auto v = items (m, true);
        const auto e = find (v, text);
        if (! e.found || ! e.enabled || ! e.action) return false;
        e.action();
        return true;
    }
    inline StringArray choices (const PopupMenu& m)        // the items one can choose, in order
    {
        StringArray s;
        for (const auto& e : items (m)) if (! e.header && e.action) s.add (e.text);
        return s;
    }
}

inline void headerExtrasChecks()
{
    std::cout << "---- B10: the header's extras" << std::endl;
    const auto say = [] (const String& s) { std::cout << "      " << s << std::endl; };
    const auto temp = File::getSpecialLocation (File::tempDirectory).getChildFile ("skweepy_magpipes_b10_" + String (Time::getMillisecondCounter()));
    temp.deleteRecursively();
    temp.createDirectory();
    StarProcessor p;
    p.setUserPresetFolder (temp);                          // never the real user's folder
    p.loadFactoryPreset (3);
    std::unique_ptr<AudioProcessorEditor> base (p.createEditor());
    auto* ed = dynamic_cast<StarEditor*> (base.get());
    check (ed != nullptr, "B10: Magpipes' editor opens");
    if (ed == nullptr) { temp.deleteRecursively();  return; }
    ed->refreshForTests();
    const auto reopen = [&]
    {
        base.reset();
        base.reset (p.createEditor());
        ed = dynamic_cast<StarEditor*> (base.get());
        ed->refreshForTests();
    };
    const auto zoomKept = [&p] { return (double) p.apvts.state.getProperty (gui::zoom::property, 1.0); };

    // ---- zoom
    {
        const auto menu = ed->zoomMenu();
        const auto steps = b10::choices (menu);
        const auto ticked = b10::find (b10::items (menu), "100 %");
        check (steps == StringArray { "60 %", "75 %", "100 %", "125 %", "150 %", "200 %" } && ticked.found && ticked.ticked && ed->zoomPercent() == 100
                   && ed->getWidth() == 1280 && ed->getHeight() == 900 && ! p.apvts.state.hasProperty (gui::zoom::property),
               "zoom: the menu offers 60, 75, 100, 125, 150 and 200 %, with 100 % ticked as the editor opens at 1280 x 900 (and nothing is kept for 100 %)");
        const bool ran = b10::run (menu, "150 %");
        ed->refreshForTests();
        const auto* panel = ed->shownTabPanel();
        const auto at = panel != nullptr ? ed->getLocalArea (panel, panel->getLocalBounds()) : Rectangle<int>();
        const auto want = ed->frameArea ("lower editor").toFloat() * 1.5f;
        const bool scaled = std::abs ((float) at.getY() - want.getY()) <= 1.5f && std::abs ((float) at.getWidth() - want.getWidth()) <= 1.5f && std::abs ((float) at.getHeight() - want.getHeight()) <= 1.5f;
        say ("at 150 %: " + String (ed->getWidth()) + " x " + String (ed->getHeight()) + ", the lower editor at " + at.toString());
        check (ran && ed->getWidth() == 1920 && ed->getHeight() == 1350 && ed->zoomPercent() == 150 && scaled,
               "zoom 150 % gives a 1920 x 1350 window, and the whole frame is drawn at 1.5 times its size");
        const auto now = b10::find (b10::items (ed->zoomMenu()), "150 %");
        check (now.found && now.ticked && std::abs (zoomKept() - 1.5) < 1.0e-6, "the menu then ticks 150 %, and 1.5 is kept in the plug-in's state");
        reopen();
        check (ed->getWidth() == 1920 && ed->getHeight() == 1350, "the editor opens again at the kept zoom (1920 x 1350)");
        MemoryBlock saved;
        p.getStateInformation (saved);
        StarProcessor q;
        q.setUserPresetFolder (temp);
        q.setStateInformation (saved.getData(), (int) saved.getSize());
        std::unique_ptr<AudioProcessorEditor> other (q.createEditor());
        check (other != nullptr && other->getWidth() == 1920 && other->getHeight() == 1350, "the zoom is saved with the project: a project saved at 150 % opens at 150 %");
        other.reset();

        bool every = true;
        for (int z : { 60, 75, 100, 125, 150, 200 })
        {
            ed->setZoom (z);
            every = every && ed->getWidth() == roundToInt (1280 * z / 100.0) && ed->getHeight() == roundToInt (900 * z / 100.0) && ed->zoomPercent() == z;
        }
        ed->setZoom (20);
        const bool low = ed->zoomPercent() == 60;
        ed->setZoom (500);
        const bool high = ed->zoomPercent() == 200;
        check (every && low && high, "each zoom step gives its size (60 % is 768 x 540, 200 % is 2560 x 1800); below 60 % gives 60 %, above 200 % gives 200 %");

        ed->setSize (1600, 1125);                          // as a corner drag would
        reopen();
        const bool dragKept = ed->getWidth() == 1600 && ed->getHeight() == 1125 && ed->zoomPercent() == 125;
        // a user preset replaces the whole state: the open window keeps its zoom, and the zoom is kept again
        const bool savedOk = p.saveUserPreset ("B10 Zoom").wasOk();
        ed->setZoom (75);
        p.loadUserPreset ("B10 Zoom");
        p.getPresetBroadcaster().dispatchPendingMessages();
        const bool presetKeeps = savedOk && ed->getWidth() == 960 && ed->getHeight() == 675 && std::abs (zoomKept() - 0.75) < 1.0e-6;
        check (dragKept && presetKeeps, "a size from the corner drag is kept the same way (1600 x 1125 opens again as 125 %); loading a user preset keeps the window's zoom");
        const bool reset = b10::run (ed->mainMenu(), "Reset the zoom to 100 %");
        const bool back = ed->getWidth() == 1280 && ed->getHeight() == 900 && ! p.apvts.state.hasProperty (gui::zoom::property);
        reopen();
        const auto off = b10::find (b10::items (ed->mainMenu()), "Reset the zoom to 100 %");
        check (reset && back && ed->getWidth() == 1280 && ed->getHeight() == 900 && off.found && ! off.enabled,
               "the main menu's \"Reset the zoom to 100 %\" gives 1280 x 900 again, the kept zoom is gone, and the item is off at 100 %");
    }

    // ---- the help layer
    {
        std::vector<gui::HelpLayer*> layers;
        mapcheck::screen::collect (*ed, layers, nullptr);
        auto* layer = layers.size() == 1 ? layers[0] : nullptr;
        check (layer != nullptr && ! layer->isVisible() && ! ed->isHelpShown(), "help: the editor holds one help layer, hidden as it opens");
        if (layer != nullptr)
        {
            ed->showHelp (true);
            const auto labels = ed->helpLabels();
            say ("help labels: " + labels.joinIntoString (" | "));
            auto* parent = layer->getParentComponent();
            const bool onTop = layer->isVisible() && parent != nullptr && parent->getIndexOfChildComponent (layer) == parent->getNumChildComponents() - 1
                               && ed->getLocalArea (layer, layer->getLocalBounds()) == ed->getLocalBounds();
            bool shortAndInside = labels.size() >= 18;
            for (const auto& t : layer->getTags())
                shortAndInside = shortAndInside && t.text.isNotEmpty() && t.text.length() <= 90 && Rectangle<int> (1280, 900).contains (t.area);
            for (const char* want : { "Menu", "Window size", "Undo, and the list of steps", "Tune", "Eight wavetable oscillators. The dots open every control", "Noise",
                                      "The filter", "Shape the tone", "Volume", "Effects", "The chosen tab's controls", "Sixteen macros. Double-click a name to rename it",
                                      "Pattern keys: choose the pattern the performers play", "Play notes here, or from a MIDI keyboard" })
                shortAndInside = shortAndInside && labels.contains (want);
            check (onTop && shortAndInside,
                   "the \"?\" button's layer lies over the whole window, on top, with " + String (labels.size()) + " short labels: the header's items, the seven sections, the strip, the lower editor, the macros, the pattern keys and the keyboard");
            ed->showHelp (false);
            ed->showPage (0);                              // a card is open: the labels still lie over everything
            ed->showHelp (true);
            const bool overCard = layer->isVisible() && parent->getIndexOfChildComponent (layer) == parent->getNumChildComponents() - 1;
            layer->keyPressed (KeyPress (KeyPress::escapeKey));
            const bool escCloses = ! layer->isVisible() && ! ed->isHelpShown();
            ed->showPage (-1);
            ed->setView (StarEditor::viewBrowse);
            ed->showHelp (true);
            const auto browseLabels = ed->helpLabels();
            const bool browseOk = browseLabels.contains ("Find, star and load presets; save, rename and delete yours") && ! browseLabels.contains ("The chosen tab's controls");
            ed->showHelp (false);
            ed->setView (StarEditor::viewEdit);
            const auto item = b10::find (b10::items (ed->mainMenu()), "Show the help labels");
            const bool menuOn = b10::run (ed->mainMenu(), "Show the help labels") && ed->isHelpShown();
            const auto tickedNow = b10::find (b10::items (ed->mainMenu()), "Show the help labels");
            const bool menuTicks = item.found && ! item.ticked && tickedNow.found && tickedNow.ticked;
            const bool menuOff = b10::run (ed->mainMenu(), "Show the help labels") && ! ed->isHelpShown();
            check (overCard && escCloses && browseOk && menuOn && menuTicks && menuOff,
                   "the labels lie over an open card too; Esc closes them; the browse view gets its own label; the main menu shows and hides them, ticked while shown");
        }
    }

    // ---- the undo list
    {
        auto& um = p.undoManager;
        const auto step = [&] { p.apvts.copyState();  ed->refreshForTests(); };   // the change reaches the state tree, and the frame ends
        const auto nameOf = [&p] (const String& id) { return p.apvts.getParameter (id)->getName (48); };
        step();
        um.clearUndoHistory();
        const String a = pid::fil ("cutoff"), b = "master", c = pid::osc (0, "pos");
        const float a0 = getParam (p, a), b0 = getParam (p, b), c0 = getParam (p, c);
        const auto empty = b10::items (ed->undoMenu());
        const bool emptyOk = ed->undoHistory().isEmpty() && empty.size() == 1 && ! empty[0].enabled;
        setParam (p, a, a0 > 1000.0f ? 400.0f : 2400.0f);  step();
        setParam (p, b, -6.0f);  step();
        setParam (p, c, c0 > 0.5f ? 0.1f : 0.9f);  step();
        const float a1 = getParam (p, a), b1 = getParam (p, b), c1 = getParam (p, c);
        const auto history = ed->undoHistory();
        say ("the undo list: " + history.joinIntoString (" | "));
        const StringArray want { nameOf (c), nameOf (b), nameOf (a) };
        const auto menu = ed->undoMenu();
        const auto entries = b10::items (menu);
        check (emptyOk && history == want && b10::choices (menu) == want && ! entries.empty() && entries[0].header,
               "undo list: empty at first (\"Nothing to take back yet\", off); after three changes it lists them by name, newest first (" + want.joinIntoString (", ") + ")");

        const auto near = [] (float x, float y) { return std::abs (x - y) <= 1.0e-3f * (1.0f + std::abs (y)); };
        int k = 0;
        for (const auto& e : entries) if (! e.header && e.action) { if (k == 1) e.action();  ++k; }
        const bool backTo = near (getParam (p, a), a1) && near (getParam (p, b), b0) && near (getParam (p, c), c0);
        const auto afterBack = ed->undoHistory(), ahead = ed->redoHistory();
        const auto redoMenu = b10::choices (ed->undoMenu());
        check (backTo && afterBack == StringArray { nameOf (a) } && ahead == StringArray { nameOf (b), nameOf (c) } && redoMenu == StringArray { nameOf (a), nameOf (b), nameOf (c) },
               "choosing the second step takes it back with the newer one (" + nameOf (b) + " and " + nameOf (c) + " back, " + nameOf (a) + " kept); the list then offers them under \"Put back\"");
        ed->stepForward (1);
        const bool forward = near (getParam (p, a), a1) && near (getParam (p, b), b1) && near (getParam (p, c), c1) && ed->redoHistory().isEmpty();
        ed->stepBack (2);
        const bool allBack = near (getParam (p, a), a0) && near (getParam (p, b), b0) && near (getParam (p, c), c0) && ! um.canUndo();
        check (forward && allBack, "putting back the second gives both again; taking back the oldest takes all three back, and UNDO has nothing left");

        // a step that changes two parameters is one entry; a step an action named keeps its name; a preset load is named after the preset
        step();
        setParam (p, a, a1);  setParam (p, b, b1);  step();
        const String two = ed->undoHistory()[0];
        um.beginNewTransaction ("Connect LFO 5");
        setParam (p, c, c1);  step();
        const String named = ed->undoHistory()[0];
        p.loadFactoryPreset (7);
        step();
        const String loaded = ed->undoHistory()[0];
        say ("then: " + ed->undoHistory().joinIntoString (" | "));
        check (two == nameOf (a) + " and 1 more" && named == "Connect LFO 5" && loaded == "Load " + String (p.getFactoryPresets()[7].name) && ed->undoHistory().size() == 3,
               "two changes in one step are one entry (\"" + two + "\"); a step named by its action keeps the name; a preset load is listed as \"" + loaded + "\"");
        ed->stepBack (0);
        ed->refreshForTests();
        check (near (getParam (p, c), c1) && ed->undoHistory().size() == 2, "taking back the preset load from the list brings the sound before it back");
    }

    // ---- the main menu
    {
        const auto all = b10::items (ed->mainMenu(), true);
        StringArray texts;
        for (const auto& e : all) texts.add (e.text);
        say ("the main menu: " + texts.joinIntoString (" | "));
        bool has = true;
        for (const char* want : { "Init: start from a plain saw", "Save as one of your presets...", "Browse presets", "Open the folder of your presets", "Zoom",
                                  "Reset the zoom to 100 %", "Show the help labels", "MAP: connect a controller or a modulator", "Open the error log", "About Magpipes",
                                  "60 %", "150 %", "200 %" })
            has = has && texts.contains (want);
        const auto zoomSub = b10::find (all, "Zoom");
        check (has && zoomSub.found && zoomSub.sub, "main menu: Init, save, browse, the presets' folder, a Zoom submenu with the six steps, reset zoom, help labels, MAP, the error log and about");
        const bool browsed = b10::run (ed->mainMenu(), "Browse presets") && ed->currentView() == StarEditor::viewBrowse;
        ed->setView (StarEditor::viewEdit);
        const bool zoomed = b10::run (ed->mainMenu(), "125 %") && ed->getHeight() == 1125;
        ed->setZoom (100);
        const bool inited = b10::run (ed->mainMenu(), "Init: start from a plain saw");
        ed->refreshForTests();
        const bool isInit = inited && p.getCurrentPresetName() == "Init" && ed->shownPresetName() == "Init";
        const bool mapped = b10::run (ed->mainMenu(), "MAP: connect a controller or a modulator");
        auto* pill = skweepy::ui::MapButton::findIn (*ed);
        const bool mapOpen = mapped && pill != nullptr && pill->isOpen();
        if (pill != nullptr) pill->close();
        check (browsed && zoomed && isInit && mapOpen, "its items work: Browse presets opens the browse view, Zoom 125 % sizes the window, Init loads Init, MAP opens the MAP panel");
    }

    // ---- pictures
    if (const char* env = std::getenv ("SKWEEPY_B10_SHOTS"))
    {
        const File folder (String { env });
        folder.createDirectory();
        const auto write = [&] (const String& name, Rectangle<int> area, float scale)
        {
            auto image = ed->createComponentSnapshot (area, true, scale);
            const auto file = folder.getChildFile (name);
            file.deleteFile();
            FileOutputStream out (file);
            PNGImageFormat png;
            return out.openedOk() && png.writeImageToStream (image, out);
        };
        p.loadFactoryPreset (3);
        ed->setZoom (100);
        ed->refreshForTests();
        bool ok = write ("b10_header_2x.png", { 0, 0, 1280, 48 }, 2.0f);
        ok = write ("b10_frame.png", ed->getLocalBounds(), 1.0f) && ok;
        ed->showHelp (true);
        ok = write ("b10_help.png", ed->getLocalBounds(), 1.0f) && ok;
        ed->setView (StarEditor::viewBrowse);
        ed->showHelp (true);
        ok = write ("b10_help_browse.png", ed->getLocalBounds(), 1.0f) && ok;
        ed->showHelp (false);
        ed->setView (StarEditor::viewEdit);
        ed->setZoom (150);
        ed->refreshForTests();
        ok = write ("b10_zoom_150.png", ed->getLocalBounds(), 1.0f) && ok;
        ed->setZoom (60);
        ed->refreshForTests();
        ok = write ("b10_zoom_60.png", ed->getLocalBounds(), 1.0f) && ok;
        ed->setZoom (100);
        say ("pictures of the header extras in " + folder.getFullPathName() + (ok ? "" : " (some failed)"));
    }
    base.reset();
    temp.deleteRecursively();
}

// ---- B7: the play view ---------------------------------------------------------------------------------------------------------------
// PLAY on the header: the presets, the pad (drag the point; store and die at each corner; a trail where the point went), the animator
// (twelve shapes, sync, direction, mode, speed, on and lock) and eight big macros with their link dots.
// SKWEEPY_B7_SHOTS=folder writes pictures of the play view into that folder.
inline void playViewChecks()
{
    std::cout << "---- B7: the play view" << std::endl;
    const auto say = [] (const String& s) { std::cout << "      " << s << std::endl; };
    using mapcheck::screen::mouse;
    const auto temp = File::getSpecialLocation (File::tempDirectory).getChildFile ("skweepy_magpipes_play_" + String (Time::getMillisecondCounter()));
    temp.deleteRecursively();
    temp.createDirectory();
    StarProcessor p;
    p.setUserPresetFolder (temp);
    p.loadFactoryPreset (3);
    std::unique_ptr<AudioProcessorEditor> base (p.createEditor());
    auto* ed = dynamic_cast<StarEditor*> (base.get());
    std::vector<gui::PlayView*> views;
    if (ed != nullptr) mapcheck::screen::collect (*ed, views, nullptr);
    check (ed != nullptr && views.size() == 1, "B7: the editor holds one play view");
    if (ed == nullptr || views.size() != 1) { temp.deleteRecursively();  return; }
    ed->setSize (StarEditor::baseWidth, StarEditor::baseHeight);
    auto& pv = *views[0];
    auto& pad = pv.pad;
    const auto shown = [ed] (Component& c)
    {
        for (auto* q = &c; q != nullptr && q != ed; q = q->getParentComponent()) if (! q->isVisible()) return false;
        return true;
    };
    const auto refresh = [&] { ed->refreshForTests();  ed->refreshForTests(); };
    const auto is = [] (float a, float b, float tol = 1.0e-4f) { return std::abs (a - b) <= tol; };
    const StringArray padIds { "xy_x", "xy_y", "anim_on", "anim_shape", "anim_speed", "anim_sync", "anim_dir", "anim_mode", "anim_lock" };
    refresh();

    // ---- PLAY on the header opens the play view where the top row, the strip and the lower editor are; a second click goes back
    {
        TextButton* play = nullptr;
        std::vector<TextButton*> buttons;
        mapcheck::screen::collect (*ed, buttons, &pv);
        for (auto* b : buttons) if (b->getButtonText() == "PLAY") play = b;
        std::vector<gui::TopRow*> rows;
        mapcheck::screen::collect (*ed, rows, nullptr);
        const bool startsOnEdit = ed->currentView() == StarEditor::viewEdit && ! shown (pv) && rows.size() == 1 && shown (*rows[0]);
        const bool onHeader = play != nullptr && shown (*play) && ed->frameArea ("header").contains (ed->getLocalArea (play, play->getLocalBounds()));
        mapcheck::screen::Witness witness;
        for (auto* q : p.getParameters()) q->addListener (&witness);
        if (play != nullptr) play->onClick();
        refresh();
        for (auto* q : p.getParameters()) q->removeListener (&witness);
        const auto area = ed->getLocalArea (&pv, pv.getLocalBounds());
        const bool opened = ed->currentView() == StarEditor::viewPlay && shown (pv) && area == Rectangle<int> (8, 48, 1264, 676) && area == ed->frameArea ("play")
                            && ! shown (*rows[0]) && (ed->shownTabPanel() == nullptr || ! shown (*ed->shownTabPanel())) && play->getToggleState();
        std::vector<gui::MacroStrip*> strips;
        mapcheck::screen::collect (*ed, strips, nullptr);
        const bool stripStays = strips.size() == 1 && shown (*strips[0]);
        say ("the play view lies at " + area.toString() + "; presets " + ed->getLocalArea (&pv.list, pv.list.getLocalBounds()).toString() + ", pad "
             + ed->getLocalArea (&pad, pad.getLocalBounds()).toString() + ", animator " + ed->getLocalArea (&pv.animator, pv.animator.getLocalBounds()).toString());
        check (startsOnEdit && onHeader && opened && stripStays && witness.changed.empty() && witness.begins == 0,
               "a PLAY button lies on the header; it opens the play view at 8, 48, 1264, 676 in place of the top row, strip and lower editor, the macro strip stays, and nothing is written");
        // every control of the play view lies inside what holds it, and inside the view
        std::vector<Component*> all;
        mapcheck::screen::collect (pv, all, nullptr);
        int controls = 0, outside = 0;
        StringArray where;
        for (auto* c : all)
        {
            const bool control = dynamic_cast<Slider*> (c) != nullptr || dynamic_cast<Button*> (c) != nullptr || dynamic_cast<gui::ArcControl*> (c) != nullptr;
            if (! control || ! shown (*c) || dynamic_cast<Slider*> (c->getParentComponent()) != nullptr || dynamic_cast<gui::ArcControl*> (c->getParentComponent()) != nullptr) continue;
            ++controls;
            const bool inParent = c->getParentComponent()->getLocalBounds().contains (c->getBounds());
            const bool inView = pv.getLocalBounds().contains (pv.getLocalArea (c, c->getLocalBounds()));
            if (! inParent || ! inView) { ++outside;  where.add (c->getName() + " " + c->getBounds().toString()); }
        }
        if (outside > 0) say ("^ outside: " + where.joinIntoString ("; "));
        check (controls >= 30 && outside == 0, "every control of the play view lies inside what holds it and inside the view (" + String (controls) + " controls)");
        if (play != nullptr) play->onClick();
        refresh();
        const bool back = ed->currentView() == StarEditor::viewEdit && ! shown (pv) && shown (*rows[0]) && ! play->getToggleState();
        ed->setView (StarEditor::viewPlay);
        ed->setView (StarEditor::viewBrowse);
        const bool browseHides = ! shown (pv) && ed->currentView() == StarEditor::viewBrowse;
        ed->setView (StarEditor::viewPlay);
        ed->showPage (3);                                                         // a card (the filter's) goes back to EDIT
        const bool cardEdits = ed->currentView() == StarEditor::viewEdit && ! shown (pv);
        ed->showPage (-1);
        check (back && browseHides && cardEdits, "PLAY again goes back to EDIT; BROWSE takes the play view's place; opening a card goes back to EDIT");
    }

    // ---- the pad's and the animator's parameters have their place in the play view, so they leave the MORE sheets
    {
        const auto more = ed->moreParameters(), pages = ed->pageParameters();
        StringArray onMore, missing, notHere;
        for (const auto& id : padIds)
        {
            if (more.contains (id)) onMore.add (id);
            if (! pages.contains (id)) missing.add (id);
            if (! pv.ids.contains (id)) notHere.add (id);
        }
        bool macrosHere = true;
        for (int k = 0; k < gui::PlayView::numBig; ++k) macrosHere = macrosHere && pv.macroKnob (k) != nullptr && pv.macroKnob (k)->paramId() == pid::macro (k);
        say ("on the MORE sheets now: " + (more.isEmpty() ? String ("nothing (there is no MORE sheet)") : more.joinIntoString (" ")));
        check (onMore.isEmpty() && missing.isEmpty() && notHere.isEmpty() && macrosHere,
               "xy_x, xy_y and the seven anim_ parameters have their controls in the play view, and none of them is on a MORE sheet; the eight big knobs are Macro 1 to 8");
    }

    ed->setView (StarEditor::viewPlay);
    refresh();

    // ---- moving the pad sets xy_x and xy_y: the hook, and a drag of the mouse
    {
        mapcheck::screen::Witness witness;
        for (auto* q : p.getParameters()) q->addListener (&witness);
        pad.moveTo (0.25f, 0.7f);
        const bool hook = is (getParam (p, "xy_x"), 0.25f) && is (getParam (p, "xy_y"), 0.7f) && witness.begins == 2 && witness.ends == 2 && witness.changed.size() == 2;
        witness.reset();
        const auto from = pad.toScreen ({ 0.5f, 0.5f }), to = pad.toScreen ({ 0.9f, 0.15f });
        pad.mouseDown (mouse (pad, from, from, false));
        const bool heldOpen = witness.begins == 2 && witness.ends == 0 && is (getParam (p, "xy_x"), 0.5f, 0.01f) && is (getParam (p, "xy_y"), 0.5f, 0.01f);
        pad.mouseDrag (mouse (pad, to, from, true));
        pad.mouseUp (mouse (pad, to, from, true));
        const bool dragged = is (getParam (p, "xy_x"), 0.9f, 0.01f) && is (getParam (p, "xy_y"), 0.15f, 0.01f) && witness.begins == 2 && witness.ends == 2;
        // pressed outside the square (in the margin round it), nothing moves
        witness.reset();
        const Point<float> margin (6.0f, 6.0f);
        pad.mouseDown (mouse (pad, margin, margin, false));
        pad.mouseUp (mouse (pad, margin, margin, false));
        const bool marginQuiet = witness.changed.empty() && witness.begins == 0;
        for (auto* q : p.getParameters()) q->removeListener (&witness);
        refresh();
        const auto kp = pad.knobPoint();
        say ("the pad moved by the hook to (0.25, 0.70), then dragged to (" + String (getParam (p, "xy_x"), 2) + ", " + String (getParam (p, "xy_y"), 2) + ")");
        check (hook && heldOpen && dragged && marginQuiet && is (kp.x, getParam (p, "xy_x")) && is (kp.y, getParam (p, "xy_y")),
               "moving the pad sets xy_x and xy_y: the hook in one gesture each, a mouse drag in one gesture each held while the button is down; a press beside the square moves nothing");
        // the two faders at the pad's edge move the same parameters
        pv.padX->slider.setValue (0.3, sendNotificationSync);
        pv.padY->slider.setValue (0.6, sendNotificationSync);
        refresh();
        check (is (getParam (p, "xy_x"), 0.3f) && is (getParam (p, "xy_y"), 0.6f) && is (pad.knobPoint().x, 0.3f) && is (pad.knobPoint().y, 0.6f),
               "the X and Y faders at the pad's edge move xy_x and xy_y, and the pad's ring follows them");
    }

    // ---- the trail follows Status::padX / padY: with the animator on a circle the heard point runs round it and the trail holds where it was
    {
        Player t (p);
        setParam (p, "anim_on", 1.0f);
        setParam (p, "anim_shape", (float) anim::shCircle);
        setParam (p, "anim_sync", 0.0f);
        setParam (p, "anim_speed", anim::speedKnobFor (1.0f));                        // one lap a second
        bool follows = true;
        for (int f = 0; f < gui::XYPad::trailLength + 5; ++f)
        {
            t.run (1.0 / 30.0);
            ed->refreshForTests();                                                  // one frame of the screen for each thirtieth of a second
            const auto at = p.getPadPosition();
            follows = follows && pad.heardPoint() == Point<float> (at.x, at.y);
        }
        const auto trail = pad.trailPoints();
        const auto at = p.getPadPosition();
        int distinct = 0;
        float farthest = 0.0f;
        for (size_t i = 0; i < trail.size(); ++i)
        {
            if (i > 0 && trail[i] != trail[i - 1]) ++distinct;
            float best = 10.0f;
            for (int k = 0; k < 720; ++k) { const auto c = anim::curvePoint (anim::shCircle, k / 720.0);  best = jmin (best, trail[i].getDistanceFrom ({ c.x, c.y })); }
            farthest = jmax (farthest, best);
        }
        say ("after " + String (gui::XYPad::trailLength + 5) + " frames on the circle: the point at (" + String (at.x, 3) + ", " + String (at.y, 3) + "), "
             + String (distinct) + " steps on the trail, each at most " + String (farthest, 4) + " from the circle");
        check (follows && p.getStatus().animating && trail.back() == Point<float> (at.x, at.y) && distinct >= gui::XYPad::trailLength - 2 && farthest < 0.01f,
               "the trail follows Status: each frame the pad's point is the processor's padX / padY, the newest trail point is it, and the trail lies on the animator's circle");
        // with the animator off the point goes back to xy_x / xy_y and the trail draws in to it
        setParam (p, "anim_on", 0.0f);
        for (int f = 0; f < gui::XYPad::trailLength + 2; ++f) { t.run (1.0 / 30.0);  refresh(); }
        const auto still = pad.trailPoints();
        bool allThere = true;
        for (const auto& q : still) allThere = allThere && is (q.x, getParam (p, "xy_x")) && is (q.y, getParam (p, "xy_y"));
        check (allThere && ! p.getStatus().animating, "with the animator off the point stands at xy_x, xy_y and the trail draws in to it");
    }

    // ---- the animator: each of the twelve shapes selects anim_shape; mode, direction, sync, speed, on and lock
    {
        auto* shapes = pv.shapes;
        bool picks = shapes != nullptr && shapes->count() == anim::numShapes;
        StringArray drawn;
        for (int i = 0; picks && i < anim::numShapes; ++i)
        {
            const auto c = shapes->cellArea (i).getCentre();
            shapes->mouseUp (mouse (*shapes, c, c, false));
            picks = picks && (int) std::lround (getParam (p, "anim_shape")) == i && shapes->index() == i;
            drawn.add (String (anim::shapeNames()[(size_t) i]));
        }
        say ("the twelve shapes: " + drawn.joinIntoString (", "));
        check (picks, "a click on each of the twelve shape icons selects it: anim_shape follows, 0 to 11");
        setParam (p, "anim_shape", 4.0f);
        check (shapes != nullptr && shapes->index() == 4, "the shapes show anim_shape when the host changes it");
        const auto clickCell = [&] (gui::PickSlider& s, int i) { const auto c = s.cellArea (i).getCentre();  s.mouseUp (mouse (s, c, c, false)); };
        clickCell (*pv.mode, anim::modeFreeze);
        const bool freeze = (int) std::lround (getParam (p, "anim_mode")) == anim::modeFreeze;
        clickCell (*pv.mode, anim::modeRetrigger);
        const bool retrig = (int) std::lround (getParam (p, "anim_mode")) == anim::modeRetrigger;
        clickCell (*pv.direction, anim::dirBackAndForth);
        const bool both = (int) std::lround (getParam (p, "anim_dir")) == anim::dirBackAndForth;
        pv.sync->step (3);
        const bool synced = (int) std::lround (getParam (p, "anim_sync")) == 3;
        refresh();
        const auto lap = pv.animator.lapText();
        pv.sync->choose (0);
        pv.speed->slider.setValue (0.75, sendNotificationSync);
        refresh();
        const auto freeLap = pv.animator.lapText();
        pv.animOn->setToggleState (true, sendNotificationSync);
        const bool on = getParam (p, "anim_on") > 0.5f;
        pv.animOn->setToggleState (false, sendNotificationSync);
        pv.animLock->setToggleState (true, sendNotificationSync);
        const bool locked = getParam (p, "anim_lock") > 0.5f;
        pv.animLock->setToggleState (false, sendNotificationSync);
        say ("the animator says: \"" + lap + "\"; free at speed 0.75: \"" + freeLap + "\"");
        check (freeze && retrig && both && synced && is (getParam (p, "anim_speed"), 0.75f) && on && locked && getParam (p, "anim_on") < 0.5f && getParam (p, "anim_lock") < 0.5f
                   && lap.contains ("1 bar") && lap.contains ("back") && freeLap.contains (" s"),
               "the animator's controls set their parameters: Freeze and Retrigger (anim_mode), back and forth (anim_dir), sync 1 bar, speed, on and lock");
        setParam (p, "anim_mode", 0.0f);
        setParam (p, "anim_dir", 0.0f);
    }

    // ---- store, die and link at the corners
    {
        Player t (p);
        const auto oneBlock = (double) block / sr;
        p.clearPad();
        for (int m = 0; m < numMacro; ++m) setParam (p, pid::macro (m), 0.05f + 0.05f * (float) m);
        pad.storeButton (1)->onClick();                                             // corner 2
        bool stored = true;
        for (int m = 0; m < numMacro; ++m) stored = stored && is (p.getPadCorner (1, m), 0.05f + 0.05f * (float) m) && is (p.getPadCorner (0, m), 0.0f);
        check (stored, "the store frame at corner 2 puts the sixteen macro knobs as they stand into corner 2, and leaves the other corners");

        // linking a macro does not make the sound jump: the corners are first set to its knob
        for (int c = 0; c < anim::numCorners; ++c) p.setPadCorner (c, 2, 0.9f);       // something else in the corners
        setParam (p, pid::macro (2), 0.4f);
        pad.moveTo (0.3f, 0.8f);
        t.run (oneBlock);
        const float before = p.getMacroHeard (2);
        auto* dot = pv.linkDot (2);
        if (dot != nullptr) dot->onClick();
        t.run (oneBlock);
        const float after = p.getMacroHeard (2);
        refresh();
        bool corners = true;
        for (int c = 0; c < anim::numCorners; ++c) corners = corners && is (p.getPadCorner (c, 2), 0.4f);
        say ("Macro 3 heard at " + String (before, 4) + " before its link and " + String (after, 4) + " after (its corners held 0.9 before)");
        check (dot != nullptr && p.isPadLinked (2) && dot->getToggleState() && corners && is (before, 0.4f) && is (after, before),
               "a click on Macro 3's dot links it to the pad and lights the dot; its four corners take its knob's value first, so the sound does not jump");
        pad.moveTo (1.0f, 0.0f);
        t.run (oneBlock);
        const bool stillNoJump = is (p.getMacroHeard (2), 0.4f);

        // the die: random values in one corner for the linked macros only
        const float otherWas = p.getPadCorner (2, 5);                                 // Macro 6: not linked
        pad.diceButton (2)->onClick();                                              // corner 3
        const float rolled = p.getPadCorner (2, 2);
        pad.moveTo (0.0f, 1.0f);                                                    // corner 3 is the top left
        t.run (oneBlock);
        const bool heardAtCorner = is (p.getMacroHeard (2), rolled);
        say ("the die at corner 3 gave Macro 3 " + String (rolled, 3) + "; the pad at corner 3 makes it heard at " + String (p.getMacroHeard (2), 3));
        check (stillNoJump && ! is (rolled, 0.4f, 1.0e-6f) && is (p.getPadCorner (2, 5), otherWas) && is (p.getPadCorner (1, 2), 0.4f) && heardAtCorner,
               "the die at corner 3 rolls the linked Macro 3 in that corner only (Macro 6, unlinked, keeps its value); with the point at corner 3 Macro 3 is heard at what was rolled");

        // store with a link on: the corner takes the knob, and the point there makes the macro heard at it
        setParam (p, pid::macro (2), 0.65f);
        pad.storeButton (2)->onClick();
        t.run (oneBlock);
        const bool storedHeard = is (p.getMacroHeard (2), 0.65f);
        // unlinking: the macro is heard at its knob again, and the dot goes out
        if (dot != nullptr) dot->onClick();
        setParam (p, pid::macro (2), 0.2f);
        t.run (oneBlock);
        refresh();
        check (storedHeard && ! p.isPadLinked (2) && dot != nullptr && ! dot->getToggleState() && is (p.getMacroHeard (2), 0.2f),
               "store at corner 3 with the point there makes Macro 3 heard at its knob's value; a second click on the dot unlinks it and it is heard at its knob");
        // the links show when the processor changes them (a preset's own links)
        p.setPadLinked (6, true);
        refresh();
        const bool shows = pv.linkDot (6)->getToggleState();
        p.setPadLinked (6, false);
        refresh();
        check (shows && ! pv.linkDot (6)->getToggleState(), "a link made elsewhere (by a preset) lights its dot, and goes out with it");
        // the store, the die and the dots are not switches: a MAP drop never flips them
        bool notSwitches = true;
        for (int c = 0; c < anim::numCorners; ++c) notSwitches = notSwitches && ! pad.storeButton (c)->getClickingTogglesState() && ! pad.diceButton (c)->getClickingTogglesState();
        for (int k = 0; k < gui::PlayView::numBig; ++k) notSwitches = notSwitches && ! pv.linkDot (k)->getClickingTogglesState();
        check (notSwitches, "the store frames, the dice and the link dots are buttons that do not toggle, so the MAP leaves them alone");
    }

    // ---- the preset list in the play view: the browser's list, narrow; a click on a row loads that preset
    {
        auto& l = pv.list;
        pv.opened();
        const int rowsShown = l.rows();
        int row = -1;
        for (int r = 0; r < l.rows() && row < 0; ++r) if (l.entry (r).factory == 9) row = r;
        if (row >= 0) l.rowClicked (row, false);
        refresh();
        check (l.isCompact() && rowsShown >= (int) p.getFactoryPresets().size() && row >= 0 && p.getCurrentPresetName() == String (p.getFactoryPresets()[9].name)
                   && ed->shownPresetName().startsWith (p.getFactoryPresets()[9].name) && ed->currentView() == StarEditor::viewPlay,
               "the play view's narrow preset list shows the presets (" + String (rowsShown) + "); a click on a row loads it and the header follows, and the view stays");
    }

    // ---- pictures, to look at
    if (const char* env = std::getenv ("SKWEEPY_B7_SHOTS"))
    {
        const File folder { String (env) };
        folder.createDirectory();
        const auto write = [&folder, ed] (const String& name, Rectangle<int> area, float scale)
        {
            ed->refreshForTests();
            auto image = ed->createComponentSnapshot (area, true, scale);
            const auto file = folder.getChildFile (name);
            file.deleteFile();
            FileOutputStream out (file);
            PNGImageFormat png;
            return out.openedOk() && png.writeImageToStream (image, out);
        };
        p.loadFactoryPreset (3);
        ed->setView (StarEditor::viewPlay);
        {
            Player t (p);                                                           // a few frames of sound, so the pad shows where the preset puts it
            for (int f = 0; f < gui::XYPad::trailLength; ++f) { t.run (1.0 / 30.0);  ed->refreshForTests(); }
        }
        bool ok = write ("b7_play_start.png", ed->getLocalBounds(), 1.0f);
        // three macros linked, the corners rolled, the animator on four petals, a note playing
        juce::Random r (7);
        for (int k : { 0, 1, 3 }) pv.linkDot (k)->onClick();
        for (int c = 0; c < anim::numCorners; ++c) p.randomPadCorner (c, r);
        pv.shapes->choose (anim::shFourPetals);
        setParam (p, "anim_speed", anim::speedKnobFor (0.5f));
        pv.animOn->setToggleState (true, sendNotificationSync);
        Player t (p);
        t.on (48, 100);
        for (int f = 0; f < 40; ++f) { t.run (1.0 / 30.0);  ed->refreshForTests(); }
        ok = write ("b7_play_running.png", ed->getLocalBounds(), 1.0f) && ok;
        ok = write ("b7_pad_2x.png", ed->getLocalArea (&pad, pad.getLocalBounds()).expanded (16), 2.0f) && ok;
        ok = write ("b7_animator_2x.png", ed->getLocalArea (&pv.animator, pv.animator.getLocalBounds()).getUnion (ed->getLocalArea (&pv.corners, pv.corners.getLocalBounds())), 2.0f) && ok;
        ok = write ("b7_play_half.png", ed->getLocalBounds(), 0.5f) && ok;
        say ("pictures of the play view in " + folder.getFullPathName() + (ok ? "" : " (some failed)"));
    }
    base.reset();
    temp.deleteRecursively();
}

// ---- B8 and B9: the side panel ---------------------------------------------------------------------------------------------------------
// The panel at the right (the window grows to 1560 wide at 100 %, the main area keeps its rectangles), its three header buttons,
// the VARY tab (variations, what may change, the variant buttons) and the six character knobs (B8); the FROM AUDIO tab (a file
// loaded by a drop, the waveform's chosen part, making four sounds on the worker, cancel, the variant buttons) (B9).
// SKWEEPY_B8_SHOTS=folder writes pictures of the panel into that folder.
namespace b8
{
    // every parameter of `s` as the processor holds it, within a hair
    inline bool soundNear (StarProcessor& p, const mutate::Sound& s)
    {
        const auto now = p.getSound();
        for (size_t i = 0; i < s.v.size(); ++i) if (std::abs (now.v[i] - s.v[i]) > 1.0e-4f * (1.0f + std::abs (s.v[i]))) return false;
        return true;
    }
    inline int differences (const mutate::Sound& a, const mutate::Sound& b)
    {
        int n = 0;
        for (size_t i = 0; i < a.v.size(); ++i) if (std::abs (a.v[i] - b.v[i]) > 1.0e-4f * (1.0f + std::abs (a.v[i]))) ++n;
        return n;
    }
    // a held note through the plug-in as it stands (from silence)
    inline AudioBuffer<float> note (StarProcessor& p)
    {
        p.reset();
        Player t (p);
        t.on (48, 100);  t.run (0.6);  t.off (48);  t.run (0.2);
        return t.out;
    }
    // how far apart two takes are: the strength of their difference over the strength of the first
    inline float apart (const AudioBuffer<float>& a, const AudioBuffer<float>& b)
    {
        double diff = 0.0, base = 1.0e-12;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < jmin (a.getNumSamples(), b.getNumSamples()); ++i)
            {
                const double x = a.getSample (c, i), y = b.getSample (c, i);
                diff += (x - y) * (x - y);  base += x * x;
            }
        return (float) std::sqrt (diff / base);
    }
    inline bool shownIn (Component& c, const Component* top)
    {
        for (auto* q = &c; q != nullptr && q != top; q = q->getParentComponent()) if (! q->isVisible()) return false;
        return true;
    }
    inline bool writeShot (Component& ed, const File& folder, const String& name, Rectangle<int> area, float scale)
    {
        auto image = ed.createComponentSnapshot (area, true, scale);
        const auto file = folder.getChildFile (name);
        file.deleteFile();
        FileOutputStream out (file);
        PNGImageFormat png;
        return out.openedOk() && png.writeImageToStream (image, out);
    }
}

inline void sidePanelChecks()
{
    std::cout << "---- B8: the side panel and Vary" << std::endl;
    const auto say = [] (const String& s) { std::cout << "      " << s << std::endl; };
    using mapcheck::screen::Witness;
    const auto temp = File::getSpecialLocation (File::tempDirectory).getChildFile ("skweepy_magpipes_b8_" + String (Time::getMillisecondCounter()));
    temp.deleteRecursively();
    temp.createDirectory();
    StarProcessor p;
    p.setUserPresetFolder (temp);
    p.loadFactoryPreset (12);
    std::unique_ptr<AudioProcessorEditor> base (p.createEditor());
    auto* ed = dynamic_cast<StarEditor*> (base.get());
    gui::SidePanel* sp = nullptr;
    const auto find = [&]
    {
        std::vector<gui::SidePanel*> panels;
        if (ed != nullptr) mapcheck::screen::collect (*ed, panels, nullptr);
        sp = panels.size() == 1 ? panels[0] : nullptr;
    };
    find();
    check (ed != nullptr && sp != nullptr, "B8: the editor holds one side panel");
    if (ed == nullptr || sp == nullptr) { temp.deleteRecursively();  return; }
    const auto refresh = [&] { p.apvts.copyState();  ed->refreshForTests();  ed->refreshForTests(); };   // what changed reaches the state tree (and UNDO), and the frame ends
    refresh();

    // the header's three buttons: the spray of arrows (Vary), the die and the panel
    gui::SideGlyph* varyButton = nullptr;
    gui::SideGlyph* panelButton = nullptr;
    gui::SignButton* die = nullptr;
    const auto findButtons = [&]
    {
        std::vector<gui::SideGlyph*> glyphs;
        std::vector<gui::SignButton*> signs;
        mapcheck::screen::collect (*ed, glyphs, sp);
        mapcheck::screen::collect (*ed, signs, sp);
        varyButton = panelButton = nullptr;  die = nullptr;
        for (auto* g : glyphs) { if (g->getTitle() == "Vary") varyButton = g;  if (g->getTitle() == "Side panel") panelButton = g; }
        for (auto* s : signs) if (s->sign == gui::SignButton::die) die = s;
    };
    findButtons();

    // ---- the panel opens at the right; the window grows to 1560 wide; nothing in the main area moves
    {
        auto* content = sp->getParentComponent();
        std::vector<std::pair<Component*, Rectangle<int>>> was;          // every other part of the frame: where it lies, and where on the window
        for (auto* c : content->getChildren()) if (c != sp && dynamic_cast<gui::HelpLayer*> (c) == nullptr) was.push_back ({ c, c->getBounds() });
        StringArray areas;
        for (const char* a : { "header", "top row", "strip", "lower editor", "macros", "pattern keys", "keyboard" }) areas.add (ed->frameArea (a).toString());
        const bool startsClosed = ed->getWidth() == StarEditor::baseWidth && ed->getHeight() == StarEditor::baseHeight && ! ed->isSidePanelOpen()
                                  && ! b8::shownIn (*sp, ed) && ! p.apvts.state.hasProperty (gui::side::property);
        const auto header = ed->frameArea ("header");
        bool onHeader = varyButton != nullptr && panelButton != nullptr && die != nullptr;
        for (Component* b : { (Component*) varyButton, (Component*) panelButton, (Component*) die })
            onHeader = onHeader && b != nullptr && b8::shownIn (*b, ed) && header.contains (ed->getLocalArea (b, b->getLocalBounds()));
        check (startsClosed && onHeader, "the editor opens with the side panel closed at 1280 x 900; the header holds its three buttons (Vary, the die, the panel)");

        Witness witness;
        for (auto* q : p.getParameters()) q->addListener (&witness);
        if (panelButton != nullptr) panelButton->onClick();
        refresh();
        for (auto* q : p.getParameters()) q->removeListener (&witness);
        const auto at = ed->getLocalArea (sp, sp->getLocalBounds());
        int moved = 0;
        for (auto& [c, r] : was) if (c->getBounds() != r) ++moved;
        StringArray areasNow;
        for (const char* a : { "header", "top row", "strip", "lower editor", "macros", "pattern keys", "keyboard" }) areasNow.add (ed->frameArea (a).toString());
        std::vector<gui::TopRow*> rows;
        mapcheck::screen::collect (*ed, rows, nullptr);
        const bool topRowStays = rows.size() == 1 && ed->getLocalArea (rows[0], rows[0]->getLocalBounds()) == ed->frameArea ("top row");
        say ("open: the window is " + String (ed->getWidth()) + " x " + String (ed->getHeight()) + ", the panel lies at " + at.toString() + "; "
             + String (moved) + " of " + String ((int) was.size()) + " other parts moved");
        check (ed->getWidth() == StarEditor::openWidth && ed->getWidth() == 1560 && ed->getHeight() == 900 && ed->isSidePanelOpen() && b8::shownIn (*sp, ed)
                   && at == Rectangle<int> (1284, 0, 276, 900) && at == ed->frameArea ("side panel") && moved == 0 && areasNow == areas && topRowStays
                   && sp->shownTab() == gui::SidePanel::tabVary && panelButton->getToggleState() && witness.changed.empty() && witness.begins == 0,
               "the panel button opens the panel at 1284, 0, 276, 900 on VARY: the window is 1560 x 900 at scale 1, every part of the main area keeps its rectangle, nothing is written");
        check ((int) p.apvts.state.getProperty (gui::side::property, -1) == StarEditor::sideVary && ed->zoomPercent() == 100,
               "the open panel and its tab are kept in the plug-in's state (not a parameter), and the zoom stays 100 %");

        ed->setZoom (150);
        refresh();
        const auto at150 = ed->getLocalArea (sp, sp->getLocalBounds());
        const bool zoomOk = ed->getWidth() == 2340 && ed->getHeight() == 1350 && std::abs (at150.getX() - 1926) <= 1 && std::abs (at150.getWidth() - 414) <= 1;
        ed->setZoom (100);
        refresh();
        base.reset();
        base.reset (p.createEditor());
        ed = dynamic_cast<StarEditor*> (base.get());
        find();
        findButtons();
        refresh();
        const bool reopens = ed != nullptr && sp != nullptr && ed->getWidth() == 1560 && ed->getHeight() == 900 && ed->isSidePanelOpen() && b8::shownIn (*sp, ed);
        check (zoomOk && reopens, "at 150 % the open window is 2340 x 1350 with the panel scaled with it; the editor opens again with the panel open (1560 x 900)");
        if (! reopens) { base.reset();  temp.deleteRecursively();  return; }

        content = sp->getParentComponent();
        was.clear();
        for (auto* c : content->getChildren()) if (c != sp && dynamic_cast<gui::HelpLayer*> (c) == nullptr) was.push_back ({ c, c->getBounds() });
        panelButton->onClick();
        refresh();
        moved = 0;
        for (auto& [c, r] : was) if (c->getBounds() != r) ++moved;
        const bool closes = ed->getWidth() == 1280 && ed->getHeight() == 900 && ! ed->isSidePanelOpen() && ! b8::shownIn (*sp, ed) && moved == 0
                            && ! p.apvts.state.hasProperty (gui::side::property) && ! panelButton->getToggleState();
        varyButton->onClick();
        refresh();
        const bool varyOpens = ed->isSidePanelOpen() && ed->sidePanelTab() == StarEditor::sideVary && varyButton->getToggleState() && ed->getWidth() == 1560;
        ed->setSidePanel (true, StarEditor::sideFromAudio);
        refresh();
        const bool toAudio = ed->sidePanelTab() == StarEditor::sideFromAudio && ! varyButton->getToggleState() && b8::shownIn (sp->audio, ed) && ! b8::shownIn (sp->vary, ed)
                             && (int) p.apvts.state.getProperty (gui::side::property, -1) == StarEditor::sideFromAudio;
        varyButton->onClick();
        refresh();
        const bool backToVary = ed->isSidePanelOpen() && ed->sidePanelTab() == StarEditor::sideVary;
        varyButton->onClick();
        refresh();
        const bool varyCloses = ! ed->isSidePanelOpen() && ed->getWidth() == 1280;
        check (closes && varyOpens && toAudio && backToVary && varyCloses,
               "the panel button closes it (1280 x 900, nothing else moved, nothing kept); the Vary button opens it on VARY, switches to VARY from FROM AUDIO, and closes it from VARY");
    }

    // ---- every control of the open panel lies inside what holds it and inside the panel
    ed->setSidePanel (true, StarEditor::sideVary);
    refresh();
    for (int t : { 0, 1 })
    {
        sp->showTab (t);
        std::vector<Component*> all;
        mapcheck::screen::collect (*sp, all, nullptr);
        int controls = 0, outside = 0;
        StringArray where;
        for (auto* c : all)
        {
            const bool control = dynamic_cast<Slider*> (c) != nullptr || dynamic_cast<Button*> (c) != nullptr || dynamic_cast<gui::CharacterDial*> (c) != nullptr
                                 || dynamic_cast<gui::WaveRange*> (c) != nullptr;
            if (! control || ! b8::shownIn (*c, ed)) continue;
            ++controls;
            if (! c->getParentComponent()->getLocalBounds().contains (c->getBounds()) || ! sp->getLocalBounds().contains (sp->getLocalArea (c, c->getLocalBounds())))
            { ++outside;  where.add (c->getTitle() + c->getName() + " " + c->getBounds().toString()); }
        }
        if (outside > 0) say ("^ outside: " + where.joinIntoString ("; "));
        check (controls >= 16 && outside == 0, String (t == 0 ? "VARY" : "FROM AUDIO") + ": every control lies inside what holds it and inside the panel (" + String (controls) + " controls)");
    }
    sp->showTab (0);
    refresh();

    // ---- VARY: New variations writes nothing; a variant button changes the sound, and one UNDO brings it back
    auto& vary = sp->vary;
    {
        const bool before = ! vary.variant[0]->isEnabled() && ! vary.original.isEnabled() && vary.make.isEnabled() && ! p.hasVariations();
        vary.amount.setValue (0.8, sendNotificationSync);
        vary.diversity.setValue (0.7, sendNotificationSync);
        p.undoManager.clearUndoHistory();
        const auto original = p.getSound();
        const auto heardBefore = b8::note (p);
        Witness witness;
        for (auto* q : p.getParameters()) q->addListener (&witness);
        vary.seedForTests = 5;
        vary.make.onClick();
        refresh();
        for (auto* q : p.getParameters()) q->removeListener (&witness);
        bool allOn = true;
        for (auto* b : vary.variant) allOn = allOn && b->isEnabled() && ! b->getToggleState();
        check (before && p.hasVariations() && allOn && witness.changed.empty() && ! p.undoManager.canUndo() && vary.original.getToggleState() && b8::soundNear (p, original),
               "VARY: the variant buttons are off until NEW VARIATIONS makes four; making them writes nothing and adds no UNDO step");

        vary.variant[1]->onClick();
        refresh();
        const auto second = p.getSound();
        const int changed = b8::differences (original, second);
        const float heardApart = b8::apart (heardBefore, b8::note (p));
        const auto history = ed->undoHistory();
        say ("variation 2 changes " + String (changed) + " parameters; a held note differs by " + String (heardApart, 3) + " of its strength; the tab says: \"" + vary.status
             + "\" and lists " + String (vary.changes.size()) + " changes, the first \"" + vary.changes[0].replaceCharacter ('\t', ' ') + "\"");
        check (changed > 0 && heardApart > 0.05f && p.getAuditioned() == 1 && vary.variant[1]->getToggleState() && ! vary.variant[0]->getToggleState()
                   && history.size() == 1 && history[0] == "Variation 2" && vary.status.contains ("Variation 2") && ! vary.changes.isEmpty(),
               "a variant button changes the sound (" + String (changed) + " parameters, and a held note sounds different), lights, and is one UNDO step; the tab lists what it changes");
        p.undoManager.undo();
        refresh();
        check (b8::soundNear (p, original) && p.getAuditioned() == -1 && ! p.undoManager.canUndo() && vary.original.getToggleState() && ! vary.variant[1]->getToggleState(),
               "one UNDO brings the sound back exactly as it was, and ORIGINAL lights again");
        p.undoManager.redo();
        refresh();
        const bool redone = b8::soundNear (p, second) && vary.variant[1]->getToggleState();
        vary.original.onClick();
        refresh();
        const bool toOriginal = b8::soundNear (p, original) && p.getAuditioned() == -1 && ed->undoHistory().size() == 2;
        vary.variant[3]->onClick();
        vary.keep.onClick();
        refresh();
        bool allOff = true;
        for (auto* b : vary.variant) allOff = allOff && ! b->isEnabled();
        const bool kept = ! p.hasVariations() && allOff && ! b8::soundNear (p, original);
        check (redone && toOriginal && kept, "REDO plays it again; ORIGINAL goes back (one step too); KEEP keeps the variation that plays and turns the four buttons off");

        // what may change
        for (auto& b : vary.groups) b.setToggleState (false, sendNotificationSync);
        refresh();
        const bool noneOff = ! vary.make.isEnabled() && vary.groupBits() == 0;
        vary.groups[1].setToggleState (true, sendNotificationSync);
        vary.seedForTests = 9;
        vary.make.onClick();
        refresh();
        StringArray strays;
        int moves = 0;
        for (int k = 0; k < mutate::numVariations; ++k)
            for (const auto& [id, v] : p.getVariation (k))
            {
                ++moves;
                const bool filterGroup = id.startsWith ("fil_") || id.startsWith ("ins");
                if (! filterGroup) strays.addIfNotAlreadyThere (id);
            }
        say ("with only FILTER ticked the four move " + String (moves) + " values" + (strays.isEmpty() ? String() : "; outside the filter and inserts: " + strays.joinIntoString (" ")));
        check (noneOff && vary.groupBits() == mutate::gFilter && moves > 0 && strays.isEmpty(),
               "with nothing ticked NEW VARIATIONS is off; with only FILTER ticked the variations move only the filter and the inserts");
        for (auto& b : vary.groups) b.setToggleState (true, sendNotificationSync);
        vary.keep.onClick();

        // the die on the header
        ed->setSidePanel (false);
        refresh();
        p.undoManager.clearUndoHistory();
        const auto before2 = p.getSound();
        if (die != nullptr) die->onClick();
        refresh();
        const auto h2 = ed->undoHistory();
        const bool rolled = ed->isSidePanelOpen() && ed->sidePanelTab() == StarEditor::sideVary && p.hasVariations() && p.getAuditioned() == 0 && h2.size() == 1
                            && h2[0] == "Variation 1" && ! b8::soundNear (p, before2) && vary.variant[0]->getToggleState();
        p.undoManager.undo();
        refresh();
        check (rolled && b8::soundNear (p, before2), "the die opens the panel on VARY, makes four new variations and plays the first: one UNDO step, and UNDO brings the sound back");
        vary.keep.onClick();
        refresh();
    }

    // ---- the six character knobs: each moves its parameters, one UNDO step per move; RESET and KEEP
    {
        auto& ch = sp->character;
        std::vector<Slider*> sliders;
        mapcheck::screen::collect (ch, sliders, nullptr);
        StringArray names;
        for (auto* d : ch.dials) names.add (mutate::characterName (d->which));
        check (ch.dials.size() == mutate::numCharacters && sliders.empty() && names == StringArray { "Complexity", "Bloom", "Wobble", "Thin", "Brightness", "Haze" }
                   && b8::shownIn (ch, ed) && ! ch.reset.isEnabled(),
               "CHARACTER: six knobs (" + names.joinIntoString (", ") + "), at the middle, and none is a slider the MAP could move to find its parameter");
        p.undoManager.clearUndoHistory();
        refresh();
        const auto start = p.getSound();
        const auto cutoff = pid::fil ("cutoff");
        auto* bright = ch.dial (mutate::chBrightness);
        bright->setValue (0.6f);
        refresh();
        const float cutoffUp = getParam (p, cutoff) / jmax (1.0f, start.get (cutoff));
        const bool brightOk = cutoffUp > 1.05f && std::abs (p.getCharacter (mutate::chBrightness) - 0.6f) < 1.0e-6f && ed->undoHistory().size() == 1 && ch.reset.isEnabled();
        // a drag on the Bloom knob, as the mouse would: up and to the right
        auto* bloom = ch.dial (mutate::chBloom);
        const auto c0 = bloom->getLocalBounds().getCentre().toFloat();
        const float attack0 = getParam (p, "amp_attack");
        bloom->mouseDown (mapcheck::screen::mouse (*bloom, c0, c0, false));
        bloom->mouseDrag (mapcheck::screen::mouse (*bloom, c0 + Point<float> (20.0f, -20.0f), c0, true));
        bloom->mouseDrag (mapcheck::screen::mouse (*bloom, c0 + Point<float> (40.0f, -40.0f), c0, true));
        ed->refreshForTests();                                                   // the mouse is still down here in a real drag; the frames go on
        bloom->mouseUp (mapcheck::screen::mouse (*bloom, c0 + Point<float> (40.0f, -40.0f), c0, true));
        refresh();
        const bool bloomOk = std::abs (bloom->getValue() - 0.5f) < 1.0e-3f && std::abs (p.getCharacter (mutate::chBloom) - 0.5f) < 1.0e-3f && getParam (p, "amp_attack") > attack0;
        say ("Brightness +60 % opens the cutoff " + String (cutoffUp, 2) + " times; a drag of Bloom to +50 % moves the amp attack from " + String (attack0, 2) + " to "
             + String (getParam (p, "amp_attack"), 2) + " ms; the undo list: " + ed->undoHistory().joinIntoString (" | "));
        check (brightOk && bloomOk, "a knob moves its parameters (Brightness opens the cutoff; a drag on Bloom lengthens the attack), and each move is one UNDO step");
        ch.reset.onClick();
        refresh();
        bool middle = true;
        for (auto* d : ch.dials) middle = middle && std::abs (d->getValue()) < 1.0e-6f && std::abs (p.getCharacter (d->which)) < 1.0e-6f;
        check (middle && b8::soundNear (p, start) && ! ch.reset.isEnabled(), "RESET puts all six knobs back to the middle and the sound back to where they started from");
        ch.dial (mutate::chHaze)->setValue (0.7f);
        refresh();
        const auto hazy = p.getSound();
        const int hazeMoves = b8::differences (start, hazy);
        ch.keep.onClick();
        refresh();
        bool middle2 = true;
        for (auto* d : ch.dials) middle2 = middle2 && std::abs (d->getValue()) < 1.0e-6f;
        bloom->mouseDoubleClick (mapcheck::screen::mouse (*bloom, c0, c0, false));
        refresh();
        check (hazeMoves > 0 && middle2 && b8::soundNear (p, hazy) && std::abs (bloom->getValue()) < 1.0e-6f,
               "KEEP puts the knobs back to the middle and keeps the sound (Haze had moved " + String (hazeMoves) + " parameters); a double-click puts a knob back to the middle");
    }

    // ---- the help labels name the panel's parts, the panel's buttons and PLAY
    {
        ed->showHelp (true);
        const auto labels = ed->helpLabels();
        bool inside = true;
        std::vector<gui::HelpLayer*> layers;
        mapcheck::screen::collect (*ed, layers, nullptr);
        if (layers.size() == 1) for (const auto& t : layers[0]->getTags()) inside = inside && Rectangle<int> (1560, 900).contains (t.area);
        bool all = layers.size() == 1 && inside;
        for (const char* want : { "Play view", "Vary", "New variation", "Side panel", "Vary or From Audio", "Character: six knobs that move the sound" }) all = all && labels.contains (want);
        ed->showHelp (false);
        ed->setSidePanel (false);
        ed->showHelp (true);
        const auto closedLabels = ed->helpLabels();
        ed->showHelp (false);
        check (all && ! closedLabels.contains ("Vary or From Audio") && closedLabels.contains ("Play view") && closedLabels.contains ("Side panel"),
               "help: the labels name PLAY and the three panel buttons, and the panel's tabs, its tab and its character knobs while it is open (" + String (labels.size()) + " labels)");
    }

    // ---- pictures, to look at
    if (const char* env = std::getenv ("SKWEEPY_B8_SHOTS"))
    {
        const File folder { String (env) };
        folder.createDirectory();
        p.loadFactoryPreset (12);
        ed->setSidePanel (true, StarEditor::sideVary);
        vary.seedForTests = 5;
        vary.make.onClick();
        vary.variant[1]->onClick();
        refresh();
        bool ok = b8::writeShot (*ed, folder, "b8_vary_1560.png", ed->getLocalBounds(), 1.0f);
        sp->character.dial (mutate::chBrightness)->setValue (0.35f);             // two knobs moved (the variation then no longer plays as made)
        sp->character.dial (mutate::chWobble)->setValue (-0.25f);
        refresh();
        ok = b8::writeShot (*ed, folder, "b8_character_2x.png", ed->getLocalArea (&sp->character, sp->character.getLocalBounds()), 2.0f) && ok;
        sp->character.reset.onClick();
        refresh();
        ok = b8::writeShot (*ed, folder, "b8_vary_panel_2x.png", ed->getLocalArea (sp, sp->getLocalBounds()), 2.0f) && ok;
        ed->showHelp (true);
        ok = b8::writeShot (*ed, folder, "b8_help_open.png", ed->getLocalBounds(), 1.0f) && ok;
        ed->showHelp (false);
        ed->setSidePanel (false);
        refresh();
        ok = b8::writeShot (*ed, folder, "b8_closed_1280.png", ed->getLocalBounds(), 1.0f) && ok;
        ok = b8::writeShot (*ed, folder, "b8_header_2x.png", { 0, 0, 1280, 48 }, 2.0f) && ok;
        say ("pictures of the side panel in " + folder.getFullPathName() + (ok ? "" : " (some failed)"));
    }
    base.reset();
    temp.deleteRecursively();
}

inline void fromAudioScreenChecks()
{
    std::cout << "---- B9: the side panel's FROM AUDIO tab" << std::endl;
    const auto say = [] (const String& s) { std::cout << "      " << s << std::endl; };
    const auto temp = File::getSpecialLocation (File::tempDirectory).getChildFile ("skweepy_magpipes_b9_" + String (Time::getMillisecondCounter()));
    temp.deleteRecursively();
    temp.createDirectory();

    // a test file: a factory preset's held note, 6 s long, written as a WAV
    const auto wav = temp.getChildFile ("held note.wav");
    {
        StarProcessor q;
        q.loadFactoryPreset (9);
        Player t (q);
        t.on (45, 100);  t.run (4.0);  t.off (45);  t.run (2.0);
        check (a9::writeAudio (wav, t.out, sr) && wav.getSize() > 10000, "B9: a test file is written (" + String (q.getFactoryPresets()[9].name) + ", note 45 held 4 s, 6 s in all, 48 kHz)");
    }
    StarProcessor p;
    p.setUserPresetFolder (temp);
    p.loadFactoryPreset (20);
    std::unique_ptr<AudioProcessorEditor> base (p.createEditor());
    auto* ed = dynamic_cast<StarEditor*> (base.get());
    std::vector<gui::SidePanel*> panels;
    if (ed != nullptr) mapcheck::screen::collect (*ed, panels, nullptr);
    if (ed == nullptr || panels.size() != 1) { check (false, "the editor holds one side panel");  temp.deleteRecursively();  return; }
    auto* sp = panels[0];
    auto* fa = &sp->audio;
    const auto refresh = [&] { p.apvts.copyState();  ed->refreshForTests();  ed->refreshForTests(); };
    ed->setSidePanel (true, StarEditor::sideFromAudio);
    refresh();

    // ---- loading: a drop on the tab
    {
        bool allOff = true;
        for (auto* b : fa->variant) allOff = allOff && ! b->isEnabled();
        const bool empty = ! fa->wave.isLoaded() && ! fa->make.isEnabled() && allOff && b8::shownIn (fa->load, ed) && ! b8::shownIn (fa->close, ed)
                           && b8::shownIn (*fa, ed) && b8::shownIn (fa->play, ed);
        const bool wants = fa->isInterestedInFileDrag ({ wav.getFullPathName() }) && fa->isInterestedInFileDrag ({ "/x/a.txt", "/x/b.FLAC" })
                           && ! fa->isInterestedInFileDrag ({ "/x/notes.txt" });
        fa->filesDropped ({ "/x/notes.txt", wav.getFullPathName() }, 20, 20);
        refresh();
        const auto r = fa->wave.range();
        say ("dropped: " + fa->wave.file.getFileName() + ", " + String (fa->wave.seconds(), 3) + " s; the chosen part " + String (r.start, 3) + " to " + String (r.end, 3) + " s");
        check (empty && wants, "FROM AUDIO: before a file there is LOAD AUDIO, no sound to make, the variant buttons are off; a drag is taken for "
                               + match::fileExtensions().joinIntoString (", ") + " files only; the play button is there outside the standalone app too");
        check (fa->wave.isLoaded() && fa->wave.file == wav && std::abs (fa->wave.seconds() - 6.0) < 0.01 && std::abs (r.start) < 1.0e-12 && std::abs (r.end - match::maxSeconds) < 1.0e-9
                   && fa->make.isEnabled() && b8::shownIn (fa->close, ed) && ! b8::shownIn (fa->load, ed),
               "a dropped file loads: its name and length (6 s) show, and the chosen part is its first 4 s (match::maxSeconds)");
        const auto bad = temp.getChildFile ("not sound.wav");
        bad.replaceWithText ("this is not a recording");
        const bool refused = ! fa->loadFile (bad) && ! fa->wave.isLoaded() && fa->message.isNotEmpty() && ! fa->make.isEnabled();
        say ("a file that is not sound: \"" + fa->message + "\"");
        fa->loadFile (wav);
        refresh();
        check (refused && fa->wave.isLoaded(), "a file that is not sound is refused with a plain message, and nothing can be made from it");
    }

    // ---- the chosen part: dragged on the waveform, never longer than 4 s
    {
        auto& w = fa->wave;
        w.setRange (1.0, 2.0);
        const auto a = w.detailArea();
        const auto y = a.getCentreY();
        const auto drag = [&w] (float from, float to, float atY)
        {
            const Point<float> d (from, atY), u (to, atY);
            w.mouseDown (mapcheck::screen::mouse (w, d, d, false));
            w.mouseDrag (mapcheck::screen::mouse (w, u, d, true));
            w.mouseUp (mapcheck::screen::mouse (w, u, d, true));
        };
        drag (w.xOf (2.0), a.getRight() + 30.0f, y);                             // the end, far to the right
        const auto r1 = w.range();
        drag (w.xOf (r1.start), a.getX() - 30.0f, y);                            // the start, far to the left
        const auto r2 = w.range();
        drag (w.xOf ((r2.start + r2.end) * 0.5), w.xOf ((r2.start + r2.end) * 0.5 - 0.5), y);   // the whole part, half a second back
        const auto r3 = w.range();
        const auto o = w.overviewArea();
        drag (o.getX() + 1.0f, o.getX() + 1.0f, o.getCentreY());                 // a click at the overview's start
        const auto r4 = w.range();
        drag (w.xOf (5.0), w.xOf (5.0), y);                                      // a click beside the part: it moves there (as far as it can)
        const auto r5 = w.range();
        drag (w.xOf (1.5), w.xOf (0.5), y);                                      // a drag beside it, leftwards: a new part
        const auto r6 = w.range();
        const auto text = [] (match::Range r) { return String (r.start, 3) + " to " + String (r.end, 3) + " s"; };
        say ("end dragged out: " + text (r1) + "; start dragged out: " + text (r2) + "; moved back: " + text (r3) + "; overview clicked: " + text (r4)
             + "; clicked at 5 s: " + text (r5) + "; dragged from 1.5 to 0.5 s: " + text (r6));
        const auto is = [] (double x, double want) { return std::abs (x - want) < 1.0e-3; };
        const auto near = [] (double x, double want) { return std::abs (x - want) < 0.03; };      // a pixel of the view is 6 s / 252
        check (is (r1.start, 1.0) && is (r1.length(), 4.0) && is (r2.start, 1.0) && is (r2.length(), 4.0) && is (r3.start, 0.5) && is (r3.length(), 4.0)
                   && is (r4.start, 0.0) && is (r4.length(), 4.0) && is (r5.start, 2.0) && is (r5.end, 6.0) && near (r6.start, 0.5) && near (r6.end, 1.5),
               "dragging the end out stops at 4 s (1 to 5 s); dragging the start out stops there too; dragging inside moves the whole part; a click on the overview "
               "or beside the part moves it there; a drag beside it makes a new part");
        w.setRange (0.5, 9.0);
        check (is (w.range().start, 0.5) && is (w.range().end, 4.5), "a part asked for longer than the limit is cut to 4 s (match::limitRange)");
        w.setRange (0.0, 4.0);
        // the preview's reading of the chosen part (the processor plays it: MagpipesCheckF1.h)
        const auto pv = match::previewOf (match::readClip (wav, 1.0, 3.0), sr);
        const bool read = pv != nullptr && pv->audio.getNumSamples() > 0;
        check (read && std::abs (pv->audio.getNumSamples() - 96000) <= 1 && std::abs (pv->rate - sr) < 1.0e-6 && pv->audio.getMagnitude (0, pv->audio.getNumSamples()) > 0.01f,
               "the preview reads exactly the chosen part (1 to 3 s: 96000 samples at 48 kHz) for its player");
    }

    // ---- cancel, then make four sounds
    {
        const int rev0 = p.getFromAudioRevision();
        fa->seedForTests = 3;
        fa->make.onClick();
        refresh();
        const bool working = p.isMakingFromAudio() && fa->make.getButtonText() == "CANCEL" && fa->make.isEnabled();
        fa->make.onClick();                                                      // CANCEL
        const auto until = Time::getMillisecondCounterHiRes() + 30000.0;
        while (p.isMakingFromAudio() && Time::getMillisecondCounterHiRes() < until) { Thread::sleep (5);  ed->refreshForTests(); }
        refresh();
        bool off = true;
        for (auto* b : fa->variant) off = off && ! b->isEnabled();
        say ("cancelled: \"" + fa->message + "\" (revision " + String (rev0) + " -> " + String (p.getFromAudioRevision()) + ")");
        check (working && ! p.isMakingFromAudio() && fa->make.getButtonText() == "MAKE SOUNDS" && fa->message.contains ("Cancelled") && off,
               "MAKE SOUNDS starts the work and becomes CANCEL; CANCEL stops it: the button is MAKE SOUNDS again, the tab says Cancelled, and no sound is offered");

        fa->imagine.setValue (0.2, sendNotificationSync);
        fa->diversity.setValue (0.6, sendNotificationSync);
        const int rev1 = p.getFromAudioRevision();
        fa->seedForTests = 11;
        const auto t0 = Time::getMillisecondCounterHiRes();
        fa->make.onClick();
        float most = 0.0f;
        bool barMoved = false;
        const auto limit = t0 + 120000.0;
        while ((p.getFromAudioRevision() == rev1 || p.isMakingFromAudio()) && Time::getMillisecondCounterHiRes() < limit)
        {
            Thread::sleep (20);
            ed->refreshForTests();
            if (p.isMakingFromAudio()) { most = jmax (most, fa->progress);  barMoved = barMoved || fa->progress > 0.0f; }
        }
        refresh();
        const double took = (Time::getMillisecondCounterHiRes() - t0) / 1000.0;
        const auto res = p.getFromAudioResult();
        bool on = true, named = true;
        for (int k = 0; k < fa->variant.size(); ++k)
        {
            on = on && fa->variant[k]->isEnabled();
            named = named && res.variant[(size_t) k].presetName.isNotEmpty() && fa->variant[k]->getTooltip().contains (res.variant[(size_t) k].presetName);
        }
        StringArray from;
        for (const auto& v : res.variant) from.add (v.presetName + " (play " + match::noteName (v.playNote) + ")");
        say ("made in " + String (took, 1) + " s: " + from.joinIntoString (", ") + "; the tab says \"" + fa->message + "\"; the bar went up to " + gui::side::percent (most));
        check (res.ok && fa->variant.size() == match::numVariants && on && named && fa->make.getButtonText() == "MAKE SOUNDS" && fa->message.contains ("Nearest")
                   && std::abs (res.range.start - 0.0) < 1.0e-6 && std::abs (res.range.end - 4.0) < 1.0e-6 && std::abs (fa->progress - 1.0f) < 1.0e-6f && took < 120.0,
               "MAKE SOUNDS yields four sounds from the chosen part (0 to 4 s), each button named after the preset it grew from; the tab names the nearest presets");
        if (! barMoved) say ("(the work ended before a frame saw the bar move)");
    }

    // ---- a variant button loads one as one UNDO step
    {
        refresh();
        p.undoManager.clearUndoHistory();
        const auto before = p.getSound();
        fa->variant[2]->onClick();
        refresh();
        const auto history = ed->undoHistory();
        const bool loaded = p.getFromAudioAuditioned() == 2 && fa->variant[2]->getToggleState() && ! fa->variant[0]->getToggleState() && b8::differences (before, p.getSound()) > 0
                            && history.size() == 1 && history[0] == "Sound from audio 3" && fa->caption.contains ("Sound 3");
        say ("sound 3: \"" + fa->caption + "\"");
        p.undoManager.undo();
        refresh();
        check (loaded && b8::soundNear (p, before) && ! fa->variant[2]->getToggleState() && ! p.undoManager.canUndo(),
               "a variant button loads that sound and lights: one UNDO step (\"Sound from audio 3\"), and UNDO brings the sound back exactly");
    }

    // ---- closing the file keeps the sounds; the panel opens again on FROM AUDIO with them
    {
        fa->close.onClick();
        refresh();
        const bool closed = ! fa->wave.isLoaded() && ! fa->make.isEnabled() && fa->variant[0]->isEnabled() && b8::shownIn (fa->load, ed);
        base.reset();
        base.reset (p.createEditor());
        ed = dynamic_cast<StarEditor*> (base.get());
        panels.clear();
        if (ed != nullptr) mapcheck::screen::collect (*ed, panels, nullptr);
        bool again = false;
        if (ed != nullptr && panels.size() == 1)
        {
            sp = panels[0];
            fa = &sp->audio;
            refresh();
            again = ed->isSidePanelOpen() && ed->sidePanelTab() == StarEditor::sideFromAudio && fa->variant[3]->isEnabled() && fa->message.contains ("Nearest");
        }
        check (closed && again, "closing the file keeps the four sounds; the editor opens again on FROM AUDIO, and they are still there to load");
        if (! again) { base.reset();  temp.deleteRecursively();  return; }
    }

    // ---- pictures, to look at
    if (const char* env = std::getenv ("SKWEEPY_B8_SHOTS"))
    {
        const File folder { String (env) };
        folder.createDirectory();
        fa->loadFile (wav);
        fa->wave.setRange (0.25, 2.75);
        fa->variant[1]->onClick();
        refresh();
        bool ok = b8::writeShot (*ed, folder, "b9_from_audio_1560.png", ed->getLocalBounds(), 1.0f);
        ok = b8::writeShot (*ed, folder, "b9_from_audio_panel_2x.png", ed->getLocalArea (sp, sp->getLocalBounds()), 2.0f) && ok;
        fa->unload();
        refresh();
        ok = b8::writeShot (*ed, folder, "b9_from_audio_empty_2x.png", ed->getLocalArea (sp, sp->getLocalBounds()), 2.0f) && ok;
        say ("pictures of the FROM AUDIO tab in " + folder.getFullPathName() + (ok ? "" : " (some failed)"));
    }
    base.reset();
    temp.deleteRecursively();
}

} // namespace magcheck
