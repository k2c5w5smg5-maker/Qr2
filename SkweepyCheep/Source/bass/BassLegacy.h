// Bittern: sounds made before it was wavetable only. Until then it had three synths under the hood (analog "an_", wavetable
// "wt_" and FM "fm_") that could be layered. This turns such a sound's settings into the nearest thing on the wavetable synth,
// so an older project or preset still plays: the analog shapes are the Basic Shapes table, a narrow pulse is the Pulse Width
// table, a second detuned oscillator becomes detuned voices, and an FM depth becomes a position on the Digital FM, Glass or
// Bass Growl table with the depth envelope as the position envelope.
#pragma once

#include <juce_core/juce_core.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <utility>
#include <vector>

namespace skweepy::bass::legacy
{

// what every synth had: level and tuning, the filter, the envelopes, the LFO and the effects
inline const std::vector<const char*>& sharedIds()
{
    static const std::vector<const char*> ids { "level", "oct", "semi", "fine", "sweep", "sub", "ftype", "cut", "res", "drive", "fenv", "key", "fbreath",
                                                "fa", "fd", "fs", "fr", "aa", "ad", "as", "ar", "lshape", "lrate", "lsync", "lretrig", "lpitch", "lcut", "ltimb", "lamp",
                                                "ron", "rmode", "rratio", "rhz", "rmix", "don", "dtype", "ddrive", "dtone", "dmix", "flon", "flrate", "fldepth", "flfb", "flmix" };
    return ids;
}

// the value a parameter had when nothing set it (the three synths did not all start alike)
inline float oldDefault (const juce::String& id)
{
    struct D { const char* id; float v; };
    static const D d[] {
        { "an_on", 1 }, { "wt_on", 0 }, { "fm_on", 0 },
        { "an_sub", 0.65f }, { "wt_sub", 0.3f }, { "fm_sub", 0.3f }, { "an_cut", 1400 }, { "wt_cut", 700 }, { "fm_cut", 2500 },
        { "an_drive", 0.35f }, { "wt_drive", 0.15f }, { "fm_drive", 0.15f },
        { "an_shape", 0.66f }, { "an_w2", 0 }, { "an_pw", 0.5f }, { "an_mix2", 0.5f }, { "an_semi2", 0 }, { "an_det2", 12 }, { "an_subwave", 0 }, { "an_suboct", 0 }, { "an_noise", 0 },
        { "wt_table", 14 }, { "wt_pos", 0.2f }, { "wt_posenv", 0.3f }, { "wt_posatt", 2 }, { "wt_posdec", 350 }, { "wt_voices", 1 }, { "wt_detune", 0.2f },
        { "fm_algo", 0 }, { "fm_cratio", 1 }, { "fm_r1", 1 }, { "fm_r2", 2 }, { "fm_i1", 0.4f }, { "fm_i2", 0 }, { "fm_fb", 0 }, { "fm_ienv", 0.5f },
        { "fm_ia", 1 }, { "fm_id", 250 }, { "fm_is", 0.3f }, { "fm_ir", 200 } };
    for (const auto& e : d) if (id == e.id) return e.v;
    static const D shared[] {
        { "level", 0.8f }, { "oct", 0 }, { "semi", 0 }, { "fine", 0 }, { "sweep", 0 }, { "ftype", 0 }, { "res", 0.25f }, { "fenv", 0.35f }, { "key", 0.3f }, { "fbreath", 0.4f },
        { "fa", 2 }, { "fd", 320 }, { "fs", 0.25f }, { "fr", 200 }, { "aa", 2 }, { "ad", 400 }, { "as", 1 }, { "ar", 140 },
        { "lshape", 0 }, { "lrate", 2 }, { "lsync", 0 }, { "lretrig", 1 }, { "lpitch", 0 }, { "lcut", 0 }, { "ltimb", 0 }, { "lamp", 0 },
        { "ron", 0 }, { "rmode", 0 }, { "rratio", 2 }, { "rhz", 220 }, { "rmix", 0.5f }, { "don", 0 }, { "dtype", 0 }, { "ddrive", 0.35f }, { "dtone", 7000 }, { "dmix", 1 },
        { "flon", 0 }, { "flrate", 0.25f }, { "fldepth", 0.6f }, { "flfb", 0.4f }, { "flmix", 0.4f } };
    const auto what = id.substring (3);
    for (const auto& e : shared) if (what == e.id) return e.v;
    return 0.0f;
}

// the tables it uses (Kiwibird's library, in its fixed order)
inline constexpr int tableBasicShapes = 0, tablePulseWidth = 1, tableDigitalFm = 6, tableGlass = 8, tableBassGrowl = 14;

using Values = std::vector<std::pair<juce::String, float>>;

// find (id, value) answers whether the old sound set that parameter, and with what (its real value; a menu: the item's number).
// The result holds every "wt_" parameter of the wavetable synth as it is now.
inline Values toWavetable (const std::function<bool (const juce::String&, float&)>& find)
{
    auto get = [&find] (const juce::String& id) { float v = 0.0f;  return find (id, v) ? v : oldDefault (id); };
    auto c01 = [] (float v) { return std::max (0.0f, std::min (1.0f, v)); };
    const bool an = get ("an_on") > 0.5f, wt = get ("wt_on") > 0.5f, fm = get ("fm_on") > 0.5f;
    const juce::String from = wt ? "wt_" : an ? "an_" : "fm_";

    Values out;
    auto put = [&out] (const char* what, float v) { out.push_back ({ juce::String ("wt_") + what, v }); };
    float level = get (from + "level"), sub = get (from + "sub"), drive = get (from + "drive");
    for (const char* what : sharedIds())
        if (juce::String (what) != "level" && juce::String (what) != "sub" && juce::String (what) != "drive") put (what, get (from + what));

    int table = tableBasicShapes, voices = 1;
    float pos = 0.66f, posEnv = 0.0f, posAtt = 2.0f, posDec = 350.0f, detune = 0.2f;
    if (wt)
    {
        table = (int) std::lround (get ("wt_table"));  pos = get ("wt_pos");  posEnv = get ("wt_posenv");  posAtt = get ("wt_posatt");  posDec = get ("wt_posdec");
        voices = (int) std::lround (get ("wt_voices"));  detune = get ("wt_detune");
        if (an)                                                        // the analog synth was layered under it: its sub and its weight stay
        {
            sub = std::max (sub, get ("an_sub") * std::min (1.0f, get ("an_level") / std::max (0.2f, level)));
            level = std::min (1.0f, level + 0.3f * get ("an_level"));
            voices = std::max (voices, 2);
        }
    }
    else if (an)
    {
        const float shape = get ("an_shape"), pw = get ("an_pw"), mix2 = get ("an_mix2");
        if (shape >= 0.85f && std::abs (pw - 0.5f) > 0.04f) { table = tablePulseWidth;  pos = c01 ((0.5f - std::min (pw, 1.0f - pw)) / 0.46f); }
        else                                                { table = tableBasicShapes;  pos = c01 (shape); }
        if (mix2 > 0.05f) { voices = 2;  detune = c01 (std::max (0.04f, get ("an_det2") / 80.0f)); }      // two voices, as far apart as the two oscillators were
        level = c01 (level * 0.73f);                                   // the analog synth was mixed that much quieter ...
        drive = c01 (0.733f * drive - 0.04f);                          // ... before its filter too, so it drove the filter less hard
    }
    else if (fm)
    {
        const int algo = (int) std::lround (get ("fm_algo"));
        const float i1 = get ("fm_i1"), i2 = get ("fm_i2"), fb = get ("fm_fb"), env = get ("fm_ienv"), sus = get ("fm_is");
        float depth;
        if (get ("fm_r1") >= 3.0f || (algo != 0 && algo != 3 && get ("fm_r2") >= 3.0f && i2 > 0.15f)) { table = tableGlass;  depth = c01 (i1 + 0.5f * i2); }
        else if (algo == 3)                                                                          { table = tableBassGrowl;  depth = c01 (0.2f + 0.6f * i1 + 0.5f * fb); }
        else                                                                                         { table = tableDigitalFm;  depth = c01 (i1 * 8.0f / 7.0f + 0.4f * i2 + 0.3f * fb); }
        pos = depth * (1.0f - env * (1.0f - sus));                     // where the depth envelope came to rest ...
        posEnv = depth * env * (1.0f - sus);                           // ... and how far above that it started
        posAtt = get ("fm_ia");  posDec = get ("fm_id");
        level = c01 (level * 0.8f);
        drive = c01 (0.8f * drive - 0.03f);
    }
    else level = 0.0f;                                                 // nothing was on: it was silent
    put ("level", level);  put ("sub", sub);  put ("drive", drive);
    put ("table", (float) table);  put ("pos", pos);  put ("posenv", posEnv);  put ("posatt", posAtt);  put ("posdec", posDec);
    put ("voices", (float) voices);  put ("detune", detune);
    return out;
}

// is this a sound from before? (it names one of the two synths that are gone)
inline bool isOld (const std::function<bool (const juce::String&, float&)>& find)
{
    float v = 0.0f;
    return find ("an_on", v) || find ("fm_on", v) || find ("wt_on", v);
}

} // namespace skweepy::bass::legacy
