// Magpipes: the sound engine. Up to sixteen voices; each is eight wavetable oscillators (ten ways of reading a table, unison of up to
// eight with chords), two phase-modulation oscillators, two noises, three insert effects, a filter and feedback, in one of six
// set orders or patched freely. Eight modulators, three performers, four trackers and sixteen macros go to anything through a 32-row matrix.
// Everything runs at twice the sample rate and comes down through a half-band filter. Plain C++; nothing is allocated while playing.
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

#include "../dsp/Effects.h"
#include "StarDsp.h"
#include "StarFx.h"
#include "StarParams.h"
#include "StarTables.h"

namespace skweepy::star
{

namespace detail
{
    using dsp::clamp01;  using dsp::clampf;  using dsp::sinC;  using dsp::tanhA;
    inline uint32_t u32 (float cycles)           { return (uint32_t) (int64_t) ((double) cycles * 4294967296.0); }
    inline float noteHz (float note)             { return 440.0f * std::exp2 ((note - 69.0f) * (1.0f / 12.0f)); }
    inline float softLimit (float x)             { const float a = std::abs (x); return a < 0.8f ? x : std::copysign (0.8f + 0.2f * tanhA ((a - 0.8f) * 5.0f), x); }
    inline float bow (float x, float c)          { return x * (1.0f - c) + c * x * x * x; }             // 0..1 > 0..1, more curved with c
    inline float bow4 (float x, float c)         { const float x2 = x * x; return x * (1.0f - c) + c * x2 * x2; }

    // one envelope's settings, as tick() reads them
    struct EnvSet
    {
        enum { gate = 0, loop, stop, fall };     // when the decay ends: hold at the sustain level while the key is down; attack again;
                                                 // drop to zero at once (the exciter); go on to the second hold and the release (one shot)
        float delay = 0.0f, attack = 2.0f, hold = 0.0f, decay = 300.0f, sustain = 0.0f, release = 200.0f;   // ms; sustain 0..1
        float curve = 0.5f, aCurve = 0.5f;       // the decay's and release's curve; the attack's
        float peak = 1.0f;                       // where the attack ends
        float hold2 = 0.0f;                      // ms it waits once let go (or, as a one shot, after the decay) before it releases
        int after = gate;
    };

    // delay, attack, hold, decay, sustain, second hold, release; run once per control period
    struct Env
    {
        enum { idle = 0, delay, attack, hold, decay, sustain, release };
        int st = idle;
        float t = 0.0f, v = 0.0f, from = 0.0f;
        bool letGo = false;                      // let go, but the second hold has not run out yet
        float tLetGo = 0.0f;
        void on (bool fromZero)                  { st = delay; t = 0.0f; if (fromZero) v = 0.0f; from = v; letGo = false; }
        void off (float hold2Ms = 0.0f)
        {
            if (st == idle || st == release) return;
            if (hold2Ms > 0.0f) { if (! letGo) { letGo = true; tLetGo = 0.0f; } }
            else { st = release; t = 0.0f; from = v; letGo = false; }
        }
        void kill()                              { st = idle; t = v = from = 0.0f; letGo = false; }
        bool done() const                        { return st == idle; }
        float tick (const EnvSet& e, float dt)
        {
            if (letGo)
            {
                tLetGo += dt;
                if (tLetGo >= e.hold2) { letGo = false; if (st != idle && st != release) { st = release; t = 0.0f; from = v; } }
            }
            if (st == delay)   { t += dt;  if (t >= e.delay) { st = attack; t = 0.0f; from = v; } }
            if (st == attack)
            {
                t += dt / std::max (0.1f, e.attack);
                if (t >= 1.0f) { v = e.peak; st = hold; t = 0.0f; }
                else v = from + (e.peak - from) * (1.0f - bow (1.0f - t, e.aCurve));
            }
            if (st == hold)    { t += dt;  if (t >= e.hold) { st = decay; t = 0.0f; } }
            if (st == decay)
            {
                t += dt / std::max (0.1f, e.decay);
                if (t >= 1.0f)
                {
                    v = e.sustain;
                    if (e.after == EnvSet::stop)       { st = idle; v = 0.0f; }
                    else if (e.after == EnvSet::loop)  { st = attack; t = 0.0f; from = v; }
                    else
                    {
                        st = sustain;
                        if (e.after == EnvSet::fall && ! letGo) { letGo = true; tLetGo = 0.0f; }   // a one shot lets go by itself
                    }
                }
                else v = e.sustain + (e.peak - e.sustain) * bow4 (1.0f - t, e.curve);
            }
            else if (st == sustain) v = e.sustain;
            if (st == release)
            {
                t += dt / std::max (0.1f, e.release);
                if (t >= 1.0f) { v = 0.0f; st = idle; }
                else v = from * bow4 (1.0f - t, e.curve);
            }
            return v;
        }
    };

    struct ModState
    {
        Env env;
        float phase = 0.0f, fade = 0.0f, cur = 0.0f, next = 0.0f, speed = 1.0f, out = 0.0f;
        int cycles = 0;                          // switcher: whole cycles since it started
        bool waiting = false;                    // an envelope that starts at note off: the key is still down
        bool startedAtOff = false;               // ... and it has started: letting go again does not stop it
        float jit = 0.0f;                        // an LFO: this cycle's draw for Amp Jitter, 0..1
        float waited = 0.0f, gone = 0.0f;        // ... ms of its delay so far; ms of its fall so far
        float travel = 0.0f;                     // ... how far its phase has run since it started (Once stops it at one cycle)
    };
    inline float lfoWave (int shape, float ph, const ModState& m)
    {
        switch (shape)
        {
            case wt::lsTriangle:      return ph < 0.25f ? 4.0f * ph : ph < 0.75f ? 2.0f - 4.0f * ph : 4.0f * ph - 4.0f;
            case wt::lsSawUp:         return 2.0f * ph - 1.0f;
            case wt::lsSawDown:       return 1.0f - 2.0f * ph;
            case wt::lsSquare:        return ph < 0.5f ? 1.0f : -1.0f;
            case wt::lsRandom:        return m.cur;
            case wt::lsSmoothRandom:  { const float s = ph * ph * (3.0f - 2.0f * ph); return m.cur + (m.next - m.cur) * s; }
            default:                  return sinC (ph);
        }
    }

    // one control period of a modulator
    inline float modTick (ModState& m, const ModParams& p, dsp::Rng& rng, float dtMs, double bpm, float rateOct, float velocity)
    {
        if (p.type == mtEnv || p.type == mtExciter)
        {
            const bool ex = p.type == mtExciter;
            EnvSet e;
            e.delay = p.delay;  e.attack = p.attack;  e.hold = p.hold;  e.decay = p.decay;  e.sustain = ex ? 0.0f : p.sustain;  e.release = p.release;
            e.curve = ex ? std::min (1.0f, p.curve + 0.3f) : p.curve;
            e.aCurve = clamp01 (e.curve + p.ashape);
            e.peak = p.peak;  e.hold2 = p.hold2;
            e.after = ex ? EnvSet::stop : (p.loop || p.trig == mtrLoop) ? EnvSet::loop : (p.trig == mtrOneShot || p.noteOff) ? EnvSet::fall : EnvSet::gate;
            const float v = m.env.tick (e, dtMs);
            return m.out = v * (1.0f - p.velocity + p.velocity * velocity) * p.level;
        }
        const double beats = wt::lfoSyncBeats (p.sync);
        float hz = beats > 0.0 ? (float) (bpm / (60.0 * beats)) : p.rate;
        if (std::abs (rateOct) > 1.0e-6f) hz *= std::exp2 (rateOct);
        if (p.ldelay > 0.0f && m.waited < p.ldelay) { m.waited += dtMs;  return m.out = 0.0f; }     // Delay: zero, and the phase waits
        float step = hz * dtMs * 0.001f * m.speed;
        bool stopped = false;
        if (p.once)                                                            // Once: the phase stops just short of one whole cycle
        {
            static constexpr float end = 1.0f - 1.0e-5f;
            if (m.travel + step >= end) { step = std::max (0.0f, end - m.travel);  stopped = true; }
            m.travel += step;
        }
        m.phase += step;
        bool wrapped = false;
        while (m.phase >= 1.0f) { m.phase -= 1.0f; wrapped = true; }
        if (wrapped)
        {
            ++m.cycles;
            m.cur = m.next;  m.next = rng.next();
            m.speed = p.type == mtRandom ? std::exp2 (1.5f * p.jitter * rng.next()) : 1.0f;      // Freq Jitter: the Random LFO only
            if (p.ajitter > 0.0f) m.jit = rng.uni();
        }
        float v = 0.0f;
        if (p.type == mtRandom)
        {
            const float sm = clamp01 (p.smooth);
            float s = sm > 0.001f ? clamp01 ((m.phase - (1.0f - sm)) / sm) : 0.0f;
            s = s * s * (3.0f - 2.0f * s);
            v = m.cur + (m.next - m.cur) * s;
        }
        else if (p.type == mtSwitcher)                                         // two waves: blended, or taking turns every few cycles
        {
            const float a = lfoWave (p.shape, m.phase, m), b = lfoWave (p.shape2, m.phase, m);
            v = p.every > 0 ? (((m.cycles / p.every) & 1) == 0 ? a : b) : a + (b - a) * clamp01 (p.morph);
        }
        else
            v = lfoWave (p.shape, m.phase, m);
        if (p.fast)                                                            // Fast: a new random value every control period
        {
            if (! stopped) m.cur = rng.next();                               // (once it has stopped it keeps its last value)
            v = m.cur;
        }
        float u = p.bipolar ? v : 0.5f + 0.5f * v;
        if (p.ajitter > 0.0f) u *= 1.0f - clamp01 (p.ajitter) * m.jit;         // Amp Jitter: each cycle a little lower (nearer zero), by chance
        if (p.thresh > 0.0f)                                                   // Threshold: what is nearer zero gives zero
        {
            const float t = clamp01 (p.thresh), a = std::abs (u);
            u = t >= 0.999f || a <= t ? 0.0f : std::copysign ((a - t) / (1.0f - t), u);
        }
        m.fade = p.fadeIn > 0.5f ? std::min (1.0f, m.fade + dtMs / p.fadeIn) : 1.0f;
        float out = u * m.fade * p.level;
        if (p.fall > 0.5f && m.fade >= 1.0f)                                   // Fall: once it has risen, it fades out
        {
            m.gone = std::min (m.gone + dtMs, p.fall);
            out *= 1.0f - m.gone / p.fall;
        }
        return m.out = out;
    }
    inline bool isEnvelope (const ModParams& p)  { return p.type == mtEnv || p.type == mtExciter; }
    // a note starts: an envelope from zero (Reset off: from where it is), or, if it starts at note off, it waits at zero
    inline void envStart (ModState& m, const ModParams& p, bool fromZero)
    {
        m.waiting = isEnvelope (p) && p.noteOff;
        m.startedAtOff = false;
        if (m.waiting) { m.env.kill();  m.out = 0.0f; }
        else m.env.on (fromZero && p.reset);
    }
    inline void modStart (ModState& m, const ModParams& p, dsp::Rng& rng, bool fromZero)
    {
        envStart (m, p, fromZero);
        if (p.retrig)
        {
            m.phase = p.phase - std::floor (p.phase);  m.fade = 0.0f;  m.cycles = 0;  m.cur = rng.next();  m.next = rng.next();  m.speed = 1.0f;
            m.waited = m.gone = m.travel = 0.0f;
            if (! isEnvelope (p))
            {
                if (p.ajitter > 0.0f) m.jit = rng.uni();                       // the first cycle's height (no number is drawn when it is off)
                if (p.ldelay > 0.0f) m.out = 0.0f;                             // a delayed LFO shows zero from the very first period
            }
        }
    }

