#include "EnvelopeGrid.h"

using namespace juce;

namespace skweepy::ui
{

namespace
{
    constexpr float pointRadius = 4.5f, hitRadius = 8.0f;
    constexpr float maxSeconds = 30.0f, maxBeats = 64.0f;

    EnvShape make (std::initializer_list<std::array<float, 3>> points, int sustain, int loop, bool sync)
    {
        EnvShape s;
        for (const auto& p : points) s.add (p[0], p[1], p[2]);
        s.sustain = sustain;
        s.loop = loop;
        s.sync = sync;
        s.sanitise();
        return s;
    }
}

EnvelopeGrid::EnvelopeGrid()
{
    shape = EnvShape::standard();
    look.font = [] (float h, bool bold) { return font (h, bold); };
    setTooltip ("Click to add a point, drag to move it (Shift: off the grid), drag a diamond to bend a segment, "
                "double-click a point to remove it. Right-click a point for sustain and loop, the empty grid for ready-made shapes. "
                "The wheel zooms.");
    setMouseCursor (MouseCursor::CrosshairCursor);
}

void EnvelopeGrid::setLook (const Look& l)
{
    look = l;
    if (look.font == nullptr)
        look.font = [] (float h, bool bold) { return font (h, bold); };
    repaint();
}

void EnvelopeGrid::setShape (const EnvShape& s)
{
    if (dragPoint >= 0 || dragHandle >= 0)
        return;                                         // never yank a shape out from under the mouse
    shape = s;
    shape.sanitise();
    zoomLength = 0.0f;
    fittedLength = viewLength();
    repaint();
}

void EnvelopeGrid::setPlayPosition (double t)
{
    if (std::abs (t - playPos) > 1.0e-4)
    {
        playPos = t;
        repaint();
    }
}

// ---- ready-made shapes --------------------------------------------------------------------------------------
StringArray EnvelopeGrid::readyMadeNames()
{
    return { "Pluck", "Swell", "ADSR", "Ramp Up", "Ramp Down", "Stutter 1/16", "Wobble 1/8", "Gate 1/8 T", "Drop" };
}

EnvShape EnvelopeGrid::readyMade (int index)
{
    switch (index)
    {
        case 0:  return make ({ { 0, 0, 0 }, { 0.002f, 1, 0 }, { 0.35f, 0, 0.6f } }, -1, -1, false);
        case 1:  return make ({ { 0, 0, 0 }, { 1.2f, 1, -0.3f }, { 1.5f, 0.85f, 0 }, { 2.3f, 0, 0.4f } }, 2, -1, false);
        case 2:  return EnvShape::standard();
        case 3:  return make ({ { 0, 0, 0 }, { 1.0f, 1, 0 } }, 1, -1, false);
        case 4:  return make ({ { 0, 1, 0 }, { 1.0f, 0, 0 } }, -1, -1, false);
        // loops: the part from the loop point to the sustain point repeats, so its length is the rhythm
        case 5:  return make ({ { 0, 1, 0 }, { 0.12f, 1, 0 }, { 0.125f, 0, 0 }, { 0.25f, 0, 0 } }, 3, 0, true);
        case 6:  return make ({ { 0, 0, 0 }, { 0.25f, 1, -0.4f }, { 0.5f, 0, 0.4f } }, 2, 0, true);
        case 7:  return make ({ { 0, 1, 0 }, { 0.22f, 1, 0 }, { 0.2333f, 0, 0 }, { 1.0f / 3.0f, 0, 0 } }, 3, 0, true);
        case 8:  return make ({ { 0, 1, 0 }, { 0.15f, 1, 0 }, { 0.8f, 0, 0.5f } }, -1, -1, false);
        default: return EnvShape::standard();
    }
}

// ---- geometry -----------------------------------------------------------------------------------------------
Rectangle<float> EnvelopeGrid::plot() const
{
    return getLocalBounds().toFloat().reduced (8.0f, 6.0f).withTrimmedTop (12.0f).withTrimmedBottom (11.0f);
}

float EnvelopeGrid::viewLength() const
{
    if (zoomLength > 0.0f)
        return zoomLength;
    if (dragPoint >= 0 || dragHandle >= 0)
        return fittedLength;                            // hold still while the mouse is down
    const float minimum = shape.sync ? 1.0f : 0.1f;
    return std::max (minimum, shape.endTime() * 1.1f);
}

double EnvelopeGrid::gridStep() const
{
    const double len = viewLength();
    static const double seconds[] = { 0.001, 0.002, 0.005, 0.01, 0.02, 0.05, 0.1, 0.2, 0.5, 1.0, 2.0, 5.0, 10.0 };
    static const double beats[]   = { 1.0 / 16.0, 0.125, 0.25, 0.5, 1.0, 2.0, 4.0, 8.0, 16.0 };
    if (shape.sync)
    {
        for (double b : beats) if (len / b <= 16.0) return b;
        return 16.0;
    }
    for (double s : seconds) if (len / s <= 12.0) return s;
    return 10.0;
}

float EnvelopeGrid::timeToX (float t) const     { const auto p = plot(); return p.getX() + p.getWidth() * t / viewLength(); }
float EnvelopeGrid::levelToY (float l) const    { const auto p = plot(); return p.getBottom() - p.getHeight() * l; }
float EnvelopeGrid::xToTime (float x) const     { const auto p = plot(); return (x - p.getX()) / p.getWidth() * viewLength(); }
float EnvelopeGrid::yToLevel (float y) const    { const auto p = plot(); return (p.getBottom() - y) / p.getHeight(); }

float EnvelopeGrid::snapTime (float t, bool free) const
{
    t = jlimit (0.0f, shape.sync ? maxBeats : maxSeconds, t);
    if (free) return t;
    const double step = gridStep() * 0.5;
    return (float) (std::round (t / step) * step);
}

float EnvelopeGrid::snapLevel (float l, bool free) const
{
    l = jlimit (0.0f, 1.0f, l);
    return free ? l : std::round (l * 8.0f) / 8.0f;
}

Point<float> EnvelopeGrid::pointPos (int i) const    { return { timeToX (shape.time[i]), levelToY (shape.level[i]) }; }

bool EnvelopeGrid::hasHandle (int seg) const
{
    return seg > 0 && seg < shape.count && shape.time[seg] - shape.time[seg - 1] > 1.0e-5f
        && std::abs (shape.level[seg] - shape.level[seg - 1]) > 1.0e-3f
        && timeToX (shape.time[seg]) - timeToX (shape.time[seg - 1]) > 14.0f;
}

Point<float> EnvelopeGrid::handlePos (int seg) const
{
    const float mid = 0.5f * (shape.time[seg - 1] + shape.time[seg]);
    return { timeToX (mid), levelToY (shape.valueAt (mid)) };
}

int EnvelopeGrid::pointAt (Point<float> pos) const
{
    int best = -1;
    float bestDist = hitRadius;
    for (int i = 0; i < shape.count; ++i)
    {
        const float d = pointPos (i).getDistanceFrom (pos);
        if (d <= bestDist) { best = i; bestDist = d; }
    }
    return best;
}

int EnvelopeGrid::handleAt (Point<float> pos) const
{
    for (int i = 1; i < shape.count; ++i)
        if (hasHandle (i) && handlePos (i).getDistanceFrom (pos) <= hitRadius)
            return i;
    return -1;
}

String EnvelopeGrid::timeText (double t) const
{
    if (shape.sync)
    {
        const double bars = t / 4.0;
        if (t >= 4.0 && std::abs (bars - std::round (bars)) < 1.0e-6)
            return String ((int) std::round (bars)) + (bars > 1.0 ? " bars" : " bar");
        const double whole = t / 4.0;                   // as a fraction of a bar
        for (int den : { 1, 2, 4, 8, 16, 32, 64 })
        {
            const double num = whole * den;
            if (std::abs (num - std::round (num)) < 1.0e-6)
                return String ((int) std::round (num)) + "/" + String (den);
        }
        return String (t, 2);
    }
    if (t < 1.0)
        return String (roundToInt (t * 1000.0)) + " ms";
    return String (t, t < 10.0 ? 1 : 0) + " s";
}

// ---- edits ----------------------------------------------------------------------------------------------------
int EnvelopeGrid::addPoint (float time, float level)
{
    if (shape.count >= EnvShape::maxPoints)
        return -1;
    int at = shape.count;
    for (int i = 1; i < shape.count; ++i)
        if (time < shape.time[i]) { at = i; break; }
    at = std::max (1, at);
    const float curve = at < shape.count ? shape.curve[at] : 0.0f;    // the new point splits that segment
    for (int i = shape.count; i > at; --i)
    {
        shape.time[i] = shape.time[i - 1];
        shape.level[i] = shape.level[i - 1];
        shape.curve[i] = shape.curve[i - 1];
    }
    shape.time[at] = std::max (time, shape.time[at - 1]);
    shape.level[at] = jlimit (0.0f, 1.0f, level);
    shape.curve[at] = curve;
    ++shape.count;
    if (shape.sustain >= at) ++shape.sustain;
    if (shape.loop >= at) ++shape.loop;
    changed();
    return at;
}

void EnvelopeGrid::movePoint (int i, float time, float level)
{
    if (! isPositiveAndBelow (i, shape.count))
        return;
    if (i == 0)
        time = 0.0f;
    else
    {
        const float lo = shape.time[i - 1];
        const float hi = i + 1 < shape.count ? shape.time[i + 1] : (shape.sync ? maxBeats : maxSeconds);
        time = jlimit (lo, hi, time);
    }
    shape.time[i] = time;
    shape.level[i] = jlimit (0.0f, 1.0f, level);
    changed();
}

void EnvelopeGrid::removePoint (int i)
{
    if (i <= 0 || i >= shape.count || shape.count <= 2)
        return;
    for (int j = i; j < shape.count - 1; ++j)
    {
        shape.time[j] = shape.time[j + 1];
        shape.level[j] = shape.level[j + 1];
        shape.curve[j] = shape.curve[j + 1];
    }
    --shape.count;
    if (shape.sustain == i) shape.sustain = -1;
    else if (shape.sustain > i) --shape.sustain;
    if (shape.loop == i) shape.loop = -1;
    else if (shape.loop > i) --shape.loop;
    changed();
}

void EnvelopeGrid::setSustain (int i)
{
    shape.sustain = i > 0 && i < shape.count ? i : -1;
    changed();
}

void EnvelopeGrid::setLoop (int i)
{
    shape.loop = i >= 0 && i < shape.sustain ? i : -1;
    changed();
}

void EnvelopeGrid::setSync (bool sync)
{
    if (sync == shape.sync)
        return;
    const float factor = sync ? 2.0f : 0.5f;            // at 120 BPM a quarter note is half a second
    for (int i = 0; i < shape.count; ++i)
        shape.time[i] = jmin (sync ? maxBeats : maxSeconds, shape.time[i] * factor);
    shape.sync = sync;
    zoomLength = 0.0f;
    changed();
}

void EnvelopeGrid::changed()
{
    shape.sanitise();
    repaint();
    if (onChange != nullptr)
        onChange (shape);
}

// ---- mouse ----------------------------------------------------------------------------------------------------
void EnvelopeGrid::mouseDown (const MouseEvent& e)
{
    fittedLength = viewLength();
    const auto pos = e.position;
    const int point = pointAt (pos);

    if (e.mods.isPopupMenu())
    {
        showMenu (point);
        return;
    }

    if (point >= 0)
    {
        dragPoint = point;
        return;
    }

    const int handle = handleAt (pos);
    if (handle >= 0)
    {
        dragHandle = handle;
        handleStartCurve = shape.curve[handle];
        return;
    }

    if (! plot().expanded (4.0f).contains (pos))
        return;
    const bool free = e.mods.isShiftDown();
    dragPoint = addPoint (jmax (0.0001f, snapTime (xToTime (pos.x), free)), snapLevel (yToLevel (pos.y), free));
}

void EnvelopeGrid::mouseDrag (const MouseEvent& e)
{
    const bool free = e.mods.isShiftDown();
    if (dragPoint >= 0)
    {
        movePoint (dragPoint, snapTime (xToTime (e.position.x), free), snapLevel (yToLevel (e.position.y), free));
        return;
    }
    if (dragHandle >= 0)
    {
        // up raises the middle of the segment: on a rise that moves fast first, on a fall slow first
        const float dir = shape.level[dragHandle] >= shape.level[dragHandle - 1] ? 1.0f : -1.0f;
        const float amount = -(float) e.getDistanceFromDragStartY() / 70.0f * (free ? 0.25f : 1.0f);
        shape.curve[dragHandle] = jlimit (-1.0f, 1.0f, handleStartCurve + dir * amount);
        changed();
    }
}

void EnvelopeGrid::mouseUp (const MouseEvent&)
{
    dragPoint = dragHandle = -1;
    repaint();                                           // refits the view to the shape
}

void EnvelopeGrid::mouseDoubleClick (const MouseEvent& e)
{
    const int handle = handleAt (e.position);
    if (handle >= 0 && pointAt (e.position) < 0)
    {
        shape.curve[handle] = 0.0f;                      // a straight line again
        changed();
        return;
    }
    const int point = pointAt (e.position);
    if (point > 0)
    {
        dragPoint = -1;
        removePoint (point);
    }
}

void EnvelopeGrid::mouseMove (const MouseEvent& e)
{
    const int p = pointAt (e.position), h = p < 0 ? handleAt (e.position) : -1;
    if (p != hoverPoint || h != hoverHandle)
    {
        hoverPoint = p;
        hoverHandle = h;
        setMouseCursor (p >= 0 ? MouseCursor::DraggingHandCursor : h >= 0 ? MouseCursor::UpDownResizeCursor : MouseCursor::CrosshairCursor);
        repaint();
    }
}

void EnvelopeGrid::mouseExit (const MouseEvent&)
{
    hoverPoint = hoverHandle = -1;
    repaint();
}

void EnvelopeGrid::mouseWheelMove (const MouseEvent&, const MouseWheelDetails& wheel)
{
    const float factor = std::pow (1.25f, -wheel.deltaY * 4.0f);
    const float minimum = shape.sync ? 0.25f : 0.02f, maximum = shape.sync ? maxBeats : maxSeconds;
    zoomLength = jlimit (minimum, maximum, viewLength() * factor);
    repaint();
}

void EnvelopeGrid::showMenu (int point)
{
    PopupMenu menu;
    auto safe = SafePointer<EnvelopeGrid> (this);

    if (point >= 0)
    {
        menu.addSectionHeader ("Point " + String (point + 1));
        menu.addItem ("Sustain here (the note waits at this point)", point > 0, shape.sustain == point,
                      [safe, point] { if (safe != nullptr) safe->setSustain (safe->shape.sustain == point ? -1 : point); });
        menu.addItem ("Loop from here back to the sustain point", shape.sustain > point, shape.loop == point,
                      [safe, point] { if (safe != nullptr) safe->setLoop (safe->shape.loop == point ? -1 : point); });
        menu.addItem ("Straighten the line to it", point > 0 && std::abs (shape.curve[point]) > 1.0e-4f, false,
                      [safe, point] { if (safe != nullptr) { safe->shape.curve[point] = 0.0f; safe->changed(); } });
        menu.addItem ("Delete point", point > 0 && shape.count > 2, false,
                      [safe, point] { if (safe != nullptr) safe->removePoint (point); });
        menu.addSeparator();
    }

    menu.addItem ("No sustain (runs to its end)", shape.sustain >= 0, false, [safe] { if (safe != nullptr) safe->setSustain (-1); });
    menu.addItem ("No loop", shape.loop >= 0, false, [safe] { if (safe != nullptr) safe->setLoop (-1); });
    menu.addItem ("Fit the view", zoomLength > 0.0f, false, [safe] { if (safe != nullptr) { safe->zoomLength = 0.0f; safe->repaint(); } });

    PopupMenu shapes;
    const auto names = readyMadeNames();
    for (int i = 0; i < names.size(); ++i)
        shapes.addItem (names[i], [safe, i]
        {
            if (safe == nullptr) return;
            safe->shape = readyMade (i);
            safe->zoomLength = 0.0f;
            safe->changed();
        });
    menu.addSeparator();
    menu.addSubMenu ("Start over with", shapes);

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withParentComponent (getTopLevelComponent()));
}

