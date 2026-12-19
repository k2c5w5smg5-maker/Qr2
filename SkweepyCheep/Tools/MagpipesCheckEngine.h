// The Magpipes check tool: the checks of the sound and the parameters. Every oscillator mode, insert, filter, route and effect,
// breath, the performers, state, user presets, every factory preset, the loudness controls and the MAP as the engine hears it,
// and a NuRAD played into it (nuradChecks), what the engine shows the screen (statusChecks), whole-synth routes and names
// (routesAndNamesChecks), and the oscillators' new switches, the PM shapes, the noises' pitch and the glide button (oscPmNoiseChecks, at the end),
// then the envelopes, LFOs, inserts and effects, the pad, the variations and character moves of the side panel (varyChecks), and
// sounds made from an audio file (fromAudioChecks; --features writes the preset measurements they use).
// Track A (the engine) adds its checks here. The editor's checks are in MagpipesCheckUi.h.
#pragma once

#include <chrono>
#include <complex>
#include <cstring>
#include <limits>
#include <map>

#include "MagpipesCheckBase.h"
#include "LoudnessCheck.h"
#include "MapCheck.h"
#include "MagpipesPresetRef.h"

namespace magcheck
{

// The sound, from the parameter list to every factory preset. `temp` is an empty folder for the user presets it saves.
inline void soundChecks (const File& temp)
{
    {   // parameters
        StarProcessor p;
        int count = 0;  StringArray ids;  bool unique = true, defaultsOk = true;
        for (auto* prm : p.getParameters())
            if (auto* r = dynamic_cast<RangedAudioParameter*> (prm))
            {
                ++count;  unique = unique && ! ids.contains (r->getParameterID());  ids.add (r->getParameterID());
                defaultsOk = defaultsOk && r->getDefaultValue() >= 0.0f && r->getDefaultValue() <= 1.0f;
            }
        std::cout << "      " << count << " parameters, " << p.getFactoryPresets().size() << " factory presets" << std::endl;
        check (count > 400 && unique && defaultsOk, "the parameter layout is complete, with unique ids and valid defaults");
        check (p.getName() == "Magpipes" && p.acceptsMidi() && ! p.producesMidi(), "a MIDI-in synth called Magpipes");
    }

    {   // out of the box
        StarProcessor p;  Player t (p);
        t.run (0.2);
        check (t.rms (0.2) < 1.0e-6f, "silent until played");
        t.on (48);  t.run (0.5);
        std::cout << "      Init, C2: rms " << String (t.rms (0.2), 3) << "  peak " << String (t.peak(), 3) << std::endl;
        check (t.rms (0.2) > 0.03f && t.finite() && t.peak() < 1.0f, "Init: a note sounds with no setup");
        t.off (48);  t.run (0.8);
        check (t.rms (0.1) < 1.0e-4f, "and stops when the key is released");
    }

    auto sweep = [] (const String& what, const String& id, int n, std::function<void (StarProcessor&)> setup, float minRms)
    {
        StringArray bad;
        float lo = 9.0f, hi = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            StarProcessor p;
            if (setup) setup (p);
            setParam (p, id, (float) i);
            float pk = 0.0f;  bool fin = true;
            const float r = noteRms (p, 36, 0.5, &pk, &fin);
            lo = jmin (lo, r);  hi = jmax (hi, r);
            if (! fin || r < minRms || pk > 1.0f) bad.add (String (i) + " (rms " + String (r, 3) + ", peak " + String (pk, 2) + (fin ? "" : ", not finite") + ")");
        }
        std::cout << "      " << what << ": rms " << String (lo, 3) << " to " << String (hi, 3) << (bad.isEmpty() ? "" : ", problems: " + bad.joinIntoString ("; ")) << std::endl;
        check (bad.isEmpty(), "every " + what + " sounds, cleanly");
    };

    sweep ("oscillator mode (controls at 60 %)", "o1_mode", numOscModes, [] (StarProcessor& p) { setParam (p, "o1_a", 0.6f);  setParam (p, "o1_b", 0.6f); }, 0.02f);
    sweep ("wavetable", "o1_table", Tables::count(), [] (StarProcessor& p) { setParam (p, "o1_pos", 0.5f); }, 0.01f);
    sweep ("insert type in slot A", "insA_type", numInsTypes, [] (StarProcessor& p) { setParam (p, "insA_p1", 0.6f);  setParam (p, "insA_p2", 0.4f); }, 0.01f);
    sweep ("insert type in slot C", "insC_type", numInsTypes, [] (StarProcessor& p) { setParam (p, "insC_p1", 0.3f); }, 0.01f);
    for (int ft = 0; ft < numFilTypes; ++ft)
        sweep ("mode of filter " + String (filNames()[(size_t) ft]), "fil_mode", filModeCount (ft),
               [ft] (StarProcessor& p) { setParam (p, "fil_type", (float) ft);  setParam (p, "fil_cutoff", 900.0f);  setParam (p, "fil_res", 0.6f);  setParam (p, "fil_third", 0.4f); }, 0.005f);
    sweep ("route (feedback 50 %)", "route", numRoutes, [] (StarProcessor& p) { setParam (p, "insA_type", (float) itDist);  setParam (p, "insB_type", (float) itFold);  setParam (p, "feedback", 0.5f);  setParam (p, "o2_on", 1.0f); }, 0.01f);
    sweep ("feedback tap (feedback 90 %)", "fbtap", 3, [] (StarProcessor& p) { setParam (p, "feedback", 0.9f); }, 0.01f);
    sweep ("effect in slot X (mix 60 %)", "fxX_type", numFxTypes, [] (StarProcessor& p) { setParam (p, "fxX_mix", 0.6f); }, 0.01f);
    sweep ("noise type", "n1_type", (int) ntRecorded, [] (StarProcessor& p) { setParam (p, "n1_on", 1.0f);  setParam (p, "o1_on", 0.0f);  setParam (p, "n1_level", 0.7f); }, 0.0004f);   // Geiger is single clicks: low on average by design. Recorded needs an air (MagpipesCheckH1.h)
    sweep ("unison chord (8 voices)", "harmony", (int) harmonyNames().size(), [] (StarProcessor& p) { setParam (p, "unison", 8.0f); }, 0.02f);

    {   // phase modulation changes the sound
        StarProcessor a, b;
        setParam (b, "o1_pm1", 0.7f);
        Player ta (a), tb (b);
        ta.on (48);  tb.on (48);  ta.run (0.3);  tb.run (0.3);
        float diff = 0.0f;
        for (int i = 0; i < ta.out.getNumSamples(); ++i) diff += std::abs (ta.out.getSample (0, i) - tb.out.getSample (0, i));
        check (diff / (float) ta.out.getNumSamples() > 0.01f && tb.finite(), "phase modulation from PM 1 changes the wave");
    }

    // ---- the later additions: eight oscillators, free routing, filter FM and the rest -------------------------------------------
    // the average difference between two settings playing the same note (both start from Init)
    auto difference = [] (std::function<void (StarProcessor&)> setA, std::function<void (StarProcessor&)> setB, int note = 48, double secs = 0.4, bool* finite = nullptr)
    {
        StarProcessor a, b;
        if (setA) setA (a);
        if (setB) setB (b);
        Player ta (a), tb (b);
        ta.on (note);  tb.on (note);  ta.run (secs);  tb.run (secs);
        double d = 0.0;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < ta.out.getNumSamples(); ++i) d += std::abs (ta.out.getSample (c, i) - tb.out.getSample (c, i));
        if (finite != nullptr) *finite = ta.finite() && tb.finite();
        return (float) (d / (2.0 * ta.out.getNumSamples()));
    };

    {   // eight oscillators, each sounds alone
        StringArray bad;
        for (int k = 0; k < numWt; ++k)
        {
            StarProcessor p;
            setParam (p, pid::osc (0, "on"), 0.0f);
            setParam (p, pid::osc (k, "on"), 1.0f);
            setParam (p, pid::osc (k, "table"), (float) (k % Tables::count()));
            float pk = 0.0f;  bool fin = true;
            const float r = noteRms (p, 40, 0.4, &pk, &fin);
            if (! fin || r < 0.02f || pk > 1.0f) bad.add ("osc " + String (k + 1) + " (rms " + String (r, 3) + ")");
        }
        check (bad.isEmpty() && numWt == 8, "eight wavetable oscillators, each plays on its own" + (bad.isEmpty() ? String() : ": " + bad.joinIntoString (", ")));
        bool fin = true;
        const float all = difference (nullptr, [] (StarProcessor& p) { for (int k = 1; k < numWt; ++k) { setParam (p, pid::osc (k, "on"), 1.0f);  setParam (p, pid::osc (k, "semi"), (float) (k * 7 % 12)); } }, 36, 0.4, &fin);
        check (all > 0.01f && fin, "all eight together, cleanly");
    }

    {   // custom routing: left as it starts it is the serial layout; a wire changes it
        const auto voiced = [] (StarProcessor& p) { setParam (p, "insA_type", (float) itDist);  setParam (p, "insB_type", (float) itFold);  setParam (p, "insA_p1", 0.5f);
                                                    setParam (p, "feedback", 0.4f);  setParam (p, "o2_on", 1.0f);  setParam (p, "fil_cutoff", 1200.0f); };
        bool fin = true;
        const float same = difference (voiced, [voiced] (StarProcessor& p) { voiced (p);  setParam (p, "route", (float) rCustom); }, 48, 0.4, &fin);
        std::cout << "      custom routing as it starts vs A > B > Filter > C: difference " << String (same, 7) << std::endl;
        check (same < 1.0e-5f && fin, "custom routing starts as A > B > Filter > C (with feedback after the filter)");
        const float wired = difference ([voiced] (StarProcessor& p) { voiced (p);  setParam (p, "route", (float) rCustom); },
                                        [voiced] (StarProcessor& p) { voiced (p);  setParam (p, "route", (float) rCustom);
                                                                      setParam (p, pid::routeIn (rdOut), (float) ((1 << rsInsC) | (1 << rsOsc1))); }, 48, 0.4, &fin);
        check (wired > 0.005f && fin, "a wire on the patch grid (oscillator 1 straight to the output) changes the sound");
        const float modAudio = difference ([] (StarProcessor& p) { setParam (p, "route", (float) rCustom); },
                                           [] (StarProcessor& p) { setParam (p, "route", (float) rCustom);  setParam (p, "mod1_type", (float) mtLfo);  setParam (p, "mod1_rate", 60.0f);
                                                                   setParam (p, pid::modAudio (0), (float) sMod1);
                                                                   setParam (p, pid::routeIn (rdFilter), (float) ((1 << rsInsB) | (1 << rsMod1))); }, 48, 0.4, &fin);
        check (modAudio > 0.002f && fin, "a modulator patched in as audio is heard");
    }

    {   // the rest
        bool fin = true;
        const auto report = [&] (const String& what, float d, float least = 0.005f) { check (d > least && fin, what + " (difference " + String (d, 4) + ")"); };
        report ("filter FM from oscillator 2 changes the filter",
                difference ([] (StarProcessor& p) { setParam (p, "o2_on", 1.0f);  setParam (p, "o2_semi", 7.0f);  setParam (p, "fil_cutoff", 700.0f);  setParam (p, "fil_fmsrc", 1.0f); },
                            [] (StarProcessor& p) { setParam (p, "o2_on", 1.0f);  setParam (p, "o2_semi", 7.0f);  setParam (p, "fil_cutoff", 700.0f);  setParam (p, "fil_fmsrc", 1.0f);  setParam (p, "fil_fm", 0.7f); }, 48, 0.4, &fin));
        report ("an oscillator read backwards", difference (nullptr, [] (StarProcessor& p) { setParam (p, "o1_rev", 1.0f); }, 48, 0.4, &fin));
        report ("an oscillator upside down", difference (nullptr, [] (StarProcessor& p) { setParam (p, "o1_inv", 1.0f); }, 48, 0.4, &fin));
        report ("unison position spread reads the table in several places",
                difference ([] (StarProcessor& p) { setParam (p, "unison", 4.0f);  setParam (p, "o1_table", 5.0f);  setParam (p, "o1_pos", 0.4f); },
                            [] (StarProcessor& p) { setParam (p, "unison", 4.0f);  setParam (p, "o1_table", 5.0f);  setParam (p, "o1_pos", 0.4f);  setParam (p, "unipos", 0.8f); }, 48, 0.4, &fin));
        report ("unison phase spread", difference ([] (StarProcessor& p) { setParam (p, "unison", 4.0f); },
                                                   [] (StarProcessor& p) { setParam (p, "unison", 4.0f);  setParam (p, "uniphase", 0.0f); }, 48, 0.4, &fin));
        report ("wide unison detune", difference ([] (StarProcessor& p) { setParam (p, "unison", 4.0f);  setParam (p, "unidetune", 0.5f); },
                                                  [] (StarProcessor& p) { setParam (p, "unison", 4.0f);  setParam (p, "unidetune", 0.5f);  setParam (p, "uniwide", 1.0f); }, 48, 0.4, &fin));
        report ("noise colour follows the keys",
                difference ([] (StarProcessor& p) { setParam (p, "o1_on", 0.0f);  setParam (p, "n1_on", 1.0f);  setParam (p, "n1_level", 0.7f); },
                            [] (StarProcessor& p) { setParam (p, "o1_on", 0.0f);  setParam (p, "n1_on", 1.0f);  setParam (p, "n1_level", 0.7f);  setParam (p, "n1_key", 1.0f); }, 84, 0.4, &fin), 0.001f);
        report ("the feedback low cut",
                difference ([] (StarProcessor& p) { setParam (p, "feedback", 0.8f);  setParam (p, "insA_type", (float) itDist); },
                            [] (StarProcessor& p) { setParam (p, "feedback", 0.8f);  setParam (p, "insA_type", (float) itDist);  setParam (p, "fbhp", 1.0f); }, 36, 0.4, &fin), 0.001f);
        const auto lfoToCutoff = [] (StarProcessor& p, int type)
        {
            setParam (p, "fil_cutoff", 500.0f);  setParam (p, "mod5_type", (float) type);  setParam (p, "mod5_rate", 3.0f);
            setParam (p, "mod5_shape", 0.0f);  setParam (p, "mod5_shape2", 4.0f);  setParam (p, "mod5_every", 1.0f);
            setParam (p, "m01_src", (float) (sMod1 + 4));  setParam (p, "m01_dst", (float) dCutoff);  setParam (p, "m01_amt", 0.6f);
        };
        report ("the switcher LFO changes shape between cycles",
                difference ([lfoToCutoff] (StarProcessor& p) { lfoToCutoff (p, mtLfo); }, [lfoToCutoff] (StarProcessor& p) { lfoToCutoff (p, mtSwitcher); }, 36, 1.0, &fin));
        {
            StarProcessor p;  setParam (p, "amp_pan", 1.0f);
            Player t (p);  t.on (48);  t.run (0.3);
            const int n = t.out.getNumSamples();
            check (t.out.getRMSLevel (0, 0, n) < t.out.getRMSLevel (1, 0, n) * 0.2f, "the amp pans the voice");
        }
    }

    {   // an LFO in the matrix moves the cutoff
        StarProcessor p;
        setParam (p, "fil_cutoff", 500.0f);  setParam (p, "mod5_type", (float) mtLfo);  setParam (p, "mod5_rate", 4.0f);
        setParam (p, "m01_src", (float) (sMod1 + 4));  setParam (p, "m01_dst", (float) dCutoff);  setParam (p, "m01_amt", 0.6f);
        Player t (p);  t.on (36);  t.run (1.0);
        float lo = 1.0f, hi = 0.0f;
        for (int k = 2; k < 18; ++k) { const float r = t.out.getRMSLevel (0, k * 2400, 2400); lo = jmin (lo, r);  hi = jmax (hi, r); }
        std::cout << "      LFO to cutoff: 50 ms level swings " << String (lo, 3) << " to " << String (hi, 3) << std::endl;
        check (hi > lo * 1.5f && t.finite(), "an LFO routed in the matrix moves the filter");
    }

    {   // a performer steps through its pattern, and the pattern keys choose the pattern
        StarProcessor p;
        setParam (p, "perf1_on", 1.0f);  setParam (p, "perf1_rate", 2.0f);  setParam (p, "perf1_pattern", 3.0f);   // the rise
        setParam (p, "m01_src", (float) sPerf1);  setParam (p, "m01_dst", (float) dAmp);  setParam (p, "m01_amt", -0.8f);
        setParam (p, "remote", 2.0f);                                                                               // C0 (MIDI 24) .. B0 choose
        Player t (p);  t.on (48);  t.run (0.6);
        const auto s1 = p.getStatus();
        t.run (0.25);
        const auto s2 = p.getStatus();
        check (s1.step[0] != s2.step[0], "a performer moves through its steps (" + String (s1.step[0]) + " then " + String (s2.step[0]) + ")");
        t.on (24 + 6);  t.run (0.1);
        check (p.getStatus().pattern[0] == 6, "a pattern key (F#0) chooses pattern 7, and plays no note");
        check (p.getStatus().voices == 1, "the pattern key adds no voice");
        t.off (30);  t.off (48);  t.run (0.5);
    }

    {   // breath: a wind controller (CC 2) is the loudness once it is noticed
        StarProcessor p;  Player t (p);
        t.cc (2, 127);  t.on (48);  t.run (0.3);  const float loud = t.rms (0.1);
        t.cc (2, 20);  t.run (0.3);  const float soft = t.rms (0.1);
        t.cc (2, 0);  t.run (0.3);  const float none = t.rms (0.1);
        std::cout << "      breath 127 / 20 / 0: rms " << String (loud, 3) << " / " << String (soft, 3) << " / " << String (none, 4) << std::endl;
        check (p.getStatus().wind && loud > soft * 2.0f && none < loud * 0.05f, "breath on CC 2 plays the note's loudness (NuRAD / EWI)");
    }

    {   // mono and legato with glide
        StarProcessor p;
        setParam (p, "vmode", 2.0f);  setParam (p, "glide", 120.0f);
        Player t (p);  t.on (48);  t.run (0.2);  t.on (55);  t.run (0.2);
        check (p.getStatus().voices == 1 && t.finite(), "legato plays one voice for overlapping notes");
    }

    {   // state, with a drawn performer step and a user preset
        StarProcessor a;
        setParam (a, "fil_cutoff", 1234.0f);  setParam (a, "o1_mode", 5.0f);
        a.setPerfStep (1, 4, 7, 0.25f, 1.0f);
        MemoryBlock m;  a.getStateInformation (m);
        StarProcessor b;  b.setStateInformation (m.getData(), (int) m.getSize());
        check (std::abs (getParam (b, "fil_cutoff") - 1234.0f) < 1.0f && (int) getParam (b, "o1_mode") == 5, "the state brings back the parameters");
        check (std::abs (b.getPerfValue (1, 4, 7) - 0.25f) < 1.0e-6f && b.getPerfSlope (1, 4, 7) > 0.99f, "and the drawn performer patterns");
        a.setUserPresetFolder (temp);
        check (a.saveUserPreset ("Test Bass").wasOk(), "a user preset saves");
        StarProcessor c;  c.setUserPresetFolder (temp);
        check (c.getUserPresetNames().contains ("Test Bass") && c.loadUserPreset ("Test Bass") && std::abs (getParam (c, "fil_cutoff") - 1234.0f) < 1.0f
               && std::abs (c.getPerfValue (1, 4, 7) - 0.25f) < 1.0e-6f, "and loads again with its patterns");
    }

    {   // cost: eight notes, four unison voices each, every slot busy
        StarProcessor p;
        setParam (p, "unison", 4.0f);  setParam (p, "o2_on", 1.0f);  setParam (p, "insA_type", (float) itDist);  setParam (p, "insB_type", (float) itFold);
        setParam (p, "fxX_type", (float) fxReverb);  setParam (p, "fxY_type", (float) fxChorus);
        Player t (p);
        for (int n = 0; n < 8; ++n) t.on (36 + n * 3);
        const auto t0 = std::chrono::steady_clock::now();
        t.run (4.0);
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::cout << "      8 notes x 4 unison, two inserts, two effects: " << String (100.0 * secs / 4.0, 1) << " % of one core" << std::endl;
        check (secs < 4.0 && t.finite(), "renders faster than real time with everything busy");
    }

    {   // every factory preset: the riff, level and cleanliness
        StarProcessor p;
        StringArray problems;
        const int n = (int) p.getFactoryPresets().size();
        for (int i = 0; i < n; ++i)
        {
            p.loadFactoryPreset (i);
            float pk = 0.0f;  bool fin = true;
            const float r = playRiff (p, pk, fin);
            if (! fin || r < 0.02f || pk > 1.0f) problems.add (String (p.getFactoryPresets()[(size_t) i].name) + " (rms " + String (r, 3) + ", peak " + String (pk, 2) + ")");
        }
        if (problems.size() > 0) std::cout << "      problems: " << problems.joinIntoString (", ") << std::endl;
        check (problems.isEmpty(), "every factory preset sounds, without clipping (" + String (n) + ")");
    }
}

// the loudness controls, and the MAP in the engine
inline void loudnessAndMapChecks()
{
    {   // the loudness controls
        StarProcessor p;
        loudcheck::Rig rig { p, p.apvts, p.loudness, [&p] { p.loadFactoryPreset (1); } };
        loudcheck::checkLoudness (rig, check);
    }
    {   // MAP: controllers and modulators onto any parameter (the filter's cutoff is the one listened to)
        mapcheck::Options o;
        o.param = pid::fil ("cutoff");
        // A2: in Magpipes the routes from its own modulators belong to the sound, so loading a preset replaces them with the
        // preset's. The preset loaded here is therefore the same sound saved as a user preset: the step then shows that the
        // controller and LFO routes are left alone and the sound's routes come back with the sound. The A2 section checks that a
        // factory preset takes the sound's routes away and leaves the others.
        o.loadPreset = [] (AudioProcessor& ap)
        {
            auto& p = static_cast<StarProcessor&> (ap);
            const auto folder = File::getSpecialLocation (File::tempDirectory).getChildFile ("skweepy_magpipes_mapcheck_" + String (Time::getMillisecondCounter()));
            p.setUserPresetFolder (folder);
            const bool ok = p.saveUserPreset ("Same Sound").wasOk() && p.loadUserPreset ("Same Sound");
            std::cout << "      (Magpipes: the preset loaded is the same sound saved as a user preset" << (ok ? "" : ", WHICH FAILED") << ")" << std::endl;
            folder.deleteRecursively();
        };
        mapcheck::checkMap<StarProcessor> (check, o);
    }
    {   // MAP, Magpipes' own modulators: the amp envelope, the eight modulators, the performers and the trackers, as the matrix sees them
        StarProcessor p;
        auto& m = p.modMap;
        const int first = 1 + numMod, firstTrack = first + numPerf, n = firstTrack + numTrack;
        // A2: the map has every matrix source after None (own source i is matrix source i + 1); Amp Env up to Tracker 4 come first, as before
        bool named = m.numOwnSources() == numSources - 1;
        for (int i = 0; i < numSources - 1 && named; ++i)
        {
            const int src = i + 1;
            const bool both = (src >= sMod1 && src < sTrack1) || src == sKey || src == sBend || src == sRandom1 || src == sRandom2;
            named = m.source (i).name == String (sourceNames()[(size_t) src]) && m.source (i).bipolar == both;
        }
        check (named && n == 16, "the map lists every matrix source after None under the matrix's names, Amp Env, Mod 1-8, Performer 1-3 and Tracker 1-4 first ("
                                     + String (m.numOwnSources()) + " sources; the modulators, performers, key, pitch wheel and random values swing both ways)");

        for (int k = 0; k < numPerf; ++k) setParam (p, pid::perf (k, "on"), 1.0f);
        setParam (p, pid::perf (1, "bipolar"), 1.0f);  setParam (p, pid::perf (1, "pattern"), 7.0f);  setParam (p, pid::perf (2, "pattern"), 4.0f);
        setParam (p, pid::mod (5, "bipolar"), 0.0f);                                 // modulator 6: a one-way LFO
        Player t (p);
        std::vector<float> lo ((size_t) n, 9.0f), hi ((size_t) n, -9.0f);
        bool same = true;
        float lowKey = 0.0f;
        t.on (48);
        for (int b = 0; b < roundToInt (2.0 * sr) / block; ++b)
        {
            if (b == roundToInt (sr) / block) { lowKey = m.sourceValue (firstTrack);  t.on (84); }
            t.run ((double) block / sr);
            const auto st = p.getStatus();
            for (int i = 0; i < numMod; ++i) same = same && std::abs (m.sourceValue (1 + i) - st.mod[(size_t) i]) < 1.0e-9f;
            for (int i = 0; i < n; ++i) { lo[(size_t) i] = jmin (lo[(size_t) i], m.sourceValue (i));  hi[(size_t) i] = jmax (hi[(size_t) i], m.sourceValue (i)); }
        }
        const float highKey = m.sourceValue (firstTrack);
        bool inside = true, moved = true;
        for (int i = 0; i < n; ++i)
        {
            std::cout << "      " << m.source (i).name.paddedRight (' ', 14) << String (lo[(size_t) i], 3).paddedLeft (' ', 7) << " to " << String (hi[(size_t) i], 3).paddedLeft (' ', 7) << std::endl;
            inside = inside && lo[(size_t) i] >= (m.source (i).bipolar ? -1.0001f : -0.0001f) && hi[(size_t) i] <= 1.0001f;
            if (i < firstTrack) moved = moved && hi[(size_t) i] - lo[(size_t) i] > 0.05f;
        }
        check (same, "the modulators the map is handed are the ones the screen shows (the newest note's)");
        check (inside && moved && t.finite(), "with the performers on, every envelope, modulator and performer moves and stays inside its listed range");
        check (lo[(size_t) first] >= -0.0001f && lo[(size_t) first + 1] < -0.5f && lo[6] >= -0.0001f && lo[5] < -0.5f,
               "a performer or an LFO set one-way reports 0..1, set bipolar -1..+1");
        check (std::abs (lowKey - 48.0f / 127.0f) < 0.01f && std::abs (highKey - 84.0f / 127.0f) < 0.01f,
               "Tracker 1 follows the newest key (" + String (lowKey, 3) + " for C2, " + String (highKey, 3) + " for C5)");
    }
    {   // MAP: one of Magpipes' own LFOs, connected in the MAP instead of the matrix, moves the filter
        StarProcessor p;
        auto& m = p.modMap;
        setParam (p, "fil_cutoff", 500.0f);  setParam (p, "mod5_type", (float) mtLfo);  setParam (p, "mod5_rate", 4.0f);
        const int route = m.addModRoute (5, m.indexOf ("fil_cutoff"), 0.3f);         // source 5: Mod 5
        Player t (p);  t.on (36);  t.run (1.0);
        float lo = 1.0f, hi = 0.0f;
        for (int k = 2; k < 18; ++k) { const float r = t.out.getRMSLevel (0, k * 2400, 2400); lo = jmin (lo, r);  hi = jmax (hi, r); }
        std::cout << "      " << m.source (5).name << " to the cutoff through the MAP: 50 ms level swings " << String (lo, 3) << " to " << String (hi, 3) << std::endl;
        check (route >= 0 && m.source (5).name == "Mod 5" && hi > lo * 1.5f && t.finite() && std::abs (getParam (p, "fil_cutoff") - 500.0f) < 0.5f,
               "Mod 5 routed in the MAP moves the filter, and the cutoff knob stays at 500 Hz");
    }
}

// ---- the reference presets ---------------------------------------------------------------------------------------------------------
// Thirty factory presets, spread across the bank, each with its level and its brightness as the engine made them when
// MagpipesPresetRef.h was written. A change to the engine that is not meant to change the sound must leave them where they are.
inline constexpr int refNote = 36, refVelocity = 100;
inline constexpr int refHeld = 48000, refTotal = 72000;     // samples at 48 kHz: the key is down for a second, then half a second of release
inline constexpr float refLevelTolerance = 0.3f;            // dB
inline constexpr float refBrightTolerance = 3.0f;           // per cent
inline constexpr int refCount = 30;

struct PresetSound
{
    float levelDb = -120.0f;        // the RMS of the whole note, both channels, in dB below full scale
    float centroidHz = 0.0f;        // where the middle of the spectrum lies: each frequency weighted by how strong it is
    bool finite = true;
};

// a radix-2 FFT in place (the tool's own, so the measure does not move when the plug-in's code does)
inline void refFft (std::vector<std::complex<double>>& a)
{
    const int n = (int) a.size();
    for (int i = 1, j = 0; i < n; ++i)
    {
        int bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap (a[(size_t) i], a[(size_t) j]);
    }
    for (int len = 2; len <= n; len <<= 1)
    {
        const double ang = -MathConstants<double>::twoPi / len;
        const std::complex<double> step (std::cos (ang), std::sin (ang));
        for (int i = 0; i < n; i += len)
        {
            std::complex<double> w (1.0, 0.0);
            for (int j = 0; j < len / 2; ++j)
            {
                const auto u = a[(size_t) (i + j)], v = a[(size_t) (i + j + len / 2)] * w;
                a[(size_t) (i + j)] = u + v;
                a[(size_t) (i + j + len / 2)] = u - v;
                w *= step;
            }
        }
    }
}

