// Runs Songbird (voice to MIDI) headlessly against made-up voices, horns and beatbox sounds whose notes are known.
//   skweepy_songbird_check                                         the checks
//   skweepy_songbird_check --png out.png [preset] [scale] [page]   render the editor while it listens to a short tune
//       SKWEEPY_SHOT_MAP=1 opens the MAP panel with two routes; =drag:x,y holds LFO A over that point of the editor (at scale 1),
//       =drop:x,y lets it go there
//   skweepy_songbird_check --render in.wav out.mid [preset name] [out.wav] [id=value ...]   (the live tracker, as in a host)
//   skweepy_songbird_check --file in.m4a out.mid [bpm] [grid beats] [id=value ...]          (a recording turned into MIDI, as Open Recording does)
//                                                                  turn a recording into a MIDI file (and the built-in sound)
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>

#include <chrono>
#include <iostream>
#include <map>
#include <random>

#include "song/SongProcessor.h"
#include "song/SongFile.h"
#include "LoudnessCheck.h"
#include "MapCheck.h"
#include "MapUiCheck.h"
#include "ui/LoudnessPanel.h"
#include "song/ui/SongEditor.h"

using namespace juce;
using namespace skweepy::song;

namespace
{
    int failures = 0;
    void check (bool ok, const String& what) { std::cout << (ok ? "ok:   " : "FAIL: ") << what << std::endl; if (! ok) ++failures; }
    constexpr double sr = 48000.0;
    constexpr int block = 256;

    struct Msg { double t; MidiMessage m; };

    // ---- made-up sounds ---------------------------------------------------------------------------------------------------------
    // Gaussian noise that is the same on every platform: std::mt19937 is, but std::normal_distribution is not (libstdc++, libc++ and
    // MSVC each draw differently), which once made the beatbox checks pass on Linux and fail on macOS and Windows.
    struct Gauss
    {
        float operator() (std::mt19937& r) const
        {
            const double u1 = ((double) r() + 1.0) / 4294967297.0, u2 = (double) r() / 4294967296.0;
            return (float) (std::sqrt (-2.0 * std::log (u1)) * std::cos (2.0 * MathConstants<double>::pi * u2));
        }
    };
    // SONGBIRD_SEED shifts every random take, to try the recognition on many different takes of the same sounds
    inline int seedShift() { static const int k = [] { const char* e = std::getenv ("SONGBIRD_SEED");  return e != nullptr ? std::atoi (e) : 0; }();  return k; }
    // a sung vowel: band-limited pulses through three formant resonances, vibrato after a moment, a little breath
    struct Singer
    {
        double ph = 0.0;
        std::mt19937 rng { (unsigned) (7 + seedShift()) };
        float f1 = 700.0f, f2 = 1200.0f, f3 = 2600.0f;     // "ah"
        float bright = 1.0f;                                // the harmonics' slope (1 = 1/n)
        float vibrato = 0.3f, breath = 0.02f, level = 0.25f;

        void vowel (char v)
        {
            if (v == 'a') { f1 = 700;  f2 = 1200;  f3 = 2600; }
            if (v == 'u') { f1 = 320;  f2 = 800;   f3 = 2400; }
            if (v == 'i') { f1 = 280;  f2 = 2300;  f3 = 3000; }
        }
        float formant (float hz) const
        {
            auto peak = [] (float x, float c, float bw) { const float d = (x - c) / bw;  return 1.0f / (1.0f + d * d); };
            return 0.15f + peak (hz, f1, 120.0f) + 0.8f * peak (hz, f2, 160.0f) + 0.5f * peak (hz, f3, 220.0f);
        }
        // note: a fractional MIDI note (or a glide: from -> to); gap: silence after
        // fadeIn / fadeOut: off to join one call smoothly onto the next
        void sing (std::vector<float>& out, float note, double seconds, double gap = 0.12, float to = -1.0f, bool fadeIn = true, bool fadeOut = true)
        {
            const int n = (int) (seconds * sr);
            const Gauss nd;
            for (int i = 0; i < n; ++i)
            {
                const float t = (float) i / (float) sr;
                const float base = to < 0.0f ? note : note + (to - note) * (float) i / (float) n;
                const float m = base + vibrato * std::sin (2.0f * 3.14159f * 5.5f * t) * jmin (1.0f, t / 0.35f);
                const float hz = 440.0f * std::exp2 ((m - 69.0f) / 12.0f);
                ph += hz / sr;  if (ph >= 1.0) ph -= 1.0;
                float s = 0.0f;
                for (int h = 1; h * hz < sr * 0.45 && h < 60; ++h) s += formant (h * hz) * std::sin ((float) (2.0 * MathConstants<double>::pi * h * ph)) / std::pow ((float) h, bright);
                const float env = (fadeIn ? jmin (1.0f, t / 0.02f) : 1.0f) * (fadeOut ? jmin (1.0f, ((float) seconds - t) / 0.03f) : 1.0f);
                out.push_back ((level * s * 0.5f + breath * nd (rng)) * env);
            }
            out.resize (out.size() + (size_t) (gap * sr), 0.0f);
        }
    };

    // beatbox: "b" (a lip thump), "pf" (a snare-like burst), "ts" (a hat), and a tongue click
    void beatbox (std::vector<float>& out, char kind, float level = 0.5f, int seed = 1)
    {
        std::mt19937 rng ((unsigned) (seed + 1000 * seedShift()));
        const Gauss nd;
        skweepy::song::dsp::Biquad a, b;
        if (kind == 'k') { a.highpass (900.0f, 0.7f, (float) sr);  b.lowpass (4500.0f, 0.7f, (float) sr); }
        if (kind == 'h') { a.highpass (6000.0f, 0.7f, (float) sr);  b.highpass (5000.0f, 0.7f, (float) sr); }
        if (kind == 'b') { a.lowpass (400.0f, 0.7f, (float) sr); }
        double ph = 0.0;
        const int n = (int) (0.18 * sr);
        for (int i = 0; i < n; ++i)
        {
            const float t = (float) i / (float) sr;
            float x = 0.0f;
            if (kind == 'b') { ph += (55.0f + 80.0f * std::exp (-t / 0.025f)) / sr;  x = std::sin ((float) (2.0 * MathConstants<double>::pi * ph)) * std::exp (-t / 0.09f) + 0.15f * a.run (nd (rng)) * std::exp (-t / 0.008f); }
            if (kind == 'k') x = 1.2f * b.run (a.run (nd (rng))) * std::exp (-t / 0.05f);
            if (kind == 'h') x = 1.2f * b.run (a.run (nd (rng))) * std::exp (-t / 0.03f);
            if (kind == 'c') x = std::sin (2.0f * 3.14159f * 2600.0f * t) * std::exp (-t / 0.006f) + 0.03f * nd (rng) * std::exp (-t / 0.003f);
            out.push_back (level * jmin (1.0f, t / 0.0015f) * x);
        }
    }
    void silence (std::vector<float>& out, double seconds)   { out.resize (out.size() + (size_t) (seconds * sr), 0.0f); }

    // ---- playing it --------------------------------------------------------------------------------------------------------------
    struct Result { std::vector<Msg> midi;  AudioBuffer<float> audio; };

    Result run (SongProcessor& p, const std::vector<float>& in, bool prepare = true)
    {
        if (prepare) p.prepareToPlay (sr, block);
        Result r;
        r.audio.setSize (2, (int) in.size());
        AudioBuffer<float> buf (2, block);
        MidiBuffer midi;
        for (size_t at = 0; at < in.size(); at += block)
        {
            const int n = (int) jmin ((size_t) block, in.size() - at);
            buf.setSize (2, n, false, false, true);
            for (int ch = 0; ch < 2; ++ch) for (int i = 0; i < n; ++i) buf.setSample (ch, i, in[at + (size_t) i]);
            p.processBlock (buf, midi);
            for (const auto meta : midi) r.midi.push_back ({ (double) (at + (size_t) meta.samplePosition) / sr, meta.getMessage() });
            for (int ch = 0; ch < 2; ++ch) r.audio.copyFrom (ch, (int) at, buf, ch, 0, n);
            p.runTimerForTests();
        }
        return r;
    }
    void set (SongProcessor& p, const String& id, float v)   { if (auto* q = p.apvts.getParameter (id)) q->setValueNotifyingHost (q->convertTo0to1 (v)); }

    std::vector<int> notesOn (const Result& r, int channel = 1)
    {
        std::vector<int> v;
        for (const auto& m : r.midi) if (m.m.isNoteOn() && m.m.getChannel() == channel) v.push_back (m.m.getNoteNumber());
        return v;
    }
    // notes started at the same moment (a chord), as lists
    std::vector<std::vector<int>> chordsOn (const Result& r)
    {
        std::vector<std::vector<int>> v;
        double last = -1.0;
        for (const auto& m : r.midi)
            if (m.m.isNoteOn() && m.m.getChannel() == 1)
            {
                if (std::abs (m.t - last) > 1.0e-6 || v.empty()) v.push_back ({});
                v.back().push_back (m.m.getNoteNumber());
                last = m.t;
            }
        for (auto& c : v) std::sort (c.begin(), c.end());
        return v;
    }
    bool allReleased (const Result& r)
    {
        std::map<std::pair<int, int>, int> on;
        for (const auto& m : r.midi)
        {
            if (m.m.isNoteOn()) ++on[{ m.m.getChannel(), m.m.getNoteNumber() }];
            else if (m.m.isNoteOff()) --on[{ m.m.getChannel(), m.m.getNoteNumber() }];
        }
        for (const auto& [k, v] : on) if (v != 0) return false;
        return true;
    }
    String list (const std::vector<int>& v)   { StringArray s;  for (int x : v) s.add (String (x));  return s.joinIntoString (" "); }
    String lists (const std::vector<std::vector<int>>& v)   { StringArray s;  for (auto& c : v) s.add ("{" + list (c) + "}");  return s.joinIntoString (" "); }
    float peak (const AudioBuffer<float>& b)  { return b.getMagnitude (0, 0, b.getNumSamples()); }

