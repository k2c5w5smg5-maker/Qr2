// The Magpipes check tool: what its checks share. The tally of what passed and failed, a player that runs the plug-in block by
// block and keeps what it made, and the helpers that set and read a parameter and play a riff or a note.
// MagpipesCheckEngine.h (sound and parameters) and MagpipesCheckUi.h (the editor) hold the checks; MagpipesCheck.cpp calls them.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>

#include <iostream>

#include "star/StarProcessor.h"

namespace magcheck
{
using namespace juce;
using namespace skweepy::star;

inline int failures = 0;
inline void check (bool ok, const String& what) { std::cout << (ok ? "ok:   " : "FAIL: ") << what << std::endl; if (! ok) ++failures; }
inline constexpr double sr = 48000.0;
inline constexpr int block = 256;

struct Player
{
    StarProcessor& p;
    AudioBuffer<float> out { 2, 0 };
    MidiBuffer pending;
    explicit Player (StarProcessor& proc) : p (proc) { p.setPlayConfigDetails (0, 2, sr, block);  p.prepareToPlay (sr, block); }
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

inline void setParam (StarProcessor& p, const String& id, float real)
{
    auto* prm = p.apvts.getParameter (id);
    jassert (prm != nullptr);
    prm->setValueNotifyingHost (prm->convertTo0to1 (real));
}
inline float getParam (StarProcessor& p, const String& id)
{
    auto* prm = p.apvts.getParameter (id);
    return prm->convertFrom0to1 (prm->getValue());
}

// a bass-house riff: offbeat stabs and a held note, the way the presets are meant to be played
inline float playRiff (StarProcessor& p, float& peakOut, bool& finite)
{
    Player t (p);
    const int notes[] = { 36, 36, 39, 36, 43, 41, 36, 34 };
    for (int i = 0; i < 8; ++i) { t.on (notes[i], 110);  t.run (0.16);  t.off (notes[i]);  t.run (0.08); }
    t.on (36, 100);  t.run (0.6);  t.off (36);  t.run (0.3);
    peakOut = t.peak();  finite = t.finite();
    return t.out.getRMSLevel (0, 0, t.out.getNumSamples()) * 0.5f + t.out.getRMSLevel (1, 0, t.out.getNumSamples()) * 0.5f;
}
inline float noteRms (StarProcessor& p, int note, double secs, float* peak = nullptr, bool* fin = nullptr)
{
    Player t (p);
    t.on (note, 110);  t.run (secs);
    if (peak != nullptr) *peak = t.peak();
    if (fin != nullptr) *fin = t.finite();
    return t.rms (secs * 0.8);
}

} // namespace magcheck
