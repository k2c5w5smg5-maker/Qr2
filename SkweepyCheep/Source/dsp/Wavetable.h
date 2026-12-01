// Band-limited wavetable built from a hand-drawn single cycle.
// Build on a non-audio thread, then hand the finished (immutable) table to the audio thread.
#pragma once

#include <array>
#include <cmath>
#include <complex>
#include <vector>

namespace skweepy
{

class Wavetable
{
public:
    static constexpr int tableSize = 2048;
    static constexpr int numLevels = 11;       // level L keeps harmonics 1 .. (1024 >> L)

    // shape: one cycle as numPoints samples in -1..+1, joined by straight lines (what the editor draws).
    void build (const float* shape, int numPoints)
    {
        std::vector<std::complex<float>> spectrum ((size_t) tableSize);
        for (int i = 0; i < tableSize; ++i)
        {
            const float pos = (float) i * (float) numPoints / (float) tableSize;
            const int i0 = (int) pos % numPoints, i1 = (i0 + 1) % numPoints;
            const float frac = pos - std::floor (pos);
            spectrum[(size_t) i] = shape[i0] + (shape[i1] - shape[i0]) * frac;
        }

        fft (spectrum, false);
        spectrum[0] = 0.0f;                    // no DC

        std::vector<std::complex<float>> work ((size_t) tableSize);
        float peak = 0.0f;
        for (int level = 0; level < numLevels; ++level)
        {
            const int maxHarmonic = (tableSize / 2) >> level;
            for (int k = 0; k < tableSize; ++k)
            {
                const int harmonic = k <= tableSize / 2 ? k : tableSize - k;
                // the Nyquist bin is dropped too: it has no well-defined phase
                work[(size_t) k] = (harmonic <= maxHarmonic && harmonic < tableSize / 2) ? spectrum[(size_t) k] : 0.0f;
            }
            fft (work, true);
            auto& table = tables[(size_t) level];
            for (int i = 0; i < tableSize; ++i)
            {
                table[(size_t) i] = work[(size_t) i].real() / (float) tableSize;
                if (level == 0) peak = std::max (peak, std::abs (table[(size_t) i]));
            }
            table[(size_t) tableSize] = table[0];   // guard sample for interpolation
        }

        const float gain = peak > 1.0e-6f ? 1.0f / peak : 0.0f;   // a flat line stays silent
        for (auto& table : tables)
            for (auto& v : table)
                v *= gain;
    }

    // phase 0..1, inc = cycles per sample (so harmonics above 0.5 / inc would alias)
    float lookup (double phase, double inc) const
    {
        const float wanted = inc > 0.0 ? (float) std::log2 (inc * (double) tableSize) : 0.0f; // 0 when 1024 harmonics fit
        // +0.415 (log2 of 4/3) keeps the upper level's top harmonics clear of folding back below ~16 kHz
        const float levelF = std::max (0.0f, std::min ((float) (numLevels - 1), wanted + 0.415f));
        const int   l0 = (int) levelF, l1 = std::min (numLevels - 1, l0 + 1);
        const float blend = levelF - (float) l0;

        const double pos = phase * (double) tableSize;
        const int    i = (int) pos & (tableSize - 1);
        const float  f = (float) (pos - std::floor (pos));

        const auto& a = tables[(size_t) l0];
        const auto& b = tables[(size_t) l1];
        const float va = a[(size_t) i] + (a[(size_t) i + 1] - a[(size_t) i]) * f;
        const float vb = b[(size_t) i] + (b[(size_t) i + 1] - b[(size_t) i]) * f;
        return va + (vb - va) * blend;
    }

private:
    // In-place radix-2 FFT (size must be a power of two). Unscaled in both directions.
    static void fft (std::vector<std::complex<float>>& a, bool inverse)
    {
        const size_t n = a.size();
        for (size_t i = 1, j = 0; i < n; ++i)
        {
            size_t bit = n >> 1;
            for (; j & bit; bit >>= 1) j ^= bit;
            j ^= bit;
            if (i < j) std::swap (a[i], a[j]);
        }
        const double pi = 3.14159265358979323846;
        for (size_t len = 2; len <= n; len <<= 1)
        {
            const double angle = 2.0 * pi / (double) len * (inverse ? 1.0 : -1.0);
            const std::complex<double> step (std::cos (angle), std::sin (angle));
            for (size_t i = 0; i < n; i += len)
            {
                std::complex<double> w (1.0, 0.0);
                for (size_t k = 0; k < len / 2; ++k)
                {
                    const std::complex<float> wf ((float) w.real(), (float) w.imag());
                    const auto u = a[i + k], v = a[i + k + len / 2] * wf;
                    a[i + k] = u + v;
                    a[i + k + len / 2] = u - v;
                    w *= step;
                }
            }
        }
    }

    std::array<std::array<float, tableSize + 1>, numLevels> tables {};
};

} // namespace skweepy
