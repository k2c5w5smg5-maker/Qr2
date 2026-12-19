// Magpipes: the three stereo effects after the voices (X, Y, Z). Ten kinds, each with up to five controls, a mode and a mix.
// The reverb and the delay also have a send: how much of the sound goes in. Their mix is the return (dry + wet x mix).
// Plain C++, nothing allocated while playing.
#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

#include "StarDsp.h"
#include "StarParams.h"

namespace skweepy::star
{

class FxUnit
{
public:
    static bool& sendIgnoredForTests() { static bool v = false; return v; }   // the check tool: play as if Send did not exist
    void prepare (double sampleRate)
    {
        rate = (float) sampleRate;
        lineSize = 1;  while (lineSize < (int) (sampleRate * 2.1)) lineSize <<= 1;          // two seconds: the longest echo
        for (auto& l : line) l.assign ((size_t) lineSize, 0.0f);
        static const int combMs[8] = { 2531, 2693, 2897, 3079, 3229, 3391, 3539, 3671 };     // in 1/100 ms: a small room, stretched by Size
        static const int apMs[4] = { 1261, 1002, 773, 510 };
        for (int c = 0; c < 2; ++c)
        {
            for (int i = 0; i < 8; ++i)
            {
                combSize[c][i] = (int) ((combMs[i] + c * 52) * 1.6 * sampleRate / 100000.0) + 8;               // what the Room uses
                comb[c][i].assign ((size_t) ((float) combSize[c][i] * maxCombScale) + 8, 0.0f);              // room for the longest character
            }
            for (int i = 0; i < 4; ++i) ap[c][i].assign ((size_t) ((apMs[i] + c * 52) * sampleRate / 100000.0) + 8, 0.0f);
        }
        for (int i = 0; i < 4; ++i) diff[i].assign ((size_t) (maxDiffMs * 0.001 * sampleRate) + 8, 0.0f);
        reset();
    }
    void reset()
    {
        for (auto& l : line) std::fill (l.begin(), l.end(), 0.0f);
        for (auto& cc : comb) for (auto& v : cc) std::fill (v.begin(), v.end(), 0.0f);
        for (auto& cc : ap) for (auto& v : cc) std::fill (v.begin(), v.end(), 0.0f);
        for (auto& v : combPos) for (auto& x : v) x = 0;
        for (auto& v : apPos) for (auto& x : v) x = 0;
        for (auto& v : combLp) for (auto& x : v) x = 0.0f;
        for (auto& v : st) for (auto& x : v) x = 0.0f;
        for (auto& v : apz) for (auto& x : v) x = 0.0f;
        for (auto& v : diff) std::fill (v.begin(), v.end(), 0.0f);
        for (auto& x : diffPos) x = 0;
        w = 0;  lfo = 0.0f;  fbL = fbR = 0.0f;  lastType = fxOff;  delaySm = delaySmR = 0.0f;
        ringPhase[0] = 0.0f;  ringPhase[1] = 0.25f;  ringInc[0] = ringInc[1] = -1.0f;
    }