// One factory preset, always played the same way: a new plug-in (the engine seeds its random numbers when it is prepared, so
// every run draws the same ones), the preset, one note at a fixed velocity held for a second, and half a second of its release.
// `rate` is 48 kHz for the table and the check. The tool's --preset-ref mode also plays at 48001 Hz to see how steady a preset is.
inline PresetSound measurePreset (int index, double rate = sr)
{
    StarProcessor p;
    p.loadFactoryPreset (index);
    p.setPlayConfigDetails (0, 2, rate, block);
    p.prepareToPlay (rate, block);
    AudioBuffer<float> out (2, refTotal);
    out.clear();
    for (int pos = 0; pos < refTotal; pos += block)
    {
        const int n = jmin (block, refTotal - pos);
        MidiBuffer midi;
        if (pos == 0) midi.addEvent (MidiMessage::noteOn (1, refNote, (uint8) refVelocity), 0);
        if (refHeld >= pos && refHeld < pos + n) midi.addEvent (MidiMessage::noteOff (1, refNote), refHeld - pos);
        AudioBuffer<float> b (2, n);
        b.clear();
        p.processBlock (b, midi);
        out.copyFrom (0, pos, b, 0, 0, n);
        out.copyFrom (1, pos, b, 1, 0, n);
    }

    PresetSound s;
    double power = 0.0;
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < refTotal; ++i)
        {
            const double x = out.getSample (c, i);
            if (! std::isfinite (x)) { s.finite = false;  return s; }
            power += x * x;
        }
    power /= 2.0 * refTotal;
    s.levelDb = power > 1.0e-12 ? (float) (10.0 * std::log10 (power)) : -120.0f;

    // the spectrum: frames of 4096 samples, half over one another, each under a raised-cosine window; the strengths add up
    // over the frames and the two channels
    constexpr int frame = 4096, hop = 2048;
    std::vector<double> strength ((size_t) frame / 2, 0.0);
    std::vector<std::complex<double>> a ((size_t) frame);
    for (int c = 0; c < 2; ++c)
        for (int start = 0; start + frame <= refTotal; start += hop)
        {
            for (int i = 0; i < frame; ++i)
                a[(size_t) i] = out.getSample (c, start + i) * (0.5 - 0.5 * std::cos (MathConstants<double>::twoPi * i / frame));
            refFft (a);
            for (int k = 1; k < frame / 2; ++k) strength[(size_t) k] += std::abs (a[(size_t) k]);
        }
    double sum = 0.0, weighted = 0.0;
    for (int k = 1; k < frame / 2; ++k) { sum += strength[(size_t) k];  weighted += strength[(size_t) k] * (k * sr / frame); }
    s.centroidHz = sum > 0.0 ? (float) (weighted / sum) : 0.0f;
    return s;
}

// "30 factory presets keep their level (0.3 dB) and brightness (3 %)": every later change to the engine must keep this.
// If a preset or the engine's sound is MEANT to change, make the table again (--preset-ref) and say so.
inline void presetRefChecks()
{
    StarProcessor bank;
    const auto& presets = bank.getFactoryPresets();
    StringArray changed;
    float worstDb = 0.0f, worstPct = 0.0f;
    int rows = 0;
    for (const auto& r : presetRefs)
    {
        ++rows;
        if (r.index < 0 || r.index >= (int) presets.size() || String (presets[(size_t) r.index].name) != String (r.name))
        {
            changed.add (String (r.name) + " (it is not preset " + String (r.index) + " any more)");
            continue;
        }
        const auto now = measurePreset (r.index);
        const float db = now.levelDb - r.levelDb;
        const float pct = r.centroidHz > 0.0f ? 100.0f * (now.centroidHz / r.centroidHz - 1.0f) : 100.0f;
        if (now.finite) { worstDb = jmax (worstDb, std::abs (db));  worstPct = jmax (worstPct, std::abs (pct)); }
        if (! now.finite || std::abs (db) > refLevelTolerance || std::abs (pct) > refBrightTolerance)
            changed.add (String (r.name) + (now.finite ? " (level " + String (db, 2) + " dB, brightness " + String (pct, 1) + " %)" : String (" (not finite)")));
    }
    std::cout << "      " << rows << " reference presets, note " << refNote << " for a second and its release: the level is within " << String (worstDb, 3)
              << " dB and the brightness within " << String (worstPct, 2) << " % of the stored table" << std::endl;
    if (! changed.isEmpty()) std::cout << "      changed: " << changed.joinIntoString (", ") << std::endl;
    check (rows == refCount && changed.isEmpty(), "30 factory presets keep their level (0.3 dB) and brightness (3 %)");
}

// The tool's --preset-ref mode: measures the reference presets and writes MagpipesPresetRef.h.
// The bank is cut into thirty equal runs and one preset is taken from each: the one in the middle of its run, or the next one
// along if that one is not steady. Steady: played at 48001 Hz in place of 48000 Hz it keeps its level within 0.05 dB and its
// brightness within 0.5 %. A sound that swings more than that from so small a nudge would also swing between two computers.
inline int writePresetRef (const File& file)
{
    StarProcessor bank;
    const auto& presets = bank.getFactoryPresets();
    const int n = (int) presets.size();
    if (n < refCount) { std::cerr << "the bank has only " << n << " presets" << std::endl;  return 1; }
    struct Row { int index = -1;  PresetSound sound; };
    std::vector<Row> rows;
    for (int slot = 0; slot < refCount; ++slot)
    {
        const int first = slot * n / refCount, end = (slot + 1) * n / refCount, middle = (first + end) / 2;
        Row best;
        double bestSwing = 1.0e9;
        bool steady = false;
        for (int k = 0; k < end - first && ! steady; ++k)
        {
            const int index = first + (middle - first + k) % (end - first);
            const auto a = measurePreset (index), b = measurePreset (index, sr + 1.0);
            if (! a.finite || ! b.finite || a.levelDb < -60.0f || a.centroidHz <= 0.0f) continue;
            const double db = std::abs (b.levelDb - a.levelDb), pct = std::abs (100.0 * (b.centroidHz / a.centroidHz - 1.0));
            const double swing = jmax (db / 0.05, pct / 0.5);                  // 1: at the limit of steady
            steady = swing < 1.0;
            std::cout << String (index).paddedLeft (' ', 4) << "  " << String (presets[(size_t) index].name).paddedRight (' ', 28) << String (a.levelDb, 3).paddedLeft (' ', 9) << " dB"
                      << String (a.centroidHz, 2).paddedLeft (' ', 10) << " Hz   nudged: " << String (db, 4) << " dB, " << String (pct, 3) << " %" << (steady ? "" : "   (not steady: the next one is tried)") << std::endl;
            if (swing < bestSwing) { bestSwing = swing;  best.index = index;  best.sound = a; }
        }
        if (best.index < 0) { std::cerr << "no preset from " << first << " to " << end - 1 << " can be measured" << std::endl;  return 1; }
        if (! steady) std::cout << "      none from " << first << " to " << end - 1 << " is steady: " << best.index << " is the steadiest and is taken" << std::endl;
        rows.push_back (best);
    }

    String text;
    text << "// Magpipes: the level and the brightness of thirty factory presets, as the engine made them when this file was written.\n"
         << "// The check \"30 factory presets keep their level (0.3 dB) and brightness (3 %)\" plays them again and compares.\n"
         << "// Written by:  skweepy_magpipes_check --preset-ref Tools/MagpipesPresetRef.h      Do not edit it by hand.\n"
         << "// Write it again only when a preset, or the sound of the engine, is meant to change. Say so when you do.\n"
         << "// How a row is measured: measurePreset() in MagpipesCheckEngine.h. Note " << refNote << " at velocity " << refVelocity << ", held for a second at 48 kHz,\n"
         << "// with half a second of its release. Level: the RMS of all of it, in dB. Brightness: the spectral centroid, in Hz.\n"
         << "#pragma once\n\n"
         << "namespace magcheck\n{\n\n"
         << "struct PresetRef { int index;  const char* name;  float levelDb, centroidHz; };\n\n"
         << "inline constexpr PresetRef presetRefs[] = {\n";
    for (const auto& r : rows)
    {
        const auto name = String (presets[(size_t) r.index].name).replace ("\\", "\\\\").replace ("\"", "\\\"");
        text << "    { " << String (r.index).paddedLeft (' ', 3) << ", " << ("\"" + name + "\",").paddedRight (' ', 30)
             << (String (r.sound.levelDb, 3) + "f,").paddedLeft (' ', 10) << (String (r.sound.centroidHz, 2) + "f").paddedLeft (' ', 11) << " },\n";
    }
    text << "};\n\n} // namespace magcheck\n";
    if (! file.replaceWithText (text, false, false, "\n")) { std::cerr << "could not write " << file.getFullPathName() << std::endl;  return 1; }
    std::cout << "wrote " << file.getFullPathName() << " (" << rows.size() << " presets)" << std::endl;
    return 0;
}

// ---- NuRAD ---------------------------------------------------------------------------------------------------------------------------
// A made-up NuRAD (docs/NURAD.md says what the real one sends), played through processBlock. Every message lands on its own
// sample. Breath is CC 2 every 6 ms, rising from 20 ms before each tongued note. A slur is the new note-on, then the old
// note-off 2 ms later. A note-off is a note-on with velocity 0.
struct Nurad
{
    StarProcessor& p;
    AudioBuffer<float> out { 2, 0 };
    std::vector<std::pair<int, MidiMessage>> events;         // the sample each message lands on
    std::vector<int> voices;                                 // sounding voices after each block
    std::vector<bool> wind;                                  // "wind controller playing" after each block
    int breathCc = 2;

    explicit Nurad (StarProcessor& proc, int breathController = 2) : p (proc), breathCc (breathController)
    {
        p.setPlayConfigDetails (0, 2, sr, block);  p.prepareToPlay (sr, block);
    }
    static int at (double seconds)                       { return roundToInt (seconds * sr); }
    void send (double t, const MidiMessage& m)           { events.push_back ({ at (t), m }); }
    void cc (double t, int number, int value)            { send (t, MidiMessage::controllerEvent (1, number, value)); }
    void breath (double t, int value)                    { cc (t, breathCc, value); }
    void breathRamp (double t0, double t1, int v0, int v1)
    {
        const int steps = jmax (1, roundToInt ((t1 - t0) / 0.006));
        for (int i = 0; i <= steps; ++i) breath (t0 + (t1 - t0) * i / steps, roundToInt (v0 + (double) (v1 - v0) * i / steps));
    }
    void on (double t, int note, int velocity = 100)     { send (t, MidiMessage::noteOn (1, note, (uint8) velocity)); }
    void off (double t, int note)                        { send (t, MidiMessage::noteOn (1, note, (uint8) 0)); }
    void tongue (double t, int note, int level, int velocity = 100)   { breathRamp (t - 0.020, t + 0.016, 1, level);  on (t, note, velocity); }
    void slur (double t, int from, int to)               { on (t, to);  off (t + 0.002, from); }
    void stop (double t, int note, int level)            { breathRamp (t - 0.018, t, level, 0);  off (t, note); }
    void bite (double t, int amount)                     { if (amount > 0) { cc (t, 65, 127);  cc (t + 0.001, 5, amount); } else { cc (t, 5, 0);  cc (t + 0.001, 65, 0); } }

    // play on until `seconds` from the start (every message up to there must already be in)
    void run (double seconds)
    {
        std::stable_sort (events.begin(), events.end(), [] (const auto& a, const auto& b) { return a.first < b.first; });
        const int end = at (seconds);
        size_t next = 0;
        while (next < events.size() && events[next].first < out.getNumSamples()) ++next;
        while (out.getNumSamples() < end)
        {
            const int start = out.getNumSamples(), n = jmin (block, end - start);
            MidiBuffer midi;
            for (; next < events.size() && events[next].first < start + n; ++next) midi.addEvent (events[next].second, events[next].first - start);
            AudioBuffer<float> b (2, n);  b.clear();
            p.processBlock (b, midi);
            out.setSize (2, start + n, true);
            out.copyFrom (0, start, b, 0, 0, n);  out.copyFrom (1, start, b, 1, 0, n);
            const auto st = p.getStatus();
            voices.push_back (st.voices);  wind.push_back (st.wind);
        }
    }

    float rms (double t0, double t1) const               { const int a = at (t0), n = at (t1) - a;  return 0.5f * (out.getRMSLevel (0, a, n) + out.getRMSLevel (1, a, n)); }
    float peak (double t0, double t1) const              { const int a = at (t0);  return out.getMagnitude (a, at (t1) - a); }
    bool finite() const
    {
        for (int c = 0; c < 2; ++c) for (int i = 0; i < out.getNumSamples(); ++i) if (! std::isfinite (out.getSample (c, i))) return false;
        return true;
    }
    int mostVoices (double t0, double t1) const
    {
        int most = 0;
        for (size_t b = 0; b < voices.size(); ++b)
            if ((int) (b + 1) * block > at (t0) && (int) b * block < at (t1)) most = jmax (most, voices[b]);
        return most;
    }
    bool windAt (double t) const                         { const size_t b = (size_t) (at (t) / block);  return b < wind.size() && wind[b]; }

    // The pitch as a MIDI note number (60.5 = a quarter tone above middle C), from 21 ms of the left channel starting at t.
    // It is the lag at which the wave best matches itself, looked for between two notes less than an octave apart.
    float pitch (double t, float lowNote, float highNote) const
    {
        static constexpr int n = 1024;
        const auto hz = [] (float note) { return 440.0 * std::pow (2.0, (note - 69.0) / 12.0); };
        const int lagMin = (int) std::floor (sr / hz (highNote)), lagMax = (int) std::ceil (sr / hz (lowNote)), start = at (t);
        if (start < 0 || start + n + lagMax + 2 > out.getNumSamples()) return -1.0f;
        const float* x = out.getReadPointer (0) + start;
        std::vector<double> d ((size_t) (lagMax + 2), 0.0);
        int best = lagMin;
        for (int lag = lagMin - 1; lag <= lagMax + 1; ++lag)
        {
            double sum = 0.0;
            for (int i = 0; i < n; ++i) { const double e = (double) x[i] - (double) x[i + lag];  sum += e * e; }
            d[(size_t) lag] = sum;
            if (lag >= lagMin && lag <= lagMax && sum < d[(size_t) best]) best = lag;
        }
        const double a = d[(size_t) best - 1], b = d[(size_t) best], c = d[(size_t) best + 1], curve = a - 2.0 * b + c;
        const double lag = best + (curve > 0.0 ? jlimit (-0.5, 0.5, 0.5 * (a - c) / curve) : 0.0);
        return (float) (69.0 + 12.0 * std::log2 (sr / lag / 440.0));
    }

    // the wobble of the pitch between t0 and t1, around `note`: how deep (cents either side) and how fast (Hz)
    void wobble (double t0, double t1, float note, float& cents, float& rate) const
    {
        std::vector<double> track;
        const double hop = 0.002;
        for (double t = t0; t < t1; t += hop) track.push_back (pitch (t, note - 2.0f, note + 2.0f));
        double lo = 1.0e9, hi = -1.0e9, mean = 0.0;
        for (double v : track) { lo = jmin (lo, v);  hi = jmax (hi, v);  mean += v / (double) track.size(); }
        cents = (float) (50.0 * (hi - lo));
        double first = -1.0, last = -1.0;  int crossings = 0;
        for (size_t i = 1; i < track.size(); ++i)
            if (track[i - 1] < mean && track[i] >= mean)
            {
                const double when = ((double) i - 1.0 + (mean - track[i - 1]) / (track[i] - track[i - 1])) * hop;
                if (first < 0.0) first = when;
                last = when;  ++crossings;
            }
        rate = crossings >= 2 ? (float) ((crossings - 1) / (last - first)) : 0.0f;
    }

    // where the middle of the spectrum lies, from 170 ms of both channels starting at t
    float centroid (double t) const
    {
        constexpr int frame = 8192;
        const int start = at (t);
        if (start + frame > out.getNumSamples()) return 0.0f;
        std::vector<std::complex<double>> a ((size_t) frame);
        double sum = 0.0, weighted = 0.0;
        for (int c = 0; c < 2; ++c)
        {
            for (int i = 0; i < frame; ++i) a[(size_t) i] = out.getSample (c, start + i) * (0.5 - 0.5 * std::cos (MathConstants<double>::twoPi * i / frame));
            refFft (a);
            for (int k = 1; k < frame / 2; ++k) { const double m = std::abs (a[(size_t) k]);  sum += m;  weighted += m * (k * sr / frame); }
        }
        return sum > 0.0 ? (float) (weighted / sum) : 0.0f;
    }
};

inline bool sameSamples (const AudioBuffer<float>& a, const AudioBuffer<float>& b)
{
    if (a.getNumSamples() != b.getNumSamples() || a.getNumChannels() != b.getNumChannels()) return false;
    for (int c = 0; c < a.getNumChannels(); ++c)
        if (std::memcmp (a.getReadPointer (c), b.getReadPointer (c), sizeof (float) * (size_t) a.getNumSamples()) != 0) return false;
    return true;
}

// "NuRAD ready, out of the box": a factory-default NuRAD plays any preset with nothing to set up, and a keyboard hears no change.
inline void nuradChecks()
{
    std::cout << "---- NuRAD" << std::endl;
    const auto dB = [] (float ratio) { return 20.0f * std::log10 (jmax (1.0e-9f, ratio)); };

    {   // breath is found at once, and is the loudness
        StarProcessor p;  Nurad n (p);
        n.breath (0.05, 0);  n.on (0.10, 60);                     // breath at nothing, then the note (a NuRAD with a fixed velocity sends them this way round)
        n.breath (0.40, 127);                                      // all of the breath in one step
        n.breathRamp (0.70, 0.73, 127, 50);
        n.stop (1.10, 60, 50);
        n.run (1.6);
        const float none = n.peak (0.10, 0.40), step = n.rms (0.400, 0.403), loud = n.rms (0.55, 0.70), soft = n.rms (0.85, 1.05), after = n.rms (1.45, 1.6);
        std::cout << "      Init, C3: breath 0 -> peak " << String (none, 6) << ", 127 -> rms " << String (loud, 3) << " (" << String (step, 4) << " in the first 3 ms of the step), 50 -> "
                  << String (soft, 3) << ", stopped -> " << String (after, 6) << std::endl;
        check (n.windAt (0.09) && n.windAt (0.3), "breath on CC 2 is found the moment it arrives, before the first note");
        check (none < 1.0e-5f, "with the breath at 0 after the note-on the output is silent");
        check (loud > 0.03f && soft > 0.002f && loud > 2.0f * soft && n.finite() && n.peak (0.0, 1.6) < 1.0f, "the level follows the breath: 127 is more than twice as loud as 50");
        check (step < 0.3f * loud, "the breath is smoothed: a step in it does not arrive as a step in the sound");
        check (after < 1.0e-4f && n.mostVoices (1.45, 1.6) == 0, "the breath stopping ends the note");
    }

    // a sound whose envelope would show a restart: it falls to 40 % in 150 ms, so a note that starts again jumps by 8 dB
    const auto shaped = [] (StarProcessor& p) { setParam (p, "amp_attack", 40.0f);  setParam (p, "amp_decay", 150.0f);  setParam (p, "amp_sustain", 0.4f); };
    // the level in 20 ms windows from 50 ms before the slur to 150 ms after it, against the 50 ms before that: the most it rises and falls
    const auto swing = [dB] (const Nurad& n, double slurAt, float& up, float& down)
    {
        const float before = n.rms (slurAt - 0.10, slurAt - 0.05);
        up = down = 0.0f;
        for (double t = slurAt - 0.05; t < slurAt + 0.15; t += 0.01)
        {
            const float change = dB (n.rms (t, t + 0.02) / before);
            up = jmax (up, change);  down = jmin (down, change);
        }
    };
    {   // one legato voice, whatever the preset's voice mode
        bool attack = true, oneVoice = true, steady = true, moved = true, held = true;
        for (int mode = 0; mode < 3; ++mode)
        {
            StarProcessor p;  shaped (p);  setParam (p, "vmode", (float) mode);
            Nurad n (p);
            n.tongue (0.10, 60, 110);
            n.slur (0.60, 60, 67);
            n.on (1.00, 72);  n.off (1.20, 72);                    // a trill key: down, and up again while 67 is still held under it
            n.stop (1.50, 67, 110);
            n.run (1.9);
            float up = 0.0f, down = 0.0f, up2 = 0.0f, down2 = 0.0f, up3 = 0.0f, down3 = 0.0f;
            swing (n, 0.60, up, down);  swing (n, 1.00, up2, down2);  swing (n, 1.20, up3, down3);
            const float early = n.rms (0.100, 0.110), full = n.rms (0.135, 0.155);
            const float p0 = n.pitch (0.50, 58.0f, 69.0f), p1 = n.pitch (0.62, 58.0f, 69.0f), p2 = n.pitch (1.10, 65.0f, 74.0f), p3 = n.pitch (1.30, 65.0f, 74.0f);
            std::cout << "      " << StringArray { "Poly", "Mono", "Legato" }[mode] << ": the first 10 ms of the tongued note " << String (dB (early / full), 1) << " dB under its peak; at the slur the level moves "
                      << String (up, 2) << " / " << String (down, 2) << " dB; pitch " << String (p0, 2) << " > " << String (p1, 2) << " > " << String (p2, 2) << " > " << String (p3, 2)
                      << "; most voices " << n.mostVoices (0.0, 1.9) << std::endl;
            attack = attack && early < 0.5f * full;
            oneVoice = oneVoice && n.mostVoices (0.0, 1.45) == 1 && n.mostVoices (0.0, 1.9) == 1;
            steady = steady && up < 1.5f && down > -1.5f && up2 < 1.5f && down2 > -1.5f && up3 < 1.5f && down3 > -1.5f;
            moved = moved && std::abs (p0 - 60.0f) < 0.05f && std::abs (p1 - 67.0f) < 0.05f;
            held = held && std::abs (p2 - 72.0f) < 0.05f && std::abs (p3 - 67.0f) < 0.05f;
        }
        check (attack, "a tongued note has its attack (Poly, Mono and Legato presets)");
        check (oneVoice, "the line is one voice all the way through, whatever the preset's voice mode");
        check (steady, "a slur does not start the note again: the level stays within 1.5 dB where a restart would jump by 8 dB");
        check (moved, "and the pitch moves to the new note (C3 to G3, within 5 cents)");
        check (held, "letting go of the upper note of two goes back to the one still held, again without a new attack");
    }

    {   // the bite sensor is glide
        const auto glideTo = [] (int amount, float presetGlide, float& early, float& mid, float& late)
        {
            StarProcessor p;
            if (presetGlide > 0.0f) setParam (p, "glide", presetGlide);
            Nurad n (p);
            n.tongue (0.10, 60, 110);
            if (amount > 0) n.bite (0.40, amount);
            n.slur (0.50, 60, 67);
            n.run (1.2);
            early = n.pitch (0.515, 58.5f, 69.0f);  mid = n.pitch (0.565, 58.5f, 69.0f);  late = n.pitch (1.10, 58.5f, 69.0f);     // 0.565 to 0.59 s: 26 to 36 % of 250 ms
            return n.mostVoices (0.0, 1.2) == 1 && n.finite();
        };
        float e0, m0, l0, e1, m1, l1, e2, m2, l2, e3, m3, l3;
        const bool ok0 = glideTo (0, 0.0f, e0, m0, l0), ok1 = glideTo (127, 0.0f, e1, m1, l1), ok2 = glideTo (64, 0.0f, e2, m2, l2), ok3 = glideTo (0, 200.0f, e3, m3, l3);
        std::cout << "      slur C3 > G3, pitch 15 ms / 65 ms / 600 ms after it: no bite " << String (e0, 2) << " / " << String (m0, 2) << " / " << String (l0, 2)
                  << "; full bite " << String (e1, 2) << " / " << String (m1, 2) << " / " << String (l1, 2) << "; half bite " << String (e2, 2) << " / " << String (m2, 2) << " / " << String (l2, 2)
                  << "; no bite, the preset's Glide at 200 ms " << String (e3, 2) << " / " << String (m3, 2) << " / " << String (l3, 2) << std::endl;
        check (ok0 && std::abs (e0 - 67.0f) < 0.1f && std::abs (l0 - 67.0f) < 0.05f, "with no bite a slur is on the new note at once (within 10 cents, 15 ms after it)");
        check (ok1 && m1 > 61.0f && m1 < 66.0f && e1 > 60.0f && e1 < m1 && std::abs (l1 - 67.0f) < 0.05f,
               "with the mouthpiece bitten (CC 65 + CC 5) the slur glides: 26 to 36 % of the way through 250 ms the pitch is between the two notes, and it arrives");
        check (ok2 && m2 > m1 + 0.5f && m2 < 66.9f, "a softer bite is a shorter glide");
        check (ok3 && m3 > 61.0f && m3 < 66.0f && std::abs (l3 - 67.0f) < 0.05f, "a preset with a glide time of its own glides on a slur without a bite");
    }

    {   // the lip sensor is vibrato
        StarProcessor p;  Nurad n (p);
        n.tongue (0.10, 72, 110);
        n.cc (0.60, 1, 127);                                       // lip, current firmware
        n.cc (2.00, 1, 0);
        n.cc (2.50, 4, 127);                                       // lip, older firmware
        n.cc (3.20, 4, 64);
        n.run (4.0);
        float c0, r0, c1, r1, c2, r2, c3, r3, c4, r4;
        n.wobble (0.30, 0.58, 72.0f, c0, r0);  n.wobble (0.80, 1.95, 72.0f, c1, r1);  n.wobble (2.15, 2.45, 72.0f, c2, r2);
        n.wobble (2.70, 3.15, 72.0f, c3, r3);  n.wobble (3.40, 3.95, 72.0f, c4, r4);
        StarProcessor q;  setParam (q, "lipvib", 0.0f);
        Nurad m (q);
        m.tongue (0.10, 72, 110);  m.cc (0.30, 1, 127);  m.run (1.0);
        float c5, r5;
        m.wobble (0.50, 0.95, 72.0f, c5, r5);
        std::cout << "      lip 0: +/-" << String (c0, 1) << " cents; lip 127 (CC 1): +/-" << String (c1, 1) << " cents at " << String (r1, 2) << " Hz; lip 0 again: +/-" << String (c2, 1)
                  << "; CC 4 at 127: +/-" << String (c3, 1) << ", at 64: +/-" << String (c4, 1) << "; Lip > Vibrato at 0, lip 127: +/-" << String (c5, 1) << std::endl;
        check (c0 < 2.0f && c2 < 2.0f, "with the lip off the note is steady (under 2 cents of wobble)");
        check (std::abs (c1 - 35.0f) < 4.0f && std::abs (r1 - 5.5f) < 0.2f, "the lip sensor (CC 1) at full is a vibrato of +/-35 cents at 5.5 Hz");
        check (c3 > 30.0f && c3 < 39.0f && c4 > 14.0f && c4 < 21.0f, "the lip on CC 4 (older firmware) does the same, and half the lip is half the depth");
        check (c5 < 2.0f, "Lip > Vibrato at 0 turns it off");
    }

    {   // pitch bend, panic, and the messages a NuRAD sends after menu actions
        StarProcessor p;  Nurad n (p);
        n.tongue (0.10, 60, 110);
        n.send (0.30, MidiMessage::pitchWheel (1, 16383));
        n.send (0.60, MidiMessage::pitchWheel (1, 8192));
        n.cc (0.90, 123, 0);                                       // panic: all notes off, then a note-off for every note
        for (int k = 0; k < 128; ++k) n.off (0.90, k);
        n.tongue (1.60, 62, 110);
        n.run (2.0);
        const float bent = n.pitch (0.45, 58.0f, 69.0f), back = n.pitch (0.75, 58.0f, 69.0f), quiet = n.rms (1.35, 1.55);
        std::cout << "      bend full up: " << String (bent, 3) << " (C3 is 60); 450 ms after CC 123, the breath still at 110: rms " << String (quiet, 6) << std::endl;
        check (std::abs (bent - 62.0f) < 0.03f && std::abs (back - 60.0f) < 0.03f, "pitch bend full up is +2 semitones");
        check (quiet < 1.0e-4f && n.mostVoices (1.35, 1.55) == 0, "CC 123 (the NuRAD's panic) silences it, with the breath still up");
        check (n.rms (1.8, 2.0) > 0.03f && std::abs (n.pitch (1.8, 58.0f, 69.0f) - 62.0f) < 0.05f, "and the next tongued note plays");

        const auto phrase = [] (Nurad& x, bool menu)
        {
            if (menu) { x.cc (0.095, 7, 100);  x.cc (0.096, 11, 127); }
            x.tongue (0.10, 60, 110);  x.slur (0.35, 60, 64);
            if (menu) { x.cc (0.45, 7, 100);  x.cc (0.451, 11, 127); }
            x.stop (0.60, 64, 110);
            if (menu) { x.cc (0.795, 7, 100);  x.cc (0.796, 11, 127); }
            x.tongue (0.80, 65, 90);  x.stop (1.10, 65, 90);
            x.run (1.5);
        };
        StarProcessor a, b;  Nurad na (a), nb (b);
        phrase (na, false);  phrase (nb, true);
        check (na.rms (0.2, 0.5) > 0.03f && sameSamples (na.out, nb.out), "CC 7 = 100 and CC 11 = 127 change nothing when the breath is CC 2: the same phrase with them is the same, sample for sample");
    }

    {   // breath on another controller is found by listening
        StarProcessor p;  Nurad n (p, 11);
        n.tongue (0.10, 60, 110);  n.stop (0.40, 60, 110);
        n.tongue (0.60, 62, 110);  n.stop (0.90, 62, 110);
        n.tongue (1.10, 64, 127);
        n.breathRamp (1.50, 1.53, 127, 50);
        n.breath (1.90, 0);                                        // the note is still held
        n.run (2.3);
        const float first = n.rms (0.2, 0.38), loud = n.rms (1.3, 1.5), soft = n.rms (1.7, 1.9), none = n.rms (2.1, 2.3);
        std::cout << "      breath on CC 11: wind at the first note " << (n.windAt (0.3) ? "yes" : "no") << ", at the second " << (n.windAt (0.8) ? "yes" : "no")
                  << "; third note at 127 / 50 / 0: rms " << String (loud, 3) << " / " << String (soft, 3) << " / " << String (none, 6) << std::endl;
        check (first > 0.03f && ! n.windAt (0.3) && n.windAt (0.8) && n.windAt (1.2), "breath on CC 11 is found after two tongued notes (the first still plays, as a key would)");
        check (loud > 2.0f * soft && soft > 0.002f && none < 1.0e-4f && n.mostVoices (0.6, 2.3) == 1, "and is then the loudness, on one voice");
    }

    {   // breath brightens a sound whose filter is in use, unless the sound already does that itself
        // the same phrase (full breath, then half) through a sound: where the middle of its spectrum lies at each, and the sound itself
        const auto play = [] (std::function<void (StarProcessor&)> setup, float amount, float& atFull, float& atHalf, int preset = -1)
        {
            StarProcessor p;
            if (preset >= 0) p.loadFactoryPreset (preset);
            else { setParam (p, "fil_cutoff", 1200.0f);  setParam (p, "fil_res", 0.6f); }
            setParam (p, "breathbright", amount);
            if (setup) setup (p);
            Nurad n (p);
            n.tongue (0.10, 60, 127);  n.breathRamp (0.70, 0.73, 127, 64);  n.run (1.3);
            atFull = n.centroid (0.45);  atHalf = n.centroid (1.0);
            return n.out;
        };
        const auto noFilter = [] (StarProcessor& p) { setParam (p, "fil_on", 0.0f); };
        const auto comb     = [] (StarProcessor& p) { setParam (p, "fil_type", (float) ftComb); };
        const auto highPass = [] (StarProcessor& p) { setParam (p, "fil_mode", 3.0f); };              // SVF: HP 12
        const auto windOff  = [] (StarProcessor& p) { setParam (p, "wind", 1.0f); };
        // a matrix row from Breath to the filter's cutoff, as every factory preset has
        const auto row      = [] (StarProcessor& p, float amount) { setParam (p, "m01_src", (float) sBreath);  setParam (p, "m01_dst", (float) dCutoff);  setParam (p, "m01_amt", amount); };
        const auto ownRow   = [row] (StarProcessor& p) { row (p, 0.25f); };
        const auto deadRow  = [row] (StarProcessor& p) { row (p, 0.0f); };

        // a sound with no such row: the default amount, and the knob sets how much
        float f0, h0, f5, h5, f1, h1, a, b;
        const auto with0 = play (nullptr, 0.0f, f0, h0), with5 = play (nullptr, 0.5f, f5, h5), with1 = play (nullptr, 1.0f, f1, h1);
        std::cout << "      no Breath > Cutoff row: the spectrum's middle at half breath is " << String (h0, 0) << " Hz with Breath > Bright at 0, " << String (h5, 0) << " Hz at 50 % (the default), "
                  << String (h1, 0) << " Hz at 100 %; at full breath " << String (f0, 0) << " / " << String (f5, 0) << " / " << String (f1, 0) << " Hz" << std::endl;
        check (h5 < 0.85f * h0 && h1 < 0.85f * h5 && f5 > 1.25f * h5 && with5.getRMSLevel (0, 0, with5.getNumSamples()) > 0.02f,
               "a sound that does not route breath to the filter gets darker at half breath as Breath > Bright rises (and more breath is brighter)");
        check (std::abs (f0 / h0 - 1.0f) < 0.02f && std::abs (f5 / f0 - 1.0f) < 0.02f && std::abs (f1 / f0 - 1.0f) < 0.02f && ! sameSamples (with5, with0) && ! sameSamples (with1, with5),
               "at 0 the breath leaves the filter alone, and at full breath the filter is where the sound has it whatever the amount");
        bool alone = true;
        for (const auto& setup : { std::function<void (StarProcessor&)> (noFilter), std::function<void (StarProcessor&)> (comb), std::function<void (StarProcessor&)> (highPass), std::function<void (StarProcessor&)> (windOff) })
            alone = alone && sameSamples (play (setup, 1.0f, a, b), play (setup, 0.0f, a, b));
        check (alone, "with the filter off, a comb filter (its cutoff is a pitch), a high-pass, or Wind = Off, Breath > Bright changes nothing, sample for sample");

        // a sound with its own row keeps exactly its own amount: nothing is added to it
        float rf0, rh0, rf1, rh1, pf0, ph0, pf1, ph1, d0, d1;
        const auto own0 = play (ownRow, 0.0f, rf0, rh0), own1 = play (ownRow, 1.0f, rf1, rh1);
        const auto pipe0 = play (nullptr, 0.0f, pf0, ph0, 255), pipe1 = play (nullptr, 1.0f, pf1, ph1, 255);         // a factory preset: they all have the row
        const bool dead = ! sameSamples (play (deadRow, 0.0f, a, d0), play (deadRow, 1.0f, a, d1));                   // a row at amount 0 is no row
        std::cout << "      with a Breath > Cutoff row of its own: at half breath " << String (rh0, 1) << " Hz with Breath > Bright at 0 and " << String (rh1, 1) << " Hz at 100 % (full breath: "
                  << String (rf0, 0) << " Hz); the factory preset Pipe: " << String (ph0, 1) << " and " << String (ph1, 1) << " Hz; the row at amount 0: " << String (d0, 0) << " and " << String (d1, 0) << " Hz" << std::endl;
        check (std::abs (rh1 / rh0 - 1.0f) < 1.0e-4f && rf0 > 1.25f * rh0 && sameSamples (own0, own1),
               "a sound with a matrix row from Breath to the cutoff measures the same brightness at half breath with Breath > Bright at 0 and at 100 %: its own amount is all there is");
        check (std::abs (ph1 / ph0 - 1.0f) < 1.0e-4f && sameSamples (pipe0, pipe1) && pipe0.getRMSLevel (0, 0, pipe0.getNumSamples()) > 0.02f,
               "so a factory preset under the NuRAD is the same, sample for sample, wherever the knob is");
        check (dead && d1 < 0.85f * d0, "a row whose amount is 0 does not count: that sound gets Breath > Bright like any other");
    }

    {   // the Wind Controller setting
        StarProcessor off;  shaped (off);  setParam (off, "wind", 1.0f);
        Nurad n (off);
        n.breath (0.05, 0);  n.on (0.10, 60);  n.slur (0.60, 60, 67);  n.off (1.0, 67);
        n.run (1.2);
        float up = 0.0f, down = 0.0f;
        swing (n, 0.60, up, down);
        std::cout << "      Wind = Off: breath 0, rms " << String (n.rms (0.3, 0.55), 3) << "; at the slur " << n.mostVoices (0.6, 0.602) << " voices and the level rises " << String (up, 1) << " dB" << std::endl;
        check (n.rms (0.3, 0.55) > 0.02f && ! n.windAt (0.3) && n.mostVoices (0.6, 0.602) == 2 && up > 3.0f,
               "Wind = Off: the same stream plays like a keyboard (the note sounds with no breath, and the slurred note is a new voice with its own attack)");

        StarProcessor on;  setParam (on, "wind", 2.0f);
        Nurad m (on);
        m.on (0.10, 60);  m.on (0.30, 64);  m.off (0.302, 60);     // no breath data at all yet
        m.breathRamp (0.60, 0.64, 1, 110);
        m.run (1.0);
        check (m.peak (0.0, 0.6) < 1.0e-5f && m.mostVoices (0.0, 1.0) == 1 && m.rms (0.8, 1.0) > 0.03f && std::abs (m.pitch (0.8, 58.0f, 69.0f) - 64.0f) < 0.05f,
               "Wind = On: silent until the breath comes, and one legato voice from the first note");

        // an MPE controller is not a wind controller: it announces fifteen note channels, then two fingers with their own pressure
        StarProcessor mpe;  Nurad e (mpe);
        e.cc (0.02, 101, 0);  e.cc (0.02, 100, 6);  e.cc (0.02, 6, 15);
        e.send (0.10, MidiMessage::channelPressureChange (2, 100));  e.send (0.10, MidiMessage::noteOn (2, 60, (uint8) 100));
        e.send (0.20, MidiMessage::channelPressureChange (3, 100));  e.send (0.20, MidiMessage::noteOn (3, 67, (uint8) 100));
        e.run (0.6);
        check (e.mostVoices (0.3, 0.6) == 2 && e.rms (0.3, 0.6) > 0.02f, "Wind = Auto stays out of the way of an MPE controller: two fingers are two voices");
    }

    {   // a keyboard hears no change: with no breath data, Auto is the path it always had, bit for bit
        const auto keys = [] (StarProcessor& p)
        {
            Nurad k (p);
            k.on (0.05, 48);  k.on (0.15, 55, 90);  k.on (0.25, 60, 110);                 // a chord, spread
            k.cc (0.30, 1, 80);  k.cc (0.31, 4, 100);  k.cc (0.32, 65, 127);  k.cc (0.321, 5, 100);  k.cc (0.35, 7, 100);  k.cc (0.351, 11, 127);
            k.send (0.40, MidiMessage::pitchWheel (1, 12000));
            k.off (0.50, 48);  k.off (0.55, 55);  k.on (0.56, 62);  k.off (0.58, 60);     // overlapping, as a legato line
            k.send (0.60, MidiMessage::pitchWheel (1, 8192));  k.cc (0.62, 1, 0);
            k.off (0.80, 62);
            k.on (0.90, 36, 127);  k.off (1.00, 36);
            k.run (1.3);
            return k.out;
        };
        const int presets[] = { -1, 5, 35, 65, 95, 125, 155, 185, 215, 245, 264, 275 };       // -1: Init
        StringArray differ;
        float quietest = 1.0f;
        for (int index : presets)
        {
            StarProcessor a, b;
            if (index >= 0) { a.loadFactoryPreset (index);  b.loadFactoryPreset (index); }
            setParam (b, "wind", 1.0f);
            const auto oa = keys (a), ob = keys (b);
            quietest = jmin (quietest, oa.getRMSLevel (0, 0, oa.getNumSamples()));
            if (! sameSamples (oa, ob) || a.getStatus().wind) differ.add (index < 0 ? String ("Init") : String (a.getFactoryPresets()[(size_t) index].name));
        }
        if (! differ.isEmpty()) std::cout << "      differ: " << differ.joinIntoString (", ") << std::endl;
        check (differ.isEmpty() && quietest > 0.005f,
               "Wind = Auto with no breath data: keyboard playing is bit-identical to Wind = Off, the path a keyboard has always had (Init and 11 factory presets; chords, wheel, bend, CC 4, 5, 7, 11 and 65)");
    }

    {   // every kind of factory preset under the NuRAD: the first of each of the twenty families
        StarProcessor bank;
        const auto& presets = bank.getFactoryPresets();
        std::vector<int> firsts;
        for (int i = 0; i < (int) presets.size(); ++i)
            if (i == 0 || presets[(size_t) i].category != presets[(size_t) i - 1].category) firsts.push_back (i);
        StringArray bad;
        float quietest = 9.0f, loudest = 0.0f;
        for (int index : firsts)
        {
            StarProcessor p;
            p.loadFactoryPreset (index);
            Nurad n (p);
            n.breath (0.05, 0);  n.on (0.10, 60);                  // the note with the breath at nothing: silence
            n.off (0.40, 60);
            n.tongue (0.60, 60, 120);  n.slur (1.00, 60, 65);  n.slur (1.20, 65, 62);  n.stop (1.50, 62, 120);
            n.run (1.8);
            const float none = n.peak (0.0, 0.58), level = n.rms (0.60, 1.00), pk = n.peak (0.0, 1.8);
            const int most = n.mostVoices (0.0, 1.8);
            quietest = jmin (quietest, level);  loudest = jmax (loudest, pk);
            if (! n.finite() || none > 1.0e-5f || level < 0.01f || pk >= 1.0f || most != 1 || ! n.windAt (0.7))
                bad.add (String (presets[(size_t) index].name) + " (breath 0: peak " + String (none, 6) + ", playing: rms " + String (level, 3) + ", peak " + String (pk, 2) + ", voices " + String (most) + ")");
        }
        std::cout << "      " << firsts.size() << " presets, one from each family: tongued C3 at breath 120 then two slurs, rms from " << String (quietest, 3) << ", highest peak " << String (loudest, 2) << std::endl;
        if (! bad.isEmpty()) std::cout << "      problems: " << bad.joinIntoString ("; ") << std::endl;
        check (firsts.size() == 20 && bad.isEmpty(), "20 factory presets of different kinds all sound under the NuRAD stream on one voice, stay under full scale, and are silent at breath 0");
    }
}

