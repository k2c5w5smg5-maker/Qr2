// A mono recording (up to a minute) and a pitch-tracking player for the part of it between a start and an
// end marker. The markers may be moved at any moment, even while a note is sounding.
#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

namespace skweepy
{

// Immutable once handed to the audio thread.
struct SampleData
{
    static constexpr double maxSeconds = 60.0;

    std::vector<float> data;        // mono
    double sampleRate = 44100.0;

    int  length() const             { return (int) data.size(); }
    bool empty() const              { return data.empty(); }
};

class SamplePlayer
{
public:
    void start()                    // a note begins: play from the start marker
    {
        needsStart = true;
        playing = true;
    }

    void stop()                     { playing = false; }
    bool isPlaying() const          { return playing; }

    // Position in the whole recording, 0..1 (for a playhead), or -1 when not playing.
    float position01 (const SampleData& s) const
    {
        return playing && s.length() > 0 ? (float) (position / (double) s.length()) : -1.0f;
    }

    // rate = recording samples to advance per output sample (1 = original pitch and speed).
    // start01 / end01 are the markers as fractions of the whole recording; they may arrive in either order.
    float tick (const SampleData& s, double rate, bool loop, float start01, float end01)
    {
        const int total = s.length();
        if (! playing || total < 16)
            return 0.0f;

        int first, last;
        region (total, start01, end01, first, last);
        const int n = last - first;

        if (needsStart)
        {
            position = (double) first;
            needsStart = false;
        }

        // markers moved while playing: stay inside the region
        if (position < (double) first)
            position = (double) first;

        // a short crossfade hides the seam when looping; a short fade-out hides the stop when not
        const int fade = std::max (2, std::min ((int) (0.01 * s.sampleRate), n / 4));

        if (position >= (double) last)
        {
            if (! loop) { playing = false; return 0.0f; }
            position = (double) (first + fade) + std::fmod (position - (double) last, (double) (n - fade));
        }

        float out = read (s, position);

        if (loop)
        {
            const double fadeStart = (double) (last - fade);
            if (position >= fadeStart)
            {
                const float a = (float) ((position - fadeStart) / (double) fade);
                out = out * (1.0f - a) + read (s, (double) first + (position - fadeStart)) * a;
            }
        }
        else
        {
            const double toEnd = (double) last - position;
            if (toEnd < (double) fade)
                out *= (float) (toEnd / (double) fade);
        }

        position += rate;
        return out;
    }

    // The region the markers select, in recording samples: [first, last), at least 16 samples long.
    static void region (int total, float start01, float end01, int& first, int& last)
    {
        const float lo = std::max (0.0f, std::min (1.0f, std::min (start01, end01)));
        const float hi = std::max (0.0f, std::min (1.0f, std::max (start01, end01)));
        first = std::max (0, std::min (total - 16, (int) std::lround ((double) lo * (double) total)));
        last = std::max (first + 16, std::min (total, (int) std::lround ((double) hi * (double) total)));
    }

private:
    static float at (const SampleData& s, int i)
    {
        const int n = s.length();
        return s.data[(size_t) std::max (0, std::min (n - 1, i))];
    }

    // 4-point cubic Hermite interpolation
    static float read (const SampleData& s, double pos)
    {
        const int   i = (int) pos;
        const float f = (float) (pos - (double) i);
        const float xm1 = at (s, i - 1), x0 = at (s, i), x1 = at (s, i + 1), x2 = at (s, i + 2);
        const float c = (x1 - xm1) * 0.5f;
        const float v = x0 - x1;
        const float w = c + v;
        const float a = w + v + (x2 - x0) * 0.5f;
        const float b = w + a;
        return (((a * f) - b) * f + c) * f + x0;
    }

    double position = 0.0;
    bool needsStart = false, playing = false;
};

} // namespace skweepy
