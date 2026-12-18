// Skweepy Cheep's engine: a breath-driven synth with up to 8 voices (oscillators 1 and 2 polyphonic, 3 the newest note's).
//   oscillator 1: a wavetable synth (Kiwibird's tables, up to 4 detuned voices); oscillators 2 and 3: sine / triangle / saw /
//   square / hand-drawn wave; + noise; a growl (a sine phase-modulating every oscillator)
//   -> each oscillator through its own filter (24 dB ladder or 12 dB state-variable types; the noise rides with the
//   tongue's) -> amp. Each oscillator has four breakpoint envelopes, each moving one of its cutoff, resonance, pitch,
//   level, growl or (the tongue) wavetable position.
//   -> flanger -> ping-pong delay -> master volume.
// Framework-free so it can be unit-tested without JUCE. The oscillators and filter run 2x oversampled.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "Adsr.h"
#include "Envelope.h"
#include "Effects.h"
#include "Filters.h"
#include "Wavetable.h"
#include "../wt/WtLibrary.h"

namespace skweepy
{

enum class Wave      { sine = 0, triangle, saw, square, custom, wavetable };   // wavetable: oscillator 1 only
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

// Defaults: one plain sine on the first oscillator, filter and effects off (the engine tests build on it). The plug-in
// always sets oscillator 1 to Wave::wavetable and plays its Init sine on oscillator 2.
struct Params
{
    OscParams osc[numOscs] = { { true,  Wave::sine,   1.0f, 0.0f, 0.0f },
                               { false, Wave::saw,    0.7f,   0.0f, 0.0f },
                               { false, Wave::square, 0.7f, -12.0f, 0.0f } };
    float pulseWidth = 0.5f;       // 0.05..0.95
    float noiseLevel = 0.0f;       // 0..1
    int   octave     = 0;          // -3..3

    // oscillator 1, the wavetable synth: one of Kiwibird's tables, scanned by Position, in up to 4 detuned voices
    static constexpr int maxWtVoices = 4;
    int   wtTable    = 0;          // index into wt::Library
    float wtPosition = 0.0f;       // 0..1 through the table's frames (an envelope to Position moves it further)
    int   wtVoices   = 1;          // 1..4
    float wtDetune   = 12.0f;      // cents between the outermost voices


    bool       filterOn   = false;
    FilterType filterType = FilterType::ladder24;
    float cutoffHz        = 1200.0f;   // with no breath / envelope
    float resonance       = 0.2f;
    float drive           = 0.15f;
    float keyTrack        = 0.5f;      // 0..1
    float breathToCutoff  = 0.4f;      // 0..1 -> up to 7 octaves

    // each oscillator's four envelopes: what each moves and how far (-1..1; the shapes are set with setEnvelopes)
    //   cutoff +/- 6 octaves, resonance +/- 100 %, pitch +/- 24 semitones, level (1 = the envelope is the level,
    //   -1 = its inverse), growl +/- 100 %, position (the tongue only) +/- the whole table
    EnvTarget envTarget[numOscs][envsPerOsc] = {};
    float     envAmount[numOscs][envsPerOsc] = {};

    float ampAttack = 3.0f, ampDecay = 200.0f, ampSustain = 1.0f, ampRelease = 80.0f;

    Dynamics dynamics    = Dynamics::automatic;
    float breathCurve    = 1.0f;       // exponent: below 1 = sensitive, above 1 = needs more air
    float breathSmoothMs = 3.0f;       // irons out the 7-bit steps of a breath CC (3 ms keeps the response under 3 ms)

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
    float    lfoToFm     = 0.0f;       // -1..1 added to the growl

    // growl tools: a sine at a ratio of the note that phase-modulates the oscillators (Growl), and grit
    // (drive and wave-folding after the filter). With the Vowel filter these make talking, growling basses.
    float fmAmount = 0.0f;             // Growl, 0..1 -> up to 4 radians of phase modulation
    float fmRatio  = 2.0f;             // modulator frequency / note frequency
    float grit     = 0.0f;             // 0..1

    float lfoDelayMs = 0.0f;           // the LFO fades in over this time after each new note (a player's vibrato)

    bool  flangerOn = false;
    float flangerRate = 0.35f, flangerDepth = 0.6f, flangerFeedback = 0.5f, flangerMix = 0.5f;
    bool  delayOn = false;
    float delayTimeMs = 350.0f, delayFeedback = 0.35f, delayMix = 0.3f;

    float gain = 0.5f;                 // master volume, linear

    // polyphony: with poly on, oscillator 1 (the sampler) and oscillator 2 play every held key, each in its own voice
    // (its own envelopes and filter); the newest key also carries oscillator 3 and the noise. A wind controller (breath)
    // still plays one legato line, as with poly off.
    bool  poly = false;
    // the mod wheel: the on-screen wheel (or CC1, whichever is higher) adds vibrato (vibratoDepth) and these
    float modWheel    = 0.0f;          // 0..1, the on-screen wheel
    float modToLfo    = 0.0f;          // 0..1: how much of the LFO waits for the wheel (1 = none until the wheel is up)
    float modToCutoff = 0.0f;          // -1..1 -> +/- 4 octaves at full wheel
    float modToFm     = 0.0f;          // 0..1 -> adds to the growl at full wheel
};

inline constexpr int maxVoices = 8;

class Engine
{
public:
    Params params;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        osRate = 2.0 * sampleRate;
        (void) wt::Library::get();                 // build the wavetables now, not on the audio thread
        flanger.prepare (sr);
        delay.prepare (sr);
        for (int v = 0; v < maxVoices; ++v)
            voices[v].prepare (sr, osRate, 0x12345678u + 0x9e3779b9u * (uint32_t) v);
        reset();
    }

