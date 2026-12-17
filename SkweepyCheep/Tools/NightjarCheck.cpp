// Runs Nightjar headlessly: parameters, presets, the matrix, the X and Z operators, envelopes, DX7 import, morph, arp,
// effects, state and user presets, and the editor.
//   skweepy_nightjar_check                                  the checks
//   skweepy_nightjar_check --png out.png [preset] [scale] [page]   render the editor to an image
//   skweepy_nightjar_check --render score.txt out.wav               play a score through the plug-in
//   skweepy_nightjar_check --levels [first] [count]                 every factory preset: a riff, its level and peak
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>

#include <chrono>
#include <iostream>

#include "ErrorLogCheck.h"
#include "nj/NjProcessor.h"
#include "ui/LoudnessPanel.h"
#include "nj/ui/NjEditor.h"

using namespace juce;
using namespace skweepy::nj;


namespace
{
    int failures = 0;
    void check (bool ok, const String& what) { std::cout << (ok ? "ok:   " : "FAIL: ") << what << std::endl; if (! ok) ++failures; }
    constexpr double sr = 48000.0;
    constexpr int block = 256;

    struct Player
    {
        NjProcessor& p;
        AudioBuffer<float> out { 2, 0 };
        MidiBuffer pending;
        explicit Player (NjProcessor& proc) : p (proc) { p.setPlayConfigDetails (0, 2, sr, block);  p.prepareToPlay (sr, block); }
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
        NjProcessor p;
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
    void setParam (NjProcessor& p, const String& id, float real)
    {
        auto* prm = p.apvts.getParameter (id);
        if (prm == nullptr) { std::cout << "FAIL: no parameter " << id << std::endl;  ++failures;  return; }
        prm->setValueNotifyingHost (prm->convertTo0to1 (real));
    }
    float getParam (NjProcessor& p, const String& id)
    {
        auto* prm = p.apvts.getParameter (id);
        return prm == nullptr ? -999.0f : prm->convertFrom0to1 (prm->getValue());
    }
    // brightness: how big the sample-to-sample steps are against the level (a sine at 262 Hz gives about 0.04)
    float brightness (const AudioBuffer<float>& b, int from = 0)
    {
        double d = 0.0, s = 0.0;
        for (int i = jmax (1, from); i < b.getNumSamples(); ++i)
        {
            const float x = b.getSample (0, i), y = x - b.getSample (0, i - 1);
            d += (double) y * y;  s += (double) x * x;
        }
        return s <= 0.0 ? 0.0f : (float) std::sqrt (d / s);
    }
    float playRiff (NjProcessor& p, float& peakOut, bool& finite)
    {
        Player t (p);
        const int notes[] = { 48, 55, 60, 63, 67, 60, 58, 55 };
        for (int i = 0; i < 8; ++i) { t.on (notes[i], 105);  t.run (0.16);  t.off (notes[i]);  t.run (0.06); }
        t.on (48, 100);  t.on (55, 100);  t.on (63, 100);  t.run (0.8);  t.off (48);  t.off (55);  t.off (63);  t.run (0.4);
        peakOut = t.peak();  finite = t.finite();
        return t.out.getRMSLevel (0, 0, t.out.getNumSamples()) * 0.5f + t.out.getRMSLevel (1, 0, t.out.getNumSamples()) * 0.5f;
    }
    // a note held, returning the buffer
    AudioBuffer<float> hold (NjProcessor& p, int note, double secs, int vel = 110)
    {
        Player t (p);
        t.on (note, vel);  t.run (secs);
        return t.out;
    }
    float rmsOf (const AudioBuffer<float>& b, int from = 0)
    {
        from = jmin (from, b.getNumSamples() - 1);
        return b.getRMSLevel (0, from, b.getNumSamples() - from);
    }

