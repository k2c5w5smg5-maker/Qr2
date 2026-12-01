// A small glass wave window inside each oscillator row. It always shows the wave that oscillator plays
// (sine, triangle, saw, square at the current pulse width, the drawn wave, or the sample), and drawing
// in it edits that oscillator's own wave: the first stroke starts from the shape it was playing and
// switches the oscillator to Custom (and on, if it was off).
#pragma once

#include "Controls.h"

namespace skweepy::ui
{

class WaveEditor : public juce::Component,
                   public juce::SettableTooltipClient
{
public:
    WaveEditor (UiContext&, int oscIndex);

    void refreshFromHost();                   // the drawn wave or the sample changed outside the editor (preset, A/B, load)
    void refresh();                           // ~30 Hz: follows the oscillator's wave menu, on/off and pulse width
    void smooth();                            // one periodic neighbour-averaging pass over the drawn wave

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    enum Wave { sine = 0, triangle, saw, square, custom, sample };

    juce::Rectangle<float> plotArea() const;
    void beginEditing();                      // switch the oscillator to Custom, starting from what it plays now
    void drawTo (juce::Point<float> position, bool startOfStroke);
    void commit();
    EditorHost::WaveShape shapeFor (int wave) const;

    UiContext& context;
    const int osc;
    std::atomic<float>* waveParam = nullptr;
    std::atomic<float>* onParam = nullptr;
    std::atomic<float>* pulseParam = nullptr;

    EditorHost::WaveShape drawn {};           // this oscillator's Custom wave
    std::vector<float> samplePeaks;
    juce::TextButton smoothButton;

    int shownWave = -1, shownOn = -1;
    float shownPulse = -1.0f;
    int lastIndex = -1;
    float lastValue = 0.0f;
    bool editing = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WaveEditor)
};

} // namespace skweepy::ui
