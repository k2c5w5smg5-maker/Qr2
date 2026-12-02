// The celestial face of the instrument: oscillator 1 is an all-tasting tongue in a golden ring (and a sampler),
// oscillators 2 and 3 are two angels, each with its own wave window; pre-rendered 3D knobs, orbs and faders
// for everything else, and an ivory and gold keyboard along the bottom.
// (The trailer view, SkweepyEditor::Content, stays available as the troubleshooting view.)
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

    void dropRecording (int osc, const juce::File&);   // as if the file had been dropped on that oscillator

    // the sound-design page (LFO, tone, FM operators) over the lower controls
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
    void animate (bool fromVBlank);           // moves the beings on: at each display refresh, or from tick() without one

    struct Parts;

    EditorHost& host;
    std::unique_ptr<celestial::CelestialLookAndFeel> lookAndFeel;
    std::unique_ptr<Parts> parts;
    std::unique_ptr<juce::VBlankAttachment> vblank;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CelestialView)
};

} // namespace skweepy::ui
