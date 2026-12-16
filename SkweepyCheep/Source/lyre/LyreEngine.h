// Lyrebird: the rack. Eight slots in a chain, each any effect or defect, between an input gain and a mix/output stage.
// Plain C++, no JUCE; stereo in, stereo out, no latency.
#pragma once

#include "LyreSlot.h"

namespace skweepy::lyre
{

constexpr int numSlots = 8;

struct RackSettings
{
    bool on = true;
    float inputDb = 0.0f, outputDb = 0.0f, mix = 1.0f;
    std::array<SlotSettings, numSlots> slot {};
};

class Rack
{
public:
    void prepare (double sampleRate, int maxBlock)
    {
        sr = sampleRate;
        for (int i = 0; i < numSlots; ++i) units[(size_t) i].prepare (sr, (uint32_t) (i * 7919 + 17));
        dryL.assign ((size_t) std::max (maxBlock, 512), 0.0f);
        dryR.assign ((size_t) std::max (maxBlock, 512), 0.0f);
        smooth = (float) (1.0 - std::exp (-1.0 / (0.02 * sr)));
        reset();
    }

    void reset()
    {
        for (auto& u : units) u.reset();
        inG = outG = 1.0f;  mixS = 1.0f;  onS = 1.0f;  fresh = true;
    }

    void process (float* L, float* R, int n, const RackSettings& s, const Transport& tr)
    {
        if ((int) dryL.size() < n) { dryL.resize ((size_t) n);  dryR.resize ((size_t) n); }
        std::copy (L, L + n, dryL.begin());  std::copy (R, R + n, dryR.begin());
        const float inT = dsp::dbToGain (s.inputDb);
        if (fresh) { inG = inT;  outG = dsp::dbToGain (s.outputDb);  mixS = s.mix;  onS = s.on ? 1.0f : 0.0f;  fresh = false; }
        for (int i = 0; i < n; ++i) { inG += (inT - inG) * smooth;  L[i] *= inG;  R[i] *= inG; }
        Transport t = tr;
        for (int k = 0; k < numSlots; ++k) units[(size_t) k].process (L, R, n, s.slot[(size_t) k], t);
        const float outT = dsp::dbToGain (s.outputDb), onT = s.on ? 1.0f : 0.0f;
        float peak = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            outG += (outT - outG) * smooth;  mixS += (s.mix - mixS) * smooth;  onS += (onT - onS) * smooth;
            const float w = mixS * onS;
            const float g = 1.0f + (outG - 1.0f) * onS;
            L[i] = (dryL[(size_t) i] + (L[i] - dryL[(size_t) i]) * w) * g;
            R[i] = (dryR[(size_t) i] + (R[i] - dryR[(size_t) i]) * w) * g;
            peak = std::max (peak, std::max (std::abs (L[i]), std::abs (R[i])));
        }
        level = std::max (peak, level * 0.9f);
    }

    float slotActivity (int i) const                 { return units[(size_t) std::clamp (i, 0, numSlots - 1)].activity(); }
    int slotRunningType (int i) const                { return units[(size_t) std::clamp (i, 0, numSlots - 1)].runningType(); }
    float outputLevel() const                        { return level; }

private:
    double sr = 48000.0;
    std::array<Unit, numSlots> units;
    std::vector<float> dryL, dryR;
    bool fresh = true;
    float smooth = 0.001f, inG = 1.0f, outG = 1.0f, mixS = 1.0f, onS = 1.0f, level = 0.0f;
};

} // namespace skweepy::lyre
