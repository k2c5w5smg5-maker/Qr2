// The loudness controls, checked inside a real plug-in. Every check tool calls checkLoudness() with its own processor:
// the seven lufs_ parameters are there, off by default and leave the sound alone, the trim and the limiter do what they say,
// the auto level reaches its target, a preset load leaves the settings alone and a saved project brings them back.
#pragma once

#include <cstdlib>
#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>

#include "ErrorLogCheck.h"
#include "LoudnessControl.h"

namespace loudcheck
{
using namespace juce;

// feed: for an effect, the sound to put in; for a synth, ignored (a held note is played)
struct Rig
{
    AudioProcessor& p;
    AudioProcessorValueTreeState& state;
    skweepy::LoudnessControl& loudness;
    std::function<void()> loadPreset;            // loads some factory preset (to see the settings survive it)
    bool synth = true;
    double sr = 48000.0;
    int block = 512;
    skweepy::LoudnessControl::Readings last {};  // what the meter said at the end of the last render, before the notes were let go
};

inline void setReal (AudioProcessorValueTreeState& s, const String& id, float v)
{
    if (auto* p = s.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v));
}

// seconds of output: a synth holds C3 + G3 (velocity 100), an effect gets a saw-ish tone with a pulse on it
inline AudioBuffer<float> render (Rig& r, double seconds)
{
    const int total = (int) (seconds * r.sr);
    AudioBuffer<float> out (2, total), buf (std::max (2, r.p.getTotalNumInputChannels()), r.block);
    MidiBuffer midi;
    double ph = 0.0;
    for (int at = 0; at < total; at += r.block)
    {
        const int n = std::min (r.block, total - at);
        buf.setSize (buf.getNumChannels(), n, false, false, true);
        buf.clear();
        midi.clear();
        // the chord is played again every second, so a sound that dies away still gives a steady loudness to measure
        if (r.synth && at % (int) r.sr < r.block)
        {
            if (at > 0) { midi.addEvent (MidiMessage::noteOff (1, 48), 0);  midi.addEvent (MidiMessage::noteOff (1, 55), 0); }
            midi.addEvent (MidiMessage::noteOn (1, 48, (uint8) 100), 1);  midi.addEvent (MidiMessage::noteOn (1, 55, (uint8) 100), 1);
        }
        if (! r.synth)
            for (int i = 0; i < n; ++i)
            {
                ph += 165.0 / r.sr;  if (ph >= 1.0) ph -= 1.0;
                const double t = (double) (at + i) / r.sr;
                const float pulse = std::fmod (t, 0.5) < 0.25 ? 1.0f : 0.5f;
                const float v = (float) (0.25 * (2.0 * ph - 1.0) + 0.15 * std::sin (2.0 * MathConstants<double>::pi * 3.0 * ph)) * pulse;
                for (int ch = 0; ch < buf.getNumChannels(); ++ch) buf.setSample (ch, i, v);
            }
        r.p.processBlock (buf, midi);
        for (int ch = 0; ch < 2; ++ch) out.copyFrom (ch, at, buf, std::min (ch, buf.getNumChannels() - 1), 0, n);
    }
    r.last = r.loudness.read();
    if (r.synth)                                                        // let the notes go, and play out their tails
        for (int at = 0; at < (int) (2.0 * r.sr); at += r.block)
        {
            buf.setSize (buf.getNumChannels(), r.block, false, false, true);
            buf.clear();  midi.clear();
            if (at == 0) { midi.addEvent (MidiMessage::noteOff (1, 48), 0);  midi.addEvent (MidiMessage::noteOff (1, 55), 0);  midi.addEvent (MidiMessage::allNotesOff (1), 1); }
            r.p.processBlock (buf, midi);
        }
    return out;
}

inline double rmsDb (const AudioBuffer<float>& b, double fromSec, double sr)
{
    double s = 0.0;  long long n = 0;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = (int) (fromSec * sr); i < b.getNumSamples(); ++i) { s += (double) b.getSample (ch, i) * b.getSample (ch, i);  ++n; }
    return n > 0 && s > 0.0 ? 10.0 * std::log10 (s / (double) n) : -200.0;
}

