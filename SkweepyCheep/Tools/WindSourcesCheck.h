// Checks shared by the two effects (Woodpecker, Lyrebird): a NuRAD's breath, lip, bite and bend are found with no setup
// and are MAP modulators (the plug-in's own sources 1 to 4, after Input Level). The stream is made up the way the real
// one arrives (docs/NURAD.md): CC 2 every 6 ms, rising from about 20 ms before a note-on; note-off as a note-on with
// velocity 0; the bite as CC 65 = 127 then CC 5; the lip as CC 1.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <iostream>
#include <vector>

#include "../Source/ModMap.h"

namespace windcheck
{
using namespace juce;

struct Options
{
    String param;                                        // a continuous parameter whose change is clearly heard
    float base = 0.2f;                                   // where that parameter stands (0..1) while Breath is routed onto it
    std::function<void (AudioProcessor&)> setup;         // gets a fresh instance ready to change the sound (may be left empty)
    double sr = 48000.0;
};

template <class Proc>
struct Rig
{
    struct Event { long long at;  MidiMessage m; };

    Proc p;
    const Options& o;
    int block;
    long long clock = 0;
    std::vector<Event> events;
    std::vector<float> out;                              // the left channel of everything played
    bool finite = true;

    Rig (const Options& opt, int blockSize) : o (opt), block (blockSize)
    {
        if (o.setup) o.setup (p);
        p.setPlayConfigDetails (2, 2, o.sr, block);
        p.prepareToPlay (o.sr, block);
    }

    long long samples (double seconds) const             { return (long long) std::llround (seconds * o.sr); }
    void add (double t, const MidiMessage& m)            { events.push_back ({ samples (t), m }); }
    void cc (double t, int number, int value)            { add (t, MidiMessage::controllerEvent (1, number, value)); }
    void noteOn (double t, int note)                     { add (t, MidiMessage::noteOn (1, note, (uint8) 100)); }
    void noteOff (double t, int note)                    { add (t, MidiMessage (0x90, note, 0)); }            // as the NuRAD sends it
    void bend (double t, int value14)                    { add (t, MidiMessage::pitchWheel (1, value14)); }
    // the breath controller from one value to another, a message every 6 ms
    void breath (double t0, double t1, int from, int to, int number = 2)
    {
        const int steps = std::max (1, (int) std::ceil ((t1 - t0) / 0.006));
        for (int i = 0; i <= steps; ++i)
            cc (t0 + (t1 - t0) * i / steps, number, (int) std::lround (from + (to - from) * (double) i / steps));
    }
    // one tongued note the way a player blows it: the breath comes up from 20 ms before the note and is gone as it ends
    void blown (double t, double length, int note, int level, int number = 2)
    {
        breath (t - 0.02, t + 0.01, 0, level, number);
        noteOn (t, note);
        breath (t + length - 0.03, t + length, level, 0, number);
        noteOff (t + length, note);
    }

    // plays on until the clock reads this time (a tone at a quarter of full scale goes in)
    void until (double seconds)
    {
        std::stable_sort (events.begin(), events.end(), [] (const Event& a, const Event& b) { return a.at < b.at; });
        const long long end = samples (seconds);
        AudioBuffer<float> b (2, block);
        while (clock < end)
        {
            for (int i = 0; i < block; ++i)
            {
                const float v = 0.25f * (float) std::sin (MathConstants<double>::twoPi * 220.0 * (double) (clock + i) / o.sr);
                b.setSample (0, i, v);  b.setSample (1, i, v);
            }
            MidiBuffer midi;
            for (const auto& e : events)
                if (e.at >= clock && e.at < clock + block) midi.addEvent (e.m, (int) (e.at - clock));
            p.processBlock (b, midi);
            for (int i = 0; i < block; ++i)
            {
                const float v = b.getSample (0, i);
                finite = finite && std::isfinite (v);
                out.push_back (v);
            }
            clock += block;
        }
    }

