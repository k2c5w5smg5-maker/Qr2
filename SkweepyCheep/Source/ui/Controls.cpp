#include "Controls.h"

using namespace juce;

namespace skweepy::ui
{

void makeUnfocusable (Component& c)
{
    c.setWantsKeyboardFocus (false);
}

void setParameterWithGesture (AudioProcessorValueTreeState& params, const String& paramId, float plainValue)
{
    if (auto* p = params.getParameter (paramId))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (plainValue));
        p->endChangeGesture();
    }
}

//==============================================================================
MacroHub::MacroHub (EditorHost& h, AudioProcessorValueTreeState& params)
    : host (h)
{
    for (size_t i = 0; i < macroParams.size(); ++i)
    {
        macroParams[i] = params.getRawParameterValue (macroParam ((int) i));
        macroValues[i] = macroParams[i] != nullptr ? macroParams[i]->load() : 0.0f;
    }

    mappings = host.getMacroMappings();
}

void MacroHub::addKnob (ParamKnob& k)       { knobs.push_back (&k); }
void MacroHub::removeKnob (ParamKnob& k)    { knobs.erase (std::remove (knobs.begin(), knobs.end(), &k), knobs.end()); }

void MacroHub::refresh()
{
    mappings = host.getMacroMappings();
    pushToKnobs();

    if (onChange != nullptr)
        onChange();
}

void MacroHub::pollValues()
{
    bool changed = false;

    for (size_t i = 0; i < macroParams.size(); ++i)
    {
        const float v = macroParams[i] != nullptr ? macroParams[i]->load() : 0.0f;

        if (std::abs (v - macroValues[i]) > 0.0005f)
        {
            macroValues[i] = v;
            changed = true;
        }
    }

    if (changed)
        pushToKnobs();
}

void MacroHub::setMapMode (int macroOrMinusOne)
{
    const int m = isPositiveAndBelow (macroOrMinusOne, numMacros) ? macroOrMinusOne : -1;

    if (m == mapMode)
        return;

    mapMode = m;
    pushToKnobs();

    if (onChange != nullptr)
        onChange();
}

void MacroHub::toggleMapping (const String& paramId)
{
    if (mapMode < 0 || ! host.canMapToMacro (paramId))
        return;

    const bool mapped = std::any_of (mappings.begin(), mappings.end(), [&] (const EditorHost::MacroMapping& m)
                                     { return m.macro == mapMode && m.paramId == paramId; });

    if (mapped)
        host.removeMacroMapping (mapMode, paramId);
    else
        host.addMacroMapping (mapMode, paramId);

    refresh();
}

void MacroHub::removeMapping (int macro, const String& paramId)
{
    host.removeMacroMapping (macro, paramId);
    refresh();
}

void MacroHub::setDepth (int macro, const String& paramId, float depth)
{
    host.setMacroDepth (macro, paramId, jlimit (-1.0f, 1.0f, depth));
    refresh();
}

int MacroHub::countFor (int macro) const
{
    return (int) std::count_if (mappings.begin(), mappings.end(), [macro] (const EditorHost::MacroMapping& m) { return m.macro == macro; });
}

std::vector<EditorHost::MacroMapping> MacroHub::targetsOf (int macro) const
{
    std::vector<EditorHost::MacroMapping> result;

    for (const auto& m : mappings)
        if (m.macro == macro)
            result.push_back (m);

    return result;
}

void MacroHub::pushToKnobs()
{
    std::vector<ParamKnob::MacroArc> arcs;

    for (auto* knob : knobs)
    {
        arcs.clear();

        for (const auto& m : mappings)
            if (m.paramId == knob->getParamId() && isPositiveAndBelow (m.macro, numMacros))
                arcs.push_back ({ m.macro, m.depth, macroValues[(size_t) m.macro] });

        std::sort (arcs.begin(), arcs.end(), [] (const ParamKnob::MacroArc& a, const ParamKnob::MacroArc& b) { return a.macro < b.macro; });

        knob->setMacroArcs (arcs);
        knob->setMapMode (mapMode, mapMode >= 0 && host.canMapToMacro (knob->getParamId()));
    }
}

