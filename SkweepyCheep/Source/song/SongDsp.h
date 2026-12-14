// Songbird: the listening side. Everything here works on a mono stream that has been brought down to about 24 kHz (voices and
// horns have nothing above it that matters for pitch, and it quarters the work). One "frame" is looked at every 128 samples
// (about 5 ms): its pitch (YIN, computed through an FFT), how sure that pitch is, its level, its brightness and vowel, and the
// sixteen band energies the trigger matcher uses.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <vector>

namespace skweepy::song::dsp
{

constexpr float pi = 3.14159265358979f;

inline float midiFromHz (float hz)    { return 69.0f + 12.0f * std::log2 (std::max (hz, 1.0f) / 440.0f); }
inline float hzFromMidi (float note)  { return 440.0f * std::exp2 ((note - 69.0f) / 12.0f); }
inline float dbFromGain (float g)     { return 20.0f * std::log10 (std::max (g, 1.0e-6f)); }
inline float gainFromDb (float db)    { return std::pow (10.0f, db / 20.0f); }

// ---- a small in-place radix-2 FFT (complex) -----------------------------------------------------------------------------------
class Fft
{
public:
    void setSize (int n)
    {
        size = n;  bits = 0;
        while ((1 << bits) < n) ++bits;
        twiddle.resize ((size_t) n / 2);
        for (int i = 0; i < n / 2; ++i) twiddle[(size_t) i] = std::polar (1.0f, -2.0f * pi * (float) i / (float) n);
        rev.resize ((size_t) n);
        for (int i = 0; i < n; ++i)
        {
            int r = 0;
            for (int b = 0; b < bits; ++b) if (i & (1 << b)) r |= 1 << (bits - 1 - b);
            rev[(size_t) i] = r;
        }
    }
    int getSize() const   { return size; }

    void forward (std::vector<std::complex<float>>& d) const  { run (d, false); }
    void inverse (std::vector<std::complex<float>>& d) const
    {
        run (d, true);
        const float s = 1.0f / (float) size;
        for (auto& v : d) v *= s;
    }

private:
    void run (std::vector<std::complex<float>>& d, bool inv) const
    {
        for (int i = 0; i < size; ++i) if (i < rev[(size_t) i]) std::swap (d[(size_t) i], d[(size_t) rev[(size_t) i]]);
        for (int len = 2; len <= size; len <<= 1)
        {
            const int half = len / 2, step = size / len;
            for (int i = 0; i < size; i += len)
                for (int j = 0; j < half; ++j)
                {
                    auto w = twiddle[(size_t) (j * step)];
                    if (inv) w = std::conj (w);
                    const auto u = d[(size_t) (i + j)], v = d[(size_t) (i + j + half)] * w;
                    d[(size_t) (i + j)] = u + v;  d[(size_t) (i + j + half)] = u - v;
                }
        }
    }
    int size = 0, bits = 0;
    std::vector<std::complex<float>> twiddle;
    std::vector<int> rev;
};

// ---- a 2-pole low-pass (for the decimator and smoothing) ----------------------------------------------------------------------
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void lowpass (float fc, float q, float sr)
    {
        const float w = 2.0f * pi * std::min (fc, 0.45f * sr) / sr, c = std::cos (w), al = std::sin (w) / (2.0f * q), a0 = 1.0f + al;
        b0 = (1.0f - c) * 0.5f / a0;  b1 = (1.0f - c) / a0;  b2 = b0;  a1 = -2.0f * c / a0;  a2 = (1.0f - al) / a0;
    }
    void highpass (float fc, float q, float sr)
    {
        const float w = 2.0f * pi * std::min (fc, 0.45f * sr) / sr, c = std::cos (w), al = std::sin (w) / (2.0f * q), a0 = 1.0f + al;
        b0 = (1.0f + c) * 0.5f / a0;  b1 = -(1.0f + c) / a0;  b2 = b0;  a1 = -2.0f * c / a0;  a2 = (1.0f - al) / a0;
    }
    float run (float x)
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;  z2 = b2 * x - a2 * y;
        return y;
    }
    void reset()   { z1 = z2 = 0.0f; }
};

// ---- what one frame holds -----------------------------------------------------------------------------------------------------
constexpr int numBands = 16;
constexpr int numFeatures = numBands + 4;          // band shape, brightness, noisiness, zero crossings, decay

