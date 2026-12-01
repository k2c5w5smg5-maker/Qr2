#include "WaveEditor.h"

using namespace juce;

namespace skweepy::ui
{

namespace
{
    constexpr int numPoints = EditorHost::numWavePoints;
    constexpr int customWaveIndex = 4;
}

WaveEditor::WaveEditor (UiContext& c) : context (c)
{
    setTooltip ("Draw one cycle of your own waveform with the mouse or a finger. Set an oscillator's wave to Custom to hear it.");
    setMouseCursor (MouseCursor::CrosshairCursor);

    useButton.setButtonText ("Use on Osc 1");
    useButton.setTooltip ("No oscillator is playing this wave yet. Click to switch Oscillator 1 on and set it to Custom.");
    useButton.setToggleState (true, dontSendNotification);   // drawn lit: it is the one thing to press
    useButton.getProperties().set (props::insetY, 5);
    useButton.setMouseCursor (MouseCursor::NormalCursor);
    makeUnfocusable (useButton);
    useButton.onClick = [this]
    {
        setParameterWithGesture (context.params, oscParam (0, "Wave"), (float) customWaveIndex);
        setParameterWithGesture (context.params, oscParam (0, "On"), 1.0f);
        refresh();
    };
    addChildComponent (useButton);

    refreshFromHost();
    refresh();
}

void WaveEditor::refreshFromHost()
{
    const auto fresh = context.host.getCustomWave();

    if (fresh != wave)
    {
        wave = fresh;
        repaint();
    }
}

void WaveEditor::refresh()
{
    int inUse = 0;

    for (int i = 0; i < numOscillators; ++i)
        if (auto* v = context.params.getRawParameterValue (oscParam (i, "Wave")))
            if (roundToInt (v->load()) == customWaveIndex)
                inUse = 1;

    if (inUse != shownInUse)
    {
        shownInUse = inUse;
        useButton.setVisible (inUse == 0);
        repaint();
    }
}

void WaveEditor::loadShape (Shape shape)
{
    for (int i = 0; i < numPoints; ++i)
    {
        const float p = (float) i / (float) numPoints;
        float v = 0.0f;

        switch (shape)
        {
            case Shape::sine:      v = std::sin (p * MathConstants<float>::twoPi); break;
            case Shape::triangle:  v = p < 0.25f ? p * 4.0f : (p < 0.75f ? 2.0f - p * 4.0f : p * 4.0f - 4.0f); break;
            case Shape::saw:       v = p * 2.0f - 1.0f; break;
            case Shape::square:    v = p < 0.5f ? 1.0f : -1.0f; break;
        }

        wave[(size_t) i] = v;
    }

    commit();
}

void WaveEditor::smooth()
{
    const auto old = wave;

    for (int i = 0; i < numPoints; ++i)
    {
        const float before = old[(size_t) ((i + numPoints - 1) % numPoints)];
        const float after = old[(size_t) ((i + 1) % numPoints)];
        wave[(size_t) i] = jlimit (-1.0f, 1.0f, 0.25f * before + 0.5f * old[(size_t) i] + 0.25f * after);
    }

    commit();
}

void WaveEditor::commit()
{
    context.host.setCustomWave (wave);
    repaint();
}

Rectangle<float> WaveEditor::plotArea() const
{
    return getLocalBounds().toFloat().withTrimmedTop (34.0f).withTrimmedBottom (14.0f).withTrimmedLeft (34.0f).withTrimmedRight (16.0f);
}

void WaveEditor::resized()
{
    useButton.setBounds (getWidth() - 150, 4, 136, 40);
}

void WaveEditor::drawTo (Point<float> position, bool startOfStroke)
{
    const auto plot = plotArea();
    const int index = jlimit (0, numPoints - 1, (int) std::floor ((position.x - plot.getX()) / plot.getWidth() * (float) numPoints));
    const float value = jlimit (-1.0f, 1.0f, 1.0f - 2.0f * (position.y - plot.getY()) / plot.getHeight());

    if (startOfStroke || lastIndex < 0 || lastIndex == index)
    {
        wave[(size_t) index] = value;
    }
    else
    {
        // fill every point between the previous drag position and this one, so fast strokes leave no gaps
        const int step = index > lastIndex ? 1 : -1;
        const float span = (float) (index - lastIndex);

        for (int i = lastIndex + step; i != index + step; i += step)
            wave[(size_t) i] = lastValue + (value - lastValue) * ((float) (i - lastIndex) / span);
    }

    lastIndex = index;
    lastValue = value;
    commit();
}

void WaveEditor::mouseDown (const MouseEvent& e)    { drawTo (e.position, true); }
void WaveEditor::mouseDrag (const MouseEvent& e)    { drawTo (e.position, false); }
void WaveEditor::mouseUp (const MouseEvent&)        { lastIndex = -1; }

void WaveEditor::paint (Graphics& g)
{
    const auto plot = plotArea();
    const float midY = plot.getCentreY();

    g.setColour (palette::glassTextDim);
    g.setFont (capsFont (12.0f));
    g.drawText ("WAVE EDITOR", 18, 10, 120, 18, Justification::centredLeft, false);
    g.setFont (font (12.0f));
    g.drawText (shownInUse == 0 ? "No oscillator is playing this wave yet" : "Drag to draw one cycle. Oscillators set to Custom play it.",
                Rectangle<float> (128.0f, 10.0f, (float) getWidth() - (shownInUse == 0 ? 290.0f : 146.0f), 18.0f),
                shownInUse == 0 ? Justification::centredRight : Justification::centredLeft, false);

    // grid: eighths of the cycle, half levels, zero axis
    for (int i = 0; i <= 8; ++i)
    {
        g.setColour (palette::glassTextDim.withAlpha (i % 4 == 0 ? 0.30f : 0.13f));
        g.fillRect (plot.getX() + plot.getWidth() * (float) i / 8.0f, plot.getY(), 1.0f, plot.getHeight());
    }

    for (int i = 0; i <= 4; ++i)
    {
        g.setColour (palette::glassTextDim.withAlpha (i == 2 ? 0.55f : (i % 4 == 0 ? 0.30f : 0.13f)));
        g.fillRect (plot.getX(), plot.getY() + plot.getHeight() * (float) i / 4.0f, plot.getWidth(), 1.0f);
    }

    g.setColour (palette::glassTextDim);
    g.setFont (font (11.0f));
    g.drawText ("+1", Rectangle<float> (8.0f, plot.getY() - 7.0f, 22.0f, 14.0f), Justification::centredRight, false);
    g.drawText ("0", Rectangle<float> (8.0f, midY - 7.0f, 22.0f, 14.0f), Justification::centredRight, false);
    g.drawText ("-1", Rectangle<float> (8.0f, plot.getBottom() - 7.0f, 22.0f, 14.0f), Justification::centredRight, false);

    // exactly what is synthesised: straight lines between the 128 points, wrapping back to the first
    auto pointAt = [&] (int i)
    {
        return Point<float> (plot.getX() + plot.getWidth() * (float) i / (float) numPoints,
                             midY - wave[(size_t) (i % numPoints)] * plot.getHeight() * 0.5f);
    };

    Path trace;
    trace.startNewSubPath (pointAt (0));

    for (int i = 1; i <= numPoints; ++i)
        trace.lineTo (pointAt (i));

    Path fill (trace);
    fill.lineTo (plot.getRight(), midY);
    fill.lineTo (plot.getX(), midY);
    fill.closeSubPath();
    g.setColour (palette::teal.withAlpha (0.10f));
    g.fillPath (fill);

    art::strokeGlow (g, trace, palette::teal, 2.0f);
}

//==============================================================================
WaveToolbar::WaveToolbar (WaveEditor& editor)
{
    struct Item { const char* text; const char* tip; };
    const Item items[] = { { "Sine",     "Replace the drawn wave with a sine: pure and flute-like." },
                           { "Triangle", "Replace the drawn wave with a triangle: soft and hollow." },
                           { "Saw",      "Replace the drawn wave with a sawtooth: bright and brassy." },
                           { "Square",   "Replace the drawn wave with a square: hollow and reedy." },
                           { "Smooth",   "Round off the drawn wave a little. Press several times to soften it further." } };

    for (size_t i = 0; i < buttons.size(); ++i)
    {
        auto& b = buttons[i];
        b.setButtonText (items[i].text);
        b.setTooltip (items[i].tip);
        b.getProperties().set (props::insetY, 3);
        makeUnfocusable (b);
        addAndMakeVisible (b);

        if (i < 4)
            b.onClick = [&editor, i] { editor.loadShape (static_cast<WaveEditor::Shape> ((int) i)); };
        else
            b.onClick = [&editor] { editor.smooth(); };
    }
}

namespace
{
    constexpr int toolbarLabelWidth = 92, toolbarGap = 6, smoothGap = 16;
}

void WaveToolbar::paint (Graphics& g)
{
    art::drawStampedText (g, "START FROM", getLocalBounds().toFloat().withWidth ((float) toolbarLabelWidth - 8.0f),
                          Justification::centredRight, capsFont (11.0f), palette::inkSoft);
}

void WaveToolbar::resized()
{
    const int count = (int) buttons.size();
    const int w = (getWidth() - toolbarLabelWidth - smoothGap - toolbarGap * (count - 2)) / count;
    int x = toolbarLabelWidth;

    for (int i = 0; i < count; ++i)
    {
        if (i == count - 1)
            x += smoothGap - toolbarGap;   // "Smooth" changes the wave rather than replacing it, so it stands apart

        buttons[(size_t) i].setBounds (x, 0, w, getHeight());
        x += w + toolbarGap;
    }
}

} // namespace skweepy::ui
