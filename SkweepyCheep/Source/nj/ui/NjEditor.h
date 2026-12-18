// Nightjar: the editor. A bar on top (preset, save, random, DX7 import, loudness), eight pages under it, and a keyboard along the bottom.
//   EASY      the eight macros, the morph pad (four stored sounds at its corners), the scope / spectrum, and chance (mutate, or one
//             section made again)
//   MATRIX    the 8 x 8 FM matrix: who modulates whom, feedback on the diagonal, and what each operator sends to the output
//   OPERATORS one operator at a time: wave, ratio or fixed frequency, levels, key and velocity scaling and the key curve; X and Z have their own
//   ENVELOPES each operator's envelope, the pitch envelope and the mod envelope, drawn: drag the points, double-click to add or take out
//   MOD       two LFOs and twelve modulation slots          ARP     the arpeggiator and its 32-step pattern
//   EFFECTS   eight of Lyrebird's effects                    VOICE   polyphony, unison, glide, drift, tuning and volume,
//                                                                    and the wind controller switch (NuRAD, EWI)
// A right-click on any knob or slider offers MIDI Learn and Forget MIDI.
// MAP (the pill beside the loudness pill) connects a controller or a modulator to any control. Every knob, slider, menu and switch
// names its parameter. In the pictures each part stands for one: a square of the matrix, an envelope's points (level), lines
// (curve) and the strip under each line (time), a key of the key curve, the morph pad (left-right; its side strips: up-down).
// The nightjar's colours: a moonlit indigo night, pale silver controls, an amber glow like its eye in a torch beam.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include <memory>

#include "../../bass/ui/BitternLook.h"

namespace skweepy::nj
{
class NjProcessor;

inline bass::ui::Palette nightjarPalette()
{
    bass::ui::Palette p;
    p.accent = juce::Colour (0xffe8a94a);
    p.bgTop = juce::Colour (0xff141a2e);  p.bgBottom = juce::Colour (0xff05070d);
    p.display = juce::Colour (0xff0a0e1a);  p.displayGrid = juce::Colour (0x1cb8c4e8);  p.line = juce::Colour (0xffe9edf8);  p.fill = juce::Colour (0x3ae8a94a);
    p.control = juce::Colour (0xffe6eaf4);  p.trim = juce::Colours::black;  p.ink = juce::Colour (0xff141a2e);
    p.onFill = p.accent;  p.onInk = juce::Colour (0xff141a2e);
    p.title = juce::Colour (0xffdfe5f5);  p.label = juce::Colour (0xc8ffffff);
    p.shadow = juce::Colour (0x73000000);
    p.tone = { p.accent, juce::Colour (0xfff4f6fb), juce::Colour (0xffc3cadb), p.ink, juce::Colours::black };
    return p;
}

class NjEditor final : public juce::AudioProcessorEditor, private juce::Timer, private juce::ChangeListener, public juce::FileDragAndDropTarget
{
public:
    explicit NjEditor (NjProcessor&);
    ~NjEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int, int) override;

    // what the mouse does, without it (for the check tool)
    static juce::StringArray pageNames();
    void showPage (int page);
    int shownPage() const;
    void selectOperator (int op);
    void selectEnvelope (int env);
    void clickRandom();
    juce::String shownPresetName() const;
    juce::String shownMessage() const;                     // the last line written in the bar (DX7 import results)
    int countControls() const;
    void refreshForTests();
    void clickMutate (float amount);
    void clickSection (int section);                        // NjProcessor::Section
    bool offersMidiLearn (const juce::String& paramId);     // a knob or slider for it answers a right-click
    void chooseFromLearnMenu (const juce::String& paramId, int choice);   // 1 MIDI Learn (or stop), 2 Forget MIDI
    bool outputViewHasData() const;

    static constexpr int baseWidth = 1200, baseHeight = 780;

private:
    class Content;
    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    NjProcessor& proc;
    bass::ui::BitternLook look { nightjarPalette() };
    std::unique_ptr<Content> content;
    std::unique_ptr<juce::TooltipWindow> tips;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NjEditor)
};

} // namespace skweepy::nj
