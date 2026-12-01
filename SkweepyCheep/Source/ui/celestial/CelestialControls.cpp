#include "CelestialControls.h"

using namespace juce;

#include <map>
namespace dbgprof { inline std::map<std::string, double>& table() { static std::map<std::string, double> t; return t; }
struct Scope { const char* n; double s; Scope (const char* name) : n (name), s (juce::Time::getMillisecondCounterHiRes()) {} ~Scope() { table()[n] += juce::Time::getMillisecondCounterHiRes() - s; } };
struct Dump { ~Dump() { for (auto& kv : table()) std::cerr << kv.first << " " << kv.second << " ms\n"; } }; inline Dump dumper; }


namespace skweepy::ui::celestial
{

//==============================================================================
FilmKnob::FilmKnob (UiContext& c, const ArtLoader& a, const String& idToUse, const String& nameToUse, const String& tooltip, int size)
    : art (a), paramId (idToUse), name (nameToUse), upperName (nameToUse.toUpperCase()), knobSize (size)
{
    setInterceptsMouseClicks (false, true);

    dial.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    dial.setTextBoxStyle (Slider::NoTextBox, true, 0, 0);
    dial.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    dial.setMouseDragSensitivity (200);
    dial.setTooltip (tooltip);
    dial.setTitle (name);
    dial.setWantsKeyboardFocus (false);
    dial.onValueChange = [this] { repaint(); };
    addAndMakeVisible (dial);

    if (c.params.getParameter (paramId) != nullptr)
        attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (c.params, paramId, dial);
    else
        jassertfalse;   // unknown parameter id
}

FilmKnob::~FilmKnob()
{
    attachment.reset();
}

void FilmKnob::setDimmed (bool dimmed)                      { setAlpha (dimmed ? 0.42f : 1.0f); }
void FilmKnob::setNameColour (Colour c)                     { nameColour = c; repaint(); }

void FilmKnob::setMacros (const std::vector<int>& newMacros)
{
    if (newMacros != macros)
    {
        macros = newMacros;
        repaint();
    }
}

void FilmKnob::resized()
{
    auto r = getLocalBounds().toFloat();
    nameArea = r.removeFromTop (15.0f);
    valueArea = r.removeFromBottom (17.0f);
    knobArea = Rectangle<float> ((float) knobSize, (float) knobSize).withCentre ({ r.getCentreX(), r.getCentreY() });
    dial.setBounds (getLocalBounds());
}

void FilmKnob::paint (Graphics& g)
{
    const float proportion = (float) dial.valueToProportionOfLength (dial.getValue());
    const int frame = jlimit (0, ArtLoader::knobFrames - 1, roundToInt (proportion * 100.0f));

    if (art.knobSheet().isValid())
    {
        sprite.draw (g, art.knobSheet(), ArtLoader::knobColumns, frame, knobArea);
    }
    else
    {
        g.setColour (colour::gold);
        g.drawEllipse (knobArea.reduced (knobArea.getWidth() * 0.12f), 2.0f);
    }

    drawShadowedText (g, upperName, nameArea, Justification::centred, caps (11.0f, 0.1f), nameColour, 0.9f);

    if (! macros.empty())
    {
        // one small diamond per macro that moves this knob, tucked at the knob's upper right
        float x = knobArea.getRight() - 4.0f;
        const float y = knobArea.getY() + 5.0f;

        for (auto m : macros)
        {
            Path d;
            d.addPolygon ({ x, y }, 4, 4.2f, MathConstants<float>::pi * 0.25f);
            g.setColour (Colours::black.withAlpha (0.5f));
            g.fillPath (d, AffineTransform::translation (0.0f, 1.0f));
            g.setColour (palette::macro (m));
            g.fillPath (d);
            g.setColour (Colours::white.withAlpha (0.8f));
            g.strokePath (d, PathStrokeType (0.8f));
            x -= 8.0f;
        }
    }

    drawShadowedText (g, dial.getTextFromValue (dial.getValue()), valueArea.withTrimmedTop (2.0f), Justification::centred, serif (13.5f), colour::ivory, 0.9f);
}

//==============================================================================
OrbSwitch::OrbSwitch (UiContext& c, const ArtLoader& a, const String& paramId, const String& caption, const String& tooltip)
    : ToggleButton (caption), art (a)
{
    setTooltip (tooltip);
    makeUnfocusable (*this);

    if (c.params.getParameter (paramId) != nullptr)
        attachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (c.params, paramId, *this);
    else
        jassertfalse;
}

OrbSwitch::~OrbSwitch()
{
    attachment.reset();
}

void OrbSwitch::setCaptionSize (float s)
{
    captionSize = s;
    repaint();
}

int OrbSwitch::getIdealWidth (int height) const
{
    const auto label = getButtonText();
    return height + (label.isEmpty() ? 0 : 6 + (int) std::ceil (GlyphArrangement::getStringWidth (caps (captionSize), label.toUpperCase())) + 6);
}

void OrbSwitch::drawOrb (Graphics& g, const ArtLoader& art, SpriteCache& sprite, Rectangle<float> area, bool on, bool highlighted)
{
    if (highlighted)
    {
        g.setGradientFill (ColourGradient (colour::goldLight.withAlpha (0.35f), area.getCentreX(), area.getCentreY(),
                                           colour::goldLight.withAlpha (0.0f), area.getCentreX(), area.getY() - 2.0f, true));
        g.fillEllipse (area.expanded (3.0f));
    }

    if (art.orbSheet().isValid())
    {
        sprite.draw (g, art.orbSheet(), 2, on ? 1 : 0, area);
    }
    else
    {
        g.setColour (on ? colour::goldLight : colour::goldDark);
        g.fillEllipse (area.reduced (area.getWidth() * 0.25f));
    }
}

void OrbSwitch::paintButton (Graphics& g, bool highlighted, bool down)
{
    dbgprof::Scope sc ("orb");
    const auto r = getLocalBounds().toFloat();
    const float side = jmin (r.getWidth(), r.getHeight());
    const auto label = getButtonText();
    const auto orbArea = (label.isEmpty() ? r.withSizeKeepingCentre (side, side) : r.withWidth (side).withSizeKeepingCentre (side, side))
                             .translated (0.0f, down ? 0.6f : 0.0f);

    drawOrb (g, art, sprite, orbArea, getToggleState(), highlighted);

    if (label.isNotEmpty())
        drawShadowedText (g, label.toUpperCase(), r.withLeft (orbArea.getRight() + 5.0f), Justification::centredLeft, caps (captionSize),
                          getToggleState() ? colour::goldLight : colour::gold.withAlpha (0.8f), 0.9f);
}

//==============================================================================
class GoldFader::Track : public Slider
{
public:
    explicit Track (const ArtLoader& a) : art (a)
    {
        setSliderStyle (Slider::LinearVertical);
        setTextBoxStyle (Slider::NoTextBox, true, 0, 0);
        setSliderSnapsToMousePosition (false);      // a touch never makes the cap jump; drag it from anywhere
        setWantsKeyboardFocus (false);
    }

