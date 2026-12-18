// Kiwibird: the names and numbers shared by the engine, the plug-in and the editor (no JUCE needed).
#pragma once

#include <string>
#include <vector>

namespace skweepy::wt
{

inline constexpr int numOsc = 3, maxUnison = 16, maxVoices = 16, numEnv = 4, numLfo = 4, numMacro = 4, numSlots = 24, numFilters = 2;

// ---- warps (two per oscillator) -------------------------------------------------------------------------------------------
enum Warp { wOff = 0, wBendP, wBendM, wBendPM, wAsymP, wAsymM, wPwm, wSync, wMirror, wFlip, wQuantize, wFold, wFmSelf, wFmPrev, wAmPrev, wRmPrev, numWarps };
inline const std::vector<std::string>& warpNames()
{
    static const std::vector<std::string> n { "Off", "Bend +", "Bend -", "Bend +/-", "Asym +", "Asym -", "PWM", "Sync", "Mirror", "Flip", "Quantize", "Fold",
                                              "FM (self)", "FM (prev osc)", "AM (prev osc)", "RM (prev osc)" };
    return n;
}

// ---- filters ----------------------------------------------------------------------------------------------------------------
enum FilterKind { fLadder24 = 0, fLow12, fLow24, fLow6, fHigh12, fHigh24, fHigh6, fBand12, fBand24, fNotch, fPeak, fVowel, fCombP, fCombM, numFilterKinds };
inline const std::vector<std::string>& filterNames()
{
    static const std::vector<std::string> n { "Ladder LP 24", "Low-pass 12", "Low-pass 24", "Low-pass 6", "High-pass 12", "High-pass 24", "High-pass 6", "Band-pass 12",
                                              "Band-pass 24", "Notch", "Peak", "Vowel", "Comb +", "Comb -" };
    return n;
}

// ---- noise and the bass oscillator -----------------------------------------------------------------------------------------
inline const std::vector<std::string>& noiseNames()       { static const std::vector<std::string> n { "White", "Pink", "Brown" }; return n; }
enum BassShape { bsSine = 0, bsTriangle, bsSaw, bsSquare, bsPulse, bsSineOct, bsReese, numBassShapes };
inline const std::vector<std::string>& bassShapeNames()   { static const std::vector<std::string> n { "Sine", "Triangle", "Saw", "Square", "Pulse 25%", "Sine + Octave", "Reese" }; return n; }
inline const std::vector<std::string>& bassPriorityNames(){ static const std::vector<std::string> n { "Last note", "Lowest note" }; return n; }

// ---- LFOs -------------------------------------------------------------------------------------------------------------------
enum LfoShape { lsSine = 0, lsTriangle, lsSawUp, lsSawDown, lsSquare, lsRandom, lsSmoothRandom, numLfoShapes };
inline const std::vector<std::string>& lfoShapeNames() { static const std::vector<std::string> n { "Sine", "Triangle", "Saw Up", "Saw Down", "Square", "Random", "Smooth Random" }; return n; }
inline const std::vector<std::string>& lfoModeNames()  { static const std::vector<std::string> n { "Free", "Retrigger", "One-shot" }; return n; }
inline const std::vector<std::string>& lfoSyncNames()
{
    static const std::vector<std::string> n { "Free (Hz)", "8 bars", "4 bars", "2 bars", "1 bar", "1/2", "1/4", "1/8", "1/16", "1/32", "1/2 T", "1/4 T", "1/8 T", "1/16 T",
                                              "1/2 .", "1/4 .", "1/8 .", "1/16 ." };
    return n;
}
inline double lfoSyncBeats (int sync)          // length of one cycle in quarter notes; 0 = free
{
    static constexpr double beats[] = { 0.0, 32.0, 16.0, 8.0, 4.0, 2.0, 1.0, 0.5, 0.25, 0.125, 4.0 / 3.0, 2.0 / 3.0, 1.0 / 3.0, 1.0 / 6.0, 3.0, 1.5, 0.75, 0.375 };
    return sync >= 0 && sync < (int) (sizeof (beats) / sizeof (beats[0])) ? beats[sync] : 0.0;
}

// ---- modulation sources and destinations -------------------------------------------------------------------------------------
enum Source { sNone = 0, sEnv1, sEnv2, sEnv3, sEnv4, sLfo1, sLfo2, sLfo3, sLfo4, sMacro1, sMacro2, sMacro3, sMacro4, sVelocity, sKey, sModWheel, sBend, sAftertouch,
              sRandom, numSources };
inline const std::vector<std::string>& sourceNames()
{
    static const std::vector<std::string> n { "None", "Env 1", "Env 2", "Env 3", "Env 4", "LFO 1", "LFO 2", "LFO 3", "LFO 4", "Macro 1", "Macro 2", "Macro 3", "Macro 4",
                                              "Velocity", "Key", "Mod Wheel", "Pitch Bend", "Aftertouch", "Random" };
    return n;
}
inline bool sourceIsBipolar (int s)            { return (s >= sLfo1 && s <= sLfo4) || s == sKey || s == sBend || s == sRandom; }

// destination layout: 0 none, 1 master, 2 pitch (all), 3.. per oscillator (10 each), noise, filters (4 each), LFO rates, bass
enum OscDest { odLevel = 0, odPan, odPitch, odFine, odPos, odWarp1, odWarp2, odDetune, odBlend, odSpread, numOscDests };
inline constexpr int dNone = 0, dMaster = 1, dPitchAll = 2, dOsc0 = 3, dNoise = dOsc0 + numOsc * numOscDests, dFilt0 = dNoise + 1, dLfoRate0 = dFilt0 + numFilters * 4,
                     dBassLevel = dLfoRate0 + numLfo, dBassPitch = dBassLevel + 1, dBassDrive = dBassPitch + 1, numDests = dBassDrive + 1;
inline constexpr int oscDest (int osc, int which)   { return dOsc0 + osc * numOscDests + which; }
inline constexpr int filterDest (int f, int which)  { return dFilt0 + f * 4 + which; }          // which: 0 cutoff, 1 res, 2 drive, 3 mix
inline const std::vector<std::string>& destNames()
{
    static const std::vector<std::string> n = []
    {
        std::vector<std::string> v { "None", "Master Volume", "Pitch (all)" };
        const char* osc[] = { "A", "B", "C" }; const char* what[] = { "Level", "Pan", "Pitch", "Fine", "Position", "Warp 1", "Warp 2", "Detune", "Blend", "Spread" };
        for (auto* o : osc) for (auto* w : what) v.push_back (std::string ("Osc ") + o + " " + w);
        v.push_back ("Noise Level");
        const char* f[] = { "Cutoff", "Resonance", "Drive", "Mix" };
        for (int i = 1; i <= numFilters; ++i) for (auto* w : f) v.push_back ("Filter " + std::to_string (i) + " " + w);
        for (int i = 1; i <= numLfo; ++i) v.push_back ("LFO " + std::to_string (i) + " Rate");
        v.push_back ("Bass Level"); v.push_back ("Bass Pitch"); v.push_back ("Bass Drive");
        return v;
    }();
    return n;
}
// how much one unit of (source x amount) moves each destination, in the destination's own units
inline float destScale (int d)
{
    if (d == dPitchAll) return 24.0f;                                 // semitones
    if (d >= dOsc0 && d < dNoise)
    {
        const int w = (d - dOsc0) % numOscDests;
        return w == odPitch ? 24.0f : w == odFine ? 100.0f : 1.0f;    // semitones, cents, else 0..1
    }
    if (d >= dFilt0 && d < dLfoRate0) return (d - dFilt0) % 4 == 0 ? 7.0f : 1.0f;      // cutoff in octaves
    if (d >= dLfoRate0 && d < dBassLevel) return 4.0f;                // LFO rate in octaves
    if (d == dBassPitch) return 24.0f;
    return 1.0f;
}

// ---- the effects rack (after the voices, in this order: distortion, chorus, phaser, flanger, EQ, compressor, delay, reverb) ----
inline const std::vector<std::string>& distTypeNames()    { static const std::vector<std::string> n { "Tube", "Soft Clip", "Hard Clip", "Diode", "Fold", "Bit Crush", "Downsample" }; return n; }
inline const std::vector<std::string>& delaySyncNames()   { static const std::vector<std::string> n { "Off (ms)", "1/32", "1/16", "1/16 T", "1/16.", "1/8", "1/8 T", "1/8.", "1/4", "1/4 T", "1/4.", "1/2" }; return n; }
inline double delaySyncBeats (int i)                      { static const double b[] { 0.0, 0.125, 0.25, 1.0 / 6.0, 0.375, 0.5, 1.0 / 3.0, 0.75, 1.0, 2.0 / 3.0, 1.5, 2.0 }; return i > 0 && i < 12 ? b[i] : 0.0; }
inline const std::vector<std::string>& voiceModeNames()  { static const std::vector<std::string> n { "Poly", "Mono", "Legato" }; return n; }
inline const std::vector<std::string>& glideModeNames()  { static const std::vector<std::string> n { "Off", "Always", "Legato only" }; return n; }
// a wind controller (NuRAD, EWI). Auto: its way of playing switches on when its breath is found. Off: never. On: always, the synth waits for breath.
enum WindMode { windAuto = 0, windOff, windOn };
inline const std::vector<std::string>& windModeNames()   { static const std::vector<std::string> n { "Auto", "Off", "On" }; return n; }

} // namespace skweepy::wt
