#include "TrailerScene.h"

using namespace juce;

namespace skweepy::ui
{

Layout Layout::compute()
{
    Layout l;
    l.presetBar   = { 140, 26, 992, 44 };

    l.macros      = { 78, 80, 336, 320 };
    l.oscillators = { 422, 80, 778, 320 };     // three tall rows, each with its own big wave window

    l.filter      = { 78, 408, 330, 132 };
    l.filterEnv   = { 416, 408, 208, 132 };
    l.ampEnv      = { 632, 408, 208, 132 };
    l.breath      = { 848, 408, 352, 132 };

    l.pitch       = { 78, 548, 372, 96 };
    l.flanger     = { 458, 548, 290, 96 };
    l.delay       = { 756, 548, 226, 96 };
    l.door        = { 990, 548, 150, 289 };

    l.sample      = { 78, 652, 482, 128 };
    l.scopeWindow = { 568, 652, 414, 128 };
    l.belt        = { 56, 784, 1166, 10 };

    l.keyboard    = { 6, 896, 1228, 78 };
    return l;
}

namespace
{
    constexpr float scene_horizonBase = 772.0f;                      // horizon before the lower part was moved down
    constexpr float pi = MathConstants<float>::pi;
    constexpr float halfPi = MathConstants<float>::halfPi;
    constexpr float horizonY = 772.0f + design::lowerShift;

    Path roundedPath (Rectangle<float> r, float tl, float tr, float br, float bl)
    {
        Path p;
        p.startNewSubPath (r.getX() + tl, r.getY());
        p.lineTo (r.getRight() - tr, r.getY());
        p.addCentredArc (r.getRight() - tr, r.getY() + tr, tr, tr, 0.0f, 0.0f, halfPi);
        p.lineTo (r.getRight(), r.getBottom() - br);
        p.addCentredArc (r.getRight() - br, r.getBottom() - br, br, br, 0.0f, halfPi, pi);
        p.lineTo (r.getX() + bl, r.getBottom());
        p.addCentredArc (r.getX() + bl, r.getBottom() - bl, bl, bl, 0.0f, pi, pi + halfPi);
        p.lineTo (r.getX(), r.getY() + tl);
        p.addCentredArc (r.getX() + tl, r.getY() + tl, tl, tl, 0.0f, pi + halfPi, pi * 2.0f);
        p.closeSubPath();
        return p;
    }

    float edgeInset (float y, float top, float bottom, float topRadius, float bottomRadius)
    {
        if (y < top + topRadius)
        {
            const float dy = jmin (topRadius, top + topRadius - y);
            return topRadius - std::sqrt (topRadius * topRadius - dy * dy);
        }

        if (y > bottom - bottomRadius)
        {
            const float dy = jmin (bottomRadius, y - (bottom - bottomRadius));
            return bottomRadius - std::sqrt (bottomRadius * bottomRadius - dy * dy);
        }

        return 0.0f;
    }

    // Polished aluminium: sky above, a bright horizon with the far hills as a thin dark line, warm ground below.
    // The horizon sits in the gap between the third and fourth rows of plates.
    ColourGradient skinGradient()
    {
        ColourGradient skin (Colour (0xfff6fafc), 0.0f, design::bodyT, Colour (0xff7b736a), 0.0f, design::bodyB, false);
        skin.addColour (0.0193, Colour (0xffa5bccf));
        skin.addColour (0.1238, Colour (0xffbfd0dc));
        skin.addColour (0.45,   Colour (0xffdbe4ea));
        skin.addColour (0.6263, Colour (0xffeef3f5));
        skin.addColour (0.6357, Colour (0xffffffff));
        skin.addColour (0.6381, Colour (0xfffff8ec));
        skin.addColour (0.6388, Colour (0xffb3a2b0));
        skin.addColour (0.6441, Colour (0xff9e8c9b));
        skin.addColour (0.6453, Colour (0xfff0e7da));
        skin.addColour (0.7346, Colour (0xffe4dbcf));
        skin.addColour (0.8758, Colour (0xffcfc5b8));
        skin.addColour (0.9554, Colour (0xffada296));
        return skin;
    }

