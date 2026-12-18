// Kiwibird: the plug-in's parameters (ids, ranges, the layout) and the binding that reads them into the engine's Params.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>

#include "WtEngine.h"
#include "WtFx.h"

namespace skweepy::wt
{

// ---- parameter ids -------------------------------------------------------------------------------------------------------------
namespace pid
{
    inline juce::String osc (int k, const char* what)    { return juce::String ("osc") + (char) ('A' + k) + "_" + what; }
    inline juce::String filt (int f, const char* what)   { return "f" + juce::String (f + 1) + "_" + what; }
    inline juce::String env (int i, const char* what)    { return "env" + juce::String (i + 1) + "_" + what; }
    inline juce::String lfo (int i, const char* what)    { return "lfo" + juce::String (i + 1) + "_" + what; }
    inline juce::String macro (int i)                    { return "macro" + juce::String (i + 1); }
    inline juce::String slot (int s, const char* what)   { return "m" + juce::String (s + 1).paddedLeft ('0', 2) + "_" + what; }
    inline juce::String bass (const char* what)          { return juce::String ("bass_") + what; }
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

// the real value of every parameter, ready for the engine
class Binding
{
public:
    explicit Binding (juce::AudioProcessorValueTreeState& state);
    void read (Params& p) const;                                  // call once per block, on the audio thread
    float modWheelParam() const                                   { return val (modWheel); }
    float reverbAmount() const                                    { return val (reverbAmt); }
    float reverbSize() const                                      { return val (rvSize); }
    float reverbDamping() const                                   { return val (rvDamp); }
    float reverbWidth() const                                     { return val (rvWidth); }
    int windMode() const                                          { return (int) std::lround (val (wind)); }      // 0 Auto, 1 Off, 2 On
    void readFx (FxParams& f) const;

private:
    float val (const std::atomic<float>* a) const                 { return a->load (std::memory_order_relaxed); }
    const std::atomic<float>* get (const juce::String& id);

    juce::AudioProcessorValueTreeState& apvts;
    struct Osc { const std::atomic<float>* on, *table, *pos, *level, *pan, *oct, *semi, *fine, *w1, *w1a, *w2, *w2a, *uni, *detune, *blend, *spread, *phase, *rand; };
    struct Filt { const std::atomic<float>* on, *type, *cut, *res, *drive, *mix, *key, *rA, *rB, *rC, *rN; };
    struct Env { const std::atomic<float>* del, *att, *hold, *dec, *sus, *rel; };
    struct Lfo { const std::atomic<float>* shape, *rate, *sync, *mode, *rise, *smooth, *phase, *bip; };
    struct Slot { const std::atomic<float>* src, *dst, *amt, *bip, *aux; };
    std::array<Osc, numOsc> osc;
    std::array<Filt, numFilters> filt;
    std::array<Env, numEnv> env;
    std::array<Lfo, numLfo> lfo;
    std::array<Slot, numSlots> slot;
    std::array<const std::atomic<float>*, numMacro> macro;
    const std::atomic<float>* serial, *nOn, *nType, *nLevel, *nPan;
    const std::atomic<float>* bOn, *bShape, *bOct, *bLevel, *bGlide, *bDrive, *bTone, *bPrio, *bMin, *bAtt, *bRel;
    const std::atomic<float>* master, *tune, *bend, *vel, *glide, *voices, *vmode, *gmode, *quality, *dOn, *dTime, *dFb, *dMix, *modWheel, *reverbAmt;
    const std::atomic<float>* rvSize, *rvDamp, *rvWidth, *dSync, *wind, *wBright;
    const std::atomic<float>* xDistOn, *xDistType, *xDistDrive, *xDistTone, *xDistMix, *xChOn, *xChRate, *xChDepth, *xChDelay, *xChMix,
                            *xPhOn, *xPhRate, *xPhDepth, *xPhFreq, *xPhFb, *xPhMix, *xFlOn, *xFlRate, *xFlDepth, *xFlFb, *xFlMix,
                            *xEqOn, *xEqLow, *xEqLowF, *xEqMid, *xEqMidF, *xEqMidQ, *xEqHigh, *xEqHighF,
                            *xCoOn, *xCoThr, *xCoRatio, *xCoAtt, *xCoRel, *xCoGain, *xCoMb;
};

} // namespace skweepy::wt
