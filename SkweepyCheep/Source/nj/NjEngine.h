// Nightjar (placeholder name): an FM synth with the feature set of the classic 8-operator FM workstations.
//   Six FM operators A-F (32 waveforms each, ratio or fixed frequency, their own multi-point envelope, key and velocity scaling),
//   operator X (a saturator with a noise source), operator Z (two multimode filters), all wired by an 8 x 8 matrix in which any
//   operator can modulate any other or itself; a pitch envelope, a modulation envelope, two LFOs, a 12-slot modulation matrix,
//   an arpeggiator with a 32-step pattern, unison, glide, analog drift, the easy macros, and eight effect slots (Lyrebird's units).
//   Envelopes have up to 16 points and can follow the host's tempo; each operator has a drawn key-level curve as well as the
//   DX7-style break-point scaling.
//   A wind controller (NuRAD, EWI) plays it as one legato line with breath for loudness: see "a wind controller" in Engine.
// Plain C++, no JUCE; nothing allocated while playing.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include "../lyre/LyreSlot.h"

namespace skweepy::nj
{
constexpr int numOps = 8, numFm = 6, opX = 6, opZ = 7;
constexpr int envPoints = 16, envPointsV1 = 8, numEnvs = numOps + 2, envPitch = numOps, envMod = numOps + 1;
constexpr int numLfos = 2, numModSlots = 12, arpSteps = 32, arpStepsV1 = 16, numFx = 8, numFxV1 = 4, maxVoices = 32, numWaves = 32, tableSize = 2048;
constexpr float pi = 3.14159265358979f, twoPi = 6.28318530717959f;
// (the V1 counts are what the first version had: its parameters keep their places in the table, the rest come at the end)

// the key-level curve: a level offset in dB at each of these keys (24 to 96: C0 to C6 as the keyboard names them, middle C is C3),
// straight lines between, flat beyond the ends
constexpr int numKeyPoints = 7;
constexpr std::array<int, numKeyPoints> keyCurveKeys { 24, 36, 48, 60, 72, 84, 96 };
constexpr float keyCurveLo = -30.0f, keyCurveHi = 12.0f;
inline float keyCurveDb (const std::array<float, numKeyPoints>& c, float note)
{
    if (note <= (float) keyCurveKeys[0]) return c[0];
    for (int i = 1; i < numKeyPoints; ++i)
        if (note < (float) keyCurveKeys[(size_t) i])
        {
            const float x = (note - (float) keyCurveKeys[(size_t) i - 1]) / (float) (keyCurveKeys[(size_t) i] - keyCurveKeys[(size_t) i - 1]);
            return c[(size_t) i - 1] + (c[(size_t) i] - c[(size_t) i - 1]) * x;
        }
    return c[numKeyPoints - 1];
}

inline const char* opName (int i)   { static const char* n[] = { "A", "B", "C", "D", "E", "F", "X", "Z" };  return n[std::clamp (i, 0, numOps - 1)]; }

inline const std::array<const char*, numWaves>& waveNames()
{
    static const std::array<const char*, numWaves> n { "Sine", "Sine Squared", "Half Sine", "Abs Sine", "Quarter Sine", "Alternating Sine", "Camel",
        "Triangle", "Saw", "Square", "Pulse 25", "Pulse 12", "Sine + 2nd", "Sine + 3rd", "Sine 1-2-3", "Organ 1-2-4", "Organ 16-8-5",
        "Odd 1-3-5", "Even 2-4", "Bright 1-8", "Formant 3", "Formant 5", "Soft Saw", "Soft Square", "Soft Triangle", "Folded Sine",
        "Hollow 1-3-7", "Bell 1-4-9", "Noise Loop", "Sync 2.5", "Skewed Sine", "Steps 8" };
    return n;
}

// ---- the 32 waveforms, built once ----------------------------------------------------------------------------------------------------
struct Waves
{
    std::array<std::array<float, tableSize + 1>, numWaves> t {};
    Waves()
    {
        auto additive = [] (std::array<float, tableSize + 1>& w, std::initializer_list<std::pair<int, float>> h)
        {
            for (int i = 0; i < tableSize; ++i)
            {
                double s = 0;  const double x = (double) i / tableSize;
                for (auto& [k, a] : h) s += a * std::sin (2.0 * 3.141592653589793 * k * x);
                w[(size_t) i] = (float) s;
            }
        };
        auto series = [] (std::array<float, tableSize + 1>& w, int count, auto amp)
        {
            for (int i = 0; i < tableSize; ++i)
            {
                double s = 0;  const double x = (double) i / tableSize;
                for (int k = 1; k <= count; ++k) s += amp (k) * std::sin (2.0 * 3.141592653589793 * k * x);
                w[(size_t) i] = (float) s;
            }
        };
        uint32_t seed = 12345;
        for (int i = 0; i < tableSize; ++i)
        {
            const double x = (double) i / tableSize, s = std::sin (2.0 * 3.141592653589793 * x);
            t[0][(size_t) i]  = (float) s;
            t[1][(size_t) i]  = (float) (s >= 0 ? s * s : -s * s);
            t[2][(size_t) i]  = (float) (x < 0.5 ? s : 0.0);
            t[3][(size_t) i]  = (float) std::abs (s);
            t[4][(size_t) i]  = (float) ((x < 0.25 || (x >= 0.5 && x < 0.75)) ? std::abs (s) : 0.0);
            t[5][(size_t) i]  = (float) (x < 0.5 ? std::sin (4.0 * 3.141592653589793 * x) : 0.0);
            t[6][(size_t) i]  = (float) (x < 0.5 ? std::abs (std::sin (4.0 * 3.141592653589793 * x)) : 0.0);
            t[7][(size_t) i]  = (float) (x < 0.25 ? 4 * x : (x < 0.75 ? 2 - 4 * x : 4 * x - 4));
            t[25][(size_t) i] = (float) std::sin (2.4 * s);
            t[29][(size_t) i] = (float) (std::sin (2.0 * 3.141592653589793 * 2.5 * x) * (1.0 - x));
            t[30][(size_t) i] = (float) std::sin (2.0 * 3.141592653589793 * (x < 0.3 ? x / 0.6 : 0.5 + (x - 0.3) / 1.4));
            t[31][(size_t) i] = (float) (std::floor (s * 4.0 + 0.5) / 4.0);
            seed = seed * 1664525u + 1013904223u;
            t[28][(size_t) i] = (float) ((seed >> 9) * (1.0 / 4194304.0) - 1.0);
        }
        series (t[8], 32, [] (int k) { return 1.0 / k; });
        series (t[9], 32, [] (int k) { return (k % 2) ? 1.0 / k : 0.0; });
        series (t[10], 32, [] (int k) { return std::sin (3.141592653589793 * k * 0.25) / k; });
        series (t[11], 32, [] (int k) { return std::sin (3.141592653589793 * k * 0.125) / k; });
        additive (t[12], { { 1, 1.0f }, { 2, 0.5f } });
        additive (t[13], { { 1, 1.0f }, { 3, 0.5f } });
        additive (t[14], { { 1, 1.0f }, { 2, 0.6f }, { 3, 0.4f } });
        additive (t[15], { { 1, 1.0f }, { 2, 0.8f }, { 4, 0.6f } });
        additive (t[16], { { 1, 1.0f }, { 2, 0.9f }, { 3, 0.7f } });
        additive (t[17], { { 1, 1.0f }, { 3, 0.6f }, { 5, 0.4f } });
        additive (t[18], { { 2, 1.0f }, { 4, 0.6f } });
        series (t[19], 8, [] (int) { return 0.5; });
        series (t[20], 6, [] (int k) { return std::exp (-0.5 * (k - 3) * (k - 3)); });
        series (t[21], 9, [] (int k) { return std::exp (-0.4 * (k - 5) * (k - 5)); });
        series (t[22], 8, [] (int k) { return 1.0 / k; });
        series (t[23], 8, [] (int k) { return (k % 2) ? 1.0 / k : 0.0; });
        series (t[24], 7, [] (int k) { return (k % 2) ? ((k % 4 == 1) ? 1.0 : -1.0) / (k * k) : 0.0; });
        additive (t[26], { { 1, 1.0f }, { 3, 0.5f }, { 7, 0.35f } });
        additive (t[27], { { 1, 1.0f }, { 4, 0.5f }, { 9, 0.3f } });
        for (auto& w : t)
        {
            double mean = 0;  for (int i = 0; i < tableSize; ++i) mean += w[(size_t) i];
            mean /= tableSize;
            float peak = 1.0e-6f;
            for (int i = 0; i < tableSize; ++i) { w[(size_t) i] -= (float) mean;  peak = std::max (peak, std::abs (w[(size_t) i])); }
            for (int i = 0; i < tableSize; ++i) w[(size_t) i] /= peak;
            w[tableSize] = w[0];
        }
    }
    static const Waves& get() { static const Waves w;  return w; }
    float read (int wave, float phase) const          // phase in cycles, any value
    {
        const auto& w = t[(size_t) std::clamp (wave, 0, numWaves - 1)];
        const float p = (phase - std::floor (phase)) * tableSize;
        const int i = std::min ((int) p, tableSize - 1);
        const float f = p - (float) i;
        return w[(size_t) i] + (w[(size_t) i + 1] - w[(size_t) i]) * f;
    }
};

// ---- settings --------------------------------------------------------------------------------------------------------------------------
struct EnvSettings
{
    int points = 4;                                     // 2..16 points; point 0 is where the envelope starts
    int sustain = 2;                                    // the point it holds on while the key is down
    int loopStart = -1;                                 // -1: no loop; else it loops from the sustain point back to here while held
    std::array<float, envPoints> time { 0, 5, 300, 300, 400, 400, 400, 400, 400, 400, 400, 400, 400, 400, 400, 400 };   // ms to reach each point (time[0] is unused)
    std::array<float, envPoints> level { 0, 1, 0.7f, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
    std::array<float, envPoints> curve {};              // -1..1: 0 straight, + fast then slow, - slow then fast
    bool sync = false;                                  // the times follow the host's tempo: as written at 120 BPM
};

struct OpSettings
{
    bool on = true;
    int wave = 0;
    float ratio = 1.0f;                                 // the frequency as a multiple of the note's
    bool fixed = false;  float fixedHz = 440.0f;
    float cents = 0.0f, offsetHz = 0.0f;
    float out = 0.0f;                                   // the level it sends to the output
    float pan = 0.0f, velSens = 0.5f, keyScaleL = 0.0f, keyScaleR = 0.0f;  int keyBreak = 60;
    float rateScale = 0.0f;                             // envelope times shorten for higher notes
    std::array<float, numKeyPoints> keyCurve {};        // dB at each of keyCurveKeys, on top of the break-point scaling
    EnvSettings env;
};

struct XSettings { float drive = 0.3f, asym = 0.0f, noise = 0.0f, noiseCut = 6000.0f, noiseRes = 0.2f; };
struct ZSettings
{
    int type1 = 0, type2 = 6;                           // 0 LP 12, 1 LP 24, 2 HP 12, 3 HP 24, 4 BP, 5 Notch, 6 Off
    float cut1 = 2000.0f, cut2 = 4000.0f, res1 = 0.2f, res2 = 0.2f;
    int route = 0;                                      // 0 serial, 1 parallel
    float keyTrack = 0.5f, envAmt = 0.0f;               // envAmt in octaves, from Z's own envelope
};
inline const char* filterTypeName (int i) { static const char* n[] = { "LP 12", "LP 24", "HP 12", "HP 24", "Band", "Notch", "Off" };  return n[std::clamp (i, 0, 6)]; }

struct LfoSettings { int wave = 0;  float rate = 4.0f;  bool sync = false;  int div = 4;  float delayMs = 0.0f, fadeMs = 0.0f;  bool retrig = true; };
inline const char* lfoWaveName (int i) { static const char* n[] = { "Sine", "Triangle", "Saw Up", "Saw Down", "Square", "Random Steps", "Random Smooth" };  return n[std::clamp (i, 0, 6)]; }
constexpr int numLfoWaves = 7;
inline const std::array<float, 12>& syncBeats() { static const std::array<float, 12> b { 16, 8, 4, 2, 1.5f, 1, 0.75f, 2.0f / 3.0f, 0.5f, 1.0f / 3.0f, 0.25f, 0.125f };  return b; }
inline const char* syncName (int i) { static const char* n[] = { "4 bars", "2 bars", "1 bar", "1/2", "1/4 dot", "1/4", "1/8 dot", "1/4 T", "1/8", "1/8 T", "1/16", "1/32" };  return n[std::clamp (i, 0, 11)]; }

enum ModSrc { srcNone, srcLfo1, srcLfo2, srcModEnv, srcWheel, srcAfter, srcBreath, srcExpr, srcVel, srcKey, srcRandom, srcPitchEnv, numModSrcs };
inline const char* modSrcName (int i) { static const char* n[] = { "None", "LFO 1", "LFO 2", "Mod Envelope", "Mod Wheel", "Aftertouch", "Breath (CC 2)", "Expression (CC 11)", "Velocity", "Key", "Random", "Pitch Envelope" };  return n[std::clamp (i, 0, numModSrcs - 1)]; }
enum ModDst { dstNone, dstPitch, dstAmp, dstPan, dstOpA, dstOpF = dstOpA + 5, dstX, dstZ, dstCut1, dstCut2, dstRes, dstBright, dstFeedback, dstNoise,
              dstLfo1Rate, dstLfo2Rate, dstPitchA, dstPitchF = dstPitchA + 5, dstMorphX, dstMorphY, numModDsts };
inline const char* modDstName (int i)
{
    static const char* n[] = { "None", "Pitch", "Volume", "Pan", "Op A Level", "Op B Level", "Op C Level", "Op D Level", "Op E Level", "Op F Level", "Op X Level",
        "Op Z Level", "Z Cutoff 1", "Z Cutoff 2", "Z Resonance", "Brightness (all FM)", "Feedback", "X Noise", "LFO 1 Rate", "LFO 2 Rate",
        "Op A Pitch", "Op B Pitch", "Op C Pitch", "Op D Pitch", "Op E Pitch", "Op F Pitch", "Morph X", "Morph Y" };
    return n[std::clamp (i, 0, numModDsts - 1)];
}
struct ModSlot { int src = srcNone, dst = dstNone;  float amt = 0.0f; };

struct ArpSettings
{
    bool on = false, latch = false;
    int mode = 0, octaves = 1, div = 10, steps = 16;    // div indexes syncBeats()
    float gate = 0.6f, swing = 0.0f;
    std::array<bool, arpSteps> stepOn {};  std::array<float, arpSteps> stepVel {};  std::array<int, arpSteps> stepTrans {};  std::array<bool, arpSteps> stepTie {};
    ArpSettings() { stepOn.fill (true);  stepVel.fill (1.0f);  stepTrans.fill (0);  stepTie.fill (false); }
};
inline const char* arpModeName (int i) { static const char* n[] = { "Up", "Down", "Up and Down", "Down and Up", "Random", "As Played", "Chords" };  return n[std::clamp (i, 0, 6)]; }
constexpr int numArpModes = 7;

struct EasySettings { float bright = 1, feedback = 1, attack = 1, decay = 1, release = 1, detune = 0, noise = 1, filter = 0; };

struct Settings
{
    std::array<OpSettings, numOps> op {};
    std::array<std::array<float, numOps>, numOps> mat {};   // mat[from][to]: from modulates to; mat[i][i] is i's feedback
    XSettings x;  ZSettings z;
    EnvSettings pitchEnv, modEnv;  float pitchEnvRange = 12.0f;
    std::array<LfoSettings, numLfos> lfo {};
    std::array<ModSlot, numModSlots> mod {};
    ArpSettings arp;
    EasySettings easy;
    int polyphony = 16, voiceMode = 0, unison = 1;      // voice mode: 0 poly, 1 mono, 2 legato
    float glideMs = 0.0f, uniDetune = 12.0f, uniSpread = 0.6f, drift = 0.1f, bendRange = 2.0f, tuneCents = 0.0f, velCurve = 0.0f;
    int transpose = 0;
    float volumeDb = -6.0f;
    int wind = 0;                                       // wind controller: 0 auto (when its breath is found), 1 off, 2 on
    float windBright = 0.5f;                            // how much a falling breath darkens the sound (0: breath is loudness only)
    std::array<lyre::SlotSettings, numFx> fx {};
    bool fxOn = true;
    Settings()
    {
        for (auto& o : op) { o.on = false;  o.out = 0.0f; }
        op[0].on = true;  op[0].out = 1.0f;
        pitchEnv.points = 2;  pitchEnv.sustain = 1;  pitchEnv.level.fill (0.0f);
        modEnv.points = 4;  modEnv.sustain = 2;
        x.noise = 0.0f;
    }
};

struct Perf { float wheel = 0, after = 0, breath = 0, expr = 0, bend = 0;  bool sustainPedal = false; };

// ---- the envelope ----------------------------------------------------------------------------------------------------------------------
struct Env
{
    int target = 1;  float level = 0, start = 0, pos = 0, inc = 1, rs = 1;  bool gate = false, done = true;
    void begin (const EnvSettings& e, double sr, float keyRate, float attackScale)
    {
        level = start = e.level[0];  target = 1;  pos = 0;  gate = true;  done = false;  rs = keyRate;
        setInc (e, sr, attackScale);
    }
    void setInc (const EnvSettings& e, double sr, float scale)
    {
        const float ms = std::max (0.05f, e.time[(size_t) std::clamp (target, 1, envPoints - 1)] * scale * rs);
        inc = (float) (1000.0 / (ms * sr));
    }
    void release (const EnvSettings& e, double sr, float scale)
    {
        if (done || ! gate) return;
        gate = false;
        const int n = std::clamp (e.points, 2, envPoints), sus = std::clamp (e.sustain, 1, n - 1);
        start = level;  pos = 0;
        if (sus >= n - 1) { target = -1;  inc = (float) (1000.0 / (std::max (5.0f, 60.0f * scale * rs) * sr));  return; }   // no release points: a short fade
        target = sus + 1;  setInc (e, sr, scale);
    }
    float shape (float x, float c) const
    {
        if (std::abs (c) < 0.01f) return x;
        const float k = c * 6.0f;
        return (1.0f - std::exp (-k * x)) / (1.0f - std::exp (-k));
    }
    float next (const EnvSettings& e, double sr, float decayScale, float releaseScale)
    {
        if (done) return level;
        const int n = std::clamp (e.points, 2, envPoints), sus = std::clamp (e.sustain, 1, n - 1);
        if (target == -1)
        {
            pos += inc;  level = start * (1.0f - std::min (1.0f, pos));
            if (pos >= 1.0f) { level = 0;  done = true; }
            return level;
        }
        if (gate && target > sus) target = sus;
        const float goal = e.level[(size_t) target];
        pos += inc;
        if (pos >= 1.0f)
        {
            level = goal;  start = goal;  pos = 0;
            if (gate && target == sus)
            {
                if (e.loopStart >= 0 && e.loopStart < sus) { target = e.loopStart + 1;  setInc (e, sr, decayScale); }
                else inc = 0;                              // holds on the sustain point
            }
            else if (target >= n - 1) { done = ! gate;  inc = 0;  if (gate) target = n - 1; }
            else { ++target;  setInc (e, sr, gate ? decayScale : releaseScale); }
            return level;
        }
        level = start + (goal - start) * shape (pos, e.curve[(size_t) target]);
        return level;
    }
};

// ---- one voice -------------------------------------------------------------------------------------------------------------------------
struct Voice
{
    bool active = false, held = false, sustained = false;
    int note = 60, id = 0;  float vel = 1, pan = 0, detuneCents = 0, rnd = 0;
    double age = 0;
    float pitchNow = 60, pitchTarget = 60, glideCoef = 1;
    std::array<double, numOps> phase {};
    std::array<float, numOps> y {}, y1 {}, y2 {};
    std::array<Env, numEnvs> env {};
    std::array<float, numLfos> lfoPhase {}, lfoHold {}, lfoPrev {};
    std::array<float, numLfos> lfoAge {}, rateMod {};
    std::array<float, numLfos> lfoOut {};                // what each LFO last gave the mod matrix (delay and fade included)
    std::array<lyre::dsp::Svf, 4> zf {};                 // Z: two filters, each one or two stages
    lyre::dsp::Svf xf;
    uint32_t noise = 1;
    float drift = 0, driftTarget = 0;  int driftCount = 0;
    float dcL = 0, dcR = 0;
};

// ---- the engine -------------------------------------------------------------------------------------------------------------------------
class Engine
{
public:
    void prepare (double sampleRate, int maxBlock)
    {
        sr = sampleRate;
        for (int i = 0; i < numFx; ++i) fx[(size_t) i].prepare (sr, (uint32_t) (i * 4099 + 7));
        tmpL.assign ((size_t) std::max (maxBlock, 512), 0.0f);  tmpR.assign ((size_t) std::max (maxBlock, 512), 0.0f);
        breathCoef = (float) (1.0 - std::exp (-1.0 / (0.008 * sr)));       // 8 ms: the 127 steps of a breath controller are not heard
        reset();
    }
    void reset()
    {
        for (auto& v : voices) v = Voice {};
        for (auto& f : fx) f.reset();
        modNow = {};
        held.clear();  arpNotes.clear();  arpChord.clear();  arpPos = 0;  arpStep = 0;  arpNext = -1.0;  arpOffAt = -1.0;  arpPlaying = -1;  clockBeat = 0.0;  monoStack.clear();
        wind = breathSettling = lineInArp = false;  breathTarget = 0.0f;  breathGain = 1.0f;  lipTarget = lipNow = 0.0f;  vibPhase = 0.0;
        windVib = windCut = 0.0f;  windBrightNow = 1.0f;  lineNote = -1;  slurGlideMs = -1.0f;
    }

