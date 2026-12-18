// Runs Magpipes headlessly: parameters, every oscillator mode, insert, filter, route and effect, breath, the performers,
// state, user presets, every factory preset, the loudness controls and the MAP (controllers and modulators onto any parameter).
//   skweepy_magpipes_check                        the checks
//   skweepy_magpipes_check --png out.png [preset index] [scale] [pop-up]   render the editor to an image (pop-up -1: the main screen)
//   skweepy_magpipes_check --render score.txt out.wav                       play a score through the plug-in
//   skweepy_magpipes_check --levels [first] [count]                         every factory preset: a bass-house riff, its level and peak
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>

#include <chrono>
#include <iostream>

#include "star/StarProcessor.h"
#include "LoudnessCheck.h"
#include "MapCheck.h"
#include "ui/LoudnessPanel.h"
#include "star/ui/StarEditor.h"

using namespace juce;
using namespace skweepy::star;

namespace
{
    int failures = 0;
    void check (bool ok, const String& what) { std::cout << (ok ? "ok:   " : "FAIL: ") << what << std::endl; if (! ok) ++failures; }
    constexpr double sr = 48000.0;
    constexpr int block = 256;

    struct Player
    {
        StarProcessor& p;
        AudioBuffer<float> out { 2, 0 };
        MidiBuffer pending;
        explicit Player (StarProcessor& proc) : p (proc) { p.setPlayConfigDetails (0, 2, sr, block);  p.prepareToPlay (sr, block); }
        void on (int note, int vel = 100)     { pending.addEvent (MidiMessage::noteOn (1, note, (uint8) vel), 0); }
        void off (int note)                   { pending.addEvent (MidiMessage::noteOff (1, note), 0); }
        void cc (int n, int v)                { pending.addEvent (MidiMessage::controllerEvent (1, n, v), 0); }
        void run (double seconds)
        {
            int remaining = roundToInt (seconds * sr);
            while (remaining > 0)
            {
                const int n = jmin (block, remaining);
                AudioBuffer<float> b (2, n);  b.clear();
                p.processBlock (b, pending);  pending.clear();
                const int start = out.getNumSamples();
                out.setSize (2, start + n, true);
                out.copyFrom (0, start, b, 0, 0, n);  out.copyFrom (1, start, b, 1, 0, n);
                remaining -= n;
            }
        }
        void clear()                          { out.setSize (2, 0); }
        float peak (double from = 0.0) const  { return out.getMagnitude (jmin (out.getNumSamples() - 1, roundToInt (from * sr)), out.getNumSamples() - roundToInt (from * sr)); }
        float rms (double seconds) const      { const int n = jmin (out.getNumSamples(), roundToInt (seconds * sr)); return out.getRMSLevel (0, out.getNumSamples() - n, n); }
        bool finite() const
        {
            for (int c = 0; c < 2; ++c) for (int i = 0; i < out.getNumSamples(); ++i) if (! std::isfinite (out.getSample (c, i))) return false;
            return true;
        }
    };

    void setParam (StarProcessor& p, const String& id, float real)
    {
        auto* prm = p.apvts.getParameter (id);
        jassert (prm != nullptr);
        prm->setValueNotifyingHost (prm->convertTo0to1 (real));
    }
    float getParam (StarProcessor& p, const String& id)
    {
        auto* prm = p.apvts.getParameter (id);
        return prm->convertFrom0to1 (prm->getValue());
    }

    // ---- the score renderer ------------------------------------------------------------------------------------------------------
    // Score lines:  bpm <n> | tempo <beat> <bpm>  (a tempo change at that beat) | preset <factory name> | factory <index>
    //               param <id> <value> | length <beats> | note <startBeat> <lengthBeats> <midiNote> <velocity>
    //               cc <beat> <number> <value> | set <beat> <id> <value> | ramp <beat0> <beat1> <id> <value0> <value1>
    //               bend <beat> <-1..1> | bendramp <beat0> <beat1> <value0> <value1>   (the pitch wheel)
    // Values are real values (Hz, ms, 0..1); a choice takes its index.
    struct ScorePlayHead : AudioPlayHead
    {
        double bpm = 120.0, ppq = 0.0;
        Optional<PositionInfo> getPosition() const override
        {
            PositionInfo info;
            info.setBpm (bpm);  info.setPpqPosition (ppq);  info.setIsPlaying (true);  info.setTimeSignature (TimeSignature { 4, 4 });
            return info;
        }
    };

