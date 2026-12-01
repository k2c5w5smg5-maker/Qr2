// The narrow interface the editor (Source/ui) talks to. The audio processor implements it;
// Tools/UiPreview.cpp implements a stub so the UI can be built and rendered on its own.
#pragma once

#include <array>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

namespace skweepy
{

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

    // ---- live status, polled by the editor at ~30 Hz ---------------------
    struct Status
    {
        float level = 0.0f;             // 0..1 loudness the voice is being driven at (breath or velocity, after envelopes)
        bool  breathDriven = false;     // true when a breath controller is driving the sound
        juce::String breathSource;      // e.g. "CC2", "Aftertouch", "" when none detected yet
        bool  mpeActive = false;
        bool  midiActive = false;       // MIDI received in the last half second
    };
    virtual Status getStatus() const = 0;

    // ---- user-drawn waveforms: each oscillator has its own ("Custom" wave) --
    static constexpr int numWavePoints = 128;
    using WaveShape = std::array<float, numWavePoints>;                  // one cycle, each point -1..+1
    virtual WaveShape getCustomWave (int osc) const = 0;                 // osc 0 .. numOscillators - 1
    virtual void setCustomWave (int osc, const WaveShape&) = 0;          // cheap enough to call while dragging

    // ---- make an oscillator's wave from a recording ---------------------------
    // Reads up to the first 30 s of an audio file (WAV / AIFF / FLAC / OGG; MP3 on macOS), finds one
    // cycle of it, makes that the oscillator's drawn wave, and switches the oscillator to Custom and on.
    // On success `description` says what was found, e.g. "Kalimba: 220 Hz".
    static constexpr double maxSampleSeconds = 30.0;
    static juce::String sampleFileWildcard()      { return "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3"; }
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

    // Which face the editor shows: the celestial instrument, or the trailer (every control in plain
    // sight, for troubleshooting). Saved with the project.
    enum View { celestialView = 0, trailerView = 1 };
    virtual int getEditorView() const = 0;
    virtual void setEditorView (int) = 0;
};

} // namespace skweepy
