// A four-operator FM bank in the manner of the classic FM synths (DX7, FM8):
//   - every operator is a sine with its own frequency (ratio of the note + an offset in Hz; ratio 0 = a fixed
//     frequency, for body resonances), its own ADSR envelope, key scaling and breath sensitivity;
//   - a 4 x 4 matrix says how strongly each operator phase-modulates each other one; the diagonal is feedback
//     (an operator modulating itself tends toward a sawtooth, then noise);
//   - each operator has an output level (a "carrier" when it is heard).
// The operators come in two pairs, one per angel: A and B belong to oscillator 2, C and D to oscillator 3. An
// oscillator set to the FM wave plays its pair (at the oscillator's own pitch and level) instead of a plain wave;
// the matrix can also cross-modulate the two pairs.
// Breath sensitivity is what makes it a wind instrument: blowing harder raises a modulator's level, so the tone
// brightens like bow pressure or lip tension. Framework-free; runs at the engine's oversampled rate.
#pragma once

#include <algorithm>
#include <cmath>

#include "Adsr.h"

namespace skweepy
{

inline constexpr int numFmOps = 4;

struct FmOpParams
{
    float ratio   = 1.0f;       // 0..16, times the note frequency
    float offset  = 0.0f;       // Hz added (with ratio 0: a fixed frequency)
    float out     = 0.0f;       // 0..1 level into the voice mix
    float attack  = 2.0f, decay = 300.0f, sustain = 1.0f, release = 120.0f;   // ms, 0..1
    float breath  = 0.0f;       // 0..1: how far breath (or velocity) scales this operator
    float key     = 0.0f;       // -1..1: level change per octave above middle C (negative = duller up high)
};

struct FmParams
{
    FmOpParams op[numFmOps];
    float matrix[numFmOps][numFmOps] = {};      // [from][to], 0..1
};

class FmBank
{
public:
    void prepare (double controlRate, double audioRate)
    {
        rate = audioRate;
        for (auto& e : env) e.setSampleRate (controlRate);
        reset();
    }

    void reset()
    {
        for (auto& e : env) e.reset();
        for (int i = 0; i < numFmOps; ++i) { phase[i] = 0.0; y1[i] = y2[i] = 0.0f; gain[i] = 0.0f; }
    }

    void noteOn()   { for (auto& e : env) e.noteOn(); }
    void noteOff()  { for (auto& e : env) e.noteOff(); }
    bool isActive() const
    {
        for (auto& e : env) if (e.isActive()) return true;
        return false;
    }

    // Once per output sample: envelopes, key scaling and breath; frequencies for this sample.
    // dyn = breath or velocity (0..1); indexScale = extra multiplier on every modulation (the LFO can wobble it).
    // pairHz[0] is the frequency of the A/B pair (oscillator 2), pairHz[1] of the C/D pair (oscillator 3).
    void control (const FmParams& p, const float pairHz[2], float midiNote, float dyn, float indexScale)
    {
        for (int i = 0; i < numFmOps; ++i)
        {
            const auto& o = p.op[i];
            env[i].set (o.attack, o.decay, o.sustain, o.release);
            const float e = env[i].tick();
            const float key = std::max (0.0f, 1.0f + o.key * (midiNote - 60.0f) / 12.0f);
            const float br = 1.0f + o.breath * (dyn - 1.0f);
            gainTarget[i] = e * std::min (2.0f, key) * br;
            inc[i] = std::min (0.45, ((double) pairHz[i / 2] * (double) o.ratio + (double) o.offset) / rate);

            for (int j = 0; j < numFmOps; ++j)
            {
                const float a = p.matrix[i][j];
                // perceptual taper: the top of the range reaches about 12 radians, feedback about 5
                index[i][j] = a * a * (i == j ? 5.0f : 12.0f) * indexScale;
            }
            out[i] = o.out;
        }
    }

    // Once per (oversampled) audio sample; then pair (0) and pair (1) give the two angels' outputs.
    void tick()
    {
        float y[numFmOps];
        pairOut[0] = pairOut[1] = 0.0f;

        for (int i = 0; i < numFmOps; ++i)
        {
            gain[i] += (gainTarget[i] - gain[i]) * 0.02f;           // no zipper from the control-rate envelope

            float pm = index[i][i] * 0.5f * (y1[i] + y2[i]);         // feedback, averaged (as the DX7 does) to stay stable
            for (int j = 0; j < numFmOps; ++j)
                if (j != i)
                    pm += index[j][i] * y1[j];

            phase[i] += inc[i];
            if (phase[i] >= 1.0) phase[i] -= 1.0;
            y[i] = std::sin ((float) (twoPi * phase[i]) + pm) * gain[i];
            pairOut[i / 2] += y[i] * out[i];
        }

        for (int i = 0; i < numFmOps; ++i) { y2[i] = y1[i]; y1[i] = y[i]; }
    }

    float pair (int which) const            { return pairOut[which & 1]; }

private:
    static constexpr double twoPi = 6.283185307179586;
    double rate = 88200.0;
    Adsr env[numFmOps];
    double phase[numFmOps] = {}, inc[numFmOps] = {};
    float y1[numFmOps] = {}, y2[numFmOps] = {}, gain[numFmOps] = {}, gainTarget[numFmOps] = {}, out[numFmOps] = {};
    float index[numFmOps][numFmOps] = {};
    float pairOut[2] = {};
};

} // namespace skweepy