//==============================================================================
// The small numbered discs on a mapped knob. Clicking one unmaps that macro.
class ParamKnob::Badges : public Component,
                          public SettableTooltipClient
{
public:
    static constexpr int cell = 17;

    Badges()
    {
        setTooltip ("Mapped to this macro. Click the badge to unmap it.");
        setMouseCursor (MouseCursor::PointingHandCursor);
        makeUnfocusable (*this);
    }

    void setMacros (const std::vector<int>& newMacros)
    {
        if (newMacros == macros)
            return;

        macros = newMacros;
        setVisible (! macros.empty());
        repaint();
    }

    int getIdealWidth() const               { return cell * (int) macros.size(); }

    void paint (Graphics& g) override
    {
        for (size_t i = 0; i < macros.size(); ++i)
        {
            const auto r = Rectangle<int> ((int) i * cell, 0, cell, cell).toFloat().reduced (1.0f);
            g.setColour (Colours::white);
            g.fillEllipse (r);
            g.setColour (palette::macro (macros[i]));
            g.fillEllipse (r.reduced (1.2f));
            g.setColour (Colours::white);
            g.setFont (font (11.0f, true));
            g.drawText (String (macros[i] + 1), r, Justification::centred, false);
        }
    }

    void mouseUp (const MouseEvent& e) override
    {
        const int index = e.x / cell;

        if (e.mouseWasClicked() && isPositiveAndBelow (index, (int) macros.size()) && onUnmap != nullptr)
            onUnmap (macros[(size_t) index]);
    }

    std::function<void (int)> onUnmap;

private:
    std::vector<int> macros;
};

// Covers the knob while a macro is in map mode: a click toggles the mapping instead of turning the knob.
class ParamKnob::MapOverlay : public Component,
                              public SettableTooltipClient
{
public:
    MapOverlay()
    {
        setMouseCursor (MouseCursor::PointingHandCursor);
        makeUnfocusable (*this);
    }

    void configure (int newMacro, bool nowMapped, Rectangle<float> newKnobArea)
    {
        if (macro == newMacro && mapped == nowMapped && knobArea == newKnobArea)
            return;

        macro = newMacro;
        mapped = nowMapped;
        knobArea = newKnobArea;
        setTooltip (mapped ? "Click to unmap this knob from Macro " + String (macro + 1)
                           : "Click to map this knob to Macro " + String (macro + 1));
        repaint();
    }

    void paint (Graphics& g) override
    {
        const auto colour = palette::macro (macro);
        const auto c = knobArea.getCentre();
        const float radius = art::knobTrackRadius (knobArea) + 3.0f;
        const auto ring = Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (c);

        g.setColour (colour.withAlpha (mapped ? 0.38f : 0.16f));
        g.fillEllipse (ring);

        Path outline;
        outline.addEllipse (ring);
        g.setColour (colour);

        if (mapped)
        {
            g.strokePath (outline, PathStrokeType (2.6f));
        }
        else
        {
            Path dashed;
            const float dashes[] = { 4.0f, 3.2f };
            PathStrokeType (2.0f).createDashedStroke (dashed, outline, dashes, 2);
            g.fillPath (dashed);
        }

        // "+" to add, "-" to remove
        const auto disc = Rectangle<float> (15.0f, 15.0f).withCentre (c);
        g.setColour (Colours::white);
        g.fillEllipse (disc.expanded (1.2f));
        g.setColour (colour);
        g.fillEllipse (disc);
        g.setColour (Colours::white);
        g.fillRect (Rectangle<float> (8.0f, 2.0f).withCentre (c));

        if (! mapped)
            g.fillRect (Rectangle<float> (2.0f, 8.0f).withCentre (c));
    }

    void mouseUp (const MouseEvent& e) override
    {
        if (e.mouseWasClicked() && onClick != nullptr)
            onClick();
    }

    std::function<void()> onClick;

private:
    int macro = 0;
    bool mapped = false;
    Rectangle<float> knobArea;
};

//==============================================================================
ParamKnob::ParamKnob (UiContext& c, const String& idToUse, const String& nameToUse, const String& tooltip, Style styleToUse)
    : context (c), paramId (idToUse), name (nameToUse), style (styleToUse)
{
    setInterceptsMouseClicks (false, true);

    if (auto* p = context.params.getParameter (paramId))
    {
        const auto& range = p->getNormalisableRange();

        if (range.start < 0.0f && range.end > 0.0f)
            arcFrom = range.convertTo0to1 (0.0f);
    }
    else
    {
        jassertfalse;   // unknown parameter id
    }

    dial.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    dial.setTextBoxStyle (Slider::NoTextBox, true, 0, 0);
    dial.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    dial.setMouseDragSensitivity (200);
    dial.setTooltip (tooltip);
    dial.setTitle (name);
    dial.onValueChange = [this] { repaint(); };
    addAndMakeVisible (dial);

    badges = std::make_unique<Badges>();
    badges->onUnmap = [this] (int macro) { context.macros.removeMapping (macro, paramId); };
    addChildComponent (*badges);

    mapOverlay = std::make_unique<MapOverlay>();
    mapOverlay->onClick = [this] { context.macros.toggleMapping (paramId); };
    addChildComponent (*mapOverlay);

    if (context.params.getParameter (paramId) != nullptr)
        attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (context.params, paramId, dial);

    context.macros.addKnob (*this);
}

