// Turns raw MIDI into what the voice needs. Built around what a Berglund NuRAD actually sends
// (verified against the official firmware):
//   - breath as CC2 (or CC11 / CC7 / CC20 / channel aftertouch, optionally 14-bit with an LSB on CC+32),
//     rising a few milliseconds BEFORE each note-on when velocity is breath-derived (the default)
//   - slurs as "new note-on, then the old note-off 2 ms later"; note-off is note-on with velocity 0.
//     In its poly modes (and in clips edited with Live's Legato command) the old note-off and the new
//     note-on arrive at the same instant instead: that is also a slur.
//   - pitch bend for the bend pads AND the vibrato lever, scaled for a +-2 semitone synth
//   - bite sensor as glide: CC65 on + CC5 amount; lip sensor as CC1 (or CC4 on older firmware)
// It also understands MPE (per-note pitch bend, pressure and slide on member channels).
// Framework-free; everything here runs on the audio thread.
//
// Call order per block: applySettings, then for each slice of audio: handleMessage for the messages at
// that position, flush, render, advance.
#pragma once

#include <cmath>
#include <cstdint>

#include "../dsp/SynthEngine.h"

namespace skweepy
{

// The order matches the Breath Source menu; new entries are only ever appended.
enum class BreathSource { automatic = 0, cc2, cc11, cc7, cc1, cc74, aftertouch, cc20 };
enum class MpeMode      { automatic = 0, off, on };

// EngineT: anything with the performance calls used below (Skweepy Cheep's Engine, Bittern's BassEngine).
template <class EngineT>
class MidiRouterT
{
public:
    struct Settings
    {
        BreathSource breathSource = BreathSource::automatic;
        MpeMode mpeMode   = MpeMode::automatic;
        float bendRange    = 2.0f;     // semitones; master-channel bend in MPE
        float mpeBendRange = 48.0f;    // semitones; per-note bend in MPE
    };

    void prepare (double sampleRate)   { sr = sampleRate; reset(); }

    void reset()
    {
        now = 0.0;
        numHeld = 0;
        lastChannel = 0;
        pendingOff = false;
        freshAt = -1.0;
        lastFresh = -1.0e12;
        for (int c = 0; c < 16; ++c)
        {
            bend[c] = pressure[c] = timbre[c] = 0.0f;
            pressureSeen[c] = false;
            rpnMsb[c] = rpnLsb[c] = 127;
            pendingData[c] = -1;
        }
        for (int i = 0; i < 128; ++i) { ccMsb[i] = ccLsb[i] = 0; lsbSeen[i] = false; }
        forgetBreathSources();
        mcmSeen = heuristicMpe = false;
        lowerMembers = upperMembers = 0;
        memberRangeRpn = masterRangeRpn = -1.0f;
        cc5 = 0; cc5Seen = cc65Seen = cc65On = false;
    }

    // Tell the router how much audio time has passed (it timestamps messages to spot breath controllers).
    void advance (int numSamples)      { now += (double) numSamples; }

    // Call once per block, before the block's messages, so setting changes take effect.
    void applySettings (const Settings& newSettings, EngineT& engine)
    {
        const bool backToAuto = newSettings.breathSource == BreathSource::automatic
                             && settings.breathSource != BreathSource::automatic;
        settings = newSettings;
        if (backToAuto)
            forgetBreathSources();                       // "Auto" again means: listen afresh
        resolveBreathSource (engine);
        updatePitchBend (engine);
    }

    // Call after the messages at one position and before rendering from there. Finishes what can only
    // be decided once every message at that instant has arrived.
    void flush (EngineT& engine)
    {
        for (int c = 0; c < 16; ++c)
            if (pendingData[c] >= 0)
            {
                dataEntry (c, pendingData[c], engine);   // RPN number and value may arrive in any order
                pendingData[c] = -1;
            }

        if (pendingOff)
        {
            pendingOff = false;
            engine.noteOff();
        }
    }

    void allNotesOff (EngineT& engine)
    {
        numHeld = 0;
        pendingOff = false;
        engine.noteOff();
        engine.allNotesOff();
    }

