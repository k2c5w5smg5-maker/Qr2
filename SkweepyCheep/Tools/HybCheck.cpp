// Runs Mockingbird (the two-sound hybrid synth) headlessly: the parameters, every factory preset, each part taken from A or B,
// the three cycle hybrids, loaded recordings, state, user presets and the editor.
//   skweepy_hyb_check            the checks
//   skweepy_hyb_check --png out.png [preset index] [scale]     render the editor to an image
//   skweepy_hyb_check --render score.txt out.wav     play a score through the plug-in (Kiwibird's score format, plus
//                                                    "sound A|B <built-in name, index or audio file>")
#include "ControllerChecks.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>

#include <iostream>

#include "hyb/HybProcessor.h"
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
        static constexpr double rate = 44100.0;
        HybProcessor p;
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

    // the analog side and the wobble off, the keyboard at pitch: the plain hybrid, for measuring the four parts
    void plain (HybProcessor& p)
    {
        for (const char* id : { "wob_filter", "wob_morph", "wob_grit", "sub", "thick", "drive", "reso", "drift" }) setParam (p, id, 0.0f);
        setParam (p, "cutoff", 20000.0f);  setParam (p, "octave", 0.0f);  setParam (p, "master", 0.4f);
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
            if (auto* r = dynamic_cast<RangedAudioParameter*> (prm)) { ++count;  unique = unique && ! ids.contains (r->getParameterID());  ids.add (r->getParameterID()); }
        std::cout << "      " << count << " parameters, " << p.getFactoryPresets().size() << " factory presets" << std::endl;
        bool four = true;
        for (const char* id : { "cyc_mix", "pitch_mix", "amp_mix", "atk_mix", "cyc_mode" }) four = four && p.apvts.getParameter (id) != nullptr;
        check (count == 31 && unique && four, "the parameters: cycles, pitch curve, amp curve and attack each have their own A-to-B control");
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
        HybProcessor p;  plain (p);  Player t (p);
        t.run (0.2);
        check (t.rms (0.2) < 1.0e-6f, "silent until played");
        t.on (57);  t.run (0.8);
        std::cout << "      plain, A3: rms " << String (t.rms (0.3), 3) << "  peak " << String (t.peak(), 3) << "  pitch " << String (pitchOf (t, 0.2), 1) << " Hz" << std::endl;
        check (t.rms (0.3) > 0.03f && t.finite(), "a note sounds");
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
        check (p.getFactoryPresets().size() >= 24 && bad == 0, "every factory preset sounds at a sensible level, a three-note chord included");
    }

    {   // the four parts, each from A or from B (A = Organ: steady; B = Pluck: decays; Bowed: vibrato)
        HybProcessor p;  plain (p);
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
        HybProcessor p;  plain (p);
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
        HybProcessor p;  plain (p);
        const auto res = p.loadFile (0, file);
        const auto a = p.getAnalysis (0);
        std::cout << "      loaded \"" << p.getSoundName (0) << "\": " << String (a->basePitch, 1) << " Hz, " << a->numCycles() << " cycles, attack " << roundToInt (a->attackSeconds * 1000.0f) << " ms" << std::endl;
        check (res.wasOk() && p.getBuiltInIndex (0) == -1 && a->pitched && std::abs (a->basePitch / 330.0f - 1.0f) < 0.01f && p.isModified(), "a WAV file loads into sound A and is cut into cycles at its pitch");
        Player t (p);  t.on (69);  t.run (0.5);
        check (std::abs (pitchOf (t, 0.2) / 440.0f - 1.0f) < 0.02f && t.rms (0.2) > 0.02f, "and plays in tune from the keyboard (A4 = 440 Hz)");
        check (p.loadFile (1, temp.getChildFile ("missing.wav")).failed() && p.getBuiltInIndex (1) >= 0, "a file that cannot be read is refused and the sound stays");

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
        check (p.getBuiltInIndex (0) == 6 && p.getCurrentPresetName() == "Init", "Init goes back to the built-in sounds");
        check (p.loadUserPreset ("My Saw Hybrid") && p.getSoundName (0) == "saw note" && std::abs (getParam (p, "cyc_mix") - 0.37f) < 1.0e-4f, "and loads back with its recording");
        p.loadAdjacentPreset (1);
        check (p.getCurrentPresetName() == "Init", "the preset arrows wrap around");
        check (p.loadUserPreset ("My Saw Hybrid") && p.deleteUserPreset ("My Saw Hybrid") && p.getUserPresetNames().isEmpty(), "and a user preset can be deleted");
    }

    {   // playing: bend, mono legato, sounds swapped while notes are held
        HybProcessor p;  plain (p);  Player t (p);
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

    {   // out of the box: a big, moving bass. 120 BPM (no host), so the eighth-note wobble goes round 4 times a second
        HybProcessor p;
        const auto big = playNote (p, 45, 2.0, 0.3);                       // the A under middle A, an octave down: sounds at 55 Hz
        HybProcessor q;  plain (q);  setParam (q, "octave", -1.0f);
        const auto thin = playNote (q, 45, 2.0, 0.3);
        auto lows = [] (const AudioBuffer<float>& b)                         // RMS under about 150 Hz
        {
            double y = 0.0, e = 0.0;  const double k = 1.0 - std::exp (-MathConstants<double>::twoPi * 150.0 / sr);
            for (int i = roundToInt (0.3 * sr); i < roundToInt (1.8 * sr); ++i) { y += k * (b.getSample (0, i) - y); e += y * y; }
            return (float) std::sqrt (e / (1.5 * sr));
        };
        auto width = [] (const AudioBuffer<float>& b)
        {
            double m = 0.0, d = 0.0;
            for (int i = roundToInt (0.3 * sr); i < roundToInt (1.8 * sr); ++i) { const double l = b.getSample (0, i), r = b.getSample (1, i); m += (l + r) * (l + r); d += (l - r) * (l - r); }
            return (float) std::sqrt (d / jmax (1.0e-12, m));
        };
        const auto mo = motionOf (big, 0.3, 1.8), mt = motionOf (thin, 0.3, 1.8);
        std::cout << "      out of the box: rms " << String (rmsOf (big, 0.3, 1.8), 3) << " (plain " << String (rmsOf (thin, 0.3, 1.8), 3) << "), lows " << String (lows (big), 3)
                  << " (plain " << String (lows (thin), 3) << "), stereo width " << String (width (big), 2) << " (plain " << String (width (thin), 2) << ")" << std::endl;
        std::cout << "      top end swings " << String (mo.lo, 4) << " to " << String (mo.hi, 4) << ", " << String (mo.rate, 1) << " times a second (plain: "
                  << String (mt.lo, 4) << " to " << String (mt.hi, 4) << ")" << std::endl;
        check (rmsOf (big, 0.3, 1.8) > 1.3f * rmsOf (thin, 0.3, 1.8) && lows (big) > 1.3f * lows (thin), "out of the box the bass is much bigger than the plain hybrid, above all in the lows");
        check (width (big) > 0.1f && width (thin) < 0.01f, "and wide: the detuned layers sit left and right");
        check (mo.hi > 2.5f * mo.lo && std::abs (mo.rate - 4.0f) < 0.8f, "and it wobbles in eighth notes with no setup");
        float pk = 0.0f;
        for (int c = 0; c < 2; ++c) pk = jmax (pk, big.getMagnitude (c, 0, big.getNumSamples()));
        bool finite = true;
        for (int i = 0; i < big.getNumSamples(); ++i) finite = finite && std::isfinite (big.getSample (0, i));
        check (finite && pk < 0.99f, "without clipping");

        // each of the four wobble knobs, turned up on its own from a still sound
        auto still = [] (HybProcessor& x) { for (const char* id : { "wob_filter", "wob_morph", "wob_grit" }) setParam (x, id, 0.0f); };
        HybProcessor s0;  still (s0);
        const auto base = playNote (s0, 45, 2.0, 0.3);
        const auto m0 = motionOf (base, 0.3, 1.8);
        HybProcessor s1;  still (s1);  setParam (s1, "wob_filter", 1.0f);
        const auto m1 = motionOf (playNote (s1, 45, 2.0, 0.3), 0.3, 1.8);
        HybProcessor s2;  still (s2);  setParam (s2, "wob_morph", 1.0f);  setParam (s2, "thick", 0.0f);  setParam (s2, "drift", 0.0f);
        const auto o2 = playNote (s2, 45, 2.0, 0.3);
        HybProcessor s2b;  still (s2b);  setParam (s2b, "thick", 0.0f);  setParam (s2b, "drift", 0.0f);
        const auto o2b = playNote (s2b, 45, 2.0, 0.3);
        HybProcessor s3;  still (s3);  setParam (s3, "wob_grit", 1.0f);
        const auto o3 = playNote (s3, 45, 2.0, 0.3);  const auto m3 = motionOf (o3, 0.3, 1.8);
        HybProcessor s4;  setParam (s4, "wob_rate", 6.0f);
        const auto m4 = motionOf (playNote (s4, 45, 2.0, 0.3), 0.3, 1.8);
        const float stillMatch = waveMatch (o2b, 1.0, 1.125), morphMatch = waveMatch (o2, 1.0, 1.125);     // the wobble's top, and its bottom an eighth of a second on
        std::cout << "      still: top end " << String (m0.lo, 4) << " to " << String (m0.hi, 4) << std::endl;
        std::cout << "      Filter knob up: " << String (m1.lo, 4) << " to " << String (m1.hi, 4) << std::endl;
        std::cout << "      Morph knob up: the wave at the wobble's top and at its bottom match " << String (morphMatch, 2) << " (still: " << String (stillMatch, 2) << ")" << std::endl;
        std::cout << "      Grit knob up: top end " << String (m3.lo, 4) << " to " << String (m3.hi, 4) << std::endl;
        std::cout << "      Rate knob at 1/16: " << String (m4.rate, 1) << " wobbles a second (at 1/8: " << String (mo.rate, 1) << ")" << std::endl;
        check (m0.hi < 2.0f * m0.lo, "with the three depth knobs down the sound holds still");
        check (m1.hi > 6.0f * m1.lo, "the Filter knob: the top end sweeps more than six-fold");
        check (morphMatch < 0.7f && stillMatch > 0.9f, "the Morph knob: the wave turns into the other sound and back");
        check (m3.hi > 2.0f * m3.lo && m3.hi > 1.5f * m0.hi, "the Grit knob: the drive pumps, brighter than anything in the still sound");
        check (std::abs (m4.rate - 8.0f) < 1.5f, "the Rate knob: twice as fast at 1/16 as at 1/8");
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

    // wind controllers and MPE
    skweepy::checks::controllerChecks<HybProcessor> ([] (HybProcessor& p) { plain (p); }, [] (bool ok, const String& what) { check (ok, what); });

    temp.deleteRecursively();
    std::cout << (failures == 0 ? "ALL PASSED" : String (failures) + " FAILED") << std::endl;
    return failures == 0 ? 0 : 1;
}
