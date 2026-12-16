// Lyrebird: one slot of the rack. It can be any effect or defect in the catalogue (LyreUnits.h); it changes from one to another
// by fading out, clearing and fading back in, so a change never clicks. Every slot owns the same kit of parts (delay lines, a reverb,
// filters, pitch shifters, grains) sized when the plug-in starts, so nothing is allocated while playing.
#pragma once

#include "LyreDsp.h"
#include "LyreUnits.h"

namespace skweepy::lyre
{

struct Transport { double bpm = 120.0, ppq = 0.0;  bool playing = false; };

struct SlotSettings
{
    int type = tEmpty;  bool on = true;  float mix = 1.0f;
    std::array<float, numKnobs> knob {};       // 0..1, as the parameters hold them
};

class Unit
{
public:
    static constexpr int chunk = 32;

    void prepare (double sampleRate, uint32_t seed)
    {
        sr = sampleRate;
        for (auto& l : big) l.prepare ((int) (3.2 * sr));
        for (auto& l : mid) l.prepare ((int) (0.25 * sr));
        for (auto& s : sh) s.prepare ((int) (0.16 * sr));
        for (auto& a : ap) a.prepare ((int) (0.06 * sr));
        fdn.prepare (sr);
        rng.seed (seed * 2654435761u + 12345u);
        fadeStep = 1.0f / (0.012f * (float) sr);
        smooth = (float) (1.0 - std::exp (-(double) chunk / (0.025 * sr)));
        clearKit();
        fresh = true;
    }

    void reset()                                     { clearKit();  curType = wantType;  fade = 0.0f;  startWarm();  fresh = true; }

    // what the editor shows: how hard this slot is working, 0..1
    float activity() const                           { return meter; }
    int runningType() const                          { return curType; }

    void process (float* L, float* R, int n, const SlotSettings& s, const Transport& tr)
    {
        wantType = std::clamp (s.type, 0, numTypes - 1);
        if (fresh) { mixS = s.mix;  fresh = false; }               // the first block after a reset starts where the settings are
        for (int off = 0; off < n; off += chunk)
        {
            const int len = std::min (chunk, n - off);
            float* l = L + off;  float* r = R + off;
            // the fade that hides a change of type
            // (the new type first warms up, unheard, on a sound that fades in, so nothing starts with a jump inside its delays)
            if (wantType != curType && fade <= 0.0f) { curType = wantType;  clearKit();  primeKnobs (s);  startWarm(); }
            const float target = (wantType != curType || ! s.on || curType == tEmpty || warm > 0) ? 0.0f : 1.0f;
            const auto& info = unitInfo (curType);
            for (int i = 0; i < numKnobs; ++i)
            {
                const auto& spec = info.k[i];
                if (spec.kind == Kind::choice) { val[(size_t) i] = knobValue (spec, s.knob[(size_t) i]);  norm[(size_t) i] = s.knob[(size_t) i];  continue; }
                norm[(size_t) i] += (s.knob[(size_t) i] - norm[(size_t) i]) * smooth;
                val[(size_t) i] = knobValue (spec, norm[(size_t) i]);
            }
            mixS += (s.mix - mixS) * smooth;
            const double beatsPerSample = tr.bpm / (60.0 * sr);
            bpm = std::clamp (tr.bpm, 20.0, 400.0);
            ppq = tr.playing ? tr.ppq + off * beatsPerSample : freePpq;
            freePpq = ppq + len * beatsPerSample;

            const bool warming = warm > 0 && s.on && curType != tEmpty;
            if (fade <= 0.0f && target <= 0.0f && ! warming) { meter *= 0.97f;  continue; }      // nothing to do: the sound passes
            std::copy (l, l + len, dryL.begin());  std::copy (r, r + len, dryR.begin());
            if (inRamp < 1.0f)
                for (int i = 0; i < len; ++i) { inRamp = std::min (1.0f, inRamp + rampStep);  l[i] *= inRamp;  r[i] *= inRamp; }
            run (l, r, len);
            if (warming) warm -= len;
            float peak = 0.0f;
            for (int i = 0; i < len; ++i)
            {
                if (target > fade) fade = std::min (target, fade + fadeStep);
                else if (target < fade) fade = std::max (target, fade - fadeStep);
                const float w = fade * mixS;
                float yl = dryL[(size_t) i] + (l[i] - dryL[(size_t) i]) * w, yr = dryR[(size_t) i] + (r[i] - dryR[(size_t) i]) * w;
                if (! std::isfinite (yl) || ! std::isfinite (yr)) { yl = dryL[(size_t) i];  yr = dryR[(size_t) i];  needClear = true; }
                l[i] = std::clamp (yl, -8.0f, 8.0f);  r[i] = std::clamp (yr, -8.0f, 8.0f);
                peak = std::max (peak, std::abs (l[i] - dryL[(size_t) i]) + std::abs (r[i] - dryR[(size_t) i]));
            }
            if (needClear) { clearKit();  needClear = false; }
            meter = std::max (peak * fade, meter * 0.97f);
        }
    }

private:
    // ---- the kit -----------------------------------------------------------------------------------------------------------------
    double sr = 48000.0, bpm = 120.0, ppq = 0.0, freePpq = 0.0;
    int curType = tEmpty, wantType = tEmpty;
    bool fresh = true;
    int warm = 0;
    float inRamp = 1.0f, rampStep = 0.001f;
    void startWarm()                                 { warm = (int) (0.016 * sr);  inRamp = 0.0f;  rampStep = 1.0f / (0.012f * (float) sr); }
    float fade = 0.0f, fadeStep = 0.001f, smooth = 0.1f, mixS = 1.0f, meter = 0.0f;
    bool needClear = false;
    std::array<float, numKnobs> val {}, norm {};
    std::array<float, chunk> dryL {}, dryR {};

    std::array<dsp::Line, 2> big;                    // 3 s each: echoes, the CD's memory, grains, the locked groove
    std::array<dsp::Line, 4> mid;                    // 0.25 s: springs, doublers, the Haas side
    std::array<dsp::Shifter, 6> sh;
    std::array<dsp::Allpass, 12> ap;
    dsp::Fdn fdn;
    std::array<dsp::Svf, 40> svf;
    std::array<dsp::Biquad, 16> bq;
    std::array<dsp::OnePole, 16> op;
    std::array<dsp::Follower, 6> fol;
    std::array<dsp::Lfo, 6> lfo;
    std::array<dsp::Ap1, 48> ap1;
    std::array<dsp::Hilbert, 2> hb;
    dsp::Rng rng;
    std::array<float, 96> st {};                     // whatever small state the running unit needs
    std::array<int, 24> ist {};
    std::array<double, 8> dst {};
    struct Grain { bool on = false;  double pos = 0.0, inc = 1.0;  float age = 0.0f, len = 1.0f, gl = 0.7f, gr = 0.7f; };
    std::array<Grain, 32> grains;

    void clearKit()
    {
        for (auto& l : big) l.clear();
        for (auto& l : mid) l.clear();
        for (auto& s : sh) s.clear();
        for (auto& a : ap) a.clear();
        fdn.clear();
        for (auto& f : svf) f.reset();
        for (auto& b : bq) { b = dsp::Biquad(); }
        for (auto& o : op) o.reset();
        for (auto& f : fol) f.reset();
        for (auto& l : lfo) l = dsp::Lfo();
        for (auto& a : ap1) a.reset();
        for (auto& h : hb) h.reset();
        st.fill (0.0f);  ist.fill (0);  dst.fill (0.0);
        for (auto& g : grains) g.on = false;
    }
    void primeKnobs (const SlotSettings& s)          { for (int i = 0; i < numKnobs; ++i) norm[(size_t) i] = s.knob[(size_t) i]; }

    float k (int i) const                            { return val[(size_t) i]; }
    int c (int i) const                              { return (int) val[(size_t) i]; }
    float noise()                                    { return rng.bi(); }
    bool event (float perSecond)                     { return rng.uni() < perSecond / (float) sr; }
    float lfoHz (int rateKnob, int syncKnob) const
    {
        const int s = c (syncKnob);
        return s > 0 ? (float) (bpm / 60.0 / lfoSyncBeats (s)) : k (rateKnob);
    }
    float delayLen (int msKnob, int syncKnob) const
    {
        const int s = syncKnob >= 0 ? c (syncKnob) : 0;
        const double seconds = s > 0 ? delaySyncBeats (s) * 60.0 / bpm : k (msKnob) * 0.001;
        return (float) std::clamp (seconds * sr, 2.0, 3.0 * sr);
    }
    // a value that glides towards its target once per sample (for delay times)
    static float glide (float& v, float target, float a)   { v += (target - v) * a;  return v; }
    float msToSamples (float ms) const               { return ms * 0.001f * (float) sr; }
    void advance (dsp::Lfo& o, float hz, int n)      { o.phase += (double) hz * n / sr;  if (o.phase >= 1.0) { o.phase -= std::floor (o.phase);  o.held = rng.bi(); } }
    static void tone (float t, float& y, dsp::OnePole& lp, dsp::OnePole& hp)
    {
        // -1 dark .. +1 bright: a low pass coming down from the top or a high pass coming up from the bottom
        if (t < -0.01f) y = lp.lp (y);
        else if (t > 0.01f) y = hp.hp (y);
    }
    void setTone (float t, dsp::OnePole& lp, dsp::OnePole& hp)
    {
        lp.set (sr, 20000.0 * std::pow (0.04, std::max (0.0f, -t)));
        hp.set (sr, 20.0 * std::pow (60.0, std::max (0.0f, t)));
    }

    void run (float* L, float* R, int n)
    {
        switch (curType)
        {
            case tEq:            eq (L, R, n);  break;
            case tLowPass:       filter (L, R, n, 0);  break;
            case tHighPass:      filter (L, R, n, 1);  break;
            case tBandPass:      filter (L, R, n, 2);  break;
            case tNotch:         filter (L, R, n, 3);  break;
            case tComb:          comb (L, R, n);  break;
            case tFormant:       formant (L, R, n);  break;
            case tAutoWah:       wah (L, R, n, true);  break;
            case tWah:           wah (L, R, n, false);  break;
            case tTilt:          tilt (L, R, n);  break;
            case tExciter:       exciter (L, R, n);  break;
            case tBassEnhancer:  bassEnhancer (L, R, n);  break;
            case tCompressor:    compressor (L, R, n);  break;
            case tLimiter:       limiter (L, R, n);  break;
            case tGate:          gate (L, R, n);  break;
            case tExpander:      expander (L, R, n);  break;
            case tTransient:     transient (L, R, n);  break;
            case tDeEsser:       deEsser (L, R, n);  break;
            case tMultiband:     multiband (L, R, n);  break;
            case tPump:          pump (L, R, n);  break;
            case tSaturation:    saturation (L, R, n);  break;
            case tOverdrive:     overdrive (L, R, n);  break;
            case tDistortion:    distortion (L, R, n);  break;
            case tFuzz:          fuzz (L, R, n);  break;
            case tWavefolder:    wavefolder (L, R, n);  break;
            case tBitcrusher:    bitcrusher (L, R, n);  break;
            case tDownsampler:   downsampler (L, R, n);  break;
            case tRingMod:       ringMod (L, R, n);  break;
            case tRectifier:     rectifier (L, R, n);  break;
            case tTape:          tapeSat (L, R, n);  break;
            case tChorus:        chorus (L, R, n);  break;
            case tEnsemble:      ensemble (L, R, n);  break;
            case tFlanger:       flanger (L, R, n);  break;
            case tPhaser:        phaser (L, R, n);  break;
            case tTremolo:       tremolo (L, R, n);  break;
            case tVibrato:       vibrato (L, R, n);  break;
            case tAutoPan:       autoPan (L, R, n);  break;
            case tRotary:        rotary (L, R, n);  break;
            case tFreqShifter:   freqShifter (L, R, n);  break;
            case tStereoDelay:   stereoDelay (L, R, n);  break;
            case tPingPong:      pingPong (L, R, n);  break;
            case tTapeDelay:     tapeDelay (L, R, n);  break;
            case tMultiTap:      multiTap (L, R, n);  break;
            case tReverseDelay:  reverseDelay (L, R, n);  break;
            case tSlapback:      slapback (L, R, n);  break;
            case tDubDelay:      dubDelay (L, R, n);  break;
            case tRoom:          reverb (L, R, n, 0.55f);  break;
            case tHall:          reverb (L, R, n, 0.75f);  break;
            case tPlate:         reverb (L, R, n, 1.0f);  break;
            case tSpring:        spring (L, R, n);  break;
            case tShimmer:       shimmer (L, R, n);  break;
            case tGatedVerb:     gatedVerb (L, R, n);  break;
            case tReverseVerb:   reverseVerb (L, R, n);  break;
            case tPitchShift:    pitchShift (L, R, n);  break;
            case tOctaver:       octaver (L, R, n);  break;
            case tHarmonizer:    harmonizer (L, R, n);  break;
            case tDoubler:       doubler (L, R, n);  break;
            case tWidener:       widener (L, R, n);  break;
            case tMidSide:       midSide (L, R, n);  break;
            case tHaas:          haas (L, R, n);  break;
            case tUtility:       utility (L, R, n);  break;
            case tGranular:      granular (L, R, n);  break;
            case dChewedTape:    chewedTape (L, R, n);  break;
            case dWarpedVinyl:   warpedVinyl (L, R, n);  break;
            case dScratchedRecord: scratched (L, R, n);  break;
            case dWornVhs:       vhs (L, R, n);  break;
            case dAnsweringMachine: answering (L, R, n);  break;
            case dBrownout:      brownout (L, R, n);  break;
            case dSkippingCd:    skippingCd (L, R, n);  break;
            case dDataCorruption: corruption (L, R, n);  break;
            case dBufferUnderrun: underrun (L, R, n);  break;
            case dLowBitrate:    lowBitrate (L, R, n);  break;
            case dBadStream:     badStream (L, R, n);  break;
            case dBluetooth:     bluetooth (L, R, n);  break;
            case dClockJitter:   clockJitter (L, R, n);  break;
            case dCircuitBent:   circuitBent (L, R, n);  break;
            case dDyingBattery:  battery (L, R, n);  break;
            case dBadCable:      badCable (L, R, n);  break;
            case dGroundLoop:    groundLoop (L, R, n);  break;
            case dFriedCapacitor: capacitor (L, R, n);  break;
            case dFailingTube:   failingTube (L, R, n);  break;
            case dOverheatedAmp: overheat (L, R, n);  break;
            case dScratchyPot:   scratchyPot (L, R, n);  break;
            case dCrosstalk:     crosstalk (L, R, n);  break;
            case dBlownSpeaker:  blown (L, R, n);  break;
            case dBustedMic:     bustedMic (L, R, n);  break;
            case dTinySpeaker:   tinySpeaker (L, R, n);  break;
            case dFeedbackHowl:  howl (L, R, n);  break;
            case dCrashingSpring: springCrash (L, R, n);  break;
            case dWaterDamage:   water (L, R, n);  break;
            case dDroppedCall:   droppedCall (L, R, n);  break;
            case dBrokenRadio:   brokenRadio (L, R, n);  break;
            case dWalkieTalkie:  walkie (L, R, n);  break;
            default: break;
        }
    }

