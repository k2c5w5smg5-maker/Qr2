#include "KiwiDisplays.h"

#include <complex>

#include "../WtProcessor.h"

using namespace juce;

namespace skweepy::wt
{

namespace
{
    constexpr float twoPi = MathConstants<float>::twoPi;

    // a filled curve with a glowing line: the house style for every display
    void drawCurve (Graphics& g, const Path& line, Rectangle<float> area, float baseY, Colour c, bool fill = true)
    {
        if (fill)
        {
            Path f (line);
            f.lineTo (line.getCurrentPosition().x, baseY);
            f.lineTo (line.getBounds().getX(), baseY);
            f.closeSubPath();
            g.setGradientFill (ColourGradient (c.withAlpha (0.35f), 0.0f, area.getY(), c.withAlpha (0.04f), 0.0f, area.getBottom(), false));
            g.fillPath (f);
        }
        g.setColour (c.withAlpha (0.25f));
        g.strokePath (line, PathStrokeType (4.0f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (c);
        g.strokePath (line, PathStrokeType (1.6f, PathStrokeType::curved, PathStrokeType::rounded));
    }

    void caption (Graphics& g, Rectangle<float> area, const String& text, Justification j = Justification::topLeft)
    {
        g.setColour (kiwi::textDim);
        g.setFont (kiwi::font (11.0f));
        g.drawText (text, area.reduced (4.0f, 2.0f), j);
    }
}

// ---- ParamWatch -------------------------------------------------------------------------------------------------------------
void ParamWatch::watch (APVTS& s, const String& id)
{
    if (auto* p = s.getRawParameterValue (id))
    {
        params.push_back (p);
        last.push_back (p->load (std::memory_order_relaxed));
    }
    first = true;
}

bool ParamWatch::changed()
{
    bool moved = first;
    first = false;
    for (size_t i = 0; i < params.size(); ++i)
    {
        const float v = params[i]->load (std::memory_order_relaxed);
        if (std::abs (v - last[i]) > 1.0e-7f) { last[i] = v;  moved = true; }
    }
    return moved;
}

// ---- Display ----------------------------------------------------------------------------------------------------------------
void Display::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setGradientFill (ColourGradient (Colour (0xff030406), r.getX(), r.getY(), Colour (0xff0a0c11), r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, 9.0f);
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.16f), r.getX(), r.getY(), Colours::white.withAlpha (0.04f), r.getX(), r.getBottom(), false));
    g.drawRoundedRectangle (r.reduced (0.5f), 9.0f, 1.0f);
    if (drawGrid)
    {
        g.setColour (Colours::white.withAlpha (0.035f));
        for (int i = 1; i < 8; ++i)
            g.fillRect (r.getX() + r.getWidth() * (float) i / 8.0f, r.getY() + 3.0f, 1.0f, r.getHeight() - 6.0f);
        for (int i = 1; i < 4; ++i)
            g.fillRect (r.getX() + 3.0f, r.getY() + r.getHeight() * (float) i / 4.0f, r.getWidth() - 6.0f, 1.0f);
    }
    {
        Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (getLocalBounds().reduced (1));
        paintContent (g, r.reduced (6.0f, 5.0f));
    }
    g.setColour (Colours::black.withAlpha (0.5f));
    g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
}

// ---- WavetableView ----------------------------------------------------------------------------------------------------------
WavetableView::WavetableView (WtProcessor& p, int o) : proc (p), osc (o)
{
    drawGrid = false;
    for (auto* id : { "table", "pos", "on" })
        watch.watch (proc.apvts, pid::osc (osc, id));
    proc.getWavetableBroadcaster().addChangeListener (this);
}

WavetableView::~WavetableView()
{
    proc.getWavetableBroadcaster().removeChangeListener (this);
}

void WavetableView::tick()
{
    const void* t = proc.getDisplayTable (osc);
    const bool tableMoved = t != lastTable;
    lastTable = t;
    if (watch.changed() || tableMoved)
        repaint();
}