// ---- A1: what the screen needs to see ----------------------------------------------------------------------------------------------
// Status carries the pitch wheel, the mod wheel, the pressure, the newest sounding note, what the matrix adds to each
// destination for that note, and the macros as the engine used them. All of it is only read: the sound does not change.
inline void statusChecks()
{
    std::cout << "---- A1: what the screen needs to see" << std::endl;
    const auto about = [] (float a, float b, float tolerance = 0.002f) { return std::abs (a - b) <= tolerance; };
    const double oneBlock = (double) block / sr;

    {   // the pitch wheel, the mod wheel and the pressure
        StarProcessor p;  Player t (p);
        t.run (0.05);
        const auto rest = p.getStatus();
        check (about (rest.bend, 0.0f, 0.0f) && about (rest.wheel, 0.0f, 0.0f) && about (rest.aftertouch, 0.0f, 0.0f) && about (rest.velocity, 0.0f, 0.0f) && rest.key == -1,
               "before anything is played the wheels and the pressure read 0 and there is no key (-1)");
        auto send = [&p, &t] (const MidiMessage& m) { t.pending.addEvent (m, 0);  t.run (0.1);  return p.getStatus(); };

        const float up = send (MidiMessage::pitchWheel (1, 16383)).bend, down = send (MidiMessage::pitchWheel (1, 0)).bend;
        const float half = send (MidiMessage::pitchWheel (1, 12288)).bend;
        const auto mid = send (MidiMessage::pitchWheel (1, 8192));
        std::cout << "      pitch wheel full up " << String (up, 4) << ", full down " << String (down, 4) << ", half up " << String (half, 4) << ", centre " << String (mid.bend, 4) << std::endl;
        check (about (up, 8191.0f / 8192.0f) && about (down, -1.0f) && about (half, 0.5f) && about (mid.bend, 0.0f) && about (mid.wheel, 0.0f, 0.0f) && about (mid.aftertouch, 0.0f, 0.0f),
               "the pitch wheel reads back from -1 to +1, and moves nothing else");

        const float full = send (MidiMessage::controllerEvent (1, 1, 127)).wheel;
        const auto part = send (MidiMessage::controllerEvent (1, 1, 64));
        std::cout << "      mod wheel (CC 1) at 127 " << String (full, 4) << ", at 64 " << String (part.wheel, 4) << std::endl;
        check (about (full, 1.0f) && about (part.wheel, 64.0f / 127.0f) && about (part.bend, 0.0f) && about (part.aftertouch, 0.0f, 0.0f),
               "the mod wheel (CC 1) reads back from 0 to 1, and moves nothing else");

        const auto pressed = send (MidiMessage::channelPressureChange (1, 100));
        const float key = send (MidiMessage::aftertouchChange (1, 60, 50)).aftertouch;
        const auto let = send (MidiMessage::channelPressureChange (1, 0));
        std::cout << "      channel pressure 100 " << String (pressed.aftertouch, 4) << ", key pressure 50 " << String (key, 4) << ", pressure 0 " << String (let.aftertouch, 4) << std::endl;
        check (about (pressed.aftertouch, 100.0f / 127.0f) && about (key, 50.0f / 127.0f) && about (let.aftertouch, 0.0f) && about (pressed.wheel, 64.0f / 127.0f) && about (pressed.bend, 0.0f)
                   && ! pressed.wind && pressed.key == -1 && t.rms (0.9) < 1.0e-6f,
               "channel pressure and key pressure read back from 0 to 1; the wheel stays where it was and nothing sounds");
        check (about (send (MidiMessage::controllerEvent (1, 1, 0)).wheel, 0.0f), "the mod wheel goes back to 0");
    }

    {   // the newest note: its key and its velocity
        StarProcessor p;
        setParam (p, "amp_release", 50.0f);
        Player t (p);
        t.on (52, 90);   t.run (0.1);       const auto first = p.getStatus();
        t.on (64, 30);   t.run (0.1);       const auto second = p.getStatus();
        t.off (64);      t.run (oneBlock);  const auto tail = p.getStatus();       // let go, still sounding
        t.run (0.3);                        const auto under = p.getStatus();      // its tail is over: the note held under it
        t.off (52);      t.run (oneBlock);  const auto lastTail = p.getStatus();
        t.run (0.3);                        const auto end = p.getStatus();
        std::cout << "      keys: " << first.key << " (velocity " << String (first.velocity, 3) << "), then " << second.key << " (" << String (second.velocity, 3) << "), in its tail " << tail.key
                  << ", after it " << under.key << " (" << String (under.velocity, 3) << "), in the last tail " << lastTail.key << ", at the end " << end.key << std::endl;
        check (first.key == 52 && about (first.velocity, 90.0f / 127.0f, 1.0e-5f) && first.voices == 1, "a note's key and velocity read back (E2 at 90)");
        check (second.key == 64 && about (second.velocity, 30.0f / 127.0f, 1.0e-5f) && second.voices == 2, "a second note is the newest: its key and velocity are shown");
        check (tail.key == 64 && tail.voices == 2 && under.key == 52 && about (under.velocity, 90.0f / 127.0f, 1.0e-5f) && under.voices == 1,
               "a let-go note stays the newest while its tail sounds, then the note still held is shown");
        check (lastTail.key == 52 && lastTail.voices == 1 && end.key == -1 && about (end.velocity, 0.0f, 0.0f) && end.voices == 0,
               "after the release and the tail the key is -1 again and the velocity 0");
    }

    {   // what the matrix adds to each destination, for the newest voice
        auto lfo = [] (StarProcessor& p, bool routed)
        {
            setParam (p, "fil_cutoff", 500.0f);  setParam (p, "mod5_type", (float) mtLfo);  setParam (p, "mod5_rate", 4.0f);
            if (routed) { setParam (p, "m01_src", (float) (sMod1 + 4));  setParam (p, "m01_dst", (float) dCutoff);  setParam (p, "m01_amt", 0.6f); }
        };
        auto largest = [] (const StarProcessor::Status& st, int skip) { float m = 0.0f;  for (int d = 0; d < numDests; ++d) if (d != skip) m = jmax (m, std::abs (st.dest[(size_t) d]));  return m; };
        const int blocksIn = roundToInt (sr) / block;                               // a second

        StarProcessor p;  lfo (p, true);
        Player t (p);
        float before = 0.0f;
        for (int b = 0; b < blocksIn / 4; ++b) { t.run (oneBlock);  before = jmax (before, largest (p.getStatus(), -1)); }
        t.on (36);
        float lo = 9.0e9f, hi = -9.0e9f, others = 0.0f, apart = 0.0f, single = 0.0f;
        int turns = 0;  float last = 0.0f, lastStep = 0.0f;
        for (int b = 0; b < blocksIn; ++b)
        {
            t.run (oneBlock);
            const auto st = p.getStatus();
            const float c = st.dest[(size_t) dCutoff];
            lo = jmin (lo, c);  hi = jmax (hi, c);
            others = jmax (others, largest (st, dCutoff));
            apart = jmax (apart, std::abs (c - st.mod[4] * 0.6f * destScale (dCutoff)));        // the sum is the LFO times the row's amount, in octaves
            single = jmax (single, std::abs (c - p.getDestNow (dCutoff)));
            if (b > 0) { const float step = c - last;  if (step * lastStep < 0.0f) ++turns;  if (step < 0.0f || step > 0.0f) lastStep = step; }
            last = c;
        }
        t.off (36);  t.run (1.0);
        const float after = largest (p.getStatus(), -1);
        std::cout << "      LFO > cutoff at 60 %: Status dest[cutoff] swings " << String (lo, 2) << " to " << String (hi, 2) << " octaves and turns " << turns
                  << " times in a second; furthest from LFO x amount " << String (apart, 6) << "; every other destination " << String (others, 6) << std::endl;
        check (hi - lo > 8.0f && hi <= 4.81f && lo >= -4.81f && turns >= 6 && turns <= 9, "an LFO routed in the matrix onto the cutoff makes Status dest[cutoff] move while a note is held");
        check (apart < 1.0e-4f && single < 1.0e-9f && others < 1.0e-9f, "that sum is the LFO times the row's amount, in the cutoff's own units, and no other destination moves");
        check (before < 1.0e-9f && after < 1.0e-9f && p.getStatus().key == -1, "with no voice sounding every destination reads 0");

        StarProcessor q;  lfo (q, false);
        Player u (q);  u.on (36);
        float unrouted = 0.0f, lfoSwing = 0.0f;
        for (int b = 0; b < blocksIn / 2; ++b) { u.run (oneBlock);  const auto st = q.getStatus();  unrouted = jmax (unrouted, std::abs (st.dest[(size_t) dCutoff]));  lfoSwing = jmax (lfoSwing, std::abs (st.mod[4])); }
        check (unrouted < 1.0e-9f && lfoSwing > 0.9f && q.getStatus().key == 36, "with no route the same LFO leaves Status dest[cutoff] at 0");
    }

    {   // the macros as heard
        StarProcessor p;
        auto& m = p.modMap;
        setParam (p, "macro1", 0.25f);  setParam (p, "macro3", 0.5f);  setParam (p, "macro16", 0.8f);
        setParam (p, "mod5_type", (float) mtLfo);  setParam (p, "mod5_rate", 4.0f);
        setParam (p, "m01_src", (float) (sMacro1 + 2));  setParam (p, "m01_dst", (float) dCutoff);  setParam (p, "m01_amt", 0.5f);
        Player t (p);
        t.on (48);  t.run (0.1);
        const auto plain = p.getStatus();
        bool asSet = true;
        for (int i = 0; i < numMacro; ++i) asSet = asSet && about (plain.macroHeard[(size_t) i], plain.macro[(size_t) i], 0.0f) && about (p.getMacroHeard (i), plain.macro[(size_t) i], 0.0f);
        check (asSet && about (plain.macroHeard[0], 0.25f, 1.0e-6f) && about (plain.macroHeard[2], 0.5f, 1.0e-6f) && about (plain.macroHeard[15], 0.8f, 1.0e-6f) && about (plain.macroHeard[1], 0.0f, 0.0f),
               "with nothing mapped onto them the sixteen macros as heard are the macros as set");

        const int route = m.addModRoute (5, m.indexOf ("macro3"), 0.4f);         // source 5: Mod 5, the LFO
        float lo = 9.0f, hi = -9.0f, own = 0.0f, rest = 0.0f, apart = 0.0f;
        for (int b = 0; b < roundToInt (sr) / block; ++b)
        {
            t.run (oneBlock);
            const auto st = p.getStatus();
            lo = jmin (lo, st.macroHeard[2]);  hi = jmax (hi, st.macroHeard[2]);
            own = jmax (own, jmax (std::abs (st.macro[2] - 0.5f), std::abs (getParam (p, "macro3") - 0.5f)));
            rest = jmax (rest, jmax (std::abs (st.macroHeard[0] - 0.25f), std::abs (st.macroHeard[15] - 0.8f)));
            apart = jmax (apart, std::abs (st.dest[(size_t) dCutoff] - st.macroHeard[2] * 0.5f * destScale (dCutoff)));   // the matrix used the value as heard
        }
        m.removeRoute (route);  t.run (0.1);
        const float back = p.getStatus().macroHeard[2];
        std::cout << "      Mod 5 > Macro 3 through the MAP at 40 %: heard " << String (lo, 3) << " to " << String (hi, 3) << ", the knob stays within " << String (own, 6)
                  << " of 0.5; the matrix sum from the macro is within " << String (apart, 6) << " of the heard value's" << std::endl;
        check (route >= 0 && hi - lo > 0.6f && lo >= 0.0f && hi <= 1.0f && own < 1.0e-6f, "a MAP route onto a macro shows in the macro as heard, and the macro's own value stays put");
        check (rest < 1.0e-6f && apart < 1.0e-4f, "the other macros are untouched, and the matrix works from the macro as heard");
        check (about (back, 0.5f, 1.0e-6f) && t.finite(), "with the route removed the macro as heard is the macro as set again");
    }
}


// ---- A2: whole-synth routes and names --------------------------------------------------------------------------------------------------
// The MAP's routes from Magpipes' own sources belong to the sound (saved with presets and the project's sound, replaced by a preset
// load); controller routes and LFO A / LFO B routes belong to the project. Sixteen macro names and the mod wheel's name travel with
// the sound too, and a factory preset gets names from what its macros move.
namespace a2
{
    // the amount of the route from that source to that parameter, or NaN when there is none
    inline float routeAmount (skweepy::map::ModMap& m, const String& from, const String& to)
    {
        for (int r = 0; r < skweepy::map::maxRoutes; ++r)
        {
            const auto v = m.route (r);
            if (v.kind == skweepy::map::mod && m.source (v.source).name == from && m.paramId (v.param) == to) return v.amount;
        }
        return std::numeric_limits<float>::quiet_NaN();
    }
    inline bool hasCcRoute (skweepy::map::ModMap& m, int cc, const String& to)
    {
        for (int r = 0; r < skweepy::map::maxRoutes; ++r)
            if (const auto v = m.route (r); v.kind == skweepy::map::midi && v.cc == cc && m.paramId (v.param) == to) return true;
        return false;
    }
    inline bool near (float a, float b)   { return std::isfinite (a) && std::abs (a - b) < 1.0e-5f; }
    inline bool nearMs (float a, float b) { return std::isfinite (a) && std::abs (a - b) < 1.0e-3f; }     // a skewed knob read back in ms
    inline MemoryBlock saved (StarProcessor& p)   { MemoryBlock b;  p.getStateInformation (b);  return b; }
    inline void restore (StarProcessor& p, const MemoryBlock& b)   { p.setStateInformation (b.getData(), (int) b.getSize()); }
}