    void reset()
    {
        for (auto& v : voices) v.reset (params);
        lead = 0;
        smoothPrimed = false;
        decimator.reset();
        flanger.reset();
        delay.reset();
        hasPlayed = false;
        breath = 0.0f;
        samplesSinceBreath = 1.0e12;
        bendTarget = bend = modTarget = mod = brightness = 0.0f;
        lfoFade = 1.0f;
        lfoPhase = 0.0;
        modLfoPhase = 0.0;  modLfoOut = 0.0f;  modLfoHeld = 0.0f;  modLfoPrevPhase = 0.0;
        mapLfoOut = 0.0f;  mapVibrato = 0.0f;
        for (auto& l : levelSm) l = 0.0f;
        primed = false;
        cutoffLog = -1.0f;
        gainSm = -1.0f;
        fmSm = gritSm = 0.0f;
        for (auto& row : envAmtSm) for (auto& a : row) a = 0.0f;
        envPrimed = false;
        now = 0.0;
        stamp = 0;
    }

    // Each oscillator's drawn wavetable is owned elsewhere and must outlive its use here.
    void setWavetable (int osc, const Wavetable* table)  { if (osc >= 0 && osc < numOscs) wavetables[osc] = table; }
    // Each oscillator's envelope shapes, owned elsewhere (nullptr = the standard shape). A new set applies at once,
    // also to notes that are playing (an edit is heard while you hold a note).
    void setEnvelopes (int osc, const EnvSet* set)       { if (osc >= 0 && osc < numOscs) envSets[osc] = set != nullptr ? set : &standardEnvs; }

    // where the newest note is in an envelope (in the shape's time units), -1 when it is not running: the editor's marker
    double envelopePosition (int osc, int env) const
    {
        if (osc < 0 || osc >= numOscs || env < 0 || env >= envsPerOsc) return -1.0;
        const auto& v = voices[lead];
        return v.ampEnv.isActive() ? v.envs[osc][env].position (envSets[osc]->shape[env]) : -1.0;
    }

    // ---- performance input (already interpreted by the MIDI router) -------
    // The router calls both: noteOn / noteOff describe the one melodic line (last-note priority, legato = another
    // note was still held), keyDown / keyUp every key. With poly on and no wind controller, the keys play the voices;
    // otherwise the line does, in voice 1, exactly as a monophonic synth.
    void noteOn (int note, float velocity01, bool legato)
    {
        if (keysPlay())
            return;
        auto& v = voices[0];
        if (lead != 0)
            for (auto& o : voices) if (&o != &v && o.fromKey) o.release (envSets);     // poly notes give way to the line
        lead = 0;
        v.fromKey = false;
        v.note = note;
        v.targetPitch = (double) note;
        v.velocity = clamp01 (velocity01);

        if (! legato)
        {
            const bool wasSilent = ! v.ampEnv.isActive();
            if (params.glideMode != GlideMode::always || ! hasPlayed)
                v.pitch = v.targetPitch;
            startCommon (v, wasSilent);

            const bool recentBreath = samplesSinceBreath < 0.3 * sr;
            v.noteUsesBreath = params.dynamics == Dynamics::breath
                            || (params.dynamics == Dynamics::automatic && (recentBreath || breathExpected));

            // A breath controller is known but has been quiet: with a fixed velocity the NuRAD sends the
            // note-on before its breath, so wait a moment for it instead of blasting the velocity level.
            // If none comes within 12 ms, this is a keyboard note after all and plays by velocity. The wait never delays
            // breath playing (the sound starts when the breath arrives), only a key pressed after a wind controller went quiet.
            v.provisionalSamples = (params.dynamics == Dynamics::automatic && ! recentBreath && breathExpected)
                                      ? (int) (0.012 * sr) : 0;
            v.gate = true;
            if (wasSilent)                          // a key press attacks at once rather than swelling in; a breath note
                v.dyn = v.noteUsesBreath ? std::min (v.dyn, breath) : v.velocity;   // starts from the breath, not a stale level
        }
        hasPlayed = true;
    }

    void noteOff()
    {
        if (! voices[0].fromKey)
            voices[0].release (envSets);
    }

    void keyDown (int note, float velocity01)
    {
        if (! keysPlay())
            return;
        Voice* chosen = nullptr;
        for (auto& v : voices)                                  // the same key again: the same voice
            if (v.fromKey && v.note == note && v.ampEnv.isActive()) { chosen = &v; break; }
        if (chosen == nullptr)
            for (auto& v : voices)
                if (! v.ampEnv.isActive()) { chosen = &v; break; }
        if (chosen == nullptr)                                  // all busy: the oldest released voice, else the oldest
        {
            for (auto& v : voices)
                if (! v.gate && (chosen == nullptr || v.stamp < chosen->stamp)) chosen = &v;
            if (chosen == nullptr)
                for (auto& v : voices)
                    if (chosen == nullptr || v.stamp < chosen->stamp) chosen = &v;
        }
        auto& v = *chosen;

        // portamento: from the newest note when another key is held (a key pressed within 30 ms of the last one
        // belongs to the same chord and does not glide), or after any note with glide set to Always
        bool othersHeld = false;
        for (auto& o : voices)
            othersHeld = othersHeld || (&o != &v && o.gate && now - o.startedAt > 0.03 * sr);
        const bool glide = (params.glideMode == GlideMode::always && hasPlayed) || othersHeld;
        const double from = voices[lead].pitch;

        const bool wasSilent = ! v.ampEnv.isActive();
        v.fromKey = true;
        v.chan = keyChan[note & 127];
        v.bendSm = chanBend[v.chan];
        v.note = note;
        v.targetPitch = (double) note;
        v.pitch = glide ? from : v.targetPitch;
        v.velocity = clamp01 (velocity01);
        startCommon (v, wasSilent);
        v.noteUsesBreath = params.dynamics == Dynamics::breath;
        v.provisionalSamples = 0;
        v.gate = true;
        if (wasSilent && ! v.noteUsesBreath)
            v.dyn = mpePressure && params.dynamics != Dynamics::velocity ? std::min (v.velocity, chanPress[v.chan]) : v.velocity;
        lead = (int) (&v - voices);
        hasPlayed = true;
    }

    void keyUp (int note)
    {
        for (auto& v : voices)
            if (v.fromKey && v.gate && v.note == note)
                v.release (envSets);
    }

    void allNotesOff()
    {
        for (auto& v : voices) v.release (envSets);
    }

