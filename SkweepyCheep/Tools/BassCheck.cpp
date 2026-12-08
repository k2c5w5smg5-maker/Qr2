// Runs Bittern (the mono bass synth) headlessly: every factory preset, the twelve filters on each synth, Wave Sweep, breath and
// legato from a wind controller, state, user presets and the editor.
//   skweepy_bass_check            the checks
//   skweepy_bass_check --png out.png [preset index] [scale] [page]   render the editor to an image (page 0 Analog, 1 Wavetable, 2 FM)
//   skweepy_bass_check --render score.txt out.wav     play a score through the plug-in (the same score format as Kiwibird's)
#include "ControllerChecks.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>

#include <iostream>

#include "bass/BassProcessor.h"
#include "bass/ui/BassEditor.h"

using namespace juce;
using namespace skweepy::bass;

namespace
{
    int failures = 0;
    void check (bool ok, const String& what) { std::cout << (ok ? "ok:   " : "FAIL: ") << what << std::endl; if (! ok) ++failures; }
    constexpr double sr = 48000.0;
    constexpr int block = 256;

    struct Player
    {
        BassProcessor& p;
        AudioBuffer<float> out { 2, 0 };
        MidiBuffer pending;
        explicit Player (BassProcessor& proc) : p (proc) { p.setPlayConfigDetails (0, 2, sr, block);  p.prepareToPlay (sr, block); }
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

    void setParam (BassProcessor& p, const String& id, float real)
    {
        auto* prm = p.apvts.getParameter (id);
        jassert (prm != nullptr);
        prm->setValueNotifyingHost (prm->convertTo0to1 (real));
    }
    float getParam (BassProcessor& p, const String& id)
    {
        auto* prm = p.apvts.getParameter (id);
        return prm->convertFrom0to1 (prm->getValue());
    }

    // how the top end (above about 300 Hz) moves over a held note: its quiet and loud levels, and how often it comes round
    struct Motion { float lo, hi, rate; };
    Motion motionOf (const AudioBuffer<float>& b, double from, double to)
    {
        const double k = 1.0 - std::exp (-MathConstants<double>::twoPi * 300.0 / sr);
        std::vector<float> hpd ((size_t) b.getNumSamples());
        double y1 = 0.0, y2 = 0.0;
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const double x = b.getSample (0, i);
            y1 += k * (x - y1);  const double h1 = x - y1;
            y2 += k * (h1 - y2);  hpd[(size_t) i] = (float) (h1 - y2);
        }
        std::vector<float> e;
        const int win = roundToInt (0.03 * sr), hop = roundToInt (0.005 * sr);
        for (int i = roundToInt (from * sr); i + win <= roundToInt (to * sr) && i + win <= (int) hpd.size(); i += hop)
        {
            double sq = 0.0;
            for (int j = 0; j < win; ++j) sq += (double) hpd[(size_t) (i + j)] * hpd[(size_t) (i + j)];
            e.push_back ((float) std::sqrt (sq / win));
        }
        auto sorted = e;  std::sort (sorted.begin(), sorted.end());
        Motion m { sorted[sorted.size() / 10], sorted[sorted.size() * 9 / 10], 0.0f };
        float mean = 0.0f;
        for (float v : e) mean += v / (float) e.size();
        auto corr = [&] (int lag) { double c = 0.0; for (size_t i = 0; i + (size_t) lag < e.size(); ++i) c += (double) (e[i] - mean) * (e[i + (size_t) lag] - mean); return c / (double) (e.size() - (size_t) lag); };
        const double r0 = corr (0);
        for (int lag = 8; lag < 140 && r0 > 0.0; ++lag)                    // the first clear repeat between 40 and 700 ms
            if (corr (lag) > 0.4 * r0 && corr (lag) >= corr (lag - 1) && corr (lag) >= corr (lag + 1)) { m.rate = 1.0f / (0.005f * (float) lag); break; }
        return m;
    }

