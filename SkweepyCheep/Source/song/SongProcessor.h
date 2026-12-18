// Songbird: the plug-in (VST3, and a standalone app). Audio in (a microphone), MIDI out, plus a small built-in sound.
// In a host that takes MIDI from plug-ins, route the track's MIDI to a synth. Where a host does not (Ableton Live takes no
// MIDI out of a plug-in on an audio track), use the standalone app: on a Mac or Linux it opens a MIDI port called "Songbird"
// that every program can listen to; on Windows pick a loopback port (such as loopMIDI) as its MIDI output in its settings.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_devices/juce_audio_devices.h>

#include <atomic>
#include <memory>
#include <vector>

#include "../LoudnessControl.h"
#include "../ModMap.h"
#include "SongEngine.h"
#include "SongParameters.h"
#include "SongPresets.h"

namespace skweepy::song
{

class SongProcessor final : public juce::AudioProcessor, private juce::AudioProcessorValueTreeState::Listener, private juce::Timer
{
public:
    SongProcessor();
    ~SongProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void reset() override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                        { return true; }
    const juce::String getName() const override            { return "Songbird"; }
    bool acceptsMidi() const override                      { return false; }
    bool producesMidi() const override                     { return true; }
    bool isMidiEffect() const override                     { return false; }
    double getTailLengthSeconds() const override           { return 1.0; }
    int getNumPrograms() override                          { return 1; }
    int getCurrentProgram() override                       { return 0; }
    void setCurrentProgram (int) override                  {}
    const juce::String getProgramName (int) override       { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
private:
    // The settings as the knobs show them, for a recording turned into MIDI. It is made before the MAP exists, so it keeps the
    // address of each parameter's own value: a route swings what is heard live, not what a recording is read with.
    Binding knobs;
public:
    skweepy::map::ModMap modMap;           // MAP: the modulators the player connected to parameters (before everything that reads one)
    skweepy::LoudnessControl loudness;     // the loudness meter, auto level, trim and true-peak limiter at the very end

    // ---- for the editor and the tests ----
    Engine& getEngine()                                       { return engine; }
    const Engine::Status& status() const                      { return engine.status; }
    float inputPeak() const                                   { return sIn.load (std::memory_order_relaxed); }
    int latencyMs() const;
    void panic()                                              { panicPending.store (true); }

    void trainPad (int pad)                                   { trainRequest.store (pad); }          // listens for the next five sounds
    void stopTraining()                                       { trainRequest.store (-2); }
    void clearPad (int pad)                                   { clearRequest.store (pad); }
    bool padTrained (int pad) const                           { return engine.padTrained (pad); }
    bool padReady (int pad) const                             { return engine.padReady (pad); }
    static constexpr int examplesPerTraining = 5;

    void calibrate()                                          { calibRequest.store (true);  calibState.store (1); }
    int calibrationState() const                              { return calibState.load(); }        // 0 idle, 1 listening, 2 done
    void findKey()                                            { keyRequest.store (1);  keyStateValue.store (1); }
    void cancelFindKey()                                      { keyRequest.store (2);  keyStateValue.store (0); }
    int keyState() const                                      { return keyStateValue.load(); }          // 0 idle, 1 listening, 2 found
    float keyProgress() const                                 { return keyProgressValue.load(); }  // 0..1
    juce::String keyResult() const                            { const juce::ScopedLock sl (lock); return foundKey; }
    static constexpr double keySecondsNeeded = 8.0;

    juce::String midiOutName() const;
    double songTempo() const                                  { return hostBpm.load(); }   // the host's tempo (120 until it says)
    Params currentParams() const                              { Params q;  knobs.read (q);  return q; }   // the settings as they stand now                        // where the MIDI goes, in words

    // ---- presets ----
    const std::vector<SongPreset>& getFactoryPresets() const  { return factory; }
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
    void setUserPresetFolder (const juce::File& f)            { userFolder = f; }
    juce::ChangeBroadcaster& getPresetBroadcaster()           { return presetBroadcaster; }

    // the tests feed the timer by hand
    void runTimerForTests()                                   { timerCallback(); }

private:
    void parameterChanged (const juce::String&, float) override;
    void timerCallback() override;
    void applyValues (const std::vector<std::pair<juce::String, float>>& values, const juce::String& name);
    void writePads (juce::ValueTree&) const;
    void readPads (const juce::ValueTree&);
    void setParam (const juce::String& id, float value);

    Binding binding;
    Params params;
    Engine engine;
    std::vector<float> mono, scratchR;
    std::vector<Event> events;
    std::vector<SongPreset> factory;
    std::unique_ptr<juce::MidiOutput> virtualOut;
    juce::MidiBuffer virtualBuffer;
    double sampleRateNow = 48000.0;

    std::atomic<int> trainRequest { -1 }, clearRequest { -1 }, calibState { 0 }, keyRequest { 0 }, keyStateValue { 0 };
    std::atomic<bool> calibRequest { false }, panicPending { false }, loading { false }, modified { false };
    std::atomic<float> sIn { 0.0f }, keyProgressValue { 0.0f };
    std::atomic<double> hostBpm { 120.0 };
    juce::CriticalSection lock;
    juce::String presetName { "Init" }, foundKey;
    juce::File userFolder;
    juce::ChangeBroadcaster presetBroadcaster;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SongProcessor)
};

} // namespace skweepy::song