    void setBreath (float v)
    {
        breath = clamp01 (v);
        samplesSinceBreath = 0.0;
        for (auto& voice : voices)
        {
            voice.provisionalSamples = 0;
            if (voice.gate && params.dynamics == Dynamics::automatic)
                voice.noteUsesBreath = true;    // a wind controller is clearly driving this note
        }
    }

    void setPitchBendSemitones (float semis)       { bendTarget = semis; }

    // MPE (LinnStrument, Seaboard...): with poly on, each key's voice takes the bend and pressure of its own channel.
    // The processor passes these on from the MIDI router after every message.
    void setMpe (bool perVoice, bool pressure)     { mpePoly = perVoice;  mpePressure = perVoice && pressure; }
    void setKeyChannel (int note, int channel)     { keyChan[note & 127] = (uint8_t) (channel & 15); }
    void setChannelExpression (int channel, float bendSemis, float masterSemis, float pressure)
    {
        chanBend[channel & 15] = bendSemis + masterSemis;  chanPress[channel & 15] = clamp01 (pressure);
    }
    // The host's tempo and position (quarter notes since the song start), for a tempo-synced LFO.
    // Call before render; ppq < 0 = the transport is stopped (the LFO then runs freely at the synced rate).
    void setTempo (double bpm, double ppqAtBlockStart)
    {
        hostBpm = bpm > 1.0 && bpm < 1000.0 ? bpm : 120.0;
        hostPpq = ppqAtBlockStart;
    }
    void setBreathExpected (bool expected)         { breathExpected = expected; }   // a breath source has been identified
    void setMod (float v)                          { modTarget = clamp01 (v); }      // the mod wheel / lip sensor (CC1)
    void setBrightness (float v)                   { brightness = clamp01 (v); }     // opens the filter further
    // Glide requested by the controller (bite sensor: CC65 on + CC5 amount).
    void setControllerGlide (bool active, float amount01) { ctlGlide = active; ctlGlideAmount = clamp01 (amount01); }

    // ---- status for the UI ---------------------------------------------------
    float currentLevel() const
    {
        float l = 0.0f;
        for (auto& v : voices) l = std::max (l, v.dyn * v.ampEnv.current());
        return l;
    }
    bool  isBreathDriven() const                   { return voices[lead].noteUsesBreath; }
    float currentMod() const                       { return mod; }
    int   soundingVoices() const
    {
        int n = 0;
        for (auto& v : voices) n += v.ampEnv.isActive() ? 1 : 0;
        return n;
    }

    // ---- the modulators, for the MAP panel -----------------------------------
    // Where each one stands after the last render, as the sound hears it: the LFO with its delay and the wheel's hold on it,
    // the vibrato as far as the wheel has brought it in (both -1..1), and the newest note's envelopes (0..1; they stay
    // where the note left them).
    float lfoNow() const                           { return mapLfoOut; }
    float vibratoNow() const                       { return mapVibrato; }
    float ampEnvelopeNow() const                   { return voices[lead].ampEnv.current(); }
    float envelopeNow (int osc, int env) const
    {
        return osc >= 0 && osc < numOscs && env >= 0 && env < envsPerOsc ? voices[lead].envs[osc][env].current() : 0.0f;
    }
    // The player mapped the LFO to something: it then runs for the MAP panel with its switch off too (the switch still
    // decides whether the LFO's own knobs, to cutoff, pitch, volume, pulse width and growl, do anything).
    void watchLfo (bool mapped)                    { lfoWatched = mapped; }

