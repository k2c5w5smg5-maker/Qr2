// Bittern: the engines. An engine is a named starting point for the three synths under the hood: choosing one resets them and
// sets what that sound needs. The twelve envelopes then shape it; ADVANCED shows (and changes) everything an engine set.
#pragma once

#include <string>
#include <utility>
#include <vector>

#include "BassParameters.h"

namespace skweepy::bass
{

struct EngineRecipe
{
    std::string name;
    std::vector<std::pair<juce::String, float>> values;      // parameter id -> real value, on top of the synths' defaults
};

namespace recipes
{
    inline int tableIndex (const char* name)
    {
        const auto n = wt::Library::names();
        for (size_t i = 0; i < n.size(); ++i) if (n[i] == name) return (int) i;
        return 0;
    }

    class RB
    {
    public:
        // every engine: one synth on, a held-open amp (the envelopes do the shaping), a filter that hardly moves on its own
        RB (const char* n, int kind)
        {
            r.name = n;  main = kind;
            for (int j = 0; j < numEngines; ++j)
                s (j, "on", j == kind ? 1.0f : 0.0f).s (j, "aa", 2.0f).s (j, "ad", 400.0f).s (j, "as", 1.0f).s (j, "ar", 90.0f).s (j, "fenv", 0.08f);
        }
        RB& s (int k, const char* id, float v)       { r.values.push_back ({ bid (k, id), v });  return *this; }
        RB& m (const char* id, float v)              { return s (main, id, v); }
        RB& filt (int type, float cut, float res, float env = 0.08f, float dec = 320.0f, float sus = 0.25f)
        {
            return m ("ftype", (float) type).m ("cut", cut).m ("res", res).m ("fenv", env).m ("fd", dec).m ("fs", sus);
        }
        RB& amp (float att, float dec, float sus, float rel)   { return m ("aa", att).m ("ad", dec).m ("as", sus).m ("ar", rel); }
        RB& dist (int type, float drive, float mix, float tone = 7000.0f) { return m ("don", 1).m ("dtype", (float) type).m ("ddrive", drive).m ("dmix", mix).m ("dtone", tone); }
        RB& table (const char* name)                 { return s (wavetable, "table", (float) tableIndex (name)); }
        EngineRecipe done()                          { return r; }
    private:
        EngineRecipe r;  int main = 0;
    };