    void paintSky (Graphics& g)
    {
        ColourGradient sky (Colour (0xff1a3355), 0.0f, 0.0f, Colour (0xfff7c594), 0.0f, horizonY, false);
        sky.addColour (0.28, Colour (0xff315d86));
        sky.addColour (0.60, Colour (0xff789fb7));
        sky.addColour (0.84, Colour (0xffc7cfc6));
        sky.addColour (0.94, Colour (0xfff0cfa8));
        g.setGradientFill (sky);
        g.fillRect (0.0f, 0.0f, (float) design::width, horizonY + 1.0f);

        // a few early stars in the upper corners, where the sky shows past the end caps
        Random rng (7);
        g.setColour (Colours::white);

        for (int i = 0; i < 26; ++i)
        {
            const bool left = i % 2 == 0;
            const float x = left ? rng.nextFloat() * 120.0f : (float) design::width - rng.nextFloat() * 110.0f;
            const float y = rng.nextFloat() * 150.0f;
            const float s = 0.8f + rng.nextFloat() * 0.9f;
            g.setOpacity (0.25f + rng.nextFloat() * 0.5f);
            g.fillEllipse (x, y, s, s);
        }

        g.setOpacity (1.0f);
    }

    void paintGround (Graphics& g)
    {
        const float w = (float) design::width;
        Graphics::ScopedSaveState lowered (g);                       // the landscape is drawn in pre-shift coordinates
        g.addTransform (AffineTransform::translation (0.0f, design::lowerShift));
        const float horizon = scene_horizonBase;

        // distant mesas
        Path far;
        far.startNewSubPath (0.0f, horizon);
        const float farPts[][2] = { { 0, 748 }, { 46, 746 }, { 60, 756 }, { 150, 758 }, { 170, 750 }, { 290, 750 }, { 304, 760 },
                                    { 470, 762 }, { 500, 752 }, { 640, 752 }, { 664, 763 }, { 820, 764 }, { 846, 754 },
                                    { 990, 754 }, { 1010, 762 }, { 1130, 763 }, { 1150, 751 }, { 1240, 749 } };
        for (const auto& p : farPts)
            far.lineTo (p[0], p[1]);
        far.lineTo (w, horizon);
        far.closeSubPath();
        g.setColour (Colour (0xff8f7791));
        g.fillPath (far);

        Path near;
        near.startNewSubPath (0.0f, horizon);
        const float nearPts[][2] = { { 0, 764 }, { 90, 765 }, { 104, 759 }, { 210, 759 }, { 226, 767 }, { 560, 768 }, { 580, 762 },
                                     { 760, 762 }, { 776, 768 }, { 1060, 767 }, { 1078, 760 }, { 1200, 760 }, { 1240, 764 } };
        for (const auto& p : nearPts)
            near.lineTo (p[0], p[1]);
        near.lineTo (w, horizon);
        near.closeSubPath();
        g.setColour (Colour (0xff6c5668));
        g.fillPath (near);

        // desert floor
        g.setGradientFill (ColourGradient (Colour (0xffcfa57c), 0.0f, horizon, Colour (0xff8f6c4f), 0.0f, 800.0f, false));
        g.fillRect (0.0f, horizon, w, 800.0f - horizon);

        // the trailer's shadow
        const auto shadow = Rectangle<float> (design::bodyL + 30.0f, design::groundY - design::lowerShift - 9.0f,
                                              design::bodyR - design::bodyL - 20.0f, 18.0f);
        g.setGradientFill (ColourGradient (Colours::black.withAlpha (0.5f), shadow.getCentreX(), shadow.getCentreY(),
                                           Colours::transparentBlack, shadow.getX(), shadow.getCentreY(), true));
        g.fillEllipse (shadow);
    }

