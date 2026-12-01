// Small building blocks around the voice: 2x decimator, stereo flanger, ping-pong delay, output limiter.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace skweepy
{

// Half-band FIR used to come back down from 2x oversampling.
class Decimator2x
{
public:
    Decimator2x()
    {
        const double pi = 3.14159265358979323846;
        const int centre = (numTaps - 1) / 2;
        double sum = 0.0;
        for (int i = 0; i < numTaps; ++i)
        {
            const int k = i - centre;
            const double sinc = k == 0 ? 0.5 : std::sin (0.5 * pi * k) / (pi * k);
            const double x = (double) i / (double) (numTaps - 1);
            const double window = 0.42 - 0.5 * std::cos (2.0 * pi * x) + 0.08 * std::cos (4.0 * pi * x); // Blackman
            taps[(size_t) i] = (float) (sinc * window);
            sum += taps[(size_t) i];
        }
        for (auto& t : taps) t = (float) (t / sum);
    }

    void reset()                       { history.fill (0.0f); writeIndex = 0; }

    // Feed two consecutive oversampled values, get one output sample.
    float process (float a, float b)
    {
        push (a);
        push (b);
        float acc = 0.0f;
        int idx = writeIndex;
        for (int i = 0; i < numTaps; ++i)
        {
            idx = idx == 0 ? numTaps - 1 : idx - 1;
            acc += taps[(size_t) i] * history[(size_t) idx];
        }
        return acc;
    }

private:
    static constexpr int numTaps = 47;
    void push (float v)                { history[(size_t) writeIndex] = v; writeIndex = (writeIndex + 1) % numTaps; }

    std::array<float, numTaps> taps {};
    std::array<float, numTaps> history {};
    int writeIndex = 0;
};

// Fractional delay line with linear interpolation.
class DelayLine
{
public:
    void prepare (int maxSamples)
    {
        int size = 16;
        while (size < maxSamples + 4) size <<= 1;
        buffer.assign ((size_t) size, 0.0f);
        mask = size - 1;
        write = 0;
    }
    void clear()                        { std::fill (buffer.begin(), buffer.end(), 0.0f); }
    void push (float v)                 { buffer[(size_t) write] = v; write = (write + 1) & mask; }
    float read (float delaySamples) const
    {
        const float d = std::max (1.0f, std::min ((float) (mask - 2), delaySamples));
        const int   whole = (int) d;
        const float frac = d - (float) whole;
        const float a = buffer[(size_t) ((write - whole) & mask)];
        const float b = buffer[(size_t) ((write - whole - 1) & mask)];
        return a + (b - a) * frac;
    }

private:
    std::vector<float> buffer { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
    int mask = 15, write = 0;
};

// Mono in, stereo out. The two sides sweep a quarter cycle apart for width.
class Flanger
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        left.prepare ((int) (0.02 * sr));
        right.prepare ((int) (0.02 * sr));
        smoothCoef = (float) (1.0 - std::exp (-1.0 / (0.02 * sr)));     // ~20 ms at any sample rate
        reset();
    }
    void reset()                        { left.clear(); right.clear(); phase = 0.0; wet = 0.0f; depthSm = -1.0f; cleared = true; }

    void process (float in, float& outL, float& outR, bool on, float rateHz, float depth, float feedback, float mix)
    {
        // fade the effect in and out instead of switching it
        wet += ((on ? mix : 0.0f) - wet) * smoothCoef;
        if (wet < 1.0e-4f && ! on)
        {
            if (! cleared)
            {
                left.clear();                   // otherwise old audio would replay when it is switched back on
                right.clear();
                cleared = true;
            }
            outL = outR = in;
            return;
        }
        cleared = false;
        depthSm = depthSm < 0.0f ? depth : depthSm + (depth - depthSm) * smoothCoef;
        depth = depthSm;

        phase += rateHz / sr;
        if (phase >= 1.0) phase -= 1.0;
        const double twoPi = 6.283185307179586;
        const float lfoL = 0.5f + 0.5f * (float) std::sin (twoPi * phase);
        const float lfoR = 0.5f + 0.5f * (float) std::sin (twoPi * (phase + 0.25));
        const float base = 0.0008f * (float) sr, sweep = 0.006f * (float) sr * depth;

        const float dl = left.read (base + sweep * lfoL);
        const float dr = right.read (base + sweep * lfoR);
        left.push (in + dl * feedback);
        right.push (in + dr * feedback);
        outL = in + (dl - in) * wet;
        outR = in + (dr - in) * wet;
    }

private:
    double sr = 44100.0, phase = 0.0;
    DelayLine left, right;
    float wet = 0.0f, smoothCoef = 0.001f, depthSm = -1.0f;
    bool cleared = true;
};

// Stereo in/out ping-pong echo.
class PingPongDelay
{
public:
    static constexpr float maxSeconds = 1.6f;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        left.prepare ((int) (maxSeconds * sr));
        right.prepare ((int) (maxSeconds * sr));
        wetCoef  = (float) (1.0 - std::exp (-1.0 / (0.02 * sr)));       // ~20 ms fades
        timeCoef = (float) (1.0 - std::exp (-1.0 / (0.04 * sr)));       // ~40 ms tape-style time glides
        reset();
    }
    void reset()                        { left.clear(); right.clear(); wet = 0.0f; time = -1.0f; }

    void process (float& l, float& r, bool on, float timeMs, float feedback, float mix)
    {
        wet += ((on ? mix : 0.0f) - wet) * wetCoef;
        const float target = 0.001f * timeMs * (float) sr;
        time = time < 0.0f ? target : time + (target - time) * timeCoef;  // glide to new times (tape-style)
        if (wet < 1.0e-4f && ! on) { left.push (0.0f); right.push (0.0f); return; }

        const float dl = left.read (time), dr = right.read (time);
        const float in = 0.5f * (l + r);
        left.push (in + dr * feedback);     // echoes bounce side to side
        right.push (dl * feedback);
        l += dl * wet;
        r += dr * wet;
    }

private:
    double sr = 44100.0;
    DelayLine left, right;
    float wet = 0.0f, time = -1.0f, wetCoef = 0.001f, timeCoef = 0.0005f;
};

// Transparent below 0.7, then bends smoothly towards +-1 so nothing can clip the host.
inline float softLimit (float x)
{
    const float a = std::abs (x);
    if (a <= 0.7f) return x;
    const float over = (a - 0.7f) / 0.3f;
    const float y = 0.7f + 0.3f * std::tanh (over);
    return x < 0.0f ? -y : y;
}

} // namespace skweepy
