#include "WavetableView.h"

#include "../wt/WtLibrary.h"

using namespace juce;

namespace skweepy::ui
{

namespace
{
    constexpr int buttonStrip = 34;

    const wt::Table& tableAt (int index)       { return wt::Library::get().table (index); }

    // one cycle of a frame position (0..frames-1, fractional) as `points` values
    float frameValue (const wt::Table& t, float frameF, int i, int points)
    {
        const int f0 = jlimit (0, t.numFrames - 1, (int) std::floor (frameF));
        const int f1 = jmin (t.numFrames - 1, f0 + 1);
        const float k = frameF - (float) f0;
        const int s = jmin (wt::frameSize - 1, i * wt::frameSize / points);
        const float a = t.data (f0, 0)[s], b = t.data (f1, 0)[s];
        return a + (b - a) * k;
    }
}

WavetableView::WavetableView (UiContext& c)
    : context (c),
      tableParam (c.params.getRawParameterValue (id::osc1Table)),
      positionParam (c.params.getRawParameterValue (id::osc1Position)),
      voicesParam (c.params.getRawParameterValue (id::osc1Voices)),
      spreadParam (c.params.getRawParameterValue (oscParam (0, "Spread"))),
      onParam (c.params.getRawParameterValue (oscParam (0, "On"))),
      shapeTool (c)
{
    setTooltip ("Oscillator 1, the wavetable synth. The stack is the table, its first frame at the front; the lit line is the frame "
                "it plays. Drag up or down to move through the table (Position); double-click for the first frame. "
                "An envelope set to Position carries it further (the dotted line: where it goes at the envelope's top).");
    for (int e = 0; e < numEnvelopes; ++e)
    {
        envTargets[(size_t) e] = c.params.getRawParameterValue (envParam (0, e, "Target"));
        envAmounts[(size_t) e] = c.params.getRawParameterValue (envParam (0, e, "Amount"));
    }
    setMouseCursor (MouseCursor::UpDownResizeCursor);

    tableMenu.addItemList (wavetableNames(), 1);
    tableMenu.setTooltip ("Oscillator 1's wavetable: each one is a set of frames that Position moves through.");
    tableMenu.setJustificationType (Justification::centredLeft);
    makeUnfocusable (tableMenu);
    tableAttachment = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (c.params, id::osc1Table, tableMenu);
    addAndMakeVisible (tableMenu);

    shapeTool.saveTitle = "Save this frame as a shape";
    shapeTool.setTooltip ("Save the lit frame as a shape (the angels can load it), or delete saved shapes.");
    shapeTool.getShape = [this] { return currentFrame(); };
    addAndMakeVisible (shapeTool);

    refresh();
}

WavetableView::~WavetableView() = default;

void WavetableView::setLook (const Look& newLook)
{
    look = newLook;
    repaint();
}

void WavetableView::refresh()
{
    const int table = tableParam != nullptr ? roundToInt (tableParam->load()) : 0;
    const float position = positionParam != nullptr ? positionParam->load() : 0.0f;
    float sweep = 0.0f;                                   // the envelopes to Position, at their top
    for (int e = 0; e < numEnvelopes; ++e)
        if (envTargets[(size_t) e] != nullptr && roundToInt (envTargets[(size_t) e]->load()) == (int) EnvTarget::position)
            sweep += envAmounts[(size_t) e]->load();
    const int voices = voicesParam != nullptr ? roundToInt (voicesParam->load()) : 1;
    const float spread = spreadParam != nullptr ? spreadParam->load() : 0.0f;
    const int on = onParam != nullptr && onParam->load() >= 0.5f ? 1 : 0;

    if (table != shownTable || voices != shownVoices || on != shownOn || std::abs (position - shownPosition) > 0.001f
        || std::abs (sweep - shownSweep) > 0.001f || std::abs (spread - shownSpread) > 0.05f)
    {
        shownTable = table;
        shownVoices = voices;
        shownOn = on;
        shownPosition = position;
        shownSweep = sweep;
        shownSpread = spread;
        repaint();
    }
}

EditorHost::WaveShape WavetableView::currentFrame() const
{
    const auto& t = tableAt (jmax (0, shownTable));
    EditorHost::WaveShape shape {};
    const float frameF = jlimit (0.0f, 1.0f, shownPosition) * (float) jmax (0, t.numFrames - 1);
    float peak = 0.0f;

    for (int i = 0; i < EditorHost::numWavePoints; ++i)
    {
        shape[(size_t) i] = t.numFrames > 0 ? frameValue (t, frameF, i, EditorHost::numWavePoints) : 0.0f;
        peak = jmax (peak, std::abs (shape[(size_t) i]));
    }

    if (peak > 1.0f)
        for (auto& v : shape)
            v /= peak;

    return shape;
}

Rectangle<float> WavetableView::plotArea() const
{
    return getLocalBounds().toFloat().reduced (12.0f, 10.0f).withTrimmedTop (16.0f).withTrimmedBottom ((float) buttonStrip);
}

void WavetableView::resized()
{
    auto strip = getLocalBounds().reduced (8, 6).removeFromBottom (buttonStrip - 4);
    shapeTool.setBounds (strip.removeFromRight (jmin (96, strip.getWidth() / 2)));
    strip.removeFromRight (6);
    tableMenu.setBounds (strip);
}

void WavetableView::setPosition (float value)
{
    if (auto* param = context.params.getParameter (id::osc1Position))
        param->setValueNotifyingHost (param->convertTo0to1 (jlimit (0.0f, 1.0f, value)));
}

void WavetableView::mouseDown (const MouseEvent& e)
{
    if (! plotArea().expanded (6.0f).contains (e.position))
        return;

    dragging = true;
    dragStart = positionParam != nullptr ? positionParam->load() : 0.0f;
    if (auto* param = context.params.getParameter (id::osc1Position))
        param->beginChangeGesture();
}

void WavetableView::mouseDrag (const MouseEvent& e)
{
    if (! dragging)
        return;

    const auto plot = plotArea();
    const float moved = (float) -e.getDistanceFromDragStartY() / plot.getHeight() + (float) e.getDistanceFromDragStartX() / plot.getWidth();
    setPosition (dragStart + moved);
}

void WavetableView::mouseUp (const MouseEvent&)
{
    if (! dragging)
        return;

    dragging = false;
    if (auto* param = context.params.getParameter (id::osc1Position))
        param->endChangeGesture();
}

void WavetableView::mouseDoubleClick (const MouseEvent& e)
{
    if (plotArea().contains (e.position))
        setParameterWithGesture (context.params, id::osc1Position, 0.0f);
}

void WavetableView::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& wheel)
{
    if (! plotArea().contains (e.position))
        return;

    const float now = positionParam != nullptr ? positionParam->load() : 0.0f;
    setParameterWithGesture (context.params, id::osc1Position, jlimit (0.0f, 1.0f, now + wheel.deltaY * 0.25f));
}