    // a DX7 single voice as a sysex message: operator 1 alone (algorithm 1), modulated by operator 2 at depth ol2
    MemoryBlock dx7Single (const String& name, int algo, int ol2, int coarse2)
    {
        juce::uint8 v[155] = {};
        for (int i = 0; i < 6; ++i)
        {
            juce::uint8* o = v + (5 - i) * 21;                      // operator 6 first
            for (int k = 0; k < 3; ++k) { o[k] = 99;  o[4 + k] = 99; }
            o[3] = 60;  o[7] = 0;                                   // R4, L4
            o[14] = 0;  o[15] = 0;  o[17] = 0;  o[18] = (juce::uint8) (i == 1 ? coarse2 : 1);  o[19] = 0;  o[20] = 7;
            o[16] = (juce::uint8) (i == 0 ? 99 : i == 1 ? ol2 : 0);
        }
        for (int k = 0; k < 4; ++k) { v[126 + k] = 99;  v[130 + k] = 50; }
        v[134] = (juce::uint8) (algo - 1);  v[135] = 0;  v[136] = 1;  v[137] = 35;  v[144] = 24;
        for (int k = 0; k < 10; ++k) v[145 + k] = (juce::uint8) (k < name.length() ? name[k] : ' ');
        MemoryBlock m;
        const juce::uint8 head[] = { 0xF0, 0x43, 0x00, 0x00, 0x01, 0x1B };
        m.append (head, 6);  m.append (v, 155);
        int sum = 0;  for (auto b : v) sum += b;
        const juce::uint8 tail[] = { (juce::uint8) ((128 - (sum & 127)) & 127), 0xF7 };
        m.append (tail, 2);
        return m;
    }
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;

    if (argc == 4 && String (argv[1]) == "--render")
        return renderScore (File::getCurrentWorkingDirectory().getChildFile (argv[2]), File::getCurrentWorkingDirectory().getChildFile (argv[3]));

    if (argc >= 2 && String (argv[1]) == "--levels")
    {
        NjProcessor p;
        const int n = (int) p.getFactoryPresets().size();
        const int first = argc >= 3 ? String (argv[2]).getIntValue() : 0, count = argc >= 4 ? String (argv[3]).getIntValue() : n;
        for (int i = first; i < jmin (n, first + count); ++i)
        {
            p.loadFactoryPreset (i);
            float pk = 0.0f;  bool fin = true;
            const float r = playRiff (p, pk, fin);
            std::cout << "P\t" << i << "\t" << p.getFactoryPresets()[(size_t) i].name << "\t" << p.getFactoryPresets()[(size_t) i].category
                      << "\t" << String (r, 4) << "\t" << String (pk, 3) << "\t" << (fin ? 1 : 0) << std::endl;
        }
        return 0;
    }

