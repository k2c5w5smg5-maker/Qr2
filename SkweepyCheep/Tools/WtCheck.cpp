// Runs the wavetable plug-in headlessly: every factory preset, MIDI handling, state and user presets.
//   skweepy_wt_check            the checks
//   skweepy_wt_check --png out.png [preset index] [scale] [page]   render the editor to an image
//   skweepy_wt_check --render score.txt out.wav     play a score through the plug-in (for demo tracks)
#include "ControllerChecks.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>

#include <iostream>

#include "wt/WtProcessor.h"
#include "LoudnessCheck.h"
#include "MapCheck.h"
#include "MapUiCheck.h"
#include "ui/LoudnessPanel.h"
#include "ui/MapPanel.h"
#include "wt/ui/WtEditor.h"

using namespace juce;
using namespace skweepy::wt;

namespace
{
    int failures = 0;
    void check (bool ok, const String& what) { std::cout << (ok ? "ok:   " : "FAIL: ") << what << std::endl; if (! ok) ++failures; }
    constexpr double sr = 48000.0;
    constexpr int block = 256;

    struct Player
    {
        WtProcessor& p;
        AudioBuffer<float> out { 2, 0 };
        MidiBuffer pending;
        explicit Player (WtProcessor& proc) : p (proc) { p.setPlayConfigDetails (0, 2, sr, block);  p.prepareToPlay (sr, block); }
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

    void setParam (WtProcessor& p, const String& id, float real)
    {
        auto* prm = p.apvts.getParameter (id);
        jassert (prm != nullptr);
        prm->setValueNotifyingHost (prm->convertTo0to1 (real));
    }
    float getParam (WtProcessor& p, const String& id)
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
        WtProcessor p;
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

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;

    if (argc == 4 && String (argv[1]) == "--render")
        return renderScore (File::getCurrentWorkingDirectory().getChildFile (argv[2]), File::getCurrentWorkingDirectory().getChildFile (argv[3]));

    if (argc >= 3 && String (argv[1]) == "--png")
    {
        WtProcessor p;
        if (argc >= 4) p.loadFactoryPreset (String (argv[3]).getIntValue());
        std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
        if (argc >= 6)                                                           // the page: 0 OSC, 1 MOD, 2 FX, 3 GLOBAL
            if (auto* we = dynamic_cast<WtEditor*> (ed.get())) we->showPage (String (argv[5]).getIntValue());
        if (auto* we = dynamic_cast<WtEditor*> (ed.get()))                       // let the displays draw once
            for (auto* c : we->getChildren()) c->repaint();
        ed->setSize (ed->getWidth(), ed->getHeight());
        const float scale = argc >= 5 ? String (argv[4]).getFloatValue() : 1.0f;
        if (std::getenv ("SKWEEPY_SHOT_LUFS") != nullptr) skweepy::ui::LoudnessButton::openAllIn (*ed);
        if (std::getenv ("SKWEEPY_SHOT_MAP") != nullptr)                         // the MAP panel, with two routes in its list
        {
            auto& m = p.modMap;
            for (int i = 0; i < m.numOwnSources(); ++i)
                if (m.source (i).name == "LFO 1") m.addModRoute (i, m.indexOf (pid::osc (0, "pos")), 0.35f);
            m.addMidiRoute (74, m.indexOf ("f1_cut"));
            Player t (p);                                                        // a held chord, so the modulators' meters have something to show
            t.on (48);  t.on (55);  t.run (0.37);
            skweepy::ui::MapButton::openAllIn (*ed);
            // SKWEEPY_SHOT_MAP=drag: LFO A held over oscillator A's Level knob; =drop: let go there
            const String how (std::getenv ("SKWEEPY_SHOT_MAP"));
            if (auto* b = skweepy::ui::MapButton::findIn (*ed))
                if (auto* panel = b->getPanel())
                {
                    if (how == "drag") panel->dragTo (m.numOwnSources(), { 86, 262 });
                    if (how == "drop") panel->dropAt (m.numOwnSources(), { 86, 262 });
                }
        }
        auto image = ed->createComponentSnapshot (ed->getLocalBounds(), true, scale);
        const auto file = File::getCurrentWorkingDirectory().getChildFile (argv[2]);
        file.deleteFile();
        FileOutputStream out (file);
        PNGImageFormat png;
        png.writeImageToStream (image, out);
        std::cout << "wrote " << file.getFullPathName() << " (" << image.getWidth() << "x" << image.getHeight() << ")" << std::endl;
        return 0;
    }

