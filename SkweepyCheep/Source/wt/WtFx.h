// Kiwibird: the effects rack, after the voices. In order: distortion, chorus, phaser, flanger, EQ, compressor, delay.
// (The reverb comes last, in the processor.) Plain C++, no JUCE, nothing allocated while playing.
// Every effect fades in and out when it is switched (no clicks), and costs nothing while it is off and silent.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include "../dsp/Effects.h"
#include "WtTypes.h"

namespace skweepy::wt
{

struct FxParams
{
    bool distOn = false;  int distType = 0;  float distDrive = 0.3f, distTone = 12000.0f, distMix = 1.0f;
    bool chorusOn = false;  float chorusRate = 0.6f, chorusDepth = 0.5f, chorusDelay = 10.0f, chorusMix = 0.5f;
    bool phaserOn = false;  float phaserRate = 0.3f, phaserDepth = 0.7f, phaserFreq = 800.0f, phaserFb = 0.5f, phaserMix = 0.5f;
    bool flangerOn = false;  float flangerRate = 0.2f, flangerDepth = 0.6f, flangerFb = 0.5f, flangerMix = 0.5f;
    bool eqOn = false;  float eqLow = 0.0f, eqLowF = 120.0f, eqMid = 0.0f, eqMidF = 1000.0f, eqMidQ = 1.0f, eqHigh = 0.0f, eqHighF = 6000.0f;
    bool compOn = false;  float compThresh = -18.0f, compRatio = 4.0f, compAttack = 5.0f, compRelease = 120.0f, compGain = 0.0f;  bool compMultiband = false;
    bool delayOn = false;  int delaySync = 0;  float delayTime = 350.0f, delayFb = 0.35f, delayMix = 0.3f;
};

namespace fx
{
    constexpr float twoPi = 6.283185307f;
    inline float dbToGain (float db)  { return std::pow (10.0f, db * 0.05f); }

    // a stereo delay line with fractional (linear) reads
    struct Line
    {
        std::vector<float> buf;  int w = 0, mask = 0;
        void prepare (int maxSamples)  { int n = 1; while (n < maxSamples + 4) n <<= 1; buf.assign ((size_t) n, 0.0f); mask = n - 1; w = 0; }
        void clear()                   { std::fill (buf.begin(), buf.end(), 0.0f); }
        void push (float x)            { buf[(size_t) w] = x; w = (w + 1) & mask; }
        float read (float d) const     // d samples ago (>= 1)
        {
            const float pos = (float) w - d;  const int i = (int) std::floor (pos);  const float t = pos - (float) i;
            const float a = buf[(size_t) (i & mask)], b = buf[(size_t) ((i + 1) & mask)];
            return a + (b - a) * t;
        }
    };

    // RBJ biquad, transposed direct form II
    struct Biquad
    {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        float process (float x)  { const float y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
        void reset()             { z1 = z2 = 0.0f; }
        void set (double sr, int kind, double f, double q, double gainDb)       // kind: 0 low shelf, 1 peak, 2 high shelf, 3 low-pass, 4 high-pass
        {
            f = std::min (f, 0.45 * sr);
            const double A = std::pow (10.0, gainDb / 40.0), w = 2.0 * 3.141592653589793 * f / sr, cw = std::cos (w), sw = std::sin (w);
            const double alpha = sw / (2.0 * q);
            double B0, B1, B2, A0, A1, A2;
            if (kind == 1)      { B0 = 1 + alpha * A; B1 = -2 * cw; B2 = 1 - alpha * A; A0 = 1 + alpha / A; A1 = -2 * cw; A2 = 1 - alpha / A; }
            else if (kind == 3) { B0 = (1 - cw) / 2; B1 = 1 - cw; B2 = (1 - cw) / 2; A0 = 1 + alpha; A1 = -2 * cw; A2 = 1 - alpha; }
            else if (kind == 4) { B0 = (1 + cw) / 2; B1 = -(1 + cw); B2 = (1 + cw) / 2; A0 = 1 + alpha; A1 = -2 * cw; A2 = 1 - alpha; }
            else
            {
                const double s = 2.0 * std::sqrt (A) * alpha, sign = kind == 0 ? -1.0 : 1.0;
                B0 = A * ((A + 1) + sign * (A - 1) * cw + s);  B1 = -2 * sign * A * ((A - 1) + sign * (A + 1) * cw);  B2 = A * ((A + 1) + sign * (A - 1) * cw - s);
                A0 = (A + 1) - sign * (A - 1) * cw + s;  A1 = 2 * sign * ((A - 1) - sign * (A + 1) * cw);  A2 = (A + 1) - sign * (A - 1) * cw - s;
            }
            b0 = (float) (B0 / A0); b1 = (float) (B1 / A0); b2 = (float) (B2 / A0); a1 = (float) (A1 / A0); a2 = (float) (A2 / A0);
        }
    };