inline void routesAndNamesChecks()
{
    std::cout << "---- A2: whole-synth routes and names" << std::endl;
    using namespace a2;
    const auto temp = File::getSpecialLocation (File::tempDirectory).getChildFile ("skweepy_magpipes_a2_" + String (Time::getMillisecondCounter()));
    temp.createDirectory();
    const int mod5 = sMod1 + 4 - 1;                                  // own source i is matrix source i + 1

    {   // the forty sources
        StarProcessor p;
        auto& m = p.modMap;
        bool same = m.numOwnSources() == numSources - 1 && m.numSources() == numSources + 1 && m.source (numSources - 1).name == "LFO A";
        for (int s = 1; s < numSources && same; ++s) same = m.source (s - 1).name == String (sourceNames()[(size_t) s]);
        check (same && m.source (mod5).name == "Mod 5", "own source i of the map is matrix source i + 1, with the same name (" + String (m.numOwnSources()) + " own sources, then LFO A and LFO B)");

        // a per-note source the old list did not have: the velocity of the newest note, onto the resonance
        setParam (p, "fil_res", 0.2f);
        const int res = m.indexOf ("fil_res");
        m.addModRoute (sVelocity - 1, res, 0.5f);
        Player t (p);  t.on (48, 127);  t.run (0.2);
        const float loud = m.heardValue (res);
        t.off (48);  t.run (2.0);  t.on (50, 32);  t.run (0.2);
        const float soft = m.heardValue (res);
        std::cout << "      Velocity x 0.5 onto the resonance (knob 0.2): heard " << String (loud, 3) << " at velocity 127, " << String (soft, 3) << " at 32" << std::endl;
        check (std::abs (loud - 0.7f) < 0.01f && std::abs (soft - (0.2f + 0.5f * 32.0f / 127.0f)) < 0.01f && near (getParam (p, "fil_res"), 0.2f),
               "a new source (Velocity) feeds a whole-synth route from the newest note, a block behind, and the knob stays");
    }

    StarProcessor a;
    auto& ma = a.modMap;
    const int attack = ma.indexOf ("amp_attack");
    {   // Mod 5 -> amp_attack
        setParam (a, "amp_attack", 100.0f);
        setParam (a, "mod5_type", (float) mtLfo);  setParam (a, "mod5_rate", 4.0f);
        const int r = ma.addModRoute (mod5, attack, 0.25f);
        Player t (a);  t.on (48);
        float lo = 1.0e9f, hi = -1.0e9f, knob = 0.0f;
        for (int b = 0; b < roundToInt (sr) / block; ++b)
        {
            t.run ((double) block / sr);
            lo = jmin (lo, ma.heardValue (attack));  hi = jmax (hi, ma.heardValue (attack));
            knob = jmax (knob, std::abs (getParam (a, "amp_attack") - 100.0f));
        }
        std::cout << "      Mod 5 (an LFO) x 0.25 onto Amp Attack at 100 ms: heard " << String (lo, 1) << " to " << String (hi, 1) << " ms; the knob moved " << String (knob, 4) << " ms" << std::endl;
        check (r >= 0 && lo < 60.0f && hi > 200.0f && knob < 1.0e-3f && t.finite(), "a route Mod 5 -> amp_attack changes the heard value while the knob stays put");
    }

    const auto state = saved (a);
    {   // where it is saved: the Assign list, not the MODMAP tree
        const auto xml = AudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize());
        int assigns = 0, ownInMap = 0;
        if (xml != nullptr)
        {
            for (auto* e : xml->getChildWithTagNameIterator ("Assign"))
                if (e->getStringAttribute ("from") == "Mod 5" && e->getStringAttribute ("to") == "amp_attack" && near ((float) e->getDoubleAttribute ("amount"), 0.25f)) ++assigns;
            if (auto* mm = xml->getChildByName ("MODMAP"))
                for (auto* e : mm->getChildWithTagNameIterator ("ROUTE")) if (e->hasAttribute ("from")) ++ownInMap;
        }
        check (xml != nullptr && assigns == 1 && ownInMap == 0, "the project saves it in the sound's Assign list (from, to, amount), not in the map's own tree");
        StarProcessor b;  restore (b, state);
        check (near (routeAmount (b.modMap, "Mod 5", "amp_attack"), 0.25f) && b.modMap.numRoutes() == 1, "it survives a project save and load");
    }

    {   // a user preset
        a.setUserPresetFolder (temp);
        check (a.saveUserPreset ("A2 Route").wasOk(), "a user preset with the route saves");
        StarProcessor c;  c.setUserPresetFolder (temp);
        auto& mc = c.modMap;
        mc.addMidiRoute (20, mc.indexOf ("fil_cutoff"), 1.0f);
        mc.addModRoute (mc.numOwnSources(), mc.indexOf ("fil_res"), 0.3f);           // LFO A
        mc.addModRoute (sMod1 + 1 - 1, mc.indexOf ("o1_level"), 0.4f);              // Mod 2: the sound's, so the preset replaces it
        const bool loaded = c.loadUserPreset ("A2 Route");
        check (loaded && near (routeAmount (mc, "Mod 5", "amp_attack"), 0.25f) && nearMs (getParam (c, "amp_attack"), 100.0f),
               "it survives a user preset save and load");
        check (std::isnan (routeAmount (mc, "Mod 2", "o1_level")) && hasCcRoute (mc, 20, "fil_cutoff") && near (routeAmount (mc, "LFO A", "fil_res"), 0.3f) && mc.numRoutes() == 3,
               "loading that user preset replaces the sound's routes and keeps the controller route and the LFO A route");
    }

    {   // another preset takes it away; the controller route and the LFO A route stay
        StarProcessor b;  restore (b, state);
        auto& mb = b.modMap;
        mb.addMidiRoute (21, mb.indexOf ("fil_cutoff"), 1.0f);
        mb.addModRoute (mb.numOwnSources(), mb.indexOf ("fil_res"), -0.3f);
        b.loadFactoryPreset (3);
        check (std::isnan (routeAmount (mb, "Mod 5", "amp_attack")) && hasCcRoute (mb, 21, "fil_cutoff") && near (routeAmount (mb, "LFO A", "fil_res"), -0.3f) && mb.numRoutes() == 2,
               "loading a factory preset removes it and keeps a controller route and an LFO A route");
        const auto after = saved (b);
        StarProcessor d;  restore (d, after);
        check (hasCcRoute (d.modMap, 21, "fil_cutoff") && near (routeAmount (d.modMap, "LFO A", "fil_res"), -0.3f) && d.modMap.numRoutes() == 2,
               "and the project keeps those two through a save and load");
        mb.addModRoute (mod5, attack, 0.5f);
        b.initPatch();
        check (std::isnan (routeAmount (mb, "Mod 5", "amp_attack")) && mb.numRoutes() == 2, "Init takes the sound's routes away too");
    }

    {   // a project saved before this change: sixteen own sources, every route in the MODMAP tree, no Assign list and no names
        StarProcessor fresh;
        setParam (fresh, "amp_attack", 80.0f);
        setParam (fresh, "m01_src", (float) (sMacro1 + 1));  setParam (fresh, "m01_dst", (float) dCutoff);  setParam (fresh, "m01_amt", 0.3f);
        auto tree = fresh.apvts.copyState();
        ValueTree mm ("MODMAP");
        for (int l = 0; l < 2; ++l) { ValueTree c ("LFO");  c.setProperty ("rate", l == 0 ? 2.5 : 0.25, nullptr);  c.setProperty ("shape", 0, nullptr);  c.setProperty ("sync", 0, nullptr);  mm.appendChild (c, nullptr); }
        const auto route = [&mm] (const String& from, const String& to, double amount, int cc)
        {
            ValueTree c ("ROUTE");
            c.setProperty ("to", to, nullptr);  c.setProperty ("amount", amount, nullptr);
            if (cc >= 0) c.setProperty ("cc", cc, nullptr); else c.setProperty ("from", from, nullptr);
            mm.appendChild (c, nullptr);
        };
        route ("Mod 5", "amp_attack", 0.25, -1);  route ("Tracker 2", "fil_res", -0.4, -1);  route ({}, "fil_cutoff", 1.0, 22);  route ("LFO B", "amp_pan", 0.2, -1);
        tree.appendChild (mm, nullptr);
        auto xml = tree.createXml();
        xml->setAttribute ("presetName", "Old Project");
        MemoryBlock old;  AudioProcessor::copyXmlToBinary (*xml, old);

        StarProcessor q;  restore (q, old);
        auto& m = q.modMap;
        bool onSources = false;
        for (int r = 0; r < skweepy::map::maxRoutes; ++r)
            if (const auto v = m.route (r); v.kind == skweepy::map::mod && m.paramId (v.param) == "fil_res") onSources = v.source == sTrack1 + 1 - 1;
        std::cout << "      the old project's routes:";
        for (int r = 0; r < skweepy::map::maxRoutes; ++r)
            if (const auto v = m.route (r); v.kind != skweepy::map::none)
                std::cout << " [" << (v.kind == skweepy::map::midi ? skweepy::map::ccName (v.cc) : m.source (v.source).name + " (own " + String (v.source) + ")") << " -> " << m.paramId (v.param) << " x " << String (v.amount, 2) << "]";
        std::cout << "; LFO A " << String (m.lfoRate (0), 2) << " Hz; attack " << String (getParam (q, "amp_attack"), 4) << " ms" << std::endl;
        check (near (routeAmount (m, "Mod 5", "amp_attack"), 0.25f) && near (routeAmount (m, "Tracker 2", "fil_res"), -0.4f) && hasCcRoute (m, 22, "fil_cutoff")
                   && near (routeAmount (m, "LFO B", "amp_pan"), 0.2f) && m.numRoutes() == 4 && onSources && std::abs (m.lfoRate (0) - 2.5f) < 1.0e-6f && nearMs (getParam (q, "amp_attack"), 80.0f),
               "a project saved before this change (16 sources, routes in MODMAP) loads with its routes, on the right sources");
        check (q.getMacroName (1) == "Cutoff" && q.getMacroName (0) == "Macro 1" && q.getWheelName() == "Mod Wheel", "with no names saved, its names come from what its macros move");
        StarProcessor r2;  restore (r2, saved (q));
        check (near (routeAmount (r2.modMap, "Mod 5", "amp_attack"), 0.25f) && near (routeAmount (r2.modMap, "Tracker 2", "fil_res"), -0.4f) && r2.modMap.numRoutes() == 4,
               "saved again (now in the Assign list), its routes are all still there");
    }

    {   // names
        StarProcessor p;
        bool plain = p.getWheelName() == "Mod Wheel";
        for (int i = 0; i < numMacro; ++i) plain = plain && p.getMacroName (i) == "Macro " + String (i + 1);
        check (plain, "a new instance names its macros Macro 1 .. Macro 16 and the wheel Mod Wheel");

        const String odd = "Say \"Hi\" <b>&'x'";                                                      // 16 characters
        const int rev = p.getNamesRevision();
        p.setMacroName (0, "Wobble");  p.setMacroName (4, odd);  p.setMacroName (7, "A very long name that goes on and on");
        p.setMacroName (9, "two\nlines\tand tab");  p.setMacroName (11, "   ");  p.setWheelName ("Vibrato");
        const String longCut = String ("A very long name that goes on and on").substring (0, StarProcessor::maxNameLength).trim();
        std::cout << "      names set: [" << p.getMacroName (0) << "] [" << p.getMacroName (4) << "] [" << p.getMacroName (7) << "] [" << p.getMacroName (9) << "] ["
                  << p.getMacroName (11) << "] wheel [" << p.getWheelName() << "]" << std::endl;
        check (p.getMacroName (4) == odd && p.getMacroName (7) == longCut && p.getMacroName (7).length() <= StarProcessor::maxNameLength && p.getMacroName (9) == "two lines and ta"
                   && p.getMacroName (11) == "Macro 12" && p.getNamesRevision() > rev && p.isModified(),
               "names are one line of at most 16 characters; an empty one gives the default; setting one counts as a change");

        const auto same = [&p] (StarProcessor& o)
        {
            bool eq = o.getWheelName() == p.getWheelName();
            for (int i = 0; i < numMacro; ++i) eq = eq && o.getMacroName (i) == p.getMacroName (i);
            return eq;
        };
        StarProcessor q;  restore (q, saved (p));
        check (same (q), "the names round-trip through the project, quotes, angle brackets and the ampersand included");
        p.setUserPresetFolder (temp);
        check (p.saveUserPreset ("A2 Names").wasOk(), "a user preset with odd names saves");
        const auto file = temp.getChildFile ("A2 Names.skmp");
        const auto parsed = parseXML (file);
        const auto text = file.loadFileAsString();
        StarProcessor u;  u.setUserPresetFolder (temp);
        check (parsed != nullptr && text.contains ("&quot;Hi&quot; &lt;b&gt;&amp;") && u.loadUserPreset ("A2 Names") && same (u),
               "the preset file stays well-formed (the odd characters are escaped) and the names round-trip through it");
        u.loadFactoryPreset (0);
        check (u.getMacroName (0) == "Cutoff" && u.getMacroName (4) == "Macro 5" && u.getWheelName() != "Vibrato", "a factory preset brings its own names");
    }

    {   // every factory preset has its used macros named, and the macros nothing uses are "Macro N"
        StarProcessor p;
        const auto& bank = p.getFactoryPresets();
        int presets = 0, used = 0, named = 0, wheelUsed = 0, wheelNamed = 0;
        StringArray problems;
        std::map<String, int> counts;
        for (int k = 0; k < (int) bank.size(); ++k)
        {
            p.loadFactoryPreset (k);
            ++presets;
            std::array<bool, numMacro> feeds {};  bool wheel = false;
            for (int s = 0; s < numSlots; ++s)
            {
                const int src = roundToInt (getParam (p, pid::slot (s, "src"))), dst = roundToInt (getParam (p, pid::slot (s, "dst")));
                if (dst == dNone || std::abs (getParam (p, pid::slot (s, "amt"))) <= 0.0f) continue;
                if (src >= sMacro1 && src < sMacro1 + numMacro) feeds[(size_t) (src - sMacro1)] = true;
                if (src == sModWheel) wheel = true;
                // a macro as a row's Via lets its source through: it moves that destination too
                if (const int via = roundToInt (getParam (p, pid::slot (s, "via"))); via >= sMacro1 && via < sMacro1 + numMacro && src != sNone) feeds[(size_t) (via - sMacro1)] = true;
            }
            for (int i = 0; i < numMacro; ++i)
            {
                const auto n = p.getMacroName (i);
                const bool ok = n.isNotEmpty() && n.length() <= StarProcessor::maxNameLength && (feeds[(size_t) i] ? n != "Macro " + String (i + 1) : n == "Macro " + String (i + 1));
                if (feeds[(size_t) i]) { ++used;  if (ok) ++named;  ++counts[n]; }
                if (! ok && problems.size() < 8) problems.add (String (bank[(size_t) k].name) + " macro " + String (i + 1) + " [" + n + "]");
            }
            const auto w = p.getWheelName();
            if (wheel) { ++wheelUsed;  if (w != "Mod Wheel" && w.isNotEmpty() && w.length() <= StarProcessor::maxNameLength) ++wheelNamed; }
            else if (w != "Mod Wheel" && problems.size() < 8) problems.add (String (bank[(size_t) k].name) + " wheel [" + w + "]");
        }
        String seen;
        for (const auto& [n, c] : counts) seen << n << " " << c << ", ";
        std::cout << "      names of the used macros across the bank: " << seen.dropLastCharacters (2) << std::endl;
        if (! problems.isEmpty()) std::cout << "      problems: " << problems.joinIntoString (", ") << std::endl;
        check (presets == (int) bank.size() && used > 0 && named == used && wheelNamed == wheelUsed && problems.isEmpty(),
               "every factory preset has its used macros (" + String (used) + ") and its mod wheel named, and the unused ones are Macro N (" + String (presets) + " presets)");
    }
    temp.deleteRecursively();
}

// ---- A3: the oscillators' new switches and filter, the PM shapes, the aux amount, the noises' pitch, fine pitch and the glide button ----
namespace a3
{
    // one take: a new plug-in, a setup, then what the script plays. `clean` says it stayed finite and under full scale.
    inline AudioBuffer<float> take (const std::function<void (StarProcessor&)>& set, const std::function<void (Player&)>& play, bool* clean = nullptr)
    {
        StarProcessor p;
        if (set) set (p);
        Player t (p);
        play (t);
        if (clean != nullptr) *clean = t.finite() && t.peak() < 1.0f;
        return t.out;
    }
    inline std::function<void (Player&)> note (int n, double secs = 0.4)   { return [n, secs] (Player& t) { t.on (n);  t.run (secs); }; }
    // the average difference of two takes, sample by sample (the same measure as soundChecks' `difference`)
    inline float diff (const AudioBuffer<float>& a, const AudioBuffer<float>& b)
    {
        const int n = jmin (a.getNumSamples(), b.getNumSamples());
        double d = 0.0;
        for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) d += std::abs (a.getSample (c, i) - b.getSample (c, i));
        return n > 0 ? (float) (d / (2.0 * n)) : 0.0f;
    }
    // the brightness of a take: the centre of its spectrum in Hz (frames of 4096, half over one another, both channels)
    inline float bright (const AudioBuffer<float>& a)
    {
        constexpr int frame = 4096, hop = 2048;
        std::vector<double> strength ((size_t) frame / 2, 0.0);
        std::vector<std::complex<double>> x ((size_t) frame);
        for (int c = 0; c < 2; ++c)
            for (int start = 0; start + frame <= a.getNumSamples(); start += hop)
            {
                for (int i = 0; i < frame; ++i) x[(size_t) i] = a.getSample (c, start + i) * (0.5 - 0.5 * std::cos (MathConstants<double>::twoPi * i / frame));
                refFft (x);
                for (int k = 1; k < frame / 2; ++k) strength[(size_t) k] += std::abs (x[(size_t) k]);
            }
        double sum = 0.0, weighted = 0.0;
        for (int k = 1; k < frame / 2; ++k) { sum += strength[(size_t) k];  weighted += strength[(size_t) k] * (k * sr / frame); }
        return sum > 0.0 ? (float) (weighted / sum) : 0.0f;
    }
    // the threshold soundChecks' `report` uses: an average difference above this is a change you hear
    inline constexpr float heard = 0.005f;
}

inline void oscPmNoiseChecks()
{
    std::cout << "---- A3: oscillators, phase modulation, noise and pitch" << std::endl;
    using namespace a3;
    using Set = std::function<void (StarProcessor&)>;
    const auto both = [] (Set a, Set b) -> Set { return [a, b] (StarProcessor& p) { if (a) a (p);  if (b) b (p); }; };
    const auto setTo = [] (const String& id, float v) -> Set { return [id, v] (StarProcessor& p) { setParam (p, id, v); }; };

    {   // the new parameters come after every older one, with defaults that leave a sound as it was
        StarProcessor p;
        StringArray ids;
        for (auto* prm : p.getParameters()) if (auto* w = dynamic_cast<AudioProcessorParameterWithID*> (prm)) ids.add (w->paramID);
        StringArray added;
        for (int k = 0; k < numWt; ++k) for (auto* w : { "interp", "filter", "strong" }) added.add (pid::osc (k, w));
        for (int k = 0; k < numPm; ++k) added.add (pid::pm (k, "shape"));
        added.add ("aux_level");
        for (int k = 0; k < numNoise; ++k) { added.add (pid::noise (k, "pitch"));  added.add (pid::noise (k, "track")); }
        added.add ("pitchfine");  added.add ("glideon");
        const int last = ids.indexOf ("lipvib");
        bool after = last >= 0;
        for (const auto& id : added) after = after && ids.indexOf (id) > last;
        bool defaults = true;
        for (int k = 0; k < numWt; ++k)
            defaults = defaults && getParam (p, pid::osc (k, "interp")) > 0.5f && std::abs (getParam (p, pid::osc (k, "filter"))) < 1.0e-9f && getParam (p, pid::osc (k, "strong")) < 0.5f;
        for (int k = 0; k < numPm; ++k) defaults = defaults && (int) getParam (p, pid::pm (k, "shape")) == pmSine;
        for (int k = 0; k < numNoise; ++k) defaults = defaults && std::abs (getParam (p, pid::noise (k, "pitch"))) < 1.0e-9f && getParam (p, pid::noise (k, "track")) < 0.5f;
        defaults = defaults && std::abs (getParam (p, "aux_level") - 1.0f) < 1.0e-9f && std::abs (getParam (p, "pitchfine")) < 1.0e-9f && getParam (p, "glideon") > 0.5f;
        check (after && added.size() == 33, "the 33 new parameters come after every older one");
        check (defaults, "and start where an older sound is unchanged: frames blended, no oscillator filter, Strong off, sine PM, aux at 100 %, noise pitch 0, fine 0, glide on");
    }

    // each oscillator alone (the first one off), with a table and place chosen for the control being checked
    const auto alone = [] (int k, int table, float pos) -> Set
    {
        return [k, table, pos] (StarProcessor& p)
        {
            setParam (p, pid::osc (0, "on"), 0.0f);  setParam (p, pid::osc (k, "on"), 1.0f);
            setParam (p, pid::osc (k, "table"), (float) table);  setParam (p, pid::osc (k, "pos"), pos);
        };
    };
    // the same control on all eight oscillators: every one must change the note by more than `heard`; `extra` may ask more of the pair
    const auto everyOsc = [&] (const String& what, std::function<Set (int)> base, std::function<Set (int)> changed,
                               std::function<bool (const AudioBuffer<float>&, const AudioBuffer<float>&)> extra = nullptr)
    {
        StringArray bad;
        float least = 1.0e9f;
        for (int k = 0; k < numWt; ++k)
        {
            bool c1 = true, c2 = true;
            const auto a = take (base (k), note (48), &c1);
            const auto b = take (both (base (k), changed (k)), note (48), &c2);
            const float d = diff (a, b);
            least = jmin (least, d);
            if (! (d > heard && c1 && c2 && (extra == nullptr || extra (a, b)))) bad.add ("osc " + String (k + 1) + " (" + String (d, 4) + ")");
        }
        check (bad.isEmpty(), what + " (smallest difference " + String (least, 4) + ")" + (bad.isEmpty() ? String() : ": " + bad.joinIntoString (", ")));
    };

    {   // Blend Frames off: the nearest frame. Between the last two frames of Stairs (four steps, then three) that is a different wave.
        const int stairs = Tables::indexOf ("Stairs");
        const auto& t = Tables::get().table (stairs);
        const float between = ((float) t.numFrames - 1.5f) / (float) (t.numFrames - 1);
        everyOsc ("Blend Frames off reads the nearest frame, on every oscillator", [=] (int k) { return alone (k, stairs, between); },
                  [&] (int k) { return setTo (pid::osc (k, "interp"), 0.0f); });
    }
    {   // the oscillator's own filter: to the left it dulls, to the right it thins
        const auto saw = [&] (int k) { return alone (k, 0, 0.66f); };
        everyOsc ("an oscillator's filter to the left dulls it, on every oscillator", saw, [&] (int k) { return setTo (pid::osc (k, "filter"), -0.8f); },
                  [] (const AudioBuffer<float>& a, const AudioBuffer<float>& b) { return bright (b) < 0.8f * bright (a); });
        everyOsc ("an oscillator's filter to the right thins it, on every oscillator", saw, [&] (int k) { return setTo (pid::osc (k, "filter"), 0.8f); },
                  [] (const AudioBuffer<float>& a, const AudioBuffer<float>& b) { return bright (b) > 1.2f * bright (a); });
        const auto a = take (saw (0), note (48)), dull = take (both (saw (0), setTo ("o1_filter", -0.8f)), note (48)), thin = take (both (saw (0), setTo ("o1_filter", 0.8f)), note (48));
        std::cout << "      oscillator 1's filter: brightness " << String (bright (dull), 0) << " Hz at -80 %, " << String (bright (a), 0) << " Hz in the middle, "
                  << String (bright (thin), 0) << " Hz at +80 %" << std::endl;
    }
    {   // Strong: the mode's first control reaches twice as far
        everyOsc ("Strong doubles the reach of the mode's first control (Bend at 50 %), on every oscillator",
                  [&] (int k) { return both (alone (k, 0, 0.3f), [k] (StarProcessor& p) { setParam (p, pid::osc (k, "mode"), (float) omBend);  setParam (p, pid::osc (k, "a"), 0.5f); }); },
                  [&] (int k) { return setTo (pid::osc (k, "strong"), 1.0f); });
        StringArray bad;
        for (int m = 0; m < numOscModes; ++m)
        {
            bool clean = true;
            StarProcessor p;
            setParam (p, "o1_mode", (float) m);  setParam (p, "o1_a", 1.0f);  setParam (p, "o1_b", 0.6f);  setParam (p, "o1_strong", 1.0f);
            float pk = 0.0f;
            const float r = noteRms (p, 36, 0.5, &pk, &clean);
            if (! clean || r < 0.02f || pk > 1.0f) bad.add (String (oscModeNames()[(size_t) m]) + " (rms " + String (r, 3) + ", peak " + String (pk, 2) + ")");
        }
        check (bad.isEmpty(), "every oscillator mode with Strong on and its first control at full sounds, cleanly" + (bad.isEmpty() ? String() : ": " + bad.joinIntoString ("; ")));
    }

    const auto report = [] (const String& what, float d, bool ok = true) { check (d > heard && ok, what + " (difference " + String (d, 4) + ")"); };
    const auto same = [] (const String& what, float d, float most) { check (d <= most, what + " (difference " + String (d, 9) + ")"); };

    {   // the phase-modulation shapes
        bool c1 = true, c2 = true;
        report ("a triangle from PM 1 pushes the phase differently from a sine",
                diff (take (setTo ("o1_pm1", 0.7f), note (48), &c1), take (both (setTo ("o1_pm1", 0.7f), setTo ("pm1_shape", (float) pmTriangle)), note (48), &c2)), c1 && c2);
        report ("and from PM 2",
                diff (take (setTo ("o1_pm2", 0.7f), note (48), &c1), take (both (setTo ("o1_pm2", 0.7f), setTo ("pm2_shape", (float) pmTriangle)), note (48), &c2)), c1 && c2);
    }
    {   // the overall aux amount
        const Set aux = [] (StarProcessor& p) { setParam (p, "o2_on", 1.0f);  setParam (p, "o2_semi", 7.0f);  setParam (p, "o1_aux", 0.6f);  setParam (p, "o1_auxsrc", 1.0f); };
        bool c1 = true, c2 = true;
        report ("Aux Level at 30 % pulls back the aux push", diff (take (aux, note (48), &c1), take (both (aux, setTo ("aux_level", 0.3f)), note (48), &c2)), c1 && c2);
        same ("Aux Level at 0 is the same as no aux depth at all",
              diff (take (both (aux, setTo ("aux_level", 0.0f)), note (48)), take (both (aux, setTo ("o1_aux", 0.0f)), note (48))), 0.0f);
    }
    {   // the noises' pitch
        const auto noise = [] (int k, int type) -> Set
        {
            return [k, type] (StarProcessor& p) { setParam (p, "o1_on", 0.0f);  setParam (p, pid::noise (k, "on"), 1.0f);  setParam (p, pid::noise (k, "type"), (float) type);
                                                  setParam (p, pid::noise (k, "level"), 0.7f);  setParam (p, "fil_on", 0.0f); };      // no filter: the noise's own brightness
        };
        for (int k = 0; k < numNoise; ++k)
        {
            bool c1 = true, c2 = true, c3 = true;
            const String n = "noise " + String (k + 1);
            const auto plain = take (noise (k, ntWhite), note (48), &c1), down = take (both (noise (k, ntWhite), setTo (pid::noise (k, "pitch"), -24.0f)), note (48), &c2);
            const auto pink = take (noise (k, ntPink), note (48)), up = take (both (noise (k, ntPink), setTo (pid::noise (k, "pitch"), 12.0f)), note (48), &c3);
            std::cout << "      " << n << ": white " << String (bright (plain), 0) << " Hz, two octaves down " << String (bright (down), 0)
                      << " Hz; pink " << String (bright (pink), 0) << " Hz, an octave up " << String (bright (up), 0) << " Hz" << std::endl;
            report (n + "'s pitch two octaves down makes it duller", diff (plain, down), c1 && c2 && bright (down) < 0.6f * bright (plain));
            report (n + "'s pitch an octave up makes it brighter", diff (pink, up), c3 && bright (up) > 1.2f * bright (pink));
            bool c4 = true;
            report (n + "'s pitch follows the keys (C6)", diff (take (noise (k, ntPink), note (84)), take (both (noise (k, ntPink), setTo (pid::noise (k, "track"), 1.0f)), note (84), &c4)), c4);
            same ("and at C3 (60) following the keys changes nothing",
                  diff (take (noise (k, ntPink), note (60)), take (both (noise (k, ntPink), setTo (pid::noise (k, "track"), 1.0f)), note (60))), 0.0f);
        }
    }
    {   // fine pitch
        bool c1 = true, c2 = true;
        report ("Pitch Fine at +50 cents moves the note", diff (take (nullptr, note (48), &c1), take (setTo ("pitchfine", 50.0f), note (48), &c2)), c1 && c2);
        same ("Pitch Fine at +100 cents is the same as Pitch at +1 semitone",
              diff (take (setTo ("pitchfine", 100.0f), note (48)), take (setTo ("pitch", 1.0f), note (48))), 1.0e-6f);
    }
    {   // the glide button
        const Set mono = [] (StarProcessor& p) { setParam (p, "vmode", 1.0f);  setParam (p, "glide", 200.0f); };
        const auto legato = [] (Player& t) { t.on (48);  t.run (0.2);  t.on (60);  t.run (0.4); };
        bool c1 = true, c2 = true;
        report ("Glide On off stops the glide", diff (take (mono, legato, &c1), take (both (mono, setTo ("glideon", 0.0f)), legato, &c2)), c1 && c2);
        same ("and is the same as a glide time of 0",
              diff (take (both (mono, setTo ("glideon", 0.0f)), legato), take (both (mono, setTo ("glide", 0.0f)), legato)), 0.0f);
    }

    {   // the matrix: the new destinations come after every older one, so a saved row keeps its meaning
        const auto& n = destNames();
        bool names = (int) n.size() == numDests && dAuxLevel == 137 && numDests == 141 && dFilFm == 126 && n[(size_t) dFilFm] == "Filter FM" && dUniPos == 125 && dOscMore0 == 65
                     && dCutoff == 39 && n[(size_t) dCutoff] == "Filter Cutoff" && n[(size_t) dNoise1Pitch] == "Noise 1 Pitch" && n[(size_t) dNoise2Pitch] == "Noise 2 Pitch"
                     && n[(size_t) dAuxLevel] == "Aux Level" && dOscFilter0 == dFilFm + 1;
        for (int k = 0; k < numWt; ++k) names = names && n[(size_t) (dOscFilter0 + k)] == "Osc " + std::to_string (k + 1) + " Filter";
        check (names, "the matrix destinations Osc 1-8 Filter, Noise 1-2 Pitch and Aux Level come after every older one (older rows keep their numbers)");

        // a row from a macro at full does what the control does
        const auto row = [] (int dst, float amount) -> Set
        {
            return [dst, amount] (StarProcessor& p) { setParam (p, pid::macro (0), 1.0f);  setParam (p, "m01_src", (float) sMacro1);  setParam (p, "m01_dst", (float) dst);
                                                      setParam (p, "m01_amt", amount); };
        };
        StringArray bad;
        const auto viaRow = [&] (const String& what, Set base, Set control, int dst, float amount)
        {
            const auto plain = take (base, note (48)), byControl = take (both (base, control), note (48)), byRow = take (both (base, row (dst, amount)), note (48));
            const float moved = diff (plain, byRow), apart = diff (byControl, byRow);
            if (! (moved > heard && apart < 1.0e-4f)) bad.add (what + " (moved " + String (moved, 4) + ", against the control " + String (apart, 6) + ")");
        };
        for (int k = 0; k < numWt; ++k)
            viaRow ("Osc " + String (k + 1) + " Filter", alone (k, 0, 0.66f), setTo (pid::osc (k, "filter"), -0.8f), dOscFilter0 + k, -0.8f);
        for (int k = 0; k < numNoise; ++k)
            viaRow ("Noise " + String (k + 1) + " Pitch",
                    [k] (StarProcessor& p) { setParam (p, "o1_on", 0.0f);  setParam (p, pid::noise (k, "on"), 1.0f);  setParam (p, pid::noise (k, "type"), (float) ntPink);  setParam (p, pid::noise (k, "level"), 0.7f); },
                    setTo (pid::noise (k, "pitch"), 12.0f), k == 0 ? dNoise1Pitch : dNoise2Pitch, 0.5f);
        viaRow ("Aux Level", [] (StarProcessor& p) { setParam (p, "o2_on", 1.0f);  setParam (p, "o2_semi", 7.0f);  setParam (p, "o1_aux", 0.6f);  setParam (p, "o1_auxsrc", 1.0f); },
                setTo ("aux_level", 0.3f), dAuxLevel, -0.7f);
        check (bad.isEmpty(), "a matrix row to each new destination moves the sound just as its control does (11 destinations)" + (bad.isEmpty() ? String() : ": " + bad.joinIntoString ("; ")));
    }
}

