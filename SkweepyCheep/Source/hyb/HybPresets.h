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
    int soundA, soundB;                                   // built-in sounds: 0 Pluck, 1 Bowed, 2 Flute, 3 Voice, 4 Brass, 5 Organ
    std::vector<std::pair<const char*, float>> values;    // parameter id -> real value (menus: item index)
};

inline std::vector<HybPreset> factoryPresets()
{
    return {
        { "Singing Organ",   5, 3, { { "blend_adv", 1 }, { "pitch_mix", 1 }, { "amp_mix", 1 } } },                               // organ cycles, the voice's glide, swell and vibrato
        { "Plucked Voice",   3, 0, { { "blend_adv", 1 }, { "amp_mix", 1 }, { "atk_mix", 1 }, { "loop_mode", 0 } } },             // "ah" cycles that start and die like a string
        { "Bowed Brass",     4, 1, { { "blend_adv", 1 }, { "pitch_mix", 1 }, { "amp_mix", 1 }, { "atk_mix", 1 } } },             // brass wave with the bow's slow start and vibrato
        { "Flute String",    2, 0, { { "blend_adv", 1 }, { "cyc_mix", 0.5f }, { "atk_mix", 1 }, { "amp_mix", 0.6f } } },         // half flute, half string, plucked
        { "Brass Voice",     4, 3, { { "blend_adv", 1 }, { "cyc_mix", 0.5f }, { "pitch_mix", 1 }, { "pitch_amt", 1.3f } } },
        { "Octave Flicker",  2, 4, { { "blend_adv", 1 }, { "cyc_mix", 0.5f }, { "cyc_mode", 1 }, { "amp_mix", 0.3f } } },        // every other cycle brass: a tone an octave down
        { "Third Cycle",     5, 1, { { "blend_adv", 1 }, { "cyc_mix", 0.34f }, { "cyc_mode", 1 }, { "pitch_mix", 1 } } },        // one cycle in three is the bow's
        { "Half and Half",   3, 4, { { "blend_adv", 1 }, { "cyc_mix", 0.5f }, { "cyc_mode", 2 } } },                             // each cycle: the voice's front, the brass's back
        { "Splice Sweep",    0, 5, { { "blend_adv", 1 }, { "cyc_mix", 0.3f }, { "cyc_mode", 2 }, { "amp_mix", 1 }, { "atk_mix", 0 } } },
        { "Click Bow",       1, 5, { { "blend_adv", 1 }, { "atk_mix", 1 }, { "atk_level", 1.5f } } },                            // bowed note with the organ's key click
        { "Wide Vibrato",    5, 1, { { "blend_adv", 1 }, { "pitch_mix", 1 }, { "pitch_amt", 2 } } },
        { "Slow Motion",     3, 2, { { "blend_adv", 1 }, { "cyc_mix", 0.4f }, { "pitch_mix", 0.5f }, { "speed", 0.4f }, { "release", 600 } } },
        { "Wind Lead",       2, 3, { { "blend_adv", 1 }, { "cyc_mix", 0.35f }, { "pitch_mix", 1 }, { "mono", 1 }, { "glide", 80 }, { "atk_level", 0.7f } } },   // for a breath controller
        { "Steady Hybrid",   4, 5, { { "blend_adv", 1 }, { "cyc_mix", 0.5f }, { "pitch_amt", 0 }, { "amp_amt", 0 }, { "atk_level", 0 }, { "fade_in", 8 } } },   // no curves, no attack: just the hybrid wave
        // ---- Blend: one blend for every part, moved by time, velocity, the keyboard or the XY pad
        { "Voice Becomes Brass", 3, 4, { { "time_amt", 1 }, { "time_len", 2500 }, { "time_curve", 0.3f } } },               // each note starts as the voice and ends as brass
        { "Touch Pluck to Bow",  0, 1, { { "vel_amt", 1 }, { "loop_mode", 2 } } },                                           // soft notes pluck, hard notes bow
        { "Flute Low Brass High", 2, 4, { { "key_amt", 1 }, { "key_lo", 48 }, { "key_hi", 84 } } },                         // flute in the bass, brass on top
        { "Organ Breathes Voice", 5, 3, { { "blend", 0.2f }, { "time_amt", 0.6f }, { "time_len", 4000 }, { "mod_atk", 0 } } },
        { "Timbre Here, Motion There", 4, 3, { { "xy_x", 0.0f }, { "xy_y", 1.0f }, { "time_amt", 0.5f }, { "mod_pitch", 0 }, { "mod_amp", 0 } } },
        { "Fade Back to A",      1, 2, { { "blend", 1 }, { "time_amt", -1 }, { "time_len", 3000 }, { "time_curve", -0.4f } } },
    };
}

} // namespace skweepy::hyb
