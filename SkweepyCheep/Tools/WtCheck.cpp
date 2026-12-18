// Runs the wavetable plug-in headlessly: every factory preset, MIDI handling, state and user presets.
//   skweepy_wt_check            the checks
//   skweepy_wt_check --png out.png [preset index] [scale] [page]   render the editor to an image
//   skweepy_wt_check --render score.txt out.wav     play a score through the plug-in (for demo tracks)
//   skweepy_wt_check --keys out.f32                 a keyboard performance on Init and every factory preset, as raw samples (to compare two builds)
#include "ControllerChecks.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>

#include <cstring>
#include <iostream>
#include <set>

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

    // ---- messages at their own times ----------------------------------------------------------------------------------------------
    // Plays a list of timed messages through processBlock, each one on its exact sample, and returns everything that came out.
    struct Timed { double at; MidiMessage m; };

    struct TimedPlayer
    {
        WtProcessor& p;
        std::vector<Timed> score;
        AudioBuffer<float> out { 2, 0 };
        std::vector<int> voices;                 // per block, as the plug-in reports them: how many voices sound, and whether
        std::vector<bool> wind, bass;            // a wind controller is playing and the bass oscillator sounds
        size_t next = 0;
        int pos = 0;

        TimedPlayer (WtProcessor& proc, std::vector<Timed> s) : p (proc), score (std::move (s))
        {
            std::stable_sort (score.begin(), score.end(), [] (const Timed& a, const Timed& b) { return a.at < b.at; });
            p.setPlayConfigDetails (0, 2, sr, block);
            p.prepareToPlay (sr, block);
        }
        void runTo (double seconds)
        {
            const int total = roundToInt (seconds * sr);
            out.setSize (2, total, true, true);
            while (pos < total)
            {
                const int n = jmin (block, total - pos);
                MidiBuffer midi;
                for (; next < score.size() && roundToInt (score[next].at * sr) < pos + n; ++next)
                    midi.addEvent (score[next].m, jmax (0, roundToInt (score[next].at * sr) - pos));
                AudioBuffer<float> b (2, n);
                b.clear();
                p.processBlock (b, midi);
                out.copyFrom (0, pos, b, 0, 0, n);  out.copyFrom (1, pos, b, 1, 0, n);
                const auto st = p.getStatus();
                voices.push_back (st.voices);  wind.push_back (st.wind);  bass.push_back (st.bass);
                pos += n;
            }
        }
        // over a stretch of time, by block
        int blockAt (double seconds) const               { return jlimit (0, (int) voices.size() - 1, roundToInt (seconds * sr) / block); }
        int maxVoices (double from, double to) const     { int m = 0;  for (int i = blockAt (from); i <= blockAt (to); ++i) m = jmax (m, voices[(size_t) i]);  return m; }
        int minVoices (double from, double to) const     { int m = 99;  for (int i = blockAt (from); i <= blockAt (to); ++i) m = jmin (m, voices[(size_t) i]);  return m; }
        bool windAt (double seconds) const               { return wind[(size_t) blockAt (seconds)]; }
        bool bassAt (double seconds) const               { return bass[(size_t) blockAt (seconds)]; }
    };

    AudioBuffer<float> playTimed (WtProcessor& p, std::vector<Timed> score, double seconds)
    {
        TimedPlayer t (p, std::move (score));
        t.runTo (seconds);
        return t.out;
    }

    // A keyboard player, with no breath anywhere: single notes, overlapping notes, a chord, both wheels, the pedal, aftertouch
    // leaned on after the key is down, and the volume and expression controllers at rest. 2.5 seconds.
    std::vector<Timed> keyboardScore()
    {
        auto on = [] (int n, int v) { return MidiMessage::noteOn (1, n, (uint8) v); };
        auto cc = [] (int n, int v) { return MidiMessage::controllerEvent (1, n, v); };
        return {
            { 0.0008, on (60, 100) }, { 0.15, MidiMessage::channelPressureChange (1, 80) }, { 0.25, MidiMessage::channelPressureChange (1, 0) },
            { 0.3001, on (64, 70) }, { 0.45, MidiMessage::pitchWheel (1, 12000) }, { 0.5, cc (1, 90) }, { 0.6, MidiMessage::noteOff (1, 60) },
            { 0.7, cc (64, 127) }, { 0.75, MidiMessage::noteOff (1, 64) }, { 0.8003, on (67, 127) },
            { 0.9, MidiMessage::pitchWheel (1, 8192) }, { 0.9, cc (1, 0) }, { 0.9, cc (7, 100) }, { 0.9, cc (11, 127) },
            { 1.1, cc (64, 0) }, { 1.1, MidiMessage::noteOff (1, 67) },
            { 1.4, on (48, 90) }, { 1.4, on (55, 90) }, { 1.4, on (60, 90) },
            { 1.9, MidiMessage::noteOff (1, 48) }, { 1.9, MidiMessage::noteOff (1, 55) }, { 1.9, MidiMessage::noteOff (1, 60) } };
    }
    constexpr double keyboardScoreSeconds = 2.5;

    // --keys: that performance on Init and on every factory preset, written as raw 32-bit samples (left then right, preset after preset)
    int dumpKeyboard (const File& outFile)
    {
        outFile.deleteFile();
        FileOutputStream stream (outFile);
        if (! stream.openedOk()) { std::cerr << "cannot write " << outFile.getFullPathName() << std::endl;  return 1; }
        const int count = (int) WtProcessor().getFactoryPresets().size();
        for (int i = -1; i < count; ++i)
        {
            WtProcessor p;
            p.setPlayConfigDetails (0, 2, sr, block);
            p.prepareToPlay (sr, block);
            if (i >= 0) p.loadFactoryPreset (i);
            const auto out = playTimed (p, keyboardScore(), keyboardScoreSeconds);
            for (int c = 0; c < 2; ++c) stream.write (out.getReadPointer (c), (size_t) out.getNumSamples() * sizeof (float));
        }
        stream.flush();
        std::cout << "wrote " << outFile.getFullPathName() << " (" << count + 1 << " sounds, " << outFile.getSize() << " bytes)" << std::endl;
        return 0;
    }

    // ---- a made-up NuRAD ----------------------------------------------------------------------------------------------------------
    // What a factory-default NuRAD sends, at the times it sends it (docs/NURAD.md): the breath as CC 2, one message every 6 ms,
    // rising from 20 ms before each note-on; a slur as the new note-on and then the old note-off 2 ms later; every note-off as
    // a note-on with velocity 0; the bite as CC 65 = 127 and then CC 5; the lip as CC 1. All on channel 1.
    struct Nurad
    {
        std::vector<Timed> ev;
        int breathCc = 2, breathNow = 0;

        void cc (double at, int number, int value)       { ev.push_back ({ at, MidiMessage::controllerEvent (1, number, value) }); }
        void noteOn (double at, int note, int velocity)  { ev.push_back ({ at, MidiMessage::noteOn (1, note, (uint8) velocity) }); }
        void noteOff (double at, int note)               { ev.push_back ({ at, MidiMessage::noteOn (1, note, (uint8) 0) }); }
        // the breath moves from where it is to `to`, a message every 6 ms (only when the value changed)
        void breath (double at, int to, double seconds = 0.03)
        {
            const int steps = jmax (1, (int) std::ceil (seconds / 0.006)), from = breathNow;
            for (int i = 1; i <= steps; ++i)
            {
                const int v = from + (to - from) * i / steps;
                if (v != breathNow) cc (at + 0.006 * i, breathCc, v);
                breathNow = v;
            }
        }
        // a tongued note: the breath starts 20 ms before the note-on and goes on rising after it. Velocity -1: taken from the breath.
        void tongue (double at, int note, int level = 100, int velocity = -1)
        {
            breath (at - 0.026, level, 0.042);
            noteOn (at, note, velocity > 0 ? velocity : jlimit (1, 127, level));
        }
        void slur (double at, int from, int to, int velocity = 90)   { noteOn (at, to, velocity);  noteOff (at + 0.002, from); }
        // the breath stops: it falls to nothing, and the note-off comes on the way down
        void stop (double at, int note)                  { breath (at - 0.018, 0, 0.03);  noteOff (at, note); }
        void bite (double at, int amount)
        {
            if (amount > 0) { cc (at, 65, 127);  cc (at + 0.001, 5, amount); }
            else            { cc (at, 5, 0);  cc (at + 0.001, 65, 0); }
        }
        void lip (double at, int value, int number = 1)  { cc (at, number, value); }
    };

    // ---- measuring -----------------------------------------------------------------------------------------------------------------
    int sampleAt (double seconds)                        { return roundToInt (seconds * sr); }
    float rmsOf (const AudioBuffer<float>& b, double from, double to)
    {
        const int a = sampleAt (from), n = jmin (b.getNumSamples(), sampleAt (to)) - a;
        const float l = b.getRMSLevel (0, a, n), r = b.getRMSLevel (1, a, n);
        return std::sqrt (0.5f * (l * l + r * r));
    }
    float peakOf (const AudioBuffer<float>& b, double from, double to)   { return b.getMagnitude (sampleAt (from), jmin (b.getNumSamples(), sampleAt (to)) - sampleAt (from)); }
    bool finiteAll (const AudioBuffer<float>& b)
    {
        for (int c = 0; c < b.getNumChannels(); ++c) for (int i = 0; i < b.getNumSamples(); ++i) if (! std::isfinite (b.getSample (c, i))) return false;
        return true;
    }
    bool sameSamples (const AudioBuffer<float>& a, const AudioBuffer<float>& b)
    {
        if (a.getNumSamples() != b.getNumSamples() || a.getNumChannels() != b.getNumChannels()) return false;
        for (int c = 0; c < a.getNumChannels(); ++c)
            if (std::memcmp (a.getReadPointer (c), b.getReadPointer (c), (size_t) a.getNumSamples() * sizeof (float)) != 0) return false;
        return true;
    }
    // how bright a stretch is: the level of its sample-to-sample changes against its level (higher = more treble)
    float tiltOf (const AudioBuffer<float>& b, double from, double to)
    {
        const float* x = b.getReadPointer (0);
        double d = 0.0, e = 0.0;
        for (int i = sampleAt (from) + 1; i < sampleAt (to); ++i) { d += (double) (x[i] - x[i - 1]) * (x[i] - x[i - 1]);  e += (double) x[i] * x[i]; }
        return e > 0.0 ? (float) std::sqrt (d / e) : 0.0f;
    }
    // The pitch checks play a pure sine, so the pitch can be read off its upward zero crossings (each placed between its two samples).
    std::vector<double> crossings (const AudioBuffer<float>& b, double from, double to)
    {
        std::vector<double> c;
        const float* x = b.getReadPointer (0);
        for (int i = sampleAt (from) + 1; i < jmin (b.getNumSamples(), sampleAt (to)); ++i)
            if (x[i - 1] < 0.0f && x[i] >= 0.0f) c.push_back ((double) (i - 1) + (double) x[i - 1] / ((double) x[i - 1] - (double) x[i]));
        return c;
    }
    // whole cycles counted between the first and the last crossing of the stretch
    float pitchOf (const AudioBuffer<float>& b, double from, double to)
    {
        const auto c = crossings (b, from, to);
        return c.size() >= 2 ? (float) ((double) (c.size() - 1) * sr / (c.back() - c.front())) : 0.0f;
    }
    // how much of one frequency is in a stretch (a full-scale sine reads 1)
    float toneOf (const AudioBuffer<float>& b, double from, double to, double hz)
    {
        const float* x = b.getReadPointer (0) + sampleAt (from);
        const int n = sampleAt (to) - sampleAt (from);
        double re = 0.0, im = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const double w = 0.5 - 0.5 * std::cos (MathConstants<double>::twoPi * i / (n - 1)), a = MathConstants<double>::twoPi * hz * i / sr;
            re += w * x[i] * std::cos (a);  im += w * x[i] * std::sin (a);
        }
        return (float) (4.0 * std::sqrt (re * re + im * im) / n);
    }
    bool nearHz (float hz, double want, double tolerance = 0.01)    { return std::abs ((double) hz / want - 1.0) < tolerance; }
    double noteHz (double note)                          { return 440.0 * std::pow (2.0, (note - 69.0) / 12.0); }
    // how far along the way from one note to another a pitch is: 0 at the first, 1 at the second
    double wayBetween (float hz, int fromNote, int toNote)   { return (std::log2 ((double) hz) - std::log2 (noteHz (fromNote))) / (std::log2 (noteHz (toNote)) - std::log2 (noteHz (fromNote))); }
    // a vibrato: how far the pitch swings each way (cents) and how often (Hz), from the length of every single cycle
    struct Wobble { float cents = 0.0f, hz = 0.0f; };
    Wobble wobbleOf (const AudioBuffer<float>& b, double from, double to)
    {
        const auto c = crossings (b, from, to);
        if (c.size() < 8) return {};
        std::vector<double> when, cents;
        for (size_t i = 0; i + 1 < c.size(); ++i) { when.push_back (0.5 * (c[i] + c[i + 1]) / sr);  cents.push_back (1200.0 * std::log2 (sr / (c[i + 1] - c[i]))); }
        const auto [lo, hi] = std::minmax_element (cents.begin(), cents.end());
        const double mid = 0.5 * (*lo + *hi), depth = 0.5 * (*hi - *lo);
        std::vector<double> ups;                         // each time the pitch comes up through the middle, after having been well below it
        bool below = false;
        for (size_t i = 0; i < cents.size(); ++i)
        {
            if (cents[i] < mid - 0.4 * depth) below = true;
            else if (below && cents[i] >= mid) { ups.push_back (when[i]);  below = false; }
        }
        Wobble w;
        w.cents = (float) depth;
        w.hz = ups.size() >= 2 ? (float) ((double) (ups.size() - 1) / (ups.back() - ups.front())) : 0.0f;
        return w;
    }

    // ---- NuRAD: plug in and play ---------------------------------------------------------------------------------------------------
    void nuradChecks (const File& temp)
    {
        std::cout << "---- NuRAD: a factory-default NuRAD's stream, with nothing set up" << std::endl;
        const auto say = [] (const String& text) { std::cout << "      " << text << std::endl; };
        const auto sine = [] (WtProcessor& p) { setParam (p, pid::osc (0, "pos"), 0.0f); };       // Init, as a pure sine

        {   // the breath is the loudness
            WtProcessor p;  sine (p);
            Nurad n;
            n.tongue (0.10, 69, 110);                    // a note, blown hard
            n.breath (0.60, 45);                         // the same note, softer
            n.breath (1.10, 0);                          // no breath: the fingers stay down, no note-off comes
            n.breath (1.60, 110);                        // and blown again
            TimedPlayer t (p, n.ev);
            t.runTo (2.1);
            const float loud = rmsOf (t.out, 0.35, 0.55), soft = rmsOf (t.out, 0.85, 1.05), none = rmsOf (t.out, 1.35, 1.55), back = rmsOf (t.out, 1.85, 2.05);
            say ("breath 110 -> " + String (loud, 4) + ", 45 -> " + String (soft, 4) + ", 0 -> " + String (none, 7) + ", 110 again -> " + String (back, 4)
                 + "; " + String (pitchOf (t.out, 0.35, 0.55), 2) + " Hz");
            check (t.windAt (0.05) == false && t.windAt (0.2) && loud > 0.02f && nearHz (pitchOf (t.out, 0.35, 0.55), 440.0, 0.002),
                   "the breath (CC 2) is found at once, with no setup: the note sounds, in tune, as a wind instrument's");
            check (soft > 0.05f * loud && soft < 0.6f * loud && back > 0.9f * loud, "the level follows the breath: breath 45 is quieter than 110, and 110 again is as loud as before");
            check (none < 1.0e-5f && t.maxVoices (0.2, 2.0) == 1, "with the breath at 0 the note is silent, though it is still held");

            WtProcessor q;  sine (q);
            Nurad m;
            m.cc (0.02, 2, 0);  m.noteOn (0.10, 69, 100);            // a fixed-velocity note-on that comes before its breath
            m.breath (0.60, 100);
            TimedPlayer u (q, m.ev);
            u.runTo (1.0);
            check (rmsOf (u.out, 0.10, 0.60) < 1.0e-6f && rmsOf (u.out, 0.8, 1.0) > 0.02f, "a note-on with the breath at 0 is silent, and sounds when the breath comes");
        }

        {   // velocity still counts, as it does from a keyboard
            WtProcessor p;  sine (p);
            Nurad n;
            n.tongue (0.10, 69, 100, 30);  n.stop (0.50, 69);
            n.tongue (0.80, 69, 100, 120);  n.stop (1.20, 69);
            TimedPlayer t (p, n.ev);
            t.runTo (1.4);
            const float low = rmsOf (t.out, 0.3, 0.45), high = rmsOf (t.out, 1.0, 1.15);
            say ("the same breath, velocity 30 -> " + String (low, 4) + ", velocity 120 -> " + String (high, 4));
            check (low > 0.005f && high > 1.3f * low, "a tongued note's velocity still sets its level, as from a keyboard (Velocity knob)");
        }

        {   // a tongued note has its attack; a slur moves the pitch and restarts nothing
            WtProcessor p;  sine (p);
            setParam (p, pid::env (0, "att"), 300.0f);
            Nurad n;
            n.tongue (0.10, 60);  n.slur (1.00, 60, 67);  n.stop (1.70, 67);
            n.tongue (2.10, 60);  n.stop (2.90, 60);
            TimedPlayer t (p, n.ev);
            t.runTo (3.1);
            const float early1 = rmsOf (t.out, 0.15, 0.17), full1 = rmsOf (t.out, 0.80, 0.95), early2 = rmsOf (t.out, 2.15, 2.17), full2 = rmsOf (t.out, 2.75, 2.88);
            float lowest = 10.0f, highest = 0.0f;                       // 10 ms steps from 30 ms before the slur to 100 ms after it, against the level before
            for (double at = 0.97; at < 1.10; at += 0.01) { const float r = rmsOf (t.out, at, at + 0.01) / full1;  lowest = jmin (lowest, r);  highest = jmax (highest, r); }
            const float before = pitchOf (t.out, 0.8, 0.98), after = pitchOf (t.out, 1.05, 1.3);
            say ("attack 300 ms: 50-70 ms after a tongued note-on the level is " + String (early1 / full1, 2) + " and " + String (early2 / full2, 2) + " of full");
            say ("the slur: " + String (before, 2) + " Hz -> " + String (after, 2) + " Hz; level around it " + String (lowest, 3) + " to " + String (highest, 3)
                 + " of the level before; voices " + String (t.minVoices (0.2, 1.6)) + " to " + String (t.maxVoices (0.2, 1.6)));
            check (early1 < 0.5f * full1 && early2 < 0.5f * full2 && full1 > 0.02f, "a tongued note starts the envelopes: each one has its attack");
            check (lowest > 0.89f && highest < 1.12f, "a slur does not re-attack: the level stays within 1 dB of what it was, with no dip and no burst");
            check (t.minVoices (0.2, 1.6) == 1 && t.maxVoices (0.2, 1.6) == 1, "and it is one voice all the way through");
            check (nearHz (before, noteHz (60), 0.002) && nearHz (after, noteHz (67), 0.002), "the slur moves the pitch to the new note");
        }

        {   // the bite glides the slurs; harder is longer
            WtProcessor p;  sine (p);
            Nurad n;
            n.tongue (0.10, 60);
            n.slur (0.60, 60, 67);                                   // no bite
            n.slur (1.00, 67, 60);
            n.bite (1.20, 127);  n.slur (1.40, 60, 67);              // bitten hard: 250 ms
            n.bite (2.00, 40);   n.slur (2.20, 67, 60);              // bitten lightly: 79 ms
            n.bite (2.80, 0);    n.slur (3.00, 60, 67);              // let go
            n.stop (3.50, 67);
            TimedPlayer t (p, n.ev);
            t.runTo (3.7);
            const float open = pitchOf (t.out, 0.61, 0.65), hard = pitchOf (t.out, 1.45, 1.50), hardEnd = pitchOf (t.out, 1.85, 1.98);
            const float light = pitchOf (t.out, 2.25, 2.30), released = pitchOf (t.out, 3.01, 3.05);
            const double hardWay = wayBetween (hard, 60, 67), lightWay = wayBetween (light, 67, 60);
            say ("slur C4 > G4. No bite: " + String (open, 1) + " Hz 10-50 ms after. Bitten hard (250 ms): " + String (hard, 1) + " Hz at 50-100 ms, " + String (hardWay, 2)
                 + " of the way; then " + String (hardEnd, 1) + " Hz. Bitten lightly: " + String (lightWay, 2) + " of the way at 50-100 ms. Let go: " + String (released, 1) + " Hz");
            check (nearHz (open, noteHz (67), 0.003) && nearHz (released, noteHz (67), 0.003), "with no bite a slur is on the new note at once");
            check (hard > noteHz (60) * 1.03 && hard < noteHz (67) * 0.97 && nearHz (hardEnd, noteHz (67), 0.003),
                   "with the bite on (CC 65 + CC 5), 20 to 40 % of the way through the 250 ms the pitch is between the two notes, and it arrives");
            check (lightWay > hardWay + 0.15 && t.maxVoices (0.2, 3.4) == 1, "a lighter bite is a shorter glide, and gliding is still one voice");

            WtProcessor q;  sine (q);                                // the preset's own glide time is the longest the bite can make
            setParam (q, "glide", 800.0f);
            Nurad m;
            m.tongue (0.10, 60);  m.slur (0.60, 60, 67);  m.slur (1.00, 67, 60);
            m.bite (1.20, 127);   m.slur (1.40, 60, 67);  m.stop (4.00, 67);
            TimedPlayer u (q, m.ev);
            u.runTo (4.1);
            const float own = pitchOf (u.out, 1.56, 1.72);
            say ("glide time 800 ms, glide off. No bite: " + String (pitchOf (u.out, 0.61, 0.65), 1) + " Hz at once. Bitten hard: " + String (own, 1) + " Hz at 160-320 ms, "
                 + String (wayBetween (own, 60, 67), 2) + " of the way; " + String (pitchOf (u.out, 3.6, 3.95), 1) + " Hz in the end");
            check (nearHz (pitchOf (u.out, 0.61, 0.65), noteHz (67), 0.003) && own > noteHz (60) * 1.03 && own < noteHz (67) * 0.97 && nearHz (pitchOf (u.out, 3.6, 3.95), noteHz (67), 0.003),
                   "where the preset has a glide time (800 ms, glide off) the bite glides up to that: between the notes 20 to 40 % of the way through, at once without the bite");

            WtProcessor r;  sine (r);                                // a preset that glides by itself needs no bite
            setParam (r, "glide", 300.0f);  setParam (r, "gmode", 2.0f);
            Nurad k;
            k.tongue (0.10, 60);  k.slur (0.60, 60, 67);  k.stop (1.50, 67);
            TimedPlayer v (r, k.ev);
            v.runTo (1.6);
            const float self = pitchOf (v.out, 0.66, 0.72);
            check (self > noteHz (60) * 1.03 && self < noteHz (67) * 0.97 && nearHz (pitchOf (v.out, 1.2, 1.45), noteHz (67), 0.003), "a preset that glides (legato glide, 300 ms) glides its slurs without the bite");
        }

        {   // the lip is vibrato
            WtProcessor p;  sine (p);
            Nurad n;
            n.tongue (0.10, 69);
            n.lip (0.50, 127);  n.lip (2.50, 0);                     // full lip, then none
            n.lip (3.50, 64);   n.lip (5.50, 0);                     // half
            n.lip (6.50, 127, 4);                                    // older firmware: CC 4
            TimedPlayer t (p, n.ev);
            t.runTo (8.6);
            const auto full = wobbleOf (t.out, 0.9, 2.45), none = wobbleOf (t.out, 2.9, 3.45), half = wobbleOf (t.out, 3.9, 5.45), old = wobbleOf (t.out, 6.9, 8.5);
            say ("lip 127: +/-" + String (full.cents, 1) + " cents at " + String (full.hz, 2) + " Hz; lip 0: +/-" + String (none.cents, 2) + " cents; lip 64: +/-" + String (half.cents, 1)
                 + " cents; CC 4 = 127: +/-" + String (old.cents, 1) + " cents at " + String (old.hz, 2) + " Hz");
            check (std::abs (full.cents - 35.0f) < 2.0f && std::abs (full.hz - 5.5f) < 0.15f, "the lip sensor (CC 1) at full is a vibrato of 5.5 Hz, 35 cents each way");
            check (none.cents < 0.5f && std::abs (half.cents - 17.6f) < 1.5f, "there is none with the lip off, and half the lip is half the depth");
            check (std::abs (old.cents - 35.0f) < 2.0f && std::abs (old.hz - 5.5f) < 0.15f, "the lip sensor of older firmware (CC 4) does the same");
        }

        {   // pitch bend: the thumb pads and the lever
            WtProcessor p;  sine (p);
            Nurad n;
            n.tongue (0.10, 57);
            n.ev.push_back ({ 0.50, MidiMessage::pitchWheel (1, 16383) });
            n.ev.push_back ({ 1.00, MidiMessage::pitchWheel (1, 0) });
            TimedPlayer t (p, n.ev);
            t.runTo (1.5);
            const float up = pitchOf (t.out, 0.7, 0.95), down = pitchOf (t.out, 1.2, 1.45);
            say ("A3 with the bend full up: " + String (up, 2) + " Hz; full down: " + String (down, 2) + " Hz");
            check (nearHz (up, noteHz (59), 0.002) && nearHz (down, noteHz (55), 0.002), "pitch bend full up is +2 semitones, full down -2");
        }

        {   // the NuRAD's housekeeping, and its panic
            struct Take { std::unique_ptr<WtProcessor> p;  std::unique_ptr<TimedPlayer> t; };
            const auto play = [&sine] (bool housekeeping)
            {
                Take take;
                take.p = std::make_unique<WtProcessor>();  sine (*take.p);
                Nurad n;
                n.tongue (0.10, 69);
                if (housekeeping) { n.cc (0.50, 7, 100);  n.cc (0.501, 11, 127); }
                n.cc (1.20, 123, 0);                                 // the breath is still there
                take.t = std::make_unique<TimedPlayer> (*take.p, n.ev);
                take.t->runTo (1.8);
                return take;
            };
            const auto plain = play (false), busy = play (true);
            const auto& a = plain.t;  const auto& b = busy.t;
            check (rmsOf (a->out, 0.6, 1.1) > 0.02f && sameSamples (a->out, b->out), "CC 7 = 100 and CC 11 = 127 change nothing when the breath is CC 2: the same samples with and without them");
            check (rmsOf (b->out, 1.5, 1.8) < 1.0e-4f && b->maxVoices (1.7, 1.8) == 0, "CC 123 (the NuRAD's panic) stops the note, breath or no breath");
        }

        {   // a NuRAD set to send its breath as CC 11: found after two tongued notes
            WtProcessor p;  sine (p);
            Nurad n;
            n.breathCc = 11;
            n.tongue (0.10, 60);  n.stop (0.40, 60);
            n.tongue (0.60, 62);  n.breath (0.90, 0);  n.breath (1.20, 100);  n.stop (1.50, 62);
            n.tongue (1.80, 64);  n.slur (2.10, 64, 67);  n.stop (2.50, 67);
            TimedPlayer t (p, n.ev);
            t.runTo (2.7);
            say ("breath on CC 11: wind playing during note 1: " + String (t.windAt (0.3) ? "yes" : "no") + ", from note 2: " + String (t.windAt (0.7) ? "yes" : "no")
                 + "; note 2 with the breath taken away " + String (rmsOf (t.out, 1.05, 1.2), 6) + ", given back " + String (rmsOf (t.out, 1.35, 1.48), 4));
            check (rmsOf (t.out, 0.2, 0.38) > 0.02f && ! t.windAt (0.3) && t.windAt (0.7), "breath on CC 11 is found after two tongued notes (the first plays by its velocity)");
            check (rmsOf (t.out, 1.05, 1.2) < 1.0e-4f && rmsOf (t.out, 1.35, 1.48) > 0.02f && t.maxVoices (1.9, 2.4) == 1 && nearHz (pitchOf (t.out, 2.2, 2.45), noteHz (67), 0.002),
                   "from then on it is the loudness, and the line is one legato voice");
        }

        {   // the Wind Controller setting
            const auto stream = []
            {
                Nurad n;
                n.cc (0.02, 2, 0);                                   // a breath sensor at rest
                n.noteOn (0.10, 60, 100);  n.slur (0.50, 60, 67);  n.noteOff (0.90, 67);
                return n.ev;
            };
            WtProcessor off;  sine (off);  setParam (off, "wind", 1.0f);
            TimedPlayer a (off, stream());
            a.runTo (1.2);
            check (rmsOf (a.out, 0.2, 0.45) > 0.02f && rmsOf (a.out, 0.6, 0.85) > 0.02f && ! a.windAt (0.3) && ! a.windAt (0.7) && nearHz (pitchOf (a.out, 0.6, 0.85), noteHz (67), 0.002),
                   "Wind = Off: the same stream plays as from a keyboard: the notes sound with the breath at 0");

            WtProcessor on;  sine (on);  setParam (on, "wind", 2.0f);
            Nurad n;
            n.noteOn (0.10, 60, 100);                                // no breath data at all yet
            n.breath (0.60, 100);
            TimedPlayer b (on, n.ev);
            b.runTo (1.0);
            check (b.windAt (0.05) && rmsOf (b.out, 0.0, 0.6) < 1.0e-6f && rmsOf (b.out, 0.8, 1.0) > 0.02f, "Wind = On: it waits for the breath even before any has come: silent, then the note sounds");

            WtProcessor fresh;
            check (std::abs (getParam (fresh, "wind")) < 0.01f && std::abs (getParam (fresh, "wind_bright") - 0.5f) < 0.001f, "Wind starts at Auto, and Breath Brightness at 50 %");

            int same = 0, played = 0;                                // Auto, with no breath anywhere: a keyboard is a keyboard
            for (int preset : { -1, 0, 9, 20, 40, 70, 100, 130 })
            {
                WtProcessor x, y;
                if (preset >= 0) { x.loadFactoryPreset (preset);  y.loadFactoryPreset (preset); }
                setParam (y, "wind", 1.0f);
                const auto ox = playTimed (x, keyboardScore(), keyboardScoreSeconds), oy = playTimed (y, keyboardScore(), keyboardScoreSeconds);
                ++played;
                if (rmsOf (ox, 0.0, keyboardScoreSeconds) > 0.005f && sameSamples (ox, oy) && ! x.getStatus().wind) ++same;
            }
            check (same == played, "Wind = Auto with no breath data: a keyboard performance comes out sample for sample as with Wind = Off (" + String (same) + " of " + String (played) + " sounds)");

            WtProcessor keep;                                        // the setting is the player's, like the quality
            keep.setUserPresetFolder (temp);
            setParam (keep, "wind", 2.0f);
            const bool saved = keep.saveUserPreset ("Wind Test").wasOk();
            setParam (keep, "wind", 1.0f);
            keep.loadFactoryPreset (3);
            const bool afterFactory = std::abs (getParam (keep, "wind") - 1.0f) < 0.01f;
            keep.initPatch();
            const bool afterInit = std::abs (getParam (keep, "wind") - 1.0f) < 0.01f;
            const bool loaded = keep.loadUserPreset ("Wind Test");
            const bool afterUser = std::abs (getParam (keep, "wind") - 1.0f) < 0.01f;
            keep.deleteUserPreset ("Wind Test");
            check (saved && loaded && afterFactory && afterInit && afterUser, "the Wind setting stays as the player set it when presets change (factory, Init and the player's own)");

            MemoryBlock state;                                       // it is saved with the project; an older project, with no such setting, opens on Auto
            keep.getStateInformation (state);
            WtProcessor again;
            again.setStateInformation (state.getData(), (int) state.getSize());
            auto xml = AudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize());
            int removed = 0;
            if (xml != nullptr)
                for (auto* e = xml->getFirstChildElement(); e != nullptr;)
                {
                    auto* following = e->getNextElement();
                    if (e->getStringAttribute ("id").startsWith ("wind")) { xml->removeChildElement (e, true);  ++removed; }
                    e = following;
                }
            MemoryBlock older;
            if (xml != nullptr) AudioProcessor::copyXmlToBinary (*xml, older);
            WtProcessor old;
            setParam (old, "wind", 2.0f);  setParam (old, "wind_bright", 0.9f);
            old.setStateInformation (older.getData(), (int) older.getSize());
            check (std::abs (getParam (again, "wind") - 1.0f) < 0.01f && removed == 2 && std::abs (getParam (old, "wind")) < 0.01f && std::abs (getParam (old, "wind_bright") - 0.5f) < 0.001f,
                   "a project keeps the Wind setting, and a project saved before there was one opens on Auto");
        }

        {   // an MPE controller that does not announce itself, playing one note at a time: its pressure looks like breath at first.
            // Its first chord shows what it is. Both notes of that chord must sound, each on its own voice.
            WtProcessor p;  sine (p);
            std::vector<Timed> ev;
            const auto finger = [&ev] (double at, int channel, int note)
            {
                ev.push_back ({ at, MidiMessage::noteOn (channel, note, (uint8) 100) });
                ev.push_back ({ at + 0.004, MidiMessage::channelPressureChange (channel, 60) });
                ev.push_back ({ at + 0.012, MidiMessage::channelPressureChange (channel, 110) });
            };
            finger (0.10, 2, 57);  ev.push_back ({ 0.40, MidiMessage::noteOff (2, 57) });
            finger (0.60, 2, 60);  ev.push_back ({ 0.90, MidiMessage::noteOff (2, 60) });
            finger (1.10, 2, 57);  finger (1.40, 3, 64);                 // two fingers down together
            ev.push_back ({ 2.00, MidiMessage::noteOff (2, 57) });  ev.push_back ({ 2.00, MidiMessage::noteOff (3, 64) });
            TimedPlayer t (p, ev);
            t.runTo (2.6);
            const float a = toneOf (t.out, 1.6, 1.95, noteHz (57)), e = toneOf (t.out, 1.6, 1.95, noteHz (64));
            say ("an unannounced MPE controller: taken for a wind controller at its second note: " + String (t.windAt (0.8) ? "yes" : "no") + "; at its first chord: "
                 + String (t.windAt (1.7) ? "yes" : "no") + ", " + String (t.maxVoices (1.6, 1.9)) + " voices, A " + String (a, 3) + ", E " + String (e, 3));
            check (! t.windAt (1.7) && t.minVoices (1.6, 1.9) == 2 && a > 0.01f && e > 0.01f && e > 0.4f * a && a > 0.4f * e && t.maxVoices (2.5, 2.6) == 0,
                   "an MPE controller first taken for a wind controller: at its first chord both notes sound, a voice each, and both let go");
        }

        {   // the breath also brightens: it opens a low-pass filter that is on
            const auto tilts = [] (int filterType, float amount, bool filterOn)
            {
                WtProcessor p;
                setParam (p, pid::filt (0, "on"), filterOn ? 1.0f : 0.0f);  setParam (p, pid::filt (0, "type"), (float) filterType);  setParam (p, pid::filt (0, "cut"), 700.0f);
                setParam (p, "wind_bright", amount);
                Nurad n;
                n.tongue (0.10, 57, 120);  n.breath (0.80, 50);
                TimedPlayer t (p, n.ev);
                t.runTo (1.5);
                return std::pair<float, float> (tiltOf (t.out, 0.5, 0.75), tiltOf (t.out, 1.2, 1.45));
            };
            const auto usual = tilts (fLow12, 0.5f, true), none = tilts (fLow12, 0.0f, true), full = tilts (fLadder24, 1.0f, true);
            const auto highPass = tilts (fHigh12, 1.0f, true), noFilter = tilts (fLow12, 1.0f, false);
            say ("brightness at breath 120 against breath 50 (low-pass, 700 Hz): at 50 % " + String (usual.first / usual.second, 2) + " times, at 0 % " + String (none.first / none.second, 3)
                 + ", at 100 % (ladder) " + String (full.first / full.second, 2) + "; a high-pass " + String (highPass.first / highPass.second, 3) + "; no filter " + String (noFilter.first / noFilter.second, 3));
            check (usual.first > 1.25f * usual.second && full.first / full.second > usual.first / usual.second, "more breath is brighter: it opens a low-pass filter that is on, and Breath Brightness sets how far");
            check (std::abs (none.first / none.second - 1.0f) < 0.03f && std::abs (highPass.first / highPass.second - 1.0f) < 0.03f && std::abs (noFilter.first / noFilter.second - 1.0f) < 0.03f,
                   "at 0 % the breath is loudness only, and so it is for a sound with no low-pass filter");
        }

        {   // the bass oscillator follows the line
            WtProcessor p;
            setParam (p, "bass_on", 1.0f);  setParam (p, pid::osc (0, "on"), 0.0f);           // the bass alone: a sine, an octave down
            Nurad n;
            n.tongue (0.10, 60);  n.slur (0.60, 60, 67);
            n.bite (0.90, 127);   n.slur (1.10, 67, 60);
            n.breath (1.70, 0);   n.breath (2.00, 100);
            n.stop (2.40, 60);
            TimedPlayer t (p, n.ev);
            t.runTo (3.0);
            const float first = pitchOf (t.out, 0.3, 0.58), second = pitchOf (t.out, 0.65, 0.88), gliding = pitchOf (t.out, 1.15, 1.20), last = pitchOf (t.out, 1.45, 1.68);
            say ("the bass alone: " + String (first, 2) + " Hz, slurred to " + String (second, 2) + " Hz, bitten and slurred back " + String (gliding, 1) + " Hz on the way, then " + String (last, 2)
                 + " Hz; with the breath at 0 " + String (rmsOf (t.out, 1.9, 2.0), 6));
            check (nearHz (first, noteHz (48), 0.003) && nearHz (second, noteHz (55), 0.003) && nearHz (last, noteHz (48), 0.003) && t.bassAt (0.5) && t.bassAt (1.5),
                   "the bass oscillator follows the wind line: one bass note that moves with each slur");
            check (gliding < noteHz (55) * 0.97 && gliding > noteHz (48) * 1.03, "a bitten slur glides the bass too");
            check (rmsOf (t.out, 1.9, 2.0) < 1.0e-4f && rmsOf (t.out, 2.2, 2.35) > 0.02f && ! t.bassAt (2.95), "the breath is its loudness as well, and it stops with the breath");
        }

        {   // every factory preset under the same phrase: tongue, slur, a bitten slur, the lip, stop
            const auto phrase = [] (bool blown)
            {
                Nurad n;
                n.cc (0.02, 2, 0);
                const auto note = [&] (double at, int key) { if (blown) n.tongue (at, key, 110); else n.noteOn (at, key, 100); };
                note (0.10, 60);  n.slur (0.50, 60, 64);
                n.bite (0.70, 100);  n.slur (0.90, 64, 67);  n.lip (1.00, 100);
                if (blown) n.stop (1.50, 67); else n.noteOff (1.50, 67);
                return n.ev;
            };
            const int count = (int) WtProcessor().getFactoryPresets().size();
            int sounding = 0, clean = 0, oneVoice = 0, silent = 0;
            StringArray problems;
            float quietest = 10.0f, loudest = 0.0f;  String quietestName, loudestName;
            for (int i = 0; i < count; ++i)
            {
                WtProcessor p;
                p.loadFactoryPreset (i);
                const String name (p.getFactoryPresets()[(size_t) i].name);
                TimedPlayer t (p, phrase (true));
                t.runTo (2.0);
                const float r = rmsOf (t.out, 0.1, 1.5), pk = peakOf (t.out, 0.0, 2.0);
                if (pk < quietest) { quietest = pk;  quietestName = name; }
                if (pk > loudest)  { loudest = pk;   loudestName = name; }
                if (r > 0.005f || pk > 0.03f) ++sounding;
                else
                {
                    WtProcessor k;  k.loadFactoryPreset (i);  setParam (k, "wind", 1.0f);
                    TimedPlayer kt (k, phrase (false));  kt.runTo (2.0);
                    problems.add (name + " is too quiet (rms " + String (r, 4) + ", peak " + String (pk, 3) + "; from a keyboard rms " + String (rmsOf (kt.out, 0.1, 1.5), 4) + ", peak " + String (peakOf (kt.out, 0.0, 2.0), 3) + ")");
                }
                if (finiteAll (t.out) && pk < 0.99f) ++clean; else problems.add (name + " peaks at " + String (pk, 3));
                if (t.maxVoices (0.0, 2.0) == 1 && t.windAt (0.3)) ++oneVoice; else problems.add (name + " used " + String (t.maxVoices (0.0, 2.0)) + " voices");

                WtProcessor q;
                q.loadFactoryPreset (i);
                TimedPlayer u (q, phrase (false));
                u.runTo (2.0);
                if (peakOf (u.out, 0.0, 2.0) < 1.0e-5f) ++silent; else problems.add (name + " sounds with the breath at 0 (peak " + String (peakOf (u.out, 0.0, 2.0), 6) + ")");
            }
            say (String (count) + " factory presets: the quietest peaks at " + String (quietest, 3) + " (" + quietestName + "), the loudest at " + String (loudest, 3) + " (" + loudestName + ")");
            for (int i = 0; i < jmin (10, problems.size()); ++i) say ("^ " + problems[i]);
            check (count >= 28 && sounding == count, "every factory preset sounds under the NuRAD's stream (" + String (sounding) + " of " + String (count) + ")");
            check (clean == count, "each stays finite and under full scale (" + String (clean) + " of " + String (count) + ")");
            check (oneVoice == count, "each plays the line as one voice, whatever its voice mode (" + String (oneVoice) + " of " + String (count) + ")");
            check (silent == count, "and each is silent with the breath at 0 (" + String (silent) + " of " + String (count) + ")");
        }

        {   // on the screen: every parameter, the two new ones among them, has a control that a dropped modulator reaches
            using skweepy::ui::MapButton;
            WtProcessor p;
            std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
            auto* we = dynamic_cast<WtEditor*> (ed.get());
            auto& m = p.modMap;
            auto* pill = MapButton::findIn (*ed);
            std::set<int> reached;
            int drops = 0;
            bool unmoved = false;
            if (we != nullptr && pill != nullptr)
            {
                std::vector<float> before;
                for (auto* q : p.getParameters()) before.push_back (q->getValue());
                MapButton::openAllIn (*ed);
                auto* panel = pill->getPanel();
                auto* host = panel != nullptr ? panel->getParentComponent() : nullptr;
                const int lfoA = m.numOwnSources();
                const auto showing = [&ed] (Component* c)            // visible, and so is everything it sits in
                {
                    for (; c != nullptr && c != ed.get(); c = c->getParentComponent()) if (! c->isVisible()) return false;
                    return c != nullptr;
                };
                const auto sweep = [&]
                {
                    std::vector<Component*> all;
                    mapcheck::screen::collect (*ed, all, panel);
                    for (auto* c : all)
                    {
                        const bool control = dynamic_cast<Slider*> (c) != nullptr || dynamic_cast<ComboBox*> (c) != nullptr || dynamic_cast<Button*> (c) != nullptr
                                             || c->getProperties().contains (skweepy::ui::mapParamProperty);
                        if (! control || ! showing (c)) continue;
                        const auto at = host->getLocalPoint (c, c->getLocalBounds().getCentre());
                        if (! host->getLocalBounds().contains (at)) continue;
                        if (panel->getBounds().contains (at)) panel->moveTo ({ at.x > host->getWidth() / 2 ? 4 : host->getWidth(), at.y > host->getHeight() / 2 ? 4 : host->getHeight() });
                        if (panel->getBounds().contains (at)) continue;
                        ++drops;
                        const int r = panel->dropAt (lfoA, at);
                        if (r >= 0) { reached.insert (m.route (r).param);  m.removeRoute (r); }
                        else if (panel->litSource() >= 0) panel->clickSource (panel->litSource());
                    }
                };
                if (panel != nullptr && host != nullptr)
                {
                    for (int page = 0; page < 4; ++page)
                    {
                        we->showPage (page);
                        sweep();
                        std::vector<TextButton*> tabs;               // the 1-4 tabs of the envelopes and the LFOs show the other three sets
                        mapcheck::screen::collect (*ed, tabs, panel);
                        for (auto* tab : tabs)
                            if (tab->getRadioGroupId() == 4711 && showing (tab)) { tab->setToggleState (true, sendNotificationSync);  sweep(); }
                    }
                    skweepy::ui::LoudnessButton::openAllIn (*ed);     // the loudness settings are parameters too
                    panel->toFront (false);
                    sweep();
                }
                unmoved = m.numRoutes() == 0;
                size_t k = 0;
                for (auto* q : p.getParameters()) unmoved = unmoved && std::abs (q->getValue() - before[k++]) < 1.0e-6f;
            }
            StringArray none;
            for (int i = 0; i < m.numParams(); ++i) if (reached.count (i) == 0) none.add (m.paramId (i));
            say (String (drops) + " drops, on the four pages and the loudness panel: " + String ((int) reached.size()) + " of " + String (m.numParams()) + " parameters have a control a drop reaches"
                 + (none.isEmpty() ? String() : "; none for: " + none.joinIntoString (" ")));
            check (reached.count (m.indexOf ("wind")) == 1 && reached.count (m.indexOf ("wind_bright")) == 1, "Wind Controller and Breath Brightness each have a control on the GLOBAL page, and a dropped modulator reaches it");
            check (none.isEmpty() && (int) reached.size() == m.numParams() && unmoved,
                   "every parameter has a control that a dropped modulator reaches (" + String ((int) reached.size()) + " of " + String (m.numParams()) + "), and the drops left everything as it was");
        }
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

    if (argc == 3 && String (argv[1]) == "--keys")
        return dumpKeyboard (File::getCurrentWorkingDirectory().getChildFile (argv[2]));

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
    nuradChecks (temp);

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