    float source (int i) const                           { return p.modMap.sourceValue (i); }
};

inline double rmsOfDifference (const std::vector<float>& a, const std::vector<float>& b)
{
    const size_t n = std::min (a.size(), b.size());
    double sum = 0.0;
    for (size_t i = 0; i < n; ++i) sum += (double) (a[i] - b[i]) * (double) (a[i] - b[i]);
    return n > 0 ? std::sqrt (sum / (double) n) : 0.0;
}

template <class Proc, class Check>
void checkWindSources (Check&& check, const Options& o)
{
    enum { inputLevel = 0, breath, lip, bite, bend };
    std::cout << "---- NuRAD: breath, lip, bite and bend are MAP modulators, with no setup" << std::endl;
    const auto say = [] (const String& t) { std::cout << "      " << t << std::endl; };
    const auto near = [] (float a, float b, float tol) { return std::abs (a - b) <= tol; };

    {
        Proc p;
        const auto& m = p.modMap;
        check (m.numOwnSources() == 5 && m.source (breath).name == "Breath" && m.source (lip).name == "Lip" && m.source (bite).name == "Bite"
               && m.source (bend).name == "Bend" && ! m.source (breath).bipolar && ! m.source (lip).bipolar && ! m.source (bite).bipolar && m.source (bend).bipolar,
               "MAP lists Breath, Lip and Bite (0..1) and Bend (-1..+1) after Input Level");
    }

    // ---- the gestures, at two block sizes
    struct Seen
    {
        float quiet[4] {}, half = -1.0f, heardHalf = -1.0f, knob = -1.0f, step = -1.0f, full = -1.0f, lipHalf = -1.0f, lipOff = -1.0f, biteOn = -1.0f, biteOff = -1.0f;
        float bendUp = -9.0f, bendDown = -9.0f, bendMid = -9.0f, afterMenu = -1.0f, gone = -1.0f;
        bool finite = false;
    };
    const auto play = [&o] (int blockSize)
    {
        Rig<Proc> r (o, blockSize);
        auto& m = r.p.modMap;
        const int target = m.indexOf (o.param);
        auto* q = m.param (target);
        if (q != nullptr) q->setValueNotifyingHost (o.base);
        m.addModRoute (breath, target, 0.5f);
        Seen s;
        r.until (0.09);                                             // a keyboard player's session so far: no wind data at all
        for (int i = 0; i < 4; ++i) s.quiet[i] = r.source (breath + i);
        r.breath (0.10, 0.12, 0, 64);  r.noteOn (0.12, 60);
        r.cc (0.50, 2, 127);
        r.cc (0.60, 1, 64);            r.cc (0.63, 1, 0);
        r.cc (0.65, 65, 127);          r.cc (0.652, 5, 80);         r.cc (0.68, 65, 0);
        r.bend (0.70, 16383);          r.bend (0.73, 0);            r.bend (0.76, 8192);
        r.cc (0.80, 7, 100);           r.cc (0.80, 11, 127);        // what the NuRAD sends after a menu action
        r.breath (0.85, 0.88, 127, 0); r.noteOff (0.88, 60);
        r.until (0.45);   s.half = r.source (breath);  s.heardHalf = m.heardValue (target);  s.knob = q != nullptr ? q->getValue() : -1.0f;
        r.until (0.50 + (double) blockSize / o.sr);   s.step = r.source (breath);          // the block the jump to full breath is in
        r.until (0.58);   s.full = r.source (breath);
        r.until (0.62);   s.lipHalf = r.source (lip);
        r.until (0.645);  s.lipOff = r.source (lip);
        r.until (0.67);   s.biteOn = r.source (bite);
        r.until (0.695);  s.biteOff = r.source (bite);
        r.until (0.72);   s.bendUp = r.source (bend);
        r.until (0.75);   s.bendDown = r.source (bend);
        r.until (0.78);   s.bendMid = r.source (bend);
        r.until (0.84);   s.afterMenu = r.source (breath);
        r.until (0.99);   s.gone = r.source (breath);
        s.finite = r.finite;
        return s;
    };
    const Seen a = play (64), b = play (512);
    const auto both = [&a, &b] (const std::function<bool (const Seen&)>& ok) { return ok (a) && ok (b); };
    say ("breath at CC 2 = 64: " + String (a.half, 3) + " and " + String (b.half, 3) + " (64 and 512 samples a block); the block full breath arrives in: "
         + String (a.step, 3) + " and " + String (b.step, 3) + "; 80 ms later: " + String (a.full, 4) + " and " + String (b.full, 4));
    say ("lip at CC 1 = 64: " + String (a.lipHalf, 3) + "; bite at CC 65 on + CC 5 = 80: " + String (a.biteOn, 3) + "; bend full up, full down, centre: "
         + String (a.bendUp, 4) + ", " + String (a.bendDown, 4) + ", " + String (a.bendMid, 4));
    check (both ([] (const Seen& s) { return s.quiet[0] == 0.0f && s.quiet[1] == 0.0f && s.quiet[2] == 0.0f && s.quiet[3] == 0.0f; }),
           "with no wind controller all four stand at 0");
    check (both ([&] (const Seen& s) { return near (s.half, 64.0f / 127.0f, 0.004f); }), "Breath follows CC 2 from the first message, with nothing set up (CC 2 = 64 reads 0.504)");
    check (both ([&] (const Seen& s) { return near (s.heardHalf, o.base + 0.5f * s.half, 0.002f) && near (s.knob, o.base, 1.0e-5f); }),
           "a route from Breath moves what is heard (" + o.param + ": " + String (o.base, 2) + " + 0.5 x " + String (a.half, 3) + " = " + String (a.heardHalf, 3) + ") and the knob stays put");
    check (both ([] (const Seen& s) { return s.step > 0.52f && s.step < 0.999f && s.full > 0.999f; }),
           "a jump in the breath is smoothed (part of the way in its own block, there within 80 ms)");
    check (both ([&] (const Seen& s) { return near (s.lipHalf, 64.0f / 127.0f, 0.001f) && s.lipOff == 0.0f; }), "Lip follows the lip sensor (CC 1)");
    check (both ([&] (const Seen& s) { return near (s.biteOn, 80.0f / 127.0f, 0.001f) && s.biteOff == 0.0f; }), "Bite is how hard the mouthpiece is bitten (CC 65 on + CC 5) and 0 when it is let go");
    check (both ([&] (const Seen& s) { return s.bendUp > 0.999f && s.bendUp <= 1.0f && s.bendDown == -1.0f && s.bendMid == 0.0f; }), "Bend is the pitch wheel: +1 full up, -1 full down, 0 at rest");
    check (both ([] (const Seen& s) { return s.afterMenu > 0.999f; }), "CC 7 = 100 and CC 11 = 127 (sent after a menu action) do not move Breath while it is on CC 2");
    check (both ([] (const Seen& s) { return s.gone < 0.001f && s.finite; }), "the breath stopping takes Breath back to 0");

    {   // breath on another controller: found after two tongued notes
        Rig<Proc> r (o, 256);
        r.cc (0.05, 11, 127);                                       // on its own this is housekeeping, not breath
        r.until (0.10);
        const float alone = r.source (breath);
        r.blown (0.20, 0.25, 60, 100, 11);
        r.blown (0.55, 0.25, 62, 100, 11);
        r.breath (0.88, 0.91, 0, 90, 11);  r.noteOn (0.90, 64);
        r.until (1.00);
        const float third = r.source (breath);
        say ("breath on CC 11: " + String (alone, 3) + " before any note, " + String (third, 3) + " on the third note at CC 11 = 90");
        check (alone == 0.0f && near (third, 90.0f / 127.0f, 0.004f), "breath on CC 11 is found after two tongued notes");
    }

    {   // the sound: untouched until the player routes something
        const auto gestures = [] (Rig<Proc>& r)                     // no notes: Woodpecker plays its own game with those
        {
            r.breath (0.10, 0.20, 0, 127);  r.cc (0.25, 1, 100);  r.cc (0.30, 65, 127);  r.cc (0.302, 5, 100);  r.bend (0.35, 16383);
            r.breath (0.60, 0.70, 127, 30);
        };
        Rig<Proc> plain (o, 256), blown (o, 256), routedQuiet (o, 256), routedBlown (o, 256);
        gestures (blown);  gestures (routedBlown);
        for (auto* r : { &routedQuiet, &routedBlown })
        {
            auto& m = r->p.modMap;
            if (auto* q = m.param (m.indexOf (o.param))) q->setValueNotifyingHost (o.base);
            m.addModRoute (breath, m.indexOf (o.param), 0.8f);
        }
        for (auto* r : { &plain, &blown, &routedQuiet, &routedBlown }) r->until (1.0);
        const double untouched = rmsOfDifference (plain.out, blown.out), moved = rmsOfDifference (routedQuiet.out, routedBlown.out);
        say ("the same second of sound with and without the wind data: differs by " + String (untouched, 6) + " with nothing routed, by " + String (moved, 4)
             + " with Breath routed onto " + o.param);
        check (untouched == 0.0 && plain.finite && blown.finite, "wind data with nothing routed changes nothing: the sound is the same sample for sample");
        check (moved > 0.002 && routedBlown.finite, "with Breath routed onto " + o.param + " the player's breath is heard in the effect");
    }

    {   // the routes are saved by name with the project
        Proc p, q;
        auto& m = p.modMap;
        m.addModRoute (breath, m.indexOf (o.param), 0.6f);
        m.addModRoute (bend, m.indexOf (o.param), -0.25f);
        MemoryBlock state;
        p.getStateInformation (state);
        q.setStateInformation (state.getData(), (int) state.getSize());
        const auto r0 = q.modMap.route (0), r1 = q.modMap.route (1);
        check (q.modMap.numRoutes() == 2 && r0.source == breath && r1.source == bend && near (r0.amount, 0.6f, 1.0e-6f) && near (r1.amount, -0.25f, 1.0e-6f),
               "routes from Breath and Bend come back with the project");
    }
}

} // namespace windcheck
