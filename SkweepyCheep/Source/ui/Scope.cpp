#include "Scope.h"

using namespace juce;

namespace skweepy::ui
{

Scope::Scope (EditorHost& h) : host (h)
{
    setTooltip ("The sound leaving the synth, drawn live.");
    refresh();
}

void Scope::refresh()
{
    numSamples = jlimit (0, (int) samples.size(), host.readScope (samples.data(), (int) samples.size()));

    float peak = 0.0f;

    for (int i = 0; i < numSamples; ++i)
        peak = jmax (peak, std::abs (samples[(size_t) i]));

    silent = numSamples < 2 || peak < 0.0005f;

    if (silent && shownSilent)
        return;

    shownSilent = silent;
    repaint();
}

void Scope::paint (Graphics& g)
{
    const auto plot = getLocalBounds().toFloat().withTrimmedTop (34.0f).withTrimmedBottom (14.0f).reduced (16.0f, 0.0f);
    const float midY = plot.getCentreY();

    g.setColour (palette::glassTextDim);
    g.setFont (capsFont (12.0f));
    g.drawText ("OUTPUT", 18, 10, 120, 18, Justification::centredLeft, false);

    for (int i = 0; i <= 4; ++i)
    {
        g.setColour (palette::glassTextDim.withAlpha (i % 4 == 0 ? 0.30f : 0.13f));
        g.fillRect (plot.getX() + plot.getWidth() * (float) i / 4.0f, plot.getY(), 1.0f, plot.getHeight());
        g.setColour (palette::glassTextDim.withAlpha (i == 2 ? 0.45f : (i % 4 == 0 ? 0.30f : 0.13f)));
        g.fillRect (plot.getX(), plot.getY() + plot.getHeight() * (float) i / 4.0f, plot.getWidth(), 1.0f);
    }

    Path trace;

    if (silent)
    {
        trace.startNewSubPath (plot.getX(), midY);
        trace.lineTo (plot.getRight(), midY);
    }
    else
    {
        for (int i = 0; i < numSamples; ++i)
        {
            const float x = plot.getX() + plot.getWidth() * (float) i / (float) (numSamples - 1);
            const float y = midY - jlimit (-1.08f, 1.08f, samples[(size_t) i]) * plot.getHeight() * 0.46f;

            if (i == 0)
                trace.startNewSubPath (x, y);
            else
                trace.lineTo (x, y);
        }
    }

    art::strokeGlow (g, trace, palette::teal, silent ? 1.5f : 1.8f);
}

} // namespace skweepy::ui
