// Mockingbird: taking a sound apart, in the time domain.
//
// A recording of one note is split into
//   - its ATTACK: the first few milliseconds, before the pitch has settled, kept as a short sample;
//   - its CYCLES: after the attack the sound is cut at every period into single cycles. Each cycle is stretched to one
//     standard length and turned so its fundamental starts at the same place (so any two cycles line up), and stored as a
//     frame of a table (band-limited copies for high notes: the same table Kiwibird's oscillators read);
//   - a PITCH CURVE: how long each cycle was, as a frequency over time (vibrato, scoops, drift);
//   - an AMP CURVE: how loud each cycle was over time (swells, decays, tremolo).
// The cycles are pieces of the recording itself. For the Morph hybrid (one new wave whose harmonics lie between the two sounds')
// each cycle's harmonics are also measured: their levels and where in the cycle each one starts.
// Framework-free.
#pragma once

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "../wt/Fft.h"
#include "../wt/WtTable.h"

namespace skweepy::hyb
{

inline constexpr int maxCycles = 512;            // more than this and every second (third...) cycle is kept
inline constexpr double maxSeconds = 8.0;        // longer recordings are cut here
inline constexpr float lowestPitch = 55.0f, highestPitch = 1600.0f;
inline constexpr int morphHarmonics = 192;       // per cycle, for the Morph hybrid

struct Analysis
{
    std::string name;
    double sampleRate = 44100.0;
    bool pitched = false;                        // false: no steady pitch was found (the cycles are then equal slices)
    float basePitch = 220.0f;                    // Hz: the middle (median) of the pitch curve
    float duration = 0.0f;                       // seconds of the part cut into cycles
    float bodyGain = 1.0f;                       // table level -> the recording's level, at the loudest cycle

    std::vector<float> attack;                   // the attack sample (peak of the whole sound = 1), fading out at its end
    float attackSeconds = 0.0f;                  // where the cycles begin in the recording
    float attackOverlap = 0.0f;                  // seconds at the end of the attack sample that overlap the first cycles

    std::vector<float> time;                     // per cycle: seconds from the end of the attack
    std::vector<float> pitch;                    // per cycle: Hz
    std::vector<float> amp;                      // per cycle: 0..1 (1 = the loudest cycle)
    wt::Table cycles;                            // the cycles themselves
    std::vector<float> harmLevel, harmLog, harmPhase;   // per cycle, morphHarmonics each: amplitude, its logarithm, phase (radians)
    const float* levels (int cycle) const        { return &harmLevel[(size_t) cycle * morphHarmonics]; }
    const float* logs (int cycle) const          { return &harmLog[(size_t) cycle * morphHarmonics]; }
    const float* phases (int cycle) const        { return &harmPhase[(size_t) cycle * morphHarmonics]; }

    std::vector<float> overview;                 // the trimmed recording's peaks in 512 columns, for the display
    float overviewSeconds = 0.0f;

    int numCycles() const                        { return (int) time.size(); }
    bool empty() const                           { return time.empty(); }
};

namespace detail
{
    inline float median (std::vector<float> v)
    {
        if (v.empty()) return 0.0f;
        std::nth_element (v.begin(), v.begin() + (long) (v.size() / 2), v.end());
        return v[v.size() / 2];
    }