    // fades an effect in and out: 0 = off, 1 = fully on
    struct Fade
    {
        float g = 0.0f, k = 0.001f;
        void prepare (double sr)  { k = (float) (1.0 - std::exp (-1.0 / (0.015 * sr))); }
        float next (bool on)      { g += ((on ? 1.0f : 0.0f) - g) * k; if (! on && g < 1.0e-5f) g = 0.0f; return g; }
        bool idle (bool on) const { return ! on && g <= 0.0f; }
    };
}

class FxRack
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        for (auto* f : { &fDist, &fChorus, &fPhaser, &fFlanger, &fEq, &fComp }) f->prepare (sr);
        for (auto& l : chorusLine) l.prepare ((int) (0.06 * sr));
        for (auto& l : flangerLine) l.prepare ((int) (0.02 * sr));
        delay.prepare (sr);
        reset();
    }

    void reset()
    {
        for (auto& l : chorusLine) l.clear();
        for (auto& l : flangerLine) l.clear();
        for (auto& c : phaseState) c.fill (0.0f);
        phaserFbL = phaserFbR = flangerFbL = flangerFbR = 0.0f;
        for (auto& b : eq) b.reset();
        for (auto& b : bandSplit) b.reset();
        compEnv.fill (0.0f);
        toneL = toneR = holdL = holdR = dcxL = dcxR = dcyL = dcyR = 0.0f;  holdCount = 0;
        chorusPh = flangerPh = phaserPh = 0.0;
        delay.reset();  delayTail = 0;
        for (auto* f : { &fDist, &fChorus, &fPhaser, &fFlanger, &fEq, &fComp }) f->g = 0.0f;
    }

    // once per block, before process()
    void configure (const FxParams& p, double bpm)
    {
        fp = p;
        if (p.eqOn)
        {
            eq[0].set (sr, 0, p.eqLowF, 0.707, p.eqLow);   eq[1].set (sr, 1, p.eqMidF, p.eqMidQ, p.eqMid);   eq[2].set (sr, 2, p.eqHighF, 0.707, p.eqHigh);
            for (int i = 0; i < 3; ++i) eq[i + 3] = withState (eq[i], eq[i + 3]);
        }
        toneK = (float) (1.0 - std::exp (-2.0 * 3.141592653589793 * std::min ((double) p.distTone, 0.45 * sr) / sr));
        compA = (float) std::exp (-1.0 / (0.001 * std::max (0.1f, p.compAttack) * sr));
        compR = (float) std::exp (-1.0 / (0.001 * std::max (5.0f, p.compRelease) * sr));
        if (p.compMultiband && ! bandsSet)
        {
            for (int c = 0; c < 2; ++c)
            {
                bandSplit[c * 4 + 0].set (sr, 3, 200.0, 0.707, 0.0);  bandSplit[c * 4 + 1].set (sr, 3, 200.0, 0.707, 0.0);     // two low-passes: Linkwitz-Riley at 200 Hz
                bandSplit[c * 4 + 2].set (sr, 3, 2500.0, 0.707, 0.0); bandSplit[c * 4 + 3].set (sr, 3, 2500.0, 0.707, 0.0);    // and at 2.5 kHz
            }
            bandsSet = true;
        }
        const double beats = delaySyncBeats (p.delaySync);
        delayMs = beats > 0.0 ? (float) std::min (1500.0, beats * 60000.0 / std::max (20.0, bpm)) : p.delayTime;
    }