    // the key is let go: an envelope releases (after its second hold), one that waits for this starts, a one shot goes on
    inline void modRelease (ModState& m, const ModParams& p)
    {
        if (! isEnvelope (p)) return;
        if (m.waiting)           { m.waiting = false;  m.startedAtOff = true;  m.env.on (p.reset); }
        else if (m.startedAtOff) return;
        else if (p.type == mtEnv && p.trig != mtrOneShot) m.env.off (p.hold2);
    }

    // a wavetable oscillator while it plays
    struct OscRun
    {
        bool on = false;
        const Table* tab = nullptr;
        Table::Pick pk[maxUnison];                                                 // each unison voice can read the table at its own place
        bool rev = false;
        int mode = omStandard, mip = 0, mip2 = 0, uni = 1, auxSrc = 0;
        float mipFrac = 0.0f, k1 = 0.0f, k2 = 0.0f, k3 = 0.0f;
        uint32_t ph[maxUnison] = {}, inc[maxUnison] = {};
        float incF[maxUnison] = {}, gl[maxUnison] = {}, gr[maxUnison] = {}, prev[maxUnison] = {}, rndT[maxUnison] = {}, wob[maxUnison] = {};
        float level = 0.0f, levelInc = 0.0f, pm1 = 0.0f, pm1Inc = 0.0f, pm2 = 0.0f, pm2Inc = 0.0f, aux = 0.0f, auxInc = 0.0f;
        int filMode = 0;                                                           // its own filter: 0 off, 1 low-pass, 2 high-pass
        float filG = 0.0f;
        dsp::Svf fil[2];                                                           // left and right
    };

    // one sample of one unison voice: base is its own phase, ph the same with the phase modulation added
    inline float oscRead (OscRun& o, int u, uint32_t base, uint32_t ph, dsp::Rng& rng)
    {
        constexpr float toF = 1.0f / 4294967296.0f;
        const Table& t = *o.tab;
        const Table::Pick& pk = o.pk[u];
        switch (o.mode)
        {
            case omBend:
            {
                const float p = (float) ph * toF, c = o.k1;
                const float qp = p / (p + (1.0f - p) * c);                                              // pushed late
                const float f = p < 0.5f ? 2.0f * p : 2.0f - 2.0f * p, fs = f / (f + (1.0f - f) * c);
                const float qs = p < 0.5f ? 0.5f * fs : 1.0f - 0.5f * fs;                               // both halves
                float q;
                if (o.k2 < 0.5f) q = qp + (qs - qp) * (2.0f * o.k2);
                else { const float qm = p * c / (p * c + 1.0f - p);  q = qs + (qm - qs) * (2.0f * o.k2 - 1.0f); }   // pushed early
                return t.read (pk, u32 (q), o.mip);
            }
            case omMirror:
            {
                const float p = (float) ph * toF, pv = o.k2;
                const float qm = p < pv ? p / pv : (1.0f - p) / (1.0f - pv);                            // forwards, then back again
                return t.read (pk, u32 (p + (qm - p) * o.k1), o.mip);
            }
            case omSync:
            {
                const float p = (float) ph * toF;
                float s = t.read (pk, u32 (p * o.k1), o.mip);
                const float w = std::max (1.0e-6f, 2.0f * o.incF[u]);
                if (p > 1.0f - w) s += (t.read (pk, u32 ((p - 1.0f) * o.k1), o.mip) - s) * ((p - (1.0f - w)) / w);   // the restart, rounded off
                if (o.k2 > 0.0f) s *= 1.0f - o.k2 * (0.5f - 0.5f * sinC (0.25f + 0.5f * p));
                return s;
            }
            case omWrap:
            {
                const float s = t.read (pk, ph, o.mip) * o.k1;
                const float wr = s - 2.0f * std::round (s * 0.5f), fo = dsp::foldTri (s);
                return wr + (fo - wr) * o.k2;
            }
            case omFormant:
            {
                const float p = (float) ph * toF, x = p * o.k1, p2 = p * p;
                return t.read (pk, u32 (x), o.mip) * (x < 1.0f ? 1.0f : o.k2) * (1.0f - p2 * p2);
            }
            case omFracture:
            {
                const float p = (float) ph * toF;
                float s = t.read (pk, u32 (std::floor (p * o.k1) / o.k1), o.mip);
                if (o.k2 > 0.0f) s += 0.5f * o.k2 * t.read (pk, ph << 1, o.mip2);
                return s;
            }
            case omBeast:
            {
                const float fb = o.prev[u], d = fb + (fb * std::abs (fb) - fb) * o.k2;
                const float s = t.read (pk, ph + u32 (d * o.k1), o.mip);
                o.prev[u] = 0.5f * (s + o.prev[u]);
                return s;
            }
            case omRandom:
            {
                if (base < o.inc[u]) o.rndT[u] = rng.next();                                            // a new bend each cycle
                o.wob[u] += (o.rndT[u] - o.wob[u]) * o.k2;
                const float p = (float) ph * toF, x = clampf (0.8f * o.k1 * o.wob[u], -0.98f, 0.98f), c = (1.0f - x) / (1.0f + x);
                return t.read (pk, u32 (p / (p + (1.0f - p) * c)), o.mip);
            }
            case omJitter:
                o.wob[u] += (rng.next() - o.wob[u]) * o.k2;
                return t.read (pk, ph + u32 (o.wob[u] * o.k1), o.mip);
            case omStandard:
            default:
            {
                uint32_t q = ph;
                if (o.k1 < 0.499f) { const float p = (float) ph * toF, m = o.k1;  q = u32 (p < m ? 0.5f * p / m : 0.5f + 0.5f * (p - m) / (1.0f - m)); }
                float s = t.read (pk, q, o.mip);
                if (o.mipFrac > 0.0f) s += (t.read (pk, q, o.mip2) - s) * o.mipFrac;
                return s;
            }
        }
    }
}

class Engine
{
public:
    Params params;

    Engine()                                     { for (auto& t : userTable) t.store (nullptr);  for (auto& a : userAir) a.store (nullptr); }

    void prepare (double sampleRate)
    {
        sr = sampleRate;  osRate = 2.0 * sampleRate;
        dtMs = (float) (1000.0 * ctl / osRate);
        uint32_t seed = 0x9e3779b9u;
        for (auto& v : voices)
        {
            for (auto& pair : v.ins) for (auto& i : pair) i.prepare();
            for (auto& f : v.fil) f.prepare (osRate);
            seed = seed * 1664525u + 1013904223u;  v.rng.s = seed | 1u;
            for (int k = 0; k < numNoise; ++k) v.noise[k].seed (seed ^ (0x51ed27u * (uint32_t) (k + 1)));
        }
        fx.prepare (sampleRate);
        reset();
        beginBlock();
    }

    void reset()
    {
        for (auto& v : voices) v.kill();
        decL.reset();  decR.reset();  fx.reset();
        held.clear();  sustain = false;  anyGate = false;  sharedVelocity = 1.0f;
        bend = bendTarget = wheel = wheelTarget = at = atTarget = breath = breathTarget = 0.0f;
        for (auto& g : gmod) g = detail::ModState();
        for (auto& p : perf) p = PerfState();
        toTick = 0;  levelMeter = 0.0f;  remotePattern = -1;  lastNote = -1.0f;  songBeats = 0.0;
        windLine = biteOn = false;  biteAmount = 1.0f;  lip = lipTarget = vibPhase = windVibrato = 0.0f;  windGlideCoef = windBright = 1.0f;
        for (auto& s : gsrc) s = 0.0f;
        for (auto& d : gdest) d = 0.0f;
    }

    // ---- playing -----------------------------------------------------------------------------------------------------------------
    void noteOn (int note, float velocity01, int channel = 0)
    {
        if (isRemote (note)) { remotePattern = note - remoteBase (params.remote); return; }
        velocity01 = detail::clamp01 (velocity01);
        const bool wasSilent = held.empty();
        held.erase (std::remove_if (held.begin(), held.end(), [note] (const Held& h) { return h.note == note; }), held.end());
        if (held.size() < 32) held.push_back ({ note, velocity01, channel });
        const bool overlap = ! wasSilent;
        if (params.voiceMode == 0)
        {
            Voice& v = allocate (note);
            const bool glideNow = glideMs() > 0.5f && lastNote >= 0.0f && (params.glideAlways || overlap);
            start (v, note, velocity01, channel, glideNow ? lastNote : (float) note);
        }
        else
        {
            Voice& v = voices[0];
            const bool sounding = v.active && v.gate;
            if (params.voiceMode == 2 && sounding)                                 // legato: the note moves, nothing starts again
            {
                v.note = note;  v.channel = channel;
                if (glideMs() <= 0.5f) v.pitch = (float) note;
            }
            else
            {
                const bool glideNow = glideMs() > 0.5f && v.active && (params.glideAlways || overlap);
                start (v, note, velocity01, channel, glideNow ? v.pitch : (float) note);
            }
        }
        lastNote = (float) note;
        if (wasSilent)                                                             // the first note after silence restarts what is shared
        {
            for (int i = 0; i < numMod; ++i) if (params.mod[(size_t) i].global && ! detail::isEnvelope (params.mod[(size_t) i]) && params.mod[(size_t) i].retrig) detail::modStart (gmod[i], params.mod[(size_t) i], grng, true);
            for (int i = 0; i < numPerf; ++i) if (params.perf[(size_t) i].trig == 1) perf[i].beats = 0.0;
        }
    }

