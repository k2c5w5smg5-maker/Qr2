// Songbird: the editor. Night only: a warm canary yellow on deep blue-black glass, white controls in a black trim.
// Top: the name, setups, mode, input meter, calibrate and panic. Then the pitch roll: what it hears (a thin line), the notes it
// plays (bars) on a keyboard that lights the key's notes. Below: five pages - Play, Chords & Bend, Triggers, Controllers,
// Sound & Setup.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <memory>

#include "../../bass/ui/BitternLook.h"

namespace skweepy::song
{
class SongProcessor;

inline bass::ui::Palette canaryPalette()
{
    bass::ui::Palette p;
    p.accent = juce::Colour (0xffffc928);
    p.bgTop = juce::Colour (0xff10162a);  p.bgBottom = juce::Colour (0xff04060d);
    p.display = juce::Colour (0xff060a16);  p.displayGrid = juce::Colour (0x1cffd977);  p.line = juce::Colour (0xffffe08a);  p.fill = juce::Colour (0x38ffc928);
    p.control = juce::Colours::white;  p.trim = juce::Colours::black;  p.ink = juce::Colour (0xff10162a);
    p.onFill = p.accent;  p.onInk = juce::Colour (0xff10162a);
    p.title = juce::Colour (0xffffe6a3);  p.label = juce::Colour (0xc8ffffff);
    p.shadow = juce::Colour (0x73000000);
    p.tone = { p.accent, juce::Colours::white, juce::Colour (0xffc9cdd6), p.ink, juce::Colours::black };
    return p;
}
inline juce::Colour songCoral()   { return juce::Colour (0xffff7a59); }

class SongEditor final : public juce::AudioProcessorEditor, private juce::Timer, private juce::ChangeListener
{
public:
    explicit SongEditor (SongProcessor&);
    ~SongEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    // for the check tool
    void showPage (int page);
    int currentPage() const;
    static juce::StringArray pageNames();
    juce::String shownPresetName() const;
    juce::String shownNote() const;
    juce::String shownPad (int pad) const;
    int countControls() const;
    juce::StringArray controlledParameters() const;
    void clickTrain (int pad);
    void refreshForTests();
    int openRecordingForTests (const juce::File& recording, const juce::File& midiOut, int gridId);   // notes found (< 0: failed)
    bool recordingShown() const;
    bool acceptsDroppedFile (const juce::String& path) const;

    static constexpr int baseWidth = 1240, baseHeight = 820;

private:
    class Content;
    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    SongProcessor& proc;
    bass::ui::BitternLook look { canaryPalette() };
    std::unique_ptr<Content> content;
    std::unique_ptr<juce::TooltipWindow> tips;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SongEditor)
};

} // namespace skweepy::song
