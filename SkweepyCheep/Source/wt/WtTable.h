// A wavetable: a stack of single-cycle frames, each stored band-limited at ten levels (mips). A high note reads a mip with
// few harmonics, so nothing above the Nyquist frequency is ever in the table and the oscillator cannot alias from its table.
//   mip m keeps harmonics 1 .. 512 >> m and is stored with four samples per top harmonic (never fewer than 32 samples).
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "Fft.h"

#include "WtSimd.h"

namespace skweepy::wt
{

inline constexpr int frameSize = 2048, numMips = 10;
inline constexpr int mipHarmonics (int m)  { return 512 >> m; }
inline constexpr int mipSize (int m)       { return 4 * mipHarmonics (m) > 32 ? 4 * mipHarmonics (m) : 32; }
inline constexpr int mipBits (int m)       { int b = 0; while ((1 << b) < mipSize (m)) ++b; return b; }

// Each mip is stored with one guard sample before it and two after (copies of the wrap-around), so a cubic read needs no masking.
inline constexpr int mipStored (int m)     { return mipSize (m) + 3; }
inline constexpr std::array<int, numMips + 1> makeMipOffsets()
{
    std::array<int, numMips + 1> a {};
    for (int m = 0; m < numMips; ++m) a[(size_t) m + 1] = a[(size_t) m] + mipStored (m);
    return a;
}
inline constexpr std::array<int, numMips + 1> mipOffsets = makeMipOffsets();

// per-mip constants for the phase -> table index split (precomputed: no loop at read time)
struct MipSplit { uint32_t shift, mask; float inv; };
inline constexpr std::array<MipSplit, numMips> makeMipSplits()
{
    std::array<MipSplit, numMips> a {};
    for (int m = 0; m < numMips; ++m)
    {
        const uint32_t shift = (uint32_t) (32 - mipBits (m));
        a[(size_t) m] = { shift, (1u << shift) - 1u, 1.0f / (float) (1u << shift) };
    }
    return a;
}
inline constexpr std::array<MipSplit, numMips> mipSplits = makeMipSplits();

// Phases are 32-bit fixed point: 2^32 is one cycle. (Cheaper than doubles, and it wraps by itself.)
inline constexpr double phaseScale = 4294967296.0;
inline uint32_t toPhase (double cycles)   { return (uint32_t) (int64_t) (cycles * phaseScale); }
inline double fromPhase (uint32_t p)      { return (double) p * (1.0 / phaseScale); }

class Table
{
public:
    std::string name;
    int numFrames = 0;

    // Each frame is frameSize samples of one cycle, any content. It is analysed, its DC removed, its level matched to the other
    // frames (peak and RMS limited) and band-limited into the mips.
    void build (const std::string& tableName, const std::vector<std::vector<double>>& frames)
    {
        name = tableName;
        numFrames = (int) frames.size();
        const auto& off = mipOffsets;
        stride = off[numMips];
        store.assign ((size_t) numFrames * (size_t) stride, 0.0f);

        std::vector<std::complex<double>> spec (frameSize), small;
        for (int f = 0; f < numFrames; ++f)
        {
            for (int i = 0; i < frameSize; ++i) spec[(size_t) i] = frames[(size_t) f][(size_t) i];
            fft (spec.data(), frameSize, false);
            spec[0] = 0.0;

            double gain = 1.0;                                            // level-match from the fullest mip
            {
                const auto t0 = synth (spec, mipHarmonics (0), frameSize);
                double peak = 1.0e-9, sq = 0.0;
                for (double v : t0) { peak = std::max (peak, std::abs (v)); sq += v * v; }
                const double rms = std::sqrt (sq / frameSize) + 1.0e-9;
                gain = std::min (0.9 / peak, 0.4 / rms);
            }
            for (int m = 0; m < numMips; ++m)
            {
                const int size = mipSize (m);
                // the inverse transform at the mip's own size: only the harmonics it keeps, with a soft cut at the top
                const int h = std::min (mipHarmonics (m), size / 2 - 1);
                small.assign ((size_t) size, std::complex<double> (0.0, 0.0));
                for (int k = 1; k <= h; ++k)
                {
                    const double edge = 0.75 * h;
                    const double w = k <= edge ? 1.0 : 0.5 * (1.0 + std::cos (3.141592653589793 * (k - edge) / (h - edge + 1.0)));
                    const auto v = spec[(size_t) k] * (w / frameSize);
                    small[(size_t) k] = v;
                    small[(size_t) (size - k)] = std::conj (v);
                }
                fft (small.data(), size, true);
                float* dst = &store[(size_t) f * (size_t) stride + (size_t) off[(size_t) m] + 1];       // +1: the guard sample before
                for (int i = 0; i < size; ++i) dst[i] = (float) (small[(size_t) i].real() * gain);
                dst[-1] = dst[size - 1];  dst[size] = dst[0];  dst[size + 1] = dst[1];
            }
            float top = 0.0f;                                             // band-limiting can overshoot (Gibbs): keep every mip inside +-0.95
            for (int i = 0; i < stride; ++i) top = std::max (top, std::abs (store[(size_t) f * (size_t) stride + (size_t) i]));
            if (top > 0.95f)
                for (int i = 0; i < stride; ++i) store[(size_t) f * (size_t) stride + (size_t) i] *= 0.95f / top;
        }
    }

