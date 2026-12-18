// For the effects (Woodpecker, Lyrebird): what a NuRAD or EWI is doing right now, as four values MAP can route onto
// any control, found without setup the same way the synths find them (MidiRouter):
//   - breath(): 0..1. CC 2 at once; CC 11, CC 7, CC 20 or channel aftertouch after two tongued notes; 14-bit breath
//               understood. Smoothed over a few milliseconds so the 127 steps are not heard. 0 until breath is found.
//   - lip():    0..1. The lip sensor (CC 1, or CC 4 on older firmware).
//   - bite():   0..1. The bite sensor (CC 65 on + CC 5 for how hard). 0 while it is not bitten.
//   - bend():   -1..+1. The pitch wheel (on a NuRAD: the thumb pads and the vibrato lever).
// An effect makes no notes, so the notes are only used to find the breath. Nothing here changes the sound by itself:
// the values do something only once the player routes one in MAP. Framework-free; audio thread only.
#pragma once

#include <cmath>
#include "MidiRouter.h"

namespace skweepy
{

class WindSources
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        router.prepare (sampleRate);
        tap = Tap();  breathNow = 0.0f;  position = 0;
    }
    void reset()                               { router.reset();  tap = Tap();  breathNow = 0.0f;  position = 0; }

    // once per block, before its messages
    void begin()                               { router.applySettings (settings, tap);  position = 0; }

    // each message of the block, in order, with where in the block it is
    void handle (uint8_t status, uint8_t d1, uint8_t d2, int samplePosition)
    {
        if (status < 0x80 || status >= 0xF0) return;
        if (samplePosition > position) { router.flush (tap);  router.advance (samplePosition - position);  position = samplePosition; }
        router.handleMessage (status, d1, d2, tap);
    }

    // once per block, after its messages
    void end (int numSamples)
    {
        router.flush (tap);
        if (numSamples > position) router.advance (numSamples - position);
        const float target = tap.expected ? tap.breath : 0.0f;
        breathNow += (target - breathNow) * (1.0f - (float) std::exp (-(double) numSamples / (0.006 * sr)));
        if (std::abs (target - breathNow) < 1.0e-5f) breathNow = target;
    }

    bool breathFound() const                   { return tap.expected; }
    float breath() const                       { return breathNow; }
    float lip() const                          { return tap.mod; }
    float bite() const                         { return tap.glideOn ? tap.glideAmount : 0.0f; }
    float bend() const                         { return tap.bend; }

private:
    // what the router would tell a one-voice engine; only the player's gestures are kept
    struct Tap
    {
        float breath = 0.0f, mod = 0.0f, glideAmount = 1.0f, bend = 0.0f;
        bool expected = false, glideOn = false;

        void noteOn (int, float, bool) {}
        void noteOff() {}
        void keyDown (int, float) {}
        void keyUp (int) {}
        void allNotesOff() {}
        void setBreath (float v)               { breath = v; }
        void setBreathExpected (bool e)        { expected = e; }
        void setPitchBendSemitones (float st)  { bend = st < -bendRange ? -1.0f : st > bendRange ? 1.0f : st / bendRange; }
        void setMod (float v)                  { mod = v; }
        void setBrightness (float) {}
        void setControllerGlide (bool on, float amount) { glideOn = on;  glideAmount = amount; }
    };

    static constexpr float bendRange = 2.0f;   // the router's own default range: full wheel = 1

    MidiRouterT<Tap> router;
    MidiRouterT<Tap>::Settings settings;
    Tap tap;
    double sr = 48000.0;
    float breathNow = 0.0f;
    int position = 0;
};

} // namespace skweepy