    // ---- MAP on the screen: what a control says about itself ---------------------------------------------------------------------
    bool namesParam (const Component& c)                   { return c.getProperties().contains (skweepy::ui::mapParamProperty); }
    String namedParam (const Component& c)                 { return c.getProperties()[skweepy::ui::mapParamProperty].toString(); }
    // on the screen now: it and everything it sits in is visible (a page that is not shown is not)
    bool showing (const Component& c, const Component& top)
    {
        for (auto* q = &c; q != nullptr && q != &top; q = q->getParentComponent()) if (! q->isVisible()) return false;
        return ! c.getBounds().isEmpty();
    }
    bool isUsual (Component& c)                            // a slider, a menu or a switch
    {
        auto* b = dynamic_cast<Button*> (&c);
        return dynamic_cast<Slider*> (&c) != nullptr || dynamic_cast<ComboBox*> (&c) != nullptr || (b != nullptr && b->getClickingTogglesState() && b->getRadioGroupId() == 0);
    }
    // the spot laid over a switch, a menu or the row of modes: its child that names the same parameter
    Component* spotOver (Component& control)
    {
        for (auto* c : control.getChildren()) if (namesParam (*c) && namedParam (*c) == namedParam (control)) return c;
        return nullptr;
    }

    // ---- the command-line jobs -----------------------------------------------------------------------------------------------------
    int renderPng (const File& out, int preset, float scale, int page)
    {
        SongProcessor p;
        if (preset >= 0) p.loadFactoryPreset (preset);
        std::vector<float> in;
        Singer s;
        for (float n : { 57.0f, 60.0f, 64.0f, 62.0f, 60.0f, 59.0f, 60.0f, 64.0f, 67.0f }) s.sing (in, n, 0.35, 0.05);
        s.sing (in, 69.0f, 0.6, 0.0);
        run (p, in);
        SongEditor ed (p);
        ed.showPage (page);
        ed.setSize (roundToInt (SongEditor::baseWidth * scale), roundToInt (SongEditor::baseHeight * scale));
        ed.refreshForTests();
        if (std::getenv ("SKWEEPY_SHOT_LUFS") != nullptr) skweepy::ui::LoudnessButton::openAllIn (ed);
        if (std::getenv ("SKWEEPY_SHOT_MAP") != nullptr)                         // the MAP panel, with two routes in its list
        {
            auto& m = p.modMap;
            m.addModRoute (m.numOwnSources(), m.indexOf ("transpose"), 0.35f);
            m.addModRoute (m.numOwnSources() + 1, m.indexOf ("sound_db"), -0.2f);
            skweepy::ui::MapButton::openAllIn (ed);
            // SKWEEPY_SHOT_MAP=drag:x,y: LFO A held over that point of the editor (at scale 1); =drop:x,y: let go there
            const String how (std::getenv ("SKWEEPY_SHOT_MAP"));
            const auto at = StringArray::fromTokens (how.fromFirstOccurrenceOf (":", false, false), ",", "");
            if (auto* b = skweepy::ui::MapButton::findIn (ed))
                if (auto* panel = b->getPanel(); panel != nullptr && at.size() == 2)
                {
                    const Point<int> where (at[0].getIntValue(), at[1].getIntValue());
                    if (how.startsWith ("drag")) panel->dragTo (m.numOwnSources(), where);
                    if (how.startsWith ("drop")) panel->dropAt (m.numOwnSources(), where);
                }
        }
        if (const char* rec = std::getenv ("SKWEEPY_SHOT_RECORDING"))   // show a recording opened on the page, as Open Recording does
            ed.openRecordingForTests (File::getCurrentWorkingDirectory().getChildFile (rec), {}, 1);
        const auto img = ed.createComponentSnapshot (ed.getLocalBounds(), true, 1.0f);
        out.deleteFile();
        FileOutputStream os (out);
        PNGImageFormat png;
        if (! png.writeImageToStream (img, os)) return 1;
        std::cout << "wrote " << out.getFullPathName() << " (" << img.getWidth() << "x" << img.getHeight() << ")" << std::endl;
        return 0;
    }

    int renderFile (const File& in, const File& midOut, const String& presetName, const File& wavOut, const StringArray& sets = {})
    {
        AudioFormatManager fm;
        fm.registerBasicFormats();
        std::unique_ptr<AudioFormatReader> reader (fm.createReaderFor (in));
        if (reader == nullptr) { std::cerr << "cannot read " << in.getFullPathName() << std::endl;  return 1; }
        AudioBuffer<float> file ((int) reader->numChannels, (int) reader->lengthInSamples);
        reader->read (&file, 0, (int) reader->lengthInSamples, 0, true, true);
        SongProcessor p;
        if (presetName.isNotEmpty())
        {
            const auto& f = p.getFactoryPresets();
            for (int i = 0; i < (int) f.size(); ++i) if (f[(size_t) i].name == presetName) p.loadFactoryPreset (i);
        }
        for (const auto& kv : sets)                       // id=value, in the units the parameter shows (a choice by its index)
            if (auto* prm = p.apvts.getParameter (kv.upToFirstOccurrenceOf ("=", false, false)))
                prm->setValueNotifyingHost (prm->convertTo0to1 (kv.fromFirstOccurrenceOf ("=", false, false).getFloatValue()));
            else { std::cerr << "no parameter " << kv << std::endl;  return 1; }
        // the processor runs at the file's own rate
        const double rate = reader->sampleRate;
        p.prepareToPlay (rate, block);
        std::vector<float> mono ((size_t) file.getNumSamples());
        for (int i = 0; i < file.getNumSamples(); ++i)
        {
            float x = 0.0f;
            for (int ch = 0; ch < file.getNumChannels(); ++ch) x += file.getSample (ch, i);
            mono[(size_t) i] = x / (float) file.getNumChannels();
        }
        MidiMessageSequence seq;
        AudioBuffer<float> outAudio (2, (int) mono.size());
        AudioBuffer<float> buf (2, block);
        MidiBuffer midi;
        for (size_t at = 0; at < mono.size(); at += block)
        {
            const int n = (int) jmin ((size_t) block, mono.size() - at);
            buf.setSize (2, n, false, false, true);
            for (int ch = 0; ch < 2; ++ch) for (int i = 0; i < n; ++i) buf.setSample (ch, i, mono[at + (size_t) i]);
            p.processBlock (buf, midi);
            for (const auto meta : midi)
            {
                auto m = meta.getMessage();
                m.setTimeStamp ((double) (at + (size_t) meta.samplePosition) / rate * 960.0 * 2.0);     // 120 bpm, 960 ticks a beat
                seq.addEvent (m);
            }
            for (int ch = 0; ch < 2; ++ch) outAudio.copyFrom (ch, (int) at, buf, ch, 0, n);
        }
        seq.updateMatchedPairs();
        MidiFile mf;
        mf.setTicksPerQuarterNote (960);
        mf.addTrack (seq);
        midOut.deleteFile();
        FileOutputStream os (midOut);
        mf.writeTo (os);
        int notes = 0;
        for (int i = 0; i < seq.getNumEvents(); ++i) if (seq.getEventPointer (i)->message.isNoteOn()) ++notes;
        std::cout << "wrote " << midOut.getFullPathName() << " (" << notes << " notes)" << std::endl;
        if (wavOut != File())
        {
            WavAudioFormat wav;
            wavOut.deleteFile();
            std::unique_ptr<AudioFormatWriter> w (wav.createWriterFor (new FileOutputStream (wavOut), rate, 2, 24, {}, 0));
            if (w != nullptr) w->writeFromAudioSampleBuffer (outAudio, 0, outAudio.getNumSamples());
        }
        return 0;
    }
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;
    const auto cwd = File::getCurrentWorkingDirectory();
    if (argc >= 3 && String (argv[1]) == "--png")
        return renderPng (cwd.getChildFile (argv[2]), argc >= 4 ? String (argv[3]).getIntValue() : -1, argc >= 5 ? String (argv[4]).getFloatValue() : 1.0f,
                          argc >= 6 ? String (argv[5]).getIntValue() : 0);
    if (argc >= 4 && String (argv[1]) == "--file")
    {
        SongProcessor p;
        for (int i = 6; i < argc; ++i)
        {
            const String kv (argv[i]);
            if (auto* prm = p.apvts.getParameter (kv.upToFirstOccurrenceOf ("=", false, false)))
                prm->setValueNotifyingHost (prm->convertTo0to1 (kv.fromFirstOccurrenceOf ("=", false, false).getFloatValue()));
            else { std::cerr << "no parameter " << kv << std::endl;  return 1; }
        }
        double rate = 0;  String err;
        const auto in = cwd.getChildFile (argv[2]);
        auto mono = readRecording (in, rate, err);
        if (mono.empty()) { std::cerr << err << std::endl;  return 1; }
        auto r = transcribe (mono, rate, p.currentParams());
        if (! r.ok()) { std::cerr << r.error << std::endl;  return 1; }
        r.source = in.getFileNameWithoutExtension();
        const double bpm = argc >= 5 ? String (argv[4]).getDoubleValue() : 120.0, grid = argc >= 6 ? String (argv[5]).getDoubleValue() : 0.0;
        writeMidiFile (r, cwd.getChildFile (argv[3]), bpm, grid, 1);
        std::cout << r.notes.size() << " notes from " << String (r.seconds, 1) << " s; sung " << String (r.tuningCents, 0) << " cents from A = 440" << std::endl;
        for (const auto& n : r.notes) std::cout << String (n.start, 3) << " " << String (n.length, 3) << " " << fileNoteName (n.note) << " " << n.note << " " << n.velocity << std::endl;
        return 0;
    }
    if (argc >= 4 && String (argv[1]) == "--render")
        return renderFile (cwd.getChildFile (argv[2]), cwd.getChildFile (argv[3]), argc >= 5 ? String (argv[4]) : String(), argc >= 6 ? cwd.getChildFile (argv[5]) : File(),
                          [&] { StringArray a; for (int i = 6; i < argc; ++i) a.add (argv[i]); return a; }());

