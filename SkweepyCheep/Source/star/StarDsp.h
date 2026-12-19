// Magpipes: the small DSP parts the voices are built from: a sine lookup, noise colours, the insert effects and the filter.
// Plain C++, nothing allocated while playing.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include "../dsp/Filters.h"
#include "StarTypes.h"

namespace skweepy::star::dsp
{

constexpr float pi = 3.14159265358979f;

inline float clamp01 (float v)                    { return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v; }
inline float clampf (float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
inline float frac (float x)                       { return x - std::floor (x); }

// sin (2 pi x), x in cycles (any value), from a 4096-point table with linear interpolation
inline float sinC (float cycles)
{
    static const std::array<float, 4097> tab = []
    {
        std::array<float, 4097> t {};
        for (int i = 0; i <= 4096; ++i) t[(size_t) i] = (float) std::sin (6.283185307179586 * i / 4096.0);
        return t;
    }();
    const float p = (cycles - std::floor (cycles)) * 4096.0f;
    const int i = (int) p & 4095;  const float f = p - std::floor (p);
    return tab[(size_t) i] + (tab[(size_t) i + 1] - tab[(size_t) i]) * f;
}
// a tanh that costs a division: exact enough for saturation (within 2 %), clipped at +-1
inline float tanhA (float x)
{
    if (x > 3.0f) return 1.0f;
    if (x < -3.0f) return -1.0f;
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}
inline float foldTri (float y)                    { for (int i = 0; i < 8 && std::abs (y) > 1.0f; ++i) y = (y > 0.0f ? 2.0f : -2.0f) - y; return y; }
// the same triangle fold for any size of input (no limit on how many times it folds)
inline float foldTriAll (float y)                 { return 1.0f - 4.0f * std::abs (frac ((y + 1.0f) * 0.25f) - 0.5f); }
// -1..1 again and again: past 1 it jumps back to -1
inline float wrap1 (float y)                      { return frac ((y + 1.0f) * 0.5f) * 2.0f - 1.0f; }
inline float polyBlep (float t, float dt)
{
    if (t < dt)        { const float x = t / dt;          return x + x - x * x - 1.0f; }
    if (t > 1.0f - dt) { const float x = (t - 1.0f) / dt; return x * x + x + x + 1.0f; }
    return 0.0f;
}

struct Rng
{
    uint32_t s = 0x2545f491u;
    float next()                                  { s = s * 1664525u + 1013904223u; return (float) (int32_t) s * (1.0f / 2147483648.0f); }      // -1..1
    float uni()                                   { return 0.5f + 0.5f * next(); }                                                             // 0..1
};

// a state-variable filter (trapezoidal): low, band and high outputs at once
struct Svf
{
    float ic1 = 0.0f, ic2 = 0.0f, lp = 0.0f, bp = 0.0f, hp = 0.0f;
    void reset()                                  { ic1 = ic2 = lp = bp = hp = 0.0f; }
    // g = tan (pi fc / rate); k = damping (2 = none, towards 0 = self-oscillation)
    void tick (float x, float g, float k)
    {
        const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
        const float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;  ic2 = 2.0f * v2 - ic2;
        lp = v2;  bp = v1;  hp = x - k * v1 - v2;
    }
    void flush()                                  { if (std::abs (ic1) < 1.0e-20f) ic1 = 0.0f; if (std::abs (ic2) < 1.0e-20f) ic2 = 0.0f; }
};

// ---- noise: twelve colours, each shaped by one Colour control -------------------------------------------------------------------
// The air of a recording, for the noise type Recorded: mono samples at `rate`, played from the start of every new note.
// Once a note has played to loopTo it goes back to loopFrom, again and again; the samples before loopTo are already
// crossfaded into those before loopFrom, so the jump is smooth. Made off the audio thread and never changed once the engine
// has it (a new one replaces it).
struct AirSample
{
    std::vector<float> data;
    std::vector<float> low;                         // the part of data under the lowest notes (below lowHz), so it can be turned up or down
    double rate = 44100.0, lowHz = 0.0;
    int loopFrom = 0, loopTo = 0;
    bool hasLow() const                           { return low.size() == data.size() && ! low.empty(); }
    bool ok() const                               { return ! data.empty() && rate > 0.0; }
};

struct Noise
{
    Rng rng;
    float st[6] = {}, hold = 0.0f, env = 0.0f, lp = 0.0f, ph[6] = {};
    int count = 0;
    void seed (uint32_t s)                        { rng.s = s ? s : 1u; }
    void reset()                                  { for (auto& v : st) v = 0.0f; for (auto& v : ph) v = 0.0f; hold = env = lp = 0.0f; count = 0; }
    // every type at about the same loudness at every Colour (measured: 0.3 RMS; Crackle held to clean peaks; Geiger is single clicks, so its peaks are set)
    float tick (int type, float color, float rate)
    {
        static const float g[numNoiseTypes][5] = {
            { 2.069f, 1.189f, 0.760f, 0.598f, 0.519f },    // White
            { 0.358f, 0.357f, 0.389f, 0.458f, 0.584f },    // Pink
            { 0.842f, 0.780f, 0.880f, 1.097f, 1.493f },    // Brown
            { 14.77f, 4.209f, 1.490f, 0.798f, 0.525f },    // Violet
            { 0.521f, 0.515f, 0.518f, 0.521f, 0.519f },    // Digital
            { 1.500f, 1.500f, 1.126f, 0.784f, 0.625f },    // Crackle
            { 0.525f, 0.525f, 0.525f, 0.525f, 0.525f },    // Metal
            { 2.937f, 2.127f, 1.570f, 1.165f, 0.860f },    // Wind
            { 10.27f, 3.083f, 1.242f, 0.782f, 0.605f },    // Hiss
            { 0.113f, 0.131f, 0.159f, 0.202f, 0.278f },    // Rumble
            { 0.776f, 0.765f, 0.787f, 0.797f, 1.037f },    // Static
            { 0.517f, 0.457f, 0.451f, 0.451f, 0.451f },    // Geiger
            { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f } };            // Recorded (never made here: the voice plays an AirSample)
        const int t = type < 0 || type >= numNoiseTypes ? 0 : type;
        const float x = (color < 0.0f ? 0.0f : color > 1.0f ? 1.0f : color) * 4.0f;
        const int k = x >= 4.0f ? 3 : (int) x;
        const float gain = g[t][k] + (g[t][k + 1] - g[t][k]) * (x - (float) k);
        return raw (t, color, rate) * gain;
    }
    float raw (int type, float color, float rate)
    {
        const float w = rng.next();
        float y = w;
        switch (type)
        {
            case ntPink:   st[0] = 0.99765f * st[0] + w * 0.0990460f;  st[1] = 0.96300f * st[1] + w * 0.2965164f;  st[2] = 0.57000f * st[2] + w * 1.0526913f;
                           y = (st[0] + st[1] + st[2] + w * 0.1848f) * 0.3f; break;
            case ntBrown:  st[0] = (st[0] + 0.02f * w) / 1.02f;  y = st[0] * 3.5f; break;
            case ntViolet: y = (w - st[0]) * 0.7f;  st[0] = w; break;
            case ntDigital:                                                        // sample-and-hold noise: Colour is the hold rate
                if (--count <= 0) { hold = w; count = 1 + (int) ((1.0f - color) * (1.0f - color) * 0.004f * rate); }
                return hold;
            case ntCrackle:                                                        // sparse clicks with a short ring: Colour is how often
                if (rng.uni() < (0.0002f + 0.02f * color * color) * 44100.0f / rate) env = w > 0.0f ? 1.0f : -1.0f;
                env *= 0.985f;  return env;
            case ntMetal:                                                          // six squares at clangorous ratios: Colour is their pitch
            {
                static constexpr float r[6] = { 1.0f, 1.342f, 1.2312f, 1.6532f, 1.9523f, 2.1523f };
                const float f0 = (200.0f * std::pow (20.0f, color)) / rate;  float sum = 0.0f;
                for (int i = 0; i < 6; ++i) { ph[i] += f0 * r[i]; if (ph[i] >= 1.0f) ph[i] -= 1.0f; sum += ph[i] < 0.5f ? 1.0f : -1.0f; }
                return sum * (1.0f / 6.0f) * 1.4f;
            }
            case ntWind:                                                           // noise through a wandering band-pass: Colour is how high it blows
            {
                st[3] += (w - st[3]) * 0.0004f;                                    // a slow random walk
                const float fc = clampf ((300.0f * std::pow (12.0f, color)) * (1.0f + 6.0f * st[3]), 60.0f, 0.3f * rate);
                const float g = std::tan (pi * fc / rate);  const float k = 0.25f;
                const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2, v3 = w - st[1], v1 = a1 * st[0] + a2 * v3, v2 = st[1] + a2 * st[0] + a3 * v3;
                st[0] = 2.0f * v1 - st[0];  st[1] = 2.0f * v2 - st[1];
                return v1 * 0.9f;
            }
            case ntHiss:   st[0] += (w - st[0]) * 0.35f;  y = (w - st[0]) * 1.2f; break;
            case ntRumble: st[0] += (w - st[0]) * 0.004f;  st[1] += (st[0] - st[1]) * 0.004f;  y = st[1] * 60.0f; break;
            case ntStatic:                                                         // white noise chopped by a random gate: Colour is the gate rate
                if (--count <= 0) { hold = rng.uni() < 0.45f ? 1.0f : 0.0f; count = 1 + (int) ((1.0f - color) * 0.02f * rate * rng.uni()) + 8; }
                env += (hold - env) * 0.05f;  return w * env;
            case ntGeiger:                                                         // single clicks, far apart
                if (rng.uni() < (0.00002f + 0.002f * color * color) * 44100.0f / rate) env = 1.0f;
                y = env * w;  env *= 0.9f;  return y * 2.0f;
            case ntWhite:
            default: break;
        }
        // Colour for the plain colours: a one-pole low-pass, wide open at 1
        const float c = 0.02f + 0.98f * color * color;
        lp += (y - lp) * c;
        return lp * (1.0f + 1.5f * (1.0f - color));
    }
};

// ---- one insert effect (one channel's state; the voice keeps a pair per slot) -----------------------------------------------------
struct InsCtx { float rate = 88200.0f, noteHz = 220.0f; };

class Insert
{
public:
    void prepare()                                { line.assign (4096, 0.0f); used = 0; reset(); }
    void reset()
    {
        std::fill (line.begin(), line.begin() + used, 0.0f);  used = 0;  w = 0;
        phase = phase2 = 0.0f;  held = sm = lp = hpz = fb = 0.0f;  count = 0.0f;
        for (auto& a : ap) for (auto& v : a) v = 0.0f;
        prevI = 0.0f;
        for (auto& r : res) r.reset();
    }
    void flush()                                  { for (auto& r : res) r.flush(); if (std::abs (lp) < 1.0e-20f) lp = 0.0f; if (std::abs (hpz) < 1.0e-20f) hpz = 0.0f; if (std::abs (sm) < 1.0e-20f) sm = 0.0f; }

    // set once per control period. mode: insModeName() (0 is how the type always sounded)
    void configure (int type, float p1, float p2, const InsCtx& c, int mode = 0)
    {
        p1 = clamp01 (p1);  p2 = clamp01 (p2);
        mode_ = mode > 0 && mode < insModeCount (type) ? mode : 0;
        switch (type)
        {
            case itOsc:
            case itPhase:
            case itRing:
            {
                const float semis = std::round ((p1 - 0.5f) * 96.0f);              // +-48 semitones around the note, in semitone steps
                inc = std::min (0.45f, c.noteHz * std::exp2 (semis / 12.0f) / c.rate);  k1 = p2;
                if (type == itPhase && mode_ > 0) { k2 = p2 * 0.001f * c.rate;  k3 = k2 + 2.0f; }   // the sound's own phase moved: up to 1 ms either way
                break;
            }
            case itCrush:  k1 = 1.0f + p1 * p1 * 60.0f * c.rate / 88200.0f;  k2 = std::exp2 (15.0f - 13.0f * p2); break;
            case itDist:   k1 = 1.0f + 30.0f * p1 * p1;  k2 = p2 * 3.0f;  k3 = 1.0f / std::sqrt (std::sqrt (k1)); break;
            case itFold:   k1 = 1.0f + 9.0f * p1;  k2 = (p2 - 0.5f) * 1.2f;  k3 = mode_ == 0 ? sinC (k2 * 0.25f) : fold (mode_, k2); break;
            case itShift:
            {
                const float b = 2.0f * p1 - 1.0f;
                inc = (b < 0.0f ? -1.0f : 1.0f) * 2000.0f * b * b / c.rate;  k1 = p2 * 0.9f;
                break;
            }
            case itHold:   inc = std::min (0.5f, 200.0f * std::pow (100.0f, p1) / c.rate);  k1 = 1.0f - 0.98f * p2; break;
            case itComb:
            {
                const float semis = std::round ((p1 - 0.5f) * 48.0f);
                k1 = clampf (c.rate / std::max (20.0f, c.noteHz * std::exp2 (semis / 12.0f)), 2.0f, 4000.0f);  k2 = (p2 * 2.0f - 1.0f) * 0.97f;
                break;
            }
            case itUtil:   k1 = 1.0f - std::exp (-2.0f * pi * (20.0f * std::pow (100.0f, p1)) / c.rate);
                           k2 = 1.0f - std::exp (-2.0f * pi * std::min (0.45f * c.rate, 200.0f * std::pow (100.0f, p2)) / c.rate); break;
            case itAnima:
                for (int i = 0; i < 4; ++i)
                {
                    const float f = std::min (0.4f * c.rate, c.noteHz * std::pow ((float) (i + 1), 1.0f + 0.8f * (p1 - 0.5f)));
                    resG[i] = std::tan (pi * f / c.rate);
                }
                k1 = 0.5f * std::pow (0.004f / 0.5f, p2);                           // damping: 0.5 (short) .. 0.004 (long ring)
                break;
            default: break;
        }
    }

    // m: the modulator a Phase Mod insert in modes 1 to 3 is moved by (PM 1, PM 2 or the aux bus), about -1..1
    float process (int type, float x, float m = 0.0f)
    {
        switch (type)
        {
            case itOsc:                                                            // an extra oscillator: sine > triangle > saw > square
            {
                phase += inc;  if (phase >= 1.0f) phase -= 1.0f;
                const float z = k1 * 3.0f;  const int i0 = std::min (2, (int) z);  const float t = z - (float) i0;
                float sh[4];
                sh[0] = sinC (phase);  sh[1] = 4.0f * std::abs (phase - 0.5f) - 1.0f;
                sh[2] = 2.0f * phase - 1.0f - polyBlep (phase, inc);
                float p2 = phase + 0.5f;  if (p2 >= 1.0f) p2 -= 1.0f;
                sh[3] = (phase < 0.5f ? 1.0f : -1.0f) + polyBlep (phase, inc) - polyBlep (p2, inc);
                return sh[i0] + (sh[i0 + 1] - sh[i0]) * t;                          // the caller adds this to the signal by Mix
            }
            case itPhase:
                if (mode_ == 0) { phase += inc;  if (phase >= 1.0f) phase -= 1.0f;  return sinC (phase + 2.0f * k1 * x); }   // Into Sine: the sound moves the phase of a sine
                else
                {
                    // By PM 1, PM 2 or Aux: the sound itself is read a moment late, and how late follows the modulator
                    line[(size_t) w] = x;
                    float r = (float) w - (k3 + k2 * clampf (m, -1.0f, 1.0f));  if (r < 0.0f) r += 4096.0f;
                    const int i0 = (int) r & 4095, i1 = (i0 + 1) & 4095;  const float f = r - std::floor (r);
                    w = (w + 1) & 4095;  used = std::max (used, w == 0 ? 4096 : w);
                    return line[(size_t) i0] + (line[(size_t) i1] - line[(size_t) i0]) * f;
                }
            case itCrush:
                count += 1.0f;
                if (count >= k1) { count -= k1;  held = std::round (x * k2) / k2; }
                return held;
            case itDist:
            {
                const float d = x * k1;
                const int z = std::min (2, (int) k2);  const float t = k2 - (float) z;
                float a = 0.0f, b = 0.0f;
                auto shape = [d] (int which)
                {
                    switch (which)
                    {
                        case 0:  return tanhA (d);                                                          // soft
                        case 1:  return clampf (d, -1.0f, 1.0f);                                            // hard
                        case 2:  return d > 0.0f ? tanhA (d) : 0.6f * tanhA (d * 0.5f) - 0.0f;              // lopsided, like a tube
                        default: return 2.0f * std::abs (foldTri (d)) - 1.0f;                               // rectified fold
                    }
                };
                if (mode_ == 0) { a = shape (z);  b = shape (z + 1); }
                else            { a = distShape (mode_, z, d);  b = distShape (mode_, z + 1, d); }
                return (a + (b - a) * t) * (0.6f + 0.4f * k3);
            }
            case itFold:   return mode_ == 0 ? sinC ((x * k1 + k2) * 0.25f) - k3 : fold (mode_, x * k1 + k2) - k3;
            case itShift:
            {
                // two all-pass chains 90 degrees apart, then single-sideband modulation; a little of the output fed back in
                static constexpr float c1[4] = { 0.6923878f, 0.9360654322959f, 0.9882295226860f, 0.9987488452737f };
                static constexpr float c2[4] = { 0.4021921162426f, 0.8561710882420f, 0.9722909545651f, 0.9952884791278f };
                const float in = x + fb * k1;
                float i1 = in, q1 = in;
                for (int s = 0; s < 4; ++s)
                {
                    float* a = ap[s];                                                // x[n-1], x[n-2], y[n-1], y[n-2]
                    const float y = c1[s] * (i1 + a[3]) - a[1];
                    a[1] = a[0];  a[0] = i1;  a[3] = a[2];  a[2] = y;  i1 = y;
                    float* b = ap[s + 4];
                    const float y2 = c2[s] * (q1 + b[3]) - b[1];
                    b[1] = b[0];  b[0] = q1;  b[3] = b[2];  b[2] = y2;  q1 = y2;
                }
                const float iDel = prevI;  prevI = i1;
                phase += inc;  phase -= std::floor (phase);
                const float y = iDel * sinC (phase + 0.25f) - q1 * sinC (phase);
                fb = tanhA (y);
                return y;
            }
            case itRing:
            {
                phase += inc;  if (phase >= 1.0f) phase -= 1.0f;
                const float c = sinC (phase);
                return x * ((1.0f - k1) * (0.5f + 0.5f * c) + k1 * c) * 1.4f;
            }
            case itHold:
                phase += inc;
                if (phase >= 1.0f) { phase -= 1.0f;  held = x; }
                sm += (held - sm) * k1;
                return sm;
            case itComb:
            {
                float r = (float) w - k1;  if (r < 0.0f) r += 4096.0f;
                const int i0 = (int) r & 4095, i1 = (i0 + 1) & 4095;  const float f = r - std::floor (r);
                const float delayed = line[(size_t) i0] + (line[(size_t) i1] - line[(size_t) i0]) * f;
                const float y = x + k2 * delayed;
                line[(size_t) w] = tanhA (y);
                w = (w + 1) & 4095;  used = std::max (used, w == 0 ? 4096 : w);
                return y * (1.0f - 0.5f * std::abs (k2));
            }
            case itUtil:   hpz += (x - hpz) * k1;  lp += ((x - hpz) - lp) * k2;  return lp;
            case itAnima:
            {
                float y = 0.0f;
                for (int i = 0; i < 4; ++i) { res[i].tick (x, resG[i], k1);  y += res[i].bp * (1.0f / (float) (i + 1)); }
                return tanhA (y * k1 * 6.0f + y * 0.15f);
            }
            default: return x;
        }
    }

private:
    // the Wavefolder's other shapes: Triangle, Wrap, One Side (the top folds over, the bottom only rounds off)
    static float fold (int mode, float y)
    {
        switch (mode)
        {
            case 1:  return foldTriAll (y);
            case 2:  return wrap1 (y);
            default: return y > 0.0f ? sinC (y * 0.25f) : tanhA (y);
        }
    }
    // the Distortion's other families, four shapes each, that Type walks through
    static float distShape (int family, int which, float d)
    {
        switch (family * 4 + which)
        {
            case 4:  return d / (1.0f + std::abs (d));                                                       // Warm: gentle
            case 5:  { const float c = clampf (d, -1.5f, 1.5f);  return c - (4.0f / 27.0f) * c * c * c; }   // a cubic that flattens out
            case 6:  return tanhA (d + 0.35f) - tanhA (0.35f);                                               // leaning to one side
            case 7:  return d >= 0.0f ? 1.0f - std::exp (-d) : -0.8f * (1.0f - std::exp (1.25f * d));      // like a diode
            case 8:  return sinC (d * 0.125f);                                                               // Digital: a sine
            case 9:  return std::round (tanhA (d) * 4.0f) * 0.25f;                                           // nine steps
            case 10: return wrap1 (d);                                                                       // wrapped round
            case 11: return tanhA (d * 6.0f);                                                                // nearly square
            case 12: return clampf (std::abs (d) < 0.15f ? 0.0f : d - std::copysign (0.15f, d), -1.0f, 1.0f);   // Fuzz: quiet parts cut out
            case 13: return clampf (d, -0.35f, 1.0f);                                                        // clipped harder below
            case 14: return tanhA (d + 0.5f * d * std::abs (d));                                             // a bite that grows with the level
            default: return clampf (1.5f * foldTriAll (d), -1.0f, 1.0f);                                     // folded and clipped
        }
    }

    std::vector<float> line;
    int w = 0, used = 0, mode_ = 0;
    float phase = 0.0f, phase2 = 0.0f, inc = 0.0f, k1 = 0.0f, k2 = 0.0f, k3 = 0.0f, held = 0.0f, sm = 0.0f, lp = 0.0f, hpz = 0.0f, fb = 0.0f, count = 0.0f, prevI = 0.0f;
    float ap[8][4] = {};
    Svf res[4];
    float resG[4] = {};
};

// ---- the filter: nine types (one channel's state) ------------------------------------------------------------------------------------
class Filter
{
public:
    void prepare (double sampleRate)              { line.assign (8192, 0.0f); used = 0; setRate (sampleRate); reset(); }
    void setRate (double r)                       { rate = (float) r; vow.setSampleRate (r); }
    void reset()
    {
        s1 = s2 = s3 = s4 = 0.0f;  a.reset();  b.reset();  vow.reset();  damp = 0.0f;  y1p = y2p = 0.0f;
        std::fill (line.begin(), line.begin() + used, 0.0f);  used = 0;  w = 0;
    }
    void flush()
    {
        for (float* s : { &s1, &s2, &s3, &s4, &damp }) if (std::abs (*s) < 1.0e-20f) *s = 0.0f;
        a.flush();  b.flush();  vow.flushDenormals();
    }
    // once per control period: resonance 0..1, third 0..1
    void configure (int type, int mode, float cutoffHz, float res01, float third01)
    {
        type_ = type;  mode_ = mode;  res = clamp01 (res01);  third = clamp01 (third01);
        hz = clampf (cutoffHz, 16.0f, 0.45f * rate);
        g0 = std::tan (pi * hz / rate);
        kSvf = 2.0f - 1.96f * res;
        kLad = 4.0f * res;
        switch (type)
        {
            case ftLadder:  gainIn = 0.7f + 4.0f * third;  gainOut = 1.0f / tanhA (0.45f * gainIn + 0.3f); break;
            case ftMono:    gainIn = 1.0f + 6.0f * third;  gainOut = 1.0f / tanhA (0.5f * gainIn + 0.3f); break;
            case ftVowel:   vow.setCharacter (res, 0.1f);  g0 = std::tan (pi * clampf (hz * (mode == 1 ? 1.25f : 1.0f) * (0.7f + 0.7f * third), 16.0f, 0.45f * rate) / rate); break;
            case ftCreak:
            case ftSvfPar:
            case ftSvfSer:  g20 = std::tan (pi * clampf (hz * std::exp2 (4.0f * third), 16.0f, 0.45f * rate) / rate); break;
            case ftSvf:     gainIn = 1.0f + 5.0f * third;  gainOut = 1.0f / tanhA (0.5f * gainIn + 0.4f); break;
            default: break;
        }
    }

    // fm: what the cutoff is multiplied by for this one sample (1 = as set)
    float process (float x, float fm = 1.0f)
    {
        const bool plain = ! (fm < 1.0f || fm > 1.0f);
        const float g = plain ? g0 : clampf (g0 * fm, 1.0e-4f, 6.0f), g2 = plain ? g20 : clampf (g20 * fm, 1.0e-4f, 6.0f);
        switch (type_)
        {
            case ftLadder:
            case ftMono:
            {
                const float G = g / (1.0f + g), H = 1.0f - G;
                const float S = H * (G * G * G * s1 + G * G * s2 + G * s3 + s4);
                const float in = x * gainIn * (1.0f + (type_ == ftMono ? 0.5f : 0.35f) * kLad);
                const float u = tanhA ((in - kLad * S) / (1.0f + kLad * G * G * G * G));
                float y1 = G * u + H * s1;   s1 = 2.0f * y1 - s1;
                if (type_ == ftMono) y1 = tanhA (y1 * 1.3f) * 0.8f;                 // each stage leans into the next: thicker, rounder
                const float y2 = G * y1 + H * s2;  s2 = 2.0f * y2 - s2;
                const float y3 = G * y2 + H * s3;  s3 = 2.0f * y3 - s3;
                const float y4 = G * y3 + H * s4;  s4 = 2.0f * y4 - s4;
                float y;
                if (type_ == ftLadder)
                    switch (mode_) { case 1: y = y3; break; case 2: y = y2; break; case 3: y = y1; break; case 4: y = 2.0f * (y2 - y4); break;
                                     case 5: y = u - 4.0f * y1 + 6.0f * y2 - 4.0f * y3 + y4; break; default: y = y4; break; }
                else
                    switch (mode_) { case 1: y = y2; break; case 2: y = 2.0f * (y2 - y4); break; case 3: y = u - 4.0f * y1 + 6.0f * y2 - 4.0f * y3 + y4; break; default: y = y4; break; }
                return y * gainOut;
            }
            case ftComb:
            {
                const float d = clampf (rate / (plain ? hz : hz * fm), 2.0f, 8000.0f);
                float r = (float) w - d;  if (r < 0.0f) r += 8192.0f;
                const int i0 = (int) r & 8191, i1 = (i0 + 1) & 8191;  const float f = r - std::floor (r);
                float delayed = line[(size_t) i0] + (line[(size_t) i1] - line[(size_t) i0]) * f;
                damp += (delayed - damp) * (1.0f - 0.9f * third);  delayed = damp;   // Damping: the echoes lose their top
                const float fb = (mode_ == 1 ? -1.0f : 1.0f) * std::min (0.97f, 0.1f + 0.87f * res);
                const float y = x + fb * delayed;
                line[(size_t) w] = tanhA (y);
                w = (w + 1) & 8191;  used = std::max (used, w == 0 ? 8192 : w);
                return y * (1.0f - 0.55f * std::abs (fb));
            }
            case ftCreak:                                                          // two resonant band-passes that push each other: squelch and squeal
            {
                const float k = 0.08f + 1.2f * (1.0f - res), c = 0.5f + 2.5f * res;
                a.tick (x - c * tanhA (y2p), g, k);  b.tick (x + c * tanhA (y1p), g2, k);
                y1p = a.bp;  y2p = b.bp;
                const float wet = (a.bp + b.bp) * (0.6f + 0.6f * res);
                return mode_ == 1 ? wet : 0.6f * x + wet;
            }
            case ftVowel:   return vow.process (FilterType::vowel, x, g);
            case ftScanner:                                                        // Scan walks low-pass > band-pass > high-pass > notch
            {
                auto mixOf = [this] (const Svf& f, float in)
                {
                    const float z = third * 3.0f;  const int i0 = std::min (2, (int) z);  const float t = z - (float) i0;
                    const float o[4] = { f.lp, f.bp * (0.5f + 0.5f * kSvf), f.hp, in - kSvf * f.bp };
                    return o[i0] + (o[i0 + 1] - o[i0]) * t;
                };
                a.tick (x, g, kSvf);  float y = mixOf (a, x);
                if (mode_ == 1) { const float in2 = y;  b.tick (in2, g, std::min (2.0f, kSvf * 1.4f));  y = mixOf (b, in2); }
                return y;
            }
            case ftSvf:
            {
                const float in = third > 0.001f ? tanhA (x * gainIn) * gainOut : x;
                a.tick (in, g, kSvf);
                switch (mode_)
                {
                    case 1:  b.tick (a.lp, g, 1.6f);  return b.lp;
                    case 2:  return a.bp * (0.5f + 0.5f * kSvf);
                    case 3:  return a.hp;
                    case 4:  b.tick (a.hp, g, 1.6f);  return b.hp;
                    case 5:  return in - kSvf * a.bp;
                    default: return a.lp;
                }
            }
            case ftSvfPar:
            case ftSvfSer:
            {
                const bool ser = type_ == ftSvfSer;
                auto pick = [this] (const Svf& f, float in, int which)
                {
                    switch (which) { case 1: return f.bp * (0.5f + 0.5f * kSvf); case 2: return f.hp; case 3: return in - kSvf * f.bp; default: return f.lp; }
                };
                // which response each of the two filters gives, per mode
                static constexpr int first[6]  = { 0, 1, 0, 2, 0, 3 }, second[6] = { 0, 1, 2, 2, 1, 3 };
                static constexpr int firstS[6] = { 0, 1, 2, 2, 0, 3 }, secondS[6] = { 0, 1, 0, 2, 1, 3 };
                const int m = mode_ < 0 || mode_ > 5 ? 0 : mode_;
                a.tick (x, g, kSvf);
                const float ya = pick (a, x, ser ? firstS[m] : first[m]);
                const float in2 = ser ? ya : x;
                b.tick (in2, g2, kSvf);
                const float yb = pick (b, in2, ser ? secondS[m] : second[m]);
                return ser ? yb : 0.7f * (ya + yb);
            }
            default: return x;
        }
    }

private:
    int type_ = 0, mode_ = 0;
    float rate = 88200.0f, hz = 1000.0f, g0 = 0.1f, g20 = 0.1f, res = 0.0f, third = 0.0f, kSvf = 2.0f, kLad = 0.0f, gainIn = 1.0f, gainOut = 1.0f;
    float s1 = 0.0f, s2 = 0.0f, s3 = 0.0f, s4 = 0.0f, damp = 0.0f, y1p = 0.0f, y2p = 0.0f;
    Svf a, b;
    VoiceFilter vow;
    std::vector<float> line;
    int w = 0, used = 0;
};

} // namespace skweepy::star::dsp
