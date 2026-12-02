// Granular synthesis for the sampler: instead of playing the recording straight through, up to 32 short,
// windowed grains are read from it at once. Each grain starts at the travelling read position (plus a random
// spray inside the marked region), plays at the note's pitch (plus a random pitch spray), and fades in and out.
//   size     grain length in ms
//   density  new grains per second
//   spray    0..1: how far a grain may start from the read position, as a fraction of the region
//   pitch    0..24: random pitch spread of each grain, in semitones either way
//   scan     -2..2: how fast the read position travels through the region (1 = the recording's own speed,
//            0 = frozen at the start marker, negative = backwards); it wraps around inside the region
// Framework-free; ticked at the engine's oversampled rate.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "SampleData.h"

namespace skweepy
{

class GrainCloud
{
public:
    static constexpr int maxGrains = 32;

    void prepare (double ticksPerSecond)    { tickRate = std::max (1000.0, ticksPerSecond); }
    void reset()                            { for (auto& g : grains) g.active = false; untilNext = 0.0; head = -1.0; }
    void restart()                          { head = -1.0; untilNext = 0.0; }   // a new note: from the start marker

    // rate = recording samples per tick at the played note; start01 / end01 = the markers
    float tick (const SampleData& s, double rate, float start01, float end01,
                float sizeMs, float density, float spray, float pitchSpread, float scan)
    {
        const int total = s.length();
        if (total < 64 || ! (rate > 0.0 && rate < 1.0e3))
            return 0.0f;

        int first, last;
        SamplePlayer::region (total, start01, end01, first, last);
        const double n = (double) (last - first);

        // the read position travels through the region at the recording's own speed times scan
        if (head < 0.0) head = (double) first;
        head += (double) scan * s.sampleRate / tickRate;
        if (head >= (double) last) head = (double) first + std::fmod (head - (double) first, n);
        if (head < (double) first) head = (double) last - std::fmod ((double) first - head, n);

        // time for a new grain?
        untilNext -= 1.0;
        if (untilNext <= 0.0)
        {
            const double interval = tickRate / (double) std::max (0.5f, density);
            untilNext += interval * (0.75 + 0.5 * random01());          // a little irregular, so it never buzzes
            spawn (head, first, last, rate, sizeMs, spray, pitchSpread);
        }

        float out = 0.0f;
        int sounding = 0;
        for (auto& g : grains)
        {
            if (! g.active) continue;
            ++sounding;
            const double u = (double) g.age / (double) g.length;                 // 0..1 through the grain
            const float window = (float) (0.5 - 0.5 * std::cos (6.283185307179586 * u));
            out += read (s, g.pos) * window * g.gain;
            g.pos += g.rate;
            if (g.pos >= (double) total - 2.0) g.pos -= n;                     // stay inside the recording
            if (++g.age >= g.length) g.active = false;
        }

        // the cloud's loudness should not depend on how many grains overlap
        const double overlap = std::max (1.0, (double) density * (double) sizeMs * 0.001);
        return out * (float) (1.0 / std::sqrt (overlap));
    }

private:
    struct Grain
    {
        bool active = false;
        double pos = 0.0, rate = 1.0;
        int age = 0, length = 1;
        float gain = 1.0f;
    };

    void spawn (double from, int first, int last, double rate, float sizeMs, float spray, float pitchSpread)
    {
        Grain* g = nullptr;
        for (auto& c : grains) if (! c.active) { g = &c; break; }
        if (g == nullptr) return;                                               // the cloud is full

        const double n = (double) (last - first);
        double pos = from + (random01() * 2.0 - 1.0) * (double) std::max (0.0f, std::min (1.0f, spray)) * n * 0.5;
        while (pos < (double) first) pos += n;
        while (pos >= (double) last) pos -= n;

        const double semis = (random01() * 2.0 - 1.0) * (double) std::max (0.0f, pitchSpread);
        g->active = true;
        g->pos = pos;
        g->rate = rate * std::pow (2.0, semis / 12.0);
        g->age = 0;
        g->length = std::max (16, (int) (std::max (2.0f, sizeMs) * 0.001 * tickRate));
        g->gain = 0.8f + 0.2f * (float) random01();
    }

    double random01()
    {
        rng = rng * 1664525u + 1013904223u;
        return (double) (rng >> 8) * (1.0 / 16777216.0);
    }

    static float read (const SampleData& s, double pos)                         // linear interpolation is plenty for grains
    {
        const int i = (int) pos;
        const int n = s.length();
        const float f = (float) (pos - (double) i);
        const float a = s.data[(size_t) std::max (0, std::min (n - 1, i))];
        const float b = s.data[(size_t) std::max (0, std::min (n - 1, i + 1))];
        return a + (b - a) * f;
    }

    Grain grains[maxGrains];
    double tickRate = 88200.0, head = -1.0, untilNext = 0.0;
    uint32_t rng = 0x9e3779b9u;
};

} // namespace skweepy
