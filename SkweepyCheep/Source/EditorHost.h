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
        float samplePlayhead = -1.0f;   // where the sampler is in the recording (0..1), or -1 when it is silent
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

    // (a) THE SAMPLER: oscillator 1 (the eye) can play a recording, pitched by the notes played.
    // Reads up to the first 60 s of an audio file (WAV / AIFF / FLAC / OGG; MP3 on macOS), makes it the
    // sampler's recording, switches oscillator 1 to Sample and on, resets the start/end markers to cover
    // the whole recording, and, when the sound has a clear pitch, sets Root to that note.
    // On success `description` says what was loaded, e.g. "Cello D3 - 14.2 s, root D3".
    // The start and end markers (parameters sampleStart / sampleEnd, as fractions of the whole recording),
    // loop and root can then be changed at any moment, also while notes are playing.
    struct SampleDisplay
    {
        juce::String name;              // file name without extension; empty when nothing is loaded
        double lengthSeconds = 0.0;     // of the part that was read
        bool truncated = false;         // the file was longer than maxSampleSeconds and was cut
        std::vector<float> peaks;       // 0..1 peak per column (about a thousand) for drawing
        bool isLoaded() const { return ! peaks.empty(); }
    };
    virtual juce::Result loadSample (const juce::File&, juce::String& description) = 0;
    virtual void clearSample() = 0;                                      // oscillator 1 goes back to a sine
    virtual SampleDisplay getSampleDisplay() const = 0;

    // (b) OSCILLATORS 2 AND 3: a recording becomes the oscillator's drawn wave.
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

    // Which face the editor shows: the celestial instrument, or the trailer (every control in plain
    // sight, for troubleshooting). Saved with the project.
    enum View { celestialView = 0, trailerView = 1 };
    virtual int getEditorView() const = 0;
    virtual void setEditorView (int) = 0;
};

} // namespace skweepy
