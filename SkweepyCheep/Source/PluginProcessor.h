#pragma once

#include <array>
#include <atomic>
#include <memory>
#include <vector>

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include "EditorHost.h"
#include "LoudnessControl.h"
#include "ModMap.h"
#include "Parameters.h"
#include "PresetManager.h"
#include "dsp/SynthEngine.h"
#include "midi/MidiRouter.h"

namespace skweepy
{

// Hands a freshly built object (a wavetable) to the audio thread without locking it out:
// the audio thread only ever try-locks, and old objects are freed on the thread that supplies new ones.
template <typename T>
class RtHandoff
{
public:
    void set (std::unique_ptr<T> next)                 // any non-audio thread
    {
        std::unique_ptr<T> retired;
        {
            const juce::SpinLock::ScopedLockType lock (mutex);
            retired = std::move (pending);
            pending = std::move (next);
            fresh.store (true, std::memory_order_release);
        }
    }

    T* get()                                           // audio thread
    {
        if (fresh.load (std::memory_order_acquire))
        {
            const juce::SpinLock::ScopedTryLockType lock (mutex);
            if (lock.isLocked())
            {
                std::swap (current, pending);          // the old object waits in `pending` until the next set()
                fresh.store (false, std::memory_order_release);
            }
        }
        return current.get();
    }

private:
    juce::SpinLock mutex;
    std::unique_ptr<T> current, pending;
    std::atomic<bool> fresh { false };
};

class SkweepyProcessor final : public juce::AudioProcessor,
                               public EditorHost,
                               private juce::AudioProcessorValueTreeState::Listener,
                               private juce::AsyncUpdater
{
public:
    SkweepyProcessor();
    ~SkweepyProcessor() override;

    // ---- juce::AudioProcessor ------------------------------------------------
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    using juce::AudioProcessor::processBlock;               // keep the double-precision overloads visible
    using juce::AudioProcessor::processBlockBypassed;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void reset() override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                        { return true; }

    const juce::String getName() const override            { return "Skweepy Cheep"; }
    bool acceptsMidi() const override                      { return true; }
    bool producesMidi() const override                     { return false; }
    bool isMidiEffect() const override                     { return false; }
    bool supportsMPE() const override                      { return true; }
    double getTailLengthSeconds() const override           { return 12.0; }   // longest release + delay echoes

    int getNumPrograms() override                          { return 1; }
    int getCurrentProgram() override                       { return 0; }
    void setCurrentProgram (int) override                  {}
    const juce::String getProgramName (int) override       { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- EditorHost --------------------------------------------------------------
    juce::AudioProcessorValueTreeState& getParameters() override    { return apvts; }
    juce::MidiKeyboardState& getKeyboardState() override            { return keyboardState; }
    PresetController& getPresets() override                         { return *presets; }
    Status getStatus() const override;

    WaveShape getCustomWave (int osc) const override;
    void setCustomWave (int osc, const WaveShape&) override;

    juce::Result loadWaveFromSample (int osc, const juce::File&, juce::String& description) override;

    bool canMapToMacro (const juce::String& paramId) const override;
    std::vector<MacroMapping> getMacroMappings() const override;
    void addMacroMapping (int macro, const juce::String& paramId) override;
    void setMacroDepth (int macro, const juce::String& paramId, float depth) override;
    void removeMacroMapping (int macro, const juce::String& paramId) override;

    int readScope (float* dest, int maxSamples) override;

    juce::ChangeBroadcaster& getContentBroadcaster() override       { return contentBroadcaster; }
    float getEditorScale() const override                           { return editorScale.load(); }
    void setEditorScale (float s) override                          { editorScale.store (s); }

    juce::StringArray getShapeNames() const override;
    juce::Result saveShape (const juce::String& name, const WaveShape&) override;
    bool loadShape (const juce::String& name, WaveShape&) const override;
    bool deleteShape (const juce::String& name) override;
    juce::File getShapeFolder() const override;
    void setShapeFolder (const juce::File& f)                       { shapeFolder = f; }     // for tests

    EnvShape getEnvelope (int osc, int env) const override;
    void setEnvelope (int osc, int env, const EnvShape&) override;
    double getEnvelopePosition (int osc, int env) const override;
    juce::StringArray getEnvelopeNames() const override;
    juce::Result saveEnvelope (const juce::String& name, const EnvShape&) override;
    bool loadEnvelope (const juce::String& name, EnvShape&) const override;
    bool deleteEnvelope (const juce::String& name) override;
    juce::File getEnvelopeFolder() const override;
    void setEnvelopeFolder (const juce::File& f)                    { envelopeFolder = f; }  // for tests

    // an envelope as text (presets, projects and library files) and back
    static juce::String encodeEnvelope (const EnvShape&);
    static bool decodeEnvelope (const juce::String&, EnvShape&);

    // ---- for tools and tests --------------------------------------------------------
    PresetManager& getPresetManager()                               { return *presets; }
    juce::ValueTree captureSound() const;
    void applySound (const juce::ValueTree&);
    juce::ValueTree makeFactorySound (int index) const;             // -1 = Init

private:
    // One automatable parameter as the audio thread sees it.
    struct Slot
    {
        juce::RangedAudioParameter* param = nullptr;
        std::atomic<float>* raw = nullptr;          // current value in real units
        bool mappable = false;                      // may be driven by a macro
    };
    static constexpr int maxSlots = 192;

    void parameterChanged (const juce::String&, float) override     { if (! modMap.isPicking()) presets->markModified(); }

    int slotIndex (const juce::String& paramId) const;
    float value (int slot) const;                   // real units, with macros applied
    bool  flag (int slot) const                     { return slots[(size_t) slot].raw->load (std::memory_order_relaxed) > 0.5f; }
    int   choice (int slot) const                   { return juce::roundToInt (slots[(size_t) slot].raw->load (std::memory_order_relaxed)); }
    void  updateEngineParameters();
    void  handleMidi (const juce::MidiMessage&);

    void setWaveInternal (int osc, const WaveShape&);
    void setEnvelopesInternal (int osc, const std::array<EnvShape, numEnvelopes>&);
    void setMappingsInternal (const std::vector<MacroMapping>&);
    void rebuildMacroMatrix();
    void contentChanged();
    void setParameterFromUi (const juce::String& paramId, float realValue);
    void handleAsyncUpdate() override;                 // tells the host the project has unsaved changes
    void consumeMidi (juce::MidiBuffer&, int numSamples); // play MIDI without rendering (empty blocks, bypass)
    void feedMapSources();                             // hands the engine's modulators to the MAP after a block

    juce::AudioProcessorValueTreeState apvts;
public:
    skweepy::map::ModMap modMap;     // MAP: the controllers and modulators the player connected to parameters (before everything that reads one)
    skweepy::map::ModMap* getModMap() override   { return &modMap; }
    LoudnessControl loudness;        // the loudness meter, auto level, trim and true-peak limiter at the very end
    LoudnessControl* getLoudness() override   { return &loudness; }
private:
    juce::MidiKeyboardState keyboardState;
    std::unique_ptr<PresetManager> presets;
    juce::ChangeBroadcaster contentBroadcaster;
    juce::AudioFormatManager formats;

    std::vector<Slot> slots;
    juce::StringArray slotIds;
    struct Index;                                   // named slot numbers, resolved once
    std::unique_ptr<Index> ix;
    std::array<std::array<std::atomic<float>, maxSlots>, numMacros> macroDepth;

    // sound content that is not a parameter (guarded by contentLock; the audio thread gets copies via the handoffs)
    juce::CriticalSection contentLock;
    std::array<WaveShape, numOscillators> waveShapes {};
    std::vector<MacroMapping> mappings;
    std::array<RtHandoff<Wavetable>, numOscillators> wavetableHandoffs;
    std::array<std::array<EnvShape, numEnvelopes>, numOscillators> envShapes {};
    std::array<RtHandoff<EnvSet>, numOscillators> envHandoffs;
    juce::File shapeFolder, envelopeFolder;         // empty: in the user preset folder

    // audio thread
    Engine engine;
    MidiRouter router;
    MidiRouter::Settings routerSettings;
    juce::Reverb reverb;
    std::vector<float> monoScratch;
    bool reverbRunning = false;

    // audio thread -> UI
    std::atomic<float> statusLevel { 0.0f };
    std::atomic<bool>  statusBreathDriven { false }, statusMpe { false };
    std::atomic<float> statusMod { 0.0f };          // the mod wheel as the engine hears it (the wheel or CC1)
    std::atomic<int>   statusVoices { 0 };
    std::array<std::atomic<float>, numOscillators * numEnvelopes> statusEnvPos {};
    std::atomic<int>   statusBreathSource { 0 }, midiActivity { 0 };
    static constexpr int scopeSize = 8192;
    std::array<float, scopeSize> scope {};
    std::atomic<int> scopeWrite { 0 };

    std::atomic<float> editorScale { 1.0f };
    std::atomic<bool> resetRequested { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SkweepyProcessor)
};

} // namespace skweepy
