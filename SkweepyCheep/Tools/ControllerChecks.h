// Shared by the Kiwibird and Mockingbird check tools: a NuRAD/EWI (breath before the note, one channel) and an MPE
// controller such as a LinnStrument (one channel per note, each with its own bend and pressure) played into the plugin.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>
#include <iostream>

namespace skweepy::checks
{

template <class Processor>
struct ControllerPlayer
{
    static constexpr double sr = 48000.0;
    static constexpr int block = 256;
    Processor& p;
    juce::AudioBuffer<float> out { 2, 0 };
    juce::MidiBuffer pending;
    explicit ControllerPlayer (Processor& proc) : p (proc) { p.setPlayConfigDetails (0, 2, sr, block);  p.prepareToPlay (sr, block);  p.reset(); }
    void send (const juce::MidiMessage& m)     { pending.addEvent (m, 0); }
    void bend (int channel, float semitones, float range = 48.0f)
    {
        send (juce::MidiMessage::pitchWheel (channel, juce::jlimit (0, 16383, juce::roundToInt (8192.0f + semitones / range * 8192.0f))));
    }
    void run (double seconds)
    {
        out.setSize (2, 0);
        int remaining = juce::roundToInt (seconds * sr);
        while (remaining > 0)
        {
            const int n = juce::jmin (block, remaining);
            juce::AudioBuffer<float> b (2, n);  b.clear();
            p.processBlock (b, pending);  pending.clear();
            const int start = out.getNumSamples();
            out.setSize (2, start + n, true);
            out.copyFrom (0, start, b, 0, 0, n);  out.copyFrom (1, start, b, 1, 0, n);
            remaining -= n;
        }
    }
    // level and pitch of the last stretch just rendered
    float rms (double seconds) const
    {
        const int n = juce::jmin (out.getNumSamples(), juce::roundToInt (seconds * sr));
        return out.getRMSLevel (0, out.getNumSamples() - n, n);
    }
    // how much of one frequency is in the last stretch
    float tone (double hz, double seconds) const
    {
        const int len = out.getNumSamples(), n = juce::jmin (len, juce::roundToInt (seconds * sr));
        const float* x = out.getReadPointer (0) + (len - n);
        double re = 0.0, im = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const double w = 0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * i / (n - 1)), a = juce::MathConstants<double>::twoPi * hz * i / sr;
            re += w * x[i] * std::cos (a);  im += w * x[i] * std::sin (a);
        }
        return (float) (2.0 * std::sqrt (re * re + im * im) / n);
    }
    float pitch (double seconds) const
    {
        const int len = out.getNumSamples(), n = juce::jmin (len, juce::roundToInt (seconds * sr));
        const float* x = out.getReadPointer (0) + (len - n);
        int best = 0;  double bestV = 0.0;
        for (int lag = (int) (sr / 1500.0); lag < (int) (sr / 60.0) && lag < n / 2; ++lag)
        {
            double s = 0.0, e = 0.0;
            for (int i = 0; i + lag < n; ++i) { s += (double) x[i] * x[i + lag];  e += 0.5 * ((double) x[i] * x[i] + (double) x[i + lag] * x[i + lag]); }
            const double v = e > 0.0 ? s / e : 0.0;
            if (v > bestV + 0.02) { bestV = v;  best = lag; }
        }
        return best > 0 ? (float) (sr / best) : 0.0f;
    }
};

