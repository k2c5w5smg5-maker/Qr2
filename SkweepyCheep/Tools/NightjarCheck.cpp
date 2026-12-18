// Runs Nightjar headlessly: parameters, presets, the matrix, the X and Z operators, envelopes (16 points, tempo sync), key curves,
// DX7 import, morph, the 32-step arp, eight effect slots, MIDI learn, mutate and per-section randomising, the output tap and spectrum,
// state and user presets, MAP (the engine, the pill and its panel, and a drop on every control of every page), a wind controller
// (a NuRAD's stream: breath, slurs, bite, lip, panic), and the editor.
//   skweepy_nightjar_check                                  the checks
//   skweepy_nightjar_check --png out.png [preset] [scale] [page]   render the editor to an image
//       SKWEEPY_SHOT_MAP=1 opens the MAP panel with two routes; =drag:<parameter id> also holds LFO A over that parameter's
//       control on the page shown, =drop:<id> lets go there; SKWEEPY_SHOT_MAP_AT=x,y moves the card first
//   skweepy_nightjar_check --render score.txt out.wav               play a score through the plug-in
//   skweepy_nightjar_check --levels [first] [count]                 every factory preset: a riff, its level and peak
//   skweepy_nightjar_check --keys out.f32 [first] [count]           Init and every factory preset: a keyboard phrase (wheel, bend,
//       pedal, pressure), written as raw 32-bit floats, left then right, to compare two builds bit for bit
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>

#include <chrono>
#include <iostream>

