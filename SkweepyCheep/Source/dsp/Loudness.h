// Loudness, the way streaming services and broadcasters measure it (ITU-R BS.1770-4 / EBU R128), and the
// stage at the end of every Skweepy plug-in that lets the player set it:
//
//   LoudnessMeter   K-weighted loudness: momentary (400 ms), short-term (3 s) and integrated (gated, the whole take) in LUFS
//   TruePeak        the peak between samples, found by 4x oversampling (dBTP)
//   PeakLimiter     a look-ahead limiter that keeps the true peak under a ceiling
//   LoudnessStage   input meter -> automatic level towards a target -> trim -> true-peak limiter -> output meter
//
// Plain C++ (no JUCE), so the tests can run it on their own.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace skweepy::loud
{

constexpr float silentLufs = -120.0f;          // what a reading shows before there is anything to read

inline double toLufs (double meanSquare)       { return meanSquare > 1e-12 ? -0.691 + 10.0 * std::log10 (meanSquare) : (double) silentLufs; }
inline double fromLufs (double lufs)           { return std::pow (10.0, (lufs + 0.691) / 10.0); }
inline float dbToGain (float db)               { return std::pow (10.0f, db / 20.0f); }
inline float gainToDb (float g)                { return g > 1e-9f ? 20.0f * std::log10 (g) : -180.0f; }

// ---- K-weighting: a high shelf (+4 dB above ~1.7 kHz, the head) then a high-pass at ~38 Hz -------------------------------------
// Coefficients worked out for any sample rate from the analogue prototypes (as libebur128 does), so 44.1, 48, 88.2, 96 kHz and
// the rest all match the 48 kHz table in the standard.
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    double run (double x)  { const double y = b0 * x + z1;  z1 = b1 * x - a1 * y + z2;  z2 = b2 * x - a2 * y;  return y; }
    void reset()           { z1 = z2 = 0.0; }
};

struct KWeighting
{
    Biquad shelf, highpass;

    void prepare (double sr)
    {
        const double pi = 3.14159265358979323846;
        {
            const double f0 = 1681.974450955533, g = 3.999843853973347, q = 0.7071752369554196;
            const double k = std::tan (pi * f0 / sr), vh = std::pow (10.0, g / 20.0), vb = std::pow (vh, 0.4996667741545416);
            const double a0 = 1.0 + k / q + k * k;
            shelf.b0 = (vh + vb * k / q + k * k) / a0;  shelf.b1 = 2.0 * (k * k - vh) / a0;  shelf.b2 = (vh - vb * k / q + k * k) / a0;
            shelf.a1 = 2.0 * (k * k - 1.0) / a0;          shelf.a2 = (1.0 - k / q + k * k) / a0;
        }
        {
            const double f0 = 38.13547087602444, q = 0.5003270373238773;
            const double k = std::tan (pi * f0 / sr), a0 = 1.0 + k / q + k * k;
            highpass.b0 = 1.0;  highpass.b1 = -2.0;  highpass.b2 = 1.0;
            highpass.a1 = 2.0 * (k * k - 1.0) / a0;  highpass.a2 = (1.0 - k / q + k * k) / a0;
        }
        reset();
    }
    void reset()             { shelf.reset();  highpass.reset(); }
    double run (double x)    { return highpass.run (shelf.run (x)); }
};

// ---- the meter --------------------------------------------------------------------------------------------------------------------
// Sums K-weighted power into 100 ms steps. Momentary = the last 4 steps, short-term = the last 30. Integrated keeps a histogram
// of every momentary block (0.1 LU bins from -70 to +10 LUFS) and gates it as the standard says: blocks under -70 LUFS are dropped,
// then blocks more than 10 LU under the average of the rest. The histogram never grows, so the meter can run for hours.
class LoudnessMeter
{
public:
    void prepare (double sampleRate, int channels)
    {
        sr = sampleRate;
        k.assign ((size_t) std::max (1, std::min (channels, 2)), KWeighting {});
        for (auto& f : k) f.prepare (sr);
        stepLen = std::max (1, (int) std::lround (sr * 0.1));
        reset();
    }

    void reset()
    {
        for (auto& f : k) f.reset();
        steps.fill (0.0);
        stepCount = 0;  inStep = 0;  acc = 0.0;
        resetIntegrated();
        momentary = shortTerm = silentLufs;
    }
    void resetIntegrated()   { binCount.fill (0);  binEnergy.fill (0.0);  integrated = silentLufs; }