    // ---- notes ----
    void noteOn (int note, float velocity, const Settings& s)
    {
        if (s.arp.on)
        {
            if (s.arp.latch && held.empty()) arpNotes.clear();
            held.push_back ({ note, velocity });
            if (std::find_if (arpNotes.begin(), arpNotes.end(), [note] (auto& h) { return h.first == note; }) == arpNotes.end()) arpNotes.push_back ({ note, velocity });
            if (arpNotes.size() == 1 && arpPlaying == -1) { arpStep = 0;  arpPos = 0; }
            return;
        }
        play (note, velocity, s);
    }
    void noteOff (int note, const Settings& s)
    {
        held.erase (std::remove_if (held.begin(), held.end(), [note] (auto& h) { return h.first == note; }), held.end());
        if (s.arp.on)
        {
            if (! s.arp.latch) arpNotes.erase (std::remove_if (arpNotes.begin(), arpNotes.end(), [note] (auto& h) { return h.first == note; }), arpNotes.end());
            return;
        }
        stop (note, s);
    }
    void allNotesOff()
    {
        held.clear();  arpNotes.clear();  monoStack.clear();  lineNote = -1;
        for (auto& v : voices) if (v.active) { v.held = false;  v.sustained = false;  for (auto& e : v.env) e.gate = false;  v.active = false; }
    }
    void setSustain (bool down, const Settings& s)
    {
        sustainDown = down;
        if (! down) for (auto& v : voices) if (v.active && v.sustained && ! v.held) { v.sustained = false;  releaseVoice (v, s); }
    }

