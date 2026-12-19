// The Magpipes check tool, package Z1 (the finish): the factory presets' four named macros and their pads, the Stereo Ring
// effect, and the pitch that "sounds from audio" reads from a recording.
#pragma once

#include "MagpipesCheckEngine.h"

namespace magcheck
{

namespace z1
{
    // the processor at `rate` (lower than the other checks' 48 kHz, so all 300 presets x 5 takes stay quick): `note` held
    // `hold` seconds, then `tail` seconds of release
    inline AudioBuffer<float> play (StarProcessor& p, int note, double hold, double tail, double rate = 24000.0)
    {
        p.setPlayConfigDetails (0, 2, rate, block);
        p.prepareToPlay (rate, block);
        AudioBuffer<float> out (2, roundToInt ((hold + tail) * rate));
        out.clear();
        const int offAt = roundToInt (hold * rate);
        for (int at = 0; at < out.getNumSamples(); at += block)
        {
            const int n = jmin (block, out.getNumSamples() - at);
            MidiBuffer midi;
            if (at == 0) midi.addEvent (MidiMessage::noteOn (1, note, (uint8) 100), 0);
            if (offAt >= at && offAt < at + n) midi.addEvent (MidiMessage::noteOff (1, note), offAt - at);
            AudioBuffer<float> b (2, n);  b.clear();
            p.processBlock (b, midi);
            out.copyFrom (0, at, b, 0, 0, n);  out.copyFrom (1, at, b, 1, 0, n);
        }
        return out;
    }
    // how different two takes are: the summed difference against the first take's own size (0: the same)
    inline float relDiff (const AudioBuffer<float>& a, const AudioBuffer<float>& b)
    {
        double d = 0.0, s = 0.0;
        const int n = jmin (a.getNumSamples(), b.getNumSamples());
        for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) { d += std::abs (a.getSample (c, i) - b.getSample (c, i));  s += std::abs (a.getSample (c, i)); }
        return s > 0.0 ? (float) (d / s) : 0.0f;
    }
    inline bool clean (const AudioBuffer<float>& a)
    {
        for (int c = 0; c < 2; ++c) for (int i = 0; i < a.getNumSamples(); ++i) if (! std::isfinite (a.getSample (c, i)) || std::abs (a.getSample (c, i)) >= 1.0f) return false;
        return true;
    }
    inline bool same (const AudioBuffer<float>& a, const AudioBuffer<float>& b)
    {
        if (a.getNumSamples() != b.getNumSamples()) return false;
        for (int c = 0; c < 2; ++c) for (int i = 0; i < a.getNumSamples(); ++i) if (! a4::exact (a.getSample (c, i), b.getSample (c, i))) return false;
        return true;
    }
    inline AudioBuffer<float> sine (float hz, double seconds, float level)
    {
        const int n = (int) (seconds * sr);
        AudioBuffer<float> b (2, n);
        for (int i = 0; i < n; ++i) b.setSample (0, i, level * (float) std::sin (MathConstants<double>::twoPi * hz * i / sr));
        b.copyFrom (1, 0, b, 0, 0, n);
        return b;
    }
    inline int noteOf (const AudioBuffer<float>& b)
    {
        return match::analyse (b.getReadPointer (0), b.getReadPointer (1), b.getNumSamples(), sr).note();
    }
}

