// Lyrebird: the editor. Left: the rack, eight slots top to bottom in the order the sound goes through them. Each slot has its grip
// (drag it to move the slot), its switch, what it holds (click for the menu of every effect and defect), its mix and a meter.
// Right: the chosen slot opened up: its name, what it does and its six knobs; under them the rack's input, mix and output.
// The lyrebird's colours: copper light on a dark brown-black, cream controls; the defects glow rust red.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <memory>

#include "../../bass/ui/BitternLook.h"

namespace skweepy::lyre
{
class LyreProcessor;

inline bass::ui::Palette lyrePalette()
{
    bass::ui::Palette p;
    p.accent = juce::Colour (0xffd9884a);
    p.bgTop = juce::Colour (0xff1a130e);  p.bgBottom = juce::Colour (0xff050403);
    p.display = juce::Colour (0xff0c0907);  p.displayGrid = juce::Colour (0x1ce0b08a);  p.line = juce::Colour (0xfff2cfae);  p.fill = juce::Colour (0x3ad9884a);
    p.control = juce::Colour (0xfff7efe4);  p.trim = juce::Colours::black;  p.ink = juce::Colour (0xff1a130e);
    p.onFill = p.accent;  p.onInk = juce::Colours::white;
    p.title = juce::Colour (0xfff3d9bf);  p.label = juce::Colour (0xc8ffffff);
    p.shadow = juce::Colour (0x73000000);
    p.tone = { p.accent, juce::Colour (0xfffbf6ee), juce::Colour (0xffd4c8b8), p.ink, juce::Colours::black };
    return p;
}
inline juce::Colour defectColour()                          { return juce::Colour (0xffe0503e); }

class LyreEditor final : public juce::AudioProcessorEditor, private juce::Timer, private juce::ChangeListener
{
public:
    explicit LyreEditor (LyreProcessor&);
    ~LyreEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    // what the mouse does, without it (for the check tool)
    void selectSlot (int slot);
    int selectedSlot() const;
    void pickType (int slot, int type);                    // as if chosen from the slot's menu
    void dragSlot (int from, int to);                      // as if the slot's grip were dragged there
    void clickRandom (bool defects);
    juce::String shownPresetName() const;
    juce::String shownSlotName (int slot) const;
    juce::String shownTitle() const;                       // the name over the opened slot
    juce::StringArray shownKnobLabels() const;             // the opened slot's knobs, as labelled (empty: hidden)
    int countControls() const;
    void refreshForTests();

    static constexpr int baseWidth = 1180, baseHeight = 740;

private:
    class Content;
    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    LyreProcessor& proc;
    bass::ui::BitternLook look { lyrePalette() };
    std::unique_ptr<Content> content;
    std::unique_ptr<juce::TooltipWindow> tips;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LyreEditor)
};

} // namespace skweepy::lyre
