// Kiwibird: the sound engine.
//   three wavetable oscillators (position, two warps each, unison up to 16) + noise, two filters per voice, four envelopes,
//   four LFOs, four macros, a 24-slot modulation matrix, 16 polyphonic voices (poly / mono / legato, glide), and one extra
//   oscillator that only plays bass: monophonic whatever the voice mode, with its own envelope, glide, drive and tone.
//   A wind controller (NuRAD, EWI) plays one legato voice instead: see "a wind controller's one line" below.
// Framework-free, like the rest of the DSP. Oscillators and filters run at the sample rate, or 2x oversampled at High quality.
#pragma once

#include <algorithm>
#include <atomic>
#include <array>
#include <cmath>
#include <cstdint>

#include "../dsp/Effects.h"
#include "../dsp/Filters.h"
#include "WtLibrary.h"
#include "WtTypes.h"

namespace skweepy::wt
{

// ================================================================================================================================
// parameters (plain values; the plug-in fills them from its parameter tree each block)
// ================================================================================================================================
struct OscP
{
    bool on = false;
    int table = 0;
    float pos = 0.0f, level = 0.7f, pan = 0.0f;
    int octave = 0;
    float semi = 0.0f, fine = 0.0f;
    int warp[2] = { 0, 0 };
    float warpAmt[2] = { 0.0f, 0.0f };
    int unison = 1;
    float detune = 0.25f, blend = 0.75f, spread = 0.5f, phase = 0.0f, rand = 1.0f;
};
struct NoiseP  { bool on = false; int type = 0; float level = 0.3f, pan = 0.0f; };
struct FilterP { bool on = false; int type = 0; float cutoff = 2000.0f, res = 0.2f, drive = 0.0f, mix = 1.0f, key = 0.0f; bool route[4] = { true, true, true, true }; };   // routes: A B C noise
struct EnvP    { float delay = 0.0f, attack = 1.0f, hold = 0.0f, decay = 300.0f, sustain = 0.8f, release = 100.0f; };                // ms; sustain 0..1
struct LfoP    { int shape = 0, sync = 0, mode = 0; float rate = 2.0f, rise = 0.0f, smooth = 0.0f, phase = 0.0f; bool bipolar = true; };
struct SlotP   { int src = 0, dst = 0, aux = 0; float amount = 0.0f; bool bipolar = false; };
struct BassP
{
    bool on = false;
    int shape = 0, octave = -1, priority = 0;
    float level = 0.7f, glide = 0.0f, drive = 0.0f, tone = 3000.0f, minHz = 40.0f, attack = 3.0f, release = 80.0f;   // glide, attack and release in ms
};

struct Params
{
    OscP osc[numOsc];
    NoiseP noise;
    BassP bass;
    FilterP filt[numFilters];
    bool serial = false;                         // filter 2 also takes the output of filter 1
    EnvP env[numEnv];                            // env 1 is the amplitude envelope
    LfoP lfo[numLfo];
    float macro[numMacro] = { 0.0f, 0.0f, 0.0f, 0.0f };
    SlotP slot[numSlots];
    float master = 0.5f, tune = 0.0f, bendRange = 2.0f, velocity = 0.6f, glideMs = 0.0f;
    float breathBright = 0.5f;                           // how far a wind controller's breath moves the low-pass filters (1 = four octaves)
    int voices = 16, voiceMode = 0, glideMode = 0;       // voice mode: 0 poly, 1 mono, 2 legato; glide: 0 off, 1 always, 2 legato only
    int oversample = 1;                                  // 1 (the default) or 2 (High quality): the oscillators and filters run at this multiple of the sample rate
    bool delayOn = false;
    float delayTime = 350.0f, delayFeedback = 0.35f, delayMix = 0.3f;

    Params()   { osc[0].on = true; }
};

// ================================================================================================================================
namespace detail
{
    constexpr float pi = 3.14159265358979f;
    constexpr double twoPi = 6.283185307179586;

    inline float clamp01 (float v)               { return std::max (0.0f, std::min (1.0f, v)); }
    inline bool differs (float a, float b)        { return a < b || b < a; }      // an exact comparison, on purpose (a cache is valid only for the very same value)
    inline bool isZero (float a)                  { return ! (a < 0.0f || a > 0.0f); }
    inline float clampf (float v, float lo, float hi) { return std::max (lo, std::min (hi, v)); }
    inline double wrap1 (double x)               { return x - std::floor (x); }
    inline float coefFor (double rate, float ms, float k) { return 1.0f - std::exp (-k / std::max (1.0f, 0.001f * ms * (float) rate)); }
    inline double glideCoefFor (double rate, float ms)      { return ms > 0.5f ? 1.0 - std::exp (-1.0 / (0.001 * (double) ms / 3.0 * rate)) : 1.0; }   // 95 % of the way after ms
    inline bool isLowPass (int filterKind)                  { return filterKind == fLadder24 || filterKind == fLow12 || filterKind == fLow24 || filterKind == fLow6; }

    // ---- envelope: delay, attack, hold, decay, sustain, release ---------------------------------------------------------------
    class Env
    {
    public:
        void setRate (double r)      { rate = r; }
        void set (const EnvP& p)
        {
            delayN = (int) (0.001 * p.delay * rate);  holdN = (int) (0.001 * p.hold * rate);
            aC = coefFor (rate, p.attack, 1.4663f);  dC = coefFor (rate, p.decay, 4.6052f);  rC = coefFor (rate, p.release, 4.6052f);
            sustain = clamp01 (p.sustain);
        }
        void noteOn()                { stage = delayN > 0 ? Stage::delay : Stage::attack; counter = 0; }
        void noteOff()               { if (stage != Stage::idle) stage = Stage::release; }
        void reset()                 { stage = Stage::idle; value = 0.0f; counter = 0; }
        bool active() const          { return stage != Stage::idle; }
        float current() const        { return value; }
        float tick()
        {
            switch (stage)
            {
                case Stage::idle:    return 0.0f;
                case Stage::delay:   if (++counter >= delayN) stage = Stage::attack; break;
                case Stage::attack:  value += (1.3f - value) * aC;  if (value >= 1.0f) { value = 1.0f; counter = 0; stage = holdN > 0 ? Stage::hold : Stage::decay; } break;
                case Stage::hold:    if (++counter >= holdN) stage = Stage::decay; break;
                case Stage::decay:   value += (sustain - value) * dC;  if (std::abs (value - sustain) < 1.0e-4f) stage = Stage::sustain; break;
                case Stage::sustain: value += (sustain - value) * 0.01f; break;
                case Stage::release: value -= value * rC;  if (value < 1.0e-4f) { value = 0.0f; stage = Stage::idle; } break;
            }
            return value;
        }
    private:
        enum class Stage { idle, delay, attack, hold, decay, sustain, release } stage = Stage::idle;
        double rate = 44100.0;
        int delayN = 0, holdN = 0, counter = 0;
        float aC = 0.1f, dC = 0.01f, rC = 0.01f, sustain = 0.8f, value = 0.0f;
    };

    // ---- LFO state and wave ----------------------------------------------------------------------------------------------------
    struct LfoState
    {
        double phase = 0.0;
        float a = 0.0f, b = 0.0f, smoothed = 0.0f;           // random values: previous and next
        float riseN = 0.0f;                                  // samples since the start
        bool done = false;
        uint32_t rng = 0x1234abcdu;

        void seed (uint32_t s)    { rng = s ? s : 1u; a = 0.0f; b = nextRandom(); }
        float nextRandom()        { rng = rng * 1664525u + 1013904223u; return (float) (int32_t) rng * (1.0f / 2147483648.0f); }
        void restart (float startPhase)  { phase = startPhase; riseN = 0.0f; done = false; a = b; b = nextRandom(); }
        // advance by inc cycles; one-shot LFOs stop at the end of the first cycle
        void advance (double inc, bool oneShot)
        {
            if (done) return;
            phase += inc;
            if (phase >= 1.0)
            {
                if (oneShot) { phase = 1.0 - 1.0e-9; done = true; return; }
                phase -= std::floor (phase);
                a = b; b = nextRandom();
            }
        }
        float wave (int shape, double offset) const
        {
            const double ph = wrap1 (phase + offset);
            switch (shape)
            {
                case lsTriangle: return (float) (ph < 0.5 ? 4.0 * ph - 1.0 : 3.0 - 4.0 * ph);
                case lsSawUp:    return (float) (2.0 * ph - 1.0);
                case lsSawDown:  return (float) (1.0 - 2.0 * ph);
                case lsSquare:   return ph < 0.5 ? 1.0f : -1.0f;
                case lsRandom:   return b;
                case lsSmoothRandom: { const float t = (float) ph; const float s = t * t * (3.0f - 2.0f * t); return a + (b - a) * s; }
                case lsSine:
                default:         return (float) std::sin (twoPi * ph);
            }
        }
    };

