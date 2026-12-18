// The narrow interface the editor (Source/ui) talks to. The audio processor implements it;
// Tools/UiPreview.cpp implements a stub so the UI can be built and rendered on its own.
#pragma once

#include <array>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include "dsp/Envelope.h"

namespace skweepy
{

class LoudnessControl;
namespace map { class ModMap; }

// Preset library + A/B compare. All calls are made on the message thread.
class PresetController
{
public:
    virtual ~PresetController() = default;

    virtual juce::StringArray getFactoryPresetNames() const = 0;
    virtual juce::StringArray getUserPresetNames() const = 0;            // rescans the preset folder, sorted
    virtual juce::String getCurrentPresetName() const = 0;               // e.g. "Init", "Moog Bass", "My Lead"
    virtual bool isModified() const = 0;                                 // edited since load/save

    virtual void initPatch() = 0;                                        // back to the plain sine "Init" patch
    virtual void loadFactoryPreset (int index) = 0;
    virtual bool loadUserPreset (const juce::String& name) = 0;
    virtual void loadAdjacentPreset (int delta) = 0;                     // -1 / +1 through factory then user presets

    virtual bool userPresetExists (const juce::String& name) const = 0;
    virtual juce::Result saveUserPreset (const juce::String& name) = 0;  // creates or overwrites "<name>.skweepy"
    virtual bool deleteUserPreset (const juce::String& name) = 0;

    virtual juce::File getUserPresetFolder() const = 0;                  // macOS: ~/Library/Audio/Presets/Skweepy/Skweepy Cheep
    virtual void revealUserPresetFolder() = 0;                           // opens it in Finder / Explorer

    // A/B compare: two complete sound slots. The active slot follows every edit.
    virtual int  getActiveSlot() const = 0;                              // 0 = A, 1 = B
    virtual void setActiveSlot (int slot) = 0;                           // stores the current sound, recalls the other
    virtual void copyActiveSlotToOther() = 0;
};

class EditorHost
{
public:
    virtual ~EditorHost() = default;

    // ---- parameters, keyboard, presets ----------------------------------
    virtual juce::AudioProcessorValueTreeState& getParameters() = 0;
    virtual juce::MidiKeyboardState& getKeyboardState() = 0;             // on-screen keyboard feeds the synth through this
    virtual PresetController& getPresets() = 0;
    virtual LoudnessControl* getLoudness()   { return nullptr; }       // the loudness meter and settings, when there is a processor
    virtual skweepy::map::ModMap* getModMap() { return nullptr; }      // MAP: the controllers and modulators connected to parameters, when there is a processor

    // ---- live status, polled by the editor at ~30 Hz ---------------------
    struct Status
    {
        float level = 0.0f;             // 0..1 loudness the voice is being driven at (breath or velocity, after envelopes)
        bool  breathDriven = false;     // true when a breath controller is driving the sound
        juce::String breathSource;      // e.g. "CC2", "Aftertouch", "" when none detected yet
        bool  mpeActive = false;
        bool  midiActive = false;       // MIDI received in the last half second
        float modWheel = 0.0f;          // the mod wheel as heard (the on-screen wheel or CC1, whichever is higher)
        int   voices = 0;               // voices sounding now
    };
    virtual Status getStatus() const = 0;

    // ---- user-drawn waveforms: each oscillator has its own ("Custom" wave) --
    static constexpr int numWavePoints = 128;
    using WaveShape = std::array<float, numWavePoints>;                  // one cycle, each point -1..+1
    virtual WaveShape getCustomWave (int osc) const = 0;                 // osc 0 .. numOscillators - 1
    virtual void setCustomWave (int osc, const WaveShape&) = 0;          // cheap enough to call while dragging

    // ---- recordings ---------------------------------------------------------------
    static constexpr double maxSampleSeconds = 60.0;
    static juce::String sampleFileWildcard()      { return "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3"; }

    // OSCILLATORS 2 AND 3: a recording becomes the oscillator's drawn wave.
    // Finds one cycle of it (from up to the first 60 s), makes that the oscillator's drawn wave, and
    // switches the oscillator to Custom and on. `description` says what was found, e.g. "Kalimba: 220 Hz cycle".
    virtual juce::Result loadWaveFromSample (int osc, const juce::File&, juce::String& description) = 0;

    // ---- macros: each macro knob can drive any number of other knobs ------
    struct MacroMapping
    {
        int macro = 0;                  // 0 .. numMacros - 1
        juce::String paramId;           // the driven parameter
        float depth = 0.0f;             // -1..+1: how far the macro at 100 % moves the knob, as a fraction of its travel
    };
    virtual bool canMapToMacro (const juce::String& paramId) const = 0;   // true for continuous knobs (not switches, menus or macros)
    virtual std::vector<MacroMapping> getMacroMappings() const = 0;
    virtual void addMacroMapping (int macro, const juce::String& paramId) = 0;      // picks a sensible depth
    virtual void setMacroDepth (int macro, const juce::String& paramId, float depth) = 0;
    virtual void removeMacroMapping (int macro, const juce::String& paramId) = 0;

    // ---- live oscilloscope ---------------------------------------------------
    // Copies up to maxSamples of the most recent output (mono, about -1..+1), aligned to a rising
    // zero crossing so a steady note draws a steady picture. Returns how many were written.
    virtual int readScope (float* dest, int maxSamples) = 0;

    // Fires (on the message thread) whenever a drawn wave, the macro mappings or the preset/A-B state changed
    // from outside the editor, so displays can refresh.
    virtual juce::ChangeBroadcaster& getContentBroadcaster() = 0;

    // ---- editor size and look ------------------------------------------------
    virtual float getEditorScale() const = 0;                            // 1.0 = design size
    virtual void setEditorScale (float) = 0;

    // ---- the shape library: drawn waves saved by name (one file each in getShapeFolder()) ----------------
    virtual juce::StringArray getShapeNames() const = 0;                 // rescans the folder, sorted
    virtual juce::Result saveShape (const juce::String& name, const WaveShape&) = 0;   // creates or overwrites
    virtual bool loadShape (const juce::String& name, WaveShape&) const = 0;
    virtual bool deleteShape (const juce::String& name) = 0;
    virtual juce::File getShapeFolder() const = 0;

    // ---- the grid envelopes: four per oscillator; what each moves and how far are parameters (envParam) -----------
    virtual EnvShape getEnvelope (int osc, int env) const = 0;
    virtual void setEnvelope (int osc, int env, const EnvShape&) = 0;    // cheap enough to call while dragging
    // where the newest note is in that envelope (in its time units), -1 when no note is playing
    virtual double getEnvelopePosition (int osc, int env) const = 0;

    // the envelope library: shapes saved by name (one file each in getEnvelopeFolder()), shared by every project
    virtual juce::StringArray getEnvelopeNames() const = 0;
    virtual juce::Result saveEnvelope (const juce::String& name, const EnvShape&) = 0;
    virtual bool loadEnvelope (const juce::String& name, EnvShape&) const = 0;
    virtual bool deleteEnvelope (const juce::String& name) = 0;
    virtual juce::File getEnvelopeFolder() const = 0;
};

} // namespace skweepy
