// The slim floating bar across the top of the celestial view: two capsules of dark glass either side of the
// tongue's ring. Left: the name, previous / next preset, the preset menu and Save. Right: A / B compare, the MIDI lamp
// and the breath (or level) meter.
#pragma once

#include "CelestialArt.h"

namespace skweepy::ui::celestial
{

class CelestialTopBar : public juce::Component
{
public:
    explicit CelestialTopBar (UiContext&);
    ~CelestialTopBar() override;

    void setCapsules (juce::Rectangle<int> left, juce::Rectangle<int> right);   // in this component's coordinates

    void refresh();                                         // preset name, modified marker, A/B
    void setStatus (const EditorHost::Status&);             // repaints the meter only when something changed

    void paint (juce::Graphics&) override;
    void resized() override;
    bool hitTest (int x, int y) override;

private:
    class NameDisplay;
    class StatusDisplay;

    void showMenu();
    void save();
    void saveAs();
    void saveUnder (const juce::String& name);
    void confirmDelete();
    void showMessage (const juce::String& title, const juce::String& text);
    bool currentIsUserPreset() const;

    PresetController& presets;
    juce::Rectangle<int> leftCapsule, rightCapsule;
    juce::TextButton previous, next, saveButton, slotA, slotB, copyButton;
    std::unique_ptr<NameDisplay> nameDisplay;
    std::unique_ptr<StatusDisplay> status;
    std::unique_ptr<juce::AlertWindow> saveDialog;
    juce::ScopedMessageBox messageBox;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CelestialTopBar)
};

} // namespace skweepy::ui::celestial