    // once per block
    void configure (const FxParams& p, double bpm)
    {
        if (p.type != lastType) { if (lastType != fxOff) clearState(); lastType = p.type; }
        type = p.type;  p1 = dsp::clamp01 (p.p1);  p2 = dsp::clamp01 (p.p2);  p3 = dsp::clamp01 (p.p3);  mix = dsp::clamp01 (p.mix);
        p4 = dsp::clamp01 (p.p4);  p5 = dsp::clamp01 (p.p5);  mode = p.mode > 0 && p.mode < fxModeCount (type) ? p.mode : 0;
        send = dsp::clamp01 (p.send);
        const float beat = (float) (60.0 / (bpm > 1.0 ? bpm : 120.0));
        switch (type)
        {
            case fxDimension: k1 = 0.004f + 0.012f * p1;  k2 = 0.0004f + 0.0026f * p2;  k3 = coef (1500.0f * std::pow (10.0f, p3)); lfoInc = 0.45f / rate; break;
            case fxEq:
                k1 = std::pow (10.0f, (p1 - 0.5f) * 24.0f / 20.0f);  k2 = std::pow (10.0f, (p2 - 0.5f) * 24.0f / 20.0f);  k3 = std::pow (10.0f, (p3 - 0.5f) * 24.0f / 20.0f);
                c1 = coef (180.0f);  c2 = coef (4500.0f);  g1 = std::tan (dsp::pi * 1100.0f / rate);
                break;
            case fxFlanger:   lfoInc = 0.05f * std::pow (160.0f, p1) / rate;  k2 = p2;  k3 = 0.93f * (2.0f * p3 - 1.0f); break;
            case fxNonlinear: k1 = 1.0f + 24.0f * p1 * p1;  k2 = p2 * 3.0f;  k3 = coef (600.0f * std::pow (30.0f, p3));  c1 = 1.0f / std::sqrt (std::sqrt (k1)); break;
            case fxPhaser:    lfoInc = 0.04f * std::pow (200.0f, p1) / rate;  k2 = p2;  k3 = 0.9f * p3; break;
            case fxChorus:    lfoInc = 0.08f * std::pow (60.0f, p1) / rate;  k2 = 0.0005f + 0.0045f * p2;  k3 = p3; break;
            case fxReverb:
            {
                k1 = 0.72f + 0.265f * p1;  k2 = 0.05f + 0.75f * p2;  k3 = 0.12f * p3;
                // Decay: at 50 % the length Size gives; each 25 % from there doubles it or halves it, with the size kept
                if (std::abs (p4 - 0.5f) > 1.0e-6f) k1 = std::min (0.998f, std::pow (k1, std::exp2 ((0.5f - p4) * 4.0f)));
                const auto& ch = character (mode);
                if (mode != 0) k2 *= ch.damp;
                const float stretch = 0.55f + 0.45f * p1, scale = mode == 0 ? stretch : ch.comb * stretch;
                for (int c = 0; c < 2; ++c)
                    for (int k = 0; k < 8; ++k)
                        combLen[c][k] = std::min ((int) comb[c][k].size(), std::max (8, (int) ((float) combSize[c][k] * scale) - 2));
                for (int i = 0; i < 4; ++i) diffLen[i] = std::min ((int) diff[i].size(), std::max (1, (int) (ch.diffMs[i] * 0.001f * rate)));
                break;
            }
            case fxDelay:
            {
                static const float div[8] = { 0.25f, 1.0f / 3.0f, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f, 4.0f };   // 1/16, 1/8 T, 1/8, 1/8 dotted, 1/4, 1/4 dotted, 1/2, 1 bar
                const float t = (mode & 1) != 0 ? 0.01f * std::pow (200.0f, p4) : div[std::min (7, (int) (p1 * 8.0f))] * beat;   // Free: 10 ms .. 2 s
                k1 = std::min (2.0f, t);  k2 = 0.92f * p2;  k3 = coef (500.0f * std::pow (36.0f, p3));
                k4 = std::min (2.0f, t * (1.0f + 0.5f * p5));                                                    // Spread: the right side's time
                break;
            }
            case fxExpander:  k1 = 2.0f * p1;  k2 = coef (40.0f + 360.0f * p2);  k3 = 0.02f * p3; break;
            case fxRing:
                // Freq: the left carrier from 10 Hz to 4 kHz; Spread: the right one up to half an octave higher; Shape: sine to square
                ringTarget[0] = 10.0f * std::pow (400.0f, p1) / rate;
                ringTarget[1] = ringTarget[0] * std::exp2 (0.5f * p2);
                for (int c = 0; c < 2; ++c) if (ringInc[c] < 0.0f) ringInc[c] = ringTarget[c];       // the first block starts at the target
                k3 = p3;
                break;
            default: break;
        }
    }

