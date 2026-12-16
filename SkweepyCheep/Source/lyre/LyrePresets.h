// Lyrebird: the factory presets. Each is a few slots filled in: a type, a mix and the knobs that differ from that type's own
// defaults, given by name and in real units (Hz, ms, dB, %), so they read the way the knobs show them.
#pragma once

#include <juce_core/juce_core.h>

#include <initializer_list>
#include <utility>
#include <vector>

#include "LyreParameters.h"

namespace skweepy::lyre
{

struct LyrePreset
{
    juce::String name, tag;
    std::vector<std::pair<juce::String, float>> values;      // parameter id -> its real value
};

namespace presets
{
    struct Knob { const char* name; float value; };
    struct Fill { const char* type; float mix; std::vector<Knob> knobs; bool on = true; };

    // how many types or knob names the presets asked for that do not exist (the check tool wants none)
    inline int& mistakes()                                { static int n = 0;  return n; }

    // one slot: its type, mix, and every knob (the type's default unless given here)
    inline void fill (std::vector<std::pair<juce::String, float>>& v, int slot, const Fill& f)
    {
        const int t = typeFromId (f.type);
        jassert (t >= 0);
        if (t < 0) { ++mistakes();  return; }
        const auto& info = unitInfo (t);
        v.emplace_back (slotParam (slot, "type"), (float) t);
        v.emplace_back (slotParam (slot, "mix"), f.mix);
        v.emplace_back (slotParam (slot, "on"), f.on ? 1.0f : 0.0f);
        for (int k = 0; k < numKnobs; ++k)
        {
            float real = info.k[k].def;
            for (const auto& kn : f.knobs) if (juce::String (kn.name) == info.k[k].name) real = kn.value;
            v.emplace_back (knobParam (slot, k), knobNorm (info.k[k], real));
        }
        for (const auto& kn : f.knobs)
        {
            bool known = false;
            for (int k = 0; k < numKnobs; ++k) known = known || juce::String (kn.name) == info.k[k].name;
            jassert (known);                                  // a knob name that is not on this type
            if (! known) ++mistakes();
        }
    }

    inline LyrePreset make (const char* name, const char* tag, std::initializer_list<Fill> slots, float mix = 1.0f, float outDb = 0.0f)
    {
        LyrePreset p { name, tag, {} };
        int s = 0;
        for (const auto& f : slots) fill (p.values, s++, f);
        if (mix < 0.999f) p.values.emplace_back ("mix", mix);
        if (std::abs (outDb) > 0.01f) p.values.emplace_back ("output", outDb);
        return p;
    }