    int renderScore (const File& scoreFile, const File& outFile)
    {
        if (! scoreFile.existsAsFile()) { std::cerr << "no score file " << scoreFile.getFullPathName() << std::endl;  return 1; }
        static constexpr double rate = 44100.0;
        StarProcessor p;
        ScorePlayHead head;
        p.setPlayHead (&head);
        p.setPlayConfigDetails (0, 2, rate, block);
        p.prepareToPlay (rate, block);

        struct Event { double beat; MidiMessage message; };
        struct Change { double beat; RangedAudioParameter* param; float value; };
        struct Tempo { double beat, bpm, startSample; };
        std::vector<Event> events;
        std::vector<Change> changes;
        std::vector<Tempo> tempos;
        double lengthBeats = 0.0;
        auto wheel = [] (double v) { return MidiMessage::pitchWheel (1, jlimit (0, 16383, roundToInt (8192.0 + jlimit (-1.0, 1.0, v) * 8191.0))); };

        StringArray lines;
        scoreFile.readLines (lines);
        for (auto line : lines)
        {
            line = line.upToFirstOccurrenceOf ("#", false, false).trim();
            StringArray t;
            t.addTokens (line, " \t", "\"");
            t.removeEmptyStrings();
            if (t.isEmpty()) continue;
            const auto& cmd = t[0];
            if (cmd == "bpm")          head.bpm = t[1].getDoubleValue();
            else if (cmd == "factory") p.loadFactoryPreset (t[1].getIntValue());
            else if (cmd == "preset")
            {
                const auto name = line.fromFirstOccurrenceOf (" ", false, false).trim().unquoted();
                int found = -1;
                for (size_t i = 0; i < p.getFactoryPresets().size(); ++i) if (String (p.getFactoryPresets()[i].name) == name) found = (int) i;
                if (found < 0) { std::cerr << "no factory preset called " << name << std::endl; return 1; }
                p.loadFactoryPreset (found);
            }
            else if (cmd == "param" || cmd == "set")
            {
                const bool timed = cmd == "set";
                auto* prm = p.apvts.getParameter (t[timed ? 2 : 1]);
                if (prm == nullptr) { std::cerr << "unknown parameter " << t[timed ? 2 : 1] << std::endl; return 1; }
                const float v = t[timed ? 3 : 2].getFloatValue();
                if (timed) changes.push_back ({ t[1].getDoubleValue(), prm, v });
                else       prm->setValueNotifyingHost (prm->convertTo0to1 (v));
            }
            else if (cmd == "length")  lengthBeats = t[1].getDoubleValue();
            else if (cmd == "tempo")   tempos.push_back ({ t[1].getDoubleValue(), t[2].getDoubleValue(), 0.0 });
            else if (cmd == "bend")    events.push_back ({ t[1].getDoubleValue(), wheel (t[2].getDoubleValue()) });
            else if (cmd == "bendramp" || cmd == "ramp")
            {
                const bool isBend = cmd == "bendramp";
                const double b0 = t[1].getDoubleValue(), b1 = t[2].getDoubleValue();
                const double v0 = t[isBend ? 3 : 4].getDoubleValue(), v1 = t[isBend ? 4 : 5].getDoubleValue();
                auto* prm = isBend ? nullptr : p.apvts.getParameter (t[3]);
                if (! isBend && prm == nullptr) { std::cerr << "unknown parameter " << t[3] << std::endl; return 1; }
                const int steps = jmax (1, roundToInt ((b1 - b0) * 32.0));                       // a step every 1/32 of a beat
                for (int i = 0; i <= steps; ++i)
                {
                    const double x = (double) i / steps, beat = b0 + (b1 - b0) * x, v = v0 + (v1 - v0) * x;
                    if (isBend) events.push_back ({ beat, wheel (v) });
                    else        changes.push_back ({ beat, prm, (float) v });
                }
            }
            else if (cmd == "note")
            {
                const double start = t[1].getDoubleValue(), len = t[2].getDoubleValue();
                const int note = t[3].getIntValue(), vel = jlimit (1, 127, t[4].getIntValue());
                events.push_back ({ start, MidiMessage::noteOn (1, note, (uint8) vel) });
                events.push_back ({ start + len, MidiMessage::noteOff (1, note) });
                lengthBeats = jmax (lengthBeats, start + len);
            }
            else if (cmd == "cc")
                events.push_back ({ t[1].getDoubleValue(), MidiMessage::controllerEvent (1, t[2].getIntValue(), t[3].getIntValue()) });
        }
        // at the same beat a note-off comes first, so a repeated note restarts cleanly
        std::stable_sort (events.begin(), events.end(), [] (const Event& a, const Event& b)
        {
            if (a.beat < b.beat) return true;
            if (b.beat < a.beat) return false;
            return a.message.isNoteOff() && ! b.message.isNoteOff();
        });
        std::stable_sort (changes.begin(), changes.end(), [] (const Change& a, const Change& b) { return a.beat < b.beat; });

        // the tempo map: where each beat falls in samples, with any tempo changes
        tempos.insert (tempos.begin(), { 0.0, head.bpm, 0.0 });
        std::stable_sort (tempos.begin(), tempos.end(), [] (const Tempo& a, const Tempo& b) { return a.beat < b.beat; });
        for (size_t i = 1; i < tempos.size(); ++i)
            tempos[i].startSample = tempos[i - 1].startSample + (tempos[i].beat - tempos[i - 1].beat) * rate * 60.0 / tempos[i - 1].bpm;
        auto sampleAt = [&tempos] (double beat)
        {
            size_t i = tempos.size() - 1;
            while (i > 0 && tempos[i].beat > beat) --i;
            return tempos[i].startSample + (beat - tempos[i].beat) * rate * 60.0 / tempos[i].bpm;
        };
        auto beatAt = [&tempos] (double sample, double& bpm)
        {
            size_t i = tempos.size() - 1;
            while (i > 0 && tempos[i].startSample > sample) --i;
            bpm = tempos[i].bpm;
            return tempos[i].beat + (sample - tempos[i].startSample) * tempos[i].bpm / (rate * 60.0);
        };
        const int total = (int) sampleAt (lengthBeats + 4.0);
        AudioBuffer<float> out (2, total);
        out.clear();
        size_t next = 0, nextChange = 0;
        for (int pos = 0; pos < total; pos += block)
        {
            const int n = jmin (block, total - pos);
            MidiBuffer midi;
            while (next < events.size() && (int) sampleAt (events[next].beat) < pos + n)
            {
                midi.addEvent (events[next].message, jmax (0, (int) sampleAt (events[next].beat) - pos));
                ++next;
            }
            while (nextChange < changes.size() && sampleAt (changes[nextChange].beat) < (double) (pos + n))
            {
                auto& c = changes[nextChange++];
                c.param->setValueNotifyingHost (c.param->convertTo0to1 (c.value));
            }
            head.ppq = beatAt ((double) pos, head.bpm);
            AudioBuffer<float> buffer (2, n);
            buffer.clear();
            p.processBlock (buffer, midi);
            out.copyFrom (0, pos, buffer, 0, 0, n);
            out.copyFrom (1, pos, buffer, 1, 0, n);
        }

        outFile.deleteFile();
        WavAudioFormat wav;
        auto stream = std::make_unique<FileOutputStream> (outFile);
        std::unique_ptr<AudioFormatWriter> writer (wav.createWriterFor (stream.get(), rate, 2u, 24, StringPairArray(), 0));
        if (writer == nullptr) return 1;
        stream.release();
        writer->writeFromAudioSampleBuffer (out, 0, total);
        std::cout << "rendered " << outFile.getFullPathName() << " (" << String (total / rate, 1) << " s, peak " << String (out.getMagnitude (0, total), 3) << ")" << std::endl;
        return 0;
    }
}


