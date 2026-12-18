// MAP on the screen (the MAP pill and its panel), checked with a real editor and no human. Every check tool calls checkMapUi()
// with its plug-in's editor: the pill is there and opens the panel; a control is picked by taking hold of it and gets its
// value back; a controller moved after that is learnt; a modulator is connected by a click before or after the control, and by
// dragging it onto a control; every slider, menu and switch in the editor is moved and put back to see that the panel can tell
// which parameter it drives and leaves it exactly as it was; the list shows the routes, its amount sliders and remove buttons
// work; closing the panel gives the controls back.
//
// The pill, the chips and the panel's title bar are worked through their own mouse handlers with made-up mouse events, and the
// panel's timer by calling tick(). The plug-in's own controls are worked through what a mouse would do to them: a gesture
// opens on the parameter and the slider is moved.
#pragma once

#include <algorithm>
#include <cmath>
#include <iostream>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "ModMap.h"
#include "ui/MapPanel.h"

namespace mapcheck
{
using namespace juce;

namespace screen
{
    // everything of one kind inside a component, however deep; `skip` and what is inside it are left out
    template <typename T>
    void collect (Component& in, std::vector<T*>& out, const Component* skip)
    {
        for (auto* c : in.getChildren())
        {
            if (c == skip) continue;
            if (auto* t = dynamic_cast<T*> (c)) out.push_back (t);
            collect (*c, out, skip);
        }
    }

    // a mouse event made up for a component: where the pointer is, where the button went down, whether it has moved since
    inline MouseEvent mouse (Component& c, Point<float> at, Point<float> downAt, bool dragged)
    {
        return { Desktop::getInstance().getMainMouseSource(), at, ModifierKeys::leftButtonModifier, MouseInputSource::defaultPressure,
                 MouseInputSource::defaultOrientation, MouseInputSource::defaultRotation, MouseInputSource::defaultTiltX, MouseInputSource::defaultTiltY,
                 &c, &c, Time::getCurrentTime(), downAt, Time::getCurrentTime(), 1, dragged };
    }
    inline MouseEvent click (Component& c)
    {
        const auto at = c.getLocalBounds().getCentre().toFloat();
        return mouse (c, at, at, false);
    }

    // sees every parameter change and gesture for itself, so the panel's answers can be held against what really happened
    struct Witness final : AudioProcessorParameter::Listener
    {
        std::vector<int> changed;
        int begins = 0, ends = 0;
        void parameterValueChanged (int i, float) override      { if (std::find (changed.begin(), changed.end(), i) == changed.end()) changed.push_back (i); }
        void parameterGestureChanged (int, bool starting) override   { if (starting) ++begins; else ++ends; }
        void reset()                                             { changed.clear();  begins = ends = 0; }
    };

    inline bool same (float a, float b)     { return ! (a < b || b < a); }
    inline bool sameD (double a, double b)  { return ! (a < b || b < a); }

