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
    float cycMix = 0.0f, pitchMix = 0.0f, ampMix = 0.0f, atkMix = 0.0f;   // 0 = all from A, 1 = all from B (used when advanced is on)
    // ---- Blend: where each note sits between A and B
    float blend = 0.0f;             // the main blend: every part follows it when advanced is off
    bool  advanced = false;         // on: each part has its own amount (cycMix, pitchMix, ampMix, atkMix)
    float xyX = 0.0f, xyY = 0.0f;   // the XY pad: X pushes the timbre (cycles, attack) toward B, Y the movement (pitch and amp curves)
    float timeAmt = 0.0f;           // Blend over Time: how far the blend travels across the note (-1..1)
    float timeMs = 1000.0f;         //   ... and how long it takes
    float timeCurve = 0.0f;         //   ... its shape: below 0 it moves early, above 0 late
    float velAmt = 0.0f;            // Blend over Velocity: a full-velocity note moves this far (-1..1)
    float keyAmt = 0.0f;            // Blend over Note Range: from keyLo (no move) to keyHi (this far)
    int   keyLo = 36, keyHi = 96;
    bool  modCyc = true, modPitch = true, modAmp = true, modAtk = true;   // which parts the time / velocity / key moves reach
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
    float breathBright = 0.5f;      // a wind controller only: how much a softer breath darkens the tone (0 = not at all)
};

