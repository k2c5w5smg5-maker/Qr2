// Runs Mockingbird (the two-sound hybrid synth) headlessly: the parameters, every factory preset, each part taken from A or B,
// the three cycle hybrids, loaded recordings, state, user presets and the editor.
//   skweepy_hyb_check            the checks
//   skweepy_hyb_check --png out.png [preset index] [scale]     render the editor to an image
//                                    (SKWEEPY_SHOT_MAP set: with the MAP panel open and two routes; =drag or =drop: a modulator
//                                    held over, or let go on, the XY pad's Movement half)
//   skweepy_hyb_check --render score.txt out.wav     play a score through the plug-in (Kiwibird's score format, plus
//                                                    "sound A|B <built-in name, index or audio file>")
#include "ControllerChecks.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>

#include <iostream>

#include "hyb/HybProcessor.h"
#include "LoudnessCheck.h"
#include "MapCheck.h"
#include "MapUiCheck.h"
#include "ui/LoudnessPanel.h"
#include "ui/MapPanel.h"
#include "hyb/ui/HybEditor.h"

using namespace juce;
using namespace skweepy::hyb;

#include <set>

namespace
{
    int failures = 0;
    void check (bool ok, const String& what) { std::cout << (ok ? "ok:   " : "FAIL: ") << what << std::endl; if (! ok) ++failures; }
    constexpr double sr = 48000.0;
    constexpr int block = 256;

    struct Player
    {
        HybProcessor& p;
        AudioBuffer<float> out { 2, 0 };
        MidiBuffer pending;
        explicit Player (HybProcessor& proc) : p (proc) { p.setPlayConfigDetails (0, 2, sr, block);  p.prepareToPlay (sr, block); }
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