inline void finishChecks()
{
    std::cout << "---- Z1: the factory presets' macros and pads, the Stereo Ring effect, the pitch From Audio reads" << std::endl;
    using namespace z1;

    {   // every preset has four named macros, and the bank's names are what the screen gets
        StarProcessor p;
        const auto& bank = p.getFactoryPresets();
        int ok = 0;
        StringArray problems;
        for (int k = 0; k < (int) bank.size(); ++k)
        {
            p.loadFactoryPreset (k);
            bool good = true;
            for (int m = 0; m < numMacro; ++m)
            {
                const auto& stored = bank[(size_t) k].macroName[(size_t) m];
                good = good && (m < 4 ? stored.isNotEmpty() && stored.length() <= StarProcessor::maxNameLength && ! stored.startsWith ("Macro ") && p.getMacroName (m) == stored
                                      : stored.isEmpty() && p.getMacroName (m) == StarProcessor::defaultMacroName (m));
            }
            if (good) ++ok;
            else if (problems.size() < 6) problems.add (String (bank[(size_t) k].name));
        }
        if (! problems.isEmpty()) std::cout << "      problems: " << problems.joinIntoString (", ") << std::endl;
        check (ok == (int) bank.size() && ok == 300, "every factory preset has four named macros (Macro 5 to 16 keep their plain names), and loading it shows those names ("
                                                         + String (ok) + " of " + String ((int) bank.size()) + ")");
    }

    {   // each of the four moves the sound; at 100 % it stays finite and under full scale. At 0 it adds nothing (the fingerprint
        // and the 30-preset reference say so); here: a second take at 0 is the same, so a difference is the macro's own.
        StarProcessor p;
        const auto& bank = p.getFactoryPresets();
        int moved = 0, total = 0, repeatable = 0, tried = 0, freeRunning = 0, freshSame = 0;
        bool allClean = true;
        float least = 1.0e9f;  String leastWhat;
        StringArray problems, notRepeatable;
        for (int k = 0; k < (int) bank.size(); ++k)
        {
            p.loadFactoryPreset (k);
            const bool bass = String (bank[(size_t) k].category).startsWith ("Bass");
            const int note = bass ? 36 : 60;
            for (int m = 0; m < 4; ++m) if (p.isPadLinked (m)) p.setPadLinked (m, false);   // a linked macro follows the pad (checked below), so its knob is let go
            // a modulator shared by all notes (Global) runs on from one take to the next, so such a sound is played by a new
            // plug-in for every take (a new one always starts the same)
            bool global = false;
            for (int i = 0; i < numMod; ++i) global = global || getParam (p, pid::mod (i, "global")) > 0.5f;
            const auto take = [&] (int macro)
            {
                std::unique_ptr<StarProcessor> fresh (global ? new StarProcessor() : nullptr);
                auto& q = global ? *fresh : p;
                if (global) { q.loadFactoryPreset (k);  for (int m = 0; m < 4; ++m) if (q.isPadLinked (m)) q.setPadLinked (m, false); }
                if (macro >= 0) setParam (q, pid::macro (macro), 1.0f);
                auto out = play (q, note, 1.0, 0.4);
                if (macro >= 0) setParam (q, pid::macro (macro), 0.0f);
                return out;
            };
            const auto base = take (-1);
            if (global) { ++freeRunning;  if (same (base, take (-1))) ++freshSame; }
            else if (k % 15 == 0)
            {
                ++tried;
                if (same (base, play (p, note, 1.0, 0.4))) ++repeatable;
                else notRepeatable.add (String (bank[(size_t) k].name));
            }
            for (int m = 0; m < 4; ++m)
            {
                const auto up = take (m);
                const float d = relDiff (base, up);
                ++total;
                allClean = allClean && clean (up);
                if (d > 0.03f) ++moved;
                else if (problems.size() < 40) problems.add (String (bank[(size_t) k].name) + " " + p.getMacroName (m) + " " + String (d, 4));
                if (d < least) { least = d;  leastWhat = String (bank[(size_t) k].name) + " / " + p.getMacroName (m); }
            }
        }
        std::cout << "      the smallest change a macro makes at 100 %: " << String (least, 3) << " (" << leastWhat << ")" << std::endl;
        if (! problems.isEmpty()) std::cout << "      problems: " << problems.joinIntoString (", ") << std::endl;
        if (! notRepeatable.isEmpty()) std::cout << "      not the same twice: " << notRepeatable.joinIntoString (", ") << std::endl;
        check (repeatable == tried && tried > 10 && freshSame == freeRunning,
               "a take played again at the same settings is the same, bit for bit (" + String (repeatable) + " of " + String (tried) + " presets; and " + String (freshSame) + " of the "
                   + String (freeRunning) + " with a modulator shared by all notes, each played by a new plug-in)");
        check (moved == total && total == 1200, "each of the four macros of every factory preset changes the sound at 100 % by over 3 % (" + String (moved) + " of " + String (total) + ")");
        check (allClean, "every factory preset stays finite and under full scale with any one macro at 100 %");
    }

    {   // the pads and the leads bring a pad: macros 1 and 2 linked, corner 1 at the stored macros (0), so nothing moves until the pad does
        StarProcessor p;
        const auto& bank = p.getFactoryPresets();
        int withPad = 0, right = 0, others = 0, othersRight = 0;
        for (int k = 0; k < (int) bank.size(); ++k)
        {
            const String cat (bank[(size_t) k].category);
            const bool wants = cat.startsWith ("Pad") || cat.startsWith ("Lead");
            p.loadFactoryPreset (k);
            if (! wants)
            {
                ++others;
                bool cleared = p.getPadLinks() == 0;
                for (int c = 0; c < anim::numCorners; ++c) for (int m = 0; m < numMacro; ++m) cleared = cleared && a4::exact (p.getPadCorner (c, m), 0.0f);
                if (cleared) ++othersRight;
                continue;
            }
            ++withPad;
            Player t (p);
            t.run (0.05);
            const bool atRest = p.getPadLinks() == 3u && a4::exact (p.getMacroHeard (0), 0.0f) && a4::exact (p.getMacroHeard (1), 0.0f)
                                && a4::exact (p.getPadCorner (0, 0), 0.0f) && a4::exact (p.getPadCorner (0, 1), 0.0f);
            setParam (p, "xy_x", 1.0f);  t.run (0.05);
            const bool corner2 = std::abs (p.getMacroHeard (0) - 1.0f) < 1.0e-4f && std::abs (p.getMacroHeard (1) - 0.15f) < 1.0e-4f;
            setParam (p, "xy_y", 1.0f);  t.run (0.05);
            const bool corner4 = std::abs (p.getMacroHeard (0) - 0.75f) < 1.0e-4f && std::abs (p.getMacroHeard (1) - 0.75f) < 1.0e-4f;
            setParam (p, "xy_x", 0.0f);  t.run (0.05);
            const bool corner3 = std::abs (p.getMacroHeard (0) - 0.15f) < 1.0e-4f && std::abs (p.getMacroHeard (1) - 1.0f) < 1.0e-4f && a4::exact (p.getMacroHeard (2), 0.0f);
            if (atRest && corner2 && corner3 && corner4) ++right;
        }
        check (withPad == 45 && right == withPad && others == 255 && othersRight == others,
               "the 45 pads and leads link macros 1 and 2 to the pad: at corner 1 (where it starts) both are heard at 0, corner 2 turns up macro 1, corner 3 macro 2, corner 4 both; the other "
                   + String (others) + " presets bring no pad (" + String (right) + " of " + String (withPad) + ", " + String (othersRight) + " of " + String (others) + ")");

        // moving the pad changes the sound; Init and a plain preset after a pad preset leave nothing behind
        int k = -1;
        for (int i = 0; i < (int) bank.size() && k < 0; ++i) if (String (bank[(size_t) i].category).startsWith ("Pad")) k = i;
        p.loadFactoryPreset (k);
        const auto rest = play (p, 60, 1.0, 0.4);
        setParam (p, "xy_x", 1.0f);  setParam (p, "xy_y", 1.0f);
        const auto moved = play (p, 60, 1.0, 0.4);
        const float d = relDiff (rest, moved);
        p.initPatch();
        const bool initClear = p.getPadLinks() == 0 && a4::exact (p.getPadCorner (3, 0), 0.0f);
        check (d > 0.05f && initClear, "on " + String (bank[(size_t) k].name) + " the pad at corner 4 changes the sound (" + String (d, 3) + "); Init clears the pad's corners and links");
    }

    {   // the Stereo Ring effect: last in the list, so a saved effect number keeps its meaning
        bool clean = true, differs = true, sides = true;
        String said;
        for (float f : { 0.0f, 0.3f, 0.7f, 1.0f })
            for (float spread : { 0.0f, 1.0f })
            {
                FxParams x;  x.type = fxRing;  x.p1 = f;  x.p2 = spread;  x.p3 = 0.5f;  x.mix = 1.0f;
                const auto t = a6::fxRun (x, 0.5);
                clean = clean && a6::cleanTake (t);
                double added = 0.0, lr = 0.0;
                for (size_t i = 0; i < t.l.size(); ++i) { added += std::abs (t.l[i]) + std::abs (t.r[i]);  lr += std::abs (t.l[i] - t.r[i]); }
                differs = differs && added > 1.0;
                sides = sides && lr > 1.0;
                if (spread > 0.5f) said << (said.isEmpty() ? "" : ", ") << roundToInt (100.0f * f) << " %: " << String (added, 1);
            }
        // through the unit at full scale in: a ring modulator never makes it louder
        {
            FxUnit u;  u.prepare (sr);
            FxParams x;  x.type = fxRing;  x.p1 = 0.5f;  x.p2 = 0.5f;  x.p3 = 1.0f;  x.mix = 1.0f;
            u.configure (x, 120.0);
            std::vector<float> l (4096), r (4096);
            for (int i = 0; i < 4096; ++i) { l[(size_t) i] = (i & 64) ? 0.999f : -0.999f;  r[(size_t) i] = -l[(size_t) i]; }
            u.process (l.data(), r.data(), 4096);
            for (int i = 0; i < 4096; ++i) clean = clean && std::isfinite (l[(size_t) i]) && std::abs (l[(size_t) i]) < 1.0f && std::abs (r[(size_t) i]) < 1.0f;
        }
        const auto withRing = a3::take ([] (StarProcessor& p) { setParam (p, "fxX_type", (float) fxRing);  setParam (p, "fxX_mix", 0.8f); }, a3::note (48, 0.6), nullptr);
        bool cleanNote = false;
        const auto again = a3::take ([] (StarProcessor& p) { setParam (p, "fxX_type", (float) fxRing);  setParam (p, "fxX_mix", 0.8f); }, a3::note (48, 0.6), &cleanNote);
        const auto dry = a3::take (nullptr, a3::note (48, 0.6), nullptr);
        const auto atZero = a3::take ([] (StarProcessor& p) { setParam (p, "fxX_type", (float) fxRing);  setParam (p, "fxX_mix", 0.0f); }, a3::note (48, 0.6), nullptr);
        const float dNote = a3::diff (dry, withRing);
        check (fxRing == numFxTypes - 1 && fxNames()[(size_t) fxRing] == "Stereo Ring" && String (fxLabel (fxRing, 0)) == "Freq" && fxModeCount (fxRing) == 1,
               "Stereo Ring is the last effect type (number " + String ((int) fxRing) + "), named, with its controls Freq, Spread and Shape");
        check (differs && sides && clean, "Stereo Ring differs from the dry sound at every Freq (" + said + "), its two sides differ, and it stays finite and under full scale");
        check (dNote > a3::heard && cleanNote && a3::diff (withRing, again) <= 0.0f && a3::diff (dry, atZero) <= 0.0f,
               "through the plug-in it changes a note (" + String (dNote, 4) + "), stays clean, plays the same twice, and at mix 0 is the dry sound exactly");
    }

    {   // the pitch From Audio reads: the right note for a plain tone, named as the keyboard names it
        String said;
        bool right = true;
        for (int n : { 33, 45, 57, 69 })
        {
            const float hz = 440.0f * std::exp2 ((float) (n - 69) / 12.0f);
            const int s = noteOf (a9::saw (hz, 1.0, [] (double) { return 1.0f; })), t = noteOf (sine (hz, 1.0, 0.3f));
            right = right && s == n && t == n;
            said << (said.isEmpty() ? "" : ", ") << n << " > saw " << s << " sine " << t;
        }
        check (right, "From Audio reads the note of a plain saw and a plain sine right, not an octave low (" + said + ")");

        // a saw with a sub an octave under it: the sub is the lowest thing in it, so that is the note it reads
        auto withSub = a9::saw (110.0f, 1.0, [] (double) { return 1.0f; });
        const auto sub = sine (55.0f, 1.0, 0.25f);
        for (int c = 0; c < 2; ++c) withSub.addFrom (c, 0, sub, c, 0, withSub.getNumSamples());
        const int subNote = noteOf (withSub);

        // the case seen on the screen: a factory bass with an Oscillator insert an octave down, played at note 45
        StarProcessor p;
        p.loadFactoryPreset (9);
        Player t (p);  t.on (45);  t.run (2.0);
        const int heard = noteOf (t.out);
        for (auto* x : { "insA_type", "insB_type", "insC_type" }) if (roundToInt (getParam (p, x)) == itOsc) setParam (p, x, (float) itOff);
        Player u (p);  u.on (45);  u.run (2.0);
        const int noSub = noteOf (u.out);
        check (subNote == 33 && heard == 33 && noSub == 45,
               "a saw at note 45 with a sine an octave under it reads 33; so does " + String (p.getFactoryPresets()[9].name) + " played at 45 (its Oscillator insert adds that octave), and 45 with the insert off");
        check (match::noteName (60) == "C3" && match::noteName (45) == "A1" && MidiKeyboardComponent (p.keyboardState, MidiKeyboardComponent::horizontalKeyboard).getOctaveForMiddleC() == 3,
               "From Audio names notes as the keyboard on the screen does: 60 is " + match::noteName (60) + ", 45 is " + match::noteName (45));
    }
}

} // namespace magcheck