    // One channel-voice message. System messages (status >= 0xF0) are ignored.
    void handleMessage (uint8_t status, uint8_t d1, uint8_t d2, EngineT& engine)
    {
        const int ch = status & 0x0F;
        d1 &= 0x7F;
        d2 &= 0x7F;

        switch (status & 0xF0)
        {
            case 0x90: if (d2 > 0) { noteOn (ch, d1, d2, engine); break; }
                       noteOff (ch, d1, engine); break;         // velocity 0 = note-off
            case 0x80: noteOff (ch, d1, engine); break;
            case 0xB0: controller (ch, d1, d2, engine); break;
            case 0xD0: channelPressure (ch, d1, engine); break;
            case 0xA0: if (numHeld > 0 && top().note == d1 && top().channel == ch) channelPressure (ch, d2, engine);
                       break;                                    // poly pressure for the sounding note
            case 0xE0: bend[ch] = (float) ((d2 << 7 | d1) - 8192) / 8192.0f;
                       updatePitchBend (engine); break;
            default:   break;                                    // program change etc.: nothing to do
        }
    }

    // ---- status for the UI -------------------------------------------------
    BreathSource activeBreathSource() const    { return resolved; }       // automatic = none found yet
    bool mpeActive() const
    {
        if (settings.mpeMode == MpeMode::on)  return true;
        if (settings.mpeMode == MpeMode::off) return false;
        return mcmSeen ? (lowerMembers > 0 || upperMembers > 0) : heuristicMpe;
    }

    // for synths with many voices: what one MPE note's channel is doing (all zero for a channel that is not an MPE member)
    bool isMemberChannel (int ch) const        { return ch >= 0 && ch < 16 && isMember (ch); }
    float memberBendSemitones (int ch) const   { return isMemberChannel (ch) ? bend[ch] * (memberRangeRpn >= 0.0f ? memberRangeRpn : settings.mpeBendRange) : 0.0f; }
    float masterBendSemitones (int memberCh) const { return bend[masterFor (memberCh)] * (masterRangeRpn >= 0.0f ? masterRangeRpn : settings.bendRange); }
    float memberPressure (int ch) const        { return isMemberChannel (ch) ? pressureFor (ch) : 0.0f; }
    float memberTimbre (int ch) const          { return isMemberChannel (ch) ? timbre[ch] : 0.0f; }

private:
    struct Held { uint8_t note = 0, channel = 0, velocity = 0; };
    struct Candidate
    {
        double lastChange = -1.0e12;
        int value = 0, hits = 0, misses = 0;
        bool qualified = false;
        bool viaMpe = false;          // qualified as MPE pressure: only while MPE is on
        bool counted = false;         // already counted for the current note
    };
    enum { candCc2 = 0, candAftertouch, candCc11, candCc7, candCc20, numCandidates };

    static constexpr int maxHeld = 32;
    static constexpr int hitsToQualify = 2;     // consecutive notes with breath-like data around them
    static constexpr int missesToForget = 3;    // consecutive notes without it

    Held& top()                         { return held[numHeld - 1]; }

    bool channelHoldsNote (int ch) const
    {
        for (int i = 0; i < numHeld; ++i)
            if (held[i].channel == ch) return true;
        return false;
    }

    // ---- notes -------------------------------------------------------------
    void noteOn (int ch, int note, int velocity, EngineT& engine)
    {
        const bool stackEmpty = numHeld == 0;

        // The same note-on arriving twice (USB and DIN both connected) must not retrigger.
        if (! stackEmpty && top().note == note && top().channel == ch)
            return;

        // MPE controllers play overlapping notes on different member channels. A single-channel controller
        // never does, even when its channel is changed between notes.
        if (ch != 0 && ! stackEmpty)
            for (int i = 0; i < numHeld; ++i)
                if (held[i].channel != 0 && held[i].channel != ch)
                    heuristicMpe = true;

        // A note-off at this same instant followed by this note-on is a slur, not a new attack.
        const bool slurOverRelease = stackEmpty && pendingOff;
        pendingOff = false;
        bool fresh = stackEmpty && ! slurOverRelease;

        // Several note-ons at the very instant a phrase starts (a chord sent as one): the last one is
        // the melody and starts the note without gliding up to it.
        if (! fresh && std::abs (now - freshAt) < 0.5)      // `now` counts whole samples
            fresh = true;

        if (stackEmpty && ! slurOverRelease)
            onFreshNote();

        removeHeld (ch, note);
        if (numHeld == maxHeld) { for (int i = 1; i < numHeld; ++i) held[i - 1] = held[i]; --numHeld; }
        held[numHeld].note = (uint8_t) note;
        held[numHeld].channel = (uint8_t) ch;
        held[numHeld].velocity = (uint8_t) velocity;
        ++numHeld;
        lastChannel = ch;
        if (fresh)
            freshAt = now;

        resolveBreathSource (engine);
        engine.noteOn (note, (float) velocity / 127.0f, ! fresh);
        engine.keyDown (note, (float) velocity / 127.0f);      // with poly on, every key gets a voice
        updatePerNote (engine);
    }

