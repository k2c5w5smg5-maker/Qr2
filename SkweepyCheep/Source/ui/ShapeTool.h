// The little library button on each wave window (and each envelope grid): its menu saves what the window shows under a
// name (Save as...), loads a saved one (Load), deletes one (Delete) and shows the folder they live in. Shapes are one
// cycle of 128 points, kept as one small file each in EditorHost::getShapeFolder(), so every oscillator (and every
// project) can use them. useLibrary() points the same button at another library (the envelopes).
#pragma once

#include "Controls.h"

namespace skweepy::ui
{

class ShapeTool : public juce::TextButton
{
public:
    explicit ShapeTool (UiContext&);
    ~ShapeTool() override;

    std::function<EditorHost::WaveShape()> getShape;                   // what Save as... stores
    std::function<void (const EditorHost::WaveShape&)> onLoad;         // null: the menu offers no Load
    juce::String saveTitle { "Save shape" };                            // e.g. "Save this frame as a shape"

    // another library than the shapes: its noun ("envelope"), and how to list, save, load (and apply), delete and find
    struct Library
    {
        juce::String noun;
        std::function<juce::StringArray()> names;
        std::function<juce::Result (const juce::String&)> save;
        std::function<bool (const juce::String&)> load;               // reads it and applies it; false if it could not
        std::function<bool (const juce::String&)> remove;
        std::function<juce::File()> folder;
    };
    void useLibrary (Library);

    void showMenu();                                                    // what a click does
    juce::Result saveAs (const juce::String& name);                     // without asking (tests, the preview)

private:
    void askForName();
    void confirmDelete (const juce::String& name);
    void tell (const juce::String& title, const juce::String& message);

    UiContext& context;
    Library library;
    std::unique_ptr<juce::AlertWindow> dialog;
    juce::ScopedMessageBox messageBox;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ShapeTool)
};

} // namespace skweepy::ui