ParamKnob::~ParamKnob()
{
    context.macros.removeKnob (*this);
    attachment.reset();
}

void ParamKnob::setAccent (Colour c)                        { accent = c; repaint(); }
void ParamKnob::setChrome (bool b)                          { chrome = b; repaint(); }
void ParamKnob::setCapDot (Colour c, const String& text)    { capDot = c; capText = text; repaint(); }
void ParamKnob::setDimmed (bool dimmed)                     { setAlpha (dimmed ? dimmedAlpha : 1.0f); }

void ParamKnob::setMacroArcs (const std::vector<MacroArc>& newArcs)
{
    if (newArcs == arcs)
        return;

    const bool layoutChanged = newArcs.size() != arcs.size();
    arcs = newArcs;

    std::vector<int> macros;
    for (const auto& a : arcs)
        macros.push_back (a.macro);

    badges->setMacros (macros);

    if (layoutChanged)
        resized();

    repaint();
}

void ParamKnob::setMapMode (int macro, bool canMap)
{
    const bool show = macro >= 0 && canMap;

    if (show)
    {
        const bool mapped = std::any_of (arcs.begin(), arcs.end(), [macro] (const MacroArc& a) { return a.macro == macro; });
        mapOverlay->configure (macro, mapped, knobArea);
    }

    mapOverlay->setVisible (show);
}

void ParamKnob::resized()
{
    auto r = getLocalBounds().toFloat();

    if (style == Style::textRight)
    {
        knobArea = r.removeFromLeft (jmin (r.getHeight(), r.getWidth() * 0.5f));
        r.removeFromLeft (3.0f);
        const auto text = r.withSizeKeepingCentre (r.getWidth(), 30.0f);
        nameArea = text.withHeight (15.0f);
        valueArea = text.withTrimmedTop (15.0f);
    }
    else
    {
        if (style == Style::nameAbove)
            nameArea = r.removeFromTop (14.0f);

        valueArea = r.removeFromBottom (13.0f);
        const float side = jmin (r.getWidth(), r.getHeight());
        knobArea = r.withSizeKeepingCentre (side, side);
    }

    dial.setBounds (getLocalBounds());
    mapOverlay->setBounds (getLocalBounds());

    const int badgeW = badges->getIdealWidth();
    badges->setBounds (jmin (getWidth() - badgeW, roundToInt (knobArea.getRight()) - badgeW + 5),
                       jmax (0, roundToInt (knobArea.getY()) - 3), badgeW, Badges::cell);
}

void ParamKnob::paint (Graphics& g)
{
    const float value = (float) dial.valueToProportionOfLength (dial.getValue());

    art::KnobSpec k;
    k.area = knobArea;
    k.value = value;
    k.arcFrom = arcFrom;
    k.accent = accent;
    k.chrome = chrome;
    k.capDot = capDot;
    k.capText = capText;
    art::drawKnob (g, k);

    // how far each macro can move this knob (faint) and is moving it right now (solid)
    float radius = art::knobTrackRadius (knobArea) + 3.4f;

    for (const auto& arc : arcs)
    {
        const auto colour = palette::macro (arc.macro);
        const auto c = knobArea.getCentre();
        art::strokeKnobArc (g, c, radius, value, jlimit (0.0f, 1.0f, value + arc.depth), colour.withAlpha (0.30f), 2.0f);
        art::strokeKnobArc (g, c, radius, value, jlimit (0.0f, 1.0f, value + arc.depth * arc.value), colour, 2.0f);
        radius += 2.7f;
    }

    const auto just = style == Style::textRight ? Justification::centredLeft : Justification::centred;
    g.setColour (palette::ink);

    if (! nameArea.isEmpty())
    {
        g.setFont (font (11.5f, true));
        g.drawFittedText (name, nameArea.toNearestInt(), just, 1, 0.8f);
    }

    g.setFont (font (11.5f));
    g.drawFittedText (dial.getTextFromValue (dial.getValue()), valueArea.toNearestInt(), just, 1, 0.8f);
}

//==============================================================================
LampToggle::LampToggle (UiContext& c, const String& paramId, const String& label, TextStyle s, const String& tooltip)
    : ToggleButton (label), textStyle (s)
{
    setTooltip (tooltip);
    makeUnfocusable (*this);

    if (c.params.getParameter (paramId) != nullptr)
        attachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (c.params, paramId, *this);
    else
        jassertfalse;
}

