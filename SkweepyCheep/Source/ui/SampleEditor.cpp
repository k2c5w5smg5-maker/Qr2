#include "SampleEditor.h"

using namespace juce;

namespace skweepy::ui
{

namespace
{
    constexpr float minimumGap = 0.005f;            // the markers never get closer than this (fraction of the recording)
    constexpr float grabRadius = 10.0f;             // how close to a marker a press grabs it

    String formatTime (double seconds)
    {
        const int tenths = jmax (0, roundToInt (seconds * 10.0));
        const int minutes = tenths / 600, rest = tenths % 600;
        return String (minutes) + ":" + String (rest / 10).paddedLeft ('0', 2) + "." + String (rest % 10);
    }
}

bool SampleEditor::isAudioFile (const String& path)
{
    return File (path).hasFileExtension (EditorHost::sampleFileWildcard().replace ("*", ""));
}

//==============================================================================
class SampleEditor::LoopButton : public ToggleButton
{
public:
    LoopButton (UiContext& c, SampleEditor& o) : ToggleButton ("Loop"), owner (o)
    {
        setTooltip ("Loop: while a note is held, the part between the markers repeats (with a smooth seam). "
                    "Off: it plays once and stops at the end marker.");
        makeUnfocusable (*this);

        if (c.params.getParameter (id::sampleLoop) != nullptr)
            attachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (c.params, id::sampleLoop, *this);
    }

    ~LoopButton() override
    {
        attachment.reset();
    }

    void paintButton (Graphics& g, bool, bool) override
    {
        const auto r = getLocalBounds().toFloat();

        if (owner.look.drawLoop != nullptr)
        {
            owner.look.drawLoop (g, *this, r);
            return;
        }

        const auto lamp = Rectangle<float> (16.0f, 16.0f).withCentre ({ r.getCentreX(), r.getY() + 12.0f });
        art::drawLamp (g, lamp, palette::amber, getToggleState());
        g.setColour (owner.look.text.withAlpha (getToggleState() ? 0.95f : 0.6f));
        g.setFont (capsFont (10.0f));
        g.drawText ("LOOP", r.withTop (lamp.getBottom() + 1.0f).withHeight (13.0f), Justification::centredTop, false);
    }

private:
    SampleEditor& owner;
    std::unique_ptr<AudioProcessorValueTreeState::ButtonAttachment> attachment;
};

// The root note: drag up or down (or use the wheel); double-click for C4.
class SampleEditor::RootReadout : public Slider
{
public:
    RootReadout (UiContext& c, SampleEditor& o) : owner (o)
    {
        setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
        setTextBoxStyle (Slider::NoTextBox, true, 0, 0);
        setMouseDragSensitivity (260);
        setTooltip ("Root: the note at which the recording plays at its own pitch. Loading a recording sets it from the "
                    "recording's pitch when it has one. Drag up or down to change it.");
        setTitle ("Sample root note");
        setWantsKeyboardFocus (false);

        if (c.params.getParameter (id::sampleRoot) != nullptr)
            attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (c.params, id::sampleRoot, *this);

        onValueChange = [this] { repaint(); };
    }

    ~RootReadout() override
    {
        attachment.reset();
    }