template <typename Check>
void checkLoudness (Rig& r, Check&& check)
{
    std::cout << "---- loudness" << std::endl;
    const char* ids[] = { "lufs_auto", "lufs_target", "lufs_speed", "lufs_boost", "lufs_trim", "lufs_limit", "lufs_ceiling" };
    bool all = true;
    for (auto* id : ids) all = all && r.state.getParameter (id) != nullptr;
    check (all && r.loudness.isAttached(), "the seven loudness settings are parameters (auto level, target, speed, most boost, trim, limiter, ceiling)");
    if (! all) return;
    auto real = [&] (const char* id) { return r.state.getRawParameterValue (id)->load(); };
    check (real ("lufs_auto") < 0.5f && real ("lufs_limit") < 0.5f && std::abs (real ("lufs_trim")) < 1e-6f && std::abs (real ("lufs_target") + 14.0f) < 1e-6f
               && std::abs (real ("lufs_ceiling") + 1.0f) < 1e-6f,
           "out of the box: auto level and limiter off, trim 0 dB, target -14 LUFS, ceiling -1 dBTP");

    r.p.setRateAndBufferSizeDetails (r.sr, r.block);
    r.p.prepareToPlay (r.sr, r.block);
    const auto plain = render (r, 3.0);
    const auto read = r.last;
    const double plainDb = rmsDb (plain, 1.0, r.sr);
    check (plainDb > -70.0 && read.shortTerm > -70.0f && read.shortTerm < 0.0f,
           "the meter reads the plug-in's own sound (short-term " + String (read.shortTerm, 1) + " LUFS, true peak " + String (read.truePeakMax, 1) + " dBTP)");

    check (std::abs (read.shortTerm - read.inputShortTerm) < 0.01f, "switched off, what comes out is as loud as what went in");

    // trim: -6 dB is 6 dB quieter, to the hundredth (the stage reads its own input too, so this is exact even for a sound
    // that is never quite the same twice)
    setReal (r.state, "lufs_trim", -6.0f);
    r.p.prepareToPlay (r.sr, r.block);
    render (r, 4.0);
    const auto tr = r.last;
    const double d = tr.shortTerm - tr.inputShortTerm;
    check (std::abs (d + 6.0) < 0.05, "output trim -6 dB: 6 dB quieter (" + String (d, 2) + " dB)");
    setReal (r.state, "lufs_trim", 0.0f);

    // the limiter: 18 dB too loud, still under its ceiling of -3 dBTP, and the host is told about its look-ahead
    setReal (r.state, "lufs_trim", 18.0f);  setReal (r.state, "lufs_limit", 1.0f);  setReal (r.state, "lufs_ceiling", -3.0f);
    r.p.prepareToPlay (r.sr, r.block);
    const auto limited = render (r, 3.0);
    float peak = 0.0f;
    for (int ch = 0; ch < 2; ++ch) peak = std::max (peak, limited.getMagnitude (ch, 0, limited.getNumSamples()));
    const auto lr = r.last;
    r.loudness.passLatencyOnNow();                                      // the latency is passed on from the message thread
    check (Decibels::gainToDecibels (peak) <= -2.95f && lr.truePeakMax <= -2.9f && std::isfinite (peak),
           "the limiter: 18 dB too loud and still under -3 dBTP (sample peak " + String (Decibels::gainToDecibels (peak), 2) + " dB, true peak " + String (lr.truePeakMax, 2) + " dBTP)");
    check (r.p.getLatencySamples() > 0, "while the limiter is on the host is told its look-ahead (" + String (r.p.getLatencySamples()) + " samples)");
    setReal (r.state, "lufs_trim", 0.0f);  setReal (r.state, "lufs_limit", 0.0f);  setReal (r.state, "lufs_ceiling", -1.0f);
    r.p.prepareToPlay (r.sr, r.block);
    render (r, 0.1);
    r.loudness.passLatencyOnNow();
    check (r.p.getLatencySamples() == 0, "and none with it off");

    // auto level: a target 10 LU under where the sound sits is reached (short-term, the medium speed)
    const float goal = std::max (-36.0f, std::round (read.shortTerm) - 10.0f);
    setReal (r.state, "lufs_auto", 1.0f);  setReal (r.state, "lufs_target", goal);  setReal (r.state, "lufs_speed", 1.0f);
    r.p.prepareToPlay (r.sr, r.block);
    render (r, 12.0);
    const auto ar = r.last;
    check (std::abs (ar.shortTerm - goal) < 1.0f, "auto level brings it to the target, " + String (goal, 1) + " LUFS (short-term " + String (ar.shortTerm, 1) + ", gain " + String (ar.gain, 1) + " dB)");

    // the settings belong to the player: a preset load leaves them, a saved project brings them back
    setReal (r.state, "lufs_target", -20.0f);  setReal (r.state, "lufs_trim", -2.5f);  setReal (r.state, "lufs_limit", 1.0f);
    if (r.loadPreset) r.loadPreset();
    check (real ("lufs_auto") > 0.5f && std::abs (real ("lufs_target") + 20.0f) < 1e-4f && std::abs (real ("lufs_trim") + 2.5f) < 1e-4f && real ("lufs_limit") > 0.5f,
           "loading a preset leaves the loudness settings as they were");
    MemoryBlock saved;
    r.p.getStateInformation (saved);
    setReal (r.state, "lufs_auto", 0.0f);  setReal (r.state, "lufs_target", -14.0f);  setReal (r.state, "lufs_trim", 0.0f);  setReal (r.state, "lufs_limit", 0.0f);
    r.p.setStateInformation (saved.getData(), (int) saved.getSize());
    check (real ("lufs_auto") > 0.5f && std::abs (real ("lufs_target") + 20.0f) < 1e-4f && std::abs (real ("lufs_trim") + 2.5f) < 1e-4f && real ("lufs_limit") > 0.5f,
           "a saved project brings them back");
    for (auto* id : ids) if (auto* p = r.state.getParameter (id)) p->setValueNotifyingHost (p->getDefaultValue());
    logcheck::checkErrorLog (r.p, r.loudness, check, r.sr, r.block);   // the error log lives beside the loudness stage
    r.p.prepareToPlay (r.sr, r.block);
}

} // namespace loudcheck