    // ch: one pointer per channel (1 or 2 used; a mono signal counts once, as BS.1770 asks)
    void process (const float* const* ch, int numChannels, int n)
    {
        const int c = std::min ((int) k.size(), numChannels);
        for (int i = 0; i < n; ++i)
        {
            double p = 0.0;
            for (int j = 0; j < c; ++j) { const double y = k[(size_t) j].run ((double) ch[j][i]);  p += y * y; }
            acc += p;
            if (++inStep >= stepLen) endStep();
        }
    }

    float getMomentary() const   { return momentary; }
    float getShortTerm() const   { return shortTerm; }
    float getIntegrated() const  { return integrated; }

private:
    static constexpr int numSteps = 30, numBins = 800;
    static constexpr double binLo = -70.0, binWidth = 0.1;

    void endStep()
    {
        steps[(size_t) (stepCount % numSteps)] = acc / (double) stepLen;
        ++stepCount;  acc = 0.0;  inStep = 0;
        auto meanOf = [this] (int count) {
            const int m = (int) std::min<long long> (count, stepCount);
            double s = 0.0;
            for (int j = 0; j < m; ++j) s += steps[(size_t) ((stepCount - 1 - j) % numSteps)];
            return s / (double) count;           // a part-filled window reads as if the rest were silence
        };
        const double m400 = meanOf (4);
        momentary = (float) toLufs (m400);
        shortTerm = (float) toLufs (meanOf (30));
        if (stepCount >= 4 && momentary > binLo)
        {
            const int b = std::clamp ((int) ((momentary - binLo) / binWidth), 0, numBins - 1);
            ++binCount[(size_t) b];  binEnergy[(size_t) b] += m400;
            integrated = (float) gated();
        }
    }

    double gated() const
    {
        double e = 0.0;  long long n = 0;
        for (int b = 0; b < numBins; ++b) { e += binEnergy[(size_t) b];  n += binCount[(size_t) b]; }
        if (n == 0) return silentLufs;
        const double gate = toLufs (e / (double) n) - 10.0;
        e = 0.0;  n = 0;
        for (int b = std::max (0, (int) std::floor ((gate - binLo) / binWidth)); b < numBins; ++b)
        {
            const double lower = binLo + b * binWidth;
            if (lower + binWidth <= gate) continue;
            e += binEnergy[(size_t) b];  n += binCount[(size_t) b];
        }
        return n > 0 ? toLufs (e / (double) n) : (double) silentLufs;
    }

    double sr = 48000.0;
    std::vector<KWeighting> k;
    std::array<double, numSteps> steps {};
    long long stepCount = 0;
    int stepLen = 4800, inStep = 0;
    double acc = 0.0;
    std::array<long long, numBins> binCount {};
    std::array<double, numBins> binEnergy {};
    float momentary = silentLufs, shortTerm = silentLufs, integrated = silentLufs;
};

// ---- true peak: 4x oversampling by a windowed-sinc interpolator (16 taps a phase) ---------------------------------------------------
class TruePeak
{
public:
    TruePeak()
    {
        const double pi = 3.14159265358979323846;
        for (int ph = 0; ph < 4; ++ph)
            for (int t = 0; t < taps; ++t)
            {
                // the interpolated point sits ph/4 of a sample after history[centre]
                const double x = (double) (t - (taps / 2 - 1)) - (double) ph / 4.0;
                const double sinc = std::abs (x) < 1e-12 ? 1.0 : std::sin (pi * x) / (pi * x);
                const double w = 0.5 + 0.5 * std::cos (pi * x / (taps / 2 + 0.5));            // Hann across the span
                coef[(size_t) ph][(size_t) t] = sinc * w;
            }
    }
    void reset()    { hist.fill (0.0f);  pos = 0; }

    // feed one sample; returns the largest absolute value among the true samples and the points between them,
    // for the sample taps/2 - 1 steps back (the interpolator's own delay)
    float push (float x)
    {
        hist[(size_t) pos] = x;  hist[(size_t) (pos + taps)] = x;
        pos = (pos + 1) % taps;
        float m = 0.0f;
        for (int ph = 0; ph < 4; ++ph)
        {
            double s = 0.0;
            for (int t = 0; t < taps; ++t) s += coef[(size_t) ph][(size_t) t] * hist[(size_t) (pos + taps - 1 - t)];
            m = std::max (m, (float) std::abs (s));
        }
        return m;
    }
    static constexpr int taps = 16;
    static constexpr int delay = taps / 2 - 1;

private:
    std::array<std::array<double, taps>, 4> coef {};
    std::array<float, taps * 2> hist {};
    int pos = 0;
};