    void noteOff (int note)
    {
        if (isRemote (note)) return;
        held.erase (std::remove_if (held.begin(), held.end(), [note] (const Held& h) { return h.note == note; }), held.end());
        if (params.voiceMode == 0)
        {
            for (auto& v : voices)
                if (v.active && v.gate && v.note == note) { if (sustain) v.sustained = true; else release (v); }
        }
        else
        {
            Voice& v = voices[0];
            if (! (v.active && v.gate && v.note == note)) return;
            if (! held.empty())                                                    // back to the note still held under it
            {
                const Held& h = held.back();
                v.note = h.note;  v.channel = h.channel;
                if (glideMs() <= 0.5f) v.pitch = (float) h.note;
                if (params.voiceMode == 1) { const float from = v.pitch;  start (v, h.note, h.velocity, h.channel, from); }
            }
            else if (sustain) v.sustained = true;
            else release (v);
        }
    }

    // ---- a wind controller's line (NuRAD, EWI) ---------------------------------------------------------------------------------------
    // A wind instrument plays one line. While it is playing the processor says so here, and sends the line's notes to
    // windNoteOn and windNoteOff in place of noteOn and noteOff. The line is the legato voice (voice 1), whatever the
    // preset's voice mode is. Nothing here runs for a keyboard.
    void setWindLine (bool on)
    {
        if (on == windLine) return;
        windLine = on;
        allNotesOff();                                                             // let go of what the other way of playing left sounding
    }
    bool windLinePlaying() const                 { return windLine; }
    void setBite (bool on, float amount01)       { biteOn = on;  biteAmount = detail::clamp01 (amount01); }      // the bite sensor: glide
    void setLip (float v)                        { lipTarget = detail::clamp01 (v); }                            // the lip sensor: vibrato depth

    // A tongued note starts the voice. A slur moves the pitch of the sounding voice and starts nothing again.
    // A slur glides over the preset's own glide time. Where the preset has none it glides only while the mouthpiece
    // is bitten: harder is longer, up to windBiteGlideMs.
    void windNoteOn (int note, float velocity01, bool slur)
    {
        if (isRemote (note)) { remotePattern = note - remoteBase (params.remote); return; }
        Voice& v = voices[0];
        const bool own = glideMs() > 0.5f;                                         // the preset glides by itself
        if (slur && v.active && v.gate)
        {
            const float ms = own ? glideMs() : biteOn ? biteAmount * windBiteGlideMs : 0.0f;
            v.note = note;
            windGlideCoef = glideCoefFor (ms);
            if (ms <= 0.5f) v.pitch = (float) note;
        }
        else
        {
            const bool glideNow = own && params.glideAlways && v.active;
            windGlideCoef = glideCoefFor (own ? glideMs() : 0.0f);
            start (v, note, detail::clamp01 (velocity01), 0, glideNow ? v.pitch : (float) note);
            for (int i = 0; i < numMod; ++i) if (params.mod[(size_t) i].global && ! detail::isEnvelope (params.mod[(size_t) i]) && params.mod[(size_t) i].retrig) detail::modStart (gmod[i], params.mod[(size_t) i], grng, true);
            for (int i = 0; i < numPerf; ++i) if (params.perf[(size_t) i].trig == 1) perf[i].beats = 0.0;
        }
        lastNote = (float) note;
    }
    void windNoteOff()                           { Voice& v = voices[0];  if (v.active && v.gate) release (v); }

    void setSustain (bool on)
    {
        sustain = on;
        if (! on) for (auto& v : voices) if (v.active && v.sustained) { v.sustained = false; release (v); }
    }
    void allNotesOff()                           { held.clear(); for (auto& v : voices) if (v.active) { v.sustained = false; release (v); } }

    void setPitchBend (float norm)               { bendTarget = detail::clampf (norm, -1.0f, 1.0f); }
    void setModWheel (float v)                   { wheelTarget = detail::clamp01 (v); }
    void setAftertouch (float v)                 { atTarget = detail::clamp01 (v); }
    void setChannelExpression (int ch, float bendSemitones, float pressure, float slide)
    {
        if (ch < 0 || ch > 15) return;
        chBend[ch] = bendSemitones;  chPressure[ch] = pressure;  chSlide[ch] = slide;
    }
    void setPerNotePressure (bool on)            { perNotePressure = on; }
    void setBreath (float v)                     { breathTarget = detail::clamp01 (v); }
    void setBreathOn (bool on)                   { breathFound = on; }
    void setUserTable (int osc, const Table* t)  { if (osc >= 0 && osc < numWt) userTable[osc].store (t, std::memory_order_release); }
    // the air noise k plays when its type is Recorded (nullptr: silence). The caller keeps it alive while the engine may read it.
    void setUserAir (int k, const dsp::AirSample* a)  { if (k >= 0 && k < numNoise) userAir[k].store (a, std::memory_order_release); }
    void setTempo (double bpm, double ppqAtBlockStart)   { hostBpm = bpm > 1.0 && bpm < 1000.0 ? bpm : 120.0; hostPpq = ppqAtBlockStart; }

    // ---- for the screen ------------------------------------------------------------------------------------------------------------
    int soundingVoices() const                   { int n = 0; for (auto& v : voices) n += v.active ? 1 : 0; return n; }
    float currentLevel() const                   { return levelMeter; }
    float breathNow() const                      { return breath; }
    bool windActive() const                      { return params.wind == 2 || (params.wind == 0 && breathFound); }
    float sourceNow (int s) const                { return s >= 0 && s < numSources ? gsrc[s] : 0.0f; }
    int performerStep (int i) const              { return i >= 0 && i < numPerf ? perf[i].step : 0; }
    int patternNow (int i) const                 { return remotePattern >= 0 ? remotePattern : (i >= 0 && i < numPerf ? params.perf[(size_t) i].pattern : 0); }

    // The player's hands and the newest sounding voice, for the screen. These only read. Call them on the audio thread, after render.
    float bendNow() const                        { return bend; }                  // the pitch wheel as the pitch hears it, -1..+1
    float wheelNow() const                       { return wheel; }                 // the mod wheel, 0..1
    float aftertouchNow() const                                                    // pressure, 0..1: the newest note's own where each note has its own
    {
        const auto* v = newestVoice();
        return v != nullptr && perNotePressure ? chPressure[v->channel & 15] : at;
    }
    int newestKey() const                        { const auto* v = newestVoice();  return v != nullptr ? v->note : -1; }          // MIDI note; -1: nothing sounds
    float newestVelocity() const                 { const auto* v = newestVoice();  return v != nullptr ? v->velocity : 0.0f; }    // 0..1; 0: nothing sounds
    // The matrix sums of the newest sounding voice, one per destination, in the units the engine adds them in
    // (octaves for the cutoff, semitones for a pitch). All zero when nothing sounds. `out` holds numDests values.
    void destsNow (float* out) const
    {
        const auto* v = newestVoice();
        for (int d = 0; d < numDests; ++d) out[d] = v != nullptr ? v->dest[d] : 0.0f;
    }
    float macroNow (int i) const                 { return i >= 0 && i < numMacro ? params.macro[(size_t) i] : 0.0f; }             // as this block used it
    // one source as one voice slot has it (0 for a silent slot). Only reads; for the check tool.
    float voiceSourceNow (int voice, int s) const
    {
        return voice >= 0 && voice < maxVoices && s >= 0 && s < numSources && voices[voice].active ? voices[voice].src[s] : 0.0f;
    }

    // ---- sound ---------------------------------------------------------------------------------------------------------------------
    void render (float* left, float* right, int numSamples)
    {
        beginBlock();
        int done = 0;
        while (done < numSamples)
        {
            if (toTick <= 0) { controlTick();  toTick = ctl / 2; }
            const int m = std::min (numSamples - done, toTick);
            float bl[ctl] = {}, br[ctl] = {};
            for (auto& v : voices) if (v.active) renderVoice (v, bl, br, 2 * m);
            for (int i = 0; i < m; ++i)
            {
                left[done + i] = decL.process (bl[2 * i], bl[2 * i + 1]);
                right[done + i] = decR.process (br[2 * i], br[2 * i + 1]);
            }
            done += m;  toTick -= m;
        }
        FxParams fp[numFx];
        for (int i = 0; i < numFx; ++i)
        {
            fp[i] = params.fx[(size_t) i];
            fp[i].p1 = detail::clamp01 (fp[i].p1 + gdest[fxDest (i, 0)]);  fp[i].p2 = detail::clamp01 (fp[i].p2 + gdest[fxDest (i, 1)]);
            fp[i].mix = detail::clamp01 (fp[i].mix + gdest[fxDest (i, 2)]);
            fp[i].send = detail::clamp01 (fp[i].send + gdest[fxSendDest (i)]);      // the send, like the mix (a reverb or a delay reads it)
        }
        fx.configure (fp, params.fxRoute, hostBpm);
        fx.process (left, right, numSamples);
        const float master = 2.0f * std::pow (10.0f, params.master / 20.0f);     // +6 dB of make-up: the voices are mixed with headroom
        for (int i = 0; i < numSamples; ++i)
        {
            left[i] = detail::softLimit (left[i] * master);  right[i] = detail::softLimit (right[i] * master);
            levelMeter += (std::max (std::abs (left[i]), std::abs (right[i])) - levelMeter) * 0.0015f;
        }
        for (auto& v : voices) if (v.active) v.flush();
        if (hostPpq >= 0.0) hostPpq += (double) numSamples / sr * hostBpm / 60.0;
    }

private:
    static constexpr int ctl = 16;                                                 // oversampled samples per control period

