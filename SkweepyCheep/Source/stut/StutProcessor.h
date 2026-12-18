// Woodpecker: the plug-in (VST3 effect). Audio in, audio out; MIDI in for the key modes and for learned controllers.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include <atomic>
#include <map>
#include <vector>

#include "../LoudnessControl.h"
#include "../ModMap.h"
#include "../midi/WindSources.h"
#include "StutEngine.h"
#include "StutParameters.h"
#include "StutPresets.h"

namespace skweepy::stut
{

class StutProcessor final : public juce::AudioProcessor, private juce::AudioProcessorValueTreeState::Listener, private juce::Timer
{
public:
    StutProcessor();
    ~StutProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void reset() override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                        { return true; }
    const juce::String getName() const override            { return "Woodpecker"; }
    bool acceptsMidi() const override                      { return true; }
    bool producesMidi() const override                     { return false; }
    bool isMidiEffect() const override                     { return false; }
    double getTailLengthSeconds() const override           { return 4.0; }
    int getNumPrograms() override                          { return 1; }
    int getCurrentProgram() override                       { return 0; }
    void setCurrentProgram (int) override                  {}
    const juce::String getProgramName (int) override       { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- for the editor ----
    juce::AudioProcessorValueTreeState apvts;
    skweepy::map::ModMap modMap;           // MAP: the controllers and modulators the player connected to parameters (before everything that reads one)
    skweepy::LoudnessControl loudness;     // the loudness meter, auto level, trim and true-peak limiter at the very end
    juce::MidiKeyboardState keyboardState;

    struct Status
    {
        StutEngine::Status engine;
        std::array<float, StutEngine::peakBins> peaks {};
        float bpm = 120.0f, inLevel = 0.0f;  bool hostPlaying = false;
    };
    Status getStatus() const;
    Params currentParams() const                               { Params q; binding.read (q); return q; }

    const std::vector<StutPreset>& getFactoryPresets() const   { return factory; }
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

    // a new setting made by chance (the same number always makes the same one)
    void randomise (juce::int64 seed);
    // sets the controls from a few plain words ("fast dark roll with tape stop and reverb"); returns the words it knew
    juce::StringArray describe (const juce::String& text);
    static juce::StringArray knownWords();

    // ---- MIDI learn: press Learn, move a control, move a knob on the controller ----
    void setLearning (bool on)                                 { learnParam.store (-1);  learning.store (on); }
    bool isLearning() const                                    { return learning.load(); }
    juce::String learnTarget() const;                          // the control waiting for a controller, or empty
    int controllerFor (const juce::String& paramId) const;     // -1: none
    void forgetControllers();
    void handleController (int cc, int value);                 // (message thread) as if it had arrived

    // what the editor remembers between openings
    int getUiValue (const juce::Identifier& key, int fallback) const   { return (int) apvts.state.getProperty (key, fallback); }
    void setUiValue (const juce::Identifier& key, int v)               { apvts.state.setProperty (key, v, nullptr); }

    StutEngine& getEngineForTests()                            { return engine; }
    void runTimerForTests()                                    { timerCallback(); }
    void setTransportForTests (double bpm, bool playing, double ppq)   { testTransport = true;  testBpm = bpm;  testPlaying = playing;  testPpq = ppq; }

private:
    void parameterChanged (const juce::String& id, float) override;
    void timerCallback() override;
    void applyValues (const std::vector<std::pair<juce::String, float>>& values, const juce::String& name);
    void loadTree (const juce::ValueTree&);
    void writeControllers (juce::ValueTree&) const;
    void readControllers (const juce::ValueTree&);
    int paramIndex (const juce::String& id) const;

    StutEngine engine;
    Params params;
    Binding binding;
    std::vector<StutPreset> factory;
    juce::String presetName { "Init" };
    mutable juce::CriticalSection lock;
    std::atomic<bool> modified { false }, loading { false };
    juce::ChangeBroadcaster presetBroadcaster;
    juce::File userFolder;
    std::vector<float> monoScratch;

    std::atomic<float> sBpm { 120.0f }, sIn { 0.0f };
    skweepy::WindSources wind;                                 // a NuRAD's breath, lip, bite and bend, found without setup: MAP sources 1 to 4
    float mapIn = 0.0f, mapInFall = 0.0f;                      // MAP's Input Level: how loud the sound coming in is, and how fast that falls back per sample
    std::atomic<bool> sPlaying { false };
    std::atomic<float> sCycle { 0.0f }, sRepeat { 0.0f }, sSlice { 0.0f }, sCycleSeconds { 0.0f }, sLevel { 0.0f };
    std::atomic<int> sRepeatIndex { 0 };
    std::atomic<bool> sLive { true }, sEngaged { false }, sFrozen { false };
    std::map<juce::String, int> indexOf;

    // controllers
    std::atomic<bool> learning { false };
    std::atomic<int> learnParam { -1 };
    std::array<std::atomic<int>, 128> ccParam;                 // which parameter (its index) a controller moves, -1: none
    std::array<std::atomic<int>, 128> ccPending;               // a value that arrived on the audio thread, -1: none

    bool testTransport = false, testPlaying = false;
    double testBpm = 120.0, testPpq = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StutProcessor)
};

} // namespace skweepy::stut