    // filter types: 0 Ladder LP 24, 1 Ladder LP 12, 2 LP 24, 3 LP 12, 4 HP 24, 5 HP 12, 6 BP 12, 7 BP 24, 8 Notch, 9 Comb +, 10 Comb -, 11 Vowel
    inline const std::vector<EngineRecipe>& all()
    {
        static const std::vector<EngineRecipe> v = []
        {
            constexpr int A = analog, W = wavetable, F = fm;
            std::vector<EngineRecipe> r;
            r.push_back (RB ("Sub Sine", A).m ("shape", 0.0f).m ("mix2", 0.0f).m ("sub", 0.5f).m ("level", 0.7f).filt (2, 900.0f, 0.1f, 0.0f).m ("drive", 0.15f).done());
            r.push_back (RB ("Round Saw", A).m ("shape", 0.55f).m ("mix2", 0.0f).m ("sub", 0.55f).m ("level", 0.95f).filt (0, 900.0f, 0.2f, 0.12f).m ("drive", 0.3f).done());
            r.push_back (RB ("Square Hollow", A).m ("shape", 1.0f).m ("pw", 0.5f).m ("mix2", 0.0f).m ("sub", 0.45f).m ("subwave", 1).m ("level", 0.6f).filt (0, 800.0f, 0.25f).done());
            r.push_back (RB ("Reese", A).m ("shape", 0.66f).m ("w2", 0).m ("mix2", 0.6f).m ("det2", 24.0f).m ("sub", 0.5f).filt (0, 2600.0f, 0.15f, 0.05f).m ("drive", 0.5f).done());
            r.push_back (RB ("Acid", A).m ("shape", 0.8f).m ("mix2", 0.0f).m ("sub", 0.2f).filt (0, 320.0f, 0.78f, 0.55f, 180.0f, 0.1f).dist (0, 0.35f, 0.6f).done());
            r.push_back (RB ("Growl", W).table ("Bass Growl").m ("pos", 0.25f).m ("posenv", 0.0f).m ("voices", 2).m ("detune", 0.3f).m ("sub", 0.6f).m ("level", 0.22f)
                             .filt (0, 5200.0f, 0.3f, 0.05f).m ("drive", 0.45f).dist (0, 0.55f, 0.7f, 9000.0f).done());
            r.push_back (RB ("Talker", W).table ("Vowels").m ("pos", 0.3f).m ("posenv", 0.0f).m ("sub", 0.6f).m ("level", 0.42f).filt (0, 5000.0f, 0.25f, 0.0f).m ("drive", 0.4f).dist (0, 0.4f, 0.5f, 9000.0f).done());
            r.push_back (RB ("FM Thump", F).m ("algo", 0).m ("r1", 1.0f).m ("r2", 2.0f).m ("i1", 0.5f).m ("i2", 0.2f).m ("ienv", 0.8f).m ("id", 180.0f).m ("is", 0.15f)
                             .m ("sub", 0.5f).m ("level", 0.95f).filt (0, 3000.0f, 0.2f, 0.1f).done());
            r.push_back (RB ("FM Metal", F).m ("algo", 1).m ("r1", 3.5f).m ("r2", 7.0f).m ("i1", 0.45f).m ("i2", 0.3f).m ("fb", 0.25f).m ("ienv", 0.4f)
                             .m ("sub", 0.5f).filt (0, 9000.0f, 0.2f, 0.05f).done());
            r.push_back (RB ("Glass Table", W).table ("Glass").m ("pos", 0.2f).m ("posenv", 0.2f).m ("sub", 0.5f).filt (3, 2500.0f, 0.2f).done());
            r.push_back (RB ("Vowel", A).m ("shape", 0.66f).m ("mix2", 0.0f).m ("sub", 0.8f).m ("level", 1.0f).filt (11, 800.0f, 0.45f, 0.2f).m ("drive", 0.6f).done());
            r.push_back (RB ("Fold", W).table ("Wavefold").m ("pos", 0.15f).m ("posenv", 0.0f).m ("sub", 0.55f).m ("level", 0.7f).filt (0, 4200.0f, 0.2f).dist (2, 0.4f, 0.6f, 9000.0f).done());
            r.push_back (RB ("Digital Grit", W).table ("Digital FM").m ("pos", 0.2f).m ("posenv", 0.0f).m ("sub", 0.5f).filt (2, 6000.0f, 0.2f).dist (3, 0.35f, 0.5f, 10000.0f).done());
            r.push_back (RB ("Organ Sub", W).table ("Drawbar Organ").m ("pos", 0.2f).m ("posenv", 0.0f).m ("sub", 0.6f).filt (3, 3000.0f, 0.1f, 0.0f).done());
            r.push_back (RB ("Pluck", W).table ("Hard Sync").m ("pos", 0.1f).m ("sweep", 0.7f).m ("posenv", 0.0f).m ("sub", 0.5f).m ("level", 1.0f)
                             .filt (3, 1800.0f, 0.2f, 0.4f, 200.0f, 0.0f).amp (1.0f, 450.0f, 0.55f, 120.0f).done());
            r.push_back (RB ("808", A).m ("shape", 0.0f).m ("mix2", 0.0f).m ("sub", 0.0f).m ("level", 0.7f).filt (0, 1200.0f, 0.1f, 0.25f, 150.0f, 0.0f).m ("drive", 0.5f)
                             .amp (1.0f, 2500.0f, 0.25f, 300.0f).dist (0, 0.25f, 0.5f).done());
            r.push_back (RB ("Donk", F).m ("algo", 0).m ("r1", 2.0f).m ("r2", 3.0f).m ("i1", 0.7f).m ("i2", 0.2f).m ("ienv", 1.0f).m ("id", 90.0f).m ("is", 0.0f)
                             .m ("sub", 0.45f).m ("level", 1.0f).filt (0, 5000.0f, 0.15f, 0.0f).amp (1.0f, 350.0f, 0.5f, 100.0f).done());
            r.push_back (RB ("Wobble Core", A).m ("shape", 1.0f).m ("pw", 0.35f).m ("mix2", 0.4f).m ("det2", 10.0f).m ("sub", 0.6f).filt (0, 3200.0f, 0.4f, 0.05f).m ("drive", 0.5f).done());
            r.push_back (RB ("Stack", A).s (W, "on", 1).s (F, "on", 1).m ("shape", 0.66f).m ("mix2", 0.0f).m ("sub", 0.5f).m ("level", 0.6f).filt (0, 2600.0f, 0.2f)
                             .s (W, "table", (float) tableIndex ("Bass Growl")).s (W, "level", 0.55f).s (W, "sub", 0.0f).s (W, "pos", 0.4f).s (W, "posenv", 0.0f).s (W, "cut", 4200.0f)
                             .s (F, "algo", 3).s (F, "level", 0.45f).s (F, "sub", 0.0f).s (F, "i1", 0.4f).s (F, "fb", 0.2f).s (F, "ienv", 0.0f).done());
            r.push_back (RB ("Noise Bass", A).m ("shape", 0.2f).m ("mix2", 0.0f).m ("noise", 0.8f).m ("sub", 0.7f).m ("level", 1.0f).filt (0, 700.0f, 0.55f, 0.2f).m ("key", 0.6f).done());
            // ---- added with the 300 presets (new engines are only ever appended) ----
            r.push_back (RB ("Pulse Table", W).table ("Pulse Width").m ("pos", 0.35f).m ("posenv", 0.0f).m ("sub", 0.55f).m ("level", 0.7f).filt (0, 3800.0f, 0.2f).m ("drive", 0.35f).done());
            r.push_back (RB ("Harmonic", W).table ("Harmonic Sweep").m ("pos", 0.45f).m ("posenv", 0.0f).m ("sub", 0.55f).m ("level", 0.7f).filt (0, 4500.0f, 0.2f).done());
            r.push_back (RB ("Tilt", W).table ("Spectral Tilt").m ("pos", 0.5f).m ("posenv", 0.0f).m ("sub", 0.55f).m ("level", 0.7f).filt (2, 3500.0f, 0.15f).m ("drive", 0.3f).done());
            r.push_back (RB ("Choir", W).table ("Choir").m ("pos", 0.4f).m ("posenv", 0.0f).m ("voices", 3).m ("detune", 0.25f).m ("sub", 0.6f).m ("level", 0.7f).filt (3, 4000.0f, 0.15f).done());
            r.push_back (RB ("Odd Even", W).table ("Odd to Even").m ("pos", 0.3f).m ("posenv", 0.0f).m ("sub", 0.55f).m ("level", 0.7f).filt (0, 3600.0f, 0.25f).done());
            r.push_back (RB ("Phase Grit", W).table ("Random Phase").m ("pos", 0.5f).m ("posenv", 0.0f).m ("voices", 2).m ("detune", 0.35f).m ("sub", 0.55f).m ("level", 0.5f)
                             .filt (0, 5000.0f, 0.25f).dist (0, 0.5f, 0.6f, 9000.0f).done());
            r.push_back (RB ("Resonant", W).table ("Resonant Sweep").m ("pos", 0.4f).m ("posenv", 0.0f).m ("sub", 0.55f).m ("level", 0.7f).filt (0, 6000.0f, 0.2f).done());
            r.push_back (RB ("Stairs", W).table ("Stairs").m ("pos", 0.3f).m ("posenv", 0.0f).m ("sub", 0.55f).m ("level", 0.7f).filt (2, 6000.0f, 0.2f).dist (3, 0.3f, 0.5f, 10000.0f).done());
            r.push_back (RB ("FM Growl", F).m ("algo", 3).m ("r1", 1.0f).m ("i1", 0.55f).m ("i2", 0.0f).m ("fb", 0.45f).m ("ienv", 0.0f).m ("sub", 0.55f).m ("level", 0.6f)
                             .filt (0, 4800.0f, 0.25f).dist (0, 0.45f, 0.6f, 9000.0f).done());
            r.push_back (RB ("FM Bell", F).m ("algo", 2).m ("r1", 3.5f).m ("r2", 7.0f).m ("i1", 0.35f).m ("i2", 0.2f).m ("ienv", 0.7f).m ("id", 400.0f).m ("is", 0.15f)
                             .m ("sub", 0.6f).m ("level", 0.8f).filt (3, 6000.0f, 0.1f).done());
            r.push_back (RB ("Pulse Wide", A).m ("shape", 1.0f).m ("pw", 0.18f).m ("mix2", 0.0f).m ("sub", 0.55f).m ("level", 0.7f).filt (0, 1600.0f, 0.25f).m ("drive", 0.35f).done());
            r.push_back (RB ("Saw Stack", A).m ("shape", 0.66f).m ("w2", 0).m ("mix2", 0.7f).m ("semi2", 12).m ("det2", 8.0f).m ("sub", 0.5f).m ("level", 0.7f)
                             .filt (0, 2400.0f, 0.2f).m ("drive", 0.45f).done());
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
