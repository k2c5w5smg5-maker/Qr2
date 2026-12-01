#include "SamplePanel.h"

using namespace juce;

namespace skweepy::ui
{

namespace
{
    const char* const sampleWildcard = "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3";

    bool isAudioFile (const String& path)
    {
        return File (path).hasFileExtension ("wav;aif;aiff;flac;ogg;mp3");
    }

    constexpr float minimumRegion = 0.01f;
}

// The sample's waveform behind glass, with the draggable start and end markers.
class SamplePanel::Display : public Component,
                             public SettableTooltipClient
{
public:
    explicit Display (UiContext& c)
        : startAttachment (*c.params.getParameter (id::sampleStart), [this] (float v) { start = v; repaint(); }),
          endAttachment (*c.params.getParameter (id::sampleEnd), [this] (float v) { end = v; repaint(); })
    {
        startAttachment.sendInitialUpdate();
        endAttachment.sendInitialUpdate();
        makeUnfocusable (*this);
    }

    void setSample (EditorHost::SampleDisplay newSample)
    {
        sample = std::move (newSample);
        setTooltip (sample.isLoaded() ? "Drag the two markers to choose which part of the sample plays. The dimmed parts are skipped."
                                      : "Click to load a sound file, or drop one here. Up to 30 seconds is used.");
        repaint();
    }

    void setError (const String& text)
    {
        error = text;
        repaint();
    }

    std::function<void()> onClickWhenEmpty;

    void paint (Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();
        art::drawGlass (g, bounds, 9.0f, 3.0f);

        const auto inner = bounds.reduced (10.0f, 6.0f);
        const auto header = inner.withHeight (15.0f);

        if (error.isNotEmpty())
        {
            g.setColour (palette::danger);
            g.setFont (font (12.5f, true));
            g.drawFittedText (error, inner.toNearestInt(), Justification::centred, 3, 0.85f);
            return;
        }

        if (! sample.isLoaded())
        {
            g.setColour (palette::glassText);
            g.setFont (font (13.0f, true));
            g.drawText ("Drop a sound file here, or press Load", inner.withTrimmedBottom (inner.getHeight() * 0.42f), Justification::centredBottom, false);
            g.setColour (palette::glassTextDim);
            g.setFont (font (11.5f));
            g.drawText ("WAV  AIFF  FLAC  OGG  MP3  -  up to 30 seconds", inner.withTrimmedTop (inner.getHeight() * 0.60f), Justification::centredTop, false);
            return;
        }

        const auto plot = plotArea();
        const float midY = plot.getCentreY();
        const size_t n = sample.peaks.size();

        Path shape;
        shape.startNewSubPath (plot.getX(), midY);

        for (size_t i = 0; i < n; ++i)
            shape.lineTo (plot.getX() + plot.getWidth() * ((float) i + 0.5f) / (float) n,
                          midY - jlimit (0.0f, 1.0f, sample.peaks[i]) * plot.getHeight() * 0.5f);

        shape.lineTo (plot.getRight(), midY);

        for (size_t i = n; i-- > 0;)
            shape.lineTo (plot.getX() + plot.getWidth() * ((float) i + 0.5f) / (float) n,
                          midY + jlimit (0.0f, 1.0f, sample.peaks[i]) * plot.getHeight() * 0.5f);

        shape.closeSubPath();

        const float xs = plot.getX() + plot.getWidth() * start, xe = plot.getX() + plot.getWidth() * end;

        {
            // the part that plays glows; the rest is dimmed
            Graphics::ScopedSaveState state (g);
            g.setColour (palette::teal.withAlpha (0.22f));
            g.fillPath (shape);
            g.reduceClipRegion (Rectangle<float>::leftTopRightBottom (xs, plot.getY(), xe, plot.getBottom()).toNearestInt());
            g.setColour (palette::teal.withAlpha (0.9f));
            g.fillPath (shape);
        }

        g.setColour (palette::glassTextDim.withAlpha (0.35f));
        g.fillRect (plot.getX(), midY, plot.getWidth(), 1.0f);

        drawMarker (g, plot, xs, true);
        drawMarker (g, plot, xe, false);

        g.setColour (palette::glassText);
        g.setFont (font (12.0f, true));
        const String length = String (sample.lengthSeconds, sample.lengthSeconds < 10.0 ? 2 : 1) + " s";
        const float lengthWidth = GlyphArrangement::getStringWidth (g.getCurrentFont(), length) + 4.0f;
        const float flagWidth = sample.truncated ? 76.0f : 0.0f;
        g.drawText (sample.name, header.withTrimmedRight (lengthWidth + flagWidth + 8.0f), Justification::centredLeft, true);
        g.setColour (palette::glassTextDim);
        g.drawText (length, header.withTrimmedRight (flagWidth), Justification::centredRight, false);

        if (sample.truncated)
        {
            g.setColour (palette::amber);
            g.setFont (font (11.5f, true));
            g.drawText ("cut to 30 s", header, Justification::centredRight, false);
        }
    }

    void mouseDown (const MouseEvent& e) override
    {
        dragging = 0;

        if (! sample.isLoaded() || error.isNotEmpty())
        {
            if (onClickWhenEmpty != nullptr)
                onClickWhenEmpty();

            return;
        }

        const auto plot = plotArea();
        const float xs = plot.getX() + plot.getWidth() * start, xe = plot.getX() + plot.getWidth() * end;
        dragging = std::abs (e.position.x - xs) <= std::abs (e.position.x - xe) ? 1 : 2;

        // when the markers sit on top of each other, take the one that can move towards the pointer
        if (std::abs (xs - xe) < 4.0f)
            dragging = e.position.x < xs ? 1 : 2;

        (dragging == 1 ? startAttachment : endAttachment).beginGesture();
        mouseDrag (e);
    }

    void mouseDrag (const MouseEvent& e) override
    {
        if (dragging == 0)
            return;

        const auto plot = plotArea();
        const float v = jlimit (0.0f, 1.0f, (e.position.x - plot.getX()) / plot.getWidth());

        if (dragging == 1)
            startAttachment.setValueAsPartOfGesture (jmin (v, end - minimumRegion));
        else
            endAttachment.setValueAsPartOfGesture (jmax (v, start + minimumRegion));
    }

    void mouseUp (const MouseEvent&) override
    {
        if (dragging == 1)
            startAttachment.endGesture();
        else if (dragging == 2)
            endAttachment.endGesture();

        dragging = 0;
    }

private:
    Rectangle<float> plotArea() const
    {
        return getLocalBounds().toFloat().reduced (12.0f, 0.0f).withTrimmedTop (24.0f).withTrimmedBottom (8.0f);
    }

    static void drawMarker (Graphics& g, Rectangle<float> plot, float x, bool isStart)
    {
        g.setColour (palette::amber);
        g.fillRect (x - 1.0f, plot.getY() - 2.0f, 2.0f, plot.getHeight() + 4.0f);

        Path flag;
        const float dir = isStart ? 1.0f : -1.0f, top = plot.getY() - 2.0f;
        flag.addTriangle (x, top, x + dir * 10.0f, top + 6.0f, x, top + 12.0f);
        g.fillPath (flag);
        g.fillEllipse (Rectangle<float> (7.0f, 7.0f).withCentre ({ x, plot.getBottom() + 1.0f }));
    }

    EditorHost::SampleDisplay sample;
    String error;
    float start = 0.0f, end = 1.0f;
    int dragging = 0;
    ParameterAttachment startAttachment, endAttachment;
};

//==============================================================================
SamplePanel::SamplePanel (UiContext& c)
    : context (c),
      loop (c, id::sampleLoop, "Loop", LampToggle::TextStyle::label,
            "Loop the sample between the two markers while a note is held. Off plays it through once."),
      root (c, id::sampleRoot, "Root", "The note at which the sample plays at its original pitch.", ParamKnob::Style::textRight)
{
    display = std::make_unique<Display> (context);
    display->onClickWhenEmpty = [this] { browse(); };
    addAndMakeVisible (*display);

    loadButton.setButtonText ("Load...");
    loadButton.setTooltip ("Load a sound file to play as an oscillator wave (WAV, AIFF, FLAC, OGG or MP3). The first 30 seconds are used. You can also drop a file onto this panel.");
    loadButton.getProperties().set (props::insetY, 4);
    loadButton.onClick = [this] { browse(); };
    makeUnfocusable (loadButton);
    addAndMakeVisible (loadButton);

    clearButton.getProperties().set (props::glyph, "close");
    clearButton.getProperties().set (props::insetY, 4);
    clearButton.setTooltip ("Remove the loaded sample.");
    clearButton.onClick = [this]
    {
        context.host.clearSample();
        refreshFromHost();
    };
    makeUnfocusable (clearButton);
    addAndMakeVisible (clearButton);

    addAndMakeVisible (loop);
    addAndMakeVisible (root);

    refreshFromHost();
}

SamplePanel::~SamplePanel()
{
    stopTimer();
}

void SamplePanel::refreshFromHost()
{
    auto sample = context.host.getSampleDisplay();
    clearButton.setEnabled (sample.isLoaded());
    display->setSample (std::move (sample));
}

void SamplePanel::loadFile (const File& file)
{
    const auto result = context.host.loadSample (file);

    if (result.failed())
    {
        display->setError (result.getErrorMessage().isNotEmpty() ? result.getErrorMessage()
                                                                 : "Could not load " + file.getFileName());
        startTimer (7000);
    }
    else
    {
        stopTimer();
        display->setError ({});
    }

    refreshFromHost();
}

void SamplePanel::timerCallback()
{
    stopTimer();
    display->setError ({});
}

void SamplePanel::browse()
{
    chooser = std::make_unique<FileChooser> ("Load a sample (the first 30 seconds are used)", File(), sampleWildcard);

    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                          [safe = SafePointer<SamplePanel> (this)] (const FileChooser& fc)
                          {
                              const auto file = fc.getResult();

                              if (safe != nullptr && file.existsAsFile())
                                  safe->loadFile (file);
                          });
}

