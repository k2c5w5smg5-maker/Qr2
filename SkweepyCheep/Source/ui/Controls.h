// Building blocks: parameter knob with macro badges, marker-light toggle, choice plate, small displays.
#pragma once

#include "TrailerLookAndFeel.h"
#include "../EditorHost.h"
#include "../Parameters.h"

namespace skweepy::ui
{

class ParamKnob;

//==============================================================================
// Keeps every knob's macro badges/arcs in step with the host, and runs the click-to-map mode.
class MacroHub
{
public:
    MacroHub (EditorHost&, juce::AudioProcessorValueTreeState&);

    void addKnob (ParamKnob&);
    void removeKnob (ParamKnob&);

    void refresh();                                        // re-read the mappings from the host
    void pollValues();                                     // ~30 Hz: follow the macro knobs

    int  getMapMode() const noexcept                       { return mapMode; }   // macro being mapped, or -1
    void setMapMode (int macroOrMinusOne);
    void toggleMapping (const juce::String& paramId);      // for the macro in map mode
    void removeMapping (int macro, const juce::String& paramId);
    void setDepth (int macro, const juce::String& paramId, float depth);

    int countFor (int macro) const;
    std::vector<EditorHost::MacroMapping> targetsOf (int macro) const;

    std::function<void()> onChange;                        // mappings or map mode changed

private:
    void pushToKnobs();

    EditorHost& host;
    std::vector<ParamKnob*> knobs;
    std::vector<EditorHost::MacroMapping> mappings;
    std::array<std::atomic<float>*, (size_t) numMacros> macroParams {};
    std::array<float, (size_t) numMacros> macroValues {};
    int mapMode = -1;
};

struct UiContext
{
    EditorHost& host;
    juce::AudioProcessorValueTreeState& params;
    MacroHub& macros;
};

void setParameterWithGesture (juce::AudioProcessorValueTreeState&, const juce::String& paramId, float plainValue);

//==============================================================================
// A rotary knob bound to one parameter: name, pointer, value arc and value text always visible.
class ParamKnob : public juce::Component
{
public:
    enum class Style { nameAbove, valueBelow, textRight };

    ParamKnob (UiContext&, const juce::String& paramId, const juce::String& name,
               const juce::String& tooltip, Style = Style::nameAbove);
    ~ParamKnob() override;

    const juce::String& getParamId() const noexcept        { return paramId; }

    void setAccent (juce::Colour);
    void setChrome (bool);
    void setCapDot (juce::Colour, const juce::String& text);
    void setDimmed (bool);

    struct MacroArc
    {
        int macro = 0;
        float depth = 0.0f, value = 0.0f;
        bool operator== (const MacroArc& o) const noexcept
        {
            return macro == o.macro && juce::approximatelyEqual (depth, o.depth) && juce::approximatelyEqual (value, o.value);
        }
    };

    void setMacroArcs (const std::vector<MacroArc>&);
    void setMapMode (int macro, bool canMap);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Dial : juce::Slider
    {
        void paint (juce::Graphics&) override {}
    };

    class Badges;
    class MapOverlay;

    UiContext& context;
    const juce::String paramId, name;
    const Style style;
    juce::Colour accent { palette::amberDeep }, capDot;
    juce::String capText;
    bool chrome = false;
    float arcFrom = 0.0f;
    std::vector<MacroArc> arcs;
    juce::Rectangle<float> knobArea, nameArea, valueArea;

    Dial dial;
    std::unique_ptr<Badges> badges;
    std::unique_ptr<MapOverlay> mapOverlay;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ParamKnob)
};

//==============================================================================
// On/off marker light bound to a bool parameter. Glows amber when on.
class LampToggle : public juce::ToggleButton
{
public:
    enum class TextStyle { title, label, number };

    LampToggle (UiContext&, const juce::String& paramId, const juce::String& text, TextStyle, const juce::String& tooltip);

    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
    int getIdealWidth() const;

private:
    const TextStyle textStyle;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
};

//==============================================================================
// Stamped-plate menu bound to a choice parameter, with an optional small caption inside the plate.
class ChoiceBox : public juce::ComboBox
{
public:
    ChoiceBox (UiContext&, const juce::String& paramId, const juce::String& caption, const juce::String& tooltip);

private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
};

//==============================================================================
// Small live drawing of an ADSR envelope behind glass.
class EnvelopeView : public juce::Component, public juce::SettableTooltipClient
{
public:
    EnvelopeView (juce::AudioProcessorValueTreeState&, const juce::String& attackId, const juce::String& decayId,
                  const juce::String& sustainId, const juce::String& releaseId);

    void refresh();                                        // repaints only when a value has moved
    void paint (juce::Graphics&) override;

private:
    std::array<juce::RangedAudioParameter*, 4> params {};
    std::array<float, 4> shown {};
};

// Breath response curve (output = breath ^ curve) behind glass, with a dot riding it at the current level.
class BreathCurveView : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit BreathCurveView (juce::AudioProcessorValueTreeState&);

    void refresh (float level);
    void paint (juce::Graphics&) override;

private:
    juce::RangedAudioParameter* curveParam = nullptr;
    float shownCurve = -1.0f, shownLevel = -1.0f;
};

//==============================================================================
// The belt-line stripe along the body: fills with warm light as breath (or key velocity) rises.
class BeltMeter : public juce::Component
{
public:
    BeltMeter();

    void setLevel (float newLevel);
    void paint (juce::Graphics&) override;

private:
    float level = 0.0f;
};

void makeUnfocusable (juce::Component&);                   // so typing always reaches the on-screen keyboard

inline constexpr float dimmedAlpha = 0.5f;                 // controls of a section that is switched off

} // namespace skweepy::ui
