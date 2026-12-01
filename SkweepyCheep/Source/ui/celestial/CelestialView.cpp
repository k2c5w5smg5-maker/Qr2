#include "CelestialView.h"

using namespace juce;

namespace skweepy::ui
{

// Placeholder until the celestial artwork is in: a dusk sky and a note.
CelestialView::CelestialView (EditorHost& h) : host (h)
{
    setOpaque (true);
}

CelestialView::~CelestialView() = default;

void CelestialView::tick() {}

void CelestialView::resized() {}

void CelestialView::paint (Graphics& g)
{
    g.setGradientFill (ColourGradient (Colour (0xff0d1b3a), 0.0f, 0.0f, Colour (0xfff2c27a), 0.0f, (float) getHeight(), false));
    g.fillAll();
    g.setColour (Colours::white.withAlpha (0.85f));
    g.setFont (font (22.0f, true));
    g.drawText ("The celestial instrument is being painted.", getLocalBounds().withTrimmedBottom (40), Justification::centred);
    g.setFont (font (14.0f));
    g.drawText ("Use the button at the top right for the trailer view.", getLocalBounds().withTrimmedTop (40), Justification::centred);
}

} // namespace skweepy::ui
