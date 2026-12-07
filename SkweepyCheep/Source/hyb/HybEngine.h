// Mockingbird: the playing engine. Two analysed sounds (A and B: see HybAnalysis.h) and four sliders that say where each
// ingredient of a note comes from:
//   CYCLES   the wave itself, read cycle by cycle from A's table, B's, or a hybrid of the two (see CycleMode);
//   PITCH    the pitch movement (each sound's curve as cents around its own middle pitch), laid over the played note;
//   AMP      the loudness movement;
//   ATTACK   the attack sample played at the front of the note.
// All of it happens on the waveform: cycles are crossfaded, alternated or spliced, never taken apart into partials.
// Framework-free; render() does not allocate or lock.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

#include "HybAnalysis.h"

namespace skweepy::hyb
{

enum CycleMode { cycleBlend = 0, cycleAlternate, cycleSplice, numCycleModes };
enum LoopMode  { loopOff = 0, loopForward, loopPingPong, numLoopModes };

struct Params
{
    float cycMix = 0.0f, pitchMix = 0.0f, ampMix = 0.0f, atkMix = 0.0f;   // 0 = all from A, 1 = all from B
    int   cycMode = cycleBlend;
    float pitchAmount = 1.0f;       // 0 = a dead-steady pitch, 1 = the curve as recorded, 2 = twice as wide
    float ampAmount = 1.0f;         // 0 = flat loudness, 1 = the curve as recorded
    float attackLevel = 1.0f;       // 0 = no attack sample
    float attackTrack = 1.0f;       // 0 = the attack always at its recorded pitch, 1 = it follows the key
    float speed = 1.0f;             // how fast a note moves through the sounds
    float loopStart = 0.5f;         // 0..1 of each sound: a held note goes round between here and the end
    int   loopMode = loopPingPong;
    float fadeInMs = 0.0f, releaseMs = 180.0f, glideMs = 60.0f;
    float bendRange = 2.0f, vibrato = 0.3f;   // semitones: the wheel's range, the mod wheel's vibrato depth
    float gain = 0.7f;
    bool  mono = false;
    // the analog side: everything here is off at these defaults (the plug-in's own defaults turn it on)
    int   octave = 0;               // the keyboard moved by whole octaves
    float sub = 0.0f;               // a sine an octave under the note
    float thick = 0.0f;             // two more copies of the cycles, detuned, one each side
    float drift = 0.0f;             // slow wandering of the pitch, voice by voice
    float drive = 0.0f;             // saturation in front of the filter
    float cutoff = 20000.0f, reso = 0.0f;    // a four-pole low-pass ladder
    // the wobble: one LFO in time with the song, and how far it moves three things
    float wobRate = 2.0f;           // cycles per beat
    float wobFilter = 0.0f;         // sweeps the filter down from the cutoff
    float wobMorph = 0.0f;          // sweeps the cycles from one sound toward the other
    float wobGrit = 0.0f;           // pumps the drive
};

class Engine
{
public:
    static constexpr int numVoices = 8, controlRate = 16;

    void prepare (double sampleRate)                 { sr = sampleRate; reset(); }
    void reset()                                     { for (auto& v : voices) v = Voice(); numHeld = 0; breathSm = 0.0f; }
    void setParams (const Params& p)                 { params = p; }
    // The sounds stay owned by the caller, who must keep them alive while they are set here. Either may be null.
    void setSounds (const Analysis* soundA, const Analysis* soundB)
    {
        if (soundA != a || soundB != b) for (auto& v : voices) v.active = false;
        a = soundA != nullptr && ! soundA->empty() ? soundA : nullptr;
        b = soundB != nullptr && ! soundB->empty() ? soundB : nullptr;
    }

    void noteOn (int note, float velocity, int channel = 0)
    {
        if (numHeld < (int) held.size()) held[(size_t) numHeld++] = note;
        noteChan[(size_t) (note & 127)] = (uint8_t) (channel & 15);
        if (params.mono)
        {
            Voice& v = voices[0];
            if (v.active && v.gate) { v.note = note; v.targetNote = (float) note; return; }      // legato: the note moves, nothing restarts
            start (v, note, velocity);
            return;
        }
        Voice* pick = nullptr;
        for (auto& v : voices) if (! v.active) { pick = &v; break; }
        if (pick == nullptr) { pick = &voices[0]; for (auto& v : voices) if (v.age > pick->age) pick = &v; }
        start (*pick, note, velocity);
    }