    static constexpr float capW = 40.0f, capH = 22.0f;

    Rectangle<float> travel() const
    {
        const auto r = getLocalBounds().toFloat();
        return Rectangle<float>::leftTopRightBottom (r.getX(), r.getY() + capH * 0.5f + 1.0f, r.getRight(), r.getBottom() - capH * 0.5f - 1.0f);
    }

    void resized() override
    {
        setMouseDragSensitivity (jmax (40, roundToInt (travel().getHeight())));   // the cap follows the finger
    }

    void paint (Graphics& g) override
    {
        const auto t = travel();
        const float cx = t.getCentreX();
        const auto slot = Rectangle<float> (6.0f, t.getHeight() + 8.0f).withCentre (t.getCentre());
        const float p = (float) valueToProportionOfLength (getValue());
        const float y = t.getBottom() - p * t.getHeight();

        // ticks either side of the slot
        for (int i = 0; i <= 10; ++i)
        {
            const float ty = t.getBottom() - t.getHeight() * (float) i / 10.0f;
            const bool major = i % 5 == 0;
            const float len = major ? 7.0f : 4.0f;
            g.setColour (colour::gold.withAlpha (major ? 0.75f : 0.4f));
            g.fillRect (cx - 7.0f - len, ty - 0.5f, len, 1.0f);
            g.fillRect (cx + 7.0f, ty - 0.5f, len, 1.0f);
        }

        // the slot: dark, with a fine gold rim, lit from the bottom up to the value
        g.setColour (Colours::black.withAlpha (0.7f));
        g.fillRoundedRectangle (slot, 3.0f);
        g.setColour (colour::goldDeep.withAlpha (0.9f));
        g.drawRoundedRectangle (slot, 3.0f, 1.0f);

        const auto lit = Rectangle<float>::leftTopRightBottom (cx - 1.0f, y, cx + 1.0f, slot.getBottom() - 3.0f);
        g.setColour (colour::goldLight.withAlpha (0.18f));
        g.fillRect (lit.expanded (1.5f, 0.0f));
        g.setColour (colour::goldLight.withAlpha (0.85f));
        g.fillRect (lit);

        const auto capArea = Rectangle<float> (capW, capH).withCentre ({ cx, y });

        if (art.faderCap().isValid())
        {
            sprite.draw (g, art.faderCap(), 1, 0, capArea);
        }
        else
        {
            g.setColour (colour::gold);
            g.fillRoundedRectangle (capArea.reduced (2.0f, 4.0f), 3.0f);
        }
    }

private:
    const ArtLoader& art;
    SpriteCache sprite;
};

GoldFader::GoldFader (UiContext& c, const ArtLoader& a, const String& paramId, const String& nameToUse, const String& tooltip)
    : name (nameToUse)
{
    setInterceptsMouseClicks (false, true);

    track = std::make_unique<Track> (a);
    track->setTooltip (tooltip);
    track->setTitle (name);
    track->onValueChange = [this] { repaint(); };
    addAndMakeVisible (*track);

    if (c.params.getParameter (paramId) != nullptr)
        attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (c.params, paramId, *track);
    else
        jassertfalse;
}

GoldFader::~GoldFader()
{
    attachment.reset();
}

void GoldFader::setDimmed (bool dimmed)
{
    setAlpha (dimmed ? 0.42f : 1.0f);
}

void GoldFader::resized()
{
    track->setBounds (getLocalBounds().withTrimmedTop (15).withTrimmedBottom (17));
}

void GoldFader::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    drawShadowedText (g, name.toUpperCase(), r.withHeight (15.0f), Justification::centred, caps (11.0f, 0.1f), colour::gold, 0.9f);
    drawShadowedText (g, track->getTextFromValue (track->getValue()), r.withTop (r.getBottom() - 16.0f), Justification::centred,
                      serif (12.5f), colour::ivory, 0.9f);
}

