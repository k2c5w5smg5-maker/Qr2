// Songbird: turns a voice (or a horn, or a beatbox) into MIDI.
//   pitch -> notes, locked to a key and scale, optionally as chords, with pitch bend for the bit in between
//   level, brightness, vowel, pitch -> controllers (breath CC 2 by default, so it drives the other Skweepy synths)
//   short noises -> up to 8 trigger pads (kick, snare and hat work before any training; every pad can learn your own sound)
// It also has a small built-in synth and drum kit so it makes a sound on its own (in a host that ignores plug-in MIDI out).
#pragma once

#include "SongDsp.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <vector>

namespace skweepy::song
{

constexpr int numPads = 8;
constexpr int numCc = 4;
constexpr int maxExamples = 12;

enum Mode { modePitch, modeTriggers, modeBoth, numModes };
enum CcSource { srcLoudness, srcBrightness, srcVowel, srcPitch, srcNoise, numSources };
enum Voicing { voiceTop, voiceRoot, voiceLed, voiceOpen, numVoicings };

// ---- scales -------------------------------------------------------------------------------------------------------------------
struct ScaleInfo { const char* name; uint16_t mask; };     // bit n = n semitones above the root
inline const ScaleInfo& scaleInfo (int i)
{
    static const ScaleInfo s[] = {
        { "Chromatic",        0xFFF },
        { "Major",            0b101010110101 },
        { "Minor",            0b010110101101 },
        { "Harmonic Minor",   0b100110101101 },
        { "Melodic Minor",    0b101010101101 },
        { "Dorian",           0b011010101101 },
        { "Phrygian",         0b010110101011 },
        { "Lydian",           0b101011010101 },
        { "Mixolydian",       0b011010110101 },
        { "Locrian",          0b010101101011 },
        { "Major Pentatonic", 0b001010010101 },
        { "Minor Pentatonic", 0b010010101001 },
        { "Blues",            0b010011101001 },
        { "Bebop Dominant",   0b111010110101 },
        { "Whole Tone",       0b010101010101 },
    };
    return s[i];
}
constexpr int numScales = 15;

struct ChordInfo { const char* name; int stack; std::array<int, 4> shape; int size; };   // stack > 0: built from the scale, that many notes
inline const ChordInfo& chordInfo (int i)
{
    static const ChordInfo c[] = {
        { "Off",            0, { 0, 0, 0, 0 },   1 },
        { "Scale Triads",   3, { 0, 0, 0, 0 },   3 },
        { "Scale 7ths",     4, { 0, 0, 0, 0 },   4 },
        { "Scale Add 9",    4, { 0, 0, 0, 0 },   4 },
        { "Power",          0, { 0, 7, 12, 0 },  3 },
        { "Octaves",        0, { 0, 12, 0, 0 },  2 },
        { "Major",          0, { 0, 4, 7, 0 },   3 },
        { "Minor",          0, { 0, 3, 7, 0 },   3 },
        { "Sus 2",          0, { 0, 2, 7, 0 },   3 },
        { "Sus 4",          0, { 0, 5, 7, 0 },   3 },
        { "Major 7",        0, { 0, 4, 7, 11 },  4 },
        { "Minor 7",        0, { 0, 3, 7, 10 },  4 },
        { "Dominant 7",     0, { 0, 4, 7, 10 },  4 },
        { "Minor 9 (no 5)", 0, { 0, 3, 10, 14 }, 4 },
    };
    return c[i];
}
constexpr int numChords = 14;

inline const char* noteName (int pc)   { static const char* n[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }; return n[((pc % 12) + 12) % 12]; }

// ---- settings -----------------------------------------------------------------------------------------------------------------
struct CcSlot { bool on = false; int source = srcLoudness, cc = 2; float lo = 0.0f, hi = 1.0f, smoothMs = 30.0f, curve = 0.0f; };

struct Params
{
    int mode = modePitch;
    float inputDb = 0.0f, thresholdDb = -45.0f;
    float lowNote = 36.0f, highNote = 84.0f;         // what to listen for
    float tracking = 0.5f;                            // 0 loose .. 1 strict (how periodic a frame must be)
    int root = 0, scale = 0;
    float stickiness = 30.0f;                         // cents beyond the half-way point before the note changes
    int octave = 0, transpose = 0;
    float noteOnMs = 12.0f, releaseMs = 40.0f;
    bool legato = false, accents = true;
    float velSens = 0.7f;  int fixedVel = 100;
    int chord = 0, voicing = voiceTop, chordOctave = 0;  bool chordBass = false;
    bool bendOn = false;  int bendRange = 2;  float bendAmount = 1.0f, bendSmoothMs = 15.0f;
    std::array<CcSlot, numCc> cc {};
    std::array<bool, numPads> padOn {};
    std::array<int, numPads> padNote {};
    float trigSens = 0.5f;  int trigSpeed = 1;        // 0 fast (11 ms), 1 normal (21 ms), 2 careful (43 ms)
    int noteChannel = 1, trigChannel = 10;
    int sound = 2;  float soundDb = -8.0f;  bool drums = true;  float drumsDb = -6.0f;  float dryDb = -60.0f;  bool follow = true;
    Params()
    {
        cc[0] = { true,  srcLoudness,   2,  0.0f, 1.0f, 25.0f, 0.0f };     // breath: drives the Skweepy synths
        cc[1] = { true,  srcBrightness, 74, 0.0f, 1.0f, 40.0f, 0.0f };     // brightness: the usual "cutoff" controller
        cc[2] = { false, srcVowel,      71, 0.0f, 1.0f, 40.0f, 0.0f };
        cc[3] = { false, srcLoudness,   11, 0.0f, 1.0f, 25.0f, 0.0f };
        static const int gm[numPads] = { 36, 38, 42, 46, 39, 45, 50, 37 };  // kick, snare, closed hat, open hat, clap, low tom, high tom, rim
        for (int i = 0; i < numPads; ++i) { padOn[(size_t) i] = true;  padNote[(size_t) i] = gm[i]; }
    }
};

struct Event { int offset = 0; uint8_t status = 0, d1 = 0, d2 = 0; };

// ---- the built-in sound (so Songbird is heard without another synth) ----------------------------------------------------------
class Monitor
{
public:
    static constexpr int numVoices = 12;
    void prepare (double sr)   { rate = (float) sr;  for (auto& v : voices) v = Voice();  for (auto& d : hits) d = Hit(); }
    void setSound (int s, float gainLin, float drumGainLin, int bendRangeSemis) { sound = s;  gain = gainLin;  drumGain = drumGainLin;  range = (float) bendRangeSemis; }
    void setBend (float b)        { bend = b; }
    void setBreath (float b)      { breath = b; }
    void setFollow (bool f)       { follow = f; }
    void noteOn (int note, float vel)
    {
        Voice* v = nullptr;
        for (auto& x : voices) if (x.note == note && x.stage != 0) v = &x;
        if (v == nullptr) for (auto& x : voices) if (x.stage == 0) { v = &x; break; }
        if (v == nullptr) { v = &voices[0];  for (auto& x : voices) if (x.age > v->age) v = &x; }
        *v = Voice();
        v->note = note;  v->vel = vel;  v->stage = 1;  v->phase2 = 0.25f;
    }
    void noteOff (int note)       { for (auto& x : voices) if (x.note == note && x.stage > 0 && x.stage < 4) x.stage = 4; }
    void allOff()                 { for (auto& x : voices) if (x.stage > 0) x.stage = 4; }
    void hit (int note, float vel)
    {
        Hit* h = &hits[0];
        for (auto& x : hits) if (x.age > h->age) h = &x;
        *h = Hit();
        h->kind = kindOf (note);  h->vel = vel;  h->live = true;
    }
    float render()
    {
        float out = 0.0f;
        if (sound > 0)
            for (auto& v : voices) if (v.stage > 0) out += voice (v);
        float d = 0.0f;
        for (auto& h : hits) if (h.live) d += drum (h);
        smoothBreath += 0.002f * (breath - smoothBreath);
        return out * gain + d * drumGain;
    }

private:
    struct Voice { int note = -1, stage = 0; float vel = 0, env = 0, phase = 0, phase2 = 0, lp = 0, lp2 = 0, age = 0; };
    struct Hit { int kind = 0; bool live = false; float vel = 0, t = 0, phase = 0, age = 0, bp1 = 0, bp2 = 0, hp = 0, lastNoise = 0; uint32_t seed = 12345; };

