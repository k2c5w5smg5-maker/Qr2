// The sampler window of oscillator 1 (the tongue): the whole recording, the part between the start and end
// markers lit, a live playhead, loop and root controls, and Load / clear. Drag a marker to move it, drag the
// lit part to slide both, double-click for the whole recording. Dropping an audio file on it loads it.
// Used by both faces: the trailer draws it as glass in chrome, the celestial view in gold on dark glass.
#pragma once

#include "Controls.h"

namespace skweepy::ui
{

class SampleEditor : public juce::Component,
                     public juce::SettableTooltipClient,
                     public juce::FileDragAndDropTarget,
                     private juce::Timer
{
public:
    explicit SampleEditor (UiContext&);
    ~SampleEditor() override;

    struct Look
    {
        std::function<void (juce::Graphics&, juce::Rectangle<float> bounds)> drawWindow;   // null: the trailer's glass
        std::function<void (juce::Graphics&, juce::Button&, juce::Rectangle<float> area)> drawLoop;   // null: a lamp
        std::function<juce::Font (float height, bool bold)> font;                          // null: the trailer's font
        juce::Colour wave { palette::teal }, text { palette::glassText }, textDim { palette::glassTextDim },
                     accent { palette::amber }, playhead { juce::Colours::white };
        bool rootInside = true;                     // false: the view has its own Root knob
        int loopWidth = 54;                         // width of the loop / root column at the right
    };
    void setLook (const Look&);

    void refreshFromHost();                         // the recording changed (loaded, cleared, preset, A/B)
    void refresh (const EditorHost::Status&);       // ~30 Hz: markers (automation, macros) and the playhead
    void loadFile (const juce::File&);              // as if the file had been dropped here
    void browse();                                  // asks for a recording to load (asynchronous)

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override;
    void fileDragExit (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray& files, int, int) override;

    static bool isAudioFile (const juce::String& path);

private:
    class LoopButton;
    class RootReadout;
    enum class Grab { none, start, end, region };

    juce::Rectangle<float> plotArea() const;
    float xOf (float fraction) const;
    float fractionAt (float x) const;
    Grab grabAt (juce::Point<float>) const;
    void setMarkers (float start, float end);
    void writeMarker (juce::RangedAudioParameter&, bool& gestureOpen, float value);
    void endGestures();
    void rebuildWavePath();
    void showMessage (const juce::String&, bool isError);
    void timerCallback() override;
    juce::Font fontOf (float height, bool bold = false) const;

    UiContext& context;
    Look look;
    juce::RangedAudioParameter* startParam = nullptr;
    juce::RangedAudioParameter* endParam = nullptr;
    std::atomic<float>* startValue = nullptr;
    std::atomic<float>* endValue = nullptr;

    EditorHost::SampleDisplay display;
    juce::Path wavePath;
    juce::Rectangle<float> wavePathArea;

    std::unique_ptr<LoopButton> loopButton;
    std::unique_ptr<RootReadout> root;
    juce::TextButton loadButton, clearButton;
    std::unique_ptr<juce::FileChooser> chooser;

    float shownStart = -1.0f, shownEnd = -1.0f, shownPlayhead = -1.0f;
    juce::String message;
    bool messageIsError = false, dragOver = false;

    Grab grab = Grab::none;
    float grabStart = 0.0f, grabEnd = 1.0f, grabFraction = 0.0f;
    int grabSource = -1;
    bool startGestureOpen = false, endGestureOpen = false;     // a gesture opens on a parameter's first change
    float lastFine = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SampleEditor)
};

} // namespace skweepy::ui