    void paint (Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (2.0f, 1.0f);
        g.setColour (owner.look.textDim.withAlpha (isMouseOverOrDragging() ? 0.30f : 0.16f));
        g.drawRoundedRectangle (r, 4.0f, 1.0f);

        g.setColour (owner.look.textDim);
        g.setFont (owner.fontOf (9.5f, true).withExtraKerningFactor (0.1f));
        g.drawText ("ROOT", r.withHeight (13.0f).translated (0.0f, 1.0f), Justification::centred, false);

        g.setColour (owner.look.text);
        g.setFont (owner.fontOf (13.5f, true));
        g.drawText (getTextFromValue (getValue()), r.withTrimmedTop (12.0f), Justification::centred, false);
    }

private:
    SampleEditor& owner;
    std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment> attachment;
};

//==============================================================================
SampleEditor::SampleEditor (UiContext& c)
    : context (c),
      startParam (c.params.getParameter (id::sampleStart)),
      endParam (c.params.getParameter (id::sampleEnd)),
      startValue (c.params.getRawParameterValue (id::sampleStart)),
      endValue (c.params.getRawParameterValue (id::sampleEnd))
{
    jassert (startParam != nullptr && endParam != nullptr);

    setTooltip ("The sampler: oscillator 1 plays this recording, pitched by the notes you play. Drag the start marker (its flag is at the top) "
                "and the end marker (flag at the bottom) to choose the part that plays, or drag the lit part to slide it. "
                "Shift-drag for fine moves; double-click for the whole recording. Drop a recording here to replace it.");

    loopButton = std::make_unique<LoopButton> (c, *this);
    addAndMakeVisible (*loopButton);

    root = std::make_unique<RootReadout> (c, *this);
    addAndMakeVisible (*root);

    loadButton.getProperties().set (props::glyph, "load");
    loadButton.setTooltip ("Load a recording into the sampler (WAV, AIFF, FLAC, OGG or MP3; up to a minute is used). "
                           "You can also drop the file straight onto this window.");
    makeUnfocusable (loadButton);
    loadButton.onClick = [this] { browse(); };
    addAndMakeVisible (loadButton);

    clearButton.getProperties().set (props::glyph, "close");
    clearButton.setTooltip ("Remove the recording. Oscillator 1 goes back to a plain sine.");
    makeUnfocusable (clearButton);
    clearButton.onClick = [this]
    {
        context.host.clearSample();
        refreshFromHost();
    };
    addAndMakeVisible (clearButton);

    refreshFromHost();
}

SampleEditor::~SampleEditor()
{
    endGestures();
}

void SampleEditor::setLook (const Look& newLook)
{
    look = newLook;
    root->setVisible (look.rootInside);
    resized();
    repaint();
}

Font SampleEditor::fontOf (float height, bool bold) const
{
    return look.font != nullptr ? look.font (height, bold) : font (height, bold);
}

void SampleEditor::refreshFromHost()
{
    display = context.host.getSampleDisplay();
    clearButton.setEnabled (display.isLoaded());
    rebuildWavePath();
    repaint();
}

void SampleEditor::refresh (const EditorHost::Status& status)
{
    const float a = startValue != nullptr ? startValue->load() : 0.0f;
    const float b = endValue != nullptr ? endValue->load() : 1.0f;
    const float s = jmin (a, b), e = jmax (a, b);

    if (std::abs (s - shownStart) > 0.0002f || std::abs (e - shownEnd) > 0.0002f)
    {
        shownStart = s;
        shownEnd = e;
        repaint();
    }

    const float playhead = display.isLoaded() ? status.samplePlayhead : -1.0f;
    const auto plot = plotArea();

    auto strip = [&plot, this] (float fraction)
    {
        return Rectangle<float> (xOf (fraction) - 4.0f, plot.getY() - 1.0f, 8.0f, plot.getHeight() + 2.0f).getSmallestIntegerContainer();
    };

    const bool wasShown = shownPlayhead >= 0.0f, isShown = playhead >= 0.0f;

    if (wasShown != isShown || (isShown && std::abs (xOf (playhead) - xOf (shownPlayhead)) >= 0.5f))
    {
        if (wasShown)
            repaint (strip (shownPlayhead));
        if (isShown)
            repaint (strip (playhead));

        shownPlayhead = playhead;
    }
}

//==============================================================================
Rectangle<float> SampleEditor::plotArea() const
{
    return getLocalBounds().toFloat().reduced (8.0f, 7.0f).withTrimmedTop (14.0f).withTrimmedRight (34.0f + 6.0f + (float) look.loopWidth);
}

float SampleEditor::xOf (float fraction) const
{
    const auto plot = plotArea();
    return plot.getX() + plot.getWidth() * jlimit (0.0f, 1.0f, fraction);
}

float SampleEditor::fractionAt (float x) const
{
    const auto plot = plotArea();
    return jlimit (0.0f, 1.0f, (x - plot.getX()) / jmax (1.0f, plot.getWidth()));
}

void SampleEditor::resized()
{
    const int buttonsX = getWidth() - 38;
    const int h = jmin (36, (getHeight() - 12) / 2);
    loadButton.setBounds (buttonsX, getHeight() / 2 - h - 2, 32, h);
    clearButton.setBounds (buttonsX, getHeight() / 2 + 2, 32, h);

    const int columnX = buttonsX - 4 - look.loopWidth;
    const int inner = getHeight() - 10;

    if (look.rootInside)
    {
        loopButton->setBounds (columnX, 5, look.loopWidth, inner / 2);
        root->setBounds (columnX, 5 + inner / 2, look.loopWidth, inner - inner / 2);
    }
    else
    {
        loopButton->setBounds (columnX, 5, look.loopWidth, inner);
    }

    rebuildWavePath();
}

void SampleEditor::rebuildWavePath()
{
    wavePath.clear();
    wavePathArea = plotArea();

    const auto& peaks = display.peaks;
    const int columns = jmax (1, (int) wavePathArea.getWidth());

    if (peaks.empty())
        return;

    const float mid = wavePathArea.getCentreY(), half = wavePathArea.getHeight() * 0.5f - 1.0f;
    std::vector<float> heights ((size_t) columns + 1);

    for (int c = 0; c <= columns; ++c)
    {
        const size_t a = (size_t) jmin ((int) peaks.size() - 1, c * (int) peaks.size() / columns);
        const size_t b = (size_t) jlimit ((int) a + 1, (int) peaks.size(), (c + 1) * (int) peaks.size() / columns);
        float peak = 0.0f;
        for (size_t i = a; i < b; ++i)
            peak = jmax (peak, peaks[i]);
        heights[(size_t) c] = jmax (0.6f, jlimit (0.0f, 1.0f, peak) * half);
    }

    const float step = wavePathArea.getWidth() / (float) columns;
    wavePath.startNewSubPath (wavePathArea.getX(), mid - heights[0]);
    for (int c = 1; c <= columns; ++c)
        wavePath.lineTo (wavePathArea.getX() + step * (float) c, mid - heights[(size_t) c]);
    for (int c = columns; c >= 0; --c)
        wavePath.lineTo (wavePathArea.getX() + step * (float) c, mid + heights[(size_t) c]);
    wavePath.closeSubPath();
}

//==============================================================================
SampleEditor::Grab SampleEditor::grabAt (Point<float> p) const
{
    if (! display.isLoaded() || ! plotArea().expanded (4.0f, 6.0f).contains (p))
        return Grab::none;

    const float xs = xOf (shownStart), xe = xOf (shownEnd);
    const bool nearStart = std::abs (p.x - xs) <= grabRadius, nearEnd = std::abs (p.x - xe) <= grabRadius;

    // a narrow region: the start flag is at the top, the end flag at the bottom, and the middle band slides it
    if (nearStart && nearEnd)
    {
        const auto plot = plotArea();
        const float y = (p.y - plot.getY()) / jmax (1.0f, plot.getHeight());
        return y < 0.3f ? Grab::start : (y > 0.7f ? Grab::end : Grab::region);
    }

    if (nearStart)
        return Grab::start;
    if (nearEnd)
        return Grab::end;
    if (p.x > xs && p.x < xe)
        return Grab::region;

    return p.x <= xs ? Grab::start : Grab::end;                 // outside: the nearest marker jumps there
}

void SampleEditor::mouseMove (const MouseEvent& e)
{
    const auto g = grabAt (e.position);
    setMouseCursor (g == Grab::region ? MouseCursor::DraggingHandCursor
                                      : (g == Grab::none ? MouseCursor::NormalCursor : MouseCursor::LeftRightResizeCursor));
}

void SampleEditor::writeMarker (RangedAudioParameter& param, bool& gestureOpen, float value)
{
    // each marker's gesture opens with its first actual change, so a host records only what moved
    if (! gestureOpen)
    {
        gestureOpen = true;
        param.beginChangeGesture();
    }

    param.setValueNotifyingHost (param.convertTo0to1 (value));
}

void SampleEditor::endGestures()
{
    if (std::exchange (startGestureOpen, false))
        startParam->endChangeGesture();

    if (std::exchange (endGestureOpen, false))
        endParam->endChangeGesture();
}

void SampleEditor::setMarkers (float start, float end)
{
    start = jlimit (0.0f, 1.0f - minimumGap, start);
    end = jlimit (start + minimumGap, 1.0f, end);

    if (std::abs (start - startParam->convertFrom0to1 (startParam->getValue())) > 1.0e-6f)
        writeMarker (*startParam, startGestureOpen, start);
    if (std::abs (end - endParam->convertFrom0to1 (endParam->getValue())) > 1.0e-6f)
        writeMarker (*endParam, endGestureOpen, end);

    shownStart = start;
    shownEnd = end;
    repaint();
}

void SampleEditor::mouseDown (const MouseEvent& e)
{
    if (grab != Grab::none)                                     // one finger at a time
        return;

    grab = grabAt (e.position);

    if (grab == Grab::none)
        return;

    grabSource = e.source.getIndex();

    const float f = fractionAt (e.position.x);
    const float xs = xOf (shownStart), xe = xOf (shownEnd);

    // pressing away from a marker moves that marker to the press, then the drag carries on from there
    if (grab == Grab::start && std::abs (e.position.x - xs) > grabRadius)
        setMarkers (f, shownEnd);
    else if (grab == Grab::end && std::abs (e.position.x - xe) > grabRadius)
        setMarkers (shownStart, f);

    grabStart = shownStart;
    grabEnd = shownEnd;
    grabFraction = f;
    lastFine = e.mods.isShiftDown() || e.mods.isAltDown() ? 0.1f : 1.0f;
}

void SampleEditor::mouseDrag (const MouseEvent& e)
{
    if (grab == Grab::none || e.source.getIndex() != grabSource)
        return;

    const float fine = e.mods.isShiftDown() || e.mods.isAltDown() ? 0.1f : 1.0f;

    if (std::abs (fine - lastFine) > 0.01f)
    {
        // fine moves start from where the marker is now, so pressing or releasing Shift never makes it jump
        lastFine = fine;
        grabStart = shownStart;
        grabEnd = shownEnd;
        grabFraction = fractionAt (e.position.x);
    }

    const float delta = (fractionAt (e.position.x) - grabFraction) * fine;

    switch (grab)
    {
        case Grab::start:   setMarkers (jmin (grabStart + delta, shownEnd - minimumGap), shownEnd); break;
        case Grab::end:     setMarkers (shownStart, jmax (grabEnd + delta, shownStart + minimumGap)); break;
        case Grab::region:
        {
            const float length = grabEnd - grabStart;
            const float start = jlimit (0.0f, 1.0f - length, grabStart + delta);
            setMarkers (start, start + length);
            break;
        }
        case Grab::none:    break;
    }
}

void SampleEditor::mouseUp (const MouseEvent& e)
{
    if (grab == Grab::none || e.source.getIndex() != grabSource)
        return;

    grab = Grab::none;
    grabSource = -1;
    endGestures();
}

void SampleEditor::mouseDoubleClick (const MouseEvent& e)
{
    if (! display.isLoaded() || ! plotArea().expanded (4.0f).contains (e.position))
        return;

    const bool inGrab = grab != Grab::none;
    setMarkers (0.0f, 1.0f);

    if (! inGrab)
        endGestures();
}

//==============================================================================
void SampleEditor::browse()
{
    chooser = std::make_unique<FileChooser> ("Load a recording into the sampler", File(), EditorHost::sampleFileWildcard());

    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                          [safe = SafePointer<SampleEditor> (this)] (const FileChooser& fc)
                          {
                              const auto file = fc.getResult();
                              if (safe != nullptr && file.existsAsFile())
                                  safe->loadFile (file);
                          });
}

