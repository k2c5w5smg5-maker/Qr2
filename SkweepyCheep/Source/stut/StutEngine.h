// Woodpecker: the sound engine. A beat repeater: it grabs a piece of the sound coming in and plays it again and again
// (STUTTER is how long the piece is, REFRESH how often a new piece is grabbed), moves the repeats as they go
// (roll, pitch, reverse, tape stop), and runs the result through 24 small effects.
// Plain C++, no JUCE, nothing allocated while playing; stereo in, stereo out, no latency.
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

namespace skweepy::stut
{

constexpr int numModules = 24;
enum Module : int
{
    modGate = 0, modDuck, modFade, modLoPass, modHiPass, modPhone, modSaturate, modDistort, modExcite, modCrush, modLofi, modVinyl,
    modVibrato, modTremolo, modTape, modChorus, modFlanger, modPhaser, modDeEss, modDelay, modReverb, modSpread, modComp, modLimiter
};

struct ModuleInfo { const char* id; const char* name; const char* second; float secondDefault; const char* what; const char* secondWhat; };
inline const ModuleInfo& moduleInfo (int m)
{
    static const ModuleInfo table[numModules] = {
        { "gate",    "GATE",      "SHAPE", 0.0f,  "Cuts the end off every repeat. Further right: shorter.", "Square cut, or (right) each repeat falls away." },
        { "duck",    "SIDECHAIN", "RATE",  0.3f,  "Pumps the level on the beat, like a kick ducking it.", "How often: every 1/2, 1/4, 1/8 or 1/16." },
        { "fade",    "FADE",      "IN/OUT", 0.0f, "Fades the level across each refresh.", "Left half: fades out. Right half: fades in." },
        { "lp",      "LO PASS",   "RES",   0.15f, "Takes the top off. Further right: darker.", "Resonance: a peak where the filter cuts." },
        { "hp",      "HI PASS",   "RES",   0.15f, "Takes the bottom off. Further right: thinner.", "Resonance: a peak where the filter cuts." },
        { "phone",   "PHONE",     "TUNE",  0.5f,  "Narrows the sound to a telephone band.", "Where the band sits: low to high." },
        { "sat",     "SATURATE",  "BIAS",  0.0f,  "Warm overdrive.", "Lopsided: adds the even, tube-like harmonics." },
        { "dist",    "DISTORT",   "FOLD",  0.0f,  "Hard distortion.", "Clips (left) or folds the wave back on itself (right)." },
        { "excite",  "EXCITE",    "TUNE",  0.5f,  "Adds new harmonics to the top.", "From where up: 2 kHz to 8 kHz." },
        { "crush",   "BITCRUSH",  "SMOOTH", 0.0f, "Fewer bits: 16 down to 3.", "Rounds the crushed sound off." },
        { "lofi",    "LO-FI",     "SMOOTH", 0.2f, "A lower sample rate, as an old sampler.", "Rounds it off." },
        { "vinyl",   "VINYL",     "DUST",  0.5f,  "A worn record: no deep bass, no top.", "Crackle and hiss." },
        { "vib",     "VIBRATO",   "RATE",  0.55f, "Wobbles the pitch, in time.", "1 bar, 1/2, 1/4, 1/8, 1/16 or 1/32." },
        { "trem",    "TREMOLO",   "RATE",  0.55f, "Wobbles the level, in time.", "1/4, 1/8, 1/8T, 1/16, 1/16T or 1/32." },
        { "tape",    "TAPE",      "WOW",   0.4f,  "Tape: soft saturation and a rolled-off top.", "How unsteady the tape runs." },
        { "chorus",  "CHORUS",    "RATE",  0.4f,  "Doubles the sound with slowly moving copies.", "How fast they move." },
        { "flanger", "FLANGER",   "FEED",  0.5f,  "A jet sweep, once a bar.", "Feedback: how sharp the sweep is." },
        { "phaser",  "PHASER",    "RATE",  0.45f, "Moving notches.", "How fast they move." },
        { "deess",   "DE-ESS",    "TUNE",  0.5f,  "Holds harsh highs down when they jump out.", "From where up: 4 kHz to 10 kHz." },
        { "delay",   "DELAY",     "TIME",  0.6f,  "Echoes that bounce left and right, in time.", "1/32, 1/16, 1/8T, 1/8, 1/8D or 1/4." },
        { "reverb",  "REVERB",    "SIZE",  0.5f,  "A room around the sound.", "How big the room is." },
        { "spread",  "SPREAD",    "MONO",  0.5f,  "Wider stereo.", "Below this the bass stays in the middle: 80 to 400 Hz." },
        { "comp",    "COMP",      "REL",   0.3f,  "Compressor: evens the level out and brings it up.", "How slowly it lets go." },
        { "limit",   "LIMITER",   "REL",   0.3f,  "Pushes the level up against a ceiling just under full scale.", "How slowly it lets go." },
    };
    return table[(size_t) std::clamp (m, 0, numModules - 1)];
}

// each effect's Advanced tab: one more control of its own (its default leaves the effect as it was), then the same five for all:
// mix, trim, motion (the amount swings with a tempo LFO), motion rate and build (the amount climbs or falls across each refresh)
struct ThirdInfo { const char* name; float def; const char* what; };
inline const ThirdInfo& moduleThird (int m)
{
    static const ThirdInfo table[numModules] = {
        { "SMOOTH",  0.5f, "How softly the gate opens and closes: left snaps, right glides." },
        { "CURVE",   0.5f, "The pump's shape: left comes back slowly, right snaps back." },
        { "CURVE",   0.5f, "The fade's shape: left is quick at first, right is slow at first." },
        { "DRIVE",   0.0f, "Pushes the sound into the filter, for a growl at the peak." },
        { "DRIVE",   0.0f, "Pushes the sound into the filter, for a growl at the peak." },
        { "WIDTH",   0.5f, "How wide the band is: left a tin can, right a radio." },
        { "TONE",    1.0f, "Takes the fizz off the top: left darker." },
        { "TONE",    1.0f, "Takes the fizz off the top: left darker." },
        { "DRIVE",   0.5f, "How hard the new harmonics are driven." },
        { "DITHER",  0.0f, "A little noise before the bits are cut: smoother, hissier." },
        { "JITTER",  0.0f, "The sample clock wavers, like a worn-out sampler." },
        { "RUMBLE",  0.0f, "The low rumble of the turntable's motor." },
        { "SHAPE",   0.0f, "Sine (left) to triangle (right)." },
        { "SHAPE",   0.0f, "Smooth (left) to a hard on-off chop (right)." },
        { "HISS",    0.5f, "How much tape hiss." },
        { "DEPTH",   0.5f, "How far the copies drift." },
        { "RATE",    0.5f, "How often it sweeps: 4 bars, 2 bars, 1 bar, 1/2 or 1/4." },
        { "FEED",    0.5f, "Feedback: how sharp the notches are." },
        { "SPEED",   0.5f, "How quickly it lets go after a harsh sound." },
        { "FEED",    0.5f, "How long the echoes last." },
        { "DAMP",    0.5f, "How dark the room is: left bright tiles, right heavy curtains." },
        { "DELAY",   0.5f, "The delay that makes the width: short is tight, long is wide." },
        { "RATIO",   0.5f, "How hard it holds the level down: 2:1 (left) up to a brick wall (right)." },
        { "CEILING", 1.0f, "How high the ceiling is: from -12 dB (left) up to just under full scale (right)." },
    };
    return table[(size_t) std::clamp (m, 0, numModules - 1)];
}
constexpr int numMotionRates = 7;
inline double motionBeats (int i)      { static const double v[numMotionRates] = { 16.0, 8.0, 4.0, 2.0, 1.0, 0.5, 0.25 }; return v[(size_t) std::clamp (i, 0, numMotionRates - 1)]; }
inline const char* motionName (int i)  { static const char* v[numMotionRates] = { "4 bars", "2 bars", "1 bar", "1/2", "1/4", "1/8", "1/16" }; return v[(size_t) std::clamp (i, 0, numMotionRates - 1)]; }

// the lengths STUTTER can take when it follows the tempo, as parts of a bar (4 beats)
constexpr int numStutterDivs = 13;
inline double stutterBars (int i)
{
    static const double v[numStutterDivs] = { 1.0 / 64, 1.0 / 48, 1.0 / 32, 1.0 / 24, 1.0 / 16, 1.0 / 12, 3.0 / 32, 1.0 / 8, 1.0 / 6, 3.0 / 16, 1.0 / 4, 1.0 / 2, 1.0 };
    return v[(size_t) std::clamp (i, 0, numStutterDivs - 1)];
}
inline const char* stutterName (int i)
{
    static const char* v[numStutterDivs] = { "1/64", "1/32T", "1/32", "1/16T", "1/16", "1/8T", "1/16D", "1/8", "1/4T", "1/8D", "1/4", "1/2", "1 bar" };
    return v[(size_t) std::clamp (i, 0, numStutterDivs - 1)];
}
constexpr int numRefreshDivs = 7;
inline double refreshBars (int i)
{
    static const double v[numRefreshDivs] = { 1.0 / 16, 1.0 / 8, 1.0 / 4, 1.0 / 2, 1.0, 2.0, 4.0 };
    return v[(size_t) std::clamp (i, 0, numRefreshDivs - 1)];
}
inline const char* refreshName (int i)
{
    static const char* v[numRefreshDivs] = { "1/16", "1/8", "1/4", "1/2", "1 bar", "2 bars", "4 bars" };
    return v[(size_t) std::clamp (i, 0, numRefreshDivs - 1)];
}

struct Params
{
    bool on = true;
    int trigger = 0;                       // 0: always, 1: while a key is held, 2: while a key is held, and the key sets the length
    bool stutterSync = true;  int stutterDiv = 4;  float stutterMs = 120.0f;
    bool refreshSync = true;  int refreshDiv = 3;  float refreshMs = 1000.0f;
    float depth = 1.0f;                    // how much of the repeats replaces the sound coming in
    bool freeze = false;                   // keeps the grabbed piece
    float swing = 0.0f;                    // every other repeat arrives late (1 = triplet feel)
    float roll = 0.0f;                     // -1..1: the repeats get longer / shorter across each refresh
    float pitch = 0.0f;                    // semitones the repeats have risen (or fallen) by the end of each refresh
    float reverse = 0.0f;                  // the chance that a repeat plays backwards
    float stop = 0.0f;                     // the last part of each refresh (0..1 of it) slows to a halt, as a tape
    float mix = 1.0f, volumeDb = 0.0f;
    uint32_t seed = 1;
    std::array<bool, numModules> modOn {};
    std::array<float, numModules> amt {}, tone {};
    // the Advanced tab of each effect
    std::array<float, numModules> third {}, wetMix {}, trimDb {}, motion {}, build {};
    std::array<int, numModules> motionRate {};
    Params()
    {
        amt.fill (0.5f);  wetMix.fill (1.0f);  motionRate.fill (2);
        for (int m = 0; m < numModules; ++m) { tone[(size_t) m] = moduleInfo (m).secondDefault;  third[(size_t) m] = moduleThird (m).def; }
    }
};

// how long repeat k is, in samples: the roll and the swing applied to the base length. (The editor draws the pattern with this too.)
inline double repeatLength (const Params& p, double baseLen, double cycleLen, double repStart, int k, double minLen, double maxLen)
{
    const double u = cycleLen > 0.0 ? std::clamp (repStart / cycleLen, 0.0, 1.0) : 0.0;
    double len = baseLen;
    if (std::abs (p.roll) > 0.001f)
    {
        const double steps = p.stutterSync ? std::min (3.0, std::floor (std::abs ((double) p.roll) * 4.0 * u + 1.0e-6)) : std::abs ((double) p.roll) * 3.0 * u;
        len *= std::pow (2.0, p.roll > 0.0f ? -steps : steps);
    }
    if (p.swing > 0.001f) len *= (k & 1) ? 1.0 - p.swing / 3.0 : 1.0 + p.swing / 3.0;
    return std::clamp (len, minLen, std::max (minLen, std::min (maxLen, cycleLen)));
}

namespace dsp
{
    constexpr float pi = 3.14159265358979f, twoPi = 6.28318530717959f;
    inline float dbToGain (float db)        { return std::pow (10.0f, db * 0.05f); }
    inline float frac (double x)            { return (float) (x - std::floor (x)); }