    const auto temp = File::getSpecialLocation (File::tempDirectory).getChildFile ("skweepy_wt_check_" + String (Time::getMillisecondCounter()));
    temp.createDirectory();

    {   // parameters
        WtProcessor p;
        int count = 0;  StringArray ids;  bool unique = true, defaultsOk = true;
        for (auto* prm : p.getParameters())
            if (auto* r = dynamic_cast<RangedAudioParameter*> (prm))
            {
                ++count;  unique = unique && ! ids.contains (r->getParameterID());  ids.add (r->getParameterID());
                defaultsOk = defaultsOk && r->getDefaultValue() >= 0.0f && r->getDefaultValue() <= 1.0f;
            }
        std::cout << "      " << count << " parameters, " << p.getFactoryPresets().size() << " factory presets" << std::endl;
        check (count > 250 && unique && defaultsOk, "the parameter layout is complete, with unique ids and valid defaults");
        check (p.getFactoryPresets().size() >= 28, "at least 28 factory presets");
        check (p.getName() == "Kiwibird" && p.acceptsMidi() && ! p.producesMidi(), "a MIDI-in synth called Kiwibird");
    }

    {   // out of the box
        WtProcessor p;  Player t (p);
        t.run (0.2);
        check (t.rms (0.2) < 1.0e-6f, "silent until played");
        t.on (57);  t.run (0.5);
        std::cout << "      Init, A3: rms " << String (t.rms (0.2), 3) << "  peak " << String (t.peak(), 3) << std::endl;
        check (t.rms (0.2) > 0.05f && t.finite(), "Init: a note sounds with no setup");
        t.off (57);  t.run (0.6);
        check (t.rms (0.1) < 1.0e-4f, "and stops when the key is released");
    }

    {   // every factory preset: a chord and a bass note, level and cleanliness
        WtProcessor p;  Player t (p);
        int quiet = 0, loud = 0;  bool allFinite = true;
        StringArray problems;
        for (int i = 0; i < (int) p.getFactoryPresets().size(); ++i)
        {
            p.loadFactoryPreset (i);
            t.clear();
            for (int n : { 48, 55, 60, 64 }) t.on (n, 100);
            t.run (1.2);
            const float pk = t.peak(), r = t.rms (0.4);
            const String name (p.getFactoryPresets()[(size_t) i].name);
            std::cout << "      " << name.paddedRight (' ', 20) << " rms " << String (r, 3) << "  peak " << String (pk, 3) << std::endl;
            if (! t.finite()) allFinite = false;
            if (! (r > 0.01f || pk > 0.2f)) { ++quiet; problems.add (name + " is too quiet"); }
            if (pk > 0.98f) { ++loud; problems.add (name + " clips"); }
            for (int n : { 48, 55, 60, 64 }) t.off (n);
            t.run (3.0);
        }
        for (auto& s : problems) std::cout << "      ^ " << s << std::endl;
        check (allFinite, "every factory preset renders finite audio");
        check (quiet == 0 && loud == 0, "every factory preset sounds at a sensible level without clipping");
    }

    {   // MIDI
        WtProcessor p;  Player t (p);
        t.on (60);  t.on (64);  t.on (67);  t.run (0.4);
        check (p.getStatus().voices == 3, "a chord sounds three voices");
        t.cc (123, 0);  t.run (1.0);
        check (p.getStatus().voices == 0, "all-notes-off (CC123) silences everything");
        t.cc (1, 100);  t.run (0.1);
        check (std::abs (p.getStatus().mod - 100.0f / 127.0f) < 0.03f, "CC1 (the mod wheel) reaches the engine");
        t.cc (1, 0);
        t.on (60);  t.run (0.2);  t.cc (64, 127);  t.off (60);  t.run (0.5);
        check (p.getStatus().voices == 1, "the sustain pedal (CC64) holds a released key");
        t.cc (64, 0);  t.run (1.0);
        check (p.getStatus().voices == 0, "and lets go when the pedal comes up");
        t.clear();  setParam (p, "bass_on", 1.0f);  setParam (p, "osc" "A_on", 0.0f);
        t.on (48);  t.on (52);  t.run (0.5);
        check (p.getStatus().bass && p.getStatus().voices == 2, "the bass oscillator sounds with the keys (one bass note, two voices)");
    }

