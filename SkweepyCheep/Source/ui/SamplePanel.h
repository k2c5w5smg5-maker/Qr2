// Sample oscillator: load / drop a file (up to 30 s), trim it with start and end markers, root note, loop.
#pragma once

#include "Controls.h"

namespace skweepy::ui
{

class SamplePanel : public juce::Component,
                    public juce::FileDragAndDropTarget,
                    private juce::Timer
{
public:
    explicit SamplePanel (UiContext&);
    ~SamplePanel() override;

    void refreshFromHost();                   // the sample was loaded, cleared or replaced by a preset
    void loadFile (const juce::File&);

    void resized() override;
    void paintOverChildren (juce::Graphics&) override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray& files, int x, int y) override;
    void fileDragExit (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;

private:
    class Display;

    void browse();
    void timerCallback() override;

    UiContext& context;
    std::unique_ptr<Display> display;
    juce::TextButton loadButton, clearButton;
    LampToggle loop;
    ParamKnob root;
    std::unique_ptr<juce::FileChooser> chooser;
    bool dragOver = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SamplePanel)
};

} // namespace skweepy::ui
