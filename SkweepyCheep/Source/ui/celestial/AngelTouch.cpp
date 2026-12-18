#include "AngelTouch.h"
#include "AngelParts.h"
#include "CelestialArt.h"
#include "../MapPanel.h"

using namespace juce;

namespace skweepy::ui::celestial
{

namespace
{
    constexpr float dragPixels = 200.0f;             // a drag this long (in design units) covers a whole range

    Colour lightOf (int being)
    {
        switch (being)
        {
            case 0:  return Colour (0xffe9d9a8);     // the tongue: pale gold
            case 1:  return Colour (0xffffc861);     // the ophan: gold
            default: return Colour (0xffa8d8ff);     // the seraph: sky blue
        }
    }

    float plainToNormal (const RangedAudioParameter& p, float plain)   { return p.convertTo0to1 (plain); }
}

// One part of the being as a control of its own, so the MAP panel can tell the parts apart: it covers the part's
// shape, names the part's up-and-down parameter, and hands the mouse on to the AngelTouch, which does the rest
// (the tooltip is the AngelTouch's too).
class AngelTouch::Spot : public Component,
                         public TooltipClient
{
public:
    Spot (AngelTouch& o, int partIndex) : owner (o), part (partIndex)
    {
        setWantsKeyboardFocus (false);
        setMouseClickGrabsKeyboardFocus (false);
        setRepaintsOnMouseActivity (false);
        setMouseCursor (MouseCursor::PointingHandCursor);
        setTitle (angel::part (owner.being, part).name);
        if (const auto* up = angel::part (owner.being, part).up)
            setMapParam (*this, up);
    }

    bool hitTest (int x, int y) override
    {
        return owner.partAt (getPosition().toFloat() + Point<float> ((float) x, (float) y)) == part;
    }

    String getTooltip() override                           { return owner.getTooltip(); }

    void mouseMove (const MouseEvent& e) override          { owner.mouseMove (e.getEventRelativeTo (&owner)); }
    void mouseExit (const MouseEvent& e) override          { owner.mouseExit (e.getEventRelativeTo (&owner)); }
    void mouseDown (const MouseEvent& e) override          { owner.mouseDown (e.getEventRelativeTo (&owner)); }
    void mouseDrag (const MouseEvent& e) override          { owner.mouseDrag (e.getEventRelativeTo (&owner)); }
    void mouseUp (const MouseEvent& e) override            { owner.mouseUp (e.getEventRelativeTo (&owner)); }
    void mouseDoubleClick (const MouseEvent& e) override   { owner.mouseDoubleClick (e.getEventRelativeTo (&owner)); }

private:
    AngelTouch& owner;
    const int part;
};

AngelTouch::AngelTouch (UiContext& c, int beingIndex, float beingDiameter)
    : context (c), being (beingIndex), diameter (beingDiameter)
{
    setWantsKeyboardFocus (false);
    setMouseClickGrabsKeyboardFocus (false);
    setRepaintsOnMouseActivity (false);

    for (int p = 0; p < angel::numParts (being); ++p)
    {
        spots.push_back (std::make_unique<Spot> (*this, p));
        addAndMakeVisible (*spots.back());
    }
}

AngelTouch::~AngelTouch() = default;

void AngelTouch::resized()
{
    // each spot is the box round its part's shape; inside the box it takes only the points that are the part's
    const auto toLocal = unitsToLocal();
    for (size_t p = 0; p < spots.size(); ++p)
    {
        auto shape = angel::outline (being, (int) p);
        shape.applyTransform (toLocal);
        spots[p]->setBounds (shape.getBounds().getSmallestIntegerContainer().expanded (1).getIntersection (getLocalBounds()));
    }
}

bool AngelTouch::mapIsPicking() const
{
    const auto* map = context.host.getModMap();
    return map != nullptr && map->isPicking();
}

RangedAudioParameter* AngelTouch::param (const char* paramId) const
{
    return paramId != nullptr ? context.params.getParameter (paramId) : nullptr;
}

AffineTransform AngelTouch::unitsToLocal() const
{
    const auto centre = getLocalBounds().toFloat().getCentre();
    return AffineTransform::scale (diameter).translated (centre);
}

Point<float> AngelTouch::toUnits (Point<float> local) const
{
    return (local - getLocalBounds().toFloat().getCentre()) / diameter;
}

int AngelTouch::partAt (Point<float> local) const
{
    return angel::partAt (being, toUnits (local));
}

bool AngelTouch::hitTest (int x, int y)
{
    return partAt ({ (float) x, (float) y }) >= 0;
}

String AngelTouch::getTooltip()
{
    const int p = hover >= 0 ? hover : active;
    if (p < 0)
        return {};

    const auto& info = angel::part (being, p);
    return String (info.name) + ": " + info.tooltip + " Double-click to put it back.";
}

//==============================================================================
void AngelTouch::switchOn (int p)
{
    const auto& info = angel::part (being, p);
    for (auto* id : info.needs)
        if (auto* s = param (id); s != nullptr && s->getValue() < 0.5f)
        {
            s->beginChangeGesture();
            s->setValueNotifyingHost (1.0f);
            s->endChangeGesture();
        }
}

void AngelTouch::begin (int p)
{
    end();
    active = p;
    switched = false;
    const auto& info = angel::part (being, p);

    if (auto* u = param (info.up))      { startUp = u->getValue();     u->beginChangeGesture(); }
    if (auto* a = param (info.across))  { startAcross = a->getValue(); a->beginChangeGesture(); }
}

void AngelTouch::moveTo (float up, float across)
{
    if (active < 0)
        return;

    const auto& info = angel::part (being, active);

    if (! switched && (std::abs (up) > 0.0f || std::abs (across) > 0.0f))
    {
        switched = true;
        switchOn (active);
    }

    if (auto* u = param (info.up))
        u->setValueNotifyingHost (jlimit (0.0f, 1.0f, startUp + up));
    if (auto* a = param (info.across))
        a->setValueNotifyingHost (jlimit (0.0f, 1.0f, startAcross + across));

    glow = 1.0f;
    repaint();
}

void AngelTouch::end()
{
    if (active < 0)
        return;

    const auto& info = angel::part (being, active);
    if (auto* u = param (info.up))      u->endChangeGesture();
    if (auto* a = param (info.across))  a->endChangeGesture();
    active = -1;
}

void AngelTouch::touch (int p, float up, float across)
{
    if (! isPositiveAndBelow (p, angel::numParts (being)))
        return;

    begin (p);
    moveTo (up, across);
    end();
    lit = p;
    repaint();
}

void AngelTouch::tap (int p)
{
    if (! isPositiveAndBelow (p, angel::numParts (being)))
        return;

    const auto& info = angel::part (being, p);

    if (info.tap == angel::Tap::toggle)
    {
        if (auto* s = param (info.tapParam))
        {
            s->beginChangeGesture();
            s->setValueNotifyingHost (s->getValue() >= 0.5f ? 0.0f : 1.0f);
            s->endChangeGesture();
        }
    }
    else
    {
        switchOn (p);

        if (info.tap == angel::Tap::next)
        {
            if (auto* m = param (info.tapParam))
            {
                // a menu or a whole number: one step on, round to the first after the last
                const int steps = jmax (2, m->getNumSteps());
                const int now = roundToInt (m->getValue() * (float) (steps - 1));
                m->beginChangeGesture();
                m->setValueNotifyingHost ((float) ((now + 1) % steps) / (float) (steps - 1));
                m->endChangeGesture();
            }
        }
        else if (auto* u = param (info.up); u != nullptr && info.numSteps > 0)
        {
            // the next of the part's values above where it is now (back to the first after the last)
            const float now = u->convertFrom0to1 (u->getValue());
            float next = info.steps[0];
            for (int i = 0; i < info.numSteps; ++i)
                if (info.steps[i] > now + 1.0e-3f * (1.0f + std::abs (now)))
                {
                    next = info.steps[i];
                    break;
                }

            u->beginChangeGesture();
            u->setValueNotifyingHost (plainToNormal (*u, next));
            u->endChangeGesture();
        }
    }

    lit = p;
    glow = 1.0f;
    repaint();
}

void AngelTouch::reset (int p)
{
    if (! isPositiveAndBelow (p, angel::numParts (being)))
        return;

    const auto& info = angel::part (being, p);
    for (auto* id : { info.up, info.across })
        if (auto* q = param (id))
        {
            q->beginChangeGesture();
            q->setValueNotifyingHost (q->getDefaultValue());
            q->endChangeGesture();
        }

    lit = p;
    glow = 1.0f;
    repaint();
}

void AngelTouch::showPart (int p, bool pressed)
{
    hover = p;
    lit = pressed ? p : -1;
    glow = pressed ? 1.0f : 0.0f;
    repaint();
}

void AngelTouch::tick()
{
    if (glow > 0.0f && active < 0)
    {
        glow = jmax (0.0f, glow - 0.06f);
        if (glow <= 0.0f)
            lit = -1;
        repaint();
    }
    else if (active >= 0)
    {
        repaint();                                    // the values may move with automation or a macro
    }
}

//==============================================================================
void AngelTouch::setHover (int p)
{
    if (p == hover)
        return;

    hover = p;
    setMouseCursor (p >= 0 ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
    repaint();
}

void AngelTouch::mouseMove (const MouseEvent& e)    { setHover (partAt (e.position)); }
void AngelTouch::mouseExit (const MouseEvent&)      { setHover (-1); }

void AngelTouch::mouseDown (const MouseEvent& e)
{
    const int p = partAt (e.position);
    setHover (p);
    dragging = false;

    if (p < 0)
        return;

    if (mapIsPicking())
    {
        // the MAP panel is open: the press picks the part's up-and-down parameter (the panel sees the touch) and
        // plays nothing, so no tap follows and nothing is switched on
        if (auto* u = param (angel::part (being, p).up))
        {
            u->beginChangeGesture();
            u->endChangeGesture();
        }
        lit = p;
        glow = 1.0f;
        repaint();
        return;
    }

    if (const int macro = context.macros.getMapMode(); macro >= 0)
    {
        // mapping a macro: the part's up-and-down parameter joins it (or leaves it)
        const auto& info = angel::part (being, p);
        if (info.up != nullptr && context.host.canMapToMacro (info.up))
            context.macros.toggleMapping (info.up);
        lit = p;
        glow = 1.0f;
        repaint();
        return;
    }

    begin (p);
    lit = p;
    glow = 1.0f;
    repaint();
}

void AngelTouch::mouseDrag (const MouseEvent& e)
{
    if (active < 0)
        return;

    const auto d = e.position - e.mouseDownPosition;
    if (! dragging && d.getDistanceFromOrigin() < 3.0f)
        return;

    dragging = true;
    const float fine = e.mods.isShiftDown() ? 0.2f : 1.0f;
    moveTo (-d.y * fine / dragPixels, d.x * fine / dragPixels);          // local units are design units
}

void AngelTouch::mouseUp (const MouseEvent&)
{
    const int p = active;
    end();

    if (p >= 0 && ! dragging)
        tap (p);

    dragging = false;
    repaint();
}

void AngelTouch::mouseDoubleClick (const MouseEvent&)
{
    if (hover >= 0 && context.macros.getMapMode() < 0 && ! mapIsPicking())
        reset (hover);
}

//==============================================================================
void AngelTouch::paint (Graphics& g)
{
    const int shown = active >= 0 ? active : (lit >= 0 ? lit : hover);
    if (shown < 0)
        return;

    const auto light = lightOf (being);
    const float strength = active >= 0 ? 1.0f : jmax (hover == shown ? 0.7f : 0.0f, glow);
    if (strength <= 0.0f)
        return;

    const auto toLocal = unitsToLocal();
    auto shape = angel::outline (being, shown);
    shape.applyTransform (toLocal);

    // the part's light: a soft fill, a glowing edge, and a dark line under a bright one so it reads on any colour
    g.setColour (light.withAlpha (0.16f * strength));
    g.fillPath (shape);

    for (int i = 3; i >= 1; --i)
    {
        g.setColour (light.withAlpha (0.12f * strength));
        g.strokePath (shape, PathStrokeType (2.0f + 5.0f * (float) i, PathStrokeType::curved, PathStrokeType::rounded));
    }

    g.setColour (Colours::black.withAlpha (0.55f * strength));
    g.strokePath (shape, PathStrokeType (4.0f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (light.interpolatedWith (Colours::white, 0.5f).withAlpha (strength));
    g.strokePath (shape, PathStrokeType (2.0f, PathStrokeType::curved, PathStrokeType::rounded));

    // its name and what it does now, on a dark label over the part
    const auto& info = angel::part (being, shown);
    StringArray lines;
    lines.add (String (info.name).toUpperCase());
    for (auto* id : { info.up, info.across })
        if (auto* q = param (id))
            lines.add (q->getName (40) + "  " + q->getCurrentValueAsText());

    const auto titleFont = caps (11.0f), valueFont = serif (12.5f);
    float w = 0.0f;
    for (int i = 0; i < lines.size(); ++i)
        w = jmax (w, GlyphArrangement::getStringWidth (i == 0 ? titleFont : valueFont, lines[i]));

    const float h = 18.0f + 17.0f * (float) (lines.size() - 1) + 10.0f;
    auto box = Rectangle<float> (w + 24.0f, h).withCentre (angel::anchor (being, shown).transformedBy (toLocal));
    box = box.constrainedWithin (getLocalBounds().toFloat().reduced (4.0f));

    g.setColour (Colour (0xe0100c18).withMultipliedAlpha (jmin (1.0f, strength * 1.4f)));
    g.fillRoundedRectangle (box, 8.0f);
    g.setColour (light.withAlpha (0.7f * strength));
    g.drawRoundedRectangle (box, 8.0f, 1.0f);

    auto text = box.reduced (12.0f, 5.0f);
    g.setColour (light.withAlpha (jmin (1.0f, strength * 1.3f)));
    g.setFont (titleFont);
    g.drawText (lines[0], text.removeFromTop (18.0f), Justification::centred, false);
    g.setFont (valueFont);
    g.setColour (Colours::white.withAlpha (0.92f * jmin (1.0f, strength * 1.3f)));
    for (int i = 1; i < lines.size(); ++i)
        g.drawText (lines[i], text.removeFromTop (17.0f), Justification::centred, false);
}

} // namespace skweepy::ui::celestial