namespace
{
    // a bass-house riff: offbeat stabs and a held note, the way the presets are meant to be played
    float playRiff (StarProcessor& p, float& peakOut, bool& finite)
    {
        Player t (p);
        const int notes[] = { 36, 36, 39, 36, 43, 41, 36, 34 };
        for (int i = 0; i < 8; ++i) { t.on (notes[i], 110);  t.run (0.16);  t.off (notes[i]);  t.run (0.08); }
        t.on (36, 100);  t.run (0.6);  t.off (36);  t.run (0.3);
        peakOut = t.peak();  finite = t.finite();
        return t.out.getRMSLevel (0, 0, t.out.getNumSamples()) * 0.5f + t.out.getRMSLevel (1, 0, t.out.getNumSamples()) * 0.5f;
    }
    float noteRms (StarProcessor& p, int note, double secs, float* peak = nullptr, bool* fin = nullptr)
    {
        Player t (p);
        t.on (note, 110);  t.run (secs);
        if (peak != nullptr) *peak = t.peak();
        if (fin != nullptr) *fin = t.finite();
        return t.rms (secs * 0.8);
    }
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;

    if (argc == 4 && String (argv[1]) == "--render")
        return renderScore (File::getCurrentWorkingDirectory().getChildFile (argv[2]), File::getCurrentWorkingDirectory().getChildFile (argv[3]));

