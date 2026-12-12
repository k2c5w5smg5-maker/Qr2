// Bittern: the plug-in's parameters (ids, ranges, the layout) and the binding that reads them into the engine's Params.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <string>
#include <vector>

#include "BassEngine.h"

namespace skweepy::bass
{

// each engine's parameters start with its prefix: "an_" analog, "wt_" wavetable, "fm_" FM
inline const char* enginePrefix (int k)           { static const char* p[] = { "an_", "wt_", "fm_" };  return p[k]; }
inline const char* engineName (int k)             { static const char* n[] = { "Analog", "Wavetable", "FM" };  return n[k]; }
inline juce::String bid (int k, const char* what) { return juce::String (enginePrefix (k)) + what; }

// menus (new entries are only ever appended)
inline const std::vector<std::string>& filterTypeNames()  { static const std::vector<std::string> n { "Ladder LP 24", "Ladder LP 12", "Low-pass 24", "Low-pass 12", "High-pass 24", "High-pass 12",
                                                                                         "Band-pass 12", "Band-pass 24", "Notch", "Comb +", "Comb -", "Vowel" }; return n; }
inline const std::vector<std::string>& lfoShapeNames()    { static const std::vector<std::string> n { "Sine", "Triangle", "Saw Up", "Saw Down", "Square", "Sample & Hold", "Smooth Random" }; return n; }
inline const std::vector<std::string>& lfoSyncNames()     { static const std::vector<std::string> n { "Free (Hz)", "2 bars", "1 bar", "1/2", "1/4", "1/4 T", "1/8 .", "1/8", "1/8 T", "1/16 .", "1/16", "1/16 T", "1/32" }; return n; }
inline double lfoSyncBeats (int i)                        { static const double b[] { 0, 8, 4, 2, 1, 2.0 / 3.0, 0.75, 0.5, 1.0 / 3.0, 0.375, 0.25, 1.0 / 6.0, 0.125 };  return i > 0 && i < 13 ? b[i] : 0.0; }
inline const std::vector<std::string>& distTypeNames()    { static const std::vector<std::string> n { "Tube", "Hard Clip", "Fold", "Bit Crush" }; return n; }
inline const std::vector<std::string>& ringModeNames()    { static const std::vector<std::string> n { "Follow Note", "Fixed Hz" }; return n; }
inline const std::vector<std::string>& analogWaveNames()  { static const std::vector<std::string> n { "Saw", "Square", "Triangle", "Sine" }; return n; }
inline const std::vector<std::string>& subWaveNames()     { static const std::vector<std::string> n { "Sine", "Square" }; return n; }
inline const std::vector<std::string>& subOctaveNames()   { static const std::vector<std::string> n { "-1 Oct", "-2 Oct" }; return n; }
inline const std::vector<std::string>& algorithmNames()   { static const std::vector<std::string> n { "Stack 2>1>C", "Pair 1+2>C", "Twin 1>C + 2", "Growl 1>C fb" }; return n; }
inline const std::vector<std::string>& carrierNames()     { static const std::vector<std::string> n { "0.5", "1", "2", "3" }; return n; }
inline float carrierRatio (int i)                         { static const float r[] { 0.5f, 1.0f, 2.0f, 3.0f };  return r[std::max (0, std::min (3, i))]; }
inline const std::vector<std::string>& dynamicsNames()    { static const std::vector<std::string> n { "Auto", "Breath", "Velocity" }; return n; }
inline const std::vector<std::string>& glideModeNames()   { static const std::vector<std::string> n { "Off", "Always", "Legato" }; return n; }
inline const std::vector<std::string>& wobbleRateNames()  { static const std::vector<std::string> n { "1/1", "1/2", "1/4", "1/4 T", "1/8", "1/8 T", "1/16", "1/16 T", "1/32" }; return n; }
inline double wobbleCyclesPerBeat (int i)                 { static const double c[] { 0.25, 0.5, 1.0, 1.5, 2.0, 3.0, 4.0, 6.0, 8.0 };  return c[std::max (0, std::min (8, i))]; }
inline const std::vector<std::string>& breathSourceNames(){ static const std::vector<std::string> n { "Auto", "CC2 Breath", "CC11 Expression", "CC7 Volume", "CC1 Mod Wheel", "CC74", "Aftertouch", "CC20" }; return n; }

inline const std::vector<std::string>& octaveShiftNames() { static const std::vector<std::string> n { "-1 Oct", "Off", "+1 Oct" }; return n; }

// ---- the envelopes' speed: how many times the shape plays in one bar (sync) or in one second (free) ------------------------------
inline constexpr int numSyncRates = 13;
inline float syncRateAt (int i)                           { static const float r[numSyncRates] { 0.125f, 0.25f, 0.5f, 1.0f, 2.0f, 3.0f, 4.0f, 6.0f, 8.0f, 12.0f, 16.0f, 24.0f, 32.0f };  return r[std::max (0, std::min (numSyncRates - 1, i))]; }
inline const char* syncRateName (int i)                   { static const char* n[numSyncRates] { "8 bars", "4 bars", "2 bars", "1 bar", "1/2", "1/2 T", "1/4", "1/4 T", "1/8", "1/8 T", "1/16", "1/16 T", "1/32" };  return n[std::max (0, std::min (numSyncRates - 1, i))]; }
inline int nearestSyncRate (float rate)
{
    int best = 0;  float bestD = 1.0e9f;
    for (int i = 0; i < numSyncRates; ++i) { const float d = std::abs (std::log (std::max (0.01f, rate) / syncRateAt (i)));  if (d < bestD) { bestD = d;  best = i; } }
    return best;
}
inline juce::String envId (int e, const char* what)       { return juce::String (envPrefix (e)) + what; }
// the envelope's speed parameter: the two pitch envelopes have a length in milliseconds ("dur"), the others a rate
inline juce::String envSpeedId (int e)                    { return envId (e, isPitchEnv (e) ? "dur" : "rate"); }

// every parameter of the performance layer (the twelve envelopes and what goes with them), in the order they were added
juce::StringArray performanceParameterIds();

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

class Binding
{
public:
    explicit Binding (juce::AudioProcessorValueTreeState& state);
    void read (Params& p) const;                                   // once per block, on the audio thread
    int breathSource() const                                       { return (int) val (breathSrc); }
    float bendRange() const                                        { return val (bendRng); }

private:
    using A = const std::atomic<float>*;
    float val (A a) const                                          { return a->load (std::memory_order_relaxed); }
    A get (const juce::String& id);

