// Nightjar: the plug-in (VST3 / AU instrument). An FM synth in the spirit of the big 8-operator FM synths: six FM operators,
// a saturator / noise operator (X) and a filter operator (Z), all in one 8 x 8 matrix; multi-point envelopes; two LFOs and a
// 12-slot mod matrix; a 32-step arpeggiator; morphing between four stored sounds; eight effect slots; DX7 patch import;
// MIDI learn for any knob; a mutate and per-section randomiser; and a scope / spectrum tap of the output.
// A wind controller (NuRAD, EWI) plays it with no setup: its breath is found (midi/PolyMidi.h) and is the loudness, its line is
// one legato voice, its bite glides and its lip sensor is vibrato. The "wind" parameter (Auto / Off / On) is on the VOICE page.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>

#include "../LoudnessControl.h"
#include "../ModMap.h"
#include "../midi/PolyMidi.h"
#include "NjDx7.h"
#include "NjEngine.h"
#include "NjParameters.h"
#include "NjPresets.h"
#include "NjScope.h"

namespace skweepy::nj
{

struct NjPreset { juce::String name, category;  ValueList values; };

class NjProcessor final : public juce::AudioProcessor, private juce::AudioProcessorValueTreeState::Listener, private juce::Timer
{
public:
    NjProcessor();
    ~NjProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void reset() override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                        { return true; }
    const juce::String getName() const override            { return "Nightjar"; }
    bool acceptsMidi() const override                      { return true; }
    bool producesMidi() const override                     { return false; }
    bool isMidiEffect() const override                     { return false; }
    double getTailLengthSeconds() const override           { return 6.0; }
    int getNumPrograms() override                          { return 1; }
    int getCurrentProgram() override                       { return 0; }
    void setCurrentProgram (int) override                  {}
    const juce::String getProgramName (int) override       { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    skweepy::map::ModMap modMap;           // MAP: the controllers and modulators the player connected to parameters (before everything that reads one)
    skweepy::LoudnessControl loudness;

    // ---- presets ----
    const std::vector<NjPreset>& getFactoryPresets() const        { return factory; }
    void loadFactoryPreset (int index);
    void loadAdjacentPreset (int delta);
    void initPatch();
    void applyValues (const ValueList& values, const juce::String& name);   // everything back to its default, then these
    juce::String getCurrentPresetName() const                     { const juce::ScopedLock sl (lock); return presetName; }
    bool isModified() const                                       { return modified.load(); }
    juce::StringArray getUserPresetNames() const;
    bool loadUserPreset (const juce::String& name);
    juce::Result saveUserPreset (const juce::String& name);
    bool deleteUserPreset (const juce::String& name);
    juce::File getUserPresetFolder() const;
    void setUserPresetFolder (const juce::File& f)                { userFolder = f; }
    juce::ChangeBroadcaster& getPresetBroadcaster()               { return presetBroadcaster; }

    // ---- DX7 ----
    // reads a .syx; its voices become the "DX7 bank" list (and the first one is loaded). Returns an error, or empty.
    juce::String importDx7 (const juce::File& file);
    const std::vector<ImportedPatch>& getDx7Bank() const          { return dxBank; }
    void loadDx7Voice (int index);

    // ---- morph: four stored sounds at the corners of the X/Y pad ----
    void storeCorner (int corner);                                // 0 top left, 1 top right, 2 bottom left, 3 bottom right: the sound as it is now
    bool cornerStored (int corner) const                          { return ! corners[(size_t) corner].empty(); }
    void clearCorners();
    juce::Point<float> morphPosition() const                      { return { mX.load(), mY.load() }; }   // with the modulation, as heard

    // ---- what the editor shows ----
    float outputLevel() const                                     { return sOut.load(); }
    int activeVoices() const                                      { return sVoices.load(); }
    bool windPlaying() const                                      { return sWind.load(); }   // a wind controller's breath is the loudness now
    int arpStep() const                                           { return sArp.load(); }
    float opLevel (int op) const                                  { return sOp[(size_t) op].load(); }
    Settings currentSettings() const;                             // the settings as the engine gets them (morph included)

    // a sound made by chance (the same number always makes the same one)
    void randomise (juce::int64 seed);
    // one section by chance, the rest left alone; or every knob nudged by up to `amount` (0..1) of its travel.
    // Both finish with makePlayable: a carrier that reaches the output, envelopes that open, nothing that mutes the voice.
    enum Section { secOperators, secMatrix, secEnvelopes, secFilters, secModulation, secEffects, numSections };
    static juce::StringArray sectionNames();
    void randomiseSection (int section, juce::int64 seed);
    void mutate (float amount, juce::int64 seed);

    // ---- MIDI learn: a controller (CC 0-127) moves a parameter. All of it lock-free: the audio thread reads the map, writes a
    // learnt CC into it, and leaves each CC's newest value for the message thread to hand to the host (serviceMidi, on a timer).
    void startMidiLearn (int paramIndex);                         // the next CC that arrives is mapped to it; -1 stops waiting
    int midiLearnTarget() const                                   { return learnTarget.load(); }
    void forgetMidi (int paramIndex);                             // every CC mapped to it
    void mapCc (int cc, int paramIndex);                          // -1 unmaps
    int ccForParam (int paramIndex) const;                        // -1 if none
    int paramForCc (int cc) const                                 { return juce::isPositiveAndBelow (cc, 128) ? ccMap[(size_t) cc].load() : -1; }
    int takeLearnt()                                              { return learnt.exchange (-1); }   // the CC just learnt, once; -1 if none
    void serviceMidi();                                           // the message thread: passes CC moves on to the parameters

    // ---- envelope points: a new point at a time (ms from the start), or one taken out; the sustain and loop points move along ----
    bool insertEnvPoint (int env, float atMs, float level);       // false when the envelope already has all 16
    bool removeEnvPoint (int env, int point);                     // not point 0, and never fewer than 2

    // ---- the output, for the scope and the spectrum ----
    const OutputTap& outputTap() const                            { return tap; }

    // a key played from the editor's keyboard or the check tool
    juce::MidiKeyboardState keyboard;

    void setTransportForTests (double bpm, bool playing, double ppq)   { testTransport = true;  testBpm = bpm;  testPlaying = playing;  testPpq = ppq; }

private:
    void parameterChanged (const juce::String& id, float) override;
    void timerCallback() override                                 { serviceMidi(); }
    void commit (const Values& v);                                // sets every parameter that differs from v
    static void makePlayable (Values& v, juce::Random& r);
    void setParam (int index, float real);
    // where the player left each knob. The binding gives every value as heard, with the MAP routes on it; presets, the morph
    // corners, the randomiser and the envelope points work on the knobs themselves.
    float knob (int index) const                                  { return knobs[(size_t) index]->load(); }
    void readKnobs (Values& v) const;
    void blend (Values& v, float x, float y) const;

    Engine engine;
    Binding binding;
    Values values, scratch;
    Settings settings;
    std::array<Values, 4> corners;
    std::vector<NjPreset> factory;
    std::vector<ImportedPatch> dxBank;
    int factoryIndex = -1;
    juce::String presetName { "Init" };
    mutable juce::CriticalSection lock;
    std::atomic<bool> modified { false }, loading { false };
    juce::ChangeBroadcaster presetBroadcaster;
    juce::File userFolder;
    Perf perf;
    skweepy::PolyMidi polyMidi;                                   // finds a wind controller's breath and follows its one line
    std::atomic<bool> sWind { false };
    std::atomic<float> sOut { 0.0f }, mX { 0.0f }, mY { 0.0f };
    std::atomic<int> sVoices { 0 }, sArp { -1 };
    std::array<std::atomic<float>, numOps> sOp;
    bool testTransport = false, testPlaying = false;
    double testBpm = 120.0, testPpq = 0.0;
    int morphOnIndex = -1, morphXIndex = -1, morphYIndex = -1, windIndex = -1;
    std::vector<juce::RangedAudioParameter*> params;              // by table index
    std::vector<std::atomic<float>*> knobs;                       // by table index: each parameter's own value
    std::array<std::atomic<int>, 128> ccMap;                      // CC -> parameter index, -1 none
    std::array<std::atomic<float>, 128> ccPending;                // the newest 0..1 value of each mapped CC not yet passed on; -1 none
    std::atomic<int> learnTarget { -1 }, learnt { -1 };
    OutputTap tap;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NjProcessor)
};

std::vector<NjPreset> makeFactoryPresets();

} // namespace skweepy::nj
