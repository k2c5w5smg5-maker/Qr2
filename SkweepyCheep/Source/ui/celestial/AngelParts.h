// The parts of the three beings you can touch, and what each part plays with.
//
// Every part has two parameters: dragging up and down moves the first, dragging sideways moves the second. A tap
// (a click without dragging) does one thing of its own: it steps the first parameter through a few set values,
// moves a menu (a wave, the filter type, the LFO shape, the number of voices) on by one, or switches an effect
// on and off. Touching a part also switches on whatever its parameters need to be heard (the oscillator, the
// filter, the LFO, the flanger, the delay).
//
// Shapes are measured on the artwork, in units of the being's diameter, from its centre (y down).
#pragma once

#include <juce_graphics/juce_graphics.h>

namespace skweepy::ui::celestial::angel
{

enum class Tap { step, next, toggle };

struct Part
{
    const char* name;            // "Eyes"
    const char* tooltip;
    const char* up;              // drag up and down
    const char* across;          // drag sideways (may be nullptr)
    const char* needs[2];        // switches turned on when the part is touched (either may be nullptr)
    Tap tap;
    const char* tapParam;        // Tap::next: the menu moved on; Tap::toggle: the switch; Tap::step: nullptr (the up parameter)
    float steps[4];              // Tap::step: plain values of the up parameter, in order
    int numSteps;
};

int numParts (int being);                                       // being: 0 the tongue, 1 the ophan, 2 the seraph
const Part& part (int being, int index);

int partAt (int being, juce::Point<float> u);                   // which part is at u (in diameters from the centre), or -1
juce::Path outline (int being, int index);                      // the part's shape, in the same units
juce::Point<float> anchor (int being, int index);               // a point on the part, where its label goes, in the same units

} // namespace skweepy::ui::celestial::angel
