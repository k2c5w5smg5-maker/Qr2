// The static artwork: sky, ground and the riveted aluminium trailer with its section plates and windows.
// Drawn once into a cached image by the editor; nothing in here changes while playing.
#pragma once

#include "TrailerLookAndFeel.h"

namespace skweepy::ui
{

// Where every section sits, in design coordinates. Shared by the artwork and the component layout.
struct Layout
{
    juce::Rectangle<int> presetBar;
    juce::Rectangle<int> macros, oscillators, sample;
    juce::Rectangle<int> filter, filterEnv, ampEnv, breath;
    juce::Rectangle<int> pitch, flanger, delay, door;
    juce::Rectangle<int> waveWindow, waveButtons, scopeWindow, belt;
    juce::Rectangle<int> keyboard;

    static Layout compute();
};

struct SceneSpec
{
    struct Plate
    {
        juce::Rectangle<int> bounds;
        juce::String title;                  // empty when the section draws its own (toggle) title
        float cornerTL = 9.0f, cornerTR = 9.0f;
        float titleIndent = 13.0f;
    };

    struct Glass
    {
        juce::Rectangle<int> bounds;
        float corner = 16.0f;
    };

    Layout layout;
    std::vector<Plate> plates;
    std::vector<Glass> windows;
    juce::String doorTitle;
};

namespace scene
{
    juce::Path bodyPath (float inset = 0.0f);
    float bodyLeftAt (float y, float inset = 0.0f);      // x of the shell's front edge at this height
    float bodyRightAt (float y, float inset = 0.0f);

    void paint (juce::Graphics&, const SceneSpec&);
}

} // namespace skweepy::ui
