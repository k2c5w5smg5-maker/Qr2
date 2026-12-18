// Runs Bittern (the mono wavetable bass synth) headlessly: every factory preset, the twelve filters, Wave Sweep, breath and
// legato from a wind controller, state, user presets and the editor.
//   skweepy_bass_check            the checks
//   skweepy_bass_check --png out.png [preset index] [scale] [page]          render the editor to an image
//                                         (page 0 Oscillator, 1 Filters, 2 Wavetable, 3 Play, 4 Stutter)
//                                         SKWEEPY_SHOT_MAP=1 opens the MAP panel with two routes in it; =drag holds a modulator
//                                         over a knob, =drop lets it go there
//   skweepy_bass_check --render score.txt out.wav     play a score through the plug-in (the same score format as Kiwibird's)
#include "ControllerChecks.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>

#include <complex>
#include <iostream>

#include "bass/BassProcessor.h"
#include "LoudnessCheck.h"
#include "MapCheck.h"
#include "MapUiCheck.h"
#include "ui/LoudnessPanel.h"
#include "ui/MapPanel.h"
#include "bass/ui/BassEditor.h"
#include "bass/ui/KickRoomPanel.h"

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
    //               engine <name> | shape <envelope 0..11> <library shape index>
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
        BassProcessor p;
        p.initPatch();                                 // a score with no preset line starts from Init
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
            else if (cmd == "engine")                                                   // engine <name>: the engine under the hood
            {
                const auto name = line.fromFirstOccurrenceOf (" ", false, false).trim().unquoted();
                int found = 0;
                for (int i = 0; i < numEngineRecipes(); ++i) if (String (recipes::all()[(size_t) i].name) == name) found = i + 1;
                if (found == 0) { std::cerr << "no engine called " << name << std::endl; return 1; }
                p.applyEngine (found);
            }
            else if (cmd == "shape")   p.setLibraryShape (t[1].getIntValue(), t[2].getIntValue());   // shape <envelope 0..11> <library shape>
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

    // ---- the performance layer: the twelve envelopes and what goes with them ---------------------------------------------------------
    // the level of one band of a stretch of sound: four high-passes at lo and four low-passes at hi (rough, for large differences)
    float bandLevel (const AudioBuffer<float>& b, double from, double to, double lo, double hi, bool side = false)
    {
        const double kl = 1.0 - std::exp (-MathConstants<double>::twoPi * lo / sr), kh = 1.0 - std::exp (-MathConstants<double>::twoPi * hi / sr);
        double a1 = 0.0, a2 = 0.0, a3 = 0.0, a4 = 0.0, c1 = 0.0, c2 = 0.0, c3 = 0.0, c4 = 0.0, sq = 0.0;
        const int i0 = jlimit (0, b.getNumSamples(), roundToInt (from * sr)), i1 = jlimit (i0, b.getNumSamples(), roundToInt (to * sr));
        const int warm = jmax (0, i0 - roundToInt (0.05 * sr));
        for (int i = warm; i < i1; ++i)
        {
            double x = side ? 0.5 * (b.getSample (0, i) - b.getSample (1, i)) : 0.5 * (b.getSample (0, i) + b.getSample (1, i));
            if (lo > 0.0) { a1 += kl * (x - a1);  x -= a1;  a2 += kl * (x - a2);  x -= a2;  a3 += kl * (x - a3);  x -= a3;  a4 += kl * (x - a4);  x -= a4; }
            if (hi > 0.0) { c1 += kh * (x - c1);  c2 += kh * (c1 - c2);  c3 += kh * (c2 - c3);  c4 += kh * (c3 - c4);  x = c4; }
            if (i >= i0) sq += x * x;
        }
        return i1 > i0 ? (float) std::sqrt (sq / (double) (i1 - i0)) : 0.0f;
    }
    // the pitch of a plain tone over a stretch, from its upward zero crossings
    // a picture of a sound, for telling presets apart: its spectrum (sixteen bands from 30 Hz to 12 kHz) over twelve moments, its
    // width, and how fast its level moves in four ranges of the spectrum (wobbles, gates and rolls), all in decibels, with the
    // overall level taken out; two presets that sound alike have pictures close together
    void fft (std::vector<std::complex<double>>& a)
    {
        const size_t n = a.size();
        for (size_t i = 1, j = 0; i < n; ++i)
        {
            size_t bit = n >> 1;
            for (; j & bit; bit >>= 1) j ^= bit;
            j ^= bit;
            if (i < j) std::swap (a[i], a[j]);
        }
        for (size_t len = 2; len <= n; len <<= 1)
        {
            const std::complex<double> w (std::cos (-MathConstants<double>::twoPi / (double) len), std::sin (-MathConstants<double>::twoPi / (double) len));
            for (size_t i = 0; i < n; i += len)
            {
                std::complex<double> wk (1.0, 0.0);
                for (size_t k = 0; k < len / 2; ++k, wk *= w)
                {
                    const auto u = a[i + k], v = a[i + k + len / 2] * wk;
                    a[i + k] = u + v;  a[i + k + len / 2] = u - v;
                }
            }
        }
    }
    std::vector<float> fingerprint (const AudioBuffer<float>& b)
    {
        constexpr int size = 2048, hop = 512, bands = 16, moments = 12, groups = 4;
        const int frames = jmax (1, (b.getNumSamples() - size) / hop);
        std::vector<std::array<double, bands>> spec ((size_t) frames);
        std::vector<double> side ((size_t) frames, 0.0), mid ((size_t) frames, 0.0);
        std::vector<std::complex<double>> a (size);
        for (int fr = 0; fr < frames; ++fr)
        {
            for (int i = 0; i < size; ++i)
            {
                const int at = fr * hop + i;
                const double w = 0.5 - 0.5 * std::cos (MathConstants<double>::twoPi * i / size);
                const double m = 0.5 * (b.getSample (0, at) + b.getSample (1, at)), sd = 0.5 * (b.getSample (0, at) - b.getSample (1, at));
                a[(size_t) i] = { m * w, 0.0 };
                side[(size_t) fr] += sd * sd;  mid[(size_t) fr] += m * m;
            }
            fft (a);
            auto& out = spec[(size_t) fr];  out.fill (0.0);
            for (int k = 1; k < size / 2; ++k)
            {
                const double hz = k * sr / size;
                if (hz < 30.0 || hz >= 12000.0) continue;
                const int band = jlimit (0, bands - 1, (int) (bands * std::log (hz / 30.0) / std::log (12000.0 / 30.0)));
                out[(size_t) band] += std::norm (a[(size_t) k]);
            }
        }
        auto db = [] (double e) { return 10.0 * std::log10 (e + 1.0e-6); };
        std::vector<float> v;
        // the spectrum over twelve moments
        for (int mo = 0; mo < moments; ++mo)
        {
            const int f0 = mo * frames / moments, f1 = jmax (f0 + 1, (mo + 1) * frames / moments);
            for (int band = 0; band < bands; ++band)
            {
                double e = 0.0;
                for (int fr = f0; fr < f1; ++fr) e += spec[(size_t) fr][(size_t) band];
                v.push_back ((float) db (e / (f1 - f0)));
            }
            double s = 0.0, m = 0.0;
            for (int fr = f0; fr < f1; ++fr) { s += side[(size_t) fr];  m += mid[(size_t) fr]; }
            v.push_back ((float) (db (s) - db (m)) * 0.5f);                 // the width, against the middle
        }
        double mean = 0.0;
        for (auto x : v) mean += x;
        mean /= (double) v.size();
        for (auto& x : v) x -= (float) mean;
        // how fast the level moves while each of the two notes is held: the envelope of four ranges of bands, 1 to 40 Hz
        const double frameRate = sr / hop;
        for (int note = 0; note < 2; ++note)
        {
            const int f0 = (int) (note * 1.0 * frameRate) + 2, f1 = jmin (frames, (int) ((note + 1) * 1.0 * frameRate) - 2);
            for (int g = 0; g < groups; ++g)
            {
                std::vector<double> env;
                for (int fr = f0; fr < f1; ++fr)
                {
                    double e = 0.0;
                    for (int band = g * bands / groups; band < (g + 1) * bands / groups; ++band) e += spec[(size_t) fr][(size_t) band];
                    env.push_back (db (e));
                }
                double avg = 0.0;  for (auto x : env) avg += x;  avg /= (double) jmax ((size_t) 1, env.size());
                const double rates[] { 1.0, 3.0, 6.0, 12.0, 24.0, 40.0 };
                for (int r = 0; r < 5; ++r)
                {
                    double peak = 0.0;
                    for (double hz = rates[r]; hz < rates[r + 1]; hz += 0.5)
                    {
                        std::complex<double> acc (0.0, 0.0);
                        for (size_t i = 0; i < env.size(); ++i) acc += (env[i] - avg) * std::polar (1.0, -MathConstants<double>::twoPi * hz * (double) i / frameRate);
                        peak = jmax (peak, std::abs (acc) * 2.0 / (double) jmax ((size_t) 1, env.size()));
                    }
                    v.push_back ((float) peak);                             // decibels of movement at that rate
                }
            }
        }
        return v;
    }
    float fingerprintDistance (const std::vector<float>& a, const std::vector<float>& b)
    {
        double d = 0.0;
        for (size_t i = 0; i < a.size(); ++i) d += (a[i] - b[i]) * (a[i] - b[i]);
        return (float) std::sqrt (d / (double) a.size());                // decibels, on average
    }

    float pitchOf (const AudioBuffer<float>& b, double from, double to)
    {
        const int i0 = jlimit (1, b.getNumSamples(), roundToInt (from * sr)), i1 = jlimit (i0, b.getNumSamples(), roundToInt (to * sr));
        double first = -1.0, last = -1.0;  int n = 0;
        for (int i = i0; i < i1; ++i)
        {
            const float x0 = b.getSample (0, i - 1), x1 = b.getSample (0, i);
            if (x0 < 0.0f && x1 >= 0.0f)
            {
                const double at = (double) (i - 1) + (double) (-x0 / (x1 - x0));
                if (first < 0.0) first = at;  else ++n;
                last = at;
            }
        }
        return n > 0 ? (float) ((double) n * sr / (last - first)) : 0.0f;
    }
    float semis (float hz, float ref)            { return 12.0f * std::log2 (jmax (1.0e-3f, hz) / ref); }
    bool sameSound (const AudioBuffer<float>& a, const AudioBuffer<float>& b, float tolerance = 0.0f)
    {
        if (a.getNumSamples() != b.getNumSamples()) return false;
        for (int c = 0; c < 2; ++c) for (int i = 0; i < a.getNumSamples(); ++i) if (std::abs (a.getSample (c, i) - b.getSample (c, i)) > tolerance) return false;
        return true;
    }
    // a plain sine with nothing else going on: for measuring pitch and level
    void plainSine (BassProcessor& p)
    {
        p.initPatch();
        for (const char* id : { "wob_filter", "wob_morph", "wob_grit" }) setParam (p, id, 0.0f);
        setParam (p, "wt_pos", 0.0f);  setParam (p, "wt_voices", 1.0f);  setParam (p, "wt_sub", 0.0f);  setParam (p, "wt_fenv", 0.0f);  setParam (p, "wt_level", 0.6f);
        setParam (p, "wt_cut", 6000.0f);  setParam (p, "wt_res", 0.0f);  setParam (p, "wt_drive", 0.0f);  setParam (p, "wt_key", 0.0f);  setParam (p, "wt_fbreath", 0.0f);
    }
    // a bright, steady saw with a sub: for measuring tone and bands
    void brightSaw (BassProcessor& p)
    {
        p.initPatch();
        for (const char* id : { "wob_filter", "wob_morph", "wob_grit" }) setParam (p, id, 0.0f);
        setParam (p, "wt_pos", 0.66f);  setParam (p, "wt_voices", 1.0f);  setParam (p, "wt_sub", 0.6f);  setParam (p, "wt_fenv", 0.0f);  setParam (p, "wt_level", 0.6f);
        setParam (p, "wt_cut", 9000.0f);  setParam (p, "wt_res", 0.0f);  setParam (p, "wt_key", 0.0f);  setParam (p, "wt_fbreath", 0.0f);
    }
    void setEnv (BassProcessor& p, int e, float amount, int shape, float speed, bool loop = false, float ls = 0.0f, float le = 1.0f)
    {
        setParam (p, envId (e, "amt"), amount);  p.setLibraryShape (e, shape);  setParam (p, envSpeedId (e), speed);
        setParam (p, envId (e, "loop"), loop ? 1.0f : 0.0f);  setParam (p, envId (e, "ls"), ls);  setParam (p, envId (e, "le"), le);
    }

    // ---- the kick room: the 808-vs-kick EQ and the kick duck ----
    void kickRoomChecks()
    {
        std::cout << "---- the kick room" << std::endl;
        const double fs = 48000.0;
        auto setP = [] (BassProcessor& p, const char* id, float v) { auto* q = p.apvts.getParameter (id);  q->setValueNotifyingHost (q->convertTo0to1 (v)); };
        auto sine = [fs] (double hz, int n, float amp) { std::vector<float> v ((size_t) n);  for (int i = 0; i < n; ++i) v[(size_t) i] = amp * (float) std::sin (2.0 * MathConstants<double>::pi * hz * i / fs);  return v; };
        auto rmsOfV = [] (const std::vector<float>& v, int a, int z) { double s = 0.0;  for (int i = a; i < z; ++i) s += (double) v[(size_t) i] * v[(size_t) i];  return std::sqrt (s / std::max (1, z - a)); };
        // a kick: a 0.25 s burst at `hz` that dies away, every half second
        auto kicks = [fs] (double hz, int n) { std::vector<float> v ((size_t) n);
            for (int i = 0; i < n; ++i) { const double t = std::fmod (i / fs, 0.5);  v[(size_t) i] = t < 0.25 ? (float) (0.8 * std::exp (-t / 0.07) * std::sin (2.0 * MathConstants<double>::pi * hz * t)) : 0.0f; }
            return v; };

        {   // the parameters, and off by default
            BassProcessor p;
            bool all = true;
            for (auto id : { "kr_on", "kr_punch", "kr_follow", "kr_dip", "kr_mud", "kr_trigger", "kr_duck", "kr_release", "kr_lows" }) all = all && p.apvts.getParameter (id) != nullptr;
            check (all, "the kick room's nine controls are parameters");
            check (p.apvts.getRawParameterValue ("kr_on")->load() < 0.5f, "the kick room starts off, so every older project and preset sounds the same");
            check (p.getBusCount (true) == 1 && ! p.getBus (true, 0)->isEnabledByDefault(), "a \"Kick\" sidechain input, off until the host turns it on");
            BassProcessor::BusesLayout l;  l.inputBuses.add (AudioChannelSet::stereo());  l.outputBuses.add (AudioChannelSet::stereo());
            BassProcessor::BusesLayout none;  none.inputBuses.add (AudioChannelSet::disabled());  none.outputBuses.add (AudioChannelSet::stereo());
            check (p.checkBusesLayoutSupported (l) && p.checkBusesLayoutSupported (none), "the sidechain can be stereo, mono or not there");
        }

        {   // the EQ: a dip where the kick punches and a mud cut at 300 Hz, the rest left alone
            const double atPunch = KickRoom::responseDb (85.0, 85.0, -5.0, -5.0), atMud = KickRoom::responseDb (300.0, 85.0, -5.0, -5.0);
            const double at2k = KickRoom::responseDb (2000.0, 85.0, -5.0, -5.0), at35 = KickRoom::responseDb (35.0, 85.0, -5.0, -5.0);
            std::cout << "      EQ: " << String (atPunch, 1) << " dB at 85 Hz, " << String (atMud, 1) << " at 300 Hz, " << String (at35, 1) << " at 35 Hz, " << String (at2k, 1) << " at 2 kHz" << std::endl;
            check (std::abs (atPunch + 5.0) < 0.7 && std::abs (atMud + 5.0) < 0.7, "the curve is down 5 dB at the punch and at the mud, as the cheat sheet says");
            check (at35 > -2.0 && std::abs (at2k) < 0.5, "the 808's own sub (35 Hz) and the top end are left nearly alone");

            BassProcessor p;  setP (p, "kr_on", 1.0f);  setP (p, "kr_trigger", (float) KickRoom::noDuck);  setP (p, "kr_follow", 0.0f);
            auto gainAt = [&] (double hz) {
                KickRoom k;  k.attach (p.apvts);  k.prepare (fs);
                const int n = (int) fs;  auto l = sine (hz, n, 0.5f), r = l;  const auto ref = rmsOfV (l, n / 2, n);
                k.setTransport (120.0, 0.0, false);
                for (int a = 0; a < n; a += 512) k.process (l.data() + a, r.data() + a, std::min (512, n - a), nullptr, 0);
                return Decibels::gainToDecibels (rmsOfV (l, n / 2, n) / ref);
            };
            const double g85 = gainAt (85.0), g300 = gainAt (300.0), g1k = gainAt (1000.0);
            std::cout << "      heard: " << String (g85, 1) << " dB at 85 Hz, " << String (g300, 1) << " at 300 Hz, " << String (g1k, 1) << " at 1 kHz" << std::endl;
            check (std::abs (g85 - atPunch) < 0.5 && std::abs (g300 - atMud) < 0.5 && std::abs (g1k - KickRoom::responseDb (1000.0, 85.0, -5.0, -5.0)) < 0.5, "the sound is cut exactly as the curve says");
        }

        {   // ducking from the sidechain kick, lows only
            BassProcessor p;  setP (p, "kr_on", 1.0f);  setP (p, "kr_trigger", (float) KickRoom::sidechain);  setP (p, "kr_duck", 0.6f);
            setP (p, "kr_dip", 0.0f);  setP (p, "kr_mud", 0.0f);  setP (p, "kr_follow", 1.0f);
            KickRoom k;  k.attach (p.apvts);  k.prepare (fs);  k.setTransport (120.0, 0.0, false);
            const int n = (int) (fs * 4.0);
            auto l = sine (45.0, n, 0.5f), r = l;  auto hi = sine (2000.0, n, 0.2f);
            for (int i = 0; i < n; ++i) { l[(size_t) i] += hi[(size_t) i];  r[(size_t) i] += hi[(size_t) i]; }
            const auto kick = kicks (72.0, n);
            float lowest = 1.0f;
            for (int a = 0; a < n; a += 256)
            {
                const float* sc[1] = { kick.data() + a };
                k.process (l.data() + a, r.data() + a, std::min (256, n - a), sc, 1);
                lowest = std::min (lowest, k.duckNow());
            }
            // in the last second: right on the kicks against the gaps between them
            const int s0 = (int) (fs * 3.0);
            const auto on = rmsOfV (l, s0 + (int) (0.005 * fs), s0 + (int) (0.04 * fs)), off = rmsOfV (l, s0 + (int) (0.40 * fs), s0 + (int) (0.49 * fs));
            std::cout << "      sidechain duck: " << String (Decibels::gainToDecibels (on / off), 1) << " dB on the kick, deepest " << String (Decibels::gainToDecibels (lowest), 1)
                      << " dB, kick heard at " << String (k.foundPunch(), 1) << " Hz" << std::endl;
            check (on < off * 0.75 && lowest < 0.5f && lowest > 0.35f, "the 808 ducks under every kick on the sidechain, about as deep as asked");
            check (std::abs (k.foundPunch() - 72.0f) < 4.0f, "it hears where the kick punches (72 Hz)");
            check (std::abs (k.currentEqHz() - k.foundPunch()) < 0.5, "and follows it with the dip");
        }

        {   // with "lows only" the top of the sound goes straight through the duck
            BassProcessor p;  setP (p, "kr_on", 1.0f);  setP (p, "kr_trigger", (float) KickRoom::sidechain);  setP (p, "kr_duck", 1.0f);
            setP (p, "kr_dip", 0.0f);  setP (p, "kr_mud", 0.0f);  setP (p, "kr_follow", 0.0f);
            KickRoom k;  k.attach (p.apvts);  k.prepare (fs);  k.setTransport (120.0, 0.0, false);
            const int n = (int) (fs * 2.0);
            auto l = sine (3000.0, n, 0.3f), r = l;  const auto ref = l;
            const auto kick = kicks (72.0, n);
            for (int a = 0; a < n; a += 256) { const float* sc[1] = { kick.data() + a };  k.process (l.data() + a, r.data() + a, std::min (256, n - a), sc, 1); }
            const int s0 = (int) (fs * 1.5);
            check (std::abs (Decibels::gainToDecibels (rmsOfV (l, s0, s0 + (int) (0.04 * fs)) / rmsOfV (ref, s0, s0 + (int) (0.04 * fs)))) < 1.0, "a full duck of the lows leaves a 3 kHz tone alone");
        }

        {   // every beat, from the host's tempo
            BassProcessor p;  setP (p, "kr_on", 1.0f);  setP (p, "kr_trigger", (float) KickRoom::everyBeat);  setP (p, "kr_duck", 0.5f);
            setP (p, "kr_dip", 0.0f);  setP (p, "kr_mud", 0.0f);  setP (p, "kr_lows", 0.0f);
            KickRoom k;  k.attach (p.apvts);  k.prepare (fs);
            const int n = (int) fs;  auto l = sine (50.0, n, 0.5f), r = l;  const auto ref = l;
            double ppq = 0.0;
            for (int a = 0; a < n; a += 480) { k.setTransport (120.0, ppq, true);  k.process (l.data() + a, r.data() + a, std::min (480, n - a), nullptr, 0);  ppq += 480.0 / (fs * 0.5); }
            // beat 2 starts half a second in
            const int b = (int) (fs * 0.5);
            const auto on = rmsOfV (l, b + 240, b + 1200) / rmsOfV (ref, b + 240, b + 1200), off = rmsOfV (l, b - 4800, b - 1200) / rmsOfV (ref, b - 4800, b - 1200);
            std::cout << "      every beat: " << String (Decibels::gainToDecibels (on), 1) << " dB on the beat, " << String (Decibels::gainToDecibels (off), 1) << " dB before the next" << std::endl;
            check (on < 0.65 && off > 0.9, "on every beat the 808 dips by about half and comes back before the next beat");
        }

        {   // through the plug-in, with the host feeding the "Kick" input
            BassProcessor p;  p.loadFactoryPreset (3);
            BassProcessor::BusesLayout l;  l.inputBuses.add (AudioChannelSet::stereo());  l.outputBuses.add (AudioChannelSet::stereo());
            const bool laid = p.setBusesLayout (l) && p.getBus (true, 0)->enable (true);
            setP (p, "kr_on", 1.0f);  setP (p, "kr_trigger", (float) KickRoom::sidechain);  setP (p, "kr_duck", 0.8f);  setP (p, "kr_lows", 0.0f);
            p.prepareToPlay (fs, 512);
            const int n = (int) (fs * 3.0);
            const auto kick = kicks (65.0, n);
            std::vector<float> out ((size_t) n);
            AudioBuffer<float> buf (2, 512);  MidiBuffer midi;
            for (int a = 0; a < n; a += 512)
            {
                const int m = std::min (512, n - a);
                buf.setSize (2, m, false, false, true);
                for (int c = 0; c < 2; ++c) buf.copyFrom (c, 0, kick.data() + a, m);
                midi.clear();
                if (a == 0) midi.addEvent (MidiMessage::noteOn (1, 36, (uint8) 110), 0);
                p.processBlock (buf, midi);
                for (int i = 0; i < m; ++i) out[(size_t) (a + i)] = buf.getSample (0, i);
            }
            const int s0 = (int) (fs * 2.0);
            const auto on = rmsOfV (out, s0 + 240, s0 + (int) (0.04 * fs)), off = rmsOfV (out, s0 + (int) (0.40 * fs), s0 + (int) (0.49 * fs));
            std::cout << "      in the plug-in: " << String (Decibels::gainToDecibels (on / std::max (1.0e-9, off)), 1) << " dB on the sidechain kicks" << std::endl;
            check (laid && off > 1.0e-4 && on < off * 0.6, "in the plug-in, a kick on the sidechain input ducks the bass, and the kick itself is not heard");
            p.releaseResources();
        }

        {   // it belongs to the track: loading a preset keeps it
            BassProcessor p;  setP (p, "kr_on", 1.0f);  setP (p, "kr_duck", 0.33f);  setP (p, "kr_punch", 70.0f);
            p.loadFactoryPreset (12);
            check (p.apvts.getRawParameterValue ("kr_on")->load() > 0.5f && std::abs (p.apvts.getRawParameterValue ("kr_duck")->load() - 0.33f) < 0.01f
                   && std::abs (p.apvts.getRawParameterValue ("kr_punch")->load() - 70.0f) < 0.6f, "loading a preset keeps the kick room settings");
            MemoryBlock mb;  p.getStateInformation (mb);
            BassProcessor q;  q.setStateInformation (mb.getData(), (int) mb.getSize());
            check (q.apvts.getRawParameterValue ("kr_on")->load() > 0.5f && std::abs (q.apvts.getRawParameterValue ("kr_punch")->load() - 70.0f) < 0.6f, "and the project saves and restores them");
        }

        {   // the pill and its panel
            BassProcessor p;
            std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
            std::vector<skweepy::bass::KickRoomButton*> pills;
            std::function<void (Component&)> walk = [&] (Component& c) { for (auto* ch : c.getChildren()) { if (auto* k = dynamic_cast<skweepy::bass::KickRoomButton*> (ch)) pills.push_back (k);  walk (*ch); } };
            walk (*ed);
            bool opened = false;
            if (pills.size() == 1) { pills[0]->open();  opened = pills[0]->isOpen();  pills[0]->close(); }
            check (pills.size() == 1 && opened, "the KICK ROOM pill is in the header and opens its panel");
        }
    }


    // ---- the stutter: Woodpecker's beat repeater, built in after the synth ----
    void stutterChecks()
    {
        std::cout << "---- the stutter" << std::endl;
        auto setP = [] (BassProcessor& p, const char* id, float v) { auto* q = p.apvts.getParameter (id);  q->setValueNotifyingHost (q->convertTo0to1 (v)); };
        // how different two stretches of the left channel are: 0 the same, 1 as different as the sound is loud
        auto apart = [] (const AudioBuffer<float>& b, double a0, double b0, double len)
        {
            const int n = (int) (len * sr), ia = (int) (a0 * sr), ib = (int) (b0 * sr);
            double d = 0.0, e = 0.0;
            for (int i = 0; i < n; ++i) { const double x = b.getSample (0, ia + i), y = b.getSample (0, ib + i);  d += (x - y) * (x - y);  e += x * x; }
            return std::sqrt (d / std::max (1.0e-12, e));
        };
        auto dive = [] (BassProcessor& p) { p.initPatch();  setEnv (p, envPitchDrop, 24.0f, 6, 1500.0f);  setParam (p, "master", 0.5f); };   // the pitch never stands still

        {   // the parameters, and off by default: then not one sample changes
            BassProcessor p;
            const StringArray ids { "stut_on", "stut_follow", "stut_len", "stut_refresh", "stut_depth", "stut_swing", "stut_roll", "stut_pitch", "stut_reverse",
                                    "stut_stop", "stut_gate", "stut_freeze", "stut_mix" };
            bool all = true;  for (const auto& id : ids) all = all && p.apvts.getParameter (id) != nullptr;
            p.initPatch();
            check (all && getParam (p, "stut_on") < 0.5f, "the stutter's thirteen controls are parameters, and Init leaves it off");
            int firstStut = -1, lastOther = -1;
            const auto prms = p.getParameters();
            for (int i = 0; i < prms.size(); ++i)
                if (auto* w = dynamic_cast<AudioProcessorParameterWithID*> (prms[i]))
                {
                    if (Stutter::isOwnId (w->paramID)) { if (firstStut < 0) firstStut = i; }
                    else lastOther = i;
                }
            check (firstStut > lastOther, "the stutter's parameters come after every older one (automation in old projects still points at the right knob)");
            BassProcessor a, b;
            a.loadFactoryPreset (a.getPresetOrder().front());  b.loadFactoryPreset (b.getPresetOrder().front());
            const auto plain = playNote (a, 40, 0.8, 0.3);
            setP (b, "stut_len", 2.0f);  setP (b, "stut_roll", 0.7f);  setP (b, "stut_gate", 0.5f);  setP (b, "stut_mix", 0.3f);
            const auto touched = playNote (b, 40, 0.8, 0.3);
            bool same = plain.getNumSamples() == touched.getNumSamples();
            for (int c = 0; c < 2 && same; ++c) for (int i = 0; i < plain.getNumSamples() && same; ++i) same = plain.getSample (c, i) == touched.getSample (c, i);
            check (same, "switched off, the stutter changes not one sample, whatever its knobs say");
        }
        {   // on: 1/16 repeats every 1/2 bar at 120 BPM (no host playing: it runs from when it starts)
            BassProcessor p;  dive (p);
            const auto plain = playNote (p, 45, 1.2, 0.1);
            setP (p, "stut_on", 1.0f);  setP (p, "stut_len", 4.0f);  setP (p, "stut_refresh", 3.0f);
            const auto rep = playNote (p, 45, 1.2, 0.1);
            const double len = 0.125;                                              // a sixteenth at 120 BPM
            const double withRep = jmax (apart (rep, len + 0.01, 2 * len + 0.01, len - 0.02), apart (rep, len + 0.01, 3 * len + 0.01, len - 0.02));
            const double without = apart (plain, len + 0.01, 2 * len + 0.01, len - 0.02);
            const double fresh = apart (rep, 0.01, 1.0 + 0.01, len - 0.02);       // the next half bar grabs a new piece
            std::cout << "      sixteenths apart: " << String (withRep, 3) << " stuttered, " << String (without, 3) << " plain; a new grab at the next half bar: " << String (fresh, 3) << std::endl;
            check (withRep < 0.05 && without > 0.3 && fresh > 0.3, "on: a sixteenth is grabbed and repeats, and the next half bar grabs a new one");
            float pk = rep.getMagnitude (0, rep.getNumSamples());
            bool finite = true;  for (int i = 0; i < rep.getNumSamples(); ++i) finite = finite && std::isfinite (rep.getSample (0, i));
            check (finite && pk < 1.0f, "the repeats stay clean and under full scale");
        }
        {   // locked to the host's bars: playing from beat 2, a new piece is grabbed on beat 3 (the half bar)
            BassProcessor p;  dive (p);
            setP (p, "stut_on", 1.0f);  setP (p, "stut_len", 4.0f);  setP (p, "stut_refresh", 3.0f);
            p.setPlayConfigDetails (0, 2, sr, block);  p.prepareToPlay (sr, block);  p.reset();
            const double startBeat = 1.0, spb = 0.5;
            const int total = (int) (1.5 * sr);
            AudioBuffer<float> out (2, total);
            for (int pos = 0; pos < total; pos += block)
            {
                const int n = jmin (block, total - pos);
                p.setTransportForTests (120.0, true, startBeat + pos / sr / spb);
                MidiBuffer midi;  if (pos == 0) midi.addEvent (MidiMessage::noteOn (1, 45, (uint8) 100), 0);
                AudioBuffer<float> b (2, n);  b.clear();
                p.processBlock (b, midi);
                out.copyFrom (0, pos, b, 0, 0, n);  out.copyFrom (1, pos, b, 1, 0, n);
            }
            const double grab = (2.0 - startBeat) * spb, len = 0.125;              // beat 3 is 0.5 s in
            const double held = apart (out, grab + 0.01, grab + len + 0.01, len - 0.02), across = apart (out, grab - len + 0.01, grab + 0.01, len - 0.02);
            std::cout << "      with the host playing: " << String (held, 3) << " after the half bar, " << String (across, 3) << " across it" << std::endl;
            check (held < 0.05 && across > 0.3, "with the host playing, the repeats lock to its bars");
        }
        {   // NOTE: the repeats start with every note, and only while it is held
            BassProcessor p;  dive (p);
            setP (p, "stut_on", 1.0f);  setP (p, "stut_follow", 1.0f);  setP (p, "stut_len", 4.0f);  setP (p, "stut_refresh", 4.0f);
            Player t (p);  p.reset();
            t.run (0.3);  t.on (45);  t.run (0.9);  t.off (45);  t.run (0.2);
            const double at = 0.3, len = 0.125;
            const double held = apart (t.out, at + len + 0.01, at + 2 * len + 0.01, len - 0.02);
            std::cout << "      following the note: " << String (held, 3) << std::endl;
            check (held < 0.05, "NOTE: the repeats start with the note");
        }
        {   // the moves: roll makes the repeats shorter, tape stop slows the end down, the gate cuts each repeat short
            BassProcessor p;  dive (p);
            setP (p, "stut_on", 1.0f);  setP (p, "stut_len", 7.0f);  setP (p, "stut_refresh", 4.0f);
            auto runFor = [&] (float roll, float gate, float stop) { setP (p, "stut_roll", roll);  setP (p, "stut_gate", gate);  setP (p, "stut_stop", stop);  return playNote (p, 45, 2.1, 0.0); };
            const auto plainRep = runFor (0.0f, 0.0f, 0.0f), rolled = runFor (1.0f, 0.0f, 0.0f), gated = runFor (0.0f, 0.8f, 0.0f), stopped = runFor (0.0f, 0.0f, 0.5f);
            auto diff = [] (const AudioBuffer<float>& a, const AudioBuffer<float>& b, double from, double to)
            { double d = 0.0, e = 0.0;  for (int i = (int) (from * sr); i < (int) (to * sr); ++i) { const double x = a.getSample (0, i), y = b.getSample (0, i);  d += (x - y) * (x - y);  e += x * x; }  return std::sqrt (d / std::max (1.0e-12, e)); };
            auto level = [] (const AudioBuffer<float>& a, double from, double to) { return a.getRMSLevel (0, (int) (from * sr), (int) ((to - from) * sr)); };
            const double r = diff (plainRep, rolled, 1.3, 1.9), s = diff (plainRep, stopped, 1.2, 1.95);
            const float gateCut = level (gated, 0.25, 1.9) / jmax (1.0e-6f, level (plainRep, 0.25, 1.9));
            std::cout << "      roll changes the second half by " << String (r, 2) << ", tape stop the last quarter by " << String (s, 2) << ", the gate leaves " << String (gateCut, 2) << " of the level" << std::endl;
            check (r > 0.3 && s > 0.3 && gateCut < 0.8f, "roll, tape stop and gate each change the repeats");
        }
        {   // switching it off fades out without a click
            BassProcessor p;  dive (p);
            setP (p, "stut_on", 1.0f);  setP (p, "stut_len", 4.0f);
            Player t (p);  p.reset();
            t.on (45);  t.run (0.4);  setP (p, "stut_on", 0.0f);  t.run (0.4);
            float jump = 0.0f;  for (int i = 1; i < t.out.getNumSamples(); ++i) jump = jmax (jump, std::abs (t.out.getSample (0, i) - t.out.getSample (0, i - 1)));
            float slope = 0.0f;  { const auto ref = playNote (p, 45, 0.8, 0.0);  for (int i = 1; i < ref.getNumSamples(); ++i) slope = jmax (slope, std::abs (ref.getSample (0, i) - ref.getSample (0, i - 1))); }
            std::cout << "      the biggest step from one sample to the next: " << String (jump, 3) << " (the plain bass: " << String (slope, 3) << ")" << std::endl;
            check (jump < slope * 2.0f + 0.02f, "switching it off mid-note fades out without a click");
        }
        {   // the Stutter presets, older projects and the dragged note
            BassProcessor p;
            int n = 0;  bool allOn = true;
            for (size_t i = 0; i < p.getFactoryPresets().size(); ++i)
                if (p.getFactoryPresets()[i].tag == "Stutter")
                {
                    ++n;  p.loadFactoryPreset ((int) i);  allOn = allOn && getParam (p, "stut_on") > 0.5f;
                }
            check (n == 12 && allOn, "twelve Stutter presets, each with the stutter on");
            p.loadFactoryPreset (p.getPresetOrder().front());
            MemoryBlock state;  p.getStateInformation (state);
            auto xml = AudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize());
            for (int i = xml->getNumChildElements(); --i >= 0;)
                if (xml->getChildElement (i)->getStringAttribute ("id").startsWith ("stut_")) xml->removeChildElement (xml->getChildElement (i), true);
            MemoryBlock old;  AudioProcessor::copyXmlToBinary (*xml, old);
            BassProcessor q;  setP (q, "stut_on", 1.0f);  setP (q, "stut_pitch", 7.0f);
            q.setStateInformation (old.getData(), (int) old.getSize());
            check (getParam (q, "stut_on") < 0.5f && std::abs (getParam (q, "stut_pitch")) < 0.01f, "a project saved before the stutter existed opens with it off");
            BassProcessor r;  setP (r, "stut_on", 1.0f);  setP (r, "stut_len", 6.0f);  setP (r, "stut_freeze", 1.0f);
            MemoryBlock mb;  r.getStateInformation (mb);
            BassProcessor s2;  s2.setStateInformation (mb.getData(), (int) mb.getSize());
            check (getParam (s2, "stut_on") > 0.5f && (int) getParam (s2, "stut_len") == 6 && getParam (s2, "stut_freeze") > 0.5f, "the stutter saves and opens with the project");
        }
    }

    void layerChecks (const File& temp)
    {
        std::cout << "---- the performance layer" << std::endl;
        {   // parameters and engines
            BassProcessor p;
            bool all = true;
            for (const auto& id : performanceParameterIds()) all = all && p.apvts.getParameter (id) != nullptr;
            check (all && performanceParameterIds().size() == numEnvs * 8 + 25, "twelve envelopes with eight controls each, the modifiers, the core, the pitch glide and the crossover are all parameters");
            const auto ids = p.getParameters();
            int firstNew = -1, lastOld = -1;
            for (int i = 0; i < ids.size(); ++i)
                if (auto* w = dynamic_cast<AudioProcessorParameterWithID*> (ids[i]); w != nullptr && ! skweepy::LoudnessControl::isOwnId (w->paramID) && ! KickRoom::isOwnId (w->paramID) && ! Stutter::isOwnId (w->paramID))   // the loudness, the kick room and the stutter came later still
                {
                    if (performanceParameterIds().contains (w->paramID)) { if (firstNew < 0) firstNew = i; }
                    else lastOld = i;
                }
            check (firstNew > lastOld, "the new parameters come after every older one (automation in old projects still points at the right knob)");
            check (numEngineRecipes() == 32 && engineRecipeNames().size() == 33, "32 engines, and Custom for a sound set by hand");
            check (p.getCurrentPresetName() == "Low Rider" && ! p.isModified(), "the plug-in opens on the first performance preset");
        }

        {   // with every amount at zero the layer is out of the way: not one sample changes
            bool same = true;
            for (int preset : { 0, 9, 17, 24, 30 })
            {
                BassProcessor a;  a.loadFactoryPreset (preset);
                const auto ref = playNote (a, 40, 0.8, 0.4);
                BassProcessor b;  b.loadFactoryPreset (preset);
                for (int e = 0; e < numEnvs; ++e)
                {
                    b.setLibraryShape (e, 21);  setParam (b, envId (e, "loop"), 1.0f);  setParam (b, envId (e, "drift"), 1.0f);
                    setParam (b, envSpeedId (e), isPitchEnv (e) ? 50.0f : 8.0f);
                }
                for (const char* id : { "mod_depth", "mod_smooth", "mod_contrast", "imp_colour", "imp_out", "x_mix", "band_res" }) setParam (b, id, 1.0f);
                setParam (b, "pitch_hold", 1.0f);
                same = same && sameSound (ref, playNote (b, 40, 0.8, 0.4));
            }
            check (same, "with every envelope amount at zero nothing changes, whatever the shapes, rates and modifiers are (five older presets, sample for sample)");
        }

        {   // a project saved before the layer existed
            BassProcessor p;  p.loadFactoryPreset (10);
            setParam (p, "glide", 222.0f);
            MemoryBlock state;  p.getStateInformation (state);
            auto xml = AudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize());
            const auto newIds = performanceParameterIds();
            for (int i = xml->getNumChildElements(); --i >= 0;)
            {
                auto* c = xml->getChildElement (i);
                if (c->hasTagName ("SHAPES") || newIds.contains (c->getStringAttribute ("id"))) xml->removeChildElement (c, true);
            }
            MemoryBlock old;  AudioProcessor::copyXmlToBinary (*xml, old);
            BassProcessor q;                                                // opens on a performance preset: envelopes up, an engine chosen
            setParam (q, "width", 1.0f);  setParam (q, "seed", 77.0f);
            q.setStateInformation (old.getData(), (int) old.getSize());
            bool neutral = true;
            for (int e = 0; e < numEnvs; ++e) neutral = neutral && std::abs (getParam (q, envId (e, "amt"))) < 1.0e-6f && q.getShapeLibraryIndex (e) == defaultShapeIndex (e);
            neutral = neutral && getParam (q, "width") < 1.0e-6f && getParam (q, "seed") < 0.5f && (int) getParam (q, "core_engine") == 0
                   && std::abs (getParam (q, "glide_mix") - 1.0f) < 1.0e-6f && std::abs (getParam (q, "vel_sens") - 1.0f) < 1.0e-6f && (int) getParam (q, "oct_shift") == 1;
            check (neutral, "a project saved by the older version loads with the envelopes, seed, width and octave jump out of the way");
            check (std::abs (getParam (q, "glide_fall") - 222.0f) < 2.0f, "and its one glide time goes for up and down");
            BassProcessor r;  r.loadFactoryPreset (10);  setParam (r, "glide", 222.0f);  setParam (r, "glide_fall", 222.0f);
            check (sameSound (playNote (q, 40, 0.8, 0.4), playNote (r, 40, 0.8, 0.4)), "and it sounds the same, sample for sample");
        }

        {   // pitch impact, pitch drop, hold, absolute
            BassProcessor p;  plainSine (p);
            const float ref = pitchOf (playNote (p, 45, 0.8, 0.1), 0.3, 0.7);
            setEnv (p, envPitchImpact, 12.0f, 18, 150.0f);
            auto b = playNote (p, 45, 0.8, 0.1);
            const float early = pitchOf (b, 0.0, 0.012), late = pitchOf (b, 0.4, 0.7);
            std::cout << "      pitch impact +12: starts " << String (semis (early, ref), 1) << " st above, settles at " << String (semis (late, ref), 2) << std::endl;
            check (semis (early, ref) > 6.0f && std::abs (semis (late, ref)) < 0.1f, "pitch impact: the note starts high and falls onto its pitch");
            setParam (p, "pi_abs", 1.0f);  setParam (p, envId (envPitchImpact, "amt"), 0.0f);                      // absolute: every note starts from middle C
            setParam (p, envSpeedId (envPitchImpact), 2000.0f);  p.setLibraryShape (envPitchImpact, 0);
            const float lowNote = pitchOf (playNote (p, 33, 0.5, 0.1), 0.1, 0.4), highNote = pitchOf (playNote (p, 52, 0.5, 0.1), 0.1, 0.4);
            std::cout << "      absolute: A1 starts at " << String (lowNote, 1) << " Hz, E3 at " << String (highNote, 1) << " Hz" << std::endl;
            check (std::abs (semis (lowNote, 261.63f)) < 0.3f && std::abs (semis (highNote, 261.63f)) < 0.3f, "pitch impact, absolute: every note starts from the same set pitch");

            plainSine (p);
            setEnv (p, envPitchDrop, 12.0f, 6, 300.0f);
            b = playNote (p, 57, 1.0, 0.1);
            const float ref57 = 220.0f;
            std::cout << "      pitch drop 12: " << String (semis (pitchOf (b, 0.0, 0.03), ref57), 1) << " st at the start, " << String (semis (pitchOf (b, 0.14, 0.16), ref57), 1)
                      << " half way, " << String (semis (pitchOf (b, 0.5, 0.9), ref57), 2) << " after" << std::endl;
            check (std::abs (semis (pitchOf (b, 0.5, 0.9), ref57) + 12.0f) < 0.15f && semis (pitchOf (b, 0.14, 0.16), ref57) < -4.0f && semis (pitchOf (b, 0.14, 0.16), ref57) > -8.0f,
                   "pitch drop: the note falls by the set amount over the set time, along the drawn line");
            setParam (p, "pitch_hold", 1.0f);  setParam (p, "pitch_hold_ms", 300.0f);  setParam (p, envId (envPitchDrop, "rel"), 60.0f);
            b = playNote (p, 57, 1.0, 0.1);
            check (std::abs (semis (pitchOf (b, 0.26, 0.3), ref57) + 12.0f) < 1.0f && std::abs (semis (pitchOf (b, 0.6, 0.9), ref57)) < 0.15f,
                   "hold: the pitch envelopes last a set time, then let the note back to its pitch (gate: they stay as long as it sounds)");
        }

        {   // core gain, looping, drift, sync
            BassProcessor p;  brightSaw (p);
            setEnv (p, envGain, 1.0f, 14, 1.0f, true);                             // four gates a bar: at 120 BPM on for 0.25 s, off for 0.25 s
            auto b = playNote (p, 40, 2.4, 0.2);
            const float on1 = rmsOf (b, 0.05, 0.2), off1 = rmsOf (b, 0.3, 0.45), on2 = rmsOf (b, 2.05, 2.2), off2 = rmsOf (b, 2.3, 2.4);
            std::cout << "      core gain, Gate x4 over a bar, looped: on " << String (on1, 3) << " off " << String (off1, 4) << "; second bar on " << String (on2, 3) << " off " << String (off2, 4) << std::endl;
            check (on1 > 0.05f && off1 < 0.02f * on1, "core gain: the drawn line is the level (a gate shape chops the note)");
            check (on2 > 0.05f && off2 < 0.02f * on2, "looping: the shape plays through, then goes round for as long as the note is held");
            setParam (p, envId (envGain, "loop"), 0.0f);
            b = playNote (p, 40, 2.6, 0.2);
            check (rmsOf (b, 2.05, 2.5) < 1.0e-3f, "not looped: the shape plays once and stays at its end");
            setParam (p, envId (envGain, "loop"), 1.0f);  setParam (p, envId (envGain, "ls"), 0.0f);  setParam (p, envId (envGain, "ls"), 0.0625f);  setParam (p, envId (envGain, "le"), 0.1875f);   // half of the first gate and half of its gap: twice as fast
            b = playNote (p, 40, 3.2, 0.2);
            std::cout << "      loop on an eighth: " << String (rmsOf (b, 2.02, 2.1), 3) << " " << String (rmsOf (b, 2.15, 2.23), 4) << " " << String (rmsOf (b, 2.27, 2.35), 3) << " " << String (rmsOf (b, 2.4, 2.48), 4) << std::endl;
            check (rmsOf (b, 2.02, 2.1) > 0.05f && rmsOf (b, 2.15, 2.23) < 0.01f && rmsOf (b, 2.27, 2.35) > 0.05f && rmsOf (b, 2.4, 2.48) < 0.01f,
                   "the loop markers pick the part that goes round (an eighth of the shape: on and off twice as fast)");
            // tempo: at 60 BPM a bar lasts 4 s, so the same gate is on for 0.5 s
            setParam (p, envId (envGain, "ls"), 0.0f);  setParam (p, envId (envGain, "le"), 1.0f);
            { Player t (p);  p.reset();  p.getEngineForTests().setTempo (60.0);  t.on (40);  t.run (1.2);
              std::cout << "      at 60 BPM: " << String (rmsOf (t.out, 0.3, 0.45), 3) << " then " << String (rmsOf (t.out, 0.6, 0.9), 4) << std::endl;
              check (rmsOf (t.out, 0.3, 0.45) > 0.05f && rmsOf (t.out, 0.6, 0.9) < 0.01f, "sync: the envelopes last in bars, so they follow the tempo");
              p.getEngineForTests().setTempo (120.0); }
            setParam (p, "ev_sync", 0.0f);  setParam (p, envSpeedId (envGain), 2.0f);                          // free: twice a second, whatever the tempo
            { Player t (p);  p.reset();  p.getEngineForTests().setTempo (60.0);  t.on (40);  t.run (0.6);
              std::cout << "      free, twice a second: " << String (rmsOf (t.out, 0.02, 0.05), 3) << " then " << String (rmsOf (t.out, 0.08, 0.11), 4) << std::endl;
              check (rmsOf (t.out, 0.02, 0.05) > 0.05f && rmsOf (t.out, 0.08, 0.11) < 0.01f, "free: the rate is in times a second, whatever the tempo");
              p.getEngineForTests().setTempo (120.0); }
            // attack and release fade the envelope's effect in and out
            brightSaw (p);  setParam (p, "wt_ar", 2000.0f);
            setEnv (p, envGain, 1.0f, 0, 1.0f);  setParam (p, envId (envGain, "att"), 400.0f);  setParam (p, envId (envGain, "rel"), 100.0f);
            b = playNote (p, 40, 1.0, 0.6);
            check (rmsOf (b, 0.02, 0.08) < 0.4f * rmsOf (b, 0.6, 0.9) && rmsOf (b, 1.3, 1.5) < 0.02f * rmsOf (b, 0.6, 0.9),
                   "attack and release: an envelope's effect fades in after the key goes down and out after it comes up");
            // drift
            brightSaw (p);  setEnv (p, envGain, 1.0f, 12, 4.0f, true);
            auto steady = playNote (p, 40, 3.0, 0.1);
            setParam (p, envId (envGain, "drift"), 1.0f);
            auto drifting = playNote (p, 40, 3.0, 0.1);
            auto loopLevels = [] (const AudioBuffer<float>& x) { std::vector<float> v; for (int i = 2; i < 5; ++i) v.push_back (rmsOf (x, 0.5 * i, 0.5 * i + 0.5)); return v; };
            const auto s1 = loopLevels (steady), d1 = loopLevels (drifting);
            const float sSpread = *std::max_element (s1.begin(), s1.end()) / *std::min_element (s1.begin(), s1.end());
            const float dSpread = *std::max_element (d1.begin(), d1.end()) / *std::min_element (d1.begin(), d1.end());
            std::cout << "      drift: loop levels spread " << String (sSpread, 4) << " without, " << String (dSpread, 3) << " with" << std::endl;
            check (sSpread < 1.02f && dSpread > 1.03f, "drift: without it every loop is the same; with it the loop wanders");
        }

        {   // colour, bottom, mutate and the seed
            BassProcessor p;  brightSaw (p);  setParam (p, "wt_pos", 0.0f);  setParam (p, "wt_sub", 0.0f);
            setEnv (p, envColour, 1.0f, 6, 1.0f);
            auto b = playNote (p, 33, 2.0, 0.1);
            const float dark = bandLevel (b, 0.05, 0.25, 400.0, 0.0), bright = bandLevel (b, 1.7, 1.95, 400.0, 0.0);
            std::cout << "      colour, Line Up over a bar: above 400 Hz " << String (dark, 4) << " at the start, " << String (bright, 4) << " at the end" << std::endl;
            check (bright > 5.0f * dark, "colour: the line sweeps the synth's own tone (here a sine becoming a square)");

            brightSaw (p);                                                              // the sub: 110 Hz under a 220 Hz note
            auto withSub = playNote (p, 57, 0.6, 0.1);
            setEnv (p, envBottom, 1.0f, 23, 1.0f);
            auto noSub = playNote (p, 57, 0.6, 0.1);
            const float subBefore = bandLevel (withSub, 0.2, 0.5, 0.0, 150.0), subAfter = bandLevel (noSub, 0.2, 0.5, 0.0, 150.0);
            std::cout << "      bottom: below 150 Hz " << String (subBefore, 3) << " with the sub, " << String (subAfter, 3) << " with the line at nothing" << std::endl;
            check (subAfter < 0.35f * subBefore && bandLevel (noSub, 0.2, 0.5, 600.0, 0.0) > 0.9f * bandLevel (withSub, 0.2, 0.5, 600.0, 0.0),
                   "bottom: the line is the level of the sub oscillator, and of nothing else");

            auto seeded = [] (float seed, bool touch) { BassProcessor q;  brightSaw (q);  if (touch) setParam (q, "seed", seed);  return playNote (q, 40, 0.6, 0.2); };
            const auto plain = seeded (0.0f, false);
            check (sameSound (plain, seeded (0.0f, true)), "seed 0: the synths exactly as set");
            const auto s137 = seeded (137.0f, true), s137again = seeded (137.0f, true), s138 = seeded (138.0f, true);
            check (sameSound (s137, s137again) && ! sameSound (s137, plain, 0.01f) && ! sameSound (s137, s138, 0.01f) && rmsOf (s137, 0.2, 0.5) > 0.03f,
                   "seed: each number is one variation of the sound, the same every time it is chosen");
            brightSaw (p);
            int quiet = 0, loud = 0;
            for (int seed = 1; seed <= 999; seed += 37)
            {
                setParam (p, "seed", (float) seed);
                const auto x = playNote (p, 40, 0.4, 0.1);
                if (rmsOf (x, 0.1, 0.4) < 0.03f) ++quiet;
                if (x.getMagnitude (0, x.getNumSamples()) > 0.999f) ++loud;
            }
            check (quiet == 0 && loud == 0, "seeds across the whole range all sound, none clipping");
            setParam (p, "seed", 5.0f);  setEnv (p, envMutate, 1.0f, 6, 1.0f);
            b = playNote (p, 45, 2.0, 0.1);
            auto tone = [] (const AudioBuffer<float>& x, double at) { return bandLevel (x, at, at + 0.15, 500.0, 0.0) / jmax (1.0e-6f, bandLevel (x, at, at + 0.15, 0.0, 200.0)); };
            float lo = 1.0e9f, hi = 0.0f;
            for (int i = 0; i < 9; ++i) { const float v = tone (b, 0.1 + 0.2 * i);  lo = jmin (lo, v);  hi = jmax (hi, v); }
            setParam (p, envId (envMutate, "amt"), 0.0f);
            const auto fixed = playNote (p, 45, 2.0, 0.1);
            float flo = 1.0e9f, fhi = 0.0f;
            for (int i = 0; i < 9; ++i) { const float v = tone (fixed, 0.1 + 0.2 * i);  flo = jmin (flo, v);  fhi = jmax (fhi, v); }
            float worstStep = 0.0f;                                         // the variation moves smoothly as the seed does, also across whole numbers
            for (float sd = 0.0f; sd < 30.0f; sd += 0.01f)
                {
                    float m0[numMutations], m1[numMutations];
                    mutationVector (sd, mutationKind, m0);  mutationVector (sd + 0.01f, mutationKind, m1);
                    for (int i = 0; i < numMutations; ++i) worstStep = jmax (worstStep, std::abs (m1[i] - m0[i]));
                }
            std::cout << "      core mutate, Line Up over a bar: the tone (highs against lows) runs from " << String (lo, 3) << " to " << String (hi, 3) << "; without it " << String (flo, 3) << " to " << String (fhi, 3)
                      << "; largest move for a hundredth of a seed " << String (worstStep, 3) << std::endl;
            check (hi > 1.5f * lo && fhi < 1.1f * flo && worstStep < 0.04f && b.getMagnitude (0, b.getNumSamples()) < 0.999f,
                   "core mutate: the line moves the seed, so the tone travels through variations without a jump");
        }

        {   // the bands: filter, highs, lows, crossover, width
            BassProcessor p;  brightSaw (p);
            const auto ref = playNote (p, 33, 1.0, 0.2);                           // 55 Hz, sub at 27.5
            auto lows = [] (const AudioBuffer<float>& x, double a, double b2) { return bandLevel (x, a, b2, 0.0, 90.0); };
            auto highs = [] (const AudioBuffer<float>& x, double a, double b2) { return bandLevel (x, a, b2, 3000.0, 0.0); };
            const float refLow = lows (ref, 0.3, 0.9), refHigh = highs (ref, 0.3, 0.9), refMid = bandLevel (ref, 0.3, 0.9, 300.0, 900.0);

            setEnv (p, envHighBody, 1.0f, 0, 1.0f);                                // the bands in play, every gain at one: the three add back up
            auto b = playNote (p, 33, 1.0, 0.2);
            std::cout << "      bands in, gains at one: lows " << String (lows (b, 0.3, 0.9) / refLow, 3) << "x, middle " << String (bandLevel (b, 0.3, 0.9, 300.0, 900.0) / refMid, 3)
                      << "x, highs " << String (highs (b, 0.3, 0.9) / refHigh, 3) << "x of the sound without them" << std::endl;
            check (std::abs (lows (b, 0.3, 0.9) / refLow - 1.0f) < 0.06f && std::abs (bandLevel (b, 0.3, 0.9, 300.0, 900.0) / refMid - 1.0f) < 0.06f && std::abs (highs (b, 0.3, 0.9) / refHigh - 1.0f) < 0.06f,
                   "the crossover: lows, middle and highs add back up to the sound that went in");

            setEnv (p, envHighBody, 1.0f, 23, 1.0f);
            b = playNote (p, 33, 1.0, 0.2);
            std::cout << "      high body at nothing: highs " << String (highs (b, 0.3, 0.9) / refHigh, 4) << "x, lows " << String (lows (b, 0.3, 0.9) / refLow, 3) << "x" << std::endl;
            check (highs (b, 0.3, 0.9) < 0.05f * refHigh && std::abs (lows (b, 0.3, 0.9) / refLow - 1.0f) < 0.06f, "high body: the line is the level of the highs; the lows stay");
            setEnv (p, envHighBody, 0.0f, 0, 1.0f);  setEnv (p, envLowBody, 1.0f, 23, 1.0f);
            b = playNote (p, 33, 1.0, 0.2);
            check (lows (b, 0.3, 0.9) < 0.1f * refLow && std::abs (highs (b, 0.3, 0.9) / refHigh - 1.0f) < 0.1f, "low body: the line is the level of the lows; the highs stay");

            setEnv (p, envLowBody, 0.0f, 0, 1.0f);  setEnv (p, envFilterBody, 1.0f, 3, 1.0f);
            b = playNote (p, 33, 2.0, 0.2);
            const float topStart = highs (b, 0.02, 0.15), topEnd = highs (b, 1.7, 1.95);
            std::cout << "      filter body, Line Down over a bar: highs " << String (topStart, 4) << " to " << String (topEnd, 5) << ", lows " << String (lows (b, 1.5, 1.95) / refLow, 2) << "x" << std::endl;
            check (topStart > 30.0f * topEnd && std::abs (lows (b, 1.5, 1.95) / refLow - 1.0f) < 0.1f, "filter body: the line closes the filter over the note, and the lows never go through it");
            setEnv (p, envFilterBody, 0.0f, 0, 1.0f);  setEnv (p, envFilterImpact, 0.8f, 2, 4.0f);
            b = playNote (p, 33, 1.0, 0.2);
            check (highs (b, 0.0, 0.03) > 10.0f * highs (b, 0.5, 0.9) && highs (b, 0.5, 0.9) < 0.3f * refHigh, "filter impact: the filter snaps open at the start of the note and closes by the amount");

            setEnv (p, envFilterImpact, 0.0f, 2, 4.0f);  setEnv (p, envHighImpact, 1.0f, 2, 4.0f);
            setParam (p, "imp_out", 2.0f);                                       // the impact Output knob up: the wavetable's onset has fewer highs than a raw saw
            b = playNote (p, 33, 1.0, 0.2);
            std::cout << "      high impact: highs " << String (highs (b, 0.0, 0.03), 4) << " at the start, " << String (highs (b, 0.5, 0.9), 4) << " later (" << String (highs (b, 0.5, 0.9) / refHigh, 3) << "x the plain sound)" << std::endl;
            check (highs (b, 0.0, 0.03) > 1.5f * highs (b, 0.5, 0.9) && std::abs (highs (b, 0.5, 0.9) / refHigh - 1.0f) < 0.1f, "high impact: a burst of highs at the start, on top of the sound");
            setParam (p, "imp_out", 0.0f);
            b = playNote (p, 33, 1.0, 0.2);
            check (highs (b, 0.0, 0.03) < 1.2f * highs (b, 0.5, 0.9), "the impact Output knob sets how hard the bursts hit (at zero: not at all)");
            setParam (p, "imp_out", 1.0f);  setEnv (p, envHighImpact, 0.0f, 2, 4.0f);  setEnv (p, envLowImpact, 1.0f, 19, 4.0f);
            b = playNote (p, 33, 1.0, 0.2);
            check (lows (b, 0.01, 0.06) > 1.4f * lows (b, 0.5, 0.9) && std::abs (lows (b, 0.5, 0.9) / refLow - 1.0f) < 0.1f, "low impact: a thump of lows at the start");

            // the impact envelopes also push the tone: the Colour knob between them
            p.initPatch();  brightSaw (p);  setParam (p, "wt_pos", 0.0f);  setParam (p, "wt_sub", 0.0f);
            setEnv (p, envHighImpact, 1.0f, 0, 1.0f);  setParam (p, "imp_out", 0.0f);  setParam (p, "imp_colour", 0.0f);
            const float plainTop = bandLevel (playNote (p, 33, 0.6, 0.1), 0.2, 0.5, 400.0, 0.0);
            setParam (p, "imp_colour", 1.0f);
            std::cout << "      impact colour: above 400 Hz " << String (plainTop, 4) << " without, " << String (bandLevel (playNote (p, 33, 0.6, 0.1), 0.2, 0.5, 400.0, 0.0), 4) << " with" << std::endl;
            check (bandLevel (playNote (p, 33, 0.6, 0.1), 0.2, 0.5, 400.0, 0.0) > 5.0f * plainTop, "the impact Colour knob sets how far the impact envelopes also push the synths' tone");

            // the crossover points follow the note, or stay fixed
            brightSaw (p);  setEnv (p, envHighBody, 1.0f, 0, 1.0f);
            setParam (p, "x_mix", 0.0f);  setParam (p, "x_lratio", 2.0f);  setParam (p, "x_hratio", 16.0f);
            { Player t (p);  p.reset();  t.on (33);  t.run (0.2);  const auto a = p.getStatus();  t.off (33);  t.on (45);  t.run (0.2);  const auto c = p.getStatus();
              check (std::abs (a.lowHz - 110.0f) < 3.0f && std::abs (c.lowHz - 220.0f) < 6.0f && std::abs (a.highHz - 880.0f) < 20.0f && std::abs (c.highHz - 1760.0f) < 40.0f,
                     "crossover, ratio: the two points sit at a multiple of the note and move with it"); }
            setParam (p, "x_mix", 1.0f);  setParam (p, "x_lfreq", 200.0f);  setParam (p, "x_hfreq", 3000.0f);
            { Player t (p);  p.reset();  t.on (33);  t.run (0.2);  const auto a = p.getStatus();  t.off (33);  t.on (45);  t.run (0.2);  const auto c = p.getStatus();
              check (std::abs (a.lowHz - 200.0f) < 4.0f && std::abs (c.lowHz - 200.0f) < 4.0f && std::abs (c.highHz - 3000.0f) < 60.0f, "crossover, fixed: the two points stay where they are set"); }

            // width
            auto widthAt = [] (float w) { BassProcessor q;  brightSaw (q);  setEnv (q, envHighBody, 1.0f, 0, 1.0f);  setParam (q, "width", w);  return playNote (q, 33, 1.0, 0.2); };
            const auto narrow = widthAt (0.0f), wide = widthAt (1.0f);
            bool monoSame = narrow.getNumSamples() == wide.getNumSamples();
            for (int i = 0; monoSame && i < narrow.getNumSamples(); ++i)
                monoSame = std::abs ((narrow.getSample (0, i) + narrow.getSample (1, i)) - (wide.getSample (0, i) + wide.getSample (1, i))) < 1.0e-4f;
            const float sideAll = bandLevel (wide, 0.3, 0.9, 0.0, 0.0, true), sideLow = bandLevel (wide, 0.3, 0.9, 0.0, 100.0, true), midAll = bandLevel (wide, 0.3, 0.9, 0.0, 0.0);
            std::cout << "      width up: side " << String (sideAll, 4) << " (below 100 Hz " << String (sideLow, 6) << "), mid " << String (midAll, 3) << std::endl;
            check (monoSame, "width: the mono sum does not change at all");
            check (sideAll > 0.01f && bandLevel (narrow, 0.3, 0.9, 0.0, 0.0, true) < 1.0e-5f && sideLow < 0.02f * sideAll, "width: the highs spread left and right, the lows stay in the centre");
        }

        {   // the modifiers reshape all twelve at once
            BassProcessor p;  Player t (p);
            auto played = [&] (int e) { t.run (0.02);  return p.getEngineForTests().playedShape (e); };
            auto diff = [] (const Shape& a, const Shape& b) { float d = 0.0f; for (int i = 0; i < shapePoints; ++i) d += std::abs (a[(size_t) i] - b[(size_t) i]); return d / (float) shapePoints; };
            auto rough = [] (const Shape& a) { float d = 0.0f; for (int i = 1; i < shapePoints; ++i) d += std::abs (a[(size_t) i] - a[(size_t) i - 1]); return d; };
            auto cuts = [] (const Shape& a) { int n = 0; for (int i = 1; i < shapePoints; ++i) if (std::abs (a[(size_t) i] - a[(size_t) i - 1]) > 0.04f) ++n; return n; };
            p.initPatch();
            for (int e = 0; e < numEnvs; ++e) p.setLibraryShape (e, 7);
            const Shape plain = played (0);
            check (diff (plain, libraryShape (7)) < 1.0e-6f, "modifiers at zero: an envelope plays exactly as drawn");
            setParam (p, "mod_depth", 6.0f);
            bool allMoved = true;  Shape cut0 {};
            for (int e = 0; e < numEnvs; ++e) { const Shape s = played (e);  if (e == 0) cut0 = s;  allMoved = allMoved && diff (s, plain) > 0.03f; }
            std::cout << "      modifiers: a smooth hump has " << cuts (plain) << " cuts as drawn, " << cuts (cut0) << " at depth 6" << std::endl;
            check (allMoved && cuts (plain) == 0 && cuts (cut0) >= 6, "depth: every one of the twelve lines is cut into pieces that move up and down");
            setParam (p, "mod_depth", 2.0f);  const int few = cuts (played (0));
            setParam (p, "mod_depth", 10.0f);  const int many = cuts (played (0));
            std::cout << "      depth 2: " << few << " cuts, depth 10: " << many << std::endl;
            check (few >= 1 && many > 3 * few, "more depth: more, smaller pieces");
            setParam (p, "mod_depth", 6.0f);  setParam (p, "mod_offset", 0.37f);
            check (diff (played (0), cut0) > 0.03f, "offset: slides the pattern along the line");
            setParam (p, "mod_offset", 0.0f);  setParam (p, "mod_smooth", 1.0f);
            check (cuts (played (0)) == 0 && rough (played (0)) < rough (cut0), "smooth: rounds the corners off again");
            setParam (p, "mod_depth", 0.0f);  setParam (p, "mod_smooth", 0.0f);  setParam (p, "mod_contrast", 1.0f);
            const Shape hard = played (0);
            check (hard[12] < plain[12] - 0.1f && hard[64] > 0.99f && std::abs (readShape (hard, 1.0 / 6.0) - 0.5f) < 0.05f, "contrast: the low parts go lower and the high parts higher, around the middle");
            // warping bends a whole shape by one point
            const Shape w = warpShape (libraryShape (6), 0.5f, 0.5f, 0.25f, 0.8f);
            check (std::abs (readShape (w, 0.25) - 0.8f) < 0.02f && w[0] < 0.01f && w[shapePoints - 1] > 0.99f, "warp: the point that was dragged is where it was put, the ends stay");
        }

        {   // glide: up and down at their own speeds, the mix, retrigger, the octave jump
            BassProcessor p;  plainSine (p);
            setParam (p, "glide", 400.0f);  setParam (p, "glide_fall", 20.0f);  setParam (p, "gmode", 2.0f);
            Player t (p);  p.reset();
            t.on (45);  t.run (0.5);  t.on (57);  t.run (0.1);                    // legato, an octave up: 100 ms in
            const float risingAt100 = semis (pitchOf (t.out, 0.585, 0.6), 110.0f);
            t.run (1.0);  t.clear();
            t.off (57);  t.run (0.1);                                            // back down to 45, which is still held
            const float fallingAt100 = semis (pitchOf (t.out, 0.085, 0.1), 110.0f);
            std::cout << "      glide 400 ms up, 20 ms down: 100 ms into an octave up " << String (risingAt100, 1) << " st, 100 ms into the way back " << String (fallingAt100, 2) << " st" << std::endl;
            check (risingAt100 > 3.0f && risingAt100 < 10.0f && std::abs (fallingAt100) < 0.3f, "glide: going up and coming down have their own times");
            setParam (p, "glide_mix", 0.0f);  setParam (p, "glide_fall", 400.0f);
            p.reset();  t.clear();  t.on (45);  t.run (0.3);  t.on (57);  t.run (0.1);
            check (std::abs (semis (pitchOf (t.out, 0.33, 0.4), 220.0f)) < 0.2f, "glide mix at zero: no glide is heard");
            setParam (p, "glide_mix", 0.5f);
            p.reset();  t.clear();  t.on (45);  t.run (0.3);  t.on (57);  t.run (0.05);
            const float half = semis (pitchOf (t.out, 0.32, 0.345), 220.0f);
            check (half < -1.0f && half > -6.5f, "glide mix half way: the note jumps half the distance and glides the rest");
            // retrigger (glide on every note) against legato only
            setParam (p, "glide_mix", 1.0f);  setParam (p, "gmode", 2.0f);
            p.reset();  t.clear();  t.on (45);  t.run (0.3);  t.off (45);  t.run (0.3);  t.clear();  t.on (57);  t.run (0.08);
            const float detached = semis (pitchOf (t.out, 0.04, 0.08), 220.0f);
            setParam (p, "gmode", 1.0f);
            p.reset();  t.clear();  t.on (45);  t.run (0.3);  t.off (45);  t.run (0.3);  t.clear();  t.on (57);  t.run (0.08);
            const float retrig = semis (pitchOf (t.out, 0.04, 0.08), 220.0f);
            check (std::abs (detached) < 0.2f && retrig < -3.0f, "retrigger: the glide runs on every note, not only on tied ones");
            // the octave jump slides at its own times
            plainSine (p);  setParam (p, "oct_rise", 300.0f);  setParam (p, "oct_fall", 20.0f);
            p.reset();  t.clear();  t.on (45);  t.run (0.3);  setParam (p, "oct_shift", 2.0f);  t.run (0.08);
            const float goingUp = semis (pitchOf (t.out, 0.36, 0.38), 110.0f);
            t.run (1.2);
            const float up = semis (pitchOf (t.out, 1.4, 1.58), 110.0f);
            setParam (p, "oct_shift", 1.0f);  t.run (0.3);
            const float back = semis (pitchOf (t.out, 1.7, 1.88), 110.0f);
            check (goingUp > 2.0f && goingUp < 10.0f && std::abs (up - 12.0f) < 0.1f && std::abs (back) < 0.1f, "the octave button: the note slides up an octave over the rise time and back over the fall time");
        }

        {   // velocity sensitivity
            BassProcessor p;  brightSaw (p);  Player t (p);
            auto levelAt = [&] (int vel) { p.reset();  t.clear();  t.on (40, vel);  t.run (0.4);  const float r = t.rms (0.2);  t.off (40);  t.run (0.3);  return r; };
            const float soft1 = levelAt (30), hard1 = levelAt (127);
            setParam (p, "vel_sens", 0.0f);
            const float soft0 = levelAt (30), hard0 = levelAt (127);
            std::cout << "      velocity 30 / 127: " << String (soft1, 3) << " / " << String (hard1, 3) << " at full sensitivity, " << String (soft0, 3) << " / " << String (hard0, 3) << " at none" << std::endl;
            check (hard1 > 1.5f * soft1 && std::abs (hard0 / soft0 - 1.0f) < 0.02f, "velocity sensitivity: from following the keys to every note as loud as the next");
        }

        {   // the engines
            BassProcessor p;  p.initPatch();
            bool allSound = true, allNamed = true;  std::vector<float> tones;  String report;
            for (int i = 1; i <= numEngineRecipes(); ++i)
            {
                p.applyEngine (i);
                allNamed = allNamed && (int) getParam (p, "core_engine") == i;
                const auto b = playNote (p, 36, 0.8, 0.3);
                const float r = rmsOf (b, 0.2, 0.7), pk = b.getMagnitude (0, b.getNumSamples());
                tones.push_back (bandLevel (b, 0.2, 0.7, 500.0, 0.0) / jmax (1.0e-6f, r));
                report << recipes::all()[(size_t) (i - 1)].name << " " << String (r, 2) << (i % 7 == 0 ? "\n      " : "   ");
                if (r < 0.06f || r > 0.5f || pk > 0.99f) { allSound = false;  std::cout << "      " << recipes::all()[(size_t) (i - 1)].name << ": rms " << r << " peak " << pk << std::endl; }
            }
            std::cout << "      " << report << std::endl;
            check (allSound && allNamed, "all 32 engines sound at a sensible level without clipping, and the Engine menu shows which one is in");
            setParam (p, "core_engine", 6.0f);  p.syncEngine();                                   // as the host or the editor would: change the parameter
            const int growlTable = recipes::tableIndex ("Bass Growl");
            check ((int) getParam (p, "wt_table") == growlTable && std::abs (getParam (p, "wt_cut") - 5200.0f) < 20.0f && getParam (p, "wob_filter") < 1.0e-6f,
                   "choosing an engine sets the synth under the hood (Growl: the Bass Growl table)");
            setParam (p, envId (envGain, "amt"), 0.6f);  p.setLibraryShape (envGain, 9);
            p.applyEngine (2);
            check (std::abs (getParam (p, envId (envGain, "amt")) - 0.6f) < 1.0e-4f && p.getShapeLibraryIndex (envGain) == 9, "and leaves the envelopes as they were");
            p.markCustom();
            check ((int) getParam (p, "core_engine") == 0 && (int) getParam (p, "wt_table") == recipes::tableIndex ("Basic Shapes"), "a sound changed by hand under the hood reads Custom, and stays as it is");
        }

        {   // the drawn shapes are part of the patch
            BassProcessor p;
            Shape drawn;
            for (int i = 0; i < shapePoints; ++i) drawn[(size_t) i] = 0.5f + 0.5f * std::sin (0.37f * (float) i) * std::cos (0.011f * (float) i * (float) i);
            p.setShape (envColour, drawn);  p.setLibraryShape (envGain, 17);
            check (p.isModified() && p.getShapeLibraryIndex (envColour) == -1 && p.getShapeLibraryIndex (envGain) == 17, "drawing on an envelope marks the preset modified; a library shape is remembered by name");
            MemoryBlock state;  p.getStateInformation (state);
            BassProcessor q;  q.setStateInformation (state.getData(), (int) state.getSize());
            float worst = 0.0f;
            const Shape back = q.getShape (envColour);
            for (int i = 0; i < shapePoints; ++i) worst = jmax (worst, std::abs (back[(size_t) i] - drawn[(size_t) i]));
            check (worst < 1.0e-4f && q.getShapeLibraryIndex (envColour) == -1 && q.getShapeLibraryIndex (envGain) == 17, "a saved project brings every drawn shape back");
            p.setUserPresetFolder (temp);
            check (p.saveUserPreset ("Drawn").wasOk(), "a user preset saves");
            p.loadFactoryPreset (3);
            check (p.getShapeLibraryIndex (envColour) == defaultShapeIndex (envColour), "a factory preset sets its own shapes");
            worst = 1.0f;
            if (p.loadUserPreset ("Drawn")) { worst = 0.0f;  const Shape u = p.getShape (envColour);  for (int i = 0; i < shapePoints; ++i) worst = jmax (worst, std::abs (u[(size_t) i] - drawn[(size_t) i])); }
            check (worst < 1.0e-4f, "and loads back with its drawn shapes");
            p.deleteUserPreset ("Drawn");
            // the shape reaches the sound
            brightSaw (p);  setParam (p, envId (envGain, "amt"), 1.0f);
            Shape half;  for (int i = 0; i < shapePoints; ++i) half[(size_t) i] = i < shapePoints / 2 ? 1.0f : 0.0f;
            p.setShape (envGain, half);
            const auto b = playNote (p, 40, 2.0, 0.1);
            check (rmsOf (b, 0.2, 0.8) > 0.05f && rmsOf (b, 1.2, 1.9) < 1.0e-3f, "a shape drawn by hand is what plays");
        }

        {   // the performance presets
            BassProcessor p;  Player t (p);
            const auto order = p.getPresetOrder();
            int quiet = 0, loud = 0, performance = 0;  bool finite = true, first = true;  StringArray tags;
            std::vector<std::vector<float>> prints;  StringArray printNames;
            for (size_t n = 0; n < order.size(); ++n)
            {
                const auto& pr = p.getFactoryPresets()[(size_t) order[n]];
                if (pr.tag == "Classic") continue;
                if ((int) n != performance) first = false;
                ++performance;  tags.addIfNotAlreadyThere (pr.tag);
                p.loadFactoryPreset (order[n]);  p.reset();  t.clear();
                t.on (36);  t.run (1.0);  t.off (36);  t.on (43);  t.run (1.0);  t.off (43);  t.run (0.4);
                prints.push_back (fingerprint (t.out));  printNames.add (pr.name);
                const float pk = t.peak(), r = rmsOf (t.out, 0.0, 2.0);
                finite = finite && t.finite();
                if (r < 0.03f) { ++quiet;  std::cout << "      quiet: " << pr.name << " " << r << std::endl; }
                if (pk > 0.99f) { ++loud;  std::cout << "      loud: " << pr.name << " " << pk << std::endl; }
            }
            std::cout << "      " << performance << " performance presets in " << tags.size() << " groups: " << tags.joinIntoString (", ") << std::endl;
            check (performance >= 20 && first && tags.size() >= 4, "at least twenty performance presets, listed first and in groups");
            check (finite && quiet == 0 && loud == 0, "every performance preset sounds at a sensible level without clipping");
            float closest = 1.0e9f;  int ca = 0, cb = 0;  int near = 0;
            for (size_t a = 0; a < prints.size(); ++a)
                for (size_t b = a + 1; b < prints.size(); ++b)
                {
                    const float d = fingerprintDistance (prints[a], prints[b]);
                    if (d < 1.5f && ++near <= 40) std::cout << "      alike: " << printNames[(int) a] << " / " << printNames[(int) b] << " " << String (d, 2) << std::endl;
                    if (d < closest) { closest = d;  ca = (int) a;  cb = (int) b; }
                }
            std::cout << "      the two performance presets that sound most alike: " << printNames[ca] << " and " << printNames[cb]
                      << " (" << String (closest, 2) << " dB apart on average: spectrum over time, width and movement)" << std::endl;
            check (near == 0, "no two performance presets sound alike (every pair at least 1.5 dB apart on average)");
        }

        {   // the last note as a file
            BassProcessor p;  Player t (p);
            t.on (38);  t.run (0.3);  t.off (38);  t.run (0.3);
            const auto file = p.exportLastNote();
            WavAudioFormat wav;
            std::unique_ptr<AudioFormatReader> reader (wav.createReaderFor (file.createInputStream().release(), true));
            bool ok = reader != nullptr && reader->numChannels == 2 && reader->lengthInSamples > (int64) (1.9 * reader->sampleRate);
            float level = 0.0f;
            if (ok) { AudioBuffer<float> b (2, (int) reader->lengthInSamples);  reader->read (&b, 0, b.getNumSamples(), 0, true, true);  level = b.getRMSLevel (0, 0, jmin (b.getNumSamples(), 48000)); }
            check (ok && level > 0.03f && p.getLastNote() == 38 && file.getFileName().contains ("D"), "the last played note exports as a WAV file: one bar of it and its tail, named after the preset and the note");
            file.deleteFile();
        }

        {   // other sample rates, and the cost
            for (double rate : { 44100.0, 96000.0 })
            {
                BassProcessor p;  brightSaw (p);  setEnv (p, envGain, 1.0f, 14, 1.0f, true);  setEnv (p, envFilterBody, 0.6f, 12, 2.0f, true);  setParam (p, "width", 0.5f);
                p.setPlayConfigDetails (0, 2, rate, block);  p.prepareToPlay (rate, block);
                MidiBuffer midi;  midi.addEvent (MidiMessage::noteOn (1, 40, (uint8) 100), 0);
                AudioBuffer<float> all (2, (int) (rate * 0.5));  all.clear();
                for (int pos = 0; pos + block <= all.getNumSamples(); pos += block)
                {
                    AudioBuffer<float> b (all.getArrayOfWritePointers(), 2, pos, block);
                    p.processBlock (b, midi);  midi.clear();
                }
                const float on = all.getRMSLevel (0, (int) (0.05 * rate), (int) (0.15 * rate)), off = all.getRMSLevel (0, (int) (0.3 * rate), (int) (0.15 * rate));
                check (on > 0.05f && off < 0.02f * on, "at " + String (rate / 1000.0, 1) + " kHz the envelopes keep the same timing");
            }
            BassProcessor p;  p.loadFactoryPreset (p.getPresetOrder()[4]);        // Chewer: three envelopes looping, the bands in
            setParam (p, "width", 0.7f);  setParam (p, "seed", 40.0f);
            Player t (p);  t.on (36);
            const auto t0 = Time::getMillisecondCounterHiRes();
            t.run (10.0);
            const double ms = Time::getMillisecondCounterHiRes() - t0;
            std::cout << "      ten seconds of a busy performance preset render in " << String (ms, 0) << " ms (" << String (10000.0 / ms, 0) << " times faster than real time)" << std::endl;
            check (ms < 2500.0, "the layer is cheap: more than four times faster than real time, even unoptimised hosts aside");
        }
    }
}

