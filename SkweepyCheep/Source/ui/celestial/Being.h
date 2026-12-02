// One of the three beings: its 36-frame loop (blended between frames, recoloured with its wave's colourway),
// a soft glow, and the slowly turning sacred-geometry halo behind it. Purely decorative: the controls of its
// oscillator sit around it. The tongue (oscillator 1) also accepts a dropped recording (it loads the sampler).
#pragma once

#include "CelestialArt.h"
#include "SacredGeometry.h"

namespace skweepy::ui::celestial
{

class Being : public juce::Component,
              public juce::SettableTooltipClient,
              public juce::FileDragAndDropTarget
{
public:
    // diameter: of the being, in design units; halo: radius of the halo (the component is the halo's square)
    Being (int artIndex, const juce::String& tooltip, float diameter, float haloRadius);
    ~Being() override;

    struct State
    {
        bool on = true;
        int wave = 0;
        float level = 1.0f;                         // the oscillator's level, 0..1
        float breath = 0.0f;                        // smoothed breath / loudness, 0..1
        float activity = 0.0f;                      // 0..1: how lively (a playing recording), for the glow
        bool fm = false;                            // the angel is in FM mode: it wears a modulated ring of light
    };

    void setGeometry (const geometry::Source&, bool crossfade);   // a new halo pattern
    void advance (const State&, double seconds);   // animate (call ~30 times a second)
    void settle();                                  // finish any transition now (on first show)

    void adoptFrames (ArtLoader::FramesPtr);
    int getArtIndex() const noexcept                { return artIndex; }
    float getDiameter() const noexcept              { return diameter; }
    float getPaintedScale() const noexcept          { return paintedScale; }
    const ArtLoader::FramesPtr& getFrames() const   { return frames; }
    size_t bytesInUse() const;

    std::function<void (const juce::File&)> onRecordingDropped;   // set: the being accepts audio files

    void paint (juce::Graphics&) override;
    bool hitTest (int x, int y) override;

    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void fileDragEnter (const juce::StringArray&, int, int) override;
    void fileDragExit (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;

    // timings, for measurements and for the view's frame-rate governor
    double getWorstCompositeMs() const noexcept     { return worstCompositeMs; }
    double takeCostMs() noexcept                    { return std::exchange (costMs, 0.0); }    // compositing and painting since the last call

private:
    struct Halo
    {
        juce::Path lines;                           // the pattern, stroked
        juce::Colour colour;
    };

    void updateComposite (bool haloMoved);
    float pixelScale() const;                       // pixels per design unit of the frames (0 without frames)
    bool isMerged() const;                          // halo, glow and being are one image at the frames' scale
    void makeHalo (Halo&, const geometry::Source&) const;
    void makeGlowMask();
    void renderHaloLayer (float scale);
    juce::Rectangle<int> beingArea() const;

    const int artIndex;
    const float diameter, haloRadius;

    ArtLoader::FramesPtr frames;
    juce::Image composited;                         // the blended, recoloured frame over its glow (and, merged, over the halo)
    bool compositedMerged = false;
    juce::HeapBlock<juce::uint8> glowMask;          // the glow's shape inside the composited area
    int shownFrame = -1, shownMix = -1;
    ColourMatrix shownMatrix;
    juce::uint32 shownGlow = 0;
    bool compositeValid = false;
    float shownHaloAngle = 0.0f, shownHaloAlpha = -1.0f, shownPreviousAlpha = 0.0f;
    bool needsRepaint = true;

    // the halo as it is shown, drawn once into an image at the screen's pixel size and re-drawn only when it has
    // turned (or brightened) visibly
    juce::Image haloLayer;
    float haloLayerScale = 0.0f;
    bool haloDirty = true;

    // animation
    double phase = 0.0;                             // 0..36 frames
    float fps = 12.0f;
    float fmFade = 0.0f, fmSpin = 0.0f;             // the FM-mode effect: how visible, and its animation phase
    State state;
    bool hasState = false;

    // colourway transition: matrices blend over ~0.4 s
    ColourMatrix fromMatrix, toMatrix, matrix;
    float matrixMix = 1.0f;
    int targetWave = -1;
    bool targetOn = true;

    // halo
    Halo halo, previousHalo;
    float haloMix = 1.0f, haloAngle = 0.0f, haloBrightness = 0.0f, glowBrightness = 0.0f;
    juce::Colour glowColour;

    float paintedScale = 0.0f;
    bool dragOver = false;
    double worstCompositeMs = 0.0, costMs = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Being)
};

} // namespace skweepy::ui::celestial
