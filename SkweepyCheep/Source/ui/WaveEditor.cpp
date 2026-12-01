#include "WaveEditor.h"

using namespace juce;

namespace skweepy::ui
{

namespace
{
    constexpr int numPoints = EditorHost::numWavePoints;
    const char* const waveNames[] = { "SINE", "TRIANGLE", "SAW", "SQUARE", "CUSTOM" };

    bool isAudioFile (const String& path)
    {
        return File (path).hasFileExtension (EditorHost::sampleFileWildcard().replace ("*", ""));
    }
}

WaveEditor::WaveEditor (UiContext& c, int oscIndex)
    : context (c), osc (oscIndex),
      waveParam (c.params.getRawParameterValue (oscParam (oscIndex, "Wave"))),
      onParam (c.params.getRawParameterValue (oscParam (oscIndex, "On"))),
      pulseParam (c.params.getRawParameterValue (id::pulseWidth))
{
    const String n (osc + 1);
    setTooltip ("Oscillator " + n + "'s wave. Draw on it with the mouse or a finger to reshape it: "
                "your drawing starts from the wave it is playing and switches oscillator " + n + " to Custom. "
                "Drop an audio file here to make the wave from a recording.");
    setMouseCursor (MouseCursor::CrosshairCursor);

    smoothButton.getProperties().set (props::glyph, "smooth");
    smoothButton.setTooltip ("Smooth oscillator " + n + "'s wave a little. Press again to soften it further.");
    smoothButton.setMouseCursor (MouseCursor::NormalCursor);
    makeUnfocusable (smoothButton);
    smoothButton.onClick = [this] { smooth(); };
    addAndMakeVisible (smoothButton);

    loadButton.getProperties().set (props::glyph, "load");
    loadButton.setTooltip ("Make oscillator " + n + "'s wave from a recording (WAV, AIFF, FLAC, OGG or MP3; up to the first minute is used). "
                           "You can also drop the file straight onto the wave. Afterwards you can draw on it.");
    loadButton.setMouseCursor (MouseCursor::NormalCursor);
    makeUnfocusable (loadButton);
    loadButton.onClick = [this] { browse(); };
    addAndMakeVisible (loadButton);

    refreshFromHost();
    refresh();
}

void WaveEditor::setLook (const Look& newLook)
{
    look = newLook;
    repaint();
}

void WaveEditor::setRecordingsGoToSampler (bool shouldGoToSampler)
{
    toSampler = shouldGoToSampler;
    const String n (osc + 1);

    if (toSampler)
    {
        setTooltip ("Oscillator " + n + "'s wave. Draw on it with the mouse or a finger to reshape it: "
                    "your drawing starts from the wave it is playing and switches oscillator " + n + " to Custom. "
                    "Drop a recording here (up to a minute) to play it with the sampler.");
        loadButton.setTooltip ("Load a recording into the sampler (WAV, AIFF, FLAC, OGG or MP3; up to a minute). "
                               "Oscillator " + n + " then plays it, pitched by the notes you play.");
    }
}

void WaveEditor::refreshFromHost()
{
    drawn = context.host.getCustomWave (osc);
    repaint();
}

void WaveEditor::refresh()
{
    const int wave = waveParam != nullptr ? jlimit (0, (int) custom, roundToInt (waveParam->load())) : 0;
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
    if (wave == custom)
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
        // start from what the oscillator is playing, so the first stroke edits the sound you hear;
        // hand the shape over before switching, so the switch never plays a stale drawing
        drawn = shapeFor (shownWave);
        context.host.setCustomWave (osc, drawn);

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
    // two buttons stacked at the right edge: make from a sample, smooth
    const int h = jmin (36, (getHeight() - 12) / 2);
    loadButton.setBounds (getWidth() - 38, getHeight() / 2 - h - 2, 32, h);
    smoothButton.setBounds (getWidth() - 38, getHeight() / 2 + 2, 32, h);
}

//==============================================================================
void WaveEditor::browse()
{
    chooser = std::make_unique<FileChooser> (toSampler ? String ("Load a recording into the sampler")
                                                       : "Make oscillator " + String (osc + 1) + "'s wave from a recording",
                                             File(), EditorHost::sampleFileWildcard());

    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                          [safe = SafePointer<WaveEditor> (this)] (const FileChooser& fc)
                          {
                              const auto file = fc.getResult();
                              if (safe != nullptr && file.existsAsFile())
                                  safe->loadFile (file);
                          });
}

void WaveEditor::loadFile (const File& file)
{
    String description;
    const auto result = toSampler ? context.host.loadSample (file, description)
                                  : context.host.loadWaveFromSample (osc, file, description);

    if (result.failed())
    {
        showMessage (result.getErrorMessage(), true);
        return;
    }

    if (! toSampler)
    {
        drawn = context.host.getCustomWave (osc);
        shownWave = custom;
        shownOn = 1;
    }

    showMessage (description, false);

    if (onRecordingLoaded != nullptr)
        onRecordingLoaded();
}

