// Lyrebird: the plug-in (VST3 / AU effect). A rack of eight slots; each holds one of the standard effects or one of the defects
// (broken-gear sounds that work like effects). Audio in, audio out; MIDI in only for learned controllers.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>
#include <map>
#include <vector>

#include "../LoudnessControl.h"
#include "../ModMap.h"
#include "../midi/WindSources.h"
#include "LyreEngine.h"
#include "LyreParameters.h"
#include "LyrePresets.h"

namespace skweepy::lyre
{

class LyreProcessor final : public juce::AudioProcessor, private juce::AudioProcessorValueTreeState::Listener, private juce::Timer
{
public:
    LyreProcessor();
    ~LyreProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void reset() override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                        { return true; }
    const juce::String getName() const override            { return "Lyrebird"; }
    bool acceptsMidi() const override                      { return true; }
    bool producesMidi() const override                     { return false; }
    bool isMidiEffect() const override                     { return false; }
    double getTailLengthSeconds() const override           { return 8.0; }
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
    skweepy::LoudnessControl loudness;

    struct Status
    {
        std::array<float, numSlots> activity {};
        float inLevel = 0.0f, outLevel = 0.0f, bpm = 120.0f;  bool hostPlaying = false;
    };
    Status getStatus() const;
    RackSettings currentSettings() const                   { RackSettings r; binding.read (r); return r; }

    // the rack, as the editor changes it
    int slotType (int slot) const;
    void chooseType (int slot, int type);                  // puts a type in a slot, with that type's own knob settings
    void moveSlot (int from, int to);                      // takes a slot out and puts it back in at another place; the others close up
    void clearSlot (int slot);
    void copySlot (int from, int to);

    const std::vector<LyrePreset>& getFactoryPresets() const   { return factory; }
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

    // a new rack made by chance (the same number always makes the same one); defects = true fills it with broken things
    void randomise (juce::int64 seed, bool defects);

    // ---- MIDI learn ----
    void setLearning (bool on)                                 { learnParam.store (-1);  learning.store (on); }
    bool isLearning() const                                    { return learning.load(); }
    juce::String learnTarget() const;
    int controllerFor (const juce::String& paramId) const;
    void forgetControllers();
    void handleController (int cc, int value);

    int getUiValue (const juce::Identifier& key, int fallback) const   { return (int) apvts.state.getProperty (key, fallback); }
    void setUiValue (const juce::Identifier& key, int v)               { apvts.state.setProperty (key, v, nullptr); }

    void runTimerForTests()                                    { timerCallback(); }
    void setTransportForTests (double bpm, bool playing, double ppq)   { testTransport = true;  testBpm = bpm;  testPlaying = playing;  testPpq = ppq; }

private:
    void parameterChanged (const juce::String& id, float) override;
    void timerCallback() override;
    void applyValues (const std::vector<std::pair<juce::String, float>>& values, const juce::String& name);
    void setParam (const juce::String& id, float real);
    void loadTree (const juce::ValueTree&);
    void writeControllers (juce::ValueTree&) const;
    void readControllers (const juce::ValueTree&);
    int paramIndex (const juce::String& id) const;
    struct SlotValues { float type = 0, on = 1, mix = 1;  std::array<float, numKnobs> knob {}; };
    SlotValues readSlot (int slot) const;
    void writeSlot (int slot, const SlotValues&);

    Rack rack;
    RackSettings settings;
    Binding binding;
    std::vector<LyrePreset> factory;
    juce::String presetName { "Init" };
    mutable juce::CriticalSection lock;
    std::atomic<bool> modified { false }, loading { false };
    juce::ChangeBroadcaster presetBroadcaster;
    juce::File userFolder;
    std::vector<float> monoScratch;
    std::map<juce::String, int> indexOf;

    std::atomic<float> sBpm { 120.0f }, sIn { 0.0f }, sOut { 0.0f };
    skweepy::WindSources wind;                                 // a NuRAD's breath, lip, bite and bend, found without setup: MAP sources 1 to 4
    float mapIn = 0.0f, mapInFall = 0.0f;                      // MAP's Input Level: how loud the sound coming in is, and how fast that falls back per sample
    std::atomic<bool> sPlaying { false };
    std::array<std::atomic<float>, numSlots> sActivity;

    std::atomic<bool> learning { false };
    std::atomic<int> learnParam { -1 };
    std::array<std::atomic<int>, 128> ccParam;
    std::array<std::atomic<int>, 128> ccPending;

    bool testTransport = false, testPlaying = false;
    double testBpm = 120.0, testPpq = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LyreProcessor)
};

} // namespace skweepy::lyre
