// The Magpipes check tool: the checks of the editor. The saucer and its pop-ups, every parameter within reach, the MAP on the
// screen, and the MORE panel. Track B (the screen) adds its checks here. The sound's checks are in MagpipesCheckEngine.h.
#pragma once

#include "MagpipesCheckBase.h"
#include "MapUiCheck.h"
#include "ui/LoudnessPanel.h"
#include "ui/MapPanel.h"
#include "star/ui/StarEditor.h"
#include "star/ui/StarMore.h"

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

} // namespace magcheck