    if (argc >= 3 && String (argv[1]) == "--png")
    {
        NjProcessor p;
        if (argc >= 4) p.loadFactoryPreset (String (argv[3]).getIntValue());
        std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
        if (argc >= 6)
            if (auto* ne = dynamic_cast<NjEditor*> (ed.get())) { ne->showPage (String (argv[5]).getIntValue());  ne->refreshForTests(); }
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

    const auto temp = File::getSpecialLocation (File::tempDirectory).getChildFile ("skweepy_nightjar_check_" + String (Time::getMillisecondCounter()));
    temp.createDirectory();

    {   // parameters
        NjProcessor p;
        int count = 0;  StringArray ids;  bool unique = true, defaultsOk = true;
        for (auto* prm : p.getParameters())
            if (auto* r = dynamic_cast<RangedAudioParameter*> (prm))
            {
                ++count;  unique = unique && ! ids.contains (r->getParameterID());  ids.add (r->getParameterID());
                defaultsOk = defaultsOk && r->getDefaultValue() >= 0.0f && r->getDefaultValue() <= 1.0f;
            }
        std::cout << "      " << count << " parameters, " << p.getFactoryPresets().size() << " factory presets" << std::endl;
        check (count > 600 && unique && defaultsOk, "the parameter layout is complete, with unique ids and valid defaults");
        check (p.getName() == "Nightjar" && p.acceptsMidi() && ! p.producesMidi(), "a MIDI-in synth called Nightjar");
        check (p.getFactoryPresets().size() >= 128, "at least 128 factory presets");
    }

    {   // out of the box: operator A alone is a sine
        NjProcessor p;
        p.initPatch();
        auto b = hold (p, 60, 0.6);
        const float r = rmsOf (b, 9600), br = brightness (b, 9600);
        std::cout << "      init note: rms " << r << ", brightness " << br << std::endl;
        check (r > 0.02f && r < 1.0f, "the init patch plays a note");
        check (br < 0.08f, "the init patch is a plain sine");
        Player t (p);
        t.on (60);  t.run (0.3);  t.off (60);  t.run (3.0);
        check (t.rms (0.3) < 1.0e-4f, "the note dies away after its release");
    }

    {   // the matrix: B into A makes FM, feedback on A makes a saw-like tone, and the ratio changes the colour
        NjProcessor p;
        p.initPatch();
        const float plain = brightness (hold (p, 60, 0.5), 9600);
        setParam (p, "b_on", 1.0f);  setParam (p, matrixId (1, 0), 0.6f);
        const float fm = brightness (hold (p, 60, 0.5), 9600);
        setParam (p, "b_ratio", 7.0f);
        const float fm7 = brightness (hold (p, 60, 0.5), 9600);
        setParam (p, matrixId (1, 0), 0.0f);  setParam (p, "b_on", 0.0f);  setParam (p, matrixId (0, 0), 0.7f);
        const float fb = brightness (hold (p, 60, 0.5), 9600);
        std::cout << "      brightness: sine " << plain << ", B into A " << fm << ", ratio 7 " << fm7 << ", feedback " << fb << std::endl;
        check (fm > plain * 1.5f, "operator B frequency-modulates A through the matrix");
        check (fm7 > fm * 1.2f, "a higher modulator ratio makes it brighter");
        check (fb > plain * 1.5f, "feedback on the diagonal brightens the operator");
    }

    {   // X: a saturator and noise; Z: a filter
        NjProcessor p;
        p.initPatch();
        setParam (p, "a_out", 0.0f);  setParam (p, "x_on", 1.0f);  setParam (p, "x_out", 1.0f);  setParam (p, matrixId (0, 6), 1.0f);
        setParam (p, "x_drive", 0.0f);
        const float clean = brightness (hold (p, 48, 0.5), 9600);
        setParam (p, "x_drive", 1.0f);
        const auto driven = hold (p, 48, 0.5);
        setParam (p, "x_drive", 0.0f);  setParam (p, "x_noise", 1.0f);  setParam (p, "x_ncut", 12000.0f);
        const float noisy = brightness (hold (p, 48, 0.5), 9600);
        std::cout << "      X: clean " << clean << ", driven " << brightness (driven, 9600) << ", noise " << noisy << std::endl;
        check (rmsOf (driven, 9600) > 0.01f, "operator A reaches the outputs through X");
        check (brightness (driven, 9600) > clean * 1.3f, "X's drive saturates");
        check (noisy > clean * 2.0f, "X adds noise");

        NjProcessor q;
        q.initPatch();
        setParam (q, "a_out", 0.0f);  setParam (q, matrixId (0, 0), 0.9f);
        setParam (q, "z_on", 1.0f);  setParam (q, "z_out", 1.0f);  setParam (q, matrixId (0, 7), 1.0f);  setParam (q, "z_key", 0.0f);
        setParam (q, "z_type1", 0.0f);  setParam (q, "z_cut1", 300.0f);
        const auto dark = hold (q, 48, 0.5);
        setParam (q, "z_cut1", 12000.0f);
        const auto open = hold (q, 48, 0.5);
        std::cout << "      Z: cutoff 300 Hz " << brightness (dark, 9600) << ", 12 kHz " << brightness (open, 9600) << std::endl;
        check (rmsOf (open, 9600) > 0.01f, "operator A reaches the outputs through Z");
        check (brightness (open, 9600) > brightness (dark, 9600) * 1.5f, "Z's cutoff filters");
    }

    {   // envelopes: a looped envelope keeps moving; the pitch envelope bends the note
        NjProcessor p;
        p.initPatch();
        setParam (p, "ea_points", 3.0f);  setParam (p, "ea_sus", 2.0f);
        setParam (p, "ea_t1", 50.0f);  setParam (p, "ea_l1", 1.0f);  setParam (p, "ea_t2", 50.0f);  setParam (p, "ea_l2", 0.1f);  setParam (p, "ea_loop", 0.0f);
        auto b = hold (p, 60, 1.0);
        float lo = 1.0f, hi = 0.0f;
        for (int k = 5; k < 18; ++k) { const float r = b.getRMSLevel (0, k * 2400, 1200);  lo = jmin (lo, r);  hi = jmax (hi, r); }
        std::cout << "      looped envelope: rms " << lo << " to " << hi << std::endl;
        check (hi > lo * 2.0f, "a looping envelope keeps cycling while the key is held");

        NjProcessor q;
        q.initPatch();
        auto crossings = [] (const AudioBuffer<float>& x, int from, int to)
        {
            int c = 0;
            for (int i = from + 1; i < to; ++i) if ((x.getSample (0, i - 1) < 0.0f) != (x.getSample (0, i) < 0.0f)) ++c;
            return c;
        };
        const int plain = crossings (hold (q, 60, 0.3), 2400, 12000);
        setParam (q, "ep_range", 12.0f);  setParam (q, "ep_points", 2.0f);  setParam (q, "ep_sus", 1.0f);
        setParam (q, "ep_l0", 1.0f);  setParam (q, "ep_t1", 2000.0f);  setParam (q, "ep_l1", 1.0f);
        const int bent = crossings (hold (q, 60, 0.3), 2400, 12000);
        std::cout << "      zero crossings: plain " << plain << ", pitch envelope up an octave " << bent << std::endl;
        check (bent > plain * 17 / 10, "the pitch envelope moves the pitch");
    }

    {   // the LFO and mod matrix: an LFO on A's level makes tremolo
        NjProcessor p;
        p.initPatch();
        setParam (p, "lfo1_rate", 6.0f);  setParam (p, "mod1_src", 1.0f);
        int dst = -1;
        auto* prm = dynamic_cast<AudioParameterChoice*> (p.apvts.getParameter ("mod1_dst"));
        if (prm != nullptr) for (int i = 0; i < prm->choices.size(); ++i) if (prm->choices[i].containsIgnoreCase ("A Level") || prm->choices[i] == "Volume") { dst = i;  if (prm->choices[i] == "Volume") break; }
        check (dst >= 0, "the mod matrix has a volume or level destination");
        if (dst >= 0)
        {
            setParam (p, "mod1_dst", (float) dst);  setParam (p, "mod1_amt", 1.0f);
            auto b = hold (p, 60, 1.2);
            float lo = 1.0f, hi = 0.0f;
            for (int k = 4; k < 40; ++k) { const float r = b.getRMSLevel (0, k * 1200, 1200);  lo = jmin (lo, r);  hi = jmax (hi, r); }
            std::cout << "      LFO on " << prm->choices[dst] << ": rms " << lo << " to " << hi << std::endl;
            check (hi > lo * 2.0f, "LFO 1 through the mod matrix moves the level");
        }
    }

    {   // unison, mono and polyphony
        NjProcessor p;
        p.initPatch();
        Player t (p);
        for (int n : { 48, 52, 55, 60 }) t.on (n);
        t.run (0.2);
        check (p.activeVoices() == 4, "four keys play four voices (" + String (p.activeVoices()) + ")");
        setParam (p, "vmode", 1.0f);
        Player m (p);
        m.on (48);  m.run (0.1);  m.on (55);  m.run (0.1);
        check (p.activeVoices() <= 2, "mono mode plays one key at a time (" + String (p.activeVoices()) + " voices sounding)");
        NjProcessor u;
        u.initPatch();
        setParam (u, "unison", 4.0f);  setParam (u, "uni_detune", 0.5f);  setParam (u, "uni_spread", 1.0f);
        auto b = hold (u, 60, 0.5);
        double diff = 0.0;
        for (int i = 9600; i < b.getNumSamples(); ++i) diff += std::abs (b.getSample (0, i) - b.getSample (1, i));
        check (diff / (b.getNumSamples() - 9600) > 0.005, "unison with spread makes a stereo sound");
    }

    {   // the arpeggiator follows the host and plays steps
        NjProcessor p;
        p.initPatch();
        setParam (p, "ea_t3", 30.0f);
        setParam (p, "arp_on", 1.0f);  setParam (p, "arp_gate", 0.4f);
        p.setTransportForTests (120.0, true, 0.0);
        Player t (p);
        t.on (48);  t.on (55);  t.on (60);
        int changes = 0, last = -1;
        for (int k = 0; k < 40; ++k) { t.run (0.05);  if (p.arpStep() != last) { ++changes;  last = p.arpStep(); } }
        std::cout << "      arp: " << changes << " step changes in 2 s" << std::endl;
        check (changes >= 8, "the arpeggiator steps through the held chord");
        check (t.finite() && t.peak() > 0.01f, "the arpeggiator sounds");
    }

    {   // morph: four stored sounds, blended by the pad
        NjProcessor p;
        p.initPatch();
        p.storeCorner (0);
        setParam (p, "b_on", 1.0f);  setParam (p, matrixId (1, 0), 0.8f);  setParam (p, "b_ratio", 5.0f);
        p.storeCorner (1);  p.storeCorner (3);
        p.initPatch();
        p.storeCorner (2);
        setParam (p, "morph_on", 1.0f);  setParam (p, "morph_y", 0.0f);
        setParam (p, "morph_x", 0.0f);
        const float left = brightness (hold (p, 60, 0.4), 9600);
        setParam (p, "morph_x", 1.0f);
        const float right = brightness (hold (p, 60, 0.4), 9600);
        setParam (p, "morph_x", 0.5f);
        const float mid = brightness (hold (p, 60, 0.4), 9600);
        std::cout << "      morph brightness: left " << left << ", middle " << mid << ", right " << right << std::endl;
        check (p.cornerStored (0) && p.cornerStored (3), "corners are stored");
        check (right > left * 1.5f && mid > left * 1.1f && mid < right, "the morph pad blends between the stored sounds");
        MemoryBlock state;
        p.getStateInformation (state);
        NjProcessor q;
        q.setStateInformation (state.getData(), (int) state.getSize());
        check (q.cornerStored (1) && std::abs (getParam (q, "morph_x") - 0.5f) < 0.01f, "the morph corners are saved with the song");
        p.clearCorners();
        check (! p.cornerStored (0), "clear empties the corners");
    }

    {   // effects: a Lyrebird unit in a slot
        NjProcessor p;
        p.initPatch();
        Player dry (p);
        dry.on (60);  dry.run (0.2);  dry.off (60);  dry.run (1.0);
        setParam (p, "fx_on", 1.0f);  setParam (p, "fx1_type", (float) skweepy::lyre::typeFromId ("delay"));  setParam (p, "fx1_on", 1.0f);  setParam (p, "fx1_mix", 0.6f);
        Player wet (p);
        wet.on (60);  wet.run (0.2);  wet.off (60);  wet.run (1.0);
        std::cout << "      tail after release: dry " << dry.rms (0.5) << ", delay " << wet.rms (0.5) << std::endl;
        check (wet.rms (0.5) > dry.rms (0.5) * 10.0f + 1.0e-4f, "a delay in effect slot 1 leaves echoes");
        check (wet.finite(), "the effects stay finite");
    }

    {   // DX7: a single voice and a 32-voice bank
        NjProcessor p;
        const auto single = temp.getChildFile ("single.syx");
        single.replaceWithData (dx7Single ("BRASS  ONE", 1, 0, 1).getData(), 163);
        check (p.importDx7 (single).isEmpty() && p.getDx7Bank().size() == 1, "a DX7 single-voice file imports");
        check (p.getCurrentPresetName().contains ("BRASS"), "the voice keeps its DX7 name (" + p.getCurrentPresetName() + ")");
        const float sine = brightness (hold (p, 60, 0.5), 9600);
        const float sineRms = rmsOf (hold (p, 60, 0.5), 9600);

        auto modulated = dx7Single ("FM TEST", 1, 90, 3);
        const auto m = temp.getChildFile ("fm.syx");
        m.replaceWithData (modulated.getData(), modulated.getSize());
        check (p.importDx7 (m).isEmpty(), "a modulated DX7 voice imports");
        const float fm = brightness (hold (p, 60, 0.5), 9600);
        std::cout << "      DX7 algorithm 1: carrier alone " << sine << " (rms " << sineRms << "), with operator 2 at 90 " << fm << std::endl;
        check (sineRms > 0.01f, "the imported voice sounds");
        check (fm > sine * 1.5f, "the DX7 modulator depth carries over");

        // a bank: 32 voices, packed
        MemoryBlock bank;
        const juce::uint8 head[] = { 0xF0, 0x43, 0x00, 0x09, 0x20, 0x00 };
        bank.append (head, 6);
        for (int v = 0; v < 32; ++v)
        {
            juce::uint8 b[128] = {};
            for (int i = 0; i < 6; ++i)
            {
                juce::uint8* o = b + (5 - i) * 17;
                for (int k = 0; k < 3; ++k) { o[k] = 90;  o[4 + k] = 99; }
                o[3] = 50;  o[14] = (juce::uint8) (i == 0 ? 99 : 60);  o[15] = (juce::uint8) ((1 + i % 3) << 1);  o[12] = 7 << 3;
            }
            for (int k = 0; k < 4; ++k) { b[102 + k] = 99;  b[106 + k] = 50; }
            b[110] = (juce::uint8) v;  b[111] = (juce::uint8) (v % 8);  b[117] = 24;
            const String nm = "VOICE " + String (v + 1);
            for (int k = 0; k < 10; ++k) b[118 + k] = (juce::uint8) (k < nm.length() ? nm[k] : ' ');
            bank.append (b, 128);
        }
        const juce::uint8 tail[] = { 0x00, 0xF7 };
        bank.append (tail, 2);
        const auto bf = temp.getChildFile ("bank.syx");
        bf.replaceWithData (bank.getData(), bank.getSize());
        check (p.importDx7 (bf).isEmpty() && p.getDx7Bank().size() == 32, "a DX7 32-voice bank imports");
        bool allSound = true, allFinite = true;
        for (int v = 0; v < 32; ++v)
        {
            p.loadDx7Voice (v);
            Player t (p);
            t.on (60);  t.run (0.4);
            allSound = allSound && t.rms (0.2) > 0.003f;
            allFinite = allFinite && t.finite() && t.peak() < 4.0f;
        }
        check (allSound && allFinite, "all 32 algorithms play");
        const auto junk = temp.getChildFile ("junk.syx");
        junk.replaceWithText ("not a patch");
        check (p.importDx7 (junk).isNotEmpty(), "a file that is not a DX7 patch is refused with a message");
    }

    {   // every factory preset makes a sound and stays sane
        NjProcessor p;
        int silent = 0, loud = 0, broken = 0;
        StringArray bad;
        for (int i = 0; i < (int) p.getFactoryPresets().size(); ++i)
        {
            p.loadFactoryPreset (i);
            float pk = 0.0f;  bool fin = true;
            const float r = playRiff (p, pk, fin);
            if (! fin) { ++broken;  bad.add (p.getFactoryPresets()[(size_t) i].name + " (not finite)"); }
            else if (r < 0.005f) { ++silent;  bad.add (p.getFactoryPresets()[(size_t) i].name + " (silent " + String (r, 4) + ")"); }
            else if (pk > 3.0f) { ++loud;  bad.add (p.getFactoryPresets()[(size_t) i].name + " (peak " + String (pk, 2) + ")"); }
        }
        if (bad.size() > 0) std::cout << "      " << bad.joinIntoString (", ") << std::endl;
        check (silent == 0 && loud == 0 && broken == 0, "every factory preset plays, at a sane level");
        p.loadFactoryPreset (3);
        const auto name = p.getCurrentPresetName();
        p.loadAdjacentPreset (1);
        check (p.getCurrentPresetName() != name, "next preset moves on");
    }

    {   // state and user presets
        NjProcessor p;
        p.setUserPresetFolder (temp.getChildFile ("presets"));
        p.loadFactoryPreset (10);
        setParam (p, "b_ratio", 3.5f);  setParam (p, matrixId (2, 1), 0.42f);
        MemoryBlock state;
        p.getStateInformation (state);
        NjProcessor q;
        q.setStateInformation (state.getData(), (int) state.getSize());
        check (std::abs (getParam (q, "b_ratio") - 3.5f) < 0.01f && std::abs (getParam (q, matrixId (2, 1)) - 0.42f) < 0.01f, "the song state comes back");
        check (p.saveUserPreset ("My Bell").wasOk() && p.getUserPresetNames().contains ("My Bell"), "a user preset saves");
        p.initPatch();
        check (p.loadUserPreset ("My Bell") && std::abs (getParam (p, "b_ratio") - 3.5f) < 0.01f, "a user preset loads");
        check (p.deleteUserPreset ("My Bell") && ! p.getUserPresetNames().contains ("My Bell"), "a user preset deletes");
        p.randomise (7);
        MemoryBlock a;  p.getStateInformation (a);
        p.randomise (7);
        MemoryBlock b;  p.getStateInformation (b);
        float pk = 0.0f;  bool fin = true;
        playRiff (p, pk, fin);
        check (fin && pk < 4.0f, "a random sound stays sane");
        int sounding = 0;
        for (int s = 1; s <= 20; ++s) { p.randomise (s);  float k = 0.0f;  bool f = true;  if (playRiff (p, k, f) > 0.003f && f) ++sounding; }
        check (sounding >= 18, "random sounds make sound (" + String (sounding) + " of 20)");
    }

    {   // the editor
        NjProcessor p;
        std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
        auto* ne = dynamic_cast<NjEditor*> (ed.get());
        check (ne != nullptr && ed->getWidth() >= 900, "the editor opens");
        if (ne != nullptr)
        {
            const auto pages = NjEditor::pageNames();
            bool allPages = true;
            for (int i = 0; i < pages.size(); ++i) { ne->showPage (i);  ne->refreshForTests();  allPages = allPages && ne->shownPage() == i && ne->countControls() > 5; }
            check (pages.size() >= 7 && allPages, "every page shows its controls (" + pages.joinIntoString (", ") + ")");
            for (int op = 0; op < numOps; ++op) ne->selectOperator (op);
            for (int e = 0; e < numEnvs; ++e) ne->selectEnvelope (e);
            p.loadFactoryPreset (5);
            ne->refreshForTests();
            check (ne->shownPresetName() == p.getCurrentPresetName(), "the preset name shows");
            const auto before = p.getCurrentPresetName();
            ne->clickRandom();
            check (p.getCurrentPresetName() != before, "the dice makes a new sound");
        }
    }

    {   // the error log
        NjProcessor p;
        logcheck::checkErrorLog (p, p.loudness, [] (bool ok, const String& what) { check (ok, what); });
    }

    temp.deleteRecursively();
    std::cout << (failures == 0 ? "ALL PASSED" : String (failures) + " FAILED") << std::endl;
    return failures == 0 ? 0 : 1;
}