void WavetableView::paint (Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    if (look.drawWindow != nullptr)
        look.drawWindow (g, bounds);
    else
        art::drawGlass (g, bounds, 9.0f, 2.5f);

    auto fontOf = [this] (float h, bool bold) { return look.font != nullptr ? look.font (h, bold) : font (h, bold); };

    const auto& t = tableAt (jmax (0, shownTable));
    const bool off = shownOn == 0;
    const float alpha = off ? 0.45f : 1.0f;
    const auto plot = plotArea();

    // the name of the table and what the voices do, above the stack
    {
        const auto top = Rectangle<float> (plot.getX(), bounds.getY() + 8.0f, plot.getWidth(), 16.0f);
        g.setFont (fontOf (13.0f, true));
        g.setColour (look.text.withAlpha (0.9f * alpha));
        g.drawText (String (t.name) + (off ? "  -  OFF" : ""), top, Justification::centredLeft, false);
        g.setFont (fontOf (12.0f, false));
        g.setColour (look.textDim.withAlpha (alpha));
        const String voices = shownVoices <= 1 ? String ("1 voice") : String (shownVoices) + " voices, " + String (roundToInt (shownSpread)) + " ct";
        g.drawText (voices, top, Justification::centredRight, false);
    }

    const int frames = t.numFrames;
    if (frames <= 0)
        return;

    constexpr int points = 160;
    const int shown = jmin (frames, 24);
    const float depthX = plot.getWidth() * 0.18f, depthY = plot.getHeight() * 0.30f;
    const auto front = Rectangle<float> (plot.getX(), plot.getY() + depthY, plot.getWidth() - depthX, plot.getHeight() - depthY);
    const float amp = front.getHeight() * 0.42f;
    auto boxAt = [&] (float d) { return front.translated (depthX * d, -depthY * d); };

    auto framePath = [&] (float frameF, Rectangle<float> box)
    {
        Path p;
        for (int i = 0; i <= points; ++i)
        {
            const float v = jlimit (-1.2f, 1.2f, frameValue (t, frameF, i % points, points));
            const float x = box.getX() + box.getWidth() * (float) i / (float) points;
            const float y = box.getCentreY() - v * amp;
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        return p;
    };

    // the stack, back to front
    if (frames > 1)
        for (int i = shown - 1; i >= 0; --i)
        {
            const float d = (float) i / (float) (shown - 1);
            g.setColour (look.textDim.withAlpha ((0.10f + 0.16f * (1.0f - d)) * alpha));
            g.strokePath (framePath (d * (float) (frames - 1), boxAt (d)), PathStrokeType (1.0f));
        }

    auto dAt = [frames] (float pos) { return frames > 1 ? jlimit (0.0f, 1.0f, pos) : 0.0f; };
    const auto colour = look.trace.withMultipliedAlpha (alpha);

    // where its envelopes to Position take it at their top: a dotted line
    if (std::abs (shownSweep) > 0.005f && frames > 1)
    {
        const float d = dAt (shownPosition + shownSweep);
        Path dotted;
        PathStrokeType (1.4f).createDashedStroke (dotted, framePath (d * (float) (frames - 1), boxAt (d)), std::array<float, 2> { 3.0f, 4.0f }.data(), 2);
        g.setColour (look.accent.withAlpha (0.8f * alpha));
        g.fillPath (dotted);
    }

    // the frame it plays now
    {
        const float d = dAt (shownPosition);
        const auto box = boxAt (d);
        const auto line = framePath (d * (float) (frames - 1), box);
        Path fill (line);
        fill.lineTo (box.getRight(), box.getCentreY());
        fill.lineTo (box.getX(), box.getCentreY());
        fill.closeSubPath();
        g.setColour (colour.withMultipliedAlpha (0.16f));
        g.fillPath (fill);
        art::strokeGlow (g, line, colour, 2.0f);
    }

    // the position, bottom left of the plot
    g.setFont (fontOf (12.0f, false));
    g.setColour (look.textDim.withAlpha (alpha));
    g.drawText ("frame " + String (roundToInt (jlimit (0.0f, 1.0f, shownPosition) * (float) (frames - 1)) + 1) + " / " + String (frames),
                plot.withTop (plot.getBottom() - 14.0f), Justification::bottomLeft, false);
}

} // namespace skweepy::ui
