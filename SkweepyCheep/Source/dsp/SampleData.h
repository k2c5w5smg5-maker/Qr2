// A mono recording (up to a minute) and a pitch-tracking player for the part of it between a start and an
// end marker. The markers may be moved at any moment, even while a note is sounding.
//
// Every jump in the playback position (a loop wrap, a new note arriving while the last is still ringing, a
// marker dragged across the playhead, playback resuming) is crossfaded: a short-lived "ghost" read head keeps
// reading from where the sound was while the real one fades in at the new position. A loop repeats exactly the
// region between the markers (the ghost continues into the audio just past the end marker), so a region that
// holds whole cycles of a tone loops at the tone's own pitch.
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
    // How many tick() calls make a millisecond (the engine runs the oscillators oversampled).
    void prepare (double ticksPerSecond)
    {
        ticksPerMs = std::max (1.0, ticksPerSecond * 0.001);
    }

    // A note begins: play from the start marker. If the previous note is still sounding (its envelope has not
    // finished), its read head fades out underneath instead of cutting off.
    void start (bool previousStillSounding = false)
    {
        restartRequested = true;
        ghostOnRestart = previousStillSounding && playing && ! finished;
        playing = true;
    }

    void stop()                     { playing = false; fadeLeft = 0; finished = false; }
    bool isPlaying() const          { return playing; }

    // Position in the whole recording, 0..1 (for a playhead), or -1 when there is nothing to show.
    float position01 (const SampleData& s) const
    {
        return playing && ! finished && s.length() > 0 ? (float) (position / (double) s.length()) : -1.0f;
    }

    // rate = recording samples to advance per output sample (1 = original pitch and speed).
    // start01 / end01 are the markers as fractions of the whole recording; they may arrive in either order.
    float tick (const SampleData& s, double rate, bool loop, float start01, float end01)
    {
        const int total = s.length();
        if (! playing || total < 16)
            return 0.0f;

        if (! (rate >= 0.0 && rate < 1.0e6))            // a damaged parameter must not wedge the player
            rate = 0.0;

        int first, last;
        region (total, start01, end01, first, last);
        const int n = last - first;

        // loop crossfade, in ticks: at most 10 ms and a quarter of the time one pass takes, so fades never overlap
        const int seam = std::max (2, std::min ((int) (10.0 * ticksPerMs), (int) ((double) n / (4.0 * std::max (1.0, rate)))));
        const int quick = std::max (2, (int) (3.0 * ticksPerMs));                        // other crossfades

        if (restartRequested)
        {
            restartRequested = false;
            // a new note while the last one is still sounding must not jump: fade from where it was
            beginFade (ghostOnRestart, position, quick);
            position = (double) first;
            finished = false;
        }

        if (finished)
        {
            if (position >= (double) last)
                return 0.0f;                              // a one-shot that has reached the end marker waits there:
            finished = false;                             // if the marker is moved on, it carries on
            beginFade (false, 0.0, quick);
        }

        if (position < (double) first)
        {
            beginFade (true, position, quick);            // start marker dragged past the playhead
            position = (double) first;
        }

        if (position >= (double) last)
        {
            if (loop)
            {
                beginFade (true, position, seam);         // the ghost carries on into the audio past the end marker
                position = (double) first + std::fmod (position - (double) last, (double) n);
            }
            else
            {
                finished = true;                          // hold at the end; silent
                position = std::max (position, (double) last);
                return 0.0f;
            }
        }

        float out = read (s, position);

        if (fadeLeft > 0)
        {
            const float x = 1.0f - (float) fadeLeft / (float) fadeLength;               // new head 0 -> 1
            const float old = ghostActive && ghostPosition >= 0.0 && ghostPosition < (double) total ? read (s, ghostPosition) : 0.0f;
            out = old * (1.0f - x) + out * x;
            ghostPosition += rate;
            --fadeLeft;
        }

        if (! loop)
        {
            // a short fade-out hides the stop at the end marker
            const double fadeSamples = std::max (1.0, rate * 2.0 * ticksPerMs);
            const double toEnd = (double) last - position;
            if (toEnd < fadeSamples)
                out *= (float) (toEnd / fadeSamples);
        }

        position += rate;
        return out;
    }

    // The region the markers select, in recording samples: [first, last), at least 16 samples long.
    static void region (int total, float start01, float end01, int& first, int& last)
    {
        const float a = std::isfinite (start01) ? start01 : 0.0f;
        const float b = std::isfinite (end01) ? end01 : 1.0f;
        const float lo = std::max (0.0f, std::min (1.0f, std::min (a, b)));
        const float hi = std::max (0.0f, std::min (1.0f, std::max (a, b)));
        first = std::max (0, std::min (total - 16, (int) std::lround ((double) lo * (double) total)));
        last = std::max (first + 16, std::min (total, (int) std::lround ((double) hi * (double) total)));
    }

private:
    void beginFade (bool fromOldSound, double oldPosition, int ticks)
    {
        ghostActive = fromOldSound;
        ghostPosition = oldPosition;
        fadeLength = std::max (1, ticks);
        fadeLeft = fadeLength;
    }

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

    double ticksPerMs = 88.2;
    double position = 0.0, ghostPosition = 0.0;
    int fadeLeft = 0, fadeLength = 1;
    bool restartRequested = false, ghostOnRestart = false, playing = false, finished = false, ghostActive = false;
};

} // namespace skweepy