    // a state-variable filter (the trapezoid one): low, band and high outputs at once
    struct Svf
    {
        float g = 0.1f, k = 1.4f, a1 = 0, a2 = 0, a3 = 0, s1 = 0, s2 = 0, lp = 0, bp = 0, hp = 0;
        void set (double sr, double f, double q)
        {
            g = (float) std::tan (3.141592653589793 * std::clamp (f, 10.0, 0.46 * sr) / sr);  k = (float) (1.0 / std::max (0.3, q));
            a1 = 1.0f / (1.0f + g * (g + k));  a2 = g * a1;  a3 = g * a2;
        }
        void run (float x)
        {
            const float v3 = x - s2, v1 = a1 * s1 + a2 * v3, v2 = s2 + a2 * s1 + a3 * v3;
            s1 = 2.0f * v1 - s1;  s2 = 2.0f * v2 - s2;
            lp = v2;  bp = v1;  hp = x - k * v1 - v2;
        }
        void reset()                        { s1 = s2 = lp = bp = hp = 0.0f; }
    };

    struct OnePole
    {
        float z = 0.0f, a = 1.0f;
        void set (double sr, double f)      { a = (float) (1.0 - std::exp (-6.283185307179586 * std::min (f, 0.45 * sr) / sr)); }
        float lp (float x)                  { z += (x - z) * a;  return z; }
        float hp (float x)                  { z += (x - z) * a;  return x - z; }
        void reset()                        { z = 0.0f; }
    };

    // a delay line read at any (fractional) distance behind the write position
    struct Line
    {
        std::vector<float> buf;  int w = 0, mask = 0;
        void prepare (int maxSamples)       { int n = 16; while (n < maxSamples + 8) n <<= 1; buf.assign ((size_t) n, 0.0f); mask = n - 1; w = 0; }
        void clear()                        { std::fill (buf.begin(), buf.end(), 0.0f); }
        void push (float x)                 { buf[(size_t) w] = x;  w = (w + 1) & mask; }
        float tap (int d) const             { return buf[(size_t) ((w - d) & mask)]; }
        float read (float d) const
        {
            const float pos = (float) w - d;  const float fl = std::floor (pos);  const int i = (int) fl;  const float t = pos - fl;
            const float a = buf[(size_t) (i & mask)], b = buf[(size_t) ((i + 1) & mask)];
            return a + (b - a) * t;
        }
    };

    struct Rng
    {
        uint32_t s = 0x9e3779b9u;
        uint32_t next()                     { s ^= s << 13;  s ^= s >> 17;  s ^= s << 5;  return s; }
        float uni()                         { return (float) (next() >> 8) * (1.0f / 16777216.0f); }      // 0..1
        float bi()                          { return uni() * 2.0f - 1.0f; }
    };

    // waveshapers that do not alias much: the average of the curve between this sample and the last (first-order ADAA)
    inline float lnCosh (float v)           { const float a = std::abs (v);  return a + std::log1p (std::exp (-2.0f * a)) - 0.69314718f; }
    inline float clipInt (float v)          { const float a = std::abs (v);  return a <= 1.0f ? 0.5f * v * v : a - 0.5f; }
    inline float foldInt (float v)          { return -(2.0f / pi) * std::cos (v * 0.5f * pi); }
    struct Shaper
    {
        float last = 0.0f, lastF = 0.0f;
        template <typename F, typename I> float run (float v, F&& curve, I&& integral)
        {
            const float f = integral (v), d = v - last;
            const float y = std::abs (d) > 1.0e-4f ? (f - lastF) / d : curve (0.5f * (v + last));
            last = v;  lastF = f;
            return y;
        }
        void reset()                        { last = 0.0f;  lastF = 0.0f; }
    };
}

class StutEngine
{
public:
    struct Status
    {
        float cycle = 0.0f, repeat = 0.0f;       // how far through the refresh, and through the repeat
        int repeatIndex = 0;  bool live = true, engaged = false, frozen = false;
        float sliceSeconds = 0.0f, cycleSeconds = 0.0f, level = 0.0f;
    };
    static constexpr int peakBins = 96;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        capLen = (int) (6.5 * sr);
        for (auto& c : cap) { c.l.assign ((size_t) capLen, 0.0f);  c.r.assign ((size_t) capLen, 0.0f);  c.count = 0; }
        for (auto& l : stopRing) l.prepare ((int) (4.0 * sr));
        for (auto& l : vibLine) l.prepare ((int) (0.03 * sr));
        for (auto& l : tapeLine) l.prepare ((int) (0.02 * sr));
        for (auto& l : chorusLine) l.prepare ((int) (0.05 * sr));
        for (auto& l : flangerLine) l.prepare ((int) (0.02 * sr));
        for (auto& l : delayLine) l.prepare ((int) (2.05 * sr));
        spreadLine.prepare ((int) (0.03 * sr));
        static const int combTune[8] = { 1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617 }, apTune[4] = { 556, 441, 341, 225 };
        const double scale = sr / 44100.0;
        for (int ch = 0; ch < 2; ++ch)
        {
            for (int i = 0; i < 8; ++i) { comb[ch][i].assign ((size_t) ((combTune[i] + ch * 23) * scale) + 1, 0.0f);  combPos[ch][i] = 0;  combLp[ch][i] = 0.0f; }
            for (int i = 0; i < 4; ++i) { allp[ch][i].assign ((size_t) ((apTune[i] + ch * 23) * scale) + 1, 0.0f);  allpPos[ch][i] = 0; }
        }
        kFade = (float) (1.0 - std::exp (-1.0 / (0.008 * sr)));
        kFast = (float) (1.0 - std::exp (-1.0 / (0.0008 * sr)));
        kCtl = (float) (1.0 - std::exp (-(double) chunkSize / (0.02 * sr)));
        engStep = (float) (1.0 / (0.004 * sr));
        reset();
    }