    // ---- the filters: the shared voice filter plus 24 dB cascades, 6 dB, peak, vowel and combs --------------------------------
    class WtFilter
    {
    public:
        void prepare (double osRate) { setRate (osRate); buf.assign (8192, 0.0f); used = 0; reset(); }
        void setRate (double osRate) { rate = (float) osRate; a.setSampleRate (osRate); b.setSampleRate (osRate); }
        // clears only the part of the comb's delay line that has been written since the last reset: nothing at all when no comb ran,
        // so starting a note no longer wipes 32 KB per filter on the audio thread
        void reset()                 { a.reset(); b.reset(); lp = 0.0f; std::fill (buf.begin(), buf.begin() + used, 0.0f); w = 0; used = 0; }
        void setCharacter (float res, float drive)  { resonance = res; a.setCharacter (res, drive); b.setCharacter (res * 0.7f, drive); }
        void flush()                 { a.flushDenormals(); b.flushDenormals(); if (std::abs (lp) < 1.0e-20f) lp = 0.0f; }

        // g = tan (pi fc / rate)
        float process (int kind, float x, float g, float cutoffHz)
        {
            switch (kind)
            {
                case fLadder24: return a.process (FilterType::ladder24, x, g);
                case fLow12:    return a.process (FilterType::lowPass12, x, g);
                case fLow24:    return b.process (FilterType::lowPass12, a.process (FilterType::lowPass12, x, g), g);
                case fLow6:     return onePole (x, g);
                case fHigh12:   return a.process (FilterType::highPass12, x, g);
                case fHigh24:   return b.process (FilterType::highPass12, a.process (FilterType::highPass12, x, g), g);
                case fHigh6:    return x - onePole (x, g);
                case fBand12:   return a.process (FilterType::bandPass12, x, g);
                case fBand24:   return b.process (FilterType::bandPass12, a.process (FilterType::bandPass12, x, g), g);
                case fNotch:    return a.process (FilterType::notch12, x, g);
                case fPeak:     return x + a.process (FilterType::bandPass12, x, g) * (0.4f + 4.0f * resonance);
                case fVowel:    return a.process (FilterType::vowel, x, g);
                case fCombP:
                case fCombM:    return comb (x, cutoffHz, kind == fCombP ? 1.0f : -1.0f);
                default:        return x;
            }
        }
    private:
        float onePole (float x, float g)   { const float G = g / (1.0f + g), v = (x - lp) * G, y = v + lp; lp = y + v; return y; }
        float comb (float x, float hz, float sign)
        {
            const float d = std::max (2.0f, std::min (8000.0f, rate / std::max (20.0f, hz)));
            float r = (float) w - d; if (r < 0.0f) r += 8192.0f;
            const int i0 = (int) r, i1 = (i0 + 1) & 8191; const float f = r - (float) i0;
            const float delayed = buf[(size_t) i0] + (buf[(size_t) i1] - buf[(size_t) i0]) * f;
            const float fb = sign * std::min (0.96f, 0.15f + 0.8f * resonance);
            const float y = x + fb * delayed;
            buf[(size_t) w] = std::tanh (y);
            w = (w + 1) & 8191;
            used = std::max (used, w == 0 ? 8192 : w);
            return y * (1.0f - 0.55f * std::abs (fb));
        }
        VoiceFilter a, b;
        std::vector<float> buf;
        int w = 0, used = 0;
        float rate = 88200.0f, lp = 0.0f, resonance = 0.2f;
    };

    // ---- the wavetable oscillator with its unison ------------------------------------------------------------------------------
    struct UniCache
    {
        int n = 0;
        float blend = -1.0f, spread = -9.0f, pan = -9.0f, range = -1.0f;
        std::array<float, maxUnison> w {}, gl {}, gr {};          // w: the weights, normalised to unit power
        std::array<double, maxUnison> ratio {};
    };
    struct OscState
    {
        std::array<uint32_t, maxUnison> ph {};            // 32-bit fixed-point phases
        float last = 0.0f;
        float lastDet = -1.0f, lastRange = 0.0f, lastNote = -1.0e9f;
        double lastInc = 0.0;
        UniCache uc;
    };
    // the values of one oscillator for this sample (parameters plus modulation)
    struct OscFrame
    {
        const Table* table = nullptr;
        float pos = 0.0f, level = 0.0f, balL = 1.0f, balR = 1.0f;
        int warp[2] = { 0, 0 };
        float amt[2] = { 0.0f, 0.0f };
        int n = 1;
        double inc = 0.0;                    // cycles per oversampled sample
        float mipScale = 1.0f;
        // worked out once per control period, not per sample: the table frames to read, and each unison voice's step and mip
        Table::Pick pick {};
        std::array<uint32_t, maxUnison> step {};
        std::array<int, maxUnison> mip {};
        void prepareVoices (const UniCache& u)
        {
            pick = table->pick (pos);
            for (int i = 0; i < n; ++i)
            {
                const double incI = inc * u.ratio[(size_t) i];
                step[(size_t) i] = toPhase (incI);
                mip[(size_t) i] = Table::mipFor ((float) incI * mipScale);
            }
        }
    };

    inline float foldTri (float y)           { for (int i = 0; i < 8 && std::abs (y) > 1.0f; ++i) y = (y > 0.0f ? 2.0f : -2.0f) - y; return y; }

    inline double phaseWarp (int type, double ph, float a, float cross, float self)
    {
        switch (type)
        {
            case wBendP:  return std::pow (ph, 1.0 + 3.0 * a);
            case wBendM:  return 1.0 - std::pow (1.0 - ph, 1.0 + 3.0 * a);
            case wBendPM: return ph < 0.5 ? 0.5 * std::pow (2.0 * ph, 1.0 + 3.0 * a) : 1.0 - 0.5 * std::pow (2.0 * (1.0 - ph), 1.0 + 3.0 * a);
            case wAsymP:  { const double c = 0.5 - 0.48 * a; return ph < c ? ph * 0.5 / c : 0.5 + (ph - c) * 0.5 / (1.0 - c); }
            case wAsymM:  { const double c = 0.5 + 0.48 * a; return ph < c ? ph * 0.5 / c : 0.5 + (ph - c) * 0.5 / (1.0 - c); }
            case wPwm:    return std::min (ph / (1.0 - 0.95 * a), 1.0 - 1.0e-9);
            case wSync:   return wrap1 (ph * (1.0 + 7.0 * a));
            case wFmSelf: return wrap1 (ph + 0.5 * a * self);
            case wFmPrev: return wrap1 (ph + 0.5 * a * cross);
            default:      return ph;
        }
    }
    inline float mipFactor (int type, float a)
    {
        switch (type)
        {
            case wBendP: case wBendM: case wBendPM: return 1.0f + 2.0f * a;
            case wAsymP: case wAsymM:               return 1.0f + 5.0f * a;
            case wPwm:                              return 1.0f / (1.0f - 0.95f * a);
            case wSync:                             return 1.0f + 7.0f * a;
            case wFmSelf: case wFmPrev:             return 1.0f + 3.0f * a;
            default:                                return 1.0f;
        }
    }

