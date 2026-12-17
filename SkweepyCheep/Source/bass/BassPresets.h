// Bittern: the factory presets. Each sets only what differs from the defaults (a preset first resets every parameter).
#pragma once

#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

#include "BassEngines.h"

namespace skweepy::bass
{

struct BassPreset
{
    std::string name;
    std::vector<std::pair<juce::String, float>> values;      // parameter id -> real value (menus: item index)
    std::string tag = "Classic";                             // the group it is listed under
    std::array<int, numEnvs> shapes = [] { std::array<int, numEnvs> a;  a.fill (-1);  return a; }();   // each envelope's library shape; -1: its usual one
};

namespace presets
{
    // the table indexes in Kiwibird's library, by name
    inline int table (const char* name)
    {
        const auto n = wt::Library::names();
        for (size_t i = 0; i < n.size(); ++i) if (n[i] == name) return (int) i;
        return 0;
    }

    class PB
    {
    public:
        // a classic preset: the synth set by hand. Its wavetable, and what differs from the defaults (full parameter names)
        PB (const char* n, const char* tableName, std::initializer_list<std::pair<const char*, float>> values)
        {
            p.name = n;
            g ("wt_table", (float) table (tableName));
            for (const auto& [id, v] : values) g (id, v);
        }
        // a performance preset: an engine under the hood, shaped by the envelopes
        PB (const char* n, const char* engineName, const char* tag)
        {
            p.name = n;  p.tag = tag;
            const auto& all = recipes::all();
            bool found = false;
            for (size_t i = 0; i < all.size(); ++i)
                if (all[i].name == engineName)
                {
                    g ("wob_filter", 0.0f).g ("wob_morph", 0.0f).g ("wob_grit", 0.0f).g ("core_engine", (float) (i + 1));
                    for (const auto& v : all[i].values) p.values.push_back (v);
                    found = true;
                }
            jassert (found);  juce::ignoreUnused (found);
        }
        // one envelope: how much, which library shape, how fast (times per bar; the pitch envelopes: milliseconds), and whether it loops
        PB& env (int e, float amount, int shape = -1, float speed = -1.0f, bool loop = false, float loopStart = 0.0f, float loopEnd = 1.0f)
        {
            g (envId (e, "amt"), amount);
            if (shape >= 0) p.shapes[(size_t) e] = shape;
            if (speed > 0.0f) g (envSpeedId (e), speed);
            if (loop) g (envId (e, "loop"), 1.0f).g (envId (e, "ls"), loopStart).g (envId (e, "le"), loopEnd);
            return *this;
        }
        PB& fade (int e, float attackMs, float releaseMs) { return g (envId (e, "att"), attackMs).g (envId (e, "rel"), releaseMs); }
        BassPreset done()              { return p; }
        PB& g (const juce::String& id, float v)        { p.values.push_back ({ id, v });  return *this; }
        PB& w (const char* id, float v)                { return g (bid (wavetable, id), v); }      // one of the synth's own settings, on top of its engine
    private:
        BassPreset p;
    };

    inline void bank (std::vector<BassPreset>& v);              // the other 248 (BassPresetBank.h)

