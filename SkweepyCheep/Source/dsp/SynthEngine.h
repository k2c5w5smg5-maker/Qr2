// Skweepy Cheep's voice: a monophonic, breath-driven synth.
//   3 oscillators (sine / triangle / saw / square / hand-drawn wavetable / sample) + noise
//   -> switchable filter (24 dB ladder or 12 dB state-variable types) -> amp
//   -> flanger -> ping-pong delay -> master volume.
// Framework-free so it can be unit-tested without JUCE. The oscillators and filter run 2x oversampled.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "Adsr.h"
#include "Effects.h"
#include "Filters.h"
#include "SampleData.h"
#include "Wavetable.h"

namespace skweepy
{

enum class Wave      { sine = 0, triangle, saw, square, custom, sample };
enum class Dynamics  { automatic = 0, breath, velocity };
enum class GlideMode { controller = 0, legato, always };

inline constexpr int numOscs = 3;

struct OscParams
{
    bool  on     = false;
    Wave  wave   = Wave::sine;
    float level  = 1.0f;     // 0..1
    float semis  = 0.0f;     // -24..24
    float detune = 0.0f;     // cents
};

// Defaults are the "Init" patch: one plain sine, filter and effects off.
struct Params
{
    OscParams osc[numOscs] = { { true,  Wave::sine,   1.0f,   0.0f, 0.0f },
                               { false, Wave::saw,    0.7f,   0.0f, 0.0f },
                               { false, Wave::square, 0.7f, -12.0f, 0.0f } };
    float pulseWidth = 0.5f;       // 0.05..0.95
    float noiseLevel = 0.0f;       // 0..1
    int   octave     = 0;          // -3..3

    float sampleRoot  = 60.0f;     // MIDI note at which the sample plays at its original pitch
    bool  sampleLoop  = true;
    float sampleStart = 0.0f, sampleEnd = 1.0f;

    bool       filterOn   = false;
    FilterType filterType = FilterType::ladder24;
    float cutoffHz        = 1200.0f;   // with no breath / envelope
    float resonance       = 0.2f;
    float drive           = 0.15f;
    float keyTrack        = 0.5f;      // 0..1
    float breathToCutoff  = 0.4f;      // 0..1 -> up to 7 octaves
    float filterEnvAmount = 0.0f;      // 0..1 -> up to 6 octaves

    float fltAttack = 2.0f, fltDecay = 250.0f, fltSustain = 0.0f, fltRelease = 150.0f;   // ms, 0..1
    float ampAttack = 3.0f, ampDecay = 200.0f, ampSustain = 1.0f, ampRelease = 80.0f;

    Dynamics dynamics    = Dynamics::automatic;
    float breathCurve    = 1.0f;       // exponent: below 1 = sensitive, above 1 = needs more air
    float breathSmoothMs = 8.0f;       // irons out the 7-bit steps of a breath CC

    GlideMode glideMode  = GlideMode::controller;
    float glideMs        = 250.0f;
    float vibratoRateHz  = 5.5f;
    float vibratoDepth   = 35.0f;      // cents at full mod wheel / lip sensor

    bool  flangerOn = false;
    float flangerRate = 0.35f, flangerDepth = 0.6f, flangerFeedback = 0.5f, flangerMix = 0.5f;
    bool  delayOn = false;
    float delayTimeMs = 350.0f, delayFeedback = 0.35f, delayMix = 0.3f;

    float gain = 0.5f;                 // master volume, linear
};

class Engine
{
public:
    Params params;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        osRate = 2.0 * sampleRate;
        ampEnv.setSampleRate (sr);
        fltEnv.setSampleRate (sr);
        flanger.prepare (sr);
        delay.prepare (sr);
        reset();
    }