    void fillSteel (Graphics& g, Rectangle<float> r, float corner, bool light = false)
    {
        g.setGradientFill (ColourGradient (light ? Colour (0xffd3d9de) : Colour (0xff4b535b), r.getX(), r.getY(),
                                           light ? Colour (0xff6c757e) : Colour (0xff1a1e22), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, corner);
        g.setColour (Colours::black.withAlpha (0.55f));
        g.drawRoundedRectangle (r, corner, 0.8f);
    }

    void paintUndercarriage (Graphics& g, const Layout& layout)
    {
        Graphics::ScopedSaveState lowered (g);                       // drawn in pre-shift coordinates
        g.addTransform (AffineTransform::translation (0.0f, design::lowerShift));
        const float ground = design::groundY - design::lowerShift;

        // A-frame, coupler and tongue jack at the front
        fillSteel (g, { 8.0f, 744.0f, 200.0f, 7.0f }, 2.0f);
        fillSteel (g, { 2.0f, 741.0f, 15.0f, 11.0f }, 5.0f, true);
        fillSteel (g, { 5.0f, 737.0f, 9.0f, 5.0f }, 2.0f);
        fillSteel (g, { 17.0f, 702.0f, 5.0f, ground - 704.0f }, 1.5f, true);
        fillSteel (g, { 11.0f, ground - 3.0f, 17.0f, 4.0f }, 1.5f);
        fillSteel (g, { 14.0f, 698.0f, 15.0f, 4.0f }, 2.0f);

        // twin propane tanks
        for (int i = 0; i < 2; ++i)
        {
            const auto tank = Rectangle<float> (27.0f + (float) i * 21.0f, 708.0f, 19.0f, 36.0f);
            ColourGradient paint (Colour (0xfffbfaf6), tank.getX() + 5.0f, 0.0f, Colour (0xff9d9a92), tank.getRight(), 0.0f, false);
            paint.addColour (0.0, Colour (0xffd9d6ce));
            g.setGradientFill (paint);
            g.fillRoundedRectangle (tank, 7.0f);
            g.setColour (Colour (0xff3a3f44).withAlpha (0.8f));
            g.drawRoundedRectangle (tank, 7.0f, 0.9f);
            fillSteel (g, { tank.getCentreX() - 4.5f, tank.getY() - 4.0f, 9.0f, 5.0f }, 1.5f);
            g.setColour (Colour (0xff3a3f44).withAlpha (0.35f));
            g.fillRect (tank.getX() + 1.0f, tank.getBottom() - 9.0f, tank.getWidth() - 2.0f, 1.0f);
        }

        // rear bumper and stabiliser, entry step under the door
        fillSteel (g, { 1150.0f, 735.0f, 84.0f, 9.0f }, 4.0f, true);
        fillSteel (g, { 1163.0f, 744.0f, 4.0f, ground - 746.0f }, 1.0f, true);
        fillSteel (g, { 1157.0f, ground - 3.0f, 16.0f, 4.0f }, 1.5f);

        const auto door = layout.door.toFloat();
        fillSteel (g, { door.getX() + 26.0f, 744.0f, 3.0f, 15.0f }, 1.0f);
        fillSteel (g, { door.getRight() - 29.0f, 744.0f, 3.0f, 15.0f }, 1.0f);
        fillSteel (g, { door.getX() + 18.0f, 757.0f, door.getWidth() - 36.0f, 5.0f }, 1.5f, true);

        // roof vent and air conditioner peeking over the roofline (not lowered)
        g.addTransform (AffineTransform::translation (0.0f, -design::lowerShift));
        fillSteel (g, { 286.0f, 5.0f, 58.0f, 12.0f }, 4.0f, true);
        fillSteel (g, { 806.0f, 2.0f, 96.0f, 15.0f }, 5.0f, true);
        g.setColour (Colours::black.withAlpha (0.35f));
        for (int i = 0; i < 6; ++i)
            g.fillRect (822.0f + (float) i * 11.0f, 6.0f, 6.0f, 1.0f);
    }

    void paintWheel (Graphics& g)
    {
        const Point<float> c (design::wheelX, design::wheelY);
        const float r = design::wheelRadius;

        // the wheel well, cut into the skirt
        Path well;
        well.addPieSegment (c.x - design::archRadius, design::bodyB - design::archRadius,
                            design::archRadius * 2.0f, design::archRadius * 2.0f, -halfPi, halfPi, 0.0f);
        g.setGradientFill (ColourGradient (Colour (0xff07090b), 0.0f, design::bodyB - design::archRadius,
                                           Colour (0xff22272c), 0.0f, design::bodyB, false));
        g.fillPath (well);

        // tyre with a whitewall, chrome "baby moon" hubcap
        g.setColour (Colours::black.withAlpha (0.45f));
        g.fillEllipse (c.x - r * 0.9f, design::groundY - 4.0f, r * 1.8f, 8.0f);

        auto disc = [&] (float radius) { return Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (c); };

        g.setGradientFill (ColourGradient (Colour (0xff2b2f34), c.x, c.y - r, Colour (0xff0c0d0f), c.x, c.y + r, false));
        g.fillEllipse (disc (r));
        g.setColour (Colours::white.withAlpha (0.10f));
        g.drawEllipse (disc (r - 1.5f), 1.0f);
        g.setColour (Colours::black.withAlpha (0.6f));
        g.drawEllipse (disc (r - 5.0f), 1.0f);

        g.setGradientFill (ColourGradient (Colour (0xfff4f1e8), c.x, c.y - r, Colour (0xffbdb8ab), c.x, c.y + r, false));
        g.fillEllipse (disc (r * 0.74f));
        g.setColour (Colour (0xff15171a));
        g.fillEllipse (disc (r * 0.56f));

        const float hub = r * 0.52f;
        ColourGradient chrome (Colour (0xffcfdde8), c.x, c.y - hub, Colour (0xff5a534b), c.x, c.y + hub, false);
        chrome.addColour (0.44, Colour (0xffffffff));
        chrome.addColour (0.52, Colour (0xffc9b8a3));
        chrome.addColour (0.80, Colour (0xff8c8073));
        g.setGradientFill (chrome);
        g.fillEllipse (disc (hub));
        g.setColour (Colours::black.withAlpha (0.5f));
        g.drawEllipse (disc (hub), 0.9f);
        g.setColour (Colours::white.withAlpha (0.55f));
        g.drawEllipse (disc (hub * 0.62f), 0.9f);
        g.setColour (Colours::black.withAlpha (0.25f));
        g.drawEllipse (disc (hub * 0.62f).translated (0.0f, -0.9f), 0.9f);
        g.setGradientFill (ColourGradient (Colours::white, c.x - 2.0f, c.y - 3.0f, Colour (0xff7f8891), c.x + 4.0f, c.y + 5.0f, true));
        g.fillEllipse (disc (hub * 0.24f));

        // chrome fender trim around the arch
        Path trim;
        trim.addCentredArc (c.x, design::bodyB, design::archRadius, design::archRadius, 0.0f, -halfPi, halfPi, true);
        g.setColour (Colour (0xff20272d));
        g.strokePath (trim, PathStrokeType (5.0f));
        g.setColour (Colour (0xffe9eef2));
        g.strokePath (trim, PathStrokeType (3.0f));
        g.setColour (Colours::white);
        g.strokePath (trim, PathStrokeType (1.0f), AffineTransform::translation (0.0f, -0.6f));
    }

    void paintSeam (Graphics& g, const Path& p, float alpha = 0.5f)
    {
        g.setColour (Colours::white.withAlpha (alpha * 0.9f));
        g.strokePath (p, PathStrokeType (1.0f), AffineTransform::translation (0.0f, 1.0f));
        g.setColour (Colour (0xff232c34).withAlpha (alpha));
        g.strokePath (p, PathStrokeType (1.0f));
    }

    void paintBodySkin (Graphics& g)
    {
        const auto body = scene::bodyPath();
        const float L = design::bodyL, R = design::bodyR, T = design::bodyT, B = design::bodyB;

        g.setGradientFill (skinGradient());
        g.fillPath (body);

        Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (body);

        // the end caps curve away from us: darker towards the ends, with a soft highlight on the shoulder
        for (int side = 0; side < 2; ++side)
        {
            const float edge = side == 0 ? L : R, dir = side == 0 ? 1.0f : -1.0f;
            ColourGradient shade (Colour (0xff1c2a3a).withAlpha (0.34f), edge, 0.0f, Colours::transparentBlack, edge + dir * 190.0f, 0.0f, false);
            shade.addColour (0.10, Colour (0xff1c2a3a).withAlpha (0.20f));
            shade.addColour (0.42, Colour (0xff1c2a3a).withAlpha (0.05f));
            g.setGradientFill (shade);
            g.fillRect (side == 0 ? L : R - 190.0f, T, 190.0f, B - T);

            ColourGradient shine (Colours::transparentWhite, edge + dir * 26.0f, 0.0f, Colours::transparentWhite, edge + dir * 66.0f, 0.0f, false);
            shine.addColour (0.5, Colours::white.withAlpha (0.20f));
            g.setGradientFill (shine);
            g.fillRect (side == 0 ? L + 26.0f : R - 66.0f, T, 40.0f, B - T);
        }

        // segmented end-cap panels: seams fanning out from each top corner
        for (int side = 0; side < 2; ++side)
        {
            const float rt = design::capTopRadius;
            const Point<float> centre (side == 0 ? L + rt : R - rt, T + rt);

            for (int i = 1; i <= 4; ++i)
            {
                const float angle = (side == 0 ? -1.0f : 1.0f) * halfPi * (float) i / 5.0f;
                const Point<float> dir (std::sin (angle), -std::cos (angle));
                Path seam;
                seam.startNewSubPath (centre + dir * (rt - 150.0f));
                seam.lineTo (centre + dir * rt);
                paintSeam (g, seam, 0.5f);
                art::drawRivetLine (g, centre + dir * (rt - 146.0f) + Point<float> (dir.y, -dir.x) * 4.0f,
                                    centre + dir * (rt - 12.0f) + Point<float> (dir.y, -dir.x) * 4.0f, 15.0f);
            }
        }
    }

    void paintPlateFill (Graphics& g, const Path& shape, float lift)
    {
        g.setGradientFill (skinGradient());
        g.fillPath (shape);
        g.setColour (Colours::white.withAlpha (lift));
        g.fillPath (shape);
    }

    void paintBrushing (Graphics& g)
    {
        Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (scene::bodyPath());

        Random rng (1957);
        const float L = design::bodyL, w = design::bodyR - design::bodyL;

        for (int i = 0; i < 620; ++i)
        {
            const float y = design::bodyT + rng.nextFloat() * (design::bodyB - design::bodyT);
            const float len = w * (0.15f + rng.nextFloat() * 0.85f);
            const float x = L + rng.nextFloat() * (w - len * 0.6f) - len * 0.2f;
            g.setColour ((rng.nextBool() ? Colours::white : Colour (0xff1d2a36)).withAlpha (0.012f + rng.nextFloat() * 0.035f));
            g.fillRect (x, y, len, 1.0f);
        }
    }

    void paintPlateDetail (Graphics& g, const SceneSpec::Plate& plate)
    {
        const auto r = plate.bounds.toFloat();
        const auto shape = roundedPath (r, plate.cornerTL, plate.cornerTR, 9.0f, 9.0f);

        // lap seam: a dark joint with a bright edge inside it, then the rivet row
        g.setColour (Colours::white.withAlpha (0.65f));
        g.strokePath (roundedPath (r.reduced (1.2f), plate.cornerTL - 1.2f, plate.cornerTR - 1.2f, 7.8f, 7.8f), PathStrokeType (1.0f));
        g.setColour (Colour (0xff222b33).withAlpha (0.62f));
        g.strokePath (shape, PathStrokeType (1.1f));

        art::drawRivetsAlongPath (g, roundedPath (r.reduced (5.5f), jmax (3.0f, plate.cornerTL - 5.5f),
                                                  jmax (3.0f, plate.cornerTR - 5.5f), 3.5f, 3.5f), 19.0f);

        if (plate.title.isNotEmpty())
            art::drawStampedText (g, plate.title, r.withHeight (17.0f).translated (plate.titleIndent, 4.0f),
                                  Justification::centredLeft, capsFont (12.0f));
    }

    void paintBelt (Graphics& g, const Layout& layout)
    {
        Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (scene::bodyPath());

        const auto belt = layout.belt.toFloat();
        g.setColour (Colours::black.withAlpha (0.25f));
        g.fillRect (belt.translated (0.0f, 1.5f));
        art::fillChrome (g, belt, 0.0f);
        g.setColour (Colour (0xff0d1318));
        g.fillRect (belt.reduced (0.0f, 2.0f));
    }

    // Small riveted maker's plate on the skirt, and a louvred window in the rear cap.
    void paintDetails (Graphics& g, const Layout& layout)
    {
        const auto plate = Rectangle<float> (782.0f, (float) layout.belt.getBottom() + 10.0f, 186.0f, 24.0f);
        g.setColour (Colours::black.withAlpha (0.25f));
        g.fillRoundedRectangle (plate.translated (0.0f, 1.2f), 3.0f);
        g.setGradientFill (ColourGradient (Colour (0xffe9edf0), 0.0f, plate.getY(), Colour (0xffb9c1c8), 0.0f, plate.getBottom(), false));
        g.fillRoundedRectangle (plate, 3.0f);
        g.setColour (Colour (0xff39434c).withAlpha (0.8f));
        g.drawRoundedRectangle (plate, 3.0f, 1.0f);
        art::drawRivet (g, { plate.getX() + 6.0f, plate.getCentreY() }, 1.5f);
        art::drawRivet (g, { plate.getRight() - 6.0f, plate.getCentreY() }, 1.5f);
        art::drawStampedText (g, "BREATH SYNTHESIZER", plate, Justification::centred, capsFont (11.0f), palette::inkSoft);

        const auto window = Rectangle<float> (1153.0f, (float) layout.door.getY() + 16.0f, 50.0f, 132.0f);
        g.setColour (Colours::black.withAlpha (0.22f));
        g.fillRoundedRectangle (window.translated (0.0f, 1.5f), 11.0f);
        art::fillChrome (g, window, 11.0f);

        const auto glass = window.reduced (4.0f);
        Graphics::ScopedSaveState state (g);
        Path clip;
        clip.addRoundedRectangle (glass, 7.5f);
        g.reduceClipRegion (clip);
        g.fillAll (Colour (0xff2b3a47));

        const int slats = 7;
        const float slatHeight = glass.getHeight() / (float) slats;

        for (int i = 0; i < slats; ++i)
        {
            const auto slat = Rectangle<float> (glass.getX(), glass.getY() + (float) i * slatHeight, glass.getWidth(), slatHeight - 1.5f);
            g.setGradientFill (ColourGradient (Colour (0xffd9e7ef), 0.0f, slat.getY(), Colour (0xff6f8ea6), 0.0f, slat.getBottom(), false));
            g.fillRect (slat);
            g.setColour (Colours::white.withAlpha (0.55f));
            g.fillRect (slat.withHeight (1.0f));
        }
    }

    void paintDoor (Graphics& g, const SceneSpec& spec)
    {
        const auto r = spec.layout.door.toFloat();
        const float corner = 24.0f;
        Path shape;
        shape.addRoundedRectangle (r, corner);

        paintPlateFill (g, shape, 0.16f);

        // the gap around the door
        g.setColour (Colours::white.withAlpha (0.7f));
        g.drawRoundedRectangle (r.reduced (1.6f), corner - 1.6f, 1.0f);
        g.setColour (Colour (0xff141b21).withAlpha (0.85f));
        g.drawRoundedRectangle (r, corner, 1.8f);

        Path rivets;
        rivets.addRoundedRectangle (r.reduced (6.5f), corner - 6.5f);
        art::drawRivetsAlongPath (g, rivets, 19.0f);

        // hinges on the rear edge, lever handle on the front edge
        for (const float y : { r.getY() + 46.0f, r.getCentreY() + 14.0f, r.getBottom() - 78.0f })
        {
            const auto hinge = Rectangle<float> (r.getRight() - 4.0f, y, 9.0f, 18.0f);
            art::fillChrome (g, hinge, 2.5f);
        }

        const Point<float> hub (r.getX() + 21.0f, r.getY() + 208.0f);
        g.setColour (Colours::black.withAlpha (0.3f));
        g.fillEllipse (Rectangle<float> (20.0f, 20.0f).withCentre (hub.translated (0.0f, 1.5f)));
        g.setGradientFill (ColourGradient (Colours::white, hub.x, hub.y - 10.0f, Colour (0xff6d7882), hub.x, hub.y + 10.0f, false));
        g.fillEllipse (Rectangle<float> (20.0f, 20.0f).withCentre (hub));
        g.setColour (Colour (0xff2a323a).withAlpha (0.8f));
        g.drawEllipse (Rectangle<float> (20.0f, 20.0f).withCentre (hub), 1.0f);
        g.setColour (Colours::black.withAlpha (0.3f));
        g.fillRoundedRectangle (hub.x - 3.0f, hub.y - 1.5f, 30.0f, 7.0f, 3.5f);
        art::fillChrome (g, { hub.x - 4.0f, hub.y - 3.5f, 30.0f, 7.0f }, 3.5f);

        if (spec.doorTitle.isNotEmpty())
            art::drawStampedText (g, spec.doorTitle, r.withHeight (17.0f).translated (0.0f, 10.0f),
                                  Justification::centred, capsFont (12.0f));
    }

    void paintTrim (Graphics& g, const SceneSpec& spec)
    {
        const float L = design::bodyL, R = design::bodyR, T = design::bodyT, B = design::bodyB;
        const auto body = scene::bodyPath();

        // rivets all the way round the shell, just inside its edge (skipping the wheel well)
        {
            Graphics::ScopedSaveState state (g);
            g.excludeClipRegion (Rectangle<float> (design::wheelX - design::archRadius - 6.0f, B - 20.0f,
                                                   design::archRadius * 2.0f + 12.0f, 20.0f).toNearestInt());
            g.excludeClipRegion (spec.layout.door.withTop (spec.layout.door.getBottom() - 12));
            art::drawRivetsAlongPath (g, scene::bodyPath (5.0f), 17.0f);
        }

        // awning rail under the roofline
        {
            const float y = 74.0f;
            const auto rail = Rectangle<float>::leftTopRightBottom (scene::bodyLeftAt (y) + 9.0f, y, scene::bodyRightAt (y) - 9.0f, y + 3.0f);
            g.setColour (Colours::black.withAlpha (0.22f));
            g.fillRoundedRectangle (rail.translated (0.0f, 1.6f), 1.5f);
            art::fillChrome (g, rail, 1.5f);
        }

        // shell outline with a bright rim
        g.setColour (Colours::white.withAlpha (0.8f));
        g.strokePath (scene::bodyPath (1.6f), PathStrokeType (1.2f));
        g.setColour (Colour (0xff18212a));
        g.strokePath (body, PathStrokeType (1.8f));

        // tail light and clearance lights
        const auto tail = Rectangle<float> (R - 9.0f, 622.0f, 12.0f, 30.0f);
        g.setColour (Colour (0xffff5a4a).withAlpha (0.25f));
        g.fillEllipse (tail.expanded (7.0f));
        art::fillChrome (g, tail.expanded (2.0f), 6.0f);
        g.setGradientFill (ColourGradient (Colour (0xffff8a78), tail.getX() + 3.0f, tail.getY() + 6.0f, Colour (0xff9e1508), tail.getRight(), tail.getBottom(), true));
        g.fillRoundedRectangle (tail, 5.0f);

        const auto rearMarker = Rectangle<float> (R - 62.0f, T + 48.0f, 13.0f, 7.0f);
        art::fillChrome (g, rearMarker.expanded (1.5f), 4.5f);
        g.setColour (Colour (0xffc72c1e));
        g.fillRoundedRectangle (rearMarker, 3.5f);

        const auto frontMarker = Rectangle<float> (L + 50.0f, T + 48.0f, 13.0f, 7.0f);
        art::fillChrome (g, frontMarker.expanded (1.5f), 4.5f);
        g.setColour (Colour (0xffd98a1c));
        g.fillRoundedRectangle (frontMarker, 3.5f);
    }

    void paintKeyboardBed (Graphics& g, const Layout& layout)
    {
        const auto bed = Rectangle<float> (0.0f, (float) layout.keyboard.getY() - 4.0f, (float) design::width,
                                           (float) design::height - (float) layout.keyboard.getY() + 4.0f);
        g.setGradientFill (ColourGradient (Colour (0xff2a3036), 0.0f, bed.getY(), Colour (0xff0c0f12), 0.0f, bed.getBottom(), false));
        g.fillRect (bed);
        art::fillChrome (g, bed.withHeight (3.0f), 0.0f);
    }
}

//==============================================================================
Path scene::bodyPath (float inset)
{
    const auto r = Rectangle<float>::leftTopRightBottom (design::bodyL, design::bodyT, design::bodyR, design::bodyB).reduced (inset);
    return roundedPath (r, design::capTopRadius - inset, design::capTopRadius - inset,
                        design::capRearBottomRadius - inset, design::capFrontBottomRadius - inset);
}

float scene::bodyLeftAt (float y, float inset)
{
    return design::bodyL + inset + edgeInset (y, design::bodyT + inset, design::bodyB - inset,
                                              design::capTopRadius - inset, design::capFrontBottomRadius - inset);
}

float scene::bodyRightAt (float y, float inset)
{
    return design::bodyR - inset - edgeInset (y, design::bodyT + inset, design::bodyB - inset,
                                              design::capTopRadius - inset, design::capRearBottomRadius - inset);
}

void scene::paint (Graphics& g, const SceneSpec& spec)
{
    paintSky (g);
    paintGround (g);
    paintUndercarriage (g, spec.layout);

    // soft contact shadow so the shell lifts off the sky
    g.setColour (Colours::black.withAlpha (0.18f));
    g.fillPath (bodyPath (-2.5f), AffineTransform::translation (0.0f, 2.0f));

    paintBodySkin (g);

    for (const auto& plate : spec.plates)
        paintPlateFill (g, roundedPath (plate.bounds.toFloat(), plate.cornerTL, plate.cornerTR, 9.0f, 9.0f), 0.13f);

    paintBrushing (g);

    for (const auto& plate : spec.plates)
        paintPlateDetail (g, plate);

    paintDoor (g, spec);
    paintBelt (g, spec.layout);
    paintDetails (g, spec.layout);
    paintTrim (g, spec);
    paintWheel (g);

    for (const auto& window : spec.windows)
        art::drawGlass (g, window.bounds.toFloat(), window.corner, 4.0f);

    paintKeyboardBed (g, spec.layout);
}

} // namespace skweepy::ui
