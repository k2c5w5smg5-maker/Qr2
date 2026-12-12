// Bittern: the twelve hand-drawn envelopes. A drawn shape is a row of points (0..1); the four modifiers reshape every envelope at once;
// a shape plays once from its start to its end and can then loop a marked section for as long as the note lasts.
// Framework-free: the engine plays these on the audio thread, the editor draws and edits the same data.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace skweepy::bass
{

inline constexpr int numEnvs = 12;
inline constexpr int shapePoints = 128;
using Shape = std::array<float, shapePoints>;

// which envelope does what
enum EnvId
{
    envPitchImpact = 0,   // the pitch jump at the start of a note (the 808 "zap")
    envPitchDrop,         // the pitch falling away over the note
    envGain,              // the level of the synths, before the bands
    envMutate,            // moves the seed: the tone changes over the note
    envColour,            // the synths' own tone control (shape / table position / FM depth)
    envBottom,            // the level of the sub oscillators
    envFilterImpact,      // opens the band filter at the start
    envFilterBody,        // the band filter over the note
    envHighImpact,        // a burst of highs at the start
    envHighBody,          // the highs over the note
    envLowImpact,         // a thump of lows at the start
    envLowBody            // the lows over the note
};

inline const char* envName (int e)
{
    static const char* n[numEnvs] = { "PITCH IMPACT", "PITCH DROP", "CORE GAIN", "CORE MUTATE", "COLOUR", "BOTTOM",
                                      "FILTER IMPACT", "FILTER BODY", "HIGH IMPACT", "HIGH BODY", "LOW IMPACT", "LOW BODY" };
    return n[std::max (0, std::min (numEnvs - 1, e))];
}
// the parameter prefix of each envelope: "ev_pi_amt", "ev_lb_rate", ...
inline const char* envPrefix (int e)
{
    static const char* n[numEnvs] = { "ev_pi_", "ev_pd_", "ev_gain_", "ev_mut_", "ev_col_", "ev_bot_", "ev_fi_", "ev_fb_", "ev_hi_", "ev_hb_", "ev_li_", "ev_lb_" };
    return n[std::max (0, std::min (numEnvs - 1, e))];
}
inline bool isPitchEnv (int e)      { return e == envPitchImpact || e == envPitchDrop; }

// ---- the shape library ---------------------------------------------------------------------------------------------------------
inline uint32_t shapeHash (uint32_t a, uint32_t b)
{
    uint32_t h = a * 0x9e3779b1u ^ (b + 0x7f4a7c15u) * 0x85ebca6bu;
    h ^= h >> 15;  h *= 0x2c1b3c6du;  h ^= h >> 12;  h *= 0x297a2d39u;  h ^= h >> 15;
    return h;
}
inline float hashUnit (uint32_t a, uint32_t b)       { return (float) (shapeHash (a, b) >> 8) / 16777216.0f; }          // 0..1
inline float hashBipolar (uint32_t a, uint32_t b)    { return hashUnit (a, b) * 2.0f - 1.0f; }                         // -1..1

inline constexpr int numLibraryShapes = 24;
inline const char* libraryShapeName (int i)
{
    static const char* n[numLibraryShapes] = { "Full", "Decay", "Fast Decay", "Line Down", "Pluck", "Swell", "Line Up", "Hump", "Dip", "Saw x2", "Saw x4", "Saw x8",
                                               "Wave x2", "Wave x4", "Gate x4", "Steps Down", "Steps Up", "Bounce", "Zap", "Thump", "Hold and Fall", "Random Steps",
                                               "Triplet Pump", "Off" };
    return n[std::max (0, std::min (numLibraryShapes - 1, i))];
}
inline float libraryShapeAt (int i, float xIn)
{
    const float pi = 3.14159265358979f;
    const float x = std::min (xIn, 0.99999f);                  // a repeating shape ends at the end of its last repeat, not at the start of another
    auto fr = [] (float v) { return v - std::floor (v); };
    switch (i)
    {
        case 0:  return 1.0f;
        case 6:  return xIn;
        case 7:  return std::sin (pi * xIn);
        case 1:  return std::exp (-4.0f * x);
        case 2:  return std::exp (-12.0f * x);
        case 3:  return 1.0f - x;
        case 4:  return x < 0.02f ? x / 0.02f : std::exp (-6.0f * (x - 0.02f));
        case 5:  return x * x;
        case 8:  return 1.0f - std::sin (pi * x);
        case 9:  return 1.0f - fr (x * 2.0f);
        case 10: return 1.0f - fr (x * 4.0f);
        case 11: return 1.0f - fr (x * 8.0f);
        case 12: return 0.5f + 0.5f * std::cos (2.0f * pi * 2.0f * x);
        case 13: return 0.5f + 0.5f * std::cos (2.0f * pi * 4.0f * x);
        case 14: return fr (x * 4.0f) < 0.5f ? 1.0f : 0.0f;
        case 15: return 1.0f - std::floor (x * 8.0f) / 7.0f;
        case 16: return std::floor (x * 8.0f) / 7.0f;
        case 17: return std::abs (std::cos (pi * 4.0f * x)) * (1.0f - x);
        case 18: return std::pow (1.0f - x, 8.0f);
        case 19: return x < 0.06f ? 1.0f : std::exp (-9.0f * (x - 0.06f)) * (1.0f - x) / 0.94f;
        case 20: return x < 0.6f ? 1.0f : 1.0f - (x - 0.6f) / 0.4f;
        case 21: return hashUnit (77u, (uint32_t) std::floor (x * 16.0f));
        case 22: return 1.0f - fr (x * 3.0f);
        default: return 0.0f;
    }
}
inline Shape libraryShape (int i)
{
    Shape s;
    for (int k = 0; k < shapePoints; ++k) s[(size_t) k] = std::max (0.0f, std::min (1.0f, libraryShapeAt (i, (float) k / (float) (shapePoints - 1))));
    return s;
}
// the shape each envelope starts with
inline int defaultShapeIndex (int e)
{
    static const int d[numEnvs] = { 18, 6, 0, 12, 1, 0, 2, 1, 2, 0, 2, 0 };
    return d[std::max (0, std::min (numEnvs - 1, e))];
}

// ---- the modifiers: one set of four reshapes all twelve envelopes -------------------------------------------------------------
struct Modifiers
{
    float depth = 0.0f;      // 0..10: cuts the line into pieces and moves them up and down; more pieces as it rises
    float offset = 0.0f;     // 0..1: slides that pattern along the envelope
    float smooth = 0.0f;     // 0..1: rounds the corners
    float contrast = 0.0f;   // 0..1: pushes the lows lower and the highs higher
    bool operator== (const Modifiers& o) const
    {
        auto same = [] (float a, float b) { return ! (a < b) && ! (a > b); };
        return same (depth, o.depth) && same (offset, o.offset) && same (smooth, o.smooth) && same (contrast, o.contrast);
    }
    bool neutral() const                         { return depth <= 0.0f && smooth <= 0.0f && contrast <= 0.0f; }
};

inline void modifyShape (const Shape& in, Shape& out, const Modifiers& m)
{
    out = in;
    if (m.depth > 0.0f)
    {
        const float levels = std::min (6.0f, m.depth * 0.6f);                 // up to 64 pieces
        for (int k = 1; k <= 6; ++k)
        {
            const float weight = std::max (0.0f, std::min (1.0f, levels - (float) (k - 1)));
            if (weight <= 0.0f) break;
            const float amp = 0.22f * std::pow (0.75f, (float) (k - 1)) * weight;
            const float pieces = (float) (1 << k);
            for (int i = 0; i < shapePoints; ++i)
            {
                float x = (float) i / (float) shapePoints + m.offset * (k % 2 == 1 ? 1.0f : -1.0f);
                x -= std::floor (x);
                const auto piece = (uint32_t) (x * pieces);                    // neighbouring pieces go opposite ways, each by its own amount
                out[(size_t) i] += amp * ((piece & 1u) != 0 ? -1.0f : 1.0f) * (0.45f + 0.55f * hashUnit ((uint32_t) k, piece));
            }
        }
        for (auto& v : out) v = std::max (0.0f, std::min (1.0f, v));
    }
    if (m.smooth > 0.0f)
    {
        const int radius = std::max (1, (int) std::lround (m.smooth * m.smooth * 20.0f));
        Shape tmp;
        for (int pass = 0; pass < 3; ++pass)                                   // three box blurs: close to a bell curve
        {
            for (int i = 0; i < shapePoints; ++i)
            {
                float sum = 0.0f;
                for (int j = -radius; j <= radius; ++j) sum += out[(size_t) std::max (0, std::min (shapePoints - 1, i + j))];
                tmp[(size_t) i] = sum / (float) (2 * radius + 1);
            }
            out = tmp;
        }
    }
    if (m.contrast > 0.0f)
    {
        const float g = 1.0f + 4.0f * m.contrast;
        for (auto& v : out)
        {
            const float a = std::pow (std::max (0.0f, v), g), b = std::pow (std::max (0.0f, 1.0f - v), g);
            v = a + b > 1.0e-9f ? a / (a + b) : v;
        }
    }
}

// reads a shape at a position 0..1, between its points
inline float readShape (const Shape& s, double pos)
{
    const double p = std::max (0.0, std::min (1.0, pos)) * (double) (shapePoints - 1);
    const int i = std::min (shapePoints - 2, (int) p);
    const float f = (float) (p - (double) i);
    return s[(size_t) i] + (s[(size_t) i + 1] - s[(size_t) i]) * f;
}

// ---- warping: bends a whole shape by dragging one point of it ---------------------------------------------------------------------
// the point that was at (fromX, fromY) moves to (toX, toY); everything else stretches with it, the ends stay where they are
inline Shape warpShape (const Shape& src, float fromX, float fromY, float toX, float toY)
{
    const float fx = std::max (0.02f, std::min (0.98f, fromX)), tx = std::max (0.02f, std::min (0.98f, toX));
    const float fy = std::max (0.02f, std::min (0.98f, fromY)), ty = std::max (0.02f, std::min (0.98f, toY));
    Shape out;
    for (int i = 0; i < shapePoints; ++i)
    {
        const float x = (float) i / (float) (shapePoints - 1);
        const float sx = x <= tx ? x * fx / tx : fx + (x - tx) * (1.0f - fx) / (1.0f - tx);          // where this point came from
        const float y = readShape (src, sx);
        out[(size_t) i] = y <= fy ? y * ty / fy : ty + (y - fy) * (1.0f - ty) / (1.0f - fy);
    }
    return out;
}

// ---- playing an envelope ---------------------------------------------------------------------------------------------------------
struct EnvP
{
    float amount = 0.0f;         // 0..1 (the pitch envelopes: semitones)
    float attackMs = 1.0f;       // how long the envelope's effect takes to arrive after the note starts
    float releaseMs = 120.0f;    // how long it takes to fade once the note is let go
    float seconds = 1.0f;        // how long the whole shape lasts, start to end
    float drift = 0.0f;          // 0..1: the speed and level wander a little, so a loop never repeats exactly
    bool loop = false;
    float loopStart = 0.5f, loopEnd = 1.0f;      // the looped section, 0..1 along the shape
};

class EnvRun
{
public:
    // a new note: the shape starts again from its beginning. The fade carries on from where it was, so a fast retrigger does not click
    void start (uint32_t seed)       { pos = 0.0;  looping = false;  rnd = seed | 1u;  speedNow = speedTarget = levelNow = levelTarget = 0.0f;  untilDrift = 0.0;  shapeNow = 0.0f; }
    void silence()                   { w = 0.0f; }
    // moves on by dt seconds; returns the envelope's effect, 0..1: the shape's value scaled by its fade in and out
    float advance (const Shape& table, const EnvP& p, double dt, bool held)
    {
        if (p.drift > 0.0f)
        {
            untilDrift -= dt;
            if (untilDrift <= 0.0) { untilDrift = 0.09 + 0.12 * next();  speedTarget = next() * 2.0f - 1.0f;  levelTarget = next() * 2.0f - 1.0f; }
            const float k = (float) std::min (1.0, dt * 9.0);
            speedNow += (speedTarget - speedNow) * k;  levelNow += (levelTarget - levelNow) * k;
        }
        else speedNow = levelNow = 0.0f;

        pos += dt / std::max (0.004, (double) p.seconds) * (1.0 + 0.4 * (double) (p.drift * speedNow));
        if (p.loop)
        {
            const double a = std::max (0.0, std::min (0.98, (double) std::min (p.loopStart, p.loopEnd)));
            const double b = std::max (a + 0.01, std::min (1.0, (double) std::max (p.loopStart, p.loopEnd)));
            if (! looping && pos >= 1.0) { looping = true;  pos = a + std::fmod (pos - 1.0, b - a); }       // the whole shape once, then the loop
            else if (looping && pos >= b) pos = a + std::fmod (pos - b, b - a);
        }
        else if (pos > 1.0) pos = 1.0;

        shapeNow = std::max (0.0f, std::min (1.0f, readShape (table, pos) + 0.12f * p.drift * levelNow));
        if (held) w = std::min (1.0f, w + (float) (dt / std::max (0.0002, 0.001 * (double) p.attackMs)));
        else      w = std::max (0.0f, w - (float) (dt / std::max (0.0002, 0.001 * (double) p.releaseMs)));
        return shapeNow * w;
    }
    double position() const          { return pos; }
    float weight() const             { return w; }
    float shapeValue() const         { return shapeNow; }
    bool atEnd (const EnvP& p) const { return ! p.loop && pos >= 1.0; }

private:
    float next()                     { rnd = rnd * 1664525u + 1013904223u;  return (float) (rnd >> 8) / 16777216.0f; }
    double pos = 0.0, untilDrift = 0.0;
    bool looping = false;
    float w = 0.0f, shapeNow = 0.0f, speedNow = 0.0f, speedTarget = 0.0f, levelNow = 0.0f, levelTarget = 0.0f;
    uint32_t rnd = 1u;
};

// ---- the seed: a repeatable variation of a synth's settings ----------------------------------------------------------------------
// seed 0 is the synth exactly as set. Every other whole seed is one fixed variation; between two whole seeds the settings glide from one
// to the other, so an envelope that moves the seed sweeps through variations without a jump.
inline constexpr int numMutations = 10;
inline float mutationAt (int seed, int kind, int which)
{
    return seed <= 0 ? 0.0f : hashBipolar ((uint32_t) seed * 31u + (uint32_t) kind * 7u + 3u, (uint32_t) which + 11u);
}
inline void mutationVector (float seed, int kind, float* out)
{
    const float s = std::max (0.0f, std::min (2000.0f, seed));
    const int a = (int) s;
    float f = s - (float) a;
    f = f * f * (3.0f - 2.0f * f);
    for (int i = 0; i < numMutations; ++i) out[i] = mutationAt (a, kind, i) * (1.0f - f) + mutationAt (a + 1, kind, i) * f;
}

// ---- a 24 dB/octave crossover (two matched 12 dB filters in series each way: the two halves add back to the whole) ----------------
class CrossoverFilter
{
public:
    void reset()                         { for (auto& v : z) v = 0.0f; }
    void set (float hz, float sampleRate)
    {
        const float g = std::tan (3.14159265358979f * std::max (10.0f, std::min (0.45f * sampleRate, hz)) / sampleRate);
        const float k = 1.41421356f;
        a1 = 1.0f / (1.0f + g * (g + k));  a2 = g * a1;  a3 = g * a2;  kk = k;
    }
    void process (float in, float& low, float& high)
    {
        float lp, bp, hp;
        stage (0, in, lp, bp, hp);
        float l2, b2, h2;
        stage (1, lp, l2, b2, h2);   low = l2;
        stage (2, hp, l2, b2, h2);   high = h2;
    }
    void flush()                         { for (auto& v : z) if (std::abs (v) < 1.0e-20f) v = 0.0f; }
private:
    void stage (int n, float in, float& lp, float& bp, float& hp)
    {
        float& a = z[(size_t) n * 2], & b = z[(size_t) n * 2 + 1];
        const float v3 = in - b, v1 = a1 * a + a2 * v3, v2 = b + a2 * a + a3 * v3;
        a = 2.0f * v1 - a;  b = 2.0f * v2 - b;
        lp = v2;  bp = v1;  hp = in - kk * v1 - v2;
    }
    std::array<float, 6> z {};
    float a1 = 1.0f, a2 = 0.0f, a3 = 0.0f, kk = 1.41421356f;
};

} // namespace skweepy::bass