    static float blep (float t, float dt)
    {
        if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
        if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
        return 0.0f;
    }
    float voice (Voice& v)
    {
        // envelope: attack, decay to sustain, release (per sound)
        static const float att[] = { 0, 0.004f, 0.006f, 0.004f, 0.002f, 0.25f, 0.004f };
        static const float dec[] = { 0, 0.2f,   0.3f,   0.3f,   0.35f,  1.0f,  0.25f };
        static const float sus[] = { 0, 0.85f,  0.75f,  0.7f,   0.0f,   0.8f,  0.8f };
        static const float rel[] = { 0, 0.08f,  0.12f,  0.08f,  0.2f,   0.6f,  0.06f };
        const int s = std::clamp (sound, 1, 6);
        v.age += 1.0f;
        if (v.stage == 1) { v.env += 1.0f / std::max (1.0f, att[s] * rate);  if (v.env >= 1.0f) { v.env = 1.0f;  v.stage = 2; } }
        else if (v.stage == 2 || v.stage == 3) { const float k = 1.0f / std::max (1.0f, dec[s] * rate * 0.3f);  v.env += (sus[s] - v.env) * k;  if (sus[s] <= 0.0f && v.env < 0.0005f) v.stage = 0; }
        else if (v.stage == 4) { v.env -= v.env / std::max (1.0f, rel[s] * rate * 0.3f) + 1.0e-6f;  if (v.env <= 0.0f) { v.env = 0.0f;  v.stage = 0;  return 0.0f; } }
        const float hz = dsp::hzFromMidi ((float) v.note + bend * range);
        const float dt = std::min (0.45f, hz / rate);
        float y = 0.0f;
        v.phase += dt;  if (v.phase >= 1.0f) v.phase -= 1.0f;
        if (s == 1) y = std::sin (2.0f * dsp::pi * v.phase);
        else if (s == 2 || s == 4 || s == 5)
        {
            y = 2.0f * v.phase - 1.0f - blep (v.phase, dt);
            if (s == 5) { v.phase2 += dt * 1.006f;  if (v.phase2 >= 1.0f) v.phase2 -= 1.0f;  y = 0.6f * (y + 2.0f * v.phase2 - 1.0f - blep (v.phase2, dt * 1.006f)); }
            const float bright = s == 4 ? 300.0f + 6000.0f * v.env : s == 5 ? 1800.0f : 2600.0f;
            const float open = follow ? 0.35f + 0.65f * smoothBreath : 1.0f;
            const float g = 1.0f - std::exp (-2.0f * dsp::pi * bright * open / rate);
            v.lp += g * (y - v.lp);  v.lp2 += g * (v.lp - v.lp2);  y = v.lp2;
        }
        else if (s == 3 || s == 6)
        {
            float t2 = v.phase + 0.5f;  if (t2 >= 1.0f) t2 -= 1.0f;
            y = (v.phase < 0.5f ? 1.0f : -1.0f) + blep (v.phase, dt) - blep (t2, dt);
            const float g = 1.0f - std::exp (-2.0f * dsp::pi * (s == 6 ? 900.0f : 3500.0f) / rate);
            v.lp += g * (y - v.lp);  y = v.lp * 0.7f;
            if (s == 6) { v.phase2 += dt * 0.5f;  if (v.phase2 >= 1.0f) v.phase2 -= 1.0f;  y += 0.5f * std::sin (2.0f * dsp::pi * v.phase2); }
        }
        const float level = follow && s != 4 ? 0.25f + 0.75f * smoothBreath : 1.0f;
        return y * v.env * (0.25f + 0.75f * v.vel) * level * 0.3f;
    }