    inline std::vector<LyrePreset> factory()
    {
        std::vector<LyrePreset> v;
        auto add = [&v] (LyrePreset p) { v.push_back (std::move (p)); };

        // ---- mix tools ----
        add (make ("Vocal Chain", "Mix Tools", { { "eq", 1, { { "Low", -3 }, { "Low Freq", 150 }, { "Mid", 2 }, { "Mid Freq", 3000 }, { "High", 3 } } },
                                                { "deess", 1, { { "Threshold", -28 } } },
                                                { "comp", 1, { { "Threshold", -22 }, { "Ratio", 3 }, { "Attack", 5 }, { "Release", 120 }, { "Makeup", 4 } } },
                                                { "plate", 0.25f, { { "Decay", 1.4f }, { "Pre-delay", 30 } } } }));
        add (make ("Drum Bus Glue", "Mix Tools", { { "comp", 1, { { "Threshold", -16 }, { "Ratio", 2.5f }, { "Attack", 20 }, { "Release", 100 }, { "Makeup", 3 } } },
                                                  { "sat", 0.5f, { { "Drive", 8 } } },
                                                  { "transient", 1, { { "Attack", 0.3f }, { "Sustain", -0.1f } } },
                                                  { "limiter", 1, { { "Ceiling", -1 }, { "Drive", 2 } } } }));
        add (make ("Master Polish", "Mix Tools", { { "tilt", 1, { { "Tilt", 1.5f }, { "Air", 2 } } },
                                                  { "multiband", 1, { { "Depth", 0.25f } } },
                                                  { "widener", 1, { { "Width", 1.2f }, { "Bass Mono", 150 } } },
                                                  { "limiter", 1, { { "Ceiling", -1 }, { "Drive", 4 }, { "Release", 80 } } } }));
        add (make ("Bass Weight", "Mix Tools", { { "bassenh", 1, { { "Amount", 0.6f }, { "Freq", 90 } } },
                                                { "comp", 1, { { "Threshold", -20 }, { "Ratio", 4 }, { "Attack", 15 }, { "Release", 80 }, { "Makeup", 3 } } },
                                                { "utility", 1, { { "Width", 0.6f } } } }));
        add (make ("OTT Squash", "Mix Tools", { { "multiband", 1, { { "Depth", 1 }, { "High", 2 } } } }));
        add (make ("Kick Pump 1/4", "Mix Tools", { { "pump", 1, { { "Rate", 2 }, { "Depth", 0.8f } } } }));
        add (make ("Drum Gate", "Mix Tools", { { "gate", 1, { { "Threshold", -18 }, { "Hold", 10 }, { "Release", 60 }, { "Range", -30 } } },
                                              { "transient", 1, { { "Attack", 0.4f }, { "Sustain", -0.3f } } } }));

        // ---- space ----
        add (make ("Small Room", "Space", { { "room", 0.5f, {} } }));
        add (make ("Big Hall", "Space", { { "hall", 0.6f, { { "Decay", 3.5f } } } }));
        add (make ("Vocal Plate", "Space", { { "plate", 0.5f, {} } }));
        add (make ("Surf Spring", "Space", { { "spring", 0.7f, { { "Boing", 0.85f }, { "Decay", 2.6f } } } }));
        add (make ("Angel Shimmer", "Space", { { "shimmer", 0.6f, { { "Shimmer", 0.7f }, { "Decay", 8 } } } }));
        add (make ("80s Gated Snare", "Space", { { "gatedverb", 0.8f, { { "Gate", 220 }, { "Threshold", -24 } } } }));
        add (make ("Ghost Swell", "Space", { { "reverseverb", 0.8f, { { "Length", 900 } } } }));
        add (make ("Dotted Eighth Echo", "Space", { { "pingpong", 0.5f, { { "Sync", 9 }, { "Feedback", 0.45f } } } }));
        add (make ("Tape Echo", "Space", { { "tapedelay", 0.6f, { { "Time", 330 }, { "Feedback", 0.55f }, { "Age", 0.5f } } } }));
        add (make ("Dub Siren Delay", "Space", { { "dubdelay", 0.7f, { { "Feedback", 0.85f }, { "Sweep", 0.6f } } }, { "hall", 0.3f, {} } }));
        add (make ("Rockabilly Slap", "Space", { { "slapback", 0.8f, {} } }));
        add (make ("Backwards Echo", "Space", { { "revdelay", 0.6f, { { "Sync", 10 } } } }));
        add (make ("Rhythm Taps", "Space", { { "multitap", 0.6f, { { "Pattern", 1 }, { "Taps", 3 } } } }));

        // ---- movement ----
        add (make ("Lush Chorus", "Movement", { { "chorus", 1, { { "Voices", 2 }, { "Depth", 0.6f } } } }));
        add (make ("String Machine", "Movement", { { "ensemble", 1, { { "Depth", 0.7f } } }, { "hall", 0.3f, {} } }));
        add (make ("Jet Flanger", "Movement", { { "flanger", 1, { { "Feedback", 0.75f }, { "Rate", 0.15f } } } }));
        add (make ("70s Phaser", "Movement", { { "phaser", 1, { { "Stages", 1 }, { "Feedback", 0.5f } } } }));
        add (make ("Organ Rotary Fast", "Movement", { { "rotary", 1, { { "Speed", 1 }, { "Drive", 0.4f } } } }));
        add (make ("Trem Pulse 1/8", "Movement", { { "tremolo", 1, { { "Sync", 6 }, { "Depth", 0.8f }, { "Shape", 2 } } } }));
        add (make ("Seasick Vibrato", "Movement", { { "vibrato", 1, { { "Rate", 1.2f }, { "Depth", 45 } } } }));
        add (make ("Barber Pole", "Movement", { { "freqshift", 1, { { "Shift", 3 }, { "Feedback", 0.6f } } } }));
        add (make ("Wah Funk", "Movement", { { "autowah", 1, { { "Sensitivity", 0.7f } } }, { "overdrive", 0.4f, {} } }));
        add (make ("Talking Vowels", "Movement", { { "formant", 1, { { "LFO Rate", 0.6f }, { "LFO Depth", 0.8f }, { "Resonance", 0.7f } } } }));
        add (make ("Filter Sweep 1 bar", "Movement", { { "lowpass", 1, { { "Cutoff", 900 }, { "Resonance", 0.55f }, { "LFO Rate", 0.5f }, { "LFO Depth", 0.7f } } } }));

        // ---- drive ----
        add (make ("Warm Tube", "Drive", { { "sat", 1, { { "Drive", 10 }, { "Bias", 0.3f } } } }));
        add (make ("Pedal Crunch", "Drive", { { "overdrive", 1, { { "Drive", 24 } } }, { "eq", 1, { { "Mid", 3 }, { "Mid Freq", 1200 } } } }));
        add (make ("Fuzz Wall", "Drive", { { "fuzz", 1, { { "Fuzz", 0.9f } } }, { "lowpass", 1, { { "Cutoff", 5000 }, { "Resonance", 0.1f } } } }));
        add (make ("Synth Folder", "Drive", { { "folder", 1, { { "Fold", 0.6f } } } }));
        add (make ("8-Bit", "Drive", { { "crush", 1, { { "Bits", 6 } } }, { "downsample", 1, { { "Rate", 11025 } } } }));
        add (make ("Robot Ring", "Drive", { { "ringmod", 1, { { "Freq", 90 } } }, { "formant", 0.5f, { { "Vowel", 0.5f } } } }));
        add (make ("Tape Saturation", "Drive", { { "tape", 1, { { "Drive", 9 }, { "Wow", 0.15f } } } }));

        // ---- pitch & texture ----
        add (make ("Octave Down Bass", "Pitch", { { "octaver", 1, { { "Sub 1", 0.8f }, { "Sub 2", 0.2f } } } }));
        add (make ("Major Harmony", "Pitch", { { "harmonizer", 1, {} } }));
        add (make ("Chipmunk", "Pitch", { { "pitch", 1, { { "Semitones", 12 } } } }));
        add (make ("Monster Voice", "Pitch", { { "pitch", 1, { { "Semitones", -7 } } }, { "distortion", 0.3f, { { "Clip", 1 } } } }));
        add (make ("Wide Double", "Pitch", { { "doubler", 1, { { "Voices", 1 } } } }));
        add (make ("Grain Cloud", "Pitch", { { "granular", 1, { { "Density", 0.8f }, { "Spray", 0.6f }, { "Grain", 120 } } }, { "hall", 0.4f, {} } }));
        add (make ("Frozen Pad", "Pitch", { { "granular", 1, { { "Freeze", 1 }, { "Density", 0.9f }, { "Grain", 250 }, { "Spray", 0.4f } } }, { "shimmer", 0.5f, {} } }));

        // ---- lo-fi: defects used gently ----
        add (make ("Dusty Record", "Lo-Fi", { { "warpedvinyl", 1, { { "Warp", 0.2f }, { "Dust", 0.5f }, { "Crackle", 0.4f } } } }));
        add (make ("Old Cassette", "Lo-Fi", { { "chewedtape", 1, { { "Chew", 0.25f }, { "Dropouts", 0.1f }, { "Wow", 0.25f } } } }));
        add (make ("VHS Memories", "Lo-Fi", { { "vhs", 1, {} }, { "chorus", 0.3f, {} } }));
        add (make ("Answering Machine", "Lo-Fi", { { "answering", 1, {} } }));
        add (make ("Lo-Fi Hip Hop", "Lo-Fi", { { "warpedvinyl", 1, { { "Warp", 0.15f }, { "Crackle", 0.25f } } }, { "lowpass", 1, { { "Cutoff", 6000 }, { "Slope", 0 } } },
                                              { "crush", 0.5f, { { "Bits", 10 } } }, { "comp", 1, { { "Threshold", -20 }, { "Makeup", 3 } } } }));
        add (make ("128 kbps", "Lo-Fi", { { "lowbitrate", 1, { { "Bitrate", 128 } } } }));
        add (make ("Phone Speaker", "Lo-Fi", { { "tinyspeaker", 1, {} } }));
        add (make ("Under Water", "Lo-Fi", { { "water", 1, {} } }));

        // ---- broken: the defects as they are ----
        add (make ("Skipping CD", "Broken", { { "skippingcd", 1, { { "Skips", 0.55f } } } }));
        add (make ("Corrupt File", "Broken", { { "corrupt", 1, {} } }));
        add (make ("Laptop Can't Keep Up", "Broken", { { "underrun", 1, { { "Underruns", 0.6f }, { "Repeat", 0.6f } } } }));
        add (make ("24 kbps Stream", "Broken", { { "lowbitrate", 1, { { "Bitrate", 24 }, { "Swirl", 0.8f } } } }));
        add (make ("Buffering...", "Broken", { { "badstream", 1, { { "Buffering", 0.5f } } } }));
        add (make ("Bluetooth Out Of Range", "Broken", { { "bluetooth", 1, { { "Distance", 0.7f } } } }));
        add (make ("Flat Battery", "Broken", { { "battery", 1, { { "Charge", 0.2f } } } }));
        add (make ("Loose Jack", "Broken", { { "badcable", 1, { { "Looseness", 0.6f } } } }));
        add (make ("Hum Everywhere", "Broken", { { "groundloop", 1, { { "Hum", 0.6f } } } }));
        add (make ("Blown Woofer", "Broken", { { "blown", 1, { { "Damage", 0.7f } } } }));
        add (make ("Dropped Mic", "Broken", { { "bustedmic", 1, {} } }));
        add (make ("Bad Line", "Broken", { { "droppedcall", 1, { { "Signal", 0.3f } } } }));
        add (make ("Off Station", "Broken", { { "brokenradio", 1, { { "Tuning", 0.25f } } } }));
        add (make ("Breaker Breaker", "Broken", { { "walkie", 1, {} } }));
        add (make ("Mic Feedback", "Broken", { { "howl", 1, { { "Gain", 0.75f } } } }));
        add (make ("Kicked Amp", "Broken", { { "springcrash", 1, {} } }));
        add (make ("Locked Groove", "Broken", { { "scratched", 1, { { "Stuck", 0.7f } } } }));
        add (make ("Power Cut", "Broken", { { "brownout", 1, { { "Brownouts", 0.6f } } } }));
        add (make ("Crossed Wires", "Broken", { { "crosstalk", 1, { { "Ghost Radio", 0.6f } } } }));
        add (make ("Dying Valve", "Broken", { { "tube", 1, { { "Fail", 0.6f } } } }));
        add (make ("Cooked Amp", "Broken", { { "overheat", 1, { { "Heat", 0.8f } } } }));
        add (make ("Bent Toy", "Broken", { { "circuitbent", 1, {} } }));

        // ---- destroyed: several defects stacked ----
        add (make ("Found In A Skip", "Destroyed", { { "chewedtape", 1, { { "Chew", 0.7f } } }, { "blown", 0.7f, {} }, { "badcable", 1, {} }, { "groundloop", 1, { { "Hum", 0.25f } } } }));
        add (make ("Signal From Space", "Destroyed", { { "brokenradio", 1, { { "Band", 2 }, { "Tuning", 0.15f } } }, { "freqshift", 0.4f, { { "Shift", -40 } } }, { "shimmer", 0.4f, {} } }));
        add (make ("Server Meltdown", "Destroyed", { { "corrupt", 1, { { "Corruption", 0.6f } } }, { "underrun", 1, {} }, { "lowbitrate", 1, { { "Bitrate", 32 } } } }));
        add (make ("Last Voicemail", "Destroyed", { { "droppedcall", 1, { { "Signal", 0.2f } } }, { "answering", 1, {} }, { "hall", 0.25f, {} } }));
        add (make ("Basement Rave", "Destroyed", { { "tinyspeaker", 1, { { "Volume", 0.8f } } }, { "blown", 0.5f, {} }, { "room", 0.4f, {} } }));
        add (make ("Dead Walkman", "Destroyed", { { "battery", 1, { { "Charge", 0.3f } } }, { "chewedtape", 1, {} }, { "brownout", 1, { { "Brownouts", 0.5f } } } }));
        add (make ("Haunted Radio", "Destroyed", { { "crosstalk", 1, { { "Ghost Radio", 0.8f } } }, { "brokenradio", 1, {} }, { "reverseverb", 0.5f, {} } }));
        add (make ("Glitch Machine", "Destroyed", { { "circuitbent", 1, { { "Chaos", 0.7f } } }, { "skippingcd", 1, {} }, { "crush", 0.6f, { { "Bits", 7 } } }, { "pingpong", 0.3f, {} } }));
        return v;
    }
}

} // namespace skweepy::lyre
