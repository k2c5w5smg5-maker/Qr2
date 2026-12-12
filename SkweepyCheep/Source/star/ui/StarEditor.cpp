#include "StarEditor.h"

#include "../StarProcessor.h"

namespace skweepy::star
{
StarEditor::StarEditor (StarProcessor& p) : juce::AudioProcessorEditor (p), proc (p), generic (p)
{
    addAndMakeVisible (generic);
    setSize (1100, 720);
}
void StarEditor::paint (juce::Graphics& g)   { g.fillAll (juce::Colour (0xff0b0711)); }
void StarEditor::resized()                   { generic.setBounds (getLocalBounds()); }
} // namespace skweepy::star
