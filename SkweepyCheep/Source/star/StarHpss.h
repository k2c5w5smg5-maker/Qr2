// Magpipes: splits a recording into its tone (what holds still in pitch: the harmonics of a note) and its hits (what is short
// and broad: clicks, plucks, the noise of an attack). "From Audio" uses it for its "Use: Whole / Tone / Hits" choice.
//
// How it works (median-filter harmonic / percussive separation)
// 1. A short-time spectrum: windows of about 46 ms (2048 samples at 44.1 or 48 kHz), a new one every quarter window.
// 2. For each point of it, two medians of the magnitudes: along time, over about 0.18 s at that frequency (a tone is a
//    steady line along time, so it survives this), and along frequency, over about 400 Hz in that window (a hit is a line
//    across frequency, so it survives that).
// 3. Each point goes to the tone by the share tone^2 / (tone^2 + hits^2) and to the hits by the rest. The two shares add up
//    to one, so tone + hits gives the recording back.
// 4. Back to sound by overlap-add. Both channels use the same shares (taken from both together), so the stereo image stays.
//
// Any thread but the audio thread: it allocates (a few MB for 4 s of stereo) and takes about 0.1 s per second of sound.
#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <complex>
#include <vector>

#include "../wt/Fft.h"

namespace skweepy::star::hpss
{

inline constexpr int timeSpan = 17;                 // windows in the median along time (odd)
inline constexpr int freqSpan = 17;                 // bins in the median along frequency (odd)

// the window length for a sample rate: about 46 ms, a power of two
inline int windowFor (double rate)
{
    int n = 512;
    while (n < 8192 && (double) n < rate * 0.046) n <<= 1;
    return n;
}

// Splits `channels` channels of n samples (in) into tone and hits (each `channels` arrays of n samples, written whole).
// False when cancelled (the outputs are then incomplete).
inline bool split (const float* const* in, int channels, int n, double rate, float* const* tone, float* const* hits,
                   const std::atomic<bool>* cancel = nullptr)
{
    if (channels <= 0 || n <= 0) return true;
    const auto cancelled = [cancel] { return cancel != nullptr && cancel->load (std::memory_order_relaxed); };
    const int N = windowFor (rate), hop = N / 4, bins = N / 2 + 1;
    const int L = n + 2 * N;                                         // N zeros either side: every sample is in four whole windows
    const int F = (L - N) / hop + 1;
    std::vector<double> win ((size_t) N);
    for (int i = 0; i < N; ++i) win[(size_t) i] = 0.5 - 0.5 * std::cos (6.283185307179586 * i / N);

    // the spectra, per channel
    std::vector<std::vector<std::complex<float>>> X ((size_t) channels, std::vector<std::complex<float>> ((size_t) F * (size_t) bins));
    std::vector<std::complex<double>> buf ((size_t) N);
    for (int c = 0; c < channels; ++c)
    {
        if (cancelled()) return false;
        for (int f = 0; f < F; ++f)
        {
            const int s = f * hop - N;                               // where the window starts in the recording
            for (int i = 0; i < N; ++i)
            {
                const int at = s + i;
                buf[(size_t) i] = at >= 0 && at < n ? (double) in[c][at] * win[(size_t) i] : 0.0;
            }
            wt::fft (buf.data(), N, false);
            for (int k = 0; k < bins; ++k) X[(size_t) c][(size_t) f * (size_t) bins + (size_t) k] = std::complex<float> (buf[(size_t) k]);
        }
    }
    std::vector<float> mag ((size_t) F * (size_t) bins, 0.0f);
    for (int c = 0; c < channels; ++c)
        for (size_t i = 0; i < mag.size(); ++i) mag[i] += std::abs (X[(size_t) c][i]);

    // the two medians, and from them the tone's share at each point
    std::vector<float> share (mag.size(), 0.5f), tmp ((size_t) std::max (timeSpan, freqSpan));
    const auto median = [&tmp] (int count)
    {
        auto mid = tmp.begin() + count / 2;
        std::nth_element (tmp.begin(), mid, tmp.begin() + count);
        return *mid;
    };
    std::vector<float> along ((size_t) F * (size_t) bins);           // the median along time
    for (int k = 0; k < bins; ++k)
    {
        if (cancelled()) return false;
        for (int f = 0; f < F; ++f)
        {
            int count = 0;
            for (int j = std::max (0, f - timeSpan / 2); j <= std::min (F - 1, f + timeSpan / 2); ++j) tmp[(size_t) count++] = mag[(size_t) j * (size_t) bins + (size_t) k];
            along[(size_t) f * (size_t) bins + (size_t) k] = median (count);
        }
    }
    for (int f = 0; f < F; ++f)
    {
        if (cancelled()) return false;
        for (int k = 0; k < bins; ++k)
        {
            int count = 0;
            for (int j = std::max (0, k - freqSpan / 2); j <= std::min (bins - 1, k + freqSpan / 2); ++j) tmp[(size_t) count++] = mag[(size_t) f * (size_t) bins + (size_t) j];
            const double across = median (count), t = along[(size_t) f * (size_t) bins + (size_t) k];
            const double sum = t * t + across * across;
            share[(size_t) f * (size_t) bins + (size_t) k] = sum > 1.0e-30 ? (float) (t * t / sum) : 0.5f;
        }
    }

    // back to sound: each part by overlap-add, divided by the summed squared windows
    std::vector<double> norm ((size_t) n, 0.0), outT ((size_t) n), outH ((size_t) n);
    for (int f = 0; f < F; ++f)
        for (int i = 0; i < N; ++i)
            if (const int at = f * hop - N + i; at >= 0 && at < n) norm[(size_t) at] += win[(size_t) i] * win[(size_t) i];
    std::vector<std::complex<double>> bufH ((size_t) N);
    for (int c = 0; c < channels; ++c)
    {
        if (cancelled()) return false;
        std::fill (outT.begin(), outT.end(), 0.0);
        std::fill (outH.begin(), outH.end(), 0.0);
        for (int f = 0; f < F; ++f)
        {
            for (int k = 0; k < bins; ++k)
            {
                const auto x = std::complex<double> (X[(size_t) c][(size_t) f * (size_t) bins + (size_t) k]);
                const double m = share[(size_t) f * (size_t) bins + (size_t) k];
                buf[(size_t) k] = x * m;
                bufH[(size_t) k] = x * (1.0 - m);
                if (k > 0 && k < N / 2) { buf[(size_t) (N - k)] = std::conj (buf[(size_t) k]);  bufH[(size_t) (N - k)] = std::conj (bufH[(size_t) k]); }
            }
            wt::fft (buf.data(), N, true);
            wt::fft (bufH.data(), N, true);
            for (int i = 0; i < N; ++i)
                if (const int at = f * hop - N + i; at >= 0 && at < n)
                {
                    outT[(size_t) at] += buf[(size_t) i].real() / N * win[(size_t) i];
                    outH[(size_t) at] += bufH[(size_t) i].real() / N * win[(size_t) i];
                }
        }
        for (int i = 0; i < n; ++i)
        {
            const double g = norm[(size_t) i] > 1.0e-9 ? 1.0 / norm[(size_t) i] : 0.0;
            tone[c][i] = (float) (outT[(size_t) i] * g);
            hits[c][i] = (float) (outH[(size_t) i] * g);
        }
    }
    return true;
}

} // namespace skweepy::star::hpss