// ---- A4: the envelopes: level, delay, peak, attack shape, second hold, trigger, reset, note off, and one envelope for all notes ----
namespace a4
{
    // an engine on its own, played one control period (8 output samples) at a time, with one source read after each
    struct Rig
    {
        static constexpr int step = 8;
        std::unique_ptr<Engine> e = std::make_unique<Engine>();
        Rig()                                    { e->prepare (sr); }
        Params& p()                              { return e->params; }
        // run for `secs` and keep source `s` after every control period: of voice slot `voice`, or (-1) of the newest voice, as the screen sees it
        std::vector<float> run (double secs, int s, int voice = -1)
        {
            std::vector<float> out;
            float l[step], r[step];
            const int n = roundToInt (secs * sr / step);
            for (int i = 0; i < n; ++i) { e->render (l, r, step);  out.push_back (voice < 0 ? e->sourceNow (s) : e->voiceSourceNow (voice, s)); }
            return out;
        }
    };
    inline constexpr double periodMs = 1000.0 * Rig::step / sr;
    inline bool exact (float a, float b)               { return std::abs (a - b) <= 0.0f; }   // the very same number
    inline float most (const std::vector<float>& v)   { float m = -1.0e9f;  for (auto x : v) m = jmax (m, x);  return m; }
    inline float least (const std::vector<float>& v)  { float m = 1.0e9f;  for (auto x : v) m = jmin (m, x);  return m; }
    // the first control period at which the trace falls under `x` (-1: never)
    inline int firstUnder (const std::vector<float>& v, float x)   { for (size_t i = 0; i < v.size(); ++i) if (v[i] < x) return (int) i;  return -1; }
    inline void env (ModParams& m, float a, float d, float sus, float r, float curve = 0.0f)
    {
        m.type = mtEnv;  m.delay = 0.0f;  m.attack = a;  m.hold = 0.0f;  m.decay = d;  m.sustain = sus;  m.release = r;  m.curve = curve;  m.velocity = 0.0f;
    }
    // the first and last sample of a take louder than `x`, in ms (-1: none)
    inline double firstLoud (const AudioBuffer<float>& a, float x)
    {
        for (int i = 0; i < a.getNumSamples(); ++i) if (std::abs (a.getSample (0, i)) > x || std::abs (a.getSample (1, i)) > x) return 1000.0 * i / sr;
        return -1.0;
    }
    inline double lastLoud (const AudioBuffer<float>& a, float x)
    {
        for (int i = a.getNumSamples() - 1; i >= 0; --i) if (std::abs (a.getSample (0, i)) > x || std::abs (a.getSample (1, i)) > x) return 1000.0 * i / sr;
        return -1.0;
    }
}

inline void envelopeChecks()
{
    std::cout << "---- A4: envelopes" << std::endl;
    using namespace a3;
    using namespace a4;
    using Set = std::function<void (StarProcessor&)>;
    const auto setTo = [] (const String& id, float v) -> Set { return [id, v] (StarProcessor& p) { setParam (p, id, v); }; };
    const auto both = [] (Set a, Set b) -> Set { return [a, b] (StarProcessor& p) { if (a) a (p);  if (b) b (p); }; };

    {   // the new parameters come after every older one, with defaults that leave a sound as it was, and each reaches its place in the engine
        StarProcessor p;
        StringArray ids;
        for (auto* prm : p.getParameters()) if (auto* w = dynamic_cast<AudioProcessorParameterWithID*> (prm)) ids.add (w->paramID);
        StringArray added { "amp_level", "amp_delay", "amp_peak", "amp_ashape", "amp_hold2" };
        for (int k = 0; k < numMod; ++k) for (auto* w : { "peak", "ashape", "hold2", "level", "trig", "reset", "noteoff" }) added.add (pid::mod (k, w));
        const int last = ids.indexOf ("glideon");
        bool after = last >= 0;
        for (const auto& id : added) after = after && ids.indexOf (id) > last;
        check (after && added.size() == 61, "the 61 new envelope parameters come after every older one");

        Params q;
        Binding (p.apvts).read (q);
        const Params plain;
        bool defaults = exact (q.amp.level, 1.0f) && exact (q.amp.delay, 0.0f) && exact (q.amp.peak, 1.0f) && exact (q.amp.ashape, 0.0f) && exact (q.amp.hold2, 0.0f);
        for (const auto& m : q.mod) defaults = defaults && exact (m.peak, 1.0f) && exact (m.ashape, 0.0f) && exact (m.hold2, 0.0f) && exact (m.level, 1.0f) && m.trig == mtrGate && m.reset && ! m.noteOff;
        defaults = defaults && exact (plain.amp.level, 1.0f) && exact (plain.amp.peak, 1.0f) && exact (plain.mod[0].level, 1.0f) && plain.mod[0].reset;
        check (defaults, "and start where an older sound is unchanged: level and peak 100 %, no delay, attack shape 0, no second hold, Gate, Reset on, Note Off off");

        setParam (p, "amp_level", 0.3f);  setParam (p, "amp_delay", 120.0f);  setParam (p, "amp_peak", 0.4f);  setParam (p, "amp_ashape", -0.5f);  setParam (p, "amp_hold2", 250.0f);
        for (int k = 0; k < numMod; ++k)
        {
            setParam (p, pid::mod (k, "peak"), 0.1f * (float) k);  setParam (p, pid::mod (k, "ashape"), 0.6f - 0.1f * (float) k);  setParam (p, pid::mod (k, "hold2"), 100.0f + 10.0f * (float) k);
            setParam (p, pid::mod (k, "level"), 0.9f - 0.1f * (float) k);  setParam (p, pid::mod (k, "trig"), (float) (k % numModTrigs));
            setParam (p, pid::mod (k, "reset"), (float) (k & 1));  setParam (p, pid::mod (k, "noteoff"), (float) ((k >> 1) & 1));
        }
        Binding (p.apvts).read (q);
        const auto close = [] (float a, float b) { return std::abs (a - b) < 1.0e-3f * jmax (1.0f, std::abs (b)); };
        bool reach = close (q.amp.level, 0.3f) && close (q.amp.delay, 120.0f) && close (q.amp.peak, 0.4f) && close (q.amp.ashape, -0.5f) && close (q.amp.hold2, 250.0f);
        for (int k = 0; k < numMod; ++k)
        {
            const auto& m = q.mod[(size_t) k];
            reach = reach && close (m.peak, 0.1f * (float) k) && close (m.ashape, 0.6f - 0.1f * (float) k) && close (m.hold2, 100.0f + 10.0f * (float) k)
                    && close (m.level, 0.9f - 0.1f * (float) k) && m.trig == k % numModTrigs && m.reset == ((k & 1) != 0) && m.noteOff == (((k >> 1) & 1) != 0);
        }
        check (reach, "each new parameter reaches its own place in the engine (amp and all eight modulators)");
    }

    {   // Peak: where the attack ends
        float top[2], ampTop[2];
        for (int i = 0; i < 2; ++i)
        {
            Rig r;
            env (r.p().mod[0], 5.0f, 100.0f, 0.0f, 100.0f, 0.5f);  r.p().mod[0].peak = i == 0 ? 1.0f : 0.5f;
            r.p().amp.sustain = 0.2f;  r.p().amp.peak = i == 0 ? 1.0f : 0.5f;
            r.e->noteOn (48, 0.8f);
            top[i] = most (r.run (0.4, sMod1));
            Rig r2;
            r2.p().amp.sustain = 0.2f;  r2.p().amp.peak = i == 0 ? 1.0f : 0.5f;
            r2.e->noteOn (48, 0.8f);
            ampTop[i] = most (r2.run (0.4, sAmpEnv));
        }
        check (std::abs (top[1] - 0.5f * top[0]) < 0.005f && top[0] > 0.99f, "Peak at 50 % halves a modulation envelope's highest value (" + String (top[0], 3) + " to " + String (top[1], 3) + ")");
        check (std::abs (ampTop[1] - 0.5f * ampTop[0]) < 0.005f && ampTop[0] > 0.99f, "and the amp envelope's (" + String (ampTop[0], 3) + " to " + String (ampTop[1], 3) + ")");
        bool c1 = true, c2 = true;
        const Set pluck = setTo ("amp_sustain", 0.0f);
        const auto full = take (pluck, note (48), &c1), half = take (both (pluck, setTo ("amp_peak", 0.5f)), note (48), &c2);
        const float ratio = half.getMagnitude (0, half.getNumSamples()) / jmax (1.0e-9f, full.getMagnitude (0, full.getNumSamples()));
        check (c1 && c2 && std::abs (ratio - 0.5f) < 0.01f, "Amp Peak at 50 % with no sustain halves a played note's peak (x " + String (ratio, 3) + ")");
    }

    {   // Level: scales what the modulator gives, an envelope's and an LFO's; Amp Level scales the loudness
        float top[2], swing[2];
        for (int i = 0; i < 2; ++i)
        {
            Rig r;
            env (r.p().mod[0], 5.0f, 100.0f, 0.3f, 100.0f, 0.5f);  r.p().mod[0].level = i == 0 ? 1.0f : 0.5f;
            r.p().mod[1].type = mtLfo;  r.p().mod[1].rate = 8.0f;  r.p().mod[1].level = i == 0 ? 1.0f : 0.5f;
            r.e->noteOn (48, 0.8f);
            top[i] = most (r.run (0.4, sMod1));
            Rig r2;
            r2.p().mod[1].type = mtLfo;  r2.p().mod[1].rate = 8.0f;  r2.p().mod[1].level = i == 0 ? 1.0f : 0.5f;
            r2.e->noteOn (48, 0.8f);
            const auto lfo = r2.run (0.4, sMod1 + 1);
            swing[i] = most (lfo) - least (lfo);
        }
        check (std::abs (top[1] - 0.5f * top[0]) < 1.0e-4f && std::abs (swing[1] - 0.5f * swing[0]) < 1.0e-3f && swing[0] > 1.9f,
               "Level at 50 % halves an envelope (" + String (top[0], 3) + " to " + String (top[1], 3) + ") and an LFO's swing (" + String (swing[0], 3) + " to " + String (swing[1], 3) + ")");
        bool c1 = true, c2 = true;
        const auto full = take (nullptr, note (48), &c1), half = take (setTo ("amp_level", 0.5f), note (48), &c2);
        const float ratio = half.getRMSLevel (0, 0, half.getNumSamples()) / jmax (1.0e-9f, full.getRMSLevel (0, 0, full.getNumSamples()));
        check (c1 && c2 && std::abs (ratio - 0.5f) < 0.01f, "Amp Level at 50 % halves a played note (x " + String (ratio, 3) + ")");
    }

    {   // Attack Shape: changes the attack and leaves the decay alone
        std::vector<float> t[2];
        for (int i = 0; i < 2; ++i)
        {
            Rig r;
            env (r.p().mod[0], 100.0f, 200.0f, 0.2f, 100.0f, 0.3f);  r.p().mod[0].ashape = i == 0 ? 0.0f : 0.6f;
            r.e->noteOn (48, 0.8f);
            t[i] = r.run (0.3, sMod1);
        }
        const int mid = roundToInt (50.0 / periodMs), decay = roundToInt (150.0 / periodMs);
        const float apart = std::abs (t[0][(size_t) mid] - t[1][(size_t) mid]), later = std::abs (t[0][(size_t) decay] - t[1][(size_t) decay]);
        check (apart > 0.05f && later < 1.0e-5f, "Attack Shape bends the attack (halfway: " + String (t[0][(size_t) mid], 3) + " against " + String (t[1][(size_t) mid], 3)
                                                 + ") and leaves the decay as it was (difference " + String (later, 6) + ")");
    }

    {   // Hold 2: after the key is let go the envelope goes on this long, then releases
        const auto letGo = [] (bool amp, float hold2) -> double
        {
            Rig r;
            env (r.p().mod[0], 1.0f, 20.0f, 0.6f, 50.0f);  r.p().mod[0].hold2 = amp ? 0.0f : hold2;
            r.p().amp.attack = 1.0f;  r.p().amp.decay = 20.0f;  r.p().amp.sustain = 0.6f;  r.p().amp.release = amp ? 50.0f : 2000.0f;  r.p().amp.hold2 = amp ? hold2 : 0.0f;
            r.e->noteOn (48, 0.8f);
            r.run (0.2, sMod1);
            r.e->noteOff (48);
            const int i = firstUnder (r.run (0.8, amp ? sAmpEnv : sMod1, 0), 0.55f);
            return i < 0 ? -1.0 : i * periodMs;
        };
        const double m0 = letGo (false, 0.0f), m1 = letGo (false, 200.0f), a0 = letGo (true, 0.0f), a1 = letGo (true, 300.0f);
        check (m0 >= 0.0 && std::abs ((m1 - m0) - 200.0) < 1.0, "Hold 2 at 200 ms holds a modulation envelope 200 ms longer after the key is let go (" + String (m1 - m0, 1) + " ms)");
        check (a0 >= 0.0 && std::abs ((a1 - a0) - 300.0) < 1.0, "and Amp Hold 2 at 300 ms the amp envelope (" + String (a1 - a0, 1) + " ms)");
        const auto play = [] (Player& t) { t.on (48);  t.run (0.3);  t.off (48);  t.run (1.0); };
        bool c1 = true, c2 = true;
        const double end0 = lastLoud (take (nullptr, play, &c1), 1.0e-3f), end1 = lastLoud (take (setTo ("amp_hold2", 300.0f), play, &c2), 1.0e-3f);
        check (c1 && c2 && end0 > 0.0 && std::abs ((end1 - end0) - 300.0) < 15.0, "a played note with Amp Hold 2 at 300 ms ends 300 ms later (" + String (end1 - end0, 1) + " ms)");
    }

    {   // the trigger: one shot lets go by itself; Loop is the older Loop switch
        float held[2], gone[2];
        for (int i = 0; i < 2; ++i)
        {
            Rig r;
            env (r.p().mod[0], 1.0f, 50.0f, 0.5f, 50.0f);  r.p().mod[0].hold2 = 100.0f;  r.p().mod[0].trig = i == 0 ? mtrGate : mtrOneShot;
            r.p().amp.sustain = 0.8f;
            r.e->noteOn (48, 0.8f);
            const auto t = r.run (0.6, sMod1);
            held[i] = t[(size_t) roundToInt (120.0 / periodMs)];
            gone[i] = t[(size_t) roundToInt (400.0 / periodMs)];
        }
        check (std::abs (held[1] - 0.5f) < 1.0e-4f && exact (gone[1], 0.0f) && std::abs (gone[0] - 0.5f) < 1.0e-4f,
               "One Shot holds at the sustain for its second hold, then lets go with the key still down (Gate stays at " + String (gone[0], 2) + ")");
        const Set routed = [] (StarProcessor& p)
        {
            setParam (p, "mod1_attack", 40.0f);  setParam (p, "mod1_decay", 60.0f);  setParam (p, "mod1_sustain", 0.2f);
            setParam (p, "m01_src", (float) sMod1);  setParam (p, "m01_dst", (float) dCutoff);  setParam (p, "m01_amt", 0.5f);  setParam (p, "fil_cutoff", 400.0f);
        };
        bool c1 = true, c2 = true;
        const auto gate = take (routed, note (48, 0.6)), oldLoop = take (both (routed, setTo ("mod1_loop", 1.0f)), note (48, 0.6), &c1),
                   newLoop = take (both (routed, setTo ("mod1_trig", (float) mtrLoop)), note (48, 0.6), &c2);
        check (c1 && c2 && diff (gate, newLoop) > heard && exact (diff (oldLoop, newLoop), 0.0f),
               "Trigger Loop loops (difference " + String (diff (gate, newLoop), 4) + ") just as the older Loop switch does (difference " + String (diff (oldLoop, newLoop), 6) + ")");
    }

    {   // Note Off: the envelope gives zero until the key is let go
        Rig r;
        env (r.p().mod[0], 10.0f, 100.0f, 0.0f, 100.0f);  r.p().mod[0].noteOff = true;
        r.p().amp.release = 2000.0f;
        r.e->noteOn (48, 0.8f);
        const auto down = r.run (0.3, sMod1);
        r.e->noteOff (48);
        const auto up = r.run (0.3, sMod1);
        check (exact (most (down), 0.0f) && exact (least (down), 0.0f) && most (up) > 0.99f && up.back() < 0.01f,
               "Note Off gives zero while the key is down (highest " + String (most (down), 3) + "), then runs once when it is let go (highest " + String (most (up), 3) + ")");
        Rig q;                                                         // a second note restarts the wait
        env (q.p().mod[0], 10.0f, 100.0f, 0.0f, 100.0f);  q.p().mod[0].noteOff = true;  q.p().voiceMode = 1;  q.p().amp.release = 2000.0f;
        q.e->noteOn (48, 0.8f);  q.run (0.1, sMod1);  q.e->noteOff (48);  q.run (0.02, sMod1);
        q.e->noteOn (50, 0.8f);
        const auto again = q.run (0.2, sMod1);
        check (exact (most (again), 0.0f), "and a new note waits at zero again (highest " + String (most (again), 3) + ")");
    }

    {   // Reset off: a new note carries on from where the envelope is
        float before[2], after[2];
        for (int i = 0; i < 2; ++i)
        {
            Rig r;
            r.p().voiceMode = 1;                                       // one voice: the second note starts it again
            env (r.p().mod[0], 200.0f, 100.0f, 1.0f, 100.0f);  r.p().mod[0].reset = i == 0;
            r.e->noteOn (48, 0.8f);
            before[i] = r.run (0.1, sMod1).back();
            r.e->noteOn (50, 0.8f);
            after[i] = r.run (2.0 * periodMs / 1000.0, sMod1).back();
        }
        check (before[0] > 0.3f && after[0] < 0.01f, "Reset on starts a new note's envelope from zero (" + String (before[0], 3) + " to " + String (after[0], 3) + ")");
        check (before[1] > 0.3f && std::abs (after[1] - before[1]) < 0.01f, "Reset off carries on from the current level (" + String (before[1], 3) + " to " + String (after[1], 3) + ")");
    }

    {   // one envelope for all notes (Shared By All Notes on an envelope)
        const auto twoNotes = [] (bool shared, float& gap, float& stillHeld, float& afterAll, float& otherVoice)
        {
            // two notes 150 ms apart; the engine is deterministic, so the same stretch is played twice to read each voice
            const auto begin = [shared] (Rig& r)
            {
                env (r.p().mod[0], 300.0f, 100.0f, 1.0f, 100.0f);  r.p().mod[0].global = shared;
                r.p().amp.release = 2000.0f;
                r.e->noteOn (48, 0.8f);  r.run (0.15, sMod1);
                r.e->noteOn (55, 0.8f);  r.run (2.0 * periodMs / 1000.0, sMod1);
            };
            Rig r, r2;
            begin (r);  begin (r2);
            const auto a = r.run (0.2, sMod1, 0), b = r2.run (0.2, sMod1, 1);
            gap = 0.0f;
            for (size_t i = 0; i < a.size() && i < b.size(); ++i) gap = jmax (gap, std::abs (a[i] - b[i]));
            r.run (0.4, sMod1);
            r.e->noteOff (48);
            stillHeld = r.run (0.2, sMod1, 1).back();
            r.e->noteOff (55);
            afterAll = r.run (0.3, sMod1, 1).back();
            otherVoice = r.e->voiceSourceNow (0, sAmpEnv);            // the voices still sound (a long amp release)
        };
        float gap = 0.0f, held = 0.0f, afterAll = 0.0f, sounding = 0.0f, ownGap = 0.0f, h2 = 0.0f, a2 = 0.0f, s2 = 0.0f;
        twoNotes (true, gap, held, afterAll, sounding);
        twoNotes (false, ownGap, h2, a2, s2);
        check (gap < 1.0e-6f && ownGap > 0.2f, "a shared envelope gives two notes the same value (largest gap " + String (gap, 6) + "; each note's own: " + String (ownGap, 3) + ")");
        check (std::abs (held - 1.0f) < 1.0e-4f && afterAll < 0.01f && sounding > 0.01f,
               "it holds while any key is down (" + String (held, 3) + ") and lets go once all are up (" + String (afterAll, 3) + "), while the notes still sound");
    }
}

namespace a5
{
    // an LFO of the kind given, alone in a Rig: free, bipolar, starting at its phase with each note
    inline void lfo (ModParams& m, int type, float hz, float phase = 0.0f)
    {
        m = ModParams();
        m.type = type;  m.rate = hz;  m.sync = 0;  m.phase = phase;  m.retrig = true;  m.bipolar = true;
    }
    // play one note and keep modulator 1's value after every control period
    inline std::vector<float> trace (const std::function<void (ModParams&)>& setUp, double secs)
    {
        a4::Rig r;
        setUp (r.p().mod[0]);
        r.p().amp.sustain = 1.0f;
        r.e->noteOn (48, 0.8f);
        return r.run (secs, sMod1);
    }
    inline std::vector<float> part (const std::vector<float>& v, double fromMs, double toMs)
    {
        const size_t a = (size_t) jlimit (0, (int) v.size(), roundToInt (fromMs / a4::periodMs)), b = (size_t) jlimit (0, (int) v.size(), roundToInt (toMs / a4::periodMs));
        return std::vector<float> (v.begin() + (long) a, v.begin() + (long) jmax (a, b));
    }
    inline float swing (const std::vector<float>& v)        { return v.empty() ? 0.0f : a4::most (v) - a4::least (v); }
    inline float biggest (const std::vector<float>& v)      { float m = 0.0f;  for (auto x : v) m = jmax (m, std::abs (x));  return m; }
    inline float zeroShare (const std::vector<float>& v)    { int n = 0;  for (auto x : v) n += std::abs (x) < 1.0e-6f ? 1 : 0;  return v.empty() ? 0.0f : (float) n / (float) v.size(); }
    inline int changes (const std::vector<float>& v)        { int n = 0;  for (size_t i = 1; i < v.size(); ++i) n += a4::exact (v[i], v[i - 1]) ? 0 : 1;  return n; }
    // how many control periods each whole step of a stepped trace lasts (the part-steps at the two ends left out)
    inline std::vector<float> stepLengths (const std::vector<float>& v)
    {
        std::vector<float> len;
        int last = -1;
        for (size_t i = 1; i < v.size(); ++i)
            if (! a4::exact (v[i], v[i - 1])) { if (last >= 0) len.push_back ((float) ((int) i - last));  last = (int) i; }
        return len;
    }
}

inline void lfoChecks()
{
    std::cout << "---- A5: the LFOs" << std::endl;
    using namespace a4;
    using namespace a5;
    const char* kinds[] = { "LFO", "Random LFO", "Switcher LFO" };
    const int types[] = { mtLfo, mtRandom, mtSwitcher };

    {   // the new parameters come after every older one, with defaults that leave a sound as it was, and each reaches its place in the engine
        StarProcessor p;
        StringArray ids;
        for (auto* prm : p.getParameters()) if (auto* w = dynamic_cast<AudioProcessorParameterWithID*> (prm)) ids.add (w->paramID);
        StringArray added;
        for (int k = 0; k < numMod; ++k) for (auto* w : { "ajitter", "thresh", "ldelay", "fall", "once", "fast" }) added.add (pid::mod (k, w));
        const int last = ids.indexOf (pid::mod (numMod - 1, "noteoff"));
        bool after = last >= 0;
        for (const auto& id : added) after = after && ids.indexOf (id) > last;
        check (after && added.size() == 48, "the 48 new LFO parameters come after every older one");

        Params q;
        Binding (p.apvts).read (q);
        const Params plain;
        bool defaults = true;
        for (const auto& m : q.mod) defaults = defaults && exact (m.ajitter, 0.0f) && exact (m.thresh, 0.0f) && exact (m.ldelay, 0.0f) && exact (m.fall, 0.0f) && ! m.once && ! m.fast;
        defaults = defaults && exact (plain.mod[0].ajitter, 0.0f) && exact (plain.mod[0].thresh, 0.0f) && exact (plain.mod[0].ldelay, 0.0f) && exact (plain.mod[0].fall, 0.0f)
                            && ! plain.mod[0].once && ! plain.mod[0].fast;
        check (defaults, "and start where an older sound is unchanged: no amp jitter, no threshold, no delay, no fall, looping, not fast");

        for (int k = 0; k < numMod; ++k)
        {
            setParam (p, pid::mod (k, "ajitter"), 0.1f + 0.1f * (float) k);  setParam (p, pid::mod (k, "thresh"), 0.8f - 0.1f * (float) k);
            setParam (p, pid::mod (k, "ldelay"), 50.0f + 25.0f * (float) k);  setParam (p, pid::mod (k, "fall"), 300.0f + 100.0f * (float) k);
            setParam (p, pid::mod (k, "once"), (float) (k & 1));  setParam (p, pid::mod (k, "fast"), (float) ((k >> 1) & 1));
        }
        Binding (p.apvts).read (q);
        const auto close = [] (float a, float b) { return std::abs (a - b) < 1.0e-3f * jmax (1.0f, std::abs (b)); };
        bool reach = true;
        for (int k = 0; k < numMod; ++k)
        {
            const auto& m = q.mod[(size_t) k];
            reach = reach && close (m.ajitter, 0.1f + 0.1f * (float) k) && close (m.thresh, 0.8f - 0.1f * (float) k) && close (m.ldelay, 50.0f + 25.0f * (float) k)
                    && close (m.fall, 300.0f + 100.0f * (float) k) && m.once == ((k & 1) != 0) && m.fast == (((k >> 1) & 1) != 0);
        }
        check (reach, "each new parameter reaches its own place in the engine (all eight modulators)");
    }

    {   // Level: scales the swing of every kind of LFO
        String said;
        bool ok = true;
        for (int i = 0; i < 3; ++i)
        {
            const auto full = trace ([&] (ModParams& m) { lfo (m, types[i], 7.0f); }, 1.0), half = trace ([&] (ModParams& m) { lfo (m, types[i], 7.0f);  m.level = 0.5f; }, 1.0);
            const float a = swing (full), b = swing (half);
            ok = ok && a > 0.5f && std::abs (b - 0.5f * a) < 1.0e-4f;
            said << (i > 0 ? ", " : "") << kinds[i] << " " << String (a, 3) << " to " << String (b, 3);
        }
        check (ok, "Level at 50 % halves the swing of each kind of LFO (" + said + ")");
    }

    {   // Delay: zero until it has waited, then it starts from its phase
        const auto t = trace ([] (ModParams& m) { lfo (m, mtLfo, 5.0f, 0.25f);  m.ldelay = 200.0f; }, 0.6);
        const float during = biggest (part (t, 0.0, 199.0)), right = biggest (part (t, 201.0, 210.0)), later = swing (part (t, 210.0, 600.0));
        check (exact (during, 0.0f) && right > 0.99f && later > 1.9f,
               "Delay at 200 ms holds an LFO at zero (largest " + String (during, 6) + "), then it starts at its phase (" + String (right, 3) + ") and swings (" + String (later, 3) + ")");
        a4::Rig r;                                                     // a shared LFO waits too, from the first note after silence
        lfo (r.p().mod[0], mtRandom, 9.0f);  r.p().mod[0].global = true;  r.p().mod[0].ldelay = 150.0f;  r.p().amp.sustain = 1.0f;
        r.e->noteOn (48, 0.8f);
        const auto g = r.run (0.5, sMod1);
        check (exact (biggest (part (g, 0.0, 149.0)), 0.0f) && swing (part (g, 151.0, 500.0)) > 0.2f,
               "and a shared Random LFO waits its 150 ms at zero too (then swings " + String (swing (part (g, 151.0, 500.0)), 3) + ")");
    }

    {   // Once: one cycle, then it stays where the cycle ends
        const auto loops = trace ([] (ModParams& m) { lfo (m, mtLfo, 5.0f); }, 0.8), once = trace ([] (ModParams& m) { lfo (m, mtLfo, 5.0f);  m.once = true; }, 0.8);
        const float first = swing (part (once, 0.0, 200.0)), after = swing (part (once, 202.0, 800.0)), still = swing (part (loops, 202.0, 800.0));
        const auto saw = trace ([] (ModParams& m) { lfo (m, mtLfo, 5.0f);  m.shape = skweepy::wt::lsSawUp;  m.once = true; }, 0.5);
        check (first > 1.9f && exact (after, 0.0f) && still > 1.9f && saw.back() > 0.99f,
               "Once runs one 200 ms cycle (swing " + String (first, 3) + ") and stops (swing after it " + String (after, 6) + "; looping " + String (still, 3)
               + "); a rising saw stays at its top (" + String (saw.back(), 3) + ")");
    }

    {   // Threshold: what is nearer zero than it gives zero, so more of the time is zero; the full swing is kept
        String said;
        bool ok = true;
        for (int i = 0; i < 3; ++i)
        {
            const auto plain = trace ([&] (ModParams& m) { lfo (m, types[i], 20.0f);  m.shape2 = skweepy::wt::lsTriangle; }, 3.0),
                       held = trace ([&] (ModParams& m) { lfo (m, types[i], 20.0f);  m.shape2 = skweepy::wt::lsTriangle;  m.thresh = 0.5f; }, 3.0);
            const float z0 = zeroShare (plain), z1 = zeroShare (held);
            ok = ok && z1 > z0 + 0.15f && z0 < 0.05f && (i == 1 || biggest (held) > 0.99f);
            said << (i > 0 ? ", " : "") << kinds[i] << " " << String (100.0f * z0, 1) << " % to " << String (100.0f * z1, 1) << " %";
        }
        const auto sine = trace ([] (ModParams& m) { lfo (m, mtLfo, 3.0f);  m.thresh = 0.5f; }, 3.0);
        ok = ok && std::abs (zeroShare (sine) - 1.0f / 3.0f) < 0.02f;                       // |sin| < 0.5 for a third of each cycle
        check (ok, "Threshold at 50 % raises the share of zero output (" + said + "; a sine: " + String (100.0f * zeroShare (sine), 1) + " %, a third)");
    }

    {   // Fall: once it has risen, it fades out to zero and stays there
        const auto t = trace ([] (ModParams& m) { lfo (m, mtLfo, 6.0f, 0.25f);  m.fall = 300.0f; }, 0.8);
        const float early = biggest (part (t, 0.0, 40.0)), gone = biggest (part (t, 301.0, 800.0)), mid = biggest (part (t, 140.0, 170.0));
        const auto risen = trace ([] (ModParams& m) { lfo (m, mtLfo, 6.0f, 0.25f);  m.fadeIn = 200.0f;  m.fall = 300.0f; }, 0.8);
        check (early > 0.9f && mid < 0.6f && mid > 0.4f && exact (gone, 0.0f) && biggest (part (risen, 300.0, 450.0)) > 0.3f && exact (biggest (part (risen, 502.0, 800.0)), 0.0f),
               "Fall at 300 ms fades an LFO out (at the start " + String (early, 3) + ", halfway " + String (mid, 3) + ", after it " + String (gone, 6)
               + "); with a 200 ms rise it falls after the rise and reaches zero by 500 ms");
    }

    {   // Amp Jitter: each cycle's height wanders; without it every cycle is as high
        const auto heights = [] (float aj)
        {
            const auto t = trace ([aj] (ModParams& m) { lfo (m, mtLfo, 10.0f);  m.ajitter = aj; }, 3.0);
            std::vector<float> h;
            for (int c = 0; c < 30; ++c) h.push_back (biggest (part (t, c * 100.0 + 5.0, c * 100.0 + 95.0)));
            return h;
        };
        const auto steady = heights (0.0f), wander = heights (0.8f);
        check (least (steady) > 0.999f && least (wander) < 0.6f && most (wander) <= 1.0f && swing (wander) > 0.4f,
               "Amp Jitter at 80 % makes each cycle's height wander (" + String (least (wander), 3) + " to " + String (most (wander), 3) + "; without it all at " + String (least (steady), 3) + ")");
        // Freq Jitter works on the Random LFO only (as the guide says)
        const auto lfoA = trace ([] (ModParams& m) { lfo (m, mtLfo, 8.0f); }, 1.0), lfoB = trace ([] (ModParams& m) { lfo (m, mtLfo, 8.0f);  m.jitter = 1.0f; }, 1.0);
        const auto rndA = trace ([] (ModParams& m) { lfo (m, mtRandom, 8.0f); }, 2.0), rndB = trace ([] (ModParams& m) { lfo (m, mtRandom, 8.0f);  m.jitter = 1.0f; }, 2.0);
        float lfoGap = 0.0f;
        for (size_t i = 0; i < lfoA.size(); ++i) lfoGap = jmax (lfoGap, std::abs (lfoA[i] - lfoB[i]));
        const auto evenSteps = stepLengths (rndA), unevenSteps = stepLengths (rndB);
        const float even = swing (evenSteps) * (float) periodMs, uneven = swing (unevenSteps) * (float) periodMs;
        check (exact (lfoGap, 0.0f) && evenSteps.size() > 10 && unevenSteps.size() > 10 && even < 0.5f && uneven > 50.0f,
               "Freq Jitter makes the Random LFO's steps uneven (longest less shortest: " + String (even, 2) + " ms to " + String (uneven, 1)
               + " ms) and leaves the plain LFO alone, as the guide says");
    }

    {   // Fast: a new random value every control period, whatever the rate
        const auto slow = trace ([] (ModParams& m) { lfo (m, mtRandom, 1.0f); }, 1.0), fast = trace ([] (ModParams& m) { lfo (m, mtRandom, 1.0f);  m.fast = true; }, 1.0);
        const auto lfoFast = trace ([] (ModParams& m) { lfo (m, mtLfo, 1.0f);  m.fast = true;  m.bipolar = false; }, 1.0);
        double sum = 0.0;
        for (auto x : fast) sum += x;
        const float mean = (float) (sum / (double) fast.size());
        check (changes (slow) <= 2 && changes (fast) >= (int) fast.size() - 2 && least (fast) < -0.9f && most (fast) > 0.9f && std::abs (mean) < 0.1f
                   && changes (lfoFast) >= (int) lfoFast.size() - 2 && least (lfoFast) >= 0.0f && most (lfoFast) <= 1.0f,
               "Fast gives a new value every control period (" + String (changes (fast)) + " of " + String ((int) fast.size() - 1) + " periods; " + String (changes (slow))
               + " at 1 Hz without it), spread both ways around zero (mean " + String (mean, 3) + "), and from zero up when unipolar");
    }
}