// ---- drawing --------------------------------------------------------------------------------------------------
void EnvelopeGrid::paint (Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    if (look.drawWindow != nullptr)
        look.drawWindow (g, bounds);
    else
        art::drawGlass (g, bounds, 8.0f, 2.0f);

    const auto p = plot();
    const float alpha = dimmed ? 0.45f : 1.0f;

    // the grid: time divisions (every other one stronger) and eighths of the level
    const double step = gridStep();
    const float len = viewLength();
    g.setFont (look.font (9.5f, false));
    for (int n = 0; ; ++n)
    {
        const double t = n * step;
        if (t > len + 1.0e-6) break;
        const float x = timeToX ((float) t);
        const bool strong = n % 2 == 0;
        g.setColour (look.grid.withAlpha ((strong ? 0.28f : 0.13f) * alpha));
        g.fillRect (x, p.getY(), 1.0f, p.getHeight());
        if (strong && n > 0 && x < p.getRight() - 18.0f)
        {
            g.setColour (look.textDim.withAlpha (0.8f * alpha));
            g.drawText (timeText (t), Rectangle<float> (x - 30.0f, p.getBottom() + 1.0f, 60.0f, 10.0f), Justification::centred, false);
        }
    }
    for (int i = 0; i <= 8; ++i)
    {
        g.setColour (look.grid.withAlpha ((i % 4 == 0 ? 0.3f : i % 2 == 0 ? 0.18f : 0.08f) * alpha));
        g.fillRect (p.getX(), levelToY ((float) i / 8.0f), p.getWidth(), 1.0f);
    }

    {
    Graphics::ScopedSaveState clip (g);
    g.reduceClipRegion (p.expanded (6.0f).toNearestInt());

    // the loop: shaded from the loop point to the sustain point
    if (shape.loops())
    {
        const float x0 = timeToX (shape.time[shape.loop]), x1 = timeToX (shape.time[shape.sustain]);
        g.setColour (trace.withAlpha (0.10f * alpha));
        g.fillRect (Rectangle<float> (x0, p.getY(), jmax (1.0f, x1 - x0), p.getHeight()));
        g.setColour (trace.withAlpha (0.55f * alpha));
        g.fillRect (x0, p.getY(), 1.0f, p.getHeight());
    }
    if (shape.sustain >= 0)
    {
        const float x = timeToX (shape.time[shape.sustain]);
        Path dash;
        dash.startNewSubPath (x, p.getY());
        dash.lineTo (x, p.getBottom());
        const float pattern[] = { 3.0f, 3.0f };
        PathStrokeType (1.0f).createDashedStroke (dash, dash, pattern, 2);
        g.setColour (look.text.withAlpha (0.55f * alpha));
        g.fillPath (dash);
    }

    // the shape
    Path line, fill;
    const int steps = jmax (64, roundToInt (p.getWidth()));
    const float end = jmax (len, shape.endTime());
    for (int i = 0; i <= steps; ++i)
    {
        const float t = end * (float) i / (float) steps;
        const Point<float> pt (timeToX (t), levelToY (shape.valueAt (t)));
        if (i == 0) { line.startNewSubPath (pt); fill.startNewSubPath (p.getX(), p.getBottom()); }
        line.lineTo (pt);
        fill.lineTo (pt);
    }
    fill.lineTo (timeToX (end), p.getBottom());
    fill.closeSubPath();
    g.setColour (trace.withAlpha (0.13f * alpha));
    g.fillPath (fill);
    art::strokeGlow (g, line, trace.withMultipliedAlpha (alpha), 1.7f);

    // bend handles
    for (int i = 1; i < shape.count; ++i)
        if (hasHandle (i))
        {
            const auto c = handlePos (i);
            Path diamond;
            const float r = hoverHandle == i || dragHandle == i ? 4.5f : 3.0f;
            diamond.addQuadrilateral (c.x, c.y - r, c.x + r, c.y, c.x, c.y + r, c.x - r, c.y);
            g.setColour (trace.withAlpha ((hoverHandle == i ? 0.95f : 0.5f) * alpha));
            g.fillPath (diamond);
        }

    // the points: the sustain point a ring, the loop point marked L
    for (int i = 0; i < shape.count; ++i)
    {
        const auto c = pointPos (i);
        const bool hot = i == hoverPoint || i == dragPoint;
        const float r = hot ? pointRadius + 1.5f : pointRadius;
        g.setColour (Colours::black.withAlpha (0.6f * alpha));
        g.fillEllipse (Rectangle<float> (r * 2.0f + 2.0f, r * 2.0f + 2.0f).withCentre (c));
        g.setColour ((i == shape.sustain ? look.text : trace).withAlpha (alpha));
        if (i == shape.sustain)
            g.drawEllipse (Rectangle<float> (r * 2.0f + 2.0f, r * 2.0f + 2.0f).withCentre (c), 1.8f);
        g.fillEllipse (Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c));
        if (i == shape.sustain || i == shape.loop)
        {
            g.setFont (look.font (9.0f, true));
            g.setColour (look.text.withAlpha (0.9f * alpha));
            g.drawText (i == shape.sustain ? "S" : "L", Rectangle<float> (12.0f, 10.0f).withCentre (c.translated (0.0f, c.y < p.getY() + 14.0f ? 12.0f : -11.0f)),
                        Justification::centred, false);
        }
    }

    // where the newest note is
    if (playPos >= 0.0)
    {
        const float x = timeToX ((float) playPos);
        g.setColour (look.text.withAlpha (0.35f * alpha));
        g.fillRect (x, p.getY(), 1.0f, p.getHeight());
        g.setColour (look.text.withAlpha (alpha));
        g.fillEllipse (Rectangle<float> (5.0f, 5.0f).withCentre ({ x, levelToY (shape.valueAt ((float) playPos)) }));
    }

    }

    // the label, top left; sync and length, top right
    g.setFont (look.font (10.5f, true));
    g.setColour (look.text.withAlpha (0.9f * alpha));
    const auto top = getLocalBounds().toFloat().reduced (9.0f, 4.0f).withHeight (13.0f);
    g.drawText (label, top, Justification::centredLeft, false);
    g.setFont (look.font (9.5f, false));
    g.setColour (look.textDim.withAlpha (alpha));
    g.drawText ((shape.sync ? "synced  " : "") + timeText (shape.endTime()), top, Justification::centredRight, false);
}

} // namespace skweepy::ui
