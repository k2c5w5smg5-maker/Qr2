// Three identical oscillator rows (on/off light, wave menu, its own wave window, level, pitch, fine)
// plus the knobs shared by all three.
#pragma once

#include "Controls.h"

namespace skweepy::ui
{

class OscillatorBank : public juce::Component
{
public:
    explicit OscillatorBank (UiContext&);
    ~OscillatorBank() override;

    void refresh();                           // dims the rows that are switched off, follows each wave window
    void refreshFromHost();                   // drawn waves changed (preset, A/B)
    void loadWaveFile (int osc, const juce::File&);   // as if the file had been dropped on that oscillator's wave

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Row;

    UiContext& context;
    std::vector<std::unique_ptr<Row>> rows;
    ParamKnob pulseWidth, noise, octave;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OscillatorBank)
};

} // namespace skweepy::ui