    // =============================================== filter & EQ ======================================================================
    void eq (float* L, float* R, int n)
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            bq[(size_t) (ch * 3)].lowShelf (sr, k (1), k (0));
            bq[(size_t) (ch * 3 + 1)].peak (sr, k (3), k (4), k (2));
            bq[(size_t) (ch * 3 + 2)].highShelf (sr, 8000.0, k (5));
        }
        for (int i = 0; i < n; ++i)
        {
            L[i] = bq[2].run (bq[1].run (bq[0].run (L[i])));
            R[i] = bq[5].run (bq[4].run (bq[3].run (R[i])));
        }
    }

    void filter (float* L, float* R, int n, int mode)
    {
        advance (lfo[0], k (4), n);
        const float f = std::clamp (k (0) * std::pow (2.0f, k (5) * 3.0f * std::sin (dsp::twoPi * (float) lfo[0].phase)), 20.0f, 20000.0f);
        const float q = 0.55f + 14.0f * k (1) * k (1);
        const bool steep = c (2) == 1;
        for (int ch = 0; ch < 2; ++ch) { svf[(size_t) ch].set (sr, f, q);  svf[(size_t) (ch + 2)].set (sr, f, steep ? 0.707 : q); }
        const float drive = 1.0f + 12.0f * k (3) * k (3), comp = 1.0f / std::sqrt (drive);
        for (int i = 0; i < n; ++i)
            for (int ch = 0; ch < 2; ++ch)
            {
                float* x = ch == 0 ? L : R;
                float v = drive > 1.001f ? dsp::fastTanh (x[i] * drive) * comp * 1.4f : x[i];
                auto pick = [mode] (const dsp::Svf& s) { return mode == 0 ? s.lp : mode == 1 ? s.hp : mode == 2 ? s.bpNorm() : s.notch(); };
                auto& a = svf[(size_t) ch];  a.run (v);  v = pick (a);
                if (steep) { auto& b = svf[(size_t) (ch + 2)];  b.run (v);  v = pick (b); }
                x[i] = v;
            }
    }

    void comb (float* L, float* R, int n)
    {
        advance (lfo[0], k (4), n);
        const float f = std::clamp (k (0) * std::pow (2.0f, k (5) * std::sin (dsp::twoPi * (float) lfo[0].phase)), 20.0f, 8000.0f);
        const float d = (float) sr / f, fb = k (1) * 0.97f;
        op[0].set (sr, 20000.0 * std::pow (0.05, k (2)));  op[1].set (sr, 20000.0 * std::pow (0.05, k (2)));
        const bool forward = c (3) == 1;
        for (int i = 0; i < n; ++i)
            for (int ch = 0; ch < 2; ++ch)
            {
                float* x = ch == 0 ? L : R;  auto& line = big[(size_t) ch];
                const float z = op[(size_t) ch].lp (line.read (d));
                if (forward) { line.push (x[i]);  x[i] = 0.7f * (x[i] + fb * z); }
                else { const float y = x[i] + fb * z;  line.push (y);  x[i] = y * (1.0f - 0.6f * std::abs (fb)); }
            }
    }

    void formant (float* L, float* R, int n)
    {
        static const float F[5][3] = { { 730, 1090, 2440 }, { 530, 1840, 2480 }, { 270, 2290, 3010 }, { 570, 840, 2410 }, { 300, 870, 2240 } };
        advance (lfo[0], k (3), n);
        const float v = std::clamp (k (0) * 4.0f + k (4) * 2.0f * std::sin (dsp::twoPi * (float) lfo[0].phase), 0.0f, 4.0f);
        const int a = std::min (3, (int) v);  const float t = v - (float) a;
        const float shift = std::pow (2.0f, k (1));
        const float q = 3.0f + 18.0f * k (2);
        for (int f = 0; f < 3; ++f)
        {
            const float hz = (F[a][f] + (F[a + 1][f] - F[a][f]) * t) * shift;
            svf[(size_t) f].set (sr, hz, q);  svf[(size_t) (f + 3)].set (sr, hz, q);
        }
        const float drive = 1.0f + 8.0f * k (5);
        for (int i = 0; i < n; ++i)
            for (int ch = 0; ch < 2; ++ch)
            {
                float* x = ch == 0 ? L : R;
                const float in = dsp::fastTanh (x[i] * drive) / std::sqrt (drive) * 1.3f;
                float y = 0.0f;
                for (int f = 0; f < 3; ++f) { auto& s = svf[(size_t) (f + ch * 3)];  s.run (in);  y += s.bpNorm() * (f == 0 ? 1.0f : f == 1 ? 0.6f : 0.35f); }
                x[i] = y * 1.4f;
            }
    }

    void wah (float* L, float* R, int n, bool envelope)
    {
        float e = 0.0f;
        if (envelope)
        {
            fol[0].set (sr, k (4), k (5));
            for (int i = 0; i < n; ++i) e = fol[0].run (0.5f * (L[i] + R[i]));
            e = std::clamp (e * (0.5f + 12.0f * k (0) * k (0)), 0.0f, 1.0f);
        }
        else
        {
            advance (lfo[0], lfoHz (0, 1), n);
            e = 0.5f + 0.5f * dsp::Lfo::shape (c (5), (float) lfo[0].phase, lfo[0].held);
        }
        const float lo = envelope ? k (1) : k (2), hi = envelope ? k (2) : k (3), res = envelope ? k (3) : k (4);
        const float f = lo * std::pow (std::max (hi, lo + 1.0f) / lo, e);
        for (int ch = 0; ch < 2; ++ch) svf[(size_t) ch].set (sr, f, 1.0 + 9.0 * res);
        for (int i = 0; i < n; ++i)
            for (int ch = 0; ch < 2; ++ch)
            {
                float* x = ch == 0 ? L : R;  auto& s = svf[(size_t) ch];
                s.run (x[i]);
                x[i] = s.bpNorm() * 1.2f + s.lp * 0.25f;
            }
    }

    void tilt (float* L, float* R, int n)
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            bq[(size_t) (ch * 4)].lowShelf (sr, k (1), -k (0) * 0.5f, 0.5);
            bq[(size_t) (ch * 4 + 1)].highShelf (sr, k (1), k (0) * 0.5f, 0.5);
            bq[(size_t) (ch * 4 + 2)].highShelf (sr, 12000.0, k (2), 0.7);
            bq[(size_t) (ch * 4 + 3)].lowShelf (sr, 80.0, k (3), 0.7);
        }
        for (int i = 0; i < n; ++i)
        {
            L[i] = bq[3].run (bq[2].run (bq[1].run (bq[0].run (L[i]))));
            R[i] = bq[7].run (bq[6].run (bq[5].run (bq[4].run (R[i]))));
        }
    }

    void exciter (float* L, float* R, int n)
    {
        for (int ch = 0; ch < 2; ++ch) { bq[(size_t) ch].highPass (sr, k (1));  bq[(size_t) (ch + 2)].highPass (sr, k (1) * 0.8f); }
        const float g = 1.0f + 14.0f * k (2);  const int mode = c (3);
        for (int i = 0; i < n; ++i)
            for (int ch = 0; ch < 2; ++ch)
            {
                float* x = ch == 0 ? L : R;
                const float h = bq[(size_t) ch].run (x[i]) * g;
                const float s = mode == 0 ? dsp::fastTanh (h + 0.15f * h * h) : mode == 1 ? dsp::softClip (h) : std::clamp (h, -0.5f, 0.5f) * 2.0f;
                x[i] += bq[(size_t) (ch + 2)].run (s) * k (0) * 0.6f;
            }
    }

    void bassEnhancer (float* L, float* R, int n)
    {
        for (int ch = 0; ch < 2; ++ch) { bq[(size_t) ch].lowPass (sr, k (1));  bq[(size_t) (ch + 2)].lowPass (sr, k (1) * 0.7f);  bq[(size_t) (ch + 4)].highPass (sr, k (1));  bq[(size_t) (ch + 6)].lowPass (sr, k (1) * 3.0f); }
        fol[0].set (sr, 5.0, 60.0);
        for (int i = 0; i < n; ++i)
        {
            const float mono = 0.5f * (L[i] + R[i]);
            const float lo = bq[0].run (mono);
            const float env = fol[0].run (lo);
            // the sub: a flip-flop that changes on every rising zero crossing gives half the frequency
            if (st[0] <= 0.0f && lo > 0.002f) st[1] = st[1] > 0.0f ? -1.0f : 1.0f;
            st[0] = lo;
            const float sub = bq[2].run (st[1] * env * 1.6f);
            const float harm = bq[6].run (bq[4].run (dsp::fastTanh (lo * 8.0f) * 0.4f));
            const float add = k (0) * (harm * k (2) * 1.6f + sub * k (3) * 1.6f + lo * 0.35f);
            L[i] += add;  R[i] += add;
        }
    }

    // =============================================== dynamics =========================================================================
    void compressor (float* L, float* R, int n)
    {
        const float thr = k (0), ratio = k (1), knee = k (4), makeup = k (5);
        const float att = dsp::smoothCoef (sr, k (2)), rel = dsp::smoothCoef (sr, k (3));
        float& gr = st[0];
        for (int i = 0; i < n; ++i)
        {
            const float x = dsp::gainToDb (std::max (std::abs (L[i]), std::abs (R[i])));
            const float over = x - thr;
            float target = 0.0f;
            if (knee > 0.01f && 2.0f * std::abs (over) <= knee) target = (1.0f / ratio - 1.0f) * (over + knee * 0.5f) * (over + knee * 0.5f) / (2.0f * knee);
            else if (over > 0.0f) target = (1.0f / ratio - 1.0f) * over;
            gr += (target - gr) * (target < gr ? att : rel);
            const float g = dsp::dbToGain (gr + makeup);
            L[i] *= g;  R[i] *= g;
        }
    }

    void limiter (float* L, float* R, int n)
    {
        const float ceiling = dsp::dbToGain (k (0)), drive = dsp::dbToGain (k (2)), rel = dsp::smoothCoef (sr, k (1));
        float& g = st[0];
        if (g <= 0.0f) g = 1.0f;
        for (int i = 0; i < n; ++i)
        {
            const float l = L[i] * drive, r = R[i] * drive;
            const float peak = std::max (std::abs (l), std::abs (r));
            const float target = peak > ceiling ? ceiling / peak : 1.0f;
            g = target < g ? target : g + (target - g) * rel;
            L[i] = std::clamp (l * g, -ceiling, ceiling);  R[i] = std::clamp (r * g, -ceiling, ceiling);
        }
    }

    void gate (float* L, float* R, int n)
    {
        fol[0].set (sr, 0.1, 15.0);
        const float open = dsp::dbToGain (k (0)), close = open * 0.7f, floor = dsp::dbToGain (k (4));
        const float att = dsp::smoothCoef (sr, k (1)), rel = dsp::smoothCoef (sr, k (3));
        const int hold = (int) (k (2) * 0.001f * (float) sr);
        float& g = st[0];  int& held = ist[0];
        for (int i = 0; i < n; ++i)
        {
            const float e = fol[0].run (std::max (std::abs (L[i]), std::abs (R[i])));
            if (e > open) held = hold + 1;
            else if (e < close && held > 0) --held;
            const float target = held > 0 ? 1.0f : floor;
            g += (target - g) * (target > g ? att : rel);
            L[i] *= g;  R[i] *= g;
        }
    }

    void expander (float* L, float* R, int n)
    {
        fol[0].set (sr, 0.5, 30.0);
        const float att = dsp::smoothCoef (sr, k (2)), rel = dsp::smoothCoef (sr, k (3));
        float& gr = st[0];
        for (int i = 0; i < n; ++i)
        {
            const float x = dsp::gainToDb (fol[0].run (std::max (std::abs (L[i]), std::abs (R[i]))));
            const float target = std::max (-80.0f, x < k (0) ? (x - k (0)) * (k (1) - 1.0f) : 0.0f);
            gr += (target - gr) * (target > gr ? att : rel);
            const float g = dsp::dbToGain (gr);
            L[i] *= g;  R[i] *= g;
        }
    }

    void transient (float* L, float* R, int n)
    {
        const float sp = k (2);
        fol[0].set (sr, 0.3, sp);  fol[1].set (sr, sp * 3.0, sp);            // fast and slow attack: the difference is the hit
        fol[2].set (sr, 0.5, sp * 0.8);  fol[3].set (sr, 0.5, sp * 12.0);    // fast and slow release: the difference is the ring
        const float out = dsp::dbToGain (k (3));
        for (int i = 0; i < n; ++i)
        {
            const float x = std::max (std::abs (L[i]), std::abs (R[i])) + 1.0e-6f;
            const float a = std::log2 (fol[0].run (x) / (fol[1].run (x) + 1.0e-6f));
            const float s = std::log2 (fol[3].run (x) / (fol[2].run (x) + 1.0e-6f));
            const float db = k (0) * 9.0f * std::clamp (a, 0.0f, 2.0f) + k (1) * 9.0f * std::clamp (s, 0.0f, 2.0f);
            const float g = dsp::dbToGain (std::clamp (db, -24.0f, 12.0f)) * out;
            L[i] *= g;  R[i] *= g;
        }
    }

    void deEsser (float* L, float* R, int n)
    {
        for (int ch = 0; ch < 3; ++ch) svf[(size_t) ch].set (sr, k (0), 0.707);
        fol[0].set (sr, 0.5, 60.0);
        float& gr = st[0];
        const bool listen = c (3) == 1;
        for (int i = 0; i < n; ++i)
        {
            svf[2].run (0.5f * (L[i] + R[i]));
            const float e = dsp::gainToDb (fol[0].run (svf[2].hp));
            const float target = std::max (k (2), std::min (0.0f, -(e - k (1)) * 0.75f));
            gr += (target - gr) * (target < gr ? 0.3f : 0.002f);
            const float g = dsp::dbToGain (gr);
            for (int ch = 0; ch < 2; ++ch)
            {
                float* x = ch == 0 ? L : R;  auto& s = svf[(size_t) ch];
                s.run (x[i]);
                x[i] = listen ? s.hp * (1.0f - g) : (x[i] - s.hp) + s.hp * g;
            }
        }
    }

    void multiband (float* L, float* R, int n)
    {
        // complementary splits (the bands add back to the input exactly): low = LR4 low pass; mid + high = the rest, split again
        for (int ch = 0; ch < 2; ++ch)
        {
            svf[(size_t) (ch * 4)].set (sr, k (4), 0.707);  svf[(size_t) (ch * 4 + 1)].set (sr, k (4), 0.707);
            svf[(size_t) (ch * 4 + 2)].set (sr, k (5), 0.707);  svf[(size_t) (ch * 4 + 3)].set (sr, k (5), 0.707);
        }
        for (int b = 0; b < 3; ++b) fol[(size_t) b].set (sr, b == 0 ? 10.0 : b == 1 ? 5.0 : 2.0, b == 0 ? 150.0 : b == 1 ? 100.0 : 60.0);
        const float depth = k (0);
        const float bandGain[3] = { dsp::dbToGain (k (1)), dsp::dbToGain (k (2)), dsp::dbToGain (k (3)) };
        for (int i = 0; i < n; ++i)
        {
            float band[2][3];
            for (int ch = 0; ch < 2; ++ch)
            {
                const float x = ch == 0 ? L[i] : R[i];
                auto& a = svf[(size_t) (ch * 4)];  a.run (x);  auto& b = svf[(size_t) (ch * 4 + 1)];  b.run (a.lp);
                const float low = b.lp, rest = x - low;
                auto& c2 = svf[(size_t) (ch * 4 + 2)];  c2.run (rest);  auto& d = svf[(size_t) (ch * 4 + 3)];  d.run (c2.lp);
                band[ch][0] = low;  band[ch][1] = d.lp;  band[ch][2] = rest - d.lp;
            }
            float l = 0.0f, r = 0.0f;
            for (int b = 0; b < 3; ++b)
            {
                const float e = dsp::gainToDb (fol[(size_t) b].run (std::max (std::abs (band[0][b]), std::abs (band[1][b]))) + 1.0e-7f);
                const float down = e > -24.0f ? -(e + 24.0f) * 0.75f : 0.0f;
                const float up = e < -40.0f ? std::min (14.0f, (-40.0f - e) * 0.6f) : 0.0f;
                const float g = dsp::dbToGain (depth * (down + (e > -75.0f ? up : 0.0f))) * bandGain[b];
                l += band[0][b] * g;  r += band[1][b] * g;
            }
            L[i] = l;  R[i] = r;
        }
    }

    void pump (float* L, float* R, int n)
    {
        static const double beats[5] = { 4.0, 2.0, 1.0, 0.5, 0.25 };
        const double step = beats[std::clamp (c (0), 0, 4)];
        const double perSample = bpm / (60.0 * sr);
        const float a = dsp::smoothCoef (sr, 1.5);
        float& g = st[0];
        for (int i = 0; i < n; ++i)
        {
            const double pos = (ppq + i * perSample) / step + k (4);
            const float ph = (float) (pos - std::floor (pos));
            const float u = std::min (1.0f, ph / std::max (0.04f, k (3)));
            const float shape = std::pow (u, 0.3f + 2.7f * k (2));
            const float target = 1.0f - k (1) * (1.0f - shape);
            g += (target - g) * a;
            L[i] *= g;  R[i] *= g;
        }
    }

    // =============================================== drive ============================================================================
    void saturation (float* L, float* R, int n)
    {
        const float g = dsp::dbToGain (k (0)), bias = k (1) * 0.6f, out = dsp::dbToGain (k (4));
        const float comp = 0.3f / std::tanh (0.3f * g);
        const int ch3 = c (3);
        for (int ch = 0; ch < 2; ++ch) { op[(size_t) ch].set (sr, 2200.0);  op[(size_t) (ch + 2)].set (sr, 8.0); }
        auto curve = [ch3] (float v)
        {
            if (ch3 == 0) return dsp::fastTanh (v);
            if (ch3 == 1) return dsp::softClip (v) * 1.4f;
            return v > 0.0f ? 1.0f - std::exp (-v) : -0.6f * (1.0f - std::exp (v * 1.7f));
        };
        const float b0 = curve (bias);
        for (int i = 0; i < n; ++i)
            for (int ch = 0; ch < 2; ++ch)
            {
                float* x = ch == 0 ? L : R;
                float y = op[(size_t) (ch + 2)].hp ((curve (x[i] * g + bias) - b0) * comp);
                const float lp = op[(size_t) ch].lp (y), hi = y - lp;
                y = lp * (1.0f - 0.5f * k (2)) + hi * (1.0f + k (2));
                x[i] = y * out;
            }
    }

    void overdrive (float* L, float* R, int n)
    {
        const float g = dsp::dbToGain (k (0)), level = dsp::dbToGain (k (2));
        for (int ch = 0; ch < 2; ++ch)
        {
            bq[(size_t) ch].peak (sr, 720.0, 0.8, 12.0 * k (3));
            bq[(size_t) (ch + 2)].highPass (sr, 110.0);
            bq[(size_t) (ch + 4)].lowPass (sr, 2000.0 * std::pow (4.0f, k (1)), 0.6);
        }
        const float comp = 0.4f / dsp::softClip (0.4f * g);
        for (int i = 0; i < n; ++i)
            for (int ch = 0; ch < 2; ++ch)
            {
                float* x = ch == 0 ? L : R;
                float y = bq[(size_t) (ch + 2)].run (bq[(size_t) ch].run (x[i])) * g;
                y = dsp::softClip (y + 0.1f * y * std::abs (y) * 0.1f);
                x[i] = bq[(size_t) (ch + 4)].run (y) * comp * 0.5f * level;
            }
    }

    void distortion (float* L, float* R, int n)
    {
        const float g = dsp::dbToGain (k (0)), level = dsp::dbToGain (k (2));
        const int clip = c (3);
        for (int ch = 0; ch < 2; ++ch) { bq[(size_t) ch].highPass (sr, k (4));  bq[(size_t) (ch + 2)].lowPass (sr, 2500.0 * std::pow (5.0f, k (1)), 0.7); }
        for (int i = 0; i < n; ++i)
            for (int ch = 0; ch < 2; ++ch)
            {
                float* x = ch == 0 ? L : R;
                const float v = bq[(size_t) ch].run (x[i]) * g;
                float y;
                switch (clip)
                {
                    case 0:  y = std::clamp (v, -1.0f, 1.0f);  break;
                    case 1:  y = dsp::fastTanh (v);  break;
                    case 2:  y = v > 0.0f ? dsp::fastTanh (v) : std::max (v, -0.35f) * 1.6f;  break;
                    default: y = 1.25f * dsp::fastTanh (v) - 0.25f * dsp::fastTanh (4.0f * v) + 0.1f * std::sin (6.0f * dsp::fastTanh (v));  break;
                }
                x[i] = bq[(size_t) (ch + 2)].run (y) * 0.4f * level;
            }
    }

    void fuzz (float* L, float* R, int n)
    {
        const float g = 1.0f + 400.0f * k (0) * k (0), gateThr = dsp::dbToGain (k (1)), level = dsp::dbToGain (k (4));
        fol[0].set (sr, 1.0, 60.0);
        for (int ch = 0; ch < 2; ++ch) { op[(size_t) ch].set (sr, 1800.0 * std::pow (4.0f, k (2)));  op[(size_t) (ch + 2)].set (sr, 15.0); }
        float& gg = st[0];
        for (int i = 0; i < n; ++i)
        {
            const float e = fol[0].run (std::max (std::abs (L[i]), std::abs (R[i])));
            gg += ((e > gateThr ? 1.0f : 0.0f) - gg) * 0.004f;
            for (int ch = 0; ch < 2; ++ch)
            {
                float* x = ch == 0 ? L : R;
                const float v = x[i] * g;
                float y = dsp::fastTanh (v + 0.2f) - dsp::fastTanh (0.2f);
                y = (1.0f - k (3)) * y + k (3) * (std::abs (dsp::fastTanh (v)) * 2.0f - 1.0f);
                y = op[(size_t) ch].lp (op[(size_t) (ch + 2)].hp (y));
                x[i] = y * gg * 0.35f * level;
            }
        }
    }

    void wavefolder (float* L, float* R, int n)
    {
        const float g = 1.0f + 14.0f * k (0), bias = k (1), level = dsp::dbToGain (k (3));
        const bool tri = c (2) == 1;
        for (int ch = 0; ch < 2; ++ch) op[(size_t) ch].set (sr, 10.0);
        for (int i = 0; i < n; ++i)
            for (int ch = 0; ch < 2; ++ch)
            {
                float* x = ch == 0 ? L : R;
                const float v = x[i] * g + bias;
                const float y = tri ? 4.0f * std::abs (dsp::frac (v * 0.25f + 0.25f) - 0.5f) - 1.0f : std::sin (v * dsp::pi * 0.5f);
                x[i] = op[(size_t) ch].hp (y) * 0.5f * level;
            }
    }

    void bitcrusher (float* L, float* R, int n)
    {
        const float steps = std::pow (2.0f, k (0) - 1.0f), in = dsp::dbToGain (k (2));
        for (int ch = 0; ch < 2; ++ch) op[(size_t) ch].set (sr, 20000.0 * std::pow (0.05, k (3)));
        for (int i = 0; i < n; ++i)
            for (int ch = 0; ch < 2; ++ch)
            {
                float* x = ch == 0 ? L : R;
                const float v = std::clamp (x[i] * in, -1.0f, 1.0f) * steps + k (1) * noise() * 0.5f;
                const float y = std::round (v) / steps / in;
                x[i] = k (3) > 0.001f ? op[(size_t) ch].lp (y) : y;
            }
    }

    void downsampler (float* L, float* R, int n)
    {
        const float rate = std::min (k (0), (float) sr);
        const bool filt = c (3) == 1;
        for (int ch = 0; ch < 2; ++ch)
        {
            svf[(size_t) ch].set (sr, rate * 0.45, 0.707);  svf[(size_t) (ch + 2)].set (sr, rate * 0.45, 0.707);
            op[(size_t) ch].set (sr, std::max (200.0f, rate * 0.5f) * std::pow (0.1f, k (1)) + 100.0f);
        }
        float& phase = st[0];
        for (int i = 0; i < n; ++i)
        {
            float in[2] = { L[i], R[i] };
            if (filt) for (int ch = 0; ch < 2; ++ch) { auto& a = svf[(size_t) ch];  a.run (in[ch]);  auto& b = svf[(size_t) (ch + 2)];  b.run (a.lp);  in[ch] = b.lp; }
            phase += rate / (float) sr * (1.0f + k (2) * noise() * 0.6f);
            if (phase >= 1.0f) { phase -= std::floor (phase);  st[1] = in[0];  st[2] = in[1]; }
            L[i] = k (1) > 0.001f ? op[0].lp (st[1]) : st[1];
            R[i] = k (1) > 0.001f ? op[1].lp (st[2]) : st[2];
        }
    }

    void ringMod (float* L, float* R, int n)
    {
        advance (lfo[0], k (2), n);
        const float f = k (0) * std::pow (2.0f, k (3) * 2.0f * std::sin (dsp::twoPi * (float) lfo[0].phase));
        const int shape = c (1);
        for (int i = 0; i < n; ++i)
        {
            dst[0] += f / sr;  dst[0] -= std::floor (dst[0]);
            for (int ch = 0; ch < 2; ++ch)
            {
                const float p = dsp::frac ((float) dst[0] + (ch == 1 ? 0.25f * k (4) : 0.0f));
                const float car = shape == 0 ? std::sin (dsp::twoPi * p) : shape == 1 ? (p < 0.5f ? 1.0f : -1.0f) : 1.0f - 4.0f * std::abs (p - 0.5f);
                (ch == 0 ? L : R)[i] *= car;
            }
        }
    }

    void rectifier (float* L, float* R, int n)
    {
        const bool full = c (1) == 1;  const float level = dsp::dbToGain (k (3));
        for (int ch = 0; ch < 2; ++ch) { op[(size_t) ch].set (sr, 15.0);  setTone (k (2), op[(size_t) (ch + 2)], op[(size_t) (ch + 4)]); }
        for (int i = 0; i < n; ++i)
            for (int ch = 0; ch < 2; ++ch)
            {
                float* x = ch == 0 ? L : R;
                float y = full ? std::abs (x[i]) * 1.4f : std::max (0.0f, x[i]) * 2.0f;
                y = op[(size_t) ch].hp (y);
                tone (k (2), y, op[(size_t) (ch + 2)], op[(size_t) (ch + 4)]);
                x[i] = (x[i] + (y - x[i]) * k (0)) * level;
            }
    }

    void tapeSat (float* L, float* R, int n)
    {
        const float g = dsp::dbToGain (k (0));
        for (int ch = 0; ch < 2; ++ch)
        {
            bq[(size_t) ch].peak (sr, 80.0, 1.0, k (5));
            bq[(size_t) (ch + 2)].lowPass (sr, k (4), 0.6);
            op[(size_t) ch].set (sr, 3000.0);
        }
        op[4].set (sr, 1.2);
        const float comp = 0.4f / std::tanh (0.4f * g);
        for (int i = 0; i < n; ++i)
        {
            dst[0] += 0.55 / sr;  dst[1] += 7.3 / sr;
            const float wander = op[4].lp (noise());
            const float mod = k (1) * 0.0022f * (std::sin (dsp::twoPi * (float) dst[0]) + 6.0f * wander) + k (2) * 0.00025f * std::sin (dsp::twoPi * (float) dst[1]);
            const float d = (0.006f + mod) * (float) sr;
            for (int ch = 0; ch < 2; ++ch)
            {
                float* x = ch == 0 ? L : R;
                const float y = dsp::fastTanh (bq[(size_t) ch].run (x[i]) * g) * comp;
                big[(size_t) ch].push (y);
                const float z = bq[(size_t) (ch + 2)].run (big[(size_t) ch].read (d));
                x[i] = z + op[(size_t) ch].hp (noise()) * k (3) * 0.05f;
            }
        }
    }

    // =============================================== modulation =======================================================================
    void chorus (float* L, float* R, int n)
    {
        const int voices = c (2) + 1;
        const float base = msToSamples (k (3)), depth = base * 0.5f * k (1), fb = k (4) * 0.7f;
        for (int i = 0; i < n; ++i)
        {
            lfo[0].step (k (0), sr);
            for (int ch = 0; ch < 2; ++ch)
            {
                float* x = ch == 0 ? L : R;  auto& line = big[(size_t) ch];
                float sum = 0.0f;
                for (int v = 0; v < voices; ++v)
                {
                    const float p = (float) lfo[0].phase + (float) v / (float) voices + (ch == 1 ? 0.25f * k (5) : 0.0f);
                    sum += line.read (base + depth * std::sin (dsp::twoPi * p) + 2.0f);
                }
                sum /= (float) voices;
                line.push (x[i] + fb * st[(size_t) ch]);
                st[(size_t) ch] = sum;
                x[i] = 0.72f * (x[i] + sum);
            }
        }
    }

    void ensemble (float* L, float* R, int n)
    {
        const float base = msToSamples (7.0f), d1 = msToSamples (3.2f) * k (1), d2 = msToSamples (0.35f) * k (2);
        for (int i = 0; i < n; ++i)
        {
            lfo[0].step (k (0), sr);  lfo[1].step (k (0) * 6.3f, sr);
            for (int ch = 0; ch < 2; ++ch)
            {
                float* x = ch == 0 ? L : R;  auto& line = big[(size_t) ch];
                line.push (x[i]);
                float sum = 0.0f;
                for (int v = 0; v < 3; ++v)
                {
                    const float off = (float) v / 3.0f + (ch == 1 ? 0.5f * k (3) / 3.0f + 0.16f * k (3) : 0.0f);
                    sum += line.read (base + d1 * std::sin (dsp::twoPi * ((float) lfo[0].phase + off)) + d2 * std::sin (dsp::twoPi * ((float) lfo[1].phase + off)));
                }
                x[i] = 0.55f * x[i] + 0.45f * sum;
            }
        }
    }

    void flanger (float* L, float* R, int n)
    {
        const float hz = lfoHz (0, 1), base = msToSamples (k (4)), fb = k (3) * 0.95f;
        for (int i = 0; i < n; ++i)
        {
            lfo[0].step (hz, sr);
            for (int ch = 0; ch < 2; ++ch)
            {
                float* x = ch == 0 ? L : R;  auto& line = big[(size_t) ch];
                const float p = (float) lfo[0].phase + (ch == 1 ? 0.5f * k (5) : 0.0f);
                const float tri = 1.0f - 4.0f * std::abs (dsp::frac (p) - 0.5f);
                const float d = std::max (2.0f, base * std::pow (2.0f, k (2) * 2.0f * tri));
                const float z = line.read (d);
                line.push (x[i] + fb * z);
                x[i] = 0.7f * (x[i] + z);
            }
        }
    }

    void phaser (float* L, float* R, int n)
    {
        static const int stagesOf[5] = { 2, 4, 6, 8, 12 };
        const int stages = stagesOf[std::clamp (c (3), 0, 4)];
        advance (lfo[0], lfoHz (0, 1), n);
        for (int ch = 0; ch < 2; ++ch)
        {
            const float p = (float) lfo[0].phase + (ch == 1 ? 0.25f : 0.0f);
            const float f = k (5) * std::pow (2.0f, k (2) * 2.5f * std::sin (dsp::twoPi * p));
            for (int s = 0; s < stages; ++s) ap1[(size_t) (ch * 12 + s)].setHz (sr, f * (1.0f + 0.15f * (float) s));
        }
        const float fb = k (4) * 0.85f;
        for (int i = 0; i < n; ++i)
            for (int ch = 0; ch < 2; ++ch)
            {
                float* x = ch == 0 ? L : R;
                float y = x[i] + fb * st[(size_t) ch];
                for (int s = 0; s < stages; ++s) y = ap1[(size_t) (ch * 12 + s)].run (y);
                st[(size_t) ch] = y;
                x[i] = 0.7f * (x[i] + y);
            }
    }

    void tremolo (float* L, float* R, int n)
    {
        const float hz = lfoHz (0, 1);  const int shape = c (3);
        const float a = dsp::smoothCoef (sr, 1.5);
        for (int i = 0; i < n; ++i)
        {
            if (lfo[0].phase + hz / sr >= 1.0) lfo[0].held = rng.bi();
            lfo[0].step (hz, sr);
            for (int ch = 0; ch < 2; ++ch)
            {
                const float p = dsp::frac ((float) lfo[0].phase + (ch == 1 ? 0.5f * k (4) : 0.0f));
                const float target = 1.0f - k (2) * (0.5f - 0.5f * dsp::Lfo::shape (shape, p, lfo[0].held));
                st[(size_t) ch] += (target - st[(size_t) ch]) * a;
                (ch == 0 ? L : R)[i] *= st[(size_t) ch];
            }
        }
    }

    void vibrato (float* L, float* R, int n)
    {
        const float hz = std::max (0.05f, lfoHz (0, 1));
        const float ratio = std::pow (2.0f, k (2) / 1200.0f) - 1.0f;
        const float D = std::min (ratio * (float) sr / (dsp::twoPi * hz), 0.02f * (float) sr);
        const int shape = c (3);
        for (int i = 0; i < n; ++i)
        {
            if (lfo[0].phase + hz / sr >= 1.0) lfo[0].held = rng.bi();
            lfo[0].step (hz, sr);
            for (int ch = 0; ch < 2; ++ch)
            {
                float* x = ch == 0 ? L : R;  auto& line = big[(size_t) ch];
                const float p = dsp::frac ((float) lfo[0].phase + (ch == 1 ? 0.5f * k (4) : 0.0f));
                const float target = dsp::Lfo::shape (shape, p, lfo[0].held);
                st[(size_t) ch] += (target - st[(size_t) ch]) * 0.01f;
                line.push (x[i]);
                x[i] = line.read (3.0f + D * (1.0f + st[(size_t) ch]));
            }
        }
    }

    void autoPan (float* L, float* R, int n)
    {
        const float hz = lfoHz (0, 1);  const int shape = c (3);
        const float a = dsp::smoothCoef (sr, 2.0);
        for (int i = 0; i < n; ++i)
        {
            if (lfo[0].phase + hz / sr >= 1.0) lfo[0].held = rng.bi();
            lfo[0].step (hz, sr);
            const float target = k (2) * dsp::Lfo::shape (shape, (float) lfo[0].phase, lfo[0].held);
            st[0] += (target - st[0]) * a;
            const float ang = (st[0] + 1.0f) * dsp::pi * 0.25f;
            L[i] *= std::cos (ang) * 1.4142f;  R[i] *= std::sin (ang) * 1.4142f;
        }
    }

    void rotary (float* L, float* R, int n)
    {
        const int speed = c (0);
        const float hornT = speed == 0 ? 0.8f : speed == 1 ? 6.8f : 0.0f, drumT = speed == 0 ? 0.67f : speed == 1 ? 5.9f : 0.0f;
        const float aH = dsp::smoothCoef (sr, k (1) * 600.0f), aD = dsp::smoothCoef (sr, k (1) * 1600.0f);
        bq[0].lowPass (sr, 800.0, 0.6);  bq[1].highPass (sr, 800.0, 0.6);
        const float drive = 1.0f + 6.0f * k (3), dComp = 1.0f / std::sqrt (drive);
        const float am = 0.25f + 0.5f * (1.0f - k (5));
        for (int i = 0; i < n; ++i)
        {
            st[0] += (hornT - st[0]) * aH;  st[1] += (drumT - st[1]) * aD;
            dst[0] += st[0] / sr;  dst[1] += st[1] / sr;
            dst[0] -= std::floor (dst[0]);  dst[1] -= std::floor (dst[1]);
            const float in = dsp::fastTanh (0.5f * (L[i] + R[i]) * drive) * dComp * 1.2f;
            const float lo = bq[0].run (in), hi = bq[1].run (in);
            big[0].push (hi);
            const float ph = dsp::twoPi * (float) dst[0], pd = dsp::twoPi * (float) dst[1];
            const float spread = k (4);
            const float hL = big[0].read (3.0f + msToSamples (0.45f) * (1.0f + std::sin (ph))) * (1.0f - am * 0.5f * (1.0f - std::sin (ph)));
            const float hR = big[0].read (3.0f + msToSamples (0.45f) * (1.0f + std::sin (ph + dsp::pi * spread))) * (1.0f - am * 0.5f * (1.0f - std::sin (ph + dsp::pi * spread)));
            const float dL = lo * (1.0f - 0.3f * am * (0.5f + 0.5f * std::sin (pd))), dR = lo * (1.0f - 0.3f * am * (0.5f + 0.5f * std::sin (pd + dsp::pi * spread)));
            const float mixHD = k (2);
            L[i] = 1.2f * (hL * (0.4f + 0.6f * mixHD) + dL * (1.0f - 0.6f * mixHD));
            R[i] = 1.2f * (hR * (0.4f + 0.6f * mixHD) + dR * (1.0f - 0.6f * mixHD));
        }
    }

    void freqShifter (float* L, float* R, int n)
    {
        advance (lfo[0], k (4), n);
        const float shift = k (0) + k (1) + k (5) * 200.0f * std::sin (dsp::twoPi * (float) lfo[0].phase);
        const float fb = k (2) * 0.9f;
        for (int i = 0; i < n; ++i)
            for (int ch = 0; ch < 2; ++ch)
            {
                float* x = ch == 0 ? L : R;
                const float s = ch == 1 ? shift * (1.0f - 2.0f * k (3)) : shift;
                dst[(size_t) ch] += s / sr;  dst[(size_t) ch] -= std::floor (dst[(size_t) ch]);
                float re, im;
                hb[(size_t) ch].run (x[i] + fb * st[(size_t) ch], re, im);
                const float a = dsp::twoPi * (float) dst[(size_t) ch];
                const float y = re * std::cos (a) - im * std::sin (a);
                st[(size_t) ch] = y;
                x[i] = y;
            }
    }

    // =============================================== delay ============================================================================
    void stereoDelay (float* L, float* R, int n)
    {
        const float tL = delayLen (0, 1), tR = delayLen (2, 3), fb = k (4) * 0.95f;
        if (st[0] <= 0.0f) { st[0] = tL;  st[1] = tR; }
        for (int ch = 0; ch < 2; ++ch) setTone (k (5), op[(size_t) ch], op[(size_t) (ch + 2)]);
        const float a = dsp::smoothCoef (sr, 60.0);
        for (int i = 0; i < n; ++i)
        {
            const float dl = glide (st[0], tL, a), dr = glide (st[1], tR, a);
            for (int ch = 0; ch < 2; ++ch)
            {
                float* x = ch == 0 ? L : R;  auto& line = big[(size_t) ch];
                float y = line.read (ch == 0 ? dl : dr);
                tone (k (5), y, op[(size_t) ch], op[(size_t) (ch + 2)]);
                line.push (x[i] + fb * y);
                x[i] += y;
            }
        }
    }

    void pingPong (float* L, float* R, int n)
    {
        const float t = delayLen (0, 1), fb = k (2) * 0.95f;
        if (st[0] <= 0.0f) st[0] = t;
        for (int ch = 0; ch < 2; ++ch) { setTone (k (3), op[(size_t) ch], op[(size_t) (ch + 2)]);  bq[(size_t) ch].highPass (sr, k (5)); }
        const float a = dsp::smoothCoef (sr, 60.0), w = k (4);
        for (int i = 0; i < n; ++i)
        {
            const float d = glide (st[0], t, a);
            float yl = big[0].read (d), yr = big[1].read (d);
            tone (k (3), yl, op[0], op[2]);  tone (k (3), yr, op[1], op[3]);
            yl = bq[0].run (yl);  yr = bq[1].run (yr);
            big[0].push (0.5f * (L[i] + R[i]) + fb * yr);
            big[1].push (fb * yl);
            const float m = 0.5f * (yl + yr), s = 0.5f * (yl - yr) * w;
            L[i] += m + s;  R[i] += m - s;
        }
    }

    void tapeDelay (float* L, float* R, int n)
    {
        const float t = delayLen (0, 1), fb = k (2) * 1.0f;
        if (st[0] <= 0.0f) st[0] = t;
        for (int ch = 0; ch < 2; ++ch) { bq[(size_t) ch].lowPass (sr, 9000.0 * std::pow (0.22, k (5)), 0.6);  bq[(size_t) (ch + 2)].highPass (sr, 90.0); }
        op[4].set (sr, 2.0);
        const float a = dsp::smoothCoef (sr, 200.0), sat = 1.0f + 3.0f * k (4);
        for (int i = 0; i < n; ++i)
        {
            dst[0] += 0.7 / sr;  dst[1] += 5.1 / sr;
            const float wob = k (3) * (0.004f * std::sin (dsp::twoPi * (float) dst[0]) + 0.0012f * std::sin (dsp::twoPi * (float) dst[1]) + 0.01f * op[4].lp (noise()));
            const float d = glide (st[0], t, a) * (1.0f + wob);
            for (int ch = 0; ch < 2; ++ch)
            {
                float* x = ch == 0 ? L : R;  auto& line = big[(size_t) ch];
                float y = line.read (d + (ch == 1 ? msToSamples (0.4f) : 0.0f));
                y = bq[(size_t) (ch + 2)].run (bq[(size_t) ch].run (dsp::fastTanh (y * sat) / sat * 1.1f)) + noise() * k (5) * 0.002f;
                line.push (x[i] + fb * y);
                x[i] += y;
            }
        }
    }

    void multiTap (float* L, float* R, int n)
    {
        static const int tapsOf[5] = { 2, 3, 4, 6, 8 };
        const int taps = tapsOf[std::clamp (c (2), 0, 4)], pattern = c (3);
        const float T = std::min (delayLen (0, 1), 3.0f * (float) sr / (float) taps);
        float when[8], gain[8], pan[8];
        for (int t = 0; t < taps; ++t)
        {
            const float u = (float) (t + 1) / (float) taps;
            float time;
            switch (pattern)
            {
                case 1:  time = T * ((float) t + 1.0f + ((t & 1) ? 0.33f : 0.0f));  break;
                case 2:  time = T * (float) taps * (1.0f - std::pow (1.0f - u, 1.7f));  break;
                case 3:  time = T * (float) taps * std::pow (u, 1.7f);  break;
                case 4:  { const uint32_t h = (uint32_t) (t + 1) * 2654435761u;  time = T * ((float) t + 0.5f + (float) (h >> 24) / 255.0f);  break; }
                default: time = T * (float) (t + 1);  break;
            }
            when[t] = std::clamp (time, 2.0f, 3.0f * (float) sr);
            gain[t] = std::pow (0.82f, (float) t);
            pan[t] = ((t & 1) ? 1.0f : -1.0f) * k (5) * (0.4f + 0.6f * u);
        }
        const float fb = k (4) * 0.9f;
        for (int i = 0; i < n; ++i)
        {
            float l = 0.0f, r = 0.0f;
            for (int t = 0; t < taps; ++t)
            {
                const float y = big[0].read (when[t]) * gain[t];
                l += y * (1.0f - pan[t]) * 0.5f;  r += y * (1.0f + pan[t]) * 0.5f;
            }
            big[0].push (0.5f * (L[i] + R[i]) + fb * big[0].read (when[taps - 1]));
            L[i] += l * 1.4f;  R[i] += r * 1.4f;
        }
    }

    // plays the sound backwards in pieces T long: two heads, half a piece apart, each faded in and out
    float reverseRead (dsp::Line& line, double& phase, float T)
    {
        phase += 1.0 / T;  phase -= std::floor (phase);
        const float p1 = (float) phase, p2 = dsp::frac (p1 + 0.5f);
        const float g1 = std::sin (dsp::pi * p1), g2 = std::sin (dsp::pi * p2);
        return line.read (2.0f + 2.0f * p1 * T) * g1 * g1 + line.read (2.0f + 2.0f * p2 * T) * g2 * g2;
    }

    void reverseDelay (float* L, float* R, int n)
    {
        const float T = std::min (delayLen (0, 1), 1.45f * (float) sr), fb = k (2) * 0.9f;
        for (int ch = 0; ch < 2; ++ch) setTone (k (3), op[(size_t) ch], op[(size_t) (ch + 2)]);
        for (int i = 0; i < n; ++i)
        {
            float y[2];
            for (int ch = 0; ch < 2; ++ch)
            {
                y[ch] = reverseRead (big[(size_t) ch], dst[(size_t) ch], ch == 1 ? T * (1.0f + 0.1f * k (4)) : T);
                tone (k (3), y[ch], op[(size_t) ch], op[(size_t) (ch + 2)]);
            }
            big[0].push (L[i] + fb * y[0]);  big[1].push (R[i] + fb * y[1]);
            L[i] += y[0];  R[i] += y[1];
        }
    }

    void slapback (float* L, float* R, int n)
    {
        const float t = msToSamples (k (0)), fb = k (1) * 0.8f, drive = 1.0f + 5.0f * k (4);
        for (int ch = 0; ch < 2; ++ch) setTone (k (2), op[(size_t) ch], op[(size_t) (ch + 2)]);
        for (int i = 0; i < n; ++i)
            for (int ch = 0; ch < 2; ++ch)
            {
                float* x = ch == 0 ? L : R;  auto& line = big[(size_t) ch];
                float y = line.read (ch == 1 ? t * (1.0f + 0.2f * k (3)) : t);
                y = dsp::fastTanh (y * drive) / drive * (drive > 1.01f ? 1.3f : 1.0f);
                tone (k (2), y, op[(size_t) ch], op[(size_t) (ch + 2)]);
                line.push (x[i] + fb * y);
                x[i] += 0.8f * y;
            }
    }

    void dubDelay (float* L, float* R, int n)
    {
        const float t = delayLen (0, 1), fb = k (2) * 1.08f, drive = 1.0f + 4.0f * k (5);
        if (st[0] <= 0.0f) st[0] = t;
        advance (lfo[0], 0.13f, n);
        const float f = k (3) * std::pow (2.0f, k (4) * 1.6f * std::sin (dsp::twoPi * (float) lfo[0].phase));
        for (int ch = 0; ch < 2; ++ch) { svf[(size_t) ch].set (sr, f, 1.4);  bq[(size_t) ch].highPass (sr, 90.0); }
        const float a = dsp::smoothCoef (sr, 300.0);
        for (int i = 0; i < n; ++i)
        {
            const float d = glide (st[0], t, a);
            for (int ch = 0; ch < 2; ++ch)
            {
                float* x = ch == 0 ? L : R;  auto& line = big[(size_t) ch];
                const float z = line.read (ch == 1 ? d * 1.003f : d);
                auto& s = svf[(size_t) ch];  s.run (z);
                const float y = bq[(size_t) ch].run (dsp::fastTanh ((s.bpNorm() * 0.8f + s.lp * 0.4f) * drive) / std::sqrt (drive));
                line.push (x[i] + fb * y);
                x[i] += z;
            }
        }
    }

    // =============================================== reverb ===========================================================================
    void stereoWidth (float& l, float& r, float w)  { const float m = 0.5f * (l + r), s = 0.5f * (l - r) * w;  l = m + s;  r = m - s; }

    void reverb (float* L, float* R, int n, float diffusion)
    {
        fdn.set (k (0), k (1), k (2), diffusion);
        const float pre = msToSamples (k (3));
        const float inGain = diffusion > 0.9f ? 0.8f : 0.6f;
        for (int i = 0; i < n; ++i)
        {
            big[0].push (L[i]);  big[1].push (R[i]);
            const float il = pre > 2.0f ? big[0].read (pre) : L[i], ir = pre > 2.0f ? big[1].read (pre) : R[i];
            float wl, wr;
            fdn.run (il * inGain, ir * inGain, wl, wr, k (5));
            stereoWidth (wl, wr, k (4));
            L[i] += wl;  R[i] += wr;
        }
    }

    // a spring: a chain of all-passes (the chirp: high notes arrive first), a delay around it, and a low pass in the loop
    float springRun (int s, float in, float decay, float tension, int stagesOn, float drip)
    {
        auto& line = mid[(size_t) s];
        const float len = (0.031f + 0.0071f * (float) s) * (float) sr * (0.8f + 0.4f * tension);
        const float g = std::pow (10.0f, -3.0f * len / (decay * (float) sr));
        float y = in + g * op[(size_t) (8 + s)].lp (line.read (len));
        for (int a = 0; a < stagesOn; ++a) y = ap1[(size_t) (s * 16 + a)].run (y);
        line.push (dsp::fastTanh (y));
        auto& ring = svf[(size_t) (20 + s)];
        ring.run (y);
        return y + drip * ring.bpNorm() * 0.6f;
    }
    void setupSprings (float tension, float toneV, float dripHz)
    {
        for (int s = 0; s < 3; ++s)
        {
            for (int a = 0; a < 16; ++a) ap1[(size_t) (s * 16 + a)].a = -(0.55f + 0.38f * tension) + 0.01f * (float) s;
            op[(size_t) (8 + s)].set (sr, 4500.0 * std::pow (2.5, toneV));
            svf[(size_t) (20 + s)].set (sr, dripHz * (1.0f + 0.17f * (float) s), 8.0);
        }
    }

    void spring (float* L, float* R, int n)
    {
        const int springs = c (4) + 1;
        const int stagesOn = 4 + (int) (k (2) * 12.0f);
        setupSprings (k (1), k (3), 2400.0f);
        bq[0].highPass (sr, 180.0);  bq[1].highPass (sr, 180.0);
        for (int i = 0; i < n; ++i)
        {
            const float in = 0.5f * (L[i] + R[i]) * 0.5f;
            float wl = 0.0f, wr = 0.0f;
            for (int s = 0; s < springs; ++s)
            {
                const float y = springRun (s, in, k (0), k (1), stagesOn, k (5));
                if (s % 2 == 0) wl += y; else wr += y;
                if (springs == 1) wr += y;
            }
            if (springs == 3) { wl *= 0.7f;  wr *= 1.2f; }
            L[i] += bq[0].run (wl) * 0.8f;  R[i] += bq[1].run (wr) * 0.8f;
        }
    }

    void shimmer (float* L, float* R, int n)
    {
        static const float semis[5] = { 12, 7, 19, 24, -12 };
        const float ratio = std::pow (2.0f, semis[std::clamp (c (3), 0, 4)] / 12.0f);
        fdn.set (k (0), k (1), k (4), 0.85f);
        const float window = msToSamples (60.0f);
        // the shifted sound goes back into a tail that already rings on: less of it the longer the tail, and through a soft
        // ceiling, so the shimmer builds up and stays up but never runs away
        const float fb = k (2) * 0.55f * std::min (1.0f, 3.0f / std::max (0.2f, k (1)));
        for (int i = 0; i < n; ++i)
        {
            const float sl = sh[0].run (st[0], ratio, window), sr2 = sh[1].run (st[1], ratio, window);
            float wl, wr;
            fdn.run (L[i] * 0.5f + sl * fb, R[i] * 0.5f + sr2 * fb, wl, wr, k (5));
            st[0] = dsp::fastTanh (wl * 1.5f) / 1.5f;  st[1] = dsp::fastTanh (wr * 1.5f) / 1.5f;
            L[i] += wl;  R[i] += wr;
        }
    }

    void gatedVerb (float* L, float* R, int n)
    {
        fdn.set (k (0), 3.0f, k (3), 0.9f);
        fol[0].set (sr, 0.2, 30.0);
        const float thr = dsp::dbToGain (k (2)), pre = msToSamples (k (4));
        const int hold = (int) msToSamples (k (1));
        const float rel = dsp::smoothCoef (sr, 6.0);
        for (int i = 0; i < n; ++i)
        {
            big[0].push (L[i]);  big[1].push (R[i]);
            if (fol[0].run (std::max (std::abs (L[i]), std::abs (R[i]))) > thr) ist[0] = hold;
            else if (ist[0] > 0) --ist[0];
            st[0] += ((ist[0] > 0 ? 1.0f : 0.0f) - st[0]) * (ist[0] > 0 ? 0.05f : rel);
            float wl, wr;
            fdn.run ((pre > 2.0f ? big[0].read (pre) : L[i]) * 0.8f, (pre > 2.0f ? big[1].read (pre) : R[i]) * 0.8f, wl, wr, 0.2f);
            stereoWidth (wl, wr, k (5));
            L[i] += wl * st[0] * 1.3f;  R[i] += wr * st[0] * 1.3f;
        }
    }

    void reverseVerb (float* L, float* R, int n)
    {
        fdn.set (k (1), k (2), k (3), 0.85f);
        const float T = std::min (msToSamples (k (0)), 1.45f * (float) sr);
        for (int i = 0; i < n; ++i)
        {
            float wl, wr;
            fdn.run (L[i] * 0.7f, R[i] * 0.7f, wl, wr, 0.3f);
            big[0].push (wl);  big[1].push (wr);
            float yl = reverseRead (big[0], dst[0], T), yr = reverseRead (big[1], dst[1], T);
            stereoWidth (yl, yr, k (4));
            L[i] += yl * 1.4f;  R[i] += yr * 1.4f;
        }
    }

    // =============================================== pitch ============================================================================
    void pitchShift (float* L, float* R, int n)
    {
        const float semis = std::round (k (0)) + k (1) / 100.0f;
        const float window = msToSamples (k (2)), fb = k (3) * 0.85f, delay = msToSamples (k (4));
        for (int i = 0; i < n; ++i)
            for (int ch = 0; ch < 2; ++ch)
            {
                float* x = ch == 0 ? L : R;
                const float spread = (ch == 0 ? -1.0f : 1.0f) * k (5) * 0.15f;
                float y = sh[(size_t) ch].run (x[i] + fb * st[(size_t) ch], std::pow (2.0f, (semis + spread) / 12.0f), window);
                if (delay > 2.0f) { big[(size_t) ch].push (y);  y = big[(size_t) ch].read (delay); }
                st[(size_t) ch] = y;
                x[i] = y;
            }
    }

    void octaver (float* L, float* R, int n)
    {
        svf[0].set (sr, k (3), 0.707);  svf[1].set (sr, k (3), 0.707);
        op[0].set (sr, k (3) * 1.5f);  op[1].set (sr, k (3) * 1.5f);  op[2].set (sr, 40.0);
        setTone (k (4), op[3], op[4]);
        fol[0].set (sr, 3.0, 60.0);
        for (int i = 0; i < n; ++i)
        {
            svf[0].run (0.5f * (L[i] + R[i]));  svf[1].run (svf[0].lp);
            const float x = svf[1].lp, env = fol[0].run (x);
            if (st[0] <= 0.0f && x > env * 0.1f + 1.0e-4f)
            {
                st[1] = st[1] > 0.0f ? -1.0f : 1.0f;                                // first divider
                if (st[1] > 0.0f) st[2] = st[2] > 0.0f ? -1.0f : 1.0f;              // second divider
            }
            if (x > env * 0.1f + 1.0e-4f) st[0] = 1.0f; else if (x < -(env * 0.1f + 1.0e-4f)) st[0] = -1.0f;
            const float s1 = op[0].lp (st[1] * env * 1.5f), s2 = op[1].lp (st[2] * env * 1.5f);
            const float up = op[2].hp (std::abs (x) * 2.0f);
            float add = s1 * k (0) + s2 * k (1) + up * k (2) * 1.6f;
            tone (k (4), add, op[3], op[4]);
            L[i] += add;  R[i] += add;
        }
    }

    void harmonizer (float* L, float* R, int n)
    {
        const float r1 = std::pow (2.0f, std::round (k (0)) / 12.0f), r2 = std::pow (2.0f, std::round (k (1)) / 12.0f);
        const float window = msToSamples (45.0f), delay = msToSamples (k (5));
        const float p = k (4);
        for (int i = 0; i < n; ++i)
        {
            const float mono = 0.5f * (L[i] + R[i]);
            float v1 = sh[0].run (mono, r1, window), v2 = sh[1].run (mono, r2, window * 1.13f);
            if (delay > 2.0f) { big[0].push (v1);  big[1].push (v2);  v1 = big[0].read (delay);  v2 = big[1].read (delay * 1.21f); }
            v1 *= k (2);  v2 *= k (3);
            L[i] += v1 * (0.5f + 0.5f * p) + v2 * (0.5f - 0.5f * p);
            R[i] += v1 * (0.5f - 0.5f * p) + v2 * (0.5f + 0.5f * p);
        }
    }

    void doubler (float* L, float* R, int n)
    {
        const int voices = c (3) == 1 ? 4 : 2;
        const float cents = k (0), delay = msToSamples (k (1)), w = k (2);
        const float window = msToSamples (35.0f);
        static const float detuneOf[4] = { 1.0f, -1.0f, 0.5f, -0.5f }, delayOf[4] = { 1.0f, 1.3f, 0.6f, 1.7f }, panOf[4] = { -1.0f, 1.0f, -0.5f, 0.5f };
        for (int i = 0; i < n; ++i)
        {
            const float mono = 0.5f * (L[i] + R[i]);
            float l = 0.0f, r = 0.0f;
            for (int v = 0; v < voices; ++v)
            {
                float y = sh[(size_t) v].run (mono, std::pow (2.0f, cents * detuneOf[v] / 1200.0f), window);
                mid[(size_t) v].push (y);
                y = mid[(size_t) v].read (std::max (2.0f, delay * delayOf[v]));
                const float pan = panOf[v] * w;
                l += y * (0.5f - 0.5f * pan);  r += y * (0.5f + 0.5f * pan);
            }
            const float g = voices == 4 ? 0.6f : 0.9f;
            L[i] = 0.75f * L[i] + l * g;  R[i] = 0.75f * R[i] + r * g;
        }
    }

    // =============================================== stereo & utility ================================================================
    void widener (float* L, float* R, int n)
    {
        bq[0].highPass (sr, k (1));  bq[1].highShelf (sr, 6000.0, k (3));
        const float haas = msToSamples (k (2));
        for (int i = 0; i < n; ++i)
        {
            const float m = 0.5f * (L[i] + R[i]);
            const float s = bq[1].run (bq[0].run (0.5f * (L[i] - R[i]))) * k (0);
            float r = m - s;
            mid[0].push (r);
            if (haas > 1.0f) r = mid[0].read (haas);
            L[i] = m + s;  R[i] = r;
        }
    }

    void midSide (float* L, float* R, int n)
    {
        bq[0].highPass (sr, k (2));  bq[1].highShelf (sr, 5000.0, k (3));  bq[2].lowShelf (sr, 150.0, k (4));
        const float gm = dsp::dbToGain (k (0)), gs = dsp::dbToGain (k (1));
        for (int i = 0; i < n; ++i)
        {
            const float m = bq[2].run (0.5f * (L[i] + R[i])) * gm;
            const float s = bq[1].run (bq[0].run (0.5f * (L[i] - R[i]))) * gs;
            L[i] = m + s;  R[i] = m - s;
        }
    }

    void haas (float* L, float* R, int n)
    {
        const float d = msToSamples (k (0));
        const bool right = c (1) == 1;
        bq[0].highPass (sr, k (2));  bq[1].highPass (sr, k (2));
        for (int i = 0; i < n; ++i)
        {
            float* x = right ? R : L;
            mid[0].push (x[i]);
            const float del = d > 1.0f ? mid[0].read (d) : x[i];
            x[i] = (x[i] - bq[0].run (x[i])) + bq[1].run (del);
        }
    }

    void utility (float* L, float* R, int n)
    {
        const float g = dsp::dbToGain (k (0));
        const float ang = (k (1) + 1.0f) * dsp::pi * 0.25f;
        float pl = std::min (1.0f, std::cos (ang) * 1.4142f), pr = std::min (1.0f, std::sin (ang) * 1.4142f);
        if (std::abs (k (1)) < 1.0e-4f) pl = pr = 1.0f;
        const int phase = c (3), chans = c (4);
        const bool dc = c (5) == 1;
        op[0].set (sr, 8.0);  op[1].set (sr, 8.0);
        for (int i = 0; i < n; ++i)
        {
            float l = L[i], r = R[i];
            switch (chans)
            {
                case 1:  l = r = 0.5f * (l + r);  break;
                case 2:  std::swap (l, r);  break;
                case 3:  r = l;  break;
                case 4:  l = r;  break;
                default: break;
            }
            if (phase == 1 || phase == 3) l = -l;
            if (phase == 2 || phase == 3) r = -r;
            stereoWidth (l, r, k (2));
            if (dc) { l = op[0].hp (l);  r = op[1].hp (r); }
            L[i] = l * g * pl;  R[i] = r * g * pr;
        }
    }

    void granular (float* L, float* R, int n)
    {
        const float len = msToSamples (k (0)), ratio = std::pow (2.0f, k (2) / 12.0f);
        const float overlap = 1.0f + k (1) * 11.0f;
        const float interval = std::max (16.0f, len / overlap);
        const bool freeze = c (4) == 1;
        const float gNorm = 1.0f / std::sqrt (std::max (1.0f, overlap * 0.5f));
        for (int i = 0; i < n; ++i)
        {
            // frozen, it plays what it holds; but it fills itself first if it was frozen from the start
            if (! freeze || dst[1] < 0.6 * sr) { big[0].push (L[i]);  big[1].push (R[i]);  dst[1] += 1.0; }
            st[0] -= 1.0f;
            if (st[0] <= 0.0f)
            {
                st[0] = interval * (0.7f + 0.6f * rng.uni());
                for (auto& g : grains)
                    if (! g.on)
                    {
                        const bool back = rng.chance (k (5));
                        const float spray = k (3) * rng.uni() * 0.6f * (float) sr;
                        const double w = (double) big[0].w;
                        const double need = back ? 64.0 : 64.0 + std::max (0.0f, len * (ratio - 1.0f));
                        g.on = true;  g.age = 0.0f;  g.len = len;  g.inc = back ? -ratio : ratio;
                        g.pos = w - need - spray - (freeze ? len * ratio : 0.0f);
                        const float pan = k (3) * rng.bi();
                        g.gl = std::sqrt (0.5f - 0.5f * pan);  g.gr = std::sqrt (0.5f + 0.5f * pan);
                        break;
                    }
            }
            float l = 0.0f, r = 0.0f;
            for (auto& g : grains)
            {
                if (! g.on) continue;
                const float u = g.age / g.len;
                const float win = 0.5f - 0.5f * std::cos (dsp::twoPi * u);
                l += big[0].readAt (g.pos) * win * g.gl;  r += big[1].readAt (g.pos) * win * g.gr;
                g.pos += g.inc;  g.age += 1.0f;
                if (g.age >= g.len) g.on = false;
            }
            L[i] = l * gNorm * 1.4f;  R[i] = r * gNorm * 1.4f;
        }
    }

    // =============================================== defects: tape & vinyl ============================================================
    // a click: a decaying burst made at the moment it is asked for (st[base] is its level, st[base+1] its colour)
    float click (int base, float decay)
    {
        float& e = st[(size_t) base];
        if (e < 1.0e-4f) return 0.0f;
        const float y = e * (st[(size_t) (base + 1)] > 0.0f ? 1.0f : -1.0f) * (0.6f + 0.4f * noise());
        e *= decay;
        return y;
    }

    void chewedTape (float* L, float* R, int n)
    {
        op[0].set (sr, 0.9);  op[1].set (sr, 45.0);
        for (int ch = 0; ch < 2; ++ch) { svf[(size_t) ch].set (sr, k (5) * (1.0f - 0.55f * k (0)), 0.7);  svf[(size_t) (ch + 2)].set (sr, k (5) * (1.0f - 0.55f * k (0)), 0.7); }
        const float drive = 1.0f + 2.5f * k (0);
        const float aGain = dsp::smoothCoef (sr, 6.0);
        for (int i = 0; i < n; ++i)
        {
            dst[0] += 0.45 / sr;  dst[1] += 9.0 / sr;  dst[2] += 0.7 / sr;
            const float walk = op[0].lp (noise() * 3.0f);
            const float crinkle = op[1].lp (noise());
            const float mod = k (1) * 0.006f * (0.6f * std::sin (dsp::twoPi * (float) dst[0]) + 2.0f * walk) + k (2) * 0.0006f * std::sin (dsp::twoPi * (float) dst[1])
                            + k (4) * 0.004f * crinkle;
            const float d = std::max (0.002f, 0.028f + mod) * (float) sr;
            // dropouts
            if (ist[0] <= 0 && event (k (3) * k (3) * 1.6f)) { ist[0] = (int) (msToSamples (40.0f + 210.0f * rng.uni()));  st[4] = 0.05f + 0.35f * rng.uni(); }
            const float target = ist[0] > 0 ? st[4] : 1.0f;
            if (ist[0] > 0) --ist[0];
            st[3] += (target - st[3]) * aGain;
            if (st[3] <= 0.0f && ist[0] <= 0) st[3] = 1.0f;
            if (event (k (4) * 40.0f)) { st[10] = 0.04f + 0.15f * k (4) * rng.uni();  st[11] = noise(); }
            const float crack = click (10, 0.6f);
            const float level = st[3] * (1.0f - k (0) * 0.25f * (0.5f + 0.5f * std::sin (dsp::twoPi * (float) dst[2] + walk)));
            for (int ch = 0; ch < 2; ++ch)
            {
                float* x = ch == 0 ? L : R;
                big[(size_t) ch].push (x[i]);
                float y = big[(size_t) ch].read (d + (ch == 1 ? msToSamples (0.12f) * k (0) : 0.0f));
                y = dsp::fastTanh (y * drive) / drive * (1.0f + 0.3f * k (0));
                auto& a = svf[(size_t) ch];  a.run (y);  auto& b = svf[(size_t) (ch + 2)];  b.run (a.lp);
                x[i] = b.lp * level + crack;
            }
        }
    }

    static float rpmHz (int i)                       { return i == 1 ? 0.75f : i == 2 ? 1.3f : 0.5556f; }

    void warpedVinyl (float* L, float* R, int n)
    {
        const float fr = rpmHz (c (1));
        const float wear = k (5);
        for (int ch = 0; ch < 2; ++ch) { bq[(size_t) ch].highPass (sr, 30.0 + 120.0 * wear);  bq[(size_t) (ch + 2)].lowPass (sr, 18000.0 * (1.0f - 0.72f * wear), 0.65); }
        op[0].set (sr, 25.0);  op[1].set (sr, 2500.0);
        for (int i = 0; i < n; ++i)
        {
            dst[0] += fr / sr;  dst[0] -= std::floor (dst[0]);
            const float ph = dsp::twoPi * (float) dst[0];
            const float d = (0.006f + k (0) * 0.0028f * (std::sin (ph) + 0.3f * std::sin (2.0f * ph + 1.0f))) * (float) sr;
            if (event (k (2) * 10.0f)) { st[10] = 0.08f + 0.45f * rng.uni() * k (2);  st[11] = noise(); }
            if (event (k (3) * 500.0f)) { st[12] = 0.004f + 0.04f * rng.uni() * k (3);  st[13] = noise(); }
            const float clicks = click (10, 0.55f) + op[1].hp (click (12, 0.3f));
            const float rumble = op[0].lp (noise()) * k (4) * 0.35f + k (4) * 0.01f * std::sin (ph * 30.0f);
            for (int ch = 0; ch < 2; ++ch)
            {
                float* x = ch == 0 ? L : R;
                big[(size_t) ch].push (x[i]);
                float y = big[(size_t) ch].read (d);
                y = bq[(size_t) (ch + 2)].run (bq[(size_t) ch].run (dsp::fastTanh (y * (1.0f + wear)) / (1.0f + 0.6f * wear)));
                x[i] = y + clicks * (ch == 0 ? 1.0f : 0.92f) + rumble;
            }
            stereoWidth (L[i], R[i], 1.0f - 0.6f * wear);
        }
    }

    void scratched (float* L, float* R, int n)
    {
        const float period = (float) sr / rpmHz (c (1));
        for (int ch = 0; ch < 2; ++ch) { setTone (k (4), op[(size_t) ch], op[(size_t) (ch + 2)]);  bq[(size_t) ch].lowPass (sr, 16000.0 * (1.0f - 0.6f * k (5)), 0.65); }
        svf[0].set (sr, 1400.0, 1.6);  op[4].set (sr, 3000.0);
        const float fadeLen = msToSamples (3.0f);
        for (int i = 0; i < n; ++i)
        {
            big[0].push (L[i]);  big[1].push (R[i]);
            st[0] += 1.0f;
            if (st[0] >= period)
            {
                st[0] -= period;
                st[10] = 0.7f * k (0);  st[11] = 1.0f;  st[14] = 0.5f * k (0);  dst[3] = 0.0;       // the click and its thump
                // a locked groove: jump back one turn (as long as the memory lasts)
                st[2] = st[1];
                if (rng.chance (k (2)) && st[1] + 2.0f * period < (float) big[0].size() - 64.0f) st[1] += period; else st[1] = 0.0f;
                st[3] = 0.0f;
            }
            st[3] = std::min (1.0f, st[3] + 1.0f / fadeLen);
            dst[3] += 55.0 / sr;
            const float thump = st[14] * std::sin (dsp::twoPi * (float) dst[3]);
            st[14] *= 0.998f;
            svf[0].run (click (10, 0.82f));
            const float clk = svf[0].bp * 2.0f + thump;
            const float surface = op[4].hp (noise()) * k (3) * 0.03f;
            for (int ch = 0; ch < 2; ++ch)
            {
                float* x = ch == 0 ? L : R;
                const float now = st[1] > 0.0f ? big[(size_t) ch].read (st[1]) : x[i];
                const float before = st[2] > 0.0f ? big[(size_t) ch].read (st[2]) : x[i];
                float y = before + (now - before) * st[3];
                tone (k (4), y, op[(size_t) ch], op[(size_t) (ch + 2)]);
                x[i] = bq[(size_t) ch].run (y) + clk + surface;
            }
        }
    }

    void vhs (float* L, float* R, int n)
    {
        const float wear = k (0);
        for (int ch = 0; ch < 2; ++ch) { svf[(size_t) ch].set (sr, 14000.0 * (1.0f - 0.72f * wear), 0.7);  svf[(size_t) (ch + 2)].set (sr, 14000.0 * (1.0f - 0.72f * wear), 0.7); }
        svf[4].set (sr, 1500.0, 1.2);  op[0].set (sr, 3000.0);
        const float sq = 1.0f + 3.0f * k (5);
        for (int i = 0; i < n; ++i)
        {
            dst[0] += 0.3 / sr;  dst[1] += 4.0 / sr;  dst[2] += 59.94 / sr;  dst[2] -= std::floor (dst[2]);
            const float d = (0.004f + k (4) * (0.0008f * std::sin (dsp::twoPi * (float) dst[0]) + 0.0002f * std::sin (dsp::twoPi * (float) dst[1]))) * (float) sr;
            if (ist[0] <= 0 && event (k (1) * k (1) * 1.2f)) ist[0] = (int) msToSamples (30.0f + 170.0f * rng.uni());
            const bool tracking = ist[0] > 0;
            if (tracking) --ist[0];
            st[0] += ((tracking ? 0.3f : 1.0f) - st[0]) * 0.01f;
            svf[4].run (dst[2] < 0.02 ? 1.0f : 0.0f);
            const float head = svf[4].bp * k (3) * 0.06f;
            const float hiss = op[0].hp (noise()) * (k (2) * 0.03f + (tracking ? 0.12f * k (1) : 0.0f));
            for (int ch = 0; ch < 2; ++ch)
            {
                float* x = ch == 0 ? L : R;
                big[(size_t) ch].push (x[i]);
                float y = big[(size_t) ch].read (d + (tracking ? noise() * msToSamples (0.3f) : 0.0f));
                y = dsp::fastTanh (y * sq) / sq * (1.0f + 0.4f * k (5));
                auto& a = svf[(size_t) ch];  a.run (y);  auto& b = svf[(size_t) (ch + 2)];  b.run (a.lp);
                x[i] = b.lp * st[0] + hiss + head;
            }
        }
    }

    void answering (float* L, float* R, int n)
    {
        for (int ch = 0; ch < 2; ++ch) { bq[(size_t) ch].highPass (sr, 320.0);  svf[(size_t) ch].set (sr, k (5) * (1.0f - 0.3f * k (0)), 0.8);  svf[(size_t) (ch + 2)].set (sr, k (5) * (1.0f - 0.3f * k (0)), 0.8); }
        fol[0].set (sr, 3.0, 120.0);  op[0].set (sr, 2500.0);
        const float window = msToSamples (40.0f);
        for (int i = 0; i < n; ++i)
        {
            dst[0] += 0.8 / sr;  dst[1] += 6.0 / sr;
            const float ratio = (1.0f + k (1) / 100.0f) * (1.0f + k (4) * (0.006f * std::sin (dsp::twoPi * (float) dst[0]) + 0.002f * std::sin (dsp::twoPi * (float) dst[1])));
            const float env = fol[0].run (0.5f * (L[i] + R[i]));
            const float squash = 1.0f / (1.0f + k (3) * 10.0f * env) * (1.0f + k (3) * 1.5f);
            const float hiss = op[0].hp (noise()) * k (2) * 0.02f;
            for (int ch = 0; ch < 2; ++ch)
            {
                float* x = ch == 0 ? L : R;
                float y = sh[(size_t) ch].run (x[i], ratio, window);
                y = bq[(size_t) ch].run (y) * squash;
                y = dsp::fastTanh (y * (1.0f + 2.0f * k (0)));
                auto& a = svf[(size_t) ch];  a.run (y);  auto& b = svf[(size_t) (ch + 2)];  b.run (a.lp);
                x[i] = b.lp + hiss;
            }
        }
    }

    void brownout (float* L, float* R, int n)
    {
        // st[0]: the motor's speed; ist[0]: 0 running, 1 falling, 2 holding, 3 coming back
        const float minSpeed = 1.0f - 0.9f * k (1);
        const float fall = 1.0f / std::max (1.0f, k (2) * (float) sr), rise = 1.0f / std::max (1.0f, k (3) * (float) sr);
        if (dst[0] < 0.5) { st[0] = 1.0f;  dst[0] = 1.0;  dst[1] = 0.0; }
        for (int i = 0; i < n; ++i)
        {
            big[0].push (L[i]);  big[1].push (R[i]);
            dst[1] += 1.0;                                                         // where the writing is, counted
            switch (ist[0])
            {
                case 0:  if (event (k (0) * k (0) * 0.6f)) ist[0] = 1;  break;
                case 1:  st[0] -= (1.0f - minSpeed) * fall;  if (st[0] <= minSpeed) { st[0] = minSpeed;  ist[0] = 2;  ist[1] = (int) msToSamples (100.0f + 400.0f * rng.uni()); }  break;
                case 2:  if (--ist[1] <= 0) ist[0] = 3;  break;
                default: st[0] += (1.0f - minSpeed) * rise;  if (st[0] >= 1.0f) { st[0] = 1.0f;  ist[0] = 0; }  break;
            }
            // behind: how far the reading has fallen behind the writing; it catches up a little faster than normal speed afterwards
            float speed = st[0];
            if (ist[0] == 0 && st[1] > 1.0f) speed = 1.0f + std::min (0.35f, st[1] / (0.4f * (float) sr));
            st[1] = std::clamp (st[1] + 1.0f - speed, 0.0f, 2.8f * (float) sr);
            const float hum = k (4) * (1.0f - st[0]) * 0.12f * std::sin (dsp::twoPi * (float) std::fmod (dst[1] * 60.0 / sr, 1.0));
            const float dim = 1.0f - k (5) * (1.0f - st[0]);
            if (st[1] < 1.5f) { L[i] = L[i] * dim + hum;  R[i] = R[i] * dim + hum;  continue; }
            L[i] = big[0].read (st[1]) * dim + hum;  R[i] = big[1].read (st[1]) * dim + hum;
        }
    }

    // =============================================== defects: digital =================================================================
    void skippingCd (float* L, float* R, int n)
    {
        // dst[0]: the loop's start (absolute), dst[1]: where the reading is, ist[0]: repeats left, ist[1]: silent samples left
        const float edge = msToSamples (2.0f);
        const float steps = std::pow (2.0f, 16.0f - 10.0f * k (5));
        for (int i = 0; i < n; ++i)
        {
            big[0].push (L[i]);  big[1].push (R[i]);
            const double w = (double) big[0].w;
            if (ist[1] > 0) { --ist[1];  L[i] = R[i] = 0.0f;  continue; }
            if (ist[0] <= 0 && event (k (0) * k (0) * 2.5f))
            {
                st[0] = std::max (64.0f, msToSamples (k (1)) * (0.6f + 0.8f * rng.uni()));
                ist[0] = 1 + (int) (k (2) * rng.uni() * 14.0f);
                dst[0] = w - st[0] - 1.0;  dst[1] = dst[0];
                st[10] = 0.3f * k (3);  st[11] = noise();
            }
            if (ist[0] <= 0) continue;
            const double into = dst[1] - dst[0];
            const float g = std::min (1.0f, (float) std::min (into, (double) st[0] - into) / edge);
            float l = big[0].readAt (dst[1]) * g, r = big[1].readAt (dst[1]) * g;
            if (k (5) > 0.01f) { l = std::round (l * steps) / steps;  r = std::round (r * steps) / steps; }
            dst[1] += 1.0;
            if (dst[1] >= dst[0] + st[0])
            {
                dst[1] = dst[0];
                st[10] = 0.3f * k (3) * rng.uni();  st[11] = noise();
                if (--ist[0] <= 0 && rng.chance (k (4))) ist[1] = (int) msToSamples (30.0f + 170.0f * rng.uni());
            }
            const float err = click (10, 0.7f);
            L[i] = l + err;  R[i] = r + err;
        }
    }

    void corruption (float* L, float* R, int n)
    {
        const float pFlip = std::pow (k (0) * k (1), 2.0f) * 0.004f;
        for (int i = 0; i < n; ++i)
        {
            big[0].push (L[i]);  big[1].push (R[i]);
            if (ist[0] <= 0 && event (k (0) * k (0) * 5.0f))
            {
                ist[0] = std::max (16, (int) (msToSamples (k (2)) * (0.5f + rng.uni())));
                const float r = rng.uni() * (0.3f + k (3) + k (4) + k (5));
                ist[1] = r < k (3) ? 1 : r < k (3) + k (4) ? 2 : r < k (3) + k (4) + k (5) ? 3 : 0;      // 1 repeat, 2 noise, 3 reversed, 0 zeros
                st[0] = (float) ist[0] * (1.0f + (float) (int) (rng.uni() * 3.0f));                        // how far back a repeat reads
                st[1] = 0.0f;
            }
            if (ist[0] > 0)
            {
                --ist[0];  st[1] += 1.0f;
                switch (ist[1])
                {
                    case 1:  L[i] = big[0].read (st[0]);  R[i] = big[1].read (st[0]);  break;
                    case 2:  L[i] = noise() * 0.25f;  R[i] = noise() * 0.25f;  break;
                    case 3:  L[i] = big[0].read (2.0f * st[1]);  R[i] = big[1].read (2.0f * st[1]);  break;
                    default: L[i] = R[i] = 0.0f;  break;
                }
            }
            for (int ch = 0; ch < 2; ++ch)
            {
                float* x = ch == 0 ? L : R;
                if (rng.uni() < pFlip)
                {
                    int v = (int) std::lround (std::clamp (x[i], -1.0f, 1.0f) * 32767.0f);
                    const int bit = (int) (std::pow (rng.uni(), 1.6f) * 15.0f);
                    v ^= (1 << bit);
                    x[i] = (float) (int16_t) v / 32768.0f;
                }
            }
        }
    }

    void underrun (float* L, float* R, int n)
    {
        // the computer falls behind: the last buffer it had plays round and round (dst[0]: that buffer's start), or a spike goes silent
        static const int sizes[6] = { 64, 128, 256, 512, 1024, 2048 };
        const int B = sizes[std::clamp (c (1), 0, 5)];
        for (int i = 0; i < n; ++i)
        {
            big[0].push (L[i]);  big[1].push (R[i]);
            if (ist[0] <= 0)
            {
                if (event (k (0) * k (0) * 6.0f)) { ist[0] = B * (1 + (int) (k (2) * rng.uni() * 24.0f));  ist[2] = 0; }
                else if (event (k (4) * k (4) * 0.25f)) { ist[0] = (int) msToSamples (100.0f + 300.0f * rng.uni());  ist[2] = rng.chance (0.5f) ? 1 : 0; }
                if (ist[0] > 0) { dst[0] = (double) big[0].w - B - 1;  ist[1] = 0;  st[0] = 0.25f * k (3);  st[1] = noise(); }
            }
            if (ist[0] <= 0) continue;
            --ist[0];
            if (ist[1] == 0 && ist[2] == 0) { st[0] = 0.25f * k (3) * rng.uni();  st[1] = noise(); }
            const float clk = click (0, 0.5f);
            const double pos = dst[0] + ist[1];
            ist[1] = (ist[1] + 1) % B;
            if (ist[2] == 1) { L[i] = clk;  R[i] = clk;  continue; }
            L[i] = big[0].readAt (pos) + clk;  R[i] = big[1].readAt (pos) + clk;
        }
    }

    void lowBitrate (float* L, float* R, int n)
    {
        const float kbps = k (0);
        const float fc = std::clamp (1500.0f + kbps * 110.0f, 2000.0f, std::min (19500.0f, 0.45f * (float) sr));
        const float q = std::clamp ((160.0f - kbps) / 150.0f, 0.0f, 1.0f);
        for (int ch = 0; ch < 2; ++ch) { svf[(size_t) ch].set (sr, fc, 0.6);  svf[(size_t) (ch + 2)].set (sr, fc, 0.9); }
        constexpr int bands = 12;
        for (int b = 0; b < bands; ++b)
        {
            const float f = 150.0f * std::pow (fc * 0.95f / 150.0f, (float) b / (float) (bands - 1));
            svf[(size_t) (4 + b)].set (sr, f, 2.2);  svf[(size_t) (16 + b)].set (sr, f, 2.2);
        }
        const int frame = 1152;
        const float a = dsp::smoothCoef (sr, 4.0);
        if (ist[1] == 0) { ist[1] = 1;  for (int b = 0; b < bands; ++b) { st[(size_t) b] = 1.0f;  st[(size_t) (20 + b)] = 1.0f; } }
        for (int i = 0; i < n; ++i)
        {
            float l = L[i], r = R[i];
            // joint stereo: a lower bitrate keeps less of the sides
            const float m = 0.5f * (l + r), s = 0.5f * (l - r) * (1.0f - k (2) * q * 0.95f);
            l = m + s;  r = m - s;
            float outL, outR;
            { auto& x = svf[0];  x.run (l);  auto& y = svf[2];  y.run (x.lp);  outL = y.lp; }
            { auto& x = svf[1];  x.run (r);  auto& y = svf[3];  y.run (x.lp);  outR = y.lp; }
            for (int b = 0; b < bands; ++b)
            {
                auto& bl = svf[(size_t) (4 + b)];  auto& br = svf[(size_t) (16 + b)];
                bl.run (l);  br.run (r);
                const float bpl = bl.bpNorm() * 0.5f, bpr = br.bpNorm() * 0.5f;
                st[(size_t) (40 + b)] += bpl * bpl + bpr * bpr;                     // this frame's energy, band by band
                st[(size_t) (b)] += (st[(size_t) (20 + b)] - st[(size_t) b]) * a;  // the band's gain, gliding
                outL += (st[(size_t) b] - 1.0f) * bpl;  outR += (st[(size_t) b] - 1.0f) * bpr;
            }
            if (++ist[0] >= frame)
            {
                ist[0] = 0;
                float top = 1.0e-12f;
                for (int b = 0; b < bands; ++b) top = std::max (top, st[(size_t) (40 + b)]);
                const float thrDb = -70.0f + 52.0f * q * (0.4f + 0.6f * k (1));
                for (int b = 0; b < bands; ++b)
                {
                    const float db = 10.0f * std::log10 (st[(size_t) (40 + b)] / top + 1.0e-12f);
                    bool keep = db > thrDb;
                    if (rng.chance (q * k (1) * 0.25f)) keep = ! keep && db > thrDb - 12.0f;
                    float g = keep ? 1.0f : 0.0f;
                    if (keep && k (3) > 0.01f) g *= dsp::dbToGain (rng.bi() * 4.0f * k (3) * q);
                    st[(size_t) (20 + b)] = q < 0.02f ? 1.0f : g;
                    st[(size_t) (40 + b)] = 0.0f;
                }
            }
            L[i] = outL;  R[i] = outR;
        }
    }

    void badStream (float* L, float* R, int n)
    {
        static const float qualityHz[3] = { 20000.0f, 8000.0f, 3500.0f };
        if (st[5] <= 0.0f) st[5] = qualityHz[0];
        if (ist[3] <= 0 && event (k (2) * 0.25f)) { ist[2] = 1 + (int) (rng.uni() * 2.0f);  ist[3] = (int) ((2.0f + 4.0f * rng.uni()) * (float) sr); }
        if (ist[3] > 0) { ist[3] -= n;  if (ist[3] <= 0) ist[2] = 0; }
        st[5] += (qualityHz[std::clamp (ist[2], 0, 2)] - st[5]) * 0.5f;
        for (int ch = 0; ch < 2; ++ch) { svf[(size_t) ch].set (sr, std::min (st[5], 0.45f * (float) sr), 0.7);  svf[(size_t) (ch + 2)].set (sr, std::min (st[5], 0.45f * (float) sr), 0.7); }
        const float mono = ist[2] > 0 ? 1.0f : 0.0f;
        for (int i = 0; i < n; ++i)
        {
            if (ist[0] <= 0 && event (k (0) * k (0) * 0.35f)) ist[0] = (int) (k (1) * (0.5f + rng.uni()) * (float) sr);
            const bool stalled = ist[0] > 0;
            if (stalled && --ist[0] == 0) { ist[1] = (int) msToSamples (25.0f);  dst[0] = 0.0; }
            st[0] += ((stalled ? 0.0f : 1.0f) - st[0]) * 0.01f;
            float chirp = 0.0f;
            if (ist[1] > 0)
            {
                --ist[1];
                dst[0] += (2500.0 - 1500.0 * (1.0 - ist[1] / std::max (1.0, (double) msToSamples (25.0f)))) / sr;
                chirp = k (3) * 0.15f * (std::sin (dsp::twoPi * (float) dst[0]) > 0.0f ? 1.0f : -1.0f) * ((ist[1] / 64) % 2 == 0 ? 1.0f : 0.3f);
            }
            float l = L[i], r = R[i];
            if (mono > 0.0f) { l = r = 0.5f * (l + r); }
            { auto& a = svf[0];  a.run (l);  auto& b = svf[2];  b.run (a.lp);  l = b.lp; }
            { auto& a = svf[1];  a.run (r);  auto& b = svf[3];  b.run (a.lp);  r = b.lp; }
            L[i] = l * st[0] + chirp;  R[i] = r * st[0] + chirp;
        }
    }

    void bluetooth (float* L, float* R, int n)
    {
        const int frame = std::max (64, (int) msToSamples (10.0f));
        const float steps = std::pow (2.0f, 16.0f - 8.0f * k (3));
        for (int ch = 0; ch < 2; ++ch) svf[(size_t) ch].set (sr, 16000.0 * (1.0f - 0.55f * k (3)), 0.7);
        svf[2].set (sr, 2500.0, 1.5);
        for (int i = 0; i < n; ++i)
        {
            big[0].push (L[i]);  big[1].push (R[i]);
            if (++ist[0] >= frame)
            {
                ist[0] = 0;
                const bool lost = rng.chance (k (0) * k (0) * 0.3f + (ist[1] > 0 ? 0.35f : 0.0f) * k (0));
                if (lost) { ist[1] = std::min (ist[1] + 1, 30);  if (ist[1] == 1) { ist[3] = (int) msToSamples (15.0f);  dst[1] = 0.0; } } else ist[1] = 0;
                if (ist[4] <= 0 && event (k (1) * 2.5f * (float) frame)) ist[4] = (int) msToSamples (50.0f);
                if (ist[5] <= 0 && rng.chance (k (2) * 0.02f)) ist[5] = (int) ((0.5f + rng.uni()) * (float) sr);
            }
            float l, r;
            if (ist[1] > 0)
            {
                // concealment: the last good frame again, fading, with a metallic ring
                const float g = std::pow (0.6f, (float) ist[1]);
                dst[2] += 600.0 / sr;
                const float ring = 0.5f + 0.5f * std::sin (dsp::twoPi * (float) dst[2]);
                l = big[0].tap (frame * ist[1] + ist[0] % frame) * g * ring;  r = big[1].tap (frame * ist[1] + ist[0] % frame) * g * ring;
            }
            else { l = L[i];  r = R[i]; }
            l = std::round (l * steps) / steps;  r = std::round (r * steps) / steps;
            svf[0].run (l);  svf[1].run (r);
            l = svf[0].lp;  r = svf[1].lp;
            float add = 0.0f;
            if (ist[3] > 0) { --ist[3];  dst[1] += (3000.0 - 2500.0 * (1.0 - ist[3] / std::max (1.0, (double) msToSamples (15.0f)))) / sr;  add += k (4) * 0.08f * std::sin (dsp::twoPi * (float) dst[1]); }
            if (ist[4] > 0) { --ist[4];  if (rng.chance (0.02f)) { st[10] = 0.1f * k (1);  st[11] = noise(); } }
            add += click (10, 0.6f);
            if (ist[5] > 0)
            {
                --ist[5];
                dst[3] += 216.7 / sr;  dst[3] -= std::floor (dst[3]);
                svf[2].run (dst[3] < 0.125 ? 1.0f : -0.14f);
                add += svf[2].bp * k (2) * 0.12f;
            }
            L[i] = l + add;  R[i] = r + add;
        }
    }

    void clockJitter (float* L, float* R, int n)
    {
        op[0].set (sr, k (3));
        for (int i = 0; i < n; ++i)
        {
            dst[0] += 0.05 / sr;
            if (event (k (1) * k (1) * 4.0f)) st[1] += (rng.chance (0.5f) ? 1.0f : -1.0f) * (1.0f + rng.uni() * 63.0f);
            st[1] = std::clamp (st[1], -150.0f, 150.0f);
            st[1] *= 0.99999f;
            const float slow = op[0].lp (noise()) * k (0) * msToSamples (0.6f) * 3.0f;
            const float fast = noise() * k (0) * 0.8f;
            const float drift = k (2) * msToSamples (2.0f) * std::sin (dsp::twoPi * (float) dst[0]);
            const float d = msToSamples (6.0f) + slow + fast + drift + st[1];
            big[0].push (L[i]);  big[1].push (R[i]);
            L[i] = big[0].read (d);  R[i] = big[1].read (d);
        }
    }

    void circuitBent (float* L, float* R, int n)
    {
        // a new state every so often: a pitch, a sample rate, a bit mask
        st[0] -= (float) n;
        if (st[0] <= 0.0f)
        {
            st[0] = (float) sr / k (2) * (1.0f + k (1) * (rng.uni() * 1.6f - 0.6f));
            if (rng.chance (0.3f + 0.7f * k (0)))
            {
                float semis = 0.0f;
                if (rng.chance (k (4))) semis += 12.0f * (float) (int) (rng.bi() * 2.0f);
                semis += rng.bi() * 12.0f * k (1);
                st[1] = std::pow (2.0f, semis / 12.0f);
                st[2] = (float) sr / (1.0f + std::floor (rng.uni() * 40.0f * k (3)));
                ist[0] = rng.chance (k (5)) ? (int) (rng.next() | 0xF000u) & ~((1 << (int) (rng.uni() * 10.0f * k (5) + 2.0f)) - 1) : 0;
            }
            else { st[1] = 1.0f;  st[2] = (float) sr;  ist[0] = 0; }
        }
        if (st[1] <= 0.0f) { st[1] = 1.0f;  st[2] = (float) sr; }
        const float window = msToSamples (30.0f);
        for (int i = 0; i < n; ++i)
        {
            float y[2];
            for (int ch = 0; ch < 2; ++ch) y[ch] = sh[(size_t) ch].run ((ch == 0 ? L : R)[i], st[1], window);
            st[3] += st[2] / (float) sr;
            if (st[3] >= 1.0f) { st[3] -= std::floor (st[3]);  st[4] = y[0];  st[5] = y[1]; }
            for (int ch = 0; ch < 2; ++ch)
            {
                float v = st[(size_t) (4 + ch)];
                if (ist[0] != 0)
                {
                    int s = (int) std::lround (std::clamp (v, -1.0f, 1.0f) * 32767.0f);
                    s &= (int) ((uint32_t) ist[0] | 0xFFFF0000u);
                    v = (float) s / 32768.0f;
                }
                (ch == 0 ? L : R)[i] = v;
            }
        }
    }

    // =============================================== defects: electrical ==============================================================
    void battery (float* L, float* R, int n)
    {
        const float starve = 1.0f - k (0);
        fol[0].set (sr, 2.0, 80.0);
        const float gain = 1.0f + 10.0f * starve, level = dsp::dbToGain (k (4));
        for (int ch = 0; ch < 2; ++ch) { setTone (k (3), op[(size_t) ch], op[(size_t) (ch + 2)]);  op[(size_t) (ch + 4)].set (sr, 12.0); }
        const float thr = 0.01f + 0.2f * starve * k (2);
        const float a = dsp::smoothCoef (sr, 0.6);
        for (int i = 0; i < n; ++i)
        {
            const float env = fol[0].run (std::max (std::abs (L[i]), std::abs (R[i])));
            const float rail = std::max (0.05f, 1.0f - k (1) * starve * std::min (0.9f, env * 3.0f));
            // the sputter: below the threshold the sound chops in and out
            if (--ist[0] <= 0)
            {
                ist[0] = (int) msToSamples (2.0f + 13.0f * rng.uni());
                const float pOn = env >= thr ? 1.0f : std::pow (env / thr, 1.5f);
                st[0] = (k (2) * starve > 0.01f && ! rng.chance (pOn)) ? 0.0f : 1.0f;
            }
            st[1] += (st[0] - st[1]) * a;
            for (int ch = 0; ch < 2; ++ch)
            {
                float* x = ch == 0 ? L : R;
                float y = x[i] * gain + 0.15f * starve;
                const float pos = rail, neg = rail * (0.6f - 0.3f * starve);
                y = y > 0.0f ? pos * dsp::fastTanh (y / pos) : neg * dsp::fastTanh (y / neg);
                y = op[(size_t) (ch + 4)].hp (y);
                tone (k (3), y, op[(size_t) ch], op[(size_t) (ch + 2)]);
                x[i] = y * st[1] * level / (1.0f + 1.5f * starve) * 1.2f;
            }
        }
    }

    void badCable (float* L, float* R, int n)
    {
        svf[0].set (sr, 2000.0, 0.8);
        op[0].set (sr, 3.0);
        const float aCut = dsp::smoothCoef (sr, 0.3);
        for (int i = 0; i < n; ++i)
        {
            // how much the plug is moving right now
            if (--ist[0] <= 0) { ist[0] = (int) msToSamples (50.0f + 250.0f * rng.uni());  st[0] = rng.uni(); }
            const float move = op[0].lp (st[0]) * k (0);
            const float env = std::max (std::abs (L[i]), std::abs (R[i]));
            if (event (k (1) * move * 260.0f * (1.0f + env * 4.0f))) { st[10] = (0.03f + 0.3f * rng.uni()) * k (1);  st[11] = noise(); }
            svf[0].run (click (10, 0.5f));
            const float crackle = svf[0].hp * 2.0f;
            if (ist[1] <= 0 && event (k (2) * move * 7.0f)) { ist[1] = (int) msToSamples (5.0f + 195.0f * rng.uni());  ist[2] = rng.chance (k (4)) ? (rng.chance (0.5f) ? 1 : 2) : 0; }
            const bool cut = ist[1] > 0;
            if (cut) --ist[1];
            st[1] += ((cut && ist[2] != 2 ? 0.0f : 1.0f) - st[1]) * aCut;                // left
            st[2] += ((cut && ist[2] != 1 ? 0.0f : 1.0f) - st[2]) * aCut;                // right
            dst[0] += 60.0 / sr;  dst[0] -= std::floor (dst[0]);
            const float buzz = (dst[0] < 0.5 ? 1.0f : -1.0f) * 0.5f + std::sin (dsp::twoPi * (float) dst[0]);
            const float hum = buzz * k (3) * (cut ? 0.12f : 0.03f * move);
            L[i] = L[i] * st[1] + crackle + hum;  R[i] = R[i] * st[2] + crackle * 0.9f + hum;
        }
    }

    void groundLoop (float* L, float* R, int n)
    {
        const double f = c (1) == 0 ? 50.0 : 60.0;
        fol[0].set (sr, 5.0, 200.0);  op[0].set (sr, 0.3);  bq[0].highPass (sr, 300.0);
        float w[8], total = 0.0f;
        for (int h = 0; h < 8; ++h) { w[h] = 1.0f / std::pow ((float) (h + 1), 2.2f - 1.8f * k (3));  total += w[h]; }
        for (int i = 0; i < n; ++i)
        {
            dst[0] += f / sr;  dst[0] -= std::floor (dst[0]);
            const float p = dsp::twoPi * (float) dst[0];
            float hum = 0.0f;
            for (int h = 0; h < 8; ++h) hum += w[h] * std::sin (p * (float) (h + 1) + 0.3f * (float) h);
            hum /= total;
            const float buzz = bq[0].run (std::pow (std::abs (std::sin (p)), 24.0f) - 0.16f) * 2.5f;
            const float env = fol[0].run (std::max (std::abs (L[i]), std::abs (R[i])));
            float level = (k (0) * hum + k (2) * buzz) * 0.07f;
            level *= (1.0f - k (4)) + k (4) * std::min (2.0f, env * 5.0f);
            level *= 1.0f + k (5) * (0.8f * op[0].lp (noise() * 4.0f));
            L[i] += level;  R[i] += level * 0.94f;
        }
    }

    void capacitor (float* L, float* R, int n)
    {
        fol[0].set (sr, 2.0, 100.0);
        for (int ch = 0; ch < 2; ++ch) bq[(size_t) ch].highPass (sr, 20.0 + 380.0 * k (4));
        op[0].set (sr, 0.2);
        for (int i = 0; i < n; ++i)
        {
            if (--ist[0] <= 0) { ist[0] = (int) ((0.2f + 1.8f * rng.uni()) * (float) sr);  st[0] = 9000.0f + 5000.0f * rng.uni(); }
            const float env = fol[0].run (std::max (std::abs (L[i]), std::abs (R[i])));
            dst[0] += std::min (st[0], 0.45f * (float) sr) / sr;  dst[0] -= std::floor (dst[0]);
            const float whine = std::sin (dsp::twoPi * (float) dst[0]) * k (0) * 0.012f * (0.3f + env * 3.0f);
            dst[1] += k (2) / sr;
            if (dst[1] >= 1.0) { dst[1] -= 1.0;  st[3] = 0.35f * k (1);  dst[2] = 0.0; }
            const float boat = 0.5f + 0.5f * std::sin (dsp::twoPi * (float) dst[1]);
            const float am = 1.0f - k (1) * 0.65f * boat * boat;
            dst[2] += 42.0 / sr;
            const float thump = st[3] * std::sin (dsp::twoPi * (float) dst[2]);
            st[3] *= 0.9993f;
            if (event (k (3) * 25.0f)) { st[10] = 0.1f + 0.3f * rng.uni() * k (3);  st[11] = noise(); }
            const float pop = click (10, 0.7f);
            const float bias = k (4) * 0.35f * op[0].lp (noise() * 6.0f);
            for (int ch = 0; ch < 2; ++ch)
            {
                float* x = ch == 0 ? L : R;
                float y = bq[(size_t) ch].run (x[i]) * am;
                y = dsp::fastTanh (y + bias) - dsp::fastTanh (bias);
                x[i] = y + whine + thump + pop;
            }
        }
    }

    void failingTube (float* L, float* R, int n)
    {
        const float fail = k (0);
        svf[0].set (sr, k (2), 40.0);
        fol[0].set (sr, 0.5, 20.0);  fol[1].set (sr, 10.0, 20.0);
        op[0].set (sr, 0.6);
        for (int i = 0; i < n; ++i)
        {
            const float x = std::max (std::abs (L[i]), std::abs (R[i]));
            const float fast = fol[0].run (x), slow = fol[1].run (x);
            float excite = fast > slow * 1.8f + 0.01f ? (fast - slow) * 3.0f : 0.0f;
            if (event (fail * k (3) * 35.0f)) { st[10] = (0.05f + 0.3f * rng.uni()) * k (3);  st[11] = noise();  excite += st[10]; }
            const float pop = click (10, 0.65f);
            svf[0].run (excite + pop * 0.5f);
            const float ring = svf[0].bp * k (1) * 0.8f;
            const float walk = std::clamp (op[0].lp (noise() * 5.0f) * 2.0f + 0.5f, 0.0f, 1.0f);
            const float level = 1.0f - k (4) * fail * walk * 0.85f;
            const float bias = 0.3f * fail * k (5) + 0.2f * walk * fail;
            const float drive = 1.0f + 8.0f * k (5) * (0.3f + fail);
            for (int ch = 0; ch < 2; ++ch)
            {
                float* xx = ch == 0 ? L : R;
                float y = (dsp::fastTanh (xx[i] * drive + bias) - dsp::fastTanh (bias)) / std::sqrt (drive) * 1.3f;
                xx[i] = y * level + ring + pop;
            }
        }
    }

    void overheat (float* L, float* R, int n)
    {
        for (int ch = 0; ch < 2; ++ch) bq[(size_t) ch].lowPass (sr, 16000.0 * std::pow (0.25f, std::min (1.0f, st[0])), 0.7);
        const float cool = 1.0f / (8.0f * (float) sr), drive0 = dsp::dbToGain (k (3));
        const float aGate = dsp::smoothCoef (sr, 3.0);
        for (int i = 0; i < n; ++i)
        {
            const float p = 0.5f * (L[i] * L[i] + R[i] * R[i]);
            float& temp = st[0];
            temp += k (0) * p * drive0 * drive0 * 0.5f / (float) sr * 8.0f - temp * cool;
            temp = std::max (0.0f, temp);
            if (ist[0] <= 0 && temp > 1.0f && k (2) > 0.01f) { ist[0] = (int) ((0.3f + 1.2f * k (2)) * (float) sr);  temp *= 0.4f;  st[10] = 0.3f;  st[11] = 1.0f; }
            const bool tripped = ist[0] > 0;
            if (tripped) --ist[0];
            st[1] += ((tripped ? 0.0f : 1.0f) - st[1]) * aGate;
            const float relay = click (10, 0.8f) * 0.5f;
            const float g = drive0 * (1.0f + 2.5f * std::min (1.5f, temp) * k (0));
            const float rail = std::max (0.2f, 1.0f - k (1) * std::min (1.0f, temp) * 0.7f);
            for (int ch = 0; ch < 2; ++ch)
            {
                float* x = ch == 0 ? L : R;
                const float y = rail * dsp::fastTanh (x[i] * g / rail) / std::sqrt (g) * 1.2f;
                x[i] = bq[(size_t) ch].run (y) * st[1] + relay;
            }
        }
    }

    void scratchyPot (float* L, float* R, int n)
    {
        const int pot = c (3);
        if (st[0] <= 0.0f && st[1] <= 0.0f) { st[0] = 0.8f;  st[1] = 0.8f; }
        st[2] -= (float) n;
        if (st[2] <= 0.0f) { st[2] = (float) sr / k (2);  if (rng.chance (k (1))) st[1] = 0.25f + 0.75f * rng.uni(); }
        const float speed = 1.0f / (0.25f * (float) sr);
        svf[0].set (sr, 2500.0, 0.8);
        for (int ch = 0; ch < 2; ++ch) op[(size_t) ch].set (sr, 400.0 * std::pow (45.0f, st[0]));
        for (int i = 0; i < n; ++i)
        {
            const float d = st[1] - st[0];
            const float stepV = std::clamp (d, -speed, speed);
            st[0] += stepV;
            const float moving = std::min (1.0f, std::abs (stepV) / speed);
            if (event (k (0) * moving * 3000.0f)) { st[10] = (0.02f + 0.2f * rng.uni()) * k (0);  st[11] = noise(); }
            svf[0].run (click (10, 0.5f));
            if (--ist[0] <= 0) { ist[0] = (int) msToSamples (1.0f + 4.0f * rng.uni());  st[3] = moving > 0.0f ? 1.0f - k (0) * rng.uni() * 0.85f : 1.0f; }
            st[4] += (st[3] - st[4]) * 0.05f;
            const float jitter = st[4], crackle = svf[0].bp * 2.0f;
            float l = L[i], r = R[i];
            if (pot == 0) { const float g = st[0] * st[0] * jitter * 1.4f;  l *= g;  r *= g; }
            else if (pot == 1) { l = op[0].lp (l) * jitter;  r = op[1].lp (r) * jitter; }
            else { const float a = st[0] * dsp::pi * 0.5f;  l *= std::cos (a) * 1.4142f * jitter;  r *= std::sin (a) * 1.4142f * jitter; }
            L[i] = l + crackle;  R[i] = r + crackle;
        }
    }

    void crosstalk (float* L, float* R, int n)
    {
        bq[0].highPass (sr, 400.0);  bq[1].highPass (sr, 400.0);
        const float d = std::max (2.0f, msToSamples (k (1)));
        if (--ist[0] <= 0 || st[0] <= 0.0f)
        {
            ist[0] = 1;
            st[0] = k (3) * (0.6f + 0.8f * rng.uni());  st[1] = k (3) * (1.5f + 1.5f * rng.uni());
        }
        op[0].set (sr, 5.0);
        for (int i = 0; i < n; ++i)
        {
            mid[0].push (L[i]);  mid[1].push (R[i]);
            // the ghost: noise through two moving formants, in syllables
            if (--ist[1] <= 0)
            {
                ist[1] = (int) ((0.12f + 0.15f * rng.uni()) * (float) sr);
                st[2] = k (3) * (0.5f + rng.uni());  st[3] = k (3) * (1.4f + 1.6f * rng.uni());  st[4] = rng.chance (0.8f) ? 1.0f : 0.0f;
            }
            st[0] += (st[2] - st[0]) * 0.001f;  st[1] += (st[3] - st[1]) * 0.001f;
            if ((ist[1] & 31) == 0) { svf[0].set (sr, st[0], 6.0);  svf[1].set (sr, st[1], 6.0); }
            const float syll = op[0].lp (st[4]);
            const float nz = noise();
            svf[0].run (nz);  svf[1].run (nz);
            const float ghost = (svf[0].bp + 0.6f * svf[1].bp) * syll * k (2) * 0.06f;
            dst[0] += 50.0 / sr;
            const float hum = std::sin (dsp::twoPi * (float) dst[0]) * k (4) * 0.04f;
            const float bl = bq[0].run (mid[1].read (d)) * k (0) * 0.5f, br = bq[1].run (mid[0].read (d * 1.1f)) * k (0) * 0.5f;
            L[i] += bl + ghost + hum;  R[i] += br + ghost * 0.8f + hum;
        }
    }

    // =============================================== defects: speakers & mics =========================================================
    void blown (float* L, float* R, int n)
    {
        const float size = k (2), dmg = k (0);
        for (int ch = 0; ch < 2; ++ch)
        {
            bq[(size_t) ch].lowPass (sr, size * 1.8f, 0.7);
            bq[(size_t) (ch + 2)].peak (sr, size, 2.0, 6.0);
            bq[(size_t) (ch + 4)].highPass (sr, size * 0.5f, 0.8);
            bq[(size_t) (ch + 6)].peak (sr, 1100.0, 3.0, -18.0 * k (4));
            bq[(size_t) (ch + 8)].peak (sr, 2700.0, 3.0, -15.0 * k (4));
            setTone (k (3), op[(size_t) ch], op[(size_t) (ch + 2)]);
            svf[(size_t) ch].set (sr, 2600.0, 1.5);
        }
        const float g = 1.0f + 25.0f * dmg;
        for (int i = 0; i < n; ++i)
            for (int ch = 0; ch < 2; ++ch)
            {
                float* x = ch == 0 ? L : R;
                const float low = bq[(size_t) ch].run (x[i]);
                const float hi = x[i] - low;
                const float v = low * g;
                const float fart = (v > 0.0f ? dsp::fastTanh (v) : std::max (v, -0.25f) * 2.0f) / std::sqrt (g) * 1.4f;
                auto& rs = svf[(size_t) ch];
                rs.run (noise() * std::abs (low) * 6.0f * (std::abs (low) > 0.04f ? 1.0f : 0.0f));
                float y = fart + hi + rs.bp * k (1) * 1.5f;
                y = bq[(size_t) (ch + 8)].run (bq[(size_t) (ch + 6)].run (bq[(size_t) (ch + 4)].run (bq[(size_t) (ch + 2)].run (y))));
                tone (k (3), y, op[(size_t) ch], op[(size_t) (ch + 2)]);
                x[i] = y;
            }
    }

    void bustedMic (float* L, float* R, int n)
    {
        const float dmg = k (0);
        for (int ch = 0; ch < 2; ++ch)
        {
            bq[(size_t) ch].lowShelf (sr, 150.0, 15.0 * k (3));
            bq[(size_t) (ch + 2)].highPass (sr, 60.0 + 400.0 * dmg);
            bq[(size_t) (ch + 4)].lowPass (sr, 16000.0 * (1.0f - 0.6f * dmg), 0.8);
        }
        op[0].set (sr, 120.0);  op[1].set (sr, 300.0);
        fol[0].set (sr, 0.3, 30.0);  fol[1].set (sr, 15.0, 60.0);
        const float drive = 1.0f + 10.0f * dmg * dmg;
        const float aCut = dsp::smoothCoef (sr, 0.4);
        for (int i = 0; i < n; ++i)
        {
            float add = 0.0f;
            if (ist[0] <= 0 && event (k (1) * 1.5f)) { ist[0] = (int) msToSamples (60.0f + 120.0f * rng.uni());  st[0] = (0.3f + 0.5f * rng.uni()) * k (1);  st[1] = 30.0f + 50.0f * rng.uni();  dst[0] = 0.0;  ist[1] = rng.chance (0.5f) ? 1 : 0; }
            if (ist[0] > 0)
            {
                --ist[0];
                dst[0] += st[1] / sr;
                add += ist[1] ? st[0] * std::sin (dsp::twoPi * (float) dst[0]) : op[1].lp (noise()) * st[0] * 1.5f;
                st[0] *= 0.9995f;
            }
            const float x = std::abs (0.5f * (L[i] + R[i]));
            const float fast = fol[0].run (x), slow = fol[1].run (x);
            if (ist[2] <= 0 && fast > slow * 3.0f + 0.02f && rng.chance (k (2) * 0.02f)) { ist[2] = (int) msToSamples (40.0f);  st[2] = 0.5f * k (2); }
            if (ist[2] > 0) { --ist[2];  add += op[0].lp (noise() * 3.0f) * st[2];  st[2] *= 0.9993f; }
            if (ist[3] <= 0 && event (k (4) * 3.0f)) ist[3] = (int) msToSamples (10.0f + 150.0f * rng.uni());
            const bool cut = ist[3] > 0;
            if (cut) --ist[3];
            st[3] += ((cut ? 0.0f : 1.0f) - st[3]) * aCut;
            for (int ch = 0; ch < 2; ++ch)
            {
                float* xx = ch == 0 ? L : R;
                float y = bq[(size_t) ch].run (xx[i]);
                y = dsp::fastTanh (y * drive) / std::sqrt (drive) * 1.2f;
                y = bq[(size_t) (ch + 4)].run (bq[(size_t) (ch + 2)].run (y));
                xx[i] = (y + add) * st[3];
            }
        }
    }

    void tinySpeaker (float* L, float* R, int n)
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            bq[(size_t) ch].highPass (sr, k (0), 0.9);  bq[(size_t) (ch + 2)].highPass (sr, k (0), 0.9);
            bq[(size_t) (ch + 4)].peak (sr, k (0) * 1.6f, 3.0, 12.0 * k (3));
            bq[(size_t) (ch + 6)].lowPass (sr, 9000.0, 0.7);
        }
        svf[0].set (sr, 3200.0, 2.0);
        fol[0].set (sr, 1.0, 40.0);
        const float g = 1.0f + 6.0f * k (2);
        for (int i = 0; i < n; ++i)
        {
            const float m = 0.5f * (L[i] + R[i]), s = 0.5f * (L[i] - R[i]) * 0.2f;
            const float env = fol[0].run (m);
            svf[0].run (noise() * std::max (0.0f, env - 0.15f) * 4.0f);
            const float rattle = svf[0].bp * k (1);
            float in[2] = { m + s, m - s };
            for (int ch = 0; ch < 2; ++ch)
            {
                float y = bq[(size_t) (ch + 2)].run (bq[(size_t) ch].run (in[ch]));
                y = bq[(size_t) (ch + 4)].run (y);
                y = dsp::softClip (y * g) / std::sqrt (g) * 1.6f;
                (ch == 0 ? L : R)[i] = bq[(size_t) (ch + 6)].run (y) + rattle;
            }
        }
    }

    void howl (float* L, float* R, int n)
    {
        op[0].set (sr, 0.4);
        const float wander = 1.0f + k (4) * 0.3f * op[0].lp (noise() * 8.0f);
        svf[0].set (sr, k (1) * wander, 2.0 + 30.0 * k (2));
        const float g = 0.45f + k (0) * 0.65f, d = msToSamples (k (3));
        for (int i = 0; i < n; ++i)
        {
            const float mono = 0.5f * (L[i] + R[i]);
            const float back = big[0].read (d);
            svf[0].run (back);
            const float loop = dsp::fastTanh (svf[0].bpNorm() * g * 1.6f) * 0.7f;
            const float y = mono + loop;
            big[0].push (y);
            L[i] += loop;  R[i] += loop;
        }
    }

    void springCrash (float* L, float* R, int n)
    {
        setupSprings (0.7f, k (3), 2100.0f);
        fol[0].set (sr, 0.3, 30.0);  fol[1].set (sr, 20.0, 80.0);
        const float thr = dsp::dbToGain (k (1));
        for (int i = 0; i < n; ++i)
        {
            const float x = std::max (std::abs (L[i]), std::abs (R[i]));
            const float fast = fol[0].run (x), slow = fol[1].run (x);
            const bool awake = ist[3] >= (int) msToSamples (60.0f);
            if (! awake) ++ist[3];
            if (awake && ist[0] <= 0 && fast > thr && fast > slow * 1.5f) { ist[0] = (int) msToSamples (120.0f);  st[0] = k (0);  ist[1] = (int) msToSamples (12.0f); }
            if (ist[0] > 0) --ist[0];
            float burst = 0.0f;
            if (ist[1] > 0) { --ist[1];  burst = noise() * st[0] * 0.8f; }
            const float in = 0.5f * (L[i] + R[i]) * 0.15f * k (0) + burst;
            const float a = springRun (0, in, k (2), 0.7f, 14, 0.5f), b = springRun (1, in * 0.9f, k (2), 0.7f, 12, 0.5f);
            L[i] += a * 0.9f;  R[i] += b * 0.9f;
        }
    }

    void water (float* L, float* R, int n)
    {
        op[0].set (sr, 8.0);  op[1].set (sr, 1.5);
        const float wob = op[1].lp (noise() * 4.0f);
        const float f = std::clamp (2500.0f * std::pow (0.08f, k (3) * (0.5f + 0.5f * k (0))) * (1.0f + 0.5f * k (2) * wob), 120.0f, 16000.0f);
        for (int ch = 0; ch < 2; ++ch) { svf[(size_t) ch].set (sr, f, 1.6);  svf[(size_t) (ch + 2)].set (sr, f, 0.7); }
        for (int i = 0; i < n; ++i)
        {
            const float gurgle = 1.0f - k (2) * 0.6f * std::clamp (op[0].lp (noise() * 6.0f) + 0.5f, 0.0f, 1.0f);
            if (ist[0] <= 0 && event (k (1) * 7.0f)) { ist[0] = (int) msToSamples (20.0f + 40.0f * rng.uni());  st[0] = 300.0f + 1200.0f * rng.uni();  st[1] = k (1) * 0.12f;  st[2] = 0.0f;  dst[0] = 0.0; }
            float bubble = 0.0f;
            if (ist[0] > 0)
            {
                --ist[0];  st[2] += 1.0f / (float) sr;
                dst[0] += st[0] * (1.0f + st[2] * 25.0f) / sr;
                bubble = std::sin (dsp::twoPi * (float) dst[0]) * st[1];
                st[1] *= 0.9992f;
            }
            for (int ch = 0; ch < 2; ++ch)
            {
                float* x = ch == 0 ? L : R;
                auto& a = svf[(size_t) ch];  a.run (x[i]);  auto& b = svf[(size_t) (ch + 2)];  b.run (a.lp);
                x[i] = (b.lp * (1.0f + 0.5f * k (0)) * gurgle) + bubble;
            }
        }
    }

    // =============================================== defects: radio & phone ===========================================================
    static float muLaw (float x, float steps)
    {
        const float s = x < 0.0f ? -1.0f : 1.0f;
        const float y = std::log1p (255.0f * std::min (1.0f, std::abs (x))) / std::log1p (255.0f);
        const float q = std::round (y * steps) / steps;
        return s * (std::pow (256.0f, q) - 1.0f) / 255.0f;
    }

    void droppedCall (float* L, float* R, int n)
    {
        const int line = c (3);
        const float bad = 1.0f - k (0);
        const float lo = line == 2 ? 100.0f : 300.0f, hi = line == 2 ? 7000.0f : 3400.0f;
        for (int a = 0; a < 2; ++a) { bq[(size_t) a].highPass (sr, lo, 0.8);  bq[(size_t) (a + 2)].lowPass (sr, hi, 0.8); }
        fol[0].set (sr, 5.0, 300.0);  op[0].set (sr, 2000.0);
        const float holdRate = line == 0 ? 0.0f : (line == 1 ? 8000.0f : 16000.0f);
        const float steps = line == 1 ? 40.0f + 80.0f * (1.0f - bad) : 127.0f;
        const int frame = std::max (64, (int) msToSamples (20.0f));
        const float robotLen = msToSamples (10.0f);
        for (int i = 0; i < n; ++i)
        {
            float x = 0.5f * (L[i] + R[i]);
            x = bq[2].run (bq[0].run (x));
            // the network's level control: it brings everything to one loudness
            const float env = fol[0].run (x);
            x *= 1.0f + k (5) * (std::min (6.0f, 0.15f / (env + 0.01f)) - 1.0f) * 0.5f;
            if (holdRate > 0.0f) { st[0] += holdRate / (float) sr;  if (st[0] >= 1.0f) { st[0] -= 1.0f;  st[1] = x; }  x = st[1]; }
            x = muLaw (x, steps);
            big[0].push (x);
            if (++ist[0] >= frame)
            {
                ist[0] = 0;
                const bool lost = line != 0 && rng.chance (std::pow (k (1), 1.5f) * (0.25f + 0.75f * bad) + (ist[1] > 0 ? 0.4f * bad : 0.0f));
                ist[1] = lost ? std::min (ist[1] + 1, 30) : 0;
            }
            float y = x;
            if (ist[1] > 0) y = big[0].tap (frame * ist[1] + ist[0]) * std::pow (0.55f, (float) ist[1]);
            // the robot: 10 ms pieces repeated, so the pitch goes flat and buzzy
            st[2] += 1.0f;  if (st[2] >= robotLen) st[2] -= robotLen;
            const float robo = big[0].read (2.0f + st[2]);
            const float r = k (2) * (0.3f + 0.7f * bad);
            y = y + (robo - y) * r * (line == 0 ? 0.3f : 1.0f);
            y = bq[3].run (bq[1].run (y)) + op[0].hp (noise()) * k (4) * 0.015f * (0.5f + bad);
            L[i] = y;  R[i] = y;
        }
    }

    void brokenRadio (float* L, float* R, int n)
    {
        const int band = c (4);
        op[0].set (sr, 0.3);  op[1].set (sr, 0.4 + 1.2 * (band == 2 ? 1.0 : 0.0));
        const float drift = op[0].lp (noise() * 3.0f) * k (5) * 0.4f;
        const float tune = k (0) + drift, off = std::abs (tune);
        const float sig = std::exp (-(off * 3.5f) * (off * 3.5f));
        const float lo = band == 1 ? 40.0f : band == 2 ? 300.0f : 200.0f, hi = band == 1 ? 15000.0f : band == 2 ? 3000.0f : 4500.0f;
        for (int a = 0; a < 2; ++a) { bq[(size_t) a].highPass (sr, lo, 0.7);  bq[(size_t) (a + 2)].lowPass (sr, hi, 0.7); }
        svf[0].set (sr, band == 1 ? 6000.0 : 1500.0, 0.6);
        svf[1].set (sr, 800.0 + 1500.0 * (0.5f + 0.5f * std::sin ((float) dst[3])), 3.0);
        dst[3] += 0.3 * n / sr * dsp::twoPi;
        const float shift = band == 1 ? 0.0f : tune * 450.0f;
        const float whistleHz = 300.0f + off * 4500.0f;
        for (int i = 0; i < n; ++i)
        {
            const float fadeV = 1.0f - k (3) * std::clamp (0.5f + op[1].lp (noise() * 5.0f), 0.0f, 0.9f);
            float x = 0.5f * (L[i] + R[i]);
            if (std::abs (shift) > 0.5f)
            {
                float re, im;
                hb[0].run (x, re, im);
                dst[0] += shift / sr;  dst[0] -= std::floor (dst[0]);
                x = re * std::cos (dsp::twoPi * (float) dst[0]) - im * std::sin (dsp::twoPi * (float) dst[0]);
            }
            x = bq[2].run (bq[0].run (x)) * sig * fadeV;
            if (band == 0) x = dsp::fastTanh (x * 2.0f) * 0.6f;
            if (band == 2) { svf[1].run (x);  x = svf[1].notch(); }
            const float nz = noise();
            svf[0].run (nz + (rng.chance (0.002f) ? noise() * 8.0f : 0.0f));
            const float stat = (band == 1 ? svf[0].hp : svf[0].bp) * k (1) * (0.08f + 0.35f * (1.0f - sig)) * (band == 1 ? 0.5f : 1.0f);
            dst[1] += whistleHz / sr;  dst[1] -= std::floor (dst[1]);
            const float wh = off > 0.02f ? std::sin (dsp::twoPi * (float) dst[1]) * k (2) * 0.05f * std::min (1.0f, off * 8.0f) : 0.0f;
            const float y = x + stat + wh;
            if (band == 1) { L[i] = y + 0.3f * (L[i] - R[i]) * sig * 0.5f;  R[i] = y - 0.3f * (L[i] - R[i]) * sig * 0.5f; }
            else { L[i] = y;  R[i] = y; }
        }
    }

    void walkie (float* L, float* R, int n)
    {
        for (int a = 0; a < 2; ++a) { bq[(size_t) a].highPass (sr, 420.0, 0.8);  bq[(size_t) (a + 2)].lowPass (sr, k (3), 0.9); }
        svf[0].set (sr, 2200.0, 0.5);
        fol[0].set (sr, 2.0, 60.0);
        const float thr = 0.015f, drive = 1.0f + 25.0f * k (2);
        const int hang = (int) msToSamples (120.0f);
        for (int i = 0; i < n; ++i)
        {
            float x = 0.5f * (L[i] + R[i]);
            const float env = fol[0].run (x);
            if (env > thr) { if (ist[0] == 0) { st[10] = 0.2f;  st[11] = 1.0f; }  ist[0] = 1;  ist[1] = hang; }
            else if (ist[0] == 1 && --ist[1] <= 0)
            {
                ist[0] = 0;
                ist[2] = (int) msToSamples (150.0f + 100.0f * rng.uni());  ist[4] = ist[2];          // the squelch tail
                if (k (4) > 0.01f) { ist[3] = (int) msToSamples (160.0f);  dst[0] = 0.0; }
            }
            st[0] += ((ist[0] == 1 ? 1.0f : 0.0f) - st[0]) * 0.02f;
            x = bq[2].run (bq[0].run (x));
            x = dsp::fastTanh (x * drive) / std::sqrt (drive) * 1.4f;
            svf[0].run (noise());
            float y = (x + svf[0].bp * k (1) * 0.06f) * st[0] + click (10, 0.6f);
            if (ist[2] > 0)
            {
                --ist[2];
                const float u = (float) ist[2] / (float) std::max (1, ist[4]);
                y += svf[0].bp * k (0) * 0.35f * std::min (1.0f, u * 6.0f);
            }
            if (ist[3] > 0)
            {
                --ist[3];
                dst[0] += (ist[3] > (int) msToSamples (80.0f) ? 1200.0 : 900.0) / sr;
                y += std::sin (dsp::twoPi * (float) dst[0]) * k (4) * 0.12f;
            }
            L[i] = y;  R[i] = y;
        }
    }
};

} // namespace skweepy::lyre