namespace
{
    Font lampFont (LampToggle::TextStyle s)
    {
        switch (s)
        {
            case LampToggle::TextStyle::title:   return capsFont (12.0f);
            case LampToggle::TextStyle::number:  return font (15.0f, true);
            case LampToggle::TextStyle::label:   break;
        }

        return font (11.5f, true);
    }

    constexpr float lampTitleSize = 15.0f, lampSize = 18.0f;
}

int LampToggle::getIdealWidth() const
{
    const float lamp = textStyle == TextStyle::title ? lampTitleSize : lampSize;
    return roundToInt (6.0f + lamp + 6.0f + GlyphArrangement::getStringWidth (lampFont (textStyle), getButtonText()) + 8.0f);
}

void LampToggle::paintButton (Graphics& g, bool, bool)
{
    const auto r = getLocalBounds().toFloat();
    const bool title = textStyle == TextStyle::title;
    const float size = title ? lampTitleSize : lampSize;

    // titles line up with the stamped titles of the other plates
    const float centreY = title ? 12.5f : r.getCentreY();
    const auto lamp = Rectangle<float> (6.0f, centreY - size * 0.5f, size, size);
    art::drawLamp (g, lamp, palette::amber, getToggleState());

    const auto textArea = Rectangle<float>::leftTopRightBottom (lamp.getRight() + 6.0f, centreY - 9.0f, r.getRight(), centreY + 9.0f);

    if (title)
    {
        art::drawStampedText (g, getButtonText(), textArea, Justification::centredLeft, lampFont (textStyle));
    }
    else
    {
        g.setColour (palette::ink);
        g.setFont (lampFont (textStyle));
        g.drawText (getButtonText(), textArea, Justification::centredLeft, false);
    }
}

//==============================================================================
ChoiceBox::ChoiceBox (UiContext& c, const String& paramId, const String& caption, const String& tooltip)
{
    auto* param = c.params.getParameter (paramId);

    if (auto* choice = dynamic_cast<AudioParameterChoice*> (param))
        addItemList (choice->choices, 1);
    else
        jassertfalse;

    setTooltip (tooltip);
    setJustificationType (Justification::centredLeft);
    makeUnfocusable (*this);

    if (caption.isNotEmpty())
        getProperties().set (props::caption, caption);

    if (param != nullptr)
        attachment = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (c.params, paramId, *this);
}

//==============================================================================
EnvelopeView::EnvelopeView (AudioProcessorValueTreeState& state, const String& attackId, const String& decayId,
                            const String& sustainId, const String& releaseId)
{
    params = { state.getParameter (attackId), state.getParameter (decayId), state.getParameter (sustainId), state.getParameter (releaseId) };
    shown.fill (-1.0f);
    setInterceptsMouseClicks (true, false);
    refresh();
}

void EnvelopeView::refresh()
{
    bool changed = false;

    for (size_t i = 0; i < params.size(); ++i)
    {
        const float v = params[i] != nullptr ? params[i]->getValue() : 0.0f;

        if (std::abs (v - shown[i]) > 0.0005f)
        {
            shown[i] = v;
            changed = true;
        }
    }

    if (changed)
        repaint();
}

void EnvelopeView::paint (Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    art::drawGlass (g, bounds, 7.0f, 2.5f);

    const auto plot = bounds.reduced (10.0f, 7.0f);
    const float seg = plot.getWidth() * 0.26f;
    const float top = plot.getY() + 1.0f, bottom = plot.getBottom();
    const float x0 = plot.getX();
    const float xa = x0 + seg * (0.06f + 0.94f * shown[0]);
    const float xd = xa + seg * (0.06f + 0.94f * shown[1]);
    const float xs = xd + plot.getWidth() * 0.2f;
    const float xr = xs + seg * (0.06f + 0.94f * shown[3]);
    const float ys = bottom - (bottom - top) * shown[2];

    g.setColour (palette::glassTextDim.withAlpha (0.25f));
    g.fillRect (plot.getX(), bottom, plot.getWidth(), 1.0f);

    Path p;
    p.startNewSubPath (x0, bottom);
    p.lineTo (xa, top);
    p.quadraticTo (xa + (xd - xa) * 0.3f, ys, xd, ys);
    p.lineTo (xs, ys);
    p.quadraticTo (xs + (xr - xs) * 0.3f, bottom, xr, bottom);

    Path fill (p);
    fill.closeSubPath();
    g.setColour (palette::teal.withAlpha (0.12f));
    g.fillPath (fill);
    art::strokeGlow (g, p, palette::teal, 1.5f);

    g.setColour (Colours::white.withAlpha (0.9f));
    for (const auto& pt : { Point<float> (xa, top), Point<float> (xd, ys), Point<float> (xs, ys), Point<float> (xr, bottom) })
        g.fillEllipse (Rectangle<float> (3.6f, 3.6f).withCentre (pt));
}

