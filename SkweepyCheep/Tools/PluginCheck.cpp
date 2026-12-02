// End-to-end checks of the whole plug-in (processor, MIDI, macros, waves from samples, presets, A/B, saved state)
// without a host. Optionally writes audio demos:   skweepy_plugin_check [folder for demo WAVs]
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <limits>

#include "FactoryPresets.h"
#include "PluginProcessor.h"

using namespace juce;
using skweepy::SkweepyProcessor;

namespace
{
    int failures = 0;
    constexpr double sr = 48000.0;
    constexpr int block = 256;

    void check (bool ok, const String& what)
    {
        std::cout << (ok ? "ok:   " : "FAIL: ") << what << std::endl;
        if (! ok) ++failures;
    }

    struct Player
    {
        SkweepyProcessor& p;
        AudioBuffer<float> out { 2, 0 };
        MidiBuffer pending;            // events for the next block, at sample offsets

        explicit Player (SkweepyProcessor& proc) : p (proc)
        {
            p.setPlayConfigDetails (0, 2, sr, block);
            p.prepareToPlay (sr, block);
        }

        void send (const MidiMessage& m)             { pending.addEvent (m, 0); }
        void cc (int number, int value)              { send (MidiMessage::controllerEvent (1, number, value)); }
        void on (int note, int velocity)             { send (MidiMessage::noteOn (1, note, (uint8) velocity)); }
        void off (int note)                          { send (MidiMessage::noteOn (1, note, (uint8) 0)); }

        void run (double seconds)
        {
            int remaining = roundToInt (seconds * sr);
            while (remaining > 0)
            {
                const int n = jmin (block, remaining);
                AudioBuffer<float> buffer (2, n);
                buffer.clear();
                p.processBlock (buffer, pending);
                pending.clear();
                const int start = out.getNumSamples();
                out.setSize (2, start + n, true);
                out.copyFrom (0, start, buffer, 0, 0, n);
                out.copyFrom (1, start, buffer, 1, 0, n);
                remaining -= n;
            }
        }

        // A tongued NuRAD note: CC2 rises for about 20 ms before the note-on.
        void tongue (int note, int breath)
        {
            for (int i = 1; i <= 3; ++i) { cc (2, breath * i / 4); run (0.006); }
            cc (2, breath);
            on (note, breath);
        }
        void slurTo (int from, int to)               { on (to, 100); run (0.002); off (from); }
        void stop (int note)                         { off (note); run (0.003); cc (2, 0); }

        float rmsOfLast (double seconds) const
        {
            const int n = jmin (out.getNumSamples(), roundToInt (seconds * sr));
            return out.getRMSLevel (0, out.getNumSamples() - n, n);
        }
        bool finite() const
        {
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < out.getNumSamples(); ++i)
                    if (! std::isfinite (out.getSample (ch, i))) return false;
            return true;
        }
        // level of one frequency in the last stretch of audio
        float partial (double hz, double seconds = 0.25) const
        {
            const int n = jmin (out.getNumSamples(), roundToInt (seconds * sr)), start = out.getNumSamples() - n;
            double re = 0.0, im = 0.0;
            for (int i = 0; i < n; ++i)
            {
                const double window = 0.5 - 0.5 * std::cos (MathConstants<double>::twoPi * i / n);
                const double phase = MathConstants<double>::twoPi * hz * i / sr;
                re += out.getSample (0, start + i) * window * std::cos (phase);
                im -= out.getSample (0, start + i) * window * std::sin (phase);
            }
            return (float) (4.0 * std::sqrt (re * re + im * im) / n);
        }

        bool writeWav (const File& file) const
        {
            file.deleteFile();
            WavAudioFormat wav;
            auto stream = std::make_unique<FileOutputStream> (file);
            if (! stream->openedOk()) return false;
            std::unique_ptr<AudioFormatWriter> writer (wav.createWriterFor (stream.get(), sr, 2u, 16, StringPairArray(), 0));
            if (writer == nullptr) return false;
            stream.release();
            return writer->writeFromAudioSampleBuffer (out, 0, out.getNumSamples());
        }
    };

    void setParam (SkweepyProcessor& p, const String& paramId, float realValue)
    {
        auto* param = p.getParameters().getParameter (paramId);
        jassert (param != nullptr);
        param->setValueNotifyingHost (param->convertTo0to1 (realValue));
    }

    float getParam (SkweepyProcessor& p, const String& paramId)
    {
        return p.getParameters().getRawParameterValue (paramId)->load();
    }

    // parameter values pass through a 0..1 mapping, so compare with a little tolerance
    bool is (SkweepyProcessor& p, const String& paramId, float expected)
    {
        return std::abs (getParam (p, paramId) - expected) <= 1.0e-3f * jmax (1.0f, std::abs (expected));
    }

    bool sameWave (const skweepy::EditorHost::WaveShape& a, const skweepy::EditorHost::WaveShape& b)
    {
        for (size_t i = 0; i < a.size(); ++i)
            if (std::abs (a[i] - b[i]) > 1.0e-3f) return false;      // stored with four decimals
        return true;
    }

    File makeSineFile (const File& folder, const String& name, double seconds, double rate,
                       double hz = 220.0, double silentFirst = 0.0, bool invertRight = false)
    {
        const int n = roundToInt (seconds * rate);
        AudioBuffer<float> audio (2, n);
        for (int i = 0; i < n; ++i)
        {
            const double t = (double) i / rate;
            const float v = t < silentFirst ? 0.0f : 0.5f * std::sin ((float) (MathConstants<double>::twoPi * hz * t));
            audio.setSample (0, i, v);
            audio.setSample (1, i, invertRight ? -v : v);
        }
        const auto file = folder.getChildFile (name);
        file.deleteFile();
        WavAudioFormat wav;
        auto stream = std::make_unique<FileOutputStream> (file);
        std::unique_ptr<AudioFormatWriter> writer (wav.createWriterFor (stream.get(), rate, 2u, 16, StringPairArray(), 0));
        stream.release();
        writer->writeFromAudioSampleBuffer (audio, 0, n);
        return file;
    }

    // A short phrase the way a NuRAD would send it.
    void playPhrase (Player& t, const int* notes, int count, double noteSeconds)
    {
        t.tongue (notes[0], 110);
        for (int i = 0; i < count; ++i)
        {
            t.run (noteSeconds * 0.5);
            t.cc (2, 70 + (i * 13) % 50);                 // breath keeps moving
            t.run (noteSeconds * 0.5);
            if (i + 1 < count)
            {
                if (i % 3 == 2) { t.stop (notes[i]); t.run (0.05); t.tongue (notes[i + 1], 115); }   // tongue some
                else            { t.cc (2, 105); t.slurTo (notes[i], notes[i + 1]); }                   // slur the rest
            }
        }
        t.stop (notes[count - 1]);
        t.run (1.2);
    }
}