    void reset()
    {
        for (auto& c : cap) c.count = 0;
        curBuf = 0;  capturing = false;  needCapture = false;  sliceBase = 1.0;
        cyclePos = 0.0;  cycleLen = sr;  repIndex = 0;  repStart = 0.0;  repLen = sr;  cycleCount = 0;
        cur = Head();  prev = Head();  xf = 1.0f;  xfInc = 0.01f;
        engGain = 0.0f;  idle = true;  wasLocked = false;  retrigger = false;
        held = 0;  keyDiv = -1;  heldKeys.fill (false);
        for (auto& l : stopRing) l.clear();
        stopLag = 0.0f;  stopPrevLag = 0.0f;  stopXf = 1.0f;  stopGain = 1.0f;
        for (int m = 0; m < numModules; ++m) { wet[(size_t) m] = 0.0f;  moduleIdle[(size_t) m] = true;  amtS[(size_t) m] = p.amt[(size_t) m];  toneS[(size_t) m] = p.tone[(size_t) m];
                                          thirdS[(size_t) m] = p.third[(size_t) m];  wetMixS[(size_t) m] = p.wetMix[(size_t) m];  trimS[(size_t) m] = dsp::dbToGain (p.trimDb[(size_t) m]); }
        depthS = p.depth;  mixS = p.mix;  volS = dsp::dbToGain (p.volumeDb);
        for (auto& b : peaks) b.store (0.0f, std::memory_order_relaxed);
        peakBin = -1;  levelNow = 0.0f;
        rng.s = 0x9e3779b9u ^ (p.seed * 2654435761u);  if (rng.s == 0) rng.s = 1;
    }

    void setParams (const Params& q)                          { p = q; }
    const Params& params() const                              { return p; }

    // once per block: the tempo, whether the host is playing, and where (in quarter notes) this block starts
    void setTransport (double bpm, bool playing, double ppq)
    {
        tempo = std::clamp (bpm, 20.0, 400.0);
        spb = sr * 60.0 / tempo;
        hostPlaying = playing;
        if (playing) beat = ppq;
        const bool locked = playing && p.refreshSync && p.trigger == 0;
        if (locked && ! idle)
        {
            const double len = currentCycleLen();
            const double cycleBeats = len / spb;
            double expected = std::fmod (ppq, cycleBeats);  if (expected < 0.0) expected += cycleBeats;
            expected *= spb;
            double diff = expected - cyclePos;
            while (diff > 0.5 * len) diff -= len;
            while (diff < -0.5 * len) diff += len;
            if (! wasLocked || std::abs (diff) > 3.0 || std::abs (len - cycleLen) > 1.0) resync (expected);
            else cyclePos += diff;
        }
        wasLocked = locked;
    }

    void noteOn (int note)
    {
        if (note < 0 || note > 127) return;
        if (! heldKeys[(size_t) note]) { heldKeys[(size_t) note] = true;  ++held; }
        keyDiv = numStutterDivs - 1 - (note % 12);            // C: 1 bar, C#: 1/2, D: 1/4 ... B: 1/32T
        if (p.trigger != 0) retrigger = true;
    }
    void noteOff (int note)
    {
        if (note < 0 || note > 127 || ! heldKeys[(size_t) note]) return;
        heldKeys[(size_t) note] = false;  held = std::max (0, held - 1);
    }
    void allNotesOff()                                        { heldKeys.fill (false);  held = 0; }

    Status status() const
    {
        Status s;
        s.cycle = (float) std::clamp (cyclePos / std::max (1.0, cycleLen), 0.0, 1.0);
        s.repeat = (float) std::clamp ((cyclePos - repStart) / std::max (1.0, repLen), 0.0, 1.0);
        s.repeatIndex = repIndex;  s.live = cur.live;  s.engaged = ! idle && wantEngaged();  s.frozen = p.freeze;
        s.sliceSeconds = (float) (sliceBase / sr);  s.cycleSeconds = (float) (cycleLen / sr);  s.level = levelNow;
        return s;
    }
    float peak (int bin) const                                { return peaks[(size_t) std::clamp (bin, 0, peakBins - 1)].load (std::memory_order_relaxed); }
    double repeatLengthNow() const                            { return repLen; }
    double cycleLengthNow() const                             { return cycleLen; }
    int repeatIndexNow() const                                { return repIndex; }
    int cyclesStarted() const                                 { return cycleCount; }

    // in place
    void process (float* l, float* r, int n)
    {
        int done = 0;
        while (done < n)
        {
            const int c = std::min (chunkSize, n - done);
            chunk (l + done, r + done, c);
            done += c;
        }
    }

private:
    static constexpr int chunkSize = 32;
    static constexpr double edge = 0.001;      // a boundary that falls on a sample is not missed by a rounding error
    struct Head { double pos = 0.0, inc = 1.0;  bool live = true;  int buf = 0; };
    struct Capture { std::vector<float> l, r;  int count = 0; };

    bool wantEngaged() const                                  { return p.on && (p.trigger == 0 || held > 0); }
    double minLen() const                                     { return 0.0015 * sr; }
    double currentCycleLen() const
    {
        return std::max (64.0, p.refreshSync ? refreshBars (p.refreshDiv) * 4.0 * spb : (double) p.refreshMs * 0.001 * sr);
    }
    double baseLen() const
    {
        if (p.trigger == 2 && keyDiv >= 0) return stutterBars (keyDiv) * 4.0 * spb;
        return p.stutterSync ? stutterBars (p.stutterDiv) * 4.0 * spb : (double) p.stutterMs * 0.001 * sr;
    }
    double lenFor (int k) const                               { return repeatLength (p, baseLen(), cycleLen, repStart, k, minLen(), (double) capLen - 4.0); }

    void setHead (const Head& h)
    {
        const bool same = h.live && cur.live;
        prev = cur;  cur = h;
        xf = same ? 1.0f : 0.0f;
        xfInc = (float) (1.0 / std::clamp (repLen * 0.25, 8.0, 0.002 * sr));
    }
    void beginCapture (double firstLen)
    {
        curBuf = 1 - curBuf;  cap[(size_t) curBuf].count = 0;  capturing = true;  sliceBase = firstLen;  peakBin = -1;
    }
    Head makeHead()
    {
        const auto& c = cap[(size_t) curBuf];
        const double u = std::clamp (repStart / std::max (1.0, cycleLen), 0.0, 1.0);
        const double speed = std::pow (2.0, (double) p.pitch * u / 12.0);
        Head h;  h.live = false;  h.buf = curBuf;
        if (rng.uni() < p.reverse) { h.pos = std::max (0.0, std::min ({ repLen * speed, sliceBase, (double) c.count }) - 1.0);  h.inc = -speed; }
        else                       { h.pos = 0.0;  h.inc = speed; }
        return h;
    }
    void startCycle (double newPos)
    {
        cycleLen = currentCycleLen();
        cyclePos = newPos >= 0.0 && newPos < cycleLen ? newPos : 0.0;
        ++cycleCount;  repIndex = 0;  repStart = 0.0;  needCapture = false;
        repLen = lenFor (0);
        if (p.freeze && cap[(size_t) curBuf].count > 8) setHead (makeHead());
        else { beginCapture (repLen);  setHead (Head()); }
    }
    void nextRepeat()
    {
        ++repIndex;  repStart += repLen;  repLen = lenFor (repIndex);
        if (needCapture && ! p.freeze) { needCapture = false;  beginCapture (repLen);  setHead (Head()); }
        else if (cap[(size_t) curBuf].count < 8) setHead (Head());
        else setHead (makeHead());
    }
    // the host jumped, or the stutter was switched on in the middle of a refresh: join the grid where it is now
    void resync (double expected)
    {
        if (expected < 1.5) { startCycle (expected);  return; }
        cycleLen = currentCycleLen();
        cyclePos = std::min (expected, cycleLen - 1.0);
        ++cycleCount;  repIndex = 0;  repStart = 0.0;  repLen = lenFor (0);
        while (repStart + repLen <= cyclePos + edge && repIndex < 100000) { ++repIndex;  repStart += repLen;  repLen = lenFor (repIndex); }
        if (p.freeze && cap[(size_t) curBuf].count > 8) setHead (makeHead());
        else { needCapture = true;  setHead (Head()); }
    }