    inline void updateUnison (UniCache& u, int n, float blend, float spread, float range)
    {
        const bool shape = n != u.n || std::abs (blend - u.blend) > 1.0e-3f || std::abs (spread - u.spread) > 1.0e-3f;
        if (shape)
        {
            u.n = n;  u.blend = blend;  u.spread = spread;
            float sum = 0.0f;
            std::array<float, maxUnison> uu {};
            for (int i = 0; i < n; ++i)
            {
                uu[(size_t) i] = n > 1 ? 2.0f * (float) i / (float) (n - 1) - 1.0f : 0.0f;
                const float c = 1.0f - std::abs (uu[(size_t) i]);
                u.w[(size_t) i] = (1.0f - blend) * c * c + blend;
                sum += u.w[(size_t) i] * u.w[(size_t) i];
            }
            const float norm = 1.0f / std::sqrt (std::max (1.0e-6f, sum));
            for (int i = 0; i < n; ++i) u.w[(size_t) i] *= norm;
            int stride = std::max (1, n / 2 + 1);                                    // pan order: coprime stride, so pitch and pan do not line up
            auto gcd = [] (int x, int y) { while (y) { const int t = x % y; x = y; y = t; } return x; };
            while (n > 2 && gcd (stride, n) != 1) ++stride;
            for (int i = 0; i < n; ++i)
            {
                const float p = clampf (spread * uu[(size_t) ((i * stride) % n)], -1.0f, 1.0f);
                const float th = (p + 1.0f) * pi * 0.25f;
                u.gl[(size_t) i] = u.w[(size_t) i] * std::cos (th) * 1.41421356f;
                u.gr[(size_t) i] = u.w[(size_t) i] * std::sin (th) * 1.41421356f;
            }
            u.range = -1.0f;                                                         // force the detune ratios below
        }
        if (std::abs (range - u.range) > 0.01f)
        {
            u.range = range;
            for (int i = 0; i < n; ++i)
            {
                const float uu = n > 1 ? 2.0f * (float) i / (float) (n - 1) - 1.0f : 0.0f;
                u.ratio[(size_t) i] = std::exp2 ((double) (range * uu) / 1200.0);
            }
        }
    }

    // one oversampled sample of an oscillator; returns the mono sum, adds the stereo pair
    inline float oscSub (OscState& s, const OscFrame& f, float cross, float& L, float& R)
    {
        const Table& tab = *f.table;
        const Table::Pick& pk = f.pick;
        float accL = 0.0f, accR = 0.0f, accM = 0.0f;
        const UniCache& u = s.uc;
        const bool anyWarp = f.warp[0] != wOff || f.warp[1] != wOff;
        if (! anyWarp)                                                       // the common case: a tight loop, nothing but reads
        {
            V4 vL = V4::splat (0.0f), vR = vL, vM = vL;                       // four lanes each, summed once at the end
            for (int i = 0; i < f.n; ++i)
            {
                const uint32_t phase = s.ph[(size_t) i];
                const V4 t = tab.taps (pk, phase, f.mip[(size_t) i]);
                vL = vL + t * V4::splat (u.gl[(size_t) i]);  vR = vR + t * V4::splat (u.gr[(size_t) i]);  vM = vM + t * V4::splat (u.w[(size_t) i]);
                s.ph[(size_t) i] = phase + f.step[(size_t) i];
            }
            accL = vL.sum();  accR = vR.sum();  accM = vM.sum();
        }
        else for (int i = 0; i < f.n; ++i)
        {
            const uint32_t phase = s.ph[(size_t) i];
            const double ph0 = fromPhase (phase);
            const int mip = f.mip[(size_t) i];
            double q = ph0;
            for (int k = 0; k < 2; ++k) if (f.warp[k] != wOff && f.amt[k] > 0.001f) q = phaseWarp (f.warp[k], q, f.amt[k], cross, s.last);
            float x = tab.read (pk, toPhase (q), mip);
            for (int k = 0; k < 2; ++k)
            {
                const float a = f.amt[k];
                if (a <= 0.001f) continue;
                switch (f.warp[k])
                {
                    case wMirror:   x += (tab.read (pk, toPhase (ph0 < 0.5 ? 2.0 * ph0 : 2.0 - 2.0 * ph0), mip) - x) * a; break;
                    case wFlip:     x *= ph0 < 0.5 ? 1.0f : 1.0f - 2.0f * a; break;
                    case wQuantize: { const float steps = 1.0f + (1.0f - a) * (1.0f - a) * 126.0f; x = std::round (x * steps) / steps; break; }
                    case wFold:     x = foldTri (x * (1.0f + 7.0f * a)); break;
                    case wAmPrev:   x *= (1.0f - a) + a * 0.5f * (1.0f + cross); break;
                    case wRmPrev:   x *= (1.0f - a) + a * cross; break;
                    default: break;
                }
            }
            accL += x * u.gl[(size_t) i];  accR += x * u.gr[(size_t) i];  accM += x * u.w[(size_t) i];
            s.ph[(size_t) i] = phase + f.step[(size_t) i];
        }
        const float m = accM;
        s.last = m;
        L += accL * f.balL * f.level;  R += accR * f.balR * f.level;
        return m;
    }

    inline float polyBlep (double t, double dt)
    {
        if (t < dt)       { const double x = t / dt;         return (float) (x + x - x * x - 1.0); }
        if (t > 1.0 - dt) { const double x = (t - 1.0) / dt; return (float) (x * x + x + x + 1.0); }
        return 0.0f;
    }
} // namespace detail

// ================================================================================================================================
// the engine
// ================================================================================================================================
class Engine
{
public:
    Params params;

    void prepare (double sampleRate)
    {
        sr = sampleRate;  osRate = 2.0 * sampleRate;  osFactor = 2;
        (void) Library::get();                                         // build the tables now, not on the audio thread
        breathCoef = 1.0f - std::exp (-1.0f / (0.008f * (float) sr));       // 8 ms: quick enough for tonguing, and the 127 steps of a breath CC are not heard
        for (int v = 0; v < maxVoices; ++v) voices[v].prepare (sr, osRate, 0x9e3779b9u * (uint32_t) (v + 1));
        for (int i = 0; i < numLfo; ++i) glfo[i].seed (0x51ed270bu + (uint32_t) i * 7919u);
        decL.reset();  decR.reset();
        delay.prepare (sr);
        reset();
    }

    void reset()
    {
        for (auto& v : voices) v.reset();
        numHeld = 0;  pedal = false;  order = 0;
        bendNorm = bendTarget = 0.0f;  modV = modTarget = atV = atTarget = 0.0f;
        for (auto& m : macroSm) m = 0.0f;
        macroPrimed = false;
        bass = Bass();
        bassLp1 = bassLp2 = bassDcx = 0.0f;
        lastTarget = 60.0;  hasPlayed = false;
        windActive = false;  lipTarget = lipV = 0.0f;  windPhase = 0.0;  windGlideMs = 0.0f;
        delay.reset();
    }

    // ---- performance input -------------------------------------------------------------------------------------------------------
    void noteOn (int note, float velocity01, int channel = 0)
    {
        const float vel = detail::clamp01 (velocity01);
        noteChan[note & 127] = (uint8_t) (channel & 15);
        for (int i = 0; i < numHeld; ++i) if (held[i].note == note) { removeHeldAt (i); break; }
        const bool wasEmpty = numHeld == 0;
        if (numHeld == maxHeld) removeHeldAt (0);
        held[numHeld++] = { note, vel, true, ++order };
        selectBass (wasEmpty);

        if (params.voiceMode == 0) startPoly (note, vel);
        else                       startMono (note, vel, ! wasEmpty);
        lastTarget = (double) note;
        hasPlayed = true;
    }

    void noteOff (int note)
    {
        int idx = -1;
        for (int i = 0; i < numHeld; ++i) if (held[i].note == note && held[i].down) { idx = i; break; }
        if (idx < 0) return;
        if (pedal) { held[idx].down = false; return; }                    // let go later, with the pedal
        releaseKey (idx);
    }

    void setSustain (bool on)
    {
        if (on == pedal) return;
        pedal = on;
        if (! pedal)
            for (int i = numHeld - 1; i >= 0; --i)
                if (! held[i].down) releaseKey (i);
    }

    void allNotesOff()
    {
        numHeld = 0;  pedal = false;
        for (auto& v : voices) v.release();
        bass.gate = false;
    }

    void setPitchBend (float norm)       { bendTarget = detail::clampf (norm, -1.0f, 1.0f); }      // -1..1
    void setModWheel (float v)           { modTarget = detail::clamp01 (v); }
    void setAftertouch (float v)         { atTarget = detail::clamp01 (v); }
    // wind and MPE controllers (see midi/PolyMidi.h): breath as one level for every voice; each MPE note's own bend, pressure and slide
    void setChannelExpression (int ch, float bendSemitones, float pressure, float slide)
    {
        chanBend[ch & 15] = bendSemitones;  chanPress[ch & 15] = detail::clamp01 (pressure);  chanSlide[ch & 15] = detail::clamp01 (slide);
    }
    void setPerNotePressure (bool on)    { perNotePressure = on; }
    void setBreath (float v)             { breathTarget = detail::clamp01 (v); }
    void setBreathOn (bool on)           { breathOn = on; }