#include "ErrorLogCheck.h"
#include "MapCheck.h"
#include "MapUiCheck.h"
#include "nj/NjProcessor.h"
#include "ui/LoudnessPanel.h"
#include "ui/MapPanel.h"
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


    // MIDI at its own time (seconds from the start), played through processBlock in ordinary blocks: for the wind controller
    // checks and the keyboard phrase of --keys
    struct Stream
    {
        NjProcessor& p;
        AudioBuffer<float> out { 2, 0 };
        std::vector<std::pair<int, MidiMessage>> events;           // sample, message; kept in the order they were added
        size_t next = 0;
        int pos = 0;
        explicit Stream (NjProcessor& proc) : p (proc) { p.setPlayConfigDetails (0, 2, sr, block);  p.prepareToPlay (sr, block); }

        void at (double t, const MidiMessage& m)                   { events.push_back ({ roundToInt (t * sr), m }); }
        void on (double t, int note, int vel = 100)                { at (t, MidiMessage::noteOn (1, note, (uint8) vel)); }
        void off (double t, int note)                              { at (t, MidiMessage (0x90, note, 0)); }      // as a NuRAD sends it: a note-on with velocity 0
        void cc (double t, int n, int v)                           { at (t, MidiMessage::controllerEvent (1, n, jlimit (0, 127, v))); }
        void bend (double t, double v)                             { at (t, MidiMessage::pitchWheel (1, jlimit (0, 16383, roundToInt (8192.0 + v * 8191.0)))); }
        // a controller moving from v0 to v1, a value every 6 ms (the NuRAD's breath interval)
        void ramp (double t0, double t1, int n, int v0, int v1)
        {
            const int steps = jmax (1, roundToInt ((t1 - t0) / 0.006));
            for (int i = 0; i <= steps; ++i) cc (t0 + (t1 - t0) * i / steps, n, roundToInt (v0 + (v1 - v0) * (double) i / steps));
        }
        // ---- what a NuRAD does ----
        // a tongued note: the breath starts rising 20 ms before the note-on and reaches `level` 10 ms after it
        void tongue (double t, int note, int level, int vel = 90, int breathCc = 2)   { ramp (t - 0.02, t + 0.01, breathCc, 1, level);  on (t, note, vel); }
        // a slur: the new note-on first, the old note-off 2 ms later
        void slur (double t, int from, int to, int vel = 90)       { on (t, to, vel);  off (t + 0.002, from); }
        // the breath stops: it falls over 20 ms, the note-off comes as it crosses the threshold, then it is at 0
        void stop (double t, int note, int level, int breathCc = 2) { ramp (t - 0.02, t, breathCc, level, 6);  off (t, note);  cc (t + 0.004, breathCc, 0); }
        void bite (double t, int pressure)                         { if (pressure > 0) { cc (t, 65, 127);  cc (t, 5, pressure); } else { cc (t, 5, 0);  cc (t, 65, 0); } }

        void run (double seconds)
        {
            std::stable_sort (events.begin() + (std::ptrdiff_t) next, events.end(), [] (const auto& a, const auto& b) { return a.first < b.first; });
            const int end = pos + roundToInt (seconds * sr);
            while (pos < end)
            {
                const int n = jmin (block, end - pos);
                MidiBuffer midi;
                while (next < events.size() && events[next].first < pos + n) { midi.addEvent (events[next].second, jmax (0, events[next].first - pos));  ++next; }
                AudioBuffer<float> b (2, n);  b.clear();
                p.processBlock (b, midi);
                out.setSize (2, pos + n, true);
                out.copyFrom (0, pos, b, 0, 0, n);  out.copyFrom (1, pos, b, 1, 0, n);
                pos += n;
            }
        }
        void runTo (double t)                                      { if (roundToInt (t * sr) > pos) run (t - (double) pos / sr); }
        float rms (double from, double to) const                   { const int a = roundToInt (from * sr), n = jmin (out.getNumSamples(), roundToInt (to * sr)) - a;  return n > 0 ? out.getRMSLevel (0, a, n) : 0.0f; }
        float peak (double from, double to) const                  { const int a = roundToInt (from * sr), n = jmin (out.getNumSamples(), roundToInt (to * sr)) - a;  return n > 0 ? out.getMagnitude (a, n) : 0.0f; }
        bool finite() const
        {
            for (int c = 0; c < 2; ++c) for (int i = 0; i < out.getNumSamples(); ++i) if (! std::isfinite (out.getSample (c, i))) return false;
            return true;
        }
        // the pitch of the left channel between two times, as a MIDI note with fractions, from its upward zero crossings
        double pitch (double from, double to) const
        {
            double first = -1.0, last = -1.0;  int count = 0;
            const float* x = out.getReadPointer (0);
            for (int i = jmax (1, roundToInt (from * sr)); i < jmin (out.getNumSamples(), roundToInt (to * sr)); ++i)
                if (x[i - 1] < 0.0f && x[i] >= 0.0f)
                {
                    const double c = (double) (i - 1) + (double) x[i - 1] / ((double) x[i - 1] - (double) x[i]);
                    if (count++ == 0) first = c;
                    last = c;
                }
            if (count < 2) return 0.0;
            return 69.0 + 12.0 * std::log2 ((double) (count - 1) * sr / (last - first) / 440.0);
        }
        // the wobble of that pitch between two times: half its swing in cents, and how many times a second it goes round
        void wobble (double from, double to, double& cents, double& hz) const
        {
            std::vector<double> cross, when, pitchAt;
            const float* x = out.getReadPointer (0);
            for (int i = jmax (1, roundToInt (from * sr)); i < jmin (out.getNumSamples(), roundToInt (to * sr)); ++i)
                if (x[i - 1] < 0.0f && x[i] >= 0.0f) cross.push_back ((double) (i - 1) + (double) x[i - 1] / ((double) x[i - 1] - (double) x[i]));
            for (size_t k = 0; k + 2 < cross.size(); ++k)             // each pitch over two cycles
            {
                when.push_back (cross[k + 1] / sr);
                pitchAt.push_back (1200.0 * std::log2 (2.0 * sr / (cross[k + 2] - cross[k]) / 440.0));
            }
            cents = hz = 0.0;
            if (pitchAt.size() < 3) return;
            const auto [lo, hi] = std::minmax_element (pitchAt.begin(), pitchAt.end());
            const double mid = 0.5 * (*lo + *hi);
            cents = 0.5 * (*hi - *lo);
            double first = -1.0, last = -1.0;  int count = 0;
            for (size_t k = 1; k < pitchAt.size(); ++k)
                if (pitchAt[k - 1] < mid && pitchAt[k] >= mid) { if (count++ == 0) first = when[k];  last = when[k]; }
            if (count >= 2) hz = (double) (count - 1) / (last - first);
        }
        // how bright the left channel is between two times: the size of its sample-to-sample steps against its level
        float brightness (double from, double to) const
        {
            double d = 0.0, e = 0.0;
            const float* x = out.getReadPointer (0);
            for (int i = jmax (1, roundToInt (from * sr)); i < jmin (out.getNumSamples(), roundToInt (to * sr)); ++i) { const double y = (double) x[i] - x[i - 1];  d += y * y;  e += (double) x[i] * x[i]; }
            return e <= 0.0 ? 0.0f : (float) std::sqrt (d / e);
        }
        bool sameAs (const Stream& o) const
        {
            if (out.getNumSamples() != o.out.getNumSamples()) return false;
            for (int c = 0; c < 2; ++c) if (std::memcmp (out.getReadPointer (c), o.out.getReadPointer (c), (size_t) out.getNumSamples() * sizeof (float)) != 0) return false;
            return true;
        }
    };

    // the keyboard phrase of --keys: what a keyboard and its wheels, pedals and pressure send, and nothing a wind controller does
    void keyboardPhrase (Stream& s)
    {
        s.cc (0.0, 7, 100);  s.cc (0.0, 11, 100);
        s.on (0.20, 60, 100);  s.on (0.25, 64, 90);  s.on (0.30, 67, 80);
        s.cc (0.32, 65, 127);  s.cc (0.32, 5, 64);  s.cc (0.33, 4, 64);
        for (int i = 0; i <= 20; ++i) s.bend (0.35 + 0.01 * i, i <= 10 ? i / 10.0 : (20 - i) / 10.0);
        s.ramp (0.45, 0.65, 1, 0, 127);
        for (int i = 0; i <= 15; ++i) s.at (0.60 + 0.01 * i, MidiMessage::channelPressureChange (1, i * 7));
        s.at (0.76, MidiMessage::aftertouchChange (1, 64, 50));
        s.at (0.80, MidiMessage::channelPressureChange (1, 0));
        s.cc (0.85, 64, 127);
        s.at (0.90, MidiMessage::noteOff (1, 60));  s.at (0.90, MidiMessage::noteOff (1, 64));  s.at (0.92, MidiMessage::noteOff (1, 67));
        s.cc (1.10, 64, 0);
        s.ramp (1.12, 1.20, 1, 127, 0);
        s.on (1.30, 48, 127);  s.on (1.40, 55, 60);  s.at (1.45, MidiMessage::noteOff (1, 48));  s.on (1.55, 52, 110);
        s.bend (1.60, -1.0);  s.bend (1.70, 0.0);
        s.at (1.75, MidiMessage::noteOff (1, 55));  s.at (1.85, MidiMessage::noteOff (1, 52));
        s.on (2.00, 72, 70);  s.cc (2.20, 123, 0);
        s.on (2.25, 36, 100);  s.at (2.40, MidiMessage::noteOff (1, 36));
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

// ---- MAP on Nightjar's own screen ------------------------------------------------------------------------------------------------------
namespace
{
    bool namesParam (const Component& c)                   { return c.getProperties().contains (skweepy::ui::mapParamProperty); }
    String namedParam (const Component& c)                 { return c.getProperties()[skweepy::ui::mapParamProperty].toString(); }
    // shown now: it and everything it sits in, up to the window (there is no desktop window here to ask)
    bool onScreen (const Component& c, const Component& window)
    {
        for (auto* q = &c; q != nullptr; q = q->getParentComponent())
        {
            if (q == &window) return true;
            if (! q->isVisible()) return false;
        }
        return false;
    }
    // the control on the screen now that names this parameter (nullptr: none)
    Component* shownControlFor (Component& window, const String& id, const Component* skip)
    {
        std::vector<Component*> all;
        mapcheck::screen::collect (window, all, skip);
        for (auto* c : all) if (namesParam (*c) && namedParam (*c) == id && onScreen (*c, window) && ! c->getBounds().isEmpty()) return c;
        return nullptr;
    }
    template <typename T> T* findFirst (Component& in)
    {
        for (auto* c : in.getChildren())
        {
            if (auto* t = dynamic_cast<T*> (c)) return t;
            if (auto* t = findFirst<T> (*c)) return t;
        }
        return nullptr;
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

    if (argc >= 3 && String (argv[1]) == "--keys")
    {
        const auto file = File::getCurrentWorkingDirectory().getChildFile (argv[2]);
        file.deleteFile();
        FileOutputStream stream (file);
        if (! stream.openedOk()) { std::cerr << "cannot write " << file.getFullPathName() << std::endl;  return 1; }
        const int n = (int) NjProcessor().getFactoryPresets().size();
        const int first = argc >= 4 ? String (argv[3]).getIntValue() : -1, count = argc >= 5 ? String (argv[4]).getIntValue() : n + 1;
        for (int i = first; i < jmin (n, first + count); ++i)
        {
            NjProcessor p;
            if (i < 0) p.initPatch(); else p.loadFactoryPreset (i);
            Stream s (p);
            keyboardPhrase (s);
            s.run (2.8);
            for (int c = 0; c < 2; ++c) stream.write (s.out.getReadPointer (c), (size_t) s.out.getNumSamples() * sizeof (float));
        }
        stream.flush();
        std::cout << "wrote " << file.getFullPathName() << " (" << stream.getPosition() << " bytes)" << std::endl;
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
        if (std::getenv ("SKWEEPY_SHOT_MAP") != nullptr)                         // the MAP panel, with two routes in its list
        {
            auto& m = p.modMap;
            for (int i = 0; i < m.numOwnSources(); ++i)
                if (m.source (i).name == "LFO 1") m.addModRoute (i, m.indexOf (matrixId (1, 0)), 0.35f);
            m.addMidiRoute (74, m.indexOf ("z_cut1"));
            Player t (p);                                                        // a held chord, so the modulators' meters have something to show
            t.on (48);  t.on (55);  t.run (0.37);
            skweepy::ui::MapButton::openAllIn (*ed);
            // SKWEEPY_SHOT_MAP=drag:<parameter id>: LFO A held over the control of that parameter on the page shown; drop:<id>: let
            // go there. SKWEEPY_SHOT_MAP_AT=x,y moves the card first.
            const String how (std::getenv ("SKWEEPY_SHOT_MAP"));
            if (auto* b = skweepy::ui::MapButton::findIn (*ed))
                if (auto* panel = b->getPanel())
                {
                    if (const char* at = std::getenv ("SKWEEPY_SHOT_MAP_AT"))
                        panel->moveTo ({ String (at).upToFirstOccurrenceOf (",", false, false).getIntValue(), String (at).fromFirstOccurrenceOf (",", false, false).getIntValue() });
                    if (auto* ne = dynamic_cast<NjEditor*> (ed.get())) ne->refreshForTests();
                    if (auto* c = shownControlFor (*ed, how.fromFirstOccurrenceOf (":", false, false), panel))
                    {
                        const auto pt = panel->getParentComponent()->getLocalPoint (c, c->getLocalBounds().getCentre());
                        if (how.startsWith ("drag:")) panel->dragTo (m.numOwnSources(), pt);
                        if (how.startsWith ("drop:")) panel->dropAt (m.numOwnSources(), pt);
                        panel->tick();
                    }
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

    {   // envelopes with more than eight points, and adding and taking out points
        NjProcessor p;
        p.initPatch();
        check (paramIndex ("ea_t15") >= 0 && paramIndex ("em_l15") >= 0 && paramIndex ("ep_c15") >= 0, "every envelope has points up to 15");
        // quiet through points 1-8, loud from point 9: only an envelope that really runs past 8 points gets loud
        setParam (p, "ea_points", 12.0f);  setParam (p, "ea_sus", 11.0f);
        for (int i = 1; i < 12; ++i) { setParam (p, "ea_t" + String (i), 40.0f);  setParam (p, "ea_l" + String (i), i <= 8 ? 0.05f : 1.0f); }
        auto b = hold (p, 60, 0.8);
        const float early = b.getRMSLevel (0, 2400, 9600), late = b.getRMSLevel (0, 28800, 9600);
        std::cout << "      12-point envelope: rms at points 1-6 " << early << ", at points 9-11 " << late << std::endl;
        check (late > early * 8.0f && late > 0.05f, "a 12-point envelope plays through its points past the eighth");
        const float t3 = getParam (p, "ea_t3"), t4 = getParam (p, "ea_t4"), l4 = getParam (p, "ea_l4");
        const bool added = p.insertEnvPoint (0, 100.0f, 0.5f);       // between points 2 (80 ms) and 3 (120 ms)
        check (added && roundToInt (getParam (p, "ea_points")) == 13 && std::abs (getParam (p, "ea_l3") - 0.5f) < 0.01f
               && std::abs (getParam (p, "ea_t3") - 20.0f) < 0.5f && std::abs (getParam (p, "ea_t4") - (t3 - 20.0f)) < 0.5f
               && std::abs (getParam (p, "ea_l5") - l4) < 0.01f && roundToInt (getParam (p, "ea_sus")) == 12, "a point is added in the right place, and the later points keep their times");
        check (p.removeEnvPoint (0, 3) && roundToInt (getParam (p, "ea_points")) == 12 && std::abs (getParam (p, "ea_t3") - t3) < 0.5f
               && std::abs (getParam (p, "ea_t4") - t4) < 0.5f && roundToInt (getParam (p, "ea_sus")) == 11, "taking the point out again puts the envelope back");
        for (int i = 4; i < 16; ++i) p.insertEnvPoint (0, 5000.0f + 100.0f * (float) i, 0.2f);
        check (roundToInt (getParam (p, "ea_points")) == 16 && ! p.insertEnvPoint (0, 9000.0f, 0.2f), "an envelope takes 16 points and no more");
    }

    {   // tempo sync: an envelope's times as if written at 120 BPM
        auto rampLevel = [] (bool sync, double bpm)
        {
            NjProcessor p;
            p.initPatch();
            setParam (p, "ea_points", 2.0f);  setParam (p, "ea_sus", 1.0f);  setParam (p, "ea_l0", 0.0f);  setParam (p, "ea_t1", 1000.0f);  setParam (p, "ea_l1", 1.0f);
            setParam (p, "ea_sync", sync ? 1.0f : 0.0f);
            p.setTransportForTests (bpm, true, 0.0);
            auto b = hold (p, 60, 0.5);
            return b.getRMSLevel (0, 19200, 2400);                   // around 425 ms into a 1 s rise
        };
        const float free = rampLevel (false, 60.0), at60 = rampLevel (true, 60.0), at120 = rampLevel (true, 120.0), at240 = rampLevel (true, 240.0);
        std::cout << "      a 1 s attack at 425 ms: free " << free << ", synced at 60 BPM " << at60 << ", 120 BPM " << at120 << ", 240 BPM " << at240 << std::endl;
        check (std::abs (at120 / free - 1.0f) < 0.02f, "a synced envelope at 120 BPM keeps its written times");
        check (std::abs (free / at60 - 2.0f) < 0.2f && std::abs (at240 / free - 2.0f) < 0.2f, "a synced envelope takes twice as long at 60 BPM, half as long at 240");
    }

    {   // key curves: a level in dB at each of seven keys, on top of the key scaling
        NjProcessor p;
        p.initPatch();
        const float r60 = rmsOf (hold (p, 60, 0.4), 4800), r72 = rmsOf (hold (p, 72, 0.4), 4800);
        setParam (p, keyCurveId (0, 3), -12.0f);                     // key 60 down 12 dB
        const float c60 = rmsOf (hold (p, 60, 0.4), 4800), c66 = rmsOf (hold (p, 66, 0.4), 4800), c72 = rmsOf (hold (p, 72, 0.4), 4800);
        const float r66 = r60 * 0.5f + r72 * 0.5f;
        std::cout << "      key curve -12 dB at key 60: key 60 " << Decibels::gainToDecibels (c60 / r60) << " dB, key 66 " << Decibels::gainToDecibels (c66 / r66)
                  << " dB, key 72 " << Decibels::gainToDecibels (c72 / r72) << " dB" << std::endl;
        check (std::abs (Decibels::gainToDecibels (c60 / r60) + 12.0f) < 0.5f, "the key curve takes 12 dB off at its point");
        check (std::abs (Decibels::gainToDecibels (c66 / r66) + 6.0f) < 1.0f && std::abs (c72 / r72 - 1.0f) < 0.02f, "between the points it slopes, and the next point is untouched");
        check (paramIndex (keyCurveId (5, 6)) >= 0 && paramIndex (keyCurveId (opZ, 0)) >= 0, "every operator has its key curve");
    }

    {   // the arpeggiator's 32 steps
        NjProcessor p;
        p.initPatch();
        setParam (p, "ea_t3", 20.0f);
        setParam (p, "arp_on", 1.0f);  setParam (p, "arp_steps", 32.0f);  setParam (p, "arp_div", 10.0f);  setParam (p, "arp_gate", 0.5f);   // sixteenths: 2 s per 16 steps at 120
        for (int i = 1; i <= 16; ++i) setParam (p, "arp_s" + String (i) + "_on", 0.0f);
        setParam (p, "arp_s24_tr", 12.0f);
        p.setTransportForTests (120.0, true, 0.0);
        Player t (p);
        t.on (60);
        int highest = -1;
        for (int k = 0; k < 90; ++k) { t.run (0.05);  highest = jmax (highest, p.arpStep()); }
        const float first = t.out.getRMSLevel (0, 0, roundToInt (1.9 * sr)), second = t.out.getRMSLevel (0, roundToInt (2.05 * sr), roundToInt (1.8 * sr));
        std::cout << "      arp, steps 1-16 off: rms " << first << ", steps 17-32 " << second << ", highest step " << highest + 1 << std::endl;
        check (highest == 31 && first < 1.0e-4f && second > 0.01f, "the arpeggiator plays 32 steps, each with its own switch");
        check (paramIndex ("arp_s32_tie") >= 0 && paramIndex ("arp_s32_vel") >= 0 && paramIndex ("arp_s32_tr") >= 0, "every step of the 32 has on, velocity, transpose and tie");
    }

    {   // eight effect slots: a delay in the last one
        NjProcessor p;
        p.initPatch();
        Player dry (p);
        dry.on (60);  dry.run (0.2);  dry.off (60);  dry.run (1.0);
        setParam (p, "fx8_type", (float) skweepy::lyre::typeFromId ("delay"));  setParam (p, "fx8_on", 1.0f);  setParam (p, "fx8_mix", 0.6f);
        Player wet (p);
        wet.on (60);  wet.run (0.2);  wet.off (60);  wet.run (1.0);
        std::cout << "      tail after release: dry " << dry.rms (0.5) << ", delay in slot 8 " << wet.rms (0.5) << std::endl;
        check (numFx == 8 && paramIndex ("fx8_f") >= 0 && wet.rms (0.5) > dry.rms (0.5) * 10.0f + 1.0e-4f, "eight effect slots, and the eighth one plays");
    }

    {   // MIDI learn: the next CC takes the parameter; it moves it at once, the parameter follows, and the map is saved
        NjProcessor p;
        p.initPatch();
        const int out = paramIndex ("a_out");
        p.startMidiLearn (out);
        check (p.midiLearnTarget() == out, "MIDI learn waits for a controller");
        Player t (p);
        t.cc (21, 127);  t.run (0.05);
        check (p.paramForCc (21) == out && p.ccForParam (out) == 21 && p.takeLearnt() == 21 && p.midiLearnTarget() == -1, "the next CC is mapped to the parameter");
        t.clear();
        t.cc (21, 0);  t.on (60);  t.run (0.2);
        const float silent = t.rms (0.15);
        p.serviceMidi();
        const float afterService = getParam (p, "a_out");
        t.clear();
        t.cc (21, 127);  t.run (0.2);
        p.serviceMidi();
        std::cout << "      CC 21 on A's output: at 0, rms " << silent << " (parameter " << afterService << "); at 127, rms " << t.rms (0.15) << " (parameter " << getParam (p, "a_out") << ")" << std::endl;
        check (silent < 1.0e-4f && afterService < 0.001f, "a mapped CC moves its parameter in the same block, and the parameter follows");
        check (t.rms (0.15) > 0.02f && getParam (p, "a_out") > 0.999f, "and back up again");
        p.mapCc (74, paramIndex ("z_cut1"));
        MemoryBlock state;
        p.getStateInformation (state);
        NjProcessor q;
        q.setStateInformation (state.getData(), (int) state.getSize());
        check (q.paramForCc (21) == out && q.paramForCc (74) == paramIndex ("z_cut1") && q.paramForCc (1) == -1, "the MIDI map is saved with the song");
        q.forgetMidi (out);
        check (q.paramForCc (21) == -1 && q.paramForCc (74) >= 0, "Forget MIDI drops only that parameter's CC");
        p.startMidiLearn (paramIndex ("z_cut1"));                    // learning takes the parameter away from the CC that had it
        Player u (p);
        u.cc (75, 10);  u.run (0.02);
        check (p.paramForCc (75) == paramIndex ("z_cut1") && p.paramForCc (74) == -1, "a parameter answers to one CC at a time");
    }

    {   // older saved songs: a morph corner from before the new parameters still loads
        NjProcessor p;
        p.initPatch();
        p.storeCorner (0);
        MemoryBlock state;
        p.getStateInformation (state);
        auto xml = AudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize());
        auto corner = StringArray::fromTokens (xml->getStringAttribute ("corner0"), ",", "");
        corner.removeRange (paramIndex ("ea_t8"), corner.size());   // just the parameters the first version had
        xml->setAttribute ("corner0", corner.joinIntoString (","));
        MemoryBlock old;
        AudioProcessor::copyXmlToBinary (*xml, old);
        NjProcessor q;
        q.setStateInformation (old.getData(), (int) old.getSize());
        check (q.cornerStored (0), "a morph corner saved before the new parameters still loads");
    }

    {   // mutate and per-section randomising: only that section changes, and it still plays at a sane level
        NjProcessor p;
        int playable = 0, tries = 0;
        StringArray bad;
        auto tryIt = [&] (const String& what)
        {
            float pk = 0.0f;  bool fin = true;
            const float r = playRiff (p, pk, fin);
            ++tries;
            if (fin && r > 0.003f && pk < 3.0f) ++playable;
            else bad.add (what + " (rms " + String (r, 4) + ", peak " + String (pk, 2) + ")");
        };
        for (int preset : { -1, 4, 50, 90, 128 })
        {
            const String name = preset < 0 ? String ("Init") : p.getFactoryPresets()[(size_t) preset].name;
            for (int sec = 0; sec < NjProcessor::numSections; ++sec)
                for (int seed = 1; seed <= 2; ++seed)
                {
                    if (preset < 0) p.initPatch(); else p.loadFactoryPreset (preset);
                    p.randomiseSection (sec, seed * 31 + sec);
                    tryIt (name + " / " + NjProcessor::sectionNames()[sec] + " " + String (seed));
                }
            for (float amount : { 0.2f, 0.6f, 1.0f })
                for (int seed = 1; seed <= 2; ++seed)
                {
                    if (preset < 0) p.initPatch(); else p.loadFactoryPreset (preset);
                    p.mutate (amount, seed * 17);
                    tryIt (name + " / mutate " + String (amount, 1) + " " + String (seed));
                }
        }
        if (bad.size() > 0) std::cout << "      " << bad.joinIntoString (", ") << std::endl;
        check (playable == tries, "every section randomised and every mutation still plays at a sane level (" + String (playable) + " of " + String (tries) + ")");

        // a section leaves the rest alone
        auto snapshot = [&p] { Values v;  for (const auto& d : paramDefs()) v.push_back (getParam (p, d.id));  return v; };
        auto changed = [] (const Values& a, const Values& b, const String& prefix)
        {
            int n = 0;
            for (size_t i = 0; i < a.size(); ++i) if (paramDefs()[i].id.startsWith (prefix) && std::abs (a[i] - b[i]) > 1.0e-5f) ++n;
            return n;
        };
        p.loadFactoryPreset (4);
        auto before = snapshot();
        p.randomiseSection (NjProcessor::secEffects, 5);
        auto after = snapshot();
        check (changed (before, after, "fx") > 0 && changed (before, after, "m_") == 0 && changed (before, after, "lfo") == 0 && changed (before, after, "eb_") == 0,
               "randomising the effects changes the effects and nothing else");
        before = after;
        p.randomiseSection (NjProcessor::secMatrix, 6);
        after = snapshot();
        check (changed (before, after, "m_") > 0 && changed (before, after, "fx") == 0 && changed (before, after, "lfo") == 0 && changed (before, after, "mod") == 0,
               "randomising the matrix leaves the effects and modulation alone");
        before = after;
        p.randomiseSection (NjProcessor::secModulation, 7);
        after = snapshot();
        check (changed (before, after, "mod") > 0 && changed (before, after, "m_") == 0 && changed (before, after, "fx") == 0 && changed (before, after, "z_") == 0,
               "randomising the modulation leaves the matrix, filters and effects alone");
        p.loadFactoryPreset (50);
        float pk = 0.0f;  bool fin = true;
        const float base = playRiff (p, pk, fin);
        before = snapshot();
        p.mutate (0.2f, 3);
        after = snapshot();
        const float mutated = playRiff (p, pk, fin);
        int moved = 0;  for (size_t i = 0; i < before.size(); ++i) if (std::abs (before[i] - after[i]) > 1.0e-5f) ++moved;
        std::cout << "      mutate 20 %: " << moved << " parameters moved, level " << Decibels::gainToDecibels (mutated / base) << " dB" << std::endl;
        check (moved > 20 && std::abs (Decibels::gainToDecibels (mutated / base)) < 12.0f, "a small mutation moves many knobs a little and keeps the level near");
    }

    {   // the output tap and the spectrum
        NjProcessor p;
        p.initPatch();
        check (p.outputTap().count() == 0, "the output tap starts empty");
        hold (p, 69, 0.3);
        std::vector<float> x (4096);
        const int got = p.outputTap().latest (x.data(), 4096);
        std::vector<float> db;
        spectrumDb (x.data(), 4096, db);
        size_t peak = 1;
        for (size_t k = 1; k < db.size(); ++k) if (db[k] > db[peak]) peak = k;
        const double hz = (double) peak * sr / 4096.0;
        std::cout << "      output tap: " << p.outputTap().count() << " samples written; spectrum peak at " << hz << " Hz, " << db[peak] << " dB" << std::endl;
        check (got == 4096 && p.outputTap().count() >= 14000, "the output tap fills as the plug-in plays");
        check (std::abs (hz - 440.0) < 15.0 && db[peak] > -40.0f && db[peak] < 3.0f, "the spectrum of A4 peaks at 440 Hz");
    }

    {   // MAP: controllers and modulators onto any parameter (operator A's feedback is the one listened to)
        mapcheck::Options o;
        o.param = matrixId (0, 0);
        o.loadPreset = [] (AudioProcessor& p) { static_cast<NjProcessor&> (p).loadFactoryPreset (1); };
        mapcheck::checkMap<NjProcessor> (check, o);
    }

    {   // MAP beside Nightjar's own MIDI learn, presets and morph corners: these work on the knobs, not on the values as heard
        NjProcessor p;
        p.setUserPresetFolder (temp.getChildFile ("map presets"));
        p.initPatch();
        auto& m = p.modMap;
        const int out = paramIndex ("a_out"), cut = paramIndex ("z_cut1");
        setParam (p, "a_out", 0.5f);
        const int route = m.addModRoute (m.numOwnSources(), m.indexOf ("a_out"), 1.0f);     // map LFO A, the whole range
        m.setLfo (0, 3.0f, 0, 0);
        p.mapCc (21, cut);                                                                // Nightjar's own learn, on another knob
        Player t (p);
        t.on (60);
        float lo = 1.0f, hi = 0.0f;
        for (int i = 0; i < 40; ++i) { t.run (0.01);  lo = jmin (lo, m.heardValue (m.indexOf ("a_out")));  hi = jmax (hi, m.heardValue (m.indexOf ("a_out"))); }
        for (int i = 0; i < 100 && std::abs (m.heardValue (m.indexOf ("a_out")) - 0.5f) < 0.2f; ++i) t.run (0.01);   // stop where the LFO has it well away from the knob
        const float heardNow = m.heardValue (m.indexOf ("a_out"));
        std::cout << "      LFO A x 1.00 on a_out at 0.5: heard " << lo << " to " << hi << ", now " << heardNow << "; the parameter " << getParam (p, "a_out") << std::endl;
        check (route >= 0 && lo < 0.1f && hi > 0.9f && std::abs (getParam (p, "a_out") - 0.5f) < 1.0e-6f, "a MAP route swings operator A's output while its knob stays at 0.5");

        check (p.saveUserPreset ("Mapped").wasOk(), "a user preset saves while a route is working");
        p.storeCorner (0);
        MemoryBlock state;
        p.getStateInformation (state);
        const auto xml = AudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize());
        const auto corner = StringArray::fromTokens (xml != nullptr ? xml->getStringAttribute ("corner0") : String(), ",", "");
        setParam (p, "a_out", 0.9f);
        check (p.loadUserPreset ("Mapped") && std::abs (getParam (p, "a_out") - 0.5f) < 1.0e-4f, "the preset holds the knob (0.5), not the value the route had it at (" + String (heardNow, 3) + ")");
        check (corner.size() == (int) paramDefs().size() && std::abs (corner[out].getFloatValue() - 0.5f) < 1.0e-4f, "and so does a morph corner stored then");
        check (m.numRoutes() == 1 && m.route (route).kind == skweepy::map::mod, "loading the preset leaves the route alone");
        p.deleteUserPreset ("Mapped");

        // both kinds of mapping in one saved song
        NjProcessor q;
        q.setStateInformation (state.getData(), (int) state.getSize());
        check (q.paramForCc (21) == cut && q.modMap.numRoutes() == 1 && q.modMap.route (0).param == q.modMap.indexOf ("a_out")
               && std::abs (q.modMap.lfoRate (0) - 3.0f) < 1.0e-6f, "the song brings back Nightjar's own MIDI map and the MAP routes, each as it was");

        // Nightjar's own learn still moves its knob at once and passes it on, with the MAP panel waiting for a touch or not
        t.clear();
        t.cc (21, 127);  t.run (0.02);
        p.serviceMidi();
        const float open = getParam (p, "z_cut1");
        m.setPicking (true);
        t.cc (21, 0);  t.run (0.02);
        p.serviceMidi();
        const int touched = m.takeTouched();
        m.setPicking (false);
        std::cout << "      CC 21 on z_cut1 (Nightjar's own learn): 127 gives " << open << " Hz, 0 gives " << getParam (p, "z_cut1") << " Hz" << std::endl;
        check (open > 19000.0f && getParam (p, "z_cut1") < 25.0f, "a controller learnt the old way still moves its parameter");
        check (touched < 0, "and with the MAP panel waiting for a touch, that move is not taken for the player's hand");
        check (t.finite(), "the sound stays finite through it");

        // the four modulators the MAP panel lists follow their settings: a square LFO, a pitch envelope with a shape (flat in the
        // Init sound), and all of them at rest once no voice sounds
        NjProcessor e;
        e.initPatch();
        setParam (e, "lfo1_wave", 4.0f);
        setParam (e, "ep_l0", -0.8f);  setParam (e, "ep_t1", 300.0f);  setParam (e, "ep_l1", 0.6f);
        auto& me = e.modMap;
        StringArray names;
        for (int i = 0; i < me.numOwnSources(); ++i) names.add (me.source (i).name);
        const int lfo1 = names.indexOf ("LFO 1"), lfo2 = names.indexOf ("LFO 2"), modEnv = names.indexOf ("Mod Envelope"), pitchEnv = names.indexOf ("Pitch Envelope");
        check (names.size() == 4 && lfo1 >= 0 && lfo2 >= 0 && modEnv >= 0 && pitchEnv >= 0, "Nightjar's modulators in the MAP panel: " + names.joinIntoString (", "));
        Player u (e);
        u.on (60);
        float pLo = 9.0f, pHi = -9.0f, mHi = 0.0f;  bool square = true;
        for (int i = 0; i < 100; ++i)
        {
            u.run (0.01);
            pLo = jmin (pLo, me.sourceValue (pitchEnv));  pHi = jmax (pHi, me.sourceValue (pitchEnv));  mHi = jmax (mHi, me.sourceValue (modEnv));
            if (std::abs (std::abs (me.sourceValue (lfo1)) - 1.0f) > 1.0e-6f) square = false;
        }
        std::cout << "      pitch envelope -0.8 to 0.6 in 300 ms: reported " << pLo << " to " << pHi << "; mod envelope up to " << mHi << std::endl;
        check (pLo < -0.7f && pLo >= -0.8f && std::abs (pHi - 0.6f) < 1.0e-4f && mHi > 0.95f && mHi <= 1.0f, "the pitch and mod envelopes report the shape they were given");
        check (square, "LFO 1 set to a square reports -1 or +1 and nothing between");
        u.off (60);  u.run (3.0);
        float rest = 0.0f;
        for (int i = 0; i < 4; ++i) rest = jmax (rest, std::abs (me.sourceValue (i)));
        check (e.activeVoices() == 0 && rest < 1.0e-9f, "with no voice sounding all four are at rest");
    }

    {   // MAP on the screen: the pill, the panel, picking a control, dragging a modulator onto one
        NjProcessor p;
        std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
        mapcheck::checkMapUi (*ed, p.modMap, check);
    }

    {   // MAP and Nightjar's own controls: the knobs and switches of every page, and the pictures (matrix, envelopes, key curve, morph pad)
        std::cout << "---- mapping, on Nightjar's own controls" << std::endl;
        using mapcheck::screen::mouse;
        using mapcheck::screen::Witness;
        const auto say = [] (const String& t) { std::cout << "      " << t << std::endl; };
        NjProcessor p;
        std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
        auto* ne = dynamic_cast<NjEditor*> (ed.get());
        auto* button = skweepy::ui::MapButton::findIn (*ed);
        auto& m = p.modMap;
        check (ne != nullptr && button != nullptr, "Nightjar's editor has the MAP pill");
        if (ne != nullptr && button != nullptr)
        {
            Witness witness;
            for (auto* q : p.getParameters()) q->addListener (&witness);
            const auto press = [] (Component& c, Point<float> at) { c.mouseDown (mouse (c, at, at, false)); };
            const auto pull = [] (Component& c, Point<float> from, Point<float> to) { c.mouseDrag (mouse (c, to, from, true)); };
            const auto release = [] (Component& c, Point<float> from, Point<float> to) { c.mouseUp (mouse (c, to, from, true)); };

            // ---- the panel closed: the pictures work as they always did (the parts a modulator is dropped on let the mouse through)
            {
                ne->showPage (1);
                auto* square = shownControlFor (*ed, matrixId (1, 0), nullptr);
                auto* matrix = square != nullptr ? square->getParentComponent() : nullptr;
                check (square != nullptr && matrix != nullptr && matrix->getComponentAt (square->getBounds().getCentre()) == matrix,
                       "with the MAP panel closed a click on a square of the matrix goes to the matrix itself");
                if (matrix != nullptr)
                {
                    const auto at = square->getBounds().getCentre().toFloat(), to = at.translated (0.0f, -80.0f);
                    witness.reset();
                    press (*matrix, at);  pull (*matrix, at, to);  release (*matrix, at, to);
                    check (std::abs (getParam (p, matrixId (1, 0)) - 0.5f) < 0.01f && witness.begins == 1 && witness.ends == 1 && witness.changed.size() == 1,
                           "and a drag there still sets that square, as one gesture (B to A: " + String (getParam (p, matrixId (1, 0)), 2) + ")");
                    setParam (p, matrixId (1, 0), 0.0f);
                }
                ne->showPage (3);
                ne->selectEnvelope (0);
                auto* point = shownControlFor (*ed, "ea_l1", nullptr);
                auto* view = point != nullptr ? point->getParentComponent() : nullptr;
                check (point != nullptr && view != nullptr && view->getComponentAt (point->getBounds().getCentre()) == view, "the same for an envelope's points");
                if (view != nullptr)
                {
                    const int before = roundToInt (getParam (p, "ea_points"));
                    const auto empty = Point<float> ((float) view->getWidth() - 30.0f, (float) view->getHeight() * 0.5f);
                    view->mouseDoubleClick (mouse (*view, empty, empty, false));
                    check (roundToInt (getParam (p, "ea_points")) == before + 1, "and a double-click on an empty spot of the envelope still adds a point");
                    p.removeEnvPoint (0, before);
                }
            }

            button->open();
            auto* panel = button->getPanel();
            auto* host = panel != nullptr ? panel->getParentComponent() : nullptr;
            check (panel != nullptr && host != nullptr && m.isPicking(), "the MAP panel opens");
            if (panel != nullptr && host != nullptr)
            {
                const int lfoA = m.numOwnSources(), lfoB = lfoA + 1;
                // a point inside a control where a drop finds it: its centre, or (a point of an envelope lies over the middle of a
                // short line) somewhere else inside it. The card is moved out of the way first, as the player would.
                const auto dropPoint = [&] (Component& c, Point<int>& at, bool centreOnly)
                {
                    static const float where[][2] = { { 0.5f, 0.5f }, { 0.5f, 0.25f }, { 0.5f, 0.75f }, { 0.25f, 0.5f }, { 0.75f, 0.5f }, { 0.2f, 0.2f }, { 0.8f, 0.2f },
                                                      { 0.2f, 0.8f }, { 0.8f, 0.8f }, { 0.5f, 0.08f }, { 0.5f, 0.92f }, { 0.08f, 0.5f }, { 0.92f, 0.5f } };
                    for (const auto& w : where)
                    {
                        const auto pt = host->getLocalPoint (&c, Point<int> (roundToInt ((float) c.getWidth() * w[0]), roundToInt ((float) c.getHeight() * w[1])));
                        if (host->getLocalBounds().contains (pt))
                        {
                            if (panel->getBounds().contains (pt))
                                panel->moveTo ({ pt.x > host->getWidth() / 2 ? 4 : host->getWidth(), pt.y > host->getHeight() / 2 ? 4 : host->getHeight() });
                            if (! panel->getBounds().contains (pt) && panel->controlAt (pt) == &c) { at = pt;  return true; }
                        }
                        if (centreOnly) break;
                    }
                    return false;
                };
                const auto values = [&p] { Values v;  for (auto* q : p.getParameters()) v.push_back (q->getValue());  return v; };

                // ---- every control that names a parameter names a real one, whichever operator and envelope is shown
                {
                    int named = 0, noParam = 0;
                    StringArray bad, ids;
                    const auto look = [&]
                    {
                        std::vector<Component*> all;
                        mapcheck::screen::collect (*ed, all, panel);
                        for (auto* c : all)
                        {
                            if (! namesParam (*c)) continue;
                            const auto id = namedParam (*c);
                            if (id.isEmpty()) { ++noParam;  continue; }
                            ++named;
                            ids.addIfNotAlreadyThere (id);
                            if (m.indexOf (id) < 0 || p.apvts.getParameter (id) == nullptr) bad.addIfNotAlreadyThere (id);
                        }
                    };
                    look();
                    const int atOnce = named, noParamAtOnce = noParam;
                    for (int op = 0; op < numOps; ++op) { ne->selectOperator (op);  look(); }
                    for (int e = 0; e < numEnvs; ++e) { ne->selectEnvelope (e);  look(); }
                    ne->selectOperator (0);  ne->selectEnvelope (0);
                    say (String (atOnce) + " controls and parts of pictures name a parameter (" + String (ids.size()) + " different parameters, going through every operator and envelope); "
                         + String (noParamAtOnce) + " say they are no parameter's" + (bad.isEmpty() ? String() : "; NOT parameters: " + bad.joinIntoString (" ")));
                    check (atOnce > 400 && bad.isEmpty(), "every control that names its parameter names a real one (" + String (atOnce) + " controls, " + String (ids.size()) + " parameters)");
                }

                // ---- a modulator dropped at a control's centre makes a route to that control's parameter, and moves nothing
                struct Try { int page, op, env;  String id;  const char* what; };
                const auto dropOn = [&] (const Try& t, int source)
                {
                    ne->showPage (t.page);
                    if (t.op >= 0) ne->selectOperator (t.op);
                    if (t.env >= 0) ne->selectEnvelope (t.env);
                    ne->refreshForTests();
                    auto* c = shownControlFor (*ed, t.id, panel);
                    Point<int> at;
                    if (c == nullptr || ! dropPoint (*c, at, true)) { say (String ("^ ") + t.what + " (" + t.id + "): " + (c == nullptr ? "no control shown" : "its centre is not where a drop finds it"));  return false; }
                    const auto before = values();
                    witness.reset();
                    panel->dragTo (source, at);
                    const bool outlined = panel->outlined() == host->getLocalArea (c, c->getLocalBounds());
                    const int r = panel->dropAt (source, at);
                    const auto v = m.route (r);
                    const bool ok = outlined && r >= 0 && v.kind == skweepy::map::mod && v.source == source && v.param == m.indexOf (t.id) && panel->selectedRoute() == r
                                    && witness.changed.empty() && witness.begins == 0 && before == values();
                    say (String (ok ? "  " : "^ ") + t.what + ": dropped at " + at.toString() + ", \"" + panel->statusText() + "\"");
                    if (r >= 0) m.removeRoute (r);
                    panel->tick();
                    return ok;
                };
                const auto dropAll = [&] (std::initializer_list<Try> tries, int source)
                {
                    int good = 0;
                    for (const auto& t : tries) if (dropOn (t, source)) ++good;
                    return good == (int) tries.size();
                };
                setParam (p, "fx3_type", (float) skweepy::lyre::typeFromId ("delay"));
                check (dropAll ({ { 1, -1, -1, matrixId (1, 0), "a square of the matrix (B to A)" }, { 1, -1, -1, matrixId (7, 7), "its last feedback square (Z to Z)" },
                                  { 1, -1, -1, "c_out", "a square of its OUT column (C)" } }, lfoA),
                       "a modulator dropped on a square of the matrix is connected to that square");
                check (dropAll ({ { 3, -1, 0, "ea_l1", "envelope A, point 1" }, { 3, -1, 0, "ea_c2", "envelope A, the line up to point 2" }, { 3, -1, 0, "ea_t2", "envelope A, the strip under that line" },
                                  { 3, -1, envPitch, "ep_l0", "the pitch envelope, point 0" }, { 3, -1, numEnvs - 1, envPrefix (numEnvs - 1) + "_c1", "the last envelope, its first line" } }, lfoA),
                       "dropped on an envelope: a point takes it for its level, a line for its curve, the strip under the line for its time");
                check (dropAll ({ { 2, 0, -1, keyCurveId (0, 3), "operator A's key curve, its middle key" }, { 2, opZ, -1, keyCurveId (opZ, 0), "Z's key curve, its lowest key" } }, lfoB),
                       "dropped on the key curve: the nearest key takes it, for the operator shown");
                check (dropAll ({ { 0, -1, -1, "morph_x", "the morph pad" }, { 0, -1, -1, "morph_y", "the strip down the pad's side" } }, lfoB),
                       "dropped on the morph pad: left-to-right; on the strip down its side: up-and-down");
                check (dropAll ({ { 0, -1, -1, "easy_bright", "a knob (brightness)" }, { 0, -1, -1, "morph_on", "a switch (MORPH)" }, { 2, 1, -1, "b_ratio", "operator B's ratio" },
                                  { 2, opZ, -1, "z_type1", "a menu (Z's filter 1)" }, { 2, 3, -1, "d_fixed", "operator D's FIXED switch" }, { 3, -1, envPitch, "ep_range", "the pitch envelope's range" },
                                  { 4, -1, -1, "mod3_amt", "a line slider (mod slot 3's amount)" }, { 4, -1, -1, "lfo2_wave", "LFO 2's wave menu" }, { 5, -1, -1, "arp_s5_vel", "arp step 5's velocity" },
                                  { 5, -1, -1, "arp_s20_tie", "arp step 20's tie" }, { 5, -1, -1, "arp_s32_tr", "arp step 32's transpose" }, { 6, -1, -1, "fx3_mix", "effect 3's mix" },
                                  { 6, -1, -1, fxKnobId (2, 0), "effect 3's first knob" }, { 7, -1, -1, "vmode", "the voice mode menu" }, { 7, -1, -1, "glide", "glide" } }, lfoA),
                       "dropped on a knob, a line slider, a menu or a switch of any page: connected, with nothing moved to find its parameter");
                check (dropAll ({ { 6, -1, -1, "fx3_type", "effect 3's name" }, { 6, -1, -1, "fx8_type", "an empty slot's name (effect 8)" } }, lfoB),
                       "dropped on an effect slot's name: what the slot holds");

                // ---- a click on a picture picks the part under the pointer, and moves nothing
                {
                    const auto pick = [&] (const Try& t, Component* target = nullptr)      // target: the picture itself in place of the part that names the parameter
                    {
                        ne->showPage (t.page);
                        if (t.op >= 0) ne->selectOperator (t.op);
                        if (t.env >= 0) ne->selectEnvelope (t.env);
                        ne->refreshForTests();
                        auto* c = target != nullptr ? target : shownControlFor (*ed, t.id, panel);
                        if (c == nullptr) return false;
                        if (panel->litSource() >= 0) panel->clickSource (panel->litSource());      // (no modulator waiting for a control)
                        const auto at = c->getLocalBounds().getCentre().toFloat(), to = at.translated (9.0f, -14.0f);
                        const auto before = values();
                        witness.reset();
                        press (*c, at);
                        panel->tick();
                        const bool picked = panel->pickedParam() == m.indexOf (t.id) && m.isHeld (m.indexOf (t.id));
                        pull (*c, at, to);
                        const bool still = witness.changed.empty();
                        release (*c, at, to);
                        panel->tick();
                        const bool ok = picked && still && witness.begins == witness.ends && before == values();
                        say (String (ok ? "  " : "^ ") + t.what + ": \"" + panel->statusText() + "\"");
                        return ok;
                    };
                    int good = 0, tried = 0;
                    for (const auto& t : { Try { 1, -1, -1, matrixId (2, 4), "a square of the matrix (C to E)" }, Try { 3, -1, 1, "eb_l2", "envelope B, point 2" },
                                           Try { 3, -1, 1, "eb_c1", "envelope B, its first line" }, Try { 3, -1, 1, "eb_t1", "the strip under it" },
                                           Try { 2, 4, -1, keyCurveId (4, 5), "operator E's key curve" }, Try { 0, -1, -1, "morph_y", "the strip down the morph pad's side" } })
                    { ++tried;  if (pick (t)) ++good; }
                    check (good == tried, "with the panel open a press on a part of a picture picks its parameter, and nothing moves (" + String (good) + " of " + String (tried) + ")");
                    ne->showPage (0);
                    check (pick ({ 0, -1, -1, "morph_x", "the morph pad itself" }), "a press on the morph pad picks its left-to-right, and the pad does not jump to the pointer");

                    // the effect slot's name: a click picks what the slot holds, and no menu opens
                    ne->showPage (6);
                    ne->refreshForTests();
                    auto* name = dynamic_cast<Button*> (shownControlFor (*ed, "fx3_type", panel));
                    const auto before = values();
                    if (name != nullptr && name->onClick) name->onClick();
                    panel->tick();
                    const bool noMenu = ! PopupMenu::dismissAllActiveMenus();
                    check (name != nullptr && panel->pickedParam() == m.indexOf ("fx3_type") && noMenu && before == values(), "a click on an effect slot's name picks what the slot holds, and opens no menu");
                    panel->tick();

                    // CLEAR sets 64 squares at once: all of them stay cleared, and none is taken for a pick
                    ne->showPage (1);
                    setParam (p, matrixId (7, 7), 0.6f);  setParam (p, matrixId (0, 1), 0.3f);
                    panel->tick();
                    const int pickedBefore = panel->pickedParam();
                    std::vector<TextButton*> buttons;
                    mapcheck::screen::collect (*ed, buttons, panel);
                    TextButton* clear = nullptr;
                    for (auto* b : buttons) if (b->getButtonText() == "CLEAR" && onScreen (*b, *ed)) clear = b;
                    if (clear != nullptr && clear->onClick) clear->onClick();
                    panel->tick();  panel->tick();
                    float left = 0.0f;
                    for (int a = 0; a < numOps; ++a) for (int b = 0; b < numOps; ++b) left = jmax (left, getParam (p, matrixId (a, b)));
                    check (clear != nullptr && left < 1.0e-6f && panel->pickedParam() == pickedBefore, "CLEAR with the panel open clears every square, and the panel does not take it for a pick");

                    // a double-click on an empty spot of an envelope adds no point while the panel is open (many parameters would move)
                    ne->showPage (3);
                    ne->selectEnvelope (0);
                    ne->refreshForTests();
                    auto* point = shownControlFor (*ed, "ea_l1", panel);
                    auto* view = point != nullptr ? point->getParentComponent() : nullptr;
                    const int points = roundToInt (getParam (p, "ea_points"));
                    if (view != nullptr)
                    {
                        const auto empty = Point<float> ((float) view->getWidth() - 30.0f, (float) view->getHeight() * 0.5f);
                        view->mouseDoubleClick (mouse (*view, empty, empty, false));
                    }
                    check (view != nullptr && roundToInt (getParam (p, "ea_points")) == points, "a double-click on an envelope adds no point while the panel is open");
                }

                // ---- Nightjar's own right-click MIDI learn works as before, with the MAP panel open
                {
                    check (ne->offersMidiLearn ("a_ratio") && ne->offersMidiLearn ("mod3_amt") && ne->offersMidiLearn ("arp_s30_vel") && ne->offersMidiLearn ("fx8_mix") && ne->offersMidiLearn ("easy_bright"),
                           "with the MAP panel open, knobs and sliders still answer a right-click with Nightjar's own MIDI learn");
                    // the right-click that opens the menu is a touch too: the MAP panel has the knob picked, and waits for a controller
                    if (auto* q = p.apvts.getParameter ("b_ratio")) { q->beginChangeGesture();  q->endChangeGesture(); }
                    panel->tick();
                    const bool bothAsked = panel->pickedParam() == m.indexOf ("b_ratio") && m.learning() == m.indexOf ("b_ratio");
                    ne->chooseFromLearnMenu ("b_ratio", 1);
                    const bool waiting = p.midiLearnTarget() == paramIndex ("b_ratio") && m.learning() < 0;
                    Player t (p);
                    t.cc (23, 127);  t.run (0.05);
                    p.serviceMidi();
                    ne->refreshForTests();
                    panel->tick();
                    check (bothAsked && waiting && p.paramForCc (23) == paramIndex ("b_ratio") && m.numRoutes() == 0 && ne->shownMessage().contains ("CC 23"),
                           "MIDI Learn from that menu takes the next controller for itself: the MAP panel stops waiting, and no second route is made (\"" + ne->shownMessage() + "\")");
                    ne->chooseFromLearnMenu ("b_ratio", 2);
                    check (p.paramForCc (23) == -1, "and Forget MIDI drops it again");
                    panel->tick();
                }

                // ---- how many parameters have a control that a drop reaches: every page, every operator and envelope, every effect
                {
                    std::vector<bool> reached ((size_t) m.numParams(), false);
                    int drops = 0, wrong = 0, missed = 0;
                    StringArray trouble;
                    const auto reachNow = [&] (Component* only)                 // only: just the controls inside this one
                    {
                        ne->refreshForTests();
                        std::vector<Component*> all;
                        mapcheck::screen::collect (only != nullptr ? *only : static_cast<Component&> (*ed), all, panel);
                        for (auto* c : all)
                        {
                            const bool named = namesParam (*c);
                            auto* b = dynamic_cast<Button*> (c);
                            const bool usual = dynamic_cast<Slider*> (c) != nullptr || dynamic_cast<ComboBox*> (c) != nullptr
                                               || (b != nullptr && b->getClickingTogglesState() && b->getRadioGroupId() == 0 && dynamic_cast<Slider*> (b->getParentComponent()) == nullptr);
                            if (! (named || usual) || (named && namedParam (*c).isEmpty()) || ! onScreen (*c, *ed) || c->getBounds().isEmpty()) continue;
                            if (named && reached[(size_t) jmax (0, m.indexOf (namedParam (*c)))]) continue;      // (another control already took a drop for it)
                            Point<int> at;
                            if (! dropPoint (*c, at, false)) { if (named) { ++missed;  trouble.addIfNotAlreadyThere (namedParam (*c) + ": shown, and no point of it takes a drop"); }  continue; }
                            const int r = panel->dropAt (lfoB, at);
                            if (r < 0) { if (named) { ++missed;  trouble.addIfNotAlreadyThere (namedParam (*c) + ": a drop made no route"); }  continue; }
                            const int to = m.route (r).param;
                            if (named && to != m.indexOf (namedParam (*c))) { ++wrong;  trouble.addIfNotAlreadyThere (namedParam (*c) + ": the drop went to " + m.paramId (to)); }
                            reached[(size_t) to] = true;
                            ++drops;
                            m.removeRoute (r);
                        }
                    };
                    const auto startValues = values();
                    // the pictures show all they can: 16 points in every envelope, well apart
                    for (int e = 0; e < numEnvs; ++e)
                    {
                        const String pre = envPrefix (e);
                        setParam (p, pre + "_points", (float) envPoints);
                        for (int i = 1; i < envPoints; ++i) setParam (p, pre + "_t" + String (i), 100.0f);
                        for (int i = 0; i < envPoints; ++i) setParam (p, pre + "_l" + String (i), i % 2 == 0 ? 0.25f : 0.8f);
                    }
                    // effects that between them show all six knobs of a slot
                    std::vector<int> kinds;
                    {
                        std::array<bool, skweepy::lyre::numKnobs> have {};
                        for (int t = 1; t < skweepy::lyre::numTypes; ++t)
                        {
                            bool adds = false;
                            for (int k = 0; k < skweepy::lyre::numKnobs; ++k)
                                if (skweepy::lyre::unitInfo (t).k[k].kind != skweepy::lyre::Kind::none && ! have[(size_t) k]) { adds = true;  have[(size_t) k] = true; }
                            if (adds) kinds.push_back (t);
                        }
                    }
                    for (int page = 0; page < NjEditor::pageNames().size(); ++page)
                    {
                        ne->showPage (page);
                        if (page == 2)      for (int op = 0; op < numOps; ++op) { ne->selectOperator (op);  reachNow (nullptr); }
                        else if (page == 3) for (int e = 0; e < numEnvs; ++e) { ne->selectEnvelope (e);  reachNow (nullptr); }
                        else if (page == 6) for (int t : kinds) { for (int f = 0; f < numFx; ++f) setParam (p, "fx" + String (f + 1) + "_type", (float) t);  reachNow (nullptr); }
                        else                reachNow (nullptr);
                    }
                    const int onPages = (int) std::count (reached.begin(), reached.end(), true);
                    // the loudness card's own controls, with the card open beside the MAP card
                    ne->showPage (0);
                    auto* pill = findFirst<skweepy::ui::LoudnessButton> (*ed);
                    if (pill != nullptr) pill->open();
                    auto* card = findFirst<skweepy::ui::LoudnessPanel> (*ed);
                    const bool mapInFront = card != nullptr && host->getIndexOfChildComponent (panel) > host->getIndexOfChildComponent (card);
                    if (card != nullptr) reachNow (card);
                    if (pill != nullptr) pill->close();
                    check (pill != nullptr && card != nullptr && mapInFront, "the loudness card opens beside the MAP card, and the MAP card stays in front (its title bar can be reached)");

                    StringArray none;
                    for (int i = 0; i < m.numParams(); ++i) if (! reached[(size_t) i]) none.add (m.paramId (i));
                    const int n = (int) std::count (reached.begin(), reached.end(), true);
                    say (String (n) + " of " + String (m.numParams()) + " parameters have a control that a drop reaches (" + String (onPages) + " on the eight pages, "
                         + String (n - onPages) + " on the loudness card); " + String (drops) + " drops made");
                    say ("with none: " + (none.isEmpty() ? String ("(every parameter has one)") : none.joinIntoString (" ")));
                    for (int i = 0; i < jmin (10, trouble.size()); ++i) say ("^ " + trouble[i]);
                    check (wrong == 0 && missed == 0, "every control shown that names a parameter takes a drop, for that parameter (" + String (missed) + " take none, " + String (wrong) + " go elsewhere)");
                    check (none.isEmpty(), String (n) + " of " + String (m.numParams()) + " parameters have a control that a drop reaches");

                    // and all those drops moved nothing: put the envelopes and effects back, and every parameter is where it started
                    for (int i = 0; i < p.getParameters().size(); ++i)
                        if (auto* q = dynamic_cast<RangedAudioParameter*> (p.getParameters()[i]))
                            if (std::abs (q->getValue() - startValues[(size_t) i]) > 0.0f && (q->paramID.startsWith ("e") || q->paramID.startsWith ("fx")))
                                q->setValueNotifyingHost (startValues[(size_t) i]);
                    int moved = 0;
                    const auto now = values();
                    for (size_t i = 0; i < now.size(); ++i) if (std::abs (now[i] - startValues[i]) > 1.0e-6f) ++moved;
                    check (moved == 0 && m.numRoutes() == 0, "after all those drops no parameter has moved and no route is left (" + String (moved) + " moved)");
                }
            }
            button->close();
            check (! m.isPicking(), "the MAP panel closes");
            for (auto* q : p.getParameters()) q->removeListener (&witness);
        }
    }

    {   // A wind controller, as a factory-default NuRAD sends it (docs/NURAD.md): breath as CC 2 every 6 ms, rising from 20 ms
        // before the note-on; a slur as the new note-on and the old note-off 2 ms later; note-off as a note-on with velocity 0;
        // the bite as CC 65 = 127 then CC 5; the lip sensor as CC 1. Nothing is set up first: Wind = Auto, as the plug-in opens.
        std::cout << "---- NuRAD" << std::endl;
        const auto say = [] (const String& t) { std::cout << "      " << t << std::endl; };
        // a plain sine at a steady level with nothing wandering, so that level and pitch can be measured
        const auto plain = [] (NjProcessor& p) { p.initPatch();  setParam (p, "drift", 0.0f);  setParam (p, "ea_l2", 1.0f); };

        {   // breath is found at once, and is the loudness
            NjProcessor p;
            plain (p);
            check (std::abs (getParam (p, "wind")) < 0.5f && std::abs (getParam (p, "bend") - 2.0f) < 1.0e-6f, "out of the box: Wind Controller is Auto and the bend range is 2 semitones");
            Stream s (p);
            s.tongue (0.10, 60, 127);
            s.run (0.09);
            const bool foundBeforeNote = p.windPlaying();
            s.ramp (0.50, 0.56, 2, 127, 40);
            s.ramp (1.00, 1.06, 2, 40, 0);                           // the breath at nothing, the key still down
            s.on (1.50, 64, 90);  s.off (1.502, 60);                 // and a new note with no breath at all
            s.run (1.91);
            const int voicesAtNoBreath = p.activeVoices();
            s.ramp (2.00, 2.03, 2, 0, 127);
            s.run (0.5);
            NjProcessor k;
            plain (k);
            Stream key (k);
            key.on (0.10, 60, 90);
            key.run (0.5);
            const float full = s.rms (0.3, 0.5), soft = s.rms (0.7, 1.0), none = s.rms (1.2, 2.0), back = s.rms (2.2, 2.5), fromKeys = key.rms (0.3, 0.5);
            say ("breath 127: rms " + String (full, 4) + "; 40: " + String (soft, 4) + " (" + String (soft / full, 3) + " of it; 40/127 is " + String (40.0 / 127.0, 3)
                 + "); 0: " + String (none, 6) + "; 127 again: " + String (back, 4) + "; the same key from a keyboard: " + String (fromKeys, 4));
            check (foundBeforeNote, "the breath (CC 2) is found with its first message, before the first note");
            check (full > 0.02f && std::abs (soft / full - 40.0f / 127.0f) < 0.02f, "the level follows the breath: breath 40 gives 40/127 of the level at 127");
            check (none < 1.0e-4f && voicesAtNoBreath == 1, "no breath is silence, with the key down and through a new note-on (the voice plays on, unheard)");
            check (std::abs (back / full - 1.0f) < 0.02f && std::abs (full / fromKeys - 1.0f) < 0.02f, "full breath brings the level back, the same as that key from a keyboard");
            // the steps of the breath controller are smoothed: no sample-to-sample jump beyond what the sine itself makes
            float jump = 0.0f, sineStep = 0.0f;
            for (int i = roundToInt (0.3 * sr); i < roundToInt (0.5 * sr); ++i) sineStep = jmax (sineStep, std::abs (s.out.getSample (0, i) - s.out.getSample (0, i - 1)));
            for (int i = roundToInt (0.5 * sr); i < roundToInt (0.6 * sr); ++i) jump = jmax (jump, std::abs (s.out.getSample (0, i) - s.out.getSample (0, i - 1)));
            say ("largest sample-to-sample step: " + String (sineStep, 5) + " at a steady breath, " + String (jump, 5) + " while it falls from 127 to 40 in 60 ms");
            check (jump <= sineStep * 1.02f, "the breath is smoothed: its steps are not in the sound");
            // velocity still does what the sound says
            NjProcessor v;
            plain (v);
            Stream vs (v);
            vs.tongue (0.10, 60, 127, 120);  vs.stop (0.50, 60, 127);  vs.tongue (0.70, 60, 127, 30);
            vs.run (1.1);
            say ("velocity 120: rms " + String (vs.rms (0.3, 0.45), 4) + "; velocity 30: " + String (vs.rms (0.9, 1.05), 4));
            check (vs.rms (0.9, 1.05) < vs.rms (0.3, 0.45) * 0.8f, "a note's velocity still works as the sound uses it");
            // 14-bit breath: the fine byte on CC 34 is part of the value
            NjProcessor h;
            plain (h);
            Stream hs (h);
            hs.tongue (0.10, 60, 64);
            hs.cc (0.40, 2, 64);  hs.cc (0.40, 34, 0);
            hs.cc (0.70, 2, 64);  hs.cc (0.70, 34, 127);
            hs.run (1.0);
            const float coarse = hs.rms (0.2, 0.4), fine0 = hs.rms (0.5, 0.7), fine127 = hs.rms (0.8, 1.0);
            say ("14-bit breath: CC 2 = 64 alone rms " + String (coarse, 5) + "; with CC 34 = 0 " + String (fine0, 5) + "; with CC 34 = 127 " + String (fine127, 5)
                 + " (" + String (fine127 / fine0, 4) + " of that; 8319/8192 is " + String (8319.0 / 8192.0, 4) + ")");
            check (std::abs (fine127 / fine0 - 8319.0f / 8192.0f) < 0.003f && std::abs (coarse / fine0 - (64.0f / 127.0f) / (8192.0f / 16383.0f)) < 0.003f, "14-bit breath is understood: the fine byte (CC 34) moves the level by its share");
        }

        {   // one legato line: a tongued note attacks, a slur does not, whatever the voice mode
            bool attacks = true, slurs = true, oneVoice = true, pitches = true, releases = true;
            for (int mode = 0; mode < 3; ++mode)
            {
                NjProcessor p;
                plain (p);
                setParam (p, "ea_t1", 80.0f);                        // an attack long enough to see
                setParam (p, "vmode", (float) mode);
                Stream s (p);
                s.tongue (0.10, 60, 127);
                s.slur (0.60, 60, 67);
                s.stop (1.10, 67, 127);
                s.tongue (1.30, 64, 127);
                s.run (0.2);
                int lo = 99, hi = 0;
                for (int i = 0; i < 85; ++i) { s.run (0.01);  lo = jmin (lo, p.activeVoices());  hi = jmax (hi, p.activeVoices()); }   // 0.2 s to 1.05 s
                s.run (0.75);
                const float steady = s.rms (0.4, 0.575), first = s.rms (0.10, 0.12), again = s.rms (1.30, 1.32), steady2 = s.rms (1.6, 1.8);
                float dip = 1.0f, burst = 1.0f;                      // the level across the slur, in 25 ms stretches, against the level before it
                for (double t = 0.575; t < 0.75; t += 0.025) { const float r = s.rms (t, t + 0.025) / steady;  dip = jmin (dip, r);  burst = jmax (burst, r); }
                const double before = s.pitch (0.4, 0.595), atOnce = s.pitch (0.605, 0.63), after = s.pitch (0.65, 1.0);
                const float tail = s.rms (1.17, 1.28);
                say (String ("voice mode ") + (mode == 0 ? "Poly" : mode == 1 ? "Mono" : "Legato") + ": first 20 ms of a tongued note " + String (first / steady, 3) + " of the steady level (again: "
                     + String (again / steady2, 3) + "); across the slur " + String (dip, 3) + " to " + String (burst, 3) + "; voices " + String (lo) + " to " + String (hi)
                     + "; pitch " + String (before, 3) + " -> " + String (atOnce, 3) + " (5 to 30 ms after) -> " + String (after, 3) + "; 70 ms after the breath stopped rms " + String (tail, 6));
                attacks = attacks && first < steady * 0.35f && again < steady2 * 0.35f;
                slurs = slurs && dip > 0.9f && burst < 1.1f;
                oneVoice = oneVoice && lo == 1 && hi == 1;
                pitches = pitches && std::abs (before - 60.0) < 0.02 && std::abs (atOnce - 67.0) < 0.05 && std::abs (after - 67.0) < 0.02;
                releases = releases && tail < 1.0e-4f;
            }
            check (attacks, "a tongued note has its attack (the first 20 ms of an 80 ms attack stay under 35 % of the steady level)");
            check (slurs, "a slur does not attack again: the level across it stays within 10 % of the level before, in Poly, Mono and Legato");
            check (oneVoice, "the line is one voice all the way through the slur, whatever the sound's voice mode");
            check (pitches, "the slur moves the pitch to the new note at once (60 to 67, within 0.05 semitones 5 ms later)");
            check (releases, "the breath stopping releases the note");

            NjProcessor u;                                           // unison: the line is one note of three voices, and stays that
            plain (u);
            setParam (u, "unison", 3.0f);
            Stream s (u);
            s.tongue (0.10, 60, 127);  s.slur (0.40, 60, 65);  s.slur (0.70, 65, 62);
            s.run (0.35);  const int v0 = u.activeVoices();
            s.run (0.30);  const int v1 = u.activeVoices();
            s.run (0.30);
            check (v0 == 3 && v1 == 3 && u.activeVoices() == 3, "with unison 3 the line is three voices, through two slurs (" + String (v0) + ", " + String (v1) + ", " + String (u.activeVoices()) + ")");

            NjProcessor f;                                           // velocity fixed on the NuRAD: the note-on comes before the breath
            plain (f);
            Stream fs (f);
            fs.on (0.10, 60, 100);  fs.ramp (0.104, 0.134, 2, 1, 127);  fs.slur (0.50, 60, 64);
            fs.run (0.45);  const int w0 = f.activeVoices();
            fs.run (0.35);
            check (f.windPlaying() && w0 == 1 && f.activeVoices() == 1 && std::abs (fs.pitch (0.55, 0.8) - 64.0) < 0.02 && fs.rms (0.3, 0.45) > 0.02f,
                   "a note that started just before its breath was found carries on as the wind line: one voice, and it slurs");
        }

        {   // the bite (CC 65 on, CC 5 = pressure) glides the slurs
            NjProcessor p;
            plain (p);
            Stream s (p);
            s.tongue (0.10, 60, 127);
            s.bite (0.40, 127);
            s.slur (0.60, 60, 72);                                   // bitten hard: 250 ms
            s.bite (1.90, 0);
            s.slur (2.10, 72, 60);                                   // not bitten
            s.bite (2.40, 64);
            s.slur (2.60, 60, 72);                                   // bitten half as hard
            s.run (3.2);
            const double hard = s.pitch (0.65, 0.70), hardEnd = s.pitch (1.7, 1.9), none = s.pitch (2.105, 2.13), half = s.pitch (2.65, 2.70);
            say ("slur 60 to 72 with the bite at 127 (250 ms): pitch " + String (hard, 2) + " from 50 to 100 ms in (20 to 40 % of the time), " + String (hardEnd, 2)
                 + " after 1.1 s; bite at 64 (126 ms): " + String (half, 2) + " at the same point; slur back with no bite: " + String (none, 2) + " from 5 to 30 ms in");
            check (hard > 60.5 && hard < 71.5 && std::abs (hardEnd - 72.0) < 0.2, "with the bite on, 20 to 40 % of the way through the glide time the pitch is between the two notes");
            check (std::abs (none - 60.0) < 0.05, "with the bite off, the pitch is on the new note at once");
            check (half > hard + 1.0 && half < 71.5, "a harder bite is a longer glide");

            NjProcessor q;                                           // a sound that glides by itself keeps its own glide, bitten or not
            plain (q);
            setParam (q, "glide", 200.0f);
            Stream g (q);
            g.tongue (0.10, 60, 127);
            g.slur (0.60, 60, 72);
            g.slur (1.60, 72, 60);
            g.bite (2.40, 20);
            g.slur (2.60, 60, 72);
            g.run (3.2);
            const double own = g.pitch (0.65, 0.70), bitten = g.pitch (2.65, 2.70);
            say ("a sound with a 200 ms glide of its own: " + String (own, 2) + " from 50 to 100 ms into a slur with no bite, " + String (bitten, 2) + " with a light bite");
            check (own > 60.5 && own < 71.5 && std::abs (own - bitten) < 0.3, "a sound with a glide of its own glides its slurs with no bite, and a light bite does not shorten it");
        }

        {   // the lip sensor (CC 1, or CC 4 on older firmware) is vibrato; pitch bend is 2 semitones
            for (int lipCc : { 1, 4 })
            {
                NjProcessor p;
                plain (p);
                Stream s (p);
                s.tongue (0.10, 69, 127);
                s.cc (0.30, lipCc, 127);
                s.cc (2.60, lipCc, 64);
                s.cc (4.60, lipCc, 0);
                s.run (5.6);
                double cents = 0.0, hz = 0.0, halfCents = 0.0, halfHz = 0.0, restCents = 0.0, restHz = 0.0, before = 0.0;
                s.wobble (0.15, 0.3, before, restHz);
                s.wobble (0.5, 2.5, cents, hz);
                s.wobble (2.8, 4.5, halfCents, halfHz);
                s.wobble (4.9, 5.6, restCents, restHz);
                say ("lip on CC " + String (lipCc) + " at 127: the pitch swings +/-" + String (cents, 1) + " cents, " + String (hz, 2) + " times a second; at 64: +/-" + String (halfCents, 1)
                     + " cents; at 0: +/-" + String (restCents, 2) + " cents (before the lip was touched: " + String (before, 2) + ")");
                check (std::abs (cents - 35.0) < 3.0 && std::abs (hz - 5.5) < 0.2, "the lip sensor (CC " + String (lipCc) + ") at full is a vibrato of about 35 cents either way, 5.5 times a second");
                check (std::abs (halfCents - 17.6) < 2.0 && restCents < 1.0 && before < 1.0, "half the lip is half the depth, and no lip is no vibrato");
            }
            NjProcessor p;
            plain (p);
            Stream s (p);
            s.tongue (0.10, 69, 127);
            s.bend (0.40, 1.0);  s.bend (0.80, -1.0);  s.bend (1.20, 0.0);
            s.run (1.5);
            say ("pitch bend: none " + String (s.pitch (0.2, 0.39), 3) + ", full up " + String (s.pitch (0.45, 0.79), 3) + ", full down " + String (s.pitch (0.85, 1.19), 3));
            check (std::abs (s.pitch (0.45, 0.79) - 71.0) < 0.02 && std::abs (s.pitch (0.85, 1.19) - 67.0) < 0.02 && std::abs (s.pitch (1.25, 1.5) - 69.0) < 0.02, "pitch bend full up is +2 semitones, full down -2");
        }

        {   // the NuRAD's housekeeping: CC 7 = 100 and CC 11 = 127 after its menus, CC 123 as its panic
            const auto phrase = [&plain] (NjProcessor& p, bool menu)
            {
                plain (p);
                setParam (p, "mod1_src", (float) srcExpr);  setParam (p, "mod1_dst", (float) dstAmp);  setParam (p, "mod1_amt", -0.8f);   // a sound that listens to CC 11
                auto s = std::make_unique<Stream> (p);
                s->tongue (0.10, 60, 100);
                if (menu) { s->cc (0.30, 7, 100);  s->cc (0.30, 11, 127); }
                s->run (0.6);
                return s;
            };
            NjProcessor a, b, c;
            const auto without = phrase (a, false), with = phrase (b, true);
            say ("a sound whose volume CC 11 turns down: rms " + String (without->rms (0.35, 0.6), 4) + ", and after CC 7 = 100 and CC 11 = 127: " + String (with->rms (0.35, 0.6), 4));
            check (without->rms (0.35, 0.6) > 0.02f && with->sameAs (*without), "CC 7 = 100 and CC 11 = 127 change nothing while the breath is CC 2 (the output is the same, bit for bit)");
            plain (c);
            Stream s (c);
            s.tongue (0.10, 60, 127);
            s.cc (0.50, 123, 0);
            for (int n = 0; n < 128; ++n) s.off (0.50, n);           // (the NuRAD follows it with a note-off for every note)
            s.run (0.52);
            const int voicesAfterPanic = c.activeVoices();
            s.tongue (0.90, 62, 127);
            s.run (0.6);
            say ("CC 123: rms before " + String (s.rms (0.3, 0.5), 4) + ", after " + String (s.rms (0.51, 0.85), 6) + ", " + String (voicesAfterPanic) + " voices; the next tongued note: " + String (s.rms (1.0, 1.1), 4));
            check (s.rms (0.3, 0.5) > 0.02f && s.rms (0.51, 0.85) < 1.0e-6f && voicesAfterPanic == 0, "CC 123 (the NuRAD's panic) stops everything");
            check (s.rms (1.0, 1.1) > 0.02f && c.activeVoices() == 1, "and the next tongued note plays");
        }

        {   // breath on another controller: CC 11 is found after two tongued notes, and the Breath mod source follows it
            NjProcessor p;
            plain (p);
            setParam (p, "mod1_src", (float) srcBreath);  setParam (p, "mod1_dst", (float) dstPitch);  setParam (p, "mod1_amt", 0.25f);   // the breath, up to 6 semitones of pitch
            Stream s (p);
            s.tongue (0.10, 60, 100, 90, 11);  s.stop (0.40, 60, 100, 11);
            s.run (0.55);
            const bool first = p.windPlaying();
            s.tongue (0.60, 62, 127, 90, 11);
            s.run (0.30);
            const bool second = p.windPlaying();
            s.ramp (0.90, 0.95, 11, 127, 40);
            s.ramp (1.30, 1.35, 11, 40, 0);
            s.run (0.85);
            const float full = s.rms (0.7, 0.88), soft = s.rms (1.05, 1.28), none = s.rms (1.45, 1.7);
            const double pitchFull = s.pitch (0.7, 0.88), pitchSoft = s.pitch (1.05, 1.28);
            say ("breath on CC 11: found after the first note " + String (first ? "yes" : "no") + ", after the second " + String (second ? "yes" : "no") + "; rms at 127 " + String (full, 4)
                 + ", at 40 " + String (soft, 4) + ", at 0 " + String (none, 6) + "; Breath on pitch (6 semitones): " + String (pitchFull - 62.0, 2) + " at 127, " + String (pitchSoft - 62.0, 2) + " at 40");
            check (! first && s.rms (0.2, 0.38) > 0.02f, "one tongued note with CC 11 moving is not yet a wind controller: it plays like a keyboard");
            check (second && std::abs (soft / full - 40.0f / 127.0f) < 0.03f && none < 1.0e-4f, "breath on CC 11 is found after two tongued notes, and is then the loudness");
            check (std::abs (pitchFull - 68.0) < 0.05 && std::abs (pitchSoft - (62.0 + 6.0 * 40.0 / 127.0)) < 0.05, "the mod matrix's Breath (CC 2) source carries the breath that was found, here on CC 11");
        }

        {   // breath brightens: less breath is less FM, and a lower cutoff where Z filters
            const auto bright = [&plain] (float amount, int breath, bool throughZ)
            {
                NjProcessor p;
                plain (p);
                setParam (p, "b_on", 1.0f);  setParam (p, matrixId (1, 0), 0.6f);  setParam (p, "b_ratio", 3.0f);
                if (throughZ)
                {
                    setParam (p, "a_out", 0.0f);  setParam (p, "z_on", 1.0f);  setParam (p, "z_out", 1.0f);  setParam (p, matrixId (0, 7), 1.0f);
                    setParam (p, "z_type1", 1.0f);  setParam (p, "z_cut1", 3000.0f);  setParam (p, matrixId (1, 0), 0.0f);  setParam (p, matrixId (0, 0), 0.9f);
                }
                setParam (p, "wind_bright", amount);
                Stream s (p);
                if (breath >= 0) s.tongue (0.10, 60, breath);  else s.on (0.10, 60, 90);
                s.run (0.6);
                return s.brightness (0.3, 0.6);
            };
            const float keys = bright (0.5f, -1, false), full = bright (0.5f, 127, false), softOff = bright (0.0f, 50, false), softDef = bright (0.5f, 50, false), softAll = bright (1.0f, 50, false);
            say ("FM brightness: from a keyboard " + String (keys, 4) + "; breath 127 " + String (full, 4) + "; breath 50 with Breath Brightness at 0 " + String (softOff, 4)
                 + ", at 50 % (the default) " + String (softDef, 4) + ", at 100 % " + String (softAll, 4));
            check (std::abs (full / keys - 1.0f) < 0.01f && std::abs (softOff / keys - 1.0f) < 0.01f, "at full breath the sound is as bright as from a keyboard; with Breath Brightness at 0 breath is loudness only");
            check (softDef < keys * 0.85f && softAll < softDef * 0.85f, "a softer breath is a darker sound (less FM), by the Breath Brightness amount");
            const float zFull = bright (0.5f, 127, true), zOff = bright (0.0f, 50, true), zDef = bright (0.5f, 50, true);
            say ("through Z's low pass: breath 127 " + String (zFull, 4) + "; breath 50 with Breath Brightness at 0 " + String (zOff, 4) + ", at 50 % " + String (zDef, 4));
            check (zDef < zOff * 0.85f && std::abs (zOff / zFull - 1.0f) < 0.02f, "where the sound goes through Z's filter, a softer breath closes it");
            NjProcessor fresh;
            check (std::abs (getParam (fresh, "wind_bright") - 0.5f) < 1.0e-6f, "Breath Brightness starts at 50 %");
        }

        {   // the arpeggiator under a wind controller: the line's note is its held note, and breath is still the loudness
            NjProcessor p;
            plain (p);
            setParam (p, "ea_t3", 30.0f);
            setParam (p, "arp_on", 1.0f);  setParam (p, "arp_gate", 0.4f);  setParam (p, "arp_oct", 2.0f);
            p.setTransportForTests (120.0, true, 0.0);
            Stream s (p);
            s.tongue (0.10, 60, 127);
            s.ramp (1.00, 1.03, 2, 127, 0);
            s.ramp (1.50, 1.53, 2, 0, 127);
            s.slur (2.00, 60, 67);
            s.stop (3.00, 67, 127);
            int steps = 0, last = -1;
            for (int k = 0; k < 20; ++k) { s.run (0.05);  if (p.arpStep() != last) { ++steps;  last = p.arpStep(); } }      // the first second
            s.run (1.7);
            const double low = s.pitch (1.63, 1.67), slurred = s.pitch (2.63, 2.67);     // each inside one step (a step every 125 ms, sounding for 50)
            s.run (0.9);
            say ("arp on: " + String (steps) + " steps in the first second, rms " + String (s.rms (0.2, 1.0), 4) + "; breath at 0: " + String (s.rms (1.1, 1.5), 6) + "; a step of the first note "
                 + String (low, 2) + ", after a slur to 67 " + String (slurred, 2) + "; 0.6 s after the breath stopped: step " + String (p.arpStep()) + ", " + String (p.activeVoices()) + " voices");
            check (steps >= 6 && s.rms (0.2, 1.0) > 0.01f, "with the arpeggiator on, the wind line's note is arpeggiated as a held key is");
            check (s.rms (1.1, 1.5) < 1.0e-4f && s.rms (1.6, 2.0) > 0.01f, "and breath is still the loudness");
            check ((std::abs (low - 60.0) < 0.05 || std::abs (low - 72.0) < 0.05) && (std::abs (slurred - 67.0) < 0.05 || std::abs (slurred - 79.0) < 0.05), "a slur changes the note it arpeggiates");
            check (p.arpStep() == -1 && p.activeVoices() == 0, "the breath stopping stops the arpeggiator");
        }

        {   // Wind = Off: a keyboard again. Wind = On: a wind controller is expected before any breath comes.
            const auto nuradPhrase = [] (Stream& s, bool breath)
            {
                if (breath) s.ramp (0.08, 0.11, 2, 1, 30);           // a little breath: found, and then nothing more
                s.on (0.10, 60, 90);
                if (breath) s.cc (0.12, 2, 0);
                s.on (0.50, 67, 90);  s.off (0.502, 60);             // a slur
                s.off (0.90, 67);
            };
            NjProcessor off, keys, on;
            plain (off);  plain (keys);  plain (on);
            setParam (off, "ea_t3", 600.0f);  setParam (keys, "ea_t3", 600.0f);         // a long release, so the two notes of the slur overlap
            setParam (off, "wind", 1.0f);
            Stream a (off), b (keys);
            nuradPhrase (a, true);  nuradPhrase (b, false);
            a.run (0.3);
            const bool offNow = ! off.windPlaying();
            a.run (0.22);  const int overlap = off.activeVoices();
            a.run (0.68);
            b.run (1.2);
            say ("Wind = Off, a NuRAD's notes with its breath at 0: rms " + String (a.rms (0.2, 0.9), 4) + ", " + String (overlap) + " voices just after the slur");
            check (offNow && a.rms (0.2, 0.9) > 0.02f && overlap == 2, "Wind = Off: the same stream plays like a keyboard (the notes sound without breath, each with its own voice)");
            check (a.sameAs (b), "and exactly like one: the output is the same, bit for bit, as those notes with no breath data at all");

            setParam (on, "wind", 2.0f);
            Stream c (on);
            nuradPhrase (c, false);
            c.tongue (1.30, 64, 127);
            c.run (0.3);
            const bool onNow = on.windPlaying();
            c.run (1.4);
            say ("Wind = On: notes with no breath data rms " + String (c.rms (0.1, 1.2), 6) + "; a tongued note after them " + String (c.rms (1.4, 1.7), 4));
            check (onNow && c.rms (0.1, 1.2) < 1.0e-4f && c.rms (1.4, 1.7) > 0.02f, "Wind = On: silent until breath comes, then breath is the loudness");

            // the switch is the player's, not the sound's: a preset leaves it alone
            off.loadFactoryPreset (3);
            off.initPatch();
            check (std::abs (getParam (off, "wind") - 1.0f) < 1.0e-6f, "loading a preset leaves the Wind Controller switch where the player put it");
        }

        {   // Wind = Auto and no breath data: a keyboard, a piano roll. Nothing may change.
            // (Against an older build: run --keys there and here and compare the two files.)
            int same = 0, tried = 0, windSeen = 0;
            for (int preset : { -1, 0, 20, 40, 60, 84, 100, 120, 140 })
            {
                NjProcessor a, b;
                if (preset < 0) { a.initPatch();  b.initPatch(); } else { a.loadFactoryPreset (preset);  b.loadFactoryPreset (preset); }
                setParam (b, "wind", 1.0f);
                Stream sa (a), sb (b);
                keyboardPhrase (sa);  keyboardPhrase (sb);
                sa.run (2.8);  sb.run (2.8);
                ++tried;
                if (sa.sameAs (sb) && sa.peak (0.0, 2.8) > 0.01f) ++same;
                if (a.windPlaying()) ++windSeen;
            }
            check (same == tried && windSeen == 0, "Wind = Auto with no breath data: a keyboard phrase (chords, wheel, bend, pedal, pressure) comes out the same, bit for bit, as with Wind = Off ("
                                                   + String (same) + " of " + String (tried) + " sounds)");
        }

        {   // Nightjar's own MIDI learn beside it: a learnt controller goes to its parameter, and only there
            NjProcessor p;
            plain (p);
            p.mapCc (21, paramIndex ("a_out"));
            Stream s (p);
            s.tongue (0.10, 60, 127);
            s.cc (0.40, 21, 0);
            s.run (0.7);
            p.serviceMidi();
            const float learnt = getParam (p, "a_out");
            say ("CC 21 learnt to A's output, sent as 0 under a wind line: rms before " + String (s.rms (0.2, 0.4), 4) + ", after " + String (s.rms (0.45, 0.7), 6) + ", the parameter " + String (learnt, 3));
            check (p.windPlaying() && s.rms (0.2, 0.4) > 0.02f && s.rms (0.45, 0.7) < 1.0e-4f && learnt < 0.001f, "while a wind controller plays, a learnt CC still moves its parameter");
            NjProcessor q;
            plain (q);
            q.mapCc (2, paramIndex ("z_cut1"));                      // CC 2 itself given to a knob: it is that knob's, not the breath
            Stream t (q);
            t.tongue (0.10, 60, 127);
            t.run (0.5);
            q.serviceMidi();
            check (! q.windPlaying() && getParam (q, "z_cut1") > 19000.0f && t.rms (0.2, 0.5) > 0.02f, "a CC learnt to a parameter is that parameter's alone: CC 2 learnt to a knob moves the knob and is not taken for breath");
        }

        {   // a long phrase by chance: tongued notes, slurs, bites, the lip, the pedal, panics, and under it the arpeggiator, the
            // voice mode and the Wind switch flipped. Whatever happens, once the breath has stopped nothing is left sounding.
            int hung = 0, bad = 0;
            float loudest = 0.0f;
            for (int seed = 1; seed <= 6; ++seed)
            {
                NjProcessor p;
                plain (p);
                Stream s (p);
                Random r (seed * 7919);
                double t = 0.05;
                int note = -1, windSetting = 0;
                for (int i = 0; i < 300; ++i)
                {
                    const int what = r.nextInt (20), level = 20 + r.nextInt (108);
                    if (note < 0)        { t += 0.02;  note = 48 + r.nextInt (30);  s.tongue (t, note, level, 40 + r.nextInt (88)); }
                    else if (what < 8)   { const int to = 48 + r.nextInt (30);  if (to != note) { s.slur (t, note, to, 40 + r.nextInt (88));  note = to; } }
                    else if (what < 11)  { t += 0.02;  s.stop (t, note, level);  note = -1; }
                    else if (what == 11) s.bite (t, r.nextInt (128));
                    else if (what == 12) s.cc (t, r.nextBool() ? 1 : 4, r.nextInt (128));
                    else if (what == 13) { s.cc (t, 123, 0);  note = -1; }
                    else if (what == 14) s.cc (t, 64, r.nextBool() ? 127 : 0);
                    else if (what == 15) s.bend (t, r.nextDouble() * 2.0 - 1.0);
                    else if (what == 16) { if (windSetting != 1 || note < 0) { s.runTo (t);  setParam (p, "arp_on", r.nextBool() ? 1.0f : 0.0f); } }   // (from a keyboard, a key held while the arpeggiator is switched on is another matter)
                    else if (what == 17) { s.runTo (t);  windSetting = r.nextInt (3);  setParam (p, "wind", (float) windSetting); }
                    else if (what == 18) { s.runTo (t);  setParam (p, "vmode", (float) r.nextInt (3)); }
                    else                 s.ramp (t, t + 0.03, 2, level, 20 + r.nextInt (108));
                    t += 0.01 + r.nextDouble() * 0.12;
                }
                if (note >= 0) s.stop (t + 0.02, note, 60);
                s.cc (t + 0.05, 64, 0);
                s.runTo (t + 3.0);
                if (p.activeVoices() != 0) ++hung;
                if (! s.finite()) ++bad;
                loudest = jmax (loudest, s.peak (0.0, t + 3.0));
            }
            say ("six phrases by chance, 300 moves each: " + String (hung) + " left a voice sounding 3 s after the breath stopped, " + String (bad) + " not finite, loudest peak " + String (loudest, 3));
            check (hung == 0 && bad == 0 && loudest < 4.0f, "phrases by chance, with the arpeggiator, the voice mode and the Wind switch flipped under them: nothing hangs, nothing blows up");   // (the pedal piles notes up: over full scale is its doing)
        }

        {   // factory presets of every kind under a NuRAD's stream: they sound, stay under full scale, and are silent with no breath
            NjProcessor lister;
            const auto& presets = lister.getFactoryPresets();
            std::vector<int> picks;
            StringArray kinds;
            for (int i = 0; i < (int) presets.size(); ++i)             // the first of each group
                if (! kinds.contains (presets[(size_t) i].category)) { kinds.add (presets[(size_t) i].category);  picks.push_back (i); }
            for (const char* name : { "Solo Trumpet", "Breath Flute", "Clarinet" })       // and the ones that already listen to breath
                for (int i = 0; i < (int) presets.size(); ++i) if (presets[(size_t) i].name == String (name) && std::find (picks.begin(), picks.end(), i) == picks.end()) picks.push_back (i);
            const auto phrase = [] (Stream& s, int level)
            {
                s.cc (0.02, 2, 0);
                if (level > 0) s.ramp (0.08, 0.11, 2, 1, level);
                s.on (0.10, 60, 90);
                s.slur (0.50, 60, 64);  s.slur (0.80, 64, 67);
                if (level > 0) s.ramp (1.18, 1.20, 2, level, 6);
                s.off (1.20, 67);  s.cc (1.204, 2, 0);
                if (level > 0) s.ramp (1.38, 1.41, 2, 1, level);
                s.on (1.40, 72, 70);
                if (level > 0) s.ramp (1.78, 1.80, 2, level, 6);
                s.off (1.80, 72);  s.cc (1.804, 2, 0);
                s.run (2.4);
            };
            int sounding = 0, underFullScale = 0, silentAtZero = 0, oneVoice = 0;
            for (int i : picks)
            {
                NjProcessor p, z;
                p.loadFactoryPreset (i);  z.loadFactoryPreset (i);
                const bool arp = getParam (p, "arp_on") > 0.5f;
                const int unison = jlimit (1, 4, roundToInt (getParam (p, "unison")));
                Stream s (p), q (z);
                s.cc (0.02, 2, 0);  s.ramp (0.08, 0.11, 2, 1, 120);  s.on (0.10, 60, 90);  s.slur (0.50, 60, 64);
                s.run (0.7);
                const int held = p.activeVoices();                   // 200 ms after the slur
                NjProcessor p2;
                p2.loadFactoryPreset (i);
                Stream full (p2);
                phrase (full, 120);  phrase (q, 0);
                const float r = full.rms (0.1, 1.8), pk = full.peak (0.0, 2.4), zero = q.peak (0.0, 2.4);
                const bool ok1 = r > 0.003f && full.finite(), ok2 = pk < 1.0f, ok3 = zero < 1.0e-4f, ok4 = arp || held == unison;
                sounding += ok1 ? 1 : 0;  underFullScale += ok2 ? 1 : 0;  silentAtZero += ok3 ? 1 : 0;  oneVoice += ok4 ? 1 : 0;
                const String line = String (presets[(size_t) i].name) + " (" + presets[(size_t) i].category + "): rms " + String (r, 4) + ", peak " + String (pk, 3) + ", peak with no breath " + String (zero, 6)
                                    + ", " + String (held) + (held == 1 ? " voice" : " voices") + " after a slur" + (unison > 1 ? " (unison " + String (unison) + ")" : String()) + (arp ? " (arpeggiator on)" : "");
                say (String (ok1 && ok2 && ok3 && ok4 ? "  " : "^ ") + line);
            }
            const String of = " (" + String ((int) picks.size()) + " presets, one from each of the " + String (kinds.size()) + " groups, and those that listen to breath)";
            check ((int) picks.size() >= 10 && sounding == (int) picks.size(), "factory presets of every kind sound under a NuRAD's stream" + of);
            check (underFullScale == (int) picks.size(), "they stay under full scale (" + String (underFullScale) + " of " + String ((int) picks.size()) + ")");
            check (silentAtZero == (int) picks.size(), "they are silent when the breath stays at 0 (" + String (silentAtZero) + " of " + String ((int) picks.size()) + ")");
            check (oneVoice == (int) picks.size(), "after a slur each plays one note's worth of voices, whatever its voice mode (" + String (oneVoice) + " of " + String ((int) picks.size()) + ")");
        }

        {   // the two controls are on the VOICE page (that a MAP drop reaches them is checked with every other control, above)
            NjProcessor p;
            std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
            if (auto* ne = dynamic_cast<NjEditor*> (ed.get()))
            {
                ne->showPage (7);
                ne->refreshForTests();
                auto* windBox = dynamic_cast<ComboBox*> (shownControlFor (*ed, "wind", nullptr));
                auto* brightKnob = shownControlFor (*ed, "wind_bright", nullptr);
                check (windBox != nullptr && windBox->getNumItems() == 3 && windBox->getItemText (0) == "Auto" && windBox->getItemText (1) == "Off" && windBox->getItemText (2) == "On" && windBox->getSelectedItemIndex() == 0,
                       "the VOICE page has the Wind Controller menu: Auto, Off, On, and it shows Auto");
                check (brightKnob != nullptr && ne->offersMidiLearn ("wind_bright"), "and the Breath Brightness knob");
                bool clear = windBox != nullptr && brightKnob != nullptr;      // neither sits on another control of the page
                if (clear)
                {
                    std::vector<Component*> all;
                    mapcheck::screen::collect (*ed, all, nullptr);
                    for (auto* c : all)
                        for (Component* mine : { (Component*) windBox, brightKnob })
                            if (c != mine && namesParam (*c) && namedParam (*c).isNotEmpty() && onScreen (*c, *ed) && ! c->isParentOf (mine) && ! mine->isParentOf (c)
                                && ed->getLocalArea (c, c->getLocalBounds()).intersects (ed->getLocalArea (mine, mine->getLocalBounds()))) clear = false;
                }
                check (clear, "and neither lies over another control");
            }
        }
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
            p.loadFactoryPreset (5);
            const float ratio = getParam (p, "b_ratio");
            ne->clickSection (NjProcessor::secEffects);
            check (std::abs (getParam (p, "b_ratio") - ratio) < 1.0e-6f && p.isModified(), "the EFFECTS chance button changes the sound but not the operators");
            ne->clickMutate (0.5f);
            check (p.isModified(), "MUTATE changes the sound");
            check (ne->offersMidiLearn ("a_ratio") && ne->offersMidiLearn ("mod3_amt") && ne->offersMidiLearn ("arp_s30_vel") && ne->offersMidiLearn ("fx8_mix")
                   , "knobs and sliders answer a right-click with MIDI learn");
            ne->chooseFromLearnMenu ("b_ratio", 1);
            check (p.midiLearnTarget() == paramIndex ("b_ratio"), "MIDI Learn from the menu waits for a controller");
            ne->chooseFromLearnMenu ("b_ratio", 1);
            check (p.midiLearnTarget() == -1, "choosing it again stops waiting");
            ne->showPage (0);
            hold (p, 60, 0.2);
            ne->refreshForTests();
            check (ne->outputViewHasData(), "the scope / spectrum shows the output");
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