    void noteOff (int note)
    {
        for (int i = 0; i < numHeld; ++i)
            if (held[(size_t) i] == note) { for (int k = i; k + 1 < numHeld; ++k) held[(size_t) k] = held[(size_t) k + 1]; --numHeld; break; }
        if (params.mono)
        {
            Voice& v = voices[0];
            if (! v.active || v.note != note) return;
            if (numHeld > 0) { v.note = held[(size_t) numHeld - 1]; v.targetNote = (float) v.note; }
            else v.gate = false;
            return;
        }
        for (auto& v : voices) if (v.active && v.gate && v.note == note) v.gate = false;
    }

    void allNotesOff()                               { for (auto& v : voices) v.gate = false; numHeld = 0; }
    void setPitchBend (float minusOneToOne)          { bend = minusOneToOne; }
    void setMod (float v)                            { mod = v; }
    void setBreath (float v)                         { breath = v; breathSeen = true; }
    void setBreathUsed (bool used)                   { if (! used) breathSeen = false; breathAllowed = used; }
    // wind and MPE controllers (see midi/PolyMidi.h)
    void setChannelExpression (int ch, float bendSemitones, float pressure, float slide)
    {
        chanBend[(size_t) (ch & 15)] = bendSemitones;  chanPress[(size_t) (ch & 15)] = pressure;  chanSlide[(size_t) (ch & 15)] = slide;
    }
    void setPerNotePressure (bool on)                { perNote = on; }
    void setBreathOn (bool on)                       { breathSeen = on; }
    void setTempo (double beatsPerMinute)            { if (beatsPerMinute > 20.0 && beatsPerMinute < 400.0) bpm = beatsPerMinute; }
    float wobbleNow() const                          { return 0.5f + 0.5f * (float) std::cos (lfoPhase); }

    // for the display: where the newest sounding note is in each sound (0..1, or -1), and the output level
    float positionA() const                          { return shownA; }
    float positionB() const                          { return shownB; }
    float level() const                              { return shownLevel; }

    void render (float* left, float* right, int numSamples)
    {
        float peak = 0.0f;
        for (int i = 0; i < numSamples; ++i) left[i] = right[i] = 0.0f;
        lfoInc = 6.283185307179586 * (bpm / 60.0) * params.wobRate / sr;
        const Analysis* sa = a != nullptr ? a : b;                       // one sound missing: the other stands in for it
        const Analysis* sb = b != nullptr ? b : a;
        shownA = shownB = -1.0f;
        if (sa != nullptr)
        {
            const bool useBreath = breathAllowed && breathSeen;
            const float breathStep = 1.0f - std::exp (-1.0f / (0.012f * (float) sr));
            uint32_t newest = 0xffffffffu;
            for (auto& v : voices)
            {
                if (! v.active) continue;
                renderVoice (v, *sa, *sb, left, right, numSamples, useBreath, breathStep);
                ++v.age;
                if (v.active && v.age < newest) { newest = v.age; shownA = v.shownA; shownB = v.shownB; }
            }
            if (useBreath) for (int i = 0; i < numSamples; ++i) breathSm += (breath - breathSm) * breathStep;
        }
        for (int i = 0; i < numSamples; ++i)
        {
            left[i] *= params.gain;  right[i] *= params.gain;
            peak = std::max (peak, std::max (std::abs (left[i]), std::abs (right[i])));
        }
        lfoPhase = std::fmod (lfoPhase + lfoInc * numSamples, 6.283185307179586);
        shownLevel = peak;
        vibPhase += 6.283185307179586 * 5.5 * numSamples / sr;
        if (vibPhase > 6.283185307179586) vibPhase -= 6.283185307179586;
    }

private:
    struct Head { double t = 0.0; int dir = 1; bool ended = false; };
    struct Voice
    {
        bool active = false, gate = false;
        int note = 60;  float targetNote = 60.0f, curNote = 60.0f, velocity = 1.0f;
        uint32_t phase = 0, age = 0;
        Head ha, hb;
        double atkPosA = 0.0, atkPosB = 0.0, seconds = 0.0;
        float bodyStart = 0.0f, bodyFade = 0.005f;
        float env = 0.0f;                    // the release
        float amp = 0.0f, inc = 0.0f;        // smoothed between control ticks
        float altAcc = 0.0f;  bool useB = false, prevB = false;
        float shownA = -1.0f, shownB = -1.0f;
        int tick = 0;
        uint32_t ph2 = 0, ph3 = 0;  double subPhase = 0.0;
        float cm = 0.0f, cmStep = 0.0f, drv = 0.0f, grit = 0.0f, side = 0.0f, fG = 1.0f, fK = 0.0f;  bool filterOn = false;
        float driftCur = 0.0f, driftTarget = 0.0f;  int driftCount = 0;
        float press = 1.0f, levelNow = -1.0f;
        float z[2][4] {};
        // held between control ticks
        wt::Table::Pick pa, pb;  int mip = 0;  float ampTarget = 0.0f, incTarget = 0.0f, ampStep = 0.0f, incStep = 0.0f;
    };

