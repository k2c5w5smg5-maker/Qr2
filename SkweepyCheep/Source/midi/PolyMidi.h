// For the polyphonic synths (Kiwibird, Mockingbird): the same reading of a NuRAD, EWI or MPE controller (LinnStrument, Seaboard...)
// that Skweepy Cheep and Bittern get from MidiRouter, passed on in a form many voices can use:
//   - breath (whichever controller the wind instrument sends it on, found without setup) as one level for every voice;
//   - with MPE, each note's own bend, pressure and slide, by the channel the note is on.
// The synth still handles its own notes and plain controllers; every channel message is also shown to this.
// The engine needs: setChannelExpression (channel, bendSemitones, pressure, slide), setPerNotePressure (bool),
// setBreath (0..1), setBreathOn (bool). Framework-free; audio thread only.
//
// A wind instrument plays one line. While its breath is found (windPlaying()), the synth should play that line as ONE
// legato voice, the way Skweepy Cheep does, and leave its own note handling alone. After each handle() and slice() the
// line's events are waiting in lineEvent (0 .. numLineEvents() - 1):
//   - on, legato false: a tongued note. Start it.
//   - on, legato true:  a slur (or the note still held underneath, when the upper one is let go). Change the pitch of
//                       the sounding voice, gliding if windGlideOn(), and do not restart its envelopes.
//   - off:              the breath stopped or the last key went up. Release the voice.
// windGlideOn() / windGlideAmount() are the bite sensor (CC 65 + CC 5): slurs glide while it is bitten, harder = longer,
// up to the synth's own glide time. lip() is the lip sensor (CC 1, or CC 4 on older firmware): vibrato depth.
// windChanged() is true once after windPlaying() flips, so the synth can let go of the notes of the other way of playing.
#pragma once

#include "MidiRouter.h"

namespace skweepy
{

class PolyMidi
{
public:
    void prepare (double sampleRate)       { router.prepare (sampleRate); tap = Tap(); wind = windFlipped = false; }
    void reset()                           { router.reset(); tap = Tap(); wind = windFlipped = false; }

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
        tap.numEvents = 0;
        if (status < 0x80 || status >= 0xF0) return;
        router.handleMessage (status, d1, d2, tap);
        push (engine);
    }

    // before rendering numSamples from here
    template <class EngineT>
    void slice (int numSamples, EngineT& engine)
    {
        tap.numEvents = 0;
        router.flush (tap);
        push (engine);
        router.advance (numSamples);
    }

    // a pitch-wheel message on this channel bends every note (false: it is one MPE note's own bend)
    bool bendsEveryNote (int channel) const    { return ! router.isMemberChannel (channel); }
    bool breathFound() const                   { return tap.expected; }
    bool mpeActive() const                     { return router.mpeActive(); }

    // ---- a wind instrument's one line (see the top of this file) ----
    struct LineEvent { bool on = false;  int note = 60;  float velocity = 0.0f;  bool legato = false; };
    bool windPlaying() const                   { return wind; }
    bool windChanged()                         { const bool c = windFlipped;  windFlipped = false;  return c; }
    int numLineEvents() const                  { return tap.numEvents; }
    LineEvent lineEvent (int i) const          { return tap.events[i]; }
    bool windGlideOn() const                   { return tap.glideOn; }
    float windGlideAmount() const              { return tap.glideAmount; }
    float lip() const                          { return tap.mod; }
    int lineNote() const                       { return tap.sounding ? tap.note : -1; }    // the note the line is on now (-1: silent)

private:
    // what the router would tell a one-voice engine: the breath, and the one line a wind instrument plays
    struct Tap
    {
        static constexpr int maxEvents = 8;
        float breath = 0.0f;  bool expected = false;
        LineEvent events[maxEvents];  int numEvents = 0;
        int note = 60;  bool sounding = false;
        float mod = 0.0f, glideAmount = 1.0f;  bool glideOn = false;

        void add (const LineEvent& e)
        {
            if (numEvents == maxEvents)                                   // never in practice: keep the newest
            {
                for (int i = 1; i < maxEvents; ++i) events[i - 1] = events[i];
                --numEvents;
            }
            events[numEvents++] = e;
        }
        void noteOn (int n, float v, bool legato)
        {
            add ({ true, n, v, legato && sounding });                     // nothing sounding: there is nothing to slur from
            note = n;  sounding = true;
        }
        void noteOff()                         { if (sounding) add ({ false, note, 0.0f, false });  sounding = false; }
        void keyDown (int, float) {}
        void keyUp (int) {}
        void allNotesOff()                     { noteOff(); }
        void setBreath (float v)               { breath = v; }
        void setBreathExpected (bool e)        { expected = e; }
        void setPitchBendSemitones (float) {}
        void setMod (float v)                  { mod = v; }
        void setBrightness (float) {}
        void setControllerGlide (bool on, float amount) { glideOn = on;  glideAmount = amount; }
    };

    template <class EngineT>
    void push (EngineT& engine)
    {
        for (int c = 0; c < 16; ++c)
            engine.setChannelExpression (c, router.memberBendSemitones (c), router.memberPressure (c), router.memberTimbre (c));
        engine.setPerNotePressure (router.mpeActive() && router.activeBreathSource() == BreathSource::aftertouch);
        engine.setBreath (tap.breath);
        engine.setBreathOn (tap.expected && allowBreath);
        const bool nowWind = tap.expected && allowBreath && ! router.mpeActive();
        if (nowWind != wind) { wind = nowWind;  windFlipped = true; }
    }

    MidiRouterT<Tap> router;
    MidiRouterT<Tap>::Settings settings;
    Tap tap;
    bool allowBreath = true, wind = false, windFlipped = false;
};

} // namespace skweepy
