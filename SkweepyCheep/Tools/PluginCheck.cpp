// End-to-end checks of the whole plug-in (processor, MIDI, macros, waves from samples, presets, A/B, saved state)
// without a host. Optionally writes audio demos:   skweepy_plugin_check [folder for demo WAVs]
#include "ControllerChecks.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <limits>

#include "FactoryPresets.h"
#include "PluginProcessor.h"
#include "LoudnessCheck.h"
#include "MapCheck.h"
#include "MapUiCheck.h"
#include "ui/Controls.h"
#include "ui/EnvelopePanel.h"
#include "ui/LoudnessPanel.h"
#include "ui/MapPanel.h"
#include "ui/ModWheel.h"
#include "ui/SkweepyEditor.h"
#include "ui/WavetableView.h"
#include "ui/celestial/AngelParts.h"
#include "ui/celestial/AngelTouch.h"
#include "ui/celestial/CelestialControls.h"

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
        if (! scoreFile.existsAsFile()) { std::cerr << "no score file " << scoreFile.getFullPathName() << std::endl;  return 1; }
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
        struct WaveSwitch { double beat; int osc; skweepy::EditorHost::WaveShape shape; };
        std::vector<WaveSwitch> waveSwitches;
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
            else if (cmd == "sample" || cmd == "samplesw")
                { std::cerr << "the sampler was removed (oscillator 1 is now a wavetable synth): " << cmd << std::endl; return 1; }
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
            else if (cmd == "set")
            {
                auto* param = dynamic_cast<RangedAudioParameter*> (p.getParameters().getParameter (t[2]));
                if (param == nullptr) { std::cerr << "unknown parameter " << t[2] << std::endl; return 1; }
                changes.push_back ({ t[1].getDoubleValue(), param, t[3].getFloatValue() });
            }
            else if (cmd == "cc")
                events.push_back ({ t[1].getDoubleValue(), MidiMessage::controllerEvent (1, t[2].getIntValue(), t[3].getIntValue()) });
            else if (cmd == "env" && t.size() >= 4)        // env <oscillator 1-3> <envelope 1-4> <shape as the library stores it>
            {
                skweepy::EnvShape shape;
                if (! SkweepyProcessor::decodeEnvelope (t[3], shape)) { std::cerr << "bad envelope " << t[3] << std::endl; return 1; }
                p.setEnvelope (t[1].getIntValue() - 1, t[2].getIntValue() - 1, shape);
            }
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
        size_t next = 0, nextChange = 0, nextWave = 0;
        std::stable_sort (waveSwitches.begin(), waveSwitches.end(), [] (const WaveSwitch& a, const WaveSwitch& b) { return a.beat < b.beat; });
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
        check (is (p, "osc2Wave", 0.0f) && is (p, "osc2On", 1.0f) && is (p, "osc1On", 0.0f) && is (p, "osc3On", 0.0f)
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
        setParam (p, "osc2On", 0);
        setParam (p, "osc1On", 1);
        for (int n : { 57, 61, 64 }) p.getKeyboardState().noteOn (1, n, 0.8f);
        t.run (0.6);
        check (p.getStatus().voices == 3 && t.partial (220.0) > 0.05f && t.partial (277.18) > 0.05f && t.partial (329.63) > 0.05f,
               "the tongue (the wavetable synth) plays a chord");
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
        check (p.canMapToMacro ("cutoff") && ! p.canMapToMacro ("filterOn") && ! p.canMapToMacro ("osc2Wave") && ! p.canMapToMacro ("macro2"),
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

    {   // the tongue: oscillator 1 is a wavetable synth with up to four voices
        SkweepyProcessor p;
        Player t (p);
        check (getParam (p, "osc1On") < 0.5f && p.getParameters().getParameter ("osc1Table") != nullptr
               && p.getParameters().getParameter ("sampleRoot") == nullptr && p.getParameters().getParameter ("osc2Fm") == nullptr
               && p.getParameters().getParameter ("opARatio") == nullptr,
               "the wavetable synth replaces the sampler; the FM bank is gone (the Growl stays)");
        check (p.getParameters().getParameter ("fmAmount") != nullptr && p.getParameters().getParameter ("fmAmount")->getName (20) == "Growl",
               "the Growl is one knob");
        setParam (p, "osc2On", 0);  setParam (p, "osc1On", 1);  setParam (p, "osc1Table", 0);  setParam (p, "osc1Position", 0);
        t.tongue (57, 120);  t.run (0.6);
        const float sine3rd = t.partial (660.0), sineLevel = t.partial (220.0);
        setParam (p, "osc1Position", 1.0f);  t.run (0.6);
        const float square3rd = t.partial (660.0);
        std::cout << "      Basic Shapes, 3rd harmonic: " << String (sine3rd, 4) << " at the first frame, " << String (square3rd, 4) << " at the last" << std::endl;
        check (sineLevel > 0.05f && square3rd > sine3rd * 5.0f + 0.01f, "Position moves oscillator 1 through its wavetable");
        setParam (p, "osc1Voices", 4);  setParam (p, "osc1Spread", 20);  t.run (1.0);
        check (t.finite() && t.rmsOfLast (0.5) > 0.03f && t.out.getMagnitude (0, t.out.getNumSamples()) <= 1.0f, "four voices, spread, play safely");
        check (roundToInt (getParam (p, "osc1Voices")) == 4, "up to four voices");
    }

    {   // the shape library: save as, load, delete
        SkweepyProcessor p;
        p.setShapeFolder (temp.getChildFile ("Shapes"));
        skweepy::EditorHost::WaveShape shape {};
        for (size_t i = 0; i < shape.size(); ++i) shape[i] = i < shape.size() / 3 ? 0.9f : -0.4f;
        check (p.getShapeNames().isEmpty(), "no shapes to begin with");
        check (p.saveShape ("My Pulse", shape).wasOk() && p.saveShape ("A/B: odd?", shape).wasOk(), "shapes save, even with awkward names");
        const auto names = p.getShapeNames();
        check (names.size() == 2 && names.contains ("My Pulse"), "saved shapes are listed: " + names.joinIntoString (", "));
        skweepy::EditorHost::WaveShape back {};
        check (p.loadShape ("My Pulse", back) && sameWave (shape, back), "a saved shape loads back exactly");
        check (! p.saveShape ("   ", shape).wasOk(), "a shape needs a name");
        check (p.deleteShape ("My Pulse") && ! p.loadShape ("My Pulse", back) && p.getShapeNames().size() == 1, "a shape can be deleted");
        check (! p.deleteShape ("Not There"), "deleting a missing shape says so");
    }

    {   // the grid envelopes: as text, in the library, in a project, from older sounds, and heard
        const auto sameEnvelope = [] (const skweepy::EnvShape& a, const skweepy::EnvShape& b)
        {
            bool same = a.count == b.count && a.sustain == b.sustain && a.loop == b.loop && a.sync == b.sync;
            for (int i = 0; same && i < a.count; ++i)
                same = std::abs (a.time[i] - b.time[i]) < 1.0e-4f && std::abs (a.level[i] - b.level[i]) < 1.0e-3f
                    && std::abs (a.curve[i] - b.curve[i]) < 1.0e-3f;
            return same;
        };
        skweepy::EnvShape stutter;                      // 1/16 gate, synced, looping while held
        stutter.add (0.0f, 1.0f, 0.0f);  stutter.add (0.12f, 1.0f, 0.0f);  stutter.add (0.125f, 0.0f, 0.0f);  stutter.add (0.25f, 0.0f, 0.0f);
        stutter.sustain = 3;  stutter.loop = 0;  stutter.sync = true;
        skweepy::EnvShape curved = skweepy::EnvShape::standard();
        curved.curve[2] = -0.7f;

        skweepy::EnvShape back;
        check (SkweepyProcessor::decodeEnvelope (SkweepyProcessor::encodeEnvelope (stutter), back) && sameEnvelope (stutter, back),
               "an envelope survives being written as text and read back");
        bool safe = true;
        for (const char* junk : { "", "1;0;0;0;", "2;0;0;0;0:0:0", "1;0;9;9;0:0:0,abc", "1;1;1;0;0:nan:0,-5:2:9,1e30:0.5:0" })
        {
            skweepy::EnvShape s = curved;
            const bool read = SkweepyProcessor::decodeEnvelope (junk, s);
            bool sane = s.count > 0 && std::abs (s.time[0]) < 1.0e-9f;
            for (int i = 0; i < s.count; ++i)
                sane = sane && std::isfinite (s.time[i]) && std::isfinite (s.level[i]) && s.level[i] >= 0.0f && s.level[i] <= 1.0f
                       && (i == 0 || s.time[i] >= s.time[i - 1]);
            safe = safe && sane && (read || sameEnvelope (s, curved));
        }
        check (safe, "damaged envelope text is refused or made safe (no NaN, no backwards time)");

        SkweepyProcessor p;
        p.setEnvelopeFolder (temp.getChildFile ("Envelopes"));
        check (p.getEnvelopeNames().isEmpty(), "no saved envelopes to begin with");
        check (p.saveEnvelope ("Stutter 16th", stutter).wasOk() && p.saveEnvelope ("Bend/Down?", curved).wasOk(), "envelopes save, even with awkward names");
        check (p.getEnvelopeNames().size() == 2, "saved envelopes are listed: " + p.getEnvelopeNames().joinIntoString (", "));
        check (p.loadEnvelope ("Stutter 16th", back) && sameEnvelope (stutter, back), "a saved envelope loads back exactly");
        check (! p.saveEnvelope ("  ", stutter).wasOk(), "an envelope needs a name");
        check (p.deleteEnvelope ("Stutter 16th") && ! p.loadEnvelope ("Stutter 16th", back) && p.getEnvelopeNames().size() == 1,
               "an envelope can be deleted");

        // a project keeps all twelve envelopes
        p.setEnvelope (1, 2, stutter);
        p.setEnvelope (2, 3, curved);
        MemoryBlock saved;
        p.getStateInformation (saved);
        SkweepyProcessor q;
        q.setStateInformation (saved.getData(), (int) saved.getSize());
        bool all = true;
        for (int k = 0; k < 3; ++k)
            for (int e = 0; e < 4; ++e)
                all = all && sameEnvelope (q.getEnvelope (k, e), p.getEnvelope (k, e));
        check (all && sameEnvelope (q.getEnvelope (1, 2), stutter), "a reopened project has every oscillator's envelopes");

        // a factory sound written before the grid envelopes: its filter envelope becomes each oscillator's envelope 1
        // (to Cutoff, at its old amount), its Wave Sweep the tongue's envelope 2 (to Position)
        const auto& all76 = skweepy::factoryPresets();
        int withAmount = -1, withSweep = -1;
        for (int i = 0; i < (int) all76.size(); ++i)
            for (const auto& [id, real] : all76[(size_t) i].values)
            {
                if (String (id) == "fltEnvAmount" && real > 0.2f && withAmount < 0) withAmount = i;
                if (String (id) == "osc1Sweep" && std::abs (real) > 0.2f && withSweep < 0) withSweep = i;
            }
        const auto legacy = [&all76] (int preset, const char* id, float def)
        {
            for (const auto& [key, real] : all76[(size_t) preset].values)
                if (String (key) == id) return real;
            return def;
        };
        if (withAmount >= 0)
        {
            p.getPresets().loadFactoryPreset (withAmount);
            const auto env = p.getEnvelope (1, 0);
            const float attack = legacy (withAmount, "fltAttack", 2.0f) * 0.001f, decay = legacy (withAmount, "fltDecay", 250.0f) * 0.001f;
            check (is (p, "osc2Env1Target", 1.0f) && is (p, "osc2Env1Amount", legacy (withAmount, "fltEnvAmount", 0.0f))
                   && is (p, "osc3Env1Amount", legacy (withAmount, "fltEnvAmount", 0.0f))
                   && env.count == 4 && std::abs (env.time[1] - attack) < 1.0e-4f && std::abs (env.time[2] - attack - decay) < 1.0e-4f
                   && std::abs (env.level[2] - legacy (withAmount, "fltSustain", 0.0f)) < 1.0e-3f && env.sustain == 2,
                   String ("an older preset's filter envelope becomes envelope 1 of each oscillator (") + all76[(size_t) withAmount].name + ")");
        }
        else
            check (false, "a factory preset with a filter envelope to convert");
        if (withSweep >= 0)
        {
            p.getPresets().loadFactoryPreset (withSweep);
            check (is (p, "osc1Env2Target", 6.0f) && is (p, "osc1Env2Amount", legacy (withSweep, "osc1Sweep", 0.0f)),
                   String ("an older preset's Wave Sweep becomes the tongue's envelope 2, to Position (") + all76[(size_t) withSweep].name + ")");
        }
        else
            check (false, "a factory preset with Wave Sweep to convert");

        bool factoryOk = ! skweepy::factoryEnvelopes().empty();
        for (const auto& env : skweepy::factoryEnvelopes())
        {
            skweepy::EnvShape s;
            bool named = false;
            for (const auto& preset : all76) named = named || String (preset.name) == env.preset;
            factoryOk = factoryOk && named && SkweepyProcessor::decodeEnvelope (env.shape, s) && env.osc >= 0 && env.osc < 3 && env.env >= 0 && env.env < 4;
        }
        check (factoryOk, "every drawn factory envelope reads and belongs to a preset");

        // heard: a synced 1/16 stutter on the level gates the note in time (120 BPM without a host: 125 ms per 1/16)
        SkweepyProcessor r;
        Player t (r);
        r.getPresets().initPatch();
        r.setEnvelope (1, 0, stutter);
        setParam (r, "osc2Env1Target", 4.0f);
        setParam (r, "osc2Env1Amount", 1.0f);
        setParam (r, "dynamics", 2.0f);              // velocity: the keys play it, no breath needed
        t.run (0.05);
        const int start = t.out.getNumSamples();
        t.on (69, 110);
        t.run (1.0);
        float on = 0.0f, offLevel = 0.0f;
        for (int k = 1; k < 7; ++k)
        {
            const int base = start + roundToInt (k * 0.125 * sr);
            on += t.out.getRMSLevel (0, base + roundToInt (0.01 * sr), roundToInt (0.04 * sr));
            offLevel += t.out.getRMSLevel (0, base + roundToInt (0.075 * sr), roundToInt (0.04 * sr));
        }
        std::printf ("      stutter: %.4f rms in the open sixteenths, %.5f in the closed ones\n", (double) on / 6.0, (double) offLevel / 6.0);
        check (on > 0.02f * 6.0f && offLevel < on * 0.05f, "a synced level envelope stutters in time");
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
        for (const auto* named : { "Stutter Saw", "Table Wobble", "Drop Growl" })
        {
            int index = -1;
            const auto& all = skweepy::factoryPresets();
            for (size_t i = 0; i < all.size(); ++i)
                if (String (all[i].name) == named)
                    index = (int) i;
            check (index >= 0, String ("factory preset ") + named + " exists");
            if (index >= 0)
                demo (index, "demo-" + String (named).toLowerCase().replaceCharacter (' ', '-') + ".wav");
        }

        // the tongue's wavetable with four spread voices, sweeping through the table on each note
        {
            SkweepyProcessor p;
            Player t (p);
            const std::pair<const char*, float> patch[] =
            {
                { "osc1On", 1 }, { "osc1Table", 5 }, { "osc1Position", 0.2f }, { "osc1Env2Target", 6 }, { "osc1Env2Amount", 0.6f }, { "osc1Voices", 4 }, { "osc1Spread", 16 },
                { "osc2On", 0 }, { "reverb", 0.25f },
            };
            for (auto& v : patch)
                setParam (p, v.first, v.second);
            p.setEnvelope (0, 1, skweepy::EnvShape::fromAdsr (120.0f, 900.0f, 0.3f, 150.0f));
            t.run (0.2);
            playPhrase (t, line, count, 0.45);
            check (t.writeWav (folder.getChildFile ("demo-wavetable-choir.wav")), "wrote the wavetable demo");
        }
    }

    // wind controllers and MPE
    skweepy::checks::controllerChecks<SkweepyProcessor> ([] (SkweepyProcessor&) {}, [] (bool ok, const String& what) { check (ok, what); });

    {   // the angels' parts: every drag and tap on them is heard (the same code as the editor's mouse, on the real plug-in)
        namespace angel = skweepy::ui::celestial::angel;
        const char* beingNames[] = { "Tongue", "Ophan", "Seraph" };

        // a full sound: all three oscillators, a short note, then its tail (delay and reverb ring on)
        auto render = [] (const std::function<void (SkweepyProcessor&, skweepy::ui::celestial::AngelTouch&)>& play, int being)
        {
            SkweepyProcessor p;
            Player t (p);
            setParam (p, "osc1On", 1.0f);  setParam (p, "osc1Level", 0.7f);
            setParam (p, "osc2Wave", 2.0f); setParam (p, "osc2Level", 0.7f);
            setParam (p, "osc3On", 1.0f);  setParam (p, "osc3Level", 0.6f);
            skweepy::ui::MacroHub hub (p, p.getParameters());
            skweepy::ui::UiContext context { p, p.getParameters(), hub };
            skweepy::ui::celestial::AngelTouch touch (context, being, 360.0f);
            play (p, touch);
            t.run (0.1);
            p.getKeyboardState().noteOn (1, 57, 0.8f);
            t.run (0.6);
            p.getKeyboardState().noteOff (1, 57, 0.0f);
            t.run (0.7);
            return t.out;
        };

        // how much a change moved the sound: the difference's level against the sound's, in dB
        auto change = [] (const AudioBuffer<float>& a, const AudioBuffer<float>& b)
        {
            double diff = 0.0, level = 1.0e-20;
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < jmin (a.getNumSamples(), b.getNumSamples()); ++i)
                {
                    const double x = a.getSample (ch, i), y = b.getSample (ch, i);
                    diff += (x - y) * (x - y);
                    level += x * x;
                }
            return (float) (10.0 * std::log10 (diff / level + 1.0e-20));
        };

        const auto none = [] (SkweepyProcessor&, skweepy::ui::celestial::AngelTouch&) {};
        check (change (render (none, 0), render (none, 0)) < -100.0f, "the same playing renders the same sound (so a change is the touch's)");

        int heard = 0, total = 0;
        for (int being = 0; being < 3; ++being)
            for (int part = 0; part < angel::numParts (being); ++part)
            {
                const auto& info = angel::part (being, part);
                const String name = String (beingNames[being]) + " " + info.name;
                auto upward = [] (SkweepyProcessor& p, const char* id) { return p.getParameters().getParameter (id)->getValue() < 0.6f ? 0.3f : -0.3f; };

                const auto plain = render (none, being);
                const auto dragged = render ([&] (SkweepyProcessor& p, auto& t) { t.touch (part, upward (p, info.up), 0.0f); }, being);
                const auto tapped = render ([&] (SkweepyProcessor&, auto& t) { t.tap (part); }, being);
                const float upDb = change (plain, dragged), tapDb = change (plain, tapped);
                float acrossDb = -200.0f;
                if (info.across != nullptr)
                {
                    const auto both = render ([&] (SkweepyProcessor& p, auto& t) { t.touch (part, upward (p, info.up), upward (p, info.across)); }, being);
                    acrossDb = change (dragged, both);
                }

                const bool ok = upDb > -30.0f && tapDb > -30.0f && (info.across == nullptr || acrossDb > -30.0f);
                total += 1;
                heard += ok ? 1 : 0;
                check (ok, name + ": heard when dragged up (" + String (upDb, 1) + " dB), sideways (" + String (acrossDb, 1)
                               + " dB) and tapped (" + String (tapDb, 1) + " dB)");
            }
        std::cout << "      " << heard << " of " << total << " parts change the sound" << std::endl;
    }

    temp.deleteRecursively();
    {   // the loudness controls
        SkweepyProcessor p;
        loudcheck::Rig rig { p, p.getParameters(), p.loudness, [&p] { p.getPresets().loadFactoryPreset (1); } };
        loudcheck::checkLoudness (rig, check);
    }
    {   // MAP: controllers and modulators onto any parameter (the Ophan's level is the one listened to)
        mapcheck::Options o;
        o.param = skweepy::oscParam (1, "Level");
        o.cc = 102;                                         // CC 20 can be a breath controller here; 102 to 110 have no use of their own
        o.loadPreset = [] (AudioProcessor& p) { static_cast<SkweepyProcessor&> (p).getPresets().loadFactoryPreset (1); };
        mapcheck::checkMap<SkweepyProcessor> (check, o);
    }
    {   // MAP, Skweepy Cheep's own modulators: the LFO and the vibrato behave for the MAP as they do for the sound
        namespace map = skweepy::map;
        const auto sourceCalled = [] (map::ModMap& m, const char* name)
        {
            for (int i = 0; i < m.numOwnSources(); ++i) if (m.source (i).name == name) return i;
            return -1;
        };
        // what a source did over a stretch of playing
        struct Swing { float lo = 1.0e9f, hi = -1.0e9f; };
        const auto watch = [] (SkweepyProcessor& p, Player& t, int source, double seconds)
        {
            Swing s;
            for (int b = 0; b * block < (int) (seconds * sr); ++b)
            {
                t.run ((double) block / sr);
                const float v = p.modMap.sourceValue (source);
                s.lo = jmin (s.lo, v);  s.hi = jmax (s.hi, v);
            }
            return s;
        };

        {
            SkweepyProcessor p;
            auto& m = p.modMap;
            StringArray names;
            for (int i = 0; i < m.numOwnSources(); ++i) names.add (m.source (i).name);
            std::cout << "      own modulators: " << names.joinIntoString (", ") << std::endl;
            check (static_cast<skweepy::EditorHost&> (p).getModMap() == &m, "the editor reaches the plug-in's MAP through its host");
            check (m.numOwnSources() == 15 && sourceCalled (m, "LFO") == 0 && sourceCalled (m, "Vibrato") == 1 && sourceCalled (m, "Amp Env") == 2
                   && sourceCalled (m, "I Env 1") == 3 && sourceCalled (m, "III Env 4") == 14,
                   "its own modulators: the LFO, the vibrato, the amp envelope and each oscillator's four envelopes");
        }

        // the LFO: switched off it is at rest; mapped, it runs for the MAP while its own knobs stay silent
        const auto lfoRun = [&] (bool mapped, Swing& swing, float& heardMost)
        {
            SkweepyProcessor p;
            Player t (p);
            auto& m = p.modMap;
            setParam (p, "lfoToPitch", 1.0f);              // would be heard at once if the switch did not hold it back
            setParam (p, "lfoRate", 3.0f);
            if (mapped) m.addModRoute (sourceCalled (m, "LFO"), m.indexOf ("delayFeedback"), 0.4f);     // the delay is off: nothing of it is heard
            p.getKeyboardState().noteOn (1, 57, 0.8f);
            swing = Swing();
            heardMost = 0.0f;
            const int fb = m.indexOf ("delayFeedback");
            for (int b = 0; b * block < (int) sr; ++b)
            {
                t.run ((double) block / sr);
                const float v = m.sourceValue (sourceCalled (m, "LFO"));
                swing.lo = jmin (swing.lo, v);  swing.hi = jmax (swing.hi, v);
                heardMost = jmax (heardMost, std::abs (m.heardValue (fb) - getParam (p, "delayFeedback")));
            }
            return t.out;
        };
        Swing offSwing, mappedSwing;
        float offHeard = 0.0f, mappedHeard = 0.0f;
        const auto plain = lfoRun (false, offSwing, offHeard), withRoute = lfoRun (true, mappedSwing, mappedHeard);
        bool same = plain.getNumSamples() == withRoute.getNumSamples();
        for (int ch = 0; same && ch < 2; ++ch)
            for (int i = 0; same && i < plain.getNumSamples(); ++i)
                same = ! (plain.getSample (ch, i) < withRoute.getSample (ch, i) || withRoute.getSample (ch, i) < plain.getSample (ch, i));
        std::cout << "      LFO switched off: " << String (offSwing.lo, 3) << " to " << String (offSwing.hi, 3) << " with no route; mapped, "
                  << String (mappedSwing.lo, 3) << " to " << String (mappedSwing.hi, 3) << ", moving Delay Feedback by up to " << String (mappedHeard, 3) << std::endl;
        check (std::abs (offSwing.lo) < 1.0e-6f && std::abs (offSwing.hi) < 1.0e-6f && offHeard < 1.0e-6f, "the LFO switched off, with no route from it, is at rest");
        check (mappedSwing.lo < -0.9f && mappedSwing.hi > 0.9f && mappedSwing.lo >= -1.0f && mappedSwing.hi <= 1.0f && mappedHeard > 0.1f,
               "mapped, the LFO runs for the MAP with its switch off");
        check (same && plain.getMagnitude (0, plain.getNumSamples()) > 0.05f,
               "and its own knobs stay silent while it is switched off: the note sounds sample for sample as it does with no route");

        {   // the vibrato comes in with the mod wheel, for the MAP as for the pitch
            SkweepyProcessor p;
            Player t (p);
            auto& m = p.modMap;
            const int vib = sourceCalled (m, "Vibrato");
            m.addModRoute (vib, m.indexOf ("delayFeedback"), 0.0f);
            p.getKeyboardState().noteOn (1, 57, 0.8f);
            const auto wheelDown = watch (p, t, vib, 0.5);
            setParam (p, "modWheel", 1.0f);
            t.run (0.3);
            const auto wheelUp = watch (p, t, vib, 0.5);
            std::cout << "      Vibrato: " << String (wheelDown.lo, 3) << " to " << String (wheelDown.hi, 3) << " with the wheel down, "
                      << String (wheelUp.lo, 3) << " to " << String (wheelUp.hi, 3) << " with it up" << std::endl;
            check (std::abs (wheelDown.lo) < 1.0e-3f && std::abs (wheelDown.hi) < 1.0e-3f && wheelUp.lo < -0.9f && wheelUp.hi > 0.9f
                   && wheelUp.lo >= -1.0f && wheelUp.hi <= 1.0f && t.finite(),
                   "the vibrato reaches the MAP as far as the mod wheel has brought it in");
        }
    }
    {   // MAP on the screen: the pill, the panel, picking a control, dragging a modulator onto one
        SkweepyProcessor p;
        std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
        ed->setSize (1240, 1312);                               // full size, whatever screen the machine has (a small one opens it smaller)
        mapcheck::checkMapUi (*ed, p.modMap, check, 102);       // CC 102, as above: CC 20 can be a breath controller here
    }
    {   // MAP and Skweepy Cheep's own controls: the angels' parts, the mod wheel, the wavetable window, the wave gems
        namespace map = skweepy::map;
        namespace sui = skweepy::ui;
        namespace angel = skweepy::ui::celestial::angel;
        using mapcheck::screen::collect;
        using mapcheck::screen::mouse;
        std::cout << "---- mapping, Skweepy Cheep's own controls" << std::endl;
        const auto say = [] (const String& text) { std::cout << "      " << text << std::endl; };

        SkweepyProcessor p;
        Player player (p);
        std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
        ed->setSize (1240, 1312);                               // full size: in a window opened smaller the MAP card covers the middle controls
        auto& m = p.modMap;
        auto* button = sui::MapButton::findIn (*ed);
        check (button != nullptr, "the editor has a MAP pill");
        if (button != nullptr)
        {
            button->open();
            auto* panel = button->getPanel();
            auto* host = panel->getParentComponent();
            const int lfoA = m.numOwnSources();
            mapcheck::screen::Witness witness;
            for (auto* q : static_cast<AudioProcessor&> (p).getParameters()) q->addListener (&witness);
            const auto idOf = [] (Component& c) { return c.getProperties()[sui::mapParamProperty].toString(); };

            // a point of a control that is the control's own: its middle, or (a shape that is not there in the middle) the nearest to it
            const auto pointOn = [] (Component& c)
            {
                const auto mid = c.getLocalBounds().getCentre();
                if (c.hitTest (mid.x, mid.y)) return mid;
                auto best = mid;
                int nearest = std::numeric_limits<int>::max();
                for (int y = 1; y < c.getHeight(); y += 2)
                    for (int x = 1; x < c.getWidth(); x += 2)
                        if (const int d = (x - mid.x) * (x - mid.x) + (y - mid.y) * (y - mid.y); d < nearest && c.hitTest (x, y))
                            { nearest = d;  best = { x, y }; }
                return best;
            };
            // that point in the panel's host, with the card moved out of the way if it lies over it (as the player would)
            const auto spotFor = [&] (Component& c, Point<int> local)
            {
                const auto at = host->getLocalPoint (&c, local);
                if (panel->getBounds().contains (at))
                    panel->moveTo ({ at.x > host->getWidth() / 2 ? 4 : host->getWidth(), at.y > host->getHeight() / 2 ? 4 : host->getHeight() });
                return at;
            };
            // a modulator let go on a control: the parameter of the route it made (-1: none), with the route taken out again
            const auto dropOn = [&] (Component& c, Point<int> local)
            {
                const auto at = spotFor (c, local);
                if (panel->controlAt (at) != &c) return -1;
                const int r = panel->dropAt (lfoA, at);
                if (r < 0) return -1;
                const auto v = m.route (r);
                m.removeRoute (r);
                return v.kind == map::mod && v.source == lfoA ? v.param : -1;
            };
            const auto value = [&m] (const String& paramId) { return m.param (m.indexOf (paramId))->getValue(); };
            const auto same = [] (float a, float b) { return ! (a < b || b < a); };

            {   // every control that names its parameter names a real one
                std::vector<Component*> all;
                collect (*ed, all, panel);
                int named = 0, noParameter = 0;
                StringArray wrong;
                for (auto* c : all)
                    if (c->getProperties().contains (sui::mapParamProperty))
                    {
                        if (idOf (*c).isEmpty())            ++noParameter;
                        else if (m.indexOf (idOf (*c)) >= 0) ++named;
                        else                                wrong.add (idOf (*c));
                    }
                say (String (named) + " controls name their parameter; " + String (noParameter) + " say they are no parameter's"
                     + (wrong.isEmpty() ? String() : "; not parameters: " + wrong.joinIntoString (" ")));
                check (wrong.isEmpty() && named >= 18 && noParameter >= 5,
                       "every control that names its parameter (setMapParam) names a real one: 14 parts of the angels, 2 rows of wave gems, "
                       "the wavetable window and the mod wheel; the SOUND button and the envelope choosers say they have none");
            }

            {   // the angels: each part is a control of its own, for the part's up-and-down parameter
                std::vector<sui::celestial::AngelTouch*> touches;
                collect (*ed, touches, panel);
                check (touches.size() == 3, "the three beings are on the screen");
                int parts = 0, named = 0, dropped = 0, picked = 0, quiet = 0;
                StringArray trouble, routes;
                for (int b = 0; b < (int) touches.size() && b < 3; ++b)
                {
                    auto& touch = *touches[(size_t) b];
                    for (int k = 0; k < jmin (angel::numParts (b), touch.getNumChildComponents()); ++k)
                    {
                        auto& spot = *touch.getChildComponent (k);
                        const auto& info = angel::part (b, k);
                        const int want = m.indexOf (info.up);
                        const auto local = pointOn (spot);
                        ++parts;
                        const bool itsOwn = touch.partAt (touch.getLocalPoint (&spot, local).toFloat()) == k && idOf (spot) == info.up && want >= 0;
                        named += itsOwn ? 1 : 0;

                        witness.reset();
                        const int got = dropOn (spot, local);
                        const bool dropOk = got == want && witness.changed.empty() && witness.begins == 0;
                        dropped += dropOk ? 1 : 0;
                        routes.add (String (info.name) + " -> " + m.paramName (got));

                        // a press and release with the panel open: the part's parameter is picked, and nothing is played
                        witness.reset();
                        spot.mouseDown (mouse (spot, local.toFloat(), local.toFloat(), false));
                        panel->tick();
                        const bool pickOk = panel->pickedParam() == want && witness.begins == 1;
                        spot.mouseUp (mouse (spot, local.toFloat(), local.toFloat(), false));
                        panel->tick();
                        const bool quietOk = witness.changed.empty() && witness.begins == witness.ends;
                        picked += pickOk ? 1 : 0;
                        quiet += quietOk ? 1 : 0;
                        if (! (itsOwn && dropOk && pickOk && quietOk))
                            trouble.add (String (info.name) + (itsOwn ? "" : " (not found)") + (dropOk ? "" : " (drop)") + (pickOk ? "" : " (pick)") + (quietOk ? "" : " (played)"));
                    }
                }
                say ("dropped LFO A on: " + routes.joinIntoString ("; "));
                if (! trouble.isEmpty()) say ("^ " + trouble.joinIntoString (", "));
                check (parts == 14 && named == parts, "each of the " + String (parts) + " parts of the beings names its up-and-down parameter, where the part is drawn");
                check (dropped == parts, "a modulator dropped on a part makes a route to that parameter, and nothing is moved to find it (" + String (dropped) + " of " + String (parts) + ")");
                check (picked == parts && quiet == parts,
                       "with the panel open a press on a part picks that parameter and plays nothing: no tap, nothing switched on ("
                           + String (picked) + " picked, " + String (quiet) + " left alone, of " + String (parts) + ")");
            }

            {   // the mod wheel: a hand-drawn wheel
                std::vector<sui::ModWheel*> wheels;
                collect (*ed, wheels, panel);
                check (wheels.size() == 1, "the mod wheel is on the screen");
                if (! wheels.empty())
                {
                    auto& w = *wheels[0];
                    const int want = m.indexOf ("modWheel");
                    const auto local = pointOn (w);
                    witness.reset();
                    const int got = dropOn (w, local);
                    const bool dropOk = got == want && want >= 0 && witness.changed.empty() && witness.begins == 0;
                    const float before = value ("modWheel");
                    w.mouseDown (mouse (w, local.toFloat(), local.toFloat(), false));
                    panel->tick();
                    const bool picked = panel->pickedParam() == want && m.isHeld (want);
                    w.mouseDrag (mouse (w, local.toFloat().translated (0.0f, -30.0f), local.toFloat(), true));
                    const bool moved = ! same (value ("modWheel"), before);
                    w.mouseUp (mouse (w, local.toFloat().translated (0.0f, -30.0f), local.toFloat(), true));
                    panel->tick();
                    check (dropOk, "a modulator dropped on the mod wheel makes a route to Mod Wheel");
                    check (picked && moved && same (value ("modWheel"), before),
                           "taking hold of the mod wheel picks it; dragged and let go, it is back where it was (" + String (value ("modWheel"), 4) + ")");
                }
            }

            {   // the wavetable window: dragging in it moves Position
                std::vector<sui::WavetableView*> tables;
                collect (*ed, tables, panel);
                check (tables.size() == 1, "the wavetable window is on the screen");
                if (! tables.empty())
                {
                    auto& w = *tables[0];
                    const int want = m.indexOf ("osc1Position");
                    const auto local = pointOn (w);
                    witness.reset();
                    const int got = dropOn (w, local);
                    const bool dropOk = got == want && want >= 0 && witness.changed.empty() && witness.begins == 0;
                    const int onMenu = dropOn (w.getTableMenu(), pointOn (w.getTableMenu()));
                    const auto tool = spotFor (w.getShapeTool(), pointOn (w.getShapeTool()));
                    const bool toolLeftOut = panel->controlAt (tool) == nullptr;
                    const float before = value ("osc1Position");
                    w.mouseDown (mouse (w, local.toFloat(), local.toFloat(), false));
                    panel->tick();
                    const bool picked = panel->pickedParam() == want && m.isHeld (want);
                    w.mouseDrag (mouse (w, local.toFloat().translated (0.0f, -40.0f), local.toFloat(), true));
                    const bool moved = ! same (value ("osc1Position"), before);
                    w.mouseUp (mouse (w, local.toFloat().translated (0.0f, -40.0f), local.toFloat(), true));
                    panel->tick();
                    check (dropOk && onMenu == m.indexOf ("osc1Table") && toolLeftOut,
                           "a modulator dropped in the wavetable window makes a route to Position; on its table menu, to the table; its library button takes none");
                    check (picked && moved && same (value ("osc1Position"), before),
                           "a drag in the window picks Position, and Position is back where it was once it is let go (" + String (value ("osc1Position"), 4) + ")");
                }
            }

            {   // the wave gems of the two angels
                std::vector<sui::celestial::WaveGems*> gems;
                collect (*ed, gems, panel);
                check (gems.size() == 2, "the two rows of wave gems are on the screen");
                int dropped = 0, pickedLit = 0, pickedOther = 0, putBack = 0;
                for (size_t i = 0; i < gems.size(); ++i)
                {
                    auto& row = *gems[i];
                    const String paramId = skweepy::oscParam ((int) i + 1, "Wave");
                    const int want = m.indexOf (paramId);
                    witness.reset();
                    const int got = dropOn (row, pointOn (row));
                    dropped += got == want && want >= 0 && witness.changed.empty() && witness.begins == 0 ? 1 : 0;

                    Button* lit = nullptr;
                    Button* other = nullptr;
                    for (auto* c : row.getChildren())
                        if (auto* gem = dynamic_cast<Button*> (c))
                        {
                            if (gem->getToggleState()) lit = gem;
                            else if (other == nullptr) other = gem;
                        }
                    if (lit == nullptr || other == nullptr) continue;

                    witness.reset();
                    lit->onClick();                                             // the gem already lit: nothing changes, but it is a touch
                    panel->tick();
                    pickedLit += panel->pickedParam() == want && witness.changed.empty() && witness.begins == 1 && witness.ends == 1 ? 1 : 0;
                    panel->clearButton().onClick();                             // nothing picked again

                    const float before = value (paramId);
                    other->onClick();
                    const bool changed = ! same (value (paramId), before);
                    panel->tick();
                    pickedOther += changed && panel->pickedParam() == want ? 1 : 0;
                    panel->tick();
                    putBack += same (value (paramId), before) && lit->getToggleState() && ! other->getToggleState() ? 1 : 0;
                }
                check (dropped == 2, "a modulator dropped on a row of wave gems makes a route to that oscillator's Wave");
                check (pickedLit == 2 && pickedOther == 2 && putBack == 2,
                       "a click on a gem picks the Wave (the lit gem too, which changes nothing), and the wave is put back");
            }
            panel->clearButton().onClick();
            panel->tick();

            {   // how many parameters a drop can reach: every page and every envelope looked at in turn
                std::vector<bool> reached ((size_t) m.numParams(), false);
                std::vector<float> before;
                for (int i = 0; i < m.numParams(); ++i) before.push_back (m.param (i)->getValue());
                int controls = 0;
                const auto count = [&]
                {
                    int found = 0;
                    for (const auto r : reached) found += r ? 1 : 0;
                    return found;
                };
                const auto sweep = [&]
                {
                    std::vector<Component*> all;
                    collect (*ed, all, panel);
                    for (auto* c : all)
                    {
                        auto* toggle = dynamic_cast<Button*> (c);
                        const bool usual = dynamic_cast<Slider*> (c) != nullptr || dynamic_cast<ComboBox*> (c) != nullptr
                                           || (toggle != nullptr && toggle->getClickingTogglesState() && toggle->getRadioGroupId() == 0);
                        const bool names = c->getProperties().contains (sui::mapParamProperty);
                        if (! (usual || names) || (names && idOf (*c).isEmpty()) || c->getWidth() < 2 || c->getHeight() < 2) continue;
                        const int got = dropOn (*c, pointOn (*c));
                        if (got < 0) continue;
                        ++controls;
                        reached[(size_t) got] = true;
                    }
                };

                std::vector<sui::EnvelopePanel*> envelopes;
                collect (*ed, envelopes, panel);
                for (int e = 0; e < skweepy::numEnvelopes; ++e)                 // each oscillator's four envelopes: one is shown at a time
                {
                    for (auto* panelOfEnvelopes : envelopes) panelOfEnvelopes->select (e);
                    sweep();
                }
                for (auto* panelOfEnvelopes : envelopes) panelOfEnvelopes->select (0);
                const int onFace = count();
                if (auto* se = dynamic_cast<skweepy::SkweepyEditor*> (ed.get())) se->previewOpenSoundPage();
                sweep();
                const int withSoundPage = count();
                sui::LoudnessButton::openAllIn (*ed);
                sweep();
                const int total = count();

                StringArray none;
                for (int i = 0; i < m.numParams(); ++i)
                    if (! reached[(size_t) i]) none.add (m.paramId (i));
                int movedBy = 0;
                for (int i = 0; i < m.numParams(); ++i)
                    movedBy += std::abs (m.param (i)->getValue() - before[(size_t) i]) > 1.0e-6f ? 1 : 0;
                say (String (total) + " of " + String (m.numParams()) + " parameters have a control a drop reaches: " + String (onFace) + " on the face, "
                     + String (withSoundPage - onFace) + " more on the sound page, " + String (total - withSoundPage) + " more in the loudness panel ("
                     + String (controls) + " drops made)");
                say (none.isEmpty() ? String ("none is left without one") : "without one: " + none.joinIntoString (" "));
                check (total == m.numParams(), "every parameter has a control that a dropped modulator reaches (" + String (total) + " of " + String (m.numParams()) + ")");
                check (movedBy == 0 && m.numRoutes() == 0, "and all those drops leave every parameter where it was, and no route behind");
            }

            // with the panel closed the controls are just controls again: a part is played, a lit gem is not a touch
            button->close();
            {
                std::vector<sui::celestial::AngelTouch*> touches;
                std::vector<sui::celestial::WaveGems*> gems;
                collect (*ed, touches, nullptr);
                collect (*ed, gems, nullptr);
                bool played = false, dragged = false, tipped = false, noTouch = false;
                if (touches.size() == 3 && touches[1]->getNumChildComponents() > 0 && touches[2]->getNumChildComponents() > 1)
                {
                    auto& spot = *touches[1]->getChildComponent (0);            // the Ophan's eyes: a tap steps the mod wheel
                    const auto local = pointOn (spot).toFloat();
                    const float before = value ("modWheel");
                    spot.mouseMove (mouse (spot, local, local, false));
                    if (auto* tip = dynamic_cast<TooltipClient*> (&spot))       // the part's own tooltip, as before it was a control of its own
                        tipped = tip->getTooltip().startsWith (String (angel::part (1, 0).name) + ":");
                    spot.mouseDown (mouse (spot, local, local, false));
                    spot.mouseUp (mouse (spot, local, local, false));
                    played = ! same (value ("modWheel"), before);

                    auto& wings = *touches[2]->getChildComponent (1);           // the Seraph's upper wings: a drag up brings in the reverb
                    const auto at = pointOn (wings).toFloat();
                    const float reverbBefore = value ("reverb");
                    wings.mouseDown (mouse (wings, at, at, false));
                    wings.mouseDrag (mouse (wings, at.translated (0.0f, -60.0f), at, true));
                    wings.mouseUp (mouse (wings, at.translated (0.0f, -60.0f), at, true));
                    dragged = value ("reverb") > reverbBefore + 0.2f && witness.begins == witness.ends;
                }
                if (! gems.empty())
                    for (auto* c : gems[0]->getChildren())
                        if (auto* gem = dynamic_cast<Button*> (c); gem != nullptr && gem->getToggleState())
                        {
                            witness.reset();
                            gem->onClick();
                            noTouch = witness.begins == 0 && witness.changed.empty();
                        }
                check (played && dragged && tipped && ! m.isPicking(), "with the panel closed the parts are played as before: a tap steps, a drag moves, the tooltip is the part's");
                check (noTouch, "and a click on the gem already lit does nothing");
            }
            for (auto* q : static_cast<AudioProcessor&> (p).getParameters()) q->removeListener (&witness);
        }
    }
    std::cout << (failures == 0 ? "ALL PASSED" : String (failures) + " FAILED") << std::endl;
    return failures == 0 ? 0 : 1;
}