    // filter types: 0 Ladder LP 24, 1 Ladder LP 12, 2 LP 24, 3 LP 12, 4 HP 24, 5 HP 12, 6 BP 12, 7 BP 24, 8 Notch, 9 Comb +, 10 Comb -, 11 Vowel
    // LFO sync: 0 free, 1 2 bars, 2 1 bar, 3 1/2, 4 1/4, 5 1/4 T, 6 1/8 ., 7 1/8, 8 1/8 T, 9 1/16 ., 10 1/16, 11 1/16 T, 12 1/32
    // wobble rate: 0 1/1, 1 1/2, 2 1/4, 3 1/4 T, 4 1/8, 5 1/8 T, 6 1/16, 7 1/16 T, 8 1/32
    inline std::vector<BassPreset> factory()
    {
        std::vector<BassPreset> v;
        // ---- the classic presets: the synth set by hand, the first eight with the wobble. Those named for an analog or an FM
        //      sound were made on the two synths Bittern no longer has, and are now their nearest wavetable (BassLegacy.h)
        v.push_back (PB ("Big Wobble", "Basic Shapes", { { "wt_level", 0.584f }, { "wt_drive", 0.2165f } }).done());
        v.push_back (PB ("Talking Wobble", "Vowels", { { "wt_cut", 1800.0f }, { "wt_res", 0.3f }, { "wt_fenv", 0.1f }, { "wt_sub", 0.6f }, { "wt_drive", 0.15f }, { "wt_pos", 0.5f }, { "wob_rate", 4.0f }, { "wob_filter", 0.35f }, { "wob_morph", 0.9f }, { "wob_grit", 0.15f }, { "wt_level", 0.8f }, { "wt_voices", 1 } }).done());
        v.push_back (PB ("Growl Chew", "Bass Growl", { { "wt_cut", 1500.0f }, { "wt_res", 0.35f }, { "wt_fenv", 0.1f }, { "wt_sub", 0.6f }, { "wt_drive", 0.15f }, { "wt_pos", 0.5f }, { "wt_detune", 0.3f }, { "wob_rate", 6.0f }, { "wob_filter", 0.7f }, { "wob_morph", 0.7f }, { "wob_grit", 0.45f }, { "wt_level", 0.8f } }).done());
        v.push_back (PB ("FM Yoi", "Bass Growl", { { "wt_cut", 2200.0f }, { "wt_res", 0.3f }, { "wt_fenv", 0.0f }, { "wt_level", 0.64f }, { "wt_sub", 0.6f }, { "wt_drive", 0.09f }, { "wt_pos", 0.62f }, { "wt_posatt", 1.0f }, { "wt_posdec", 250.0f }, { "wob_rate", 4.0f }, { "wob_filter", 0.5f }, { "wob_morph", 0.8f }, { "wob_grit", 0.35f }, { "wt_voices", 1 } }).done());
        v.push_back (PB ("Reese Tide", "Basic Shapes", { { "wt_cut", 1100.0f }, { "wt_res", 0.2f }, { "wt_fenv", 0.05f }, { "wt_level", 0.584f }, { "wt_drive", 0.2165f }, { "wt_detune", 0.275f }, { "wob_rate", 1.0f }, { "wob_filter", 0.8f }, { "wob_morph", 0.2f }, { "wob_grit", 0.2f } }).done());
        v.push_back (PB ("Grit Pump", "Basic Shapes", { { "wt_cut", 1600.0f }, { "wt_res", 0.3f }, { "wt_fenv", 0.1f }, { "wt_level", 0.4015f }, { "wt_drive", 0.2165f }, { "wt_pos", 1.0f }, { "wob_rate", 2.0f }, { "wob_filter", 0.3f }, { "wob_morph", 0.2f }, { "wob_grit", 1.0f } }).done());
        v.push_back (PB ("Triplet Womp", "Pulse Width", { { "wt_cut", 1200.0f }, { "wt_res", 0.5f }, { "wt_fenv", 0.1f }, { "wt_level", 0.584f }, { "wt_drive", 0.2165f }, { "wt_pos", 0.3261f }, { "wob_rate", 5.0f }, { "wob_filter", 0.9f }, { "wob_morph", 0.5f }, { "wob_grit", 0.2f } }).done());
        v.push_back (PB ("Stack Wobble", "Bass Growl", { { "wt_cut", 1600.0f }, { "wt_res", 0.3f }, { "wt_fenv", 0.1f }, { "wt_level", 0.68f }, { "wt_drive", 0.15f }, { "wt_pos", 0.5f }, { "wob_rate", 4.0f }, { "wob_filter", 0.7f }, { "wob_morph", 0.7f }, { "wob_grit", 0.4f }, { "wt_detune", 0.2f } }).done());
        v.push_back (PB ("Moog Low", "Basic Shapes", { { "wt_cut", 480.0f }, { "wt_res", 0.3f }, { "wt_fenv", 0.4f }, { "wt_fd", 260.0f }, { "wt_fs", 0.2f }, { "wt_level", 0.584f }, { "wt_sub", 0.6f }, { "wt_drive", 0.0699f }, { "wob_filter", 0.0f }, { "wob_morph", 0.0f }, { "wob_grit", 0.0f }, { "wt_voices", 1 } }).done());
        v.push_back (PB ("Wind Bass", "Basic Shapes", { { "wt_cut", 380.0f }, { "wt_res", 0.2f }, { "wt_fenv", 0.1f }, { "wt_fbreath", 0.85f }, { "wt_aa", 6.0f }, { "wt_ar", 120.0f }, { "wt_level", 0.584f }, { "wt_sub", 0.5f }, { "wt_drive", 0.0699f }, { "wt_pos", 0.72f }, { "wob_filter", 0.0f }, { "wob_morph", 0.0f }, { "wob_grit", 0.0f }, { "glide", 70.0f }, { "wt_voices", 1 } }).done());
        v.push_back (PB ("Acid Squelch", "Basic Shapes", { { "wt_cut", 260.0f }, { "wt_res", 0.78f }, { "wt_fenv", 0.7f }, { "wt_fd", 180.0f }, { "wt_fs", 0.0f }, { "wt_don", 1 }, { "wt_ddrive", 0.4f }, { "wt_dmix", 0.7f }, { "wt_level", 0.584f }, { "wt_sub", 0.2f }, { "wt_drive", 0.0699f }, { "wt_pos", 1.0f }, { "wob_filter", 0.0f }, { "wob_morph", 0.0f }, { "wob_grit", 0.0f }, { "glide", 90.0f }, { "wt_voices", 1 } }).done());
        v.push_back (PB ("Morph Sweep", "Basic Shapes", { { "wt_sweep", 0.85f }, { "wt_ftype", 1 }, { "wt_cut", 900.0f }, { "wt_res", 0.35f }, { "wt_fenv", 0.45f }, { "wt_fd", 450.0f }, { "wt_fs", 0.15f }, { "wt_level", 0.584f }, { "wt_sub", 0.45f }, { "wt_drive", 0.0699f }, { "wt_pos", 0.0f }, { "wob_filter", 0.0f }, { "wob_morph", 0.0f }, { "wob_grit", 0.0f }, { "wt_voices", 1 } }).done());
        v.push_back (PB ("Ring Thump", "Basic Shapes", { { "wt_cut", 700.0f }, { "wt_fenv", 0.5f }, { "wt_fd", 200.0f }, { "wt_fs", 0.3f }, { "wt_aa", 1.0f }, { "wt_ad", 300.0f }, { "wt_as", 0.7f }, { "wt_ar", 100.0f }, { "wt_ron", 1 }, { "wt_rratio", 0.5f }, { "wt_rmix", 0.35f }, { "wt_level", 0.584f }, { "wt_sub", 0.4f }, { "wt_drive", 0.0699f }, { "wt_pos", 0.6f }, { "wob_filter", 0.0f }, { "wob_morph", 0.0f }, { "wob_grit", 0.0f }, { "wt_voices", 1 } }).done());
        v.push_back (PB ("Flanged Pulse", "Pulse Width", { { "wt_ftype", 3 }, { "wt_cut", 1200.0f }, { "wt_res", 0.2f }, { "wt_fenv", 0.25f }, { "wt_lshape", 1 }, { "wt_lsync", 3 }, { "wt_ltimb", 0.35f }, { "wt_flon", 1 }, { "wt_flrate", 0.2f }, { "wt_fldepth", 0.7f }, { "wt_flfb", 0.5f }, { "wt_flmix", 0.5f }, { "wt_level", 0.584f }, { "wt_sub", 0.4f }, { "wt_drive", 0.0699f }, { "wt_pos", 0.4348f }, { "wob_filter", 0.0f }, { "wob_morph", 0.0f }, { "wob_grit", 0.0f }, { "wt_voices", 1 } }).done());
        v.push_back (PB ("Comb Pluck Bass", "Basic Shapes", { { "wt_ftype", 9 }, { "wt_cut", 110.0f }, { "wt_res", 0.65f }, { "wt_fenv", 0.3f }, { "wt_key", 1.0f }, { "wt_fd", 300.0f }, { "wt_fs", 0.2f }, { "wt_aa", 1.0f }, { "wt_ad", 600.0f }, { "wt_as", 0.3f }, { "wt_ar", 150.0f }, { "wt_level", 0.584f }, { "wt_sub", 0.4f }, { "wt_drive", 0.0699f }, { "wob_filter", 0.0f }, { "wob_morph", 0.0f }, { "wob_grit", 0.0f }, { "wt_voices", 1 } }).done());
        v.push_back (PB ("Fuzz Saw", "Basic Shapes", { { "wt_ftype", 2 }, { "wt_cut", 1500.0f }, { "wt_res", 0.2f }, { "wt_fenv", 0.3f }, { "wt_don", 1 }, { "wt_dtype", 2 }, { "wt_ddrive", 0.5f }, { "wt_dtone", 5000.0f }, { "wt_dmix", 0.8f }, { "wt_level", 0.584f }, { "wt_sub", 0.4f }, { "wt_drive", 0.0699f }, { "wt_detune", 0.0875f }, { "wob_filter", 0.0f }, { "wob_morph", 0.0f }, { "wob_grit", 0.0f } }).done());
        v.push_back (PB ("Growl Sweep", "Bass Growl", { { "wt_sweep", 0.7f }, { "wt_cut", 900.0f }, { "wt_res", 0.3f }, { "wt_fd", 380.0f }, { "wt_fs", 0.3f }, { "wt_sub", 0.3f }, { "wt_drive", 0.15f }, { "wt_pos", 0.1f }, { "wob_filter", 0.0f }, { "wob_morph", 0.0f }, { "wob_grit", 0.0f }, { "wt_level", 0.8f }, { "wt_voices", 1 } }).done());
        v.push_back (PB ("Vowel Wah", "Vowels", { { "wt_sweep", 0.6f }, { "wt_ftype", 11 }, { "wt_cut", 900.0f }, { "wt_res", 0.4f }, { "wt_fenv", 0.3f }, { "wt_lshape", 1 }, { "wt_lsync", 7 }, { "wt_lcut", 0.15f }, { "wt_ltimb", 0.35f }, { "wt_sub", 0.3f }, { "wt_drive", 0.15f }, { "wt_pos", 0.2f }, { "wt_posenv", 0.3f }, { "wob_filter", 0.0f }, { "wob_morph", 0.0f }, { "wob_grit", 0.0f }, { "wt_level", 0.8f }, { "wt_voices", 1 } }).done());
        v.push_back (PB ("Fold Wobble", "Wavefold", { { "wt_cut", 800.0f }, { "wt_res", 0.3f }, { "wt_fenv", 0.2f }, { "wt_lsync", 7 }, { "wt_lcut", 0.3f }, { "wt_ltimb", 0.5f }, { "wt_don", 1 }, { "wt_ddrive", 0.3f }, { "wt_dmix", 0.5f }, { "wt_sub", 0.3f }, { "wt_drive", 0.15f }, { "wt_pos", 0.15f }, { "wt_posenv", 0.3f }, { "wob_filter", 0.0f }, { "wob_morph", 0.0f }, { "wob_grit", 0.0f }, { "wt_level", 0.8f }, { "wt_voices", 1 } }).done());
        v.push_back (PB ("Sync Pluck", "Hard Sync", { { "wt_sweep", 0.8f }, { "wt_ftype", 3 }, { "wt_cut", 1800.0f }, { "wt_res", 0.2f }, { "wt_fenv", 0.4f }, { "wt_fd", 200.0f }, { "wt_fs", 0.0f }, { "wt_aa", 1.0f }, { "wt_ad", 450.0f }, { "wt_as", 0.4f }, { "wt_ar", 120.0f }, { "wt_sub", 0.3f }, { "wt_drive", 0.15f }, { "wt_pos", 0.2f }, { "wob_filter", 0.0f }, { "wob_morph", 0.0f }, { "wob_grit", 0.0f }, { "wt_level", 0.8f }, { "wt_voices", 1 } }).done());
        v.push_back (PB ("Reese Table", "Basic Shapes", { { "wt_cut", 600.0f }, { "wt_res", 0.2f }, { "wt_fenv", 0.1f }, { "wt_flon", 1 }, { "wt_flrate", 0.1f }, { "wt_fldepth", 0.4f }, { "wt_flfb", 0.3f }, { "wt_flmix", 0.25f }, { "wt_sub", 0.3f }, { "wt_drive", 0.15f }, { "wt_voices", 3 }, { "wt_detune", 0.5f }, { "wob_filter", 0.0f }, { "wob_morph", 0.0f }, { "wob_grit", 0.0f }, { "wt_level", 0.8f } }).done());
        v.push_back (PB ("Stair Crush", "Stairs", { { "wt_sweep", 0.45f }, { "wt_cut", 1100.0f }, { "wt_res", 0.3f }, { "wt_fenv", 0.3f }, { "wt_don", 1 }, { "wt_dtype", 3 }, { "wt_ddrive", 0.4f }, { "wt_dmix", 0.6f }, { "wt_sub", 0.3f }, { "wt_drive", 0.15f }, { "wt_pos", 0.2f }, { "wt_posenv", 0.3f }, { "wob_filter", 0.0f }, { "wob_morph", 0.0f }, { "wob_grit", 0.0f }, { "wt_level", 0.8f }, { "wt_voices", 1 } }).done());
        v.push_back (PB ("Organ Bass", "Drawbar Organ", { { "wt_ftype", 3 }, { "wt_cut", 3000.0f }, { "wt_res", 0.1f }, { "wt_fenv", 0.0f }, { "wt_ad", 300.0f }, { "wt_ar", 80.0f }, { "wt_sub", 0.3f }, { "wt_drive", 0.15f }, { "wt_pos", 0.2f }, { "wob_filter", 0.0f }, { "wob_morph", 0.0f }, { "wob_grit", 0.0f }, { "wt_level", 0.8f }, { "wt_voices", 1 } }).done());
        v.push_back (PB ("Glass Ring", "Glass", { { "wt_ftype", 3 }, { "wt_cut", 1500.0f }, { "wt_fenv", 0.3f }, { "wt_ron", 1 }, { "wt_rratio", 1.5f }, { "wt_rmix", 0.4f }, { "wt_sub", 0.3f }, { "wt_drive", 0.15f }, { "wt_pos", 0.3f }, { "wt_posenv", 0.3f }, { "wob_filter", 0.0f }, { "wob_morph", 0.0f }, { "wob_grit", 0.0f }, { "wt_level", 0.8f }, { "wt_voices", 1 } }).done());
        v.push_back (PB ("DX Bass", "Digital FM", { { "wt_ftype", 3 }, { "wt_cut", 4000.0f }, { "wt_res", 0.1f }, { "wt_fenv", 0.0f }, { "wt_level", 0.64f }, { "wt_sub", 0.3f }, { "wt_drive", 0.09f }, { "wt_pos", 0.2057f }, { "wt_posenv", 0.3657f }, { "wt_posatt", 1.0f }, { "wt_posdec", 300.0f }, { "wob_filter", 0.0f }, { "wob_morph", 0.0f }, { "wob_grit", 0.0f }, { "wt_voices", 1 } }).done());
        v.push_back (PB ("Slap FM", "Glass", { { "wt_ftype", 3 }, { "wt_cut", 2500.0f }, { "wt_res", 0.15f }, { "wt_fenv", 0.25f }, { "wt_fd", 150.0f }, { "wt_fs", 0.2f }, { "wt_aa", 1.0f }, { "wt_ad", 500.0f }, { "wt_as", 0.6f }, { "wt_ar", 120.0f }, { "wt_level", 0.64f }, { "wt_sub", 0.3f }, { "wt_drive", 0.09f }, { "wt_pos", 0.06f }, { "wt_posenv", 0.54f }, { "wt_posatt", 1.0f }, { "wt_posdec", 120.0f }, { "wob_filter", 0.0f }, { "wob_morph", 0.0f }, { "wob_grit", 0.0f }, { "wt_voices", 1 } }).done());
        v.push_back (PB ("FM Growl", "Bass Growl", { { "wt_cut", 1600.0f }, { "wt_res", 0.3f }, { "wt_fenv", 0.2f }, { "wt_lsync", 7 }, { "wt_ltimb", 0.4f }, { "wt_don", 1 }, { "wt_ddrive", 0.3f }, { "wt_dmix", 0.6f }, { "wt_level", 0.64f }, { "wt_sub", 0.3f }, { "wt_drive", 0.09f }, { "wt_pos", 0.455f }, { "wt_posenv", 0.245f }, { "wt_posatt", 1.0f }, { "wt_posdec", 250.0f }, { "wob_filter", 0.0f }, { "wob_morph", 0.0f }, { "wob_grit", 0.0f }, { "wt_voices", 1 } }).done());
        v.push_back (PB ("Tine Sub", "Glass", { { "wt_ftype", 3 }, { "wt_cut", 3000.0f }, { "wt_res", 0.1f }, { "wt_fenv", 0.0f }, { "wt_level", 0.64f }, { "wt_sub", 0.5f }, { "wt_drive", 0.09f }, { "wt_pos", 0.261f }, { "wt_posenv", 0.189f }, { "wt_posatt", 1.0f }, { "wt_posdec", 250.0f }, { "wob_filter", 0.0f }, { "wob_morph", 0.0f }, { "wob_grit", 0.0f }, { "wt_voices", 1 } }).done());
        v.push_back (PB ("Metal Wobble", "Glass", { { "wt_cut", 1200.0f }, { "wt_res", 0.35f }, { "wt_fenv", 0.2f }, { "wt_lsync", 10 }, { "wt_lcut", 0.4f }, { "wt_ltimb", 0.3f }, { "wt_flon", 1 }, { "wt_flrate", 0.3f }, { "wt_fldepth", 0.5f }, { "wt_flfb", 0.6f }, { "wt_flmix", 0.35f }, { "wt_level", 0.64f }, { "wt_sub", 0.3f }, { "wt_drive", 0.09f }, { "wt_pos", 0.3575f }, { "wt_posenv", 0.1925f }, { "wt_posatt", 1.0f }, { "wt_posdec", 250.0f }, { "wob_filter", 0.0f }, { "wob_morph", 0.0f }, { "wob_grit", 0.0f }, { "wt_voices", 1 } }).done());
        v.push_back (PB ("Breath FM", "Digital FM", { { "wt_sweep", 0.5f }, { "wt_ftype", 3 }, { "wt_cut", 1800.0f }, { "wt_res", 0.15f }, { "wt_fenv", 0.2f }, { "wt_fbreath", 0.85f }, { "wt_aa", 8.0f }, { "wt_ar", 150.0f }, { "wt_level", 0.64f }, { "wt_sub", 0.3f }, { "wt_drive", 0.09f }, { "wt_pos", 0.344f }, { "wt_posenv", 0.056f }, { "wt_posatt", 1.0f }, { "wt_posdec", 250.0f }, { "wob_filter", 0.0f }, { "wob_morph", 0.0f }, { "wob_grit", 0.0f }, { "glide", 60.0f }, { "wt_voices", 1 } }).done());
        v.push_back (PB ("Triple Stack", "Bass Growl", { { "wt_sweep", 0.5f }, { "wt_ftype", 0 }, { "wt_cut", 1800.0f }, { "wt_res", 0.3f }, { "wt_fenv", 0.3f }, { "wt_level", 0.615f }, { "wt_sub", 0.5f }, { "wt_drive", 0.15f }, { "wt_pos", 0.2f }, { "wt_posenv", 0.3f }, { "wob_filter", 0.0f }, { "wob_morph", 0.0f }, { "wob_grit", 0.0f }, { "wt_detune", 0.2f } }).done());
        v.push_back (PB ("Sub + Growl", "Bass Growl", { { "wt_ftype", 0 }, { "wt_cut", 2500.0f }, { "wt_res", 0.2f }, { "wt_fenv", 0.0f }, { "wt_lsync", 7 }, { "wt_lcut", 0.3f }, { "wt_ltimb", 0.5f }, { "wt_don", 1 }, { "wt_dmix", 0.6f }, { "wt_level", 0.68f }, { "wt_sub", 0.6f }, { "wt_drive", 0.15f }, { "wt_pos", 0.2f }, { "wt_posenv", 0.3f }, { "wob_filter", 0.0f }, { "wob_morph", 0.0f }, { "wob_grit", 0.0f }, { "wt_detune", 0.2f } }).done());

        // ---- performance presets: an engine under the hood, played by the twelve envelopes (new presets are added at the end) ------------
        // shapes: 0 Full, 1 Decay, 2 Fast Decay, 3 Line Down, 4 Pluck, 5 Swell, 6 Line Up, 7 Hump, 8 Dip, 9 Saw x2, 10 Saw x4, 11 Saw x8, 12 Wave x2, 13 Wave x4,
        //         14 Gate x4, 15 Steps Down, 16 Steps Up, 17 Bounce, 18 Zap, 19 Thump, 20 Hold and Fall, 21 Random Steps, 22 Triplet Pump, 23 Off
        // speed: times per bar (1 = one bar, 4 = a quarter note, 16 = a sixteenth); the two pitch envelopes: milliseconds
        constexpr int PI = envPitchImpact, PD = envPitchDrop, GN = envGain, MU = envMutate, CO = envColour, BO = envBottom,
                      FI = envFilterImpact, FB = envFilterBody, HI = envHighImpact, HB = envHighBody, LI = envLowImpact, LB = envLowBody;
        (void) BO; (void) HB; (void) LB;
        v.push_back (PB ("Low Rider", "Round Saw", "Bass").env (PI, 12.0f, 18, 70.0f).env (FI, 0.45f, 2, 4.0f).env (FB, 0.35f, 1, 1.0f).env (LI, 0.5f, 19, 4.0f)
                         .env (CO, 0.25f, 1, 2.0f).g ("master", 0.62f).done());
        v.push_back (PB ("Wub Machine", "Wobble Core", "Wobble").env (FB, 0.7f, 12, 2.0f, true).env (CO, 0.35f, 12, 2.0f, true).env (LI, 0.3f, 19, 4.0f).g ("master", 0.7f).done());
        v.push_back (PB ("Yoi Talker", "Talker", "Growl").env (CO, 0.85f, 7, 4.0f, true).env (FB, 0.4f, 7, 4.0f, true).env (MU, 0.2f, 6, 1.0f).g ("master", 0.6f).done());
        v.push_back (PB ("Machine Gun", "Growl", "Growl").env (GN, 1.0f, 14, 4.0f, true).fade (GN, 1.0f, 30.0f).env (CO, 0.4f, 15, 1.0f, true).env (HI, 0.5f, 2, 16.0f, true).g ("master", 0.56f).done());
        v.push_back (PB ("Chewer", "Growl", "Growl").env (FB, 0.6f, 22, 2.0f, true).env (CO, 0.6f, 22, 2.0f, true).env (MU, 0.3f, 21, 1.0f, true).g ("master", 0.56f).done());
        v.push_back (PB ("Laser Sub", "Sub Sine", "808 + Sub").env (PI, 36.0f, 18, 110.0f).env (LI, 0.5f, 19, 4.0f).env (CO, 0.3f, 2, 4.0f).done());
        v.push_back (PB ("808 Slide", "808", "808 + Sub").env (PI, 14.0f, 18, 45.0f).env (LI, 0.4f, 19, 4.0f).env (HI, 0.5f, 2, 8.0f)
                         .g ("glide", 140.0f).g ("glide_fall", 140.0f).g ("gmode", 1.0f).done());
        v.push_back (PB ("Reese Tear", "Reese", "Bass").env (MU, 0.5f, 21, 2.0f, true).env (FB, 0.45f, 8, 1.0f, true).g ("width", 0.5f).done());
        v.push_back (PB ("Screech", "FM Metal", "Growl").env (PD, -12.0f, 6, 300.0f).env (FB, 0.3f, 5, 2.0f).env (CO, 0.5f, 10, 2.0f, true).g ("width", 0.3f).g ("master", 0.56f).done());
        v.push_back (PB ("Donk Stab", "Donk", "Pluck").env (GN, 1.0f, 4, 4.0f).env (PI, 7.0f, 18, 40.0f).env (HI, 0.5f, 2, 8.0f).done());
        v.push_back (PB ("Dive Bomb", "Square Hollow", "808 + Sub").env (PD, 24.0f, 6, 1500.0f).env (FB, 0.5f, 3, 1.0f).env (LI, 0.4f, 19, 4.0f).done());
        v.push_back (PB ("Vowel Roll", "Vowel", "Growl").env (CO, 0.7f, 10, 1.0f, true).env (FB, 0.5f, 10, 1.0f, true).done());
        v.push_back (PB ("Acid Line", "Acid", "Bass").env (FI, 0.4f, 2, 8.0f).env (CO, 0.3f, 1, 4.0f).g ("glide", 80.0f).g ("glide_fall", 80.0f).g ("master", 0.66f).done());
        v.push_back (PB ("Organ Pump", "Organ Sub", "Bass").env (GN, 0.9f, 5, 4.0f, true).done());
        v.push_back (PB ("Fractal Fold", "Fold", "Growl").env (CO, 0.7f, 6, 1.0f, true).env (FB, 0.5f, 3, 2.0f, true).env (MU, 0.4f, 6, 1.0f, true)
                         .g ("mod_depth", 5.0f).g ("mod_offset", 0.3f).g ("mod_smooth", 0.15f).done());
        v.push_back (PB ("Glass Pluck", "Glass Table", "Pluck").env (GN, 1.0f, 1, 2.0f).env (FI, 0.5f, 2, 4.0f).env (HI, 0.4f, 2, 8.0f).done());
        v.push_back (PB ("Metal Zap", "FM Thump", "Pluck").env (PI, 24.0f, 18, 60.0f).env (GN, 1.0f, 2, 2.0f).done());
        v.push_back (PB ("Stack Attack", "Stack", "Bass").env (FB, 0.5f, 17, 1.0f, true).env (LI, 0.4f, 19, 4.0f).g ("width", 0.6f).done());
        v.push_back (PB ("Digital Stutter", "Digital Grit", "Wobble").env (GN, 1.0f, 11, 1.0f, true).fade (GN, 1.0f, 30.0f).env (CO, 0.5f, 16, 1.0f, true).done());
        v.push_back (PB ("Sub Pressure", "Sub Sine", "808 + Sub").env (CO, 0.4f, 5, 1.0f).env (LI, 0.5f, 19, 4.0f).g ("seed", 12.0f).done());
        bank (v);
        // ---- the Stutter group: Woodpecker's beat repeater, built in after the synth ------------------------------------------------
        // length: 0 1/64, 1 1/32T, 2 1/32, 3 1/16T, 4 1/16, 5 1/8T, 6 1/16D, 7 1/8, 8 1/4T, 9 1/8D, 10 1/4, 11 1/2, 12 1 bar
        // refresh: 0 1/16, 1 1/8, 2 1/4, 3 1/2, 4 1 bar, 5 2 bars, 6 4 bars;  follow: 0 the beat, 1 every note
        auto st = [] (PB b, int len, int refresh, std::initializer_list<std::pair<const char*, float>> more = {})
        {
            b.g ("stut_on", 1.0f).g ("stut_len", (float) len).g ("stut_refresh", (float) refresh);
            for (const auto& [id, value] : more) b.g (id, value);
            return b.done();
        };
        v.push_back (st (PB ("Stutter Sub", "Sub Sine", "Stutter").env (PI, 12.0f, 18, 60.0f).env (LI, 0.5f, 19, 4.0f), 4, 3, { { "stut_gate", 0.35f } }));
        v.push_back (st (PB ("Roll Up", "Reese", "Stutter").env (MU, 0.4f, 21, 2.0f, true).g ("width", 0.4f), 7, 4, { { "stut_roll", 0.85f } }));
        v.push_back (st (PB ("Pitch Climb", "Growl", "Stutter").env (CO, 0.5f, 7, 4.0f, true).g ("master", 0.56f), 4, 4, { { "stut_pitch", 12.0f } }));
        v.push_back (st (PB ("Tape Brake", "Round Saw", "Stutter").env (FI, 0.45f, 2, 4.0f).env (FB, 0.35f, 1, 1.0f).g ("master", 0.62f), 7, 4, { { "stut_stop", 0.5f } }));
        v.push_back (st (PB ("Backspin", "Talker", "Stutter").env (CO, 0.8f, 6, 2.0f).env (FB, 0.4f, 5, 2.0f).g ("master", 0.6f), 7, 3, { { "stut_reverse", 0.6f } }));
        v.push_back (st (PB ("Note Chop", "Acid", "Stutter").env (FI, 0.5f, 2, 8.0f).g ("glide", 60.0f).g ("master", 0.66f), 2, 2, { { "stut_follow", 1.0f }, { "stut_gate", 0.5f } }));
        v.push_back (st (PB ("Triplet Stutter", "Wobble Core", "Stutter").env (FB, 0.6f, 12, 1.0f, true).env (LI, 0.3f, 19, 4.0f).g ("master", 0.7f), 3, 3));
        v.push_back (st (PB ("Swing Stab", "Donk", "Stutter").env (GN, 1.0f, 4, 2.0f).env (HI, 0.5f, 2, 8.0f), 4, 2, { { "stut_swing", 0.7f } }));
        v.push_back (st (PB ("Ratchet Dive", "FM Growl", "Stutter").env (PD, -7.0f, 3, 1200.0f).env (CO, 0.4f, 3, 1.0f).g ("master", 0.6f), 10, 4, { { "stut_roll", 1.0f }, { "stut_pitch", -12.0f } }));
        v.push_back (st (PB ("Half Repeat", "808", "Stutter").env (PI, 10.0f, 18, 45.0f).env (LI, 0.4f, 19, 4.0f), 7, 4, { { "stut_roll", -0.6f }, { "stut_depth", 0.75f } }));
        v.push_back (st (PB ("Glitch Grit", "Digital Grit", "Stutter").env (CO, 0.5f, 21, 2.0f, true).g ("master", 0.6f), 2, 1, { { "stut_reverse", 0.35f }, { "stut_gate", 0.4f } }));
        v.push_back (st (PB ("Riddim Repeat", "Square Hollow", "Stutter").env (FB, 0.5f, 22, 2.0f, true), 9, 3, { { "stut_follow", 1.0f }, { "stut_gate", 0.6f }, { "stut_swing", 0.3f } }));
        return v;
    }
}

} // namespace skweepy::bass

#include "BassPresetBank.h"