struct Frame
{
    float hz = 0.0f;              // 0 = no pitch found
    float note = 0.0f;            // the same as a MIDI note number with a fraction
    float clarity = 0.0f;         // 0..1: how periodic the frame is
    float levelDb = -120.0f;      // RMS of the newest 5 ms, before any gate
    float frameDb = -120.0f;      // RMS of the whole analysis window
    float centroidHz = 0.0f;      // where the power is (the trigger pads use it)
    float brightDb = -40.0f;      // energy above 1 kHz against 80 Hz-1 kHz, in dB (about -40 dark .. 0 bright): the brightness controller
    float vowel = 0.5f;           // 0 = "oo", 1 = "ee"
    float flatness = 0.0f;        // 0 = tone, 1 = noise
    float zcr = 0.0f;             // zero crossings per sample
    std::array<float, numBands> bands {};   // log energies
};

// ---- the analyser -------------------------------------------------------------------------------------------------------------
class Analyser
{
public:
    static constexpr int window = 512;       // YIN integration window (about 21 ms)
    static constexpr int hop = 128;
    static constexpr int fftSize = 2048;

    // inputRate: the host's rate. Returns the analysis rate.
    double prepare (double inputRate)
    {
        factor = std::max (1, (int) std::lround (inputRate / 24000.0));
        rate = inputRate / factor;
        for (auto& f : aa) f.lowpass ((float) (rate * 0.42), 0.707f, (float) inputRate);
        aa[1].lowpass ((float) (rate * 0.42), 1.3f, (float) inputRate);
        dc.highpass (40.0f, 0.707f, (float) rate);
        fft.setSize (fftSize);
        ring.assign ((size_t) ringSize, 0.0f);
        a.assign ((size_t) fftSize, {});  b.assign ((size_t) fftSize, {});  spec.assign ((size_t) fftSize, {});
        diff.assign (1026, 1.0f);                       // lags up to 1024: 23 Hz at 24 kHz
        hann.resize ((size_t) specSize);
        for (int i = 0; i < specSize; ++i) hann[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * pi * (float) i / (float) (specSize - 1));
        setRange (40.0f, 1600.0f);
        reset();
        // the band edges (log spaced, 80 Hz .. 0.45 x the analysis rate)
        const float lo = 80.0f, hi = (float) rate * 0.45f;
        for (int k = 0; k <= numBands; ++k)
        {
            const float hz = lo * std::pow (hi / lo, (float) k / numBands);
            bandEdge[(size_t) k] = std::max (1, (int) std::lround (hz / (float) rate * specSize));
        }
        return rate;
    }

    void reset()
    {
        std::fill (ring.begin(), ring.end(), 0.0f);
        write = 0;  phase = 0;  sinceHop = 0;  sub = 0;
        for (auto& f : aa) f.reset();
        dc.reset();
        last = Frame();
    }

    void setRange (float lowHz, float highHz)
    {
        minLag = std::max (2, (int) std::floor (rate / std::max (highHz, 60.0f)));
        maxLag = std::min ((int) diff.size() - 2, (int) std::ceil (rate / std::max (lowHz, 30.0f)));
        maxLag = std::min (maxLag, fftSize - window - 2);
        minLag = std::min (minLag, maxLag - 2);
    }
    void setThreshold (float t)   { yinThreshold = t; }

    double analysisRate() const   { return rate; }
    int decimation() const        { return factor; }
    // how far behind the input a frame's pitch is (in input samples): the newest window's middle, plus up to one hop
    int latencySamples() const    { return factor * (window / 2 + hop); }

    // feeds input samples; returns true each time a new frame is ready (one call per input sample)
    bool push (float x)
    {
        for (auto& f : aa) x = f.run (x);
        if (++sub < factor) return false;
        sub = 0;
        const float y = dc.run (x);
        ring[(size_t) write] = y;
        write = (write + 1) & (ringSize - 1);
        if (++sinceHop < hop) return false;
        sinceHop = 0;
        analyse();
        return true;
    }
    const Frame& frame() const   { return last; }

    // copies the newest n analysis-rate samples (oldest first)
    void latest (float* out, int n) const
    {
        for (int i = 0; i < n; ++i) out[i] = ring[(size_t) ((write - n + i + ringSize) & (ringSize - 1))];
    }

