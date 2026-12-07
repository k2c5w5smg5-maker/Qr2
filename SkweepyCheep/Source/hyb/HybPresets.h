// Mockingbird: the factory presets. Each names its two built-in sounds and sets what differs from the defaults.
#pragma once

#include <string>
#include <utility>
#include <vector>

namespace skweepy::hyb
{

struct HybPreset
{
    std::string name;
    int soundA, soundB;                                   // built-in sounds: 0 Pluck, 1 Bowed, 2 Flute, 3 Voice, 4 Brass, 5 Organ, 6 Analog Saw, 7 Analog Square, 8 Growl
    std::vector<std::pair<const char*, float>> values;    // parameter id -> real value (menus: item index)
};

// the earlier presets are plain hybrids: no wobble, no sub, the filter open, the keyboard at pitch
#define SKWEEPY_HYB_PLAIN { "wob_filter", 0 }, { "wob_morph", 0 }, { "wob_grit", 0 }, { "sub", 0 }, { "thick", 0.15f }, { "drive", 0.1f }, { "cutoff", 20000 }, { "reso", 0 }, { "octave", 0 }, { "drift", 0.2f }, { "master", 0.36f }

inline std::vector<HybPreset> factoryPresets()
{
    return {
        // ---- basses (sounds: 6 Analog Saw, 7 Analog Square, 8 Growl)
        { "Big Wobble",      6, 8, { } },                                                                       // what Init is: saw to growl, in eighths
        { "Talking Bass",    8, 3, { { "wob_morph", 0.95f }, { "wob_filter", 0.3f }, { "wob_rate", 2 }, { "cutoff", 3200 } } },
        { "Square Womp",     7, 6, { { "cyc_mode", 2 }, { "wob_morph", 0.85f }, { "wob_filter", 0.75f }, { "wob_rate", 5 }, { "reso", 0.45f } } },
        { "Reese Engine",    6, 7, { { "cyc_mix", 0.5f }, { "thick", 1 }, { "drift", 0.8f }, { "wob_filter", 0.3f }, { "wob_morph", 0.2f }, { "wob_grit", 0 }, { "wob_rate", 0 }, { "cutoff", 1100 }, { "sub", 0.75f } } },
        { "Grit Pump",       6, 4, { { "wob_grit", 1 }, { "wob_filter", 0.35f }, { "wob_morph", 0.3f }, { "wob_rate", 6 }, { "drive", 0.45f }, { "cutoff", 2600 } } },
        { "Moog Mono",       6, 7, { { "cyc_mix", 0.3f }, { "mono", 1 }, { "glide", 90 }, { "wob_filter", 0 }, { "wob_morph", 0 }, { "wob_grit", 0 }, { "cutoff", 700 }, { "reso", 0.5f }, { "sub", 0.8f }, { "drive", 0.55f } } },
        { "Brass Tyrant",    4, 8, { { "wob_morph", 0.7f }, { "wob_filter", 0.5f }, { "wob_rate", 2 }, { "drive", 0.5f }, { "thick", 0.8f } } },
        { "Octave Engine",   6, 7, { { "cyc_mix", 0.5f }, { "cyc_mode", 1 }, { "wob_morph", 0 }, { "wob_filter", 0.6f }, { "wob_grit", 0.5f }, { "wob_rate", 3 }, { "octave", 0 } } },
        { "Slow Tide",       8, 6, { { "wob_rate", 0 }, { "wob_filter", 0.9f }, { "wob_morph", 1 }, { "wob_grit", 0.2f }, { "reso", 0.55f }, { "thick", 0.9f } } },
        { "Sixteenth Chew",  7, 8, { { "wob_rate", 6 }, { "wob_filter", 0.8f }, { "wob_morph", 0.8f }, { "wob_grit", 0.6f }, { "cutoff", 3000 } } },
        // ---- plain hybrids
        { "Singing Organ",   5, 3, { SKWEEPY_HYB_PLAIN, {  "pitch_mix", 1 }, { "amp_mix", 1 } } },                               // organ cycles, the voice's glide, swell and vibrato
        { "Plucked Voice",   3, 0, { SKWEEPY_HYB_PLAIN, {  "amp_mix", 1 }, { "atk_mix", 1 }, { "loop_mode", 0 } } },             // "ah" cycles that start and die like a string
        { "Bowed Brass",     4, 1, { SKWEEPY_HYB_PLAIN, {  "pitch_mix", 1 }, { "amp_mix", 1 }, { "atk_mix", 1 } } },             // brass wave with the bow's slow start and vibrato
        { "Flute String",    2, 0, { SKWEEPY_HYB_PLAIN, {  "cyc_mix", 0.5f }, { "atk_mix", 1 }, { "amp_mix", 0.6f } } },         // half flute, half string, plucked
        { "Brass Voice",     4, 3, { SKWEEPY_HYB_PLAIN, {  "cyc_mix", 0.5f }, { "pitch_mix", 1 }, { "pitch_amt", 1.3f } } },
        { "Octave Flicker",  2, 4, { SKWEEPY_HYB_PLAIN, {  "cyc_mix", 0.5f }, { "cyc_mode", 1 }, { "amp_mix", 0.3f } } },        // every other cycle brass: a tone an octave down
        { "Third Cycle",     5, 1, { SKWEEPY_HYB_PLAIN, {  "cyc_mix", 0.34f }, { "cyc_mode", 1 }, { "pitch_mix", 1 } } },        // one cycle in three is the bow's
        { "Half and Half",   3, 4, { SKWEEPY_HYB_PLAIN, {  "cyc_mix", 0.5f }, { "cyc_mode", 2 } } },                             // each cycle: the voice's front, the brass's back
        { "Splice Sweep",    0, 5, { SKWEEPY_HYB_PLAIN, {  "cyc_mix", 0.3f }, { "cyc_mode", 2 }, { "amp_mix", 1 }, { "atk_mix", 0 } } },
        { "Click Bow",       1, 5, { SKWEEPY_HYB_PLAIN, {  "atk_mix", 1 }, { "atk_level", 1.5f } } },                            // bowed note with the organ's key click
        { "Wide Vibrato",    5, 1, { SKWEEPY_HYB_PLAIN, {  "pitch_mix", 1 }, { "pitch_amt", 2 } } },
        { "Slow Motion",     3, 2, { SKWEEPY_HYB_PLAIN, {  "cyc_mix", 0.4f }, { "pitch_mix", 0.5f }, { "speed", 0.4f }, { "release", 600 } } },
        { "Wind Lead",       2, 3, { SKWEEPY_HYB_PLAIN, {  "cyc_mix", 0.35f }, { "pitch_mix", 1 }, { "mono", 1 }, { "glide", 80 }, { "atk_level", 0.7f } } },   // for a breath controller
        { "Steady Hybrid",   4, 5, { SKWEEPY_HYB_PLAIN, {  "cyc_mix", 0.5f }, { "pitch_amt", 0 }, { "amp_amt", 0 }, { "atk_level", 0 }, { "fade_in", 8 } } },   // no curves, no attack: just the hybrid wave
    };
}

} // namespace skweepy::hyb