    void start (Voice& v, int note, float velocity)
    {
        const bool wasActive = v.active;
        const float carry = wasActive ? v.curNote : (float) note;
        v = Voice();
        v.active = v.gate = true;
        v.note = note;  v.targetNote = (float) note;  v.curNote = params.mono && params.glideMs > 0.5f ? carry : (float) note;
        v.velocity = velocity;
        v.env = 1.0f;
        v.ph2 = random();  v.ph3 = random();  v.cm = -1.0f;
        bool others = false;
        for (auto& o : voices) others = others || (&o != &v && o.active && o.gate);
        if (! others && ! wasActive) lfoPhase = 0.0;                   // the first note of a phrase starts the wobble at its top
        const Analysis* sa = a != nullptr ? a : b;
        const Analysis* sb = b != nullptr ? b : a;
        if (sa == nullptr) { v.active = false; return; }
        if (params.attackLevel > 0.001f)
        {
            const float hz = 440.0f * std::pow (2.0f, ((float) note - 69.0f) / 12.0f);
            const float ra = std::pow (hz / sa->basePitch, params.attackTrack), rb = std::pow (hz / sb->basePitch, params.attackTrack);
            const float m = params.atkMix;
            v.bodyStart = (1.0f - m) * (sa->attackSeconds / ra) + m * (sb->attackSeconds / rb);
            v.bodyFade = std::max (0.003f, (1.0f - m) * (sa->attackOverlap / ra) + m * (sb->attackOverlap / rb));
        }
        else { v.bodyStart = 0.0f; v.bodyFade = 0.004f; }
    }

    static void advance (Head& h, const Analysis& s, double dt, const Params& p)
    {
        const double dur = std::max (0.001, (double) s.duration), ls = std::min (dur - 0.0005, (double) p.loopStart * dur);
        h.t += h.dir * dt;
        if (h.t >= dur)
        {
            if (p.loopMode == loopOff) { h.t = dur; h.ended = true; }
            else if (p.loopMode == loopForward) h.t = ls + std::fmod (h.t - dur, std::max (0.0005, dur - ls));
            else { h.dir = -1; h.t = std::max (ls, 2.0 * dur - h.t); }
        }
        else if (h.dir < 0 && h.t <= ls) { h.dir = 1; h.t = std::min (dur, 2.0 * ls - h.t); }
    }

    struct At { float pos01, cents, amp; };
    static At lookup (const Analysis& s, double t)
    {
        const int n = s.numCycles();
        if (n == 1) return { 0.0f, 0.0f, s.amp[0] };
        const auto it = std::upper_bound (s.time.begin(), s.time.end(), (float) t);
        int i = (int) (it - s.time.begin()) - 1;
        i = std::max (0, std::min (n - 2, i));
        const float span = s.time[(size_t) i + 1] - s.time[(size_t) i];
        const float f = span > 0.0f ? std::max (0.0f, std::min (1.0f, ((float) t - s.time[(size_t) i]) / span)) : 0.0f;
        const float hz = s.pitch[(size_t) i] + (s.pitch[(size_t) i + 1] - s.pitch[(size_t) i]) * f;
        return { ((float) i + f) / (float) (n - 1), 1200.0f * std::log2 (hz / s.basePitch), s.amp[(size_t) i] + (s.amp[(size_t) i + 1] - s.amp[(size_t) i]) * f };
    }