    void noteOff (int ch, int note, EngineT& engine)
    {
        engine.keyUp (note);
        if (numHeld == 0) return;
        const bool wasTop = top().note == note && top().channel == ch;
        if (! removeHeld (ch, note)) return;
        if (! wasTop) return;                    // a slurred-from note letting go: the current note carries on

        if (numHeld == 0)
        {
            pendingOff = true;                   // released at flush(), unless a note-on follows at this instant
            return;
        }

        // fall back to the note still held underneath
        lastChannel = top().channel;
        engine.noteOn (top().note, (float) top().velocity / 127.0f, true);
        updatePerNote (engine);
    }

    bool removeHeld (int ch, int note)
    {
        for (int i = 0; i < numHeld; ++i)
            if (held[i].note == note && held[i].channel == ch)
            {
                for (int j = i + 1; j < numHeld; ++j) held[j - 1] = held[j];
                --numHeld;
                return true;
            }
        return false;
    }

    // ---- MPE zones -----------------------------------------------------------
    int effectiveLowerMembers() const   { return mcmSeen ? lowerMembers : 15; }   // no configuration message: assume one full lower zone
    bool isMember (int ch) const
    {
        if (! mpeActive()) return false;
        if (ch >= 1 && ch <= effectiveLowerMembers()) return true;
        return mcmSeen && upperMembers > 0 && ch <= 14 && ch >= 15 - upperMembers;
    }
    int masterFor (int ch) const        { return (ch >= 1 && ch <= effectiveLowerMembers()) ? 0 : 15; }

    void updatePitchBend (EngineT& engine)
    {
        const int ch = lastChannel;
        float semis;
        if (isMember (ch))
            semis = bend[ch] * (memberRangeRpn >= 0.0f ? memberRangeRpn : settings.mpeBendRange)
                  + bend[masterFor (ch)] * (masterRangeRpn >= 0.0f ? masterRangeRpn : settings.bendRange);
        else
            semis = bend[ch] * settings.bendRange;
        engine.setPitchBendSemitones (semis);
    }

    // Things that belong to the sounding note's channel: bend, pressure, slide.
    void updatePerNote (EngineT& engine)
    {
        updatePitchBend (engine);
        if (resolved == BreathSource::aftertouch)
            engine.setBreath (breathValue());
        if (resolved != BreathSource::cc74 && mpeActive())
            engine.setBrightness (timbre[lastChannel]);
    }

    // ---- breath ----------------------------------------------------------------
    // A wind controller turns breath into notes, so its breath data is on the move and above zero right
    // around each fresh note-on: just before it with breath-derived velocity (the NuRAD default), just
    // after it with a fixed velocity. Wheels, pedals at rest and keyboard aftertouch (which comes later,
    // when the player leans on a key) are not. CC2 is "breath controller" by definition.
    void forgetBreathSources()
    {
        for (auto& c : candidates) c = Candidate();
        resolved = BreathSource::automatic;
    }

    void registerHit (Candidate& c)
    {
        if (c.counted) return;
        c.counted = true;
        c.misses = 0;
        if (++c.hits >= hitsToQualify)
            c.qualified = true;
    }

    void touchCandidate (int index, int value, int ch)
    {
        auto& c = candidates[index];
        c.lastChange = now;
        c.value = value;
        if (index == candCc2)
            c.qualified = true;
        if (index == candAftertouch && value > 0 && isMember (ch) && channelHoldsNote (ch))
        {
            c.qualified = true;                          // MPE pressure on a sounding note is the expression axis
            c.viaMpe = true;
        }
        if (value > 0 && now - lastFresh <= 0.04 * sr)
            registerHit (c);                             // data that starts right after the note-on
    }

