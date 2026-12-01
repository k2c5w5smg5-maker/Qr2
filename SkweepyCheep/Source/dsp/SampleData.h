// A mono sample (up to 30 s) and a pitch-tracking player for it.
#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

namespace skweepy
{

// Immutable once handed to the audio thread.
struct SampleData
{
    static constexpr double maxSeconds = 30.0;

    std::vector<float> data;        // mono
    double sampleRate = 44100.0;

    int  length() const             { return (int) data.size(); }
    bool empty() const              { return data.empty(); }
};

class SamplePlayer
{
public:
    void start()                    { position = 0.0; playing = true; }
    void stop()                     { playing = false; }

    // rate = source samples to advance per output sample (1 = original pitch and speed).
    // start01 / end01 pick the part of the sample that is played (and looped).
    float tick (const SampleData& s, double rate, bool loop, float start01 = 0.0f, float end01 = 1.0f)
    {
        const int total = s.length();
        if (! playing || total < 8)
            return 0.0f;

        const int first = std::max (0, std::min (total - 8, (int) (start01 * (float) total)));
        const int n = std::max (8, std::min (total, (int) (end01 * (float) total)) - first);   // region length

        // Looping crossfades the tail into the head so the seam does not click.
        const int fade = loop ? std::min ((int) (0.01 * s.sampleRate), n / 4) : 0;

        if (position >= (double) n)
        {
            if (! loop) { playing = false; return 0.0f; }
            position = std::fmod (position - (double) n, (double) (n - fade)) + (double) fade;
        }

        float out = read (s, first, n, position, loop);
        const double fadeStart = (double) (n - fade);
        if (fade > 0 && position >= fadeStart)
        {
            const float a = (float) ((position - fadeStart) / (double) fade);
            out = out * (1.0f - a) + read (s, first, n, position - fadeStart, true) * a;
        }

        position += rate;
        return out;
    }

private:
    static float at (const SampleData& s, int first, int n, int i, bool wrap)
    {
        if (wrap) { i %= n; if (i < 0) i += n; }
        else if (i < 0 || i >= n) return 0.0f;
        return s.data[(size_t) (first + i)];
    }

    // 4-point cubic Hermite interpolation inside the region [first, first + n)
    static float read (const SampleData& s, int first, int n, double pos, bool wrap)
    {
        const int   i = (int) pos;
        const float f = (float) (pos - (double) i);
        const float xm1 = at (s, first, n, i - 1, wrap), x0 = at (s, first, n, i, wrap);
        const float x1 = at (s, first, n, i + 1, wrap),  x2 = at (s, first, n, i + 2, wrap);
        const float c = (x1 - xm1) * 0.5f;
        const float v = x0 - x1;
        const float w = c + v;
        const float a = w + v + (x2 - x0) * 0.5f;
        const float b = w + a;
        return (((a * f) - b) * f + c) * f + x0;
    }

    double position = 0.0;
    bool playing = false;
};

} // namespace skweepy