//==============================================================================
void drawWaveGlyph (Graphics& g, int w, Rectangle<float> area, Colour c, float thickness)
{
    const float x0 = area.getX(), x1 = area.getRight(), cy = area.getCentreY(), h = area.getHeight() * 0.5f;
    Path p;

    switch (w)
    {
        case wave::sine:
            p.startNewSubPath (x0, cy);
            p.cubicTo (x0 + (x1 - x0) * 0.18f, cy - h * 1.3f, x0 + (x1 - x0) * 0.32f, cy - h * 1.3f, (x0 + x1) * 0.5f, cy);
            p.cubicTo (x0 + (x1 - x0) * 0.68f, cy + h * 1.3f, x0 + (x1 - x0) * 0.82f, cy + h * 1.3f, x1, cy);
            break;

        case wave::triangle:
            p.startNewSubPath (x0, cy);
            p.lineTo (x0 + (x1 - x0) * 0.25f, cy - h);
            p.lineTo (x0 + (x1 - x0) * 0.75f, cy + h);
            p.lineTo (x1, cy);
            break;

        case wave::saw:
            p.startNewSubPath (x0, cy + h);
            p.lineTo ((x0 + x1) * 0.5f, cy - h);
            p.lineTo ((x0 + x1) * 0.5f, cy + h);
            p.lineTo (x1, cy - h);
            break;

        case wave::square:
            p.startNewSubPath (x0, cy + h);
            p.lineTo (x0, cy - h);
            p.lineTo ((x0 + x1) * 0.5f, cy - h);
            p.lineTo ((x0 + x1) * 0.5f, cy + h);
            p.lineTo (x1, cy + h);
            p.lineTo (x1, cy - h);
            break;

        case wave::custom:
        {
            // a hand-drawn squiggle ending in a pen nib
            p.startNewSubPath (x0, cy + h * 0.2f);
            p.cubicTo (x0 + (x1 - x0) * 0.15f, cy - h * 1.2f, x0 + (x1 - x0) * 0.3f, cy + h * 0.2f, x0 + (x1 - x0) * 0.45f, cy - h * 0.4f);
            p.cubicTo (x0 + (x1 - x0) * 0.6f, cy - h * 1.0f, x0 + (x1 - x0) * 0.65f, cy + h * 1.1f, x0 + (x1 - x0) * 0.8f, cy + h * 0.5f);
            g.setColour (c);
            g.fillEllipse (Rectangle<float> (thickness * 2.6f, thickness * 2.6f).withCentre ({ x0 + (x1 - x0) * 0.92f, cy - h * 0.1f }));
            break;
        }

        case wave::sample:
        {
            // a recording: bars of a waveform
            const float heights[] = { 0.35f, 0.8f, 1.0f, 0.55f, 0.9f, 0.4f, 0.65f, 0.25f };
            const int n = (int) std::size (heights);

            for (int i = 0; i < n; ++i)
            {
                const float x = x0 + (x1 - x0) * ((float) i + 0.5f) / (float) n;
                p.startNewSubPath (x, cy - h * heights[i]);
                p.lineTo (x, cy + h * heights[i]);
            }
            break;
        }

        default:
            break;
    }

    g.setColour (c);
    g.strokePath (p, PathStrokeType (thickness, PathStrokeType::curved, PathStrokeType::rounded));
}