void WaveEditor::showMessage (const String& text, bool isError)
{
    message = text.replaceCharacters ("\r\n", "  ");             // one line in the strip
    messageIsError = isError;
    startTimer (isError ? 7000 : 4000);
    repaint();
}

void WaveEditor::timerCallback()
{
    stopTimer();
    message.clear();
    repaint();
}

bool WaveEditor::isInterestedInFileDrag (const StringArray& files)
{
    return std::any_of (files.begin(), files.end(), isAudioFile);
}

void WaveEditor::fileDragEnter (const StringArray&, int, int)
{
    dragOver = true;
    repaint();
}

void WaveEditor::fileDragExit (const StringArray&)
{
    dragOver = false;
    repaint();
}

void WaveEditor::filesDropped (const StringArray& files, int, int)
{
    dragOver = false;
    repaint();

    for (const auto& path : files)
        if (isAudioFile (path))
        {
            loadFile (File (path));
            break;
        }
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
    // only presses on the wave itself draw (not the margin around the buttons), and one finger at a time
    if (editing || ! plotArea().expanded (6.0f).contains (e.position))
        return;

    editing = true;
    drawingSource = e.source.getIndex();
    beginEditing();
    drawTo (e.position, true);
}

void WaveEditor::mouseDrag (const MouseEvent& e)
{
    if (editing && e.source.getIndex() == drawingSource)
        drawTo (e.position, false);
}

void WaveEditor::mouseUp (const MouseEvent& e)
{
    if (! editing || e.source.getIndex() != drawingSource)
        return;

    editing = false;
    lastIndex = -1;
}

void WaveEditor::paint (Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    if (look.drawWindow != nullptr)
        look.drawWindow (g, bounds);
    else
        art::drawGlass (g, bounds, 9.0f, 2.5f);

    const auto plot = plotArea();
    const float midY = plot.getCentreY();
    const bool off = shownOn == 0;
    const float alpha = off ? 0.45f : 1.0f;

    // faint grid: quarters of the cycle and the zero line
    for (int i = 1; i < 4; ++i)
    {
        g.setColour (look.textDim.withAlpha (0.14f * alpha));
        g.fillRect (plot.getX() + plot.getWidth() * (float) i / 4.0f, plot.getY(), 1.0f, plot.getHeight());
    }

    g.setColour (look.textDim.withAlpha (0.4f * alpha));
    g.fillRect (plot.getX(), midY, plot.getWidth(), 1.0f);

    const auto colour = (look.traceColour != nullptr ? look.traceColour (shownWave)
                                                     : (shownWave == custom ? palette::teal : palette::teal.withSaturation (0.35f))).withMultipliedAlpha (alpha);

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
    g.setColour (look.text.withAlpha (0.85f * alpha));
    const auto label = String (waveNames[jlimit (0, (int) custom, shownWave < 0 ? 0 : shownWave)]) + (off ? "  -  OFF" : "");
    g.drawText (label, plot.withHeight (12.0f).translated (2.0f, -2.0f), Justification::topLeft, false);

    if (message.isNotEmpty())
    {
        // what a dropped recording became (or why it could not be used)
        const auto strip = plot.withTop (plot.getBottom() - 16.0f).translated (0.0f, 3.0f);
        g.setColour (Colours::black.withAlpha (0.55f));
        g.fillRoundedRectangle (strip, 4.0f);
        g.setFont (font (11.0f, true));
        g.setColour (messageIsError ? palette::danger : look.accent);
        g.drawFittedText (message, strip.reduced (6.0f, 0.0f).toNearestInt(), Justification::centredLeft, 1, 0.8f);
    }
    else if (shownWave != custom)
    {
        g.setFont (font (10.0f));
        g.setColour (look.textDim.withAlpha (0.9f * alpha));
        g.drawText ("draw to edit, or drop a sample", plot.withTop (plot.getBottom() - 12.0f).translated (-2.0f, 2.0f), Justification::bottomRight, false);
    }

    if (dragOver)
    {
        g.setColour (look.accent.withAlpha (0.18f));
        g.fillRoundedRectangle (bounds.reduced (2.0f), 8.0f);
        g.setColour (look.accent);
        g.drawRoundedRectangle (bounds.reduced (2.0f), 8.0f, 2.0f);
        g.setFont (font (13.0f, true));
        g.drawText (toSampler ? String ("Drop to play this recording with the sampler")
                              : "Drop to make oscillator " + String (osc + 1) + "'s wave from this sound", plot, Justification::centred, false);
    }
}

} // namespace skweepy::ui