    void reset()
    {
        ampEnv.reset();
        fltEnv.reset();
        filter.reset();
        decimator.reset();
        flanger.reset();
        delay.reset();
        gate = hasPlayed = noteUsesBreath = false;
        dyn = 0.0f;
        breath = 0.0f;
        samplesSinceBreath = 1.0e12;
        bendTarget = bend = modTarget = mod = brightness = 0.0f;
        pitch = targetPitch = 60.0f;
        for (auto& p : phase) p = 0.0;
        lfoPhase = 0.0;
        for (auto& l : levelSm) l = 0.0f;
        primed = false;
        cutoffLog = -1.0f;
        gainSm = -1.0f;
        prevAmp = 0.0f;
    }

    // Each oscillator's drawn wavetable and the sample are owned elsewhere and must outlive their use here.
    void setWavetable (int osc, const Wavetable* table)  { if (osc >= 0 && osc < numOscs) wavetables[osc] = table; }
    void setSample (const SampleData* newSample)   { sample = newSample; }

    // ---- performance input (already interpreted by the MIDI router) -------
    // legato = another note was still held: no envelope retrigger, and this is where glide happens.
    void noteOn (int note, float velocity01, bool legato)
    {
        targetPitch = (float) note;
        velocity = std::max (0.0f, std::min (1.0f, velocity01));

        if (! legato)
        {
            if (params.glideMode != GlideMode::always || ! hasPlayed)
                pitch = targetPitch;
            ampEnv.noteOn();
            fltEnv.noteOn();
            for (auto& p : players) p.start();

            noteUsesBreath = params.dynamics == Dynamics::breath
                          || (params.dynamics == Dynamics::automatic && samplesSinceBreath < 0.3 * sr);
            gate = true;
        }
        hasPlayed = true;
    }

    void noteOff()
    {
        gate = false;
        ampEnv.noteOff();
        fltEnv.noteOff();
    }

    void setBreath (float v)
    {
        breath = clamp01 (v);
        samplesSinceBreath = 0.0;
        if (gate && params.dynamics == Dynamics::automatic)
            noteUsesBreath = true;          // a wind controller is clearly driving this note
    }

    void setPitchBendSemitones (float semis)       { bendTarget = semis; }
    void setMod (float v)                          { modTarget = clamp01 (v); }      // vibrato depth
    void setBrightness (float v)                   { brightness = clamp01 (v); }     // opens the filter further
    // Glide requested by the controller (bite sensor: CC65 on + CC5 amount).
    void setControllerGlide (bool active, float amount01) { ctlGlide = active; ctlGlideAmount = clamp01 (amount01); }

    // ---- status for the UI ---------------------------------------------------
    float currentLevel() const                     { return dyn * ampEnv.current(); }
    bool  isBreathDriven() const                   { return noteUsesBreath; }

