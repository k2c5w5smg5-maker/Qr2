#include "SkweepyEditor.h"

#include "Controls.h"
#include "celestial/CelestialView.h"
#include "LoudnessPanel.h"
#include "MapPanel.h"

using namespace juce;

namespace skweepy
{

using namespace ui;

namespace
{
    constexpr float minScale = 0.5f, maxScale = 2.0f;
}

// The button at the top right that opens the sound page (LFO, Growl, Breath & MIDI, the output).
class SkweepyEditor::PageSwitch : public Button
{
public:
    PageSwitch() : Button ("Sound page")
    {
        setWantsKeyboardFocus (false);
        setMouseClickGrabsKeyboardFocus (false);
        setClickingTogglesState (true);
        setMapParam (*this, {});                        // it opens a page: no parameter's, so the MAP never flips it to find out
        setTooltip ("The LFO, Grit and the Growl, Breath & MIDI and the output scope: open or close the sound page.");
    }

    void paintButton (Graphics& g, bool over, bool down) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1.0f);
        const bool on = getToggleState();
        g.setColour (on ? Colour (0xffffd98a).withAlpha (0.9f) : Colours::black.withAlpha (down ? 0.75f : (over ? 0.6f : 0.45f)));
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        g.setColour (Colour (0xffffd98a).withAlpha (over ? 1.0f : 0.8f));
        g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f);
        g.setColour (on ? Colours::black : Colour (0xffffd98a));
        g.setFont (capsFont (9.5f));
        g.drawText (on ? "CLOSE" : "SOUND", r, Justification::centred, false);
    }
};

struct SkweepyEditor::Impl
{
    explicit Impl (EditorHost& h) : celestial (h) {}

    CelestialView celestial;
    PageSwitch pageSwitch;
    std::unique_ptr<LoudnessButton> loudness;          // only when there is a processor behind the editor
    std::unique_ptr<MapButton> mapButton;              // MAP: the same
    TooltipWindow tooltips { &celestial, 650 };
};

//==============================================================================
SkweepyEditor::SkweepyEditor (AudioProcessor& p, EditorHost& h)
    : AudioProcessorEditor (p), host (h)
{
    impl = std::make_unique<Impl> (host);
    setOpaque (true);
    addAndMakeVisible (impl->celestial);
    addAndMakeVisible (impl->pageSwitch);
    impl->pageSwitch.onClick = [this] { impl->celestial.setSoundPage (impl->pageSwitch.getToggleState()); };
    if (auto* loud = host.getLoudness())
    {
        impl->loudness = std::make_unique<LoudnessButton> (*this, *loud, Colour (0xffffd98a));
        addAndMakeVisible (*impl->loudness);
    }
    if (auto* modMap = host.getModMap())
    {
        impl->mapButton = std::make_unique<MapButton> (*this, *modMap, Colour (0xffffd98a));
        addAndMakeVisible (*impl->mapButton);
    }

    setResizable (true, true);
    setResizeLimits (roundToInt ((float) design::width * minScale), roundToInt ((float) design::height * minScale),
                     roundToInt ((float) design::width * maxScale), roundToInt ((float) design::height * maxScale));

    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) design::width / (double) design::height);

    const float scale = openingScale (host);
    setSize (roundToInt ((float) design::width * scale), roundToInt ((float) design::height * scale));

    ready = true;
    startTimerHz (30);
}

SkweepyEditor::~SkweepyEditor()
{
    stopTimer();
    impl.reset();
}

void SkweepyEditor::paint (Graphics& g)
{
    g.fillAll (Colour (0xff0c0f12));
}

void SkweepyEditor::resized()
{
    if (impl == nullptr)
        return;

    // keep the design aspect ratio whatever size the host gives us
    const float scale = jmin ((float) getWidth() / (float) design::width, (float) getHeight() / (float) design::height);
    const auto transform = AffineTransform::scale (scale)
                               .translated (((float) getWidth() - (float) design::width * scale) * 0.5f,
                                            ((float) getHeight() - (float) design::height * scale) * 0.5f);

    impl->celestial.setTransform (AffineTransform());
    impl->celestial.setBounds (0, 0, design::width, design::height);
    impl->celestial.setTransform (transform);

    // the SOUND button sits in the top-right corner of the design
    impl->pageSwitch.setTransform (AffineTransform());
    impl->pageSwitch.setBounds (design::width - 78, 4, 72, 22);
    impl->pageSwitch.setTransform (transform);

    // the loudness pill just under it
    if (impl->loudness != nullptr)
    {
        impl->loudness->setTransform (AffineTransform());
        impl->loudness->setBounds (design::width - 112, 31, 106, 22);
        impl->loudness->setTransform (transform);
    }

    // the MAP pill under that, at the right edge
    if (impl->mapButton != nullptr)
    {
        impl->mapButton->setTransform (AffineTransform());
        impl->mapButton->setBounds (design::width - 78, 58, 72, 26);
        impl->mapButton->setTransform (transform);
    }

    if (ready)
        host.setEditorScale (jlimit (minScale, maxScale, scale));
}

float SkweepyEditor::openingScale (EditorHost& h)
{
    float scale = jlimit (minScale, maxScale, h.getEditorScale());

    // never open taller or wider than the screen (laptops); the user can still enlarge it
    if (const auto* display = Desktop::getInstance().getDisplays().getPrimaryDisplay())
    {
        const auto area = display->userArea;
        const float fits = jmin ((float) area.getHeight() * 0.9f / (float) design::height,
                                 (float) area.getWidth() * 0.95f / (float) design::width);
        if (fits > 0.0f)
            scale = jlimit (minScale, maxScale, jmin (scale, fits));
    }

    // what resized() will see once the size is rounded to whole pixels
    const int w = roundToInt ((float) design::width * scale), hgt = roundToInt ((float) design::height * scale);
    return jmin ((float) w / (float) design::width, (float) hgt / (float) design::height);
}

void SkweepyEditor::timerCallback()
{
    if (isShowing())                // nothing to animate while minimised or hidden by the host
        impl->celestial.tick();
}

void SkweepyEditor::previewOpenSoundPage()
{
    impl->pageSwitch.setToggleState (true, sendNotification);
}

String SkweepyEditor::previewMeasurements() const
{
    const auto m = impl->celestial.measure();
    return "celestial art " + String ((double) m.artBytes / 1.0e6, 1) + " MB + recoloured frames " + String ((double) m.frameBytes / 1.0e6, 1)
         + " MB; worst blend+tint " + String (m.worstCompositeMs, 2) + " ms; worst tick " + String (m.worstTickMs, 2)
         + " ms; first paint waited " + String (m.firstPaintWaitMs, 1) + " ms";
}

ui::CelestialView& SkweepyEditor::previewView()                   { return impl->celestial; }
void SkweepyEditor::previewRefresh()                              { impl->celestial.tick(); }   // the preview's editor is never on screen
void SkweepyEditor::previewEnterMapMode (int macro)               { impl->celestial.enterMapMode (macro); }
void SkweepyEditor::previewShowMacroTargets (int macro)           { impl->celestial.showMacroTargets (macro); }
void SkweepyEditor::previewDropSample (int osc, const File& file) { impl->celestial.dropRecording (osc, file); }

} // namespace skweepy
