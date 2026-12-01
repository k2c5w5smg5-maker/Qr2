// Roofline bar: nameplate, preset browsing and saving, A/B compare, and the live status window.
#pragma once

#include "Controls.h"

namespace skweepy::ui
{

class PresetBar : public juce::Component
{
public:
    explicit PresetBar (UiContext&);
    ~PresetBar() override;

    void refresh();                                   // preset name, modified marker, A/B lights
    void setStatus (const EditorHost::Status&);       // repaints the status window only when something changed

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    class NameDisplay;
    class StatusWindow;

    void showMenu();
    void save();
    void saveAs();
    void saveUnder (const juce::String& name);
    void confirmDelete();
    void showMessage (const juce::String& title, const juce::String& text);
    bool currentIsUserPreset() const;

    UiContext& context;
    PresetController& presets;
    juce::Rectangle<int> nameplate;
    juce::TextButton previous, next, saveButton, slotA, slotB, copyButton;
    std::unique_ptr<NameDisplay> nameDisplay;
    std::unique_ptr<StatusWindow> status;
    std::unique_ptr<juce::AlertWindow> saveDialog;
    juce::ScopedMessageBox messageBox;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PresetBar)
};

} // namespace skweepy::ui