    void process (float* left, float* right, int n)
    {
        const FxParams& p = fp;
        const bool anyOn = p.distOn || p.chorusOn || p.phaserOn || p.flangerOn || p.eqOn || p.compOn || p.delayOn;
        if (p.delayOn) delayTail = (int) (8.0 * sr);                                   // echoes ring on for a while after the delay is switched off
        else delayTail = std::max (0, delayTail - n);
        if (! anyOn && delayTail == 0 && fDist.g <= 0.0f && fChorus.g <= 0.0f && fPhaser.g <= 0.0f && fFlanger.g <= 0.0f && fEq.g <= 0.0f && fComp.g <= 0.0f)
            return;
        for (int i = 0; i < n; ++i)
        {
            float l = left[i], r = right[i];
            if (! fDist.idle (p.distOn))       { const float g = fDist.next (p.distOn);  float a = l, b = r;  distort (a, b);  l += (a - l) * g * p.distMix;  r += (b - r) * g * p.distMix; }
            if (! fChorus.idle (p.chorusOn))   chorus (l, r, fChorus.next (p.chorusOn));
            if (! fPhaser.idle (p.phaserOn))   phaser (l, r, fPhaser.next (p.phaserOn));
            if (! fFlanger.idle (p.flangerOn)) flanger (l, r, fFlanger.next (p.flangerOn));
            if (! fEq.idle (p.eqOn))           { const float g = fEq.next (p.eqOn);  float a = l, b = r;  for (int k = 0; k < 3; ++k) { a = eq[k].process (a); b = eq[k + 3].process (b); }  l += (a - l) * g;  r += (b - r) * g; }
            if (! fComp.idle (p.compOn))       { const float g = fComp.next (p.compOn);  float a = l, b = r;  compress (a, b);  l += (a - l) * g;  r += (b - r) * g; }
            if (delayTail > 0) delay.process (l, r, p.delayOn, delayMs, p.delayFb, p.delayMix);
            left[i] = l;  right[i] = r;
        }
    }

private:
    static fx::Biquad withState (const fx::Biquad& coef, const fx::Biquad& st)  { fx::Biquad b = coef; b.z1 = st.z1; b.z2 = st.z2; return b; }

    void distort (float& l, float& r)
    {
        const FxParams& p = fp;
        const float drive = p.distDrive;
        auto shape = [&] (float x, float& hold) -> float
        {
            switch (p.distType)
            {
                case 0: { const float k = 1.0f + 24.0f * drive * drive;  const float b = 0.15f * drive;  return (std::tanh (k * (x + b)) - std::tanh (k * b)) / std::tanh (k); }           // tube: warm, a little asymmetric
                case 1: { const float k = 1.0f + 30.0f * drive * drive;  const float y = k * x;  return (y / (1.0f + std::abs (y))) * (1.0f + 1.0f / k) ; }
                case 2: { const float k = 1.0f + 40.0f * drive * drive;  return std::max (-0.8f, std::min (0.8f, k * x)); }                     // hard clip
                case 3: { const float k = 1.0f + 30.0f * drive * drive;  const float y = k * x;  return y >= 0.0f ? 1.0f - std::exp (-y) : -0.3f * (1.0f - std::exp (0.3f * y / 0.3f)); }   // diode: one side clips early
                case 4: { float y = x * (1.0f + 12.0f * drive);  for (int it = 0; it < 6 && std::abs (y) > 1.0f; ++it) y = y > 0.0f ? 2.0f - y : -2.0f - y;  return 0.85f * y; }   // wavefold
                case 5: { const float bits = 16.0f - 13.0f * drive;  const float q = std::exp2 (bits - 1.0f);  return std::round (x * q) / q; }     // bit crush
                default:
                {
                    (void) hold;  return x;                                                                                                 // downsample: below
                }
            }
        };
        if (p.distType == 6)
        {
            const int factor = 1 + (int) (drive * drive * 40.0f);
            if (++holdCount >= factor) { holdCount = 0;  holdL = l;  holdR = r; }
            l = holdL;  r = holdR;
        }
        else
        {
            const float makeup = p.distType <= 4 ? 1.0f / (1.0f + 1.6f * drive) : 1.0f;      // louder with drive, but not by 12 dB
            l = shape (l, holdL) * makeup;  r = shape (r, holdR) * makeup;
        }
        if (p.distType == 0 || p.distType == 3)                                                       // the asymmetric shapes make DC: block it
        {
            const float yl = l - dcxL + 0.9995f * dcyL;  dcxL = l;  dcyL = yl;  l = yl;
            const float yr = r - dcxR + 0.9995f * dcyR;  dcxR = r;  dcyR = yr;  r = yr;
        }
        toneL += (l - toneL) * toneK;  toneR += (r - toneR) * toneK;
        l = toneL;  r = toneR;
    }