    // ---- a wind controller (NuRAD, EWI) ----
    // The processor switches this on while a wind controller's breath is found (midi/PolyMidi.h), and then plays the player's
    // one line with windStart, windSlur and windRelease in place of noteOn and noteOff. While it is on:
    //   - the line is one voice (with its unison), whatever the sound's voice mode. A slur moves its pitch and does not restart
    //     its envelopes. With the arpeggiator on, the line's note is the arpeggiator's held note instead, as from a keyboard;
    //   - the breath is the loudness of everything that sounds (before the effects, so their tails ring on), smoothed over 8 ms.
    //     A falling breath also darkens the sound by Settings::windBright: less FM, less feedback, Z's low-pass and band filters
    //     further closed. At full breath the sound is as its maker left it;
    //   - the lip sensor adds a 5.5 Hz vibrato of up to 35 cents; the mod matrix's Breath source is the breath that was found.
    // While it is off none of this touches the sound.
    void setWind (bool on, int noteOfLine, const Settings& s)
    {
        if (on == wind) return;
        wind = on;
        // the keys of the other way of playing are let go. A note the wind line is already on carries over.
        const int keep = on ? noteOfLine : -1;
        bool sounding = false, kept = false;
        for (auto& v : voices)
        {
            if (! v.active) continue;
            sounding = true;
            if (v.held && v.note == keep) kept = true;
            else if (v.held) letGo (v, s);
        }
        const auto other = [keep] (const std::pair<int, float>& h) { return h.first != keep; };
        held.erase (std::remove_if (held.begin(), held.end(), other), held.end());
        arpNotes.erase (std::remove_if (arpNotes.begin(), arpNotes.end(), other), arpNotes.end());
        monoStack.clear();
        lineInArp = s.arp.on && ! arpNotes.empty();
        if (kept && ! lineInArp) monoStack.push_back (keep);
        lineNote = kept || lineInArp ? keep : -1;
        slurGlideMs = -1.0f;
        if (on && ! sounding) breathGain = 0.0f;                     // from silence; what already sounds fades to the breath's level
        breathSettling = true;
    }
    bool windOn() const                  { return wind; }
    void setBreath (float v)             { breathTarget = std::clamp (v, 0.0f, 1.0f); }
    void setLip (float v)                { lipTarget = std::clamp (v, 0.0f, 1.0f); }
    // (midi/PolyMidi.h also offers each MPE note's own bend, pressure and slide. Nightjar has one bend and one pressure for all.)
    void setChannelExpression (int, float, float, float) {}
    void setPerNotePressure (bool) {}
    void setBreathOn (bool) {}

