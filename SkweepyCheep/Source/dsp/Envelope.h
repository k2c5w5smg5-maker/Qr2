// Breakpoint envelopes ("grid envelopes"): each oscillator has four, drawn as points on a grid. Every note runs all
// four; each moves one target (the oscillator's filter cutoff, resonance, pitch, level, its growl, or the tongue's
// wavetable position) by its own amount.
//
// A shape is up to 32 points: times from the note's start (seconds, or quarter notes when synced to the host tempo)
// and levels 0..1, joined by segments that can bow (a curve per segment). One point can be the sustain point: the
// envelope waits there while the note is held and plays on from there when it is released. With a loop point
// before the sustain point, the part between them repeats while the note is held.
// Framework-free so it can be unit-tested without JUCE.
#pragma once

#include <algorithm>
#include <cmath>

namespace skweepy
{

// What an envelope moves. The index is the parameter's choice index, so only ever append.
enum class EnvTarget { off = 0, cutoff, resonance, pitch, level, growl, position };
inline constexpr int numEnvTargets = 7;
inline constexpr int envsPerOsc = 4;

struct EnvShape
{
    static constexpr int maxPoints = 32;

    int   count = 0;
    float time[maxPoints]  = {};     // ascending; time[0] == 0
    float level[maxPoints] = {};     // 0..1
    float curve[maxPoints] = {};     // -1..1 for the segment that ends at this point: > 0 moves fast first, < 0 slow first
    int   sustain = -1;              // the point the note waits at, -1 = none (the envelope runs to its end)
    int   loop    = -1;              // the loop goes back to this point (it must come before the sustain point), -1 = none
    bool  sync    = false;           // times are quarter notes at the host tempo, not seconds

    float endTime() const                    { return count > 0 ? time[count - 1] : 0.0f; }
    bool  loops() const                      { return sustain > 0 && loop >= 0 && loop < sustain; }

    // a fresh envelope: a fast rise, a fall to a sustain level, a release to nothing
    static EnvShape standard()
    {
        EnvShape s;
        s.add (0.0f, 0.0f, 0.0f);
        s.add (0.005f, 1.0f, 0.0f);
        s.add (0.3f, 0.5f, 0.5f);
        s.add (0.5f, 0.0f, 0.5f);
        s.sustain = 2;
        return s;
    }

    // an analog-style ADSR as points (times in ms), close to the old filter envelope it replaces
    static EnvShape fromAdsr (float attackMs, float decayMs, float sustainLevel, float releaseMs)
    {
        const float a = std::max (0.0f, attackMs) * 0.001f, d = std::max (0.002f, decayMs * 0.001f), r = std::max (0.002f, releaseMs * 0.001f);
        const float sus = std::max (0.0f, std::min (1.0f, sustainLevel));
        EnvShape s;
        s.add (0.0f, 0.0f, 0.0f);
        s.add (a, 1.0f, 0.15f);
        s.add (a + d, sus, 0.5f);
        s.add (a + d + r, 0.0f, 0.5f);
        s.sustain = 2;
        return s;
    }

    bool add (float t, float l, float c)
    {
        if (count >= maxPoints) return false;
        time[count] = t;  level[count] = l;  curve[count] = c;
        ++count;
        return true;
    }

    // a shape from a file, a preset or the editor: always safe to run
    void sanitise()
    {
        count = std::max (0, std::min (maxPoints, count));
        if (count == 0) { *this = standard(); return; }
        for (int i = 0; i < count; ++i)
        {
            const auto fix = [] (float v, float lo, float hi, float fallback)
            {
                return std::isfinite (v) ? std::max (lo, std::min (hi, v)) : fallback;
            };
            time[i]  = i == 0 ? 0.0f : fix (time[i], time[i - 1], 1000.0f, time[i - 1]);
            level[i] = fix (level[i], 0.0f, 1.0f, 0.0f);
            curve[i] = i == 0 ? 0.0f : fix (curve[i], -1.0f, 1.0f, 0.0f);
        }
        if (sustain >= count || sustain < 0) sustain = -1;
        if (loop < 0 || ! (sustain > 0 && loop < sustain)) loop = -1;
    }