void WavetableView::paintContent (Graphics& g, Rectangle<float> area)
{
    const Table* t = proc.getDisplayTable (osc);
    const bool on = paramValue (proc.apvts, pid::osc (osc, "on")) > 0.5f;
    const float pos = jlimit (0.0f, 1.0f, paramValue (proc.apvts, pid::osc (osc, "pos")));
    const Colour accent = on ? kiwi::green : kiwi::textFaint;
    if (t == nullptr || t->numFrames <= 0)
        return;

    const int frames = t->numFrames;
    const float exact = pos * (float) (frames - 1);
    constexpr int points = 160;

    auto framePath = [&] (float frameF, Rectangle<float> box, float amp)
    {
        const int f0 = jlimit (0, frames - 1, (int) std::floor (frameF));
        const int f1 = jmin (frames - 1, f0 + 1);
        const float k = frameF - (float) f0;
        const float* a = t->data (f0, 0);
        const float* b = t->data (f1, 0);
        Path p;
        for (int i = 0; i <= points; ++i)
        {
            const int s = jmin (frameSize - 1, i * frameSize / points);
            const float v = a[s] + (b[s] - a[s]) * k;
            const float x = box.getX() + box.getWidth() * (float) i / (float) points;
            const float y = box.getCentreY() - v * amp;
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        return p;
    };

    // the stack: frame 0 at the front (bottom left), the last frame at the back (top right)
    const int shown = jmin (frames, 28);
    const float depthX = area.getWidth() * 0.20f, depthY = area.getHeight() * 0.36f;
    const auto front = Rectangle<float> (area.getX(), area.getY() + depthY, area.getWidth() - depthX, area.getHeight() - depthY);
    const float amp = front.getHeight() * 0.46f;
    auto boxAt = [&] (float d) { return front.translated (depthX * d, -depthY * d); };

    if (frames > 1)
    {
        for (int i = shown - 1; i >= 0; --i)
        {
            const float d = (float) i / (float) (shown - 1);
            const float frameF = d * (float) (frames - 1);
            g.setColour (Colours::white.withAlpha (0.07f + 0.10f * (1.0f - d)));
            g.strokePath (framePath (frameF, boxAt (d), amp), PathStrokeType (1.0f));
        }
    }

    const float dNow = frames > 1 ? exact / (float) (frames - 1) : 0.0f;
    const auto box = frames > 1 ? boxAt (dNow) : area.reduced (0.0f, 4.0f);
    const float ampNow = frames > 1 ? amp : box.getHeight() * 0.46f;
    const auto line = framePath (exact, box, ampNow);
    {
        Path f (line);
        f.lineTo (box.getRight(), box.getCentreY());
        f.lineTo (box.getX(), box.getCentreY());
        f.closeSubPath();
        g.setColour (accent.withAlpha (0.18f));
        g.fillPath (f);
    }
    g.setColour (accent.withAlpha (0.3f));
    g.strokePath (line, PathStrokeType (4.0f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (accent.brighter (0.2f));
    g.strokePath (line, PathStrokeType (1.7f, PathStrokeType::curved, PathStrokeType::rounded));

    g.setColour (kiwi::textDim);
    g.setFont (kiwi::font (11.0f));
    g.drawText (String (t->name), area.removeFromTop (14.0f), Justification::topLeft);
    if (frames > 1)
        g.drawText ("frame " + String (roundToInt (exact) + 1) + " / " + String (frames),
                    Rectangle<float> (area.getRight() - 110.0f, area.getBottom() - 14.0f, 110.0f, 14.0f), Justification::bottomRight);
}

// ---- FilterView -------------------------------------------------------------------------------------------------------------
FilterView::FilterView (APVTS& s, int f) : state (s), filter (f)
{
    for (auto* id : { "on", "type", "cut", "res", "mix" })
        watch.watch (state, pid::filt (filter, id));
}

void FilterView::paintContent (Graphics& g, Rectangle<float> area)
{
    using C = std::complex<float>;
    const bool on = paramValue (state, pid::filt (filter, "on")) > 0.5f;
    const int type = roundToInt (paramValue (state, pid::filt (filter, "type")));
    const float cut = paramValue (state, pid::filt (filter, "cut"));
    const float res = paramValue (state, pid::filt (filter, "res"));
    const float mix = paramValue (state, pid::filt (filter, "mix"));
    const float q = 0.6f + res * res * 9.0f;

    auto response = [&] (float hz) -> float
    {
        const float x = hz / cut;
        const C s (0.0f, x);
        auto lp2 = [&] (float qq) { return 1.0f / (s * s + s / qq + 1.0f); };
        auto hp2 = [&] (float qq) { return (s * s) / (s * s + s / qq + 1.0f); };
        auto bp2 = [&] (float qq) { return (s / qq) / (s * s + s / qq + 1.0f); };
        C h (1.0f, 0.0f);
        switch (type)
        {
            case fLadder24: { const C p = 1.0f + s; h = 1.0f / (p * p * p * p + res * 3.6f); h *= 1.0f + res * 3.6f; break; }
            case fLow12:    h = lp2 (q); break;
            case fLow24:    h = lp2 (0.54f) * lp2 (q); break;
            case fLow6:     h = 1.0f / (1.0f + s); break;
            case fHigh12:   h = hp2 (q); break;
            case fHigh24:   h = hp2 (0.54f) * hp2 (q); break;
            case fHigh6:    h = s / (1.0f + s); break;
            case fBand12:   h = bp2 (q); break;
            case fBand24:   h = bp2 (q) * bp2 (q); break;
            case fNotch:    h = (s * s + 1.0f) / (s * s + s / jmax (0.7f, q * 0.6f) + 1.0f); break;
            case fPeak:     h = 1.0f + bp2 (q) * (res * 6.0f); break;
            case fVowel:
            {
                const float ratios[] = { 1.0f, 2.6f, 4.2f }, gains[] = { 1.0f, 0.6f, 0.35f };
                h = 0.0f;
                for (int i = 0; i < 3; ++i)
                {
                    const C si (0.0f, hz / (cut * ratios[i]));
                    h += gains[i] * (si / (4.0f + res * 8.0f)) / (si * si + si / (4.0f + res * 8.0f) + 1.0f);
                }
                break;
            }
            case fCombP: case fCombM:
            {
                const float gfb = (type == fCombP ? 1.0f : -1.0f) * res * 0.92f;
                const C e = std::exp (C (0.0f, -twoPi * x));
                h = (1.0f - std::abs (gfb)) / (1.0f - gfb * e);
                break;
            }
            default: break;
        }
        const C total = h * mix + (1.0f - mix);
        return Decibels::gainToDecibels (std::abs (total), -60.0f);
    };

    const float lo = std::log (20.0f), hi = std::log (20000.0f);
    const float topDb = 24.0f, botDb = -36.0f;
    auto yOf = [&] (float db) { return jmap (jlimit (botDb, topDb, db), topDb, botDb, area.getY(), area.getBottom()); };

    g.setColour (Colours::white.withAlpha (0.08f));
    g.fillRect (area.getX(), yOf (0.0f), area.getWidth(), 1.0f);

    Path p;
    const int n = jmax (32, (int) area.getWidth());
    for (int i = 0; i <= n; ++i)
    {
        const float xf = (float) i / (float) n;
        const float hz = std::exp (lo + (hi - lo) * xf);
        const float x = area.getX() + xf * area.getWidth();
        const float y = yOf (response (hz));
        if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
    drawCurve (g, p, area, area.getBottom() + 6.0f, on ? kiwi::amber : kiwi::textFaint);

    const float cx = area.getX() + (std::log (cut) - lo) / (hi - lo) * area.getWidth();
    g.setColour ((on ? kiwi::amber : kiwi::textFaint).withAlpha (0.35f));
    g.fillRect (cx - 0.5f, area.getY(), 1.0f, area.getHeight());
    caption (g, area, paramText (state, pid::filt (filter, "cut")), Justification::topRight);
}

// ---- EnvView ----------------------------------------------------------------------------------------------------------------
EnvView::EnvView (APVTS& s) : state (s)  { setIndex (0); }

void EnvView::setIndex (int i)
{
    index = i;
    watch.clear();
    for (auto* id : { "del", "att", "hold", "dec", "sus", "rel" })
        watch.watch (state, pid::env (index, id));
    repaint();
}

void EnvView::paintContent (Graphics& g, Rectangle<float> area)
{
    auto v = [&] (const char* id) { return paramValue (state, pid::env (index, id)); };
    const float del = v ("del"), att = v ("att"), hold = v ("hold"), dec = v ("dec"), sus = v ("sus"), rel = v ("rel");
    auto width = [] (float ms) { return std::sqrt (jmax (0.0f, ms)); };
    const float sustainW = 0.18f;
    const float total = width (del) + width (att) + width (hold) + width (dec) + width (rel);
    const float unitW = area.getWidth() * (1.0f - sustainW) / jmax (1.0f, total);
    const float top = area.getY() + 14.0f, bottom = area.getBottom() - 1.0f;
    auto yOf = [&] (float level) { return bottom - level * (bottom - top); };

    Path p;
    float x = area.getX();
    p.startNewSubPath (x, bottom);
    x += width (del) * unitW;
    p.lineTo (x, bottom);
    const float ax0 = x, ax1 = x + width (att) * unitW;
    for (int i = 1; i <= 24; ++i)
    {
        const float u = (float) i / 24.0f;
        p.lineTo (ax0 + (ax1 - ax0) * u, yOf (1.0f - std::pow (1.0f - u, 2.2f)));
    }
    x = ax1 + width (hold) * unitW;
    p.lineTo (x, yOf (1.0f));
    const float dx0 = x, dx1 = x + width (dec) * unitW;
    for (int i = 1; i <= 24; ++i)
    {
        const float u = (float) i / 24.0f;
        p.lineTo (dx0 + (dx1 - dx0) * u, yOf (sus + (1.0f - sus) * std::pow (1.0f - u, 3.0f)));
    }
    x = dx1 + area.getWidth() * sustainW;
    p.lineTo (x, yOf (sus));
    const float rx0 = x, rx1 = jmin (area.getRight(), x + width (rel) * unitW);
    for (int i = 1; i <= 24; ++i)
    {
        const float u = (float) i / 24.0f;
        p.lineTo (rx0 + (rx1 - rx0) * u, yOf (sus * std::pow (1.0f - u, 3.0f)));
    }
    drawCurve (g, p, area, bottom, kiwi::amber);

    // the sustain stretch, dashed
    g.setColour (kiwi::amber.withAlpha (0.4f));
    const float dash[] = { 3.0f, 3.0f };
    g.drawDashedLine (Line<float> (dx1, yOf (sus), dx1, bottom), dash, 2, 1.0f);
    g.drawDashedLine (Line<float> (rx0, yOf (sus), rx0, bottom), dash, 2, 1.0f);
    caption (g, area, "ENV " + String (index + 1) + "   A " + paramText (state, pid::env (index, "att")) + "   D " + paramText (state, pid::env (index, "dec"))
                      + "   S " + paramText (state, pid::env (index, "sus")) + "   R " + paramText (state, pid::env (index, "rel")));
}

// ---- LfoView ----------------------------------------------------------------------------------------------------------------
LfoView::LfoView (APVTS& s) : state (s)  { setIndex (0); }

void LfoView::setIndex (int i)
{
    index = i;
    watch.clear();
    for (auto* id : { "shape", "phase", "bip", "rate", "sync" })
        watch.watch (state, pid::lfo (index, id));
    repaint();
}

void LfoView::paintContent (Graphics& g, Rectangle<float> area)
{
    const int shape = roundToInt (paramValue (state, pid::lfo (index, "shape")));
    const float phase = paramValue (state, pid::lfo (index, "phase"));
    const bool bip = paramValue (state, pid::lfo (index, "bip")) > 0.5f;
    static constexpr float randoms[] = { 0.3f, -0.7f, 0.85f, -0.2f, 0.55f, -0.9f, 0.1f, 0.7f, -0.45f, 0.95f, -0.6f, 0.25f, -0.1f, 0.65f, -0.8f, 0.4f };

    auto value = [&] (float t)          // -1 .. 1 over two cycles
    {
        float u = t + phase;
        u -= std::floor (u);
        switch (shape)
        {
            case lsSine:     return std::sin (twoPi * u);
            case lsTriangle: return u < 0.25f ? 4.0f * u : u < 0.75f ? 2.0f - 4.0f * u : 4.0f * u - 4.0f;
            case lsSawUp:    return 2.0f * u - 1.0f;
            case lsSawDown:  return 1.0f - 2.0f * u;
            case lsSquare:   return u < 0.5f ? 1.0f : -1.0f;
            case lsRandom:   { const int k = (int) std::floor ((t + phase) * 4.0f); return randoms[(size_t) (k & 15)]; }
            case lsSmoothRandom:
            {
                const float x = (t + phase) * 4.0f;
                const int k = (int) std::floor (x);
                const float f = x - (float) k, w = 0.5f - 0.5f * std::cos (MathConstants<float>::pi * f);
                return randoms[(size_t) (k & 15)] * (1.0f - w) + randoms[(size_t) ((k + 1) & 15)] * w;
            }
            default: return 0.0f;
        }
    };

    const float top = area.getY() + 14.0f, bottom = area.getBottom() - 2.0f;
    auto yOf = [&] (float v) { return bip ? jmap (v, 1.0f, -1.0f, top, bottom) : jmap (0.5f + 0.5f * v, 1.0f, 0.0f, top, bottom); };
    g.setColour (Colours::white.withAlpha (0.1f));
    g.fillRect (area.getX(), bip ? (top + bottom) * 0.5f : bottom, area.getWidth(), 1.0f);
    g.fillRect (area.getCentreX(), top, 1.0f, bottom - top);

    Path p;
    const int n = jmax (64, (int) area.getWidth());
    const bool steps = shape == lsSquare || shape == lsRandom;
    float prev = 0.0f;
    for (int i = 0; i <= n; ++i)
    {
        const float t = 2.0f * (float) i / (float) n;
        const float vv = value (jmin (t, 1.9999f));
        const float x = area.getX() + area.getWidth() * (float) i / (float) n;
        if (i == 0) p.startNewSubPath (x, yOf (vv));
        else
        {
            if (steps && std::abs (vv - prev) > 1.0e-6f) p.lineTo (x, yOf (prev));
            p.lineTo (x, yOf (vv));
        }
        prev = vv;
    }
    drawCurve (g, p, area, bip ? (top + bottom) * 0.5f : bottom, kiwi::sky);

    const int sync = roundToInt (paramValue (state, pid::lfo (index, "sync")));
    caption (g, area, "LFO " + String (index + 1) + "   " + (sync == 0 ? paramText (state, pid::lfo (index, "rate")) : String (lfoSyncNames()[(size_t) sync]))
                      + (bip ? "   bipolar" : "   unipolar"));
}

// ---- EqView -----------------------------------------------------------------------------------------------------------------
EqView::EqView (APVTS& s) : state (s)
{
    for (auto* id : { "eq_on", "eq_low", "eq_lowf", "eq_mid", "eq_midf", "eq_midq", "eq_high", "eq_highf" })
        watch.watch (state, id);
}

void EqView::paintContent (Graphics& g, Rectangle<float> area)
{
    auto v = [&] (const char* id) { return paramValue (state, id); };
    const bool on = v ("eq_on") > 0.5f;
    const float lowG = v ("eq_low"), lowF = v ("eq_lowf"), midG = v ("eq_mid"), midF = v ("eq_midf"), midQ = v ("eq_midq"), highG = v ("eq_high"), highF = v ("eq_highf");
    const float lo = std::log (20.0f), hi = std::log (20000.0f);
    auto yOf = [&] (float db) { return jmap (jlimit (-20.0f, 20.0f, db), 20.0f, -20.0f, area.getY(), area.getBottom()); };
    g.setColour (Colours::white.withAlpha (0.1f));
    g.fillRect (area.getX(), yOf (0.0f), area.getWidth(), 1.0f);

    Path p;
    const int n = jmax (32, (int) area.getWidth());
    for (int i = 0; i <= n; ++i)
    {
        const float xf = (float) i / (float) n;
        const float f = std::exp (lo + (hi - lo) * xf);
        const float rl = f / lowF, rh = f / highF, rm = midQ * (f / midF - midF / f);
        const float db = lowG / (1.0f + rl * rl) + highG * (rh * rh) / (1.0f + rh * rh) + midG / (1.0f + rm * rm);
        const float x = area.getX() + xf * area.getWidth(), y = yOf (db);
        if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
    drawCurve (g, p, area, yOf (0.0f), on ? kiwi::amber : kiwi::textFaint);
}

// ---- DistView ---------------------------------------------------------------------------------------------------------------
DistView::DistView (APVTS& s) : state (s)
{
    for (auto* id : { "dist_on", "dist_type", "dist_drive", "dist_mix" })
        watch.watch (state, id);
}

void DistView::paintContent (Graphics& g, Rectangle<float> area)
{
    const bool on = paramValue (state, "dist_on") > 0.5f;
    const int type = roundToInt (paramValue (state, "dist_type"));
    const float drive = paramValue (state, "dist_drive"), mix = paramValue (state, "dist_mix");
    const float gain = 1.0f + drive * 15.0f;

    auto shape = [&] (float x)
    {
        const float d = x * gain;
        switch (type)
        {
            case 0:  return std::tanh (d + 0.25f * drive) - std::tanh (0.25f * drive);       // tube: a little asymmetric
            case 1:  return std::tanh (d);
            case 2:  return jlimit (-1.0f, 1.0f, d);
            case 3:  return d > 0.0f ? std::tanh (d) : std::tanh (d * 0.4f);
            case 4:  return std::sin (d * MathConstants<float>::halfPi);
            case 5:  { const float steps = 2.0f + (1.0f - drive) * 30.0f; return std::round (x * steps) / steps; }
            default: return x;
        }
    };

    auto r = area.withSizeKeepingCentre (jmin (area.getWidth(), area.getHeight() * 1.6f), area.getHeight());
    g.setColour (Colours::white.withAlpha (0.1f));
    g.fillRect (r.getX(), r.getCentreY(), r.getWidth(), 1.0f);
    g.fillRect (r.getCentreX(), r.getY(), 1.0f, r.getHeight());
    Path p;
    const int n = 120;
    for (int i = 0; i <= n; ++i)
    {
        const float x = -1.0f + 2.0f * (float) i / (float) n;
        const float y = jlimit (-1.0f, 1.0f, shape (x) * mix + x * (1.0f - mix));
        const float px = jmap (x, -1.0f, 1.0f, r.getX(), r.getRight()), py = jmap (y, 1.0f, -1.0f, r.getY(), r.getBottom());
        if (i == 0) p.startNewSubPath (px, py); else p.lineTo (px, py);
    }
    drawCurve (g, p, area, r.getBottom(), on ? kiwi::amber : kiwi::textFaint, false);
}

// ---- CompView ---------------------------------------------------------------------------------------------------------------
CompView::CompView (APVTS& s) : state (s)
{
    for (auto* id : { "comp_on", "comp_thresh", "comp_ratio", "comp_gain" })
        watch.watch (state, id);
}

void CompView::paintContent (Graphics& g, Rectangle<float> area)
{
    const bool on = paramValue (state, "comp_on") > 0.5f;
    const float thr = paramValue (state, "comp_thresh"), ratio = paramValue (state, "comp_ratio"), makeup = paramValue (state, "comp_gain");
    auto r = area.withSizeKeepingCentre (jmin (area.getWidth(), area.getHeight() * 1.6f), area.getHeight());
    auto px = [&] (float db) { return jmap (db, -60.0f, 0.0f, r.getX(), r.getRight()); };
    auto py = [&] (float db) { return jmap (jlimit (-60.0f, 12.0f, db), 12.0f, -60.0f, r.getY(), r.getBottom()); };
    g.setColour (Colours::white.withAlpha (0.1f));
    g.drawLine (px (-60.0f), py (-60.0f), px (0.0f), py (0.0f), 1.0f);
    g.fillRect (px (thr), r.getY(), 1.0f, r.getHeight());
    Path p;
    for (int i = 0; i <= 60; ++i)
    {
        const float in = -60.0f + (float) i;
        const float knee = 6.0f, over = in - thr;
        float out = in;
        if (over > knee * 0.5f) out = thr + over / ratio;
        else if (over > -knee * 0.5f) { const float k = over + knee * 0.5f; out = in + (1.0f / ratio - 1.0f) * k * k / (2.0f * knee); }
        out += makeup;
        if (i == 0) p.startNewSubPath (px (in), py (out)); else p.lineTo (px (in), py (out));
    }
    drawCurve (g, p, area, r.getBottom(), on ? kiwi::amber : kiwi::textFaint, false);
}

// ---- LevelMeter -------------------------------------------------------------------------------------------------------------
LevelMeter::LevelMeter (WtProcessor& p) : proc (p) {}

void LevelMeter::tick()
{
    const float level = jlimit (0.0f, 4.0f, proc.getStatus().level);
    const float target = level > shown ? level : shown * 0.84f;
    if (level >= peak) { peak = level;  peakHold = 25; }
    else if (--peakHold < 0) peak *= 0.92f;
    if (std::abs (target - shown) > 0.0005f || peakHold == 0 || peak > 0.0005f)
    {
        shown = target < 0.0005f ? 0.0f : target;
        if (peak < 0.0005f) peak = 0.0f;
        repaint();
    }
}

void LevelMeter::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (kiwi::bgDeep);
    g.fillRoundedRectangle (r, 3.0f);
    auto inner = r.reduced (2.0f);
    auto toX = [&] (float lin)
    {
        const float db = Decibels::gainToDecibels (lin, -60.0f);
        return inner.getX() + inner.getWidth() * jlimit (0.0f, 1.0f, (db + 60.0f) / 66.0f);
    };
    const float x = toX (shown);
    const float zero = toX (1.0f);
    g.setGradientFill (ColourGradient (kiwi::greenDark, inner.getX(), 0.0f, kiwi::green, zero, 0.0f, false));
    g.fillRoundedRectangle (inner.withRight (jmin (x, zero)), 2.0f);
    if (x > zero)
    {
        g.setColour (kiwi::coral);
        g.fillRect (inner.withLeft (zero).withRight (x));
    }
    if (peak > 0.0f)
    {
        g.setColour (peak > 1.0f ? kiwi::coral : kiwi::text);
        g.fillRect (toX (peak) - 1.0f, inner.getY(), 2.0f, inner.getHeight());
    }
    g.setColour (Colours::white.withAlpha (0.15f));
    g.fillRect (zero, inner.getY(), 1.0f, inner.getHeight());
}

} // namespace skweepy::wt
