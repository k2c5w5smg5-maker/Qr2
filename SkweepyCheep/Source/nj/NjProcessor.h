// Nightjar: the plug-in (VST3 / AU instrument). An FM synth in the spirit of the big 8-operator FM synths: six FM operators,
// a saturator / noise operator (X) and a filter operator (Z), all in one 8 x 8 matrix; multi-point envelopes; two LFOs and a
// 12-slot mod matrix; an arpeggiator; morphing between four stored sounds; four effect slots; and DX7 patch import.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>

#include "../LoudnessControl.h"
#include "NjDx7.h"
#include "NjEngine.h"
#include "NjParameters.h"
#include "NjPresets.h"

namespace skweepy::nj
{

struct NjPreset { juce::String name, category;  ValueList values; };

class NjProcessor final : public juce::AudioProcessor, private juce::AudioProcessorValueTreeState::Listener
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
    int arpStep() const                                           { return sArp.load(); }
    float opLevel (int op) const                                  { return sOp[(size_t) op].load(); }
    Settings currentSettings() const;                             // the settings as the engine gets them (morph included)

    // a sound made by chance (the same number always makes the same one)
    void randomise (juce::int64 seed);
    // a key played from the editor's keyboard or the check tool
    juce::MidiKeyboardState keyboard;

    void setTransportForTests (double bpm, bool playing, double ppq)   { testTransport = true;  testBpm = bpm;  testPlaying = playing;  testPpq = ppq; }

private:
    void parameterChanged (const juce::String& id, float) override;
    void setParam (int index, float real);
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
    std::atomic<float> sOut { 0.0f }, mX { 0.0f }, mY { 0.0f };
    std::atomic<int> sVoices { 0 }, sArp { -1 };
    std::array<std::atomic<float>, numOps> sOp;
    bool testTransport = false, testPlaying = false;
    double testBpm = 120.0, testPpq = 0.0;
    int morphOnIndex = -1, morphXIndex = -1, morphYIndex = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NjProcessor)
};

std::vector<NjPreset> makeFactoryPresets();

} // namespace skweepy::nj
