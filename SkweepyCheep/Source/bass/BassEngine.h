// Bittern: a monophonic bass synth for wind controllers (NuRAD, EWI) and keyboards.
// One voice, three bass synths that can play alone or layered, each on its own screen:
//   analog     two PolyBLEP oscillators, a sub and noise
//   wavetable  Kiwibird's wavetables (band-limited, morphing), up to four detuned copies and a sub
//   FM         three sine operators in four algorithms, an index envelope, feedback and a sub
// Every synth has its own filter, filter and amp envelopes, and its own effects: an LFO, a ring modulator, a distortion
// and a stereo flanger. Breath (from the shared MidiRouter) can play the volume and open the filters.
// The filter envelope can also sweep each synth's wave (Wave Sweep): the analog shape, the wavetable position, the FM index.
// Framework-free; everything here runs on the audio thread.
#pragma once

#include <algorithm>
#include <vector>
#include <array>
#include <cmath>
#include <cstdint>

#include "../dsp/Adsr.h"
#include "../dsp/Filters.h"
#include "../wt/WtLibrary.h"
#include "BassShape.h"

namespace skweepy::bass
{

inline constexpr int numEngines = 3;
enum EngineKind { analog = 0, wavetable, fm };
enum class Dynamics { automatic = 0, breath, velocity };
enum class GlideMode { off = 0, always, legato };
enum class LfoShape { sine = 0, triangle, sawUp, sawDown, square, sampleHold, smoothRandom };
enum class DistType { tube = 0, hardClip, fold, crush };
enum class AnalogWave { saw = 0, square, triangle, sine };

inline constexpr float pi = 3.14159265358979f;
inline float clamp01 (float v)                   { return std::max (0.0f, std::min (1.0f, v)); }
inline float semisToRatio (float s)              { return std::exp2 (s / 12.0f); }

// ---- the parameters, already in real units ---------------------------------------------------------------------------------
struct FilterP
{
    int type = 0;                        // one of the twelve BassFilter types
    float cutoff = 800.0f, resonance = 0.2f, drive = 0.1f;
    float envAmount = 0.3f;              // -1..1: up to +-6 octaves
    float keyTrack = 0.3f;               // 0..1: 1 = the cutoff follows the note exactly
    float breath = 0.4f;                 // 0..1: how far breath (and the controller's timbre) opens it, up to 5 octaves
    float att = 2.0f, dec = 300.0f, sus = 0.3f, rel = 200.0f;
};
struct AmpP    { float att = 2.0f, dec = 400.0f, sus = 1.0f, rel = 150.0f; };
struct LfoP
{
    int shape = 0;  float rate = 2.0f;   // Hz, or ignored when synced
    double syncBeats = 0.0;              // > 0: one cycle lasts this many quarter notes
    bool retrigger = true;
    float toPitch = 0.0f;                // semitones
    float toCutoff = 0.0f;               // 0..1: up to +-4 octaves
    float toTimbre = 0.0f;               // 0..1: pulse width / table position / FM index
    float toAmp = 0.0f;                  // 0..1: tremolo depth
};
struct RingP   { bool on = false; bool fixed = false; float ratio = 2.0f, hz = 220.0f, mix = 0.5f; };
struct DistP   { bool on = false; int type = 0; float drive = 0.3f, tone = 8000.0f, mix = 1.0f; };
struct FlangerP{ bool on = false; float rate = 0.3f, depth = 0.6f, feedback = 0.4f, mix = 0.4f; };

struct EngineP
{
    bool on = false;  float level = 0.8f;
    float octave = 0.0f, semis = 0.0f, cents = 0.0f;
    FilterP filter;  AmpP amp;  LfoP lfo;  RingP ring;  DistP dist;  FlangerP flanger;
    float waveSweep = 0.0f;              // -1..1: how far the filter envelope sweeps the wave

    // analog
    float shape = 0.66f;  int wave2 = 1;  float pulseWidth = 0.5f,     // shape: oscillator 1 morphs sine > triangle > saw > square
                                         mix2 = 0.0f, semis2 = 0.0f, detune2 = 7.0f;
    float sub = 0.4f;  bool subSquare = false;  int subOctave = 1;  float noise = 0.0f;
    // wavetable
    int table = 0;  float position = 0.0f, posEnv = 0.0f, posAtt = 1.0f, posDec = 300.0f;  int voices = 1;  float detune = 0.2f;
    // FM
    int algorithm = 0;  float carrierRatio = 1.0f, ratio1 = 1.0f, ratio2 = 2.0f, index1 = 0.4f, index2 = 0.0f, feedback = 0.0f;
    float indexEnv = 0.5f, idxAtt = 1.0f, idxDec = 250.0f, idxSus = 0.3f, idxRel = 200.0f;
};

struct Params
{
    std::array<EngineP, numEngines> engine;
    float master = 0.8f;
    float glideMs = 60.0f;  GlideMode glideMode = GlideMode::legato;
    int octave = 0;
    Dynamics dynamics = Dynamics::automatic;
    float breathCurve = 1.0f;            // > 1: more breath needed for the same level
    float modToVibrato = 0.4f;           // mod wheel / lip sensor: up to this many semitones of 5.5 Hz vibrato
    // the wobble: one tempo-locked swing for all three synths. It starts at its top (open) on the first note of a phrase.
    double wobCyclesPerBeat = 2.0;
    float wobFilter = 0.0f;              // 0..1: how far it closes the filter (up to 5.5 octaves)
    float wobMorph = 0.0f;               // 0..1: how far it swings the wave (shape / table position / FM depth)
    float wobGrit = 0.0f;                // 0..1: how hard the wave is folded over at the top of the swing