    // ---- audio ---------------------------------------------------------------
    void render (float* left, float* right, int numSamples)
    {
        const Params& p = params;
        Ctl c;
        c.fos = (float) osRate;

        for (auto& v : voices)
            v.ampEnv.set (p.ampAttack, p.ampDecay, p.ampSustain, p.ampRelease);
        c.breathCoef = onePole (std::max (0.5f, p.breathSmoothMs));
        c.fastCoef   = onePole (1.0f);
        const float bendCoef = onePole (4.0f);
        c.slowCoef   = onePole (8.0f);

        float glideMs = 0.0f;
        switch (p.glideMode)
        {
            case GlideMode::controller: glideMs = ctlGlide ? p.glideMs * ctlGlideAmount * ctlGlideAmount : 0.0f; break;
            case GlideMode::legato:
            case GlideMode::always:
            default:                    glideMs = p.glideMs; break;
        }
        // portamento on keys in controller mode follows the Glide knob (there is no bite sensor on a keyboard)
        float keyGlideMs = p.glideMode == GlideMode::controller ? (ctlGlide ? glideMs : 0.0f) : glideMs;
        // pitch is smoothed in double: in float a long glide stalls short of the note (up to half a semitone)
        c.glideCoef    = glideMs > 0.5f ? 1.0 - std::exp (-1.0 / (0.001 * (double) glideMs / 3.0 * sr)) : 1.0;
        c.keyGlideCoef = keyGlideMs > 0.5f ? 1.0 - std::exp (-1.0 / (0.001 * (double) keyGlideMs / 3.0 * sr)) : 1.0;

        // Breath / Velocity chosen by hand apply straight away, even mid-note
        for (auto& v : voices)
        {
            if (p.dynamics == Dynamics::breath)        v.noteUsesBreath = true;
            else if (p.dynamics == Dynamics::velocity) v.noteUsesBreath = false;
        }

        // filter on/off or type changes crossfade into a freshly reset second filter (no clicks)
        const FilterSlot wanted { p.filterOn, p.filterType };
        for (auto& v : voices) v.checkFilter (wanted, smoothPrimed);
        c.filterFadeStep = (float) (1.0 / (0.005 * osRate));

        c.waveFadeStep = (float) (1.0 / (0.006 * osRate));
        float levelTarget[numOscs];
        for (int k = 0; k < numOscs; ++k)
        {
            c.twinOn[k] = p.osc[k].spread > 0.05f;
            c.twinUp[k] = std::pow (2.0f, p.osc[k].spread / 2400.0f);
            c.twinDown[k] = 1.0f / c.twinUp[k];
            c.ratio[k] = std::pow (2.0f, (p.osc[k].semis + p.osc[k].detune * 0.01f) / 12.0f);
            levelTarget[k] = p.osc[k].on ? p.osc[k].level : 0.0f;
            if (! primed) levelSm[k] = levelTarget[k];
        }
        // the newest voice carries everything; with poly on, the others carry oscillators 1 and 2 only
        for (int vi = 0; vi < maxVoices; ++vi)
        {
            auto& v = voices[vi];
            const bool isLead = vi == lead;
            for (int k = 0; k < numOscs; ++k)
                v.levelTarget[k] = (isLead || k < 2) ? levelTarget[k] : 0.0f;
            v.noiseTarget = isLead ? 1.0f : 0.0f;
            v.checkWaves (p, ! primed);
            if (! primed) for (int k = 0; k < numOscs; ++k) v.levelSm[k] = v.levelTarget[k];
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
            btcSm = p.breathToCutoff;  keySm = p.keyTrack;  brightSm = brightness;
            pwSm = p.pulseWidth;  noiseSm = p.noiseLevel;  resSm = p.resonance;  driveSm = p.drive;
            for (auto& v : voices) for (auto& r : v.filterRes) r = -1.0f;
            smoothPrimed = true;
        }
        c.maxCutoff = std::min (20000.0f, 0.45f * c.fos);
        c.table = &wt::Library::get().table (p.wtTable);
        c.wtPos = p.wtPosition;
        c.wtVoices = std::max (1, std::min (Params::maxWtVoices, p.wtVoices));
        for (int u = 0; u < c.wtVoices; ++u)                       // the voices spread evenly across the detune, the gain kept steady
        {
            const float spreadPos = c.wtVoices > 1 ? (float) u / (float) (c.wtVoices - 1) - 0.5f : 0.0f;
            c.wtRatio[u] = std::pow (2.0f, spreadPos * p.wtDetune / 1200.0f);
        }
        c.wtGain = 1.26f / std::sqrt ((float) c.wtVoices);   // +2 dB: the tables are level-matched a little below a plain wave
        c.wavetables = wavetables;
        c.osRate = osRate;

        // the envelopes: shapes, targets, time steps (seconds, or quarter notes at the host tempo)
        c.envStep[0] = 1.0 / sr;
        c.envStep[1] = hostBpm / 60.0 / sr;
        c.envSmooth = onePole (0.7f);
        c.envAnyGrowl = false;
        for (int k = 0; k < numOscs; ++k)
        {
            c.envs[k] = envSets[k];
            for (int e = 0; e < envsPerOsc; ++e)
            {
                c.envTarget[k][e] = p.envTarget[k][e];
                if (! envPrimed) envAmtSm[k][e] = p.envAmount[k][e];
                c.envAnyGrowl = c.envAnyGrowl || (p.envTarget[k][e] == EnvTarget::growl && std::abs (p.envAmount[k][e]) > 1.0e-4f);
            }
        }
        envPrimed = true;

        for (int i = 0; i < numSamples; ++i)
        {
            // ---- control signals shared by every voice, once per output sample ----
            samplesSinceBreath += 1.0;
            bend += (bendTarget - bend) * bendCoef;
            mod  += (std::max (modTarget, clamp01 (p.modWheel)) - mod) * c.slowCoef;
            cutoffLog += (cutoffTarget - cutoffLog) * c.slowCoef;
            gainSm    += (p.gain - gainSm) * c.slowCoef;
            btcSm     += (p.breathToCutoff - btcSm) * c.slowCoef;      // modulation amounts glide too:
            keySm     += (p.keyTrack - keySm) * c.slowCoef;            // automation and macros arrive in per-block steps
            for (int k = 0; k < numOscs; ++k)
                for (int e = 0; e < envsPerOsc; ++e)
                {
                    envAmtSm[k][e] += (p.envAmount[k][e] - envAmtSm[k][e]) * c.slowCoef;
                    c.envAmt[k][e] = envAmtSm[k][e];
                }
            brightSm  += (brightness - brightSm) * c.slowCoef;
            pwSm      += (p.pulseWidth - pwSm) * c.slowCoef;
            noiseSm   += (p.noiseLevel - noiseSm) * c.slowCoef;
            gritSm    += (p.grit - gritSm) * c.slowCoef;
            const float resStep = (p.resonance - resSm) * c.slowCoef, driveStep = (p.drive - driveSm) * c.slowCoef;
            if (std::abs (resStep) > 1.0e-6f || std::abs (driveStep) > 1.0e-6f)
            {
                resSm += resStep;
                driveSm += driveStep;
                c.characterChanged = true;
            }
            c.res = resSm;  c.drive = driveSm;

            lfoPhase += lfoInc;
            if (lfoPhase >= 1.0) lfoPhase -= 1.0;
            const float vibratoWave = std::sin ((float) (twoPi * lfoPhase));
            const float vibrato = vibratoWave * p.vibratoDepth * 0.01f * mod;
            mapVibrato = vibratoWave * mod;

            modLfoPhase += modLfoInc;
            if (modLfoPhase >= 1.0) modLfoPhase -= std::floor (modLfoPhase);
            if (lfoFade < 1.0f) lfoFade = std::min (1.0f, lfoFade + 1.0f / (0.001f * std::max (1.0f, p.lfoDelayMs) * (float) sr));
            const float wheelLfo = 1.0f - clamp01 (p.modToLfo) * (1.0f - mod);    // the wheel brings the LFO in
            const float lfoWave = (p.lfoOn || lfoWatched) ? lfoValue (p.lfoShape) * lfoFade * lfoFade * wheelLfo : 0.0f;   // -1..1
            const float lfo = p.lfoOn ? lfoWave : 0.0f;
            modLfoOut += (lfo - modLfoOut) * lfoSlew;
            mapLfoOut += (lfoWave - mapLfoOut) * lfoSlew;
            const float lfoUni = 0.5f + 0.5f * modLfoOut;                       // 0..1

            c.pitchOffset = 12.0f * (float) p.octave + bend + vibrato + modLfoOut * p.lfoToPitch * 12.0f;
            c.lineBend = bend;  c.bendCoef = bendCoef;
            c.perVoice = mpePoly && p.poly;  c.perVoicePressure = c.perVoice && mpePressure && p.dynamics != Dynamics::velocity;
            c.chanBend = chanBend;  c.chanPress = chanPress;

            float levelSq = 0.0f;
            for (int k = 0; k < numOscs; ++k)
            {
                levelSm[k] += (levelTarget[k] - levelSm[k]) * c.slowCoef;
                levelSq += levelSm[k] * levelSm[k];
            }
            c.mixNorm = 1.0f / std::max (1.0f, std::sqrt (levelSq));   // stacking oscillators gets fuller, not just louder

            if (p.lfoOn && p.lfoToPw > 0.0f)
                pwSm = std::max (0.05f, std::min (0.95f, p.pulseWidth + modLfoOut * p.lfoToPw * 0.45f));
            c.pw = pwSm;
            c.tremolo = 1.0f - (p.lfoOn ? p.lfoToAmp : 0.0f) * (1.0f - lfoUni);
            const float wheelFm = mod * clamp01 (p.modToFm);
            fmSm += (clamp01 (p.fmAmount + modLfoOut * p.lfoToFm + wheelFm) - fmSm) * c.fastCoef;
            c.fmSm = fmSm;
            c.fmDepth = (double) fmSm * (4.0 / twoPi);                 // radians -> cycles
            c.fmRatio = std::max (0.25f, p.fmRatio);
            c.gritSm = gritSm;
            c.gritGain = 1.0f + 4.0f * gritSm;  c.gritNorm = 1.0f / std::tanh (c.gritGain);  c.foldMix = 0.5f * gritSm;
            c.noise = noiseSm;
            c.breath = breath;
            c.cutoffLog = cutoffLog;
            c.btc = btcSm;  c.key = keySm;
            c.extraOctaves = brightSm * 3.0f + modLfoOut * p.lfoToCutoff * 5.0f + mod * p.modToCutoff * 4.0f;

            float os[2] = { 0.0f, 0.0f };
            for (auto& v : voices)
                v.tick (p, c, os);
            c.characterChanged = false;
            const float voice = decimator.process (os[0], os[1]);

            // ---- effects and master volume -------------------------------------
            float l = voice, r = voice;
            flanger.process (voice, l, r, p.flangerOn, p.flangerRate, p.flangerDepth, p.flangerFeedback, p.flangerMix);
            delay.process (l, r, p.delayOn, p.delayTimeMs, p.delayFeedback, p.delayMix);
            left[i]  = softLimit (l * gainSm);
            right[i] = softLimit (r * gainSm);
        }

        for (auto& v : voices) v.flushDenormals();
        now += (double) numSamples;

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

    // what every voice needs from the engine for one output sample
    struct Ctl
    {
        float fos = 88200.0f, maxCutoff = 20000.0f;
        double osRate = 88200.0;
        const wt::Table* table = nullptr;                          // oscillator 1's wavetable
        float wtPos = 0.0f, wtGain = 1.0f, wtRatio[Params::maxWtVoices] = { 1.0f, 1.0f, 1.0f, 1.0f };
        int   wtVoices = 1;
        const Wavetable* const* wavetables = nullptr;
        float breathCoef = 1.0f, fastCoef = 1.0f, slowCoef = 1.0f, waveFadeStep = 1.0f, filterFadeStep = 1.0f;
        double glideCoef = 1.0, keyGlideCoef = 1.0;
        float ratio[numOscs] = {}, twinUp[numOscs] = {}, twinDown[numOscs] = {};
        bool  twinOn[numOscs] = {};
        float pitchOffset = 0.0f, mixNorm = 1.0f, pw = 0.5f, tremolo = 1.0f;
        float lineBend = 0.0f, bendCoef = 1.0f;                    // MPE: what a key's voice swaps for its own channel's bend
        bool  perVoice = false, perVoicePressure = false;
        const float* chanBend = nullptr;  const float* chanPress = nullptr;
        double fmDepth = 0.0;
        float fmRatio = 2.0f, fmSm = 0.0f;
        float gritSm = 0.0f, gritGain = 1.0f, gritNorm = 1.0f, foldMix = 0.0f, noise = 0.0f, breath = 0.0f;
        float cutoffLog = 10.0f, btc = 0.0f, key = 0.0f, extraOctaves = 0.0f;
        float res = 0.2f, drive = 0.15f;
        bool  characterChanged = false;
        const EnvSet* envs[numOscs] = {};
        EnvTarget envTarget[numOscs][envsPerOsc] = {};
        float envAmt[numOscs][envsPerOsc] = {};
        double envStep[2] = { 1.0 / 44100.0, 2.0 / 44100.0 };
        float envSmooth = 1.0f;
        bool  envAnyGrowl = false;
    };

    // One voice: its own pitch, envelopes, oscillators (oscillator 1's wavetable voices too) and a filter per oscillator.
    struct Voice
    {
        Adsr ampEnv;
        EnvRunner envs[numOscs][envsPerOsc];
        VoiceFilter filters[numOscs][2];                 // per oscillator: the current and the previous filter type
        float filterRes[numOscs] = { -1.0f, -1.0f, -1.0f };
        FilterSlot filterSlots[2];
        int currentFilter = 0, previousFilter = 0;
        float filterFade = 1.0f;
        uint32_t wtPhase[Params::maxWtVoices] = {};
        wt::Table::Pick wtPick;
        int wtMip = 0;

        bool  gate = false, noteUsesBreath = false, fromKey = false;
        int   note = 60, provisionalSamples = 0, chan = 0;
        float bendSm = 0.0f;
        uint64_t stamp = 0;
        double startedAt = -1.0e12;
        float velocity = 1.0f, dyn = 0.0f, prevAmp = 0.0f;
        double pitch = 60.0, targetPitch = 60.0;
        double phase[numOscs] = { 0.0, 0.0, 0.0 }, phase2[numOscs] = { 0.25, 0.25, 0.25 };
        double fmPhase = 0.0, pmCycles = 0.0;
        float levelSm[numOscs] = { 0.0f, 0.0f, 0.0f }, levelTarget[numOscs] = { 0.0f, 0.0f, 0.0f };
        float noiseSm = 1.0f, noiseTarget = 1.0f;
        Wave shownWave[numOscs] = { Wave::sine, Wave::saw, Wave::square }, previousWave[numOscs] = { Wave::sine, Wave::saw, Wave::square };
        float waveFade[numOscs] = { 1.0f, 1.0f, 1.0f };
        uint32_t rng = 0x12345678u;

        void prepare (double sr, double osRate, uint32_t seed)
        {
            ampEnv.setSampleRate (sr);
            for (auto& pair : filters) for (auto& f : pair) f.setSampleRate (osRate);
            rng = seed;
        }

        void reset (const Params& p)
        {
            ampEnv.reset();
            for (auto& row : envs) for (auto& e : row) e.reset();
            for (auto& pair : filters) for (auto& f : pair) f.reset();
            for (auto& r : filterRes) r = -1.0f;
            filterSlots[0] = filterSlots[1] = FilterSlot();
            currentFilter = 0;
            filterFade = 1.0f;
            gate = noteUsesBreath = fromKey = false;
            dyn = 0.0f;
            provisionalSamples = 0;
            pitch = targetPitch = 60.0;
            for (auto& ph : phase) ph = 0.0;
            for (auto& ph : phase2) ph = 0.25;
            for (int k = 0; k < numOscs; ++k) { shownWave[k] = previousWave[k] = p.osc[k].wave; waveFade[k] = 1.0f; levelSm[k] = 0.0f; }
            fmPhase = 0.0;  pmCycles = 0.0;
            resetWtPhases();
            prevAmp = 0.0f;
            noiseSm = noiseTarget = 1.0f;
            stamp = 0;
            startedAt = -1.0e12;
        }

        void release (const EnvSet* const* sets)
        {
            gate = false;
            ampEnv.noteOff();
            for (int k = 0; k < numOscs; ++k)
                for (int e = 0; e < envsPerOsc; ++e)
                    envs[k][e].noteOff (sets[k]->shape[e]);
        }

        // the wavetable voices start a quarter cycle apart, so they never all line up into one loud click
        void resetWtPhases()                          { for (int u = 0; u < Params::maxWtVoices; ++u) wtPhase[u] = wt::toPhase (0.25 * u + 0.07 * u * u); }

        void setCharacter (int k, float res, float drive)
        {
            filterRes[k] = res;
            for (auto& f : filters[k]) f.setCharacter (res, drive);
        }
        void flushDenormals()                         { for (auto& pair : filters) for (auto& f : pair) f.flushDenormals(); }

        void checkFilter (const FilterSlot& wanted, bool crossfade)
        {
            if (! (wanted == filterSlots[currentFilter]))
            {
                previousFilter = currentFilter;
                currentFilter = 1 - currentFilter;
                for (auto& pair : filters) pair[currentFilter].reset();
                filterSlots[currentFilter] = wanted;
                filterFade = crossfade ? 0.0f : 1.0f;
            }
        }

        void checkWaves (const Params& p, bool first)
        {
            for (int k = 0; k < numOscs; ++k)
                if (p.osc[k].wave != shownWave[k])
                {
                    previousWave[k] = shownWave[k];
                    shownWave[k] = p.osc[k].wave;
                    waveFade[k] = (! first && ampEnv.isActive()) ? 0.0f : 1.0f;
                }
        }

        float runFilter (int k, int slot, float x, float g)
        {
            const auto& s = filterSlots[slot];
            return s.on ? filters[k][slot].process (s.type, x, g) : x;
        }

        float whiteNoise()
        {
            rng = rng * 1664525u + 1013904223u;
            return (float) (int32_t) rng * (1.0f / 2147483648.0f);
        }

        static float polyBlep (double t, double dt)
        {
            if (t < dt)        { const double x = t / dt;         return (float) (x + x - x * x - 1.0); }
            if (t > 1.0 - dt)  { const double x = (t - 1.0) / dt; return (float) (x * x + x + x + 1.0); }
            return 0.0f;
        }
        static void advance (double& ph, double inc)   { ph += inc; if (ph >= 1.0) ph -= 1.0; }

        float oscillator (const Ctl& c, int k, Wave wave, double phaseNow, double inc)
        {
            double ph = phaseNow + pmCycles;                 // the growl leans on every oscillator's phase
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
                    const double pw = c.pw;
                    double ph2 = ph + 1.0 - pw;
                    if (ph2 >= 1.0) ph2 -= 1.0;
                    return (ph < pw ? 1.0f : -1.0f) + polyBlep (ph, inc) - polyBlep (ph2, inc)
                         - (float) (2.0 * pw - 1.0);       // keep narrow pulses centred around zero
                }
                case Wave::custom:
                    return c.wavetables[k] != nullptr ? c.wavetables[k]->lookup (ph, inc) : std::sin ((float) (twoPi * ph));
                case Wave::wavetable:
                {
                    if (c.table == nullptr) return 0.0f;
                    const uint32_t pm = wt::toPhase (pmCycles - std::floor (pmCycles));   // the growl FM leans on these voices too
                    float sum = 0.0f;
                    for (int u = 0; u < c.wtVoices; ++u)
                        sum += c.table->read (wtPick, wtPhase[u] + pm, wtMip);
                    return sum * c.wtGain;
                }
                default:
                    return 0.0f;
            }
        }

