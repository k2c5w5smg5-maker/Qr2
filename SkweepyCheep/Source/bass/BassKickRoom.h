// Bittern's Kick Room: the 808-vs-kick cheat sheet built into the synth, so the 808 makes room for the kick by itself.
//
//   - Punch dip: -5 dB (adjustable) where the kick punches (60-120 Hz). The frequency can be set by hand or followed from the kick
//     on the sidechain input.
//   - Mud cut: -5 dB (adjustable) at 300 Hz, the middle of the 200-500 Hz mud band.
//   - Kick duck: the 808 dips under every kick, either following a kick fed to the sidechain input ("Kick" bus) or on every beat of
//     the host's tempo (no routing needed). It can duck only the lows (under 150 Hz), so the growl on top keeps going.
//
// Every setting is the player's, like the loudness settings: loading a preset does not change them. Off by default.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <cmath>
#include <complex>

#include "../ModMap.h"

namespace skweepy::bass
{

class KickRoom
{
public:
    static bool isOwnId (const juce::String& id)     { return id.startsWith ("kr_"); }
    static juce::StringArray triggerNames()           { return { "Sidechain kick", "Every beat", "Off" }; }
    enum Trigger { sidechain = 0, everyBeat = 1, noDuck = 2 };

    template <typename Layout>
    static void addParameters (Layout& l)
    {
        using namespace juce;
        auto db = [] (float v, int) { return String (v, 1) + " dB"; };
        auto hz = [] (float v, int) { return String (juce::roundToInt (v)) + " Hz"; };
        auto ms = [] (float v, int) { return String (juce::roundToInt (v)) + " ms"; };
        auto pc = [] (float v, int) { return String (juce::roundToInt (v * 100.0f)) + " %"; };
        l.add (std::make_unique<AudioParameterBool> (ParameterID { "kr_on", 1 }, "Kick Room", false));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "kr_punch", 1 }, "Kick Punch Frequency", NormalisableRange<float> (50.0f, 130.0f, 1.0f), 85.0f,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction (hz).withLabel ("Hz")));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { "kr_follow", 1 }, "Follow Sidechain Kick", true));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "kr_dip", 1 }, "Punch Dip", NormalisableRange<float> (-12.0f, 0.0f, 0.1f), -5.0f,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction (db).withLabel ("dB")));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "kr_mud", 1 }, "Mud Cut", NormalisableRange<float> (-12.0f, 0.0f, 0.1f), -5.0f,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction (db).withLabel ("dB")));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { "kr_trigger", 1 }, "Duck Trigger", triggerNames(), everyBeat));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "kr_duck", 1 }, "Kick Duck", NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.5f,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction (pc).withLabel ("%")));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "kr_release", 1 }, "Duck Release", NormalisableRange<float> (20.0f, 500.0f, 1.0f, 0.5f), 120.0f,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction (ms).withLabel ("ms")));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { "kr_lows", 1 }, "Duck Lows Only", true));
    }

    // The settings are read as heard (skweepy::map::raw), so a controller or a modulator the player mapped onto one is followed.
    void attach (juce::AudioProcessorValueTreeState& s)
    {
        state = &s;
        auto get = [&s] (const char* id) { return skweepy::map::raw (s, id); };
        on = get ("kr_on");           punch = get ("kr_punch");
        follow = get ("kr_follow");   dip = get ("kr_dip");
        mud = get ("kr_mud");         trigger = get ("kr_trigger");
        duck = get ("kr_duck");       release = get ("kr_release");
        lows = get ("kr_lows");
        jassert (on && punch && follow && dip && mud && trigger && duck && release && lows);
    }
    juce::AudioProcessorValueTreeState* getState() const   { return state; }

    // Like the loudness settings, the kick room belongs to the track, not the sound: hold one of these across a preset load.
    class Keep
    {
    public:
        explicit Keep (juce::AudioProcessorValueTreeState& s)
        {
            for (auto* p : s.processor.getParameters())
                if (auto* w = dynamic_cast<juce::AudioProcessorParameterWithID*> (p); w != nullptr && isOwnId (w->paramID))
                    saved.add ({ w, p->getValue() });
        }
        ~Keep()
        {
            for (auto& [p, v] : saved)
                if (! juce::exactlyEqual (p->getValue(), v)) p->setValueNotifyingHost (v);
        }
    private:
        juce::Array<std::pair<juce::AudioProcessorParameter*, float>> saved;
    };

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        reset();
        for (int b = 0; b < numBands; ++b) bands[(size_t) b].set (sr, bandHz (b), 6.0, 0.0);
        scLow1 = scLow2 = 0.0;
    }
    void reset()
    {
        for (auto& f : dipF) f.clear();
        for (auto& f : mudF) f.clear();
        for (auto& v : split) v = 0.0;
        for (auto& b : bands) b.clear();
        bandEnergy.fill (0.0);
        scEnv = peakHold = 0.0;  duckGain = 1.0;  energyTime = 0.0;  punchNow = -1.0;
        sGain.store (1.0f);  sFound.store (-1.0f);  sEq.store (-1.0f);  eqHz = -1.0;  sActive.store (false);
    }

    // The tempo and where the bar is, from the host (or a free-running clock when there is none), for the "every beat" duck.
    void setTransport (double bpm, double ppqAtBlockStart, bool hostPlaying)
    {
        tempo = juce::jlimit (30.0, 300.0, bpm);
        if (hostPlaying) { ppq = ppqAtBlockStart;  haveHost = true; }
        else haveHost = false;
    }

    // In place on the synth's stereo output; `side` is the sidechain (mono or stereo, any count of channels), or nullptr.
    void process (float* left, float* right, int n, const float* const* side, int sideChannels)
    {
        const bool enabled = on != nullptr && on->load() > 0.5f;
        sActive.store (enabled, std::memory_order_relaxed);
        if (! enabled) { sGain.store (1.0f, std::memory_order_relaxed);  return; }

        const int trig = juce::roundToInt (trigger->load());
        const bool haveSide = side != nullptr && sideChannels > 0;
        // the punch frequency: followed from the sidechain kick when asked (and found), otherwise the knob
        double f0 = punch->load();
        if (follow->load() > 0.5f && haveSide && punchNow > 0.0) f0 = punchNow;
        if (std::abs (f0 - eqHz) > 0.25 || std::abs (dip->load() - eqDip) > 0.01f || std::abs (mud->load() - eqMud) > 0.01f)
        {
            eqHz = f0;  eqDip = dip->load();  eqMud = mud->load();
            for (auto& f : dipF) f.setPeak (sr, eqHz, 1.4, eqDip);
            for (auto& f : mudF) f.setPeak (sr, 300.0, 0.9, eqMud);
        }

        const double depth = duck->load(), rel = std::exp (-1.0 / (0.001 * release->load() * sr));
        const double att = std::exp (-1.0 / (0.0015 * sr)), splitA = 1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi * 150.0 / sr);
        const double scA = 1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi * 150.0 / sr), holdFall = std::exp (-1.0 / (2.0 * sr));
        const bool lowsOnly = lows->load() > 0.5f;
        const double beatSamples = sr * 60.0 / tempo, relSec = 0.001 * release->load();
        double minGain = 1.0;

        for (int i = 0; i < n; ++i)
        {
            // the EQ
            double l = dipF[0].run (left[i]), r = dipF[1].run (right[i]);
            l = mudF[0].run (l);  r = mudF[1].run (r);

            // how far to duck now
            double target = 0.0;
            if (trig == sidechain && haveSide)
            {
                double m = 0.0;
                for (int c = 0; c < sideChannels; ++c) m += side[c][i];
                m /= sideChannels;
                scLow1 += scA * (m - scLow1);  scLow2 += scA * (scLow1 - scLow2);          // the kick's low end only
                const double a = std::abs (scLow2);
                scEnv = a > scEnv ? a + att * (scEnv - a) : a + rel * (scEnv - a);
                peakHold = std::max (scEnv, peakHold * holdFall);
                target = peakHold > 1.0e-4 ? juce::jlimit (0.0, 1.0, scEnv / peakHold) : 0.0;
                if (follow->load() > 0.5f) listen (m, target > 0.6);
            }
            else if (trig == everyBeat)
            {
                const double phase = haveHost ? (ppq - std::floor (ppq)) : std::fmod (freeClock / beatSamples, 1.0);
                const double t = phase * beatSamples / sr;                                   // seconds since the beat
                target = t < 0.003 ? t / 0.003 : std::exp (-(t - 0.003) / (relSec * 0.5));
                if (haveHost) ppq += 1.0 / beatSamples;  else freeClock += 1.0;
            }
            const double g = 1.0 - depth * target;
            duckGain = g + att * (duckGain - g);                                 // a 1.5 ms smoother, both ways: the shapes are already smooth
            minGain = std::min (minGain, duckGain);

            if (lowsOnly)
            {
                split[0] += splitA * (l - split[0]);  split[1] += splitA * (split[0] - split[1]);
                split[2] += splitA * (r - split[2]);  split[3] += splitA * (split[2] - split[3]);
                l = (l - split[1]) + split[1] * duckGain;
                r = (r - split[3]) + split[3] * duckGain;
            }
            else { l *= duckGain;  r *= duckGain; }
            left[i] = (float) l;  right[i] = (float) r;
        }
        sGain.store ((float) minGain, std::memory_order_relaxed);
        sFound.store ((float) punchNow, std::memory_order_relaxed);
        sEq.store ((float) eqHz, std::memory_order_relaxed);
    }

    // for the editor
    float duckNow() const          { return sGain.load (std::memory_order_relaxed); }      // the lowest duck gain in the last block (1 = no duck)
    float foundPunch() const       { return sFound.load (std::memory_order_relaxed); }     // the kick's punch frequency heard on the sidechain, -1 until found
    bool isActive() const          { return sActive.load (std::memory_order_relaxed); }
    double currentEqHz() const     { return sEq.load (std::memory_order_relaxed); }      // the punch-dip frequency in use, -1 before the first block

    // The EQ's response in dB at a frequency (for drawing the curve).
    static double responseDb (double f, double punchHz, double dipDb, double mudDb, double sampleRate = 48000.0)
    {
        Biquad a, b;  a.setPeak (sampleRate, punchHz, 1.4, dipDb);  b.setPeak (sampleRate, 300.0, 0.9, mudDb);
        return a.magDb (f, sampleRate) + b.magDb (f, sampleRate);
    }

