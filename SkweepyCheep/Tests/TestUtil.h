// Tiny helpers shared by the plain-C++ tests.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace test
{

inline int failures = 0;

inline void check (bool ok, const char* what)
{
    std::printf ("%s %s\n", ok ? "ok:  " : "FAIL:", what);
    if (! ok) ++failures;
}

inline int finish()
{
    std::printf (failures == 0 ? "ALL PASSED\n" : "%d FAILED\n", failures);
    return failures == 0 ? 0 : 1;
}

inline float rms (const std::vector<float>& b, size_t from, size_t to)
{
    double s = 0.0;
    for (size_t i = from; i < to; ++i) s += (double) b[i] * b[i];
    return (float) std::sqrt (s / (double) (to - from));
}

inline float peak (const std::vector<float>& b, size_t from, size_t to)
{
    float p = 0.0f;
    for (size_t i = from; i < to; ++i) p = std::max (p, std::abs (b[i]));
    return p;
}

inline bool allFinite (const std::vector<float>& b)
{
    for (float v : b) if (! std::isfinite (v)) return false;
    return true;
}

// Magnitude of one frequency component (Goertzel), normalised so a full-scale sine reads 1.
inline float magnitudeAt (const std::vector<float>& b, size_t from, size_t count, double hz, double sr)
{
    count = std::min (count, b.size() > from ? b.size() - from : (size_t) 0);      // never read past the end of the buffer
    if (count == 0) return 0.0f;
    const double w = 2.0 * 3.14159265358979323846 * hz / sr;
    double re = 0.0, im = 0.0;
    for (size_t i = 0; i < count; ++i)
    {
        const double window = 0.5 - 0.5 * std::cos (2.0 * 3.14159265358979323846 * (double) i / (double) count);
        re += b[from + i] * window * std::cos (w * (double) i);
        im -= b[from + i] * window * std::sin (w * (double) i);
    }
    return (float) (4.0 * std::sqrt (re * re + im * im) / (double) count);
}

// Fundamental by normalised autocorrelation: first strong peak, refined by parabolic interpolation.
inline float pitchHz (const std::vector<float>& b, size_t from, double sr, double minHz = 30.0, double maxHz = 2500.0)
{
    const int n = 8192;
    const int minLag = (int) (sr / maxHz), maxLag = (int) (sr / minHz);
    if (from + (size_t) (n + maxLag + 2) > b.size())
    {
        std::printf ("      (pitchHz: not enough audio after the measuring point)\n");
        return 0.0f;
    }
    std::vector<double> ac ((size_t) maxLag + 2, 0.0);
    double best = 0.0;
    for (int lag = minLag - 1; lag <= maxLag + 1; ++lag)
    {
        double s = 0.0;
        for (int i = 0; i < n; ++i) s += (double) b[from + (size_t) i] * b[from + (size_t) (i + lag)];
        ac[(size_t) lag] = s;
        if (lag >= minLag && lag <= maxLag) best = std::max (best, s);
    }
    for (int lag = minLag; lag <= maxLag; ++lag)
    {
        const double v = ac[(size_t) lag];
        if (v > 0.93 * best && v >= ac[(size_t) lag - 1] && v >= ac[(size_t) lag + 1])
        {
            const double a = ac[(size_t) lag - 1], c = ac[(size_t) lag + 1];
            const double shift = (a - c) / (2.0 * (a - 2.0 * v + c));
            return (float) (sr / ((double) lag + (std::isfinite (shift) ? shift : 0.0)));
        }
    }
    return 0.0f;
}

// Cycle-by-cycle frequency from rising zero crossings (for clean tones that are changing pitch).
// Returns the lowest and highest frequency seen between from and to.
inline void hzRange (const std::vector<float>& b, size_t from, size_t to, double sr, float& lo, float& hi)
{
    lo = 1.0e9f;  hi = 0.0f;
    double previous = -1.0;
    for (size_t i = from + 1; i < to && i < b.size(); ++i)
        if (b[i - 1] < 0.0f && b[i] >= 0.0f)
        {
            const double crossing = (double) (i - 1) + (double) (-b[i - 1]) / (double) (b[i] - b[i - 1]);
            if (previous >= 0.0)
            {
                const float hz = (float) (sr / (crossing - previous));
                lo = std::min (lo, hz);  hi = std::max (hi, hz);
            }
            previous = crossing;
        }
}

// Frequency of the cycle around one moment.
inline float instantHz (const std::vector<float>& b, size_t around, double sr)
{
    float lo, hi;
    const size_t span = (size_t) (sr * 0.012);
    hzRange (b, around > span ? around - span : 0, around + span, sr, lo, hi);
    return 0.5f * (lo + hi);
}

inline bool closeTo (float value, float target, float tolerance)   { return std::abs (value - target) <= tolerance; }

} // namespace test
