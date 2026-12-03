// Oscillator 1's square window: the wavetable synth. It shows the chosen table as a stack of frames, front to
// back, with the frame it plays now lit (Position, plus where its envelopes to Position take it).
// Drag up and down (or across) to move through the table; double-click to go back to the first frame.
// Along the bottom: the table menu and the shape tool, which saves the lit frame as a shape for the angels.
#pragma once

#include "ShapeTool.h"

namespace skweepy::ui
{

class WavetableView : public juce::Component,
                      public juce::SettableTooltipClient
{
public:
    explicit WavetableView (UiContext&);
    ~WavetableView() override;

    struct Look
    {
        std::function<void (juce::Graphics&, juce::Rectangle<float> bounds)> drawWindow;
        juce::Colour trace { palette::teal }, text { palette::glassText }, textDim { palette::glassTextDim }, accent { palette::amber };
        std::function<juce::Font (float height, bool bold)> font;
    };
    void setLook (const Look&);

    void refresh();                                       // ~30 Hz: follows the table, position, sweep, voices and on/off
    EditorHost::WaveShape currentFrame() const;           // the lit frame, as 128 points (what Save as... stores)

    ShapeTool& getShapeTool() noexcept                    { return shapeTool; }
    juce::ComboBox& getTableMenu() noexcept               { return tableMenu; }

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    juce::Rectangle<float> plotArea() const;
    void setPosition (float);

    UiContext& context;
    Look look;
    std::atomic<float>* tableParam = nullptr;
    std::atomic<float>* positionParam = nullptr;
    std::array<std::atomic<float>*, numEnvelopes> envTargets {}, envAmounts {};
    std::atomic<float>* voicesParam = nullptr;
    std::atomic<float>* spreadParam = nullptr;
    std::atomic<float>* onParam = nullptr;

    juce::ComboBox tableMenu;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> tableAttachment;
    ShapeTool shapeTool;

    int shownTable = -1, shownVoices = -1, shownOn = -1;
    float shownPosition = -1.0f, shownSweep = -2.0f, shownSpread = -1.0f;
    float dragStart = 0.0f;
    bool dragging = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WavetableView)
};

} // namespace skweepy::ui
