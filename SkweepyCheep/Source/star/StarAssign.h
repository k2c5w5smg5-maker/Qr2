// Magpipes: which engine a modulator dropped on a knob goes to, and how far it moves the knob. Plain C++: no JUCE in here.
//
// A knob whose parameter has a matrix destination gets a per-voice route: a row of the 32-row matrix (mNN_src, mNN_dst,
// mNN_amt, mNN_via). Every other knob that turns smoothly gets a whole-synth route in the MAP (ModMap). Menus and switches take
// no route at all. destOfParam() says which destination a parameter has (dNone: none).
//
// The matrix adds (source x amount x destScale (dst)) to a destination, in the destination's own units: 0..1 for most, semitones
// for pitch, cents for fine tuning, octaves for the cutoff and a modulator's rate. applyDest() says where a knob would stand with
// that much added, in the parameter's own units; travelOf() does it for an amount with the source at +1; amountForTravel() is
// the way back, for when the player drags the arc to a place.
#pragma once

#include <cmath>
#include <string>
#include <unordered_map>

#include "StarTypes.h"

namespace skweepy::star::assign
{

// how a destination's sum meets its parameter
enum Way
{
    wayAdd = 0,          // added in the parameter's units (0..1, -1..1, semitones, cents)
    wayOctaves,          // a whole-octave knob: the sum is in semitones, the knob counts octaves
    wayTimesOctaves,     // the sum is in octaves: the value is multiplied by 2 to the sum (cutoff, a modulator's rate)
    wayTimesSemis,       // the sum is in semitones: the value is multiplied by 2 to the sum / 12 (a phase modulator's ratio)
    wayGain              // the value is multiplied by 1 + the sum (the amp level)
};

struct Target { int dest = dNone;  Way way = wayAdd; };

// the table, made once: parameter id to destination
inline const std::unordered_map<std::string, Target>& targets()
{
    static const std::unordered_map<std::string, Target> t = []
    {
        std::unordered_map<std::string, Target> m;
        const auto put = [&m] (const std::string& id, int dest, Way way = wayAdd) { m[id] = { dest, way }; };
        for (int k = 0; k < numWt; ++k)
        {
            const std::string o = "o" + std::to_string (k + 1) + "_";
            put (o + "pos", oscDest (k, odPos));     put (o + "a", oscDest (k, odA));       put (o + "b", oscDest (k, odB));
            put (o + "level", oscDest (k, odLevel)); put (o + "pan", oscDest (k, odPan));
            put (o + "pm1", oscDest (k, odPm1));     put (o + "pm2", oscDest (k, odPm2));   put (o + "aux", oscDest (k, odAux));
            put (o + "fine", oscDest (k, odFine));   put (o + "semi", oscDest (k, odPitch)); put (o + "oct", oscDest (k, odPitch), wayOctaves);
            put (o + "filter", dOscFilter0 + k);
        }
        for (int k = 0; k < numPm; ++k)
        {
            const std::string p = "pm" + std::to_string (k + 1) + "_";
            put (p + "ratio", k == 0 ? dPm1Pitch : dPm2Pitch, wayTimesSemis);
            put (p + "level", k == 0 ? dPm1Level : dPm2Level);
        }
        for (int k = 0; k < numNoise; ++k)
        {
            const std::string n = "n" + std::to_string (k + 1) + "_";
            put (n + "level", k == 0 ? dNoise1Level : dNoise2Level);
            put (n + "color", k == 0 ? dNoise1Color : dNoise2Color);
            put (n + "pitch", k == 0 ? dNoise1Pitch : dNoise2Pitch);
        }
        for (int k = 0; k < numIns; ++k)
        {
            const std::string i = std::string ("ins") + (char) ('A' + k) + "_";
            put (i + "p1", insDest (k, 0));  put (i + "p2", insDest (k, 1));  put (i + "mix", insDest (k, 2));
        }
        put ("fil_cutoff", dCutoff, wayTimesOctaves);
        put ("fil_res", dRes);  put ("fil_third", dFilThird);  put ("fil_mix", dFilMix);  put ("fil_fm", dFilFm);
        put ("amp_level", dAmp, wayGain);
        put ("amp_pan", dPan);
        put ("feedback", dFeedback);
        put ("unidetune", dUniDetune);  put ("unispread", dUniSpread);  put ("unipos", dUniPos);
        for (int k = 0; k < numFx; ++k)
        {
            const std::string f = std::string ("fx") + (char) ('X' + k) + "_";
            put (f + "p1", fxDest (k, 0));  put (f + "p2", fxDest (k, 1));  put (f + "mix", fxDest (k, 2));
            put (f + "send", fxSendDest (k));
        }
        for (int k = 0; k < numMod; ++k) put ("mod" + std::to_string (k + 1) + "_rate", dModRate0 + k, wayTimesOctaves);
        put ("pitch", dPitch);
        put ("aux_level", dAuxLevel);
        return m;
    }();
    return t;
}

inline Target targetOf (const std::string& id)
{
    const auto& t = targets();
    const auto it = t.find (id);
    return it != t.end() ? it->second : Target {};
}

// the matrix destination a parameter has, or dNone
inline int destOfParam (const std::string& id)   { return targetOf (id).dest; }

// the way a destination meets its knob (every parameter of one destination meets it the same way, except the octave knob)
inline Way wayOf (const std::string& id)         { return targetOf (id).way; }

// where the knob would stand with `sum` (in the destination's units) added to `base` (in the parameter's units)
inline float applyDest (Way way, float sum, float base)
{
    switch (way)
    {
        case wayOctaves:      return base + sum / 12.0f;
        case wayTimesOctaves: return base * std::exp2 (sum);
        case wayTimesSemis:   return base * std::exp2 (sum / 12.0f);
        case wayGain:         return base * (1.0f + sum);
        case wayAdd:          break;
    }
    return base + sum;
}

// where the knob would stand with the source at +1 and the row's amount `amt`
inline float travelOf (int dst, Way way, float amt, float base)   { return applyDest (way, amt * destScale (dst), base); }

// the amount (-1..1, not limited here) that takes the knob from `base` to `target` with the source at +1
inline float amountForTravel (int dst, Way way, float base, float target)
{
    const float scale = destScale (dst);
    if (! (scale > 0.0f)) return 0.0f;
    float sum = 0.0f;
    switch (way)
    {
        case wayAdd:          sum = target - base;  break;
        case wayOctaves:      sum = (target - base) * 12.0f;  break;
        case wayTimesOctaves: sum = base > 0.0f && target > 0.0f ? std::log2 (target / base) : 0.0f;  break;
        case wayTimesSemis:   sum = base > 0.0f && target > 0.0f ? 12.0f * std::log2 (target / base) : 0.0f;  break;
        case wayGain:         sum = base > 0.0f ? target / base - 1.0f : 0.0f;  break;
    }
    return sum / scale;
}

// the same three, by parameter id
inline float travelOf (const std::string& id, float amt, float base)               { const auto t = targetOf (id);  return travelOf (t.dest, t.way, amt, base); }
inline float amountForTravel (const std::string& id, float base, float target)     { const auto t = targetOf (id);  return amountForTravel (t.dest, t.way, base, target); }

} // namespace skweepy::star::assign