// ---- part renderer: plays a little score through the plug-in, for demo tracks ----------------------------
// skweepy_plugin_check --render <score.txt> <out.wav>
// Score lines:  bpm <n> | factory <index> | sample <file> | param <id> <value> | length <beats>
//               note <startBeat> <lengthBeats> <midiNote> <velocity> | cc <beat> <number> <value>
//               set <beat> <id> <value>  (a parameter change at that beat, e.g. a new wobble rate)
//               samplesw <beat> <file>   (load another recording into the sampler at that beat; later 'set' lines still apply)
//               wave <beat> <osc 0-2> <128 values>  (a drawn wave for that oscillator, from that beat on)
// A note that starts before the previous one ends is a slur (glide, no new attack), as a wind controller sends it.
namespace
{
    struct ScorePlayHead : AudioPlayHead
    {
        double bpm = 120.0, ppq = 0.0;
        Optional<PositionInfo> getPosition() const override
        {
            PositionInfo info;
            info.setBpm (bpm);
            info.setPpqPosition (ppq);
            info.setIsPlaying (true);
            info.setTimeSignature (TimeSignature { 4, 4 });
            return info;
        }
    };

    int renderScore (const File& scoreFile, const File& outFile)
    {
        constexpr double rate = 44100.0;
        constexpr int blockSize = 256;
        SkweepyProcessor p;
        ScorePlayHead head;
        p.setPlayHead (&head);
        p.setPlayConfigDetails (0, 2, rate, blockSize);
        p.prepareToPlay (rate, blockSize);

        struct Event { double beat; MidiMessage message; };
        std::vector<Event> events;
        struct Change { double beat; RangedAudioParameter* param; float value; };
        std::vector<Change> changes;
        struct SampleSwitch { double beat; File file; };
        struct WaveSwitch { double beat; int osc; skweepy::EditorHost::WaveShape shape; };
        std::vector<WaveSwitch> waveSwitches;
        std::vector<SampleSwitch> switches;
        double lengthBeats = 0.0;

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
            else if (cmd == "factory") p.getPresets().loadFactoryPreset (t[1].getIntValue());
            else if (cmd == "sample")
            {
                String description;
                if (p.loadSample (File::getCurrentWorkingDirectory().getChildFile (t[1].unquoted()), description).failed())
                    { std::cerr << "cannot load sample " << t[1] << std::endl; return 1; }
            }
            else if (cmd == "param")
            {
                auto* param = p.getParameters().getParameter (t[1]);
                if (param == nullptr) { std::cerr << "unknown parameter " << t[1] << std::endl; return 1; }
                param->setValueNotifyingHost (param->convertTo0to1 (t[2].getFloatValue()));
            }
            else if (cmd == "length")  lengthBeats = t[1].getDoubleValue();
            else if (cmd == "note")
            {
                const double start = t[1].getDoubleValue(), len = t[2].getDoubleValue();
                const int note = t[3].getIntValue(), vel = jlimit (1, 127, t[4].getIntValue());
                events.push_back ({ start, MidiMessage::noteOn (1, note, (uint8) vel) });
                events.push_back ({ start + len, MidiMessage::noteOn (1, note, (uint8) 0) });
            }
            else if (cmd == "wave" && t.size() >= 3 + skweepy::EditorHost::numWavePoints)
            {
                WaveSwitch w { t[1].getDoubleValue(), t[2].getIntValue(), {} };
                for (int i = 0; i < skweepy::EditorHost::numWavePoints; ++i) w.shape[(size_t) i] = t[3 + i].getFloatValue();
                waveSwitches.push_back (w);
            }
            else if (cmd == "samplesw")
                switches.push_back ({ t[1].getDoubleValue(), File::getCurrentWorkingDirectory().getChildFile (t[2].unquoted()) });
            else if (cmd == "set")
            {
                auto* param = dynamic_cast<RangedAudioParameter*> (p.getParameters().getParameter (t[2]));
                if (param == nullptr) { std::cerr << "unknown parameter " << t[2] << std::endl; return 1; }
                changes.push_back ({ t[1].getDoubleValue(), param, t[3].getFloatValue() });
            }
            else if (cmd == "cc")
                events.push_back ({ t[1].getDoubleValue(), MidiMessage::controllerEvent (1, t[2].getIntValue(), t[3].getIntValue()) });
        }

        // note-offs a hair later than note-ons at the same beat, so touching notes slur like a NuRAD's
        std::stable_sort (events.begin(), events.end(), [] (const Event& a, const Event& b)
        {
            if (a.beat < b.beat) return true;
            if (b.beat < a.beat) return false;
            return a.message.getVelocity() > b.message.getVelocity();
        });

