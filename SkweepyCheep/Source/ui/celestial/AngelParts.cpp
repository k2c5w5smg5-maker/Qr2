#include "AngelParts.h"
#include "../../Parameters.h"

namespace skweepy::ui::celestial::angel
{

using namespace juce;

namespace
{
    // ---- what each part plays with ------------------------------------------------------------------------------
    const Part tongueParts[] =
    {
        { "Tongue",
          "The tongue tastes the wavetable. Drag up and down to move through the table, sideways to detune. Tap to jump through it.",
          id::osc1Position, id::osc1Detune, { id::osc1On, nullptr }, Tap::step, nullptr, { 0.0f, 0.33f, 0.66f, 1.0f }, 4 },
        { "Lips",
          "The lips open the filter. Drag up to open it, sideways for resonance. Tap to change the filter type (the last one sings vowels).",
          id::cutoff, id::resonance, { id::filterOn, nullptr }, Tap::next, id::filterType, {}, 0 },
        { "Triangle",
          "The triangle adds grit. Drag up for grit (drive and wave-folding), sideways for the filter's drive. Tap to step the grit.",
          id::grit, id::drive, { id::filterOn, nullptr }, Tap::step, nullptr, { 0.0f, 0.4f, 0.8f }, 3 },
        { "Rays",
          "The rays make the sound shimmer: the LFO sweeping the filter. Drag up for more, sideways for its speed. Tap to step it.",
          id::lfoToCutoff, id::lfoRate, { id::lfoOn, id::filterOn }, Tap::step, nullptr, { 0.0f, 0.3f, 0.6f }, 3 },
        { "Ring",
          "The silver ring is the tongue's voices. Drag up for more voices, sideways to spread them. Tap to add a voice (1 to 4).",
          id::osc1Voices, id::osc1Spread, { id::osc1On, nullptr }, Tap::next, id::osc1Voices, {}, 0 },
    };

    const Part ophanParts[] =
    {
        { "Eyes",
          "The eyes on the wheel make it sing with vibrato (the mod wheel). Drag up for more, sideways for the vibrato's speed. Tap to step it.",
          id::modWheel, id::vibRate, { nullptr, nullptr }, Tap::step, nullptr, { 0.0f, 0.35f, 0.7f, 1.0f }, 4 },
        { "Golden wheel",
          "The golden wheel is this angel's pitch. Drag up and down in semitones, sideways to fine-tune. Tap for a fifth, an octave up, an octave down.",
          id::osc2Semis, id::osc2Detune, { id::osc2On, nullptr }, Tap::step, nullptr, { -12.0f, 0.0f, 7.0f, 12.0f }, 4 },
        { "Inner wheel",
          "The wheel within the wheel growls. Drag up for more growl, sideways for its ratio. Tap to step it.",
          id::fmAmount, id::fmRatio, { nullptr, nullptr }, Tap::step, nullptr, { 0.0f, 0.35f, 0.7f }, 3 },
        { "Light",
          "The light at the heart is this angel's voice. Drag up and down for its level, sideways for its detuned twin. Tap to change its wave.",
          id::osc2Level, "osc2Spread", { id::osc2On, nullptr }, Tap::next, id::osc2Wave, {}, 0 },
    };

    const Part seraphParts[] =
    {
        { "Eye",
          "The eye breathes: drag up for breath noise, sideways for this angel's level. Tap to change its wave.",
          id::noiseLevel, id::osc3Level, { id::osc3On, nullptr }, Tap::next, id::osc3Wave, {}, 0 },
        { "Upper wings",
          "The upper wings are the room. Drag up for reverb, sideways for this angel's detuned twin. Tap to step the reverb.",
          id::reverb, "osc3Spread", { nullptr, nullptr }, Tap::step, nullptr, { 0.0f, 0.3f, 0.6f }, 3 },
        { "Middle wings",
          "The middle wings are the flanger. Drag up for depth, sideways for the mix. Tap to switch the flanger on or off.",
          id::flangerDepth, id::flangerMix, { id::flangerOn, nullptr }, Tap::toggle, id::flangerOn, {}, 0 },
        { "Lower wings",
          "The lower wings are the echoes. Drag up for more delay, sideways for the delay time. Tap to switch the delay on or off.",
          id::delayMix, id::delayTime, { id::delayOn, nullptr }, Tap::toggle, id::delayOn, {}, 0 },
        { "Halo",
          "The halo is this angel's pitch. Drag up and down in semitones, sideways to fine-tune. Tap for a fifth, an octave up, an octave down.",
          id::osc3Semis, id::osc3Detune, { id::osc3On, nullptr }, Tap::step, nullptr, { -12.0f, 0.0f, 7.0f, 12.0f }, 4 },
    };