    void onFreshNote()
    {
        const double window = 0.08 * sr;
        for (int i = 0; i < numCandidates; ++i)
        {
            auto& c = candidates[i];
            if (lastFresh > -1.0e11 && ! c.counted)
            {
                // the previous note had nothing breath-like around it
                c.hits = 0;
                if (c.qualified && i != candCc2 && ! c.viaMpe && ++c.misses >= missesToForget)
                    c.qualified = false;
            }
            c.counted = false;
            if (c.value > 0 && now - c.lastChange <= window)
                registerHit (c);
        }
        lastFresh = now;
    }

    void resolveBreathSource (EngineT& engine)
    {
        BreathSource wanted = settings.breathSource;
        if (wanted == BreathSource::automatic)
        {
            const auto& at = candidates[candAftertouch];
            const bool pressureOk = at.qualified && (! at.viaMpe || mpeActive());

            if (pressureOk && at.viaMpe)
                wanted = BreathSource::aftertouch;       // an MPE controller's pressure wins while MPE is on
            else if (candidates[candCc2].qualified)
                wanted = BreathSource::cc2;
            else if (pressureOk)
                wanted = BreathSource::aftertouch;
            else if (candidates[candCc11].qualified)
                wanted = BreathSource::cc11;
            else if (candidates[candCc7].qualified)
                wanted = BreathSource::cc7;
            else if (candidates[candCc20].qualified)
                wanted = BreathSource::cc20;
        }

        engine.setBreathExpected (wanted != BreathSource::automatic);

        if (wanted == resolved) return;
        resolved = wanted;
        if (resolved != BreathSource::automatic)
            engine.setBreath (breathValue());            // pick up where the newly chosen source currently is
    }

    static int ccNumberFor (BreathSource s)
    {
        switch (s)
        {
            case BreathSource::cc2:  return 2;
            case BreathSource::cc11: return 11;
            case BreathSource::cc7:  return 7;
            case BreathSource::cc1:  return 1;
            case BreathSource::cc74: return 74;
            case BreathSource::cc20: return 20;
            case BreathSource::automatic:
            case BreathSource::aftertouch:
            default:                 return -1;
        }
    }

    float ccValue (int cc) const
    {
        const int lsbCc = cc + 32;
        if (cc < 32 && lsbSeen[lsbCc])
            return (float) ((ccMsb[cc] << 7) | ccLsb[lsbCc]) / 16383.0f;
        return (float) ccMsb[cc] / 127.0f;
    }

    float pressureFor (int ch) const
    {
        // an MPE note with no pressure of its own follows the zone's master channel
        if (isMember (ch) && ! pressureSeen[ch])
            return pressure[masterFor (ch)];
        return pressure[ch];
    }

    float breathValue() const
    {
        if (resolved == BreathSource::aftertouch) return pressureFor (lastChannel);
        const int cc = ccNumberFor (resolved);
        return cc >= 0 ? ccValue (cc) : 0.0f;
    }

    void channelPressure (int ch, int value, EngineT& engine)
    {
        pressure[ch] = (float) value / 127.0f;
        pressureSeen[ch] = true;
        touchCandidate (candAftertouch, value, ch);
        resolveBreathSource (engine);
        if (resolved == BreathSource::aftertouch && (ch == lastChannel || (isMember (lastChannel) && ch == masterFor (lastChannel))))
            engine.setBreath (pressureFor (lastChannel));
    }