    // the wind line's own numbers
    static constexpr float windBiteGlideMs = 250.0f;                               // the longest bite glide, where the preset has no glide time
    static constexpr float windVibratoHz = 5.5f;                                   // the lip sensor's vibrato
    static constexpr float windBrightOctaves = 4.0f;                               // how far the filter closes at no breath, with Breath > Bright at 100 %
    float glideCoefFor (float ms) const          { return ms > 0.5f ? 1.0f - std::exp (-dtMs / (ms * 0.33f)) : 1.0f; }
    float glideMs() const                        { return params.glideOn ? params.glide : 0.0f; }   // the glide button off: no glide
    // Breath opens a filter that lets more through as its cutoff goes up. A comb's cutoff is a pitch, and a high-pass
    // thins the sound as it goes up, so those are left alone.
    static bool breathOpens (int type, int mode)
    {
        if (type == ftComb) return false;
        if (type == ftLadder) return mode != 5;
        if (type == ftMono)   return mode != 3;
        if (type == ftSvf)    return mode != 3 && mode != 4;
        if (type == ftSvfPar || type == ftSvfSer) return mode != 3;
        return true;
    }

    struct Held { int note; float velocity; int channel; };
    struct PerfState { double beats = 0.0; float sm = 0.0f, out = 0.0f; int step = 0; };

    struct Voice
    {
        bool active = false, gate = false, sustained = false;
        int note = 60, channel = 0;
        float velocity = 1.0f, pitch = 60.0f;
        uint64_t age = 0;
        detail::Env amp;
        detail::ModState mod[numMod];
        float rnd[2] = {};
        detail::OscRun osc[numWt];
        float pmPh[numPm] = {}, pmInc[numPm] = {}, pmLevel[numPm] = {};
        dsp::Noise noise[numNoise];
        bool noiseOn[numNoise] = {};
        int noiseType[numNoise] = {};
        float noiseLevel[numNoise] = {}, noiseColor[numNoise] = {};
        float noiseStep[numNoise] = {}, noiseAt[numNoise] = {}, noisePrev[numNoise] = {}, noiseCur[numNoise] = {};   // a pitched noise: generator steps per sample
        bool noisePitched[numNoise] = {};
        double airPos[numNoise] = {};                                                  // Recorded: where in the air it plays (samples at its rate)
        double airPosB[numNoise] = {}, airFade[numNoise] = {}, airNext[numNoise] = {}; // the next stretch, how far into the crossfade to it, where the next one starts
        std::uint32_t airRnd[numNoise] = { 0x9E3779B9u, 0x7F4A7C15u };                // where the next stretch is taken from
        float airLp[numNoise] = {};
        float noiseVol[numNoise] = {}, airLowK[numNoise] = {};                          // the volume (a gain); a Recorded air's low part, added on top (gain - 1)
        int pmShape[numPm] = {};
        dsp::Insert ins[numIns][2];
        int insType[numIns] = {}, insMode[numIns] = {}, insAuxSrc = 0;
        float insMix[numIns] = {};
        float pmNow[numPm] = {};                                                   // this sample's phase-mod waves, for a Phase Mod insert moved by them
        dsp::Filter fil[2];
        bool filOn = false;
        float filMix = 1.0f, filGain = 1.0f;
        int route = rSerial, fbTap = 0, parallelLive = 1;
        float fbAmt = 0.0f, fbL = 0.0f, fbR = 0.0f;
        float gainL = 0.0f, gainR = 0.0f, gainLInc = 0.0f, gainRInc = 0.0f;
        float aux[numAux] = {};                                                    // auxNames(): last sample of each
        float nodeL[4] = {}, nodeR[4] = {};                                        // the custom layout: what inserts A, B, C and the filter gave last sample
        float modAud[2] = {}, modAudInc[2] = {};                                   // modulators sent in as sound
        float filFm = 0.0f, fbLpL = 0.0f, fbLpR = 0.0f;
        int filFmSrc = 0, numOn = 0, onIdx[numWt] = {};
        float src[numSources] = {}, dest[numDests] = {};
        dsp::Rng rng;

        void kill()
        {
            active = gate = sustained = false;  amp.kill();
            for (auto& m : mod) m = detail::ModState();
            clearSound();
        }
        void clearSound()
        {
            for (auto& pair : ins) for (auto& i : pair) i.reset();
            for (auto& f : fil) f.reset();
            for (auto& n : noise) n.reset();
            fbL = fbR = fbLpL = fbLpR = 0.0f;  gainL = gainR = gainLInc = gainRInc = 0.0f;
            for (auto& a : aux) a = 0.0f;
            for (int i = 0; i < 4; ++i) nodeL[i] = nodeR[i] = 0.0f;
            modAud[0] = modAud[1] = modAudInc[0] = modAudInc[1] = 0.0f;
            for (auto& o : osc) { o.level = o.levelInc = 0.0f; for (int u = 0; u < maxUnison; ++u) o.prev[u] = o.wob[u] = o.rndT[u] = 0.0f;  o.filMode = 0;  o.fil[0].reset();  o.fil[1].reset(); }
            for (int k = 0; k < numNoise; ++k) { noiseAt[k] = noisePrev[k] = noiseCur[k] = 0.0f;  airPos[k] = airPosB[k] = 0.0;  airFade[k] = -1.0;  airNext[k] = -1.0;  airLp[k] = 0.0f; }
            for (auto& d : dest) d = 0.0f;
        }
        void flush()
        {
            for (auto& pair : ins) for (auto& i : pair) i.flush();
            for (auto& f : fil) f.flush();
            if (std::abs (fbL) < 1.0e-20f) fbL = 0.0f;
            if (std::abs (fbR) < 1.0e-20f) fbR = 0.0f;
            if (std::abs (fbLpL) < 1.0e-20f) fbLpL = 0.0f;
            if (std::abs (fbLpR) < 1.0e-20f) fbLpR = 0.0f;
            for (int i = 0; i < 4; ++i) { if (std::abs (nodeL[i]) < 1.0e-20f) nodeL[i] = 0.0f;  if (std::abs (nodeR[i]) < 1.0e-20f) nodeR[i] = 0.0f; }
            for (auto& o : osc) if (o.filMode != 0) { o.fil[0].flush();  o.fil[1].flush(); }
        }
    };

    const Voice* newestVoice() const                                               // the voice that started last and still sounds
    {
        const Voice* newest = nullptr;
        for (const auto& v : voices) if (v.active && (newest == nullptr || v.age > newest->age)) newest = &v;
        return newest;
    }

    bool isRemote (int note) const
    {
        const int base = remoteBase (params.remote);
        return base >= 0 && note >= base && note < base + perfPatterns;
    }

    Voice& allocate (int note)
    {
        const int limit = std::max (1, std::min (maxVoices, params.voices));
        for (int i = 0; i < limit; ++i) if (voices[i].active && voices[i].note == note && ! voices[i].gate) return voices[i];     // its own tail
        for (int i = 0; i < limit; ++i) if (! voices[i].active) return voices[i];
        Voice* best = &voices[0];
        for (int i = 0; i < limit; ++i)                                            // the oldest released voice, else the oldest
        {
            Voice& v = voices[i];
            const bool vr = ! v.gate, br = ! best->gate;
            if ((vr && ! br) || (vr == br && v.age < best->age)) best = &v;
        }
        return *best;
    }

    void start (Voice& v, int note, float vel, int channel, float fromPitch)
    {
        const bool fresh = ! v.active;
        if (fresh) v.clearSound();
        v.active = true;  v.gate = true;  v.sustained = false;
        v.note = note;  v.channel = channel;  v.velocity = vel;  v.pitch = fromPitch;  v.age = ++ageCounter;
        v.amp.on (fresh);
        for (int i = 0; i < numMod; ++i) detail::modStart (v.mod[i], params.mod[(size_t) i], v.rng, true);
        // a shared (mono) envelope: every new note starts it again
        anyGate = true;  sharedVelocity = vel;
        for (int i = 0; i < numMod; ++i) if (params.mod[(size_t) i].global && detail::isEnvelope (params.mod[(size_t) i])) detail::envStart (gmod[i], params.mod[(size_t) i], true);
        v.rnd[0] = v.rng.next();  v.rnd[1] = v.rng.next();
        if (fresh)
        {
            for (int k = 0; k < numWt; ++k)
            {
                const auto& op = params.osc[(size_t) k];
                if (op.freeRun) continue;
                // oscillators 3 to 8 draw from their own numbers, so that oscillators 1 and 2 start exactly as they always did
                dsp::Rng own;  own.s = (v.rng.s ^ (0x9e3779b9u * (uint32_t) (k + 1))) | 1u;
                dsp::Rng& rr = k < numWtFirst ? v.rng : own;
                for (int u = 0; u < maxUnison; ++u)
                {
                    if (! (params.unison > 1 && u > 0)) { v.osc[k].ph[u] = detail::u32 (op.phase);  continue; }
                    const float r = rr.uni();                                   // the unison voices start apart: all the way round, or less
                    v.osc[k].ph[u] = params.uniPhase > 0.999f ? (uint32_t) (r * 4294967040.0f) : detail::u32 (dsp::frac (op.phase + params.uniPhase * r) * 0.99999f);
                }
            }
            for (auto& p : v.pmPh) p = 0.0f;
        }
        control (v, true);
    }

    void release (Voice& v)
    {
        v.gate = false;
        v.amp.off (params.amp.hold2);
        for (int i = 0; i < numMod; ++i) if (! params.mod[(size_t) i].global) detail::modRelease (v.mod[i], params.mod[(size_t) i]);
    }