    juce::AudioProcessorValueTreeState& apvts;
    struct E
    {
        A on, level, oct, semi, fine;
        A ftype, cut, res, drive, fenv, key, fbreath, fa, fd, fs, fr, aa, ad, as, ar;
        A lshape, lrate, lsync, lretrig, lpitch, lcut, ltimb, lamp;
        A ron, rmode, rratio, rhz, rmix, don, dtype, ddrive, dtone, dmix, flon, flrate, fldepth, flfb, flmix;
        A shape, sweep, w2, pw, mix2, semi2, det2, sub, subwave, suboct, noise;
        A table, pos, posenv, posatt, posdec, voices, detune;
        A algo, cratio, r1, r2, i1, i2, fb, ienv, ia, id, is, ir;
    };
    std::array<E, numEngines> e {};
    A master, glide, gmode, octave, dyn, curve, modvib, breathSrc, bendRng, wobRate, wobFilter, wobMorph, wobGrit;
    struct V { A amt, att, rel, speed, drift, loop, ls, le; };
    std::array<V, numEnvs> ev {};
    A modDepth, modOffset, modSmooth, modContrast, seed, width, piAbs, pitchHold, pitchHoldMs, octShift, octRise, octFall, glideFall, glideMix,
      xHigh, xLow, xMix, xHighRatio, xLowRatio, bandRes, impColour, impOut, velSens, evSync;
};

} // namespace skweepy::bass