    void chorus (float& l, float& r, float g)
    {
        const FxParams& p = fp;
        chorusLine[0].push (l);  chorusLine[1].push (r);
        chorusPh += p.chorusRate / sr;  if (chorusPh >= 1.0) chorusPh -= 1.0;
        const float base = 0.001f * p.chorusDelay * (float) sr, depth = 0.001f * 6.0f * p.chorusDepth * (float) sr;
        float wl = 0.0f, wr = 0.0f;
        for (int v = 0; v < 3; ++v)                                                                     // three voices a third of a cycle apart
        {
            const float ph = (float) chorusPh + (float) v / 3.0f;
            const float ml = std::sin (fx::twoPi * ph), mr = std::sin (fx::twoPi * (ph + 0.25f));
            wl += chorusLine[0].read (std::max (1.0f, base + depth * 0.5f * (1.0f + ml)));
            wr += chorusLine[1].read (std::max (1.0f, base + depth * 0.5f * (1.0f + mr)));
        }
        const float m = g * p.chorusMix;
        l = l * (1.0f - 0.35f * m) + (wl / 3.0f) * m;  r = r * (1.0f - 0.35f * m) + (wr / 3.0f) * m;
    }

    void phaser (float& l, float& r, float g)
    {
        const FxParams& p = fp;
        phaserPh += p.phaserRate / sr;  if (phaserPh >= 1.0) phaserPh -= 1.0;
        auto run = [&] (float x, float lfo, std::array<float, 6>& st, float& fb)
        {
            const float f = std::min (0.45f * (float) sr, p.phaserFreq * std::exp2 (2.0f * p.phaserDepth * lfo));
            const float t = std::tan (3.14159265f * f / (float) sr), a = (t - 1.0f) / (t + 1.0f);
            float y = x + fb * 0.85f * p.phaserFb;
            for (auto& s : st) { const float o = a * y + s;  s = y - a * o;  y = o; }                 // first-order all-passes
            fb = y;
            return y;
        };
        const float lfoL = std::sin (fx::twoPi * (float) phaserPh), lfoR = std::sin (fx::twoPi * ((float) phaserPh + 0.25f));
        const float wl = run (l, lfoL, phaseState[0], phaserFbL), wr = run (r, lfoR, phaseState[1], phaserFbR);
        const float m = 0.5f * g * p.phaserMix;
        l = l * (1.0f - m) + wl * m;  r = r * (1.0f - m) + wr * m;
    }