private:
    struct Biquad
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        void clear()   { z1 = z2 = 0.0; }
        void setPeak (double fs, double f0, double q, double gainDb)
        {
            const double A = std::pow (10.0, gainDb / 40.0), w = 2.0 * juce::MathConstants<double>::pi * f0 / fs, al = std::sin (w) / (2.0 * q), c = std::cos (w);
            const double a0 = 1.0 + al / A;
            b0 = (1.0 + al * A) / a0;  b1 = -2.0 * c / a0;  b2 = (1.0 - al * A) / a0;  a1 = -2.0 * c / a0;  a2 = (1.0 - al / A) / a0;
        }
        void set (double fs, double f0, double q, double) { // a band-pass (constant 0 dB peak), for listening to the kick
            const double w = 2.0 * juce::MathConstants<double>::pi * f0 / fs, al = std::sin (w) / (2.0 * q), c = std::cos (w), a0 = 1.0 + al;
            b0 = al / a0;  b1 = 0.0;  b2 = -al / a0;  a1 = -2.0 * c / a0;  a2 = (1.0 - al) / a0;
        }
        double run (double x)  { const double y = b0 * x + z1;  z1 = b1 * x - a1 * y + z2;  z2 = b2 * x - a2 * y;  return y; }
        double magDb (double f, double fs) const
        {
            const std::complex<double> z = std::polar (1.0, -2.0 * juce::MathConstants<double>::pi * f / fs);
            const auto h = (b0 + b1 * z + b2 * z * z) / (1.0 + a1 * z + a2 * z * z);
            return 20.0 * std::log10 (std::abs (h) + 1.0e-12);
        }
    };

    static constexpr int numBands = 15;                                     // 60, 65 ... 130 Hz
    static double bandHz (int b)   { return 60.0 + 5.0 * b; }

    // listens to the kick through a bank of narrow band-passes while it hits; every half second of hits, the loudest band wins
    void listen (double x, bool hitting)
    {
        for (int b = 0; b < numBands; ++b)
        {
            const double y = bands[(size_t) b].run (x);
            if (hitting) bandEnergy[(size_t) b] += y * y;
        }
        if (! hitting) return;
        energyTime += 1.0 / sr;
        if (energyTime < 0.5) return;
        int best = 0;
        for (int b = 1; b < numBands; ++b) if (bandEnergy[(size_t) b] > bandEnergy[(size_t) best]) best = b;
        // a parabola through the winner and its neighbours, for a frequency between the bands
        double f = bandHz (best);
        if (best > 0 && best < numBands - 1)
        {
            const double a = bandEnergy[(size_t) best - 1], m = bandEnergy[(size_t) best], c = bandEnergy[(size_t) best + 1], den = a - 2.0 * m + c;
            if (std::abs (den) > 1.0e-12) f += 5.0 * juce::jlimit (-0.5, 0.5, 0.5 * (a - c) / den);
        }
        punchNow = punchNow < 0.0 ? f : punchNow + 0.5 * (f - punchNow);
        bandEnergy.fill (0.0);  energyTime = 0.0;
    }

    juce::AudioProcessorValueTreeState* state = nullptr;
    std::atomic<float>* on = nullptr, *punch = nullptr, *follow = nullptr, *dip = nullptr, *mud = nullptr, *trigger = nullptr, *duck = nullptr, *release = nullptr, *lows = nullptr;
    double sr = 48000.0, tempo = 120.0, ppq = 0.0, freeClock = 0.0;
    bool haveHost = false;
    std::array<Biquad, 2> dipF, mudF;
    double eqHz = -1.0;  float eqDip = 99.0f, eqMud = 99.0f;
    std::array<double, 4> split {};
    double scLow1 = 0.0, scLow2 = 0.0, scEnv = 0.0, peakHold = 0.0, duckGain = 1.0;
    std::array<Biquad, numBands> bands;
    std::array<double, numBands> bandEnergy {};
    double energyTime = 0.0, punchNow = -1.0;
    std::atomic<float> sGain { 1.0f }, sFound { -1.0f }, sEq { -1.0f };
    std::atomic<bool> sActive { false };
};

} // namespace skweepy::bass