    void windStart (int note, float velocity, const Settings& s)        // a tongued note
    {
        slurGlideMs = -1.0f;
        if (s.arp.on)
        {
            if (lineNote >= 0 && lineNote != note) noteOff (lineNote, s);
            noteOn (note, velocity, s);
            lineNote = note;  lineInArp = true;
            return;
        }
        // (a line already sounding: several notes sent at the instant a phrase starts. The last one is the note, with no glide.)
        bool sounding = false;
        for (auto& v : voices) if (v.active && v.held) { sounding = true;  v.note = note;  v.pitchTarget = v.pitchNow = (float) note;  v.vel = velocity; }
        monoStack.clear();
        if (sounding) monoStack.push_back (note);
        else play (note, velocity, s);
        lineNote = note;  lineInArp = false;
    }
    // a slur: the sounding voice moves to the note, in glideMs (below 0: as the sound itself glides), and its envelopes carry on
    void windSlur (int note, float velocity, float glideMs, const Settings& s)
    {
        if (s.arp.on)
        {
            const int old = lineNote;
            noteOn (note, velocity, s);
            if (old >= 0 && old != note) noteOff (old, s);
            lineNote = note;  lineInArp = true;
            return;
        }
        slurGlideMs = glideMs;
        monoStack.clear();
        play (note, velocity, s);
        lineNote = note;  lineInArp = false;
    }
    void windRelease (const Settings& s)                                // the breath stopped
    {
        const int note = lineNote;
        lineNote = -1;
        monoStack.clear();
        held.erase (std::remove_if (held.begin(), held.end(), [note] (auto& h) { return h.first == note; }), held.end());
        if (! s.arp.latch) arpNotes.erase (std::remove_if (arpNotes.begin(), arpNotes.end(), [note] (auto& h) { return h.first == note; }), arpNotes.end());
        if (! lineInArp) for (auto& v : voices) if (v.active && v.held) letGo (v, s);
    }