void SamplePanel::resized()
{
    // the waveform window on the left, the buttons and root note in a column on the right
    const int column = 190, columnX = getWidth() - column - 8;
    display->setBounds (9, 25, columnX - 17, getHeight() - 33);

    loadButton.setBounds (columnX, 24, 100, 40);
    clearButton.setBounds (columnX + 106, 24, 40, 40);
    loop.setBounds (columnX, 72, 74, 40);
    root.setBounds (columnX + 78, 67, column - 78, 50);
}

void SamplePanel::paintOverChildren (Graphics& g)
{
    if (! dragOver)
        return;

    const auto r = display->getBounds().toFloat().expanded (2.0f);
    g.setColour (palette::amber.withAlpha (0.18f));
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (palette::amber);
    g.drawRoundedRectangle (r, 10.0f, 2.0f);
}

bool SamplePanel::isInterestedInFileDrag (const StringArray& files)
{
    return std::any_of (files.begin(), files.end(), isAudioFile);
}

void SamplePanel::fileDragEnter (const StringArray&, int, int)
{
    dragOver = true;
    repaint();
}

void SamplePanel::fileDragExit (const StringArray&)
{
    dragOver = false;
    repaint();
}

void SamplePanel::filesDropped (const StringArray& files, int, int)
{
    dragOver = false;
    repaint();

    for (const auto& path : files)
    {
        if (isAudioFile (path))
        {
            loadFile (File (path));
            break;
        }
    }
}

} // namespace skweepy::ui