// ---- the editor: pages, the hood, the two looks, and what the mouse does on the envelopes ------------------------------------------
template <class T>
static void collect (Component& c, std::vector<T*>& out)
{
    for (auto* child : c.getChildren())
    {
        if (auto* t = dynamic_cast<T*> (child)) out.push_back (t);
        collect (*child, out);
    }
}

static void editorChecks()
{
    {   // opens, and draws every page in both looks
        BassProcessor p;  p.initPatch();
        std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
        auto* be = dynamic_cast<BassEditor*> (ed.get());
        check (be != nullptr && ed->getWidth() > 400 && ed->getHeight() > 300 && be->getPage() == BassEditor::pageOscillator && ! be->isAdvanced(),
               "the editor opens at a sensible size on the Oscillator page, hood closed");
        if (be == nullptr) return;
        bool pages = true;
        String counts;
        for (int k = 0; k < BassEditor::numPages; ++k)
        {
            be->showPage (k);
            const auto image = ed->createComponentSnapshot (ed->getLocalBounds(), true, 0.5f);
            pages = pages && be->getPage() == k && be->countShowing (k) > 30 && image.getWidth() > 300;
            counts << be->countShowing (k) << " ";
        }
        check (pages, "all six pages draw (parts on each page: " + counts.trim() + ")");

        be->setAdvanced (false);
        const auto shot = ed->createComponentSnapshot (ed->getLocalBounds(), true, 0.25f);
        const auto edge = shot.getPixelAt (2, shot.getHeight() / 2), glow = shot.getPixelAt (shot.getWidth() / 2, 1);
        check (edge.getBrightness() < 0.15f, "the one look is for the night: the window is black (" + edge.toDisplayString (false) + ")");
        const auto apart = [] (Colour x, Colour y) { return std::abs (x.getRed() - y.getRed()) + std::abs (x.getGreen() - y.getGreen()) + std::abs (x.getBlue() - y.getBlue()); };
        check (apart (edge, glow) <= 6, "and flat: one matte ground from the edge to the top, no glow (" + edge.toDisplayString (false) + " / " + glow.toDisplayString (false) + ")");
        const auto full = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        const auto rule = full.getPixelAt (full.getWidth() / 2, 143);
        check (rule.getBlue() > rule.getGreen() + 60 && rule.getRed() > rule.getGreen() + 40, "a neon purple hairline rules off the top (" + rule.toDisplayString (false) + ")");
        int white = 0, runs = 0, trimmed = 0;                      // the controls: white plates and discs, each edged in black
        const auto isWhite = [&full] (int x, int y) { const auto c = full.getPixelAt (x, y); return c.getBrightness() > 0.93f && c.getSaturation() < 0.06f; };
        const auto isBlack = [&full] (int x, int y) { return full.getPixelAt (x, y).getBrightness() < 0.05f; };   // darker than the ground (0B0711)
        for (int y = 150; y < 760; y += 3)
            for (int x = 12; x < full.getWidth() - 12; ++x)
            {
                if (! isWhite (x, y)) continue;
                const int x0 = x;
                while (x < full.getWidth() - 12 && isWhite (x, y)) ++x;
                white += x - x0;
                if (x - x0 < 6) continue;                          // a run of white wide enough to be a control, not a letter
                ++runs;
                bool inTrim = false;
                for (int d = 1; d <= 3; ++d) inTrim = inTrim || isBlack (x0 - d, y) || isBlack (x - 1 + d, y);
                if (inTrim) ++trimmed;
            }
        check (white > 5000 && runs > 100 && trimmed * 10 >= runs * 7,
               "white controls in a black trim (" + String (white) + " white points; " + String (trimmed) + " of " + String (runs) + " white spans are edged in black)");

        be->showPage (BassEditor::pagePlay);
        const bool opened = be->isAdvanced() && be->getPage() == BassEditor::pagePlay;
        be->setAdvanced (false);
        check (opened && ! be->isAdvanced() && be->getPage() == BassEditor::pageOscillator, "a page under the hood opens Advanced; closing Advanced goes back to the Oscillator page");
    }
    {   // what the editor remembers: the page and the hood, in the same session and in a saved project
        BassProcessor p;  p.initPatch();
        {
            std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
            auto* be = dynamic_cast<BassEditor*> (ed.get());
            be->showPage (BassEditor::pageWavetable);
        }
        std::unique_ptr<AudioProcessorEditor> again (p.createEditor());
        auto* be = dynamic_cast<BassEditor*> (again.get());
        check (be->isAdvanced() && be->getPage() == BassEditor::pageWavetable, "closing and opening the editor keeps the hood and the page");
        MemoryBlock saved;
        p.getStateInformation (saved);
        BassProcessor q;
        q.setStateInformation (saved.getData(), (int) saved.getSize());
        std::unique_ptr<AudioProcessorEditor> other (q.createEditor());
        auto* oe = dynamic_cast<BassEditor*> (other.get());
        check (oe->isAdvanced() && oe->getPage() == BassEditor::pageWavetable, "a saved project opens with the same hood and page");
    }
    {   // drawing, the library, warping and the loop markers
        BassProcessor p;  p.initPatch();
        std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
        auto* be = dynamic_cast<BassEditor*> (ed.get());
        const int e = envGain;
        be->drawOnEnvelope (e, { { 0.0f, 0.2f }, { 0.5f, 0.9f }, { 1.0f, 0.4f } });
        const auto drawn = p.getShape (e);
        check (std::abs (drawn[0] - 0.2f) < 0.01f && std::abs (drawn[shapePoints / 2] - 0.9f) < 0.02f && std::abs (drawn[shapePoints - 1] - 0.4f) < 0.01f
                   && std::abs (drawn[shapePoints / 4] - 0.55f) < 0.02f && p.getShapeLibraryIndex (e) == -1 && be->shownShapeName (e) == "DRAWN",
               "drawing on an envelope: the shape follows the line (0.20, " + String (drawn[shapePoints / 4], 2) + ", " + String (drawn[shapePoints / 2], 2) + ", "
                   + String (drawn[shapePoints - 1], 2) + ") and the library reads " + be->shownShapeName (e));
        be->drawOnEnvelope (e, { { 0.75f, 0.0f } });
        check (p.getShape (e)[(size_t) roundToInt (0.75f * (shapePoints - 1))] < 0.001f && std::abs (p.getShape (e)[shapePoints / 2] - 0.9f) < 0.02f, "a single click moves just the point under it");

        be->stepShape (e, 1);
        const bool first = p.getShapeLibraryIndex (e) == 0 && be->shownShapeName (e) == String (libraryShapeName (0)).toUpperCase();
        be->stepShape (e, -1);
        const bool wrapped = p.getShapeLibraryIndex (e) == numLibraryShapes - 1;
        be->stepShape (e, 1);  be->stepShape (e, 1);
        check (first && wrapped && p.getShapeLibraryIndex (e) == 1 && p.getShape (e) == libraryShape (1),
               "the library arrows step through the shapes and wrap round (now: " + be->shownShapeName (e) + ")");

        p.setLibraryShape (e, 3);                                          // Line Down: 1 at the start, 0 at the end
        const auto before = p.getShape (e);
        be->warpEnvelope (e, { 0.5f, 0.5f }, { 0.25f, 0.5f });
        const auto warped = p.getShape (e);
        check (std::abs (readShape (warped, 0.25) - readShape (before, 0.5)) < 0.03f && std::abs (warped[0] - before[0]) < 0.02f && std::abs (warped[shapePoints - 1] - before[shapePoints - 1]) < 0.02f
                   && p.getShapeLibraryIndex (e) == -1,
               "warping drags the middle of the shape to a quarter of the way along (" + String (readShape (warped, 0.25), 2) + " there now), the ends stay ("
                   + String (warped[0], 2) + " and " + String (warped[shapePoints - 1], 2) + ")");
        be->warpEnvelope (e, { 0.25f, 0.5f }, { 0.25f, 0.8f });
        check (std::abs (readShape (p.getShape (e), 0.25) - 0.8f) < 0.04f, "warping up lifts the shape under the mouse (" + String (readShape (p.getShape (e), 0.25), 2) + ")");

        be->moveLoopMarker (e, false, 0.3f);
        be->moveLoopMarker (e, true, 0.7f);
        const float ls = *p.apvts.getRawParameterValue (envId (e, "ls")), le = *p.apvts.getRawParameterValue (envId (e, "le"));
        be->moveLoopMarker (e, true, 0.1f);                                // the end cannot pass the start
        const float le2 = *p.apvts.getRawParameterValue (envId (e, "le"));
        check (std::abs (ls - 0.3f) < 0.001f && std::abs (le - 0.7f) < 0.001f && le2 > ls + 0.015f && le2 < 0.35f,
               "the loop markers move (" + String (ls, 2) + " to " + String (le, 2) + ") and cannot cross (end stops at " + String (le2, 2) + ")");
        bool all = true;
        for (int k = 0; k < numEnvs; ++k) { be->stepShape (k, 1);  all = all && be->shownShapeName (k).isNotEmpty(); }
        check (all, "all twelve envelopes have a module in the editor");
    }
    {   // the core: engines and seeds; touching a control under the hood makes the engine Custom
        BassProcessor p;  p.initPatch();
        std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
        auto* be = dynamic_cast<BassEditor*> (ed.get());
        const auto engine = [&p] { return roundToInt (p.apvts.getRawParameterValue ("core_engine")->load()); };
        const String atInit = be->shownEngineName();
        be->stepEngine (1);
        const bool first = engine() == 1 && be->shownEngineName() == String (engineRecipeNames()[1]).toUpperCase();
        be->stepEngine (-1);
        const bool wrapped = engine() == numEngineRecipes();
        be->stepEngine (1);  be->stepEngine (1);
        check (atInit == "CUSTOM" && first && wrapped && engine() == 2, "the engine arrows step through the engines and wrap round (now: " + be->shownEngineName() + ")");
        be->stepSeed (1);
        const bool one = roundToInt (p.apvts.getRawParameterValue ("seed")->load()) == 1 && be->shownSeed() == "SEED 001";
        be->stepSeed (-2);
        check (one && roundToInt (p.apvts.getRawParameterValue ("seed")->load()) == 999 && be->shownSeed() == "SEED 999", "the seed arrows count up and down and wrap round (" + be->shownSeed() + ")");

        be->showPage (BassEditor::pageWavetable);
        std::vector<skweepy::bass::ui::Knob*> knobs;
        collect (*ed, knobs);
        skweepy::bass::ui::Knob* drive = nullptr;
        skweepy::bass::ui::Knob* depth = nullptr;
        for (auto* k : knobs) { if (k->paramId() == "wt_drive") drive = k;  if (k->paramId() == "mod_depth") depth = k; }
        check (drive != nullptr && depth != nullptr && knobs.size() > 120, "the editor holds a knob for the parameters (" + String ((int) knobs.size()) + " knobs)");
        if (depth != nullptr && depth->slider.onDragStart) depth->slider.onDragStart();
        if (depth != nullptr) depth->slider.setValue (4.0, sendNotificationSync);
        const bool kept = engine() == 2 && std::abs (p.apvts.getRawParameterValue ("mod_depth")->load() - 4.0f) < 0.01f;
        if (drive != nullptr && drive->slider.onDragStart) drive->slider.onDragStart();
        if (drive != nullptr) drive->slider.setValue (0.9, sendNotificationSync);
        check (kept && engine() == 0 && be->shownEngineName().isNotEmpty(), "turning a knob under the hood makes the engine read Custom; a performance knob does not");
    }
}