        const double samplesPerBeat = rate * 60.0 / head.bpm;
        const int total = (int) ((lengthBeats + 4.0) * samplesPerBeat);
        AudioBuffer<float> out (2, total);
        out.clear();
        size_t next = 0, nextChange = 0, nextSwitch = 0, nextWave = 0;
        std::stable_sort (waveSwitches.begin(), waveSwitches.end(), [] (const WaveSwitch& a, const WaveSwitch& b) { return a.beat < b.beat; });
        std::stable_sort (switches.begin(), switches.end(), [] (const SampleSwitch& a, const SampleSwitch& b) { return a.beat < b.beat; });
        std::stable_sort (changes.begin(), changes.end(), [] (const Change& a, const Change& b) { return a.beat < b.beat; });
        for (int pos = 0; pos < total; pos += blockSize)
        {
            const int n = jmin (blockSize, total - pos);
            MidiBuffer midi;
            while (next < events.size() && (int) (events[next].beat * samplesPerBeat) < pos + n)
            {
                midi.addEvent (events[next].message, jmax (0, (int) (events[next].beat * samplesPerBeat) - pos));
                ++next;
            }
            while (nextWave < waveSwitches.size() && waveSwitches[nextWave].beat * samplesPerBeat < (double) (pos + n))
            {
                p.setCustomWave (waveSwitches[nextWave].osc, waveSwitches[nextWave].shape);
                ++nextWave;
            }
            while (nextSwitch < switches.size() && switches[nextSwitch].beat * samplesPerBeat < (double) (pos + n))
            {
                String description;
                if (p.loadSample (switches[nextSwitch].file, description).failed())
                    std::cerr << "cannot load " << switches[nextSwitch].file.getFullPathName() << std::endl;
                ++nextSwitch;
            }
            while (nextChange < changes.size() && changes[nextChange].beat * samplesPerBeat < (double) (pos + n))
            {
                auto& c = changes[nextChange++];
                c.param->setValueNotifyingHost (c.param->convertTo0to1 (c.value));
            }
            head.ppq = pos / samplesPerBeat;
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
        std::cout << "rendered " << outFile.getFullPathName() << " (" << String (total / rate, 1) << " s, peak "
                  << String (out.getMagnitude (0, total), 3) << ")" << std::endl;
        return 0;
    }
}