    // Pitch of each 5 ms frame by the YIN difference function, on a copy of the sound slowed to about 11 kHz.
    struct Track { std::vector<float> hz, confidence; double hop = 0.005; };
    inline Track trackPitch (const std::vector<float>& x, double sr)
    {
        const int dec = std::max (1, (int) std::floor (sr / 11000.0));
        std::vector<float> y;
        y.reserve (x.size() / (size_t) dec + 1);
        for (size_t i = 0; i + (size_t) dec <= x.size(); i += (size_t) dec)
        {
            float s = 0.0f;
            for (int k = 0; k < dec; ++k) s += x[i + (size_t) k];
            y.push_back (s / (float) dec);
        }
        const double rate = sr / dec;
        const int tauMin = std::max (2, (int) (rate / highestPitch)), tauMax = (int) (rate / lowestPitch);
        const int window = tauMax * 2, hop = std::max (1, (int) (rate * 0.005));
        Track t;
        t.hop = hop / rate;
        std::vector<float> d ((size_t) tauMax + 2);
        for (int start = 0; start + window + tauMax < (int) y.size(); start += hop)
        {
            double running = 0.0;
            d[0] = 1.0f;
            for (int tau = 1; tau <= tauMax; ++tau)
            {
                double sum = 0.0;
                const float* a = y.data() + start;
                const float* b = a + tau;
                for (int i = 0; i < window; ++i) { const float diff = a[i] - b[i]; sum += diff * diff; }
                running += sum;
                d[(size_t) tau] = running > 0.0 ? (float) (sum * tau / running) : 1.0f;
            }
            int best = -1;
            for (int tau = tauMin; tau < tauMax; ++tau)                       // the first clear dip, not the deepest (octave errors)
                if (d[(size_t) tau] < 0.15f && d[(size_t) tau] <= d[(size_t) tau + 1] && d[(size_t) tau] <= d[(size_t) tau - 1]) { best = tau; break; }
            if (best < 0)
            {
                best = tauMin;
                for (int tau = tauMin; tau < tauMax; ++tau) if (d[(size_t) tau] < d[(size_t) best]) best = tau;
            }
            float tau = (float) best;
            if (best > tauMin && best < tauMax - 1)
            {
                const float a = d[(size_t) best - 1], b = d[(size_t) best], c = d[(size_t) best + 1], den = a - 2.0f * b + c;
                if (std::abs (den) > 1.0e-9f) tau += 0.5f * (a - c) / den;
            }
            t.hz.push_back ((float) rate / tau);
            t.confidence.push_back (1.0f - std::min (1.0f, d[(size_t) best]));
        }
        return t;
    }