    // ---- once per block ---------------------------------------------------------------------------------------------------------------
    void beginBlock()
    {
        beatsInBlock = 0.0;
        numLive = 0;
        breathRouted = false;
        for (int i = 0; i < numSlots; ++i)
        {
            const auto& s = params.slot[(size_t) i];
            if (s.src > sNone && s.src < numSources && s.dst > dNone && s.dst < numDests && std::abs (s.amount) > 1.0e-5f)
            {
                live[numLive++] = i;
                if (s.src == sBreath && s.dst == dCutoff) breathRouted = true;     // the sound opens its filter with the breath by itself
            }
        }
        for (int k = 0; k < numWt; ++k)
        {
            const int idx = params.osc[(size_t) k].table;
            const Table* u = userTable[k].load (std::memory_order_acquire);
            table[k] = idx >= Tables::userIndex() ? (u != nullptr ? u : &Tables::get().table (0)) : &Tables::get().table (idx);
        }
        // the custom layout: work the inserts and the filter in an order that follows the patching (a loop is cut after one sample)
        {
            bool placed[4] = {};
            for (int q = 0; q < 4; ++q)
            {
                int pick = -1;
                for (int n = 0; n < 4 && pick < 0; ++n)
                {
                    if (placed[n]) continue;
                    bool ready = true;
                    for (int m = 0; m < 4; ++m) if (m != n && ! placed[m] && (params.routeMask[(size_t) n] & (1 << (rsInsA + m))) != 0) ready = false;
                    if (ready) pick = n;
                }
                if (pick < 0) for (int n = 0; n < 4 && pick < 0; ++n) if (! placed[n]) pick = n;
                placed[pick] = true;  routeOrder[q] = pick;
            }
        }
        fbHpCoef = 1.0f - std::exp (-6.2831853f * 150.0f / (float) osRate);
        glideCoef = glideMs() > 0.5f ? 1.0f - std::exp (-dtMs / (glideMs() * 0.33f)) : 1.0f;
        breathCoef = 1.0f - std::exp (-dtMs / std::max (1.0f, params.breathSmooth));
    }

    void matrix (const float* src, float* dest) const
    {
        for (int d = 0; d < numDests; ++d) dest[d] = 0.0f;
        for (int i = 0; i < numLive; ++i)
        {
            const auto& s = params.slot[(size_t) live[i]];
            float v = src[s.src] * s.amount;
            if (s.via > sNone && s.via < numSources) v *= src[s.via];
            dest[s.dst] += v * destScale (s.dst);
        }
    }

    // ---- once per control period: everything shared ------------------------------------------------------------------------------
    void controlTick()
    {
        bend += (bendTarget - bend) * 0.25f;  wheel += (wheelTarget - wheel) * 0.12f;  at += (atTarget - at) * 0.12f;
        breath += (breathTarget - breath) * breathCoef;
        lip += (lipTarget - lip) * 0.12f;
        vibPhase += windVibratoHz * dtMs * 0.001f;  if (vibPhase >= 1.0f) vibPhase -= 1.0f;
        windVibrato = windLine ? lip * params.lipVibrato * 0.01f * detail::sinC (vibPhase) : 0.0f;                    // semitones
        // a sound that sends Breath to the cutoff in its own matrix keeps exactly that amount: nothing is added to it
        windBright = windLine && ! breathRouted ? std::exp2 (-windBrightOctaves * params.breathBright * (1.0f - breath)) : 1.0f;   // times the cutoff
        const double beatsPerTick = hostBpm / 60.0 * (double) dtMs * 0.001;
        songBeats = hostPpq >= 0.0 ? hostPpq + beatsInBlock : songBeats + beatsPerTick;
        beatsInBlock += beatsPerTick;

        // the shared envelopes let go once no key holds a voice (a held pedal keeps the voices held)
        if (anyGate)
        {
            bool down = false;
            for (auto& v : voices) down = down || (v.active && v.gate);
            if (! down)
            {
                anyGate = false;
                for (int i = 0; i < numMod; ++i) if (params.mod[(size_t) i].global) detail::modRelease (gmod[i], params.mod[(size_t) i]);
            }
        }
        for (auto& s : gsrc) s = 0.0f;
        for (int i = 0; i < numMod; ++i)
        {
            const auto& mp = params.mod[(size_t) i];
            if (mp.global)
                gsrc[sMod1 + i] = detail::modTick (gmod[i], mp, grng, dtMs, hostBpm, gdest[dModRate0 + i], detail::isEnvelope (mp) ? sharedVelocity : 1.0f);
        }
        for (int i = 0; i < numPerf; ++i) gsrc[sPerf1 + i] = performer (i, beatsPerTick);
        for (int i = 0; i < numMacro; ++i) gsrc[sMacro1 + i] = params.macro[(size_t) i];
        gsrc[sModWheel] = wheel;  gsrc[sBend] = bend;  gsrc[sAftertouch] = at;  gsrc[sBreath] = breath;

        Voice* newest = nullptr;
        for (auto& v : voices)
            if (v.active)
            {
                control (v, false);
                if (v.active && (newest == nullptr || v.age > newest->age)) newest = &v;
            }
        if (newest != nullptr)
        {
            for (int d = 0; d < numDests; ++d) gdest[d] = newest->dest[d];
            for (int s = 0; s < numSources; ++s) gsrc[s] = newest->src[s];
        }
        else
        {
            for (int i = 0; i < numTrack; ++i) gsrc[sTrack1 + i] = tracker (i, gsrc, 0.5f, 0.0f, 0.5f);
            matrix (gsrc, gdest);
        }
    }

    float performer (int i, double beatsPerTick)
    {
        const auto& p = params.perf[(size_t) i];
        PerfState& st = perf[i];
        if (! p.on) { st.out = st.sm = 0.0f; return 0.0f; }
        const double len = perfRateBeats (p.rate);
        const double beats = p.trig == 0 && hostPpq >= 0.0 ? songBeats : (st.beats += beatsPerTick);
        const int n = std::max (1, std::min (perfSteps, p.steps));
        double pos = beats / len;                                                  // in steps
        if (p.swing > 0.001f)                                                      // every second step starts late
        {
            const double pair = std::floor (pos * 0.5), in = pos - 2.0 * pair, sw = 1.0 + 0.6 * (double) p.swing;
            pos = 2.0 * pair + (in < sw ? in / sw : 1.0 + (in - sw) / (2.0 - sw));
        }
        const double fl = std::floor (pos);
        const int step = (int) (fl - (double) n * std::floor (fl / (double) n));
        const float frac = (float) (pos - fl);
        const int pat = std::max (0, std::min (perfPatterns - 1, remotePattern >= 0 ? remotePattern : p.pattern));
        const auto& val = p.value[(size_t) pat];  const auto& slope = p.slope[(size_t) pat];
        const float v0 = val[(size_t) step], v1 = val[(size_t) ((step + 1) % n)];
        float v = v0 + (v1 - v0) * slope[(size_t) step] * frac;
        if (p.bipolar) v = 2.0f * v - 1.0f;
        const float c = p.smooth > 0.001f ? 1.0f - std::exp (-dtMs / (1.0f + 120.0f * p.smooth * p.smooth)) : 1.0f;
        st.sm += (v - st.sm) * c;
        st.step = step;
        return st.out = st.sm;
    }

    float tracker (int i, const float* src, float key01, float vel, float rnd01) const
    {
        const auto& t = params.track[(size_t) i];
        float x = 0.0f;
        switch (t.src)
        {
            case 0:  x = key01; break;
            case 1:  x = vel; break;
            case 2:  x = src[sModWheel]; break;
            case 3:  x = src[sAftertouch]; break;
            case 4:  x = src[sBreath]; break;
            case 5:  x = 0.5f + 0.5f * src[sBend]; break;
            case 6:  x = rnd01; break;
            default: x = src[sMacro1 + std::min (3, t.src - 7)]; break;
        }
        x = detail::clamp01 (x) * (float) (trackPoints - 1);
        const int i0 = std::min (trackPoints - 2, (int) x);
        return t.point[(size_t) i0] + (t.point[(size_t) i0 + 1] - t.point[(size_t) i0]) * (x - (float) i0);
    }