    // the feature vector of the newest n samples (for the trigger matcher); n <= specSize
    std::array<float, numFeatures> features (int n)
    {
        n = std::clamp (n, 64, specSize);
        std::vector<float> x ((size_t) n);
        latest (x.data(), n);
        Frame f;
        spectrum (x.data(), n, f);
        std::array<float, numFeatures> v {};
        float mean = 0.0f;
        for (int k = 0; k < numBands; ++k) mean += f.bands[(size_t) k];
        mean /= numBands;
        for (int k = 0; k < numBands; ++k) v[(size_t) k] = std::clamp ((f.bands[(size_t) k] - mean) / 20.0f, -2.0f, 2.0f);   // shape, not loudness
        v[numBands]     = 2.0f * std::log2 (std::max (f.centroidHz, 50.0f) / 1000.0f) / 4.0f;
        v[numBands + 1] = 2.0f * f.flatness;
        v[numBands + 2] = 2.0f * std::min (1.0f, f.zcr * 4.0f);
        // decay: the first half against the second half
        float e1 = 1.0e-9f, e2 = 1.0e-9f;
        for (int i = 0; i < n / 2; ++i) e1 += x[(size_t) i] * x[(size_t) i];
        for (int i = n / 2; i < n; ++i) e2 += x[(size_t) i] * x[(size_t) i];
        v[numBands + 3] = std::clamp (0.1f * 10.0f * std::log10 (e2 / e1), -2.0f, 2.0f);
        return v;
    }

private:
    static constexpr int ringSize = 4096;
    static constexpr int specSize = 1024;

    void analyse()
    {
        Frame f;
        const int need = window + maxLag;
        std::vector<float>& x = scratch;
        x.resize ((size_t) need);
        latest (x.data(), need);

        // level: the newest hop, and the whole window
        double e = 0.0, ew = 0.0;
        for (int i = need - hop; i < need; ++i) e += (double) x[(size_t) i] * x[(size_t) i];
        for (int i = need - window; i < need; ++i) ew += (double) x[(size_t) i] * x[(size_t) i];
        f.levelDb = dbFromGain ((float) std::sqrt (e / hop));
        f.frameDb = dbFromGain ((float) std::sqrt (ew / window));

        // YIN reads its integration window from the start of the buffer: handing it the buffer backwards makes that window the
        // newest 21 ms (the lags reach back into older sound), so a note is recognised as soon as it is there
        if (f.frameDb > -75.0f) { reversed.assign (x.rbegin(), x.rend());  yin (reversed.data(), need, f); }
        const int n = std::min (specSize, need);
        spectrum (x.data() + need - n, n, f);
        last = f;
    }

    // YIN through an FFT: d(t) = E(0) + E(t) - 2 r(t)
    void yin (const float* x, int need, Frame& f)
    {
        for (int i = 0; i < fftSize; ++i)
        {
            a[(size_t) i] = { i < window ? x[i] : 0.0f, 0.0f };
            b[(size_t) i] = { i < need ? x[i] : 0.0f, 0.0f };
        }
        fft.forward (a);  fft.forward (b);
        for (int i = 0; i < fftSize; ++i) spec[(size_t) i] = std::conj (a[(size_t) i]) * b[(size_t) i];
        fft.inverse (spec);

        // running energies of the shifted windows
        double e0 = 0.0;
        for (int i = 0; i < window; ++i) e0 += (double) x[i] * x[i];
        double et = e0;
        double cum = 0.0;
        float best = 1.0e9f;  int bestLag = -1;
        std::fill (diff.begin(), diff.end(), 1.0f);
        for (int t = 1; t <= maxLag; ++t)
        {
            et += (double) x[t + window - 1] * x[t + window - 1] - (double) x[t - 1] * x[t - 1];
            const double d = std::max (0.0, e0 + et - 2.0 * spec[(size_t) t].real());
            cum += d;
            diff[(size_t) t] = cum > 0.0 ? (float) (d * t / cum) : 1.0f;
        }
        // the first dip under the threshold (then follow it to its bottom). When none is that deep (a breathy or noisy sound),
        // the deepest dip, unless an earlier one is nearly as deep: dips at two, three or more times the period come out about as
        // deep as the period's own, and the shortest of them is the note.
        for (int t = minLag; t <= maxLag; ++t)
        {
            if (diff[(size_t) t] < yinThreshold)
            {
                while (t + 1 <= maxLag && diff[(size_t) (t + 1)] < diff[(size_t) t]) ++t;
                bestLag = t;  best = diff[(size_t) t];
                break;
            }
            if (diff[(size_t) t] < best) { best = diff[(size_t) t];  bestLag = t; }
        }
        if (bestLag < 0) return;
        // A dip at two, three or more times the period can come out deeper than the period's own (a high note with a weak
        // fundamental, a breathy one): then the note is the shortest dip that is nearly as deep and sits at a whole fraction of it.
        // Without this a held high note now and then dropped to an octave, a twelfth or two octaves under itself for a frame.
        for (int t = minLag + 1; t <= bestLag / 2 + 1 && t < maxLag; ++t)
        {
            const float v = diff[(size_t) t];
            if (! (v < diff[(size_t) (t - 1)] && v <= diff[(size_t) (t + 1)])) continue;
            const float ratio = (float) bestLag / (float) t, k = std::round (ratio);
            const bool whole = k >= 2.0f && std::abs (ratio - k) < 0.04f * k;
            if ((whole && v < best + 0.1f && v < 0.35f) || (best >= yinThreshold && v < best + 0.1f))
            {
                bestLag = t;  best = v;
                break;
            }
        }
        if (best >= yinThreshold)
            for (int t = minLag + 1; t < bestLag; ++t)
                if (diff[(size_t) t] < diff[(size_t) (t - 1)] && diff[(size_t) t] <= diff[(size_t) (t + 1)] && diff[(size_t) t] < best + 0.1f)
                {
                    bestLag = t;  best = diff[(size_t) t];
                    break;
                }
        // a parabola through the dip and its neighbours
        float lag = (float) bestLag;
        if (bestLag > 1 && bestLag < maxLag)
        {
            const float l = diff[(size_t) (bestLag - 1)], c = diff[(size_t) bestLag], r = diff[(size_t) (bestLag + 1)];
            const float den = l - 2.0f * c + r;
            if (std::abs (den) > 1.0e-9f) lag += std::clamp (0.5f * (l - r) / den, -0.5f, 0.5f);
        }
        f.clarity = std::clamp (1.0f - best, 0.0f, 1.0f);
        f.hz = (float) rate / lag;
        f.note = midiFromHz (f.hz);
    }

