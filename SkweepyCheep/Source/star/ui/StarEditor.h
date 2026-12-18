// Magpipes: the editor, dressed as a flying saucer from an old science-fiction film. Up top a chrome band with running lights that
// glow with what is playing, a glass dome where the oscillators' waves are drawn in phosphor green, the preset browser, SAVE, INIT,
// UNDO and REDO on the left and the output on the right. Everything else is on one screen: a tile for each part of the synth (the
// eight oscillators, PM and noise, the inserts, filter, amp, routing, modulators, performers, matrix, effects and voices), each opening
// a pop-up with every control of that part; then the sixteen macros and a keyboard.
// A parameter that has no control on any of these gets one on a MORE sheet (StarMore.h). Today there is no such parameter.
// Night only: deep space with stars, chrome controls in a black trim, phosphor green light, amber running lights.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include <memory>

#include "../../bass/ui/BitternLook.h"

namespace skweepy::star
{
class StarProcessor;

// deep space, phosphor green light, chrome caps in a black trim
inline bass::ui::Palette ufoPalette()
{
    bass::ui::Palette p;
    p.accent = juce::Colour (0xff3dffb0);
    p.bgTop = juce::Colour (0xff060a12);  p.bgBottom = juce::Colour (0xff010204);
    p.display = juce::Colour (0xff020806);  p.displayGrid = juce::Colour (0x1c7dffc8);  p.line = juce::Colour (0xffa6ffdb);  p.fill = juce::Colour (0x333dffb0);
    p.control = juce::Colour (0xffe9edf2);  p.trim = juce::Colours::black;  p.ink = juce::Colour (0xff0b1014);
    p.onFill = juce::Colour (0xff1fbf82);  p.onInk = juce::Colours::white;
    p.title = juce::Colour (0xffc8ffe9);  p.label = juce::Colour (0xccffffff);
    p.shadow = juce::Colour (0x80000000);
    p.tone = { p.accent, juce::Colour (0xfff4f7fa), juce::Colour (0xff8f99a4), p.ink, juce::Colours::black };
    return p;
}
inline juce::Colour runningLight()                     { return juce::Colour (0xffffb347); }

class StarEditor final : public juce::AudioProcessorEditor, private juce::Timer, private juce::ChangeListener
{
public:
    explicit StarEditor (StarProcessor&);
    ~StarEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    // what the mouse does, without it (for the check tool)
    void showPage (int page);                          // opens that pop-up (pageNames() order); -1 closes it
    int currentPage() const;                           // the open pop-up, or -1 for the main screen
    int pageCount() const;                             // the eleven pop-ups, and after them the MORE sheets (none when every parameter has its place)
    juce::StringArray pageParameters() const;          // the parameters the main screen, the eleven pop-ups, the deck and the pills hold
    juce::StringArray moreParameters() const;          // the parameters that have their control on a MORE sheet
    void pretendUnclaimedForTests (const juce::StringArray& ids);   // makes the MORE sheets again, as if no page claimed these parameters
    static const juce::StringArray& pageNames();
    juce::String shownPresetName() const;
    int countControls() const;                         // controls tied to a parameter, on the screen and in every pop-up
    juce::StringArray controlledParameters() const;    // their parameter ids
    void selectModulator (int slot);
    void selectPerformer (int perf);
    void selectOscillator (int osc);
    juce::Rectangle<int> patchCell (int dst, int src) const;   // a cell of the routing pop-up's patch grid, in the editor's coordinates
    void drawStep (int step, float value);             // as if the step's bar were dragged to this height
    void refreshForTests();

    static constexpr int baseWidth = 1280, baseHeight = 900;

private:
    class Content;
    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    StarProcessor& proc;
    bass::ui::BitternLook look { ufoPalette() };
    std::unique_ptr<Content> content;
    std::unique_ptr<juce::TooltipWindow> tips;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StarEditor)
};

} // namespace skweepy::star
