// The glass wave window inside each oscillator row. It always shows the wave that oscillator plays
// (sine, triangle, saw, square at the current pulse width, or its drawn wave), and drawing in it edits
// that oscillator's own wave: the first stroke starts from the shape it was playing and switches the
// oscillator to Custom (and on, if it was off). Dropping an audio file on it (or the load button) turns
// the recording into the oscillator's wave, which can then be redrawn. The shape tool along the bottom saves
// the wave as a named shape and loads saved ones.
#pragma once

#include "ShapeTool.h"

namespace skweepy::ui
{

class WaveEditor : public juce::Component,
                   public juce::SettableTooltipClient,
                   public juce::FileDragAndDropTarget,
                   private juce::Timer
{
public:
    WaveEditor (UiContext&, int oscIndex);

    // How the window is drawn. The default is the trailer's chrome-framed teal glass; the celestial view
    // passes its own frame and colours.
    struct Look
    {
        std::function<void (juce::Graphics&, juce::Rectangle<float> bounds)> drawWindow;   // frame and glass
        std::function<juce::Colour (int wave)> traceColour;                                // null: teal, paler for the stock waves
        juce::Colour text { palette::glassText }, textDim { palette::glassTextDim }, accent { palette::amber };
    };
    void setLook (const Look&);

    std::function<void()> onRecordingLoaded;  // after a recording was loaded successfully

    void loadShape (const EditorHost::WaveShape&);   // plays this shape as the oscillator's drawn wave
    ShapeTool& getShapeTool() noexcept        { return shapeTool; }

    void refreshFromHost();                   // the drawn wave changed outside the editor (preset, A/B)
    void refresh();                           // ~30 Hz: follows the oscillator's wave menu, on/off and pulse width
    void smooth();                            // one periodic neighbour-averaging pass over the drawn wave

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override;
    void fileDragExit (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray& files, int, int) override;

private:
    enum Wave { sine = 0, triangle, saw, square, custom };

    juce::Rectangle<float> plotArea() const;
    void beginEditing();                      // switch the oscillator to Custom, starting from what it plays now
    void drawTo (juce::Point<float> position, bool startOfStroke);
    void commit();
    EditorHost::WaveShape shapeFor (int wave) const;
    void loadFile (const juce::File&);
    void browse();
    void showMessage (const juce::String&, bool isError);
    void timerCallback() override;

    UiContext& context;
    const int osc;
    Look look;
    std::atomic<float>* waveParam = nullptr;
    std::atomic<float>* onParam = nullptr;
    std::atomic<float>* pulseParam = nullptr;

    EditorHost::WaveShape drawn {};           // this oscillator's Custom wave
    juce::TextButton smoothButton, loadButton;
    ShapeTool shapeTool;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String message;                     // shown for a few seconds after loading a sample
    bool messageIsError = false, dragOver = false;

    int shownWave = -1, shownOn = -1;
    float shownPulse = -1.0f;
    int lastIndex = -1;
    float lastValue = 0.0f;
    bool editing = false;
    int drawingSource = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WaveEditor)
};

} // namespace skweepy::ui