    // the first sample of a frame's mip; one sample before it and two after it are valid to read
    const float* data (int frame, int mip) const    { return &store[(size_t) frame * (size_t) stride + (size_t) mipOffsets[(size_t) mip] + 1]; }
    bool empty() const                              { return numFrames == 0; }

    // The mip for a phase increment (cycles per sample): the one whose top harmonic stays below the Nyquist frequency.
    static int mipFor (float inc)
    {
        const float x = inc * 1024.0f;                      // floor (log2 x) from the exponent bits, no library call
        uint32_t bits;  std::memcpy (&bits, &x, 4);
        const int m = (int) ((bits >> 23) & 255u) - 127 + 1;
        return m < 0 ? 0 : m >= numMips ? numMips - 1 : m;
    }

    // The frame pair a position 0..1 falls between, found once for all of an oscillator's unison voices.
    struct Pick { int f0 = 0; float frac = 0.0f; bool blend = false; };
    Pick pick (float pos) const
    {
        const float fp = std::min (1.0f, std::max (0.0f, pos)) * (float) (numFrames - 1);
        Pick p;
        p.f0 = std::min (numFrames - 1, (int) fp);
        p.frac = fp - (float) p.f0;
        p.blend = p.frac >= 1.0e-4f && p.f0 + 1 < numFrames;
        return p;
    }

    // One sample at a phase, with the two frames blended at the four neighbouring samples and one cubic (Hermite) read of the result.
    float read (const Pick& pk, uint32_t ph, int mip) const
    {
        const MipSplit& sp = mipSplits[(size_t) mip];
        const uint32_t i = ph >> sp.shift;
        const float f = (float) (ph & sp.mask) * sp.inv;
        const float* a = data (pk.f0, mip) + i;
        float y0 = a[-1], y1 = a[0], y2 = a[1], y3 = a[2];
        if (pk.blend)
        {
            const float* b = a + stride;                                  // the same place in the next frame
            const float fr = pk.frac;
            y0 += (b[-1] - y0) * fr;  y1 += (b[0] - y1) * fr;  y2 += (b[1] - y2) * fr;  y3 += (b[2] - y3) * fr;
        }
        const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }
    float read (float pos, uint32_t ph, int mip) const   { return read (pick (pos), ph, mip); }

    // The same read in four SIMD lanes: the four neighbouring samples, blended between the two frames and weighted for the cubic.
    // Summing the lanes gives the sample; an oscillator keeps them in lanes and sums once for all of its unison voices.
    V4 taps (const Pick& pk, uint32_t ph, int mip) const
    {
        const MipSplit& sp = mipSplits[(size_t) mip];
        const float* a = data (pk.f0, mip) + (ph >> sp.shift) - 1;
        V4 y = V4::load (a);
        if (pk.blend) { const V4 b = V4::load (a + stride);  y = y + (b - y) * V4::splat (pk.frac); }
        const V4 f = V4::splat ((float) (ph & sp.mask) * sp.inv);
        const V4 w = ((V4::set (-0.5f, 1.5f, -1.5f, 0.5f) * f + V4::set (1.0f, -2.5f, 2.0f, -0.5f)) * f
                      + V4::set (-0.5f, 0.0f, 0.5f, 0.0f)) * f + V4::set (0.0f, 1.0f, 0.0f, 0.0f);         // Catmull-Rom weights
        return y * w;
    }

private:
    static std::vector<double> synth (const std::vector<std::complex<double>>& spec, int harmonics, int n)
    {
        std::vector<std::complex<double>> x ((size_t) n, std::complex<double> (0.0, 0.0));
        for (int k = 1; k <= harmonics; ++k)
        {
            x[(size_t) k] = spec[(size_t) k] / (double) n;
            x[(size_t) (n - k)] = std::conj (x[(size_t) k]);
        }
        fft (x.data(), n, true);
        std::vector<double> out ((size_t) n);
        for (int i = 0; i < n; ++i) out[(size_t) i] = x[(size_t) i].real();
        return out;
    }

    std::vector<float> store;
    int stride = 0;
};

} // namespace skweepy::wt