    // what a head plays now; then it moves on
    void readHead (Head& h, float xl, float xr, float& ol, float& orr, bool mayWrap)
    {
        if (h.live) { ol = xl;  orr = xr;  return; }
        const auto& c = cap[(size_t) h.buf];
        const double top = (double) std::max (1, c.count) - 1.0;
        const double q = std::clamp (h.pos, 0.0, top);
        const int i = (int) q;  const float t = (float) (q - (double) i);
        if (t < 1.0e-6f) { ol = c.l[(size_t) i];  orr = c.r[(size_t) i]; }
        else
        {
            const int n = std::max (1, c.count);
            const int i0 = std::max (0, i - 1), i2 = std::min (n - 1, i + 1), i3 = std::min (n - 1, i + 2);
            ol = hermite (c.l[(size_t) i0], c.l[(size_t) i], c.l[(size_t) i2], c.l[(size_t) i3], t);
            orr = hermite (c.r[(size_t) i0], c.r[(size_t) i], c.r[(size_t) i2], c.r[(size_t) i3], t);
        }
        h.pos += h.inc;
        if (! mayWrap) return;
        const double span = std::max (minLen(), std::min (sliceBase, top));
        if (h.inc > 0.0 && h.pos > top) { Head w = h;  w.pos = std::max (0.0, h.pos - span);  if (w.pos > top) w.pos = 0.0;  setHead (w); }
        else if (h.inc < 0.0 && h.pos < 0.0) { Head w = h;  w.pos = std::min (top, h.pos + span);  setHead (w); }
    }
    static float hermite (float a, float b, float c, float d, float t)
    {
        const float c1 = 0.5f * (c - a), c2 = a - 2.5f * b + 2.0f * c - 0.5f * d, c3 = 0.5f * (d - a) + 1.5f * (b - c);
        return ((c3 * t + c2) * t + c1) * t + b;
    }

    template <typename F> void runModule (int m, float* l, float* r, int n, F&& f)
    {
        const bool on = p.modOn[(size_t) m];
        float& w = wet[(size_t) m];
        if (! on && w <= 0.0f) { moduleIdle[(size_t) m] = true;  return; }
        if (moduleIdle[(size_t) m]) { resetModule (m);  moduleIdle[(size_t) m] = false; }
        for (int i = 0; i < n; ++i) { sl[i] = l[i];  sr2[i] = r[i]; }
        // the amount, moved by the Advanced tab's motion (a tempo LFO) and build (across each refresh)
        float a = amtS[(size_t) m];
        const float mo = p.motion[(size_t) m], bu = p.build[(size_t) m];
        if (mo > 0.0f) a += mo * 0.5f * std::sin (dsp::twoPi * dsp::frac (beat / motionBeats (p.motionRate[(size_t) m])));
        if (bu < 0.0f || bu > 0.0f) a += bu * (cycleArr[0] - 0.5f);
        if (mo > 0.0f || bu < 0.0f || bu > 0.0f) a = std::clamp (a, 0.0f, 1.0f);
        f (a, toneS[(size_t) m], thirdS[(size_t) m]);
        const float target = on ? 1.0f : 0.0f, mx = wetMixS[(size_t) m], tr = trimS[(size_t) m];
        for (int i = 0; i < n; ++i)
        {
            w += (target - w) * kFade;
            const float k = w * mx;
            l[i] = sl[i] + k * (l[i] * tr - sl[i]);  r[i] = sr2[i] + k * (r[i] * tr - sr2[i]);
        }
        if (on && w > 0.9999f) w = 1.0f;
        if (! on && w < 1.0e-4f) w = 0.0f;
    }

    // the TONE control of saturate and distort: a low pass after it (all the way right: none)
    void toneFilter (std::array<dsp::Svf, 2>& f, float* l, float* r, int n, float y)
    {
        if (y >= 0.999f) return;
        const double hz = 800.0 * std::pow (25.0, (double) y);
        f[0].set (sr, hz, 0.707);  f[1].set (sr, hz, 0.707);
        for (int i = 0; i < n; ++i) { f[0].run (l[i]);  l[i] = f[0].lp;  f[1].run (r[i]);  r[i] = f[1].lp; }
    }

    void resetModule (int m)
    {
        switch (m)
        {
            case modGate:     gateG = 1.0f; break;
            case modDuck:     duckG = 1.0f; break;
            case modFade:     fadeG = 1.0f; break;
            case modLoPass:   for (auto& f : lpF) f.reset(); break;
            case modHiPass:   for (auto& f : hpF) f.reset(); break;
            case modPhone:    for (auto& f : phoneLo) f.reset();  for (auto& f : phoneHi) f.reset(); break;
            case modSaturate: for (auto& s : satSh) s.reset();  for (auto& d : satDc) d.reset();  for (auto& f : satTone) f.reset(); break;
            case modDistort:  for (auto& s : distClip) s.reset();  for (auto& s : distFold) s.reset();  for (auto& f : distTone) f.reset(); break;
            case modExcite:   for (auto& f : excPre) f.reset();  for (auto& f : excPost) f.reset(); break;
            case modCrush:    for (auto& f : crushLp) f.reset(); break;
            case modLofi:     for (auto& f : lofiLp) f.reset();  lofiPhase = 1.0f;  lofiHold[0] = lofiHold[1] = 0.0f; break;
            case modVinyl:    for (auto& f : vinylHp) f.reset();  for (auto& f : vinylLp) f.reset();  for (auto& f : vinylBp) f.reset();  for (auto& f : hissLp) f.reset();  rumbleLp.reset(); break;
            case modVibrato:  for (auto& l : vibLine) l.clear(); break;
            case modTremolo:  break;
            case modTape:     for (auto& l : tapeLine) l.clear();  for (auto& f : tapeLp) f.reset();  for (auto& f : tapeHp) f.reset();  tapePh1 = tapePh2 = 0.0f; break;
            case modChorus:   for (auto& l : chorusLine) l.clear();  chorusPh = 0.0f; break;
            case modFlanger:  for (auto& l : flangerLine) l.clear();  flangerFb[0] = flangerFb[1] = 0.0f; break;
            case modPhaser:   for (auto& a : phaserZ) a.fill (0.0f);  phaserFb[0] = phaserFb[1] = 0.0f;  phaserPh = 0.0f; break;
            case modDeEss:    for (auto& f : essF) f.reset();  for (auto& f : essSplit) f.reset();  essEnv = 0.0f; break;
            case modDelay:    for (auto& l : delayLine) l.clear();  for (auto& f : delayLp) f.reset();  delayNow = 0.0f; break;
            case modReverb:
                for (int ch = 0; ch < 2; ++ch)
                {
                    for (int i = 0; i < 8; ++i) { std::fill (comb[ch][i].begin(), comb[ch][i].end(), 0.0f);  combLp[ch][i] = 0.0f; }
                    for (int i = 0; i < 4; ++i) std::fill (allp[ch][i].begin(), allp[ch][i].end(), 0.0f);
                }
                for (auto& f : revHp) f.reset();
                break;
            case modSpread:   spreadLine.clear();  for (auto& f : spreadHp) f.reset(); break;
            case modComp:     compEnv = 0.0f; break;
            case modLimiter:  limG = 1.0f; break;
            default: break;
        }
    }

