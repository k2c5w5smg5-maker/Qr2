// Bittern: the engines. An engine is a named starting point for the synth under the hood: choosing one resets it and sets
// what that sound needs. The twelve envelopes then shape it; ADVANCED shows (and changes) everything an engine set.
// (Bittern is wavetable only. The engines that were an analog or an FM sound are the nearest thing on a wavetable:
// the analog shapes are the Basic Shapes and Pulse Width tables, the FM ones the Digital FM, Glass and Bass Growl tables.)
#pragma once

#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

#include "BassParameters.h"

namespace skweepy::bass
{

struct EngineRecipe
{
    std::string name;
    std::vector<std::pair<juce::String, float>> values;      // parameter id -> real value, on top of the synth's defaults
};

namespace recipes
{
    inline int tableIndex (const char* name)
    {
        const auto n = wt::Library::names();
        for (size_t i = 0; i < n.size(); ++i) if (n[i] == name) return (int) i;
        jassertfalse;
        return 0;
    }

    // an engine: its wavetable, and what else differs from the synth's defaults (the names are the synth's, without "wt_").
    // Most hold the amp open (the envelopes do the shaping) and leave the filter hardly moving on its own.
    inline EngineRecipe R (const char* name, const char* table, std::initializer_list<std::pair<const char*, float>> values)
    {
        EngineRecipe r;  r.name = name;
        r.values.push_back ({ bid (wavetable, "table"), (float) tableIndex (table) });
        for (const auto& [id, v] : values) r.values.push_back ({ bid (wavetable, id), v });
        return r;
    }

