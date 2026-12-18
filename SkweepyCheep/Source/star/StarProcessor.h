// Magpipes: the plug-in (VST3 / Standalone). Polyphonic MIDI in (MPE and a wind controller's breath too), stereo audio out.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include <array>
#include <atomic>
#include <memory>

#include "../LoudnessControl.h"
#include "../ModMap.h"
#include "../midi/PolyMidi.h"
#include "StarEngine.h"
#include "StarParameters.h"
#include "StarPresets.h"

namespace skweepy::star
{

class StarProcessor final : public juce::AudioProcessor, private juce::AudioProcessorValueTreeState::Listener
{
public:
    StarProcessor();
    ~StarProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void reset() override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                        { return true; }
    const juce::String getName() const override            { return "Magpipes"; }
    bool acceptsMidi() const override                      { return true; }
    bool producesMidi() const override                     { return false; }
    bool isMidiEffect() const override                     { return false; }
    double getTailLengthSeconds() const override           { return 10.0; }
    int getNumPrograms() override                          { return 1; }
    int getCurrentProgram() override                       { return 0; }
    void setCurrentProgram (int) override                  {}
    const juce::String getProgramName (int) override       { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::UndoManager undoManager;                     // the editor's UNDO and REDO (declared before the state, which uses it)
    juce::AudioProcessorValueTreeState apvts;
    skweepy::map::ModMap modMap;           // MAP: the controllers and modulators the player connected to parameters (before everything that reads one)
    skweepy::LoudnessControl loudness;     // the loudness meter, auto level, trim and true-peak limiter at the very end
    juce::MidiKeyboardState keyboardState;

    struct Status
    {
        int voices = 0;
        float level = 0.0f, breath = 0.0f;
        bool wind = false;
        std::array<int, numPerf> step {}, pattern {};
        std::array<float, numMod> mod {};
        std::array<float, numMacro> macro {};
    };
    Status getStatus() const;

    // presets
    const std::vector<StarPreset>& getFactoryPresets() const  { return factory; }
    void loadFactoryPreset (int index);
    void initPatch();
    void loadAdjacentPreset (int delta);
    juce::StringArray getUserPresetNames() const;
    bool loadUserPreset (const juce::String& name);
    juce::Result saveUserPreset (const juce::String& name);
    bool deleteUserPreset (const juce::String& name);
    juce::String getCurrentPresetName() const                 { const juce::ScopedLock sl (lock); return presetName; }
    bool isModified() const                                   { return modified.load(); }
    juce::File getUserPresetFolder() const;
    void setUserPresetFolder (const juce::File& f)           { userFolder = f; }
    juce::ChangeBroadcaster& getPresetBroadcaster()           { return presetBroadcaster; }

    // the performers' drawn patterns
    float getPerfValue (int perf, int pattern, int step) const;
    float getPerfSlope (int perf, int pattern, int step) const;
    void setPerfStep (int perf, int pattern, int step, float value, float slope);
    void resetPerformerPatterns();

    // the user's own wavetables, one per wavetable oscillator
    juce::Result loadUserWavetable (int osc, const juce::File& wavFile);
    void clearUserWavetable (int osc);
    juce::String getUserWavetableName (int osc) const;
    const Table* getDisplayTable (int osc) const;
    juce::ChangeBroadcaster& getWavetableBroadcaster()        { return wavetableBroadcaster; }

private:
    void parameterChanged (const juce::String&, float) override   { if (! loading.load()) modified.store (true); }
    void applyValues (const std::vector<std::pair<juce::String, float>>& values, const juce::String& name);
    void handleMidi (const juce::MidiMessage&);
    void updateWind();                                  // is a wind controller's line playing, and its bite and lip
    void playWindLine();                                // the line's notes, to the engine
    void writeExtras (juce::XmlElement&) const;
    void readExtras (juce::XmlElement&);

    std::unique_ptr<Engine> engine;                     // large: on the heap
    Binding binding;
    std::vector<StarPreset> factory;
    juce::String presetName { "Init" };
    mutable juce::CriticalSection lock;
    std::atomic<bool> modified { false }, loading { false };
    juce::ChangeBroadcaster presetBroadcaster;
    juce::File userFolder;

    std::array<std::atomic<float>, perfCells> perfValue, perfSlope;

    struct UserTable { std::shared_ptr<Table> table; juce::String name; juce::MemoryBlock data; };
    std::array<UserTable, numWt> userTables;
    std::vector<std::pair<std::shared_ptr<Table>, juce::uint32>> retiredTables;
    juce::ChangeBroadcaster wavetableBroadcaster;
    void setUserTableFrames (int osc, const juce::String& name, const juce::MemoryBlock& frames, int frameCount);

    skweepy::PolyMidi polyMidi;
    std::vector<float> monoScratch;
    std::atomic<float> statusLevel { 0.0f }, statusBreath { 0.0f };
    std::atomic<int> statusVoices { 0 };
    std::atomic<bool> statusWind { false };
    std::array<std::atomic<int>, numPerf> statusStep {}, statusPattern {};
    std::array<std::atomic<float>, numMod> statusMod {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StarProcessor)
};

} // namespace skweepy::star
