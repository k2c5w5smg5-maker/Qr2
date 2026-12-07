// For the polyphonic synths (Kiwibird, Mockingbird): the same reading of a NuRAD, EWI or MPE controller (LinnStrument, Seaboard...)
// that Skweepy Cheep and Bittern get from MidiRouter, passed on in a form many voices can use:
//   - breath (whichever controller the wind instrument sends it on, found without setup) as one level for every voice;
//   - with MPE, each note's own bend, pressure and slide, by the channel the note is on.
// The synth still handles its own notes and plain controllers; every channel message is also shown to this.
// The engine needs: setChannelExpression (channel, bendSemitones, pressure, slide), setPerNotePressure (bool),
// setBreath (0..1), setBreathOn (bool). Framework-free; audio thread only.
#pragma once

#include "MidiRouter.h"

namespace skweepy
{

class PolyMidi
{
public:
    void prepare (double sampleRate)       { router.prepare (sampleRate); tap = Tap(); }
    void reset()                           { router.reset(); tap = Tap(); }

    // once per block, before its messages
    template <class EngineT>
    void begin (float bendRangeSemitones, bool breathAllowed, EngineT& engine)
    {
        settings.bendRange = bendRangeSemitones;
        allowBreath = breathAllowed;
        router.applySettings (settings, tap);
        push (engine);
    }

    template <class EngineT>
    void handle (uint8_t status, uint8_t d1, uint8_t d2, EngineT& engine)
    {
        if (status < 0x80 || status >= 0xF0) return;
        router.handleMessage (status, d1, d2, tap);
        push (engine);
    }

    // before rendering numSamples from here
    template <class EngineT>
    void slice (int numSamples, EngineT& engine)
    {
        router.flush (tap);
        push (engine);
        router.advance (numSamples);
    }

    // a pitch-wheel message on this channel bends every note (false: it is one MPE note's own bend)
    bool bendsEveryNote (int channel) const    { return ! router.isMemberChannel (channel); }
    bool breathFound() const                   { return tap.expected; }
    bool mpeActive() const                     { return router.mpeActive(); }

private:
    // what the router would tell a one-voice engine: only the breath is kept
    struct Tap
    {
        float breath = 0.0f;  bool expected = false;
        void noteOn (int, float, bool) {}
        void noteOff() {}
        void keyDown (int, float) {}
        void keyUp (int) {}
        void allNotesOff() {}
        void setBreath (float v)               { breath = v; }
        void setBreathExpected (bool e)        { expected = e; }
        void setPitchBendSemitones (float) {}
        void setMod (float) {}
        void setBrightness (float) {}
        void setControllerGlide (bool, float) {}
    };

    template <class EngineT>
    void push (EngineT& engine)
    {
        for (int c = 0; c < 16; ++c)
            engine.setChannelExpression (c, router.memberBendSemitones (c), router.memberPressure (c), router.memberTimbre (c));
        engine.setPerNotePressure (router.mpeActive() && router.activeBreathSource() == BreathSource::aftertouch);
        engine.setBreath (tap.breath);
        engine.setBreathOn (tap.expected && allowBreath);
    }

    MidiRouterT<Tap> router;
    MidiRouterT<Tap>::Settings settings;
    Tap tap;
    bool allowBreath = true;
};

} // namespace skweepy