    if (argc >= 2 && String (argv[1]) == "--levels")
    {
        StarProcessor p;
        const int n = (int) p.getFactoryPresets().size();
        const int first = argc >= 3 ? String (argv[2]).getIntValue() : 0, count = argc >= 4 ? String (argv[3]).getIntValue() : n;
        for (int i = first; i < jmin (n, first + count); ++i)
        {
            p.loadFactoryPreset (i);
            float pk = 0.0f;  bool fin = true;
            const float r = playRiff (p, pk, fin);
            std::cout << "P\t" << i << "\t" << p.getFactoryPresets()[(size_t) i].name << "\t" << String (r, 4) << "\t" << String (pk, 3) << "\t" << (fin ? 1 : 0) << std::endl;
        }
        return 0;
    }

    if (argc >= 3 && String (argv[1]) == "--png")
    {
        StarProcessor p;
        if (argc >= 4) p.loadFactoryPreset (String (argv[3]).getIntValue());
        std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
        if (argc >= 6)
            if (auto* se = dynamic_cast<StarEditor*> (ed.get())) se->showPage (String (argv[5]).getIntValue());
        ed->setSize (ed->getWidth(), ed->getHeight());
        const float scale = argc >= 5 ? String (argv[4]).getFloatValue() : 1.0f;
        if (std::getenv ("SKWEEPY_SHOT_LUFS") != nullptr) skweepy::ui::LoudnessButton::openAllIn (*ed);
        auto image = ed->createComponentSnapshot (ed->getLocalBounds(), true, scale);
        const auto file = File::getCurrentWorkingDirectory().getChildFile (argv[2]);
        file.deleteFile();
        FileOutputStream out (file);
        PNGImageFormat png;
        png.writeImageToStream (image, out);
        std::cout << "wrote " << file.getFullPathName() << " (" << image.getWidth() << "x" << image.getHeight() << ")" << std::endl;
        return 0;
    }

    const auto temp = File::getSpecialLocation (File::tempDirectory).getChildFile ("skweepy_magpipes_check_" + String (Time::getMillisecondCounter()));
    temp.createDirectory();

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

    // ---- the Massive X additions: eight oscillators, free routing, filter FM and the rest ---------------------------------------------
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

    temp.deleteRecursively();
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
    std::cout << (failures == 0 ? "PASSED" : "FAILED (" + String (failures) + ")") << std::endl;
    return failures == 0 ? 0 : 1;
}
