// The big panoramic window where the "Custom" oscillator wave is drawn, and its row of shape buttons.
#pragma once

#include "Controls.h"

namespace skweepy::ui
{

class WaveEditor : public juce::Component,
                   public juce::SettableTooltipClient
{
public:
    enum class Shape { sine, triangle, saw, square };

    explicit WaveEditor (UiContext&);

    void refreshFromHost();                   // the wave changed outside the editor (preset, A/B)
    void refresh();                           // ~30 Hz: shows the "Use on Osc 1" prompt when no oscillator plays the wave
    void loadShape (Shape);
    void smooth();                            // one periodic neighbour-averaging pass

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> plotArea() const;
    void drawTo (juce::Point<float> position, bool startOfStroke);
    void commit();

    UiContext& context;
    EditorHost::WaveShape wave {};
    juce::TextButton useButton;
    int lastIndex = -1;
    float lastValue = 0.0f;
    int shownInUse = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WaveEditor)
};

class WaveToolbar : public juce::Component
{
public:
    explicit WaveToolbar (WaveEditor&);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    std::array<juce::TextButton, 5> buttons;
};

} // namespace skweepy::ui