class WaveGems::Gem : public Button
{
public:
    explicit Gem (int waveIndex) : Button (waveName (waveIndex)), w (waveIndex)
    {
        setWantsKeyboardFocus (false);
        setMouseClickGrabsKeyboardFocus (false);
    }

    const int w;

    void paintButton (Graphics& g, bool highlighted, bool down) override
    {
        dbgprof::Scope sc ("gem");
        const auto r = getLocalBounds().toFloat();
        const float side = jmin (r.getWidth(), r.getHeight()) - 4.0f;
        const auto gem = Rectangle<float> (side, side).withCentre (r.getCentre()).translated (0.0f, down ? 0.6f : 0.0f);
        const auto c = waveColour (w);
        const bool lit = getToggleState();

        // an octagonal cut stone in a fine gold setting
        Path stone;
        stone.addPolygon (gem.getCentre(), 8, side * 0.5f, MathConstants<float>::pi / 8.0f);

        if (lit)
        {
            g.setGradientFill (ColourGradient (c.withAlpha (0.55f), gem.getCentreX(), gem.getCentreY(), c.withAlpha (0.0f),
                                               gem.getCentreX(), gem.getY() - side * 0.35f, true));
            g.fillEllipse (gem.expanded (side * 0.35f));

            ColourGradient fill (c.interpolatedWith (Colours::white, 0.55f), gem.getX(), gem.getY(),
                                 c.darker (0.5f), gem.getRight(), gem.getBottom(), false);
            fill.addColour (0.45, c);
            g.setGradientFill (fill);
            g.fillPath (stone);
        }
        else
        {
            g.setGradientFill (ColourGradient (Colour (0xff2a2236).withAlpha (0.92f), gem.getX(), gem.getY(),
                                               Colour (0xff0b0914).withAlpha (0.92f), gem.getRight(), gem.getBottom(), false));
            g.fillPath (stone);
            g.setColour (c.withAlpha (highlighted ? 0.22f : 0.07f));
            g.fillPath (stone);
        }

        // facets: an inner octagon joined to the girdle
        Path table;
        table.addPolygon (gem.getCentre(), 8, side * 0.31f, MathConstants<float>::pi / 8.0f);
        g.setColour ((lit ? Colours::white : colour::gold).withAlpha (lit ? 0.35f : 0.18f));
        g.strokePath (table, PathStrokeType (0.8f));

        g.setColour ((lit ? colour::goldLight : colour::gold).withAlpha (lit || highlighted ? 1.0f : 0.75f));
        g.strokePath (stone, PathStrokeType (lit ? 1.4f : 1.1f));

        const auto glyphArea = gem.reduced (side * 0.27f, side * 0.33f);
        drawWaveGlyph (g, w, glyphArea, lit ? colour::night.withAlpha (0.9f) : colour::goldLight.withAlpha (highlighted ? 1.0f : 0.85f), 1.6f);
    }
};