    // ---- a wind controller's one line (NuRAD, EWI; see midi/PolyMidi.h) -------------------------------------------------------------
    // While one is playing, the plug-in sends its line here and keeps noteOn / noteOff away. The line is ONE legato voice
    // (the mono voice), whatever the voice mode: a tongued note starts it, a slur moves its pitch and restarts nothing, the end
    // of the breath releases it. The breath is the loudness, and it opens the low-pass filters (Params::breathBright). The lip
    // adds a vibrato. The bass oscillator follows the same line. With no wind controller none of this runs.
    static constexpr float windVibratoHz = 5.5f, windVibratoCents = 35.0f;         // the lip's vibrato: its rate, and its depth each way at full lip
    static constexpr float windBiteGlideMs = 250.0f;                               // the longest bite glide when the preset's glide time is zero
    static constexpr float breathBrightOctaves = 4.0f, breathBrightPivot = 0.75f;  // at this breath the filters are where the preset put them

    // true while a wind controller plays (the breath then counts even before any has come). Starting lets go of the keys
    // that were sounding. Stopping leaves the line's note sounding, as a key that is down: its note-off will let it go.
    void setWind (bool on)
    {
        if (on == windActive) return;
        windActive = on;  windGlideMs = 0.0f;
        if (on) allNotesOff();
        else    voices[0].fromMono = params.voiceMode != 0;
    }
    bool windPlaying() const             { return windActive; }
    void setLip (float v)                { lipTarget = detail::clamp01 (v); }        // the lip sensor: vibrato depth, 0..1

    // a tongued note: the voice starts, with its envelopes (channel -1: the note keeps the channel it had)
    void windNoteOn (int note, float velocity01, int channel = -1)
    {
        const float vel = detail::clamp01 (velocity01);
        if (channel >= 0) noteChan[note & 127] = (uint8_t) (channel & 15);
        numHeld = 0;
        held[numHeld++] = { note, vel, true, ++order };
        selectBass (true);                                                         // the bass starts the phrase on pitch
        windGlideMs = hasPlayed && glideWanted (false) ? params.glideMs : 0.0f;    // only a preset that always glides slides into a tongued note
        startMono (note, vel, false);
        lastTarget = (double) note;
        hasPlayed = true;
    }

    // a slur: the sounding voice moves to the note over glideMs (0: at once); its envelopes, its LFOs and its level carry on
    void windSlur (int note, float velocity01, float glideMs, int channel = -1)
    {
        Voice& v = voices[0];
        if (! (v.active && v.gate) || numHeld == 0) { windNoteOn (note, velocity01, channel);  return; }    // nothing sounding to slur from
        const float vel = held[0].vel;                                             // the phrase keeps its tongued note's velocity: a new one would be a step in level
        if (channel >= 0) noteChan[note & 127] = (uint8_t) (channel & 15);
        numHeld = 0;
        held[numHeld++] = { note, vel, true, ++order };
        selectBass (false);                                                        // the bass moves with the line
        windGlideMs = std::max (0.0f, glideMs);
        v.slurTo (note, windGlideMs > 0.5f, order);
        lastTarget = (double) note;
    }

    // the breath stopped: release
    void windNoteOff()
    {
        numHeld = 0;
        for (auto& v : voices) if (v.gate) v.release();
        bass.gate = false;
    }

    // how long a slur should glide. A preset that glides keeps its own time. Otherwise only the bite glides: harder is
    // longer, up to the preset's glide time, or up to windBiteGlideMs where that is zero.
    float windSlurGlideMs (bool bitten, float bite01) const
    {
        if (params.glideMs > 0.5f && params.glideMode != 0) return params.glideMs;
        return bitten ? detail::clamp01 (bite01) * (params.glideMs > 0.5f ? params.glideMs : windBiteGlideMs) : 0.0f;
    }
    // the velocity a held key was played with (a wind controller taking over a sounding note keeps it)
    float keyVelocity (int note) const
    {
        for (int i = 0; i < numHeld; ++i) if (held[i].note == note) return held[i].vel;
        return 0.8f;
    }
    // a wavetable the user loaded, for "User Wavetable" (the caller keeps it alive while it is set)
    void setUserTable (int osc, const Table* t)  { if (osc >= 0 && osc < numOsc) userTable[osc].store (t, std::memory_order_release); }
    const Table* getUserTable (int osc) const    { return osc >= 0 && osc < numOsc ? userTable[osc].load (std::memory_order_acquire) : nullptr; }
    void setTempo (double bpm, double ppqAtBlockStart)  { hostBpm = bpm > 1.0 && bpm < 1000.0 ? bpm : 120.0; hostPpq = ppqAtBlockStart; }

    // ---- status ------------------------------------------------------------------------------------------------------------------
    int  soundingVoices() const          { int n = 0; for (auto& v : voices) n += v.active ? 1 : 0; return n; }
    bool bassSounding() const            { return bass.env > 1.0e-3f; }
    float bassNoteNow() const            { return (float) bass.target; }
    float currentLevel() const           { return levelMeter; }
    float modWheelNow() const            { return modV; }

    // ---- for the MAP panel: the envelopes and LFOs of the newest sounding voice, as of the last render -----------------------------
    // bit i set: that modulator runs even when no slot of the matrix reads it (bits 0-3 the envelopes, 4-7 the LFOs)
    void watchModulators (unsigned mask)  { watchMask = mask; }
    float envelopeNow (int i) const      { return i >= 0 && i < numEnv ? modNow[i] : 0.0f; }             // 0..1
    float lfoNow (int i) const           { return i >= 0 && i < numLfo ? modNow[numEnv + i] : 0.0f; }    // -1..+1 (0..1 when the LFO is set one-way)