    void flanger (float& l, float& r, float g)
    {
        const FxParams& p = fp;
        flangerPh += p.flangerRate / sr;  if (flangerPh >= 1.0) flangerPh -= 1.0;
        const float lo = 0.0004f * (float) sr, span = 0.007f * p.flangerDepth * (float) sr;
        const float dl = lo + span * 0.5f * (1.0f + std::sin (fx::twoPi * (float) flangerPh));
        const float dr = lo + span * 0.5f * (1.0f + std::sin (fx::twoPi * ((float) flangerPh + 0.5f)));
        const float wl = flangerLine[0].read (std::max (1.0f, dl)), wr = flangerLine[1].read (std::max (1.0f, dr));
        flangerLine[0].push (l + wl * p.flangerFb);  flangerLine[1].push (r + wr * p.flangerFb);
        const float m = 0.5f * g * p.flangerMix;
        l = l * (1.0f - m) + wl * m;  r = r * (1.0f - m) + wr * m;
    }

    void compress (float& l, float& r)
    {
        const FxParams& p = fp;
        const float makeup = fx::dbToGain (p.compGain);
        auto gainFor = [&] (float level, float& env)
        {
            env = level > env ? compA * env + (1.0f - compA) * level : compR * env + (1.0f - compR) * level;
            const float db = 20.0f * std::log10 (env + 1.0e-9f), over = db - p.compThresh;
            const float knee = 6.0f;
            float red = 0.0f;
            if (over > knee * 0.5f) red = over * (1.0f - 1.0f / p.compRatio);
            else if (over > -knee * 0.5f) { const float x = over + knee * 0.5f;  red = (1.0f - 1.0f / p.compRatio) * x * x / (2.0f * knee); }
            return fx::dbToGain (-red);
        };
        if (! p.compMultiband)
        {
            const float g = gainFor (std::max (std::abs (l), std::abs (r)), compEnv[0]) * makeup;
            l *= g;  r *= g;
            return;
        }
        // three bands (below 200 Hz, 200 Hz-2.5 kHz, above), each squeezed on its own: dense and forward, OTT-style
        float in[2] = { l, r }, lo[2], mid[2], hi[2];
        for (int c = 0; c < 2; ++c)
        {
            lo[c] = bandSplit[c * 4 + 1].process (bandSplit[c * 4 + 0].process (in[c]));
            const float rest = in[c] - lo[c];
            const float lm = bandSplit[c * 4 + 3].process (bandSplit[c * 4 + 2].process (rest));
            mid[c] = lm;  hi[c] = rest - lm;
        }
        const float gl = gainFor (std::max (std::abs (lo[0]), std::abs (lo[1])), compEnv[1]);
        const float gm = gainFor (std::max (std::abs (mid[0]), std::abs (mid[1])), compEnv[2]);
        const float gh = gainFor (std::max (std::abs (hi[0]), std::abs (hi[1])), compEnv[3]);
        l = (lo[0] * gl + mid[0] * gm + hi[0] * gh) * makeup;
        r = (lo[1] * gl + mid[1] * gm + hi[1] * gh) * makeup;
    }

    double sr = 44100.0;
    FxParams fp;
    fx::Fade fDist, fChorus, fPhaser, fFlanger, fEq, fComp;
    // distortion
    float toneK = 1.0f, toneL = 0.0f, toneR = 0.0f, holdL = 0.0f, holdR = 0.0f, dcxL = 0.0f, dcxR = 0.0f, dcyL = 0.0f, dcyR = 0.0f;
    int holdCount = 0;
    // modulation effects
    fx::Line chorusLine[2], flangerLine[2];
    std::array<std::array<float, 6>, 2> phaseState {};
    float phaserFbL = 0.0f, phaserFbR = 0.0f, flangerFbL = 0.0f, flangerFbR = 0.0f;
    double chorusPh = 0.0, flangerPh = 0.0, phaserPh = 0.0;
    // EQ (left 0-2, right 3-5) and compressor
    fx::Biquad eq[6];
    fx::Biquad bandSplit[8];
    bool bandsSet = false;
    std::array<float, 4> compEnv {};
    float compA = 0.99f, compR = 0.999f;
    // delay
    PingPongDelay delay;
    float delayMs = 350.0f;
    int delayTail = 0;
};

} // namespace skweepy::wt