    void chunk (float* l, float* r, int n)
    {
        // the knobs glide (no zipper noise)
        depthS += (p.depth - depthS) * kCtl;  mixS += (p.mix - mixS) * kCtl;  volS += (dsp::dbToGain (p.volumeDb) - volS) * kCtl;
        for (int m = 0; m < numModules; ++m)
        {
            amtS[(size_t) m] += (p.amt[(size_t) m] - amtS[(size_t) m]) * kCtl;
            toneS[(size_t) m] += (p.tone[(size_t) m] - toneS[(size_t) m]) * kCtl;
            thirdS[(size_t) m] += (p.third[(size_t) m] - thirdS[(size_t) m]) * kCtl;
            wetMixS[(size_t) m] += (p.wetMix[(size_t) m] - wetMixS[(size_t) m]) * kCtl;
            trimS[(size_t) m] += (dsp::dbToGain (p.trimDb[(size_t) m]) - trimS[(size_t) m]) * kCtl;
        }
        const double beatInc = 1.0 / spb;
        const bool want = wantEngaged();
        if (! want && engGain <= 0.0f)                              // switched off: the sound passes untouched
        {
            idle = true;
            for (int i = 0; i < n; ++i) { l[i] *= volS;  r[i] *= volS; }
            beat += beatInc * n;
            levelNow *= 0.9f;
            return;
        }
        if (idle)                                                   // switched on: a fresh start
        {
            idle = false;
            for (int m = 0; m < numModules; ++m) { wet[(size_t) m] = p.modOn[(size_t) m] ? 1.0f : 0.0f;  moduleIdle[(size_t) m] = true; }
            for (auto& ring : stopRing) ring.clear();
            stopLag = 0.0f;  stopXf = 1.0f;  stopGain = 1.0f;
            retrigger = false;
            if (hostPlaying && p.refreshSync && p.trigger == 0)
            {
                const double len = currentCycleLen(), cycleBeats = len / spb;
                double expected = std::fmod (beat, cycleBeats);  if (expected < 0.0) expected += cycleBeats;
                resync (expected * spb);
                wasLocked = true;
            }
            else startCycle (0.0);
        }
        for (int i = 0; i < n; ++i) { dl[i] = l[i];  dr[i] = r[i]; }

        // ---- the repeats ----
        for (int i = 0; i < n; ++i)
        {
            const float xl = l[i], xr = r[i];
            if (retrigger) { retrigger = false;  startCycle (0.0); }
            else if (cyclePos + edge >= cycleLen) startCycle (std::max (0.0, cyclePos - cycleLen));
            else if (cyclePos + edge >= repStart + repLen) nextRepeat();
            auto& c = cap[(size_t) curBuf];
            if (capturing)
            {
                if (c.count < capLen)
                {
                    c.l[(size_t) c.count] = xl;  c.r[(size_t) c.count] = xr;  ++c.count;
                    if ((double) c.count <= sliceBase)
                    {
                        const int bin = std::min (peakBins - 1, (int) ((double) (c.count - 1) * peakBins / std::max (1.0, sliceBase)));
                        const float pk = std::max (std::abs (xl), std::abs (xr));
                        if (bin != peakBin) { peakBin = bin;  peaks[(size_t) bin].store (pk, std::memory_order_relaxed); }
                        else if (pk > peaks[(size_t) bin].load (std::memory_order_relaxed)) peaks[(size_t) bin].store (pk, std::memory_order_relaxed);
                    }
                }
                else capturing = false;
            }
            float al, ar;
            readHead (cur, xl, xr, al, ar, true);
            if (xf < 1.0f)
            {
                float bl, br;
                readHead (prev, xl, xr, bl, br, false);
                const float w = 0.5f - 0.5f * std::cos (dsp::pi * xf);
                al = bl + w * (al - bl);  ar = br + w * (ar - br);
                xf = std::min (1.0f, xf + xfInc);
            }
            l[i] = xl + depthS * (al - xl);  r[i] = xr + depthS * (ar - xr);
            phaseArr[i] = (float) std::clamp ((cyclePos - repStart) / std::max (1.0, repLen), 0.0, 1.0);
            cycleArr[i] = (float) std::clamp (cyclePos / std::max (1.0, cycleLen), 0.0, 1.0);
            cyclePos += 1.0;
        }

        // ---- the tape stop: the last part of each refresh slows to a halt ----
        {
            const float stop = p.stop;
            for (int i = 0; i < n; ++i)
            {
                stopRing[0].push (l[i]);  stopRing[1].push (r[i]);
                const float u = cycleArr[i];
                const bool inStop = stop > 0.002f && u >= 1.0f - stop;
                if (inStop)
                {
                    const float v = std::clamp ((u - (1.0f - stop)) / stop, 0.0f, 1.0f);
                    stopLag = std::min (stopLag + v, (float) (stopRing[0].mask - 64));        // speed 1 - v: the lag grows by v a sample
                    stopGain = std::min (1.0f, (1.0f - v) / 0.12f);
                }
                else if (stopLag > 0.0f || stopGain < 1.0f) { stopPrevLag = stopLag;  stopPrevGain = stopGain;  stopLag = 0.0f;  stopGain = 1.0f;  stopXf = 0.0f; }
                if (stopLag > 0.0f || stopXf < 1.0f)
                {
                    float yl = stopLag > 0.0f ? stopRing[0].read (stopLag + 1.0f) * stopGain : l[i], yr = stopLag > 0.0f ? stopRing[1].read (stopLag + 1.0f) * stopGain : r[i];
                    if (stopXf < 1.0f)
                    {
                        const float ol = stopRing[0].read (stopPrevLag + 1.0f) * stopPrevGain, orr = stopRing[1].read (stopPrevLag + 1.0f) * stopPrevGain;
                        yl = ol + stopXf * (yl - ol);  yr = orr + stopXf * (yr - orr);
                        stopXf = std::min (1.0f, stopXf + (float) (1.0 / (0.004 * sr)));
                    }
                    l[i] = yl;  r[i] = yr;
                }
            }
        }

        const double beat0 = beat;
        auto phaseAt = [beat0, beatInc] (int i, double periodBeats) { return dsp::frac ((beat0 + beatInc * i) / periodBeats); };

        // ---- the 24 effects, in this order ----
        runModule (modGate, l, r, n, [&] (float a, float t, float y)
        {
            const float open = 1.0f - 0.9f * a, depth = std::min (1.0f, a * 5.0f), gk = std::min (1.0f, kFast * std::pow (8.0f, 1.0f - 2.0f * y));
            for (int i = 0; i < n; ++i)
            {
                const float ph = phaseArr[i];
                const float target = ph < open ? 1.0f - depth * t * (ph / open) : 1.0f - depth;
                gateG += (target - gateG) * gk;
                l[i] *= gateG;  r[i] *= gateG;
            }
        });
        runModule (modFade, l, r, n, [&] (float a, float t, float y)
        {
            const bool plain = std::abs (y - 0.5f) < 1.0e-4f;
            const float ex = std::pow (4.0f, 2.0f * y - 1.0f);
            for (int i = 0; i < n; ++i)
            {
                const float u0 = cycleArr[i], u = plain ? u0 : std::pow (u0, ex), target = 1.0f - a * (t < 0.5f ? u : 1.0f - u);
                fadeG += (target - fadeG) * kFast;
                l[i] *= fadeG;  r[i] *= fadeG;
            }
        });
        runModule (modLoPass, l, r, n, [&] (float a, float t, float y)
        {
            const double f = 20000.0 * std::pow (150.0 / 20000.0, (double) a), q = 0.707 + 7.0 * t;
            lpF[0].set (sr, f, q);  lpF[1].set (sr, f, q);
            if (y > 0.001f)                                     // drive: push the sound into the filter
            {
                const float pre = 1.0f + 6.0f * y, post = 1.0f / std::sqrt (pre);
                for (int i = 0; i < n; ++i) { l[i] = std::tanh (l[i] * pre) * post;  r[i] = std::tanh (r[i] * pre) * post; }
            }
            for (int i = 0; i < n; ++i) { lpF[0].run (l[i]);  l[i] = lpF[0].lp;  lpF[1].run (r[i]);  r[i] = lpF[1].lp; }
        });
        runModule (modHiPass, l, r, n, [&] (float a, float t, float y)
        {
            const double f = 20.0 * std::pow (4000.0 / 20.0, (double) a), q = 0.707 + 7.0 * t;
            hpF[0].set (sr, f, q);  hpF[1].set (sr, f, q);
            if (y > 0.001f)                                     // drive: push the sound into the filter
            {
                const float pre = 1.0f + 6.0f * y, post = 1.0f / std::sqrt (pre);
                for (int i = 0; i < n; ++i) { l[i] = std::tanh (l[i] * pre) * post;  r[i] = std::tanh (r[i] * pre) * post; }
            }
            for (int i = 0; i < n; ++i) { hpF[0].run (l[i]);  l[i] = hpF[0].hp;  hpF[1].run (r[i]);  r[i] = hpF[1].hp; }
        });
        runModule (modPhone, l, r, n, [&] (float a, float t, float y)
        {
            const double c = 500.0 * std::pow (2.0, 2.6 * t);
            const double wd = 1.8 * std::pow (2.0, 2.0 * (double) y - 1.0);
            const double lo = 20.0 * std::pow (c / wd / 20.0, (double) a), hi = 20000.0 * std::pow (c * wd / 20000.0, (double) a), q = 0.707 + 0.7 * a;
            const float makeup = 1.0f + 0.8f * a;
            for (size_t ch = 0; ch < 2; ++ch) { phoneLo[ch].set (sr, lo, q);  phoneHi[ch].set (sr, hi, q); }
            for (int i = 0; i < n; ++i)
            {
                phoneLo[0].run (l[i]);  phoneHi[0].run (phoneLo[0].hp);  l[i] = phoneHi[0].lp * makeup;
                phoneLo[1].run (r[i]);  phoneHi[1].run (phoneLo[1].hp);  r[i] = phoneHi[1].lp * makeup;
            }
        });
        runModule (modSaturate, l, r, n, [&] (float a, float t, float y)
        {
            const float d = 1.0f + 9.0f * a, bias = 0.35f * t, off = std::tanh (bias), out = 1.0f / std::sqrt (d);
            satDc[0].set (sr, 12.0);  satDc[1].set (sr, 12.0);
            auto curve = [] (float v) { return std::tanh (v); };
            for (int i = 0; i < n; ++i)
            {
                l[i] = satDc[0].hp ((satSh[0].run (d * l[i] + bias, curve, dsp::lnCosh) - off) * out);
                r[i] = satDc[1].hp ((satSh[1].run (d * r[i] + bias, curve, dsp::lnCosh) - off) * out);
            }
            toneFilter (satTone, l, r, n, y);
        });
        runModule (modDistort, l, r, n, [&] (float a, float t, float y)
        {
            const float g = 1.0f + 30.0f * a * a, out = 1.0f / (1.0f + 2.2f * a);
            auto clip = [] (float v) { return std::clamp (v, -1.0f, 1.0f); };
            auto fold = [] (float v) { return std::sin (v * 0.5f * dsp::pi); };
            for (int i = 0; i < n; ++i)
            {
                const float vl = g * l[i], vr = g * r[i];
                const float cl = distClip[0].run (vl, clip, dsp::clipInt), cr = distClip[1].run (vr, clip, dsp::clipInt);
                const float fl = distFold[0].run (vl, fold, dsp::foldInt), fr = distFold[1].run (vr, fold, dsp::foldInt);
                l[i] = (cl + t * (fl - cl)) * out;  r[i] = (cr + t * (fr - cr)) * out;
            }
            toneFilter (distTone, l, r, n, y);
        });
        runModule (modExcite, l, r, n, [&] (float a, float t, float y)
        {
            const double f = 2000.0 * std::pow (4.0, (double) t);
            for (size_t ch = 0; ch < 2; ++ch) { excPre[ch].set (sr, f, 0.707);  excPost[ch].set (sr, f, 0.707); }
            const float drive = (3.0f + 14.0f * a) * std::pow (3.0f, 2.0f * y - 1.0f), level = 0.55f * a;
            for (int i = 0; i < n; ++i)
            {
                excPre[0].run (l[i]);  excPost[0].run (std::tanh (std::max (0.0f, excPre[0].hp) * drive));  l[i] += excPost[0].hp * level;
                excPre[1].run (r[i]);  excPost[1].run (std::tanh (std::max (0.0f, excPre[1].hp) * drive));  r[i] += excPost[1].hp * level;
            }
        });
        runModule (modCrush, l, r, n, [&] (float a, float t, float y)
        {
            const float levels = std::pow (2.0f, 15.0f - 13.0f * a), inv = 1.0f / levels;
            const bool smooth = t > 0.02f;
            const double f = 20000.0 * std::pow (1500.0 / 20000.0, (double) t);
            crushLp[0].set (sr, f, 0.707);  crushLp[1].set (sr, f, 0.707);
            for (int i = 0; i < n; ++i)
            {
                const float dl0 = y > 0.001f ? noise.bi() * y : 0.0f, dr0 = y > 0.001f ? noise.bi() * y : 0.0f;    // dither
                float yl = std::floor (l[i] * levels + 0.5f + dl0) * inv, yr = std::floor (r[i] * levels + 0.5f + dr0) * inv;
                if (smooth) { crushLp[0].run (yl);  yl = crushLp[0].lp;  crushLp[1].run (yr);  yr = crushLp[1].lp; }
                l[i] = yl;  r[i] = yr;
            }
        });
        runModule (modLofi, l, r, n, [&] (float a, float t, float y)
        {
            const float step = std::pow (0.03f, a);
            const bool smooth = t > 0.02f;
            const double f = std::min (20000.0, 0.5 * sr * step * (1.6 - 1.1 * t) + 300.0);
            lofiLp[0].set (sr, f, 0.707);  lofiLp[1].set (sr, f, 0.707);
            for (int i = 0; i < n; ++i)
            {
                lofiPhase += y > 0.001f ? step * (1.0f + 0.8f * y * noise.bi()) : step;
                if (lofiPhase >= 1.0f) { lofiPhase -= 1.0f;  lofiHold[0] = l[i];  lofiHold[1] = r[i]; }
                float yl = lofiHold[0], yr = lofiHold[1];
                if (smooth) { lofiLp[0].run (yl);  yl = lofiLp[0].lp;  lofiLp[1].run (yr);  yr = lofiLp[1].lp; }
                l[i] = yl;  r[i] = yr;
            }
        });
        runModule (modVinyl, l, r, n, [&] (float a, float t, float y)
        {
            const double lo = 20.0 * std::pow (6.0, (double) a), hi = 20000.0 * std::pow (0.3, (double) a);
            for (size_t ch = 0; ch < 2; ++ch) { vinylHp[ch].set (sr, lo, 0.707);  vinylLp[ch].set (sr, hi, 0.707);  vinylBp[ch].set (sr, 2600.0 + 900.0 * (double) ch, 2.5);  hissLp[ch].set (sr, 7000.0); }
            rumbleLp.set (sr, 30.0);
            const float chance = t * 30.0f / (float) sr, hiss = 0.004f * t * t;
            for (int i = 0; i < n; ++i)
            {
                float click = 0.0f;
                if (noise.uni() < chance) { const float u = noise.uni();  click = (noise.uni() < 0.5f ? -1.0f : 1.0f) * (0.05f + 0.9f * u * u * u); }
                const float side = noise.uni() * 0.6f + 0.2f;
                vinylBp[0].run (click * side);  vinylBp[1].run (click * (1.0f - side));
                vinylHp[0].run (l[i]);  vinylLp[0].run (vinylHp[0].hp);  l[i] = vinylLp[0].lp + vinylBp[0].bp * 2.5f + hissLp[0].lp (noise.bi()) * hiss;
                vinylHp[1].run (r[i]);  vinylLp[1].run (vinylHp[1].hp);  r[i] = vinylLp[1].lp + vinylBp[1].bp * 2.5f + hissLp[1].lp (noise.bi()) * hiss;
                if (y > 0.001f) { const float rb = rumbleLp.lp (noise.bi()) * 0.6f * y;  l[i] += rb;  r[i] += rb; }
            }
        });
        runModule (modVibrato, l, r, n, [&] (float a, float t, float y)
        {
            static const double periods[6] = { 4.0, 2.0, 1.0, 0.5, 0.25, 0.125 };
            const double period = periods[std::clamp ((int) (t * 6.0f), 0, 5)];
            const double hz = tempo / 60.0 / period;
            const float depth = (float) std::min (0.011 * sr, (double) a * 0.07 / (6.283185307179586 * hz) * sr);
            for (int i = 0; i < n; ++i)
            {
                const float ph = phaseAt (i, period), sn = std::sin (dsp::twoPi * ph);
                const float tri = ph < 0.25f ? 4.0f * ph : ph < 0.75f ? 2.0f - 4.0f * ph : 4.0f * ph - 4.0f;
                const float d = 2.0f + depth * (1.0f + (y > 0.0f ? sn + y * (tri - sn) : sn));
                vibLine[0].push (l[i]);  vibLine[1].push (r[i]);
                l[i] = vibLine[0].read (d);  r[i] = vibLine[1].read (d);
            }
        });
        runModule (modTremolo, l, r, n, [&] (float a, float t, float y)
        {
            static const double periods[6] = { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
            const double period = periods[std::clamp ((int) (t * 6.0f), 0, 5)];
            for (int i = 0; i < n; ++i)
            {
                const float cs = std::cos (dsp::twoPi * phaseAt (i, period)), smooth = 0.5f * (1.0f - cs);
                const float shape = y > 0.0f ? smooth + y * (0.5f * (1.0f - std::tanh (10.0f * cs)) - smooth) : smooth;
                const float g = 1.0f - a * shape;
                l[i] *= g;  r[i] *= g;
            }
        });
        runModule (modTape, l, r, n, [&] (float a, float t, float y)
        {
            const float drive = 1.0f + 2.5f * a, out = 1.0f / (1.0f + 0.9f * a);
            const double top = 18000.0 * std::pow (4500.0 / 18000.0, (double) a);
            for (size_t ch = 0; ch < 2; ++ch) { tapeLp[ch].set (sr, top, 0.6);  tapeHp[ch].set (sr, 30.0); }
            const float wow = (float) (0.0012 * sr) * t, flutter = (float) (0.00012 * sr) * t;
            const float inc1 = (float) (0.55 / sr), inc2 = (float) (6.3 / sr), hiss = 0.0012f * a * (4.0f * y * y);
            for (int i = 0; i < n; ++i)
            {
                tapePh1 += inc1;  if (tapePh1 >= 1.0f) tapePh1 -= 1.0f;
                tapePh2 += inc2;  if (tapePh2 >= 1.0f) tapePh2 -= 1.0f;
                const float d = 2.0f + wow * (1.0f + std::sin (dsp::twoPi * tapePh1)) + flutter * (1.0f + std::sin (dsp::twoPi * tapePh2));
                tapeLine[0].push (l[i]);  tapeLine[1].push (r[i]);
                tapeLp[0].run (std::tanh (tapeLine[0].read (d) * drive) * out);  l[i] = tapeHp[0].hp (tapeLp[0].lp) + noise.bi() * hiss;
                tapeLp[1].run (std::tanh (tapeLine[1].read (d + 3.0f) * drive) * out);  r[i] = tapeHp[1].hp (tapeLp[1].lp) + noise.bi() * hiss;
            }
        });
        runModule (modChorus, l, r, n, [&] (float a, float t, float y)
        {
            const float inc = (float) (0.15 * std::pow (30.0, (double) t) / sr), depth = (float) (0.0035 * sr) * (2.0f * y), level = 0.7f * a;
            const float base1 = (float) (0.014 * sr), base2 = (float) (0.021 * sr);
            for (int i = 0; i < n; ++i)
            {
                chorusPh += inc;  if (chorusPh >= 1.0f) chorusPh -= 1.0f;
                const float a1 = dsp::twoPi * chorusPh;
                chorusLine[0].push (l[i]);  chorusLine[1].push (r[i]);
                const float wl = chorusLine[0].read (base1 + depth * std::sin (a1)) + chorusLine[0].read (base2 + depth * std::sin (a1 * 1.31f + 2.0f));
                const float wr = chorusLine[1].read (base1 + depth * std::cos (a1)) + chorusLine[1].read (base2 + depth * std::cos (a1 * 1.31f + 2.0f));
                l[i] += 0.5f * wl * level;  r[i] += 0.5f * wr * level;
            }
        });
        runModule (modFlanger, l, r, n, [&] (float a, float t, float y)
        {
            static const double sweeps[5] = { 16.0, 8.0, 4.0, 2.0, 1.0 };
            const double sweep = sweeps[std::clamp ((int) (y * 5.0f), 0, 4)];
            const float fb = 0.9f * t, lo = (float) (0.0004 * sr), span = (float) (0.0066 * sr);
            for (int i = 0; i < n; ++i)
            {
                const float ph = phaseAt (i, sweep);
                const float dL = lo + span * (0.5f - 0.5f * std::cos (dsp::twoPi * ph)), dR = lo + span * (0.5f - 0.5f * std::cos (dsp::twoPi * (ph + 0.25f)));
                flangerLine[0].push (l[i] + flangerFb[0] * fb);  flangerLine[1].push (r[i] + flangerFb[1] * fb);
                flangerFb[0] = std::tanh (flangerLine[0].read (dL + 1.0f));  flangerFb[1] = std::tanh (flangerLine[1].read (dR + 1.0f));
                l[i] += flangerFb[0] * a;  r[i] += flangerFb[1] * a;
            }
        });
        runModule (modPhaser, l, r, n, [&] (float a, float t, float y)
        {
            const float inc = (float) (0.05 * std::pow (100.0, (double) t) / sr);
            for (int i = 0; i < n; ++i)
            {
                phaserPh += inc;  if (phaserPh >= 1.0f) phaserPh -= 1.0f;
                for (int ch = 0; ch < 2; ++ch)
                {
                    const float sweep = 0.5f - 0.5f * std::cos (dsp::twoPi * (phaserPh + 0.2f * ch));
                    const float f = 250.0f * std::pow (14.0f, sweep);
                    const float tn = std::tan (dsp::pi * std::min (f, 0.45f * (float) sr) / (float) sr), c = (tn - 1.0f) / (tn + 1.0f);
                    float& x = ch == 0 ? l[i] : r[i];
                    float v = x + phaserFb[ch] * std::min (0.95f, 1.1f * y);
                    for (int s = 0; s < 6; ++s) { const float ap = c * v + phaserZ[(size_t) ch][(size_t) s];  phaserZ[(size_t) ch][(size_t) s] = v - c * ap;  v = ap; }
                    phaserFb[ch] = v;
                    x += v * a;
                }
            }
        });
        runModule (modDeEss, l, r, n, [&] (float a, float t, float y)
        {
            const double f = 4000.0 * std::pow (2.5, (double) t);
            essF[0].set (sr, f, 0.707);  essF[1].set (sr, f, 0.707);
            essSplit[0].set (sr, 0.5 * f);  essSplit[1].set (sr, 0.5 * f);
            const float thr = 0.004f + 0.12f * (1.0f - a) * (1.0f - a), amount = std::min (1.0f, 0.2f + 1.5f * a);
            const float att = (float) (1.0 - std::exp (-1.0 / (0.0005 * sr))), rel = (float) (1.0 - std::exp (-1.0 / (0.04 * std::pow (4.0, 1.0 - 2.0 * (double) y) * sr)));
            for (int i = 0; i < n; ++i)
            {
                essF[0].run (l[i]);  essF[1].run (r[i]);
                const float pk = std::max (std::abs (essF[0].hp), std::abs (essF[1].hp));
                essEnv += (pk - essEnv) * (pk > essEnv ? att : rel);
                const float red = essEnv > thr ? (1.0f - thr / essEnv) * amount : 0.0f;
                l[i] -= essSplit[0].hp (l[i]) * red;  r[i] -= essSplit[1].hp (r[i]) * red;
            }
        });
        runModule (modDelay, l, r, n, [&] (float a, float t, float y)
        {
            static const double times[6] = { 0.125, 0.25, 1.0 / 3.0, 0.5, 0.75, 1.0 };
            const float delayWant = (float) std::min (2.0 * sr, times[std::clamp ((int) (t * 6.0f), 0, 5)] * spb);
            if (delayNow <= 0.0f) delayNow = delayWant;
            const float fb = std::min (0.95f, (0.2f + 0.55f * a) * (2.0f * y)), level = 0.6f * a, slew = (float) (1.0 - std::exp (-1.0 / (0.05 * sr)));
            delayLp[0].set (sr, 5000.0);  delayLp[1].set (sr, 5000.0);
            for (int i = 0; i < n; ++i)
            {
                delayNow += (delayWant - delayNow) * slew;
                const float el = delayLine[0].read (delayNow), er = delayLine[1].read (delayNow);
                delayLine[0].push (0.5f * (l[i] + r[i]) + delayLp[0].lp (er) * fb);
                delayLine[1].push (delayLp[1].lp (el));
                l[i] += el * level;  r[i] += er * level;
            }
        });
        runModule (modReverb, l, r, n, [&] (float a, float t, float y)
        {
            const float feedback = 0.72f + 0.26f * t, damp = 0.7f * y, level = 0.035f * a * (1.6f - 0.5f * t), dry = 1.0f - 0.25f * a;
            revHp[0].set (sr, 160.0);  revHp[1].set (sr, 160.0);
            for (int i = 0; i < n; ++i)
            {
                const float in[2] = { revHp[0].hp (l[i]), revHp[1].hp (r[i]) };
                float out[2] = { 0.0f, 0.0f };
                for (int ch = 0; ch < 2; ++ch)
                {
                    const float x = 0.5f * (in[0] + in[1]) + 0.5f * in[ch];
                    for (int k = 0; k < 8; ++k)
                    {
                        auto& buf = comb[ch][k];  int& pos = combPos[ch][k];
                        const float cy = buf[(size_t) pos];
                        combLp[ch][k] = cy * (1.0f - damp) + combLp[ch][k] * damp;
                        buf[(size_t) pos] = x + combLp[ch][k] * feedback;
                        if (++pos >= (int) buf.size()) pos = 0;
                        out[ch] += cy;
                    }
                    for (int k = 0; k < 4; ++k)
                    {
                        auto& buf = allp[ch][k];  int& pos = allpPos[ch][k];
                        const float b = buf[(size_t) pos], ay = b - out[ch];
                        buf[(size_t) pos] = out[ch] + b * 0.5f;
                        if (++pos >= (int) buf.size()) pos = 0;
                        out[ch] = ay;
                    }
                }
                l[i] = l[i] * dry + out[0] * level;  r[i] = r[i] * dry + out[1] * level;
            }
        });
        runModule (modDuck, l, r, n, [&] (float a, float t, float y)
        {
            static const double periods[4] = { 2.0, 1.0, 0.5, 0.25 };
            const double period = periods[std::clamp ((int) (t * 4.0f), 0, 3)];
            const bool plain = std::abs (y - 0.5f) < 1.0e-4f;
            const float ex = 2.5f * std::pow (3.0f, 2.0f * y - 1.0f);
            for (int i = 0; i < n; ++i)
            {
                const float x = 1.0f - phaseAt (i, period), target = 1.0f - a * (plain ? x * x * std::sqrt (x) : std::pow (x, ex));
                duckG += (target - duckG) * kFast;
                l[i] *= duckG;  r[i] *= duckG;
            }
        });
        runModule (modSpread, l, r, n, [&] (float a, float t, float y)
        {
            const double f = 80.0 * std::pow (5.0, (double) t);
            for (auto& h : spreadHp) h.set (sr, f, 0.707);
            const float d = (float) (0.022 * (double) y * sr);
            for (int i = 0; i < n; ++i)
            {
                const float m = 0.5f * (l[i] + r[i]), s = 0.5f * (l[i] - r[i]);
                spreadLine.push (m);
                spreadHp[0].run (s);  spreadHp[1].run (spreadLine.read (d));  spreadHp[2].run (spreadHp[1].hp);
                const float s2 = s + a * (1.5f * spreadHp[0].hp + 0.6f * spreadHp[2].hp);
                l[i] = m + s2;  r[i] = m - s2;
            }
        });
        runModule (modComp, l, r, n, [&] (float a, float t, float y)
        {
            const float slope = 0.5f + 0.5f * y, thrDb = -6.0f - 30.0f * a, makeup = dsp::dbToGain (-thrDb * slope * 0.55f);
            const float att = (float) (1.0 - std::exp (-1.0 / (0.003 * sr))), rel = (float) (1.0 - std::exp (-1.0 / ((0.04 + 0.36 * t) * sr)));
            for (int i = 0; i < n; ++i)
            {
                const float pk = std::max (std::abs (l[i]), std::abs (r[i]));
                compEnv += (pk - compEnv) * (pk > compEnv ? att : rel);
                const float envDb = 20.0f * std::log10 (std::max (compEnv, 1.0e-6f));
                const float g = envDb > thrDb ? dsp::dbToGain (-(envDb - thrDb) * slope) * makeup : makeup;
                l[i] *= g;  r[i] *= g;
            }
        });
        runModule (modLimiter, l, r, n, [&] (float a, float t, float y)
        {
            const float pre = dsp::dbToGain (18.0f * a), ceiling = y >= 1.0f ? 0.966f : 0.966f * dsp::dbToGain (-12.0f * (1.0f - y));
            const float rel = (float) (1.0 - std::exp (-1.0 / ((0.02 + 0.28 * t) * sr)));
            for (int i = 0; i < n; ++i)
            {
                const float xl = l[i] * pre, xr = r[i] * pre, pk = std::max (std::abs (xl), std::abs (xr));
                limG += (1.0f - limG) * rel;
                if (pk * limG > ceiling) limG = ceiling / pk;
                l[i] = xl * limG;  r[i] = xr * limG;
            }
        });

        // ---- out: against the untouched sound, then the volume ----
        float pk = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            engGain = std::clamp (engGain + (want ? engStep : -engStep), 0.0f, 1.0f);
            const float w = engGain * mixS;
            l[i] = (dl[i] + w * (l[i] - dl[i])) * volS;  r[i] = (dr[i] + w * (r[i] - dr[i])) * volS;
            pk = std::max (pk, std::max (std::abs (l[i]), std::abs (r[i])));
        }
        levelNow = std::max (pk, levelNow * 0.93f);
        beat += beatInc * n;
    }