// setUp puts a fresh plugin into a plain, steady sound. check (passed, what) records a result.
template <class Processor>
void controllerChecks (const std::function<void (Processor&)>& setUp, const std::function<void (bool, const juce::String&)>& check, bool chords = true, float transpose = 1.0f)
{
    using juce::MidiMessage;  using juce::String;
    auto near = [transpose] (float hz, float want) { return std::abs (hz / (want * transpose) - 1.0f) < 0.025f; };   // transpose: a bass synth sounds an octave down

    {   // a keyboard: nothing but notes. Velocity sets the level, no breath is waited for
        Processor p;  setUp (p);  ControllerPlayer<Processor> t (p);
        t.send (MidiMessage::noteOn (1, 57, (juce::uint8) 100));  t.run (0.5);
        check (t.rms (0.2) > 0.01f && near (t.pitch (0.2), 220.0f), "a plain keyboard plays at once, in tune");
    }
    {   // NuRAD / EWI: breath on CC2 starts before the note and shapes it
        Processor p;  setUp (p);  ControllerPlayer<Processor> t (p);
        t.send (MidiMessage::controllerEvent (1, 2, 0));  t.run (0.05);
        t.send (MidiMessage::controllerEvent (1, 2, 110));  t.send (MidiMessage::noteOn (1, 57, (juce::uint8) 100));  t.run (0.5);
        const float loud = t.rms (0.2), hz = t.pitch (0.2);
        t.send (MidiMessage::controllerEvent (1, 2, 35));  t.run (0.5);
        const float soft = t.rms (0.2);
        t.send (MidiMessage::controllerEvent (1, 2, 0));  t.run (0.5);
        const float none = t.rms (0.2);
        t.send (MidiMessage::controllerEvent (1, 2, 110));  t.run (0.5);
        const float back = t.rms (0.2);
        std::cout << "      wind controller: breath 110 -> " << String (loud, 3) << ", 35 -> " << String (soft, 3) << ", 0 -> " << String (none, 4) << ", 110 again -> " << String (back, 3) << std::endl;
        check (loud > 0.01f && near (hz, 220.0f), "a wind controller's breath (CC2) is found with no setup and the note sounds in tune");
        check (soft < 0.6f * loud && none < 0.02f * loud && back > 0.8f * loud, "the breath sets the loudness: softer, silent, and back, on one held note");
        t.bend (1, 2.0f, 2.0f);  t.run (0.4);
        check (near (t.pitch (0.15), 246.94f), "its pitch bend moves the note (two semitones at full throw)");
    }
    {   // MPE (LinnStrument, Seaboard...): the controller announces fifteen note channels, then each note has its own
        Processor p;  setUp (p);  ControllerPlayer<Processor> t (p);
        t.send (MidiMessage::controllerEvent (1, 101, 0));  t.send (MidiMessage::controllerEvent (1, 100, 6));  t.send (MidiMessage::controllerEvent (1, 6, 15));
        t.run (0.05);
        t.send (MidiMessage::channelPressureChange (2, 110));  t.send (MidiMessage::noteOn (2, 57, (juce::uint8) 100));  t.run (0.5);
        const float loud = t.rms (0.2), hz0 = t.pitch (0.2);
        t.bend (3, 7.0f);  t.run (0.3);                                    // another finger's channel: this note must not move
        const float hzOther = t.pitch (0.15);
        t.bend (2, 2.0f);  t.run (0.3);
        const float hzOwn = t.pitch (0.15);
        t.send (MidiMessage::channelPressureChange (2, 30));  t.run (0.4);
        const float soft = t.rms (0.15);
        std::cout << "      MPE: note " << String (hz0, 1) << " Hz, after another channel's bend " << String (hzOther, 1) << ", after its own two-semitone bend " << String (hzOwn, 1)
                  << "; pressure 110 -> " << String (loud, 3) << ", 30 -> " << String (soft, 3) << std::endl;
        check (loud > 0.01f && near (hz0, 220.0f), "an MPE note plays in tune");
        check (near (hzOther, 220.0f) && near (hzOwn, 246.94f), "each MPE note bends by its own channel only");
        check (soft < 0.5f * loud, "and its own pressure sets its loudness");

        // two fingers: the first lifts its pressure to nothing, the second is heard alone at its own pitch
        t.bend (2, 0.0f);  t.send (MidiMessage::channelPressureChange (2, 0));
        t.send (MidiMessage::channelPressureChange (3, 110));  t.bend (3, 0.0f);  t.send (MidiMessage::noteOn (3, 64, (juce::uint8) 100));  t.run (0.5);
        const float hzSecond = t.pitch (0.2);
        t.bend (3, 1.0f);  t.run (0.3);
        check (near (hzSecond, 329.63f) && near (t.pitch (0.15), 349.23f), "two fingers: pressure and bend are kept apart per note");
    }
    if (chords)
    {   // a chord from an MPE controller: one finger slides up a semitone, the other note stays where it is
        Processor p;  setUp (p);  ControllerPlayer<Processor> t (p);
        t.send (MidiMessage::controllerEvent (1, 101, 0));  t.send (MidiMessage::controllerEvent (1, 100, 6));  t.send (MidiMessage::controllerEvent (1, 6, 15));
        t.run (0.05);
        t.send (MidiMessage::channelPressureChange (2, 110));  t.send (MidiMessage::noteOn (2, 57, (juce::uint8) 100));
        t.send (MidiMessage::channelPressureChange (3, 110));  t.send (MidiMessage::noteOn (3, 64, (juce::uint8) 100));  t.run (0.8);
        const float a0 = t.tone (220.0, 0.4), e0 = t.tone (329.63, 0.4), f0 = t.tone (349.23, 0.4);
        t.bend (3, 1.0f);  t.run (0.8);
        const float a1 = t.tone (220.0, 0.4), bflat = t.tone (233.08, 0.4), e1 = t.tone (329.63, 0.4), f1 = t.tone (349.23, 0.4);
        std::cout << "      MPE chord A+E: A " << String (a0, 4) << ", E " << String (e0, 4) << ", F " << String (f0, 4) << "; after the E's finger slides up: A " << String (a1, 4)
                  << ", B flat " << String (bflat, 4) << ", E " << String (e1, 4) << ", F " << String (f1, 4) << std::endl;
        check (a0 > 0.003f && e0 > 0.003f, "an MPE chord sounds both notes");
        check (f1 > 3.0f * e1 && f1 > 3.0f * f0 && a1 > 0.5f * a0 && bflat < 0.35f * a1, "one finger bends its own note; the other note of the chord does not move");
    }

    {   // an MPE controller that never announces itself: notes on several channels with their own bends are recognised
        Processor p;  setUp (p);  ControllerPlayer<Processor> t (p);
        t.send (MidiMessage::noteOn (2, 57, (juce::uint8) 100));  t.bend (2, 0.0f);  t.run (0.1);
        t.send (MidiMessage::noteOn (3, 64, (juce::uint8) 100));  t.bend (3, 0.0f);  t.run (0.1);
        t.send (MidiMessage::noteOff (3, 64));  t.run (0.6);
        t.bend (2, 2.0f);  t.run (0.4);
        std::cout << "      unannounced MPE: bent note at " << String (t.pitch (0.15), 1) << " Hz" << std::endl;
        check (near (t.pitch (0.15), 246.94f), "an unannounced MPE controller is recognised from how it plays");
    }
}

} // namespace skweepy::checks