    // ---- the parameters and the setups ----
    {
        SongProcessor p;
        check (p.getParameters().size() >= 79, "about 80 parameters (" + String (p.getParameters().size()) + ")");
        check (p.getFactoryPresets().size() >= 20, String ((int) p.getFactoryPresets().size()) + " factory setups");
        for (int i = 0; i < (int) p.getFactoryPresets().size(); ++i) p.loadFactoryPreset (i);
        check (p.getCurrentPresetName() == p.getFactoryPresets().back().name, "loading a setup shows its name");
        check (p.producesMidi() && ! p.acceptsMidi(), "MIDI out, no MIDI in");
    }

    // ---- singing: the right notes, quickly, and nothing left hanging ----
    {
        SongProcessor p;
        set (p, "sound", 0);
        std::vector<float> in;
        Singer s;
        const std::vector<int> tune { 60, 62, 64, 65, 67, 69, 71, 72, 48, 43, 40, 76, 79 };
        std::vector<double> starts;
        for (int n : tune) { starts.push_back ((double) in.size() / sr);  s.sing (in, (float) n, 0.42, 0.14); }
        const auto r = run (p, in);
        const auto got = notesOn (r);
        check (got == tune, "a sung tune comes out as its notes (" + list (got) + ")");
        check (allReleased (r), "every note is let go");
        double worst = 0.0, sum = 0.0;
        int k = 0;
        for (const auto& m : r.midi)
            if (m.m.isNoteOn() && k < (int) starts.size()) { const double d = m.t - starts[(size_t) k++];  worst = jmax (worst, d);  sum += d; }
        check (k > 0 && sum / k < 0.035, "about " + String (roundToInt (1000.0 * sum / jmax (1, k))) + " ms from the start of a sung note to its MIDI note (worst "
                                        + String (roundToInt (1000.0 * worst)) + " ms)");
        check (p.latencyMs() > 0 && p.latencyMs() < 40, "the latency it reports: " + String (p.latencyMs()) + " ms");
        int cc2 = 0;
        for (const auto& m : r.midi) if (m.m.isController() && m.m.getControllerNumber() == 2) ++cc2;
        check (cc2 > 50, "breath (CC 2) follows the voice (" + String (cc2) + " messages)");
    }

    // ---- a horn: bright, breathy, wide ----
    {
        SongProcessor p;
        const auto& f = p.getFactoryPresets();
        for (int i = 0; i < (int) f.size(); ++i) if (f[(size_t) i].name == "Sax to Synth") p.loadFactoryPreset (i);
        set (p, "bend_on", 0);
        std::vector<float> in;
        Singer s;
        s.bright = 0.6f;  s.breath = 0.025f;  s.vibrato = 0.15f;  s.vowel ('i');
        const std::vector<int> tune { 46, 50, 53, 58, 62, 65, 70, 74, 77, 82 };
        for (int n : tune) s.sing (in, (float) n, 0.35, 0.1);
        const auto r = run (p, in);
        check (notesOn (r) == tune, "a horn from low Bb to high Bb (" + list (notesOn (r)) + ")");
    }

    // ---- key and scale lock, stickiness, octave ----
    {
        SongProcessor p;
        set (p, "sound", 0);
        set (p, "scale", 1);  set (p, "root", 0);          // C major
        std::vector<float> in;
        Singer s;
        s.vibrato = 0.0f;
        for (float n : { 61.3f, 60.7f, 65.8f, 63.6f }) s.sing (in, n, 0.4, 0.15);
        const auto got = notesOn (run (p, in));
        check (got == std::vector<int> ({ 62, 60, 65, 64 }), "notes between the key's notes go to the nearest one in C major (" + list (got) + ")");

        set (p, "scale", 0);  set (p, "stickiness", 30);
        in.clear();
        s.sing (in, 60.0f, 0.4, 0.0, -1.0f, true, false);  s.sing (in, 60.0f, 0.5, 0.0, 60.7f, false, false);  s.sing (in, 60.7f, 0.4, 0.15, -1.0f, false, true);
        check (notesOn (run (p, in)) == std::vector<int> ({ 60 }), "drifting 70 cents sharp stays on the note (stickiness 30 cents)");
        in.clear();
        s.sing (in, 60.0f, 0.4, 0.0, -1.0f, true, false);  s.sing (in, 60.0f, 0.3, 0.0, 61.0f, false, false);  s.sing (in, 61.0f, 0.4, 0.15, -1.0f, false, true);
        check (notesOn (run (p, in)) == std::vector<int> ({ 60, 61 }), "a slide up a semitone becomes the next note");

        set (p, "octave", -1);  set (p, "transpose", 2);
        in.clear();
        s.sing (in, 64.0f, 0.4, 0.15);
        check (notesOn (run (p, in)) == std::vector<int> ({ 54 }), "an octave down and up a tone: E4 sung plays F#3");
    }

    // ---- chords ----
    {
        SongProcessor p;
        set (p, "sound", 0);
        set (p, "scale", 1);  set (p, "chord", 1);  set (p, "voicing", 1);      // C major, triads, root position
        std::vector<float> in;
        Singer s;
        s.vibrato = 0.0f;
        for (int n : { 60, 62, 67 }) s.sing (in, (float) n, 0.4, 0.15);
        auto got = chordsOn (run (p, in));
        check (lists (got) == "{60 64 67} {62 65 69} {67 71 74}", "scale triads in C: C, D minor, G (" + lists (got) + ")");
        set (p, "chord", 2);
        got = chordsOn (run (p, in));
        check (lists (got) == "{60 64 67 71} {62 65 69 72} {67 71 74 77}", "scale 7ths: Cmaj7, Dm7, G7 (" + lists (got) + ")");
        set (p, "chord", 1);  set (p, "voicing", 0);
        got = chordsOn (run (p, in));
        check (lists (got) == "{52 55 60} {53 57 62} {59 62 67}", "voice on top: the sung note is the chord's highest (" + lists (got) + ")");
        set (p, "chord", 4);  set (p, "voicing", 1);
        got = chordsOn (run (p, in));
        check (lists (got) == "{60 67 72} {62 69 74} {67 74 79}", "power chords (" + lists (got) + ")");
        const auto r = run (p, in);
        check (allReleased (r), "chord notes are all let go");
    }

    // ---- pitch bend ----
    {
        SongProcessor p;
        set (p, "sound", 0);  set (p, "bend_on", 1);  set (p, "bend_range", 2);  set (p, "stickiness", 40);
        std::vector<float> in;
        Singer s;
        s.vibrato = 0.0f;
        s.sing (in, 60.4f, 0.6, 0.15);
        const auto r = run (p, in);
        int lastBend = 8192;
        for (const auto& m : r.midi) if (m.m.isPitchWheel() && m.t < 0.55) lastBend = m.m.getPitchWheelValue();
        const float semis = (float) (lastBend - 8192) / 8191.0f * 2.0f;
        check (notesOn (r) == std::vector<int> ({ 60 }) && std::abs (semis - 0.4f) < 0.06f, "40 cents sharp: note 60 bent up " + String (roundToInt (semis * 100.0f)) + " cents");
        bool back = false;
        for (const auto& m : r.midi) if (m.m.isPitchWheel() && m.t > 0.55) back = m.m.getPitchWheelValue() == 8192;
        check (back, "the bend goes back to the middle when the note ends");
    }

    // ---- controllers: loudness and brightness ----
    {
        SongProcessor p;
        set (p, "sound", 0);
        std::vector<float> in;
        Singer s;
        s.level = 0.06f;  s.breath = 0.004f;
        s.sing (in, 60.0f, 0.6, 0.0);
        const double half = (double) in.size() / sr;
        s.level = 0.4f;  s.breath = 0.02f;
        s.sing (in, 60.0f, 0.6, 0.15);
        auto r = run (p, in);
        auto meanCc = [&] (int cc, double t0, double t1)
        {
            int last = 0;  double sum = 0;  int n = 0;
            for (const auto& m : r.midi) if (m.m.isController() && m.m.getControllerNumber() == cc && m.t < t1) { last = m.m.getControllerValue();  if (m.t > t0) { sum += last;  ++n; } }
            return n > 0 ? sum / n : (double) last;
        };
        const double quiet = meanCc (2, 0.2, half), loud = meanCc (2, half + 0.2, half + 0.6);
        check (loud > quiet + 25.0, "breath: quiet " + String (roundToInt (quiet)) + ", loud " + String (roundToInt (loud)));
        in.clear();
        s.level = 0.25f;  s.vowel ('u');  s.bright = 1.4f;
        s.sing (in, 60.0f, 0.6, 0.0);
        s.vowel ('i');  s.bright = 0.7f;
        s.sing (in, 60.0f, 0.6, 0.15);
        r = run (p, in);
        const double dark = meanCc (74, 0.2, half), bright = meanCc (74, half + 0.2, half + 0.6);
        check (bright > dark + 15.0, "brightness (CC 74): dark \"oo\" " + String (roundToInt (dark)) + ", bright \"ee\" " + String (roundToInt (bright)));
    }