    Params p;
    double sr = 48000.0, tempo = 120.0, spb = 24000.0, beat = 0.0;
    bool hostPlaying = false, wasLocked = false;

    // the grabbed pieces: two, so the old one can still fade out while the new one is being grabbed
    std::array<Capture, 2> cap;
    int capLen = 0, curBuf = 0;
    bool capturing = false, needCapture = false, retrigger = false, idle = true;
    double sliceBase = 1.0, cyclePos = 0.0, cycleLen = 48000.0, repStart = 0.0, repLen = 48000.0;
    int repIndex = 0, cycleCount = 0;
    Head cur, prev;
    float xf = 1.0f, xfInc = 0.01f, engGain = 0.0f, engStep = 0.005f;
    int held = 0, keyDiv = -1;
    std::array<bool, 128> heldKeys {};
    dsp::Rng rng, noise;

    std::array<dsp::Line, 2> stopRing;
    float stopLag = 0.0f, stopPrevLag = 0.0f, stopXf = 1.0f, stopGain = 1.0f, stopPrevGain = 1.0f;

    // controls, smoothed
    float depthS = 1.0f, mixS = 1.0f, volS = 1.0f, kFade = 0.01f, kFast = 0.02f, kCtl = 0.03f;
    std::array<float, numModules> amtS {}, toneS {}, wet {}, thirdS {}, wetMixS {}, trimS {};
    std::array<bool, numModules> moduleIdle {};

