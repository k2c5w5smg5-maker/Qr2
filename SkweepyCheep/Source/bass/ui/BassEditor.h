// Bittern: the editor. Three pages to play with - OSCILLATOR (the core, the pitch envelopes, glide, and the four core envelopes),
// FILTERS (the crossover and the six band envelopes) and STUTTER (Woodpecker's beat repeater) - under one strip of modifiers that reshape every envelope at once. ADVANCED
// opens the wavetable synth under the hood and the playing controls. Neon purple, white controls, black trim;
// One look: flat and technical, in the night colours. Laid out at one size and scaled as a whole.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include <memory>
#include <vector>

#include "BitternLook.h"

namespace skweepy::bass
{
class BassProcessor;

class BassEditor final : public juce::AudioProcessorEditor, private juce::Timer, private juce::ChangeListener
{
public:
    explicit BassEditor (BassProcessor&);
    ~BassEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    enum Page { pageOscillator = 0, pageFilters, pageWavetable, pagePlay, pageStutter, numPages };    // (new pages go at the end: projects remember the page)
    static bool isHoodPage (int p)                 { return p == pageWavetable || p == pagePlay; }     // the pages ADVANCED opens
    void showPage (int index);                     // a page under the hood switches Advanced on
    int getPage() const                            { return page; }
    void setAdvanced (bool);
    bool isAdvanced() const                        { return advanced; }

    // what the mouse does, without a mouse (for the check tool). Positions are 0..1 across and 0..1 up the envelope's display.
    void drawOnEnvelope (int env, const std::vector<juce::Point<float>>& points);
    void warpEnvelope (int env, juce::Point<float> from, juce::Point<float> to);
    void moveLoopMarker (int env, bool end, float x);
    void stepShape (int env, int delta);
    void stepEngine (int delta);
    void stepSeed (int delta);
    juce::String shownShapeName (int env) const;
    juce::String shownEngineName() const;
    juce::String shownPresetName() const;
    juce::String shownSeed() const;
    int countShowing (int pageIndex) const;        // how many controls that page holds

    static constexpr int baseWidth = 1280, baseHeight = 860;

private:
    class Content;
    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    BassProcessor& proc;
    ui::BitternLook look { ui::flatPalette() };
    std::unique_ptr<Content> content;
    std::unique_ptr<juce::TooltipWindow> tips;
    int page = 0;
    bool advanced = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BassEditor)
};

} // namespace skweepy::bass