// ---- the limiter: look ahead ~1.5 ms, take the smallest gain any coming peak needs, smooth it, then let go slowly -----------------
// The smoothing is a moving average over the look-ahead of a moving minimum over the same span, so the gain is already down
// by the time a peak arrives and never steps.
class PeakLimiter
{
public:
    void prepare (double sampleRate, int channels)
    {
        sr = sampleRate;
        look = std::max (8, (int) std::lround (sr * 0.0015));
        numCh = std::max (1, std::min (channels, 2));
        delayLine.assign ((size_t) numCh, std::vector<float> ((size_t) latency(), 0.0f));
        tp.assign ((size_t) numCh, TruePeak {});
        need.assign ((size_t) look, 1.0f);
        held.assign ((size_t) look, 1.0f);
        releaseCoef = (float) std::exp (-1.0 / (0.08 * sr));
        reset();
    }
    void reset()
    {
        for (auto& d : delayLine) std::fill (d.begin(), d.end(), 0.0f);
        for (auto& t : tp) t.reset();
        std::fill (need.begin(), need.end(), 1.0f);
        std::fill (held.begin(), held.end(), 1.0f);
        heldSum = (double) look;  env = 1.0f;  w = 0;  minPos = 0;  wr = 0;
        reduction = 0.0f;  reductionMax = 0.0f;
    }
    // the gain worked out now belongs to the sample look - 1 steps back in the minimum, and the peak finder is delay steps behind
    int latency() const    { return look - 1 + TruePeak::delay; }

    // ceiling: linear (e.g. 0.891 for -1 dBTP). Processes in place.
    void process (float* const* ch, int numChannels, int n, float ceiling)
    {
        const int c = std::min (numCh, numChannels);
        const int dl = (int) delayLine[0].size();
        float most = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            float peak = 0.0f;
            for (int j = 0; j < c; ++j) peak = std::max (peak, tp[(size_t) j].push (ch[j][i]));
            const float r = peak > ceiling ? ceiling / peak * 0.995f : 1.0f;
            need[(size_t) (minPos % look)] = r;  ++minPos;
            float m = 1.0f;
            for (float v : need) m = std::min (m, v);                       // the smallest gain needed over the look-ahead
            heldSum += (double) m - (double) held[(size_t) (w % look)];
            held[(size_t) (w % look)] = m;  ++w;
            const float g = (float) (heldSum / (double) look);
            env = g < env ? g : g + (env - g) * releaseCoef;
            if (env > g) env = g;                                            // the release can never sit above what is needed
            for (int j = 0; j < c; ++j)
            {
                auto& d = delayLine[(size_t) j];
                const int at = (int) (wr % (long long) dl);
                const float out = d[(size_t) at];
                d[(size_t) at] = ch[j][i];
                ch[j][i] = out * env;
            }
            ++wr;
            most = std::max (most, 1.0f - env);
        }
        reduction = most;  reductionMax = std::max (reductionMax, most);
    }
    float getReductionDb() const     { return gainToDb (1.0f - reduction); }       // in the last block
    float getMaxReductionDb() const  { return gainToDb (1.0f - reductionMax); }    // the most since the readings were reset
    void resetMax()                  { reductionMax = 0.0f; }

private:
    double sr = 48000.0;
    int look = 72, numCh = 2;
    std::vector<std::vector<float>> delayLine;
    std::vector<TruePeak> tp;
    std::vector<float> need, held;
    double heldSum = 72.0;
    float env = 1.0f, releaseCoef = 0.999f, reduction = 0.0f, reductionMax = 0.0f;
    long long w = 0, minPos = 0, wr = 0;
};

// ---- the whole stage --------------------------------------------------------------------------------------------------------------
struct LoudnessSettings
{
    bool  autoLevel = false;     // turn the sound up or down, slowly, until it sits at the target
    float target = -14.0f;       // LUFS
    int   speed = 1;             // 0 slow (follows the integrated reading), 1 medium (short-term), 2 fast (momentary)
    float maxBoost = 12.0f;      // dB the automatic level may add at most (it may take away up to 36)
    float trim = 0.0f;           // dB, after the automatic level
    bool  limit = false;         // keep the true peak under the ceiling
    float ceiling = -1.0f;       // dBTP
};

