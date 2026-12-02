// Skweepy Cheep's voice: a monophonic, breath-driven synth.
//   3 oscillators (sine / triangle / saw / square / hand-drawn wavetable / sampler) + noise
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
#include "FmBank.h"
#include "Granular.h"
#include "SampleData.h"
#include "Wavetable.h"

namespace skweepy
{

enum class Wave      { sine = 0, triangle, saw, square, custom, sample, fm };   // fm: oscillators 2 and 3 only (an FM operator pair)
enum class Dynamics  { automatic = 0, breath, velocity };
enum class GlideMode { controller = 0, legato, always };
enum class LfoShape  { sine = 0, triangle, sawDown, sawUp, square, random };

// LFO sync: Free (rate in Hz) or a note length at the host's tempo. Index = parameter choice.
inline constexpr int lfoSyncCount = 10;
inline double lfoSyncBeats (int sync)          // length of one LFO cycle in quarter notes (0 = free)
{
    static constexpr double beats[lfoSyncCount] = { 0.0, 8.0, 4.0, 2.0, 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
    return sync > 0 && sync < lfoSyncCount ? beats[sync] : 0.0;
}

inline constexpr int numOscs = 3;

struct OscParams
{
    bool  on     = false;
    Wave  wave   = Wave::sine;
    float level  = 1.0f;     // 0..1
    float semis  = 0.0f;     // -24..24
    float detune = 0.0f;     // cents
    float spread = 0.0f;     // cents between the oscillator and a detuned twin of itself (0 = no twin)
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

    // the sampler (oscillators set to Sample play the loaded recording)
    float sampleRoot  = 60.0f;     // MIDI note at which the recording plays at its original pitch
    bool  sampleLoop  = true;
    float sampleStart = 0.0f;      // markers as fractions of the whole recording; may be moved at any time
    float sampleEnd   = 1.0f;
    // granular mode for the sampler (see Granular.h)
    bool  grainOn = false;
    float grainSizeMs = 80.0f, grainDensity = 30.0f, grainSpray = 0.2f, grainPitch = 0.0f, grainScan = 1.0f;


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

    // the LFO (wobble): one shape, free or tempo-synced, sent to cutoff / pitch / volume / pulse width
    bool     lfoOn       = false;
    LfoShape lfoShape    = LfoShape::sine;
    float    lfoRateHz   = 2.0f;       // when Sync is Free
    int      lfoSync     = 0;          // 0 Free, else a note length (see lfoSyncBeats)
    bool     lfoRetrigger = false;     // each new (tongued) note restarts the cycle
    float    lfoToCutoff = 0.0f;       // -1..1 -> +/- 5 octaves
    float    lfoToPitch  = 0.0f;       // -1..1 -> +/- 12 semitones
    float    lfoToAmp    = 0.0f;       // 0..1 tremolo depth
    float    lfoToPw     = 0.0f;       // 0..1 -> pulse width swept by up to +/- 0.45
    float    lfoToFm     = 0.0f;       // -1..1 added to the FM amount

    // growl tools: an FM operator (a sine at a ratio of the note) that phase-modulates the oscillators, and grit
    // (drive and wave-folding after the filter). With the Vowel filter these make talking, growling basses.
    float fmAmount = 0.0f;             // 0..1 -> up to 4 radians of phase modulation
    float fmRatio  = 2.0f;             // modulator frequency / note frequency
    float grit     = 0.0f;             // 0..1

    FmParams fm;                       // the four-operator FM bank (see FmBank.h)
    float lfoDelayMs = 0.0f;           // the LFO fades in over this time after each new note (a player's vibrato)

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
        for (auto& player : players) player.prepare (osRate);
        for (auto& f : filters) f.setSampleRate (osRate);
        fmBank.prepare (sr, osRate);
        grainCloud.prepare (osRate);
        reset();
    }

    void reset()
    {
        ampEnv.reset();
        fltEnv.reset();
        for (auto& f : filters) f.reset();
        filterSlots[0] = filterSlots[1] = FilterSlot();
        currentFilter = 0;
        filterFade = 1.0f;
        smoothPrimed = false;
        decimator.reset();
        flanger.reset();
        delay.reset();
        gate = hasPlayed = noteUsesBreath = false;
        dyn = 0.0f;
        breath = 0.0f;
        samplesSinceBreath = 1.0e12;
        provisionalSamples = 0;
        bendTarget = bend = modTarget = mod = brightness = 0.0f;
        pitch = targetPitch = 60.0;
        for (auto& p : phase) p = 0.0;
        for (auto& p : phase2) p = 0.25;
        for (int k = 0; k < numOscs; ++k) { shownWave[k] = previousWave[k] = params.osc[k].wave; waveFade[k] = 1.0f; }
        fmPhase = 0.0;  pmCycles = 0.0;  fmSm = 0.0f;  gritSm = 0.0f;
        fmBank.reset();  lfoFade = 1.0f;
        grainCloud.reset();
        lfoPhase = 0.0;
        modLfoPhase = 0.0;  modLfoOut = 0.0f;  modLfoHeld = 0.0f;  modLfoPrevPhase = 0.0;
        for (auto& l : levelSm) l = 0.0f;
        for (auto& player : players) player.stop();
        primed = false;
        cutoffLog = -1.0f;
        gainSm = -1.0f;
        prevAmp = 0.0f;
    }

    // Each oscillator's drawn wavetable and the sampler's recording are owned elsewhere and must outlive their use here.
    void setWavetable (int osc, const Wavetable* table)  { if (osc >= 0 && osc < numOscs) wavetables[osc] = table; }
    void setSample (const SampleData* newSample)
    {
        if (newSample == sample)
            return;
        sample = newSample;
        // a different recording while a note is held: begin it from its start marker, not at a stale position
        if (ampEnv.isActive())
            for (auto& player : players) player.start (false);
    }

    // ---- performance input (already interpreted by the MIDI router) -------
    // legato = another note was still held: no envelope retrigger, and this is where glide happens.
    void noteOn (int note, float velocity01, bool legato)
    {
        targetPitch = (double) note;
        velocity = std::max (0.0f, std::min (1.0f, velocity01));

        if (! legato)
        {
            const bool wasSilent = ! ampEnv.isActive();
            if (params.glideMode != GlideMode::always || ! hasPlayed)
                pitch = targetPitch;
            ampEnv.noteOn();
            fltEnv.noteOn();
            fmBank.noteOn();
            grainCloud.restart();
            lfoFade = params.lfoDelayMs > 1.0f ? 0.0f : 1.0f;
            for (auto& player : players) player.start (! wasSilent);
            if (params.lfoRetrigger && params.lfoSync == 0)
                modLfoPhase = 0.0;

            const bool recentBreath = samplesSinceBreath < 0.3 * sr;
            noteUsesBreath = params.dynamics == Dynamics::breath
                          || (params.dynamics == Dynamics::automatic && (recentBreath || breathExpected));

            // A breath controller is known but has been quiet: with a fixed velocity the NuRAD sends the
            // note-on before its breath, so wait a moment for it instead of blasting the velocity level.
            // If none comes, this is a keyboard note after all and plays by velocity.
            provisionalSamples = (params.dynamics == Dynamics::automatic && ! recentBreath && breathExpected)
                                    ? (int) (0.012 * sr) : 0;
            gate = true;

            if (wasSilent)
            {
                for (int k = 0; k < numOscs; ++k) { shownWave[k] = previousWave[k] = params.osc[k].wave; waveFade[k] = 1.0f; }
                if (! noteUsesBreath)
                    dyn = velocity;                 // a key press attacks at once rather than swelling in
                for (auto& f : filters)
                    f.reset();                      // no ringing left over from an earlier note
            }
        }
        hasPlayed = true;
    }

    void noteOff()
    {
        gate = false;
        ampEnv.noteOff();
        fltEnv.noteOff();
        fmBank.noteOff();
    }

    void setBreath (float v)
    {
        breath = clamp01 (v);
        samplesSinceBreath = 0.0;
        provisionalSamples = 0;
        if (gate && params.dynamics == Dynamics::automatic)
            noteUsesBreath = true;          // a wind controller is clearly driving this note
    }

    void setPitchBendSemitones (float semis)       { bendTarget = semis; }
    // The host's tempo and position (quarter notes since the song start), for a tempo-synced LFO.
    // Call before render; ppq < 0 = the transport is stopped (the LFO then runs freely at the synced rate).
    void setTempo (double bpm, double ppqAtBlockStart)
    {
        hostBpm = bpm > 1.0 && bpm < 1000.0 ? bpm : 120.0;
        hostPpq = ppqAtBlockStart;
    }
    void setBreathExpected (bool expected)         { breathExpected = expected; }   // a breath source has been identified
    void setMod (float v)                          { modTarget = clamp01 (v); }      // vibrato depth
    void setBrightness (float v)                   { brightness = clamp01 (v); }     // opens the filter further
    // Glide requested by the controller (bite sensor: CC65 on + CC5 amount).
    void setControllerGlide (bool active, float amount01) { ctlGlide = active; ctlGlideAmount = clamp01 (amount01); }

    // ---- status for the UI ---------------------------------------------------
    float currentLevel() const                     { return dyn * ampEnv.current(); }

    // Where the sampler is in the recording (0..1 of the whole sample), or -1 when it is silent.
    float samplePlayhead() const
    {
        if (sample == nullptr || ! ampEnv.isActive())
            return -1.0f;
        for (int k = 0; k < numOscs; ++k)
            if (params.osc[k].on && params.osc[k].wave == Wave::sample)
                return players[k].position01 (*sample);
        return -1.0f;
    }
    bool  isBreathDriven() const                   { return noteUsesBreath; }

    // ---- audio ---------------------------------------------------------------
    void render (float* left, float* right, int numSamples)
    {
        const Params& p = params;
        const float fos = (float) osRate;

        ampEnv.set (p.ampAttack, p.ampDecay, p.ampSustain, p.ampRelease);
        fltEnv.set (p.fltAttack, p.fltDecay, p.fltSustain, p.fltRelease);
        const float breathCoef = onePole (std::max (0.5f, p.breathSmoothMs));
        const float fastCoef   = onePole (1.0f);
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
        // pitch is smoothed in double: in float a long glide stalls short of the note (up to half a semitone)
        const double glideCoef = glideMs > 0.5f ? 1.0 - std::exp (-1.0 / (0.001 * (double) glideMs / 3.0 * sr)) : 1.0;

        // Breath / Velocity chosen by hand apply straight away, even mid-note
        if (p.dynamics == Dynamics::breath)        noteUsesBreath = true;
        else if (p.dynamics == Dynamics::velocity) noteUsesBreath = false;

        // filter on/off or type changes crossfade into a freshly reset second filter (no clicks)
        const FilterSlot wanted { p.filterOn, p.filterType };
        if (! (wanted == filterSlots[currentFilter]))
        {
            previousFilter = currentFilter;
            currentFilter = 1 - currentFilter;
            filters[currentFilter].reset();
            filterSlots[currentFilter] = wanted;
            filterFade = smoothPrimed ? 0.0f : 1.0f;
        }
        const float filterFadeStep = (float) (1.0 / (0.005 * osRate));

        float ratio[numOscs], levelTarget[numOscs], twinUp[numOscs], twinDown[numOscs];
        const float waveFadeStep = (float) (1.0 / (0.006 * osRate));
        for (int k = 0; k < numOscs; ++k)
        {
            if (p.osc[k].wave != shownWave[k])
            {
                previousWave[k] = shownWave[k];
                shownWave[k] = p.osc[k].wave;
                waveFade[k] = ampEnv.isActive() ? 0.0f : 1.0f;
            }
            twinOn[k] = p.osc[k].spread > 0.05f;
            twinUp[k] = std::pow (2.0f, p.osc[k].spread / 2400.0f);
            twinDown[k] = 1.0f / twinUp[k];
            ratio[k] = std::pow (2.0f, (p.osc[k].semis + p.osc[k].detune * 0.01f) / 12.0f);
            levelTarget[k] = p.osc[k].on ? p.osc[k].level : 0.0f;
            if (! primed) levelSm[k] = levelTarget[k];
        }
        primed = true;

        const double lfoInc = p.vibratoRateHz / sr;

        // the modulation LFO: a tempo-synced LFO with a running transport locks to the song position
        const double syncBeats = lfoSyncBeats (p.lfoSync);
        const double modLfoHz = syncBeats > 0.0 ? hostBpm / 60.0 / syncBeats : (double) std::max (0.01f, p.lfoRateHz);
        const double modLfoInc = modLfoHz / sr;
        if (syncBeats > 0.0 && hostPpq >= 0.0)
            modLfoPhase = std::fmod (hostPpq / syncBeats, 1.0);
        const float lfoSlew = onePole (1.5f);       // takes the click out of square / random steps
        const float  cutoffTarget = std::log2 (std::max (16.0f, p.cutoffHz));
        if (cutoffLog < 0.0f) cutoffLog = cutoffTarget;
        if (gainSm < 0.0f)    gainSm = p.gain;
        if (! smoothPrimed)
        {
            btcSm = p.breathToCutoff;  envAmtSm = p.filterEnvAmount;  keySm = p.keyTrack;  brightSm = brightness;
            pwSm = p.pulseWidth;  noiseSm = p.noiseLevel;  resSm = p.resonance;  driveSm = p.drive;
            for (auto& f : filters) f.setCharacter (resSm, driveSm);
            smoothPrimed = true;
        }
        const float maxCutoff = std::min (20000.0f, 0.45f * fos);
        const double sampleRateRatio = sample != nullptr ? sample->sampleRate / osRate : 1.0;

        for (int i = 0; i < numSamples; ++i)
        {
            // ---- control signals, once per output sample ----------------------
            samplesSinceBreath += 1.0;
            if (provisionalSamples > 0 && --provisionalSamples == 0)
                noteUsesBreath = false;             // no breath arrived after the note-on: a key press
            const float ampE = ampEnv.tick();
            const float fltE = fltEnv.tick();

            const float expression = noteUsesBreath ? breath : velocity;
            dyn  += (expression - dyn) * (noteUsesBreath ? breathCoef : fastCoef);
            bend += (bendTarget - bend) * bendCoef;
            mod  += (modTarget - mod) * slowCoef;
            cutoffLog += (cutoffTarget - cutoffLog) * slowCoef;
            gainSm    += (p.gain - gainSm) * slowCoef;
            btcSm     += (p.breathToCutoff - btcSm) * slowCoef;      // modulation amounts glide too:
            envAmtSm  += (p.filterEnvAmount - envAmtSm) * slowCoef;  // automation and macros arrive in
            keySm     += (p.keyTrack - keySm) * slowCoef;            // per-block steps
            brightSm  += (brightness - brightSm) * slowCoef;
            pwSm      += (p.pulseWidth - pwSm) * slowCoef;
            noiseSm   += (p.noiseLevel - noiseSm) * slowCoef;
            gritSm    += (p.grit - gritSm) * slowCoef;
            const float resStep = (p.resonance - resSm) * slowCoef, driveStep = (p.drive - driveSm) * slowCoef;
            if (std::abs (resStep) > 1.0e-6f || std::abs (driveStep) > 1.0e-6f)
            {
                resSm += resStep;
                driveSm += driveStep;
                for (auto& f : filters) f.setCharacter (resSm, driveSm);
            }

            pitch += (targetPitch - pitch) * glideCoef;
            lfoPhase += lfoInc;
            if (lfoPhase >= 1.0) lfoPhase -= 1.0;
            const float vibrato = std::sin ((float) (twoPi * lfoPhase)) * p.vibratoDepth * 0.01f * mod;

            modLfoPhase += modLfoInc;
            if (modLfoPhase >= 1.0) modLfoPhase -= std::floor (modLfoPhase);
            if (lfoFade < 1.0f) lfoFade = std::min (1.0f, lfoFade + 1.0f / (0.001f * std::max (1.0f, p.lfoDelayMs) * (float) sr));
            const float lfo = p.lfoOn ? lfoValue (p.lfoShape) * lfoFade * lfoFade : 0.0f;          // -1..1
            modLfoOut += (lfo - modLfoOut) * lfoSlew;
            const float lfoUni = 0.5f + 0.5f * modLfoOut;                       // 0..1

            const float note = (float) pitch + 12.0f * (float) p.octave + bend + vibrato + modLfoOut * p.lfoToPitch * 12.0f;
            const float freq = 440.0f * std::pow (2.0f, (note - 69.0f) / 12.0f);

            float levelSq = 0.0f;
            double inc[numOscs], incTwin[numOscs];
            for (int k = 0; k < numOscs; ++k)
            {
                levelSm[k] += (levelTarget[k] - levelSm[k]) * slowCoef;
                levelSq += levelSm[k] * levelSm[k];
                const double base = (double) (freq * ratio[k]) / osRate;
                inc[k] = std::min (0.45, twinOn[k] ? base * (double) twinUp[k] : base);
                incTwin[k] = std::min (0.45, base * (double) twinDown[k]);
            }
            const float mixNorm = 1.0f / std::max (1.0f, std::sqrt (levelSq));   // stacking oscillators gets fuller, not just louder

            if (p.lfoOn && p.lfoToPw > 0.0f)
                pwSm = std::max (0.05f, std::min (0.95f, p.pulseWidth + modLfoOut * p.lfoToPw * 0.45f));
            const float tremolo = 1.0f - (p.lfoOn ? p.lfoToAmp : 0.0f) * (1.0f - lfoUni);
            fmSm += (clamp01 (p.fmAmount + modLfoOut * p.lfoToFm) - fmSm) * fastCoef;
            const double fmInc = std::min (0.45, (double) freq * (double) std::max (0.25f, p.fmRatio) / osRate);
            const double fmDepth = (double) fmSm * (4.0 / twoPi);                 // radians -> cycles
            const float gritGain = 1.0f + 4.0f * gritSm, gritNorm = 1.0f / std::tanh (gritGain), foldMix = 0.5f * gritSm;
            bool fmOn = false;
            for (int k = 1; k < numOscs; ++k)
                fmOn = fmOn || (levelSm[k] > 1.0e-4f && (shownWave[k] == Wave::fm || (waveFade[k] < 1.0f && previousWave[k] == Wave::fm)));
            if (fmOn)
            {
                const float pairHz[2] = { freq * ratio[1], freq * ratio[2] };
                fmBank.control (p.fm, pairHz, note, dyn, std::max (0.0f, 1.0f + modLfoOut * p.lfoToFm));
            }
            const float amp = tremolo * ampE * (dyn > 0.0f ? (std::abs (p.breathCurve - 1.0f) < 1.0e-4f ? dyn : std::pow (dyn, p.breathCurve)) : 0.0f);
            const bool  voiceActive = ampEnv.isActive();

            const bool fading = filterFade < 1.0f;
            float g = 0.0f;
            if (voiceActive && (filterSlots[currentFilter].on || (fading && filterSlots[previousFilter].on)))
            {
                const float octaves = btcSm * 7.0f * dyn
                                    + envAmtSm * 6.0f * fltE
                                    + keySm * (note - 60.0f) / 12.0f
                                    + brightSm * 3.0f
                                    + modLfoOut * p.lfoToCutoff * 5.0f;
                const float fc = std::max (16.0f, std::min (maxCutoff, std::pow (2.0f, cutoffLog + octaves)));
                g = std::tan (pi * fc / fos);
            }

            // ---- oscillators + filter + amp, twice per output sample ----------
            float os[2] = { 0.0f, 0.0f };
            if (voiceActive)
            {
                const double samplePitch = sampleRateRatio * std::pow (2.0, (double) (note - p.sampleRoot) / 12.0);
                for (int s = 0; s < 2; ++s)
                {
                    float x = 0.0f;
                    if (fmDepth > 1.0e-6)
                    {
                        fmPhase += fmInc;
                        if (fmPhase >= 1.0) fmPhase -= 1.0;
                        pmCycles = fmDepth * std::sin (twoPi * fmPhase);
                    }
                    else
                        pmCycles = 0.0;
                    if (fmOn)
                        fmBank.tick();
                    for (int k = 0; k < numOscs; ++k)
                    {
                        if (levelSm[k] > 1.0e-4f)
                        {
                            float v = voiceOf (k, shownWave[k], inc[k], incTwin[k], samplePitch * ratio[k]);
                            if (waveFade[k] < 1.0f)                 // a wave or FM switch mid-note crossfades (about 6 ms)
                            {
                                if (shownWave[k] != Wave::sample && previousWave[k] != Wave::sample)
                                    v = voiceOf (k, previousWave[k], inc[k], incTwin[k], 0.0) * (1.0f - waveFade[k]) + v * waveFade[k];
                                waveFade[k] = std::min (1.0f, waveFade[k] + waveFadeStep);
                            }
                            x += levelSm[k] * v;
                        }
                        advance (phase[k], inc[k]);
                        advance (phase2[k], incTwin[k]);
                    }
                    x *= mixNorm;
                    if (noiseSm > 1.0e-5f)
                        x += whiteNoise() * noiseSm * 0.5f;

                    float y = runFilter (currentFilter, x, g);
                    if (filterFade < 1.0f)
                    {
                        const float old = runFilter (previousFilter, x, g);
                        y = old + (y - old) * filterFade;
                        filterFade = std::min (1.0f, filterFade + filterFadeStep);
                    }
                    x = y;
                    if (gritSm > 1.0e-4f)                                     // drive, then fold the tops over
                    {
                        x = std::tanh (gritGain * x) * gritNorm;
                        x += foldMix * (std::sin (1.2f * pi * x) - x);
                    }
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

        for (auto& f : filters) f.flushDenormals();

        if (hostPpq >= 0.0)                         // the next slice of this block continues from here
            hostPpq += (double) numSamples * hostBpm / 60.0 / sr;
    }

private:
    static constexpr float  pi    = 3.14159265358979f;
    static constexpr double twoPi = 6.283185307179586;

    struct FilterSlot
    {
        bool on = false;
        FilterType type = FilterType::ladder24;
        bool operator== (const FilterSlot& o) const   { return on == o.on && (! on || type == o.type); }
    };

    float runFilter (int slot, float x, float g)
    {
        const auto& s = filterSlots[slot];
        return s.on ? filters[slot].process (s.type, x, g) : x;
    }

    static float clamp01 (float v)                 { return std::max (0.0f, std::min (1.0f, v)); }
    float onePole (float ms) const                 { return 1.0f - std::exp (-1.0f / (0.001f * ms * (float) sr)); }
    static void advance (double& ph, double inc)   { ph += inc; if (ph >= 1.0) ph -= 1.0; }

    static float polyBlep (double t, double dt)
    {
        if (t < dt)        { const double x = t / dt;         return (float) (x + x - x * x - 1.0); }
        if (t > 1.0 - dt)  { const double x = (t - 1.0) / dt; return (float) (x * x + x + x + 1.0); }
        return 0.0f;
    }

    // An oscillator with its detuned twin (Spread), when it has one.
    float voiceOf (int k, Wave wave, double inc, double incTwin, double sampleRate)
    {
        const float v = oscillator (k, wave, phase[k], inc, sampleRate);
        if (twinOn[k] && wave != Wave::sample && wave != Wave::fm)
            return 0.7071f * (v + oscillator (k, wave, phase2[k], incTwin, sampleRate));
        return v;
    }

    float oscillator (int k, Wave wave, double phaseNow, double inc, double sampleRate)
    {
        double ph = phaseNow + pmCycles;                 // the FM operator leans on every oscillator's phase
        ph -= std::floor (ph);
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
                const double pw = pwSm;
                double ph2 = ph + 1.0 - pw;
                if (ph2 >= 1.0) ph2 -= 1.0;
                return (ph < pw ? 1.0f : -1.0f) + polyBlep (ph, inc) - polyBlep (ph2, inc)
                     - (float) (2.0 * pw - 1.0);       // keep narrow pulses centred around zero
            }
            case Wave::custom:
                return wavetables[k] != nullptr ? wavetables[k]->lookup (ph, inc) : std::sin ((float) (twoPi * ph));
            case Wave::fm:
                return k > 0 ? fmBank.pair (k - 1) : 0.0f;
            case Wave::sample:
                if (sample == nullptr) return 0.0f;
                if (params.grainOn)
                    return grainCloud.tick (*sample, sampleRate, params.sampleStart, params.sampleEnd, params.grainSizeMs,
                                            params.grainDensity, params.grainSpray, params.grainPitch, params.grainScan);
                return players[k].tick (*sample, sampleRate, params.sampleLoop, params.sampleStart, params.sampleEnd);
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
    VoiceFilter filters[2];
    FilterSlot filterSlots[2];
    int currentFilter = 0, previousFilter = 0;
    float filterFade = 1.0f;
    Decimator2x decimator;
    Flanger flanger;
    PingPongDelay delay;
    const Wavetable* wavetables[numOscs] = { nullptr, nullptr, nullptr };
    SamplePlayer players[numOscs];
    const SampleData* sample = nullptr;

    bool  gate = false, hasPlayed = false, noteUsesBreath = false, primed = false, breathExpected = false;
    int   provisionalSamples = 0;
    float velocity = 1.0f, breath = 0.0f, dyn = 0.0f;
    double samplesSinceBreath = 1.0e12;
    float bendTarget = 0.0f, bend = 0.0f, modTarget = 0.0f, mod = 0.0f, brightness = 0.0f;
    bool  ctlGlide = false;
    float ctlGlideAmount = 0.0f;
    double pitch = 60.0, targetPitch = 60.0;
    double phase[numOscs] = { 0.0, 0.0, 0.0 };
    double lfoPhase = 0.0;
    double modLfoPhase = 0.0, modLfoPrevPhase = 0.0, hostBpm = 120.0, hostPpq = -1.0;
    float  modLfoOut = 0.0f, modLfoHeld = 0.0f;
    uint32_t lfoRng = 0x5eed1234u;

    float lfoValue (LfoShape shape)
    {
        const double ph = modLfoPhase;
        switch (shape)
        {
            case LfoShape::triangle: return (float) (ph < 0.5 ? 4.0 * ph - 1.0 : 3.0 - 4.0 * ph);
            case LfoShape::sawDown:  return (float) (1.0 - 2.0 * ph);
            case LfoShape::sawUp:    return (float) (2.0 * ph - 1.0);
            case LfoShape::square:   return ph < 0.5 ? 1.0f : -1.0f;
            case LfoShape::random:
            {
                if (ph < modLfoPrevPhase)               // a new cycle: a new random level
                {
                    lfoRng = lfoRng * 1664525u + 1013904223u;
                    modLfoHeld = (float) (int32_t) lfoRng * (1.0f / 2147483648.0f);
                }
                modLfoPrevPhase = ph;
                return modLfoHeld;
            }
            case LfoShape::sine:
            default:                 return (float) std::sin (twoPi * ph);
        }
    }
    float levelSm[numOscs] = { 0.0f, 0.0f, 0.0f };
    float cutoffLog = -1.0f, gainSm = -1.0f, prevAmp = 0.0f;
    bool  smoothPrimed = false;
    float btcSm = 0.0f, envAmtSm = 0.0f, keySm = 0.0f, brightSm = 0.0f;
    float pwSm = 0.5f, noiseSm = 0.0f, resSm = 0.0f, driveSm = 0.0f, fmSm = 0.0f, gritSm = 0.0f;
    double fmPhase = 0.0, pmCycles = 0.0;
    double phase2[numOscs] = { 0.25, 0.25, 0.25 };
    Wave shownWave[numOscs] = { Wave::sine, Wave::saw, Wave::square }, previousWave[numOscs] = { Wave::sine, Wave::saw, Wave::square };
    float waveFade[numOscs] = { 1.0f, 1.0f, 1.0f };
    bool twinOn[numOscs] = { false, false, false };
    FmBank fmBank;
    GrainCloud grainCloud;
    float lfoFade = 1.0f;
    uint32_t rng = 0x12345678u;
};

} // namespace skweepy