    void process (float* l, float* r, int n)
    {
        if (type == fxOff || mix <= 0.0001f) return;
        const int mask = lineSize - 1;
        float* dl = line[0].data();  float* dr = line[1].data();
        for (int i = 0; i < n; ++i)
        {
            const float xl = l[i], xr = r[i];
            float yl = xl, yr = xr;
            const float g = sendIgnoredForTests() ? 1.0f : send;
            const float inL = xl * g, inR = xr * g;                          // what goes into a reverb or a delay (at a send of 1, exactly the sound)
            switch (type)
            {
                case fxDimension:                                                  // two short delays swept against each other, each sent to the other side
                {
                    lfo += lfoInc;  if (lfo >= 1.0f) lfo -= 1.0f;
                    const float m = dsp::sinC (lfo), mono = 0.5f * (xl + xr);
                    dl[w] = mono;
                    const float a = tap (dl, (k1 + k2 * m) * rate, mask), b = tap (dl, (k1 - k2 * m) * rate, mask);
                    st[0][0] += (a - st[0][0]) * k3;  st[0][1] += (b - st[0][1]) * k3;
                    yl = xl + 0.9f * st[0][0] - 0.45f * st[0][1];  yr = xr + 0.9f * st[0][1] - 0.45f * st[0][0];
                    yl *= 0.7f;  yr *= 0.7f;
                    break;
                }
                case fxEq:
                    for (int c = 0; c < 2; ++c)
                    {
                        const float x = c == 0 ? xl : xr;
                        st[c][0] += (x - st[c][0]) * c1;                           // low band
                        st[c][1] += (x - st[c][1]) * c2;                           // everything below the highs
                        const float high = x - st[c][1];
                        // a band-pass at 1.1 kHz for the middle
                        const float kq = 1.2f, a1 = 1.0f / (1.0f + g1 * (g1 + kq)), v3 = x - st[c][3], v1 = a1 * st[c][2] + g1 * a1 * v3, v2 = st[c][3] + g1 * a1 * st[c][2] + g1 * g1 * a1 * v3;
                        st[c][2] = 2.0f * v1 - st[c][2];  st[c][3] = 2.0f * v2 - st[c][3];
                        const float y = x + (k1 - 1.0f) * st[c][0] + (k2 - 1.0f) * v1 * kq + (k3 - 1.0f) * high;
                        (c == 0 ? yl : yr) = y;
                    }
                    break;
                case fxFlanger:
                {
                    lfo += lfoInc;  if (lfo >= 1.0f) lfo -= 1.0f;
                    const float ml = 0.5f + 0.5f * dsp::sinC (lfo), mr = 0.5f + 0.5f * dsp::sinC (lfo + 0.25f);
                    dl[w] = xl + k3 * fbL;  dr[w] = xr + k3 * fbR;
                    fbL = dsp::tanhA (tap (dl, (0.0004f + 0.006f * k2 * ml) * rate, mask));  fbR = dsp::tanhA (tap (dr, (0.0004f + 0.006f * k2 * mr) * rate, mask));
                    yl = 0.7f * (xl + fbL);  yr = 0.7f * (xr + fbR);
                    break;
                }
                case fxNonlinear:
                    for (int c = 0; c < 2; ++c)
                    {
                        const float d = (c == 0 ? xl : xr) * k1;
                        const int z = std::min (2, (int) k2);  const float t = k2 - (float) z;
                        const float a = shape (z, d), b = shape (z + 1, d);
                        st[c][0] += ((a + (b - a) * t) * (0.5f + 0.5f * c1) - st[c][0]) * k3;
                        (c == 0 ? yl : yr) = st[c][0];
                    }
                    break;
                case fxPhaser:
                {
                    lfo += lfoInc;  if (lfo >= 1.0f) lfo -= 1.0f;
                    for (int c = 0; c < 2; ++c)
                    {
                        const float m = 0.5f + 0.5f * dsp::sinC (lfo + 0.2f * (float) c);
                        const float fc = 250.0f * std::exp2 (4.5f * (0.5f + k2 * (m - 0.5f)));
                        const float g = std::tan (dsp::pi * std::min (0.45f * rate, fc) / rate), a = (g - 1.0f) / (g + 1.0f);
                        float x = (c == 0 ? xl : xr) + k3 * (c == 0 ? fbL : fbR);
                        for (int s = 0; s < 6; ++s) { const float y = a * x + apz[c][s];  apz[c][s] = x - a * y;  x = y; }
                        (c == 0 ? fbL : fbR) = dsp::tanhA (x);
                        (c == 0 ? yl : yr) = 0.7f * ((c == 0 ? xl : xr) + x);
                    }
                    break;
                }
                case fxChorus:                                                     // four voices, a quarter turn apart, spread left to right
                {
                    lfo += lfoInc;  if (lfo >= 1.0f) lfo -= 1.0f;
                    dl[w] = xl;  dr[w] = xr;
                    float sl = 0.0f, sr = 0.0f;
                    for (int v = 0; v < 4; ++v)
                    {
                        const float d = (0.012f + 0.004f * (float) v + k2 * dsp::sinC (lfo + 0.25f * (float) v)) * rate;
                        const float pan = 0.5f + (((float) v - 1.5f) / 3.0f) * k3, a = tap (v & 1 ? dr : dl, d, mask);
                        sl += a * (1.0f - pan);  sr += a * pan;
                    }
                    yl = 0.6f * xl + 0.55f * sl;  yr = 0.6f * xr + 0.55f * sr;
                    break;
                }
                case fxReverb:
                {
                    dl[w] = 0.5f * (inL + inR);
                    float in = tap (dl, k3 * rate + 1.0f, mask) * 0.03f;
                    const auto& ch = character (mode);
                    for (int k = 0; k < ch.diffusers; ++k)                         // the other characters smear the sound before it rings
                    {
                        auto& buf = diff[k];  int& pos = diffPos[k];
                        if (pos >= diffLen[k]) pos = 0;
                        const float bo = buf[(size_t) pos], y = bo - ch.diffG * in;
                        buf[(size_t) pos] = in + ch.diffG * y;
                        ++pos;  in = y;
                    }
                    float o[2] = { 0.0f, 0.0f };
                    for (int c = 0; c < 2; ++c)
                    {
                        for (int k = 0; k < 8; ++k)
                        {
                            auto& buf = comb[c][k];  int& pos = combPos[c][k];
                            const int len = combLen[c][k];
                            if (pos >= len) pos = 0;
                            const float y = buf[(size_t) pos];
                            combLp[c][k] = y * (1.0f - k2) + combLp[c][k] * k2;
                            buf[(size_t) pos] = in + combLp[c][k] * k1;
                            ++pos;  o[c] += y;
                        }
                        for (int k = 0; k < 4; ++k)
                        {
                            auto& buf = ap[c][k];  int& pos = apPos[c][k];
                            if (pos >= (int) buf.size()) pos = 0;
                            const float bo = buf[(size_t) pos], y = bo - o[c];
                            buf[(size_t) pos] = o[c] + bo * ch.ap;
                            ++pos;  o[c] = y;
                        }
                    }
                    yl = o[0];  yr = o[1];                                         // wet only: Mix blends it against the dry sound
                    if (mode != 0) { yl *= ch.gain;  yr *= ch.gain; }
                    if (p5 > 0.0f)                                                 // Early: a few first echoes off the walls, before the tail
                    {
                        static const float at[6] = { 0.0071f, 0.0113f, 0.0167f, 0.0229f, 0.0311f, 0.0419f }, g[6] = { 0.9f, 0.8f, 0.68f, 0.57f, 0.47f, 0.38f };
                        const float room = (0.5f + p1) * rate, pre = k3 * rate + 1.0f;
                        float el = 0.0f, er = 0.0f;
                        for (int j = 0; j < 6; ++j) ((j & 1) == 0 ? el : er) += tap (dl, pre + at[j] * room, mask) * g[j];
                        yl += p5 * earlyGain * el;  yr += p5 * earlyGain * er;
                    }
                    break;
                }
                case fxDelay:                                                      // ping-pong: the left echo feeds the right and the right the left
                {
                    delaySm += (k1 * rate - delaySm) * 0.0006f;  delaySmR += (k4 * rate - delaySmR) * 0.0006f;
                    const float a = tap (dl, delaySm, mask), b = tap (dr, delaySmR, mask);
                    st[0][0] += (a - st[0][0]) * k3;  st[1][0] += (b - st[1][0]) * k3;
                    if (mode < 2) { dl[w] = 0.5f * (inL + inR) + k2 * st[1][0];  dr[w] = k2 * st[0][0]; }
                    else          { dl[w] = inL + k2 * st[0][0];  dr[w] = inR + k2 * st[1][0]; }    // Straight: each side echoes itself
                    yl = st[0][0];  yr = st[1][0];
                    break;
                }
                case fxExpander:
                {
                    float mid = 0.5f * (xl + xr), side = 0.5f * (xl - xr);
                    st[0][0] += (side - st[0][0]) * k2;                            // the side signal's lows are taken out: the bass stays in the middle
                    side = (side - st[0][0]) * k1;
                    dl[w] = mid;
                    const float h = k3 > 0.00002f ? tap (dl, k3 * rate, mask) : mid;   // Haas: one side hears the middle a moment later
                    yl = mid + side;  yr = (k3 > 0.00002f ? 0.5f * (mid + h) : mid) - side;
                    break;
                }
                case fxRing:                                                       // each side times its own carrier: the sum and difference tones
                {
                    float y[2] = { xl, xr };
                    for (int c = 0; c < 2; ++c)
                    {
                        ringInc[c] += (ringTarget[c] - ringInc[c]) * 0.002f;      // a turned knob glides, so no clicks
                        ringPhase[c] += ringInc[c];  if (ringPhase[c] >= 1.0f) ringPhase[c] -= 1.0f;
                        const float sn = dsp::sinC (ringPhase[c]);
                        const float carrier = sn + k3 * ((sn >= 0.0f ? 1.0f : -1.0f) - sn) * std::min (1.0f, 8.0f * std::abs (sn));   // towards a square, still smooth at zero
                        y[c] *= carrier;
                    }
                    yl = y[0];  yr = y[1];
                    break;
                }
                default: break;
            }
            w = (w + 1) & mask;
            const bool wetOnly = type == fxReverb || type == fxDelay;   // Send puts the sound in, Mix (the return) adds what comes back
            if (wetOnly) { l[i] = xl + yl * mix * (type == fxReverb ? 1.6f : 1.0f);  r[i] = xr + yr * mix * (type == fxReverb ? 1.6f : 1.0f); }
            else         { l[i] = xl + (yl - xl) * mix;  r[i] = xr + (yr - xr) * mix; }
        }
        for (auto& v : st) for (auto& x : v) if (std::abs (x) < 1.0e-20f) x = 0.0f;
    }

private:
    // the reverb's characters: comb lengths against the Room's, input smearing (all-passes), damping, the output all-passes and a level match
    struct Character { float comb; int diffusers; float diffMs[4]; float diffG, damp, ap, gain; };
    static constexpr float maxCombScale = 1.6f, maxDiffMs = 41.0f, earlyGain = 0.6f;
    static const Character& character (int mode)
    {
        static const Character c[numFxModes] = {
            { 1.0f,  0, { 1.0f, 1.0f, 1.0f, 1.0f },     0.0f, 1.0f, 0.5f,  1.0f },     // Room: a small room, stretched by Size (as it always was)
            { 1.55f, 2, { 4.77f, 3.59f, 1.0f, 1.0f },   0.6f, 0.8f, 0.5f,  1.0f },     // Hall: longer, softer at the start
            { 0.75f, 4, { 1.42f, 1.07f, 3.79f, 2.77f }, 0.7f, 0.5f, 0.6f,  0.8f },     // Plate: short, dense and bright
            { 1.3f,  4, { 14.3f, 21.7f, 30.1f, 39.7f }, 0.7f, 1.0f, 0.65f, 0.88f } };   // Cloud: the attack smeared into a slow swell
        return c[mode < 0 || mode >= numFxModes ? 0 : mode];
    }
    static float shape (int which, float d)
    {
        switch (which)
        {
            case 0:  return dsp::tanhA (d);
            case 1:  return dsp::clampf (d, -1.0f, 1.0f);
            case 2:  return dsp::foldTri (d);
            default: return std::round (dsp::tanhA (d) * 6.0f) / 6.0f;             // crushed into a few steps
        }
    }
    float coef (float hz) const                   { return 1.0f - std::exp (-2.0f * dsp::pi * std::min (0.45f * rate, hz) / rate); }
    float tap (const float* d, float delaySamples, int mask) const
    {
        const float rp = (float) w - std::max (1.0f, delaySamples);
        const float fl = std::floor (rp);  const int i0 = (int) fl;  const float f = rp - fl;
        return d[i0 & mask] + (d[(i0 + 1) & mask] - d[i0 & mask]) * f;
    }
    void clearState()
    {
        for (auto& l : line) std::fill (l.begin(), l.end(), 0.0f);
        for (auto& cc : comb) for (auto& v : cc) std::fill (v.begin(), v.end(), 0.0f);
        for (auto& cc : ap) for (auto& v : cc) std::fill (v.begin(), v.end(), 0.0f);
        for (auto& v : combLp) for (auto& x : v) x = 0.0f;
        for (auto& v : st) for (auto& x : v) x = 0.0f;
        for (auto& v : apz) for (auto& x : v) x = 0.0f;
        for (auto& v : diff) std::fill (v.begin(), v.end(), 0.0f);
        fbL = fbR = 0.0f;  delaySm = delaySmR = 0.0f;
        ringPhase[0] = 0.0f;  ringPhase[1] = 0.25f;  ringInc[0] = ringInc[1] = -1.0f;
    }