    static int kindOf (int note)
    {
        switch (note)
        {
            case 35: case 36: return 0;            // kick
            case 38: case 40: return 1;            // snare
            case 42: case 44: return 2;            // closed hat
            case 46: return 3;                     // open hat
            case 39: return 4;                     // clap
            case 41: case 43: case 45: return 5;   // low tom
            case 47: case 48: case 50: return 6;   // high tom
            case 37: return 7;                     // rim
            default: return note < 40 ? 0 : note < 44 ? 1 : 2;
        }
    }
    float noise (Hit& h)   { h.seed = h.seed * 1664525u + 1013904223u;  return (float) (h.seed >> 9) / 4194304.0f - 1.0f; }
    float drum (Hit& h)
    {
        const float t = h.t;  h.t += 1.0f / rate;  h.age += 1.0f;
        float y = 0.0f;
        auto bp = [&] (float x, float hz, float q)
        {
            const float f = 2.0f * std::sin (dsp::pi * std::min (hz, rate * 0.2f) / rate);
            h.bp1 += f * h.bp2;  const float hp = x - h.bp1 - q * h.bp2;  h.bp2 += f * hp;
            return h.bp2;
        };
        switch (h.kind)
        {
            case 0: { const float hz = 45.0f + 110.0f * std::exp (-t / 0.035f);  h.phase += hz / rate;  y = std::sin (2.0f * dsp::pi * h.phase) * std::exp (-t / 0.28f) * 1.2f;  if (t > 1.4f) h.live = false;  break; }
            case 1: { h.phase += 190.0f / rate;  y = 0.5f * std::sin (2.0f * dsp::pi * h.phase) * std::exp (-t / 0.06f) + 1.4f * bp (noise (h), 2500.0f, 0.9f) * std::exp (-t / 0.16f);  if (t > 0.8f) h.live = false;  break; }
            case 2: case 3: { const float n = noise (h);  const float x = n - h.lastNoise;  h.lastNoise = n;  y = 0.45f * bp (x, 9000.0f, 0.6f) * std::exp (-t / (h.kind == 2 ? 0.045f : 0.3f));  if (t > (h.kind == 2 ? 0.3f : 1.2f)) h.live = false;  break; }
            case 4: { const float e = t < 0.03f ? std::exp (-std::fmod (t, 0.01f) / 0.003f) : std::exp (-(t - 0.03f) / 0.12f);  y = 1.4f * bp (noise (h), 1200.0f, 0.7f) * e;  if (t > 0.7f) h.live = false;  break; }
            case 5: case 6:
            {
                const float base = h.kind == 5 ? 95.0f : 170.0f;
                h.phase += (base + base * 0.5f * std::exp (-t / 0.05f)) / rate;
                y = 0.9f * std::sin (2.0f * dsp::pi * h.phase) * std::exp (-t / 0.25f);  if (t > 1.2f) h.live = false;  break;
            }
            default: { y = 1.5f * bp (noise (h), 1700.0f, 0.3f) * std::exp (-t / 0.012f);  if (t > 0.15f) h.live = false;  break; }
        }
        return y * (0.3f + 0.7f * h.vel) * 0.5f;
    }

    float rate = 48000.0f, gain = 0.4f, drumGain = 0.5f, range = 2.0f, bend = 0.0f, breath = 1.0f, smoothBreath = 1.0f;
    int sound = 2;  bool follow = true;
    std::array<Voice, numVoices> voices {};
    std::array<Hit, 6> hits {};
};

// ---- the engine ---------------------------------------------------------------------------------------------------------------
class Engine
{
public:
    using Features = std::array<float, dsp::numFeatures>;
    struct Pad { std::vector<Features> examples; bool builtin = false; };

    // what the editor shows (written on the audio thread, read anywhere; a torn read only draws one odd pixel)
    static constexpr int traceSize = 1024;
    struct Trace { float note = 0, clarity = 0, levelDb = -120; int held = -1; };
    struct Status
    {
        std::array<Trace, traceSize> trace {};
        std::atomic<int> traceWrite { 0 };
        std::array<std::atomic<int>, 8> chord {};
        std::atomic<int> chordSize { 0 }, lastPad { -1 }, padHits { 0 }, held { -1 };
        std::atomic<float> levelDb { -120.0f }, note { 0.0f }, bend { 0.0f };
        std::array<std::atomic<float>, numCc> ccValue {};
        std::atomic<int> trainingPad { -1 }, trainingLeft { 0 };
        std::atomic<bool> gate { false };
    };

    void prepare (double sampleRate)
    {
        rate = sampleRate;
        aRate = analyser.prepare (sampleRate);
        hopSeconds = dsp::Analyser::hop / aRate;
        monitor.prepare (sampleRate);
        for (int i = 0; i < 3; ++i) if (pads[(size_t) i].examples.empty()) restoreBuiltin (i);
        reset();
    }

