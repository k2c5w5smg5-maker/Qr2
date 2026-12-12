// Woodpecker: the factory presets, by group.
#pragma once

#include <juce_core/juce_core.h>

#include <utility>
#include <vector>

#include "StutEngine.h"

namespace skweepy::stut
{

struct StutPreset
{
    juce::String name, tag;
    std::vector<std::pair<juce::String, float>> values;
};

namespace presets
{
    // the positions of the lengths in the STUTTER and REFRESH lists
    enum Len { s64 = 0, s32t, s32, s16t, s16, s8t, s16d, s8, s4t, s8d, s4, s2, s1 };
    enum Ref { r16 = 0, r8, r4, r2, r1, r2bars, r4bars };

    struct PB
    {
        StutPreset p;
        PB (const char* name, const char* tag)                  { p.name = name;  p.tag = tag; }
        PB& set (const juce::String& id, float v)               { p.values.emplace_back (id, v);  return *this; }
        PB& stutter (Len len)                                   { return set ("stutter", (float) len); }
        PB& refresh (Ref ref)                                   { return set ("refresh", (float) ref); }
        PB& freeMs (float stutterMs, float refreshMs)           { return set ("stutter_sync", 0.0f).set ("stutter_ms", stutterMs).set ("refresh_sync", 0.0f).set ("refresh_ms", refreshMs); }
        PB& noRepeats()                                         { return set ("depth", 0.0f); }
        PB& fx (int module, float amount, float second = -1.0f)
        {
            const juce::String id (moduleInfo (module).id);
            set (id + "_on", 1.0f).set (id + "_amt", amount);
            if (second >= 0.0f) set (id + "_x", second);
            return *this;
        }
        operator StutPreset() const                             { return p; }
    };