        // An oscillator with its detuned twin (Spread), when it has one.
        float voiceOf (const Ctl& c, int k, Wave wave, double inc, double incTwin)
        {
            const float v = oscillator (c, k, wave, phase[k], inc);
            if (c.twinOn[k] && wave != Wave::wavetable)
                return 0.7071f * (v + oscillator (c, k, wave, phase2[k], incTwin));
            return v;
        }

        void tick (const Params& p, const Ctl& c, float os[2])
        {
            if (provisionalSamples > 0 && --provisionalSamples == 0)
                noteUsesBreath = false;             // no breath arrived after the note-on: a key press
            const float ampE = ampEnv.tick();

            const bool own = c.perVoice && fromKey;                 // an MPE key: its own channel's pressure and bend
            const bool pressed = own && c.perVoicePressure;
            const float expression = pressed ? c.chanPress[chan] : noteUsesBreath ? c.breath : velocity;
            dyn  += (expression - dyn) * (pressed || noteUsesBreath ? c.breathCoef : c.fastCoef);
            if (own) bendSm += (c.chanBend[chan] - bendSm) * c.bendCoef;
            pitch += (targetPitch - pitch) * (fromKey ? c.keyGlideCoef : c.glideCoef);
            noiseSm += (noiseTarget - noiseSm) * c.slowCoef;

            const bool active = ampEnv.isActive();
            for (int k = 0; k < numOscs; ++k)
                levelSm[k] += (levelTarget[k] - levelSm[k]) * c.slowCoef;
            if (! active)
            {
                prevAmp = 0.0f;
                return;
            }

            // ---- the envelopes: what each oscillator's four move this sample ----
            float cutMod[numOscs] = {}, resMod[numOscs] = {}, semiMod[numOscs] = {}, growlMod[numOscs] = {}, levelMul[numOscs] = { 1.0f, 1.0f, 1.0f };
            float posMod = 0.0f;
            for (int k = 0; k < numOscs; ++k)
            {
                const EnvSet& set = *c.envs[k];
                for (int e = 0; e < envsPerOsc; ++e)
                {
                    const auto& shape = set.shape[e];
                    const float v = envs[k][e].tick (shape, set.k[e], c.envStep[shape.sync ? 1 : 0], c.envSmooth);
                    const float a = c.envAmt[k][e];
                    switch (c.envTarget[k][e])
                    {
                        case EnvTarget::cutoff:    cutMod[k]   += a * 6.0f * v;  break;
                        case EnvTarget::resonance: resMod[k]   += a * v;         break;
                        case EnvTarget::pitch:     semiMod[k]  += a * 24.0f * v; break;
                        case EnvTarget::growl:     growlMod[k] += a * v;         break;
                        case EnvTarget::position:  if (k == 0) posMod += a * v;  break;
                        case EnvTarget::level:     levelMul[k] *= a >= 0.0f ? 1.0f - a * (1.0f - v) : 1.0f + a * v;  break;
                        case EnvTarget::off:
                        default:                   break;
                    }
                }
                const float res = std::max (0.0f, std::min (1.0f, c.res + resMod[k]));
                if (c.characterChanged || std::abs (res - filterRes[k]) > 1.0e-4f)
                    setCharacter (k, res, c.drive);
            }

            const float played = (float) pitch + c.pitchOffset + (own ? bendSm - c.lineBend : 0.0f);
            const float freq = 440.0f * std::pow (2.0f, (played - 69.0f) / 12.0f);

            double inc[numOscs], incTwin[numOscs];
            for (int k = 0; k < numOscs; ++k)
            {
                double base = (double) (freq * c.ratio[k]) / c.osRate;
                if (std::abs (semiMod[k]) > 1.0e-6f)
                    base *= (double) std::exp2 (semiMod[k] / 12.0f);
                inc[k] = std::min (0.45, c.twinOn[k] ? base * (double) c.twinUp[k] : base);
                incTwin[k] = std::min (0.45, base * (double) c.twinDown[k]);
            }
            const double fmInc = std::min (0.45, (double) freq * (double) c.fmRatio / c.osRate);
            const float amp = c.tremolo * ampE * (dyn > 0.0f ? (std::abs (p.breathCurve - 1.0f) < 1.0e-4f ? dyn : std::pow (dyn, p.breathCurve)) : 0.0f);

            // the growl's depth for each oscillator (cycles): the knob, the LFO and wheel, plus its envelopes
            double growl[numOscs];
            bool anyGrowl = false;
            for (int k = 0; k < numOscs; ++k)
            {
                growl[k] = c.envAnyGrowl ? (double) std::max (0.0f, std::min (1.0f, c.fmSm + growlMod[k])) * (4.0 / twoPi) : c.fmDepth;
                anyGrowl = anyGrowl || growl[k] > 1.0e-6;
            }

            // each oscillator's filter (the noise goes through the tongue's)
            const bool fading = filterFade < 1.0f;
            const bool filtering = filterSlots[currentFilter].on || (fading && filterSlots[previousFilter].on);
            const float noiseAmount = c.noise * noiseSm;
            bool sounding[numOscs];
            float g[numOscs] = {};
            for (int k = 0; k < numOscs; ++k)
            {
                sounding[k] = levelSm[k] > 1.0e-4f || (k == 0 && noiseAmount > 1.0e-5f);
                if (filtering && sounding[k])
                {
                    const float octaves = c.btc * 7.0f * dyn
                                        + cutMod[k]
                                        + c.key * (played - 60.0f) / 12.0f
                                        + c.extraOctaves;
                    const float fc = std::max (16.0f, std::min (c.maxCutoff, std::exp2 (c.cutoffLog + octaves)));
                    g[k] = std::tan (pi * fc / c.fos);
                }
            }

            // ---- oscillators + filters + amp, twice per output sample ----------
            const bool wtOn = levelSm[0] > 1.0e-4f && (shownWave[0] == Wave::wavetable || (waveFade[0] < 1.0f && previousWave[0] == Wave::wavetable));
            uint32_t wtStep[Params::maxWtVoices] = {};
            if (wtOn && c.table != nullptr)
            {
                const float pos = std::max (0.0f, std::min (1.0f, c.wtPos + posMod));
                wtPick = c.table->pick (pos);
                wtMip = wt::Table::mipFor ((float) (inc[0] * c.wtRatio[c.wtVoices - 1]));
                for (int u = 0; u < c.wtVoices; ++u) wtStep[u] = wt::toPhase (std::min (0.45, inc[0] * (double) c.wtRatio[u]));
            }
            for (int s = 0; s < 2; ++s)
            {
                double growlWave = 0.0;
                if (anyGrowl)
                {
                    fmPhase += fmInc;
                    if (fmPhase >= 1.0) fmPhase -= 1.0;
                    growlWave = std::sin (twoPi * fmPhase);
                }
                const float noiseNow = noiseAmount > 1.0e-5f ? whiteNoise() * noiseAmount * 0.5f : 0.0f;
                float x = 0.0f;
                for (int k = 0; k < numOscs; ++k)
                {
                    if (sounding[k])
                    {
                        float v = 0.0f;
                        if (levelSm[k] > 1.0e-4f)
                        {
                            pmCycles = growl[k] * growlWave;
                            v = voiceOf (c, k, shownWave[k], inc[k], incTwin[k]);
                            if (waveFade[k] < 1.0f)                 // a wave switch mid-note crossfades (about 6 ms)
                            {
                                v = voiceOf (c, k, previousWave[k], inc[k], incTwin[k]) * (1.0f - waveFade[k]) + v * waveFade[k];
                                waveFade[k] = std::min (1.0f, waveFade[k] + c.waveFadeStep);
                            }
                            v *= levelSm[k] * levelMul[k] * c.mixNorm;
                        }
                        if (k == 0)
                            v += noiseNow;

                        float y = runFilter (k, currentFilter, v, g[k]);
                        if (fading)
                        {
                            const float old = runFilter (k, previousFilter, v, g[k]);
                            y = old + (y - old) * filterFade;
                        }
                        x += y;
                    }
                    advance (phase[k], inc[k]);
                    advance (phase2[k], incTwin[k]);
                }
                if (fading)
                    filterFade = std::min (1.0f, filterFade + c.filterFadeStep);
                if (wtOn)
                    for (int u = 0; u < c.wtVoices; ++u) wtPhase[u] += wtStep[u];

                if (c.gritSm > 1.0e-4f)                                     // drive, then fold the tops over
                {
                    x = std::tanh (c.gritGain * x) * c.gritNorm;
                    x += c.foldMix * (std::sin (1.2f * pi * x) - x);
                }
                os[s] += x * (prevAmp + (amp - prevAmp) * (s == 0 ? 0.5f : 1.0f));
            }
            prevAmp = amp;
        }
    };

    // the parts of a note's start that the line and the keys share
    void startCommon (Voice& v, bool wasSilent)
    {
        v.ampEnv.noteOn();
        for (int k = 0; k < numOscs; ++k)
            for (int e = 0; e < envsPerOsc; ++e)
                v.envs[k][e].noteOn (envSets[k]->shape[e]);
        for (auto& r : v.filterRes) r = -1.0f;          // resonance and drive may have changed while it was quiet
        lfoFade = params.lfoDelayMs > 1.0f ? 0.0f : 1.0f;
        if (params.lfoRetrigger && params.lfoSync == 0)
            modLfoPhase = 0.0;
        v.stamp = ++stamp;
        v.startedAt = now;
        if (wasSilent)
        {
            for (int k = 0; k < numOscs; ++k) { v.shownWave[k] = v.previousWave[k] = params.osc[k].wave; v.waveFade[k] = 1.0f; }
            for (auto& pair : v.filters)
                for (auto& f : pair)
                    f.reset();                  // no ringing left over from an earlier note
            v.resetWtPhases();
            for (int k = 0; k < numOscs; ++k) v.levelSm[k] = v.levelTarget[k];
            v.noiseSm = v.noiseTarget;
        }
    }

    // the keys play the voices: poly on, and no wind controller in charge
    bool keysPlay() const
    {
        if (! params.poly) return false;
        if (mpePoly) return true;                                  // one channel per key: the keys play the voices, each with its own expression
        if (params.dynamics == Dynamics::breath) return false;
        if (params.dynamics == Dynamics::automatic && (breathExpected || samplesSinceBreath < 0.3 * sr)) return false;
        return true;
    }

    static float clamp01 (float v)                 { return std::max (0.0f, std::min (1.0f, v)); }
    float onePole (float ms) const                 { return 1.0f - std::exp (-1.0f / (0.001f * ms * (float) sr)); }

    double sr = 44100.0, osRate = 88200.0;

    Voice voices[maxVoices];
    int lead = 0;
    Decimator2x decimator;
    Flanger flanger;
    PingPongDelay delay;
    const Wavetable* wavetables[numOscs] = { nullptr, nullptr, nullptr };
    EnvSet standardEnvs = [] { EnvSet e; for (auto& sh : e.shape) sh = EnvShape::standard(); e.prepare(); return e; }();
    const EnvSet* envSets[numOscs] = { &standardEnvs, &standardEnvs, &standardEnvs };

    bool  hasPlayed = false, primed = false, breathExpected = false;
    float breath = 0.0f;
    double samplesSinceBreath = 1.0e12, now = 0.0;
    uint64_t stamp = 0;
    float bendTarget = 0.0f, bend = 0.0f, modTarget = 0.0f, mod = 0.0f, brightness = 0.0f;
    float chanBend[16] = {}, chanPress[16] = {};
    uint8_t keyChan[128] = {};
    bool mpePoly = false, mpePressure = false;
    bool  ctlGlide = false;
    float ctlGlideAmount = 0.0f;
    double lfoPhase = 0.0;
    double modLfoPhase = 0.0, modLfoPrevPhase = 0.0, hostBpm = 120.0, hostPpq = -1.0;
    float  modLfoOut = 0.0f, modLfoHeld = 0.0f;
    float  mapLfoOut = 0.0f, mapVibrato = 0.0f;    // what the MAP panel is told: the LFO (also with its switch off, while mapped) and the vibrato
    bool   lfoWatched = false;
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
    float cutoffLog = -1.0f, gainSm = -1.0f;
    bool  smoothPrimed = false;
    float envAmtSm[numOscs][envsPerOsc] = {};
    bool  envPrimed = false;
    float btcSm = 0.0f, keySm = 0.0f, brightSm = 0.0f;
    float pwSm = 0.5f, noiseSm = 0.0f, resSm = 0.0f, driveSm = 0.0f, fmSm = 0.0f, gritSm = 0.0f;
    float lfoFade = 1.0f;
};

} // namespace skweepy
