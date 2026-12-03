// One oscillator's four grid envelopes. The drop-down picks which one the grid shows (all four run on every note);
// beside it, what that envelope moves (its target), SYNC (time in notes at the host tempo instead of seconds) and the
// envelope library (save as, load, delete). The amount knobs belong to the face that owns the panel (so they look like
// its other knobs and can be mapped to macros); the panel shows the one for the envelope on the grid.
#pragma once

#include "EnvelopeGrid.h"
#include "ShapeTool.h"

namespace skweepy::ui
{

class EnvelopePanel : public juce::Component
{
public:
    // amountKnobs: one per envelope, owned by the caller and bound to envParam (osc, e, "Amount")
    EnvelopePanel (UiContext&, int oscIndex, std::array<juce::Component*, numEnvelopes> amountKnobs);
    ~EnvelopePanel() override;

    struct Look
    {
        EnvelopeGrid::Look grid;
        std::array<juce::Colour, numEnvelopes> colours { juce::Colours::gold, juce::Colours::skyblue, juce::Colours::salmon, juce::Colours::lightgreen };
    };
    void setLook (const Look&);

    void select (int env);                                // 0..3: the envelope on the grid
    int  getSelected() const noexcept                     { return selected; }
    EnvelopeGrid& getGrid() noexcept                      { return grid; }
    ShapeTool& getLibrary() noexcept                      { return library; }

    void refresh();                                       // ~30 Hz: targets in the menu, the play marker, on/off
    void refreshFromHost();                               // the shapes changed outside the editor (preset, A/B)

    void resized() override;

    static constexpr int stripHeight = 26, knobColumn = 66;

private:
    void updateMenuTexts();
    juce::String targetName (int env) const;

    UiContext& context;
    const int osc;
    int selected = 0;
    Look look;

    juce::ComboBox envSelect;
    std::array<juce::ComboBox, numEnvelopes> targets;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>, numEnvelopes> targetAttachments;
    std::array<juce::Component*, numEnvelopes> amountKnobs;
    std::array<std::atomic<float>*, numEnvelopes> targetParams {}, amountParams {};
    std::atomic<float>* onParam = nullptr;
    juce::TextButton sync { "SYNC" };
    ShapeTool library;
    EnvelopeGrid grid;

    std::array<int, numEnvelopes> shownTargets { -1, -1, -1, -1 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EnvelopePanel)
};

} // namespace skweepy::ui