    // what a control shows, as one number: a slider's value, a menu's item, a switch's state
    inline double shownBy (Component& c)
    {
        if (auto* s = dynamic_cast<Slider*> (&c))    return s->getValue();
        if (auto* b = dynamic_cast<ComboBox*> (&c))  return (double) b->getSelectedId();
        if (auto* t = dynamic_cast<Button*> (&c))    return t->getToggleState() ? 1.0 : 0.0;
        return 0.0;
    }
    inline double farEnd (const Slider& s)  { return s.getValue() - s.getMinimum() < (s.getMaximum() - s.getMinimum()) * 0.5 ? s.getMaximum() : s.getMinimum(); }
}

template <typename Check>
void checkMapUi (AudioProcessorEditor& ed, skweepy::map::ModMap& m, Check&& check, int cc = 20)
{
    namespace map = skweepy::map;
    using namespace screen;
    using skweepy::ui::MapButton;
    using skweepy::ui::MapPanel;
    std::cout << "---- mapping, on the screen" << std::endl;
    const auto say = [] (const String& s) { std::cout << "      " << s << std::endl; };
    const auto mentions = [] (const String& text, const String& name) { return name.isNotEmpty() && text.contains (name.substring (0, 24)); };
    const auto modRoute = [&m] (int source, int p)
    {
        for (int r = 0; r < map::maxRoutes; ++r)
            if (m.route (r).kind == map::mod && m.route (r).source == source && m.route (r).param == p) return r;
        return -1;
    };
    const float tol = 0.004f;

    auto* proc = ed.getAudioProcessor();
    proc->setRateAndBufferSizeDetails (48000.0, 512);
    proc->prepareToPlay (48000.0, 512);
    AudioBuffer<float> buf (jmax (2, proc->getTotalNumInputChannels(), proc->getTotalNumOutputChannels()), 512);
    const auto block = [&] (const MidiMessage* message)
    {
        MidiBuffer midi;
        if (message != nullptr) midi.addEvent (*message, 0);
        buf.clear();
        proc->processBlock (buf, midi);
    };
    m.clear();

    // ---- 1. the pill, and the panel it opens
    auto* button = MapButton::findIn (ed);
    check (button != nullptr, "the editor has a MAP pill");
    if (button == nullptr) return;
    {
        const auto at = ed.getLocalArea (button, button->getLocalBounds());
        bool onScreen = button->isVisible() && ! button->getBounds().isEmpty() && ed.getLocalBounds().contains (at);
        for (auto* c = button->getParentComponent(); c != nullptr && c != &ed; c = c->getParentComponent()) onScreen = onScreen && c->isVisible();
        say ("the MAP pill: " + at.toString() + " in an editor of " + String (ed.getWidth()) + " x " + String (ed.getHeight()));
        check (onScreen && ! button->isOpen() && ! m.isPicking() && button->shownRoutes() == 0, "it is on the screen, closed, with nothing to count; the controls work as usual");
    }
    button->mouseUp (click (*button));
    auto* panel = button->getPanel();
    check (panel != nullptr && button->isOpen() && m.isPicking(), "a click on it opens the panel, and the map waits for a control to be touched");
    if (panel == nullptr) return;
    auto* host = panel->getParentComponent();
    {
        say ("the panel: " + panel->getBounds().toString() + " inside " + host->getLocalBounds().toString() + "; " + String (panel->numChips()) + " modulators to choose from");
        say ("it says: \"" + panel->statusText() + "\"");
        check (host != nullptr && host->getLocalBounds().contains (panel->getBounds()) && panel->getWidth() >= 300 && panel->getHeight() >= 300, "the panel lies wholly inside the editor");
        check (panel->statusText().containsIgnoreCase ("click any knob") && panel->numChips() == m.numSources() && panel->numRows() == 0,
               "it says what to do first, and shows every modulator (" + String (m.numOwnSources()) + " of the plug-in's own, LFO A and LFO B) and no routes");
    }
    const auto centreOf = [&] (Component& c) { return host->getLocalPoint (&c, c.getLocalBounds().getCentre()); };
    const auto visibleAt = [&] (Component& c) { return panel->controlAt (centreOf (c)) == &c; };      // on the screen, and what a drop there finds

    // ---- 2. every slider, menu and switch in the editor: the panel can tell which parameter each drives, and leaves it as it was
    struct Found { Component* control;  int param; };
    std::vector<Found> sliders, menus, switches, tagged;
    {
        std::vector<Slider*> allSliders;  std::vector<ComboBox*> allMenus;  std::vector<Button*> allButtons;  std::vector<Component*> all;
        collect (ed, allSliders, panel);  collect (ed, allMenus, panel);  collect (ed, allButtons, panel);  collect (ed, all, panel);
        std::vector<Component*> controls;
        for (auto* s : allSliders) controls.push_back (s);
        for (auto* b : allMenus) controls.push_back (b);
        int plainButtons = 0;
        for (auto* b : allButtons)
        {
            if (dynamic_cast<Slider*> (b->getParentComponent()) != nullptr) continue;                 // a slider's own +/- buttons
            if (b->getClickingTogglesState() && b->getRadioGroupId() == 0) controls.push_back (b); else ++plainButtons;
        }

        std::vector<int> fromProc ((size_t) proc->getParameters().size(), -1);
        for (int i = 0; i < m.numParams(); ++i) fromProc[(size_t) m.param (i)->getParameterIndex()] = i;
        Witness witness;
        for (auto* q : proc->getParameters()) q->addListener (&witness);
        // each parameter three ways: on its 0..1 scale, its own value, and the value as heard
        const auto values = [&m]
        {
            std::vector<float> v;
            for (int i = 0; i < m.numParams(); ++i) { v.push_back (m.param (i)->getValue());  v.push_back (m.state().getRawParameterValue (m.paramId (i))->load());  v.push_back (m.heardValue (i)); }
            return v;
        };

        int resolved[3] = { 0, 0, 0 }, count[3] = { 0, 0, 0 };
        int wrong = 0, missed = 0, controlsMoved = 0, paramsMoved = 0, heardMoved = 0, lastBit = 0, gesturesLeftOpen = 0, linked = 0;
        float lastBitMost = 0.0f;
        StringArray trouble, lastBitIds;
        for (auto* c : controls)
        {
            const int kind = dynamic_cast<Slider*> (c) != nullptr ? 0 : dynamic_cast<ComboBox*> (c) != nullptr ? 1 : 2;
            ++count[kind];
            const double shownBefore = shownBy (*c);
            const auto before = values();
            witness.reset();
            const int p = panel->probe (*c);
            const auto after = values();
            if (c->getProperties().contains (skweepy::ui::mapParamProperty))         // it names its parameter (or says it has none): it must not be moved
            {
                if (! witness.changed.empty() || witness.begins > 0 || ! sameD (shownBy (*c), shownBefore)) { ++wrong;  trouble.add ("a control that names its parameter was moved all the same"); }
                --count[kind];                                                       // counted with the controls that name their parameter
                if (p >= 0) (kind == 0 ? sliders : kind == 1 ? menus : switches).push_back ({ c, p });
                continue;
            }
            if (! sameD (shownBy (*c), shownBefore)) { ++controlsMoved;  trouble.add ("a control shows " + String (shownBy (*c), 9) + ", was " + String (shownBefore, 9)); }
            // The parameter itself can only be asked to go back by its 0..1 value, and a default that its own scale cannot give back
            // exactly comes back one bit away: counted and shown, and held to what the map itself calls unmoved (a millionth).
            bool moved = false, heard = false, bit = false;
            for (size_t i = 0; i < before.size(); ++i)
            {
                if (same (before[i], after[i])) continue;
                const auto id = m.paramId ((int) i / 3);
                if (i % 3 != 0)                               { heard = true;  trouble.addIfNotAlreadyThere (id + " is " + String (after[i], 9) + ", was " + String (before[i], 9)); }
                else if (std::abs (after[i] - before[i]) > 1.0e-6f) { moved = true;  trouble.addIfNotAlreadyThere (id + " (0..1) is " + String (after[i], 9) + ", was " + String (before[i], 9)); }
                else                                          { bit = true;  lastBitMost = jmax (lastBitMost, std::abs (after[i] - before[i]));  lastBitIds.addIfNotAlreadyThere (id); }
            }
            if (moved) ++paramsMoved;
            if (heard) ++heardMoved;
            if (bit) ++lastBit;
            if (witness.begins != witness.ends) ++gesturesLeftOpen;
            bool seen = false;
            for (int i : witness.changed) seen = seen || fromProc[(size_t) i] == p;
            if (p >= 0)
            {
                ++resolved[kind];
                if (! seen) { ++wrong;  trouble.add ("the panel says " + m.paramId (p) + ", which did not change"); }
                if (witness.changed.size() > 1) ++linked;
                (kind == 0 ? sliders : kind == 1 ? menus : switches).push_back ({ c, p });
            }
            else if (! witness.changed.empty()) { ++missed;  trouble.add ("a control moved " + m.paramId (fromProc[(size_t) witness.changed[0]]) + " and the panel did not see it"); }
        }
        for (auto* q : proc->getParameters()) q->removeListener (&witness);

        int badTags = 0;
        for (auto* c : all)
            if (c->getProperties().contains (skweepy::ui::mapParamProperty))
            {
                const auto id = c->getProperties()[skweepy::ui::mapParamProperty].toString();
                const int p = m.indexOf (id);
                if (p >= 0) tagged.push_back ({ c, p });
                else if (id.isNotEmpty()) { ++badTags;  trouble.add ("a control names a parameter that is not there: " + id); }
            }

        say (String (count[0]) + " sliders (" + String (resolved[0]) + " drive a parameter), " + String (count[1]) + " menus (" + String (resolved[1]) + "), "
             + String (count[2]) + " switches (" + String (resolved[2]) + "); " + String (plainButtons) + " buttons that do not toggle, or are one of a group, left alone; "
             + String ((int) tagged.size()) + " controls that name their parameter" + (linked > 0 ? "; " + String (linked) + " controls move more than one parameter" : String()));
        for (int i = 0; i < jmin (8, trouble.size()); ++i) say ("^ " + trouble[i]);
        const char* names[3] = { "slider", "menu", "switch" };
        for (int k = 0; k < 3; ++k)
        {
            if (count[k] > 0) check (resolved[k] > 0, String ("moving a ") + names[k] + " and putting it back tells the panel which parameter it drives (" + String (resolved[k]) + " of " + String (count[k]) + ")");
            else              say (String ("(this editor has no ") + names[k] + " of the usual kind)");
        }
        check (resolved[0] + resolved[1] + resolved[2] + (int) tagged.size() > 0 && badTags == 0, "there are controls a modulator can be dropped on");
        check (wrong == 0 && missed == 0, "what the panel finds is the parameter that really changed, and it misses none");
        if (lastBit > 0)
            say (String (lastBit) + " of them leave the parameter's 0..1 value one bit away from where it was (by " + String ((double) lastBitMost, 10)
                 + " at most; its own value and the value heard are unchanged): " + lastBitIds.joinIntoString (" "));
        check (controlsMoved == 0 && gesturesLeftOpen == 0 && m.numRoutes() == 0,
               "afterwards every control shows exactly what it did, and no gesture is left open (" + String (controlsMoved) + " controls differ)");
        check (heardMoved == 0 && paramsMoved == 0,
               "and every parameter is where it was: its own value and the value heard exactly (" + String (heardMoved) + " differ), its 0..1 value within a millionth ("
                   + String (paramsMoved) + " further off, " + String (lastBit) + " by one bit)");
    }

    // the controls the rest is tried on: sliders of smooth parameters, the ones on the screen first
    std::vector<Found> knobs;
    for (int pass = 0; pass < 2; ++pass)
        for (const auto& f : sliders)
        {
            auto* q = m.param (f.param);
            if (q->isDiscrete() || q->isBoolean() || visibleAt (*f.control) != (pass == 0)) continue;
            bool have = false;
            for (const auto& k : knobs) have = have || k.param == f.param;
            if (! have) knobs.push_back (f);
        }
    if (knobs.empty())
    {
        say ("(no slider of the usual kind drives a smooth parameter here: the parameters are taken hold of directly)");
        for (int i = 0; i < m.numParams() && knobs.size() < 3; ++i)
            if (! m.param (i)->isDiscrete() && ! m.param (i)->isBoolean() && ! m.paramId (i).startsWith ("lufs_")) knobs.push_back ({ nullptr, i });
    }
    check (! knobs.empty(), "there is a parameter to try the mapping on");
    if (knobs.empty()) return;
    const Found k1 = knobs[0], k2 = knobs[knobs.size() > 1 ? 1 : 0], k3 = knobs[knobs.size() > 2 ? 2 : 0];
    // what a mouse does to a control: it takes hold (a gesture opens, the control moves and takes its parameter along), and lets go
    const auto hold = [&m] (const Found& k)
    {
        auto* q = m.param (k.param);
        q->beginChangeGesture();
        if (auto* s = dynamic_cast<Slider*> (k.control)) s->setValue (farEnd (*s), sendNotificationSync);
        else q->setValueNotifyingHost (q->getValue() < 0.5f ? 0.9f : 0.1f);
    };
    const auto letGo = [&m] (const Found& k) { m.param (k.param)->endChangeGesture(); };
    const auto chipClick = [&] (int source) { if (auto* c = panel->chip (source)) c->mouseUp (click (*c)); };

    // ---- 3. (a) pick a control, then move a controller
    {
        auto* q = m.param (k1.param);
        auto* s = dynamic_cast<Slider*> (k1.control);
        const float before = q->getValue();
        const double shownBefore = s != nullptr ? s->getValue() : 0.0;
        hold (k1);
        const bool moved = ! same (q->getValue(), before);
        panel->tick();
        const bool picked = panel->pickedParam() == k1.param, leftAlone = ! same (q->getValue(), before), learning = m.learning() == k1.param;
        const String said = panel->statusText();
        letGo (k1);
        panel->tick();
        const bool back = same (q->getValue(), before) && (s == nullptr || sameD (s->getValue(), shownBefore));
        say ("took hold of \"" + m.paramName (k1.param) + "\" (" + m.paramId (k1.param) + "); it says: \"" + said + "\"");
        check (moved && picked, "(a) taking hold of a control picks its parameter: the touch really reaches the control");
        check (leftAlone && back, "its value is left alone while it is held, and is exactly what it was once it is let go (" + String (q->getValue(), 6) + ", was " + String (before, 6) + ")");
        if (m.takesMidi())
        {
            check (mentions (said, m.paramName (k1.param)) && said.containsIgnoreCase ("picked") && said.containsIgnoreCase ("MIDI controller") && learning,
                   "the panel names it and asks for a controller or a modulator; the map is waiting to learn");
            const auto message = MidiMessage::controllerEvent (1, cc, 90);
            block (&message);
            panel->tick();
            int r = -1;
            for (int i = 0; i < map::maxRoutes; ++i) if (m.route (i).kind == map::midi && m.route (i).cc == cc && m.route (i).param == k1.param) r = i;
            say ("after CC " + String (cc) + " it says: \"" + panel->statusText() + "\"; the list: \"" + panel->rowText (0) + "\"");
            check (r >= 0 && m.numRoutes() == 1 && panel->pickedParam() < 0 && m.learning() < 0, "moving a controller then maps it to that control");
            check (panel->statusText().startsWith (map::ccName (cc) + " now moves ") && mentions (panel->statusText(), m.paramName (k1.param)), "the panel says so");
            check (panel->numRows() == 1 && panel->rowRoute (0) == r && panel->selectedRoute() == r && panel->rowText (0) == map::ccName (cc) + " -> " + m.paramName (k1.param),
                   "and the route is in the list, marked, with its range slider (" + String (panel->rowAmount (0) != nullptr ? panel->rowAmount (0)->getValue() : 0.0, 0) + " %)");
            m.serviceMidi();
            panel->tick();  panel->tick();
            check (std::abs (q->getValue() - 90.0f / 127.0f) < tol && (s == nullptr || ! sameD (s->getValue(), shownBefore)),
                   "the controller turns the knob on the screen, and the open panel leaves it there (" + String (q->getValue(), 4) + ", wanted " + String (90.0f / 127.0f, 4) + ")");
        }
        else
        {
            check (mentions (said, m.paramName (k1.param)) && said.containsIgnoreCase ("picked") && ! said.containsIgnoreCase ("MIDI") && ! said.containsIgnoreCase ("controller") && m.learning() < 0,
                   "the panel names it and asks for a modulator (this plug-in takes no MIDI: no word of controllers)");
            // No controller will come to take the pick, so a modulator does. The route is taken away again: what follows starts
            // with nothing picked, as it does after a controller was learnt.
            const int lfo = m.numOwnSources();
            chipClick (lfo);
            const int r = modRoute (lfo, k1.param);
            check (r >= 0 && panel->pickedParam() < 0 && panel->selectedRoute() == r, "a click on a modulator then connects it to the picked control");
            m.removeRoute (r);
            panel->tick();
        }
    }

    // ---- 4. (b) a modulator first, then the control; and a control first, then the modulator
    const int lfoA = m.numOwnSources(), lfoB = lfoA + 1, first = m.numOwnSources() > 0 ? 0 : lfoB;
    {
        const int routesBefore = m.numRoutes();
        chipClick (lfoA);
        const bool lit = panel->litSource() == lfoA;
        const String said = panel->statusText();
        auto* q = m.param (k2.param);
        const float before = q->getValue();
        hold (k2);  panel->tick();  letGo (k2);  panel->tick();
        const int r = modRoute (lfoA, k2.param);
        say ("clicked LFO A; it says: \"" + said + "\"; then took hold of \"" + m.paramName (k2.param) + "\"; it says: \"" + panel->statusText() + "\"");
        check (lit && mentions (said, m.source (lfoA).name), "(b) a click on a modulator lights it, and the panel asks for a control");
        check (r >= 0 && m.numRoutes() == routesBefore + 1 && panel->selectedRoute() == r && panel->litSource() < 0 && same (q->getValue(), before),
               "the next control touched is connected to it, the route is marked in the list, and the control's value is put back");
        check (r >= 0 && std::abs (m.route (r).amount - MapPanel::newAmount) < 1.0e-6f && mentions (panel->statusText(), m.paramName (k2.param)) && panel->statusText().contains (" now moves "),
               "a new route starts at " + String (roundToInt (MapPanel::newAmount * 100.0f)) + " %, and the panel says what now moves what");

        chipClick (lfoB);  chipClick (lfoB);
        check (panel->litSource() < 0 && m.numRoutes() == routesBefore + 1, "a second click on a lit modulator lets it go");

        auto* q3 = m.param (k3.param);
        const float before3 = q3->getValue();
        hold (k3);  panel->tick();  letGo (k3);  panel->tick();
        const bool picked = panel->pickedParam() == k3.param;
        chipClick (first);
        const int r3 = modRoute (first, k3.param);
        check (picked && r3 >= 0 && panel->selectedRoute() == r3 && panel->pickedParam() < 0 && m.learning() < 0 && same (q3->getValue(), before3),
               "(a) pick a control, then click a modulator (" + m.source (first).name + " -> " + m.paramName (k3.param) + "): connected, and the wait for a controller is over");
    }

    // ---- 5. (c) drag a modulator onto a control
    {
        int dropped = 0, good = 0;
        StringArray done;
        const auto dragOnto = [&] (const Found& f, int source, const char* what)
        {
            if (! host->getLocalBounds().contains (centreOf (*f.control))) return;
            if (panel->getBounds().contains (centreOf (*f.control)))                 // the card is in the way: move it, as the player would
                panel->moveTo ({ centreOf (*f.control).x > host->getWidth() / 2 ? 4 : host->getWidth(), centreOf (*f.control).y > host->getHeight() / 2 ? 4 : host->getHeight() });
            if (! visibleAt (*f.control)) return;
            auto* chip = panel->chip (source);
            const auto from = chip->getLocalBounds().getCentre().toFloat(), to = chip->getLocalPoint (host, centreOf (*f.control)).toFloat();
            const double shownBefore = shownBy (*f.control);
            const float before = m.param (f.param)->getValue();
            chip->mouseDrag (mouse (*chip, to, from, true));
            const bool outlined = panel->isDragging() && panel->outlined() == host->getLocalArea (f.control, f.control->getLocalBounds());
            chip->mouseUp (mouse (*chip, to, from, true));
            const int r = modRoute (source, f.param);
            ++dropped;
            const bool ok = outlined && r >= 0 && panel->selectedRoute() == r && ! panel->isDragging() && sameD (shownBy (*f.control), shownBefore) && same (m.param (f.param)->getValue(), before);
            if (ok) ++good;
            done.add (String (what) + " \"" + m.paramName (f.param) + "\"" + (ok ? "" : " (NOT connected)"));
        };
        const auto firstVisible = [&] (const std::vector<Found>& from) -> const Found*
        {
            for (const auto& f : from) if (host->getLocalBounds().contains (centreOf (*f.control)) && (visibleAt (*f.control) || panel->getBounds().contains (centreOf (*f.control)))) return &f;
            return nullptr;
        };
        if (const auto* f = firstVisible (sliders))  dragOnto (*f, lfoB, "a slider");
        if (const auto* f = firstVisible (menus))    dragOnto (*f, lfoB, "a menu");
        if (const auto* f = firstVisible (switches)) dragOnto (*f, lfoB, "a switch");
        if (const auto* f = firstVisible (tagged))   dragOnto (*f, lfoB, "a control that names its parameter");
        say ("dragged LFO B onto: " + (done.isEmpty() ? String ("nothing (no control on the first page can take a drop)") : done.joinIntoString (", ")) + "; it says: \"" + panel->statusText() + "\"");
        check (dropped > 0 && good == dropped, "(c) dragging a modulator outlines the control under the pointer; letting go connects it and leaves the control exactly as it was ("
                                                  + String (good) + " of " + String (dropped) + " kinds of control)");

        // let go over something that is not a control: the panel says so, and a click finishes the job
        const int routesBefore = m.numRoutes();
        auto* chip = panel->chip (lfoA);
        const auto from = chip->getLocalBounds().getCentre().toFloat(), to = chip->getLocalPoint (host, centreOf (*button)).toFloat();
        chip->mouseDrag (mouse (*chip, to, from, true));
        const bool nothingOutlined = panel->isDragging() && panel->outlined().isEmpty();
        chip->mouseUp (mouse (*chip, to, from, true));
        const String said = panel->statusText();
        const bool stayedLit = panel->litSource() == lfoA && m.numRoutes() == routesBefore;
        hold (k1);  panel->tick();  letGo (k1);  panel->tick();
        check (nothingOutlined && said == "Could not tell which control that is. Click it instead." && stayedLit && modRoute (lfoA, k1.param) >= 0 && m.numRoutes() == routesBefore + 1,
               "let go over something that is not a control, the panel says \"" + said + "\", the modulator stays lit, and the click connects it");

        // a control of another kind names its parameter: nothing is moved to find it (the pill stands in for such a control)
        {
            Witness witness;
            for (auto* q : proc->getParameters()) q->addListener (&witness);
            skweepy::ui::setMapParam (*button, m.paramId (k2.param));
            auto* other = panel->chip (first);
            const auto otherFrom = other->getLocalBounds().getCentre().toFloat(), otherTo = other->getLocalPoint (host, centreOf (*button)).toFloat();
            other->mouseDrag (mouse (*other, otherTo, otherFrom, true));
            const bool outlined = panel->outlined() == host->getLocalArea (button, button->getLocalBounds());
            other->mouseUp (mouse (*other, otherTo, otherFrom, true));
            button->getProperties().remove (skweepy::ui::mapParamProperty);
            for (auto* q : proc->getParameters()) q->removeListener (&witness);
            check (outlined && modRoute (first, k2.param) >= 0 && panel->selectedRoute() == modRoute (first, k2.param) && witness.changed.empty() && witness.begins == 0,
                   "a control that names its parameter (setMapParam) takes a drop with nothing moved to find it");
        }
        // the name under a knob, or a menu's caption, belongs to the one control it frames
        {
            bool tried = false;
            for (const auto* list : { &sliders, &menus })
                for (const auto& f : *list)
                {
                    auto* frame = f.control->getParentComponent();
                    if (tried || frame == nullptr || frame == host || ! visibleAt (*f.control)) continue;
                    int inside = 0;
                    for (auto* c : frame->getChildren())
                        if (c->isVisible() && (dynamic_cast<Slider*> (c) != nullptr || dynamic_cast<ComboBox*> (c) != nullptr || dynamic_cast<Button*> (c) != nullptr)) ++inside;
                    const Point<int> spots[] = { { frame->getWidth() / 2, frame->getHeight() - 3 }, { frame->getWidth() / 2, 3 } };
                    for (const auto spot : spots)
                    {
                        if (tried || inside != 1 || f.control->getBounds().contains (spot) || frame->getComponentAt (spot) != frame
                            || panel->getBounds().contains (host->getLocalPoint (frame, spot))) continue;                    // (not where the card lies over it)
                        tried = true;
                        check (panel->controlAt (host->getLocalPoint (frame, spot)) == f.control,
                               "the name beside a control belongs to it too: a drop there finds \"" + m.paramName (f.param) + "\"");
                    }
                }
            if (! tried) say ("(no control here sits in a frame of its own with its name beside it)");
        }

        const int routesNow = m.numRoutes();
        const auto over = chip->getLocalPoint (panel, Point<int> (panel->getWidth() / 2, 12)).toFloat();
        chip->mouseDrag (mouse (*chip, over, from, true));
        chip->mouseUp (mouse (*chip, over, from, true));
        check (m.numRoutes() == routesNow && panel->litSource() < 0 && ! panel->isDragging() && panel->statusText().containsIgnoreCase ("click any knob"),
               "let go over the panel itself, nothing happens");
    }

    // ---- 6. the list: the routes, their amounts, removing them; the map LFOs; the count on the pill
    {
        panel->tick();
        button->tick();
        bool rowsRight = panel->numRows() == m.numRoutes() && button->shownRoutes() == m.numRoutes();
        StringArray lines;
        for (int i = 0; i < panel->numRows(); ++i)
        {
            const auto v = m.route (panel->rowRoute (i));
            const String want = (v.kind == map::midi ? map::ccName (v.cc) : m.source (v.source).name) + " -> " + m.paramName (v.param);
            rowsRight = rowsRight && v.kind != map::none && panel->rowText (i) == want && panel->rowAmount (i) != nullptr
                        && std::abs (panel->rowAmount (i)->getValue() - (double) v.amount * 100.0) < 0.51;
            lines.add (panel->rowText (i) + " (" + String (roundToInt (v.amount * 100.0f)) + " %)");
        }
        say (String (panel->numRows()) + " rows: " + lines.joinIntoString ("; "));
        check (rowsRight && panel->numRows() >= 3, "the list shows every route with what moves what and how much, and the pill counts them (" + String (button->shownRoutes()) + ")");

        const int r0 = panel->rowRoute (0), n = m.numRoutes();
        panel->rowAmount (0)->setValue (-40.0, sendNotificationSync);
        const bool sliderSets = std::abs (m.route (r0).amount + 0.4f) < 1.0e-6f;
        m.setAmount (r0, 0.7f);
        panel->tick();
        const bool sliderFollows = std::abs (panel->rowAmount (0)->getValue() - 70.0) < 0.01 && panel->numRows() == n;
        check (sliderSets && sliderFollows, "a row's slider sets the route's amount (-40 % gave " + String (-0.4f, 2) + "), and shows an amount set elsewhere");
        panel->rowRemove (0)->onClick();
        panel->tick();
        button->tick();
        check (m.route (r0).kind == map::none && m.numRoutes() == n - 1 && panel->numRows() == n - 1 && panel->rowRoute (0) != r0 && button->shownRoutes() == n - 1,
               "a row's remove button removes that route, and only that one");

        panel->lfoRate (0).setValue (3.5, sendNotificationSync);
        panel->lfoShape (0).setSelectedItemIndex (2, sendNotificationSync);
        panel->lfoSync (1).setSelectedItemIndex (5, sendNotificationSync);
        const bool set = std::abs (m.lfoRate (0) - 3.5f) < 1.0e-3f && m.lfoShape (0) == 2 && m.lfoSync (0) == 0 && m.lfoSync (1) == 5 && ! panel->lfoRate (1).isEnabled() && panel->lfoRate (0).isEnabled();
        m.setLfo (1, 7.0f, 4, 0);
        panel->tick();
        const bool follows = std::abs (panel->lfoRate (1).getValue() - 7.0) < 1.0e-3 && panel->lfoShape (1).getSelectedItemIndex() == 4 && panel->lfoSync (1).getSelectedItemIndex() == 0 && panel->lfoRate (1).isEnabled();
        say ("LFO A: " + panel->lfoRate (0).getTextFromValue (panel->lfoRate (0).getValue()) + ", " + panel->lfoShape (0).getText() + ", " + panel->lfoSync (0).getText()
             + "; LFO B: " + panel->lfoRate (1).getTextFromValue (panel->lfoRate (1).getValue()) + ", " + panel->lfoShape (1).getText() + ", " + panel->lfoSync (1).getText());
        check (set && follows, "the map LFOs' rate, shape and sync are set from the panel (a synced LFO's rate is greyed out), and the panel shows settings made elsewhere");

        panel->clearButton().onClick();
        panel->tick();
        button->tick();
        check (m.numRoutes() == 0 && panel->numRows() == 0 && panel->selectedRoute() < 0 && button->shownRoutes() == 0, "Clear all removes every route");
    }

    // ---- 7. the card moves by its title bar and stays inside the editor
    {
        const auto was = panel->getPosition();
        const auto grab = Point<float> (60.0f, 20.0f);
        const auto pull = [&] (Point<int> toInHost) { panel->mouseDrag (mouse (*panel, panel->getLocalPoint (host, toInHost).toFloat(), grab, true)); };
        panel->mouseDown (mouse (*panel, grab, grab, false));
        pull ({ host->getWidth() * 4, host->getHeight() * 4 });
        const auto far = panel->getBounds();
        pull ({ -host->getWidth() * 4, -host->getHeight() * 4 });
        const auto near = panel->getBounds();
        panel->mouseUp (mouse (*panel, grab, grab, true));
        const bool room = host->getWidth() > panel->getWidth() + 8 || host->getHeight() > panel->getHeight() + 8;
        say ("dragged by its title bar: from " + was.toString() + " as far as " + far.getPosition().toString() + " and " + near.getPosition().toString());
        check (host->getLocalBounds().contains (far) && host->getLocalBounds().contains (near) && (! room || far.getPosition() != near.getPosition()),
               "the card can be dragged out of the way by its title bar, and never leaves the editor");
    }

    // ---- 8. closing: picking stops, a pick still held is put back, and the controls are just controls again
    {
        auto* q = m.param (k1.param);
        auto* s = dynamic_cast<Slider*> (k1.control);
        const float before = q->getValue();
        const double shownBefore = s != nullptr ? s->getValue() : 0.0;
        const auto at = panel->getPosition();
        hold (k1);
        panel->tick();
        button->mouseUp (click (*button));
        const bool putBack = same (q->getValue(), before);
        letGo (k1);
        check (! button->isOpen() && button->getPanel() == nullptr && ! m.isPicking() && m.learning() < 0 && putBack,
               "a click on the pill closes the panel: picking is off, nothing waits for a controller, and a control still held gets its value back");
        hold (k1);  letGo (k1);
        button->tick();
        check (! same (q->getValue(), before) && m.takeTouched() < 0, "with the panel closed an edit is an edit: the value stays where the player put it");
        if (s != nullptr) s->setValue (shownBefore, sendNotificationSync); else q->setValueNotifyingHost (before);

        MapButton::openAllIn (ed);
        const bool again = button->isOpen() && m.isPicking() && button->getPanel() != nullptr && button->getPanel()->getPosition() == at;
        button->close();
        check (again && ! m.isPicking(), "opened again it is where the player left it");
    }

    m.clear();
    m.setLfo (0, 1.0f, 0, 0);
    m.setLfo (1, 0.25f, 0, 0);
    check (m.isEmpty(), "and the map is left as it was found: no routes, the map LFOs as they start");
}

} // namespace mapcheck