    // ---- once per control period, per voice ------------------------------------------------------------------------------------------
    void control (Voice& v, bool first)
    {
        const auto& P = params;
        const float os = (float) osRate;
        const float inv = first ? 1.0f : 1.0f / (float) ctl;

        // the note, gliding
        const bool line = windLine && &v == &voices[0];                           // the wind controller's one voice
        v.pitch += ((float) v.note - v.pitch) * (first ? 0.0f : line ? windGlideCoef : glideCoef);

        // the amp envelope ends the voice
        float ampEnv = v.amp.v;
        if (! first)
        {
            detail::EnvSet e;
            e.delay = P.amp.delay;  e.attack = P.amp.attack;  e.hold = P.amp.hold;  e.decay = P.amp.decay;  e.sustain = P.amp.sustain;  e.release = P.amp.release;
            e.curve = P.amp.curve;  e.aCurve = detail::clamp01 (P.amp.curve + P.amp.ashape);  e.peak = P.amp.peak;  e.hold2 = P.amp.hold2;
            ampEnv = v.amp.tick (e, dtMs);
        }
        if (! first && v.amp.done()) { v.active = false; return; }

        // sources
        float* s = v.src;
        for (int i = 0; i < numSources; ++i) s[i] = gsrc[i];
        s[sAmpEnv] = ampEnv;
        for (int i = 0; i < numMod; ++i)
        {
            const auto& mp = P.mod[(size_t) i];
            if (mp.global) continue;                                           // shared: worked out once, in controlTick
            s[sMod1 + i] = first ? v.mod[i].out : detail::modTick (v.mod[i], mp, v.rng, dtMs, hostBpm, v.dest[dModRate0 + i], v.velocity);
        }
        s[sVelocity] = v.velocity;
        s[sKey] = detail::clampf ((v.pitch - 60.0f) / 48.0f, -1.0f, 1.0f);
        if (perNotePressure) s[sAftertouch] = chPressure[v.channel & 15];
        s[sRandom1] = v.rnd[0];  s[sRandom2] = v.rnd[1];
        for (int i = 0; i < numTrack; ++i) s[sTrack1 + i] = tracker (i, s, detail::clamp01 (v.pitch / 127.0f), v.velocity, 0.5f + 0.5f * v.rnd[0]);
        matrix (s, v.dest);
        const float* d = v.dest;

        float notePitch = v.pitch + P.pitch + bend * P.bendRange + chBend[v.channel & 15] + d[dPitch];
        if (line) notePitch += windVibrato;
        notePitch += P.pitchFine * 0.01f;
        const float noteFreq = detail::noteHz (notePitch);

        // the wavetable oscillators
        const int uni = std::max (1, std::min (maxUnison, P.unison));
        const float detune = detail::clampf (P.uniDetune + d[dUniDetune], 0.0f, 1.0f) * (P.uniWide ? 12.0f : 0.5f);   // semitones at the outside
        const float posSpread = detail::clampf (P.uniPos + d[dUniPos], 0.0f, 1.0f) * 0.5f;
        const float spread = detail::clampf (P.uniSpread + d[dUniSpread], 0.0f, 1.0f);
        const int* chord = harmonySteps (P.harmony);
        float norm = 0.0f, weight[maxUnison], place[maxUnison];
        for (int u = 0; u < uni; ++u)
        {
            place[u] = uni > 1 ? 2.0f * (float) u / (float) (uni - 1) - 1.0f : 0.0f;
            weight[u] = 1.0f - (1.0f - P.uniBlend) * std::abs (place[u]);
            norm += weight[u] * weight[u];
        }
        norm = 1.0f / std::sqrt (std::max (0.05f, norm));
        const float auxLevel = detail::clamp01 (P.auxLevel + d[dAuxLevel]);           // the overall aux amount: 1 leaves each depth as it is
        v.numOn = 0;
        for (int k = 0; k < numWt; ++k)
        {
            const auto& op = P.osc[(size_t) k];
            auto& o = v.osc[k];
            if (o.on && ! op.on) v.aux[auxOfOsc (k)] = 0.0f;
            o.on = op.on;
            if (! op.on) continue;
            v.onIdx[v.numOn++] = k;
            const int ou = op.unison ? uni : 1;                                   // a solo oscillator: one voice in the middle
            o.tab = table[k];  o.mode = op.mode;  o.uni = ou;  o.auxSrc = std::max (0, std::min (numAux - 1, op.auxSrc));  o.rev = op.reverse;
            const float pos = detail::clamp01 (op.pos + d[oscDest (k, odPos)]), sign = op.invert ? -1.0f : 1.0f;
            const float a = detail::clamp01 (op.a + d[oscDest (k, odA)]), b = detail::clamp01 (op.b + d[oscDest (k, odB)]);
            const float base = (op.keytrack ? notePitch : 60.0f + P.pitch + P.pitchFine * 0.01f) + (float) (12 * op.octave + op.semi) + (op.fine + d[oscDest (k, odFine)]) * 0.01f + d[oscDest (k, odPitch)];
            const float pan = op.pan + d[oscDest (k, odPan)];
            float maxInc = 0.0f;
            for (int u = 0; u < ou; ++u)
            {
                const float pl = ou > 1 ? place[u] : 0.0f, wt = (ou > 1 ? weight[u] * norm : 1.0f) * sign;
                o.pk[u] = o.tab->pick (posSpread > 0.0f ? detail::clamp01 (pos + pl * posSpread) : pos);
                if (! op.interp && o.pk[u].blend)                                  // no blending: the nearest frame, so the table steps
                {
                    if (o.pk[u].frac >= 0.5f) ++o.pk[u].f0;
                    o.pk[u].frac = 0.0f;  o.pk[u].blend = false;
                }
                const float pitch = base + detune * pl * (1.0f + 0.13f * (float) (u & 1)) + (float) chord[u];
                const float incF = std::min (0.45f, detail::noteHz (pitch) / os);
                o.incF[u] = incF;  o.inc[u] = detail::u32 (incF);  maxInc = std::max (maxInc, incF);
                const float pp = detail::clampf (pan + pl * spread, -1.0f, 1.0f);
                o.gl[u] = detail::sinC (0.25f + (pp + 1.0f) * 0.125f) * wt;
                o.gr[u] = detail::sinC ((pp + 1.0f) * 0.125f) * wt;
            }
            float rich = 1.0f;                                                     // how much brighter the mode makes the table: a duller mip keeps it clean
            o.mipFrac = 0.0f;
            const float ax = op.strong ? 2.0f * a : a;                             // Strong: the first control goes twice as far
            switch (op.mode)
            {
                case omBend:     o.k1 = std::exp2 (-5.0f * ax);  o.k2 = b;  rich = 1.0f + 4.0f * ax; break;
                case omMirror:   o.k1 = ax;  o.k2 = 0.5f + 0.45f * b;  rich = 1.0f + ax * (1.0f + 4.0f * b); break;
                case omSync:     o.k1 = 1.0f + 7.0f * ax;  o.k2 = b;  rich = o.k1; break;
                case omWrap:     o.k1 = 1.0f + 7.0f * ax;  o.k2 = b;  rich = 1.0f + 2.0f * ax; break;
                case omFormant:  o.k1 = 1.0f + 7.0f * ax;  o.k2 = b;  rich = o.k1; break;
                case omFracture: o.k1 = std::max (2.0f, std::exp2 (8.0f - 7.0f * ax));  o.k2 = b; break;       // two steps at the most
                case omBeast:    o.k1 = 0.6f * ax;  o.k2 = b;  rich = 1.0f + 3.0f * ax; break;
                case omRandom:   o.k1 = ax;  o.k2 = std::exp (-7.0f * b);  rich = 1.0f + 3.0f * ax; break;
                case omJitter:   o.k2 = std::exp (-7.0f * b);  o.k1 = ax * ax * 0.05f * std::min (30.0f, 1.0f / std::sqrt (o.k2)); break;
                default:                                                           // Skew: past its normal end it keeps going, ten times sharper again
                    o.k1 = ax < 0.002f ? 0.5f : ax <= 1.0f ? 0.5f - 0.45f * ax : 0.05f * std::pow (10.0f, 1.0f - ax);
                    rich = 1.0f + 2.0f * ax + (ax > 1.0f ? 8.0f * (ax - 1.0f) : 0.0f); break;
            }
            o.mip = Table::mipFor (maxInc * rich);
            o.mip2 = std::min (wt::numMips - 1, o.mip + 1);
            if (op.mode == omStandard && b > 0.002f)                               // Soften: read from duller copies of the table
            {
                const float soft = b * 5.0f;
                o.mip = std::min (wt::numMips - 1, o.mip + (int) soft);  o.mip2 = std::min (wt::numMips - 1, o.mip + 1);  o.mipFrac = soft - std::floor (soft);
            }
            const float level = detail::clampf (op.level + d[oscDest (k, odLevel)], 0.0f, 1.5f);
            const float pm1 = detail::clampf (op.pm1 + d[oscDest (k, odPm1)], 0.0f, 1.0f) * 2.0f, pm2 = detail::clampf (op.pm2 + d[oscDest (k, odPm2)], 0.0f, 1.0f) * 2.0f;
            const float aux = detail::clampf (op.aux + d[oscDest (k, odAux)], 0.0f, 1.0f) * 2.0f * auxLevel;
            o.levelInc = (level - o.level) * inv;  o.pm1Inc = (pm1 - o.pm1) * inv;  o.pm2Inc = (pm2 - o.pm2) * inv;  o.auxInc = (aux - o.aux) * inv;
            if (first) { o.level = level;  o.pm1 = pm1;  o.pm2 = pm2;  o.aux = aux;  o.levelInc = o.pm1Inc = o.pm2Inc = o.auxInc = 0.0f; }

            // its own filter, set from the oscillator's note: to the left a low-pass from far above the note down to the note itself,
            // to the right a high-pass from two octaves under the note up to five octaves over it. The middle is no filter at all.
            const float fa = detail::clampf (op.filter + d[dOscFilter0 + k], -1.0f, 1.0f);
            const int fm = fa < 0.0f ? 1 : fa > 0.0f ? 2 : 0;
            if (fm != 0)
            {
                if (o.filMode == 0) { o.fil[0].reset();  o.fil[1].reset(); }
                const float f0 = detail::noteHz (base), amt = std::abs (fa);
                const float fc = f0 * (fm == 1 ? std::exp2 (10.0f * (1.0f - amt)) : std::exp2 (7.0f * amt - 2.0f));
                o.filG = std::tan (dsp::pi * detail::clampf (fc, 16.0f, 0.45f * os) / os);
            }
            o.filMode = fm;
        }

        // the phase-modulation oscillators
        for (int k = 0; k < numPm; ++k)
        {
            const auto& pp = P.pm[(size_t) k];
            const float semis = pp.fine * 0.01f + d[k == 0 ? dPm1Pitch : dPm2Pitch];
            const float hz = (pp.fixed ? 100.0f * pp.ratio : noteFreq * pp.ratio) * std::exp2 (semis * (1.0f / 12.0f));
            v.pmInc[k] = std::min (0.45f, hz / os);
            v.pmLevel[k] = detail::clampf (pp.level + d[k == 0 ? dPm1Level : dPm2Level], 0.0f, 1.0f);
            v.pmShape[k] = pp.shape;
        }

        // noise
        for (int k = 0; k < numNoise; ++k)
        {
            const auto& np = P.noise[(size_t) k];
            v.noiseOn[k] = np.on;  v.noiseType[k] = np.type;
            v.noiseLevel[k] = detail::clampf (np.level + d[k == 0 ? dNoise1Level : dNoise2Level], 0.0f, 1.0f);
            v.noiseColor[k] = detail::clamp01 (np.color + d[k == 0 ? dNoise1Color : dNoise2Color] + np.key * (v.pitch - 60.0f) * (1.0f / 48.0f));
            // its pitch: how many steps the generator takes for each sample (1: one, as it always did)
            const float semis = detail::clampf (np.pitch + d[k == 0 ? dNoise1Pitch : dNoise2Pitch] + (np.track ? notePitch - 60.0f : 0.0f), -48.0f, 36.0f);
            v.noisePitched[k] = std::abs (semis) >= 1.0e-4f;
            v.noiseStep[k] = v.noisePitched[k] ? std::exp2 (semis * (1.0f / 12.0f)) : 1.0f;
            v.noiseVol[k] = np.vol == 0.0f ? 1.0f : np.vol <= -48.0f ? 0.0f : std::pow (10.0f, np.vol * 0.05f);
            v.airLowK[k] = np.low == 0.0f ? 0.0f : std::pow (10.0f, np.low * 0.05f) - 1.0f;
        }

        // inserts and the filter
        dsp::InsCtx ctx;
        ctx.rate = os;
        v.parallelLive = 1;
        v.insAuxSrc = std::max (0, std::min (numAux - 1, P.osc[0].auxSrc));     // a Phase Mod insert "By Aux" hears the aux bus as oscillator 1 does
        for (int k = 0; k < numIns; ++k)
        {
            const auto& ip = P.ins[(size_t) k];
            v.insType[k] = ip.type;
            if (ip.type == itOff) continue;
            ctx.noteHz = ip.keytrack ? noteFreq : 261.63f;
            const float p1 = ip.p1 + d[insDest (k, 0)], p2 = ip.p2 + d[insDest (k, 1)];
            v.ins[k][0].configure (ip.type, p1, p2, ctx, ip.mode);  v.ins[k][1].configure (ip.type, p1, p2, ctx, ip.mode);
            v.insMode[k] = ip.mode;
            v.insMix[k] = detail::clamp01 (ip.mix + d[insDest (k, 2)]);
            if (k < 2) ++v.parallelLive;
        }
        v.filOn = P.filter.on;
        if (v.filOn)
        {
            float hz = P.filter.cutoff * std::exp2 (P.filter.keytrack * (v.pitch - 60.0f) * (1.0f / 12.0f) + d[dCutoff]);
            if (line && breathOpens (P.filter.type, P.filter.mode)) hz *= windBright;
            const float res = P.filter.res + d[dRes], third = P.filter.third + d[dFilThird];
            v.fil[0].configure (P.filter.type, P.filter.mode, hz, res, third);  v.fil[1].configure (P.filter.type, P.filter.mode, hz, res, third);
            v.filMix = detail::clamp01 (P.filter.mix + d[dFilMix]);
            v.filGain = std::pow (10.0f, P.filter.gain / 20.0f);
        }
        v.filFm = detail::clampf (P.filter.fm + d[dFilFm], 0.0f, 1.0f) * 4.0f;
        v.filFmSrc = std::max (0, std::min (numAux - 1, P.filter.fmSrc));
        for (int k = 0; k < 2; ++k)                                                // a modulator, as sound for the custom layout
        {
            const int ms = P.modAudio[(size_t) k];
            const float target = ms > sNone && ms < numSources ? s[ms] : 0.0f;
            v.modAudInc[k] = (target - v.modAud[k]) * inv;
            if (first) { v.modAud[k] = target;  v.modAudInc[k] = 0.0f; }
        }
        v.route = P.route;  v.fbTap = P.fbTap;
        v.fbAmt = detail::clampf (P.feedback + d[dFeedback], 0.0f, 1.0f) * 1.1f;

        // loudness and place
        float g = ampEnv * P.amp.level * (1.0f - P.amp.velocity + P.amp.velocity * v.velocity) * detail::clampf (1.0f + d[dAmp], 0.0f, 2.0f) * 0.4f;
        if (windActive()) g *= 1.0f - P.breathLevel + P.breathLevel * breath * std::sqrt (std::max (0.0f, breath));
        const float pan = detail::clampf (P.amp.pan + d[dPan], -1.0f, 1.0f);
        const float gl = g * detail::sinC (0.25f + (pan + 1.0f) * 0.125f) * 1.4142f, gr = g * detail::sinC ((pan + 1.0f) * 0.125f) * 1.4142f;
        v.gainLInc = (gl - v.gainL) * inv;  v.gainRInc = (gr - v.gainR) * inv;
        if (first) { v.gainLInc = v.gainRInc = 0.0f; }
    }

