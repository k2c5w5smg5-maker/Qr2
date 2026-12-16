// Lyrebird: the small building blocks every effect and defect is made from. Plain C++, nothing allocated while playing.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace skweepy::lyre::dsp
{
constexpr float pi = 3.14159265358979f, twoPi = 6.28318530717959f;
inline float dbToGain (float db)            { return std::pow (10.0f, db * 0.05f); }
inline float gainToDb (float g)             { return 20.0f * std::log10 (std::max (g, 1.0e-9f)); }
inline float frac (float x)                 { return x - std::floor (x); }
inline float softClip (float x)             { return x / (1.0f + std::abs (x)); }
inline float fastTanh (float x)             { const float x2 = x * x;  return std::clamp (x * (27.0f + x2) / (27.0f + 9.0f * x2), -1.0f, 1.0f); }
inline float smoothCoef (double sr, double ms)   { return (float) (1.0 - std::exp (-1.0 / (std::max (0.01, ms) * 0.001 * sr))); }

// a state-variable filter (the trapezoid one): low, band, high, notch and peak at once
struct Svf
{
    float g = 0.1f, k = 1.4f, a1 = 0, a2 = 0, a3 = 0, s1 = 0, s2 = 0, lp = 0, bp = 0, hp = 0;
    void set (double sr, double f, double q)
    {
        g = (float) std::tan (3.141592653589793 * std::clamp (f, 10.0, 0.46 * sr) / sr);  k = (float) (1.0 / std::max (0.3, q));
        a1 = 1.0f / (1.0f + g * (g + k));  a2 = g * a1;  a3 = g * a2;
    }
    void run (float x)
    {
        const float v3 = x - s2, v1 = a1 * s1 + a2 * v3, v2 = s2 + a2 * s1 + a3 * v3;
        s1 = 2.0f * v1 - s1;  s2 = 2.0f * v2 - s2;
        lp = v2;  bp = v1;  hp = x - k * v1 - v2;
        if (! std::isfinite (s1) || ! std::isfinite (s2)) reset();
    }
    float notch() const                     { return lp + hp; }
    float bpNorm() const                    { return k * bp; }          // a band pass that peaks at 1
    void reset()                            { s1 = s2 = lp = bp = hp = 0.0f; }
};

struct OnePole
{
    float z = 0.0f, a = 1.0f;
    void set (double sr, double f)          { a = (float) (1.0 - std::exp (-6.283185307179586 * std::clamp (f, 0.01, 0.45 * sr) / sr)); }
    float lp (float x)                      { z += (x - z) * a;  return z; }
    float hp (float x)                      { z += (x - z) * a;  return x - z; }
    void reset()                            { z = 0.0f; }
};

// the RBJ cookbook filters
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    float run (float x)                     { const float y = b0 * x + z1;  z1 = b1 * x - a1 * y + z2;  z2 = b2 * x - a2 * y;  return y; }
    void reset()                            { z1 = z2 = 0.0f; }
    void norm (double B0, double B1, double B2, double A0, double A1, double A2)
    {
        b0 = (float) (B0 / A0);  b1 = (float) (B1 / A0);  b2 = (float) (B2 / A0);  a1 = (float) (A1 / A0);  a2 = (float) (A2 / A0);
    }
    static double w (double sr, double f)   { return 6.283185307179586 * std::clamp (f, 5.0, 0.47 * sr) / sr; }
    void peak (double sr, double f, double q, double db)
    {
        const double A = std::pow (10.0, db / 40.0), w0 = w (sr, f), al = std::sin (w0) / (2.0 * std::max (0.1, q)), c = std::cos (w0);
        norm (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    void lowShelf (double sr, double f, double db, double s = 0.8)
    {
        const double A = std::pow (10.0, db / 40.0), w0 = w (sr, f), c = std::cos (w0), al = std::sin (w0) / 2.0 * std::sqrt ((A + 1 / A) * (1 / s - 1) + 2), sq = 2 * std::sqrt (A) * al;
        norm (A * ((A + 1) - (A - 1) * c + sq), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - sq), (A + 1) + (A - 1) * c + sq, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - sq);
    }
    void highShelf (double sr, double f, double db, double s = 0.8)
    {
        const double A = std::pow (10.0, db / 40.0), w0 = w (sr, f), c = std::cos (w0), al = std::sin (w0) / 2.0 * std::sqrt ((A + 1 / A) * (1 / s - 1) + 2), sq = 2 * std::sqrt (A) * al;
        norm (A * ((A + 1) + (A - 1) * c + sq), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - sq), (A + 1) - (A - 1) * c + sq, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - sq);
    }
    void lowPass (double sr, double f, double q = 0.7071)
    {
        const double w0 = w (sr, f), al = std::sin (w0) / (2 * q), c = std::cos (w0);
        norm ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void highPass (double sr, double f, double q = 0.7071)
    {
        const double w0 = w (sr, f), al = std::sin (w0) / (2 * q), c = std::cos (w0);
        norm ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void bandPass (double sr, double f, double q)
    {
        const double w0 = w (sr, f), al = std::sin (w0) / (2 * q), c = std::cos (w0);
        norm (al, 0, -al, 1 + al, -2 * c, 1 - al);
    }
};

// a delay line: read any (fractional) number of samples back. 0 is the sample written last.
struct Line
{
    std::vector<float> buf;  int w = 0, mask = 0;
    void prepare (int maxSamples)           { int n = 16; while (n < maxSamples + 8) n <<= 1; buf.assign ((size_t) n, 0.0f); mask = n - 1; w = 0; }
    void clear()                            { std::fill (buf.begin(), buf.end(), 0.0f);  w = 0; }
    int size() const                        { return mask + 1; }
    void push (float x)                     { buf[(size_t) w] = x;  w = (w + 1) & mask; }
    float tap (int d) const                 { return buf[(size_t) ((w - 1 - d) & mask)]; }
    float read (float d) const              // cubic (Hermite) between the samples
    {
        d = std::clamp (d, 2.0f, (float) (mask - 4));
        const float pos = (float) (w - 1) - d;  const float fl = std::floor (pos);  const int i = (int) fl;  const float t = pos - fl;
        const float y0 = buf[(size_t) ((i - 1) & mask)], y1 = buf[(size_t) (i & mask)], y2 = buf[(size_t) ((i + 1) & mask)], y3 = buf[(size_t) ((i + 2) & mask)];
        const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * t + c2) * t + c1) * t + y1;
    }
    // read at an absolute position (counted the way w counts, wrapping)
    float readAt (double pos) const
    {
        const double fl = std::floor (pos);  const int i = (int) (int64_t) fl;  const float t = (float) (pos - fl);
        const float a = buf[(size_t) (i & mask)], b = buf[(size_t) ((i + 1) & mask)];
        return a + (b - a) * t;
    }
};

