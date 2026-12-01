// The Skweepy Cheep editor: a riveted aluminium travel trailer whose panels and windows are the synth's controls.
#pragma once

#include "../EditorHost.h"

namespace skweepy
{

class SkweepyEditor : public juce::AudioProcessorEditor,
                      private juce::Timer
{
public:
    SkweepyEditor (juce::AudioProcessor&, EditorHost&);
    ~SkweepyEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    // Hooks for Tools/UiPreview.cpp, which renders the editor without a message loop. Not used by the plug-in.
    void previewRefresh();                          // what the 30 Hz timer does
    void previewEnterMapMode (int macroIndex);      // as if "Map" had been pressed
    void previewShowMacroTargets (int macroIndex);  // as if the macro's count chip had been pressed
    void previewDropSample (int osc, const juce::File&); // as if the file had been dropped on an oscillator's wave

private:
    void timerCallback() override;

    class Content;
    struct Impl;

    EditorHost& host;
    std::unique_ptr<Impl> impl;
    bool ready = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SkweepyEditor)
};

} // namespace skweepy
