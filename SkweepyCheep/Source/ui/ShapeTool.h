// The little shape tool on each wave window: a "SHAPES" button whose menu saves the wave as a named shape (Save as...),
// loads a saved shape (Load), deletes one (Delete) and shows the folder they live in. Shapes are one cycle of
// 128 points, kept as one small file each in EditorHost::getShapeFolder(), so every oscillator (and every project)
// can use them.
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

    void showMenu();                                                    // what a click does
    juce::Result saveAs (const juce::String& name);                     // without asking (tests, the preview)

private:
    void askForName();
    void confirmDelete (const juce::String& name);
    void tell (const juce::String& title, const juce::String& message);

    UiContext& context;
    std::unique_ptr<juce::AlertWindow> dialog;
    juce::ScopedMessageBox messageBox;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ShapeTool)
};

} // namespace skweepy::ui