// a Schroeder all-pass: spreads a sound out in time without colouring it
struct Allpass
{
    Line line;  float d = 100.0f, g = 0.6f;
    void prepare (int maxSamples)           { line.prepare (maxSamples); }
    float run (float x)                     { const float z = line.read (d);  const float v = x + g * z;  line.push (v);  return z - g * v; }
    float runMod (float x, float dm)        { const float z = line.read (std::max (2.0f, d + dm));  const float v = x + g * z;  line.push (v);  return z - g * v; }
    void clear()                            { line.clear(); }
};

// first-order all-pass (phasers, the spring's chirp)
struct Ap1
{
    float a = 0.0f, z = 0.0f;
    float run (float x)                     { const float y = a * x + z;  z = x - a * y;  return y; }
    void setHz (double sr, double f)        { const double t = std::tan (3.141592653589793 * std::clamp (f, 10.0, 0.45 * sr) / sr);  a = (float) ((t - 1.0) / (t + 1.0)); }
    void reset()                            { z = 0.0f; }
};

struct Rng
{
    uint32_t s = 0x9e3779b9u;
    void seed (uint32_t v)                  { s = v ? v : 0x9e3779b9u; }
    uint32_t next()                         { s ^= s << 13;  s ^= s >> 17;  s ^= s << 5;  return s; }
    float uni()                             { return (float) (next() >> 8) * (1.0f / 16777216.0f); }      // 0..1
    float bi()                              { return uni() * 2.0f - 1.0f; }
    bool chance (float p)                   { return uni() < p; }
};