    void spectrum (const float* x, int n, Frame& f)
    {
        // windowed, zero padded to specSize
        std::vector<std::complex<float>>& s = specBuf;
        s.assign ((size_t) fftSize, {});
        int crossings = 0;
        for (int i = 0; i < n; ++i)
        {
            const float w = hann[(size_t) (i * (specSize - 1) / std::max (1, n - 1))];
            s[(size_t) i] = { x[i] * w, 0.0f };
            if (i > 0 && (x[i] >= 0.0f) != (x[i - 1] >= 0.0f)) ++crossings;
        }
        f.zcr = (float) crossings / (float) std::max (1, n);
        fft.forward (s);
        const int bins = specSize / 2;
        double sum = 0.0, wsum = 0.0, logSum = 0.0, low = 1.0e-12, high = 1.0e-12, asum = 0.0, awsum = 0.0;
        int counted = 0;
        const double binHz = rate / fftSize;
        // fftSize bins over the zero-padded window: use every other bin to match specSize resolution
        for (int k = 1; k < bins; ++k)
        {
            const double p = std::norm (s[(size_t) (2 * k)]) + 1.0e-12;
            const double hz = 2.0 * k * binHz;
            sum += p;  wsum += p * hz;  logSum += std::log (p);  ++counted;
            if (hz >= 80.0 && hz < 1000.0) asum += p;
            if (hz >= 1000.0 && hz < 6000.0) awsum += p;
            if (hz >= 250.0 && hz < 900.0) low += p;
            if (hz >= 1500.0 && hz < 3200.0) high += p;
        }
        f.centroidHz = sum > 0.0 ? (float) (wsum / sum) : 0.0f;
        // brightness: the share of the voice's energy above 1 kHz, as a tilt in dB (about -40 dark .. 0 bright)
        f.brightDb = 10.0f * (float) std::log10 ((awsum + 1.0e-12) / (asum + 1.0e-12));
        f.flatness = counted > 0 ? (float) std::clamp (std::exp (logSum / counted) / (sum / counted), 0.0, 1.0) : 0.0f;
        const float vdb = 10.0f * (float) std::log10 (high / low);
        f.vowel = std::clamp ((vdb + 30.0f) / 36.0f, 0.0f, 1.0f);
        for (int k = 0; k < numBands; ++k)
        {
            double p = 1.0e-12;
            for (int j = bandEdge[(size_t) k]; j < std::max (bandEdge[(size_t) k] + 1, bandEdge[(size_t) (k + 1)]) && j < bins; ++j) p += std::norm (s[(size_t) (2 * j)]);
            f.bands[(size_t) k] = 10.0f * (float) std::log10 (p);
        }
    }

    double rate = 24000.0;
    int factor = 2, sub = 0;
    std::array<Biquad, 2> aa;
    Biquad dc;
    Fft fft;
    std::vector<float> ring, diff, hann, scratch, reversed;
    std::vector<std::complex<float>> a, b, spec, specBuf;
    std::array<int, numBands + 1> bandEdge {};
    int write = 0, phase = 0, sinceHop = 0, minLag = 15, maxLag = 600;
    float yinThreshold = 0.15f;
    Frame last;
};

} // namespace skweepy::song::dsp
