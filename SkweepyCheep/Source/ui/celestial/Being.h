// One of the three beings: its 36-frame loop (blended between frames, recoloured with its wave's colourway),
// a soft glow, and the slowly turning sacred-geometry halo behind it. Purely decorative: the controls of its
// oscillator sit around it. The eye also accepts a dropped recording (it loads the sampler).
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

    // timing of the last composite, for measurements
    double getWorstCompositeMs() const noexcept     { return worstCompositeMs; }

private:
    struct Halo
    {
        juce::Path lines;                           // the pattern, stroked
        juce::Colour colour;
    };

    void updateComposite();
    void makeHalo (Halo&, const geometry::Source&) const;
    void makeGlowMask();

    const int artIndex;
    const float diameter, haloRadius;

    ArtLoader::FramesPtr frames;
    juce::Image composited;                         // the current blended, recoloured frame over its glow (native image)
    juce::HeapBlock<juce::uint8> glowMask;          // the glow's shape inside the composited area
    int shownFrame = -1, shownMix = -1;
    ColourMatrix shownMatrix;
    juce::uint32 shownGlow = 0;
    bool compositeValid = false;
    float shownHaloAngle = 0.0f, shownHaloAlpha = -1.0f;
    bool needsRepaint = true;

    // animation
    double phase = 0.0;                             // 0..36 frames
    float fps = 12.0f;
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
    double worstCompositeMs = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Being)
};

} // namespace skweepy::ui::celestial
