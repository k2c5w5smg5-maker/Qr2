// The Magpipes check tool, package F2: a send for the reverb and the delay (their mix is the return), link dots for all
// sixteen macros on the play view (a 1-8 / 9-16 switch), and the open view kept with the project (never with a preset).
#pragma once

#include "MagpipesCheckUi.h"

namespace magcheck
{

namespace f2
{
    // Init with one effect in slot X, a chord held for `hold` seconds and then let go for `tail`: what comes out
    inline AudioBuffer<float> fxTake (int type, float send, bool touchSend = true, int mode = 0, double hold = 0.5, double tail = 0.7)
    {
        StarProcessor p;
        p.initPatch();
        setParam (p, "fxX_type", (float) type);
        setParam (p, "fxX_mode", (float) mode);
        setParam (p, "fxX_mix", 0.5f);
        setParam (p, "fxX_p2", 0.6f);
        if (touchSend) setParam (p, "fxX_send", send);
        Player t (p);
        t.on (48, 110);  t.on (55, 100);
        t.run (hold);
        t.off (48);  t.off (55);
        t.run (tail);
        return t.out;
    }
    inline AudioBuffer<float> minus (const AudioBuffer<float>& a, const AudioBuffer<float>& b)
    {
        AudioBuffer<float> d (2, jmin (a.getNumSamples(), b.getNumSamples()));
        for (int c = 0; c < 2; ++c) for (int i = 0; i < d.getNumSamples(); ++i) d.setSample (c, i, a.getSample (c, i) - b.getSample (c, i));
        return d;
    }
    inline float rmsOf (const AudioBuffer<float>& b)       { return 0.5f * (b.getRMSLevel (0, 0, b.getNumSamples()) + b.getRMSLevel (1, 0, b.getNumSamples())); }
    inline float maxDiff (const AudioBuffer<float>& a, const AudioBuffer<float>& b)
    {
        if (a.getNumSamples() != b.getNumSamples()) return 1.0e9f;
        float m = 0.0f;
        for (int c = 0; c < 2; ++c) for (int i = 0; i < a.getNumSamples(); ++i) m = jmax (m, std::abs (a.getSample (c, i) - b.getSample (c, i)));
        return m;
    }
    // the --fingerprint hash of a factory preset's riff (FNV-1a over the samples' bits), as the tool's --fingerprint mode makes it
    inline String riffHash (int preset)
    {
        StarProcessor p;
        p.loadFactoryPreset (preset);
        Player t (p);
        const int notes[] = { 36, 36, 39, 36, 43, 41, 36, 34 };
        for (int k = 0; k < 8; ++k) { t.on (notes[k], 110);  t.run (0.16);  t.off (notes[k]);  t.run (0.08); }
        t.on (36, 100);  t.run (0.6);  t.off (36);  t.run (0.3);
        uint64 h = 1469598103934665603ull;
        for (int c = 0; c < 2; ++c)
            for (int s = 0; s < t.out.getNumSamples(); ++s)
            {
                uint32 bits;  const float x = t.out.getSample (c, s);  std::memcpy (&bits, &x, 4);
                for (int b = 0; b < 4; ++b) { h ^= (bits >> (8 * b)) & 0xffu;  h *= 1099511628211ull; }
            }
        return String::toHexString ((int64) h);
    }
    inline int factoryIndex (StarProcessor& p, const char* name)
    {
        const auto& f = p.getFactoryPresets();
        for (size_t i = 0; i < f.size(); ++i) if (f[i].name == name) return (int) i;
        return -1;
    }
    // every knob inside `in` that is tied to `id` and showing
    inline std::vector<gui::ArcKnob*> knobsFor (Component& in, const String& id)
    {
        std::vector<gui::ArcKnob*> all, out;
        mapcheck::screen::collect (in, all, nullptr);
        for (auto* k : all)
        {
            bool shown = true;
            for (Component* q = k; q != nullptr && q != &in; q = q->getParentComponent()) shown = shown && q->isVisible();
            if (shown && k->paramId() == id) out.push_back (k);
        }
        return out;
    }
}

inline void sendLinksViewChecks()
{
    std::cout << "---- F2: send and return, sixteen link dots, the open view kept with the project" << std::endl;
    const auto say = [] (const String& s) { std::cout << "      " << s << std::endl; };
    using namespace f2;

    // ---- the three Send parameters: appended after every older parameter, at 100 %
    {
        StarProcessor p;
        StringArray ids;
        for (auto* prm : p.getParameters()) if (auto* w = dynamic_cast<AudioProcessorParameterWithID*> (prm)) ids.add (w->paramID);
        const int last = ids.indexOf ("anim_lock");
        bool after = last >= 0, defaults = true, named = true;
        for (int k = 0; k < numFx; ++k)
        {
            const auto id = pid::fx (k, "send");
            after = after && ids.indexOf (id) > last;
            auto* prm = p.apvts.getParameter (id);
            defaults = defaults && prm != nullptr && std::abs (getParam (p, id) - 1.0f) < 1.0e-6f && std::abs (prm->getDefaultValue() - 1.0f) < 1.0e-6f;
            named = named && prm != nullptr && prm->getName (64) == String ("FX ") + (char) ('X' + k) + " Send";
        }
        say (String (ids.size()) + " parameters with the loudness ones; fxX_send is number " + String (ids.indexOf ("fxX_send") + 1));
        check (after && defaults && named, "fxX_send, fxY_send and fxZ_send (\"FX X Send\" ...) come after every older parameter and start at 100 %");
        Params pp;
        check (std::abs (pp.fx[0].send - 1.0f) < 1.0e-9f && fxHasSend (fxReverb) && fxHasSend (fxDelay) && ! fxHasSend (fxChorus) && ! fxHasSend (fxOff)
                   && String (fxMixLabel (fxReverb)) == "Return" && String (fxMixLabel (fxDelay)) == "Return" && String (fxMixLabel (fxPhaser)) == "Mix",
               "only the reverb and the delay have a send; their mix is called Return");
    }

    // ---- the sound: send 0 is the dry sound, 100 % the sound as it always was, half-way in between
    for (const int type : { (int) fxReverb, (int) fxDelay })
    {
        const String name = type == fxReverb ? "reverb" : "delay";
        const auto dry = fxTake (fxOff, 1.0f);
        const auto none = fxTake (type, 0.0f);
        const auto half = fxTake (type, 0.5f);
        const auto full = fxTake (type, 1.0f);
        const auto untouched = fxTake (type, 1.0f, false);
        const float wetFull = rmsOf (minus (full, dry)), wetHalf = rmsOf (minus (half, dry)), dryLevel = rmsOf (dry);
        say (name + ": dry " + String (dryLevel, 4) + "; what the " + name + " adds at send 50 % " + String (wetHalf, 5) + ", at 100 % " + String (wetFull, 5)
             + "; send 0 against dry differs by at most " + String (maxDiff (none, dry)));
        check (maxDiff (none, dry) <= 0.0f, "a " + name + " with Send at 0 gives the dry sound only, sample for sample");
        check (maxDiff (full, untouched) <= 0.0f && wetFull > 0.02f * dryLevel, "a " + name + " with Send at 100 % is the same, bit for bit, as one whose Send was never touched, and adds its sound");
        check (wetHalf > 0.3f * wetFull && wetHalf < 0.7f * wetFull, "a " + name + " with Send at 50 % adds about half as much (" + String (wetHalf / jmax (1.0e-9f, wetFull), 3) + " of it)");
    }
    {   // a free, straight delay too: each side's input goes through the send
        const auto dry = fxTake (fxOff, 1.0f, true, 3);
        const auto none = fxTake (fxDelay, 0.0f, true, 3), full = fxTake (fxDelay, 1.0f, true, 3);
        check (maxDiff (none, dry) <= 0.0f && rmsOf (minus (full, dry)) > 0.0f, "the Straight Free delay: Send 0 is dry, 100 % adds its echoes");
    }
    {   // the other types take no notice of the send
        const auto a = fxTake (fxChorus, 1.0f), b = fxTake (fxChorus, 0.0f);
        check (maxDiff (a, b) <= 0.0f, "a chorus sounds the same whatever its Send");
    }
    {   // the factory presets with a reverb and a delay sound as they did before the send was added (their --fingerprint hashes)
        StarProcessor p;
        const int verb = factoryIndex (p, "Jackin Stab"), echo = factoryIndex (p, "Pluck");
        const bool types = verb >= 0 && echo >= 0;
        if (types) { p.loadFactoryPreset (verb); }
        const bool verbIs = types && gui::whole (p.apvts, "fxX_type") == fxReverb;
        if (types) { p.loadFactoryPreset (echo); }
        const bool echoIs = types && gui::whole (p.apvts, "fxX_type") == fxDelay;
        const auto hv = types ? riffHash (verb) : String(), he = types ? riffHash (echo) : String();
        FxUnit::sendIgnoredForTests() = true;                       // the same presets as if the send did not exist
        const auto hv0 = types ? riffHash (verb) : String(), he0 = types ? riffHash (echo) : String();
        FxUnit::sendIgnoredForTests() = false;
        say ("Jackin Stab (reverb in X) " + hv + " / without the send " + hv0 + ", Pluck (delay in X) " + he + " / " + he0);
        check (verbIs && echoIs && hv == hv0 && he == he0,
               "a factory reverb (Jackin Stab) and a factory delay (Pluck) render bit for bit the same with Send at 100 % as with no Send at all");
    }

    // ---- the screen: the Send knob in the effects section and on the effects card; Mix reads "return" for a reverb or a delay
    {
        StarProcessor p;
        p.initPatch();
        std::unique_ptr<AudioProcessorEditor> base (p.createEditor());
        auto* ed = dynamic_cast<StarEditor*> (base.get());
        std::vector<gui::TopRow*> rows;
        if (ed != nullptr) mapcheck::screen::collect (*ed, rows, nullptr);
        check (ed != nullptr && rows.size() == 1, "F2: the editor opens with its top row");
        if (ed != nullptr && rows.size() == 1)
        {
            ed->setSize (StarEditor::baseWidth, StarEditor::baseHeight);
            auto& fx = rows[0]->fx;
            fx.select (0);
            ed->refreshForTests();
            const bool hiddenWhenOff = knobsFor (fx, "fxX_send").empty();
            const auto mixOffKnobs = knobsFor (fx, "fxX_mix");
            const String mixOff = mixOffKnobs.empty() ? String ("(none)") : mixOffKnobs[0]->getLabel();     // the label as it reads now
            setParam (p, "fxX_type", (float) fxReverb);
            ed->refreshForTests();
            const auto send = knobsFor (fx, "fxX_send"), mix = knobsFor (fx, "fxX_mix");
            bool inside = ! send.empty() && ! mix.empty();
            bool apart = inside;
            if (inside)
            {
                std::vector<Rectangle<int>> boxes;
                for (const auto& id : { "fxX_p1", "fxX_p2", "fxX_p3", "fxX_p4", "fxX_p5", "fxX_send", "fxX_mix" })
                    for (auto* k : knobsFor (fx, id)) boxes.push_back (k->getBounds());
                for (auto& b : boxes) inside = inside && fx.getLocalBounds().contains (b);
                for (size_t i = 0; i < boxes.size(); ++i) for (size_t j = i + 1; j < boxes.size(); ++j) apart = apart && ! boxes[i].intersects (boxes[j]);
                apart = apart && boxes.size() == 7;
            }
            say ("the reverb in X: " + String (send.empty() ? "no send knob" : "send knob at " + send[0]->getBounds().toString()) + "; mix reads \""
                 + (mix.empty() ? String() : mix[0]->getLabel()) + "\"");
            check (hiddenWhenOff && mixOff == "mix" && ! send.empty() && send[0]->getLabel() == "send" && ! mix.empty() && mix[0]->getLabel() == "return",
                   "the effects section shows a send knob for a reverb (none while the slot is off), and its mix reads \"return\"");
            check (inside && apart, "with a reverb the seven knobs (five controls, send, return) fit the section and do not overlap");
            setParam (p, "fxX_type", (float) fxDelay);
            ed->refreshForTests();
            const auto sendD = knobsFor (fx, "fxX_send"), mixDKnobs = knobsFor (fx, "fxX_mix");
            const String mixD = mixDKnobs.empty() ? String() : mixDKnobs[0]->getLabel();
            setParam (p, "fxX_type", (float) fxPhaser);
            ed->refreshForTests();
            const auto sendP = knobsFor (fx, "fxX_send"), mixPKnobs = knobsFor (fx, "fxX_mix");
            const String mixP = mixPKnobs.empty() ? String() : mixPKnobs[0]->getLabel();
            check (! sendD.empty() && mixD == "return" && sendP.empty() && mixP == "mix",
                   "a delay shows the send and \"return\" too; a phaser shows no send and its mix reads \"mix\" again");
            // the knob moves its parameter, and is what a modulator dropped on it reaches
            setParam (p, "fxX_type", (float) fxReverb);
            ed->refreshForTests();
            const auto s2 = knobsFor (fx, "fxX_send");
            if (! s2.empty()) s2[0]->slider.setValue (0.25, sendNotificationSync);
            const bool moves = std::abs (getParam (p, "fxX_send") - 0.25f) < 1.0e-4f;
            auto* target = ed->controlFor ("fxX_send");
            check (moves && target != nullptr && ! s2.empty() && (target == s2[0] || s2[0]->isParentOf (target) || target->isParentOf (s2[0])),
                   "the send knob moves fxX_send, and it is the control a dropped modulator or the MAP lands on");
            const int how = ed->assign (sMod1, "fxX_send");
            check (how != 0 && ed->assignmentsOn ("fxX_send") > 0, "a modulator dropped on the send knob makes a route to fxX_send (" + String (how == 1 ? "a matrix row" : "a MAP route") + ")");
            // the effects card: a send for each slot, greyed for a type without one
            ed->showPage (9);
            ed->refreshForTests();
            int onCard = 0;
            for (int k = 0; k < numFx; ++k) onCard += (int) knobsFor (*ed, pid::fx (k, "send")).size();
            check (onCard >= numFx, "the effects card (\"...\") has a send knob for each of the three slots (" + String (onCard) + " send knobs showing)");
            ed->showPage (-1);
        }
    }

    // ---- links for macros 9 to 16: the processor blends them, saves them and loads them
    {
        StarProcessor p;
        p.initPatch();
        for (int c = 0; c < anim::numCorners; ++c) p.setPadCorner (c, 11, 0.1f + 0.2f * (float) c);     // Macro 12: 0.1, 0.3, 0.5, 0.7
        setParam (p, pid::macro (11), 0.9f);
        p.setPadLinked (11, true);
        setParam (p, "xy_x", 0.25f);  setParam (p, "xy_y", 0.5f);
        Player t (p);  t.run (0.05);
        const float want = anim::blend (0.1f, 0.3f, 0.5f, 0.7f, 0.25f, 0.5f);
        const float heard = p.getMacroHeard (11);
        say ("Macro 12 linked, the pad at (0.25, 0.5): heard at " + String (heard, 4) + ", the corners' blend " + String (want, 4) + ", its knob 0.9");
        check (std::abs (heard - want) < 1.0e-4f && (p.getPadLinks() & (1u << 11)) != 0, "a link on Macro 12 makes it heard at the blend of its corners for where the pad is");
        MemoryBlock saved;
        p.getStateInformation (saved);
        StarProcessor q;
        q.setStateInformation (saved.getData(), (int) saved.getSize());
        Player tq (q);  tq.run (0.05);
        bool corners = true;
        for (int c = 0; c < anim::numCorners; ++c) corners = corners && std::abs (q.getPadCorner (c, 11) - (0.1f + 0.2f * (float) c)) < 1.0e-6f;
        check (q.isPadLinked (11) && q.getPadLinks() == p.getPadLinks() && corners && std::abs (q.getMacroHeard (11) - want) < 1.0e-4f,
               "Macro 12's link and corners come back with the project, and it is heard where it was");
        const auto folder = File::getSpecialLocation (File::tempDirectory).getChildFile ("skweepy_magpipes_f2_" + String (Time::getMillisecondCounter()));
        folder.deleteRecursively();
        p.setUserPresetFolder (folder);
        const bool wrote = p.saveUserPreset ("Linked Twelve").wasOk();
        const auto text = folder.getChildFile (String ("Linked Twelve.skmp")).loadFileAsString();
        p.initPatch();
        const bool cleared = ! p.isPadLinked (11);
        const bool loaded = p.loadUserPreset ("Linked Twelve");
        check (wrote && text.contains ("links=\"0000000000010000\"") && cleared && loaded && p.isPadLinked (11) && std::abs (p.getPadCorner (3, 11) - 0.7f) < 1.0e-6f,
               "a user preset keeps the link on Macro 12 (<Pad links=\"0000000000010000\">) and brings it back");
        folder.deleteRecursively();
        // the frame stores all sixteen knobs; the die rolls the linked ones only, Macro 12 among them
        for (int m = 0; m < numMacro; ++m) setParam (p, pid::macro (m), 0.03f + 0.06f * (float) m);
        p.storePadCorner (1);
        bool stored = true;
        for (int m = 8; m < numMacro; ++m) stored = stored && std::abs (p.getPadCorner (1, m) - (0.03f + 0.06f * (float) m)) < 1.0e-5f;
        check (stored, "the store frame puts Macro 9 to 16 into the corner as well as Macro 1 to 8");
        p.clearPad();
        p.setPadLinked (11, true);
        p.setPadLinked (15, true);
        Random r (12);
        p.randomPadCorner (2, r);
        const float rolled12 = p.getPadCorner (2, 11), rolled16 = p.getPadCorner (2, 15), still10 = p.getPadCorner (2, 9);
        check (rolled12 > 0.0f && rolled16 > 0.0f && still10 <= 0.0f, "the die rolls the linked Macro 12 and Macro 16 in its corner and leaves Macro 10 (not linked)");
    }
    {   // the factory presets' links load as the bank has them
        StarProcessor p;
        int same = 0, linked = 0;
        const auto& bank = p.getFactoryPresets();
        for (int i = 0; i < (int) bank.size(); ++i)
        {
            p.loadFactoryPreset (i);
            if (p.getPadLinks() == bank[(size_t) i].padLinks) ++same;
            if (bank[(size_t) i].padLinks != 0) ++linked;
        }
        check (same == (int) bank.size(), "every factory preset loads the links the bank gives it (" + String (linked) + " of " + String ((int) bank.size()) + " link macros)");
    }

    // ---- the play view: a 1-8 / 9-16 switch over the big macros; a dot for each of the sixteen
    {
        StarProcessor p;
        p.initPatch();
        std::unique_ptr<AudioProcessorEditor> base (p.createEditor());
        auto* ed = dynamic_cast<StarEditor*> (base.get());
        std::vector<gui::PlayView*> views;
        if (ed != nullptr) mapcheck::screen::collect (*ed, views, nullptr);
        check (ed != nullptr && views.size() == 1, "F2: the editor holds the play view");
        if (ed != nullptr && views.size() == 1)
        {
            ed->setSize (StarEditor::baseWidth, StarEditor::baseHeight);
            ed->setView (StarEditor::viewPlay);
            ed->refreshForTests();
            auto& pv = *views[0];
            const auto showing = [ed] (Component* c)
            {
                for (auto* q = c; q != nullptr && q != ed; q = q->getParentComponent()) if (! q->isVisible()) return false;
                return c != nullptr;
            };
            bool all = true;
            for (int k = 0; k < numMacro; ++k) all = all && pv.macroKnob (k) != nullptr && pv.linkDot (k) != nullptr && pv.macroKnob (k)->paramId() == pid::macro (k);
            const bool firstPage = pv.macroPage() == 0 && showing (pv.macroKnob (0)) && showing (pv.macroKnob (7)) && ! showing (pv.macroKnob (8)) && ! showing (pv.linkDot (11));
            auto* b2 = pv.pageButton (1);
            const bool buttons = pv.pageButton (0) != nullptr && b2 != nullptr && showing (b2) && pv.pageButton (0)->getToggleState() && ! b2->getToggleState()
                              && ! b2->getClickingTogglesState();
            if (b2 != nullptr) b2->onClick();
            ed->refreshForTests();
            const bool secondPage = pv.macroPage() == 1 && showing (pv.macroKnob (8)) && showing (pv.macroKnob (15)) && showing (pv.linkDot (11)) && ! showing (pv.macroKnob (0))
                                 && b2 != nullptr && b2->getToggleState();
            bool sameCells = true;                            // the second page lies where the first did
            for (int i = 0; i < gui::PlayView::numBig; ++i) sameCells = sameCells && pv.macroKnob (i)->getBounds() == pv.macroKnob (i + 8)->getBounds();
            check (all && firstPage && buttons, "the play view has a big knob and a link dot for each of the sixteen macros; it opens on Macro 1 to 8, with the 1-8 / 9-16 switch beside them");
            check (secondPage && sameCells, "a click on 9-16 shows Macro 9 to 16, with their dots, where Macro 1 to 8 were");
            // a click on Macro 12's dot links it (its corners take its knob first), and the 9-16 button shows a light
            setParam (p, pid::macro (11), 0.42f);
            if (auto* d = pv.linkDot (11)) d->onClick();
            ed->refreshForTests();
            bool corners = true;
            for (int c = 0; c < anim::numCorners; ++c) corners = corners && std::abs (p.getPadCorner (c, 11) - 0.42f) < 1.0e-5f;
            check (p.isPadLinked (11) && pv.linkDot (11)->getToggleState() && corners && b2->anyLinked && ! pv.pageButton (0)->anyLinked,
                   "a click on Macro 12's dot links it to the pad (its corners take its knob first); the 9-16 switch shows that a macro there is linked");
            // the pad moves it
            for (int c = 0; c < anim::numCorners; ++c) p.setPadCorner (c, 11, c == 3 ? 1.0f : 0.0f);
            pv.pad.moveTo (1.0f, 1.0f);
            Player t (p);  t.run (0.05);
            check (std::abs (p.getMacroHeard (11) - 1.0f) < 1.0e-4f, "with the point at corner 4 the linked Macro 12 is heard at what corner 4 holds");
            // the frame stores Macro 9 to 16 from the screen, too
            for (int m = 8; m < numMacro; ++m) setParam (p, pid::macro (m), 0.5f + 0.02f * (float) m);
            pv.pad.storeButton (0)->onClick();
            bool stored = true;
            for (int m = 8; m < numMacro; ++m) stored = stored && std::abs (p.getPadCorner (0, m) - (0.5f + 0.02f * (float) m)) < 1.0e-5f;
            check (stored, "the store frame at corner 1 on the screen stores Macro 9 to 16 too");
            pv.pageButton (0)->onClick();
            ed->refreshForTests();
            check (pv.macroPage() == 0 && showing (pv.macroKnob (2)) && ! showing (pv.linkDot (11)) && p.isPadLinked (11), "back on 1-8 the link on Macro 12 stays");
            if (const char* env = std::getenv ("SKWEEPY_F2_SHOTS"))
            {
                const File folder { String (env) };
                folder.createDirectory();
                p.loadFactoryPreset (3);
                pv.showMacroPage (0);
                Random rr (5);
                for (int k : { 0, 1, 10, 11 }) { if (! p.isPadLinked (k)) { pv.showMacroPage (k / 8);  pv.linkDot (k)->onClick(); } }
                for (int c = 0; c < anim::numCorners; ++c) p.randomPadCorner (c, rr);
                pv.showMacroPage (1);
                pv.shapes->choose (anim::shFourPetals);                 // the animator on four petals, a note playing
                setParam (p, "anim_speed", anim::speedKnobFor (0.5f));
                pv.animOn->setToggleState (true, sendNotificationSync);
                Player tt (p);
                tt.on (48, 100);
                for (int f = 0; f < 40; ++f) { tt.run (1.0 / 30.0);  ed->refreshForTests(); }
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
                bool ok = write ("f2_play.png", ed->getLocalBounds(), 1.0f);
                ed->setView (StarEditor::viewEdit);
                std::vector<gui::TopRow*> rows;
                mapcheck::screen::collect (*ed, rows, nullptr);
                if (rows.size() == 1)
                {
                    int slot = -1;
                    for (int k = 0; k < numFx && slot < 0; ++k) if (fxHasSend (gui::whole (p.apvts, pid::fx (k, "type")))) slot = k;
                    if (slot >= 0) rows[0]->fx.select (slot);
                    ok = write ("f2_fx_2x.png", ed->getLocalArea (&rows[0]->fx, rows[0]->fx.getLocalBounds()), 2.0f) && ok;
                }
                ed->showPage (9);
                ok = write ("f2_fx_card.png", ed->getLocalBounds(), 1.0f) && ok;
                ed->showPage (-1);
                say ("pictures in " + folder.getFullPathName() + (ok ? "" : " (some failed)"));
            }
        }
    }

    // ---- the open view: kept with the project, read when the editor opens; a preset never touches it
    {
        StarProcessor p;
        p.loadFactoryPreset (3);
        const auto folder = File::getSpecialLocation (File::tempDirectory).getChildFile ("skweepy_magpipes_f2v_" + String (Time::getMillisecondCounter()));
        folder.deleteRecursively();
        p.setUserPresetFolder (folder);
        std::unique_ptr<AudioProcessorEditor> base (p.createEditor());
        auto* ed = dynamic_cast<StarEditor*> (base.get());
        std::vector<gui::TopRow*> rows;
        std::vector<gui::PlayView*> views;
        if (ed != nullptr) { mapcheck::screen::collect (*ed, rows, nullptr);  mapcheck::screen::collect (*ed, views, nullptr); }
        check (ed != nullptr && rows.size() == 1 && views.size() == 1, "F2: the editor opens for the view checks");
        if (ed != nullptr && rows.size() == 1 && views.size() == 1)
        {
            ed->refreshForTests();
            MemoryBlock untouched;
            p.getStateInformation (untouched);
            const auto untouchedXml = AudioProcessor::getXmlFromBinary (untouched.getData(), (int) untouched.getSize());
            check (p.getViewSettingNames().isEmpty() && untouchedXml != nullptr && untouchedXml->getChildByName ("View") == nullptr,
                   "an editor nobody has touched saves no view: the project's state is as it was before");
            // the player: the oscillators on TABLE, the Matrix tab, the play view on Macro 9 to 16, then PLAY
            const int matrixTab = ed->tabCount() - 1;
            rows[0]->osc.setView (gui::OscSection::viewTable);
            ed->selectTab (matrixTab);
            views[0]->showMacroPage (1);
            ed->setView (StarEditor::viewPlay);
            ed->refreshForTests();
            const auto sound = p.getSound();
            const auto names = p.getViewSettingNames();
            say ("kept: " + names.joinIntoString (" ") + " (view " + String (p.getViewSetting ("view", -9)) + ", oscillators " + String (p.getViewSetting ("oscView", -9))
                 + ", tab " + String (p.getViewSetting ("tab", -9)) + ", macro page " + String (p.getViewSetting ("playPage", -9)) + ")");
            check (p.getViewSetting ("view", -1) == StarEditor::viewPlay && p.getViewSetting ("oscView", -1) == gui::OscSection::viewTable
                       && p.getViewSetting ("tab", -1) == matrixTab && p.getViewSetting ("playPage", -1) == 1,
                   "the editor keeps the open view, the oscillators' view, the tab and the play view's macro page in the processor");
            // a preset (factory, Init, a user one) and a user preset file leave it alone
            const auto before = p.getViewSettingNames();
            const auto valuesNow = [&p, &before]
            {
                StringArray v;
                for (const auto& n : before) v.add (n + "=" + String (p.getViewSetting (n, -99)));
                return v;
            };
            const auto was = valuesNow();
            p.loadFactoryPreset (10);
            ed->refreshForTests();
            const bool afterFactory = valuesNow() == was && p.getViewSettingNames() == before && ed->currentView() == StarEditor::viewPlay;
            p.initPatch();
            ed->refreshForTests();
            const bool afterInit = valuesNow() == was && ed->currentView() == StarEditor::viewPlay;
            const bool saved = p.saveUserPreset ("Viewless").wasOk();
            const auto file = folder.getChildFile (String ("Viewless.skmp")).loadFileAsString();
            p.loadFactoryPreset (3);
            const bool loaded = p.loadUserPreset ("Viewless");
            ed->refreshForTests();
            const bool afterUser = valuesNow() == was && ed->currentView() == StarEditor::viewPlay;
            check (afterFactory && afterInit && saved && loaded && afterUser && ! file.contains ("<View") && ! file.contains ("playPage"),
                   "loading a factory preset, Init or a user preset leaves the kept view as it is, and a saved preset holds no view");
            // the project round trip: a new processor, the state, a new editor opens where the old one was
            p.loadFactoryPreset (3);
            ed->refreshForTests();
            MemoryBlock state;
            p.getStateInformation (state);
            const auto xml = AudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize());
            const bool hasView = xml != nullptr && xml->getChildByName ("View") != nullptr;
            base.reset();
            StarProcessor q;
            q.setStateInformation (state.getData(), (int) state.getSize());
            const bool notInParams = ! q.apvts.state.getChildWithName ("View").isValid() && ! q.apvts.state.hasProperty ("view");
            std::unique_ptr<AudioProcessorEditor> base2 (q.createEditor());
            auto* ed2 = dynamic_cast<StarEditor*> (base2.get());
            std::vector<gui::TopRow*> rows2;
            std::vector<gui::PlayView*> views2;
            if (ed2 != nullptr) { mapcheck::screen::collect (*ed2, rows2, nullptr);  mapcheck::screen::collect (*ed2, views2, nullptr); }
            if (ed2 != nullptr) ed2->refreshForTests();
            const bool reopened = ed2 != nullptr && rows2.size() == 1 && views2.size() == 1 && ed2->currentView() == StarEditor::viewPlay && rows2[0]->osc.view() == gui::OscSection::viewTable
                               && ed2->shownTab() == matrixTab && views2[0]->macroPage() == 1;
            say ("the reopened editor: view " + String (ed2 != nullptr ? ed2->currentView() : -1) + ", oscillators " + String (rows2.size() == 1 ? rows2[0]->osc.view() : -1)
                 + ", tab " + String (ed2 != nullptr ? ed2->shownTab() : -1) + ", macro page " + String (views2.size() == 1 ? views2[0]->macroPage() : -1));
            check (hasView && notInParams && reopened, "the project's state carries the view (a <View> element, not a parameter), and a new editor on a new processor opens on the play view, TABLE, the Matrix tab and Macro 9 to 16");
            bool soundSame = true;
            const auto qs = q.getSound();
            p.loadFactoryPreset (3);
            const auto ps = p.getSound();
            for (size_t i = 0; i < qs.v.size(); ++i) soundSame = soundSame && std::abs (qs.v[i] - ps.v[i]) < 1.0e-6f;
            check (soundSame && sound.v.size() == qs.v.size(), "and the sound that comes back with it is the project's: the view changes no parameter");
            // a project with no view (an older one) opens on the edit view
            if (ed2 != nullptr)
            {
                ed2->setView (StarEditor::viewEdit);
                rows2[0]->osc.setView (gui::OscSection::viewPair);
                views2[0]->showMacroPage (0);
                ed2->showPage (-1);
                ed2->refreshForTests();
            }
            const bool clean = q.getViewSettingNames().isEmpty();
            base2.reset();
            StarProcessor r;
            r.setStateInformation (untouched.getData(), (int) untouched.getSize());
            std::unique_ptr<AudioProcessorEditor> base3 (r.createEditor());
            auto* ed3 = dynamic_cast<StarEditor*> (base3.get());
            check (clean && ed3 != nullptr && ed3->currentView() == StarEditor::viewEdit && r.getViewSettingNames().isEmpty(),
                   "going back to the edit view, PAIR and the first tab takes every setting out; a project without a view opens on the edit view");
            // a project loaded while the editor is open brings its view to the screen
            r.setStateInformation (state.getData(), (int) state.getSize());
            if (ed3 != nullptr) ed3->refreshForTests();
            check (ed3 != nullptr && ed3->currentView() == StarEditor::viewPlay, "a project loaded while the editor is open puts the screen on its view");
        }
        folder.deleteRecursively();
    }
}

} // namespace magcheck