    inline float cubic (const float* x, int n, double pos)
    {
        const int i = (int) std::floor (pos);
        const float f = (float) (pos - i);
        auto at = [x, n] (int k) { return x[k < 0 ? 0 : k >= n ? n - 1 : k]; };
        const float y0 = at (i - 1), y1 = at (i), y2 = at (i + 1), y3 = at (i + 2);
        const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }
}

// Takes a mono recording apart. Never fails: a sound with no steady pitch is cut into equal slices instead.
inline std::shared_ptr<Analysis> analyse (const float* input, int numInput, double sr, const std::string& name)
{
    auto out = std::make_shared<Analysis>();
    Analysis& a = *out;
    a.name = name;
    a.sampleRate = sr;
    if (input == nullptr || numInput < 64 || sr < 4000.0) return out;

    // ---- tidy: the silence before and after cut off, no DC, peak at 1
    std::vector<float> x (input, input + std::min (numInput, (int) (sr * (maxSeconds + 1.0))));
    for (float& v : x) if (! std::isfinite (v)) v = 0.0f;
    const float quiet = 0.003f;                                                   // -50 dB
    // Where the sound is: found by how much the wave MOVES in each 3 ms, not by how far it is from zero. (A lopsided wave
    // has a mean of its own; taking the whole file's mean off first would lift the silence around the note away from zero
    // and it would be kept as sound: minutes of nothing, cut into cycles.)
    {
        const size_t block = (size_t) std::max (16, (int) (sr * 0.003));
        std::vector<float> swing;
        float widest = 0.0f;
        for (size_t i = 0; i < x.size(); i += block)
        {
            const size_t to = std::min (x.size(), i + block);
            float lo = x[i], hi = x[i];
            for (size_t k = i; k < to; ++k) { lo = std::min (lo, x[k]); hi = std::max (hi, x[k]); }
            swing.push_back (hi - lo);
            widest = std::max (widest, hi - lo);
        }
        if (widest < 2.0e-5f) return out;
        size_t b0 = 0, b1 = swing.size();
        while (b0 < b1 && swing[b0] < quiet * widest) ++b0;
        while (b1 > b0 && swing[b1 - 1] < quiet * widest) --b1;
        const size_t from = b0 * block, to = std::min (x.size(), b1 * block);
        x = std::vector<float> (x.begin() + (long) from, x.begin() + (long) to);
    }
    if (x.empty()) return out;
    double mean = 0.0;
    for (float v : x) mean += v;
    mean /= (double) x.size();
    float peak = 0.0f;
    for (float& v : x) { v -= (float) mean; peak = std::max (peak, std::abs (v)); }
    if (peak < 1.0e-5f) return out;
    for (float& v : x) v /= peak;
    size_t first = 0, last = x.size();
    while (first < x.size() && std::abs (x[first]) < quiet) ++first;
    while (last > first && std::abs (x[last - 1]) < quiet) --last;
    first = first > 32 ? first - 32 : 0;
    x = std::vector<float> (x.begin() + (long) first, x.begin() + (long) last);
    if (x.size() > (size_t) (sr * maxSeconds)) x.resize ((size_t) (sr * maxSeconds));
    const int n = (int) x.size();
    if (n < (int) (sr * 0.03)) return out;

    a.overviewSeconds = (float) (n / sr);
    a.overview.assign (512, 0.0f);
    for (int i = 0; i < n; ++i)
    {
        float& o = a.overview[(size_t) std::min (511, (int) ((int64_t) i * 512 / n))];
        o = std::max (o, std::abs (x[(size_t) i]));
    }

    // ---- the pitch of every 5 ms
    auto track = detail::trackPitch (x, sr);
    const int frames = (int) track.hz.size();
    std::vector<char> voiced ((size_t) frames, 0);
    int numVoiced = 0;
    for (int f = 0; f < frames; ++f)
        if (track.confidence[(size_t) f] > 0.6f) { voiced[(size_t) f] = 1; ++numVoiced; }
    a.pitched = frames > 4 && numVoiced > frames * 3 / 10;

    std::vector<float> hz ((size_t) std::max (frames, 1), 220.0f);
    if (a.pitched)
    {
        std::vector<float> good;
        for (int f = 0; f < frames; ++f) if (voiced[(size_t) f]) good.push_back (track.hz[(size_t) f]);
        const float mid = detail::median (good);
        // frames an octave or more from the middle are tracking slips: not voiced
        for (int f = 0; f < frames; ++f)
            if (voiced[(size_t) f] && (track.hz[(size_t) f] > mid * 1.7f || track.hz[(size_t) f] < mid / 1.7f)) voiced[(size_t) f] = 0;
        float held = mid;
        for (int f = 0; f < frames; ++f) if (voiced[(size_t) f]) { held = track.hz[(size_t) f]; break; }
        for (int f = 0; f < frames; ++f) { if (voiced[(size_t) f]) held = track.hz[(size_t) f]; hz[(size_t) f] = held; }
        auto copy = hz;                                                           // a five-frame median over single slips
        for (int f = 2; f + 2 < frames; ++f)
            hz[(size_t) f] = detail::median ({ copy[(size_t) f - 2], copy[(size_t) f - 1], copy[(size_t) f], copy[(size_t) f + 1], copy[(size_t) f + 2] });
    }
    auto hzAt = [&] (double sample)
    {
        const int f = std::min (std::max (0, frames - 1), std::max (0, (int) (sample / sr / track.hop)));
        return hz[(size_t) f];
    };

    // ---- the attack ends where the sound has become a steady tone for 20 ms: the pitch holds still, the wave repeats cleanly
    // (breath, scratch and clicks do not), and the level has come up to a third of what it reaches early on
    double attackEnd = 0.02 * sr;
    if (a.pitched)
    {
        const int hopSamples = std::max (1, (int) (track.hop * sr));
        std::vector<float> level ((size_t) frames, 0.0f);
        float early = 1.0e-6f;
        for (int f = 0; f < frames; ++f)
        {
            const int from = f * hopSamples, to = std::min (n, from + 2 * hopSamples);
            for (int i = from; i < to; ++i) level[(size_t) f] = std::max (level[(size_t) f], std::abs (x[(size_t) i]));
            if (f * track.hop < 0.3) early = std::max (early, level[(size_t) f]);
        }
        int run = 0;
        for (int f = 0; f < frames; ++f)
        {
            // how alike one period and the next are, here, at the full sample rate (noise in the attack spoils it)
            const int T = (int) (sr / hz[(size_t) f]), from = f * hopSamples;
            double alike = 0.0;
            if (from + 2 * T < n)
            {
                double xy = 0.0, xx = 1.0e-12, yy = 1.0e-12;
                for (int i = 0; i < T; ++i) { const double u = x[(size_t) (from + i)], v = x[(size_t) (from + i + T)]; xy += u * v; xx += u * u; yy += v * v; }
                alike = xy / std::sqrt (xx * yy);
            }
            const bool steady = voiced[(size_t) f] && alike > 0.93 && level[(size_t) f] > 0.33f * early
                                && (f == 0 || std::abs (hz[(size_t) f] / hz[(size_t) f - 1] - 1.0f) < 0.03f);
            run = steady ? run + 1 : 0;
            if (run >= 4) { attackEnd = (f - 3) * track.hop * sr; break; }
        }
    }
    attackEnd = std::min (std::max (attackEnd, 0.005 * sr), std::min (0.25 * sr, n * 0.5));
    const double firstPeriod = sr / hzAt (attackEnd);
    const int overlap = (int) std::min (std::max (2.0 * firstPeriod, 0.01 * sr), n - attackEnd - 1.0);
    const int attackLen = std::max (8, (int) attackEnd + overlap);
    a.attack.assign (x.begin(), x.begin() + std::min (n, attackLen));
    for (int i = 0; i < overlap && i < (int) a.attack.size(); ++i)                // fades out under the first cycles
    {
        const float w = 0.5f + 0.5f * std::cos (3.14159265f * (float) (overlap - i) / (float) overlap);   // 1 -> 0 towards the end
        a.attack[a.attack.size() - 1 - (size_t) i] *= 1.0f - w;
    }
    a.attackSeconds = (float) (attackEnd / sr);
    a.attackOverlap = (float) (overlap / sr);

    // ---- cut into cycles: each period is found by matching the wave against itself one period on
    struct Cut { double start, length; float rms; };
    std::vector<Cut> cuts;
    double p = attackEnd;
    while (true)
    {
        const double guess = sr / hzAt (p);
        double period = guess;
        if (a.pitched)
        {
            const int T = (int) guess, lo = (int) (guess * 0.92), hi = (int) (guess * 1.08) + 1, p0 = (int) p;
            if (p0 + hi + T + 2 >= n) break;
            double bestScore = -2.0, worstScore = 2.0; int bestTau = T;
            std::vector<double> score ((size_t) (hi - lo + 1));
            for (int tau = lo; tau <= hi; ++tau)
            {
                double xy = 0.0, xx = 1.0e-12, yy = 1.0e-12;
                for (int i = 0; i < T; ++i) { const double u = x[(size_t) (p0 + i)], v = x[(size_t) (p0 + i + tau)]; xy += u * v; xx += u * u; yy += v * v; }
                const double s = xy / std::sqrt (xx * yy);
                score[(size_t) (tau - lo)] = s;
                if (s > bestScore) { bestScore = s; bestTau = tau; }
                worstScore = std::min (worstScore, s);
            }
            // where the wave does not repeat (noise, a breath, near-silence) no length matches better than another: the
            // tracked pitch stands, so such a stretch cannot bend the pitch curve to the edge of the search
            const bool repeats = bestScore > 0.5 && bestScore - worstScore > 0.01;
            period = repeats ? (double) bestTau : guess;
            if (repeats && bestTau > lo && bestTau < hi)
            {
                const double s0 = score[(size_t) (bestTau - lo - 1)], s1 = score[(size_t) (bestTau - lo)], s2 = score[(size_t) (bestTau - lo + 1)], den = s0 - 2.0 * s1 + s2;
                if (std::abs (den) > 1.0e-12) period += 0.5 * (s0 - s2) / den;
            }
        }
        if (p + period + 2.0 >= n) break;
        double sq = 0.0;
        for (int i = (int) p; i < (int) (p + period); ++i) sq += (double) x[(size_t) i] * x[(size_t) i];
        cuts.push_back ({ p, period, (float) std::sqrt (sq / period) });
        p += period;
        if (cuts.size() > 20000) break;
    }
    // the tail under -55 dB is not worth keeping
    float loudest = 0.0f;
    for (auto& c : cuts) loudest = std::max (loudest, c.rms);
    while (cuts.size() > 4 && cuts.back().rms < loudest * 0.0018f) cuts.pop_back();
    if (cuts.size() < 2) { a.pitched = false; return out; }

    const int step = (int) ((cuts.size() + (size_t) maxCycles - 1) / (size_t) maxCycles);
    std::vector<std::vector<double>> framesOut;
    std::vector<float> rawRms;
    for (size_t c = 0; c < cuts.size(); c += (size_t) step)
    {
        const Cut& cut = cuts[c];
        std::vector<double> frame ((size_t) wt::frameSize);
        const int blend = wt::frameSize / 24;                                      // the last 4% leans into the wave before the cut, so the ends meet
        for (int i = 0; i < wt::frameSize; ++i)
        {
            const double pos = cut.start + cut.length * i / wt::frameSize;
            double v = detail::cubic (x.data(), n, pos);
            const int fromEnd = wt::frameSize - i;
            if (fromEnd <= blend && pos - cut.length >= 0.0)
            {
                const double w = 1.0 - (double) fromEnd / blend;
                v += (detail::cubic (x.data(), n, pos - cut.length) - v) * w;
            }
            frame[(size_t) i] = v;
        }
        // turn the cycle so its fundamental is a sine starting at zero: every cycle of every sound then lines up
        double re = 0.0, im = 0.0;
        for (int i = 0; i < wt::frameSize; ++i)
        {
            const double ang = 6.283185307179586 * i / wt::frameSize;
            re += frame[(size_t) i] * std::cos (ang);  im += frame[(size_t) i] * std::sin (ang);
        }
        const double phase = std::atan2 (re, im);                                 // of sin (ang + phase)
        int shift = (int) std::lround (phase / 6.283185307179586 * wt::frameSize);
        shift = ((shift % wt::frameSize) + wt::frameSize) % wt::frameSize;
        std::rotate (frame.begin(), frame.begin() + (wt::frameSize - shift) % wt::frameSize, frame.end());
        framesOut.push_back (std::move (frame));
        a.time.push_back ((float) ((cut.start - attackEnd) / sr));
        a.pitch.push_back ((float) (sr / cut.length));
        rawRms.push_back (cut.rms);
    }
    a.duration = (float) ((cuts.back().start + cuts.back().length - attackEnd) / sr);

    // a little smoothing of the pitch curve (the period is measured to a fraction of a sample, but still jitters)
    {
        auto copy = a.pitch;
        for (size_t i = 1; i + 1 < copy.size(); ++i)
            a.pitch[i] = detail::median ({ copy[i - 1], copy[i], copy[i + 1] });
        copy = a.pitch;
        for (size_t i = 1; i + 1 < copy.size(); ++i)
            a.pitch[i] = 0.25f * copy[i - 1] + 0.5f * copy[i] + 0.25f * copy[i + 1];
    }
    // the middle pitch: of the cycles that can be heard (a long quiet tail must not decide it)
    {
        float top = 0.0f;
        for (float r : rawRms) top = std::max (top, r);
        std::vector<float> heard;
        for (size_t i = 0; i < a.pitch.size(); ++i) if (rawRms[i] >= 0.1f * top) heard.push_back (a.pitch[i]);
        a.basePitch = detail::median (heard.empty() ? a.pitch : heard);
    }
    if (! a.pitched) for (float& v : a.pitch) v = a.basePitch;

    a.cycles.build (name, framesOut);
    // the table evens out the level of its frames: the amp curve carries what it took away
    a.amp.resize (rawRms.size());
    float top = 1.0e-9f;
    for (size_t i = 0; i < rawRms.size(); ++i)
    {
        const float* d = a.cycles.data ((int) i, 0);
        double sq = 0.0;
        for (int k = 0; k < wt::mipSize (0); ++k) sq += (double) d[k] * d[k];
        const float tableRms = (float) std::sqrt (sq / wt::mipSize (0)) + 1.0e-9f;
        a.amp[i] = rawRms[i] / tableRms;
        top = std::max (top, a.amp[i]);
    }
    for (float& v : a.amp) v /= top;
    a.bodyGain = top;

    // every cycle's harmonics, from the table's own (level-matched) copy of it
    {
        const int size = wt::mipSize (0), cyclesN = a.cycles.numFrames;
        a.harmLevel.assign ((size_t) cyclesN * morphHarmonics, 0.0f);  a.harmLog = a.harmLevel;  a.harmPhase = a.harmLevel;
        std::vector<std::complex<double>> spec ((size_t) size);
        for (int c = 0; c < cyclesN; ++c)
        {
            const float* d = a.cycles.data (c, 0);
            for (int i = 0; i < size; ++i) spec[(size_t) i] = (double) d[i];
            wt::fft (spec.data(), size, false);
            for (int k = 1; k <= morphHarmonics; ++k)
            {
                const size_t at = (size_t) c * morphHarmonics + (size_t) (k - 1);
                const float level = (float) (2.0 * std::abs (spec[(size_t) k]) / size);
                a.harmLevel[at] = level;
                a.harmLog[at] = std::log (level + 1.0e-5f);
                a.harmPhase[at] = (float) std::arg (spec[(size_t) k]);
            }
        }
    }
    return out;
}

} // namespace skweepy::hyb
