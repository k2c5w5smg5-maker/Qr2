// Mockingbird: the built-in sounds, so the synth plays before any recording is loaded. Each is one note (A3, 220 Hz),
// made with its own kind of attack, pitch movement and loudness shape, so that swapping those between two of them is heard.
// Framework-free.
#pragma once

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace skweepy::hyb
{

inline constexpr double builtInRate = 44100.0;
inline const std::vector<std::string>& builtInNames()
{
    static const std::vector<std::string> n { "Pluck", "Bowed", "Flute", "Voice", "Brass", "Organ" };
    return n;
}

inline std::vector<float> makeBuiltIn (int which)
{
    const double sr = builtInRate, twoPi = 6.283185307179586, f0 = 220.0;
    const int n = (int) (sr * 2.6);
    std::vector<float> x ((size_t) n, 0.0f);
    uint32_t seed = 0x1234567u + (uint32_t) which * 977u;
    auto noise = [&seed] { seed = seed * 1664525u + 1013904223u; return (float) ((seed >> 8) & 0xffff) / 32768.0f - 1.0f; };
    auto ramp = [] (double t, double a, double b) { return t <= a ? 0.0 : t >= b ? 1.0 : (t - a) / (b - a); };

    if (which == 0)                                     // a plucked string: a burst of noise going round a delay, losing its top
    {
        const int len = (int) (sr / f0);
        std::vector<float> line ((size_t) len);
        for (auto& v : line) v = noise();
        float last = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            float& cell = line[(size_t) (i % len)];
            const float out = cell;
            cell = 0.9972f * 0.5f * (cell + last);
            last = out;
            x[(size_t) i] = out;
        }
        return x;
    }

    double phase = 0.0, lp = 0.0;
    double r1[2] {}, r2[2] {}, r3[2] {};                // the voice's three formants
    auto resonate = [sr, twoPi] (double* s, double in, double freq, double bw)
    {
        const double r = std::exp (-3.14159265 * bw / sr), c = 2.0 * r * std::cos (twoPi * freq / sr);
        const double y = in + c * s[0] - r * r * s[1];
        s[1] = s[0];  s[0] = y;
        return y * (1.0 - r);
    };
    for (int i = 0; i < n; ++i)
    {
        const double t = i / sr;
        double cents = 0.0, amp = 0.0, v = 0.0;
        const double release = 1.0 - ramp (t, 2.2, 2.55);
        if (which == 1)                                 // bowed: a slow start with scratch, then a wide vibrato coming in
        {
            cents = 22.0 * ramp (t, 0.5, 1.1) * std::sin (twoPi * 5.5 * t);
            amp = ramp (t, 0.0, 0.16) * release;
            for (int k = 1; k <= 24; ++k) v += std::sin (k * phase) / k;
            lp += 0.35 * (v - lp);  v = lp * 0.55;
            v += 0.25 * noise() * (1.0 - ramp (t, 0.0, 0.07)) * ramp (t, 0.0, 0.004);
        }
        else if (which == 2)                            // flute: a breathy chiff, a scoop up to the note, a gentle tremolo
        {
            cents = -45.0 * (1.0 - ramp (t, 0.0, 0.07)) + 10.0 * ramp (t, 0.4, 0.9) * std::sin (twoPi * 5.0 * t);
            amp = ramp (t, 0.0, 0.05) * (1.0 + 0.12 * ramp (t, 0.4, 0.9) * std::sin (twoPi * 5.0 * t + 1.0)) * release * 0.8;
            v = std::sin (phase) + 0.28 * std::sin (2 * phase) + 0.08 * std::sin (3 * phase);
            v += noise() * (0.5 * (1.0 - ramp (t, 0.0, 0.045)) + 0.04);
            v *= 0.6;
        }
        else if (which == 3)                            // a sung "ah": glides up into the note, swells, then a deep vibrato
        {
            cents = -220.0 * (1.0 - ramp (t, 0.0, 0.16)) * (1.0 - ramp (t, 0.0, 0.16)) + 32.0 * ramp (t, 0.6, 1.2) * std::sin (twoPi * 6.0 * t);
            amp = (0.35 + 0.65 * ramp (t, 0.0, 1.0)) * ramp (t, 0.0, 0.03) * (1.0 - 0.5 * ramp (t, 1.4, 2.2)) * release;
            double pulse = 0.0;
            for (int k = 1; k <= 40; ++k) pulse += std::cos (k * phase) / k;
            v = 3.0 * resonate (r1, pulse, 700.0, 110.0) + 2.0 * resonate (r2, pulse, 1220.0, 120.0) + 1.5 * resonate (r3, pulse, 2600.0, 160.0);
        }
        else if (which == 4)                            // brass: a blat that overshoots in pitch and level, brighter when louder
        {
            cents = 35.0 * (1.0 - ramp (t, 0.0, 0.06));
            amp = (ramp (t, 0.0, 0.025) * (1.0 + 0.5 * (1.0 - ramp (t, 0.025, 0.12)))) * (0.8 + 0.2 * (1.0 - ramp (t, 0.3, 2.0))) * release * 0.6;
            const double bright = 0.55 + 0.3 * std::min (1.0, amp);
            for (int k = 1; k <= 20; ++k) v += std::pow (bright, k - 1) * std::sin (k * phase + 0.3 * k);
            v *= 0.4;
        }
        else                                            // organ: starts at once with a key click, a steady 7 Hz tremolo, no vibrato
        {
            amp = (1.0 - 0.3 * (0.5 + 0.5 * std::sin (twoPi * 7.0 * t))) * ramp (t, 0.0, 0.003) * release * 0.5;
            v = std::sin (phase) + 0.7 * std::sin (2 * phase) + 0.5 * std::sin (3 * phase) + 0.35 * std::sin (4 * phase) + 0.2 * std::sin (6 * phase) + 0.15 * std::sin (8 * phase);
            v += 0.6 * noise() * (1.0 - ramp (t, 0.0, 0.008));
            v *= 0.5;
        }
        phase += twoPi * f0 * std::pow (2.0, cents / 1200.0) / sr;
        if (phase > twoPi * 64.0) phase -= twoPi * 64.0;
        x[(size_t) i] = (float) (v * amp);
    }
    return x;
}

} // namespace skweepy::hyb