    // ---- audio ---------------------------------------------------------------------------------------------------------------------
    void render (float* left, float* right, int numSamples)
    {
        const Params& p = params;
        Ctl c;
        const int os = std::max (1, std::min (2, p.oversample));
        if (os != osFactor)
        {
            osFactor = os;  osRate = sr * os;
            for (auto& v : voices) for (auto& f : v.filt) for (auto& ch : f) ch.setRate (osRate);
        }
        c.sr = sr;  c.osRate = osRate;  c.os = os;
        for (int k = 0; k < numOsc; ++k)
        {
            const Table* user = userTable[k].load (std::memory_order_acquire);
            c.table[k] = p.osc[k].table == Library::userIndex() && user != nullptr && ! user->empty() ? user : &Library::get().table (p.osc[k].table);
        }
        for (int d = 0; d < numDests; ++d) c.scale[(size_t) d] = destScale (d);
        for (int sl = 0; sl < numSlots; ++sl)
        {
            const auto& q = p.slot[sl];
            if (q.src == sNone || q.dst == dNone || detail::isZero (q.amount)) continue;
            c.slots[(size_t) c.numActive++] = { q.src, q.dst, q.aux, q.bipolar, q.amount * c.scale[(size_t) q.dst] };
            for (int i = 0; i < numLfo; ++i) if (q.src == sLfo1 + i || q.aux == sLfo1 + i) c.lfoUsed[i] = true;
            for (int i = 1; i < numEnv; ++i) if (q.src == sEnv1 + i || q.aux == sEnv1 + i) c.envUsed[i] = true;
        }
        for (int i = 0; i < numLfo; ++i) if ((watchMask >> (numEnv + i)) & 1u) c.lfoUsed[i] = true;        // the MAP panel reads these
        for (int i = 1; i < numEnv; ++i) if ((watchMask >> i) & 1u) c.envUsed[i] = true;
        const float slow = detail::coefFor (sr, 8.0f, 1.0f);
        c.glideCoef = p.glideMs > 0.5f ? 1.0 - std::exp (-1.0 / (0.001 * (double) p.glideMs / 3.0 * sr)) : 1.0;
        c.bassGlideCoef = p.bass.glide > 0.5f ? 1.0 - std::exp (-1.0 / (0.001 * (double) p.bass.glide / 3.0 * osRate)) : 1.0;
        if (windActive)                                     // the wind line glides by the time its last note asked for; the bass keeps up with it
        {
            c.glideCoef = detail::glideCoefFor (sr, windGlideMs);
            if (windGlideMs > p.bass.glide) c.bassGlideCoef = detail::glideCoefFor (osRate, windGlideMs);
        }
        for (auto& v : voices) v.configure (p, sr);
        bass.aC = detail::coefFor (osRate, p.bass.attack, 3.0f);  bass.rC = detail::coefFor (osRate, p.bass.release, 4.6f);
        if (! macroPrimed) { for (int i = 0; i < numMacro; ++i) macroSm[i] = p.macro[i]; macroPrimed = true; }

        for (int i = 0; i < numSamples; ++i)
        {
            bendNorm += (bendTarget - bendNorm) * slow;  modV += (modTarget - modV) * slow;  atV += (atTarget - atV) * slow;
            for (int m = 0; m < numMacro; ++m) macroSm[m] += (p.macro[m] - macroSm[m]) * slow;
            c.bendNorm = bendNorm;  c.bendSemis = bendNorm * p.bendRange;  c.mod = modV;  c.at = atV;
            breathV += (breathTarget - breathV) * breathCoef;
            c.breathGain = (breathOn || windActive) && ! perNotePressure ? breathV * std::sqrt (breathV) : 1.0f;
            if (windActive)                                 // a wind controller: the lip's vibrato, and how far the breath opens the filters
            {
                lipV += (lipTarget - lipV) * slow;
                windPhase += (double) windVibratoHz / sr;
                if (windPhase >= 1.0) windPhase -= 1.0;
                if (lipV > 1.0e-4f) c.bendSemis += windVibratoCents * 0.01f * lipV * (float) std::sin (detail::twoPi * windPhase);
                c.wind = true;
                c.breathOct = p.breathBright * breathBrightOctaves * (breathV - breathBrightPivot);
            }
            c.perNote = perNotePressure;  c.noteChan = noteChan;  c.chanBend = chanBend;  c.chanPress = chanPress;  c.chanSlide = chanSlide;
            for (int m = 0; m < numMacro; ++m) c.macro[m] = macroSm[m];
            tickGlobalLfos (p, c);

            float oL[2] = { 0.0f, 0.0f }, oR[2] = { 0.0f, 0.0f };
            for (auto& v : voices) if (v.active) v.tick (p, c, oL, oR);
            tickBass (p, c, oL, oR);

            float l = os == 2 ? decL.process (oL[0], oL[1]) : oL[0], r = os == 2 ? decR.process (oR[0], oR[1]) : oR[0];
            const float g = p.master * p.master * 2.0f;                                     // a squared taper, 0.5 = unity-ish
            l *= g;  r *= g;
            delay.process (l, r, p.delayOn, p.delayTime, p.delayFeedback, p.delayMix);
            left[i] = softLimit (l);  right[i] = softLimit (r);
            levelMeter += (std::max (std::abs (left[i]), std::abs (right[i])) - levelMeter) * 0.0015f;
        }
        for (auto& v : voices) v.flush();

        // what the newest voice's envelopes and LFOs are doing now; with no voice the free-running LFOs go on and the rest is at rest
        const Voice* newest = nullptr;
        for (auto& v : voices) if (v.active && (newest == nullptr || v.age > newest->age)) newest = &v;
        for (int i = 0; i < numEnv; ++i) modNow[i] = newest != nullptr ? newest->modNow[i] : 0.0f;
        for (int i = 0; i < numLfo; ++i)
            modNow[numEnv + i] = newest != nullptr ? newest->modNow[numEnv + i] : (c.lfoUsed[i] && p.lfo[i].mode == 0 ? c.glfo[i] : 0.0f);
    }

private:
    // what the voices need from the engine for one sample
    struct Ctl
    {
        double sr = 44100.0, osRate = 88200.0, glideCoef = 1.0, bassGlideCoef = 1.0;
        int os = 2;
        const Table* table[numOsc] = { nullptr, nullptr, nullptr };
        std::array<float, numDests> scale {};
        float bendNorm = 0.0f, bendSemis = 0.0f, mod = 0.0f, at = 0.0f;
        float breathGain = 1.0f;  bool perNote = false;
        bool wind = false;  float breathOct = 0.0f;                        // a wind controller is playing; its breath, as octaves of filter cutoff
        const uint8_t* noteChan = nullptr;  const float* chanBend = nullptr;  const float* chanPress = nullptr;  const float* chanSlide = nullptr;
        float macro[numMacro] = {};
        float glfo[numLfo] = {};
        double glfoInc[numLfo] = {};
        struct Active { int src, dst, aux; bool bip; float k; };          // a slot that does something; k = amount x destination scale
        std::array<Active, numSlots> slots {};
        int numActive = 0;
        bool lfoUsed[numLfo] = {};                                         // an LFO nothing reads is not run at all
        bool envUsed[numEnv] = { true, false, false, false };              // env 1 is the amplitude; the others run only when a slot reads them
    };

    // ---- one voice ---------------------------------------------------------------------------------------------------------------
    struct Voice
    {
        bool active = false, gate = false, fromMono = false;
        int note = 60;
        float vel = 1.0f, rnd = 0.0f;
        double pitch = 60.0, target = 60.0;
        uint64_t age = 0;
        detail::Env env[numEnv];
        detail::LfoState lfo[numLfo];
        detail::OscState osc[numOsc];
        detail::WtFilter filt[numFilters][2];
        float fRes[numFilters] = { -1.0f, -1.0f }, fDrive[numFilters] = { -1.0f, -1.0f };
        float fOct[numFilters] = { -1.0e9f, -1.0e9f }, fCut[numFilters] = { 0.0f, 0.0f }, fHz[numFilters] = { 0.0f, 0.0f }, fG[numFilters] = { 0.0f, 0.0f };
        float prevAmp = 0.0f, press = 1.0f, noiseL[3] = {}, noiseR[3] = {};
        static constexpr int ctlEvery = 16;                                     // the control rate: one update per 16 samples
        int ctlLeft = 0;
        detail::OscFrame fr[numOsc];
        float g[numFilters] = {}, fcHz[numFilters] = {}, mix1 = 1.0f, mix2 = 1.0f, noiseLevel = 0.0f, nL = 1.0f, nR = 1.0f, ampK = 0.0f;
        bool fOn[numFilters] = {};
        uint32_t rng = 1u;
        std::array<float, numDests> lastD {};
        float modNow[numEnv + numLfo] = {};                                     // the envelopes and LFOs as the matrix last saw them

        void prepare (double sr, double osRate, uint32_t seed)
        {
            for (auto& e : env) e.setRate (sr);
            for (auto& f : filt) for (auto& ch : f) ch.prepare (osRate);
            rng = seed;
            reset();
        }
        void reset()
        {
            active = gate = false;  prevAmp = 0.0f;  ctlLeft = 0;
            for (auto& e : env) e.reset();
            for (auto& f : filt) for (auto& ch : f) ch.reset();
            for (auto& o : osc) { o.ph.fill (0u); o.last = 0.0f; }
            for (auto& n : noiseL) n = 0.0f;
            for (auto& n : noiseR) n = 0.0f;
            lastD.fill (0.0f);
            for (auto& m : modNow) m = 0.0f;
        }
        void configure (const Params& p, double sr)
        {
            (void) sr;
            for (int i = 0; i < numEnv; ++i) env[i].set (p.env[i]);
        }
        void release()           { gate = false; for (auto& e : env) e.noteOff(); }
        // a wind controller's slur: the pitch moves on (gliding from where it is, or at once) and nothing restarts
        void slurTo (int n, bool glide, uint64_t a)
        {
            note = n;  age = a;  target = (double) n;
            if (! glide) pitch = target;
            ctlLeft = 0;
        }
        float random()           { rng = rng * 1664525u + 1013904223u; return (float) (int32_t) rng * (1.0f / 2147483648.0f); }
        float white()            { rng = rng * 1664525u + 1013904223u; return (float) (int32_t) rng * (1.0f / 2147483648.0f); }
        void flush()             { for (auto& f : filt) for (auto& ch : f) ch.flush(); }

