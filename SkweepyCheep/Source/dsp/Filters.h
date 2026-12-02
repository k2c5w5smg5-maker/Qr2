// The voice filter: a saturating 4-pole transistor-ladder style low-pass (the classic bass sound)
// plus 2-pole state-variable low-pass / band-pass / high-pass / notch. All zero-delay-feedback (TPT).
#pragma once

#include <algorithm>
#include <cmath>

namespace skweepy
{

enum class FilterType { ladder24 = 0, lowPass12, bandPass12, highPass12, notch12, vowel };

class VoiceFilter
{
public:
    void reset()
    {
        s1 = s2 = s3 = s4 = ic1 = ic2 = 0.0f;
        for (auto& f : formant) f[0] = f[1] = 0.0f;
    }

    void setSampleRate (double newRate)  { rate = (float) newRate; }      // the rate process() runs at (for the vowel filter)

    // Call when resonance or drive change (not per sample).
    void setCharacter (float resonance01, float drive01)
    {
        const float r = std::max (0.0f, std::min (1.0f, resonance01));
        ladderK = 4.0f * r;                               // self-oscillates as it approaches 4
        svfK = 2.0f - 1.94f * r;                          // damping: 2 = no resonance
        gainIn = 0.6f + 4.0f * std::max (0.0f, std::min (1.0f, drive01));
        gainOut = 1.0f / std::tanh (0.45f * gainIn + 0.3f);   // keeps loudness roughly even as drive rises
        formantK = 1.0f / (3.0f + 9.0f * r);                  // vowel filter: resonance sharpens the formants (Q 3..12)
    }

    // g = tan (pi * cutoff / sampleRate), supplied by the caller (it is modulated every sample)
    float process (FilterType type, float x, float g)
    {
        if (type == FilterType::ladder24)
        {
            const float G = g / (1.0f + g), H = 1.0f - G;
            const float S = H * (G * G * G * s1 + G * G * s2 + G * s3 + s4);
            const float in = x * gainIn * (1.0f + 0.35f * ladderK);   // give back some of the bass the feedback takes
            const float u = std::tanh ((in - ladderK * S) / (1.0f + ladderK * G * G * G * G));
            const float y1 = G * u  + H * s1;  s1 = 2.0f * y1 - s1;
            const float y2 = G * y1 + H * s2;  s2 = 2.0f * y2 - s2;
            const float y3 = G * y2 + H * s3;  s3 = 2.0f * y3 - s3;
            const float y4 = G * y3 + H * s4;  s4 = 2.0f * y4 - s4;
            return y4 * gainOut;
        }

        const float in = std::tanh (x * gainIn) * gainOut;

        if (type == FilterType::vowel)
            return vowel (in, g);

        const float a1 = 1.0f / (1.0f + g * (g + svfK));
        const float a2 = g * a1, a3 = g * a2;
        const float v3 = in - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;

        switch (type)
        {
            case FilterType::lowPass12:   return v2;
            case FilterType::bandPass12:  return v1 * svfK * 0.5f + v1 * 0.5f;   // tame the peak a little
            case FilterType::highPass12:  return in - svfK * v1 - v2;
            case FilterType::notch12:     return in - svfK * v1;
            case FilterType::ladder24:
            case FilterType::vowel:
            default:                      return v2;
        }
    }

    void flushDenormals()
    {
        for (float* s : { &s1, &s2, &s3, &s4, &ic1, &ic2, &formant[0][0], &formant[0][1], &formant[1][0], &formant[1][1],
                          &formant[2][0], &formant[2][1] })
            if (std::abs (*s) < 1.0e-20f) *s = 0.0f;
    }

private:
    // The vowel filter: three band-passes at the formants of a mouth that moves u - o - a - e - i as the cutoff
    // rises from 200 Hz to 3.2 kHz. Everything that moves the cutoff (breath, envelope, LFO, key tracking) so
    // moves the mouth; resonance sharpens the formants.
    float vowel (float in, float g)
    {
        static constexpr float table[5][3] = { { 300.0f, 870.0f, 2240.0f },     // u
                                               { 500.0f, 800.0f, 2500.0f },     // o
                                               { 730.0f, 1090.0f, 2440.0f },    // a
                                               { 530.0f, 1840.0f, 2480.0f },    // e
                                               { 270.0f, 2290.0f, 3010.0f } };  // i
        static constexpr float gains[3] = { 1.0f, 0.7f, 0.4f };
        static constexpr float pi = 3.14159265358979f;

        const float cutoff = std::atan (g) * rate / pi;
        const float position = std::max (0.0f, std::min (3.9999f, std::log2 (std::max (1.0f, cutoff) / 200.0f)));   // 4 octaves = 4 steps
        const int   step = (int) position;
        const float mix = position - (float) step;

        float out = 0.0f;
        for (int k = 0; k < 3; ++k)
        {
            const float hz = table[step][k] + (table[step + 1][k] - table[step][k]) * mix;
            const float w = pi * std::min (0.45f, hz / rate);
            const float w2 = w * w;
            const float gk = w * (1.0f + w2 * (1.0f / 3.0f + w2 * (2.0f / 15.0f)));   // tan (w) for small w
            const float a1 = 1.0f / (1.0f + gk * (gk + formantK));
            const float a2 = gk * a1, a3 = gk * a2;
            const float v3 = in - formant[k][1];
            const float v1 = a1 * formant[k][0] + a2 * v3;
            const float v2 = formant[k][1] + a2 * formant[k][0] + a3 * v3;
            formant[k][0] = 2.0f * v1 - formant[k][0];
            formant[k][1] = 2.0f * v2 - formant[k][1];
            out += gains[k] * v1 * formantK;                                         // each formant peaks at its gain
        }
        return out * 2.4f + in * 0.12f;                                                // a little body under the formants
    }

    float formant[3][2] = {};
    float formantK = 0.2f, rate = 88200.0f;
    float s1 = 0.0f, s2 = 0.0f, s3 = 0.0f, s4 = 0.0f;   // ladder stages
    float ic1 = 0.0f, ic2 = 0.0f;                        // state-variable integrators
    float ladderK = 0.0f, svfK = 2.0f, gainIn = 1.0f, gainOut = 1.0f;
};

} // namespace skweepy