    // ---- beatbox ----
    {
        SongProcessor p;
        p.loadFactoryPreset (16);       // Beatbox Kit
        check (p.getCurrentPresetName() == "Beatbox Kit", "the beatbox setup");
        std::vector<float> in;
        silence (in, 0.1);
        const String pattern = "bhkhbbkh";
        for (int i = 0; i < pattern.length(); ++i) { beatbox (in, (char) pattern[i], 0.5f, i + 3);  silence (in, 0.08); }
        const auto r = run (p, in);
        const auto got = notesOn (r, 10);
        check (got == std::vector<int> ({ 36, 42, 38, 42, 36, 36, 38, 42 }), "kick, hat and snare sounds hit their pads, untrained (" + list (got) + ")");
        check (notesOn (r, 1).empty(), "nothing on the note channel in trigger mode");
        check (allReleased (r), "every pad is let go");

        // teach pad 5 a tongue click
        p.trainPad (4);
        in.clear();
        silence (in, 0.1);
        for (int i = 0; i < 5; ++i) { beatbox (in, 'c', 0.4f + 0.05f * i, 40 + i);  silence (in, 0.25); }
        run (p, in, false);
        check (p.padTrained (4) && p.status().trainingPad.load() < 0, "pad 5 learned the click from five tries");
        in.clear();
        silence (in, 0.1);
        for (int i = 0; i < 4; ++i)
        {
            beatbox (in, 'c', 0.45f, 60 + i);  silence (in, 0.12);  beatbox (in, 'b', 0.5f, 70 + i);  silence (in, 0.12);
            beatbox (in, 'h', 0.5f, 80 + i);   silence (in, 0.12);  beatbox (in, 'k', 0.5f, 90 + i);  silence (in, 0.12);
        }
        const auto r2 = run (p, in, false);
        check (notesOn (r2, 10) == std::vector<int> ({ 39, 36, 42, 38, 39, 36, 42, 38, 39, 36, 42, 38, 39, 36, 42, 38 }),
               "afterwards clicks hit pad 5; kicks, hats and snares still theirs (" + list (notesOn (r2, 10)) + ")");
        // the learned sound is kept with the session
        MemoryBlock state;
        p.getStateInformation (state);
        SongProcessor q;
        q.setStateInformation (state.getData(), (int) state.getSize());
        check (q.padTrained (4) && q.getEngine().pad (4).examples.size() == 5, "a trained pad is saved with the session");
        check (notesOn (run (q, in), 10) == notesOn (r2, 10), "and recognises the same sounds after reloading");
        p.clearPad (4);
        run (p, std::vector<float> (512, 0.0f), false);
        check (! p.padTrained (4), "CLEAR forgets it");
    }

    // ---- humming and beatboxing at once ----
    {
        SongProcessor p;
        p.loadFactoryPreset (19);       // Beatbox + Bass Hum (C minor)
        set (p, "sound", 0);  set (p, "octave", 0);
        std::vector<float> in;
        Singer s;
        s.vibrato = 0.0f;
        silence (in, 0.1);
        beatbox (in, 'b', 0.5f, 5);  silence (in, 0.1);
        s.sing (in, 43.0f, 0.4, 0.1);
        beatbox (in, 'k', 0.5f, 6);  silence (in, 0.1);
        s.sing (in, 48.0f, 0.4, 0.1);
        beatbox (in, 'h', 0.5f, 7);  silence (in, 0.1);
        const auto r = run (p, in);
        check (notesOn (r, 10) == std::vector<int> ({ 36, 38, 42 }) && notesOn (r, 1) == std::vector<int> ({ 43, 48 }),
               "hum and beatbox: pads " + list (notesOn (r, 10)) + " on channel 10, notes " + list (notesOn (r, 1)) + " on channel 1");
    }

    // ---- finding the key ----
    {
        SongProcessor p;
        set (p, "sound", 0);
        p.findKey();
        std::vector<float> in;
        Singer s;
        s.vibrato = 0.1f;
        const int tune[] = { 57, 60, 64, 62, 60, 59, 57, 64, 65, 64, 62, 60, 59, 57, 56, 57, 69, 67, 65, 64, 62, 60, 59, 57 };
        for (int k = 0; k < 2; ++k) for (int n : tune) s.sing (in, (float) n, 0.3, 0.03);
        run (p, in);
        check (p.keyState() == 2 && p.keyResult() == "A minor", "eight seconds of a tune in A minor finds A minor (" + p.keyResult() + ")");
        check ((int) roundToInt (p.apvts.getRawParameterValue ("root")->load()) == 9 && (int) roundToInt (p.apvts.getRawParameterValue ("scale")->load()) == presets::minor,
               "and sets the key and scale");
    }

    // ---- calibration, silence, noise ----
    {
        SongProcessor p;
        set (p, "sound", 0);
        std::vector<float> in;
        std::mt19937 rng ((unsigned) (9 + seedShift()));
        const Gauss nd;
        for (int i = 0; i < (int) (2.6 * sr); ++i) in.push_back (0.003f * nd (rng));     // about -50 dBFS of room noise
        p.calibrate();
        auto r = run (p, in);
        const float thr = p.apvts.getRawParameterValue ("threshold_db")->load();
        check (p.calibrationState() == 2 && thr > -48.0f && thr < -32.0f, "calibrating in -50 dB of noise sets the threshold to " + String (thr, 1) + " dB");
        check (notesOn (r).empty(), "room noise plays no notes");
        r = run (p, std::vector<float> ((size_t) sr, 0.0f));
        check (r.midi.empty() || std::all_of (r.midi.begin(), r.midi.end(), [] (const Msg& m) { return m.m.isController() && m.m.getControllerValue() == 0; }),
               "silence sends nothing (but a controller resting at 0)");
        in.clear();
        for (int i = 0; i < (int) sr; ++i) in.push_back (0.1f * nd (rng));
        check (notesOn (run (p, in)).empty(), "loud hiss plays no notes in pitch mode");
    }

    // ---- the built-in sound, panic ----
    {
        SongProcessor p;
        std::vector<float> in;
        Singer s;
        s.sing (in, 60.0f, 0.5, 0.2);
        auto r = run (p, in);
        check (peak (r.audio) > 0.02f, "the built-in sound plays (peak " + String (peak (r.audio), 3) + ")");
        set (p, "sound", 0);
        r = run (p, in);
        check (peak (r.audio) < 1.0e-4f, "with the sound off and no dry voice the output is silent");
        set (p, "dry_db", 0.0f);
        r = run (p, in);
        check (peak (r.audio) > 0.1f, "Dry Voice lets the microphone through");
        set (p, "dry_db", -60.0f);
        in.clear();
        s.sing (in, 62.0f, 0.4, 0.0);
        r = run (p, in);
        p.panic();
        auto r2 = run (p, std::vector<float> (512, 0.0f), false);
        bool off = false;
        for (const auto& m : r2.midi) if (m.m.isNoteOff() && m.m.getNoteNumber() == 62) off = true;
        check (! notesOn (r).empty() && off, "PANIC lets go of a held note");
    }

    // ---- user setups keep trained pads ----
    {
        SongProcessor p;
        const auto folder = File::getSpecialLocation (File::tempDirectory).getChildFile ("songbird_check_presets");
        folder.deleteRecursively();
        p.setUserPresetFolder (folder);
        p.trainPad (6);
        std::vector<float> in;
        for (int i = 0; i < 5; ++i) { beatbox (in, 'c', 0.5f, 90 + i);  silence (in, 0.25); }
        run (p, in);
        check (p.saveUserPreset ("Clicks").wasOk() && p.getUserPresetNames().contains ("Clicks"), "a setup is saved");
        SongProcessor q;
        q.setUserPresetFolder (folder);
        check (q.loadUserPreset ("Clicks") && q.padTrained (6), "and loads with its trained pad");
        folder.deleteRecursively();
    }

    // ---- faster than real time ----
    {
        SongProcessor p;
        set (p, "chord", 2);  set (p, "bend_on", 1);  set (p, "mode", 2);
        std::vector<float> in;
        Singer s;
        for (int k = 0; k < 8; ++k) for (int n : { 48, 52, 55, 60, 64, 67, 72 }) s.sing (in, (float) n, 0.3, 0.05);
        const auto t0 = std::chrono::steady_clock::now();
        run (p, in);
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        const double audio = (double) in.size() / sr;
        check (secs < audio * 0.25, "listening uses " + String (100.0 * secs / audio, 1) + " % of one core");
    }