    // ---- controllers -------------------------------------------------------------
    void controller (int ch, int cc, int value, EngineT& engine)
    {
        // 14-bit pairs: the coarse value arrives first, the fine value (CC + 32) follows
        if (cc < 32)                  { ccMsb[cc] = (uint8_t) value; if (lsbSeen[cc + 32]) ccLsb[cc + 32] = 0; }
        else if (cc < 64)             { ccLsb[cc] = (uint8_t) value; lsbSeen[cc] = true; }
        else                          { ccMsb[cc] = (uint8_t) value; }

        switch (cc)
        {
            case 2:  touchCandidate (candCc2, value, ch);  break;
            case 11: touchCandidate (candCc11, value, ch); break;
            case 7:  touchCandidate (candCc7, value, ch);  break;
            case 20: touchCandidate (candCc20, value, ch); break;
            default: break;
        }
        resolveBreathSource (engine);

        const int breathCc = ccNumberFor (resolved);
        if (breathCc >= 0 && (cc == breathCc || (breathCc < 32 && cc == breathCc + 32)))
        {
            engine.setBreath (ccValue (breathCc));
            return;
        }

        switch (cc)
        {
            case 1:                                   // lip sensor (current firmware) / mod wheel
            case 4:                                   // lip sensor (older firmware default)
                engine.setMod ((float) value / 127.0f);
                break;

            case 74:                                  // brightness / MPE slide
                timbre[ch] = (float) value / 127.0f;
                if (! mpeActive() || ch == lastChannel)
                    engine.setBrightness (timbre[ch]);
                break;

            case 5:   cc5 = value; cc5Seen = true; updateGlide (engine); break;     // portamento time
            case 65:                                                                // portamento switch
            {
                const bool on = value >= 64;
                if (on && ! cc65On)
                    cc5Seen = false;                  // a fresh switch-on: a glide amount must come after it (or none at all)
                cc65On = on;
                cc65Seen = true;
                updateGlide (engine);
                break;
            }

            case 101: rpnMsb[ch] = (uint8_t) value; break;
            case 100: rpnLsb[ch] = (uint8_t) value; break;
            case 99:                                  // an NRPN is selected: data entry is not for an RPN
            case 98:  rpnMsb[ch] = rpnLsb[ch] = 127; pendingData[ch] = -1; break;
            case 6:   pendingData[ch] = value; break; // applied at flush(), once CC101/CC100 at this instant are in

            case 120:                                 // all sound off
            case 123: allNotesOff (engine); break;    // all notes off (the NuRAD's panic)
            case 121:                                 // reset all controllers
                for (int c = 0; c < 16; ++c) { bend[c] = pressure[c] = 0.0f; pressureSeen[c] = false; }
                engine.setMod (0.0f);
                updatePitchBend (engine);
                break;

            default: break;                           // CC7 / CC11 housekeeping, sustain, program select...: harmless
        }
    }

    // The bite sensor sends CC65 = 127 then CC5 = pressure; some glide modes send only one of the two.
    void updateGlide (EngineT& engine)
    {
        const bool switchedOn = cc65Seen ? cc65On : true;
        const bool hasAmount  = cc5Seen ? cc5 > 0 : (cc65Seen && cc65On);
        engine.setControllerGlide (switchedOn && hasAmount, cc5Seen ? (float) cc5 / 127.0f : 1.0f);
    }

    void dataEntry (int ch, int value, EngineT& engine)
    {
        if (rpnMsb[ch] != 0) return;

        if (rpnLsb[ch] == 6 && (ch == 0 || ch == 15))             // MPE Configuration Message
        {
            mcmSeen = true;
            (ch == 0 ? lowerMembers : upperMembers) = value > 15 ? 15 : value;
            memberRangeRpn = masterRangeRpn = -1.0f;              // a new zone starts from the default ranges
            if (lowerMembers == 0 && upperMembers == 0)
                heuristicMpe = false;                             // MPE switched off by the host
        }
        else if (rpnLsb[ch] == 0 && mpeActive())                  // pitch-bend sensitivity
        {
            (isMember (ch) ? memberRangeRpn : masterRangeRpn) = (float) value;
        }
        updatePitchBend (engine);
    }

    Settings settings;
    double sr = 44100.0, now = 0.0;

    Held held[maxHeld];
    int numHeld = 0, lastChannel = 0;
    bool pendingOff = false;
    double freshAt = -1.0, lastFresh = -1.0e12;

    float bend[16] = {}, pressure[16] = {}, timbre[16] = {};
    bool pressureSeen[16] = {};
    uint8_t rpnMsb[16] = {}, rpnLsb[16] = {};
    int pendingData[16] = {};
    uint8_t ccMsb[128] = {}, ccLsb[128] = {};
    bool lsbSeen[128] = {};

    Candidate candidates[numCandidates];
    BreathSource resolved = BreathSource::automatic;

    bool mcmSeen = false, heuristicMpe = false;
    int lowerMembers = 0, upperMembers = 0;
    float memberRangeRpn = -1.0f, masterRangeRpn = -1.0f;

    int cc5 = 0;
    bool cc5Seen = false, cc65Seen = false, cc65On = false;
};

using MidiRouter = MidiRouterT<Engine>;

} // namespace skweepy