        // begin a note; a voice that is still sounding keeps its phases and filter state, so a stolen voice does not click
        void start (const Params& p, int n, float v, double fromPitch, bool glide, bool retriggerEnv, uint64_t a)
        {
            const bool fresh = ! active;
            note = n;  vel = v;  age = a;  gate = true;  target = (double) n;
            pitch = glide ? fromPitch : target;
            rnd = random();
            ctlLeft = 0;
            if (retriggerEnv || fresh)
            {
                for (auto& e : env) e.noteOn();
                for (int i = 0; i < numLfo; ++i)
                {
                    lfo[i].seed ((uint32_t) (rng >> 3) + (uint32_t) i);
                    lfo[i].restart (0.0f);
                }
            }
            if (fresh)
            {
                for (auto& f : filt) for (auto& ch : f) ch.reset();
                for (int k = 0; k < numOsc; ++k)
                {
                    const auto& op = p.osc[k];
                    for (int i = 0; i < maxUnison; ++i) osc[k].ph[(size_t) i] = toPhase (detail::wrap1 ((double) op.phase + (double) op.rand * (0.5 + 0.5 * (double) random())));
                    osc[k].last = 0.0f;
                }
                prevAmp = 0.0f;  lastD.fill (0.0f);
                for (auto& m : modNow) m = 0.0f;
            }
            active = true;
        }

        // the modulation and everything it sets: run once every ctlEvery samples (a control rate), not for every sample
        void control (const Params& p, const Ctl& c)
        {
            using namespace detail;
            float src[numSources] = {};  bool bip[numSources] = {};
            for (int i = 0; i < numEnv; ++i) src[sEnv1 + i] = c.envUsed[i] ? env[i].current() : 0.0f;
            for (int i = 0; i < numLfo; ++i)
            {
                if (! c.lfoUsed[i]) continue;
                const auto& lp = p.lfo[i];
                float val;
                if (lp.mode == 0) val = c.glfo[i];                                  // free: shared by every voice
                else
                {
                    const double hz = lp.sync > 0 ? 0.0 : (double) lp.rate * std::exp2 ((double) (lastD[(size_t) (dLfoRate0 + i)]));
                    const double beats = lfoSyncBeats (lp.sync);
                    const double inc = beats > 0.0 ? 0.0 : hz / c.sr;                   // synced ones follow the tempo below
                    lfo[i].advance ((beats > 0.0 ? c.glfoInc[i] : inc) * ctlEvery, lp.mode == 2);
                    lfo[i].riseN += (float) ctlEvery;
                    float w = lfo[i].wave (lp.shape, (double) lp.phase);
                    const float k = detail::coefFor (c.sr / ctlEvery, std::max (0.0f, lp.smooth), 1.0f);
                    lfo[i].smoothed += (w - lfo[i].smoothed) * (lp.smooth > 0.5f ? k : 1.0f);
                    w = lfo[i].smoothed;
                    if (lp.rise > 1.0f) w *= clamp01 (lfo[i].riseN / (0.001f * lp.rise * (float) c.sr));
                    val = lp.bipolar ? w : 0.5f + 0.5f * w;
                }
                src[sLfo1 + i] = val;  bip[sLfo1 + i] = lp.bipolar;
            }
            for (int m = 0; m < numMacro; ++m) src[sMacro1 + m] = c.macro[m];
            src[sVelocity] = vel;  src[sKey] = clampf (((float) pitch - 60.0f) / 48.0f, -1.0f, 1.0f);  bip[sKey] = true;
            const int ch = c.noteChan[note & 127];
            src[sModWheel] = std::max (c.mod, c.chanSlide[ch]);  src[sBend] = c.bendNorm;  bip[sBend] = true;
            src[sAftertouch] = std::max (c.at, c.chanPress[ch]);  src[sRandom] = rnd;  bip[sRandom] = true;
            for (int i = 0; i < numEnv; ++i) modNow[i] = src[sEnv1 + i];
            for (int i = 0; i < numLfo; ++i) modNow[numEnv + i] = src[sLfo1 + i];
            press += ((c.perNote ? c.chanPress[ch] : 1.0f) - press) * 0.25f;

            // ---- the modulation matrix -----------------------------------------------------------------------------------------
            std::array<float, numDests>& d = lastD;
            d.fill (0.0f);
            for (int q = 0; q < c.numActive; ++q)
            {
                const auto& sl = c.slots[(size_t) q];
                float v = src[sl.src];
                if (sl.bip && ! bip[sl.src]) v = 2.0f * v - 1.0f;
                if (sl.aux != sNone) v *= src[sl.aux];
                d[(size_t) sl.dst] += v * sl.k;
            }

            // ---- pitch ------------------------------------------------------------------------------------------------------------
            const float baseNote = (float) pitch + c.bendSemis + c.chanBend[ch] + p.tune + d[dPitchAll];

            // ---- the oscillators ------------------------------------------------------------------------------------------------------
            for (int k = 0; k < numOsc; ++k)
            {
                const auto& op = p.osc[k];
                auto& f = fr[k];
                if (! op.on) { f.level = 0.0f; continue; }
                f.table = c.table[k];
                f.level = clampf (op.level + d[(size_t) oscDest (k, odLevel)], 0.0f, 1.5f);
                const float pan = clampf (op.pan + d[(size_t) oscDest (k, odPan)], -1.0f, 1.0f);
                f.balL = pan <= 0.0f ? 1.0f : 1.0f - pan;  f.balR = pan >= 0.0f ? 1.0f : 1.0f + pan;
                f.pos = clamp01 (op.pos + d[(size_t) oscDest (k, odPos)]);
                for (int w = 0; w < 2; ++w)
                {
                    f.warp[w] = op.warp[w];
                    f.amt[w] = clamp01 (op.warpAmt[w] + d[(size_t) oscDest (k, w == 0 ? odWarp1 : odWarp2)]);
                }
                f.mipScale = std::min (8.0f, mipFactor (f.warp[0], f.amt[0]) * mipFactor (f.warp[1], f.amt[1]));
                const float noteF = baseNote + 12.0f * (float) op.octave + op.semi + (op.fine + d[(size_t) oscDest (k, odFine)]) * 0.01f + d[(size_t) oscDest (k, odPitch)];
                if (detail::differs (noteF, osc[k].lastNote)) { osc[k].lastNote = noteF;  osc[k].lastInc = std::min (440.0 * std::exp2 (((double) noteF - 69.0) / 12.0) / c.osRate, 0.45); }
                f.inc = osc[k].lastInc;
                f.n = std::max (1, std::min (maxUnison, op.unison));
                const float det = clamp01 (op.detune + d[(size_t) oscDest (k, odDetune)]);
                if (detail::differs (det, osc[k].lastDet)) { osc[k].lastDet = det;  osc[k].lastRange = 600.0f * std::pow (det, 2.5f); }
                updateUnison (osc[k].uc, f.n, clamp01 (op.blend + d[(size_t) oscDest (k, odBlend)]), clamp01 (op.spread + d[(size_t) oscDest (k, odSpread)]), osc[k].lastRange);
                f.prepareVoices (osc[k].uc);
            }
            noiseLevel = p.noise.on ? clampf (p.noise.level + d[(size_t) dNoise], 0.0f, 1.0f) : 0.0f;
            const float nPan = p.noise.pan;
            nL = nPan <= 0.0f ? 1.0f : 1.0f - nPan;  nR = nPan >= 0.0f ? 1.0f : 1.0f + nPan;

            // ---- filter settings (per output sample) --------------------------------------------------------------------------------
            for (int fi = 0; fi < numFilters; ++fi)
            {
                const auto& fp = p.filt[fi];
                fOn[fi] = fp.on;
                if (! fp.on) continue;
                float oct = d[(size_t) filterDest (fi, 0)] + fp.key * ((float) pitch - 60.0f) / 12.0f;
                if (c.wind && detail::isLowPass (fp.type)) oct += c.breathOct;         // more breath, brighter
                if (detail::differs (oct, fOct[fi]) || detail::differs (fp.cutoff, fCut[fi]))
                {
                    fOct[fi] = oct;  fCut[fi] = fp.cutoff;
                    fHz[fi] = clampf (fp.cutoff * std::exp2 (oct), 16.0f, std::min (20000.0f, 0.45f * (float) c.osRate));
                    fG[fi] = std::tan (pi * fHz[fi] / (float) c.osRate);
                }
                fcHz[fi] = fHz[fi];  g[fi] = fG[fi];
                const float res = clamp01 (fp.res + d[(size_t) filterDest (fi, 1)]), drive = clamp01 (fp.drive + d[(size_t) filterDest (fi, 2)]);
                if (std::abs (res - fRes[fi]) > 0.002f || std::abs (drive - fDrive[fi]) > 0.002f)
                {
                    fRes[fi] = res;  fDrive[fi] = drive;
                    filt[fi][0].setCharacter (res, drive);  filt[fi][1].setCharacter (res, drive);
                }
            }
            mix1 = clamp01 (p.filt[0].mix + d[(size_t) filterDest (0, 3)]);  mix2 = clamp01 (p.filt[1].mix + d[(size_t) filterDest (1, 3)]);

            // ---- amplitude -----------------------------------------------------------------------------------------------------------
            const float velScale = (1.0f - p.velocity) + p.velocity * vel;
            ampK = velScale * 0.8f * std::max (0.0f, 1.0f + d[dMaster]) * c.breathGain * (c.perNote ? press * std::sqrt (press) : 1.0f);

        }

