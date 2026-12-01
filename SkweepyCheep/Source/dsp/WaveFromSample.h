// Turns a recording into a single-cycle wave shape for an oscillator (fundamentals from 20 Hz to 4 kHz).
// It finds the loudest steady part, detects the pitch there (YIN), and averages several cycles,
// resampled to the editor's points, starting at a rising zero crossing. Sounds with no clear pitch
// give a short slice of the waveform instead. Framework-free so it can be unit-tested.
#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

namespace skweepy
{

struct CycleResult
{
    enum class Kind { silent, pitched, slice };
    Kind kind = Kind::silent;
    float hz = 0.0f;              // detected fundamental (pitched only)
    float confidence = 0.0f;      // 0..1, how periodic the sound is
};

// shape receives numPoints values in -1..+1 (peak 0.95). On Kind::silent it is left untouched.
inline CycleResult extractCycle (const float* x, int n, double sampleRate, float* shape, int numPoints)
{
    CycleResult result;
    if (x == nullptr || n < 64 || sampleRate <= 0.0 || numPoints < 2)
        return result;

    // 1. the loudest 100 ms (skipping the first 30 ms of attack where possible)
    const int hop = std::max (32, (int) (0.05 * sampleRate));
    const int win = std::max (64, std::min (n, (int) (0.1 * sampleRate)));
    const int skip = n > win * 2 ? std::min (n - win, (int) (0.03 * sampleRate)) : 0;
    int bestStart = skip;
    double bestEnergy = -1.0;
    for (int s = skip; s + win <= n; s += hop)
    {
        double e = 0.0;
        for (int i = s; i < s + win; ++i) e += (double) x[i] * x[i];
        if (e > bestEnergy) { bestEnergy = e; bestStart = s; }
    }
    if (bestEnergy <= 1.0e-10 * win)
        return result;                                     // silent

    // 2. analysis segment: up to 250 ms starting there, DC removed
    const int segLen = std::min (n - bestStart, std::max (win, (int) (0.25 * sampleRate)));
    std::vector<float> seg ((size_t) segLen);
    double mean = 0.0;
    for (int i = 0; i < segLen; ++i) mean += x[bestStart + i];
    mean /= segLen;
    for (int i = 0; i < segLen; ++i) seg[(size_t) i] = (float) (x[bestStart + i] - mean);

    // 3. pitch by YIN's cumulative-mean-normalised difference (20 Hz .. 4 kHz)
    const int minLag = std::max (2, (int) (sampleRate / 4000.0));      // up to 4 kHz, so high notes are not read an octave down
    const int maxLag = std::min (segLen / 2, (int) (sampleRate / 20.0));
    double period = 0.0;
    if (maxLag > minLag + 2)
    {
        const int w = segLen - maxLag - 1;                 // lags run to maxLag + 1
        std::vector<double> d ((size_t) maxLag + 2, 0.0);
        for (int lag = 1; lag <= maxLag + 1; ++lag)
        {
            double sum = 0.0;
            for (int i = 0; i < w; ++i)
            {
                const double diff = (double) seg[(size_t) i] - seg[(size_t) (i + lag)];
                sum += diff * diff;
            }
            d[(size_t) lag] = sum;
        }
        std::vector<double> dn (d.size(), 1.0);
        double running = 0.0;
        for (int lag = 1; lag <= maxLag + 1; ++lag)
        {
            running += d[(size_t) lag];
            dn[(size_t) lag] = running > 0.0 ? d[(size_t) lag] * lag / running : 1.0;
        }

        int best = -1;
        for (int lag = minLag; lag <= maxLag; ++lag)
            if (dn[(size_t) lag] < 0.2)
            {
                while (lag + 1 <= maxLag && dn[(size_t) lag + 1] < dn[(size_t) lag]) ++lag;   // walk to the dip's bottom
                best = lag;
                break;
            }
        if (best < 0)                                      // nothing under the threshold: take the global dip
        {
            best = minLag;
            for (int lag = minLag; lag <= maxLag; ++lag)
                if (dn[(size_t) lag] < dn[(size_t) best]) best = lag;
        }

        result.confidence = (float) std::max (0.0, std::min (1.0, 1.0 - dn[(size_t) best]));
        if (result.confidence >= 0.6f)
        {
            const double a = dn[(size_t) best - 1], b = dn[(size_t) best], c = dn[(size_t) best + 1];
            const double denom = a - 2.0 * b + c;
            const double shift = std::abs (denom) > 1.0e-12 ? 0.5 * (a - c) / denom : 0.0;
            period = (double) best + std::max (-0.5, std::min (0.5, shift));
        }
    }

    const auto segAt = [&] (double pos)
    {
        const double p = std::max (0.0, std::min ((double) (segLen - 1), pos));
        const int i = (int) p;
        const int j = std::min (segLen - 1, i + 1);
        const float f = (float) (p - (double) i);
        return seg[(size_t) i] + (seg[(size_t) j] - seg[(size_t) i]) * f;
    };

    std::vector<double> out ((size_t) numPoints, 0.0);
    if (period > 0.0)
    {
        // 4a. average up to 8 cycles, starting at a rising zero crossing
        result.kind = CycleResult::Kind::pitched;
        result.hz = (float) (sampleRate / period);
        double start = 0.0;
        for (int i = 1; i < (int) period + 1 && i < segLen; ++i)
            if (seg[(size_t) i - 1] < 0.0f && seg[(size_t) i] >= 0.0f)
            {
                start = (double) (i - 1) + (double) (-seg[(size_t) i - 1]) / (double) (seg[(size_t) i] - seg[(size_t) i - 1]);
                break;
            }
        // average 8 cycles of a steady tone, fewer when it wavers (vibrato would blur the shape)
        const int wanted = result.confidence >= 0.95f ? 8 : 3;
        const int cycles = std::max (1, std::min (wanted, (int) (((double) segLen - start) / period) - 1));
        for (int k = 0; k < cycles; ++k)
            for (int j = 0; j < numPoints; ++j)
                out[(size_t) j] += segAt (start + (k + (double) j / numPoints) * period);
        for (auto& v : out) v /= cycles;
    }
    else
    {
        // 4b. no clear pitch: a 6 ms slice of the loudest part
        result.kind = CycleResult::Kind::slice;
        const double span = std::min ((double) segLen - 1.0, 0.006 * sampleRate);
        for (int j = 0; j < numPoints; ++j)
            out[(size_t) j] = segAt (span * j / numPoints);
    }

    // 5. centre and normalise
    double m = 0.0;
    for (double v : out) m += v;
    m /= numPoints;
    double peak = 0.0;
    for (auto& v : out) { v -= m; peak = std::max (peak, std::abs (v)); }
    if (peak < 1.0e-6)
    {
        result.kind = CycleResult::Kind::silent;
        return result;
    }
    for (int j = 0; j < numPoints; ++j)
        shape[j] = (float) (out[(size_t) j] * 0.95 / peak);
    return result;
}

} // namespace skweepy