    // ---- per sample -----------------------------------------------------------------------------------------------------------------------
    static void insert (Voice& v, int k, float& l, float& r)
    {
        const int type = v.insType[k];
        if (type == itOff) return;
        float m = 0.0f;                                                            // what moves a Phase Mod insert in its modes 1 to 3
        if (type == itPhase && v.insMode[k] > 0) m = v.insMode[k] == 1 ? v.pmNow[0] : v.insMode[k] == 2 ? v.pmNow[1] : v.aux[v.insAuxSrc];
        const float yl = v.ins[k][0].process (type, l, m), yr = v.ins[k][1].process (type, r, m), mix = v.insMix[k];
        if (type == itOsc) { l += yl * mix;  r += yr * mix; }
        else               { l += (yl - l) * mix;  r += (yr - r) * mix; }
        v.aux[auxInsA + k] = 0.5f * (l + r);
    }
    static void filter (Voice& v, float& l, float& r)
    {
        if (! v.filOn) return;
        const float fm = v.filFm > 0.0f ? detail::clampf (1.0f + v.filFm * v.aux[v.filFmSrc], 0.05f, 8.0f) : 1.0f;
        const float yl = v.fil[0].process (l, fm), yr = v.fil[1].process (r, fm);
        l = (l + (yl - l) * v.filMix) * v.filGain;  r = (r + (yr - r) * v.filMix) * v.filGain;
        v.aux[auxFilter] = 0.5f * (l + r);
    }

