// Woodpecker: the editor. Left: what the repeats are doing (the picture), the two large knobs STUTTER and REFRESH, the on and
// freeze buttons, depth / swing / mix / volume, and the four moves (roll, pitch, reverse, tape stop). Right: the 24 effects, eight
// rows of three, each with its switch, two knobs and an ADVANCED button that opens its pop-up (a MAIN and an ADVANCED tab). Along the bottom: how it is triggered, a few keys, and a box that sets the
// controls from plain words. In the top bar, beside the loudness pill: the MAP pill, which opens the panel that connects a MIDI
// controller or a modulator to any control here. Bittern's night look in its own colours: forest green light on black, cream controls, and grains
// everywhere - the window is grained, a dial's arc is a ring of grains, and the picture draws the sound as grains.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include <memory>

#include "../../bass/ui/BitternLook.h"

namespace skweepy::stut
{
class StutProcessor;

// forest green light on black glass, cream controls in a black trim; the woodpecker's red for the one thing that moves
inline bass::ui::Palette forestPalette()
{
    bass::ui::Palette p;
    p.accent = juce::Colour (0xff228b22);
    p.bgTop = juce::Colour (0xff0b160e);  p.bgBottom = juce::Colour (0xff020503);
    p.display = juce::Colour (0xff040906);  p.displayGrid = juce::Colour (0x1c8fe0a0);  p.line = juce::Colour (0xffb4ecbb);  p.fill = juce::Colour (0x3a228b22);
    p.control = juce::Colour (0xfff8f5ea);  p.trim = juce::Colours::black;  p.ink = juce::Colour (0xff0a1a0f);
    p.onFill = p.accent;  p.onInk = juce::Colours::white;
    p.title = juce::Colour (0xffc4ecc9);  p.label = juce::Colour (0xc8ffffff);
    p.shadow = juce::Colour (0x73000000);
    p.tone = { p.accent, juce::Colour (0xfffbf8ee), juce::Colour (0xffc6cbb6), p.ink, juce::Colours::black };
    p.grains = true;
    return p;
}
inline juce::Colour crestRed()                             { return juce::Colour (0xffe5383b); }

class StutEditor final : public juce::AudioProcessorEditor, private juce::Timer, private juce::ChangeListener
{
public:
    explicit StutEditor (StutProcessor&);
    ~StutEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    // what the mouse and the keyboard do, without them (for the check tool)
    juce::String describe (const juce::String& words);     // types the words into the box and presses GO; returns the reply shown
    void clickModule (int module);
    void clickAdvanced (int module);                       // the ADVANCED button on an effect's tile
    void openEffect (int module, int tab);                 // an effect's pop-up, on its MAIN (0) or ADVANCED (1) tab
    void closeEffect();
    int shownEffect() const;                               // the effect whose pop-up is open, or -1
    int shownEffectTab() const;
    void clickRandom();
    void clickLearn();
    juce::String shownPresetName() const;
    juce::String shownStutter() const;
    juce::String shownRefresh() const;
    juce::String shownStatus() const;
    juce::String shownLearn() const;
    int countRepeatsDrawn() const;
    int countControls() const;
    void refreshForTests();

    static constexpr int baseWidth = 1240, baseHeight = 780;

private:
    class Content;
    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    StutProcessor& proc;
    bass::ui::BitternLook look { forestPalette() };
    std::unique_ptr<Content> content;
    std::unique_ptr<juce::TooltipWindow> tips;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StutEditor)
};

} // namespace skweepy::stut
