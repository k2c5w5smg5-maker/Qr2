#include "WaveEditor.h"

using namespace juce;

namespace skweepy::ui
{

namespace
{
    constexpr int numPoints = EditorHost::numWavePoints;
    const char* const waveNames[] = { "SINE", "TRIANGLE", "SAW", "SQUARE", "CUSTOM", "SAMPLE" };
}

WaveEditor::WaveEditor (UiContext& c, int oscIndex)
    : context (c), osc (oscIndex),
      waveParam (c.params.getRawParameterValue (oscParam (oscIndex, "Wave"))),
      onParam (c.params.getRawParameterValue (oscParam (oscIndex, "On"))),
      pulseParam (c.params.getRawParameterValue (id::pulseWidth))
{
    const String n (osc + 1);
    setTooltip ("Oscillator " + n + "'s wave. Draw on it with the mouse or a finger to reshape it: "
                "your drawing starts from the wave it is playing and switches oscillator " + n + " to Custom.");
    setMouseCursor (MouseCursor::CrosshairCursor);

    smoothButton.getProperties().set (props::glyph, "smooth");
    smoothButton.setTooltip ("Smooth oscillator " + n + "'s wave a little. Press again to soften it further.");
    smoothButton.setMouseCursor (MouseCursor::NormalCursor);
    makeUnfocusable (smoothButton);
    smoothButton.onClick = [this] { smooth(); };
    addAndMakeVisible (smoothButton);

    refreshFromHost();
    refresh();
}

void WaveEditor::refreshFromHost()
{
    drawn = context.host.getCustomWave (osc);
    samplePeaks = context.host.getSampleDisplay().peaks;
    repaint();
}

void WaveEditor::refresh()
{
    const int wave = waveParam != nullptr ? jlimit (0, (int) sample, roundToInt (waveParam->load())) : 0;
    const int on = onParam != nullptr && onParam->load() >= 0.5f ? 1 : 0;
    const float pulse = pulseParam != nullptr ? pulseParam->load() : 0.5f;

    if (wave != shownWave || on != shownOn || (wave == square && std::abs (pulse - shownPulse) > 0.002f))
    {
        shownWave = wave;
        shownOn = on;
        shownPulse = pulse;
        repaint();
    }
}

EditorHost::WaveShape WaveEditor::shapeFor (int wave) const
{
    if (wave == custom || wave == sample)
        return drawn;

    const float width = jlimit (0.05f, 0.95f, shownPulse < 0.0f ? 0.5f : shownPulse);
    EditorHost::WaveShape shape {};

    for (int i = 0; i < numPoints; ++i)
    {
        const float p = (float) i / (float) numPoints;
        float v = 0.0f;

        switch (wave)
        {
            case sine:      v = std::sin (p * MathConstants<float>::twoPi); break;
            case triangle:  v = p < 0.25f ? p * 4.0f : (p < 0.75f ? 2.0f - p * 4.0f : p * 4.0f - 4.0f); break;
            case saw:       v = p * 2.0f - 1.0f; break;
            case square:    v = p < width ? 1.0f : -1.0f; break;
            default:        break;
        }

        shape[(size_t) i] = v;
    }

    return shape;
}

void WaveEditor::beginEditing()
{
    if (shownWave != custom)
    {
        // start from what the oscillator is playing, so the first stroke edits the sound you hear
        if (shownWave != sample)
            drawn = shapeFor (shownWave);

        setParameterWithGesture (context.params, oscParam (osc, "Wave"), (float) custom);
        shownWave = custom;
    }

    if (shownOn == 0)
    {
        setParameterWithGesture (context.params, oscParam (osc, "On"), 1.0f);
        shownOn = 1;
    }
}

void WaveEditor::smooth()
{
    beginEditing();
    const auto old = drawn;

    for (int i = 0; i < numPoints; ++i)
    {
        const float before = old[(size_t) ((i + numPoints - 1) % numPoints)];
        const float after = old[(size_t) ((i + 1) % numPoints)];
        drawn[(size_t) i] = jlimit (-1.0f, 1.0f, 0.25f * before + 0.5f * old[(size_t) i] + 0.25f * after);
    }

    commit();
}

void WaveEditor::commit()
{
    context.host.setCustomWave (osc, drawn);
    repaint();
}

Rectangle<float> WaveEditor::plotArea() const
{
    return getLocalBounds().toFloat().reduced (8.0f, 7.0f).withTrimmedRight (34.0f);
}

void WaveEditor::resized()
{
    smoothButton.setBounds (getWidth() - 38, (getHeight() - 34) / 2, 32, 34);
}

void WaveEditor::drawTo (Point<float> position, bool startOfStroke)
{
    const auto plot = plotArea();
    const int index = jlimit (0, numPoints - 1, (int) std::floor ((position.x - plot.getX()) / plot.getWidth() * (float) numPoints));
    const float value = jlimit (-1.0f, 1.0f, 1.0f - 2.0f * (position.y - plot.getY()) / plot.getHeight());

    if (startOfStroke || lastIndex < 0 || lastIndex == index)
    {
        drawn[(size_t) index] = value;
    }
    else
    {
        // fill every point between the previous drag position and this one, so fast strokes leave no gaps
        const int step = index > lastIndex ? 1 : -1;
        const float span = (float) (index - lastIndex);

        for (int i = lastIndex + step; i != index + step; i += step)
            drawn[(size_t) i] = lastValue + (value - lastValue) * ((float) (i - lastIndex) / span);
    }

    lastIndex = index;
    lastValue = value;
    commit();
}

void WaveEditor::mouseDown (const MouseEvent& e)
{
    editing = true;
    beginEditing();
    drawTo (e.position, true);
}

void WaveEditor::mouseDrag (const MouseEvent& e)
{
    if (editing)
        drawTo (e.position, false);
}

void WaveEditor::mouseUp (const MouseEvent&)
{
    editing = false;
    lastIndex = -1;
}

void WaveEditor::paint (Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    art::drawGlass (g, bounds, 9.0f, 2.5f);

    const auto plot = plotArea();
    const float midY = plot.getCentreY();
    const bool off = shownOn == 0;
    const float alpha = off ? 0.45f : 1.0f;

    // faint grid: quarters of the cycle and the zero line
    for (int i = 1; i < 4; ++i)
    {
        g.setColour (palette::glassTextDim.withAlpha (0.14f * alpha));
        g.fillRect (plot.getX() + plot.getWidth() * (float) i / 4.0f, plot.getY(), 1.0f, plot.getHeight());
    }

    g.setColour (palette::glassTextDim.withAlpha (0.4f * alpha));
    g.fillRect (plot.getX(), midY, plot.getWidth(), 1.0f);

    const auto colour = (shownWave == custom ? palette::teal : palette::teal.withSaturation (0.35f)).withMultipliedAlpha (alpha);

    if (shownWave == sample)
    {
        // the loaded sample's outline (drawing here switches to Custom)
        if (! samplePeaks.empty())
        {
            Path outline;
            const int n = (int) samplePeaks.size();
            for (int i = 0; i < n; ++i)
            {
                const float x = plot.getX() + plot.getWidth() * (float) i / (float) (n - 1);
                const float h = jlimit (0.0f, 1.0f, samplePeaks[(size_t) i]) * plot.getHeight() * 0.5f;
                outline.addRectangle (x, midY - h, jmax (1.0f, plot.getWidth() / (float) n), h * 2.0f);
            }
            g.setColour (colour.withMultipliedAlpha (0.7f));
            g.fillPath (outline);
        }
        else
        {
            g.setColour (palette::glassTextDim.withAlpha (alpha));
            g.setFont (font (11.0f));
            g.drawText ("no sample loaded", plot, Justification::centred, false);
        }
    }
    else
    {
        // exactly what is synthesised: straight lines between the 128 points, wrapping back to the first
        const auto shape = shapeFor (shownWave);
        auto pointAt = [&] (int i)
        {
            return Point<float> (plot.getX() + plot.getWidth() * (float) i / (float) numPoints,
                                 midY - shape[(size_t) (i % numPoints)] * plot.getHeight() * 0.5f);
        };

        Path trace;
        trace.startNewSubPath (pointAt (0));
        for (int i = 1; i <= numPoints; ++i)
            trace.lineTo (pointAt (i));

        Path fill (trace);
        fill.lineTo (plot.getRight(), midY);
        fill.lineTo (plot.getX(), midY);
        fill.closeSubPath();
        g.setColour (colour.withMultipliedAlpha (0.12f));
        g.fillPath (fill);
        art::strokeGlow (g, trace, colour, 1.8f);
    }

    // which wave this is, top left; a hint while it is still a stock shape
    g.setFont (capsFont (10.0f));
    g.setColour (palette::glassText.withAlpha (0.85f * alpha));
    const auto label = String (waveNames[jlimit (0, 5, shownWave < 0 ? 0 : shownWave)]) + (off ? "  -  OFF" : "");
    g.drawText (label, plot.withHeight (12.0f).translated (2.0f, -2.0f), Justification::topLeft, false);

    if (shownWave != custom)
    {
        g.setFont (font (10.0f));
        g.setColour (palette::glassTextDim.withAlpha (0.9f * alpha));
        g.drawText ("draw to edit", plot.withTop (plot.getBottom() - 12.0f).translated (-2.0f, 2.0f), Justification::bottomRight, false);
    }
}

} // namespace skweepy::ui