    void reset()
    {
        analyser.reset();
        held.clear();  heldRoot = -1;  candidate = -1;  stable = 0;  silent = 0;  gate = false;  closeCount = 0;
        slowDb = -120.0f;  refractory = 0;  pendingTrig = -1;  blockPitch = false;  peakDb = -120.0f;  medianFill = 0;
        bendNow = 0.0f;  bendSent = 8192;  for (auto& v : ccSent) v = -1;  for (auto& v : ccSmooth) v = 0.0f;
        offs.clear();  monitor.allOff();  sinceOnset = 1000;
        status.held.store (-1);  status.chordSize.store (0);
    }

    void setParams (const Params& q)
    {
        const bool notesChange = q.mode != p.mode || q.noteChannel != p.noteChannel || q.chord != p.chord || q.voicing != p.voicing || q.chordOctave != p.chordOctave
                                 || q.chordBass != p.chordBass || q.octave != p.octave || q.transpose != p.transpose || q.root != p.root || q.scale != p.scale
                                 || q.trigChannel != p.trigChannel;
        auto differs = [] (float a, float b) { return std::abs (a - b) > 1.0e-6f; };
        const bool rangeChange = differs (q.lowNote, p.lowNote) || differs (q.highNote, p.highNote) || differs (q.tracking, p.tracking) || first;
        p = q;
        if (notesChange) pendingFlush = true;
        if (rangeChange)
        {
            analyser.setRange (dsp::hzFromMidi (p.lowNote - 1.5f), dsp::hzFromMidi (p.highNote + 1.5f));
            analyser.setThreshold (0.22f - 0.12f * p.tracking);
            first = false;
        }
        monitor.setSound (p.sound, p.sound > 0 ? dsp::gainFromDb (p.soundDb) : 0.0f, p.drums ? dsp::gainFromDb (p.drumsDb) : 0.0f, p.bendRange);
        monitor.setFollow (p.follow);
    }
    const Params& params() const   { return p; }

    // in: mono input; outL/outR: written (the monitor sound plus the dry voice); events: appended
    void process (const float* in, float* outL, float* outR, int n, std::vector<Event>& events)
    {
        out = &events;
        if (pendingFlush) { flush (0);  pendingFlush = false; }
        const float g = dsp::gainFromDb (p.inputDb), dry = p.dryDb <= -59.5f ? 0.0f : dsp::gainFromDb (p.dryDb);
        for (int i = 0; i < n; ++i)
        {
            const float x = in[i] * g;
            for (size_t k = 0; k < offs.size();)        // trigger pads let go after 60 ms
            {
                if (--offs[k].left <= 0) { emit (i, 0x80 | (offs[k].channel - 1), offs[k].note, 0);  offs.erase (offs.begin() + (long) k); }
                else ++k;
            }
            if (analyser.push (x)) frame (i);
            const float y = monitor.render() + x * dry;
            outL[i] = y;  outR[i] = y;
        }
        out = nullptr;
    }

    // all notes off now (at the given offset of the next process call it is sent at 0)
    void flush (int offset)
    {
        if (out == nullptr) { pendingFlush = true;  return; }
        for (int n : held) emit (offset, 0x80 | (p.noteChannel - 1), n, 0);
        held.clear();  heldRoot = -1;
        for (auto& o : offs) emit (offset, 0x80 | (o.channel - 1), o.note, 0);
        offs.clear();
        if (bendSent != 8192) { emit (offset, 0xE0 | (p.noteChannel - 1), 0, 64);  bendSent = 8192; }
        monitor.allOff();  monitor.setBend (0.0f);
        candidate = -1;  stable = 0;
        status.held.store (-1);  status.chordSize.store (0);
    }

    // ---- training, calibration, key finding -----------------------------------------------------------------------------------
    void train (int pad, int count)           { trainPad = pad;  trainLeft = count;  status.trainingPad.store (pad);  status.trainingLeft.store (count);  pads[(size_t) pad].builtin = false;  if (count > 0) pads[(size_t) pad].examples.clear(); }
    void stopTraining()                       { trainPad = -1;  trainLeft = 0;  status.trainingPad.store (-1);  status.trainingLeft.store (0); }
    void clearPad (int pad)                   { pads[(size_t) pad].examples.clear();  pads[(size_t) pad].builtin = false;  if (pad < 3) restoreBuiltin (pad); }
    const Pad& pad (int i) const              { return pads[(size_t) i]; }
    void setPadExamples (int i, const std::vector<Features>& ex)   { pads[(size_t) i].examples = ex;  pads[(size_t) i].builtin = false;  if (ex.empty() && i < 3) restoreBuiltin (i); }
    bool padTrained (int i) const             { return ! pads[(size_t) i].builtin && ! pads[(size_t) i].examples.empty(); }
    bool padReady (int i) const               { return pads[(size_t) i].builtin || ! pads[(size_t) i].examples.empty(); }

    void startCalibration()                   { calibLevels.clear();  calibrating = true; }
    bool calibrating = false;
    // after about two seconds: the threshold to use (noise floor + 9 dB), or nan when not done yet
    float calibrationResult() const
    {
        if (calibrating || calibLevels.empty()) return std::nanf ("");
        auto v = calibLevels;
        std::sort (v.begin(), v.end());
        return std::clamp (v[(size_t) (0.95 * (double) (v.size() - 1))] + 9.0f, -72.0f, -15.0f);
    }