class Engine
{
public:
    struct Blends { float c, p, a, t; };            // where a note's cycles, pitch curve, amp curve and attack sit between A (0) and B (1)
    static constexpr int numVoices = 16, controlRate = 16;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        for (auto& m : morphWave) m.assign ((size_t) morphSize + 1, 0.0f);
        morphSpec.assign ((size_t) morphSize, std::complex<double> (0.0, 0.0));
        reset();
    }
    void reset()                                     { for (auto& v : voices) v = Voice(); numHeld = 0; breathSm = 0.0f; windVoice = -1; }
    void setParams (const Params& p)                 { params = p; }
    // The sounds stay owned by the caller, who must keep them alive while they are set here. Either may be null.
    void setSounds (const Analysis* soundA, const Analysis* soundB)
    {
        if (soundA == rawA && soundB == rawB) return;
        rawA = soundA; rawB = soundB;
        for (auto& v : voices) v.active = false;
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
    // Breath is expected even before any has arrived (the Breath menu on "On"): silent until the breath comes.
    void setBreathExpected (bool on)                 { breathForced = on; }

    // ---- a wind instrument's one line (see midi/PolyMidi.h). While it plays, the line is ONE legato voice, whatever the Mono
    // switch says: a tongued note starts it, a slur moves its pitch and restarts nothing, the breath stopping releases it.
    // That voice also gets the lip's vibrato (at least windVibrato deep) and a tone that opens with the breath.
    static constexpr float windVibrato = 0.35f;      // semitones at full lip, when the Vibrato knob is set lower than that
    static constexpr float windBiteGlideMs = 250.0f; // a full bite's glide where the preset does not glide by itself (or the Glide knob, if longer)

    // on: the notes of the other way of playing are let go. A key note that is already sounding the line's note is kept, and
    // becomes the wind voice (no second attack).
    void setWindPlaying (bool on, int lineNote = -1)
    {
        if (on == windOn) return;
        windOn = on;  numHeld = 0;  windVoice = -1;
        for (size_t i = 0; i < voices.size(); ++i)
        {
            Voice& v = voices[i];
            if (on && windVoice < 0 && v.active && v.gate && v.note == lineNote) { v.wind = true;  v.glideMs = 0.0f;  windVoice = (int) i; }
            else v.gate = false;
        }
    }
    bool windPlaying() const                         { return windOn; }

    // legato false: a tongued note. true: a slur; the sounding voice goes to the new note over glideMs (0: at once).
    void windNoteOn (int note, float velocity, bool legato, float glideMs = 0.0f)
    {
        if (legato && windVoice >= 0)
        {
            Voice& v = voices[(size_t) windVoice];
            if (v.active && v.gate && v.wind) { v.note = note;  v.targetNote = (float) note;  v.glideMs = glideMs;  return; }
        }
        // one line: what is left of the note before makes way quickly (its tail would come back up with the new breath)
        for (auto& v : voices) if (v.active && v.wind) { v.gate = false;  v.choke = true; }
        Voice* pick = nullptr;
        for (auto& v : voices) if (! v.active) { pick = &v; break; }
        if (pick == nullptr) { pick = &voices[0]; for (auto& v : voices) if (v.age > pick->age) pick = &v; }
        start (*pick, note, velocity);
        pick->curNote = (float) note;  pick->wind = true;
        windVoice = (int) (pick - voices.data());
    }
    void windNoteOff()
    {
        if (windVoice >= 0 && voices[(size_t) windVoice].wind) voices[(size_t) windVoice].gate = false;
    }
    int numSounding() const                          { int n = 0;  for (const auto& v : voices) if (v.active) ++n;  return n; }

    // for the display: where the newest sounding note is in each sound (0..1, or -1), and the output level
    float positionA() const                          { return shownA; }
    float positionB() const                          { return shownB; }
    float level() const                              { return shownLevel; }

    // for the MAP panel: the movement inside the newest sounding note, as of the last render. With no note they are at rest,
    // but the vibrato goes on turning.
    //   Over Time     0..1    how far along its Blend over Time trip the note is (its Time and Curve; the Amount is not in it)
    //   Vibrato      -1..+1   the vibrato's swing, as deep as the mod wheel (or the lip sensor) has it
    //   Amp Curve     0..1    the loudness movement where the note is now, between A's and B's by its blend, dying away with the release
    //   Pitch Curve  -1..+1   the pitch movement there (a quarter tone either way is the full swing)
    enum Modulator { modOverTime = 0, modVibrato, modAmpCurve, modPitchCurve, numModulators };
    float modulatorNow (int i) const                 { return i >= 0 && i < numModulators ? modNow[(size_t) i] : 0.0f; }

    void render (float* left, float* right, int numSamples)
    {
        float peak = 0.0f;
        for (int i = 0; i < numSamples; ++i) left[i] = 0.0f;
        const Analysis* sa = a != nullptr ? a : b;                       // one sound missing: the other stands in for it
        const Analysis* sb = b != nullptr ? b : a;
        shownA = shownB = -1.0f;
        shown = { -1.0f, -1.0f, -1.0f, -1.0f };
        if (gainSm < 0.0f) gainSm = params.gain;
        if (sa != nullptr)
        {
            const bool useBreath = breathAllowed && (breathSeen || breathForced);
            const float breathStep = 1.0f - std::exp (-1.0f / (0.012f * (float) sr));
            uint32_t newest = 0xffffffffu;
            const Voice* newestVoice = nullptr;
            for (auto& v : voices)
            {
                if (! v.active) continue;
                renderVoice (v, *sa, *sb, left, numSamples, useBreath, breathStep);
                ++v.age;
                if (v.active && v.age < newest) { newest = v.age; shownA = v.shownA; shownB = v.shownB; shown = { v.bc, v.bp, v.ba, v.bt }; newestVoice = &v; }
            }
            readModulators (newestVoice, sa, sb);
            if (useBreath) for (int i = 0; i < numSamples; ++i) breathSm += (breath - breathSm) * breathStep;
        }
        else readModulators (nullptr, nullptr, nullptr);
        const float gainStep = 1.0f - std::exp (-1.0f / (0.01f * (float) sr));
        for (int i = 0; i < numSamples; ++i)
        {
            gainSm += (params.gain - gainSm) * gainStep;               // the volume glides: no steps when it is moved
            const float s = left[i] * gainSm;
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
        bool wind = false, choke = false;    // a wind instrument's line; its note before, fading out fast
        float glideMs = 0.0f;                // wind: the glide of the slur it is in
        float lp1 = 0.0f, lp2 = 0.0f, lpA = 1.0f, lpMix = 0.0f;   // wind: the tone that opens with the breath
        float shownA = -1.0f, shownB = -1.0f;
        float bc = 0.0f, bp = 0.0f, ba = 0.0f, bt = 0.0f;   // this note's blends (cycles, pitch, amp, attack), smoothed
        int tick = 0;
        int morphAge = 0, morphNewest = 0;  bool morphReady = false;     // Morph: two waves, the older fading into the newer
        // held between control ticks
        wt::Table::Pick pa, pb;  int mip = 0;  float ampTarget = 0.0f, incTarget = 0.0f, ampStep = 0.0f, incStep = 0.0f;
    };

    // where this note's four parts sit between A and B right now: the base amounts, the time / velocity / key moves and the XY pad
    Blends blendTargets (const Voice& v) const
    {
        const Params& p = params;
        auto clamp01 = [] (float x) { return x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x; };
        float timeMove = 0.0f;
        if (std::abs (p.timeAmt) > 1.0e-4f)
        {
            const float x = p.timeMs > 1.0f ? clamp01 ((float) (v.seconds * 1000.0) / p.timeMs) : 1.0f;
            timeMove = p.timeAmt * std::pow (x, std::pow (4.0f, p.timeCurve));        // curve 0: straight; -1: fast then slow; +1: slow then fast
        }
        const float span = (float) std::max (1, p.keyHi - p.keyLo);
        const float move = timeMove + p.velAmt * v.velocity + p.keyAmt * clamp01 ((float) (v.note - p.keyLo) / span);
        const float c = p.advanced ? p.cycMix : p.blend, pi = p.advanced ? p.pitchMix : p.blend;
        const float am = p.advanced ? p.ampMix : p.blend, at = p.advanced ? p.atkMix : p.blend;
        return { clamp01 (c + (p.modCyc ? move : 0.0f) + p.xyX), clamp01 (pi + (p.modPitch ? move : 0.0f) + p.xyY),
                 clamp01 (am + (p.modAmp ? move : 0.0f) + p.xyY), clamp01 (at + (p.modAtk ? move : 0.0f) + p.xyX) };
    }

    void start (Voice& v, int note, float velocity)
    {
        const bool wasActive = v.active;
        const float carry = wasActive ? v.curNote : (float) note;
        v = Voice();
        v.active = v.gate = true;
        v.note = note;  v.targetNote = (float) note;  v.curNote = params.mono && params.glideMs > 0.5f ? carry : (float) note;
        v.velocity = velocity;
        v.env = 1.0f;
        const Blends bl = blendTargets (v);                              // a new note starts exactly where its blend is
        v.bc = bl.c;  v.bp = bl.p;  v.ba = bl.a;  v.bt = bl.t;
        const Analysis* sa = a != nullptr ? a : b;
        const Analysis* sb = b != nullptr ? b : a;
        if (sa == nullptr) { v.active = false; return; }
        if (params.attackLevel > 0.001f)
        {
            const float hz = 440.0f * std::pow (2.0f, ((float) note - 69.0f) / 12.0f);
            const float ra = std::pow (hz / sa->basePitch, params.attackTrack), rb = std::pow (hz / sb->basePitch, params.attackTrack);
            const float m = v.bt;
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

    // what the newest note's modulators are doing (see modulatorNow): worked out once per render, from where that note is now
    void readModulators (const Voice* v, const Analysis* sa, const Analysis* sb)
    {
        auto clamp = [] (float x, float lo, float hi) { return x >= lo ? (x <= hi ? x : hi) : lo; };
        const double turn = (v != nullptr && v->wind ? 0.0 : vibPhase) + (v != nullptr ? 6.283185307179586 * 5.5 * v->seconds : 0.0);    // the phase the note's own vibrato is at
        modNow[modVibrato] = clamp (mod, 0.0f, 1.0f) * (float) std::sin (turn);
        if (v == nullptr || sa == nullptr || sb == nullptr) { modNow[modOverTime] = modNow[modAmpCurve] = modNow[modPitchCurve] = 0.0f; return; }
        const float x = params.timeMs > 1.0f ? clamp ((float) (v->seconds * 1000.0) / params.timeMs, 0.0f, 1.0f) : 1.0f;
        modNow[modOverTime] = clamp (std::pow (x, std::pow (4.0f, params.timeCurve)), 0.0f, 1.0f);
        const At xa = lookup (*sa, v->ha.t), xb = lookup (*sb, v->hb.t);
        modNow[modAmpCurve] = clamp ((xa.amp + (xb.amp - xa.amp) * v->ba) * v->env, 0.0f, 1.0f);
        modNow[modPitchCurve] = clamp ((xa.cents + (xb.cents - xa.cents) * v->bp) / 50.0f, -1.0f, 1.0f);
    }

    void renderVoice (Voice& v, const Analysis& sa, const Analysis& sb, float* out, int numSamples, bool useBreath, float breathStep)
    {
        const Params& p = params;
        const float releaseStep = std::exp (-1.0f / (std::max (1.0f, p.releaseMs) * 0.001f * (float) sr * 0.33f));
        const float keyGlide = p.mono && p.glideMs > 0.5f ? 1.0f - std::exp (-(float) controlRate / (p.glideMs * 0.001f * (float) sr * 0.33f)) : 1.0f;
        const double dt = 1.0 / sr;
        const float chokeStep = std::exp (-1.0f / (0.004f * (float) sr));
        const float vibDepth = v.wind ? std::max (p.vibrato, windVibrato) : p.vibrato;
        const float blendStep = 1.0f - std::exp (-(float) controlRate / (0.012f * (float) sr));   // the blends glide over about 12 ms
        const bool attackOn = p.attackLevel > 0.001f;
        float breathLocal = breathSm;
        for (int i = 0; i < numSamples; ++i)
        {
            if (v.tick == 0)                                               // ---- control tick
            {
                const float glide = ! v.wind ? keyGlide : v.glideMs > 0.5f ? 1.0f - std::exp (-(float) controlRate / (v.glideMs * 0.001f * (float) sr * 0.33f)) : 1.0f;
                v.curNote += (v.targetNote - v.curNote) * glide;
                {
                    const Blends bl = blendTargets (v);
                    v.bc += (bl.c - v.bc) * blendStep;  v.bp += (bl.p - v.bp) * blendStep;
                    v.ba += (bl.a - v.ba) * blendStep;  v.bt += (bl.t - v.bt) * blendStep;
                }
                if (v.seconds >= v.bodyStart)
                {
                    advance (v.ha, sa, dt * controlRate * p.speed, p);
                    advance (v.hb, sb, dt * controlRate * p.speed, p);
                }
                const At xa = lookup (sa, v.ha.t), xb = lookup (sb, v.hb.t);
                v.shownA = xa.pos01;  v.shownB = xb.pos01;
                v.pa = sa.cycles.pick (xa.pos01);  v.pb = sb.cycles.pick (xb.pos01);
                const float cents = p.pitchAmount * (xa.cents + (xb.cents - xa.cents) * v.bp);
                // (A key note counts the free-running phase and its own time, so its vibrato turns at twice 5.5 Hz. It is left
                // as it has always sounded. The wind voice counts its own time only: 5.5 Hz.)
                const float vib = vibDepth * mod * (float) std::sin ((v.wind ? 0.0 : vibPhase) + 6.283185307179586 * 5.5 * v.seconds);
                const size_t ch = noteChan[(size_t) (v.note & 127)];
                v.press += ((perNote ? chanPress[ch] : 1.0f) - v.press) * 0.25f;
                v.levelNow = perNote ? v.press * std::sqrt (v.press) : -1.0f;
                const float semis = chanBend[ch] + v.curNote - 69.0f + bend * p.bendRange + vib + cents / 100.0f;
                v.incTarget = std::min (0.45f, 440.0f * std::pow (2.0f, semis / 12.0f) / (float) sr);
                v.mip = wt::Table::mipFor (v.incTarget);
                if (v.wind)
                {
                    // Brightness. This synth has no filter of its own, so the wind voice gets a gentle one (two plain 6 dB
                    // stages, no resonance): wide open at full breath, closing as the breath gets softer, never below the
                    // note's third harmonic. With the knob at 50 % a soft breath (a quarter) brings it down to about 2 kHz.
                    const float down = useBreath && v.levelNow < 0.0f ? 8.6f * p.breathBright * (1.0f - std::min (1.0f, breathLocal)) : 0.0f;   // octaves below 20 kHz
                    const float hz = std::min (0.45f * (float) sr, std::max (3.0f * v.incTarget * (float) sr, 20000.0f * std::pow (2.0f, -down)));
                    v.lpA = 1.0f - std::exp (-6.2831853f * hz / (float) sr);
                    v.lpMix += (smooth ((down - 0.01f) / 0.75f) - v.lpMix) * 0.25f;   // the first three quarters of an octave fade it in ...
                    if (down < 0.01f && v.lpMix < 1.0e-6f) v.lpMix = 0.0f;             // ... and at full breath nothing at all is changed
                }
                if (p.cycMode == cycleMorph && v.bc > 0.0005f && v.bc < 0.9995f)
                {
                    if (! morphWave[0].empty() && (! v.morphReady || v.morphAge >= morphEvery)) buildMorph (v, sa, sb, v.bc);
                }
                else v.morphReady = false;                                 // at either end the cycles are read straight from the table
                float curve = xa.amp + (xb.amp - xa.amp) * v.ba;
                curve = 1.0f + p.ampAmount * (curve - 1.0f);
                if (p.loopMode == loopOff && (v.ha.ended || v.hb.ended) && ((v.ha.ended && v.ba < 0.5f) || (v.hb.ended && v.ba >= 0.5f))) v.gate = false;
                const float bodyIn = smooth ((float) (v.seconds - v.bodyStart) / v.bodyFade);
                const float fade = p.fadeInMs > 0.5f ? smooth ((float) v.seconds / (p.fadeInMs * 0.001f)) : 1.0f;
                v.ampTarget = curve * bodyIn * fade;
                if (v.seconds <= 0.0) { v.amp = v.ampTarget; v.inc = v.incTarget; }
                v.ampStep = (v.ampTarget - v.amp) / (float) controlRate;
                v.incStep = (v.incTarget - v.inc) / (float) controlRate;
            }
            v.tick = (v.tick + 1) % controlRate;
            v.amp += v.ampStep;  v.inc += v.incStep;
            const float cm = v.bc;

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
            if (p.cycMode == cycleMorph && v.morphReady && cm > 0.0005f && cm < 0.9995f)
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
                const float am = v.bt;
                if (am < 0.999f)
                {
                    s += (1.0f - am) * p.attackLevel * attackAt (sa, v.atkPosA);
                    v.atkPosA += sa.sampleRate / sr * std::pow (hz / sa.basePitch, p.attackTrack);
                }
                if (am > 0.001f)
                {
                    s += am * p.attackLevel * attackAt (sb, v.atkPosB);
                    v.atkPosB += sb.sampleRate / sr * std::pow (hz / sb.basePitch, p.attackTrack);
                }
            }

            if (! v.gate) v.env *= v.choke ? chokeStep : releaseStep;
            float level = v.env;
            if (v.levelNow >= 0.0f) level *= v.levelNow;                   // MPE: this note's own pressure
            else if (useBreath) { breathLocal += (breath - breathLocal) * breathStep; level *= breathLocal; }
            else level *= v.velocity;
            if (v.wind)
            {
                float o = s * level;
                v.lp1 += v.lpA * (o - v.lp1);  v.lp2 += v.lpA * (v.lp1 - v.lp2);
                out[i] += o + v.lpMix * (v.lp2 - o);
            }
            else out[i] += s * level;
            v.seconds += dt;
            if (v.env < 0.0003f) { v.active = false; break; }
        }
    }

    double sr = 44100.0, vibPhase = 0.0;
    Params params;
    const Analysis* a = nullptr;
    const Analysis* b = nullptr;
    const Analysis* rawA = nullptr;
    const Analysis* rawB = nullptr;
    std::array<Voice, numVoices> voices;
    std::array<std::vector<float>, numVoices * 2> morphWave;
    std::vector<std::complex<double>> morphSpec;
    std::array<int, 16> held {};
    std::array<uint8_t, 128> noteChan {};
    std::array<float, 16> chanBend {}, chanPress {};
    bool perNote = false;
    int numHeld = 0;
    float bend = 0.0f, mod = 0.0f, breath = 0.0f, breathSm = 0.0f;
    bool breathSeen = false, breathAllowed = true, breathForced = false, windOn = false;
    int windVoice = -1;
    float shownA = -1.0f, shownB = -1.0f, shownLevel = 0.0f;
    float gainSm = -1.0f;
    std::array<float, numModulators> modNow {};
public:
    // for the display: the blends of the newest sounding note (cycles, pitch, amp, attack), or -1 when nothing plays
    Blends shownBlends() const                       { return shown; }
private:
    Blends shown { -1.0f, -1.0f, -1.0f, -1.0f };
};

} // namespace skweepy::hyb