    {   // state and user presets
        WtProcessor p;
        p.loadFactoryPreset (2);
        setParam (p, "f1_cut", 1234.0f);  setParam (p, "m05_amt", -0.4f);
        MemoryBlock state;  p.getStateInformation (state);
        WtProcessor q;  q.setStateInformation (state.getData(), (int) state.getSize());
        check (std::abs (getParam (q, "f1_cut") - 1234.0f) < 5.0f && std::abs (getParam (q, "m05_amt") + 0.4f) < 0.01f && q.getCurrentPresetName() == p.getCurrentPresetName(),
               "a saved project restores every setting and the preset name");

        WtProcessor r;
        const bool startsNormal = getParam (r, "quality") < 0.5f;
        setParam (r, "quality", 1.0f);  r.loadFactoryPreset (3);  r.loadFactoryPreset (5);
        check (startsNormal && getParam (r, "quality") > 0.5f, "quality starts at Normal (1x), and a High choice stays when presets change");

        p.setUserPresetFolder (temp);
        check (p.saveUserPreset ("My Test Sound").wasOk() && p.getUserPresetNames().contains ("My Test Sound"), "a user preset saves to disk and is listed");
        p.loadFactoryPreset (5);
        check (p.loadUserPreset ("My Test Sound") && std::abs (getParam (p, "f1_cut") - 1234.0f) < 5.0f, "and loads back with its settings");
        check (p.deleteUserPreset ("My Test Sound") && ! p.getUserPresetNames().contains ("My Test Sound"), "and deletes");
        p.initPatch();
        check (p.getCurrentPresetName() == "Init" && ! p.isModified(), "Init resets everything and is unmodified");
        setParam (p, "master", 0.3f);
        check (p.isModified(), "editing a parameter marks the preset modified");
        const String before = p.getCurrentPresetName();
        p.loadAdjacentPreset (1);
        check (p.getCurrentPresetName() != before, "next preset moves on");
    }

    {   // the editor
        WtProcessor p;
        std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
        check (ed != nullptr && ed->getWidth() > 400 && ed->getHeight() > 300, "the editor opens at a sensible size");
    }

    {   // the effects rack: each effect on its own, on a chord
        WtProcessor p;  Player t (p);
        bool ok = true;  StringArray problems;
        const std::vector<std::vector<std::pair<const char*, float>>> setups {
            { { "dist_on", 1 }, { "dist_type", 0 }, { "dist_drive", 0.8f } }, { { "dist_on", 1 }, { "dist_type", 4 }, { "dist_drive", 0.8f } },
            { { "dist_on", 1 }, { "dist_type", 5 }, { "dist_drive", 0.9f } }, { { "dist_on", 1 }, { "dist_type", 6 }, { "dist_drive", 0.7f } },
            { { "chorus_on", 1 } }, { { "phaser_on", 1 }, { "phaser_fb", 1 } }, { { "flanger_on", 1 }, { "flanger_fb", 0.95f } },
            { { "eq_on", 1 }, { "eq_low", 12 }, { "eq_high", 12 } }, { { "comp_on", 1 }, { "comp_thresh", -40 }, { "comp_ratio", 20 }, { "comp_gain", 24 } },
            { { "comp_on", 1 }, { "comp_mb", 1 } }, { { "delay_on", 1 }, { "delay_sync", 5 }, { "delay_fb", 1 } },
            { { "reverb", 1 }, { "reverb_size", 1 }, { "reverb_damp", 0 } } };
        for (const auto& setup : setups)
        {
            p.initPatch();  t.clear();
            for (const auto& [id, v] : setup) setParam (p, id, v);
            for (int n : { 48, 55, 60, 64 }) t.on (n, 110);
            t.run (1.5);
            const float r = t.rms (0.4), pk = t.peak();
            if (! t.finite() || pk > 1.0f || r < 0.005f) { ok = false;  problems.add (String (setup[0].first) + ": rms " + String (r, 3) + " peak " + String (pk, 3)); }
            for (int n : { 48, 55, 60, 64 }) t.off (n);
            t.run (0.5);
        }
        for (auto& s : problems) std::cout << "      ^ " << s << std::endl;
        check (ok, "every effect (distortion types, chorus, phaser, flanger, EQ, compressor, synced delay, reverb) plays finite audio at a sane level");
    }