    // ---- shapes ---------------------------------------------------------------------------------------------------
    struct Ellipse { float cx, cy, rx, ry, angle; };     // angle in radians

    bool inside (const Ellipse& e, Point<float> u)
    {
        const float dx = u.x - e.cx, dy = u.y - e.cy;
        const float c = std::cos (e.angle), s = std::sin (e.angle);
        const float x = (dx * c + dy * s) / e.rx, y = (-dx * s + dy * c) / e.ry;
        return x * x + y * y <= 1.0f;
    }

    Path ellipsePath (const Ellipse& e)
    {
        Path p;
        p.addEllipse (-e.rx, -e.ry, 2.0f * e.rx, 2.0f * e.ry);
        p.applyTransform (AffineTransform::rotation (e.angle).translated (e.cx, e.cy));
        return p;
    }

    Path ringPath (float inner, float outer)
    {
        Path p;
        p.addPieSegment (-outer, -outer, 2.0f * outer, 2.0f * outer, 0.0f, MathConstants<float>::twoPi, inner / outer);
        return p;
    }

    // a band of a ring between two directions (degrees, 0 = up, clockwise, as JUCE draws pie segments)
    Path wingPath (float inner, float outer, float fromDegrees, float toDegrees)
    {
        Path p;
        p.addPieSegment (-outer, -outer, 2.0f * outer, 2.0f * outer, degreesToRadians (fromDegrees), degreesToRadians (toDegrees), inner / outer);
        return p;
    }

    // the tongue
    const Ellipse lips { 0.01f, -0.12f, 0.195f, 0.058f, 0.0f };
    const Ellipse tongue { 0.03f, 0.16f, 0.165f, 0.23f, 0.0f };
    const Point<float> triangle[] = { { 0.0f, -0.44f }, { -0.40f, 0.225f }, { 0.40f, 0.225f } };
    constexpr float tongueRingIn = 0.425f, tongueRingOut = 0.49f;

    bool inTriangle (Point<float> u, float margin)
    {
        // inside every edge (the points go anticlockwise on screen, y down), allowing a margin outside
        for (int i = 0; i < 3; ++i)
        {
            const auto a = triangle[i], b = triangle[(i + 1) % 3];
            const auto edge = b - a;
            const float cross = edge.x * (u.y - a.y) - edge.y * (u.x - a.x);
            if (cross / edge.getDistanceFromOrigin() > margin)
                return false;
        }
        return true;
    }

    Path trianglePath()
    {
        Path p;
        p.addTriangle (triangle[0], triangle[1], triangle[2]);
        return p;
    }

    // the ophan
    constexpr float lightR = 0.075f;
    const Ellipse innerWheel { 0.0f, 0.005f, 0.315f, 0.165f, degreesToRadians (-4.0f) };
    constexpr float eyesIn = 0.315f, eyesOut = 0.41f, wheelOut = 0.49f;

    // the seraph
    constexpr float eyeR = 0.12f, wingsOut = 0.445f, haloOut = 0.50f;