    static float attackAt (const Analysis& s, double pos)
    {
        const int n = (int) s.attack.size();
        const int i = (int) pos;
        if (i + 1 >= n) return 0.0f;
        const float f = (float) (pos - i);
        return s.attack[(size_t) i] + (s.attack[(size_t) i + 1] - s.attack[(size_t) i]) * f;
    }

    static float smooth (float x)                    { x = x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x; return x * x * (3.0f - 2.0f * x); }

    uint32_t random()                                { seed = seed * 1664525u + 1013904223u; return seed; }

    // one sample through the four-pole ladder (zero-delay feedback, the feedback path saturating)
    static float ladder (float x, float* z, float G, float k)
    {
        const float h = 1.0f - G;
        const float sigma = G * G * G * h * z[0] + G * G * h * z[1] + G * h * z[2] + h * z[3];
        float u = (x * (1.0f + 0.5f * k) - k * sigma) / (1.0f + k * G * G * G * G);
        u = u / (1.0f + 0.25f * std::abs (u));
        for (int n = 0; n < 4; ++n)
        {
            const float w = (u - z[n]) * G;
            u = w + z[n];
            z[n] = u + w;
        }
        return u;
    }

    void renderVoice (Voice& v, const Analysis& sa, const Analysis& sb, float* out, float* outR, int numSamples, bool useBreath, float breathStep)
    {
        const Params& p = params;
        const float releaseStep = std::exp (-1.0f / (std::max (1.0f, p.releaseMs) * 0.001f * (float) sr * 0.33f));
        const float glide = p.mono && p.glideMs > 0.5f ? 1.0f - std::exp (-(float) controlRate / (p.glideMs * 0.001f * (float) sr * 0.33f)) : 1.0f;
        const double dt = 1.0 / sr;
        const float detune = 0.004f + 0.009f * p.thick;
        const bool attackOn = p.attackLevel > 0.001f;
        float breathLocal = breathSm;
        for (int i = 0; i < numSamples; ++i)
        {
            if (v.tick == 0)                                               // ---- control tick
            {
                v.curNote += (v.targetNote - v.curNote) * glide;
                if (v.seconds >= v.bodyStart)
                {
                    advance (v.ha, sa, dt * controlRate * p.speed, p);
                    advance (v.hb, sb, dt * controlRate * p.speed, p);
                }
                const At xa = lookup (sa, v.ha.t), xb = lookup (sb, v.hb.t);
                v.shownA = xa.pos01;  v.shownB = xb.pos01;
                v.pa = sa.cycles.pick (xa.pos01);  v.pb = sb.cycles.pick (xb.pos01);
                const float cents = p.pitchAmount * (xa.cents + (xb.cents - xa.cents) * p.pitchMix);
                const float vib = p.vibrato * mod * (float) std::sin (vibPhase + 6.283185307179586 * 5.5 * v.seconds);
                if (--v.driftCount <= 0) { v.driftCount = 1200 + (int) (random() % 1800u); v.driftTarget = (float) (random() >> 8) * (2.0f / 16777216.0f) - 1.0f; }
                v.driftCur += (v.driftTarget - v.driftCur) * 0.0015f;
                const size_t ch = noteChan[(size_t) (v.note & 127)];
                v.press += ((perNote ? chanPress[ch] : 1.0f) - v.press) * 0.25f;
                const float semis = chanBend[ch] + v.curNote - 69.0f + 12.0f * (float) p.octave + bend * p.bendRange + vib + cents / 100.0f + p.drift * 0.09f * v.driftCur;
                // the wobble, where it is at this sample (1 at its top)
                const float wob = 0.5f + 0.5f * (float) std::cos (lfoPhase + lfoInc * i);
                const float cmTarget = std::max (0.0f, std::min (1.0f, p.cycMix + (p.cycMix < 0.5f ? 1.0f : -1.0f) * p.wobMorph * (1.0f - wob)));
                if (v.cm < 0.0f) v.cm = cmTarget;
                v.cmStep = (cmTarget - v.cm) / (float) controlRate;
                v.drv = p.drive;  v.grit = p.wobGrit * wob;
                v.side = std::min (1.0f, p.thick * 1.6f);
                v.filterOn = p.cutoff < 19000.0f || p.wobFilter > 0.001f;
                v.levelNow = perNote ? v.press * std::sqrt (v.press) : -1.0f;
                if (v.filterOn)
                {
                    const float fc = p.cutoff * std::pow (2.0f, -4.5f * p.wobFilter * (1.0f - wob) + 2.5f * chanSlide[ch] + 0.35f * (v.curNote + 12.0f * (float) p.octave - 60.0f) / 12.0f);
                    const float g = std::tan (3.14159265f * std::max (25.0f, std::min (0.45f * (float) sr, fc)) / (float) sr);
                    v.fG = g / (1.0f + g);  v.fK = 3.8f * p.reso;
                }
                v.incTarget = std::min (0.45f, 440.0f * std::pow (2.0f, semis / 12.0f) / (float) sr);
                v.mip = wt::Table::mipFor (v.incTarget);
                float curve = xa.amp + (xb.amp - xa.amp) * p.ampMix;
                curve = 1.0f + p.ampAmount * (curve - 1.0f);
                if (p.loopMode == loopOff && (v.ha.ended || v.hb.ended) && ((v.ha.ended && p.ampMix < 0.5f) || (v.hb.ended && p.ampMix >= 0.5f))) v.gate = false;
                const float bodyIn = smooth ((float) (v.seconds - v.bodyStart) / v.bodyFade);
                const float fade = p.fadeInMs > 0.5f ? smooth ((float) v.seconds / (p.fadeInMs * 0.001f)) : 1.0f;
                v.ampTarget = curve * bodyIn * fade;
                if (v.seconds <= 0.0) { v.amp = v.ampTarget; v.inc = v.incTarget; }
                v.ampStep = (v.ampTarget - v.amp) / (float) controlRate;
                v.incStep = (v.incTarget - v.inc) / (float) controlRate;
            }
            v.tick = (v.tick + 1) % controlRate;
            v.amp += v.ampStep;  v.inc += v.incStep;  v.cm += v.cmStep;
            const float cm = v.cm;

            // ---- the cycle
            const uint32_t before = v.phase;
            v.phase += (uint32_t) (int64_t) ((double) v.inc * wt::phaseScale);
            if (v.phase < before)                                          // a new cycle starts: whose turn is it?
            {
                v.prevB = v.useB;
                v.altAcc += cm;
                if (v.altAcc >= 0.999f) { v.altAcc -= 1.0f; v.useB = true; } else v.useB = false;
            }
            auto readAt = [&] (uint32_t ph)
            {
                const float frac = (float) ph * (1.0f / 4294967296.0f);
                float wB = cm;                                             // how much of this sample is B's cycle
                if (p.cycMode == cycleAlternate)
                {
                    const float edge = smooth (frac * 32.0f);              // the first 3% of the cycle leans on the cycle before
                    wB = (v.prevB ? 1.0f : 0.0f) * (1.0f - edge) + (v.useB ? 1.0f : 0.0f) * edge;
                }
                else if (p.cycMode == cycleSplice)
                {
                    const float split = 1.0f - cm, width = 0.03f;          // A up to the split, B after it, seams smoothed
                    wB = cm <= 0.001f ? 0.0f : cm >= 0.999f ? 1.0f : smooth ((frac - split) / width + 0.5f) * (1.0f - smooth ((frac - (1.0f - width)) / width));
                }
                float x = 0.0f;
                if (wB < 0.999f) x += (1.0f - wB) * sa.bodyGain * sa.cycles.read (v.pa, ph, v.mip);
                if (wB > 0.001f) x += wB * sb.bodyGain * sb.cycles.read (v.pb, ph, v.mip);
                return x;
            };
            float s = readAt (v.phase) * v.amp, sR = s;
            if (v.side > 0.001f)                                           // thickness: a detuned copy each side
            {
                v.ph2 += (uint32_t) (int64_t) ((double) v.inc * (1.0 + detune) * wt::phaseScale);
                v.ph3 += (uint32_t) (int64_t) ((double) v.inc * (1.0 - detune) * wt::phaseScale);
                const float norm = 1.0f / std::sqrt (1.0f + v.side * v.side);
                const float c = s;
                s = (c + v.side * v.amp * readAt (v.ph2)) * norm;
                sR = (c + v.side * v.amp * readAt (v.ph3)) * norm;
            }
            // ---- the attack sample
            if (attackOn)
            {
                const float hz = v.inc * (float) sr;
                if (p.atkMix < 0.999f)
                {
                    const float at = (1.0f - p.atkMix) * p.attackLevel * attackAt (sa, v.atkPosA);
                    s += at;  sR += at;
                    v.atkPosA += sa.sampleRate / sr * std::pow (hz / sa.basePitch, p.attackTrack);
                }
                if (p.atkMix > 0.001f)
                {
                    const float at = p.atkMix * p.attackLevel * attackAt (sb, v.atkPosB);
                    s += at;  sR += at;
                    v.atkPosB += sb.sampleRate / sr * std::pow (hz / sb.basePitch, p.attackTrack);
                }
            }

            if (v.drv > 0.001f)                                            // drive: a lopsided saturation, as valves and transistors give
            {
                const float g = 1.0f + 7.0f * v.drv, bias = 0.12f * std::min (1.0f, v.drv), off = std::tanh (bias), comp = 1.0f / (1.0f + 2.0f * v.drv);
                s = (std::tanh (s * g + bias) - off) * comp * 1.6f;
                sR = (std::tanh (sR * g + bias) - off) * comp * 1.6f;
            }
            if (v.filterOn) { s = ladder (s, v.z[0], v.fG, v.fK);  sR = ladder (sR, v.z[1], v.fG, v.fK); }
            if (v.grit > 0.001f)                                           // the wobble's grit: after the filter, so its bite is not smoothed away
            {
                const float g = 1.5707963f * (1.0f + 14.0f * v.grit);        // a wavefolder: the wave bends back on itself
                s = std::sin (s * g) * 0.6366f;
                sR = std::sin (sR * g) * 0.6366f;
            }

            if (p.sub > 0.001f)                                            // the sub: a clean sine an octave under, past the filter and the grit
            {
                v.subPhase += 0.5 * (double) v.inc;
                if (v.subPhase >= 1.0) v.subPhase -= 1.0;
                const float sub = 1.5f * p.sub * v.amp * (float) std::sin (6.283185307179586 * v.subPhase);
                s += sub;  sR += sub;
            }


            if (! v.gate) v.env *= releaseStep;
            float level = v.env;
            if (v.levelNow >= 0.0f) level *= v.levelNow;                   // MPE: this note's own pressure
            else if (useBreath) { breathLocal += (breath - breathLocal) * breathStep; level *= breathLocal; }
            else level *= v.velocity;
            out[i] += s * level;  outR[i] += sR * level;
            v.seconds += dt;
            if (v.env < 0.0003f) { v.active = false; break; }
        }
    }

    double sr = 44100.0, vibPhase = 0.0, bpm = 120.0, lfoPhase = 0.0, lfoInc = 0.0;
    uint32_t seed = 0x2545f491u;
    Params params;
    const Analysis* a = nullptr;
    const Analysis* b = nullptr;
    std::array<Voice, numVoices> voices;
    std::array<int, 16> held {};
    std::array<uint8_t, 128> noteChan {};
    std::array<float, 16> chanBend {}, chanPress {}, chanSlide {};
    bool perNote = false;
    int numHeld = 0;
    float bend = 0.0f, mod = 0.0f, breath = 0.0f, breathSm = 0.0f;
    bool breathSeen = false, breathAllowed = true;
    float shownA = -1.0f, shownB = -1.0f, shownLevel = 0.0f;
};

} // namespace skweepy::hyb