namespace a6
{
    // one effect unit on its own at the check's rate: a 50 ms noise burst (or one click) at `at` seconds, then `secs` in all.
    // Gives what the effect added to the input (for Reverb and Delay: the wet sound alone), left and right.
    struct FxTake { std::vector<float> l, r; };
    inline FxTake fxRun (const FxParams& p, double secs, double at = 0.0, bool click = false, double bpm = 120.0)
    {
        auto u = std::make_unique<FxUnit>();
        u->prepare (sr);
        u->configure (p, bpm);
        const int n = roundToInt (secs * sr), start = roundToInt (at * sr);
        std::vector<float> l ((size_t) n, 0.0f), r ((size_t) n, 0.0f);
        skweepy::star::dsp::Rng rng;
        if (click) l[(size_t) start] = r[(size_t) start] = 1.0f;
        else for (int i = start; i < jmin (n, start + roundToInt (0.05 * sr)); ++i) { l[(size_t) i] = 0.5f * rng.next();  r[(size_t) i] = 0.5f * rng.next(); }
        auto dl = l, dr = r;
        for (int i = 0; i < n; i += block) u->process (l.data() + i, r.data() + i, jmin (block, n - i));
        for (int i = 0; i < n; ++i) { l[(size_t) i] -= dl[(size_t) i];  r[(size_t) i] -= dr[(size_t) i]; }
        return { l, r };
    }
    // the loudness of a take in windows of 10 ms (both sides)
    inline std::vector<float> envelope (const FxTake& t)
    {
        const int win = roundToInt (0.01 * sr);
        std::vector<float> e;
        for (size_t i = 0; i + (size_t) win <= t.l.size(); i += (size_t) win)
        {
            double sum = 0.0;
            for (size_t j = i; j < i + (size_t) win; ++j) sum += t.l[j] * t.l[j] + t.r[j] * t.r[j];
            e.push_back ((float) std::sqrt (sum / (2.0 * win)));
        }
        return e;
    }
    // how long the tail lasts: the end of the last 10 ms window louder than 40 dB under the loudest one, in ms
    inline double tailMs (const FxTake& t)
    {
        const auto e = envelope (t);
        const float top = a4::most (e);
        int last = 0;
        for (size_t i = 0; i < e.size(); ++i) if (e[i] > 0.01f * top) last = (int) i;
        return 10.0 * (last + 1);
    }
    // the first sample at or after `fromMs` louder than `x` on one side, in ms (-1: none)
    inline double firstOver (const std::vector<float>& v, float x, double fromMs)
    {
        for (size_t i = (size_t) jmax (0, roundToInt (fromMs * sr / 1000.0)); i < v.size(); ++i) if (std::abs (v[i]) > x) return 1000.0 * (double) i / sr;
        return -1.0;
    }
    inline bool sameTake (const FxTake& a, const FxTake& b, double fromSecs = 0.0)
    {
        for (size_t i = (size_t) roundToInt (fromSecs * sr); i < a.l.size(); ++i) if (! a4::exact (a.l[i], b.l[i]) || ! a4::exact (a.r[i], b.r[i])) return false;
        return true;
    }
    inline bool cleanTake (const FxTake& t)
    {
        for (size_t i = 0; i < t.l.size(); ++i) if (! std::isfinite (t.l[i]) || ! std::isfinite (t.r[i]) || std::abs (t.l[i]) >= 1.0f || std::abs (t.r[i]) >= 1.0f) return false;
        return true;
    }
    // Free Time (0..1) for a delay of `ms`: 10 ms x 200 ^ p4
    inline float freeTime (double ms)   { return (float) (std::log (ms / 10.0) / std::log (200.0)); }
}

inline void insertFxChecks()
{
    std::cout << "---- A6: insert and effect modes, reverb decay and early, free delay time" << std::endl;
    using namespace a3;
    using namespace a4;
    using namespace a6;
    using Set = std::function<void (StarProcessor&)>;

    {   // the new parameters come after every older one, with defaults that leave a sound as it was, and each reaches its place in the engine
        StarProcessor p;
        StringArray ids;
        for (auto* prm : p.getParameters()) if (auto* w = dynamic_cast<AudioProcessorParameterWithID*> (prm)) ids.add (w->paramID);
        StringArray added;
        for (int k = 0; k < numIns; ++k) added.add (pid::ins (k, "mode"));
        for (int k = 0; k < numFx; ++k) for (auto* w : { "mode", "p4", "p5" }) added.add (pid::fx (k, w));
        const int last = ids.indexOf (pid::mod (numMod - 1, "fast"));
        bool after = last >= 0;
        for (const auto& id : added) after = after && ids.indexOf (id) > last;
        check (after && added.size() == 12, "the 12 new insert and effect parameters come after every older one");

        Params q;
        Binding (p.apvts).read (q);
        const Params plain;
        bool defaults = true;
        for (const auto& i : q.ins) defaults = defaults && i.mode == 0;
        for (const auto& f : q.fx) defaults = defaults && f.mode == 0 && exact (f.p4, 0.5f) && exact (f.p5, 0.0f);
        defaults = defaults && plain.ins[0].mode == 0 && plain.fx[0].mode == 0 && exact (plain.fx[0].p4, 0.5f) && exact (plain.fx[0].p5, 0.0f);
        check (defaults, "and start where an older sound is unchanged: every mode 0, Control 4 at 50 %, Control 5 at 0");

        for (int k = 0; k < numIns; ++k) setParam (p, pid::ins (k, "mode"), (float) (k + 1));
        for (int k = 0; k < numFx; ++k)
        {
            setParam (p, pid::fx (k, "mode"), (float) (3 - k));  setParam (p, pid::fx (k, "p4"), 0.1f + 0.2f * (float) k);  setParam (p, pid::fx (k, "p5"), 0.9f - 0.3f * (float) k);
        }
        Binding (p.apvts).read (q);
        bool reach = true;
        for (int k = 0; k < numIns; ++k) reach = reach && q.ins[(size_t) k].mode == k + 1;
        for (int k = 0; k < numFx; ++k)
        {
            const auto& f = q.fx[(size_t) k];
            reach = reach && f.mode == 3 - k && std::abs (f.p4 - (0.1f + 0.2f * (float) k)) < 1.0e-4f && std::abs (f.p5 - (0.9f - 0.3f * (float) k)) < 1.0e-4f;
        }
        check (reach, "each new parameter reaches its own place in the engine (three inserts, three effects)");

        bool named = true;
        for (int t = 0; t < numInsTypes; ++t)
        {
            StringArray n;
            for (int m = 0; m < insModeCount (t); ++m) n.addIfNotAlreadyThere (insModeName (t, m));
            named = named && n.size() == insModeCount (t) && insModeCount (t) <= numInsModes;
        }
        for (int t = 0; t < numFxTypes; ++t)
        {
            StringArray n;
            for (int m = 0; m < fxModeCount (t); ++m) n.addIfNotAlreadyThere (fxModeName (t, m));
            named = named && n.size() == fxModeCount (t) && fxModeCount (t) <= numFxModes;
        }
        named = named && insModeCount (itPhase) == 4 && insModeCount (itDist) == 4 && insModeCount (itFold) == 4 && fxModeCount (fxReverb) == 4 && fxModeCount (fxDelay) == 4
                && String (fxLabel (fxReverb, 3)) == "Decay" && String (fxLabel (fxReverb, 4)) == "Early" && String (fxLabel (fxDelay, 3)) == "Free Time"
                && String (fxLabel (fxDelay, 4)) == "Spread" && String (fxLabel (fxChorus, 3)) == "-";
        check (named, "every mode of a type has its own name; Phase Mod, Distortion, Wavefolder, Reverb and Stereo Delay have four; the new controls are named per type");
    }

    {   // every insert mode differs from mode 0, and stays finite and under full scale
        String said;
        bool ok = true;
        for (int t = 1; t < numInsTypes; ++t)
            for (int m = 1; m < insModeCount (t); ++m)
                for (float drive : { 0.25f, 0.85f })
                {
                    const auto set = [t, drive] (int mode) -> Set
                    {
                        return [t, drive, mode] (StarProcessor& p)
                        {
                            setParam (p, "o1_level", 0.5f);  setParam (p, "o2_on", 1.0f);  setParam (p, "o2_level", 0.3f);  setParam (p, "o2_semi", 7.0f);
                            setParam (p, "insA_type", (float) t);  setParam (p, "insA_p1", drive);  setParam (p, "insA_p2", 0.6f);  setParam (p, "insA_mode", (float) mode);
                        };
                    };
                    bool c0 = false, c1 = false;
                    const auto a = take (set (0), note (48, 0.5), &c0), b = take (set (m), note (48, 0.5), &c1);
                    const float d = diff (a, b);
                    ok = ok && c0 && c1 && d > heard;
                    if (drive > 0.5f) said << (said.isEmpty() ? "" : ", ") << insNames()[(size_t) t] << " " << insModeName (t, m) << " " << String (d, 3);
                }
        check (ok, "every insert mode differs from mode 0 and is finite and under full scale, at two drives (" + said + ")");
    }

    {   // Phase Mod: each of PM 1, PM 2 and Aux moves the sound in its own way; the depth sets how far
        const auto set = [] (int mode, float depth) -> Set
        {
            return [mode, depth] (StarProcessor& p)
            {
                setParam (p, "o1_level", 0.5f);  setParam (p, "o2_on", 1.0f);  setParam (p, "o2_level", 0.3f);  setParam (p, "o2_semi", 5.0f);
                setParam (p, "pm2_ratio", 3.0f);  setParam (p, "insA_type", (float) itPhase);  setParam (p, "insA_p2", depth);  setParam (p, "insA_mode", (float) mode);
            };
        };
        const auto pm1 = take (set (1, 0.7f), note (48)), pm2 = take (set (2, 0.7f), note (48)), aux = take (set (3, 0.7f), note (48));
        const auto still1 = take (set (1, 0.0f), note (48)), still3 = take (set (3, 0.0f), note (48));
        const float d12 = diff (pm1, pm2), d13 = diff (pm1, aux), d23 = diff (pm2, aux), d0 = diff (still1, still3), dDepth = diff (pm1, still1);
        check (d12 > heard && d13 > heard && d23 > heard && exact (d0, 0.0f) && dDepth > heard,
               "Phase Mod By PM 1, By PM 2 and By Aux differ from each other (" + String (d12, 3) + ", " + String (d13, 3) + ", " + String (d23, 3)
               + "); at depth 0 the source makes no difference (" + String (d0, 6) + ") and depth 70 % moves the sound (" + String (dDepth, 3) + ")");
    }

    {   // every effect mode differs from mode 0, and stays finite and under full scale
        String said;
        bool ok = true;
        for (int t = 1; t < numFxTypes; ++t)
            for (int m = 1; m < fxModeCount (t); ++m)
            {
                const auto set = [t] (int mode) -> Set
                {
                    return [t, mode] (StarProcessor& p)
                    {
                        setParam (p, "o1_level", 0.5f);  setParam (p, "amp_release", 50.0f);
                        setParam (p, "fxX_type", (float) t);  setParam (p, "fxX_mix", 0.6f);  setParam (p, "fxX_p2", 0.6f);  setParam (p, "fxX_mode", (float) mode);
                    };
                };
                const auto play = [] (Player& pl) { pl.on (48);  pl.run (0.3);  pl.off (48);  pl.run (1.2); };
                bool c0 = false, c1 = false;
                const auto a = take (set (0), play, &c0), b = take (set (m), play, &c1);
                const float d = diff (a, b);
                ok = ok && c0 && c1 && d > heard;
                said << (said.isEmpty() ? "" : ", ") << fxNames()[(size_t) t] << " " << fxModeName (t, m) << " " << String (d, 4);
            }
        check (ok, "every effect mode differs from mode 0 and is finite and under full scale (" + said + ")");
        // and straight from the unit, at its extremes: the largest size, the longest decay, full early and feedback
        bool clean = true;
        for (int t = 1; t < numFxTypes; ++t)
            for (int m = 0; m < fxModeCount (t) && fxModeCount (t) > 1; ++m)
            {
                FxParams f;
                f.type = t;  f.mode = m;  f.p1 = f.p2 = f.p3 = f.p4 = f.p5 = 1.0f;  f.mix = 1.0f;
                clean = clean && cleanTake (fxRun (f, 3.0));
                f.p1 = f.p2 = f.p3 = f.p4 = f.p5 = 0.0f;
                clean = clean && cleanTake (fxRun (f, 1.0));
            }
        check (clean, "Reverb and Stereo Delay stay finite and under full scale in every mode with all five controls at 0 and at 100 %");
    }

    {   // Reverb Decay: the tail's length changes with the size fixed; 50 % is the length the size always gave
        FxParams f;
        f.type = fxReverb;  f.mix = 1.0f;  f.p1 = 0.5f;
        String said;
        std::vector<double> len;
        for (float d : { 0.3f, 0.5f, 0.7f })
        {
            f.p4 = d;
            len.push_back (tailMs (fxRun (f, 5.0)));
            said << (said.isEmpty() ? "" : ", ") << roundToInt (100.0f * d) << " % " << roundToInt (len.back()) << " ms";
        }
        f.p4 = 0.3f;  const float startShort = a4::most (envelope (fxRun (f, 0.25)));
        f.p4 = 0.7f;  const float startLong = a4::most (envelope (fxRun (f, 0.25)));
        f.p1 = 0.2f;  f.p4 = 0.5f;  const double smallRoom = tailMs (fxRun (f, 5.0));
        check (len[0] * 1.4 < len[1] && len[1] * 1.4 < len[2] && std::abs (startShort - startLong) < 0.1f * startLong && smallRoom < len[1],
               "Reverb Decay sets the tail's length at a fixed size (" + said + "), the first 250 ms as loud (" + String (startShort, 3) + " and " + String (startLong, 3)
               + "); Size still sets it too (size 20 %: " + String (roundToInt (smallRoom)) + " ms)");

        FxParams c;
        c.type = fxReverb;  c.mix = 1.0f;
        String chars;
        bool differ = true;
        const auto room = fxRun (c, 3.0);
        for (int m = 1; m < numFxModes; ++m)
        {
            c.mode = m;
            const auto t = fxRun (c, 3.0);
            differ = differ && ! sameTake (room, t);
            chars << (m > 1 ? ", " : "") << fxModeName (fxReverb, m) << " " << roundToInt (tailMs (t)) << " ms";
        }
        check (differ, "the four reverb characters ring differently (Room " + String (roundToInt (tailMs (room))) + " ms, " + chars + ")");

        FxParams e;
        e.type = fxReverb;  e.mix = 1.0f;
        const auto none = fxRun (e, 2.0);
        e.p5 = 1.0f;
        const auto early = fxRun (e, 2.0);
        const auto part = [] (const FxTake& t, double a, double b)
        {
            double sum = 0.0;
            for (int i = roundToInt (a * sr); i < roundToInt (b * sr); ++i) sum += t.l[(size_t) i] * t.l[(size_t) i] + t.r[(size_t) i] * t.r[(size_t) i];
            return sum;
        };
        const double before = part (none, 0.06, 0.10), with = part (early, 0.06, 0.10);
        check (with > 3.0 * before && sameTake (none, early, 0.4),
               "Reverb Early adds first echoes before the tail (" + String (with / jmax (1.0e-12, before), 1) + " times the sound from 60 to 100 ms) and leaves the tail after 400 ms as it was");
    }

    {   // the free delay time sets the echo spacing; the synced modes ignore it; Spread puts the right side's echo later
        FxParams f;
        f.type = fxDelay;  f.mix = 1.0f;  f.p2 = 0.5f;  f.p3 = 1.0f;
        String said;
        bool ok = true;
        for (double ms : { 90.0, 260.0 })
        {
            f.p4 = freeTime (ms);
            f.mode = 1;                                                  // ping-pong: left at the time, right at twice it
            const auto pp = fxRun (f, 2.5, 1.0, true);
            const double l1 = firstOver (pp.l, 0.05f, 1000.0) - 1000.0, r1 = firstOver (pp.r, 0.05f, 1000.0) - 1000.0;
            f.mode = 3;                                                  // straight: both sides at the time, then twice it
            const auto st = fxRun (f, 2.5, 1.0, true);
            const double s1 = firstOver (st.l, 0.05f, 1000.0) - 1000.0, s2 = firstOver (st.l, 0.05f, 1000.0 + s1 + 5.0) - 1000.0, sr1 = firstOver (st.r, 0.05f, 1000.0) - 1000.0;
            ok = ok && std::abs (l1 - ms) < 0.5 && std::abs (r1 - 2.0 * ms) < 0.5 && std::abs (s1 - ms) < 0.5 && std::abs (s2 - 2.0 * ms) < 0.5 && std::abs (sr1 - ms) < 0.5;
            said << (said.isEmpty() ? "" : "; ") << roundToInt (ms) << " ms: ping-pong " << String (l1, 1) << " / " << String (r1, 1) << ", straight " << String (s1, 1) << " then " << String (s2, 1);
        }
        f.mode = 3;  f.p4 = freeTime (200.0);  f.p5 = 1.0f;
        const auto spread = fxRun (f, 2.5, 1.0, true);
        const double sl = firstOver (spread.l, 0.05f, 1000.0) - 1000.0, srr = firstOver (spread.r, 0.05f, 1000.0) - 1000.0;
        FxParams a = f, b = f;
        a.mode = b.mode = 0;  a.p5 = b.p5 = 0.0f;  a.p4 = 0.1f;  b.p4 = 0.9f;
        const bool synced = sameTake (fxRun (a, 2.0, 0.5, true), fxRun (b, 2.0, 0.5, true));
        a.mode = b.mode = 1;
        const bool free = ! sameTake (fxRun (a, 2.0, 0.5, true), fxRun (b, 2.0, 0.5, true));
        check (ok && std::abs (sl - 200.0) < 0.5 && std::abs (srr - 300.0) < 0.5 && synced && free,
               "Stereo Delay's Free Time sets the echo spacing (" + said + "); Spread 100 % puts the right echo at " + String (srr, 1)
               + " ms against " + String (sl, 1) + "; the synced modes ignore Free Time");
    }
}

// ---- A7: the pad and the animator ----------------------------------------------------------------------------------------------------
namespace a7
{
    // counts every time the host is told a parameter changed, by index
    struct Watch : AudioProcessorListener
    {
        std::vector<int> changed;
        void audioProcessorParameterChanged (AudioProcessor*, int index, float) override   { changed.push_back (index); }
        void audioProcessorChanged (AudioProcessor*, const ChangeDetails&) override {}
    };
    inline bool is (float a, float b)   { return ! (a < b) && ! (b < a); }       // the very same number
    inline float dist (anim::Point a, anim::Point b)   { return std::hypot (a.x - b.x, a.y - b.y); }
    // the pad's position after each block of `seconds`
    inline std::vector<anim::Point> track (StarProcessor& p, Player& t, double seconds)
    {
        std::vector<anim::Point> v;
        for (int b = 0; b < roundToInt (seconds * sr) / block; ++b) { t.run ((double) block / sr);  v.push_back (p.getPadPosition()); }
        return v;
    }
    // four corners with distinct values for macros 1 and 2
    inline void fillCorners (StarProcessor& p)
    {
        const float m1[4] = { 0.10f, 0.90f, 0.30f, 0.70f }, m2[4] = { 0.80f, 0.20f, 0.60f, 0.40f };
        for (int c = 0; c < 4; ++c) { p.setPadCorner (c, 0, m1[c]);  p.setPadCorner (c, 1, m2[c]); }
    }
}