    // ---- audio ---------------------------------------------------------------
    void render (float* left, float* right, int numSamples)
    {
        const Params& p = params;
        const float fos = (float) osRate;

        ampEnv.set (p.ampAttack, p.ampDecay, p.ampSustain, p.ampRelease);
        fltEnv.set (p.fltAttack, p.fltDecay, p.fltSustain, p.fltRelease);
        filter.setCharacter (p.resonance, p.drive);

        const float breathCoef = onePole (std::max (0.5f, p.breathSmoothMs));
        const float bendCoef   = onePole (4.0f);
        const float slowCoef   = onePole (8.0f);

        float glideMs = 0.0f;
        switch (p.glideMode)
        {
            case GlideMode::controller: glideMs = ctlGlide ? p.glideMs * ctlGlideAmount * ctlGlideAmount : 0.0f; break;
            case GlideMode::legato:
            case GlideMode::always:
            default:                    glideMs = p.glideMs; break;
        }
        const float glideCoef = glideMs > 0.5f ? onePole (glideMs / 3.0f) : 1.0f;

        float ratio[numOscs], levelTarget[numOscs];
        for (int k = 0; k < numOscs; ++k)
        {
            ratio[k] = std::pow (2.0f, (p.osc[k].semis + p.osc[k].detune * 0.01f) / 12.0f);
            levelTarget[k] = p.osc[k].on ? p.osc[k].level : 0.0f;
            if (! primed) levelSm[k] = levelTarget[k];
        }
        primed = true;

        const double lfoInc = p.vibratoRateHz / sr;
        const float  cutoffTarget = std::log2 (std::max (16.0f, p.cutoffHz));
        if (cutoffLog < 0.0f) cutoffLog = cutoffTarget;
        if (gainSm < 0.0f)    gainSm = p.gain;
        const float maxCutoff = std::min (20000.0f, 0.45f * fos);
        const double sampleRateRatio = sample != nullptr ? sample->sampleRate / osRate : 1.0;

        for (int i = 0; i < numSamples; ++i)
        {
            // ---- control signals, once per output sample ----------------------
            samplesSinceBreath += 1.0;
            const float ampE = ampEnv.tick();
            const float fltE = fltEnv.tick();

            const float expression = noteUsesBreath ? breath : velocity;
            dyn  += (expression - dyn) * breathCoef;
            bend += (bendTarget - bend) * bendCoef;
            mod  += (modTarget - mod) * slowCoef;
            cutoffLog += (cutoffTarget - cutoffLog) * slowCoef;
            gainSm    += (p.gain - gainSm) * slowCoef;

            pitch += (targetPitch - pitch) * glideCoef;
            lfoPhase += lfoInc;
            if (lfoPhase >= 1.0) lfoPhase -= 1.0;
            const float vibrato = std::sin ((float) (twoPi * lfoPhase)) * p.vibratoDepth * 0.01f * mod;
            const float note = pitch + 12.0f * (float) p.octave + bend + vibrato;
            const float freq = 440.0f * std::pow (2.0f, (note - 69.0f) / 12.0f);

            float levelSq = 0.0f;
            double inc[numOscs];
            for (int k = 0; k < numOscs; ++k)
            {
                levelSm[k] += (levelTarget[k] - levelSm[k]) * slowCoef;
                levelSq += levelSm[k] * levelSm[k];
                inc[k] = std::min (0.45, (double) (freq * ratio[k]) / osRate);
            }
            const float mixNorm = 1.0f / std::max (1.0f, std::sqrt (levelSq));   // stacking oscillators gets fuller, not just louder

            const float amp = ampE * (dyn > 0.0f ? (std::abs (p.breathCurve - 1.0f) < 1.0e-4f ? dyn : std::pow (dyn, p.breathCurve)) : 0.0f);
            const bool  voiceActive = ampEnv.isActive();

            float g = 0.0f;
            if (p.filterOn && voiceActive)
            {
                const float octaves = p.breathToCutoff * 7.0f * dyn
                                    + p.filterEnvAmount * 6.0f * fltE
                                    + p.keyTrack * (note - 60.0f) / 12.0f
                                    + brightness * 3.0f;
                const float fc = std::max (16.0f, std::min (maxCutoff, std::pow (2.0f, cutoffLog + octaves)));
                g = std::tan (pi * fc / fos);
            }

            // ---- oscillators + filter + amp, twice per output sample ----------
            float os[2] = { 0.0f, 0.0f };
            if (voiceActive)
            {
                const double sampleRate0 = sampleRateRatio * std::pow (2.0, (double) (note - p.sampleRoot) / 12.0);
                for (int s = 0; s < 2; ++s)
                {
                    float x = 0.0f;
                    for (int k = 0; k < numOscs; ++k)
                    {
                        if (levelSm[k] > 1.0e-4f)
                            x += levelSm[k] * oscillator (k, p.osc[k].wave, inc[k], sampleRate0 * ratio[k]);
                        advance (phase[k], inc[k]);
                    }
                    x *= mixNorm;
                    if (p.noiseLevel > 0.0f)
                        x += whiteNoise() * p.noiseLevel * 0.5f;
                    if (p.filterOn)
                        x = filter.process (p.filterType, x, g);
                    os[s] = x * (prevAmp + (amp - prevAmp) * (s == 0 ? 0.5f : 1.0f));
                }
            }
            prevAmp = amp;
            const float voice = decimator.process (os[0], os[1]);

            // ---- effects and master volume -------------------------------------
            float l = voice, r = voice;
            flanger.process (voice, l, r, p.flangerOn, p.flangerRate, p.flangerDepth, p.flangerFeedback, p.flangerMix);
            delay.process (l, r, p.delayOn, p.delayTimeMs, p.delayFeedback, p.delayMix);
            left[i]  = softLimit (l * gainSm);
            right[i] = softLimit (r * gainSm);
        }

        filter.flushDenormals();
    }

private:
    static constexpr float  pi    = 3.14159265358979f;
    static constexpr double twoPi = 6.283185307179586;

