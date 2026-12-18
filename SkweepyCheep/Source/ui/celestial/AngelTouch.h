// Makes one being playable: it lies over the being and finds the part under the mouse (see AngelParts.h). Hovering
// a part lights it up and tells what it does; dragging it plays its two parameters (up and down, sideways), a tap
// does the part's own thing, and a double-click puts both parameters back. While a macro is being mapped, a click
// maps the part's up-and-down parameter to it.
//
// For the MAP panel each part is also a small control of its own (a Spot) that names the part's up-and-down
// parameter: a modulator dragged onto the part connects to it. While the panel is open a press on a part picks that
// parameter and plays nothing.
#pragma once

#include "../Controls.h"

namespace skweepy::ui::celestial
{

class AngelTouch : public juce::Component,
                   public juce::TooltipClient
{
public:
    // being: 0 the tongue, 1 the ophan, 2 the seraph; diameter: of the being in design units (the component is
    // a square around it, of any size)
    AngelTouch (UiContext&, int being, float diameter);
    ~AngelTouch() override;

    void tick();                                     // ~30 Hz: fades the touch light out

    int partAt (juce::Point<float> local) const;     // -1 where there is no part

    // what a drag and a tap do (also used by the tests): up and across are fractions of each parameter's range
    void touch (int part, float up, float across);
    void tap (int part);
    void reset (int part);                           // what a double-click does
    void showPart (int part, bool pressed);          // light a part up as if hovered or pressed (-1: none), for previews

    void paint (juce::Graphics&) override;
    void resized() override;
    bool hitTest (int x, int y) override;
    juce::String getTooltip() override;

    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    class Spot;

    bool mapIsPicking() const;                       // the MAP panel is open: a press picks, it does not play
    juce::RangedAudioParameter* param (const char* paramId) const;
    juce::Point<float> toUnits (juce::Point<float> local) const;
    juce::AffineTransform unitsToLocal() const;
    void begin (int part);                           // the gestures of a drag
    void moveTo (float up, float across);            // fractions of the range from where the drag began
    void end();
    void switchOn (int part);
    void setHover (int part);

    UiContext& context;
    const int being;
    const float diameter;

    int hover = -1, active = -1, lit = -1;
    bool dragging = false, switched = false;
    float startUp = 0.0f, startAcross = 0.0f;
    float glow = 0.0f;                               // the light of the last touch, fading
    std::vector<std::unique_ptr<Spot>> spots;        // one per part, for the MAP

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AngelTouch)
};

} // namespace skweepy::ui::celestial