// how loud: follows the level up quickly and down slowly
struct Follower
{
    float y = 0.0f, att = 0.1f, rel = 0.001f;
    void set (double sr, double attMs, double relMs)   { att = smoothCoef (sr, attMs);  rel = smoothCoef (sr, relMs); }
    float run (float x)                     { const float a = std::abs (x);  y += (a - y) * (a > y ? att : rel);  return y; }
    void reset()                            { y = 0.0f; }
};

// a pitch shifter: two read heads sweep through a short delay, each faded in and out, half a window apart
struct Shifter
{
    Line line;  float phase = 0.0f;
    void prepare (int maxSamples)           { line.prepare (maxSamples); }
    void clear()                            { line.clear();  phase = 0.0f; }
    float run (float x, float ratio, float window)
    {
        line.push (x);
        window = std::clamp (window, 64.0f, (float) (line.size() - 16));
        phase += (1.0f - ratio) / window;
        phase -= std::floor (phase);
        const float p2 = frac (phase + 0.5f);
        const float g1 = std::sin (pi * phase), g2 = std::sin (pi * p2);
        return line.read (2.0f + phase * window) * g1 * g1 + line.read (2.0f + p2 * window) * g2 * g2;
    }
};

// a 90-degree phase splitter (two all-pass chains): turns a sound into its two quadrature halves, for frequency shifting
struct Hilbert
{
    struct Path
    {
        float c[4] {};  float x1[4] {}, x2[4] {}, y1[4] {}, y2[4] {};
        float run (float x)
        {
            for (int i = 0; i < 4; ++i)
            {
                const float y = c[i] * (x + y2[i]) - x2[i];
                x2[i] = x1[i];  x1[i] = x;  y2[i] = y1[i];  y1[i] = y;
                x = y;
            }
            return x;
        }
        void reset()                        { for (int i = 0; i < 4; ++i) x1[i] = x2[i] = y1[i] = y2[i] = 0.0f; }
    };
    Path a, b;  float delayed = 0.0f;
    Hilbert()
    {
        const float ca[4] = { 0.6923878f, 0.9360654322959f, 0.9882295226860f, 0.9987488452737f };
        const float cb[4] = { 0.4021921162426f, 0.8561710882420f, 0.9722909545651f, 0.9952884791278f };
        for (int i = 0; i < 4; ++i) { a.c[i] = ca[i] * ca[i];  b.c[i] = cb[i] * cb[i]; }
    }
    void run (float x, float& re, float& im)    { re = a.run (x);  im = delayed;  delayed = b.run (x); }
    void reset()                            { a.reset();  b.reset();  delayed = 0.0f; }
};

// an LFO: the phase (0..1) and the usual shapes
struct Lfo
{
    double phase = 0.0;  float held = 0.0f, last = 0.0f;
    float step (double hz, double sr)       { phase += hz / sr;  bool wrapped = false;  if (phase >= 1.0) { phase -= std::floor (phase);  wrapped = true; }  if (wrapped) { last = held; } return (float) phase; }
    static float shape (int s, float p, float held)
    {
        switch (s)
        {
            case 0:  return std::sin (twoPi * p);                                  // sine
            case 1:  return 1.0f - 4.0f * std::abs (p - 0.5f);                    // triangle (from -1 at 0)
            case 2:  return p < 0.5f ? 1.0f : -1.0f;                              // square
            case 3:  return 1.0f - 2.0f * p;                                      // saw down
            default: return held;                                                 // random (held per cycle)
        }
    }
};