    // what the effects remember
    float gateG = 1.0f, duckG = 1.0f, fadeG = 1.0f;
    std::array<dsp::Svf, 2> satTone, distTone;
    dsp::OnePole rumbleLp;
    std::array<dsp::Svf, 2> lpF, hpF, phoneLo, phoneHi, excPre, excPost, crushLp, lofiLp, vinylHp, vinylLp, vinylBp, tapeLp, essF;
    std::array<dsp::Svf, 3> spreadHp;
    std::array<dsp::Shaper, 2> satSh, distClip, distFold;
    std::array<dsp::OnePole, 2> satDc, hissLp, tapeHp, delayLp, revHp, essSplit;
    float lofiPhase = 1.0f, lofiHold[2] = { 0.0f, 0.0f };
    std::array<dsp::Line, 2> vibLine, tapeLine, chorusLine, flangerLine, delayLine;
    dsp::Line spreadLine;
    float tapePh1 = 0.0f, tapePh2 = 0.0f, chorusPh = 0.0f, phaserPh = 0.0f, flangerFb[2] = { 0.0f, 0.0f }, phaserFb[2] = { 0.0f, 0.0f };
    std::array<std::array<float, 6>, 2> phaserZ {};
    float essEnv = 0.0f, delayNow = 0.0f, compEnv = 0.0f, limG = 1.0f;
    std::vector<float> comb[2][8], allp[2][4];
    int combPos[2][8] = {}, allpPos[2][4] = {};
    float combLp[2][8] = {};

    // scratch for one chunk
    float dl[chunkSize] = {}, dr[chunkSize] = {}, sl[chunkSize] = {}, sr2[chunkSize] = {}, phaseArr[chunkSize] = {}, cycleArr[chunkSize] = {};

    std::array<std::atomic<float>, peakBins> peaks {};
    int peakBin = -1;
    float levelNow = 0.0f;
};

} // namespace skweepy::stut
