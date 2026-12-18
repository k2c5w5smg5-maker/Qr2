// The celestial view's controls: the pre-rendered knob, the crystal orb switch, gold faders, the wave gems
// and the macro knobs. Each is bound to its parameter through an attachment, exactly like the trailer's.
#pragma once

#include "CelestialArt.h"

namespace skweepy::ui::celestial
{

//==============================================================================
// The pre-rendered gold and marble knob (101 frames), with its name above and its value below.
class FilmKnob : public juce::Component
{
public:
    FilmKnob (UiContext&, const ArtLoader&, const juce::String& paramId, const juce::String& name,
              const juce::String& tooltip, int knobSize = 56);
    ~FilmKnob() override;

    static int heightFor (int knobSize)                     { return knobSize + 32; }
    int getKnobSize() const noexcept                        { return knobSize; }
    const juce::String& getParamId() const noexcept         { return paramId; }

    void setDimmed (bool);
    void setMacros (const std::vector<int>&);               // small coloured marks: the macros that move this knob
    void setNameColour (juce::Colour);
    void setTooltip (const juce::String& text)             { dial.setTooltip (text); }

    // Map mode: while a macro is being mapped, a click on the knob maps it to that macro (or unmaps it).
    // macro -1 ends map mode; knobs that cannot be mapped (canMap false) dim instead.
    void setMapMode (int macro, bool canMap);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Dial : juce::Slider
    {
        void paint (juce::Graphics&) override {}
    };

    const ArtLoader& art;
    const juce::String paramId, name, upperName;
    const int knobSize;
    juce::Colour nameColour { colour::gold };
    std::vector<int> macros;
    juce::Rectangle<float> knobArea, nameArea, valueArea;
    SpriteCache sprite;

    class MapOverlay;
    UiContext& context;
    int mapMacro = -1;
    bool mapAllowed = false;

    Dial dial;
    std::unique_ptr<MapOverlay> mapOverlay;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FilmKnob)
};

//==============================================================================
// The crystal orb in its gold cup: an on/off switch, with an optional caption beside it.
class OrbSwitch : public juce::ToggleButton
{
public:
    OrbSwitch (UiContext&, const ArtLoader&, const juce::String& paramId, const juce::String& caption, const juce::String& tooltip);
    ~OrbSwitch() override;

    int getIdealWidth (int height) const;
    void setCaptionSize (float);

    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

    // draws the orb alone into `area`
    static void drawOrb (juce::Graphics&, const ArtLoader&, SpriteCache&, juce::Rectangle<float> area, bool on, bool highlighted);

private:
    const ArtLoader& art;
    SpriteCache sprite;
    float captionSize = 12.0f;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OrbSwitch)
};

//==============================================================================
// A vertical fader: a dark slot with a gold rim and the pre-rendered gold cap. Name above, value below.
class GoldFader : public juce::Component
{
public:
    GoldFader (UiContext&, const ArtLoader&, const juce::String& paramId, const juce::String& name, const juce::String& tooltip);
    ~GoldFader() override;

    void setDimmed (bool);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    class Track;

    const juce::String name;
    std::unique_ptr<Track> track;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GoldFader)
};

//==============================================================================
// One gem per wave an oscillator can play; the lit gem is the wave it plays, in that wave's colour.
class WaveGems : public juce::Component
{
public:
    WaveGems (UiContext&, int osc, std::vector<int> waves);
    ~WaveGems() override;

    // called before switching to a wave; return false to do something else instead (e.g. Sample with nothing loaded)
    std::function<bool (int wave)> onChoose;

    void setDimmed (bool);
    int getSelectedWave() const noexcept                    { return selected; }
    void resized() override;

private:
    class Gem;

    UiContext& context;
    std::vector<std::unique_ptr<Gem>> gems;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    int selected = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WaveGems)
};

void drawWaveGlyph (juce::Graphics&, int wave, juce::Rectangle<float> area, juce::Colour, float thickness);

//==============================================================================
// A macro knob, with a MAP button under it (click it, then click the knobs the macro should move) and a chip
// that counts what it moves (click it for the list, with a depth for each).
class MacroKnob : public juce::Component
{
public:
    MacroKnob (UiContext&, const ArtLoader&, int macro, int knobSize);
    ~MacroKnob() override;

    static int heightFor (int knobSize)                     { return FilmKnob::heightFor (knobSize) + 22; }

    void refresh();                                         // re-reads what the macro moves (from the MacroHub)
    std::function<void (int macro, juce::Rectangle<int> chipInParent)> onShowTargets;
    FilmKnob& getKnob() noexcept                            { return knob; }

    void resized() override;

private:
    class MapButton;
    class CountChip;

    UiContext& context;
    const int macro, knobSize;
    FilmKnob knob;
    std::unique_ptr<MapButton> mapButton;
    std::unique_ptr<CountChip> chip;
    juce::StringArray targets;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MacroKnob)
};

} // namespace skweepy::ui::celestial
