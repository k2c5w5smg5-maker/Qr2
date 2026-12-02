#include "WtEditor.h"

#include "../WtProcessor.h"

namespace skweepy::wt
{
WtEditor::WtEditor (WtProcessor& p) : juce::GenericAudioProcessorEditor (p) { setSize (900, 700); }
}
