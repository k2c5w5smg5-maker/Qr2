// Mockingbird: the playing engine. Two analysed sounds (A and B: see HybAnalysis.h) and four sliders that say where each
// ingredient of a note comes from:
//   CYCLES   the wave itself, read cycle by cycle from A's table, B's, or a hybrid of the two (see CycleMode);
//   PITCH    the pitch movement (each sound's curve as cents around its own middle pitch), laid over the played note;
//   AMP      the loudness movement;
//   ATTACK   the attack sample played at the front of the note.
// Blend, Alternate and Splice work on the waveform: cycles are crossfaded, alternated or spliced. Morph makes ONE new wave whose
// harmonics lie between the two sounds' (each harmonic's level and phase moved part of the way from A's to B's), so the result
// is a single in-between sound, not the two heard together.
// Framework-free; render() does not allocate or lock.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <vector>

#include "HybAnalysis.h"

namespace skweepy::hyb
{

enum CycleMode { cycleBlend = 0, cycleAlternate, cycleSplice, cycleMorph, numCycleModes };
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
};

class Engine
{
public:
    static constexpr int numVoices = 8, controlRate = 16;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        for (auto& m : morphWave) m.assign ((size_t) morphSize + 1, 0.0f);
        morphSpec.assign ((size_t) morphSize, std::complex<double> (0.0, 0.0));
        reset();
    }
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
    // wind and MPE controllers (see midi/PolyMidi.h): each note takes the bend and pressure of the channel it came in on
    void setChannelExpression (int ch, float bendSemitones, float pressure, float)
    {
        chanBend[(size_t) (ch & 15)] = bendSemitones;  chanPress[(size_t) (ch & 15)] = pressure;
    }
    void setPerNotePressure (bool on)                { perNote = on; }
    void setBreathOn (bool on)                       { breathSeen = on; }

    // for the display: where the newest sounding note is in each sound (0..1, or -1), and the output level
    float positionA() const                          { return shownA; }
    float positionB() const                          { return shownB; }
    float level() const                              { return shownLevel; }

    void render (float* left, float* right, int numSamples)
    {
        float peak = 0.0f;
        for (int i = 0; i < numSamples; ++i) left[i] = 0.0f;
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
                renderVoice (v, *sa, *sb, left, numSamples, useBreath, breathStep);
                ++v.age;
                if (v.active && v.age < newest) { newest = v.age; shownA = v.shownA; shownB = v.shownB; }
            }
            if (useBreath) for (int i = 0; i < numSamples; ++i) breathSm += (breath - breathSm) * breathStep;
        }
        for (int i = 0; i < numSamples; ++i)
        {
            const float s = left[i] * params.gain;
            left[i] = right[i] = s;
            peak = std::max (peak, std::abs (s));
        }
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
        float press = 1.0f, levelNow = -1.0f;
        float bodyStart = 0.0f, bodyFade = 0.005f;
        float env = 0.0f;                    // the release
        float amp = 0.0f, inc = 0.0f;        // smoothed between control ticks
        float altAcc = 0.0f;  bool useB = false, prevB = false;
        float shownA = -1.0f, shownB = -1.0f;
        int tick = 0;
        int morphAge = 0, morphNewest = 0;  bool morphReady = false;     // Morph: two waves, the older fading into the newer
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

    // Morph: one cycle whose every harmonic lies between A's and B's. The level moves on a decibel scale (so a harmonic only
    // one sound has fades, it is not simply added) and the phase turns the short way round from A's to B's.
    static constexpr int morphSize = 2048, morphShift = 21, morphEvery = 256;
    void buildMorph (Voice& v, const Analysis& sa, const Analysis& sb, float m)
    {
        const int harmonics = std::max (1, std::min (morphHarmonics, (int) (0.45f / std::max (1.0e-5f, v.incTarget))));
        const int a0 = v.pa.f0, a1 = std::min (sa.numCycles() - 1, a0 + 1), b0 = v.pb.f0, b1 = std::min (sb.numCycles() - 1, b0 + 1);
        const float fa = v.pa.blend ? v.pa.frac : 0.0f, fb = v.pb.blend ? v.pb.frac : 0.0f;
        const float* la0 = sa.logs (a0);  const float* la1 = sa.logs (a1);  const float* lb0 = sb.logs (b0);  const float* lb1 = sb.logs (b1);
        const float* ma0 = sa.levels (a0);  const float* ma1 = sa.levels (a1);  const float* mb0 = sb.levels (b0);  const float* mb1 = sb.levels (b1);
        const float* pa = sa.phases (fa < 0.5f ? a0 : a1);  const float* pb = sb.phases (fb < 0.5f ? b0 : b1);
        std::fill (morphSpec.begin(), morphSpec.end(), std::complex<double> (0.0, 0.0));
        double ea = 0.0, eb = 0.0, em = 0.0;
        for (int k = 0; k < harmonics; ++k)
        {
            const float levelA = ma0[k] + (ma1[k] - ma0[k]) * fa, levelB = mb0[k] + (mb1[k] - mb0[k]) * fb;
            const float logA = la0[k] + (la1[k] - la0[k]) * fa, logB = lb0[k] + (lb1[k] - lb0[k]) * fb;
            const float level = m <= 0.0005f ? levelA : m >= 0.9995f ? levelB : std::exp (logA + (logB - logA) * m);
            float turn = pb[k] - pa[k];
            if (turn > 3.14159265f) turn -= 6.2831853f; else if (turn < -3.14159265f) turn += 6.2831853f;
            const float phase = pa[k] + turn * m;
            ea += (double) levelA * levelA;  eb += (double) levelB * levelB;  em += (double) level * level;
            const std::complex<double> h (0.5 * level * std::cos (phase), 0.5 * level * std::sin (phase));
            morphSpec[(size_t) k + 1] = h;
            morphSpec[(size_t) (morphSize - 1 - k)] = std::conj (h);
        }
        wt::fft (morphSpec.data(), morphSize, true);
        const float keep = em > 1.0e-12 ? (float) std::sqrt (((1.0 - m) * ea + m * eb) / em) : 1.0f;    // as loud as the two it lies between
        const size_t vi = (size_t) (&v - voices.data()) * 2;
        const int target = v.morphReady ? 1 - v.morphNewest : 0;
        float* w = morphWave[vi + (size_t) target].data();
        for (int i = 0; i < morphSize; ++i) w[i] = (float) morphSpec[(size_t) i].real() * keep;
        w[morphSize] = w[0];
        if (! v.morphReady) { morphWave[vi + 1] = morphWave[vi];  v.morphAge = morphEvery; }             // the first: nothing to fade from
        else v.morphAge = 0;
        v.morphNewest = target;  v.morphReady = true;
    }

    static float smooth (float x)                    { x = x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x; return x * x * (3.0f - 2.0f * x); }

    void renderVoice (Voice& v, const Analysis& sa, const Analysis& sb, float* out, int numSamples, bool useBreath, float breathStep)
    {
        const Params& p = params;
        const float releaseStep = std::exp (-1.0f / (std::max (1.0f, p.releaseMs) * 0.001f * (float) sr * 0.33f));
        const float glide = p.mono && p.glideMs > 0.5f ? 1.0f - std::exp (-(float) controlRate / (p.glideMs * 0.001f * (float) sr * 0.33f)) : 1.0f;
        const double dt = 1.0 / sr;
        const float cm = p.cycMix;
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
                const size_t ch = noteChan[(size_t) (v.note & 127)];
                v.press += ((perNote ? chanPress[ch] : 1.0f) - v.press) * 0.25f;
                v.levelNow = perNote ? v.press * std::sqrt (v.press) : -1.0f;
                const float semis = chanBend[ch] + v.curNote - 69.0f + bend * p.bendRange + vib + cents / 100.0f;
                v.incTarget = std::min (0.45f, 440.0f * std::pow (2.0f, semis / 12.0f) / (float) sr);
                v.mip = wt::Table::mipFor (v.incTarget);
                if (p.cycMode == cycleMorph && ! morphWave[0].empty() && (! v.morphReady || v.morphAge >= morphEvery))
                    buildMorph (v, sa, sb, cm);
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
            v.amp += v.ampStep;  v.inc += v.incStep;

            // ---- the cycle
            const uint32_t before = v.phase;
            v.phase += (uint32_t) (int64_t) ((double) v.inc * wt::phaseScale);
            if (v.phase < before)                                          // a new cycle starts: whose turn is it?
            {
                v.prevB = v.useB;
                v.altAcc += cm;
                if (v.altAcc >= 0.999f) { v.altAcc -= 1.0f; v.useB = true; } else v.useB = false;
            }
            const float frac = (float) v.phase * (1.0f / 4294967296.0f);
            float wB = cm;                                                 // how much of this sample is B's cycle
            if (p.cycMode == cycleAlternate)
            {
                const float edge = smooth (frac * 32.0f);                  // the first 3% of the cycle leans on the cycle before
                wB = (v.prevB ? 1.0f : 0.0f) * (1.0f - edge) + (v.useB ? 1.0f : 0.0f) * edge;
            }
            else if (p.cycMode == cycleSplice)
            {
                const float split = 1.0f - cm, width = 0.03f;              // A up to the split, B after it, seams smoothed
                wB = cm <= 0.001f ? 0.0f : cm >= 0.999f ? 1.0f : smooth ((frac - split) / width + 0.5f) * (1.0f - smooth ((frac - (1.0f - width)) / width));
            }
            float s = 0.0f;
            if (p.cycMode == cycleMorph && v.morphReady)
            {
                const size_t vi = (size_t) (&v - voices.data()) * 2;
                const float* now = morphWave[vi + (size_t) v.morphNewest].data();
                const float* was = morphWave[vi + (size_t) (1 - v.morphNewest)].data();
                const uint32_t at = v.phase >> morphShift;
                const float f = (float) (v.phase & ((1u << morphShift) - 1u)) * (1.0f / (float) (1u << morphShift));
                const float x1 = now[at] + (now[at + 1] - now[at]) * f, x0 = was[at] + (was[at + 1] - was[at]) * f;
                const float fadeIn = std::min (1.0f, (float) v.morphAge / (float) morphEvery);
                s = (x0 + (x1 - x0) * fadeIn) * (sa.bodyGain + (sb.bodyGain - sa.bodyGain) * cm);
                ++v.morphAge;
            }
            else
            {
                if (wB < 0.999f) s += (1.0f - wB) * sa.bodyGain * sa.cycles.read (v.pa, v.phase, v.mip);
                if (wB > 0.001f) s += wB * sb.bodyGain * sb.cycles.read (v.pb, v.phase, v.mip);
            }
            s *= v.amp;

            // ---- the attack sample
            if (attackOn)
            {
                const float hz = v.inc * (float) sr;
                if (p.atkMix < 0.999f)
                {
                    s += (1.0f - p.atkMix) * p.attackLevel * attackAt (sa, v.atkPosA);
                    v.atkPosA += sa.sampleRate / sr * std::pow (hz / sa.basePitch, p.attackTrack);
                }
                if (p.atkMix > 0.001f)
                {
                    s += p.atkMix * p.attackLevel * attackAt (sb, v.atkPosB);
                    v.atkPosB += sb.sampleRate / sr * std::pow (hz / sb.basePitch, p.attackTrack);
                }
            }

            if (! v.gate) v.env *= releaseStep;
            float level = v.env;
            if (v.levelNow >= 0.0f) level *= v.levelNow;                   // MPE: this note's own pressure
            else if (useBreath) { breathLocal += (breath - breathLocal) * breathStep; level *= breathLocal; }
            else level *= v.velocity;
            out[i] += s * level;
            v.seconds += dt;
            if (v.env < 0.0003f) { v.active = false; break; }
        }
    }

    double sr = 44100.0, vibPhase = 0.0;
    Params params;
    const Analysis* a = nullptr;
    const Analysis* b = nullptr;
    std::array<Voice, numVoices> voices;
    std::array<std::vector<float>, numVoices * 2> morphWave;
    std::vector<std::complex<double>> morphSpec;
    std::array<int, 16> held {};
    std::array<uint8_t, 128> noteChan {};
    std::array<float, 16> chanBend {}, chanPress {};
    bool perNote = false;
    int numHeld = 0;
    float bend = 0.0f, mod = 0.0f, breath = 0.0f, breathSm = 0.0f;
    bool breathSeen = false, breathAllowed = true;
    float shownA = -1.0f, shownB = -1.0f, shownLevel = 0.0f;
};

} // namespace skweepy::hyb
