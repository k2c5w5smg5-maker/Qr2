// Analog-style ADSR: exponential segments, attack restarts from the current level (no clicks).
#pragma once

#include <algorithm>
#include <cmath>

namespace skweepy
{

class Adsr
{
public:
    void setSampleRate (double newRate)   { sr = newRate; }

    // Times in milliseconds. Attack = time to reach full level; decay / release = time to settle within ~1 %.
    void set (float attackMs, float decayMs, float sustainLevel, float releaseMs)
    {
        sustain = std::max (0.0f, std::min (1.0f, sustainLevel));
        attackCoef  = coef (attackMs / attackShape);
        decayCoef   = coef (decayMs / settle);
        releaseCoef = coef (releaseMs / settle);
    }

    void noteOn()                         { stage = Stage::attack; }
    void noteOff()                        { if (stage != Stage::idle) stage = Stage::release; }
    void reset()                          { stage = Stage::idle; value = 0.0f; }
    bool isActive() const                 { return stage != Stage::idle; }
    float current() const                 { return value; }

    float tick()
    {
        switch (stage)
        {
            case Stage::attack:
                value += (attackTarget - value) * attackCoef;
                if (value >= 1.0f) { value = 1.0f; stage = Stage::decay; }
                break;
            case Stage::decay:
                value += (sustain - value) * decayCoef;   // also follows later sustain changes
                break;
            case Stage::release:
                value -= value * releaseCoef;
                if (value < 1.0e-5f) { value = 0.0f; stage = Stage::idle; }
                break;
            case Stage::idle:
            default:
                break;
        }
        return value;
    }

private:
    enum class Stage { idle, attack, decay, release };

    // Aim above 1 so the attack is a nearly straight ramp that actually arrives.
    static constexpr float attackTarget = 1.3f;
    static constexpr float attackShape  = 1.4663f;  // ln (1.3 / 0.3)
    static constexpr float settle       = 4.6052f;  // ln (100)

    float coef (float timeConstantMs) const
    {
        const float samples = 0.001f * std::max (0.01f, timeConstantMs) * (float) sr;
        return 1.0f - std::exp (-1.0f / samples);
    }

    double sr = 44100.0;
    Stage stage = Stage::idle;
    float value = 0.0f, sustain = 1.0f;
    float attackCoef = 1.0f, decayCoef = 1.0f, releaseCoef = 1.0f;
};

} // namespace skweepy