    inline std::vector<StutPreset> factory()
    {
        std::vector<StutPreset> v;
        // ---- Rolls ----
        v.push_back (PB ("Classic 16ths", "Rolls").stutter (s16).refresh (r2));
        v.push_back (PB ("Roll Up", "Rolls").stutter (s8).refresh (r1).set ("roll", 1.0f));
        v.push_back (PB ("Roll Down", "Rolls").stutter (s32).refresh (r1).set ("roll", -1.0f));
        v.push_back (PB ("Snare Roll", "Rolls").stutter (s16).refresh (r1).set ("roll", 0.75f).fx (modHiPass, 0.25f).fx (modFade, 0.6f, 0.9f));
        v.push_back (PB ("Triplet Roll", "Rolls").stutter (s8t).refresh (r2));
        v.push_back (PB ("Dotted Skip", "Rolls").stutter (s8d).refresh (r1));
        v.push_back (PB ("Ratchet", "Rolls").stutter (s32).refresh (r4).fx (modGate, 0.35f));
        v.push_back (PB ("Buzz Roll", "Rolls").stutter (s64).refresh (r4).set ("roll", 0.5f));
        v.push_back (PB ("Riser Roll", "Rolls").stutter (s8).refresh (r2bars).set ("roll", 1.0f).set ("pitch", 12.0f).fx (modHiPass, 0.3f).fx (modFade, 0.5f, 0.9f));
        v.push_back (PB ("Half Bar Echo", "Rolls").stutter (s4).refresh (r1).fx (modFade, 0.6f, 0.0f).fx (modLoPass, 0.3f));
        // ---- Glitch ----
        v.push_back (PB ("Glitch Hop", "Glitch").stutter (s16).refresh (r4).set ("reverse", 0.3f).set ("swing", 0.5f).fx (modCrush, 0.3f, 0.3f));
        v.push_back (PB ("Backspin", "Glitch").stutter (s8).refresh (r2).set ("reverse", 1.0f));
        v.push_back (PB ("Coin Flip", "Glitch").stutter (s16).refresh (r2).set ("reverse", 0.5f));
        v.push_back (PB ("Broken CD", "Glitch").stutter (s32t).refresh (r8).fx (modLofi, 0.35f).fx (modGate, 0.3f));
        v.push_back (PB ("Data Burst", "Glitch").stutter (s64).refresh (r8).fx (modCrush, 0.55f, 0.2f).fx (modDistort, 0.2f));
        v.push_back (PB ("Granular Smear", "Glitch").freeMs (35.0f, 140.0f).set ("reverse", 0.4f).fx (modReverb, 0.35f).fx (modChorus, 0.4f));
        v.push_back (PB ("Robot Hiccup", "Glitch").stutter (s32).refresh (r4).set ("pitch", -7.0f).fx (modPhaser, 0.5f));
        v.push_back (PB ("Pitch Ladder Up", "Glitch").stutter (s16).refresh (r1).set ("pitch", 12.0f));
        v.push_back (PB ("Pitch Ladder Down", "Glitch").stutter (s16).refresh (r1).set ("pitch", -12.0f));
        v.push_back (PB ("Scratch", "Glitch").stutter (s16t).refresh (r4).set ("reverse", 0.5f).set ("pitch", 5.0f).fx (modHiPass, 0.2f));
        // ---- Stops ----
        v.push_back (PB ("Tape Stop Bar", "Stops").noRepeats().refresh (r1).set ("stop", 0.5f));
        v.push_back (PB ("Quick Stop", "Stops").noRepeats().refresh (r4).set ("stop", 1.0f));
        v.push_back (PB ("Stutter and Stop", "Stops").stutter (s16).refresh (r1).set ("stop", 0.25f));
        v.push_back (PB ("Power Down", "Stops").noRepeats().refresh (r2bars).set ("stop", 0.5f).fx (modLoPass, 0.3f).fx (modTape, 0.5f));
        v.push_back (PB ("Drop Fall", "Stops").stutter (s8).refresh (r1).set ("pitch", -24.0f).set ("stop", 0.25f).fx (modFade, 0.5f, 0.0f));
        // ---- Gates ----
        v.push_back (PB ("Trance Gate", "Gates").noRepeats().stutter (s16).fx (modGate, 0.5f));
        v.push_back (PB ("Chop 8ths", "Gates").noRepeats().stutter (s8).fx (modGate, 0.45f));
        v.push_back (PB ("Pluck Gate", "Gates").noRepeats().stutter (s16).fx (modGate, 0.3f, 1.0f));
        v.push_back (PB ("Pump It", "Gates").noRepeats().fx (modDuck, 0.8f, 0.3f));
        v.push_back (PB ("Triplet Gate", "Gates").noRepeats().stutter (s8t).fx (modGate, 0.5f));
        v.push_back (PB ("Tremolo 16ths", "Gates").noRepeats().fx (modTremolo, 0.9f, 0.55f));
        v.push_back (PB ("Swing Gate", "Gates").noRepeats().stutter (s16).set ("swing", 0.7f).fx (modGate, 0.45f));
        // ---- Lo-fi ----
        v.push_back (PB ("Old Sampler", "Lo-fi").stutter (s16).refresh (r2).fx (modLofi, 0.45f).fx (modCrush, 0.25f, 0.3f));
        v.push_back (PB ("Dusty Loop", "Lo-fi").stutter (s4).refresh (r1).fx (modVinyl, 0.5f, 0.6f).fx (modTape, 0.5f));
        v.push_back (PB ("Telephone Stutter", "Lo-fi").stutter (s16).refresh (r2).fx (modPhone, 0.8f));
        v.push_back (PB ("Worn Tape", "Lo-fi").noRepeats().fx (modTape, 0.7f, 0.7f).fx (modVinyl, 0.3f, 0.4f).fx (modSaturate, 0.3f));
        v.push_back (PB ("8-Bit Roll", "Lo-fi").stutter (s8).refresh (r1).set ("roll", 1.0f).fx (modCrush, 0.7f, 0.2f));
        v.push_back (PB ("Radio Cut", "Lo-fi").stutter (s8).refresh (r2).fx (modPhone, 0.7f).fx (modDistort, 0.3f).fx (modGate, 0.3f));
        // ---- Space ----
        v.push_back (PB ("Echo Throw", "Space").stutter (s8).refresh (r1).fx (modDelay, 0.6f, 0.75f).fx (modReverb, 0.3f).fx (modFade, 0.5f, 0.0f));
        v.push_back (PB ("Dub Stutter", "Space").stutter (s8d).refresh (r1).fx (modDelay, 0.7f, 0.6f).fx (modLoPass, 0.35f, 0.3f).fx (modTape, 0.4f));
        v.push_back (PB ("Reverb Freeze", "Space").stutter (s4).refresh (r1).fx (modReverb, 0.8f, 0.9f).fx (modFade, 0.4f, 0.0f));
        v.push_back (PB ("Shimmer Roll", "Space").stutter (s16).refresh (r1).set ("roll", 0.75f).set ("pitch", 12.0f).fx (modReverb, 0.6f, 0.7f).fx (modExcite, 0.4f));
        v.push_back (PB ("Wash Out", "Space").stutter (s32).refresh (r2).fx (modLoPass, 0.5f).fx (modReverb, 0.7f, 0.7f).fx (modChorus, 0.5f));
        // ---- Wide ----
        v.push_back (PB ("Wide Chop", "Wide").stutter (s16).refresh (r2).fx (modSpread, 0.8f).fx (modChorus, 0.4f));
        v.push_back (PB ("Jet Stutter", "Wide").stutter (s8).refresh (r1).fx (modFlanger, 0.7f, 0.7f));
        v.push_back (PB ("Phase Roll", "Wide").stutter (s16).refresh (r1).set ("roll", 0.5f).fx (modPhaser, 0.7f));
        v.push_back (PB ("Vibrato Wobble", "Wide").noRepeats().fx (modVibrato, 0.6f, 0.55f).fx (modChorus, 0.4f));
        // ---- Loud ----
        v.push_back (PB ("Smash", "Loud").stutter (s16).refresh (r2).fx (modSaturate, 0.5f).fx (modComp, 0.6f).fx (modLimiter, 0.4f));
        v.push_back (PB ("Crunch Roll", "Loud").stutter (s8).refresh (r1).set ("roll", 1.0f).fx (modDistort, 0.5f).fx (modHiPass, 0.15f).fx (modLimiter, 0.3f));
        v.push_back (PB ("Bright Cut", "Loud").stutter (s32).refresh (r4).fx (modExcite, 0.6f).fx (modDeEss, 0.5f).fx (modComp, 0.4f));
        // ---- Keys: these wait for a MIDI key ----
        v.push_back (PB ("Play the Keys", "Keys").set ("trigger", 2.0f).refresh (r1));
        v.push_back (PB ("Hold to Stutter", "Keys").set ("trigger", 1.0f).stutter (s16).refresh (r2));
        v.push_back (PB ("Hold to Stop", "Keys").set ("trigger", 1.0f).noRepeats().refresh (r1).set ("stop", 1.0f));
        v.push_back (PB ("Key Rolls", "Keys").set ("trigger", 2.0f).refresh (r1).set ("pitch", 7.0f).fx (modReverb, 0.3f));
        return v;
    }
}

} // namespace skweepy::stut
