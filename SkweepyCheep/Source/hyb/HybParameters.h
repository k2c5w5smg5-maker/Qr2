// Mockingbird: the parameters.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "HybEngine.h"

namespace skweepy::hyb
{

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
const juce::StringArray& cycleModeNames();
const juce::StringArray& loopModeNames();

// reads the parameters into the engine's Params (cheap: called once a block)
class Binding
{
public:
    explicit Binding (juce::AudioProcessorValueTreeState&);
    void read (Params&) const;
    // the Breath menu: what a wind controller's breath does (the choices are only ever added to)
    enum Wind { windAuto = 0, windOff, windOn };
    Wind wind() const                                { const int i = juce::roundToInt (breath->load());  return i == windOff ? windOff : i == windOn ? windOn : windAuto; }
    bool breathUsed() const                          { return wind() != windOff; }

private:
    using A = std::atomic<float>*;
    A cycMix, cycMode, pitchMix, pitchAmt, ampMix, ampAmt, atkMix, atkLevel, atkTrack, speed, loopStart, loopMode,
      fadeIn, release, glide, mono, bend, vibrato, breath, master,
      blend, blendAdv, xyX, xyY, timeAmt, timeLen, timeCurve, velAmt, keyAmt, keyLo, keyHi, modCyc, modPitch, modAmp, modAtk,
      breathBright;
};

} // namespace skweepy::hyb
