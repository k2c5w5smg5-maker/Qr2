// The Skweepy Cheep editor: the celestial view (the tongue and the two angels), with a small SOUND button at the
// top right that opens the sound page (LFO, Growl, Breath & MIDI, the output scope) over the lower controls.
// Under the SOUND button are the loudness pill and the MAP pill (controllers and modulators onto any control).
#pragma once

#include "../EditorHost.h"

namespace skweepy
{

namespace ui { class CelestialView; }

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
    void previewEnterMapMode (int macroIndex);      // as if a macro's MAP had been pressed
    void previewShowMacroTargets (int macroIndex);  // as if the macro's count chip had been pressed
    void previewDropSample (int osc, const juce::File&); // as if the file had been dropped on an angel's wave window
    void previewOpenSoundPage();                    // as if the SOUND button had been pressed
    juce::String previewMeasurements() const;      // the celestial view's memory and timings
    ui::CelestialView& previewView();               // the celestial view itself (to touch the angels)

private:
    void timerCallback() override;

    class PageSwitch;
    struct Impl;

    EditorHost& host;
    std::unique_ptr<Impl> impl;
    bool ready = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SkweepyEditor)
};

} // namespace skweepy
