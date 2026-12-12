// Songbird: the parameters.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "SongEngine.h"

namespace skweepy::song
{

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
const juce::StringArray& modeNames();
const juce::StringArray& sourceNames();
const juce::StringArray& voicingNames();
const juce::StringArray& speedNames();
const juce::StringArray& soundNames();
const juce::StringArray& padNames();          // what each pad starts as: Kick, Snare, Hat ...
juce::String ccParam (int slot, const char* what);     // "cc1_on"
juce::String padParam (int pad, const char* what);     // "pad1_note"
juce::String midiNoteName (int note);                  // "C3" (middle C = C3, as in most hosts)

// reads the parameters into the engine's Params (cheap: called once a block)
class Binding
{
public:
    explicit Binding (juce::AudioProcessorValueTreeState&);
    void read (Params&) const;

private:
    using A = std::atomic<float>*;
    A mode, inputDb, thresholdDb, lowNote, highNote, tracking, root, scale, stickiness, octave, transpose, noteOnMs, releaseMs, legato, accents,
      velSens, fixedVel, chord, voicing, chordOctave, chordBass, bendOn, bendRange, bendAmount, bendSmooth, trigSens, trigSpeed, noteCh, trigCh,
      sound, soundDb, drums, drumsDb, dryDb, follow;
    std::array<A, numCc> ccOn {}, ccSrc {}, ccNum {}, ccLo {}, ccHi {}, ccSmooth {}, ccCurve {};
    std::array<A, numPads> padOn {}, padNote {};
};

} // namespace skweepy::song