    static float clamp01 (float v)                 { return std::max (0.0f, std::min (1.0f, v)); }
    float onePole (float ms) const                 { return 1.0f - std::exp (-1.0f / (0.001f * ms * (float) sr)); }
    static void advance (double& ph, double inc)   { ph += inc; if (ph >= 1.0) ph -= 1.0; }

    static float polyBlep (double t, double dt)
    {
        if (t < dt)        { const double x = t / dt;         return (float) (x + x - x * x - 1.0); }
        if (t > 1.0 - dt)  { const double x = (t - 1.0) / dt; return (float) (x * x + x + x + 1.0); }
        return 0.0f;
    }

    float oscillator (int k, Wave wave, double inc, double sampleRate)
    {
        const double ph = phase[k];
        switch (wave)
        {
            case Wave::sine:
                return std::sin ((float) (twoPi * ph));
            case Wave::triangle:
                return (float) (4.0 * std::abs (ph - 0.5) - 1.0);
            case Wave::saw:
                return (float) (2.0 * ph - 1.0) - polyBlep (ph, inc);
            case Wave::square:
            {
                const double pw = params.pulseWidth;
                double ph2 = ph + 1.0 - pw;
                if (ph2 >= 1.0) ph2 -= 1.0;
                return (ph < pw ? 1.0f : -1.0f) + polyBlep (ph, inc) - polyBlep (ph2, inc)
                     - (float) (2.0 * pw - 1.0);       // keep narrow pulses centred around zero
            }
            case Wave::custom:
                return wavetables[k] != nullptr ? wavetables[k]->lookup (ph, inc) : std::sin ((float) (twoPi * ph));
            case Wave::sample:
                return sample != nullptr ? players[k].tick (*sample, sampleRate, params.sampleLoop, params.sampleStart, params.sampleEnd)
                                         : 0.0f;
            default:
                return 0.0f;
        }
    }

    float whiteNoise()
    {
        rng = rng * 1664525u + 1013904223u;
        return (float) (int32_t) rng * (1.0f / 2147483648.0f);
    }

    double sr = 44100.0, osRate = 88200.0;

    Adsr ampEnv, fltEnv;
    VoiceFilter filter;
    Decimator2x decimator;
    Flanger flanger;
    PingPongDelay delay;
    SamplePlayer players[numOscs];
    const Wavetable* wavetables[numOscs] = { nullptr, nullptr, nullptr };
    const SampleData* sample = nullptr;

    bool  gate = false, hasPlayed = false, noteUsesBreath = false, primed = false;
    float velocity = 1.0f, breath = 0.0f, dyn = 0.0f;
    double samplesSinceBreath = 1.0e12;
    float bendTarget = 0.0f, bend = 0.0f, modTarget = 0.0f, mod = 0.0f, brightness = 0.0f;
    bool  ctlGlide = false;
    float ctlGlideAmount = 0.0f;
    float pitch = 60.0f, targetPitch = 60.0f;
    double phase[numOscs] = { 0.0, 0.0, 0.0 };
    double lfoPhase = 0.0;
    float levelSm[numOscs] = { 0.0f, 0.0f, 0.0f };
    float cutoffLog = -1.0f, gainSm = -1.0f, prevAmp = 0.0f;
    uint32_t rng = 0x12345678u;
};

} // namespace skweepy