    // ---- the block ----
    void process (float* L, float* R, int n, const Settings& s, const Perf& perf, const lyre::Transport& tr)
    {
        if ((int) tmpL.size() < n) { tmpL.resize ((size_t) n);  tmpR.resize ((size_t) n); }
        std::fill (L, L + n, 0.0f);  std::fill (R, R + n, 0.0f);
        if (s.arp.on) runArp (n, s, tr);
        else if (! arpNotes.empty() || arpPlaying != -1) { releaseArp (s);  arpNotes.clear(); }
        perfNow = perf;
        windVib = windCut = 0.0f;  windBrightNow = 1.0f;
        if (wind)
        {
            perfNow.breath = breathGain;                               // the mod matrix's Breath source: the breath that was found
            lipNow += (lipTarget - lipNow) * (float) (1.0 - std::exp (-n / (0.02 * sr)));
            vibPhase = std::fmod (vibPhase + 5.5 * n / sr, 1.0);
            windVib = std::sin (twoPi * (float) vibPhase) * 0.35f * lipNow;
            const float dark = std::clamp (s.windBright, 0.0f, 1.0f) * (1.0f - breathGain);
            windBrightNow = 1.0f - dark;  windCut = -4.0f * dark;
        }
        bpmNow = std::max (20.0, tr.bpm);
        globalMorph (n, s, perfNow, tr);
        for (auto& v : voices) if (v.active) renderVoice (v, L, R, n, s, tr);
        if (wind || breathSettling)                                    // breath is the loudness (switched off: back up to full level, then left alone)
        {
            const float target = wind ? breathTarget : 1.0f;
            for (int i = 0; i < n; ++i) { breathGain += (target - breathGain) * breathCoef;  L[i] *= breathGain;  R[i] *= breathGain; }
            if (target <= 0.0f && breathGain < 1.0e-5f) breathGain = 0.0f;
            if (! wind && breathGain > 0.9999f) { breathGain = 1.0f;  breathSettling = false; }
        }
        // what the newest voice's LFOs and free envelopes are doing now; with no voice sounding they are at rest
        const Voice* newest = nullptr;
        for (auto& v : voices) if (v.active && (newest == nullptr || v.age < newest->age)) newest = &v;
        if (newest != nullptr) modNow = { newest->lfoOut[0], newest->lfoOut[1], newest->env[envMod].level, newest->env[envPitch].level };
        else modNow = {};
        const float g = std::pow (10.0f, s.volumeDb / 20.0f) * 0.35f;
        float pk = 0;
        for (int i = 0; i < n; ++i) { L[i] *= g;  R[i] *= g;  pk = std::max (pk, std::max (std::abs (L[i]), std::abs (R[i]))); }
        if (s.fxOn) for (int k = 0; k < numFx; ++k) fx[(size_t) k].process (L, R, n, s.fx[(size_t) k], tr);
        for (int i = 0; i < n; ++i) { if (! std::isfinite (L[i]) || ! std::isfinite (R[i])) { L[i] = R[i] = 0.0f; } }
        level = std::max (pk, level * 0.92f);
    }

    void setTempo (double bpm)  { bpmNow = std::max (20.0, bpm); }     // before the block's notes start: a synced envelope needs it at once
        int activeVoices() const { int c = 0;  for (auto& v : voices) c += v.active ? 1 : 0;  return c; }
    float outputLevel() const { return level; }
    float morphModX() const  { return morphX; }
    float morphModY() const  { return morphY; }
    int arpCurrentStep() const { return s_arpShown; }
    float opLevel (int op) const
    {
        float m = 0;
        for (auto& v : voices) if (v.active) m = std::max (m, v.env[(size_t) op].level);
        return m;
    }

    // ---- for the MAP panel: the modulators of the newest sounding voice, as of the last block ----
    float lfoNow (int l) const   { return l >= 0 && l < numLfos ? modNow[(size_t) l] : 0.0f; }     // -1..+1
    float modEnvNow() const      { return modNow[numLfos]; }                                       // 0..1
    float pitchEnvNow() const    { return modNow[numLfos + 1]; }                                   // -1..+1

private:
    double sr = 48000.0;
    std::array<Voice, maxVoices> voices {};
    std::array<lyre::Unit, numFx> fx {};
    std::vector<float> tmpL, tmpR;
    std::vector<std::pair<int, float>> held, arpNotes;
    std::vector<int> monoStack, arpChord;
    bool sustainDown = false;
    int nextId = 1, arpPos = 0, arpStep = 0, arpPlaying = -1, s_arpShown = -1;
    double arpNext = 0.0, arpOffAt = -1.0, clockBeat = 0.0;
    float level = 0, morphX = 0, morphY = 0;
    std::array<float, numLfos + 2> modNow {};            // LFO 1, LFO 2, the mod envelope, the pitch envelope
    std::array<float, numLfos> gLfoPhase {};
    uint32_t rng = 22222;
    Perf perfNow;
    double bpmNow = 120.0;
    // a wind controller
    bool wind = false, breathSettling = false, lineInArp = false;
    float breathTarget = 0, breathGain = 1, breathCoef = 0.003f, lipTarget = 0, lipNow = 0;
    float windVib = 0, windBrightNow = 1, windCut = 0;               // this block: vibrato in semitones, FM depth, Z cutoff in octaves
    float slurGlideMs = -1;                                           // the glide of the last slur; below 0: the sound's own
    double vibPhase = 0.0;
    int lineNote = -1;                                                // the note the line is on, -1 none

    // the voice mode in use: a wind line is always one legato voice (the arpeggiator plays its notes as the sound says)
    int voiceModeNow (const Settings& s) const         { return wind && ! s.arp.on ? 2 : s.voiceMode; }
    void letGo (Voice& v, const Settings& s)           { v.held = false;  if (sustainDown) v.sustained = true; else releaseVoice (v, s); }

    // a synced envelope's times are written at 120 BPM: at 60 BPM they take twice as long
    float tempoScale (const EnvSettings& e) const      { return e.sync ? (float) (120.0 / bpmNow) : 1.0f; }

    float rand01() { rng = rng * 1664525u + 1013904223u;  return (float) (rng >> 8) * (1.0f / 16777216.0f); }

    // the voices a note plays: unison voices spread in pitch and across the stereo field
    void play (int note, float velocity, const Settings& s)
    {
        const int uni = std::clamp (s.unison, 1, 4);
        const int mode = voiceModeNow (s);
        if (mode > 0)
        {
            monoStack.erase (std::remove (monoStack.begin(), monoStack.end(), note), monoStack.end());
            monoStack.push_back (note);
            bool any = false;
            for (auto& v : voices) if (v.active && v.held) any = true;
            if (any)
            {
                for (auto& v : voices) if (v.active && (v.held || v.sustained))
                {
                    v.note = note;  v.pitchTarget = (float) note;  v.held = true;
                    if (mode == 1) startEnvs (v, s);              // mono retriggers, legato glides on
                }
                return;
            }
        }
        const int id = nextId++;
        for (int u = 0; u < uni; ++u)
        {
            Voice& v = freeVoice (s);
            const float spread = uni == 1 ? 0.0f : (2.0f * u / (uni - 1) - 1.0f);
            const float lastPitch = v.active ? v.pitchNow : (float) note;
            v = Voice {};
            v.active = true;  v.held = true;  v.note = note;  v.id = id;  v.vel = velocity;  v.rnd = rand01() * 2.0f - 1.0f;
            v.detuneCents = spread * s.uniDetune;  v.pan = spread * s.uniSpread;
            v.pitchTarget = (float) note;
            v.pitchNow = (s.glideMs > 0.5f && lastGlideNote >= 0) ? (float) lastGlideNote : (float) note;
            (void) lastPitch;
            v.noise = 0x9E3779B9u * (uint32_t) (id * 4 + u + 1);
            for (int k = 0; k < numOps; ++k) v.phase[(size_t) k] = 0.0;
            startEnvs (v, s);
        }
        lastGlideNote = note;
    }
    int lastGlideNote = -1;