    void setParam (HybProcessor& p, const String& id, float real)
    {
        auto* prm = p.apvts.getParameter (id);
        jassert (prm != nullptr);
        prm->setValueNotifyingHost (prm->convertTo0to1 (real));
        // the per-part mixes only count in Advanced mode (Blend off: one blend for every part)
        if (id.endsWith ("_mix")) if (auto* adv = p.apvts.getParameter ("blend_adv")) adv->setValueNotifyingHost (1.0f);
    }
    float getParam (HybProcessor& p, const String& id)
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
        HybProcessor p;
        p.setSynchronousAnalysis (true);                 // offline: the sounds are needed at once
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
            else if (cmd == "sound" && t.size() >= 3)                    // sound A|B <built-in name or index, or an audio file>
            {
                const int slot = t[1].equalsIgnoreCase ("B") ? 1 : 0;
                const auto what = t[2].unquoted();
                int found = -1;
                for (size_t i = 0; i < builtInNames().size(); ++i) if (what.equalsIgnoreCase (String (builtInNames()[i]))) found = (int) i;
                if (found < 0 && what.containsOnly ("0123456789")) found = what.getIntValue();
                if (found >= 0) p.setBuiltIn (slot, found);
                else if (const auto res = p.loadFile (slot, scoreFile.getSiblingFile (what)); res.failed()) { std::cerr << res.getErrorMessage() << std::endl; return 1; }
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

    // the pitch of the last stretch, from its autocorrelation
    float pitchOf (const Player& t, double seconds)
    {
        const int len = t.out.getNumSamples(), n = jmin (len, roundToInt (seconds * sr));
        const float* x = t.out.getReadPointer (0) + (len - n);
        int best = 0;  double bestV = 0.0;
        for (int lag = (int) (sr / 1500.0); lag < (int) (sr / 40.0) && lag < n / 2; ++lag)
        {
            double s = 0.0, e = 0.0;
            for (int i = 0; i + lag < n; ++i) { s += (double) x[i] * x[i + lag]; e += 0.5 * ((double) x[i] * x[i] + (double) x[i + lag] * x[i + lag]); }
            const double v = e > 0.0 ? s / e : 0.0;
            if (v > bestV + 0.02) { bestV = v; best = lag; }                 // the first clear peak, not a multiple of it
        }
        return best > 0 ? (float) (sr / best) : 0.0f;
    }

    float correlation (const AudioBuffer<float>& a, const AudioBuffer<float>& b, int from, int n)
    {
        double ab = 0.0, aa = 0.0, bb = 0.0;
        for (int i = from; i < from + n && i < a.getNumSamples() && i < b.getNumSamples(); ++i)
        {
            const double x = a.getSample (0, i), y = b.getSample (0, i);
            ab += x * y;  aa += x * x;  bb += y * y;
        }
        return aa > 0.0 && bb > 0.0 ? (float) (ab / std::sqrt (aa * bb)) : 0.0f;
    }

    AudioBuffer<float> playNote (HybProcessor& p, int note, double held, double after)
    {
        Player t (p);
        p.reset();
        t.on (note);  t.run (held);  t.off (note);  t.run (after);
        return t.out;
    }

    float rmsOf (const AudioBuffer<float>& b, double from, double to)
    {
        const int a = jlimit (0, b.getNumSamples(), roundToInt (from * sr)), z = jlimit (a, b.getNumSamples(), roundToInt (to * sr));
        return z > a ? b.getRMSLevel (0, a, z - a) : 0.0f;
    }

    // ---- MAP on the screen ---------------------------------------------------------------------------------------------------------
    // every component inside one that names its parameter for MAP (setMapParam), with the id it names ("": it says it has none)
    struct Tagged { Component* control;  String id; };
    void collectTagged (Component& in, std::vector<Tagged>& out, const Component* skip)
    {
        for (auto* c : in.getChildren())
        {
            if (c == skip) continue;
            if (c->getProperties().contains (skweepy::ui::mapParamProperty)) out.push_back ({ c, c->getProperties()[skweepy::ui::mapParamProperty].toString() });
            collectTagged (*c, out, skip);
        }
    }
    Component* taggedWith (Component& in, const String& id, int which = 0)
    {
        std::vector<Tagged> all;
        collectTagged (in, all, nullptr);
        for (const auto& t : all) if (t.id == id && which-- == 0) return t.control;
        return nullptr;
    }
    MouseEvent pressOn (Component& c)
    {
        const auto at = c.getLocalBounds().getCentre().toFloat();
        return mapcheck::screen::mouse (c, at, at, false);
    }
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;

    if (argc == 4 && String (argv[1]) == "--render")
        return renderScore (File::getCurrentWorkingDirectory().getChildFile (argv[2]), File::getCurrentWorkingDirectory().getChildFile (argv[3]));

    if (argc >= 3 && String (argv[1]) == "--png")
    {
        HybProcessor p;
        if (argc >= 4) p.loadFactoryPreset (String (argv[3]).getIntValue());
        std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
        ed->setSize (ed->getWidth(), ed->getHeight());
        const float scale = argc >= 5 ? String (argv[4]).getFloatValue() : 1.0f;
        if (std::getenv ("SKWEEPY_SHOT_LUFS") != nullptr) skweepy::ui::LoudnessButton::openAllIn (*ed);
        if (std::getenv ("SKWEEPY_SHOT_MAP") != nullptr)                         // the MAP panel, with two routes in its list
        {
            auto& m = p.modMap;
            m.addModRoute (m.numOwnSources(), m.indexOf ("xy_x"), 0.35f);        // LFO A sweeps the pad's Timbre
            m.addMidiRoute (74, m.indexOf ("blend"));
            Player t (p);                                                        // a held note with the mod wheel up, so the modulators' meters have something to show
            t.cc (1, 100);  t.on (57);  t.run (0.37);
            skweepy::ui::MapButton::openAllIn (*ed);
            // SKWEEPY_SHOT_MAP=drag: LFO B held over the top half of the XY pad (Movement); =drop: let go there
            const String how (std::getenv ("SKWEEPY_SHOT_MAP"));
            if (auto* b = skweepy::ui::MapButton::findIn (*ed))
                if (auto* panel = b->getPanel())
                    if (auto* half = taggedWith (*ed, "xy_y"))
                    {
                        auto* host = panel->getParentComponent();
                        const auto at = host->getLocalPoint (half, half->getLocalBounds().getCentre());
                        if (how == "drag") panel->dragTo (m.numOwnSources() + 1, at);
                        if (how == "drop") panel->dropAt (m.numOwnSources() + 1, at);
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

    const auto temp = File::getSpecialLocation (File::tempDirectory).getChildFile ("skweepy_hyb_check_" + String (Time::getMillisecondCounter()));
    temp.createDirectory();

    {   // parameters
        HybProcessor p;
        int count = 0;  StringArray ids;  bool unique = true;
        for (auto* prm : p.getParameters())
            if (auto* r = dynamic_cast<RangedAudioParameter*> (prm); r != nullptr && ! skweepy::LoudnessControl::isOwnId (r->getParameterID())) { ++count;  unique = unique && ! ids.contains (r->getParameterID());  ids.add (r->getParameterID()); }
        std::cout << "      " << count << " parameters (and the 7 loudness settings), " << p.getFactoryPresets().size() << " factory presets" << std::endl;
        bool four = true;
        for (const char* id : { "cyc_mix", "pitch_mix", "amp_mix", "atk_mix", "cyc_mode" }) four = four && p.apvts.getParameter (id) != nullptr;
        check (count == 35 && unique && four, "the parameters: cycles, pitch curve, amp curve and attack each have their own A-to-B control");
        bool blendIds = true;
        for (const char* id : { "blend", "blend_adv", "xy_x", "xy_y", "time_amt", "time_len", "time_curve", "vel_amt", "key_amt", "key_lo", "key_hi", "mod_cyc", "mod_pitch", "mod_amp", "mod_atk" })
            blendIds = blendIds && p.apvts.getParameter (id) != nullptr;
        check (blendIds && getParam (p, "blend_adv") < 0.5f, "Blend: one A-to-B blend, Advanced per part, XY pad, over time, velocity and note range (Advanced off at first)");
        check (p.getName() == "Mockingbird" && p.acceptsMidi() && ! p.producesMidi(), "a MIDI-in synth called Mockingbird");
        bool sounds = true;
        for (int k = 0; k < 2; ++k)
        {
            const auto a = p.getAnalysis (k);
            sounds = sounds && a != nullptr && ! a->empty() && a->pitched && a->numCycles() > 100 && ! a->attack.empty();
        }
        check (sounds, "both sounds arrive cut into cycles, with a pitch curve, an amp curve and an attack sample");
    }

    {   // out of the box
        HybProcessor p;  Player t (p);
        t.run (0.2);
        check (t.rms (0.2) < 1.0e-6f, "silent until played");
        t.on (57);  t.run (0.8);
        std::cout << "      Init, A3: rms " << String (t.rms (0.3), 3) << "  peak " << String (t.peak(), 3) << "  pitch " << String (pitchOf (t, 0.2), 1) << " Hz" << std::endl;
        check (t.rms (0.3) > 0.03f && t.finite(), "Init: a note sounds with no setup");
        check (std::abs (pitchOf (t, 0.2) / 220.0f - 1.0f) < 0.02f, "and it is in tune (A3 = 220 Hz)");
        t.off (57);  t.run (1.5);
        check (t.rms (0.1) < 1.0e-4f, "and stops when the key is released");
    }

    {   // every factory preset
        HybProcessor p;
        int bad = 0;  StringArray problems;
        for (int i = 0; i < (int) p.getFactoryPresets().size(); ++i)
        {
            p.loadFactoryPreset (i);
            Player t (p);
            float pk = 0.0f, r = 0.0f;
            for (int n : { 45, 57, 69 }) { t.on (n);  t.run (0.5);  r = jmax (r, t.rms (0.25));  t.off (n);  t.run (0.2); }
            t.on (48); t.on (55); t.on (64);  t.run (0.6);  pk = t.peak();  t.off (48); t.off (55); t.off (64);  t.run (0.3);
            const String name (p.getFactoryPresets()[(size_t) i].name);
            std::cout << "      " << name.paddedRight (' ', 18) << " rms " << String (r, 3) << "  chord peak " << String (pk, 3) << std::endl;
            if (! t.finite() || ! (r > 0.015f) || pk > 0.99f) { ++bad; problems.add (name); }
            check (p.getCurrentPresetName() == name && ! p.isModified(), name + " loads");
        }
        for (auto& s : problems) std::cout << "      ^ " << s << " is too quiet, clips or is not finite" << std::endl;
        check (p.getFactoryPresets().size() >= 12 && bad == 0, "every factory preset sounds at a sensible level, a three-note chord included");
    }

    {   // the four parts, each from A or from B (A = Organ: steady; B = Pluck: decays; Bowed: vibrato)
        HybProcessor p;
        p.setBuiltIn (0, 5);  p.setBuiltIn (1, 0);
        setParam (p, "loop_mode", 0);
        const auto allA = playNote (p, 57, 1.6, 0.2);
        setParam (p, "amp_mix", 1);
        const auto ampB = playNote (p, 57, 1.6, 0.2);
        const float ratioA = rmsOf (allA, 1.2, 1.5) / rmsOf (allA, 0.2, 0.5), ratioB = rmsOf (ampB, 1.2, 1.5) / rmsOf (ampB, 0.2, 0.5);
        std::cout << "      late/early level: organ's own amp curve " << String (ratioA, 2) << ", the pluck's " << String (ratioB, 2) << std::endl;
        check (ratioA > 0.7f && ratioB < 0.5f * ratioA, "amp curve from B: the organ's cycles die away like the plucked string");
        setParam (p, "amp_mix", 0);
        setParam (p, "atk_mix", 1);
        const auto atkB = playNote (p, 57, 1.6, 0.2);
        const float early = correlation (allA, atkB, 0, roundToInt (0.015 * sr)), late = correlation (allA, atkB, roundToInt (0.6 * sr), roundToInt (0.3 * sr));
        std::cout << "      attack from B: first 15 ms match the all-A note " << String (early, 2) << ", the body " << String (late, 2) << std::endl;
        check (early < 0.8f && late > 0.95f, "attack from B: only the start of the note changes");
        setParam (p, "atk_mix", 0);
        setParam (p, "cyc_mix", 1);
        const auto cycB = playNote (p, 57, 1.6, 0.2);
        check (std::abs (correlation (allA, cycB, roundToInt (0.6 * sr), roundToInt (0.3 * sr))) < 0.9f, "cycles from B: the waveform changes");
        check (std::abs (rmsOf (cycB, 1.2, 1.5) / rmsOf (cycB, 0.2, 0.5) - ratioA) < 0.3f, "while the loudness still follows A's amp curve");
        setParam (p, "cyc_mix", 0);
        p.setBuiltIn (1, 1);                                      // Bowed: vibrato
        setParam (p, "pitch_mix", 1);
        Player t (p);
        t.on (57);
        float lo = 1.0e9f, hi = 0.0f;
        t.run (1.0);
        for (int i = 0; i < 24; ++i) { t.run (0.03);  const float f = pitchOf (t, 0.03);  lo = jmin (lo, f);  hi = jmax (hi, f); }
        const float cents = 1200.0f * std::log2 (hi / lo);
        setParam (p, "pitch_mix", 0);
        t.clear();  t.run (0.3);
        lo = 1.0e9f; hi = 0.0f;
        for (int i = 0; i < 24; ++i) { t.run (0.03);  const float f = pitchOf (t, 0.03);  lo = jmin (lo, f);  hi = jmax (hi, f); }
        const float centsA = 1200.0f * std::log2 (hi / lo);
        std::cout << "      pitch swing: with the bow's pitch curve " << String (cents, 1) << " cents, with the organ's " << String (centsA, 1) << " cents" << std::endl;
        check (cents > centsA + 8.0f, "pitch curve from B: the organ's cycles take on the bowed string's vibrato");
    }

    {   // the three cycle hybrids
        HybProcessor p;
        p.setBuiltIn (0, 2);  p.setBuiltIn (1, 4);                 // Flute and Brass
        setParam (p, "pitch_amt", 0);  setParam (p, "amp_amt", 0);  setParam (p, "atk_level", 0);
        setParam (p, "cyc_mix", 0.5f);
        std::array<AudioBuffer<float>, 3> out;
        for (int m = 0; m < 3; ++m) { setParam (p, "cyc_mode", (float) m);  out[(size_t) m] = playNote (p, 57, 0.8, 0.1); }
        const int from = roundToInt (0.4 * sr), n = roundToInt (0.3 * sr);
        const float c01 = correlation (out[0], out[1], from, n), c02 = correlation (out[0], out[2], from, n), c12 = correlation (out[1], out[2], from, n);
        std::cout << "      blend vs alternate " << String (c01, 2) << ", blend vs splice " << String (c02, 2) << ", alternate vs splice " << String (c12, 2) << std::endl;
        bool finite = true, loud = true;
        for (auto& b : out) { loud = loud && rmsOf (b, 0.4, 0.7) > 0.02f;  for (int i = 0; i < b.getNumSamples(); ++i) finite = finite && std::isfinite (b.getSample (0, i)); }
        check (finite && loud && c01 < 0.98f && c02 < 0.98f && c12 < 0.98f, "Blend, Alternate and Splice make three different hybrids of the same two sounds");
    }

    {   // a recording: written as a WAV, loaded, kept in the state
        const auto file = temp.getChildFile ("saw note.wav");
        {
            constexpr double rate = 44100.0;  const int n = (int) (rate * 1.5);
            AudioBuffer<float> b (2, n);
            for (int i = 0; i < n; ++i)
            {
                const double ph = std::fmod (i * 330.0 / rate, 1.0), env = jmin (1.0, i / (rate * 0.02)) * std::exp (-i / (rate * 1.2));
                b.setSample (0, i, (float) ((2.0 * ph - 1.0) * 0.6 * env));  b.setSample (1, i, b.getSample (0, i));
            }
            WavAudioFormat wav;
            auto stream = std::make_unique<FileOutputStream> (file);
            std::unique_ptr<AudioFormatWriter> w (wav.createWriterFor (stream.get(), rate, 2u, 16, StringPairArray(), 0));
            stream.release();
            w->writeFromAudioSampleBuffer (b, 0, n);
        }
        HybProcessor p;
        {   // a file is analysed in the background while the old sound keeps playing
            HybProcessor bg;  Player tb (bg);
            tb.on (57);  tb.run (0.2);
            const auto before = bg.getAnalysis (0);
            const auto r0 = bg.loadFile (0, file);
            const bool waiting = bg.isAnalysing (0) || bg.getAnalysis (0) != before;   // (it may already be done on a fast machine)
            float quietest = 1.0f;
            for (int i = 0; i < 40 && ! bg.waitForAnalysis (0); ++i) { tb.run (0.01); quietest = jmin (quietest, tb.rms (0.01)); }
            const bool done = bg.waitForAnalysis (10000);
            check (r0.wasOk() && waiting && done && bg.getSoundName (0) == "saw note" && bg.getAnalysis (0) != before && bg.getAnalysis (0)->pitched && ! bg.isAnalysing (0),
                   "a dropped file is analysed in the background and swapped in when ready");
            check (quietest > 0.01f || bg.getAnalysis (0) != before, "the old sound keeps playing (no dropout) while the new one is analysed");
            const auto noise = temp.getChildFile ("silence-ish.wav");
            {
                AudioBuffer<float> b (1, 22050);  b.clear();  b.setSample (0, 100, 0.5f);
                WavAudioFormat wav;  auto st = std::make_unique<FileOutputStream> (noise);
                std::unique_ptr<AudioFormatWriter> w (wav.createWriterFor (st.get(), 44100.0, 1u, 16, StringPairArray(), 0));  st.release();
                w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
            }
            const auto kept = bg.getAnalysis (0);
            bg.loadFile (0, noise);  bg.waitForAnalysis (10000);
            check (bg.getAnalysis (0) == kept && bg.getSoundName (0) == "saw note", "a file with nothing to cut into cycles is refused gracefully and the sound stays");
        }
        p.setSynchronousAnalysis (true);
        const auto res = p.loadFile (0, file);
        const auto a = p.getAnalysis (0);
        std::cout << "      loaded \"" << p.getSoundName (0) << "\": " << String (a->basePitch, 1) << " Hz, " << a->numCycles() << " cycles, attack " << roundToInt (a->attackSeconds * 1000.0f) << " ms" << std::endl;
        check (res.wasOk() && p.getBuiltInIndex (0) == -1 && a->pitched && std::abs (a->basePitch / 330.0f - 1.0f) < 0.01f && p.isModified(), "a WAV file loads into sound A and is cut into cycles at its pitch");
        Player t (p);  t.on (69);  t.run (0.5);
        check (std::abs (pitchOf (t, 0.2) / 440.0f - 1.0f) < 0.02f && t.rms (0.2) > 0.02f, "and plays in tune from the keyboard (A4 = 440 Hz)");
        check (p.loadFile (1, temp.getChildFile ("missing.wav")).failed() && p.getBuiltInIndex (1) >= 0, "a file that cannot be read is refused and the sound stays");
        {   // a project saved before Blend: it blended each part on its own, and still does
            HybProcessor old;  setParam (old, "pitch_mix", 1.0f);
            auto st = old.apvts.copyState();
            for (int i = st.getNumChildren(); --i >= 0;) if (st.getChild (i).getProperty ("id").toString() == "blend_adv") st.removeChild (i, nullptr);
            MemoryBlock mb;  if (auto xml = st.createXml()) AudioProcessor::copyXmlToBinary (*xml, mb);
            HybProcessor q2;  q2.setStateInformation (mb.getData(), (int) mb.getSize());
            check (getParam (q2, "blend_adv") > 0.5f && std::abs (getParam (q2, "pitch_mix") - 1.0f) < 1.0e-4f, "a project saved before Blend opens in Advanced mode and sounds as it did");
        }

        setParam (p, "cyc_mix", 0.37f);
        MemoryBlock state;  p.getStateInformation (state);
        HybProcessor q;  q.setStateInformation (state.getData(), (int) state.getSize());
        const auto qa = q.getAnalysis (0);
        std::cout << "      state: " << state.getSize() / 1024 << " kB" << std::endl;
        check (q.getSoundName (0) == "saw note" && q.getBuiltInIndex (0) == -1 && qa->numCycles() == a->numCycles() && std::abs (getParam (q, "cyc_mix") - 0.37f) < 1.0e-4f && ! q.isModified(),
               "the project state carries the recording and the settings");
        const auto x = playNote (p, 57, 0.5, 0.1), y = playNote (q, 57, 0.5, 0.1);
        check (correlation (x, y, 0, x.getNumSamples()) > 0.999f, "and the restored synth sounds the same");

        // user presets
        p.setUserPresetFolder (temp);
        check (p.saveUserPreset ("My Saw Hybrid").wasOk() && p.getUserPresetNames().contains ("My Saw Hybrid") && ! p.isModified(), "a user preset saves");
        p.initPatch();
        check (p.getBuiltInIndex (0) == 5 && p.getCurrentPresetName() == "Init", "Init goes back to the built-in sounds");
        check (p.loadUserPreset ("My Saw Hybrid") && p.getSoundName (0) == "saw note" && std::abs (getParam (p, "cyc_mix") - 0.37f) < 1.0e-4f, "and loads back with its recording");
        p.loadAdjacentPreset (1);
        check (p.getCurrentPresetName() == "Init", "the preset arrows wrap around");
        check (p.loadUserPreset ("My Saw Hybrid") && p.deleteUserPreset ("My Saw Hybrid") && p.getUserPresetNames().isEmpty(), "and a user preset can be deleted");
    }

    {   // playing: bend, mono legato, sounds swapped while notes are held
        HybProcessor p;  Player t (p);
        t.on (57);  t.run (0.4);
        t.pending.addEvent (MidiMessage::pitchWheel (1, 16383), 0);  t.run (0.4);
        const float bent = pitchOf (t, 0.15);
        check (std::abs (bent / 246.94f - 1.0f) < 0.02f, "the pitch wheel bends two semitones up");
        t.pending.addEvent (MidiMessage::pitchWheel (1, 8192), 0);
        for (int i = 0; i < 12; ++i) { p.setBuiltIn (i & 1, i % 6);  t.run (0.05); }
        check (t.finite() && t.peak() < 1.5f, "sounds can be swapped while a note is held");
        t.cc (123, 0);  t.run (1.5);
        check (t.rms (0.1) < 1.0e-4f, "all-notes-off silences it");
    }

    {   // the editor
        HybProcessor p;
        std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
        bool drawn = ed != nullptr;
        if (drawn)
        {
            const auto image = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            std::set<uint32> colours;
            for (int y = 0; y < image.getHeight(); y += 7) for (int x = 0; x < image.getWidth(); x += 7) colours.insert (image.getPixelAt (x, y).getARGB());
            drawn = colours.size() > 40;
            p.loadFactoryPreset (3);
            p.setBuiltIn (1, 2);
            ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        }
        check (drawn && ed->getWidth() == HybEditor::baseWidth && dynamic_cast<FileDragAndDropTarget*> (ed.get()) != nullptr, "the editor opens, draws, and takes dropped audio files");
        if (auto* target = dynamic_cast<FileDragAndDropTarget*> (ed.get()))
            check (target->isInterestedInFileDrag ({ "note.wav" }) && ! target->isInterestedInFileDrag ({ "notes.txt" }), "it accepts audio files only");
    }

    {   // Morph: one new wave between the two sounds. Each harmonic's level lies between A's and B's (half-way in decibels at 50%),
        // where Blend simply plays both waves at once
        auto harmonics = [] (int mode, float mix)
        {
            HybProcessor p;  p.setBuiltIn (0, 2);  p.setBuiltIn (1, 4);                    // a flute and a brass note
            for (const char* id : { "pitch_amt", "amp_amt", "atk_level", "pitch_mix", "amp_mix" }) setParam (p, id, 0.0f);
            setParam (p, "cyc_mode", (float) mode);  setParam (p, "cyc_mix", mix);
            const auto out = playNote (p, 57, 1.2, 0.1);
            std::vector<double> level;
            const int from = roundToInt (0.5 * sr), n = roundToInt (0.5 * sr);
            for (int k = 1; k <= 12; ++k)
            {
                double re = 0.0, im = 0.0;
                for (int i = 0; i < n; ++i)
                {
                    const double w = 0.5 - 0.5 * std::cos (MathConstants<double>::twoPi * i / (n - 1)), a = MathConstants<double>::twoPi * 220.0 * k * i / sr;
                    re += w * out.getSample (0, from + i) * std::cos (a);  im += w * out.getSample (0, from + i) * std::sin (a);
                }
                level.push_back (4.0 * std::sqrt (re * re + im * im) / n + 1.0e-7);
            }
            return level;
        };
        const auto a = harmonics (3, 0.0f), b = harmonics (3, 1.0f), half = harmonics (3, 0.5f), blend = harmonics (0, 0.5f), plainA = harmonics (0, 0.0f);
        auto miss = [&] (const std::vector<double>& x)                  // how far, in dB, the harmonics are from half-way between A's and B's
        {
            std::vector<double> d;
            for (size_t k = 0; k < x.size(); ++k) d.push_back (20.0 * std::log10 (x[k]) - 10.0 * std::log10 (a[k] * b[k]));
            double mean = 0.0, dev = 0.0;
            for (double v : d) mean += v / (double) d.size();
            for (double v : d) dev += std::abs (v - mean) / (double) d.size();
            return dev;
        };
        double same = 0.0;
        for (size_t k = 0; k < a.size(); ++k) if (plainA[k] > 0.01 * plainA[0]) same = jmax (same, std::abs (20.0 * std::log10 (a[k] / plainA[k])));   // the harmonics that are there
        std::cout << "      Morph at 50%: its harmonics are " << String (miss (half), 1) << " dB from half-way between the two sounds (Blend: " << String (miss (blend), 1)
                  << " dB); Morph at 0% is within " << String (same, 1) << " dB of sound A" << std::endl;
        check (miss (half) < 2.0 && miss (blend) > 2.0 * miss (half), "Morph makes one wave half-way between the two sounds; Blend does not");
        check (same < 1.5, "and Morph at 0% is sound A itself");
        HybProcessor p;  setParam (p, "cyc_mode", 3.0f);  Player t (p);
        for (int n = 0; n < 8; ++n) t.on (40 + n * 5);
        for (int i = 0; i < 20; ++i) { setParam (p, "cyc_mix", (float) i / 19.0f);  t.run (0.05); }
        check (t.finite() && t.peak() < 1.0f, "eight morphing notes with the mix moving stay clean");
    }

    {   // Blend: the main slider, its moves (time, velocity, note range, XY), smoothing and CPU
        // How a note sounds is judged by the shape of its first 12 harmonics (levels in dB relative to the loudest):
        // curves and attack are off so only the cycles differ.
        auto shapeOf = [] (const AudioBuffer<float>& out, double f0, double from, double len)
        {
            std::vector<double> lv;
            const int a = roundToInt (from * sr), n = roundToInt (len * sr);
            for (int k = 1; k <= 12; ++k)
            {
                double re = 0.0, im = 0.0;
                for (int i = 0; i < n && a + i < out.getNumSamples(); ++i)
                {
                    const double w = 0.5 - 0.5 * std::cos (MathConstants<double>::twoPi * i / (n - 1)), ph = MathConstants<double>::twoPi * f0 * k * i / sr;
                    re += w * out.getSample (0, a + i) * std::cos (ph);  im += w * out.getSample (0, a + i) * std::sin (ph);
                }
                lv.push_back (std::sqrt (re * re + im * im) + 1.0e-9);
            }
            const double top = *std::max_element (lv.begin(), lv.end());
            for (auto& v : lv) v = jmax (-60.0, 20.0 * std::log10 (v / top));
            return lv;
        };
        auto dist = [] (const std::vector<double>& x, const std::vector<double>& y) { double d = 0.0; for (size_t k = 0; k < x.size(); ++k) d += std::abs (x[k] - y[k]); return d / (double) x.size(); };
        auto fresh = [] (std::unique_ptr<HybProcessor>& p)
        {
            p = std::make_unique<HybProcessor>();  p->setBuiltIn (0, 2);  p->setBuiltIn (1, 4);      // flute (A) and brass (B)
            for (const char* id : { "pitch_amt", "amp_amt", "atk_level" }) setParam (*p, id, 0.0f);
            setParam (*p, "cyc_mode", 3.0f);  setParam (*p, "fade_in", 2.0f);
        };
        auto note = [] (HybProcessor& p, int n, int vel, double held)
        {
            Player t (p);  p.reset();  t.on (n, vel);  t.run (held);  return t.out;
        };
        const double f57 = 220.0;
        std::unique_ptr<HybProcessor> p;
        fresh (p);  const auto shA = shapeOf (note (*p, 57, 100, 0.8), f57, 0.4, 0.3);
        setParam (*p, "blend", 1.0f);  const auto shB = shapeOf (note (*p, 57, 100, 0.8), f57, 0.4, 0.3);
        setParam (*p, "blend", 0.5f);  const auto shH = shapeOf (note (*p, 57, 100, 0.8), f57, 0.4, 0.3);
        const double ab = dist (shA, shB);
        std::cout << "      flute vs brass: " << String (ab, 1) << " dB apart; Blend 50% is " << String (dist (shH, shA), 1) << " from A and " << String (dist (shH, shB), 1) << " from B" << std::endl;
        check (ab > 3.0 && dist (shH, shA) > 0.25 * ab && dist (shH, shB) > 0.25 * ab, "the Blend slider moves every part from A to B; half-way sounds like neither");

        fresh (p);  setParam (*p, "time_amt", 1.0f);  setParam (*p, "time_len", 1000.0f);
        {
            const auto out = note (*p, 57, 100, 1.6);
            const auto early = shapeOf (out, f57, 0.05, 0.15), late = shapeOf (out, f57, 1.3, 0.25);
            std::cout << "      over time: start " << String (dist (early, shA), 1) << " dB from A, end " << String (dist (late, shB), 1) << " dB from B" << std::endl;
            check (dist (early, shA) < 0.4 * ab && dist (late, shB) < 0.4 * ab, "Blend over Time: each note starts as A and becomes B");
        }
        setParam (*p, "time_amt", 0.0f);  setParam (*p, "vel_amt", 1.0f);
        {
            const auto soft = shapeOf (note (*p, 57, 12, 0.8), f57, 0.4, 0.3), hard = shapeOf (note (*p, 57, 127, 0.8), f57, 0.4, 0.3);
            check (dist (soft, shA) < 0.4 * ab && dist (hard, shB) < 0.4 * ab, "Blend over Velocity: soft notes are A, hard notes are B");
        }
        setParam (*p, "vel_amt", 0.0f);  setParam (*p, "key_amt", 1.0f);  setParam (*p, "key_lo", 48.0f);  setParam (*p, "key_hi", 72.0f);
        {
            const auto lo = shapeOf (note (*p, 45, 100, 0.8), 110.0, 0.4, 0.3), hi = shapeOf (note (*p, 72, 100, 0.8), 523.25, 0.4, 0.3);
            setParam (*p, "key_amt", 0.0f);
            const auto loA = shapeOf (note (*p, 45, 100, 0.8), 110.0, 0.4, 0.3);
            setParam (*p, "blend", 1.0f);  const auto hiB = shapeOf (note (*p, 72, 100, 0.8), 523.25, 0.4, 0.3);
            setParam (*p, "blend", 0.0f);  const auto hiA = shapeOf (note (*p, 72, 100, 0.8), 523.25, 0.4, 0.3);
            check (dist (lo, loA) < 1.0 && dist (hi, hiB) < dist (hi, hiA), "Blend over Note Range: low notes are A, high notes are B");
        }
        fresh (p);  setParam (*p, "xy_x", 1.0f);
        {
            const auto x = shapeOf (note (*p, 57, 100, 0.8), f57, 0.4, 0.3);
            setParam (*p, "xy_x", 0.0f);  setParam (*p, "xy_y", 1.0f);
            const auto y = shapeOf (note (*p, 57, 100, 0.8), f57, 0.4, 0.3);
            check (dist (x, shB) < 0.3 * ab && dist (y, shA) < 0.3 * ab, "XY pad: X moves the timbre (cycles, attack) to B, Y the movement (pitch and amp curves)");
        }
        fresh (p);  setParam (*p, "time_amt", 1.0f);  setParam (*p, "time_len", 500.0f);  setParam (*p, "mod_cyc", 0.0f);
        {
            const auto late = shapeOf (note (*p, 57, 100, 1.2), f57, 0.9, 0.25);
            check (dist (late, shA) < 0.3 * ab, "the target switches: with Cycles off the moves leave the waveform alone");
        }
        fresh (p);
        {   // jumping the Blend slider while a note is held: no click (the biggest sample step stays near the steady sound's)
            Player t (*p);  t.on (57);  t.run (0.5);
            auto steadyStep = [&t] (double from)
            {
                float m = 0.0f;
                for (int i = roundToInt (from * sr) + 1; i < t.out.getNumSamples(); ++i) m = jmax (m, std::abs (t.out.getSample (0, i) - t.out.getSample (0, i - 1)));
                return m;
            };
            const float stepA = steadyStep (0.3);
            const int at = t.out.getNumSamples();
            setParam (*p, "blend", 1.0f);  t.run (0.3);
            float jump = 0.0f;
            for (int i = at + 1; i < at + roundToInt (0.06 * sr); ++i) jump = jmax (jump, std::abs (t.out.getSample (0, i) - t.out.getSample (0, i - 1)));
            const float stepB = steadyStep (0.65);
            std::cout << "      biggest step: A " << String (stepA, 3) << ", B " << String (stepB, 3) << ", during the jump " << String (jump, 3) << std::endl;
            check (t.finite() && jump < 1.3f * jmax (stepA, stepB), "moving Blend is smoothed: no zipper or click");
        }
        fresh (p);  setParam (*p, "time_amt", 1.0f);  setParam (*p, "time_len", 1500.0f);  setParam (*p, "vel_amt", 0.4f);
        setParam (*p, "master", 0.12f);                  // sixteen notes at once: the volume down, as a player would
        {   // 16 voices morphing at once (every voice building a new wave all the time): how fast compared with real time
            Player t (*p);
            for (int n = 0; n < 16; ++n) t.on (36 + n * 3, 60 + n * 4);
            const auto t0 = Time::getMillisecondCounterHiRes();
            t.run (2.0);
            const double ms = Time::getMillisecondCounterHiRes() - t0, load = ms / 2000.0;
            std::cout << "      16 morphing voices: " << String (load * 100.0, 1) << " % of one core (real time = 100 %), peak " << String (t.peak(), 3) << (t.finite() ? "" : " NOT FINITE") << std::endl;
            check (t.finite() && t.peak() < 1.0f && load < 0.5, "16 voices blending at once stay clean and well inside real time");
        }
        {   // presets
            HybProcessor q;  bool ok = true;
            for (int i = 0; i < (int) q.getFactoryPresets().size(); ++i)
            {
                q.loadFactoryPreset (i);
                const auto out = playNote (q, 57, 0.8, 0.3);
                const float r = rmsOf (out, 0.1, 0.8), pk = out.getMagnitude (0, out.getNumSamples());
                if (! (r > 0.01f && pk < 1.0f)) { ok = false; std::cout << "      preset " << q.getFactoryPresets()[(size_t) i].name << ": rms " << r << " peak " << pk << std::endl; }
            }
            check (ok, "every factory preset (the per-part ones and the new Blend ones) plays cleanly");
        }
    }

    // wind controllers and MPE
    skweepy::checks::controllerChecks<HybProcessor> ([] (HybProcessor&) {}, [] (bool ok, const String& what) { check (ok, what); });

    temp.deleteRecursively();
    {   // the loudness controls
        HybProcessor p;
        loudcheck::Rig rig { p, p.apvts, p.loudness, [&p] { p.loadFactoryPreset (1); } };
        loudcheck::checkLoudness (rig, check);
    }
    {   // MAP: controllers and modulators onto any parameter (the Blend slider is the one listened to)
        mapcheck::Options o;
        o.param = "blend";
        o.loadPreset = [] (AudioProcessor& p) { static_cast<HybProcessor&> (p).loadFactoryPreset (1); };
        mapcheck::checkMap<HybProcessor> (check, o);
    }
    {   // MAP: Mockingbird's own four modulators, each doing what its name says (A = Organ: steady; B = Bowed: vibrato in its pitch curve)
        HybProcessor p;
        p.setBuiltIn (0, 5);  p.setBuiltIn (1, 1);
        setParam (p, "pitch_mix", 1.0f);  setParam (p, "time_len", 500.0f);
        auto& m = p.modMap;
        StringArray names;
        for (int i = 0; i < m.numOwnSources(); ++i) names.add (m.source (i).name + (m.source (i).bipolar ? " (-1..+1)" : " (0..1)"));
        check (names == StringArray { "Over Time (0..1)", "Vibrato (-1..+1)", "Amp Curve (0..1)", "Pitch Curve (-1..+1)" }, "the MAP sources of its own: " + names.joinIntoString (", "));
        enum { overTime = 0, vibrato, ampCurve, pitchCurve };

        struct Span { float lo = 1.0e9f, hi = -1.0e9f;  void add (float v) { lo = jmin (lo, v);  hi = jmax (hi, v); } };
        Player t (p);
        const double oneBlock = (double) block / sr;
        auto watch = [&] (double seconds, std::array<Span, 4>& span, bool* rising = nullptr)
        {
            float last = m.sourceValue (overTime);
            for (int b = 0; b < roundToInt (seconds / oneBlock); ++b)
            {
                t.run (oneBlock);
                for (int i = 0; i < 4; ++i) span[(size_t) i].add (m.sourceValue (i));
                if (rising != nullptr && m.sourceValue (overTime) < last) *rising = false;
                last = m.sourceValue (overTime);
            }
        };
        auto show = [] (const char* when, const std::array<Span, 4>& s)
        {
            std::cout << "      " << String (when).paddedRight (' ', 26) << "Over Time " << String (s[0].lo, 3) << ".." << String (s[0].hi, 3) << "  Vibrato " << String (s[1].lo, 3) << ".." << String (s[1].hi, 3)
                      << "  Amp Curve " << String (s[2].lo, 3) << ".." << String (s[2].hi, 3) << "  Pitch Curve " << String (s[3].lo, 3) << ".." << String (s[3].hi, 3) << std::endl;
        };

        std::array<Span, 4> silent, early, held, wheel, half, released, after;
        watch (0.2, silent);
        show ("before any note", silent);
        bool rest = true;
        for (auto& s : silent) rest = rest && std::abs (s.lo) < 1.0e-6f && std::abs (s.hi) < 1.0e-6f;
        check (rest, "with no note played all four are at rest");

        bool rising = true;
        t.on (57);
        watch (0.25, early, &rising);
        const float halfWay = m.sourceValue (overTime);
        watch (0.75, held, &rising);
        show ("a held note, first 0.25 s", early);  show ("the next 0.75 s", held);
        check (rising && early[overTime].lo < 0.03f && std::abs (halfWay - 0.5f) < 0.03f && std::abs (held[overTime].hi - 1.0f) < 1.0e-6f && std::abs (m.sourceValue (overTime) - 1.0f) < 1.0e-6f,
               "Over Time climbs from 0 to 1 across the Blend Time (0.5 s: " + String (halfWay, 3) + " after 0.25 s) and stays there");
        check (std::abs (early[vibrato].lo) < 1.0e-6f && std::abs (early[vibrato].hi) < 1.0e-6f && std::abs (held[vibrato].lo) < 1.0e-6f && std::abs (held[vibrato].hi) < 1.0e-6f, "Vibrato is still while the mod wheel is down");
        check (held[ampCurve].hi > 0.5f && held[ampCurve].hi <= 1.0f && held[ampCurve].lo > 0.0f, "Amp Curve follows the loudness movement of the note");
        const Span& bow = held[pitchCurve];
        check (bow.lo < -0.2f && bow.hi > 0.2f && bow.lo >= -1.0f && bow.hi <= 1.0f, "Pitch Curve swings both ways with the bowed string's vibrato (21 cents each way in the recording: "
                                                                                       + String (bow.lo * 50.0f, 1) + " to " + String (bow.hi * 50.0f, 1) + " cents)");

        t.cc (1, 127);
        watch (0.5, wheel);
        t.cc (1, 64);
        watch (0.5, half);
        show ("mod wheel up", wheel);  show ("mod wheel half-way", half);
        check (wheel[vibrato].lo < -0.97f && wheel[vibrato].hi > 0.97f && wheel[vibrato].lo >= -1.0f && wheel[vibrato].hi <= 1.0f, "Vibrato swings -1 to +1 with the mod wheel all the way up");
        check (std::abs (half[vibrato].hi - 64.0f / 127.0f) < 0.03f && std::abs (half[vibrato].lo + 64.0f / 127.0f) < 0.03f, "and half as far with the wheel half-way");

        // the same vibrato, routed: Vibrato x 0.25 onto the Blend slider at 50% moves what is heard by a quarter of its range each way
        setParam (p, "blend", 0.5f);
        const int blend = m.indexOf ("blend");
        t.cc (1, 127);
        const int route = m.addModRoute (vibrato, blend, 0.25f);
        Span heardBlend;
        for (int b = 0; b < roundToInt (0.5 / oneBlock); ++b) { t.run (oneBlock);  heardBlend.add (m.heardValue (blend)); }
        check (route >= 0 && std::abs (heardBlend.lo - 0.25f) < 0.02f && std::abs (heardBlend.hi - 0.75f) < 0.02f && std::abs (getParam (p, "blend") - 0.5f) < 1.0e-6f,
               "Vibrato x 0.25 onto Blend at 50%: heard from " + String (heardBlend.lo, 3) + " to " + String (heardBlend.hi, 3) + ", the slider itself still at 50%");
        m.removeRoute (route);
        t.cc (1, 0);

        t.off (57);
        const float atRelease = m.sourceValue (ampCurve);
        watch (0.1, released);
        const float soonAfter = m.sourceValue (ampCurve);
        watch (2.0, after);
        std::array<Span, 4> gone;
        watch (0.1, gone);
        show ("after the key is released", after);
        bool restAgain = true;
        for (auto& s : gone) restAgain = restAgain && std::abs (s.lo) < 1.0e-6f && std::abs (s.hi) < 1.0e-6f;
        check (soonAfter < atRelease && soonAfter > 0.0f && restAgain && t.finite(),
               "Amp Curve dies away with the release (" + String (atRelease, 3) + ", then " + String (soonAfter, 3) + " 0.1 s later), and with the note gone all four are at rest again");
    }
    {   // MAP on the screen: the pill, the panel, picking a control, dragging a modulator onto one
        HybProcessor p;
        std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
        mapcheck::checkMapUi (*ed, p.modMap, check);
    }
    {   // MAP on the screen, Mockingbird's own controls: the pill's place in the header, the XY pad (two parameters, so two
        // targets), the A-to-B rows with their A and B buttons, Mono in its frame, and every parameter reached by a drop
        using namespace mapcheck::screen;
        using skweepy::ui::MapButton;
        std::cout << "---- mapping, on the screen: Mockingbird's own controls" << std::endl;
        const auto say = [] (const String& s) { std::cout << "      " << s << std::endl; };
        HybProcessor p;
        std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
        auto& m = p.modMap;
        const auto value = [&m] (const String& id) { return m.param (m.indexOf (id))->getValue(); };
        const auto allValues = [&m] { std::vector<float> v;  for (int i = 0; i < m.numParams(); ++i) v.push_back (m.param (i)->getValue());  return v; };
        const auto unmoved = [] (const std::vector<float>& a, const std::vector<float>& b)
        {
            bool ok = a.size() == b.size();
            for (size_t i = 0; ok && i < a.size(); ++i) ok = std::abs (a[i] - b[i]) < 1.0e-6f;
            return ok;
        };
        Witness witness;
        for (auto* q : p.getParameters()) q->addListener (&witness);

        auto* pill = MapButton::findIn (*ed);
        std::vector<skweepy::ui::LoudnessButton*> louds;
        collect (*ed, louds, nullptr);
        check (pill != nullptr && louds.size() == 1, "the editor has one MAP pill and one loudness pill");
        if (pill != nullptr && louds.size() == 1)
        {
            // ---- the pill's place: in the header, right beside the loudness pill, over nothing else
            auto* host = pill->getParentComponent();
            const auto pillAt = pill->getBounds(), loud = louds[0]->getBounds();
            StringArray under;
            for (auto* c : host->getChildren())
                if (c != pill && c->isVisible() && c->getBounds().intersects (pillAt)) under.add (c->getName().isNotEmpty() ? c->getName() : String (typeid (*c).name()));
            say ("the MAP pill is at " + pillAt.toString() + ", the loudness pill at " + loud.toString());
            check (pillAt.getWidth() == 52 && pillAt.getHeight() == 28 && pillAt.getCentreY() == loud.getCentreY() && loud.getX() - pillAt.getRight() >= 4 && loud.getX() - pillAt.getRight() <= 12,
                   "the MAP pill is 52 x 28, level with the loudness pill and right beside it (" + String (loud.getX() - pillAt.getRight()) + " px apart)");
            check (under.isEmpty() && pillAt.getY() >= 8 && pillAt.getBottom() <= 60 - 8, "it lies in the header and over no other control" + (under.isEmpty() ? String() : " (it touches " + under.joinIntoString (", ") + ")"));

            // ---- the controls that name their parameter
            std::vector<Tagged> tagged;
            collectTagged (*ed, tagged, nullptr);
            int named = 0, none = 0;
            StringArray ids, bad;
            for (const auto& t : tagged)
            {
                if (t.id.isEmpty()) { ++none;  continue; }
                ++named;
                ids.add (t.id);
                if (m.indexOf (t.id) < 0 || p.apvts.getParameter (t.id) == nullptr) bad.add (t.id);
            }
            say (String (named) + " controls name their parameter: " + ids.joinIntoString (" ") + "; " + String (none) + " buttons say they are no parameter's");
            check (named == 9 && bad.isEmpty(), "every control that names its parameter names a real one (the five A-to-B rows, the two halves of the XY pad and its two captions)"
                                                    + (bad.isEmpty() ? String() : ": not real: " + bad.joinIntoString (" ")));
            check (none == 8, "the eight buttons that open a menu or a dialog (presets, Save, the sounds, Load file) say they are no parameter's");

            // ---- with the panel closed the XY pad is a pad: the two MAP targets let the mouse through, and a drag moves both parameters
            auto* movementHalf = taggedWith (*ed, "xy_y");
            auto* timbreHalf = taggedWith (*ed, "xy_x");
            auto* pad = movementHalf != nullptr ? movementHalf->getParentComponent() : nullptr;
            check (movementHalf != nullptr && timbreHalf != nullptr && pad != nullptr && timbreHalf->getParentComponent() == pad, "the XY pad has a Movement half and a Timbre half for MAP");
            if (pad != nullptr && timbreHalf != nullptr)
            {
                const auto top = host->getLocalPoint (movementHalf, movementHalf->getLocalBounds().getCentre()), low = host->getLocalPoint (timbreHalf, timbreHalf->getLocalBounds().getCentre());
                const bool through = host->getComponentAt (top) == pad && host->getComponentAt (low) == pad;
                witness.reset();
                const auto from = pad->getLocalBounds().getCentre().toFloat(), to = from + Point<float> (30.0f, -25.0f);
                pad->mouseDown (mouse (*pad, from, from, false));
                pad->mouseDrag (mouse (*pad, to, from, true));
                pad->mouseUp (mouse (*pad, to, from, true));
                const float x = value ("xy_x"), y = value ("xy_y");
                say ("panel closed, the pad dragged up and to the right of its middle: Timbre " + String (x, 3) + ", Movement " + String (y, 3));
                check (through && x > 0.6f && x < 0.95f && y > 0.6f && y < 0.95f && witness.begins == 2 && witness.ends == 2,
                       "with the MAP panel closed the pad is a pad: the mouse goes through the two halves, and a drag moves Timbre and Movement");
            }

            // ---- with the panel closed a click on A or B is an edit, made as one gesture
            auto* blendRow = taggedWith (*ed, "blend");
            std::vector<TextButton*> ab;
            if (blendRow != nullptr) collect (*blendRow, ab, nullptr);
            check (blendRow != nullptr && ab.size() == 2 && ab[0]->getButtonText() == "A" && ab[1]->getButtonText() == "B", "the Blend row has its A and B buttons");
            if (ab.size() == 2)
            {
                witness.reset();
                ab[1]->onClick();
                check (std::abs (value ("blend") - 1.0f) < 1.0e-6f && witness.begins == 1 && witness.ends == 1, "with the MAP panel closed a click on B sends Blend all the way to B, as one gesture");
                ab[0]->onClick();
                check (std::abs (value ("blend")) < 1.0e-6f, "and a click on A sends it back");
            }

            // ---- the panel open
            pill->mouseUp (click (*pill));
            auto* panel = pill->getPanel();
            check (panel != nullptr && m.isPicking(), "the MAP panel opens");
            if (panel != nullptr && pad != nullptr && timbreHalf != nullptr && ab.size() == 2)
            {
                const auto centreOf = [&] (Component& c) { return host->getLocalPoint (&c, c.getLocalBounds().getCentre()); };
                const auto clearOf = [&] (Point<int> at)                             // the card is in the way: move it, as the player would
                {
                    if (panel->getBounds().contains (at)) panel->moveTo ({ at.x > host->getWidth() / 2 ? 4 : host->getWidth(), at.y > host->getHeight() / 2 ? 4 : host->getHeight() });
                    return ! panel->getBounds().contains (at);
                };
                const int lfoA = m.numOwnSources(), lfoB = lfoA + 1;
                say ("the panel: " + panel->getBounds().toString() + ", " + String (panel->numChips()) + " modulators");

                // ---- click to pick, on the custom controls
                {
                    const auto top = centreOf (*movementHalf), low = centreOf (*timbreHalf);
                    clearOf (top);  clearOf (low);
                    check (host->getComponentAt (top) == movementHalf && host->getComponentAt (low) == timbreHalf && panel->controlAt (top) == movementHalf && panel->controlAt (low) == timbreHalf,
                           "with the panel open the XY pad is two targets: Movement above, Timbre below");
                    struct Half { Component* c;  const char* id; };
                    for (const auto& h : { Half { movementHalf, "xy_y" }, Half { timbreHalf, "xy_x" } })
                    {
                        const auto before = allValues();
                        witness.reset();
                        h.c->mouseDown (pressOn (*h.c));
                        panel->tick();
                        const bool picked = panel->pickedParam() == m.indexOf (h.id) && m.isHeld (m.indexOf (h.id)) && witness.begins == 1;
                        const String said = panel->statusText();
                        h.c->mouseUp (pressOn (*h.c));
                        panel->tick();
                        check (picked && witness.ends == 1 && ! m.isHeld (m.indexOf (h.id)) && witness.changed.empty() && unmoved (before, allValues()) && said.contains ("picked"),
                               "a press on the pad's " + m.paramName (m.indexOf (h.id)) + " half picks that one parameter and moves nothing; it says: \"" + said + "\"");
                    }

                    {   // the pad itself (what little of it shows between its targets) moves nothing while the panel is open
                        const auto before = allValues();
                        witness.reset();
                        const auto from = pad->getLocalBounds().getCentre().toFloat(), to = from + Point<float> (30.0f, -25.0f);
                        pad->mouseDown (mouse (*pad, from, from, false));
                        pad->mouseDrag (mouse (*pad, to, from, true));
                        pad->mouseUp (mouse (*pad, to, from, true));
                        panel->tick();
                        check (witness.begins == 0 && witness.ends == 0 && witness.changed.empty() && unmoved (before, allValues()), "and the pad's dot cannot be moved by mistake while the panel is open");
                    }

                    // A and B: the click is a gesture, so it is seen even when the slider is at that end already, and the value is put back
                    panel->tick();
                    const auto before = allValues();
                    ab[1]->onClick();
                    const bool went = std::abs (value ("blend") - 1.0f) < 1.0e-6f;
                    panel->tick();
                    const bool pickedB = panel->pickedParam() == m.indexOf ("blend");
                    panel->tick();
                    const bool backB = unmoved (before, allValues());
                    check (went && pickedB && backB, "with the panel open a click on B picks Blend: the click reaches the slider, and its value is put back (" + String (value ("blend"), 3) + ")");
                    const auto routeTo = [&m] (int source, const char* id)
                    {
                        for (int i = 0; i < skweepy::map::maxRoutes; ++i)
                            if (m.route (i).kind == skweepy::map::mod && m.route (i).source == source && m.route (i).param == m.indexOf (id)) return i;
                        return -1;
                    };
                    panel->clickSource (lfoB);                                           // Blend is picked: a click on a modulator connects it
                    check (routeTo (lfoB, "blend") >= 0 && m.numRoutes() == 1 && panel->pickedParam() < 0, "and a click on a modulator after that connects it to Blend");
                    panel->clickSource (lfoA);                                           // the other way round: the modulator first, then A
                    const bool lit = panel->litSource() == lfoA;
                    ab[0]->onClick();                                                    // Blend is at A already: nothing changes, and the click is seen all the same
                    panel->tick();
                    check (lit && routeTo (lfoA, "blend") >= 0 && m.numRoutes() == 2 && panel->litSource() < 0 && unmoved (before, allValues()),
                           "a modulator clicked first, then A (the slider is at A already): the click is seen all the same, and LFO A is connected to Blend");
                    m.clear();
                    panel->tick();
                }

                // ---- a modulator dropped on the custom controls (the per-part rows are dimmed until Advanced is on: a drop reaches them all the same)
                {
                    struct Spot { String what;  Component* in;  Point<int> at;  const char* id;  int source; };
                    std::vector<Spot> spots;
                    spots.push_back ({ "the XY pad's Movement half", movementHalf, movementHalf->getLocalBounds().getCentre(), "xy_y", lfoA });
                    spots.push_back ({ "the XY pad's Timbre half", timbreHalf, timbreHalf->getLocalBounds().getCentre(), "xy_x", lfoB });
                    if (auto* name = taggedWith (*ed, "xy_y", 1)) spots.push_back ({ "the pad's MOVEMENT caption", name, name->getLocalBounds().getCentre(), "xy_y", 0 });
                    if (auto* name = taggedWith (*ed, "xy_x", 1)) spots.push_back ({ "the pad's TIMBRE caption", name, name->getLocalBounds().getCentre(), "xy_x", 1 });
                    spots.push_back ({ "the Blend row's name", blendRow, { 40, blendRow->getHeight() / 2 }, "blend", 0 });
                    spots.push_back ({ "the Blend row's B button", ab[1], ab[1]->getLocalBounds().getCentre(), "blend", 1 });
                    int rowNumber = 0;
                    for (const char* id : { "cyc_mix", "pitch_mix", "amp_mix", "atk_mix" })
                        if (auto* row = taggedWith (*ed, id))
                        {
                            std::vector<TextButton*> buttons;
                            collect (*row, buttons, nullptr);
                            if (buttons.size() != 2) continue;
                            auto* b = buttons[(size_t) (rowNumber & 1)];
                            if (rowNumber < 2) spots.push_back ({ String ("the dimmed ") + id + " row's " + b->getButtonText() + " button", b, b->getLocalBounds().getCentre(), id, 2 + (rowNumber & 1) });
                            else               spots.push_back ({ String ("the dimmed ") + id + " row's name", row, { 30, row->getHeight() / 2 }, id, lfoA });
                            ++rowNumber;
                        }
                    int good = 0;
                    StringArray failed;
                    const auto before = allValues();
                    witness.reset();
                    for (const auto& s : spots)
                    {
                        const auto at = host->getLocalPoint (s.in, s.at);
                        clearOf (at);
                        panel->dragTo (s.source, at);
                        const bool outlined = panel->isDragging() && ! panel->outlined().isEmpty() && panel->outlined().contains (at);
                        const int r = panel->dropAt (s.source, at);
                        const auto v = m.route (r);
                        const bool ok = outlined && r >= 0 && v.kind == skweepy::map::mod && v.source == s.source && v.param == m.indexOf (s.id) && panel->selectedRoute() == r && ! panel->isDragging();
                        if (ok) ++good; else failed.add (s.what);
                        say (m.source (s.source).name + " dropped on " + s.what + ": " + (r >= 0 ? "\"" + panel->statusText() + "\"" : String ("no route")));
                    }
                    check (spots.size() == 10 && good == (int) spots.size(), "a modulator dropped on a custom control makes a route to its parameter (" + String (good) + " of " + String ((int) spots.size())
                                                                                + ": both halves of the pad, its captions, the rows' names, their A and B buttons)" + (failed.isEmpty() ? String() : "; not: " + failed.joinIntoString (", ")));
                    check (witness.changed.empty() && witness.begins == 0 && unmoved (before, allValues()), "and nothing is moved to find them: they name their parameter");
                    panel->tick();
                    check (panel->numRows() == good && m.numRoutes() == good, "the list shows the " + String (good) + " routes");
                    m.clear();
                    panel->tick();
                }

                // ---- where a drop finds nothing, and Mono's frame
                {
                    std::vector<ToggleButton*> toggles;
                    collect (*ed, toggles, panel);
                    ToggleButton* mono = nullptr;
                    for (auto* t : toggles) if (t->getButtonText() == "Mono") mono = t;
                    auto* frame = mono != nullptr ? mono->getParentComponent() : nullptr;
                    auto* playPanel = frame != nullptr ? frame->getParentComponent() : nullptr;
                    check (playPanel != nullptr && playPanel != host && dynamic_cast<skweepy::wt::Panel*> (playPanel) != nullptr, "Mono sits in a frame of its own inside the Play panel");
                    if (playPanel != nullptr && playPanel != host)
                    {
                        const auto beside = host->getLocalPoint (frame, Point<int> (3, 3));
                        const auto title = host->getLocalPoint (playPanel, Point<int> (playPanel->getWidth() / 2, 12)), corner = host->getLocalPoint (playPanel, Point<int> (3, playPanel->getHeight() - 3));
                        clearOf (beside);  clearOf (title);  clearOf (corner);
                        const bool besideOk = ! mono->getBounds().contains (Point<int> (3, 3)) && panel->controlAt (beside) == mono;
                        const int r = panel->dropAt (lfoA, beside);
                        check (besideOk && r >= 0 && m.route (r).param == m.indexOf ("mono") && ! mono->getToggleState(), "a modulator dropped just beside the Mono switch finds Mono, and leaves it off");
                        check (panel->controlAt (title) == nullptr && panel->controlAt (corner) == nullptr, "one dropped on the empty Play panel finds nothing");
                        m.clear();
                    }
                    int quiet = 0, buttons = 0;
                    Point<int> last;
                    for (const auto& t : tagged)
                        if (t.id.isEmpty())
                        {
                            ++buttons;
                            last = centreOf (*t.control);
                            clearOf (last);
                            if (panel->controlAt (last) == nullptr) ++quiet;
                        }
                    const int routes = m.numRoutes();
                    const bool noRoute = buttons > 0 && panel->dropAt (lfoA, last) < 0 && m.numRoutes() == routes && panel->litSource() == lfoA;
                    panel->clickSource (lfoA);
                    check (quiet == buttons && noRoute && panel->litSource() < 0, "the buttons that are no parameter's are not outlined under a dragged modulator, and a drop on one makes no route (" + String (quiet) + " of " + String (buttons) + ")");
                }

                // ---- every parameter: is there a control on the screen that a dropped modulator reaches?
                {
                    std::set<int> reached;
                    int tried = 0;
                    const auto onScreen = [&ed] (Component* c)                           // visible, and so is everything it sits in
                    {
                        for (; c != nullptr && c != ed.get(); c = c->getParentComponent()) if (! c->isVisible()) return false;
                        return c != nullptr;
                    };
                    const auto sweep = [&] (Component& root)
                    {
                        std::vector<Component*> all;
                        collect (root, all, panel);
                        for (auto* c : all)
                        {
                            const bool control = dynamic_cast<Slider*> (c) != nullptr || dynamic_cast<ComboBox*> (c) != nullptr || dynamic_cast<Button*> (c) != nullptr
                                                 || c->getProperties().contains (skweepy::ui::mapParamProperty);
                            if (! control || ! onScreen (c)) continue;
                            const auto at = centreOf (*c);
                            if (! host->getLocalBounds().contains (at) || ! clearOf (at)) continue;
                            ++tried;
                            const int r = panel->dropAt (lfoA, at);
                            if (r >= 0) { reached.insert (m.route (r).param);  m.removeRoute (r); }
                            else if (panel->litSource() >= 0) panel->clickSource (panel->litSource());
                        }
                    };
                    const auto before = allValues();
                    sweep (*ed);
                    const int onMain = (int) reached.size(), triedMain = tried;
                    StringArray missingOwn;
                    int own = 0;
                    for (int i = 0; i < m.numParams(); ++i)
                        if (! m.paramId (i).startsWith ("lufs_")) { ++own;  if (reached.count (i) == 0) missingOwn.add (m.paramId (i)); }
                    say ("the main screen: a modulator dropped on each of " + String (triedMain) + " controls reaches " + String (onMain) + " parameters");
                    check (missingOwn.isEmpty() && own == 35, "every one of Mockingbird's " + String (own) + " own parameters has a control on the main screen that a drop reaches"
                                                                 + (missingOwn.isEmpty() ? String() : "; none for: " + missingOwn.joinIntoString (" ")));

                    louds[0]->mouseUp (click (*louds[0]));                              // the loudness panel: its seven settings are parameters too
                    panel->toFront (false);
                    sweep (*ed);
                    louds[0]->mouseUp (click (*louds[0]));
                    StringArray missing;
                    for (int i = 0; i < m.numParams(); ++i) if (reached.count (i) == 0) missing.add (m.paramId (i));
                    std::cout << "      PARAMETERS REACHED BY A DROP: " << (int) reached.size() << " of " << m.numParams() << " (" << onMain << " on the main screen, "
                              << (int) reached.size() - onMain << " in the loudness panel)" << (missing.isEmpty() ? String ("; none is without a control") : "; no control for: " + missing.joinIntoString (" ")) << std::endl;
                    check (missing.isEmpty() && (int) reached.size() == m.numParams(), "with the loudness panel open its settings are reached too: " + String ((int) reached.size()) + " of " + String (m.numParams()) + " parameters");
                    check (unmoved (before, allValues()) && m.numRoutes() == 0, "after all those drops every parameter is where it was, and no route is left");
                }

                pill->mouseUp (click (*pill));
                check (! pill->isOpen() && ! m.isPicking() && host->getComponentAt (centreOf (*movementHalf)) == pad, "the panel closes, and the XY pad is a pad again");
            }
        }
        for (auto* q : p.getParameters()) q->removeListener (&witness);
        m.clear();
    }
    std::cout << (failures == 0 ? "ALL PASSED" : String (failures) + " FAILED") << std::endl;
    return failures == 0 ? 0 : 1;
}