// ---- MAP on the screen: the pill and its panel, and the controls that are Bittern's own kind ------------------------------------------
// (the rows of choices, the engine and the seed, the envelope displays and their loop markers, the crossover, the square filter editor)
namespace mapscreen
{
    using skweepy::ui::MapButton;
    using skweepy::ui::MapPanel;
    using skweepy::ui::mapParamProperty;

    bool tagged (const Component& c)                       { return c.getProperties().contains (mapParamProperty); }
    String tagOf (const Component& c)                      { return c.getProperties()[mapParamProperty].toString(); }
    bool shows (const Component& c, const Component& top)
    {
        for (auto* q = &c; q != nullptr && q != &top; q = q->getParentComponent()) if (! q->isVisible()) return false;
        return c.getWidth() > 0 && c.getHeight() > 0;
    }
    // the controls of Bittern's own kinds that name this parameter for MAP, in the order they were made (a picture comes before the
    // spots on it). The knobs and line sliders name their parameter too: they are sliders, and are looked at on their own.
    std::vector<Component*> named (Component& ed, const String& id)
    {
        std::vector<Component*> all, out;
        collect (ed, all);
        for (auto* c : all)
            if (tagged (*c) && tagOf (*c) == id && dynamic_cast<MapButton*> (c) == nullptr && dynamic_cast<Slider*> (c) == nullptr) out.push_back (c);
        return out;
    }
    Component* namedOne (Component& ed, const String& id, int which = 0)
    {
        const auto v = named (ed, id);
        return which < (int) v.size() ? v[(size_t) which] : nullptr;
    }
    // every parameter on its 0..1 scale, and the twelve drawn shapes: what a pick or a drop must leave alone
    struct Everything
    {
        std::vector<float> values;  std::array<Shape, numEnvs> shapes;
        explicit Everything (BassProcessor& p)
        {
            for (auto* q : p.getParameters()) values.push_back (q->getValue());
            for (int e = 0; e < numEnvs; ++e) shapes[(size_t) e] = p.getShape (e);
        }
        bool operator== (const Everything& o) const        { return values == o.values && shapes == o.shapes; }
    };
}