    void startEnvs (Voice& v, const Settings& s)
    {
        for (int k = 0; k < numEnvs; ++k)
        {
            const EnvSettings& e = envOf (s, k);
            const float rs = k < numOps ? std::pow (2.0f, -(v.note - 60) / 12.0f * s.op[(size_t) k].rateScale) : 1.0f;
            v.env[(size_t) k].begin (e, sr, rs, s.easy.attack * tempoScale (e));
        }
        for (int l = 0; l < numLfos; ++l) if (s.lfo[(size_t) l].retrig) { v.lfoPhase[(size_t) l] = 0;  v.lfoAge[(size_t) l] = 0; }
    }
    static const EnvSettings& envOf (const Settings& s, int k) { return k < numOps ? s.op[(size_t) k].env : (k == envPitch ? s.pitchEnv : s.modEnv); }

    void stop (int note, const Settings& s)
    {
        const int mode = voiceModeNow (s);
        if (mode > 0)
        {
            monoStack.erase (std::remove (monoStack.begin(), monoStack.end(), note), monoStack.end());
            if (! monoStack.empty())
            {
                const int back = monoStack.back();
                for (auto& v : voices) if (v.active && v.held) { v.note = back;  v.pitchTarget = (float) back;  if (mode == 1) startEnvs (v, s); }
                return;
            }
        }
        for (auto& v : voices)
            if (v.active && v.held && (v.note == note || mode > 0))
            {
                v.held = false;
                if (sustainDown) v.sustained = true;
                else releaseVoice (v, s);
            }
    }
    void releaseVoice (Voice& v, const Settings& s)
    {
        for (int k = 0; k < numEnvs; ++k) v.env[(size_t) k].release (envOf (s, k), sr, s.easy.release * tempoScale (envOf (s, k)));
    }
    Voice& freeVoice (const Settings& s)
    {
        const int limit = std::clamp (s.polyphony * std::clamp (s.unison, 1, 4), 1, maxVoices);
        int count = 0;
        for (auto& v : voices) if (v.active) ++count;
        for (auto& v : voices) if (! v.active && count < limit) return v;
        Voice* best = nullptr;                                         // steal: the oldest released voice, else the oldest
        for (auto& v : voices) if (v.active && ! v.held && (best == nullptr || v.age > best->age)) best = &v;
        if (best == nullptr) for (auto& v : voices) if (v.active && (best == nullptr || v.age > best->age)) best = &v;
        if (best == nullptr) best = &voices[0];
        return *best;
    }

    // ---- the arpeggiator: steps on the host's beat (or its own clock when the host is stopped) ----
    void releaseArp (const Settings& s)
    {
        if (arpPlaying == -2) for (int nn : arpChord) stop (nn, s);
        else if (arpPlaying >= 0) stop (arpPlaying, s);
        arpPlaying = -1;  arpOffAt = -1.0;  arpChord.clear();
    }
    void runArp (int n, const Settings& s, const lyre::Transport& tr)
    {
        const auto& a = s.arp;
        const double stepBeats = syncBeats()[(size_t) std::clamp (a.div, 0, 11)];
        const double bpm = std::max (20.0, tr.bpm), beatsPerSample = bpm / (60.0 * sr);
        const double beat0 = tr.playing ? tr.ppq : clockBeat, beat1 = beat0 + beatsPerSample * n;
        if (! tr.playing) clockBeat += beatsPerSample * n;
        if (arpOffAt >= 0 && arpOffAt < beat1) releaseArp (s);
        if (arpNotes.empty()) { if (arpPlaying != -1) releaseArp (s);  s_arpShown = -1;  arpNext = -1.0;  return; }
        if (arpNext < 0 || arpNext < beat0 - 2 * stepBeats || arpNext > beat1 + 4 * stepBeats) arpNext = std::ceil (beat0 / stepBeats - 1e-9) * stepBeats;
        for (;;)
        {
            const bool odd = (std::llround (arpNext / stepBeats) % 2) != 0;
            const double trig = arpNext + (odd ? std::clamp (a.swing, 0.0f, 0.75f) * stepBeats * 0.5 : 0.0);
            if (trig >= beat1) break;
            const int stepIndex = arpStep % std::clamp (a.steps, 1, arpSteps);
            const bool tie = a.stepTie[(size_t) stepIndex];
            if (a.stepOn[(size_t) stepIndex])
            {
                if (tie && arpPlaying != -1) arpOffAt = trig + stepBeats * std::clamp (a.gate, 0.05f, 1.0f);
                else
                {
                    releaseArp (s);
                    std::vector<std::pair<int, float>> order = arpNotes;
                    if (a.mode != 5) std::sort (order.begin(), order.end());
                    const float sv = a.stepVel[(size_t) stepIndex];  const int tr_ = a.stepTrans[(size_t) stepIndex];
                    if (a.mode == 6)                                       // chords: every held note on every step
                    {
                        for (auto& p : order) { const int nn = std::clamp (p.first + tr_, 0, 127);  play (nn, std::clamp (p.second * sv, 0.05f, 1.0f), s);  arpChord.push_back (nn); }
                        arpPlaying = -2;
                    }
                    else
                    {
                        std::vector<std::pair<int, float>> seq;
                        for (int o = 0; o < std::clamp (a.octaves, 1, 4); ++o) for (auto& p : order) seq.push_back ({ p.first + 12 * o, p.second });
                        const int m = (int) seq.size();
                        int idx = 0;
                        const int c = std::max (1, 2 * m - 2), q = arpPos % c;
                        switch (a.mode)
                        {
                            case 0: idx = arpPos % m; break;
                            case 1: idx = m - 1 - arpPos % m; break;
                            case 2: idx = m == 1 ? 0 : (q < m ? q : c - q); break;
                            case 3: idx = m == 1 ? 0 : m - 1 - (q < m ? q : c - q); break;
                            case 4: idx = (int) (rand01() * m) % m; break;
                            default: idx = arpPos % m; break;
                        }
                        ++arpPos;
                        const auto& p = seq[(size_t) std::clamp (idx, 0, m - 1)];
                        const int nn = std::clamp (p.first + tr_, 0, 127);
                        play (nn, std::clamp (p.second * sv, 0.05f, 1.0f), s);
                        arpPlaying = nn;
                    }
                    arpOffAt = trig + stepBeats * std::clamp (a.gate, 0.05f, 1.0f);
                }
            }
            s_arpShown = stepIndex;
            ++arpStep;
            arpNext += stepBeats;
        }
    }

    // ---- the morph modulation: global sources only (the wheel, pressure, breath, expression and free-running LFOs) ----
    void globalMorph (int n, const Settings& s, const Perf& p, const lyre::Transport& tr)
    {
        std::array<float, numLfos> lv {};
        for (int l = 0; l < numLfos; ++l)
        {
            const auto& L = s.lfo[(size_t) l];
            const double hz = L.sync ? std::max (20.0, tr.bpm) / 60.0 / syncBeats()[(size_t) std::clamp (L.div, 0, 11)] : L.rate;
            gLfoPhase[(size_t) l] = (float) std::fmod (gLfoPhase[(size_t) l] + hz * n / sr, 1.0);
            lv[(size_t) l] = std::sin (twoPi * gLfoPhase[(size_t) l]);
        }
        float mx = 0, my = 0;
        for (auto& m : s.mod)
        {
            if (m.dst != dstMorphX && m.dst != dstMorphY) continue;
            float v = 0;
            switch (m.src)
            {
                case srcLfo1: v = lv[0]; break;   case srcLfo2: v = lv[1]; break;
                case srcWheel: v = p.wheel; break; case srcAfter: v = p.after; break; case srcBreath: v = p.breath; break; case srcExpr: v = p.expr; break;
                default: v = 0; break;
            }
            (m.dst == dstMorphX ? mx : my) += v * m.amt;
        }
        morphX = mx;  morphY = my;
    }