void SampleEditor::loadFile (const File& file)
{
    String description;
    const auto result = context.host.loadSample (file, description);

    if (result.failed())
    {
        showMessage (result.getErrorMessage(), true);
        return;
    }

    refreshFromHost();
    showMessage (description, false);
}

void SampleEditor::showMessage (const String& text, bool isError)
{
    message = text.replaceCharacters ("\r\n", "  ");
    messageIsError = isError;
    startTimer (isError ? 7000 : 4000);
    repaint();
}

void SampleEditor::timerCallback()
{
    stopTimer();
    message.clear();
    repaint();
}

bool SampleEditor::isInterestedInFileDrag (const StringArray& files)
{
    return std::any_of (files.begin(), files.end(), isAudioFile);
}

void SampleEditor::fileDragEnter (const StringArray&, int, int)
{
    dragOver = true;
    repaint();
}

void SampleEditor::fileDragExit (const StringArray&)
{
    dragOver = false;
    repaint();
}

void SampleEditor::filesDropped (const StringArray& files, int, int)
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

//==============================================================================
void SampleEditor::paint (Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    if (look.drawWindow != nullptr)
        look.drawWindow (g, bounds);
    else
        art::drawGlass (g, bounds, 9.0f, 2.5f);

    const auto plot = plotArea();
    const auto topLine = Rectangle<float> (plot.getX(), plot.getY() - 15.0f, plot.getWidth(), 13.0f);
    const bool loaded = display.isLoaded();

    if (! loaded)
    {
        g.setColour (look.textDim.withAlpha (0.35f));
        Path outline, dashed;
        outline.addRoundedRectangle (plot.reduced (1.0f), 5.0f);
        const float dashes[] = { 4.0f, 4.0f };
        PathStrokeType (1.0f).createDashedStroke (dashed, outline, dashes, 2);
        g.fillPath (dashed);

        g.setColour (look.text.withAlpha (0.85f));
        g.setFont (fontOf (13.0f, true));
        g.drawFittedText ("Drop a recording here (up to 1 minute)", plot.withTrimmedBottom (plot.getHeight() * 0.35f).toNearestInt(),
                          Justification::centredBottom, 1, 0.75f);
        g.setColour (look.textDim);
        g.setFont (fontOf (11.0f));
        g.drawFittedText ("or press the load button  -  the tongue then plays it, pitched by your notes",
                          plot.withTrimmedTop (plot.getHeight() * 0.68f).toNearestInt(), Justification::centredTop, 1, 0.75f);

        g.setColour (look.textDim);
        g.setFont (fontOf (10.0f, true).withExtraKerningFactor (0.1f));
        g.drawText ("SAMPLER", topLine, Justification::centredLeft, false);
    }
    else
    {
        const double length = display.lengthSeconds;
        const float xs = xOf (shownStart), xe = xOf (shownEnd);
        const auto region = Rectangle<float>::leftTopRightBottom (xs, plot.getY(), xe, plot.getBottom());

        // name and length, then where the markers are
        g.setFont (fontOf (11.0f, true));
        g.setColour (look.text.withAlpha (0.92f));
        const String info = display.name + "  " + String (length, 1) + " s" + (display.truncated ? "  (cut to 1 min)" : "");
        const String readout = formatTime (shownStart * length) + " - " + formatTime (shownEnd * length)
                             + "   (" + String ((shownEnd - shownStart) * length, 1) + " s)";
        const float readoutWidth = GlyphArrangement::getStringWidth (fontOf (11.0f), readout) + 6.0f;
        g.drawFittedText (info, topLine.withTrimmedRight (readoutWidth + 6.0f).toNearestInt(), Justification::centredLeft, 1, 0.7f);
        g.setFont (fontOf (11.0f));
        g.setColour (look.accent);
        g.drawText (readout, topLine.withLeft (topLine.getRight() - readoutWidth), Justification::centredRight, false);

        // the whole recording dim, the chosen part lit
        g.setColour (look.textDim.withAlpha (0.18f));
        g.fillRect (plot.getX(), plot.getCentreY() - 0.5f, plot.getWidth(), 1.0f);

        if (wavePathArea != plot)
            rebuildWavePath();

        g.setColour (look.textDim.withAlpha (0.42f));
        g.fillPath (wavePath);

        g.setColour (look.wave.withAlpha (0.10f));
        g.fillRect (region);

        {
            Graphics::ScopedSaveState state (g);
            g.reduceClipRegion (region.getSmallestIntegerContainer());
            g.setColour (look.wave);
            g.fillPath (wavePath);
        }

        // markers: lines with a flag (start at the top, end at the bottom) and a wide invisible grab area
        auto marker = [&] (float x, bool isStart)
        {
            g.setColour (look.accent);
            g.fillRect (x - 0.75f, plot.getY(), 1.5f, plot.getHeight());

            Path flag;
            const float fy = isStart ? plot.getY() : plot.getBottom();
            const float dir = isStart ? 1.0f : -1.0f;
            flag.addTriangle (x, fy, x + dir * 9.0f, fy, x, fy + dir * 10.0f);
            g.fillPath (flag);
        };

        marker (xs, true);
        marker (xe, false);

        if (shownPlayhead >= 0.0f)
        {
            const float x = xOf (shownPlayhead);
            g.setColour (look.playhead.withAlpha (0.25f));
            g.fillRect (x - 2.0f, plot.getY(), 4.0f, plot.getHeight());
            g.setColour (look.playhead.withAlpha (0.95f));
            g.fillRect (x - 0.5f, plot.getY(), 1.0f, plot.getHeight());
        }
    }

    if (message.isNotEmpty())
    {
        const auto strip = plot.withTop (plot.getBottom() - 16.0f).translated (0.0f, 3.0f);
        g.setColour (Colours::black.withAlpha (0.6f));
        g.fillRoundedRectangle (strip, 4.0f);
        g.setFont (fontOf (11.0f, true));
        g.setColour (messageIsError ? palette::danger : look.accent);
        g.drawFittedText (message, strip.reduced (6.0f, 0.0f).toNearestInt(), Justification::centredLeft, 1, 0.8f);
    }

    if (dragOver)
    {
        g.setColour (look.accent.withAlpha (0.18f));
        g.fillRoundedRectangle (bounds.reduced (2.0f), 8.0f);
        g.setColour (look.accent);
        g.drawRoundedRectangle (bounds.reduced (2.0f), 8.0f, 2.0f);
        g.setFont (fontOf (13.0f, true));
        g.drawText ("Drop to play this recording with the sampler", plot, Justification::centred, false);
    }
}

} // namespace skweepy::ui