    // how alike the wave is at two moments of a 55 Hz note (1 = the same shape), whatever its phase
    float waveMatch (const AudioBuffer<float>& b, double t1, double t2)
    {
        // above 200 Hz only: under that it is the sub and the fundamental, the same whatever the wave
        std::vector<double> h ((size_t) b.getNumSamples());
        const double k = 1.0 - std::exp (-MathConstants<double>::twoPi * 200.0 / sr);
        double y1 = 0.0, y2 = 0.0;
        for (int i = 0; i < b.getNumSamples(); ++i) { const double x = b.getSample (0, i); y1 += k * (x - y1); const double h1 = x - y1; y2 += k * (h1 - y2); h[(size_t) i] = h1 - y2; }
        const int n = roundToInt (sr / 55.0);  float best = -1.0f;
        for (int shift = 0; shift < n; shift += 2)
        {
            double ab = 0.0, aa = 0.0, bb = 0.0;
            for (int i = 0; i < n * 2; ++i)
            {
                const double x = h[(size_t) (roundToInt (t1 * sr) + i)], y = h[(size_t) (roundToInt (t2 * sr) + shift + i)];
                ab += x * y;  aa += x * x;  bb += y * y;
            }
            best = jmax (best, (float) (ab / std::sqrt (jmax (1.0e-12, aa * bb))));
        }
        return best;
    }

    float rmsOf (const AudioBuffer<float>& b, double from, double to)
    {
        const int a = jlimit (0, b.getNumSamples(), roundToInt (from * sr)), z = jlimit (a, b.getNumSamples(), roundToInt (to * sr));
        return z > a ? b.getRMSLevel (0, a, z - a) : 0.0f;
    }