// the 8-line feedback delay network every reverb here uses
struct Fdn
{
    static constexpr int n = 8;
    std::array<Line, n> lines;  std::array<OnePole, n> damp;  std::array<float, n> len {}, gain {};
    std::array<Allpass, 8> diffuse;          // four in front of each side
    double sr = 48000.0, modPhase = 0.0;
    void prepare (double rate)
    {
        sr = rate;
        for (auto& l : lines) l.prepare ((int) (0.32 * sr));
        for (auto& d : diffuse) d.prepare ((int) (0.04 * sr));
        set (0.5f, 2.0f, 8000.0f, 0.75f);
    }
    void clear()                            { for (auto& l : lines) l.clear();  for (auto& d : diffuse) d.clear();  for (auto& f : damp) f.reset(); }
    // size 0..1, decay in seconds, damping corner in Hz, diffusion 0..1
    void set (float size, float decay, float dampHz, float diffusion)
    {
        static const float baseMs[n] = { 29.7f, 37.1f, 41.1f, 43.7f, 53.3f, 59.1f, 67.9f, 73.1f };
        static const float apMs[8] = { 4.7f, 3.6f, 12.7f, 9.3f, 5.1f, 3.3f, 11.9f, 8.6f };
        const float scale = 0.25f + 3.4f * size * size;
        for (int i = 0; i < n; ++i)
        {
            len[(size_t) i] = std::min (baseMs[i] * scale * 0.001f * (float) sr, 0.3f * (float) sr);
            gain[(size_t) i] = std::pow (10.0f, -3.0f * len[(size_t) i] / (std::max (0.05f, decay) * (float) sr));
            damp[(size_t) i].set (sr, dampHz);
        }
        for (int i = 0; i < 8; ++i) { diffuse[(size_t) i].d = apMs[i] * 0.001f * (float) sr * (0.5f + size);  diffuse[(size_t) i].g = 0.35f + 0.35f * diffusion; }
    }
    void run (float inL, float inR, float& outL, float& outR, float mod)
    {
        for (int i = 0; i < 4; ++i) { inL = diffuse[(size_t) i].run (inL);  inR = diffuse[(size_t) (i + 4)].run (inR); }
        modPhase += 0.7 / sr;  if (modPhase >= 1.0) modPhase -= 1.0;
        const float m = mod * 0.0025f * (float) sr * std::sin (6.2831853f * (float) modPhase);
        std::array<float, n> y;
        for (int i = 0; i < n; ++i)
        {
            const float d = len[(size_t) i] + (i == 0 ? m : i == 3 ? -m : i == 5 ? 0.7f * m : 0.0f);
            y[(size_t) i] = damp[(size_t) i].lp (lines[(size_t) i].read (d)) * gain[(size_t) i];
        }
        // the Hadamard mix: every line feeds every other
        std::array<float, n> h = y;
        for (int span = 1; span < n; span <<= 1)
            for (int i = 0; i < n; i += span * 2)
                for (int j = i; j < i + span; ++j) { const float a = h[(size_t) j], b = h[(size_t) (j + span)];  h[(size_t) j] = a + b;  h[(size_t) (j + span)] = a - b; }
        const float norm = 0.35355339f;
        for (int i = 0; i < n; ++i)
        {
            float v = h[(size_t) i] * norm + ((i & 1) ? inR : inL) * 0.5f;
            if (! std::isfinite (v)) v = 0.0f;
            lines[(size_t) i].push (v);
        }
        outL = 0.6f * (y[0] - y[2] + y[4] - y[6]);
        outR = 0.6f * (y[1] - y[3] + y[5] - y[7]);
    }
};

} // namespace skweepy::lyre::dsp