inline void padChecks()
{
    std::cout << "---- A7: the pad and the animator" << std::endl;
    using namespace a7;
    const double oneBlock = (double) block / sr;

    {   // the twelve curves
        bool inside = true, closed = true, smooth = true, distinct = true;
        String lengths;
        constexpr int n = 4000;
        std::vector<std::vector<anim::Point>> all;
        for (int sh = 0; sh < anim::numShapes; ++sh)
        {
            std::vector<anim::Point> pts;
            double length = 0.0;
            float biggest = 0.0f;
            for (int i = 0; i <= n; ++i)
            {
                const auto q = anim::curvePoint (sh, (double) i / n);
                inside = inside && q.x >= 0.0f && q.x <= 1.0f && q.y >= 0.0f && q.y <= 1.0f && std::isfinite (q.x) && std::isfinite (q.y);
                if (i > 0) { const float d = dist (q, pts.back());  length += d;  biggest = jmax (biggest, d); }
                pts.push_back (q);
            }
            closed = closed && dist (pts.front(), pts.back()) < 1.0e-5f;
            smooth = smooth && biggest < 0.01f;                         // no jumps: each step of 1/4000 of a lap is short
            for (const auto& other : all)
            {
                float most = 0.0f;
                for (size_t i = 0; i < pts.size(); ++i) most = jmax (most, dist (pts[i], other[i]));
                distinct = distinct && most > 0.05f;
            }
            all.push_back (pts);
            lengths << (lengths.isEmpty() ? "" : ", ") << String (anim::shapeNames()[(size_t) sh]) << " " << String (length, 2);
        }
        std::cout << "      path lengths on the pad (its side is 1): " << lengths << std::endl;
        check (inside && closed && smooth && distinct && (int) anim::shapeNames().size() == anim::numShapes,
               "each of the 12 curves stays on the pad, closes (the end of a lap is its start), has no jumps, and no two are the same");
        const auto sq = anim::curvePoint (anim::shSquare, 0.0), sq2 = anim::curvePoint (anim::shSquare, 0.25), sq3 = anim::curvePoint (anim::shSquare, 0.5);
        check (dist (sq, { 0.0f, 0.0f }) < 1.0e-6f && dist (sq2, { 1.0f, 0.0f }) < 1.0e-6f && dist (sq3, { 1.0f, 1.0f }) < 1.0e-6f,
               "the square runs round the edge of the pad from corner 1, through corner 2 and corner 4");
    }

    {   // the parameters and their defaults
        StarProcessor p;
        bool all = true;
        for (auto* id : { "xy_x", "xy_y", "anim_on", "anim_shape", "anim_speed", "anim_sync", "anim_dir", "anim_mode", "anim_lock" }) all = all && p.apvts.getParameter (id) != nullptr;
        const auto& defs = paramDefs();
        int at = -1;
        for (size_t i = 0; i < defs.size(); ++i) if (defs[i].id == "fxZ_p5") at = (int) i;
        const bool appended = at >= 0 && at + 9 < (int) defs.size() && defs[(size_t) at + 1].id == "xy_x" && defs[(size_t) at + 9].id == "anim_lock";
        Player t (p);  t.run (0.05);
        const auto st = p.getStatus();
        check (all && appended && getParam (p, "anim_on") < 0.5f && p.getPadLinks() == 0 && ! st.animating && is (st.padX, 0.0f) && is (st.padY, 0.0f)
                   && (int) std::lround (getParam (p, "anim_shape")) == 0 && (int) std::lround (getParam (p, "anim_mode")) == anim::modeFollow,
               "xy_x, xy_y and the seven anim_ parameters follow fxZ_p5; by default the animator is off, no macro is linked and the pad is at corner 1");
    }

    {   // the blend: each corner at its place, the centre the mean, an unlinked macro at its knob
        StarProcessor p;
        fillCorners (p);
        setParam (p, "macro2", 0.37f);
        p.setPadLinked (0, true);
        Player t (p);
        const auto heardAt = [&] (float x, float y) { setParam (p, "xy_x", x);  setParam (p, "xy_y", y);  t.run (oneBlock);  return std::pair<float, float> { p.getMacroHeard (0), p.getMacroHeard (1) }; };
        const auto c1 = heardAt (0.0f, 0.0f), c2 = heardAt (1.0f, 0.0f), c3 = heardAt (0.0f, 1.0f), c4 = heardAt (1.0f, 1.0f), mid = heardAt (0.5f, 0.5f);
        const auto some = heardAt (0.25f, 0.75f);
        std::cout << "      macro 1 linked (corners 0.1, 0.9, 0.3, 0.7): heard " << String (c1.first, 4) << ", " << String (c2.first, 4) << ", " << String (c3.first, 4) << ", " << String (c4.first, 4)
                  << " at the corners, " << String (mid.first, 4) << " at the centre, " << String (some.first, 4) << " at (0.25, 0.75); macro 2 (not linked, knob 0.37) " << String (mid.second, 4) << std::endl;
        check (std::abs (c1.first - 0.1f) < 1.0e-6f, "corner 1 is at (0, 0): there a linked macro is heard at corner 1's value");
        check (std::abs (c2.first - 0.9f) < 1.0e-6f && std::abs (c3.first - 0.3f) < 1.0e-6f && std::abs (c4.first - 0.7f) < 1.0e-6f,
               "corner 2 is at (1, 0), corner 3 at (0, 1) and corner 4 at (1, 1)");
        const float expect = anim::blend (0.1f, 0.9f, 0.3f, 0.7f, 0.25f, 0.75f);
        check (std::abs (mid.first - 0.5f) < 1.0e-6f && std::abs (some.first - expect) < 1.0e-6f && std::abs (expect - (0.1f * 0.1875f + 0.9f * 0.0625f + 0.3f * 0.5625f + 0.7f * 0.1875f)) < 1.0e-6f,
               "the centre gives the mean of the four corners, and (0.25, 0.75) the weighted blend");
        bool untouched = true;
        for (const auto& h : { c1, c2, c3, c4, mid, some }) untouched = untouched && is (h.second, 0.37f);
        check (untouched && is (p.getStatus().macro[1], 0.37f), "an unlinked macro is heard at its knob, untouched, wherever the pad is (its corners are not used)");
        p.setPadLinked (0, false);
        t.run (oneBlock);
        check (is (p.getMacroHeard (0), 0.0f), "unlinking the macro gives it back its knob");
    }

    {   // the sound: a pad with all corners at the knob's value sounds exactly as no pad; other corners change it
        const auto take = [] (int how)
        {
            StarProcessor p;
            setParam (p, "m01_src", (float) sMacro1);  setParam (p, "m01_dst", (float) dCutoff);  setParam (p, "m01_amt", 0.8f);
            setParam (p, "fil_cutoff", 300.0f);  setParam (p, "macro1", 0.3f);
            if (how > 0)
            {
                for (int c = 0; c < 4; ++c) p.setPadCorner (c, 0, how == 1 ? 0.3f : (c == 3 ? 1.0f : 0.3f));
                p.setPadLinked (0, true);
                setParam (p, "xy_x", 1.0f);  setParam (p, "xy_y", 1.0f);
            }
            Player t (p);  t.on (40, 100);  t.run (0.5);
            return t.out;
        };
        const auto plain = take (0), same = take (1), other = take (2);
        check (sameSamples (plain, same) && ! sameSamples (plain, other),
               "linked with every corner at the knob's value the sound is bit for bit the same; a corner at another value changes it (Macro 1 onto the cutoff)");
    }

    {   // the macro parameters are never written, and the MAP still adds to a linked macro
        StarProcessor p;
        fillCorners (p);
        p.setPadLinked (0, true);  p.setPadLinked (1, true);
        setParam (p, "macro1", 0.2f);  setParam (p, "macro2", 0.6f);
        setParam (p, "anim_on", 1.0f);  setParam (p, "anim_shape", (float) anim::shCircle);  setParam (p, "anim_speed", anim::speedKnobFor (2.0f));
        Watch w;
        p.addListener (&w);
        Player t (p);  t.on (48);
        float lo = 1.0f, hi = 0.0f;
        for (int b = 0; b < roundToInt (sr) / block; ++b) { t.run (oneBlock);  lo = jmin (lo, p.getMacroHeard (0));  hi = jmax (hi, p.getMacroHeard (0)); }
        p.removeListener (&w);
        int macroWrites = 0;
        for (int i : w.changed)
            if (auto* prm = dynamic_cast<AudioProcessorParameterWithID*> (p.getParameters()[i]); prm != nullptr && prm->paramID.startsWith ("macro")) ++macroWrites;
        std::cout << "      animator on (Circle, 2 laps a second), macros 1 and 2 linked: macro 1 heard " << String (lo, 3) << " to " << String (hi, 3)
                  << "; parameter changes told to the host " << (int) w.changed.size() << ", of them macros " << macroWrites << std::endl;
        check (hi - lo > 0.3f && w.changed.empty() && is (getParam (p, "macro1"), 0.2f) && is (getParam (p, "macro2"), 0.6f) && t.finite(),
               "the animator moves the linked macros as heard while the macro parameters are never written (nothing is told to the host)");

        StarProcessor q;
        for (int c = 0; c < 4; ++c) q.setPadCorner (c, 0, 0.5f);
        q.setPadLinked (0, true);
        setParam (q, "macro1", 0.3f);
        const int r = q.modMap.addModRoute (q.modMap.numOwnSources(), q.modMap.indexOf ("macro1"), 0.25f);   // LFO A onto Macro 1
        Player u (q);
        float mlo = 1.0f, mhi = 0.0f;
        for (int b = 0; b < roundToInt (2.0 * sr) / block; ++b) { u.run (oneBlock);  mlo = jmin (mlo, q.getMacroHeard (0));  mhi = jmax (mhi, q.getMacroHeard (0)); }
        std::cout << "      linked macro 1 (corners 0.5, knob 0.3) with LFO A x 0.25 from the MAP: heard " << String (mlo, 3) << " to " << String (mhi, 3) << std::endl;
        check (r >= 0 && mlo < 0.4f && mhi > 0.6f && mlo > 0.2f && mhi < 0.8f && is (getParam (q, "macro1"), 0.3f),
               "the MAP adds its swing on top of the pad's blend for a linked macro (around 0.5, not around the knob's 0.3)");
    }

    {   // sync, free speed and Follow with the song
        StarProcessor p;
        setParam (p, "anim_on", 1.0f);  setParam (p, "anim_shape", (float) anim::shCircle);  setParam (p, "anim_sync", 3.0f);     // 1 bar
        Player t (p);
        const auto v = track (p, t, 4.5);                     // no host: 120 bpm, so one bar is 2 s = 375 blocks
        const int lap = roundToInt (2.0 * sr) / block, half = lap / 2;
        float same = 0.0f, far = 10.0f;
        for (int b = 0; b + lap < (int) v.size(); b += 37) { same = jmax (same, dist (v[(size_t) b], v[(size_t) (b + lap)]));  far = jmin (far, dist (v[(size_t) b], v[(size_t) (b + half)])); }
        std::cout << "      Circle synced to 1 bar at 120 bpm: after 2 s the pad is " << String (same, 6) << " from where it was; after 1 s at least " << String (far, 3) << " away" << std::endl;
        check (same < 1.0e-3f && far > 0.9f, "Sync 1 bar at 120 bpm gives a lap of 2 seconds");

        anim::Animator a;
        anim::Settings s;
        s.on = true;  s.shape = anim::shCircle;  s.sync = 5;                       // 4 bars
        const int n = 441;                                                          // 10 ms at 44.1 kHz
        for (int i = 0; i < 320; ++i) a.step (s, 44100.0, n, 150.0, -1.0, -1, -1);   // 3.2 s
        const double halfLap = a.phaseNow();                                        // 4 bars at 150 bpm: 6.4 s a lap, so half of one
        anim::Animator f;
        anim::Settings fs = s;
        fs.sync = 0;  fs.speed = 0.5f;
        for (int i = 0; i < 100; ++i) f.step (fs, 44100.0, n, 150.0, -1.0, -1, -1);  // 1 s at half a lap a second
        anim::Animator song;
        anim::Settings ss = s;
        ss.sync = 4;                                                                // 2 bars = 8 beats
        const auto atBeat6 = song.step (ss, 44100.0, n, 150.0, 6.0, -1, -1);
        const double songPhase = song.phaseNow();
        std::cout << "      4 bars at 150 bpm: " << String (halfLap, 6) << " of a lap after 3.2 s; free at 0.5 laps a second: " << String (f.phaseNow(), 4)
                  << " of a lap after 1 s; synced to 2 bars with the song at beat 6: phase " << String (songPhase, 4) << std::endl;
        check (std::abs (halfLap - 0.5) < 1.0e-6 && std::abs (f.phaseNow() - 0.5) < 1.0e-6 && dist (atBeat6, anim::curvePoint (anim::shCircle, 0.75)) < 1.0e-5f,
               "the lap follows the tempo (4 bars at 150 bpm: 6.4 s), the free speed is laps per second, and Follow keeps to the song's bars while the host plays");

        anim::Animator bf, bk;
        anim::Settings bs = s;
        bs.sync = 0;  bs.speed = 1.0f;  bs.direction = anim::dirBackAndForth;
        anim::Settings ks = bs;
        ks.direction = anim::dirBackward;
        float worst = 0.0f;
        for (int i = 0; i < 200; ++i)
        {
            const auto there = bf.step (bs, 44100.0, n, 120.0, -1.0, -1, -1), back = bk.step (ks, 44100.0, n, 120.0, -1.0, -1, -1);
            if (i > 100) worst = jmax (worst, dist (there, back));                 // the second lap of Back and Forth is the backward lap
        }
        check (worst < 1.0e-5f, "Back and Forth goes forward one lap and back the next; Backward runs the other way");
    }

    {   // Freeze stops; Retrigger restarts at a note; Follow does not
        StarProcessor p;
        setParam (p, "anim_on", 1.0f);  setParam (p, "anim_shape", (float) anim::shEight);  setParam (p, "anim_speed", anim::speedKnobFor (1.0f));
        Player t (p);
        const auto moving = track (p, t, 0.4);
        setParam (p, "anim_mode", (float) anim::modeFreeze);
        const auto frozen = track (p, t, 1.0);
        float drift = 0.0f;
        for (const auto& q : frozen) drift = jmax (drift, dist (q, frozen.front()));
        check (dist (moving.front(), moving.back()) > 0.1f && is (drift, 0.0f) && dist (frozen.front(), moving.back()) < 0.02f,
               "Freeze stops the pad where it is, and it stays there");

        setParam (p, "anim_mode", (float) anim::modeRetrigger);
        track (p, t, 0.3);
        const auto before = p.getPadPosition();
        t.on (50);  t.run (oneBlock);
        const auto atNote = p.getPadPosition();
        const auto start = anim::curvePoint (anim::shEight, 0.0);
        const auto after = track (p, t, 0.2);
        std::cout << "      Retrigger: before the note the pad was " << String (dist (before, start), 3) << " from the curve's start; in the note's block " << String (dist (atNote, start), 6) << std::endl;
        check (dist (before, start) > 0.05f && dist (atNote, start) < 1.0e-6f && dist (after.back(), start) > 0.05f, "Retrigger restarts the curve at a note, and it runs on from there");

        setParam (p, "anim_mode", (float) anim::modeFollow);
        track (p, t, 0.37);
        const auto followBefore = p.getPadPosition();
        t.on (52);  t.run (oneBlock);
        check (dist (p.getPadPosition(), start) > 0.05f && dist (p.getPadPosition(), followBefore) < 0.05f, "Follow runs on through a note (one block's step from where it was)");
        setParam (p, "anim_on", 0.0f);  setParam (p, "xy_x", 0.25f);  setParam (p, "xy_y", 0.6f);
        t.run (oneBlock);
        const auto st = p.getStatus();
        check (! st.animating && is (st.padX, 0.25f) && is (st.padY, 0.6f), "with the animator off the pad stands at xy_x and xy_y (Status shows where it is)");
    }

    {   // store, die, save and load, presets, lock
        const auto temp = File::getSpecialLocation (File::tempDirectory).getChildFile ("skweepy_magpipes_a7_" + String (Time::getMillisecondCounter()));
        temp.createDirectory();
        StarProcessor p;
        p.setUserPresetFolder (temp);
        for (int m = 0; m < numMacro; ++m) setParam (p, pid::macro (m), 0.05f * (float) m);
        p.storePadCorner (2);
        bool stored = true;
        for (int m = 0; m < numMacro; ++m) stored = stored && std::abs (p.getPadCorner (2, m) - 0.05f * (float) m) < 1.0e-6f && is (p.getPadCorner (1, m), 0.0f);
        p.setPadLinked (3, true);  p.setPadLinked (9, true);
        Random rnd (7);
        p.randomPadCorner (1, rnd);
        int changed = 0;
        for (int m = 0; m < numMacro; ++m) if (! is (p.getPadCorner (1, m), 0.0f)) ++changed;
        check (stored && changed == 2 && p.getPadCorner (1, 3) > 0.0f && p.getPadCorner (1, 9) > 0.0f,
               "store puts the sixteen macro knobs into a corner; the die gives random values to the linked macros only");
        p.setPadCorner (0, 3, 0.125f);  p.setPadCorner (3, 15, 0.875f);

        const auto same = [] (StarProcessor& a, StarProcessor& b)
        {
            bool ok = a.getPadLinks() == b.getPadLinks();
            for (int c = 0; c < 4; ++c) for (int m = 0; m < numMacro; ++m) ok = ok && is (a.getPadCorner (c, m), b.getPadCorner (c, m));
            return ok;
        };
        MemoryBlock state;
        p.getStateInformation (state);
        StarProcessor b;  b.setStateInformation (state.getData(), (int) state.getSize());
        check (same (p, b) && b.getPadLinks() == ((1u << 3) | (1u << 9)), "the corners and the links survive a project save and load");
        check (p.saveUserPreset ("A7 Pad").wasOk(), "a user preset with corners and links saves");
        StarProcessor c;  c.setUserPresetFolder (temp);
        const bool loaded = c.loadUserPreset ("A7 Pad");
        check (loaded && same (p, c), "the corners and the links survive a user preset save and load");
        c.loadFactoryPreset (5);
        bool cleared = c.getPadLinks() == 0;
        for (int k = 0; k < 4; ++k) for (int m = 0; m < numMacro; ++m) cleared = cleared && is (c.getPadCorner (k, m), 0.0f);
        check (cleared, "a factory preset brings no corners and no links of its own");
        MemoryBlock plain;
        StarProcessor fresh;  fresh.getStateInformation (plain);
        const auto xml = AudioProcessor::getXmlFromBinary (plain.getData(), (int) plain.getSize());
        check (xml != nullptr && xml->getChildByName ("Pad") == nullptr, "a sound that does not use the pad saves no pad at all (what it saved before)");

        // Lock: the animator's settings stay through a preset load; the pad's position and the corners do not
        StarProcessor l;  l.setUserPresetFolder (temp);
        setParam (l, "anim_on", 1.0f);  setParam (l, "anim_shape", 7.0f);  setParam (l, "anim_sync", 4.0f);  setParam (l, "anim_lock", 1.0f);  setParam (l, "xy_x", 0.5f);
        l.loadFactoryPreset (5);
        const bool kept = getParam (l, "anim_on") > 0.5f && (int) std::lround (getParam (l, "anim_shape")) == 7 && (int) std::lround (getParam (l, "anim_sync")) == 4 && getParam (l, "anim_lock") > 0.5f;
        const bool padReset = is (getParam (l, "xy_x"), 0.0f);
        l.loadUserPreset ("A7 Pad");
        const bool keptUser = getParam (l, "anim_on") > 0.5f && (int) std::lround (getParam (l, "anim_shape")) == 7 && same (p, l);
        setParam (l, "anim_lock", 0.0f);
        l.loadFactoryPreset (5);
        const bool notKept = getParam (l, "anim_on") < 0.5f && (int) std::lround (getParam (l, "anim_shape")) == 0;
        check (kept && padReset && keptUser && notKept && ! l.isModified(),
               "Lock keeps the animator's settings through a factory or user preset load (the corners still come from the preset); without Lock they reset");
        temp.deleteRecursively();
    }
}

// ---- A8: variations and character -------------------------------------------------------------------------------------------------
namespace a8
{
    using mutate::Sound;
    // what one take sounds like, from a note held for `held` seconds and let go for `tail` seconds
    struct Feat
    {
        float level = -120.0f;         // dB, the held part
        float centroid = 0.0f;         // Hz, the held part
        float low = 0.0f;              // the share of the held part's strength under 300 Hz
        float flat = 0.0f;             // how much like noise the held part is: geometric over arithmetic mean of the power, 100 Hz..12 kHz
        float entropy = 0.0f;          // how spread the held part's strength is over 50 Hz..10 kHz (0..1): more partials, more spread
        float tail = 0.0f;             // the energy after the key is let go, over the energy while it is held (per second)
        float attackMs = 0.0f;         // when the level first reaches half its most
        float wobble = 0.0f;           // how much brightness and level move from frame to frame while held (after the first 150 ms)
    };
    inline AudioBuffer<float> play (StarProcessor& p, Player& t, int note, double held, double tail)
    {
        p.reset();  t.clear();
        t.on (note, 100);  t.run (held);  t.off (note);  t.run (tail);
        return t.out;
    }
    // the strengths of the bins of the frames from `from` to `to` (both channels), frames of 4096 half over one another
    inline std::vector<double> spectrum (const AudioBuffer<float>& a, int from, int to)
    {
        constexpr int frame = 4096, hop = 2048;
        std::vector<double> strength ((size_t) frame / 2, 0.0);
        std::vector<std::complex<double>> x ((size_t) frame);
        for (int c = 0; c < 2; ++c)
            for (int start = from; start + frame <= to; start += hop)
            {
                for (int i = 0; i < frame; ++i) x[(size_t) i] = a.getSample (c, start + i) * (0.5 - 0.5 * std::cos (MathConstants<double>::twoPi * i / frame));
                refFft (x);
                for (int k = 1; k < frame / 2; ++k) strength[(size_t) k] += std::abs (x[(size_t) k]);
            }
        return strength;
    }
    inline double energy (const AudioBuffer<float>& a, int from, int to)
    {
        double e = 0.0;
        for (int c = 0; c < 2; ++c) for (int i = from; i < to; ++i) e += (double) a.getSample (c, i) * a.getSample (c, i);
        return e;
    }
    inline Feat measure (const AudioBuffer<float>& a, double held)
    {
        Feat f;
        const int h = jmin (a.getNumSamples(), roundToInt (held * sr)), n = a.getNumSamples();
        const double eh = energy (a, 0, h), et = energy (a, h, n);
        f.level = eh > 1.0e-12 ? (float) (10.0 * std::log10 (eh / (2.0 * h))) : -120.0f;
        f.tail = eh > 1.0e-12 ? (float) ((et / jmax (1, n - h)) / (eh / h)) : 0.0f;
        const auto s = spectrum (a, 0, h);
        const double bin = sr / 4096.0;
        double sum = 0.0, weighted = 0.0, low = 0.0, logSum = 0.0, powSum = 0.0, eSum = 0.0;  int nFlat = 0;
        for (size_t k = 1; k < s.size(); ++k)
        {
            const double hz = (double) k * bin;
            sum += s[k];  weighted += s[k] * hz;
            if (hz < 300.0) low += s[k];
            if (hz >= 100.0 && hz <= 12000.0) { const double pw = s[k] * s[k] + 1.0e-20;  logSum += std::log (pw);  powSum += pw;  ++nFlat; }
            if (hz >= 50.0 && hz <= 10000.0) eSum += s[k];
        }
        f.centroid = sum > 0.0 ? (float) (weighted / sum) : 0.0f;
        f.low = sum > 0.0 ? (float) (low / sum) : 0.0f;
        f.flat = nFlat > 0 && powSum > 0.0 ? (float) (std::exp (logSum / nFlat) / (powSum / nFlat)) : 0.0f;
        double ent = 0.0;  int nEnt = 0;
        for (size_t k = 1; k < s.size(); ++k)
        {
            const double hz = (double) k * bin;
            if (hz < 50.0 || hz > 10000.0) continue;
            ++nEnt;
            if (eSum > 0.0 && s[k] > 0.0) { const double q = s[k] / eSum;  ent -= q * std::log (q); }
        }
        f.entropy = nEnt > 1 ? (float) (ent / std::log ((double) nEnt)) : 0.0f;
        // the level in 5 ms steps: when it first reaches half its most
        const int step = roundToInt (0.005 * sr);
        std::vector<double> env;
        for (int i = 0; i + step <= h; i += step) env.push_back (energy (a, i, i + step));
        double most = 0.0;  for (auto e : env) most = jmax (most, e);
        for (size_t i = 0; i < env.size(); ++i) if (env[i] >= 0.25 * most) { f.attackMs = (float) (i * 5.0);  break; }       // energy: half the level
        // frames of 1024 while held, after 150 ms: how far the log of the level and of the brightness spread
        constexpr int frame = 1024;
        std::vector<double> lv, br;
        std::vector<std::complex<double>> x ((size_t) frame);
        for (int start = roundToInt (0.15 * sr); start + frame <= h; start += frame / 2)
        {
            for (int i = 0; i < frame; ++i) x[(size_t) i] = (a.getSample (0, start + i) + a.getSample (1, start + i)) * (0.5 - 0.5 * std::cos (MathConstants<double>::twoPi * i / frame));
            refFft (x);
            double m = 0.0, w = 0.0;
            for (int k = 1; k < frame / 2; ++k) { const double v = std::abs (x[(size_t) k]);  m += v;  w += v * k; }
            if (m <= 1.0e-9) continue;
            lv.push_back (std::log (m));  br.push_back (std::log (w / m));
        }
        const auto spread = [] (const std::vector<double>& v)
        {
            if (v.size() < 2) return 0.0;
            double mean = 0.0;  for (auto q : v) mean += q;  mean /= (double) v.size();
            double var = 0.0;  for (auto q : v) var += (q - mean) * (q - mean);
            return std::sqrt (var / (double) v.size());
        };
        f.wobble = (float) (spread (lv) + spread (br));
        return f;
    }
    inline bool clean (const AudioBuffer<float>& a, float& peak)
    {
        peak = 0.0f;
        for (int c = 0; c < a.getNumChannels(); ++c)
            for (int i = 0; i < a.getNumSamples(); ++i)
            {
                const float x = a.getSample (c, i);
                if (! std::isfinite (x)) return false;
                peak = jmax (peak, std::abs (x));
            }
        return true;
    }
    inline std::vector<int> neverIndices()
    {
        std::vector<int> v;
        const auto& d = paramDefs();
        for (size_t i = 0; i < d.size(); ++i) if (mutate::neverMoves (d[i].id)) v.push_back ((int) i);
        return v;
    }
    inline bool keepsNever (const Sound& a, const Sound& b, const std::vector<int>& never)
    {
        for (int i : never) if (a.v[(size_t) i] < b.v[(size_t) i] || b.v[(size_t) i] < a.v[(size_t) i]) return false;
        return true;
    }
    inline int changed (const Sound& a, const Sound& b)   { return (int) a.changesFrom (b).size(); }
    inline String dbText (float x)                          { return String (x, 1) + " dB"; }
}

inline void varyChecks()
{
    std::cout << "---- A8: variations and character" << std::endl;
    using namespace a8;
    const auto never = neverIndices();
    StarProcessor bank;
    const int nPresets = (int) bank.getFactoryPresets().size();

    {   // the same seed, the same four; diversity 0, four equal sounds; amount 0, the sound itself
        const Sound base (bank.getFactoryPresets()[(size_t) (40 % nPresets)].values);
        const auto a = mutate::variations (base, 1234, { 0.7f, 0.6f, mutate::allGroups });
        const auto b = mutate::variations (base, 1234, { 0.7f, 0.6f, mutate::allGroups });
        const auto c = mutate::variations (base, 1235, { 0.7f, 0.6f, mutate::allGroups });
        bool same = true, differ = false, apart = true;
        for (int k = 0; k < 4; ++k) { same = same && a[(size_t) k] == b[(size_t) k];  differ = differ || a[(size_t) k] != c[(size_t) k];  apart = apart && a[(size_t) k] != base; }
        for (int k = 1; k < 4; ++k) apart = apart && a[(size_t) k] != a[0];
        StarProcessor p, q;
        p.loadFactoryPreset (40 % nPresets);  q.loadFactoryPreset (40 % nPresets);
        p.makeVariations (99, 0.8f, 0.5f);  q.makeVariations (99, 0.8f, 0.5f);
        bool sameProc = p.hasVariations();
        for (int k = 0; k < 4; ++k)
        {
            const auto x = p.getVariation (k), y = q.getVariation (k);
            sameProc = sameProc && ! x.empty() && x.size() == y.size();
            for (size_t i = 0; sameProc && i < x.size(); ++i) sameProc = x[i].first == y[i].first && a7::is (x[i].second, y[i].second);
        }
        check (same && differ && apart && sameProc, "Vary: the same seed, amount and diversity give the same four sounds (in StarMutate and through the processor); another seed gives others; the four differ from each other and from the original");

        const auto z = mutate::variations (base, 77, { 0.8f, 0.0f, mutate::allGroups });
        const auto none = mutate::variations (base, 77, { 0.0f, 1.0f, mutate::allGroups });
        bool equal = z[0] != base, still = true;
        for (int k = 1; k < 4; ++k) equal = equal && z[(size_t) k] == z[0];
        for (int k = 0; k < 4; ++k) still = still && none[(size_t) k] == base;
        // and the four equal sounds sound the same
        const auto t0 = a3::take ([&z] (StarProcessor& r) { r.setSound (z[0]); }, a3::note (48, 0.2));
        const auto t3 = a3::take ([&z] (StarProcessor& r) { r.setSound (z[3]); }, a3::note (48, 0.2));
        check (equal && still && a3::diff (t0, t3) < 1.0e-6f, "Vary: diversity 0 gives four equal sounds (and they sound the same); amount 0 gives the original four times");

        // more amount, more change; the groups keep to themselves
        int small = 0, big = 0;
        bool groupsOk = true;
        for (juce::uint32 seed = 1; seed <= 20; ++seed)
        {
            small += changed (mutate::variation (base, seed, 0, { 0.15f, 1.0f, mutate::allGroups }), base);
            big += changed (mutate::variation (base, seed, 0, { 1.0f, 1.0f, mutate::allGroups }), base);
            const auto fxOnly = mutate::variation (base, seed, 0, { 1.0f, 1.0f, mutate::gFx });
            for (const auto& [id, v] : fxOnly.changesFrom (base)) groupsOk = groupsOk && id.startsWith ("fx");
            const auto filterOnly = mutate::variation (base, seed, 0, { 1.0f, 1.0f, mutate::gFilter });
            for (const auto& [id, v] : filterOnly.changesFrom (base)) groupsOk = groupsOk && (id.startsWith ("fil_") || id.startsWith ("ins"));
        }
        check (big > small && small > 0 && groupsOk, "Vary: a bigger amount moves more (" + String (small) + " parameter moves at 15 %, " + String (big) + " at 100 %, over 20 seeds); with only Effects (or only Filter) ticked nothing else moves");
    }

    {   // 10 presets x 100 seeds x 4 variations at full amount and diversity: each one sounds, stays finite and under full scale,
        // and leaves what Vary never moves alone. Short notes (40 ms and 10 ms of release), one plug-in per preset.
        const auto started = std::chrono::steady_clock::now();
        constexpr double held = 0.04, tail = 0.01;
        int sounded = 0, total = 0, cleanCount = 0, kept = 0, audible = 0;
        float quietest = 0.0f, loudest = -200.0f, peakMost = 0.0f;
        String quietWhere, loudWhere;
        for (int n = 0; n < 10; ++n)
        {
            const int index = (n * nPresets) / 10 + 3;
            StarProcessor p;  Player t (p);
            p.loadFactoryPreset (index);
            const Sound base = p.getSound();
            const auto ref = play (p, t, 48, held, tail);
            const float refDb = measure (ref, held).level;
            for (juce::uint32 seed = 1; seed <= 100; ++seed)
            {
                const auto four = mutate::variations (base, seed * 7919u + (juce::uint32) index, { 1.0f, 1.0f, mutate::allGroups });
                for (int k = 0; k < 4; ++k)
                {
                    ++total;
                    const auto& v = four[(size_t) k];
                    kept += keepsNever (v, base, never) ? 1 : 0;
                    p.setSound (v);
                    const auto take = play (p, t, 48, held, tail);
                    float peak = 0.0f;
                    const bool fin = clean (take, peak);
                    const float level = measure (take, held).level, db = level - refDb;
                    peakMost = jmax (peakMost, peak);
                    if (fin && peak < 1.0f) ++cleanCount;
                    if (fin && level > -60.0f) ++sounded;
                    if (a3::diff (take, ref) > a3::heard) ++audible;
                    const auto where = [&] { return String (bank.getFactoryPresets()[(size_t) index].name) + " seed " + String (seed) + " #" + String (k + 1); };
                    if (db < quietest) { quietest = db;  quietWhere = where(); }
                    if (db > loudest)  { loudest = db;  loudWhere = where(); }
                }
            }
        }
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - started).count();
        check (sounded == total && cleanCount == total && kept == total,
               "Vary: 10 presets x 100 seeds x 4 variations at full amount and diversity all sound (" + String (sounded) + " / " + String (total) + " above -60 dB), are finite and under full scale ("
               + String (cleanCount) + ", highest peak " + String (peakMost, 3) + "), and never touch the master, voices, pitch, wind, macros, performers, routing, pad or animator ("
               + String (kept) + ")");
        // the first 40 ms of a slow pad is mostly its attack, so this window is wide
        check (loudest < 15.0f && quietest > -24.0f && audible * 10 >= total * 9,
               "Vary: and their first 40 ms stay near the original's (from " + dbText (quietest) + ", " + quietWhere + ", to +" + dbText (loudest) + ", " + loudWhere + ") while " + String (audible) + " of "
               + String (total) + " are heard to differ (" + String (secs, 1) + " s)");
    }

    {   // the character controls: each moves its feature the right way on four sounds (Init and three factory presets)
        const int presets[] = { -1, 120 % nPresets, 210 % nPresets, 271 % nPresets };
        const double held = 0.6, tail = 0.6;
        String firstWrong;
        bool allOk = true, allKept = true;
        for (int c = 0; c < mutate::numCharacters; ++c)
        {
            String line;
            for (int pi : presets)
            {
                Feat f[3];
                for (int s = 0; s < 3; ++s)                     // a new plug-in for each, so the same sound gives the same take
                {
                    StarProcessor p;
                    if (pi >= 0) p.loadFactoryPreset (pi);
                    const Sound base = p.getSound();
                    p.setCharacter (c, (float) (s - 1));
                    allKept = allKept && keepsNever (p.getSound(), base, never);
                    Player t (p);
                    f[s] = measure (play (p, t, 48, held, tail), held);
                }
                // the feature each one moves, and how much more (or less) at +1 than at 0 counts
                const auto pick = [c] (const Feat& x, int which) -> float
                {
                    switch (c)
                    {
                        case mutate::chBrightness:  return x.centroid;
                        case mutate::chThin:        return -x.low;
                        case mutate::chHaze:        return which == 0 ? x.flat : x.tail;
                        case mutate::chWobble:      return x.wobble;
                        case mutate::chBloom:       return which == 0 ? x.attackMs : x.tail;
                        case mutate::chComplexity:  return x.entropy;
                        default:                    return 0.0f;
                    }
                };
                const int features = c == mutate::chHaze || c == mutate::chBloom ? 2 : 1;
                for (int w = 0; w < features; ++w)
                {
                    const float down = pick (f[0], w), mid = pick (f[1], w), up = pick (f[2], w);
                    const float margin = 0.02f * jmax (std::abs (mid), 1.0e-3f);
                    const bool downCounts = ! (c == mutate::chHaze && w == 0);     // a drier reverb can make the held part look more like noise
                    const bool ok = up > mid + margin && (down <= mid + margin || ! downCounts);
                    allOk = allOk && ok;
                    line << (line.isEmpty() ? "" : ", ") << (ok ? "" : "WRONG ") << String (down, 3) << " < " << String (mid, 3) << " < " << String (up, 3);
                }
            }
            std::cout << "      " << mutate::characterName (c) << ": " << line << std::endl;
            if (! allOk && firstWrong.isEmpty()) firstWrong = mutate::characterName (c);
        }
        check (allOk, "Character: at -1, 0 and +1 on Init and three factory presets, Brightness raises the spectrum's centre, Thin the share above 300 Hz, Haze the noise and the tail,"
                      " Wobble the movement while held, Bloom the attack time and the tail, Complexity the spread of the spectrum (and -1 never raises them)" + (firstWrong.isEmpty() ? String() : " (first wrong: " + firstWrong + ")"));
        check (allKept, "Character: the six moves never touch the master, voices, pitch, wind, macros, performers, routing, pad or animator");
    }

    {   // every character at -1 and +1, and all six at once either way, on the same ten presets: each sounds, finite and under full scale
        int total = 0, good = 0;
        float peakMost = 0.0f;
        String bad;
        for (int n = 0; n < 10; ++n)
        {
            const int index = (n * nPresets) / 10 + 3;
            StarProcessor p;  Player t (p);
            p.loadFactoryPreset (index);
            const Sound base = p.getSound();
            for (int c = 0; c <= mutate::numCharacters; ++c)
                for (float a : { -1.0f, 1.0f })
                {
                    std::array<float, mutate::numCharacters> am {};
                    for (int w = 0; w < mutate::numCharacters; ++w) am[(size_t) w] = (c == mutate::numCharacters || c == w) ? a : 0.0f;
                    p.setSound (mutate::withCharacter (base, am));
                    const auto take = play (p, t, 48, 0.15, 0.05);
                    float peak = 0.0f;
                    const bool ok = clean (take, peak) && peak < 1.0f && measure (take, 0.15).level > -60.0f;
                    peakMost = jmax (peakMost, peak);
                    ++total;  good += ok ? 1 : 0;
                    if (! ok && bad.isEmpty()) bad = String (bank.getFactoryPresets()[(size_t) index].name) + " " + (c < mutate::numCharacters ? mutate::characterName (c) : "all six") + " " + String (a, 0);
                }
        }
        check (good == total, "Character: each move at -1 and +1, and all six at once either way, on ten presets: all " + String (good) + " / " + String (total)
                              + " sound, finite and under full scale (highest peak " + String (peakMost, 3) + ")" + (bad.isEmpty() ? String() : " (first wrong: " + bad + ")"));
    }

    {   // the processor: one audition is one undo step; the original comes back; keep; a preset load starts again; the pad stays
        StarProcessor p;
        p.loadFactoryPreset (40 % nPresets);
        p.setPadCorner (2, 3, 0.7f);  p.setPadLinked (3, true);
        const int padRev = p.getPadRevision();
        const Sound original = p.getSound();
        p.undoManager.clearUndoHistory();
        p.makeVariations (5, 0.8f, 0.7f);
        const bool nothingYet = p.getSound() == original && ! p.undoManager.canUndo() && p.getAuditioned() == -1;
        const auto soundOf = [&p] (int k) { Sound s = p.getSound();  for (const auto& [id, v] : p.getVariation (k)) s.set (id, v);  return s; };
        const Sound v1 = soundOf (0), v2 = soundOf (1), v3 = soundOf (2);
        const auto near = [&p] (const Sound& s) { const auto now = p.getSound();  for (size_t i = 0; i < s.v.size(); ++i) if (std::abs (now.v[i] - s.v[i]) > 1.0e-4f * (1.0f + std::abs (s.v[i]))) return false;  return true; };
        p.auditionVariation (0);
        const bool heard1 = near (v1) && p.getAuditioned() == 0 && p.undoManager.canUndo();
        p.undoManager.undo();
        const bool back = near (original) && p.getAuditioned() == -1;
        p.undoManager.redo();
        const bool again = near (v1) && p.getAuditioned() == 0;
        p.auditionVariation (1);
        p.auditionVariation (2);
        const bool heard3 = near (v3) && p.getAuditioned() == 2;
        p.undoManager.undo();
        const bool to2 = near (v2) && p.getAuditioned() == 1;
        p.undoManager.undo();
        const bool to1 = near (v1) && p.getAuditioned() == 0;
        p.undoManager.undo();
        const bool to0 = near (original) && p.getAuditioned() == -1;
        check (nothingYet && heard1 && back && again && heard3 && to2 && to1 && to0,
               "Vary: making variations changes nothing; each audition is one UNDO step (variation 1, UNDO gives the original, REDO variation 1; 2 then 3, three UNDOs walk back through 2 and 1 to the original)");

        // a knob the variations do not move keeps what you did; auditioning the original is a step too
        p.auditionVariation (3);
        setParam (p, "master", -3.0f);
        p.auditionVariation (-1);
        const bool masterKept = std::abs (getParam (p, "master") + 3.0f) < 1.0e-4f && p.getAuditioned() == -1;
        p.undoManager.undo();
        const bool undoneBack = p.getAuditioned() == 3;
        p.auditionVariation (1);
        p.keepVariation();
        Sound v2master = v2;
        v2master.set ("master", -3.0f);
        const bool keptIt = ! p.hasVariations() && near (v2master) && p.getAuditioned() == -2;
        p.makeVariations (6, 0.5f, 0.5f);
        p.auditionVariation (2);
        p.auditionVariation (-1);
        const bool fromKept = near (v2master);
        bool padSame = p.getPadRevision() == padRev && a7::is (p.getPadCorner (2, 3), 0.7f) && p.isPadLinked (3);
        check (masterKept && undoneBack && keptIt && fromKept && padSame,
               "Vary: a parameter the variations never move keeps your change through an audition; the original is one UNDO step too; Keep drops the four and the next ones start from the kept sound; the pad's corners and links stay");

        // the character knobs: back to 0 gives the sound exactly; after a knob is turned by hand the next move starts from there
        StarProcessor c;
        c.loadFactoryPreset (40 % nPresets);
        const Sound start = c.getSound();
        c.setCharacter (mutate::chBrightness, 0.5f);
        c.setCharacter (mutate::chHaze, 0.7f);
        const bool movedIt = c.getSound() != start && a7::is (c.getCharacter (mutate::chBrightness), 0.5f);
        c.setCharacter (mutate::chBrightness, 0.0f);
        c.setCharacter (mutate::chHaze, 0.0f);
        const bool exact = c.getSound() == start;
        c.setCharacter (mutate::chBrightness, 0.4f);
        const float opened = getParam (c, pid::fil ("cutoff"));
        setParam (c, pid::fil ("cutoff"), 500.0f);                                    // by hand
        c.setCharacter (mutate::chBrightness, 0.5f);                                  // 0.1 more: 0.3 octave up from 500 Hz
        const float now = getParam (c, pid::fil ("cutoff"));
        const bool fromHand = c.getSound().on (pid::fil ("on")) ? std::abs (now - 500.0f * std::exp2 (0.3f)) < 2.0f : true;
        c.loadFactoryPreset (41 % nPresets);
        const bool reset = a7::is (c.getCharacter (mutate::chBrightness), 0.0f) && ! c.hasVariations();
        check (movedIt && exact && fromHand && reset && opened > 0.0f,
               "Character: the knobs move the sound and back to 0 give it exactly; after a knob is turned by hand the next move starts from there (500 Hz -> " + String (now, 1)
               + " Hz for 0.1 more); a preset load puts them back to 0 and drops the variations");
    }
}