    float lfoValue (Voice& v, int l, const LfoSettings& L, int n, const lyre::Transport& tr)
    {
        const double hz = (L.sync ? std::max (20.0, tr.bpm) / 60.0 / syncBeats()[(size_t) std::clamp (L.div, 0, 11)] : L.rate)
                          * std::pow (2.0, std::clamp (v.rateMod[(size_t) l], -1.0f, 1.0f) * 4.0);
        float& ph = v.lfoPhase[(size_t) l];
        const float before = ph;
        ph = (float) std::fmod (ph + hz * n / sr, 1.0);
        if (ph < before)                                               // a new cycle: a new random value
        {
            v.lfoPrev[(size_t) l] = v.lfoHold[(size_t) l];
            v.noise = v.noise * 1664525u + 1013904223u;  v.lfoHold[(size_t) l] = (float) (v.noise >> 8) * (2.0f / 16777216.0f) - 1.0f;
        }
        float out = 0;
        switch (L.wave)
        {
            case 0: out = std::sin (twoPi * ph); break;
            case 1: out = ph < 0.5f ? 4 * ph - 1 : 3 - 4 * ph; break;
            case 2: out = 2 * ph - 1; break;
            case 3: out = 1 - 2 * ph; break;
            case 4: out = ph < 0.5f ? 1.0f : -1.0f; break;
            case 5: out = v.lfoHold[(size_t) l]; break;
            default: out = v.lfoPrev[(size_t) l] + (v.lfoHold[(size_t) l] - v.lfoPrev[(size_t) l]) * (0.5f - 0.5f * std::cos (pi * ph)); break;
        }
        float& age = v.lfoAge[(size_t) l];
        age += (float) (n * 1000.0 / sr);
        float g = 1.0f;
        if (age < L.delayMs) g = 0.0f;
        else if (L.fadeMs > 1.0f) g = std::min (1.0f, (age - L.delayMs) / L.fadeMs);
        return out * g;
    }