    void renderVoice (Voice& v, float* outL, float* outR, int n)
    {
        const float os = (float) osRate;
        const dsp::AirSample* air[numNoise] = {};
        for (int k = 0; k < numNoise; ++k)
            if (v.noiseOn[k] && v.noiseType[k] == ntRecorded)
                if (const auto* a = userAir[k].load (std::memory_order_acquire); a != nullptr && a->ok()) air[k] = a;
        for (int i = 0; i < n; ++i)
        {
            // the modulating sines
            float pm[numPm];
            for (int k = 0; k < numPm; ++k)
            {
                v.pmPh[k] += v.pmInc[k];  if (v.pmPh[k] >= 1.0f) v.pmPh[k] -= 1.0f;
                const float ph = v.pmPh[k];
                pm[k] = (v.pmShape[k] == pmTriangle ? (ph < 0.25f ? 4.0f * ph : ph < 0.75f ? 2.0f - 4.0f * ph : 4.0f * ph - 4.0f) : detail::sinC (ph)) * v.pmLevel[k];
                v.pmNow[k] = pm[k];
            }
            // the wavetable oscillators: the odd ones (1, 3, 5, 7) are summed as one group and the even ones as another
            float ol[numWt], orr[numWt], g1l = 0.0f, g1r = 0.0f, g2l = 0.0f, g2r = 0.0f;
            for (int q = 0; q < v.numOn; ++q)
            {
                const int k = v.onIdx[q];
                auto& o = v.osc[k];
                o.level += o.levelInc;  o.pm1 += o.pm1Inc;  o.pm2 += o.pm2Inc;  o.aux += o.auxInc;
                const float push = pm[0] * o.pm1 + pm[1] * o.pm2 + v.aux[o.auxSrc] * o.aux;
                const uint32_t offset = std::abs (push) > 0.0f ? detail::u32 (push) : 0u;
                float sl = 0.0f, sr2 = 0.0f;
                for (int u = 0; u < o.uni; ++u)
                {
                    const uint32_t base = o.ph[u];
                    o.ph[u] = base + o.inc[u];
                    const uint32_t ph = base + offset;
                    const float s = detail::oscRead (o, u, base, o.rev ? 0u - ph : ph, v.rng);
                    sl += s * o.gl[u];  sr2 += s * o.gr[u];
                }
                if (o.filMode != 0)                                                    // its own filter
                {
                    o.fil[0].tick (sl, o.filG, 1.4142f);  o.fil[1].tick (sr2, o.filG, 1.4142f);
                    sl = o.filMode == 1 ? o.fil[0].lp : o.fil[0].hp;  sr2 = o.filMode == 1 ? o.fil[1].lp : o.fil[1].hp;
                }
                ol[k] = sl * o.level;  orr[k] = sr2 * o.level;
                v.aux[auxOfOsc (k)] = 0.5f * (ol[k] + orr[k]);
                if ((k & 1) == 0) { g1l += ol[k];  g1r += orr[k]; } else { g2l += ol[k];  g2r += orr[k]; }
            }
            float nz[numNoise] = {};
            for (int k = 0; k < numNoise; ++k)
                if (v.noiseOn[k])
                {
                    float y;
                    if (v.noiseType[k] == ntRecorded)                                  // the recording's air, read in between its samples
                    {
                        y = 0.0f;
                        if (const auto* a = air[k])
                        {
                            const int size = (int) a->data.size();
                            const float lowK = a->hasLow() ? v.airLowK[k] : 0.0f;      // the part under the lowest notes: up or down
                            const auto read = [a, size, lowK] (double at)              // 4-point Hermite: flat to the top of the air's band
                            {
                                const int i0 = std::clamp ((int) at, 0, size - 1);
                                const float t = (float) (at - i0);
                                const auto one = [&] (const std::vector<float>& d)
                                {
                                    const float ym = d[(size_t) std::max (0, i0 - 1)], y0 = d[(size_t) i0];
                                    const float y1 = d[(size_t) std::min (size - 1, i0 + 1)], y2 = d[(size_t) std::min (size - 1, i0 + 2)];
                                    const float c1 = 0.5f * (y1 - ym), c2 = ym - 2.5f * y0 + 2.0f * y1 - 0.5f * y2, c3 = 0.5f * (y2 - ym) + 1.5f * (y0 - y1);
                                    return ((c3 * t + c2) * t + c1) * t + y0;
                                };
                                return lowK != 0.0f ? one (a->data) + lowK * one (a->low) : one (a->data);
                            };
                            const double step = a->rate / os * v.noiseStep[k];
                            const bool looped = a->loopTo > a->loopFrom && a->loopTo <= size;
                            // While the note is held the air never runs out and never repeats: after it has played through once it goes
                            // on as stretches taken from random places in its loop, each crossfaded into the next (equal power).
                            const double loopLen = looped ? (double) (a->loopTo - a->loopFrom) : 0.0;
                            const double fade = std::min (std::clamp (loopLen / 8.0, 0.02 * a->rate, 0.1 * a->rate), loopLen / 4.0);
                            double& at = v.airPos[k];
                            if (! looped)
                            {
                                if (at < (double) size) { y = read (at);  at += step; }
                            }
                            else if (fade < 64.0)                                      // too short to cut up: plain loop
                            {
                                y = read (at);  at += step;
                                if (at >= (double) a->loopTo) at -= loopLen;
                            }
                            else
                            {
                                if (v.airNext[k] < 0.0) v.airNext[k] = (double) a->loopTo - fade;
                                if (v.airFade[k] < 0.0)
                                {
                                    y = read (at);  at += step;
                                    if (at >= v.airNext[k])                            // start the next stretch
                                    {
                                        auto& r = v.airRnd[k];
                                        r ^= r << 13;  r ^= r >> 17;  r ^= r << 5;
                                        const double room = std::max (0.0, loopLen - 3.0 * fade);
                                        v.airPosB[k] = (double) a->loopFrom + room * (double) (r >> 8) * (1.0 / 16777216.0);
                                        v.airFade[k] = 0.0;
                                    }
                                }
                                else
                                {
                                    const float th = (float) (v.airFade[k] / fade) * 1.5707963f;
                                    y = read (at) * std::cos (th) + read (v.airPosB[k]) * std::sin (th);
                                    at += step;  v.airPosB[k] += step;  v.airFade[k] += step;
                                    if (v.airFade[k] >= fade)
                                    {
                                        at = v.airPosB[k];  v.airFade[k] = -1.0;
                                        v.airNext[k] = at + fade;
                                    }
                                }
                            }
                            const float c = 0.02f + 0.98f * v.noiseColor[k] * v.noiseColor[k];   // Colour: a one-pole low-pass, open at 1
                            v.airLp[k] += c * (y - v.airLp[k]);
                            y = v.airLp[k];
                        }
                    }
                    else if (! v.noisePitched[k]) y = v.noise[k].tick (v.noiseType[k], v.noiseColor[k], os);
                    else                                                               // pitched: the generator runs faster or slower, read in between
                    {
                        v.noiseAt[k] += v.noiseStep[k];
                        while (v.noiseAt[k] >= 1.0f) { v.noiseAt[k] -= 1.0f;  v.noisePrev[k] = v.noiseCur[k];  v.noiseCur[k] = v.noise[k].tick (v.noiseType[k], v.noiseColor[k], os); }
                        y = v.noisePrev[k] + (v.noiseCur[k] - v.noisePrev[k]) * v.noiseAt[k];
                    }
                    nz[k] = y * v.noiseLevel[k] * v.noiseVol[k];
                }
            v.aux[auxNoise1] = nz[0];  v.aux[auxNoise2] = nz[1];
            v.modAud[0] += v.modAudInc[0];  v.modAud[1] += v.modAudInc[1];
            v.aux[auxModAudio] = v.modAud[0];  v.aux[auxModAudio + 1] = v.modAud[1];

            float fbl = v.fbAmt > 0.0f ? detail::tanhA (v.fbL) * v.fbAmt : 0.0f, fbr = v.fbAmt > 0.0f ? detail::tanhA (v.fbR) * v.fbAmt : 0.0f;
            if (params.fbHighPass && v.fbAmt > 0.0f)
            {
                v.fbLpL += (fbl - v.fbLpL) * fbHpCoef;  v.fbLpR += (fbr - v.fbLpR) * fbHpCoef;
                fbl -= v.fbLpL;  fbr -= v.fbLpR;
            }
            float l = 0.0f, r = 0.0f, sendL = 0.0f, sendR = 0.0f;
            switch (v.route)
            {
                case rInsFirst:
                    l = g1l + g2l + nz[0] + nz[1] + fbl;  r = g1r + g2r + nz[0] + nz[1] + fbr;
                    insert (v, 0, l, r);  insert (v, 1, l, r);  insert (v, 2, l, r);  filter (v, l, r);
                    break;
                case rFilterFirst:
                    l = g1l + g2l + nz[0] + nz[1] + fbl;  r = g1r + g2r + nz[0] + nz[1] + fbr;
                    filter (v, l, r);  insert (v, 0, l, r);  insert (v, 1, l, r);  insert (v, 2, l, r);
                    break;
                case rSplit:
                {
                    float al = g1l + nz[0] + fbl, ar = g1r + nz[0] + fbr, bl = g2l + nz[1], br = g2r + nz[1];
                    insert (v, 0, al, ar);  insert (v, 1, bl, br);
                    l = al + bl;  r = ar + br;
                    filter (v, l, r);  insert (v, 2, l, r);
                    break;
                }
                case rParallel:
                {
                    const float xl = g1l + g2l + nz[0] + nz[1] + fbl, xr = g1r + g2r + nz[0] + nz[1] + fbr;
                    float fl = xl, fr = xr;
                    filter (v, fl, fr);
                    l = fl;  r = fr;
                    for (int k = 0; k < 2; ++k)
                        if (v.insType[k] != itOff) { float al = v.insType[k] == itOsc ? 0.0f : xl, ar = v.insType[k] == itOsc ? 0.0f : xr;  insert (v, k, al, ar);  l += al;  r += ar; }
                    const float gPar = 1.0f / std::sqrt ((float) v.parallelLive);
                    l *= gPar;  r *= gPar;
                    insert (v, 2, l, r);
                    break;
                }
                case rDual:
                {
                    float al = g1l + nz[0] + fbl, ar = g1r + nz[0] + fbr, bl = g2l + nz[1], br = g2r + nz[1];
                    insert (v, 0, al, ar);  filter (v, al, ar);  insert (v, 1, bl, br);
                    l = al + bl;  r = ar + br;
                    insert (v, 2, l, r);
                    break;
                }
                case rCustom:
                {
                    float sl[numRouteSrcs] = {}, sr2[numRouteSrcs] = {};
                    for (int q = 0; q < v.numOn; ++q) { const int k = v.onIdx[q];  sl[k] = ol[k];  sr2[k] = orr[k]; }
                    sl[rsNoise1] = sr2[rsNoise1] = nz[0];  sl[rsNoise2] = sr2[rsNoise2] = nz[1];
                    for (int j = 0; j < 4; ++j) { sl[rsInsA + j] = v.nodeL[j];  sr2[rsInsA + j] = v.nodeR[j]; }
                    sl[rsFeedback] = fbl;  sr2[rsFeedback] = fbr;
                    sl[rsMod1] = sr2[rsMod1] = v.modAud[0];  sl[rsMod2] = sr2[rsMod2] = v.modAud[1];
                    auto sum = [&sl, &sr2] (int mask, float& xl, float& xr)
                    {
                        xl = xr = 0.0f;
                        for (int bit = 0; mask != 0 && bit < numRouteSrcs; ++bit, mask >>= 1) if ((mask & 1) != 0) { xl += sl[bit];  xr += sr2[bit]; }
                    };
                    for (int q = 0; q < 4; ++q)
                    {
                        const int node = routeOrder[q];
                        float xl, xr;
                        sum (params.routeMask[(size_t) node], xl, xr);
                        if (node < 3) insert (v, node, xl, xr); else filter (v, xl, xr);
                        sl[rsInsA + node] = v.nodeL[node] = xl;  sr2[rsInsA + node] = v.nodeR[node] = xr;
                    }
                    sum (params.routeMask[rdOut], l, r);
                    sum (params.routeMask[rdFeedback], sendL, sendR);
                    break;
                }
                default:
                    l = g1l + g2l + nz[0] + nz[1] + fbl;  r = g1r + g2r + nz[0] + nz[1] + fbr;
                    insert (v, 0, l, r);  insert (v, 1, l, r);  filter (v, l, r);  insert (v, 2, l, r);
                    break;
            }
            v.gainL += v.gainLInc;  v.gainR += v.gainRInc;
            const float yl = l * v.gainL, yr = r * v.gainR;
            v.aux[auxOut] = 0.5f * (yl + yr) * 2.5f;
            if (v.route == rCustom) { v.fbL = sendL;  v.fbR = sendR; }
            else if (v.fbTap == 0) { v.fbL = v.aux[auxFilter];  v.fbR = v.aux[auxFilter]; if (! v.filOn) { v.fbL = l; v.fbR = r; } }
            else if (v.fbTap == 1) { v.fbL = l;  v.fbR = r; }
            else                   { v.fbL = yl * 2.5f;  v.fbR = yr * 2.5f; }
            outL[i] += yl;  outR[i] += yr;
        }
    }

    double sr = 44100.0, osRate = 88200.0, hostBpm = 120.0, hostPpq = -1.0, songBeats = 0.0, beatsInBlock = 0.0;
    float dtMs = 0.18f, glideCoef = 1.0f, breathCoef = 1.0f, fbHpCoef = 0.01f;
    int routeOrder[4] = { 0, 1, 3, 2 };
    Voice voices[maxVoices];
    std::vector<Held> held;
    bool sustain = false, anyGate = false, perNotePressure = false, breathFound = false;   // anyGate: a note has started the shared envelopes and not all keys are up
    float sharedVelocity = 1.0f;                                                   // the velocity of the note that last started the shared envelopes
    uint64_t ageCounter = 0;
    float bend = 0.0f, bendTarget = 0.0f, wheel = 0.0f, wheelTarget = 0.0f, at = 0.0f, atTarget = 0.0f, breath = 0.0f, breathTarget = 0.0f, lastNote = -1.0f;
    float chBend[16] = {}, chPressure[16] = {}, chSlide[16] = {};
    bool windLine = false, biteOn = false;                                         // a wind controller's line is playing; its mouthpiece is bitten
    bool breathRouted = false;                                                     // a matrix row sends Breath to the filter's cutoff
    float biteAmount = 1.0f, lip = 0.0f, lipTarget = 0.0f, vibPhase = 0.0f, windVibrato = 0.0f, windGlideCoef = 1.0f, windBright = 1.0f;
    detail::ModState gmod[numMod];
    PerfState perf[numPerf];
    dsp::Rng grng;
    float gsrc[numSources] = {}, gdest[numDests] = {};
    int live[numSlots] = {}, numLive = 0, toTick = 0, remotePattern = -1;
    const Table* table[numWt] = {};
    std::atomic<const Table*> userTable[numWt];
    std::atomic<const dsp::AirSample*> userAir[numNoise];
    Decimator2x decL, decR;
    FxRack fx;
    float levelMeter = 0.0f;
};

} // namespace skweepy::star
