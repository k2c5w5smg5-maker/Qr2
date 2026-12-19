// Mockingbird: the plug-in (VST3 / Standalone). Two sounds are taken apart into cycles, a pitch curve, an amp curve and an
// attack sample (HybAnalysis.h); notes are played from a hybrid of the two (HybEngine.h). MIDI in, stereo out.
#pragma once

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include <atomic>
#include <memory>
#include <vector>

#include "../LoudnessControl.h"
#include "../ModMap.h"
#include "../midi/PolyMidi.h"
#include "HybEngine.h"
#include "HybParameters.h"
#include "HybPresets.h"
#include "HybSources.h"

namespace skweepy::hyb
{

class HybProcessor final : public juce::AudioProcessor, private juce::AudioProcessorValueTreeState::Listener
{
public:
    HybProcessor();
    ~HybProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void reset() override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                        { return true; }
    const juce::String getName() const override            { return "Mockingbird"; }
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

    juce::AudioProcessorValueTreeState apvts;
    skweepy::map::ModMap modMap;           // MAP: the controllers and modulators the player connected to parameters (before everything that reads one)
    skweepy::LoudnessControl loudness;     // the loudness meter, auto level, trim and true-peak limiter at the very end
    juce::MidiKeyboardState keyboardState;

    // ---- the two sounds (slot 0 = A, 1 = B). All of these are for the message thread.
    void setBuiltIn (int slot, int index);
    juce::Result loadFile (int slot, const juce::File&);                      // WAV, AIFF, FLAC, OGG, MP3
    void setRecording (int slot, const juce::String& name, const float* mono, int numSamples, double sampleRate);
    std::shared_ptr<const Analysis> getAnalysis (int slot) const;
    juce::String getSoundName (int slot) const;
    int getBuiltInIndex (int slot) const;                                     // -1: a loaded recording
    juce::ChangeBroadcaster& getSoundBroadcaster()                            { return soundBroadcaster; }
    // A loaded file or recording is analysed on a background thread; the old sound keeps playing until the new one is ready.
    bool isAnalysing (int slot) const;
    bool waitForAnalysis (int timeoutMs);                                     // true once nothing is waiting (for tests and offline use)
    juce::String getLastError (int slot) const;                               // why the last load into this slot failed, or empty
    void setSynchronousAnalysis (bool s)                                      { synchronous = s; }
    static juce::String fileWildcard()                                        { return "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3"; }

    struct Status
    {
        float level = 0.0f, positionA = -1.0f, positionB = -1.0f, timbre = -1.0f, movement = -1.0f, cycles = -1.0f;   // timbre/movement: the newest note's blend, -1 none
        int voices = 0;                 // how many voices are sounding
        bool wind = false;              // a wind controller is playing its one line
    };
    Status getStatus() const;

    // ---- presets
    const std::vector<HybPreset>& getFactoryPresets() const   { return factory; }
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

private:
    struct Slot
    {
        juce::String name;
        int builtIn = 0;
        std::vector<float> audio;            // a loaded recording (mono), kept so the project can store it; empty for built-ins
        double rate = 44100.0;
        std::shared_ptr<Analysis> analysis;
    };

    void parameterChanged (const juce::String&, float) override   { if (! loading.load() && ! modMap.isPicking()) modified.store (true); }
    void applyValues (const HybPreset*, const juce::String& name);
    void install (int slot, Slot&&, bool markModified);
    void requestAnalysis (int slot, Slot&&);
    void purgeRetired();
    class Worker;
    friend class Worker;
    juce::ValueTree fullState() const;
    void restore (const juce::ValueTree&);

    Engine engine;
    skweepy::PolyMidi polyMidi;
    Params params;
    Binding binding;
    std::vector<HybPreset> factory;
    std::array<Slot, 2> slots;                          // guarded by lock (message thread) ...
    // The audio thread reads the sounds through these plain pointers, with no lock. A replaced sound is kept in `retired`
    // until every block that could have seen it has finished (blocksDone has passed the stamp taken when it was swapped).
    std::array<std::atomic<const Analysis*>, 2> livePtr { nullptr, nullptr };
    struct Retired { std::shared_ptr<Analysis> analysis; juce::uint64 stamp; };
    std::vector<Retired> retired;                       // guarded by lock
    std::atomic<juce::uint64> blocksStarted { 0 }, blocksDone { 0 };
    std::array<std::atomic<int>, 2> serial { 0, 0 };    // the newest request per slot; older analyses are thrown away
    std::array<juce::String, 2> lastError;              // guarded by lock
    std::atomic<bool> synchronous { false };
    std::unique_ptr<Worker> worker;
    juce::AudioFormatManager formats;

    juce::String presetName { "Init" };
    mutable juce::CriticalSection lock;
    std::atomic<bool> modified { false }, loading { false };
    juce::ChangeBroadcaster presetBroadcaster, soundBroadcaster;
    juce::File userFolder;
    std::vector<float> monoScratch;
    std::atomic<float> sLevel { 0.0f }, sPosA { -1.0f }, sPosB { -1.0f }, sTimbre { -1.0f }, sMove { -1.0f }, sCyc { -1.0f };
    std::atomic<int> sVoices { 0 };
    std::atomic<bool> sWind { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HybProcessor)
};

} // namespace skweepy::hyb
