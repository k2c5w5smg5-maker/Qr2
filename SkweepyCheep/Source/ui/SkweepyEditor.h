// The Skweepy Cheep editor. Two faces of the same instrument, switched with a small button at the top right:
// the celestial view (the tongue and the two angels) and the trailer view (every control in plain sight).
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

    // The scale the editor opens at (the saved scale, shrunk to fit the screen), as the editor's real width / design width.
    // The celestial view uses it to decode its artwork at the right size before the window exists.
    static float openingScale (EditorHost&);

    // Hooks for Tools/UiPreview.cpp, which renders the editor without a message loop. Not used by the plug-in.
    void previewRefresh();                          // what the 30 Hz timer does
    void previewEnterMapMode (int macroIndex);      // as if "Map" had been pressed
    void previewShowMacroTargets (int macroIndex);  // as if the macro's count chip had been pressed
    void previewDropSample (int osc, const juce::File&); // as if the file had been dropped on an oscillator's wave
    void previewShowView (int view);                // EditorHost::celestialView or trailerView
    void previewOpenSoundPage();                    // as if the FM / LFO button had been pressed
    juce::String previewMeasurements() const;      // the celestial view's memory and timings

private:
    void timerCallback() override;
    void tick();
    void showView (int view);

    class Content;
    class ViewSwitch;
    class PageSwitch;
    struct Impl;

    EditorHost& host;
    std::unique_ptr<Impl> impl;
    bool ready = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SkweepyEditor)
};

} // namespace skweepy
