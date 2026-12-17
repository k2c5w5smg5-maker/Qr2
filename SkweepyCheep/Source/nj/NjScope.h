// Nightjar: what the editor's scope and spectrum show. The audio thread pushes the output (mid: left plus right, halved) into a
// ring of atomics; the editor copies the newest samples out whenever it likes. No locks and no waiting on either side: a copy
// taken while a block is being written may straddle two blocks, which a picture does not mind.
// The spectrum is a plain radix-2 FFT with a Hann window, run on the editor's side.
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <complex>
#include <cstdint>
#include <vector>

namespace skweepy::nj
{

class OutputTap
{
public:
    static constexpr int size = 8192;                                 // a power of two
    void push (const float* L, const float* R, int n)                 // the audio thread
    {
        uint32_t w = written.load (std::memory_order_relaxed);
        for (int i = 0; i < n; ++i, ++w) ring[(size_t) (w & (size - 1))].store (0.5f * (L[i] + R[i]), std::memory_order_relaxed);
        written.store (w, std::memory_order_release);
    }
    // the newest n samples, oldest first; returns how many there really were (the rest are zeros)
    int latest (float* dest, int n) const
    {
        n = std::min (n, size);
        const uint32_t w = written.load (std::memory_order_acquire);
        const int have = (int) std::min<uint32_t> (w, (uint32_t) n);
        for (int i = 0; i < n; ++i)
            dest[i] = i < n - have ? 0.0f : ring[(size_t) ((w - (uint32_t) (n - i)) & (size - 1))].load (std::memory_order_relaxed);
        return have;
    }
    uint32_t count() const                                            { return written.load (std::memory_order_acquire); }
    void clear()                                                      { for (auto& x : ring) x.store (0.0f, std::memory_order_relaxed);  written.store (0, std::memory_order_release); }

private:
    std::array<std::atomic<float>, size> ring {};
    std::atomic<uint32_t> written { 0 };
};

// the magnitude spectrum of n samples (n a power of two) in dB full scale, n / 2 bins: bin k is k * sampleRate / n Hz
inline void spectrumDb (const float* in, int n, std::vector<float>& outDb)
{
    std::vector<std::complex<float>> x ((size_t) n);
    float wsum = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        const float w = 0.5f - 0.5f * std::cos (6.28318530717959f * (float) i / (float) n);
        x[(size_t) i] = { in[i] * w, 0.0f };  wsum += w;
    }
    for (int i = 1, j = 0; i < n; ++i)                                // bit reversal
    {
        int bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap (x[(size_t) i], x[(size_t) j]);
    }
    for (int len = 2; len <= n; len <<= 1)
    {
        const float a = -6.28318530717959f / (float) len;
        const std::complex<float> wl (std::cos (a), std::sin (a));
        for (int i = 0; i < n; i += len)
        {
            std::complex<float> w (1.0f, 0.0f);
            for (int k = 0; k < len / 2; ++k)
            {
                const auto u = x[(size_t) (i + k)], v = x[(size_t) (i + k + len / 2)] * w;
                x[(size_t) (i + k)] = u + v;  x[(size_t) (i + k + len / 2)] = u - v;
                w *= wl;
            }
        }
    }
    outDb.resize ((size_t) (n / 2));
    const float norm = 2.0f / std::max (1.0e-9f, wsum);                // a full-scale sine reads 0 dB
    for (int k = 0; k < n / 2; ++k) outDb[(size_t) k] = 20.0f * std::log10 (std::max (1.0e-7f, std::abs (x[(size_t) k]) * norm));
}

} // namespace skweepy::nj