    // filter types: 0 Ladder LP 24, 1 Ladder LP 12, 2 LP 24, 3 LP 12, 4 HP 24, 5 HP 12, 6 BP 12, 7 BP 24, 8 Notch, 9 Comb +, 10 Comb -, 11 Vowel
    // distortion types: 0 Tube, 1 Hard Clip, 2 Fold, 3 Bit Crush
    inline const std::vector<EngineRecipe>& all()
    {
        static const std::vector<EngineRecipe> v = []
        {
            std::vector<EngineRecipe> r;
            r.push_back (R ("Sub Sine", "Basic Shapes", { { "ftype", 2 }, { "cut", 723.0f }, { "res", 0.1f }, { "fenv", 0.0f }, { "ar", 90.0f }, { "level", 0.776f }, { "sub", 0.283f }, { "drive", 0.240f }, { "pos", 0.0f }, { "voices", 1 } }));
            r.push_back (R ("Round Saw", "Basic Shapes", { { "cut", 877.1f }, { "res", 0.2f }, { "fenv", 0.12f }, { "ar", 90.0f }, { "level", 0.861f }, { "sub", 0.571f }, { "drive", 0.228f }, { "pos", 0.559f }, { "voices", 1 } }));
            r.push_back (R ("Square Hollow", "Basic Shapes", { { "cut", 632.6f }, { "fenv", 0.08f }, { "ar", 90.0f }, { "level", 0.977f }, { "sub", 0.367f }, { "drive", 0.516f }, { "pos", 1.0f }, { "voices", 1 } }));
            r.push_back (R ("Reese", "Basic Shapes", { { "cut", 2541.7f }, { "res", 0.15f }, { "fenv", 0.05f }, { "ar", 90.0f }, { "level", 0.862f }, { "sub", 0.419f }, { "drive", 0.393f }, { "detune", 0.3f }, { "pos", 0.669f } }));
            r.push_back (R ("Acid", "Basic Shapes", { { "cut", 356.5f }, { "res", 0.78f }, { "fenv", 0.55f }, { "fd", 180.0f }, { "fs", 0.1f }, { "ar", 90.0f }, { "don", 1 }, { "dmix", 0.6f }, { "level", 0.534f }, { "sub", 0.529f }, { "drive", 0.103f }, { "pos", 0.667f }, { "voices", 1 } }));
            r.push_back (R ("Growl", "Bass Growl", { { "cut", 5200.0f }, { "res", 0.3f }, { "fenv", 0.05f }, { "ar", 90.0f }, { "don", 1 }, { "ddrive", 0.55f }, { "dtone", 9000.0f }, { "dmix", 0.7f }, { "level", 0.22f }, { "sub", 0.6f }, { "drive", 0.45f }, { "pos", 0.25f }, { "detune", 0.3f } }));
            r.push_back (R ("Talker", "Vowels", { { "cut", 5000.0f }, { "fenv", 0.0f }, { "ar", 90.0f }, { "don", 1 }, { "ddrive", 0.4f }, { "dtone", 9000.0f }, { "dmix", 0.5f }, { "level", 0.42f }, { "sub", 0.6f }, { "drive", 0.4f }, { "pos", 0.3f }, { "voices", 1 } }));
            r.push_back (R ("FM Thump", "Digital FM", { { "cut", 774.2f }, { "res", 0.2f }, { "fenv", 0.1f }, { "ar", 90.0f }, { "level", 0.795f }, { "sub", 1.000f }, { "drive", 0.390f }, { "pos", 0.229f }, { "posenv", -0.048f }, { "posatt", 1.0f }, { "posdec", 180.0f }, { "voices", 1 } }));
            r.push_back (R ("FM Metal", "Glass", { { "cut", 2319.2f }, { "res", 0.2f }, { "fenv", 0.05f }, { "ar", 90.0f }, { "level", 1.000f }, { "sub", 0.574f }, { "drive", 0.375f }, { "pos", 0.628f }, { "posenv", 0.070f }, { "posatt", 1.0f }, { "posdec", 250.0f }, { "voices", 1 } }));
            r.push_back (R ("Glass Table", "Glass", { { "ftype", 3 }, { "cut", 2500.0f }, { "res", 0.2f }, { "fenv", 0.08f }, { "ar", 90.0f }, { "sub", 0.5f }, { "drive", 0.15f }, { "pos", 0.2f }, { "posenv", 0.2f }, { "level", 0.8f }, { "voices", 1 } }));
            r.push_back (R ("Vowel", "Basic Shapes", { { "ftype", 11 }, { "cut", 799.7f }, { "res", 0.45f }, { "fenv", 0.2f }, { "ar", 90.0f }, { "level", 1.000f }, { "sub", 0.562f }, { "drive", 0.663f }, { "voices", 1 }, { "pos", 0.669f } }));
            r.push_back (R ("Fold", "Wavefold", { { "cut", 4200.0f }, { "res", 0.2f }, { "fenv", 0.08f }, { "ar", 90.0f }, { "don", 1 }, { "dtype", 2 }, { "ddrive", 0.4f }, { "dtone", 9000.0f }, { "dmix", 0.6f }, { "level", 0.7f }, { "sub", 0.55f }, { "drive", 0.15f }, { "pos", 0.15f }, { "voices", 1 } }));
            r.push_back (R ("Digital Grit", "Digital FM", { { "ftype", 2 }, { "cut", 6000.0f }, { "res", 0.2f }, { "fenv", 0.08f }, { "ar", 90.0f }, { "don", 1 }, { "dtype", 3 }, { "dtone", 10000.0f }, { "dmix", 0.5f }, { "sub", 0.5f }, { "drive", 0.15f }, { "pos", 0.2f }, { "level", 0.8f }, { "voices", 1 } }));
            r.push_back (R ("Organ Sub", "Drawbar Organ", { { "ftype", 3 }, { "cut", 3000.0f }, { "res", 0.1f }, { "fenv", 0.0f }, { "ar", 90.0f }, { "sub", 0.6f }, { "drive", 0.15f }, { "pos", 0.2f }, { "level", 0.8f }, { "voices", 1 } }));
            r.push_back (R ("Pluck", "Hard Sync", { { "sweep", 0.7f }, { "ftype", 3 }, { "cut", 1800.0f }, { "res", 0.2f }, { "fenv", 0.4f }, { "fd", 200.0f }, { "fs", 0.0f }, { "aa", 1.0f }, { "ad", 450.0f }, { "as", 0.55f }, { "ar", 120.0f }, { "level", 1.0f }, { "sub", 0.5f }, { "drive", 0.15f }, { "pos", 0.1f }, { "voices", 1 } }));
            r.push_back (R ("808", "Basic Shapes", { { "cut", 662.0f }, { "res", 0.1f }, { "fenv", 0.25f }, { "fd", 150.0f }, { "fs", 0.0f }, { "aa", 1.0f }, { "ad", 2500.0f }, { "as", 0.25f }, { "ar", 300.0f }, { "don", 1 }, { "ddrive", 0.25f }, { "dmix", 0.5f }, { "level", 0.800f }, { "sub", 0.0f }, { "drive", 0.627f }, { "pos", 0.0f }, { "voices", 1 } }));
            r.push_back (R ("Donk", "Digital FM", { { "cut", 2980.0f }, { "res", 0.15f }, { "fenv", 0.0f }, { "aa", 1.0f }, { "ad", 350.0f }, { "as", 0.5f }, { "ar", 100.0f }, { "sub", 0.262f }, { "drive", 0.322f }, { "pos", 0.0f }, { "posenv", 1.000f }, { "posatt", 1.0f }, { "posdec", 90.0f }, { "level", 1.000f }, { "voices", 1 } }));
            r.push_back (R ("Wobble Core", "Pulse Width", { { "cut", 3054.5f }, { "res", 0.4f }, { "fenv", 0.05f }, { "ar", 90.0f }, { "level", 1.000f }, { "sub", 0.324f }, { "drive", 0.627f }, { "pos", 0.323f }, { "detune", 0.125f } }));
            r.push_back (R ("Stack", "Bass Growl", { { "cut", 3360.0f }, { "fenv", 0.08f }, { "ar", 90.0f }, { "level", 0.750f }, { "sub", 0.298f }, { "drive", 0.450f }, { "pos", 0.424f }, { "detune", 0.2f } }));
            r.push_back (R ("Noise Bass", "Random Phase", { { "cut", 560.0f }, { "res", 0.55f }, { "fenv", 0.2f }, { "key", 0.6f }, { "ar", 90.0f }, { "level", 0.583f }, { "sub", 0.871f }, { "drive", 0.402f }, { "pos", 0.571f }, { "detune", 0.5f } }));
            // ---- added with the 300 presets (new engines are only ever appended) ----
            r.push_back (R ("Pulse Table", "Pulse Width", { { "cut", 3800.0f }, { "res", 0.2f }, { "fenv", 0.08f }, { "ar", 90.0f }, { "level", 0.7f }, { "sub", 0.55f }, { "pos", 0.35f }, { "voices", 1 } }));
            r.push_back (R ("Harmonic", "Harmonic Sweep", { { "cut", 4500.0f }, { "res", 0.2f }, { "fenv", 0.08f }, { "ar", 90.0f }, { "level", 0.7f }, { "sub", 0.55f }, { "drive", 0.15f }, { "pos", 0.45f }, { "voices", 1 } }));
            r.push_back (R ("Tilt", "Spectral Tilt", { { "ftype", 2 }, { "cut", 3500.0f }, { "res", 0.15f }, { "fenv", 0.08f }, { "ar", 90.0f }, { "level", 0.7f }, { "sub", 0.55f }, { "drive", 0.3f }, { "pos", 0.5f }, { "voices", 1 } }));
            r.push_back (R ("Choir", "Choir", { { "ftype", 3 }, { "cut", 4000.0f }, { "res", 0.15f }, { "fenv", 0.08f }, { "ar", 90.0f }, { "level", 0.7f }, { "sub", 0.6f }, { "drive", 0.15f }, { "pos", 0.4f }, { "voices", 3 }, { "detune", 0.25f } }));
            r.push_back (R ("Odd Even", "Odd to Even", { { "cut", 3600.0f }, { "fenv", 0.08f }, { "ar", 90.0f }, { "level", 0.7f }, { "sub", 0.55f }, { "drive", 0.15f }, { "pos", 0.3f }, { "voices", 1 } }));
            r.push_back (R ("Phase Grit", "Random Phase", { { "cut", 5000.0f }, { "fenv", 0.08f }, { "ar", 90.0f }, { "don", 1 }, { "ddrive", 0.5f }, { "dtone", 9000.0f }, { "dmix", 0.6f }, { "level", 0.5f }, { "sub", 0.55f }, { "drive", 0.15f }, { "pos", 0.5f }, { "detune", 0.35f } }));
            r.push_back (R ("Resonant", "Resonant Sweep", { { "cut", 6000.0f }, { "res", 0.2f }, { "fenv", 0.08f }, { "ar", 90.0f }, { "level", 0.7f }, { "sub", 0.55f }, { "drive", 0.15f }, { "pos", 0.4f }, { "voices", 1 } }));
            r.push_back (R ("Stairs", "Stairs", { { "ftype", 2 }, { "cut", 6000.0f }, { "res", 0.2f }, { "fenv", 0.08f }, { "ar", 90.0f }, { "don", 1 }, { "dtype", 3 }, { "ddrive", 0.3f }, { "dtone", 10000.0f }, { "dmix", 0.5f }, { "level", 0.7f }, { "sub", 0.55f }, { "drive", 0.15f }, { "pos", 0.3f }, { "voices", 1 } }));
            r.push_back (R ("FM Growl", "Bass Growl", { { "cut", 3007.4f }, { "fenv", 0.08f }, { "ar", 90.0f }, { "don", 1 }, { "ddrive", 0.45f }, { "dtone", 9000.0f }, { "dmix", 0.6f }, { "level", 0.72f }, { "sub", 0.284f }, { "drive", 0.390f }, { "pos", 0.130f }, { "posatt", 1.0f }, { "posdec", 250.0f }, { "voices", 1 }, { "posenv", -0.130f } }));
            r.push_back (R ("FM Bell", "Glass", { { "ftype", 3 }, { "cut", 1500.0f }, { "res", 0.1f }, { "fenv", 0.08f }, { "ar", 90.0f }, { "level", 0.721f }, { "sub", 0.758f }, { "drive", 0.390f }, { "pos", 0.213f }, { "posenv", -0.211f }, { "posatt", 1.0f }, { "posdec", 400.0f }, { "voices", 1 } }));
            r.push_back (R ("Pulse Wide", "Pulse Width", { { "cut", 1603.2f }, { "fenv", 0.08f }, { "ar", 90.0f }, { "level", 0.846f }, { "sub", 0.163f }, { "drive", 0.516f }, { "pos", 0.669f }, { "voices", 1 } }));
            r.push_back (R ("Saw Stack", "Basic Shapes", { { "cut", 2436.3f }, { "res", 0.2f }, { "fenv", 0.08f }, { "ar", 90.0f }, { "level", 0.900f }, { "sub", 0.318f }, { "drive", 0.371f }, { "detune", 0.1f }, { "pos", 0.667f } }));
            return r;
        }();
        return v;
    }
} // namespace recipes

inline int numEngineRecipes()                                { return (int) recipes::all().size(); }
// the menu: "Custom" (whatever is set under the hood) and then the engines
inline std::vector<std::string> engineRecipeNames()
{
    std::vector<std::string> n { "Custom" };
    for (const auto& r : recipes::all()) n.push_back (r.name);
    return n;
}

} // namespace skweepy::bass