    float rate = 44100.0f;
    int type = fxOff, lastType = fxOff, lineSize = 1, w = 0, mode = 0;
    float p1 = 0.5f, p2 = 0.5f, p3 = 0.5f, mix = 0.0f, k1 = 0.0f, k2 = 0.0f, k3 = 0.0f, c1 = 0.0f, c2 = 0.0f, g1 = 0.0f, lfo = 0.0f, lfoInc = 0.0f, fbL = 0.0f, fbR = 0.0f, delaySm = 0.0f;
    float p4 = 0.5f, p5 = 0.0f, k4 = 0.0f, delaySmR = 0.0f;
    float send = 1.0f;                            // Reverb and Delay: how much of the sound goes in (the dry sound stays as it is)
    float ringPhase[2] = { 0.0f, 0.25f }, ringInc[2] = { -1.0f, -1.0f }, ringTarget[2] = {};    // Stereo Ring: the two carriers (cycles, per sample)
    std::vector<float> line[2], comb[2][8], ap[2][4], diff[4];
    int combPos[2][8] = {}, apPos[2][4] = {}, combSize[2][8] = {}, combLen[2][8] = {}, diffPos[4] = {}, diffLen[4] = { 1, 1, 1, 1 };
    float combLp[2][8] = {}, st[2][4] = {}, apz[2][6] = {};
};

// X, Y and Z, in one of three orders
class FxRack
{
public:
    void prepare (double sampleRate)              { for (auto& u : unit) u.prepare (sampleRate); a.assign (4096, 0.0f); b.assign (4096, 0.0f); c.assign (4096, 0.0f); d.assign (4096, 0.0f); }
    void reset()                                  { for (auto& u : unit) u.reset(); }
    void configure (const FxParams* p, int routing, double bpm)   { for (int i = 0; i < numFx; ++i) unit[i].configure (p[i], bpm);  route = routing;  for (int i = 0; i < numFx; ++i) on[i] = p[i].type != fxOff; }
    void process (float* l, float* r, int n)
    {
        while (n > 0)
        {
            const int m = std::min (n, 4096);
            if (route == 0)                                                        // X > Y > Z
                for (auto& u : unit) u.process (l, r, m);
            else
            {
                // branches side by side: each hears the same input, and the ones that are on are averaged
                const int par = route == 1 ? 2 : 3;
                int live = 0;
                for (int i = 0; i < par; ++i) live += on[i] ? 1 : 0;
                if (live > 0)
                {
                    std::copy (l, l + m, c.data());  std::copy (r, r + m, d.data());
                    std::fill (l, l + m, 0.0f);  std::fill (r, r + m, 0.0f);
                    for (int i = 0; i < par; ++i)
                        if (on[i])
                        {
                            std::copy (c.begin(), c.begin() + m, a.begin());  std::copy (d.begin(), d.begin() + m, b.begin());
                            unit[i].process (a.data(), b.data(), m);
                            const float g = 1.0f / (float) live;
                            for (int k = 0; k < m; ++k) { l[k] += a[(size_t) k] * g;  r[k] += b[(size_t) k] * g; }
                        }
                }
                if (route == 1) unit[2].process (l, r, m);
            }
            l += m;  r += m;  n -= m;
        }
    }

private:
    FxUnit unit[numFx];
    bool on[numFx] = {};
    int route = 0;
    std::vector<float> a, b, c, d;
};

} // namespace skweepy::star
