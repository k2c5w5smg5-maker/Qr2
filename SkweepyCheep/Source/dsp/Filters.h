// The voice filter: a saturating 4-pole transistor-ladder style low-pass (the classic bass sound)
// plus 2-pole state-variable low-pass / band-pass / high-pass / notch. All zero-delay-feedback (TPT).
#pragma once

#include <algorithm>
#include <cmath>

namespace skweepy
{

enum class FilterType { ladder24 = 0, lowPass12, bandPass12, highPass12, notch12 };

class VoiceFilter
{
public:
    void reset()                         { s1 = s2 = s3 = s4 = ic1 = ic2 = 0.0f; }

    // Call when resonance or drive change (not per sample).
    void setCharacter (float resonance01, float drive01)
    {
        const float r = std::max (0.0f, std::min (1.0f, resonance01));
        ladderK = 4.0f * r;                               // self-oscillates as it approaches 4
        svfK = 2.0f - 1.94f * r;                          // damping: 2 = no resonance
        gainIn = 0.6f + 4.0f * std::max (0.0f, std::min (1.0f, drive01));
        gainOut = 1.0f / std::tanh (0.45f * gainIn + 0.3f);   // keeps loudness roughly even as drive rises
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
            default:                      return v2;
        }
    }

    void flushDenormals()
    {
        for (float* s : { &s1, &s2, &s3, &s4, &ic1, &ic2 })
            if (std::abs (*s) < 1.0e-20f) *s = 0.0f;
    }

private:
    float s1 = 0.0f, s2 = 0.0f, s3 = 0.0f, s4 = 0.0f;   // ladder stages
    float ic1 = 0.0f, ic2 = 0.0f;                        // state-variable integrators
    float ladderK = 0.0f, svfK = 2.0f, gainIn = 1.0f, gainOut = 1.0f;
};

} // namespace skweepy
