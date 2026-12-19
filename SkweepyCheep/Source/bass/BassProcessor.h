// Bittern: the plug-in (VST3 / Standalone). MIDI in (NuRAD / EWI breath, keyboards), stereo out.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include <atomic>
#include <vector>

#include "../LoudnessControl.h"
#include "../ModMap.h"
#include "../midi/MidiRouter.h"
#include "BassEngine.h"
#include "BassKickRoom.h"
#include "BassStutter.h"
#include "BassParameters.h"
#include "BassEngines.h"
#include "BassLegacy.h"
#include "BassPresets.h"

namespace skweepy::bass
{

class BassProcessor final : public juce::AudioProcessor, private juce::AudioProcessorValueTreeState::Listener, private juce::Timer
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
    skweepy::map::ModMap modMap;           // MAP: the controllers and modulators the player connected to parameters (before everything that reads one)
    skweepy::LoudnessControl loudness;     // the loudness meter, auto level, trim and true-peak limiter at the very end
    KickRoom kickRoom;                     // room for the kick: the 808-vs-kick EQ and the kick duck (sidechain "Kick" input or every beat)
    juce::MidiKeyboardState keyboardState;

    struct Status
    {
        float level = 0.0f, breath = 0.0f;  int note = -1;  bool breathFound = false;
        std::array<float, numEngines> lfo {}, cutoff {};
        std::array<float, numEnvs> envPos {}, envValue {};     // where each envelope is along its shape (-1: silent), and its effect now
        float seed = 0.0f, lowHz = 150.0f, highHz = 1200.0f;
        // the stutter: how far through the refresh and the repeat it is, which repeat, and whether it is repeating now
        float stutCycle = 0.0f, stutRepeat = 0.0f, bpm = 120.0f;  int stutIndex = 0;  bool stutEngaged = false, stutLive = true;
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
    std::vector<int> getPresetOrder() const;                   // the factory presets as the menu lists them: the performance presets first

    // ---- the twelve drawn shapes (message thread) ----
    Shape getShape (int env) const;
    int getShapeLibraryIndex (int env) const;                  // which library shape it is, -1 once it has been drawn on
    void setShape (int env, const Shape&, int libraryIndex = -1);
    void setLibraryShape (int env, int libraryIndex)           { setShape (env, libraryShape (libraryIndex), libraryIndex); }

    // ---- the engines ----
    void applyEngine (int recipeIndex);                        // 1..n: resets the synth under the hood and sets that engine
    void syncEngine();                                         // applies the engine if the Engine parameter was changed (by the editor or the host)
    void markCustom();                                         // something under the hood was changed by hand: the engine reads "Custom"

    // ---- the last played note as a WAV file (for dragging into a sampler or a track) ----
    juce::File exportLastNote (double seconds = 0.0);
    int getLastNote() const                                    { return lastNote.load(); }

    // what the editor remembers between openings: "advanced", "page"
    int getUiValue (const juce::Identifier& key, int fallback) const   { return (int) apvts.state.getProperty (key, fallback); }
    void setUiValue (const juce::Identifier& key, int v)               { apvts.state.setProperty (key, v, nullptr); }

    // for the check tool: the engine, played directly
    BassEngine& getEngineForTests()                            { return engine; }
    stut::StutEngine& getStutterForTests()                     { return stutter; }
    void setTransportForTests (double bpm, bool playing, double ppq)   { testTransport = true;  testBpm = bpm;  testPlaying = playing;  testPpq = ppq; }

private:
    void parameterChanged (const juce::String& id, float) override
    {
        if (loading.load()) return;
        if (! modMap.isPicking()) modified.store (true);     // a control touched to be picked in MAP is not an edit
        if (id == "core_engine") enginePending.store (true);
    }
    void timerCallback() override                              { syncEngine(); }
    void applyValues (const std::vector<std::pair<juce::String, float>>& values, const juce::String& name, const std::array<int, numEnvs>* shapes = nullptr);
    void loadTree (const juce::ValueTree&);
    void writeShapes (juce::ValueTree&) const;
    void readShapes (const juce::ValueTree&);
    void pushShapes();
    void handleMidi (const juce::MidiMessage&);

    BassEngine engine;
    stut::StutEngine stutter;              // Woodpecker's beat repeater, after the synth
    stut::Params stutParams;
    Stutter::Reader stutReader;
    int stutTail = 0;                      // samples left to let the stutter fade out after it is switched off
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
    juce::AudioBuffer<float> sideScratch;  // the sidechain kick, copied before the output is cleared
    std::atomic<float> sLevel { 0.0f }, sBreath { 0.0f };
    std::atomic<int> sNote { -1 };
    std::atomic<bool> sBreathFound { false };
    std::array<std::atomic<float>, numEngines> sLfo {}, sCutoff {};
    std::array<std::atomic<float>, numEnvs> sEnvPos {}, sEnvValue {};
    std::atomic<float> sSeed { 0.0f }, sLowHz { 150.0f }, sHighHz { 1200.0f };
    std::atomic<int> lastNote { 36 };
    std::atomic<double> lastBpm { 120.0 };
    std::atomic<bool> enginePending { false };
    std::atomic<float> sStutCycle { 0.0f }, sStutRepeat { 0.0f };
    std::atomic<int> sStutIndex { 0 };
    std::atomic<bool> sStutEngaged { false }, sStutLive { true };
    bool testTransport = false, testPlaying = false;
    double testBpm = 120.0, testPpq = 0.0;

    // the drawn shapes: kept here, handed to the engine at the start of a block
    std::array<Shape, numEnvs> shapes {};
    std::array<int, numEnvs> shapeIndex {};
    juce::SpinLock shapeLock;
    std::atomic<int> shapeVersion { 1 };
    int shapeVersionPlayed = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BassProcessor)
};

} // namespace skweepy::bass