    // ---- the performance layer: twelve drawn envelopes play the three synths as one instrument.
    // Everything here is neutral by default, so a patch made before this layer existed sounds exactly as it did.
    std::array<EnvP, numEnvs> env;       // EnvP::seconds: the pitch envelopes in seconds; the others in bars (sync) or seconds
    bool envSync = true;                 // the ten shaping envelopes run in bars at the host tempo
    Modifiers mods;                      // reshape all twelve at once
    float seed = 0.0f;                   // 0 = the synths exactly as set; every other number is one variation of them
    float width = 0.0f;                  // 0..1: spreads the highs left and right (the mono sum does not change)
    bool pitchAbsolute = false;          // pitch impact: start from one fixed pitch, whatever note is played
    bool pitchHold = false;              // the pitch envelopes last a set time (hold) instead of as long as the note (gate)
    float pitchHoldMs = 400.0f;
    float glideFallMs = 60.0f;           // glideMs is the time going up, this the time going down
    float glideMix = 1.0f;               // 0..1: how much of the glide is heard
    int octShift = 0;                    // -1, 0, +1: an octave jump that slides
    float octRiseMs = 80.0f, octFallMs = 80.0f;
    float xHighHz = 1200.0f, xLowHz = 150.0f;        // the crossover points, fixed ...
    float xHighRatio = 12.0f, xLowRatio = 2.5f;      // ... or as a multiple of the note
    float xMix = 0.5f;                   // 0 = follows the note, 1 = fixed
    float bandRes = 0.2f;                // resonance of the band filter
    float impactColour = 0.5f;           // how far the impact envelopes also push the synths' tone
    float impactOut = 1.0f;              // 0..2: how loud the impact envelopes hit
    float velSens = 1.0f;                // 0 = every note as loud as the next, 1 = follows the keys
    bool bandsActive() const             { for (int e = envFilterImpact; e <= envLowBody; ++e) if (env[(size_t) e].amount > 0.0f) return true;  return width > 0.0f; }
};

// what a seed does to one synth's settings
inline void applyMutation (EngineP& q, int kind, float seed)
{
    if (seed <= 0.0f) return;
    float m[numMutations];
    mutationVector (seed, kind, m);
    auto c01 = [] (float v) { return std::max (0.0f, std::min (1.0f, v)); };
    auto c11 = [] (float v) { return std::max (-1.0f, std::min (1.0f, v)); };
    q.filter.cutoff = std::max (30.0f, std::min (18000.0f, q.filter.cutoff * std::exp2 (1.2f * m[0])));
    q.filter.resonance = std::max (0.0f, std::min (0.92f, q.filter.resonance + 0.18f * m[1]));
    q.filter.drive = c01 (q.filter.drive + 0.15f * m[2]);
    q.filter.envAmount = c11 (q.filter.envAmount + 0.3f * m[3]);
    q.waveSweep = c11 (q.waveSweep + 0.35f * m[4]);
    q.level = c01 (q.level * (1.0f + 0.2f * m[5]));
    if (kind == 0)
    {
        q.shape = c01 (q.shape + 0.3f * m[6]);
        q.pulseWidth = std::max (0.08f, std::min (0.92f, q.pulseWidth + 0.25f * m[7]));
        q.mix2 = c01 (q.mix2 + 0.4f * m[8]);
        q.detune2 = std::max (0.0f, std::min (50.0f, q.detune2 + 12.0f * m[9]));
    }
    else if (kind == 1)
    {
        q.position = c01 (q.position + 0.35f * m[6]);
        q.posEnv = c11 (q.posEnv + 0.35f * m[7]);
        q.detune = c01 (q.detune + 0.25f * m[8]);
    }
    else
    {
        q.index1 = c01 (q.index1 + 0.35f * m[6]);
        q.index2 = c01 (q.index2 + 0.35f * m[7]);
        q.feedback = c01 (q.feedback + 0.3f * m[8]);
        q.indexEnv = c01 (q.indexEnv + 0.3f * m[9]);
    }
}

// ---- building blocks -------------------------------------------------------------------------------------------------------
inline float polyBlep (float t, float dt)
{
    if (t < dt)        { t /= dt;  return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt;  return t * t + t + t + 1.0f; }
    return 0.0f;
}

struct AnalogOsc
{
    double phase = 0.0;  float triState = 0.0f;
    float tick (int wave, double inc, float pw)
    {
        const float t = (float) phase, dt = (float) inc;
        float y;
        switch ((AnalogWave) wave)
        {
            case AnalogWave::saw:    y = 2.0f * t - 1.0f - polyBlep (t, dt); break;
            case AnalogWave::square:
            {
                float t2 = t + (1.0f - pw);  if (t2 >= 1.0f) t2 -= 1.0f;
                y = (t < pw ? 1.0f : -1.0f) + polyBlep (t, dt) - polyBlep (t2, dt);
                y += 2.0f * pw - 1.0f;                              // no DC whatever the width
                break;
            }
            case AnalogWave::triangle:
            {
                float sq = (t < 0.5f ? 1.0f : -1.0f) + polyBlep (t, dt);
                float t2 = t + 0.5f;  if (t2 >= 1.0f) t2 -= 1.0f;
                sq -= polyBlep (t2, dt);
                triState = triState * 0.9995f + sq * 4.0f * dt;     // a band-limited square, integrated
                y = triState;
                break;
            }
            case AnalogWave::sine:
            default:                 y = std::sin (2.0f * pi * t); break;
        }
        phase += inc;  if (phase >= 1.0) phase -= 1.0;
        return y;
    }
    // shape 0..1 morphs sine > triangle > saw > square (neighbouring shapes crossfade); the triangle runs all the time so it stays settled
    float morph (double inc, float shape, float pw)
    {
        const float t = (float) phase, dt = (float) inc;
        float sq = (t < 0.5f ? 1.0f : -1.0f) + polyBlep (t, dt);
        float th = t + 0.5f;  if (th >= 1.0f) th -= 1.0f;
        sq -= polyBlep (th, dt);
        triState = triState * 0.9995f + sq * 4.0f * dt;
        const float sp = std::max (0.0f, std::min (1.0f, shape)) * 3.0f;
        const int seg = std::min (2, (int) sp);  const float fr = sp - (float) seg;
        auto wave = [&] (int w) -> float
        {
            if (w == 0) return std::sin (2.0f * pi * t);
            if (w == 1) return triState;
            if (w == 2) return 2.0f * t - 1.0f - polyBlep (t, dt);
            float t2 = t + (1.0f - pw);  if (t2 >= 1.0f) t2 -= 1.0f;
            return (t < pw ? 1.0f : -1.0f) + polyBlep (t, dt) - polyBlep (t2, dt) + 2.0f * pw - 1.0f;
        };
        const float y = fr < 1.0e-4f ? wave (seg) : wave (seg) * (1.0f - fr) + wave (seg + 1) * fr;
        phase += inc;  if (phase >= 1.0) phase -= 1.0;
        return y;
    }
};

class Lfo
{
public:
    void restart()            { phase = 0.0;  newCycle(); }
    float tick (int shape, double inc)
    {
        float y;
        const float p = (float) phase;
        switch ((LfoShape) shape)
        {
            case LfoShape::sine:         y = std::sin (2.0f * pi * p); break;
            case LfoShape::triangle:     y = p < 0.5f ? 4.0f * p - 1.0f : 3.0f - 4.0f * p; break;
            case LfoShape::sawUp:        y = 2.0f * p - 1.0f; break;
            case LfoShape::sawDown:      y = 1.0f - 2.0f * p; break;
            case LfoShape::square:       y = p < 0.5f ? 1.0f : -1.0f; break;
            case LfoShape::sampleHold:   y = held; break;
            case LfoShape::smoothRandom:
            default:                     y = prev + (held - prev) * (0.5f - 0.5f * std::cos (pi * p)); break;
        }
        phase += inc;
        if (phase >= 1.0) { phase -= 1.0;  newCycle(); }
        smooth += (y - smooth) * 0.02f;                                  // rounds the square and sample & hold edges (no clicks)
        return (LfoShape) shape == LfoShape::square || (LfoShape) shape == LfoShape::sampleHold ? smooth : y;
    }
    double phase = 0.0;
private:
    void newCycle()          { prev = held;  seed = seed * 1664525u + 1013904223u;  held = (float) (seed >> 8) / 8388608.0f - 1.0f; }
    float held = 0.0f, prev = 0.0f, smooth = 0.0f;
    uint32_t seed = 0x2545f491u;
};

inline float distort (int type, float x, float drive, float& hold, int& count)
{
    const float g = 1.0f + 30.0f * drive * drive;
    switch ((DistType) type)
    {
        case DistType::tube:     { const float v = x * g;  return std::tanh (v + 0.25f * v * v * (v > 0 ? 0.3f : 0.0f)) * (1.0f / std::tanh (std::max (1.0f, g * 0.6f))); }
        case DistType::hardClip: return std::max (-1.0f, std::min (1.0f, x * g)) * 0.8f;
        case DistType::fold:     return std::sin (x * (1.0f + 8.0f * drive) * 1.5f) * 0.8f;
        case DistType::crush:
        default:
        {
            const int every = 1 + (int) (drive * 15.0f);                   // sample-rate reduction
            if (++count >= every) { count = 0;  const float steps = 4.0f + (1.0f - drive) * 252.0f;  hold = std::round (x * steps) / steps; }
            return hold;
        }
    }
}

class Flanger
{
public:
    void prepare (double rate)  { sr = (float) rate;  for (auto& b : buf) std::fill (b.begin(), b.end(), 0.0f);  pos = 0;  lfo = 0.0; }
    void process (const FlangerP& p, float in, float& l, float& r)
    {
        lfo += p.rate / sr;  if (lfo >= 1.0) lfo -= 1.0;
        float outs[2];
        for (int c = 0; c < 2; ++c)
        {
            const float ph = (float) lfo + (c == 0 ? 0.0f : 0.25f);
            const float ms = 0.6f + p.depth * 5.0f * (0.5f + 0.5f * std::sin (2.0f * pi * ph));
            const float d = ms * 0.001f * sr;
            const float rp = (float) pos - d;
            const float rpw = rp < 0 ? rp + (float) size : rp;
            const int i0 = (int) rpw;  const float fr = rpw - (float) i0;
            const float y = buf[(size_t) c][(size_t) (i0 & mask)] * (1.0f - fr) + buf[(size_t) c][(size_t) ((i0 + 1) & mask)] * fr;
            buf[(size_t) c][(size_t) pos] = in + y * p.feedback * 0.95f;
            outs[c] = y;
        }
        pos = (pos + 1) & mask;
        l = in + (outs[0] - in) * p.mix * 0.5f + outs[0] * p.mix * 0.5f;
        r = in + (outs[1] - in) * p.mix * 0.5f + outs[1] * p.mix * 0.5f;
    }
private:
    static constexpr int size = 2048, mask = size - 1;
    std::array<std::vector<float>, 2> buf { std::vector<float> (size, 0.0f), std::vector<float> (size, 0.0f) };   // on the heap: keeps the engine small
    int pos = 0;  double lfo = 0.0;  float sr = 44100.0f;
};

// ---- the filter: twelve types ------------------------------------------------------------------------------------------------
// 0 Ladder LP 24, 1 Ladder LP 12, 2 LP 24, 3 LP 12, 4 HP 24, 5 HP 12, 6 BP 12, 7 BP 24, 8 Notch, 9 Comb +, 10 Comb -, 11 Vowel.
// The ladder is a saturating transistor-ladder model; 2..8 are zero-delay-feedback state-variable stages (two in series for the
// 24 dB slopes); the combs are tuned so their first peak sits at the cutoff; the vowel filter is Skweepy Cheep's (three formants).
inline constexpr int numFilterTypes = 12;
class BassFilter
{
public:
    void setSampleRate (double r)    { sr = (float) r;  vowel.setSampleRate (r);  reset(); }
    void reset()
    {
        s1 = s2 = s3 = s4 = 0.0f;  for (auto& v : ic) v = 0.0f;
        std::fill (comb.begin(), comb.end(), 0.0f);  cpos = 0;  vowel.reset();
    }
    void setCharacter (float resonance01, float drive01)
    {
        res = std::max (0.0f, std::min (1.0f, resonance01));
        ladderK = 4.0f * res;
        k = 2.0f - 1.94f * res;
        gainIn = 0.6f + 4.0f * std::max (0.0f, std::min (1.0f, drive01));
        gainOut = 1.0f / std::tanh (0.45f * gainIn + 0.3f);
        vowel.setCharacter (resonance01, drive01);
    }
    float process (int type, float x, float fc)
    {
        const float g = std::tan (pi * std::min (fc, 0.45f * sr) / sr);
        if (type <= 1)
        {
            const float G = g / (1.0f + g), H = 1.0f - G;
            const float S = H * (G * G * G * s1 + G * G * s2 + G * s3 + s4);
            const float in = x * gainIn * (1.0f + 0.35f * ladderK);
            const float u = std::tanh ((in - ladderK * S) / (1.0f + ladderK * G * G * G * G));
            const float y1 = G * u  + H * s1;  s1 = 2.0f * y1 - s1;
            const float y2 = G * y1 + H * s2;  s2 = 2.0f * y2 - s2;
            const float y3 = G * y2 + H * s3;  s3 = 2.0f * y3 - s3;
            const float y4 = G * y3 + H * s4;  s4 = 2.0f * y4 - s4;
            return (type == 0 ? y4 : y2) * gainOut;
        }
        if (type == 11) return vowel.process (FilterType::vowel, x, g);
        const float in = std::tanh (x * gainIn) * gainOut;
        if (type == 9 || type == 10)
        {
            const float d = std::max (2.0f, std::min ((float) (combSize - 2), sr / std::max (20.0f, fc)));
            float rp = (float) cpos - d;  if (rp < 0.0f) rp += (float) combSize;
            const int i0 = (int) rp;  const float fr = rp - (float) i0;
            const float y = comb[(size_t) (i0 & combMask)] * (1.0f - fr) + comb[(size_t) ((i0 + 1) & combMask)] * fr;
            const float fbk = (type == 9 ? 1.0f : -1.0f) * (0.2f + 0.78f * res);
            comb[(size_t) cpos] = in + fbk * y;  cpos = (cpos + 1) & combMask;
            return (in + fbk * y) * (1.0f - 0.5f * res);
        }
        float lp, bp, hp;
        svf (0, in, g, lp, bp, hp);
        switch (type)
        {
            case 3:  return lp;
            case 5:  return hp;
            case 6:  return bp * k;                                       // unity at the peak
            case 8:  return in - k * bp;
            case 2:  { float l2, b2, h2;  svf (1, lp, g, l2, b2, h2, 1.41f);  return l2; }
            case 4:  { float l2, b2, h2;  svf (1, hp, g, l2, b2, h2, 1.41f);  return h2; }
            case 7:  { float l2, b2, h2;  svf (1, bp * k, g, l2, b2, h2, 1.0f);  return b2; }      // a gentler second stage: steeper skirts, same peak
            default: return lp;
        }
    }
    void flushDenormals()
    {
        for (float* v : { &s1, &s2, &s3, &s4, &ic[0], &ic[1], &ic[2], &ic[3] }) if (std::abs (*v) < 1.0e-20f) *v = 0.0f;
        vowel.flushDenormals();
    }
private:
    void svf (int stage, float in, float g, float& lp, float& bp, float& hp, float kOverride = -1.0f)
    {
        const float kk = kOverride > 0.0f ? kOverride : k;
        float& a = ic[(size_t) stage * 2], & b = ic[(size_t) stage * 2 + 1];
        const float a1 = 1.0f / (1.0f + g * (g + kk)), a2 = g * a1, a3 = g * a2;
        const float v3 = in - b, v1 = a1 * a + a2 * v3, v2 = b + a2 * a + a3 * v3;
        a = 2.0f * v1 - a;  b = 2.0f * v2 - b;
        lp = v2;  bp = v1;  hp = in - kk * v1 - v2;
    }
    static constexpr int combSize = 8192, combMask = combSize - 1;
    std::vector<float> comb = std::vector<float> (combSize, 0.0f);   // on the heap: keeps the engine small
    int cpos = 0;
    float sr = 44100.0f, res = 0.0f, ladderK = 0.0f, k = 2.0f, gainIn = 1.0f, gainOut = 1.0f;
    float s1 = 0, s2 = 0, s3 = 0, s4 = 0;
    std::array<float, 4> ic {};
    VoiceFilter vowel;
};

// ---- the synth -------------------------------------------------------------------------------------------------------------
class BassEngine
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        (void) wt::Library::get();                                       // build the wavetables now, not on the audio thread later
        for (auto& e : eng)
        {
            e.filterEnv.setSampleRate (sr);  e.ampEnv.setSampleRate (sr);  e.idxEnv.setSampleRate (sr);
            e.filter.setSampleRate (sr);  e.filter.reset();  e.flanger.prepare (sr);
        }
        widthBuf.assign ((size_t) widthSize, 0.0f);
        shapesStale = true;
        reset();
    }
    void reset()
    {
        for (auto& e : eng)
        {
            e.filterEnv.reset();  e.ampEnv.reset();  e.idxEnv.reset();  e.filter.reset();
            e.posEnv = 0.0f;  e.dcIn = e.dcOut = 0.0f;
        }
        gate = false;  breath = 0.0f;  breathSmooth = 0.0f;  dyn = 0.0f;  wobPhase = 0.0;  wobNow = 1.0f;
        for (auto& r : run) { r.start (1u);  r.silence(); }
        for (auto& v : envNow) v = 0.0f;
        pitchOff = pitchOffT = 0.0f;  coreGain = coreGainT = 1.0f;  colour = colourT = 0.0f;  subGain = subGainT = 1.0f;
        gHigh = gHighT = 1.0f;  gLow = gLowT = 1.0f;  octNow = 0.0f;  seedNow = p.seed;  ctlCount = 0;  noteTime = 0.0;
        lowX.reset();  highX.reset();  alignX.reset();  sideX.reset();  bandIc[0] = bandIc[1] = 0.0f;
        std::fill (widthBuf.begin(), widthBuf.end(), 0.0f);  widthPos = 0;  bandsWere = false;
    }
    // a drawn shape, from the editor or a preset (not on the audio thread while it renders: the processor hands them over between blocks)
    void setShape (int e, const Shape& s) { if (e >= 0 && e < numEnvs) { rawShape[(size_t) e] = s;  shapesStale = true; } }
    const Shape& playedShape (int e) const { return shape[(size_t) std::max (0, std::min (numEnvs - 1, e))]; }
    float wobbleNow() const               { return wobNow; }
    void setParams (const Params& np)     { p = np;  refreshEngines(); }
    void setTempo (double bpm)            { hostBpm = bpm > 1.0 && bpm < 1000.0 ? bpm : 120.0; }

    // ---- what the MidiRouter calls ----
    void noteOn (int n, float velocity01, bool legato)
    {
        note = n;  velocity = clamp01 (0.8f + (clamp01 (velocity01) - 0.8f) * p.velSens);
        targetPitch = (float) n;
        const bool glide = p.glideMode == GlideMode::always || (p.glideMode == GlideMode::legato && legato) || (ctlGlide && legato);
        if (! glide || ! hasPlayed) pitch = targetPitch;
        if (! legato || ! gate)
        {
            const bool recent = samplesSinceBreath < 0.3 * sr;
            usesBreath = p.dynamics == Dynamics::breath || (p.dynamics == Dynamics::automatic && (recent || breathExpected));
            provisional = (p.dynamics == Dynamics::automatic && ! recent && breathExpected) ? (int) (0.012 * sr) : 0;
            const bool wasSilent = ! anyActive();
            for (auto& e : eng)
            {
                e.ampEnv.noteOn();  e.filterEnv.noteOn();  e.idxEnv.noteOn();  e.posEnv = 0.0f;  e.posStage = 0;
                if (e.p().lfo.retrigger) e.lfo.restart();
            }
            if (wasSilent) dyn = usesBreath ? std::min (dyn, curve (breath)) : velocity;
            if (wasSilent) wobPhase = 0.0;
            for (int k = 0; k < numEnvs; ++k) run[(size_t) k].start (++noteCount * 2654435761u + (uint32_t) k * 97u);
            noteTime = 0.0;  ctlCount = 0;
        }
        gate = true;  hasPlayed = true;
    }
    void noteOff()
    {
        gate = false;
        for (auto& e : eng) { e.ampEnv.noteOff();  e.filterEnv.noteOff();  e.idxEnv.noteOff(); }
    }
    void keyDown (int, float)  {}                          // one voice: the melodic line (noteOn / noteOff) plays it
    void keyUp (int)           {}
    void allNotesOff()         { noteOff(); }
    void setBreath (float v)
    {
        breath = clamp01 (v);  samplesSinceBreath = 0.0;  provisional = 0;
        if (gate && p.dynamics == Dynamics::automatic) usesBreath = true;
    }
    void setBreathExpected (bool e)                        { breathExpected = e; }
    void setPitchBendSemitones (float s)                   { bendTarget = s; }
    void setMod (float v)                                  { mod = clamp01 (v); }
    void setBrightness (float v)                           { brightness = clamp01 (v); }
    void setControllerGlide (bool active, float amount01)  { ctlGlide = active;  ctlGlideAmount = clamp01 (amount01); }

    // ---- status for the editor ----
    float currentLevel() const          { return levelMeter; }
    float breathLevel() const           { return breathSmooth; }
    float lfoNow (int k) const          { return eng[(size_t) k].lfoValue; }
    float cutoffNow (int k) const       { return eng[(size_t) k].ampEnv.isActive() ? eng[(size_t) k].lastCutoff : -1.0f; }   // Hz, -1 when silent
    int currentNote() const             { return anyActive() ? note : -1; }
    bool anyActive() const              { for (auto& e : eng) if (e.ampEnv.isActive()) return true;  return false; }
    float envPosition (int e) const     { return anyActive() ? (float) run[(size_t) e].position() : -1.0f; }     // 0..1 along the shape, -1 when silent
    float envValue (int e) const        { return envNow[(size_t) e]; }
    float seedPlaying() const           { return seedNow; }
    float crossoverLowHz() const        { return fLow; }
    float crossoverHighHz() const       { return fHigh; }

    void render (float* left, float* right, int numSamples)
    {
        auto slide = [this] (float ms) { return ms <= 0.5f ? 1.0f : 1.0f - std::exp (-1.0f / (0.001f * ms * (float) sr / 4.6f)); };
        const float glideCoef = slide (ctlGlide ? std::max (p.glideMs, 20.0f + 480.0f * ctlGlideAmount) : p.glideMs);
        const float glideFallCoef = slide (ctlGlide ? std::max (p.glideFallMs, 20.0f + 480.0f * ctlGlideAmount) : p.glideFallMs);
        const float octRiseCoef = slide (p.octRiseMs), octFallCoef = slide (p.octFallMs);
        const float ctlCoef = 1.0f - std::exp (-1.0f / (0.0015f * (float) sr));
        if (shapesStale || ! (p.mods == modsApplied))
        {
            for (int k = 0; k < numEnvs; ++k) modifyShape (rawShape[(size_t) k], shape[(size_t) k], p.mods);
            modsApplied = p.mods;  shapesStale = false;
        }
        const bool bands = p.bandsActive();
        if (bands && ! bandsWere)
        {
            lowX.reset();  highX.reset();  alignX.reset();  sideX.reset();  bandIc[0] = bandIc[1] = 0.0f;
            std::fill (widthBuf.begin(), widthBuf.end(), 0.0f);
            ctlCount = 0;
        }
        bandsWere = bands;
        const float bendCoef = 1.0f - std::exp (-1.0f / (0.004f * (float) sr));
        const float breathCoef = 1.0f - std::exp (-1.0f / (0.006f * (float) sr));
        for (auto& e : eng) e.configure (sr, hostBpm);
        const double wobInc = hostBpm / 60.0 * p.wobCyclesPerBeat / sr;
        const bool wobbling = p.wobFilter > 0.001f || p.wobMorph > 0.001f || p.wobGrit > 0.001f;
        for (int i = 0; i < numSamples; ++i)
        {
            wobPhase += wobInc;  if (wobPhase >= 1.0) wobPhase -= 1.0;
            wobNow = wobbling ? 0.5f + 0.5f * std::cos (2.0f * pi * (float) wobPhase) : 1.0f;
            pitch += (targetPitch - pitch) * (targetPitch >= pitch ? glideCoef : glideFallCoef);
            const float octTarget = 12.0f * (float) p.octShift;
            octNow += (octTarget - octNow) * (octTarget >= octNow ? octRiseCoef : octFallCoef);
            bend += (bendTarget - bend) * bendCoef;
            breathSmooth += (breath - breathSmooth) * breathCoef;
            samplesSinceBreath += 1.0;
            if (provisional > 0 && --provisional == 0 && samplesSinceBreath > 0.012 * sr) { usesBreath = false;  dyn = velocity; }
            const float target = usesBreath ? curve (breathSmooth) : velocity;
            dyn += (target - dyn) * (usesBreath ? 1.0f : 0.01f);

            vibPhase += 5.5 / sr;  if (vibPhase >= 1.0) vibPhase -= 1.0;
            const float vib = mod * p.modToVibrato * std::sin (2.0f * pi * (float) vibPhase);
            if (ctlCount <= 0) { ctlCount = ctlEvery;  controlTick (bands); }
            --ctlCount;
            pitchOff += (pitchOffT - pitchOff) * ctlCoef;  coreGain += (coreGainT - coreGain) * ctlCoef;
            colour += (colourT - colour) * ctlCoef;        subGain += (subGainT - subGain) * ctlCoef;
            const float basePitch = targetPitch + (pitch - targetPitch) * p.glideMix + octNow + pitchOff + bend + vib + 12.0f * (float) p.octave;
            const float open = std::max (usesBreath ? breathSmooth : velocity, brightness);   // breath, or how hard a key was hit

            float l = 0.0f, r = 0.0f;
            for (auto& e : eng)
            {
                if (! e.p().on || ! e.ampEnv.isActive()) { if (! e.p().on) e.ampEnv.reset();  continue; }
                float el, er;
                e.tick (basePitch, open, dyn, wobNow, colour, subGain, el, er);
                l += el;  r += er;
            }
            l *= coreGain;  r *= coreGain;
            if (bands)
            {
                gHigh += (gHighT - gHigh) * ctlCoef;  gLow += (gLowT - gLow) * ctlCoef;
                processBands (l, r);
            }
            l *= p.master;  r *= p.master;
            left[i] = softLimit (l);  right[i] = softLimit (r);
            levelMeter = std::max (levelMeter * 0.9995f, std::abs (left[i]));
        }
        for (auto& e : eng) e.filter.flushDenormals();
        if (bands) { lowX.flush();  highX.flush();  alignX.flush();  sideX.flush();  for (auto& v : bandIc) if (std::abs (v) < 1.0e-20f) v = 0.0f; }
    }