//==============================================================================
BreathCurveView::BreathCurveView (AudioProcessorValueTreeState& state)
    : curveParam (state.getParameter (id::breathCurve))
{
    setTooltip ("How breath pressure turns into loudness. A curve below 1.00 is more sensitive to gentle breath; above 1.00 needs more air.");
    refresh (0.0f);
}

void BreathCurveView::refresh (float level)
{
    const float curve = curveParam != nullptr ? curveParam->convertFrom0to1 (curveParam->getValue()) : 1.0f;
    const float quantised = std::round (jlimit (0.0f, 1.0f, level) * 64.0f) / 64.0f;

    if (std::abs (curve - shownCurve) > 0.001f || std::abs (quantised - shownLevel) > 0.001f)
    {
        shownCurve = curve;
        shownLevel = quantised;
        repaint();
    }
}

void BreathCurveView::paint (Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    art::drawGlass (g, bounds, 7.0f, 2.5f);

    const auto plot = bounds.reduced (9.0f, 8.0f);
    g.setColour (palette::glassTextDim.withAlpha (0.22f));
    g.drawLine (plot.getX(), plot.getBottom(), plot.getRight(), plot.getY(), 1.0f);

    Path p;
    const int steps = 40;

    for (int i = 0; i <= steps; ++i)
    {
        const float x = (float) i / (float) steps;
        const float y = std::pow (x, jmax (0.05f, shownCurve));
        const Point<float> pt (plot.getX() + x * plot.getWidth(), plot.getBottom() - y * plot.getHeight());

        if (i == 0)
            p.startNewSubPath (pt);
        else
            p.lineTo (pt);
    }

    art::strokeGlow (g, p, palette::teal, 1.5f);

    // the label goes in whichever corner the curve leaves free
    g.setColour (palette::glassTextDim);
    g.setFont (capsFont (11.0f));
    g.drawText ("RESPONSE", plot.reduced (2.0f, 0.0f), shownCurve >= 1.0f ? Justification::topLeft : Justification::bottomRight, false);

    // shownLevel is the output loudness, so place the dot by height on the curve
    if (shownLevel > 0.0f)
    {
        const float x = std::pow (shownLevel, 1.0f / jmax (0.05f, shownCurve));
        const Point<float> pt (plot.getX() + x * plot.getWidth(), plot.getBottom() - shownLevel * plot.getHeight());
        g.setColour (palette::amber.withAlpha (0.35f));
        g.fillEllipse (Rectangle<float> (11.0f, 11.0f).withCentre (pt));
        g.setColour (palette::amber);
        g.fillEllipse (Rectangle<float> (5.0f, 5.0f).withCentre (pt));
    }
}

//==============================================================================
BeltMeter::BeltMeter()
{
    setInterceptsMouseClicks (false, false);
}

void BeltMeter::setLevel (float newLevel)
{
    newLevel = jlimit (0.0f, 1.0f, newLevel);
    const float w = (float) getWidth();

    if (std::abs (newLevel - level) * w < 0.5f)
        return;

    const int a = (int) std::floor (jmin (level, newLevel) * w) - 6;
    const int b = (int) std::ceil (jmax (level, newLevel) * w) + 6;
    level = newLevel;
    repaint (a, 0, b - a, getHeight());
}

void BeltMeter::paint (Graphics& g)
{
    if (level <= 0.0f)
        return;

    const auto r = getLocalBounds().toFloat();
    const float w = r.getWidth() * level;
    const auto core = r.reduced (0.0f, 2.0f).withWidth (w);

    // anchored to the whole belt, so partial repaints always agree with what is already drawn
    ColourGradient warm (Colour (0xffff6f1a), r.getX(), 0.0f, Colour (0xffffd45a), r.getRight(), 0.0f, false);
    g.setGradientFill (warm);
    g.fillRect (core);
    g.setColour (Colours::white.withAlpha (0.45f));
    g.fillRect (core.withHeight (1.0f));
    g.setColour (Colours::white.withAlpha (0.9f));
    g.fillRect (core.withLeft (jmax (core.getX(), core.getRight() - 2.0f)));
}

} // namespace skweepy::ui
