// The Magpipes check tool: the checks of the sound and the parameters. Every oscillator mode, insert, filter, route and effect,
// breath, the performers, state, user presets, every factory preset, the loudness controls and the MAP as the engine hears it.
// Track A (the engine) adds its checks here. The editor's checks are in MagpipesCheckUi.h.
#pragma once

#include <chrono>
#include <complex>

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
    sweep ("noise type", "n1_type", numNoiseTypes, [] (StarProcessor& p) { setParam (p, "n1_on", 1.0f);  setParam (p, "o1_on", 0.0f);  setParam (p, "n1_level", 0.7f); }, 0.0004f);   // Geiger is single clicks: low on average by design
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
        o.loadPreset = [] (AudioProcessor& p) { static_cast<StarProcessor&> (p).loadFactoryPreset (1); };
        mapcheck::checkMap<StarProcessor> (check, o);
    }
    {   // MAP, Magpipes' own modulators: the amp envelope, the eight modulators, the performers and the trackers, as the matrix sees them
        StarProcessor p;
        auto& m = p.modMap;
        const int first = 1 + numMod, firstTrack = first + numPerf, n = firstTrack + numTrack;
        bool named = m.numOwnSources() == n;
        for (int i = 0; i < n && named; ++i)
            named = m.source (i).name == String (sourceNames()[(size_t) (sAmpEnv + i)]) && m.source (i).bipolar == (i >= 1 && i < firstTrack);
        check (named, "the map lists Amp Env, Mod 1-8, Performer 1-3 and Tracker 1-4 under the matrix's names (" + String (m.numOwnSources()) + " sources; the modulators and performers swing both ways)");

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

} // namespace magcheck