        void tick (const Params& p, const Ctl& c, float oL[2], float oR[2])
        {
            using namespace detail;
            const float env0 = env[0].tick();
            for (int i = 1; i < numEnv; ++i) if (c.envUsed[i]) env[i].tick();
            if (! env[0].active()) { active = false; return; }
            pitch += (target - pitch) * c.glideCoef;
            if (--ctlLeft <= 0) { control (p, c); ctlLeft = ctlEvery; }
            const float amp = env0 * ampK;

            // ---- two oversampled samples ----------------------------------------------------------------------------------------------
            for (int sub = 0; sub < c.os; ++sub)
            {
                float sL[4] = {}, sR[4] = {};                                         // A B C noise
                for (int k = 0; k < numOsc; ++k)
                {
                    if (fr[k].level <= 0.0f || fr[k].table == nullptr) continue;
                    const float cross = osc[(k + numOsc - 1) % numOsc].last;
                    oscSub (osc[k], fr[k], cross, sL[k], sR[k]);
                }
                if (noiseLevel > 0.0f)
                {
                    sL[3] = noiseSample (p.noise.type, noiseL) * noiseLevel * 0.5f * nL;
                    sR[3] = noiseSample (p.noise.type, noiseR) * noiseLevel * 0.5f * nR;
                }
                float dryL = 0.0f, dryR = 0.0f, in1L = 0.0f, in1R = 0.0f, in2L = 0.0f, in2R = 0.0f;
                for (int s = 0; s < 4; ++s)
                {
                    const bool r1 = fOn[0] && p.filt[0].route[s], r2 = fOn[1] && p.filt[1].route[s];
                    if (r1) { in1L += sL[s]; in1R += sR[s]; }
                    if (r2) { in2L += sL[s]; in2R += sR[s]; }
                    if (! r1 && ! r2) { dryL += sL[s]; dryR += sR[s]; }
                    else if (r1 && r2) { /* routed to both: it is in both inputs */ }
                }
                float outL = dryL, outR = dryR;
                if (fOn[0])
                {
                    const float yl = filt[0][0].process (p.filt[0].type, in1L, g[0], fcHz[0]), yr = filt[0][1].process (p.filt[0].type, in1R, g[0], fcHz[0]);
                    const float wl = in1L + (yl - in1L) * mix1, wr = in1R + (yr - in1R) * mix1;
                    if (p.serial && fOn[1]) { in2L += wl; in2R += wr; } else { outL += wl; outR += wr; }
                }
                if (fOn[1])
                {
                    const float yl = filt[1][0].process (p.filt[1].type, in2L, g[1], fcHz[1]), yr = filt[1][1].process (p.filt[1].type, in2R, g[1], fcHz[1]);
                    outL += in2L + (yl - in2L) * mix2;  outR += in2R + (yr - in2R) * mix2;
                }
                const float a = prevAmp + (amp - prevAmp) * ((float) (sub + 1) / (float) c.os);
                oL[sub] += outL * a;  oR[sub] += outR * a;
            }
            prevAmp = amp;
        }

        float noiseSample (int type, float* st)
        {
            const float w = white();
            switch (type)
            {
                case 1:  st[0] = 0.99765f * st[0] + w * 0.0990460f;  st[1] = 0.96300f * st[1] + w * 0.2965164f;  st[2] = 0.57000f * st[2] + w * 1.0526913f;
                         return (st[0] + st[1] + st[2] + w * 0.1848f) * 0.3f;
                case 2:  st[0] = (st[0] + 0.02f * w) / 1.02f;  return st[0] * 3.5f;
                default: return w;
            }
        }
    };

    // ---- the global (free-running) LFOs -----------------------------------------------------------------------------------------
    void tickGlobalLfos (const Params& p, Ctl& c)
    {
        for (int i = 0; i < numLfo; ++i)
        {
            const auto& lp = p.lfo[i];
            const double beats = lfoSyncBeats (lp.sync);
            if (! c.lfoUsed[i]) { c.glfoInc[i] = beats > 0.0 ? hostBpm / 60.0 / beats / sr : (double) std::max (0.001f, lp.rate) / sr; continue; }     // nothing reads it: not run
            const double inc = beats > 0.0 ? hostBpm / 60.0 / beats / sr : (double) std::max (0.001f, lp.rate) / sr;
            c.glfoInc[i] = inc;
            if (beats > 0.0 && hostPpq >= 0.0)               // locked to the song position
            {
                const double before = glfo[i].phase;
                glfo[i].phase = detail::wrap1 (hostPpq / beats);
                if (glfo[i].phase < before) { glfo[i].a = glfo[i].b; glfo[i].b = glfo[i].nextRandom(); }
            }
            else glfo[i].advance (inc, false);
            float w = glfo[i].wave (lp.shape, (double) lp.phase);
            const float k = detail::coefFor (sr, std::max (0.0f, lp.smooth), 1.0f);
            glfo[i].smoothed += (w - glfo[i].smoothed) * (lp.smooth > 0.5f ? k : 1.0f);
            w = glfo[i].smoothed;
            c.glfo[i] = lp.bipolar ? w : 0.5f + 0.5f * w;
        }
        if (hostPpq >= 0.0) hostPpq += hostBpm / 60.0 / sr;
    }

    // ---- notes ---------------------------------------------------------------------------------------------------------------------
    static constexpr int maxHeld = 40;
    struct Held { int note; float vel; bool down; uint64_t order; };

    void removeHeldAt (int i)       { for (int j = i + 1; j < numHeld; ++j) held[j - 1] = held[j]; --numHeld; }

    void releaseKey (int idx)
    {
        const int note = held[idx].note;
        removeHeldAt (idx);
        if (params.voiceMode == 0)
        {
            for (auto& v : voices) if (v.active && v.gate && ! v.fromMono && v.note == note) v.release();
        }
        else
        {
            Voice& v = voices[0];
            if (v.gate && v.note == note)
            {
                if (numHeld > 0)
                {
                    int best = numHeld - 1;                                             // fall back to the latest note still held
                    const bool legato = params.voiceMode == 2;
                    v.start (params, held[best].note, held[best].vel, v.pitch, glideWanted (true), ! legato, ++order);
                }
                else v.release();
            }
        }
        selectBass (false);
    }

    bool glideWanted (bool overlapped) const
    {
        if (params.glideMs <= 0.5f) return false;
        return params.glideMode == 1 || (params.glideMode == 2 && overlapped);
    }

    void startPoly (int note, float vel)
    {
        const int limit = std::max (1, std::min (maxVoices, params.voices));
        Voice* pick = nullptr;
        for (int i = 0; i < limit; ++i) if (voices[i].active && voices[i].note == note && ! voices[i].gate) { pick = &voices[i]; break; }   // the same key again
        if (pick == nullptr) for (int i = 0; i < limit; ++i) if (! voices[i].active) { pick = &voices[i]; break; }
        if (pick == nullptr) for (int i = 0; i < limit; ++i) if (! voices[i].gate && (pick == nullptr || voices[i].age < pick->age)) pick = &voices[i];
        if (pick == nullptr) for (int i = 0; i < limit; ++i) if (pick == nullptr || voices[i].age < pick->age) pick = &voices[i];
        pick->fromMono = false;
        pick->start (params, note, vel, lastTarget, hasPlayed && glideWanted (false), true, ++order);
    }

    void startMono (int note, float vel, bool overlapped)
    {
        Voice& v = voices[0];
        for (int i = 1; i < maxVoices; ++i) if (voices[i].active) voices[i].release();
        v.fromMono = true;
        const bool legato = params.voiceMode == 2 && overlapped && v.gate;
        v.start (params, note, vel, v.active ? v.pitch : lastTarget, hasPlayed && glideWanted (overlapped), ! legato, ++order);
    }

