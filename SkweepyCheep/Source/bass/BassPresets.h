// Bittern: the factory presets. Each sets only what differs from the defaults (a preset first resets every parameter).
#pragma once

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
        // steady = true: the wobble off and the analog synth's plainer starting point, for sounds that set their own movement
        explicit PB (const char* n, bool steady = true)
        {
            p.name = n;
            if (steady)
                g ("wob_filter", 0.0f).g ("wob_morph", 0.0f).g ("wob_grit", 0.0f)
                    .s (analog, "sub", 0.4f).s (analog, "w2", 1.0f).s (analog, "mix2", 0.0f).s (analog, "det2", 7.0f).s (analog, "cut", 700.0f).s (analog, "drive", 0.15f);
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
        PB& wob (int rate, float filter, float morph, float grit) { return g ("wob_rate", (float) rate).g ("wob_filter", filter).g ("wob_morph", morph).g ("wob_grit", grit); }
        BassPreset done()              { return p; }
        PB& g (const juce::String& id, float v)        { p.values.push_back ({ id, v });  return *this; }
        PB& s (int k, const char* id, float v)         { return g (bid (k, id), v); }
        // which synths play (the analog one is on by default)
        PB& only (int k)                               { for (int j = 0; j < numEngines; ++j) s (j, "on", j == k ? 1.0f : 0.0f);  return *this; }
        PB& filt (int k, int type, float cut, float res, float env = 0.35f, float dec = 320.0f, float sus = 0.25f)
        {
            return s (k, "ftype", (float) type).s (k, "cut", cut).s (k, "res", res).s (k, "fenv", env).s (k, "fd", dec).s (k, "fs", sus);
        }
        PB& amp (int k, float att, float dec, float sus, float rel)  { return s (k, "aa", att).s (k, "ad", dec).s (k, "as", sus).s (k, "ar", rel); }
        PB& lfo (int k, int shape, int sync, float toCut, float toWave = 0.0f, float toPitch = 0.0f, float toAmp = 0.0f)
        {
            return s (k, "lshape", (float) shape).s (k, "lsync", (float) sync).s (k, "lcut", toCut).s (k, "ltimb", toWave).s (k, "lpitch", toPitch).s (k, "lamp", toAmp);
        }
        PB& ring (int k, float ratio, float mix)       { return s (k, "ron", 1).s (k, "rratio", ratio).s (k, "rmix", mix); }
        PB& dist (int k, int type, float drive, float mix = 1.0f, float tone = 7000.0f) { return s (k, "don", 1).s (k, "dtype", (float) type).s (k, "ddrive", drive).s (k, "dmix", mix).s (k, "dtone", tone); }
        PB& flanger (int k, float rate, float depth, float fb, float mix) { return s (k, "flon", 1).s (k, "flrate", rate).s (k, "fldepth", depth).s (k, "flfb", fb).s (k, "flmix", mix); }
    private:
        BassPreset p;
    };

    inline void bank (std::vector<BassPreset>& v);              // the other 248 (BassPresetBank.h)

    // filter types: 0 Ladder LP 24, 1 Ladder LP 12, 2 LP 24, 3 LP 12, 4 HP 24, 5 HP 12, 6 BP 12, 7 BP 24, 8 Notch, 9 Comb +, 10 Comb -, 11 Vowel
    // LFO sync: 0 free, 1 2 bars, 2 1 bar, 3 1/2, 4 1/4, 5 1/4 T, 6 1/8 ., 7 1/8, 8 1/8 T, 9 1/16 ., 10 1/16, 11 1/16 T, 12 1/32
    inline std::vector<BassPreset> factory()
    {
        constexpr int A = analog, W = wavetable, F = fm;
        std::vector<BassPreset> v;
        // ---- wobble basses (rate: 0 1/1, 1 1/2, 2 1/4, 3 1/4 T, 4 1/8, 5 1/8 T, 6 1/16, 7 1/16 T, 8 1/32) --------------------------------
        v.push_back (PB ("Big Wobble", false).done());
        v.push_back (PB ("Talking Wobble", false).only (W).s (W, "table", (float) table ("Vowels")).s (W, "pos", 0.5f).s (W, "posenv", 0.0f).s (W, "sub", 0.6f)
                         .filt (W, 0, 1800.0f, 0.3f, 0.1f).wob (4, 0.35f, 0.9f, 0.15f).done());
        v.push_back (PB ("Growl Chew", false).only (W).s (W, "table", (float) table ("Bass Growl")).s (W, "pos", 0.5f).s (W, "posenv", 0.0f).s (W, "sub", 0.6f)
                         .s (W, "voices", 2).s (W, "detune", 0.3f).filt (W, 0, 1500.0f, 0.35f, 0.1f).wob (6, 0.7f, 0.7f, 0.45f).done());
        v.push_back (PB ("FM Yoi", false).only (F).s (F, "algo", 3).s (F, "i1", 0.45f).s (F, "i2", 0.3f).s (F, "fb", 0.3f).s (F, "ienv", 0.0f).s (F, "sub", 0.6f)
                         .filt (F, 0, 2200.0f, 0.3f, 0.0f).wob (4, 0.5f, 0.8f, 0.35f).done());
        v.push_back (PB ("Reese Tide", false).s (A, "det2", 22.0f).s (A, "mix2", 0.6f).filt (A, 0, 1100.0f, 0.2f, 0.05f).wob (1, 0.8f, 0.2f, 0.2f).done());
        v.push_back (PB ("Grit Pump", false).s (A, "level", 0.55f).s (A, "shape", 1.0f).filt (A, 0, 1600.0f, 0.3f, 0.1f).wob (2, 0.3f, 0.2f, 1.0f).done());
        v.push_back (PB ("Triplet Womp", false).s (A, "shape", 1.0f).s (A, "pw", 0.35f).filt (A, 0, 1200.0f, 0.5f, 0.1f).wob (5, 0.9f, 0.5f, 0.2f).done());
        v.push_back (PB ("Stack Wobble", false).s (A, "on", 1).s (W, "on", 1).s (A, "level", 0.6f).s (W, "level", 0.5f).s (W, "table", (float) table ("Bass Growl"))
                         .s (W, "sub", 0.0f).s (W, "posenv", 0.0f).s (W, "pos", 0.5f).filt (W, 0, 1600.0f, 0.3f, 0.1f).wob (4, 0.7f, 0.7f, 0.4f).done());
        // ---- analog -------------------------------------------------------------------------------------------------------------
        v.push_back (PB ("Moog Low").only (A).s (A, "shape", 0.66f).s (A, "sub", 0.6f).filt (A, 0, 480.0f, 0.3f, 0.4f, 260.0f, 0.2f).done());
        v.push_back (PB ("Wind Bass").only (A).s (A, "shape", 0.72f).s (A, "sub", 0.5f).filt (A, 0, 380.0f, 0.2f, 0.1f).s (A, "fbreath", 0.85f)
                         .amp (A, 6.0f, 400.0f, 1.0f, 120.0f).g ("glide", 70.0f).done());
        v.push_back (PB ("Acid Squelch").only (A).s (A, "shape", 1.0f).s (A, "sub", 0.2f).filt (A, 0, 260.0f, 0.78f, 0.7f, 180.0f, 0.0f)
                         .dist (A, 0, 0.4f, 0.7f).g ("glide", 90.0f).done());
        v.push_back (PB ("Morph Sweep").only (A).s (A, "shape", 0.0f).s (A, "sweep", 0.85f).filt (A, 1, 900.0f, 0.35f, 0.45f, 450.0f, 0.15f).s (A, "sub", 0.45f).done());
        v.push_back (PB ("Ring Thump").only (A).s (A, "shape", 0.6f).ring (A, 0.5f, 0.35f).filt (A, 0, 700.0f, 0.25f, 0.5f, 200.0f, 0.3f).amp (A, 1.0f, 300.0f, 0.7f, 100.0f).done());
        v.push_back (PB ("Flanged Pulse").only (A).s (A, "shape", 1.0f).s (A, "pw", 0.3f).lfo (A, 1, 3, 0.0f, 0.35f).flanger (A, 0.2f, 0.7f, 0.5f, 0.5f)
                         .filt (A, 3, 1200.0f, 0.2f, 0.25f).done());
        v.push_back (PB ("Comb Pluck Bass").only (A).s (A, "shape", 0.66f).filt (A, 9, 110.0f, 0.65f, 0.3f, 300.0f, 0.2f).s (A, "key", 1.0f)
                         .amp (A, 1.0f, 600.0f, 0.3f, 150.0f).done());
        v.push_back (PB ("Fuzz Saw").only (A).s (A, "shape", 0.66f).s (A, "mix2", 0.5f).s (A, "semi2", 12.0f).dist (A, 2, 0.5f, 0.8f, 5000.0f)
                         .filt (A, 2, 1500.0f, 0.2f, 0.3f).done());
        // ---- wavetable ----------------------------------------------------------------------------------------------------------
        v.push_back (PB ("Growl Sweep").only (W).s (W, "table", (float) table ("Bass Growl")).s (W, "pos", 0.1f).s (W, "sweep", 0.7f).s (W, "posenv", 0.0f)
                         .filt (W, 0, 900.0f, 0.3f, 0.35f, 380.0f, 0.3f).done());
        v.push_back (PB ("Vowel Wah").only (W).s (W, "table", (float) table ("Vowels")).s (W, "sweep", 0.6f).lfo (W, 1, 7, 0.15f, 0.35f).filt (W, 11, 900.0f, 0.4f, 0.3f).done());
        v.push_back (PB ("Fold Wobble").only (W).s (W, "table", (float) table ("Wavefold")).s (W, "pos", 0.15f).lfo (W, 0, 7, 0.3f, 0.5f).filt (W, 0, 800.0f, 0.3f, 0.2f)
                         .dist (W, 0, 0.3f, 0.5f).done());
        v.push_back (PB ("Sync Pluck").only (W).s (W, "table", (float) table ("Hard Sync")).s (W, "sweep", 0.8f).s (W, "posenv", 0.0f)
                         .filt (W, 3, 1800.0f, 0.2f, 0.4f, 200.0f, 0.0f).amp (W, 1.0f, 450.0f, 0.4f, 120.0f).done());
        v.push_back (PB ("Reese Table").only (W).s (W, "table", (float) table ("Basic Shapes")).s (W, "pos", 0.66f).s (W, "posenv", 0.0f).s (W, "voices", 3).s (W, "detune", 0.5f)
                         .filt (W, 0, 600.0f, 0.2f, 0.1f).flanger (W, 0.1f, 0.4f, 0.3f, 0.25f).done());
        v.push_back (PB ("Stair Crush").only (W).s (W, "table", (float) table ("Stairs")).s (W, "sweep", 0.45f).dist (W, 3, 0.4f, 0.6f).filt (W, 0, 1100.0f, 0.3f, 0.3f).done());
        v.push_back (PB ("Organ Bass").only (W).s (W, "table", (float) table ("Drawbar Organ")).s (W, "pos", 0.2f).s (W, "posenv", 0.0f).filt (W, 3, 3000.0f, 0.1f, 0.0f)
                         .amp (W, 2.0f, 300.0f, 1.0f, 80.0f).done());
        v.push_back (PB ("Glass Ring").only (W).s (W, "table", (float) table ("Glass")).s (W, "pos", 0.3f).ring (W, 1.5f, 0.4f).filt (W, 3, 1500.0f, 0.25f, 0.3f).done());
        // ---- FM -----------------------------------------------------------------------------------------------------------------
        v.push_back (PB ("DX Bass").only (F).s (F, "i1", 0.5f).s (F, "ienv", 0.8f).s (F, "id", 300.0f).s (F, "is", 0.2f).filt (F, 3, 4000.0f, 0.1f, 0.0f).done());
        v.push_back (PB ("Slap FM").only (F).s (F, "r1", 3.0f).s (F, "i1", 0.6f).s (F, "ienv", 1.0f).s (F, "id", 120.0f).s (F, "is", 0.1f)
                         .filt (F, 3, 2500.0f, 0.15f, 0.25f, 150.0f, 0.2f).amp (F, 1.0f, 500.0f, 0.6f, 120.0f).done());
        v.push_back (PB ("FM Growl").only (F).s (F, "algo", 3).s (F, "i1", 0.5f).s (F, "i2", 0.35f).s (F, "fb", 0.4f).lfo (F, 0, 7, 0.0f, 0.4f)
                         .filt (F, 0, 1600.0f, 0.3f, 0.2f).dist (F, 0, 0.3f, 0.6f).done());
        v.push_back (PB ("Tine Sub").only (F).s (F, "algo", 2).s (F, "r1", 1.0f).s (F, "r2", 4.0f).s (F, "i1", 0.3f).s (F, "i2", 0.3f).s (F, "ienv", 0.6f).s (F, "sub", 0.5f)
                         .filt (F, 3, 3000.0f, 0.1f, 0.0f).done());
        v.push_back (PB ("Metal Wobble").only (F).s (F, "algo", 1).s (F, "r1", 3.5f).s (F, "r2", 7.0f).s (F, "i1", 0.4f).s (F, "i2", 0.3f).lfo (F, 0, 10, 0.4f, 0.3f)
                         .filt (F, 0, 1200.0f, 0.35f, 0.2f).flanger (F, 0.3f, 0.5f, 0.6f, 0.35f).done());
        v.push_back (PB ("Breath FM").only (F).s (F, "i1", 0.35f).s (F, "ienv", 0.2f).s (F, "sweep", 0.5f).filt (F, 3, 1800.0f, 0.15f, 0.2f).s (F, "fbreath", 0.85f)
                         .amp (F, 8.0f, 400.0f, 1.0f, 150.0f).g ("glide", 60.0f).done());
        // ---- layered: more than one synth at once ------------------------------------------------------------------------------
        v.push_back (PB ("Triple Stack").s (A, "on", 1).s (W, "on", 1).s (F, "on", 1).s (A, "level", 0.55f).s (W, "level", 0.45f).s (F, "level", 0.4f)
                         .s (A, "shape", 0.0f).s (A, "sub", 0.5f).filt (A, 0, 300.0f, 0.1f, 0.1f).s (W, "table", (float) table ("Bass Growl")).s (W, "sweep", 0.5f)
                         .filt (W, 6, 900.0f, 0.3f, 0.3f).s (W, "sub", 0.0f).s (F, "r1", 2.0f).s (F, "i1", 0.4f).filt (F, 5, 400.0f, 0.1f, 0.0f).s (F, "sub", 0.0f).done());
        v.push_back (PB ("Analog + Growl").s (A, "on", 1).s (W, "on", 1).s (A, "level", 0.6f).s (W, "level", 0.5f).s (A, "shape", 0.0f).s (A, "sub", 0.6f)
                         .filt (A, 0, 250.0f, 0.1f, 0.0f).s (W, "table", (float) table ("Bass Growl")).s (W, "sub", 0.0f).lfo (W, 0, 7, 0.3f, 0.5f)
                         .filt (W, 4, 200.0f, 0.2f, 0.0f).dist (W, 0, 0.35f, 0.6f).done());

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
        v.push_back (PB ("Screech", "FM Metal", "Growl").env (PD, -12.0f, 6, 300.0f).env (FB, 0.3f, 5, 2.0f).env (CO, 0.5f, 10, 2.0f, true).g ("width", 0.3f).done());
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
        return v;
    }
}

} // namespace skweepy::bass

#include "BassPresetBank.h"
