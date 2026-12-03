// Bittern: the plug-in (VST3 / Standalone). MIDI in (NuRAD / EWI breath, keyboards), stereo out.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include <atomic>
#include <vector>

#include "../midi/MidiRouter.h"
#include "BassEngine.h"
#include "BassParameters.h"
#include "BassPresets.h"

namespace skweepy::bass
{

class BassProcessor final : public juce::AudioProcessor, private juce::AudioProcessorValueTreeState::Listener
{
public:
    BassProcessor();
    ~BassProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void reset() override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                        { return true; }
    const juce::String getName() const override            { return "Bittern"; }
    bool acceptsMidi() const override                      { return true; }
    bool producesMidi() const override                     { return false; }
    bool isMidiEffect() const override                     { return false; }
    double getTailLengthSeconds() const override           { return 2.0; }
    int getNumPrograms() override                          { return 1; }
    int getCurrentProgram() override                       { return 0; }
    void setCurrentProgram (int) override                  {}
    const juce::String getProgramName (int) override       { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- for the editor ----
    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;

    struct Status
    {
        float level = 0.0f, breath = 0.0f;  int note = -1;  bool breathFound = false;
        std::array<float, numEngines> lfo {}, cutoff {};
    };
    Status getStatus() const;

    const std::vector<BassPreset>& getFactoryPresets() const   { return factory; }
    void loadFactoryPreset (int index);
    void initPatch();
    void loadAdjacentPreset (int delta);
    juce::StringArray getUserPresetNames() const;
    bool loadUserPreset (const juce::String& name);
    juce::Result saveUserPreset (const juce::String& name);
    bool deleteUserPreset (const juce::String& name);
    juce::String getCurrentPresetName() const                  { const juce::ScopedLock sl (lock); return presetName; }
    bool isModified() const                                    { return modified.load(); }
    juce::File getUserPresetFolder() const;
    void setUserPresetFolder (const juce::File& f)             { userFolder = f; }
    juce::ChangeBroadcaster& getPresetBroadcaster()            { return presetBroadcaster; }

    // for the check tool: the engine, played directly
    BassEngine& getEngineForTests()                            { return engine; }

private:
    void parameterChanged (const juce::String&, float) override   { if (! loading.load()) modified.store (true); }
    void applyValues (const std::vector<std::pair<juce::String, float>>& values, const juce::String& name);
    void handleMidi (const juce::MidiMessage&);

    BassEngine engine;
    MidiRouterT<BassEngine> router;
    MidiRouterT<BassEngine>::Settings routerSettings;
    Params params;
    Binding binding;
    std::vector<BassPreset> factory;
    juce::String presetName { "Init" };
    mutable juce::CriticalSection lock;
    std::atomic<bool> modified { false }, loading { false };
    juce::ChangeBroadcaster presetBroadcaster;
    juce::File userFolder;
    std::vector<float> monoScratch;
    std::atomic<float> sLevel { 0.0f }, sBreath { 0.0f };
    std::atomic<int> sNote { -1 };
    std::atomic<bool> sBreathFound { false };
    std::array<std::atomic<float>, numEngines> sLfo {}, sCutoff {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BassProcessor)
};

} // namespace skweepy::bass
