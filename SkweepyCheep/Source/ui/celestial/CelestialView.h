// The face of the instrument: oscillator 1 is an all-tasting tongue in a golden ring (a wavetable synth with its
// square table window), oscillators 2 and 3 are two angels, each with its own square wave window and shape tool;
// pre-rendered 3D knobs, orbs and faders for everything else (macros with their Map buttons among them), the sound
// page (LFO, Growl, Breath & MIDI, the output scope), and an ivory and gold keyboard along the bottom.
#pragma once

#include "../Controls.h"

namespace skweepy::ui
{

namespace celestial { class CelestialLookAndFeel; }

class CelestialView : public juce::Component,
                      private juce::ChangeListener
{
public:
    explicit CelestialView (EditorHost&);
    ~CelestialView() override;

    void tick();                              // ~30 Hz while visible: status, controls, what the beings should show

    void dropRecording (int osc, const juce::File&);   // as if the file had been dropped on an angel's wave window
    void enterMapMode (int macro);                      // as if the macro's MAP had been pressed (-1: done)
    void showMacroTargets (int macro);                  // as if the macro's count chip had been pressed

    // the beings' parts (see celestial/AngelParts.h): which part is at a point of the view (-1: none), and what a
    // drag (up and across in fractions of each parameter's range), a tap and a double-click on one do
    int angelPartAt (int osc, juce::Point<float> point) const;
    void touchAngel (int osc, int part, float up, float across);
    void tapAngel (int osc, int part);
    void resetAngel (int osc, int part);
    void showAngelPart (int osc, int part, bool pressed);      // light it up as if hovered or pressed (-1: none)

    // the sound page (LFO, Growl, Breath & MIDI, the output) over the lower controls
    void setSoundPage (bool visible);
    bool isSoundPageVisible() const;

    void paint (juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override;
    void mouseDown (const juce::MouseEvent&) override;

    // what the view costs, for measurements
    struct Measurements
    {
        size_t artBytes = 0;                  // decoded sprites, the beings' frames and the background
        size_t frameBytes = 0;                // the beings' blended, recoloured frames
        double worstCompositeMs = 0.0;        // blending and recolouring one being's frame
        double worstTickMs = 0.0;
        double firstPaintWaitMs = 0.0;        // time the first paint waited for the artwork
    };
    Measurements measure() const;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void mapModeChanged();                    // mappings or map mode changed: marks, overlays, banner
    void animate (bool fromVBlank);           // moves the beings on: at each display refresh, or from tick() without one

    struct Parts;

    EditorHost& host;
    std::unique_ptr<celestial::CelestialLookAndFeel> lookAndFeel;
    std::unique_ptr<Parts> parts;
    std::unique_ptr<juce::VBlankAttachment> vblank;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CelestialView)
};

} // namespace skweepy::ui