int main (int argc, char** argv)
{
    if (argc == 4 && String (argv[1]) == "--render")
    {
        ScopedJuceInitialiser_GUI juce;
        return renderScore (File::getCurrentWorkingDirectory().getChildFile (argv[2]), File::getCurrentWorkingDirectory().getChildFile (argv[3]));
    }

    ScopedJuceInitialiser_GUI gui;
    const auto temp = File::getSpecialLocation (File::tempDirectory).getChildFile ("skweepy_check_" + String (Time::getMillisecondCounter()));
    temp.createDirectory();

    {   // out of the box: Init is a sine, a NuRAD phrase just plays
        SkweepyProcessor p;
        Player t (p);
        check (p.getPresets().getCurrentPresetName() == "Init" && ! p.getPresets().isModified(), "starts on the unmodified Init preset");
        check (is (p, "osc2Wave", 0.0f) && is (p, "osc2On", 1.0f) && is (p, "osc1On", 0.0f) && is (p, "osc3On", 0.0f) && is (p, "osc2Fm", 0.0f)
               && is (p, "filterOn", 0.0f) && is (p, "flangerOn", 0.0f), "Init = one sine oscillator, filter and flanger off");
        t.run (0.2);
        check (t.rmsOfLast (0.2) < 1.0e-9f, "silent until played");
        t.tongue (69, 110);
        t.run (0.5);
        const auto status = p.getStatus();
        check (t.rmsOfLast (0.2) > 0.1f && t.finite(), "a NuRAD note sounds with no setup");
        check (status.breathDriven && status.breathSource == "CC2" && ! status.mpeActive && status.midiActive, "status reports breath on CC2, not MPE");
        check (t.partial (440.0) > 0.2f && t.partial (880.0) < 0.002f, "and it is a clean 440 Hz sine");
        std::vector<float> scope (512);
        check (p.readScope (scope.data(), 512) == 512 && std::abs (scope[0]) < 0.08f && scope[20] > scope[0], "the scope starts on a rising zero crossing");
        t.stop (69);
        t.run (0.5);
        check (t.rmsOfLast (0.2) < 1.0e-4f, "and stops with the breath");

        // on-screen / computer keyboard
        p.getKeyboardState().noteOn (1, 60, 0.8f);
        t.run (1.5);
        check (t.rmsOfLast (0.2) > 0.1f && ! p.getStatus().breathDriven, "the on-screen keyboard plays by velocity");
        p.getKeyboardState().noteOff (1, 60, 0.0f);
        t.run (0.5);
        check (t.rmsOfLast (0.2) < 1.0e-4f, "and releases");
        check (p.supportsMPE() && p.acceptsMidi() && ! p.producesMidi(), "advertises MIDI in and MPE");
    }

    {   // key response: from a note-on to sound, through the whole plug-in
        SkweepyProcessor p;
        Player t (p);
        check (p.getLatencySamples() == 0, "the plug-in adds no latency of its own");
        t.run (0.1);
        const int event = t.out.getNumSamples() + 37;
        t.pending.addEvent (MidiMessage::noteOn (1, 96, (uint8) 110), 37);      // mid-block: MIDI lands on its exact sample
        t.run (0.3);
        const float steady = t.out.getMagnitude (0, t.out.getNumSamples() - 2400, 2400);
        double ms = 1.0e9;
        for (int i = event; i < t.out.getNumSamples(); ++i)
            if (std::abs (t.out.getSample (0, i)) >= 0.5f * steady) { ms = 1000.0 * (i - event) / sr; break; }
        std::cout << "      key press to half level: " << String (ms, 2) << " ms" << std::endl;
        check (ms <= 3.0, "a key press is heard within 3 ms");
        t.off (96);  t.run (0.3);

        // every factory preset: how long after a key press the sound is clearly there (a tenth of its own peak).
        // Bowed, blown and pad sounds swell in on purpose; they are listed, not failed.
        const auto names = p.getPresets().getFactoryPresetNames();
        StringArray slow;
        int fast = 0;
        for (int i = 0; i < names.size(); ++i)
        {
            p.getPresets().loadFactoryPreset (i);
            t.out.setSize (2, 0);
            t.run (0.3);
            const int at = t.out.getNumSamples();
            t.on (72, 110);
            t.run (1.0);
            const float top = t.out.getMagnitude (0, at, t.out.getNumSamples() - at);
            double onset = 1.0e9;
            for (int k = at; k < t.out.getNumSamples(); ++k)
                if (std::abs (t.out.getSample (0, k)) >= 0.1f * top) { onset = 1000.0 * (k - at) / sr; break; }
            if (onset <= 3.0) ++fast; else slow.add (names[i] + " " + String (roundToInt (onset)) + " ms");
            t.off (72);
            t.run (0.4);
        }
        std::cout << "      presets heard within 3 ms of a key press: " << fast << " of " << names.size() << std::endl;
        std::cout << "      slower (they swell in by design): " << slow.joinIntoString (", ") << std::endl;
    }

    {   // polyphony: keys on a keyboard play chords (angel II and the tongue), one line for a wind controller
        SkweepyProcessor p;
        Player t (p);
        check (is (p, "poly", 1.0f), "poly is on out of the box");
        for (int n : { 60, 64, 67 }) p.getKeyboardState().noteOn (1, n, 0.8f);
        t.run (0.6);
        check (p.getStatus().voices == 3 && t.partial (261.63) > 0.05f && t.partial (329.63) > 0.05f && t.partial (392.0) > 0.05f,
               "a chord on the keyboard sounds all three notes");
        for (int n : { 60, 64, 67 }) p.getKeyboardState().noteOff (1, n, 0.0f);
        t.run (0.6);
        String description;
        setParam (p, "osc2On", 0);
        check (p.loadSample (makeSineFile (temp, "Poly A3.wav", 3.0, 44100.0, 220.0), description).wasOk(), "a recording for the tongue");
        for (int n : { 57, 61, 64 }) p.getKeyboardState().noteOn (1, n, 0.8f);
        t.run (0.6);
        check (p.getStatus().voices == 3 && t.partial (220.0) > 0.05f && t.partial (277.18) > 0.05f && t.partial (329.63) > 0.05f,
               "the tongue plays the recording as a chord");
        for (int n : { 57, 61, 64 }) p.getKeyboardState().noteOff (1, n, 0.0f);
        t.run (0.6);
        setParam (p, "poly", 0);
        for (int n : { 57, 61, 64 }) p.getKeyboardState().noteOn (1, n, 0.8f);
        t.run (0.6);
        check (p.getStatus().voices == 1, "poly off: one note at a time");
        for (int n : { 57, 61, 64 }) p.getKeyboardState().noteOff (1, n, 0.0f);
        t.run (0.3);
        setParam (p, "modWheel", 0.7f);
        t.run (0.2);
        check (std::abs (p.getStatus().modWheel - 0.7f) < 0.02f, "the on-screen mod wheel reaches the synth");
    }

    {   // macros
        SkweepyProcessor p;
        Player t (p);
        setParam (p, "osc2Wave", 2);  setParam (p, "filterOn", 1);  setParam (p, "cutoff", 200);
        setParam (p, "breathCutoff", 0);  setParam (p, "keyTrack", 0);
        check (p.canMapToMacro ("cutoff") && ! p.canMapToMacro ("filterOn") && ! p.canMapToMacro ("osc1Wave") && ! p.canMapToMacro ("macro2"),
               "knobs can be macro targets; switches, menus and macros cannot");
        p.addMacroMapping (0, "cutoff");
        p.addMacroMapping (0, "resonance");
        p.addMacroMapping (2, "cutoff");
        check (p.getMacroMappings().size() == 3 && p.getMacroMappings()[0].depth > 0.0f, "click-to-map adds mappings with a useful depth");
        t.tongue (45, 127);
        t.run (0.6);
        const float dark = t.partial (1100.0);
        setParam (p, "macro1", 1.0f);
        t.run (0.6);
        const float bright = t.partial (1100.0);
        check (bright > dark * 10.0f, "turning the macro moves the mapped knob's effect (cutoff opens)");
        check (std::abs (getParam (p, "cutoff") - 200.0f) < 0.5f, "the mapped knob itself keeps its own value");
        p.removeMacroMapping (0, "cutoff");
        p.removeMacroMapping (2, "cutoff");
        t.run (0.6);
        check (p.getMacroMappings().size() == 1 && t.partial (1100.0) < dark * 3.0f, "unmapping removes the effect");
        p.setMacroDepth (0, "resonance", -0.25f);
        check (std::abs (p.getMacroMappings()[0].depth + 0.25f) < 1.0e-6f, "mapping depth can be edited");
    }

    {   // drawn waves, and waves made from recordings
        SkweepyProcessor p;
        Player t (p);
        auto shape = p.getCustomWave (1);
        for (size_t i = 0; i < shape.size(); ++i) shape[i] = i < shape.size() / 2 ? 0.9f : -0.9f;     // draw a square
        p.setCustomWave (1, shape);
        setParam (p, "osc2Wave", 4);
        t.tongue (57, 127);
        t.run (0.6);
        check (t.partial (220.0) > 0.3f && t.partial (660.0) > 0.08f && t.partial (440.0) < 0.01f, "a drawn square wave sounds like a square (odd harmonics)");
        check (sameWave (p.getCustomWave (1), shape) && p.getPresets().isModified(), "the drawn wave is stored and marks the preset modified");

        // each oscillator has its own drawing
        auto second = p.getCustomWave (2);
        for (size_t i = 0; i < second.size(); ++i) second[i] = 1.0f - 2.0f * (float) i / (float) (second.size() - 1);   // falling saw
        p.setCustomWave (2, second);
        check (sameWave (p.getCustomWave (1), shape) && sameWave (p.getCustomWave (2), second) && ! sameWave (p.getCustomWave (0), second),
               "each oscillator keeps its own drawn wave");
        setParam (p, "osc2On", 0);  setParam (p, "osc3On", 1);  setParam (p, "osc3Wave", 4);  setParam (p, "osc3Semis", 0);
        t.run (0.4);
        check (t.partial (220.0) > 0.2f && t.partial (440.0) > 0.08f, "oscillator 2 plays its own drawing (a saw: all harmonics)");
        setParam (p, "osc2On", 1);  setParam (p, "osc3On", 0);
        t.stop (57);
        t.run (0.3);

        // drop a recording onto oscillator 3: it becomes that oscillator's wave, then it can be redrawn
        setParam (p, "osc2On", 0);
        setParam (p, "osc3Wave", 2);  setParam (p, "osc3On", 0);  setParam (p, "osc3Semis", 0);
        String description;
        const auto made = p.loadWaveFromSample (2, makeSineFile (temp, "Tone Bell.wav", 2.0, 44100.0), description);
        std::cout << "      " << description << std::endl;
        check (made.wasOk() && description == "Tone Bell: 220 Hz cycle", "a dropped recording is turned into a wave and named");
        check (is (p, "osc3Wave", 4.0f) && is (p, "osc3On", 1.0f), "...the oscillator switches to Custom and on, so it is heard at once");
        float pk = 0.0f, dc = 0.0f;
        double h2 = 0.0;
        const auto fromFile = p.getCustomWave (2);
        for (size_t i = 0; i < fromFile.size(); ++i)
        {
            pk = jmax (pk, std::abs (fromFile[i]));
            dc += fromFile[i];
            h2 += fromFile[i] * std::sin (2.0 * MathConstants<double>::twoPi * (double) i / (double) fromFile.size());
        }
        check (std::abs (pk - 0.95f) < 0.01f && std::abs (dc) < 1.0f && std::abs (fromFile[32] - 0.95f) < 0.02f && std::abs (h2) < 2.0,
               "...and the wave is one clean cycle of the recording (a sine)");
        t.tongue (69, 127);
        t.run (0.6);
        check (t.partial (440.0) > 0.2f && t.partial (880.0) < 0.01f, "the wave plays at the played pitch (A4), not the recording's");
        auto edited = fromFile;
        for (size_t i = 70; i < 90; ++i) edited[i] = 0.9f;                   // draw over part of it
        p.setCustomWave (2, edited);
        t.run (0.6);
        check (t.partial (880.0) > 0.02f && sameWave (p.getCustomWave (2), edited), "the wave made from a recording can be redrawn");
        t.stop (69);
        t.run (0.3);

        check (p.loadWaveFromSample (1, makeSineFile (temp, "long.wav", 34.0, 8000.0), description).wasOk(), "a 34-second recording works for a wave too");
        check (p.loadWaveFromSample (0, temp.getChildFile ("missing.wav"), description).failed(), "a bad file gives an error, not a crash");
        check (sameWave (p.getCustomWave (2), edited), "...and leaves the waves alone");
        check (p.loadWaveFromSample (5, makeSineFile (temp, "x.wav", 1.0, 44100.0), description).failed(), "an oscillator that does not exist is refused");
        setParam (p, "osc2On", 1);
    }

    {   // the sampler: oscillator 1 (the tongue) plays a recording between two markers that can move at any time
        SkweepyProcessor p;
        Player t (p);
        auto* osc1 = dynamic_cast<AudioParameterChoice*> (p.getParameters().getParameter ("osc1Wave"));
        auto* osc2 = dynamic_cast<AudioParameterChoice*> (p.getParameters().getParameter ("osc2Wave"));
        check (osc1 != nullptr && osc2 != nullptr && osc1->choices.size() == 6 && osc2->choices.size() == 5 && osc1->choices[5] == "Sample",
               "only oscillator 1 has the Sample wave");

        String description;
        setParam (p, "osc2On", 0);                                            // only the sampler sounds in these checks
        const auto first = p.loadSample (makeSineFile (temp, "Cello A3.wav", 3.0, 44100.0, 220.0), description);
        const auto display = p.getSampleDisplay();
        std::cout << "      " << description << std::endl;
        check (first.wasOk() && display.isLoaded() && display.name == "Cello A3" && std::abs (display.lengthSeconds - 3.0) < 0.01 && ! display.truncated
                   && display.peaks.size() == 1000,
               "loads a recording and reports its name, length and waveform");
        check (is (p, "osc1Wave", 5.0f) && is (p, "osc1On", 1.0f) && is (p, "sampleStart", 0.0f) && is (p, "sampleEnd", 1.0f),
               "oscillator 1 switches to Sample and the markers cover the whole recording");
        check (is (p, "sampleRoot", 57.0f) && description.contains ("root A3"), "the recording's pitch becomes the root note: " + description);

        t.tongue (57, 120);
        t.run (0.6);
        check (t.partial (220.0) > 0.2f, "playing the root note plays the recording at its own pitch");
        t.cc (2, 120);  t.on (69, 120);  t.run (0.6);                         // slur up an octave
        check (t.partial (440.0) > 0.2f && t.partial (220.0) < 0.05f, "playing higher plays it higher");
        const auto head = p.getStatus().samplePlayhead;
        check (head > 0.0f && head < 1.0f, "the status reports where the sampler is in the recording");
        t.stop (57);  t.off (69);  t.run (0.4);
        check (p.getStatus().samplePlayhead < 0.0f, "and nothing when it is silent");

        // markers: a recording with one second of silence, then tone
        check (p.loadSample (makeSineFile (temp, "Late tone.wav", 3.0, 44100.0, 220.0, 1.5), description).wasOk(), "loads a recording that starts with silence");
        setParam (p, "sampleLoop", 0);
        t.tongue (57, 120);
        t.run (0.8);
        check (t.rmsOfLast (0.2) < 1.0e-3f, "it is silent while the silent part plays");
        t.stop (57);  t.run (0.4);
        setParam (p, "sampleStart", 0.55f);
        t.tongue (57, 120);
        t.run (0.5);
        check (t.rmsOfLast (0.2) > 0.1f, "moving the start marker past the silence makes it sound at once");
        setParam (p, "sampleEnd", 0.7f);                                      // the end marker moves while playing
        t.run (1.0);
        check (t.rmsOfLast (0.2) < 1.0e-3f, "and moving the end marker shortens it, also while it plays");
        t.stop (57);  t.run (0.3);

        // markers are parameters: a macro can sweep them
        p.addMacroMapping (0, "sampleStart");
        check (p.getMacroMappings().size() == 1, "the start marker can be driven by a macro");
        p.removeMacroMapping (0, "sampleStart");

        // a minute is the limit
        check (p.loadSample (makeSineFile (temp, "Long.wav", 75.0, 8000.0, 220.0), description).wasOk(), "a long recording loads");
        check (std::abs (p.getSampleDisplay().lengthSeconds - 60.0) < 0.01 && p.getSampleDisplay().truncated && description.contains ("first minute"),
               "only the first minute is used: " + description);

        // the heaviest realistic case: a minute of 96 kHz stereo (23 MB) loads quickly and does not balloon memory
        {
            const auto heavy = makeSineFile (temp, "Heavy.wav", 60.0, 96000.0, 220.0);
            const auto started = Time::getMillisecondCounterHiRes();
            const auto ok = p.loadSample (heavy, description).wasOk();
            const auto took = Time::getMillisecondCounterHiRes() - started;
            std::cout << "      loading 60 s of 96 kHz stereo took " << (int) took << " ms" << std::endl;
            check (ok && took < 20000.0, "a minute of 96 kHz stereo loads in reasonable time");
            heavy.deleteFile();
        }

        // bad files change nothing
        const auto before = p.getSampleDisplay().name;
        check (p.loadSample (temp.getChildFile ("missing.wav"), description).failed() && p.getSampleDisplay().name == before, "a bad file gives an error and keeps the current recording");
        check (p.loadSample (makeSineFile (temp, "Silence.wav", 1.0, 44100.0, 220.0, 5.0), description).failed(), "a silent file is refused");

        // an inverted stereo pair (channels cancel) still loads, using one channel
        check (p.loadSample (makeSineFile (temp, "Odd phase.wav", 2.0, 44100.0, 220.0, 0.0, true), description).wasOk(), "a stereo file whose channels cancel out is still usable");
        t.tongue (57, 120);
        t.run (0.5);
        check (t.rmsOfLast (0.2) > 0.1f, "...and it sounds");
        t.stop (57);  t.run (0.3);

        // it is saved with the project, with its markers
        setParam (p, "sampleStart", 0.2f);  setParam (p, "sampleEnd", 0.9f);  setParam (p, "sampleRoot", 60.0f);
        MemoryBlock saved;
        p.getStateInformation (saved);
        std::cout << "      project state with a 2 s recording: " << (int) (saved.getSize() / 1024) << " KB" << std::endl;
        SkweepyProcessor q;
        Player u (q);
        q.setStateInformation (saved.getData(), (int) saved.getSize());
        check (q.getSampleDisplay().isLoaded() && q.getSampleDisplay().name == "Odd phase" && std::abs (q.getSampleDisplay().lengthSeconds - 2.0) < 0.01
                   && is (q, "osc1Wave", 5.0f) && is (q, "sampleStart", 0.2f) && is (q, "sampleEnd", 0.9f) && is (q, "sampleRoot", 60.0f),
               "a reopened project has the recording, its markers and root note");
        u.tongue (60, 120);
        u.run (0.5);
        check (u.rmsOfLast (0.2) > 0.1f && u.finite(), "...and it plays");

        // presets keep it; Init and clearing remove it
        auto& presets = p.getPresetManager();
        presets.setUserPresetFolder (temp.getChildFile ("Sampler presets"));
        check (presets.saveUserPreset ("Tongue sampler").wasOk(), "saves a preset that contains a recording");
        presets.initPatch();
        check (! p.getSampleDisplay().isLoaded() && is (p, "osc1On", 0.0f) && is (p, "osc2On", 1.0f) && is (p, "osc2Wave", 0.0f), "Init removes the recording and goes back to a sine");
        check (presets.loadUserPreset ("Tongue sampler") && p.getSampleDisplay().isLoaded() && is (p, "osc1Wave", 5.0f) && is (p, "sampleEnd", 0.9f),
               "loading the preset brings the recording and its markers back");
        p.clearSample();
        check (! p.getSampleDisplay().isLoaded() && is (p, "osc1On", 0.0f), "clearing the recording switches the sampler off");

        // a saved sound that asks for the Sample wave but carries no recording is silent, not broken
        setParam (p, "osc1On", 1);  setParam (p, "osc2On", 0);
        t.tongue (60, 120);
        t.run (0.4);
        check (t.finite() && t.rmsOfLast (0.2) < 1.0e-6f, "the Sample wave with no recording is silent");
        t.stop (60);
    }

    {   // presets, A/B, and saving with the project
        SkweepyProcessor p;
        Player t (p);
        auto& presets = p.getPresetManager();
        presets.setUserPresetFolder (temp.getChildFile ("Presets"));

        check (presets.getFactoryPresetNames()[0] == "Bassist" && presets.getFactoryPresetNames().size() == (int) skweepy::factoryPresets().size(),
               "factory presets are listed, Bassist first");
        presets.loadFactoryPreset (0);
        check (presets.getCurrentPresetName() == "Bassist" && ! presets.isModified(), "loading a factory preset names it and is not 'modified'");
        check (is (p, "octave", -2.0f) && is (p, "filterOn", 1.0f) && is (p, "osc3On", 1.0f) && is (p, "filterType", 0.0f),
               "Bassist = three oscillators into the ladder filter, two octaves down");
        check (p.getMacroMappings().size() == 3, "Bassist comes with macros mapped");
        t.tongue (72, 110);
        t.run (0.6);
        check (t.rmsOfLast (0.2) > 0.05f && t.finite() && t.partial (130.81, 0.4) > 0.02f, "Bassist plays a low C from the NuRAD's home position");
        t.stop (72);
        t.run (0.3);

        // edit it, draw a wave, save as a user preset
        setParam (p, "cutoff", 333.0f);
        check (presets.isModified(), "editing marks the preset modified");
        auto shape = p.getCustomWave (2);
        shape[5] = -0.5f;
        p.setCustomWave (2, shape);
        check (presets.saveUserPreset ("  My Bass: v1 ").wasOk(), "saves a user preset");
        const auto names = presets.getUserPresetNames();
        check (names.size() == 1 && presets.getCurrentPresetName() == names[0] && ! presets.isModified()
               && presets.getUserPresetFolder().getChildFile (names[0] + ".skweepy").existsAsFile(),
               "the preset is a file in the preset folder (name made file-safe): " + names.joinIntoString (", "));
        check (presets.userPresetExists (names[0]) && presets.saveUserPreset ("").failed(), "refuses an empty name");

        presets.initPatch();
        check (presets.getCurrentPresetName() == "Init" && is (p, "cutoff", 1200.0f) && is (p, "octave", 0.0f)
               && p.getMacroMappings().empty() && is (p, "osc2Wave", 0.0f) && is (p, "osc2On", 1.0f) && std::abs (p.getCustomWave (2)[5] + 0.5f) > 0.1f,
               "Init restores every default (sine, default drawn waves, no mappings)");
        check (presets.loadUserPreset (names[0]) && std::abs (getParam (p, "cutoff") - 333.0f) < 0.01f && is (p, "octave", -2.0f)
               && std::abs (p.getCustomWave (2)[5] + 0.5f) < 1.0e-3f && p.getMacroMappings().size() == 3,
               "loading the user preset brings back parameters, drawn waves and macros");

        // next / previous walk Init -> factory -> user
        presets.initPatch();
        presets.loadAdjacentPreset (1);
        check (presets.getCurrentPresetName() == "Bassist", "next from Init is the first factory preset");
        presets.loadAdjacentPreset (-1);
        presets.loadAdjacentPreset (-1);
        check (presets.getCurrentPresetName() == names[0], "previous from Init wraps to the last user preset");

        // A/B
        presets.loadFactoryPreset (0);                    // A = Bassist
        check (presets.getActiveSlot() == 0, "starts on slot A");
        presets.setActiveSlot (1);                        // B starts as a copy
        check (presets.getActiveSlot() == 1 && presets.getCurrentPresetName() == "Bassist", "B starts as a copy of A");
        presets.loadFactoryPreset (2);                    // B = Deep Sub
        setParam (p, "reverb", 0.5f);
        presets.setActiveSlot (0);
        check (presets.getCurrentPresetName() == "Bassist" && is (p, "filterOn", 1.0f) && is (p, "reverb", 0.0f) && ! presets.isModified(),
               "switching to A recalls A");
        presets.setActiveSlot (1);
        check (presets.getCurrentPresetName() == "Deep Sub" && is (p, "filterOn", 0.0f) && is (p, "reverb", 0.5f) && presets.isModified(),
               "switching to B recalls B, edits included");
        presets.copyActiveSlotToOther();
        presets.setActiveSlot (0);
        check (presets.getCurrentPresetName() == "Deep Sub" && is (p, "reverb", 0.5f), "copy puts the same sound in both slots");

        // saved state: what a DAW project stores
        presets.loadUserPreset (names[0]);                // A = the user preset
        p.setEditorScale (1.25f);
        MemoryBlock saved;
        p.getStateInformation (saved);

        SkweepyProcessor q;
        Player u (q);
        q.getPresetManager().setUserPresetFolder (temp.getChildFile ("Presets"));
        q.setStateInformation (saved.getData(), (int) saved.getSize());
        bool sameParams = true;
        for (auto* param : p.AudioProcessor::getParameters())
            if (auto* ranged = dynamic_cast<RangedAudioParameter*> (param))
                sameParams = sameParams && std::abs (getParam (p, ranged->paramID) - getParam (q, ranged->paramID)) < 1.0e-4f;
        check (sameParams, "a reopened project has every parameter where it was");
        check (sameWave (q.getCustomWave (0), p.getCustomWave (0)) && sameWave (q.getCustomWave (2), p.getCustomWave (2))
               && q.getMacroMappings().size() == p.getMacroMappings().size(),
               "...and its drawn waves and macro mappings");
        check (q.getPresets().getCurrentPresetName() == names[0] && q.getPresets().getActiveSlot() == 0 && std::abs (q.getEditorScale() - 1.25f) < 1.0e-6f,
               "...and its preset name, A/B slot and window size");
        q.getPresets().setActiveSlot (1);
        check (q.getPresets().getCurrentPresetName() == "Deep Sub" && is (q, "reverb", 0.5f), "...including the sound parked in the other A/B slot");
        u.tongue (60, 120);
        u.run (0.4);
        check (u.rmsOfLast (0.2) > 0.02f && u.finite(), "the restored instance plays");

        q.setStateInformation ("garbage", 7);
        check (true, "garbage state data is ignored safely");

        check (presets.deleteUserPreset (names[0]) && presets.getUserPresetNames().isEmpty(), "user presets can be deleted");
    }

    {   // regressions found in review
        SkweepyProcessor p;
        Player t (p);

        // a note-off arriving in an empty audio block must still end the note
        t.tongue (69, 120);
        t.run (0.3);
        {
            AudioBuffer<float> empty (2, 0);
            MidiBuffer offs;
            offs.addEvent (MidiMessage::noteOn (1, 69, (uint8) 0), 0);
            p.processBlock (empty, offs);
        }
        t.cc (2, 0);
        t.run (0.5);
        check (t.rmsOfLast (0.2) < 1.0e-4f, "a note-off in an empty block is not lost");

        // a note-off while the plug-in is bypassed is not lost either
        t.tongue (69, 120);
        t.run (0.3);
        {
            AudioBuffer<float> buffer (2, block);
            MidiBuffer offs;
            offs.addEvent (MidiMessage::noteOn (1, 69, (uint8) 0), 0);
            p.processBlockBypassed (buffer, offs);
        }
        t.cc (2, 0);
        t.run (0.5);
        check (t.rmsOfLast (0.2) < 1.0e-4f, "a note-off while bypassed is not lost");

        // the host stopping playback releases a held note
        p.getKeyboardState().noteOn (1, 60, 0.8f);
        t.run (0.3);
        p.reset();
        p.getKeyboardState().reset();
        t.run (1.0);
        check (t.rmsOfLast (0.2) < 1.0e-4f, "reset() releases the held note");

        // a damaged wave (NaN) cannot put NaN in the audio
        auto broken = p.getCustomWave (1);
        broken[10] = std::numeric_limits<float>::quiet_NaN();
        p.setCustomWave (1, broken);
        setParam (p, "osc2Wave", 4);
        t.tongue (60, 120);
        t.run (0.5);
        check (t.finite() && std::isfinite (p.getCustomWave (1)[10]), "a NaN in a drawn wave is cleaned up");
        t.stop (60);
        t.run (0.2);

        // preset files with characters a new name would not get (renamed, or received from someone)
        auto& presets = p.getPresetManager();
        const auto folder = temp.getChildFile ("Odd presets");
        presets.setUserPresetFolder (folder);
        setParam (p, "cutoff", 500.0f);
        check (presets.saveUserPreset ("Lead 2").wasOk(), "saved \"Lead 2\"");
        setParam (p, "cutoff", 700.0f);
        check (presets.saveUserPreset ("Lead two").wasOk(), "saved \"Lead two\"");
        check (folder.getChildFile ("Lead two.skweepy").moveFileTo (folder.getChildFile ("Lead #2.skweepy")), "renamed a preset file to \"Lead #2\"");
        check (presets.loadUserPreset ("Lead #2") && is (p, "cutoff", 700.0f) && presets.getCurrentPresetName() == "Lead #2",
               "a preset whose file name has a # loads itself, not a look-alike");
        check (presets.deleteUserPreset ("Lead #2") && folder.getChildFile ("Lead 2.skweepy").existsAsFile(),
               "deleting it deletes that file and not \"Lead 2\"");
        check (presets.getUserPresetNames() == StringArray ("Lead 2"), "only \"Lead 2\" is left");
    }

    {   // every factory preset makes sound and stays in range
        bool ok = true;
        const auto& all = skweepy::factoryPresets();
        for (int i = 0; i < (int) all.size(); ++i)
        {
            SkweepyProcessor p;
            Player t (p);
            p.getPresets().loadFactoryPreset (i);
            t.tongue (72, 120);
            t.run (0.8);
            const float level = t.rmsOfLast (0.3), peak = t.out.getMagnitude (0, t.out.getNumSamples());
            std::cout << "      " << String (all[(size_t) i].name).paddedRight (' ', 16) << " rms " << String (level, 3) << "  peak " << String (peak, 3) << std::endl;
            // a held note is judged by its level; a sound that decays by itself (bell, pluck, drum) by its attack
            const bool audible = level > 0.03f || peak > 0.3f;
            if (! audible) std::cout << "      ^ too quiet" << std::endl;
            ok = ok && audible && peak <= 1.0f && t.finite();
        }
        check (ok, "every factory preset sounds at a sensible level without clipping");
    }

    if (argc > 1)   // audio demos
    {
        const File folder (File::getCurrentWorkingDirectory().getChildFile (argv[1]));
        folder.createDirectory();
        const int line[] = { 60, 63, 65, 67, 70, 67, 65, 63, 60, 58, 60 };
        const int count = (int) (sizeof (line) / sizeof (line[0]));
        const auto demo = [&] (int factoryIndex, const String& fileName)
        {
            SkweepyProcessor p;
            Player t (p);
            if (factoryIndex >= 0) p.getPresets().loadFactoryPreset (factoryIndex);
            t.run (0.2);
            playPhrase (t, line, count, 0.32);
            check (t.writeWav (folder.getChildFile (fileName)), "wrote " + folder.getChildFile (fileName).getFullPathName());
        };
        demo (-1, "demo-init-sine.wav");
        demo (0, "demo-bassist.wav");
        demo (4, "demo-skweep-lead.wav");
        demo (9, "demo-random-flange.wav");
        demo (10, "demo-grit-flange.wav");

        // the sampler: a recording given as the second argument, played by the tongue (oscillator 1)
        if (argc > 2)
        {
            const File recording (File::getCurrentWorkingDirectory().getChildFile (argv[2]));
            const auto sampler = [&] (bool loop, float start, float end, const String& fileName)
            {
                SkweepyProcessor p;
                Player t (p);
                String description;
                check (p.loadSample (recording, description).wasOk(), "loaded " + recording.getFileName() + ": " + description);
                setParam (p, "sampleLoop", loop ? 1.0f : 0.0f);
                setParam (p, "sampleStart", start);
                setParam (p, "sampleEnd", end);
                setParam (p, "reverb", 0.2f);
                t.run (0.2);
                playPhrase (t, line, count, 0.45);
                check (t.writeWav (folder.getChildFile (fileName)), "wrote " + folder.getChildFile (fileName).getFullPathName());
            };
            sampler (true, 0.15f, 0.55f, "demo-sampler-loop.wav");
            sampler (false, 0.0f, 0.12f, "demo-sampler-oneshot.wav");
        }

        // a dubstep patch: a growl recording (third argument) on the sampler, a saw and a square sub on oscillators 2 and 3,
        // the ladder driven hard, and the flanger; saved as a user preset next to the demo
        if (argc > 3)
        {
            const File growl (File::getCurrentWorkingDirectory().getChildFile (argv[3]));
            SkweepyProcessor p;
            Player t (p);
            String description;
            check (p.loadSample (growl, description).wasOk(), "loaded " + growl.getFileName());

            const std::pair<const char*, float> patch[] =
            {
                { "osc1Wave", 5 }, { "osc1Level", 1.0f }, { "sampleLoop", 1 }, { "sampleStart", 0 }, { "sampleEnd", 1 }, { "sampleRoot", 41 },
                { "osc2On", 1 }, { "osc2Wave", 2 }, { "osc2Level", 0.3f }, { "osc2Detune", 14 },
                { "osc3On", 1 }, { "osc3Wave", 3 }, { "osc3Level", 0.55f }, { "osc3Semis", -12 }, { "pulseWidth", 0.5f },
                { "octave", -2 },
                { "filterOn", 1 }, { "filterType", 0 }, { "cutoff", 3500 }, { "resonance", 0.3f }, { "drive", 0.85f },
                { "keyTrack", 0.2f }, { "breathCutoff", 0.45f }, { "fltEnvAmount", 0.25f }, { "fltDecay", 180 }, { "fltSustain", 0.6f },
                { "ampAttack", 2 }, { "ampSustain", 1 }, { "ampRelease", 70 },
                { "glideMode", 1 }, { "glide", 45 },
                { "flangerOn", 1 }, { "flangerRate", 0.25f }, { "flangerDepth", 0.65f }, { "flangerFeedback", 0.75f }, { "flangerMix", 0.4f },
                { "reverb", 0.08f }, { "gain", -4.0f },
            };
            for (auto& v : patch)
                setParam (p, v.first, v.second);
            p.addMacroMapping (0, "cutoff");
            p.addMacroMapping (1, "flangerMix");

            t.run (0.2);
            const int riff[] = { 65, 65, 77, 65, 72, 70, 68, 65, 63, 65, 77, 72 };
            playPhrase (t, riff, (int) (sizeof (riff) / sizeof (riff[0])), 0.43);     // eighths and quarters at 140 BPM
            check (t.finite() && t.out.getMagnitude (0, t.out.getNumSamples()) <= 1.0f, "the dubstep patch stays finite and unclipped");
            check (t.writeWav (folder.getChildFile ("demo-dubstep-growl.wav")), "wrote the dubstep demo");
            check (p.getPresets().saveUserPreset ("Skweep Dubstep").wasOk(), "saved the Skweep Dubstep preset");
            const auto saved = p.getPresets().getUserPresetFolder().getChildFile ("Skweep Dubstep.skweepy");
            check (saved.copyFileTo (folder.getChildFile (saved.getFileName())), "copied " + saved.getFileName() + " next to the demo");
        }
    }

    temp.deleteRecursively();
    std::cout << (failures == 0 ? "ALL PASSED" : String (failures) + " FAILED") << std::endl;
    return failures == 0 ? 0 : 1;
}
