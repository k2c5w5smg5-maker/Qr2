// A small radix-2 FFT (used to build the band-limited wavetables).
#pragma once

#include <cmath>
#include <complex>
#include <utility>

namespace skweepy::wt
{

// In place, n a power of two. The inverse is not normalised (divide by n yourself).
inline void fft (std::complex<double>* a, int n, bool inverse)
{
    for (int i = 1, j = 0; i < n; ++i)
    {
        int bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap (a[i], a[j]);
    }
    for (int len = 2; len <= n; len <<= 1)
    {
        const double ang = 6.283185307179586 / len * (inverse ? 1.0 : -1.0);
        const std::complex<double> wl (std::cos (ang), std::sin (ang));
        for (int i = 0; i < n; i += len)
        {
            std::complex<double> w (1.0, 0.0);
            for (int j = 0; j < len / 2; ++j)
            {
                const auto u = a[i + j], v = a[i + j + len / 2] * w;
                a[i + j] = u + v;
                a[i + j + len / 2] = u - v;
                w *= wl;
            }
        }
    }
}

} // namespace skweepy::wt