// ---- A9: sounds from an audio file (StarMatch.h) --------------------------------------------------------------------------------
// --features out.h: every factory preset measured the way StarMatch.h measures a recording, written as StarPresetFeatures.h
inline int writePresetFeatures (const File& file)
{
    const auto presets = presets::factory();
    auto engine = std::make_unique<Engine>();
    const auto t0 = Time::getMillisecondCounterHiRes();
    String body;
    body << "// Written by skweepy_magpipes_check --features: do not edit by hand.\n"
         << "// Each factory preset played at MIDI note " << match::testNote << " (velocity 100) for " << match::testHold << " s, measured over "
         << match::testLength << " s at " << (int) match::renderRate << " Hz.\n"
         << "// One row per preset, in the bank's order: the numbers StarMatch.h's analyse() gives (see its Feature list).\n"
         << "#pragma once\n\nnamespace skweepy::star::match::stored\n{\n"
         << "inline constexpr int version = " << match::analysisVersion << ";\n"
         << "inline constexpr int count = " << (int) presets.size() << ";\n"
         << "inline constexpr int width = " << (int) match::numFeatures << ";\n"
         << "inline const char* const names[] = {\n";
    for (const auto& pr : presets) body << "    \"" << String (pr.name).replace ("\\", "\\\\").replace ("\"", "\\\"") << "\",\n";
    body << "};\ninline const float values[] = {\n";
    int bad = 0;
    for (size_t i = 0; i < presets.size(); ++i)
    {
        const auto a = match::measurePreset (*engine, presets[i]);
        if (! a.ok()) { ++bad;  std::cout << "preset " << (int) i << " " << presets[i].name << ": " << a.message << std::endl; }
        body << "    ";
        for (int k = 0; k < match::numFeatures; ++k) body << String (a.f[(size_t) k], 5) << "f,";
        body << "   // " << (int) i << " " << String (presets[i].name).replace ("\\", "/") << "\n";
    }
    body << "};\n} // namespace skweepy::star::match::stored\n";
    file.deleteFile();
    if (! file.replaceWithText (body)) { std::cerr << "cannot write " << file.getFullPathName() << std::endl;  return 1; }
    std::cout << "wrote " << file.getFullPathName() << ": " << (int) presets.size() << " presets, " << (int) match::numFeatures << " numbers each, in "
              << String ((Time::getMillisecondCounterHiRes() - t0) / 1000.0, 1) << " s" << (bad > 0 ? ", " + String (bad) + " could not be measured" : String()) << std::endl;
    return 0;
}

namespace a9
{
    // a factory preset through the plug-in (the processor, at 48 kHz): `note` held testHold seconds, testLength in all
    inline AudioBuffer<float> playPreset (StarProcessor& p, int index, int note = match::testNote)
    {
        p.loadFactoryPreset (index);
        Player t (p);
        t.on (note, 100);  t.run (match::testHold);  t.off (note);  t.run (match::testLength - match::testHold);
        return t.out;
    }
    inline bool writeAudio (const File& f, const AudioBuffer<float>& b, double rate, bool flac = false)
    {
        f.deleteFile();
        std::unique_ptr<AudioFormat> format;
        if (flac) format = std::make_unique<FlacAudioFormat>();
        else      format = std::make_unique<WavAudioFormat>();
        auto stream = std::make_unique<FileOutputStream> (f);
        if (! stream->openedOk()) return false;
        std::unique_ptr<AudioFormatWriter> w (format->createWriterFor (stream.get(), rate, (unsigned int) b.getNumChannels(), flac ? 24 : 24, {}, 0));
        if (w == nullptr) return false;
        stream.release();
        return w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    }
    // a band-limited saw at `hz` with an amplitude curve, mono, `seconds` long at 48 kHz
    inline AudioBuffer<float> saw (float hz, double seconds, const std::function<float (double)>& amp)
    {
        const int n = (int) (seconds * sr);
        AudioBuffer<float> b (2, n);
        for (int i = 0; i < n; ++i)
        {
            const double t = i / sr;
            float x = 0.0f;
            for (int h = 1; h * hz < 8000.0f; ++h) x += (float) (std::sin (6.283185307179586 * h * hz * t) / h);
            b.setSample (0, i, 0.3f * amp (t) * x);
        }
        b.copyFrom (1, 0, b, 0, 0, n);
        return b;
    }
    inline bool waitFor (StarProcessor& p, int revision, double seconds)
    {
        const auto until = Time::getMillisecondCounterHiRes() + seconds * 1000.0;
        while (Time::getMillisecondCounterHiRes() < until)
        {
            if (p.getFromAudioRevision() != revision && ! p.isMakingFromAudio()) return true;
            Thread::sleep (5);
        }
        return false;
    }
    // what the plug-in makes of a sound: a held note of 1.2 s and 0.6 s of release
    struct Heard { float peak = 0.0f, rms = 0.0f;  bool finite = true; };
    inline Heard hear (StarProcessor& p, int note)
    {
        Player t (p);
        t.on (note, 100);  t.run (1.2);  t.off (note);  t.run (0.6);
        return { t.peak(), t.out.getRMSLevel (0, 0, t.out.getNumSamples()), t.finite() };
    }
}

inline void fromAudioChecks()
{
    using namespace a9;
    using mutate::Sound;
    const auto t0 = Time::getMillisecondCounterHiRes();
    const auto dir = File::getSpecialLocation (File::tempDirectory).getChildFile ("skweepy_magpipes_a9_" + String (Time::getMillisecondCounter()));
    dir.createDirectory();
    StarProcessor bank;
    const auto& factory = bank.getFactoryPresets();
    const int n = (int) factory.size();

    // the stored measurements belong to these presets and to this analysis, and three of them measure the same again
    {
        auto engine = std::make_unique<Engine>();
        float worst = 0.0f;
        for (int i : { 0, n / 2, n - 1 })
        {
            const auto a = match::measurePreset (*engine, factory[(size_t) i]);
            const auto st = match::storedFeatures (i);
            for (int k = 0; k < match::numFeatures; ++k) worst = jmax (worst, std::abs (a.f[(size_t) k] - st[(size_t) k]));
        }
        check (match::tableIsCurrent (factory) && worst < 1.0e-3f,
               "From audio: StarPresetFeatures.h holds " + String (match::stored::count) + " presets x " + String (match::stored::width) + " numbers for this bank and this analysis, and presets 1, "
               + String (n / 2 + 1) + " and " + String (n) + " measure the same again (largest difference " + String (worst, 6) + ")");
    }

    // the range: inside the file and at most 4 s
    {
        const auto a = match::limitRange (0.0, 10.0, 600.0), b = match::limitRange (5.0, 1.0, 600.0), c = match::limitRange (2.0, 9.0, 600.0, true),
                   d = match::limitRange (590.0, 620.0, 600.0), e = match::limitRange (-3.0, 2.0, 1.5);
        const auto is = [] (const match::Range& r, double s0, double e0) { return std::abs (r.start - s0) < 1.0e-9 && std::abs (r.end - e0) < 1.0e-9; };
        check (is (a, 0.0, 4.0) && is (b, 1.0, 5.0) && is (c, 5.0, 9.0) && is (d, 590.0, 594.0) && is (e, 0.0, 1.5),
               "From audio: the range stays inside the file and at most 4 s long (0-10 s -> 0-4; 5-1 -> 1-5; 2-9 keeping the end -> 5-9; 590-620 of 600 -> "
               + String (d.start, 0) + "-" + String (d.end, 0) + "; -3-2 of 1.5 -> " + String (e.start, 1) + "-" + String (e.end, 1) + ")");
    }

    // a rendered test file of a factory preset loads, as WAV and as FLAC; a 10 minute file gives only the 4 s asked for
    StarProcessor player;
    const int testPreset = 40 % n;
    {
        const auto audio = playPreset (player, testPreset);
        const auto wav = dir.getChildFile ("preset.wav"), flac = dir.getChildFile ("preset.flac");
        const bool written = writeAudio (wav, audio, sr) && writeAudio (flac, audio, sr, true);
        const auto cw = match::readClip (wav, 0.0, 100.0), cf = match::readClip (flac, 0.5, 1.5);
        float diff = 0.0f;
        for (int i = 0; i < jmin (cw.size(), audio.getNumSamples()); ++i) diff = jmax (diff, std::abs (cw.left[(size_t) i] - audio.getSample (0, i)), std::abs (cw.right[(size_t) i] - audio.getSample (1, i)));
        const auto noFile = match::readClip (dir.getChildFile ("not there.wav"), 0.0, 1.0);
        check (written && cw.ok() && cf.ok() && std::abs (cw.rate - sr) < 0.5 && cw.size() == audio.getNumSamples() && diff < 1.0e-5f
                   && std::abs (cf.seconds() - 1.0) < 0.001 && std::abs (cw.fileSeconds - match::testLength) < 0.01 && ! noFile.ok() && noFile.error.isNotEmpty(),
               "From audio: a rendered test file of preset " + String (testPreset + 1) + " loads as WAV (" + String (cw.seconds(), 2) + " s, " + String ((int) cw.rate) + " Hz, within "
               + String (diff, 7) + ") and as FLAC (0.5-1.5 s gives " + String (cf.seconds(), 3) + " s); a missing file says \"" + noFile.error + "\"");

        AudioBuffer<float> long10 (1, 600 * 8000);
        for (int i = 0; i < long10.getNumSamples(); ++i) long10.setSample (0, i, 0.25f * (float) std::sin (6.283185307 * 220.0 * i / 8000.0));
        const auto longFile = dir.getChildFile ("ten minutes.wav");
        const bool longWritten = writeAudio (longFile, long10, 8000.0);
        const auto lc = match::readClip (longFile, 300.0, 600.0);
        check (longWritten && lc.ok() && std::abs (lc.seconds() - 4.0) < 0.001 && std::abs (lc.range.start - 300.0) < 1.0e-9 && std::abs (lc.fileSeconds - 600.0) < 0.01
                   && std::abs (match::fileSeconds (longFile) - 600.0) < 0.01,
               "From audio: from a 10 minute file, 300-600 s reads only " + String (lc.seconds(), 3) + " s (the 4 s limit)");
    }

    // the nearest match for a rendered factory preset is that preset, or among the five nearest (30 presets across the bank)
    {
        int first = 0, top5 = 0, tried = 0;
        String missed;
        for (int slot = 0; slot < 30; ++slot)
        {
            const int index = (slot * n) / 30 + 3 * (slot % 3);
            if (index >= n) continue;
            const auto audio = playPreset (player, index);
            const auto f = dir.getChildFile ("near.wav");
            writeAudio (f, audio, sr);
            const auto a = match::analyse (match::readClip (f, 0.0, 10.0));
            const auto near = match::nearest (a.f, 5);
            ++tried;
            if (! near.empty() && near[0].preset == index) ++first;
            bool in = false;
            for (const auto& nb : near) in = in || nb.preset == index;
            if (in) ++top5;
            else missed << " " << (index + 1) << " (" << String (factory[(size_t) index].name) << " -> " << (near.empty() ? String ("none") : String (factory[(size_t) near[0].preset].name)) << ")";
        }
        check (tried == 30 && top5 >= 24,
               "From audio: a factory preset rendered to a file and fed back in finds itself first for " + String (first) + " of " + String (tried) + ", and among the five nearest for "
               + String (top5) + " (24 needed)" + (missed.isNotEmpty() ? "; not found:" + missed : String()));
    }

    // four sounds from a rendered preset: they all sound, are finite and under full scale, and each is closer than Init and
    // than a preset from far down the list; loading one is one UNDO step and leaves the player's settings alone
    {
        StarProcessor p;
        const int src = 150 % n;
        const auto f = dir.getChildFile ("source.wav");
        writeAudio (f, playPreset (player, src), sr);
        p.loadFactoryPreset (7 % n);
        // the player's own settings, which a sound from audio must not change
        setParam (p, "master", -4.5f);
        setParam (p, "voices", 3.0f);
        setParam (p, pid::macro (0), 0.7f);
        setParam (p, "lufs_trim", 2.0f);
        setParam (p, "xy_x", 0.3f);
        p.setPadCorner (1, 2, 0.6f);
        p.setPadLinked (2, true);
        const int padRev = p.getPadRevision();
        const auto before = p.getSound();
        const int rev = p.getFromAudioRevision();
        const auto started = Time::getMillisecondCounterHiRes();
        p.makeFromAudio (f, 0.0, 10.0, { 0.0f, 0.5f, 7u });
        const bool returnedAtOnce = Time::getMillisecondCounterHiRes() - started < 50.0 && p.isMakingFromAudio();
        const bool finished = waitFor (p, rev, 60.0);
        const double took = Time::getMillisecondCounterHiRes() - started;
        const auto r = p.getFromAudioResult();
        const bool untouched = p.getSound() == before;            // the worker writes nothing
        bool allSound = r.ok, kept = true, oneStep = true, closer = true, distinct = false;
        String levels, names;
        auto engine = std::make_unique<Engine>();
        const auto target = match::analyse (match::readClip (f, 0.0, 10.0));
        const double length = jmin (match::maxSeconds, jmax (0.3, target.seconds - target.onset)), hold = jlimit (0.05, length, target.noteOff - target.onset);
        const auto distanceOf = [&] (const Sound& s, int key)
        {
            std::vector<float> l, rr;
            match::render (*engine, s, key, hold, length, match::renderRate, l, rr);
            return match::distance (target.f, match::analyse (l.data(), rr.data(), (int) l.size(), match::renderRate).f);
        };
        const int far = r.nearest.empty() ? 0 : (r.nearest[0].preset + n / 2) % n;
        for (int k = 0; k < match::numVariants && r.ok; ++k)
        {
            const auto& v = r.variant[(size_t) k];
            const auto mid = p.getSound();
            p.auditionFromAudio (k);
            const auto now = p.getSound();
            for (int i = 0; i < now.size(); ++i)
            {
                const bool keep = match::keeps (i);
                if (keep && std::abs (now.v[(size_t) i] - before.v[(size_t) i]) > 1.0e-6f) kept = false;
                if (! keep && std::abs (now.v[(size_t) i] - v.sound.v[(size_t) i]) > 1.0e-3f * (1.0f + std::abs (v.sound.v[(size_t) i]))) kept = false;
            }
            kept = kept && p.getFromAudioAuditioned() == k && p.getPadRevision() == padRev && p.isPadLinked (2);
            const auto h = hear (p, v.playNote);
            allSound = allSound && h.finite && h.rms > 1.0e-4f && h.peak < 1.0f;
            levels << (k > 0 ? ", " : "") << String (Decibels::gainToDecibels (h.peak), 1);
            names << (k > 0 ? ", " : "") << v.presetName;
            if (k > 0 && v.sound != r.variant[0].sound) distinct = true;
            p.undoManager.undo();
            oneStep = oneStep && p.getSound() == mid;
            p.auditionFromAudio (k);
            const float dInit = distanceOf (Sound(), v.playNote), dFar = distanceOf (Sound (factory[(size_t) far].values), v.playNote);
            closer = closer && v.distance < dInit && v.distance < dFar;
            if (k == 0) names << " (" << String (v.distance, 2) << " against Init " << String (dInit, 2) << " and " << String (factory[(size_t) far].name) << " " << String (dFar, 2) << ")";
        }
        check (finished && r.ok && returnedAtOnce && untouched,
               "From audio: making sounds from a rendered preset (" + String (factory[(size_t) src].name) + ") runs on the worker: the call returns at once, the sound is not touched while it works, and it ends in "
               + String (took / 1000.0, 2) + " s (" + String (r.renders) + " renders): " + r.message);
        check (allSound && distinct,
               "From audio: the four sounds all sound, are finite and under full scale (peaks " + levels + " dB) and are not all the same: " + names);
        check (closer, "From audio: each of the four is closer to the file than Init and than a preset from far down the list");
        check (kept && oneStep,
               "From audio: loading one is one UNDO step and leaves the master level, voices, macros, loudness controls, pad and animator as they were; everything else is the sound made");
    }

    // a pluck gives a short sustain, a pad a slow attack; Match to Imagine and Diversity do what they say; the same seed gives the same
    {
        const auto pluck = saw (110.0f, 2.0, [] (double t) { return (float) std::exp (-t / 0.18); });
        const auto pad = saw (220.0f, 3.0, [] (double t) { return (float) jmin (1.0, t / 0.6); });
        const auto ap = match::analyse (pluck.getReadPointer (0), pluck.getReadPointer (1), pluck.getNumSamples(), sr);
        const auto aq = match::analyse (pad.getReadPointer (0), pad.getReadPointer (1), pad.getNumSamples(), sr);
        const auto rp = match::make (ap, factory, { 0.0f, 0.0f, 1u });
        const auto rq = match::make (aq, factory, { 0.0f, 0.0f, 1u });
        const float sus = rp.ok ? rp.variant[0].sound.get ("amp_sustain") : 1.0f;
        const float att = rq.ok ? rq.variant[0].sound.get ("amp_attack") : 0.0f;
        const bool same4 = rp.ok && rp.variant[1].sound == rp.variant[0].sound && rp.variant[3].sound == rp.variant[0].sound;
        check (rp.ok && rq.ok && sus < 0.2f && att > 100.0f && rp.note == 45 && rq.note == 57,
               "From audio: a plucked saw at 110 Hz (note 45) gives sustain " + String (sus * 100.0f, 1) + " % (under 20 %) from " + rp.variant[0].presetName + "; a slow saw pad at 220 Hz (note 57) gives an attack of "
               + String (roundToInt (att)) + " ms (over 100) from " + rq.variant[0].presetName + "; pitches found: " + match::noteName (rp.note) + ", " + match::noteName (rq.note));
        const auto again = match::make (ap, factory, { 0.0f, 0.0f, 1u });
        const auto wide = match::make (ap, factory, { 0.8f, 1.0f, 5u });
        bool apart = wide.ok, sameAgain = again.ok;
        for (int k = 0; k < match::numVariants; ++k)
        {
            sameAgain = sameAgain && again.variant[(size_t) k].sound == rp.variant[(size_t) k].sound;
            for (int j = 0; j < k; ++j) apart = apart && wide.variant[(size_t) k].sound != wide.variant[(size_t) j].sound;
        }
        check (same4 && sameAgain && apart && wide.variant[3].preset != wide.variant[0].preset,
               "From audio: at Match with diversity 0 the four are the same sound; the same seed gives the same four; towards Imagine with diversity 1 all four differ and start from different presets ("
               + wide.variant[0].presetName + ", " + wide.variant[1].presetName + ", " + wide.variant[2].presetName + ", " + wide.variant[3].presetName + ")");
    }

    // silence, noise, 20 ms and a sound that is too quiet return with a plain message (noise makes sounds)
    {
        std::vector<float> silence (48000, 0.0f), shortOne (960), noise (96000);
        Random rnd (3);
        for (auto& x : shortOne) x = rnd.nextFloat() - 0.5f;
        for (auto& x : noise) x = 0.6f * (rnd.nextFloat() - 0.5f);
        const auto rs = match::make (match::analyse (silence.data(), nullptr, 48000, sr), factory, {});
        const auto rt = match::make (match::analyse (shortOne.data(), nullptr, 960, sr), factory, {});
        const auto rn = match::make (match::analyse (noise.data(), nullptr, 96000, sr), factory, { 0.0f, 0.0f, 1u });
        check (! rs.ok && rs.message.isNotEmpty() && ! rt.ok && rt.message.isNotEmpty() && rn.ok && rn.note < 0,
               "From audio: silence says \"" + rs.message + "\"; 20 ms says \"" + rt.message + "\"; white noise makes sounds without a pitch (from " + (rn.ok ? rn.variant[0].presetName : String ("-")) + ")");
    }

    // cancel works; a new job while one runs replaces it; the worker never touches the audio thread
    {
        StarProcessor p;
        p.loadFactoryPreset (20 % n);
        const auto f = dir.getChildFile ("source.wav");
        const auto before = p.getSound();
        // the plug-in's sound while nothing runs, and again while the worker works: the same, sample for sample
        Player quiet (p);
        quiet.on (48);  quiet.run (0.8);
        int rev = p.getFromAudioRevision();
        p.makeFromAudio (f, 0.0, 10.0, { 0.0f, 1.0f, 11u });
        const bool busyWhile = p.isMakingFromAudio();
        Player busy (p);
        busy.on (48);  busy.run (0.8);
        const bool stillBusy = p.isMakingFromAudio();
        const bool sameWhile = sameSamples (quiet.out, busy.out);
        const auto worker = p.getFromAudioThreadId();
        p.cancelFromAudio();
        const auto cancelledAt = Time::getMillisecondCounterHiRes();
        const bool stopped = waitFor (p, rev, 10.0);
        const double stopMs = Time::getMillisecondCounterHiRes() - cancelledAt;
        const auto rc = p.getFromAudioResult();
        check (busyWhile && stillBusy && sameWhile && stopped && ! rc.ok && rc.message.startsWith ("Cancel") && ! p.isMakingFromAudio() && p.getSound() == before
                   && worker != nullptr && worker != Thread::getCurrentThreadId(),
               "From audio: cancel stops the worker in " + String (roundToInt (stopMs)) + " ms (\"" + rc.message + "\"); while it worked the plug-in played sample for sample as without it, on its own thread, and no parameter moved");
        rev = p.getFromAudioRevision();
        p.makeFromAudio (f, 0.0, 10.0, { 0.0f, 0.0f, 1u });
        Thread::sleep (20);
        p.makeFromAudio (f, 0.0, 1.0, { 0.0f, 0.0f, 2u });     // a new job while one runs: only the new one ends up shown
        const bool done = waitFor (p, rev, 60.0);
        const auto rn = p.getFromAudioResult();
        check (done && rn.ok && std::abs (rn.range.end - 1.0) < 1.0e-9 && p.getFromAudioRevision() == rev + 1 && p.getSound() == before,
               "From audio: a second job while one runs replaces it: one result comes back, the second's (0-" + String (rn.range.end, 1) + " s)");
    }

    dir.deleteRecursively();
    std::cout << "      (sounds from audio: " << String ((Time::getMillisecondCounterHiRes() - t0) / 1000.0, 1) << " s)" << std::endl;
}

} // namespace magcheck