    // the bend of a segment: the fraction of the way travelled at fraction x of its time
    static float bend (float x, float k)     { return x / (x + k * (1.0f - x)); }
    static float bendFactor (float curve)    { return std::exp (-4.0f * curve); }

    // the level at a time (for drawing; the engine steps through the shape instead)
    float valueAt (float t) const
    {
        if (count == 0) return 0.0f;
        if (t <= 0.0f) return level[0];
        for (int i = 1; i < count; ++i)
            if (t <= time[i])
            {
                const float len = time[i] - time[i - 1];
                const float x = len > 0.0f ? (t - time[i - 1]) / len : 1.0f;
                return level[i - 1] + (level[i] - level[i - 1]) * bend (x, bendFactor (curve[i]));
            }
        return level[count - 1];
    }
};

// One oscillator's four envelopes, as the audio thread uses them (the curve factors worked out in advance).
struct EnvSet
{
    EnvShape shape[envsPerOsc];
    float k[envsPerOsc][EnvShape::maxPoints] = {};

    void prepare()
    {
        for (int e = 0; e < envsPerOsc; ++e)
        {
            shape[e].sanitise();
            for (int i = 0; i < EnvShape::maxPoints; ++i)
                k[e][i] = EnvShape::bendFactor (shape[e].curve[i]);
        }
    }
};

// Plays one envelope for one voice.
class EnvRunner
{
public:
    void noteOn (const EnvShape& s)
    {
        from = active ? value : (s.count > 0 ? s.level[0] : 0.0f);
        seg = 1;
        pos = 0.0;
        elapsed = 0.0;
        released = holding = false;
        active = true;
        if (s.count < 2) { value = from; seg = s.count; }
    }

    void noteOff (const EnvShape& s)
    {
        if (! active || released) return;
        released = true;
        holding = false;
        if (s.sustain >= 0 && seg <= s.sustain + 1 && s.sustain + 1 < s.count)
        {
            // from wherever it is (it may not have reached the sustain point yet) on to the point after it
            seg = s.sustain + 1;
            pos = 0.0;
            from = value;
        }
    }

    void reset()                       { active = released = holding = false; value = smoothed = 0.0f; seg = 0; pos = elapsed = 0.0; }

    // one step; `step` is the time of one sample in the shape's units (seconds, or quarter notes when synced).
    // `smooth` takes the click out of jumps (a loop back, a vertical line).
    float tick (const EnvShape& s, const float* k, double step, float smooth)
    {
        if (active)
        {
            elapsed += step;
            if (! holding && seg < s.count)
            {
                pos += step;
                double len = (double) s.time[seg] - (double) s.time[seg - 1];
                int guard = 0;
                while (pos >= len && seg < s.count && guard++ < EnvShape::maxPoints * 2)
                {
                    // arrived at point `seg`
                    pos -= std::max (0.0, len);
                    from = s.level[seg];
                    if (! released && seg == s.sustain)
                    {
                        if (s.loops())
                        {
                            seg = s.loop + 1;
                            from = s.level[s.loop];
                        }
                        else
                        {
                            holding = true;
                            pos = 0.0;
                            break;
                        }
                    }
                    else
                        ++seg;
                    if (seg < s.count)
                        len = (double) s.time[seg] - (double) s.time[seg - 1];
                }
                if (holding || seg >= s.count)
                    value = from;
                else
                {
                    const float x = len > 0.0 ? (float) (pos / len) : 1.0f;
                    value = from + (s.level[seg] - from) * EnvShape::bend (std::max (0.0f, std::min (1.0f, x)), k[seg]);
                }
            }
        }
        smoothed += (value - smoothed) * smooth;
        return smoothed;
    }

    float current() const              { return smoothed; }
    bool  isActive() const             { return active; }
    // where the envelope is, for the editor's play marker: the time within the shape, -1 when idle
    double position (const EnvShape& s) const
    {
        if (! active || s.count == 0) return -1.0;
        if (holding) return s.time[std::max (0, std::min (s.count - 1, s.sustain))];
        if (seg >= s.count) return s.time[s.count - 1];
        return (double) s.time[seg - 1] + pos;
    }

private:
    bool   active = false, released = false, holding = false;
    int    seg = 0;
    double pos = 0.0, elapsed = 0.0;
    float  from = 0.0f, value = 0.0f, smoothed = 0.0f;
};

} // namespace skweepy