    void startKeyListen()                     { keyHist.fill (0.0);  listening = true; }
    void stopKeyListen()                      { listening = false; }
    bool listening = false;
    double keySeconds() const                 { double s = 0;  for (auto v : keyHist) s += v;  return s; }
    // the best key for what was heard: root 0..11, minor or not, and how sure (correlation)
    static void findKey (const std::array<double, 12>& h, int& root, bool& minor, float& sure)
    {
        static const double maj[12] = { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
        static const double mnr[12] = { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };
        double best = -2.0;  root = 0;  minor = false;
        for (int m = 0; m < 2; ++m)
            for (int r = 0; r < 12; ++r)
            {
                const double* prof = m == 0 ? maj : mnr;
                double mx = 0, my = 0;
                for (int i = 0; i < 12; ++i) { mx += h[(size_t) ((i + r) % 12)];  my += prof[i]; }
                mx /= 12;  my /= 12;
                double sxy = 0, sxx = 0, syy = 0;
                for (int i = 0; i < 12; ++i) { const double x = h[(size_t) ((i + r) % 12)] - mx, y = prof[i] - my;  sxy += x * y;  sxx += x * x;  syy += y * y; }
                const double c = sxx > 0 ? sxy / std::sqrt (sxx * syy) : -1.0;
                if (c > best) { best = c;  root = r;  minor = m == 1; }
            }
        sure = (float) best;
    }
    const std::array<double, 12>& keyHistogram() const   { return keyHist; }

    // ---- helpers the tests and the editor use -----------------------------------------------------------------------------------
    int snap (float note) const
    {
        const uint16_t mask = scaleInfo (p.scale).mask;
        const int r0 = (int) std::lround (note);
        int best = r0;  float bestD = 1.0e9f;
        for (int d = -7; d <= 7; ++d)
        {
            const int n = r0 + d;
            if (((mask >> (((n - p.root) % 12 + 12) % 12)) & 1) == 0) continue;
            const float dist = std::abs ((float) n - note);
            if (dist < bestD) { bestD = dist;  best = n; }
        }
        return best;
    }
    std::vector<int> chordFor (int n) const
    {
        const auto& c = chordInfo (p.chord);
        std::vector<int> v;
        if (c.stack > 0)
        {
            uint16_t mask = scaleInfo (p.scale).mask;
            if (p.scale == 0) mask = scaleInfo (1).mask;          // chromatic: chords from the major scale
            std::vector<int> up;                                  // the scale going up from n
            for (int k = n; (int) up.size() < 10 && k < n + 40; ++k)
                if (((mask >> (((k - p.root) % 12 + 12) % 12)) & 1) != 0) up.push_back (k);
            if (up.empty() || up[0] != n) up.insert (up.begin(), n);
            v.push_back (up[0]);
            if (up.size() > 2) v.push_back (up[2]);
            if (up.size() > 4) v.push_back (up[4]);
            if (c.stack == 4 && p.chord == 2 && up.size() > 6) v.push_back (up[6]);
            if (p.chord == 3 && up.size() > 8) v.push_back (up[8]);
        }
        else
            for (int i = 0; i < c.size; ++i) v.push_back (n + c.shape[(size_t) i]);
        if (v.size() > 1)
        {
            if (p.voicing == voiceTop)            // the sung note stays on top: the rest go below it
                for (size_t i = 1; i < v.size(); ++i) while (v[i] > n) v[i] -= 12;
            else if (p.voicing == voiceOpen && v.size() >= 3)
                v[1] += 12;
            else if (p.voicing == voiceLed && ! lastChord.empty())
            {
                float centre = 0.0f;
                for (int x : lastChord) centre += (float) x;
                centre /= (float) lastChord.size();
                for (size_t i = 1; i < v.size(); ++i)
                {
                    while ((float) v[i] - centre > 6.0f) v[i] -= 12;
                    while (centre - (float) v[i] > 6.0f) v[i] += 12;
                }
            }
        }
        if (p.chordBass) v.push_back (n - 12 - (p.voicing == voiceTop ? 12 : 0));
        std::vector<int> outv;
        for (int x : v)
        {
            x += 12 * p.chordOctave * (x == n ? 0 : 1);
            x = std::clamp (x, 0, 127);
            if (std::find (outv.begin(), outv.end(), x) == outv.end()) outv.push_back (x);
        }
        return outv;
    }

    int latencySamples() const   { return analyser.latencySamples() + (int) (p.noteOnMs * 0.001 * rate); }    // roughly: sound in -> note out
    double analysisRate() const  { return aRate; }

    Status status;

private:
    struct Off { int note = 0, channel = 1, left = 0; };

    void emit (int offset, int st, int d1, int d2)
    {
        if (out != nullptr) out->push_back ({ offset, (uint8_t) st, (uint8_t) std::clamp (d1, 0, 127), (uint8_t) std::clamp (d2, 0, 127) });
    }

    int framesFor (float ms) const   { return std::max (1, (int) std::lround (ms * 0.001 / hopSeconds)); }

    int velocityFrom (float db) const
    {
        const float t = std::clamp ((db - p.thresholdDb) / 36.0f, 0.0f, 1.0f);
        const float v = (float) p.fixedVel / 127.0f * (1.0f - p.velSens) + (0.15f + 0.85f * std::sqrt (t)) * p.velSens;
        return std::clamp ((int) std::lround (v * 127.0f), 1, 127);
    }

    void frame (int offset)
    {
        const auto& f = analyser.frame();
        if (calibrating) { calibLevels.push_back (f.levelDb);  if ((double) calibLevels.size() * hopSeconds >= 2.0) calibrating = false; }

        // the gate: open above the threshold, closes 6 dB under it after the release time
        if (f.levelDb > p.thresholdDb) { gate = true;  closeCount = 0; }
        else if (gate && f.levelDb < p.thresholdDb - 6.0f) { if (++closeCount >= framesFor (p.releaseMs)) gate = false; }
        else closeCount = 0;

        // an onset: the newest 5 ms jumps well above the recent average
        const float jump = 14.0f - 9.0f * p.trigSens;
        bool onset = false;
        if (refractory > 0) --refractory;
        if (f.levelDb > p.thresholdDb && f.levelDb - slowDb > jump && refractory == 0) { onset = true;  refractory = framesFor (90.0f);  slowDb = f.levelDb - 3.0f; }
        slowDb += (f.levelDb > slowDb ? 0.15f : 0.25f) * (f.levelDb - slowDb);
        if (onset) { sinceOnset = 0;  onsetPeak = f.levelDb;  onsetFrames = 0; }
        else ++sinceOnset;
        if (sinceOnset < 64)
        {
            onsetPeak = std::max (onsetPeak, f.levelDb);
            recentClarity[(size_t) (onsetFrames % 3)] = f.hz > 0.0f ? f.clarity : 0.0f;
            recentNote[(size_t) (onsetFrames % 3)] = f.note;
            ++onsetFrames;
        }

        // ---- triggers ----
        const bool trigActive = p.mode != modePitch || trainPad >= 0;
        static const int speedFrames[] = { 2, 4, 8 };
        if (trigActive && onset) pendingTrig = speedFrames[std::clamp (p.trigSpeed, 0, 2)];
        bool firedNow = false;
        if (pendingTrig >= 0 && --pendingTrig < 0)
        {
            const int n = std::min (dsp::Analyser::hop * (speedFrames[std::clamp (p.trigSpeed, 0, 2)] + 1), 1024);
            const auto feat = analyser.features (n);
            // a hum, not a beatbox sound: at least two of the last three frames clearly pitched (a low hum's first frame
            // is often still settling), all on one steady note, inside the range
            auto clar = recentClarity;
            std::sort (clar.begin(), clar.end());
            const auto mmN = std::minmax_element (recentNote.begin(), recentNote.end());
            const bool pitched = onsetFrames >= 3 && clar[1] > clarityNeeded() - 0.05f && *mmN.second - *mmN.first < 1.0f
                                 && f.hz > 0.0f && f.note > p.lowNote - 1.0f && f.note < p.highNote + 1.0f;
            if (trainPad >= 0)
            {
                auto& ex = pads[(size_t) trainPad].examples;
                if ((int) ex.size() >= maxExamples) ex.erase (ex.begin());
                ex.push_back (feat);
                monitor.hit (p.padNote[(size_t) trainPad], 0.8f);
                status.lastPad.store (trainPad);  status.padHits.fetch_add (1);
                if (--trainLeft <= 0) stopTraining();
                else status.trainingLeft.store (trainLeft);
                firedNow = true;
            }
            else if (! (p.mode == modeBoth && pitched))
            {
                const int padIx = classify (feat);
                if (padIx >= 0)
                {
                    const int vel = velocityFrom (onsetPeak);
                    const int note = p.padNote[(size_t) padIx], ch = p.trigChannel;
                    emit (offset, 0x90 | (ch - 1), note, vel);
                    offs.push_back ({ note, ch, (int) (0.06 * rate) });
                    monitor.hit (note, (float) vel / 127.0f);
                    status.lastPad.store (padIx);  status.padHits.fetch_add (1);
                    firedNow = true;
                }
            }
        }
        if (firedNow && p.mode == modeBoth) blockPitch = true;
        if (onset && ! firedNow && pendingTrig < 0) blockPitch = false;
        if (! gate) blockPitch = false;

        // ---- pitch ----
        float raw = 0.0f;
        bool voiced = false;
        if (p.mode != modeTriggers && f.hz > 0.0f && gate && f.clarity >= clarityNeeded() && f.note > p.lowNote - 1.5f && f.note < p.highNote + 1.5f)
        {
            // a median of three hides the odd octave slip
            med[(size_t) (medianFill % 3)] = f.note;  ++medianFill;
            raw = f.note;
            if (medianFill >= 3) { auto m = med;  std::sort (m.begin(), m.end());  raw = std::abs (m[1] - f.note) > 0.6f ? m[1] : f.note; }
            voiced = true;
        }
        else medianFill = 0;
        const bool wait = p.mode == modeBoth && (blockPitch || pendingTrig >= 0);

        if (! held.empty())
        {
            if (! voiced)
            {
                if (++silent >= framesFor (p.releaseMs) || ! gate) noteOffAll (offset);
            }
            else
            {
                silent = 0;
                const float target = raw + 12.0f * (float) p.octave + (float) p.transpose;
                const float dev = target - (float) heldRoot;
                const int cand = snap (target);
                // change only when the new note is nearer than the held one by twice the stickiness: in a scale with a gap,
                // singing right between two of its notes keeps the note it had instead of flapping
                if (cand != heldRoot && std::abs (dev) - std::abs (target - (float) cand) > 2.0f * p.stickiness / 100.0f)
                {
                    if (cand == candidate) ++stable; else { candidate = cand;  stable = 1; }
                    // a big leap has to hold a little longer: a brief slip to an octave or a fifth below is how pitch trackers go wrong
                    const int need = std::abs (cand - heldRoot) >= 5 ? std::max (framesFor (p.noteOnMs) * 2, framesFor (22.0f)) : framesFor (p.noteOnMs);
                    if (stable >= need) { changeTo (offset, cand, velocityFrom (std::max (f.levelDb, peakDb - 6.0f)), p.legato);  stable = 0; }
                }
                else { candidate = -1;  stable = 0; }
                ++heldFrames;
                if (onset && p.accents && candidate < 0 && heldFrames > framesFor (100.0f)) changeTo (offset, heldRoot, velocityFrom (onsetPeak), false);
                if (listening) keyHist[(size_t) (((int) std::lround (raw) % 12 + 12) % 12)] += hopSeconds;
                if (p.bendOn) sendBend (offset, (target - (float) heldRoot) * p.bendAmount);
            }
        }
        else if (voiced && ! wait && f.frameDb < f.levelDb - 4.0f)
        {
            // a sound just starting out of silence: most of the analysis window still holds the silence before it, and a pitch
            // read from a part-filled window comes out sharp. Wait the few milliseconds until the window has filled.
            candidate = -1;  stable = 0;
        }
        else if (voiced && ! wait)
        {
            const float target = raw + 12.0f * (float) p.octave + (float) p.transpose;
            const int cand = snap (target);
            if (cand == candidate) ++stable; else { candidate = cand;  stable = 1;  peakDb = f.levelDb; }
            peakDb = std::max (peakDb, f.levelDb);
            if (stable >= framesFor (p.noteOnMs) && medianFill >= 3)
            {
                changeTo (offset, cand, velocityFrom (std::max (peakDb, sinceOnset < 10 ? onsetPeak : -120.0f)), false);
                stable = 0;  candidate = -1;  silent = 0;
            }
        }
        else { candidate = -1;  stable = 0; }

        if (! p.bendOn && bendSent != 8192 && held.empty()) sendBend (offset, 0.0f);
        controllers (offset, f, voiced ? raw : -1.0f);

        // the editor's trace
        const int w = status.traceWrite.load (std::memory_order_relaxed);
        status.trace[(size_t) w] = { voiced ? raw : 0.0f, f.clarity, f.levelDb, heldRoot };
        status.traceWrite.store ((w + 1) % traceSize, std::memory_order_relaxed);
        status.levelDb.store (f.levelDb, std::memory_order_relaxed);
        status.note.store (voiced ? raw : 0.0f, std::memory_order_relaxed);
        status.gate.store (gate, std::memory_order_relaxed);
    }

    float clarityNeeded() const   { return 0.40f + 0.40f * p.tracking; }

    void changeTo (int offset, int root, int vel, bool legato)
    {
        const int ch = p.noteChannel - 1;
        auto next = chordFor (root);
        if (legato && ! held.empty())
        {
            for (int n : next) if (std::find (held.begin(), held.end(), n) == held.end()) { emit (offset, 0x90 | ch, n, vel);  monitor.noteOn (n, (float) vel / 127.0f); }
            for (int n : held) if (std::find (next.begin(), next.end(), n) == next.end()) { emit (offset, 0x80 | ch, n, 0);  monitor.noteOff (n); }
        }
        else
        {
            for (int n : held) { emit (offset, 0x80 | ch, n, 0);  monitor.noteOff (n); }
            if (p.bendOn && bendSent != 8192) { emit (offset, 0xE0 | ch, 0, 64);  bendSent = 8192;  bendNow = 0.0f;  monitor.setBend (0.0f); }
            for (int n : next) { emit (offset, 0x90 | ch, n, vel);  monitor.noteOn (n, (float) vel / 127.0f); }
        }
        held = next;  heldRoot = root;  lastChord = next;  heldFrames = 0;
        status.held.store (root);
        status.chordSize.store (std::min ((int) next.size(), 8));
        for (size_t i = 0; i < next.size() && i < 8; ++i) status.chord[i].store (next[i]);
    }

    void noteOffAll (int offset)
    {
        for (int n : held) { emit (offset, 0x80 | (p.noteChannel - 1), n, 0);  monitor.noteOff (n); }
        if (bendSent != 8192) { emit (offset, 0xE0 | (p.noteChannel - 1), 0, 64);  bendSent = 8192;  bendNow = 0.0f;  monitor.setBend (0.0f);  status.bend.store (0.0f); }
        held.clear();  heldRoot = -1;  silent = 0;
        status.held.store (-1);  status.chordSize.store (0);
    }

    void sendBend (int offset, float semis)
    {
        const float target = std::clamp (semis / (float) std::max (1, p.bendRange), -1.0f, 1.0f);
        const float k = 1.0f - std::exp (-(float) hopSeconds / std::max (0.001f, p.bendSmoothMs * 0.001f));
        bendNow += k * (target - bendNow);
        if (std::abs (semis) < 1.0e-6f && std::abs (bendNow) < 0.002f) bendNow = 0.0f;
        const int v = std::clamp ((int) std::lround (8192.0f + bendNow * 8191.0f), 0, 16383);
        if (std::abs (v - bendSent) >= 8 || (v == 8192 && bendSent != 8192))
        {
            emit (offset, 0xE0 | (p.noteChannel - 1), v & 127, v >> 7);
            bendSent = v;
        }
        monitor.setBend (bendNow);
        status.bend.store (bendNow, std::memory_order_relaxed);
    }

    void controllers (int offset, const dsp::Frame& f, float raw)
    {
        for (int i = 0; i < numCc; ++i)
        {
            const auto& c = p.cc[(size_t) i];
            float v = 0.0f;
            switch (c.source)
            {
                case srcLoudness:   v = gate ? std::clamp ((f.levelDb - p.thresholdDb) / 36.0f, 0.0f, 1.0f) : 0.0f; break;
                case srcBrightness: v = gate ? std::clamp ((f.brightDb + 30.0f) / 30.0f, 0.0f, 1.0f) : ccSmooth[(size_t) i]; break;
                case srcVowel:      v = gate ? f.vowel : ccSmooth[(size_t) i]; break;
                case srcPitch:      v = raw > 0.0f ? std::clamp ((raw - p.lowNote) / std::max (1.0f, p.highNote - p.lowNote), 0.0f, 1.0f) : ccSmooth[(size_t) i]; break;
                default:            v = gate ? std::clamp (1.0f - f.clarity, 0.0f, 1.0f) : 0.0f; break;
            }
            const float k = 1.0f - std::exp (-(float) hopSeconds / std::max (0.001f, c.smoothMs * 0.001f));
            ccSmooth[(size_t) i] += k * (v - ccSmooth[(size_t) i]);
            float y = ccSmooth[(size_t) i];
            if (std::abs (c.curve) > 1.0e-4f) y = std::pow (y, std::exp2 (-2.0f * c.curve));
            y = c.lo + (c.hi - c.lo) * y;
            status.ccValue[(size_t) i].store (y, std::memory_order_relaxed);
            if (i == 0 || (c.on && c.source == srcLoudness && ! p.cc[0].on)) monitor.setBreath (c.on && c.source == srcLoudness ? y : 1.0f);
            if (! c.on) continue;
            const int cv = std::clamp ((int) std::lround (y * 127.0f), 0, 127);
            if (cv != ccSent[(size_t) i]) { emit (offset, 0xB0 | (p.noteChannel - 1), c.cc, cv);  ccSent[(size_t) i] = cv; }
        }
    }

    // ---- the trigger matcher ----
    static float distance (const Features& a, const Features& b)
    {
        float d = 0.0f;
        for (size_t k = 0; k < a.size(); ++k) { const float w = k < (size_t) dsp::numBands ? 1.0f : 1.6f;  d += w * (a[k] - b[k]) * (a[k] - b[k]); }
        return std::sqrt (d);
    }
    // A pad you trained wins whenever the sound lands inside the cloud of your own takes: how close it must be is measured against how
    // much your takes differ from each other (their spread), not as a raw distance, so a trained sound is not lost to a built-in pad
    // that merely has a similar brightness. Outside every trained cloud, the nearest pad wins as before (or none, past the sensitivity).
    static float spreadOf (const std::vector<Features>& ex)       // the typical distance from one of your takes to its nearest other take
    {
        if (ex.size() < 2) return 0.6f;
        std::vector<float> nn;
        for (size_t i = 0; i < ex.size(); ++i)
        {
            float nearest = 1.0e9f;
            for (size_t j = 0; j < ex.size(); ++j) if (j != i) nearest = std::min (nearest, distance (ex[i], ex[j]));
            nn.push_back (nearest);
        }
        std::sort (nn.begin(), nn.end());
        return nn[nn.size() / 2];                                     // the median: one odd take does not widen the pad
    }
    int classify (const Features& f) const
    {
        int bestTrained = -1;  float bestScore = 1.0e9f;
        int best = -1;  float bestD = 1.0e9f;
        for (int i = 0; i < numPads; ++i)
        {
            if (! p.padOn[(size_t) i]) continue;
            if (pads[(size_t) i].builtin)
            {
                // untrained kick, snare and hat: told apart by brightness alone (the centroid, feature 16: 0 = 1 kHz, +-1 = x4 / 4)
                static const float ideal[3] = { -1.4f, 0.35f, 1.7f };
                const float d = 2.0f * std::abs (f[(size_t) dsp::numBands] - ideal[i]) * 1.15f;
                if (d < bestD) { bestD = d;  best = i; }
                continue;
            }
            float d = 1.0e9f;
            for (const auto& e : pads[(size_t) i].examples) d = std::min (d, distance (f, e));
            const float radius = std::clamp (1.0f + 1.0f * spreadOf (pads[(size_t) i].examples), 1.2f, 2.0f);
            if (d / radius < bestScore) { bestScore = d / radius;  bestTrained = i; }
            if (d < bestD) { bestD = d;  best = i; }
        }
        if (bestTrained >= 0 && bestScore <= 1.0f) return bestTrained;
        return bestD < 2.2f + 3.0f * p.trigSens ? best : -1;
    }

    void restoreBuiltin (int i)   { pads[(size_t) i].examples.clear();  pads[(size_t) i].builtin = true; }

    Params p;
    bool first = true, pendingFlush = false;
    double rate = 48000.0, aRate = 24000.0, hopSeconds = 128.0 / 24000.0;
    dsp::Analyser analyser;
    Monitor monitor;
    std::vector<Event>* out = nullptr;

    std::vector<int> held, lastChord;
    int heldFrames = 0;
    int heldRoot = -1, candidate = -1, stable = 0, silent = 0, closeCount = 0;
    bool gate = false, blockPitch = false;
    float slowDb = -120.0f, peakDb = -120.0f, onsetPeak = -120.0f;
    std::array<float, 3> recentClarity {}, recentNote {};
    int refractory = 0, pendingTrig = -1, sinceOnset = 1000, onsetFrames = 0;
    std::array<float, 3> med {};
    int medianFill = 0;
    float bendNow = 0.0f;  int bendSent = 8192;
    std::array<int, numCc> ccSent {};
    std::array<float, numCc> ccSmooth {};
    std::vector<Off> offs;

    std::array<Pad, numPads> pads {};
    int trainPad = -1, trainLeft = 0;
    std::vector<float> calibLevels;
    std::array<double, 12> keyHist {};
};

} // namespace skweepy::song