    float length (Point<float> u)   { return u.getDistanceFromOrigin(); }
}

int numParts (int being)
{
    switch (being)
    {
        case 0:  return (int) std::size (tongueParts);
        case 1:  return (int) std::size (ophanParts);
        case 2:  return (int) std::size (seraphParts);
        default: return 0;
    }
}

const Part& part (int being, int index)
{
    jassert (isPositiveAndBelow (index, numParts (being)));
    const int i = jlimit (0, numParts (being) - 1, index);
    return being == 0 ? tongueParts[i] : being == 1 ? ophanParts[i] : seraphParts[i];
}

int partAt (int being, Point<float> u)
{
    const float r = length (u);

    if (being == 0)
    {
        if (inside (lips, u))                     return 1;
        if (inside (tongue, u))                   return 0;
        if (r >= tongueRingIn && r < tongueRingOut) return 4;
        if (r >= tongueRingOut)                   return -1;
        if (inTriangle (u, 0.02f))                return 2;
        return 3;                                  // the rays between the triangle and the ring
    }

    if (being == 1)
    {
        if (r < lightR)                           return 3;
        if (inside (innerWheel, u))               return 2;
        if (r >= eyesIn && r < eyesOut)           return 0;
        if (r >= eyesOut && r < wheelOut)         return 1;
        return -1;                                 // the gaps above and below the inner wheel
    }

    if (being == 2)
    {
        const Point<float> c (u.x, u.y + 0.007f);
        const float rc = length (c);
        if (rc < eyeR)                            return 0;
        if (r >= wingsOut && r < haloOut)         return 4;
        if (r >= haloOut)                         return -1;

        const float a = radiansToDegrees (std::atan2 (u.y, u.x));       // 0 = right, clockwise
        if (a > -150.0f && a < -30.0f)            return 1;
        if (a >= 30.0f && a <= 150.0f)            return 3;
        return 2;
    }

    return -1;
}

Path outline (int being, int index)
{
    if (being == 0)
    {
        switch (index)
        {
            case 0: return ellipsePath (tongue);
            case 1: return ellipsePath (lips);
            case 2: return trianglePath();
            case 3:
            {
                Path p;
                p.addEllipse (-tongueRingIn, -tongueRingIn, 2.0f * tongueRingIn, 2.0f * tongueRingIn);
                p.addPath (trianglePath());
                p.setUsingNonZeroWinding (false);
                return p;
            }
            case 4: return ringPath (tongueRingIn, tongueRingOut);
            default: break;
        }
    }
    else if (being == 1)
    {
        switch (index)
        {
            case 0: return ringPath (eyesIn, eyesOut);
            case 1: return ringPath (eyesOut, wheelOut);
            case 2: return ellipsePath (innerWheel);
            case 3: { Path p; p.addEllipse (-lightR, -lightR, 2.0f * lightR, 2.0f * lightR); return p; }
            default: break;
        }
    }
    else if (being == 2)
    {
        switch (index)
        {
            case 0: { Path p; p.addEllipse (-eyeR, -eyeR - 0.007f, 2.0f * eyeR, 2.0f * eyeR); return p; }
            case 1: return wingPath (eyeR, wingsOut, -60.0f, 60.0f);
            case 2:
            {
                auto p = wingPath (eyeR, wingsOut, 60.0f, 120.0f);
                p.addPath (wingPath (eyeR, wingsOut, 240.0f, 300.0f));
                return p;
            }
            case 3: return wingPath (eyeR, wingsOut, 120.0f, 240.0f);
            case 4: return ringPath (wingsOut, haloOut);
            default: break;
        }
    }

    return {};
}

Point<float> anchor (int being, int index)
{
    static const Point<float> tongueAnchors[] = { { 0.03f, 0.16f }, { 0.01f, -0.12f }, { 0.0f, -0.27f }, { -0.30f, -0.22f }, { 0.0f, 0.455f } };
    static const Point<float> ophanAnchors[] = { { 0.0f, -0.36f }, { 0.0f, 0.45f }, { 0.0f, 0.12f }, { 0.0f, 0.0f } };
    static const Point<float> seraphAnchors[] = { { 0.0f, 0.0f }, { 0.0f, -0.28f }, { 0.30f, 0.0f }, { 0.0f, 0.30f }, { 0.0f, 0.47f } };

    if (! isPositiveAndBelow (index, numParts (being)))
        return {};

    return being == 0 ? tongueAnchors[index] : being == 1 ? ophanAnchors[index] : seraphAnchors[index];
}

} // namespace skweepy::ui::celestial::angel