WaveGems::WaveGems (UiContext& c, int osc, std::vector<int> waves)
{
    setInterceptsMouseClicks (false, true);
    const String n (osc + 1);

    for (auto w : waves)
    {
        auto gem = std::make_unique<Gem> (w);
        String tip = "Oscillator " + n + " plays a " + waveName (w).toLowerCase() + " wave.";

        if (w == wave::custom)
            tip = "Oscillator " + n + " plays its own drawn wave: draw it in the window below, or drop a recording there to make one.";
        else if (w == wave::sample)
            tip = "Oscillator 1 plays the sampler's recording (drop one on the eye or on the sample window, up to a minute).";

        gem->setTooltip (tip);
        gem->onClick = [this, w]
        {
            if (onChoose != nullptr && ! onChoose (w))
                return;

            if (attachment != nullptr)
                attachment->setValueAsCompleteGesture ((float) w);
        };

        addAndMakeVisible (*gem);
        gems.push_back (std::move (gem));
    }

    if (auto* param = c.params.getParameter (oscParam (osc, "Wave")))
    {
        attachment = std::make_unique<ParameterAttachment> (*param, [this] (float value)
        {
            selected = roundToInt (value);
            for (auto& gem : gems)
                gem->setToggleState (gem->w == selected, dontSendNotification);
        });

        attachment->sendInitialUpdate();
    }
}

WaveGems::~WaveGems()
{
    attachment.reset();
}

void WaveGems::setDimmed (bool dimmed)
{
    setAlpha (dimmed ? 0.5f : 1.0f);
}

void WaveGems::resized()
{
    const float w = (float) getWidth() / (float) jmax ((size_t) 1, gems.size());

    for (size_t i = 0; i < gems.size(); ++i)
    {
        const int x0 = roundToInt ((float) i * w), x1 = roundToInt ((float) (i + 1) * w);
        gems[i]->setBounds (x0, 0, x1 - x0, getHeight());
    }
}

//==============================================================================
MacroKnob::MacroKnob (UiContext& c, const ArtLoader& a, int macroIndex, int size)
    : context (c), macro (macroIndex), knobSize (size),
      knob (c, a, macroParam (macroIndex), "Macro " + String (macroIndex + 1), {}, size)
{
    setInterceptsMouseClicks (false, true);
    knob.setNameColour (palette::macro (macro).interpolatedWith (colour::goldLight, 0.45f));
    addAndMakeVisible (knob);
    refresh();
}

void MacroKnob::refresh()
{
    StringArray fresh;

    for (const auto& target : context.macros.targetsOf (macro))
        if (auto* param = context.params.getParameter (target.paramId))
            fresh.add (param->getName (24));

    const String n (macro + 1);
    String tip = "Macro " + n + ": one knob that moves every knob mapped to it";
    tip << (fresh.isEmpty() ? String (". Nothing is mapped to it yet.") : " (now: " + fresh.joinIntoString (", ") + ").");
    tip << " Map macros in the trailer view (the button at the top right).";

    knob.setTooltip (tip);

    if (fresh != targets)
    {
        targets = fresh;
        repaint();
    }
}

void MacroKnob::resized()
{
    knob.setBounds (getLocalBounds().withHeight (FilmKnob::heightFor (knobSize)));
}

void MacroKnob::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().withTrimmedTop ((float) FilmKnob::heightFor (knobSize)).reduced (2.0f, 0.0f);
    const auto c = palette::macro (macro);

    if (targets.isEmpty())
    {
        drawShadowedText (g, "unmapped", r.withHeight (14.0f), Justification::centred, serif (11.5f).italicised(), colour::ivoryDim.withAlpha (0.8f), 0.8f);
        return;
    }

    const int lines = jmin (2, targets.size());

    for (int i = 0; i < lines; ++i)
    {
        auto line = r.removeFromTop (14.0f);
        const bool more = i == lines - 1 && targets.size() > lines;
        const String text = more ? "+ " + String (targets.size() - i) + " more" : targets[i];
        const auto f = serif (11.5f);
        const float tw = jmin (line.getWidth() - 8.0f, GlyphArrangement::getStringWidth (f, text));
        const auto textArea = line.withSizeKeepingCentre (tw + 8.0f, line.getHeight());

        g.setColour (c.brighter (0.3f));
        g.fillEllipse (Rectangle<float> (4.0f, 4.0f).withCentre ({ textArea.getX() + 2.0f, line.getCentreY() }));
        drawShadowedText (g, text, textArea.withTrimmedLeft (7.0f), Justification::centredLeft, f, colour::ivory.withAlpha (0.9f), 0.9f);
    }
}

} // namespace skweepy::ui::celestial
