// Preset library (factory + user files) and the A/B compare slots.
// A "sound" is one ValueTree holding everything a preset stores: parameters, the drawn wave,
// the sample and the macro mappings. The processor supplies capture/apply for it.
#pragma once

#include <atomic>
#include <functional>

#include "EditorHost.h"

namespace skweepy
{

class PresetManager final : public PresetController
{
public:
    struct SoundIO
    {
        std::function<juce::ValueTree()> capture;                    // the current sound
        std::function<void (const juce::ValueTree&)> apply;          // make this the current sound
        std::function<juce::ValueTree (int factoryIndex)> factory;   // -1 = the Init patch
        std::function<void()> changed;                               // tell the UI to refresh
    };

    PresetManager (SoundIO io, juce::StringArray factoryNames);

    static constexpr const char* fileExtension = ".skweepy";

    // Standard per-user location: macOS ~/Library/Audio/Presets/Skweepy/Skweepy Cheep,
    // Windows Documents\VST3 Presets\Skweepy\Skweepy Cheep, Linux ~/.config/Skweepy/Skweepy Cheep/Presets.
    static juce::File defaultUserPresetFolder();
    void setUserPresetFolder (const juce::File& folder)              { userFolder = folder; }

    // Called (from any thread) whenever the sound is edited.
    void markModified()                                              { modified.store (true, std::memory_order_relaxed); }

    // Saved with the plug-in's state so a project reopens with the same preset name and both A/B sounds.
    juce::ValueTree saveSession();
    void restoreSession (const juce::ValueTree&);

    // ---- PresetController -------------------------------------------------------
    juce::StringArray getFactoryPresetNames() const override         { return factoryNames; }
    juce::StringArray getUserPresetNames() const override;
    juce::String getCurrentPresetName() const override               { const juce::ScopedLock sl (lock); return currentName; }
    bool isModified() const override                                 { return modified.load (std::memory_order_relaxed); }

    void initPatch() override;
    void loadFactoryPreset (int index) override;
    bool loadUserPreset (const juce::String& name) override;
    void loadAdjacentPreset (int delta) override;

    bool userPresetExists (const juce::String& name) const override;
    juce::Result saveUserPreset (const juce::String& name) override;
    bool deleteUserPreset (const juce::String& name) override;

    juce::File getUserPresetFolder() const override                  { return userFolder; }
    void revealUserPresetFolder() override;

    int  getActiveSlot() const override                              { return activeSlot; }
    void setActiveSlot (int slot) override;
    void copyActiveSlotToOther() override;

private:
    enum class Kind { init, factory, user };
    struct Identity { Kind kind = Kind::init; juce::String name { "Init" }; bool modified = false; };

    juce::File fileFor (const juce::String& name) const;          // an existing file by its exact name, else the legal name
    static juce::String legalName (const juce::String& name);
    void applySound (const juce::ValueTree& sound, Kind kind, const juce::String& name);
    Identity identity() const                                        { return { currentKind, currentName, isModified() }; }
    void setIdentity (const Identity&);

    juce::CriticalSection lock;            // hosts may save/restore state off the message thread
    SoundIO io;
    juce::StringArray factoryNames;
    juce::File userFolder;

    Kind currentKind = Kind::init;
    juce::String currentName { "Init" };
    std::atomic<bool> modified { false };

    int activeSlot = 0;
    juce::ValueTree otherSlotSound;          // the sound parked in the slot that is not active (invalid = never used)
    Identity otherSlotIdentity;
};

} // namespace skweepy