    // ---- one voice for one block: modulation once per block, the operators every sample ----
    void renderVoice (Voice& v, float* L, float* R, int n, const Settings& s, const lyre::Transport& tr)
    {
        v.age += n;
        // the modulation sources
        std::array<float, numModSrcs> src {};
        src[srcLfo1] = lfoValue (v, 0, s.lfo[0], n, tr);
        src[srcLfo2] = lfoValue (v, 1, s.lfo[1], n, tr);
        v.lfoOut = { src[srcLfo1], src[srcLfo2] };
        src[srcModEnv] = v.env[envMod].level;
        src[srcWheel] = perfNow.wheel;  src[srcAfter] = perfNow.after;  src[srcBreath] = perfNow.breath;  src[srcExpr] = perfNow.expr;
        src[srcVel] = v.vel;  src[srcKey] = (v.note - 60) / 60.0f;  src[srcRandom] = v.rnd;  src[srcPitchEnv] = v.env[envPitch].level;
        std::array<float, numModDsts> dst {};
        for (auto& m : s.mod) if (m.src > srcNone && m.dst > dstNone && m.src < numModSrcs && m.dst < numModDsts) dst[(size_t) m.dst] += src[(size_t) m.src] * m.amt;
        v.rateMod = { dst[dstLfo1Rate], dst[dstLfo2Rate] };      // the LFO rates follow from the next block

        // drift: a slow wander of a few cents
        if (--v.driftCount <= 0) { v.driftCount = (int) (sr * 0.25 / std::max (1, n));  v.noise = v.noise * 1664525u + 1013904223u;  v.driftTarget = ((float) (v.noise >> 8) * (2.0f / 16777216.0f) - 1.0f) * s.drift * 12.0f; }
        v.drift += (v.driftTarget - v.drift) * 0.05f;

        // glide
        const float glideMs = wind && slurGlideMs >= 0.0f ? slurGlideMs : s.glideMs;      // a wind slur can bring its own glide (the bite)
        const float gc = glideMs > 0.5f ? (float) (1.0 - std::exp (-n / (glideMs * 0.001 * sr))) : 1.0f;
        v.pitchNow += (v.pitchTarget - v.pitchNow) * gc;

        const float basePitch = v.pitchNow + (float) s.transpose + (s.tuneCents + v.detuneCents + v.drift) / 100.0f + perfNow.bend * s.bendRange + dst[dstPitch] * 24.0f
                                + v.env[envPitch].level * s.pitchEnvRange + windVib;
        const double baseHz = 440.0 * std::pow (2.0, (basePitch - 69.0) / 12.0);

        // per-operator gains and increments, once per block
        const float velC = std::pow (std::max (v.vel, 0.001f), 1.0f + s.velCurve * 1.5f);
        std::array<float, numOps> gain {}, inc {};
        std::array<bool, numOps> live {};
        const float bright = std::max (0.0f, s.easy.bright * (1.0f + dst[dstBright])) * windBrightNow;      // (1 unless a wind controller plays)
        const float fbk = std::max (0.0f, s.easy.feedback * (1.0f + dst[dstFeedback])) * windBrightNow;
        for (int k = 0; k < numOps; ++k)
        {
            const auto& o = s.op[(size_t) k];
            live[(size_t) k] = o.on;
            if (! o.on) continue;
            float g = 1.0f - o.velSens * (1.0f - velC);
            const float oct = (v.note - o.keyBreak) / 12.0f;
            g *= std::pow (10.0f, ((oct < 0 ? -oct * o.keyScaleL : oct * o.keyScaleR) * 12.0f + keyCurveDb (o.keyCurve, (float) v.note)) / 20.0f);
            float modL = 0;
            if (k < numFm) modL = dst[(size_t) (dstOpA + k)];
            else if (k == opX) modL = dst[dstX];
            else modL = dst[dstZ];
            g *= std::clamp (1.0f + modL, 0.0f, 4.0f);
            gain[(size_t) k] = std::clamp (g, 0.0f, 8.0f);
            if (k < numFm)
            {
                double hz = o.fixed ? (double) o.fixedHz : baseHz * o.ratio;
                hz *= std::pow (2.0, (o.cents + dst[(size_t) (dstPitchA + k)] * 1200.0f) / 1200.0);
                hz += o.offsetHz + s.easy.detune * (k % 2 ? 1.0f : -1.0f) * (1.0f + k * 0.3f);
                inc[(size_t) k] = (float) std::clamp (hz / sr, -0.49, 0.49);
            }
        }
        // the matrix, with the easy page's brightness on every FM route and feedback on the diagonal
        std::array<std::array<float, numOps>, numOps> m {};
        for (int a = 0; a < numOps; ++a)
            for (int b = 0; b < numOps; ++b)
            {
                float amt = s.mat[(size_t) a][(size_t) b];
                if (amt == 0.0f || ! live[(size_t) a] || ! live[(size_t) b]) continue;
                if (b < numFm) amt *= (a == b ? fbk : bright);
                m[(size_t) a][(size_t) b] = amt;
            }
        // X's noise filter and Z's filters
        const float noiseAmt = s.x.noise * s.easy.noise * std::clamp (1.0f + dst[dstNoise], 0.0f, 3.0f);
        v.xf.set (sr, s.x.noiseCut, 0.5 + s.x.noiseRes * 8.0);
        const float zEnvOct = s.z.envAmt * v.env[opZ].level;
        const float keyOct = (v.note - 60) / 12.0f * s.z.keyTrack;
        const auto closes = [] (int type) { return type == 0 || type == 1 || type == 4; };     // low pass and band: a lower cutoff is darker
        const float c1 = s.z.cut1 * std::pow (2.0f, zEnvOct + keyOct + s.easy.filter + dst[dstCut1] * 6.0f + (closes (s.z.type1) ? windCut : 0.0f));
        const float c2 = s.z.cut2 * std::pow (2.0f, zEnvOct + keyOct + s.easy.filter + dst[dstCut2] * 6.0f + (closes (s.z.type2) ? windCut : 0.0f));
        const float r1 = std::clamp (s.z.res1 + dst[dstRes], 0.0f, 1.0f), r2 = std::clamp (s.z.res2 + dst[dstRes], 0.0f, 1.0f);
        v.zf[0].set (sr, c1, 0.5 + r1 * 12.0);  v.zf[1].set (sr, c1, 0.5 + r1 * 3.0);
        v.zf[2].set (sr, c2, 0.5 + r2 * 12.0);  v.zf[3].set (sr, c2, 0.5 + r2 * 3.0);

        float panAll = std::clamp (v.pan + dst[dstPan], -1.0f, 1.0f);
        const float amp = std::clamp (1.0f + dst[dstAmp], 0.0f, 2.0f);
        std::array<float, numOps> pl {}, pr {};
        for (int k = 0; k < numOps; ++k)
        {
            const float p = std::clamp (s.op[(size_t) k].pan + panAll, -1.0f, 1.0f);
            pl[(size_t) k] = std::cos ((p + 1.0f) * pi * 0.25f) * 1.41421f * s.op[(size_t) k].out * amp;
            pr[(size_t) k] = std::sin ((p + 1.0f) * pi * 0.25f) * 1.41421f * s.op[(size_t) k].out * amp;
        }

        const auto& W = Waves::get();
        std::array<float, numEnvs> decS {}, relS {};
        for (int k = 0; k < numEnvs; ++k) { const float t = tempoScale (envOf (s, k));  decS[(size_t) k] = s.easy.decay * t;  relS[(size_t) k] = s.easy.release * t; }
        bool anyCarrierSounding = false;
        for (int i = 0; i < n; ++i)
        {
            std::array<float, numOps> e {};
            for (int k = 0; k < numEnvs; ++k)
            {
                const float lv = v.env[(size_t) k].next (envOf (s, k), sr, decS[(size_t) k], relS[(size_t) k]);
                if (k < numOps) e[(size_t) k] = lv;
            }
            for (int k = 0; k < numFm; ++k)
            {
                if (! live[(size_t) k]) { v.y[(size_t) k] = 0;  continue; }
                float pm = 0;
                for (int a = 0; a < numOps; ++a)
                {
                    const float amt = m[(size_t) a][(size_t) k];
                    if (amt == 0.0f) continue;
                    if (a == k) pm += amt * 0.5f * (v.y1[(size_t) k] + v.y2[(size_t) k]) * 0.5f;   // feedback: the average of the last two samples
                    else pm += amt * 2.0f * (a < k ? v.y[(size_t) a] : v.y1[(size_t) a]);
                }
                double& ph = v.phase[(size_t) k];
                ph += inc[(size_t) k];
                if (ph >= 1.0) ph -= 1.0;
                const float out = W.read (s.op[(size_t) k].wave, (float) ph + pm) * e[(size_t) k] * gain[(size_t) k];
                v.y2[(size_t) k] = v.y1[(size_t) k];  v.y1[(size_t) k] = v.y[(size_t) k] = out;
            }
            if (live[opX])
            {
                float in = 0;
                for (int a = 0; a < numOps; ++a) if (a != opX && m[(size_t) a][opX] != 0.0f) in += m[(size_t) a][opX] * (a < opX ? v.y[(size_t) a] : v.y1[(size_t) a]);
                in += m[opX][opX] * v.y1[opX];
                const float d = 1.0f + s.x.drive * 12.0f;
                float sat = std::tanh (d * (in + s.x.asym)) - std::tanh (d * s.x.asym);
                sat /= std::max (0.3f, std::tanh (d));
                v.noise = v.noise * 1664525u + 1013904223u;
                const float wn = (float) (v.noise >> 8) * (2.0f / 16777216.0f) - 1.0f;
                v.xf.run (wn);
                const float nz = (s.x.noiseRes > 0.05f ? v.xf.bpNorm() * 2.0f : v.xf.lp) * noiseAmt;
                const float out = (sat + nz) * e[opX] * gain[opX];
                v.y1[opX] = v.y[opX];  v.y[opX] = out;
            }
            if (live[opZ])
            {
                float in = 0;
                for (int a = 0; a < numOps; ++a) if (a != opZ && m[(size_t) a][opZ] != 0.0f) in += m[(size_t) a][opZ] * v.y[(size_t) a];
                in += m[opZ][opZ] * v.y1[opZ];
                auto filt = [&v] (int f, int type, float x) -> float
                {
                    auto& a = v.zf[(size_t) (f * 2)];  auto& b = v.zf[(size_t) (f * 2 + 1)];
                    a.run (x);
                    switch (type)
                    {
                        case 0: return a.lp;
                        case 1: b.run (a.lp);  return b.lp;
                        case 2: return a.hp;
                        case 3: b.run (a.hp);  return b.hp;
                        case 4: return a.bpNorm();
                        case 5: return a.notch();
                        default: return x;
                    }
                };
                float out;
                if (s.z.type2 >= 6) out = filt (0, s.z.type1, in);
                else if (s.z.route == 0) out = filt (1, s.z.type2, filt (0, s.z.type1, in));
                else out = 0.5f * (filt (0, s.z.type1, in) + filt (1, s.z.type2, in));
                out *= gain[opZ];
                v.y1[opZ] = v.y[opZ];  v.y[opZ] = out;
            }
            float l = 0, r = 0;
            for (int k = 0; k < numOps; ++k) if (pl[(size_t) k] != 0.0f || pr[(size_t) k] != 0.0f) { l += v.y[(size_t) k] * pl[(size_t) k];  r += v.y[(size_t) k] * pr[(size_t) k]; }
            L[i] += l;  R[i] += r;
        }
        // the voice ends when every operator that reaches the output (or feeds one that does) has finished
        for (int k = 0; k < numOps; ++k)
            if (live[(size_t) k] && s.op[(size_t) k].out > 0.0f && (k == opZ ? ! allFeedersDone (v, s, k) : ! v.env[(size_t) k].done)) anyCarrierSounding = true;
        if (! anyCarrierSounding && ! v.held && ! v.sustained) v.active = false;
        if (! v.held && ! v.sustained && v.age > sr * 60.0) v.active = false;
    }
    bool allFeedersDone (const Voice& v, const Settings& s, int dstOp) const
    {
        for (int a = 0; a < numOps; ++a) if (a != dstOp && s.mat[(size_t) a][(size_t) dstOp] != 0.0f && s.op[(size_t) a].on && ! v.env[(size_t) a].done) return false;
        return true;
    }
};

} // namespace skweepy::nj