    // ---- a recording turned into MIDI (Open Recording / drop a file) ----
    {
        // a tune sung 35 cents sharp, with vibrato, a scoop up into one note and a repeated note, saved as WAV and as FLAC
        const int tune[] = { 60, 62, 63, 63, 67, 65, 63, 62, 60 };
        std::vector<float> in (4800, 0.0f);
        Singer s;
        s.vibrato = 0.25f;
        for (int i = 0; i < 9; ++i)
        {
            if (i == 4) s.sing (in, 64.35f, 0.06, 0.0, 67.35f, true, false);              // the scoop: 60 ms sliding up into the G
            s.sing (in, (float) tune[i] + 0.35f, i == 8 ? 0.7 : 0.32, i == 2 ? 0.06 : 0.1, -1.0f, i != 4, true);
        }
        in.resize (in.size() + 9600, 0.0f);
        auto dir = File::getSpecialLocation (File::tempDirectory).getChildFile ("songbird_file_check");
        dir.createDirectory();
        auto writeAs = [&] (AudioFormat& fmt, const String& name)
        {
            auto out = dir.getChildFile (name);  out.deleteFile();
            AudioBuffer<float> b (1, (int) in.size());
            for (int i = 0; i < (int) in.size(); ++i) b.setSample (0, i, in[(size_t) i]);
            std::unique_ptr<AudioFormatWriter> w (fmt.createWriterFor (new FileOutputStream (out), sr, 1, 24, {}, 0));
            if (w != nullptr) w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
            return out;
        };
        WavAudioFormat wav;  FlacAudioFormat flac;
        const auto wavFile = writeAs (wav, "tune.wav"), flacFile = writeAs (flac, "tune.flac");
        SongProcessor p;
        for (const auto& file : { wavFile, flacFile })
        {
            double rate = 0;  String err;
            auto mono = readRecording (file, rate, err);
            check (! mono.empty() && std::abs (rate - sr) < 1.0, "a " + file.getFileExtension() + " recording is read (" + String ((double) mono.size() / jmax (1.0, rate), 2) + " s)");
            auto r = transcribe (mono, rate, p.currentParams());
            String heard;
            for (const auto& n : r.notes) heard << n.note << " ";
            bool same = (int) r.notes.size() == 9;
            for (int i = 0; same && i < 9; ++i) same = r.notes[(size_t) i].note == tune[i];
            check (same, "the tune is heard note for note, the repeated note twice and the scoop left out (" + heard.trim() + ")");
            check (std::abs (r.tuningCents - 35.0f) < 8.0f, "the singer's tuning is found (" + String (r.tuningCents, 1) + " cents sharp)");
            if (! r.notes.empty())
                check (std::abs (r.notes[0].start - 0.1) < 0.04 && std::abs (r.notes.back().length - 0.7) < 0.12, "the notes start and end where they were sung");
        }
        {   // the key and scale from the Play page: a sung C# in C major comes out as a scale note
            std::vector<float> one (4800, 0.0f);
            Singer s2;
            s2.sing (one, 61.1f, 0.5, 0.2);
            set (p, "root", 0);  set (p, "scale", 1);
            double rate = sr;
            auto r = transcribe (one, rate, p.currentParams());
            check (r.notes.size() == 1 && (r.notes[0].note == 60 || r.notes[0].note == 62), "the notes are put into the key and scale that are set");
            set (p, "scale", 0);
            set (p, "octave", 1);
            r = transcribe (one, rate, p.currentParams());
            check (r.notes.size() == 1 && r.notes[0].note == 73, "the octave setting moves them");
            set (p, "octave", 0);
        }
        {   // the MIDI file: at the tempo, on a grid when asked
            double rate = 0;  String err;
            const auto mono = readRecording (wavFile, rate, err);
            auto r = transcribe (mono, rate, p.currentParams());
            const auto mid = dir.getChildFile ("tune.mid");
            check (writeMidiFile (r, mid, 90.0, 0.25, 1), "the notes are written as a MIDI file");
            FileInputStream is (mid);
            MidiFile mf;
            const bool read = is.openedOk() && mf.readFrom (is);
            int ons = 0;  bool onGrid = true;  double bpm = 0;
            if (read)
            {
                const auto* t = mf.getTrack (0);
                for (int i = 0; i < t->getNumEvents(); ++i)
                {
                    const auto& m = t->getEventPointer (i)->message;
                    if (m.isTempoMetaEvent()) bpm = 60.0 / m.getTempoSecondsPerQuarterNote();
                    if (m.isNoteOn()) { ++ons;  onGrid = onGrid && std::fmod (m.getTimeStamp(), 240.0) < 0.5; }
                }
            }
            check (read && ons == 9 && ons == (int) r.notes.size() && std::abs (bpm - 90.0) < 0.1 && onGrid, "the MIDI file reads back: " + String (ons) + " notes at 90 BPM on sixteenths");
        }
        {   // the editor: a dropped file is taken, read, shown and written out
            SongEditor ed (p);
            check (ed.acceptsDroppedFile (wavFile.getFullPathName()) && ed.acceptsDroppedFile ("/x/memo.m4a") && ! ed.acceptsDroppedFile ("/x/notes.txt"),
                   "Songbird takes recordings dropped on it (M4A voice memos too), not other files");
            const auto mid = dir.getChildFile ("from_editor.mid");
            const int n = ed.openRecordingForTests (flacFile, mid, 3);
            check (n == 9 && ed.recordingShown() && mid.existsAsFile(), "OPEN RECORDING reads it, shows its " + String (n) + " notes and saves the MIDI");
            check (ed.openRecordingForTests (dir.getChildFile ("missing.wav"), {}, 1) < 0, "a missing file is reported, not crashed on");
        }
        dir.deleteRecursively();
    }

    // ---- the editor ----
    {
        SongProcessor p;
        SongEditor ed (p);
        check (ed.getWidth() == SongEditor::baseWidth && ed.getHeight() == SongEditor::baseHeight, "the editor opens at its size");
        check (SongEditor::pageNames().size() == 5, "five pages");
        for (int i = 0; i < 5; ++i) { ed.showPage (i);  check (ed.currentPage() == i, "page " + SongEditor::pageNames()[i]); }
        check (ed.countControls() >= p.getParameters().size(), String (ed.countControls()) + " controls for " + String (p.getParameters().size()) + " parameters");
        bool knobsReal = true;
        for (const auto& id : ed.controlledParameters()) if (p.apvts.getParameter (id) == nullptr) knobsReal = false;
        check (knobsReal, "every knob is tied to a parameter");
        p.loadFactoryPreset (10);
        ed.refreshForTests();
        check (ed.shownPresetName().startsWith (p.getFactoryPresets()[10].name), "the setup's name is shown (" + ed.shownPresetName() + ")");
        ed.clickTrain (3);
        run (p, std::vector<float> (1024, 0.0f));
        ed.refreshForTests();
        check (ed.shownPad (3).startsWith ("Listening"), "TRAIN on a pad listens (" + ed.shownPad (3) + ")");
        std::vector<float> in;
        Singer s;
        s.sing (in, 64.0f, 0.4, 0.0);
        set (p, "mode", 0);
        run (p, in, false);
        ed.refreshForTests();
        check (ed.shownNote() == "E3", "the note being played is shown (" + ed.shownNote() + ")");
        ed.setSize (SongEditor::baseWidth * 3 / 4, SongEditor::baseHeight * 3 / 4);
        const auto img = ed.createComponentSnapshot (ed.getLocalBounds());
        check (img.getWidth() == SongEditor::baseWidth * 3 / 4, "it draws at another size");
    }