class LoudnessStage
{
public:
    void prepare (double sampleRate, int channels, int maxBlock)
    {
        sr = sampleRate;
        numCh = std::max (1, std::min (channels, 2));
        inMeter.prepare (sr, numCh);
        outMeter.prepare (sr, numCh);
        limiter.prepare (sr, numCh);
        outPeak.assign ((size_t) numCh, TruePeak {});
        (void) maxBlock;
        reset();
    }
    void reset()
    {
        inMeter.reset();  outMeter.reset();  limiter.reset();
        for (auto& t : outPeak) t.reset();
        autoDb = 0.0f;  gainNow = 1.0f;  tpMax = 0.0f;  tpNow = 0.0f;
    }
    void resetReadings()   { outMeter.resetIntegrated();  inMeter.resetIntegrated();  tpMax = 0.0f;  limiter.resetMax(); }

    // in place, on up to two channels (any more are left alone). With readOut false the output meter and true peak are not fed:
    // the caller adds a sound of its own after the stage and then calls readOutput with what goes out (Magpipes' preview).
    void process (float* const* ch, int numChannels, int n, const LoudnessSettings& s, bool readOut = true)
    {
        const int c = std::min (numCh, numChannels);
        if (c <= 0 || n <= 0) return;
        inMeter.process (ch, c, n);

        if (s.autoLevel)
        {
            const float heard = s.speed == 0 ? inMeter.getIntegrated() : s.speed == 1 ? inMeter.getShortTerm() : inMeter.getMomentary();
            // only while something is playing: a tail dying away or silence is not turned up
            if (heard > -60.0f && inMeter.getMomentary() > std::max (-60.0f, heard - 10.0f))
            {
                const float want = std::clamp (s.target - heard, -36.0f, std::max (0.0f, s.maxBoost));
                // turning down may be quick; turning up is never faster than 3 dB a second, and waits while the sound is
                // falling away (the momentary reading more than 2 dB under the short-term one), so a tail is not pulled up
                const float down = s.speed == 0 ? 1.0f : s.speed == 1 ? 3.0f : 8.0f;   // dB a second
                const float up = std::min (down, 3.0f);
                const bool falling = inMeter.getMomentary() < inMeter.getShortTerm() - 2.0f;
                const float secs = (float) n / (float) sr;
                autoDb += std::clamp (want - autoDb, -down * secs, falling ? 0.0f : up * secs);
            }
        }
        else autoDb = 0.0f;

        // the gain glides across the block, so a change never clicks
        const float g1 = dbToGain (autoDb + s.trim);
        const float g0 = gainNow;
        if (std::abs (g1 - g0) > 1e-7f || std::abs (g1 - 1.0f) > 1e-7f)
            for (int i = 0; i < n; ++i)
            {
                const float g = g0 + (g1 - g0) * (float) (i + 1) / (float) n;
                for (int j = 0; j < c; ++j) ch[j][i] *= g;
            }
        gainNow = g1;

        if (s.limit) limiter.process (ch, c, n, dbToGain (s.ceiling));

        if (readOut) readOutput (ch, numChannels, n);
    }

    // the output meter and the true peak: what goes out (process does this itself unless told not to)
    void readOutput (const float* const* ch, int numChannels, int n)
    {
        const int c = std::min (numCh, numChannels);
        if (c <= 0 || n <= 0) return;
        outMeter.process (ch, c, n);
        float m = 0.0f;
        for (int j = 0; j < c; ++j)
            for (int i = 0; i < n; ++i) m = std::max (m, outPeak[(size_t) j].push (ch[j][i]));
        tpNow = m;  tpMax = std::max (tpMax, m);
    }

    // the latency the limiter adds when it is on (the host is told, so it lines the track up)
    int latency() const    { return limiter.latency(); }

    float momentary() const    { return outMeter.getMomentary(); }
    float shortTerm() const    { return outMeter.getShortTerm(); }
    float integrated() const   { return outMeter.getIntegrated(); }
    float truePeakDb() const   { return gainToDb (tpNow); }
    float truePeakMaxDb() const { return gainToDb (tpMax); }
    float autoGainDb() const   { return autoDb; }
    float limitingDb() const   { return limiter.getReductionDb(); }
    float limitingMaxDb() const { return limiter.getMaxReductionDb(); }
    float inputShortTerm() const { return inMeter.getShortTerm(); }

private:
    double sr = 48000.0;
    int numCh = 2;
    LoudnessMeter inMeter, outMeter;
    PeakLimiter limiter;
    std::vector<TruePeak> outPeak;
    float autoDb = 0.0f, gainNow = 1.0f, tpMax = 0.0f, tpNow = 0.0f;
};

} // namespace skweepy::loud