private:
    struct Engine
    {
        int kind = 0;
        const Params* all = nullptr;
        EngineP eff;                                              // this synth's settings as played: as set, plus what the seed does to them
        const EngineP& p() const            { return eff; }

        AnalogOsc o1, o2, subOsc;
        std::array<uint32_t, 4> wtPhase { 0u, 0x40000000u, 0x80000000u, 0xc0000000u };
        double fmPh[3] = { 0.0, 0.0, 0.0 };  float fmPrev1 = 0.0f, fmPrev2 = 0.0f, carPrev = 0.0f;
        Adsr filterEnv, ampEnv, idxEnv;
        BassFilter filter;
        Lfo lfo;  float lfoValue = 0.0f, lastCutoff = -1.0f;
        double ringPh = 0.0;
        float distHold = 0.0f;  int distCount = 0;  float toneState = 0.0f;
        Flanger flanger;
        float posEnv = 0.0f;  int posStage = 0;  float posAttC = 1.0f, posDecC = 1.0f;
        double lfoInc = 0.0;  float toneCoef = 1.0f, sr = 44100.0f;
        float dcIn = 0.0f, dcOut = 0.0f, gritLow = 0.0f, gritCoef = 0.02f;
        uint32_t noiseSeed = 22222u;

        void configure (double rate, double bpm)
        {
            sr = (float) rate;
            const auto& q = p();
            filterEnv.set (q.filter.att, q.filter.dec, q.filter.sus, q.filter.rel);
            ampEnv.set (q.amp.att, q.amp.dec, q.amp.sus, q.amp.rel);
            idxEnv.set (q.idxAtt, q.idxDec, q.idxSus, q.idxRel);
            filter.setCharacter (q.filter.resonance, q.filter.drive);
            lfoInc = (q.lfo.syncBeats > 0.0 ? bpm / 60.0 / q.lfo.syncBeats : (double) q.lfo.rate) / rate;
            toneCoef = 1.0f - std::exp (-2.0f * pi * q.dist.tone / sr);
            posAttC = 1.0f / std::max (1.0f, 0.001f * q.posAtt * sr);
            posDecC = 1.0f - std::exp (-1.0f / std::max (1.0f, 0.001f * q.posDec * sr / 4.6f));
            gritCoef = 1.0f - std::exp (-2.0f * pi * 140.0f / sr);
        }

        void tick (float basePitch, float breathOpen, float dyn, float wob, float colour, float subGain, float& outL, float& outR)
        {
            const auto& q = p();
            lfoValue = lfo.tick (q.lfo.shape, lfoInc);
            const float notePitch = basePitch + 12.0f * q.octave + q.semis + 0.01f * q.cents + q.lfo.toPitch * lfoValue;
            const double hz = 440.0 * std::exp2 ((notePitch - 69.0f) / 12.0f);
            const double inc = std::min (0.45, hz / sr);
            const float fe = filterEnv.tick();
            const float timbreMod = q.lfo.toTimbre * lfoValue + q.waveSweep * fe      // the LFO and the filter envelope sweep the wave,
                                  + 0.6f * all->wobMorph * (2.0f * wob - 1.0f)          // and so does the wobble,
                                  + colour;                                             // and the colour envelope

            // ---- the oscillators
            float x = 0.0f;
            if (kind == analog)
            {
                const float pw = std::max (0.04f, std::min (0.96f, q.pulseWidth + 0.3f * timbreMod));
                x = o1.morph (inc, q.shape + timbreMod, pw) * (1.0f - 0.5f * q.mix2);
                if (q.mix2 > 0.0f)
                    x += o2.tick (q.wave2, std::min (0.45, inc * (double) semisToRatio (q.semis2 + 0.01f * q.detune2)), pw) * q.mix2;
                x += subOsc.tick (q.subSquare ? (int) AnalogWave::square : (int) AnalogWave::sine, inc / (double) (1 << q.subOctave), 0.5f) * q.sub * subGain;
                if (q.noise > 0.0f) { noiseSeed = noiseSeed * 1664525u + 1013904223u;  x += ((float) (noiseSeed >> 8) / 8388608.0f - 1.0f) * q.noise * 0.5f; }
                x *= 0.55f;
            }
            else if (kind == wavetable)
            {
                // position: its own attack-decay envelope plus the LFO
                if (posStage == 0) { posEnv += posAttC;  if (posEnv >= 1.0f) { posEnv = 1.0f;  posStage = 1; } }
                else posEnv += (0.0f - posEnv) * posDecC;
                const auto& t = wt::Library::get().table (q.table);
                const auto pick = t.pick (q.position + q.posEnv * posEnv + timbreMod);
                const int n = std::max (1, std::min (4, q.voices));
                float sum = 0.0f;
                for (int v = 0; v < n; ++v)
                {
                    const float spread = n == 1 ? 0.0f : ((float) v / (float) (n - 1) - 0.5f) * 2.0f;
                    const double vinc = std::min (0.45, inc * (double) semisToRatio (spread * q.detune * 0.4f));
                    sum += t.read (pick, wtPhase[(size_t) v], wt::Table::mipFor ((float) vinc));
                    wtPhase[(size_t) v] += wt::toPhase (vinc);
                }
                x = sum / std::sqrt ((float) n);
                x += subOsc.tick ((int) AnalogWave::sine, inc * 0.5, 0.5f) * q.sub * subGain;
                x *= 0.75f;
            }
            else
            {
                // FM: three sine operators. Index in radians, shaped by its own envelope and the LFO.
                const float ie = idxEnv.tick();
                const float shape = std::max (0.0f, 1.0f - q.indexEnv + q.indexEnv * ie + timbreMod);
                const float i1 = q.index1 * 8.0f * shape, i2 = q.index2 * 8.0f * shape;
                const double inc1 = inc * q.ratio1, inc2 = inc * q.ratio2, incC = inc * q.carrierRatio;
                const float fb = q.feedback * 1.5f;
                float m1, m2, car;
                switch (q.algorithm)
                {
                    case 0:  // stack: 2 -> 1 -> carrier
                        m2 = std::sin (2.0f * pi * (float) fmPh[2] + fb * fmPrev2);
                        m1 = std::sin (2.0f * pi * (float) fmPh[1] + i2 * m2);
                        car = std::sin (2.0f * pi * (float) fmPh[0] + i1 * m1);
                        break;
                    case 1:  // pair: 1 and 2 both into the carrier
                        m2 = std::sin (2.0f * pi * (float) fmPh[2] + fb * fmPrev2);
                        m1 = std::sin (2.0f * pi * (float) fmPh[1]);
                        car = std::sin (2.0f * pi * (float) fmPh[0] + i1 * m1 + i2 * m2);
                        break;
                    case 2:  // twin: 1 -> carrier, and operator 2 as a second carrier (an octave or a fifth on top)
                        m2 = std::sin (2.0f * pi * (float) fmPh[2] + fb * fmPrev2) * q.index2;
                        m1 = std::sin (2.0f * pi * (float) fmPh[1]);
                        car = std::sin (2.0f * pi * (float) fmPh[0] + i1 * m1) + m2;
                        break;
                    case 3:  // growl: 1 -> carrier, the carrier feeding back into itself through 2's depth
                    default:
                        m2 = 0.0f;
                        m1 = std::sin (2.0f * pi * (float) fmPh[1] + fb * fmPrev1);
                        car = std::sin (2.0f * pi * (float) fmPh[0] + i1 * m1 + i2 * carPrev);
                        break;
                }
                fmPrev1 = 0.5f * (fmPrev1 + m1);  fmPrev2 = 0.5f * (fmPrev2 + m2);  carPrev = 0.5f * (carPrev + car);
                for (int k = 0; k < 3; ++k) { fmPh[k] += (k == 0 ? incC : k == 1 ? inc1 : inc2);  fmPh[k] -= std::floor (fmPh[k]); }
                x = car * 0.6f + subOsc.tick ((int) AnalogWave::sine, inc * 0.5, 0.5f) * q.sub * subGain * 0.6f;
            }

            // ---- ring modulator (before the filter, so the filter can tame it)
            if (q.ring.on)
            {
                const double rhz = q.ring.fixed ? (double) q.ring.hz : hz * q.ring.ratio;
                ringPh += rhz / sr;  ringPh -= std::floor (ringPh);
                x += (x * std::sin (2.0f * pi * (float) ringPh) - x) * q.ring.mix;
            }

            // ---- filter: envelope, key tracking, breath and the LFO move the cutoff, in octaves
            const float oct = 6.0f * q.filter.envAmount * fe + q.filter.keyTrack * (notePitch - 48.0f) / 12.0f
                            + 5.0f * q.filter.breath * (breathOpen - 0.5f) + 4.0f * q.lfo.toCutoff * lfoValue
                            - 5.5f * all->wobFilter * (1.0f - wob);
            const float fc = std::max (20.0f, std::min (0.45f * sr, q.filter.cutoff * std::exp2 (oct)));
            x = filter.process (q.filter.type, x, fc);
            lastCutoff = fc;

            // ---- the wobble's grit: the wave folds back on itself at the top of the swing. The lows go round it, so the bottom stays solid
            if (const float grit = all->wobGrit * wob; grit > 0.001f)
            {
                gritLow += (x - gritLow) * gritCoef;
                x = gritLow + std::sin ((x - gritLow) * (0.5f * pi) * (1.0f + 12.0f * grit)) * 0.6366f * (1.0f + 1.5f * grit);
            }

            // ---- amplitude, then distortion and the flanger
            const float amp = ampEnv.tick() * dyn * (1.0f - 0.5f * q.lfo.toAmp * (1.0f - lfoValue));
            x *= amp * q.level;
            if (q.dist.on)
            {
                const float d = distort (q.dist.type, x, q.dist.drive, distHold, distCount);
                toneState += (d - toneState) * toneCoef;
                x += (toneState - x) * q.dist.mix;
            }
            dcOut = x - dcIn + 0.9995f * dcOut;  dcIn = x;  x = dcOut;      // the ring mod and tube can leave DC
            if (q.flanger.on) flanger.process (q.flanger, x, outL, outR);
            else outL = outR = x;
        }
    };

    // the synths' settings as played: as set, plus the seed
    void refreshEngines()
    {
        for (auto& e : eng)
        {
            e.eff = p.engine[(size_t) e.kind];
            applyMutation (e.eff, e.kind, seedNow);
        }
    }

    // every few samples: move the twelve envelopes on and work out what each one does
    void controlTick (bool bands)
    {
        const double dt = (double) ctlEvery / sr;
        const bool sounding = anyActive();
        if (sounding) noteTime += dt;
        const double bar = 240.0 / hostBpm;
        float v[numEnvs];
        for (int k = 0; k < numEnvs; ++k)
        {
            EnvP q = p.env[(size_t) k];
            if (! isPitchEnv (k) && p.envSync) q.seconds = (float) (q.seconds * bar);
            // the pitch envelopes last as long as the sound (gate) or a set time (hold); the others follow the key
            const bool held = isPitchEnv (k) ? (p.pitchHold ? noteTime < 0.001 * (double) p.pitchHoldMs : true) : gate;
            if (sounding) v[k] = run[(size_t) k].advance (shape[(size_t) k], q, dt, held);
            else { v[k] = 0.0f;  run[(size_t) k].silence(); }
            envNow[(size_t) k] = v[k];
        }
        auto amt = [this] (int k) { return p.env[(size_t) k].amount; };
        auto body = [&] (int k) { return 1.0f - clamp01 (amt (k)) * (1.0f - v[k]); };

        const float impactPitch = p.pitchAbsolute ? (60.0f + amt (envPitchImpact) - targetPitch) : amt (envPitchImpact);
        pitchOffT = impactPitch * v[envPitchImpact] - amt (envPitchDrop) * v[envPitchDrop];
        coreGainT = body (envGain);
        subGainT = body (envBottom);
        const float hit = std::max (amt (envFilterImpact) * v[envFilterImpact], std::max (amt (envHighImpact) * v[envHighImpact], amt (envLowImpact) * v[envLowImpact]));
        colourT = amt (envColour) * v[envColour] + p.impactColour * hit;

        const float seedWas = seedNow;
        seedNow = p.seed + 8.0f * amt (envMutate) * v[envMutate];
        if (seedNow < seedWas || seedNow > seedWas)
        {
            refreshEngines();
            for (auto& e : eng) e.filter.setCharacter (e.eff.filter.resonance, e.eff.filter.drive);
        }

        if (! bands) return;
        gHighT = body (envHighBody) + p.impactOut * amt (envHighImpact) * v[envHighImpact];
        gLowT  = body (envLowBody)  + p.impactOut * amt (envLowImpact)  * v[envLowImpact];
        // the crossover points: a multiple of the note, a fixed frequency, or anywhere between
        const float noteHz = 440.0f * std::exp2 ((targetPitch + (pitch - targetPitch) * p.glideMix + octNow + 12.0f * (float) p.octave - 69.0f) / 12.0f);
        auto between = [this, noteHz] (float ratio, float fixed)
        {
            return std::exp (std::log (std::max (20.0f, ratio * noteHz)) * (1.0f - p.xMix) + std::log (std::max (20.0f, fixed)) * p.xMix);
        };
        fLow = std::max (30.0f, std::min (2000.0f, between (p.xLowRatio, p.xLowHz)));
        fHigh = std::max (fLow * 1.5f, std::min (16000.0f, between (p.xHighRatio, p.xHighHz)));
        lowX.set (fLow, (float) sr);  highX.set (fHigh, (float) sr);  alignX.set (fHigh, (float) sr);  sideX.set (fLow, (float) sr);
        // the band filter (it never touches the lows): each of its two envelopes closes it by its amount wherever its line is low,
        // so the impact envelope is the snap open at the start of a note and the body envelope is the movement after it
        const float openness = body (envFilterBody) * body (envFilterImpact);
        const float fc = 20000.0f * std::exp2 (-8.0f * (1.0f - openness));
        bandOn = amt (envFilterBody) > 0.0f || amt (envFilterImpact) > 0.0f;
        const float g = std::tan (pi * std::max (30.0f, std::min (0.45f * (float) sr, std::min (20000.0f, fc))) / (float) sr);
        bandK = 2.0f - 1.9f * clamp01 (p.bandRes);
        bandA1 = 1.0f / (1.0f + g * (g + bandK));  bandA2 = g * bandA1;  bandA3 = g * bandA2;
    }

    // the bands: the lows, the middle and the highs of the three synths together, each with its own level; the lows stay in the centre
    void processBands (float& l, float& r)
    {
        const float m = 0.5f * (l + r), s = 0.5f * (l - r);
        float low, rest;
        lowX.process (m, low, rest);
        if (bandOn)
        {
            const float v3 = rest - bandIc[1], v1 = bandA1 * bandIc[0] + bandA2 * v3, v2 = bandIc[1] + bandA2 * bandIc[0] + bandA3 * v3;
            bandIc[0] = 2.0f * v1 - bandIc[0];  bandIc[1] = 2.0f * v2 - bandIc[1];
            rest = v2;
        }
        float mid, high;
        highX.process (rest, mid, high);
        float la, lb;
        alignX.process (low, la, lb);                             // the lows pass the same phase turn as the rest, so the three add up flat
        low = (la + lb) * gLow;
        high *= gHigh;
        float sl, sh;
        sideX.process (s, sl, sh);                                // nothing below the low crossover is left or right
        float side = sh;
        if (p.width > 0.0f)
        {
            widthBuf[(size_t) widthPos] = high;
            widthLfo += 0.31 / sr;  if (widthLfo >= 1.0) widthLfo -= 1.0;
            const float d = (0.009f + 0.003f * std::sin (2.0f * pi * (float) widthLfo)) * (float) sr;
            float rp = (float) widthPos - d;  if (rp < 0.0f) rp += (float) widthSize;
            const int i0 = (int) rp;  const float fr = rp - (float) i0;
            side += p.width * 0.8f * (widthBuf[(size_t) (i0 & widthMask)] * (1.0f - fr) + widthBuf[(size_t) ((i0 + 1) & widthMask)] * fr);
            widthPos = (widthPos + 1) & widthMask;
        }
        const float mono = low + mid + high;
        l = mono + side;  r = mono - side;
    }

    float curve (float b) const          { return std::pow (clamp01 (b), p.breathCurve); }
    static float softLimit (float x)     { return std::abs (x) < 0.8f ? x : (x > 0 ? 1.0f : -1.0f) * (0.8f + 0.2f * std::tanh ((std::abs (x) - 0.8f) / 0.2f)); }

    Params p;
    std::array<Engine, numEngines> eng = [this]
    {
        std::array<Engine, numEngines> a;
        for (int k = 0; k < numEngines; ++k) { a[(size_t) k].kind = k;  a[(size_t) k].all = &p; }
        return a;
    }();
    double sr = 44100.0, hostBpm = 120.0, samplesSinceBreath = 1.0e9, vibPhase = 0.0, wobPhase = 0.0;
    float wobNow = 1.0f;
    int note = 48, provisional = 0;
    float pitch = 48.0f, targetPitch = 48.0f, bend = 0.0f, bendTarget = 0.0f;
    float velocity = 0.8f, breath = 0.0f, breathSmooth = 0.0f, dyn = 0.0f, mod = 0.0f, brightness = 0.0f, levelMeter = 0.0f;
    float ctlGlideAmount = 0.0f;
    bool gate = false, hasPlayed = false, usesBreath = false, breathExpected = false, ctlGlide = false;

    // the performance layer
    static constexpr int ctlEvery = 16, widthSize = 4096, widthMask = widthSize - 1;
    std::array<Shape, numEnvs> rawShape = [] { std::array<Shape, numEnvs> a;  for (int k = 0; k < numEnvs; ++k) a[(size_t) k] = libraryShape (defaultShapeIndex (k));  return a; }();
    std::array<Shape, numEnvs> shape = rawShape;                  // as played: the drawn shapes after the modifiers
    std::array<EnvRun, numEnvs> run;
    std::array<float, numEnvs> envNow {};
    Modifiers modsApplied;
    bool shapesStale = true, bandsWere = false, bandOn = false;
    int ctlCount = 0;  uint32_t noteCount = 0;
    double noteTime = 0.0, widthLfo = 0.0;
    float pitchOff = 0.0f, pitchOffT = 0.0f, coreGain = 1.0f, coreGainT = 1.0f, colour = 0.0f, colourT = 0.0f, subGain = 1.0f, subGainT = 1.0f;
    float gHigh = 1.0f, gHighT = 1.0f, gLow = 1.0f, gLowT = 1.0f, octNow = 0.0f, seedNow = 0.0f, fLow = 150.0f, fHigh = 1200.0f;
    CrossoverFilter lowX, highX, alignX, sideX;
    float bandIc[2] = { 0.0f, 0.0f }, bandA1 = 1.0f, bandA2 = 0.0f, bandA3 = 0.0f, bandK = 1.6f;
    std::vector<float> widthBuf = std::vector<float> ((size_t) widthSize, 0.0f);
    int widthPos = 0;
};

} // namespace skweepy::bass
