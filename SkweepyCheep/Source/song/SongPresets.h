// Songbird: factory setups. Each lists only what differs from Init.
#pragma once

#include <juce_core/juce_core.h>

#include <utility>
#include <vector>

namespace skweepy::song
{

struct SongPreset { juce::String name, category; std::vector<std::pair<juce::String, float>> values; };

namespace presets
{
    // scale indices (see scaleInfo)
    enum { chromatic, major, minor, harmonic, melodic, dorian, phrygian, lydian, mixolydian, locrian, majPent, minPent, blues, bebop, whole };
    // chord indices (see chordInfo)
    enum { off, triads, sevenths, add9, power, octaves, majorChord, minorChord, sus2, sus4, maj7, min7, dom7, min9 };
    // root
    enum { C, Cs, D, Ds, E, F, Fs, G, Gs, A, As, B };

    inline std::vector<SongPreset> factory()
    {
        using V = std::vector<std::pair<juce::String, float>>;
        return {
            // ---- singing / humming to a synth ----
            { "Sing to Synth", "Pitch", V { { "scale", (float) minor }, { "root", (float) A }, { "bend_on", 1 }, { "sound", 2 } } },
            { "Hum a Bassline", "Pitch", V { { "scale", (float) minPent }, { "root", (float) E }, { "octave", -1 }, { "legato", 1 }, { "low_note", 33 }, { "high_note", 64 },
                                             { "sound", 6 }, { "stickiness", 45 } } },
            { "Whistle Lead", "Pitch", V { { "scale", (float) major }, { "octave", -1 }, { "low_note", 60 }, { "high_note", 100 }, { "bend_on", 1 }, { "sound", 3 } } },
            { "Chromatic Free", "Pitch", V { { "scale", (float) chromatic }, { "stickiness", 15 }, { "bend_on", 1 }, { "bend_amount", 1.0f } } },
            { "Strict and Steady", "Pitch", V { { "scale", (float) major }, { "stickiness", 70 }, { "tracking", 0.85f }, { "note_on_ms", 30 }, { "accents", 0 } } },
            { "Blues Shouter", "Pitch", V { { "scale", (float) blues }, { "root", (float) E }, { "bend_on", 1 }, { "bend_range", 2 }, { "sound", 2 } } },
            // ---- sax and other horns (the breath controller drives the other Skweepy synths) ----
            { "Sax to Synth", "Horn", V { { "scale", (float) chromatic }, { "low_note", 44 }, { "high_note", 92 }, { "bend_on", 1 }, { "bend_amount", 0.8f },
                                          { "stickiness", 35 }, { "tracking", 0.6f }, { "sound", 2 }, { "cc3_on", 1 } } },
            { "Sax Jazz 7ths", "Horn", V { { "scale", (float) dorian }, { "root", (float) D }, { "chord", (float) sevenths }, { "voicing", 2 }, { "low_note", 44 },
                                           { "high_note", 92 }, { "sound", 5 } } },
            { "Sax Bebop", "Horn", V { { "scale", (float) bebop }, { "root", (float) F }, { "low_note", 44 }, { "high_note", 92 }, { "note_on_ms", 8 }, { "sound", 3 } } },
            { "Horn Breath Only", "Horn", V { { "scale", (float) chromatic }, { "sound", 0 }, { "low_note", 40 }, { "high_note", 96 }, { "cc2_on", 1 }, { "cc3_on", 1 },
                                              { "cc4_on", 1 } } },
            // ---- chords ----
            { "Chord Singer", "Chords", V { { "scale", (float) major }, { "chord", (float) triads }, { "voicing", 0 }, { "sound", 5 } } },
            { "Neo Soul 7ths", "Chords", V { { "scale", (float) minor }, { "root", (float) F }, { "chord", (float) sevenths }, { "voicing", 2 }, { "chord_bass", 1 }, { "sound", 5 } } },
            { "Lush Add 9", "Chords", V { { "scale", (float) major }, { "root", (float) D }, { "chord", (float) add9 }, { "voicing", 3 }, { "sound", 5 } } },
            { "Power Riff", "Chords", V { { "scale", (float) minPent }, { "root", (float) E }, { "chord", (float) power }, { "octave", -1 }, { "sound", 3 } } },
            { "Minor 9 Pads", "Chords", V { { "scale", (float) chromatic }, { "chord", (float) min9 }, { "voicing", 0 }, { "sound", 5 }, { "legato", 1 } } },
            { "Octave Lead", "Chords", V { { "scale", (float) minor }, { "chord", (float) octaves }, { "voicing", 1 }, { "sound", 2 } } },
            // ---- beatbox ----
            { "Beatbox Kit", "Triggers", V { { "mode", 1 }, { "sound", 0 } } },
            { "Beatbox Fast", "Triggers", V { { "mode", 1 }, { "sound", 0 }, { "trig_speed", 0 }, { "trig_sens", 0.65f } } },
            { "Beatbox Careful", "Triggers", V { { "mode", 1 }, { "sound", 0 }, { "trig_speed", 2 }, { "trig_sens", 0.35f } } },
            { "Beatbox + Bass Hum", "Triggers", V { { "mode", 2 }, { "scale", (float) minor }, { "octave", -1 }, { "low_note", 36 }, { "high_note", 64 }, { "sound", 6 } } },
            { "Beatbox + Melody", "Triggers", V { { "mode", 2 }, { "scale", (float) majPent }, { "sound", 3 } } },
        };
    }
}

} // namespace skweepy::song
