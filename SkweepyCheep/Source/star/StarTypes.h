// Magpipes: the names and numbers every part of the synth shares.
#pragma once

#include <string>
#include <vector>

#include "../wt/WtTypes.h"

namespace skweepy::star
{

inline constexpr int numWt = 8, numWtFirst = 2, numPm = 2, numNoise = 2, numIns = 3, numFx = 3, numMod = 8, numPerf = 3, numTrack = 4, numMacro = 16, numSlots = 32;
inline constexpr int maxVoices = 16, maxUnison = 8, perfPatterns = 12, perfSteps = 16, trackPoints = 5;

using StrList = std::vector<std::string>;

// ---- the wavetable oscillators: ten ways to read a table, each with two controls ---------------------------------------------
enum OscMode { omStandard = 0, omBend, omMirror, omSync, omWrap, omFormant, omFracture, omBeast, omRandom, omJitter, numOscModes };
inline const StrList& oscModeNames()   { static const StrList n { "Standard", "Bend", "Mirror", "Sync", "Wrap", "Formant", "Fracture", "Beast", "Random", "Jitter" }; return n; }
// what the two mode controls do, for the screen
inline const char* oscModeLabel (int mode, int which)
{
    static const char* l[numOscModes][2] = { { "Skew", "Soften" }, { "Bend", "Both Sides" }, { "Mirror", "Pivot" }, { "Ratio", "Window" }, { "Gain", "Fold" },
                                             { "Formant", "Repeat" }, { "Steps", "Ghost" }, { "Drive", "Flavour" }, { "Amount", "Smooth" }, { "Jitter", "Flutter" } };
    return l[mode < 0 || mode >= numOscModes ? 0 : mode][which & 1];
}
// the aux bus: one more thing that can modulate the phase of either wavetable oscillator
// (oscillators 3 to 8 and what came with them are at the end, so that older projects keep their meaning)
inline const StrList& auxNames()       { static const StrList n { "Osc 1", "Osc 2", "Noise 1", "Insert A", "Insert B", "Insert C", "Filter", "Voice Out",
                                                                    "Osc 3", "Osc 4", "Osc 5", "Osc 6", "Osc 7", "Osc 8", "Noise 2", "Mod Audio 1", "Mod Audio 2" }; return n; }
inline constexpr int numAux = 17, auxNoise1 = 2, auxInsA = 3, auxFilter = 6, auxOut = 7, auxNoise2 = 14, auxModAudio = 15;
inline constexpr int auxOfOsc (int osc)  { return osc < numWtFirst ? osc : 6 + osc; }

// ---- noise ---------------------------------------------------------------------------------------------------------------------
enum NoiseType { ntWhite = 0, ntPink, ntBrown, ntViolet, ntDigital, ntCrackle, ntMetal, ntWind, ntHiss, ntRumble, ntStatic, ntGeiger, ntRecorded, numNoiseTypes };   // Recorded: the air of a recording (MAKE WAVETABLE, Full)
inline const StrList& noiseNames()     { static const StrList n { "White", "Pink", "Brown", "Violet", "Digital", "Crackle", "Metal", "Wind", "Hiss", "Rumble", "Static", "Geiger", "Recorded" }; return n; }

// ---- the phase-modulation oscillators: the shape of the wave that pushes the phase ------------------------------------------------
enum PmShape { pmSine = 0, pmTriangle, numPmShapes };
inline const StrList& pmShapeNames()   { static const StrList n { "Sine", "Triangle" }; return n; }

// ---- the three insert slots ----------------------------------------------------------------------------------------------------
enum InsType { itOff = 0, itOsc, itPhase, itCrush, itDist, itFold, itShift, itRing, itHold, itComb, itUtil, itAnima, numInsTypes };
inline const StrList& insNames()       { static const StrList n { "Off", "Oscillator", "Phase Mod", "Bit Crusher", "Distortion", "Wavefolder", "Freq Shifter", "Ring Mod",
                                                                    "Sample & Hold", "Track Delay", "Utility", "Anima" }; return n; }
inline const char* insLabel (int type, int which)
{
    static const char* l[numInsTypes][2] = { { "-", "-" }, { "Pitch", "Shape" }, { "Pitch", "Depth" }, { "Rate", "Bits" }, { "Drive", "Type" }, { "Fold", "Bias" },
                                             { "Shift", "Feedback" }, { "Pitch", "AM / Ring" }, { "Rate", "Smooth" }, { "Pitch", "Feedback" }, { "Low Cut", "High Cut" }, { "Stretch", "Ring Time" } };
    return l[type < 0 || type >= numInsTypes ? 0 : type][which & 1];
}
// each slot's Mode: a choice inside the type (added later; mode 0 is how the type always sounded). A type with one mode ignores it.
inline constexpr int numInsModes = 4;
inline int insModeCount (int type)     { return type == itPhase || type == itDist || type == itFold ? numInsModes : 1; }
inline const char* insModeName (int type, int mode)
{
    if (mode < 0 || mode >= insModeCount (type)) mode = 0;
    switch (type)
    {
        case itPhase: { static const char* n[] = { "Into Sine", "By PM 1", "By PM 2", "By Aux" };  return n[mode]; }    // what moves the phase of what
        case itDist:  { static const char* n[] = { "Classic", "Warm", "Digital", "Fuzz" };  return n[mode]; }           // four families of four shapes
        case itFold:  { static const char* n[] = { "Sine", "Triangle", "Wrap", "One Side" };  return n[mode]; }        // the shape of the fold
        default:      return "Normal";
    }
}

// ---- the filter: nine types, each with up to six modes and a third control ---------------------------------------------------
enum FilType { ftLadder = 0, ftMono, ftComb, ftCreak, ftVowel, ftScanner, ftSvf, ftSvfPar, ftSvfSer, numFilTypes };
inline const StrList& filNames()       { static const StrList n { "Ladder", "Mono Ladder", "Comb", "Creak", "Vowel", "Scanner", "SVF", "SVF Parallel", "SVF Serial" }; return n; }
inline constexpr int numFilModes = 6;
inline const char* filModeName (int type, int mode)
{
    static const char* l[numFilTypes][numFilModes] = {
        { "LP 24", "LP 18", "LP 12", "LP 6", "BP", "HP" },
        { "MM 24", "LP 12", "BP", "HP", "MM 24", "MM 24" },
        { "Positive", "Negative", "Positive", "Negative", "Positive", "Negative" },
        { "Dry", "Wet", "Dry", "Wet", "Dry", "Wet" },
        { "Chest", "Head", "Chest", "Head", "Chest", "Head" },
        { "12 dB", "24 dB", "12 dB", "24 dB", "12 dB", "24 dB" },
        { "LP 12", "LP 24", "BP 12", "HP 12", "HP 24", "Notch" },
        { "LP + LP", "BP + BP", "LP + HP", "HP + HP", "LP + BP", "Notch x2" },
        { "LP > LP", "BP > BP", "HP > LP", "HP > HP", "LP > BP", "Notch x2" } };
    return l[type < 0 || type >= numFilTypes ? 0 : type][mode < 0 || mode >= numFilModes ? 0 : mode];
}
inline int filModeCount (int type)     { static const int c[numFilTypes] = { 6, 4, 2, 2, 2, 2, 6, 6, 6 }; return c[type < 0 || type >= numFilTypes ? 0 : type]; }
inline const char* filThirdLabel (int type)
{
    static const char* l[numFilTypes] = { "Drive", "Drive", "Damping", "Spread", "Throat", "Scan", "Drive", "Spread", "Spread" };
    return l[type < 0 || type >= numFilTypes ? 0 : type];
}

// ---- signal flow -----------------------------------------------------------------------------------------------------------------
// In the two layouts that split the oscillators, the odd ones (1, 3, 5, 7) take the first path and the even ones the second.
enum Route { rSerial = 0, rInsFirst, rFilterFirst, rSplit, rParallel, rDual, rCustom, numRoutes };
inline const StrList& routeNames()     { static const StrList n { "A > B > Filter > C", "A > B > C > Filter", "Filter > A > B > C", "Odd Oscs > A, Even > B, > Filter > C",
                                                                    "A | B | Filter, > C", "Odd Oscs > A > Filter, Even > B, > C", "Custom (patch it yourself)" }; return n; }

// the custom layout: every input (the three inserts, the filter, the feedback send and the output) takes any mix of these outputs
enum RouteSrc { rsOsc1 = 0, rsNoise1 = numWt, rsNoise2, rsInsA, rsInsB, rsInsC, rsFilter, rsFeedback, rsMod1, rsMod2, numRouteSrcs };
enum RouteDst { rdInsA = 0, rdInsB, rdInsC, rdFilter, rdFeedback, rdOut, numRouteDsts };
inline const StrList& routeSrcNames()
{
    static const StrList n { "Osc 1", "Osc 2", "Osc 3", "Osc 4", "Osc 5", "Osc 6", "Osc 7", "Osc 8", "Noise 1", "Noise 2", "Insert A", "Insert B", "Insert C", "Filter", "Feedback", "Mod Audio 1", "Mod Audio 2" };
    return n;
}
inline const StrList& routeDstNames()  { static const StrList n { "Insert A", "Insert B", "Insert C", "Filter", "Feedback", "Output" }; return n; }
inline constexpr int routeAllSources = (1 << rsNoise2 << 1) - 1;                          // every oscillator and both noises
// the custom layout starts as A > B > Filter > C, with the feedback taken after the filter
inline constexpr int routeDefault (int dst)
{
    return dst == rdInsA ? (routeAllSources | (1 << rsFeedback)) : dst == rdInsB ? (1 << rsInsA) : dst == rdFilter ? (1 << rsInsB) : dst == rdInsC ? (1 << rsFilter)
         : dst == rdFeedback ? (1 << rsFilter) : (1 << rsInsC);
}
inline const StrList& fbTapNames()     { static const StrList n { "After Filter", "After Inserts", "Voice Out" }; return n; }

// ---- the three stereo effects ------------------------------------------------------------------------------------------------------
// (Stereo Ring came later: it is last, so a saved effect number keeps its meaning)
enum FxType { fxOff = 0, fxDimension, fxEq, fxFlanger, fxNonlinear, fxPhaser, fxChorus, fxReverb, fxDelay, fxExpander, fxRing, numFxTypes };
inline const StrList& fxNames()        { static const StrList n { "Off", "Dimension", "Equalizer", "Flanger", "Nonlinear Lab", "Phaser", "Quad Chorus", "Reverb", "Stereo Delay", "Stereo Expander", "Stereo Ring" }; return n; }
// the names of an effect's five controls (the fourth and fifth were added later: "-" where a type has no use for them)
inline const char* fxLabel (int type, int which)
{
    static const char* l[numFxTypes][5] = { { "-", "-", "-", "-", "-" }, { "Size", "Depth", "Tone", "-", "-" }, { "Low", "Mid", "High", "-", "-" }, { "Rate", "Depth", "Feedback", "-", "-" },
                                            { "Drive", "Type", "Tone", "-", "-" }, { "Rate", "Depth", "Feedback", "-", "-" }, { "Rate", "Depth", "Spread", "-", "-" },
                                            { "Size", "Damping", "Pre-delay", "Decay", "Early" }, { "Time", "Feedback", "Tone", "Free Time", "Spread" }, { "Width", "Bass Mono", "Haas", "-", "-" },
                                            { "Freq", "Spread", "Shape", "-", "-" } };
    return l[type < 0 || type >= numFxTypes ? 0 : type][which < 0 || which > 4 ? 0 : which];
}
// each slot's Mode (added later; mode 0 is how the type always sounded). A type with one mode ignores it.
inline constexpr int numFxModes = 4;
inline int fxModeCount (int type)      { return type == fxReverb || type == fxDelay ? numFxModes : 1; }
inline const char* fxModeName (int type, int mode)
{
    if (mode < 0 || mode >= fxModeCount (type)) mode = 0;
    switch (type)
    {
        case fxReverb: { static const char* n[] = { "Room", "Hall", "Plate", "Cloud" };  return n[mode]; }                                   // the reverb's character
        case fxDelay:  { static const char* n[] = { "Ping-Pong", "Ping-Pong Free", "Straight", "Straight Free" };  return n[mode]; }        // Free: Free Time, not the tempo
        default:       return "Normal";
    }
}
// a send and a return (added later): the reverb and the delay add their wet sound to the dry one, so Mix is their return, and
// Send is how much of the sound goes into them (100 % is how they always sounded). The other types blend dry and wet and have no send.
inline bool fxHasSend (int type)       { return type == fxReverb || type == fxDelay; }
inline const char* fxMixLabel (int type)   { return fxHasSend (type) ? "Return" : "Mix"; }
inline const StrList& fxRouteNames()   { static const StrList n { "X > Y > Z", "X | Y, > Z", "X | Y | Z" }; return n; }

// ---- modulators ------------------------------------------------------------------------------------------------------------------
enum ModType { mtEnv = 0, mtExciter, mtLfo, mtRandom, mtSwitcher, numModTypes };
inline const StrList& modTypeNames()   { static const StrList n { "Envelope", "Exciter", "LFO", "Random LFO", "Switcher LFO" }; return n; }
// what starts and ends an envelope. Gate: it holds at the sustain level while the key is down. One Shot: it runs through
// to the end of the decay, holds for its second hold, then lets go, whatever the key does. Loop: attack and decay again and
// again while the key is down. (An Exciter is always a one shot.)
enum ModTrig { mtrGate = 0, mtrOneShot, mtrLoop, numModTrigs };
inline const StrList& modTrigNames()   { static const StrList n { "Gate", "One Shot", "Loop" }; return n; }
inline const StrList& perfRateNames()  { static const StrList n { "1/32", "1/16 T", "1/16", "1/8 T", "1/8", "1/4 T", "1/4", "1/2", "1 bar" }; return n; }
inline double perfRateBeats (int i)    { static const double b[] { 0.125, 1.0 / 6.0, 0.25, 1.0 / 3.0, 0.5, 2.0 / 3.0, 1.0, 2.0, 4.0 }; return i >= 0 && i < 9 ? b[i] : 0.25; }
inline const StrList& perfTrigNames()  { static const StrList n { "Song", "Note", "Free" }; return n; }
inline const StrList& remoteNames()    { static const StrList n { "Off", "C-1", "C0", "C1", "C2" }; return n; }       // the octave whose 12 keys choose the performers' pattern
inline int remoteBase (int i)          { return i <= 0 ? -1 : 12 * i; }                                                // MIDI note of that C (C-1 = 12 here, where middle C is C3 = 60)

// ---- voices ------------------------------------------------------------------------------------------------------------------------
inline const StrList& harmonyNames()   { static const StrList n { "Off", "Octaves", "Fifths", "Major", "Minor", "Sus 4", "Minor 7", "Major 7", "Dominant 7", "Minor 9", "Fourths", "Sub + Fifth" }; return n; }
inline const int* harmonySteps (int h)
{
    static const int t[12][maxUnison] = { { 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 12, -12, 24, 0, 12, -12, 24 }, { 0, 7, 12, 19, -12, -5, 24, 0 }, { 0, 4, 7, 12, 16, 19, -12, 24 },
                                          { 0, 3, 7, 12, 15, 19, -12, 24 }, { 0, 5, 7, 12, 17, 19, -12, 24 }, { 0, 3, 7, 10, 12, 15, 19, 22 }, { 0, 4, 7, 11, 12, 16, 19, 23 },
                                          { 0, 4, 7, 10, 12, 16, 19, 22 }, { 0, 3, 7, 10, 14, 12, 15, 19 }, { 0, 5, 10, 15, 20, -7, 12, 17 }, { 0, -12, 7, 12, -5, 19, 0, -12 } };
    return t[h < 0 || h > 11 ? 0 : h];
}
inline const StrList& windNames()      { static const StrList n { "Auto", "Off", "On" }; return n; }

// ---- modulation sources and destinations ---------------------------------------------------------------------------------------------
enum Source { sNone = 0, sAmpEnv, sMod1, sPerf1 = sMod1 + numMod, sTrack1 = sPerf1 + numPerf, sMacro1 = sTrack1 + numTrack, sVelocity = sMacro1 + numMacro,
              sKey, sModWheel, sBend, sAftertouch, sBreath, sRandom1, sRandom2, numSources };
inline const StrList& sourceNames()
{
    static const StrList n = []
    {
        StrList v { "None", "Amp Env" };
        for (int i = 1; i <= numMod; ++i) v.push_back ("Mod " + std::to_string (i));
        for (int i = 1; i <= numPerf; ++i) v.push_back ("Performer " + std::to_string (i));
        for (int i = 1; i <= numTrack; ++i) v.push_back ("Tracker " + std::to_string (i));
        for (int i = 1; i <= numMacro; ++i) v.push_back ("Macro " + std::to_string (i));
        for (auto* s : { "Velocity", "Key", "Mod Wheel", "Pitch Bend", "Aftertouch", "Breath", "Random 1", "Random 2" }) v.push_back (s);
        return v;
    }();
    return n;
}
// tracker inputs (a short list of the plain performance sources)
inline const StrList& trackSrcNames()  { static const StrList n { "Key", "Velocity", "Mod Wheel", "Aftertouch", "Breath", "Pitch Bend", "Random", "Macro 1", "Macro 2", "Macro 3", "Macro 4" }; return n; }

enum OscDest { odPitch = 0, odFine, odPos, odA, odB, odLevel, odPan, odPm1, odPm2, odAux, numOscDests };
enum Dest { dNone = 0, dPitch, dOsc0, dPm1Pitch = dOsc0 + numWtFirst * numOscDests, dPm1Level, dPm2Pitch, dPm2Level, dNoise1Level, dNoise1Color, dNoise2Level, dNoise2Color,
            dIns0, dCutoff = dIns0 + numIns * 3, dRes, dFilThird, dFilMix, dAmp, dPan, dFeedback, dUniDetune, dUniSpread, dFx0, dModRate0 = dFx0 + numFx * 3,
            dOscMore0 = dModRate0 + numMod,                                                   // oscillators 3 to 8: added later, so they come after everything older
            dUniPos = dOscMore0 + (numWt - numWtFirst) * numOscDests, dFilFm,
            dOscFilter0,                                                                      // added later again: each oscillator's own filter (1 to 8),
            dNoise1Pitch = dOscFilter0 + numWt, dNoise2Pitch, dAuxLevel,                      // each noise's pitch and the overall aux amount
            dFxSend0,                                                                         // added later again: each effect's send (X, Y, Z)
            numDests = dFxSend0 + numFx };
inline constexpr int oscDest (int osc, int which)  { return (osc < numWtFirst ? dOsc0 + osc * numOscDests : dOscMore0 + (osc - numWtFirst) * numOscDests) + which; }
inline constexpr int insDest (int slot, int which) { return dIns0 + slot * 3 + which; }          // 0 first control, 1 second, 2 mix
inline constexpr int fxDest (int slot, int which)  { return dFx0 + slot * 3 + which; }           // 0 first control, 1 second, 2 mix
inline constexpr int fxSendDest (int slot)         { return dFxSend0 + slot; }                    // how much goes into a reverb or a delay
inline const StrList& destNames()
{
    static const StrList n = []
    {
        StrList v { "None", "Pitch (all)" };
        const char* what[] = { "Pitch", "Fine", "Position", "Mode A", "Mode B", "Level", "Pan", "PM 1 Depth", "PM 2 Depth", "Aux Depth" };
        for (int o = 1; o <= numWtFirst; ++o) for (auto* w : what) v.push_back ("Osc " + std::to_string (o) + " " + w);
        for (auto* s : { "PM 1 Pitch", "PM 1 Level", "PM 2 Pitch", "PM 2 Level", "Noise 1 Level", "Noise 1 Colour", "Noise 2 Level", "Noise 2 Colour" }) v.push_back (s);
        const char* ins[] = { "A", "B", "C" };  const char* iw[] = { "Control 1", "Control 2", "Mix" };
        for (auto* i : ins) for (auto* w : iw) v.push_back (std::string ("Insert ") + i + " " + w);
        for (auto* s : { "Filter Cutoff", "Filter Resonance", "Filter Third", "Filter Mix", "Amp Level", "Pan", "Feedback", "Unison Detune", "Unison Spread" }) v.push_back (s);
        const char* fx[] = { "X", "Y", "Z" };
        for (auto* f : fx) for (auto* w : iw) v.push_back (std::string ("FX ") + f + " " + w);
        for (int i = 1; i <= numMod; ++i) v.push_back ("Mod " + std::to_string (i) + " Rate");
        for (int o = numWtFirst + 1; o <= numWt; ++o) for (auto* w : what) v.push_back ("Osc " + std::to_string (o) + " " + w);
        for (auto* s : { "Unison Position Spread", "Filter FM" }) v.push_back (s);
        for (int o = 1; o <= numWt; ++o) v.push_back ("Osc " + std::to_string (o) + " Filter");
        for (auto* s : { "Noise 1 Pitch", "Noise 2 Pitch", "Aux Level" }) v.push_back (s);
        for (auto* f : fx) v.push_back (std::string ("FX ") + f + " Send");
        return v;
    }();
    return n;
}
// how far one unit of (source x amount) moves each destination, in the destination's own units
inline float destScale (int d)
{
    if (d == dPitch || d == dPm1Pitch || d == dPm2Pitch || d == dNoise1Pitch || d == dNoise2Pitch) return 24.0f;   // semitones
    if ((d >= dOsc0 && d < dPm1Pitch) || (d >= dOscMore0 && d < dUniPos))
    {
        const int w = (d - (d < dPm1Pitch ? (int) dOsc0 : (int) dOscMore0)) % numOscDests;
        return w == odPitch ? 24.0f : w == odFine ? 100.0f : 1.0f;                         // semitones, cents, else 0..1
    }
    if (d == dCutoff) return 8.0f;                                                         // octaves
    if (d >= dModRate0 && d < dOscMore0) return 4.0f;                                                       // octaves
    return 1.0f;
}

} // namespace skweepy::star