    AudioBuffer<float> playNote (BassProcessor& p, int note, double held, double after)
    {
        Player t (p);
        p.reset();
        t.on (note);  t.run (held);  t.off (note);  t.run (after);
        return t.out;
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
        static constexpr double rate = 44100.0;
        BassProcessor p;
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

    // brightness: the RMS of the slope over the RMS of the signal, as a frequency (a sine of f Hz reads f)
    float centroid (const Player& t, double seconds)
    {
        const int len = t.out.getNumSamples();
        const int start = jmax (1, len - roundToInt (seconds * sr));
        double x2 = 0.0, d2 = 0.0;
        for (int i = start; i < len; ++i)
        {
            const double x = t.out.getSample (0, i), d = x - t.out.getSample (0, i - 1);
            x2 += x * x;  d2 += d * d;
        }
        return x2 > 0.0 ? (float) (std::sqrt (d2 / x2) * sr / MathConstants<double>::twoPi) : 0.0f;
    }
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;

    if (argc == 4 && String (argv[1]) == "--render")
        return renderScore (File::getCurrentWorkingDirectory().getChildFile (argv[2]), File::getCurrentWorkingDirectory().getChildFile (argv[3]));

    if (argc >= 3 && String (argv[1]) == "--png")
    {
        BassProcessor p;
        if (argc >= 4) p.loadFactoryPreset (String (argv[3]).getIntValue());
        std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
        if (argc >= 6)
            if (auto* be = dynamic_cast<BassEditor*> (ed.get())) be->showPage (String (argv[5]).getIntValue());
        ed->setSize (ed->getWidth(), ed->getHeight());
        const float scale = argc >= 5 ? String (argv[4]).getFloatValue() : 1.0f;
        auto image = ed->createComponentSnapshot (ed->getLocalBounds(), true, scale);
        const auto file = File::getCurrentWorkingDirectory().getChildFile (argv[2]);
        file.deleteFile();
        FileOutputStream out (file);
        PNGImageFormat png;
        png.writeImageToStream (image, out);
        std::cout << "wrote " << file.getFullPathName() << " (" << image.getWidth() << "x" << image.getHeight() << ")" << std::endl;
        return 0;
    }

    const auto temp = File::getSpecialLocation (File::tempDirectory).getChildFile ("skweepy_bass_check_" + String (Time::getMillisecondCounter()));
    temp.createDirectory();

    {   // parameters
        BassProcessor p;
        int count = 0;  StringArray ids;  bool unique = true, defaultsOk = true;
        for (auto* prm : p.getParameters())
            if (auto* r = dynamic_cast<RangedAudioParameter*> (prm))
            {
                ++count;  unique = unique && ! ids.contains (r->getParameterID());  ids.add (r->getParameterID());
                defaultsOk = defaultsOk && r->getDefaultValue() >= 0.0f && r->getDefaultValue() <= 1.0f;
            }
        std::cout << "      " << count << " parameters, " << p.getFactoryPresets().size() << " factory presets" << std::endl;
        check (count > 150 && unique && defaultsOk, "the parameter layout is complete, with unique ids and valid defaults");
        bool twelve = true;
        for (int k = 0; k < numEngines; ++k)
            if (auto* c = dynamic_cast<AudioParameterChoice*> (p.apvts.getParameter (bid (k, "ftype")))) twelve = twelve && c->choices.size() == 12;
            else twelve = false;
        check (twelve, "each of the three synths has its own filter with twelve types");
        bool fx = true;
        for (int k = 0; k < numEngines; ++k)
            for (const char* w : { "lshape", "ron", "don", "flon", "sweep" }) fx = fx && p.apvts.getParameter (bid (k, w)) != nullptr;
        check (fx, "each synth has its own LFO, ring mod, distortion, flanger and Wave Sweep");
        check (p.getFactoryPresets().size() >= 32, "at least 32 factory presets");
        check (p.getName() == "Bittern" && p.acceptsMidi() && ! p.producesMidi(), "a MIDI-in synth called Bittern");
    }

    {   // out of the box
        BassProcessor p;  Player t (p);
        t.run (0.2);
        check (t.rms (0.2) < 1.0e-6f, "silent until played");
        t.on (40);  t.run (0.5);
        std::cout << "      Init, E2: rms " << String (t.rms (0.2), 3) << "  peak " << String (t.peak(), 3) << std::endl;
        check (t.rms (0.2) > 0.03f && t.finite(), "Init: a note sounds with no setup (keyboard velocity, no breath)");
        t.off (40);  t.run (0.8);
        check (t.rms (0.1) < 1.0e-4f, "and stops when the key is released");
    }

    {   // every factory preset: bass notes, level and cleanliness
        BassProcessor p;  Player t (p);
        int quiet = 0, loud = 0;  bool allFinite = true;
        StringArray problems;
        for (int i = 0; i < (int) p.getFactoryPresets().size(); ++i)
        {
            p.loadFactoryPreset (i);
            t.clear();
            float pk = 0.0f, r = 0.0f;
            for (int n : { 33, 40, 45 })
            {
                t.on (n, 100);  t.run (0.6);
                pk = jmax (pk, t.peak());  r = jmax (r, t.rms (0.3));
                t.off (n);  t.run (0.15);
            }
            const String name (p.getFactoryPresets()[(size_t) i].name);
            std::cout << "      " << name.paddedRight (' ', 20) << " rms " << String (r, 3) << "  peak " << String (pk, 3) << std::endl;
            if (! t.finite()) allFinite = false;
            if (! (r > 0.02f)) { ++quiet; problems.add (name + " is too quiet"); }
            if (pk > 0.98f) { ++loud; problems.add (name + " clips"); }
            t.run (2.0);
        }
        for (auto& s : problems) std::cout << "      ^ " << s << std::endl;
        check (allFinite, "every factory preset renders finite audio");
        check (quiet == 0 && loud == 0, "every factory preset sounds at a sensible level without clipping");
    }

    {   // the twelve filters, on each synth
        BassProcessor p;  Player t (p);
        bool ok = true;  StringArray problems;
        for (int k = 0; k < numEngines; ++k)
            for (int type = 0; type < 12; ++type)
            {
                p.initPatch();  t.clear();
                for (int j = 0; j < numEngines; ++j) setParam (p, bid (j, "on"), j == k ? 1.0f : 0.0f);
                setParam (p, bid (k, "ftype"), (float) type);
                setParam (p, bid (k, "cut"), type == 4 || type == 5 ? 200.0f : 400.0f);
                setParam (p, bid (k, "res"), 0.9f);
                t.on (36);  t.run (0.6);
                const float r = t.rms (0.3), pk = t.peak();
                if (! t.finite() || r < 0.005f || pk > 1.0f)
                {
                    ok = false;
                    problems.add (String (engineName (k)) + " " + String (filterTypeNames()[(size_t) type]) + ": rms " + String (r, 4) + " peak " + String (pk, 3));
                }
                t.off (36);  t.run (0.4);
            }
        for (auto& s : problems) std::cout << "      ^ " << s << std::endl;
        check (ok, "all twelve filter types play finite, audible audio on all three synths (resonance high)");
    }

    {   // Wave Sweep: the filter envelope moves the wave itself
        BassProcessor p;  Player t (p);
        bool ok = true;
        for (int k = 0; k < numEngines; ++k)
        {
            float c[2] {};
            for (int pass = 0; pass < 2; ++pass)
            {
                p.initPatch();  t.clear();
                for (int j = 0; j < numEngines; ++j) setParam (p, bid (j, "on"), j == k ? 1.0f : 0.0f);
                setParam (p, bid (k, "ftype"), 3.0f);  setParam (p, bid (k, "cut"), 12000.0f);  setParam (p, bid (k, "fenv"), 0.0f);
                setParam (p, bid (k, "sub"), 0.0f);  setParam (p, bid (k, "fs"), 1.0f);  setParam (p, bid (k, "fa"), 1.0f);
                if (k == analog) setParam (p, bid (k, "shape"), 0.0f);
                if (k == wavetable) { setParam (p, bid (k, "pos"), 0.0f);  setParam (p, bid (k, "posenv"), 0.0f);  setParam (p, bid (k, "table"), 0.0f); }
                if (k == fm) { setParam (p, bid (k, "i1"), 0.1f);  setParam (p, bid (k, "ienv"), 0.0f); }
                setParam (p, bid (k, "sweep"), pass == 0 ? 0.0f : 0.8f);
                t.on (45);  t.run (0.5);
                c[pass] = centroid (t, 0.15);
                t.off (45);  t.run (0.4);
            }
            std::cout << "      " << String (engineName (k)).paddedRight (' ', 10) << " centroid, sweep off " << String (c[0], 0) << " Hz, sweep 80% " << String (c[1], 0) << " Hz" << std::endl;
            ok = ok && c[1] > c[0] * 1.5f;
        }
        check (ok, "Wave Sweep (the filter envelope sweeping through the waves) brightens the wave on all three synths");
    }

    {   // a wind controller: breath, legato, glide
        BassProcessor p;  Player t (p);
        p.loadFactoryPreset (9);                                   // Wind Bass
        t.cc (2, 0);  t.on (40);  t.run (0.3);
        const float none = t.rms (0.1);
        t.cc (2, 110);  t.run (0.3);
        const float blowing = t.rms (0.1);
        std::cout << "      breath 0: rms " << String (none, 4) << ", breath 110: rms " << String (blowing, 3) << std::endl;
        check (blowing > 0.03f && none < blowing * 0.1f, "breath (CC2) controls the level once breath is found");
        check (p.getStatus().breathFound, "and the editor is told breath was found");
        t.on (43);  t.run (0.05);  t.off (40);  t.run (0.3);
        check (p.getStatus().note == 43 && t.rms (0.1) > 0.03f, "legato: a new key while the last is held moves to it without a gap");
        t.off (43);  t.run (0.05);
        check (p.getStatus().note == 43 || p.getStatus().note < 0, "releasing it ends the note");
        t.cc (2, 0);  t.run (0.6);
        check (t.rms (0.1) < 1.0e-3f, "and no breath is silence");
        t.cc (123, 0);  t.run (0.2);
    }

    {   // last-note priority on a keyboard
        BassProcessor p;  Player t (p);
        t.on (40);  t.run (0.1);  t.on (47);  t.run (0.1);
        check (p.getStatus().note == 47, "mono: the newest key plays");
        t.off (47);  t.run (0.1);
        check (p.getStatus().note == 40, "and letting it go falls back to the key still held");
        t.off (40);  t.run (0.5);
    }

    {   // the effects on each synth
        BassProcessor p;  Player t (p);
        bool ok = true;  StringArray problems;
        const std::vector<std::vector<std::pair<const char*, float>>> setups {
            { { "ron", 1 }, { "rratio", 1.5f }, { "rmix", 1 } }, { { "ron", 1 }, { "rmode", 1 }, { "rhz", 900 } },
            { { "don", 1 }, { "dtype", 0 }, { "ddrive", 1 } }, { { "don", 1 }, { "dtype", 1 }, { "ddrive", 1 } },
            { { "don", 1 }, { "dtype", 2 }, { "ddrive", 1 } }, { { "don", 1 }, { "dtype", 3 }, { "ddrive", 1 } },
            { { "flon", 1 }, { "flfb", 1 }, { "flmix", 1 } }, { { "lcut", 1 }, { "lpitch", 12 }, { "ltimb", 1 }, { "lamp", 1 }, { "lshape", 5 } } };
        for (int k = 0; k < numEngines; ++k)
            for (const auto& setup : setups)
            {
                p.initPatch();  t.clear();
                for (int j = 0; j < numEngines; ++j) setParam (p, bid (j, "on"), j == k ? 1.0f : 0.0f);
                for (const auto& [w, v] : setup) setParam (p, bid (k, w), v);
                t.on (38, 110);  t.run (0.8);
                const float r = t.rms (0.4), pk = t.peak();
                if (! t.finite() || pk > 1.0f || r < 0.005f)
                {
                    ok = false;
                    problems.add (String (engineName (k)) + " " + setup[0].first + ": rms " + String (r, 3) + " peak " + String (pk, 3));
                }
                t.off (38);  t.run (0.4);
            }
        for (auto& s : problems) std::cout << "      ^ " << s << std::endl;
        check (ok, "ring mod, distortion (4 types), flanger and LFO play finite audio at a sane level on every synth");
    }

    {   // all three at once, at full tilt
        BassProcessor p;  Player t (p);
        for (int k = 0; k < numEngines; ++k)
        {
            setParam (p, bid (k, "on"), 1);  setParam (p, bid (k, "level"), 1);  setParam (p, bid (k, "res"), 1);
            setParam (p, bid (k, "don"), 1);  setParam (p, bid (k, "ddrive"), 1);  setParam (p, bid (k, "flon"), 1);  setParam (p, bid (k, "flfb"), 1);
        }
        setParam (p, "master", 1.5f);
        t.on (28, 127);  t.run (1.0);
        std::cout << "      three synths, everything up: peak " << String (t.peak(), 3) << std::endl;
        check (t.finite() && t.peak() <= 1.0f, "three synths with everything turned up stay finite and under 0 dBFS");
        t.off (28);  t.run (0.5);
    }

    {   // state and user presets
        BassProcessor p;
        p.loadFactoryPreset (10);
        setParam (p, "wt_cut", 1234.0f);  setParam (p, "fm_sweep", -0.4f);  setParam (p, "breath_src", 1);
        MemoryBlock state;  p.getStateInformation (state);
        BassProcessor q;  q.setStateInformation (state.getData(), (int) state.getSize());
        check (std::abs (getParam (q, "wt_cut") - 1234.0f) < 5.0f && std::abs (getParam (q, "fm_sweep") + 0.4f) < 0.01f && q.getCurrentPresetName() == p.getCurrentPresetName(),
               "a saved project restores every setting and the preset name");
        p.loadFactoryPreset (13);
        check ((int) getParam (p, "breath_src") == 1, "the breath source (the player's setting) stays when presets change");

        p.setUserPresetFolder (temp);
        setParam (p, "wt_cut", 1234.0f);
        check (p.saveUserPreset ("My Test Bass").wasOk() && p.getUserPresetNames().contains ("My Test Bass"), "a user preset saves to disk and is listed");
        p.loadFactoryPreset (14);
        check (p.loadUserPreset ("My Test Bass") && std::abs (getParam (p, "wt_cut") - 1234.0f) < 5.0f, "and loads back with its settings");
        check (p.deleteUserPreset ("My Test Bass") && ! p.getUserPresetNames().contains ("My Test Bass"), "and deletes");
        p.initPatch();
        check (p.getCurrentPresetName() == "Init" && ! p.isModified(), "Init resets everything and is unmodified");
        setParam (p, "master", 0.3f);
        check (p.isModified(), "editing a parameter marks the preset modified");
        const String before = p.getCurrentPresetName();
        p.loadAdjacentPreset (1);
        check (p.getCurrentPresetName() != before, "next preset moves on");
    }

    {   // the editor: opens, and shows each synth's page
        BassProcessor p;
        std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
        auto* be = dynamic_cast<BassEditor*> (ed.get());
        bool pages = be != nullptr;
        for (int k = 0; pages && k < numEngines; ++k)
        {
            be->showPage (k);
            (void) ed->createComponentSnapshot (ed->getLocalBounds(), true, 0.5f);
            pages = be->getPage() == k;
        }
        check (ed != nullptr && ed->getWidth() > 400 && ed->getHeight() > 300 && pages, "the editor opens at a sensible size and draws all three synth pages");
        p.loadFactoryPreset (24);                                  // an FM preset: the editor turns to the FM page
        p.getPresetBroadcaster().dispatchPendingMessages();
        check (be != nullptr && be->getPage() == fm, "loading a preset that only plays the FM synth shows the FM page");
    }

    {   // out of the box: a big, moving bass. 120 BPM (no host), so the eighth-note wobble goes round 4 times a second
        BassProcessor p;
        const auto big = playNote (p, 45, 2.0, 0.3);                       // sounds at 55 Hz
        auto plainer = [] (BassProcessor& x)                                 // the earlier starting sound: one oscillator, no wobble
        {
            for (const char* id : { "wob_filter", "wob_morph", "wob_grit", "an_mix2" }) setParam (x, id, 0.0f);
            setParam (x, "an_sub", 0.4f);  setParam (x, "an_cut", 700.0f);  setParam (x, "an_drive", 0.15f);
        };
        BassProcessor q;  plainer (q);
        const auto thin = playNote (q, 45, 2.0, 0.3);
        auto lows = [] (const AudioBuffer<float>& b)                         // RMS under about 150 Hz
        {
            double y = 0.0, e = 0.0;  const double k = 1.0 - std::exp (-MathConstants<double>::twoPi * 150.0 / sr);
            for (int i = roundToInt (0.3 * sr); i < roundToInt (1.8 * sr); ++i) { y += k * (b.getSample (0, i) - y); e += y * y; }
            return (float) std::sqrt (e / (1.5 * sr));
        };
        const auto mo = motionOf (big, 0.3, 1.8);
        std::cout << "      out of the box: rms " << String (rmsOf (big, 0.3, 1.8), 3) << " (before " << String (rmsOf (thin, 0.3, 1.8), 3) << "), lows " << String (lows (big), 3)
                  << " (before " << String (lows (thin), 3) << "), peak " << String (big.getMagnitude (0, big.getNumSamples()), 3) << std::endl;
        std::cout << "      top end swings " << String (mo.lo, 4) << " to " << String (mo.hi, 4) << ", " << String (mo.rate, 1) << " times a second" << std::endl;
        check (rmsOf (big, 0.3, 1.8) > 1.3f * rmsOf (thin, 0.3, 1.8) && lows (big) > 1.3f * lows (thin), "out of the box the bass is much bigger than before, above all in the lows");
        check (mo.hi > 3.0f * mo.lo && std::abs (mo.rate - 4.0f) < 0.6f, "and it wobbles in eighth notes");
        check (big.getMagnitude (0, big.getNumSamples()) < 0.99f, "without clipping");

        // each of the four wobble knobs, turned up on its own from a still sound, on each of the three synths
        for (int k = 0; k < numEngines; ++k)
        {
            auto still = [k] (BassProcessor& x)
            {
                for (const char* id : { "wob_filter", "wob_morph", "wob_grit", "an_mix2" }) setParam (x, id, 0.0f);
                for (int j = 0; j < numEngines; ++j) { setParam (x, bid (j, "on"), j == k ? 1.0f : 0.0f);  setParam (x, bid (j, "fenv"), 0.0f); }
                setParam (x, "wt_posenv", 0.0f);  setParam (x, "fm_ienv", 0.0f);  setParam (x, "wt_cut", 1400.0f);
            };
            BassProcessor s0;  still (s0);
            const auto base = playNote (s0, 45, 2.0, 0.3);  const auto m0 = motionOf (base, 0.3, 1.8);
            BassProcessor s1;  still (s1);  setParam (s1, "wob_filter", 1.0f);
            const auto m1 = motionOf (playNote (s1, 45, 2.0, 0.3), 0.3, 1.8);
            BassProcessor s2;  still (s2);  setParam (s2, "wob_morph", 1.0f);
            const auto o2 = playNote (s2, 45, 2.0, 0.3);
            BassProcessor s3;  still (s3);  setParam (s3, "wob_grit", 1.0f);
            const auto m3 = motionOf (playNote (s3, 45, 2.0, 0.3), 0.3, 1.8);
            BassProcessor s4;  still (s4);  setParam (s4, "wob_filter", 1.0f);  setParam (s4, "wob_rate", 6.0f);
            const auto m4 = motionOf (playNote (s4, 45, 2.0, 0.3), 0.3, 1.8);
            const float stillMatch = waveMatch (base, 1.0, 1.125), morphMatch = waveMatch (o2, 1.0, 1.125);   // the wobble's top, and its bottom an eighth of a second on
            const String n = engineName (k);
            std::cout << "      " << n << ": still " << String (m0.lo, 4) << " to " << String (m0.hi, 4) << "; Filter up " << String (m1.lo, 4) << " to " << String (m1.hi, 4)
                      << "; Morph up, wave match " << String (morphMatch, 2) << " (still " << String (stillMatch, 2) << "); Grit up " << String (m3.lo, 4) << " to " << String (m3.hi, 4)
                      << "; Rate 1/16 " << String (m4.rate, 1) << " a second" << std::endl;
            check (m0.hi < 2.0f * m0.lo, n + ": with the three depth knobs down the sound holds still");
            check (m1.hi > 6.0f * m1.lo, n + ": the Filter knob sweeps the top end more than six-fold");
            check (morphMatch < 0.7f && stillMatch > 0.9f, n + ": the Morph knob turns the wave into another and back");
            check (m3.hi > 2.0f * m3.lo && m3.hi > 1.5f * m0.hi, n + ": the Grit knob bites, brighter than anything in the still sound");
            check (std::abs (m4.rate - 8.0f) < 1.5f, n + ": the Rate knob at 1/16 is twice as fast as at 1/8");
        }
    }

    // wind controllers and MPE
    skweepy::checks::controllerChecks<BassProcessor> ([] (BassProcessor&) {}, [] (bool ok, const String& what) { check (ok, what); }, false, 0.5f);

    temp.deleteRecursively();
    std::cout << (failures == 0 ? "ALL PASSED" : String (failures) + " FAILED") << std::endl;
    return failures == 0 ? 0 : 1;
}