    {   // the loudness controls (a voice goes in; Songbird plays its own sound back)
        SongProcessor p;
        loudcheck::setReal (p.apvts, "sound", 1.0f);
        loudcheck::Rig rig { p, p.apvts, p.loudness, [&p] { const float sound = p.apvts.getRawParameterValue ("sound")->load();  p.loadFactoryPreset (1);  loudcheck::setReal (p.apvts, "sound", sound); }, false };
        loudcheck::checkLoudness (rig, check);
    }
    {   // MAP: modulators onto any parameter (no MIDI comes in, so no controllers; a tone goes in and the Sound Level is the one listened to)
        mapcheck::Options o;
        o.param = "sound_db";
        o.synth = false;
        o.midi = false;
        o.loadPreset = [] (AudioProcessor& p) { static_cast<SongProcessor&> (p).loadFactoryPreset (1); };
        mapcheck::checkMap<SongProcessor> (check, o);
    }
    {   // MAP in the notes that go out: LFO A, a 1 Hz square, on Transpose turns the same sung note into an octave up, then an octave down
        SongProcessor p;
        set (p, "sound", 0);
        auto& m = p.modMap;
        const int transpose = m.indexOf ("transpose");
        check (m.numOwnSources() == 0 && m.numSources() == 2 && ! m.takesMidi(), "the MAP sources are LFO A and LFO B: Songbird has no modulators of its own, and takes no MIDI");
        m.setLfo (0, 1.0f, 4, 0);
        m.addModRoute (0, transpose, 0.5f);
        std::vector<float> in;
        Singer s;
        s.vibrato = 0.0f;
        silence (in, 0.1);
        for (int i = 0; i < 4; ++i) s.sing (in, 60.0f, 0.25, 0.25);     // one note in each half second: the square is up for the first, down for the next
        p.setRateAndBufferSizeDetails (sr, block);                      // as a host does: the map LFOs keep time by the processor's sample rate
        const auto r = run (p, in);
        const auto got = notesOn (r);
        check (got == std::vector<int> ({ 72, 48, 72, 48 }) && allReleased (r), "a route onto Transpose moves the notes sent: C sung four times plays " + list (got) + ", all let go");
        const float knob = p.apvts.getRawParameterValue ("transpose")->load(), heard = m.heardValue (transpose);
        check (std::abs (knob) < 1.0e-6f && std::abs (std::abs (heard) - 12.0f) < 1.0e-6f && p.currentParams().transpose == 0,
               "the Transpose knob itself stays at 0 (heard " + String (roundToInt (heard)) + "), and a recording turned into MIDI is read with the knob's value, not the swing");
        std::vector<float> one (4800, 0.0f);
        s.sing (one, 60.0f, 0.5, 0.2);
        double rate = sr;
        const auto file = transcribe (one, rate, p.currentParams());
        check (file.notes.size() == 1 && file.notes[0].note == 60, "so the recording's C stays a C while the route is on");
    }
    {   // MAP on the screen: the pill, the panel, picking a control, dragging a modulator onto one
        SongProcessor p;
        SongEditor ed (p);
        mapcheck::checkMapUi (ed, p.modMap, check);
    }
    {   // MAP on the screen, Songbird's own controls: the pill's place in the header, every control naming its parameter, a click on
        // a switch, a menu or the row of modes picking it with nothing moved, drops on each kind of control, the buttons that are no
        // parameter's left alone, and every parameter reached by a drop
        using namespace mapcheck::screen;
        using skweepy::ui::MapButton;
        std::cout << "---- mapping, on the screen: Songbird's own controls" << std::endl;
        const auto say = [] (const String& t) { std::cout << "      " << t << std::endl; };
        SongProcessor p;
        SongEditor ed (p);
        auto& m = p.modMap;
        auto* pill = MapButton::findIn (ed);
        std::vector<skweepy::ui::LoudnessButton*> louds;
        collect (ed, louds, nullptr);
        check (pill != nullptr && louds.size() == 1, "the editor has one MAP pill and one loudness pill");
        if (pill != nullptr && louds.size() == 1)
        {
            Witness witness;
            for (auto* q : p.getParameters()) q->addListener (&witness);
            const auto only = [&] (const String& id)                // the one parameter that changed is this one
            {
                auto* q = p.apvts.getParameter (id);
                return q != nullptr && witness.changed.size() == 1 && witness.changed[0] == q->getParameterIndex();
            };
            const auto values = [&p] { std::vector<float> v;  for (auto* q : p.getParameters()) v.push_back (q->getValue());  return v; };
            const auto unmoved = [] (const std::vector<float>& a, const std::vector<float>& b)
            {
                bool ok = a.size() == b.size();
                for (size_t i = 0; ok && i < a.size(); ++i) ok = std::abs (a[i] - b[i]) < 1.0e-6f;
                return ok;
            };
            const auto atStart = values();
            auto* host = pill->getParentComponent();
            const auto centreOf = [&] (Component& c) { return host->getLocalPoint (&c, c.getLocalBounds().getCentre()); };

            // ---- the pill's place: in the header, right beside the loudness pill; nothing in the header lies over anything else
            {
                const auto pillAt = pill->getBounds(), loud = louds[0]->getBounds();
                std::vector<Component*> header;
                TextButton* openRecording = nullptr;
                for (auto* c : host->getChildren())
                {
                    if (c->isVisible() && ! c->getBounds().isEmpty() && c->getBottom() <= 96) header.push_back (c);
                    if (auto* tb = dynamic_cast<TextButton*> (c)) if (tb->getButtonText().startsWith ("OPEN RECORDING")) openRecording = tb;
                }
                int over = 0;
                bool inside = true;
                for (size_t i = 0; i < header.size(); ++i)
                {
                    inside = inside && host->getLocalBounds().reduced (8).contains (header[i]->getBounds());
                    for (size_t j = i + 1; j < header.size(); ++j) over += header[i]->getBounds().intersects (header[j]->getBounds()) ? 1 : 0;
                }
                const int gap = loud.getX() - pillAt.getRight();
                say ("the MAP pill is at " + pillAt.toString() + ", the loudness pill at " + loud.toString() + "; the header has " + String ((int) header.size()) + " parts");
                check (pillAt.getWidth() == 52 && pillAt.getHeight() == 28 && pillAt.getCentreY() == loud.getCentreY() && gap >= 4 && gap <= 12,
                       "the MAP pill is 52 x 28, level with the loudness pill and right beside it (" + String (gap) + " px apart)");
                check (header.size() == 8 && over == 0 && inside,
                       "the header's eight parts (setups, Save, Init, the modes, Panic, MAP, loudness, Open Recording) lie inside the window, and none lies over another");
                const float words = openRecording != nullptr ? GlyphArrangement::getStringWidth (ed.getLookAndFeel().getTextButtonFont (*openRecording, openRecording->getHeight()), openRecording->getButtonText()) : 0.0f;
                check (openRecording != nullptr && words + 24.0f < (float) openRecording->getWidth(),
                       "OPEN RECORDING made room for the pill and its words still fit (" + String (roundToInt (words)) + " px of words in " + String (openRecording != nullptr ? openRecording->getWidth() : 0) + ")");
                check (pill->getTooltip().containsIgnoreCase ("modulator") && ! pill->getTooltip().containsIgnoreCase ("MIDI") && ! pill->getTooltip().containsIgnoreCase ("controller"),
                       "the pill's tip speaks of modulators only: no MIDI comes in, so there is no controller to learn (\"" + pill->getTooltip() + "\")");
            }

            // ---- every control names its parameter
            std::vector<Slider*> knobs;  std::vector<Button*> switches;  std::vector<ComboBox*> menus;  std::vector<Component*> rows, spots;
            {
                std::vector<Component*> all;
                collect (ed, all, nullptr);
                int noParam = 0;
                StringArray ids, bad;
                for (auto* c : all)
                {
                    if (! namesParam (*c)) continue;
                    const auto id = namedParam (*c);
                    if (id.isEmpty()) { ++noParam;  continue; }
                    ids.addIfNotAlreadyThere (id);
                    if (m.indexOf (id) < 0 || p.apvts.getParameter (id) == nullptr) bad.add (id);
                    auto* parent = c->getParentComponent();
                    if (auto* k = dynamic_cast<Slider*> (c))                                                       knobs.push_back (k);
                    else if (auto* b = dynamic_cast<Button*> (c))                                                  switches.push_back (b);
                    else if (auto* x = dynamic_cast<ComboBox*> (c))                                                menus.push_back (x);
                    else if (parent != nullptr && namesParam (*parent) && namedParam (*parent) == id)              spots.push_back (c);
                    else                                                                                           rows.push_back (c);
                }
                StringArray unnamed;
                for (int i = 0; i < m.numParams(); ++i) if (! m.paramId (i).startsWith ("lufs_") && ! ids.contains (m.paramId (i))) unnamed.add (m.paramId (i));
                say (String ((int) knobs.size()) + " knobs, " + String ((int) switches.size()) + " switches, " + String ((int) menus.size()) + " menus and " + String ((int) rows.size())
                     + " row of modes name a parameter; " + String ((int) spots.size()) + " spots lie over the switches, menus and modes; " + String (noParam) + " controls say they are no parameter's");
                check (bad.isEmpty(), "every parameter a control names is a real one" + (bad.isEmpty() ? String() : ": not " + bad.joinIntoString (" ")));
                check (knobs.size() == 51 && switches.size() == 18 && menus.size() == 10 && rows.size() == 1 && spots.size() == switches.size() + menus.size() + rows.size(),
                       "the 51 knobs, 18 switches, 10 menus and the row of modes all name one, and each switch, menu and the row has its spot");
                check (ids.size() == m.numParams() - 7 && unnamed.isEmpty(), String (ids.size()) + " parameters are named by a control: all but the seven loudness settings, which are on their own card"
                                                                                + (unnamed.isEmpty() ? String() : " (not " + unnamed.joinIntoString (" ") + ")"));
                check (noParam == 35, "the setups bar, Save, Init, Panic, Calibrate, Find Key, Open Recording, the five page buttons, each pad's Train and Clear and the recording's "
                                      "own controls say they are no parameter's (" + String (noParam) + ")");
            }

            // ---- and it is the right one: worked with the panel closed, each control moves the parameter it names and no other
            {
                int right = 0, total = 0;
                StringArray wrong;
                const auto tried = [&] (Component& c)               // (what the witness saw since it was last reset)
                {
                    ++total;
                    if (only (namedParam (c))) ++right; else wrong.add (namedParam (c));
                };
                for (auto* k : knobs)    { const double was = k->getValue();  witness.reset();  k->setValue (farEnd (*k), sendNotificationSync);  tried (*k);  k->setValue (was, sendNotificationSync); }
                for (auto* b : switches) { const bool was = b->getToggleState();  witness.reset();  b->setToggleState (! was, sendNotificationSync);  tried (*b);  b->setToggleState (was, sendNotificationSync); }
                for (auto* x : menus)    { const int was = x->getSelectedItemIndex();  witness.reset();  x->setSelectedItemIndex (was == 0 ? 1 : 0, sendNotificationSync);  tried (*x);  x->setSelectedItemIndex (was, sendNotificationSync); }
                for (auto* r : rows)
                {
                    std::vector<TextButton*> choices;
                    for (auto* c : r->getChildren()) if (auto* tb = dynamic_cast<TextButton*> (c)) choices.push_back (tb);
                    TextButton* lit = nullptr;
                    for (auto* tb : choices) if (tb->getToggleState()) lit = tb;
                    witness.reset();
                    for (auto* tb : choices) if (tb != lit && tb->onClick) { tb->onClick();  tried (*r);  break; }
                    if (lit != nullptr && lit->onClick) lit->onClick();
                }
                witness.reset();
                check (right == total && total == 80, "with the panel closed each of them moves the parameter it names and no other (" + String (right) + " of " + String (total) + ")"
                                                         + (wrong.isEmpty() ? String() : ": not " + wrong.joinIntoString (" ")));
                check (unmoved (atStart, values()), "and all of them are back where they were");
            }

            const auto byId = [&] (const String& id) -> Component*                        // the first control that names a parameter (not its spot)
            {
                for (auto* k : knobs)    if (namedParam (*k) == id) return k;
                for (auto* b : switches) if (namedParam (*b) == id) return b;
                for (auto* x : menus)    if (namedParam (*x) == id) return x;
                for (auto* r : rows)     if (namedParam (*r) == id) return r;
                return nullptr;
            };
            // with the panel closed a spot is not there: the mouse finds the control itself
            {
                int through = 0;
                for (auto* s : spots)
                {
                    auto* control = s->getParentComponent();
                    if (! showing (*control, *host)) continue;
                    auto* found = host->getComponentAt (centreOf (*control));
                    if (found != nullptr && found != s && (found == control || control->isParentOf (found))) ++through;
                }
                check (through == 5, "with the panel closed the mouse goes through the spots to the controls under them (" + String (through) + " of the 5 on the first page)");
            }

            // ---- the panel open
            pill->mouseUp (click (*pill));
            auto* panel = pill->getPanel();
            check (panel != nullptr && m.isPicking() && panel->getParentComponent() == host, "the MAP panel opens");
            if (panel != nullptr && rows.size() == 1)
            {
                const int lfoA = m.numOwnSources(), lfoB = lfoA + 1;
                const auto clearOf = [&] (Point<int> at)            // the card is in the way: move it, as the player would
                {
                    if (panel->getBounds().contains (at)) panel->moveTo ({ at.x > host->getWidth() / 2 ? 4 : host->getWidth(), at.y > host->getHeight() / 2 ? 4 : host->getHeight() });
                    return ! panel->getBounds().contains (at);
                };
                const auto unlight = [&] { if (panel->litSource() >= 0) panel->clickSource (panel->litSource()); };
                // a modulator let go at a point: the id of the parameter it now moves ("": none). The route is taken away again.
                const auto dropId = [&] (int source, Point<int> at)
                {
                    clearOf (at);
                    const int r = panel->dropAt (source, at);
                    if (r < 0) { unlight();  return String(); }
                    const auto id = m.paramId (m.route (r).param);
                    m.removeRoute (r);
                    return id;
                };
                say ("the panel: " + panel->getBounds().toString() + ", " + String (panel->numChips()) + " modulators (LFO A and LFO B: Songbird has none of its own); it says: \"" + panel->statusText() + "\"");

                // ---- a click on a switch, a menu or the row of modes picks it, and nothing moves
                {
                    int picked = 0, held = 0, still = 0, found = 0, wired = 0;
                    StringArray said, missed;
                    const char* ids[] = { "mode", "legato", "root", "scale", "accents" };
                    for (const char* id : ids)
                    {
                        auto* control = byId (id);
                        auto* spot = control != nullptr ? spotOver (*control) : nullptr;
                        if (spot == nullptr || ! clearOf (centreOf (*control))) { missed.add (id);  continue; }
                        if (host->getComponentAt (centreOf (*control)) == spot && panel->controlAt (centreOf (*control)) == spot) ++found;
                        const auto before = values();
                        const double shown = shownBy (*control);
                        witness.reset();
                        spot->mouseDown (click (*spot));
                        panel->tick();
                        if (panel->pickedParam() == m.indexOf (id) && panel->statusText().contains (" picked. Now click a modulator below.")) ++picked;
                        if (m.isHeld (m.indexOf (id)) && m.learning() < 0) ++held;
                        said.add ("\"" + panel->statusText() + "\"");
                        spot->mouseUp (click (*spot));
                        panel->tick();
                        if (! m.isHeld (m.indexOf (id)) && witness.changed.empty() && witness.begins == 1 && witness.ends == 1 && unmoved (before, values()) && sameD (shownBy (*control), shown)) ++still;
                        // a modulator lit first: the click connects it
                        panel->clickSource (lfoA);
                        spot->mouseDown (click (*spot));
                        panel->tick();
                        spot->mouseUp (click (*spot));
                        panel->tick();
                        bool made = false;
                        for (int r = 0; r < skweepy::map::maxRoutes; ++r)
                            if (m.route (r).kind == skweepy::map::mod && m.route (r).source == lfoA && m.route (r).param == m.indexOf (id)) { made = true;  m.removeRoute (r); }
                        if (made && panel->litSource() < 0 && unmoved (before, values())) ++wired;
                        unlight();
                        panel->tick();
                    }
                    say ("clicked the modes, LEGATO, the Key menu, the Scale menu and ACCENTS; it said: " + said.joinIntoString (", "));
                    check (missed.isEmpty() && found == 5, "with the panel open the spot over a switch, a menu or the modes is what the mouse finds, and what a drop finds (" + String (found) + " of 5)");
                    check (picked == 5 && held == 5, "a press on it picks its parameter and holds it; the panel names it and asks for a modulator (" + String (picked) + " of 5)");
                    check (still == 5, "nothing moves: no value changes, no menu opens, the switch stays as it was, and the hold ends when the mouse lets go (" + String (still) + " of 5)");
                    check (wired == 5 && m.numRoutes() == 0, "with a modulator lit first, the click connects it (" + String (wired) + " of 5)");
                }
                // no controller can be learnt: one sent in after a pick maps nothing
                {
                    auto* control = byId ("legato");
                    auto* spot = control != nullptr ? spotOver (*control) : nullptr;
                    if (spot != nullptr)
                    {
                        spot->mouseDown (click (*spot));  panel->tick();  spot->mouseUp (click (*spot));  panel->tick();
                        const auto saidBefore = panel->statusText();
                        p.prepareToPlay (sr, block);
                        AudioBuffer<float> buf (2, block);
                        MidiBuffer midi;
                        midi.addEvent (MidiMessage::controllerEvent (1, 20, 90), 0);
                        buf.clear();
                        p.processBlock (buf, midi);
                        panel->tick();
                        check (m.numRoutes() == 0 && m.learning() < 0 && panel->statusText() == saidBefore && ! saidBefore.containsIgnoreCase ("MIDI") && ! saidBefore.containsIgnoreCase ("controller"),
                               "after a pick the panel asks for a modulator only, and a controller sent in maps nothing (\"" + saidBefore + "\")");
                        panel->clearButton().onClick();              // (lets the pick go)
                        panel->tick();
                    }
                }

                // ---- drops on each kind of control, page by page
                {
                    struct Drop { int page;  const char* id;  const char* what;  int part; };     // part 0: the control's middle; 1: its name under it
                    const Drop drops[] = { { 0, "mode", "the row of modes", 0 },          { 0, "legato", "LEGATO", 0 },              { 0, "root", "the Key menu", 0 },
                                           { 0, "scale", "the word Scale under its menu", 1 }, { 0, "stickiness", "the Stickiness knob", 0 }, { 0, "tracking", "the word Tracking under its knob", 1 },
                                           { 1, "chord", "the Chords menu", 0 },          { 1, "bend_on", "BEND ON", 0 },            { 2, "pad3_on", "the Hat pad's ON", 0 },
                                           { 2, "pad6_note", "the Low Tom pad's Note", 0 }, { 2, "trig_speed", "the Speed menu", 0 }, { 3, "cc2_src", "controller 2's From menu", 0 },
                                           { 3, "cc4_on", "controller 4's ON", 0 },       { 3, "cc3_curve", "controller 3's Curve", 0 }, { 4, "sound", "the Built-in Sound menu", 0 },
                                           { 4, "drums", "DRUMS ON", 0 },                 { 4, "follow", "FOLLOWS LOUDNESS", 0 } };
                    int good = 0, total = 0;
                    StringArray bad;
                    const auto before = values();
                    witness.reset();
                    for (const auto& d : drops)
                    {
                        ed.showPage (d.page);
                        ++total;
                        auto* control = byId (d.id);
                        if (control == nullptr || ! showing (*control, *host)) { bad.add (d.what);  continue; }
                        auto at = centreOf (*control);
                        if (d.part == 1)                                                   // the name under it: the bottom of the frame it sits in
                            if (auto* frame = control->getParentComponent()) at = host->getLocalPoint (frame, Point<int> (frame->getWidth() / 2, frame->getHeight() - 4));
                        clearOf (at);
                        panel->dragTo (lfoB, at);
                        auto* aimed = panel->controlAt (at);
                        const bool outlined = aimed != nullptr && panel->outlined() == host->getLocalArea (aimed, aimed->getLocalBounds())
                                              && panel->outlined().contains (centreOf (*control)) && panel->statusText().startsWith ("Let go to connect LFO B");
                        const int r = panel->dropAt (lfoB, at);
                        const bool ok = outlined && r >= 0 && m.paramId (m.route (r).param) == d.id && panel->selectedRoute() == r && ! panel->isDragging()
                                        && panel->statusText().startsWith ("LFO B now moves " + m.paramName (m.indexOf (d.id)).substring (0, 20));
                        if (r >= 0) m.removeRoute (r);
                        unlight();
                        if (ok) ++good; else bad.add (d.what);
                    }
                    ed.showPage (0);
                    check (good == total && total == 17, "a modulator dragged onto a control outlines it, and let go there it is connected to that control's parameter: the modes, switches, "
                                                         "menus and knobs of all five pages, and the names under them (" + String (good) + " of " + String (total) + ")"
                                                         + (bad.isEmpty() ? String() : ": not " + bad.joinIntoString (", ")));
                    check (witness.changed.empty() && witness.begins == 0 && unmoved (before, values()) && m.numRoutes() == 0, "no control was moved to find its parameter: each one names it");
                }

                // ---- the buttons that are no parameter's, the roll and the readout take no drop, and are not pressed by one
                {
                    struct Other { String what;  Point<int> at; };
                    std::vector<Other> others;
                    ed.showPage (2);
                    std::vector<Component*> every;
                    collect (*host, every, panel);
                    bool aTrain = false, aClear = false;
                    for (auto* c : every)
                    {
                        if (! showing (*c, *host)) continue;
                        auto* tb = dynamic_cast<TextButton*> (c);
                        const auto text = tb != nullptr ? tb->getButtonText() : String();
                        if (tb != nullptr && (text == "SAVE" || text == "INIT" || text == "PANIC" || text == "OPEN RECORDING...")) others.push_back ({ text, centreOf (*c) });
                        if (tb != nullptr && SongEditor::pageNames().contains (text)) others.push_back ({ "the " + text + " page button", centreOf (*c) });
                        if (tb != nullptr && text == "TRAIN" && ! aTrain) { aTrain = true;  others.push_back ({ "a pad's TRAIN", centreOf (*c) }); }
                        if (tb != nullptr && text == "CLEAR" && ! aClear) { aClear = true;  others.push_back ({ "a pad's CLEAR", centreOf (*c) }); }
                        if (tb != nullptr && dynamic_cast<skweepy::bass::ui::Stepper*> (c->getParentComponent()) != nullptr) others.push_back ({ "the setup's name", centreOf (*c) });
                        if (dynamic_cast<skweepy::bass::ui::SignButton*> (c) != nullptr) others.push_back ({ "a setup arrow", centreOf (*c) });
                    }
                    others.push_back ({ "the roll", { 500, 250 } });
                    others.push_back ({ "the readout", { 1100, 250 } });
                    others.push_back ({ "the plug-in's name", { 120, 30 } });
                    others.push_back ({ "a pad's own name", { 60, 474 } });
                    ed.refreshForTests();
                    const auto name = ed.shownPresetName();
                    const auto before = values();
                    witness.reset();
                    int refused = 0;
                    StringArray took;
                    for (const auto& o : others)
                    {
                        clearOf (o.at);
                        panel->dragTo (lfoA, o.at);
                        const bool nothingOutlined = panel->outlined().isEmpty();
                        const int r = panel->dropAt (lfoA, o.at);
                        const bool ok = nothingOutlined && r < 0 && panel->statusText() == "Could not tell which control that is. Click it instead." && panel->litSource() == lfoA && m.numRoutes() == 0;
                        if (r >= 0) m.removeRoute (r);
                        unlight();
                        if (ok) ++refused; else took.add (o.what);
                    }
                    ed.showPage (0);                                  // Calibrate and Find Key are on the first page
                    std::vector<TextButton*> buttons;
                    collect (*host, buttons, panel);
                    int more = 0;
                    for (auto* tb : buttons)
                        if (showing (*tb, *host) && (tb->getButtonText() == "CALIBRATE" || tb->getButtonText() == "FIND KEY"))
                        {
                            ++more;
                            const String what = tb->getButtonText();
                            const auto at = centreOf (*tb);
                            clearOf (at);
                            const int r = panel->dropAt (lfoA, at);
                            if (r < 0 && m.numRoutes() == 0 && panel->litSource() == lfoA) ++refused; else took.add (what);
                            if (r >= 0) m.removeRoute (r);
                            unlight();
                        }
                    p.runTimerForTests();
                    ed.refreshForTests();
                    check (others.size() == 18 && more == 2 && refused == 20, "the setups bar, Save, Init, Panic, Open Recording, the five page buttons, a pad's Train and Clear, Calibrate, Find Key, "
                                                                               "the roll, the readout and the names take no drop: nothing is outlined and the panel says to click instead ("
                                                                               + String (refused) + " of " + String ((int) others.size() + more) + ")" + (took.isEmpty() ? String() : ": not " + took.joinIntoString (", ")));
                    check (ed.currentPage() == 0 && ed.shownPresetName() == name && p.calibrationState() == 0 && p.keyState() == 0 && p.status().trainingPad.load() < 0 && ! ed.recordingShown()
                               && witness.changed.empty() && unmoved (before, values()),
                           "and none of them was pressed by the drop: the same page and setup, no calibrating, no key hunt, no pad listening, no recording opened, every parameter where it was");

                    // the recording panel's own controls (a grid and a tempo for the MIDI file) are no parameter's either
                    ed.openRecordingForTests (File::getSpecialLocation (File::tempDirectory).getChildFile ("songbird_map_check_missing.wav"), {}, 1);
                    std::vector<Slider*> allSliders;  std::vector<ComboBox*> allMenus;
                    collect (*host, allSliders, panel);  collect (*host, allMenus, panel);
                    Slider* tempo = nullptr;  ComboBox* grid = nullptr;
                    for (auto* s : allSliders) if (! namesParam (*s) || namedParam (*s).isEmpty()) if (s->getTextValueSuffix().contains ("BPM")) tempo = s;
                    for (auto* x : allMenus) if (x->getNumItems() == 5 && x->getItemText (0) == "As sung") grid = x;
                    bool left = tempo != nullptr && grid != nullptr && ed.recordingShown();
                    if (left)
                    {
                        const double bpm = tempo->getValue();
                        const int id = grid->getSelectedId();
                        for (Component* c : { (Component*) tempo, (Component*) grid })
                        {
                            const auto at = centreOf (*c);
                            clearOf (at);
                            left = left && panel->controlAt (at) == nullptr && panel->probe (*c) < 0 && panel->dropAt (lfoA, at) < 0;
                            unlight();
                        }
                        left = left && sameD (tempo->getValue(), bpm) && grid->getSelectedId() == id && m.numRoutes() == 0 && witness.changed.empty();
                    }
                    check (left, "the recording panel's grid and tempo (for the MIDI file only) take no drop and are not moved by one");
                }

                // ---- every parameter: is there a control a modulator can be dropped on? Each control on the screen takes a drop at its
                //      centre: the header and each of the five pages, then the loudness card
                {
                    std::vector<bool> reached ((size_t) m.numParams(), false);
                    int drops = 0, moved = 0;
                    const auto sweep = [&]
                    {
                        std::vector<Component*> every;
                        collect (*host, every, panel);
                        for (auto* c : every)
                        {
                            if ((! isUsual (*c) && ! (namesParam (*c) && namedParam (*c).isNotEmpty())) || dynamic_cast<Slider*> (c->getParentComponent()) != nullptr
                                || dynamic_cast<MapButton*> (c) != nullptr || ! showing (*c, *host)) continue;
                            const auto at = centreOf (*c);
                            if (! host->getLocalBounds().contains (at) || ! clearOf (at) || panel->controlAt (at) != c) continue;
                            const auto before = values();
                            const int r = panel->dropAt (lfoB, at);
                            if (r >= 0) { reached[(size_t) m.route (r).param] = true;  m.removeRoute (r);  ++drops; }
                            else unlight();
                            if (! unmoved (before, values())) ++moved;
                        }
                    };
                    const auto count = [&] { int n = 0;  for (const bool r : reached) n += r ? 1 : 0;  return n; };
                    StringArray perPage;
                    int last = 0;
                    for (int page = 0; page < 5; ++page)
                    {
                        ed.showPage (page);
                        sweep();
                        perPage.add (String (count() - last) + (page == 0 ? " on the header and Play" : " more on " + SongEditor::pageNames()[page]));
                        last = count();
                    }
                    ed.showPage (0);
                    const int onPages = count();
                    skweepy::ui::LoudnessButton::openAllIn (ed);
                    const bool cardInFront = host->getChildComponent (host->getNumChildComponents() - 1) == panel;
                    sweep();
                    louds[0]->close();
                    const int all = count();
                    StringArray none;
                    for (int i = 0; i < m.numParams(); ++i) if (! reached[(size_t) i]) none.add (m.paramId (i));
                    say (String (all) + " of " + String (m.numParams()) + " parameters have a control a drop reaches: " + perPage.joinIntoString (", ") + ", "
                         + String (all - onPages) + " more on the loudness card (" + String (drops) + " drops)");
                    say (none.isEmpty() ? String ("none is left without one") : "with none: " + none.joinIntoString (" "));
                    check (all == m.numParams() && none.isEmpty(), String (all) + " of " + String (m.numParams()) + " parameters have a control a drop reaches");
                    check (onPages == m.numParams() - 7 && all - onPages == 7, "every one of Songbird's own on its page, and the seven loudness settings on their card");
                    check (cardInFront, "the MAP card stays in front of the loudness card");
                    check (moved == 0 && m.numRoutes() == 0, "no drop left a parameter anywhere but where it was (" + String (moved) + " did)");
                }

                // ---- at another size the window is scaled, and a drop still finds the control under the pointer
                {
                    ed.setSize (SongEditor::baseWidth * 3 / 4, SongEditor::baseHeight * 3 / 4);
                    auto* control = byId ("transpose");
                    const auto inEditor = control != nullptr ? ed.getLocalPoint (control, control->getLocalBounds().getCentre()) : Point<int>();
                    const auto at = control != nullptr ? centreOf (*control) : Point<int>();
                    const bool scaled = control != nullptr && std::abs (inEditor.x - at.x * 3 / 4) <= 2 && std::abs (inEditor.y - at.y * 3 / 4) <= 2;
                    const auto pillInEditor = ed.getLocalArea (pill, pill->getLocalBounds());
                    const bool ok = scaled && ed.getLocalBounds().contains (pillInEditor) && host->getLocalBounds().contains (panel->getBounds()) && dropId (lfoA, at) == "transpose";
                    ed.setSize (SongEditor::baseWidth, SongEditor::baseHeight);
                    check (ok, "at three quarters of its size the pill and the card are still inside the window, and a drop on Transpose finds Transpose");
                }

                // ---- closing: the spots are gone, and the controls are just controls again
                pill->mouseUp (click (*pill));
                auto* legato = dynamic_cast<Button*> (byId ("legato"));
                bool usual = ! pill->isOpen() && ! m.isPicking() && legato != nullptr;
                if (usual)
                {
                    usual = host->getComponentAt (centreOf (*legato)) == legato;
                    witness.reset();
                    const bool was = legato->getToggleState();
                    legato->setToggleState (! was, sendNotificationSync);
                    usual = usual && only ("legato") && m.takeTouched() < 0;
                    legato->setToggleState (was, sendNotificationSync);
                }
                check (usual, "closed again, the mouse finds LEGATO itself and a click on it is an edit");
            }
            for (auto* q : p.getParameters()) q->removeListener (&witness);
            check (unmoved (atStart, values()) && m.numRoutes() == 0, "after all that every parameter is where it started, and no route is left");
        }
    }
    std::cout << (failures == 0 ? "PASSED" : "FAILED (" + String (failures) + ")") << std::endl;
    return failures == 0 ? 0 : 1;
}
