// Three identical oscillator rows (on/off light, wave menu, level, pitch, fine) plus the shared knobs.
#pragma once

#include "Controls.h"

namespace skweepy::ui
{

class OscillatorBank : public juce::Component
{
public:
    explicit OscillatorBank (UiContext&);
    ~OscillatorBank() override;

    void refresh();                           // dims the rows that are switched off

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