    {   // the user's own wavetables
        auto writeWav = [&] (const File& f, int cycle, int frames)
        {
            f.deleteFile();
            WavAudioFormat wav;
            std::unique_ptr<AudioFormatWriter> w (wav.createWriterFor (new FileOutputStream (f), 44100.0, 1, 24, {}, 0));
            AudioBuffer<float> b (1, cycle * frames);
            for (int fr = 0; fr < frames; ++fr)
                for (int i = 0; i < cycle; ++i)
                {
                    const double ph = (double) i / cycle, t = frames > 1 ? (double) fr / (frames - 1) : 0.0;
                    b.setSample (0, fr * cycle + i, (float) (0.8 * ((1.0 - t) * std::sin (6.283185307 * ph) + t * (ph < 0.5 ? 1.0 : -1.0))));
                }
            w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
        };
        const auto multi = temp.getChildFile ("Morph.wav"), single = temp.getChildFile ("Cycle.wav"), junk = temp.getChildFile ("junk.wav");
        writeWav (multi, 2048, 8);  writeWav (single, 600, 1);  junk.replaceWithText ("not audio");
        WtProcessor p;  Player t (p);
        const bool loaded = p.loadUserWavetable (1, multi).wasOk();
        const int idx = (int) std::lround (getParam (p, pid::osc (1, "table")));
        const auto* table = p.getDisplayTable (1);
        check (loaded && idx == Library::userIndex() && p.getUserWavetableName (1) == "Morph" && table != nullptr && table->numFrames == 8,
               "a multi-frame .wav loads as a wavetable (8 frames) and is selected");
        check (p.loadUserWavetable (2, single).wasOk() && p.getDisplayTable (2)->numFrames == 1, "a single-cycle .wav of any length loads as one frame");
        check (p.loadUserWavetable (0, junk).failed() && p.getUserWavetableName (0).isEmpty(), "a file that isn't audio is refused with a message");
        setParam (p, pid::osc (0, "on"), 0);  setParam (p, pid::osc (1, "on"), 1);  setParam (p, pid::osc (1, "level"), 0.8f);
        t.clear();  t.on (57);  t.run (0.5);
        check (t.rms (0.3) > 0.03f && t.finite(), "and it plays");
        t.off (57);  t.run (0.5);
        MemoryBlock state;  p.getStateInformation (state);
        WtProcessor q;
        q.setStateInformation (state.getData(), (int) state.getSize());
        check (q.getUserWavetableName (1) == "Morph" && q.getDisplayTable (1)->numFrames == 8, "the plug-in state keeps a loaded wavetable (projects reopen with it)");
        p.setUserPresetFolder (temp.getChildFile ("presets"));
        check (p.saveUserPreset ("With Table").wasOk(), "a user preset with a loaded wavetable saves");
        p.clearUserWavetable (1);
        check (p.getUserWavetableName (1).isEmpty() && (int) std::lround (getParam (p, pid::osc (1, "table"))) != Library::userIndex(), "clearing a wavetable goes back to a built-in table");
        check (p.loadUserPreset ("With Table") && p.getUserWavetableName (1) == "Morph", "and loading the preset brings the wavetable back");
    }

    // wind controllers and MPE
    skweepy::checks::controllerChecks<WtProcessor> ([] (WtProcessor&) {}, [] (bool ok, const String& what) { check (ok, what); });

    temp.deleteRecursively();
    {   // the loudness controls
        WtProcessor p;
        loudcheck::Rig rig { p, p.apvts, p.loudness, [&p] { p.loadFactoryPreset (1); } };
        loudcheck::checkLoudness (rig, check);
    }
    {   // MAP: controllers and modulators onto any parameter (the wavetable position of oscillator A is the one listened to)
        mapcheck::Options o;
        o.param = pid::osc (0, "pos");
        o.loadPreset = [] (AudioProcessor& p) { static_cast<WtProcessor&> (p).loadFactoryPreset (1); };
        mapcheck::checkMap<WtProcessor> (check, o);
    }
    {   // MAP on the screen: the pill, the panel, picking a control, dragging a modulator onto one
        WtProcessor p;
        std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
        mapcheck::checkMapUi (*ed, p.modMap, check);
    }
    std::cout << (failures == 0 ? "ALL PASSED" : String (failures) + " FAILED") << std::endl;
    return failures == 0 ? 0 : 1;
}