    // ---- the bass oscillator: always one note --------------------------------------------------------------------------------------
    struct Bass
    {
        bool gate = false;
        double pitch = 36.0, target = 36.0, ph = 0.0, ph2 = 0.0, ph3 = 0.0;
        float env = 0.0f, vel = 1.0f, aC = 0.01f, rC = 0.001f;
        int noteHeld = -1;
    };

    void selectBass (bool wasEmpty)
    {
        if (numHeld == 0) { bass.gate = false; return; }
        int pick = 0;
        if (params.bass.priority == 1) { for (int i = 1; i < numHeld; ++i) if (held[i].note < held[pick].note) pick = i; }
        else                            { for (int i = 1; i < numHeld; ++i) if (held[i].order > held[pick].order) pick = i; }
        const int note = held[pick].note;
        double t = (double) note + 12.0 * params.bass.octave;
        while (440.0 * std::exp2 ((t - 69.0) / 12.0) < (double) params.bass.minHz && t < 100.0) t += 12.0;     // never below the bass range
        const bool fresh = wasEmpty || ! bass.gate;
        bass.noteHeld = note;
        bass.target = t;
        bass.vel = held[pick].vel;
        if (fresh) bass.pitch = t;                                                                 // a new phrase starts on pitch; overlapping notes glide
        bass.gate = true;
    }

    void tickBass (const Params& p, const Ctl& c, float oL[2], float oR[2])
    {
        using namespace detail;
        const auto& bp = p.bass;
        if (! bp.on) { bass.env = 0.0f; return; }
        if (bass.gate) { bass.env += (1.3f - bass.env) * bass.aC;  bass.env = std::min (bass.env, 1.0f); }
        else           bass.env -= bass.env * bass.rC;
        if (bass.env < 1.0e-5f && ! bass.gate) { bass.env = 0.0f; return; }

        // the global modulation sources for the bass (no per-voice envelopes)
        float src[numSources] = {};  bool bip[numSources] = {};
        for (int i = 0; i < numLfo; ++i) { src[sLfo1 + i] = c.glfo[i]; bip[sLfo1 + i] = p.lfo[i].bipolar; }
        for (int m = 0; m < numMacro; ++m) src[sMacro1 + m] = c.macro[m];
        src[sVelocity] = bass.vel;  src[sKey] = clampf (((float) bass.pitch - 60.0f) / 48.0f, -1.0f, 1.0f);  bip[sKey] = true;
        src[sModWheel] = c.mod;  src[sBend] = c.bendNorm;  bip[sBend] = true;  src[sAftertouch] = c.at;
        float dl = 0.0f, dp = 0.0f, dd = 0.0f;
        for (int s = 0; s < numSlots; ++s)
        {
            const auto& sl = p.slot[s];
            if (sl.src == sNone || detail::isZero (sl.amount)) continue;
            if (sl.dst != dBassLevel && sl.dst != dBassPitch && sl.dst != dBassDrive && sl.dst != dPitchAll && sl.dst != dMaster) continue;
            float v = src[sl.src];
            if (sl.bipolar && ! bip[sl.src]) v = 2.0f * v - 1.0f;
            if (sl.aux != sNone) v *= src[sl.aux];
            v *= sl.amount * c.scale[(size_t) sl.dst];
            if (sl.dst == dBassLevel || sl.dst == dMaster) dl += v;
            else if (sl.dst == dBassDrive) dd += v;
            else dp += v;
        }

        const float level = clampf (bp.level + dl, 0.0f, 1.5f), drive = clamp01 (bp.drive + dd);
        const int bassCh = c.noteChan[(int) std::lround (bass.target) & 127];
        const float bassPress = c.chanPress[bassCh], bassExpr = c.perNote ? bassPress * std::sqrt (bassPress) : c.breathGain;
        const float toneK = 1.0f - std::exp (-6.2831853f * clampf (bp.tone, 60.0f, 12000.0f) / (float) c.osRate);
        const float dcK = 1.0f - std::exp (-6.2831853f * 22.0f / (float) c.osRate);
        const float driveGain = 1.0f + drive * 9.0f, driveNorm = 1.0f / std::tanh (driveGain);
        for (int sub = 0; sub < c.os; ++sub)
        {
            bass.pitch += (bass.target - bass.pitch) * c.bassGlideCoef;
            const double n = bass.pitch + (double) (c.bendSemis + c.chanBend[bassCh] + p.tune + dp);
            const double inc = std::min (0.45, 440.0 * std::exp2 ((n - 69.0) / 12.0) / c.osRate);
            float x;
            switch (bp.shape)
            {
                case bsTriangle: x = (float) (4.0 * std::abs (bass.ph - 0.5) - 1.0); break;
                case bsSaw:      x = (float) (2.0 * bass.ph - 1.0) - polyBlep (bass.ph, inc); break;
                case bsSquare:   { double p2 = bass.ph + 0.5; if (p2 >= 1.0) p2 -= 1.0; x = (bass.ph < 0.5 ? 1.0f : -1.0f) + polyBlep (bass.ph, inc) - polyBlep (p2, inc); break; }
                case bsPulse:    { double p2 = bass.ph + 0.75; if (p2 >= 1.0) p2 -= 1.0; x = (bass.ph < 0.25 ? 1.0f : -1.0f) + polyBlep (bass.ph, inc) - polyBlep (p2, inc) - 0.5f; break; }
                case bsSineOct:  x = 0.8f * (float) std::sin (twoPi * bass.ph) + 0.35f * (float) std::sin (twoPi * 2.0 * bass.ph); break;
                case bsReese:
                {
                    const double inc2 = inc * 1.0041, inc3 = inc * 0.9959;
                    const float s1 = (float) (2.0 * bass.ph2 - 1.0) - polyBlep (bass.ph2, inc2), s2 = (float) (2.0 * bass.ph3 - 1.0) - polyBlep (bass.ph3, inc3);
                    x = 0.5f * (s1 + s2);
                    bass.ph2 = wrap1 (bass.ph2 + inc2);  bass.ph3 = wrap1 (bass.ph3 + inc3);
                    break;
                }
                case bsSine:
                default:         x = (float) std::sin (twoPi * bass.ph); break;
            }
            bass.ph += inc;  if (bass.ph >= 1.0) bass.ph -= 1.0;
            if (drive > 0.001f) x = std::tanh (x * driveGain) * driveNorm;
            bassLp1 += (x - bassLp1) * toneK;  bassLp2 += (bassLp1 - bassLp2) * toneK;       // tone: two poles
            float y = bassLp2;
            bassDcx += (y - bassDcx) * dcK;  y -= bassDcx;                                    // no DC or rumble below 22 Hz
            y *= bass.env * level * 1.1f * (0.4f + 0.6f * (1.0f - p.velocity + p.velocity * bass.vel)) * bassExpr;
            oL[sub] += y;  oR[sub] += y;
        }
    }

    // ---- state -----------------------------------------------------------------------------------------------------------------------
    double sr = 44100.0, osRate = 88200.0, hostBpm = 120.0, hostPpq = -1.0;
    int osFactor = 2;
    Voice voices[maxVoices];
    detail::LfoState glfo[numLfo];
    Held held[maxHeld];
    int numHeld = 0;
    uint64_t order = 0;
    bool pedal = false, hasPlayed = false, macroPrimed = false;
    double lastTarget = 60.0;
    float bendNorm = 0.0f, bendTarget = 0.0f, modV = 0.0f, modTarget = 0.0f, atV = 0.0f, atTarget = 0.0f, macroSm[numMacro] = {}, levelMeter = 0.0f;
    float chanBend[16] = {}, chanPress[16] = {}, chanSlide[16] = {}, breathTarget = 0.0f, breathV = 0.0f, breathCoef = 0.002f;
    uint8_t noteChan[128] = {};  bool perNotePressure = false, breathOn = false;
    bool windActive = false;                                 // a wind controller's line is playing (see setWind)
    float lipTarget = 0.0f, lipV = 0.0f, windGlideMs = 0.0f;
    double windPhase = 0.0;
    Bass bass;
    float bassLp1 = 0.0f, bassLp2 = 0.0f, bassDcx = 0.0f;
    Decimator2x decL, decR;
    PingPongDelay delay;
    unsigned watchMask = 0;
    float modNow[numEnv + numLfo] = {};
    std::atomic<const Table*> userTable[numOsc] { nullptr, nullptr, nullptr };
};

} // namespace skweepy::wt