static void mapScreenChecks()
{
    using namespace mapscreen;
    using mapcheck::screen::click;
    {   // the pill, the panel, picking a control, dragging a modulator onto one (CC 20 can be the breath here: 102 is tried)
        BassProcessor p;
        std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
        mapcheck::checkMapUi (*ed, p.modMap, check, 102);
    }

    std::cout << "---- mapping, on the screen: Bittern's own controls" << std::endl;
    BassProcessor p;
    auto& m = p.modMap;
    std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
    auto* be = dynamic_cast<BassEditor*> (ed.get());
    auto* pill = MapButton::findIn (*ed);
    check (be != nullptr && pill != nullptr, "the editor has its MAP pill");
    if (be == nullptr || pill == nullptr) return;
    const auto engineNow = [&p] { return roundToInt (p.apvts.getRawParameterValue ("core_engine")->load()); };
    const int engineAtStart = engineNow();

    {   // where the pill is: beside the loudness pill, clear of its neighbours
        std::vector<skweepy::ui::LoudnessButton*> loud;  std::vector<KickRoomButton*> kick;
        collect (*ed, loud);  collect (*ed, kick);
        const auto at = pill->getBounds();
        bool clear = true;
        for (auto* c : pill->getParentComponent()->getChildren())
            if (c != pill && c->isVisible() && c->getBounds().intersects (at)) clear = false;
        const bool beside = loud.size() == 1 && kick.size() == 1 && loud[0]->getY() == at.getY() && loud[0]->getHeight() == at.getHeight()
                            && at.getX() >= loud[0]->getRight() && at.getX() - loud[0]->getRight() <= 12 && kick[0]->getX() >= at.getRight();
        std::cout << "      the MAP pill: " << at.toString() << "; the loudness pill: " << (loud.size() == 1 ? loud[0]->getBounds().toString() : String ("?"))
                  << "; the kick room pill: " << (kick.size() == 1 ? kick[0]->getBounds().toString() : String ("?")) << std::endl;
        check (at.getWidth() >= 48 && at.getHeight() == 28 && beside && clear, "the MAP pill sits between the loudness pill and the kick room pill, the same height, touching nothing");
    }

    {   // every control that names a parameter names a real one
        std::vector<Component*> all;
        collect (*ed, all);
        int sliders = 0, own = 0, none = 0;  StringArray bad, ids;
        for (auto* c : all)
        {
            if (! tagged (*c)) continue;
            const auto id = tagOf (*c);
            if (id.isEmpty()) ++none;
            else if (m.indexOf (id) < 0) bad.add (id);
            else { ++(dynamic_cast<Slider*> (c) != nullptr ? sliders : own);  ids.addIfNotAlreadyThere (id); }
        }
        std::cout << "      " << sliders + own << " controls name their parameter (" << ids.size() << " different parameters): " << sliders << " knobs and line sliders, "
                  << own << " of Bittern's own kinds; " << none << " say they are no parameter's" << std::endl;
        // Bittern's own kinds: 12 envelope displays and their 24 loop markers, 3 rows of choices, the engine, the seed and the die,
        // the crossover's 2 sides, the filter editor and its 3 readings
        check (bad.isEmpty() && own == numEnvs * 3 + 12 && sliders >= 140 && none == numEnvs,
               "every control that names a parameter for MAP names one that is there" + (bad.isEmpty() ? String() : " (not there: " + bad.joinIntoString (" ") + ")"));
    }

    {   // a knob or a line slider names the parameter it really moves. Tried in a window of its own, which is thrown away: each one
        // is moved to its far end, and the parameter that changed must be the one it names
        BassProcessor other;
        std::unique_ptr<AudioProcessorEditor> window (other.createEditor());
        std::vector<Slider*> all;
        collect (*window, all);
        mapcheck::screen::Witness witness;
        for (auto* q : other.getParameters()) q->addListener (&witness);
        int named = 0, right = 0, plain = 0;  StringArray wrong;
        for (auto* sl : all)
        {
            if (! tagged (*sl)) { ++plain;  continue; }
            ++named;
            auto* q = other.apvts.getParameter (tagOf (*sl));
            witness.reset();
            sl->setValue (mapcheck::screen::farEnd (*sl), sendNotificationSync);
            if (q != nullptr && witness.changed.size() == 1 && witness.changed[0] == q->getParameterIndex()) ++right; else wrong.addIfNotAlreadyThere (tagOf (*sl));
        }
        for (auto* q : other.getParameters()) q->removeListener (&witness);
        check (named >= 140 && right == named && plain == 0, "every knob and line slider names the parameter it really moves (" + String (right) + " of " + String (named) + ")"
                                                                 + (wrong.isEmpty() ? String() : "; not: " + wrong.joinIntoString (" ")));
    }

    be->setAdvanced (true);
    be->showPage (BassEditor::pageOscillator);
    const String loopId = envId (envGain, "loop"), startId = envId (envGain, "ls"), amountId = envId (envGain, "amt");
    if (auto* q = p.apvts.getParameter (loopId)) q->setValueNotifyingHost (1.0f);            // Loop on: the two markers are there
    be->moveLoopMarker (envGain, false, 0.3f);
    be->moveLoopMarker (envGain, true, 0.7f);

    // ---- closed: the spots on the pictures let the mouse through, and the controls do what they always did
    {
        auto* spot = namedOne (*ed, startId);
        auto* display = namedOne (*ed, amountId);
        auto* content = pill->getParentComponent();
        const bool through = spot != nullptr && display != nullptr && content->getComponentAt (content->getLocalPoint (spot, spot->getLocalBounds().getCentre())) == display;
        const auto before = p.getShape (envGain);
        if (display != nullptr) { display->mouseDown (click (*display));  display->mouseUp (click (*display)); }
        const bool drew = p.getShape (envGain) != before;
        p.setShape (envGain, before, p.getShapeLibraryIndex (envGain));
        check (through && drew && ! m.isPicking(), "with the MAP panel closed the envelope display draws as before, and the mouse goes through the marker's MAP spot to it");
    }

    pill->mouseUp (click (*pill));
    auto* panel = pill->getPanel();
    check (panel != nullptr && m.isPicking(), "the MAP panel opens");
    if (panel == nullptr) return;
    auto* host = panel->getParentComponent();
    const int lfoB = m.numOwnSources() + 1;
    const auto centreOf = [&] (Component& c) { return host->getLocalPoint (&c, c.getLocalBounds().getCentre()); };
    const auto clearOf = [&] (Point<int> at)                // the card is in the way: move it, as the player would
    {
        if (panel->getBounds().contains (at)) panel->moveTo ({ at.x > host->getWidth() / 2 ? 4 : host->getWidth(), at.y > host->getHeight() / 2 ? 4 : host->getHeight() });
        return ! panel->getBounds().contains (at);
    };

    // ---- a modulator dropped on each kind of Bittern's own controls finds its parameter, and moves nothing
    {
        struct Try { int page;  String id;  int which;  const char* what; };
        const std::vector<Try> tries {
            { BassEditor::pageOscillator, "gmode", 0, "the glide's row of choices" },
            { BassEditor::pageOscillator, "oct_shift", 0, "the octave jump's row of choices" },
            { BassEditor::pageOscillator, "core_engine", 0, "the engine" },
            { BassEditor::pageOscillator, "seed", 0, "the seed" },
            { BassEditor::pageOscillator, "seed", 1, "the die" },
            { BassEditor::pageOscillator, amountId, 0, "an envelope's display (its amount)" },
            { BassEditor::pageOscillator, startId, 0, "a loop marker" },
            { BassEditor::pageFilters, "x_lfreq", 0, "the crossover's low side" },
            { BassEditor::pageFilters, "x_hfreq", 0, "the crossover's high side" },
            { BassEditor::pageWavetable, bid (0, "cut"), 0, "the filter editor (its cutoff)" },
            { BassEditor::pageWavetable, bid (0, "res"), 0, "the filter editor's Res reading" },
            { BassEditor::pageWavetable, bid (0, "drive"), 0, "the filter editor's Drive reading" },
            { BassEditor::pageStutter, "stut_follow", 0, "the stutter's row of choices" } };
        int good = 0;  StringArray done, failed;
        for (const auto& t : tries)
        {
            be->showPage (t.page);
            auto* c = namedOne (*ed, t.id, t.which);
            bool ok = c != nullptr && shows (*c, *ed) && clearOf (centreOf (*c));
            if (ok)
            {
                const Everything before (p);
                panel->dragTo (lfoB, centreOf (*c));
                const bool outlined = panel->outlined() == host->getLocalArea (c, c->getLocalBounds());
                const int r = panel->dropAt (lfoB, centreOf (*c));
                ok = outlined && r >= 0 && m.route (r).kind == skweepy::map::mod && m.route (r).source == lfoB && m.route (r).param == m.indexOf (t.id) && m.numRoutes() == 1
                     && Everything (p) == before && panel->statusText().contains (" now moves ");
                m.clear();
            }
            if (ok) { ++good;  done.add (t.what); } else failed.add (t.what);
        }
        std::cout << "      dropped LFO B on: " << done.joinIntoString (", ") << std::endl;
        check (good == (int) tries.size(), "a modulator dropped on each of Bittern's own kinds of control is connected to that control's parameter, with nothing moved ("
                                               + String (good) + " of " + String ((int) tries.size()) + (failed.isEmpty() ? String() : "; not: " + failed.joinIntoString (", ")) + ")");

        // Warp is a way of drawing, not a parameter: a probe leaves it alone, and a drop on it connects nothing
        be->showPage (BassEditor::pageOscillator);
        std::vector<TextButton*> buttons;
        collect (*ed, buttons);
        int warps = 0, left = 0;
        for (auto* b : buttons)
            if (b->getButtonText() == "WARP")
            {
                ++warps;
                const bool was = b->getToggleState();
                if (tagged (*b) && tagOf (*b).isEmpty() && panel->probe (*b) < 0 && b->getToggleState() == was) ++left;
                if (shows (*b, *ed) && clearOf (centreOf (*b)) && panel->dropAt (lfoB, centreOf (*b)) >= 0) --left;
            }
        check (warps == numEnvs && left == warps && m.numRoutes() == 0, "the twelve WARP switches are no parameter's: a probe does not flip them, and a drop on one connects nothing");
        m.clear();
        if (panel->litSource() >= 0) panel->clickSource (panel->litSource());      // (a drop that found nothing leaves the modulator lit)
    }

    // ---- with the panel open a click on one of them is a pick: the panel names the parameter, and nothing is left changed
    {
        const auto pickedIs = [&] (const String& id) { panel->tick();  return panel->pickedParam() == m.indexOf (id) && m.indexOf (id) >= 0; };
        const auto press = [&] (Component* c, const String& id, const Everything& before)      // the mouse goes down on it, and up
        {
            if (c == nullptr || ! shows (*c, *ed)) return false;
            c->mouseDown (click (*c));
            const bool picked = pickedIs (id), untouched = Everything (p) == before;
            c->mouseUp (click (*c));
            panel->tick();
            return picked && untouched && Everything (p) == before;
        };

        be->showPage (BassEditor::pageOscillator);
        {   // a row of choices: the lit one (nothing changes), and another (it changes, and is put back)
            auto* row = namedOne (*ed, "gmode");
            Button* lit = nullptr;  Button* other = nullptr;
            if (row != nullptr)
                for (auto* c : row->getChildren())
                    if (auto* b = dynamic_cast<Button*> (c)) { if (b->getToggleState()) lit = b; else other = b; }
            const Everything before (p);
            mapcheck::screen::Witness witness;
            for (auto* q : p.getParameters()) q->addListener (&witness);
            if (lit != nullptr && lit->onClick) lit->onClick();
            const bool sameOne = witness.begins == 1 && witness.ends == 1 && Everything (p) == before && pickedIs ("gmode");
            if (other != nullptr && other->onClick) other->onClick();
            const bool moved = ! (Everything (p) == before);
            const bool another = pickedIs ("gmode");
            for (auto* q : p.getParameters()) q->removeListener (&witness);
            check (lit != nullptr && other != nullptr && sameOne && moved && another && Everything (p) == before && lit->getToggleState(),
                   "a click on a row of choices picks its parameter, on the choice that is lit too, and the choice is put back");
        }
        {   // the engine: picked, and no engine is set up
            auto* stepper = dynamic_cast<skweepy::bass::ui::Stepper*> (namedOne (*ed, "core_engine"));
            const Everything before (p);
            bool arrows = false, name = false;
            if (stepper != nullptr)
            {
                stepper->next.onClick();
                arrows = pickedIs ("core_engine") && Everything (p) == before;
                stepper->name.onClick();
                name = pickedIs ("core_engine") && Everything (p) == before;
            }
            check (arrows && name && engineNow() == engineAtStart && engineAtStart > 0 && ! PopupMenu::dismissAllActiveMenus(),
                   "a click on the engine picks it and sets up nothing (still " + be->shownEngineName() + "); no menu opens");
        }
        {   // the seed and the die: they move the seed, which is put back
            auto* die = dynamic_cast<Button*> (namedOne (*ed, "seed", 1));
            auto* stepper = dynamic_cast<skweepy::bass::ui::Stepper*> (namedOne (*ed, "seed", 0));
            const Everything before (p);
            const bool atZero = roundToInt (p.apvts.getRawParameterValue ("seed")->load()) == 0;      // (the die rolls 1 to 999: never the seed it starts from here)
            bool rolled = false, stepped = false;
            if (die != nullptr && die->onClick) { die->onClick();  rolled = ! (Everything (p) == before) && pickedIs ("seed") && Everything (p) == before; }
            if (stepper != nullptr) { stepper->next.onClick();  stepped = ! (Everything (p) == before) && pickedIs ("seed") && Everything (p) == before; }
            check (atZero && rolled && stepped, "a click on the die or on the seed's arrows picks the seed, and the seed is put back");
        }
        {   // an envelope's display and one of its loop markers
            const Everything before (p);
            const bool display = press (namedOne (*ed, amountId), amountId, before);
            auto* spot = namedOne (*ed, startId);
            const bool found = spot != nullptr && clearOf (centreOf (*spot)) && host->getComponentAt (centreOf (*spot)) == spot;      // (the mouse finds the marker, not the display under it)
            const bool marker = press (spot, startId, before);
            check (display && found && marker, "a click on an envelope's display picks the envelope's amount and draws nothing; a click on a loop marker picks that marker and leaves it where it is"
                                                   + String (display && found && marker ? "" : display ? (found ? " (the marker is not picked)" : " (the marker is not found)") : " (the display is not picked)"));
        }
        be->showPage (BassEditor::pageFilters);
        {
            const Everything before (p);
            const bool low = press (namedOne (*ed, "x_lfreq"), "x_lfreq", before), high = press (namedOne (*ed, "x_hfreq"), "x_hfreq", before);
            check (low && high, "a click on either side of the crossover picks that side's frequency, and the line stays where it is");
        }
        be->showPage (BassEditor::pageWavetable);
        {   // the filter editor, its readings, and a knob under the hood: none of them makes the engine read Custom
            const Everything before (p);
            const bool picture = press (namedOne (*ed, bid (0, "cut"), 0), bid (0, "cut"), before);
            const bool res = press (namedOne (*ed, bid (0, "res")), bid (0, "res"), before), drive = press (namedOne (*ed, bid (0, "drive")), bid (0, "drive"), before);
            check (picture && res && drive, "a click on the filter editor picks the cutoff and moves neither cutoff nor resonance; its Res and Drive readings pick those");

            std::vector<skweepy::bass::ui::Knob*> knobs;
            collect (*ed, knobs);
            skweepy::bass::ui::Knob* level = nullptr;
            for (auto* k : knobs) if (k->paramId() == bid (0, "level")) level = k;
            bool knob = false;
            if (level != nullptr)
            {
                auto* q = p.apvts.getParameter (bid (0, "level"));
                q->beginChangeGesture();
                if (level->slider.onDragStart) level->slider.onDragStart();
                level->slider.setValue (mapcheck::screen::farEnd (level->slider), sendNotificationSync);
                const bool moved = ! (Everything (p) == before), picked = pickedIs (bid (0, "level"));
                q->endChangeGesture();
                panel->tick();
                knob = moved && picked && Everything (p) == before;
            }
            check (knob && engineNow() == engineAtStart, "a knob under the hood that is picked is put back, and the engine still reads " + be->shownEngineName() + ", not Custom");
        }
    }

    // ---- how many of Bittern's parameters have a control on the screen that a drop reaches: every page, and the two cards
    {
        std::vector<bool> reached ((size_t) m.numParams(), false);
        int drops = 0;
        std::array<float, numEnvs> loopWas {};                  // Loop on in every envelope, as the player would: its two markers are only there then
        for (int e = 0; e < numEnvs; ++e)
            if (auto* q = p.apvts.getParameter (envId (e, "loop"))) { loopWas[(size_t) e] = q->getValue();  q->setValueNotifyingHost (1.0f); }
        panel->tick();
        const Everything before (p);
        const auto sweep = [&]
        {
            std::vector<Component*> all;
            mapcheck::screen::collect (static_cast<Component&> (*ed), all, panel);
            for (auto* c : all)
            {
                auto* b = dynamic_cast<Button*> (c);
                const bool usual = dynamic_cast<Slider*> (c) != nullptr || dynamic_cast<ComboBox*> (c) != nullptr || (b != nullptr && b->getClickingTogglesState() && b->getRadioGroupId() == 0);
                if ((! usual && ! tagged (*c)) || dynamic_cast<MapButton*> (c) != nullptr || ! shows (*c, *ed)) continue;
                const auto at = centreOf (*c);
                if (! host->getLocalBounds().contains (at) || ! clearOf (at)) continue;
                const int r = panel->dropAt (lfoB, at);
                ++drops;
                if (r >= 0) reached[(size_t) m.route (r).param] = true;
                m.clear();
                if (panel->litSource() >= 0) panel->clickSource (panel->litSource());
            }
        };
        for (int k = 0; k < BassEditor::numPages; ++k) { be->showPage (k);  sweep(); }
        be->showPage (BassEditor::pageOscillator);

        std::vector<KickRoomButton*> kick;  std::vector<skweepy::ui::LoudnessButton*> loud;
        collect (*ed, kick);  collect (*ed, loud);
        bool onTop = true;
        const auto frontmost = [&] { return host->getChildComponent (host->getNumChildComponents() - 1) == panel; };
        for (auto* k : kick) { k->open();  onTop = onTop && k->isOpen() && frontmost();  sweep();  k->close(); }
        for (auto* l : loud) { l->open();  onTop = onTop && l->isOpen() && frontmost();  sweep();  l->close(); }
        check (kick.size() == 1 && loud.size() == 1 && onTop, "the kick room and loudness cards open under the MAP card, so its title bar can always be reached to drag it aside");

        int n = 0;  StringArray without;
        for (int i = 0; i < m.numParams(); ++i) { if (reached[(size_t) i]) ++n; else without.add (m.paramId (i)); }
        std::cout << "      " << drops << " drops, on every page and on the two cards: " << n << " of " << m.numParams() << " parameters have a control a drop reaches" << std::endl;
        std::cout << "      " << (without.isEmpty() ? String ("none is without one") : "without one (" + String (without.size()) + "): " + without.joinIntoString (" ")) << std::endl;
        check (n == m.numParams() && Everything (p) == before && m.numRoutes() == 0,
               "every parameter has a control that takes a dropped modulator (" + String (n) + " of " + String (m.numParams()) + "), and all those drops left every parameter and shape as it was");
        for (int e = 0; e < numEnvs; ++e)
            if (auto* q = p.apvts.getParameter (envId (e, "loop"))) q->setValueNotifyingHost (loopWas[(size_t) e]);
        panel->tick();
    }

    pill->mouseUp (click (*pill));
    check (! pill->isOpen() && ! m.isPicking() && m.isEmpty(), "the panel closes, and the map is as it was found");
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;

    if (argc >= 2 && String (argv[1]) == "--levels")
    {   // for tuning: each factory preset's level as the checks measure it, and each engine's
        BassProcessor p;  Player t (p);
        const int from = argc >= 3 ? String (argv[2]).getIntValue() : 0;
        for (int i = from; i < (int) p.getFactoryPresets().size(); ++i)
        {
            p.loadFactoryPreset (i);  p.reset();  t.clear();
            t.on (36);  t.run (1.0);  t.off (36);  t.on (43);  t.run (1.0);  t.off (43);  t.run (0.4);
            const float pk1 = t.peak(), r1 = rmsOf (t.out, 0.0, 2.0);
            p.reset();  t.clear();
            float pk2 = 0.0f, r2 = 0.0f;
            for (int n : { 33, 40, 45 })
            {
                const double at = t.out.getNumSamples() / sr;
                t.on (n, 100);  t.run (0.6);
                pk2 = jmax (pk2, t.peak());  r2 = jmax (r2, t.rms (0.3), rmsOf (t.out, at, at + 0.3));
                t.off (n);  t.run (0.15);
            }
            std::cout << "P\t" << i << "\t" << p.getFactoryPresets()[(size_t) i].name << "\t" << r1 << "\t" << pk1 << "\t" << r2 << "\t" << pk2 << (t.finite() ? "" : "\tNAN") << std::endl;
        }
        p.initPatch();
        for (int i = 1; i <= numEngineRecipes(); ++i)
        {
            p.applyEngine (i);
            const auto b = playNote (p, 36, 0.8, 0.3);
            std::cout << "E\t" << i << "\t" << recipes::all()[(size_t) (i - 1)].name << "\t" << rmsOf (b, 0.2, 0.7) << "\t" << b.getMagnitude (0, b.getNumSamples()) << std::endl;
        }
        return 0;
    }
    if (argc == 4 && String (argv[1]) == "--render")
        return renderScore (File::getCurrentWorkingDirectory().getChildFile (argv[2]), File::getCurrentWorkingDirectory().getChildFile (argv[3]));

    if (argc >= 3 && String (argv[1]) == "--png")
    {
        BassProcessor p;                                           // as it opens; a preset index of -1 keeps that
        if (argc >= 4 && String (argv[3]).getIntValue() >= 0) p.loadFactoryPreset (String (argv[3]).getIntValue());
        if (auto* k = std::getenv ("SKWEEPY_SHOT_KICKROOM"); k != nullptr && String (k) == "on")
            if (auto* q = p.apvts.getParameter ("kr_on")) q->setValueNotifyingHost (1.0f);
        std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
        if (auto* be = dynamic_cast<BassEditor*> (ed.get()))
        {
            be->setAdvanced (false);
            be->showPage (argc >= 6 ? String (argv[5]).getIntValue() : 0);
        }
        ed->setSize (ed->getWidth(), ed->getHeight());
        const float scale = argc >= 5 ? String (argv[4]).getFloatValue() : 1.0f;
        if (std::getenv ("SKWEEPY_SHOT_LUFS") != nullptr) skweepy::ui::LoudnessButton::openAllIn (*ed);
        if (std::getenv ("SKWEEPY_SHOT_KICKROOM") != nullptr) skweepy::bass::KickRoomButton::openAllIn (*ed);
        if (std::getenv ("SKWEEPY_SHOT_MAP") != nullptr)               // the MAP panel, with two routes in its list
        {
            auto& m = p.modMap;
            for (int i = 0; i < m.numOwnSources(); ++i)
                if (m.source (i).name == "LFO") m.addModRoute (i, m.indexOf (bid (0, "cut")), 0.35f);
            m.addMidiRoute (102, m.indexOf ("mod_depth"));
            Player t (p);                                              // a held note, so the modulators' meters have something to show
            t.on (36);  t.run (0.37);
            skweepy::ui::MapButton::openAllIn (*ed);
            // SKWEEPY_SHOT_MAP=drag: LFO A held over the first envelope's Amount knob; =drop: let go there
            const String how (std::getenv ("SKWEEPY_SHOT_MAP"));
            std::vector<skweepy::bass::ui::Knob*> knobs;
            collect (*ed, knobs);
            if (auto* b = skweepy::ui::MapButton::findIn (*ed))
                if (auto* panel = b->getPanel())
                    for (auto* k : knobs)
                        if (k->paramId() == envId (envGain, "amt"))
                        {
                            const auto at = panel->getParentComponent()->getLocalPoint (k, k->getLocalBounds().getCentre());
                            if (how == "drag") panel->dragTo (m.numOwnSources(), at);
                            if (how == "drop") panel->dropAt (m.numOwnSources(), at);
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

    const auto temp = File::getSpecialLocation (File::tempDirectory).getChildFile ("skweepy_bass_check_" + String (Time::getMillisecondCounter()));
    temp.createDirectory();

    {   // parameters
        BassProcessor p;  p.initPatch();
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
        check (twelve, "the filter has twelve types");
        bool fx = true;
        for (int k = 0; k < numEngines; ++k)
            for (const char* w : { "lshape", "ron", "don", "flon", "sweep" }) fx = fx && p.apvts.getParameter (bid (k, w)) != nullptr;
        check (fx && p.apvts.getParameter ("an_on") == nullptr && p.apvts.getParameter ("fm_on") == nullptr && p.apvts.getParameter ("wt_on") == nullptr,
               "the synth has its LFO, ring mod, distortion, flanger and Wave Sweep; the analog and FM synths are gone");
        check (p.getFactoryPresets().size() == 312, "312 factory presets");
        {
            StringArray names;  bool sameSettings = false;
            const auto& fp = p.getFactoryPresets();
            for (size_t i = 0; i < fp.size(); ++i)
            {
                names.addIfNotAlreadyThere (fp[i].name);
                for (size_t j = i + 1; j < fp.size(); ++j) sameSettings = sameSettings || (fp[i].values == fp[j].values && fp[i].shapes == fp[j].shapes);
            }
            check (names.size() == (int) fp.size() && ! sameSettings, "every factory preset has its own name and its own settings");
        }
        check (p.getName() == "Bittern" && p.acceptsMidi() && ! p.producesMidi(), "a MIDI-in synth called Bittern");
    }

    {   // out of the box
        BassProcessor p;  p.initPatch();  Player t (p);
        t.run (0.2);
        check (t.rms (0.2) < 1.0e-6f, "silent until played");
        t.on (40);  t.run (0.5);
        std::cout << "      Init, E2: rms " << String (t.rms (0.2), 3) << "  peak " << String (t.peak(), 3) << std::endl;
        check (t.rms (0.2) > 0.03f && t.finite(), "Init: a note sounds with no setup (keyboard velocity, no breath)");
        t.off (40);  t.run (0.8);
        check (t.rms (0.1) < 1.0e-4f, "and stops when the key is released");
    }

    {   // every factory preset: bass notes, level and cleanliness
        BassProcessor p;  p.initPatch();  Player t (p);
        int quiet = 0, loud = 0;  bool allFinite = true;
        StringArray problems;
        for (int i = 0; i < (int) p.getFactoryPresets().size(); ++i)
        {
            p.loadFactoryPreset (i);
            t.clear();
            float pk = 0.0f, r = 0.0f;
            for (int n : { 33, 40, 45 })
            {
                const double at = t.out.getNumSamples() / sr;
                t.on (n, 100);  t.run (0.6);
                pk = jmax (pk, t.peak());  r = jmax (r, t.rms (0.3), rmsOf (t.out, at, at + 0.3));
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

    {   // the twelve filters
        BassProcessor p;  p.initPatch();  Player t (p);
        bool ok = true;  StringArray problems;
        for (int k = 0; k < numEngines; ++k)
            for (int type = 0; type < 12; ++type)
            {
                p.initPatch();  t.clear();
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
        check (ok, "all twelve filter types play finite, audible audio (resonance high)");
    }

    {   // Wave Sweep: the filter envelope moves the wave itself
        BassProcessor p;  p.initPatch();  Player t (p);
        bool ok = true;
        for (int k = 0; k < numEngines; ++k)
        {
            float c[2] {};
            for (int pass = 0; pass < 2; ++pass)
            {
                p.initPatch();  t.clear();
                setParam (p, bid (k, "ftype"), 3.0f);  setParam (p, bid (k, "cut"), 12000.0f);  setParam (p, bid (k, "fenv"), 0.0f);
                setParam (p, bid (k, "sub"), 0.0f);  setParam (p, bid (k, "fs"), 1.0f);  setParam (p, bid (k, "fa"), 1.0f);
                setParam (p, bid (k, "pos"), 0.0f);  setParam (p, bid (k, "posenv"), 0.0f);  setParam (p, bid (k, "table"), 0.0f);
                setParam (p, bid (k, "sweep"), pass == 0 ? 0.0f : 0.8f);
                t.on (45);  t.run (0.5);
                c[pass] = centroid (t, 0.15);
                t.off (45);  t.run (0.4);
            }
            std::cout << "      " << String (engineName (k)).paddedRight (' ', 10) << " centroid, sweep off " << String (c[0], 0) << " Hz, sweep 80% " << String (c[1], 0) << " Hz" << std::endl;
            ok = ok && c[1] > c[0] * 1.5f;
        }
        check (ok, "Wave Sweep (the filter envelope sweeping through the table) brightens the wave");
    }

    {   // a wind controller: breath, legato, glide
        BassProcessor p;  p.initPatch();  Player t (p);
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
        BassProcessor p;  p.initPatch();  Player t (p);
        t.on (40);  t.run (0.1);  t.on (47);  t.run (0.1);
        check (p.getStatus().note == 47, "mono: the newest key plays");
        t.off (47);  t.run (0.1);
        check (p.getStatus().note == 40, "and letting it go falls back to the key still held");
        t.off (40);  t.run (0.5);
    }

    {   // the effects on each synth
        BassProcessor p;  p.initPatch();  Player t (p);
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
        check (ok, "ring mod, distortion (4 types), flanger and LFO play finite audio at a sane level");
    }

    {   // everything at once, at full tilt
        BassProcessor p;  p.initPatch();  Player t (p);
        for (int k = 0; k < numEngines; ++k)
        {
            setParam (p, bid (k, "level"), 1);  setParam (p, bid (k, "res"), 1);  setParam (p, bid (k, "voices"), 4);  setParam (p, bid (k, "sub"), 1);  setParam (p, bid (k, "ron"), 1);
            setParam (p, bid (k, "don"), 1);  setParam (p, bid (k, "ddrive"), 1);  setParam (p, bid (k, "flon"), 1);  setParam (p, bid (k, "flfb"), 1);
        }
        setParam (p, "master", 1.5f);
        t.on (28, 127);  t.run (1.0);
        std::cout << "      everything up: peak " << String (t.peak(), 3) << std::endl;
        check (t.finite() && t.peak() <= 1.0f, "the synth with everything turned up stays finite and under 0 dBFS");
        t.off (28);  t.run (0.5);
    }

    {   // state and user presets
        BassProcessor p;  p.initPatch();
        p.loadFactoryPreset (10);
        setParam (p, "wt_cut", 1234.0f);  setParam (p, "wt_sweep", -0.4f);  setParam (p, "breath_src", 1);
        MemoryBlock state;  p.getStateInformation (state);
        BassProcessor q;  q.initPatch();  q.setStateInformation (state.getData(), (int) state.getSize());
        check (std::abs (getParam (q, "wt_cut") - 1234.0f) < 5.0f && std::abs (getParam (q, "wt_sweep") + 0.4f) < 0.01f && q.getCurrentPresetName() == p.getCurrentPresetName(),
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

    {   // projects saved when Bittern still had an analog and an FM synth beside the wavetable one
        auto oldProject = [] (std::initializer_list<std::pair<const char*, float>> values)
        {
            BassProcessor src;  src.initPatch();
            auto tree = src.apvts.copyState();
            for (const auto& [id, v] : values)
            {
                auto child = tree.getChildWithProperty ("id", id);
                if (! child.isValid()) { child = ValueTree ("PARAM");  child.setProperty ("id", id, nullptr);  tree.appendChild (child, nullptr); }
                child.setProperty ("value", v, nullptr);
            }
            MemoryBlock mb;
            if (const auto xml = tree.createXml()) AudioProcessor::copyXmlToBinary (*xml, mb);
            return mb;
        };
        auto load = [] (BassProcessor& p, const MemoryBlock& mb) { p.initPatch();  p.setStateInformation (mb.getData(), (int) mb.getSize()); };
        BassProcessor p;
        load (p, oldProject ({ { "an_on", 1 }, { "wt_on", 0 }, { "fm_on", 0 }, { "an_shape", 0.0f }, { "an_mix2", 0.0f }, { "an_sub", 0.5f }, { "an_cut", 900.0f }, { "an_level", 0.7f },
                               { "an_don", 1 }, { "an_ddrive", 0.6f }, { "wob_filter", 0.0f }, { "wob_morph", 0.0f }, { "wob_grit", 0.0f } }));
        const auto sine = playNote (p, 45, 0.6, 0.1);
        check ((int) getParam (p, "wt_table") == recipes::tableIndex ("Basic Shapes") && getParam (p, "wt_pos") < 0.01f && (int) getParam (p, "wt_voices") == 1
                   && std::abs (getParam (p, "wt_cut") - 900.0f) < 5.0f && std::abs (getParam (p, "wt_sub") - 0.5f) < 0.01f && getParam (p, "wt_don") > 0.5f
                   && std::abs (getParam (p, "wt_ddrive") - 0.6f) < 0.01f && rmsOf (sine, 0.2, 0.5) > 0.03f,
               "an older analog sound loads as the Basic Shapes table at the same shape, with its filter, sub and effects, and plays");
        MemoryBlock again;  p.getStateInformation (again);
        const auto xml = AudioProcessor::getXmlFromBinary (again.getData(), (int) again.getSize());
        const auto saved = xml != nullptr ? ValueTree::fromXml (*xml) : ValueTree();
        check (saved.isValid() && ! saved.getChildWithProperty ("id", "an_on").isValid() && ! saved.getChildWithProperty ("id", "fm_i1").isValid(), "and saving it again leaves nothing of the old synths behind");

        load (p, oldProject ({ { "an_on", 1 }, { "wt_on", 0 }, { "fm_on", 0 }, { "an_shape", 0.66f }, { "an_mix2", 0.6f }, { "an_det2", 24.0f } }));
        check ((int) getParam (p, "wt_voices") == 2 && std::abs (getParam (p, "wt_detune") - 0.3f) < 0.01f, "two detuned analog oscillators become two voices the same distance apart");
        load (p, oldProject ({ { "an_on", 1 }, { "wt_on", 0 }, { "fm_on", 0 }, { "an_shape", 1.0f }, { "an_pw", 0.2f }, { "an_mix2", 0.0f } }));
        check ((int) getParam (p, "wt_table") == recipes::tableIndex ("Pulse Width") && getParam (p, "wt_pos") > 0.5f, "a narrow analog pulse becomes the Pulse Width table");

        load (p, oldProject ({ { "an_on", 0 }, { "wt_on", 0 }, { "fm_on", 1 }, { "fm_i1", 0.5f }, { "fm_ienv", 0.8f }, { "fm_is", 0.2f }, { "fm_id", 300.0f }, { "fm_cut", 4000.0f },
                               { "wob_filter", 0.0f }, { "wob_morph", 0.0f }, { "wob_grit", 0.0f } }));
        const auto fmNote = playNote (p, 45, 0.6, 0.1);
        check ((int) getParam (p, "wt_table") == recipes::tableIndex ("Digital FM") && getParam (p, "wt_posenv") > 0.2f && std::abs (getParam (p, "wt_posdec") - 300.0f) < 3.0f
                   && std::abs (getParam (p, "wt_cut") - 4000.0f) < 20.0f && rmsOf (fmNote, 0.2, 0.5) > 0.03f,
               "an older FM sound loads as the Digital FM table, its depth envelope as the position envelope, and plays");

        load (p, oldProject ({ { "an_on", 0 }, { "wt_on", 1 }, { "fm_on", 0 }, { "wt_table", 4.0f }, { "wt_pos", 0.3f }, { "wt_posenv", 0.25f }, { "wt_voices", 3.0f }, { "wt_cut", 1234.0f } }));
        check ((int) getParam (p, "wt_table") == 4 && std::abs (getParam (p, "wt_pos") - 0.3f) < 0.01f && std::abs (getParam (p, "wt_posenv") - 0.25f) < 0.01f
                   && (int) getParam (p, "wt_voices") == 3 && std::abs (getParam (p, "wt_cut") - 1234.0f) < 5.0f, "an older wavetable sound loads exactly as it was");

        load (p, oldProject ({ { "an_on", 0 }, { "wt_on", 0 }, { "fm_on", 0 } }));
        const auto none = playNote (p, 45, 0.4, 0.1);
        check (none.getMagnitude (0, none.getNumSamples()) < 1.0e-4f, "and one with every synth switched off stays silent");
    }

    editorChecks();

    {   // out of the box: a big, moving bass. 120 BPM (no host), so the eighth-note wobble goes round 4 times a second
        BassProcessor p;  p.initPatch();
        const auto big = playNote (p, 45, 2.0, 0.3);                       // sounds at 55 Hz
        auto plainer = [] (BassProcessor& x)                                 // the earlier starting sound: one oscillator, no wobble
        {
            for (const char* id : { "wob_filter", "wob_morph", "wob_grit" }) setParam (x, id, 0.0f);
            setParam (x, "wt_voices", 1.0f);  setParam (x, "wt_sub", 0.4f);  setParam (x, "wt_cut", 700.0f);  setParam (x, "wt_drive", 0.15f);
        };
        BassProcessor q;  q.initPatch();  plainer (q);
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

        // each of the four wobble knobs, turned up on its own from a still sound
        for (int k = 0; k < numEngines; ++k)
        {
            auto still = [k] (BassProcessor& x)
            {
                for (const char* id : { "wob_filter", "wob_morph", "wob_grit" }) setParam (x, id, 0.0f);
                setParam (x, bid (k, "fenv"), 0.0f);  setParam (x, bid (k, "voices"), 1.0f);
            };
            BassProcessor s0;  s0.initPatch();  still (s0);
            const auto base = playNote (s0, 45, 2.0, 0.3);  const auto m0 = motionOf (base, 0.3, 1.8);
            BassProcessor s1;  s1.initPatch();  still (s1);  setParam (s1, "wob_filter", 1.0f);
            const auto m1 = motionOf (playNote (s1, 45, 2.0, 0.3), 0.3, 1.8);
            BassProcessor s2;  s2.initPatch();  still (s2);  setParam (s2, "wob_morph", 1.0f);
            const auto o2 = playNote (s2, 45, 2.0, 0.3);
            BassProcessor s3;  s3.initPatch();  still (s3);  setParam (s3, "wob_grit", 1.0f);
            const auto m3 = motionOf (playNote (s3, 45, 2.0, 0.3), 0.3, 1.8);
            BassProcessor s4;  s4.initPatch();  still (s4);  setParam (s4, "wob_filter", 1.0f);  setParam (s4, "wob_rate", 6.0f);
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

    layerChecks (temp);
    kickRoomChecks();
    stutterChecks();

    // wind controllers and MPE
    skweepy::checks::controllerChecks<BassProcessor> ([] (BassProcessor& cp) { cp.initPatch(); }, [] (bool ok, const String& what) { check (ok, what); }, false, 0.5f);

    temp.deleteRecursively();
    {   // the loudness controls
        BassProcessor p;
        loudcheck::Rig rig { p, p.apvts, p.loudness, [&p] { p.loadFactoryPreset (1); } };
        loudcheck::checkLoudness (rig, check);
    }
    {   // MAP: controllers and modulators onto any parameter (the filter cutoff is the one listened to). CC 20 can be the breath
        // here, so the controllers tried are 102 and the eight after it, which Bittern has no use of its own for
        mapcheck::Options o;
        o.param = bid (0, "cut");
        o.cc = 102;
        o.loadPreset = [] (AudioProcessor& p) { static_cast<BassProcessor&> (p).loadFactoryPreset (1); };
        mapcheck::checkMap<BassProcessor> (check, o);
    }
    mapScreenChecks();
    {   // the kick room and the stutter read their settings as heard too: a controller switches each on before its own switch has moved
        BassProcessor p;
        Player t (p);
        p.modMap.addMidiRoute (102, p.modMap.indexOf ("kr_on"));
        p.modMap.addMidiRoute (103, p.modMap.indexOf ("stut_on"));
        t.on (36);  t.run (0.5);
        const bool offFirst = ! p.kickRoom.isActive() && ! p.getStatus().stutEngaged;
        t.cc (102, 127);  t.cc (103, 127);
        bool repeating = false;
        for (int i = 0; i < 20; ++i) { t.run (0.05);  repeating = repeating || p.getStatus().stutEngaged; }
        const bool switchesStill = getParam (p, "kr_on") < 0.5f && getParam (p, "stut_on") < 0.5f;
        check (offFirst && p.kickRoom.isActive() && repeating && switchesStill && t.finite(),
               "a controller mapped to the kick room's switch and to the stutter's turns both on at once, while the two switches themselves have not moved yet");
        p.modMap.serviceMidi();
        check (getParam (p, "kr_on") > 0.5f && getParam (p, "stut_on") > 0.5f, "and then the two switches themselves go on (the host and the screen see them)");
        t.off (36);  t.run (0.2);
    }
    std::cout << (failures == 0 ? "ALL PASSED" : String (failures) + " FAILED") << std::endl;
    return failures == 0 ? 0 : 1;
}
