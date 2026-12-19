// Kiwibird: the plug-in (VST3 / Standalone). Polyphonic MIDI in, stereo audio out.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include <atomic>
#include <array>
#include <memory>

#include "../LoudnessControl.h"
#include "../ModMap.h"
#include "../midi/PolyMidi.h"
#include "WtEngine.h"
#include "WtFx.h"
#include "WtParameters.h"
#include "WtPresets.h"

namespace skweepy::wt
{

class WtProcessor final : public juce::AudioProcessor, private juce::AudioProcessorValueTreeState::Listener
{
public:
    WtProcessor();
    ~WtProcessor() override;

    // ---- juce::AudioProcessor ----------------------------------------------------------------------------------------------------
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void reset() override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                        { return true; }
    const juce::String getName() const override            { return "Kiwibird"; }
    bool acceptsMidi() const override                      { return true; }
    bool producesMidi() const override                     { return false; }
    bool isMidiEffect() const override                     { return false; }
    double getTailLengthSeconds() const override           { return 12.0; }
    int getNumPrograms() override                          { return 1; }
    int getCurrentProgram() override                       { return 0; }
    void setCurrentProgram (int) override                  {}
    const juce::String getProgramName (int) override       { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- for the editor ------------------------------------------------------------------------------------------------------------
    juce::AudioProcessorValueTreeState apvts;
    skweepy::map::ModMap modMap;           // MAP: the controllers and modulators the player connected to parameters (before everything that reads one)
    skweepy::LoudnessControl loudness;     // the loudness meter, auto level, trim and true-peak limiter at the very end
    juce::MidiKeyboardState keyboardState;

    struct Status { int voices = 0; float level = 0.0f, mod = 0.0f; bool bass = false, wind = false; };   // wind: a wind controller is playing
    Status getStatus() const;

    // presets
    const std::vector<WtPreset>& getFactoryPresets() const    { return factory; }
    void loadFactoryPreset (int index);
    void initPatch();
    void loadAdjacentPreset (int delta);                      // through the factory presets, then the user's
    juce::StringArray getUserPresetNames() const;
    bool loadUserPreset (const juce::String& name);
    juce::Result saveUserPreset (const juce::String& name);
    bool deleteUserPreset (const juce::String& name);
    juce::String getCurrentPresetName() const                 { const juce::ScopedLock sl (lock); return presetName; }
    bool isModified() const                                   { return modified.load(); }
    juce::File getUserPresetFolder() const;
    void setUserPresetFolder (const juce::File& f)           { userFolder = f; }
    juce::ChangeBroadcaster& getPresetBroadcaster()           { return presetBroadcaster; }

    // the user's own wavetables, one per oscillator (any .wav: Serum-style multi-frame tables, or a single cycle). Loading one
    // selects it ("User Wavetable" in the table menu). It is stored in the plug-in state, so projects keep it.
    juce::Result loadUserWavetable (int osc, const juce::File& wavFile);
    void clearUserWavetable (int osc);
    juce::String getUserWavetableName (int osc) const;              // empty when none is loaded
    // the table an oscillator plays now (the user's when "User Wavetable" is chosen and one is loaded), for drawing; never null
    const Table* getDisplayTable (int osc) const;
    juce::ChangeBroadcaster& getWavetableBroadcaster()        { return wavetableBroadcaster; }

private:
    void parameterChanged (const juce::String&, float) override   { if (! loading.load() && ! modMap.isPicking()) modified.store (true); }
    void applyValues (const std::vector<std::pair<juce::String, float>>& values, const juce::String& name);
    void handleMidi (const juce::MidiMessage&);
    void followWind (bool lineEventsWaiting, int channel = -1);
    float modWheelNow() const;

    Engine engine;
    FxRack fxRack;
    FxParams fxParams;
    Binding binding;
    std::vector<WtPreset> factory;
    juce::String presetName { "Init" };
    mutable juce::CriticalSection lock;
    std::atomic<bool> modified { false }, loading { false };
    juce::ChangeBroadcaster presetBroadcaster;

    juce::File userFolder;
    struct UserTable { std::shared_ptr<Table> table; juce::String name; juce::MemoryBlock data; };   // data: the frames as floats, for the state
    std::array<UserTable, numOsc> userTables;
    std::vector<std::pair<std::shared_ptr<Table>, juce::uint32>> retiredTables;                      // kept a while after a swap: the audio thread may still read them
    juce::ChangeBroadcaster wavetableBroadcaster;
    void writeUserTables (juce::XmlElement&) const;
    void readUserTables (juce::XmlElement&);
    void setUserTableFrames (int osc, const juce::String& name, const juce::MemoryBlock& frames, int frameCount);
    juce::Reverb reverb;
    bool reverbRunning = false;
    float cc1 = 0.0f;
    int windMode = windAuto;                // the Wind Controller setting, as read for this block
    skweepy::PolyMidi polyMidi;
    std::vector<float> monoScratch;
    std::atomic<float> statusLevel { 0.0f }, statusMod { 0.0f };
    std::atomic<int> statusVoices { 0 };
    std::atomic<bool> statusBass { false }, statusWind { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WtProcessor)
};

} // namespace skweepy::wt
